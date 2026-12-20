// undo_test.cpp - the stick-edit undo stack (undo.h): cap and eviction, multi-stick steps, refused plants kept for
// another try, new ids followed by older steps, against a fake game holding sticks by colour and id
#include "../src/undo.h"
#include "../src/bank.h"
#include <cstdio>
#include <map>
#include <set>
static int g_fail = 0;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("   FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); g_fail++; } } while (0)
using namespace undo;

static stake::Stick S(uint32_t id, float x = 0, float mark = 0) { return stake::Stick{x, 0, mark, 0, 0, id}; }
static Was Moved(int area, uint32_t id, float x = 0) { return Was{area, 0, S(id, x)}; }
static Was Added(int area, uint32_t id) { return Was{area, 0, S(id), true}; }
static Was Removed(int area, uint32_t id, float x) { return Was{area, 0, S(id, x), false, true}; }

// a fake game: sticks per colour by id; plants refused at x in `blocked`; new ids count up per save
struct Game {
    std::map<std::pair<int, uint32_t>, stake::Stick> sticks;
    std::set<float> blocked;
    uint32_t next = 100;
    int pulls = 0, plants = 0, restores = 0;
    bool Pull(const Was& w) { pulls++; return sticks.erase({w.area, w.old.id}) > 0; }
    bool Plant(const Was& w, uint32_t* id) {
        plants++;
        if (blocked.count(w.old.x)) return false;
        stake::Stick s = w.old; s.id = next++;
        sticks[{w.area, s.id}] = s; *id = s.id;
        return true;
    }
    // the entry that redoes w, read before it is undone (undo.h's Before)
    bool Before(const Was& w, Was* b) {
        auto it = sticks.find({w.area, w.old.id});
        if (it == sticks.end()) return false;
        *b = w; b->old = it->second;
        if (w.added) { b->added = false; b->removed = true; }
        return true;
    }
    bool Restore(const Was& w) {
        restores++;
        auto it = sticks.find({w.area, w.old.id});
        if (it == sticks.end()) return false;
        it->second = w.old;
        return true;
    }
};

// Models the native branch action: topology is stored separately from game sticks,
// and Before/Restore snapshot exactly the path state around an undo operation.
struct PathGame : Game {
    roadpath::ColourPath path;
    std::vector<uint32_t> loop;
    bank::RoadWidths widths;
    bool Plant(const Was& w, uint32_t* id) {
        if (!Game::Plant(w, id)) return false;
        if (w.area == 0) {
            roadpath::Remap(path, w.old.id, *id);
            for (auto& v : loop) if (v == w.old.id) v = *id;
        }
        auto copy = widths; widths.clear();
        for (const auto& [oldKey, value] : copy) {
            auto [area, a, b] = oldKey;
            if (area == w.area && a == w.old.id) a = *id;
            if (area == w.area && b == w.old.id) b = *id;
            widths[bank::RoadWidthKey(area, a, b)] = value;
        }
        return true;
    }
    bool Before(const Was& w, Was* b) {
        if (w.kind == Was::RoadPathEdit) { *b = w; b->roadPath = path; b->order = loop; return true; }
        if (w.kind == Was::LoopEdit) { *b = w; b->order = loop; return true; }
        if (w.kind == Was::SegmentWidthEdit) {
            *b = w; b->width = bank::LegWidth(widths, w.area, w.old.id, w.segmentEnd, 0); return true;
        }
        return Game::Before(w, b);
    }
    bool Restore(const Was& w) {
        if (w.kind == Was::RoadPathEdit) { path = w.roadPath; loop = w.order; return true; }
        if (w.kind == Was::LoopEdit) { loop = w.order; return true; }
        if (w.kind == Was::SegmentWidthEdit) {
            const auto key = bank::RoadWidthKey(w.area, w.old.id, w.segmentEnd);
            if (w.width > 0) widths[key] = w.width; else widths.erase(key);
            return true;
        }
        return Game::Restore(w);
    }
};
static Was PathBefore(int area, const roadpath::ColourPath& path) {
    Was w{}; w.area = area; w.kind = Was::RoadPathEdit; w.roadPath = path; return w;
}

int main() {
    {
        // The native edit succeeded, but no fresh ID was available. Never
        // guess the old ID for Redo, retry that plant or install its path.
        struct Untracked : PathGame {
            bool Plant(const Was& w, uint32_t* id) {
                if (w.area) return PathGame::Plant(w, id);
                uint32_t actual = 0; *id = 0;
                return Game::Plant(w, &actual);
            }
        } g;
        Stack back, forward;
        roadpath::ColourPath path; roadpath::SeedFromOrder(path, {3,4});
        Was width{}; width.kind=Was::SegmentWidthEdit; width.area=0; width.old.id=3; width.segmentEnd=4; width.width=8;
        back.Push({Removed(0,4,10), Removed(1,4,20), PathBefore(0,path), width}, "Replant");
        CHECK(UndoTop(back,g,&forward).untrackedArea==0);
        CHECK(g.plants==1 && g.sticks.count({0,100}) && forward.Empty() && !g.path.manual && g.widths.empty());
        CHECK(back.Size()==1 && back.At(0).size()==1 && back.At(0)[0].area==1);
        CHECK(UndoTop(back,g,&forward).back==1 && g.plants==2 && g.sticks.count({1,101}));
        CHECK(UndoTop(forward,g,&back).back==1 && g.pulls==1 && g.sticks.count({0,100}) && !g.sticks.count({1,101}));
    }
    {
        Overrides::Values r, b, length, vertical;
        Overrides maps{r, b, length, vertical};
        Was automatic = Moved(1, 4); automatic.kind = Was::BendEdit;
        maps.Read(automatic, 4);
        r[4] = 15; b[4] = 0; length[4] = 0;
        Was manual = automatic; maps.Read(manual, 4);
        maps.Write(automatic, 4);
        CHECK(r.empty() && b.empty() && length.empty() && vertical.empty());
        vertical[4] = 200;
        Was curve = automatic; maps.Read(curve, 4);
        maps.Write(manual, 4);
        CHECK(r.at(4) == 15 && b.at(4) == 0 && length.at(4) == 0 && vertical.empty());
        maps.Write(curve, 4);
        CHECK(vertical.at(4) == 200 && length.empty() && b.empty() && r.empty());
        Was loop = Moved(1, 0); loop.kind = Was::LoopEdit; loop.loopOn = true; loop.order = {3,4,5};
        Stack st; st.Push({loop, manual});
        CHECK(st.Remap(1, 4, 12) == 2);
        CHECK(st.At(0)[0].order == std::vector<uint32_t>({3,12,5}) && st.At(0)[1].old.id == 12);
    }
    {
        struct Replacement : Game {
            std::vector<int> calls;
            bool Pull(const Was& w) { calls.push_back(-w.area); return Game::Pull(w); }
            bool Plant(const Was& w, uint32_t* id) { calls.push_back(w.area); return Game::Plant(w, id); }
        } game;
        game.sticks[{1, 10}] = S(10); game.sticks[{2, 20}] = S(20);
        Stack undoStack, redoStack;
        undoStack.Push({Removed(3, 30, 0), Added(1, 10), Removed(4, 40, 0), Added(2, 20)});
        CHECK(UndoTop(undoStack, game, &redoStack).back == 4);
        CHECK(game.calls == std::vector<int>({-1,-2,3,4}));
        game.calls.clear();
        CHECK(UndoTop(redoStack, game, &undoStack).back == 4);
        CHECK(game.calls == std::vector<int>({-3,-4,1,2}));
    }
    {   // the cap: oldest steps fall off; empty steps are not steps
        Stack st;
        CHECK(st.Cap() == 50 && st.Empty());
        CHECK(st.Push({}) == 0 && st.Empty());
        size_t dropped = 0;
        for (uint32_t i = 1; i <= 60; i++) dropped += st.Push({Moved(0, i)});
        CHECK(st.Size() == 50 && dropped == 10);
        CHECK(st.At(0)[0].old.id == 11 && st.At(49)[0].old.id == 60);
        Step s; CHECK(st.Pop(&s) && s[0].old.id == 60 && st.Size() == 49);
        st.SetCap(5);                                        // a smaller cap drops the oldest at once
        CHECK(st.Size() == 5 && st.At(0)[0].old.id == 55 && st.At(4)[0].old.id == 59);
        st.SetCap(0); CHECK(st.Cap() == 1 && st.Size() == 1 && st.At(0)[0].old.id == 59);
        st.SetCap(100000); CHECK(st.Cap() == 500);
        for (uint32_t i = 0; i < 600; i++) st.Push({Moved(1, i)});
        CHECK(st.Size() == 500 && st.At(0)[0].old.id == 100);
        st.Clear(); CHECK(st.Empty() && !st.Pop(&s));
    }
    {   // the setting
        CHECK(ClampCap(50) == 50); CHECK(ClampCap(0) == 1); CHECK(ClampCap(-5) == 1); CHECK(ClampCap(1e9) == 500); CHECK(ClampCap(9999999999.0) == 500); CHECK(ClampCap(-9999999999.0) == 1);
        CHECK(ClampCap(12.6) == 13); CHECK(ClampCap(std::nan("")) == 50); CHECK(ClampCap(HUGE_VAL) == 50);
    }
    {   // nothing to undo
        Stack st; Game g;
        Result r = UndoTop(st, g);
        CHECK(r.none && r.back == 0 && g.pulls + g.plants + g.restores == 0);
    }
    {   // a multi-stick step undoes as one, newest step first; a stick gone since counts as gone
        Stack st; Game g;
        g.sticks[{0, 1}] = S(1, 5); g.sticks[{0, 2}] = S(2, 6); g.sticks[{3, 1}] = S(1, 7);
        st.Push({Moved(0, 1, 1), Moved(0, 2, 2), Moved(3, 1, 3)});   // MOVE ALL over two colours (same id, other colour)
        st.Push({Added(0, 2)});                                       // then a planted stick
        Result r = UndoTop(st, g);
        CHECK(!r.none && r.back == 1 && r.gone == 0 && g.pulls == 1 && st.Size() == 1);
        CHECK(!g.sticks.count({0, 2}));
        r = UndoTop(st, g);                                           // the move: stick 0/2 is gone now
        CHECK(r.back == 2 && r.gone == 1 && r.kept == 0 && st.Empty());
        CHECK(g.sticks[{0, 1}].x == 1 && g.sticks[{3, 1}].x == 3);
    }
    {   // a refused plant stays on the stack as a smaller step; the rest of the step is done
        Stack st; Game g;
        g.blocked.insert(2);
        st.Push({Removed(4, 7, 1), Removed(4, 8, 2), Removed(4, 9, 3)});   // CLEAR of a colour
        Result r = UndoTop(st, g);
        CHECK(r.back == 2 && r.kept == 1 && st.Size() == 1);
        CHECK(st.At(0).size() == 1 && st.At(0)[0].old.id == 8 && st.At(0)[0].removed);
        r = UndoTop(st, g);                                          // still blocked: kept again, nothing lost
        CHECK(r.back == 0 && r.kept == 1 && st.Size() == 1);
        g.blocked.clear();                                           // the player moves the other stick away
        r = UndoTop(st, g);
        CHECK(r.back == 1 && r.kept == 0 && st.Empty() && g.sticks.size() == 3);
    }
    {   // the kept step goes back on top, even at the cap; the oldest step makes room
        Stack st; st.SetCap(2); Game g; g.blocked.insert(1);
        st.Push({Moved(0, 50)}); st.Push({Moved(0, 51)});
        st.Push({Removed(0, 9, 1), Removed(0, 10, 2)});              // drops step 50
        Result r = UndoTop(st, g);
        CHECK(r.kept == 1 && st.Size() == 2 && st.At(0)[0].old.id == 51 && st.At(1)[0].old.id == 9);
    }
    {   // a stick planted back gets a new id: older steps about it follow, other colours and ids do not
        Stack st; Game g;
        g.sticks[{2, 5}] = S(5, 0); g.sticks[{2, 6}] = S(6, 0);
        st.Push({Moved(2, 5, 10)});                                  // 1: moved stick 5 (was at 10)
        st.Push({Moved(1, 5, 11), Moved(2, 6, 12)});                 // 2: another colour's 5, and stick 6
        g.sticks.erase({2, 5});
        st.Push({Removed(2, 5, 20)});                                // 3: deleted stick 5 (at 20 then)
        Result r = UndoTop(st, g);                                   // plants it back as id 100
        CHECK(r.back == 1 && g.sticks.count({2, 100}) && g.sticks[{2, 100}].x == 20);
        CHECK(st.At(0)[0].old.id == 100);                            // followed
        CHECK(st.At(1)[0].old.id == 5 && st.At(1)[0].area == 1);     // another colour: untouched
        CHECK(st.At(1)[1].old.id == 6);
        r = UndoTop(st, g);                                          // colour 1 has no stick 5: gone; 6 restored
        CHECK(r.back == 1 && r.gone == 1);
        r = UndoTop(st, g);                                          // the first move finds the re-planted stick
        CHECK(r.back == 1 && r.gone == 0 && g.sticks[{2, 100}].x == 10);
    }
    {   // delete, undo (new id), then a plant undone after it: a chain of re-plants keeps following
        Stack st; Game g;
        st.Push({Added(0, 3)});                                      // planted 3
        st.Push({Removed(0, 3, 4)});                                 // then deleted it
        UndoTop(st, g);                                              // back as 100
        CHECK(st.At(0)[0].old.id == 100 && st.At(0)[0].added);
        Result r = UndoTop(st, g);                                   // pulling the planted stick pulls 100
        CHECK(r.back == 1 && g.sticks.empty());
    }
    {   // Remap alone: counts, and same id is a no-op
        Stack st; st.Push({Moved(0, 1), Moved(0, 1), Moved(1, 1)}); st.Push({Added(0, 1)});
        CHECK(st.Remap(0, 1, 9) == 3 && st.Remap(0, 9, 9) == 0 && st.Remap(5, 1, 2) == 0);
    }
    {   // labels: kept beside the steps, popped with them, kept through a refused plant
        Stack st; Game g; g.blocked.insert(2);
        CHECK(st.TopLabel().empty());
        st.Push({Moved(0, 1, 1)}, "Move 1 stick (Red)");
        st.Push({Removed(0, 7, 1), Removed(0, 8, 2)}, "Delete 2 sticks (Red)");
        st.Push({Moved(0, 2, 1)});                                   // no label: the old call sites
        CHECK(st.TopLabel().empty() && st.LabelAt(0) == "Move 1 stick (Red)" && st.LabelAt(1) == "Delete 2 sticks (Red)");
        Step s; std::string lab;
        CHECK(st.Pop(&s, &lab) && lab.empty());
        CHECK(st.TopLabel() == "Delete 2 sticks (Red)");
        Result r = UndoTop(st, g);
        CHECK(r.label == "Delete 2 sticks (Red)" && r.kept == 1 && st.TopLabel() == "part of Delete 2 sticks (Red)");
        CHECK(UndoTop(st, g).kept == 1 && st.TopLabel() == "part of Delete 2 sticks (Red)");
        CHECK(Describe("Move", {Moved(0, 1), Moved(0, 2)}) == "Move 2 sticks (Red)");
        CHECK(Describe("Delete", {Moved(3, 1)}) == "Delete 1 stick (Green)");
        CHECK(Describe("Move", {Moved(0, 1), Moved(1, 1)}) == "Move 2 sticks (Red, Blue)");
        CHECK(Describe("Move", {Moved(0, 1), Moved(1, 1), Moved(2, 1), Moved(3, 1)}) == "Move 4 sticks (4 colours)");
        CHECK(Describe("Clear", {}) == "Clear");
    }
    {   // Normalize: one entry per stick, the state before the whole action
        Step s = {Moved(0, 1, 5), Moved(0, 1, 6), Moved(0, 2, 7), Moved(1, 1, 8)};   // stick 1 moved twice; other colour's 1
        Step n = Normalize(s);
        CHECK(n.size() == 3 && n[0].old.x == 5 && n[1].old.id == 2 && n[2].area == 1);
        n = Normalize({Added(0, 9), Moved(0, 9, 3)});                  // planted then moved: the plant
        CHECK(n.size() == 1 && n[0].added);
        n = Normalize({Added(0, 9), Removed(0, 9, 3), Moved(0, 4)});   // planted then pulled: nothing
        CHECK(n.size() == 1 && n[0].old.id == 4);
        n = Normalize({Moved(0, 5, 1), Removed(0, 5, 2)});             // moved, then pulled: plant back as before the move
        CHECK(n.size() == 1 && n[0].removed && n[0].old.x == 1);
        n = Normalize({Removed(0, 5, 2), Moved(0, 5, 3)});             // nothing follows a pull
        CHECK(n.size() == 1 && n[0].removed);
        CHECK(Normalize({}).empty());
    }
    {   // redo: a move undone, then redone; and undone again
        Stack st, rd; Game g;
        g.sticks[{0, 1}] = S(1, 5);                                    // the stick is at x 5 now (was 1 before the move)
        st.Push({Moved(0, 1, 1)}, "Move 1 stick (Red)");
        Result r = UndoTop(st, g, &rd);
        CHECK(r.back == 1 && g.sticks[{0, 1}].x == 1 && st.Empty() && rd.Size() == 1 && rd.TopLabel() == "Move 1 stick (Red)");
        CHECK(rd.At(0)[0].old.x == 5);
        r = UndoTop(rd, g, &st);                                       // redo
        CHECK(r.back == 1 && g.sticks[{0, 1}].x == 5 && rd.Empty() && st.Size() == 1 && st.TopLabel() == "Move 1 stick (Red)");
        r = UndoTop(st, g, &rd);                                       // and the undo again lands where it did
        CHECK(g.sticks[{0, 1}].x == 1 && rd.Size() == 1);
    }
    {   // redo of a deleted stick: undo plants it (a new id), redo pulls it, undo plants again (another id), all remapped
        Stack st, rd; Game g;
        st.Push({Removed(2, 5, 20)}, "Delete 1 stick (Yellow)");
        UndoTop(st, g, &rd);                                           // planted back as 100
        CHECK(g.sticks.count({2, 100}) && rd.Size() == 1 && rd.At(0)[0].added && rd.At(0)[0].old.id == 100);
        Result r = UndoTop(rd, g, &st);                                // redo: pulled again
        CHECK(r.back == 1 && g.sticks.empty() && st.Size() == 1 && st.At(0)[0].removed && st.At(0)[0].old.x == 20);
        r = UndoTop(st, g, &rd);                                       // undo: planted as 101; rd's entry follows
        CHECK(g.sticks.count({2, 101}) && rd.At(0)[0].old.id == 101);
        r = UndoTop(rd, g, &st);
        CHECK(r.back == 1 && g.sticks.empty());
    }
    {   // redo of an added stick: undo pulls it, redo plants it, the id follows on the undo stack
        Stack st, rd; Game g;
        g.sticks[{0, 3}] = S(3, 9);
        st.Push({Added(0, 3)}, "Add 1 stick (Red)");
        UndoTop(st, g, &rd);
        CHECK(g.sticks.empty() && rd.Size() == 1 && rd.At(0)[0].removed && rd.At(0)[0].old.x == 9);
        UndoTop(rd, g, &st);                                           // redo plants it: id 100
        CHECK(g.sticks.count({0, 100}) && st.At(0)[0].added && st.At(0)[0].old.id == 100);
        UndoTop(st, g, &rd);
        CHECK(g.sticks.empty());
    }
    {   // a refused plant leaves a smaller undo step and redoes only what was done
        Stack st, rd; Game g; g.blocked.insert(2);
        g.sticks[{0, 1}] = S(1, 5);
        st.Push({Moved(0, 1, 1), Removed(0, 8, 2)}, "Batch");
        Result r = UndoTop(st, g, &rd);
        CHECK(r.back == 1 && r.kept == 1 && st.Size() == 1 && rd.Size() == 1 && rd.At(0).size() == 1);
        CHECK(st.TopLabel() == "part of Batch" && rd.TopLabel() == "part of Batch");
    }
    {   // The game already pulled one post. Neither Redo nor its inverse includes it.
        Stack st, rd; Game g;
        for (uint32_t id : {1u, 2u, 4u}) g.sticks[{0, id}] = S(id, float(id));
        st.Push({Added(0, 1), Added(0, 2), Added(0, 3), Added(0, 4)}, "New Red road (4)");
        const auto r = UndoTop(st, g, &rd);
        CHECK(r.gone == 1 && r.back == 3 && g.sticks.empty() && st.Empty());
        CHECK(rd.TopLabel() == "part of New Red road (4)");
        CHECK(UndoTop(rd, g, &st).back == 3 && g.sticks.size() == 3);
        CHECK(st.TopLabel() == "part of New Red road (4)");
        CHECK(UndoTop(st, g, &rd).back == 3 && rd.TopLabel() == "part of New Red road (4)");
    }
    {   // A fully blocked step remains complete.
        Stack st, rd; Game g; g.blocked.insert(2);
        st.Push({Removed(0, 8, 2)}, "Delete 1 stick (Red)");
        CHECK(UndoTop(st, g, &rd).kept == 1 && rd.Empty() && st.TopLabel() == "Delete 1 stick (Red)");
    }
    {   // a stick that is gone has no redo entry
        Stack st, rd; Game g;
        st.Push({Moved(0, 1, 1)}, "x");
        Result r = UndoTop(st, g, &rd);
        CHECK(r.gone == 1 && rd.Empty());
    }
    {   // undoing a NEW ROAD (video review 6): a stick that existed before it stays, with the earlier edits to it
        Stack st; Game g;
        g.sticks[{0, 1}] = S(1, 7, 28.5f);                      // R1, planted and raised before the road
        st.Push({Moved(0, 1, 5)}, "Height 1 stick (Red)");
        for (uint32_t id = 2; id <= 4; id++) g.sticks[{0, id}] = S(id, float(id) * 10);
        st.Push({Added(0, 2), Added(0, 3), Added(0, 4)}, "New Red road (3)");
        Result r = UndoTop(st, g);
        CHECK(r.back == 3 && r.gone == 0 && g.sticks.size() == 1 && g.sticks.count({0, 1}) == 1);   // only the road's 3 went
        r = UndoTop(st, g);
        CHECK(r.back == 1 && r.gone == 0 && g.sticks.at({0, 1}).x == 5.0f);
    }
    {   // A same-colour branch survives undo/redo when the game assigns a new id.
        Stack undoStack, redoStack; PathGame g;
        g.sticks[{0,1}] = S(1, 0); g.sticks[{0,2}] = S(2, 10); g.sticks[{0,3}] = S(3, 12);
        roadpath::SeedFromOrder(g.path, {1,2});
        const Was before = PathBefore(0, g.path);
        roadpath::StartBranchChain(g.path, 3, 0);
        undoStack.Push({before, Added(0,3)}, "Start same-colour branch");
        CHECK(UndoTop(undoStack, g, &redoStack).back == 2);
        CHECK(g.path.chains.size() == 1 && !g.sticks.count({0,3}));
        CHECK(UndoTop(redoStack, g, &undoStack).back == 2);
        CHECK(g.sticks.count({0,100}) == 1);
        CHECK(g.path.chains.size() == 2 && g.path.chains[1].ids == std::vector<uint32_t>({100}));
        const std::vector<roadpath::Pt> pts = {{0,0,1}, {10,0,2}, {12,0,100}};
        const auto resolved = roadpath::Resolve(pts, g.path);
        CHECK(resolved.chains.size() == 2 && resolved.chains[1].indices == std::vector<size_t>({2}));
        for (uint32_t next : {101u, 102u, 103u}) {
            CHECK(UndoTop(undoStack, g, &redoStack).back == 2);
            CHECK(g.path.chains.size() == 1 && !g.sticks.count({0, next-1}));
            CHECK(UndoTop(redoStack, g, &undoStack).back == 2);
            CHECK(g.sticks.count({0,next}) && g.path.chains.size() == 2 &&
                  g.path.chains[1].ids == std::vector<uint32_t>({next}));
            const auto nextResolved = roadpath::Resolve({{0,0,1}, {10,0,2}, {12,0,next}}, g.path);
            CHECK(nextResolved.chains.size() == 2 && nextResolved.chains[1].indices == std::vector<size_t>({2}));
        }
    }
    {   // A refused branch redo must keep the path with the replant. Otherwise
        // the normal frame sync drops its missing singleton before the retry.
        Stack back, forward; PathGame g;
        g.sticks[{0,1}] = S(1,0); g.sticks[{0,2}] = S(2,10); g.sticks[{0,3}] = S(3,12);
        roadpath::SeedFromOrder(g.path, {1,2});
        const Was before = PathBefore(0, g.path);
        roadpath::StartBranchChain(g.path, 3);
        back.Push({before, Added(0,3)}, "Start same-colour branch");
        CHECK(UndoTop(back, g, &forward).back == 2);
        g.blocked.insert(12);
        for (int attempt = 0; attempt < 2; ++attempt) {
            const auto result = UndoTop(forward, g, &back);
            CHECK(result.back == 0 && result.kept == 1 && !result.gone);
            CHECK(back.Empty() && forward.Size() == 1 && forward.At(0).size() == 2);
            CHECK(g.path == before.roadPath);
            const std::vector<roadpath::Pt> trunk = {{0,0,1}, {10,0,2}};
            roadpath::Set paths; paths.col[0] = g.path;
            roadpath::Sync(paths, 0, trunk, roadpath::Resolve(trunk, g.path), false);
            g.path = paths.col[0];
        }
        g.blocked.clear();
        CHECK(UndoTop(forward, g, &back).back == 2);
        CHECK(back.Size() == 1 && forward.Empty() && g.sticks.count({0,100}));
        const auto resolved = roadpath::Resolve({{0,0,1}, {10,0,2}, {12,0,100}}, g.path);
        CHECK(resolved.chains.size() == 2 && resolved.chains[1].indices == std::vector<size_t>({2}));
        CHECK(UndoTop(back, g, &forward).back == 2 && g.path == before.roadPath);
        CHECK(UndoTop(forward, g, &back).back == 2 && g.sticks.count({0,101}));
        CHECK(g.path.chains.size() == 2 && g.path.chains[1].ids == std::vector<uint32_t>({101}));
    }
    {   // Import-style ordering can put topology before plants. Only entries
        // that need a refused id in this colour should wait for the retry.
        Stack back, forward; PathGame g;
        g.sticks[{0,1}] = S(1,0); g.sticks[{0,2}] = S(2,10);
        g.sticks[{1,3}] = S(3,40); g.sticks[{1,4}] = S(4,50);
        roadpath::SeedFromOrder(g.path, {1,2});
        const auto trunk = g.path;
        Was path = PathBefore(0, trunk);
        roadpath::StartBranchChain(path.roadPath, 3);
        path.roadPath.chains.back().ids.push_back(4);
        Was width{}; width.area = 0; width.kind = Was::SegmentWidthEdit;
        width.old.id = 3; width.segmentEnd = 4; width.width = 5;
        Was otherLeg = width; otherLeg.old.id = 1; otherLeg.segmentEnd = 2; otherLeg.width = 8;
        Was otherColour = width; otherColour.area = 1; otherColour.width = 7;
        forward.Push({path, Removed(0,3,12), Removed(0,4,14), width, otherLeg, otherColour, Moved(1,3,41)});
        g.blocked.insert(12);
        const auto result = UndoTop(forward, g, &back);
        CHECK(result.kept == 1 && result.back == 4 && !result.gone);
        CHECK(g.path == trunk && forward.Size() == 1 && forward.At(0).size() == 3);
        CHECK(g.sticks.count({0,100}) && g.sticks.at({1,3}).x == 41);
        CHECK(g.widths.size() == 2 && bank::LegWidth(g.widths,0,1,2,0) == 8 && bank::LegWidth(g.widths,1,3,4,0) == 7);
        g.blocked.clear();
        CHECK(UndoTop(forward, g, &back).back == 3);
        CHECK(g.path.chains.size() == 2 && g.path.chains[1].ids == std::vector<uint32_t>({101,100}));
        CHECK(g.widths.size() == 3 && bank::LegWidth(g.widths,0,100,101,0) == 5 && bank::LegWidth(g.widths,1,3,4,0) == 7);
        CHECK(UndoTop(back, g, &forward).back == 3 && g.path == trunk && !g.sticks.count({0,101}));
        CHECK(g.widths.size() == 2 && !g.widths.count({0,100,101}));
        CHECK(UndoTop(back, g, &forward).back == 4 && !g.sticks.count({0,100}) && g.sticks.at({1,3}).x == 40);
        CHECK(g.widths.empty());
        CHECK(UndoTop(forward, g, &back).back == 4 && UndoTop(forward, g, &back).back == 3);
        CHECK(g.path.chains.size() == 2 && g.path.chains[1].ids == std::vector<uint32_t>({103,102}));
        CHECK(g.widths.size() == 3 && bank::LegWidth(g.widths,0,102,103,0) == 5 && bank::LegWidth(g.widths,1,3,4,0) == 7);
    }
    {   // A refused id can also be referenced only by a tie, an unlinked
        // stick, a saved loop order or the second endpoint of a width.
        const Replants pending = {{0,3}};
        roadpath::ColourPath cp; roadpath::SeedFromOrder(cp, {1,2});
        Was w = PathBefore(0, cp);
        CHECK(!NeedsReplant(w, pending));
        w.roadPath.chains[0].tieEndId = 3; CHECK(NeedsReplant(w, pending));
        w.roadPath = cp; w.roadPath.unlinked = {3}; CHECK(NeedsReplant(w, pending));
        w.roadPath = cp; w.order = {1,2,3}; CHECK(NeedsReplant(w, pending));
        w.kind = Was::LoopEdit; CHECK(NeedsReplant(w, pending));
        w.kind = Was::SegmentWidthEdit; w.old.id = 1; w.segmentEnd = 3; CHECK(NeedsReplant(w, pending));
        w.area = 1; CHECK(!NeedsReplant(w, pending));
    }
    {   // Multiple replants must update each pending path, loop and width endpoint, in their own colour.
        Stack undoStack, redoStack; PathGame g;
        roadpath::SeedFromOrder(g.path, {1,2});
        Was path = PathBefore(0, g.path);
        roadpath::StartBranchChain(path.roadPath, 3, 0);
        path.roadPath.chains.back().ids.push_back(4);
        path.roadPath.chains.back().tieStartId = 3;
        path.roadPath.unlinked.push_back(4);
        path.order = {1,3,4};
        Was width{}; width.area = 0; width.kind = Was::SegmentWidthEdit;
        width.old.id = 3; width.segmentEnd = 4; width.width = 8.5;
        Was otherColour = width; otherColour.area = 1;
        undoStack.Push({otherColour});
        redoStack.Push({Removed(0,3,12), Removed(0,4,14), path, width});
        const auto result = UndoTop(redoStack, g, &undoStack);
        CHECK(result.back == 4 && result.kept == 0);
        CHECK(g.sticks.count({0,100}) && g.sticks.count({0,101}));
        CHECK(g.path.chains.size() == 2 && g.path.chains[1].ids == std::vector<uint32_t>({100,101}));
        CHECK(g.path.chains[1].tieStartId == 100 && g.path.unlinked == std::vector<uint32_t>({101}));
        CHECK(g.loop == std::vector<uint32_t>({1,100,101}));
        CHECK(bank::LegWidth(g.widths,0,100,101,0) == 8.5);
        CHECK(undoStack.At(0)[0].old.id == 3 && undoStack.At(0)[0].segmentEnd == 4);
        CHECK(UndoTop(undoStack, g, &redoStack).back == 4);
        CHECK(!g.sticks.count({0,100}) && !g.sticks.count({0,101}));
        CHECK(UndoTop(redoStack, g, &undoStack).back == 4);
        CHECK(g.path.chains.size() == 2 && g.path.chains[1].ids == std::vector<uint32_t>({102,103}));
        CHECK(g.loop == std::vector<uint32_t>({1,102,103}) && bank::LegWidth(g.widths,0,102,103,0) == 8.5);
    }
    {   // RoadPathEdit also carries a loop snapshot; stacked history must follow both.
        roadpath::ColourPath path; roadpath::SeedFromOrder(path, {1,3});
        Was w = PathBefore(0, path); w.order = {1,3};
        Stack stack; stack.Push({w});
        CHECK(stack.Remap(0,3,100) == 2);
        CHECK(stack.At(0)[0].roadPath.chains[0].ids == std::vector<uint32_t>({1,100}));
        CHECK(stack.At(0)[0].order == std::vector<uint32_t>({1,100}));
    }
    {   // A path snapshot already collected for the inverse follows a later replant too.
        Stack undoStack, redoStack; PathGame g;
        roadpath::SeedFromOrder(g.path, {1,3}); g.loop = {1,3};
        roadpath::ColourPath before; roadpath::SeedFromOrder(before, {1});
        undoStack.Push({PathBefore(0,before), Removed(0,3,12)});
        CHECK(UndoTop(undoStack, g, &redoStack).back == 2);
        CHECK(redoStack.At(0)[0].roadPath.chains[0].ids == std::vector<uint32_t>({1,100}));
        CHECK(redoStack.At(0)[0].order == std::vector<uint32_t>({1,100}));
    }
    printf(g_fail ? "undo_test: %d FAILED\n" : "undo_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
