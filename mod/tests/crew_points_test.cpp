// Shared S&D points: format, the direct exchange between every pair of S&D players, and the merged view.
#include "../src/crew_points.h"
#include "../src/crew_history.h"
#include "../src/crew_adopt.h"
#include "../src/paired_test.h"
#include <cassert>
#include <cstdio>
#include <deque>
#include <map>

using namespace crew;
struct Network {
    std::map<uint64_t,std::deque<std::pair<uint64_t,std::string>>> inbox;
    std::set<uint64_t> online;
    std::set<uint64_t> modded;
    uint64_t drop = 0;              // lose every Nth packet
    uint64_t packets = 0, bytes = 0;
    std::map<uint64_t,uint32_t> routes;
};
struct Link {
    Network& net;
    uint64_t self;
    std::vector<uint64_t> peers;
    uint32_t RouteHandle(uint64_t id) const { return net.routes.contains(id) ? net.routes.at(id) : uint32_t(id); }
    void Update() {
        peers.clear();
        if (net.online.count(self)) for (auto id : net.online) if (id != self) peers.push_back(id);
    }
    bool Send(uint64_t to, const std::string& b) {
        assert(b.size() <= 65536);
        if (++net.packets, net.drop && net.packets % net.drop == 0) return true;
        net.bytes += b.size();
        if (net.online.count(to) && net.modded.count(to)) net.inbox[to].push_back({self,b});
        return true;
    }
    bool Receive(uint64_t& from, std::string& b) {
        auto& q = net.inbox[self];
        if (q.empty()) return false;
        from = q.front().first; b = std::move(q.front().second);
        q.pop_front();
        return true;
    }
};
struct Player {
    Link link;
    Wire wire;
    const Wire::Peer* Of(uint64_t id) const {
        for (const auto& p : wire.peers) if (p.id == id) return &p;
        return nullptr;
    }
};
static Wire::Bytes Text(std::string s) { return std::make_shared<const std::string>(std::move(s)); }
static independent::Project Road(double z, int extra = 0) {
    independent::Project p;
    auto& f = p.Create(0,false);
    f.name = "Haul road";
    for (int i = 0; i < 4+extra; ++i) f.pts.push_back({i*40.,z+(i&1)*10,5.+i*.5,0,p.nextId++});
    return p;
}
static Shared Make(int player, double z) {
    Shared s;
    s.player = player; s.site = 99; s.trim = .25; s.settings.width = 9+player;
    s.project = Road(z);
    s.project.widths[bank::RoadWidthKey(0,1,2)] = 11;
    s.project.locks = {1};
    auto& pad = s.project.Create(1,true);
    for (auto [x,y] : {std::pair{0.,100.},{30.,100.},{30.,130.},{0.,130.}}) pad.pts.push_back({x,z+y,4,0,s.project.nextId++});
    return s;
}

static void Format() {
    const auto s = Make(3,200);
    const auto text = Pack(s);
    Shared q;
    assert(!text.empty() && Unpack(text,q) && Pack(q) == text);
    assert(q.player == 3 && q.site == 99 && q.trim == .25 && q.settings.width == 12 && q.project.locks.empty());
    const auto bad = [](std::string t) { Shared x; x.player = 77; return !Unpack(t,x) && x.player == 77; };
    for (size_t n = 0; n+1 < text.size(); n += 7) assert(bad(text.substr(0,n)));
    auto with = [&](std::string a, std::string b) { auto t = text; const auto at = t.find(a); assert(at < t.size()); return t.replace(at,a.size(),b); };
    assert(bad(with("SDCREW 1 3","SDCREW 1 8")) && bad(with("SDCREW 1 3","SDCREW 1 -1")) && bad(with("SDCREW 1","SDCREW 2")));
    assert(bad(with(" 99 0.25 "," 99 nan ")) && bad(with(" 99 0.25 "," 99 -1 ")) && bad(with(" 12 "," 1e9 ")));
    assert(bad(std::string(kMaxBytes+1,'x')));
    auto big = s;
    big.project.features[1].area = kSlotSpan;
    assert(bad(Pack(big)));
    big = s;
    big.project.nextId = kIdSpan;
    assert(bad(Pack(big)));
    big = s;
    for (size_t i = 0; i <= kMaxPoints; ++i) big.project.features[0].pts.push_back({double(i%5000),500.+double(i/5000)*20,5,0,big.project.nextId++});
    assert(bad(Pack(big)));
}

static void Merged() {
    auto mine = Road(0);
    const auto own = independent::Encode(mine);
    auto view = mine;
    const auto host = Make(0,200), four = Make(3,600);
    assert(Append(view,host) && Append(view,four) && view.features.size() == 5);
    // My own road is untouched and still first.
    for (size_t i = 0; i < mine.features.size(); ++i)
        assert(view.features[i].elementId == mine.features[i].elementId && view.features[i].area == mine.features[i].area);
    assert(independent::Encode(mine) == own);
    const auto& h = view.features[1];
    const auto& f = view.features[3];
    assert(Owner(view.features[0].area) == -1 && Owner(h.area) == 0 && Owner(f.area) == 3);
    assert(view.features[0].Code() == "R01" && h.Code() == "Host:R01" && f.Code() == "P3:R01" && view.features[4].Code() == "P3:P02");
    assert(Foreign(f.elementId) && !Foreign(view.features[0].elementId));
    assert(view.widths.count(bank::RoadWidthKey(f.area,f.pts[0].id,f.pts[1].id)));
    // A road keeps its identity whoever else adds, removes or leaves.
    auto later = Road(0,3);
    later.Create(1,true).pts = {{0,-90,0,0,later.nextId++}};
    assert(Append(later,four));
    assert(later.features[2].elementId == f.elementId && later.features[2].area == f.area && later.features[2].pts[0].id == f.pts[0].id);
    // The same player number twice is refused and changes nothing.
    const auto before = independent::Encode(view);
    assert(!Append(view,four) && independent::Encode(view) == before);
}

static void SharedTaper() {
    auto host = Make(0,200);
    auto& road = host.project.features[0];
    for (auto& q : road.pts) q.z = 200;
    bank::SetLegWidth(host.project.widths,0,1,2,6.096);
    bank::SetLegWidth(host.project.widths,0,2,3,9.144);
    stake::SetTaper(road.tapers,2,3,12.192);
    Shared copy;
    assert(independent::ProjectVersion(host.project) == 16 && Unpack(Pack(host),copy));
    auto mine = Road(0);
    assert(Append(mine,copy));
    const auto& remote = mine.features[1];
    assert(mine.features[0].tapers.empty() && remote.tapers.size() == 1);
    assert(stake::LegTaper(remote.tapers,kIdSpan+2,kIdSpan+3) == 12.192);
    assert(stake::LegTaper(remote.tapers,kIdSpan+3,kIdSpan+2) == -12.192);
    auto surface = [](const auto& f, const auto& widths) {
        independent::RoadSettings opt;
        return independent::RoadSurface(independent::RoadAlignment(f,0,opt),opt,widths);
    };
    const auto shown = surface(remote,mine.widths);
    assert(shown.widths == surface(road,host.project.widths).widths);
    assert(std::abs(bank::WidthAt(shown,46.096,6) - 7.62) < 1e-8);
}

