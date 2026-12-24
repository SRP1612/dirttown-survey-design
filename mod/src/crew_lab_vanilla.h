#pragma once
// Development-only model of one initially empty colour. No native edit API,
// session, file or Steam calls. The real bake supplies the target geometry.
#include "bake.h"
#include "crew_lab_edits.h"
#include <array>
#include <deque>

namespace crewlab {
struct Vanilla {
    enum Scenario { Normal, Missed, RefuseStake, RefuseMode, Private, Interrupted, Full, Intrusion, Race };
    static constexpr const char* scenarios[] = {
        "Normal delivery", "Observer 2 misses the bake", "Refuse last stake",
        "Refuse pad mode", "Private design only", "Stop after first request",
        "All eight colours occupied", "Foreign stake during bake", "Two guests claim one colour"
    };
    struct Stake {
        unsigned id = 0;
        float x, z;
        int steps; // absolute mark in 2 cm units
        bool operator==(const Stake&) const = default;
    };
    struct Colour {
        std::vector<Stake> stakes;
        bool pad = false;
        unsigned revision = 0;
        bool operator==(const Colour&) const = default;
    };
    struct Delivery { uint64_t due; Colour copy; };
    struct Peer {
        Colour view;
        bool online = true, conflict = false;
        int delay = 75;
        std::deque<Delivery> pending;
    };
    enum Action { Plant, Pad, Height };
    struct Request {
        uint64_t due;
        Action action;
        unsigned index; // target index for Plant, assigned ID for Height
        int steps = 0;
        bool refuse = false;
    };
    EditHost edits;
    bool editPanel = false;
    int editArea = 0;
    bool active = false, copyRoad = false, started = false;
    int scenario = Normal;
    uint64_t now = 0;
    std::string source, message;
    std::vector<Stake> target;
    Colour host;
    std::array<Peer,3> peers; // S&D designer followed by two vanilla observers
    std::deque<Request> requests;
    unsigned occupied = 0, refused = 0, sent = 0;
    int destination = -1;
    bool running = false, conflict = false;
    std::vector<Stake> confirmed; // only the matching IDs and geometry observed by the designer

    void ResetRun() {
        started = copyRoad = false;
        host = {};
        refused = sent = 0;
        running = conflict = false;
        destination = -1;
        confirmed.clear();
        requests.clear();
        message.clear();
        for (auto& p : peers) {
            p.view = {};
            p.online = true;
            p.conflict = false;
            p.pending.clear();
        }
    }

    void Load(const bank::Surface& road, double width, const std::string& name, unsigned unavailable = 0) {
        ResetRun();
        source = name;
        occupied = unavailable;
        target.clear();
        bake::Options options;
        options.width = width;
        options.lo = road.roadStart;
        options.hi = road.roadEnd;
        const auto r = bake::Bake(road, options);
        if (!r.ok) { message = r.why; return; }
        const auto check = bake::Verify(road, r.pts, bake::PadTin(r.pts), width,
                                        0.02, options.lo, options.hi);
        if (!check.ok) { message = check.why; return; }
        for (const auto& p : r.pts)
            target.push_back({0, float(p.x), float(p.z), int(std::lround(p.y / 0.02))});
    }

    void Sample() {
        stake::Feature f;
        f.name = "Crew Lab bend";
        f.area = 4;
        f.pts = {{0,0,10}, {20,0,10}, {20,20,12}};
        for (int i = 0; i < 3; ++i) { f.pts[i].n = i+1; f.pts[i].id = i+2; }
        auto a = align::Build(f, 0, [](const stake::P&) { return 10.; }, 5);
        Load(bank::Make(a, 6, 20), 6, "Sample bend / 6 m wide / 6% bank");
    }

    bool Matches(const Colour& c) const {
        if (target.empty() || !c.pad || c.stakes.size() != target.size()) return false;
        for (unsigned i = 0; i < target.size(); ++i) {
            auto expected = target[i];
            expected.id = i + 1; // synthetic host allocates sequential IDs
            if (expected != c.stakes[i]) return false;
        }
        return true;
    }
    bool Settled() const {
        if (running || !requests.empty()) return false;
        for (const auto& p : peers) if (!p.pending.empty()) return false;
        return true;
    }
    bool Shared() const {
        if (conflict || !Settled() || !Matches(host)) return false;
        for (const auto& p : peers) if (!p.online || p.view != host) return false;
        return true;
    }

    void Connect(int i, bool online) {
        auto& p = peers[i];
        if (p.online == online) return;
        p.pending.clear();
        p.online = online;
        if (!online && i == 0) running = false; // a sent request can still reach the host
        // A fresh join receives the current host colour, never the local draft.
        if (online) p.pending.push_back({now + p.delay, host});
    }

    int FreeSlot() const {
        if (scenario != Full)
            for (int i=0; i<8; ++i) if (!(occupied & (1u << i))) return i;
        return -1;
    }

