#include "../src/crew_lab.h"
#include "../src/crew_lab_vanilla.h"
#include <cassert>
#include <iostream>

namespace {
using Bytes = std::shared_ptr<const std::string>;
struct Crew {
    crewlab::Lab lab;
    crewlab::Controls control;
    design_sync::Snapshot road{"12345678", 11, 22, 1};
    owners::Table rules;
    Bytes design, survey;
    uint64_t now = 0;

    Crew() {
        road.geometry = 33;
        road.view.bank = 4.5;
        eg::Grid grid{0,0,1,512,512,std::vector<float>(512 * 512, 11)};
        road.ground = design_sync::GroundId(grid);
        survey = std::make_shared<const std::string>(design_sync::Attachment(road, &grid));
        Publish();
        rules.on = true;
        rules.mask[0] = 1u << 1;
    }
    void Publish() { design = std::make_shared<const std::string>(design_sync::Encode(road)); }
    void Step(int frames = 1) {
        while (frames-- > 0) lab.Tick(now += 16, control, design, survey, rules);
    }
};

void Rehearse() {
    Crew c;
    const auto& guests = c.lab.guests;
    auto& cfg = c.control.config;
    cfg[0].join = true;
    cfg[1] = {true, false, 120};
    c.Step(10);
    assert(guests[0].ready && guests[0].design.revision == 1 && !guests[0].hasSurvey);
    assert(!guests[1].connected && !guests[2].receivedBytes);
    c.Step(240);
    assert(guests[0].hasSurvey && guests[1].hasSurvey);
    assert(owners::Allowed(guests[0].rules, 0, 1) && !owners::Allowed(guests[1].rules, 0, 2));
    const auto bytes = guests[0].receivedBytes;
    cfg[0].paused = true;
    cfg[2].join = true;
    c.road.revision = 2;
    c.road.view.width = 8.25;
    c.rules.mask[0] = 1u << 3;
    c.Publish(); // the shared survey still has revision 1
    c.Step(180);
    assert(!guests[0].ready && !guests[0].connected && guests[0].status == "Paused");
    assert(guests[0].design.revision == 1 && guests[0].receivedBytes == bytes);
    assert(guests[1].hasSurvey && guests[1].design.revision == 2);
    assert(guests[2].hasSurvey && guests[2].rules == c.rules);
    cfg[0].paused = false;
    cfg[1].join = false;
    c.Step();
    assert(!guests[0].ready && !guests[0].design.revision && !guests[0].hasRules);
    assert(!guests[1].connected && !guests[1].receivedBytes && !guests[1].hasSurvey);
    cfg[1].join = true;
    c.Step(240);
    for (const auto& g : guests) {
        assert(g.connected && g.ready && g.hasRules && g.hasSurvey && g.rules == c.rules);
        assert(g.design.width == 8.25 && g.design.bank == 4.5 && g.design.revision == 2);
        assert(g.design.layout == 22 && g.design.geometry == 33 && g.design.code == c.road.code);
        assert(g.receivedBytes > c.survey->size());
    }
    c.rules.on = false;
    c.Step(20);
    for (const auto& g : guests) assert(g.hasRules && !g.rules.on);
    c.design.reset();
    c.Step(30);
    for (const auto& g : guests) assert(!g.ready && !g.design.revision && !g.hasSurvey);
    c.lab.Reset();
    for (const auto& g : guests) assert(!g.connected && !g.hasRules && !g.receivedBytes);
}

void LatencyAndIsolation() {
    Crew c;
    auto& cfg = c.control.config;
    cfg[0] = cfg[1] = {true, false, 0};
    const auto& a = c.lab.guests[0];
    const auto& b = c.lab.guests[1];
    c.Step(10);
    cfg[0].latencyMs = 2000;
    c.road.ground = 0;
    c.survey.reset();
    // Rapid publications fill the slow route. The fast route keeps updating.
    for (int n = 2; n <= 100; ++n) {
        c.road.revision = n;
        c.Publish();
        c.Step();
    }
    assert(a.design.revision == 1 && b.design.revision == 100);
    cfg[0].latencyMs = 0;
    c.Step(10);
    assert(a.design.revision == 1); // no overtaking even after reducing delay
    c.Step(160);
    assert(a.ready && a.design.revision == 100 && !a.hasSurvey);
    c.design = std::make_shared<const std::string>("invalid");
    c.Step(10);
    assert(!a.ready && !a.design.revision && a.status == "Invalid design");
}

void VanillaTrials() {
    using V = crewlab::Vanilla;
    V v;
    v.Sample();
    assert(v.target.size() == 38 && !v.Shared());
    for (int delay : {0,50,300,1000}) {
        for (int scenario = V::Normal; scenario <= V::Race; ++scenario) {
            v.ResetRun();
            v.scenario = scenario;
            v.peers[0].delay = delay;
            v.peers[1].delay = 0;
            v.peers[2].delay = delay * 2;
            v.Submit(false);
            if (scenario == V::Full) {
                assert(!v.started && !v.sent && v.Settled() && !v.message.empty() && !v.CanRetry());
                continue;
            }
            if (scenario != V::Private) {
                assert(v.requests.size() == 1 && v.requests.front().action == V::Plant);
                if (delay) {
                    v.Tick(v.now+delay);
                    assert(v.sent == 1 && v.confirmed.empty() && !v.host.pad);
                    assert(!v.host.stakes.empty() && v.peers[0].view.stakes.empty());
                }
            }
            v.Tick(v.now);
            if (!v.Settled()) {
                const auto queued = v.requests.size();
                v.Submit(false);
                v.Submit(true);
                v.Adjust();
                assert(v.requests.size() == queued && !v.Shared());
            }
            v.Tick(v.now + 100000);
            assert(v.Settled() && v.Shared() == (scenario == V::Normal));
            assert(v.refused == unsigned(scenario == V::RefuseStake || scenario == V::RefuseMode));
            if (scenario == V::Private) {
                v.Adjust();
                v.Submit(true);
                assert(!v.CanAdjust() && !v.CanRetry() && v.host.stakes.empty() && v.requests.empty());
                continue;
            }
            if (scenario == V::Intrusion || scenario == V::Race) {
                const unsigned expected = scenario == V::Race ? 1 : 3;
                assert(v.conflict && v.sent == expected && v.confirmed.size() == expected-1);
                assert(v.peers[0].conflict && (v.peers[1].conflict == (scenario == V::Race)));
                assert(v.host.stakes.size() == expected+1 && !v.host.pad && !v.Shared());
                auto merged = v.host;
                v.Submit(true);
                v.Adjust();
                v.Tick(v.now+10000);
                assert(v.host == merged && !v.CanRetry() && !v.CanAdjust() && v.sent == expected);
                continue;
            }
            const auto count = scenario == V::Interrupted ? 1u : scenario == V::RefuseStake ? 37u : 38u;
            assert(v.host.stakes.size() == count);
            assert(v.host.pad == (scenario == V::Normal || scenario == V::Missed));
            assert(v.peers[0].view == v.host && v.peers[1].view == v.host);
            assert(v.peers[2].view.stakes.empty() == (scenario == V::Missed));
            auto original = v.host;
            v.Adjust();
            v.Tick(v.now + 4000);
            assert(v.Raised() && !v.Shared() && v.host.stakes.size() == count);
            assert(v.host.stakes[0].steps == original.stakes[0].steps+1 && !v.CanRetry());
            for (const auto& p : v.peers) assert(p.view == v.host);
            v.Adjust();
            v.Tick(v.now + 4000);
            assert(v.host.stakes == original.stakes && v.host.pad == original.pad);
            assert(v.Shared() == (scenario == V::Normal || scenario == V::Missed));
            if (!v.Shared()) {
                assert(v.CanRetry());
                v.Submit(true);
                assert(v.requests.size() == 1 && v.requests.front().index == count);
                v.Tick(v.now + 100000);
                assert(v.Shared() && !v.CanRetry());
                assert(std::equal(original.stakes.begin(), original.stakes.end(), v.host.stakes.begin()));
            }
        }
    }
    v.ResetRun();
    v.scenario = V::Normal;
    v.occupied = 255;
    v.Submit(false);
    assert(!v.started && !v.sent && v.host.stakes.empty());
    v.occupied = 127;
    v.Submit(false);
    assert(v.destination == 7);
    v.Tick(v.now+1200);
    assert(!v.peers[2].pending.empty() && !v.host.stakes.empty());
    v.Connect(2,false);
    v.Connect(0,false);
    v.Tick(v.now+5000);
    assert(v.host.stakes.size() == 1 && !v.Shared() && !v.CanAdjust());
    assert(v.peers[2].pending.empty() && v.peers[2].view.stakes.empty());
    v.Connect(2,true);
    v.Connect(0,true);
    v.Tick(v.now+1000);
    assert(!v.Shared() && v.peers[0].view == v.host);
    v.Tick(v.now+1000);
    assert(v.CanRetry() && v.confirmed.size() == 1);
    v.Submit(true);
    v.Tick(v.now+100000);
    assert(v.Shared());
    auto wrong = v.host;
    ++wrong.stakes.back().id;
    assert(!v.Matches(wrong));
    wrong = v.host;
    wrong.stakes[1].z += 1;
    assert(!v.Matches(wrong));
    v.Adjust();
    v.Tick(v.now+1000);
    assert(!v.Settled());
    v.ResetRun();
    v.Tick(v.now+10000);
    assert(v.Settled() && !v.started && !v.host.revision);
    for (const auto& peer : v.peers) assert(peer.online && !peer.view.revision);
    v.Load({},6,"No road");
    v.Submit(false);
    assert(!v.started && !v.message.empty() && v.target.empty());
    std::cout << "Vanilla host: 36 trials, recovery, conflicts, reconnect and reset passed.\n";
}

void StakeRequests() {
    using H=crewlab::EditHost;
    H h;
    h.peers[0].delay=100;
    h.peers[1].delay=0;
    h.peers[2].drop=true;
    H::Request plant{H::Plant,7,0,10,10,10};
    assert(h.RequestFromDesigner(plant) && !h.RequestFromDesigner(plant));
    h.Tick(99);
    assert(h.site[7].points.empty());
    h.Tick(100);
    assert(h.accepted==1 && h.peers[1].view==h.site && h.peers[0].view!=h.site);
    H::Request raise{H::Height,7,1};
    raise.steps=-2;
    h.peers[0].delay=0;
    assert(h.RequestFromDesigner(raise));
    h.Tick(101);
    assert(h.peers[0].view[7].points.empty()); // cannot overtake the first reply
    h.Tick(200);
    assert(h.Settled() && !h.Shared() && h.peers[0].view==h.site);
    assert(h.site[7].points[0].mark==9.96f);
    h.peers[2].drop=false;
    h.Connect(2,true);
    h.Tick(300);
    assert(h.Shared());
    h.denied=1u<<7;
    assert(h.RequestFromDesigner({H::Pull,7,1}));
    h.Tick(301);
    assert(h.refused==1 && h.Shared() && h.site[7].points.size()==1);
    assert(!h.Apply({H::Plant,1,0,10.49f,10,10},301));
    assert(h.Apply({H::Plant,1,0,10.5f,10,10},301));
    assert(!h.Apply({H::Height,1,42},301));
    for (int i=1;i<256;++i) assert(h.Apply({H::Plant,1,0,float(i+11),10,10},301));
    assert(!h.Apply({H::Plant,1,0,999,10,10},301));
    assert(h.Apply({H::Pull,1,1},301));
    assert(h.Apply({H::Plant,1,0,999,10,10},301));
    h.Tick(400);
    assert(h.Shared() && h.site[1].points.back().id==257);
    std::cout << "Stake requests: delay order, reconnect, permissions, spacing, capacity and IDs passed.\n";
}

void RejectWrongSurvey() {
    Crew c;
    c.control.config[0].join = true;
    const auto& g = c.lab.guests[0];
    c.road.site++;
    c.Publish();
    c.Step(130);
    assert(g.ready && !g.hasSurvey && g.status == "Invalid survey");
    c.road.site--;
    c.Publish();
    c.Step(10);
    assert(g.hasSurvey);
    c.survey = std::make_shared<const std::string>(2 * 1024 * 1024 + 1, 'x');
    c.Step(10);
    assert(!g.hasSurvey);
}
}

int main() {
    StakeRequests();
    VanillaTrials();
    Rehearse();
    LatencyAndIsolation();
    RejectWrongSurvey();
    std::cout << "Crew lab: three guests, reconnect, latency, survey and permission checks passed.\n";
}
