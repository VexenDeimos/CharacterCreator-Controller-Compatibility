// SPDX-License-Identifier: GPL-3.0-only
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include "Probe.h"

// Strict read-only substitute for the external GFx runtime. Unsupported
// method calls are rejected; no UI setters are provided.
struct Node;
struct Value {
    using Storage = std::variant<std::monostate, bool, std::int32_t, std::uint32_t,
                                 double, std::string, std::shared_ptr<Node>>;
    Storage data;
    Value() = default;
    Value(bool v):data(v){}
    Value(std::int32_t v):data(v){}
    Value(std::uint32_t v):data(v){}
    Value(double v):data(v){}
    Value(const char* v):data(std::string(v)){}
    Value(std::shared_ptr<Node> v):data(std::move(v)){}
    bool IsObject() const {return std::holds_alternative<std::shared_ptr<Node>>(data);}
    bool IsDisplayObject() const;
    bool IsBoolean() const {return std::holds_alternative<bool>(data);}
    bool IsInt() const {return std::holds_alternative<std::int32_t>(data);}
    bool IsUInt() const {return std::holds_alternative<std::uint32_t>(data);}
    bool IsNumber() const {return std::holds_alternative<double>(data);}
    bool IsString() const {return std::holds_alternative<std::string>(data);}
    auto GetBoolean() const {return std::get<bool>(data);}
    auto GetInt() const {return std::get<std::int32_t>(data);}
    auto GetUInt() const {return std::get<std::uint32_t>(data);}
    auto GetNumber() const {return std::get<double>(data);}
    const char* GetString() const {return std::get<std::string>(data).c_str();}
    int GetType() const {return IsDisplayObject()?10:IsObject()?8:IsString()?6:IsBoolean()?2:IsInt()?3:IsUInt()?4:IsNumber()?5:0;}
    bool GetMember(const char*, Value*) const;
    bool Invoke(const char*, Value*, const Value*, std::size_t);
};
struct Node {
    bool display=false;
    std::map<std::string,Value> fields;
    std::map<std::string,std::vector<Value>> indexed;
    unsigned invokes=0;
};
bool Value::IsDisplayObject() const {return IsObject() && std::get<std::shared_ptr<Node>>(data)->display;}
bool Value::GetMember(const char* n, Value* out) const {
    if (!IsObject()) return false;
    const auto& m=std::get<std::shared_ptr<Node>>(data)->fields;
    auto i=m.find(n);
    if (i==m.end()) return false;
    *out=i->second; return true;
}
bool Value::Invoke(const char* n, Value* out, const Value* args, std::size_t count) {
    if (!IsObject() || count!=1 || !args || !args[0].IsUInt() || !out) return false;
    auto& node=*std::get<std::shared_ptr<Node>>(data);
    ++node.invokes;
    auto i=node.indexed.find(n);
    if (i==node.indexed.end() || args[0].GetUInt()>=i->second.size()) return false;
    *out=i->second[args[0].GetUInt()]; return true;
}
Value Obj(bool display, std::initializer_list<std::pair<const std::string,Value>> fields,
          std::map<std::string,std::vector<Value>> indexed={}) {
    auto node=std::make_shared<Node>();
    node->display=display;node->fields=fields;node->indexed=std::move(indexed);return Value(node);
}
bool Has(const std::vector<std::string>& lines, std::string_view s) {
    for (const auto& l:lines) if (l.find(s)!=std::string::npos) return true;
    return false;
}
namespace P=CC::Probe;
int main() {
    const auto preset=Obj(true,{{"name","PresetPage_mc"},
      {"ModPresetList_mc",Obj(true,{{"entryCount",std::int32_t(3)},{"selectedIndex",std::int32_t(1)},{"scrollPosition",std::int32_t(0)}})},
      {"UserPresetList_mc",Obj(true,{{"entryCount",std::int32_t(0)},{"selectedIndex",std::int32_t(-1)}})}});
    const auto stage=Obj(true,{{"focus",Obj(true,{{"name","ModPresetList_mc"}})}});
    // An editable text field's text must never reach snapshot output.
    const auto input=Obj(true,{{"name","InputText_tf"},{"text","PRIVATE_FILENAME_123"},{"type","input"},{"maxChars",std::uint32_t(64)},{"selectable",true}});
    const auto save=Obj(true,{{"active",true},{"enteringText",true},{"InputText_tf",input},{"numChildren",std::uint32_t(1)}},{{"getChildAt",{input}}});
    const auto name=Obj(true,{{"name","EnterName_mc"},{"text","PRIVATE_CHARACTER_321"},{"enteringText",true}});
    const auto complete=Obj(true,{{"active",true},{"EnterName_mc",name},{"numChildren",std::uint32_t(1)}},{{"getChildAt",{name}}});
    auto label=Obj(true,{{"name","Label_mc"},{"LabelInstance_mc",Obj(true,{{"Label_tf",Obj(true,{{"text","SAVE PRESET"}})}})}});
    auto glyph=Obj(true,{{"ButtonInstance_mc",Obj(true,{{"ConsoleButton_tf",Obj(true,{{"text","L3"}})}})}});
    auto button=Obj(true,{{"Visible",true},{"Enabled",true},{"Label_mc",label},{"ConsoleButton_mc",glyph}});
    auto manager=Obj(false,{{"NumButtons",std::uint32_t(1)}},{{"GetButtonByIndex",{button}}});
    auto bar=Obj(true,{{"MyButtonManager",manager}});
    const auto main=Obj(true,{{"currentFrameLabel","PresetPage"},{"uiController",std::uint32_t(2)},{"BodyPage_mc",Obj(true,{})},
      {"PresetPage_mc",preset},{"stage",stage},{"ConfirmPresetSave_mc",save},{"CompletePopup_mc",complete},{"ButtonBar_mc",bar}});
    assert(P::Role(main)==P::FrameRole::Preset);
    assert(P::Role(Obj(true,{{"currentFrameLabel","PresetPageExtra"},{"PresetPage_mc",preset}}))==P::FrameRole::Unknown);
    assert(P::Role(Obj(true,{{"currentFrameLabel","PresetPage"}}))==P::FrameRole::Unknown);
    assert(P::Role(Obj(true,{{"currentLabel","BodyPage"},{"BodyPage_mc",Obj(true,{})}}))==P::FrameRole::Other);
    assert(P::Role(Obj(true,{{"currentFrameLabel","Unrecognized"},{"currentLabel","BodyPage"},{"BodyPage_mc",Obj(true,{})}}))==P::FrameRole::Unknown);
    assert(P::Role(Value{})==P::FrameRole::Unknown);
    assert(!P::PresetCallbacksReady(main));
    auto ready=Obj(true,{{"PresetPage_mc",preset},{"GetDocumentsDirectory",Obj(false,{})},
      {"GetExecutableDirectory",Obj(false,{})},{"GetDirectoryListing",Obj(false,{})}});
    assert(P::PresetCallbacksReady(ready));
    assert(P::PresetCallbacksReady(Obj(true,{{"BodyPage_mc",Obj(true,{})}})));
    auto lines=P::Capture(main);
    assert(Has(lines,"ModPresetList_mc entryCount=3 selectedIndex=1"));
    assert(Has(lines,"UserPresetList_mc entryCount=0 selectedIndex=-1"));
    assert(Has(lines,"focus=ModPresetList_mc"));
    assert(Has(lines,"ConfirmPresetSave_mc active=true enteringText=true"));
    assert(Has(lines,"maxChars=64"));
    assert(Has(lines,"label=SAVE PRESET"));
    assert(Has(lines,"consoleGlyph=L3"));
    assert(!Has(lines,"PRIVATE_FILENAME")&&!Has(lines,"PRIVATE_CHARACTER"));
    auto over=Obj(false,{{"NumButtons",std::uint32_t(5000)}},{{"GetButtonByIndex",std::vector<Value>(5000,button)}});
    auto overmain=Obj(true,{{"currentFrameLabel","BodyPage"},{"BodyPage_mc",Obj(true,{})},{"ButtonBar_mc",Obj(true,{{"MyButtonManager",over}})}});
    auto overlines=P::Capture(overmain);
    assert(std::get<std::shared_ptr<Node>>(over.data)->invokes<=32);
    assert(overlines.size()<=P::kMaxLines);
    // Numeric value validation fails closed (no integer overflow/NaN/fraction).
    assert(!P::Int(Value(std::numeric_limits<double>::quiet_NaN())));
    assert(!P::Int(Value(2.5)));
    assert(!P::Int(Value(std::uint32_t(0xffffffff))));
    assert(P::Int(Value(std::int32_t(-1)))==-1);
    auto event=Obj(false,{{"keyCode",std::uint32_t(38)},{"charCode",std::uint32_t(65)},{"eventPhase",std::uint32_t(1)},{"controllerIdx",std::uint32_t(0)}});
    auto e=P::ReadKey(event,true,false);
    assert(e && e->code==38 && e->phase==1 && e->controller==0);
    assert(!P::ReadKey(Obj(false,{{"keyCode",std::uint32_t(65)}}),true,false));
    assert(!P::ReadKey(event,false,true));
    assert(!P::ReadKey(Obj(false,{{"keyCode",1.5}}),true,false));
    assert(!P::ReadKey(Obj(false,{{"keyCode",std::uint32_t(0xffffffff)}}),true,false));
    assert(P::ReadKey(Obj(false,{{"keyCode",std::uint32_t(116)}}),false,false));
    P::Budget budget;
    assert(budget.Snapshot({"first"}));assert(!budget.Snapshot({"first"}));assert(budget.Snapshot({"second"}));
    for (unsigned i=0;i<P::kMaxKeys;++i) assert(budget.Key());
    assert(!budget.Key());
    for (unsigned i=2;i<P::kMaxSnapshots;++i) assert(budget.Snapshot({std::to_string(i)}));
    assert(!budget.Snapshot({"beyond"}));
    budget.Reset();assert(budget.Key()&&budget.Snapshot({"first"}));
    std::cout << "Character Creator diagnostic tests PASS: frames, focus, lists, footer, privacy, input validation, limits and reset\n";
}
