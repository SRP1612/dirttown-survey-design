// crew_points.h - S&D points shared between players. Every player owns one project. The others see it read-only.
// Each pair of S&D players talks directly, so the host may run plain Dirt Town. No live game state or files here.
#pragma once
#include "independent_fork.h"
#include "independent_share.h"
#include "driver_seats.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <string_view>

namespace crew {

// A shared element keeps one identity for the whole session: its owner's number and its own ID. Local edits and other
// players' edits never renumber it, so a road being tracked stays the same road.
inline constexpr int kPlayers = 8, kSlotSpan = 100000;
static_assert(kPlayers == driver_seats::slots);
inline constexpr uint32_t kIdSpan = stake::kCrewIds;
inline constexpr size_t kMaxBytes = 512*1024, kMaxPoints = 20000;
inline int Owner(int area) { return area >= kSlotSpan ? area/kSlotSpan-1 : -1; }          // -1 = mine
inline bool Foreign(uint32_t id) { return id >= kIdSpan; }

struct Shared {
    int player = -1;
    uint64_t site = 0;
    independent::RoadSettings settings;     // the owner's defaults, so a road has one surface on every PC
    double trim = 0;
    independent::Project project;
};

inline auto Fields(independent::RoadSettings& s) {
    struct Field { double* value; double lo, hi; };
    return std::array<Field,10>{{
        {&s.width,settings_spec::kMinRoadWidthM,settings_spec::kMaxRoadWidthM},{&s.radius,.1,1e4},
        {&s.bankPct,0,bank::kMaxBankPct},{&s.spacing,.5,1e3},{&s.runoff,0,1e4},{&s.onTan,0,1},
        {&s.speed,0,1e3},{&s.maxBank,0,1e3},{&s.gradeRadius,0,1e6},{&s.gradeLength,0,1e4}}};
}

// Locks and saved ramps are the owner's editing aids. They stay on the owner's PC.
inline std::string Pack(Shared s) {
    s.project.locks.clear();
    s.project.ramps.clear();
    const auto body = independent::Encode(s.project);
    if (body.empty() || s.player < 0 || s.player >= kPlayers) return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10) << "SDCREW 1 " << s.player << ' ' << s.site
        << ' ' << s.trim << ' ' << int(s.settings.autoTransition);
    for (const auto& f : Fields(s.settings)) out << ' ' << *f.value;
    out << '\n' << body;
    auto text = out.str();
    return text.size() <= kMaxBytes ? text : std::string{};
}
// Everything here came from another computer. Refuse the whole design rather than repair it.
inline bool Unpack(const std::string& text, Shared& out) {
    if (text.size() > kMaxBytes) return false;
    const auto end = text.find('\n');
    if (end == std::string::npos) return false;
    std::istringstream in(text.substr(0,end));
    in.imbue(std::locale::classic());
    Shared s;
    std::string tag;
    unsigned version, automatic;
    if (!(in >> tag) || tag != "SDCREW" || !independent::Number(in,version) || version != 1 ||
        !independent::Number(in,s.player) || s.player < 0 || s.player >= kPlayers || !independent::Number(in,s.site) ||
        !independent::Number(in,s.trim) || !(s.trim >= 0 && s.trim <= 1000) ||
        !independent::Number(in,automatic) || automatic > 1) return false;
    s.settings.autoTransition = automatic != 0;
    for (const auto& f : Fields(s.settings))
        if (!independent::Number(in,*f.value) || !(*f.value >= f.lo && *f.value <= f.hi)) return false;
    if (in >> tag || !independent::Decode(text.substr(end+1),&s.project)) return false;
    auto& p = s.project;
    p.locks.clear();
    p.ramps.clear();
    if (p.nextId >= kIdSpan || p.nextElementId >= kIdSpan) return false;
    size_t points = 0;
    for (const auto& f : p.features) {
        points += f.pts.size();
        if (f.area >= kSlotSpan || f.name.size() > 200) return false;
    }
    if (points > kMaxPoints) return false;
    out = std::move(s);
    return true;
}

