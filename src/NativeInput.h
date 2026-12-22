// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "PresetNavigation.h"
#include "KeyboardModel.h"
#include "RE/B/BSInputEventReceiver.h"
#include "RE/B/BSInputEventUser.h"
#include "RE/U/UI.h"
#include <Windows.h>
#include <atomic>
#include <array>
#include <mutex>
#include <cmath>
#include <cstdint>

namespace CC::Native {
    using Receiver=RE::BSInputEventReceiver;
    using Original=void (*)(Receiver*,const RE::InputEvent*);
    inline std::atomic<Original> original{nullptr};
    inline std::atomic<Receiver*> uiReceiver{nullptr};
    // Only the UI task publishes eligibility and consumes a request. The
    // input hook never touches Scaleform or stores a game event pointer.
    inline std::atomic_uint64_t scope{0}, pendingSave{0};
    inline bool installed=false;
    inline std::atomic<Controller::Pad> inputPad{Controller::Pad::None};
    inline std::uint64_t nextScope=0;
    inline void SetEligible(bool eligible,Controller::Pad pad=Controller::Pad::None) {
        if(eligible&&pad!=Controller::Pad::None&&inputPad.load()!=pad) {
            scope.store(0);pendingSave.store(0);inputPad.store(pad);
        }
        if(!eligible) {scope.store(0);pendingSave.store(0);return;}
        if(scope.load()==0) scope.store(++nextScope);
    }
    inline void Reset() {SetEligible(false);}
    inline bool TakeSave() {
        const auto token=pendingSave.exchange(0);
        return token!=0&&token==scope.load();
    }

