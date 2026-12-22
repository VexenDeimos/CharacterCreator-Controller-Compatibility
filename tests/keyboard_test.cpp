// SPDX-License-Identifier: GPL-3.0-only
#include "KeyboardModel.h"
#include <cstdlib>
#include <iostream>
using namespace CC::Keyboard;
void check(bool b,const char* msg){if(!b){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 NameMemory name;
 check(name.Initial("").empty(),"new unnamed character stays empty");
 name.Remember("Aria");
 name.Remember("");name.Remember("   ");
 check(name.Initial("")=="Aria","native blank does not erase cached name");
 check(name.Initial("Luna")=="Luna","live physical edit takes priority");
 check(name.Initial("","  Nova ")=="Nova","native original takes priority when exposed");
 name.Remember("  Vexen  ");
 check(name.Initial("")=="Vexen","committed name remembered");
 name.Reset();check(name.Initial("").empty(),"new session clears previous character");
 check(!StickReopens(Kind::Name)&&StickReopens(Kind::Filename)&&!StickReopens(Kind::None),"stick reopening only for filename");
 Model m; m.Open(Kind::Filename,"Preset_12",64);
 check(m.draft=="Preset_12","initial draft");
 m.Action(Key::Erase);check(m.draft=="Preset_1","erase");
 m.Action(Key::Space);check(m.draft=="Preset_1 ","space");
 m.row=4;m.col=1;m.Action(Key::Select);check(m.draft.empty(),"clear");
 m.row=4;m.col=0;m.Action(Key::Select);check(m.upper,"case toggle");
 m.row=1;m.col=0;m.Action(Key::Select);check(m.draft=="Q","upper");
 m.Action(Key::Space);check(!m.Valid(),"filename trailing space rejected");
 m.Action(Key::Erase);check(m.Valid(),"valid filename");
 m.row=0;m.col=9;m.Action(Key::Down);check(m.row==1&&m.col==9,"vertical nav");
 m.Action(Key::Right);check(m.col==9,"right clamp");
 m.Open(Kind::Name,"é",2);m.Action(Key::Erase);check(m.draft.empty(),"UTF8 erase");
 m.Append("A");m.Append("B");m.Append("C");check(m.draft=="AB","length");
 check(m.Action(Key::Done)==Outcome::Apply,"done");
 check(m.Action(Key::Cancel)==Outcome::Cancel,"cancel");
 m.Open(Kind::Filename,"CON",64);check(!m.Valid(),"reserved filename");
 m.Open(Kind::Filename,"a/b",64);check(!m.Valid(),"invalid filename");
 m.Open(Kind::Filename,"",64);check(m.Action(Key::Done)==Outcome::None,"empty draft not applied");
 check(CC::Controller::FromUI(1)==CC::Controller::Pad::Xbox&&CC::Controller::FromUI(2)==CC::Controller::Pad::Xbox&&CC::Controller::FromUI(3)==CC::Controller::Pad::PlayStation,"platform mapping");
 check(PadKey(0x1000,CC::Controller::Pad::Xbox)==Key::Select&&PadKey(0x8000,CC::Controller::Pad::Xbox)==Key::Done,"Xbox face buttons");
 check(PadKey(0x0001,CC::Controller::Pad::Xbox)==Key::Up&&PadKey(0x0008,CC::Controller::Pad::Xbox)==Key::Right,"Xbox dpad");
 check(CC::Controller::Stick(CC::Controller::Pad::Xbox)==0x0040&&CC::Controller::Stick(CC::Controller::Pad::PlayStation)==0x0002,"stick codes");
 Router r;
 auto x=r.Event(1,0x4000,true,true);check(x.consume&&x.key==Key::None,"cross down owned");
 x=r.Event(1,0x4000,false,false);check(x.consume&&x.key==Key::Select,"cross release select");
 x=r.Event(0,0x4000,false,false);check(!x.consume,"duplicate release no owned press");
 x=r.Event(1,0x0010,true,true);check(x.consume&&x.key==Key::Up,"dpad down");
 x=r.Event(1,0x0010,true,false);check(x.consume&&x.key==Key::None,"held no repeats");
 x=r.Event(0,0x0010,false,false);check(x.consume&&x.key==Key::None,"release after close suppressed");
 x=r.Event(1,0x1000,true,true);check(x.consume,"triangle press");
 x=r.Event(2,0x1000,false,false);check(x.consume&&x.key==Key::None,"stale modal no action");
 check(!r.Event(0,0x1000,true,true).consume,"fresh input restored");
 x=r.Event(3,0x1000,true,true,CC::Controller::Pad::Xbox);check(x.consume,"Xbox A press");
 x=r.Event(3,0x1000,false,false,CC::Controller::Pad::Xbox);check(x.consume&&x.key==Key::Select,"Xbox A release");
 struct Node{Node* next;};Node c{nullptr},b{&c},a{&b};
 { Links<Node> links;links.Link(&a,&c);check(a.next==&c&&b.next==&c,"filtered queue skips owned node"); }
 check(a.next==&b&&b.next==&c,"original links restored");
 std::cout<<"Keyboard model and native routing tests passed\n";
}
