#include "../src/crew_lab.h"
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
    Rehearse();
    LatencyAndIsolation();
    RejectWrongSurvey();
    std::cout << "Crew lab: three guests, reconnect, latency, survey and permission checks passed.\n";
}
