#pragma once
#include "../src/crew_lab_ui.h"
#include "imgui_internal.h"

// Drive the actual widgets through ImGui navigation, with no renderer or game.
static int TestCrewLabUi() {
    struct Context {
        ImGuiContext* previous = ImGui::GetCurrentContext();
        ImGuiContext* ctx = ImGui::CreateContext();
        ~Context() { ImGui::DestroyContext(ctx); ImGui::SetCurrentContext(previous); }
    } context;
    ImGui::SetCurrentContext(context.ctx);
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1280,720};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    crewlab::Controls controls;
    crewlab::Host host;
    host.rules.on = true;
    host.rules.mask[2] = 0;
    host.design = {9, 123, 456, 789, 6, 2, "00000000"};
    std::array<crewlab::Guest,3> guests{};
    bool visible = true;
    std::string text;
    auto render = [&](ImGuiID activate = 0) {
        if (activate) ImGui::ActivateItemByID(activate);
        ImGui::NewFrame();
        ImGui::LogToBuffer();
        crewlab::Draw(visible, controls, host, guests);
        text = GImGui->LogBuffer.c_str();
        ImGui::LogFinish();
        ImGui::Render();
    };
    render();
    render();
    auto* panel = ImGui::FindWindowByName("S&D Crew Lab");
    REQUIRE(panel && (panel->Flags & ImGuiWindowFlags_NoSavedSettings));
    auto shows = [&](const char* phrase) { return text.find(phrase) != std::string::npos; };
    REQUIRE(shows("Guest 3") && shows("Offline"));
    const int player = 2, area = 2;
    const auto link = ImHashData(&player, sizeof(player), panel->GetID("Links"));
    render(ImHashStr("Join", 0, link));
    REQUIRE(controls.config[1].join && !controls.config[0].join && !controls.config[2].join);
    auto& guest = guests[1];
    guest.design = host.design;
    guest.status = "Connected";
    guest.connected = guest.ready = guest.hasRules = guest.hasSurvey = true;
    guest.rules = host.rules;
    render();
    REQUIRE(shows("r9  Match") && shows("Verified"));
    render(ImHashStr("Pause", 0, link));
    REQUIRE(controls.config[1].paused);
    guest.status = "Paused";
    guest.connected = guest.ready = false;
    render();
    REQUIRE(shows("r9  Check") && shows("Paused") && shows("Stale"));
    render(panel->GetID("Override in simulation"));
    REQUIRE(controls.overrideRules && controls.rules == host.rules);
    const auto row = ImHashData(&player, sizeof(player), panel->GetID("Access"));
    const auto cell = ImHashData(&area, sizeof(area), row);
    render(ImHashStr("##access", 0, cell));
    REQUIRE(controls.rules.mask[area] == (1u << player) && host.rules.mask[area] == 0);
    REQUIRE(controls.rules.mask[0] == owners::kEveryone && guest.rules == host.rules);
    render(ImHashStr("Pause", 0, link));
    guest.status = "Connected";
    guest.ready = guest.connected = true;
    render();
    REQUIRE(shows("Different") && !controls.config[1].paused);
    render(panel->GetID("Reset to host"));
    REQUIRE(!controls.overrideRules && controls.rules == host.rules);
    render(ImHashStr("Leave", 0, link));
    REQUIRE(!controls.config[1].join && !controls.config[1].paused);
    puts("PASS simulated guest dashboard, pause, stale view, isolated colour rules and reset");
    return 0;
}
