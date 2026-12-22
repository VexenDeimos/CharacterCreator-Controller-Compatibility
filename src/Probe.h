// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 VexenDeimos
// Read-only, bounded Scaleform inspection. No game-specific addresses.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CC::Probe {
    enum class FrameRole { Unknown, Preset, Other };
    inline constexpr unsigned kMaxButtons=32, kMaxChildren=16, kMaxNodes=40, kMaxDepth=4;
    inline constexpr unsigned kMaxLines=120, kMaxKeys=512, kMaxSnapshots=96;

    template<class V> bool Object(const V& o, const char* key, V& out) {
        return o.IsObject() && o.GetMember(key,&out) && out.IsObject();
    }
    template<class V> std::optional<std::int32_t> Int(const V& v) {
        if (v.IsInt()) return v.GetInt();
        const double n=v.IsUInt()?static_cast<double>(v.GetUInt()):v.IsNumber()?v.GetNumber():std::numeric_limits<double>::quiet_NaN();
        if (!std::isfinite(n)||std::floor(n)!=n||n<(std::numeric_limits<std::int32_t>::min)()||
            n>(std::numeric_limits<std::int32_t>::max)()) return {};
        return static_cast<std::int32_t>(n);
    }
    template<class V> std::optional<std::int32_t> Number(const V& o,const char* k) {
        V v;
        if (!o.IsObject()||!o.GetMember(k,&v)) return {};
        return Int(v);
    }
    template<class V> std::optional<bool> Boolean(const V& o,const char* k) {
        V v;
        if (!o.IsObject()||!o.GetMember(k,&v)||!v.IsBoolean()) return {};
        return v.GetBoolean();
    }
    // Only identifiers from the Flash display hierarchy, never field text.
    inline std::string Identifier(const char* s) {
        if (!s) return {};
        std::string out;
        for (unsigned i=0;i<64 && s[i];++i) {
            auto c=static_cast<unsigned char>(s[i]);
            if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_')) return {};
            out+=static_cast<char>(c);
        }
        return out;
    }
    template<class V> std::string Id(const V& o,const char* k) {
        V v;
        return o.IsObject()&&o.GetMember(k,&v)&&v.IsString()?Identifier(v.GetString()):std::string{};
    }
    template<class V> std::string Frame(const V& main) {
        auto f=Id(main,"currentFrameLabel");
        if (f.empty()) f=Id(main,"currentLabel");
        return f;
    }
    template<class V> FrameRole Role(const V& main) {
        if (!main.IsDisplayObject()) return FrameRole::Unknown;
        const auto f=Frame(main);
        V page;
        if (f=="PresetPage") return Object(main,"PresetPage_mc",page)&&page.IsDisplayObject()?FrameRole::Preset:FrameRole::Unknown;
        if (f=="BiometricPage"||f=="BodyPage"||f=="FacePage"||f=="BackgroundPage"||f=="TraitsPage") {
            return Object(main,"BodyPage_mc",page)&&page.IsDisplayObject()?FrameRole::Other:FrameRole::Unknown;
        }
        return FrameRole::Unknown;
    }
    // Same readiness guard verified with Bare Frontier v0.1.8.
    template<class V> bool PresetCallbacksReady(const V& main) {
        V preset;
        if(!Object(main,"PresetPage_mc",preset)) return true;
        for(auto k:{"GetDocumentsDirectory","GetExecutableDirectory","GetDirectoryListing"}) {
            V v;
            if(!main.GetMember(k,&v)) return false;
            const auto type=static_cast<int>(v.GetType());
            if(type!=8&&type!=11) return false;
        }
        return true;
    }
    template<class V> bool IsEditing(const V& main) {
        for(const auto* name:{"CompletePopup_mc","ConfirmPresetSave_mc"}) {
            V dlg, enter;
            if (!Object(main,name,dlg)) continue;
            if (Boolean(dlg,"enteringText").value_or(false)) return true;
            if (Object(dlg,"EnterName_mc",enter)&&Boolean(enter,"enteringText").value_or(false)) return true;
        }
        return false;
    }
    template<class V> bool Controller(const V& main) {
        return Number(main,"uiController").value_or(0)>0;
    }
    template<class V> void Bools(std::string& line,const V& o,std::initializer_list<const char*> keys) {
        for(auto k:keys) if (auto v=Boolean(o,k)) {line+=" ";line+=k;line+=*v?"=true":"=false";}
    }
    template<class V> void Nums(std::string& line,const V& o,std::initializer_list<const char*> keys) {
        for(auto k:keys) if (auto v=Number(o,k)) {line+=" ";line+=k;line+="="+std::to_string(*v);}
    }
    template<class V> void Types(std::string& line,const V& o,std::initializer_list<const char*> keys) {
        for(auto k:keys) {
            V v; line+=" ";line+=k;line+=":";
            line+=o.IsObject()&&o.GetMember(k,&v)?std::to_string(static_cast<int>(v.GetType())):"absent";
        }
    }
    template<class V> bool Indexed(V& o,const char* method,unsigned index,V& out) {
        const V args[]={V(static_cast<std::uint32_t>(index))};
        return o.IsObject()&&o.Invoke(method,&out,args,1)&&out.IsObject();
    }
    template<class V> bool Named(V& o,const char* name,V& out) {
        if (Object(o,name,out)&&out.IsDisplayObject()) return true;
        auto count=Number(o,"numChildren").value_or(0);
        for(unsigned i=0;i<kMaxChildren&&count>0&&i<static_cast<unsigned>(count);++i) {
            if(Indexed(o,"getChildAt",i,out)&&out.IsDisplayObject()&&Id(out,"name")==name) return true;
        }
        return false;
    }
    // Read only the static footer's specific text fields (labels/glyphs), not
    // arbitrary text or text within list entries/name inputs.
    template<class V> std::string FooterText(V& button,const char* holder,const char* instance,const char* field) {
        V a,b,c,v;
        if(!Named(button,holder,a)) return {};
        if(!Named(a,instance,b)) b=a;
        if(!Named(b,field,c)||!c.GetMember("text",&v)||!v.IsString()||!v.GetString()) return {};
        std::string text;
        const char* s=v.GetString();
        for(unsigned i=0;i<64&&s[i];++i) {
            auto ch=static_cast<unsigned char>(s[i]);
            text+=(ch<32||ch==127)?' ':s[i];
        }
        return text;
    }
    struct Rows {
        std::vector<std::string> lines;
        unsigned nodes=0;
        void Add(std::string line) {if(lines.size()<kMaxLines) lines.push_back(std::move(line));}
    };
    template<class V> void Footer(V& bar,const std::string& prefix,Rows& rows) {
        V manager;
        std::string h=prefix;
        Nums(h,bar,{"uiController","uiPlatform","TotalWidth","numChildren"});
        if (!Object(bar,"MyButtonManager",manager)) {rows.Add(h+" manager=absent");return;}
        Nums(h,manager,{"NumButtons"});
        rows.Add(h);
        const auto count=Number(manager,"NumButtons").value_or(0);
        for(unsigned i=0;i<kMaxButtons&&count>0&&i<static_cast<unsigned>(count);++i) {
            V b;
            if(!Indexed(manager,"GetButtonByIndex",i,b)||!b.IsDisplayObject()) continue;
            auto l=prefix+"/button["+std::to_string(i)+"]";
            Bools(l,b,{"Visible","Enabled","visible"});
            Nums(l,b,{"uiController","uiPlatform"});
            const auto label=FooterText(b,"Label_mc","LabelInstance_mc","Label_tf");
            const auto pc=FooterText(b,"PCButton_mc","ButtonInstance_mc","PCButton_tf");
            const auto pad=FooterText(b,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf");
            if(!label.empty()) l+=" label="+label;
            if(!pc.empty()) l+=" pcGlyph="+pc;
            if(!pad.empty()) l+=" consoleGlyph="+pad;
            V clip;
            if(Named(b,"ConsoleButton_mc",clip)) {
                Bools(l,clip,{"visible"});
                if(auto f=Id(clip,"currentFrameLabel");!f.empty()) l+=" consoleFrame="+f;
            }
            Types(l,b,{"SetButtonData","RefreshButtonData","Data","KeyHelper"});
            rows.Add(std::move(l));
        }
    }
    template<class V> void DescribeField(V& obj,const std::string& path,unsigned depth,Rows& rows) {
        if(!obj.IsDisplayObject()||depth>kMaxDepth||rows.nodes>=kMaxNodes||rows.lines.size()>=kMaxLines) return;
        ++rows.nodes;
        std::string l=path;
        Bools(l,obj,{"visible","selectable","enteringText","tabEnabled","multiline"});
        Nums(l,obj,{"numChildren","maxChars","selectionBeginIndex","selectionEndIndex","caretIndex"});
        const auto type=Id(obj,"type");
        if(type=="input"||type=="dynamic") l+=" type="+type;
        Types(l,obj,{"StartTextEntry","EndEditText","CancelEditText"});
        rows.Add(std::move(l));
        auto n=Number(obj,"numChildren").value_or(0);
        if(depth==kMaxDepth) return;
        for(unsigned i=0;i<kMaxChildren&&n>0&&i<static_cast<unsigned>(n)&&rows.nodes<kMaxNodes;++i) {
            V child;
            if(!Indexed(obj,"getChildAt",i,child)||!child.IsDisplayObject()) continue;
            auto childName=Id(child,"name");
            DescribeField(child,path+"/"+std::to_string(i)+(childName.empty()?"":":"+childName),depth+1,rows);
        }
    }
    template<class V> std::vector<std::string> Capture(const V& main) {
        Rows rows;
        if(!main.IsDisplayObject()) return rows.lines;
        std::string head="Menu frame="+Frame(main);
        Nums(head,main,{"CurrentPage","uiController","uiPlatform"});
        V p;
        const bool preset=Object(main,"PresetPage_mc",p)&&p.IsDisplayObject();
        head+=preset?" presetUI=present":" presetUI=absent";
        rows.Add(std::move(head));
        V stage, focus;
        if(Object(main,"stage",stage)&&Object(stage,"focus",focus)) {
            auto l="focus="+Id(focus,"name");
            V parent;
            for(unsigned i=0;i<5&&Object(focus,"parent",parent);++i) {
                auto id=Id(parent,"name");if(!id.empty()) l+="/"+id;
                focus=parent;
            }
            rows.Add(std::move(l));
        } else rows.Add("focus=none/unavailable");
        if(preset) {
            std::string c="SFEE callbacks";
            Types(c,main,{"GetDirectoryListing","GetDocumentsDirectory","GetExecutableDirectory","LoadPreset","SavePreset","SaveNPCPreset","DeleteFile"});
            rows.Add(c);
            if(Role(main)==FrameRole::Preset) {
                std::string l="PresetPage_mc";
                Types(l,p,{"ProcessUserEvent","onLoadPreset","onSavePreset","onDeletePreset","IsPresetListActive","IsUserPresetListActive","InitFocus"});
                rows.Add(l);
                for(auto k:{"ModPresetList_mc","UserPresetList_mc"}) {
                    V list;std::string row=k;
                    if(Object(p,k,list)) {
                        Nums(row,list,{"entryCount","selectedIndex","scrollPosition","maxScrollPosition","itemsShown"});
                        Bools(row,list,{"visible","initialized","disableInput","disableSelection","stageScroll","wrapAround"});
                    } else row+=" missing";
                    rows.Add(std::move(row));
                }
            }
        }
        for(auto k:{"CompletePopup_mc","ConfirmPresetSave_mc","ConfirmPresetLoad_mc","ConfirmDestroy_mc"}) {
            V dlg;
            if(!Object(main,k,dlg)) continue;
            std::string l=k;
            Bools(l,dlg,{"active","enteringText","visible"});
            Types(l,dlg,{"ProcessUserEvent","StartTextEntry","EndEditText","CancelEditText"});
            rows.Add(std::move(l));
            // Inspect fields and hierarchy only while the matching modal is active.
            if(!Boolean(dlg,"active").value_or(Boolean(dlg,"visible").value_or(false))) continue;
            V field,b;
            if(Object(dlg,"EnterName_mc",field)) DescribeField(field,std::string(k)+"/EnterName_mc",0,rows);
            if(Object(dlg,"InputText_tf",field)) DescribeField(field,std::string(k)+"/InputText_tf",0,rows);
            if(Object(dlg,"ConfirmButtonBar_mc",b)) Footer(b,std::string(k)+"/ConfirmButtonBar_mc",rows);
        }
        V bar;
        if(Object(main,"ButtonBar_mc",bar)) Footer(bar,"ButtonBar_mc",rows);
        return rows.lines;
    }
    struct Key {std::int32_t code{},phase{-1},controller{-1},location{-1};};
    template<class V> std::optional<Key> ReadKey(const V& event,bool usingController,bool editing) {
        // No character codes, typed letters, digits or arbitrary text. Ignore
        // physical keyboard keys altogether while in a native text editor.
        if(editing&&!usingController) return {};
        auto n=Number(event,"keyCode");
        if(!n||*n<0||*n>65535) return {};
        const auto k=*n;
        const bool navigation=k==0||k==8||k==9||k==13||k==27||(k>=32&&k<=40)||k==45||k==46||
            (k>=112&&k<=123)||(k>=256&&k<=65535);
        if(!navigation) return {};
        return Key{k,Number(event,"eventPhase").value_or(-1),Number(event,"controllerIdx").value_or(-1),
                   Number(event,"keyLocation").value_or(-1)};
    }
    struct Budget {
        unsigned snapshots=0,keys=0;
        std::vector<std::string> previous;
        bool Snapshot(const std::vector<std::string>& current) {
            if(current.empty()||current==previous||snapshots>=kMaxSnapshots) return false;
            previous=current;++snapshots;return true;
        }
        bool Key() {if(keys>=kMaxKeys) return false;++keys;return true;}
        void Reset(){snapshots=0;keys=0;previous.clear();}
    };
}
