// SPDX-License-Identifier: GPL-3.0-only
#include "PresetFooter.h"
#include "DialogFooter.h"
#include "KeyboardUI.h"
#include "PresetSubtabs.h"
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <variant>
#include <vector>
using namespace CC::Preset;
static void check(bool x,const char* msg) {if(!x){std::cerr<<msg<<'\n';std::exit(1);}}
// Mock the same public member/method surface observed in the runtime log.
struct Node;
struct V {
    using Data=std::variant<std::monostate,bool,std::int32_t,std::uint32_t,double,std::string,std::shared_ptr<Node>>;
    Data data;
    V()=default;
    V(bool v):data(v){}
    V(std::int32_t v):data(v){}
    V(std::uint32_t v):data(v){}
    V(double v):data(v){}
    V(const char* v):data(std::string(v)){}
    V(std::shared_ptr<Node> v):data(std::move(v)){}
    bool IsObject()const{return std::holds_alternative<std::shared_ptr<Node>>(data);}
    bool IsDisplayObject()const{return IsObject();}
    bool IsInt()const{return std::holds_alternative<std::int32_t>(data);}
    bool IsUInt()const{return std::holds_alternative<std::uint32_t>(data);}
    bool IsBoolean()const{return std::holds_alternative<bool>(data);}
    bool IsNumber()const{return std::holds_alternative<double>(data);}
    bool IsString()const{return std::holds_alternative<std::string>(data);}
    std::int32_t GetInt()const{return std::get<std::int32_t>(data);}
    std::uint32_t GetUInt()const{return std::get<std::uint32_t>(data);}
    bool GetBoolean()const{return std::get<bool>(data);}
    double GetNumber()const{return std::get<double>(data);}
    const char* GetString()const{return std::get<std::string>(data).c_str();}
    Node& N()const{return *std::get<std::shared_ptr<Node>>(data);}
    int GetType()const;
    bool GetMember(const char*,V*)const;
    bool SetMember(const char*,const V&);
    bool Invoke(const char*,V* out=nullptr,const V* args=nullptr,std::size_t count=0);
};
struct Node {
    std::map<std::string,V> fields;
    std::vector<V> buttons,children;
    int calls=0, type=8, draws=0;
};
int V::GetType()const{return IsObject()?N().type:0;}
bool V::GetMember(const char* k,V* out)const{
    if(!IsObject())return false;
    if(std::string_view(k)=="numChildren"&&!N().children.empty()){*out=V(static_cast<std::uint32_t>(N().children.size()));return true;}
    auto it=N().fields.find(k);
    if(it==N().fields.end())return false;
    *out=it->second;return true;
}
bool V::SetMember(const char* k,const V& v){
    if(!IsObject())return false;
    N().fields[k]=v;return true;
}
bool V::Invoke(const char* method,V* out,const V* args,std::size_t count){
    if(!IsObject())return false;
    const std::string_view name(method);
    if(name=="GetButtonByIndex"&&out&&count==1&&args[0].GetUInt()<N().buttons.size()){
        *out=N().buttons[args[0].GetUInt()];return true;
    }
    if(name=="addChild"&&count==1){N().children.push_back(args[0]);return true;}
    if(name=="getChildAt"&&out&&count==1&&args[0].GetUInt()<N().children.size()){*out=N().children[args[0].GetUInt()];return true;}
    if(name=="getChildByName"&&out&&count==1){
        for(auto& c:N().children){V n;if(c.GetMember("name",&n)&&n.IsString()&&std::string_view(n.GetString())==args[0].GetString()){*out=c;return true;}}return false;
    }
    if(name=="removeChild"&&count==1){
        for(auto it=N().children.begin();it!=N().children.end();++it) {
            if(&it->N()==&args[0].N()){N().children.erase(it);return true;}
        }
        return false;
    }
    if(name=="globalToLocal"&&out&&count==1){*out=args[0];return true;}
    if(name=="hasEventListener"&&out&&count==1){V listener;*out=V(GetMember("listener",&listener)&&listener.IsString()&&std::string_view(listener.GetString())==args[0].GetString());return true;}
    if(name=="dispatchEvent"&&count==1){++N().calls;return true;}
    if(name=="getTextFormat"&&out)return GetMember("defaultTextFormat",out);
    if(name=="setTextFormat"&&count==1){++N().calls;return SetMember("appliedFormat",args[0]);}
    if(name=="SetPlayerName"&&count==1){V field;if(!GetMember("InputUserName_tf",&field))return false;++N().calls;return field.SetMember("text",args[0]);}
    if(name=="EndEditText"||name=="CancelEditText"){++N().calls;return SetMember("enteringText",V(false));}
    if(name=="drawRect"){++N().draws;return true;}
    if(name=="beginFill"||name=="endFill"||name=="lineStyle"||name=="moveTo"||name=="lineTo"||name=="drawCircle"||name=="clear")return true;
    if(name=="SetText"&&count==1){
        V field;
        return (GetMember("ConsoleButton_tf",&field)||GetMember("PCButton_tf",&field))&&field.SetMember("text",args[0]);
    }
    if(name=="ProcessUserEvent"&&count==2&&args[0].IsString()&&std::string_view(args[0].GetString())=="Accept"&&
       args[1].IsBoolean()&&!args[1].GetBoolean()) {++N().calls;return true;}
    if(name=="MoveSelection"&&count==1){
        auto index=CC::Probe::Number(*this,"selectedIndex").value_or(0);
        N().calls++;
        return SetMember("selectedIndex",V(index+args[0].GetInt()));
    }
    if(name=="stopImmediatePropagation"||name=="UpdateButtons"||name=="RefreshButtons"){
        ++N().calls;return true;
    }
    return false;
}
V Obj(std::initializer_list<std::pair<const std::string,V>> fields={}){
    auto n=std::make_shared<Node>();n->fields=fields;return V(n);
}
V Button(const char* label,const char* glyph) {
    return Obj({{"Visible",true},{"Enabled",true},
        {"PCButton_mc",Obj({{"ButtonInstance_mc",Obj({{"PCButton_tf",Obj({{"text","E"}})}})}})},
        {"Label_mc",Obj({{"LabelInstance_mc",Obj({{"Label_tf",Obj({{"text",label}})}})}})},
        {"ConsoleButton_mc",Obj({{"ButtonInstance_mc",Obj({{"ConsoleButton_tf",Obj({{"text",glyph}})}})}})}});
}
struct Root {
    bool nativeDonor=true;
    bool GetVariable(V*,const char*) {return false;}
    void CreateObject(V* out,const char* cls,const V* args=nullptr,std::uint32_t count=0) {
        const std::string_view name(cls);
        if(name=="flash.geom.Point"&&count==2)*out=Obj({{"x",args[0]},{"y",args[1]}});
        else if(name=="flash.display.Sprite")*out=Obj({{"graphics",Obj()}});
        else if(name=="ChargenMenu_fla.TraitsTab_131"&&nativeDonor) {
            auto field=Obj({{"nativeDonor",true},{"embedFonts",true},{"defaultTextFormat",Obj({{"font","$NB_Grotesk_Semibold"}})}});
            *out=Obj({{"text_tf",field}});out->N().children.push_back(field);
        } else if(name=="flash.text.TextField"||name=="flash.text.TextFormat"||name=="flash.events.MouseEvent")*out=Obj();
        else *out=V{};
    }
};
void KeyboardAdapterTests(){
    namespace K=CC::Keyboard;
    Root root;
    V stage=Obj({{"stageWidth",1920.0},{"stageHeight",1080.0}});
    V main=Obj({{"stage",stage}});
    K::Model model;model.Open(K::Kind::Filename,"Preset_1",64);
    K::Font font;
    check(K::Show(&root,main,model,font),"create private overlay");
    V shade,panel,draft;
    check(K::Child(main,K::kOverlay,shade)&&K::Child(shade,"CCKeyboardPanel",panel)&&K::Child(panel,"CCDraft",draft),"find generated overlay");
    V applied, color;
    check(draft.GetMember("appliedFormat",&applied)&&draft.GetMember("textColor",&color)&&color.GetUInt()==0xe5eef2,"native font format and explicit color applied");
    check(CC::Probe::Boolean(draft,"nativeDonor")==true,"actual native donor field used");
    V key,after,updated;
    check(K::Child(panel,K::Cell(1,0).c_str(),key),"find key");
    const auto originalCalls=key.N().calls;
    model.row=2;model.col=1;
    check(K::Repaint(&root,main,model,font)&&K::Child(panel,K::Cell(1,0).c_str(),after)&&
        &key.N()==&after.N()&&after.N().calls==originalCalls,"highlight-only repaint never touches text");
    model.draft="Edited";model.upper=true;
    check(K::Repaint(&root,main,model,font),"redraw keyboard");
    std::string text;
    check(K::Child(panel,"CCDraft",updated)&&&updated.N()!=&draft.N()&&K::Text(updated,text)&&text=="Edited |"&&updated.N().calls==1,"changed draft freshly styled once");
    check(K::Child(panel,K::Cell(1,0).c_str(),after)&&&key.N()!=&after.N()&&K::Text(after,text)&&text=="Q","case uses fresh field");
    check(font.donorClass=="ChargenMenu_fla.TraitsTab_131","donor resolution cached");
    check(K::Remove(main)&&main.N().children.empty(),"remove overlay on close");
    root.nativeDonor=false;
    K::Font fallback;
    model.draft="Ab9";model.upper=false;
    check(K::Show(&root,main,model,fallback)&&fallback.donorProbed&&fallback.donorClass.empty(),"no donor uses vector fallback");
    check(K::Child(main,K::kOverlay,shade)&&K::Child(shade,"CCKeyboardPanel",panel)&&K::Child(panel,"CCDraft",draft),"vector draft");
    V marker;
    V vectorGraphics;
    check(K::Child(draft,K::LabelMarker("Ab9 |").c_str(),marker)&&
        draft.GetMember("graphics",&vectorGraphics)&&vectorGraphics.N().draws>10,"vector fallback draws readable glyph geometry");
    check(K::PixelGlyph('A')!=K::PixelGlyph('a')&&K::PixelGlyph('9')!=K::PixelGlyph('?'),"fallback distinguishes case and digits");
    for(int row=0;row<6;++row)for(const auto& keyLabel:model.Row(row))for(char ch:keyLabel)
        check(ch=='?'||K::PixelGlyph(ch)!=K::PixelGlyph('?'),"fallback covers every keyboard character");
    check(K::Repaint(&root,main,model,fallback)&&K::Child(panel,"CCDraft",after)&&&after.N()==&draft.N(),"vector text also unchanged on navigation");
    K::Remove(main);
    root.nativeDonor=true;model.draft="Edited";
    V field=Obj({{"text","Preset_1"},{"width",600.0},{"height",38.0},{"x",100.0},{"y",110.0},
        {"defaultTextFormat",Obj({{"font","$NB_Grotesk_Semibold"}})},{"embedFonts",true}}),
        owner=Obj({{"enteringText",false}});
    check(K::NativeFont(field).name=="$NB_Grotesk_Semibold"&&K::NativeFont(field).embedded,"native font copied");
    check(K::Hint(&root,owner,field,CC::Controller::Pad::PlayStation),"create L3 hint");
    V hint,stick;
    check(K::Child(owner,K::kHint,hint)&&K::Child(hint,"CCStick",stick)&&K::Text(stick,text)&&text=="L3","PS L3 prompt");
    check(K::Hint(&root,owner,field,CC::Controller::Pad::Xbox)&&K::Child(owner,K::kHint,hint)&&K::Child(hint,"CCStick",stick)&&K::Text(stick,text)&&text=="LS","Xbox LS prompt");
    K::RemoveHint(owner);check(owner.N().children.empty(),"cleanup hint");
    model.pad=CC::Controller::Pad::Xbox;
    check(K::Show(&root,main,model,K::NativeFont(field))&&K::Child(main,K::kOverlay,shade)&&K::Child(shade,"CCKeyboardPanel",panel)&&K::Child(panel,"CCXbox0",stick)&&K::Text(stick,text)&&text=="A","Xbox keyboard hints");
    K::Remove(main);
    check(K::Commit(K::Kind::Filename,owner,field,model)&&K::Text(field,text)&&text=="Edited"&&owner.N().calls==0,"apply preset filename without confirm");
    model.Open(K::Kind::Name,"Vexen",26);owner.SetMember("enteringText",V(true));
    check(K::Commit(K::Kind::Name,owner,field,model)&&K::Text(field,text)&&text=="Vexen"&&owner.N().calls==1,"name uses native edit commit");
    owner.SetMember("enteringText",V(true));
    check(K::Cancel(K::Kind::Name,owner)&&owner.N().calls==2,"native cancel edit");
    // Native name field is populated before the Finish popup opens. It
    // clears during native StartTextEntry; that is not a new player name.
    V closure=Obj();closure.N().type=11;
    V nameField=Obj({{"text","Aria"}});
    V nameOwner=Obj({{"InputUserName_tf",nameField},{"EndEditText",closure},{"CancelEditText",closure},
        {"SetPlayerName",closure},{"enteringText",false}});
    V complete=Obj({{"active",false},{"EnterName_mc",nameOwner}});
    V menu=Obj({{"CompletePopup_mc",complete}});
    V resolvedOwner,resolvedField;
    K::NameMemory memory;
    check(K::ResolveEditor(menu,resolvedOwner,resolvedField)==K::Kind::None,"inactive name dialog not an editor");
    K::ObserveName(menu,memory);
    check(memory.saved=="Aria","remember name before Finish opens");
    complete.SetMember("active",V(true));
    nameOwner.SetMember("enteringText",V(true));
    nameField.SetMember("text",V(""));
    check(K::ResolveEditor(menu,resolvedOwner,resolvedField)==K::Kind::Name,"active name dialog recognized");
    K::ObserveName(menu,memory);
    check(K::NameDraft(resolvedOwner,memory,"")=="Aria","native edit cleared text; initial draft restored");
    nameField.SetMember("text",V("Uncommitted"));
    K::ObserveName(menu,memory);
    check(memory.saved=="Aria","in-progress edit never replaces original name");
    check(K::NameDraft(nameOwner,memory,"Typed")=="Typed","physical draft preserved");
    nameOwner.SetMember("OrigName",V("Nova"));
    check(K::NameDraft(nameOwner,memory,"")=="Nova","exposed original name preferred");
    nameField.SetMember("text",V(""));
    check(K::Cancel(K::Kind::Name,nameOwner)&&K::RestoreNameIfBlank(nameOwner,nameField,memory)&&K::Text(nameField,text)&&text=="Aria",
        "native cancel restores remembered display name if blank");
    check(!K::RestoreNameIfBlank(nameOwner,nameField,memory),"do not overwrite nonempty name on cancel");
    nameField.SetMember("text",V("Vexen"));
    K::ObserveName(menu,memory);
    check(memory.saved=="Vexen","native nonediting rename updates cache");

}
void AdapterTests(){
    using namespace CC::Probe;
    V mod=Obj({{"name","ModPresetList_mc"},{"entryCount",std::int32_t(3)},{"selectedIndex",std::int32_t(-1)},
        {"initialized",true},{"visible",true},{"disableInput",false},{"disableSelection",false}});
    V closure=Obj();closure.N().type=11;mod.SetMember("MoveSelection",closure);
    V user=Obj({{"name","UserPresetList_mc"},{"entryCount",std::int32_t(1)},{"selectedIndex",std::int32_t(0)},
        {"initialized",true},{"visible",true},{"disableInput",false},{"disableSelection",false}});
    V page=Obj({{"ModPresetList_mc",mod},{"UserPresetList_mc",user}});
    V stage=Obj();
    V load=Button("LOAD PRESET"," "),save=Button("SAVE PRESET"," "),other=Button("DELETE PRESET","b");
    V manager=Obj({{"NumButtons",std::int32_t(3)}});manager.N().buttons={load,save,other};
    V bar=Obj({{"MyButtonManager",manager}});
    V modal=Obj({{"active",false}});
    V main=Obj({{"currentFrameLabel","PresetPage"},{"uiController",std::int32_t(3)},
        {"PresetPage_mc",page},{"stage",stage},{"ButtonBar_mc",bar},
        {"GetDirectoryListing",closure},{"GetDocumentsDirectory",closure},{"GetExecutableDirectory",closure},
        {"ConfirmPresetSave_mc",modal},{"ConfirmPresetLoad_mc",Obj({{"active",false}})},
        {"ConfirmDestroy_mc",Obj({{"active",false}})},{"CompletePopup_mc",Obj({{"active",false}})}});
    V list,event=Obj();
    check(FocusList(main,list)&&CurrentGroup(stage)==Group::Mod,"adapter recovers stock list focus");
    check(Number(mod,"selectedIndex")==0,"adapter selects initial item");
    check(Move(main,event,1)&&Number(mod,"selectedIndex")==1&&event.N().calls==1&&mod.N().calls==1,"native move exactly once");
    check(RefreshFooter(main,false),"load glyph independently of save input");
    check(FooterText(load,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")=="a","load cross glyph");
    check(FooterText(save,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")==" ","no inoperative save glyph");
    check(RefreshFooter(main,true)&&FooterText(save,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")=="f","save L3 glyph");
    check(!RefreshFooter(main,true)&&FooterText(other,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")=="b","existing glyph untouched");
    check(RepairDelete(main)&&Boolean(other,"Visible")==false&&Boolean(other,"Enabled")==false,"mod selected with stale local index: delete hidden");
    stage.SetMember("focus",user);
    check(RepairDelete(main)&&Boolean(other,"Visible")==true&&Boolean(other,"Enabled")==true,"local selection restores delete");
    stage.SetMember("focus",mod);
    check(RepairDelete(main)&&Boolean(other,"Visible")==false,"return to mod hides delete");
    main.SetMember("uiController",V(std::int32_t(1)));
    check(RefreshFooter(main,true)&&FooterText(load,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")=="A"&&FooterText(save,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")=="H","Xbox A and LS native glyphs");
    main.SetMember("uiController",V(std::int32_t(3)));
    // Only a unique sibling pair of visible static tab controls can be invoked.
    V tabs=Obj(),faces=Obj({{"listener","click"}}),bodies=Obj({{"listener","click"}});
    faces.N().children={Obj({{"type","dynamic"},{"text","FACES"}})};
    bodies.N().children={Obj({{"type","dynamic"},{"text","BODIES"}})};
    tabs.N().children={faces,bodies};page.N().children={tabs};main.N().children={page};
    Root root;
    check(CC::Subtabs::Switch(main,&root,event,39)&&bodies.N().calls==1,"dispatch existing Bodies click");
    check(CC::Subtabs::Switch(main,&root,event,37)&&faces.N().calls==1,"dispatch existing Faces click");
    faces.N().children[0].SetMember("text",V("unrelated"));
    check(!CC::Subtabs::Switch(main,&root,event,37),"no supported pair leaves input unchanged");
    V confirm=Button("CONFIRM","a"),back=Button("BACK","d");
    confirm.SetMember("Visible",V(false));confirm.SetMember("Enabled",V(false));
    V dlgManager=Obj({{"NumButtons",std::int32_t(2)}});dlgManager.N().buttons={confirm,back};
    V dlgBar=Obj({{"MyButtonManager",dlgManager}});
    V loadDlg=Obj({{"active",true},{"ConfirmButtonBar_mc",dlgBar}});
    main.SetMember("ConfirmPresetLoad_mc",loadDlg);
    check(!CC::Dialog::RepairConfirm(main)&&Boolean(confirm,"Visible")==false,"informational dialog stays Back only");
    confirm.SetMember("Enabled",V(true));
    check(CC::Dialog::RepairConfirm(main)&&Boolean(confirm,"Visible")==true,"restore actionable confirm");
    check(!CC::Dialog::RepairConfirm(main),"no repeated redraw");
    loadDlg.SetMember("active",V(false));
    confirm.SetMember("Visible",V(false));
    check(!CC::Dialog::RepairConfirm(main),"closed dialog unaffected");
    modal.SetMember("ConfirmButtonBar_mc",dlgBar);
    modal.SetMember("active",true);
    check(CC::Dialog::RepairSaveConfirm(main)&&Boolean(confirm,"Visible")==true,"save dialog restore enabled confirm");
    check(!CC::Dialog::RepairSaveConfirm(main),"save repair idempotent");
    main.SetMember("uiController",V(std::int32_t(1)));
    check(CC::Dialog::RepairSaveConfirm(main)&&FooterText(confirm,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")=="A","save confirm Xbox A");
    main.SetMember("uiController",V(std::int32_t(3)));
    check(CC::Dialog::RepairSaveConfirm(main)&&FooterText(confirm,"ConsoleButton_mc","ButtonInstance_mc","ConsoleButton_tf")=="a","save confirm PS Cross");

    main.SetMember("uiController",V(std::int32_t(0)));
    modal.SetMember("ProcessUserEvent",closure);
    check(CC::Dialog::RepairSaveConfirm(main)&&FooterText(confirm,"PCButton_mc","ButtonInstance_mc","PCButton_tf")=="Enter","save confirms with Enter glyph");
    check(!CC::Dialog::RepairSaveConfirm(main),"Enter glyph idempotent");
    V enter=Obj({{"keyCode",std::int32_t(13)}}),letter=Obj({{"keyCode",std::int32_t(69)}});
    check(!CC::Dialog::SaveEnter(main,letter,true),"E remains a normal text key");
    check(CC::Dialog::SaveEnter(main,enter,false)&&modal.N().calls==0,"Enter press intercepted without saving");
    check(CC::Dialog::SaveEnter(main,enter,true)&&modal.N().calls==1,"Enter release invokes native save exactly once");
    main.SetMember("uiController",V(std::int32_t(3)));
    check(!CC::Dialog::SaveEnter(main,enter,true),"controller accept untouched");
    check(!Move(main,event,1)&&!RefreshFooter(main,true),"popup prevents access behind it");
    modal.SetMember("active",false);
    main.SetMember("uiController",V(std::int32_t(0)));
    check(!FocusList(main,list)&&!RefreshFooter(main,true),"keyboard untouched");
    main.SetMember("uiController",V(std::int32_t(3)));
    main.SetMember("currentFrameLabel",V("BodyPage"));
    check(!FocusList(main,list)&&!RefreshFooter(main,true),"other tabs untouched");
}
int main(){
    const List mod{3,1,true}, user{2,0,true}, empty{0,-1,false}, unselected{2,-1,true};
    check(Choose(Group::Mod,mod,user)==Group::Mod,"preserve mod focus");
    check(Choose(Group::User,mod,user)==Group::User,"preserve user focus");
    check(Choose(Group::None,empty,user)==Group::User,"user-only list");
    check(Choose(Group::None,mod,user)==Group::Mod,"default mod list");
    check(Choose(Group::User,mod,empty)==Group::Mod,"empty user list fallback");
    check(Choose(Group::None,empty,empty)==Group::None,"no entries");
    check(Choose(Group::User,mod,unselected)==Group::User,"recover missing selection");
    check(InitialIndex(unselected)==0&&InitialIndex(mod)==1,"selection recovery");
    check(Arrow(38)==-1&&Arrow(40)==1&&Arrow(37)==0,"vertical movement");
    check(Glyph("LOAD PRESET",true)=="a"&&Glyph("SAVE PRESET",true)=="f","native PS glyphs");
    check(Glyph("SAVE PRESET",false).empty()&&Glyph("FINISH",true).empty(),"no unavailable shortcut override");
    check(Blank(" ")&&Blank("")&&!Blank("x"),"don't replace existing mappings");
    Latch l;
    check(!l.Event(1,true),"press does not invoke");
    check(!l.Event(1,true),"repeat does not invoke");
    check(l.Event(1,false),"release invokes");
    check(!l.Event(1,false),"duplicate release inert");
    check(!l.Event(2,true)&&!l.Event(3,false),"scope change cancels");
    check(!l.Event(0,true)&&!l.Event(4,false),"inactive press ignored");
    check(!l.Event(4,true)&&!l.Event(0,false),"modal cancels");
    check(!l.Event(4,false),"release after modal inert");
    AdapterTests();KeyboardAdapterTests();
    std::cout<<"Preset navigation and GFx adapter tests passed\n";
}
