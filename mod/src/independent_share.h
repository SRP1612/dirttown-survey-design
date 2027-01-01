#pragma once
#include "independent.h"
#include "selection.h"

namespace independent {

// Native shares use per-colour indices. Keep the game's road order and turn
// manual chains into separate elements. A native tie is a line to an anchor,
// not a fitted S&D fork, so copy its endpoint without inventing a transition.
inline bool FromStakeShare(const stake::Share& share, Project& result, std::string& error) {
    Project p;
    size_t used = 0;
    for (int a = 0; a < 8; ++a) {
        std::vector<stake::P> pts;
        bool pad = false;
        for (const auto& k : share.sticks) if (k.colour == a) {
            stake::P q{k.x,k.z,k.y};
            q.r=k.r; q.b=k.b; q.grade=k.grade; q.gradeRadius=k.gradeRadius;
            pts.push_back(q);
            pad = !k.road;
        }
        if (pts.empty()) continue;
        auto add = [&](std::vector<stake::P> points, bool closed) {
            auto& f = p.Create(int(p.features.size()),pad);
            f.name = stake::kStickCol[a];
            f.closed = closed;
            f.pts = std::move(points);
            for (auto& q : f.pts) q.id = p.nextId++;
        };
        if (!share.manualPath[a] || pad) {
            if (!pad && !share.loop[a] && pts.size() > 1) {
                stake::Feature f;
                f.pts = std::move(pts);
                stake::RoadOrder(f);
                pts = std::move(f.pts);
            }
            used += pts.size();
            add(std::move(pts),share.loop[a]);
            continue;
        }
        std::set<int> seen;
        auto valid = [&](int i) { return i >= 0 && size_t(i) < pts.size(); };
        for (const auto& chain : share.chains) if (chain.colour == a) {
            std::vector<stake::P> road;
            for (int i : chain.idx) {
                if (!valid(i) || !seen.insert(i).second) { error = "Invalid manual road index"; return false; }
                road.push_back(pts[i]);
            }
            if (road.empty() || (chain.tieStart != -1 && !valid(chain.tieStart)) ||
                (chain.tieEnd != -1 && !valid(chain.tieEnd))) { error = "Invalid manual road tie"; return false; }
            if (chain.tieStart >= 0) road.insert(road.begin(),pts[chain.tieStart]);
            if (chain.tieEnd >= 0) road.push_back(pts[chain.tieEnd]);
            add(std::move(road),chain.closed);
        }
        for (int i : share.unlinked[a]) {
            if (!valid(i) || !seen.insert(i).second) { error = "Invalid unlinked point"; return false; }
            add({pts[i]},false);
        }
        used += seen.size();
    }
    if (!used || used != share.sticks.size()) { error = "Missing points in shared design"; return false; }
    if (!Validate(p,&error)) return false;
    result = std::move(p);
    return true;
}

// Copy only the picked game stakes. live is LiveShare(0xff): the same points in
// the same order as design, with the resolved bend and grade settings. Each road
// chain or pad becomes one element. Ties stay behind, and result is only changed
// on success.
inline bool FromSelectedStakes(const stake::Design& design, const stake::Share& live,
                               const std::vector<selection::StickRef>& refs, Project& result, std::string& error) {
    auto fail = [&](const std::string& why) { error = why; return false; };
    if (refs.empty()) return fail("Select game stakes to copy");
    const auto picked = selection::Index(refs);
    for (const auto& r : picked) if (!r.Ok() || r.area > 7) return fail("Select only game stakes to copy");
    const std::string stale = "The game stakes changed. Select them again";
    Project p;
    selection::RefSet found;
    size_t at = 0;
    for (const auto& ft : design.f) {
        const int a = ft.area;
        if (a < 0 || a > 7) continue; // LiveShare leaves these out too.
        if (ft.elementId) return fail("Select only game stakes to copy");
        const bool closed = !ft.pad && ft.closed && ft.pts.size() >= 3;
        if (!ft.pad && !live.manualPath[a] && live.loop[a] != closed) return fail(stale);
        std::vector<stake::P> pts;
        size_t afterGap = 0; // Picks before the last point left out.
        for (const auto& q : ft.pts) {
            if (at >= live.sticks.size()) return fail(stale);
            const auto& k = live.sticks[at++];
            if (k.colour != a || k.road == ft.pad || k.x != q.x || k.z != q.z || k.y != q.y) return fail(stale);
            const selection::StickRef ref{a,q.id};
            if (!picked.count(ref)) { afterGap = pts.size(); continue; }
            if (!found.insert(ref).second) return fail(stale);
            stake::P copy{k.x,k.z,k.y};
            copy.r=k.r; copy.b=k.b; copy.grade=k.grade; copy.gradeRadius=k.gradeRadius;
            pts.push_back(copy);
        }
        if (pts.empty()) continue;
        const std::string colour = stake::kStickCol[a];
        if (ft.unlinked) return fail("Some selected stakes are not linked to a road");
        if (ft.pad) {
            stake::Feature surface;
            surface.pts = pts;
            stake::ShapePad(surface);
            if (surface.tri.empty()) return fail("Select at least 3 stakes that form a triangle in each pad");
        }
        if (!ft.pad && pts.size() < 2) return fail("Select at least 2 stakes in each road or manual path");
        const bool whole = pts.size() == ft.pts.size();
        // Part of a loop is an open road. Start it after a gap so the stretch
        // through the loop's first stake stays in one piece.
        if (closed && !whole) std::rotate(pts.begin(),pts.begin()+std::ptrdiff_t(afterGap),pts.end());
        auto& f = p.Create(int(p.features.size()),ft.pad);
        f.name = colour;
        f.closed = closed && whole;
        f.pts = std::move(pts);
        for (auto& q : f.pts) q.id = p.nextId++;
    }
    if (at != live.sticks.size() || found.size() != picked.size()) return fail(stale);
    std::string why;
    if (!Validate(p,&why)) return fail(why);
    error.clear();
    result = std::move(p);
    return true;
}

// The editor passes its working copy. A failed merge or save is discarded
// just like any other edit. No incoming ID can alias a local undo reference.
inline bool AppendProject(Project& dest, const Project& src, std::string& error) {
    if (src.features.empty()) { error = "No elements in this project"; return false; }
    if (!Validate(src,&error)) return false;
    std::map<int,int> slots;
    std::set<int> occupied;
    for (const auto& f : dest.features) occupied.insert(f.area);
    // Reserve all free source slots before relocating collisions.
    for (const auto& f : src.features) if (occupied.insert(f.area).second) slots.emplace(f.area,f.area);
    int next = 0;
    std::map<uint32_t,uint32_t> elements, ids{{0,0}};
    for (auto f : src.features) {
        if (!slots.count(f.area)) {
            while (occupied.count(next)) {
                if (next == (std::numeric_limits<int>::max)()) { error = "No free S&D slot"; return false; }
                ++next;
            }
            occupied.insert(next);
            slots.emplace(f.area,next);
        }
        f.area = slots.at(f.area);
        f.elementId = elements[f.elementId] = dest.nextElementId++;
        for (auto& q : f.pts) q.id = ids[q.id] = dest.nextId++;
        stake::LegFalls mapped;
        for (auto [ab,v]:f.falls) stake::SetFall(mapped,ids.at(ab.first),ids.at(ab.second),v);
        f.falls=std::move(mapped);
        stake::LegTapers tapers;
        for (auto [ab,m]:f.tapers) stake::SetTaper(tapers,ids.at(ab.first),ids.at(ab.second),m);
        f.tapers=std::move(tapers);
        dest.features.push_back(std::move(f));
    }
    for (auto link : src.forks) {
        link.main = ids.at(link.main); link.tip = ids.at(link.tip); link.approach = ids.at(link.approach);
        dest.forks.push_back(link);
    }
    for (auto link : src.pads) {
        link.tip = ids.at(link.tip); link.pad = elements.at(link.pad);
        dest.pads.push_back(link);
    }
    for (const auto& [key,width] : src.widths) {
        auto [area,a,b] = key;
        bank::SetLegWidth(dest.widths,slots.at(area),ids.at(a),ids.at(b),width);
    }
    for (auto id : src.locks) dest.locks.insert(elements.at(id));
    for (auto ramp : src.ramps) {
        ramp.area = slots.at(ramp.area);
        ramp.fromId = ids.at(ramp.fromId); ramp.toId = ids.at(ramp.toId);
        for (auto& q : ramp.points) q.id = ids.at(q.id);
        dest.ramps.push_back(std::move(ramp));
    }
    RefreshRamps(dest);
    return Validate(dest,&error);
}

} // namespace independent
