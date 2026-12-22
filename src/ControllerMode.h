// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string_view>
namespace CC::Controller {
enum class Pad {None,Xbox,PlayStation};
constexpr Pad FromUI(int mode) {
    return mode==3?Pad::PlayStation:(mode==1||mode==2)?Pad::Xbox:Pad::None;
}
constexpr unsigned Stick(Pad pad) {
    return pad==Pad::PlayStation?0x0002:pad==Pad::Xbox?0x0040:0;
}
// PlatformUtils and ButtonData glyph map in the installed menu ABC.
constexpr std::string_view Accept(Pad pad) {return pad==Pad::Xbox?"A":pad==Pad::PlayStation?"a":"";}
constexpr std::string_view LeftStick(Pad pad) {return pad==Pad::Xbox?"H":pad==Pad::PlayStation?"f":"";}
}
