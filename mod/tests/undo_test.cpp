// undo_test.cpp - the stick-edit undo stack (undo.h): cap and eviction, multi-stick steps, refused plants kept for
// another try, new ids followed by older steps, against a fake game holding sticks by colour and id
#include "../src/undo.h"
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

int main() {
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
        CHECK(r.label == "Delete 2 sticks (Red)" && r.kept == 1 && st.TopLabel() == "Delete 2 sticks (Red)");   // the kept step keeps it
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
    printf(g_fail ? "undo_test: %d FAILED\n" : "undo_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
