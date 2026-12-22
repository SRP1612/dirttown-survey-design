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
#include "selection.h"
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace stake_convert {

constexpr size_t kColours = 8;      // the game's stake colours: one S&D element each
constexpr size_t kMaxSticks = dtools::kMaxSticks;
constexpr double kShared = 1e-3;    // a snapped or forked point shared by two elements: planted once

struct Pick { uint32_t element = 0; int colour = -1; };

inline bool HasNotch(const stake::Feature& f) {
    if (!f.drawnOutline || stake::Ring(f) < 3) return false;
    std::vector<double> X, Z;
    for (size_t j = 0; j < stake::Ring(f); ++j) { X.push_back(f.pts[j].x); Z.push_back(f.pts[j].z); }   // the outline, not inside points
    const double turn = outline::Area2(X, Z) > 0 ? 1 : -1;
    bool concave = false;
    for (size_t j = 0, n = X.size(); j < n && !concave; ++j) {
        const size_t a = (j + n - 1) % n, c = (j + 1) % n;
        concave = turn * outline::Cross(X[a], Z[a], X[j], Z[j], X[c], Z[c]) < -1e-9;
    }
    return concave;
}

inline std::string Spacing(const std::string& labels, double distance, double gap) {
    char message[160];
    snprintf(message,sizeof message," are %.3f %s apart. Game stakes need at least %.2f %s.",
        readout::Length(distance),readout::Unit(),readout::Length(gap),readout::Unit());
    return labels+message;
}

// The game triangulates its own pads. Check that the stakes form a single pad
// first, sampling a baked strip down to edge pairs the game can join.
inline bool NativePadPoints(const stake::Feature& pad, double minGap, std::vector<bake::Pt>& points, std::string& why, std::string* warning = nullptr,
                            std::vector<stake::P>* fault = nullptr, bool* bank = nullptr) {
    if (fault) fault->clear();
    if (bank) *bank = false;   // true: the road's bank blocked the fit, see BankLimit
    why.clear();
    points.clear();
    if (warning) warning->clear();
    const size_t count = pad.pts.size();
    if (count < 3 || (!pad.shapedPad && count > kMaxSticks)) {
        why = "Game pads need 3 to 256 points. This pad has " + std::to_string(count) + ".";
        return false;
    }
    if (pad.shapedPad) {
        road_strip::FitFailure fit;
        if (!road_strip::NativePairs(pad, minGap, points, &fit)) {
            if (fit.required) {
                why = "This fit needs " + std::to_string(fit.required) + " stakes. One colour holds 256.";
            } else if (!fit.close.empty()) {
                const auto &a=fit.close[0], &b=fit.close[1];
                why = Spacing(std::string(fit.left ? "Left" : "Right")+" edge samples #"+
                    std::to_string(fit.first+1)+" and #"+std::to_string(fit.first+2),
                    std::hypot(double(float(a.x))-float(b.x),double(float(a.z))-float(b.z)),minGap);
                if (fault) *fault=fit.close;
                if (bank) *bank=fit.bank;
            } else why="The strip needs two complete edge pairs.";
            return false;
        }
    } else {
        for (const auto& p : pad.pts) points.push_back({float(p.x), float(p.z), p.y});
    }
    // Opposite edges, returning legs and ordinary pad vertices can also
    // collide. Check the float coordinates the game will actually receive.
    for (size_t i=1; i<points.size(); ++i) for (size_t j=0; j<i; ++j) {
        const auto &a=points[j], &b=points[i];
        const double distance=std::hypot(b.x-a.x,b.z-a.z);
        if (distance>=minGap) continue;
        const std::string label=pad.shapedPad ? "Generated stakes #" : "Pad points #";
        why=Spacing(label+std::to_string(j+1)+" and #"+std::to_string(i+1),distance,minGap);
        if (fault) *fault={{a.x,a.z,a.y},{b.x,b.z,b.y}};
        return false;
    }
    const auto tin = bake::PadTin(points);
    if (!tin.oneLoop || tin.tri.empty()) { why = "Game stakes cannot form a single pad from these points."; return false; }
    bool extraCoverage = false;
    if (pad.shapedPad && !road_strip::NativeStripFits(pad, points, tin, &extraCoverage)) {
        why = "Game stakes would bridge or miss road sections. Bake shorter sections separately.";
        return false;
    }
    if (warning) {
        if (extraCoverage) *warning = "The game may grade across gaps inside road bends.";
        else if (HasNotch(pad)) *warning = "The game may grade across the notch in this pad.";
    }
    return true;
}

// The generated samples can sit near a level point while the next bend's bank
// causes the problem. Name the leg and the bend whose Bank control helps.
// `surface` is the whole road, before a section is clipped.
inline std::string BankLimit(const align::Alignment& alignment, const bank::Surface& surface,
                             const std::vector<stake::P>& fault, double gap) {
    if (fault.size()!=2) return {};
    bank::Where at;
    if (!bank::Locate(surface,(fault[0].x+fault[1].x)*.5,(fault[0].z+fault[1].z)*.5,&at)) return {};
    size_t leg=0;
    for (size_t i=1; i+1<alignment.pts.size(); ++i) {
        const double station=road_strip::ControlStation(alignment,surface,i);
        if (station>=0 && station<=at.s) leg=i;
    }
    const bank::Curve* bend=nullptr;
    double nearest=0;
    for (const auto& c : surface.cv) {
        if (!(c.e>0)) continue;
        const double away=std::max({0.,c.sPC-at.s,at.s-c.sPT});
        if (!bend || away<nearest) { bend=&c; nearest=away; }
    }
    if (!bend) return {};
    char message[192];
    snprintf(message,sizeof message,"The bank changes too fast between road points #%zu and #%zu for stakes %.2f %s apart. Lower Bank at point #%zu.",
        leg+1,leg+2,readout::Length(gap),readout::Unit(),size_t(bend->bend)+2);
    return message;
}

// Try a bounded number of shorter spans at either end, using the
// original alignment (including runoff) and the normal preview checks.
inline std::string SectionHint(const stake::Feature& road, const align::Alignment& alignment,
                               const bank::Surface& surface, double width, double gap,
                               size_t first, size_t last, const std::vector<gap::Pt>& existing) {
    if (last>=road.pts.size() || last<=first+1) return {};
    const size_t span=last-first;
    for (size_t length=span-1, tries=0; length && tries<6; ++tries) {
        for (size_t start : {first,last-length}) {
            const size_t end=start+length;
            auto part=surface;
            stake::Feature strip;
            std::vector<bake::Pt> points;
            std::string why;
            if (!road_strip::Section(alignment,part,road.pts[start].id,road.pts[end].id) ||
                !road_strip::Build(part,width,&strip,&why) ||
                !NativePadPoints(strip,gap,points,why)) continue;
            if (std::any_of(points.begin(),points.end(),[&](const auto& p){
                    return gap::TooClose(existing,gap,p.x,p.z)>=0;
                })) continue;
            return " Try Pads > Bake roadway section from #"+std::to_string(start+1)+
                " to #"+std::to_string(end+1)+" ("+std::to_string(points.size())+" stakes).";
        }
        length=length>6 ? length/2 : length-1;
    }
    return {};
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

inline bool SelectedPoints(const independent::Project& project, uint32_t element,
                           const std::vector<selection::StickRef>& refs, double minGap,
                           stake::Feature& selected, std::string& description,
                           std::vector<stake::P>* fault = nullptr) {
    if (fault) fault->clear();
    const auto it=std::find_if(project.features.begin(),project.features.end(),
        [&](const auto& f){ return f.elementId==element; });
    auto refuse=[&](const char* reason) { description=reason; return false; };
    if (it==project.features.end() || !element || refs.empty()) return refuse("Choose points from one S&D element.");
    if (project.locks.contains(element)) return refuse("Unlock the element before baking its points.");
    if (it->shapedPad) return refuse("Use Bake entire pad for a baked strip.");
    std::set<uint32_t> ids;
    for (const auto& ref : refs)
        if (ref.area!=it->area || !ids.insert(ref.id).second)
            return refuse("Bake needs points from one element.");
    selected={};
    selected.pad=it->pad;
    selected.drawnOutline=it->drawnOutline;
    size_t first=0, last=0;
    std::vector<size_t> numbers;
    for (size_t i=0; i<it->pts.size(); ++i) if (ids.contains(it->pts[i].id)) {
        auto q=it->pts[i];
        q.x=float(q.x); q.z=float(q.z);
        if (!dtools::NativePointInRange(q.x,q.z,q.y)) return refuse("A selected point is outside the native coordinate range.");
        q.y=dtools::NativeMark(q.y);
        for (size_t k=0; k<selected.pts.size(); ++k) {
            const auto& prior=selected.pts[k];
            const double distance=std::hypot(q.x-prior.x,q.z-prior.z);
            if (distance>=minGap) continue;
            if (fault) *fault={prior,q};
            description=Spacing("Selected points #"+std::to_string(numbers[k])+" and #"+
                std::to_string(i+1),distance,minGap);
            return false;
        }
        if (numbers.empty()) first=i;
        last=i;
        numbers.push_back(i+1);
        selected.pts.push_back(q);
    }
    if (numbers.size()!=ids.size()) return refuse("The selection changed. Choose the points again.");
    if (numbers.size()>kMaxSticks) return refuse("A game colour holds up to 256 stakes.");
    if (it->pad) {
        if (HasNotch(*it)) return refuse("Game stakes would fill this pad's notch. Use the whole-pad preview to review that change.");
        auto boundary=*it;
        stake::ShapePad(boundary);
        const size_t ring=stake::Ring(boundary);
        if (ring<3 || boundary.tri.empty() || boundary.outlineCrossed || boundary.strayInside ||
            std::any_of(boundary.pts.begin(),boundary.pts.begin()+ring,[&](const auto& q){ return !ids.contains(q.id); }))
            return refuse("Select every pad boundary point. Interior points are optional.");
        if (selected.drawnOutline) selected.ring=ring;
    } else {
        if (numbers.size()<2) return refuse("Select at least two consecutive road points.");
        if (last-first+1!=numbers.size()) return refuse("The selection has a gap. Bake one consecutive road span at a time.");
        if (it->closed && numbers.size()==it->pts.size()) return refuse("Game stakes would open this loop. Choose an open span.");
        if (!GameKeepsOrder(selected.pts)) return refuse("The game would reorder these road points. Choose a shorter span.");
    }
    description="Selected points";
    for (size_t n : numbers) description+=" "+std::to_string(n);
    description+=". The game uses 2 cm height steps.";
    if (!it->pad) description+=" Straight links in the shown order. Curves, banking and junction transitions stay in S&D.";
    else if (numbers.size()!=it->pts.size()) description+=" Unselected interior points are omitted. The game fits its own pad surface.";
    return true;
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
            std::string why, warning;
            if (!NativePadPoints(f, minGap, native, why, &warning)) { error = name + ": " + why; return false; }
            for (const auto& q : native) pts.push_back({double(q.x), double(q.z), q.y});
            if (f.shapedPad)
                out.notes.push_back(name + " is sampled to " + std::to_string(pts.size()) + " stakes.");
            if (!warning.empty()) out.notes.push_back(name + ": " + warning);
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
