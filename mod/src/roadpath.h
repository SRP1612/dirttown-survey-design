// roadpath.h - per-save road pathing topology (Issue #30): multiple chains per colour, per-stick auto-snap off
// (unlinked), capped endpoints, manual stick-to-stick linking, and stick-anchored T-junctions.
//
// Subsumes loop.h: a single-chain closed ColourPath behaves identically to a loop road, and <save>_loops.txt is
// imported seamlessly when <save>_road_paths.txt is absent.
//
// Invariant: every live stick id in a colour belongs to at most ONE Chain (or `unlinked`), never duplicated across
// chains. A T-junction branch anchored directly to a trunk stick stores that trunk stick's id in `tieStartId` /
// `tieEndId`, which align::Build resolves as a virtual tie vertex without duplicating the physical stick.
// Pure logic: no game, no settings, no files. Tested by mod/tests/roadpath_test.cpp.
#pragma once
#include "loop.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace roadpath {

struct Pt { double x = 0, z = 0; uint32_t id = 0; };
constexpr double kAutoAppendMaxM = 50.0;   // max distance for on-foot auto-append to an open chain endpoint

inline double Dist(const Pt& a, const Pt& b) { return std::hypot(a.x - b.x, a.z - b.z); }

struct Chain {
    std::vector<uint32_t> ids;
    bool closed = false;
    uint32_t tieStartId = 0;               // optional anchor stick id on another chain in the same colour
    uint32_t tieEndId = 0;
    bool capStart = false;                 // capped endpoint: auto-append will not attach new sticks here
    bool capEnd = false;
    bool operator==(const Chain& o) const {
        return ids == o.ids && closed == o.closed && tieStartId == o.tieStartId && tieEndId == o.tieEndId &&
               capStart == o.capStart && capEnd == o.capEnd;
    }
};

struct ColourPath {
    bool manual = false;
    std::vector<Chain> chains;
    std::vector<uint32_t> unlinked;        // stick ids with auto-snap disabled
    bool Active() const { return manual || !chains.empty() || !unlinked.empty(); }
    bool IsLegacyLoop() const {
        return manual && unlinked.empty() && chains.size() == 1 && chains[0].closed &&
               !chains[0].tieStartId && !chains[0].tieEndId && !chains[0].capStart && !chains[0].capEnd;
    }
    bool operator==(const ColourPath& o) const {
        return manual == o.manual && chains == o.chains && unlinked == o.unlinked;
    }
};

struct Set {
    ColourPath col[8];
    bool Any() const { for (const auto& c : col) if (c.Active()) return true; return false; }
    bool operator==(const Set& o) const {
        for (int i = 0; i < 8; i++) if (!(col[i] == o.col[i])) return false;
        return true;
    }
};

struct ResolvedChain {
    std::vector<size_t> indices;           // indices into pts
    bool closed = false;
    uint32_t tieStartId = 0;
    uint32_t tieEndId = 0;
    bool capStart = false;
    bool capEnd = false;
};

struct Resolved {
    std::vector<ResolvedChain> chains;
    std::vector<size_t> unlinked;
};

inline bool HasId(const std::vector<uint32_t>& v, uint32_t id) {
    return id != 0 && std::find(v.begin(), v.end(), id) != v.end();
}

inline void EraseId(std::vector<uint32_t>& v, uint32_t id) {
    v.erase(std::remove(v.begin(), v.end(), id), v.end());
}

inline void ReverseChain(Chain& c) {
    std::reverse(c.ids.begin(), c.ids.end());
    std::swap(c.tieStartId, c.tieEndId);
    std::swap(c.capStart, c.capEnd);
}

// Convert an ordinary road (e.g. from GameRoadOrder) into a single manual chain in its current order.
inline void SeedFromOrder(ColourPath& cp, const std::vector<uint32_t>& orderedIds, bool closed = false) {
    cp.manual = true;
    cp.chains.clear();
    cp.unlinked.clear();
    if (!orderedIds.empty()) {
        Chain c;
        c.ids = orderedIds;
        c.closed = closed && orderedIds.size() >= 3;
        cp.chains.push_back(std::move(c));
    }
}