static void Exchange(uint64_t drop) {
    // 1 hosts plain Dirt Town. 2 and 4 have S&D. 3 does not.
    Network net;
    net.online = {1,2,3,4};
    net.modded = {2,4};
    net.drop = drop;
    std::map<uint64_t,Player> players;
    uint64_t now = 1000;
    auto add = [&](uint64_t id) { players.erase(id); players.emplace(id,Player{Link{net,id},{}}); };
    auto run = [&](uint64_t ms) {
        for (const auto end = now+ms; now < end; now += 16)
            for (auto& [id,p] : players) if (net.online.count(id)) { p.link.Update(); p.wire.Tick(p.link,now); }
    };
    auto has = [&](uint64_t who, uint64_t from, const Wire::Bytes& b) {
        const auto* p = players.at(who).Of(from);
        return p && p->live && p->design && *p->design == *b;
    };
    add(2); add(4);
    const auto two = Text(Pack(Make(1,0))), four = Text(std::string(400*1024,'q'));
    players.at(2).wire.Publish(two);
    players.at(4).wire.Publish(four);
    const uint64_t wait = drop ? 120000 : 3000;
    run(wait);
    assert(has(2,4,four) && has(4,2,two));
    assert(!players.at(2).Of(1)->live && !players.at(2).Of(1)->design && !players.at(4).Of(3)->design);
    if (!drop) {                                            // idle players only exchange a pulse
        const auto before = net.bytes;
        run(10000);
        assert(net.bytes-before < 4096);
    }
    // An edit replaces the design in one step. Until then the previous complete design stays.
    const auto edited = Text(std::string(300*1024,'z'));
    players.at(4).wire.Publish(edited);
    for (int i = 0; i < int(wait/16) && !has(2,4,edited); ++i) { assert(has(2,4,four)); run(16); }
    assert(has(2,4,edited));
    // Stop sharing, then share again.
    players.at(4).wire.Publish(nullptr);
    run(wait);
    assert(players.at(2).Of(4)->live && !players.at(2).Of(4)->design);
    players.at(4).wire.Publish(four);
    run(wait);
    assert(has(2,4,four));
    // A stale state packet from the old session cannot revive a disconnected player's road.
    net.inbox[2].clear();
    players.at(4).wire.Tick(players.at(4).link,now+2000);
    auto delayed = net.inbox[2];
    net.inbox[2].clear();
    net.online.erase(4);
    run(200);
    assert(!players.at(2).Of(4)->live && !players.at(2).Of(4)->design);
    net.inbox[4].clear();
    add(4);
    players.at(4).wire.Publish(edited);
    net.online.insert(4);
    if (!drop) {
        assert(!delayed.empty());
        net.inbox[2] = delayed;
        run(16);
        assert(!players.at(2).Of(4)->live && !players.at(2).Of(4)->design);
    }
    run(wait);
    assert(has(2,4,edited) && has(4,2,two));
    if (!drop) {
        net.inbox[2] = delayed;
        run(16);
        assert(has(2,4,edited));
        // The Steam route remains present while one game stops answering.
        auto& local = players.at(2);
        const auto prior = local.Of(4)->Connection();
        now += 11000;
        local.wire.Tick(local.link,now);
        assert(!local.Of(4)->live && !local.Of(4)->design && prior != local.Of(4)->Connection());
        run(wait);
        assert(has(2,4,edited) && has(4,2,two));
        local.wire.Disconnect();
        assert(!local.Of(4));
        run(wait);
        assert(has(2,4,edited) && has(4,2,two));
        // A damaged update retires the previous target until a fresh transfer succeeds.
        players.at(4).wire.Publish(four);
        bool damaged=false;
        for (int i=0; i<100 && !damaged; ++i) {
            run(16);
            for (auto& [from,msg] : net.inbox[2]) if (from==4 && msg.size()>5 && msg[4]==2) {
                msg.back() ^= 1;
                damaged=true;
                break;
            }
        }
        assert(damaged);
        for (int i=0;i<100 && local.Of(4)->design;++i) run(16);
        assert(!local.Of(4)->design);
        run(wait);
        assert(has(2,4,four));
        players.at(4).wire.Publish(edited);
        run(wait);
        assert(has(2,4,edited));
    }
    // Player 3 installs S&D and joins late with nothing to share.
    net.modded.insert(3);
    add(3);
    run(wait);
    assert(has(3,2,two) && has(3,4,edited) && players.at(2).Of(3)->live && !players.at(2).Of(3)->design);
}

static void SlowGuest() {
    Network net;
    net.online = net.modded = {1,2,3};
    Player host{Link{net,1}}, slow{Link{net,2}}, fast{Link{net,3}};
    const auto big = Text(std::string(kMaxBytes,'b'));
    host.wire.Publish(big);
    slow.wire.Publish(Text("guest"));
    auto tick = [&](Player& p, uint64_t now) { p.link.Update(); p.wire.Tick(p.link,now); };
    auto queued = [&](int id) {
        return std::count_if(net.inbox[id].begin(),net.inbox[id].end(),
            [](const auto& msg) { return msg.first==1 && msg.second.at(4)==2; });
    };
    for (uint64_t t=0;t<1000;t+=16) {
        tick(host,t); tick(fast,t);
        if (!queued(2)) tick(slow,t);
        else break;
    }
    assert(queued(2)==4);
    tick(host,64);
    assert(queued(2)==6); // reduce the next burst on a growing queue
    tick(host,200);
    assert(queued(2)==8);
    tick(host,400);
    assert(queued(2)==9); // trickle when acknowledgements take longer
    for (uint64_t t=600;t<1800;t+=16) { tick(host,t); tick(fast,t); }
    assert(queued(2)==9 && fast.Of(1)->design && *fast.Of(1)->design==*big);
    // State messages keep flowing. A stalled transfer can retry even if the entire burst was lost.
    assert(std::any_of(net.inbox[2].begin(),net.inbox[2].end(),
        [](const auto& msg) { return msg.first==1 && msg.second.at(4)==1; }));
    net.inbox[2].clear();
    for (uint64_t t=1800;t<5000;t+=16) { tick(host,t); tick(slow,t); tick(fast,t); }
    assert(slow.Of(1)->design && *slow.Of(1)->design==*big && host.Of(2)->design);
    // A replacement Steam route can appear between polls without a visible absence.
    const auto slowEpoch=host.Of(2)->Connection(), fastEpoch=host.Of(3)->Connection();
    tick(slow,6100);
    assert(!net.inbox[1].empty());
    net.routes[2]=82;
    tick(host,6110);
    assert(!host.Of(2)->live && !host.Of(2)->design && host.Of(2)->Connection()!=slowEpoch);
    assert(host.Of(3)->live && host.Of(3)->Connection()==fastEpoch);
    for (uint64_t t=6120;t<8000;t+=16) { tick(host,t); tick(slow,t); tick(fast,t); }
    assert(host.Of(2)->design && *host.Of(2)->design=="guest" && slow.Of(1)->design && *slow.Of(1)->design==*big);
}

