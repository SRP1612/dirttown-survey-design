#pragma once
#include "crew_lab_model.h"
#include "crew_lab_vanilla.h"
#include "imgui.h"
#include <algorithm>

namespace crewlab {
namespace ui {
constexpr ImVec4 mint{.45f, .91f, .75f, 1}, amber{1, .76f, .37f, 1}, muted{.66f, .72f, .74f, 1};
constexpr auto tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
    ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings;

inline void Connections(Controls& controls, const Host& host, const std::array<Guest,3>& guests,
                        float width) {
    if (!ImGui::BeginTable("Links", 5, tableFlags, {width, 0})) return;
    for (auto label : {"Simulation", "Host", "Guest 1", "Guest 2", "Guest 3"})
        ImGui::TableSetupColumn(label);
    ImGui::TableHeadersRow();
    // Each column uses its player's ID across all controls.
    auto row = [&](const char* label, auto cell) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextColored(muted, "%s", label);
        for (int player = 0; player <= 3; ++player) {
            ImGui::TableNextColumn();
            ImGui::PushID(player);
            const Guest* guest = player ? &guests[player-1] : nullptr;
            cell(player, guest, guest ? guest->design : host.design);
            ImGui::PopID();
        }
    };
    row("Connection", [&](int p, const Guest* g, const Design&) {
        if (!g) { ImGui::TextColored(mint, "Solo mirror"); return; }
        auto& config = controls.config[p-1];
        if (ImGui::Button(config.join ? "Leave" : "Join")) {
            config.join = !config.join;
            config.paused = false;
        }
        if (config.join) {
            ImGui::SameLine();
            ImGui::Checkbox("Pause", &config.paused);
            ImGui::SetItemTooltip("Keep the last values on screen. Resume to reconnect.");
        }
    });
    row("One-way delay", [&](int p, const Guest* g, const Design&) {
        if (!g) { ImGui::TextUnformatted("Local"); return; }
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##delay", &controls.config[p-1].latencyMs, 0, 1000,
                         "%d ms", ImGuiSliderFlags_AlwaysClamp);
    });
    row("State", [&](int, const Guest* g, const Design& d) {
        if (!g) { ImGui::TextUnformatted(d.revision ? "Published" : "Waiting"); return; }
        ImGui::PushStyleColor(ImGuiCol_Text, g->status == "Connected" ? mint :
                             g->status == "Offline" ? muted : amber);
        ImGui::TextWrapped("%s", g->status.c_str());
        ImGui::PopStyleColor();
    });
    row("Design", [&](int, const Guest* g, const Design& d) {
        if (!d.revision) { ImGui::TextDisabled("-"); return; }
        const auto& h = host.design;
        const bool current = g && g->ready && d.code == h.code && d.revision == h.revision &&
            d.layout == h.layout && d.geometry == h.geometry && d.ground == h.ground;
        ImGui::TextColored(!g || current ? mint : amber, "r%llu%s",
            static_cast<unsigned long long>(d.revision), !g ? "" : current ? "  Match" : "  Check");
        ImGui::SetItemTooltip("Code %s\nStake layout %016llx\nGeometry %016llx", d.code.c_str(),
            static_cast<unsigned long long>(d.layout), static_cast<unsigned long long>(d.geometry));
    });
    row("Width / bank", [](int, const Guest*, const Design& d) {
        if (!d.revision) { ImGui::TextDisabled("-"); return; }
        ImGui::Text("%.2f m / %.1f%%", d.width, d.bank);
        ImGui::SetItemTooltip("Road defaults. Individual legs and bends may differ.");
    });
    row("Original", [&](int, const Guest* g, const Design& d) {
        if (!d.revision) ImGui::TextDisabled("-");
        else if (!d.ground) ImGui::TextUnformatted("None");
        else if (!g) ImGui::TextUnformatted("Included");
        else if (g->status == "Invalid survey") ImGui::TextColored(amber, "Invalid");
        else if (!g->hasSurvey) ImGui::TextColored(amber, "Pending");
        else if (!g->ready || d.ground != host.design.ground) ImGui::TextColored(amber, "Check");
        else ImGui::TextColored(mint, "Verified");
    });
    row("Edit rules", [&](int, const Guest* g, const Design&) {
        const auto& sent = controls.overrideRules ? controls.rules : host.rules;
        if (!g) ImGui::TextUnformatted(sent.on ? "Enforced" : "Open");
        else if (!g->hasRules) ImGui::TextDisabled("-");
        else if (!g->connected) ImGui::TextColored(amber, "Stale");
        else if (sent != g->rules) ImGui::TextColored(amber, "Different");
        else ImGui::TextColored(mint, "Match");
    });
    row("Received", [](int, const Guest* g, const Design&) {
        if (!g) ImGui::TextDisabled("-");
        else if (g->receivedBytes < 1024) ImGui::Text("%llu B", static_cast<unsigned long long>(g->receivedBytes));
        else ImGui::Text("%.1f KiB", double(g->receivedBytes) / 1024);
    });
    ImGui::EndTable();
}