// Resolve live sticks `pts` (in game list / placing order) against stored ColourPath `cp`.
// Newly planted sticks:
//  - If cp is a single-chain closed loop with no unlinked sticks: insert where it adds least length (loop::Insert).
//  - Otherwise: smart auto-append to the nearest eligible open endpoint within kAutoAppendMaxM; if none is within
//    reach, start a new 1-stick open chain so subsequent nearby sticks chain onto it naturally.
inline Resolved Resolve(const std::vector<Pt>& pts, const ColourPath& cp) {
    Resolved out;
    const size_t n = pts.size();
    if (!n) return out;
    std::vector<bool> used(n, false);
    auto findLive = [&](uint32_t id) -> size_t {
        if (!id) return n;
        for (size_t k = 0; k < n; k++) if (!used[k] && pts[k].id == id) return k;
        return n;
    };
    auto existsLive = [&](uint32_t id) -> bool {
        if (!id) return false;
        for (size_t k = 0; k < n; k++) if (pts[k].id == id) return true;
        return false;
    };

    // 1. Explicitly unlinked (auto-snap off) sticks first.
    for (uint32_t id : cp.unlinked) {
        const size_t k = findLive(id);
        if (k < n) { used[k] = true; out.unlinked.push_back(k); }
    }

    // 2. Stored chains in their stored order.
    for (const Chain& sc : cp.chains) {
        ResolvedChain rc;
        rc.closed = sc.closed;
        rc.tieStartId = sc.tieStartId;
        rc.tieEndId = sc.tieEndId;
        rc.capStart = sc.capStart;
        rc.capEnd = sc.capEnd;
        for (uint32_t id : sc.ids) {
            const size_t k = findLive(id);
            if (k < n) { used[k] = true; rc.indices.push_back(k); }
        }
        if (rc.indices.empty()) continue;
        if (rc.indices.size() < 3) rc.closed = false;
        if (rc.closed) { rc.tieStartId = 0; rc.tieEndId = 0; rc.capStart = false; rc.capEnd = false; }
        // Validate tie anchors: must exist live and not be in this chain or unlinked.
        auto inThis = [&](uint32_t id) {
            for (size_t idx : rc.indices) if (pts[idx].id == id) return true;
            return false;
        };
        auto isUnlinked = [&](uint32_t id) {
            for (size_t idx : out.unlinked) if (pts[idx].id == id) return true;
            return false;
        };
        if (rc.tieStartId && (!existsLive(rc.tieStartId) || inThis(rc.tieStartId) || isUnlinked(rc.tieStartId))) rc.tieStartId = 0;
        if (rc.tieEndId && (!existsLive(rc.tieEndId) || inThis(rc.tieEndId) || isUnlinked(rc.tieEndId))) rc.tieEndId = 0;
        out.chains.push_back(std::move(rc));
    }

    // 3. Place newly planted sticks (not yet in any chain or unlinked).
    const bool singleLoop = out.chains.size() == 1 && out.chains[0].closed && out.unlinked.empty();
    if (singleLoop) {
        std::vector<loop::Pt> lp; lp.reserve(n);
        for (const auto& q : pts) lp.push_back({q.x, q.z, q.id});
        for (size_t k = 0; k < n; k++) {
            if (used[k]) continue;
            loop::Insert(lp, out.chains[0].indices, k);
            used[k] = true;
        }
        return out;
    }

    // Fresh empty ColourPath with manual=true: placing order as one open chain.
    if (out.chains.empty() && out.unlinked.empty()) {
        ResolvedChain rc;
        for (size_t k = 0; k < n; k++) { rc.indices.push_back(k); used[k] = true; }
        if (!rc.indices.empty()) out.chains.push_back(std::move(rc));
        return out;
    }

    for (size_t k = 0; k < n; k++) {
        if (used[k]) continue;
        size_t bestCi = out.chains.size();
        bool bestFront = false;
        double bestD = kAutoAppendMaxM;
        for (size_t ci = 0; ci < out.chains.size(); ci++) {
            const auto& c = out.chains[ci];
            if (c.closed || c.indices.empty()) continue;
            if (!c.capEnd && !c.tieEndId) {
                const double d = Dist(pts[k], pts[c.indices.back()]);
                if (d < bestD) { bestD = d; bestCi = ci; bestFront = false; }
            }
            if (c.indices.size() > 1 && !c.capStart && !c.tieStartId) {
                const double d = Dist(pts[k], pts[c.indices.front()]);
                if (d < bestD) { bestD = d; bestCi = ci; bestFront = true; }
            }
        }
        if (bestCi < out.chains.size()) {
            auto& idx = out.chains[bestCi].indices;
            if (bestFront) idx.insert(idx.begin(), k);
            else idx.push_back(k);
        } else {
            ResolvedChain rc;
            rc.indices.push_back(k);
            out.chains.push_back(std::move(rc));
        }
        used[k] = true;
    }
    return out;
}