static void PointEditExchange() {
    Network net;
    net.online = net.modded = {1,2,3};
    Player owner{Link{net,1}}, guest{Link{net,2}}, other{Link{net,3}};
    uint64_t now = 1000, from = 0;
    auto run = [&](int frames = 1) {
        for (int i = 0; i < frames; ++i, now += 16)
            for (Player* p : {&owner,&guest,&other}) {
                p->link.Update();
                p->wire.Tick(p->link,now,nullptr,nullptr,p==&owner ? 0 : p==&guest ? 1 : 2);
            }
    };
    auto source = [&]() -> Wire::Peer& { return guest.wire.peers.front(); };
    auto& wire = owner.wire;
    wire.AllowEdits(true);
    assert(!wire.AllowsEdits()); // no pre-authorizing later arrivals
    const auto original = Text(Pack(Make(0,0))), changed = Text(Pack(Make(0,12)));
    wire.Publish(original);
    run(150);
    const auto initial = source().design;
    PointEdit move{PointEdit::Move,0,1,1,7,8,9}, received;
    auto request = [&](PointEdit e) { return guest.wire.RequestEdit(guest.link,1,source().design,e); };
    auto take = [&] { return wire.TakeEdit(from,received); };
    assert(initial && !wire.AllowsEdits() && !source().Editable() && !request(move));
    assert(owner.Of(2)->Player()==1 && owner.Of(3)->Player()==2);
    const auto editor=owner.Of(2)->Connection(), observer=owner.Of(3)->Connection();
    wire.Grant(editor,true);
    run(3);
    assert(source().Editable() && !other.Of(1)->Editable());
    assert(!other.wire.RequestEdit(other.link,1,other.Of(1)->design,move));
    // A different editor's grant and withdrawal must not invalidate ours.
    assert(request(move));
    run();
    wire.Grant(observer,true);
    wire.Grant(observer,false);
    assert(take() && from==2);
    wire.DeclineEdit(owner.link,from);
    run(3);
    assert(source().Rejected() && source().Editable() && !other.Of(1)->Editable());
    assert(request(move));
    run();
    wire.Grant(editor,false);
    wire.Grant(editor,true);
    assert(!take());
    run(3);
    assert(source().Rejected() && source().Editable());
    wire.AllowEdits(true);
    run(3);
    assert(wire.AllowsEdits() && source().Editable() && !owner.Of(2)->design);
    // Five -8 cm steps in 54 ms on one unchanged snapshot. The last quiet
    // interval starts at the final tap, even for two ticks on the same frame.
    const PointEdit down{PointEdit::Height,0,1,2,0,0,9.92};
    auto step = [&](int ms) { return source().StepHeight(down,-.08,now+ms); };
    for (int ms : {0,14,25,42,54}) assert(step(ms));
    auto& steps = source().steps;
    assert(!steps.Due(now+173) && steps.Due(now+174) && std::abs(steps.target.y-9.60)<1e-9);
    auto otherPoint=down;
    ++otherPoint.point;
    assert(!source().StepHeight(otherPoint,-.08,now+54) && steps.target.point==2);
    auto up=down;
    up.y=10.08;
    for (int i=0;i<5;++i) assert(source().StepHeight(up,.08,now+54));
    assert(!steps.delta && !take());
    assert(step(55));
    wire.AllowEdits(false);
    wire.AllowEdits(true);
    run(3);
    assert(source().Editable() && !source().steps.delta && source().Rejected() && !take());
    assert(!guest.wire.RequestEdit(guest.link,1,Text(*initial),move)); // only the actual transfer
    PointEdit invalid = move;
    invalid.x = NAN;
    assert(!request(invalid));
    invalid = move; invalid.area = kSlotSpan;
    assert(!request(invalid));
    invalid = move; invalid.point = kIdSpan;
    assert(!request(invalid));
    invalid = move; invalid.element = 0;
    assert(!request(invalid));
    invalid = move; invalid.y = 1e6;
    assert(!request(invalid));
    invalid = move; invalid.kind = PointEdit::Add;
    assert(!request(invalid));
    for (auto kind : {PointEdit::Add,PointEdit::Insert,PointEdit::Height,PointEdit::Delete}) {
        auto e = move;
        e.kind = kind;
        if (kind == PointEdit::Add || kind == PointEdit::Insert) e.point = 0;
        assert(request(e));
        run();
        assert(take() && from == 2 && received.kind == kind && received.point == e.point && !take());
        wire.DeclineEdit(owner.link,from);
        run();
        assert(source().Rejected() && !source().Rejected() && source().design == initial);
    }
    // No partial or non-finite request reaches the owner, even bypassing sender validation.
    for (int fault = 0; fault < 3; ++fault) {
        assert(request(move));
        auto& msg = net.inbox[1].back().second;
        if (!fault) msg.pop_back();
        else if (fault == 1) msg += 'x';
        else { double nan = NAN; std::memcpy(msg.data()+msg.size()-sizeof nan,&nan,sizeof nan); }
        run();
        assert(!take() && source().Rejected());
    }
    // Two editors target one snapshot. Drain one, commit and republish. The
    // second request can no longer write over the first, even before Tick.
    assert(request(move));
    const auto replay = net.inbox[1].back();
    net.inbox[1].push_back(replay);
    assert(other.wire.RequestEdit(other.link,1,other.Of(1)->design,move));
    run();
    assert(take() && from == 2 && received.kind == move.kind && received.x == 7 && received.z == 8 &&
           received.y == 9 && received.area == 0 && received.element == 1 && received.point == 1);
    assert(source().design == initial);
    assert(step(0));
    wire.Publish(changed);
    assert(!take());
    run(10);
    assert(!source().steps.delta && source().Rejected());
    assert(other.wire.peers.front().Rejected() && *source().design == *changed && source().Editable());
    assert(!guest.wire.RequestEdit(guest.link,1,initial,move));
    // Same bytes after Undo are still a different revision.
    assert(request(move));
    wire.Publish(original);
    wire.Publish(changed);
    run(10);
    assert(!take() && source().Rejected() && source().Editable());
    // A replay against the same current revision is never drained twice.
    assert(request(move));
    const auto duplicate = net.inbox[1].back();
    run();
    assert(take());
    wire.DeclineEdit(owner.link,from);
    net.inbox[1].push_back(duplicate);
    run();
    assert(!take() && source().Rejected());
    // Revocation wins over queued requests, even after an immediate re-enable.
    assert(request(move));
    run();
    wire.AllowEdits(false);
    wire.AllowEdits(true);
    assert(!take());
    run();
    assert(source().Rejected() && source().Editable());
    assert(request(move));
    wire.AllowEdits(false);
    run();
    assert(!take() && source().Rejected() && !source().Editable() && !request(move));
    wire.AllowEdits(true);
    run();
    const auto before = source().design;
    wire.Publish(Text(std::string(kMaxBytes,'b')));
    run(3);
    assert(source().design == before && !source().Editable() && !request(move));
    wire.Publish(original);
    run(30);
    assert(source().Editable() && request(move));
    const auto priorSession = net.inbox[1].back();
    assert(step(0));
    net.routes[2] = 91;
    run(150);
    assert(!source().steps.delta);
    assert(!take() && !source().Editable() && wire.AllowsEdits());
    wire.Grant(editor,true); // stale menu row for the old route
    run(3);
    assert(other.wire.peers.front().Editable() && !request(move));
    wire.AllowEdits(true);
    run(3);
    assert(source().Editable());
    net.inbox[1].push_back(priorSession);
    run();
    assert(!take() && request(move));
    run();
    assert(take() && from == 2);
    net.online.erase(3);
    run(5);
    assert(wire.AllowsEdits() && source().Editable());
    wire.AllowEdits(true);
    run(3);
    assert(source().Editable());
    net.online.insert(3);
    run(150);
    assert(wire.AllowsEdits() && source().Editable() && !other.wire.peers.front().Editable());
    // Both owners can publish and receive requests in the same frame.
    const auto second = Text(Pack(Make(1,18)));
    guest.wire.Publish(second);
    wire.AllowEdits(true);
    run(150);
    assert(owner.Of(2)->design && *owner.Of(2)->design==*second && !owner.Of(2)->Editable());
    guest.wire.AllowEdits(true);
    run(3);
    PointEdit lift{PointEdit::Height,0,1,1,0,0,11};
    assert(request(move) && wire.RequestEdit(owner.link,2,owner.Of(2)->design,lift));
    run(2);
    assert(take() && from==2 && received.kind==PointEdit::Move);
    assert(guest.wire.TakeEdit(from,received) && from==1 && received.kind==PointEdit::Height && received.y==11);
    guest.wire.AllowEdits(false);
    run(3);
    assert(source().Editable() && !owner.Of(2)->Editable());
    wire.Publish({});
    run(3);
    assert(!source().Editable() && !source().design && !request(move));
    wire.Disconnect();
    assert(!wire.AllowsEdits());
}

