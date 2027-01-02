// Runs the mod's own start, setup and sweep code for the reviewed graders and scrapers on a fake seat.
// No game or loader process. Vehicle files are invented unless --installed names the real folder (read only).
//   reviewed_tracking_integration [--installed <workshop-mods folder>]
//   --buckets <folder> starts the installed loaders and excavators that follow Hold Grade or get lever braking.
//   --field <folder> runs the flat pad with those packs plus the R9800 and R956.
#include <windows.h>
#define SD_PANEL_FIXTURE
static ULONGLONG fixtureClock = 100000;
static ULONGLONG FixtureTickCount() { return fixtureClock; }
static SHORT FixtureKeyState(int) { return 0; }
static HWND fixtureFocus = nullptr;
static HWND FixtureWindow() { return fixtureFocus; }
#define GetTickCount64 FixtureTickCount
#define GetForegroundWindow FixtureWindow
#define GetFocus FixtureWindow
#define GetAsyncKeyState FixtureKeyState
#include "../src/survey_design.cpp"
#undef GetAsyncKeyState
#undef GetFocus
#undef GetForegroundWindow
#include <array>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using std::string;
using grade_profile::Mode;
static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { ++failures; printf("FAIL %d [%s]: %s\n", __LINE__, scenario.c_str(), #expr); } } while (0)
static string scenario, vehicle, lastLog, lastToast, savedOutput;
static bool nameFails = false;
static int online = 0, playerNumber = 0, simulator = 0;   // the fake session
static int hooks = 0;
static int toggles = 0;                                    // presses of the game's Hold Grade
static string otherTool = "delivered_excavator_bucket";     // whatever hangs on the machine
static trial::Edge edge;
static bool Accessor(uintptr_t, trial::Edge* e) { *e = edge; return true; }
static void Nothing() {}

// ---- the fake game: only the bytes and fields the mod reads
static uint8_t* image;
static std::vector<uint8_t> site(0x18000), machine(0x2300), definition(0x1200), parts(128 * 0x1D0), bodies(128 * 0x100),
    shapes(12 * 0x80);
static uintptr_t rows[3];
static void Bytes(size_t at, const char* hex) {
    for (; *hex; hex += 2) image[at++] = uint8_t(strtoul(string(hex, 2).c_str(), nullptr, 16));
}
template <class T> static void Put(std::vector<uint8_t>& to, size_t at, const T& v) {
    if (at > to.size() || sizeof v > to.size()-at) throw std::out_of_range("mock vehicle field");
    memcpy(to.data() + at, &v, sizeof v);
}
static void Column(int body, size_t at, float x, float y, float z) {
    const float c[]{x, y, z};
    Put(bodies, body * 0x100 + at, c);
}
static int Toggle(uintptr_t) {
    if (online && simulator != playerNumber) return 3;       // the game refuses a machine another player's game steps
    ++toggles;
    machine[0x5BC] ^= 1;
    machine[0x5C4] = machine[0x5BC];                         // no stakes near: a level hold
    return machine[0x5BC] ? 0 : 1;
}
static void Game(MLApi& api) {
    image = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x2000000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    // trial::Supported, MountLayout and the hook sites.
    Bytes(0xC48E8A, "41ff9080020000"); Bytes(0xC493B9, "ff9080020000"); Bytes(0x10A9ACB, "488d8604060000");
    Bytes(0x10A9AEB, "488d8600060000"); Bytes(0x10A9AF7, "488d86f0050000"); Bytes(0x10A9B0A, "e881efb9ff");
    Bytes(0x106118D, "498b96e0e50000"); Bytes(0x10611A4, "498b86d8e50000"); Bytes(0x10611D6, "4d8b074939986010000075e7");
    Bytes(0x17F7A10, "488b4118480568060000c3"); Bytes(0x46735C, "400fb6d6"); Bytes(0x46759E, "0fb65424214889d9");
    Bytes(0x4674F8, "4889d9"); Bytes(0x467428, "4889d9"); Bytes(0x467778, "c5fb104c24384889d9");
    Bytes(0x17F1860, "5756534883ec304889ce89d74c89c385");
    // The grade reader: its real first bytes, then a call to Accessor and the matching way out.
    Bytes(0x1C2DE0, "534881ece0000000c5f811b424d0000000"); Bytes(0x1C2DF1, "4c8b89701d0000450fb691f0110000");
    Bytes(0x1C2E00, "48b80000000000000000ffd0c5f810b424d00000004881c4e00000005bc3");
    const auto target = uintptr_t(&Accessor);
    memcpy(image + 0x1C2E02, &target, sizeof target);
    Bytes(0x1C2E30, "4180b988110000007466"); Bytes(0x1C2EA0, "4d638184110000"); Bytes(0x1C2EC6, "e8d5faffff");
    Bytes(0x1C2A12, "49c1e2084c0392801d0000"); Bytes(0x1C2ABD, "c4c17d106260c4410057ffc4c17c5a6a20c4c17c5a5a30c4c17c5a5240");
    Bytes(0x1C2A9A, "4d69c0d00100004c0346204d8b5858498b405049c1e307"); Bytes(0x1C2AE0, "c57a106818c57a105014");
    Bytes(0x1C2AFA, "c578104030");
    *reinterpret_cast<uintptr_t*>(image + 0x1D1CB60 + 0x280) = uintptr_t(image) + 0x1C2DE0;

    // Hold Grade: its layout guard, then the real start of the action followed by a jump to the fake one.
    Bytes(0x10A7BB7, "80beec05000000"); Bytes(0x10A7BC0, "80bef405000000"); Bytes(0x10A9AD7, "8b96f8050000");
    Bytes(0x10A9B15, "84c00f85cce0ffff"); Bytes(0x10A9B1D, "c686ec05000000"); Bytes(0xC48A94, "31c083fa07775c");
    Bytes(0xC4969A, "c7830806000000000000"); Bytes(0xC49716, "668993f4050000");
    Bytes(0xC49390, "5756534881ecd0000000488b02"); Bytes(0xC49836, "80baec0500000075214c89c14883c438e945fbffff");
    Bytes(0xC49860, "31c0c682ec05000000"); Bytes(0xC497C0, "4883ec384989c883b9501a0100020f857c000000");
    Bytes(0xC497D4, "4883c43848b80000000000000000ffe0");
    const auto press = uintptr_t(&Toggle);
    memcpy(image + 0xC497DA, &press, sizeof press);

    dtg::g_b = &dtg::kStaging; dtg::g_ib = image; dtg::g_ml = &api; ml = &api;
    g_site = uintptr_t(site.data()); g_machine = uintptr_t(machine.data());
    Put(machine, 0, uintptr_t(image) + 0x1D1CB60);
    Put(machine, 0x1D70, uintptr_t(definition.data())); Put(machine, 0x1D80, uintptr_t(bodies.data()));
    Put(definition, 0x20, uintptr_t(parts.data()));
    machine[0xCA4] = 2;
    rows[2] = g_machine;
    Put(site, dtg::g_b->mach, uintptr_t(rows)); Put(site, dtg::g_b->mach + 8, size_t(3));
    Put(site, dtg::g_b->seat, int(2)); Put(site, dtg::g_b->seat + 4, int(2));

    api.version = 5;
    api.Controlled = [](uintptr_t s) { return dtg::MachineAt(s, *reinterpret_cast<int*>(s + dtg::g_b->seat)); };
    api.Session = [](int* p) { if (p) *p = online ? playerNumber : 0; return online; };
    api.Simulator = [](uintptr_t, uintptr_t) { return simulator; };
    api.PlayerPos = [](uintptr_t, double* p) { p[0] = p[1] = p[2] = 0; return 1; };
    api.MachineName = [](uintptr_t item, char* out, int n) {
        if (nameFails) return 0;
        strcpy_s(out, size_t(n), item==g_machine ? vehicle.c_str() : otherTool.c_str());
        return 1;
    };
    api.Setting = [](const char*, const char* key, char* out, int n) {
        strcpy_s(out, size_t(n), !strcmp(key, "output folder") ? savedOutput.c_str() : !strcmp(key, "follow curves") ? "Ctrl+T" : "");
        return 1;
    };
    api.KeyName = [](const char*, const char*, char* out, int n) { strcpy_s(out, size_t(n), "Ctrl+F9"); return 1; };
    api.KeyPressed = [](const char*, const char*) { return 0; };
    api.Toast = [](const char* text) { lastToast=text; };
    api.Log = [](const char*, const char* fmt, ...) {
        char line[1024]; va_list a; va_start(a, fmt); vsnprintf(line, sizeof line, fmt, a); va_end(a); lastLog = line;
    };
    api.HookCall = [](const char*, uint32_t at, uint32_t, void*, void** orig) {
        ++hooks;
        *orig = (void*)Nothing;
        // The loader redirects the call in the live image, even after tracking is disarmed.
        if (at == 0x10A9B0A) Bytes(at, "e812345600");
        return 1;
    };
}
// The cutting body, level across the road, with the edge at its middle.
static void Body(int index, float width, double y = 10) {
    Put(definition, 0x1184, index);
    Column(index, 0x20, 0, 0, 1); Column(index, 0x30, 0, 1, 0); Column(index, 0x40, -1, 0, 0);
    const double at[]{50, y + .5, 80};
    Put(bodies, index * 0x100 + 0x60, at);
    edge = {50, y, 80, 0, 0, 0, 1, 0, width};
}

// ---- vehicle files: ordinary script patterns, so the generic check alone says Full
static fs::path root;
static void Write(const fs::path& path, const string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}
static string Item(float width) {
    return R"([scripts]
step = "tool.luau"
[[grade_hold]]
name = "hold"
edge = { body = "blade", across = [1,0,0], width = )" + std::to_string(width) + R"( }
tilt_lock = true
releases = "float"
[[body]]
name = "frame"
[[body]]
name = "arm"
[[body]]
name = "blade"
[[joint]]
name = "raise"
kind = "hinge"
parent = "frame"
child = "blade"
min_deg = -10
max_deg = 10
[[ram]]
joint = "raise"
ask = "lift.value"
[[control]]
name = "lift"
kind = "axis"
ends = ["down", "up"]
)";
}
struct Vehicle { const char* id; float width; };
constexpr Vehicle vehicles[]{{"other_grader", 4.f}, {"gh_140h_dozer", 3.658f}, {"gh_140h_gewicht", 3.658f},
    {"cat24m", 7.3152f}, {"cat24m_centennial", 7.3152f}, {"scraper_627f", 3.16f}, {"cat_657ng", 3.846f}};
static void Files() {
    const auto pack = root / "mods" / "pack";
    string manifest = "version = 1\n";
    for (const auto& v : vehicles) {
        manifest += "[[item]]\nid = \"" + string(v.id) + "\"\nfile = \"" + v.id + ".toml\"\n";
        Write(pack / (string(v.id) + ".toml"), Item(v.width));
    }
    Write(pack / "mod.toml", manifest);
    Write(pack / "tool.luau", R"(
local hold = machine.grade("hold")
function step(dt)
    if machine.lever("lift") > tune.hold_release then hold:let_go() end
    if hold:engaged() then
        lift:ask(hold:error())
        if hold:locked() then tilt:ask(hold:cross_error()) end
    end
end
)");
    const auto log = root / "log" / ("run.1." + std::to_string(GetCurrentProcessId()) + ".log");
    Write(log, "mod: loaded 'pack' 1 from " + root.generic_string() + "/mods/pack\nsite 'hill' loaded in 1.0 s\n");
    g_logPath = log.string();
    std::replace(g_logPath.begin(), g_logPath.end(), '/', '\\');
    g_logNext = UINT64_MAX;
}

// ---- starts
enum class Seat { Entered, Absent, WrongBuild, Stale };
static calibration::Model Reviewed(const vehicle_presets::Grade& g) {
    calibration::Model m;
    m.build = "d92831bb5c11"; m.id = g.id; m.revision = g.revision; m.attachment = "none"; m.fixedWidth = g.width;
    string rest(g.linkage);
    std::vector<string> links;
    for (size_t at = 0;;) {
        const auto cut = rest.find('/', at);
        links.push_back(rest.substr(at, cut - at));
        if (cut == rest.npos) break;
        at = cut + 1;
    }
    for (size_t i = 0; i < links.size(); i += 2) m.bodies.emplace(links[i], int(i / 2));
    for (size_t i = 1; i < links.size(); i += 2) {
        auto& j = m.joints[links[i].substr(0, links[i].find(':'))];
        j.parent = links[i - 1]; j.child = links[i + 1]; j.kind = links[i].substr(links[i].find(':') + 1);
    }
    return m;
}
static const char* copy = "";     // how the game numbers a second machine of the same kind
static void Reset(const Vehicle& v) {
    contour::Clear(); g_follow = false; g_trial.reset(); nameFails = false;
    vehicle = "delivered_" + string(v.id) + copy;
    Body(2, v.width);
    vehicle_wizard::Enter();
}
static std::shared_ptr<contour::Session> Start(bool project) {
    g_independent = project;
    if (!project) {
        trial::Run run{g_site, g_machine, g_bank.front()};
        run.road.halfWidth = 10;
        g_trial = std::make_shared<trial::Run>(std::move(run));
    }
    hooks = 0;
    ToggleFollow();
    return contour::active.load();
}
static void GenericStarts() {
    using vehicle_wizard::ui;
    for (const auto& v : vehicles) for (bool project : {true, false})
        for (auto seat : {Seat::Entered, Seat::Absent, Seat::WrongBuild, Seat::Stale}) {
            const bool control = v.id == string("other_grader");
            scenario = string(v.id) + copy + (project ? " project " : " trial ") + std::to_string(int(seat));
            Reset(v);
            CHECK(ui.eligible && ui.model.id == v.id && ui.dirs.size() == 1);
            CHECK(!ui.promptUntil);                 // entering a seat never opens calibration for a player
            recorder::debug.budget = 1;
            Reset(v);
            CHECK(!ui.promptUntil == !vehicle_wizard::NeedsPrompt());
            recorder::debug.budget = 0;
            Reset(v);
            CHECK(ui.automatic == control);                             // the panel must agree with the start
            // The files really do pass the generic check, so only the gate can hold these back.
            CHECK(grade_profile::Resolve(vehicle, LoadedModDirs(), ReadDefinition).mode == Mode::Full);
            if (seat == Seat::Absent) ui = {};
            if (seat == Seat::WrongBuild) ui.model.build = "25c710534b58";
            if (seat == Seat::Stale)    // matched on entry, but the files on disk have since changed
                for (const auto& g : vehicle_presets::grades) if (g.id == v.id) {
                    ui.model = Reviewed(g);
                    CHECK(vehicle_presets::MatchGrade(ui.model, v.width).grade == &g);
                }
            // Held back means S&D never answers the script itself. On an S&D project the vehicle's own Hold Grade
            // takes over, whatever was chosen in the calibration panel. Otherwise it is guidance.
            const bool held = project && !control;
            for (int panel = 0; panel < (control ? 1 : 3); ++panel) {
                ui.limiter = panel == 1; ui.height = false; ui.model.verifiedMount = panel == 2;
                const auto s = Start(project);
                CHECK(s && s->mode == (control ? Mode::Full : held ? Mode::Elevation : Mode::Guidance));
                if (!s) { printf("  %s\n", lastLog.c_str()); continue; }
                CHECK(s->driver == (control ? contour::Driver::Script : held ? contour::Driver::Native : contour::Driver::Guidance));
                CHECK(control || hooks <= int(held));
                if (!control && !held) CHECK(lastLog.find("guidance only: ") != string::npos);
                contour::Clear(); g_follow = false;
            }
        }
}

// Loaders and excavators that S&D moves through the game's own Hold Grade, and shovels it can only brake.
static void Mount(const char* name) {
    static std::vector<uint8_t> tool(0x1100);
    static uintptr_t item = 0;
    item = uintptr_t(tool.data());
    if (name) otherTool = name;
    Put(tool, 0x1060, name ? g_machine : uintptr_t(0));
    Put(site, 0xE5D8, uintptr_t(&item)); Put(site, 0xE5E0, size_t(name ? 1 : 0));
}
static void Follows(bool loader, bool wheelLoader=false) {
    toggles = 0;
    auto s = Start(true);
    CHECK(s && s->driver == contour::Driver::Native && s->mode == Mode::Elevation && hooks <= 1);
    if (!s) { printf("  %s\n", lastLog.c_str()); return; }
    CHECK(!s->BucketGuide() && (s->run->tipAllowance > 0) == loader);
    CHECK(std::abs(s->hold.captureM - (wheelLoader ? .6096 : .15)) < 1e-9);
    edge.y = 10.08;
    for (unsigned i = 0; i <= contour::kSettleSteps; ++i) CheckSeatTick(g_site);
    CHECK(s->hold.owned && toggles == 1 && !machine[0x5C4] && s->HasSample() && contour::Following(fixtureClock));
    float y = 0, gx = 1, gz = 1;
    const auto field = reinterpret_cast<float*>(g_machine + 0x5C0);
    CHECK(contour::Query(g_site, -1, 50, 80, field, &gx, &gz) && std::abs(*field - 10) < .002 && std::abs(gx) + std::abs(gz) < .001);
    if (vehicle_wizard::ui.model.id=="ovlov_l180") {
        // L180 v5, front and arm at the recorded lower stop. Use a level
        // front frame and rotate the arm about its declared negative X axis.
        using namespace vehicle_wizard;
        CHECK(s->hold.loaderLift.count==4 && s->hold.loaderLift.parent==1 && s->hold.loaderLift.arm==2);
        CHECK(TrackingClash() && ui.keyClash->control=="Hitch" && ui.clashUntil);
        const auto deadline=ui.clashUntil;
        RemindKeyClash(deadline+1);
        CHECK(ui.clashUntil==deadline);
        Put(definition,0x28,size_t(4));
        Column(1,0x20,1,0,0); Column(1,0x30,0,1,0); Column(1,0x40,0,0,1);
        auto arm=[](double deg) {
            const float a=float(deg*std::numbers::pi/180);
            Column(2,0x20,1,0,0); Column(2,0x30,0,cosf(a),-sinf(a)); Column(2,0x40,0,sinf(a),cosf(a));
        };
        edge.y=10.145;
        arm(-29.84);
        for(int i=0;i<20;++i) CheckSeatTick(g_site);
        CHECK(!s->hold.liftLimit);
        arm(-39.848);
        for(int i=0;i<14;++i) CheckSeatTick(g_site);
        CHECK(!s->hold.liftLimit);
        CheckSeatTick(g_site);
        CHECK(s->hold.liftLimit && s->hold.owned && toggles==1);
        edge.y=10.0; CheckSeatTick(g_site);
        CHECK(!s->hold.liftLimit && s->hold.owned);
        Put(definition,0x28,size_t(2));
        CHECK(!s->hold.loaderLift.Read(g_machine));
        Put(definition,0x28,size_t(0));
        edge.y=10.08;
    }
    CheckSeat(g_site);
    CHECK(s->stopped == contour::Stop::None);
    ToggleFollow();                                          // the same key turns both off
    CHECK(!g_follow && toggles == 2 && !machine[0x5BC]);
    // The game's own hold is the player's. Refuse to start over it, and never switch it off.
    machine[0x5BC] = 1;
    CHECK(!Start(true) && machine[0x5BC] == 1 && toggles == 2);
    machine[0x5BC] = 0;
    // The driver's own game steps the machine, so host and guest get the same hold.
    for (int who : {0, 1, 3}) {
        online = 1; playerNumber = simulator = who; toggles = 0;
        s = Start(true);
        CHECK(s && s->driver == contour::Driver::Native);
        if (!s) { printf("  %s\n", lastLog.c_str()); break; }
        edge.y = 10.08;
        for (unsigned i = 0; i <= contour::kSettleSteps; ++i) CheckSeatTick(g_site);
        CHECK(s->hold.owned && toggles == 1 && contour::Query(g_site, -1, 50, 80, field, &gx, &gz) && std::abs(*field - 10) < .002);
        ToggleFollow();
        CHECK(!g_follow && toggles == 2 && !machine[0x5BC]);
        // Another player's game takes the machine over. S&D lets go and leaves the hold without a surface, so whichever
        // game steps it next releases it.
        s = Start(true);
        for (unsigned i = 0; s && i <= contour::kSettleSteps; ++i) CheckSeatTick(g_site);
        CHECK(s && s->hold.owned);
        simulator = who + 1;
        CheckSeatTick(g_site);
        CHECK(s && s->stopped == contour::Stop::Seat && !s->hold.owned && *reinterpret_cast<int*>(g_machine + 0x5C8) == -1);
        CHECK(!contour::Following(fixtureClock));
        machine[0x5BC] = 0;
        contour::Clear(); g_follow = false;
        CHECK(!Start(true) && toggles == 3);                 // and not while that player has it
        contour::Clear(); g_follow = false;
    }
    online = playerNumber = simulator = 0; toggles = 2;
    // Guidance chosen for this seat and stake tracking stay guidance.
    vehicle_wizard::ui.guidance = true;
    s = Start(true); CHECK(s && s->mode == Mode::Guidance && toggles == 2);
    contour::Clear(); g_follow = false; vehicle_wizard::ui.guidance = false;
    s = Start(false); CHECK(s && s->mode == Mode::Guidance && toggles == 2);
    contour::Clear(); g_follow = false; g_trial.reset();
}
static void StockLoaderRearm() {
    // B034.5: arming the stock loader once must not disable tracking for the entire session.
    scenario = "stock loader rearm";
    image[0x10A9B0A + 1] ^= 1;
    CHECK(!contour::Supported());
    image[0x10A9B0A + 1] ^= 1;
    const auto previous = *reinterpret_cast<uintptr_t*>(g_machine);
    static uintptr_t loaderTable[90]{};
    loaderTable[0x280 / 8] = uintptr_t(&Accessor);
    Put(machine, 0, uintptr_t(loaderTable));
    Mount("large_loader_bucket");
    vehicle = "large_loader";
    Body(2, 2.72f);
    vehicle_wizard::Enter();
    CHECK(Start(true) && hooks == 1);
    CHECK(contour::active.load() && std::abs(contour::active.load()->hold.captureM - .6096) < 1e-9);
    ToggleFollow();
    CHECK(!g_follow && !machine[0x5BC]);
    CHECK(contour::Supported());
    contour::loaderCaptureCm = 15;
    CHECK(Start(true) && hooks == 0);
    CHECK(contour::active.load() && contour::active.load()->hold.captureM == .15);
    if (g_follow) ToggleFollow();
    contour::loaderCaptureCm = 91.44;
    CHECK(Start(true) && hooks == 0);
    CHECK(contour::active.load() && std::abs(contour::active.load()->hold.captureM - .9144) < 1e-9);
    contour::loaderCaptureCm = 60.96;
    if (g_follow) ToggleFollow();
    image[0x10A9B0A + 1] ^= 1;
    CHECK(!contour::Supported());
    image[0x10A9B0A + 1] ^= 1;
    Put(machine, 0, previous);
    CHECK(contour::Detect(g_machine) == contour::Driver::Script);
    Mount(nullptr);
}
static void HoldStarts() {
    using vehicle_wizard::ui;
    const auto pack = root / "mods" / "pack";
    const auto manifest = ReadDefinition((pack / "mod.toml").string());
    auto add = [&](const char* id, const string& text) {
        Write(pack / "mod.toml", manifest + "[[item]]\nid = \"" + id + "\"\nfile = \"" + id + ".toml\"\n");
        Write(pack / (string(id) + ".toml"), text);
        scenario = id;
        Reset({id, 2.f});
        CHECK(ui.eligible);
    };
    const string head = "[scripts]\nstep = \"tool.luau\"\n[[body]]\nname = \"frame\"\n[[body]]\nname = \"arm\"\n[[body]]\nname = \"bucket\"\n"
        "[[joint]]\nname = \"boom\"\nkind = \"hinge\"\nparent = \"frame\"\nchild = \"arm\"\nmin_deg = -10\nmax_deg = 10\n";
    auto control = [](const char* name, const char* a, const char* b) {
        return "[[control]]\nname = \"" + string(name) + "\"\nkind = \"axis\"\nends = [\"" + a + "\", \"" + b + "\"]\n";
    };
    const string hold = "[[grade_hold]]\nname = \"hold\"\n";
    const string lift = control("lift", "down", "up"), boom = control("boom", "lower", "raise") + control("stick", "out", "in") + control("bucket", "dump", "curl");
    // An engine servo, with a tool the calibration cannot name at all.
    for (const char* tool : {"delivered_large_loader_bucket", "delivered_somebody_elses_bucket"}) {
        Mount(tool);
        add("servo_loader", "# " + string(110000, 'x') + "\n" + head + lift + hold + "edge = \"pinned\"\nservo = { drives = \"lift_ram\" }\n");
        CHECK(ui.bridge == (tool[10] == 'l') && (!ui.bridge || !vehicle_wizard::NeedsPrompt()));
        Follows(true);
    }
    Mount("excavator_bucket");
    add("script_hoe", head + boom + hold + "edge = \"pinned\"\n");
    CHECK(ui.bridge);
    Follows(false);
    // A grader nobody reviewed, and a reviewed one whose blade code changed: both have a blade that steers.
    Mount(nullptr);
    auto grader = head + control("swing", "left", "right") + lift + hold + "edge = { body = \"moldboard\", across = [1,0,0], width = 2.0 }\ntilt_lock = true\n";
    grader.replace(grader.find("\"bucket\""), 8, "\"moldboard\"");
    add("somebody_elses_grader", grader);
    CHECK(ui.bridge && !vehicle_wizard::NeedsPrompt() && vehicle_wizard::WorkInProgress());
    Follows(true);
    Write(pack / "mod.toml", manifest);
    for (const auto& v : vehicles) if (v.id != string("other_grader")) {
        scenario = string("changed ") + v.id;
        Reset(v);
        CHECK(ui.eligible && ui.bridge && !ui.automatic && !vehicle_wizard::NeedsPrompt());
        Follows(true);
    }
    Mount("excavator_bucket");
    add("script_hoe", head + boom + hold + "edge = \"pinned\"\n");
    // The tool comes off while S&D holds.
    auto s = Start(true);
    edge.y = 10.05;
    for (unsigned i = 0; i <= contour::kSettleSteps; ++i) CheckSeatTick(g_site);
    CHECK(s && s->hold.owned);
    Mount(nullptr);
    CheckSeatTick(g_site);
    CHECK(s && s->stopped == contour::Stop::Pose && !machine[0x5BC]);
    contour::Clear(); g_follow = false;
    // The game's own loader. No definition and no script.
    const auto script = *reinterpret_cast<uintptr_t*>(g_machine);
    static uintptr_t stock[90]{};
    stock[0x280 / 8] = uintptr_t(&Accessor);
    for (const char* tool : {"large_loader_bucket", "delivered_large_loader_bucket", "delivered_large_loader_bucket_2"}) {
        Mount(tool);
        Put(machine, 0, uintptr_t(stock));
        scenario = tool;
        contour::Clear(); g_follow = false; g_trial.reset(); vehicle = "large_loader";
        Body(2, 2.72f);
        vehicle_wizard::Enter();
        CHECK(ui.eligible && ui.tool && ui.bridge && !vehicle_wizard::NeedsPrompt());   // no false attachment notice
        Follows(true,true);
    }
    Put(machine, 0, script);
    Mount(nullptr);
    // No grade control in the script at all. The declared levers are braked, without calibration.
    Write(pack / "levers.luau", "function step(dt)\nfor _, r in rows do r.ram:ask(machine.lever(r.lever)) end\nend\n");
    auto text = head + boom + hold + "edge = { body = \"bucket\", across = [1,0,0], width = 2.0 }\n";
    text.replace(text.find("tool.luau"), 9, "levers.luau");
    add("shovel", text);
    CHECK(ui.leverOnly && !ui.bridge);
    s = Start(true);
    CHECK(s && s->mode == Mode::Limit && s->excavator && s->driver == contour::Driver::Script);
    if (s) {
        edge.y = 10.3;
        CHECK(contour::BucketInput(*s, "boom", 1) == 1);
        const double distant = contour::BucketInput(*s, "boom", -1);
        s->Tick(); edge.y = 10.01;
        CHECK(distant < 0 && distant > -1 && contour::BucketInput(*s, "boom", -1) == 0 && contour::BucketInput(*s, "boom", 1) == 1);
        CHECK(contour::BucketInput(*s, "swing", .7) == .7);
    } else printf("  %s\n", lastLog.c_str());
    contour::Clear(); g_follow = false;
    Write(pack / "mod.toml", manifest);
}

// The real files, copied to the fake account and only read. Skips a pack that is not installed.
static void InstalledBuckets(const fs::path& mods) {
    using namespace vehicle_wizard;
    const auto pack = root / "mods" / "pack";
    enum Way { Loader, Arm, Levers };
    constexpr struct { const char *dir, *id; float width; Way way; const char* body; } packs[]{
        {"3855909325", "gh_wa900", 0, Loader, ""}, {"3857690351", "mudiron_mi_tcl350", 4.54f, Loader, "cutting_blade"},
        {"3857690351", "mudiron_mi_tcl600_classic", 4.54f, Loader, "cutting_blade"},
        {"3858324027", "gh_r978_gp", 0, Arm, ""}, {"3858324027", "gh_r978_thumb", 0, Arm, ""},
        {"3858324027", "gh_r978_tilt", 0, Arm, ""}, {"3858324027", "gh_r978_volume", 2.96f, Arm, "jaw"},
        {"3858473566", "atelier_r920", 0, Arm, ""}, {"3858473566", "r926_direct", 0, Arm, ""},
        {"3858473566", "atelier_r938", 0, Arm, ""}, {"3858473566", "atelier_r956", 0, Arm, ""},
        {"3860936251", "cherry_cat330_grey", 0, Arm, ""}, {"3860936251", "cherry_cat330_tilt_nothumb", 0, Arm, ""},
        {"3860936251", "cherry_cat330_tr", 0, Arm, ""}, {"3860936251", "cherry_cat330_std", 0, Arm, ""},
        {"3856288700", "r9800_hd_standard", 4.9f, Levers, "bucket"}, {"3856723862", "komatsu_pc7000", 5.2f, Levers, "scoop"}};
    unsigned seen = 0;
    for (const auto& p : packs) {
        const auto from = mods / p.dir;
        const auto manifest = ReadDefinition((from / "mod.toml").string());
        const string file(grade_profile::ItemFile(manifest, p.id));
        scenario = string("installed ") + p.id;
        if (file.empty()) { printf("SKIP %s\n", scenario.c_str()); continue; }
        ++seen;
        fs::remove_all(pack);
        Write(pack / "mod.toml", manifest);
        for (const auto& e : fs::directory_iterator(from)) {
            const auto type = e.path().extension();
            if (type == ".toml" || type == ".luau") fs::copy_file(e.path(), pack / e.path().filename(), fs::copy_options::overwrite_existing);
        }
        Mount(p.width ? nullptr : "excavator_bucket");
        Reset({p.id, p.width ? p.width : 1.6f});
        CHECK(ui.eligible);
        const auto profile = grade_profile::Resolve(vehicle, LoadedModDirs(), ReadDefinition);
        printf("%s: %s (%s)\n", scenario.c_str(), p.way == Levers ? "lever braking" : "Hold Grade", profile.reason);
        if (p.way != Levers) { CHECK(ui.bridge); Follows(p.way == Loader, string(p.id) == "gh_wa900"); continue; }
        const int body = vehicle_presets::CuttingBody(ui.model);
        CHECK(!ui.bridge && body >= 0);
        if (body < 0) continue;
        Body(body, p.width, 10.05);
        const auto s = Start(true);
        CHECK(s && s->mode == Mode::Limit && s->boom == grade_profile::Boom::Boom && s->stickKey && s->curlKey);
        if (s) CHECK(contour::BucketInput(*s, "boom", -1) > -.2 && contour::BucketInput(*s, "boom", 1) == 1);
        else printf("  %s\n", lastLog.c_str());
        contour::Clear(); g_follow = false;
        // The game answers with one side wall, as it does on a slope. Its twin on the other side gives the middle.
        for (int walls : {2, 1}) {
            for (int i = 0; i < 2; ++i) {
                trial::scraper_lip::Box wall{};
                wall.centre[0] = i < walls ? (i ? -2.4f : 2.4f) : 0; wall.centre[1] = i < walls ? -.4f : .4f;
                wall.half[0] = .05f; wall.half[1] = .1f; wall.half[2] = .01f; wall.q[3] = 1;
                Put(shapes, i * 0x80, wall);
            }
            Put(parts, body * 0x1D0 + 0x50, uintptr_t(shapes.data())); Put(parts, body * 0x1D0 + 0x58, size_t(2));
            edge.x = 50.01f; edge.z = 82.4f;
            CHECK(!vehicle_geometry::Check(g_machine, body, edge));
            lastToast.clear();
            const auto off = Start(true);
            if (walls == 2) CHECK(off && off->mode == Mode::Limit && lastToast.starts_with("Bucket limiter armed."));
            else CHECK((!off || (off->mode == Mode::Guidance && !off->excavator)) &&
                lastToast.starts_with("Bucket limiter off. S&D cannot confirm the middle"));
            CHECK(lastToast.size() < 96);
            printf("  side wall reading, %d wall(s): %s\n", walls, lastToast.c_str());
            contour::Clear(); g_follow = false;
        }
        Put(parts, body * 0x1D0 + 0x50, uintptr_t(0)); Put(parts, body * 0x1D0 + 0x58, size_t(0));
    }
    // Every other vehicle in the folder that S&D leaves to its own Hold Grade.
    unsigned others = 0;
    for (const auto& e : fs::directory_iterator(mods)) {
        const auto manifest = ReadDefinition((e.path() / "mod.toml").string());
        std::vector<string> ids;
        grade_profile::Items(manifest, [&](std::string_view id, std::string_view) { ids.emplace_back(id); });
        const std::vector<string> dirs{e.path().string()};
        for (const auto& id : ids) {
            const auto known = std::find_if(std::begin(packs), std::end(packs), [&](const auto& p) { return id == p.id; });
            const auto p = grade_profile::Resolve(id, dirs, ReadDefinition);
            if (known != std::end(packs) || p.mode != Mode::Guidance || !p.nativeHold) continue;
            string definition;
            vehicle_presets::Resolve(dirs, id, definition, ReadDefinition);
            calibration::Model m;
            calibration::Definition(m, definition);
            fs::remove_all(pack);
            Write(pack / "mod.toml", manifest);
            for (const auto& f : fs::directory_iterator(e.path())) {
                const auto type = f.path().extension();
                if (type == ".toml" || type == ".luau") fs::copy_file(f.path(), pack / f.path().filename(), fs::copy_options::overwrite_existing);
            }
            scenario = "installed " + id + " " + e.path().filename().string();
            Mount(m.pinned ? "excavator_bucket" : nullptr);
            Reset({id.c_str(), m.fixedWidth ? m.fixedWidth : 1.6f});
            if (ui.automatic) { printf("%s: %s\n", scenario.c_str(), ui.reason.c_str()); continue; } // a reviewed grader or scraper
            CHECK(ui.eligible && ui.bridge);
            if (ui.bridge) {
                printf("%s: Hold Grade (%s)\n", scenario.c_str(), p.wheelLoader ? "wheel loader" : "standard");
                Follows(!p.slews, p.wheelLoader); ++others;
            }
            else printf("  %s %s\n", ui.reason.c_str(), ui.notice.c_str());
            contour::Clear(); g_follow = false;
        }
    }
    printf("%u more vehicles follow through Hold Grade\n", others);
    Mount(nullptr);
    CHECK(seen || others);
}

// The game's edge reader gives no edge once the vehicle's own script has failed. Say so, and never start.
static void StoppedScript() {
    scenario = "stopped script";
    std::vector<uint8_t> script(0x1C0);
    uint8_t reader[0x30];
    memcpy(reader, image + 0x1C2E00, sizeof reader);
    Reset(vehicles[0]);
    CHECK(!contour::ScriptStopped(g_machine));
    Bytes(0x1C2E00, "31c04881c4e00000005bc3");                          // no edge
    Bytes(0x1C2E17, "488b91c02200004885d2740d80babc01000002");
    auto refused = [&](const char* reason) {
        lastLog.clear();
        CHECK(!Start(true) && !hooks && lastLog.find(reason) != string::npos);
    };
    refused("cannot read a grading edge");                                     // no script object
    Put(machine, 0x22C0, uintptr_t(script.data()));
    for (uint8_t state : {uint8_t(0), uint8_t(1)}) { script[0x1BC] = state; refused("cannot read a grading edge"); }
    script[0x1BC] = 2;
    CHECK(contour::ScriptStopped(g_machine));
    refused("own script stopped");
    image[0x1C2E17] ^= 1;                                                // another build's layout
    CHECK(!contour::ScriptStopped(g_machine));
    Put(machine, 0x22C0, uintptr_t(0));
    memcpy(image + 0x1C2E00, reader, sizeof reader);
    Reset(vehicles[0]);
    CHECK(Start(true));
    contour::Clear(); g_follow = false;
}

// Host and guests follow the live Game stakes with their own machine, and let go when it or the stakes change.
static void Multiplayer() {
    using contour::Stop;
    const auto design = g_design; const auto banks = g_bank; const auto stake = g_stake;
    const auto width = g_roadWidth;
    auto stop = [] { contour::Clear(); g_follow = false; g_trial.reset(); };
    auto stakes = [&] {
        stake::Feature road, other;
        road.area = 1; road.name = "Blue road"; road.pts = {{20, 80, 10, 1, 1}, {50, 80, 10, 2, 2}, {80, 80, 10, 3, 3}};
        other.area = 3; other.name = "Green road"; other.pts = {{20, 200, 10, 1, 1}, {50, 200, 10, 2, 2}, {80, 200, 10, 3, 3}};
        g_design.f = {road, other}; g_stake = 0;
        RefreshGeometry();
    };
    auto start = [&] { stop(); hooks = 0; lastLog.clear(); ToggleFollow(); return contour::active.load(); };
    scenario = "multiplayer";
    Reset(vehicles[0]);
    g_independent = false; g_live = g_fromSticks = true; g_roadWidth = 10;
    online = 1;
    stakes();
    CHECK(g_bank.size() == 2);
    for (int who : {0, 2}) for (int sim : {who, -1}) {                 // host, guest, and an edition without the answer
        scenario = "multiplayer player " + std::to_string(who) + " simulator " + std::to_string(sim);
        playerNumber = who; simulator = sim;
        CHECK(!SoloSession() && SeatSession() && TrackStakes());
        auto s = start();
        CHECK(s && s->driver == contour::Driver::Script && s->mode == Mode::Full && s->run->project && !s->sharesHold);
        if (!s) { printf("  %s\n", lastLog.c_str()); continue; }
        CHECK(StakesArmed() && !ZeroTrial());                          // the design stays live and editable
        BuildAlignments();
        CHECK(g_bank.size() == 2);
        CheckSeatTick(g_site);
        CHECK(s->stopped == Stop::None);
        contour::Demand demand;
        edge.y = 10.1;
        CHECK(contour::Measure(*s, demand) && demand.lift < 0);        // a high blade is asked down to the stakes
        edge.y = 10;
        // someone else's colour moves: keep going. This road moves: let go.
        g_design.f[1].pts[1].y = 11; RefreshGeometry();
        CHECK(SameStakeSurface(*s->run) && TrackingElement() == g_trackingElement);
        g_design.f[0].pts[1].y = 10.5; RefreshGeometry();
        CHECK(!SameStakeSurface(*s->run));
        stakes();
        CHECK(SameStakeSurface(*s->run));
        g_roadWidth = 8; RefreshGeometry();
        CHECK(!SameStakeSurface(*s->run));
        g_roadWidth = 10; RefreshGeometry();
        auto cancels = [&](Stop why, auto change, auto restore) {
            auto t = start();
            CHECK(t);
            change(); CheckSeatTick(g_site);
            CHECK(t && t->stopped == why);
            restore(); CheckSeatTick(g_site);
            CHECK(t && t->stopped == why);                             // never resumes by itself
        };
        cancels(Stop::Target, [] { g_stake = 3; }, [] { g_stake = 0; });
        cancels(Stop::Target, [] { g_live = false; }, [] { g_live = true; });
        cancels(Stop::Seat, [&] { simulator = who + 1; }, [&] { simulator = sim; });
        cancels(Stop::Seat, [] { playerNumber = -1; }, [&] { playerNumber = who; });
        cancels(Stop::Seat, [&] { playerNumber = simulator = who + 1; }, [&] { playerNumber = who; simulator = sim; });
        cancels(Stop::Seat, [] { online = 0; }, [] { online = 1; });
        cancels(Stop::Seat, [] { Put(site, dtg::g_b->seat, int(1)); }, [] { Put(site, dtg::g_b->seat, int(2)); });
        cancels(Stop::Native, [] { Put(machine, 0x5BC + dtg::g_machShift, uint8_t(1)); },
                [] { Put(machine, 0x5BC + dtg::g_machShift, uint8_t(0)); });
        StopContour();
        CHECK(!g_trial && !g_follow);
    }
    scenario = "multiplayer refusals";
    playerNumber = simulator = 2;
    simulator = 0; CHECK(!start() && !hooks);                          // the host still steps this machine
    simulator = -2; CHECK(!start() && !hooks);
    simulator = 2; playerNumber = -1; CHECK(!start() && !hooks);       // joining
    playerNumber = 2; g_independent = true;                            // local S&D points on this player's machine
    {
        auto t = start();
        CHECK(t && t->run->project && !StakesArmed() && t->mode == Mode::Full);
        playerNumber = 3; CheckSeatTick(g_site);
        CHECK(t && t->stopped == Stop::Seat);
        playerNumber = 2; stop();
        playerNumber = -1; CHECK(!start() && !hooks);                  // joining
        playerNumber = 2;
    }
    g_independent = false; hooks = 0; g_live = false; CHECK(!start() && !hooks);
    g_live = true; g_trackUnderBlade = false;
    g_stake = kNoStake; CHECK(!start() && !hooks);
    g_trackUnderBlade = true;                                          // guests get the stakes under the blade too
    { auto t = start(); CHECK(t && g_stake == 1 && StakesArmed() && t->run->Feature() == 0); }
    g_stake = 0; online = 0; CHECK(!start() && !hooks);                // solo Game stakes keep Hold Grade, as before
    online = 1;
    scenario = "multiplayer straight road";
    g_design.f.resize(1); g_design.f[0].pts = {{20, 80, 10, 1, 1}, {80, 80, 10, 2, 2}}; RefreshGeometry();
    CHECK(g_bank.empty());
    auto s = start();
    CHECK(s && s->run->road.total > 59 && SameStakeSurface(*s->run));
    g_design.f[0].unlinked = true; RefreshGeometry();
    CHECK(!start());
    scenario = "multiplayer pad";
    stake::Feature pad;
    pad.pad = true; pad.area = 1; pad.name = "Blue pad";
    pad.pts = {{40, 70, 10, 1, 1}, {60, 70, 10, 2, 2}, {60, 90, 10, 3, 3}, {40, 90, 10, 4, 4}};
    stake::ShapePad(pad); g_design.f = {pad}; RefreshGeometry();
    s = start();
    CHECK(s && s->run->directPad && SameStakeSurface(*s->run));
    g_design.f[0].pts[2].y = 10.2; RefreshGeometry();
    CHECK(s && !SameStakeSurface(*s->run));
    // A local project needs no network snapshot or native stake source.
    stop(); g_independent = true; g_live = false;
    for (int who : {0, 2}) for (bool isPad : {false, true}) {
        scenario = "local project player " + std::to_string(who) + (isPad ? " pad" : " road");
        playerNumber = simulator = who;
        stakes();
        if (isPad) g_design.f = {pad};
        g_design.f[0].elementId = 7;
        RefreshGeometry();
        Put(machine, 0x5BC + dtg::g_machShift, uint8_t(1));
        CHECK(!start() && !hooks);
        Put(machine, 0x5BC + dtg::g_machShift, uint8_t(0));
        auto local = start();
        CHECK(local && local->run->project && bool(local->run->directPad) == isPad && !local->sharesHold);
        CHECK(!StakesArmed() && g_trackingElement == 7);
        if (local) {
            contour::Demand demand;
            edge.y = 10.1;
            CHECK(contour::Measure(*local, demand) && demand.lift < 0);
            edge.y = 10;
            simulator = who == 0 ? 2 : 0;
            CheckSeatTick(g_site);
            CHECK(local->stopped == Stop::Seat);
            CHECK(!start() && !hooks);
        }
    }
    scenario = "multiplayer calibration";
    stop(); g_haveSeatTick = true;
    g_independent = true; vehicle_wizard::ui.open = true;
    vehicle_wizard::StartSweep();
    CHECK(!vehicle_wizard::ui.sweep.Running());                        // sweeps move the tool by themselves: solo only
    stop(); vehicle_wizard::ui = {};
    online = playerNumber = simulator = 0;
    g_independent = g_live = g_fromSticks = false; g_roadWidth = width;
    g_design = design; g_bank = banks; g_stake = stake;
}

// ---- sweeps
static string Dump(double angle) {
    const string state = "[machine 2 other_grader]\nseated 1\ncarries -\nspeed 0\njoints raise " + std::to_string(angle) + "\n";
    uint32_t crc = ~0u;
    for (unsigned char c : state) {
        crc ^= c;
        for (int i = 0; i < 8; ++i) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    auto word = [](size_t v) { return string{char(v), char(v >> 8)}; };
    auto dword = [&](size_t v) { return word(v) + word(v >> 16); };
    const string fields = word(20) + word(0) + word(8) + dword(0) + dword(size_t(uint32_t(~crc))) + dword(state.size() + 5) +
        dword(state.size()) + word(9) + word(0);
    const string file = dword(0x04034b50) + fields + "state.txt" + char(1) + word(state.size()) + word(~size_t(state.size())) + state;
    const string dir = dword(0x02014b50) + word(20) + fields + string(14, '\0') + "state.txt";
    const auto path = root / "dump.zip";
    Write(path, file + dir + dword(0x06054b50) + dword(0) + word(1) + word(1) + dword(dir.size()) + dword(file.size()) + word(0));
    return path.string();
}
static double ridge = 0;            // height of a 20 cm wide soil ridge between the old five probes
static bool noGround = false;
static float Ground(uintptr_t, float, float z) {
    if (noGround) return NAN;
    return float(9 + (std::abs(z - 80.5f) < .1f ? ridge : 0));
}
struct SweepCase {
    const char* name;
    double low;                     // edge height where the first move stops
    double settleTo;                // where it has sunk to before the reading
    double ridge = 0;
    bool late = false;              // soil comes up during the capture itself, under a still edge
    bool declared = false;          // the vehicle file names the travel
    double angle = -8;              // reading at the first stop
    bool accepted = false;
    bool noGround = false;
};
static void SweepRun(const SweepCase& c) {
    using namespace vehicle_wizard;
    scenario = c.name;
    Reset(vehicles[0]);
    g_independent = true; ridge = c.ridge; noGround = c.noGround;
    ui.open = true;
    auto& saved = ui.model.axes.at(0);
    saved.Set(0, 1, false); saved.Set(1, -7, false); saved.Set(2, 7, false);
    ui.source = "Local";
    edge.y = 10;
    StartSweep();
    auto& b = ui.sweep;
    CHECK(b.Running() && b.axes.size() == 1);
    if (!b.Running()) { printf("  %s\n", ui.notice.c_str()); return; }
    if (!c.declared) { b.draft[0].low.reset(); b.draft[0].high.reset(); }   // as for a vehicle that names no limits
    for (int i = 0; i < 2000 && b.Running(); ++i) {
        fixtureClock += 50;
        if (auto p = contour::probe.load()) p->Input("lift", 0);
        const bool first = b.position == 1, second = b.position == 2;
        if (b.phase == Sweep::Move && fixtureClock > b.since + 450) {
            const double to = first ? c.low : 11, step = std::clamp(to - edge.y, -.05, .05);
            edge.y += step;
        }
        if (b.phase == Sweep::Settle && first && edge.y > c.settleTo) edge.y = std::max(c.settleTo, edge.y - .01);
        if (b.phase == Sweep::Capture) {
            if (c.late && first) ridge = c.low - 9;
            // One frame of the capture passes before the finished dump arrives.
            SweepFrame(fixtureClock);
            fixtureClock += 50;
            if (!b.Running()) break;
            g_dump.completed = Dump(!b.position ? 0 : first ? c.angle : second ? 9.9 : 0);
            g_dump.marked = fixtureClock;
        }
        g_f8Key = {};
        SweepFrame(fixtureClock);
        g_dump = {};
    }
    CHECK(!ui.sweep.Running() && !contour::probe.load());
    const auto& a = ui.model.axes.at(0);
    const bool kept = a.value[0] == 1 && a.value[1] == -7 && a.value[2] == 7, replaced = a.value[1] == c.angle && a.value[2] == 9.9;
    CHECK(c.accepted ? replaced : kept);
    if (c.accepted ? !replaced : !kept) printf("  %s\n", ui.notice.c_str());
    CHECK(ui.samples.count == 3);                                       // refused by the check, not by an abort
    CHECK(ui.source == (c.accepted ? "Draft" : "Local"));
    CHECK(!g_follow && !contour::active.load());
    ui = {};
}
static void Sweeps() {
    dtg::g_ground = Ground;
    for (const SweepCase& c : {
        SweepCase{"clear at both ends", 9.4, 9.4, 0, false, false, -8, true},
        SweepCase{"6 cm clear, held there", 9.06, 9.06, 0, false, false, -8, true},
        SweepCase{"6 cm clear, then settles onto soil", 9.06, 9.0},
        SweepCase{"settles 3 cm but stays 7 cm clear", 9.10, 9.07},
        SweepCase{"stopped on soil", 9.0, 9.0},
        SweepCase{"ridge between the old probes", 9.4, 9.4, .38},
        SweepCase{"soil under it during the capture", 9.4, 9.4, 0, true},
        SweepCase{"no ground reading", 9.4, 9.4, 0, false, false, -8, false, true},
        SweepCase{"declared limit reached near soil", 9.02, 9.02, 0, false, true, -9.8, true},
        SweepCase{"declared limit not reached", 9.4, 9.4, 0, false, true, -8}}) SweepRun(c);
    dtg::g_ground = nullptr;
}

// ---- the real files, when they are on this PC
static trial::scraper_lip::Box Plate(float x, float y, float z, float hx, float hy, float hz, double degrees = 0) {
    trial::scraper_lip::Box b{};
    b.centre[0] = x; b.centre[1] = y; b.centre[2] = z; b.half[0] = hx; b.half[1] = hy; b.half[2] = hz;
    b.q[0] = float(std::sin(degrees * std::numbers::pi / 360)); b.q[3] = float(std::cos(degrees * std::numbers::pi / 360));
    return b;
}
static void InstalledStarts(const string& mods) {
    using namespace vehicle_wizard;
    const std::vector<string> dirs{mods + "/3857045197", mods + "/3856439828", mods + "/3855889043", mods + "/3860672674"};
    for (const auto& g : vehicle_presets::grades) for (bool project : {true, false}) {
        scenario = "installed " + string(g.id) + copy + (project ? " project" : " trial");
        Reset({g.id.data(), g.width});
        string text;
        const auto revision = Resolve(dirs, string(g.id), text);
        if (revision.empty()) { printf("SKIP %s\n", scenario.c_str()); continue; }
        ui = {};
        ui.machine = g_machine; ui.name = vehicle; ui.dirs = dirs; ui.toolName = "none";
        ui.model.build = dtg::g_b->id;
        const auto draft = Detected(string(g.id), revision, text);
        CHECK(draft);
        if (!draft) continue;
        ui.model = draft->model; ui.model.build = dtg::g_b->id; ui.model.attachment = "none"; ui.eligible = true;
        ui.model.core = vehicle_presets::Core(dirs, string(g.id), Read);
        const int body = vehicle_presets::CuttingBody(ui.model);
        CHECK(body >= 0);
        if (body < 0) continue;
        Body(body, g.width, 10.02);
        const bool lip = g.id == "scraper_627f";
        trial::Edge heel{};
        if (lip) {                  // an invented bowl of the reviewed kind, its floor heel lowest
            std::array<trial::scraper_lip::Box, 12> bowl;
            bowl.fill(Plate(0, 1, -1, .5f, .1f, .1f));
            bowl[0] = Plate(0, -.63f, -.4f, 1.5f, .02f, 1.5f);
            bowl[1] = Plate(0, -.61f, 1.23f, 1.54f, .02f, .22f, 6);
            for (int i = 0; i < 12; ++i) Put(shapes, i * 0x80, bowl[i]);
            Put(parts, 4 * 0x1D0 + 0x50, uintptr_t(shapes.data())); Put(parts, 4 * 0x1D0 + 0x58, size_t(12));
            trial::blade_midpoint::Frame f{};
            trial::scraper_lip::Box boxes[12];
            trial::blade_midpoint::Vec at{};
            CHECK(trial::scraper_lip::Read(g_machine, f, boxes) && trial::scraper_lip::Find(boxes, 12, at));
            // Bring the true lip to grade.
            const double origin[]{50, 10.02 - at.y, 80};
            Put(bodies, 4 * 0x100 + 0x60, origin);
            f.origin = {origin[0], origin[1], origin[2]};
            const auto low = trial::scraper_lip::World(f, bowl[0].Corner(0)), back = trial::scraper_lip::World(f, bowl[0].Corner(0));
            edge.x = low.x; edge.y = std::min(low.y, back.y); edge.z = low.z;
            heel = edge;
        }
        CheckTracking();
        CHECK(ui.automatic && ui.mode == g.mode);
        if (g.id=="cat24m" && project) {
            ui.account=root.string();
            const auto path=root/"player"/"bindings.toml";
            const string drive="[mod.cat24m.pedal]\nstick = '-left y'\n";
            Write(path,drive);
            RefreshBindings();
            CHECK(ui.sharedInput && ui.sharedInput->release=="blade_left");
            Write(path,drive+"[mod.cat24m.blade_left]\nstick = ''\n[mod.cat24m.blade_right]\nstick = ''\n"
                             "[mod.cat24m.blade_height]\nstick = 'right y'\n[mod.cat24m.slope]\nstick = 'right x'\n");
            RefreshBindings();
            CHECK(!ui.sharedInput);
            {   // the real pack puts frame articulation on T
                const auto before=ui.model.controls;
                ui.model.controls={{"frame_bend","Frame articulation","axis",{{"key","\"T / R\""}}}};
                RefreshBindings();
                CHECK(ui.keyClash && ui.keyClash->control=="Frame articulation");
                static std::set<string> heard;                          // installed runs revisit a vehicle
                const bool first=heard.insert(ui.model.id).second;
                lastLog.clear();
                WarnKeyClash();
                CHECK((lastLog.find("Frame articulation")!=string::npos)==first);
                lastLog.clear();
                WarnKeyClash();
                CHECK(lastLog.empty());                                 // once
                RemindKeyClash(1000);
                CHECK(ui.clashUntil==9000);
                Write(path,drive+"[mod.cat24m.frame_bend]\nkey = 'G / H'\n[mod.cat24m.blade_left]\nstick = ''\n");
                RefreshBindings();
                CHECK(!ui.keyClash && !ui.clashUntil);
                ui.model.controls=before;
                Write(path,drive+"[mod.cat24m.blade_left]\nstick = ''\n[mod.cat24m.blade_right]\nstick = ''\n");
                RefreshBindings();
            }
        }
        auto s = Start(project);
        CHECK(s);
        if (!s) { printf("  %s\n", lastLog.c_str()); continue; }
        CHECK(s->mode == (project ? g.mode : Mode::Guidance));          // control needs an S&D project
        CHECK(!project || (s->checks.lip == lip && s->edgeBody == body && s->checks.reviewed));
        if (!project) continue;
        contour::Demand demand;
        CHECK(contour::Measure(*s, demand) && s->stopped == contour::Stop::None);
        CHECK(!g_design.f.front().pad || (s->run->directPad && !s->run->tipAllowance &&
              std::abs(demand.lift+.02)<.002 && std::abs(demand.tilt)<.001));
        if (!lip) continue;
        nameFails = true;           // the raw heel comes through on the very next reading
        CHECK(!contour::Measure(*s, demand) && s->stopped == contour::Stop::Pose);
        contour::Clear(); g_follow = false; nameFails = false;
        edge.width = 3.162f;        // inside the profile's 1 cm, but not the exact lip width: refused at the start
        CHECK(!Start(true) && lastLog.find("Cannot verify the cutting edge centre") != string::npos);
        edge = heel;
        CHECK(Start(true));
        s = contour::active.load();
        edge.width = 3.162f;
        CHECK(s && !contour::Measure(*s, demand) && s->stopped == contour::Stop::Pose);
    }
    contour::Clear(); g_follow = false;
}

// Optional field set. Only copy definitions and scripts to the fake account, never run them.
static void BucketStarts(const fs::path& mods) {
    using namespace vehicle_wizard;
    const auto pack=root/"mods"/"pack";
    auto load=[&](const char* dir,const char* id,const char* script,float width) {
        scenario=id;
        for (auto file:{string("mod.toml"),string(id==std::string_view("cat245bme")?"cat245b":id)+".toml",string(script)})
            Write(pack/file,ReadDefinition((mods/dir/file).string()));
        Reset({id,width});
        CHECK(ui.eligible && ui.model.id==id);
    };
    load("3856288700","r9800_hd_standard","r9800_step.luau",4.9f);
    const int body=vehicle_presets::CuttingBody(ui.model);
    CHECK(body>=0 && ui.leverOnly && vehicle_presets::BoomAxis(ui.model,4.9f));
    if (body>=0) {
        Body(body,4.9f,10.10);
        vehicle_response::Test test;
        double y=12;
        test.Begin(fixtureClock,y);
        for (int i=0;i<70 && test.phase!=test.Done;++i) {
            fixtureClock+=50;
            y+=test.Direction()*.015;
            test.Sample(fixtureClock,y);
        }
        CHECK(test.phase==test.Done && test.result.Valid());
        ui.response=test.result; ui.height=true;
        auto s=Start(true);
        CHECK(s && s->directKey=="boom" && s->run->directPad);
        if (s) {
            double demand=0;
            for (unsigned i=0;i<contour::kSettleSteps;++i) {
                s->Tick(); demand=contour::DirectLever(*s,"boom",0);
            }
            CHECK(demand<0 && demand>=-vehicle_response::testInput);
            CHECK(contour::DirectLever(*s,"stick",.5)==.5 && s->stopped==contour::Stop::Manual);
        } else printf("  %s\n",lastLog.c_str());
    }
    // Fixed tooth profiles have no standard game grade edge.
    Put(definition,0x28,size_t(5));
    Body(3,0); Body(4,0);
    for (bool cat:{false,true}) {
        if (cat && !fs::exists(mods/"3864673040"/"mod.toml")) {
            puts("SKIP CAT 245B v32: no field files");
            continue;
        }
        const double baseY=cat ? 8.7569 : 9.11513;
        auto position=[&](double z) {
            // Pose both bodies at their common origin with the tooth line at (50,10.1,z).
            const double shared[]{cat ? 56.2177 : 71.073475,baseY+.1,z+(cat ? .16 : .3906)};
            Put(bodies,3*0x100+0x60,shared);Put(bodies,4*0x100+0x60,shared);
        };
        for (const char* suffix:{"","_2"}) {
            copy=suffix;
            position(80);
            if (cat) load("3864673040","cat245bme","cat245b_step.luau",0);
            else load("3856259909","liebherr_r9350","liebherr_r9350.luau",0);
            CHECK(ui.estimatedTeeth && ui.automatic && ui.mode==Mode::Limit && !NeedsPrompt());
            auto brake=Start(true);
            CHECK(brake && brake->estimatedTeeth && brake->driver==contour::Driver::Script &&
                  brake->mode==Mode::Limit && brake->excavator && !brake->BucketGuide());
            if (!brake) {printf("  %s\n",lastLog.c_str());continue;}
            CHECK(brake->estimatedTeeth==(cat ? &vehicle_geometry::cat245b : &vehicle_geometry::r9350));
            const auto previous=contour::limiter.load();
            contour::limiter=contour::Limiter::Hard;
            auto input=[&](const char* key,double value) { return contour::BucketInput(*brake,key,value); };
            CheckSeatTick(g_site);
            const auto down=input("boom",-1);
            CHECK(down<0 && down>-.2 && std::abs(brake->gapM.load()-.10)<.001 && brake->limitReads);
            CHECK(input("boom",1)==1 && input("swing",-.8)==-.8);
            CHECK(input("stick",1)==1 && input("bucket",-1)==-1);
            for (int i:{3,4}) Put(bodies,i*0x100+0x60+8,baseY+.09);
            CheckSeatTick(g_site);
            CHECK(input("boom",-1)==0 && input("stick",1)==0 && input("bucket",-1)==0);
            contour::limiter=contour::Limiter::Soft;
            CheckSeatTick(g_site);
            CHECK(input("boom",-1)>-1 && input("boom",1)==1 && input("track_left",.6)==.6);
            contour::limiter=contour::Limiter::Off;
            CheckSeatTick(g_site);
            CHECK(input("boom",-1)==-1 && input("stick",1)==1 && input("bucket",-1)==-1);
            contour::limiter=contour::Limiter::Hard;
            position(89.5);
            CheckSeatTick(g_site);
            CHECK(input("boom",-1)>-.2 && brake->coverage==contour::Coverage::Partial);
            position(92);
            CheckSeatTick(g_site);
            CHECK(input("boom",-1)==-1 && brake->coverage==contour::Coverage::None);
            position(80);
            CheckSeatTick(g_site);
            CHECK(input("boom",-1)>-.2 && brake->coverage==contour::Coverage::Full);
            // Offline release models at default tune. The speeds approximate maximum
            // closing contributions at reach, not a live soil or load test.
            for (double hz:{50.,60.}) for (unsigned axes:{1u,2u,4u,3u,7u}) for (double initial:{.18,5.}) {
                position(92); CheckSeatTick(g_site); input("boom",0);
                position(80);
                double gap=initial, demand[3]{}, rate[3]{}, lowest=gap;
                // The CAT curl alone takes nearly three seconds to cover 5 m even at full speed.
                for (int step=0;step<6*hz;++step) {
                    for (int i:{3,4}) Put(bodies,i*0x100+0x60+8,baseY+gap);
                    CheckSeatTick(g_site);
                    const double v[]={-input("boom",axes&1?-1:0),(cat?-1:1)*input("stick",axes&2?(cat?-1:1):0),input("bucket",axes&4?1:0)};
                    for (int i=0;i<3;++i) {
                        CHECK(v[i]>=0 && v[i]<=1);
                        if (!cat) demand[i]+=std::clamp(v[i]-demand[i],-4./hz,2./hz);
                        else {
                            constexpr double ease[]={.90,.78,.55};
                            const double want=std::max(0.,v[i]-.06)/.94;
                            const double w=3.9/(ease[i]*(want==0?.6:1.));
                            rate[i]+=(w*w*(want-demand[i])-2*w*rate[i])/hz;
                            demand[i]=std::clamp(demand[i]+rate[i]/hz,-1.,1.);
                            if (std::abs(want-demand[i])<.004 && std::abs(rate[i])<.1) {demand[i]=want;rate[i]=0;}
                        }
                    }
                    if (cat) gap-=(2.8*demand[0]+2.3*demand[1]+1.7*demand[2])/hz;
                    else gap-=(3.9*demand[0]+3.8*demand[1]+4.6*demand[2])/hz;
                    lowest=std::min(lowest,gap);
                }
                if (lowest<0 || lowest>=.12) printf("  %g Hz axes %u start %g lowest %g\n",hz,axes,initial,lowest);
                CHECK(lowest>=0 && lowest<.12);
            }
            Put(definition,0x28,size_t(4));
            CheckSeatTick(g_site);
            CHECK(input("boom",-1)==-1 && brake->stopped==contour::Stop::Pose);
            Put(definition,0x28,size_t(5));
            contour::Clear(); g_follow=false;
            position(80);
            ui.guidance=true;
            auto guide=Start(true);
            CHECK(guide && guide->BucketGuide() && !hooks && !guide->excavator);
            CheckSeatTick(g_site);
            CHECK(guide && guide->HasSample() && std::abs(guide->gapM.load()-.10)<.001 && guide->downScale==1);
            contour::Clear(); g_follow=false;
            ui.guidance=false;
            contour::limiter=previous;
            ui.model.revision="changed";
            CHECK(!Start(true) && !hooks);
        }
        if (cat) puts("Tested CAT 245B v32 tooth profile and valve response (simulated)");
    }
    copy="";
    std::vector<uint8_t> tool(0x1100);
    uintptr_t item=uintptr_t(tool.data());
    Put(site,0xE5D8,uintptr_t(&item)); Put(site,0xE5E0,size_t(1)); Put(tool,0x1060,g_machine);
    otherTool="excavator_bucket";
    load("3856661761","liebherr_r956","liebherr_r956.luau",1.397f);
    CHECK(ServoCarrier() && ui.tool==item && ui.model.attachment=="excavator_bucket");
    CHECK(ServoBucket("excavator_bucket_2") && !ServoBucket("excavator_bucket_2@1-123") &&
          !ServoBucket("excavator_bucket_02") && !ServoBucket("excavator_bucket_1") &&
          !ServoBucket("excavator_bucket_") && !ServoBucket("excavator_bucket_rock"));
    auto s=Start(true);
    CHECK(s && s->driver==contour::Driver::Native && !s->BucketGuide());
    if (s) {
        CheckSeatTick(g_site);
        CHECK(std::abs(s->clearance)<.001 && s->bucket.load()==contour::Bucket::Ready && !s->hold.owned);
        Put(tool,0x1060,uintptr_t(0));
        CheckSeatTick(g_site);
        CHECK(s->stopped==contour::Stop::Pose);
    } else printf("  %s\n",lastLog.c_str());
    contour::Clear();g_follow=false;
    Put(site,0xE5D8,uintptr_t(0));Put(site,0xE5E0,size_t(0));
}

// Ctrl+T starts on the surface under the blade. The selection wins while the blade is on it.
static void UnderBlade() {
    using State = TrackingPick::State;
    const auto design = g_design; const auto banks = g_bank; const auto stake = g_stake;
    const auto width = g_roadWidth;
    auto stop = [] { contour::Clear(); g_follow = false; g_trial.reset(); };
    auto start = [&](bool pick = true) { stop(); hooks = 0; g_hud.msg[0] = 0; ToggleFollow(pick); return contour::active.load(); };
    auto said = [](const char* text) { return strstr(g_hud.msg, text) != nullptr; };
    auto element = [](uint32_t id, std::vector<stake::P> pts, bool pad = false) {
        stake::Feature f;
        f.elementId = id; f.pts = std::move(pts); f.pad = pad; f.area = int(id); f.name = "Element " + std::to_string(id);
        if (pad) stake::ShapePad(f);
        return f;
    };
    auto use = [&](std::vector<stake::Feature> f) { stop(); g_design.f = std::move(f); g_proj = {}; RefreshGeometry(); };
    auto preview = [] { fixtureClock += 1000; return PreviewTrackingTarget(); };
    scenario = "under blade";
    Reset(vehicles[0]);
    g_independent = true; g_live = g_fromSticks = false; g_roadWidth = 10;
    const auto here = element(1, {{20, 80, 10, 1, 1}, {50, 80, 10, 2, 2}, {80, 80, 10, 3, 3}});
    const auto away = element(2, {{20, 200, 10, 1, 4}, {50, 200, 10, 2, 5}, {80, 200, 10, 3, 6}});
    use({here, away});
    for (size_t from : {kNoStake, size_t(3), size_t(0)}) {
        g_stake = from;
        const auto seen = preview();
        CHECK(seen.pick.state == State::Found && seen.name == "Element 1" && g_stake == from);  // looking selects nothing
        const auto s = start();
        CHECK(s && s->run->Feature() == 0 && g_trackingElement == 1);
        CHECK(g_stake == (from == 0 ? 0u : 1u));                       // the nearest point, or the selection as it was
        CHECK(said("Tracking") == (from != 0));
        // Once armed, another surface under the blade changes nothing.
        edge.z = 200; CheckSeatTick(g_site);
        CHECK(s && s->run->Feature() == 0 && g_trackingElement == 1);
        edge.z = 80;
    }
    g_stake = 3;
    CHECK(!start(false) && g_stake == 3);                              // the panel starts what it checked
    g_trackUnderBlade = false;
    CHECK(preview().name == "Element 2");
    CHECK(!start() && g_stake == 3 && said("selected road"));
    g_stake = kNoStake; CHECK(preview().pick.state == State::None && !start() && said("Select a point"));
    g_trackUnderBlade = true;
    g_map.mapHide.Set(1, true);
    CHECK(!start() && said("nearest"));                                // hidden on the map: never picked
    g_map.mapHide = 0;
    scenario = "under blade, nothing there";
    auto move = [](double z) { Put(bodies, 2 * 0x100 + 0x70, z); edge.z = z; };   // the body carries its edge
    move(100);
    for (size_t from : {kNoStake, size_t(3)}) {
        g_stake = from;
        CHECK(preview().pick.state == State::None);
        CHECK(!start() && !hooks && g_stake == from && said("nearest") && said("15.0"));
    }
    g_stake = 0; CHECK(!start() && said("outside the selected road"));
    move(80);

    scenario = "surveyed road side slope";
    {
        const auto oldGround=g_eg.Result();
        const auto oldSettings=SlopeSettings();
        const bool oldWorld=g_worldSideSlopes;
        eg::Grid ground{0,0,1,101,111};
        ground.y.resize(ground.nx*ground.nz,16);
        CHECK(g_eg.Set(ground));
        ++g_egRev;
        g_cutSlope=g_fillSlope=2; g_slopeReach=15;
        move(91);
        g_stake=kNoStake;
        CHECK(preview().pick.slope==1);
        g_worldSideSlopes=false;
        const auto session=start();
        CHECK(session && session->run->slope.direction==1 && !session->sharesHold && !session->run->chain);
        CHECK(g_stake==1);
        trial::Errors errors{};
        CHECK(session && trial::Sample(*session->run,edge,0,&errors) && std::abs(errors.centre-(edge.y-13))<1e-5);
        move(80);
        CHECK(session && !trial::Sample(*session->run,edge,0,&errors));
        const auto top=start();
        CHECK(top && !top->run->slope.grid);
        stop();
        move(91);
        g_cutSlope=0;
        CHECK(!start() && !hooks);
        g_cutSlope=2;
        g_stake=kNoStake;
        auto above=here;
        above.elementId=3; above.area=3;
        for (auto& p:above.pts) p.z=91;
        use({here,above});
        CHECK(preview().pick.feature==1 && !preview().pick.slope);
        use({here,away});
        move(80);
        g_worldSideSlopes=oldWorld;
        g_cutSlope=oldSettings.cut; g_fillSlope=oldSettings.fill; g_slopeReach=oldSettings.reach;
        CHECK(g_eg.Set(oldGround));
        ++g_egRev;
    }

    scenario = "under blade, overlap";
    use({here, element(3, {{50, 40, 10, 1, 7}, {50, 80, 10, 2, 8}, {50, 120, 10, 3, 9}})});
    g_stake = kNoStake;
    CHECK(preview().pick.state == State::Overlap);
    CHECK(!start() && !hooks && g_stake == kNoStake && said("overlap"));
    for (size_t from : {size_t(0), size_t(3)}) {
        g_stake = from;
        const auto s = start();
        CHECK(s && s->run->Feature() == from / 3 && g_stake == from);
    }

    scenario = "under blade, stacked ends";
    // Both roads were drawn toward the seam. A skewed blade straddles it before the centre crosses.
    const auto next = element(7, {{140,80,13,1,21},{110,80,11.5,2,22},{80,80,10,3,23}});
    const auto savedEdge = edge;
    auto spans = [&](bool pick = true) {
        g_stake = 0;
        auto armed = start(pick);
        CHECK(armed);
        trial::Errors err{};
        auto crossing = edge;
        crossing.x = 80; crossing.dx = .2f; crossing.dz = .9797959f;
        if (!armed || !trial::Sample(*armed->run,crossing,0,&err)) return false;
        CHECK(err.plus < err.minus);
        const auto left = trial::CentreLocation(*armed->run,crossing);
        crossing.x = 82;
        const auto right = trial::CentreLocation(*armed->run,crossing);
        CHECK(left.SameStretch(right) && right.road && right.road->feature == 1);
        CHECK(trial::Sample(*armed->run,crossing,0,&err) && std::abs(err.centre-(edge.y-10.1)) < .001);
        return true;
    };
    use({here,next});
    CHECK(spans());
    {
        auto session=contour::active.load();
        contour::Demand cmd{};
        for (double x : {79.,80.,81.,82.,81.,80.,79.}) {
            edge.x=x;
            Put(bodies,2*0x100+0x60,x);
            CheckSeatTick(g_site);
            CHECK(session && contour::Measure(*session,cmd));
            SyncTrackingRoad();
            CHECK(SelectedFeature()==(x>80 ? 1u : 0u));
            CHECK(session && !session->coverageDeadlineMs && session->stopped==contour::Stop::None);
        }
        g_stake=3; CheckTrackingTarget(); SyncTrackingRoad();
        CHECK(session && session->stopped==contour::Stop::Target && SelectedFeature()==1);
        edge=savedEdge; Put(bodies,2*0x100+0x60,edge.x);
    }
    CHECK(!spans(false));
    g_trackUnderBlade = false; CHECK(!spans()); g_trackUnderBlade = true;
    g_map.mapHide.Set(7); CHECK(!spans()); g_map.mapHide = 0;
    use({here,next,element(8,{{80,80,10,1,24},{110,100,10,2,25}})});
    CHECK(!spans());
    auto high = next; high.pts.back().y += 1;
    use({here,high}); CHECK(!spans());
    // Slightly angled end planes leave a narrow wedge at one tip. Sweep across it both ways.
    const auto approach=element(1,{{54,100,13,1,1},{50,87,10.5,2,2},{46,74,8,3,3}});
    const auto departure=element(2,{{37,40,12,1,4},{42,59,9.8,2,5},{46,74,8,3,6}});
    use({approach,departure});
    g_roadWidth=6;
    for (size_t from : {0u,1u}) {
        auto run=ProjectRun(*ProjectRoad(from));
        run.tipAllowance=contour::BladeTipAllowance(4.08f);
        ConnectTrackingRoads(run,2.04);
        trial::Location prev;
        for (int step=-100;step<=100;++step) {
            const double dz=.02*step;
            const trial::Edge e{45.45+.27*dz,8,74+dz,0,-.916f,0,.401f,0,4.08f};
            trial::Errors err{};
            const auto here=trial::CentreLocation(run,e);
            CHECK(trial::Sample(run,e,0,&err) && here.road);
            if (step>-100) CHECK(here.SameStretch(prev));
            prev=here;
        }
    }
    g_roadWidth=10;
    edge = savedEdge;
    scenario = "under blade, pass plan";
    use({here, away});
    g_pass.source = std::make_shared<trial::Run>(ProjectRun(*ProjectRoad(1)));
    g_pass.revision = g_geomRev; g_pass.element = 2;
    g_stake = 3; CHECK(!start() && g_stake == 3);                      // the plan belongs to the other road
    g_stake = kNoStake; CHECK(!start() && g_stake == kNoStake);
    g_pass = {};

    scenario = "under blade, joined pad";
    const auto pad = element(4, {{30, 70, 10, 1, 10}, {60, 70, 10, 2, 11}, {60, 90, 10, 3, 12}, {30, 90, 10, 4, 13}}, true);
    const auto lane = element(5, {{60, 80, 10, 1, 14}, {90, 80, 10, 2, 15}, {140, 80, 10, 3, 16}});
    const auto other = element(6, {{30, 80, 10, 1, 17}, {0, 80, 10, 2, 18}, {-40, 80, 10, 3, 19}});
    auto join = [&](size_t road) {
        auto link = std::make_shared<junction::PadTransition>();
        string why;
        CHECK(junction::BuildPad({*ProjectRoad(road), g_roadWidth}, pad, {false, 0, .2}, link.get(), &why));
        g_proj.pads.resize(g_design.f.size());
        g_proj.pads[road] = link;
    };
    use({pad, lane, other});
    g_stake = kNoStake;
    CHECK(PickTrackingTarget(edge).feature == 0);                      // no join: the pad alone
    join(1);
    CHECK(PickTrackingTarget(edge).feature == 1);                      // one joined road brings its approach
    g_stake = 0;
    auto s = start();
    CHECK(s && s->run->directPad && g_stake == 0);                     // a selected pad stays the target
    g_stake = kNoStake; s = start();
    CHECK(s && s->run->pad && g_trackingElement == 5);
    join(2); g_stake = kNoStake;
    CHECK(PickTrackingTarget(edge).feature == 0);                      // two approaches: neither is obvious
    stop(); edge.x = 100;
    CHECK(PickTrackingTarget(edge).feature == 1);
    edge.x = 50;
    // A road that only crosses the pad is no link.
    g_proj.pads.clear();
    use({pad, here});
    g_stake = kNoStake;
    CHECK(PickTrackingTarget(edge).state == State::Overlap);
    stop();
    g_proj = {}; g_projSig = 0;
    g_independent = false; g_roadWidth = width;
    g_design = design; g_bank = banks; g_stake = stake;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    root = fs::temp_directory_path() / ("sd-reviewed-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(root);
    savedOutput = root.string();
    static MLApi api{};
    Game(api);
    auto* context = ImGui::CreateContext();
    ImGui::SetCurrentContext(context);
    ImGui::GetIO().IniFilename = nullptr;
    fixtureFocus = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
    Files();
    stake::Feature road;
    road.elementId = 42; road.pts = {{20, 80, 10, 1}, {80, 80, 10, 2}};
    g_design.f = {road};
    g_bank = {bank::Make(align::Build(road, 0, [](const stake::P&) { return 10.; }, 5), 0, 20)};
    g_stake = 0; g_haveSeatTick = g_contourEnabled = g_curves = true;
    CHECK(contour::Supported() && contour::Detect(g_machine) == contour::Driver::Script);
    scenario="shared key banner";
    vehicle_wizard::ShowKeyClash({"Hitch","Ctrl+T"});
    CHECK(lastToast=="Ctrl+T also operates Hitch on this vehicle." && lastToast.size()<96);
    CHECK(string(g_hud.msg).ends_with("Map > Keys F1 > Controls & bindings.") && lastLog==g_hud.msg);
    vehicle_wizard::ShowKeyClash({string(140,'X'),"Ctrl+T"});
    CHECK(lastToast.size()<96 && lastToast.ends_with("Check Controls.") && lastToast==g_hud.msg);
    g_hud.msg[0]=0;
    StockLoaderRearm();
    if (failures) return 1;
    for (const char* number : {"", "_2", "_12"}) { copy = number; GenericStarts(); }
    copy = "";
    HoldStarts();
    StoppedScript();
    copy = "";
    Multiplayer();
    UnderBlade();
    Sweeps();
    const bool installed = argc == 3 && string(argv[1]) == "--installed";
    const bool field = argc == 3 && string(argv[1]) == "--field";
    if (field) {
        stake::Feature pad;
        pad.pad=true; pad.elementId=43;
        pad.pts={{40,70,10,1},{60,70,10,2},{60,90,10,3},{40,90,10,4}};
        stake::ShapePad(pad); g_design.f={pad};
    }
    if (argc == 3 && string(argv[1]) == "--buckets") InstalledBuckets(argv[2]);
    if (installed || field) for (const char* number : {"", "_2"}) { copy = number; InstalledStarts(argv[2]); }
    copy = "";
    if (field) BucketStarts(argv[2]);

    DestroyWindow(fixtureFocus);
    ImGui::DestroyContext(context);
    std::error_code ignored;
    fs::remove_all(root, ignored);
    if (failures) { printf("%d checks failed\n", failures); return 1; }
    if (field) puts("PASS simulated 20 m pad, five graded vehicles, R9800 response, R9350 estimated lever braking and R956 Hold Grade");
    printf("PASS reviewed tracking: generic scripts stay guidance, sweep ends proven until recorded%s (simulated)\n",
           installed ? ", installed files start and the 627F heel is refused" : "");
}