// Sync resolved live chains back into stored ColourPath (preserving deleted ids in their slots for undo Remap).
inline bool Sync(Set& s, int area, const std::vector<Pt>& pts, const Resolved& res, bool settling) {
    if (settling || area < 0 || area > 7 || !s.col[area].manual) return false;
    ColourPath& cp = s.col[area];
    ColourPath next;
    next.manual = true;

    // Collect every id currently live in res.
    std::vector<uint32_t> liveIds;
    liveIds.reserve(pts.size());
    for (const auto& q : pts) if (q.id) liveIds.push_back(q.id);

    // Keep live unlinked + any previously unlinked deleted ids (for undo Remap).
    for (size_t idx : res.unlinked) next.unlinked.push_back(pts[idx].id);
    for (uint32_t id : cp.unlinked)
        if (!HasId(liveIds, id) && !HasId(next.unlinked, id)) next.unlinked.push_back(id);

    // Map each resolved chain back to its matching stored chain (by first shared live id) to preserve deleted ids.
    std::vector<bool> oldUsed(cp.chains.size(), false);
    for (const auto& rc : res.chains) {
        std::vector<uint32_t> built;
        built.reserve(rc.indices.size());
        for (size_t idx : rc.indices) built.push_back(pts[idx].id);

        size_t match = cp.chains.size();
        for (size_t oi = 0; oi < cp.chains.size() && match == cp.chains.size(); oi++) {
            if (oldUsed[oi]) continue;
            for (uint32_t id : built) if (HasId(cp.chains[oi].ids, id)) { match = oi; break; }
        }
        Chain c;
        c.closed = rc.closed;
        c.tieStartId = rc.tieStartId;
        c.tieEndId = rc.tieEndId;
        c.capStart = rc.capStart;
        c.capEnd = rc.capEnd;
        if (match < cp.chains.size()) {
            oldUsed[match] = true;
            // Preserve only ids that are no longer live anywhere (deleted, kept for undo Remap).
            std::vector<uint32_t> storedFiltered;
            for (uint32_t id : cp.chains[match].ids)
                if (HasId(built, id) || !HasId(liveIds, id)) storedFiltered.push_back(id);
            c.ids = loop::Merge(storedFiltered, built);
            // Also preserve tie anchors if they were deleted (so undo restores them).
            if (!c.tieStartId && cp.chains[match].tieStartId && !HasId(liveIds, cp.chains[match].tieStartId))
                c.tieStartId = cp.chains[match].tieStartId;
            if (!c.tieEndId && cp.chains[match].tieEndId && !HasId(liveIds, cp.chains[match].tieEndId))
                c.tieEndId = cp.chains[match].tieEndId;
        } else {
            c.ids = std::move(built);
        }
        next.chains.push_back(std::move(c));
    }
    if (next == cp) return false;
    cp = std::move(next);
    return true;
}

// Find (chainIndex, posInChain) for stick id; returns false if not in any chain.
inline bool FindInChains(const ColourPath& cp, uint32_t id, size_t* ciOut, size_t* posOut) {
    if (!id) return false;
    for (size_t ci = 0; ci < cp.chains.size(); ci++) {
        const auto& ids = cp.chains[ci].ids;
        for (size_t pi = 0; pi < ids.size(); pi++) {
            if (ids[pi] == id) {
                if (ciOut) *ciOut = ci;
                if (posOut) *posOut = pi;
                return true;
            }
        }
    }
    return false;
}