// Undo names an earlier request. The wire accepts it only from that same live
// connection on the current revision, and answers every request exactly once.
static void HistoryExchange() {
    Network net;
    net.online = net.modded = {1,2,3};
    Player owner{Link{net,1}}, guest{Link{net,2}}, other{Link{net,3}};
    uint64_t now = 1000, from = 0;
    auto run = [&](int frames = 1) {
        for (int i = 0; i < frames; ++i, now += 16)
            for (Player* p : {&owner,&guest,&other}) { p->link.Update(); p->wire.Tick(p->link,now); }
    };
    auto source = [&]() -> Wire::Peer& { return guest.wire.peers.front(); };
    auto& wire = owner.wire;
    using Reply = Wire::Reply;
    wire.Publish(Text(Pack(Make(0,0))));
    run(150);
    assert(!source().History()); // view-only
    wire.AllowEdits(true);
    run(3);
    assert(source().History() && source().Editable() && !source().Updating());
    PointEdit move{PointEdit::Move,0,1,1,7,8,9}, got;
    uint64_t token = 0;
    auto request = [&](const PointEdit& e) { return guest.wire.RequestEdit(guest.link,1,source().design,e,&token); };
    assert(request(move));
    const auto operation = token;
    run();
    assert(wire.TakeEdit(from,got));
    const auto origin = wire.Taken(from);
    assert(origin == std::pair(owner.Of(2)->Connection(),operation));
    wire.Publish(Text(Pack(Make(0,12))));
    wire.AnswerEdit(owner.link,from,Reply::Accepted);
    assert(!wire.Taken(from).first);
    run(10);
    auto results = source().TakeResults();
    assert(results.size()==1 && results[0].token==operation && results[0].reply==Reply::Accepted &&
           results[0].version==source().Version() && source().Editable() && !source().Rejected());

    // Only a bare operation is a valid history request.
    PointEdit undo; undo.kind=PointEdit::Undo;
    assert(!undo.Valid());
    undo.operation=operation;
    assert(undo.Valid());
    for (int fault=0; fault<5; ++fault) {
        auto bad=undo;
        if (fault==0) bad.area=0;
        if (fault==1) bad.element=1;
        if (fault==2) bad.y=1;
        if (fault==3) bad.value="x";
        if (fault==4) bad.targets.push_back({0,1,0});
        assert(!bad.Valid() && !request(bad));
    }
    auto edit=move; edit.operation=operation;
    assert(!edit.Valid());
    assert(request(undo));
    const auto replay=net.inbox[1].back();
    run();
    assert(wire.TakeEdit(from,got) && from==2 && got.kind==PointEdit::Undo && got.operation==operation);
    wire.AnswerEdit(owner.link,from,Reply::NotLatest);
    net.inbox[1].push_back(replay);
    run(2);
    assert(!wire.TakeEdit(from,got)); // never applied twice
    results=source().TakeResults();
    assert(results.size()==1 && results[0].token==token && results[0].reply==Reply::NotLatest && !source().Rejected());
    for (bool extra : {false,true}) {
        assert(request(undo));
        if (extra) net.inbox[1].back().second += 'x'; else net.inbox[1].back().second.pop_back();
        run(2);
        results=source().TakeResults();
        assert(!wire.TakeEdit(from,got) && results.size()==1 && results[0].reply==Reply::Declined);
    }

    // The owner's next revision or a revoked grant beats an Undo already sent.
    assert(request(undo));
    wire.Publish(Text(Pack(Make(0,13))));
    run(10);
    assert(!wire.TakeEdit(from,got));
    results=source().TakeResults();
    assert(results.size()==1 && results[0].reply==Reply::Declined && !source().Rejected());
    assert(request(undo));
    run();
    wire.Grant(owner.Of(2)->Connection(),false);
    assert(!wire.TakeEdit(from,got));
    run(3);
    assert(source().TakeResults().size()==1 && !source().Editable() && !source().Updating() && !request(undo));
    wire.AllowEdits(true);
    run(3);
    // Two requests in one frame each get their own answer.
    assert(request(move)); const auto first=token;
    assert(request(move)); const auto second=token;
    run();
    assert(wire.TakeEdit(from,got));
    wire.DeclineEdit(owner.link,from);
    run(2);
    results=source().TakeResults();
    assert(results.size()==2 && results[0].token==second && results[1].token==first);

    // An earlier beta ignores the new messages, so it never advertises history.
    const auto live=source().Connection();
    net.routes[1]=91; // new route: nothing known about this owner yet
    auto earlier=[&](int frames) {
        for (int i=0;i<frames;++i,now+=16) {
            for (Player* p : {&owner,&other}) { p->link.Update(); p->wire.Tick(p->link,now); }
            std::erase_if(net.inbox[2],[](const auto& m){ return m.second.size()>4 && m.second[4]>=9; });
            guest.link.Update();
            guest.wire.Tick(guest.link,now);
        }
    };
    earlier(150);
    wire.AllowEdits(true);
    earlier(5);
    assert(source().Connection()!=live && source().Editable() && !source().History() && request(move) && !request(undo));
}

