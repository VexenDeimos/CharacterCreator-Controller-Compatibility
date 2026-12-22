// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ControllerMode.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace CC::Keyboard {
enum class Kind {None,Name,Filename};
enum class Key {None,Left,Right,Up,Down,Select,Erase,Space,Done,Cancel};
enum class Outcome {None,Apply,Cancel};
inline unsigned Units(std::string_view s) {
    unsigned n=0;
    for(unsigned char c:s) if((c&0xc0)!=0x80) n+=c>=0xf0?2:1;
    return n;
}
inline void Erase(std::string& s) {
    if(s.empty()) return;
    auto i=s.size()-1;
    while(i>0&&(static_cast<unsigned char>(s[i])&0xc0)==0x80) --i;
    s.erase(i);
}
inline std::string Trim(std::string_view s) {
    auto a=s.find_first_not_of(" \t\r\n");
    if(a==std::string_view::npos)return {};
    return std::string(s.substr(a,s.find_last_not_of(" \t\r\n")-a+1));
}
// The stock name editor clears its text on entry. Keep the last
// nonempty name outside the editor, scoped to this menu session only.
struct NameMemory {
    std::string saved;
    void Reset(){saved.clear();}
    void Remember(std::string_view name) {
        const auto value=Trim(name);
        if(!value.empty()&&value.size()<=1024)saved=value;
    }
    std::string Initial(std::string_view live,std::string_view original={})const {
        // Preserve text already typed via a physical keyboard. Otherwise
        // prefer the native original when exposed, then our pre-entry cache.
        if(!Trim(live).empty())return std::string(live);
        if(!Trim(original).empty()&&original.size()<=1024)return Trim(original);
        return saved;
    }
};
inline bool StickReopens(Kind kind){return kind==Kind::Filename;}
inline bool FilenameValid(std::string_view s) {
    if(s.empty()||s.back()=='.'||s.back()==' '||s.find_first_of("<>:\"/\\|?*")!=std::string_view::npos)return false;
    for(unsigned char c:s) if(c<32)return false;
    std::string base(s.substr(0,s.find('.')));
    for(char& c:base)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if(base=="CON"||base=="PRN"||base=="AUX"||base=="NUL")return false;
    if(base.size()==4&&(base.starts_with("COM")||base.starts_with("LPT"))&&base[3]>='1'&&base[3]<='9')return false;
    return true;
}
struct Model {
    Kind kind=Kind::None;
    Controller::Pad pad=Controller::Pad::PlayStation;
    std::string draft;
    bool upper=false;
    int row=1,col=0;
    unsigned limit=0;
    void Open(Kind k,const std::string& text,unsigned maximum) {
        kind=k;draft=text;limit=maximum;upper=false;row=1;col=0;
    }
    std::vector<std::string> Row(int r)const {
        if(r==4)return {"CASE","CLEAR","SPACE","DELETE","DONE"};
        std::string chars;
        switch(r) {
            case 0:chars="1234567890";break;
            case 1:chars="qwertyuiop";break;
            case 2:chars="asdfghjkl";break;
            case 3:chars="zxcvbnm";break;
            case 5:chars=kind==Kind::Filename?"-_.!@#&()+='": "-_.,!?@#&()+='";break;
            default:return {};
        }
        std::vector<std::string> result;
        for(char ch:chars) {
            if(upper)ch=static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            result.emplace_back(1,ch);
        }
        return result;
    }
    void Append(std::string_view s) {
        if(Units(draft)+Units(s)<=limit)draft+=s;
    }
    bool Valid()const {
        if(Trim(draft).empty()||Units(draft)>limit)return false;
        return kind==Kind::Name||FilenameValid(draft);
    }
    Outcome Action(Key key) {
        if(key==Key::Cancel)return Outcome::Cancel;
        if(key==Key::Done)return Valid()?Outcome::Apply:Outcome::None;
        if(key==Key::Erase){Erase(draft);return Outcome::None;}
        if(key==Key::Space){Append(" ");return Outcome::None;}
        const auto oldN=static_cast<int>(Row(row).size());
        if(key==Key::Left)col=(std::max)(0,col-1);
        if(key==Key::Right)col=(std::min)(oldN-1,col+1);
        if(key==Key::Up||key==Key::Down) {
            const auto next=std::clamp(row+(key==Key::Up?-1:1),0,5);
            if(next!=row) {
                const auto n=static_cast<int>(Row(next).size());
                col=(std::min)(n-1,((2*col+1)*n)/(2*oldN));row=next;
            }
        }
        if(key==Key::Select) {
            const auto keys=Row(row);
            if(col<0||col>=static_cast<int>(keys.size()))return Outcome::None;
            const auto& label=keys[static_cast<std::size_t>(col)];
            if(label=="CASE")upper=!upper;
            else if(label=="CLEAR")draft.clear();
            else if(label=="SPACE")Append(" ");
            else if(label=="DELETE")Erase(draft);
            else if(label=="DONE")return Valid()?Outcome::Apply:Outcome::None;
            else Append(label);
        }
        return Outcome::None;
    }
};
inline Key PadKey(unsigned code,Controller::Pad pad=Controller::Pad::PlayStation) {
    if(pad==Controller::Pad::Xbox) {
        switch(code) {
        case 0x0001:return Key::Up;case 0x0002:return Key::Down;
        case 0x0004:return Key::Left;case 0x0008:return Key::Right;
        case 0x1000:return Key::Select;case 0x4000:return Key::Erase;
        case 0x0100:return Key::Space;case 0x8000:return Key::Done;
        case 0x2000:return Key::Cancel;default:return Key::None;
        }
    }
    if(pad!=Controller::Pad::PlayStation)return Key::None;
    switch(code) {
    case 0x0010:return Key::Up;case 0x0040:return Key::Down;
    case 0x0080:return Key::Left;case 0x0020:return Key::Right;
    case 0x4000:return Key::Select;case 0x8000:return Key::Erase;
    case 0x0400:return Key::Space;case 0x1000:return Key::Done;
    case 0x2000:return Key::Cancel;default:return Key::None;
    }
}
inline bool Direction(Key k){return k==Key::Up||k==Key::Down||k==Key::Left||k==Key::Right;}
struct Result {bool consume;Key key;};
// A UI queue is borrowed for the duration of the original receiver call.
// Preserve every changed link even on early return or exception.
template<class Node> struct Links {
    std::array<std::pair<Node*,Node*>,128> changed{};
    unsigned count=0;
    void Link(Node* node,Node* next) {
        if(node->next!=next&&count<changed.size()) {
            changed[count++]={node,node->next};node->next=next;
        }
    }
    ~Links(){while(count){const auto& e=changed[--count];e.first->next=e.second;}}
    Links()=default;
    Links(const Links&)=delete;
    Links& operator=(const Links&)=delete;
};
struct Router {
    std::array<std::array<std::uint64_t,32>,2> owners{};
    Result Event(std::uint64_t scope,unsigned code,bool down,bool fresh,Controller::Pad pad=Controller::Pad::PlayStation) {
        // ScePad button masks are single bits; unknown combined IDs are
        // consumed only while modal and never interpreted as a key.
        if(!code||(code&(code-1)))return {scope!=0,Key::None};
        unsigned index=0;for(unsigned c=code;c>1;c>>=1)++index;
        auto& owner=owners[pad==Controller::Pad::Xbox?0:1][index];
        const Key k=PadKey(code,pad);
        if(down&&fresh) {
            owner=scope;
            return {scope!=0,scope&&Direction(k)?k:Key::None};
        }
        if(down)return {scope!=0||owner!=0,Key::None};
        const auto prior=owner;owner=0;
        const bool owned=prior!=0;
        return {scope!=0||owned,owned&&prior==scope&&!Direction(k)?k:Key::None};
    }
};
}