// Break the leg between adjacent sticks idA and idB on the same chain.
inline bool BreakLeg(ColourPath& cp, uint32_t idA, uint32_t idB, std::string* msg = nullptr) {
    size_t ciA = 0, pA = 0, ciB = 0, pB = 0;
    if (!FindInChains(cp, idA, &ciA, &pA) || !FindInChains(cp, idB, &ciB, &pB) || ciA != ciB) {
        if (msg) *msg = "Sticks are not on the same chain.";
        return false;
    }
    Chain& c = cp.chains[ciA];
    const size_t m = c.ids.size();
    if (m < 2) { if (msg) *msg = "Chain has no legs to break."; return false; }

    // Check wrap-around closing leg on a loop.
    if (c.closed && ((pA == m - 1 && pB == 0) || (pB == m - 1 && pA == 0))) {
        c.closed = false;
        if (msg) *msg = "Opened loop at closing leg.";
        return true;
    }
    if (pA > pB) std::swap(pA, pB);
    if (pB != pA + 1) {
        if (msg) *msg = "Sticks are not adjacent on this chain.";
        return false;
    }
    if (c.closed) {
        // Open loop at leg (pA -> pB): rotate so pB is front and pA is back.
        std::rotate(c.ids.begin(), c.ids.begin() + std::ptrdiff_t(pB), c.ids.end());
        c.closed = false;
        if (msg) *msg = "Opened loop into an open chain.";
        return true;
    }
    // Split open chain into [0..pA] and [pB..m-1].
    Chain right;
    right.ids.assign(c.ids.begin() + std::ptrdiff_t(pB), c.ids.end());
    right.tieEndId = c.tieEndId;
    right.capEnd = c.capEnd;
    c.ids.resize(pA + 1);
    c.tieEndId = 0;
    c.capEnd = false;
    cp.chains.insert(cp.chains.begin() + std::ptrdiff_t(ciA + 1), std::move(right));
    if (msg) *msg = "Split into two chains in the same colour.";
    return true;
}

