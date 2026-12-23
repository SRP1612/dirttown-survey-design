#include "../src/design_sync.h"
#include "../src/owners.h"
#include "../src/sync_wire.h"
#include <cassert>
#include <deque>
#include <iostream>

namespace {
using Bytes = std::shared_ptr<const std::string>;
constexpr uint64_t Host = 1, Active = 2, Late = 3, Returning = 4, Silent = 5;
constexpr size_t KiB = 1024;
constexpr uint64_t EditTime = 416, OldFlightDeadline = EditTime + 80;

struct Publication {
    design_sync::Snapshot snapshot;
    Bytes design, survey;
    std::string rules;
};

Publication Road(uint64_t revision, double width, int rows, float elevation, int editor) {
    std::vector<stake::Stick> groups[8];
    groups[1] = {{0,0,0,1,0,7},{25,0,0,2,0,8},{50,0,10,3,0,9}};
    const auto layout = design_sync::Identify(groups, 2);
    eg::Grid ground{0,0,1,512,rows,std::vector<float>(512 * rows, elevation)};
    ground.y[1] = NAN;
    Publication out;
    out.snapshot = {"12345678",32,layout.signature,revision};
    out.snapshot.view.widths[bank::RoadWidthKey(1,7,8)] = width;
    out.snapshot.geometry = revision + 100;
    out.snapshot.ground = design_sync::GroundId(ground);
    assert(out.snapshot.view.Matches(layout) && out.snapshot.ground);
    out.design = std::make_shared<const std::string>(design_sync::Encode(out.snapshot));
    out.survey = std::make_shared<const std::string>(design_sync::Attachment(out.snapshot, &ground));
    owners::Table table;
    table.on = true;
    table.mask[1] = 1u << editor;
    out.rules = owners::Serialise(table);
    return out;
}

struct Crew {
    struct Packet {
        uint64_t from, due;
        std::string bytes;
    };
    struct Link {
        uint64_t self = 0, host = Host, lobby = 77;
        std::vector<uint64_t> peers;
        Crew* crew = nullptr;
        std::deque<Packet> inbox;
        bool Send(uint64_t to, const std::string& bytes) {
            assert(self == Host || to == Host);
            assert(std::find(peers.begin(), peers.end(), to) != peers.end());
            assert(to != Silent);
            const auto guest = self == Host ? to : self;
            const auto delay = crew->latency[guest];
            crew->links[to].inbox.push_back({self,crew->now+delay,bytes});
            if (self == Host) {
                crew->sent[guest] += bytes.size();
                crew->burst += bytes.size();
                if (to == Returning && bytes.size() > 16 * KiB)
                    ++crew->returningBulkSent;
            }
            return true;
        }
        bool Receive(uint64_t& from, std::string& bytes) {
            const auto next = std::find_if(inbox.begin(), inbox.end(),
                [&](const Packet& packet){ return packet.due <= crew->now; });
            if (next == inbox.end()) return false;
            from = next->from;
            bytes = std::move(next->bytes);
            inbox.erase(next);
            if (self == Returning && crew->now > EditTime && crew->now <= OldFlightDeadline &&
                bytes.size() > 16 * KiB)
                ++crew->oldBulkAfterRejoin;
            return true;
        }
    };
    std::array<Link,6> links;
    std::array<syncwire::Wire,6> wires;
    const std::array<uint64_t,6> latency{0,0,16,128,80,0};
    std::array<size_t,6> sent{};
    uint64_t now = 0;
    size_t burst = 0, peak = 0, returningBulkSent = 0, oldBulkAfterRejoin = 0;

