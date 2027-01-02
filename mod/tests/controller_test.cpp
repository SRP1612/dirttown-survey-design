#include "../src/controller.h"
#include "../src/keybind.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace controller;
    const Button left{"00112233445566778899AABBCCDDEEFF",0};
    const Button right{"00112233445566778899AABBCCDDEE00",0};
    using keybind::ReplaceSlot;
    using keybind::Parse;
    assert(ReplaceSlot("Ctrl+M",2,Parse("Mouse5"))=="Ctrl+M or Mouse5");
    assert(ReplaceSlot("Ctrl+M or Mouse5",1,Parse("Alt+P"))=="Alt+P or Mouse5");
    assert(ReplaceSlot("Ctrl+M or Mouse5",2,{})=="Ctrl+M");
    assert(ReplaceSlot("Mouse5",2,{})=="none");
    assert(ReplaceSlot("Ctrl+M or Alt+M",2,Parse("Ctrl+Mouse4"))=="Ctrl+M or Alt+M or Ctrl+Mouse4");
    assert(ReplaceSlot("Ctrl+M or Mouse5",0,Parse("Alt+M"))=="Alt+M");
    // Only the shortcut on screen changes. Extra ones from the INI stay, in order.
    const char* several = "Ctrl+K or Mouse4 or Ctrl+J or Ctrl+Mouse5";
    assert(ReplaceSlot(several,1,Parse("Ctrl+L"))=="Ctrl+L or Mouse4 or Ctrl+J or Ctrl+Mouse5");
    assert(ReplaceSlot(several,2,Parse("Mouse3"))=="Ctrl+K or Mouse3 or Ctrl+J or Ctrl+Mouse5");
    assert(ReplaceSlot(several,1,{})=="Mouse4 or Ctrl+J or Ctrl+Mouse5");
    assert(ReplaceSlot(several,1,Parse("Ctrl+J"))=="Ctrl+J or Mouse4 or Ctrl+Mouse5"); // no duplicate
    assert(ReplaceSlot("none",1,Parse("Ctrl+L"))=="Ctrl+L");
    assert(ReplaceSlot("none",1,{})=="none");
    Bindings keys;
    assert(keys.Assign("follow curves",left.Encode()).empty());
    assert(keys.Assign("nearest stake",right.Encode()).empty());
    assert(!keys.Assign("nearest stake",left.Encode()).empty());
    assert(keys.Get("nearest stake",right.device) == right);
    assert(Button::Parse(left.device+"/145").device.empty());
    assert(Button::Parse(left.device+"/0").device.empty());
    assert(Button::Parse(left.device+"/1x").device.empty());
    assert(Button::Parse("broken/1").device.empty());
    assert(left.Label()=="Button 1");
    for (unsigned i=0; i<Buttons{}.size(); ++i) {
        Button b{left.device,i};
        assert(Button::Parse(b.Encode())==b);
    }
    // Same button number on two sticks. Numbers follow the device ID, not the order bound.
    assert(keys.Label(left)=="Stick 2 Button 1" && keys.Label(right)=="Stick 1 Button 1");
    assert(keys.Stick("unbound")==0);
    Bindings one;
    assert(one.Assign("follow curves",left.Encode()).empty() && one.Label(left)=="Button 1");
    assert(one.Label(Button{})=="none");
    Bindings restored;
    restored.Load(keys.Encode()+"fixed="+left.device+"/6\r\nwrong=invalid\n",
                  [](auto& name){return name!="fixed";});
    assert(restored.Encode()==keys.Encode());
    assert(restored.Clear("follow curves",left));
    assert(restored.For("follow curves").empty() && restored.Get("nearest stake",right.device)==right);

    // A hand-edited duplicate loads so the map can show it. Clearing either one resolves it.
    Bindings shared;
    shared.Load("map fit=" + left.Encode() + "\nnearest stake=" + left.Encode() + "\n",[](const auto&) { return true; });
    assert(shared.Conflict("map fit",left)=="nearest stake" && shared.Conflict("nearest stake",left)=="map fit");
    assert(shared.Clear("map fit",left) && shared.Conflict("nearest stake",left).empty());

    // Clear other & save takes the button from every action on it and leaves their other buttons.
    Bindings taken;
    taken.Load("map fit=" + left.Encode() + "\nmap fit=" + right.Encode() + "\nnearest stake=" + left.Encode() + "\n",
               [](const auto&) { return true; });
    assert(taken.Conflicts("follow curves",left).size()==2);
    const auto untouched = taken.Encode();
    assert(!taken.Assign("follow curves",left.Encode()).empty() && !taken.Assign("follow curves","broken",true).empty());
    assert(taken.Encode()==untouched);
    assert(taken.Assign("follow curves",left.Encode(),true).empty());
    assert(taken.Get("follow curves",left.device)==left && taken.Conflicts("follow curves",left).empty());
    assert(taken.For("nearest stake").empty() && taken.Get("map fit",left.device).device.empty());
    assert(taken.Get("map fit",right.device)==right);

    const auto action = "world depth toggle";
    const Button left8{left.device,7}, right12{right.device,11}, right15{right.device,14};
    const Button xbox{"00112233445566778899AABBCCDDEE01",0};
    Bindings controls;
    controls.Load(std::string(action) + "=" + right12.Encode() + "\r\n",
                  [](const auto&) { return true; });
    assert(controls.Get(action,right.device) == right12); // old one-line settings
    assert(controls.Assign(action,left8.Encode()).empty());
    assert(controls.Assign(action,xbox.Encode()).empty());
    assert(controls.Assign("show in world",left.Encode()).empty());
    const auto before = controls.Encode();
    assert(!controls.Assign(action,left.Encode()).empty()); // parent shortcut is reserved
    assert(controls.Encode() == before);
    auto cancelled = controls;
    assert(cancelled.Assign(action,right15.Encode()).empty());
    assert(controls.Encode() == before); // abandon staged mutation, e.g. failed save
    restored.Load(cancelled.Encode(),[](const auto&) { return true; });
    assert(restored.For(action).size() == 3);
    assert(restored.Get(action,right.device) == right15);
    assert(restored.Get(action,left.device) == left8);
    assert(restored.Get(action,xbox.device) == xbox);
    assert(!restored.Clear(action,right12)); // stale Clear
    assert(!restored.Clear(action,left)); // linked parent is not a direct binding
    assert(restored.Clear(action,right15));
    assert(restored.Get(action,right.device).device.empty());
    assert(restored.Get(action,left.device) == left8 && restored.Get(action,xbox.device) == xbox);
    assert(restored.Get("show in world",left.device) == left);

    Buttons hats;
    SetHat(hats,0,0xffff); SetHat(hats,1,4500); SetHat(hats,2,0xffffffff);
    assert(hats.none());
    SetHat(hats,0,0); SetHat(hats,3,27000);
    assert(hats.count()==2 && hats[128] && hats[143]);
    State state;
    Buttons down;
    down.set(127);
    state.Sample(down,true); // held on attach
    assert(state.pressed.none() && state.held.none());
    state.Sample({},true);
    state.Sample(down,true);
    assert(state.pressed==down && state.held==down);
    state.Sample(down,true);
    assert(state.pressed.none() && state.held==down);
    state.Sample({},false);
    state.Sample(down,false); // record without dispatch
    assert(state.pressed==down && state.held.none());
    state.Sample(down,true);
    assert(state.pressed.none() && state.held.none());
    state.Sample(down|hats,true);
    assert(state.pressed==hats && state.held==hats);
    state = {}; // lost focus or device
    state.Sample(down|hats,true);
    assert(state.pressed.none() && state.held.none());
    puts("PASS controller settings, conflicts, hats, edges, capture and focus");
}