// Manually connect stick idA to stick idB within the same colour:
//  - Promotes unlinked sticks to 1-stick chains first.
//  - Two endpoints of the same chain (>=3 sticks) -> closes into a loop.
//  - Two endpoints of different open chains -> merges into one chain.
//  - One open endpoint + one interior/loop stick on another chain -> stick-anchored T-junction.
inline bool Connect(ColourPath& cp, uint32_t idA, uint32_t idB, std::string* msg = nullptr) {
    if (!idA || !idB || idA == idB) {
        if (msg) *msg = "Pick two different sticks in the same colour.";
        return false;
    }
    cp.manual = true;
    auto promote = [&](uint32_t id) {
        if (HasId(cp.unlinked, id)) {
            EraseId(cp.unlinked, id);
            Chain c; c.ids.push_back(id);
            cp.chains.push_back(std::move(c));
        }
    };
    promote(idA);
    promote(idB);

    size_t ciA = 0, pA = 0, ciB = 0, pB = 0;
    if (!FindInChains(cp, idA, &ciA, &pA) || !FindInChains(cp, idB, &ciB, &pB)) {
        if (msg) *msg = "Both sticks must belong to this colour.";
        return false;
    }

    if (ciA == ciB) {
        Chain& c = cp.chains[ciA];
        if (c.closed) { if (msg) *msg = "Chain is already a closed loop."; return false; }
        const size_t last = c.ids.size() - 1;
        if (c.ids.size() >= 3 && ((pA == 0 && pB == last) || (pB == 0 && pA == last))) {
            c.closed = true;
            c.tieStartId = 0; c.tieEndId = 0; c.capStart = false; c.capEnd = false;
            if (msg) *msg = "Closed chain into a loop.";
            return true;
        }
        if (msg) *msg = "Sticks are already on the same chain.";
        return false;
    }

    const bool aEnd = !cp.chains[ciA].closed && (pA == 0 || pA + 1 == cp.chains[ciA].ids.size());
    const bool bEnd = !cp.chains[ciB].closed && (pB == 0 || pB + 1 == cp.chains[ciB].ids.size());

    if (aEnd && bEnd) {
        // Merge chain ciB into chain ciA so idA meets idB.
        Chain cA = cp.chains[ciA];
        Chain cB = cp.chains[ciB];
        if (cA.ids.size() > 1 && pA == 0) ReverseChain(cA);          // idA is now at cA.ids.back()
        if (cB.ids.size() > 1 && pB != 0) ReverseChain(cB);          // idB is now at cB.ids.front()
        cA.ids.insert(cA.ids.end(), cB.ids.begin(), cB.ids.end());
        cA.tieEndId = cB.tieEndId;
        cA.capEnd = cB.capEnd;
        const size_t lo = std::min(ciA, ciB), hi = std::max(ciA, ciB);
        cp.chains[lo] = std::move(cA);
        cp.chains.erase(cp.chains.begin() + std::ptrdiff_t(hi));
        if (msg) *msg = "Connected chains.";
        return true;
    }

    if (aEnd) {
        Chain& cA = cp.chains[ciA];
        if (pA == 0) { cA.tieStartId = idB; cA.capStart = false; }
        else { cA.tieEndId = idB; cA.capEnd = false; }
        if (msg) *msg = "Attached T-junction to trunk stick.";
        return true;
    }
    if (bEnd) {
        Chain& cB = cp.chains[ciB];
        if (pB == 0) { cB.tieStartId = idA; cB.capStart = false; }
        else { cB.tieEndId = idA; cB.capEnd = false; }
        if (msg) *msg = "Attached T-junction to trunk stick.";
        return true;
    }

    if (msg) *msg = "Pick an endpoint stick (or break a leg first) to connect.";
    return false;
}

// Disable or re-enable auto-snap for a specific stick.
inline bool SetAutoSnap(ColourPath& cp, uint32_t id, bool enable) {
    if (!id) return false;
    cp.manual = true;
    if (!enable) {
        if (HasId(cp.unlinked, id)) return false;
        // Clear any T-junction ties pointing to this stick.
        for (auto& c : cp.chains) {
            if (c.tieStartId == id) c.tieStartId = 0;
            if (c.tieEndId == id) c.tieEndId = 0;
        }
        size_t ci = 0, pos = 0;
        if (FindInChains(cp, id, &ci, &pos)) {
            Chain& c = cp.chains[ci];
            if (c.ids.size() == 1) {
                cp.chains.erase(cp.chains.begin() + std::ptrdiff_t(ci));
            } else if (c.closed) {
                // Remove from loop -> becomes open chain starting after pos.
                std::rotate(c.ids.begin(), c.ids.begin() + std::ptrdiff_t((pos + 1) % c.ids.size()), c.ids.end());
                c.ids.pop_back();
                c.closed = false;
            } else if (pos == 0) {
                c.ids.erase(c.ids.begin());
                c.tieStartId = 0; c.capStart = false;
            } else if (pos + 1 == c.ids.size()) {
                c.ids.pop_back();
                c.tieEndId = 0; c.capEnd = false;
            } else {
                // Interior stick: split into left [0..pos-1] and right [pos+1..end].
                Chain right;
                right.ids.assign(c.ids.begin() + std::ptrdiff_t(pos + 1), c.ids.end());
                right.tieEndId = c.tieEndId; right.capEnd = c.capEnd;
                c.ids.resize(pos);
                c.tieEndId = 0; c.capEnd = false;
                cp.chains.insert(cp.chains.begin() + std::ptrdiff_t(ci + 1), std::move(right));
            }
        }
        cp.unlinked.push_back(id);
        return true;
    } else {
        if (!HasId(cp.unlinked, id)) return false;
        EraseId(cp.unlinked, id);
        return true;
    }
}