static void HistoryOrder() {
    using Change = History::Change;
    auto live=[](uint64_t c){ return c==7; };
    uint64_t clock=1000;
    auto waiting=[&](History& x) { x.Expire(live,clock); return x.Waiting(); };
    History h;
    h.Sent(7,100,2,true,clock);         // local step 1, then a shared edit
    assert(h.undo.back().at==2 && waiting(h));
    h.NewEdit(3);                       // my next step does not wait for the answer
    auto r=h.Settle(8,100,true,5);      // another connection cannot settle it
    assert(r.change==Change::None && waiting(h));
    r=h.Settle(7,100,true,5);
    assert(r.change==Change::Edited && r.at==2 && !waiting(h) && h.undo.back().version==5);
    h.Ask(false,101,4,clock);
    assert(waiting(h) && h.Settle(7,101,false,0).change==Change::Refused && h.undo.size()==1 && h.redo.empty());
    h.Ask(false,102,5,clock);
    assert(h.Settle(7,102,true,6).change==Change::Undone && h.undo.empty() && h.redo.back().at==5);
    h.Ask(true,103,6,clock);
    assert(h.Settle(7,103,true,7).change==Change::Redone && h.redo.empty() &&
           h.undo.back().at==6 && h.undo.back().operation==100);
    // A new edit made while Undo is in flight ends the branch it would rejoin.
    h.Ask(false,104,7,clock);
    h.NewEdit(8);
    assert(h.Settle(7,104,true,8).change==Change::Undone && h.undo.empty() && h.redo.empty());
    // A refused edit keeps Redo. An accepted one ends only what came before it.
    h.Sent(7,200,9,true,clock); h.Settle(7,200,true,9);
    h.Ask(false,201,10,clock); h.Settle(7,201,true,10);
    h.Sent(7,202,11,true,clock);
    assert(h.Settle(7,202,false,0).change==Change::EditDeclined && h.undo.empty() && h.redo.size()==1);
    h.Sent(7,203,12,true,clock);
    assert(h.Settle(7,203,true,11).change==Change::Edited && h.redo.empty() && h.undo.size()==1);
    // A lost connection leaves the entry to explain itself.
    h.Ask(false,204,13,clock);
    h.Expire([](uint64_t){ return false; },clock);
    assert(!h.Waiting() && h.undo.size()==1);
    assert(h.Settle(7,204,true,12).change==Change::None);
    // No confirmation from an earlier beta, but its refusal still removes the step.
    h={};
    h.Sent(7,300,14,false,clock);
    assert(!waiting(h) && h.undo.size()==1);
    assert(h.Settle(7,300,false,0).change==Change::EditDeclined && h.undo.empty());
}

