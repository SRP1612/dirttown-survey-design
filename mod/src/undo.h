// undo.h - the stick-edit undo stack (pure logic, no game): steps with a cap, pop, and the id remap after re-planting.
//
// One step = every stick one action changed (a height nudge, a move, a delete, CLEAR ALL, an import ...). Each entry
// keeps the stick as it was: a moved / re-heighted stick is poked back by id, an added one (added) is pulled again,
// a removed one (removed) is planted back through the game and gets a NEW id from the game; older steps that name
// the old id must then follow it (Remap). Plants the game refuses (another stick within 0.5 m now) go back on the
// stack as a smaller step (Push again) so the player can clear the spot and press undo again.
// Stick ids are unique only within one save: the stack must be cleared on every new load / another save opened.
#pragma once
#include "stakeout.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

namespace undo {

// area: colour 0..7; idx: index in the game's order when it was kept (a hint: the list shifts, the id decides)
// added: undo pulls it; removed: undo plants it back; road: the colour's mode to put back (0 pad, 1 road, -1 leave)
struct Was { int area, idx; stake::Stick old; bool added = false, removed = false; int road = -1;
    bool ramp = false, from = false, to = false;
    double radius = 0, bank = -1;
};
using Step = std::vector<Was>;

constexpr int kDefaultCap = 50, kMinCap = 1, kMaxCap = 500;   // setting `undo steps`
inline size_t ClampCap(double v) {
    if (!std::isfinite(v)) return size_t(kDefaultCap);
    return size_t(std::lround(std::clamp(v, double(kMinCap), double(kMaxCap))));   // clamp first: long is 32-bit on MSVC
}

class Stack {
public:
    // a smaller cap drops the oldest steps at once
    void SetCap(size_t cap) { cap_ = std::clamp(cap, size_t(kMinCap), size_t(kMaxCap)); Trim(); }
    size_t Cap() const { return cap_; }
    // newest last; an empty step is not a step. Returns how many old steps fell off the bottom.
    size_t Push(Step s) {
        if (s.empty()) return 0;
        steps_.push_back(std::move(s));
        return Trim();
    }
    // takes the newest step off; false when there is none
    bool Pop(Step* out) {
        if (steps_.empty()) return false;
        *out = std::move(steps_.back());
        steps_.pop_back();
        return true;
    }
    // a stick planted back got a new id: every held step naming (area, oldId) follows it. Returns entries changed.
    size_t Remap(int area, uint32_t oldId, uint32_t newId) {
        if (oldId == newId) return 0;
        size_t n = 0;
        for (auto& s : steps_) for (auto& w : s) if (w.area == area && w.old.id == oldId) { w.old.id = newId; n++; }
        return n;
    }
    void Clear() { steps_.clear(); }
    bool Empty() const { return steps_.empty(); }
    size_t Size() const { return steps_.size(); }
    const Step& At(size_t i) const { return steps_[i]; }   // 0 = oldest (tests)
private:
    size_t Trim() {
        size_t n = 0;
        while (steps_.size() > cap_) { steps_.pop_front(); n++; }
        return n;
    }
    std::deque<Step> steps_;
    size_t cap_ = size_t(kDefaultCap);
};

// Undoes the newest step through ops (the game in the mod, a fake in the tests):
//   bool ops.Pull(const Was&)              an added stick: pull it by w.old.id (false: it is gone)
//   bool ops.Plant(const Was&, uint32_t*)  a removed stick: plant it back (and its colour's mode); the new id, 0 if
//                                          not known (false: the game refused, e.g. a stick within 0.5 m now)
//   bool ops.Restore(const Was&)           a moved / re-heighted stick: poke w.old back by id (false: it is gone)
// Refused plants stay on the stack as one smaller step for another try (kept); older steps follow new ids.
struct Result { int back = 0, gone = 0, kept = 0; bool none = false; };
template <class Ops> Result UndoTop(Stack& st, Ops& ops) {
    Result r; Step step, left;
    if (!st.Pop(&step)) { r.none = true; return r; }
    for (const Was& w : step) {
        if (w.added) { if (ops.Pull(w)) r.back++; else r.gone++; continue; }
        if (w.removed) {
            uint32_t id = 0;
            if (!ops.Plant(w, &id)) { left.push_back(w); r.kept++; continue; }
            r.back++;
            if (id) st.Remap(w.area, w.old.id, id);
            continue;
        }
        if (ops.Restore(w)) r.back++; else r.gone++;
    }
    st.Push(std::move(left));
    return r;
}

}  // namespace undo