// Toggle cap on an open chain endpoint stick.
inline bool ToggleCap(ColourPath& cp, uint32_t id, bool* nowCapped = nullptr) {
    size_t ci = 0, pos = 0;
    if (!FindInChains(cp, id, &ci, &pos)) return false;
    Chain& c = cp.chains[ci];
    if (c.closed) return false;
    if (pos == 0) { c.capStart = !c.capStart; if (nowCapped) *nowCapped = c.capStart; return true; }
    if (pos + 1 == c.ids.size()) { c.capEnd = !c.capEnd; if (nowCapped) *nowCapped = c.capEnd; return true; }
    return false;
}

inline bool DetachTie(ColourPath& cp, uint32_t id) {
    size_t ci = 0, pos = 0;
    if (!FindInChains(cp, id, &ci, &pos)) return false;
    Chain& c = cp.chains[ci];
    if (pos == 0 && c.tieStartId) { c.tieStartId = 0; return true; }
    if (pos + 1 == c.ids.size() && c.tieEndId) { c.tieEndId = 0; return true; }
    return false;
}

inline void StartBranchChain(ColourPath& cp, uint32_t newId, uint32_t anchorId = 0) {
    if (!newId) return;
    cp.manual = true;
    EraseId(cp.unlinked, newId);
    Chain c;
    c.ids.push_back(newId);
    c.tieStartId = anchorId;
    cp.chains.push_back(std::move(c));
}

// Swap stick id with the next one along its chain (for Ctrl+Num1).
inline bool Later(ColourPath& cp, uint32_t id) {
    size_t ci = 0, pos = 0;
    if (!FindInChains(cp, id, &ci, &pos)) return false;
    Chain& c = cp.chains[ci];
    if (c.ids.size() < 2) return false;
    if (c.closed) {
        std::swap(c.ids[pos], c.ids[(pos + 1) % c.ids.size()]);
        return true;
    }
    if (pos + 1 < c.ids.size()) {
        std::swap(c.ids[pos], c.ids[pos + 1]);
        return true;
    }
    return false;
}

// True when stored path names none of the colour's live sticks (all deleted and a new road planted).
template <class T> bool StaleIds(const ColourPath& cp, const T* p, size_t n) {
    if (!cp.manual || !n) return false;
    bool anyStored = !cp.unlinked.empty();
    for (const auto& c : cp.chains) if (!c.ids.empty()) anyStored = true;
    if (!anyStored) return false;
    for (size_t i = 0; i < n; i++) {
        const uint32_t id = uint32_t(p[i].id);
        if (HasId(cp.unlinked, id)) return false;
        for (const auto& c : cp.chains) if (HasId(c.ids, id)) return false;
    }
    return true;
}

inline bool Remap(ColourPath& cp, uint32_t oldId, uint32_t newId) {
    if (!cp.manual || !newId || oldId == newId) return false;
    bool got = false;
    for (auto& id : cp.unlinked) if (id == oldId) { id = newId; got = true; }
    for (auto& c : cp.chains) {
        for (auto& id : c.ids) if (id == oldId) { id = newId; got = true; }
        if (c.tieStartId == oldId) { c.tieStartId = newId; got = true; }
        if (c.tieEndId == oldId) { c.tieEndId = newId; got = true; }
    }
    return got;
}
inline bool Remap(Set& s, int area, uint32_t oldId, uint32_t newId) {
    return area >= 0 && area <= 7 && Remap(s.col[area], oldId, newId);
}

inline bool Prune(Set& s, int area, const std::vector<uint32_t>& now) {
    if (area < 0 || area > 7 || !s.col[area].manual || now.empty()) return false;
    ColourPath& cp = s.col[area];
    bool changed = false;
    auto drop = [&](std::vector<uint32_t>& v) {
        const size_t was = v.size();
        v.erase(std::remove_if(v.begin(), v.end(), [&](uint32_t id) { return !HasId(now, id); }), v.end());
        if (v.size() != was) changed = true;
    };
    drop(cp.unlinked);
    for (auto& c : cp.chains) {
        drop(c.ids);
        if (c.tieStartId && !HasId(now, c.tieStartId)) { c.tieStartId = 0; changed = true; }
        if (c.tieEndId && !HasId(now, c.tieEndId)) { c.tieEndId = 0; changed = true; }
        if (c.ids.size() < 3 && c.closed) { c.closed = false; changed = true; }
    }
    const size_t wasC = cp.chains.size();
    cp.chains.erase(std::remove_if(cp.chains.begin(), cp.chains.end(), [](const Chain& c) { return c.ids.empty(); }), cp.chains.end());
    if (cp.chains.size() != wasC) changed = true;
    return changed;
}