    // Keyboard actions are transferred to the UI task, never executed from
    // the input observer. One token per overlay prevents stale releases.
    inline std::atomic_uint64_t keyboardScope{0};
    inline std::uint64_t nextKeyboardScope=0;
    struct Request {std::uint64_t token=0;Keyboard::Key key=Keyboard::Key::None;};
    inline std::mutex requestsLock;
    inline std::array<Request,32> requests{};
    inline std::size_t requestCount=0;
    inline void SetKeyboard(bool active,Controller::Pad pad=Controller::Pad::None) {
        if(active&&pad!=Controller::Pad::None&&inputPad.load()!=pad) {
            keyboardScope.store(0);inputPad.store(pad);
            std::lock_guard lock(requestsLock);requestCount=0;
        }
        if(active) {
            if(!keyboardScope.load()) keyboardScope.store(++nextKeyboardScope);
        } else {
            keyboardScope.store(0);
            std::lock_guard lock(requestsLock);requestCount=0;
        }
    }
    inline void Enqueue(std::uint64_t token,Keyboard::Key key) {
        if(!token||key==Keyboard::Key::None)return;
        std::lock_guard lock(requestsLock);
        if(keyboardScope.load()==token&&requestCount<requests.size()) requests[requestCount++]={token,key};
    }
    inline std::array<Request,32> TakeKeys() {
        std::lock_guard lock(requestsLock);
        std::array<Request,32> out{};
        for(std::size_t i=0;i<requestCount;++i)out[i]=requests[i];
        requestCount=0;return out;
    }
    // Temporarily bypass only consumed input nodes for the UI receiver.
    // Every retained event keeps the original identity and processing state;
    // all changed links are restored before returning to the input manager.
    inline void Hook(Receiver* self,const RE::InputEvent* head) {
        const auto forward=original.load();
        if(!forward)return;
        if(self!=uiReceiver.load()){forward(self,head);return;}
        // The receiver can run on different game threads. Press ownership
        // must survive a thread change between down and up.
        static std::mutex routeLock;
        static Preset::Latch latch;
        static Keyboard::Router router;
        // Preflight bounds before touching links. Fail open on unusual queues.
        std::array<RE::InputEvent*,128> queue{};
        unsigned n=0;
        for(auto* e=head;e;e=e->next) {
            if(n>=queue.size()){forward(self,head);return;}
            queue[n++]=const_cast<RE::InputEvent*>(e);
        }
        std::unique_lock routeGuard(routeLock);
        const auto token=scope.load(),kt=keyboardScope.load();
        const auto pad=inputPad.load();
        if(!token)latch.Event(0,false);
        bool save=false;
        RE::InputEvent* first=nullptr,*last=nullptr;
        Keyboard::Links<RE::InputEvent> links;
        for(unsigned i=0;i<n;++i) {
            auto* e=queue[i];bool consume=false;
            if(e->deviceType==RE::InputEvent::DeviceType::kGamepad) {
                if(e->eventType==RE::InputEvent::EventType::kButton) {
                    const auto* b=static_cast<const RE::ButtonEvent*>(e);
                    if(std::isfinite(b->value)&&std::isfinite(b->heldDownSecs)) {
                        const bool down=b->value>0.0f, fresh=b->heldDownSecs==0.0f;
                        const auto route=router.Event(kt,static_cast<unsigned>(b->idCode),down,fresh,pad);
                        consume=route.consume;
                        if(!b->disabled&&e->status!=RE::InputEvent::Status::kStop) {
                            if(kt)Enqueue(kt,route.key);
                            if(!consume&&token&&static_cast<unsigned>(b->idCode)==Controller::Stick(pad)&&(!down||fresh)) {
                                save|=latch.Event(token,down);
                            }
                        }
                    }else consume=kt!=0;
                } else if(kt&&e->eventType==RE::InputEvent::EventType::kThumbstick)consume=true;
            }
            if(!consume) {
                if(!first)first=e;
                if(last)links.Link(last,e);
                last=e;
            }
        }
        if(last)links.Link(last,nullptr);
        routeGuard.unlock();
        // An entirely owned queue is intentionally not forwarded; other
        // menus and ordinary input retain their original processing path.
        if(first||!head)forward(self,first);
        if(save&&scope.load()==token)pendingSave.store(token);
    }
    inline bool Executable(const void* p) {
        MEMORY_BASIC_INFORMATION m{};
        if(!p||!VirtualQuery(p,&m,sizeof(m))||m.State!=MEM_COMMIT||
            (m.Protect&(PAGE_GUARD|PAGE_NOACCESS))) return false;
        const auto protect=m.Protect&0xff;
        return protect==PAGE_EXECUTE||protect==PAGE_EXECUTE_READ||
            protect==PAGE_EXECUTE_READWRITE||protect==PAGE_EXECUTE_WRITECOPY;
    }
    inline bool Install(RE::UI* ui) {
        if(installed) return true;
        if(!ui) return false;
        auto* receiver=static_cast<Receiver*>(ui);
        auto** table=*reinterpret_cast<void***>(receiver);
        if(!table) return false;
        auto** slot=&table[1]; // BSInputEventReceiver::PerformInputProcessing
        MEMORY_BASIC_INFORMATION m{};
        if(!VirtualQuery(slot,&m,sizeof(m))||m.State!=MEM_COMMIT||
            (m.Protect&(PAGE_GUARD|PAGE_NOACCESS))) return false;
        auto* expected=*slot;
        auto* replacement=reinterpret_cast<void*>(&Hook);
        if(expected==replacement||!Executable(expected)) return false;
        DWORD previous=0;
        if(!VirtualProtect(slot,sizeof(void*),PAGE_READWRITE,&previous)) return false;
        original.store(reinterpret_cast<Original>(expected));
        uiReceiver.store(receiver);
        auto* found=InterlockedCompareExchangePointer(reinterpret_cast<PVOID volatile*>(slot),replacement,expected);
        DWORD ignored=0;
        if(!VirtualProtect(slot,sizeof(void*),previous,&ignored))
            REX::WARN("CC/NATIVE could not restore original vtable page protection");
        installed=found==expected;
        if(!installed) {original.store(nullptr);uiReceiver.store(nullptr);}
        return installed;
    }
}
