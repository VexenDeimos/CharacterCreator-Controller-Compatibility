// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 VexenDeimos
// Character Creator Controller Compatibility v1.0.0
#include "RE/U/UI.h"
#include "RE/S/ScaleformGFxASMovieRootBase.h"
#include "RE/S/ScaleformGFxFunctionHandler.h"
#include "RE/S/ScaleformGFxValue.h"
#include "Probe.h"
#include "PresetFooter.h"
#include "NativeInput.h"
#include "KeyboardUI.h"
#include "DialogFooter.h"
#include "PresetSubtabs.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

namespace {
    using Value=RE::Scaleform::GFx::Value;
    using MovieRoot=RE::Scaleform::GFx::ASMovieRootBase;
    using Clock=std::chrono::steady_clock;
    namespace P=CC::Probe;
    namespace Preset=CC::Preset;
    namespace Native=CC::Native;
    namespace Keyboard=CC::Keyboard;

    // Menu lifecycle signals are atomic. All GFx values remain on the
    // game's UI task/callback stack and are never retained across ticks.
    std::atomic_bool open{false};
    std::atomic_uint32_t epoch{0};
    std::uint32_t observedEpoch=0;
    std::uintptr_t rootIdentity=0, listenerTicket=0;
    unsigned attachMask=0;
    bool waitingLogged=false, rootLogged=false;
    bool footerLogged=false, subtabsLogged=false;
    Clock::time_point nextPoll{};
    Keyboard::Model keyboard;
    Keyboard::Font keyboardFont;
    Keyboard::Kind previousEditor=Keyboard::Kind::None;
    bool keyboardVisible=false, attempted=false;
    Keyboard::NameMemory nameMemory;

    void ResetKeyboard() {
        Native::SetKeyboard(false);keyboardVisible=false;attempted=false;
        previousEditor=Keyboard::Kind::None;keyboard={};nameMemory.Reset();
    }
    void CloseKeyboard(Value& main) {
        Native::SetKeyboard(false);
        Keyboard::Remove(main);
        keyboardVisible=false;keyboard={};
    }
    bool OpenKeyboard(Value& main,MovieRoot* gfx,Keyboard::Kind kind,Value& owner,Value& field) {
        const auto pad=Preset::PadMode(main);
        if(!Native::installed||kind==Keyboard::Kind::None||pad==CC::Controller::Pad::None)return false;
        if(kind==Keyboard::Kind::Name&&!Keyboard::Editing(owner))return false;
        attempted=true;
        std::string draft;
        if(!Keyboard::Text(field,draft))return false;
        if(kind==Keyboard::Kind::Name) {
            draft=Keyboard::NameDraft(owner,nameMemory,draft);
        }
        keyboard.Open(kind,draft,kind==Keyboard::Kind::Filename?64u:26u);
        keyboard.pad=pad;
        const auto font=Keyboard::NativeFont(field);
        keyboardFont=font;
        Keyboard::RemoveHint(owner);
        if(!Keyboard::Show(gfx,main,keyboard,keyboardFont)) {
            Keyboard::Remove(main);keyboard={};
            REX::WARN("CC/KEYBOARD overlay creation failed; original controls retained");
            return false;
        }
        keyboardVisible=true;Native::SetEligible(false);Native::SetKeyboard(true,pad);
        REX::INFO("CC/KEYBOARD style font={} embedded={} pad={} donor={}",font.name,font.embedded,static_cast<int>(pad),keyboardFont.donorClass.empty()?"vector":keyboardFont.donorClass);
        REX::INFO("CC/KEYBOARD open editor={}",kind==Keyboard::Kind::Name?"character":"preset");
        return true;
    }
    void ServiceKeyboard(Value& main,MovieRoot* gfx) {
        Value owner,field;
        const auto kind=Keyboard::ResolveEditor(main,owner,field);
        const auto pad=Preset::PadMode(main);
        const bool controller=pad!=CC::Controller::Pad::None;
        const bool editing=Keyboard::Editing(owner);
        if(kind!=previousEditor) {
            if(keyboardVisible)CloseKeyboard(main);
            previousEditor=kind;attempted=false;
        }
        if(keyboardVisible&&(!controller||pad!=keyboard.pad||kind!=keyboard.kind||(kind==Keyboard::Kind::Name&&!editing))) {
            // Genuine keyboard/mouse use may already be editing the stock
            // field. Discard only our private draft; don't overwrite text.
            CloseKeyboard(main);
            REX::INFO("CC/KEYBOARD closed on mode or editor change");
        }
        if(kind==Keyboard::Kind::Name&&!editing) {
            attempted=false;
        }
        if(keyboardVisible) {
            Native::SetKeyboard(true,pad);
            const auto token=Native::keyboardScope.load();
            for(const auto& request:Native::TakeKeys()) {
                if(!token||request.token!=token||!keyboardVisible)continue;
                const auto outcome=keyboard.Action(request.key);
                if(outcome==Keyboard::Outcome::Apply) {
                    if(Keyboard::Commit(kind,owner,field,keyboard)) {
                        if(kind==Keyboard::Kind::Name)nameMemory.Remember(keyboard.draft);
                        REX::INFO("CC/KEYBOARD applied editor={}",kind==Keyboard::Kind::Name?"character":"preset");
                        CloseKeyboard(main);
                        if(kind==Keyboard::Kind::Name)attempted=Keyboard::Editing(owner);
                    } else REX::WARN("CC/KEYBOARD native edit commit failed");
                } else if(outcome==Keyboard::Outcome::Cancel) {
                    const bool canceled=Keyboard::Cancel(kind,owner);
                    if(canceled&&kind==Keyboard::Kind::Name)Keyboard::RestoreNameIfBlank(owner,field,nameMemory);
                    CloseKeyboard(main);
                    if(canceled&&kind==Keyboard::Kind::Name)attempted=Keyboard::Editing(owner);
                    REX::INFO("CC/KEYBOARD canceled");
                } else if(!Keyboard::Repaint(gfx,main,keyboard,keyboardFont)) {
                    CloseKeyboard(main);REX::WARN("CC/KEYBOARD overlay redraw failed; original controls retained");
                }
            }
            return;
        }
        if(controller&&!attempted&&(kind==Keyboard::Kind::Filename||(kind==Keyboard::Kind::Name&&editing)))
            OpenKeyboard(main,gfx,kind,owner,field);
        if(kind!=Keyboard::Kind::None) {
            if(controller&&Native::installed&&!keyboardVisible&&Keyboard::StickReopens(kind)) {
                Keyboard::Hint(gfx,owner,field,pad);
            } else Keyboard::RemoveHint(owner);
        }
    }

