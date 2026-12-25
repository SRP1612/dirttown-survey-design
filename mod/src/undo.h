// undo.h - the stick-edit undo stack (pure logic, no game): steps with a cap, pop, and the id remap after re-planting.
//
// One step = every stick one action changed (a height nudge, a move, a delete, CLEAR ALL, an import ...). Each entry
// keeps the stick as it was: a moved / re-heighted stick is poked back by id, an added one (added) is pulled again,
// a removed one (removed) is planted back through the game and gets a NEW id from the game; older steps that name
// the old id must then follow it (Remap). Plants the game refuses (another stick within 0.5 m now) go back on the
// stack as a smaller step (Push again) so the player can clear the spot and press undo again.
// Stick ids are unique only within one save: the stack must be cleared on every new load / another save opened.
//
// Labels and redo (wave 1): every step carries a short label naming the action ("Move 5 sticks (Red)", "Clear All"),
// shown on the map's Undo / Redo buttons. Redo is a second Stack of the same type: UndoTop(undo, ops, &redo) records,
// for every stick it puts back, the stick's state just before (the step that redoes it, same label); UndoTop(redo, ops,
// &undo) is the redo. A new user action clears the redo stack (the caller's job: Push never does). A step built from
// several pushes (a batch move, a generated road) goes through Normalize first so a stick appears once in it.
#pragma once
#include "stakeout.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace undo {

// area: colour 0..7; idx: index in the game's order when it was kept (a hint: the list shifts, the id decides)
// added: undo pulls it; removed: undo plants it back; road: the colour's mode to put back (0 pad, 1 road, -1 leave)
struct Was { int area, idx; stake::Stick old; bool added = false, removed = false; int road = -1;
    bool ramp = false, from = false, to = false;
    double radius = 0, bank = -1, grade = -1, gradeRadius = -1;
    enum Kind { StickEdit, BendEdit, LoopEdit, RoadPathEdit, SegmentWidthEdit } kind = StickEdit;
    uint64_t fileKey = 0; // non-live design point
    bool loopOn = false;
    std::vector<uint32_t> order;
    roadpath::ColourPath roadPath;
    uint32_t segmentEnd = 0;
    double width = 0, widthShift = 0; // widthShift: toward the left from old.id to segmentEnd (bank::Width)
};
using Step = std::vector<Was>;

// Snapshot explicit choices only. Zero bank or grade is a choice, absence means automatic.
struct Overrides {
    using Values = std::map<uint64_t, double>;
    Values &radius, &bank, &length, &vertical;
    void Read(Was& w, uint64_t key) const {
        auto get = [key](const Values& m, double def) {
            auto i = m.find(key);
            return i == m.end() ? def : i->second;
        };
        w.radius = get(radius, 0);
        w.bank = get(bank, -1);
        w.grade = get(length, -1);
        w.gradeRadius = get(vertical, -1);
    }
    void Write(const Was& w, uint64_t key) const {
        auto put = [key](Values& m, double v, bool set) {
            if (set) m[key] = v;
            else m.erase(key);
        };
        put(radius, w.radius, w.radius > 0);
        put(bank, w.bank, w.bank >= 0);
        put(length, w.grade, w.grade >= 0);
        put(vertical, w.gradeRadius, w.grade < 0 && w.gradeRadius >= 0);
    }
};

constexpr int kDefaultCap = 50, kMinCap = 1, kMaxCap = 500;   // setting `undo steps`
inline size_t ClampCap(double v) {
    if (!std::isfinite(v)) return size_t(kDefaultCap);
    return size_t(std::lround(std::clamp(v, double(kMinCap), double(kMaxCap))));   // clamp first: long is 32-bit on MSVC
}

// "Move 5 sticks (Red)": verb + how many sticks the step holds + their colours (up to 3 named)
inline std::string Describe(const std::string& verb, const std::vector<Was>& step) {
    size_t n = 0; unsigned cols = 0;
    for (const Was& w : step) { n++; if (w.area >= 0 && w.area < 8) cols |= 1u << w.area; }
    std::string out = verb;
    if (n) out += " " + std::to_string(n) + (n == 1 ? " stick" : " sticks");
    int c = 0; for (int i = 0; i < 8; i++) if (cols >> i & 1) c++;
    if (c == 1 || c == 2 || c == 3) {
        out += " (";
        bool first = true;
        for (int i = 0; i < 8; i++) if (cols >> i & 1) { if (!first) out += ", "; out += stake::kStickCol[i]; first = false; }
        out += ")";
    } else if (c > 3) out += " (" + std::to_string(c) + " colours)";
    return out;
}

