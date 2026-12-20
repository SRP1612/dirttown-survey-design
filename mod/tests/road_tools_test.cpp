#include "../src/road_tools.h"
#include "../src/undo.h"
#include <cassert>
#include <map>

// The game rejects occupied spots and gives every replant a new identity.
struct Game {
    std::map<uint32_t,undo::Was> live;
    uint32_t next = 100;
    bool Before(const undo::Was& w, undo::Was* b) {
        *b = live.at(w.old.id);
        b->added = false; b->removed = true;
        return true;
    }
    bool Pull(const undo::Was& w) { return live.erase(w.old.id) == 1; }
    bool Plant(const undo::Was& w, uint32_t* id) {
        for (const auto& [key,p] : live) if (p.old.x == w.old.x) return false;
        *id = ++next;
        live[*id] = w; live[*id].old.id = *id;
        return true;
    }
    bool Restore(const undo::Was&) { return false; }
};

int main() {
    stake::Design d;
    d.f.emplace_back();
    auto& f = d.f.front(); f.area = 2;
    f.pts = {{0,0,10,1,1},{3,4,11,2,2},{3,14,13,3,3},{6,18,12,4,4}};
    roadtools::Run r;
    const std::vector<selection::StickRef> refs{{2,3},{2,1},{2,2}};
    assert(roadtools::Plan(d,refs,0,-2,r).empty());
    assert(r.first == 0 && r.heights == std::vector<double>({10,9.9,9.7}));
    assert(!roadtools::Plan(d,refs,4,1,r).empty());
    for (int area : {8, 32, 255}) {
        f.area = area;
        assert(!roadtools::Plan(d,{{area,1},{area,2}},0,1,r).empty());
    }
    f.area = 2;
    assert(!roadtools::Plan(d,refs,0,NAN,r).empty());
    assert(!roadtools::Plan(d,{{2,1},{2,3}},0,0,r).empty());
    assert(!roadtools::Plan(d,{{2,1},{3,2}},0,0,r).empty());
    assert(!roadtools::Plan(d,{{2,1},{2,1}},0,0,r).empty());
    f.closed = true; assert(!roadtools::Plan(d,refs,0,0,r).empty());
    f.closed = false; f.pad = true; assert(!roadtools::Plan(d,refs,0,0,r).empty());
    f.pad = false;
    assert(roadtools::Plan(d,{{2,1},{2,2}},0,0,r).empty());
    assert(!roadtools::SplitWhy(r).empty());
    assert(roadtools::Plan(d,{{2,2},{2,3}},0,5,r).empty());
    assert(roadtools::SplitWhy(r, true).find("Manual path") != std::string::npos);
    assert(r.first == 1 && r.heights.back() == 11.5 && roadtools::SplitWhy(r).empty());
    dtools::PlantPoint start{};
    assert(roadtools::Branch(d,r,.25,.5,start).empty());
    assert(start.x == 3 && start.z == 6.5 && start.y == 11.5);
    assert(!roadtools::Branch(d,r,.01,.5,start).empty());
    assert(dtools::FirstFreeColour(d,-1,1) == 1 && dtools::FirstFreeColour(d,-1,255) == -1);

    Game game;
    undo::Stack back, forward;
    undo::Step split;
    for (uint32_t i : {3u,4u}) {
        undo::Was w{2,int(i),{float(i),0,12,12,0,i},false,true,1};
        w.bank = 0; w.radius = 20;
        if (i == 3) w.gradeRadius = 100; else w.grade = 4;
        split.push_back(w);
        w.area = 1; w.old.id += 10; w.added = true; w.removed = false;
        game.live[w.old.id] = w;
        split.push_back(w);
    }
    back.Push(split,"Split road");
    for (int i=0; i<8; ++i) {
        auto result = i%2 ? undo::UndoTop(forward,game,&back) : undo::UndoTop(back,game,&forward);
        assert(result.back == 4 && !result.kept && !result.gone && game.live.size() == 2);
        for (const auto& [id,w] : game.live) {
            assert(id > 100u+2*i && w.area == (i%2 ? 1 : 2));
            assert(w.bank == 0 && w.radius == 20);
            assert(w.old.x == 3 ? w.gradeRadius == 100 : w.grade == 4);
        }
    }
}
