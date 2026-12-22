// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ControllerMode.h"
#include <cstdint>
#include <string_view>
namespace CC::Preset {
enum class Group {None,Mod,User};
struct List {int count,index;bool ready;};
inline bool Available(const List& list) {return list.ready&&list.count>0;}
inline Group Choose(Group focus,const List& mod,const List& user) {
    if(focus==Group::Mod&&Available(mod)) return Group::Mod;
    if(focus==Group::User&&Available(user)) return Group::User;
    if(Available(mod)) return Group::Mod;
    if(Available(user)) return Group::User;
    return Group::None;
}
inline int InitialIndex(const List& list) {
    if(!Available(list)) return -1;
    return list.index>=0&&list.index<list.count?list.index:0;
}
inline int Arrow(int code) {return code==38?-1:code==40?1:0;}
inline std::string_view Glyph(std::string_view label,bool saveAvailable,Controller::Pad pad=Controller::Pad::PlayStation) {
    if(label=="LOAD PRESET") return Controller::Accept(pad);
    if(label=="SAVE PRESET"&&saveAvailable) return Controller::LeftStick(pad);
    return {};
}
inline bool Blank(std::string_view text) {return text.find_first_not_of(" ")==std::string_view::npos;}
struct Latch {
    std::uint64_t armed=0;
    bool Event(std::uint64_t scope,bool down) {
        if(!scope){armed=0;return false;}
        if(down){armed=scope;return false;}
        const bool fire=armed==scope;
        armed=0;
        return fire;
    }
};
}