// one stick appears once in a step: a step made of several pushes (one user action) must put every stick back to its
// state BEFORE the action, and redo needs to read each stick once. Keeps the first entry per (area, stick id):
//   moved, moved again       -> the first (oldest state)
//   planted, then moved      -> the plant (undo pulls it)
//   planted, then pulled     -> neither (nothing changed)
//   moved, then pulled       -> one removal that plants the stick back as it was before the move
//   pulled                   -> nothing can follow it
inline Step Normalize(Step in) {
    Step out; out.reserve(in.size());
    for (Was& w : in) {
        size_t at = out.size();
        for (size_t i = 0; i < out.size(); i++) if (out[i].kind == w.kind && out[i].fileKey == w.fileKey && out[i].area == w.area && out[i].old.id == w.old.id && out[i].segmentEnd == w.segmentEnd) { at = i; break; }
        if (at == out.size()) { out.push_back(std::move(w)); continue; }
        Was& first = out[at];
        if (first.removed) continue;
        if (first.added) { if (w.removed) out.erase(out.begin() + std::ptrdiff_t(at)); continue; }
        if (w.removed) { Was r = w; r.old = first.old; r.idx = first.idx; first = std::move(r); }   // moved, then pulled
    }
    return out;
}

// Update every kind of reference in one entry, including the loop snapshot
// carried with a road-path edit. Returns the number of references changed.
inline size_t RemapWas(Was& w, int area, uint32_t oldId, uint32_t newId) {
    if (w.area != area || oldId == newId) return 0;
    size_t n = 0;
    if (w.kind == Was::LoopEdit || w.kind == Was::RoadPathEdit)
        for (auto& id : w.order) if (id == oldId) { id = newId; n++; }
    if (w.kind == Was::RoadPathEdit) {
        if (roadpath::Remap(w.roadPath, oldId, newId)) n++;
    } else if (w.kind != Was::LoopEdit) {
        if (w.old.id == oldId) { w.old.id = newId; n++; }
        if (w.segmentEnd == oldId) { w.segmentEnd = newId; n++; }
    }
    return n;
}

// Do not apply a path, loop or width that needs a missing stick. In particular,
// the next road sync would discard a one-stick branch before its replant retry.
using Replants = std::set<std::pair<int, uint32_t>>;
inline bool NeedsReplant(const Was& w, const Replants& pending) {
    if (w.added || w.removed || w.fileKey || pending.empty()) return false;
    auto needs = [&](uint32_t id) { return id && pending.count({w.area, id}); };
    auto any = [&](const auto& ids) { return std::any_of(ids.begin(), ids.end(), needs); };
    if (w.kind == Was::LoopEdit) return any(w.order);
    if (w.kind == Was::RoadPathEdit) {
        if (any(w.order) || any(w.roadPath.unlinked)) return true;
        for (const auto& c : w.roadPath.chains)
            if (any(c.ids) || needs(c.tieStartId) || needs(c.tieEndId)) return true;
        return false;
    }
    return needs(w.old.id) || (w.kind == Was::SegmentWidthEdit && needs(w.segmentEnd));
}

class Stack {
public:
    // a smaller cap drops the oldest steps at once
    void SetCap(size_t cap) { cap_ = std::clamp(cap, size_t(kMinCap), size_t(kMaxCap)); Trim(); }
    size_t Cap() const { return cap_; }
    // newest last; an empty step is not a step. Returns how many old steps fell off the bottom.
    size_t Push(Step s, std::string label = std::string()) {
        if (s.empty()) return 0;
        steps_.push_back({std::move(s), std::move(label)});
        return Trim();
    }
    // takes the newest step off; false when there is none
    bool Pop(Step* out, std::string* label = nullptr) {
        if (steps_.empty()) return false;
        *out = std::move(steps_.back().step);
        if (label) *label = std::move(steps_.back().label);
        steps_.pop_back();
        return true;
    }
    // a stick planted back got a new id: every held step naming (area, oldId) follows it. Returns entries changed.
    size_t Remap(int area, uint32_t oldId, uint32_t newId) {
        if (oldId == newId) return 0;
        size_t n = 0;
        for (auto& e : steps_) for (auto& w : e.step) n += RemapWas(w, area, oldId, newId);
        return n;
    }
    void Clear() { steps_.clear(); }
    bool Empty() const { return steps_.empty(); }
    size_t Size() const { return steps_.size(); }
    const Step& At(size_t i) const { return steps_[i].step; }   // 0 = oldest (tests)
    const std::string& LabelAt(size_t i) const { return steps_[i].label; }
    const std::string& TopLabel() const { static const std::string none; return steps_.empty() ? none : steps_.back().label; }
private:
    struct Entry { Step step; std::string label; };
    size_t Trim() {
        size_t n = 0;
        while (steps_.size() > cap_) { steps_.pop_front(); n++; }
        return n;
    }
    std::deque<Entry> steps_;
    size_t cap_ = size_t(kDefaultCap);
};

