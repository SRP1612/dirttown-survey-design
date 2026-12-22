// label_place_test.cpp - the world overlay's label placement (src/label_place.h, #66): labels at the edge of touching
// keep their places while the camera bobs, priority (not draw order) picks the winner, a stick's name and its
// cut / fill line show together, a crowded label steps up or down and keeps that spot.
#include "../src/label_place.h"
#include <cstdio>

static int g_fail = 0;
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }
using lblplace::Box; using lblplace::Item; using lblplace::Placer;

static Box At(float x, float y, float w = 100, float h = 14) { return {x, y, x + w, y + h}; }

int main() {
    {   // the Dec 21 video: a curve ring's label and the stick on it, a pixel either side of touching as the cab bobs
        Placer p;
        int flips = 0, ringShown = -1, stickShown = -1;
        for (int f = 0; f < 60; f++) {
            const float jitter = (f % 2) ? 1.0f : -1.0f;               // the old greedy pass flipped on this every frame
            std::vector<Item> it = {
                {At(0, 20 + jitter), 30, lblplace::Key(3, 5, 5)},      // ring "3 PC 32.96", drawn first in the old order
                {At(10, 34), 10, lblplace::Key(1, 5, 5)},             // the stick "R05.13 32.96"
            };
            const auto s = p.Place(it);
            const int r = Placer::Shown(s[0]), k = Placer::Shown(s[1]);
            if (f > 0 && (r != ringShown || k != stickShown)) flips++;
            ringShown = r; stickShown = k;
        }
        True("a ring and a stick a pixel apart: no flicker over 60 frames", flips == 0);
        True("the stick (higher priority) shows", stickShown == 1);
    }
    {   // two equal labels that touch and part by a pixel: the one showing keeps showing
        Placer p;
        int changes = 0; bool prevB = false;
        for (int f = 0; f < 40; f++) {
            const float gap = (f % 2) ? 1.0f : -1.0f;                   // B's left edge 1 px past / short of A's right edge
            std::vector<Item> it = {{At(0, 0), 10, 11}, {At(100 + gap, 0), 10, 22}};
            const auto s = p.Place(it);
            const bool b = Placer::Shown(s[1]);
            if (f > 0 && b != prevB) changes++;
            prevB = b;
            if (!Placer::Shown(s[0])) { changes += 100; }
        }
        True("equal labels touching by a pixel: steady", changes == 0);
    }
    {   // The newcomer has the lower key. It must not take the incumbent's home next frame.
        Placer p;
        Item a{At(0,50), 10, 22}, b{At(1,50), 10, 11};
        p.Place({a});
        const auto first = p.Place({a,b});
        bool steady = first[0] == 0 && Placer::Shown(first[1]) && first[1] != 0;
        for (int i = 0; i < 60; ++i) {
            const auto next = p.Place({b,a});
            steady = steady && next[1] == 0 && next[0] == first[1];
        }
        True("late equal-priority label stays shifted even if draw order changes", steady);
        b.pri = 0;
        True("selection still overrides placement history", p.Place({a,b})[1] == 0);
    }
    {   // #66: two elements snapped together, with a selected neighbour
        // moving one pixel either side of the margin for entering a slot.
        Placer p;
        Item road{At(0,0,100,34), 110, lblplace::Key(10,0,5,0,lblplace::FeatureKey(1,0,0,0))};
        Item pad{road.box, 110, lblplace::Key(10,0,5,0,lblplace::FeatureKey(2,1,0,1))};
        p.Place({road});
        int changes = 0;
        for (int frame = 0; frame < 60; ++frame) {
            const float x = 100 + Placer::kEnter + (frame % 2 ? -1 : 1);
            Item selected{At(x,0,100,34), 0, lblplace::Key(0,2,5)};
            const auto s = p.Place({selected,road,pad});
            if (s[0] != 0 || s[1] != 0 || !(s[2] < 0)) ++changes;
        }
        True("snapped road and pad keep separate slots through 60 frames of camera jitter", changes == 0);
    }
    {   // priority wins over draw order: the selected stick, given last, keeps its spot
        Placer p;
        std::vector<Item> it = {{At(0, 0), 70, 1}, {At(0, 0), 40, 2}, {At(0, 0), 0, 3}};
        const auto s = p.Place(it);
        True("the selected stick shows at its own spot", Placer::Shown(s[2]) && s[2] == 0);
        True("the others step aside or hide", !(Placer::Shown(s[0]) && s[0] == 0) && !(Placer::Shown(s[1]) && s[1] == 0));
    }
    {   // a stick's name and its ON GRADE line move and hide together
        Placer p;
        std::vector<Item> it = {
            {At(0, 0), 10, 5, 1}, {At(0, 17), 10, 6, 1},              // name and cut / fill, group 1
            {At(0, -40, 100, 100), 0, 9},                             // a selected label covering every slot
        };
        const auto s = p.Place(it);
        True("covered: both lines hidden", !Placer::Shown(s[0]) && !Placer::Shown(s[1]));
        Placer q;
        std::vector<Item> one = {{At(0, 0), 10, 5, 1}, {At(0, 17), 10, 6, 1}, {At(0, 30), 0, 9}};
        const auto t = q.Place(one);
        True("half covered: both lines step up together", Placer::Shown(t[0]) && Placer::Shown(t[1]) && t[0] == t[1] && t[0] < 0);
    }
    {   // a label that stepped aside keeps that spot while its own is crowded, and goes home once clear by the margin
        Placer p;
        std::vector<Item> crowd = {{At(0, 0), 0, 1}, {At(0, 0), 20, 2}};
        auto s = p.Place(crowd);
        const float moved = s[1];
        True("the second label steps aside", Placer::Shown(moved) && moved != 0);
        for (int f = 0; f < 5; f++) s = p.Place(crowd);
        True("and stays there", s[1] == moved);
        std::vector<Item> near = {{At(0, -15), 0, 1}, {At(0, 0), 20, 2}};   // the first moves off, 1 px of air only
        s = p.Place(near);
        True("home only 1 px clear: still shown, not home", Placer::Shown(s[1]) && s[1] != 0);
        std::vector<Item> gone = {{At(0, -200), 0, 1}, {At(0, 0), 20, 2}};
        s = p.Place(gone);
        True("home clear: back home", s[1] == 0);
    }
    {   // a label off screen for a frame or two is still "shown" when it comes back
        Placer p;
        std::vector<Item> both = {{At(0, 0), 10, 1}, {At(50, 0), 10, 2}};
        const auto before = p.Place(both);
        p.Place({{At(500, 500), 10, 3}});                              // neither for one call
        const auto after = p.Place(both);
        True("a one-frame gap keeps the same spots", before[0] == after[0] && before[1] == after[1]);
    }
    True("keys: the same spot, the same key", lblplace::Key(1, 3.001, 4) == lblplace::Key(1, 3.0, 4));
    True("keys: another line, another key", lblplace::Key(1, 3, 4, 0) != lblplace::Key(1, 3, 4, 1));
    using lblplace::FeatureKey;
    True("project identity survives a slot or order change", FeatureKey(1,0,0,0) == FeatureKey(1,3,0,2));
    True("native chains in one colour are distinct", FeatureKey(0,0,0,0) != FeatureKey(0,0,1,1));
    True("native colours are distinct", FeatureKey(0,0,0,0) != FeatureKey(0,1,0,0));
    True("legacy file features are distinct", FeatureKey(0,-1,0,0) != FeatureKey(0,-1,0,1));
    printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
