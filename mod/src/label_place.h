// label_place.h - where the world overlay's labels go, so they stop fighting (#66).
//
// The overlay used to draw each label as it came and drop any that touched an earlier one. Draw order picked the
// winner, and as the camera bobbed a pixel two neighbours traded places every frame: a curve ring's height, the stick
// standing on it and its ON GRADE line flickered in turn. Here a frame's labels are gathered first, then placed:
//   - by priority (the selected stick, then sticks, bends, curve rings, banks ...), not by draw order;
//   - a label that showed last frame goes before a new one of the same priority, and keeps its spot until something
//     of higher priority needs it; a new one must clear the others by a margin before it shows (hysteresis);
//   - lines that belong together (a stick's name and its cut / fill) show together or not at all;
//   - a label that does not fit where it is asked tries one step up, then one step down; it keeps the spot it took
//     until its own spot is clear by the margin again.
// No Dear ImGui here: survey_design.cpp draws what Place keeps.
#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>
#include <unordered_map>
#include <vector>

namespace lblplace {

struct Box {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Hits(const Box& o, float grow) const {             // grow > 0: a margin round this box; < 0: a little slack
        return x0 - grow < o.x1 && o.x0 < x1 + grow && y0 - grow < o.y1 && o.y0 < y1 + grow;
    }
    Box Moved(float dy) const { return {x0, y0 + dy, x1, y1 + dy}; }
};

struct Item {
    Box box;            // on screen, where the caller asked for it
    int pri = 0;        // lower places first
    uint64_t key = 0;   // the same label frame to frame (what it marks, not its text)
    int group = -1;     // items with the same group >= 0 are placed together
};

// Different features can snap to the same spot. Project IDs survive reordering.
// Native chains belong to a colour, while legacy files only have a feature index.
inline uint64_t FeatureKey(uint32_t elementId, int area, int chain, size_t index) {
    if (elementId) return elementId;
    if (area >= 0) return ((uint64_t(area) + 1) << 32) | uint32_t(chain);
    return (1ull << 63) | index;
}

// Identify the label by its feature, kind, world spot (to 1 cm in plan) and line.
inline uint64_t Key(int kind, double x, double z, int line = 0, uint64_t feature = 0) {
    auto q = [](double v) { return uint64_t(int64_t(v * 100 + (v >= 0 ? 0.5 : -0.5))); };
    uint64_t h = 1469598103934665603ull;
    for (uint64_t v : {uint64_t(kind), q(x), q(z), uint64_t(line), feature}) { h ^= v; h *= 1099511628211ull; }
    return h;
}

class Placer {
public:
    static constexpr float kEnter = 4;      // px a new label must clear the others by
    static constexpr float kKeep = -2;      // px of overlap a label that already shows may take before it gives way
    static constexpr int kGrace = 3;        // calls a label may miss (an anchor off screen a moment) and still count as shown

    // the vertical shift each item got (0, up or down), or NaN: not shown
    std::vector<float> Place(const std::vector<Item>& items) {
        ++call_;
        struct Unit { std::vector<size_t> idx; Box box; int pri; uint64_t key; bool shown; int slot; size_t rank = 0; };
        std::vector<Unit> units;
        std::unordered_map<int, size_t> byGroup;
        for (size_t i = 0; i < items.size(); i++) {
            const Item& it = items[i];
            size_t u;
            if (it.group >= 0 && byGroup.count(it.group)) {
                u = byGroup[it.group];
                Unit& g = units[u];
                g.box = {std::min(g.box.x0, it.box.x0), std::min(g.box.y0, it.box.y0), std::max(g.box.x1, it.box.x1), std::max(g.box.y1, it.box.y1)};
                g.pri = std::min(g.pri, it.pri);
                g.idx.push_back(i);
                continue;
            }
            u = units.size();
            units.push_back({{i}, it.box, it.pri, it.key, false, 0});
            if (it.group >= 0) byGroup[it.group] = u;
        }
        for (auto& u : units) {
            const auto m = memo_.find(u.key);
            if (m != memo_.end() && call_ - m->second.call <= uint64_t(kGrace)) { u.shown = true; u.slot = m->second.slot; u.rank = m->second.rank; }
        }
        std::vector<size_t> order(units.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            const Unit& A = units[a]; const Unit& B = units[b];
            if (A.pri != B.pri) return A.pri < B.pri;
            if (A.shown != B.shown) return A.shown;
            // Keep last frame's winners in order even once a newcomer has a shifted slot.
            if (A.rank != B.rank) return A.rank < B.rank;
            return A.key < B.key;
        });
        std::vector<float> out(items.size(), kHidden);
        std::vector<Box> taken;
        taken.reserve(units.size());
        for (size_t o : order) {
            const Unit& u = units[o];
            const float step = (u.box.y1 - u.box.y0) + kEnter + 2;   // clear of the label it steps off, margin and all
            const float shift[3] = {0, -step, step};
            // home first; a label moved last frame goes back only once home is clear by the margin, else keeps its spot
            int tries[3] = {0, 1, 2};
            if (u.shown && u.slot == 2) std::swap(tries[1], tries[2]);
            for (int s : tries) {
                const float grow = u.shown && s == u.slot ? kKeep : kEnter;
                const Box b = u.box.Moved(shift[s]);
                bool clear = true;
                for (auto& t : taken) if (b.Hits(t, grow)) { clear = false; break; }
                if (!clear) continue;
                taken.push_back(b);
                for (size_t i : u.idx) out[i] = shift[s];
                memo_[u.key] = {call_, s, taken.size()};
                break;
            }
        }
        if (memo_.size() > 4096 || call_ % 256 == 0)              // forget labels long gone
            for (auto it = memo_.begin(); it != memo_.end();)
                it = call_ - it->second.call > 256 ? memo_.erase(it) : std::next(it);
        return out;
    }
    static bool Shown(float shift) { return shift == shift; }
    void Reset() { memo_.clear(); call_ = 0; }

private:
    static constexpr float kHidden = std::numeric_limits<float>::quiet_NaN();
    struct Memo { uint64_t call; int slot; size_t rank; };
    std::unordered_map<uint64_t, Memo> memo_;
    uint64_t call_ = 0;
};

}  // namespace lblplace