// Unconfirmed edits and the undo limit.
struct LocalStep { uint64_t at; };
static std::vector<uint64_t> Places(const std::vector<LocalStep>& own, const std::vector<History::Entry>& sent) {
    std::vector<uint64_t> all;
    for (const auto& s : own) all.push_back(s.at);
    for (const auto& e : sent) all.push_back(e.at);
    std::sort(all.begin(),all.end());
    return all;
}
static void HistoryLimit() {
    using Change = History::Change;
    using Steps = std::vector<LocalStep>;
    using P = std::vector<uint64_t>;
    auto live=[](uint64_t c){ return c==7 || c==8; };
    auto dead=[](uint64_t){ return false; };
    // The report: limit 1, a local edit, then a refused shared edit.
    {
        History h; Steps own{{1}};
        h.Sent(7,100,2,true,1000);
        History::Trim(h.undo,own,1);
        assert(Places(own,h.undo)==P({1,2}));
        assert(h.Settle(7,100,false,0).change==Change::EditDeclined);
        History::Trim(h.undo,own,1);
        assert(Places(own,h.undo)==P({1}));
        h.Sent(7,101,3,true,1000);
        assert(h.Settle(7,101,true,5).change==Change::Edited);
        History::Trim(h.undo,own,1);            // accepted, so the limit applies now
        assert(own.empty() && h.undo.size()==1 && h.undo[0].at==3);
    }
    // Two requests cross a local edit. Answers arrive out of order.
    {
        History h; Steps own{{1},{2}};
        h.Sent(7,100,3,true,1000);
        h.Sent(8,200,4,true,1000);
        own.push_back({5}); h.NewEdit(5); own.erase(own.begin()); // the editor's own limit of 2
        History::Trim(h.undo,own,2);
        assert(Places(own,h.undo)==P({2,3,4,5}));
        assert(h.Settle(8,200,false,0).change==Change::EditDeclined);
        History::Trim(h.undo,own,2);
        assert(Places(own,h.undo)==P({2,3,5}));
        h.Settle(7,100,true,5);
        History::Trim(h.undo,own,2);
        assert(Places(own,h.undo)==P({3,5}));
    }
    // An edit still in flight is passed over. Once accepted it is the oldest and goes.
    {
        History h; Steps own{{2},{3}};
        h.Sent(7,100,1,true,1000);
        History::Trim(h.undo,own,1);
        assert(Places(own,h.undo)==P({1,3}));
        h.Settle(7,100,true,5);
        History::Trim(h.undo,own,1);
        assert(Places(own,h.undo)==P({3}));
    }
    // A confirmed step being undone keeps its entry without costing a newer local step. However
    // that ends, only the old step goes, at once. 0 refused, 1 refused late, 2 connection lost.
    for (int end=0;end<3;++end) {
        History h; Steps own;
        h.Sent(7,100,1,true,1000); h.Settle(7,100,true,5);
        h.Ask(false,101,2,1000);
        own.push_back({3}); h.NewEdit(3);
        for (int i=0;i<2;++i) History::Trim(h.undo,own,1);
        assert(Places(own,h.undo)==P({1,3}));
        auto roomy=h; auto both=own;
        History::Trim(roomy.undo,both,2);       // a higher limit takes the old step back in
        assert(roomy.Settle(7,101,false,0).change==Change::Refused && Places(both,roomy.undo)==P({1,3}));
        if (end==1) assert(h.Expire(live,1000+History::kWait) && Places(own,h.undo)==P({1,3}));
        if (end==2) h.Expire(dead,1000);
        else assert(h.Settle(7,101,false,0).change==Change::Refused);
        assert(Places(own,h.undo)==P({3}));
    }
    // A refused edit must not end the Redo of an Undo it crossed. An accepted one does.
    for (bool accepted : {false,true}) {
        History h;
        h.Sent(7,100,1,true,1000); h.Settle(7,100,true,5);
        h.Ask(false,101,2,1000);
        h.Sent(8,200,3,true,1000);
        assert(h.Settle(7,101,true,6).change==Change::Undone && h.redo.size()==1);
        h.Settle(8,200,accepted,accepted ? 9 : 0);
        assert(h.redo.size()==(accepted ? 0u : 1u) && h.undo.size()==(accepted ? 1u : 0u));
    }
    // And a refused Redo survives a refused edit made meanwhile.
    {
        History h;
        h.Sent(7,100,1,true,1000); h.Settle(7,100,true,5);
        h.Ask(false,101,2,1000); h.Settle(7,101,true,6);
        h.Ask(true,102,3,1000);
        h.Sent(8,200,4,true,1000);
        h.Settle(8,200,false,0);
        assert(h.Settle(7,102,false,0).change==Change::Refused && h.redo.size()==1);
    }
    // Earlier betas only refuse. Silence is never an acceptance, even after the timeout.
    for (const auto elapsed : {History::kWait-1,History::kWait,2*History::kWait}) {
        History h; Steps own{{1}};
        h.Sent(7,100,2,false,1000);
        assert(!h.Expire(live,1000+elapsed) && !h.Waiting());
        History::Trim(h.undo,own,1);
        assert(Places(own,h.undo)==P({1,2}));
        assert(h.Settle(7,100,false,0).change==History::Change::EditDeclined);
        assert(Places(own,h.undo)==P({1}));
    }
    {
        History h; Steps own{{1}};
        for (int i=0;i<100;++i) h.Sent(7,100+i,2+i,false,1000);
        h.Expire(live,1000+History::kWait);
        History::Trim(h.undo,own,1);
        assert(h.undo.size()==History::kOpen && h.undo.back().at==101 && own.size()==1);
    }
    // Sustained silence stops further edits to that owner only. A skip makes room again.
    {
        History h; Steps own{{1}};
        uint64_t n=2;
        while (!h.Full(7)) { assert(n<100); h.Sent(7,1000+n,n,true,1000); ++n; }
        assert(h.undo.size()==History::kOpen && !h.Full(8));
        assert(h.Expire(live,1000+History::kWait) && h.Full(7));
        History::Trim(h.undo,own,1);
        assert(own.size()==1);
        h.Skip(h.undo.back().operation);
        assert(!h.Full(7));
        h.Sent(7,5000,n++,true,1000);
        // Edits lost over many reconnects stay bounded too, newest kept.
        h.Expire(dead,1000);
        for (int i=0;i<100;++i,++n) { h.Sent(7,6000+n,n,true,1000); h.Expire(dead,1000); }
        assert(h.undo.size()==History::kOpen && h.undo.back().at==n-1 && !h.Full(7));
        History::Trim(h.undo,own,1);
        assert(own.size()==1);
    }
    puts("PASS undo limit counts accepted steps only, and silence cannot grow history without bound");
}
static void HistoryWait() {
    using Change = History::Change;
    constexpr auto wait=History::kWait;
    auto live=[](uint64_t c){ return c==7; };
    // An edit nobody answers. The wait ends at its limit, once, and nothing moves.
    History h;
    h.Sent(7,100,2,true,1000);
    assert(!h.Expire(live,500) && !h.Expire(live,1000+wait-1) && h.Waiting());
    assert(h.Expire(live,1000+wait) && !h.Waiting() && !h.Expire(live,1000+2*wait) && h.undo.size()==1);
    assert(h.Unanswered(false,0)==&h.undo[0] && h.Unanswered(false,2) && !h.Unanswered(false,3)); // a newer local step is fine
    assert(!h.Unanswered(true,0) && h.Unanswered(true,1)); // it may have ended an older Redo
    auto late=h;
    assert(late.Settle(7,100,true,5).change==Change::Edited && !late.Unanswered(false,0) && late.undo[0].version==5);
    late=h;
    assert(late.Settle(7,100,false,0).change==Change::EditDeclined && late.undo.empty());
    // Skipped. Its late reply is reported once and settles nothing else.
    late=h;
    late.Skip(100);
    late.Sent(7,101,3,true,1000+wait);
    assert(late.undo.size()==1 && late.Waiting());
    assert(late.Settle(7,100,true,5).change==Change::SkippedApplied && late.undo.size()==1 && late.undo[0].request==101);
    assert(late.Settle(7,100,true,5).change==Change::None && late.Waiting());
    // Skipped, then reconnected. The old reply belongs to nobody.
    late=h;
    late.Skip(100);
    late.Expire([](uint64_t){ return false; },1000+wait);
    assert(late.Settle(7,100,true,5).change==Change::None);

    // An Undo nobody answers, for a step known to be there.
    h={};
    h.Sent(7,100,2,true,1000); h.Settle(7,100,true,5);
    h.Ask(false,101,3,5000);
    // A repeated answer to the original edit says nothing about this Undo.
    for (bool accepted : {false,true})
        assert(h.Settle(7,100,accepted,9).change==Change::None && h.undo.size()==1 && h.undo[0].request==101 && h.undo[0].version==5);
    assert(h.Waiting() && h.Expire(live,5000+wait) && h.undo.size()==1 && h.redo.empty());
    assert(h.Settle(7,100,false,0).change==Change::None && h.undo[0].late);
    assert(h.Unanswered(false,2) && h.Unanswered(true,0) && !h.Unanswered(true,4));
    late=h;
    assert(late.Settle(7,101,true,6).change==Change::Undone && late.redo.size()==1 && !late.Unanswered(true,3));
    late=h;
    assert(late.Settle(7,101,false,0).change==Change::Refused && late.undo.size()==1 && !late.Unanswered(false,2));
    // My next step ends the branch, so Redo has nothing to explain and a late reply adds none.
    late=h;
    late.NewEdit(4);
    assert(!late.Unanswered(true,0) && !late.Unanswered(false,4) && late.Unanswered(false,2));
    assert(late.Settle(7,101,true,6).change==Change::Undone && late.undo.empty() && late.redo.empty());

    // A Redo nobody answers may have put its step back on top of older ones.
    h.Settle(7,101,true,6);
    h.Ask(true,102,5,20000);
    assert(h.Expire(live,20000+wait) && h.Unanswered(false,1) && h.Unanswered(true,0) && !h.Unanswered(false,6));
    // A new local edit ends Redo but the outstanding Redo is still on its stack.
    // Never let another press send it again or replace the token for the late answer.
    late=h;
    late.NewEdit(6);
    assert(late.Unanswered(true,late.redo.back().at)==&late.redo.back());
    assert(!late.Unanswered(false,6));
    assert(late.Settle(7,102,true,7).change==Change::Redone && late.redo.empty() && late.undo[0].at==5);
    late=h;
    late.NewEdit(6);
    assert(late.Settle(7,102,false,0).change==Change::Refused && late.redo.empty());
    late=h;
    assert(late.Settle(7,102,true,7).change==Change::Redone && late.redo.empty() && late.undo[0].at==5);
    // A rejoin while it is open: the entry stays to explain itself and the old reply is ignored.
    late=h;
    late.Expire([](uint64_t){ return false; },20000+wait);
    assert(!late.Waiting() && !late.Unanswered(true,0) && late.redo.size()==1);
    assert(late.Settle(7,102,true,7).change==Change::None && late.redo.size()==1);
    puts("PASS bounded waits, late and repeated replies, skips, reconnects and crossed steps");
}

