// Offline. Only operate on a private, non-executable data copy of the public game image.
// Link the real standalone S&D object. The second process uses the ordinary plugin via a mock SDK host.
#include "../standalone/runtime.cpp"
#include <fstream>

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
    std::vector<char> raw(33303552);
    CHECK(input.read(raw.data(), raw.size()));
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(raw.data() + reinterpret_cast<const IMAGE_DOS_HEADER*>(raw.data())->e_lfanew);
    CHECK(nt->OptionalHeader.SizeOfImage == 0x21FC000);
    g_game = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x21FC000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    CHECK(g_game);
    memcpy(g_game, raw.data(), nt->OptionalHeader.SizeOfHeaders);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i=0; i<nt->FileHeader.NumberOfSections; ++i, ++section) {
        CHECK(size_t(section->PointerToRawData) + section->SizeOfRawData <= raw.size());
        CHECK(size_t(section->VirtualAddress) + section->SizeOfRawData <= 0x21FC000);
        memcpy(g_game + section->VirtualAddress, raw.data() + section->PointerToRawData, section->SizeOfRawData);
    }
    CHECK(!Matches(33303553));
    CHECK(Matches(raw.size()));
    g_game[0x1D0B759] ^= 1;
    CHECK(!Matches(raw.size()));
    g_game[0x1D0B759] ^= 1;
    g_game[0x90EAE0] ^= 1;
    CHECK(!AttachEvents() && g_loaderWrites.empty() && g_stubUsed == 0);
    g_game[0x90EAE0] ^= 1;
    wchar_t host[MAX_PATH];
    CHECK(GetModuleFileNameW(nullptr, host, MAX_PATH));
    Start(host);
    CHECK(ready && frame && tick && g_loaderWrites.size() == 5 && g_hooked.size() == 5);
    CHECK(!api.HookCall("test", 0xF51919, 0xCDD0B0, (void*)TestTick, (void**)&tick));
    CHECK(!memcmp((void*)g_kitMouseNext, "\x3a\x9c\x24\x90\x02\x00\x00\xff\x25", 9));
    char setting[48];
    CHECK(api.Setting("survey_design", "show hud", setting, sizeof setting) && !strcmp(setting, "F8"));
    CHECK(api.Setting("survey_design", "show keys", setting, sizeof setting) && !strcmp(setting, "Ctrl+K"));
    CHECK(!std::filesystem::exists("mod_configs/mod_loader.ini"));
    std::vector<uint8_t> site(0x16000);
    frame = TestFrame;
    tick = TestTick;
    KitLightTick(uintptr_t(site.data()));
    int player = -1;
    CHECK(ticks == 1 && !Session(&player) && player == 0);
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
}