    Crew() {
        for (uint64_t id = Host; id <= Silent; ++id) {
            links[id].self = id;
            links[id].crew = this;
        }
    }
    void Join(uint64_t id) {
        links[Host].peers.push_back(id);
        links[id].peers = {Host};
    }
    void Step() {
        now += 16;
        burst = 0;
        for (uint64_t id = Host; id < Silent; ++id) wires[id].Tick(links[id], now);
        peak = (std::max)(peak, burst);
    }
    void Publish(const Publication& value) {
        wires[Host].Publish(value.design, value.survey, value.rules);
    }
};

bool Matches(const syncwire::Wire& guest, const Publication& current) {
    return guest.GuestReady() && guest.design && *guest.design == *current.design &&
        guest.survey && *guest.survey == *current.survey && guest.rules == current.rules;
}

void RehearseRoadEdit() {
    Crew crew;
    const auto initial = Road(10, 4, 512, 10, 1);
    const auto current = Road(11, 5, 768, 12, 3);
    crew.Join(Active);
    crew.Join(Returning);
    crew.Join(Silent);
    crew.Publish(initial);
    while (crew.now < EditTime - 64) crew.Step();
    crew.Join(Late);
    while (crew.now < EditTime - 16) crew.Step();
    auto& active = crew.wires[Active];
    auto& returning = crew.wires[Returning];
    assert(active.GuestReady() && active.design && *active.design == *initial.design);
    assert(active.rules == initial.rules && active.surveyRevision == 1 && !active.survey);
    assert(crew.returningBulkSent > 0 && !returning.survey);
    assert(returning.GuestReady() && returning.design && *returning.design == *initial.design);
    assert(!crew.wires[Late].connected);

    // The returning guest loses membership for one poll. The host still sees
    // the same slot, and reliable packets from its previous join remain in flight.
    crew.links[Returning].peers.clear();
    crew.wires[Returning].Reset();
    crew.Step();
    assert(!returning.connected && !returning.design && !returning.survey && returning.rules.empty());
    crew.links[Returning].peers = {Host};
    const auto beforeEdit = crew.sent;
    crew.Publish(current);

    std::array<uint64_t,6> converged{};
    std::array<uint64_t,6> seenDesignRevision{};
    const auto& host = crew.wires[Host];
    while (crew.now < 6500) {
        crew.Step();
        assert(active.connected && active.epoch == host.epoch);
        if (crew.now <= OldFlightDeadline)
            assert(!returning.connected && !returning.design && !returning.survey && returning.rules.empty());
        for (uint64_t id = Active; id <= Returning; ++id) {
            const auto& guest = crew.wires[id];
            assert(guest.revision >= seenDesignRevision[id]);
            seenDesignRevision[id] = guest.revision;
            assert(!guest.survey || *guest.survey == *current.survey);
            if (id != Active) {
                assert(!guest.design || *guest.design == *current.design);
                assert(guest.rules.empty() || guest.rules == current.rules);
            }
            if (guest.revision == host.revision)
                assert(!guest.design || *guest.design == *current.design);
            if (guest.rulesRevision == host.rulesRevision)
                assert(guest.rules.empty() || guest.rules == current.rules);
            if (converged[id]) assert(Matches(guest, current));
            else if (Matches(guest, current)) converged[id] = crew.now;
        }
    }
    assert(crew.oldBulkAfterRejoin > 0);
    assert(crew.peak <= 132 * KiB);
    assert(crew.sent[Silent] == 0 && crew.links[Silent].inbox.empty());
    for (uint64_t id = Active; id <= Returning; ++id) {
        const auto& guest = crew.wires[id];
        assert(converged[id] && guest.epoch == host.epoch);
        assert(guest.revision == host.revision && guest.rulesRevision == host.rulesRevision);
        assert(guest.surveyRevision == host.surveyRevision);
        // Count new traffic separately from the interrupted survey.
        const auto budget = current.survey->size() + current.design->size() +
            current.rules.size() + 128 * KiB;
        assert(crew.sent[id] - beforeEdit[id] < budget);
        design_sync::Snapshot design, survey;
        eg::Grid ground;
        assert(design_sync::Decode(*guest.design, design));
        assert(design_sync::ReadAttachment(*guest.survey, survey, ground));
        assert(design.revision == current.snapshot.revision && design.ground == survey.ground);
        assert(design_sync::GroundId(ground) == design.ground);
        owners::Table permissions;
        assert(owners::Parse(guest.rules, &permissions));
        assert(!owners::Allowed(permissions, 1, 1) && owners::Allowed(permissions, 1, 3));
        std::cout << "Guest " << id << " converged " << converged[id] - EditTime
                  << " ms after publication, " << crew.sent[id] << " host bytes\n";
    }
    // A foreman can move operators between colours without editing the road.
    // Check each guest against the new rules, including revocation and a
    // host-only group. Neither change should restart a completed survey.
    const auto beforeRules = crew.sent;
    for (int rotation : {0, 1}) {
        owners::Table rules;
        rules.on = true;
        for (int group = 0; group < 8; ++group) {
            const int slot = (group + rotation) % 4;
            rules.mask[group] = slot ? (1u << slot) : 0;
        }
        const auto previous = host.rulesRevision;
        crew.wires[Host].PublishRules(owners::Serialise(rules));
        assert(host.rulesRevision > previous);
        const auto deadline = crew.now + 1500;
        while (crew.now < deadline) crew.Step();
        for (uint64_t id = Active; id <= Returning; ++id) {
            const auto& guest = crew.wires[id];
            assert(guest.GuestReady() && guest.rulesRevision == host.rulesRevision);
            assert(guest.design && *guest.design == *current.design);
            assert(guest.survey && *guest.survey == *current.survey);
            owners::Table received;
            assert(owners::Parse(guest.rules, &received) && received == rules);
            for (int group = 0; group < 8; ++group) {
                assert(owners::Allowed(received, group, 0));
                for (int player = 1; player <= owners::kMaxPlayer; ++player)
                    assert(owners::Allowed(received, group, player) == (player == (group + rotation) % 4));
            }
            assert(crew.sent[id] - beforeRules[id] < 64 * KiB);
        }
    }
    assert(crew.sent[Silent] == 0);
    std::cout << "Crew sync and colour handoff passed. Peak host burst " << crew.peak << " bytes\n";
}
}

int main() {
    RehearseRoadEdit();
}