// Migration from legacy loop::Set
inline Set FromLoops(const loop::Set& ls) {
    Set s;
    for (int a = 0; a < 8; a++) {
        if (!ls.on[a]) continue;
        s.col[a].manual = true;
        Chain c; c.ids = ls.ids[a]; c.closed = true;
        s.col[a].chains.push_back(std::move(c));
    }
    return s;
}

// Export legacy loop::Set for single-chain closed colours (backward compatibility with <save>_loops.txt)
inline loop::Set ToLoops(const Set& s) {
    loop::Set ls;
    for (int a = 0; a < 8; a++) {
        if (s.col[a].IsLegacyLoop()) {
            ls.on[a] = true;
            ls.ids[a] = s.col[a].chains[0].ids;
        }
    }
    return ls;
}

// ---------------------------------------------------------------- per-save file (<save>_road_paths.txt)
// Format:
//   roadpaths-v1
//   area <0..7> manual
//   chain <area> <closed:0|1> <tieStartId> <tieEndId> <capStart:0|1> <capEnd:0|1> <id1> <id2> ...
//   unlinked <area> <id1> <id2> ...
inline std::string FileBeside(const std::string& radiiFile) {
    const std::string r = "_curve_radii.txt";
    if (radiiFile.size() < r.size() || radiiFile.compare(radiiFile.size() - r.size(), r.size(), r) != 0) return std::string();
    return radiiFile.substr(0, radiiFile.size() - r.size()) + "_road_paths.txt";
}

inline std::string Write(const Set& s) {
    if (!s.Any()) return std::string();
    std::ostringstream o;
    o << "roadpaths-v1\n";
    for (int a = 0; a < 8; a++) {
        const auto& cp = s.col[a];
        if (!cp.Active()) continue;
        if (cp.manual) o << "area " << a << " manual\n";
        for (const auto& c : cp.chains) {
            o << "chain " << a << ' ' << (c.closed ? 1 : 0) << ' ' << c.tieStartId << ' ' << c.tieEndId << ' '
              << (c.capStart ? 1 : 0) << ' ' << (c.capEnd ? 1 : 0);
            for (uint32_t id : c.ids) o << ' ' << id;
            o << '\n';
        }
        if (!cp.unlinked.empty()) {
            o << "unlinked " << a;
            for (uint32_t id : cp.unlinked) o << ' ' << id;
            o << '\n';
        }
    }
    return o.str();
}

inline Set Read(const std::string& text) {
    Set s;
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line)) return s;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != "roadpaths-v1") return s;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream l(line);
        std::string kind; int a = -1;
        if (!(l >> kind >> a) || a < 0 || a > 7) continue;
        if (kind == "area") {
            std::string flag;
            if (l >> flag && flag == "manual") s.col[a].manual = true;
        } else if (kind == "chain") {
            int cl = 0, cs = 0, ce = 0;
            uint32_t ts = 0, te = 0;
            if (!(l >> cl >> ts >> te >> cs >> ce)) continue;
            Chain c;
            c.closed = cl != 0; c.tieStartId = ts; c.tieEndId = te;
            c.capStart = cs != 0; c.capEnd = ce != 0;
            uint32_t id = 0;
            while (l >> id) if (id) c.ids.push_back(id);
            s.col[a].manual = true;
            s.col[a].chains.push_back(std::move(c));
        } else if (kind == "unlinked") {
            s.col[a].manual = true;
            uint32_t id = 0;
            while (l >> id) if (id && !HasId(s.col[a].unlinked, id)) s.col[a].unlinked.push_back(id);
        }
    }
    return s;
}

}  // namespace roadpath