// My project first, unchanged, then the others in player order. dest must be a plain copy of the local project.
inline bool Append(independent::Project& dest, const Shared& s) {
    const uint32_t base = uint32_t(s.player+1)*kIdSpan;
    const int slot = (s.player+1)*kSlotSpan;
    auto id = [&](uint32_t v) { return v ? base+v : 0; };
    auto p = dest;
    for (auto f : s.project.features) {
        f.area += slot;
        f.elementId = id(f.elementId);
        for (auto& q : f.pts) q.id = id(q.id);
        stake::LegFalls falls;
        for (const auto& [ab,v] : f.falls) falls.emplace(std::make_pair(id(ab.first),id(ab.second)),v);
        f.falls = std::move(falls);
        stake::LegTapers tapers;
        for (const auto& [ab,m] : f.tapers) stake::SetTaper(tapers,id(ab.first),id(ab.second),m);
        f.tapers = std::move(tapers);
        p.features.push_back(std::move(f));
    }
    for (auto l : s.project.forks) {
        l.main = id(l.main); l.tip = id(l.tip); l.approach = id(l.approach);
        p.forks.push_back(l);
    }
    for (auto l : s.project.pads) { l.tip = id(l.tip); l.pad = id(l.pad); p.pads.push_back(l); }
    for (const auto& [key,w] : s.project.widths) {
        const auto [area,a,b] = key;
        p.widths.emplace(bank::RoadWidthKey(area+slot,id(a),id(b)),w);
    }
    p.nextId = p.nextElementId = uint32_t(kPlayers+1)*kIdSpan;
    if (!independent::Validate(p)) return false;
    dest = std::move(p);
    return true;
}

// Reliable, ordered messages between two players. Both sides publish one item and acknowledge the other's.
// The link has already matched the sender to a live connection of this game session.
class Wire {
    static constexpr uint32_t chunk = 16*1024, window = 16*chunk;
    static constexpr uint64_t pulse = 1000, hello = 5000, stall = 3000, timeout = 10000;
    // Adapted with permission from smallloopworks, dirt-town-mods v0.7.8,
    // mp_terrain_opt.h (terrain_diff_budget_kib). Use unacknowledged project
    // bytes and time without progress. SDP1 requires whole 16 KiB chunks.
    static constexpr unsigned Burst(uint32_t pending, uint64_t waitingMs) {
        if (pending >= window || waitingMs >= 500) return 0;
        const unsigned queue = pending < 64*1024 ? 4 : pending < 192*1024 ? 2 : 1;
        const unsigned delay = waitingMs < 150 ? 4 : waitingMs < 300 ? 2 : 1;
        return (std::min)(queue,delay);
    }
    enum Kind : uint8_t { State = 1, Data, SeatQuery, SeatReply };
    template<class T> static void put(std::string& b, T v) { b.append(reinterpret_cast<const char*>(&v),sizeof v); }
    template<class T> static bool take(std::string_view& b, T& v) {
        if (b.size() < sizeof v) return false;
        std::memcpy(&v,b.data(),sizeof v);
        b.remove_prefix(sizeof v);
        return true;
    }
    static uint64_t serial() {
        static std::atomic<uint64_t> next{uint64_t(std::chrono::steady_clock::now().time_since_epoch().count())};
        return ++next;
    }
    static uint64_t hash(std::string_view b) {
        uint64_t h = 1469598103934665603ull;
        for (unsigned char c : b) { h ^= c; h *= 1099511628211ull; }
        return h;
    }
public:
    using Bytes = std::shared_ptr<const std::string>;
    struct Peer {
        uint64_t id = 0;
        bool live = false;          // has echoed this connection's challenge
        Bytes design;               // the last complete one, null = shares nothing
        uint64_t Connection() const { return localEpoch; }
        // Age starts when this PC asked. Delayed replies cannot renew a stale seat.
        const driver_seats::Report* Seat(uint64_t now) const {
            return live && seat.site && now < expires ? &seat : nullptr;
        }
    private:
        friend class Wire;
        uint32_t route = 0;
        uint64_t localEpoch = serial();
        uint64_t epoch = 0, version = 0, sum = 0, heard = 0, nextState = 0, nextAck = 0;
        uint32_t size = 0;
        std::string partial;
        bool complete = false, knowsVersion = false;
        uint32_t sent = 0, ack = 0;
        uint64_t progress = 0;
        driver_seats::Report seat;
        uint64_t query = 0, asked = 0, reply = 0, expires = 0;
        void Restart() {
            const auto account = id;
            const auto handle = route;
            *this = Peer{};
            id = account;
            route = handle;
        }
    };
    std::vector<Peer> peers;

