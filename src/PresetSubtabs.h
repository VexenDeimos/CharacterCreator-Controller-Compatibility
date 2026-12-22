// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "PresetFooter.h"
#include <cctype>
#include <array>
#include <vector>
namespace CC::Subtabs {
    inline int Label(std::string_view text) {
        if(text.size()>16)return 0;
        std::string s;
        for(unsigned char c:text) if(c!='$'&&c!=' '&&c!='\t')s+=static_cast<char>(std::toupper(c));
        return s=="FACES"?1:s=="BODIES"?2:0;
    }
    inline bool Siblings(const std::vector<unsigned>& a,const std::vector<unsigned>& b) {
        return a.size()>1&&a.size()==b.size()&&a.back()!=b.back()&&
            std::equal(a.begin(),a.end()-1,b.begin());
    }
    template<class V> struct Candidate {V target;std::vector<unsigned> path;const char* event=nullptr;};
    template<class V> const char* Event(V& obj) {
        for(const char* event:{"click","mouseUp","mouseDown"}) {
            const V args[]={V(event)};V result;
            if(obj.Invoke("hasEventListener",&result,args,1)&&result.IsBoolean()&&result.GetBoolean())return event;
        }
        return nullptr;
    }
    template<class V> struct Finder {
        std::array<std::vector<Candidate<V>>,2> candidates;
        unsigned visited=0;
        void Walk(V& obj,std::vector<unsigned> path,Candidate<V> prior) {
            if(++visited>160||path.size()>6||!obj.IsDisplayObject()||Probe::Boolean(obj,"visible")==false)return;
            const auto id=Probe::Id(obj,"name");
            // Do not inspect user preset entries, other pages, the footer,
            // or modals. Exact static labels only, never arbitrary text logs.
            if(id=="ModPresetList_mc"||id=="UserPresetList_mc"||id=="BodyPage_mc"||id=="FacePage_mc"||
                id=="BiometricPage_mc"||id=="TraitsPage_mc"||id=="BackgroundPage_mc"||
                id=="CompletePopup_mc"||id=="ConfirmPresetLoad_mc"||id=="ConfirmPresetSave_mc"||
                id=="ConfirmDestroy_mc"||id=="ButtonBar_mc")return;
            if(path.size()>1&&id!="PresetPage_mc") {
                if(const auto* event=Event(obj))prior={obj,path,event};
            }
            V text;
            if(prior.event&&Probe::Id(obj,"type")=="dynamic"&&obj.GetMember("text",&text)&&text.IsString()&&text.GetString()) {
                const int label=Label(text.GetString());
                if(label&&candidates[label-1].size()<8) {
                    auto& list=candidates[label-1];
                    if(std::none_of(list.begin(),list.end(),[&](const auto& c){return c.path==prior.path;}))list.push_back(prior);
                }
            }
            const auto count=Probe::Number(obj,"numChildren").value_or(0);
            for(int i=0;i<count&&i<32&&visited<160;++i) {
                V child;
                if(!Probe::Indexed(obj,"getChildAt",static_cast<unsigned>(i),child))continue;
                auto next=path;next.push_back(static_cast<unsigned>(i));Walk(child,std::move(next),prior);
            }
        }
        bool Find(V& main,Candidate<V>& faces,Candidate<V>& bodies) {
            Walk(main,{},{});
            unsigned pairs=0;
            for(const auto& f:candidates[0])for(const auto& b:candidates[1])
                if(Siblings(f.path,b.path)){faces=f;bodies=b;++pairs;}
            return pairs==1;
        }
    };
    template<class V,class Root> bool Switch(V& main,Root* gfx,V& event,int key) {
        if((key!=37&&key!=39)||!Preset::Active(main))return false;
        Finder<V> finder;Candidate<V> f,b;
        if(!finder.Find(main,f,b))return false;
        auto target=key==37?f:b;
        if(Probe::Boolean(target.target,"selected")==true)
            return event.Invoke("stopImmediatePropagation");
        V click;
        const V args[]={V(target.event),V(true),V(true)};
        gfx->CreateObject(&click,"flash.events.MouseEvent",args,3);
        if(!click.IsObject()||!event.Invoke("stopImmediatePropagation"))return false;
        const V dispatch[]={click};
        return target.target.Invoke("dispatchEvent",nullptr,dispatch,1);
    }
    // One bounded tree trace on first unsupported left/right input. Names and
    // structure only; no text, filenames, character names or arbitrary strings.
    template<class V,class Log> void Trace(V& obj,unsigned depth,unsigned& count,Log log) {
        if(count++>=80||depth>4||!obj.IsDisplayObject()||Probe::Boolean(obj,"visible")==false)return;
        const auto id=Probe::Id(obj,"name");
        if(id=="ModPresetList_mc"||id=="UserPresetList_mc"||id=="BodyPage_mc"||id=="FacePage_mc"||
           id=="CompletePopup_mc"||id=="ConfirmPresetSave_mc"||id=="ConfirmPresetLoad_mc")return;
        const auto n=Probe::Number(obj,"numChildren").value_or(0);
        log(depth,id,n);
        for(int i=0;i<n&&i<24&&count<80;++i){V child;if(Probe::Indexed(obj,"getChildAt",static_cast<unsigned>(i),child))Trace(child,depth+1,count,log);}
    }
}