static void SeatExchange() {
    Network net;
    net.online=net.modded={1,2};
    Player a{Link{net,1}},b{Link{net,2}};
    a.link.Update(); b.link.Update();
    driver_seats::Report host{99,0,driver_seats::Identify(4,"dozer_2")},guest{99,1,{}};
    auto tick=[&](uint64_t t,bool h=true,bool g=true) {
        a.wire.Tick(a.link,t,h ? &host : nullptr);
        b.wire.Tick(b.link,t,g ? &guest : nullptr);
    };
    for (int t=100;t<2000;t+=20) tick(t,false,true);
    assert(a.Of(2)->live && !a.Of(2)->Seat(2000) && !b.Of(1)->Seat(2000));
    for (int t=2000;t<4000;t+=20) tick(t);
    const auto* seen=b.Of(1)->Seat(4000);
    assert(seen && seen->player==0 && seen->machine==host.machine && !b.Of(1)->design);
    assert(a.Of(2)->Seat(4000) && !a.Of(2)->Seat(4000)->machine.Valid());
    // On foot, swap, then suppress stale replies even though the wire stays live.
    guest.machine=host.machine; host.machine={};
    for (int t=4000;t<5000;t+=20) tick(t);
    assert(!b.Of(1)->Seat(5000)->machine.Valid() && a.Of(2)->Seat(5000)->machine==guest.machine);
    for (int t=5000;t<7000;t+=20) tick(t,true,false);
    assert(!a.Of(2)->Seat(7000) && !b.Of(1)->Seat(7000) && a.Of(2)->live);
    guest.site=88;
    for (int t=7000;t<9000;t+=20) tick(t);
    assert(!a.Of(2)->Seat(9000) && !b.Of(1)->Seat(9000));
    guest.site=99;
    for (int t=9000;t<11000;t+=20) tick(t);
    assert(a.Of(2)->Seat(11000));
    std::string delayed;
    for (int t=11000;t<12000 && delayed.empty();t+=20) {
        tick(t);
        for (auto& [from,msg]:net.inbox[1]) if (msg.at(4)==4) delayed=msg;
    }
    assert(!delayed.empty());
    a.wire.Tick(a.link,14000,&host);
    assert(!a.Of(2)->Seat(14000));
    net.routes[2]=82;
    net.inbox[1].push_back({2,delayed});
    tick(14020);
    assert(!a.Of(2)->Seat(14020));
    for (int t=14040;t<16000;t+=20) tick(t);
    assert(a.Of(2)->Seat(16000));
    a.wire.ClearSeats();
    assert(!a.Of(2)->Seat(16000) && a.Of(2)->live);
}

static void Hostile() {
    Network net;
    net.online = {2,4};
    net.modded = {2,4};
    Player a{Link{net,2},{}};
    const auto mine = Text("mine");
    a.wire.Publish(mine);
    uint32_t seed = 7;
    for (int i = 0; i < 20000; ++i) {
        std::string b = i & 1 ? "SDP1" : "";
        if (i & 1) b += char(1+(i>>1&1));
        for (int n = int((seed = seed*1664525+1013904223) >> 25); n-- > 0;) b += char((seed = seed*1664525+1013904223) >> 24);
        net.inbox[2].push_back({i%3 ? 4u : 9u,b});
        a.link.Update();
        a.wire.Tick(a.link,1000+i);
    }
    assert(a.wire.peers.size() == 1 && !a.Of(9) && !a.Of(4)->design);
    // Different accounts coming and going never fill the list for good.
    for (uint64_t id = 100; id < 130; ++id) {
        net.online = {2,id};
        a.link.Update();
        a.wire.Tick(a.link,30000+id);
        assert(a.Of(id) && a.wire.peers.size() < size_t(kPlayers));
    }
}

static void PairedCheck() {
    using namespace paired;
    for (U bake:{0,1}) for (U skew:{0,250,800}) {
        Pair h,g;
        h.me={1,2,0,bake,13};
        g.me={1,2,3,bake,17};
        h.me.mine=g.me.seen=71;
        g.me.mine=h.me.seen=72;
        for (U t=10000;t<60000 && (h.me.phase!=Finish || g.me.phase!=Finish);t+=100) {
            auto host=h.me, guest=g.me;
            host.stamp=t; guest.stamp=t+skew;
            h.Read(guest,t,t);
            if (host.echo) g.Read(host,t+skew,t);
            for (auto* p:{&h,&g}) {
                p->me.check=1;
                if (p->me.phase!=Finish && p->Tick(t+(p==&g?skew:0),t)) {
                    assert(p->Match() || p->other.phase==p->Next());
                    p->Advance();
                }
                if (p->error) fprintf(stderr,"phase %llu, bake %llu, skew %llu: %s\n",p->me.phase,bake,skew,p->error);
                assert(!p->error);
            }
        }
        assert(h.me.phase==Finish && g.me.phase==Finish);
    }
    Packet msg{1,2,1,1,13,17,10000},copy;
    assert(copy.Decode(msg.Encode()) && copy.token==13 && !copy.Decode(msg.Encode()+"x"));
    Pair p; p.me={1,2,0,0,17};
    p.Read(msg,10000,10000);
    assert(p.error && !p.Tick(10001,10001)); // local consent required
    p.error=nullptr; msg.bake=0;
    msg.echo=99; p.Read(msg,10000,10000); assert(!p.heard);
    msg.echo=17; msg.site=9; p.Read(msg,10000,10000); assert(!p.heard);
    msg.site=2; p.Read(msg,10000,10000); assert(p.heard);
    assert(!p.Tick(10000,10000) && !p.me.due); // unknown copies
    assert(!p.Tick(13000,13000) && p.error);
}

