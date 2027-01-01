// Offline. Only operate on a private, non-executable data copy of the staging5 game image.
// Link the real standalone S&D object. The second process uses the ordinary plugin via a mock SDK host.
#include <fstream>
#include "../src/keybind.h"
#include "../src/gamefn.h"
#include "../src/controller_input.h"
#include "../src/contour_control.h"
#include "../src/mpowner.h"
#include "../src/vehicle_switch.h"
#include "../src/loader_diagnostic.h"
#include "../src/loader_height.h"

#include "../standalone/runtime.cpp"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)
#include "vehicle_height_smoke.h"
static int frames, ticks;
static bool guiOk;
static void TestFrame(uintptr_t) {
    MLImGui g{};
    guiOk = api.ImGui(&g) && g.context == ImGui::GetCurrentContext() && g.font_bold != nullptr;
    ++frames;
}
static void TestTick(uintptr_t) { ++ticks; }

#include "plugin_profiles.h"

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 3 || argc == 4);
    const bool profiles = argc == 4;
    const bool staging = profiles ? !wcscmp(argv[2], L"staging5") : !strcmp(buildId, dtg::kStaging.id);
    const size_t imageSize = staging ? 0x20B0000 : 0x2305000;
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<char> raw(staging ? 31951640 : 34397464);
    CHECK(input.read(raw.data(), raw.size()));
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(raw.data() + reinterpret_cast<const IMAGE_DOS_HEADER*>(raw.data())->e_lfanew);
    CHECK(nt->OptionalHeader.SizeOfImage == imageSize);
    g_game = static_cast<uint8_t*>(VirtualAlloc(nullptr, imageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    CHECK(g_game);
    memcpy(g_game, raw.data(), nt->OptionalHeader.SizeOfHeaders);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i=0; i<nt->FileHeader.NumberOfSections; ++i, ++section) {
        CHECK(size_t(section->PointerToRawData) + section->SizeOfRawData <= raw.size());
        CHECK(size_t(section->VirtualAddress) + section->SizeOfRawData <= imageSize);
        memcpy(g_game + section->VirtualAddress, raw.data() + section->PointerToRawData, section->SizeOfRawData);
    }
    if (profiles) return CheckPluginProfile(staging, argv[3]);
    CHECK(!Matches(33303552)); // former public
    CHECK(!Matches(34386712)); // former staging
    CHECK(!Matches(31951641) && !Matches(33650456) && !Matches(34397464));
    MLApi old{};
    old.version = ML_API_VERSION;
    old.game_id = "25c710534b58";
    old.game = g_game;
    old.Log = ApiLog;
    CHECK(!DtGameInit(&old, "survey_design") && !dtg::g_b);
    CHECK(Matches(raw.size()));
    g_game[0x1BF26C1] ^= 1;
    CHECK(!Matches(raw.size()));
    g_game[0x1BF26C1] ^= 1;
    g_game[0x92006F] ^= 1;
    CHECK(!AttachEvents() && g_loaderWrites.empty() && g_stubUsed == 0);
    g_game[0x92006F] ^= 1;
    wchar_t host[MAX_PATH];
    CHECK(GetModuleFileNameW(nullptr, host, MAX_PATH));
    // The Python harness supplies an isolated APPDATA and pack files.
    auto account=std::filesystem::absolute("app/Dirt Town/42");
    if (std::filesystem::exists(account)) {
        std::filesystem::create_directories(account/"log");
        std::ofstream log(account/"log"/("run.fixture."+std::to_string(GetCurrentProcessId())+".log"));
        log<<"mod: loaded 'demo' 1 from "<<(account/"workshop-mods"/"123").string()<<"\n";
        log<<"mod: loaded 'manual' 1 from "<<(account/"mods"/"manual pack").string()<<"\n";
        log<<"mod: loaded 'untrusted' 1 from "<<(account/"mods"/".."/"untrusted").string()<<"\n";
        log<<"site 'start' loaded in 1 ms\n";
    }
    Start(host);
    CHECK(ready && frame && tick && g_loaderWrites.size() == 5 && g_hooked.size() == 5);
    CHECK(!api.HookCall("test", 0xE514A4, 0xC54450, (void*)TestTick, (void**)&tick));
    CHECK(!memcmp((void*)g_kitMouseNext, "\x3a\x84\x24\x60\x04\x00\x00\xff\x25", 9));
    char setting[48];
    CHECK(!api.Setting("survey_design", "experimental guest bake", setting, sizeof setting));
    CHECK(api.Setting("survey_design", "async save io", setting, sizeof setting) && !strcmp(setting, "off"));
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
    CHECK(api.Setting("survey_design", "show hud", setting, sizeof setting) && !strcmp(setting, "F8"));
    CHECK(api.Setting("survey_design", "show keys", setting, sizeof setting) && !strcmp(setting, "Ctrl+End"));
    CHECK(api.Setting("survey_design", "minimap lines", setting, sizeof setting) && !strcmp(setting, "on"));
    CHECK(api.KeyName("survey_design", "add point here", setting, sizeof setting) && !strcmp(setting, "Alt+Ins"));
    CHECK(api.KeyName("survey_design", "cycle limiter", setting, sizeof setting) && !strcmp(setting, "Alt+F5"));
    CHECK(api.KeyName("survey_design", "zero stake road", setting, sizeof setting) && !strcmp(setting, "Ctrl+F1"));
    CHECK(api.KeyName("survey_design", "cycle slip", setting, sizeof setting) && !strcmp(setting, "Ctrl+Shift+Home"));
    CHECK(api.KeyName("survey_design", "show map", setting, sizeof setting) && !strcmp(setting, "Alt+M"));
    CHECK(!api.KeyName("survey_design", "area survey", setting, sizeof setting) && !*setting);
    CHECK(api.Setting("survey_design", "language", setting, sizeof setting) && !strcmp(setting, "en"));
    CHECK(api.SetSetting("survey_design", "language", "zh-CN") == 1);
    CHECK(api.Setting("survey_design", "language", setting, sizeof setting) && !strcmp(setting, "zh-CN"));
    CHECK(api.SetSetting("survey_design", "language", "de") == 1);
    CHECK(api.Setting("survey_design", "language", setting, sizeof setting) && !strcmp(setting, "de"));
    CHECK(api.SetSetting("survey_design", "language", "en") == 1);
    CHECK(api.Setting("survey_design", "language", setting, sizeof setting) && !strcmp(setting, "en"));
    CHECK(api.Setting("survey_design", "playtest mode", setting, sizeof setting) && !strcmp(setting, "off"));
    CHECK(api.Setting("survey_design", "external diagnostics", setting, sizeof setting) && !strcmp(setting, "off"));
    for (const char* preset : {"3 button", "5 button", "off", "right mouse"}) {
        CHECK(api.SetSetting("survey_design", "radial mouse", preset) == 1);
        CHECK(api.Setting("survey_design", "radial mouse", setting, sizeof setting) && !strcmp(setting, preset));
    }
    CHECK(api.Setting("survey_design", "debug sample hz", setting, sizeof setting) && !strcmp(setting, "5"));
    CHECK(api.Setting("survey_design", "debug limit mb", setting, sizeof setting) && !strcmp(setting, "64"));
    CHECK(api.KeyName("survey_design", "debug bookmark", setting, sizeof setting) && !strcmp(setting, "Alt+End"));
    CHECK(api.KeyName("survey_design", "machine inspector", setting, sizeof setting) && !strcmp(setting, "Alt+I"));
    CHECK(api.KeyName("survey_design", "choose machine", setting, sizeof setting) && !strcmp(setting, "Alt+V"));
    CHECK(api.KeyName("survey_design", "cycle machine forward", setting, sizeof setting) && !strcmp(setting, "Alt+PgDn"));
    CHECK(api.KeyName("survey_design", "cycle machine backward", setting, sizeof setting) && !strcmp(setting, "Alt+PgUp"));
    CHECK(api.KeyName("survey_design", "return to machine", setting, sizeof setting) && !strcmp(setting, "Alt+Home"));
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
    if (std::filesystem::exists(account)) {
        auto root=std::filesystem::path("mod_configs/survey_design/vehicle_profiles");
        for (int i=0;i<300 && !std::filesystem::exists(root/"candidates.json");++i) Sleep(10);
        CHECK(std::filesystem::exists(root/"detected.json") && std::filesystem::exists(root/"candidates.json"));
        puts("PASS startup vehicle discovery before entering a seat");
    }
    // Staging5 runs against a read-only copy of the real Steam image. Never
    // call its code. Use synthetic site and stake objects for the data paths.
    CHECK(dtg::g_b == &dtg::kStaging);
    {
        CHECK(dtg::g_gameCam && dtg::g_cells && dtg::g_grid && dtg::g_ground && dtg::g_rot);
        CHECK(gfn::g_ok && gfn::g_edit && gfn::g_share);
        CHECK(g_posSlot==31 && g_site.seat==dtg::g_b->seat && g_site.player==dtg::g_b->player);
        std::vector<uint8_t> state(0x26000), stakes(0x500);
        auto base = uintptr_t(state.data()), obj = uintptr_t(stakes.data());
        auto put = [](uintptr_t ptr, auto value) { memcpy((void*)ptr, &value, sizeof value); };
        put(base+0x1C54, uint32_t(400)); put(base+0x1C58, uint32_t(200));
        put(base+0x1C64, .25f); put(base+0x1C74, -200); put(base+0x1C78, -100);
        DtMap rect{};
        CHECK(DtMapRect(base,&rect) && rect.x0==-50 && rect.z1==25 && rect.x1==50);
        // Material lookup is data-only. Do not execute the mapped game image.
        std::vector<uint8_t> materials(2*0x178);
        put(base+0x13E8,uintptr_t(materials.data())); put(base+0x13F0,uint64_t(2));
        put(uintptr_t(materials.data()),uintptr_t(""));
        put(uintptr_t(materials.data())+0x178,uintptr_t("soil"));
        put(uintptr_t(materials.data())+0x180,uint64_t(4));
        put(uintptr_t(materials.data())+0x178+0x150,.625f);
        DtMaterial out[2]{};
        CHECK(DtMaterials(base,out,2)==2 && !strcmp(out[1].name,"soil") && out[1].rgb[0]==.625f);
        put(base+0x13F0,uint64_t(33));
        CHECK(!DtMaterials(base,out,2));
        put(base+0x23D08,60.f); put(base+0x23D10,.1f);
        DtCam cam{};
        CHECK(DtCamera(base,&cam) && cam.fwd[2]==-1 && cam.fov==60);
        gfn::frameSite=base;
        put(base+0x820,1); CHECK(gfn::GradeSticks(base,false));
        CHECK(!gfn::Sane(obj)); put(base+0x910,obj); CHECK(!gfn::Sane(obj));
        put(obj+0x42C,.02f); CHECK(gfn::Sane(obj) && gfn::SiteFor(obj)==base);
        put(base+0x121C0,uint8_t(1)); put(obj+0x40C,uint8_t(1));
        CHECK(!gfn::Share(obj,3) && !stakes[0x429]);
        put(base+0x11A28,uint8_t(1));
        CHECK(gfn::Share(obj,3) && stakes[0x429]==8);
        put(base+0x910,uintptr_t(0));
        CHECK(!gfn::Sane(obj) && !gfn::Share(obj,4) && stakes[0x429]==8);
        gfn::frameSite=0;
        for (auto addr : {0x10AF95C,0x10B00F0,0xC48A9D,0xB47276}) {
            g_game[addr]^=1;
            gfn::Init(&api,"survey_design");
            CHECK(!gfn::g_ok || !gfn::g_edit || !gfn::g_share);
            g_game[addr]^=1;
            CHECK(gfn::Init(&api,"survey_design") && gfn::g_edit && gfn::g_share);
        }
        puts("PASS staging5 terrain, materials, camera, stake identity, and host flags");
    }
    // Verify the D6XE native value reader signature against the actual game image.
    CHECK(contour::D6XEControlLayout());
    g_game[0x1B2B1D]^=1;
    CHECK(!contour::D6XEControlLayout());
    g_game[0x1B2B1D]^=1;
    // Exercise lazy game bindings on the same non-executable image.
    CHECK(dtg::g_gameCam && dtg::g_cells);
    // The image above is data only. All transitions below use test doubles.
    CHECK(vehicle_switch::Supported());
    for (auto address : {0x91775Au,0x917768u,dtg::kStaging.eligible,dtg::kStaging.enter,0xCA5BE3u}) {
        g_game[address] ^= 1;
        CHECK(!vehicle_switch::Supported());
        g_game[address] ^= 1;
    }
    {
        using namespace vehicle_switch;
        std::vector<uint8_t> fake(0x36000);
        const auto s = uintptr_t(fake.data());
        uintptr_t list[] = {10, 20, 0, 40, 50, 60, 70}, records[] = {11,21,0,41,51,61,71};
        int owners[] = {0,0,0,1,0,0,0};
        auto put = [&](size_t offset, auto value) { memcpy(fake.data()+offset,&value,sizeof value); };
        put(0x11820,list); put(0x11828,uint64_t(7)); put(0x11838,records); put(0x11840,uint64_t(7));
        put(0x11B18,owners); put(0x11B20,uint64_t(7)); put(0x11750,uint64_t(1));
        put(0x11A4C,1); put(0x11A50,2); put(0x11D28,-1);
        Fleet fleet;
        // No valid render camera. Use the on-foot yaw fallback.
        std::vector<uint8_t> walker(0x1200);
        list[1] = uintptr_t(walker.data());
        *reinterpret_cast<float*>(list[1]+0x1190) = 1.5707963f;
        float bearing = 0;
        CHECK(DtHeading(s,&bearing) && fabs(bearing-90) < .01);
        CHECK(fleet.Read(s) && fleet.current.index == fleet.walker);
        // Exclude walker, empty slot, remote machine and a local machine refused by the game.
        auto allowed = +[](uintptr_t,uint64_t i) { return i != 4; };
        auto enter = +[](uintptr_t site,uint64_t i) { *reinterpret_cast<int*>(site+0x11A4C)=int(i); };
        CHECK(fleet.Cycle(1,allowed).index == 5 && fleet.Cycle(-1,allowed).index == 0);
        int releases = 0;
        auto stop = [&]{ ++releases; };
        auto chosen = fleet.Cycle(1,allowed);
        list[5] = 61;
        CHECK(!fleet.Transfer(chosen,allowed,enter,stop) && !releases);
        list[5] = 60;
        put(0x121C0,uint8_t(1));
        CHECK(!fleet.Transfer(chosen,allowed,enter,stop) && !releases);
        put(0x121C0,uint8_t(0));
        put(0x11A4C,0);
        CHECK(!fleet.Transfer(chosen,allowed,enter,stop) && !releases);
        put(0x11A4C,1);
        CHECK(fleet.Transfer(chosen,allowed,enter,stop) && releases == 1);
        CHECK(fleet.Read(s) && fleet.current == chosen && !fleet.At(1,allowed).machine);
        CHECK(!fleet.Transfer(fleet.Cycle(1,allowed),allowed,[](uintptr_t,uint64_t){},stop));
        CHECK(!fleet.Cycle(1,[](uintptr_t,uint64_t){ return false; }).machine);
        put(0x11A4C,6);
        CHECK(fleet.Read(s) && fleet.Cycle(1,allowed).index == 0);
        put(0x11A4C,0);
        CHECK(fleet.Read(s) && fleet.Cycle(-1,allowed).index == 6);
        // The camera hook shortens only the transition S&D asked for.
        static float sentSpeed, sentMinimum;
        cameraTransition = +[](uintptr_t,const double*,const double*,float,float,float,float v,float m) { sentSpeed=v; sentMinimum=m; };
        auto glide = [&](double x) {
            const double pivot[4]={x,0,0,0};
            Transition(s+dtg::kStaging.cameraState+0x240,pivot,pivot,0,0,10,20,.3f);
            return sentSpeed;
        };
        int replaying=-1;
        std::vector<uint8_t> blends(0x90);
        put(kReplay,&replaying); put(kBlend,blends.data());
        put(dtg::kStaging.cameraState,0);
        const double eye[3]{}, nearby[3]={20,0,0}, distant[3]={300,0,0};
        CHECK(glide(300) == 20 && sentMinimum == .3f);             // the game's own target change
        cameraJump.Arm(s,fleet.current,GetTickCount64(),distant,eye);
        CHECK(glide(0) == 20 && glide(300) == 0 && glide(300) == 20);
        cameraJump.Arm(s,fleet.current,GetTickCount64(),nearby,eye);
        CHECK(glide(20) == 1e6f && sentMinimum == .3f && glide(20) == 20);
        for (int mode : {1,2}) {                                   // cab and free cameras
            put(dtg::kStaging.cameraState,mode);
            cameraJump.Arm(s,fleet.current,GetTickCount64(),distant,eye);
            CHECK(glide(300) == 20);
        }
        put(dtg::kStaging.cameraState,0); replaying=0; CHECK(glide(300) == 20); // replay
        const float halfway=.5f, none=0;
        replaying=-1; blends[0x20]=1; memcpy(&blends[0x80],&halfway,4); CHECK(glide(300) == 20); // scripted blend
        blends[0x20]=0; memcpy(&blends[0x80],&none,4); CHECK(glide(300) == 0);
        cameraJump.Arm(s,fleet.current,GetTickCount64(),distant,eye);
        put(kReplay,uintptr_t(0)); CHECK(glide(300) == 20); // no replay object, unknown state
        put(kReplay,&replaying);
        cameraTransition = nullptr; cameraJump = {};
        put(0x11D28,4); CHECK(!fleet.Read(s));
        put(0x11D28,-1); put(0x11A50,1); CHECK(!fleet.Read(s));
        put(0x11A50,2); put(0x11B20,uint64_t(3)); CHECK(!fleet.Read(s));
        put(0x11B20,uint64_t(7)); put(0x11840,uint64_t(4)); CHECK(!fleet.Read(s));
        put(0x11840,uint64_t(7)); put(0x11828,uint64_t(4097)); CHECK(!fleet.Read(s));
        puts("PASS machine switch signatures, solo guard, eligibility, wrap, identity and refused entry");
    }
    {
        const size_t hooks=g_hooked.size();
        for (auto address : {0x919C59u,0x922F74u,0x9032F6u,0x903C32u,dtg::kStaging.cameraTransition,0x35753u}) {
            g_game[address]^=1;
            CHECK(!vehicle_switch::InstallCamera(&api,"survey_design") && g_hooked.size()==hooks);
            g_game[address]^=1;
        }
        CHECK(vehicle_switch::InstallCamera(&api,"survey_design") && g_hooked.size()==hooks+1);
        CHECK(vehicle_switch::cameraTransition);
        puts("PASS machine switch shortens only its own verified camera transition");
    }
    CHECK(trial::Supported());
    CHECK(trial::blade_midpoint::Layout());
    CHECK(vehicle_height_smoke::Run()==0);
    g_game[0x1C2ABD]^=1;
    CHECK(!trial::blade_midpoint::Layout());
    g_game[0x1C2ABD]^=1;
    {
        // A fixed blade with an identity transform, using the real host's name reader.
        std::vector<uint8_t> machine(0x2100),def(0x1200),bodies(0x300);
        auto put=[](auto& buf,size_t offset,auto value){ memcpy(buf.data()+offset,&value,sizeof value); };
        const char* name="delivered_jk_k11_giant";
        put(machine,8,name); put(machine,16,strlen(name));
        put(machine,0x1D70,def.data()); put(machine,0x1D80,bodies.data());
        put(def,0x1184,2);
        put(bodies,0x220,1.f); put(bodies,0x234,1.f); put(bodies,0x248,1.f);
        put(bodies,0x260,20.); put(bodies,0x268,8.); put(bodies,0x270,10.);
        trial::Edge contact{16.385,7.297,10.365,0,1,0,0,0,7.4f};
        const auto base=uintptr_t(g_game);
        auto correct=[&] { return trial::blade_midpoint::Correct(uintptr_t(machine.data()),
                              base+0x1D1CB60,base+0x1C2DE0,contact); };
        put(machine,16,size_t(9));
        CHECK(correct() && contact.x==16.385); // unrelated machine with identical width
        put(machine,16,strlen(name));
        def[0x1188]=1;
        CHECK(!correct()); // interchangeable tool
        def[0x1188]=0;
        CHECK(correct() && contact.x==20 && fabs(contact.y-6.9865)<.001 && fabs(contact.z-10.93)<.001);
        // Shifted physics origin. Only a verified pair can restore the cutting line.
        std::vector<uint8_t> parts(3*0x1D0),shapes(3*0x80);
        put(def,0x20,parts.data());put(parts,2*0x1D0+0x50,shapes.data());
        put(parts,2*0x1D0+0x58,size_t(3));
        for (int i:{1,2}) {
            int box=i*0x80;
            put(shapes,box,i==1?-3.615f:3.615f);
            put(shapes,box+4,.367f);put(shapes,box+8,1.12f);
            put(shapes,box+0x10,.083f);put(shapes,box+0x14,1.47f);
            put(shapes,box+0x18,.555f);put(shapes,box+0x3c,1.f);
        }
        contact={23.615,6.897,11.675,0,1,0,0,0,7.4f};
        auto raw=contact;
        CHECK(correct() && contact.x==20 && fabs(contact.y-6.5865)<.001 && fabs(contact.z-11.13)<.001);
        contact=raw;
        put(shapes,0x80+0x14,1.4f);
        CHECK(!correct());
        put(shapes,0x80+0x14,1.47f);
        contact.y+=.01;
        CHECK(!correct());
        // K11 v11 side plates in body coordinates, including the blade origin.
        for (int box:{0x80,0x100}) {
            put(shapes,box+4,.52f);put(shapes,box+8,5.91f);
        }
        contact={16.385,7.05,15.355,0,1,0,0,0,7.4f};
        raw=contact;
        CHECK(correct() && contact.x==20 && fabs(contact.y-6.7395)<.001 && fabs(contact.z-15.92)<.001);
        contact=raw;
        put(shapes,0x80+8,5.92f);
        CHECK(!correct());
        put(shapes,0x100+8,5.92f);
        contact.z+=.01;
        CHECK(!correct()); // matching pair, wrong origin
        puts("PASS K11 fixed blade transform, plate geometry, name and attachment guards");
    }
    CHECK(grade_vehicle::MountLayout());
    CHECK(loader_diagnostic::Layout());
    CHECK(loader_height::Layout() && dtg::Is(0x3EE71C,"e87fe7ffff"));
    {
        auto table=uintptr_t(g_game+0x1D1EFB0);
        auto& pose=*reinterpret_cast<uintptr_t*>(table+0x280);
        CHECK(pose==nt->OptionalHeader.ImageBase+0x3D90E0);
        CHECK(*reinterpret_cast<uintptr_t*>(table+0x18)==nt->OptionalHeader.ImageBase+0x3EDE80);
        pose=uintptr_t(g_game+0x3D90E0);
        *reinterpret_cast<uintptr_t*>(table+0x18)=uintptr_t(g_game+0x3EDE80);
        std::vector<uint8_t> site(0x16400),bucket(0x1080);
        auto put=[](auto& buf,size_t off,auto value){memcpy(buf.data()+off,&value,sizeof value);};
        static uintptr_t machine;
        machine=uintptr_t(&table);
        uintptr_t tool=uintptr_t(bucket.data()),matched=0,registry[]={uintptr_t(&machine),1};
        put(site,dtg::kStaging.seat,1);put(site,dtg::kStaging.seat+4,2);
        put(site,0xE7A8,uintptr_t(registry));put(site,0xE5D8,uintptr_t(&tool));put(site,0xE5E0,uint64_t(1));
        put(bucket,0x1060,machine);
        auto host=api;
        const auto saved=dtg::g_ml;
        host.Controlled=[](uintptr_t){return machine;};
        host.MachineName=[](uintptr_t,char* name,int n){return snprintf(name,n,"large_loader_bucket");};
        dtg::g_ml=&host;
        CHECK(loader_height::Stock(uintptr_t(site.data()),machine,matched) && matched==tool);
        host.MachineName=[](uintptr_t,char* name,int n){return snprintf(name,n,"forks");};
        CHECK(!loader_height::Stock(uintptr_t(site.data()),machine,matched));
        dtg::g_ml=saved;
        using namespace contour;
        CHECK(Install(&api,"survey_design",uintptr_t(&table),Mode::Elevation)==Driver::Guidance);
        CHECK(!loader_height::original);
        g_game[0x3EE36B]^=1;
        CHECK(loader_height::Install(&api,"survey_design")==Driver::None && !loader_height::original);
        g_game[0x3EE36B]^=1;
        CHECK(loader_height::Install(&api,"survey_design")==Driver::Loader);
        CHECK(uintptr_t(loader_height::original)==uintptr_t(g_game+0x3ECEA0));
        CHECK(loader_height::Install(&api,"survey_design")==Driver::Loader);
        puts("PASS stock loader default guidance, hydraulic binding and mismatched input guard");
    }
    mpown::g_ml = &api; mpown::g_mod = "survey_design";
    mpown::Install();
    CHECK(mpown::g_hookState == 1 && mpown::g_origDispatch[0] && mpown::g_origDispatch[1]);
    // Relocate the actual stock excavator edge reader in the private image.
    {
        auto table=uintptr_t(g_game+0x1D20EB0);
        auto& pose=*reinterpret_cast<uintptr_t*>(table+0x280);
        pose=pose-nt->OptionalHeader.ImageBase+uintptr_t(g_game);
        auto machine=uintptr_t(&table);
        using namespace contour;
        CHECK(Detect(machine)==Driver::Excavator);
        CHECK(Install(&api,"survey_design",machine,Mode::Guidance)==Driver::Guidance && !excavatorStep);
        CHECK(Install(&api,"survey_design",machine,Mode::Limit,false)==Driver::Guidance && !excavatorStep);
        g_game[0x319CBA]^=1;
        CHECK(Detect(machine)==Driver::Guidance);
        g_game[0x319CBA]^=1;
        CHECK(Install(&api,"survey_design",machine,Mode::Limit,true)==Driver::Excavator);
        CHECK(reinterpret_cast<uintptr_t>(excavatorStep)==uintptr_t(g_game+0x310410));
        CHECK(Install(&api,"survey_design",machine,Mode::Limit,true)==Driver::Excavator);
        puts("PASS stock excavator hydraulic binding, input layout guard and guidance fallback");
    }
    // Apply the two relocations normally done by Windows.
    for (auto v : {0x1D1DFB0, 0x1D1CB60}) {
        auto table = uintptr_t(g_game + v);
        auto& pose = *reinterpret_cast<uintptr_t*>(table + 0x280);
        pose = pose - nt->OptionalHeader.ImageBase + uintptr_t(g_game);
        auto expected = v == 0x1D1DFB0 ? contour::Driver::Dozer : contour::Driver::Script;
        CHECK(contour::Install(&api, "survey_design", uintptr_t(&table), contour::Mode::Full) == expected);
        if (expected==contour::Driver::Dozer) {
            // Every address used to share the blade, against the installed executable.
            CHECK(contour::HoldLayout());
            CHECK(uintptr_t(grade_vehicle::VerifiedToggle())==uintptr_t(g_game+0xC497C0));
            g_game[0xC49862]^=1; CHECK(!grade_vehicle::VerifiedToggle()); g_game[0xC49862]^=1;
            puts("PASS stock dozer Hold Grade layout and release action");
        }
        if (expected==contour::Driver::Script) {
            CHECK(!contour::lever);
            CHECK(contour::Install(&api, "survey_design", uintptr_t(&table), contour::Mode::Elevation, true) == expected);
            CHECK(contour::lever && contour::argument);
            puts("PASS excavator boom binding after scripted blade activation");
        }
    }
    puts("PASS camera, grade, multiplayer, stock and scripted machine bindings");
}
