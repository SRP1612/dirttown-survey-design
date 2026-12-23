#pragma once
#include "crew_lab_model.h"
#include "design_sync.h"
#include "sync_wire.h"
#include <deque>

namespace crewlab {
inline Design DescribeDesign(const design_sync::Snapshot& s) {
    return {s.revision, s.layout, s.geometry, s.ground, s.view.width, s.view.bank, s.code};
}

// Four independent protocol endpoints, driven by the same monotonic frame clock.
// Only the serialized snapshots and permission text cross the simulated links.
class Lab {
    using Bytes = std::shared_ptr<const std::string>;
    static constexpr uint64_t hostId = 4; // guests 1..3 mirror their permission bits
    struct Packet {
        uint64_t due;
        std::string bytes;
    };
    struct Route {
        bool active = false;
        int delay = 0;
        std::deque<Packet> upstream, downstream;
        syncwire::Wire wire;
        Bytes design, survey;
        uint64_t site = 0, rulesVersion = 0;
        Design attachment;
        uint64_t surveySite = 0;

        void Read(Guest& view) {
            view.status = wire.status;
            view.connected = wire.connected;
            view.ready = view.hasSurvey = false;
            // Don't expose a provisional design while draining a full batch.
            if (!wire.GuestReady()) {
                design.reset();
                survey.reset();
                view.design = {};
                view.hasRules = false;
                view.rules = {};
                rulesVersion = 0;
                return;
            }
            if (wire.rules.empty() || wire.rulesRevision != rulesVersion) {
                rulesVersion = wire.rules.empty() ? 0 : wire.rulesRevision;
                view.rules = {};
                view.hasRules = rulesVersion && owners::Parse(wire.rules, &view.rules);
            }
            if (design != wire.design) {
                design = wire.design;
                view.design = {};
                design_sync::Snapshot snap;
                if (design && design_sync::Decode(*design, snap)) {
                    view.design = DescribeDesign(snap);
                    site = snap.site;
                }
            }
            if (!view.design.revision) {
                if (design) view.status = "Invalid design";
                else if (view.status == "Connected") view.status = "Waiting for design";
                return;
            }
            view.ready = view.hasRules;
            // An edit may reuse the original survey. Validate the attachment once,
            // then bind it by site, publication code and ground, not revision.
            if (survey != wire.survey) {
                survey = wire.survey;
                attachment = {};
                design_sync::Snapshot snap;
                eg::Grid grid;
                if (survey && design_sync::ReadAttachment(*survey, snap, grid)) {
                    attachment = DescribeDesign(snap);
                    surveySite = snap.site;
                }
            }
            if (view.design.ground) {
                view.hasSurvey = survey && site == surveySite && attachment.code == view.design.code &&
                                 attachment.ground == view.design.ground;
                if (survey && !view.hasSurvey) view.status = "Invalid survey";
                else if (!survey && view.status == "Connected") view.status = "Waiting for survey";
            }
        }
    };
    struct Link {
        uint64_t self;
        static constexpr uint64_t host = hostId, lobby = hostId;
        uint64_t now;
        std::array<Route, 3>& routes;
        std::array<uint64_t, 3> peers{};
        Guest* view = nullptr;

        bool Send(uint64_t to, const std::string& message) {
            auto& route = routes[(self == host ? to : self) - 1];
            auto& queue = self == host ? route.downstream : route.upstream;
            // Wire chunks are at most 16 KiB plus headers. Return backpressure
            // rather than dropping packets when rapid edits fill a delayed route.
            if (!route.active || queue.size() >= 64) return false;
            queue.push_back({now + route.delay, message});
            return true;
        }
        bool Receive(uint64_t& from, std::string& message) {
            for (auto id : peers) {
                if (!id) continue;
                auto& route = routes[(self == host ? id : self) - 1];
                auto& queue = self == host ? route.upstream : route.downstream;
                // A latency reduction must not let newer bytes skip the line.
                if (queue.empty() || queue.front().due > now) continue;
                from = id;
                message = std::move(queue.front().bytes);
                queue.pop_front();
                if (view) view->receivedBytes += message.size();
                return true;
            }
            return false;
        }
    };
    syncwire::Wire server;
    std::array<Route, 3> routes;
    owners::Table lastRules;
    std::string permissions;

public:
    std::array<Guest, 3> guests;
    void Reset() { *this = Lab{}; }

    void Tick(uint64_t now, const Controls& controls, Bytes design, Bytes survey, const owners::Table& rules) {
        if (permissions.empty() || lastRules != rules) {
            lastRules = rules;
            permissions = owners::Serialise(rules);
        }
        if (!design || (survey && survey->size() > 2 * 1024 * 1024)) survey.reset();
        server.Publish(std::move(design), std::move(survey), permissions);
        Link host{hostId, now, routes};
        for (size_t i = 0; i < routes.size(); ++i) {
            auto& route = routes[i];
            auto& view = guests[i];
            const auto& cfg = controls.config[i];
            if (!cfg.join || cfg.paused) {
                if (route.active) route = {};
                if (!cfg.join) view = {};
                else {
                    // Only the readout survives. Resuming starts a new handshake.
                    view.status = "Paused";
                    view.ready = view.connected = false;
                }
                continue;
            }
            if (!route.active) view = {};
            route.active = true;
            route.delay = std::clamp(cfg.latencyMs, 0, 2000);
            host.peers[i] = i + 1;
        }
        server.Tick(host, now);
        for (size_t i = 0; i < routes.size(); ++i) {
            auto& route = routes[i];
            if (!route.active) continue;
            Link guest{i + 1, now, routes, {hostId}, &guests[i]};
            route.wire.Tick(guest, now);
            route.Read(guests[i]);
        }
    }
};
} // namespace crewlab
