// Run the real plugin DLL or the embedded StartSurvey object with a mock
// loader API. The game image is private data. Never execute game code.
#include "../src/gamefn.h"

static int CheckLoaderProfile(bool staging, std::wstring_view test, bool embedded) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    const auto& expected = staging ? dtg::kStaging : dtg::kPublic;
    const auto& other = staging ? dtg::kPublic : dtg::kStaging;
    logFile = _wfopen(L"survey_design.log", L"w");
    CHECK(logFile);
    api.version = ML_API_VERSION;
    api.loader_version = embedded ? "4.1.7" : "offline plugin fixture";
    api.game = g_game;
    api.game_id = expected.id;
    api.game_version = "0.2.0";
    api.Log = ApiLog;
    api.Subscribe = Subscribe;
    api.HookCall = ApiHookCall;
    api.KeyName = ApiKeyName;
    api.Setting = ApiSetting;
    if (test == L"unknown") api.game_id = "000000000000";
    if (test == L"retired") api.game_id = "778e4f870e24";
    if (test == L"wrong-id") api.game_id = other.id;
    if (test == L"marker") g_game[staging ? 0x1BF26C1 : 0x1E075B9] ^= 1;
    if (test == L"edit") g_game[staging ? 0x10B00C0 : 0x11C54D0] ^= 1;
    if (embedded) {
        StartSurvey(&api);
    } else {
        HMODULE proxy = LoadLibraryW(std::filesystem::absolute("version.dll").c_str());
        CHECK(proxy);
        const auto setup = GetProcAddress(proxy, "SetTestApi");
        CHECK(setup);
        reinterpret_cast<void (*)(MLApi*)>(setup)(&api);
        CHECK(LoadLibraryW(std::filesystem::absolute("survey_design.dll").c_str()));
    }
    if (test != L"ok") {
        CHECK(!tick && !frame && g_hooked.empty());
        CHECK(!std::filesystem::exists("mod_configs"));
        return 0;
    }
    CHECK(tick && frame && g_hooked.size() == 5);

    if (embedded) {
        CHECK(dtg::g_b == &expected && gfn::g_edit && gfn::g_share);
        return 0;
    }
    // Independently exercise lazy bindings and simulated stock stakes in the linked object.
    CHECK(DtGameInit(&api, "survey_design") && dtg::g_b == &expected);
    CHECK(dtg::ReviewedBuild(expected.id) && !dtg::ReviewedBuild(other.id));
    CHECK(dtg::g_grid && dtg::g_cells && dtg::g_gameCam && dtg::g_rot);
    CHECK(gfn::Init(&api, "survey_design") && gfn::g_edit && gfn::g_share);
    CHECK(vehicle_switch::Supported() && contour::D6XEControlLayout());
    CHECK(contour::HoldLayout() && contour::BridgeLayout() && contour::ExcavatorLayout());
    CHECK(loader_height::Layout() && trial::blade_midpoint::Layout() && trial::blade_midpoint::ShapeLayout());
    mpown::g_ml = &api;
    mpown::g_mod = "survey_design";
    mpown::Install();
    CHECK(mpown::g_hookState == 1 && mpown::g_origDispatch[0] && mpown::g_origDispatch[1]);

    std::vector<uint8_t> site(0x18000), detached(0x600);
    const auto address = uintptr_t(site.data());
    const auto areas = staging ? uintptr_t(detached.data()) : address + 0x1650;
    const float step = .02f;
    memcpy(site.data()+0x910, &areas, sizeof areas);
    memcpy(reinterpret_cast<void*>(areas+0x42C), &step, sizeof step);
    gfn::frameSite = address;
    CHECK(gfn::SiteFor(areas) == address && trial::Empty(address));
    site[staging ? 0x121C0 : 0x163B8] = 1;
    auto& host = site[staging ? 0x11A28 : 0x15B39];
    auto& send = *reinterpret_cast<uint8_t*>(areas+0x429);
    *reinterpret_cast<uint8_t*>(areas+0x40C) = 1;
    CHECK(!gfn::Share(areas, 3) && !send); // guest
    host = 1;
    CHECK(gfn::Share(areas, 3) && send == 8);
    if (staging) {
        memset(site.data()+0x910, 0, sizeof areas);
        CHECK(!gfn::Sane(areas) && !gfn::Share(areas, 1) && send == 8);
    }
    return 0;
}
