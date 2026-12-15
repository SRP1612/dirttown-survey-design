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
    bool Restore(const Was& w) {
        restores++;
        auto it = sticks.find({w.area, w.old.id});
        if (it == sticks.end()) return false;
        it->second = w.old;
        return true;
    }
};

int main() {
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
    printf(g_fail ? "undo_test: %d FAILED\n" : "undo_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