    bool Resolve(Value& main, MovieRoot*& gfx) {
        if(!open.load()) return false;
        auto* ui=RE::UI::GetSingleton();
        if(!ui) return false;
        auto movie=ui->GetMenuMovie(RE::BSFixedString{"ChargenMenu"});
        if(!movie||!movie->asMovieRoot) return false;
        gfx=movie->asMovieRoot.get();
        Value root, body;
        return gfx->GetVariable(&root,"root1")&&P::Object(root,"Menu_mc",main)&&
            main.IsDisplayObject()&&P::Object(main,"BodyPage_mc",body)&&body.IsDisplayObject();
    }

    // A unique ticket makes old callbacks inert even if a UI implementation
    // caches its movie after close. Scaleform owns the listener references,
    // which are released with the stage. Only supported preset-list navigation is intercepted.
    class Listener final : public RE::Scaleform::GFx::FunctionHandler {
    public:
        void Call(const Params& params) override {
            const auto tag=reinterpret_cast<std::uintptr_t>(params.userData);
            const auto id=static_cast<unsigned>(tag&3u);
            if(!open.load()||observedEpoch!=epoch.load()||(tag>>2)!=listenerTicket||
                !params.args||params.argCount==0) return;
            Value main;MovieRoot* gfx=nullptr;
            if(!Resolve(main,gfx)||reinterpret_cast<std::uintptr_t>(gfx)!=rootIdentity||
                P::Role(main)==P::FrameRole::Unknown) return;
            if(id<2&&!keyboardVisible)Keyboard::ObserveName(main,nameMemory);
            const bool controller=P::Controller(main);
            if(!keyboardVisible&&id<2) {
                Value event=params.args[0];
                if(CC::Dialog::SaveEnter(main,event,id==1)) {
                    if(id==1)REX::INFO("CC/DIALOG native save Enter confirmation");
                    return;
                }
            }
            auto key=P::ReadKey(params.args[0],controller,P::IsEditing(main));
            if(!key) return;
            if(keyboardVisible&&Preset::PadMode(main)!=CC::Controller::Pad::None) {
                if((id&2u)==0) {Value event=params.args[0];event.Invoke("stopImmediatePropagation");}
                return;
            }
            // Only the capture-phase DOWN event is eligible for native list movement.
            // Actions and other menu controls remain stock.
            if(id==0&&Preset::Active(main)) {
                const int direction=Preset::Arrow(key->code);
                Value event=params.args[0];
                if(direction&&Preset::Move(main,event,direction)) {
                    Preset::RepairDelete(main);
                }
                else if(key->code==37||key->code==39) {
                    if(CC::Subtabs::Switch(main,gfx,event,key->code)) {
                        Preset::RepairDelete(main);
                        REX::INFO("CC/SUBTAB selected={}",key->code==37?"Faces":"Bodies");
                    }
                    else if(!subtabsLogged) {
                        subtabsLogged=true;
                        REX::INFO("CC/SUBTAB no unique supported Faces/Bodies control pair; native input unchanged");
                    }
                }
            }
            // All other events are forwarded unchanged.
        }
    };
    Listener* GetListener() {
        // Process lifetime matches the Scaleform callback owner model.
        static auto* instance=new Listener();
        return instance;
    }

