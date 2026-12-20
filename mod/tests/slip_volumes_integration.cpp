// Headless integration fixture for the real survey slip, with synthetic terrain and no game.
// Compile with the same SDK flags and Dear ImGui objects as playtest_integration.cpp.
#include "../src/survey_design.cpp"

#define REQUIRE(expr) do { if (!(expr)) { printf("FAIL %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static void IgnoreLog(const char*, const char*, ...) {}

int main() {
    static int pressed = 0;
    static int volumeKeyReads = 0;
    MLApi api{};
    api.KeyPressed = [](const char*, const char* name) {
        return std::strcmp(name, "volumes") == 0 ? std::exchange(pressed, 0) : 0;
    };
    api.KeyName = [](const char*, const char* name, char* out, int size) {
        if (std::strcmp(name, "volumes") == 0) {
            volumeKeyReads++;
            snprintf(out, size, "Ctrl+B");
        } else snprintf(out, size, "Ctrl+Num8");
        return 1;
    };
    api.Toast = [](const char*) {};
    api.Log = IgnoreLog;
    ml = &api;
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1280, 720);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    auto draw = [](const Hud& h) {
        ImGui::NewFrame();
        ImGui::SetNextWindowSize(ImVec2(270, 0));
        ImGui::Begin("##volume_fixture");
        const float top = ImGui::GetCursorPosY();
        DrawSlipVolumes(ImGui::GetWindowDrawList(), h);
        const float height = ImGui::GetCursorPosY() - top;
        ImGui::End();
        ImGui::Render();
        return height;
    };
    auto key = [](bool shift, bool typing = false, bool hasDesign = true) {
        pressed = 1;
        HandleVolumesKey(shift, typing, hasDesign);
    };

    Hud hud{};
    REQUIRE(draw(hud) == 0);
    key(true);
    REQUIRE(!g_volOn && !g_volDetail);
    g_cutSlope = g_fillSlope = 0;
    g_design.f.push_back({"Yard", true, {{-5, 0, 10}, {5, 0, 10}, {5, 10, 10}, {-5, 10, 10}}, 0});
    g_proj = proj::Build(g_design, {}, 1);
    key(false, true);
    REQUIRE(!g_volOn && !pressed);
    key(false);
    REQUIRE(g_volOn && g_vol.Running() && g_volCurrent.Running());
    const float measuringHeight = draw(hud);
    REQUIRE(measuringHeight > 0);

    while (g_vol.Running()) g_vol.Step([](float x, float, float* ground) {
        *ground = x < 0 ? 12.f : 8.f;
        return true;
    }, 1000);
    while (g_volCurrent.Running()) g_volCurrent.Step([](float x, float, float* ground) {
        *ground = x < 0 ? 10.02f : 9.f;
        return x < 4;
    }, 1000);
    const auto& original = g_vol.Result().total;
    const auto& current = g_volCurrent.Result().total;
    REQUIRE(original.cut == 100 && original.fill == 100);
    REQUIRE(current.cut == 0 && current.fill == 40 && current.missing == 40);
    REQUIRE(std::fabs(current.Completion() - 55.55555556) < .0001);
    const float summaryHeight = draw(hud);
    REQUIRE(summaryHeight > measuringHeight);

    g_mapOpen = true;
    key(true);
    REQUIRE(g_volDetail && !g_map.surveyOpen && g_volOn);
    const float detailHeight = draw(hud);
    REQUIRE(detailHeight > summaryHeight && detailHeight < 230);
    g_yd3 = true;
    REQUIRE(std::strcmp(VolUnit(), "yd\xC2\xB3") == 0);
    REQUIRE(std::fabs(VolU(current.fill) - 52.3180248) < .0001);
    REQUIRE(draw(hud) > summaryHeight);
    g_yd3 = false;
    key(true);
    REQUIRE(!g_volDetail && draw(hud) == summaryHeight);

    g_design.f[0].pts[0].y = 10.5;
    g_proj = proj::Build(g_design, {}, 1);
    hud.volStale = true;
    REQUIRE(draw(hud) > summaryHeight);
    key(false);
    REQUIRE(g_volOn && g_vol.Running() && g_volSig == DesignSig());
    key(false, false, false);
    REQUIRE(!g_volOn && !g_vol.Running() && !g_volCurrent.Running());
    REQUIRE(draw(hud) == 0);

    g_cutSlope = 2;
    g_slopeReach = 2;
    key(false);
    while (g_vol.Running()) g_vol.Step([](float x, float, float* ground) {
        *ground = 15.f;
        return x < 6;
    }, 1000);
    while (g_volCurrent.Running()) g_volCurrent.Step([](float x, float, float* ground) {
        *ground = 16.f;
        return x > -5.5f;
    }, 1000);
    const auto origCoverage = mapview::ReadVolumeCoverage(g_vol);
    const auto nowCoverage = mapview::ReadVolumeCoverage(g_volCurrent);
    REQUIRE(origCoverage.ready && nowCoverage.ready);
    REQUIRE(origCoverage.missingFootprint == 0 && nowCoverage.missingFootprint == 0);
    REQUIRE(origCoverage.missingSlopeBand && nowCoverage.missingSlopeBand > origCoverage.missingSlopeBand);
    REQUIRE(origCoverage.clippedSlopeBand && nowCoverage.clippedSlopeBand);
    std::vector<std::string> notes;
    auto note = [&](const char* text) { notes.emplace_back(text); };
    mapview::VolumeCoverageNotes(origCoverage, nowCoverage, g_slopeReach, true, note);
    REQUIRE(notes.size() == 2 && notes[0].starts_with("Side-slope readings missing"));
    REQUIRE(notes[0].find("orig. " + std::to_string(origCoverage.missingSlopeBand)) != std::string::npos);
    REQUIRE(notes[0].find("now " + std::to_string(nowCoverage.missingSlopeBand)) != std::string::npos);
    REQUIRE(notes[1].starts_with("Slope cells clipped at 2 m"));
    notes.clear();
    mapview::VolumeCoverageNotes({}, {true, 5, 0, 0}, g_slopeReach, true, note);
    REQUIRE(notes.size() == 1 && notes[0] == "Footprint readings missing (now 5).");
    hud.vol = 2;
    evidence::Object snapshot;
    AddVolumeSnapshot(snapshot, hud);
    const std::string json = snapshot.Json();
    REQUIRE(json.find("\"missing\":0") != std::string::npos);
    REQUIRE(json.find("\"original\":{\"missing_footprint\":0,\"missing_slope_band\":" +
        std::to_string(origCoverage.missingSlopeBand) + ",\"clipped_slope_band\":" +
        std::to_string(origCoverage.clippedSlopeBand)) != std::string::npos);
    REQUIRE(json.find("\"current\":{\"missing_footprint\":0,\"missing_slope_band\":" +
        std::to_string(nowCoverage.missingSlopeBand) + ",\"clipped_slope_band\":" +
        std::to_string(nowCoverage.clippedSlopeBand)) != std::string::npos);
    REQUIRE(draw(hud) > measuringHeight);

    for (const ImVec2 display : {ImVec2(2560, 1440), ImVec2(660, 900)}) {
        io.DisplaySize = display;
        volumeKeyReads = 0;
        for (int frame = 0; frame < 2; ++frame) {
            ImGui::NewFrame();
            KeysCard(310, 55);
            ImGui::Render();
        }
        REQUIRE(volumeKeyReads == 4);
        const auto* card = ImGui::FindWindowByName("##survey_design_keys");
        REQUIRE(card && card->Pos.x >= 0 && card->Pos.x + card->Size.x <= display.x);
    }

    ImGui::DestroyContext();
    puts("Survey slip volumes and key card passed");
    return 0;
}