// One shared element becomes an independent one with fresh IDs. Its shape survives different defaults or the copy is refused.
static void Adopting() {
    using independent::AppendProject;
    auto s = Make(2,200);
    s.project.locks.clear();                       // as received
    auto& road = s.project.features[0];
    road.crown = 2; road.rough = true; road.displayColour = 3;
    road.pts[1].r = 12; road.pts[2].b = 4; road.pts[2].grade = 5;
    stake::SetFall(road.falls,2,3,{stake::FallMode::Left,3});
    stake::SetTaper(road.tapers,2,3,7);
    bank::SetLegWidth(s.project.widths,0,2,3,bank::Sides(3,6));
    assert(independent::Validate(s.project));
    const auto source = Pack(s);
    auto mine = Road(0);                           // my slot 0 and IDs 1..4 are taken
    mine.nextId = 50; mine.nextElementId = 9;
    const auto before = mine.features[0];
    std::string error;
    independent::Project one;
    assert(CopyElement(s,1,1,s.settings,s.trim,one) == Adopt::Ok && one.features.size() == 1);
    assert(AppendProject(mine,one,error) && mine.features.size() == 2);
    const auto& f = mine.features[1];
    assert(f.elementId == 9 && f.area == 1 && mine.nextElementId == 10 && mine.nextId == 54);
    assert(f.name == "Haul road" && f.crown == 2 && f.rough && f.displayColour == 3 && f.pts.size() == 4);
    for (size_t i = 0; i < 4; ++i) {
        const auto &a = road.pts[i], &b = f.pts[i];
        assert(b.id == 50+i && a.x == b.x && a.z == b.z && a.y == b.y && a.r == b.r && a.b == b.b && a.grade == b.grade);
    }
    assert((stake::LegFall(f.falls,51,52) == stake::Fall{stake::FallMode::Left,3}) && stake::LegTaper(f.tapers,51,52) == 7);
    assert(bank::LegSides(mine.widths,1,51,52,0) == bank::Sides(3,6) && bank::LegWidth(mine.widths,1,50,51,0) == 11);
    assert(mine.features[0].elementId == before.elementId && mine.features[0].pts[0].id == before.pts[0].id);
    assert(Pack(s) == source);

    // Another player's defaults become the copy's own values. The finished surface is the same.
    auto other = s.settings;
    other.width = 5; other.radius = 31; other.bankPct = 6; other.gradeRadius = 11;
    independent::Project pinned;
    assert(CopyElement(s,1,7,other,s.trim,pinned) == Adopt::Ok && pinned.features[0].area == 7);
    const auto fit = [](const independent::Project& p, const independent::RoadSettings& o) {
        return independent::RoadSurface(independent::RoadAlignment(p.features[0],0,o),o,p.widths);
    };
    assert(SameFit(fit(s.project,s.settings),fit(pinned,other)) && !SameFit(fit(s.project,s.settings),fit(s.project,other)));
    assert(bank::LegWidth(pinned.widths,7,0,0,0) == s.settings.width && pinned.features[0].pts[1].r == 12);
    // Automatic bank from a design speed, where its run-in cannot be kept per element.
    auto fast = s;
    fast.settings.speed = 60; fast.settings.runoff = 0;
    assert(CopyElement(fast,1,1,fast.settings,s.trim,one) == Adopt::Ok && one.features[0].pts[1].b < 0);
    other = fast.settings; other.onTan = .2;
    one = {};
    assert(CopyElement(fast,1,1,other,s.trim,one) == Adopt::Settings && one.features.empty());
    // A straight road has no run-in, so the same difference does not matter.
    auto straight = fast;
    straight.project = {};
    auto& line = straight.project.Create(0,false);
    line.pts = {{0,0,1,0,1},{50,0,2,0,2}};
    straight.project.nextId = 3;
    assert(CopyElement(straight,1,0,other,s.trim,one) == Adopt::Ok && one.widths.empty());

    // Pads keep their points and outline. A different edge limit matters only when it trims something.
    s.trim = 0;
    assert(CopyElement(s,2,4,s.settings,1000,one) == Adopt::Ok && one.features[0].pad && one.features[0].pts.size() == 4);
    {
        auto wide = s;                            // a square beside a far point: only the long triangle is trimmed
        wide.project.features[1].pts.push_back({200,wide.project.features[1].pts[0].z+15,4,0,wide.project.nextId++});
        assert(CopyElement(wide,2,4,s.settings,0,one) == Adopt::Ok);
        one = {};
        assert(CopyElement(wide,2,4,s.settings,50,one) == Adopt::PadLimit && one.features.empty());
    }

    // Refused whole: missing, visibly locked, or joined to something else. Unrelated joins do not matter.
    assert(CopyElement(s,77,1,s.settings,0,one) == Adopt::Gone);
    s.project.locks = {1};
    assert(CopyElement(s,1,1,s.settings,0,one) == Adopt::Locked && CopyElement(s,2,1,s.settings,0,one) == Adopt::Ok);
    s.project.locks.clear();
    auto& branch = s.project.Create(2,false);
    const auto at = s.project.features[0].pts[1];
    const auto tip = s.project.nextId;
    branch.pts = {{at.x,at.z,at.y,0,tip},{at.x+5,at.z+40,at.y,0,tip+1}};
    s.project.nextId += 2;
    s.project.forks.push_back({at.id,tip});
    assert(independent::Validate(s.project));
    assert(CopyElement(s,1,1,s.settings,0,one) == Adopt::Joined && CopyElement(s,3,1,s.settings,0,one) == Adopt::Joined);
    assert(CopyElement(s,2,1,s.settings,0,one) == Adopt::Ok && one.forks.empty());
    s.project.forks.clear();
    const auto corner = s.project.features[1].pts[0];
    s.project.features[2].pts[0] = {corner.x,corner.z,corner.y,0,tip};
    s.project.pads.push_back({tip,2});
    assert(independent::Validate(s.project));
    assert(CopyElement(s,2,1,s.settings,0,one) == Adopt::Joined && CopyElement(s,3,1,s.settings,0,one) == Adopt::Joined);
    assert(CopyElement(s,1,1,s.settings,0,one) == Adopt::Ok);
}

int main() {
    PairedCheck();
    Format();
    Merged();
    Adopting();
    SharedTaper();
    Exchange(0);
    Exchange(7);
    SlowGuest();
    PointEditExchange();
    HistoryExchange();
    HistoryOrder();
    HistoryLimit();
    HistoryWait();
    SeatExchange();
    Hostile();
    puts("Shared S&D points checks passed");
}
