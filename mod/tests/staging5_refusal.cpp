// Disposable synthetic host. The only executable input is this test and the built DLLs.
#include <fstream>
#include "../src/gamefn.h"
#include "../src/stakeless.h"
#include "../src/grade_vehicle.h"
#include "../src/vehicle_switch.h"
#include "../standalone/runtime.cpp"
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(int argc, char** argv) {
    REQUIRE(argc == 2);
    const auto self = std::filesystem::absolute("refusal.exe");
    const auto size = std::filesystem::file_size(self);
    g_game = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    Start(self);
    REQUIRE(!ready && !frame && !tick && !g_stubUsed && g_loaderWrites.empty() && g_hooked.empty());
    REQUIRE(!AttachEvents(size) && g_loaderWrites.empty() && !g_stubUsed);
    REQUIRE(!std::filesystem::exists("mod_configs"));

    MLApi mock{};
    mock.version = ML_API_VERSION;
    mock.loader_version = "4.1.7";
    mock.game_id = argv[1];
    mock.steam_branch = "staging5";
    mock.game = g_game;
    mock.engine = 1;
    mock.Log = ApiLog;
    mock.Subscribe = Subscribe;
    mock.HookCall = ApiHookCall;
    dtg::g_b = &dtg::kPublic; // failure must also clear stale state
    dtg::g_grid = dtg::g_gameCam = true;
    REQUIRE(!DtGameInit(&mock, "test"));
    REQUIRE(!dtg::g_b && !dtg::g_ib && !dtg::g_grid && !dtg::g_gameCam && !dtg::g_ground && !dtg::g_rot);
    dtg::g_b = &dtg::kStaging5; // isolated data-only fixture, never passed to the DLL
    REQUIRE(!gfn::Init(&mock, "test") && !gfn::g_height && !gfn::g_rebuild && !gfn::g_edit && !gfn::g_share);
    float step[300]{};
    step[0x42c/4] = .02f;
    REQUIRE(!gfn::Sane(uintptr_t(step)) && !gfn::Rebuild(uintptr_t(step), 0));
    REQUIRE(!vehicle_switch::Supported() && !grade_vehicle::VerifiedToggle());
    trial::Edge edge{};
    REQUIRE(!trial::Supported() && !trial::Pose(1, &edge) && !trial::SiteReady(1, true));
    DtCam camera{};
    REQUIRE(!DtCamera(1, &camera));
    REQUIRE(!grade_vehicle::Vehicle(1) && !grade_vehicle::Holding(1));
    std::vector<uint64_t> site(0x13000 / 8);
    const auto address = uintptr_t(site.data());
    uintptr_t machines[] = {123, 456};
    site[staging5::machines/8] = uintptr_t(machines);
    site[staging5::machines/8+1] = 2;
    REQUIRE(dtg::MachineAt(address, 1) == 456 && dtg::MachineAt(address, 2) == 0);
    REQUIRE(ApiControlled(address) == 123 && ApiWalker(address) == 123);
    currentSite = address;
    int player = -1;
    REQUIRE(!Session(&player) && player == 0);
    reinterpret_cast<uint8_t*>(address)[staging5::online] = 1;
    *reinterpret_cast<int*>(address + staging5::player) = 1;
    REQUIRE(Session(&player) && player == 1 && ApiWalker(address) == 456);
    currentSite = 0;
    REQUIRE(Session(&player) && player == -1);
    site[staging5::machines/8+1] = 4097;
    REQUIRE(!dtg::MachineAt(address, 0) && !ApiControlled(address));
    dtg::g_b = nullptr;

    auto standaloneDll = LoadLibraryW(std::filesystem::absolute("standalone.dll").c_str());
    REQUIRE(standaloneDll && !GetProcAddress(standaloneDll, "ModLoaderApi"));
    REQUIRE(GetProcAddress(standaloneDll, "GetFileVersionInfoSizeW"));
    auto host = LoadLibraryW(std::filesystem::absolute("version.dll").c_str());
    REQUIRE(host);
    auto setup = reinterpret_cast<void(*)(MLApi*)>(GetProcAddress(host, "SetTestApi"));
    REQUIRE(setup);
    setup(&mock);
    REQUIRE(LoadLibraryW(std::filesystem::absolute("survey_design.dll").c_str()));
    REQUIRE(!frame && !tick && !g_stubUsed && g_loaderWrites.empty() && g_hooked.empty());
    REQUIRE(!std::filesystem::exists("mod_configs"));
    return 0;
}