    void Attach(MovieRoot* gfx,Value& stage) {
        if(!stage.IsObject()) return;
        for(unsigned id=0;id<4;++id) {
            const auto bit=1u<<id;
            if(attachMask&bit) continue;
            attachMask|=bit; // one attempt per listener on this live root
            Value callback;
            const auto tag=(listenerTicket<<2)|id;
            gfx->CreateFunction(&callback,GetListener(),reinterpret_cast<void*>(tag));
            bool attached=false;
            if(!callback.IsUndefined()) {
                const Value args[]={Value((id&1u)?"keyUp":"keyDown"),callback,Value((id&2u)==0),
                    Value(std::int32_t{1000}),Value(false)};
                attached=stage.Invoke("addEventListener",nullptr,args,5);
            }
            REX::INFO("CC/PROBE listener {} {} attached={}",(id&1u)?"keyUp":"keyDown",
                (id&2u)?"bubble":"capture",attached);
        }
    }

    void Tick() {
        if(!open.load()) {Native::SetEligible(false);if(keyboardVisible)ResetKeyboard();return;}
        const auto now=Clock::now();
        const auto current=epoch.load();
        if(observedEpoch!=current) {
            observedEpoch=current;rootIdentity=0;attachMask=0;waitingLogged=false;rootLogged=false;
            nextPoll={};Native::Reset();ResetKeyboard();footerLogged=false;subtabsLogged=false;
            ++listenerTicket;
        }
        if(now<nextPoll) return;
        nextPoll=now+std::chrono::milliseconds(50);
        Value main;MovieRoot* gfx=nullptr;
        if(!Resolve(main,gfx)) {Native::SetEligible(false);Native::SetKeyboard(false);return;}
        if(current!=epoch.load()||!open.load()) {Native::SetEligible(false);Native::SetKeyboard(false);return;}
        const auto identity=reinterpret_cast<std::uintptr_t>(gfx);
        if(rootIdentity!=identity) {
            rootIdentity=identity;attachMask=0;waitingLogged=false;rootLogged=false;++listenerTicket;
            Native::Reset();ResetKeyboard();Keyboard::Remove(main);footerLogged=false;subtabsLogged=false;
        }
        if(!rootLogged) {
            rootLogged=true;
            REX::INFO("CC/PROBE resolved root1.Menu_mc session={}",current);
        }

        Keyboard::ObserveName(main,nameMemory);
        if(P::PresetCallbacksReady(main)&&CC::Dialog::RepairConfirm(main))
            REX::INFO("CC/DIALOG restored enabled confirmation button");
        // Vanilla has no CharGenMenu directory callbacks. An active, verified
        // native name editor can be serviced independently of those callbacks.
        Value initialOwner,initialField;
        const auto initialEditor=Keyboard::ResolveEditor(main,initialOwner,initialField);
        if(P::PresetCallbacksReady(main)||initialEditor==Keyboard::Kind::Name)ServiceKeyboard(main,gfx);
        else {
            if(keyboardVisible)CloseKeyboard(main);
            previousEditor=Keyboard::Kind::None;attempted=false;
        }
        if(!keyboardVisible&&P::PresetCallbacksReady(main)&&CC::Dialog::RepairSaveConfirm(main))
            REX::INFO("CC/DIALOG restored save confirmation");
        const auto pad=Preset::PadMode(main);
        const bool active=Preset::Active(main)&&!keyboardVisible;
        Value owner,field;
        const auto editor=Keyboard::ResolveEditor(main,owner,field);
        const bool renameReady=!keyboardVisible&&pad!=CC::Controller::Pad::None&&
            P::PresetCallbacksReady(main)&&Keyboard::StickReopens(editor);
        Native::SetEligible((active||renameReady)&&Native::installed&&!keyboardVisible,pad);
        if(Native::TakeSave()) {
            if(renameReady) {
                OpenKeyboard(main,gfx,editor,owner,field);
            }
            else if(active) {
                Value page;
                if(P::Object(main,"PresetPage_mc",page)) {
                    const bool invoked=page.Invoke("onSavePreset");
                    Native::SetEligible(false);
                    REX::INFO("CC/PRESET native L3 Save Preset invoked={}",invoked);
                }
            }
        }
        if(active) {
            Value list;
            Preset::FocusList(main,list);
            if(Preset::RefreshFooter(main,Native::installed)&&!footerLogged) {
                footerLogged=true;
                REX::INFO("CC/PRESET native footer glyphs applied");
            }
        }
        if(!keyboardVisible)Preset::RepairDelete(main);
        // Keep the preset hint scoped to its dialog, and remove any legacy
        // name hint regardless of the state of the Finish popup.
        Value saveDialog,complete,enterName;
        if(P::Object(main,"ConfirmPresetSave_mc",saveDialog)&&P::Boolean(saveDialog,"active")!=true)Keyboard::RemoveHint(saveDialog);
        if(P::Object(main,"CompletePopup_mc",complete)&&
           P::Object(complete,"EnterName_mc",enterName))Keyboard::RemoveHint(enterName);
        // Do not create GFx functions before CharGenMenu's own preset
        // callbacks have initialized. Vanilla name handling remains independent.
        if(P::Role(main)==P::FrameRole::Unknown||attachMask==15u) return;
        if(!P::PresetCallbacksReady(main)) {
            if(!waitingLogged) {
                waitingLogged=true;
                REX::INFO("CC/PROBE waiting for original preset callbacks; no listener attached");
            }
            return;
        }
        Value stage;
        if(P::Object(main,"stage",stage)) Attach(gfx,stage);
    }

