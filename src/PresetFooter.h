// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Probe.h"
#include "PresetNavigation.h"
namespace CC::Preset {
    template<class V> bool NoModal(const V& main) {
        for(const char* name:{"CompletePopup_mc","ConfirmPresetSave_mc","ConfirmPresetLoad_mc","ConfirmDestroy_mc"}) {
            V dialog;
            if(!Probe::Object(main,name,dialog)||Probe::Boolean(dialog,"active")!=false) return false;
        }
        return true;
    }
    template<class V> Controller::Pad PadMode(const V& main) {return Controller::FromUI(Probe::Number(main,"uiController").value_or(-1));}
    template<class V> bool Ready(const V& main) {
        return Probe::Role(main)==Probe::FrameRole::Preset&&Probe::PresetCallbacksReady(main)&&
            NoModal(main);
    }
    template<class V> bool Active(const V& main) {
        return Ready(main)&&PadMode(main)!=Controller::Pad::None;
    }
    template<class V> List ReadList(const V& list) {
        return {Probe::Number(list,"entryCount").value_or(0),
            Probe::Number(list,"selectedIndex").value_or(-1),
            Probe::Boolean(list,"initialized")==true&&Probe::Boolean(list,"visible")==true&&
            Probe::Boolean(list,"disableInput")==false&&Probe::Boolean(list,"disableSelection")==false};
    }
    template<class V> Group CurrentGroup(const V& stage) {
        V focus;
        if(!Probe::Object(stage,"focus",focus)) return Group::None;
        for(int i=0;i<5;++i) {
            const auto name=Probe::Id(focus,"name");
            if(name=="ModPresetList_mc") return Group::Mod;
            if(name=="UserPresetList_mc") return Group::User;
            V parent;
            if(!Probe::Object(focus,"parent",parent)) break;
            focus=parent;
        }
        return Group::None;
    }
    // Native list indices can both remain selected after rebuilding a subtab.
    // Only the actual focused local list owns deletion; ambiguous ownership fails closed.
    template<class V> bool RepairDelete(V& main) {
        if(!Ready(main))return false;
        V page,stage,user,bar,manager;
        if(!Probe::Object(main,"PresetPage_mc",page)||!Probe::Object(main,"stage",stage)||
           !Probe::Object(main,"ButtonBar_mc",bar)||!Probe::Object(bar,"MyButtonManager",manager))return false;
        Probe::Object(page,"UserPresetList_mc",user);
        const auto local=ReadList(user);
        const bool allow=CurrentGroup(stage)==Group::User&&Available(local)&&local.index>=0&&local.index<local.count;
        const auto count=Probe::Number(manager,"NumButtons").value_or(0);
        for(int i=0;i<count&&i<static_cast<int>(Probe::kMaxButtons);++i) {
            V button;
            if(!Probe::Indexed(manager,"GetButtonByIndex",static_cast<unsigned>(i),button)||
               Probe::FooterText(button,"Label_mc","LabelInstance_mc","Label_tf")!="DELETE PRESET")continue;
            bool changed=false;
            if(Probe::Boolean(button,"Enabled")!=allow)changed=button.SetMember("Enabled",V(allow))||changed;
            if(Probe::Boolean(button,"Visible")!=allow)changed=button.SetMember("Visible",V(allow))||changed;
            if(changed)bar.Invoke("RefreshButtons");
            return changed;
        }
        return false;
    }
    // Recover missing focus/selection using the stock list/selection events.
    // Stock MoveSelection handles boundaries, scrolling and UI sounds.
    template<class V> bool FocusList(V& main,V& list) {
        if(!Active(main)) return false;
        V page,stage,mod,user;
        if(!Probe::Object(main,"PresetPage_mc",page)||!Probe::Object(main,"stage",stage)) return false;
        Probe::Object(page,"ModPresetList_mc",mod);
        Probe::Object(page,"UserPresetList_mc",user);
        const auto m=ReadList(mod),u=ReadList(user);
        const auto focused=CurrentGroup(stage),chosen=Choose(focused,m,u);
        if(chosen==Group::None) return false;
        list=chosen==Group::Mod?mod:user;
        const auto meta=chosen==Group::Mod?m:u;
        bool changed=false;
        if(focused!=chosen) {
            if(!stage.SetMember("focus",list)) return false;
            changed=true;
        }
        const auto initial=InitialIndex(meta);
        if(initial<0) return false;
        if(meta.index!=initial) {
            if(!list.SetMember("selectedIndex",V(static_cast<std::int32_t>(initial)))) return false;
            changed=true;
        }
        if(changed) main.Invoke("UpdateButtons");
        return true;
    }
    template<class V> bool Move(V& main,V& event,int direction) {
        if(direction==0) return false;
        V list;
        if(!FocusList(main,list)) return false;
        V fn;
        if(!list.GetMember("MoveSelection",&fn)||static_cast<int>(fn.GetType())!=11) return false;
        // Don't let the stock focused list process this same key twice.
        if(!event.Invoke("stopImmediatePropagation")) return false;
        const V args[]={V(static_cast<std::int32_t>(direction))};
        return list.Invoke("MoveSelection",nullptr,args,1);
    }
    template<class V> bool RefreshFooter(V& main,bool saveAvailable) {
        if(!Active(main)) return false;
        V bar,manager;
        if(!Probe::Object(main,"ButtonBar_mc",bar)||!Probe::Object(bar,"MyButtonManager",manager)) return false;
        const auto count=Probe::Number(manager,"NumButtons").value_or(0);
        bool changed=false;
        for(int i=0;i<count&&i<static_cast<int>(Probe::kMaxButtons);++i) {
            V button,holder,instance;
            if(!Probe::Indexed(manager,"GetButtonByIndex",static_cast<unsigned>(i),button)||
                Probe::Boolean(button,"Visible")!=true||Probe::Boolean(button,"Enabled")!=true) continue;
            const auto label=Probe::FooterText(button,"Label_mc","LabelInstance_mc","Label_tf");
            const auto pad=PadMode(main),other=pad==Controller::Pad::Xbox?Controller::Pad::PlayStation:Controller::Pad::Xbox;
            const auto glyph=Glyph(label,saveAvailable,pad);
            const auto existing=Probe::FooterText(button,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf");
            if(glyph.empty()||existing==glyph||(!Blank(existing)&&existing!=Glyph(label,saveAvailable,other)))continue;
            // Both labels have native ConsoleButton clips in Diagnostic 1.
            if(!Probe::Named(button,"ConsoleButton_mc",holder)) continue;
            if(!Probe::Named(holder,"ButtonInstance_mc",instance)) instance=holder;
            const V args[]={V(glyph.data())};
            if(instance.Invoke("SetText",nullptr,args,1)) {
                const auto actual=Probe::FooterText(button,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf");
                changed|=actual==glyph;
            }
        }
        if(changed) bar.Invoke("RefreshButtons");
        return changed;
    }
}
