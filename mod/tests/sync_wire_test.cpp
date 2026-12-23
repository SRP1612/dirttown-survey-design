#include "../src/sync_wire.h"
#include <cassert>
#include <deque>
#include <iostream>

namespace {
using namespace syncwire;
using Bytes = std::shared_ptr<const std::string>;
Bytes blob(size_t n, char c) { return std::make_shared<const std::string>(n,c); }

struct Network {
    struct Message { uint64_t from, to; std::string data; };
    struct Link {
        uint64_t self = 0, host = 1, lobby = 42;
        std::vector<uint64_t> peers;
        Network* net = nullptr;
        std::deque<Message> queue;
        bool Send(uint64_t to, const std::string& data) {
            assert(std::find(peers.begin(),peers.end(),to) != peers.end());
            assert(self == host || to == host);
            if (net->refuse) return false;
            net->sent.push_back({self,to,data});
            if (!net->drop) net->links[to].queue.push_back({self,to,data});
            return true;
        }
        bool Receive(uint64_t& from,std::string& data) {
            if (queue.empty()) return false;
            from = queue.front().from;
            data = std::move(queue.front().data);
            queue.pop_front();
            return true;
        }
    };
    Link links[9];
    Wire wires[9];
    uint64_t now = 0;
    bool drop = false, refuse = false;
    std::vector<Message> sent;
    explicit Network(unsigned guests = 1) {
        for (unsigned i=1; i<=8; ++i) {
            links[i].net = this;
            links[i].self = i;
            if (i>1 && i<=guests+1) join(i);
        }
    }
    void join(unsigned i) {
        links[i].peers = {1};
        links[1].peers.push_back(i);
    }
    void step(unsigned frames = 1, unsigned interval = 16) {
        for (unsigned n=0; n<frames; ++n) {
            now += interval;
            sent.clear();
            for (int i=1; i<=8; ++i) wires[i].Tick(links[i],now);
        }
    }
};

void live() {
    Network n(6);
    Wire& host = n.wires[1];
    const auto initialDesign = blob(128,'D'), grid = blob(2*1024*1024+100,'S');
    host.Publish(initialDesign,grid,"Blue = 4");
    n.step(5);
    for (int i=2; i<=7; ++i) {
        assert(n.wires[i].connected && n.wires[i].rules == "Blue = 4");
        assert(n.wires[i].design && *n.wires[i].design == *initialDesign && !n.wires[i].survey);
    }
    n.join(8); // late join during survey
    n.step(5);
    assert(n.wires[8].design && !n.wires[8].survey);
    const auto before = n.wires[2].design;
    host.Publish(blob(128,'D'),grid,"Blue = 7");
    n.step(3);
    assert(n.wires[2].design == before && n.wires[2].rules == "Blue = 7");
    host.Publish({},grid,"Blue = 7");
    n.step(2);
    assert(!n.wires[2].design && n.wires[2].revision != 0);
    const auto update = blob(512*1024,'X');
    host.Publish(update,grid,"Blue = 7");
    size_t total = 0;
    for (int i=0;i<630;++i) {
        n.step();
        size_t burst = 0;
        for (const auto& m : n.sent) if (m.from == 1) burst += m.data.size();
        assert(burst <= 132*1024);
        total += burst;
        if (i == 150) for (int p=2;p<=8;++p) {
            assert(n.wires[p].design && *n.wires[p].design == *update);
            assert(!n.wires[p].survey);
        }
    }
    // A complete design and one grid per guest, no resends of the whole survey.
    assert(total < 19*1024*1024);
    for (int p=2;p<=8;++p) {
        const auto& guest = n.wires[p];
        assert(guest.rules == "Blue = 7" && guest.survey && *guest.survey == *grid);
        assert(guest.connected && guest.revision == host.revision && guest.surveyRevision == 1);
    }
    const auto cached = n.wires[2].survey;
    host.Publish(initialDesign,grid,{});
    n.step(3);
    assert(n.wires[2].survey == cached && n.wires[2].rules.empty());
    host.Publish({},{},"Cyan = everyone");
    n.step(3);
    assert(!n.wires[2].survey && !n.wires[2].design && n.wires[2].rules == "Cyan = everyone");
}

void reconnect() {
    Network n;
    auto& host = n.wires[1]; auto& guest = n.wires[2];
    host.Publish(blob(20,'A'),{},"A");
    n.step(3);
    assert(guest.connected && guest.design);
    const auto original = n.sent;
    const auto old = guest.epoch;
    guest.Reset();
    for (auto& m : original) n.links[m.to].queue.push_back(m);
    n.step();
    assert(!guest.design && !guest.connected);
    n.step(4);
    assert(guest.design && guest.epoch == old);
    host.Reset();
    host.Publish(blob(30,'B'),{},"B");
    n.step(80);
    assert(guest.design && guest.design->size() == 30 && guest.epoch != old);
    assert(guest.rules == "B");
    n.drop = true;
    n.step(10,1000);
    assert(!guest.design && !guest.connected && !host.connected && guest.rules.empty());
    n.drop = false;
    n.step(8,250);
    assert(guest.connected && guest.rules == "B");
    n.links[2].peers.clear();
    n.step();
    assert(!guest.design && !guest.connected);
    n.links[2].peers = {1};
    n.step(5);
    assert(guest.connected && guest.design);
    n.links[2].lobby++;
    n.step();
    assert(!guest.design && !guest.connected);
}

void invalidAndBackpressure() {
    Network n;
    auto& host = n.wires[1]; auto& guest = n.wires[2];
    host.Publish(blob(64,'a'),{}, "ok");
    n.step(2);
    n.refuse = true;
    n.step(2);
    assert(!guest.design);
    n.refuse = false;
    n.step();
    assert(guest.design);
    Network::Message prior{};
    for (const auto& m : n.sent) if (m.from == 1 && m.data.size()>100) prior=m;
    assert(!prior.data.empty());
    host.Publish(blob(200,'b'),{}, "new");
    n.step(2);
    const auto current = guest.design;
    assert(current && current->size() == 200);
    // Corrupt a new manifest before any data reaches the guest. A huge
    // announced size, an invalid stream, or a mismatched sender must not
    // even invalidate the previous complete design.
    host.Publish(blob(700,'c'),{}, "new");
    n.wires[1].Tick(n.links[1],n.now+1);
    auto& queue = n.links[2].queue;
    assert(!queue.empty());
    auto next = queue.back();
    queue.clear();
    assert(next.data.size() == 62+700);
    auto malformed = next;
    malformed.data.replace(41,4,4,char(-1)); // Design size
    queue.push_back(malformed);
    malformed = next;
    malformed.data[57] = char(99); // data stream
    queue.push_back(malformed);
    malformed = next;
    malformed.from = 3;
    queue.push_back(malformed);
    guest.Tick(n.links[2],n.now+2);
    assert(current == guest.design);
    // Replay of an older revision and truncated messages.
    n.links[2].queue.push_back(prior);
    for (size_t i=0;i<prior.data.size();++i) n.links[2].queue.push_back({1,2,prior.data.substr(0,i)});
    n.step(8);
    assert(current == guest.design && guest.rules == "new");

    host.Publish(blob(512*1024+1,'!'),{},std::string(8193,'!'));
    n.step();
    assert(!guest.design && guest.rules.empty());
    host.Publish(blob(512*1024,'V'),{}, "valid");
    n.drop = true;
    n.step(2);
    n.drop = false;
    n.step(280);
    assert(guest.design && guest.design->size() == 512*1024 && guest.rules == "valid");
}

void queuedRevision() {
    Network n;
    auto& host=n.wires[1];
    auto& guest=n.wires[2];
    host.Publish(blob(20,'A'),{},"old");
    n.step(5);
    assert(guest.GuestReady() && guest.design && guest.rules=="old");
    // Queue a full batch of host heartbeats, then an edit. The receive
    // budget must not turn the last old heartbeat into a current view.
    constexpr size_t full=Wire::guestBatch;
    auto& q=n.links[2].queue;
    n.now+=1000;
    host.Tick(n.links[1],n.now);
    assert(q.size()==1);
    const auto heartbeat=q.front();
    q.assign(full,heartbeat);
    host.Publish(blob(30,'B'),{},"new");
    n.step();
    assert(guest.connected && !guest.GuestReady() && !q.empty());
    n.step();
    assert(guest.GuestReady() && guest.design && *guest.design==std::string(30,'B') && guest.rules=="new");

    // An exactly full batch delays presentation by one poll even with no edit.
    n.step(2);
    n.now+=1000;
    host.Tick(n.links[1],n.now);
    assert(q.size()==1);
    const auto latest=q.front();
    q.assign(full,latest);
    guest.Tick(n.links[2],n.now);
    assert(!guest.GuestReady() && q.empty());
    n.step();
    assert(guest.GuestReady() && guest.rules=="new");

    // A backlog from an ordinary hitch is read in one tick. The view stays
    // up, and an edit at the end of the queue replaces it without a gap.
    n.step(2);
    n.now+=1000;
    host.Tick(n.links[1],n.now);
    assert(q.size()==1);
    const auto hitch=q.front();
    q.assign(100,hitch);
    guest.Tick(n.links[2],n.now);
    assert(guest.GuestReady() && q.empty());
    q.assign(100,hitch);
    host.Publish(blob(40,'C'),{},"newer");
    n.step();
    assert(guest.GuestReady() && *guest.design==std::string(40,'C') && guest.rules=="newer");
}
void delayedSurvey() {
    Network n;
    Wire& host = n.wires[1]; Wire& guest = n.wires[2];
    const auto first = blob(1024*1024,'1'), second = blob(1024*1024,'2');
    host.Publish(blob(120,'d'),first,"on");
    // Queue eight 16ms ticks in each direction for a 256ms round trip.
    std::array<std::vector<Network::Message>,8> flight;
    n.drop = true; // Feed the recorded packets back after the simulated latency.
    for (int i=0; i<240; ++i) {
        if (i == 35) {
            assert(guest.design && !guest.survey && guest.surveyRevision == 1);
            host.Publish(blob(40,'e'),second,"off");
        }
        auto& batch = flight[i%8];
        for (const auto& msg : batch) n.links[msg.to].queue.push_back(msg);
        n.step();
        batch = std::move(n.sent);
        assert(!guest.survey || *guest.survey == *second);
    }
    assert(guest.survey && guest.design && guest.design->size() == 40 && guest.rules == "off");
}

void silentPeers() {
    Network n;
    n.links[1].peers.push_back(3); // non-S&D player
    n.links[1].queue.push_back({4,1,"SDA1\x01" "aaaaaaaa"}); // not a member
    n.wires[1].Publish(blob(100,'x'),{}, "on");
    for (int i=0;i<150;++i) {
        n.step();
        for (const auto& m : n.sent) assert(m.to != 3 && m.to != 4);
    }
}
}
int main() {
    live();
    reconnect();
    invalidAndBackpressure();
    queuedRevision();
    delayedSurvey();
    silentPeers();
    std::cout << "Auto-sync wire tests passed\n";
}
