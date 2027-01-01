// crew_points.h - each player owns one project. Edits require separate consent and owner validation.
// Each pair of S&D players talks directly, so the host may run plain Dirt Town. No live game state or files here.
#pragma once
#include "independent_fork.h"
#include "independent_share.h"
#include "driver_seats.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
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

// Requests use the owner's original identifiers, never those in the merged view.
struct PointEdit {
    // Stable wire numbers. Never dispatch an arbitrary editor event from a peer.
    enum Kind : uint8_t { Move, Add, Insert, Height, Delete,
        WholeRoadWidth, SegmentWidth, SegmentSides, SegmentTaper, RoadCrown, LegCrossfall, RoadStage,
        Radius, Bank, SetBank, SetGrade, SetGradeRadius, AutoGrade, RoadGrade, RampApply,
        MoveMany, DeleteMany, Heights, SetHeight, Level, ToGround, LoopRoad, LoopStickLater,
        PathConnect, PathBreak, PathAutoSnap, JoinFork, DetachFork, JoinPad, DetachPad, PadLength,
        NameColour, RecolourElement, PadOutline, ContinueRoad, PlantMany, PlaceCurveSticks, Clear, NewElement,
        Undo, Redo };
    Kind kind = Move;
    int area = -1;
    uint32_t element = 0, point = 0;
    double x = 0, z = 0, y = 0;
    struct Target { int area; uint32_t id; double height; };
    struct Vertex { double x,z,y; };
    std::vector<Target> targets;
    std::vector<Vertex> vertices;
    std::string value;
    uint32_t related = 0; // pad or the other endpoint of a fork's segment
    uint8_t mode = 0, flags = 0;
    uint64_t operation = 0; // Undo / Redo: the sender's earlier request, never a position in the owner's history