inline void Permissions(Controls& controls, const Host& host, const std::array<Guest,3>& guests,
                        float width) {
    ImGui::SeparatorText("Stake editing");
    if (ImGui::Checkbox("Override in simulation", &controls.overrideRules))
        controls.rules = host.rules;
    ImGui::SameLine();
    const auto& sent = controls.overrideRules ? controls.rules : host.rules;
    if (controls.overrideRules) {
        ImGui::Checkbox("Enforce", &controls.rules.on);
        ImGui::SameLine();
        if (ImGui::Button("Reset to host")) {
            controls.rules = host.rules;
            controls.overrideRules = false;
        }
    } else ImGui::TextColored(muted, "%s (%s)", host.rulesSource.c_str(), sent.on ? "on" : "off");
    const bool edit = controls.overrideRules && sent.on;
    ImGui::TextWrapped("%s", edit
        ? "Check a box to allow edits. Yes and No show what each guest received. A dash means unknown."
        : "Each row shows the last rules received. A dash means unknown. Rules off opens all colours.");
    if (!ImGui::BeginTable("Access", 9, tableFlags, {width, 0})) return;
    ImGui::TableSetupColumn("Player");
    for (auto label : owners::kGroup) ImGui::TableSetupColumn(label);
    ImGui::TableHeadersRow();
    for (int p = 1; p <= 3; ++p) {
        const auto& g = guests[p-1];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("Guest %d", p);
        ImGui::PushID(p);
        for (int area = 0; area < 8; ++area) {
            ImGui::TableNextColumn();
            bool allow = owners::Allowed(sent, area, p);
            if (edit) {
                ImGui::PushID(area);
                if (ImGui::Checkbox("##access", &allow)) {
                    auto& mask = controls.rules.mask[area];
                    mask ^= 1u << p;
                    // Player zero is implicit in the owners file except for the everyone sentinel.
                    mask = (mask | 1u) == owners::kEveryone ? owners::kEveryone : mask & ~1u;
                }
                ImGui::PopID();
                ImGui::SameLine();
            }
            if (!g.hasRules) ImGui::TextDisabled("-");
            else {
                const bool received = owners::Allowed(g.rules, area, p);
                const bool changed = allow != received || !g.connected;
                ImGui::TextColored(changed ? amber : received ? mint : muted, "%s", received ? "Yes" : "No");
            }
            ImGui::SetItemTooltip("Guest %d / %s\nHost sends %s", p, owners::kGroup[area],
                                  allow ? "allow" : "deny");
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}
inline void StakeRequests(Vanilla& v, float width) {
    auto& h=v.edits;
    ImGui::TextWrapped("Synthetic requests only. Change a colour, then compare the host with each returned copy.");
    ImGui::SetNextItemWidth(12*ImGui::GetFontSize());
    if (ImGui::BeginCombo("Colour",owners::kGroup[v.editArea])) {
        for (int i=0;i<8;++i) if (ImGui::Selectable(owners::kGroup[i],i==v.editArea)) v.editArea=i;
        ImGui::EndCombo();
    }
    const unsigned a=unsigned(v.editArea);
    ImGui::SameLine();
    ImGui::Checkbox("Refuse next",&h.rejectNext);
    ImGui::SameLine();
    if (ImGui::Button("Reset edits")) { h={}; h.now=v.now; }
    const auto& c=h.peers[0].view[a];
    ImGui::BeginDisabled(!h.Settled() || !h.peers[0].online);
    if (ImGui::Button("Plant stake"))
        h.RequestFromDesigner({EditHost::Plant,a,0,float(c.next)*2,float(a)*4,10});
    ImGui::SameLine();
    if (ImGui::Button(c.road ? "Make pad" : "Make road")) {
        EditHost::Request r{EditHost::Mode,a}; r.road=!c.road; h.RequestFromDesigner(r);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(c.points.empty());
    if (ImGui::Button("Raise last 2 cm") && !c.points.empty()) {
        EditHost::Request r{EditHost::Height,a,c.points.back().id};
        r.steps=c.points.back().steps+1; h.RequestFromDesigner(r);
    }
    ImGui::SameLine();
    if (ImGui::Button("Pull last") && !c.points.empty())
        h.RequestFromDesigner({EditHost::Pull,a,c.points.back().id});
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::Text("Accepted %u   Refused %u   %s",h.accepted,h.refused,
        h.Shared() ? "All eight colours match" : h.Settled() ? "Check stale copies" : "In transit");
    if (ImGui::BeginTable("Stake copies",6,tableFlags,{width,0})) {
        for (auto label:{"Peer","Mode","Count","Last ID","Mark (m)","State"}) ImGui::TableSetupColumn(label);
        ImGui::TableHeadersRow();
        auto row=[&](const char* name,const EditHost::Colour& group,const char* status) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(name);
            ImGui::TableNextColumn(); ImGui::TextUnformatted(group.road?"Road":"Pad");
            ImGui::TableNextColumn(); ImGui::Text("%zu",group.points.size());
            ImGui::TableNextColumn(); if (!group.points.empty()) ImGui::Text("%u",group.points.back().id);
            ImGui::TableNextColumn(); if (!group.points.empty()) ImGui::Text("%.2f",group.points.back().mark);
            ImGui::TableNextColumn(); ImGui::TextUnformatted(status);
        };
        row("Host",h.site[a],"Vanilla");
        int i=0;
        for (auto name:{"Designer","Observer 1","Observer 2"}) {
            auto& peer=h.peers[i++];
            row(name,peer.view[a],!peer.online?"Offline":peer.view[a]==h.site[a]?"Match":"Stale");
        }
        ImGui::EndTable();
    }
    for (int i=0;i<3;++i) {
        ImGui::PushID(i);
        auto& p=h.peers[i];
        ImGui::SetNextItemWidth(width*.33f);
        ImGui::SliderInt(i==0?"Designer":i==1?"Observer 1":"Observer 2",&p.delay,0,1000,"%d ms");
        ImGui::SameLine(); ImGui::Checkbox("Miss copies",&p.drop);
        ImGui::SameLine();
        if (ImGui::Button(p.online?"Disconnect":"Reconnect")) h.Connect(i,!p.online);
        ImGui::PopID();
    }
}

inline void VanillaPanel(Vanilla& v, float width) {
    ImGui::SameLine();
    ImGui::Checkbox("Stake requests",&v.editPanel);
    if (v.editPanel) { StakeRequests(v,width); return; }
    ImGui::TextWrapped("Compare a private design with the simulated host and guests. No game stakes are changed.");
    if (ImGui::Button("Sample bend")) v.Sample();
    ImGui::SameLine();
    if (ImGui::Button("Copy first road")) v.copyRoad = true;
    ImGui::SetItemTooltip("Freeze the first Game stakes road with curves. Use an empty simulated colour. Replaces the trial.");
    ImGui::SameLine();
    ImGui::Text("%s  (%zu stakes)", v.source.c_str(), v.target.size());
    if (!v.message.empty()) ImGui::TextWrapped("%s", v.message.c_str());
    ImGui::SetNextItemWidth(19 * ImGui::GetFontSize());
    if (ImGui::Combo("##scenario", &v.scenario, Vanilla::scenarios, IM_ARRAYSIZE(Vanilla::scenarios)))
        v.ResetRun();
    ImGui::SameLine();
    ImGui::BeginDisabled(v.started || v.target.empty() || v.copyRoad || !v.Settled() || !v.peers[0].online);
    if (ImGui::Button("Simulate bake")) v.Submit(false);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Reset trial")) v.ResetRun();
    ImGui::SameLine();
    const int slot = v.FreeSlot();
    ImGui::TextColored(slot < 0 ? amber : muted, "%s", slot < 0 ? "No free colour" : owners::kGroup[slot]);

    if (ImGui::BeginTable("Vanilla links", 5, tableFlags, {width, 0})) {
        for (auto label : {"Simulated", "Designer", "Host", v.scenario == Vanilla::Race ? "Rival guest" : "Observer 1", "Observer 2"})
            ImGui::TableSetupColumn(label);
        ImGui::TableHeadersRow();
        auto row = [&](const char* label, auto cell) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextColored(muted, "%s", label);
            for (int i : {0, -1, 1, 2}) {
                ImGui::TableNextColumn();
                ImGui::PushID(i);
                cell(i, i < 0 ? v.host : v.peers[i].view);
                ImGui::PopID();
            }
        };
        row("Connection", [&](int i, const Vanilla::Colour&) {
            if (i < 0) { ImGui::TextUnformatted("Vanilla"); return; }
            auto& p = v.peers[i];
            if (ImGui::Button(p.online ? "Disconnect" : "Reconnect")) v.Connect(i, !p.online);
        });
        row("One-way delay", [&](int i, const Vanilla::Colour&) {
            if (i < 0) { ImGui::TextDisabled("Local"); return; }
            ImGui::BeginDisabled(!v.Settled());
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderInt("##delay", &v.peers[i].delay, 0, 2000, "%d ms", ImGuiSliderFlags_AlwaysClamp);
            ImGui::EndDisabled();
        });
        row("Received", [&](int i, const Vanilla::Colour& c) {
            const bool stale = i >= 0 && (!v.peers[i].online || c != v.host);
            ImGui::TextColored(stale ? amber : v.Matches(c) ? mint : muted, "%zu / %zu  r%u",
                               c.stakes.size(), v.target.size(), c.revision);
        });
        row("Mode", [](int, const Vanilla::Colour& c) {
            ImGui::TextUnformatted(c.pad ? "Pad" : c.stakes.empty() ? "-" : "Road");
        });
        row("First mark", [](int, const Vanilla::Colour& c) {
            if (c.stakes.empty()) ImGui::TextDisabled("-");
            else ImGui::Text("#%u  %.2f m", c.stakes.front().id, c.stakes.front().steps * .02);
        });
        row("Comparison", [&](int i, const Vanilla::Colour& c) {
            if (i >= 0 && !v.peers[i].online) ImGui::TextColored(amber, "Offline");
            else if (i >= 0 && v.peers[i].conflict) ImGui::TextColored(amber, "Conflict");
            else if (i >= 0 && !v.peers[i].pending.empty()) ImGui::TextDisabled("In transit");
            else if (c != v.host) ImGui::TextColored(amber, "Stale");
            else if (v.Matches(c)) ImGui::TextColored(mint, "Match");
            else ImGui::TextUnformatted(c.stakes.empty() ? "Empty" : "Different");
        });
        ImGui::EndTable();
    }
    ImGui::Text("Sent %u    Observed stakes %zu    Refused %u", v.sent, v.confirmed.size(), v.refused);
    ImGui::BeginDisabled(!v.CanAdjust());
    if (ImGui::Button(v.Raised() ? "Restore height" : "Raise 2 cm")) v.Adjust();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!v.CanRetry());
    if (ImGui::Button("Retry missing")) v.Submit(true);
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("After replies settle, resubmit only missing stakes or pad mode. The simulated refusal happens once.");
    ImGui::SameLine();
    ImGui::TextColored(v.Shared() ? mint : amber, "%s", slot < 0 || v.target.empty() ? "Unavailable" :
        v.conflict ? "Conflict" : !v.started ? "Ready for trial" :
        !v.Settled() ? "Waiting for delivery" : v.Shared() ? "All copies match" :
        v.scenario == Vanilla::Private ? "Private only" : "Check copies");
    ImGui::TextWrapped("Compare the received colour with the design. A height edit can refresh a stale view. "
                       "It cannot plant missing stakes. Reconnect to read the host again.");
}
} // namespace ui