    class MenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
    public:
        static MenuSink* Get() {static MenuSink sink;return &sink;}
        RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent& event,
                    RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
            if(event.menuName=="ChargenMenu") {
                if(event.opening) {
                    const auto n=epoch.fetch_add(1)+1;
                    open.store(true);
                    REX::INFO("CC/LIFECYCLE OPEN session={}",n);
                } else {
                    open.store(false);
                    Native::scope.store(0);Native::pendingSave.store(0);Native::keyboardScope.store(0);
                    const auto n=epoch.fetch_add(1);
                    REX::INFO("CC/LIFECYCLE CLOSE session={} (listeners retired)",n);
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    void OnMessage(SFSE::MessagingInterface::Message* message) noexcept {
        if(!message||message->type!=SFSE::MessagingInterface::kPostLoad) return;
        auto* ui=RE::UI::GetSingleton();
        auto* tasks=SFSE::GetTaskInterface();
        if(!ui||!tasks) {
            REX::WARN("CC/PROBE UI or task interface unavailable; plugin remains inactive");
            return;
        }
        ui->RegisterSink(MenuSink::Get());
        REX::INFO("CC/NATIVE native UI input observer installed={}",Native::Install(ui));
        tasks->AddPermanentTask([]{Tick();});
        REX::INFO("CC/PROBE menu lifecycle and UI task registered");
    }
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* sfse) {
    SFSE::Init(sfse);
    REX::INFO("Character Creator Controller Compatibility v1.0.0 loading");
    const auto* messaging=SFSE::GetMessagingInterface();
    if(!messaging||!messaging->RegisterListener(OnMessage)) {
        REX::WARN("CC/PROBE could not register SFSE messaging listener");
        return false;
    }
    return true;
}
