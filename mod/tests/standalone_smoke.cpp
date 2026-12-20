// Offline. Only operate on a private, non-executable data copy of the public game image.
// Link the real standalone S&D object. The second process uses the ordinary plugin via a mock SDK host.
#include <fstream>
#include "../src/keybind.h"
#include "../src/controller_input.h"
#include "../src/bladehook.h"
#include "../src/contour_control.h"
#include "../src/mpowner.h"

#include "../standalone/runtime.cpp"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)
static int frames, ticks;
static bool guiOk;
static void TestFrame(uintptr_t) {
    MLImGui g{};
    guiOk = api.ImGui(&g) && g.context == ImGui::GetCurrentContext() && g.font_bold != nullptr;
    ++frames;
}
static void TestTick(uintptr_t) { ++ticks; }

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 3);
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<char> raw(34397464);
    CHECK(input.read(raw.data(), raw.size()));
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(raw.data() + reinterpret_cast<const IMAGE_DOS_HEADER*>(raw.data())->e_lfanew);
    CHECK(nt->OptionalHeader.SizeOfImage == 0x2305000);
    g_game = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x2305000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    CHECK(g_game);
    memcpy(g_game, raw.data(), nt->OptionalHeader.SizeOfHeaders);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i=0; i<nt->FileHeader.NumberOfSections; ++i, ++section) {
        CHECK(size_t(section->PointerToRawData) + section->SizeOfRawData <= raw.size());
        CHECK(size_t(section->VirtualAddress) + section->SizeOfRawData <= 0x2305000);
        memcpy(g_game + section->VirtualAddress, raw.data() + section->PointerToRawData, section->SizeOfRawData);
    }
    CHECK(!Matches(33303552)); // former public
    CHECK(!Matches(34386712)); // former staging
    CHECK(!Matches(34397465));
    MLApi old{};
    old.version = ML_API_VERSION;
    old.game_id = "25c710534b58";
    old.game = g_game;
    old.Log = ApiLog;
    CHECK(!DtGameInit(&old, "survey_design") && !dtg::g_b);
    CHECK(Matches(raw.size()));
    g_game[0x1E075B9] ^= 1;
    CHECK(!Matches(raw.size()));
    g_game[0x1E075B9] ^= 1;
    g_game[0x971330] ^= 1;
    CHECK(!AttachEvents() && g_loaderWrites.empty() && g_stubUsed == 0);
    g_game[0x971330] ^= 1;
    wchar_t host[MAX_PATH];
    CHECK(GetModuleFileNameW(nullptr, host, MAX_PATH));
    Start(host);
    CHECK(ready && frame && tick && g_loaderWrites.size() == 5 && g_hooked.size() == 5);
    CHECK(!api.HookCall("test", 0xFAC204, 0xD3DD70, (void*)TestTick, (void**)&tick));
    CHECK(!memcmp((void*)g_kitMouseNext, "\x3a\x9c\x24\x50\x02\x00\x00\xff\x25", 9));
    if (!wcscmp(argv[2], L"fresh")) {
        CHECK(std::filesystem::is_regular_file("mod_configs/survey_design.ini"));
        frame(0);
        const std::filesystem::path output = "mod_configs/survey_design";
        for (auto folder : {"site_data", "import", "share", "civil3d"})
            CHECK(std::filesystem::is_directory(output / folder));
        CHECK(std::filesystem::is_regular_file(output / "README.txt"));
        CHECK(std::filesystem::is_regular_file(output / "import/README.txt"));
        puts("PASS first launch creates Standalone settings, survey folders and instructions");
        return 0;
    }
    char setting[48];
    CHECK(api.Setting("survey_design", "show hud", setting, sizeof setting) && !strcmp(setting, "F8"));
    CHECK(api.Setting("survey_design", "show keys", setting, sizeof setting) && !strcmp(setting, "Ctrl+End"));
    CHECK(api.KeyName("survey_design", "show map", setting, sizeof setting) && !strcmp(setting, "Alt+M"));
    CHECK(!api.KeyName("survey_design", "area survey", setting, sizeof setting) && !*setting);
    // Round-trip every picker label through the actual loader parser in this disposable profile.
    for (const auto& group : keybind::groups) for (const auto& key : group.keys) {
        const keybind::Choice choice{key,true,true,false};
        CHECK(api.SetSetting("survey_design", "area survey", choice.Text(true).c_str()) == 1);
        CHECK(api.KeyName("survey_design", "area survey", setting, sizeof setting) && setting == choice.Text());
    }
    CHECK(api.SetSetting("survey_design", "area survey", "none") == 1);
    CHECK(!api.KeyName("survey_design", "area survey", setting, sizeof setting) && !*setting);
    CHECK(api.SetSetting("survey_design", "show map", "Alt+Shift+M") == 1);
    CHECK(api.KeyName("survey_design", "show map", setting, sizeof setting) && !strcmp(setting, "Alt+Shift+M"));
    CHECK(!std::filesystem::exists("mod_configs/mod_loader.ini"));
    DIJOYSTATE2 joystick{};
    for (auto& hat : joystick.rgdwPOV) hat = 0xffffffff;
    joystick.lX = 32767;
    joystick.lZ = -32767;
    CHECK(controller::ReadButtons(joystick).none());
    joystick.rgbButtons[127] = 0x80;
    joystick.rgdwPOV[0] = 9000;
    const auto buttons = controller::ReadButtons(joystick);
    CHECK(buttons.count()==2 && buttons[127] && buttons[129]);
    if (!wcscmp(argv[2], L"standalone")) frame(0); // read the disposable controller bindings
    std::vector<uint8_t> site(0x18000);
    frame = TestFrame;
    tick = TestTick;
    KitLightTick(uintptr_t(site.data()));
    int player = -1;
    CHECK(ticks == 1 && !Session(&player) && player == 0);
    uintptr_t machines[] = {111, 222};
    *reinterpret_cast<uintptr_t**>(site.data()+g_site.machines) = machines;
    *reinterpret_cast<size_t*>(site.data()+g_site.machines+8) = 2;
    auto& seat = *reinterpret_cast<int*>(site.data()+g_site.seat);
    CHECK(ApiControlled(uintptr_t(site.data())) == 111);
    seat = 1;
    CHECK(ApiControlled(uintptr_t(site.data())) == 222);
    seat = 2;
    CHECK(!ApiControlled(uintptr_t(site.data())));
    site[g_site.online] = 1;
    site[g_site.player] = 2;
    CHECK(Session(&player) && player == 2);
    site[g_site.player] = 0;
    CHECK(Session(&player) && player == 0);
    auto ctx = ImGui::CreateContext();
    *(ImGuiContext**)(g_game + imguiContext) = ctx;
    ImGui::GetAllocatorFunctions((ImGuiMemAllocFunc*)(g_game + allocFn), (ImGuiMemFreeFunc*)(g_game + freeFn), (void**)(g_game + allocUser));
    ImGui::GetIO().DisplaySize = {1920,1080};
    ImGui::GetIO().IniFilename = nullptr;
    unsigned char* pixels;
    int w, h;
    ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
    ImGui::NewFrame();
    SurveyFrame(0);
    KitHudLate(0);
    CHECK(frames == 1 && guiOk);
    ImGui::EndFrame();
    ImGui::NewFrame();
    KitHudLate(0);
    CHECK(frames == 2 && guiOk);
    ImGui::EndFrame();
    ImGui::DestroyContext();
    auto version = std::filesystem::absolute("version.dll");
    HMODULE proxy = LoadLibraryW(version.c_str());
    CHECK(proxy);
    auto bind = GetProcAddress(proxy, "ModLoaderApi");
    if (!wcscmp(argv[2], L"plugin")) {
        CHECK(bind);
        auto setup = GetProcAddress(proxy, "SetTestApi");
        CHECK(setup);
        reinterpret_cast<void (*)(MLApi*)>(setup)(&api);
        tick = frame = nullptr;
        // The simulated host already owns the events. A second plugin uses its
        // API to register without installing another set of event hooks.
        CHECK(LoadLibraryW(std::filesystem::absolute("survey_design.dll").c_str()));
        CHECK(tick && frame && g_loaderWrites.size() == 5);
        frame(0); // exercise the same settings path through the plugin
        for (const auto& hook : g_hooked) CHECK(hook.mods == 2);
        puts("PASS standard plugin binds to the existing API and chains hooks");
    } else {
        CHECK(!bind);
        auto size = GetProcAddress(proxy, "GetFileVersionInfoSizeW");
        CHECK(size && GetProcAddress(proxy, "VerQueryValueW"));
        wchar_t sys[MAX_PATH];
        GetSystemDirectoryW(sys, MAX_PATH);
        DWORD dummy;
        CHECK(reinterpret_cast<DWORD (WINAPI*)(LPCWSTR, LPDWORD)>(size)((std::filesystem::path(sys)/"kernel32.dll").c_str(), &dummy));
        puts("PASS standalone startup, settings, session, events, ImGui and version exports");
    }
    // Exercise lazy game bindings on the same non-executable image.
    CHECK(dtg::g_b == &dtg::kPublic && dtg::g_gameCam && dtg::g_autosaveHz);
    CHECK(trial::Supported());
    CHECK(grade_vehicle::MountLayout());
    blade::InitGradeControl(&api, "survey_design");
    CHECK(blade::toggleGrade && blade::Install(&api, "survey_design") && blade::readHooked);
    for (bool hooked : blade::g_hooked) CHECK(hooked);
    for (bool hooked : blade::g_nearHooked) CHECK(hooked);
    mpown::g_ml = &api; mpown::g_mod = "survey_design";
    mpown::Install();
    CHECK(mpown::g_hookState == 1 && mpown::g_origDispatch[0] && mpown::g_origDispatch[1]);
    // Relocate the actual stock excavator edge reader in the private image.
    {
        auto table=uintptr_t(g_game+0x1F43A20);
        auto& pose=*reinterpret_cast<uintptr_t*>(table+0x278);
        pose=pose-nt->OptionalHeader.ImageBase+uintptr_t(g_game);
        auto machine=uintptr_t(&table);
        using namespace contour;
        CHECK(Detect(machine)==Driver::Excavator);
        CHECK(Install(&api,"survey_design",machine,Mode::Guidance)==Driver::Guidance && !excavatorStep);
        CHECK(Install(&api,"survey_design",machine,Mode::Limit,false)==Driver::Guidance && !excavatorStep);
        g_game[0x2F980A]^=1;
        CHECK(Detect(machine)==Driver::Guidance);
        g_game[0x2F980A]^=1;
        CHECK(Install(&api,"survey_design",machine,Mode::Limit,true)==Driver::Excavator);
        CHECK(reinterpret_cast<uintptr_t>(excavatorStep)==uintptr_t(g_game+0x2EA690));
        CHECK(Install(&api,"survey_design",machine,Mode::Limit,true)==Driver::Excavator);
        puts("PASS stock excavator hydraulic binding, input layout guard and guidance fallback");
    }
    // Apply the two relocations normally done by Windows.
    for (auto v : {0x1F40CD0, 0x1F3F870}) {
        auto table = uintptr_t(g_game + v);
        auto& pose = *reinterpret_cast<uintptr_t*>(table + 0x278);
        pose = pose - nt->OptionalHeader.ImageBase + uintptr_t(g_game);
        auto expected = v == 0x1F40CD0 ? contour::Driver::Dozer : contour::Driver::Script;
        CHECK(contour::Install(&api, "survey_design", uintptr_t(&table), contour::Mode::Full) == expected);
        if (expected==contour::Driver::Script) {
            CHECK(!contour::lever);
            CHECK(contour::Install(&api, "survey_design", uintptr_t(&table), contour::Mode::Elevation, true) == expected);
            CHECK(contour::lever && contour::argument);
            puts("PASS excavator boom binding after scripted blade activation");
        }
    }
    puts("PASS camera, autosave, grade, multiplayer, stock and scripted machine bindings");
}