// Undoes the newest step through ops (the game in the mod, a fake in the tests):
//   bool ops.Pull(const Was&)              an added stick: pull it by w.old.id (false: it is gone)
//   bool ops.Plant(const Was&, uint32_t*)  a removed stick: plant it back (and its colour's mode); the new id, 0 if
//                                          not known (false: the game refused, e.g. a stick within 0.5 m now)
//   bool ops.Restore(const Was&)           a moved / re-heighted stick: poke w.old back by id (false: it is gone)
//   bool ops.Before(const Was&, Was*)      only with `other`: the entry that would redo w, read from the game BEFORE w is
//                                          undone: for an added stick the removal of it as it is now, for a moved one the
//                                          stick as it is now (false: it is gone, nothing to redo)
// Refused plants stay on the stack as one smaller step for another try (kept); older steps follow new ids.
// other: the opposite stack (the redo stack when undoing, the undo stack when redoing). The step that undoes this one
// is pushed there with the same label; a plant's new id is remapped on both stacks.
struct Result { int back = 0, gone = 0, kept = 0; bool none = false; std::string label; int untrackedArea = -1; };
template <class Ops> Result UndoTop(Stack& st, Ops& ops, Stack* other = nullptr) {
    Result r; Step step, left, rev;
    if (!st.Pop(&step, &r.label)) { r.none = true; return r; }
    // A split or replacement can reuse the exact same spot. Its inverse is built
    // in execution order, so on either stack free those spots before replanting.
    auto first = std::stable_partition(step.begin(), step.end(), [](const Was& w) { return w.added; });
    // Imports can list a path before the sticks it restores. Finish those
    // plants first, preserving the relative order of independent operations.
    Replants pending;
    for (const auto& w : step) if (w.removed) pending.emplace(w.area, w.old.id);
    if (!pending.empty()) std::stable_partition(first, step.end(), [&](const Was& w) { return !NeedsReplant(w, pending); });
    for (size_t i = 0; i < step.size(); ++i) {
        const Was& w = step[i];
        if (w.added) {
            Was b;
            const bool have = other && ops.Before(w, &b);
            if (ops.Pull(w)) { r.back++; if (have) rev.push_back(std::move(b)); } else r.gone++;
            continue;
        }
        if (w.removed) {
            uint32_t id = 0;
            if (!ops.Plant(w, &id)) { left.push_back(w); r.kept++; continue; }
            if (!id) {
                // Accepted but unverified. Never retry it, pull the old ID
                // as its inverse, or restore metadata with a guessed target.
                // Retain the rest of the step for a deliberate later retry.
                r.untrackedArea = w.area;
                const Replants unknown{{w.area, w.old.id}};
                for (size_t j = i+1; j < step.size(); ++j)
                    if (!NeedsReplant(step[j], unknown)) left.push_back(std::move(step[j]));
                break;
            }
            pending.erase({w.area, w.old.id});
            r.back++;
            {
                const int area = w.area; const uint32_t oldId = w.old.id;
                st.Remap(area, oldId, id); if (other) other->Remap(area, oldId, id);
                // The popped step is no longer on either stack. Its remaining
                // path/loop/width snapshots, and partial inverse, must follow too.
                for (size_t j = i + 1; j < step.size(); ++j) RemapWas(step[j], area, oldId, id);
                for (auto& entry : left) RemapWas(entry, area, oldId, id);
                for (auto& entry : rev) RemapWas(entry, area, oldId, id);
            }
            if (other) { Was a{w.area, w.idx, w.old, true}; a.old.id = id; rev.push_back(std::move(a)); }
            continue;
        }
        // Keep dependent snapshots with the refused plant. Count just the
        // physical refusals and take the inverse only when restoration runs.
        if (NeedsReplant(w, pending)) { left.push_back(w); continue; }
        Was b;
        const bool have = other && ops.Before(w, &b);
        if (ops.Restore(w)) { r.back++; if (have) rev.push_back(std::move(b)); } else r.gone++;
    }
    // After a missing post or a refused replant, neither the retry nor
    // the inverse necessarily contains the whole original operation.
    auto queue = [&](Stack& dest, Step& entries) {
        if (entries.empty()) return;
        const bool part = entries.size() < step.size() && !r.label.empty() && !r.label.starts_with("part of ");
        dest.Push(std::move(entries), part ? "part of " + r.label : r.label);
    };
    queue(st, left);
    if (other) queue(*other, rev);
    return r;
}

}  // namespace undo
