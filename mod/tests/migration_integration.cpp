// Compile twice against the tagged Nexus source and today's source. No game
// process, input, save files, or real log discovery. See migration_integration.bat.
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iterator>
static SHORT FixtureKeyState(int) { return 0; }
static ULONGLONG frozenTick = 0;
static ULONGLONG FixtureTick() { return frozenTick ? frozenTick : GetTickCount64(); }
#define GetAsyncKeyState FixtureKeyState
#define GetTickCount64 FixtureTick
#ifndef SD_BASELINE
// Count calls across the real editor and writer using the production encoder.
#define Encode EncodeProjectFixtureBytes
#include <independent.h>
#undef Encode
namespace independent {
static thread_local unsigned fixtureProjectEncodeCalls = 0;
static thread_local unsigned failEncodeCall = 0;
inline std::string Encode(const Project& project) {
    if (++fixtureProjectEncodeCalls == failEncodeCall) return {};
    return EncodeProjectFixtureBytes(project);
}
}
#endif
#include <survey_design.cpp>
#undef GetTickCount64
#undef GetAsyncKeyState

namespace fs = std::filesystem;
static int failures = 0;
static std::string root;
static bool online = false;
static int sessionPlayer = 0;                               // online: 0 hosts, -1 is still joining
static int toasts = 0;
static void Check(bool ok, const char* what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}
static void IgnoreLog(const char*, const char*, ...) {}
static std::string Read(const std::string& path) {
    std::ifstream file(W(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}
static std::string File(const std::string& save, const char* suffix) {
    return persave::File(SitesDir(), "sample", save, suffix);
}
static uint64_t Key(unsigned id) { return (uint64_t(1) << 32) | id; }
static bool HasBank(unsigned id, double value) {
    auto it = g_bankE.find(Key(id));
    return it != g_bankE.end() && it->second == value;
}
static void ReadLegacySettings() {
    SyncNames();
    Check(g_radius == std::map<uint64_t,double>{{Key(2), 18.125}, {Key(3), 23.75}},
          "explicit radii");
    Check(HasBank(2, 4.5) && HasBank(3, 30), "ordinary and boundary banks");
    Check(g_gradeM.size() == 1 && GradeSetting(Key(2)) == 7.25 &&
          g_gradeRadiusM.size() == 1 && GradeRadiusSetting(Key(3)) == 135, "grade length and vertical radius");
    Check(g_lockedColours == 0x42 && g_names[0] == "North haul" && g_names[1] == "Pit gate",
          "colour locks and names");
    Check(g_loops.on[0] && g_loops.ids[0] == std::vector<uint32_t>({1, 2, 3, 4}),
          "loop order");
    Check(g_stretches.size() == 1 && g_stretches[0].label == "Lower ramp" &&
          g_stretches[0].points.size() == 2 && g_stretches[0].points.back().id == 2,
          "ramp labels, endpoints and order");
}

#ifdef SD_BASELINE
static void Baseline(bool write) {
    Check(!strcmp(kModVersion, "0.9.3.3"), "compiled actual 0.9.3.3 baseline");
    LoadRadii("sample", "original");
    if (!write) {
        ReadLegacySettings();
        Check(!HasBank(4, 84) && Read(BankFile(g_radiiFile)).find(" 84\r\n") != std::string::npos,
              "legacy reader ignores 84 even though it is in the saved file");
        Check(Exists(SaveFile("_points.sdpoints")), "independent project untouched by baseline load");
        return;
    }
    g_radius = {{Key(2), 18.125}, {Key(3), 23.75}};
    g_bankE = {{Key(2), 4.5}, {Key(3), 30}, {Key(4), 84}};
    g_gradeM = {{Key(2), 7.25}};
    g_gradeRadiusM = {{Key(3), 135}};
    g_lockedColours = 0x42;
    g_names[0] = "North haul"; g_names[1] = "Pit gate";
    g_loops.on[0] = true; g_loops.ids[0] = {1, 2, 3, 4};
    g_stretches = {{0, 1, 2, 0, "Lower ramp", false, {{1, 0, 0, 8}, {2, 20, 0, 8}}}};
    SaveRadii(); SaveBank(); SaveLocks(); SaveNames(); SaveLoops(); SaveStretches();
    stake::Share share;
    share.site = "Sample"; share.mod = kModVersion; share.loop[0] = true;
    share.sticks = {{0,true,0,0,8}, {0,true,20,0,8,7.8,18.125,84,7.25},
                    {0,true,20,20,8,7.9,23.75,30,-1,135}, {0,true,0,20,8}};
    PutFile(root + "\\original.dtdesign", stake::ShareText(share), false);
    for (auto suffix : {"_curve_radii.txt", "_curve_bank.txt", "_locks.txt", "_names.txt", "_loops.txt", "_ramps.txt"})
        Check(!Read(SaveFile(suffix)).empty(), suffix);
}
#else
using Choice = mapview::SourceChoice;
using Event = mapview::MapEvent;
static void Load(const std::string& name, const std::string& history = {}) {
    ResetDesign();
    ResetRadii();
    SyncNames();
    static int run = 0;
    g_logNext = GetTickCount64() + 600000;
    g_logPath = root + "\\run.migration." + std::to_string(++run) + ".log";
    std::string body;
    if (!name.empty()) body = "save: loaded from test/saves/" + name + ".save\r\n";
    PutFile(g_logPath, body + "site 'Sample' loaded in 1 ms\r\n" + history, false);
    FollowSave();
    ProjectKey(0);
    Check(g_atSite == "sample" && g_atSave == name, ("log load " + name).c_str());
}
static void SaveAs(const std::string& name) {
    std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
        << "save: wrote test/saves/" << name << ".save at tick 123\r\n";
    g_followAt = 0;
    FollowSave();
    Check(g_atSave == name, ("log Save As " + name).c_str());
}
static void Select(Choice source) {
    g_sourceClick = source;
    ProjectKey(0);
}
static Event Add(int area, double x, double z, double y = 7) {
    Event e;
    e.kind = Event::Add; e.area = area; e.road = true; e.x = x; e.z = z; e.y = y;
    return e;
}
static void ProjectSharing() {
    independent::Project source;
    source.Create(65,false).pts = {{0,0,7,1,1},{20,0,8,2,2},{20,20,9,3,3}};
    source.nextId = 4;
    source.locks.insert(1);
    source.ramps.push_back({65,1,3,5,"",false,{{1,0,0,7},{2,20,0,8},{3,20,20,9}}});
    source.widths[bank::RoadWidthKey(65,1,2)] = 9;
    independent::RefreshRamps(source);
    const auto before = independent::Encode(source);
    PutFile(File("sharing","_points.sdpoints"),before,false);
    Load("sharing");
    Select(Choice::Points);
    MapEdit(Event{Event::Export});
    Event scan{Event::ImportScan}; scan.area = 1;
    MapEdit(scan);
    const auto item = std::find_if(g_impPaths.begin(),g_impPaths.end(),[](const auto& name){return name.ends_with(".sdpoints");});
    Check(item != g_impPaths.end() && Read(*item) == before,"S&D export preserves the exact project beyond slot 7");
    if (item == g_impPaths.end()) return;
    const auto stem = fs::path(W(*item)).stem().wstring();
    const auto base = U8((fs::path(W(CadDir())) / stem / stem).c_str());
    Check(Read(base+".xml").find("R01")!=std::string::npos &&
          Read(base+".csv").find("R01")!=std::string::npos && !Exists(base+".sticks.csv"),
          "Civil 3D feature lines and PNEZD retain the S&D element code");
    Event add{Event::Import}; add.stake = size_t(item-g_impPaths.begin());
    MapEdit(add);
    Check(g_design.Stakes()==3 && g_impArm && !g_importBusy,"project import first press only previews");
    MapEdit(add);
    Check(g_design.Stakes()==6 && g_editor.project.features.size()==2 && !g_importBusy &&
          g_design.f[0].area!=g_design.f[1].area && g_design.f[0].elementId!=g_design.f[1].elementId,
          "project import appends as fresh elements without native writes");
    auto& p = g_editor.project;
    Check(p.locks.size()==2 && p.locks.contains(2) && p.ramps.size()==2 &&
          p.ramps[1].area==0 && p.ramps[1].fromId==4 && p.ramps[1].points.back().id==6 &&
          p.widths.contains(bank::RoadWidthKey(0,4,5)) && g_projectVersion==8,
          "import remaps locked elements, saved ramps and road widths to new IDs");
    MapEdit(Event{Event::Undo});
    Check(g_design.Stakes()==3 && g_design.f[0].area==65 && p.ramps.size()==1 && p.locks.size()==1,"one undo removes all imported elements");
    Event toggle{Event::LockColour}; toggle.area=65; toggle.elementId=1;
    MapEdit(toggle);
    g_map.ramp = {65,1,3};
    Event adjust{Event::SetHeight}; adjust.refs={{65,2}}; adjust.y=8.5;
    Check(ProjectEdit(adjust),"change the middle height on an unlocked ramp");
    Event grade{Event::RampApply}; grade.refs={{65,1},{65,3}};
    Check(ProjectEdit(grade) && !ramp::Any(g_map.ramp) && stretches::NextFrom(p.ramps,65)==3,
          "applying a ramp leaves the new end ready for continuation");
    const auto path = ImportDir()+"\\legacy.dtdesign";
    PutFile(path,Read(root+"\\original.dtdesign"),false);
    ImportKey(); ImportKey();
    Check(g_design.Stakes()==7 && g_design.f.back().closed && g_design.f.back().pts[1].b==84 &&
          !g_importBusy && !g_live,"S&D shortcut imports legacy shared loop and bank directly");
}
static void SourceIsolation() {
    Load("original");
    Check(!Exists(SaveFile("_points.sdpoints")) && !Exists(SaveFile(project_draft::SourceSuffix)),
          "loading the existing save creates no project or preference");
    stake::Share share;
    std::string error;
    Check(stake::ReadShare(Read(root + "\\original.dtdesign"), &share, &error) &&
          share.version == 3 && share.mod == "0.9.3.3" && share.loop[0] && share.sticks.size() == 4 &&
          share.sticks[1].r == 18.125 && share.sticks[1].b == 84 && share.sticks[1].grade == 7.25 &&
          share.sticks[2].gradeRadius == 135, "0.9.3.3 share keeps loop, bank, radii and grade overrides");
    ReadLegacySettings();
    Check(HasBank(4, 84), "0.9.3.3 bank of 84 survives the upgrade");
    Check(!g_independent && !g_projectLoaded, "legacy save uses configured source");
    std::map<std::string, std::string> original;
    for (auto suffix : {"_curve_radii.txt", "_curve_bank.txt", "_locks.txt", "_names.txt", "_loops.txt", "_ramps.txt"})
        original[suffix] = Read(SaveFile(suffix));
    Area areas[8]{};
    for (auto& area : areas) area.next = 1;
    std::array<stake::Stick, 4> road{{{0,0,8,8,0,1},{20,0,8,8,0,2},{20,20,8,8,0,3},{0,20,8,8,0,4}}};
    std::array<stake::Stick, 3> pad{{{40,0,6,6,0,1},{50,0,6,6,0,2},{50,10,6,6,0,3}}};
    const auto beforeRoad = road;
    const auto beforePad = pad;
    areas[0] = {1, 5, uintptr_t(road.data()), uintptr_t(road.data()+4), uintptr_t(road.data()+4)};
    areas[1] = {0, 4, uintptr_t(pad.data()), uintptr_t(pad.data()+3), uintptr_t(pad.data()+3)};
    std::array<Area, 8> beforeAreas;
    std::copy(std::begin(areas), std::end(areas), beforeAreas.begin());
    auto untouched = [&] {
        return !memcmp(beforeAreas.data(), areas, sizeof areas) && !memcmp(beforeRoad.data(), road.data(), sizeof road) &&
               !memcmp(beforePad.data(), pad.data(), sizeof pad);
    };
    auto native = [&] {
        g_areas = uintptr_t(areas);
        g_live = LiveSticks(&g_design, &g_liveSig);
        return g_live && g_design.Stakes() == 7 && g_design.f[0].closed && untouched();
    };
    g_fromSticks = true;
    Check(native(), "seven live fixture sticks before switching");
    Select(Choice::Points);
    // The verified address may stay cached across a source switch. Nothing may edit through it.
    Check(g_independent && !g_live && !g_design.Stakes() && !CanEdit(),
          "empty project disconnects native editing");
    MapEdit(Add(0, 0, 0));
    MapEdit(Add(0, 20, 0));
    MapEdit(Add(0, 20, 20));
    Event set; set.kind = Event::SetBank; set.refs = {{0,2}}; set.value = "45";
    MapEdit(set);
    const auto project = independent::Encode(g_editor.project);
    Check(g_design.Stakes() == 3 && g_design.f[0].pts[1].b == 100 && !project.empty() &&
          Read(SaveFile("_points.sdpoints")) == project, "coincident S&D road and 45 degree bank saved as 100 percent");
    Event clear; clear.kind = Event::ClearAll;
    MapEdit(clear);
    Check(!g_design.Stakes() && !g_clearBusy, "S&D Clear All stays in project");
    Event undo; undo.kind = Event::Undo;
    MapEdit(undo);
    Check(independent::Encode(g_editor.project) == project && g_undo.Empty(), "S&D undo keeps native history separate");
    Check(!g_live && untouched(), "game stakes stay byte-identical during S&D edits, Clear All and undo");
    Select(Choice::Configured);
    Check(!g_independent && native(), "all seven native records byte-identical after S&D edits and undo");
    Select(Choice::Points);
    Load("original");
    Check(g_independent && !g_follow && independent::Encode(g_editor.project) == project,
          "reopened project and source without automatic tracking");
    Check(!g_areas, "loading a save forgets the previous game stake address");
    Select(Choice::Configured);
    Check(!g_independent && native(), "all seven native records byte-identical on return after reload");
    for (const auto& [suffix, bytes] : original) Check(Read(SaveFile(suffix.c_str())) == bytes, suffix.c_str());
    Load("banks");
    g_bankE = {{Key(1), 0}, {Key(2), 30.5}, {Key(3), 84}, {Key(4), 100}, {Key(5), 100.5}, {Key(6), -1}};
    g_gradeM = {{Key(1), 30}, {Key(2), 31}};
    g_roadWidths[bank::RoadWidthKey(0, 1, 2)] = bank::Sides(3, 5);
    SaveBank();
    Load("banks");
    Check(HasBank(1, 0) && HasBank(2, 30.5) && HasBank(3, 84) && HasBank(4, 100),
          "Game stakes banks 0, 30.5, 84 and 100 survive save/reload");
    Check(!g_bankE.count(Key(5)) && !g_bankE.count(Key(6)), "reject out-of-range Game stakes banks");
    Check(g_gradeM.size() == 1 && GradeSetting(Key(1)) == 30 && g_roadWidths.size() == 1 &&
          g_roadWidths.at(bank::RoadWidthKey(0, 1, 2)) == bank::Sides(3, 5),
          "distinct 30 m grade limit and segment width survive bank load");
}
static void SaveAsCases() {
    const auto project = Read(File("original", "_points.sdpoints"));
    Load("original");
    Check(!g_independent, "configured source remembered");
    SaveAs("inactive");
    Check(Read(SaveFile("_points.sdpoints")) == project, "Save As carries an unopened project");
    SyncNames();
    Check(g_names[0] == "North haul" && g_names[1] == "Pit gate", "Save As carries labels without opening map");
    Load("original");
    Select(Choice::Points);
    SaveAs("active");
    Check(Read(SaveFile("_points.sdpoints")) == project && project_draft::WantsPoints(W(SaveFile(project_draft::SourceSuffix))),
          "Save As carries active project and preference");
    MapEdit(Add(0, 40, 20));
    const auto newProject = independent::Encode(g_editor.project);
    Check(project != newProject && Read(File("original", "_points.sdpoints")) == project,
          "Save As edits leave source project intact");
    const auto preference = File("original", project_draft::SourceSuffix);
    const auto before = Read(preference);
    SaveAs("original");
    Check(g_projectPath.empty() && Read(SaveFile("_points.sdpoints")) == project && Read(preference) == before,
          "collision leaves destination project and preference intact");
    Select(Choice::Configured);
    Check(Read(preference) == before, "source toggle after collision preserves destination preference");
    Select(Choice::Points);
    SaveAs("rescued");
    Check(Read(SaveFile("_points.sdpoints")) == newProject, "fresh name rescues colliding project");

    Load("inactive");
    PutFile(File("protected", "_points.sdpoints"), "keep project", false);
    SaveAs("protected");
    Check(!g_projectLoaded && Read(SaveFile("_points.sdpoints")) == "keep project" &&
          !Exists(SaveFile(project_draft::SourceSuffix)), "inactive Save As leaves existing project alone");
    Load("inactive");
    PutFile(File("choice", project_draft::SourceSuffix), "points\n", false);
    SaveAs("choice");
    Check(!g_projectLoaded && !Exists(SaveFile("_points.sdpoints")) &&
          Read(SaveFile(project_draft::SourceSuffix)) == "points\n", "inactive Save As respects existing choice alone");
    online = true; // simulate only, no connection
    for (const int player : {-1, 1}) {
        sessionPlayer = player;
        Load("active");
        SaveAs(player < 0 ? "joining" : "guest");
        Check(!g_projectLoaded && !g_independent && !g_saveSolo && !Exists(SaveFile("_points.sdpoints")) &&
              !Exists(SaveFile(project_draft::SourceSuffix)), "a joining player's or guest's Save As cannot activate or copy a local project");
    }
    sessionPlayer = 0;
    const auto hosted = Read(File("active", "_points.sdpoints"));
    Load("active");
    SaveAs("hosting");
    Check(!hosted.empty() && Read(SaveFile("_points.sdpoints")) == hosted && Read(File("active", "_points.sdpoints")) == hosted,
          "a host's Save As carries their own project and leaves the source intact");
    online = false;

    Load("inactive");
    g_asyncIo = true;
    SaveAs("threaded");
    Check(g_saveQ.Flush(5000) && g_saveQ.TakeFailures().empty(), "background writes finish before reopening a copy");
    g_asyncIo = false;
    Load("threaded");
    Check(!g_independent && Read(SaveFile("_points.sdpoints")) == project && HasBank(4,84) &&
          g_names[0] == "North haul" && g_lockedColours == 0x42 && g_stretches.size() == 1,
          "background Save As keeps the matching dormant project and road settings");

    Load("");
    g_names[0] = "New yard";
    g_lockedColours = 1;
    g_bankE[Key(4)] = 84;
    SaveNames(); SaveLocks(); SaveBank();
    const std::string scratchNames = SaveFile("_names.txt"), scratchLocks = SaveFile("_locks.txt");
    const std::string scratchBank = BankFile(g_radiiFile);
    SaveAs("unsaved");
    Check(!Exists(scratchNames) && !Exists(scratchLocks) && !Exists(scratchBank) &&
          Exists(SaveFile("_names.txt")) && Exists(SaveFile("_locks.txt")) && Exists(BankFile(g_radiiFile)),
          "first save named unsaved cleans only scratch companion files");
    Load("unsaved");
    Check(g_names[0] == "New yard" && g_lockedColours == 1 && HasBank(4, 84),
          "the literal unsaved slot reloads its names, locks and bank");
}
static void FirstSaveFailures(bool async) {
    Load("");
    Check(g_bankE.empty() && !design_names::Any(g_names), "new game ignores retained scratch files");
    g_radius[Key(2)] = 18.125;
    g_bankE[Key(4)] = 84;
    g_roadWidths[bank::RoadWidthKey(0, 1, 2)] = 8;
    g_lockedColours = 0x42;
    g_names[0] = "Unsaved lane";
    g_loops.on[0] = true; g_loops.ids[0] = {1, 2, 3, 4};
    roadpath::SeedFromOrder(g_roadPaths.col[1], {3, 1, 2});
    g_stretches = {{0, 1, 2, 0, "Ramp", false, {{1, 0, 0, 8}, {2, 20, 0, 8}}}};
    SaveRadii(); SaveBank(); SaveLocks(); SaveNames(); SaveLoops(); SaveRoadPaths(); SaveStretches();
    const std::string slot = async ? "blockedasync" : "blockedsync";
    const auto bank = File(slot, "_curve_bank.txt"), names = File(slot, "_names.txt");
    PutFile(bank, "older target", false);
    // A local owners table can be open in solo or just copied on Save As.
    const auto ownersFrom = File("", "_owners.txt"), ownersTo = File(slot, "_owners.txt");
    mpown::g_ml = ml;
    mpown::g_paths.file = [] { return SaveFile("_owners.txt"); };
    owners::Table configured; configured.on = true; configured.mask[1] = 0;
    const auto table = owners::Serialise(configured);
    auto editOwners = [&] {
        mpown::Load();
        mpown::g_table = configured;
        Check(mpown::Save(), "write owners in this unnamed game");
        mpown::Load();
        Check(mpown::g_table == configured, "reopen the same game's local owners");
        if (async) mpown::g_file.clear(); // exercise a dormant table as well
    };
    editOwners();
    PutFile(ownersTo, "older owners", false);
    // Deny the final replace of an existing file and the creation of another
    // file's temporary. File existence alone is not evidence of a commit.
    auto hold = [](const std::string& path, DWORD creation) {
        HANDLE h = CreateFileW(W(path).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                               nullptr, creation, FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(h != INVALID_HANDLE_VALUE, "acquire simulated write conflict");
        return h;
    };
    const auto blocked = hold(bank, OPEN_EXISTING), busy = hold(names + ".tmp", CREATE_NEW);
    const auto ownership = hold(ownersTo, OPEN_EXISTING);
    std::map<std::string, std::string> scratch;
    for (auto suffix : {"_curve_radii.txt", "_curve_bank.txt", "_locks.txt", "_names.txt",
                        "_loops.txt", "_road_paths.txt", "_ramps.txt"}) {
        scratch[suffix] = Read(File("", suffix));
        Check(!scratch[suffix].empty(), "unnamed companion exists");
    }
    g_hud.msg[0] = 0;
    g_asyncIo = async;
    SaveAs(slot);
    Check(g_saveQ.Flush(5000), "first save queue drained");
    Say("Edit applied"); // immediate edit feedback must not hide a save failure
    SayPending(); ReportIoFailures();
    g_asyncIo = false;
    if (blocked != INVALID_HANDLE_VALUE) CloseHandle(blocked);
    if (busy != INVALID_HANDLE_VALUE) CloseHandle(busy);
    if (ownership != INVALID_HANDLE_VALUE) CloseHandle(ownership);
    Check(strstr(g_hud.msg, "Could not save") != nullptr, "failed first save warns the player");
    Check(Read(ownersFrom) == table && Read(ownersTo) == "older owners" && !Exists(ownersTo + ".tmp"),
          "failed owner save leaves local source and destination intact");
    Check(Read(bank) == "older target" && !Exists(bank + ".tmp") && !Exists(names),
          "an unsuccessful commit leaves the old or missing destination untouched");
    for (const auto& [suffix, bytes] : scratch) {
        const auto from = File("", suffix.c_str()), to = File(slot, suffix.c_str());
        if (to == bank || to == names)
            Check(Read(from) == bytes, "failed first save keeps exact unnamed bytes");
        else
            Check(!Exists(from) && Read(to) == bytes, "only committed companions retire their scratch files");
    }
    SaveAs(slot + "retry");
    Check(Read(SaveFile("_curve_bank.txt")) == scratch.at("_curve_bank.txt") &&
          Read(SaveFile("_names.txt")) == scratch.at("_names.txt") && Read(bank) == "older target",
          "another Save As can rescue the in-memory names and widths without touching the first target");
    // A normal named failure must also be visible, without an owner warning to mask it.
    const auto target = SaveFile("_names.txt");
    const auto editing = hold(target, OPEN_EXISTING);
    g_asyncIo = async;
    g_names[0] = "Later edit"; SaveNames();
    Check(g_saveQ.Flush(5000), "blocked ordinary write queue drained");
    g_asyncIo = false;
    Say("Name updated");
    SayPending(); ReportIoFailures();
    if (editing != INVALID_HANDLE_VALUE) CloseHandle(editing);
    Check(strstr(g_hud.msg, "Could not save") && strstr(g_hud.msg, "_names.txt") &&
          !strstr(g_hud.msg, root.c_str()) && Read(target) == scratch.at("_names.txt"),
          "ordinary save failure is visible after success feedback and keeps the previous file");
    Load("");
    mpown::g_file.clear(); // separate solo visit, as on return from the menu
    if (!async) {
        mpown::Load();
        Check(!mpown::g_table.on, "opening owners in a new game ignores another visit's table");
        PutFile(File(slot + "other", "_owners.txt"), "keep existing", false);
    }
    SaveAs(slot + "other");
    Check(Read(ownersFrom) == table &&
          (async ? !Exists(SaveFile("_owners.txt")) : Read(SaveFile("_owners.txt")) == "keep existing"),
          "an unrelated first save neither claims nor deletes a retained owner table");
    Load("");
    editOwners();
    SaveAs(slot + "owners");
    Check(!Exists(ownersFrom) && Read(SaveFile("_owners.txt")) == table,
          "confirmed owner save retires its unnamed file");
    mpown::g_file.clear();
    SaveAs(slot + "namedcopy");
    Check(Read(SaveFile("_owners.txt")) == table && Read(File(slot + "owners", "_owners.txt")) == table,
          "named Save As still carries a dormant owner table");
    mpown::g_paths.file = {}; mpown::g_ml = nullptr;
}
// A locked or failed file must never turn the host's checking off.
static void OwnersFailures() {
    Load("ownersfail");
    const auto file = SaveFile("_owners.txt");
    owners::Table rules; rules.on = true; rules.mask[1] = 0;
    owners::Table edited = rules; edited.mask[2] = 1u << 3;
    const auto text = owners::Serialise(rules);
    auto lock = [&](DWORD share) {
        HANDLE h = CreateFileW(W(file).c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(h != INVALID_HANDLE_VALUE, "hold the owners file");
        return h;
    };
    auto enforced = [&](const owners::Table& t) {
        return mpown::g_table == t && mpown::g_on.load() == t.on && mpown::g_mask[1].load() == t.mask[1] && mpown::g_mask[2].load() == t.mask[2];
    };
    mpown::g_ml = ml;
    mpown::g_paths.file = [] { return SaveFile("_owners.txt"); };
    mpown::g_unclaimed.clear();
    online = true;
    PutFile(file, text, false);
    mpown::Frame(ml, "test", 77, false);
    Check(mpown::g_host && enforced(rules), "a new host reads the saved rules");

    auto held = lock(0);                                   // unreadable: the rules in use stay
    mpown::Load();
    Check(mpown::g_unread && enforced(rules), "a locked owners file keeps checking on");
    CloseHandle(held);
    mpown::Load();
    Check(!mpown::g_unread && enforced(rules), "rules are read again once the file is free");

    held = lock(FILE_SHARE_READ);                          // readable, but cannot be replaced
    mpown::g_table = edited;
    Check(!mpown::Save(), "a save over a held file fails");
    mpown::Load();                                         // the panel reopened
    Check(enforced(edited) && !mpown::g_unsavedFile.empty() && Read(file) == text, "a failed save keeps the edited rules in use");
    CloseHandle(held);
    mpown::Load();
    Check(enforced(edited) && mpown::g_unsavedFile.empty() && Read(file) == owners::Serialise(edited), "reopening saves the kept rules");

    // The first read of a visit fails: say so, protect the file and recover without the player.
    held = lock(0);
    const int told = toasts;
    mpown::Frame(ml, "test", 78, false);
    mpown::Frame(ml, "test", 78, false);
    Check(toasts == told + 1, "an unreadable file is reported once per visit");
    mpown::Frame(ml, "test", 80, false);
    Check(toasts == told + 2, "the next visit reports its own unreadable file");
    mpown::Frame(ml, "test", 78, false);
    mpown::g_table = owners::Table(); mpown::g_from.clear();
    mpown::Load();
    Check(mpown::g_unread && !mpown::g_table.on && !mpown::Save(), "unread rules are never replaced by defaults");
    CloseHandle(held);
    Sleep(2100);
    mpown::Frame(ml, "test", 78, false);
    Check(!mpown::g_unread && enforced(edited), "the host's rules come back by themselves");

    PutFile(file, "enforce = on\nBlue = 1 bob\n", false);
    mpown::Load();
    Check(mpown::g_on.load() && mpown::g_mask[1].load() == 1u << 1 && !mpown::g_err.empty(), "a typo never opens a colour to other guests");
    PutFile(file, owners::Serialise(edited), false);
    mpown::Load();

    // Kept rules belong to one visit, and a missing file still means no rules.
    held = lock(FILE_SHARE_READ);
    mpown::g_table = rules;
    Check(!mpown::Save(), "leave a failed save behind");
    CloseHandle(held);
    mpown::Frame(ml, "test", 79, false);
    Check(enforced(edited), "another visit reads its own file");
    DeleteFileW(W(file).c_str());
    mpown::Load();
    Check(!mpown::g_unread && enforced(owners::Table()), "a missing file still starts with checking off");

    online = false;
    mpown::Frame(ml, "test", 0, false);
    mpown::g_hookState = 0;
    mpown::g_paths.file = {}; mpown::g_ml = nullptr;
}
// A guest's imported copy is the only check on a host without the mod: a mistake must never open every colour.
static void GuestOwnersImport() {
    const std::string dir = SaveFile("_guest_import");
    CreateDirectoryW(W(dir).c_str(), nullptr);
    const std::string file = dir + "\\host_owners.txt";
    const auto session = ml->Session;
    const_cast<MLApi*>(ml)->Session = [](int* p) { if (p) *p = 2; return 1; };
    mpown::g_ml = ml;
    mpown::g_paths.import = [] { return SaveFile("_guest_import"); };
    mpown::LiveRules("");
    const auto allowed = [](int colour) { return GuestColourAllowed(colour, 2); };
    const auto join = [&](uintptr_t site) { mpown::Frame(ml, "test", site, false); };

    join(90);
    Check(!mpown::g_host && !mpown::GuestSnapshot() && allowed(1), "no imported copy leaves the host's rules unknown");
    PutFile(file, "enforce = on\nBlue = 1\n", false);
    mpown::Load();
    Check(mpown::GuestSnapshot() && !allowed(1) && allowed(0), "a clean imported copy applies");

    int told = toasts;
    PutFile(file, "enforce = on\nBlue = 1\nRed = 2 bob\nGreen = bob\n", false);
    join(91);
    Check(!allowed(1), "a typo elsewhere keeps the readable rules");
    Check(allowed(0) && !allowed(3), "a typo keeps the readable players and closes an unclear colour");
    Check(allowed(2), "a colour with no line stays open when every line names its colour");
    Check(!mpown::g_on.load(), "a guest's copy never drives the host's checking");
    Check(toasts == told + 1, "a guest is told about the mistake");
    PutFile(file, "enforce = on\nBleu = 1\nRed = everyone\n", false);
    mpown::Load();
    Check(allowed(0) && !allowed(1) && !allowed(5), "an unknown colour name closes every colour without a line");

    // The host's live rules are exact, so a guess from a damaged copy does not narrow them.
    owners::Table live; live.on = true; live.mask[4] = 0;
    Check(mpown::LiveRules(owners::Serialise(live)) && allowed(1) && !allowed(4), "live rules replace a damaged copy");
    mpown::LiveRules("");
    Check(!allowed(1), "the damaged copy applies again without live rules");

    PutFile(file, "enforce = on\nBlue = 1\n", false);
    mpown::Load();
    auto lock = [&] { return CreateFileW(W(file).c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); };
    HANDLE held = lock();
    Check(held != INVALID_HANDLE_VALUE, "hold the imported copy");
    mpown::Load();
    Check(!allowed(1) && allowed(0), "a locked copy keeps the rules already read");
    told = toasts;
    mpown::g_table = owners::Table(); mpown::g_from.clear();
    join(92);
    join(92);
    Check(!allowed(0) && !allowed(1) && !allowed(7), "a copy never read closes every colour");
    Check(toasts == told + 1, "a guest is told once that the copy cannot be read");
    Check(mpown::LiveRules(owners::Serialise(live)) && allowed(1), "live rules replace an unread copy");
    mpown::LiveRules("");
    CloseHandle(held);
    Sleep(2100);
    join(92);
    Check(!allowed(1) && allowed(0), "the copy is read by itself once it is free");
    DeleteFileW(W(file).c_str());
    mpown::Load();
    Check(!mpown::GuestSnapshot() && allowed(1), "a removed copy leaves the host's rules unknown again");

    RemoveDirectoryW(W(dir).c_str());
    const_cast<MLApi*>(ml)->Session = session;
    online = false;
    mpown::Frame(ml, "test", 0, false);
    mpown::g_paths.import = {}; mpown::g_ml = nullptr;
}
static void DelayedFirstSave() {
    Load("");
    const auto from = SaveFile("_names.txt"), to = File("queued", "_names.txt");
    // Hold the worker until two unnamed games have used the same path. A
    // slow folder can outlast both the save flush and the bounded load wait.
    saveio::Job gate; gate.kind = saveio::Kind::Task; gate.run = [](std::string*) { return true; };
    Check(g_saveQ.Push(std::move(gate)), "fixture owns the idle writer");
    g_asyncIo = true;
    g_names[0] = "First game"; SaveNames();
    const auto first = design_names::Serialize(g_names);
    g_atSave = "queued"; SyncNames(true);
    PutFile(from, "names-v1\n0 Later game\n", false);
    bool ordered = false;
    saveio::Work(g_saveQ, [&](const saveio::Job& j, std::string* error) {
        if (j.path == to) ordered = Read(from) == first;
        return ExecIo(j, error);
    });
    g_asyncIo = false;
    Check(ordered && g_saveQ.TakeFailures().empty() && Read(to) == first &&
          Read(from) == "names-v1\n0 Later game\n", "late cleanup cannot retire the next game's unnamed file");
}
static void OrderedWrites() {
    auto append = [](const std::string& lines) {
        std::ofstream(W(g_logPath), std::ios::binary | std::ios::app) << lines;
    };
    auto poll = [] { g_followAt = 0; FollowSave(); };
    const std::string wroteA = "save: wrote test/saves/batcha.save at tick 140\r\n";
    const std::string wroteB = "save: wrote test/saves/batchb.save at tick 141\r\n";
    Load("active");
    const auto before = independent::Encode(g_editor.project);
    append(wroteA + wroteB);
    ReadSite(); LogSave(); // Other log readers must not consume the save poll's events.
    poll();
    Check(g_atSave == "batchb" && Read(File("batcha", "_points.sdpoints")) == before &&
          Read(File("batchb", "_points.sdpoints")) == before &&
          project_draft::WantsPoints(W(File("batcha", project_draft::SourceSuffix))) &&
          project_draft::WantsPoints(W(File("batchb", project_draft::SourceSuffix))) &&
          Read(File("batcha", "_curve_bank.txt")) == Read(File("active", "_curve_bank.txt")),
          "both fresh destinations receive the project, preference and road settings in one poll");
    MapEdit(Add(0, 52, 19));
    const auto edited = independent::Encode(g_editor.project);
    append(wroteB + "save: wrote test/saves/split.save at tick 142");
    poll();
    Check(!g_projectPath.empty() && g_atSave == "batchb" && !Exists(File("split", "_points.sdpoints")) &&
          edited != before && Read(File("batcha", "_points.sdpoints")) == before,
          "autosave and incomplete writes do not reprocess earlier slots");
    append("\r\n");
    poll();
    Check(g_atSave == "split" && Read(File("split", "_points.sdpoints")) == edited,
          "completed split write carries the current project");
    append("save: wrote test/saves/roundtrip.save at tick 143\r\n"
           "save: wrote test/saves/split.save at tick 144\r\n");
    poll();
    Check(g_atSave == "split" && Read(File("roundtrip", "_points.sdpoints")) == edited &&
          Read(File("split", "_points.sdpoints")) == edited,
          "a return to the starting slot still carries the intervening Save As");
    Load("inactive");
    const auto dormant = Read(SaveFile("_points.sdpoints"));
    append("save: wrote test/saves/leavea.save at tick 145\r\n"
           "save: wrote test/saves/leaveb.save at tick 146\r\nmain menu\r\n"
           "save: wrote test/saves/outside.save at tick 147\r\n");
    Load("leaveb");
    Check(!g_projectLoaded && Read(File("leavea", "_points.sdpoints")) == dormant &&
          Read(File("leaveb", "_points.sdpoints")) == dormant && !Exists(File("outside", "_points.sdpoints")),
          "teardown carries both dormant copies and stops at the menu");
    Load("active");
    append("save: wrote test/saves/endload.save at tick 148\r\n"
           "save: loaded from test/saves/other.save\r\nsite 'Sample' loaded in 2 ms\r\n"
           "save: wrote test/saves/othercopy.save at tick 149\r\n");
    poll();
    Check(Read(File("endload", "_points.sdpoints")) == before && !Exists(File("othercopy", "_points.sdpoints")),
          "a same-map reload ends the old project's write sequence");
    Load("active");
    append("save: wrote test/saves/premenu.save at tick 150\r\nmain menu\r\n"
           "save: wrote test/saves/postmenu.save at tick 151\r\n");
    poll();
    Load("active");
    Check(Read(File("premenu", "_points.sdpoints")) == before && !Exists(File("postmenu", "_points.sdpoints")),
          "a menu before the next site line ends the old project's write sequence");
    append("save: wrote test/saves/finala.save at tick 152\r\n"
           "save: wrote test/saves/finalb.save at tick 153\r\n");
    poll();
    PutFile(File("finala", "_names.txt"), "names-v1\n0 Keep\n", false);
    Load("inactive");
    Check(Read(File("finala", "_names.txt")) == "names-v1\n0 Keep\n",
          "teardown does not replay destinations already carried");
    append("save: wrote test/saves/protected.save at tick 154\r\n"
           "save: wrote test/saves/unoccupied.save at tick 155\r\n");
    poll();
    Check(!g_projectLoaded && Read(File("protected", "_points.sdpoints")) == "keep project" &&
          Read(File("unoccupied", "_points.sdpoints")) == dormant &&
          Read(File("unoccupied", project_draft::SourceSuffix)) == Read(File("inactive", project_draft::SourceSuffix)),
          "a dormant Save As past a collision uses the original project and choice");
    Load("active");
    append("save: wrote test/saves/choice.save at tick 156\r\n"
           "save: wrote test/saves/afterchoice.save at tick 157\r\n");
    poll();
    Check(!Exists(File("choice", "_points.sdpoints")) && Read(File("choice", project_draft::SourceSuffix)) == "points\n" &&
          Read(File("afterchoice", "_points.sdpoints")) == before && !g_projectPath.empty(),
          "an active Save As past an existing choice relinks to the next free name");
    Load("active", "save: wrote test/saves/history.save at tick 158\r\n"
                   "save: wrote test/saves/active.save at tick 159\r\n");
    append("unrelated log noise\r\n");
    poll();
    Check(!Exists(File("history", "_points.sdpoints")) && !g_projectPath.empty(),
          "loading after earlier writes establishes a fresh cursor");
    PutFile(g_logPath, "site 'Sample' loaded in 1 ms\r\nsave: wrote test/saves/short.save at tick 160\r\n", false);
    poll();
    Load("");
    Check(!Exists(File("short", "_points.sdpoints")) && !Exists(File("history", "_points.sdpoints")),
          "a truncated log does not replay imported or replacement writes");
    Select(Choice::Points);
    MapEdit(Add(0, 32, 24));
    const auto firstDraft = g_projectDraft;
    const auto drawn = independent::Encode(g_editor.project);
    append("save: wrote test/saves/newa.save at tick 161\r\n"
           "save: wrote test/saves/newb.save at tick 162\r\n");
    poll();
    Check(!fs::exists(firstDraft) && Read(File("newa", "_points.sdpoints")) == drawn &&
          Read(File("newb", "_points.sdpoints")) == drawn && g_atSave == "newb",
          "a draft links to the first save before carrying to a second destination");
}
static void ReusedSlot() {
    const std::string slot = "recycled";
    const auto target = File(slot, "_points.sdpoints");
    const auto choice = File(slot, project_draft::SourceSuffix);
    const auto prior = Read(File("active", "_points.sdpoints"));
    PutFile(target, prior, false);
    PutFile(choice, "points\n", false);
    PutFile(File(slot, "_names.txt"), "names-v1\n0 Retired\n", false);
    PutFile(File(slot + "_2", "_points.sdpoints"), "neighbour", false);
    // A deletion in the previous launch, then two new games using the same name.
    std::string previous = prior;
    for (int pass = 1; pass <= 2; ++pass) {
        std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
            << "save: deleted test/saves/recycled.save\r\n";
        Load("");
        Select(Choice::Points);
        MapEdit(Add(0, 10 * pass, 12));
        const auto draft = g_projectDraft;
        const auto archive = draft.parent_path().parent_path() / "retired" / draft.stem();
        const auto drawn = independent::Encode(g_editor.project);
        if (pass == 1) {
            HANDLE held = CreateFileW(W(choice).c_str(), GENERIC_READ, FILE_SHARE_READ,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            Check(held != INVALID_HANDLE_VALUE, "hold old choice to block archiving");
            std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
                << "save: wrote test/saves/recycled.save at tick 80\r\n";
            g_followAt = 0;
            Check(!FollowSave() && g_atSave.empty() && fs::exists(draft) &&
                  Read(target) == previous && !fs::exists(archive), "locked companion rolls back and retains draft");
            if (held != INVALID_HANDLE_VALUE) CloseHandle(held);
            g_followAt = 0;
            Check(FollowSave() && g_atSave == slot, "retry same first write once unlocked");
            SaveAs(slot);
        } else {
            std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
                << "save: wrote test/saves/recycled.save at tick 90\r\nmain menu\r\n";
        }
        Load(slot);
        const auto backup = archive / "recycled_points.sdpoints";
        Check(Read(U8(backup.c_str())) == previous && !previous.empty() &&
              project_draft::WantsPoints(archive / "recycled_design_source.txt") &&
              Read(File(slot + "_2", "_points.sdpoints")) == "neighbour", "reuse archives exact old slot only");
        Check(!fs::exists(draft) && g_independent && g_design.Stakes() == 1 &&
              Read(target) == drawn && independent::Encode(g_editor.project) == drawn, "reload the new project after slot reuse");
        if (pass == 1) Check(fs::exists(archive / "recycled_names.txt"), "old colour names archived");
        Event scan{Event::ImportScan}; scan.area = 2;
        MapEdit(scan);
        const auto row = std::find(g_impPaths.begin(), g_impPaths.end(), U8(backup.c_str()));
        Check(row != g_impPaths.end(), "Recovery offers the retired design");
        if (row != g_impPaths.end()) {
            Event add{Event::Import}; add.stake = size_t(row - g_impPaths.begin());
            MapEdit(add);
            Check(g_impList[add.stake].previewOther > 0 && Read(target) == drawn, "Recovery previews without editing");
            MapEdit(scan);
            MapEdit(add);
            Check(g_impArmedIdx == add.stake && g_design.Stakes() == 1 && Read(target) == drawn,
                  "Recovery refresh requires a fresh preview");
            MapEdit(add);
            Check(g_design.Stakes() > 1 && Read(U8(backup.c_str())) == previous &&
                  ProjectEdit(Event{Event::Undo}) && g_design.Stakes() == 1, "Recovery adds an undoable copy");
        }
        previous = Read(target);
    }
}
static void LeavingCases() {
    // No FollowSave call between the last write and the menu.
    Load("inactive");
    const auto project = Read(SaveFile("_points.sdpoints"));
    std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
        << "save: wrote test/saves/inactive.save at tick 123\r\n"
           "save: wrote test/saves/late.save at tick 124\r\nmain menu\r\n"
           "site 'start' loaded in 2 ms\r\nsave: wrote test/saves/wrong.save at tick 125\r\n";
    Load("late");
    Check(!g_independent && !g_projectLoaded && !project.empty() &&
          Read(SaveFile("_points.sdpoints")) == project && !Exists(File("wrong", "_points.sdpoints")),
          "final Save As carries the dormant project only to the matching load");
    ReadLegacySettings();
    Check(HasBank(4, 84), "bank of 84 after last-frame Save As");
    Load("active");
    const auto before = independent::Encode(g_editor.project);
    std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
        << "save: wrote test/saves/lateactive.save at tick 130\r\nmain menu\r\n";
    Load("lateactive");
    Check(g_independent && g_design.Stakes() == 4 && independent::Encode(g_editor.project) == before,
          "last-frame Save As with active project");
    std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
        << "save: wrote test/saves/partial.save at tick 131";
    PutFile(File("", "_names.txt"), "names-v1\n0 Previous game\n", false);
    PutFile(File("", "_ramps.txt"), Read(File("original", "_ramps.txt")), false);
    Load("");
    Check(!Exists(File("partial","_points.sdpoints")), "ignore incomplete write");
    Check(!design_names::Any(g_names) && g_stretches.empty(), "new games ignore stale unsaved names and ramps");
    g_names[0] = "Starter"; SaveNames();
    g_bankE[Key(2)] = 84; SaveBank();
    Select(Choice::Points);
    MapEdit(Add(0, 3, 6));
    const auto draft = g_projectDraft;
    std::ofstream(W(g_logPath), std::ios::binary | std::ios::app)
        << "save: wrote test/saves/first.save at tick 132\r\nmain menu\r\n";
    Load("first");
    Check(g_independent && g_design.Stakes() == 1 && !fs::exists(draft) && g_names[0] == "Starter" &&
          !Exists(File("", "_names.txt")) && HasBank(2, 84), "first save on leave carries S&D and native settings");
    Load("");
    Select(Choice::Points);
    MapEdit(Add(0, 7, 12));
    const auto conflict = g_projectDraft;
    SaveAs("choice");
    Load("choice");
    Check(fs::exists(conflict) && !Exists(SaveFile("_points.sdpoints")) &&
          Read(SaveFile(project_draft::SourceSuffix)) == "points\n", "pending draft cannot claim an existing source choice");
}
static bool HasBackup(const std::string& path, unsigned version, const std::string& prior) {
    const fs::path project(W(path));
    const auto prefix = project.filename().wstring() + L".pre-v" + std::to_wstring(version) + L"-";
    for (const auto& f : fs::directory_iterator(project.parent_path()))
        if (f.path().filename().wstring().starts_with(prefix) && f.path().extension() == L".bak" &&
            Read(U8(f.path().c_str())) == prior) return true;
    return false;
}
static void PreviewUpgrade() {
    // This is preview data only. The 0.9.3.3 release has no .sdpoints format.
    independent::Project p;
    auto pt = [&](double x, double z, double y = 10) { return stake::P{x,z,y,0,p.nextId++}; };
    p.Create(0, false).pts = {pt(-40,0), pt(0,0), pt(40,0)};
    p.features.front().name = "North haul";
    p.Create(1, false).pts = {pt(0,0), pt(0,45,6)};
    p.forks.push_back({2,4});
    auto& strip = p.Create(2, true);
    strip.name = "Baked west";
    strip.pts = {pt(0,0),pt(5,0),pt(8,1),pt(7,3),pt(5,2),pt(0,2)};
    Check(road_strip::Mesh(&strip, nullptr), "fixture baked pad has a valid perimeter and faces");
    p.Create(3, false).pts = {pt(100,100,11),pt(130,100,11),pt(160,100,11)};
    p.Create(4, true).pts = {pt(80,80),pt(100,80),pt(100,120),pt(80,120)};
    p.features.back().name = "Shop yard";
    for (int i = 5; i < 8; ++i) p.Create(i, false).pts = {pt(50+i,75)};
    const auto path = File("preview", "_points.sdpoints");
    const auto v3 = independent::Encode(p);
    Check(v3.starts_with("SDPROJECT 3 ") && p.features.size() == 8, "version 3 fixture with shared coordinates");
    PutFile(path, v3, false);
    Load("preview");
    Select(Choice::Points);
    Check(g_independent && g_projectVersion == 3 && Read(path) == v3 && !HasBackup(path, 4, v3),
          "selecting a v3 project leaves its bytes alone");
    Event unchanged{Event::NameColour};
    unchanged.area = 0; unchanged.elementId = 1; unchanged.name = "North haul";
    Check(!ProjectEdit(unchanged) && strstr(g_hud.msg, "No change.") &&
          g_projectVersion == 3 && Read(path) == v3 && g_projectBytes == v3 &&
          !HasBackup(path, 4, v3) && g_editor.undo.empty(),
          "no-op on v3 leaves version, bytes and history intact");
    const auto ninth = Add(8, 55, 88);
    auto lock = CreateFileW(W(path).c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(lock != INVALID_HANDLE_VALUE, "fixture acquired an exclusive handle");
    if (lock != INVALID_HANDLE_VALUE) {
        const bool rejected = !ProjectEdit(ninth);
        CloseHandle(lock);
        Check(rejected && g_editor.undo.empty() && independent::Encode(g_editor.project) == v3 &&
              Read(path) == v3 && !HasBackup(path, 4, v3), "failed backup refuses the edit without consuming history");
    }
    Check(ProjectEdit(ninth), "create ninth element from v3");
    const auto v4 = Read(path);
    Check(v4.starts_with("SDPROJECT 4 ") && HasBackup(path, 4, v3), "byte-exact pre-v4 backup");
    Load("preview");
    const auto& loaded = g_editor.project;
    Check(g_independent && loaded.features.size() == 9 && loaded.features.back().elementId == 9 &&
          loaded.features[2].tri == p.features[2].tri && loaded.forks.size() == 1 &&
          loaded.forks[0].main == 2 && loaded.forks[0].tip == 4 &&
          independent::Encode(loaded) == v4, "v4 reload preserves IDs, fork, shared points and baked faces");
    SaveAs("previewcopy");
    Check(Read(path) == v4 && Read(SaveFile("_points.sdpoints")) == v4, "v4 Save As is an independent copy");
    Event join; join.kind = Event::JoinPad; join.refs = {{3,12}}; join.elementId = 5;
    RefreshGeometry();
    const auto preview = PreviewPad(12,5);
    Check(preview.error.empty() && preview.length>0 && PreviewPad(12,5).length==preview.length &&
          Read(SaveFile("_points.sdpoints"))==v4, "preview fits the yard without changing the project");
    Check(PreviewPad(1,5).error=="Detach the existing fork first.", "preview explains the existing fork");
    Check(ProjectEdit(join), "join approach to yard with automatic length");
    Check(g_padFits.empty() && g_proj.pads.size()>3 && g_proj.pads[3] &&
          std::abs((g_proj.pads[3]->finish-g_proj.pads[3]->exit)-preview.length)<1e-6,
          "fitted entrance matches preview and clears stale fits");
    const auto copy = SaveFile("_points.sdpoints");
    const auto v5 = Read(copy);
    Check(v5.starts_with("SDPROJECT 5 ") && HasBackup(copy, 5, v4), "byte-exact pre-v5 backup");
    Load("previewcopy");
    Check(g_independent && loaded.pads.size() == 1 && loaded.pads[0].length == 0 &&
          loaded.pads[0].tip == 12 && loaded.pads[0].pad == 5 && independent::Encode(loaded) == v5,
          "v5 reload keeps automatic transition and authored heights");
    join.kind = Event::PadLength; join.x = 15;
    Check(ProjectEdit(join), "set manual pad transition");
    Load("previewcopy");
    Check(loaded.pads.size() == 1 && loaded.pads[0].length == 15 &&
          loaded.features.size() == 9 && loaded.features[3].pts.front().y == 11 &&
          loaded.features[4].name == "Shop yard", "v5 manual length, road height and yard name survive reload");
    join.kind = Event::DetachPad;
    Check(ProjectEdit(join) && Read(copy) == v4, "detaching restores exact v4 project");
    Event clear; clear.kind = Event::Clear; clear.area = 8;
    Check(ProjectEdit(clear) && Read(copy).starts_with("SDPROJECT 3 ") && Read(path) == v4,
          "removing the last high slot returns to v3 and keeps source v4 intact");
    Load("previewcopy");
    p.nextElementId++; p.nextId++; // IDs are deliberately never reused.
    Check(independent::Encode(loaded) == independent::Encode(p), "original eight elements retained and counters advanced");
    // A road can carry another branch while remaining attached at its end.
    p.Create(8,false).pts = {pt(0,22.5,8),pt(45,22.5,8)};
    const auto beforeNetwork = independent::Encode(p);
    const auto chain = File("network","_points.sdpoints");
    PutFile(chain,beforeNetwork,false);
    Load("network");
    Select(Choice::Points);
    RefreshGeometry();
    Event fork{Event::JoinFork};
    fork.refs={{1,4},{8,p.features.back().pts.front().id}};
    fork.value="segment"; fork.elementId=5;
    Check(PreviewFork(fork).empty() && Read(chain)==beforeNetwork, "segment junction preview leaves v4 intact");
    Check(ProjectEdit(fork) && g_projectVersion==7 && HasBackup(chain,7,beforeNetwork),
          "second junction stores v7 and byte-exact prior project");
    const auto network = Read(chain);
    Load("network");
    RefreshGeometry();
    Check(g_editor.project.forks.size()==2 && g_forkFits.size()==2 && g_proj.forks.size()==9 &&
          g_proj.forks.front()==g_proj.forks.back() && g_proj.forks.front() &&
          g_proj.forks.front()->links.size()==2 && independent::Encode(g_editor.project)==network,
          "v7 reload restores both junctions and a common tracking surface");
    Event detach{Event::DetachFork}; detach.refs={fork.refs.back()};
    Check(ProjectEdit(detach) && g_projectVersion==4 && g_editor.project.forks.size()==1 &&
          g_editor.project.forks.front().tip==4, "detach leaves first fork and returns to v4");
    PutFile(File("damaged", "_points.sdpoints"), "SDPROJECT 5 incomplete", false);
    PutFile(File("damaged", project_draft::SourceSuffix), "points\n", false);
    Load("damaged");
    Check(!g_independent && !g_projectLoaded && !g_follow &&
          Read(SaveFile("_points.sdpoints")) == "SDPROJECT 5 incomplete", "malformed project stays untouched");
}
static void DormantConflict() {
    // PreviewUpgrade leaves eight elements in the source and nine in the other project.
    const auto source = Read(File("previewcopy", "_points.sdpoints"));
    const auto other = Read(File("preview", "_points.sdpoints"));
    auto project = [](const std::string& slot) { return File(slot, "_points.sdpoints"); };
    auto choice = [](const std::string& slot) { return File(slot, project_draft::SourceSuffix); };
    PutFile(project("dormant"), source, false);
    PutFile(choice("dormant"), "configured\n", false);
    Event join; join.kind = Event::JoinPad; join.refs = {{3,12}}; join.elementId = 5;
    for (const std::string slot : {"bothheld", "projectheld", "choiceheld"}) {
        const auto saved = slot == "choiceheld" ? std::string{} : other;
        const std::string pref = slot == "projectheld" ? "" : "configured\n";
        if (!saved.empty()) PutFile(project(slot), saved, false);
        if (!pref.empty()) PutFile(choice(slot), pref, false);
        auto protectedFiles = [&] { return Read(project(slot)) == saved && Read(choice(slot)) == pref; };
        Load("dormant");
        SaveAs(slot);
        Check(!g_projectLoaded && protectedFiles(), "occupied Save As keeps a dormant project unopened");
        Select(Choice::Points);
        Check(g_independent && g_projectPath.empty() && independent::Encode(g_editor.project) == source &&
              protectedFiles(), "first open after conflict uses the original, leaving the occupied choice alone");
        Check(ProjectEdit(join) && protectedFiles() && !HasBackup(project(slot), 5, saved),
              "dormant collision cannot write or back up the other project");
        const auto updated = independent::Encode(g_editor.project);
        SaveAs(slot + "copy");
        const auto copy = project(slot + "copy");
        Check(Read(copy) == updated && Read(project("dormant")) == source && protectedFiles() &&
              ProjectEdit(Event{Event::Undo}) && Read(copy) == source &&
              ProjectEdit(Event{Event::Redo}) && Read(copy) == updated && HasBackup(copy, 5, source),
              "fresh rescue owns the edit, Undo, Redo and backup");
    }
    PutFile(project("firstheld"), other, false);
    PutFile(choice("firstheld"), "configured\n", false);
    Load("");
    SaveAs("firstheld");
    Select(Choice::Points);
    Check(g_independent && g_projectPath.empty() && g_editor.project.features.empty() &&
          Read(project("firstheld")) == other && Read(choice("firstheld")) == "configured\n",
          "a new game with no project cannot adopt an old slot's points on first save");
    Load("firstheld");
    Select(Choice::Points);
    Check(g_projectPath == project("firstheld") && independent::Encode(g_editor.project) == other,
          "explicitly reloading the occupied slot restores its own project");

    // Delayed solo confirmation can arrive after Save As and an autosave.
    PutFile(choice("dormant"), "points\n", false);
    PutFile(choice("waitheld"), "configured\n", false);
    for (const std::string slot : {"waitheld", "freeafterwait"}) {
        online = true; sessionPlayer = -1;
        Load("dormant");
        SaveAs(slot); SaveAs(slot);
        Check(!g_projectLoaded && !g_saveSolo, "startup waits for solo confirmation");
        online = false; sessionPlayer = 0;
        g_followAt = g_nextSoloCheck = 0; FollowSave(); ProjectKey(0);
        Check(g_independent && independent::Encode(g_editor.project) == source &&
              (slot == "waitheld" ? g_projectPath.empty() && Read(choice(slot)) == "configured\n" :
                                    g_projectPath == project(slot) && Read(choice(slot)) == "points\n"),
              "delayed restore keeps the original choice and distinguishes autosave from collision");
    }
}
static void SameSiteNameReload() {
    // The log can cross two visits to the same map without a menu frame.
    auto reload = [](const char* lines) {
        std::ofstream(W(g_logPath), std::ios::binary | std::ios::app) << lines;
        g_followAt = 0; FollowSave(); ProjectKey(0);
    };
    Load("");
    Event rename; rename.kind = Event::NameColour; rename.area = 0; rename.name = "First visit";
    MapEdit(rename);
    Check(g_names[0] == "First visit", "unnamed game holds a colour name");
    reload("main menu\r\nsite 'start' loaded in 1 ms\r\nsite 'Sample' loaded in 2 ms\r\n");
    Check(g_atSite == "sample" && g_atSave.empty() && g_names[0].empty(),
          "another unnamed load on the same map clears the old game's colour names");
    SaveAs("secondvisit");
    Check(Read(File("secondvisit", "_names.txt")).find("First visit") == std::string::npos,
          "first save of a different game cannot inherit the abandoned name");
    PutFile(File("secondvisit", "_names.txt"), "names-v1\n0 Restored\n", false);
    reload("save: loaded from test/saves/secondvisit.save\r\nsite 'Sample' loaded in 3 ms\r\n");
    SaveAs("reloadedcopy");
    Check(g_names[0] == "Restored" && Read(File("reloadedcopy", "_names.txt")) == "names-v1\n0 Restored\n",
          "same-key reload picks up the current labels before another Save As");
}
static void ProjectEditWrites() {
    independent::Project source;
    auto& road = source.Create(0, false);
    road.name = "Before";
    road.pts = {{0,0,7,0,1}, {10,0,7,0,2}};
    source.nextId = 3;
    const auto before = independent::Encode(source);
    const auto raw = before + "\r\n";
    road.name = "After";
    const auto after = independent::Encode(source);
    const auto path = File("editbytes", "_points.sdpoints");
    PutFile(path, raw, false);
    Load("editbytes");
    Select(Choice::Points);

    auto edit = [](const Event& event, unsigned encodes, bool success) {
        independent::fixtureProjectEncodeCalls = 0;
        const bool changed = ProjectEdit(event);
        return changed == success && independent::fixtureProjectEncodeCalls == encodes;
    };
    Event rename{Event::NameColour}; rename.area = 0; rename.elementId = 1; rename.name = "Before";
    Check(edit(rename, 2, false) && strstr(g_hud.msg, "No change.") && Read(path) == raw &&
          g_projectBytes == raw && g_editor.undo.empty(), "no-op preserves noncanonical loaded bytes and history");
    rename.name = "After";
    independent::failEncodeCall = 2;
    const bool failedEncode = edit(rename, 2, false);
    independent::failEncodeCall = 0;
    Check(failedEncode && strstr(g_hud.msg, "Could not encode") && Read(path) == raw &&
          g_projectBytes == raw && g_editor.undo.empty() && g_editor.redo.empty() &&
          independent::Encode(g_editor.project) == before && !Exists(path + ".tmp"),
          "failed candidate encoding keeps loaded bytes and history and does not retry encoding");
    Check(edit(rename, 2, true) && Read(path) == after && g_projectBytes == after && g_editor.undo.size() == 1,
          "ordinary edit encodes twice and persists the canonical bytes");
    Check(edit(Event{Event::Undo}, 1, true) && Read(path) == before && g_projectBytes == before &&
          g_editor.undo.empty() && g_editor.redo.size() == 1, "Undo encodes once and restores the canonical snapshot");
    rename.name = "Before";
    Check(edit(rename, 2, false) && Read(path) == before && g_editor.redo.size() == 1,
          "no-op between Undo and Redo preserves the redo step");

    const auto lock = CreateFileW(W(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(lock != INVALID_HANDLE_VALUE, "hold project open to deny replacement");
    if (lock != INVALID_HANDLE_VALUE) {
        const bool failed = edit(Event{Event::Redo}, 1, false);
        CloseHandle(lock);
        Check(failed && strstr(g_hud.msg, "cannot move the temporary file") && Read(path) == before &&
              g_projectBytes == before && independent::Encode(g_editor.project) == before &&
              g_editor.undo.empty() && g_editor.redo.size() == 1 && !Exists(path + ".tmp"),
              "failed Redo leaves the project, disk bytes and history intact");
    }
    Check(edit(Event{Event::Redo}, 1, true) && Read(path) == after && g_projectBytes == after &&
          g_editor.undo.size() == 1 && g_editor.redo.empty(), "Redo retry encodes once and restores exact committed bytes");

    Load("");
    Select(Choice::Points);
    Check(edit(Add(0, 5, 0), 2, true) && !g_projectDraft.empty(), "draft edit also encodes twice");
    const auto draft = g_projectDraft;
    const auto draftBytes = independent::Encode(g_editor.project);
    Check(Read(U8(draft.c_str())) == draftBytes && g_projectBytes == draftBytes, "draft stores the canonical bytes");
    SaveAs("editbytesdraft");
    Check(g_projectDraft.empty() && !fs::exists(draft) && Read(SaveFile("_points.sdpoints")) == draftBytes,
          "first Save As moves the exact draft bytes into the named project");
}
static void ExternalProjectChange() {
    const auto original = Read(File("previewcopy", "_points.sdpoints"));
    const auto blank = File("lateblank", "_points.sdpoints");
    Load("lateblank");
    Select(Choice::Points);
    PutFile(blank, original, false);
    Check(!ProjectEdit(Add(0, 3, 4)) && strstr(g_hud.msg,"Edit cancelled") &&
          Read(blank) == original && g_editor.undo.empty() &&
          g_editor.project.features.empty() && !Exists(blank + ".tmp"),
          "a project appearing after first selection survives the first edit");

    const auto path = File("latechange", "_points.sdpoints");
    PutFile(path, original, false);
    PutFile(File("latechange", project_draft::SourceSuffix), "points\n", false);
    Load("latechange");
    Event rename; rename.kind = Event::NameColour; rename.area = 4; rename.elementId = 5;
    rename.name = "Renamed";
    auto other = original;
    other.replace(other.find("Shop yard"), 9, "West yard");
    const fs::path projectFile = W(path);
    const auto modified = fs::last_write_time(projectFile);
    PutFile(path, other, false);
    fs::last_write_time(projectFile, modified);
    Check(other.size() == original.size() && fs::last_write_time(projectFile) == modified,
          "external replacement fixture preserves size and modification time");
    Check(!ProjectEdit(rename) && strstr(g_hud.msg,"changed or unreadable") &&
          Read(path) == other && g_editor.undo.empty() &&
          independent::Encode(g_editor.project) == original,
          "matching metadata cannot bypass byte comparison through a stale editor");
    SaveAs("rescuelate");
    Check(Read(path) == other && Read(SaveFile("_points.sdpoints")) == original && ProjectEdit(rename),
          "Save As rescues the open copy and permits further edits");
    Load("latechange");
    Check(independent::Encode(g_editor.project) == other && ProjectEdit(rename),
          "a new load accepts the changed project and permits further edits");
    const auto edited = Read(path);
    Event undo; undo.kind = Event::Undo;
    Check(DeleteFileW(W(path).c_str()) && !ProjectEdit(undo) && !Exists(path) &&
          g_editor.undo.size() == 1 && g_editor.redo.empty(), "missing project blocks stale Undo and keeps history");
    PutFile(path, edited, false);
    Check(ProjectEdit(undo) && Read(path) == other, "restoring the exact file permits Undo");

    Load("");
    Select(Choice::Points);
    Check(ProjectEdit(Add(0, 0, 0)), "draft started before external change test");
    SaveAs("linkedlate");
    Check(ProjectEdit(Add(0, 5, 0)) && ProjectEdit(Add(0, 10, 0)), "linked draft permits repeated edits");
    const auto linked = SaveFile("_points.sdpoints");
    PutFile(linked, other, false);
    Check(!ProjectEdit(undo) && Read(linked) == other, "a changed linked draft cannot be overwritten by Undo");

    const auto v1path = File("latelegacy", "_points.sdpoints");
    std::string v1 = "SDPROJECT 1 3 1\r\nroad 7 0 2 0 0 \"\"\r\n"
                     "p 1 0 0 1 0 -1 -1 -1\r\np 2 1 0 1 0 -1 -1 -1\r\nend\r\n";
    v1.resize(8192, ' '); // valid older bytes, not the current writer's canonical form
    PutFile(v1path, v1, false);
    PutFile(File("latelegacy", project_draft::SourceSuffix), "points\n", false);
    Load("latelegacy");
    PutFile(v1path, v1 + "X", false);
    Check(g_projectVersion == 1 && !ProjectEdit(Add(0, 2, 3)) && Read(v1path) == v1 + "X" &&
          !HasBackup(v1path, 3, v1 + "X"), "a changed file with an unchanged prefix cannot be upgraded");
    PutFile(v1path, v1, false);
    Check(ProjectEdit(Add(0, 2, 3)) && HasBackup(v1path, 3, v1) && g_projectVersion == 3,
          "an unchanged older project with noncanonical bytes can still be upgraded");
}
static void RepeatUpgrade() {
    // The two named copies left by PreviewUpgrade are v3 and v4 respectively.
    Event join; join.kind = Event::JoinPad; join.refs = {{3,12}}; join.elementId = 5;
    Event detach = join; detach.kind = Event::DetachPad;
    Event rename; rename.kind = Event::NameColour; rename.area = 4; rename.elementId = 5;
    rename.name = "After detach";
    for (unsigned version : {3u, 4u}) {
        const std::string slot = "again" + std::to_string(version);
        const auto path = File(slot, "_points.sdpoints");
        const auto original = Read(File(version == 3 ? "previewcopy" : "preview", "_points.sdpoints"));
        PutFile(path, original, false);
        PutFile(File(slot, project_draft::SourceSuffix), "points\n", false);
        Load(slot);
        Check(g_independent && g_projectVersion == version && ProjectEdit(join) && HasBackup(path, 5, original),
              "initial pad join backs up the compatible project");
        Check(ProjectEdit(detach) && Read(path) == original, "detaching restores the older file format");
        Check(ProjectEdit(rename), "edit the detached project without closing it");
        const auto revised = Read(path);
        Check(revised != original && g_projectVersion == version, "remember the version actually on disk after detach");
        Check(ProjectEdit(join) && Read(path).starts_with("SDPROJECT 5 ") &&
              HasBackup(path, 5, revised) && HasBackup(path, 5, original),
              "rejoining protects the latest compatible edits and keeps the original backup");

        const auto retry = slot + "retry";
        const auto target = File(retry, "_points.sdpoints");
        PutFile(target, revised, false);
        PutFile(File(retry, project_draft::SourceSuffix), "points\n", false);
        Load(retry);
        // Deny the final replace, but allow the backup. The next attempt
        // uses exactly the same clock tick and must keep the first backup.
        auto lock = CreateFileW(W(target).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(lock != INVALID_HANDLE_VALUE, "deny project replacement only");
        if (lock == INVALID_HANDLE_VALUE) continue;
        frozenTick = GetTickCount64();
        const auto first = target + ".pre-v5-" + std::to_string(frozenTick) + ".bak";
        const bool failed = !ProjectEdit(join);
        CloseHandle(lock);
        Check(failed && g_projectVersion == version && g_editor.undo.empty() && g_editor.redo.empty() &&
              Read(first) == revised && Read(target) == revised && !Exists(target + ".tmp") &&
              independent::Encode(g_editor.project) == revised, "failed final write retains backup, version, bytes and history");
        const auto occupied = target + ".pre-v5-" + std::to_string(frozenTick + 1) + ".bak";
        PutFile(occupied, "keep older backup", false);
        const bool saved = ProjectEdit(join);
        frozenTick = 0;
        Check(saved && g_projectVersion == 5 && Read(target).starts_with("SDPROJECT 5 ") &&
              Read(first) == revised && Read(occupied) == "keep older backup" && g_editor.undo.size() == 1,
              "retry within the same tick succeeds without replacing a backup");
        if (version == 4) {
            Event clear; clear.kind = Event::Clear; clear.area = 8;
            Check(ProjectEdit(detach) && ProjectEdit(clear) && g_projectVersion == 3,
                  "remove the last high slot after detaching");
            const auto low = Read(target);
            Check(ProjectEdit(Add(8, 55, 88)) && g_projectVersion == 4 && HasBackup(target, 4, low),
                  "reusing a high slot protects the latest v3 file");
        }
    }
}
static void LegacyLayouts() {
    // The older custom-output layout may coexist with per-save data on disk.
    const auto existing = File("original", "_curve_radii.txt");
    const auto kept = Read(existing);
    const auto key = std::to_string(Key(2));
    PutFile(root + "\\sites\\sample\\original_curve_radii.txt", "older", false);
    PutFile(root + "\\sites\\sample_curve_radii.txt", key + " 24\n", true);
    PutFile(root + "\\sites\\sample_curve_bank.txt", key + " 32\n", true);
    MoveFromModFolder();
    Check(!kept.empty() && Read(existing) == kept && Read(root + "\\sites_old\\sample\\original_curve_radii.txt") == "older",
          "legacy custom folder merge protects newer files and retains old copies");
    Load("seeded");
    Check(g_radius == std::map<uint64_t,double>{{Key(2),24}} && HasBank(2,32) &&
          !Exists(g_radiiFile) && !Exists(BankFile(g_radiiFile)), "legacy map defaults are read without writing on entry");
    PutFile(File("ownbank", "_curve_bank.txt"), key + " 9\n", true);
    Load("ownbank");
    Check(g_radius == std::map<uint64_t,double>{{Key(2),24}} && HasBank(2,9), "named bank beats legacy map bank");
    Load("");
    Check(g_radius.empty() && g_bankE.empty() && !g_projectLoaded, "new game cannot inherit another game's map defaults");
}
#endif

int wmain(int argc, wchar_t** argv) {
    // Both binaries run only inside the private directory made by the driver.
    const auto fixture = fs::current_path() / "fixture";
    if (argc != 3 || !fs::is_regular_file("baseline.tar") || !fs::is_directory(fixture) ||
        !fs::is_directory(argv[1]) || !fs::equivalent(argv[1], fixture)) return 2;
#ifdef SD_BASELINE
    const bool write = !wcscmp(argv[2], L"write");
    if ((write && !fs::is_empty(fixture)) || (!write && wcscmp(argv[2], L"read"))) return 2;
#else
    if (wcscmp(argv[2], L"upgrade") || !fs::is_regular_file(fixture / "original.dtdesign")) return 2;
#endif
    root = U8(argv[1]);
    MLApi api{};
    api.Log = IgnoreLog;
    api.Toast = [](const char*) { toasts++; };
    api.Setting = [](const char*, const char* key, char* out, int n) {
        return !strcmp(key, "output folder") ? snprintf(out, n, "%s", root.c_str()) : 0;
    };
    api.KeyName = [](const char*, const char*, char*, int) { return 0; };
    api.version = 5;
    api.Session = [](int* player) { if (player) *player = online ? sessionPlayer : 0; return int(online); };
    api.KeyPressed = [](const char*, const char*) { return 0; };
    ml = &api;
    if (OutputRoot() != root) return 2;
#ifdef SD_BASELINE
    Baseline(write);
#else
    SourceIsolation();
    SaveAsCases();
    FirstSaveFailures(false);
    FirstSaveFailures(true);
    OwnersFailures();
    GuestOwnersImport();
    DelayedFirstSave();
    OrderedWrites();
    LeavingCases();
    ReusedSlot();
    PreviewUpgrade();
    RepeatUpgrade();
    DormantConflict();
    SameSiteNameReload();
    ProjectEditWrites();
    ExternalProjectChange();
    LegacyLayouts();
    ProjectSharing();
#endif
    printf("%s migration fixture: %d failure(s)\n", kModVersion, failures);
    return failures ? 1 : 0;
}
