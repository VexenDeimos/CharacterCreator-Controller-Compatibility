// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "KeyboardModel.h"
#include "KeyboardVectorText.h"
#include "Probe.h"
#include <cmath>

namespace CC::Keyboard {
inline constexpr auto kOverlay="CCNativeKeyboard";
template<class V> bool Fn(const V& obj,const char* name) {
    V fn;return obj.IsObject()&&obj.GetMember(name,&fn)&&
        (static_cast<int>(fn.GetType())==11||static_cast<int>(fn.GetType())==8);
}
template<class V> bool Text(const V& obj,std::string& text) {
    V val;
    if(!obj.IsObject()||!obj.GetMember("text",&val)||!val.IsString()||!val.GetString())return false;
    text=val.GetString();return text.size()<=1024;
}
// Read the same verified native name control even while Finish is closed.
// No menu callbacks are changed, so vanilla and physical keyboard input
// continue to use their original path.
template<class V> bool ResolveName(const V& main,V& owner,V& field,bool activeOnly) {
    V dlg;
    return Probe::Object(main,"CompletePopup_mc",dlg)&&
        (!activeOnly||Probe::Boolean(dlg,"active")==true)&&
        Probe::Object(dlg,"EnterName_mc",owner)&&Probe::Object(owner,"InputUserName_tf",field)&&
        field.IsDisplayObject()&&Fn(owner,"EndEditText")&&Fn(owner,"CancelEditText");
}
template<class V> Kind ResolveEditor(const V& main,V& owner,V& field) {
    V dlg;
    if(Probe::Object(main,"ConfirmPresetSave_mc",dlg)&&Probe::Boolean(dlg,"active")==true&&
        Probe::Object(dlg,"InputText_tf",field)&&field.IsDisplayObject()&&Fn(dlg,"EndEditText")) {
        owner=dlg;return Kind::Filename;
    }
    return ResolveName(main,owner,field,true)?Kind::Name:Kind::None;
}
template<class V> bool Editing(const V& owner){return Probe::Boolean(owner,"enteringText")==true;}
template<class V> void ObserveName(const V& main,NameMemory& memory) {
    V owner,field;std::string text;
    // Require a known non-editing state. Never remember an in-progress draft.
    if(ResolveName(main,owner,field,false)&&Probe::Boolean(owner,"enteringText")==false&&Text(field,text))
        memory.Remember(text);
}
template<class V> std::string NameDraft(const V& owner,const NameMemory& memory,const std::string& live) {
    // OrigName is private in the native movie. Some versions of GFx may
    // expose it; if not, the pre-entry cache is the supported fallback.
    V old;std::string original;
    if(owner.GetMember("OrigName",&old)&&old.IsString()&&old.GetString())
        original=old.GetString();
    return memory.Initial(live,original);
}
template<class V> bool Commit(Kind kind,V& owner,V& field,const Model& model) {
    const bool editing=Editing(owner);
    if(kind!=model.kind||!model.Valid()||(kind==Kind::Name&&!editing))return false;
    std::string before;
    if(!Text(field,before)||!field.SetMember("text",V(model.draft.c_str())))return false;
    bool ok=true;
    if(kind==Kind::Name) {
        const V args[]={V(false),V(false)};
        ok=owner.Invoke("EndEditText",nullptr,args,2);
    } else if(editing) ok=owner.Invoke("EndEditText");
    // The controller save prompt is dynamic. Its native Confirm does the
    // final validation; never invoke Confirm or Save from this overlay.
    if(!ok)field.SetMember("text",V(before.c_str()));
    return ok;
}
template<class V> bool Cancel(Kind kind,V& owner) {
    if(!Editing(owner))return true;
    return owner.Invoke(kind==Kind::Name?"CancelEditText":"EndEditText");
}
// The native cancel callback restores OrigName. If the game's original
// value was already cleared, restore only the displayed name via its
// existing UI setter; never commit the abandoned private draft or write
// the player's game data here.
template<class V> bool RestoreNameIfBlank(V& owner,V& field,const NameMemory& memory) {
    std::string text;
    if(memory.saved.empty()||Editing(owner)||!Text(field,text)||!Trim(text).empty()||
        !Fn(owner,"SetPlayerName"))return false;
    const V args[]={V(memory.saved.c_str())};
    return owner.Invoke("SetPlayerName",nullptr,args,1);
}
template<class V> bool Child(V& parent,const char* name,V& child) {
    const V args[]={V(name)};
    return parent.Invoke("getChildByName",&child,args,1)&&child.IsDisplayObject();
}
template<class V> bool Remove(V& parent) {
    V panel;
    if(!Child(parent,kOverlay,panel))return true;
    const V args[]={panel};
    return parent.Invoke("removeChild",nullptr,args,1);
}
template<class V> double Number(const V& o,const char* name,double fallback=0) {
    V v;
    if(!o.IsObject()||!o.GetMember(name,&v))return fallback;
    const double n=v.IsNumber()?v.GetNumber():v.IsInt()?v.GetInt():v.IsUInt()?v.GetUInt():fallback;
    return std::isfinite(n)?n:fallback;
}
template<class V> bool SetN(V& v,const char* key,double n){return v.SetMember(key,V(n));}
template<class V> bool Add(V& parent,V& child){const V args[]={child};return parent.Invoke("addChild",nullptr,args,1);}
struct Font {
    std::string name="$NB_Grotesk_Semibold";
    bool embedded=true;
    mutable bool donorProbed=false;
    mutable std::string donorClass;
};
template<class V> bool ReadFont(V& source,Font& result) {
    V fmt,name;
    if(!source.Invoke("getTextFormat",&fmt)||!fmt.IsObject()||!fmt.GetMember("font",&name)||!name.IsString()||
       !name.GetString()||!*name.GetString())return false;
    result.name=name.GetString();
    result.embedded=Probe::Boolean(source,"embedFonts").value_or(true);
    return true;
}
template<class V> Font NativeFont(V& source) {Font result;ReadFont(source,result);return result;}
template<class V> bool ApplyText(V& tf,V& fmt,const std::string& text) {
    const V args[]={fmt};
    V color;
    // Scaleform can reset the format when replacing text. Set both the
    // insertion format and the existing glyphs, including explicit color.
    return tf.SetMember("defaultTextFormat",fmt)&&tf.SetMember("text",V(text.c_str()))&&
        tf.Invoke("setTextFormat",nullptr,args,1)&&
        fmt.GetMember("color",&color)&&tf.SetMember("textColor",color);
}
// The working Inventory UI keyboard borrows a native, timeline-created
// text field, not a dynamically created TextField with a copied font name.
// These passive CharGen tab symbols have a linked $NB_Grotesk_Semibold
// TextField named text_tf. Detach only the field from a NEW donor instance;
// never move, modify, or borrow a live menu control.
template<class V,class Root> bool BorrowText(Root* gfx,V& tf,V& fmt,const Font& font) {
    constexpr const char* donors[]={
        "ChargenMenu_fla.TraitsTab_131","ChargenMenu_fla.BodyTab_128",
        "ChargenMenu_fla.FaceTab_129","ChargenMenu_fla.BackgroundTab_130",
        "chargenmenu_fla.PresetTab_139"
    };
    if(font.donorProbed&&font.donorClass.empty())return false;
    for(auto cls:donors) {
        if(font.donorProbed&&font.donorClass!=cls)continue;
        V donor,field,format;
        gfx->CreateObject(&donor,cls);
        if(!donor.IsDisplayObject()||!Probe::Object(donor,"text_tf",field)||
            !field.IsDisplayObject()||!field.Invoke("getTextFormat",&format)||!format.IsObject())continue;
        const V args[]={field};
        if(!donor.Invoke("removeChild",nullptr,args,1))continue;
        tf=field;fmt=format;font.donorProbed=true;font.donorClass=cls;return true;
    }
    font.donorProbed=true;font.donorClass.clear();
    return false;
}
inline std::string LabelMarker(std::string_view text) {
    std::uint64_t hash=14695981039346656037ull;
    for(unsigned char c:text){hash^=c;hash*=1099511628211ull;}
    return "CCPaint_"+std::to_string(hash);
}
template<class V,class Root> bool VectorLabel(Root* gfx,V& parent,V& old,const std::string& name,
    const std::string& text,double x,double y,double width,double size,bool center,std::uint32_t color) {
    V clip,g,marker;
    const auto key=LabelMarker(text);
    if(old.IsDisplayObject()&&Child(old,key.c_str(),marker))return true;
    gfx->CreateObject(&clip,"flash.display.Sprite");
    gfx->CreateObject(&marker,"flash.display.Sprite");
    if(!clip.IsDisplayObject()||!marker.IsDisplayObject()||!Probe::Object(clip,"graphics",g))return false;
    const auto units=(std::max)(1u,Units(text));
    const auto px=(std::min)(size/8.0,width/(6.0*units));
    if(px<=0)return false;
    double pen=center?(width-6.0*units*px+px)/2:0;
    bool ok=clip.SetMember("name",V(name.c_str()))&&clip.SetMember("mouseEnabled",V(false))&&
        clip.SetMember("mouseChildren",V(false))&&SetN(clip,"x",x)&&SetN(clip,"y",y)&&
        marker.SetMember("name",V(key.c_str()))&&Add(clip,marker);
    const V fill[]={V(color),V(1.0)};
    ok=g.Invoke("beginFill",nullptr,fill,2)&&ok;
    for(unsigned char ch:text) {
        // One replacement glyph per non-ASCII Unicode codepoint; the model's
        // original UTF-8 text remains unchanged when applied.
        if((ch&0xc0)==0x80)continue;
        const auto rows=PixelGlyph(ch<128?static_cast<char>(ch):'?');
        for(unsigned r=0;r<rows.size();++r)for(int c=0;c<5;) {
            if(!(rows[r]&(1u<<(4-c)))){++c;continue;}
            int end=c+1;while(end<5&&(rows[r]&(1u<<(4-end))))++end;
            const V args[]={V(pen+c*px),V(3+r*px),V((end-c)*px),V(px)};
            ok=g.Invoke("drawRect",nullptr,args,4)&&ok;c=end;
        }
        pen+=6*px;
    }
    ok=g.Invoke("endFill")&&ok;
    if(!ok)return false;
    if(old.IsDisplayObject()) {const V args[]={old};if(!parent.Invoke("removeChild",nullptr,args,1))return false;}
    return Add(parent,clip);
}
template<class V,class Root> bool Label(Root* gfx,V& parent,const std::string& name,const std::string& text,
                                   double x,double y,double width,double size,bool center,const Font& font,
                                   std::uint32_t color=0xe5eef2,bool borrow=false) {
    // Repainting navigation must never round-trip GFx's defaultTextFormat
    // getter. v0.1.3's first-assignment title/footer were readable, but
    // immediately reformatting the key fields corrupted their font/size.
    V old;
    if(Child(parent,name.c_str(),old)) {
        std::string existing;
        if(Text(old,existing)&&existing==text)return true;
        V marker;
        if(borrow&&Child(old,LabelMarker(text).c_str(),marker))return true;
    }
    V tf,fmt;
    const bool borrowed=borrow&&BorrowText(gfx,tf,fmt,font);
    if(borrow&&!borrowed)return VectorLabel(gfx,parent,old,name,text,x,y,width,size,center,color);
    if(!borrowed) {
        gfx->CreateObject(&tf,"flash.text.TextField");
        const V args[]={V(font.name.c_str()),V(size),V(color)};
        gfx->CreateObject(&fmt,"flash.text.TextFormat",args,3);
    }
    if(!tf.IsDisplayObject()||!fmt.IsObject())return false;
    // Disable GFx's separate text-auto-size mode, as the Inventory UI does.
    // If the static class isn't exposed to the native bridge, the ordinary
    // TextField autoSize setting below is still applied.
    if(borrowed) {
        V textEx,none;
        if(gfx->GetVariable(&textEx,"scaleform.gfx.TextFieldEx")&&textEx.IsObject()&&
           textEx.GetMember("TEXTAUTOSZ_NONE",&none)) {
            const V args[]={tf,none};
            textEx.Invoke("setTextAutoSize",nullptr,args,2);
        }
    }
    // Keep the borrowed field's native font/embedding mode intact.
    bool ok=SetN(fmt,"size",size)&&fmt.SetMember("color",V(color))&&
        fmt.SetMember("align",V(center?"center":"left"));
    if(!borrowed)ok=ok&&fmt.SetMember("font",V(font.name.c_str()))&&tf.SetMember("embedFonts",V(font.embedded));
    ok=ok&&tf.SetMember("name",V(name.c_str()))&&tf.SetMember("selectable",V(false))&&
        tf.SetMember("mouseEnabled",V(false))&&tf.SetMember("multiline",V(false))&&
        tf.SetMember("wordWrap",V(false))&&tf.SetMember("autoSize",V("none"))&&
        tf.SetMember("visible",V(true))&&SetN(tf,"x",x)&&SetN(tf,"y",y)&&
        SetN(tf,"scaleX",1)&&SetN(tf,"scaleY",1)&&SetN(tf,"width",width)&&SetN(tf,"height",size+12)&&
        ApplyText(tf,fmt,text);
    if(!ok) {
        if(borrow)return VectorLabel(gfx,parent,old,name,text,x,y,width,size,center,color);
        return false;
    }
    if(old.IsDisplayObject()) {
        const V args[]={old};
        if(!parent.Invoke("removeChild",nullptr,args,1))return false;
    }
    return Add(parent,tf);
}
template<class V> bool Rect(V& g,double x,double y,double w,double h,std::uint32_t color,double alpha=1.0) {
    const V fill[]={V(color),V(alpha)},rect[]={V(x),V(y),V(w),V(h)};
    return g.Invoke("beginFill",nullptr,fill,2)&&g.Invoke("drawRect",nullptr,rect,4)&&g.Invoke("endFill");
}
template<class V> bool Stroke(V& g,double thickness,std::uint32_t color) {
    const V a[]={V(thickness),V(color),V(1.0)};
    return g.Invoke("lineStyle",nullptr,a,3);
}
template<class V> bool Line(V& g,double x1,double y1,double x2,double y2) {
    const V p[]={V(x1),V(y1)},q[]={V(x2),V(y2)};
    return g.Invoke("moveTo",nullptr,p,2)&&g.Invoke("lineTo",nullptr,q,2);
}
template<class V> bool Circle(V& g,double x,double y,double radius) {
    const V a[]={V(x),V(y),V(radius)};return g.Invoke("drawCircle",nullptr,a,3);
}
template<class V> bool Glyph(V& g,int i,double x,double y) {
    if(!Stroke(g,1.5,0xdfe7e8))return false;
    if(i==2) { // L1 pill
        return Line(g,x-14,y-9,x+14,y-9)&&Line(g,x+14,y-9,x+14,y+9)&&
               Line(g,x+14,y+9,x-14,y+9)&&Line(g,x-14,y+9,x-14,y-9)&&
               Line(g,x-7,y-5,x-7,y+5)&&Line(g,x-7,y+5,x-2,y+5)&&
               Line(g,x+1,y-2,x+5,y-5)&&Line(g,x+5,y-5,x+5,y+5);
    }
    if(!Circle(g,x,y,12))return false;
    if(i==0)return Line(g,x-5,y-5,x+5,y+5)&&Line(g,x+5,y-5,x-5,y+5);
    if(i==1)return Line(g,x-5,y-5,x+5,y-5)&&Line(g,x+5,y-5,x+5,y+5)&&Line(g,x+5,y+5,x-5,y+5)&&Line(g,x-5,y+5,x-5,y-5);
    if(i==3)return Line(g,x,y-6,x+6,y+5)&&Line(g,x+6,y+5,x-6,y+5)&&Line(g,x-6,y+5,x,y-6);
    return Circle(g,x,y,5.5);
}
inline double CellWidth(std::size_t n){return (752.0-(n-1)*6)/n;}
inline std::string Cell(int r,int c){return "CCKey_"+std::to_string(r)+"_"+std::to_string(c);}
template<class V,class Root> bool Paint(Root* gfx,V& panel,const Model& model,const Font& font) {
    V g;if(!Probe::Object(panel,"graphics",g)||!g.Invoke("clear"))return false;
    bool ok=Rect(g,0,0,800,440,0x547683)&&Rect(g,2,2,796,436,0x0c1c25)&&
        Rect(g,24,49,752,43,0x172e38);
    ok=Label<V>(gfx,panel,"CCDraft",model.draft+" |",33,56,734,22,false,font,0xe5eef2,true)&&ok;
    ok=Label<V>(gfx,panel,"CCStatus",model.Valid()?std::to_string(Units(model.draft))+" / "+std::to_string(model.limit):
        "Enter a valid "+std::string(model.kind==Kind::Filename?"filename":"name"),24,378,752,14,false,font,0xe5eef2,true)&&ok;
    for(int r=0;r<6;++r) {
        auto keys=model.Row(r);const auto w=CellWidth(keys.size());
        for(int c=0;c<static_cast<int>(keys.size());++c) {
            const double x=24+c*(w+6),y=103+r*46;
            const bool selected=r==model.row&&c==model.col;
            ok=Rect(g,x,y,w,40,selected?0x69b1ec:0x42616d)&&ok;
            ok=Rect(g,x+1.5,y+1.5,w-3,37,selected?0x244d65:0x1a333f)&&ok;
            ok=Label<V>(gfx,panel,Cell(r,c),keys[c],x,y+7,w,18,true,font,0xe5eef2,true)&&ok;
        }
    }
    for(int i=0;i<5;++i) {
        const double x=38+i*150;
        if(model.pad==Controller::Pad::Xbox) {
            ok=Stroke(g,1.5,0xdfe7e8)&&ok;
            if(i==2)ok=Line(g,x-14,400,x+14,400)&&Line(g,x+14,400,x+14,418)&&
                Line(g,x+14,418,x-14,418)&&Line(g,x-14,418,x-14,400)&&ok;
            else ok=Circle(g,x,409,12)&&ok;
        } else ok=Glyph(g,i,x,409)&&ok;
    }
    return ok;
}
template<class V,class Root> bool Show(Root* gfx,V& main,const Model& model,const Font& font) {
    V stage,panel,shade,g;
    if(!Probe::Object(main,"stage",stage)||!Remove(main))return false;
    const double sw=Number(stage,"stageWidth"),sh=Number(stage,"stageHeight");
    if(sw<400||sh<240||sw>10000||sh>10000)return false;
    // Work in the menu's local coordinate system, including ultrawide/scale variants.
    auto point=[&](double x,double y,V& out) {
        const V args[]={V(x),V(y)};V p;
        gfx->CreateObject(&p,"flash.geom.Point",args,2);
        const V local[]={p};return p.IsObject()&&main.Invoke("globalToLocal",&out,local,1)&&out.IsObject();
    };
    V tl,br;
    if(!point(0,0,tl)||!point(sw,sh,br))return false;
    const auto x=Number(tl,"x"),y=Number(tl,"y"),w=Number(br,"x")-x,h=Number(br,"y")-y;
    if(w<200||h<100)return false;
    const double scale=(std::min)({1.0,w/850.0,h/490.0});
    gfx->CreateObject(&panel,"flash.display.Sprite");
    gfx->CreateObject(&shade,"flash.display.Sprite");
    if(!panel.IsDisplayObject()||!shade.IsDisplayObject()||!Probe::Object(shade,"graphics",g))return false;
    const auto px=(w/scale-800)/2,py=(h/scale-440)/2;
    bool ok=shade.SetMember("name",V(kOverlay))&&shade.SetMember("mouseEnabled",V(true))&&
        shade.SetMember("mouseChildren",V(false))&&SetN(shade,"scaleX",scale)&&SetN(shade,"scaleY",scale)&&
        SetN(shade,"x",x)&&SetN(shade,"y",y)&&Rect(g,0,0,w/scale,h/scale,0,0.48)&&
        panel.SetMember("name",V("CCKeyboardPanel"))&&SetN(panel,"x",px)&&SetN(panel,"y",py)&&Add(shade,panel);
    ok=ok&&Label<V>(gfx,panel,"CCTitle",model.kind==Kind::Filename?"EDIT PRESET NAME":"CHARACTER NAME",24,14,752,24,false,font,0xe5eef2,true);
    const char* labels[]={"SELECT","DELETE","SPACE","DONE","CANCEL"};
    for(int i=0;ok&&i<5;++i)ok=Label<V>(gfx,panel,"CCHint"+std::to_string(i),labels[i],56+i*150,399,110,16,false,font,0xe5eef2,true);
    if(model.pad==Controller::Pad::Xbox) {
        const char* xbox[]={"A","X","LB","Y","B"};
        for(int i=0;ok&&i<5;++i)ok=Label<V>(gfx,panel,"CCXbox"+std::to_string(i),xbox[i],23+i*150,400,30,14,true,font,0xe5eef2,true);
    }
    return ok&&Paint(gfx,panel,model,font)&&Add(main,shade);
}
inline constexpr auto kHint="CCNativeKeyboardHint";
template<class V> void RemoveHint(V& owner) {
    V hint;
    if(Child(owner,kHint,hint)){const V args[]={hint};owner.Invoke("removeChild",nullptr,args,1);}
}
template<class V> bool FooterFont(V& dialog,Font& font) {
    V bar,manager;
    if(!Probe::Object(dialog,"ConfirmButtonBar_mc",bar)||!Probe::Object(bar,"MyButtonManager",manager))return false;
    const auto count=Probe::Number(manager,"NumButtons").value_or(0);
    for(int i=0;i<count&&i<static_cast<int>(Probe::kMaxButtons);++i) {
        V b,holder,instance,tf;
        if(!Probe::Indexed(manager,"GetButtonByIndex",static_cast<unsigned>(i),b)||
            Probe::Boolean(b,"Visible")!=true||!Probe::Named(b,"ConsoleButton_mc",holder))continue;
        if(!Probe::Named(holder,"ButtonInstance_mc",instance))instance=holder;
        if(Probe::Named(instance,"ConsoleButton_tf",tf)&&ReadFont(tf,font))return true;
    }
    return false;
}
template<class V,class Root> bool Hint(Root* gfx,V& owner,V& field,Controller::Pad pad,V* footerOwner=nullptr) {
    if(pad==Controller::Pad::None){RemoveHint(owner);return false;}
    V hint;
    Font glyphFont;
    const bool native=FooterFont(footerOwner?*footerOwner:owner,glyphFont);
    const std::string icon=native?std::string(Controller::LeftStick(pad)):(pad==Controller::Pad::Xbox?"LS":"L3");
    if(Child(owner,kHint,hint)) {
        V label;std::string old;
        if(Child(hint,"CCStick",label)&&Text(label,old)&&old==icon)return true;
        RemoveHint(owner);
    }
    const double x=Number(field,"x"),y=Number(field,"y")+Number(field,"height")+5;
    const auto w=Number(field,"width");
    if(w<100||w>2000)return false;
    V g;
    gfx->CreateObject(&hint,"flash.display.Sprite");
    if(!hint.IsDisplayObject()||!Probe::Object(hint,"graphics",g))return false;
    const auto font=NativeFont(field);
    constexpr std::uint32_t dark=0x233e48;
    return hint.SetMember("name",V(kHint))&&hint.SetMember("mouseEnabled",V(false))&&
        hint.SetMember("mouseChildren",V(false))&&SetN(hint,"x",x)&&SetN(hint,"y",y)&&
        (native||(Stroke(g,1.2,dark)&&Circle(g,14,12,12)))&&
        Label<V>(gfx,hint,"CCStick",icon,0,native?-2:2,28,native?24:14,true,native?glyphFont:font,dark)&&
        Label<V>(gfx,hint,"CCKeyboardLabel","KEYBOARD",32,1,126,16,false,font,dark,true)&&Add(owner,hint);
}
template<class V,class Root> bool Repaint(Root* gfx,V& main,const Model& model,const Font& font) {
    V shade,panel;return Child(main,kOverlay,shade)&&Child(shade,"CCKeyboardPanel",panel)&&Paint(gfx,panel,model,font);
}
}