    // Simulated host updates contain no authorship. A matching position alone
    // cannot prove who planted it. Never pull stakes or clear the colour.
    bool KnownPrefix(const Colour& c) const {
        return c.stakes == confirmed && !c.pad;
    }
    bool CanRetry() const {
        return started && Settled() && scenario != Private && !conflict && destination >= 0 &&
               peers[0].online && peers[0].view == host && KnownPrefix(peers[0].view);
    }
    void Next(uint64_t time) {
        // Wait for the full returned colour after each request. Defer the
        // group-wide mode change until every stake has been observed.
        const unsigned index = unsigned(confirmed.size());
        const bool pad = index == target.size();
        const bool refuse = !refused && (pad ? scenario == RefuseMode :
                            scenario == RefuseStake && index+1 == target.size());
        requests.push_back({time + peers[0].delay, pad ? Pad : Plant, index, 0, refuse});
        ++sent;
    }
    void Submit(bool retry) {
        if (target.empty() || !peers[0].online || !Settled() || retry != started) return;
        if (retry && !CanRetry()) return;
        destination = FreeSlot();
        if (destination < 0) {
            message = "No empty unlocked colour. Nothing sent or replaced.";
            return;
        }
        started = true;
        if (scenario == Private) return;
        running = true;
        Next(now);
    }

    bool Raised() const {
        return !host.stakes.empty() && host.stakes.front().steps != target.front().steps;
    }
    bool CanAdjust() const {
        return !conflict && Settled() && peers[0].online && !confirmed.empty() && peers[0].view == host;
    }
    void Adjust() {
        if (!CanAdjust()) return;
        requests.push_back({now + peers[0].delay, Height, confirmed.front().id,
                            target.front().steps + (Raised() ? 0 : 1)});
        ++sent;
    }

    void Apply(const Request& r) {
        if (r.refuse) { ++refused; running = false; return; }
        if (r.action == Plant) {
            auto s = target[r.index];
            s.id = unsigned(host.stakes.size()) + 1;
            host.stakes.push_back(s);
            // A second planter uses a distinct position in the same colour.
            // Both claims can reach the host before either client sees a reply.
            if ((scenario == Race && !r.index) || (scenario == Intrusion && r.index == 2)) {
                ++s.id;
                for (auto& t : target) s.x = std::max(s.x, t.x);
                s.x += 2;
                host.stakes.push_back(s);
            }
        } else if (r.action == Pad) {
            host.pad = true;
        } else {
            if (host.stakes.empty() || host.stakes.front().id != r.index) { ++refused; return; }
            host.stakes.front().steps = r.steps;
        }
        ++host.revision;
        for (unsigned i = 0; i < peers.size(); ++i) {
            auto& p = peers[i];
            if (!p.online || (scenario == Missed && i == 2 && r.action != Height)) continue;
            p.pending.push_back({r.due + p.delay, host});
        }
    }

    void ObserveDesigner(uint64_t time) {
        const auto& c = peers[0].view;
        if (conflict || !started || scenario == Private) return;
        // A reconnect may deliver an older snapshot before an in-flight request.
        if (!requests.empty() || !peers[0].pending.empty()) return;
        if (c.stakes.size() == confirmed.size()+1 && confirmed.size() < target.size()) {
            auto expected = target[confirmed.size()];
            expected.id = c.stakes.back().id;
            if (expected.id && expected == c.stakes.back() && !c.pad &&
                std::equal(confirmed.begin(), confirmed.end(), c.stakes.begin()) &&
                std::none_of(confirmed.begin(), confirmed.end(), [&](auto& s){return s.id == expected.id;})) {
                confirmed.push_back(expected);
                if (scenario == Interrupted && confirmed.size() == 1) running = false;
                if (running) Next(time);
                return;
            }
        }
        if (c.stakes == confirmed && (!c.pad || confirmed.size() == target.size())) {
            running = false;
            return;
        }
        if (!running && !confirmed.empty() && c.stakes.size() == confirmed.size()) {
            auto raised = confirmed;
            ++raised.front().steps;
            if (c.stakes == raised) return;
        }
        running = false;
        conflict = true;
        peers[0].conflict = true;
        message = "Colour conflict. Partial bake stopped. No retry, mode change or cleanup.";
    }

    void Tick(uint64_t time) {
        edits.Tick(time);
        now = time;
        // Catch up using simulated event times, independent of frame rate.
        // At most one designer request is outstanding, capped by the bake size.
        do {
            if (!requests.empty() && requests.front().due <= now) {
                Apply(requests.front());
                requests.pop_front();
            }
            for (auto& p : peers) {
                while (!p.pending.empty() && p.pending.front().due <= now) {
                    const auto due = p.pending.front().due;
                    p.view = std::move(p.pending.front().copy);
                    p.pending.pop_front();
                    if (&p == &peers[0]) ObserveDesigner(due);
                    // The rival expected its single claim in an empty colour.
                    if (&p == &peers[1] && scenario == Race && p.view.stakes.size() > 1)
                        p.conflict = true;
                }
            }
        } while (!requests.empty() && requests.front().due <= now);
    }
};
} // namespace crewlab