    void Reset() { *this = Wire{}; }
    void Disconnect() { peers.clear(); }
    void Publish(Bytes data) {
        if (data && (data->empty() || data->size() > kMaxBytes)) data.reset();
        if (content == data || (content && data && *content == *data)) return;
        content = std::move(data);
        ++version;
        sum = content ? hash(*content) : 0;
        for (auto& p : peers) { p.sent = p.ack = 0; p.knowsVersion = false; p.nextState = 0; }
    }
    void ClearSeats() {
        for (auto& p : peers) { p.seat={}; p.query=p.reply=p.asked=p.expires=0; }
    }
    template<class Link> void Tick(Link& link, uint64_t now, const driver_seats::Report* local=nullptr,
                                   driver_seats::Machine (*sample)(int)=nullptr) {
        if (!link.self) return;
        if (!local) ClearSeats();
        auto present = [&](uint64_t id) { return std::find(link.peers.begin(),link.peers.end(),id) != link.peers.end(); };
        for (auto id : link.peers) {
            if (!id || id == link.self || std::any_of(peers.begin(),peers.end(),[&](const Peer& p) { return p.id == id; }))
                continue;
            if (peers.size() >= kPlayers-1) {              // a full game: forget somebody who left
                const auto gone = std::find_if(peers.begin(),peers.end(),[&](const Peer& p) { return !present(p.id); });
                if (gone == peers.end()) continue;
                peers.erase(gone);
            }
            Peer p;
            p.id = id;
            peers.push_back(std::move(p));
        }
        // Expire before reading queued traffic. A returning account must acknowledge a
        // fresh challenge even when its slot and design version have not changed.
        for (auto& p : peers) {
            // As in smallloopworks' mp_cap_16p.h clear_slot, discard all
            // transfer state for just the affected peer. A fast reconnect
            // can replace its Steam handle between two membership polls.
            const auto route = present(p.id) ? link.RouteHandle(p.id) : 0;
            if ((p.route && p.route != route) || (p.epoch && now-p.heard >= timeout)) p.Restart();
            p.route = route;
        }
        uint64_t from = 0;
        std::string message;
        for (int n = 0; n < 64 && link.Receive(from,message); ++n)
            for (auto& p : peers) if (p.id == from && present(from)) Read(p,message,now,local);
        // Sample once per frame with requests, never on every idle frame.
        auto machine=local ? local->machine : driver_seats::Machine{};
        if (local && sample && std::any_of(peers.begin(),peers.end(),[](const Peer& p){ return p.live && p.reply; }))
            machine=sample(local->player);
        for (auto& p : peers) {
            if (!present(p.id)) continue;
            if (now >= std::min(p.nextState,p.nextAck) && link.Send(p.id,StateFor(p))) {
                p.nextState = now+(p.live ? pulse : hello);
                p.nextAck = UINT64_MAX;
            }
            if (p.live && local) {
                if (p.reply) {
                    auto msg=Header(SeatReply,p.localEpoch);
                    put(msg,p.epoch); put(msg,local->site); put(msg,p.reply);
                    put(msg,uint8_t(local->player)); put(msg,machine.index); put(msg,machine.model);
                    link.Send(p.id,msg);
                    p.reply=0;
                }
                if (!p.asked || now-p.asked >= (p.query ? 1200 : 500)) {
                    p.query=serial(); p.asked=now;
                    auto msg=Header(SeatQuery,p.localEpoch);
                    put(msg,p.epoch); put(msg,local->site); put(msg,p.query);
                    link.Send(p.id,msg);
                }
            }
            if (!p.live || !p.knowsVersion || !content) continue;
            if (p.sent > p.ack && now-p.progress >= stall) p.sent = p.ack;
            const auto limit = Burst(p.sent-p.ack,p.sent == p.ack ? 0 : now-p.progress);
            for (unsigned n = 0; n < limit && p.sent < content->size() && p.sent-p.ack < window; ++n) {
                const auto bytes = std::min<size_t>(chunk,content->size()-p.sent);
                auto msg = Header(Data,p.localEpoch);
                put(msg,p.epoch); put(msg,version); put(msg,p.sent);
                msg.append(*content,p.sent,bytes);
                if (!link.Send(p.id,msg)) break;
                if (p.sent == p.ack) p.progress = now;
                p.sent += uint32_t(bytes);
            }
        }
    }
private:
    uint64_t version = 1, sum = 0;
    Bytes content;

