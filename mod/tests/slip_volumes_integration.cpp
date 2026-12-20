// Headless integration fixture for the real survey slip, with synthetic terrain and no game.
// Compile with the same SDK flags and Dear ImGui objects as playtest_integration.cpp.
#include "../src/survey_design.cpp"

#define REQUIRE(expr) do { if (!(expr)) { printf("FAIL %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static void IgnoreLog(const char*, const char*, ...) {}

int main() {
    static int pressed = 0;
    MLApi api{};
    api.KeyPressed = [](const char*, const char* name) {
        return std::strcmp(name, "volumes") == 0 ? std::exchange(pressed, 0) : 0;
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

    ImGui::DestroyContext();
    puts("Survey slip volumes passed");
    return 0;
}
