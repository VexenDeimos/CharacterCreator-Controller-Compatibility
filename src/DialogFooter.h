// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Probe.h"
#include "ControllerMode.h"
namespace CC::Dialog {
    // The same native load dialog is reused for informational messages
    // and callback-bearing load/delete confirmation. Its SetActive hides
    // Confirm when the callback is null, but never unhides it afterward.
    // Enabled is set by the original code to active && callback != null.
    template<class V> bool Restore(V& main,const char* dialogName,bool save=false) {
        V dialog,bar,manager;
        if(!Probe::Object(main,dialogName,dialog)||Probe::Boolean(dialog,"active")!=true||
           !Probe::Object(dialog,"ConfirmButtonBar_mc",bar)||!Probe::Object(bar,"MyButtonManager",manager))return false;
        const auto count=Probe::Number(manager,"NumButtons").value_or(0);
        for(int i=0;i<count&&i<static_cast<int>(Probe::kMaxButtons);++i) {
            V b;
            if(!Probe::Indexed(manager,"GetButtonByIndex",static_cast<unsigned>(i),b)||
                Probe::FooterText(b,"Label_mc","LabelInstance_mc","Label_tf")!="CONFIRM"||
                Probe::Boolean(b,"Enabled")!=true)continue;
            bool changed=false;
            if(Probe::Boolean(b,"Visible")==false)changed=b.SetMember("Visible",V(true));
            if(changed)bar.Invoke("RefreshButtons");
            const auto pad=Controller::FromUI(Probe::Number(main,"uiController").value_or(-1));
            if(save&&Probe::Number(main,"uiController")==0) {
                V holder,instance;
                const auto existingPC=Probe::FooterText(b,"PCButton_mc","ButtonInstance_mc","PCButton_tf");
                if(existingPC!="Enter"&&existingPC!="ENTER"&&existingPC!="enter"&&Probe::Named(b,"PCButton_mc",holder)) {
                    if(!Probe::Named(holder,"ButtonInstance_mc",instance))instance=holder;
                    const V args[]={V("Enter")};
                    if(instance.Invoke("SetText",nullptr,args,1)){bar.Invoke("RefreshButtons");changed=true;}
                }
            }
            const auto glyph=Controller::Accept(pad);
            const auto existing=Probe::FooterText(b,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf");
            if(!glyph.empty()&&existing!=glyph&&
               (existing.find_first_not_of(" ")==std::string::npos||existing=="A"||existing=="a")) {
                V holder,instance;
                if(Probe::Named(b,"ConsoleButton_mc",holder)) {
                    if(!Probe::Named(holder,"ButtonInstance_mc",instance))instance=holder;
                    const V args[]={V(glyph.data())};
                    if(instance.Invoke("SetText",nullptr,args,1)){bar.Invoke("RefreshButtons");changed=true;}
                }
            }
            return changed;
        }
        return false;
    }
    template<class V> bool RepairConfirm(V& main){return Restore(main,"ConfirmPresetLoad_mc");}
    template<class V> bool RepairSaveConfirm(V& main){return Restore(main,"ConfirmPresetSave_mc",true);}
    // Only an actual Enter key on the active native Save Preset dialog
    // can take this path. All other dialogs, controllers and text keys
    // retain their original behavior.
    template<class V> bool SaveEnter(V& main,V& event,bool release) {
        if(Probe::Number(main,"uiController")!=0||Probe::Number(event,"keyCode")!=13)return false;
        V dlg,fn;
        if(!Probe::Object(main,"ConfirmPresetSave_mc",dlg)||Probe::Boolean(dlg,"active")!=true||
           !dlg.GetMember("ProcessUserEvent",&fn)||(static_cast<int>(fn.GetType())!=8&&static_cast<int>(fn.GetType())!=11))return false;
        if(!event.Invoke("stopImmediatePropagation"))return false;
        if(release) {
            const V args[]={V("Accept"),V(false)};
            dlg.Invoke("ProcessUserEvent",nullptr,args,2);
        }
        return true;
    }
}