    std::string Header(Kind kind, uint64_t epoch) const {
        std::string b("SDP1");
        put(b,uint8_t(kind)); put(b,epoch);
        return b;
    }
    std::string StateFor(const Peer& p) const {
        auto b = Header(State,p.localEpoch);
        put(b,version); put(b,uint32_t(content ? content->size() : 0)); put(b,sum);
        put(b,p.epoch); put(b,p.version); put(b,p.complete ? p.size : uint32_t(p.partial.size()));
        return b;
    }
    void Read(Peer& p, std::string_view b, uint64_t now, const driver_seats::Report* local) {
        if (!b.starts_with("SDP1")) return;
        b.remove_prefix(4);
        uint8_t kind;
        uint64_t theirs, mine, v;
        if (!take(b,kind) || !take(b,theirs) || !theirs) return;
        if (kind == SeatQuery || kind == SeatReply) {
            uint64_t site,token;
            if (!local || !p.live || theirs!=p.epoch || !take(b,mine) || mine!=p.localEpoch ||
                !take(b,site) || !site || site!=local->site || !take(b,token) || !token) return;
            if (kind==SeatQuery) {
                if (b.empty()) p.reply=token;
                return;
            }
            uint8_t player;
            driver_seats::Machine m;
            if (token!=p.query || now-p.asked>=1500 || !take(b,player) || player>=kPlayers ||
                !take(b,m.index) || !take(b,m.model) || !b.empty() || (!m.Valid() && m!=driver_seats::Machine{})) return;
            p.query=0;
            p.seat={site,player,m};
            p.expires=p.asked+1500;
            return; // seat traffic must never extend shared design liveness
        }
        if (kind == State) {
            uint32_t size, have;
            uint64_t check, seen;
            if (!take(b,v) || !take(b,size) || !take(b,check) || !take(b,mine) || !take(b,seen) || !take(b,have) ||
                !b.empty() || !v || size > kMaxBytes) return;
            if (mine && mine != p.localEpoch) return;
            if (p.epoch != theirs) {                       // a new game or a rejoin: start both directions again
                if (p.live) p.Restart();
                p.epoch = theirs;
                p.heard = now;
                p.version = 0;
                p.sent = p.ack = 0;
                p.nextState = 0;
            } else if (v < p.version) return;
            if (mine != p.localEpoch) return;             // hello only, send our challenge first
            p.heard = now;
            if (!p.live) { p.live = true; p.nextState = 0; }
            if (v != p.version) {
                p.version = v; p.size = size; p.sum = check;
                p.partial.clear();
                p.complete = !size;
                if (!size) p.design.reset();
                p.nextAck = 0;
            }
            p.knowsVersion = seen == version;
            if (p.knowsVersion && have <= p.sent && have > p.ack) { p.ack = have; p.progress = now; }
        } else if (kind == Data) {
            uint32_t offset;
            if (!take(b,mine) || !take(b,v) || !take(b,offset) || theirs != p.epoch || mine != p.localEpoch ||
                v != p.version || p.complete || offset != p.partial.size() || b.empty() ||
                b.size() != std::min<size_t>(chunk,p.size-offset)) return;
            p.heard = now;
            p.partial.append(b);
            p.nextAck = std::min(p.nextAck,now+50);
            if (p.partial.size() < p.size) return;
            p.nextAck = 0;
            if (hash(p.partial) != p.sum) {
                // A bad copy must not leave an earlier road eligible for tracking or baking.
                p.Restart();
                return;
            }
            p.design = std::make_shared<const std::string>(std::move(p.partial));
            p.complete = true;
            p.partial.clear();
        }
    }
};

} // namespace crew