inline void Draw(bool& open, Controls& controls, const Host& host, const std::array<Guest,3>& guests,
                 Vanilla& vanilla) {
    if (!open) return;
    const float em = ImGui::GetFontSize();
    const auto screen = ImGui::GetIO().DisplaySize;
    const ImVec2 limit{screen.x * .97f, screen.y * .94f};
    ImGui::SetNextWindowPos({screen.x * .5f, screen.y * .5f}, ImGuiCond_FirstUseEver, {.5f, .5f});
    ImGui::SetNextWindowSize({55 * em, 35 * em}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({(std::min)(50 * em, limit.x), (std::min)(15 * em, limit.y)}, limit);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(27, 36, 39, 251));
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(241, 246, 245, 255));
    ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, IM_COL32(49, 72, 76, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {em, .7f * em});
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, {.36f * em, .25f * em});
    if (ImGui::Begin("S&D Crew Lab", &open, ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_HorizontalScrollbar)) {
        ImGui::TextColored(ui::amber, "SIMULATION ONLY");
        ImGui::SameLine();
        ImGui::TextWrapped("Close to disconnect all guests and clear test rules.");
        if (ImGui::RadioButton("S&D host", !vanilla.active)) vanilla = {};
        ImGui::SameLine();
        if (ImGui::RadioButton("Vanilla host", vanilla.active) && !vanilla.active) {
            vanilla.active = true;
            vanilla.Sample();
        }
        const float width = (std::max)(47 * em, ImGui::GetContentRegionAvail().x);
        if (vanilla.active) ui::VanillaPanel(vanilla, width);
        else {
            if (!host.status.empty()) ImGui::TextWrapped("%s", host.status.c_str());
            ui::Connections(controls, host, guests, width);
            ui::Permissions(controls, host, guests, width);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
}
} // namespace crewlab