    bool History() const { return kind==Undo || kind==Redo; }
    bool Valid() const {
        if (History())
            return operation && area==-1 && !element && !point && x==0 && z==0 && y==0 &&
                   targets.empty() && vertices.empty() && value.empty() && !related && !mode && !flags;
        if (operation) return false;
        if (kind>NewElement || area<0 || area>=kSlotSpan || !element || element>=kIdSpan || point>=kIdSpan ||
            !(std::abs(x)<=1e5 && std::abs(z)<=1e5 && std::abs(y)<=1e5)) return false;
        if (kind<=Delete)
            return (kind==Add || kind==Insert ? !point : point!=0) &&
                   targets.empty() && vertices.empty() && value.empty() && !related && !mode && !flags;
        if (point || related>=kIdSpan || flags>7 || mode>uint8_t(stake::FallMode::Right) ||
            value.size()>200 || value.find('\0')!=std::string::npos || targets.size()>1024 || vertices.size()>1024)
            return false;
        for (const auto& t:targets)
            if (t.area<0 || t.area>=kSlotSpan || !t.id || t.id>=kIdSpan || !(std::abs(t.height)<=1e5)) return false;
        for (const auto& v:vertices)
            if (!(std::abs(v.x)<=1e5 && std::abs(v.z)<=1e5 && std::abs(v.y)<=1e5)) return false;
        return true;
    }
};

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
    // Keep the original State and Data layouts intact. Older readers ignore new kinds.
    enum Kind : uint8_t { State = 1, Data, SeatQuery, SeatReply, EditPolicy, EditRequest, EditDenied, PlayerSlot,
        EditResult, EditHistory };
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
    enum class Reply : uint8_t { Accepted = 1, Declined, NotLatest };
    struct Answer { uint64_t token; Reply reply; uint64_t version; };
    struct Peer {
        uint64_t id = 0;
        bool live = false;          // has echoed this connection's challenge
        Bytes design;               // the last complete one, null = shares nothing
        uint64_t Connection() const { return localEpoch; }
        int Player() const { return player; }
        bool Granted() const { return live && granted; }
        uint64_t Permission() const { return permission; } // the consent received, new each time it changes
        bool Editable() const {
            return live && complete && design && permission && permittedVersion == version;
        }
        // Allowed to edit, but the revision or its grant is still arriving.
        bool Updating() const { return live && permission && permittedVersion && !Editable(); }
        uint64_t Version() const { return version; }
        bool History() const { return live && history; } // this owner answers edits and can reverse them
        std::vector<Answer> TakeResults() { return std::exchange(results,{}); }
        // Several wheel ticks can arrive before the first edit crosses the
        // network. Combine steps only on this exact revision and grant.
        struct EditSteps {
            PointEdit target;
            double delta = 0;
            uint64_t last = 0;
            uint64_t order = 0; // when the first step was made, for this PC's history

            bool Pending() const { return target.kind!=PointEdit::Move; }
            bool SamePoint(const PointEdit& e) const {
                return target.area==e.area && target.element==e.element && target.point==e.point &&
                    std::equal(target.targets.begin(),target.targets.end(),e.targets.begin(),e.targets.end(),
                               [](auto a,auto b){ return a.area==b.area && a.id==b.id; });
            }
            bool Due(uint64_t now) const { return now >= last + 120; }
            bool Expired(uint64_t now) const { return now > last + 1000; }
        } steps;
        void CancelSteps() {
            if (steps.Pending()) rejected = true;
            steps = {};
        }
        bool StepHeight(PointEdit e, double step, uint64_t now) {
            if (steps.Pending() && steps.Expired(now)) CancelSteps();
            if (!Editable() || e.kind != PointEdit::Height || !e.Valid() || !std::isfinite(step) ||
                (steps.Pending() && !steps.SamePoint(e))) return false;
            // e.y already includes this step on the displayed snapshot.
            e.y += steps.delta;
            if (!e.Valid()) return false;
            steps = {e,steps.delta + step,now,steps.order};
            if (std::abs(steps.delta) < 1e-9) steps = {};
            return true;
        }
        bool StepWidth(PointEdit e,double delta,bool left,uint64_t now) {
            if (steps.Pending() && steps.Expired(now)) CancelSteps();
            if (!Editable() || !std::isfinite(delta) || !e.Valid() ||
                (e.kind!=PointEdit::WholeRoadWidth && e.kind!=PointEdit::SegmentWidth && e.kind!=PointEdit::SegmentSides))
                return false;
            if (steps.Pending()) {
                const auto& prev=steps.target;
                if (prev.kind!=e.kind || !steps.SamePoint(e)) return false;
                constexpr double lo=settings_spec::kMinRoadWidthM, hi=settings_spec::kMaxRoadWidthM;
                if (e.kind==PointEdit::SegmentSides) {
                    e.x=prev.x; e.z=prev.z;
                    double& side=left ? e.x : e.z;
                    side=std::clamp(side+delta,lo,std::max(lo,hi-(left ? e.z : e.x)));
                } else {
                    double width;
                    if (!settings_spec::ParseNumber(prev.value,&width)) return false;
                    e.value=settings_spec::WidthValue(std::clamp(width+delta,lo,hi));
                }
            }
            steps={std::move(e),0,now,steps.order};
            return true;
        }
        bool Rejected() { const bool result = rejected; rejected = false; return result; }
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
        uint64_t permission = 0, permittedVersion = 0, requested = 0;
        bool rejected = false, granted = false, history = false;
        int player = -1;
        uint64_t grant = 0; // our decision for this connection, distinct from the permission we received
        // Per-connection replay watermark survives withdrawal and Undo. Restart
        // replaces both the inbox and its epoch, so old requests cannot follow.
        uint64_t lastRequest = 0, queued = 0, queuedVersion = 0, queuedPermission = 0;
        uint64_t drained = 0;
        PointEdit edit;
        // Every request needs its own answer. One slot would lose the first of
        // two refusals in a frame and leave that edit pending on its sender.
        std::vector<Answer> answers, results;
        static void Add(std::vector<Answer>& list, Answer a) {
            if (list.size() >= 64) list.erase(list.begin());
            list.push_back(a);
        }
        void Deny(uint64_t token) { Add(answers,{token,Reply::Declined,0}); }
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
    void Grant(uint64_t connection,bool enabled) {
        for (auto& p : peers) if (p.live && p.Connection()==connection && p.granted!=enabled) {
            p.granted=enabled;
            p.grant=serial();
            p.nextState=0;
            if (p.queued) RejectQueued(p);
        }
    }
    void AllowEdits(bool enabled) {
        for (const auto& p : peers) Grant(p.Connection(),enabled);
    }
    bool AllowsEdits() const {
        return std::any_of(peers.begin(),peers.end(),[](const Peer& p){ return p.Granted(); });
    }
    template<class Link> bool RequestEdit(Link& link, uint64_t peerId, const Bytes& matchingPeerDesign,
                                           const PointEdit& edit, uint64_t* sent = nullptr) {
        for (auto& p : peers) if (p.id == peerId && p.Editable() && matchingPeerDesign == p.design &&
                                   (!edit.History() || p.history) &&
                                   edit.Valid() && p.route && p.route == link.RouteHandle(peerId)) {
            auto msg = Header(EditRequest,p.localEpoch);
            const auto token = serial();
            put(msg,p.epoch); put(msg,token); put(msg,p.version); put(msg,p.permission);
            put(msg,uint8_t(edit.kind)); put(msg,int32_t(edit.area)); put(msg,edit.element); put(msg,edit.point);
            put(msg,edit.x); put(msg,edit.z); put(msg,edit.y);
            if (edit.History()) put(msg,edit.operation);
            else if (edit.kind>PointEdit::Delete) {
                put(msg,edit.related); put(msg,edit.mode); put(msg,edit.flags);
                put(msg,uint16_t(edit.targets.size())); put(msg,uint16_t(edit.vertices.size()));
                put(msg,uint16_t(edit.value.size()));
                for (const auto& t:edit.targets) { put(msg,int32_t(t.area)); put(msg,t.id); put(msg,t.height); }
                for (const auto& v:edit.vertices) { put(msg,v.x); put(msg,v.z); put(msg,v.y); }
                msg+=edit.value;
            }
            if (!link.Send(peerId,msg)) return false;
            if (!edit.History()) p.requested = token;
            if (sent) *sent = token;
            return true;
        }
        return false;
    }
    // Drain once after Tick. The owner validates against its own editor and
    // republishes a committed change before draining another request.
    bool TakeEdit(uint64_t& from, PointEdit& edit) {
        for (auto& p : peers) if (p.queued) {
            if (!Eligible(p)) { RejectQueued(p); continue; }
            from = p.id;
            edit = std::move(p.edit);
            p.drained = p.queued;
            p.queued = 0;
            return true;
        }
        return false;
    }
    // The connection and request behind the edit just taken. Neither can be
    // claimed by another player, or by the same player after a reconnect.
    std::pair<uint64_t,uint64_t> Taken(uint64_t peerId) const {
        for (const auto& p : peers) if (p.id == peerId && p.drained) return {p.Connection(),p.drained};
        return {};
    }
    // Call after Publish, so an acceptance names the revision that includes it.
    template<class Link> void AnswerEdit(Link& link, uint64_t peerId, Reply reply) {
        for (auto& p : peers) if (p.id == peerId && p.drained) {
            Peer::Add(p.answers,{p.drained,reply,version});
            p.drained = 0;
            SendAnswers(link,p);
        }
    }
    template<class Link> void DeclineEdit(Link& link, uint64_t peerId) { AnswerEdit(link,peerId,Reply::Declined); }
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
                                   driver_seats::Machine (*sample)(int)=nullptr,int player=-1) {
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
        // Grants live on individual connections. Restart clears the affected
        // grant even when a replacement gets the same account or player slot.
        // Sample once per frame with requests, never on every idle frame.
        auto machine=local ? local->machine : driver_seats::Machine{};
        if (local && sample && std::any_of(peers.begin(),peers.end(),[](const Peer& p){ return p.live && p.reply; }))
            machine=sample(local->player);
        for (auto& p : peers) {
            if (!present(p.id)) continue;
            if (p.queued && !Eligible(p)) RejectQueued(p);
            if (!p.answers.empty()) SendAnswers(link,p);
            if (now >= std::min(p.nextState,p.nextAck) && link.Send(p.id,StateFor(p))) {
                p.nextState = now+(p.live ? pulse : hello);
                p.nextAck = UINT64_MAX;
                if (p.live && player>=0 && player<kPlayers) {
                    auto msg=Header(PlayerSlot,p.localEpoch);
                    put(msg,p.epoch); put(msg,uint8_t(player));
                    link.Send(p.id,msg);
                }
                if (p.live && p.grant) {
                    // Before the grant, so nobody edits without knowing whether we answer.
                    auto able = Header(EditHistory,p.localEpoch);
                    put(able,p.epoch); put(able,uint64_t(1));
                    link.Send(p.id,able);
                    auto msg = Header(EditPolicy,p.localEpoch);
                    put(msg,p.epoch); put(msg,p.grant); put(msg,p.granted && content ? version : uint64_t(0));
                    link.Send(p.id,msg);
                }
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

    bool Eligible(const Peer& p) const {
        return p.granted && content && p.live && p.route && p.knowsVersion && p.sent == content->size() &&
               p.queuedVersion == version && p.queuedPermission == p.grant;
    }
    static void RejectQueued(Peer& p) {
        p.Deny(p.queued);
        p.queued = 0;
    }
    template<class Link> void SendAnswers(Link& link, Peer& p) {
        if (!p.live || !p.route || p.route != link.RouteHandle(p.id)) return;
        size_t sent = 0;
        for (const auto& a : p.answers) {
            // Earlier betas understand a plain refusal and ignore EditResult.
            auto msg = Header(a.reply == Reply::Declined ? EditDenied : EditResult,p.localEpoch);
            put(msg,p.epoch); put(msg,a.token);
            if (a.reply != Reply::Declined) { put(msg,uint8_t(a.reply)); put(msg,a.version); }
            if (!link.Send(p.id,msg)) break;
            ++sent;
        }
        p.answers.erase(p.answers.begin(),p.answers.begin()+std::ptrdiff_t(sent));
    }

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
    static bool ReadDesignEdit(std::string_view b,PointEdit& e) {
        if (e.kind<=PointEdit::Delete) return b.empty();
        if (e.History()) return take(b,e.operation) && b.empty();
        uint16_t targets,vertices,chars;
        if (e.kind>PointEdit::NewElement || !take(b,e.related) || !take(b,e.mode) || !take(b,e.flags) ||
            !take(b,targets) || !take(b,vertices) || !take(b,chars) ||
            targets>1024 || vertices>1024 || chars>200 || b.size()!=16u*targets+24u*vertices+chars) return false;
        e.targets.resize(targets);
        e.vertices.resize(vertices);
        for (auto& t:e.targets)
            if (!take(b,t.area) || !take(b,t.id) || !take(b,t.height)) return false;
        for (auto& v:e.vertices)
            if (!take(b,v.x) || !take(b,v.z) || !take(b,v.y)) return false;
        e.value.assign(b);
        return true;
    }
    void Read(Peer& p, std::string_view b, uint64_t now, const driver_seats::Report* local) {
        if (!b.starts_with("SDP1")) return;
        b.remove_prefix(4);
        uint8_t kind;
        uint64_t theirs, mine, v;
        if (!take(b,kind) || !take(b,theirs) || !theirs) return;
        if (kind==PlayerSlot) {
            uint8_t slot;
            if (!p.live || theirs!=p.epoch || !take(b,mine) || mine!=p.localEpoch ||
                !take(b,slot) || slot>=kPlayers || !b.empty()) return;
            if (p.player>=0 && p.player!=slot) { p.Restart(); return; }
            p.player=slot;
            return;
        }
        if (kind == EditPolicy || kind == EditRequest || kind == EditDenied || kind == EditResult || kind == EditHistory) {
            uint64_t token;
            if (!p.live || theirs != p.epoch || !take(b,mine) || mine != p.localEpoch ||
                !take(b,token) || !token) return;
            if (kind == EditPolicy) {
                if (!take(b,v) || !b.empty() || token < p.permission || (v && v != p.version)) return;
                if (token != p.permission || !v) p.CancelSteps();
                p.permission = token;
                p.permittedVersion = v;
            } else if (kind == EditDenied) {
                if (!b.empty()) return;
                Peer::Add(p.results,{token,Reply::Declined,0});
                if (token == p.requested) { p.rejected = true; p.requested = 0; }
            } else if (kind == EditResult) {
                uint8_t reply;
                if (!take(b,reply) || !take(b,v) || !b.empty() || !v ||
                    (reply != uint8_t(Reply::Accepted) && reply != uint8_t(Reply::NotLatest))) return;
                Peer::Add(p.results,{token,Reply(reply),v});
            } else if (kind == EditHistory) {
                if (b.empty()) p.history = true;
            } else {
                if (token <= p.lastRequest) return;
                p.lastRequest = token;
                if (p.queued) { p.Deny(token); return; }
                PointEdit e;
                uint8_t action;
                int32_t area;
                if (!take(b,p.queuedVersion) || !take(b,p.queuedPermission) || !Eligible(p) ||
                    !take(b,action) || !take(b,area) || !take(b,e.element) || !take(b,e.point) ||
                    !take(b,e.x) || !take(b,e.z) || !take(b,e.y)) {
                    p.Deny(token);
                    return;
                }
                e.kind = PointEdit::Kind(action);
                e.area = area;
                if (!ReadDesignEdit(b,e) || !e.Valid()) { p.Deny(token); return; }
                p.edit = std::move(e);
                p.queued = token;
            }
            return; // policy and edit traffic never renew the connection
        }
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
                p.CancelSteps();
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
