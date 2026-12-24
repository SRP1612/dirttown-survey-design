// Development-only vanilla host model. Independent of guest prediction, game memory and Steam.
// Simulated peers receive whole colours. Their individual clocks may lag or miss an update.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <vector>

namespace crewlab {
struct EditHost {
    enum Kind { Plant, Pull, Height, Mode };
    struct Request {
        Kind kind;
        unsigned area, id = 0;
        float x = 0, z = 0, y = 0;
        int steps = 0;
        bool road = true;
    };
    struct Point {
        float x, z, mark, base;
        int steps;
        unsigned id;
        bool operator==(const Point&) const = default;
    };
    struct Colour {
        bool road = true;
        unsigned next = 1;
        std::vector<Point> points;
        bool operator==(const Colour&) const = default;
    };
    using Site = std::array<Colour,8>;
    struct Delivery { uint64_t at; unsigned area; Colour copy; };
    struct Peer {
        Site view;
        int delay = 75;
        bool online = true, drop = false;
        std::deque<Delivery> deliveries;
    };
    struct Incoming { uint64_t at; Request op; };
    Site site;
    std::array<Peer,3> peers;
    std::deque<Incoming> incoming;
    uint64_t now = 0;
    unsigned accepted = 0, refused = 0, denied = 0;
    bool rejectNext = false;

    // Delay changes apply to future deliveries without reordering a link.
    static void Send(Peer& p, unsigned area, const Colour& c, uint64_t time) {
        if (!p.online || p.drop) return;
        uint64_t due = time + std::max(0,p.delay);
        if (!p.deliveries.empty()) due=std::max(due,p.deliveries.back().at);
        p.deliveries.push_back({due,area,c});
    }
    void Connect(unsigned i, bool on) {
        auto& p=peers.at(i);
        p.deliveries.clear();
        p.online=on;
        if (on) for (unsigned a=0;a<site.size();++a) Send(p,a,site[a],now);
    }
    bool RequestFromDesigner(Request op) {
        if (!peers[0].online || op.area>=8 || !incoming.empty()) return false;
        incoming.push_back({now+std::max(0,peers[0].delay),op});
        return true;
    }
    bool Apply(const Request& op, uint64_t time, bool external=false) {
        if (op.area>=8) return false;
        if (!external && (rejectNext || (denied & (1u<<op.area)))) {
            rejectNext=false;
            return false;
        }
        auto& c=site[op.area];
        auto& pts=c.points;
        switch (op.kind) {
        case Plant:
            if (pts.size()>=256 || !std::isfinite(op.x) || !std::isfinite(op.z) || !std::isfinite(op.y) ||
                std::abs(op.x)>=100000 || std::abs(op.z)>=100000 || std::abs(op.y)>=10000) return false;
            for (const auto& group:site) for (const auto& p:group.points) {
                const double dx=double(op.x)-p.x, dz=double(op.z)-p.z;
                if (dx*dx+dz*dz < .25) return false;
            }
            pts.push_back({op.x,op.z,op.y,op.y,0,c.next++});
            break;
        case Mode: c.road=op.road; break;
        case Pull:
        case Height: {
            auto p=std::find_if(pts.begin(),pts.end(),[&](const auto& v){return v.id==op.id;});
            if (p==pts.end()) return false;
            if (op.kind==Pull) pts.erase(p);
            else {
                if (op.steps < -100000 || op.steps > 100000) return false;
                p->steps=op.steps;
                p->mark=p->base + p->steps*.02f;
            }
            break;
        }
        default: return false;
        }
        for (auto& peer:peers) Send(peer,op.area,c,time);
        return true;
    }
    void Tick(uint64_t time) {
        now=time;
        while (!incoming.empty() && incoming.front().at<=now) {
            const auto& r=incoming.front();
            if (Apply(r.op,r.at)) ++accepted;
            else ++refused;
            incoming.pop_front();
        }
        for (auto& peer:peers) {
            auto& q=peer.deliveries;
            while (!q.empty() && q.front().at<=now) {
                peer.view[q.front().area]=std::move(q.front().copy);
                q.pop_front();
            }
        }
    }
    bool Settled() const {
        return incoming.empty() && std::all_of(peers.begin(),peers.end(),[](auto& p){return p.deliveries.empty();});
    }
    bool Shared() const {
        return Settled() && std::all_of(peers.begin(),peers.end(),[&](auto& p){return p.online && p.view==site;});
    }
};
} // namespace crewlab
