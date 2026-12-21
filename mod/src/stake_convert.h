// stake_convert.h - Issue #45: explicit copies between S&D points and the game's eight stake colours.
// Game stakes -> S&D goes through a stake::Share and independent::FromStakeShare (the same path as a .dtdesign
// import). S&D -> game stakes plans a stake::Share for the mod's native import planter: up to eight chosen
// elements, one per game colour. Every lossy step is refused or reported before anything is planted.
// Pure logic: no game, no settings, no files. Tested by mod/tests/stake_convert_test.cpp.
#pragma once
#include "independent.h"
#include "road_strip.h"
#include "bake.h"
#include "design_tools.h"
#include "gap.h"
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace stake_convert {

constexpr size_t kColours = 8;      // the game's stake colours: one S&D element each
constexpr size_t kMaxSticks = dtools::kMaxSticks;
constexpr double kShared = 1e-3;    // a snapped or forked point shared by two elements: planted once

struct Pick { uint32_t element = 0; int colour = -1; };

// The game triangulates its own pads. Check that the stakes form a single pad
// first, sampling a baked strip down to edge pairs the game can join.
inline bool NativePadPoints(const stake::Feature& pad, double minGap, std::vector<bake::Pt>& points, std::string& why) {
    points.clear();
    const size_t count = pad.pts.size();
    if (count < 3 || (!pad.shapedPad && count > kMaxSticks)) {
        why = "Game pads need 3 to 256 points. This pad has " + std::to_string(count) + ".";
        return false;
    }
    if (pad.shapedPad) {
        if (!road_strip::NativePairs(pad, minGap, points)) {
            why = "Road needs more room between stakes or more than 256 sticks. Bake shorter sections.";
            return false;
        }
    } else {
        for (const auto& p : pad.pts) points.push_back({float(p.x), float(p.z), p.y});
    }
    const auto tin = bake::PadTin(points);
    if (!tin.oneLoop || tin.tri.empty()) { why = "Game stakes cannot form a single pad from these points."; return false; }
    if (pad.shapedPad && !road_strip::NativeStripFits(pad, points, tin)) {
        why = "Game stakes would bridge or miss road sections. Bake shorter sections separately.";
        return false;
    }
    return true;
}

inline std::string Label(const stake::Feature& f) {
    return f.Code() + (f.name.empty() ? "" : " " + f.name);
}

// True when the game's own road links (farthest insertion) visit the points
// in the authored order, either way round.
inline bool GameKeepsOrder(const std::vector<stake::P>& pts) {
    if (pts.size() < 3) return true;
    const auto order = stake::GameRoadOrder(pts);
    if (order.size() != pts.size()) return false;
    bool forward = true, backward = true;
    for (size_t i = 0; i < order.size(); ++i) {
        forward = forward && order[i] == i;
        backward = backward && order[i] == order.size()-1-i;
    }
    return forward || backward;
}

struct Plan {
    stake::Share share;
    std::vector<std::string> notes;  // lossy but allowed: shown to the player before and after planting
    size_t points = 0;
};

// fixed: every live stick in a colour the copy leaves alone (the game's gap applies to all eight colours).
// lockedMask: bit = a locked game colour.
inline bool ToNative(const independent::Project& project, const std::vector<Pick>& picks, unsigned lockedMask,
                     const std::vector<gap::Pt>& fixed, double minGap, Plan& out, std::string& error) {
    out = {};
    error.clear();
    if (picks.empty()) { error = "Choose at least one S&D element."; return false; }
    if (picks.size() > kColours) { error = "The game has eight stake colours. Choose up to eight elements."; return false; }
    std::set<int> colours;
    std::set<uint32_t> elements;
    struct Item { const stake::Feature* f; int colour; std::vector<stake::ShareStick> sticks; };
    std::vector<Item> items;
    for (const auto& pick : picks) {
        if (pick.colour < 0 || pick.colour >= int(kColours) || !colours.insert(pick.colour).second) {
            error = "Each element needs its own game colour."; return false;
        }
        if ((lockedMask >> pick.colour) & 1) {
            error = std::string(stake::kStickCol[pick.colour]) + " is locked. Unlock it or choose another colour."; return false;
        }
        if (!elements.insert(pick.element).second) { error = "An element was chosen twice."; return false; }
        const stake::Feature* f = nullptr;
        for (const auto& g : project.features) if (g.elementId == pick.element) f = &g;
        if (!f || f->pts.empty()) { error = "The S&D selection changed. Choose the elements again."; return false; }
        items.push_back({f, pick.colour, {}});
    }
    // Pads keep every vertex. A road point shared with an element already
    // placed (a snap or fork) is planted once, so do roads after pads.
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.f->pad && !b.f->pad; });
    struct Placed { double x, z, y; size_t item; };
    std::vector<Placed> placed;
    char b[256];
    for (size_t i = 0; i < items.size(); ++i) {
        auto& it = items[i];
        const auto& f = *it.f;
        const std::string name = Label(f);
        std::vector<stake::P> pts;
        if (f.pad) {
            std::vector<bake::Pt> native;
            std::string why;
            if (!NativePadPoints(f, minGap, native, why)) { error = name + ": " + why; return false; }
            for (const auto& q : native) pts.push_back({double(q.x), double(q.z), q.y});
            if (f.shapedPad) out.notes.push_back(name + " is sampled to " + std::to_string(pts.size()) + " stakes. Check inside bends.");
            if (f.drawnOutline && f.pts.size() >= 3) {      // #57: the game wraps a pad round its convex hull
                std::vector<double> X, Z;
                for (size_t j = 0; j < stake::Ring(f); ++j) { X.push_back(f.pts[j].x); Z.push_back(f.pts[j].z); }   // the outline, not inside points
                const double turn = outline::Area2(X, Z) > 0 ? 1 : -1;
                bool concave = false;
                for (size_t j = 0, n = X.size(); j < n && !concave; ++j) {
                    const size_t a = (j + n - 1) % n, c = (j + 1) % n;
                    concave = turn * outline::Cross(X[a], Z[a], X[j], Z[j], X[c], Z[c]) < -1e-9;
                }
                if (concave) out.notes.push_back(name + " follows a drawn outline with a notch. Game stakes wrap the convex hull, so the notch fills in.");
            }
        } else {
            if (f.pts.size() > kMaxSticks) {
                snprintf(b, sizeof b, "%s has %zu points. A game colour holds 256.", name.c_str(), f.pts.size());
                error = b; return false;
            }
            pts = f.pts;
        }
        std::vector<bool> keep(pts.size(), true);
        for (size_t j = 0; j < pts.size(); ++j) {
            auto& q = pts[j];
            // PlantStick sends horizontal coordinates as floats. Check the
            // same positions before replacing any of the destination stakes.
            q.x = float(q.x);
            q.z = float(q.z);
            if (!dtools::NativePointInRange(q.x, q.z, q.y)) {
                error = name + " point " + std::to_string(j + 1) + " is outside the game stake coordinate range.";
                return false;
            }
            double d = 0;
            if (gap::TooClose(fixed, minGap, q.x, q.z, &d) >= 0) {
                snprintf(b, sizeof b, "%s point %zu is %.2f m from a game stake that stays. The game needs %.2f m. Replace that colour too or move the point.",
                         name.c_str(), j+1, d, minGap);
                error = b; return false;
            }
            for (const auto& o : placed) {
                const double dd = std::hypot(q.x-o.x, q.z-o.z);
                if (dd >= minGap) continue;
                if (o.item != i && dd <= kShared && !f.pad) {
                    if (std::fabs(q.y - o.y) > kShared) {
                        snprintf(b, sizeof b, "%s point %zu and %s have different heights at the same position (%.3f m apart). Move one or match their heights.",
                                 name.c_str(), j+1, Label(*items[o.item].f).c_str(), std::fabs(q.y - o.y));
                        error = b; return false;
                    }
                    keep[j] = false;
                    out.notes.push_back(name + " point " + std::to_string(j+1) + " is shared with " + Label(*items[o.item].f) + " and is planted once.");
                    break;
                }
                snprintf(b, sizeof b, "%s point %zu is %.2f m from %s. The game needs %.2f m between stakes.",
                         name.c_str(), j+1, dd, o.item == i ? "another of its points" : Label(*items[o.item].f).c_str(), minGap);
                error = b; return false;
            }
            if (keep[j]) placed.push_back({q.x, q.z, q.y, i});
        }
        std::vector<stake::P> kept;
        for (size_t j = 0; j < pts.size(); ++j) if (keep[j]) kept.push_back(pts[j]);
        if (kept.empty()) { error = name + " has no points of its own to plant."; return false; }
        const int c = it.colour;
        if (!f.pad) {
            if (f.closed && kept.size() >= 3) out.share.loop[c] = true;
            else if (!GameKeepsOrder(kept)) {
                // Keep the S&D order in the mod's road path for this colour.
                out.share.manualPath[c] = true;
                stake::ShareChain chain;
                chain.colour = c;
                for (size_t j = 0; j < kept.size(); ++j) chain.idx.push_back(int(j));
                out.share.chains.push_back(std::move(chain));
                out.notes.push_back(name + " keeps its S&D point order as a manual road path. The game's own Hold Grade may link the stakes differently.");
            }
            bool joined = false;
            for (const auto& l : project.forks)
                for (const auto& q : f.pts) joined = joined || q.id == l.main || q.id == l.tip;
            for (const auto& l : project.pads)
                joined = joined || l.pad == f.elementId || f.pts.front().id == l.tip || f.pts.back().id == l.tip;
            if (joined) out.notes.push_back(name + ": fitted junctions and pad transitions stay in S&D. Game stakes copy the points only.");
        } else {
            for (const auto& l : project.pads)
                if (l.pad == f.elementId) { out.notes.push_back(name + ": road transitions stay in S&D."); break; }
        }
        for (const auto& q : kept) {
            stake::ShareStick k;
            k.colour = c; k.road = !f.pad; k.x = q.x; k.z = q.z; k.y = q.y;
            if (!f.pad) { k.r = q.r; k.b = q.b; k.grade = q.grade; k.gradeRadius = q.gradeRadius; }
            it.sticks.push_back(k);
        }
        out.points += it.sticks.size();
    }
    // Native shares list sticks by colour. Chain indices count within a colour.
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.colour < b.colour; });
    for (const auto& it : items) out.share.sticks.insert(out.share.sticks.end(), it.sticks.begin(), it.sticks.end());
    return true;
}

} // namespace stake_convert
