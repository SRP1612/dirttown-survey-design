#include "../src/controller.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace controller;
    const Button left{"00112233445566778899AABBCCDDEEFF",0};
    const Button right{"00112233445566778899AABBCCDDEE00",0};
    Bindings keys;
    assert(keys.Assign("follow curves",left.Encode()).empty());
    assert(keys.Assign("nearest stake",right.Encode()).empty());
    assert(!keys.Assign("nearest stake",left.Encode()).empty());
    assert(keys.Get("nearest stake") == right);
    assert(Button::Parse(left.device+"/145").device.empty());
    assert(Button::Parse(left.device+"/0").device.empty());
    assert(Button::Parse(left.device+"/1x").device.empty());
    assert(Button::Parse("broken/1").device.empty());
    assert(left.Label()=="Button 1");
    for (unsigned i=0; i<Buttons{}.size(); ++i) {
        Button b{left.device,i};
        assert(Button::Parse(b.Encode())==b);
    }
    Bindings restored;
    restored.Load(keys.Encode()+"fixed="+left.device+"/6\r\nwrong=invalid\n",
                  [](auto& name){return name!="fixed";});
    assert(restored.Encode()==keys.Encode());
    assert(restored.Assign("follow curves","").empty());
    assert(restored.Get("follow curves").device.empty() && restored.Get("nearest stake")==right);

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
