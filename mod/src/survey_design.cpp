#include "fpselect.h"
// survey_design.cpp - Survey and Design: a code mod for the Dirt Town Mod Loader 3.0.
//
//   HUD slip (top left):   E / N / elevation of the ground where you are, a compass tape and survey state.
//   Area survey key:       a square of the chosen half-width around you at the survey spacing, read a few thousand
//                          points a tick, then written on a worker thread: PNEZD CSV, game CSV, Esri ASCII DEM,
//                          LandXML TIN surface and a shaded PNG, the same files as survey_design\tools\dt_survey.py.
//
// Coordinates as the Python tools: easting = x + E0, northing = -z + N0, elevation = y (game +X east, -Z north).
// Keys and settings: mod_configs\survey_design.ini (the [[setting]] rows of mod.toml).
#include "modloader.h"
#include "paper.h"
#include "dt_game.h"
#include "stakeout.h"
#include "radial.h"
#include <type_traits>
#include "align.h"
#include "volumes.h"
#include "proj.h"
#include "mapview.h"
#include "minimap_draw.h"
#include "binding_capture.h"
#include "controller_input.h"
#include "readout.h"
#include "map_window.h"
#include "gamefn.h"
#include "mpowner.h"
#include "contour_control.h"
#include "vehicle_switch.h"
#include "live_vehicles.h"
#include "dig_pass.h"
#include "calibration.h"
#include "vehicle_presets.h"
#include "machine_inspector.h"
#include "world_mesh.h"
#include "pad_outline.h"
#include "pad_slope.h"
#ifdef SURVEY_DEPTH_PROBE
#include "depth_probe.h"
#endif
#include "eg.h"
#include "persave.h"
#include "project_draft.h"
#include "colour_locks.h"
#include "design_names.h"
#include "bake.h"
#include "rough_bake.h"
#include "design_sync.h"
#include <memory>
#include "independent_edit.h"
#include "stake_convert.h"
#include "saved_roads.h"
#include "edgesnap.h"
#include "road_target.h"
#include "datadir.h"
#include "undo.h"
#include "gap.h"
#include "design_tools.h"
#include "bendkeys.h"
#include "turn.h"
#include "validate.h"
#include "evidence.h"
#include "session_stats.h"
#include "debug_recorder.h"
#include "loader_diagnostic.h"
#include "loader_height.h"
#include "dump_log.h"
#include "external_diagnostics.h"
#include "save_io.h"
#include "test_guide.h"
#include "label_place.h"
#ifndef SURVEY_COMMIT
#define SURVEY_COMMIT "unknown"
#endif
#ifdef SURVEY_BETA_BUILD
// Generated only in the isolated beta build. Share one identity across the
// key card, startup log, F8 excerpt and optional local recorder.
#include "../build/beta_build.h"
#undef SURVEY_COMMIT
#define SURVEY_COMMIT SD_BETA_REVISION
#elif defined(SURVEY_CREW_LAB)
#define SD_BETA_LABEL "  |  CREW LAB"
#undef SURVEY_COMMIT
#define SURVEY_COMMIT "crew-lab"
#else
#define SD_BETA_LABEL ""
#endif
#include <atomic>
#include <map>
#include <shlobj.h>
#include <commdlg.h>
#include <fstream>
#pragma comment(lib,"comdlg32.lib")
#include <shellapi.h>
#include <intrin.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cerrno>
#include <ctime>
#include <string>
#include <initializer_list>
#include <string_view>
#include <thread>
#include <vector>

static const char* const MOD = "survey_design";
static const char* const kModVersion = "1.5.0.0";             // as mod.toml; written into exports
static const MLApi* ml = nullptr;
static controller::Input g_controllers;

// Mirror only selected diagnostics. The full host log also contains paths,
// save names and (with a loader) messages from unrelated plugins.
static dump_log::Watch g_dump;
static external_diagnostics::Mailbox g_diagnostics;
static const char* g_diagnosticEdition = "unknown";
static session::CaptureKey g_f8Key;
static std::string g_startLog, g_f8Log;
static ULONGLONG g_f8Time = 0;
static void SupportLog(std::string& excerpt, const char* fmt, ...) {
    char line[1024]{};
    va_list args;
    va_start(args,fmt);
    vsnprintf(line,sizeof line,fmt,args);
    va_end(args);
    ml->Log(MOD,"%s",line);
    if (excerpt.size()<32768) { excerpt+=line; excerpt+='\n'; }
}

// KeyName returns the user's display label (including alternative bindings), or empty when off.
static std::string BoundKeys(const char* setting, bool nameStick) {
    char key[128] = {};
    if (!setting || !ml || !ml->KeyName) return {};
    std::string label;
    if (ml->KeyName(MOD, setting, key, sizeof key) > 0 && !mapview::SameKey(key, "none")) label = key;
    const auto& bindings = g_controllers.bindings;
    for (const auto& [id,button] : bindings.For(setting)) {
        if (!label.empty()) label += " / ";
        label += nameStick ? bindings.Label(button) : button.Label();
    }
    return label;
}
static std::string CurrentKey(const char* setting) { return BoundKeys(setting,false); }
static std::string KeyOr(const char* setting, const char* fallback) {
    const auto key = CurrentKey(setting);
    return key.empty() ? fallback : key;
}

// ------------------------------------------------------------------ state shared by tick (writes) and frame (reads)
static SRWLOCK g_lk = SRWLOCK_INIT;
enum class SlipMode { Full, Lite, Minimap };
struct Hud {
    SlipMode mode = SlipMode::Full;
    minimap::Zoom minimapZoom;
#ifdef SURVEY_DEPTH_PROBE
    bool depthTest = false;
#endif
    bool on = true, have = false, ground = false, headingOk = false, headingTravel = false;
    double x = 0, y = 0, z = 0;           // the player (or seated machine)
    float elev = 0, heading = 0;
    int radiusIdx = 2;
    float spacing = 1;
    double e0 = 0, n0 = 0;
    // stakeout
    bool design = false; char designName[96] = ""; char designErr[96] = "";
    size_t stakes = 0, features = 0, stakeIdx = SIZE_MAX, mostInFeature = 0; char stakeName[64] = ""; double sx = 0, sz = 0, sy = 0;
    bool stakeSel = false;                // a stake is selected (stakeIdx, stakeName, sx / sz / sy, dist, bearing are its)
    bool gameH = false; float gameHv = 0; char gameHOn[24] = "";   // the game's own design height (gamefn T2)
    double dist = 0, bearing = 0; bool here = false, hereTrimmed = false; double hereDesign = 0; char hereOn[64] = "";
    int corner = 0;                       // 0 top left, 1 top right, 2 bottom left, 3 bottom right
    bool job = false, egLoading = false; float egProg = 0, egCover = -1, egW = 0, egD = 0; char egDate[16] = ""; bool writing = false;
    char msg[160] = "";
    char bakeWarning[160] = "";
    char recorder[96] = "";               // bookmark and F8 status: never replaces msg, a result the capture should show
    ULONGLONG msgUntil = 0, recorderUntil = 0;
    bool typing = false; char typed[24] = "";
    bool bend = false; int bendState = 0; char bendA[64] = "", bendB[48] = "", bendNote[128] = "";
    char bendBank[40] = "", bendBankNote[64] = "", bendBankWarn[96] = "";   // warn: "R below min for 40 km/h (R min 50 m)"        // the selected bend's bank: "3.4 deg", "outside +18 cm at 6 m"
    bool bankHere = false; double bankQ = 0, bankShare = 0, bankUp = 0;   // the design cross-slope where you stand (%, share, compass to the high side)
    // cut / fill: 0 off, 1 measuring, 2 done
    int vol = 0; float volProg = 0; bool volStale = false; double cut = 0, fill = 0; size_t volMissing = 0;
    char volFeat[64] = ""; double fcut = 0, ffill = 0; bool volFeatOn = false;
};
static Hud g_hud;
static bool g_mapOpen = false;
static const float kRadii[] = {10, 25, 50, 100, 200};

static std::vector<std::string> g_pending;                // notes from worker threads, shown by the next frame (W6-8: all of them)
static void SayLater(const char* fmt, ...) {
    char t[160]; va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    AcquireSRWLockExclusive(&g_lk); if (g_pending.size() < 8) g_pending.push_back(t); ReleaseSRWLockExclusive(&g_lk);
}
static void Say(const char* fmt, ...);
static void SayPending() {                                // the game thread: each note is toasted and logged
    std::vector<std::string> notes;
    AcquireSRWLockExclusive(&g_lk); notes.swap(g_pending); ReleaseSRWLockExclusive(&g_lk);
    for (const std::string& n : notes) Say("%s", n.c_str());
}
static void KeepNotice(const char* t) {
    AcquireSRWLockExclusive(&g_lk); snprintf(g_hud.msg, sizeof g_hud.msg, "%s", t); g_hud.msgUntil = GetTickCount64() + 6000;
    ReleaseSRWLockExclusive(&g_lk);
}
static void ShowNotice(const char* text) {
    // The open map draws its own wrapping banner over the canvas.
    if (!g_mapOpen) ml->Toast(text);
    KeepNotice(text);
}
static void RecorderNotice(const char* text) {
    if (!g_mapOpen) ml->Toast(text);
    AcquireSRWLockExclusive(&g_lk);
    const ULONGLONG now = GetTickCount64();
    snprintf(g_hud.recorder, sizeof g_hud.recorder, "%s", text);
    g_hud.recorderUntil = now + 6000;
    // Keep a current result long enough for the paired F8 screenshots.
    if (g_hud.msg[0] && now < g_hud.msgUntil) g_hud.msgUntil = now + 6000;
    ReleaseSRWLockExclusive(&g_lk);
}
static void Say(const char* fmt, ...) {
    char t[sizeof g_hud.msg]; va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    ShowNotice(t);
    ml->Log(MOD, "%s", t);
}

// `async save io` (default off, read once a second): the save-related file writes run on worker threads (save_io.h). The
// queue holds the small per-save files; the big queue the original ground's save / load / .bak copy (never behind each other).
static std::atomic<bool> g_asyncIo{false};
static saveio::Queue g_saveQ, g_bigQ;

// ------------------------------------------------------------------ settings (read once a second)
static double SettingNum(const char* name, double def) {
    char v[64] = "";
    if (ml->Setting(MOD, name, v, sizeof v) <= 0 || !v[0]) return def;
    char* end = nullptr; double d = strtod(v, &end);
    return end != v && std::isfinite(d) ? d : def;
}
// A new angle overrides the old slope key. "default" preserves existing sites on upgrade.
static double BankSettingPct(const char* name, const char* legacy, double fallback) {
    const double deg = SettingNum(name, NAN);
    return std::isfinite(deg) ? bank::DegToPct(deg) : std::clamp(SettingNum(legacy, fallback), 0.0, bank::kMaxBankPct);
}
static std::string SettingStr(const char* name) {
    char v[512] = "";
    ml->Setting(MOD, name, v, sizeof v);
    return v;
}
// Some actions ignore extra modifiers to avoid triggering a neighbouring shortcut.
// Honour a modifier explicitly requested by the player, still consuming blocked edges.
static bool CapturingBinding();
static bool ShortcutPressed(const char* name, bool blockCtrl = false, bool blockShift = false) {
    // Poll even while recording so a captured press cannot fire when the editor finishes.
    const bool key = ml->KeyPressed(MOD, name) != 0;
    if (CapturingBinding()) return false;
    const bool controller = g_controllers.Active(name);
    if (recorder::debug.Enabled() && (controller || key))
        recorder::debug.Write("debug_input", evidence::Object{}.Add("action",name).Add("controller",controller).Add("keyboard",key));
    if (controller) return true;
    if (!key) return false;
    if (!strcmp(name,"group owners") || !strcmp(name,"selection owners")) {
        const bool ctrlY=ImGui::GetCurrentContext() && ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyAlt &&
                         ImGui::IsKeyPressed(ImGuiKey_Y,false);
        if (keybind::OwnersOnRedo(SettingStr(name),ctrlY)) return false;
    }
    if (!blockCtrl && !blockShift) return true;
    for (const auto& choice : keybind::Alternatives(SettingStr(name)))
        if (!choice.key.empty() && (!blockCtrl || choice.ctrl) && (!blockShift || choice.shift)) return true;
    return false;
}
static bool ShortcutHeld(const char* name) {
    return ml->KeyHeld(MOD,name) || g_controllers.Active(name,true);
}
// UTF-8 <-> UTF-16 for the Win32 calls: every path in the mod is UTF-8 (settings, the log, Documents)
static std::wstring W(const std::string& u8) { std::wstring w; eg::detail::Utf8ToWide(u8, &w); return w; }
static std::string U8(const wchar_t* w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return "";
    std::string s(size_t(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}
// The mod's own folder (<game>\mods\survey_design): the folder of this DLL. No COM, safe under the loader lock.
static std::string ModDir() {
    static std::string dir;
    if (!dir.empty()) return dir;
    HMODULE me = nullptr; wchar_t path[MAX_PATH] = L"";
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&ModDir, &me) ||
        !GetModuleFileNameW(me, path, MAX_PATH)) return "";
    std::string d = U8(path);
    const size_t k = d.find_last_of("\\/");
    if (k == std::string::npos) return "";
    return dir = d.substr(0, k);
}
// <game>\mod_configs\survey_design: the game's folder is the exe's (datadir.h says why not the mod's own folder)
static std::string DataRoot() {
    static std::string dir;
    if (!dir.empty()) return dir;
    wchar_t path[MAX_PATH] = L"";
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return "";
    return dir = datadir::Root(U8(path), MOD);
}
// Everything the mod writes: the `output folder` setting, else <game>\mod_configs\survey_design (share\, import\,
// civil3d\, site_data\). Never Documents: on many PCs that is inside OneDrive.
static std::string OutputRoot() {
    std::string s = datadir::Trim(SettingStr("output folder"));
    if (s.empty()) s = DataRoot();
    if (s.empty()) s = ModDir();
    if (s.empty()) s = ".";
    return s;
}
// per-site files (the original ground, bend radii, group owners): <output>\site_data\<site><suffix>
static std::string SitesDir() { return OutputRoot() + "\\" + datadir::kSites; }
static std::string SiteFile(const char* suffix);

// ------------------------------------------------------------------ the site's name and map rectangle, from the game's log
// The newest %APPDATA%\Dirt Town\<account>\log\run.*.log: the last "site '<name>' loaded" (not the menu's 'start'),
// with the "site rect: ... W by H cells from (X0, Z0)" and "cellSize C" lines before it. Same as dt_survey.py.
// source: the map file the terrain was built from, as the log's "N row(s) from <path>'s recipe" names it, relative
// to its sites folder ("flower_hill/flower_hill.toml", "valley/versions/<id>/valley.toml"); sourceAbs: the full path
struct SiteInfo {
    std::string name = "site"; bool rect = false; double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    std::string source, sourceAbs, log;
    size_t loadOffset = 0;
    bool workshop = false;
};
// A Workshop source is public only from its numeric item ID down. Keep subfolders
// inside that item, without drive letters, empty components or relative traversal.
static bool WorkshopRecipe(std::string_view path) {
    size_t slash = path.find('/');
    if (!slash || slash == path.npos || path.find_first_not_of("0123456789") != slash) return false;
    do {
        path.remove_prefix(slash + 1);
        slash = path.find('/');
        const auto part = path.substr(0, slash);
        if (part.empty() || part == "." || part == ".." || part.find_first_of(":\\\r\n") != part.npos) return false;
    } while (slash != path.npos);
    return true;
}
static std::string RelSource(std::string p, bool& workshop) {
    workshop = false;
    for (auto& c : p) if (c == '\\') c = '/';
    const std::string lo = stake::Lower(p);
    const size_t k = lo.rfind("/sites/");
    // "Sites" may be the Windows account name or a folder inside the recipe.
    // In either case, a Workshop item takes priority over the local sites root.
    const size_t last = lo.rfind("/workshop/");
    for (size_t w = last; w != lo.npos; w = w ? lo.rfind("/workshop/", w - 1) : lo.npos) {
        const auto tail = std::string_view(lo).substr(w + 10);
        if (tail.empty() || tail.front() < '0' || tail.front() > '9') continue;
        if (!WorkshopRecipe(tail)) return {};
        workshop = true;
        return "workshop-" + std::string(tail);
    }
    // Do not export a profile path if the Workshop marker was malformed.
    // A local site may itself be named "workshop".
    if (k == lo.npos || (last != lo.npos && last > k + 6)) return {};
    return lo.substr(k + 7);
}
static std::string NewestLogScan() {
    wchar_t app[MAX_PATH]; if (!GetEnvironmentVariableW(L"APPDATA", app, MAX_PATH)) return "";
    std::wstring best; FILETIME bt = {};
    WIN32_FIND_DATAW a; std::wstring root = std::wstring(app) + L"\\Dirt Town\\";
    HANDLE ha = FindFirstFileW((root + L"*").c_str(), &a);
    if (ha == INVALID_HANDLE_VALUE) return "";
    do {
        if (!(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || a.cFileName[0] == L'.') continue;
        std::wstring dir = root + a.cFileName + L"\\log\\";
        WIN32_FIND_DATAW f; HANDLE hf = FindFirstFileW((dir + L"run.*.log").c_str(), &f);
        if (hf == INVALID_HANDLE_VALUE) continue;
        do { if (CompareFileTime(&f.ftLastWriteTime, &bt) > 0) { bt = f.ftLastWriteTime; best = dir + f.cFileName; } } while (FindNextFileW(hf, &f));
        FindClose(hf);
    } while (FindNextFileW(ha, &a));
    FindClose(ha);
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (n && n < MAX_PATH)
        best = dump_log::LocalRun(best, std::filesystem::path(exe).parent_path());
    return U8(best.c_str());
}
// The log's shared state, under g_logLk: the newest log's path (scanned every 2 s), and its text, read once and then only
// what the game appended since (it was read whole, several times every 2 s, on the game thread).
static std::mutex g_logLk;
static std::string g_logPath, g_logTextFile, g_logText; static ULONGLONG g_logNext = 0; static unsigned g_logGen = 0;
// async save io (6.2b): a log pump thread keeps all of that current and the game thread only
// reads the copy. PumpUp(): the pump is running; otherwise (off, or not started yet) the game thread does it, as before.
struct LogStat { std::string path; ULONGLONG size = 0; FILETIME t{}; bool ok = false; };
static std::atomic<bool> g_pumpAlive{false};
static std::atomic<ULONGLONG> g_pumpPing{0};
static LogStat g_logStat;                                     // the newest log as the pump last saw it (g_logLk)
static bool PumpUp() { return g_asyncIo.load() && g_pumpAlive.load(); }
// the scan above walks every account's log folder: at most every 2 s (a new run's log is seen within 2 s)
static std::string NewestLog() {
    std::lock_guard<std::mutex> lock(g_logLk);
    const ULONGLONG now = GetTickCount64();
    if (!PumpUp() && (now >= g_logNext || g_logPath.empty())) {
        g_logPath = NewestLogScan();
        g_logNext = now + 2000;
    }
    return g_logPath;
}
// The newest log's text, read once and then only what the game appended since. A new log, or a shorter one (rewritten),
// is read from its start. fn runs on it under the lock with the text and its generation (a new one each time the text
// starts again); false when the log cannot be opened. An explicit player edit
// can request the disk tail before using the save identity, even with the pump running.
template <class Fn> static bool WithLogText(Fn&& fn, bool fresh = false) {
    const std::string path = NewestLog();
    std::lock_guard<std::mutex> lock(g_logLk);
    if (PumpUp() && !fresh) { fn(g_logText, g_logGen); return true; }
    HANDLE h = path.empty() ? INVALID_HANDLE_VALUE
             : CreateFileW(W(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) { return false; }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size)) { CloseHandle(h); return false; }
    if (path != g_logTextFile || size.QuadPart < (LONGLONG)g_logText.size()) { g_logTextFile = path; g_logText.clear(); g_logGen++; }
    if (fresh && !g_logText.empty()) {
        char tail[128]; DWORD got = 0;
        const DWORD count = DWORD(std::min(g_logText.size(), sizeof tail));
        LARGE_INTEGER p; p.QuadPart = LONGLONG(g_logText.size() - count);
        if (!SetFilePointerEx(h, p, nullptr, FILE_BEGIN) || !ReadFile(h, tail, count, &got, nullptr) || got != count) {
            CloseHandle(h);
            return false;
        }
        if (g_logText.compare(size_t(p.QuadPart), count, tail, count) != 0) { g_logText.clear(); g_logGen++; }
    }
    if (size.QuadPart > (LONGLONG)g_logText.size()) {
        LARGE_INTEGER p; p.QuadPart = (LONGLONG)g_logText.size();
        if (!SetFilePointerEx(h, p, nullptr, FILE_BEGIN)) { CloseHandle(h); return false; }
        char buf[65536]; DWORD got = 0;
        while (ReadFile(h, buf, sizeof buf, &got, nullptr) && got) g_logText.append(buf, got);
    }
    const bool complete = !fresh || (GetFileSizeEx(h, &size) && size.QuadPart == (LONGLONG)g_logText.size());
    CloseHandle(h);
    if (!complete) return false;
    fn(g_logText, g_logGen);
    return true;
}
// Read on from where the last call stopped (complete lines only); the parse state carries over.
static persave::Event ParseSave(const std::string& text, unsigned gen);
static project_draft::WriteCursor g_saveWrites;
struct SavePoll {
    persave::Event event;
    project_draft::WriteCursor through;
    std::vector<std::string> writes;
    bool read = false, complete = false;
};
static SiteInfo ReadSite(SavePoll* save = nullptr, bool fresh = false, project_draft::WriteCursor* startup = nullptr) {
    struct St { unsigned gen = ~0u; size_t pos = 0; SiteInfo si; int w = 0, hh = 0, cx = 0, cz = 0, nx = 0; double cell = 0;
                bool rect = false; long long seeds = 0; std::string src; };
    static St st;
    SiteInfo out;
    const bool read = WithLogText([&](const std::string& text, unsigned gen) {
    if (st.gen != gen) st = St{gen};
    SiteInfo& si = st.si; int& w = st.w; int& hh = st.hh; int& cx = st.cx; int& cz = st.cz; int& nx = st.nx; double& cell = st.cell;
    bool& rect = st.rect; long long& seeds = st.seeds; std::string& src = st.src;
    size_t pos = st.pos, e;
    while ((e = text.find('\n', pos)) != std::string::npos) {
        const size_t lineStart = pos;
        std::string l = text.substr(pos, e - pos); pos = e + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        size_t k;
        if ((k = l.find(" row(s) from ")) != std::string::npos && l.size() > k + 22 && l.compare(l.size() - 9, 9, "'s recipe") == 0) {
            src = l.substr(k + 13, l.size() - 9 - (k + 13));
        } else if ((k = l.find("site rect: the log's site_rect sets the map ")) != std::string::npos) {
            if (sscanf(l.c_str() + k + 44, "%d by %d cells from (%d, %d)", &w, &hh, &cx, &cz) == 4) rect = true;
        } else if ((k = l.find(" cellSize ")) != std::string::npos && l.find("nx ") != std::string::npos) {
            sscanf(l.c_str() + l.find("nx ") + 3, "%d", &nx); cell = atof(l.c_str() + k + 10);
        } else if ((k = l.find("seed cells of ")) != std::string::npos) {
            seeds = atoll(l.c_str() + k + 14);
        } else if ((k = l.find("site '")) != std::string::npos && l.find("' loaded in") != std::string::npos) {
            std::string nm = l.substr(k + 6, l.find("' loaded in") - k - 6);
            if (nm == "start") si = SiteInfo();              // back on the menu: no site
            else {
                si.name = nm; si.sourceAbs = src; si.source = RelSource(src, si.workshop);
                si.log = g_logTextFile; si.loadOffset = lineStart;
                if (cell > 0 && (rect || (nx > 0 && seeds > 0))) {
                    if (!rect) { w = nx; hh = int(seeds / nx); cx = cz = 0; }
                    si.rect = true; si.x0 = cx * cell; si.z0 = cz * cell; si.x1 = (cx + w) * cell; si.z1 = (cz + hh) * cell;
                } else si.rect = false;
            }
            rect = false; cell = 0; nx = 0; seeds = 0; src.clear();
        }
    }
    st.pos = pos; out = si;
    if (save) {
        save->event = ParseSave(text, gen);
        save->through = project_draft::WriteCursor(text, gen, pos);
        save->complete = pos == text.size();
        if (!fresh || save->complete) {
            auto& cursor = startup ? *startup : g_saveWrites;
            save->writes = cursor.Advance(text, save->through);
        }
    }
    }, fresh);
    if (save) save->read = read;
    return out;
}
// A count of "site '<name>' loaded" lines written to the game's log since the mod started (the menu is site 'start').
// The game can reuse the site's memory for the next map, so a new pointer alone misses "back to the menu, new game".
// One cursor across mode changes, including a line split across two reads.
// WithLogText holds g_logLk and supplies the same bytes used by ReadSite and ParseSave.
static bool g_logSticks = false, g_nativeSticks = false;
static unsigned SiteLoads() {
    static unsigned loads = 0, generation = 0;
    static size_t pos = 0;
    static std::string file;
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return loads;
    next = now + 500;
    session::Timer timer{session::costs.io};
    WithLogText([&](const std::string& text, unsigned gen) {
        if (g_logTextFile.empty()) return;
        const bool restarting = file.empty() || generation != gen;
        const bool replay = restarting && (file.empty() || file == g_logTextFile);
        if (restarting) {
            pos = 0;
            g_diagnostics.Reset();
            g_dump = {};
            g_logSticks = false;
            file = g_logTextFile;
            generation = gen;
        }
        size_t end;
        while ((end = text.find('\n', pos)) != std::string::npos) {
            const std::string_view line(text.data() + pos, end - pos);
            if (!restarting) g_dump.Line(file,line,GetCurrentProcessId(),now);
            if (line.find("site '") != std::string_view::npos && line.find("' loaded in") != std::string_view::npos) {
                if (!replay) ++loads;
                g_logSticks = false;
            } else g_logSticks = fpselect::BeltLine(line, g_logSticks);
            pos = end + 1;
        }
    });
    return loads;
}

// Read outside the lock so the game thread never waits for disk access.
static void PumpOnce() {
    const ULONGLONG now = GetTickCount64();
    std::string path;
    {
        std::lock_guard<std::mutex> lock(g_logLk);
        if (now < g_logNext) path = g_logPath;
    }
    if (path.empty()) {
        path = NewestLogScan();
        std::lock_guard<std::mutex> lock(g_logLk);
        if (!PumpUp()) return;
        g_logPath = path;
        g_logNext = now + 2000;
    }
    if (path.empty()) return;
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (!GetFileAttributesExW(W(path).c_str(), GetFileExInfoStandard, &fa)) return;
    LogStat st; st.path = path; st.size = (ULONGLONG(fa.nFileSizeHigh) << 32) | fa.nFileSizeLow; st.t = fa.ftLastWriteTime; st.ok = true;
    HANDLE h = CreateFileW(W(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size{}; GetFileSizeEx(h, &size);
    size_t from;
    {
        std::lock_guard<std::mutex> lock(g_logLk);
        const bool reset = path != g_logTextFile || size.QuadPart < (LONGLONG)g_logText.size();
        from = reset ? 0 : g_logText.size();
    }
    std::string chunk;
    if (size.QuadPart > (LONGLONG)from) {
        LARGE_INTEGER p; p.QuadPart = (LONGLONG)from; SetFilePointerEx(h, p, nullptr, FILE_BEGIN);
        char buf[65536]; DWORD got = 0;
        while (ReadFile(h, buf, sizeof buf, &got, nullptr) && got) chunk.append(buf, got);
    }
    CloseHandle(h);
    std::lock_guard<std::mutex> lock(g_logLk);
    if (!PumpUp() || path != g_logPath) return;
    const bool reset2 = path != g_logTextFile || size.QuadPart < (LONGLONG)g_logText.size();   // the game thread may have read meanwhile
    if ((reset2 ? 0 : g_logText.size()) != from) { return; }   // not what we read on from: the next round
    if (reset2) { g_logTextFile = path; g_logText.clear(); g_logGen++; }
    g_logText += chunk;
    g_logStat = st;
}
static DWORD WINAPI PumpThread(LPVOID v) {
    HMODULE self = (HMODULE)v;
    // runs while the setting is on and the game thread still pings (a hot reload or the menu lets it end: it holds the DLL loaded)
    while (g_asyncIo.load() && GetTickCount64() < g_pumpPing.load() + 3000) { try { PumpOnce(); } catch (...) {} Sleep(250); }
    g_pumpAlive = false;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
// the game thread, every frame: keep the pump alive while the setting is on
static void EnsurePump() {
    if (!g_asyncIo.load()) return;
    g_pumpPing = GetTickCount64();
    if (g_pumpAlive.exchange(true)) return;
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&PumpThread, &self);
    HANDLE th = self ? CreateThread(nullptr, 0, PumpThread, self, 0, nullptr) : nullptr;
    if (th) CloseHandle(th); else { g_pumpAlive = false; if (self) FreeLibrary(self); }   // no thread: the game thread reads the log, as before
}
// the save the game has open: the last "save: loaded ... from <path>" or "save: wrote <path> at" in the newest log
// (persave::LastSave), read on from where the last call stopped (complete lines only)
static persave::Event ParseSave(const std::string& text, unsigned gen) {
    static unsigned s_gen = ~0u; static size_t s_pos = 0; static persave::Event s_ev;
    if (gen != s_gen) { s_gen = gen; s_pos = 0; s_ev = persave::Event(); }
    const size_t end = text.rfind('\n');
    if (end != std::string::npos && end + 1 > s_pos) {
        s_ev = persave::LastSave(text.substr(s_pos, end + 1 - s_pos), s_ev);
        s_pos = end + 1;
    }
    auto ev = s_ev;
    if (ev.path.rfind("<home>", 0) == 0) { wchar_t up[MAX_PATH]; if (GetEnvironmentVariableW(L"USERPROFILE", up, MAX_PATH)) ev.path = U8(up) + ev.path.substr(6); }
    return ev;
}
static persave::Event LogSave() {
    persave::Event ev;
    WithLogText([&](const std::string& text, unsigned gen) { ev = ParseSave(text, gen); });
    return ev;
}
static std::string CurrentSave() { return LogSave().path; }

static std::string Slug(const std::string& s) { return persave::Slug(s); }
// The name per-map files are kept under: the map's folder ("flower_hill", "test_site"), unique on a PC, so two maps
// with the same display name do not share files; the display name when the log gives no map file. The stock maps'
// folders are their names' slugs, so files made before this rule are found as they were.
static std::string SiteKey(const SiteInfo& si) {
    // Workshop saves already use the site name. Adding a source to exports
    // must not move their existing original ground, projects or curve files.
    const auto folder = si.source.substr(0, si.source.find('/'));
    const auto& name = folder.empty() || si.workshop ? si.name : folder;
    const auto key = Slug(name);
    // "site" is the menu/unknown sentinel. A real load records its log even
    // at offset zero. Preserve every usable old key and never adopt the
    // ambiguous site_* files for a title that collapsed to the sentinel.
    if (key != "site" || name.empty() || (si.log.empty() && si.source.empty() && si.name == "site")) return key;
    // FNV-1a over the original bytes (or Workshop item) in ASCII lowercase.
    // A '~' cannot occur in an old slug. All 64 bits fit in 13 base-36 digits,
    // leaving room in a Windows path for the save name and temporary suffix.
    const auto& identity = si.workshop && !folder.empty() ? folder : name;
    uint64_t h = 14695981039346656037ull;
    for (char c : identity) h = (h ^ (unsigned char)persave::LowerAscii(c)) * 1099511628211ull;
    char out[15] = {'~', 's'};
    const auto end = std::to_chars(out + 2, out + sizeof out, h, 36);
    return std::string(out, end.ptr);
}
// FNV-1a 64 of a file's bytes as 16 hex digits ("" when it cannot be read). No cache and no shared state: a worker thread may call it.
static std::string FileHashRaw(const std::string& path) {
    if (path.empty()) return "";
    HANDLE h = CreateFileW(W(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    uint64_t v = 1469598103934665603ull; char buf[65536]; DWORD got = 0;
    while (ReadFile(h, buf, sizeof buf, &got, nullptr) && got) for (DWORD i = 0; i < got; i++) { v ^= (uint8_t)buf[i]; v *= 1099511628211ull; }
    CloseHandle(h);
    char b[20]; snprintf(b, sizeof b, "%016llx", (unsigned long long)v);
    return b;
}
// the same, cached by path, size and write time (the game thread only)
static std::string FileHash(const std::string& path) {
    struct C { std::string path, hash; ULONGLONG size = 0; FILETIME t{}; };
    static C c;
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (path.empty() || !GetFileAttributesExW(W(path).c_str(), GetFileExInfoStandard, &fa)) return "";
    const ULONGLONG size = (ULONGLONG(fa.nFileSizeHigh) << 32) | fa.nFileSizeLow;
    if (c.path == path && c.size == size && CompareFileTime(&c.t, &fa.ftLastWriteTime) == 0) return c.hash;
    const std::string hash = FileHashRaw(path);
    if (hash.empty()) return "";
    c = C{path, hash, size, fa.ftLastWriteTime};
    return c.hash;
}
static std::string Stamp() {
    SYSTEMTIME t; GetLocalTime(&t); char b[32];
    snprintf(b, sizeof b, "%04d%02d%02d-%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return b;
}
static bool MakeDir(const std::string& d) {
    int r = SHCreateDirectoryExW(nullptr, W(d).c_str(), nullptr);
    return r == ERROR_SUCCESS || r == ERROR_ALREADY_EXISTS || r == ERROR_FILE_EXISTS;
}

// ------------------------------------------------------------------ file writers (worker thread for grids)
struct Grid {
    std::string dir, name, site, cmd;
    double e0, n0;
    std::vector<double> xs, zs;
    std::vector<float> y;                // z-major (row j = zs[j]), NaN = no ground
    bool standard = false;               // snapshot for the worker completion notice
};
static void PngWrite(const std::string& path, int w, int h, const std::vector<uint8_t>& gray) {
    // 8-bit greyscale PNG with stored (uncompressed) deflate blocks: no zlib needed
    auto crc = [](const uint8_t* p, size_t n, uint32_t c = 0xFFFFFFFFu) {
        static const std::array<uint32_t, 256> t = [] {         // thread-safe once-only init
            std::array<uint32_t, 256> r{};
            for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1; r[i] = v; }
            return r;
        }();
        for (size_t i = 0; i < n; i++) c = t[(c ^ p[i]) & 0xFF] ^ (c >> 8);
        return c;
    };
    std::vector<uint8_t> raw; raw.reserve(size_t(h) * (w + 1));
    for (int j = 0; j < h; j++) { raw.push_back(0); raw.insert(raw.end(), gray.begin() + size_t(j) * w, gray.begin() + size_t(j + 1) * w); }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t i = 0; i < raw.size() || i == 0; i += 65535) {
        size_t n = std::min<size_t>(65535, raw.size() - i);
        bool last = i + n >= raw.size();
        z.push_back(last ? 1 : 0); z.push_back(uint8_t(n)); z.push_back(uint8_t(n >> 8)); z.push_back(uint8_t(~n)); z.push_back(uint8_t(~n >> 8));
        z.insert(z.end(), raw.begin() + i, raw.begin() + i + n);
        if (last) break;
    }
    uint32_t ad = (b << 16) | a; for (int s = 24; s >= 0; s -= 8) z.push_back(uint8_t(ad >> s));
    FILE* f = stake::Open(path, "wb"); if (!f) return;
    auto be = [&](uint32_t v) { uint8_t q[4] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)}; fwrite(q, 1, 4, f); };
    auto chunk = [&](const char* type, const std::vector<uint8_t>& d) {
        be(uint32_t(d.size())); std::vector<uint8_t> td(type, type + 4); td.insert(td.end(), d.begin(), d.end());
        fwrite(td.data(), 1, td.size(), f); be(crc(td.data(), td.size()) ^ 0xFFFFFFFFu);
    };
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A}; fwrite(sig, 1, 8, f);
    std::vector<uint8_t> hdr = {uint8_t(w >> 24), uint8_t(w >> 16), uint8_t(w >> 8), uint8_t(w), uint8_t(h >> 24), uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), 8, 0, 0, 0, 0};
    chunk("IHDR", hdr); chunk("IDAT", z); chunk("IEND", {});
    fclose(f);
}
static void WriteGrid(Grid g) {
    const size_t nx = g.xs.size(), nz = g.zs.size();
    const std::string base = g.dir + "\\" + g.name;
    float lo = 1e30f, hi = -1e30f; size_t miss = 0;
    bool bad = false;                                        // a file that did not open or write (disk full?)
    auto done = [&](FILE* f) { if (ferror(f)) bad = true; if (fclose(f) != 0) bad = true; };
    for (float v : g.y) { if (std::isnan(v)) { miss++; continue; } lo = std::min(lo, v); hi = std::max(hi, v); }
    const std::string info = g.name.size() > 16 && g.name.compare(g.name.size() - 16, 16, "_original_ground") == 0
        ? base + ".run_info.txt" : g.dir + "\\run_info.txt";        // beside an export: keep its run_info.txt
    if (FILE* f = stake::Open(info, "w")) {
        fprintf(f, "command  %s\nsite     %s\nwhen     %s\norigin   E0 %g  N0 %g   (easting = x + E0, northing = -z + N0)\n"
                   "grid     x %g..%g, z %g..%g at %g m: %zu x %zu = %zu points\nmissing  %zu\nwritten  by the survey_design mod in game\n",
                g.cmd.c_str(), g.site.c_str(), Stamp().c_str(), g.e0, g.n0, g.xs.front(), g.xs.back(), g.zs.front(), g.zs.back(),
                g.xs.size() > 1 ? g.xs[1] - g.xs[0] : 0.0, nx, nz, nx * nz, miss);
        done(f);
    }
    if (FILE* a = stake::Open((base + ".game.csv"), "w")) {
        FILE* p = stake::Open((base + ".csv"), "w");
        fprintf(a, "x,z,y,desc\n");
        size_t k = 0;
        for (size_t j = 0; j < nz; j++) for (size_t i = 0; i < nx; i++, k++) {
            float y = g.y[k];
            if (std::isnan(y)) { fprintf(a, "%.3f,%.3f,,EG\n", g.xs[i], g.zs[j]); continue; }
            fprintf(a, "%.3f,%.3f,%.3f,EG\n", g.xs[i], g.zs[j], y);
            if (p) fprintf(p, "%zu,%.3f,%.3f,%.3f,EG\n", k + 1, -g.zs[j] + g.n0, g.xs[i] + g.e0, y);
        }
        if (p) done(p); else bad = true;
        done(a);
    }
    const double s = nx > 1 ? g.xs[1] - g.xs[0] : 1;
    if (FILE* f = stake::Open((base + ".asc"), "w")) {          // rows north to south = z ascending
        fprintf(f, "ncols %zu\nnrows %zu\nxllcorner %.3f\nyllcorner %.3f\ncellsize %g\nNODATA_value -9999\n",
                nx, nz, g.xs.front() + g.e0 - s / 2, -g.zs.back() + g.n0 - s / 2, s);
        for (size_t j = 0; j < nz; j++) {
            for (size_t i = 0; i < nx; i++) { float y = g.y[j * nx + i]; fprintf(f, i ? " %.3f" : "%.3f", std::isnan(y) ? -9999.0f : y); }
            fputc('\n', f);
        }
        done(f);
    }
    if (FILE* f = stake::Open((base + ".xml"), "w")) {          // LandXML 1.2 TIN, two triangles a cell
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<LandXML xmlns=\"http://www.landxml.org/schema/LandXML-1.2\" version=\"1.2\" "
                   "date=\"%04d-%02d-%02d\" time=\"%02d:%02d:%02d\">\n  <Units><Metric areaUnit=\"squareMeter\" linearUnit=\"meter\" volumeUnit=\"cubicMeter\" "
                   "temperatureUnit=\"celsius\" pressureUnit=\"milliBars\" angularUnit=\"decimal degrees\" directionUnit=\"decimal degrees\"/></Units>\n"
                   "  <Application name=\"survey_design mod\" desc=\"Dirt Town ground survey\" version=\"1\"/>\n  <Surfaces>\n"
                   "    <Surface name=\"EG_%s\" desc=\"Dirt Town existing ground, %g m grid\">\n      <Definition surfType=\"TIN\" elevMin=\"%.3f\" elevMax=\"%.3f\">\n        <Pnts>\n",
                t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, g.name.c_str(), s, lo, hi);
        for (size_t j = 0, k = 0; j < nz; j++) for (size_t i = 0; i < nx; i++, k++)
            if (!std::isnan(g.y[k])) fprintf(f, "          <P id=\"%zu\">%.3f %.3f %.3f</P>\n", k + 1, -g.zs[j] + g.n0, g.xs[i] + g.e0, g.y[k]);
        fprintf(f, "        </Pnts>\n        <Faces>\n");
        for (size_t j = 0; j + 1 < nz; j++) for (size_t i = 0; i + 1 < nx; i++) {
            size_t a = j * nx + i, b = a + 1, c = a + nx, d = c + 1;
            const size_t tri[2][3] = {{a, c, d}, {a, d, b}};   // counter-clockwise in plan (E, N)
            for (auto& q : tri)
                if (!std::isnan(g.y[q[0]]) && !std::isnan(g.y[q[1]]) && !std::isnan(g.y[q[2]]))
                    fprintf(f, "          <F>%zu %zu %zu</F>\n", q[0] + 1, q[1] + 1, q[2] + 1);
        }
        fprintf(f, "        </Faces>\n      </Definition>\n    </Surface>\n  </Surfaces>\n</LandXML>\n");
        done(f);
    }
    {   // shaded picture, north up: grey by height, light from the north-west
        std::vector<uint8_t> px(nx * nz);
        float span = hi - lo > 0 ? hi - lo : 1;
        auto at = [&](size_t i, size_t j) { float v = g.y[j * nx + i]; return std::isnan(v) ? lo : v; };
        for (size_t j = 0; j < nz; j++) for (size_t i = 0; i < nx; i++) {
            if (std::isnan(g.y[j * nx + i])) { px[j * nx + i] = 0; continue; }
            float dx = (at(std::min(i + 1, nx - 1), j) - at(i ? i - 1 : 0, j)) / float(2 * s);
            float dz = (at(i, std::min(j + 1, nz - 1)) - at(i, j ? j - 1 : 0)) / float(2 * s);
            float shade = std::clamp(0.5f - (dx * 0.7f - dz * 0.7f) * 0.8f, 0.0f, 1.0f);
            float v = 0.35f + 0.45f * (at(i, j) - lo) / span + 0.4f * (shade - 0.5f);
            px[j * nx + i] = uint8_t(std::clamp(v * 255.0f, 0.0f, 255.0f));
        }
        PngWrite(base + ".png", int(nx), int(nz), px);
    }
    if (bad) SayLater("Survey: writing %s failed (disk full, or the folder is read-only?)", base.c_str());
    else SayLater("Survey written: %zu points, elev %.2f to %.2f %s -> %s", nx * nz - miss,
                  g.standard ? lo / readout::metresPerFoot : lo, g.standard ? hi / readout::metresPerFoot : hi,
                  g.standard ? "ft" : "m", g.name.c_str());
    AcquireSRWLockExclusive(&g_lk); g_hud.writing = false; ReleaseSRWLockExclusive(&g_lk);
}

// ------------------------------------------------------------------ update: position, heading, keys, the survey job
static uintptr_t g_site = 0; static ULONGLONG g_siteSince = 0;   // when this site was loaded
static double g_anchorX = 0, g_anchorZ = 0; static bool g_anchor = false;
static eg::Job g_eg; static std::string g_egFile; static bool g_egOn = false, g_egLoaded = false;   // the original ground
static bool g_egLoading = false;                              // async save io: the snapshot is being read (no snapshot yet)
static unsigned g_egRev = 0;                                // bumped when LoadEg swaps the grid in (the HUD caches its coverage)
static bool OriginalGround(float x, float z, float* y);
static bool EgToSurvey(const std::string& dir, const std::string& name, Grid* out);
static void WriteAsync(Grid g);
static ULONGLONG g_nextSettings = 0; static int g_corner = 0;
static bool g_worldSideSlopes = true;
static bool g_minimapLines = true;
static bool g_fromSticks = false, g_live = false; static uint64_t g_liveSig = 0;
static ULONGLONG g_stickSearchAt = 0;                      // last completed search
static uintptr_t g_stickSearchNext = 0, g_stickSearchBase = 0;
static bool g_stickSearchEmpty = false;
static uintptr_t g_areas = 0;                               // the game's 8 stick areas (see LiveSticks)
static bool g_independent = false, g_projectLoaded = false;
static mapview::SourceChoice g_sourceClick = mapview::SourceChoice::None;
static int g_confirmProjectBake = -1;
static bool g_restorePoints = false; // consumed once, when it is safe to switch after save identification
static independent::Editor g_editor;
static std::string g_projectPath;
static std::string g_projectBytes; // exact bytes last opened or committed, including older project formats
static unsigned g_projectVersion = 0;
static std::shared_ptr<const trial::Run> g_trial;  // main thread, retained with tracking off
// The Ctrl+F1 test road replaces the design. A run armed on a real road or pad only follows it.
static bool ZeroTrial() { return g_trial && !g_trial->project && !g_independent; }
static stake::Design g_design; static std::string g_designPath; static FILETIME g_designTime = {};
#include "crew_points_view.h"
static constexpr size_t kNoStake = SIZE_MAX;
static size_t g_stake = kNoStake;
#ifdef SURVEY_CREW_LAB
namespace crewlab {
    static bool open = false;
    static void Observe(const std::vector<stake::Stick> (&groups)[8], unsigned roads, uint64_t hash);
}
#endif
namespace coop {
    static bool viewing = false;
    static double cell = vol::Params{}.cell, density = vol::Params{}.density;
    static const eg::Grid* SharedGround();
    static uint64_t QuantityKey();
    struct Frame {
        std::shared_ptr<design_sync::Snapshot> applied;
        bool publish = false, verify = false;
        void Live(const std::vector<stake::Stick> (&groups)[8], unsigned roads, uint64_t hash);
        void Ready();
        ~Frame();
    };
}
static bool g_curves = true; static double g_curveSpacing = 5, g_curveR = 15;   // road alignments (settings)
static std::vector<align::Alignment> g_align;              // every road with a bend or a tie-in, rebuilt each frame
static std::map<uint64_t, double> g_radius;                 // a bend's chosen radius, by (colour, stick id)
static std::map<uint64_t, double> g_gradeM; // manual full transition length by road stick
static std::map<uint64_t, double> g_gradeRadiusM; // alternative vertical radius, metres
static std::map<uint64_t, double> g_bankE;                  // a bend's chosen bank in %, keyed the same way
static loop::Set g_loops;                                   // loop roads (loop.h): which colours, each one's stick order; per save
static roadpath::Set g_roadPaths;                           // Issue #30: multi-chain road pathing, auto-snap off, T-junction anchors; per save
static ULONGLONG g_pruneAt = 0;                               // a save's radii loaded: drop keys for ids it never had, from then
// banked curves (bank.h): the default bank (%), runoff (m) and its share on the tangent; road width for drawings
static double g_bankPct = 0, g_bankRunoff = 20, g_bankTan = 1, g_roadWidth = 6;
static bank::RoadWidths g_roadWidths;
static double ElementWidth(int area) {
    const auto* peer = crewpoints::PeerOf(area);
    return peer ? peer->data.settings.width : g_roadWidth;
}
static double SegmentWidth(int area, uint32_t a, uint32_t b, double fallback) {
    if (g_independent) return bank::LegWidth(ShownProject().widths,area,a,b,fallback);
    return bank::LegWidth(g_roadWidths, area, a, b, fallback);
}
// left and right of travel from a to b
static bank::Width SegmentSides(int area, uint32_t a, uint32_t b, double fallback) {
    return bank::LegSides(g_independent ? ShownProject().widths : g_roadWidths, area, a, b, fallback);
}
// this leg has a width of its own, or with a == b the road has
static bool OwnWidth(int area, uint32_t a, uint32_t b) {
    return (g_independent ? ShownProject().widths : g_roadWidths).count(bank::RoadWidthKey(area, a, b)) > 0;
}
static double DefaultWidth(const stake::Feature& road) {
    return g_independent ? bank::LegWidth(ShownProject().widths,road.area,0,0,ElementWidth(road.area)) : bank::RoadDefaultWidth(g_roadWidths, road, g_roadWidth);
}
static bool RemapRoadWidths(int area, uint32_t oldId, uint32_t newId) {
    if (oldId == newId) return false;
    bool changed = false;
    for (auto it = g_roadWidths.begin(); it != g_roadWidths.end();) {
        const auto [colour, a, b] = it->first;
        if (colour != area || (a != oldId && b != oldId)) { ++it; continue; }
        auto saved = g_roadWidths.extract(it++);
        const uint32_t from = a == oldId ? newId : a, to = b == oldId ? newId : b;
        saved.key() = bank::RoadWidthKey(area, from, to);
        saved.mapped() = bank::Oriented(saved.mapped(), from, to);  // the new ID can sort the other way round
        g_roadWidths.insert(std::move(saved));
        changed = true;
    }
    return changed;
}
static bool g_bankAutoTrans = true;
// a design speed (km/h, 0 = off) gives every bend the player has not set its own bank (bank.h AutoPct), at most
// g_eMax %; "bank runoff m" 0 = each curve's runoff from the relative gradient (bank.h AutoRunoff)
static double g_speed = 0, g_eMax = 8;
static double g_gradeRadius = 30, g_gradeLength = 6;
static bank::GradeOverride GradeOverrides(const align::Alignment& al);
static turn::Vehicle g_vehicle = turn::kPreset[0]; static turn::Grades g_grades;   // design vehicle, grade bands (turn.h)
// the map's vehicle choice (saved with SetSetting too); "" = the setting's. A change to the setting itself (the ini
// edited, or the write landing) drops it, so the ini still decides.
static std::string g_vehicleIni, g_vehiclePick;
static std::string g_vehicleKey, g_vehicleName, g_vehicleNotice;   // the choice in use, its name, and why a saved one is not
static rig::Library g_rigs;                              // stock vehicles and the mods this player has loaded
static void ScanVehicles(bool current, bool quiet = false);
static void MakeVehicle() {
    const std::string ini = SettingStr("design vehicle");
    if (ini != g_vehicleIni) { g_vehicleIni = ini; g_vehiclePick.clear(); }
    const std::string choice = turn::Trim(g_vehiclePick.empty() ? ini : g_vehiclePick);
    // A saved mod vehicle needs the list. The scan calls back here once it is ready.
    if (rig::ModKey(choice) && g_site && !g_rigs.scanned) { ScanVehicles(false, true); return; }
    const std::string why = g_rigs.scanned ? rig::Missing(g_rigs, choice) : std::string();
    const auto* mod = rig::ModKey(choice) ? rig::FindKey(g_rigs, choice) : nullptr;
    if (mod && rig::Drives(*mod)) {
        // Measured sizes stand as they are. The player's own sizes belong to the stock presets.
        g_vehicle = rig::Footprint(*mod);
        g_vehicleKey = rig::Key(*mod);
        g_vehicleName = rig::ShortName(mod->name);
        g_vehicle.name = g_vehicleName.c_str();
    } else {
        g_vehicle = turn::Make(choice, SettingNum("vehicle wheelbase m", 0), SettingNum("vehicle width m", 0),
                               SettingNum("vehicle length m", 0), SettingNum("vehicle steer deg", 0));
        g_vehicleKey = g_vehicle.name;
    }
    // The setting stays, so the vehicle is back once its mod is.
    const std::string notice = why.empty() ? why : why + " Using the " + g_vehicle.name + ".";
    if (notice != g_vehicleNotice) {
        g_vehicleNotice = notice;
        if (!notice.empty()) Say("Design vehicle: %s", notice.c_str());
    }
}
static bool PickVehicle(const std::string& key) {
    const bool saved = ml->SetSetting && ml->SetSetting(MOD, "design vehicle", key.c_str()) == 1;
    g_vehiclePick = key;
    MakeVehicle();
    return saved;
}
static std::vector<bank::Surface> g_bank;                  // one per g_align entry (same order), rebuilt with it
static bank::Width BendWidth(size_t feature, const stake::P& point) {
    for (size_t i = 0; i < g_bank.size(); ++i) {
        const auto& surface = g_bank[i];
        if (surface.feature != feature) continue;
        for (const auto& curve : surface.cv) {
            const auto& bend = g_align[i].bends[curve.bend];
            if (point.id ? bend.pi.id == point.id : bend.n == point.n)
                return bank::SidesAt(surface, (curve.sPC + curve.sPT) * 0.5, ElementWidth(surface.area));
        }
        break;
    }
    return feature < g_design.f.size() ? ElementWidth(g_design.f[feature].area) : g_roadWidth;
}
// a bend's key: the colour (or, for a design file, the feature) and the stick's id (or its place in the file, 1..;
// not n, which runs along the road and would move a saved radius to another stick)
static uint64_t BendKey(int area, size_t fi, const stake::P& q) {
    uint64_t hi = area >= 0 ? uint64_t(area) + 1 : uint64_t(1000 + fi);
    return (hi << 32) | (q.id ? q.id : uint32_t(q.idx >= 0 ? q.idx + 1 : q.n));
}
// a bend's radius when not the default: the one chosen here, else a share file's (design file); 0 = the default
static double ChosenR(int area, size_t fi, const stake::P& q) { if (g_independent) return q.r; auto it = g_radius.find(BendKey(area, fi, q)); return it != g_radius.end() ? it->second : q.r; }
// a bend's bank in % when the player set it (here, or a share file's for a design file); -1 = not set
static double ChosenBank(int area, size_t fi, const stake::P& q) { if (g_independent) return q.b; auto it = g_bankE.find(BendKey(area, fi, q)); return it != g_bankE.end() ? it->second : q.b; }
// a bend's bank in %: the player's (Ctrl+Num9 / Ctrl+Num3: "set"), else from the design speed and its radius R
// ("auto"), else the "bank angle deg" setting ("default"). how (may be null): 0 default, 1 auto, 2 set
enum { kBankDefault = 0, kBankAuto = 1, kBankSet = 2 };
static double BendBank(int area, size_t fi, const stake::P& q, double R, int* how = nullptr) {
    auto it = g_bankE.find(BendKey(area, fi, q));
    if (!g_independent && it != g_bankE.end()) { if (how) *how = kBankSet; return it->second; }
    if (q.b >= 0) { if (how) *how = kBankSet; return q.b; }  // a share file's (design file)
    const auto* peer = g_independent ? crewpoints::PeerOf(area) : nullptr;
    const double speed = peer ? peer->data.settings.speed : g_speed;
    if (speed > 0) { if (how) *how = kBankAuto; return bank::AutoPct(speed, R, peer ? peer->data.settings.maxBank : g_eMax); }
    if (how) *how = kBankDefault;
    return peer ? peer->data.settings.bankPct : g_bankPct;
}
// Forks and junctions: a road whose first (or last) stick sits on another road (within 1 m of its straight legs)
// leaves (or joins) that road on a tangent. The other road's direction there is the way that turns least into this
// road; its grade along that way and how far it runs (back from the tie for a start, on from it for an end) go in.
static std::vector<stake::P> RoadOrder(const stake::Feature& ft) {
    return ft.pts;                                            // live roads are in the game's link order already
}
static align::Tie FindTie(size_t self, const stake::P& at, double hx, double hz, bool start,
                          const std::vector<align::Alignment>& base, std::string* warn) {
    align::Tie best; double bestD = 1.0;
    for (size_t j = 0; j < g_design.f.size(); j++) {
        const auto& o = g_design.f[j];
        if (j == self || o.pad || o.pts.size() < 2) continue;
        auto p = RoadOrder(o);
        if (o.closed && p.size() > 2) p.push_back(p.front());  // a loop: its closing leg too
        std::vector<double> run(p.size(), 0.0);                // distance along the other road to each stick
        for (size_t k = 1; k < p.size(); k++) run[k] = run[k - 1] + std::hypot(p[k].x - p[k - 1].x, p[k].z - p[k - 1].z);
        for (size_t k = 0; k + 1 < p.size(); k++) {
            double ex = p[k + 1].x - p[k].x, ez = p[k + 1].z - p[k].z, L = std::hypot(ex, ez);
            if (L < 0.05) continue;
            double t = std::clamp(((at.x - p[k].x) * ex + (at.z - p[k].z) * ez) / (L * L), 0.0, 1.0);
            double d = std::hypot(p[k].x + ex * t - at.x, p[k].z + ez * t - at.z);
            if (d >= bestD) continue;
            double ux = ex / L, uz = ez / L, g = (p[k + 1].y - p[k].y) / L, s = run[k] + L * t;
            // a start leaves the other road going the way of this road's first leg; an end arrives with its last
            bool fwd = (ux * hx + uz * hz) >= 0;
            align::Tie tie; tie.on = true; tie.to = o.name;
            tie.dx = fwd ? ux : -ux; tie.dz = fwd ? uz : -uz; tie.grade = fwd ? g : -g;
            // room for the curve: along the other road behind the tie (start) or ahead of it (end)
            tie.avail = (start == fwd) ? s : run.back() - s;
            if (tie.avail < 0.5) continue;                     // the very end of the other road: nothing to bend from
            // not at the other road's bend or inside its curve: its straight legs are not its direction there
            const char tg = o.name.empty() ? '?' : o.name[0];
            bool inCurve = false; char why[160] = "";
            for (auto& a : base) if (a.feature == j) for (auto& b : a.bends) {
                const double zone = (b.st == align::Ok || b.st == align::Reduced) ? b.T + 0.5 : 1.0;
                if (std::hypot(at.x - b.pi.x, at.z - b.pi.z) < zone) {
                    inCurve = true;
                    snprintf(why, sizeof why, "Joins %s at its bend %c%d: move the junction onto a straight part (%.0f %s or more from %c%d)",
                             o.name.c_str(), tg, b.n, readout::Length(zone), readout::Unit(), tg, b.n);
                }
            }
            for (size_t k = 1; k + 1 < p.size() && !inCurve; k++)   // a bend with no alignment built (curves off)
                if (std::hypot(at.x - p[k].x, at.z - p[k].z) < 1.0) {
                    inCurve = true;
                    snprintf(why, sizeof why, "Joins %s at its stick %c%d: move the junction onto a straight part", o.name.c_str(), tg, p[k].n);
                }
            if (inCurve) { if (warn) *warn = why; bestD = d; best = align::Tie(); continue; }
            best = tie; bestD = d; if (warn) warn->clear();
        }
    }
    return best;
}
static void SaveLoops(const std::string& scratch = {});
static void SaveRoadPaths(const std::string& scratch = {});
static bool FindAnchorInDesign(int area, size_t self, uint32_t anchorId, size_t* fiOut, size_t* piOut) {
    if (!anchorId) return false;
    for (size_t j = 0; j < g_design.f.size(); j++) {
        if (j == self) continue;
        const auto& o = g_design.f[j];
        if (o.area != area || o.pad || o.unlinked) continue;
        for (size_t k = 0; k < o.pts.size(); k++) if (o.pts[k].id == anchorId) {
            if (fiOut) *fiOut = j;
            if (piOut) *piOut = k;
            return true;
        }
    }
    return false;
}
static align::Tie AnchorTie(size_t self, int area, uint32_t anchorId, const stake::P& adj, bool start, stake::P* anchorOut) {
    size_t fi = 0, k = 0;
    if (!FindAnchorInDesign(area, self, anchorId, &fi, &k)) return align::Tie();
    const auto& o = g_design.f[fi];
    const auto& ap = o.pts[k];
    if (anchorOut) { *anchorOut = ap; anchorOut->n = 0; anchorOut->id = 0; anchorOut->idx = -1; }
    if (o.pts.size() < 2) return align::Tie();
    const double hx = start ? (adj.x - ap.x) : (ap.x - adj.x);
    const double hz = start ? (adj.z - ap.z) : (ap.z - adj.z);
    // Pick the trunk leg adjacent to stick k that turns least into the branch.
    align::Tie best; double bestDot = -2.0;
    auto tryLeg = [&](size_t a, size_t b) {
        const auto& pa = o.pts[a]; const auto& pb = o.pts[b];
        const double ex = pb.x - pa.x, ez = pb.z - pa.z, L = std::hypot(ex, ez);
        if (L < 0.05) return;
        const double ux = ex / L, uz = ez / L, g = (pb.y - pa.y) / L;
        const double hl = std::hypot(hx, hz);
        const double dot = hl > 1e-6 ? (ux * hx + uz * hz) / hl : 1.0;
        if (dot > bestDot) {
            bestDot = dot;
            best.on = true; best.to = o.name;
            best.dx = ux; best.dz = uz; best.grade = g;
            best.avail = L;
        }
    };
    const size_t m = o.pts.size();
    if (k > 0) tryLeg(k - 1, k);
    else if (o.closed && m >= 3) tryLeg(m - 1, 0);
    if (k + 1 < m) tryLeg(k + 1, k);
    else if (o.closed && m >= 3) tryLeg(0, m - 1);
    // Flip direction for end tie (arriving at anchor) vs start tie (leaving anchor).
    if (best.on && !start) { best.dx = -best.dx; best.dz = -best.dz; best.grade = -best.grade; }
    return best;
}
static independent::RoadSettings ProjectSettings() {
    return {g_roadWidth,g_curveR,g_bankPct,g_curveSpacing,g_bankRunoff,g_bankTan,g_speed,g_eMax,
            g_gradeRadius,g_gradeLength,g_bankAutoTrans};
}
static independent::RoadSettings ElementSettings(int area) {
    const auto* peer = crewpoints::PeerOf(area);
    return peer ? peer->data.settings : ProjectSettings();
}
// The same elements and order as g_editor.project, which every edit expects.
static stake::Design OwnDesign() { return crewpoints::merged ? independent::Design(g_editor.project) : g_design; }
static stake::Design ShownDesign() {
    return independent::Design(ShownProject(),[](int area) {
        const auto* peer = crewpoints::PeerOf(area);
        return peer ? peer->data.trim : stake::g_padMaxEdge;
    });
}
// A stake road as a banked surface: every bend its own bank (Ctrl+Num9 / Ctrl+Num3), else from the design speed,
// else the "bank angle deg" setting; when bank auto transition is on, smoothly ramp from flat road into the bank
// using at least AutoRunoff (or g_bankRunoff if larger); when off, bank starts abruptly at the PC.
static bank::Surface StakeRoadSurface(const align::Alignment& al) {
    const int area = al.area; const size_t fi = al.feature;
    const double defaultWidth = DefaultWidth(g_design.f[fi]);
    std::vector<bank::Width> widths;
    const auto& pts = al.pts;
    for (size_t i = 0; i + 1 < pts.size(); ++i)
        widths.push_back(SegmentSides(area, pts[i].id, pts[i + 1].id, defaultWidth));
    if (widths.size() > 1 && al.closed)
        widths.front() = widths.back() = SegmentSides(area, pts[pts.size() - 2].id, pts[1].id, defaultWidth);  // last point to first
    else if (widths.size() > 1) {
        if (!pts.front().id) widths.front() = widths[1];
        if (!pts.back().id) widths.back() = widths[widths.size() - 2];
    }
    auto autoRunoff = [&](const bank::Curve& c) {
        if (!g_bankAutoTrans) return 0.0;
        const double width = c.bend + 1 < widths.size() ? std::max(widths[c.bend].Reach(), widths[c.bend + 1].Reach()) : g_roadWidth;
        return std::max(g_bankRunoff, bank::AutoRunoff(width, c.e, g_speed));
    };
    if (std::all_of(widths.begin(), widths.end(), [](const auto& width) { return width == g_roadWidth; })) widths.clear();
    auto road = bank::Make(al, [area, fi](const align::Bend& b) { return BendBank(area, fi, b.pi, b.R); },
                           g_bankAutoTrans ? g_bankRunoff : 0.0, g_bankTan, autoRunoff, widths);
    bank::SmoothGrades(road, g_gradeRadius, g_gradeLength, GradeOverrides(al));
    return road;
}
static void BuildAlignments() {
    if (ZeroTrial()) {
        g_align = {trial::Alignment(g_design.f.front())};
        g_bank = {g_trial->road};
        return;
    }
    if (!g_independent && !g_pruneAt && !coop::viewing) {   // only maintain local paths outside a host overlay
        bool changed = false;
        for (auto& ft : g_design.f) {
            if (!ft.closed || ft.area < 0 || ft.area > 7 || !g_loops.on[ft.area]) continue;
            std::vector<uint32_t> ids; for (auto& q : ft.pts) ids.push_back(q.id);
            changed |= loop::Sync(g_loops, ft.area, ids, g_pruneAt != 0);
        }
        if (changed) SaveLoops();
        bool rpChanged = false;
        for (int a = 0; a < 8; a++) {
            if (!g_roadPaths.col[a].manual) continue;
            std::vector<roadpath::Pt> pts;
            roadpath::Resolved res;
            for (const auto& ft : g_design.f) {
                if (ft.area != a || ft.pad) continue;
                if (ft.unlinked) {
                    for (const auto& q : ft.pts) { res.unlinked.push_back(pts.size()); pts.push_back({q.x, q.z, q.id}); }
                } else {
                    roadpath::ResolvedChain rc;
                    rc.closed = ft.closed; rc.tieStartId = ft.tieStartId; rc.tieEndId = ft.tieEndId;
                    rc.capStart = ft.capStart; rc.capEnd = ft.capEnd;
                    for (const auto& q : ft.pts) { rc.indices.push_back(pts.size()); pts.push_back({q.x, q.z, q.id}); }
                    if (!rc.indices.empty()) res.chains.push_back(std::move(rc));
                }
            }
            if (!pts.empty()) rpChanged |= roadpath::Sync(g_roadPaths, a, pts, res, g_pruneAt != 0);
        }
        if (rpChanged) SaveRoadPaths();
    }
    g_align.clear(); g_bank.clear();
    if (!g_curves) {
        // Keep project widths, crowns and leg crossfall on straight segments even without bend fitting.
        if (g_independent && (crewpoints::merged || !g_editor.project.widths.empty() ||
            std::any_of(g_design.f.begin(),g_design.f.end(),[](const auto& road){return road.crown>0 || !road.falls.empty() || road.rough;}))) {
            for (size_t i=0; i<g_design.f.size(); ++i) {
                const auto& f = g_design.f[i];
                if (f.pad || f.pts.size()<2) continue;
                auto a = independent::RoadAlignment(f,i,ElementSettings(f.area));
                for (auto& b : a.bends) { b.st = align::Straight; b.R = b.T = b.L = 0; }
                a.rings.clear(); a.warn.clear(); a.path = a.pts;
                g_bank.push_back(independent::RoadSurface(a,ElementSettings(f.area),ShownProject().widths));
                g_align.push_back(std::move(a));
            }
        }
        return;
    }
    auto radiusFor = [](int area, size_t i) {
        return [area, i](const stake::P& q) { const double r = ChosenR(area, i, q); return r > 0 ? r : g_curveR; };
    };
    // first every road on its own (to know where each one's curves are), then with its tie-ins
    std::vector<align::Alignment> base;
    for (size_t i = 0; i < g_design.f.size(); i++) {
        const auto& ft = g_design.f[i];
        if (!g_independent && !ft.pad && !ft.unlinked && ft.pts.size() >= 3) base.push_back(align::Build(ft, i, radiusFor(ft.area, i), g_curveSpacing));
    }
    for (size_t i = 0; i < g_design.f.size(); i++) {
        const auto& ft = g_design.f[i];
        if (ft.pad || ft.unlinked) continue;
        if (g_independent) {
            // The authored order is authoritative. Coincidence with a different
            // feature never requests an implicit tangent or a grade tie.
            if (ft.pts.size() < 2) continue;
            align::Tie start, end;
            for (const auto& link : ShownProject().forks) {
                independent::ForkRef r;
                if (independent::ResolveFork(ShownProject(),link,r) && i == r.branch)
                    (r.atEnd ? end : start) = r.tangent;
            }
            g_align.push_back(independent::RoadAlignment(ft,i,ElementSettings(ft.area),start,end));
            continue;
        }
        if (ft.closed) {
            if (ft.pts.size() >= 3) g_align.push_back(align::Build(ft, i, radiusFor(ft.area, i), g_curveSpacing));
            continue;
        }
        stake::Feature alignedFt = ft;
        align::Tie ts, te; std::string ws, we;
        bool hasAnchorS = false, hasAnchorE = false;
        if (ft.tieStartId && !ft.pts.empty()) {
            stake::P ap{};
            ts = AnchorTie(i, ft.area, ft.tieStartId, ft.pts.front(), true, &ap);
            if (ap.x != 0 || ap.z != 0 || ap.y != 0 || ts.on) {
                alignedFt.pts.insert(alignedFt.pts.begin(), ap);
                hasAnchorS = true;
            }
        }
        if (ft.tieEndId && !ft.pts.empty()) {
            stake::P ap{};
            te = AnchorTie(i, ft.area, ft.tieEndId, ft.pts.back(), false, &ap);
            if (ap.x != 0 || ap.z != 0 || ap.y != 0 || te.on) {
                alignedFt.pts.push_back(ap);
                hasAnchorE = true;
            }
        }
        const auto& p = alignedFt.pts;
        size_t m = p.size();
        if (m < 2) continue;
        if (!hasAnchorS && std::hypot(p[1].x - p[0].x, p[1].z - p[0].z) > 0.05)
            ts = FindTie(i, p[0], p[1].x - p[0].x, p[1].z - p[0].z, true, base, &ws);
        if (!hasAnchorE && std::hypot(p[m - 1].x - p[m - 2].x, p[m - 1].z - p[m - 2].z) > 0.05)
            te = FindTie(i, p[m - 1], p[m - 1].x - p[m - 2].x, p[m - 1].z - p[m - 2].z, false, base, &we);
        const bool customWidth = m == 2 &&
            (g_roadWidths.count(bank::RoadWidthKey(ft.area, p[0].id, p[1].id)) ||
             g_roadWidths.count(bank::RoadWidthKey(ft.area, p[0].id, p[0].id)) ||
             g_roadWidths.count(bank::RoadWidthKey(ft.area, p[1].id, p[1].id)));
        if (m < 3 && !customWidth && !(ft.crown > 0) && !ts.on && !te.on && ws.empty() && we.empty()) continue;
        g_align.push_back(align::Build(alignedFt, i, radiusFor(ft.area, i), g_curveSpacing, 2, ts, te));
        if (!ws.empty()) g_align.back().warn.insert(g_align.back().warn.begin(), ws);
        if (!we.empty()) g_align.back().warn.insert(g_align.back().warn.begin(), we);
    }
    for (const auto& al : g_align)
        g_bank.push_back(g_independent ? independent::RoadSurface(al,ElementSettings(al.area),ShownProject().widths)
                                       : StakeRoadSurface(al));
}
// the PROPOSED surface (proj.h): curved roads along their curves and banks, for the map's cut / fill, volumes and
// HERE; side slopes (run:rise, 0 = none) out to daylight. Rebuilt with the alignments.
static proj::Projection g_proj; static uint64_t g_projSig = 0;
static std::map<size_t,std::string> g_joinErrors;
// Fit once per candidate and geometry revision. The editor revalidates on click.
static std::map<std::pair<uint32_t,uint32_t>,mapview::PadFit> g_padFits;
static std::map<std::tuple<uint32_t,uint32_t,uint32_t,uint32_t,double>,std::string> g_forkPreviews;
static std::map<uint32_t,std::shared_ptr<const junction::Fork>> g_forkFits;
static std::string PreviewFork(const mapview::MapEvent& e) {
    const auto key=std::make_tuple(e.refs[0].id,e.refs[1].id,e.refs.size()>2?e.refs[2].id:0u,e.elementId,e.x);
    auto [it,fresh]=g_forkPreviews.try_emplace(key);
    if (fresh) {
        const auto* peer=crewpoints::PeerOf(e.refs[0].area);
        auto candidate=peer ? peer->data.project : g_editor.project;
        auto edit=e;
        if (peer) {
            const auto prefix=uint32_t(peer->data.player+1)*crew::kIdSpan;
            for (auto& r:edit.refs) {
                if (crewpoints::PeerOf(r.area)!=peer || r.id/crew::kIdSpan!=prefix/crew::kIdSpan)
                    return it->second=l10n::UiCrewNarrow.text[0];
                r.area%=crew::kSlotSpan; r.id-=prefix;
            }
            if (edit.elementId) edit.elementId-=prefix;
        }
        independent::Ref selected;
        independent::Options opt;
        static_cast<independent::RoadSettings&>(opt)=ElementSettings(e.refs[0].area);
        if (independent::Change(candidate,peer ? independent::Design(candidate) : OwnDesign(),edit,selected,opt,it->second))
            independent::CheckForks(candidate,opt,it->second);
    }
    return it->second;
}
static mapview::PadFit PreviewPad(uint32_t tip, uint32_t pad) {
    auto [it, fresh] = g_padFits.try_emplace(std::make_pair(tip,pad));
    auto& fit = it->second;
    if (!fresh) return fit;
    const auto& project = ShownProject();
    const independent::PadLink link{tip,pad};
    if (tip/crew::kIdSpan!=pad/crew::kIdSpan) { fit.error=l10n::UiCrewNarrow.text[0]; return fit; }
    independent::PadRef r;
    if (!independent::ResolvePad(project,link,r,&fit.error)) return fit;
    for (const auto& fork : project.forks) {
        independent::ForkRef f;
        if (independent::ResolveFork(project,fork,f) && (r.road==f.main || r.road==f.branch)) {
            fit.error = "Detach the existing fork first.";
            return fit;
        }
    }
    junction::PadTransition join;
    if (independent::FitPad(project,link,ElementSettings(project.features[r.road].area),&join,&fit.error))
        fit.length = join.finish-join.exit;
    return fit;
}
static double g_cutSlope = 2, g_fillSlope = 2, g_slopeReach = 15;
static void BuildProjection() {
    g_proj = proj::Build(g_design, g_bank, 1.0);
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](double v) { const unsigned char* p = (const unsigned char*)&v; for (size_t i = 0; i < sizeof v; i++) { h ^= p[i]; h *= 1099511628211ull; } };
    g_joinErrors.clear();
    g_padFits.clear();
    g_forkFits.clear();
    g_forkPreviews.clear();
    std::map<size_t,double> runs;
    if (g_independent) for (const auto& link : ShownProject().forks) {
        independent::ForkRef r;
        if (!independent::ResolveFork(ShownProject(),link,r)) continue;
        const double width = ElementWidth(g_design.f[r.main].area);
        auto fork = std::make_shared<junction::Fork>();
        std::string why;
        if (!g_curves) why = "Enable road curves for junctions";
        else if (!g_proj.Curved(r.main) || !g_proj.Curved(r.branch)) why = "Missing road surface";
        else if (junction::Build({g_proj.surf[g_proj.bank[r.main]],width},
                                 {g_proj.surf[g_proj.bank[r.branch]],width},
                                 {r.atEnd,link.length,link.gradeLimit},fork.get(),&why)) {
            g_forkFits[link.tip] = fork;
            proj::Attach(g_proj,fork);
            if ((runs[r.branch]+=fork->finish)>fork->branch.End()-fork->branch.surface.roadStart+1e-6)
                g_joinErrors[r.branch]="Road transitions overlap. Shorten a transition";
            mix(link.main); mix(link.tip); mix(link.approach); mix(link.length); mix(link.gradeLimit); mix(width);
            continue;
        }
        g_joinErrors[r.main] = g_joinErrors[r.branch] = why;
    }
    // Never track through a partially fitted network after a settings change.
    for (size_t i=0;i<g_proj.forks.size();++i)
        if (g_proj.forks[i] && g_joinErrors.count(i))
            for (auto* r : g_proj.forks[i]->roads) g_joinErrors.try_emplace(r->surface.feature,g_joinErrors.at(i));
    if (g_independent) for (const auto& link : ShownProject().pads) {
        independent::PadRef r;
        if (!independent::ResolvePad(ShownProject(),link,r)) continue;
        const double width = ElementWidth(g_design.f[r.road].area);
        auto join = std::make_shared<junction::PadTransition>();
        std::string why;
        if (!g_curves) why = "Enable road curves for pad transitions";
        else if (!g_proj.Curved(r.road)) why = "Missing road surface";
        else if (junction::BuildPad({g_proj.surf[g_proj.bank[r.road]],width},g_design.f[r.pad],
                                   {r.atEnd,link.length,link.gradeLimit},join.get(),&why)) {
            proj::Attach(g_proj,join);
            mix(link.tip); mix(link.pad); mix(link.length); mix(link.gradeLimit); mix(width);
            continue;
        }
        g_joinErrors[r.road] = why;
    }
    for (auto& bs : g_proj.surf) {
        // Crews compare this signature. Even widths must hash as they did before one-sided ones existed.
        for (auto [at,width,shift] : bs.widths) { mix(at); mix(width); if (shift != 0) mix(shift); }
        if (bs.crown != 0) mix(bs.crown);
        if (bs.rough) {mix(double(bs.rough));mix(bs.designWidth);}
        for (const auto& f:bs.falls) {mix(f.start);mix(f.end);mix(int(f.value.mode));mix(f.value.pct);}
        mix(double(bs.feature)); mix(bs.total); mix(bs.runoff); mix(bs.onTan);
        for (auto& c : bs.cv) { mix(c.e); mix(c.R); mix(c.len); mix(c.sPC); mix(c.sPT); }
        for (auto& g : bs.grades) { mix(g.station); mix(g.half); mix(g.change); }
    }
    for (const auto& ft : g_proj.d.f) {
        mix(ft.area); mix(ft.pad); mix(ft.closed); mix(double(ft.pts.size()));
        for (const auto& q : ft.pts) { mix(q.x); mix(q.z); mix(q.y); mix(q.projectedHalf); if (q.projectedShift != 0) mix(q.projectedShift); }
        mix(double(ft.tri.size()));
        for (const auto& tri : ft.tri) for (auto index : tri) mix(index);
    }
    g_projSig = h;
}
// everything BuildAlignments / BuildProjection read: the design, the curve and bank settings, the chosen radii and
// banks. Both rebuild only when it changes (they ran every frame: up to a few ms on a big site).
static uint64_t g_geomRev = 0;                             // counts rebuilds of g_align / g_bank / g_proj
struct PassState {
    dig::Plan plan;
    dig::Scan scan;
    std::shared_ptr<const trial::Run> source;
    uint64_t revision = 0, checked = 0;                    // checked: the last rebuild KeepPassPlan compared
    uint32_t element = 0;
    std::string name;
    bool working = true, finished = true, settingsOpen = false;
    bool Current() const { return source && g_independent && source->site == g_site && revision == g_geomRev; }
    bool Ready() const { return Current() && scan.done && !scan.failed; }
    // The offset applies to the whole joined network, so any of its roads can use the plan.
    bool Matches(size_t feature) const {
        const auto planned = source ? source->Feature() : SIZE_MAX;
        if (!Current() || feature >= g_design.f.size() || planned >= g_design.f.size() ||
            g_design.f[planned].elementId != element) return false;
        return feature == planned || (source->fork && std::any_of(source->fork->roads.begin(),source->fork->roads.end(),
            [feature](const auto* road) { return road->surface.feature == feature; }));
    }
    bool Includes(size_t fi) const {
        if (!Ready()) return false;
        if (source->Feature() == fi) return true;
        if (source->directPad) return false;
        if (source->fork) for (const auto* r : source->fork->roads)
            if (r->surface.feature == fi) return true;
        return source->pad && source->pad->pad.area == g_design.f[fi].area;
    }
};
static PassState g_pass;
static char g_passDepth[32]{}, g_startOffset[32]{};
static uint64_t GeomSig() {
    uint64_t h = 1469598103934665603ull;
    auto mixb = [&](const void* p, size_t n) { for (size_t i = 0; i < n; i++) { h ^= ((const uint8_t*)p)[i]; h *= 1099511628211ull; } };
    auto mixd = [&](double v) { mixb(&v, sizeof v); };
    auto mixi = [&](uint64_t v) { mixb(&v, sizeof v); };
    mixi(g_design.f.size());
    for (auto& ft : g_design.f) {
        mixi(ft.elementId); mixi(ft.name.size()); mixb(ft.name.data(), ft.name.size());
        mixi(ft.pad); mixi(ft.closed); mixi(uint64_t(int64_t(ft.area))); mixi(uint64_t(int64_t(ft.chain)));
        mixi(ft.tieStartId); mixi(ft.tieEndId); mixi(ft.unlinked); mixi(ft.ring); mixi(ft.pts.size()); mixi(ft.tri.size());
        for (auto& q : ft.pts) { mixd(q.x); mixd(q.z); mixd(q.y); mixi(uint64_t(int64_t(q.n))); mixi(q.id); mixd(q.r); mixd(q.b); mixd(q.grade); mixd(q.gradeRadius); }
        for (auto& t : ft.tri) mixb(t.data(), sizeof t);
        mixi(ft.cut.size()); mixi(ft.drawnOutline); mixd(ft.crown); if (ft.rough) mixi(1);
        for (const auto& [ab,v]:ft.falls) {mixi(ab.first);mixi(ab.second);mixi(int(v.mode));mixd(v.pct);}
        for (const auto& [ab,m]:ft.tapers) {mixi(ab.first);mixi(ab.second);mixd(m);}
    }
    if (g_independent && crewpoints::merged) for (const auto& p : crewpoints::peers) if (p.usable) {
        auto settings = p.data.settings;
        for (const auto& f : crew::Fields(settings)) mixd(*f.value);
        mixi(settings.autoTransition); mixd(p.data.trim);
    }
    mixi(g_curves); mixd(g_curveSpacing); mixd(g_curveR);
    mixi(g_independent);
    if (g_independent) for (const auto& link : ShownProject().forks) {
        mixi(link.main); mixi(link.tip); mixi(link.approach); mixd(link.length); mixd(link.gradeLimit);
    }
    if (g_independent) for (const auto& link : ShownProject().pads) {
        mixi(link.tip); mixi(link.pad); mixd(link.length); mixd(link.gradeLimit);
    }
    const auto& widths = g_independent ? ShownProject().widths : g_roadWidths;
    mixi(widths.size());
    for (const auto& [key, width] : widths) {
        const auto& [area, a, b] = key;
        mixi(area); mixi(a); mixi(b); mixd(width.total); mixd(width.shift);
    }
    mixd(g_bankPct); mixd(g_speed); mixd(g_eMax); mixd(g_bankRunoff); mixd(g_bankTan); mixd(g_roadWidth); mixi(g_bankAutoTrans);
    mixd(g_gradeRadius); mixd(g_gradeLength);
    mixi(g_radius.size()); for (auto& [k, v] : g_radius) { mixi(k); mixd(v); }
    mixi(g_bankE.size()); for (auto& [k, v] : g_bankE) { mixi(k); mixd(v); }
    mixi(g_gradeM.size()); for (auto& [k, v] : g_gradeM) { mixi(k); mixd(v); }
    mixi(g_gradeRadiusM.size()); for (auto& [k, v] : g_gradeRadiusM) { mixi(k); mixd(v); }
    return h;
}
static void RefreshGeometry() {
    static uint64_t signature = 0;
    const auto current = GeomSig();
    // Bend notes cache formatted distances. Refresh them without invalidating the
    // terrain projection or interrupting tracking on a display-only change.
    static bool standard = false;
    const bool unitsChanged = standard != readout::standard;
    standard = readout::standard;
    if (g_projSig && current == signature) {
        if (unitsChanged) BuildAlignments();
        return;
    }
    BuildAlignments();
    BuildProjection();
    signature = current;
    ++g_geomRev;
    if (evidence::Enabled()) session::costs.rebuilds++;
}
// the proposed height of feature f at (x, z): a curved road's banked surface, else the game's own (live sticks)
static bool ProposedHeight(size_t f, double x, double z, double* y);
// Project tracking is explicitly armed for a single seat and surface.
static bool g_follow = false;
static bool g_contourEnabled = settings_spec::Values{}.bladesFollowCurves;
static uintptr_t g_machine = 0;
static bool g_machinePicker = false;
namespace inspector {
struct Session {
    uintptr_t machine=0, tool=0;
    int seat=-1;
    bool compact=false;
    std::string attachment, lastZip, notice, binding;
    uint64_t poll=0;
    Controls overrides;
    Observations data;
};
static Session panel;
}
static vehicle_switch::Seat g_lastMachine;
static double g_offPlaneTol = settings_spec::Values{}.offPlaneToleranceM;   // OFF PLANE indicator tolerance (m)
static std::string g_followSetting = "?";
enum FollowState { kFollowOff, kFollowNoLive, kFollowNoBuild, kFollowNoCurve, kFollowOn };
static FollowState g_followState = kFollowOff; static int g_followN = 0;
static double g_padMaxEdge = 0;                                 // setting "pad max edge m" (padtrim.h), 0 = off
static double g_designE0 = 1e300, g_designN0 = 1e300, g_roadHalf = 4;
static double GradeSetting(uint64_t key) {
    auto it = g_gradeM.find(key);
    return it == g_gradeM.end() ? -1 : it->second;
}
static double GradeRadiusSetting(uint64_t key) {
    auto it = g_gradeRadiusM.find(key);
    return it == g_gradeRadiusM.end() ? -1 : it->second;
}
static void SetGradeChoice(uint64_t key, bank::GradeChoice choice) {
    g_gradeM.erase(key);
    g_gradeRadiusM.erase(key);
    if (choice.length >= 0) g_gradeM[key] = choice.length;
    else if (choice.radius >= 0) g_gradeRadiusM[key] = choice.radius;
}
static bank::GradeOverride GradeOverrides(const align::Alignment& al) {
    return [&al](size_t i) {
        const auto key = BendKey(al.area, al.feature, al.bends[i].pi);
        if (g_independent || (al.area < 0 && !g_gradeM.count(key) && !g_gradeRadiusM.count(key)))
            return bank::GradeChoice{al.bends[i].pi.grade, al.bends[i].pi.gradeRadius};
        return bank::GradeChoice{GradeSetting(key), GradeRadiusSetting(key)};
    };
}
// Tracking ends while game Hold Grade may also be on, by itself or by the player. The hold
// gets the blade only within the handover distance. It is blocked before tracking clears, so
// its command cannot move the blade first. True when the hold keeps the blade.
static bool StopContour() {
    bool kept = false;
    if (auto s = contour::active.load(); s && s->sharesHold && s->stopped != contour::Stop::Seat &&
        s->run->site == g_site && contour::Vehicle(g_site) == s->run->machine) {
        contour::GateHold(*s);
        kept = contour::Holding(s->run->machine) && contour::blockedHold != s->run->machine;
    }
    if (auto s = contour::active.load()) contour::ReleaseHold(*s,grade_vehicle::VerifiedToggle());
    contour::Clear();
    g_follow = false;
    g_followState = kFollowOff;
    g_followN = 0;
    if (g_independent || (g_trial && g_trial->project)) g_trial.reset();
    return kept;
}
static bool SoloSession() {
    int player = -1;
    return ml->version >= 5 && ml->Session && !ml->Session(&player);
}
// Solo, or a session that has given this player a number. Enough to read the seat, never to move it.
static bool SeatSession() {
    int player = -1;
    return ml->version >= 5 && ml->Session && (!ml->Session(&player) || player >= 0);
}
// Each driver's own game steps the machine they sit in and streams it to the others, so S&D may command only
// that one (modloader.h, Simulator). player: -1 solo, otherwise this game's number, 0 the host.
// The standalone edition and an unknown answer (-1) rely on the local seat, which the caller has read. If another
// game still steps the machine, no control hook runs here and the session times out without moving anything.
static bool DrivesHere(uintptr_t site, uintptr_t machine, int& player) {
    player = -1;
    if (!machine || ml->version < 5 || !ml->Session) return false;
    if (!ml->Session(&player)) { player = -1; return true; }
    if (player < 0) return false;
    const int simulator = ml->Simulator ? ml->Simulator(site,machine) : -1;
    return simulator == -1 || simulator == player;
}
static int g_trackingPlayer = -1;
// Multiplayer follows the live Game stakes, the design every player's game already has.
static bool TrackStakes() {
    return g_live && g_fromSticks && !g_pruneAt && !g_independent && !ZeroTrial() && !SoloSession() && SeatSession();
}
static bool StakesArmed() { return g_follow && !g_independent && g_trial && g_trial->project; }
static uint32_t TrackingElement() {
    size_t fi=0, pi=0;
    if (!g_design.At(g_stake,&fi,&pi)) return 0;
    // Stakes have no element number. Colour and list position identify the road or pad while it is unchanged.
    return g_independent ? g_design.f[fi].elementId : StakesArmed() || TrackStakes() ? uint32_t(fi*8+(g_design.f[fi].area&7)+1) : 0;
}
static uint32_t g_trackingElement=0;
static uint64_t g_trackingSource=0;
// The tracked S&D element's place in the list. Another player's edit can move it while its ID stays the same.
static size_t TrackedFeature(const trial::Run& run) {
    if (g_independent) for (size_t i=0;i<g_design.f.size();++i) if (g_design.f[i].elementId==g_trackingElement) return i;
    return run.Feature();
}
static void CheckTrackingTarget() {
    if ((StakesArmed() && !g_live) || ((g_independent || StakesArmed()) && g_follow && TrackingElement()!=g_trackingElement))
        if (auto s=contour::active.load()) s->Cancel(contour::Stop::Target);
}
static bool g_haveSeatTick = false;
static contour::PauseGuard g_trackingPause;
static bool g_holdReleased = false;
static void ValidateSeat(uintptr_t site, bool tick) {
    static const auto toggle = grade_vehicle::VerifiedToggle();
    if (contour::ReleaseBlockedHold(site,toggle)) g_holdReleased = true;
    CheckTrackingTarget();
    if (auto p=contour::probe.load()) {
        int player=-1;
        if (p->site!=site || contour::Vehicle(site)!=p->machine || !ml->Session || ml->Session(&player))
            contour::StopProbe("seat or solo session changed");
        else if (contour::Holding(p->machine)) contour::StopProbe("native Hold on or unavailable");
        else if (contour::active.load()) contour::StopProbe("tracking started");
    }
    if (auto s = contour::active.load()) {
        const auto machine = contour::Vehicle(site);
        int player = -1;
        if (s->run->site != site || s->run->machine != machine || !DrivesHere(site,machine,player) || player != g_trackingPlayer)
            s->Cancel(contour::Stop::Seat);
        else if (!s->sharesHold && !s->hold.owned && contour::Holding(machine)) s->Cancel(contour::Stop::Native);
        else if (s->driver==contour::Driver::Loader && !recorder::debug.Enabled())
            s->Cancel(loader_height::Reject(*s,loader_height::Fault::Debug));
        else if (tick) {
            s->Tick();
            if (s->driver == contour::Driver::Native) contour::StepHold(*s,toggle);
            if (s->driver == contour::Driver::Guidance && s->stopped == contour::Stop::None) {
                contour::Demand demand;
                contour::Measure(*s,demand);
            }
        }
        else if (!g_haveSeatTick && GetTickCount64() - std::max(s->last.load(),s->start) > 1500)
            s->Cancel(contour::Stop::Timeout);
        // Stopped for any reason: turn off only the hold S&D started.
        if (s->stopped != contour::Stop::None) contour::ReleaseHold(*s,toggle);
    }
}
static void CheckSeatTick(uintptr_t site) {
    g_trackingPause.Tick();
    ValidateSeat(site,true);
}
static void CheckSeat(uintptr_t site) {
    g_machine = contour::Vehicle(site);
    ValidateSeat(site,false);
}
static const char* HoldReleasedText() {
    return contour::holdHandover > 0 ? "Hold Grade released. Its surface is out of reach of the blade."
                                     : "Hold Grade released. Hold Grade handover is Off.";
}
// The warning follows any S&D stop message from the same frame.
static void ReportHeldBlade() {
    if (std::exchange(g_holdReleased,false)) Say("%s",HoldReleasedText());
    static std::weak_ptr<contour::Session> seen;
    static unsigned handovers, returns, refusals;
    const auto s = contour::active.load();
    if (!s || !s->sharesHold) return;
    if (seen.lock() != s) { seen = s; handovers = returns = refusals = 0; }
    const unsigned now[] = {s->handovers.load(),s->returns.load(),s->refusals.load()};
    if (now[0] == handovers && now[1] == returns && now[2] == refusals) return;
    handovers = now[0]; returns = now[1]; refusals = now[2];
    ml->Log(MOD,"S&D and Hold Grade: handovers=%u returns=%u refused=%u game surface gap=%+.3f m limit=%.2f m",
            now[0],now[1],now[2],s->holdGap.load(),contour::holdHandover.load());
}
static fpselect::PostGround g_postGround;
static const bank::Surface* ProjectRoad(size_t feature);
static std::string TrackingMachine() {
    char name[224]{};
    if (g_machine && ml->MachineName) ml->MachineName(g_machine,name,sizeof name);
    return name;
}
// A guest's game runs the machines on the host's mods, downloaded or its own copies of them.
static bool HostMods() {
    int player = -1;
    return ml->version >= 5 && ml->Session && ml->Session(&player) && player > 0;
}
// The folders of the mods this game process loaded, from its own log. Empty when that log is unavailable.
// seat: the set the player's machine runs on. Otherwise the player's own mods, also as a guest.
static std::vector<std::string> LoadedModDirs(bool seat=false) {
    std::vector<std::string> dirs;
    WithLogText([&](const std::string& text, unsigned) {
        const auto pos = g_logTextFile.rfind("\\log\\");
        const auto suffix = "." + std::to_string(GetCurrentProcessId()) + ".log";
        if (pos != std::string::npos && g_logTextFile.ends_with(suffix))
            dirs = grade_profile::Loaded(text,g_logTextFile.substr(0,pos),seat && HostMods());
    });
    return dirs;
}
static std::string ReadDefinition(const std::string& path) {
    std::string text;
    if (!mpown::ReadText(path,&text,grade_profile::kMaxFile) || text.size() >= grade_profile::kMaxFile) return {};
    return text;
}
namespace vehicle_wizard { static uintptr_t StockDiggingBucket(const std::string& name); }
static grade_profile::Profile TrackingProfile(contour::Driver family, const std::string& name, float width,
                                             uintptr_t* mounted=nullptr) {
    using grade_profile::Mode;
    if (family == contour::Driver::Excavator) {
        if (auto tool=vehicle_wizard::StockDiggingBucket(name)) {
            if (mounted) *mounted=tool;
            return {Mode::Limit,"stock digging bucket",width,grade_profile::Boom::Lift};
        }
        return {Mode::Guidance,"unverified excavator attachment"};
    }
    if (family == contour::Driver::Dozer) return {Mode::Full,"stock hydraulics"};
    if (family != contour::Driver::Script) return {Mode::Guidance,"no automatic driver"};
    const auto dirs = LoadedModDirs(true);
    if (auto held = vehicle_presets::Withhold(name,width)) {
        // S&D may not answer this script itself. The vehicle's own Hold Grade still works as its author made it.
        const auto found = grade_profile::Resolve(name,dirs,ReadDefinition);
        held->nativeHold = found.nativeHold;
        held->slews = found.slews;
        return *held;
    }
    // Keep the original D11 path usable when the game log is unavailable.
    if (dirs.empty() && (!_stricmp(name.c_str(),"bulldozer_d11") || !_stricmp(name.c_str(),"Bulldozer D11")))
        return {Mode::Full,"legacy D11"};
    const auto profile = grade_profile::Resolve(name,dirs,ReadDefinition);
    if (profile.width && std::abs(width-profile.width) > .01f)
        return {Mode::Guidance,"edge width differs from definition"};
    if (!profile.release.empty() && !contour::D6XEControlLayout())
        return {Mode::Guidance,"the float control cannot be read on this game build",width};
    return profile;
}
// Machines that S&D moves through the game's own Hold Grade, because it has no driver of its own for them (hold_bridge.h).
// The driver's game steps the machine and its hold in multiplayer too, so this needs no host.
static bool BridgeTool(contour::Driver family, const std::string& name, const grade_profile::Profile& profile) {
    if (profile.mode != grade_profile::Mode::Guidance) return false;
    if (family == contour::Driver::Script) return profile.nativeHold;
    return family == contour::Driver::Excavator || (family == contour::Driver::Guidance && contour::StockLoader(name));
}
#include "vehicle_wizard.h"
// The map's vehicle list. Reads names and definition files only.
static std::vector<std::string> g_rigDirs;               // the mod folders that list was read from
static void ScanVehicles(bool current, bool quiet) {
    std::vector<std::string> onSite;
    char name[224];
    const uint64_t count = ml->MachineName ? dtg::MachineCount(g_site) : 0;
    for (uint64_t i=0; i<count; ++i) {
        const auto m = dtg::MachineAt(g_site,int64_t(i));
        name[0] = 0;
        if (m && ml->MachineName(m,name,sizeof name) && name[0]) onSite.push_back(name);
    }
    const auto dirs = LoadedModDirs();
    g_rigDirs = dirs;
    auto next = rig::Scan(dirs,onSite,ReadDefinition);
    next.useSeq = g_rigs.useSeq;
    std::string use;
    std::string text = dirs.empty() ? "No loaded vehicle mods found. Stock sizes only."
        : std::to_string(next.measured) + " mod vehicles and trailers measured" +
          (next.unavailable ? ", " + std::to_string(next.unavailable) + " not available." : ".");
    if (current) {
        const auto seat = contour::Vehicle(g_site);
        name[0] = 0;
        if (seat && ml->MachineName) ml->MachineName(seat,name,sizeof name);
        const auto* v = name[0] ? rig::Match(next,name) : nullptr;
        if (!name[0]) text += " Sit in a vehicle first, then choose Use current.";
        else if (!v) text += " No sizes are known for the vehicle you are in (" + std::string(name) + ").";
        else if (!v->problem.empty()) text += " " + v->name + ": " + v->problem;
        else if (v->Trailer()) text += " " + v->name + " is a trailer. Pick the vehicle that tows it.";
        else { use = rig::Key(*v); ++next.useSeq; text += " Using " + v->name + "."; }
    }
    next.notice = text;
    g_rigs = std::move(next);
    if (use.empty()) MakeVehicle();                      // an updated mod brings new sizes, a removed one the fallback
    else PickVehicle(use);
    if (!quiet) Say("%s",text.c_str());
}
static trial::Run ProjectRun(const bank::Surface& road) {
    trial::Run run{g_site,g_machine,road};
    run.project = true;
    run.road.halfWidth = ElementWidth(road.area) / 2;
    if (road.feature < g_proj.forks.size()) run.fork = g_proj.forks[road.feature];
    if (road.feature < g_proj.pads.size()) run.pad = g_proj.pads[road.feature];
    return run;
}
// Resolve the current point without copying a mesh on every calibration frame.
// Fitted approaches belong to roads, never to a selected pad.
struct TrackingTarget {
    size_t feature = SIZE_MAX;
    const bank::Surface* road = nullptr;
    std::string error;
    trial::Run Snapshot() const {
        if (road) return ProjectRun(*road);
        trial::Run run{g_site,g_machine,{}};
        run.project=true;
        run.directPad=std::make_shared<trial::PadSurface>(feature,g_design.f[feature]);
        return run;
    }
};
// The projection leaves two plain stakes to the game's own flat strip. Tracking needs a surface for them too.
static const bank::Surface* StraightStakeRoad(size_t feature) {
    static bank::Surface road;
    const auto& f=g_design.f[feature];
    if (g_independent || f.pad || f.unlinked || f.pts.size()!=2) return nullptr;
    road=StakeRoadSurface(align::Build(f,feature,[](const stake::P&) { return g_curveR; },g_curveSpacing));
    return road.total>0 ? &road : nullptr;
}
// The surface itself, whatever pass is planned.
static TrackingTarget SurfaceFor(size_t feature) {
    TrackingTarget t;
    t.feature=feature;
    if (const auto& f=g_design.f[feature]; f.pad) {
        if (!f.shapedPad || f.tri.empty())
            t.error="This pad has no surface. Place at least three points in a triangle.";
    } else if (!g_curves)
        t.error="Enable Road curves in Roads & Curves to track a road";
    else if (!(t.road=ProjectRoad(feature)) && !(t.road=StraightStakeRoad(t.feature)))
        t.error=g_independent ? "Select a point on an S&D road with at least two points." :
                                "Select a road with at least two linked stakes.";
    else if (auto err=g_joinErrors.find(t.feature); err!=g_joinErrors.end())
        t.error="Junction unavailable - "+err->second;
    return t;
}
static TrackingTarget TargetFor(size_t feature) {
    auto t=SurfaceFor(feature);
    if (t.error.empty() && g_pass.source && (!g_pass.Ready() || !g_pass.Matches(feature)))
        t.error="Check Passes. Select the planned road or pad and wait for the scan, or clear the plan.";
    return t;
}
// Everything an S&D element's surface is built from: its owner's points and settings, and my road curves setting.
// Unchanged means the same surface, forks and pad transitions included, whatever anybody else edited.
static uint64_t SurfaceSource(int area) {
    uint64_t h=1469598103934665603ull;
    auto mix=[&](const void* p,size_t n) { for (size_t i=0;i<n;++i) { h^=((const uint8_t*)p)[i]; h*=1099511628211ull; } };
    mix(&g_curves,1);
    const auto* peer=crewpoints::PeerOf(area);
    if (peer) mix(peer->bytes->data(),peer->bytes->size());
    else {
        auto settings=ProjectSettings();
        mix(&crewpoints::projectRevision,8);
        mix(&stake::g_padMaxEdge,8);
        mix(&settings.autoTransition,1);
        for (const auto& f : crew::Fields(settings)) mix(f.value,8);
    }
    return h;
}
static bool SameRoad(const trial::Run& a, const trial::Run& b) {
    return a.road.halfWidth==b.road.halfWidth && bank::SameShape(a.road,b.road) &&
        bool(a.fork)==bool(b.fork) && (!a.fork || a.fork==b.fork || junction::SameShape(*a.fork,*b.fork)) &&
        bool(a.pad)==bool(b.pad) && (!a.pad || a.pad==b.pad || junction::SameShape(*a.pad,*b.pad));
}
static bool SamePad(const stake::Feature& a, const stake::Feature& b) {
    return a.area==b.area && a.tri==b.tri && std::equal(a.pts.begin(),a.pts.end(),b.pts.begin(),b.pts.end(),
        [](const stake::P& p,const stake::P& q) { return p.x==q.x && p.z==q.z && p.y==q.y; });
}
static TrackingTarget SelectedTrackingTarget() {
    TrackingTarget t;
    size_t point;
    if (g_design.At(g_stake,&t.feature,&point)) return TargetFor(t.feature);
    t.error=g_independent ? "Select a point on an S&D road or pad." : "Select a stake on the road or pad to track.";
    return t;
}
#include "tracking_pick.h"
// Anyone can edit another colour while a player grades. Only a change to the armed surface itself matters.
static bool SameStakeSurface(const trial::Run& run) {
    const auto now=SelectedTrackingTarget();
    // An S&D element keeps its ID when another player's edit moves it in the list. CheckTrackingTarget compares that.
    if (!now.error.empty() || (!g_independent && now.feature!=run.Feature()) || bool(now.road)==bool(run.directPad)) return false;
    if (run.directPad) return SamePad(run.directPad->top,g_design.f[now.feature]);
    return SameRoad(run,ProjectRun(*now.road));
}
// Keep a dig plan when the design was rebuilt but its own road or pad, joins included, is the same. It may have moved in
// the list: another player joining, or an edit elsewhere, does that.
static void KeepPassPlan() {
    if (!g_pass.source || g_pass.Current() || !g_independent || g_pass.source->site!=g_site || g_pass.checked==g_geomRev) return;
    g_pass.checked=g_geomRev;
    for (size_t i=0; i<g_design.f.size(); ++i) {
        if (g_design.f[i].elementId!=g_pass.element) continue;
        const auto surface=SurfaceFor(i);
        const auto& pad=g_pass.source->directPad;
        if (!surface.error.empty() || bool(surface.road)==bool(pad)) return;
        if (pad && !SamePad(pad->top,g_design.f[i])) return;
        auto now=surface.Snapshot();
        if (!pad && !SameRoad(*g_pass.source,now)) return;
        now.machine=g_pass.source->machine;
        g_pass.source=std::make_shared<trial::Run>(std::move(now));
        g_pass.revision=g_geomRev;
        return;
    }
}
// The calibration panel starts on the selection it has just checked, so it passes pick = false.
static void ToggleFollow(bool pick=true) {
    if (g_follow) {
        // A hold out of reach is released on the next frame, which shows its own warning.
        if (StopContour()) Say("S&D off. Game Hold Grade has control.");
        else Say("S&D contour tracking off");
        return;
    }
    if (vehicle_wizard::ui.open) { Say("Close tool calibration before starting tracking.");return; }
    if (g_trackingPause.blocked) { Say("Resume play before starting S&D tracking"); return; }
    // Without simulation ticks the pause guard cannot tell whether play has resumed.
    if (!g_haveSeatTick) { Say("S&D tracking requires simulation ticks. Check the mod loader."); return; }
    if (!SeatSession()) { Say("%s", mapview::kCoopTracking); return; }
    const bool online = !SoloSession(), stakes = TrackStakes();
    CheckSeat(g_site);
    if (!g_contourEnabled) { Say("Enable S&D tracking in Tracking & Bucket Limiter first"); return; }
    vehicle_wizard::RemindKeyClash(GetTickCount64());
    if (online && !stakes && !g_independent) {
        Say("In multiplayer, S&D tracks S&D points or live Game stakes. Choose either as the source, then select a road or pad.");
        return;
    }
    if (!g_independent && !stakes && !g_trial) {
        const auto key = CurrentKey("independent design");
        if (!key.empty()) Say("Press %s for S&D points. Then select an S&D road or pad.", key.c_str());
        else Say("Choose S&D points on the map or slip. Then select an S&D road or pad.");
        return;
    }
    if (!contour::Supported()) { Say("S&D contour tracking is unavailable on this game build"); return; }
    if (!g_machine) { Say("Enter a machine with a grading edge to use contour tracking"); return; }
    int player = -1;
    if (!DrivesHere(g_site,g_machine,player)) {
        Say("Your game does not control this machine yet. Wait a moment, then start tracking again.");
        return;
    }
    // Only the stock dozer can share the blade with the game's hold.
    const bool withHold = contour::Holding(g_machine);
    auto refuseHold = [] { Say("Release game Hold Grade before starting S&D tracking"); };
    if (withHold && (online || !g_independent || contour::blockedHold || contour::Detect(g_machine) != contour::Driver::Dozer ||
        !contour::HoldLayout())) { refuseHold(); return; }
    double gameOffset = 0;
    auto target = g_trial;
    std::shared_ptr<trial::Run> project;
    trial::Edge under{};
    bool pickedSlope=false;
    size_t picked = SIZE_MAX;                                  // chosen by the blade instead of the selection
    const bool byBlade = pick && g_trackUnderBlade && (g_independent || stakes) && vehicle_wizard::SeatEdge(under);
    if (g_independent || stakes) {
        auto selected=SelectedTrackingTarget();
        if (byBlade) {
            const auto found=PickTrackingTarget(under,vehicle_wizard::ui.machine==g_machine && vehicle_wizard::ui.estimatedTeeth);
            pickedSlope=found.slope!=0;
            if (found.state==TrackingPick::State::Overlap) {
                Say("%s overlap under the blade. Select the one to track.",found.names.c_str());
                return;
            }
            if (found.state==TrackingPick::State::Found && !found.selected) {
                picked=found.feature;
                selected=TargetFor(picked);
            } else if (found.state==TrackingPick::State::None && SelectedFeature()==SIZE_MAX && SayNearestTarget(under)) return;
        }
        if (!selected.error.empty()) { Say("%s",selected.error.c_str()); return; }
        project = std::make_shared<trial::Run>(selected.Snapshot());
        // A pass already sets the target. Never add the game's grade offset to it.
        if (g_pass.Ready()) project->workingOffset = g_pass.plan.Offset();
        else if (withHold) project->workingOffset = gameOffset = worlddepth::MachineGradeOffset(g_machine,dtg::g_b);
        target = project;
    }
    if (!target || target->site!=g_site || target->machine!=g_machine) return;
    const auto name = TrackingMachine();
    const auto family = contour::Detect(g_machine);
    trial::Edge edge{};
    trial::Errors errors{};
    const auto& wizard=vehicle_wizard::ui;
    if (vehicle_wizard::ToothProfile()) vehicle_wizard::CheckTracking();
    const bool teeth=wizard.machine==g_machine && wizard.estimatedTeeth;
    if (family == contour::Driver::None || !vehicle_wizard::SeatEdge(edge) ||
        (teeth && (!project || family!=contour::Driver::Script || !wizard.eligible ||
                   wizard.name!=name || !vehicle_wizard::CurrentSetup()))) {
        const bool stopped=contour::ScriptStopped(g_machine);
        ml->Log(MOD,"S&D controls unavailable: machine=%s build=%s reason=%s",name.c_str(),dtg::g_b->id,
                stopped ? "vehicle script stopped" : "no grade edge");
        Say(stopped ? "This vehicle mod's own script stopped, so S&D cannot track it. The game log says why." :
                      "S&D cannot read a grading edge on this machine or attachment"); return;
    }
    if (project && !project->directPad && (pickedSlope || (!byBlade && pick))) {
        int side=0,direction=0;
        if (SlopeUnder(*project,edge,side,direction)) {
            if (withHold) { refuseHold(); return; }
            // Only the armed run owns a copy. The slip preview and renderer borrow the grid.
            project->slope={SlopeSettings(),std::make_shared<const eg::Grid>(*SlopeGround()),side,direction,g_egRev,coop::QuantityKey()};
        } else if (pickedSlope) {
            Say("The blade needs one continuous surface. Move both tips onto the same local stretch.");
            return;
        }
    }
    uintptr_t mounted=0;
    const bool testedHeight=wizard.height;
    const bool sameMount=!project || wizard.machine!=g_machine || !wizard.eligible || !wizard.model.pinned ||
        vehicle_wizard::CheckMount();
    // The two reviewed scripts read the same keys. CAT stick is reversed, so
    // infer closing from tooth motion, never from the stick sign. CurrentSetup
    // has rechecked the file revision, mount and seat before enabling the limiter.
    auto profile = teeth ? grade_profile::Profile{contour::Mode::Limit,"fixed tooth estimate, lever braking",
                                                 edge.width,grade_profile::Boom::Boom,"stick","bucket",true}
                         : TrackingProfile(family,name,edge.width,&mounted);
    const calibration::Axis* direct=nullptr;
    // The game's own hold needs no calibration, so it does not depend on naming the tool.
    const bool bridgeable=project && !teeth && !(wizard.machine==g_machine && wizard.guidance) &&
        BridgeTool(family,name,profile);
    // Neither do plain guidance readings, once exactly one tool is known to hang there.
    const bool unnamed=!sameMount && wizard.model.attachment.empty() && profile.mode==contour::Mode::Guidance &&
        grade_vehicle::Mounted(g_site,g_machine,mounted);
    if (!sameMount && !bridgeable && !unnamed) {
        Say("Attachment changed or unavailable. Check the mount before starting tracking.");return;
    }
    if (project && !teeth && sameMount) profile=vehicle_wizard::SelectedProfile(family,name,edge.width,profile,mounted,direct);
    // Declared levers are enough to brake. A calibrated or tested choice above comes first.
    const char* lostBucket=nullptr;
    if (project && !teeth && !direct && profile.mode==contour::Mode::Guidance && profile.leverOnly &&
        profile.excavator!=grade_profile::Boom::None && wizard.machine==g_machine && wizard.name==name) {
        if (vehicle_geometry::Check(g_machine,vehicle_presets::CuttingBody(wizard.model),edge)) {
            profile.mode=contour::Mode::Limit;
            profile.reason="lever-driven bucket limiter";
        } else {
            if (!wizard.guidance)
                lostBucket="Bucket limiter off. S&D cannot confirm the middle of the bucket. Level the machine.";
            profile.reason="bucket limiter off, middle of the bucket not confirmed";
        }
    }
    if (!project && profile.mode==contour::Mode::Limit)
        profile={grade_profile::Mode::Guidance,"bucket limiter requires an S&D project",edge.width};
    if (vehicle_wizard::ui.machine==g_machine && vehicle_wizard::ui.guidance)
        profile={grade_profile::Mode::Guidance,"guidance chosen for this seat",edge.width};
    const auto loaderMode=project && !online && family==contour::Driver::Guidance && wizard.machine==g_machine &&
        wizard.eligible && !wizard.guidance && wizard.name==name && wizard.model.id=="large_loader" &&
        wizard.model.revision=="stock" ? loader_height::Requested(recorder::debug.Enabled()) : loader_height::Test::Off;
    const bool loaderTest=loaderMode!=loader_height::Test::Off;
    const bool loaderFollow=loaderMode==loader_height::Test::Follow;
    // A calibrated limiter chosen for this seat still wins over the hold.
    const bool bridge=bridgeable && !loaderTest && profile.mode==contour::Mode::Guidance && contour::BridgeLayout();
    const bool bridgeLoader=bridge && (family==contour::Driver::Guidance || !profile.slews);
    const bool wheelLoader=bridge && (family==contour::Driver::Guidance || profile.wheelLoader);
    // A pinned native servo can supply an edge, but never a scripted braking input.
    const bool bucketGuide=(teeth && profile.mode==contour::Mode::Guidance) || (project && !bridge && profile.mode==contour::Mode::Guidance &&
        wizard.machine==g_machine && wizard.name==name && wizard.eligible && wizard.tool &&
        vehicle_wizard::ServoBucket(wizard.model.attachment));
    if (bucketGuide && !teeth && !vehicle_wizard::CurrentSetup()) {
        Say("Attachment changed or unavailable. Check the mount before starting tracking.");return;
    }
    if (profile.mode==contour::Mode::Guidance) mounted=bucketGuide?wizard.tool:0;
    if (bridge) {
        if (!grade_vehicle::Mounted(g_site,g_machine,mounted)) {
            Say("Cannot verify one attached tool. Check the mount and try again.");return;
        }
        profile={grade_profile::Mode::Elevation,"game Hold Grade on the S&D surface",edge.width};
    }
    if (loaderTest) {
        if (loaderFollow && !loader_height::OnRoad(*target,edge)) {
            Say("Loader follow needs a road. Move the bucket centre off the pad and onto the selected road.");
            return;
        }
        if (!loader_height::Stock(g_site,g_machine,mounted) || !trial::Sample(*target,edge,0,&errors) ||
            contour::Holding(g_machine)) {
            Say("Loader test off. Check stock bucket, Hold Grade and full coverage.");
            return;
        }
        if (auto fault=loader_height::EdgeFault(edge,errors,contour::Clearance(*target,edge,errors)); fault!=loader_height::Fault::None) {
            Say("Loader test off. Check %s.",loader_follow::Reason(fault));
            return;
        }
        profile={grade_profile::Mode::Elevation,loaderFollow ? "moving loader test" : "stationary loader test",edge.width};
    }
    const int edgeBody=!teeth && !bridge && family==contour::Driver::Script && wizard.machine==g_machine && wizard.name==name &&
        profile.mode!=contour::Mode::Guidance?vehicle_presets::CuttingBody(wizard.model):-1;
    const bool reviewed=profile.checks.reviewed;
    const bool reviewedPack=family==contour::Driver::Script && profile.mode==contour::Mode::Guidance &&
        !(wizard.machine==g_machine && wizard.guidance) && vehicle_presets::ReviewedName(name);
    if (testedHeight && (!direct || edgeBody<0)) {
        Say("Boom test no longer matches this setup. Check the vehicle and selected surface.");return;
    }
    if ((reviewed && edgeBody<0) || (edgeBody>=0 && !vehicle_geometry::Check(g_machine,edgeBody,edge,profile.checks.lip))) {
        Say("Cannot verify the cutting edge centre. Level the tool and try again.");return;
    }
    if (direct && (!trial::Sample(*target,edge,0,&errors) ||
        contour::Clearance(*target,edge,errors)>contour::kCaptureM || contour::Clearance(*target,edge,errors)<-contour::kBreakawayM)) {
        Say("Position the whole bucket near grade on the selected surface before starting boom control.");return;
    }
    if (withHold && profile.mode != contour::Mode::Full) { refuseHold(); return; }
    ml->Log(MOD,"S&D capability: machine=%s family=%s width=%.3f mode=%s reason=%s",
            name.c_str(),contour::DriverName(family),edge.width,grade_profile::Label(profile.mode),profile.reason);
    if (online) ml->Log(MOD,"S&D multiplayer tracking: player=%d simulator=%d snapshot=%d target=%s",player,
            ml->Simulator ? ml->Simulator(g_site,g_machine) : -1,int(coop::viewing),mapview::SlotName(&g_design,target->Area()).c_str());
    // Plain guidance has no lever to wait for, so it starts and reports like any other guidance.
    const auto boom = project && profile.mode!=contour::Mode::Guidance ? profile.excavator : grade_profile::Boom::None;
    // With an under-tool pick the limiter can follow the same road onto
    // a surveyed face. Explicit slope and selection locks stay on their target.
    if (byBlade && project && !project->directPad && !project->slope.grid && !g_pass.source &&
        profile.mode==contour::Mode::Limit && SlopeSettings().Enabled()) {
        if (auto grid=SlopeGround())
            project->adjacent={SlopeSettings(),std::make_shared<const eg::Grid>(*grid),0,0,g_egRev,coop::QuantityKey()};
    }
    const bool swing = bridge || boom != grade_profile::Boom::None; // waits for the bucket to come to grade
    if (project && !project->directPad && (!swing || bridgeLoader) && !loaderTest && !bucketGuide) project->tipAllowance = contour::BladeTipAllowance(edge.width);
    // Preserve the arm-time pick and refusal rules. Extend only an already covered road.
    if (byBlade && g_independent && project && !swing && !loaderTest && !bucketGuide && !teeth &&
        trial::Sample(*project,edge,0,&errors)) ConnectTrackingRoads(*project,edge.width*.5);
    if (!swing && !teeth && !trial::Sample(*target,edge,0,&errors)) {
        double centre;
        const bool centreIn = trial::Target(*target,edge.x,edge.z,&centre);
        ml->Log(MOD,"S&D refused: machine=%s reason=%s %s",name.c_str(),centreIn ? "tip out" : "centre out",
                trial::Explain(*target,edge).c_str());
        if (lostBucket) { Say("%s",lostBucket); return; } // the reading may be off to one side, so do not blame the road
        if (byBlade && !centreIn && SayNearestTarget(edge,target->Feature())) return;
        if (target->directPad)
            Say("Keep the whole blade inside the selected pad. Avoid gaps and trimmed edges.");
        else if (const auto off=trial::OutsideRoad(*target,edge); off.centre>=.05 || off.tip>=.05)
            Say(off.centre>=.05 ? "The blade midpoint is %.1f %s outside the selected road. Move it onto the road or its linked surface." :
                    "One end of the blade is %.1f %s too far outside the road. Move toward the middle.",
                readout::Length(std::max(off.centre,off.tip)),readout::Unit());
        else if (!centreIn)
            Say("Move the blade midpoint onto the selected road or its linked surface.");
        else
            Say("The blade needs one continuous road surface. Move both tips onto the same local stretch.");
        return;
    }
    if (reviewed) {
        contour::Demand demand;
        if (!contour::Calculate(*target,edge,demand,errors)) {
            Say("The blade needs one continuous surface. Move both tips onto the same local stretch.");return;
        }
    }
    const auto driver = bridge ? contour::InstallHold(ml,MOD) : loaderTest ? loader_height::Install(ml,MOD) :
        contour::Install(ml,MOD,g_machine,profile.mode,swing);
    if (driver == contour::Driver::None) {
        Say("S&D could not connect to the grading controls. Check the loader log."); return;
    }
    g_trial = target;
    auto session=std::make_shared<contour::Session>(target,driver,GetTickCount64(),profile.mode,edge.width,boom,profile.stick,profile.curl,mounted);
    session->estimatedTeeth=teeth ? vehicle_wizard::ToothProfile() : nullptr;
    if (wheelLoader) {
        session->hold.captureM=contour::loaderCaptureCm/100.;
        if (family==contour::Driver::Script && wizard.eligible && wizard.machine==g_machine &&
            wizard.name==name && mounted && wizard.tool==mounted)
            session->hold.loaderLift=blade_warning::LoaderLift::From(wizard.model);
    }
    session->edgeBody=edgeBody;
    session->checks=profile.checks;
    session->releaseKey=profile.release;
    // The supported dozers keep pressing and drive ahead. Everything else with lift and tilt here is a grader.
    session->easesDown=driver==contour::Driver::Script && !swing && profile.mode==contour::Mode::Full &&
        wizard.machine==g_machine && wizard.name==name && vehicle_presets::WorkInProgress(wizard.model,profile.mode);
    session->sharesHold=!online && g_independent && project && !project->slope.grid && driver==contour::Driver::Dozer && contour::HoldLayout();
    session->gameOffset=gameOffset;
    session->onPass=project && g_pass.Ready();
    if (loaderTest) session->loader.anchor=edge;
    session->loader.follow.enabled=loaderFollow;
    if (driver==contour::Driver::Script && !swing && profile.mode==contour::Mode::Full &&
        wizard.eligible && edgeBody==2 && std::abs(wizard.model.fixedWidth-edge.width)<=.01f &&
        grade_profile::Is(name,wizard.model.id) && trial::blade_midpoint::Layout())
        session->bladeRig=blade_warning::DeclaredRig(wizard.model);
    if (direct && swing) {
        session->directKey=wizard.model.leverForJoint.at(direct->key);
        session->directSign=calibration::ReversedLever(*direct)?-1:1;
        session->direct.response=wizard.response;
    }
    if (!swing) {
        session->returning.anchor=trial::CentreLocation(*target,edge);
        session->returning.haveAnchor=true;
    }
    if (picked!=SIZE_MAX) {
        SelectTrackingTarget(picked,under);
        ml->Log(MOD,"S&D target: %s, under the blade",TrackingName(picked).c_str());
    }
    g_trackingElement=TrackingElement();
    g_trackingSource=g_independent ? SurfaceSource(session->run->Area()) : 0;
    g_trackingPlayer=player;
    contour::active.store(std::move(session));
    g_follow = true;
    g_followState = kFollowOn;
    g_followN = 1;
    Say(withHold ? "S&D armed. Hold Grade takes over off the design, within reach." :
        loaderFollow ? "Loader follow test. Wait for FOLLOW, then drive slowly. Lift or curl releases control." :
        loaderTest ? "Loader height test armed. Stay parked. Lift or curl releases control." :
        direct ? "Tested boom control armed. Hold still near grade. Manual input releases control." :
        profile.mode==contour::Mode::Limit && contour::limiter==contour::Limiter::Off ?
            "Bucket guidance on. The limiter is Off, so nothing brakes near grade." :
        bridge ? "Tracking armed. Hold the edge still near grade. Hold Grade then follows the S&D surface." :
        profile.mode==contour::Mode::Limit ? "Bucket limiter armed. Dig manually. Lift and swing remain free." :
        swing ? "Excavator armed. Lower over the design and release the boom near grade." :
        lostBucket ? lostBucket :
        profile.mode == contour::Mode::Guidance && (bucketGuide || profile.leverOnly || calibration::ClassId(name)=="excavator") ?
            "Manual guidance only. Bucket limiter inactive." :
        reviewedPack ? "S&D guidance only: %s. Move the tool manually." :
        profile.mode == contour::Mode::Guidance ? "S&D guidance only. Move the tool manually." :
        profile.checks.lowestPoint ? "S&D height armed. The lowest point of the lip follows grade. You steer and work the rest." :
        profile.mode == contour::Mode::Elevation ? "S&D elevation armed. Control tilt manually." :
        "S&D lift and tilt armed. Manual override releases tracking.",profile.reason);
    if (picked!=SIZE_MAX && !withHold && !loaderTest && !swing &&
        (profile.mode==contour::Mode::Full || profile.mode==contour::Mode::Elevation))
        Say("Tracking %s, under the blade. Manual input releases it.",TrackingName(picked).c_str());
    if (reviewed) {
        vehicle_wizard::RefreshBindings();
        if (const auto& shared=wizard.sharedInput) {
            ml->Log(MOD,"S&D shared input: machine=%s %s and %s both use %s",name.c_str(),shared->drive.c_str(),
                shared->release.c_str(),shared->input.c_str());
            Say("S&D armed. %s drives and also moves the blade, so using it turns tracking off. Check the game bindings.",
                shared->input.c_str());
        }
    }
}

// the selected stake, in stake::Design::At order; kNoStake: none (a new site starts with none). Being past the end,
// it fails every g_design.At(), so nothing indexes with it; a stale index (sticks deleted) becomes none too.
static int g_pickArea = -1; static uint32_t g_pickId = 0;   // a stick to keep selected across a rebuild (map edits)
// Resolve the pending (colour, ID) after the live design refresh.
static void ResolveNativePendingPick() {
    if (g_pickArea >= 0) {
        g_stake = independent::Index(g_design, {g_pickArea, g_pickId});
        g_pickArea = -1;
    }
}
static double g_e0 = 0, g_n0 = 0; static float g_spacing = 0.5f; static int g_radiusIdx = 2;
// ------------------------------------------------------------------ cut / fill volumes of the design (volumes.h)
static std::vector<stretches::Stretch> g_stretches; static bool g_stretchesDirty = true;
static void SaveStretches(const std::string& scratch = {});
static mapview::MapState g_map; static bool g_mapFree = false;
static slots::Mask HiddenElements() { return g_independent ? g_map.mapHide : slots::Mask{}; }
static keybind::BindingCapture g_bindingCapture;
static bool MapInView() { return g_mapOpen && !g_map.edit && !g_map.pen.kind; }
static bool CapturingBinding() { return g_mapOpen && g_map.keyEditor.Capturing(); }
// the map window's place, full screen, the folded legend and Satellite, kept in <output folder>\map_window.txt (map_window.h);
// read once, before the map is first drawn; written when they change, never mid-drag. One file per PC, guests too.
static map_window::State g_mapWinSaved; static bool g_mapWinLoaded = false; static uint64_t g_mapWinCheck = 0;
static map_window::State MapWindowNow() {
    map_window::State s; s.full = g_map.full; s.legendFolded = g_map.legendFolded; s.satellite = g_map.satellite;
    s.win = g_map.full ? g_map.winBack : g_map.win;      // full screen: the place to go back to
    s.bankW = g_map.bankW; s.bankH = g_map.bankH;
    return s;
}
// Keep an explicit volume preference across changes to the global readouts.
static std::string g_volumeUnits = "auto";
static bool g_yd3 = false;
static double VolU(double m3) { return g_yd3 ? m3 * readout::cubicYardsPerCubicMetre : m3; }
static const char* VolUnit() { return g_yd3 ? "yd\xC2\xB3" : "m\xC2\xB3"; }
static void ReadLanguage() {
    l10n::language = std::max(0, settings_spec::LanguageIndex(SettingStr("language")));
}
static void ReadUnits() {
    readout::bankPercent = settings_spec::TrimLower(SettingStr("bank units")) == "percent";
    readout::standard = settings_spec::TrimLower(SettingStr("readout units")) == "standard";
    const auto u = settings_spec::TrimLower(SettingStr("volume units"));
    if (u.find("yd") != std::string::npos || u.find("yard") != std::string::npos) g_volumeUnits = "yd3";
    else g_volumeUnits = u == "m3" ? "m3" : "auto";
    g_yd3 = g_volumeUnits == "yd3" || (g_volumeUnits == "auto" && readout::standard);
}
static vol::Job g_vol, g_volCurrent; static vol::Params g_volParams; static bool g_volOn = false; static uint64_t g_volSig = 0;
static bool g_volDetail = false;                                 // the slip's volumes: false = the short summary, Shift+volumes key shows every row
static bool g_volOrigWait = false;                              // the original estimate waits for the ground capture to finish
static uint64_t g_volSync = 0;
static bool WaitingForGround() { return (g_egOn || g_egLoading) && !coop::SharedGround(); }
static uint64_t DesignSig() {                                  // changes when any stick moves
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const void* p, size_t n) { for (size_t i = 0; i < n; i++) { h ^= ((const uint8_t*)p)[i]; h *= 1099511628211ull; } };
    for (auto& ft : g_design.f) { mix(&ft.pad, sizeof ft.pad); mix(&ft.closed, sizeof ft.closed); for (auto& q : ft.pts) { mix(&q.x, 8); mix(&q.z, 8); mix(&q.y, 8); } }   // a loop on / off (#23)
    mix(&g_padMaxEdge, 8);
    mix(&g_roadHalf, 8); mix(&g_projSig, 8); mix(&g_cutSlope, 8); mix(&g_fillSlope, 8); mix(&g_slopeReach, 8);
    return h;
}
static void VolumesKey() {
    if (g_volOn && (g_vol.Running() || DesignSig() == g_volSig)) { g_vol.Cancel(); g_volCurrent.Cancel(); g_volOn = false; g_volOrigWait = false; Say("Volumes off"); return; }
    vol::Params pr; pr.roadHalf = g_roadHalf;
    pr.cell = coop::cell; pr.density = coop::density;
    g_volSync = coop::QuantityKey();
    pr.cutSlope = g_cutSlope; pr.fillSlope = g_fillSlope; pr.maxReach = g_slopeReach;
    // the proposed surface: curved roads along their curves (proj.h), heights banked; elsewhere the game's own
    // design surface (live sticks; which feature: the mod's footprint). Copied: the job outlives this frame's design.
    auto pj = std::make_shared<proj::Projection>(g_proj);
    std::vector<int> areaOf; for (auto& ft : g_design.f) areaOf.push_back(ft.area);
    const bool live = g_live && gfn::g_ok;
    vol::Exact exact = [pj, areaOf, live](int f, double x, double z, double* y) {
        if (f < 0) return false;
        if (pj->Height(size_t(f), x, z, y)) return true;
        float h; if (!live || f >= (int)areaOf.size() || areaOf[f] < 0 || !gfn::Height(g_areas, areaOf[f], x, z, &h)) return false;
        *y = h; return true; };
    g_vol.SetExact(exact); g_volCurrent.SetExact(exact);
    pr.tolerance = g_map.tolerance; g_volParams = pr; g_volParams.remaining = true;   // the current job: what is left to do
    g_volOrigWait = false;
    if (WaitingForGround()) {
        if (!g_volCurrent.Start(g_proj.d, g_volParams, &g_design, &g_proj.sections)) { Say("Volumes: nothing to measure"); g_volOn = false; return; }
        g_vol.Cancel(); g_volOrigWait = true; g_volOn = true; g_volSig = DesignSig();
        Say("Volumes: waiting for the original ground before calculating original cut and fill");
        return;
    }
    if (!g_vol.Start(g_proj.d, pr, &g_design, &g_proj.sections)) { Say("Volumes: %s", g_vol.Result().error.empty() ? "nothing to measure" : g_vol.Result().error.c_str()); g_volOn = false; return; }
    g_volCurrent.Start(g_proj.d, g_volParams, &g_design, &g_proj.sections);
    g_volOn = true; g_volSig = DesignSig();
    Say("Volumes: measuring cut and fill against the ground...");
}
static void RefreshSyncQuantities() {
    // Contours can outlive the quantities window. Drop the old reference even
    // when the design stayed put and only the shared survey arrived.
    const auto key = coop::QuantityKey();
    static uint64_t previous = 0;
    if (previous != key) {
        g_map.cfDirty = true;
        g_map.cfSegs.clear();
        previous = key;
    }
    // Jobs span many frames. Never mix two revisions or ground sources.
    if (!g_volOn || g_volSync == key) return;
    g_vol.Cancel(); g_volCurrent.Cancel(); g_volOn = false; g_volOrigWait = false;
    if (!g_design.f.empty()) VolumesKey();
}
static void StepVolumes(uintptr_t site) {
    if (!g_volOn) return;
    DtMap m{}; const bool rect = DtMapRect(site, &m);
    auto inside = [&](float x, float z) { return !rect || (x >= m.x0 && x <= m.x1 && z >= m.z0 && z <= m.z1); };
    // the original estimate reads the captured original ground; while a capture runs the grid is half written, so it
    // waits (and a running one is dropped) and starts again when the capture is done
    if (WaitingForGround() && !g_volOrigWait) { g_vol.Cancel(); g_volOrigWait = true; }
    if (g_volOrigWait && !WaitingForGround()) {
        g_volOrigWait = false;
        vol::Params orig = g_volParams; orig.remaining = false;   // the original estimate is the whole earthwork
        if (!g_vol.Start(g_proj.d, orig, &g_design, &g_proj.sections)) Say("Volumes: %s", g_vol.Result().error.empty() ? "nothing to measure" : g_vol.Result().error.c_str());
    }
    if (g_vol.Running()) g_vol.Step([&](float x, float z, float* y) {
        return inside(x, z) && OriginalGround(x, z, y);
    }, 2000, 2.0);
    if (g_volCurrent.Running()) g_volCurrent.Step([&](float x, float z, float* y) {
        return inside(x, z) && DtGround(site, x, z, y);
    }, 2000, 2.0);
}

static void RefreshMapVolumes() {
    if (g_map.refreshVolumes) {
        const bool explicitClick = g_map.refreshExplicit;   // a tolerance change refreshes quietly; only the button speaks
        g_map.refreshVolumes = g_map.refreshExplicit = false;
        if (!g_volOn) { if (explicitClick) VolumesKey(); }   // off: the button turns volumes on and measures; a tolerance step with volumes off does nothing
        else if (DesignSig() == g_volSig) { g_volParams.tolerance = g_map.tolerance; g_volCurrent.Start(g_proj.d, g_volParams, &g_design, &g_proj.sections); }
        else if (!g_vol.Running() && !g_volOrigWait) VolumesKey();   // the design changed since: measure both again (the key's own restart)
        else if (explicitClick) Say("Volumes: not refreshed (still measuring the original, or the design changed meanwhile)");
    }
}

// ------------------------------------------------------------------ the game's sticks, live
// Found by experiment (2026-12-13, game 0.2.0 build 5c25): the game keeps its 8 stick areas (Red..Cyan) as 32-byte
// blocks {u32 mode 1 road / 0 pad, u32 next_id, Stick* begin, end, capacity} back to back in an object on the game
// thread's stack (not inside the site); each array holds the save's 24-byte records. An empty area: {1, 1, 0, 0, 0}.
// Found by a rule search of this thread's stack (the frame hook runs on the game thread), re-checked on every read.
struct Area { uint32_t mode, next; uintptr_t b, e, c; };
// The signed public build stores element counts, not end pointers. Convert
// only our copy, keeping the rest of the editing code in byte ranges.
static bool AreaRules(Area& a) {
    if (dtg::SupportedBuild()) {
        if (a.e > a.c || a.c > 1000000 || (!a.b && a.c) || a.b > UINTPTR_MAX - a.c*24) return false;
        a.e = a.b + a.e*24;
        a.c = a.b + a.c*24;
    }
    if (a.mode > 1 || a.next < 1 || a.next > 1000000) return false;
    if (!a.b) return !a.e && !a.c;
    return (a.b & 3) == 0 && a.b <= a.e && a.e <= a.c && (a.e - a.b) % 24 == 0 && (a.c - a.b) % 24 == 0 && (a.e - a.b) / 24 <= 4096;
}
// n bytes at p are committed, readable and not a guard page (reading a guard page would disarm it)
static bool Readable(uintptr_t p, size_t n) {
    MEMORY_BASIC_INFORMATION mi;
    while (n) {
        if (!VirtualQuery((void*)p, &mi, sizeof mi) || mi.State != MEM_COMMIT) return false;
        if (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;
        if (!(mi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return false;
        const uintptr_t end = (uintptr_t)mi.BaseAddress + mi.RegionSize;
        if (end - p >= n) return true;
        n -= end - p; p = end;
    }
    return true;
}
static bool AreasAt(uintptr_t p, Area* out, bool allowEmpty = false) {   // the 8 blocks at p, and every stick in them, pass the rules
    if (dtg::g_b == &dtg::kStaging && !gfn::Sane(p)) return false;
    for (int i = 0; i < 8; i++) out[i] = Area{};
    __try {
        size_t sticks = 0;
        for (int i = 0; i < 8; i++) {
            memcpy(&out[i], (void*)(p + i * 32), sizeof(Area));
            if (!AreaRules(out[i])) return false;
            const stake::Stick* s = (const stake::Stick*)out[i].b;
            if (out[i].b && !Readable(out[i].b, out[i].e - out[i].b)) return false;
            for (size_t k = 0, n = (out[i].e - out[i].b) / 24; k < n; k++) if (!stake::StickOk(s[k], out[i].next)) return false;
            sticks += (out[i].e - out[i].b) / 24;
        }
        return sticks > 0 || allowEmpty;          // a fresh search needs sticks (zeroed memory passes the rules)
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool CopySticks(const Area& a, stake::Stick* dst) {
    __try { memcpy(dst, (void*)a.b, a.e - a.b); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// Search live game frames in short slices. Retain the verified address across
// view changes, and forget it when the site/save context resets.
static __declspec(noinline) bool ReadLiveAreas(Area (&areas)[8], uintptr_t callerStack) {
    if (dtg::g_b == &dtg::kStaging) {
        const auto p = gfn::CurrentAreas();
        g_areas = p && AreasAt(p, areas, true) ? p : 0;
        return g_areas != 0;
    }
    if (g_areas && AreasAt(g_areas, areas, true)) {
        g_stickSearchNext = 0;
        return true;
    }
    g_areas = 0;
    const auto now = GetTickCount64();
    if (!g_stickSearchNext && g_stickSearchAt && now - g_stickSearchAt < 2000) return false;
    const auto* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    const auto hi = reinterpret_cast<uintptr_t>(tib->StackBase);
    if (callerStack < reinterpret_cast<uintptr_t>(tib->StackLimit) || callerStack >= hi) return false;
    const auto lo = (callerStack + 7) & ~uintptr_t(7);
    if (g_stickSearchBase != hi || !g_stickSearchNext) {
        g_stickSearchNext = lo;
        g_stickSearchBase = hi;
        g_stickSearchEmpty = false;
    }
    const double deadline = session::Now() + 1.0;
    unsigned checked = 0;
    while (true) {
        auto& next = g_stickSearchNext;
        const auto start = lo + (g_stickSearchEmpty ? dtg::g_areasOff : 0);
        next = std::max(next, start);
        if (next + sizeof areas > hi) {
            if (g_stickSearchEmpty) break;
            g_stickSearchEmpty = true;
            next = lo;
            continue;
        }
        const auto candidate = next;
        next += 8;
        if (!g_stickSearchEmpty || candidate + 0x448 + sizeof(float) <= hi) {
            if (AreasAt(candidate, areas, g_stickSearchEmpty)) {
                float gap = 0;
                if (!g_stickSearchEmpty ||
                    (gfn::Sane(candidate) && dtg::Rd(candidate + 0x448, &gap) && std::fabs(gap - .5f) <= 1e-4f)) {
                    g_areas = candidate;
                    next = 0;
                    ml->Log(MOD, "sticks: the game's 8 areas at stack+0x%llX%s",
                            (unsigned long long)(hi - candidate), g_stickSearchEmpty ? " (none planted yet)" : "");
                    return true;
                }
            }
        }
        if (++checked % 32 == 0 && session::Now() >= deadline) return false;
    }
    g_stickSearchNext = 0;
    g_stickSearchAt = now;
    return false;
}
// The design from the game's own sticks.
static __declspec(noinline) bool LiveSticks(stake::Design* d, uint64_t* sig, coop::Frame* sync = nullptr) {
    Area a[8] = {};
    if (!ReadLiveAreas(a, reinterpret_cast<uintptr_t>(_AddressOfReturnAddress()) + 8)) return false;
    uint64_t h = 1469598103934665603ull;                     // FNV-1a over the blocks and the sticks: rebuild on change
    auto mix = [&](const void* v, size_t n) { for (size_t i = 0; i < n; i++) { h ^= ((const uint8_t*)v)[i]; h *= 1099511628211ull; } };
    static std::vector<stake::Stick> st[8];                   // kept: no allocation per frame
    for (int i = 0; i < 8; i++) {
        st[i].resize((a[i].e - a[i].b) / 24);
        if (!st[i].empty() && !CopySticks(a[i], st[i].data())) { g_areas = 0; return false; }
        mix(&a[i].mode, 8); mix(st[i].data(), st[i].size() * 24);
    }
    if (sync) {
        unsigned roads = 0;
        for (int i = 0; i < 8; ++i) if (a[i].mode) roads |= 1u << i;
        sync->Live(st, roads, h);
#ifdef SURVEY_CREW_LAB
        if (crewlab::open) crewlab::Observe(st, roads, h);
#endif
    }
    mix(&stake::g_padMaxEdge, 8);                             // pad max edge m: the pads' triangles change
    {   // a loop colour whose sticks are all new (every stick of it deleted, then a new road planted): an ordinary road.
        // Not while a load settles (g_pruneAt): the sticks read then may still be the last save's.
        bool dropped = false, rpDropped = false;
        for (int i = 0; i < 8 && !g_pruneAt && !coop::viewing; i++) {
            if (g_loops.on[i] && a[i].mode != 0 && !st[i].empty() && loop::StaleIds(g_loops.ids[i], st[i].data(), st[i].size())) {
                g_loops.on[i] = false; g_loops.ids[i].clear(); dropped = true;
                ml->Log(MOD, "loop road: %s has none of its loop's sticks left: an ordinary road again", stake::kStickCol[i]);
            }
            if (g_roadPaths.col[i].manual && a[i].mode != 0 && !st[i].empty() && roadpath::StaleIds(g_roadPaths.col[i], st[i].data(), st[i].size())) {
                g_roadPaths.col[i] = roadpath::ColourPath{}; rpDropped = true;
                ml->Log(MOD, "road pathing: %s has none of its sticks left: auto-pathing again", stake::kStickCol[i]);
            }
        }
        if (dropped) SaveLoops();
        if (rpDropped) SaveRoadPaths();
    }
    // Include list boundaries. Unlinking the last point of a manual chain
    // can leave the exact same flattened IDs while changing the route.
    auto mixIds = [&](const std::vector<uint32_t>& ids) {
        const uint32_t count = uint32_t(ids.size());
        mix(&count, sizeof count);
        mix(ids.data(), ids.size() * sizeof(uint32_t));
    };
    for (int i = 0; i < 8; i++) {                             // loop roads (loop.h) & manual road paths (roadpath.h)
        const uint8_t on = g_loops.on[i]; mix(&on, 1);
        if (on) mixIds(g_loops.ids[i]);
        const auto& rp = g_roadPaths.col[i];
        const uint8_t man = rp.manual ? 1 : 0; mix(&man, 1);
        if (man) {
            const uint32_t nc = uint32_t(rp.chains.size()); mix(&nc, 4);
            for (const auto& c : rp.chains) {
                const uint8_t fl = (c.closed ? 1 : 0) | (c.capStart ? 2 : 0) | (c.capEnd ? 4 : 0);
                mix(&fl, 1); mix(&c.tieStartId, 4); mix(&c.tieEndId, 4);
                mixIds(c.ids);
            }
            mixIds(rp.unlinked);
        }
    }
    if (h == *sig) return true;                               // unchanged: the design built last time stands
    stake::Design t; t.file = "the game (live)";              // road order and pad shapes: only when a stick changed
    for (int i = 0; i < 8; i++)
        stake::AddLiveArea(t, *d, i, a[i].mode == 0, st[i].data(), st[i].size(),
                           (!g_roadPaths.col[i].manual && g_loops.on[i] && a[i].mode != 0) ? &g_loops.ids[i] : nullptr,
                           (g_roadPaths.col[i].manual && a[i].mode != 0) ? &g_roadPaths.col[i] : nullptr);
    *sig = h; *d = std::move(t);
    return true;
}

// ------------------------------------------------------------------ editing the game's sticks
// Writes straight into the live records: a stick's height is base + steps x 0.02 m, as the game's own F / scroll
// sets it, so an edit changes steps and mark and keeps base. Every edit first keeps the old values for undo.
using undo::Was;                                           // undo.h: one stick as it was; added / removed / road
static undo::Stack g_undo;                                 // newest last; cap = setting `undo steps`; cleared on a new load
static undo::Stack g_redo;                                 // what undo took back: cleared by any new edit, and with g_undo
// every edit's undo step goes through PushUndo: a new user action clears redo. While an UndoGroup is open the entries
// are collected and pushed as ONE step (one undo) when the outermost group ends. label: exact; verb: "Move" -> "Move 5 sticks (Red)"
struct UndoGroup {
    static int& Depth() { static int d = 0; return d; }
    static undo::Step& Steps() { static undo::Step s; return s; }
    static std::string& Label() { static std::string l; return l; }
    explicit UndoGroup(const char* label) { if (Depth()++ == 0) { Steps().clear(); Label() = label ? label : ""; } }
    UndoGroup(const UndoGroup&) = delete; UndoGroup& operator=(const UndoGroup&) = delete;
    void Rename(const std::string& label) { Label() = label; }   // the real name is known only at the end (a ramp's ends, a count)
    ~UndoGroup() {
        if (--Depth() > 0) return;                            // nested: joins the outer group
        undo::Step s = undo::Normalize(std::move(Steps())); Steps().clear();
        if (s.empty()) return;
        std::string lab = Label().empty() ? undo::Describe("Edit", s) : Label();
        g_redo.Clear();
        g_undo.Push(std::move(s), std::move(lab));
    }
};
static void PushUndo(undo::Step s, const std::string& label) {
    if (UndoGroup::Depth() > 0) { for (auto& w : s) UndoGroup::Steps().push_back(std::move(w)); return; }
    if (s.empty()) return;
    g_redo.Clear();
    g_undo.Push(std::move(s), label);
}
static void PushUndoV(undo::Step s, const char* verb) { const std::string l = undo::Describe(verb, s); PushUndo(std::move(s), l); }
static int StickCount(int area);
static void SaveRadii(const std::string& scratch = {});
static void SaveBank(const std::string& scratch = {});
static Was Removed(int area, int idx, const stake::Stick& old, int road = -1) {
    Was w{area, idx, old, false, true, road};
    stake::P q{}; q.id = old.id;
    w.radius = ChosenR(area, 0, q);
    w.bank = ChosenBank(area, 0, q);
    w.grade = GradeSetting(BendKey(area, 0, q));
    w.gradeRadius = GradeRadiusSetting(BendKey(area, 0, q));
    w.from = g_map.ramp.area == area && g_map.ramp.from == old.id;
    w.to = g_map.ramp.area == area && g_map.ramp.to == old.id;
    return w;
}
static void RestoreBend(const Was& w, uint32_t id) {
    stake::P q{}; q.id = w.old.id;
    const auto old = BendKey(w.area, 0, q);
    q.id = id;
    const auto key = BendKey(w.area, 0, q);
    if (w.radius > 0) { g_radius.erase(old); g_radius[key] = w.radius; }
    if (w.grade >= 0 || w.gradeRadius >= 0) {
        SetGradeChoice(old, {});
        SetGradeChoice(key, {w.grade, w.gradeRadius});
    }
    if (w.bank >= 0) { g_bankE.erase(old); g_bankE[key] = w.bank; }
    if (w.from || w.to) ramp::Put(g_map.ramp, w.area, id, w.to);
}
#include "guest_edit.h"
static bool StickPtr(int area, int idx, stake::Stick** out) {
    if (!g_areas || area < 0 || area > 7 || idx < 0) return false;
    Area a[8] = {};
    if (!EditAreas(g_areas, a, true)) return false;
    if ((size_t)idx >= (a[area].e - a[area].b) / 24) return false;
    *out = (stake::Stick*)a[area].b + idx;
    return true;
}
// Direct writes: name the colour, so a host's game also sends it to the guests (gfn::Share).
static bool WriteMark(stake::Stick* s, float mark, int32_t steps) {
    __try { s->steps = steps; s->mark = mark; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool PokeMark(int area, stake::Stick* s, float mark, int32_t steps) {
    if (guest_edit::planning) {
        stake::Stick value = *s;
        value.steps = steps;
        value.mark = mark;
        return guest_edit::planning->Write(area,s,value);
    }
    if (dtg::g_b == &dtg::kStaging && !gfn::Sane(g_areas)) return false;
    if (!WriteMark(s, mark, steps)) return false;
    gfn::Share(g_areas, area);
    return true;
}
static bool PeekStick(const stake::Stick* s, stake::Stick* out) {
    __try { *out = *s; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool WriteStick(stake::Stick* s, const stake::Stick& v) {   // place and height; the id stays the game's
    __try { s->x = v.x; s->z = v.z; s->mark = v.mark; s->base = v.base; s->steps = v.steps; return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool PokeStick(int area, stake::Stick* s, const stake::Stick& v) {
    if (guest_edit::planning) return guest_edit::planning->Write(area,s,v);
    if (dtg::g_b == &dtg::kStaging && !gfn::Sane(g_areas)) return false;
    if (!WriteStick(s, v)) return false;
    gfn::Share(g_areas, area);
    return true;
}
// move a stick (area, index in the game's order) to x, z and, when height is finite, that height; one undo step
// Host authority stays separate from guest request planning and private geometry.
static ToolAccess CurrentToolAccess() {
    int player = -1; // An online session may not have assigned a number yet.
    const bool online = ml->version >= 5 && ml->Session && ml->Session(&player);
    return {online, player, coop::viewing};
}
static bool Guest() { return !CurrentToolAccess().EditGameStakes(); }
static bool g_importBusy = false;                         // a shared design being planted: no other edits till it ends
static bool g_clearBusy = false;                          // CLEAR ALL pulling sticks over frames: likewise
static bool CanEdit() {
    if (g_independent) { Say("Game stake editing is disabled in S&D projects"); return false; }
    if (ZeroTrial()) { Say("Zero stakes: the temporary road is read-only"); return false; }
    if (g_importBusy) { Say("Stick editing: wait, a design is being imported"); return false; }
    if (g_clearBusy) { Say("Stick editing: wait, the sticks are being cleared"); return false; }
    if (guest_edit::planning || !Guest()) return true;
    Say("Stick editing: only the host can edit sticks in multiplayer");
    return false;
}
static unsigned g_lockedColours = 0;                      // colours the map may not edit (bit = area), kept per save
static bool Locked(int area) { return area >= 0 && area < 8 && ((g_lockedColours >> area) & 1); }
// true (and said) when the colour is locked: the one gate every stick edit goes through, map, keys and radial menu alike
static bool RefuseLocked(int area, const char* what) {
    if (!Locked(area)) return false;
    Say("%s refused: %s is locked (right-click its name in the map's legend to unlock)", what, stake::kStickCol[area]);
    return true;
}
// Reuse validation within a synchronous batch of non-structural edits. An edit
// through the game can move an array, so discard the view before every pull/plant.
struct StickBatch {
    Area areas[8]{};
    bool ready = false;
    bool Find(int area, int hint, uint32_t id, int& index, stake::Stick*& p, stake::Stick& current) {
        if (!g_areas || area < 0 || area >= 8) return false;
        if (!ready) ready = EditAreas(g_areas, areas, true);
        if (!ready) return false;
        const Area& a = areas[area];
        const int count = int((a.e - a.b) / sizeof(stake::Stick));
        auto match = [&](int k) {
            if (k < 0 || k >= count) return false;
            p = reinterpret_cast<stake::Stick*>(a.b) + k;
            if (!PeekStick(p, &current) || (id && current.id != id)) return false;
            index = k;
            return true;
        };
        if (match(hint)) return true;
        if (id) for (int k = 0; k < count; ++k) if (match(k)) return true;
        return false;
    }
};
// the index of stick id in an area, trying idx first (the list shifts when the game adds or pulls one); -1 if gone
static int FindStick(int area, int idx, uint32_t id) {
    StickBatch batch;
    stake::Stick* p; stake::Stick cur;
    return batch.Find(area, idx, id, idx, p, cur) ? idx : -1;
}
// the game's minimum gap between sticks (its [sticks] rules at areas+0x448; gap.h's 0.5 m when not readable)
static double MinGap(double fallback = gap::kDefault) {
    float v = 0;
    if (g_areas && dtg::Rd(g_areas + 0x448, &v) && v > 0.05f && v < 5.0f) return v;
    return fallback;
}
// every stick of all 8 colours but one (area, id), where it is now: what the gap is kept from
static std::vector<gap::Pt> OtherSticks(int area, uint32_t id, std::vector<int>* areas = nullptr, unsigned skip = 0) {
    std::vector<gap::Pt> out;
    Area a[8] = {};
    if (!g_areas || !EditAreas(g_areas, a, true)) return out;
    for (int ar = 0; ar < 8; ar++)
        for (size_t k = 0, n = (skip >> ar) & 1 ? 0 : (a[ar].e - a[ar].b) / 24; k < n; k++) {
            stake::Stick s{};
            if (!PeekStick((stake::Stick*)a[ar].b + k, &s) || (ar == area && s.id == id)) continue;
            out.push_back({s.x, s.z});
            if (areas) areas->push_back(ar);
        }
    return out;
}
static bool g_moveSaid = false;                            // MoveStick said why it refused (callers add nothing)
static std::string g_gapNote;                              // MoveStick pushed the stick out to the gap: callers append it
// moves one stick in place (a poke; the game only checks the gap when planting). nudge: a drag / move here, pushed out
// to the game's minimum gap from every other stick; else (the snaps, which must land on their spot) refused there.
// *outX / *outZ: where it went.
static bool MoveStick(int area, int idx, double x, double z, double height, uint32_t id = 0, bool nudge = true,
                      double* outX = nullptr, double* outZ = nullptr, bool skipGap = false) {   // skipGap: a batch move checked the gap already (selection.h PlanMove)
    g_moveSaid = false; g_gapNote.clear();
    if (!CanEdit() || RefuseLocked(area, "Move")) return false;
    if ((idx = FindStick(area, idx, id)) < 0) return false;
    stake::Stick* p; stake::Stick cur;
    if (!StickPtr(area, idx, &p) || !PeekStick(p, &cur)) return false;
    if (!std::isfinite(x) || !std::isfinite(z) || std::fabs(x) >= 1e5 || std::fabs(z) >= 1e5) return false;
    if (std::isfinite(height) && std::fabs(height) >= 1e4) return false;
    if (!skipGap) {
        std::vector<int> ar;
        const auto others = OtherSticks(area, cur.id, &ar);
        const double mg = MinGap(); int hit = -1;
        const gap::Result gr = gap::Keep(others, mg, nudge, &x, &z, &hit);
        const char* nearCol = hit >= 0 ? stake::kStickCol[ar[size_t(hit)] & 7] : "another";
        if (gr == gap::Refused) {
            if (hit >= 0) Say("Move refused: within %.2f %s of a %s stick. The game keeps sticks %.1f %s apart (it could not plant this one back)",
                              readout::Length(std::hypot(x - others[size_t(hit)].x, z - others[size_t(hit)].z)), readout::Unit(), nearCol, readout::Length(mg), readout::Unit());
            else Say("Move refused: no room %.1f %s from every other stick there (the game's minimum gap)", readout::Length(mg), readout::Unit());
            g_moveSaid = true;
            return false;
        }
        if (gr == gap::Moved) {
            char t[128]; snprintf(t, sizeof t, " (kept %.1f %s from a %s stick: the game's minimum gap)", readout::Length(mg), readout::Unit(), nearCol);
            g_gapNote = t;
            if (session::record) evidence::Event("gap", evidence::Object{}.Add("area", area).Add("id", cur.id).Add("near_area", hit >= 0 ? ar[size_t(hit)] : -1).Add("min_gap", mg));
        }
    }
    if (outX) *outX = x;
    if (outZ) *outZ = z;
    stake::Stick v = cur; v.x = float(x); v.z = float(z);
    if (std::isfinite(height)) { v.steps = (int32_t)std::lround((height - cur.base) / 0.02); v.mark = cur.base + v.steps * 0.02f; }
    if (v.x == cur.x && v.z == cur.z && v.steps == cur.steps && v.mark == cur.mark) {
        if (!skipGap) Say("Already there. No change.");
        g_moveSaid = true;
        return false;
    }
    if (!PokeStick(area, p, v)) return false;
    // the game keeps road order / pad triangles / grade grid from before the move until something rebuilds them
    if (v.x != cur.x || v.z != cur.z) RebuildEditedArea(area);
    g_pickArea = area; g_pickId = cur.id;
    if (session::record) {
        auto point = [](const stake::Stick& s) {
            return evidence::Object{}.Add("x", s.x).Add("y", s.mark).Add("z", s.z);
        };
        evidence::Event("move", evidence::Object{}.Add("area", area).Add("id", cur.id)
            .Add("before", point(cur)).Add("after", point(v)));
    }
    PushUndoV({{area, idx, cur}}, "Move");
    return true;
}
// one height to set: the stick by colour, its index in the game's list (P::idx, never the shown number n) and its
// id (checked; the stick is found by id when the list has shifted)
struct HeightTo { int area, idx; uint32_t id; double y; };
static HeightTo To(int area, const stake::P& q, double y) { return {area, q.idx, q.id, y}; }
// set sticks to heights, snapped to the game's 0.02 m steps; one undo step
static int SetHeights(const std::vector<HeightTo>& to, bool ramp = false, const std::string& label = std::string()) {
    if (!CanEdit()) return 0;
    std::vector<Was> undo; int n = 0, lockedN = 0;
    StickBatch batch;
    for (auto& t : to) {
        if (t.idx < 0) continue;                              // not a game stick
        if (Locked(t.area)) { if (!lockedN++) RefuseLocked(t.area, "Height edit"); continue; }
        int idx;
        stake::Stick* p; stake::Stick cur;
        if (!batch.Find(t.area, t.idx, t.id, idx, p, cur)) continue;
        if (!std::isfinite(t.y) || std::fabs(t.y) >= 1e4) continue;
        int32_t steps = (int32_t)std::lround((t.y - cur.base) / 0.02);
        float mark = cur.base + steps * 0.02f;
        if (steps == cur.steps) continue;
        if (PokeMark(t.area, p, mark, steps)) {
            undo.push_back({t.area, idx, cur}); undo.back().ramp = ramp; n++;
            if (session::record && !ramp) evidence::Event("height", evidence::Object{}
                .Add("area", t.area).Add("id", cur.id).Add("before_m", cur.mark).Add("after_m", mark));
        }
    }
    if (!undo.empty()) { if (label.empty()) PushUndoV(std::move(undo), ramp ? "Ramp" : "Height"); else PushUndo(std::move(undo), label); }
    return n;
}
static int GradeHeights(const stake::Feature& ft, const std::vector<HeightTo>& to, bool marked, double grade, const std::string& label = std::string()) {
    const int changed = SetHeights(to, true, label);
    // Read back the entire road once, including the endpoints and ungraded legs.
    Area areas[8]{};
    bool complete = g_areas && ft.area >= 0 && ft.area < 8 && EditAreas(g_areas, areas, true);
    double error = 0;
    std::map<uint32_t, double> target;
    for (const auto& t : to) target[t.id] = t.y;
    std::vector<stretches::Point> readback;
    std::string profile = "[";
    bool untouched = true;
    for (const auto& q : ft.pts) {
        if (!complete) break;
        const auto& a = areas[ft.area];
        stake::Stick v{};
        if (q.idx < 0 || size_t(q.idx) >= (a.e - a.b) / sizeof(v) ||
            !PeekStick(reinterpret_cast<const stake::Stick*>(a.b) + q.idx, &v) || v.id != q.id) {
            complete = false; break;
        }
        readback.push_back({q.id, v.x, v.z, v.mark});
        auto it = target.find(q.id);
        if (it == target.end()) untouched &= v.mark == q.y;
        else error = std::max(error, std::fabs(v.mark - it->second));
        if (profile.size() > 1) profile += ',';
        profile += evidence::Object{}.Add("id", q.id).Add("x", v.x).Add("z", v.z)
            .Add("before_m", q.y).Add("after_m", v.mark).Json();
    }
    const bool verified = complete && untouched && !to.empty() && error <= 0.0101;
    const auto& rm = g_map.ramp;
    if (verified) {
        long a = marked ? ramp::Find(ft.pts, rm.from) : 0, b = marked ? ramp::Find(ft.pts, rm.to) : long(ft.pts.size())-1;
        if (a >= 0 && b >= 0) {
            const int step = a <= b ? 1 : -1;
            stretches::Stretch stretch{ft.area, ft.pts[a].id, ft.pts[b].id, grade * 100, "", false, {}};
            char text[128]; const char tag = ft.name.empty() ? '?' : ft.name[0];
            snprintf(text, sizeof text, "Ramp %c%d-%c%d %+.1f %%", tag, ft.pts[a].n, tag, ft.pts[b].n, stretch.gradePct);
            stretch.label = text;
            for (long i=a;;i+=step) { stretch.points.push_back(readback[size_t(i)]); if(i==b) break; }
            if (stretches::Replace(g_stretches, std::move(stretch))) SaveStretches();   // overlapping older ones replaced; an identical one not doubled
        }
    }
    if (!session::record) return changed;
    evidence::Event("ramp", evidence::Object{}.Add("count", changed).Add("marked", marked)
        .Add("area", ft.area).Add("from", marked ? rm.from : 0).Add("to", marked ? rm.to : 0)
        .Add("complete", complete).Add("untouched", untouched).Raw("profile", profile + "]")
        .Add("grade_pct", grade * 100).Add("max_error_m", error).Add("verified", verified));
    session::ramped = marked && changed && verified;
    return changed;
}
static int ModeOf(int area) {                                 // 0 pad, 1 road, -1 unknown: what a colour is now
    for (auto& ft : g_design.f) if (ft.area == area && !ft.pts.empty()) return ft.pad ? 0 : 1;
    return -1;
}
// undo (redo = false) or redo the newest step: the same code both ways, through undo.h's UndoTop with the other stack
static undo::Overrides BendValues() { return {g_radius, g_bankE, g_gradeM, g_gradeRadiusM}; }
static Was SegmentWidthState(int area, uint32_t a, uint32_t b) {
    Was state{area, -1, {}};
    state.kind = Was::SegmentWidthEdit;
    state.old.id = a;
    state.segmentEnd = b;
    const auto sides = bank::LegSides(g_roadWidths, area, a, b, 0);
    state.width = sides.total;
    state.widthShift = sides.shift;
    return state;
}
static uint64_t HistoryKey(const Was& w) {
    stake::P q{}; q.id = w.old.id;
    return w.fileKey ? w.fileKey : BendKey(w.area, 0, q);
}
struct BendHistory {
    Was before;
    const char* label;
    BendHistory(int area, size_t fi, const stake::P& q, const char* name)
        : before{area, q.idx, {}}, label(name) {
        before.kind = Was::BendEdit;
        before.old.id = q.id;
        if (!g_live || area < 0 || !q.id) before.fileKey = BendKey(area, fi, q);
        BendValues().Read(before, HistoryKey(before));
    }
    ~BendHistory() {
        Was now = before;
        BendValues().Read(now, HistoryKey(before));
        if (before.radius != now.radius || before.bank != now.bank ||
            before.grade != now.grade || before.gradeRadius != now.gradeRadius)
            PushUndo({before}, label);
    }
};
static Was LoopState(int area) {
    Was w{area, -1, {}};
    w.kind = Was::LoopEdit;
    w.loopOn = g_loops.on[area];
    w.order = g_loops.ids[area];
    return w;
}
static Was RoadPathState(int area) {
    Was w{area, -1, {}};
    w.kind = Was::RoadPathEdit;
    w.roadPath = g_roadPaths.col[area];
    w.loopOn = g_loops.on[area];
    w.order = g_loops.ids[area];
    return w;
}
static void ChangeRoadPath(int area, roadpath::ColourPath next, const char* label) {
    if (area < 0 || area > 7) return;
    if (next == g_roadPaths.col[area] && (!next.manual || !g_loops.on[area])) return;
    PushUndo({RoadPathState(area)}, label);
    g_roadPaths.col[area] = std::move(next);
    if (g_roadPaths.col[area].manual && g_loops.on[area]) { g_loops.on[area] = false; g_loops.ids[area].clear(); SaveLoops(); }
    SaveRoadPaths();
}
static void SeedRoadPathIfNeeded(int area, roadpath::ColourPath& cp) {
    if (cp.manual) return;
    std::vector<uint32_t> ids;
    bool closed = false;
    for (const auto& ft : g_design.f) {
        if (ft.area != area || ft.pad || ft.unlinked) continue;
        closed = ft.closed;
        for (const auto& q : ft.pts) if (q.id) ids.push_back(q.id);
        break;
    }
    roadpath::SeedFromOrder(cp, ids, closed);
}
static int g_loopOffArea = -1; // second press opens the loop
static void ChangeLoop(int area, bool on, std::vector<uint32_t> ids, const char* label) {
    if (on == g_loops.on[area] && ids == g_loops.ids[area]) return;
    PushUndo({LoopState(area)}, label);
    g_loops.on[area] = on;
    g_loops.ids[area] = std::move(ids);
    SaveLoops();
}
// The native plant appends one record (id = previous next_id) and may
// reallocate its vector. Validate the new record in that colour alone:
// an unrelated unreadable colour must not hide an accepted plant.
enum class PlantResult { Refused, Tracked, Untracked };
static PlantResult PlantRecord(const gfn::StickOp& op, Was& added) {
    Area before[8]{};
    if (op.area > 7 || !g_areas || !EditAreas(g_areas, before, true)) return PlantResult::Refused;
    const auto& old = before[op.area];
    const size_t bytes = old.e - old.b;
    if (!EditOperation(op)) return PlantResult::Refused;
    Area now{};
    stake::Stick last{};
    if (!EditArea(op.area,now) ||
        now.next != old.next+1 || now.e-now.b != bytes+sizeof(last) || !Readable(now.b, now.e-now.b) ||
        !PeekStick((const stake::Stick*)(now.b+bytes), &last) || !stake::StickOk(last, now.next) ||
        last.id != old.next || last.x != op.x || last.z != op.z || last.mark != op.y || last.base != op.y || last.steps)
        return PlantResult::Untracked;
    added = Was{op.area, int(bytes/sizeof(last)), last, true};
    return PlantResult::Tracked;
}
static void WarnUntracked(const char* action, int area, bool newEdit = true) {
    if (newEdit) g_redo.Clear();
    g_pickArea = -1; g_liveSig = 0;
    Say("%s stopped. The game accepted a %s stick with an unknown ID. Please check that colour. Undo cannot track this stick.",
        action, stake::kStickCol[area & 7]);
}
// Native Grade Sticks can change the layout between a mod edit and Undo.
// Validate the final positions as a group, before popping either stack.
static bool NativeUndoReady(const undo::Step& step, const char* action) {
    if (std::all_of(step.begin(), step.end(), [](const Was& w) { return w.fileKey != 0; })) return true;
    auto unavailable = [&] { Say("%s: needs live sticks (the step is kept)", action); return false; };
    Area areas[8]{};
    if (!g_live || !g_areas || !EditAreas(g_areas, areas, true)) return unavailable();
    std::map<std::pair<int, uint32_t>, const Was*> edits;
    unsigned changeMode = 0;
    bool restoring = false;
    for (const auto& w : step) {
        if (w.kind != Was::StickEdit) continue;
        if (w.area < 0 || w.area >= 8 || !w.old.id) return unavailable();
        if (w.removed) {
            if (w.road >= 0 && w.road != int(areas[w.area].mode)) changeMode |= 1u << w.area;
        } else {
            edits[{w.area, w.old.id}] = &w;
            restoring |= !w.added;
        }
    }
    if (!restoring && !changeMode) return true;
    std::vector<gap::Pt> stationary, moving;
    for (int area = 0; area < 8; ++area) {
        const auto& a = areas[area];
        for (size_t i = 0; i < (a.e - a.b) / sizeof(stake::Stick); ++i) {
            stake::Stick s{};
            if (!PeekStick(reinterpret_cast<const stake::Stick*>(a.b) + i, &s)) return unavailable();
            const auto it = edits.find({area, s.id});
            const auto* w = it == edits.end() ? nullptr : it->second;
            if (w && w->added) continue; // pulled first, including complete import replacements
            if (changeMode & (1u << area)) {
                Say("%s kept. %s has changed type. Restore its previous Road/Pad type before retrying.", action, stake::kStickCol[area]);
                return false;
            }
            if (w && (s.x != w->old.x || s.z != w->old.z)) moving.push_back({w->old.x, w->old.z});
            else stationary.push_back({s.x, s.z});
        }
    }
    const double gap = MinGap();
    for (const auto& target : moving) {
        for (const auto& p : stationary) {
            const double dx = p.x - target.x, dz = p.z - target.z;
            if (dx*dx + dz*dz < gap*gap) {
                Say("%s kept. A stick is within %.2f %s of the target. Free the spot and try again.", action, readout::Length(gap), readout::Unit());
                return false;
            }
        }
        stationary.push_back(target);
    }
    return true;
}
static void UndoRedo(bool redo) {
    const char* what = redo ? "redo" : "undo";
    undo::Stack& stack = redo ? g_redo : g_undo;
    undo::Stack* other = redo ? &g_undo : &g_redo;
    if (!CanEdit()) return;
    if (stack.Empty()) {
        if (session::record) evidence::Event(redo ? "redo_empty" : "undo_empty");
        Say(redo ? "Nothing to redo" : "Nothing to undo"); return;
    }
    for (const auto& w : stack.At(stack.Size() - 1)) if (RefuseLocked(w.area, redo ? "Redo" : "Undo")) return;
    if (!NativeUndoReady(stack.At(stack.Size() - 1), redo ? "Redo" : "Undo")) return;
    bool rebuild[8] = {};
    struct Ops {                                              // undo.h's UndoTop: the order, refused plants kept, the id remap
        bool* rebuild;
        bool verified = true, radii = false, banks = false, loops = false, roadPaths = false;
        std::vector<Was> refused;                             // plants the game refused (named in the message)
        StickBatch batch;
        int blockedArea = -1;
        bool Pull(const Was& w) {                             // a stick the mod planted: pull it through the game
            batch.ready = false;
            gfn::StickOp op; op.area = uint8_t(w.area); op.kind = gfn::kPull; op.id = w.old.id;
            verified = false; // no position readback for removal
            if (!EditOperation(op)) return false;
            // Before captured the inverse. Drop the old ID's choices even if
            // the player makes a new edit and never redoes this replacement.
            const auto key = HistoryKey(w);
            radii |= g_radius.count(key) != 0;
            banks |= g_bankE.count(key) || g_gradeM.count(key) || g_gradeRadiusM.count(key);
            BendValues().Write(Was{}, key);
            return true;
        }
        bool Plant(const Was& w, uint32_t* id) {              // a stick the mod pulled: plant it back (a new id)
            batch.ready = false;
            // A pull in this replacement may have been refused after preflight.
            Area area{};
            if (w.road >= 0 && (!EditArea(w.area,area) ||
                (area.b != area.e && int(area.mode) != w.road))) {
                blockedArea = w.area;
                return false;
            }
            gfn::StickOp op; op.area = uint8_t(w.area); op.kind = gfn::kPlant; op.x = w.old.x; op.z = w.old.z; op.y = w.old.mark;
            Was added{};
            const auto result = PlantRecord(op, added);
            if (result == PlantResult::Refused) { refused.push_back(w); return false; }
            verified = false; // replants receive new IDs and bases
            if (result == PlantResult::Untracked) return true; // id remains zero: no retry or guessed inverse
            if (w.road >= 0) { gfn::StickOp m; m.area = uint8_t(w.area); m.kind = gfn::kMode; m.road = uint8_t(w.road); EditOperation(m); }
            *id = added.old.id;
            RestoreBend(w, *id);
            loops |= loop::Remap(g_loops, w.area, w.old.id, *id);   // a loop: back in its old slot (#11)
            roadPaths |= roadpath::Remap(g_roadPaths, w.area, w.old.id, *id);
            banks |= RemapRoadWidths(w.area, w.old.id, *id);
            if (session::record) evidence::Event("replant", evidence::Object{}.Add("area", w.area)
                .Add("old_id", w.old.id).Add("id", *id).Add("radius", w.radius).Add("bank", w.bank));
            radii |= w.radius > 0; banks |= w.bank >= 0 || w.grade >= 0 || w.gradeRadius >= 0;
            return true;
        }
        bool Before(const Was& w, Was* b) {                   // the entry that redoes w: the stick as it is now
            if (w.kind == Was::LoopEdit) { *b = LoopState(w.area); return true; }
            if (w.kind == Was::RoadPathEdit) { *b = RoadPathState(w.area); return true; }
            if (w.kind == Was::SegmentWidthEdit) { *b = SegmentWidthState(w.area, w.old.id, w.segmentEnd); return true; }
            if (w.kind == Was::BendEdit) { *b = w; BendValues().Read(*b, HistoryKey(w)); return true; }
            stake::Stick* p; stake::Stick cur; int idx;
            if (!batch.Find(w.area, w.idx, w.old.id, idx, p, cur)) return false;
            if (w.added) *b = Removed(w.area, idx, cur, int(batch.areas[w.area].mode));
            else { *b = w; b->idx = idx; b->old = cur; }
            return true;
        }
        bool Restore(const Was& w) {                          // by id: the game may have added or deleted sticks since
            if (w.kind == Was::SegmentWidthEdit) {
                if (w.width > 0) bank::SetLegWidth(g_roadWidths, w.area, w.old.id, w.segmentEnd, {w.width, w.widthShift});
                else g_roadWidths.erase(bank::RoadWidthKey(w.area, w.old.id, w.segmentEnd));
                banks = true;
                return true;
            }
            if (w.kind == Was::LoopEdit) {
                g_loopOffArea = -1;
                g_loops.on[w.area] = w.loopOn;
                g_loops.ids[w.area] = w.order;
                loops = true;
                return true;
            }
            if (w.kind == Was::RoadPathEdit) {
                g_roadPaths.col[w.area] = w.roadPath;
                g_loops.on[w.area] = w.loopOn;
                g_loops.ids[w.area] = w.order;
                roadPaths = true;
                loops = true;
                return true;
            }
            if (w.kind == Was::BendEdit) {
                int idxChecked; stake::Stick* checked; stake::Stick current;
                if (!w.fileKey && !batch.Find(w.area, w.idx, w.old.id, idxChecked, checked, current)) return false;
                BendValues().Write(w, HistoryKey(w));
                radii = banks = true;
                return true;
            }
            stake::Stick* p; stake::Stick cur;
            int idx;
            if (!batch.Find(w.area, w.idx, w.old.id, idx, p, cur) || !PokeStick(w.area, p, w.old)) return false;
            if (session::record) {
                stake::Stick v{};
                verified &= PeekStick(p, &v) && v.id == w.old.id && v.x == w.old.x && v.z == w.old.z &&
                    v.mark == w.old.mark && v.base == w.old.base && v.steps == w.old.steps;
            }
            if (cur.x != w.old.x || cur.z != w.old.z) rebuild[w.area & 7] = true;
            return true;
        }
    } ops{rebuild};
    int keepArea = -1; uint32_t keepId = 0;                   // the selected stick, by id: a re-sorted road moves its index
    { size_t fi, pi; if (g_design.At(g_stake, &fi, &pi) && g_design.f[fi].area >= 0) { keepArea = g_design.f[fi].area; keepId = g_design.f[fi].pts[pi].id; } }
    const auto first = stack.At(stack.Size() - 1).front();
    const bool wasRamp = first.ramp;
    const undo::Result r = undo::UndoTop(stack, ops, other);
    if (ops.radii) SaveRadii();
    if (ops.loops) SaveLoops();
    if (ops.roadPaths) SaveRoadPaths();
    if (ops.banks) SaveBank();
    if (session::record) {
        const bool verified = ops.verified && r.back && !r.kept && !r.gone;
        evidence::Event(what, evidence::Object{}.Add("source", wasRamp ? "ramp" : "edit").Add("label", r.label)
            .Add("area", first.area).Add("id", first.old.id).Add("restored_m", first.old.mark)
            .Add("back", r.back).Add("kept", r.kept).Add("gone", r.gone).Add("verified", verified));
        if (!redo) session::undone = verified && wasRamp;
    }
    for (int a = 0; a < 8; a++) if (rebuild[a]) RebuildEditedArea(a);
    if (r.untrackedArea >= 0) { WarnUntracked(redo ? "Redo" : "Undo", r.untrackedArea, false); return; }
    // read the sticks again now: later this frame the map prunes ramp marks against g_design (a replant's new id)
    // and follows the selected stick's colour
    if (g_live) {
        LiveSticks(&g_design, &g_liveSig);
        if (keepArea >= 0) {
            size_t i = 0, found = kNoStake;
            for (auto& ft : g_design.f) for (auto& q : ft.pts) { if (ft.area == keepArea && q.id == keepId) found = i; i++; }
            g_stake = found;
        } else if (g_stake >= g_design.Stakes()) g_stake = kNoStake;
        g_pickArea = -1;
    }
    if (ops.blockedArea >= 0) {
        Say("%s paused. Check the %s stakes and colour type before retrying.", redo ? "Redo" : "Undo", stake::kStickCol[ops.blockedArea]);
        return;
    }
    if (r.kept) {                                             // name them: where each was, and what is in the way
        const double mg = MinGap();
        std::vector<int> ar; const auto others = OtherSticks(-1, 0, &ar);
        std::string first;
        for (size_t i = 0; i < ops.refused.size(); i++) {
            const Was& w = ops.refused[i];
            double d = 0; const int k = gap::TooClose(others, mg, w.old.x, w.old.z, &d);
            char t[160];
            if (k >= 0) snprintf(t, sizeof t, "%s at E %.2f N %.2f, %.2f %s from a %s stick", stake::kStickCol[w.area & 7],
                                 readout::Length(w.old.x + g_e0), readout::Length(-w.old.z + g_n0), readout::Length(d), readout::Unit(), stake::kStickCol[ar[size_t(k)] & 7]);
            else snprintf(t, sizeof t, "%s at E %.2f N %.2f", stake::kStickCol[w.area & 7], readout::Length(w.old.x + g_e0), readout::Length(-w.old.z + g_n0));
            ml->Log(MOD, "undo: the game refused to plant %s (closer than %.1f m to another stick)", t, mg);
            if (i == 0) first = t;
        }
        Say("%s: %d back, %d refused (too close to a stick): %s%s. Move that stick away, then %s again",
            redo ? "Redone" : "Undone", r.back, r.kept, first.c_str(), r.kept > 1 ? " and more (see the log)" : "", what);
    }
    else if (r.gone && !r.back) Say("Cannot %s. Original stake missing. Skipped %s.", what, r.label.empty() ? "this step" : r.label.c_str());
    else if (r.gone) Say("Partial %s. Applied %d of %d changes. Skipped missing stakes.", what, r.back, r.back + r.gone);
    // A single placed stick can also restore a path and several width records.
    // The label describes the operation. r.back counts all restored entries.
    else if (!r.label.empty()) Say("%s %s", redo ? "Redone" : "Undone", r.label.c_str());
    else Say("%s %d change%s", redo ? "Redone" : "Undone", r.back, r.back == 1 ? "" : "s");
}
static void Undo() { UndoRedo(false); }
static void Redo() { UndoRedo(true); }

// Adds a stick to an area through the game (its own checks: 0.5 m from other sticks, 256 a colour, on the map);
// the height snapped to the game's 0.02 m steps. One undo step. Returns false with the game's refusal logged.
static int StickCount(int area) {                          // one read of the areas (StickPtr checks them all each call)
    Area a[8] = {};
    if (!g_areas || area < 0 || area > 7 || !EditAreas(g_areas, a, true)) return 0;
    return int((a[area].e - a[area].b) / 24);
}
static PlantResult PlantStick(int area, double x, double z, double y, Was& added) {
    if (!dtools::NativePointInRange(x, z, y)) {
        if (guest_edit::planning) guest_edit::planning->invalid=true;
        return PlantResult::Refused;
    }
    gfn::StickOp op; op.area = uint8_t(area); op.kind = gfn::kPlant;
    op.x = float(x); op.z = float(z); op.y = dtools::NativeMark(y);
    return PlantRecord(op, added);
}
static bool AddStick(int area, double x, double z, double y, bool sayIt = true) {
    if (!CanEdit() || RefuseLocked(area, "Add stick")) return false;
    if (!g_live || !gfn::g_edit || area < 0 || area > 7) { if (sayIt) Say("Add stick: needs live sticks and the game's stick edit"); return false; }
    Was w{};
    const auto result = PlantStick(area, x, z, y, w);
    if (result == PlantResult::Refused) { if (sayIt) Say("Add stick: the game refused it (too close to another stick, or the colour is full)"); return false; }
    if (result == PlantResult::Untracked) { WarnUntracked("Add", area); return false; }
    PushUndoV({w}, "Add");
    g_pickArea = area; g_pickId = w.old.id;
    if (sayIt) Say("%s stick added at E %.2f N %.2f, %.2f", stake::kStickCol[area], readout::Length(x + g_e0), readout::Length(-z + g_n0), readout::Length(dtools::NativeMark(y)));
    return true;
}
// Removes a stick (area, index in the game's list: P::idx, not n) through the game; undo plants it back at its place and height
// shown: the stick's number as the map shows it (P::n), 0 = say its place in the game's list
// the undo entry for one stick deleted: with the colour's mode now, so undo of a delete that empties the colour plants
// it back as a pad or road again (R2 #28: a batch delete of every stick of a pad came back a road)
static Was Deleted(int area, int idx, const stake::Stick& cur) { return Removed(area, idx, cur, ModeOf(area)); }
static bool DeleteStick(int area, int idx, uint32_t id = 0, int shown = 0, bool sayIt = true) {
    if (!CanEdit() || RefuseLocked(area, "Delete stick")) return false;
    if (!g_live || !gfn::g_edit) { Say("Delete stick: needs live sticks and the game's stick edit"); return false; }
    if ((idx = FindStick(area, idx, id)) < 0) { Say("Delete stick: it is gone"); return false; }
    stake::Stick* sp; stake::Stick cur;
    if (!StickPtr(area, idx, &sp) || !PeekStick(sp, &cur)) { Say("Delete stick: it is gone"); return false; }
    gfn::StickOp op; op.area = uint8_t(area); op.kind = gfn::kPull; op.id = cur.id;
    if (!EditOperation(op)) { Say("Delete stick: the game refused it"); return false; }
    Was w = Deleted(area, idx, cur);
    undo::Step step{w};
    const auto label = undo::Describe("Delete", step);
    // A redraw can drop an entire deleted chain. Keep the topology with
    // its replant, including across Save As and a refused first attempt.
    if (g_roadPaths.col[area].manual) step.push_back(RoadPathState(area));
    else if (g_loops.on[area]) step.push_back(LoopState(area));
    PushUndo(std::move(step), label);
    if (session::record) evidence::Event("delete", evidence::Object{}.Add("area", area).Add("id", cur.id)
        .Add("radius", w.radius).Add("bank", w.bank).Add("from", w.from).Add("to", w.to));
    if (sayIt) Say("%s stick %d deleted (undo puts it back)", stake::kStickCol[area & 7], shown > 0 ? shown : idx + 1);
    return true;
}

static std::string g_savedShelfSite,g_savedShelfSave;
static std::optional<saved_roads::NativeRestorePlan> g_pendingSavedNative;
static std::vector<saved_roads::SavedRoad> g_pendingCleared;
static void StageClearedNativeRoad(int area);
static void FinishClearedNativeRoads(unsigned completeMask, bool incomplete = false);
static unsigned LiveOccupiedMask(Area ar[8]);
static void RecordClearedProjectRoads(const independent::Project& before, const independent::Project& after);

// Removes every stick of a colour through the game, one by one; one undo step plants them all back (new ids)
static int ClearColour(int area) {
    if (!CanEdit() || RefuseLocked(area, "Clear")) return 0;
    if (!g_live || !gfn::g_edit || area < 0 || area > 7) { Say("Clear: needs live sticks and the game's stick edit"); return 0; }
    std::vector<stake::Stick> all;
    Area areas[8]{};
    if (!g_areas || !EditAreas(g_areas, areas, true)) return 0;
    all.resize((areas[area].e - areas[area].b) / sizeof(stake::Stick));
    if (!all.empty() && !CopySticks(areas[area], all.data())) return 0;
    int road = -1;
    for (auto& ft : g_design.f) if (ft.area == area) road = ft.pad ? 0 : 1;
    g_pendingCleared.clear();
    if (road == 1 && !Guest()) StageClearedNativeRoad(area);
    std::vector<Was> undo; int n = 0;
    for (size_t i = 0; i < all.size(); i++) {
        gfn::StickOp op; op.area = uint8_t(area); op.kind = gfn::kPull; op.id = all[i].id;
        if (EditOperation(op)) { undo.push_back(Removed(area, int(i), all[i], road)); n++; }
    }
    if (!undo.empty()) { PushUndo(std::move(undo), std::string("Clear ") + stake::kStickCol[area & 7]); }
    FinishClearedNativeRoads(n > 0 && size_t(n) == all.size() ? 1u << area : 0u);
    Say("%s: %d stick(s) removed%s", stake::kStickCol[area], n, n ? " (undo puts them back)" : "");
    return n;
}

// MOVE ALL: every stick of every colour moved by (dx, dz) in plan, in place: ids, order, heights (base, steps, mark)
// and so the bend radii keyed by colour + id are all kept; the design moves as a rigid body. Refused when any stick
// would leave the map. Pokes only (no game edit requests), so one frame does even 8 x 256 sticks; then the game's
// area cache is rebuilt once per colour touched. One undo step puts every stick back.
static int MoveAllSticks(double dx, double dz) {
    if (!CanEdit()) return 0;
    if (!g_live || !g_areas) { Say("Move all: needs live sticks"); return 0; }
    if (!std::isfinite(dx) || !std::isfinite(dz) || std::fabs(dx) >= 1e5 || std::fabs(dz) >= 1e5) return 0;
    Area a[8] = {};
    if (!EditAreas(g_areas, a, true)) { Say("Move all: the sticks are not readable just now"); return 0; }
    struct One { int area, idx; stake::Stick* p; stake::Stick cur; };
    std::vector<One> all;
    for (int ar = 0; ar < 8; ar++)
        for (size_t k = 0, n = (a[ar].e - a[ar].b) / 24; k < n; k++) {
            One o{ar, int(k), (stake::Stick*)a[ar].b + k, {}};
            if (!PeekStick(o.p, &o.cur)) { Say("Move all: the sticks are not readable just now"); return 0; }
            all.push_back(o);
        }
    if (all.empty()) { Say("Move all: no sticks"); return 0; }
    for (auto& o : all) if (RefuseLocked(o.area, "Move all")) return 0;   // it moves every colour: one locked colour with sticks stops it
    DtMap m{}; const bool rect = g_site && DtMapRect(g_site, &m);
    int off = 0;
    for (auto& o : all) {
        const double x = o.cur.x + dx, z = o.cur.z + dz;
        if (std::fabs(x) >= 1e5 || std::fabs(z) >= 1e5 || (rect && (x < m.x0 || x > m.x1 || z < m.z0 || z > m.z1))) off++;
    }
    if (off) { Say("Move all: refused, %d stick(s) would leave the map", off); return 0; }
    std::vector<Was> undo; bool touched[8] = {}; int colours = 0;
    for (auto& o : all) {
        stake::Stick v = o.cur; v.x = float(o.cur.x + dx); v.z = float(o.cur.z + dz);
        if (!PokeStick(o.area, o.p, v)) {                             // put back what moved, as if nothing happened
            for (auto& w : undo) { stake::Stick* p; if (StickPtr(w.area, w.idx, &p)) PokeStick(w.area, p, w.old); }
            for (int ar = 0; ar < 8; ar++) if (touched[ar]) RebuildEditedArea(ar);
            Say("Move all: the game's sticks changed under it; nothing moved");
            return 0;
        }
        undo.push_back({o.area, o.idx, o.cur});
        if (!touched[o.area]) { touched[o.area] = true; colours++; }
    }
    for (int ar = 0; ar < 8; ar++) if (touched[ar]) RebuildEditedArea(ar);
    const int n = int(undo.size());
    PushUndo(std::move(undo), "Move All");
    if (session::record) evidence::Event("move_all", evidence::Object{}.Add("count", n).Add("dx", dx).Add("dz", dz));
    Say("Moved all %d stick(s) in %d colour(s) by dE %+.2f dN %+.2f %s (%.2f %s), heights kept; undo puts them back",
        n, colours, readout::Length(dx), readout::Length(-dz), readout::Unit(), readout::Length(std::hypot(dx, dz)), readout::Unit());
    return n;
}

// CLEAR ALL: every stick of every colour pulled through the game, 64 a frame (as an import plants), other edits
// blocked meanwhile. One undo step plants them all back with each colour's pad / road mode (new ids).
struct ClearOp { int area; stake::Stick old; int road; };
static std::vector<ClearOp> g_clearOps; static size_t g_clearAt = 0; static std::vector<Was> g_clearUndo;
static int g_clearRefused = 0;
static unsigned g_clearPulledMask = 0, g_clearRefusedMask = 0;
static void EndClearAll(bool stopped) {
    g_clearBusy = false;
    FinishClearedNativeRoads(stopped ? 0u : g_clearPulledMask & ~g_clearRefusedMask,
                             stopped || g_clearRefused != 0);
    bool col[8] = {}; int colours = 0;
    for (auto& w : g_clearUndo) if (!col[w.area & 7]) { col[w.area & 7] = true; colours++; }
    const size_t n = g_clearUndo.size();
    if (session::record) evidence::Event("clear_all", evidence::Object{}.Add("count", n).Add("colours", colours));
    if (!g_clearUndo.empty()) { PushUndo(std::move(g_clearUndo), "Clear All"); }
    g_clearUndo.clear(); g_clearOps.clear(); g_clearAt = 0;
    if (stopped) Say("Clear all stopped (sticks no longer live): %zu stick(s) removed; undo puts them back", n);
    else if (g_clearRefused) Say("Clear all: %zu stick(s) removed from %d colour(s), %d the game refused; undo puts them back", n, colours, g_clearRefused);
    else Say("Clear all: %zu stick(s) removed from %d colour(s); undo puts them all back", n, colours);
}
static void ClearAllSticks() {
    if (!CanEdit()) return;
    if (!g_live || !gfn::g_edit || !g_areas) { Say("Clear all: needs live sticks and the game's stick edit"); return; }
    int mode[8]; for (int ar = 0; ar < 8; ar++) mode[ar] = -1;
    for (auto& ft : g_design.f) if (ft.area >= 0 && ft.area < 8 && !ft.pts.empty()) mode[ft.area] = ft.pad ? 0 : 1;
    if (guest_edit::planning) {
        UndoGroup group("Clear All");
        for (int ar=0;ar<8;++ar) if (!Locked(ar) && StickCount(ar)) ClearColour(ar);
        return;
    }
    Area a[8] = {};
    if (!EditAreas(g_areas, a, true)) { Say("Clear all: the sticks are not readable just now"); return; }
    g_clearOps.clear(); g_clearUndo.clear(); g_clearAt = 0; g_clearRefused = 0;
    g_clearPulledMask = g_clearRefusedMask = 0;
    int skipped = 0;                                          // locked colours are left alone (their sticks stay)
    for (int ar = 0; ar < 8; ar++)
        for (size_t k = 0, n = (a[ar].e - a[ar].b) / 24; k < n; k++) {
            if (Locked(ar)) { skipped++; continue; }
            stake::Stick cur; if (PeekStick((const stake::Stick*)a[ar].b + k, &cur)) g_clearOps.push_back({ar, cur, mode[ar]});
        }
    if (skipped) Say("Clear all: %d stick(s) in locked colours are kept", skipped);
    if (g_clearOps.empty()) { if (!skipped) Say("Clear all: no sticks"); return; }
    g_pendingCleared.clear();
    if (!Guest()) for (int ar = 0; ar < 8; ++ar) if (!Locked(ar) && mode[ar] == 1) StageClearedNativeRoad(ar);
    g_clearBusy = true;
}
static bool NativeSlotReady();
static void StepClearAll() {
    if (!g_clearBusy || !NativeSlotReady()) return;
    if (Guest() || !g_live || !gfn::g_edit || !g_areas) { EndClearAll(true); return; }
    for (int n = 0; n < 64 && g_clearAt < g_clearOps.size(); n++, g_clearAt++) {
        const ClearOp& o = g_clearOps[g_clearAt];
        gfn::StickOp op; op.area = uint8_t(o.area); op.kind = gfn::kPull; op.id = o.old.id;
        if (EditOperation(op)) {
            g_clearUndo.push_back(Removed(o.area, 0, o.old, o.road));
            g_clearPulledMask |= 1u << o.area;
        } else {
            g_clearRefused++;
            g_clearRefusedMask |= 1u << o.area;
        }
    }
    if (g_clearAt >= g_clearOps.size()) EndClearAll(false);
}

static bool GuestColourAllowed(int colour, int player) {
    return !Locked(colour) && mpown::GuestMayEdit(colour, player);
}
// Find an empty, editable destination for generated sticks.
static int FreeColour() {
    bool used[8] = {};
    for (auto& ft : g_design.f) if (ft.area >= 0 && !ft.pts.empty()) used[ft.area & 7] = true;
    const int guest = guest_edit::planning ? CurrentToolAccess().player : -1;
    for (int a = 0; a < 8; a++)
        if (!used[a] && !Locked(a) && (guest<0 || GuestColourAllowed(a,guest))) return a;
    return -1;
}
// A guest's bake goes to the host as stake requests, so it may only use colours the host leaves open to them.
static int ProjectBakeGuest() {
    const auto access = CurrentToolAccess();
    return access.multiplayer && access.player > 0 ? access.player : -1;
}
static int ProjectBakeDestination() {
    Area native[8]{};
    const int guest = ProjectBakeGuest();
    if (!g_areas || !EditAreas(g_areas, native, true)) return -2;
    for (int colour = 0; colour < 8; ++colour)
        if (native[colour].b == native[colour].e && !Locked(colour) && (guest < 0 || GuestColourAllowed(colour, guest))) return colour;
    return -1;
}

// Session-only hints. Never rename a player's road or select a native colour for them.
static std::array<mapview::CurvePlacement,8> g_curvePlacements{};
static void CurvePlaced(const mapview::CurvePlacement& b) {
    const char* target = stake::kStickCol[b.target];
    const char* guide = stake::kStickCol[b.guide];
    g_curvePlacements[b.target] = b;
    l10n::Sentence en{0};
    const auto count = std::to_string(b.placed), skipped = std::to_string(b.skipped);
    const auto message = b.placed == 1 ? en(l10n::ResultCurveSingle,{target,skipped})
        : b.skipped ? en(l10n::ResultSkipped,{count,target,guide,skipped})
                    : en(l10n::ResultPlaced,{count,target,guide});
    Say("%s",message.c_str());
}

// Plants a stick on every ring of the selected road's curves, in the first colour with no sticks, through the game's
// own stick edit (validated, logged, rebuilt; a ring within the game's 0.5 m of another stick is skipped). One undo
// step pulls them all again.
static void PlaceCurveSticks(size_t fi) {
    if (!CanEdit()) return;
    if (!g_live || !gfn::g_edit) { Say("Place Curve Stakes needs live game stakes. Wait for the site to load."); return; }
    const align::Alignment* al = nullptr;
    for (auto& a : g_align) if (a.feature == fi) al = &a;
    if (!al || al->rings.empty() || fi >= g_design.f.size() || g_design.f[fi].pts.empty() ||
        al->area < 0 || al->area >= 8) { Say("Select a road with curve rings in Game stakes."); return; }
    int t = FreeColour();
    if (t < 0) { Say("Place Curve Stakes needs an empty, unlocked colour you can edit."); return; }
    std::vector<stake::P> all;
    for (auto& ft : g_design.f) for (auto& q : ft.pts) all.push_back(q);
    std::vector<Was> undo; int skipped = 0;
    for (auto& r : al->rings) {
        bool close = false;
        for (auto& q : all) if (std::hypot(q.x - r.p.x, q.z - r.p.z) < 0.55) close = true;
        if (close) { skipped++; continue; }
        gfn::StickOp op; op.area = uint8_t(t); op.kind = gfn::kPlant;
        op.x = float(r.p.x); op.z = float(r.p.z); op.y = dtools::NativeMark(r.p.y);
        Was w{};
        const auto result = PlantRecord(op, w);
        if (result == PlantResult::Refused) { skipped++; continue; }
        if (result == PlantResult::Untracked) {
            PushUndoV(std::move(undo), "Curve sticks");
            WarnUntracked("Curve sticks", t); return;
        }
        undo.push_back(w);
        all.push_back({r.p.x, r.p.z, r.p.y});
        if (undo.size() == 1) {
            gfn::StickOp m; m.area = uint8_t(t); m.kind = gfn::kMode; m.road = 1;
            EditOperation(m);
            Area actual{};
            if (!EditArea(t,actual) || actual.mode != 1) {
                PushUndoV(std::move(undo), "Curve sticks");
                Say("One %s stake placed. Road mode could not be confirmed. Undo removes the stake.", stake::kStickCol[t]);
                return;
            }
        }
    }
    if (undo.empty()) { Say("No curve stakes placed. Check spacing and capacity (%d skipped).", skipped); return; }
    const mapview::CurvePlacement batch{al->area,t,int(undo.size()),skipped,
                                        g_design.f[fi].pts.front().id,undo.front().old.id};
    PushUndoV(std::move(undo), "Curve sticks");
    if (guest_edit::planning) guest_edit::planning->curve = batch;
    else CurvePlaced(batch);
}

// ------------------------------------------------------------------ async save I/O (Wave 6, 6.2a / 6.2c; save_io.h)
// The game thread builds a file's whole new content (a copy) and Submit()s it; with `async save io` on, one worker per
// queue writes `<file>.tmp` and renames it over the file (never a half-written file); off, the very same write runs in
// place. A worker touches no game memory and no session:: counter (the costs.io timers stay on the game thread).
static bool MakeDirsW(std::wstring d) {
    while (!d.empty() && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
    if (d.size() <= 2) return true;                          // a drive root
    const DWORD a = GetFileAttributesW(d.c_str());
    if (a != INVALID_FILE_ATTRIBUTES) return (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    const size_t k = d.find_last_of(L"\\/");
    if (k != std::wstring::npos && !MakeDirsW(d.substr(0, k))) return false;
    return CreateDirectoryW(d.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}
static bool EnsureParent(const std::wstring& file) {
    const size_t k = file.find_last_of(L"\\/");
    return k == std::wstring::npos || MakeDirsW(file.substr(0, k));
}
static std::string LastErr(const char* what) { char b[96]; snprintf(b, sizeof b, "%s (error %lu)", what, GetLastError()); return b; }
static bool ExecIo(const saveio::Job& j, std::string* err) {
    const std::wstring file = W(j.path), tmp = file + L".tmp";
    switch (j.kind) {
    case saveio::Kind::Write: {
        if (!EnsureParent(file)) { *err = LastErr("cannot make the folder"); return false; }
        HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) { *err = LastErr("cannot open the temporary file"); return false; }
        std::string text; const std::string* out = &j.data;
        if (j.carryCrLf) { text.reserve(j.data.size() + j.data.size() / 16); for (char c : j.data) { if (c == '\n') text += '\r'; text += c; } out = &text; }
        bool ok = true; size_t off = 0;
        while (ok && off < out->size()) {
            DWORD put = 0; const DWORD n = DWORD(std::min<size_t>(out->size() - off, 1u << 20));
            ok = WriteFile(h, out->data() + off, n, &put, nullptr) && put == n; off += n;
        }
        if (!ok) *err = LastErr("cannot write the temporary file");
        if (!CloseHandle(h) && ok) { ok = false; *err = LastErr("cannot close the temporary file"); }
        if (ok && !MoveFileExW(tmp.c_str(), file.c_str(), j.createOnly ? 0 : MOVEFILE_REPLACE_EXISTING)) {
            const DWORD code = GetLastError();
            ok = false;
            *err = j.createOnly && (code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS)
                 ? "Project exists. Edit cancelled. Back up the folder and reopen the site."
                 : LastErr("cannot move the temporary file into place");
        }
        if (!ok) DeleteFileW(tmp.c_str());
        return ok;
    }
    case saveio::Kind::Delete:
        if (DeleteFileW(file.c_str())) return true;
        if (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND) return true;
        *err = LastErr("cannot delete"); return false;
    case saveio::Kind::Copy: {
        if (!EnsureParent(file)) { *err = LastErr("cannot make the folder"); return false; }
        if (!CopyFileW(W(j.from).c_str(), tmp.c_str(), FALSE)) {
            const DWORD e = GetLastError();
            if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return true;   // nothing to keep
            SetLastError(e); *err = LastErr("cannot copy"); return false;
        }
        if (!MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) { *err = LastErr("cannot move the copy into place"); DeleteFileW(tmp.c_str()); return false; }
        return true;
    }
    case saveio::Kind::Task: return j.run && j.run(err);
    }
    return false;
}
struct IoArg { saveio::Queue* q; HMODULE self; };
static DWORD WINAPI IoWorker(LPVOID v) {
    IoArg a = *(IoArg*)v; delete (IoArg*)v;
    saveio::Work(*a.q, ExecIo, a.q == &g_bigQ ? 1 : 3);       // until the queue is empty, then the thread ends (a 64 MB snapshot is not retried)
    if (a.self) FreeLibraryAndExitThread(a.self, 0);         // never returns into code that may be unloaded
    return 0;
}
static void StartIoWorker(saveio::Queue& q) {
    IoArg* a = new IoArg{&q, nullptr};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&ExecIo, &a->self);   // the DLL stays loaded until the writer is done
    HANDLE th = a->self ? CreateThread(nullptr, 0, IoWorker, a, 0, nullptr) : nullptr;
    if (th) { CloseHandle(th); return; }
    HMODULE self = a->self; delete a;
    saveio::Work(q, ExecIo);                                 // no thread: write here, the old way
    if (self) FreeLibrary(self);
}
#include "vehicle_startup.h"
static std::string SaveLeaf(const std::string& path) {
    const size_t k = path.find_last_of("\\/");
    return k == std::string::npos ? path : path.substr(k + 1);
}
static void Submit(saveio::Queue& q, saveio::Job j) {
    if (g_asyncIo.load()) { if (q.Push(std::move(j))) StartIoWorker(q); return; }
    std::string err;
    if (!ExecIo(j, &err)) {
        ml->Log(MOD, "write failed: %s: %s", j.path.c_str(), err.c_str());
        // An edit's success toast can still follow in this frame.
        if (&q == &g_saveQ) SayLater("Could not save %s: %s", SaveLeaf(j.path).c_str(), err.c_str());
    }
}
static void PutFile(const std::string& file, std::string data, bool crlf, const std::string& scratch = {}) {
    saveio::Job j; j.kind = saveio::Kind::Write; j.path = file; j.data = std::move(data); j.carryCrLf = crlf;
    if (scratch.empty() || scratch == file) { Submit(g_saveQ, std::move(j)); return; }
    // A first save retires only its own successfully committed companion.
    // Task is a queue barrier: a later game writing the same scratch path
    // cannot run before this cleanup or coalesce away the earlier write.
    saveio::Job move; move.kind = saveio::Kind::Task; move.path = file;
    move.run = [write = std::move(j), scratch](std::string* err) {
        if (!ExecIo(write, err)) return false;
        saveio::Job cleanup; cleanup.kind = saveio::Kind::Delete; cleanup.path = scratch;
        std::string why;
        if (!ExecIo(cleanup, &why))
            SayLater("Saved %s. Could not remove the unnamed copy: %s", SaveLeaf(write.path).c_str(), why.c_str());
        return true; // never retry a committed write because cleanup failed
    };
    Submit(g_saveQ, std::move(move));
}
static void RemoveFile(const std::string& file) {
    if (file.empty()) return;
    saveio::Job j; j.kind = saveio::Kind::Delete; j.path = file;
    Submit(g_saveQ, std::move(j));
}
// everything queued is on disk: before a read of a file that may be queued, on a game save, a site change, a setting
// change. A stuck disk never hangs the game: it waits 2 s, says so in the log and goes on.
static void FlushSaves(const char* why) {
    if (!g_saveQ.Busy()) return;
    if (!g_saveQ.Flush(2000)) ml->Log(MOD, "save I/O: still writing %zu file(s) after 2 s (%s)", g_saveQ.Size(), why);
}
// Write failures from the workers, told to the player once each (the game thread; Say touches the HUD).
static void ReportIoFailures() {
    for (saveio::Queue* q : {&g_saveQ, &g_bigQ}) {
        for (const saveio::Failure& f : q->TakeFailures()) {
            recorder::debug.Mark(GetTickCount64(), "debug_alert", "background save failed");
            ml->Log(MOD, "save I/O failed: %s: %s", f.path.c_str(), f.error.c_str());
            Say("Could not save %s: %s", SaveLeaf(f.path).c_str(), f.error.c_str());
        }
    }
}

// Bend radii the player chose, kept per save in <output>\sites\<site>\<save>_curve_radii.txt ("key radius" lines;
// persave.h), so they survive a restart. Keys hold the colour and the stick's id, unique only within one save.
// Nothing is read or written until the log names the site (never the menu's); a new game keeps its radii in
// ~unsaved_curve_radii.txt until its first save, then they move to that save's file.
static std::string SiteFile(const char* suffix) { return SitesDir() + "\\" + SiteKey(ReadSite()) + suffix; }
static std::string g_radiiFile, g_atSite, g_atSave;          // the file in use; the site and save it is for ("" = not known)
static ULONGLONG g_followAt = 0;                              // FollowSave: re-read the log now
static bool Exists(const std::string& p) {                    // what a reader sees once the queued writes have run
    if (p.empty()) return false;
    const saveio::Last q = g_saveQ.Pending(p);
    if (q != saveio::Last::None) return q == saveio::Last::Exists;
    return GetFileAttributesW(W(p).c_str()) != INVALID_FILE_ATTRIBUTES;
}
static std::string SaveFile(const char* suffix) { return g_atSite.empty() ? std::string() : persave::File(SitesDir(), g_atSite, g_atSave, suffix); }
static std::filesystem::path g_projectDraft, g_projectLog, g_sourceDraft;
static size_t g_projectLoadOffset = 0;
static bool g_saveSolo = false;                             // this save's S&D files are attached: solo or hosting
static bool g_attachedOnline = false;                       // attached while hosting, never seen solo
static unsigned g_saveLogGeneration = 0;
static ULONGLONG g_nextSoloCheck = 0;
static ULONGLONG g_nextSourceRestore = 0;
static project_draft::WriteCursor g_startupSaveWrites;
static std::string g_dormantSource;
static bool g_dormantConflict = false; // keep the loaded project's owner until first open or a fresh Save As
namespace crewpoints {
static bool OwnsSave() { return CurrentRole() == Role::Save; }
// One file for each world joined, on the guest's own PC. Empty until the log identifies that world.
static std::string GuestPath();
// Every guest edit is already on disk.
static void Unload() {
    g_editor = {};
    shared = {};
    g_projectPath.clear();
    g_projectBytes.clear();
    g_projectVersion = 0;
    g_projectLoaded = projectGuest = false;
    ++projectRevision;
}
static void Reset();
}
static std::filesystem::path DraftPath() {
    return project_draft::Path(W(SitesDir() + "\\" + g_atSite), g_projectLog, g_projectLoadOffset);
}

// Keep the preference outside both design formats. Never rewrite a project just
// because the player opened it, or change the global "stakeout from" setting.
static bool RememberSource() {
    if (crewpoints::CurrentRole() == crewpoints::Role::Guest) return true;   // the view belongs to the host's session
    if (g_atSite.empty() || !crewpoints::OwnsSave()) return false;
    // A Save As collision leaves the open project unlinked. Changing the
    // current view must not change which project the destination will open.
    if (g_dormantConflict || (!g_atSave.empty() && g_projectLoaded && g_projectPath.empty())) return false;
    saveio::Job job;
    if (g_atSave.empty()) {
        auto draft = DraftPath();
        if (draft.empty()) return false;
        draft.replace_extension(L".source");
        job.path = U8(draft.c_str());
    } else job.path = SaveFile(project_draft::SourceSuffix);
    job.data = g_independent || g_restorePoints ? "points\n" : "configured\n";
    std::string error;
    if (!ExecIo(job, &error)) {
        ml->Log(MOD, "Cannot remember design source: %s", error.c_str());
        return false;
    }
    if (g_atSave.empty()) g_sourceDraft = W(job.path);
    return true;
}
// Check for external changes between edits. Separate profiles still need
// separate output folders. This does not lock out simultaneous writers.
static bool ProjectStillMatches(const std::string& path, const std::string& expected) {
    FILE* f = stake::Open(path, "rb");
    if (!f) return false;
    char chunk[8192];
    size_t off = 0;
    while (off < expected.size()) {
        const size_t n = std::min(sizeof chunk, expected.size() - off);
        if (fread(chunk, 1, n, f) != n || memcmp(chunk, expected.data() + off, n)) break;
        off += n;
    }
    const bool same = off == expected.size() && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    return same;
}
// Independent projects never share a file or writer queue with native edit state.
// A new, unnamed game has no stable identity until the first Save.
static bool WriteProjectFile(const independent::Project& p, std::string& error, std::optional<std::string> encoded) {
    saveio::Job job;
    job.path = g_projectPath;
    const bool pending = job.path.empty();
    if (pending) {
        auto draft = g_projectDraft.empty() ? DraftPath() : g_projectDraft;
        // An occupied Save As target must never absorb this project's edits.
        // Keep a separate recovery copy until a fresh save name is available.
        if (!draft.empty() && g_projectDraft.empty() && !g_atSave.empty())
            draft.replace_extension(L".conflict.sdpoints");
        if (draft.empty()) { error = "Waiting for the game to identify this session"; return false; }
        job.path = U8(draft.c_str());
    }
    job.data = encoded ? std::move(*encoded) : independent::Encode(p);
    if (job.data.empty()) { error = "Could not encode S&D points"; return false; }
    job.createOnly = pending ? g_projectDraft.empty() : !g_projectVersion;
    if (!pending && g_projectVersion && !ProjectStillMatches(job.path, g_projectBytes)) {
        error = "Project changed or unreadable. Edit cancelled. Check file and reopen site.";
        return false;
    }
    // Detaching a pad or clearing the last high slot can write an older
    // format again. Protect the latest compatible edits on each upgrade.
    const unsigned version = independent::ProjectVersion(p);
    if (!pending && g_projectVersion && g_projectVersion < version) {
        const auto source = W(g_projectPath);
        const auto prefix = source + L".pre-v" + std::to_wstring(version) + L"-";
        const auto tick = GetTickCount64();
        for (unsigned i = 0; ; ++i) {
            // A failed final replace may have left a backup in this same tick.
            const auto backup = prefix + std::to_wstring(tick + i) + L".bak";
            if (CopyFileW(source.c_str(), backup.c_str(), TRUE)) break;
            const DWORD code = GetLastError();
            if (i < 31 && (code == ERROR_FILE_EXISTS || code == ERROR_ALREADY_EXISTS)) continue;
            error = LastErr("Cannot back up the previous S&D project");
            return false;
        }
    }
    if (!ExecIo(job, &error)) return false;
    if (pending) g_projectDraft = W(job.path);
    g_projectBytes = std::move(job.data);
    g_projectVersion = version;
    ++crewpoints::projectRevision;
    return true;
}
static bool StoreProject(const independent::Project& p, std::string& error,
                         std::optional<std::string> encoded = std::nullopt) {
    const bool saved = WriteProjectFile(p, error, std::move(encoded));
    if (recorder::debug.Enabled()) {
        recorder::debug.Write("debug_save", evidence::Object{}.Add("success",saved).Add("draft",g_projectPath.empty()));
        if (!saved) recorder::debug.Mark(GetTickCount64(), "debug_alert", "project save failed");
    }
    return saved;
}
static bool MissingProject(const std::string& path) {
    if (GetFileAttributesW(W(path).c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    const DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}
static bool LoadProject() {
    using crewpoints::Role;
    const bool guest = crewpoints::CurrentRole() == Role::Guest;
    if (crewpoints::projectGuest && (!guest || g_projectPath != crewpoints::GuestPath())) crewpoints::Unload();
    if (g_projectLoaded) {
        if (guest == crewpoints::projectGuest) return true;
        Say("S&D points from your own save are open. Rejoin the session to use S&D points here.");
        return false;
    }
    if (guest && crewpoints::GuestPath().empty()) { Say("Waiting for the game to identify this session. Try again in a moment."); return false; }
    if (g_atSite.empty()) { Say("Waiting for the game to identify the site"); return false; }
    // Selecting points after a dormant Save As collision must never attach
    // the destination's unrelated project, even on a deferred auto-restore.
    const auto& owner = g_dormantConflict ? g_dormantSource : g_atSave;
    const auto path = guest ? crewpoints::GuestPath() :
        owner.empty() ? std::string{} : persave::File(SitesDir(), g_atSite, owner, "_points.sdpoints");
    independent::Project p;
    unsigned loadedVersion = 0;
    std::string data;
    if (!path.empty() && !MissingProject(path)) {
        FILE* file = stake::Open(path, "rb");
        if (!file) { Say("Cannot open the S&D project"); return false; }
        std::string error;
        char chunk[8192];
        while (size_t n = fread(chunk, 1, sizeof chunk, file)) data.append(chunk, n);
        const bool failed = ferror(file) != 0;
        fclose(file);
        if (failed || !independent::Decode(data, &p, &error, &loadedVersion)) {
            Say("S&D project left untouched. %s", failed ? "Read failed" : error.c_str());
            return false;
        }
    }
    const bool conflict = g_dormantConflict && !guest;
    g_projectVersion = conflict ? 0 : loadedVersion;
    g_projectBytes = std::move(data);
    g_editor.project = std::move(p);
    g_projectPath = conflict ? std::string{} : path;
    g_dormantConflict = false;
    g_projectLoaded = true;
    crewpoints::projectGuest = guest;
    ++crewpoints::projectRevision;
    return true;
}
// An unopened project is copied byte for byte, including preview formats.
// An occupied destination keeps both its project and its source choice.
static bool CopyDormantProject(const std::string& previous, const std::string& destination) {
    if (!crewpoints::OwnsSave()) return false;
    g_dormantConflict = false;
    if (destination.empty() || destination == previous) return true;
    const auto path = persave::File(SitesDir(), g_atSite, destination, "_points.sdpoints");
    const auto choice = persave::File(SitesDir(), g_atSite, destination, project_draft::SourceSuffix);
    if (!MissingProject(path) || !MissingProject(choice)) {
        g_dormantConflict = true;
        Say("This save already has S&D data. Its project and source choice are unchanged.");
        return true;
    }
    if (previous.empty()) return true;
    const auto from = persave::File(SitesDir(), g_atSite, previous, "_points.sdpoints");
    const auto source = persave::File(SitesDir(), g_atSite, previous, project_draft::SourceSuffix);
    const bool projectExists = !MissingProject(from), choiceExists = !MissingProject(source);
    if ((projectExists && !CopyFileW(W(from).c_str(), W(path).c_str(), TRUE)) ||
        (choiceExists && !CopyFileW(W(source).c_str(), W(choice).c_str(), TRUE))) {
        g_dormantConflict = true;
        Say("Could not copy all S&D files to this save. The originals are unchanged.");
    }
    return true;
}
static void CarryProject(const std::string& previous) {
    if (!g_projectLoaded) {
        CopyDormantProject(previous, g_atSave);
        return;
    }
    if (!crewpoints::OwnsSave()) return;
    const auto path = SaveFile("_points.sdpoints");
    const auto choice = SaveFile(project_draft::SourceSuffix);
    if (path == g_projectPath) return;
    g_projectVersion = 0; // Save As leaves the original file in place.
    g_projectPath.clear();
    if (path.empty() || !MissingProject(path) || !MissingProject(choice)) {
        Say("This save already has S&D data. Current points are separate and may not reopen.");
        return;
    }
    if (!g_projectDraft.empty()) {
        if (!MoveFileW(g_projectDraft.c_str(), W(path).c_str())) {
            Say("Could not link S&D points to this save. Draft kept.");
            return;
        }
        g_projectDraft.clear();
        g_projectPath = path;
        g_projectVersion = independent::ProjectVersion(g_editor.project);
        return;
    }
    g_projectPath = path;
    std::string error;
    if (!StoreProject(g_editor.project, error)) {
        g_projectPath.clear();
        Say("S&D write failed (%s). Current points may not reopen.", error.c_str());
    }
}
static void SyncNames(bool wrote = false, bool reload = false);
static void ResetRadii() {
    g_lockedColours = 0; g_stretches.clear(); g_radius.clear(); g_bankE.clear();
    g_gradeM.clear(); g_gradeRadiusM.clear(); g_roadWidths.clear();
    g_loops = loop::Set(); g_roadPaths = roadpath::Set();
    g_radiiFile.clear(); g_atSite.clear(); g_atSave.clear(); g_followAt = 0; g_pruneAt = 0;
    SyncNames();
}
static void SaveRadii(const std::string& scratch) {
    session::Timer timer{session::costs.io};
    if (g_radiiFile.empty() || Guest()) return;               // the site is not known yet: held until it is; a guest
                                                              // writes none (the host's design, 6.6A)
    std::string data; char b[64];                             // the folders (a new install has none yet) are made by the writer
    for (auto& kv : g_radius) { snprintf(b, sizeof b, "%llu %.17g\n", (unsigned long long)kv.first, kv.second); data += b; }
    PutFile(g_radiiFile, std::move(data), true, scratch);
}
static void SaveLocks(const std::string& scratch = {}) {
    session::Timer timer{session::costs.io};
    if (Guest()) return;
    const std::string file = SaveFile("_locks.txt"); if (file.empty()) return;
    PutFile(file, colour_locks::Serialize(g_lockedColours), false, scratch);
}
static void LoadLocks() {
    session::Timer timer{session::costs.io};
    g_lockedColours = 0;
    if (Guest()) return;                                      // a guest's locks last for the session: an old file of
                                                              // this PC's (a solo or host session) is not theirs now (6.6D)
    const std::string file = SaveFile("_locks.txt");
    if (FILE* f = stake::Open(file, "rb")) { std::string data; char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, f))) data.append(buf, n); fclose(f); g_lockedColours = colour_locks::Parse(data); }
}
static std::string MapWindowFile() { return OutputRoot() + "\\map_window.txt"; }
static void LoadMapWindow() {
    session::Timer timer{session::costs.io};
    g_mapWinLoaded = true;
    std::string data;
    if (FILE* f = stake::Open(MapWindowFile(), "rb")) { char buf[1024]; size_t n; while ((n = fread(buf, 1, sizeof buf, f))) data.append(buf, n); fclose(f); }
    const map_window::State s = map_window::Parse(data);
    g_map.winSet = g_map.winBack = s.win; g_map.full = s.full; g_map.legendFolded = s.legendFolded; g_map.satellite = s.satellite;
    g_map.bankW = s.bankW; g_map.bankH = s.bankH;
    g_mapWinSaved = s;
}
static void SaveMapWindow() {
    if (!g_mapWinLoaded || ImGui::GetIO().MouseDown[0]) return;   // moving or sizing: wait for the release
    const uint64_t now = GetTickCount64();
    if (now < g_mapWinCheck) return;
    g_mapWinCheck = now + 500;
    const map_window::State s = MapWindowNow();
    if (s == g_mapWinSaved || !s.win.Ok()) return;
    session::Timer timer{session::costs.io};
    PutFile(MapWindowFile(), map_window::Serialize(s), false);
    g_mapWinSaved = s;
}
static void SaveStretches(const std::string& scratch) {
    session::Timer timer{session::costs.io};
    if (Guest()) return;
    const std::string file = SaveFile("_ramps.txt"); if (file.empty()) return;
    PutFile(file, stretches::Serialize(g_stretches), false, scratch);
}
static void LoadStretches() {
    session::Timer timer{session::costs.io};
    const std::string file = SaveFile("_ramps.txt"); g_stretches.clear(); g_stretchesDirty = true;
    if (g_atSave.empty()) return; // A previous unsaved game's IDs may repeat.
    if (FILE* f = stake::Open(file, "rb")) { std::string data; char buf[4096]; size_t n; while ((n=fread(buf,1,sizeof buf,f))) data.append(buf,n); fclose(f); g_stretches=stretches::Parse(data); }
}
// Bend banks (%) go beside the radii, in the sibling <save>_curve_bank.txt ("key bank" lines, the same keys): it
// follows the radii file wherever that goes (per save, legacy per-map seed, a new game's first save).
static std::string BankFile(const std::string& radiiFile) {
    const std::string r = "_curve_radii.txt";
    if (radiiFile.size() < r.size() || radiiFile.compare(radiiFile.size() - r.size(), r.size(), r) != 0) return std::string();
    return radiiFile.substr(0, radiiFile.size() - r.size()) + "_curve_bank.txt";
}
static void SaveBank(const std::string& scratch) {
    session::Timer timer{session::costs.io};
    if (Guest()) return;                                      // a guest writes none (6.6A), as SaveRadii
    const std::string file = BankFile(g_radiiFile);
    if (file.empty()) return;                                 // the site is not known yet: held until it is
    std::string data; char b[64];
    for (auto& kv : g_bankE) { snprintf(b, sizeof b, "%llu %.17g\n", (unsigned long long)kv.first, kv.second); data += b; }
    // Keep legacy numeric bank rows first so older readers can still load them.
    for (auto& kv : g_gradeM) { snprintf(b, sizeof b, "grade %llu %.17g\n", (unsigned long long)kv.first, kv.second); data += b; }
    for (auto& kv : g_gradeRadiusM) { snprintf(b, sizeof b, "vertical %llu %.17g\n", (unsigned long long)kv.first, kv.second); data += b; }
    for (const auto& [key, width] : g_roadWidths) {
        const auto& [area, from, to] = key;
        snprintf(b, sizeof b, "width %d %u %u %.17g\n", area, from, to, width.total);
        data += b;
        if (width.shift == 0) continue;
        // its own row: an earlier version skips it and keeps the full width, centred
        snprintf(b, sizeof b, "shift %d %u %u %.17g\n", area, from, to, width.shift);
        data += b;
    }
    PutFile(file, std::move(data), true, scratch);
}
static void ReadBank(const std::string& radiiFrom) {          // the banks beside the radii file read (if any)
    const std::string file = BankFile(radiiFrom);
    if (FILE* f = file.empty() ? nullptr : stake::Open(file, "r")) {
        unsigned long long k; double e;
        while (fscanf(f, "%llu %lf", &k, &e) == 2) if (std::isfinite(e) && e >= 0 && e <= bank::kMaxBankPct) g_bankE[k] = e;
        char row[128], tag[24], extra;
        while (fgets(row, sizeof row, f)) {
            int area; unsigned from, to;
            if (sscanf(row, "width %d %u %u %lf %c", &area, &from, &to, &e, &extra) == 4) {
                if (area >= 0 && area < 8 && from && to && std::isfinite(e) && e >= settings_spec::kMinRoadWidthM)
                    g_roadWidths[bank::RoadWidthKey(area, from, to)] = std::min(e, settings_spec::kMaxRoadWidthM);
                continue;
            }
            if (sscanf(row, "shift %d %u %u %lf %c", &area, &from, &to, &e, &extra) == 4) {
                const auto leg = from < to ? g_roadWidths.find(bank::RoadWidthKey(area, from, to)) : g_roadWidths.end();
                if (leg != g_roadWidths.end() && bank::ValidSides({leg->second.total, e})) leg->second.shift = e;
                continue;
            }
            if (sscanf(row, "%23s %llu %lf %c", tag, &k, &e, &extra) != 3 || !std::isfinite(e) || e < 0) continue;
            if (!strcmp(tag, "grade") && e <= 30) SetGradeChoice(k, {e});
            if (!strcmp(tag, "vertical") && e <= 200) SetGradeChoice(k, {-1, e});
        }
        fclose(f);
        if (!g_bankE.empty()) ml->Log(MOD, "curve banks: %zu from %s", g_bankE.size(), file.c_str());
    }
}
// Loop roads (loop.h) go beside the radii too, in <save>_loops.txt ("area id id ..." lines): per save, as the ids are.
static std::string LoopsFile(const std::string& radiiFile) { return loop::FileBeside(radiiFile); }
static void SaveLoops(const std::string& scratch) {
    session::Timer timer{session::costs.io};
    if (Guest()) return;                                      // a guest writes none (W6-1), as SaveRadii / SaveLocks
    const std::string file = LoopsFile(g_radiiFile);
    if (file.empty()) return;                                 // the site is not known yet: held until it is
    if (!g_loops.Any() && !Exists(file)) return;
    PutFile(file, loop::Write(g_loops), true, scratch);
}
static std::string RoadPathsFile(const std::string& radiiFile) { return roadpath::FileBeside(radiiFile); }
static void SaveRoadPaths(const std::string& scratch) {
    session::Timer timer{session::costs.io};
    if (Guest()) return;
    const std::string file = RoadPathsFile(g_radiiFile);
    if (file.empty()) return;
    if (!g_roadPaths.Any() && !Exists(file)) return;
    PutFile(file, roadpath::Write(g_roadPaths), true, scratch);
}
static void ReadRoadPaths(const std::string& radiiFrom) {
    const std::string file = RoadPathsFile(radiiFrom);
    if (FILE* f = file.empty() ? nullptr : stake::Open(file, "r")) {
        std::string t; char buf[4096]; size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) t.append(buf, n);
        fclose(f);
        g_roadPaths = roadpath::Read(t);
        int k = 0; for (const auto& c : g_roadPaths.col) if (c.manual) k++;
        if (k) ml->Log(MOD, "road paths: %d colour(s) from %s", k, file.c_str());
    }
}
static void ReadLoops(const std::string& radiiFrom) {
    const std::string file = LoopsFile(radiiFrom);
    if (FILE* f = file.empty() ? nullptr : stake::Open(file, "r")) {
        std::string t; char buf[4096]; size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) t.append(buf, n);
        fclose(f);
        g_loops = loop::Read(t);
        int k = 0; for (bool b : g_loops.on) k += b;
        if (k) ml->Log(MOD, "loop roads: %d from %s", k, file.c_str());
    }
}
// Drops radii / banks whose stick is gone (bendkeys.h), so a later stick with that id does not inherit them.
// kFuture (after a load): ids the game has not handed out yet; kAbsent (the game saved): every id not held now.
// Only the host's (or a lone player's) own read sticks; a deleted stick's radius still comes back on undo (its Was).
static void PruneBends(bendkeys::Mode mode, const char* why) {
    if (g_independent) return;
    if (!g_live || !g_areas || g_radiiFile.empty() || Guest()) return;
    Area a[8] = {};
    if (!AreasAt(g_areas, a, true)) return;
    bendkeys::Colour c[8];
    std::vector<stake::Stick> st;
    for (int i = 0; i < 8; i++) {
        st.resize((a[i].e - a[i].b) / 24);
        if (!st.empty() && !CopySticks(a[i], st.data())) return;
        c[i].known = true; c[i].next = a[i].next;
        for (auto& x : st) c[i].ids.push_back(x.id);
    }
    const size_t r = bendkeys::Prune(g_radius, c, mode), b = bendkeys::Prune(g_bankE, c, mode);
    if (r) SaveRadii();
    const bool vertical = bendkeys::Prune(g_gradeRadiusM, c, mode);
    if (bendkeys::Prune(g_gradeM, c, mode) || vertical || b) SaveBank();
    if (stretches::Prune(g_stretches, c, mode)) SaveStretches();
    if (mode == bendkeys::kAbsent) {                          // loop roads & road paths: the deleted sticks kept for undo go
        bool lp = false, rp = false;
        for (int i = 0; i < 8; i++) {
            lp |= loop::Prune(g_loops, i, c[i].ids);
            rp |= roadpath::Prune(g_roadPaths, i, c[i].ids);
        }
        if (lp) SaveLoops();
        if (rp) SaveRoadPaths();
    }
    if (r || b) ml->Log(MOD, "curve radii: %zu radius and %zu bank setting(s) dropped for sticks no longer there (%s)", r, b, why);
    if ((r || b) && session::record) evidence::Event("prune_bends", evidence::Object{}.Add("why", why).Add("radii", int(r)).Add("banks", int(b)));
}
// the save's radii (a new game: none); a save with no file starts from the old per-map one. Radii set before the
// site was known are kept on top.
static void LoadRadii(const std::string& site, const std::string& save) {
    auto heldWidths = g_atSite.empty() ? std::move(g_roadWidths) : decltype(g_roadWidths){};
    g_roadWidths.clear();
    std::map<uint64_t, double> held, heldBank, heldGrade, heldVertical; std::vector<stretches::Stretch> heldStretches; if (g_atSite.empty()) { held.swap(g_radius); heldBank.swap(g_bankE); heldGrade.swap(g_gradeM); heldVertical.swap(g_gradeRadiusM); heldStretches.swap(g_stretches); }
    loop::Set heldLoops; if (g_atSite.empty()) std::swap(heldLoops, g_loops);
    roadpath::Set heldPaths; if (g_atSite.empty()) std::swap(heldPaths, g_roadPaths);
    const unsigned heldLocks = g_atSite.empty() ? g_lockedColours : 0;   // locked on the map before the site was named (W6-2)
    g_radius.clear(); g_bankE.clear(); g_gradeM.clear(); g_gradeRadiusM.clear(); g_loops = loop::Set(); g_roadPaths = roadpath::Set(); g_atSite = site; g_atSave = save;
    g_radiiFile = SaveFile("_curve_radii.txt");
    SyncNames(false, true); // Even a second unnamed game on the same site is a new owner.
    LoadStretches();
    if (save.empty()) g_lockedColours = 0; else LoadLocks();
    if (heldLocks) { g_lockedColours |= heldLocks; SaveLocks(); }
    if (!heldStretches.empty()) { g_stretches.insert(g_stretches.end(), heldStretches.begin(), heldStretches.end()); SaveStretches(); }
    g_pruneAt = GetTickCount64() + 3000;                      // once the sticks read are this save's
    const std::string old = persave::Legacy(SitesDir(), site, "_curve_radii.txt");
    std::string from = save.empty() ? std::string() : g_radiiFile;
    if (persave::Seed(save, Exists(g_radiiFile), Exists(old))) { from = old; ml->Log(MOD, "curve radii: %s has none yet: starting from the per-map %s", g_radiiFile.c_str(), old.c_str()); }
    if (FILE* f = from.empty() ? nullptr : stake::Open(from, "r")) {
        unsigned long long k; double r;
        while (fscanf(f, "%llu %lf", &k, &r) == 2) if (std::isfinite(r) && r > 0 && r < 10000) g_radius[k] = r;
        fclose(f);
    }
    ml->Log(MOD, "curve radii: %zu for site %s, save %s (%s)", g_radius.size(), site.c_str(), save.empty() ? "(not saved yet)" : save.c_str(), g_radiiFile.c_str());
    const std::string bankFrom = persave::BankSource(g_radiiFile, from, !save.empty() && Exists(BankFile(g_radiiFile)));
    if (!bankFrom.empty()) ReadBank(bankFrom);
    if (!save.empty()) { ReadLoops(g_radiiFile); ReadRoadPaths(g_radiiFile); }   // loops & road paths: per save only
    for (int a = 0; a < 8; a++) if (heldLoops.on[a]) { g_loops.on[a] = true; g_loops.ids[a] = heldLoops.ids[a]; }
    if (heldLoops.Any()) SaveLoops();
    for (int a = 0; a < 8; a++) if (heldPaths.col[a].Active()) g_roadPaths.col[a] = heldPaths.col[a];
    if (heldPaths.Any()) SaveRoadPaths();
    for (auto& kv : held) g_radius[kv.first] = kv.second;
    for (auto& kv : heldBank) g_bankE[kv.first] = kv.second;
    if (!held.empty()) SaveRadii();
    for (auto& kv : heldGrade) SetGradeChoice(kv.first, {kv.second});
    for (auto& kv : heldVertical) SetGradeChoice(kv.first, {-1, kv.second});
    for (const auto& [key, width] : heldWidths) g_roadWidths[key] = width;
    if (!heldBank.empty() || !heldGrade.empty() || !heldVertical.empty() || !heldWidths.empty()) SaveBank();
}
// Follows the log (when it changes, at most every 2 s): the site named late, another save opened, a save-as or a
// new game's first save (what is held goes to the new save's file; the unsaved file is removed). Owners too.
static void ResetDesign();
static void ResetRadial();
// Another save opened while the save queue still writes: wait for it, but at most kLoadWaitMs (W6-6: a hung write on a
// stuck OneDrive / network folder must not keep the old save's state, and its file names, in use for ever).
static constexpr ULONGLONG kLoadWaitMs = 5000;
static ULONGLONG g_loadWaitSince = 0;
static bool HoldLoad(bool busy, ULONGLONG now) {
    if (!busy) { g_loadWaitSince = 0; return false; }
    if (!g_loadWaitSince) g_loadWaitSince = now;
    if (now - g_loadWaitSince < kLoadWaitMs) return true;
    g_loadWaitSince = 0;
    ml->Log(MOD, "save I/O: still writing %zu file(s) after %llu s: opening the new save anyway", g_saveQ.Size(), kLoadWaitMs / 1000);
    Say("Still saving the last save's files (slow folder?): opening the new save anyway");
    return false;
}
// Check for a recycled slot before any of its companion files are written.
// Brand new slots have no companions and need no history scan.
static bool PrepareFirstSlot(const std::string& save) {
    if (g_projectLog.empty()) return true;
    const auto draft = DraftPath();
    const auto folder = draft.parent_path().parent_path();
    for (const char* suffix : project_draft::companions) {
        if (MissingProject(persave::File(SitesDir(), g_atSite, save, suffix))) continue;
        const auto history = project_draft::History(g_projectLog.parent_path(), save);
        if (!history.deleted || history.first != draft.stem()) return true;
        if (!project_draft::Retire(folder, save, history.first)) {
            Say("Could not archive the previous save. Check the output folder.");
            return false;
        }
        ml->Log(MOD, "S&D points: archived previous slot %s before first save", save.c_str());
        break;
    }
    return true;
}
// On leaving a site the game's previous live arrays may already be gone.
// Carry the in-memory settings, without dereferencing old game pointers.
static void CarrySave(const std::string& save, bool leaving) {
    const bool fresh = g_atSave.empty();                  // a new game's first save: move its files, not copy
    const auto scratchRadii = fresh ? g_radiiFile : std::string{};
    const auto scratchRamps = fresh ? SaveFile("_ramps.txt") : std::string{};
    const auto scratchLocks = fresh ? SaveFile("_locks.txt") : std::string{};
    const auto ownWas = SaveFile("_owners.txt");
    // An unopened project still belongs to the loaded slot. An intervening
    // Save As collision must never become the source for the next copy.
    const auto previous = g_saveSolo && !g_projectLoaded ? g_dormantSource : g_atSave;
    if (fresh && g_saveSolo && crewpoints::OwnsSave() && !PrepareFirstSlot(save)) return;
    g_atSave = save; g_radiiFile = SaveFile("_curve_radii.txt");
    SyncNames(true);
    if (g_saveSolo) CarryProject(previous);
    // Only carry a choice alongside a successfully linked project. A Save As
    // collision must leave the destination's project and preference alone.
    if (g_saveSolo && g_projectLoaded && !g_projectPath.empty() && crewpoints::OwnsSave()) {
        if (RememberSource()) {
            if (!g_sourceDraft.empty()) DeleteFileW(g_sourceDraft.c_str());
            g_sourceDraft.clear();
        } else Say("Could not remember the design source for this save.");
    }
    const std::string ownNew = SaveFile("_owners.txt");
    if (!leaving) PruneBends(bendkeys::kAbsent, "the game saved");
    if (!g_radius.empty() || Exists(g_radiiFile) || Exists(persave::Legacy(SitesDir(), g_atSite, "_curve_radii.txt")))
        SaveRadii(scratchRadii);                          // so it is never seeded
    if (!g_bankE.empty() || !g_gradeM.empty() || !g_gradeRadiusM.empty() || !g_roadWidths.empty() ||
        Exists(BankFile(g_radiiFile))) SaveBank(BankFile(scratchRadii));
    SaveStretches(scratchRamps);
    SaveLocks(scratchLocks);
    SaveLoops(LoopsFile(scratchRadii));                  // and the loop roads (none now: an old file there is emptied)
    SaveRoadPaths(RoadPathsFile(scratchRadii));
    const bool ownsFile = ownWas != mpown::g_unclaimed;
    // A guest can follow the host's Save As into a slot with local rules.
    // Neither the cached table nor a file from the old slot belongs there.
    if (!Guest() && (mpown::g_file == ownWas || (ownsFile && Exists(ownWas)))) {
        bool saved;
        if (mpown::g_file == ownWas) { mpown::g_file = ownNew; saved = mpown::Save(); }
        else saved = CopyFileW(W(ownWas).c_str(), W(ownNew).c_str(), FALSE) != FALSE;
        if (!saved) SayLater("Could not save %s. Check the output folder.", SaveLeaf(ownNew).c_str());
        else if (fresh && ownsFile && ownWas != ownNew) DeleteFileW(W(ownWas).c_str());
    }
    ml->Log(MOD, "curve radii: the game saved to %s: %zu radii now in %s", save.c_str(), g_radius.size(), g_radiiFile.c_str());
    FlushSaves("the game saved");                         // the files of the save are on disk with it
}
// Some loaders report a session during the first frame of Continue, before
// the solo site is ready. Attach the project once, starting at this exact
// position after checking any writes since the initial observed load.
static void AttachSoloProject(project_draft::WriteCursor through) {
    g_saveSolo = true;
    g_attachedOnline = !SoloSession();
    g_saveWrites = std::move(through);
    g_startupSaveWrites = {};
    if (!g_dormantConflict) {
        g_dormantSource = g_atSave;
        if (project_draft::Recover(W(SitesDir() + "\\" + g_atSite), g_projectLog.parent_path(), g_atSave))
            ml->Log(MOD, "S&D points: recovered first save for %s/%s", g_atSite.c_str(), g_atSave.c_str());
    }
    g_restorePoints = !g_dormantSource.empty() && project_draft::WantsPoints(
        W(persave::File(SitesDir(), g_atSite, g_dormantSource, project_draft::SourceSuffix)));
}

static void CheckLateSolo(ULONGLONG now) {
    if (g_saveSolo || g_atSite.empty() || g_projectLog.empty() || now < g_nextSoloCheck) return;
    g_nextSoloCheck = now + 250;
    if (!crewpoints::OwnsSave()) return;
    auto startup = g_startupSaveWrites;
    SavePoll poll;
    const auto info = ReadSite(&poll, true, &startup);
    if (!poll.read || !poll.complete || !startup.next || poll.through.generation != g_saveLogGeneration ||
        g_projectLog != W(info.log) || info.loadOffset != g_projectLoadOffset || SiteKey(info) != g_atSite ||
        persave::SaveSlug(poll.event.path) != g_atSave || !crewpoints::OwnsSave()) return;
    auto previous = g_dormantSource;
    for (const auto& name : poll.writes) {
        if (previous.empty() && !PrepareFirstSlot(name)) return;
        if (name != previous && !CopyDormantProject(g_dormantSource, name)) return;
        previous = name;
    }
    if (!crewpoints::OwnsSave()) return;
    AttachSoloProject(std::move(poll.through));
    ml->Log(MOD, "S&D points: confirmed solo after site load, restore=%d", int(g_restorePoints));
}

// F8 records the last native edit check without reading the log again or exposing save names.
static const char* g_lastNativeSlotCheck = "none";
static bool FollowSave(bool beforeProjectMutation = false, const char** refusal = nullptr) {
    const ULONGLONG now = GetTickCount64();
    if (!beforeProjectMutation) CheckLateSolo(now);
    if (!beforeProjectMutation && now < g_followAt) return true;
    session::Timer timer{session::costs.io};
    static std::string s_log; static ULONGLONG s_size = 0; static FILETIME s_t{};
    if (!beforeProjectMutation) {
        g_followAt = now + 2000;
        std::string log; ULONGLONG size = 0; FILETIME mtime{};
        if (PumpUp()) {                                      // the normal poll uses the pump's last look
            std::lock_guard<std::mutex> lock(g_logLk);
            const LogStat& st = g_logStat;
            if (!st.ok) { g_followAt = now + 100; return false; }
            log = st.path; size = st.size; mtime = st.t;
        } else {
            log = NewestLog();
            WIN32_FILE_ATTRIBUTE_DATA fa{};
            if (log.empty() || !GetFileAttributesExW(W(log).c_str(), GetFileExInfoStandard, &fa)) return false;
            size = (ULONGLONG(fa.nFileSizeHigh) << 32) | fa.nFileSizeLow; mtime = fa.ftLastWriteTime;
        }
        if (!g_atSite.empty() && log == s_log && size == s_size && CompareFileTime(&s_t, &mtime) == 0) {
            // A fresh edit or solo check may already have detected different
            // bytes even when a replacement kept its size and timestamp.
            std::lock_guard<std::mutex> lock(g_logLk);
            if (g_saveLogGeneration == g_logGen) return true;
        }
        s_log = log; s_size = size; s_t = mtime;
    }
    const auto previous = g_saveSolo ? g_saveWrites : project_draft::WriteCursor{};
    SavePoll poll;
    const auto info = ReadSite(&poll, beforeProjectMutation);
    const auto& ev = poll.event;
    const std::string site = SiteKey(info);
    const std::string save = persave::SaveSlug(ev.path);
    if (beforeProjectMutation &&
        (!poll.read || !poll.complete || !g_saveWrites.next || site != g_atSite ||
         g_projectLog != W(info.log) || g_projectLoadOffset != info.loadOffset)) {
        // A partial write or load boundary cannot identify the edited slot.
        // The ordinary site poll still owns that transition and its writes.
        if (refusal) *refusal = !poll.read ? "log-unavailable" : !poll.complete ? "partial-log" : "load-boundary";
        g_saveWrites = previous;
        return false;
    }
    // Several Save As writes can complete in one two-second poll, including
    // a return to the starting slot. Apply them in order outside g_logLk.
    const bool sameLoad = g_projectLog == W(info.log) && g_projectLoadOffset == info.loadOffset &&
        g_saveLogGeneration == poll.through.generation && site == g_atSite;
    if (g_saveSolo && !poll.writes.empty()) {
        if (crewpoints::OwnsSave()) {
            for (const auto& name : poll.writes) {
                if (name == g_atSave) continue;
                CarrySave(name, !g_saveWrites.next);
                if (g_atSave != name) {
                    // Archive refused. Retry the first write before any later Save As.
                    g_saveWrites = previous;
                    s_log.clear();
                    if (refusal) *refusal = "archive-blocked";
                    return false;
                }
            }
        } else if (sameLoad && (!g_saveWrites.next ||
                   std::any_of(poll.writes.begin(), poll.writes.end(),
                               [](const auto& name) { return name != g_atSave; }))) {
            // A host can have attached as solo during startup. Consume ordinary
            // autosaves, but defer the entire batch if ANY write changed slots,
            // even if the last write returned to this one.
            if (refusal) *refusal = g_saveWrites.next ? "pending-save-as" : "load-boundary";
            g_saveWrites = previous;
            s_log.clear();
            return false;
        }
    }
    if (beforeProjectMutation) {
        if (refusal && save != g_atSave) *refusal = "slot-mismatch";
        return save == g_atSave;
    }
    const bool newLoad = !g_projectLog.empty() && site != "site" && !sameLoad;
    switch (newLoad ? persave::kLoad : persave::Next(g_atSite, g_atSave, site, ev)) {
    case persave::kStay: return true;
    case persave::kLoad:
        if (HoldLoad(g_saveQ.Busy(), now)) {
            // Retry the same log event once its files are ready, without blocking a frame.
            s_log.clear();
            g_followAt = now + 100;
            return false;
        }
        // another save opened without a new site load seen: its stick ids are another save's, so the undo steps go
        // (a new load normally clears them already; "" = the log naming the site late, the same sticks: kept)
        if (!g_atSite.empty() && !g_undo.Empty()) ml->Log(MOD, "undo: another save opened, undo steps cleared");
        if (!g_atSite.empty()) {
            ResetDesign();
            if (site != g_atSite) { g_eg.Clear(); g_egOn = g_egLoaded = false; }
        }
        g_projectLog = W(info.log);
        g_projectLoadOffset = info.loadOffset;
        g_saveLogGeneration = poll.through.generation;
        g_nextSoloCheck = 0;
        g_startupSaveWrites = poll.through;
        g_dormantSource = save;
        LoadRadii(site, save);
        if (crewpoints::OwnsSave()) AttachSoloProject(std::move(poll.through));
        // A failed first save can leave another visit's unnamed table here.
        mpown::g_unclaimed = save.empty() ? SaveFile("_owners.txt") : std::string{};
        if (mpown::g_online || mpown::g_open) mpown::Load();
        else if (save.empty()) mpown::g_file.clear();
        return true;
    case persave::kCarry:
        if (!g_saveSolo) CarrySave(save, false); // Solo writes were handled above, up to the first load boundary.
        return true;
    }
    return false;
}

static bool PrepareProjectMutation() {
    using crewpoints::Role;
    const auto role = crewpoints::CurrentRole();
    if (role == Role::Guest) {
        const auto path = crewpoints::GuestPath();
        if (!path.empty() && (!g_projectLoaded || (crewpoints::projectGuest && path == g_projectPath))) return true;
        Say("Waiting for the game to identify this session. Try again in a moment.");
        return false;
    }
    if (role == Role::Save && !crewpoints::projectGuest && g_saveSolo && FollowSave(true) && crewpoints::OwnsSave()) return true;
    Say("Waiting for the game to identify this save. Try again when the save is ready.");
    return false;
}

// Guard player actions before they change live marks or companion metadata.
// Load, Save As and teardown already own their target and call the writers directly.
// Recheck once per pending batch, too. An incomplete line pauses it until
// the next frame. A real load lets the ordinary poll reset the old batch.
static bool NativeSlotReady() {
    // A host who never played this load solo keeps the check they had before S&D points worked online.
    if (g_projectLog.empty() || ((!g_saveSolo || g_attachedOnline) && !SoloSession())) {
        g_lastNativeSlotCheck = g_projectLog.empty() ? "no-log" : "multiplayer";
        return true;
    }
    g_lastNativeSlotCheck = g_saveSolo ? "ready" : "awaiting-solo";
    return g_saveSolo && FollowSave(true, &g_lastNativeSlotCheck);
}
static bool PrepareNativeMutation() {
    if (NativeSlotReady()) return true;
    Say("Waiting for the game to identify this save. Try again when the save is ready.");
    return false;
}

// Every feature of the design shown now (the game's live sticks, or the design file) written for Civil 3D:
// LandXML feature lines (PlanFeatures, "GreenPad" / "BlackRoad", pads closed) that Civil 3D imports and
// dt_sticks.py import reads back, a PNEZD csv with "GREEN PAD" descriptions, and dt_sticks.py's own csv.
static std::string ShareDir(); static std::string CadDir(); static void PrepareFolders(); static void ScanImports(int source = 0);
static void ExportDesign() {
    session::Timer timer{session::costs.io};
    if (!g_design.Stakes()) { Say("Export: no design or sticks to write"); return; }
    SiteInfo si = ReadSite();
    PrepareFolders();
    const std::string name = Slug(si.name) + "_design_" + Stamp(), dir = CadDir() + "\\" + name;
    if (!MakeDir(dir)) { Say("Export: cannot make %s", dir.c_str()); return; }
    FILE* x = stake::Open((dir + "\\" + name + ".xml"), "w");
    FILE* c = stake::Open((dir + "\\" + name + ".csv"), "w");
    FILE* g = g_independent ? nullptr : stake::Open((dir + "\\" + name + ".sticks.csv"), "w");
    if (!x || !c || (!g && !g_independent)) { if (x) fclose(x); if (c) fclose(c); if (g) fclose(g); Say("Export: cannot write in %s", dir.c_str()); return; }
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(x, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
               "<LandXML xmlns=\"http://www.landxml.org/schema/LandXML-1.2\" version=\"1.2\" date=\"%04d-%02d-%02d\" time=\"%02d:%02d:%02d\">\n"
               "  <Units><Metric areaUnit=\"squareMeter\" linearUnit=\"meter\" volumeUnit=\"cubicMeter\" temperatureUnit=\"celsius\" pressureUnit=\"milliBars\" angularUnit=\"decimal degrees\" directionUnit=\"decimal degrees\"/></Units>\n"
               "  <Application name=\"Survey and Design (Dirt Town mod)\" version=\"%s\"/>\n"
               "  <PlanFeatures name=\"%s\">\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, kModVersion, name.c_str());
    stake::Share share; share.site = si.name; share.mod = kModVersion; share.source = si.source; share.sourceHash = FileHash(si.sourceAbs);
    { DtMap m{}; if (g_site && DtMapRect(g_site, &m)) share.map = {m.w, m.h, m.ox, m.oz, double(m.cell)}; }   // the .dtdesign: the same sticks, for another player
    { char b[32]; snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute); share.exported = b; }
    if (g) fprintf(g, "colour,mode,x,z,elev,radius,bank\n");    // radius: a bend's, empty for the default; bank: its set bank %, empty when not set
    int pn = 1, single = 0;
    // a design file's features get the game colour their name holds ("Green pad"), else the next unused colour,
    // so the .sticks.csv always imports with dt_sticks.py
    bool used[8] = {};
    auto colourIn = [](const std::string& name) {
        const std::string l = stake::Lower(name);
        for (int k = 0; k < 8; k++) if (l.find(stake::Lower(stake::kStickCol[k])) != std::string::npos) return k;
        return -1;
    };
    for (auto& ft : g_design.f) { int k = ft.area >= 0 ? ft.area : colourIn(ft.name); if (k >= 0) used[k & 7] = true; }
    auto xmlEsc = [](const std::string& v) {
        std::string o;
        for (char ch : v) { if (ch == '&') o += "&amp;"; else if (ch == '<') o += "&lt;"; else if (ch == '>') o += "&gt;"; else if (ch == '"') o += "&quot;"; else o += ch; }
        return o;
    };
    std::map<std::pair<int, uint32_t>, int> shareIdxByColId;
    int shareColCount[8] = {};
    for (auto& ft : g_design.f) {
        int ck = ft.area >= 0 ? ft.area : colourIn(ft.name);
        if (ck < 0) for (int k = 0; k < 8 && ck < 0; k++) if (!used[k]) { ck = k; used[k] = true; }
        const std::string stickCol = !g_independent && ck >= 0 ? stake::Lower(stake::kStickCol[ck & 7]) : "";
        if (!stickCol.empty() && !ft.pad && ft.closed && ft.pts.size() >= 3 && !(ft.area >= 0 && g_roadPaths.col[ft.area].manual))
            share.loop[ck & 7] = true;
        const std::string lname = stake::Lower(ft.name);
        const bool named = lname.find("pad") != std::string::npos || lname.find("road") != std::string::npos;
        std::string col = !g_independent && ft.area >= 0 ? stake::kStickCol[ft.area] : ft.name, nm;
        for (char ch : col) if (ch != ' ') nm += ch;
        if (!g_independent && ft.area >= 0) nm += ft.pad ? "Pad" : "Road";
        nm = xmlEsc(nm);
        if (ft.pts.size() < 2) single++;
        const size_t rn = stake::Ring(ft);
        std::vector<stake::P> pts, every, inner(ft.pts.begin() + rn, ft.pts.end());
        stake::ExportPoints(ft, &pts, &every);                 // a pad (or a loop road) as a closed feature line
        auto line = [&](const std::string& fname, const std::vector<stake::P>& q) {
            fprintf(x, "    <PlanFeature name=\"%s\">\n      <CoordGeom>\n", fname.c_str());
            for (size_t i = 0; i + 1 < q.size(); i++)
                fprintf(x, "        <Line><Start>%.4f %.4f %.4f</Start><End>%.4f %.4f %.4f</End></Line>\n",
                        -q[i].z + g_n0, q[i].x + g_e0, q[i].y, -q[i + 1].z + g_n0, q[i + 1].x + g_e0, q[i + 1].y);
            fprintf(x, "      </CoordGeom>\n    </PlanFeature>\n");
        };
        if (pts.size() > 1) line(nm, pts);
        // the sticks inside a pad (its peaks / dips): "<Colour>PadInner", a point list of the same colour that dt_sticks
        // plants with the ring; the game shapes the pad over all of them
        if (!inner.empty()) {
            fprintf(x, "    <PlanFeature name=\"%sInner\">\n      <CoordGeom>\n        <PntList3D>", nm.c_str());
            for (auto& q : inner) fprintf(x, "%s%.4f %.4f %.4f", &q == &inner[0] ? "" : " ", -q.z + g_n0, q.x + g_e0, q.y);
            fprintf(x, "</PntList3D>\n      </CoordGeom>\n    </PlanFeature>\n");
        }
        std::string desc = stake::Lower(col); for (auto& ch : desc) ch = (char)toupper((unsigned char)ch);
        if ((!g_independent && ft.area >= 0) || !named) desc += ft.pad ? " PAD" : " ROAD";
        for (auto& ch : desc) if (ch == ',' || ch == '"') ch = ' ';         // one description per feature: PNEZD readers group by it
        pts = every;                                          // the csv files: every stick once (a loop's closing point is not one, #13)
        for (size_t i = 0; i < pts.size(); i++) {
            fprintf(c, "%d,%.4f,%.4f,%.4f,%s\n", pn++, -pts[i].z + g_n0, pts[i].x + g_e0, pts[i].y, desc.c_str());
            if (!stickCol.empty()) {
                const double r = ft.pad ? 0 : ChosenR(ft.area, size_t(&ft - g_design.f.data()), pts[i]);   // the bend's radius travels with it
                const double bk = ft.pad ? -1 : ChosenBank(ft.area, size_t(&ft - g_design.f.data()), pts[i]);   // and its bank, when set
                char rs[32] = "", bs[32] = ""; if (r > 0) snprintf(rs, sizeof rs, "%g", r); if (bk >= 0) snprintf(bs, sizeof bs, "%.17g", bk);
                fprintf(g, "%s,%s,%.4f,%.4f,%.4f,%s,%s\n", stickCol.c_str(), ft.pad ? "pad" : "road", pts[i].x, pts[i].z, pts[i].y, rs, bs);
                share.sticks.push_back({ck & 7, !ft.pad, pts[i].x, pts[i].z, pts[i].y});
                if (pts[i].id) shareIdxByColId[{ck & 7, pts[i].id}] = shareColCount[ck & 7];
                shareColCount[ck & 7]++;
                share.sticks.back().r = r; share.sticks.back().b = bk;
                if (ft.pad) share.padMaxEdge = g_padMaxEdge;
                else {
                    const auto key = BendKey(ft.area, size_t(&ft - g_design.f.data()), pts[i]);
                    auto& k = share.sticks.back();
                    k.grade = GradeSetting(key);
                    k.gradeRadius = GradeRadiusSetting(key);
                    if (ft.area < 0 && k.grade < 0 && k.gradeRadius < 0) {
                        k.grade = pts[i].grade;
                        k.gradeRadius = pts[i].gradeRadius;
                    }
                }
                {                                      // the ground under it: the original where captured, else now
                    float gy = 0; stake::ShareStick& k = share.sticks.back();
                    if (g_eg.Result().Valid() && !g_eg.Result().Empty() && g_eg.Result().Height(float(k.x), float(k.z), &gy) && std::isfinite(gy)) k.g = gy;
                    else if (g_site && DtGround(g_site, float(k.x), float(k.z), &gy) && std::isfinite(gy)) k.g = gy;
                }
            }
        }
    }
    for (int a = 0; !g_independent && a < 8; a++) {
        if (!g_roadPaths.col[a].manual) continue;
        share.manualPath[a] = true;
        auto idxOf = [&](uint32_t id) -> int {
            auto it = shareIdxByColId.find({a, id});
            return it != shareIdxByColId.end() ? it->second : -1;
        };
        for (const auto& ft : g_design.f) {
            if (ft.area != a || ft.pad) continue;
            if (ft.unlinked) {
                for (const auto& q : ft.pts) if (int ix = idxOf(q.id); ix >= 0) share.unlinked[a].push_back(ix);
            } else {
                stake::ShareChain sc;
                sc.colour = a; sc.closed = ft.closed;
                sc.tieStart = ft.tieStartId ? idxOf(ft.tieStartId) : -1;
                sc.tieEnd = ft.tieEndId ? idxOf(ft.tieEndId) : -1;
                sc.capStart = ft.capStart; sc.capEnd = ft.capEnd;
                for (const auto& q : ft.pts) if (int ix = idxOf(q.id); ix >= 0) sc.idx.push_back(ix);
                if (!sc.idx.empty()) share.chains.push_back(std::move(sc));
            }
        }
    }
    fprintf(x, "  </PlanFeatures>\n</LandXML>\n");
    const bool bad = ferror(x) || ferror(c) || (g && ferror(g));
    if ((fclose(x) | fclose(c) | (g ? fclose(g) : 0)) != 0 || bad) { Say("Export: writing in %s failed (disk full?)", dir.c_str()); return; }
    if (FILE* f = stake::Open((dir + "\\run_info.txt"), "w")) {
        if (g_independent)
            fprintf(f, "S&D project on %s\nOrigin E0 %g N0 %g (easting = x + E0, northing = -z + N0)\nLandXML feature lines and PNEZD CSV. Single points appear only in CSV.\n", si.name.c_str(), g_e0, g_n0);
        else fprintf(f, "command  in game: export design\nsite     %s\nsource   %s\nwhen     %s\norigin   E0 %g  N0 %g   (easting = x + E0, northing = -z + N0)\n"
                   "files    %s.xml (LandXML feature lines), %s.csv (PNEZD), %s.sticks.csv (dt_sticks.py)\n",
                si.name.c_str(), g_designPath.c_str(), Stamp().c_str(), g_e0, g_n0, name.c_str(), name.c_str(), name.c_str());
        fclose(f);
    }
    // the share file: <output>\share\<site>_<stamp>.dtdesign, the one file to send to another player
    std::string shareName;
    if (g_independent) {
        saveio::Job job;
        job.path = ShareDir() + "\\" + name + ".sdpoints";
        job.createOnly = true;
        job.data = independent::Encode(g_editor.project);
        std::string why;
        if (job.data.empty() || !ExecIo(job,&why)) Say("CAD exported. S&D share failed. %s",why.c_str());
        else {
            shareName = name + ".sdpoints";
            Say("Exported %zu points to share\\%s and CAD files to civil3d.",g_design.Stakes(),shareName.c_str());
        }
    } else if (!share.sticks.empty()) {
        const std::string sp = ShareDir() + "\\" + Slug(si.name) + "_" + Stamp() + ".dtdesign", text = stake::ShareText(share);
        FILE* f = stake::Open(sp, "wb");
        const bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size();
        if ((f ? fclose(f) : -1) == 0 && ok) shareName = sp.substr(sp.rfind('\\') + 1);
        else ml->Log(MOD, "export: could not write the share file %s", sp.c_str());
    }
    if (!g_independent) {
    if (single) Say("Design exported to %s (%d one-stick feature(s) only in the .csv files: a feature line needs 2)", dir.c_str(), single);
    else if (!shareName.empty()) Say("Exported %zu sticks. To share: send share\\%s (FILES opens the folder). CAD files are in civil3d.", g_design.Stakes(), shareName.c_str());
    else Say("Design exported: %zu feature(s), %zu stick(s) to %s", g_design.f.size(), g_design.Stakes(), dir.c_str());
    }
    if (!shareName.empty()) {
        ml->Log(MOD, "export: share file %s\\%s (another player puts it in their <output>\\import folder); CAD files %s", ShareDir().c_str(), shareName.c_str(), dir.c_str());
        if (g_mapOpen && g_map.importOpen && g_map.importFromShare) ScanImports(1);
    }
    Grid og;                                                  // and the original ground as a surface beside it
    if (EgToSurvey(dir, name + "_original_ground", &og)) WriteAsync(std::move(og));
}

// ------------------------------------------------------------------ importing a shared design
// The newest .dtdesign (or .sticks.csv) in <output>\import. First press: what it holds and what it replaces; a
// second press within 10 s plants it through the game's stick tool, 64 edits a frame. Clear all colours in the
// file before planting any of them: a stick can change colour and keep its place. One undo step takes it all back.
static stake::Share g_imp; static std::string g_impFile; static FILETIME g_impTime = {}; static ULONGLONG g_impArm = 0;
struct ImpOp { int area; bool pull; stake::Stick old; double x, z, y; bool road; double r = 0; double b = -1, grade = -1, gradeRadius = -1; };   // pull: old; plant: x z y, r its bend radius, b its set bank %
static std::vector<ImpOp> g_impOps; static size_t g_impAt = 0; static ULONGLONG g_impSaid = 0;
static std::vector<Was> g_impAdded, g_impRemoved;           // the undo step: added first (pulled), then removed (planted back)
static int g_impPlanted[8], g_impSkipped[8], g_impPulled = 0; static bool g_impMode[8], g_impRadii = false, g_impBanks = false;
static bool g_impIn[8], g_impLoopOn[8]; static std::vector<uint32_t> g_impLoopIds[8], g_impPlantedIds[8]; static std::vector<Was> g_impLoopBefore;
static std::string g_impBake;                                // a bake (BakeRoad) using the import's planting: the road's name   // radii: some set (save them at the end)
// Keep the fitted road from the start of planting. Feature indices can shift
// when a lower colour fills up. A section also belongs to its whole road.
struct RoadBake {
    bank::Surface road;
    int chain = 0;
    double width = 0;
    std::vector<std::array<float,3>> pad;
    bool stale = false;

    bool Matches(const bank::Surface& now) const {
        return road.el == now.el && road.cv == now.cv && road.grades == now.grades &&
               road.closed == now.closed && road.crown == now.crown && road.falls == now.falls && road.rough==now.rough && road.widths == now.widths &&
               (!road.widths.empty() || width == g_roadWidth) &&
               road.roadStart == now.roadStart && road.roadEnd == now.roadEnd;
    }
};
static RoadBake g_pendingBake;
static std::vector<bake_sections::Part> g_dividedParts;
static bool g_dividedRoad = false;   // the parts are roads of copied points, not pads
static bool g_dividedHostProject = false;
static crew::Wire::Bytes g_dividedSource;
static std::array<RoadBake,8> g_roadBakes;
static std::string g_bakeWarning;
static uint64_t g_bakesChecked = 0;

// Only run after a geometry rebuild, outside multi-frame changes. Match the
// actual planted coordinates so Undo/Redo and reordering don't depend on IDs.
static void CheckRoadBakes() {
    g_bakeWarning.clear();
    std::string pads;
    for (int col=0; col<8; ++col) {
        auto& saved = g_roadBakes[col];
        if (saved.pad.empty()) continue;
        bool present = false;
        for (const auto& f : g_design.f) {
            if (f.area != col || !f.pad || f.pts.size() != saved.pad.size()) continue;
            std::vector<std::array<float,3>> points;
            for (const auto& p : f.pts) points.push_back({float(p.x),float(p.z),float(p.y)});
            std::sort(points.begin(),points.end());
            present = points == saved.pad;
            break;
        }
        const bool changed = present && std::none_of(g_bank.begin(),g_bank.end(),[&](const auto& s) {
            return s.area == saved.road.area && s.feature < g_design.f.size() &&
                   g_design.f[s.feature].chain == saved.chain && saved.Matches(s);
        });
        if (changed) {
            const std::string note = std::string(stake::kStickCol[saved.road.area]) +
                " road changed. " + stake::kStickCol[col] + " pad still uses the old design. Bake again before grading.";
            if (!saved.stale) {
                ml->Toast(note.c_str());
                ml->Log(MOD, "%s", note.c_str());
            }
            if (pads.empty()) g_bakeWarning = note;
            else pads += ", ";
            pads += stake::kStickCol[col];
        }
        saved.stale = changed;
    }
    if (pads.find(',') != std::string::npos)
        g_bakeWarning = pads + " pads use older road designs. Check them before grading.";
}

static const char* RoadBakeWarning() {
    if (!g_live || g_independent || !g_curves || g_importBusy || g_clearBusy) return "";
    if (g_bakesChecked == g_geomRev && g_bakeWarning.empty()) return "";
    if (Guest()) return "";
    if (g_bakesChecked != g_geomRev) {
        CheckRoadBakes();
        g_bakesChecked = g_geomRev;
    }
    return g_bakeWarning.c_str();
}
static std::string ImportDir() { return OutputRoot() + "\\import"; }   // designs other players sent: Ctrl+Insert reads them
static std::string ShareDir() { return OutputRoot() + "\\share"; }     // your designs, to send: Ctrl+E writes them
static std::string CadDir() { return OutputRoot() + "\\civil3d"; }     // Ctrl+E's LandXML / csv / original-ground files
#include "sync_session.h"
namespace crewpoints {
static std::string GuestPath() {
    if (g_atSite.empty() || g_atSite == "site") return {};
    const auto name = project_draft::GuestFile(syncsteam::HostHint(),syncsteam::hints.guestWorld);
    return name.empty() ? std::string{} : SitesDir() + "\\" + g_atSite + "\\guest\\" + name;
}
}
#include "design_sync_runtime.h"
#include "sync_control.h"
#include "crew_points_runtime.h"
#ifdef SURVEY_CREW_LAB
#include "crew_lab_runtime.h"
#endif
// Up to 0.5.0 the files went to Documents\Dirt Town Surveys (inside OneDrive on many PCs). Once, when the output
// folder is the default one: copy what is there into OutputRoot (site_data\, share\, import\), never overwriting,
// and leave the old folder as it was. site_data\moved_from_documents.txt marks it done.
static void MoveFromDocuments() {
    if (!datadir::Trim(SettingStr("output folder")).empty() || DataRoot().empty()) return;
    const std::string mark = SitesDir() + "\\moved_from_documents.txt";
    if (GetFileAttributesW(W(mark).c_str()) != INVALID_FILE_ATTRIBUTES) return;
    PWSTR docs = nullptr; std::string old;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs))) old = U8(docs) + "\\Dirt Town Surveys";
    CoTaskMemFree(docs);
    int n = 0;
    auto copyAll = [&](const std::string& from, const std::string& to, const char* const* ends) {
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW(W(from + "\\*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::string name = U8(f.cFileName), l = stake::Lower(name);
            bool want = false;
            for (const char* const* e = ends; *e; e++) { const size_t k = strlen(*e); if (l.size() > k && l.compare(l.size() - k, k, *e) == 0) want = true; }
            if (want && CopyFileW(W(from + "\\" + name).c_str(), W(to + "\\" + name).c_str(), TRUE)) n++;   // TRUE: never overwrite
        } while (FindNextFileW(h, &f));
        FindClose(h);
    };
    // the old folder held one radii / owners file per map: copied as they are (each save reads them once, persave.h)
    static const char* const kSite[] = { "_original_ground.dteg", "_original_ground.dteg.bak", "_curve_radii.txt", "_owners.txt", nullptr };
    static const char* const kDesign[] = { ".dtdesign", ".sticks.csv", "_owners.txt", nullptr };
    if (!old.empty() && GetFileAttributesW(W(old).c_str()) != INVALID_FILE_ATTRIBUTES) {
        copyAll(old, SitesDir(), kSite);
        copyAll(old + "\\share", ShareDir(), kDesign);
        copyAll(old + "\\import", ImportDir(), kDesign);
    }
    if (FILE* f = stake::Open(mark, "w")) {
        fprintf(f, "Files copied from %s on first run of this version: %d. That folder was left as it was; delete it when you\n"
                   "are happy everything is here.\n", old.empty() ? "(Documents not found)" : old.c_str(), n);
        fclose(f);
    }
    if (n) { ml->Log(MOD, "folders: copied %d file(s) from %s to %s", n, old.c_str(), OutputRoot().c_str());
             Say("Survey and Design now keeps its files in %s: copied %d from Documents\\Dirt Town Surveys (the old folder is untouched)", OutputRoot().c_str(), n); }
}
static bool IsDir(const std::string& p) { const DWORD a = GetFileAttributesW(W(p).c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
// A custom output folder may contain unrelated sites. Copy only the old
// survey files at the root and one level below it. Leave mixed trees intact.
struct CustomSites { bool found = false, mixed = false; };
static bool SiteLink(const WIN32_FIND_DATAW& entry) {
    // Skip junctions and symbolic links without excluding ordinary cloud files.
    return (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(entry.dwReserved0);
}
static int CopyTree(const std::string& from, const std::string& to, int* bad, CustomSites* custom, bool nested = false) {
    bool ready = !custom;
    if (ready && !MakeDir(to)) { (*bad)++; return 0; }
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW(W(from + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) ++*bad;
        if (custom && nested) custom->mixed = true;
        return 0;
    }
    int n = 0;
    do {
        const std::string name = U8(f.cFileName);
        if (name == "." || name == "..") continue;
        const std::string a = from + "\\" + name, b = to + "\\" + name;
        const bool dir = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (custom && (SiteLink(f) || (dir ? nested : !datadir::LegacySiteFile(name)))) {
            custom->mixed = true;
            continue;
        }
        if (dir) { n += CopyTree(a, b, bad, custom, true); continue; }
        if (custom) custom->found = true;
        if (!ready) {
            if (!MakeDir(to)) { ++*bad; continue; }
            ready = true;
        }
        if (CopyFileW(W(a).c_str(), W(b).c_str(), TRUE)) n++;
        else if (GetLastError() != ERROR_FILE_EXISTS) (*bad)++;      // one already there is kept as it is
    } while (FindNextFileW(h, &f));
    if (GetLastError() != ERROR_NO_MORE_FILES) ++*bad;
    FindClose(h);
    // An empty sibling is not evidence of a survey site. Preserve its path
    // even if another sibling contains only recognized companion files.
    if (custom && nested && !ready) custom->mixed = true;
    return n;
}
// One folder of an older install into its new place: moved whole when the new one is not there yet, else copied in
// (never overwriting) and the old one renamed <name>_old, so the loader no longer installs an old sites\ as maps.
// A folder that does not copy completely is left where it was.
static bool MoveOld(const datadir::Move& m, bool custom) {
    if (!IsDir(m.from)) return false;
    if (custom) {
        WIN32_FIND_DATAW entry;
        HANDLE h = FindFirstFileW(W(m.from).c_str(), &entry);
        if (h == INVALID_HANDLE_VALUE) return false;
        FindClose(h);
        if (SiteLink(entry)) return false;
    }
    MakeDir(datadir::Parent(m.to));
    if (!custom && !IsDir(m.to) && MoveFileExW(W(m.from).c_str(), W(m.to).c_str(), 0)) { ml->Log(MOD, "folders: moved %s to %s", m.from.c_str(), m.to.c_str()); return true; }
    int bad = 0;
    CustomSites scan;
    const int n = CopyTree(m.from, m.to, &bad, custom ? &scan : nullptr);
    if (bad) { ml->Log(MOD, "folders: %d file(s) of %s did not copy to %s: the old folder is left as it was", bad, m.from.c_str(), m.to.c_str()); return !custom && n > 0; }
    if (custom && (!scan.found || scan.mixed)) {
        if (n) ml->Log(MOD, "folders: copied %d survey file(s) from mixed sites folder, originals kept", n);
        return false;
    }
    std::string old = m.from + "_old";
    for (int i = 2; IsDir(old) && i < 100; i++) old = m.from + "_old" + std::to_string(i);
    const bool renamed = MoveFileExW(W(m.from).c_str(), W(old).c_str(), 0) != 0;
    ml->Log(MOD, "folders: copied %d file(s) from %s to %s; the old folder %s", n, m.from.c_str(), m.to.c_str(),
            renamed ? ("is now " + old).c_str() : "could not be renamed (in use?)");
    return true;
}
// Up to 0.8.0 the files lived in the mod's folder (<game>\mods\survey_design), per site in sites\. Once per game
// start, before anything is read: bring them to OutputRoot (datadir.h says why). An `output folder` of the player's
// own keeps its place; only its sites\ becomes site_data\.
static void MoveFromModFolder() {
    static bool done = false;
    if (done) return;
    done = true;
    const std::string root = OutputRoot(), own = datadir::Trim(SettingStr("output folder"));
    std::vector<std::string> olds;
    if (!own.empty()) olds.push_back(root);
    else {
#ifndef SURVEY_STANDALONE
        olds.push_back(ModDir());                                // a folder install, or the zip's unpacked copy
#endif // The standalone DLL lives in the game root. Never migrate folders from there.
        const std::string game = datadir::Parent(datadir::Parent(DataRoot()));   // installed from a zip now: the
        if (!game.empty()) olds.push_back(game + "\\mods\\" + MOD);              // old folder's files, if left behind
        if (olds.size() == 2 && datadir::Same(olds[0], olds[1])) olds.pop_back();
    }
    int moved = 0;
    for (const auto& old : olds)
        for (const auto& m : datadir::FromOld(old, root)) moved += MoveOld(m, !own.empty()) ? 1 : 0;
    if (moved && own.empty()) Say("Survey and Design now keeps its files in %s: moved from the mod's folder", root.c_str());
    else if (moved) Say("Survey and Design: sites\\ in your output folder is now site_data\\");
}
// Up to 0.9.0 `undo edit` defaulted to Numpad0; 0.9.1 makes it Ctrl+Z. The loader keeps a value already in the
// ini, so an upgraded install kept Numpad0. Once per install: an ini still at the old default moves to Ctrl+Z.
// <data>\undo_key_moved.txt marks it done, so a player who sets Numpad0 again keeps it.
static void MoveUndoKey() {
    static bool done = false;
    if (done) return;
    done = true;
    const std::string root = DataRoot();
    if (root.empty()) return;
    const std::string mark = root + "\\undo_key_moved.txt";
    if (GetFileAttributesW(W(mark).c_str()) != INVALID_FILE_ATTRIBUTES) return;
    const std::string was = datadir::Trim(SettingStr("undo edit"));
    const bool old = stake::Lower(was) == "numpad0" || stake::Lower(was) == "numpad 0";
    const bool moved = old && ml->SetSetting && ml->SetSetting(MOD, "undo edit", "Ctrl+Z") == 1;
    if (old && !moved) { ml->Log(MOD, "undo edit: still Numpad0 (the settings file could not be written)"); return; }   // try again next run
    if (!MakeDir(root)) return;
    if (FILE* f = stake::Open(mark, "w")) {
        fprintf(f, "undo edit %s on first run of 0.9.1 or later. Delete this file and the mod checks again.\n",
                moved ? "moved from Numpad0 (the old default) to Ctrl+Z" : ("left as it was (" + (was.empty() ? std::string("default") : was) + ")").c_str());
        fclose(f);
    }
    if (moved) { ml->Log(MOD, "undo edit: Numpad0 (the 0.9.0 default) is now Ctrl+Z");
                 Say("Undo changed from Numpad 0 to %s. You can change it in the mod settings.", KeyOr("undo edit", "the new default").c_str()); }
}
// ML_FRAME isn't guaranteed at the main menu. Keep this startup path free of
// shell/COM calls and legacy migrations while the Windows loader lock is held.
static bool EnsureOutputFolders() {
    const std::string root = OutputRoot();
    for (const auto& dir : {SitesDir(), ImportDir(), ShareDir(), CadDir()}) {
        if (!MakeDirsW(W(dir))) {
            ml->Log(MOD, "folders: cannot create %s", dir.c_str());
            return false;
        }
    }
    auto note = [](const std::string& path, const char* text) {
        if (FILE* f = stake::Open(path, "wx")) {
            const bool written = fputs(text, f) >= 0;
            if (fclose(f) == 0 && written) return;
        } else {
            const DWORD attr = GetFileAttributesW(W(path).c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) return;
        }
        // The folders are usable for data recovery even if a note failed.
        ml->Log(MOD, "folders: cannot create %s", path.c_str());
    };
    note(root + "\\README.txt",
         "Survey and Design for Dirt Town\n\n"
         "Dirt Town keeps wooden Grade Sticks in the game save. In solo play, the source selector\n"
         "switches between Game stakes and a separate S&D project. Check the highlighted source before editing.\n"
         "An empty S&D project does not mean your game stakes are gone. Stow the game's Grade Sticks tool\n"
         "before working on your project. The tool can change real wooden stakes in either view.\n\n"
         "Keep site_data\\ with the matching save. It includes <site>_original_ground.dteg for cut and fill.\n"
         "Look in site_data\\<site>\\ for the files created as you work on a named save.\n"
         "  <save>_points.sdpoints     S&D roads, pads and joins. Edits save separately from the game.\n"
         "  <save>_design_source.txt   The last source you chose.\n"
         "  <save>_curve_bank.txt      Bank, grade and road width settings for game stakes.\n"
         "  <save>_road_paths.txt      Manual paths and branches for game stakes.\n"
         "Other files include bend radii, loops, ramps, locks, names, owners, backups and pending work.\n\n"
         "Before upgrading or rolling back, close the game. Back up the game save, this output folder,\n"
         "mod_configs\\survey_design.ini and the mod ZIP together. Restore matching copies together.\n"
         "Keep a dedicated output folder per profile if two profiles use the same site and save names.\n\n"
         "With Game stakes selected, File > Export writes .dtdesign files to share\\ and CAD files to civil3d\\.\n"
         "With S&D points selected, File > Export writes .sdpoints to share\\ and CAD files to civil3d\\.\n"
         "Check the KEYS card for your shortcuts.\n");
    note(ImportDir() + "\\README.txt",
         "Planting a shared design changes wooden game stakes. Back up the save and its site_data first.\n"
         "Put a .dtdesign or .sticks.csv file here. On the same map choose Game stakes and open File > Import.\n"
         "Use Plant once to preview. Check the map and which colours will be replaced. Confirm only if intended.\n"
         "The import design shortcut previews the newest file. Press it again within 10 seconds to plant.\n"
         "To cancel, let the preview expire.\n\n"
         "In S&D points mode, Add accepts .sdpoints, .dtdesign and .sticks.csv files on the same map.\n"
         "Confirm within 10 seconds to append elements without touching game stakes. Undo removes the import.\n");
    return true;
}
static void PrepareFolders() {
    MoveFromModFolder();
    if (EnsureOutputFolders()) MoveFromDocuments();
}
static void OpenFolder(const std::string& dir) {
    session::Timer timer{session::costs.io};
    MakeDir(dir);
    const HINSTANCE r = ShellExecuteW(nullptr, L"open", W(dir).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) Say("Cannot open %s", dir.c_str());
    else Say("Opened %s (alt-tab to it)", dir.c_str());
}
static bool NewestShare(std::string* path, FILETIME* when) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW(W(ImportDir() + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool got = false;
    do {
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const std::string n = U8(f.cFileName), l = stake::Lower(n);
        auto ends = [&](const char* e) { const size_t k = strlen(e); return l.size() > k && l.compare(l.size() - k, k, e) == 0; };
        if (!ends(".dtdesign") && !ends(".sticks.csv") && !(g_independent && ends(".sdpoints"))) continue;
        if (!got || CompareFileTime(&f.ftLastWriteTime, when) > 0) { *when = f.ftLastWriteTime; *path = ImportDir() + "\\" + n; got = true; }
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return got;
}
// A divided bake owns whole, previously empty colours. Re-read them at each
// frame boundary so a concurrent edit cannot quietly join the next batch.
static bool DividedPadsCurrent() {
    Area areas[8]{};
    if (!g_areas || !AreasAt(g_areas,areas,true)) return false;
    for (const auto& part : g_dividedParts) {
        const int c=part.colour;
        if (Locked(c) || areas[c].e-areas[c].b != sizeof(stake::Stick)*g_impPlanted[c] ||
            (g_impPlanted[c] && (areas[c].mode!=0)!=g_dividedRoad)) return false;
    }
    for (const auto& w : g_impAdded) {
        stake::Stick now{};
        if (!PeekStick(reinterpret_cast<const stake::Stick*>(areas[w.area].b)+w.idx,&now) ||
            w.old.id!=now.id || w.old.x!=now.x || w.old.z!=now.z || w.old.mark!=now.mark) return false;
    }
    return true;
}
static void EndImport(bool stopped, int untrackedArea = -1) {
    g_importBusy = false;
    g_dividedSource.reset();
    if (guest_edit::planning && (stopped || untrackedArea>=0)) guest_edit::planning->invalid = true;
    RoadBake baked = std::exchange(g_pendingBake, RoadBake{});
    if (!g_dividedParts.empty()) {
        const bool verified=!stopped && g_impAdded.size()==g_dividedParts.back().end && DividedPadsCurrent();
        if (verified && baked.road.area>=0) for (const auto& part : g_dividedParts) {
            auto& dest=g_roadBakes[part.colour];
            dest=baked;
            for (const auto& w : g_impAdded) if (w.area==part.colour)
                dest.pad.push_back({w.old.x,w.old.z,w.old.mark});
            std::sort(dest.pad.begin(),dest.pad.end());
        }
        stopped=!verified;
    } else if (!g_impBake.empty()) {
        for (const auto& w : g_impAdded) baked.pad.push_back({w.old.x,w.old.z,w.old.mark});
        std::sort(baked.pad.begin(),baked.pad.end());
    }
    if (g_impBake.empty()) {
        bool loopsChanged = false, rpChanged = false;
        for (int a = 0; a < 8; a++) {
            if (!g_impIn[a] || !g_impPlanted[a] || a == untrackedArea) continue;
            const bool wantOn = !g_imp.manualPath[a] && g_impLoopOn[a] && g_impLoopIds[a].size() >= 3;
            const std::vector<uint32_t> wantIds = wantOn ? g_impLoopIds[a] : std::vector<uint32_t>{};
            if (g_loops.on[a] != wantOn || g_loops.ids[a] != wantIds) {
                g_loops.on[a] = wantOn;
                g_loops.ids[a] = wantIds;
                loopsChanged = true;
            }
            roadpath::ColourPath wantRp;
            if (g_imp.manualPath[a]) {
                wantRp.manual = true;
                const auto& pids = g_impPlantedIds[a];
                auto idAt = [&](int ix) -> uint32_t { return ix >= 0 && size_t(ix) < pids.size() ? pids[size_t(ix)] : 0; };
                for (const auto& sc : g_imp.chains) {
                    if (sc.colour != a) continue;
                    roadpath::Chain c;
                    c.closed = sc.closed; c.capStart = sc.capStart; c.capEnd = sc.capEnd;
                    c.tieStartId = idAt(sc.tieStart); c.tieEndId = idAt(sc.tieEnd);
                    for (int ix : sc.idx) if (uint32_t id = idAt(ix)) c.ids.push_back(id);
                    if (!c.ids.empty()) wantRp.chains.push_back(std::move(c));
                }
                for (int ix : g_imp.unlinked[a]) if (uint32_t id = idAt(ix)) wantRp.unlinked.push_back(id);
            }
            if (!(g_roadPaths.col[a] == wantRp)) {
                g_roadPaths.col[a] = std::move(wantRp);
                rpChanged = true;
            }
        }
        if (loopsChanged) SaveLoops();
        if (rpChanged) SaveRoadPaths();
    }
    std::vector<Was> step(g_impAdded.begin(), g_impAdded.end());
    if (g_impBake.empty() && (!step.empty() || !g_impRemoved.empty()))
        step.insert(step.end(), g_impLoopBefore.begin(), g_impLoopBefore.end());
    step.insert(step.end(), g_impRemoved.begin(), g_impRemoved.end());
    const auto savedNative = std::exchange(g_pendingSavedNative, std::nullopt);
    if (savedNative && !stopped && untrackedArea < 0 && savedNative->colour >= 0 && savedNative->colour < 8) {
        const int c = savedNative->colour;
        if (!Guest() && g_impSkipped[c] == 0 && g_impPlantedIds[c].size() == savedNative->pointCount &&
            saved_roads::ApplyRestoredNativeWidths(g_roadWidths, c, g_impPlantedIds[c], *savedNative) > 0)
            SaveBank();
    }
    const char* importUndoLabel = savedNative ? "Restore saved road" : (g_impBake.empty() ? "Import design" : g_dividedRoad ? "Bake road sections" : "Bake bank");
    if (!step.empty()) { PushUndo(std::move(step), importUndoLabel); }
    int planted = 0, skipped = 0; std::string per;
    for (int a = 0; a < 8; a++) {
        planted += g_impPlanted[a]; skipped += g_impSkipped[a];
        if (g_impPlanted[a] || g_impSkipped[a]) ml->Log(MOD, "import: %s %d planted, %d skipped", stake::kStickCol[a], g_impPlanted[a], g_impSkipped[a]);
    }
    g_impOps.clear(); g_impAdded.clear(); g_impRemoved.clear(); g_impLoopBefore.clear();
    for (int a = 0; a < 8; a++) { g_impIn[a] = g_impLoopOn[a] = false; g_impLoopIds[a].clear(); g_impPlantedIds[a].clear(); }
    if (g_impRadii) { g_impRadii = false; SaveRadii(); }
    if (g_impBanks) { g_impBanks = false; SaveBank(); }
    if (!g_dividedParts.empty()) {
        const auto parts=std::exchange(g_dividedParts,{});
        const bool road=std::exchange(g_dividedRoad,false);
        g_impBake.clear();
        if (untrackedArea>=0) WarnUntracked("Bake",untrackedArea);
        else if (g_impPulled && (!planted || stopped || skipped)) Say("Import interrupted: %d stick(s) planted, %d removed. Use Undo to restore the previous design.",planted,g_impPulled);
        else if (g_impPulled) Say("Baked %d stakes into %zu pad(s) and removed %d older ones. Check each grade grid. One Undo restores them.",planted,parts.size(),g_impPulled);
        else if (!planted) Say("Bake stopped. No sticks planted.");
        else if (stopped || skipped) Say("Incomplete bake: %d stakes planted. Do not grade. Use Undo to remove the batch.",planted);
        else if (road) Say("Copied %d stakes into %zu road colours. Check the links at each join. One Undo removes the batch.",planted,parts.size());
        else Say("Baked %d stakes into %zu pad(s). Check each grade grid. One Undo removes the batch.",planted,parts.size());
        return;
    }
    if (untrackedArea >= 0) {
        WarnUntracked(g_impBake.empty() ? "Import" : "Bake", untrackedArea);
        g_impBake.clear(); return;
    }
    if (!g_impBake.empty()) {                                 // a bake: one colour, planted as a pad
        int col = 0; for (int a = 0; a < 8; a++) if (g_impPlanted[a] || g_impSkipped[a]) col = a;
        const std::string road = g_impBake; g_impBake.clear();
        const char* colour = stake::kStickCol[col];
        Area areas[8]{};
        if (!planted) Say("Bake stopped. No sticks planted.");
        else if (stopped || skipped)
            Say("Incomplete bake on %s: %d planted, %d skipped. Do not grade. Undo removes the planted sticks.", colour, planted, skipped);
        else if (!g_areas || !AreasAt(g_areas, areas, true) || areas[col].mode != 0 ||
                 areas[col].e - areas[col].b != size_t(planted) * sizeof(stake::Stick))
            Say("Bake: could not verify %s as a pad with %d sticks. Do not grade. Check that colour or Undo.", colour, planted);
        else {
            if (baked.road.area >= 0 && baked.road.area < 8) g_roadBakes[col] = std::move(baked);
            if (!SoloSession())
                Say("Baked %d sticks into %s pad. Compare its grade grid with guests, then select %s for Hold Grade. Undo removes the pad.", planted, colour, colour);
            else Say("Baked %d sticks into %s pad from %s; undo removes them", planted, colour, road.c_str());
        }
        return;
    }
    if (stopped && !planted && !g_impPulled) Say("Import stopped before any sticks changed. Check the live sticks and try again.");
    else if (stopped) Say("Import interrupted: %d stick(s) planted, %d removed. Use Undo to restore the previous design.", planted, g_impPulled);
    else if (skipped) Say("Design imported: %d stick(s), %d skipped (too close to another stick, or past 256 a colour); undo takes it back", planted, skipped);
    else Say("Design imported: %d stick(s) planted, %d replaced; undo takes it all back", planted, g_impPulled);
}
static void ResetPlantQueue() {
    g_impBake.clear();
    g_dividedSource.reset();
    g_dividedParts.clear();
    g_dividedRoad=false;
    g_impOps.clear(); g_impAdded.clear(); g_impRemoved.clear(); g_impLoopBefore.clear(); g_impAt = 0; g_impPulled = 0;
    for (int a = 0; a < 8; a++) { g_impPlanted[a] = g_impSkipped[a] = 0; g_impMode[a] = g_impIn[a] = g_impLoopOn[a] = false; g_impLoopIds[a].clear(); g_impPlantedIds[a].clear(); }
}
// The displayed count cannot identify the stakes the player agreed to replace.
// Keep only the affected colours, including any that were empty at preview time.
struct ImportTargets {
    uintptr_t site = g_site;
    std::string save = g_atSave;
    struct Colour {
        uint32_t mode = 0;
        std::vector<stake::Stick> points;
    };
    std::optional<Colour> groups[8];

    bool Capture(int a, const Area& area) {
        auto& group = groups[a].emplace(Colour{});
        group.mode = area.mode;
        group.points.resize((area.e - area.b) / sizeof(stake::Stick));
        return group.points.empty() || CopySticks(area, group.points.data());
    }
};
static void StartImport(const ImportTargets* reviewed = nullptr) {
    if (!CanEdit()) return;
    ResetPlantQueue();
    if (reviewed && (reviewed->site != g_site || reviewed->save != g_atSave)) {
        Say("Import refused: the site or save changed. Review it again."); return;
    }
    bool in[8] = {}; bool road[8] = {};
    for (auto& k : g_imp.sticks) { in[k.colour] = true; road[k.colour] = k.road; }
    std::string locked;
    for (int a = 0; a < 8; a++) if (in[a] && Locked(a)) {
        if (!locked.empty()) locked += ", ";
        locked += stake::kStickCol[a];
    }
    if (!locked.empty()) { Say("Import refused: locked colours: %s", locked.c_str()); return; }
    // Take one complete snapshot. A read failure is not an empty colour.
    Area ar[8]{};
    if (!g_live || !gfn::g_edit || !g_areas || !AreasAt(g_areas, ar, true)) {
        Say("Import refused: the live sticks are not readable just now."); return;
    }
    std::vector<ImpOp> plan;
    std::vector<gap::Pt> fixed;
    for (int a = 0; a < 8; ++a) {
        const size_t n = (ar[a].e-ar[a].b)/sizeof(stake::Stick);
        if (reviewed && in[a]) {
            const auto& before = reviewed->groups[a];
            if (!before || before->mode != ar[a].mode || before->points.size() != n) {
                Say("Import refused: the live sticks changed. Try again."); return;
            }
        }
        for (size_t i = 0; i < n; ++i) {
            stake::Stick s;
            // Compare the same packed native records used to queue pulls and Undo.
            if (!PeekStick((const stake::Stick*)ar[a].b+i, &s) ||
                (reviewed && in[a] && memcmp(&s, &reviewed->groups[a]->points[i], sizeof s))) {
                Say("Import refused: the live sticks changed. Try again."); return;
            }
            if (in[a]) plan.push_back({a, true, s, 0, 0, 0, ar[a].mode != 0});
            else fixed.push_back({s.x, s.z});
        }
    }
    // The game still decides individual skips. Protect an existing colour
    // if every candidate is blocked by sticks the file leaves in place.
    // Use the live rule only and the same float coordinates as PlantStick.
    const double gapM = MinGap(0);
    for (int a = 0; a < 8; ++a) {
        if (!in[a]) continue;
        bool blocked = ar[a].e != ar[a].b && gapM > 0 && !fixed.empty();
        for (const auto& k : g_imp.sticks) if (k.colour == a) {
            if (blocked) {
                double distance = 0;
                gap::TooClose(fixed, gapM, float(k.x), float(k.z), &distance);
                blocked = float(distance) < gapM; // leave a rounded boundary to the game
            }
            plan.push_back({a, false, {}, k.x, k.z, k.y, road[a], k.r, k.b, k.grade, k.gradeRadius});
        }
        if (blocked) {
            Say("Import refused: every new %s stick is too close to a colour outside the file. No sticks changed.", stake::kStickCol[a]);
            return;
        }
    }
    for (int a = 0; a < 8; a++) {
        g_impIn[a] = in[a];
        g_impLoopOn[a] = in[a] && road[a] && g_imp.loop[a];
        if (in[a] && (g_roadPaths.col[a].manual || g_imp.manualPath[a])) g_impLoopBefore.push_back(RoadPathState(a));
        else if (in[a] && (g_loops.on[a] || g_impLoopOn[a])) g_impLoopBefore.push_back(LoopState(a));
    }
    g_impOps = std::move(plan);
    g_importBusy = true; g_impSaid = GetTickCount64();
    Say("Import: planting %zu stick(s)...", g_imp.sticks.size());
}
// a batch a frame; stops (keeping what is planted, undoable) when the sticks stop being live or the site changes
static void StepImport() {
    if (!g_importBusy || (!guest_edit::planning && !NativeSlotReady())) return;
    if (!g_live || !gfn::g_edit || !g_areas || (!guest_edit::planning && Guest())) { EndImport(true); return; }
    const bool divided=!g_dividedParts.empty();
    if (divided) {
        const bool roleChanged = g_pendingBake.road.area < 0 &&
            (g_dividedHostProject ? !CurrentToolAccess().multiplayer : !SoloSession());
        if (roleChanged || !crewpoints::SourceCurrent(g_dividedSource) || !DividedPadsCurrent()) { EndImport(true); return; }
    }
    for (int n = 0; n < 64 && g_impAt < g_impOps.size(); n++, g_impAt++) {
        const ImpOp& o = g_impOps[g_impAt];
        if (o.pull) {
            gfn::StickOp op; op.area = uint8_t(o.area); op.kind = gfn::kPull; op.id = o.old.id;   // gone already: the game refuses
            if (guest_edit::planning) { guest_edit::planning->invalid=true; EndImport(true); return; }
            if (!EditOperation(op)) { EndImport(true); return; }
            g_impRemoved.push_back(Removed(o.area, 0, o.old, o.road ? 1 : 0)); g_impPulled++;
            continue;
        }
        if (g_impPlanted[o.area] >= dtools::kMaxSticks) {
            if (divided || guest_edit::planning) { EndImport(true); return; }
            g_impSkipped[o.area]++;
            continue;
        }
        Was w{};
        const auto result = PlantStick(o.area, o.x, o.z, o.y, w);
        if (result == PlantResult::Refused) {
            g_impSkipped[o.area]++;
            if (divided) { EndImport(true); return; }
            g_impPlantedIds[o.area].push_back(0); continue;
        }
        if (result == PlantResult::Untracked) { EndImport(true, o.area); return; }
        g_impPlanted[o.area]++;
        g_impPlantedIds[o.area].push_back(w.old.id);
        g_impAdded.push_back(w);
        if (g_impLoopOn[o.area]) g_impLoopIds[o.area].push_back(w.old.id);
        if (o.r > 0) { stake::P q{}; q.id = w.old.id; g_radius[BendKey(o.area, 0, q)] = o.r; g_impRadii = true; }   // the game gave it its id
        if (o.b >= 0) { stake::P q{}; q.id = w.old.id; g_bankE[BendKey(o.area, 0, q)] = std::min(o.b, bank::kMaxBankPct); g_impBanks = true; }   // and its bank
        if (o.road && (o.grade >= 0 || o.gradeRadius >= 0)) {
            stake::P q{}; q.id = w.old.id;
            SetGradeChoice(BendKey(o.area, 0, q), {o.grade, o.gradeRadius});
            g_impBanks = true;
        }
        if (!g_impMode[o.area]) {
            g_impMode[o.area] = true;
            gfn::StickOp m; m.area = uint8_t(o.area); m.kind = gfn::kMode; m.road = o.road ? 1 : 0;
            if (!EditOperation(m) && divided) { EndImport(true); return; }
        }
    }
    if (g_impAt >= g_impOps.size()) { EndImport(false); return; }
    if (GetTickCount64() - g_impSaid > 1000) { g_impSaid = GetTickCount64(); Say("%s: %zu of %zu steps...", g_impBake.empty() ? "Import" : "Bake", g_impAt, g_impOps.size()); }
}
// Bakes the selected road's banked surface (bank.h, every bend's bank and runoff as drawn) into a pad of grade sticks
// (bake.h): pairs at both edges at the segment widths, planted in the first colour with no sticks as a PAD,
// through the import's planting (64 a frame, one undo step). Checked first offline against the game's pad
// triangulation: refused when a triangle would reach across to another leg of the road, or past 256 sticks.
// A section is bounded by the outermost selected controls in link order.
static bool ClipBakeRoad(const stake::Feature& road, const align::Alignment& a,
                         bank::Surface& surface, mapview::MapEvent& request,
                         std::pair<size_t,size_t>* span=nullptr) {
    if (span) *span={0,road.pts.size()-1};
    if (!request.roadSection) return true;
    size_t first=road.pts.size(), last=0, count=0;
    for (size_t i=0;i<road.pts.size();++i) {
        if (!selection::Has(request.refs,{road.area,road.pts[i].id})) continue;
        first=std::min(first,i); last=i; ++count;
    }
    if (count!=request.refs.size() || count<2 ||
        !road_strip::Section(a,surface,road.pts[first].id,road.pts[last].id)) {
        Say("Select two ends on the same open road."); return false;
    }
    if (span) *span={first,last};
    request.name+=" #"+std::to_string(first+1)+" to #"+std::to_string(last+1);
    return true;
}
// Use the native triangles for the preview and the same edge rule as
// live S&D pads for the trim warning. Neither changes the stakes planted.
static void SetBakeCoverage(mapview::MapEvent& copy, const std::vector<bake::Pt>& points,
                            const bake::Tin& tin, bool paired) {
    auto coverage=bake::InspectCoverage(points,tin,paired,g_padMaxEdge);
    copy.coverage=tin.tri;
    copy.extraCoverage=std::move(coverage.extra);
    char note[280];
    if (coverage.extraArea>0) {
        snprintf(note,sizeof note,"Orange shows extra ground the game may grade inside bends (%.1f of %.1f %s). You can still confirm. A shorter section can reduce it.",
            readout::Area(coverage.extraArea),readout::Area(coverage.totalArea),readout::AreaUnit());
        copy.warning=note;
    }
    if (coverage.kept<tin.tri.size()) {
        snprintf(note,sizeof note,"Pad max edge (%.2f %s) leaves %zu of %zu triangles in S&D. Set it to 0 to see the full game pad. Hold Grade uses the full pad.",
            readout::Length(g_padMaxEdge),readout::Unit(),coverage.kept,tin.tri.size());
        if (!copy.warning.empty()) copy.warning+=" ";
        copy.warning+=note;
    }
}
static bool SameBake(const mapview::MapEvent& a, const mapview::MapEvent& b) {
    return a.endExtension==b.endExtension && a.insetEnds==b.insetEnds && a.extendedRows==b.extendedRows &&
        std::equal(a.replaced.begin(),a.replaced.end(),b.replaced.begin(),b.replaced.end(),[](const auto& p,const auto& q) {
            return p.colour==q.colour && !memcmp(&p.stake,&q.stake,sizeof p.stake);
        }) &&
        a.roadStagePreview==b.roadStagePreview && a.rough==b.rough && a.autoDivide==b.autoDivide && a.parts==b.parts &&
        a.road==b.road && a.warning==b.warning && std::equal(a.pts.begin(),a.pts.end(),
        b.pts.begin(),b.pts.end(),[](const auto& p,const auto& q) {
            return p.x==q.x && p.z==q.z && p.y==q.y;
        });
}
static bool BakeError(const std::string& name, const std::string& why, const std::string& hint = {});

// Empty, unlocked colours a split may use, and every live stake it must keep clear of. Null when both were read.
static const char* SplitColours(std::vector<int>& free, std::vector<gap::Pt>& existing, int guest = -1, unsigned replace = 0) {
    Area areas[8]{};
    if (!g_areas || !AreasAt(g_areas,areas,true)) return "Waiting for live game stakes.";
    if (guest<0) guest=ProjectBakeGuest();
    for (int c=0;c<8;++c) {
        const auto& a=areas[c];
        if (a.b==a.e && !Locked(c) && (guest<0 || GuestColourAllowed(c,guest))) free.push_back(c);
        if ((replace>>c)&1) continue;   // these stakes make way for the new bake
        for (size_t i=0;i<(a.e-a.b)/sizeof(stake::Stick);++i) {
            stake::Stick p{};
            if (!PeekStick(reinterpret_cast<const stake::Stick*>(a.b)+i,&p)) return "Cannot read game stakes.";
            existing.push_back({p.x,p.z});
        }
    }
    return nullptr;
}

// error: receives a refusal in place of the notice, for a caller with more to add.
static bool DivideRoad(const bank::Surface& surface, double width, mapview::MapEvent& preview, int guest = -1,
                       std::string* error = nullptr, bool* spacingConflict = nullptr, bool extendEnds = false,
                       unsigned replace = 0) {
    auto fail=[&](const std::string& why){
        if (!error) return BakeError(preview.name,why);
        *error=why;
        return false;
    };
    if (surface.closed) return fail("Open the loop before subdividing.");
    std::vector<int> free;
    std::vector<gap::Pt> existing;
    if (const char* why=SplitColours(free,existing,guest,replace)) return fail(why);
    const double spacing=MinGap();
    std::vector<bake::Pt> points;
    bake::Options opt;
    opt.width=width; opt.gap=spacing; opt.lo=surface.roadStart; opt.hi=surface.roadEnd;
    opt.cap=8*dtools::kMaxSticks;
    stake::Feature strip;
    if (preview.nativeBake) {
        auto result=bake::Bake(surface,opt);
        if (!result.ok) return fail(result.needed>opt.cap ? "More than eight colours needed. Select a shorter section." : result.why);
        points=std::move(result.pts);
    } else {
        std::string why;
        if (!road_strip::Build(surface,width,&strip,&why,&g_map.bakeFault)) return fail(why);
        road_strip::FitFailure fit;
        if (!road_strip::SplitPairs(strip,spacing,points,&fit,8*dtools::kMaxSticks/2,false,existing)) {
            g_map.bakeFault=std::move(fit.close);
            if (fit.required) return fail("More than eight colours needed. Select a shorter section.");
            return fail("Edge pairs cannot fit the stake gap. Check bank and spacing near the marked edge.");
        }
    }
    auto dense=[&] {
        // The native edge baker intentionally refuses crowns. Refit the
        // validated project strip so every station still has its centre.
        if (surface.rough || surface.Ridge() || !surface.falls.empty()) {
            std::vector<bake::Pt> retry;
            if (!road_strip::SplitPairs(strip,spacing,retry,nullptr,opt.cap/2,true,existing)) retry.clear();
            return retry;
        }
        auto fit=bake::Bake(surface,opt);
        return fit.ok ? std::move(fit.pts) : std::vector<bake::Pt>{};
    };
    const size_t limit=points.size()<=dtools::kMaxSticks ? bake_sections::kSnapColours : bake_sections::kGameColours;
    auto plan=preview.nativeBake ? bake_sections::Divide(surface,width,std::move(points),spacing,existing,free.size()) :
        bake_sections::DivideFewest(surface,width,std::move(points),dense,spacing,existing,free.size(),extendEnds);
    if (plan.pads.empty()) {
        if (plan.conflict.size()==2) {
            if (spacingConflict) *spacingConflict=true;
            const auto &a=plan.conflict[0], &b=plan.conflict[1];
            g_map.bakeFault={{a.x,a.z,0},{b.x,b.z,0}};
            return fail(stake_convert::Spacing(plan.error,std::hypot(a.x-b.x,a.z-b.z),spacing));
        }
        return fail(plan.error);
    }
    if (!rough_bake::ProtectPlan(surface,width,plan,dense,spacing,existing,free.size(),limit)) return fail(rough_bake::kRefusal);
    preview.autoDivide=true;
    const size_t rows=bake::Rows(plan.pads.front().points);
    preview.endExtension=plan.extension;
    bool extra=false, trimmed=false;
    for (const auto& pad : plan.pads) {
        const auto coverage=bake::InspectCoverage(pad.points,pad.tin,true,g_padMaxEdge);
        extra |= coverage.extraArea>0;
        trimmed |= coverage.kept<pad.tin.tri.size();
        const int offset=int(preview.pts.size());
        for (auto tri : pad.tin.tri) {
            for (int& index : tri) index+=offset;
            preview.coverage.push_back(tri);
        }
        preview.extraCoverage.insert(preview.extraCoverage.end(),coverage.extra.begin(),coverage.extra.end());
        for (const auto& p : pad.points) preview.pts.push_back({p.x,p.z,p.y});
        preview.parts.push_back({free[preview.parts.size()],preview.pts.size()});
    }
    for (size_t i=0;i<rows;++i) {
        if (plan.start) preview.extendedRows.push_back(i);
        if (plan.end) preview.extendedRows.push_back(preview.pts.size()-rows+i);
    }
    if (preview.parts.size()>1) preview.warning="Pads overlap at joins. Select each colour separately for Hold Grade.";
    if (extra) preview.warning+=" Orange shows extra ground the game may grade.";
    if (trimmed) preview.warning+=" Pad max edge hides some triangles in S&D only.";
    return true;
}

// Copied road points that one colour would link out of order: one road per colour.
static bool DivideSelectedRoad(const stake::Feature& road, mapview::MapEvent& preview, std::string& why) {
    std::vector<int> free;
    std::vector<gap::Pt> existing;
    if (const char* wait=SplitColours(free,existing)) { why=wait; return false; }
    auto plan=bake_sections::DivideChain(road.pts,MinGap(),std::move(existing),free.size());
    if (!plan.error.empty()) { why=std::move(plan.error); return false; }
    preview.autoDivide=true;
    for (const auto& part : plan.parts) {
        for (const auto& p : part) preview.pts.push_back({p.x,p.z,p.y});
        preview.parts.push_back({free[preview.parts.size()],preview.pts.size()});
    }
    preview.warning+=" The game would link one colour out of order. Colours overlap at joins. Select each colour separately for Hold Grade.";
    return true;
}

// The complete plan was rebuilt against live stakes and compared with the
// preview. Use one import queue and one Undo step across all its colours.
static void QueueDividedRoad(const mapview::MapEvent& plan, RoadBake source) {
    ResetPlantQueue();
    g_dividedHostProject = source.road.area < 0 && CurrentToolAccess().multiplayer;
    if (g_dividedHostProject && crew::Foreign(plan.elementId)) {
        g_dividedSource = crewpoints::SourceFor(plan.elementId);
        if (!g_dividedSource) { Say("Bake changed. Preview the current design in Bake."); return; }
    }
    for (const auto& old : plan.replaced) g_impOps.push_back({old.colour,true,old.stake,0,0,0,false});
    size_t at=0;
    for (const auto& part : plan.parts) {
        for (;at<part.end;++at) {
            const auto& p=plan.pts[at];
            g_impOps.push_back({part.colour,false,{},p.x,p.z,p.y,plan.road});
        }
    }
    g_dividedRoad=plan.road;
    g_pendingBake=std::move(source);
    g_dividedParts=plan.parts;
    g_impBake=plan.name.empty() ? "Road" : plan.name;
    g_importBusy=true; g_impSaid=GetTickCount64();
    if (plan.road) Say("Planting %zu stakes in %zu road colours. Wait for verification before grading.",plan.pts.size(),plan.parts.size());
    else Say("Planting %zu stakes in %zu pad(s). Wait for verification before grading.",plan.pts.size(),plan.parts.size());
}

#include "guest_bake.h"
struct GuestBakeRun {
    guest_bake::Progress progress;
    std::vector<guest_bake::Stake> source;
    uintptr_t areas;
    std::string site, save;
    int player, colour, road;
    syncsteam::GuestSession session;
};
static std::optional<GuestBakeRun> g_guestBake, g_guestBakePreview;
static std::string g_guestBakeLog;
static bool g_guestBakeUnresolved = false;
static void LogGuestBake(const char* event, size_t step, uint64_t elapsed, const char* result) {
    char line[256]{};
    snprintf(line, sizeof line, "guest bake %s t=%llu colour=%d step=%zu elapsed=%llu result=%s\n",
             event, GetTickCount64(), g_guestBake->colour, step, elapsed, result);
    g_guestBakeLog += line;
    ml->Log(MOD, "%s", line);
}
#include "guest_edit_runtime.h"
static int GuestBakePlayer() {
    int player = -1;
    if (guest_edit::run || guest_edit::planning || g_guestBakeUnresolved || !ToolAccess::kGuestStakeRequests || g_independent ||
        ZeroTrial() || g_importBusy || g_clearBusy || !g_mapOpen || !g_fromSticks ||
        !g_live || !gfn::g_edit || coop::viewing || ml->version < 5 ||
        !ml->Session || !ml->Session(&player)) return -1;
    return player > 0 ? player : -1;
}
static int GuestBakeColour(int player) {
    Area areas[8]{};
    if (!g_areas || !AreasAt(g_areas, areas, true)) return -2;
    for (int i = 0; i < 8; ++i)
        if (areas[i].b == areas[i].e && GuestColourAllowed(i, player)) return i;
    return -1;
}
static bool ReadGuestBakeGroup(const Area& area, std::vector<guest_bake::Stake>& stakes) {
    for (uintptr_t p = area.b; p < area.e; p += sizeof(stake::Stick)) {
        stake::Stick s{};
        if (!PeekStick(reinterpret_cast<const stake::Stick*>(p), &s) ||
            !s.id || !stake::StickOk(s, area.next)) return false;
        stakes.push_back({s.id, {s.x,s.z,s.mark}, s.base,s.steps});
    }
    return true;
}
static void StopGuestBake(const char* reason) {
    const auto& progress = g_guestBake->progress;
    g_guestBakeUnresolved = progress.pending;
    LogGuestBake("stop", progress.confirmed.size(), progress.pending ? GetTickCount64() - progress.submitted : 0, reason);
    Say("Guest bake: %s (%zu/%zu stakes observed)", reason, progress.confirmed.size(), progress.plan.size());
    g_guestBake.reset();
}
static void StepGuestBake(bool interrupted) {
    if (!g_guestBake) return;
    auto& run = *g_guestBake;
    if (interrupted || GuestBakePlayer() != run.player || run.session != syncsteam::GuestSession{} || g_areas != run.areas ||
        g_atSite != run.site || g_atSave != run.save ||
        !GuestColourAllowed(run.colour, run.player) || Locked(run.road))
        return StopGuestBake("Interrupted. Check for partial or late placements");
    Area areas[8]{};
    std::vector<guest_bake::Stake> source, target;
    if (!AreasAt(g_areas, areas, true) || !areas[run.road].mode ||
        !ReadGuestBakeGroup(areas[run.road], source) || source != run.source ||
        !ReadGuestBakeGroup(areas[run.colour], target))
        return StopGuestBake("Stakes changed or unavailable. Check for partial placements");
    auto& progress = run.progress;
    const auto before = progress.confirmed.size();
    const auto now = GetTickCount64();
    using R = guest_bake::Result;
    switch (progress.Observe(target, areas[run.colour].mode == 0, now, 8000)) {
    case R::Observed:
        if (progress.pending)
            LogGuestBake("reply", before + 1, now - progress.submitted, "pad mode observed");
        progress.pending = false;
        return StopGuestBake("Pad observed");
    case R::Conflict: return StopGuestBake("Conflict. Check for partial placements");
    case R::Unknown: return StopGuestBake("Timed out. Outcome unknown. Check for partial or late placements");
    case R::Waiting:
        if (progress.confirmed.size() != before) {
            LogGuestBake("reply", progress.confirmed.size(), now - progress.submitted, "observed");
            Say("Guest bake: %zu/%zu stakes observed", progress.confirmed.size(), progress.plan.size());
        }
        return;
    case R::Ready: break;
    }
    gfn::StickOp op;
    op.area = uint8_t(run.colour);
    if (before == progress.plan.size()) {
        op.kind = gfn::kMode;
        op.road = 0;
    } else {
        const auto& point = progress.plan[before];
        op.kind = gfn::kPlant;
        op.x = point.x; op.z = point.z; op.y = point.mark;
    }
    LogGuestBake("request", before + 1, 0, op.kind == gfn::kMode ? "mode" : "plant");
    if (!gfn::Edit(g_areas, op)) return StopGuestBake("Locally refused. Check for partial placements");
    progress.Submitted(now);
}

static void BakeRoad(size_t fi, const mapview::MapEvent* request=nullptr, int confirm=-1) {
    const int guest = request && request->nativeBake
        ? GuestBakePlayer() : -1;
    if (guest < 0 && !CanEdit()) return;
    if (g_guestBake) return;
    if (!g_live || !gfn::g_edit || !g_areas) { Say("Bake: needs live sticks and the game's stick edit"); return; }
    size_t ai = g_align.size();
    for (size_t i = 0; i < g_align.size(); i++) if (g_align[i].feature == fi) ai = i;
    if (ai >= g_align.size() || ai >= g_bank.size() || g_bank[ai].el.empty()) { Say("Bake: select a stick of a road with 3 or more sticks (road curves on)"); return; }
    const align::Alignment& al = g_align[ai];
    bank::Surface bs = g_bank[ai];
    mapview::MapEvent preview{mapview::MapEvent::BakeBank};
    if (request) {
        if (fi>=g_design.f.size() || g_design.f[fi].area!=request->area || g_design.f[fi].pad ||
            RefuseLocked(request->area,"Bake")) return;
        preview.nativeBake=true; preview.stake=fi; preview.area=request->area;
        preview.name=al.name; preview.roadSection=request->roadSection; preview.refs=request->refs;
        if (!ClipBakeRoad(g_design.f[fi],al,bs,preview)) return;
        if (request->autoDivide) {
            g_map.ClearBakeFault();
            if (!DivideRoad(bs,g_roadWidth,preview,guest) || preview.parts.empty()) return;
            preview.guestBake = guest > 0;
            if (guest>0) preview.guestColour = preview.parts.front().colour;
            if (confirm<0) { g_map.PreviewBake(std::move(preview)); return; }
            if (request->guestBake != preview.guestBake ||
                preview.parts.front().colour!=confirm || !SameBake(*request,preview)) {
                Say("Road or destinations changed. Preview again in Bake."); return;
            }
            if (guest>0) {
                guest_edit::Action action;
                if (!action.Begin() || !action.context || action.context->player!=guest) return;
                action.plan.watch |= 1u<<request->area;
                undo::Step added;
                for (const auto& part : preview.parts) {
                    if (!action.plan.before.groups[part.colour].points.empty()) { action.plan.invalid=true; return; }
                    while (added.size()<part.end) {
                        const auto& p = preview.pts[added.size()];
                        Was w{};
                        if (PlantStick(part.colour,p.x,p.z,p.y,w)!=PlantResult::Tracked) {
                            action.plan.invalid=true; return;
                        }
                        added.push_back(w);
                    }
                    gfn::StickOp mode;
                    mode.kind=gfn::kMode; mode.area=uint8_t(part.colour); mode.road=0;
                    if (!EditOperation(mode)) { action.plan.invalid=true; return; }
                }
                PushUndo(std::move(added),"Bake road sections");
                return;
            }
            QueueDividedRoad(preview,{g_bank[ai],g_design.f[fi].chain,g_roadWidth});
            return;
        }
    }
    int t = guest > 0 ? GuestBakeColour(guest) : FreeColour();
    if (guest > 0 && t < 0) {
        Say(t == -1 ? "Guest bake: ask the host for an empty, unlocked colour." :
                      "Guest bake: live stakes unavailable. Check your session.");
        return;
    }
    // Only an initial host preview can discover that this needs several pads.
    // Guest and confirmation paths must still have a destination up front.
    auto noColour=[] { Say("Bake: no unlocked empty colour; clear or unlock one first (the bake needs an empty colour for its pad)"); };
    if (t < 0 && !(request && guest < 0 && confirm < 0)) { noColour(); return; }
    bake::Options o; o.width = g_roadWidth; o.gap = MinGap();
    o.lo = bs.roadStart; o.hi = bs.roadEnd;
    for (auto& ft : g_design.f) for (auto& q : ft.pts) o.others.push_back({q.x, q.z});
    const bake::Result r = bake::Bake(bs, o);
    if (!r.ok) { Say("Bake %s: refused, %s", al.name.c_str(), r.why.c_str()); return; }
    if (guest > 0 && (r.pts.empty() || r.pts.size() > 24 || (o.hi > 0 ? o.hi : bs.total) - o.lo > 40 ||
                      g_design.f[fi].closed || g_design.f[fi].unlinked)) {
        Say("Guest bake needs an open road or section up to 40 m and 24 pad stakes");
        return;
    }
    const bake::Tin tin = bake::PadTin(r.pts);
    const bake::Check c = bake::Verify(bs, r.pts, tin, g_roadWidth, 0.02, o.lo, o.hi < 0 ? bs.total : o.hi);
    ml->Log(MOD, "bake %s: %zu sticks at %zu stations, %d pair(s) dropped near other sticks; offline pad: %zu triangles (%d on the road, %d off), %d filled, %d peeled, one loop %d, across %d, wide %d, high %d, worst %.1f mm",
            al.name.c_str(), r.pts.size(), r.st.size(), r.nearOthers, tin.tri.size(), c.onRoad, c.offRoad, tin.filled, tin.peeled, int(tin.oneLoop), c.across, c.wide, c.high, c.worst * 1000);
    // The check samples triangle centres. A span can also lose its own triangles to a leg beside it.
    const bool joined = !tin.oneLoop || c.across || !bake_sections::Covered({r.pts,tin});
    if (joined && request && guest < 0 && confirm < 0) {
        g_map.ClearBakeFault();
        if (DivideRoad(bs,g_roadWidth,preview)) g_map.PreviewBake(std::move(preview));
        return;
    }
    if (t < 0) { noColour(); return; }
    if (c.ok && joined) { Say("Bake %s: refused, legs too close for one colour. Use Auto subdivide", al.name.c_str()); return; }
    if (!c.ok) { Say("Bake %s: refused, %s. Bake the curves one by one, or give the legs more room", al.name.c_str(), c.why.c_str()); return; }
    if (request) {
        SetBakeCoverage(preview,r.pts,tin,true);
        for (const auto& p : r.pts) preview.pts.push_back({p.x,p.z,p.y});
        if (c.offRoad && preview.warning.empty()) preview.warning="Check for extra coverage inside bends.";
        if (r.nearOthers) preview.warning+=" Nearby stakes removed "+std::to_string(r.nearOthers)+" edge pair(s).";
        if (guest > 0) {
            preview.guestBake = true;
            preview.guestColour = t;
        }
        if (confirm<0 && guest < 0) { g_map.PreviewBake(std::move(preview)); return; }
        if (confirm >= 0 && (request->guestBake != preview.guestBake ||
            (guest > 0 && request->guestColour != t) || t!=confirm || !SameBake(*request,preview))) {
            Say("Road or destination changed. Preview again in Bake."); return;
        }
    }
    if (guest > 0) {
        Area areas[8]{};
        GuestBakeRun run{{}, {}, g_areas, g_atSite, g_atSave, guest, t, request->area};
        if (!AreasAt(g_areas, areas, true) || areas[t].b != areas[t].e ||
            !areas[run.road].mode || !ReadGuestBakeGroup(areas[run.road], run.source)) {
            Say("Guest bake: stakes changed or unavailable. Preview again in Bake.");
            return;
        }
        run.progress.initialPad = areas[t].mode == 0;
        for (const auto& p : r.pts) {
            if (!dtools::NativePointInRange(p.x, p.z, p.y)) {
                Say("Guest bake: a pad stake is outside the game's range.");
                return;
            }
            run.progress.plan.push_back({float(p.x), float(p.z), dtools::NativeMark(p.y)});
        }
        if (confirm < 0) {
            g_guestBakePreview = std::move(run);
            g_map.PreviewBake(std::move(preview));
            return;
        }
        auto reviewed = std::exchange(g_guestBakePreview, std::nullopt);
        if (!reviewed || reviewed->session != run.session || reviewed->areas != run.areas || reviewed->site != run.site ||
            reviewed->save != run.save || reviewed->player != run.player ||
            reviewed->colour != run.colour || reviewed->road != run.road ||
            reviewed->source != run.source || reviewed->progress.initialPad != run.progress.initialPad ||
            reviewed->progress.plan != run.progress.plan) {
            Say("Guest bake changed. Preview again in Bake");
            return;
        }
        g_guestBake = std::move(run);
        g_guestBakeLog.clear();
        LogGuestBake("start", 0, 0, g_guestBake->progress.initialPad ? "initial pad" : "initial road");
        Say("Guest bake: waiting to plant %zu stakes", r.pts.size());
        return;
    }
    ResetPlantQueue();
    for (auto& p : r.pts) g_impOps.push_back({t, false, {}, p.x, p.z, p.y, false});
    g_pendingBake = {g_bank[ai], g_design.f[fi].chain, g_roadWidth};
    g_impBake = al.name; g_importBusy = true; g_impSaid = GetTickCount64();
    if (r.nearOthers) Say("Bake %s: planting %zu sticks as %s pad (%d pair(s) left out: another stick too close)...", al.name.c_str(), r.pts.size(), stake::kStickCol[t], r.nearOthers);
    else Say("Bake %s: planting %zu sticks as %s pad...", al.name.c_str(), r.pts.size(), stake::kStickCol[t]);
}
static bool ReadDesignText(const std::string& path, std::string& text, std::string& err, size_t limit) {
    FILE* f = stake::Open(path, "rb");
    if (!f) { err = "cannot open it"; return false; }
    char buf[65536];
    while (size_t n = fread(buf,1,sizeof buf,f)) {
        if (n > limit - text.size()) { err = "file too large"; fclose(f); return false; }
        text.append(buf,n);
    }
    const bool failed = ferror(f) != 0;
    fclose(f);
    if (failed) err = "read failed";
    return !failed;
}
static bool ReadShareFile(const std::string& path, stake::Share* out, std::string* err) {
    std::string text;
    return ReadDesignText(path,text,*err,8u << 20) && stake::ReadShare(text, out, err);
}
// the map here, and whether a file's terrain is this map's (the original ground where captured, else the ground now)
static stake::Fit FitHere(const stake::Share& s) {
    stake::ShareMap here; DtMap m{}; const bool rect = g_site && DtMapRect(g_site, &m);
    if (rect) here = {m.w, m.h, m.ox, m.oz, double(m.cell)};
    return stake::TerrainFit(s, here, [&](double x, double z, double* y) {
        if (rect && (x < m.x0 || x > m.x1 || z < m.z0 || z > m.z1)) return false;
        float v = 0;
        if (g_eg.Result().Valid() && !g_eg.Result().Empty() && g_eg.Result().Height(float(x), float(z), &v) && std::isfinite(v)) { *y = v; return true; }
        if (g_site && DtGround(g_site, float(x), float(z), &v) && std::isfinite(v)) { *y = v; return true; }
        return false;
    });
}
static std::string FitText(const stake::Fit& f, bool caps) {
    char b[96];
    if (f.verdict == stake::Fit::kSame) return "same terrain";
    if (f.verdict == stake::Fit::kOther) {
        if (f.mapKnown && !f.mapSame) return caps ? "MADE ON ANOTHER MAP (other size)" : "made on another map (other size)";
        if (f.outside && f.compared < 3) return caps ? "MADE ON ANOTHER MAP (sticks off this map)" : "made on another map (sticks off this map)";
        snprintf(b, sizeof b, caps ? "MADE ON OTHER TERRAIN (ground %.1f %s off)" : "made on other terrain (ground %.1f %s off)", readout::Length(f.median), readout::Unit());
        return b;
    }
    if (f.compared >= 3) { snprintf(b, sizeof b, "can't tell: ground %.1f %s off (dug since?)", readout::Length(f.median), readout::Unit()); return b; }
    return "can't tell (an older file)";
}
// the files in the import folder, newest first, for the map's IMPORT panel
static std::vector<mapview::ImportItem> g_impList; static std::vector<std::string> g_impPaths; static int g_impArmedIdx = -1;
// Recovery and its pending confirmation belong to the join that opened the list.
static std::optional<syncsteam::GuestSession> g_recoveryJoin;
static std::string g_recoveryDestination;
static void ScanImports(int source) {
    session::Timer timer{session::costs.io};
    struct F { std::string path, name; FILETIME when; };
    std::vector<F> fs;
    // Recovery uses the ordinary two-press, undoable S&D import. Keep these
    // private copies out of share/, the normal import list and the newest-file hotkey.
    g_recoveryJoin.reset();
    g_recoveryDestination.clear();
    if (source == 2) {
        namespace disk = std::filesystem;
        const auto site = disk::path(W(SitesDir() + "\\" + g_atSite));
        const disk::path current(W(g_projectPath));
        auto collect = [&](const disk::path& dir, const char* label) {
            std::error_code ec;
            for (disk::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
                const auto& path = it->path();
                if (path.extension() != L".sdpoints" || path == g_projectDraft) continue;
                if (g_recoveryJoin && !project_draft::EarlierGuestFile(current,path)) continue;
                WIN32_FILE_ATTRIBUTE_DATA stat{};
                if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &stat) &&
                    !(stat.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
                    fs.push_back({U8(path.c_str()), label, stat.ftLastWriteTime});
            }
        };
        if (g_independent && crewpoints::projectGuest && crewpoints::RoleMatches() && !g_atSite.empty()) {
            g_recoveryJoin.emplace();
            g_recoveryDestination = g_projectPath;
            collect(site / "guest", "Guest project");
        } else if (g_independent && SoloSession() && !g_atSite.empty()) {
            collect(site / "pending", "Draft");
            std::error_code ec;
            for (disk::directory_iterator it(site / "retired", ec), end; !ec && it != end; it.increment(ec)) {
                const auto attr = GetFileAttributesW(it->path().c_str());
                if ((attr & FILE_ATTRIBUTE_DIRECTORY) && !(attr & FILE_ATTRIBUTE_REPARSE_POINT))
                    collect(it->path(), "Archive");
            }
        }
    } else {
        PrepareFolders();
        const std::string dir = source == 1 ? ShareDir() : ImportDir();
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW(W(dir + "\\*").c_str(), &f);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                const std::string n = U8(f.cFileName), l = stake::Lower(n);
                auto ends = [&](const char* e) { const size_t k = strlen(e); return l.size() > k && l.compare(l.size() - k, k, e) == 0; };
                if (ends(".dtdesign") || ends(".sticks.csv") || (g_independent && ends(".sdpoints"))) fs.push_back({dir + "\\" + n, n, f.ftLastWriteTime});
            } while (FindNextFileW(h, &f));
            FindClose(h);
        }
    }
    std::sort(fs.begin(), fs.end(), [](const F& a, const F& b) { return CompareFileTime(&a.when, &b.when) > 0; });
    if (fs.size() > 200) fs.resize(200);                  // the panel shows the last 7 days unless ALL FILES; each file is read
    g_impList.clear(); g_impPaths.clear(); g_impArmedIdx = -1; g_impArm = 0;
    for (auto& x : fs) {
        mapview::ImportItem it; it.file = x.name;
        {
            ULARGE_INTEGER u; u.LowPart = x.when.dwLowDateTime; u.HighPart = x.when.dwHighDateTime;
            if (u.QuadPart > 116444736000000000ULL) it.when = (long long)((u.QuadPart - 116444736000000000ULL) / 10000000ULL);
            FILETIME lt; SYSTEMTIME t;
            static const char* const kMon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
            if (FileTimeToLocalFileTime(&x.when, &lt) && FileTimeToSystemTime(&lt, &t) && t.wMonth >= 1 && t.wMonth <= 12) {
                char b[32]; snprintf(b, sizeof b, "%s %d %02d:%02d", kMon[t.wMonth - 1], t.wDay, t.wHour, t.wMinute); it.date = b;
            }
        }
        stake::Share sh; std::string err;
        if (source == 2 || (g_independent && stake::Lower(x.name).ends_with(".sdpoints"))) {
            // Avoid decoding every large project on the game thread during a folder scan.
            it.verdict = 0;
            it.fit = "Check map";
            it.about = "S&D project. Click Add to preview the element and point counts.";
        } else if (!ReadShareFile(x.path, &sh, &err)) { it.verdict = -1; it.fit = "can't read it"; it.about = err; }
        else {
            const stake::Fit fit = FitHere(sh);
            it.verdict = fit.verdict == stake::Fit::kSame ? 1 : fit.verdict == stake::Fit::kOther ? 2 : 0;
            it.fit = FitText(fit, false);
            int cnt[8] = {}; bool road[8] = {};
            for (auto& k : sh.sticks) { cnt[k.colour]++; road[k.colour] = k.road; }
            std::string what;
            for (int a = 0; a < 8; a++) if (cnt[a]) { char b[48]; snprintf(b, sizeof b, "%s%s %s %d", what.empty() ? "" : ", ", stake::kStickCol[a], road[a] ? (sh.loop[a] ? "loop" : "road") : "pad", cnt[a]); what += b; }
            char b[160]; snprintf(b, sizeof b, "%s%s%s, %zu sticks: ", sh.site.empty() ? "map not named" : sh.site.c_str(), sh.exported.empty() ? "" : ", ", sh.exported.c_str(), sh.sticks.size());
            it.about = b + what;
            it.site = sh.site;
            it.exported = sh.exported;
            it.stakes = sh.sticks.size();
            for (int a = 0; a < 8; ++a) if (cnt[a]) it.parts.push_back({a, cnt[a], road[a], bool(sh.loop[a])});
            it.median = fit.median;
            if (it.fit.starts_with("made on other terrain (ground ")) it.terrainDifference = 1;
            if (it.fit.starts_with("can't tell: ground ")) it.terrainDifference = 2;
            it.padMaxEdge = sh.padMaxEdge;
        }
        g_impList.push_back(it); g_impPaths.push_back(x.path);
    }
}
static bool ImportReady() {
    if (g_independent) return true;
    if (g_importBusy) { Say("Import: still planting (%zu of %zu)", g_impAt, g_impOps.size()); return false; }
    if (Guest() && !CurrentToolAccess().RequestStakes()) {
        Say("Import needs an assigned player slot and a local design."); return false;
    }
    if (!g_live || !gfn::g_edit) {
        Say(g_fromSticks ? "Import: plant one stick with the game's stick tool first (the mod finds the sticks from it)"
                         : "Import works on the game's sticks: set stakeout from = sticks");
        return false;
    }
    return true;
}
static bool ProjectEdit(const mapview::MapEvent& e, bool fromPeer = false);
static void ImportProjectFile(const std::string& path, const FILETIME& when, const char* again, int listIdx) {
    // Keep exactly the validated preview for confirmation, including IDs,
    // joins, locks and saved ramp history. Never enter native stake planting.
    static std::string pending;
    const bool confirmed = GetTickCount64() < g_impArm && !pending.empty() &&
        path == g_impFile && CompareFileTime(&when,&g_impTime) == 0;
    g_impArm = 0; g_impArmedIdx = -1;
    if (confirmed) {
        mapview::MapEvent e{mapview::MapEvent::Import};
        e.value.swap(pending);
        const auto before = g_editor.project.features.size();
        if (ProjectEdit(e))
            Say("Added %zu S&D elements. Undo removes this import.",g_editor.project.features.size()-before);
        return;
    }
    pending.clear();
    independent::Project source;
    std::string err, fit = "Check that the map matches";
    if (stake::Lower(path).ends_with(".sdpoints")) {
        std::string text;
        if (!ReadDesignText(path,text,err,(std::numeric_limits<size_t>::max)()) ||
            !independent::Decode(text,&source,&err)) { Say("Import: %s",err.c_str()); return; }
    } else {
        stake::Share sh;
        if (!ReadShareFile(path,&sh,&err) || !independent::FromStakeShare(sh,source,err)) {
            Say("Import: %s",err.c_str()); return;
        }
        fit = FitText(FitHere(sh), true);
        if (!sh.chains.empty()) fit += ". Manual ties copy anchor positions";
    }
    if (source.features.empty()) { Say("Import: no elements"); return; }
    size_t count = 0;
    for (const auto& f : source.features) count += f.pts.size();
    pending = independent::Encode(source);
    if (pending.empty()) { Say("Import: invalid S&D project"); return; }
    g_impFile = path; g_impTime = when;
    g_impArm = GetTickCount64() + 10000; g_impArmedIdx = listIdx;
    if (listIdx >= 0 && size_t(listIdx) < g_impList.size()) {
        g_impList[listIdx].previewCount = source.features.size();
        g_impList[listIdx].previewOther = count;
    }
    Say("%s. %s again within 10 s to add %zu elements (%zu points).",fit.c_str(),again,source.features.size(),count);
}
// a file: the first press says what it holds and replaces and whether it fits this map; a second within 10 s plants it
static void ImportFile(const std::string& path, const FILETIME& when, const char* again, int listIdx) {
    if (g_independent) { ImportProjectFile(path,when,again,listIdx); return; }
    static int previewPlayer = -1;
    static ImportTargets targets;
    const auto access = CurrentToolAccess();
    const int player = access.multiplayer ? access.player : 0;
    const std::string file = path.substr(path.rfind('\\') + 1);
    if (GetTickCount64() < g_impArm && path == g_impFile && CompareFileTime(&when, &g_impTime) == 0 &&
        previewPlayer == player && targets.site == g_site) {
        if (!PrepareNativeMutation()) return;
        g_impArm = 0; g_impArmedIdx = -1;
        if (access.EditGameStakes()) { StartImport(&targets); return; }
        guest_edit::Action action;
        if (!action.Begin() || !action.context || player!=action.context->player) return;
        for (const auto& k : g_imp.sticks) {
            if (static_cast<unsigned>(k.colour)>=8 || !action.plan.before.groups[k.colour].points.empty() || !GuestColourAllowed(k.colour,player)) {
                Say("Guest import needs empty, permitted colours. Check the destination again.");
                return;
            }
        }
        StartImport(&targets);
        // Reuse the importer's path, loop and bend handling on the private copy.
        // Never leave a guest job in the host's per-frame import queue.
        while (g_importBusy) {
            const size_t at = g_impAt;
            StepImport();
            if (g_importBusy && (action.plan.invalid || g_impAt<=at)) {
                action.plan.invalid=true;
                EndImport(true);
            }
        }
        return;
    }
    std::string err;
    g_impArm = 0; g_impArmedIdx = -1;
    if (!ReadShareFile(path, &g_imp, &err)) { Say("Import: %s: %s", file.c_str(), err.c_str()); return; }
    g_impFile = path; g_impTime = when;
    const SiteInfo hsi = ReadSite();
    const std::string here = hsi.name;
    // the map file it was made on: another version of this map (an update) or another map folder
    std::string ver;
    if (!g_imp.source.empty() && !hsi.source.empty()) {
        const std::string hashHere = FileHash(hsi.sourceAbs);
        if (g_imp.source.substr(0, g_imp.source.find('/')) != hsi.source.substr(0, hsi.source.find('/'))) ver = "made on map " + g_imp.source.substr(0, g_imp.source.find('/'));
        else if (g_imp.source != hsi.source || (!g_imp.sourceHash.empty() && !hashHere.empty() && g_imp.sourceHash != hashHere)) ver = "made on another version of this map";
    }
    int cnt[8] = {}; bool road[8] = {};
    for (auto& k : g_imp.sticks) { cnt[k.colour]++; road[k.colour] = k.road; }
    Area areas[8]{};
    if (!g_areas || !AreasAt(g_areas,areas,true)) {
        Say("Import refused: the live sticks are not readable just now."); return;
    }
    targets = ImportTargets{};
    int nrep = 0;
    std::string what, repl;
    for (int a = 0; a < 8; a++) {
        if (!cnt[a]) continue;
        if (!targets.Capture(a,areas[a])) { Say("Import refused: the live sticks changed. Try again."); return; }
        char b[48]; snprintf(b, sizeof b, "%s%s %s %d", what.empty() ? "" : ", ", stake::kStickCol[a], road[a] ? (g_imp.loop[a] ? "loop" : "road") : "pad", cnt[a]);
        what += b;
        if (const auto have = targets.groups[a]->points.size()) {
            ++nrep;
            snprintf(b, sizeof b, "%s%s (%zu)", repl.empty() ? "" : ", ", stake::kStickCol[a], have);
            repl += b;
        }
    }
    const stake::Fit fit = FitHere(g_imp);
    ml->Log(MOD, "import: %s, site '%s' (here '%s'), exported %s, mod %s: %s; replaces %s; terrain: %s (compared %d, outside %d, map %s)",
            path.c_str(), g_imp.site.c_str(), here.c_str(), g_imp.exported.c_str(), g_imp.mod.c_str(), what.c_str(), repl.empty() ? "nothing" : repl.c_str(),
            FitText(fit, false).c_str(), fit.compared, fit.outside, fit.mapKnown ? (fit.mapSame ? "same" : "other") : "unknown");
    if (!access.EditGameStakes() && (!access.RequestStakes() || !repl.empty())) {
        Say("Guest import requires empty colours. Only the host can replace existing stakes.");
        return;
    }
    previewPlayer = player;
    g_impArm = GetTickCount64() + 10000; g_impArmedIdx = listIdx;
    if (listIdx >= 0 && size_t(listIdx) < g_impList.size()) {
        g_impList[listIdx].previewCount = g_imp.sticks.size();
        g_impList[listIdx].previewOther = nrep;
    }
    char rp[176]; if (nrep) snprintf(rp, sizeof rp, ", replacing %d colour%s", nrep, nrep == 1 ? "" : "s"); else rp[0] = 0;
    if (g_imp.padMaxEdge >= 0 && g_imp.padMaxEdge != g_padMaxEdge)
        snprintf(rp + strlen(rp), sizeof rp - strlen(rp), ". Pad trim %.4g %s here, %.4g %s in file. Use Import panel to apply", readout::Length(g_padMaxEdge), readout::Unit(), readout::Length(g_imp.padMaxEdge), readout::Unit());
    const std::string ft = FitText(fit, true) + (ver.empty() ? "" : " (" + ver + ")");
    if (!ver.empty()) ml->Log(MOD, "import: %s: file's map %s, here %s", ver.c_str(), g_imp.source.c_str(), hsi.source.c_str());
    if (fit.verdict == stake::Fit::kOther) Say("%s. %s again within 10 s to plant %zu sticks anyway%s", ft.c_str(), again, g_imp.sticks.size(), rp);
    else Say("%s again within 10 s to plant %zu sticks%s (%s)", again, g_imp.sticks.size(), rp, ft.c_str());
}
static void ImportKey() {
    const auto key = KeyOr("import design", "Import");
    if (!ImportReady()) return;
    const std::string dir = ImportDir();
    PrepareFolders();
    std::string path; FILETIME when{};
    if (!NewestShare(&path, &when)) {
        Say(g_independent ? "Put a .sdpoints, .dtdesign or .sticks.csv file in %s and press %s" : "Import: no design file yet. Put a .dtdesign file in %s (opened for you), then press %s", dir.c_str(), key.c_str());
        OpenFolder(dir);
        return;
    }
    ImportFile(path, when, key.c_str(), -1);
}
static void ImportPick(size_t i) {                         // PLANT on the map's IMPORT panel
    if (i >= g_impPaths.size() || !ImportReady()) return;
    if (g_recoveryJoin) {
        if (!g_independent || !crewpoints::projectGuest || !crewpoints::RoleMatches() ||
            *g_recoveryJoin != syncsteam::GuestSession{} || g_recoveryDestination != g_projectPath) {
            g_impList.clear(); g_impPaths.clear(); g_impArm = 0; g_impArmedIdx = -1;
            return;
        }
        if (crewpoints::sharing) {
            g_impArm = 0; g_impArmedIdx = -1;
            Say("Turn off project sharing in S&D points before making a private copy.");
            return;
        }
    }
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (!GetFileAttributesExW(W(g_impPaths[i]).c_str(), GetFileExInfoStandard, &fa)) { Say("Import: the file is gone; press IMPORT to list the folder again"); return; }
    if (g_recoveryJoin && (fa.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return;
    ImportFile(g_impPaths[i], fa.ftLastWriteTime, g_independent ? "ADD" : "PLANT", int(i));
}

// The design manager's colour names (Wave 7 D; design_names.h), per save in <save>_names.txt beside _locks.txt.
// Follow the same load/write event as the other per-save files. A guest never
// reads or writes this file (its names last the session).
static design_names::Names g_names;
static std::string g_namesSite, g_namesSave;              // the site and save g_names were read for ("" = not known)
static void SaveNames(const std::string& scratch = {}) {
    if (Guest()) return;
    const std::string file = SaveFile("_names.txt"); if (file.empty()) return;   // the site not known yet: held until it is
    session::Timer timer{session::costs.io};
    if (design_names::Any(g_names) || Exists(file)) PutFile(file, design_names::Serialize(g_names), false, scratch);
}
static void SyncNames(bool wrote, bool reload) {
    const bool same = g_namesSite == g_atSite && g_namesSave == g_atSave;
    if (same && !reload) return;
    const auto act = same ? design_names::kLoad : design_names::Next(g_namesSite, g_namesSave, g_atSite, g_atSave, wrote);
    if ((act == design_names::kLoad || act == design_names::kHeld) && !Guest() && g_saveQ.Busy()) return;   // its file may be queued: next frame
    const bool fresh = g_namesSave.empty();                   // the names were the unsaved file's
    const std::string was = g_namesSite.empty() ? std::string() : persave::File(SitesDir(), g_namesSite, g_namesSave, "_names.txt");
    g_namesSite = g_atSite; g_namesSave = g_atSave;
    switch (act) {
    case design_names::kStay: return;
    case design_names::kClear: g_names = design_names::Names(); return;
    case design_names::kCarry:
        SaveNames(fresh ? was : std::string{});
        return;
    case design_names::kLoad: case design_names::kHeld: {
        design_names::Names held; if (act == design_names::kHeld) held = g_names;
        g_names = design_names::Names();
        if (!Guest() && !g_atSave.empty()) {
            session::Timer timer{session::costs.io};
            if (FILE* f = stake::Open(SaveFile("_names.txt"), "rb")) { std::string data; char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, f))) data.append(buf, n); fclose(f); g_names = design_names::Parse(data); }
        }
        if (design_names::Any(held)) { for (int i = 0; i < 8; i++) if (!held[i].empty()) g_names[i] = held[i]; SaveNames(); }
        return;
    }
    }
}

static slots::Mask g_projectHide;
static slots::Mask g_worldHide;                          // colours hidden in the world overlay (the map's legend)
static bool g_worldDepth = true;                           // setting "world depth": depth-tested vs see-through
static std::string g_worldDepthSetting;
static std::vector<const mapview::KeySpec*> g_commandKeys;
static int g_keyPage = 0;
static bool g_keysCard = false;                            // the card of every key ("show keys")
static bool g_typing = false; static std::string g_typed; static ULONGLONG g_typedAt = 0;
// A height typed on the numpad (Num5 opens it): read straight from the keys, so the game's own number keys (its
// tools) are never involved. Numpad digits and Num. type, Num- deletes (Backspace is the game's respawn key),
// Enter sets, Num* or Num- on an empty entry cancels; 30 s untouched cancels too.
static int g_typeArea = -1, g_typeN = 0; static uint32_t g_typeId = 0;
// a typed height goes to the stick selected when typing began, found by its id (sticks may have been added or deleted
// meanwhile). The success line only when the stick took it (R2 #5: a locked colour's refusal was overwritten by it).
static bool ApplyTypedHeight(int area, uint32_t id, int shownN, double to) {
    guest_edit::Action action;
    if (!PrepareNativeMutation() || !action.Begin() || !CanEdit()) return false;
    if (RefuseLocked(area, "Height edit")) return false;      // locked since typing began
    stake::Stick* sp; stake::Stick cur; int idx = -1;
    for (int k = 0; StickPtr(area, k, &sp); k++) if (PeekStick(sp, &cur) && cur.id == id) { idx = k; break; }
    if (idx < 0) { Say("Height: the stick is gone"); return false; }
    const double got = cur.base + std::lround((to - cur.base) / 0.02) * 0.02;
    SetHeights({{area, idx, id, to}});
    stake::Stick now;
    if (!StickPtr(area, idx, &sp) || !PeekStick(sp, &now) || now.id != id || std::fabs(now.mark - got) > 0.011) return false;   // refused (said)
    const char tg = stake::kStickCol[area & 7][0];
    if (std::fabs(got - to) > 0.001) Say("%c%d: %.2f (nearest game step to %.3f %s)", tg, shownN, readout::Length(got), readout::Length(to), readout::Unit());
    else Say("%c%d: %.2f", tg, shownN, readout::Length(got));
    return true;
}
// The game's ImGui context, bound at the top of every frame. Update reads ImGui (does a settings text box have the
// keyboard?) before the draw half, and the mod's own copy of ImGui has no context until one is bound: a null context
// there is a crash on the first frame after a load. False (and nothing bound) when the loader has no ImGui this frame.
static bool BindImGui(MLImGui* g) {
    if (!ml->ImGui || !ml->ImGui(g) || !g->context) { ImGui::SetCurrentContext(nullptr); return false; }
    paper::Begin(*g);
    return true;
}
// an ImGui text box has the keyboard (false with no context bound)
static bool ImGuiWantsText() { return ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput; }
static const bank::Surface* ProjectRoad(size_t feature) {
    for (const auto& road : g_bank) if (road.feature == feature && road.total > 0) return &road;
    return nullptr;
}
static const bank::Surface* ProjectRoad() {
    size_t fi, pi;
    return g_design.At(g_stake, &fi, &pi) ? ProjectRoad(fi) : nullptr;
}
static ramp::Gate g_rampGate;                                 // a big ramp shown once, applied the second time (ramp.h)
static void DebugAction(const char* event, const mapview::MapEvent& e) {
    if (!recorder::debug.Enabled()) return;
    static constexpr const char* names[] = {
        "None", "Select", "Move", "Add", "Delete", "Clear", "Folder",
        "Export", "Import", "World", "ImportScan", "MoveAll", "ClearAll", "Vehicle",
        "Undo", "Redo", "Setting", "Rebind", "MoveMany", "Heights", "Level",
        "RoadGrade", "SplitRoad", "DeleteMany", "Radius", "Bank", "RampApply", "PlantMany",
        "SetHeight", "LockColour", "NameColour", "ToGround", "SetBank", "SetGrade", "AutoGrade",
        "SetGradeRadius", "ImportFolder", "MoveHere", "SnapToCurve", "SnapToEdge", "PlaceCurveSticks", "BakeBank",
        "LoopRoad", "LoopStickLater", "SelectPrev", "SelectNext", "SelectNextColour", "SelectNearest", "ToggleFollowCurves",
        "ToggleWorld", "ToggleWorldDepth", "CycleWorldDetail", "AreaSurvey", "ToggleVolumes", "ToggleHud", "GroupOwners",
        "PathBreak", "PathConnect", "PathAutoSnap", "PathCap", "PathDetachTie", "PathMode", "PathBranchSame",
        "SegmentWidth", "WholeRoadWidth", "JoinFork", "DetachFork", "JoinPad", "DetachPad", "PadLength",
        "SwitchSource", "PlantProjectPad", "PreviewGameBake", "ConfirmGameBake", "PreviewSelectedBake", "ContinueRoad", "RecolourElement",
        "BindController", "CopyStakesToProject", "PlantProjectElements", "PadOutline", "SnapToRoad", "SnapToCentre", "DesignSync",
        "ScanVehicles", "SegmentSides", "RoadCrown", "LegCrossfall", "RoadStage", "SegmentTaper",
        "SaveRoad", "FindSavedRoad", "PreviewSavedRoad", "RestoreSavedRoad", "DeleteSavedRoad",
        "PreviewAdoptElement", "AdoptElement",
    };
    static_assert(std::size(names) == mapview::MapEvent::AdoptElement + 1);
    evidence::Object data;
    data.Add("action", size_t(e.kind) < std::size(names) ? names[e.kind] : "unknown")
        .Add("area",e.area).Add("element",e.elementId).Add("refs",e.refs.size())
        .Add("x",e.x).Add("y",e.y).Add("z",e.z).Add("points",e.pts.size());
    if (!e.refs.empty()) data.Add("first_area",e.refs.front().area).Add("first_id",e.refs.front().id);
    if (e.stake != kNoStake) data.Add("index",e.stake);
    recorder::debug.Write(event,data);
}
static int g_lastProjectArea = -1;                        // the S&D element the last project edit changed
static void AddPointKey(uintptr_t site, bool shift, bool blocked);
namespace crewpoints {
// The other player whose element an edit would change, -1 when it only touches mine.
static int EditOwner(const mapview::MapEvent& e) {
    using E = mapview::MapEvent;
    // Keyboard history events can carry the current selection. They always
    // address this PC's own editor, even while inspecting a shared point.
    if (e.kind==E::Undo || e.kind==E::Redo) return -1;
    if (e.kind == E::Move || e.kind == E::Delete || (e.kind == E::Add && e.area < 0)) {
        const auto target = independent::At(g_design,e.stake);
        if (const int owner = crew::Owner(target.area); owner >= 0) return owner;
    }
    if (const int owner = crew::Owner(e.area); owner >= 0) return owner;
    if (crew::Foreign(e.elementId)) return int(e.elementId/crew::kIdSpan)-1;
    for (const auto& r : e.refs) {
        if (const int owner = crew::Owner(r.area); owner >= 0) return owner;
        if (crew::Foreign(r.id)) return int(r.id/crew::kIdSpan)-1;
    }
    return -1;
}
}
#include "crew_point_edits.h"
#include "crew_adopt_runtime.h"
static bool ProjectEdit(const mapview::MapEvent& e, bool fromPeer) {
    if (g_follow) { Say("Turn off contour tracking before editing S&D points"); return false; }
    if (const int owner = crewpoints::EditOwner(e); owner >= 0) {
        if (!fromPeer && crewpoints::RequestPointEdit(crewpoints::link,owner,e) && e.kind==mapview::MapEvent::PlantMany)
            mapview::PenFinishResult(g_map,e.penFinish,false); // sent, don't reopen a finished insertion
        return false; // no local commit, wait for the owner's new revision
    }
    const bool history = e.kind == mapview::MapEvent::Undo || e.kind == mapview::MapEvent::Redo;
    if (history && !fromPeer && crewpoints::SharedHistory(crewpoints::link,e.kind == mapview::MapEvent::Redo)) return false;
    const bool reversesPeer = e.kind == mapview::MapEvent::Undo && !fromPeer && !g_editor.undo.empty() &&
        g_editor.undo.back().origin.operation;
    if (!fromPeer && !PrepareProjectMutation()) return false;
    if (e.kind == mapview::MapEvent::RestoreSavedRoad &&
        (g_atSite!=g_savedShelfSite || g_atSave!=g_savedShelfSave)) return false;
    independent::Options opt;
    static_cast<independent::RoadSettings&>(opt) = ProjectSettings();
    opt.road = ProjectRoad();
    if (opt.road && crew::Owner(opt.road->area) >= 0) opt.road = nullptr;
    opt.allowFork = g_curves;
    if (e.kind == mapview::MapEvent::JoinFork && !g_curves) { Say("Enable road curves before joining roads"); return false; }
    if ((e.kind == mapview::MapEvent::JoinPad || e.kind == mapview::MapEvent::PadLength) && !g_curves) {
        Say("Enable road curves to fit a pad transition"); return false;
    }
    if (e.kind==mapview::MapEvent::BakeBank && opt.road && opt.road->feature<g_design.f.size()) {
        if (auto reason=mapview::RoadBakeBlock(g_design.f[opt.road->feature],&g_editor.project,g_curves)) {
            Say("%s",reason); return false;
        }
    }
    if (e.kind == mapview::MapEvent::BakeBank && opt.road && (g_joinErrors.count(opt.road->feature) ||
        (opt.road->feature < g_proj.pads.size() && g_proj.pads[opt.road->feature]) ||
        (opt.road->feature < g_proj.forks.size() && g_proj.forks[opt.road->feature]))) {
        Say("Detach the junction before baking this road");
        return false;
    }
    if (!e.refs.empty()) {
        size_t fi, pi;
        if (g_design.At(independent::Index(g_design, e.refs.front()), &fi, &pi)) {
            const auto& q = g_design.f[fi].pts[pi];
            for (const auto& a : g_align) if (a.feature == fi) {
                opt.alignment = &a;
                for (const auto& b : a.bends) if (b.n == q.n && b.R > 0)
                    opt.selectedBankPct = BendBank(a.area, fi, q, b.R);
            }
        }
    }
    DtMap m{};
    if (DtMapRect(g_site, &m)) {
        opt.bounds = true;
        opt.x0 = m.x0; opt.x1 = m.x1; opt.z0 = m.z0; opt.z1 = m.z1;
    } else if (fromPeer) return false;
    auto selected = independent::At(g_design, g_stake);
    // Undo and other edits without a target leave another player's element selected.
    independent::Ref elsewhere;
    if (crew::Owner(selected.area) >= 0) std::swap(elsewhere, selected);
    std::string error;
    const independent::Project beforeClear = (e.kind == mapview::MapEvent::Clear || e.kind == mapview::MapEvent::ClearAll)
        ? g_editor.project : independent::Project{};
    auto save = [&](const independent::Project& after, std::string& why, std::optional<std::string> encoded) {
        // A remote edit must be shareable in full before it can enter the owner's file or Undo history.
        if (fromPeer && !crewpoints::Shareable(after)) {
            why = "That change would exceed the shared project limits.";
            return false;
        }
        return StoreProject(after,why,std::move(encoded));
    };
    if (!g_editor.ApplyWithBytes(OwnDesign(), e, selected, opt, g_undo.Cap(), save, error)) {
        Say("S&D points - %s", error.c_str());
        return false;
    }
    if (e.kind == mapview::MapEvent::Clear || e.kind == mapview::MapEvent::ClearAll)
        RecordClearedProjectRoads(beforeClear, g_editor.project);
    if (!fromPeer && !history) crewpoints::RememberOwn();
    DebugAction("debug_project_commit", e);
    if (g_map.gameBake && g_map.gameBake->roadStagePreview) {
        g_map.gameBake.reset(); g_map.fitBake=false;
    }
    g_rampGate = {};
    if (e.kind == mapview::MapEvent::RampApply) {
        // Leave the saved overlay in place. The next End action will pick
        // up this ramp's end, instead of reusing the old start.
        ramp::Clear(g_map.ramp);
        Say("Ramp saved. Mark the next end to continue.");
    }
    // Visibility belongs to the element. A reused slot starts visible and
    // must not silently become the destination of an old placement command.
    for (const auto& old : g_design.f) {
        if (crew::Foreign(old.elementId)) continue;
        auto* current = independent::Group(g_editor.project, old.area);
        if (current && current->elementId == old.elementId) continue;
        g_map.mapHide.Set(old.area, false);
        g_worldHide.Set(old.area, false);
        if (g_map.addColour == old.area) {
            g_map.addColour = mapview::kAddSel;
            g_map.placeStick = false;
        }
    }
    crewpoints::Merge();
    g_design = ShownDesign();
    g_stake = independent::Index(g_design, selected.Ok() ? selected : elsewhere);
    if (!history)
        g_lastProjectArea = !e.refs.empty() ? e.refs.front().area : selected.Ok() ? selected.area : e.area;
    size_t feature = 0, point = 0;
    if (g_design.At(g_stake, &feature, &point))
        g_map.legendPage = int(feature / mapview::MapState::legendPageSize);
    std::erase_if(g_map.multi, [](auto r) { return independent::Index(g_design, r) == kNoStake; });
    g_postGround.Clear();
    g_vol.Cancel(); g_volCurrent.Cancel(); g_volOn = false; g_volOrigWait = false;
    // Another command (including capture) can arrive in this same frame.
    RefreshGeometry();
    if (e.kind == mapview::MapEvent::PlaceCurveSticks && feature < g_design.f.size())
        Say("Created %s with %zu curve points",g_design.f[feature].Code().c_str(),g_design.f[feature].pts.size());
    if (reversesPeer) Say("%s",l10n::UiCrewHistoryOwner.text[0]);
    if (e.kind == mapview::MapEvent::LoopStickLater) Say("Swapped the selected point with the next point on the loop");
    if (e.kind == mapview::MapEvent::BakeBank) Say("Baked an S&D pad. To copy it, switch to Game stakes and open File > Import.");
    if (e.kind == mapview::MapEvent::DetachPad) Say("Pad detached. Original road elevations restored.");
    if ((e.kind == mapview::MapEvent::JoinPad || e.kind == mapview::MapEvent::PadLength) && !e.refs.empty()) {
        size_t fi, pi;
        if (g_design.At(independent::Index(g_design,e.refs.front()),&fi,&pi) && fi < g_proj.pads.size())
            if (auto join = g_proj.pads[fi]) Say("%s joined to %s - %.1f %s transition, %.1f%% slope limit",
                g_design.f[fi].Code().c_str(),join->pad.Code().c_str(),readout::Length(join->finish-join->exit), readout::Unit(),100*join->grade);
    }
    if (e.kind == mapview::MapEvent::DetachFork) Say("Fork detached. The points can move independently.");
    if (e.kind == mapview::MapEvent::JoinFork && e.refs.size()>=2) {
        if (auto it=g_forkFits.find(e.refs[1].id); it!=g_forkFits.end()) {
            const auto& fork=it->second;
            Say("Fork joined - %.1f %s transition, %.1f%% slope limit",readout::Length(fork->finish-fork->exit), readout::Unit(),100*fork->grade);
        }
    }
    return true;
}
static void TypeKeys(bool blocked = false) {
    // a plain numpad key must not also fire with Ctrl held (Ctrl+Num5 is "place curve sticks")
    const bool ctrlDown = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool open = ShortcutPressed("type height", ctrlDown, false);
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    const bool ours = pid == GetCurrentProcessId();
    static bool was[256] = {};
    auto edge = [&](int vk) { bool d = ours && (GetAsyncKeyState(vk) & 0x8000); bool e = d && !was[vk]; was[vk] = d; return e; };
    static const int keys[] = {VK_NUMPAD0, VK_NUMPAD1, VK_NUMPAD2, VK_NUMPAD3, VK_NUMPAD4, VK_NUMPAD5, VK_NUMPAD6, VK_NUMPAD7,
                               VK_NUMPAD8, VK_NUMPAD9, VK_DECIMAL, VK_SUBTRACT, VK_MULTIPLY, VK_RETURN, VK_ADD, 'D'};
    blocked = blocked || MapInView();
    if (blocked) g_typing = false;
    if (!g_typing) {
        for (int vk : keys) edge(vk);                         // keep the edges current, so the opening press types nothing
        if (blocked || !open || !g_design.Stakes() || ImGuiWantsText()) return;   // a text box (a setting) has the numpad
        if (!g_independent && !g_live) { Say("Typing a height works on the game's sticks: set stakeout from = sticks"); return; }
        size_t fi, pi;
        if (!g_design.At(g_stake, &fi, &pi)) { Say("Select a stake first (next / nearest stake, or click one on the map)"); return; }
        if (g_design.f[fi].area < 0 || (!g_independent && RefuseLocked(g_design.f[fi].area, "Type height"))) return;   // R2 #5: not after typing
        g_typeArea = g_design.f[fi].area; g_typeId = g_design.f[fi].pts[pi].id; g_typeN = g_design.f[fi].pts[pi].n;
        g_typing = true; g_typed.clear(); g_typedAt = GetTickCount64();
        return;
    }
    bool any = false;
    for (int k = 0; k <= 9; k++) if (edge(VK_NUMPAD0 + k) || (commands::pending.starts_with("height digit ") && commands::Take("height digit " + std::to_string(k)))) { if (g_typed.size() < 10) g_typed += char('0' + k); any = true; }
    if ((edge(VK_DECIMAL) || commands::Take("height decimal"))) { if (g_typed.find('.') == std::string::npos && g_typed.size() < 10) g_typed += '.'; any = true; }
    if ((edge(VK_ADD) || commands::Take("height sign"))) { if (!g_typed.empty() && g_typed[0] == '-') g_typed.erase(0, 1); else g_typed.insert(0, "-"); any = true; }   // Num+ : below zero
    const bool back = (edge(VK_SUBTRACT) || commands::Take("height delete"));                     // Num- deletes (Backspace is the game's respawn)
    const bool star = (edge(VK_MULTIPLY) || commands::Take("height cancel")) || (ctrlDown && edge('D')), enter = (edge(VK_RETURN) || commands::Take("height accept"));
    if (any || back) g_typedAt = GetTickCount64();
    if (back) { if (g_typed.empty()) { g_typing = false; Say("Height: cancelled"); return; } else g_typed.pop_back(); }
    if (star || GetTickCount64() - g_typedAt > 30000) { g_typing = false; Say("Height: cancelled"); return; }
    if (!enter) return;
    g_typing = false;
    if (g_typed.empty()) { Say("Height: cancelled"); return; }
    char* end = nullptr; double to = readout::Metres(strtod(g_typed.c_str(), &end));
    if (!end || *end || !std::isfinite(to) || std::fabs(to) > 10000) { Say("Height: \"%s\" is not a number", g_typed.c_str()); return; }
    if (g_independent) {
        mapview::MapEvent e{mapview::MapEvent::SetHeight};
        e.refs = {{g_typeArea, g_typeId}};
        e.y = to;
        ProjectEdit(e);
    } else ApplyTypedHeight(g_typeArea, g_typeId, g_typeN, to);
}

// "grade road" with a ramp range marked on the map (RAMP FROM / TO, ramp.h): only the sticks between the two, on an
// even slope by distance along the road; the two marked sticks and the rest of the road keep their heights; one undo
// step. False when no range is marked on this road (the whole road ramps as before).
static double NowSec() { return double(GetTickCount64()) / 1000.0; }
static bool RampRange(const stake::Feature& ft, char tag) {
    ramp::Mark& rm = g_map.ramp;
    if (g_map.site != (uint64_t)g_site) ramp::Clear(rm);       // marked on another load, the map shut since
    ramp::Follow(rm, ft.area);                                // marks on another colour than the selected stick's: gone
    if (!ramp::Any(rm) || ft.pad) return false;
    if (!ramp::Full(rm)) { Say("Ramp: mark the %s too on the map (RAMP %s, or Ctrl+Shift+click), or CLEAR the mark", rm.from ? "end" : "start", rm.from ? "TO" : "FROM"); return true; }
    const long a = ramp::Find(ft.pts, rm.from), b = ramp::Find(ft.pts, rm.to);
    if (a < 0 || b < 0) { ramp::Clear(rm); Say("Ramp: a marked stick is gone; mark FROM and TO again"); return true; }
    const ramp::Preview pv = ramp::Make2(ft.pts, size_t(a), size_t(b));
    const ramp::Plan& pl = pv.plan;
    if (!pv.ok) { Say("Ramp: %s", pv.why); return true; }
    // the plan is on the map (labels beside the sticks); a stick that would move over 3 m: press again to apply
    if (!ramp::Allow(g_rampGate, ft.area, rm.from, rm.to, ft.pts, pv, NowSec())) {
        Say("Ramp %c%d to %c%d would move a stick %.2f %s (the plan is on the map). Press again within 20 s to apply, or CLEAR the marks",
            tag, ft.pts[a].n, tag, ft.pts[b].n, readout::Length(pv.maxMove), readout::Unit());
        return true;
    }
    std::vector<HeightTo> to;
    for (auto& t : pl.to) to.push_back(To(ft.area, ft.pts[t.first], t.second));
    char lab[64]; snprintf(lab, sizeof lab, "Ramp %c%d-%c%d", tag, ft.pts[a].n, tag, ft.pts[b].n);
    const int n = GradeHeights(ft, to, true, pv.markedGrade, lab);
    Say("%s %c%d to %c%d ramped %.2f to %.2f (%+.1f%%): %d stick(s) changed", ft.name.c_str(), tag, ft.pts[a].n, tag, ft.pts[b].n,
        readout::Length(ft.pts[a].y), readout::Length(ft.pts[b].y), pv.markedGrade * 100, n);
    return true;
}

// the ramp key (and the map's APPLY RAMP): the marked range of the road, else an even slope from the road's first stick
// to its last. A change over 3 m is only shown the first time (the plan is on the map): the same ask again applies it.
static void GradeRoad(const stake::Feature& ft, char tag) {
    if (RefuseLocked(ft.area, "Ramp")) return;
    if (RampRange(ft, tag)) return;                           // ... only between the map's RAMP FROM / TO sticks
    if (ft.pad || ft.unlinked || ft.pts.size() < 3) { Say("Grade road: needs a road of 3 or more sticks (pads: use level)"); return; }
    if (ft.closed) { Say("Grade road: %s is a loop, with no first or last stick. Mark RAMP FROM and TO on the map, then press this again", ft.name.c_str()); return; }
    const ramp::Preview pv = ramp::MakeWhole(ft.pts);         // a road's points are in the game's link order already
    if (!pv.ok) return;
    if (!ramp::Allow(g_rampGate, ft.area, 0, 0, ft.pts, pv, NowSec())) {
        Say("%s would move a stick %.2f %s (the plan is on the map). Press again within 20 s to apply", ft.name.c_str(), readout::Length(pv.maxMove), readout::Unit());
        return;
    }
    std::vector<HeightTo> to;
    for (auto& t : pv.plan.to) to.push_back(To(ft.area, ft.pts[t.first], t.second));
    const int n = GradeHeights(ft, to, false, pv.plan.Grade(), "Ramp " + ft.name);
    Say("%s graded %.2f to %.2f (%+.1f%%): %d stick(s) changed", ft.name.c_str(), readout::Length(pv.plan.y0), readout::Length(pv.plan.y1), pv.plan.Grade() * 100, n);
}
static const align::Bend* PointBend(size_t fi, int n) {
    for (const auto& a : g_align) if (a.feature == fi)
        for (const auto& b : a.bends) if (b.n == n) return &b;
    return nullptr;
}
// a bend's radius one round number up / down (the curve radius keys, the radial menu, and the selection panel's buttons)
// The one gate for every radius / bank path (6.6A): a guest's bend edit is refused like its stick edits (host only).
static void BendRadiusStep(size_t fi, size_t pi, bool up, double typed = -1) {
    if (!CanEdit()) return;
    const auto& ft = g_design.f[fi]; const auto& q = ft.pts[pi];
    const char tag = ft.name.empty() ? '?' : ft.name[0];
    {
        const auto* b = PointBend(fi, q.n);
        if (!b) { Say("Curve radius: select a road stick with a stick either side (a bend)"); return; }
        // Step from the radius the curve has (a saved request over the limit is not the drawn curve)
        const double cur = align::CurrentRadius(*b);
        double to = typed >= 0 ? typed : align::StepRadius(cur, up ? 1 : -1, false);
        const double asked = to;
        switch (align::LimitRadius(*b, typed >= 0 ? 0 : up ? 1 : -1, to)) {
        case align::RadiusEdit::NoFit: Say("%c%d curve radius: %s", tag, q.n, b->note.empty() ? "no room for a curve here" : b->note.c_str()); return;
        case align::RadiusEdit::Limit: Say("%c%d curve radius %.1f %s is the most its legs allow", tag, q.n, readout::Length(b->capR), readout::Unit()); return;
        case align::RadiusEdit::Change: break;
        }
        const auto key = BendKey(ft.area, fi, q);
        if (const auto it = g_radius.find(key); it != g_radius.end() && std::fabs(it->second - to) < 1e-6) {
            Say("%c%d curve radius is already %.4g %s", tag, q.n, readout::Length(to), readout::Unit()); return;   // no history step
        }
        BendHistory history(ft.area, fi, q, "Curve radius");
        g_radius[key] = to; SaveRadii();
        if (to < asked - 1e-6) Say("%c%d curve radius %.1f %s: the most its legs allow", tag, q.n, readout::Length(to), readout::Unit());
        else Say("%c%d curve radius %.4g %s", tag, q.n, readout::Length(to), readout::Unit());
        return;
    }
}
// a bend's bank 0.5 degrees up / down (the curve bank keys, and the selection panel's buttons)
static void EditBendBank(size_t fi, size_t pi, int step, double typed = 0) {
    if (!CanEdit()) return;
    const auto& ft = g_design.f[fi]; const auto& q = ft.pts[pi];
    const char tag = ft.name.empty() ? '?' : ft.name[0];
    {
        const auto* b = PointBend(fi, q.n);
        if (!b) { Say("Bank: select a road stick with a stick either side (a bend)"); return; }
        if (b->st != align::Ok && b->st != align::Reduced) { Say("Bank: %c%d has no curve to bank (%s)", tag, q.n, b->note.empty() ? "straight" : b->note.c_str()); return; }
        int how = kBankDefault;
        const double cur = BendBank(ft.area, fi, q, b->R, &how);
        if (step < 0 && how == kBankSet && cur <= 1e-9) {          // down again at a set 0 %: the bend goes back to auto / the default
            BendHistory history(ft.area, fi, q, "Automatic bank");
            g_bankE.erase(BendKey(ft.area, fi, q)); SaveBank();
            const double back = BendBank(ft.area, fi, q, b->R, &how);
            if (how == kBankAuto) Say("%c%d bank back to auto: %.1f%s at %.4g %s (R %.1f)", tag, q.n, readout::Slope(back), readout::SlopeUnit(), readout::Speed(g_speed), readout::SpeedUnit(), readout::Length(b->R));
            else Say("%c%d bank back to the default: %.1f%s (set a design speed for auto)", tag, q.n, readout::Slope(back), readout::SlopeUnit());
            return;
        }
        const double requested = step ? bank::StepBankPct(cur, step) : typed;
        const double to = std::clamp(requested, 0.0, bank::kMaxBankPct);
        if (session::record) evidence::Event("bank", evidence::Object{}.Add("requested", requested).Add("applied", to).Add("id", q.id).Add("area", ft.area));
        BendHistory history(ft.area, fi, q, "Bank");
        g_bankE[BendKey(ft.area, fi, q)] = to; SaveBank();
        const auto sides = BendWidth(fi, q);
        const double width = sides.total, outside = b->turn > 0 ? sides.Right() : sides.Left(), inside = width - outside;
        if (to > 0) Say("%c%d bank %.1f%s: outside edge +%.1f %s, inside -%.1f %s at %.4g %s wide (R %.1f)", tag, q.n, readout::Slope(to), readout::SlopeUnit(), readout::Small(to * outside), readout::SmallUnit(), readout::Small(to * inside), readout::SmallUnit(), readout::Length(width), readout::Unit(), readout::Length(b->R));
        else Say("%c%d bank 0%s: level across (bank down again: back to %s)", tag, q.n, readout::SlopeUnit(), g_speed > 0 ? "auto" : "the default");
        return;
    }
}
// The effective grade transition can be shorter than the stored setting.
static bool GradeBreakLength(size_t fi, size_t pi, double& effective, double& limit, bool report = true) {
    const auto& ft = g_design.f[fi]; const auto& q = ft.pts[pi];
    if (ft.pad) { if (report) Say("Grade break: select a road point"); return false; }
    bool found = false;
    for (size_t i = 0; i < g_align.size() && i < g_bank.size(); i++) {
        const auto& a = g_align[i];
        if (a.feature != fi) continue;
        bank::EachGrade(g_bank[i], g_gradeRadius, g_gradeLength, GradeOverrides(a), [&](size_t j, bank::GradeBreak g) {
            if (j >= a.bends.size() || a.bends[j].n != q.n) return;
            // Both ends share one setting. Keep stepping while either end can grow.
            found = true;
            effective = std::max(effective, 2 * g.half);
            limit = std::max(limit, g.limit);
        });
        break;
    }
    if (!found && report) Say("Grade break: select a road point with a point on each side");
    return found;
}
// A road point's vertical grade break transition length, in 0.5 m steps.
static void EditGradeBreak(size_t fi, size_t pi, int step) {
    if (!CanEdit()) return;
    const auto& ft = g_design.f[fi]; const auto& q = ft.pts[pi];
    const char tag = ft.name.empty() ? '?' : ft.name[0];
    if (RefuseLocked(ft.area, "Grade break")) return;
    double effective = 0, limit = 0;
    if (!GradeBreakLength(fi, pi, effective, limit)) return;
    const uint64_t key = BendKey(ft.area, fi, q);
    const double manual = GradeSetting(key);
    if (step < 0 && manual >= 0 && manual <= 1e-9) {          // down again at manual 0 m: back to auto
        BendHistory history(ft.area, fi, q, "Automatic grade break");
        SetGradeChoice(key, {}); SaveBank();
        Say("%c%d grade break back to auto", tag, q.n);
        return;
    }
    const double to = bank::StepGrade(effective, limit, step);
    if (step > 0 && to == effective) {
        Say("%c%d grade break maximum %.2f %s", tag, q.n, readout::Length(effective), readout::Unit());
        return;
    }
    BendHistory history(ft.area, fi, q, "Grade break");
    SetGradeChoice(key, {to}); SaveBank();
    if (to > 0) Say("%c%d grade break transition %.2f %s", tag, q.n, readout::Length(to), readout::Unit());
    else Say("%c%d grade break 0: sharp break (decrease again: back to auto)", tag, q.n);
}
// Loop roads (loop.h). "loop road" (Ctrl+Num7): on a road, makes it a loop in the order its sticks were placed
// (the shortest way round when that order crosses itself); on a loop, tidies it to the shortest way round, and a
// second press within 4 s makes it an ordinary road again. No Shift: with Num Lock on, Shift+Num7 reaches Windows as
// Home with Shift let go, so it would read as a plain Ctrl+Num7. "loop stick later" (Ctrl+Num1) swaps the selected
// stick with the next one round the loop. The mod stores this order per save. Native grade uses game order.
static void LoopEvent(const char* what, const stake::Feature& ft, size_t sticks, int crossed, double len) {
    ml->Log(MOD, "loop road: %s %s (%zu sticks, %d crossing(s), %.0f m round)", ft.name.c_str(), what, sticks, crossed, len);
    evidence::Event("loop", evidence::Object{}.Add("action", what).Add("area", ft.area).Add("sticks", int(sticks))
        .Add("crossings", crossed).Add("length_m", len));
}
static void LoopKey(const stake::Feature& ft, const stake::P& q, bool later) {
    static ULONGLONG s_offUntil = 0;
    const char tag = ft.name.empty() ? '?' : ft.name[0];
    if (!g_live) { Say("Loop roads work on the game's sticks: set stakeout from = sticks"); return; }
    if (ft.pad) { Say("Loop: select a stick of a road (%s is a pad)", ft.name.c_str()); return; }
    if (ft.area < 0 || ft.area > 7) return;
    const int a = ft.area;
    if (g_roadPaths.col[a].manual) {
        Say("Loop unavailable while Manual path is on. Turn off Manual path first.");
        return;
    }
    std::vector<loop::Pt> lp(ft.pts.size());                  // in the game's list order: the order they were placed
    for (auto& p : ft.pts) if (p.idx >= 0 && size_t(p.idx) < lp.size()) lp[size_t(p.idx)] = {p.x, p.z, p.id};
    g_pickArea = a; g_pickId = q.id;                          // the road re-sorts: keep this stick selected
    auto followNote = []() { return ". Game Hold Grade uses game stakes"; };
    if (later) {
        if (!ft.closed) { Say("Loop: %s is not a loop. Use %s to close it.", ft.name.c_str(), KeyOr("loop road", "Loop road").c_str()); return; }
        std::vector<uint32_t> ids; for (auto& p : ft.pts) ids.push_back(p.id);   // the loop as built: no deleted sticks in it
        size_t at = ids.size(); for (size_t i = 0; i < ids.size(); i++) if (ids[i] == q.id) at = i;
        if (at == ids.size() || !loop::Later(ids, q.id)) return;
        const uint32_t other = ids[at];                       // the neighbour now where the stick was
        int otherN = 0; for (auto& p : ft.pts) if (p.id == other) otherN = p.n;
        ChangeLoop(a, true, ids, "Swap loop sticks");
        std::vector<size_t> o = loop::Order(lp, ids);
        const int x = loop::Crossings(lp, o);
        Say("Loop order: %c%d and %c%d swapped places, so the road now runs to the other one first%s", tag, q.n, tag, otherN,
            x ? (". It crosses itself now. Use " + KeyOr("loop road", "Tidy / unloop") + " to tidy it.").c_str() : "");
        LoopEvent("swap", ft, o.size(), x, loop::Length(lp, o));
        return;
    }
    if (ft.closed) {
        if (g_loopOffArea == a && GetTickCount64() < s_offUntil) {   // the second press: an ordinary road again
            g_loopOffArea = -1;
            ChangeLoop(a, false, {}, "Open loop");
            Say("%s is an ordinary road again: the game links its sticks (end to end, from the two farthest apart)", ft.name.c_str());
            LoopEvent("off", ft, ft.pts.size(), 0, 0);
            return;
        }
        std::vector<size_t> o = loop::Tidy(lp);
        std::vector<uint32_t> was; for (auto& p : ft.pts) was.push_back(p.id);   // the loop as built (no deleted sticks)
        const bool same = loop::Ids(lp, o) == was;
        ChangeLoop(a, true, loop::Ids(lp, o), "Tidy loop");
        g_loopOffArea = a; s_offUntil = GetTickCount64() + 4000;
        Say("%s loop %s: the shortest way round its %zu sticks, %.0f %s. Use %s again within 4 s to reopen the road",
            ft.name.c_str(), same ? "already tidy" : "tidied", o.size(), readout::Length(loop::Length(lp, o)), readout::Unit(), KeyOr("loop road", "Tidy / unloop").c_str());
        LoopEvent(same ? "tidy (no change)" : "tidy", ft, o.size(), loop::Crossings(lp, o), loop::Length(lp, o));
        return;
    }
    if (ft.pts.size() < 3) { Say("Loop: %s needs 3 or more sticks", ft.name.c_str()); return; }
    std::vector<size_t> o = loop::Order(lp, {});
    const int crossed = loop::Crossings(lp, o);
    if (crossed) o = loop::Tidy(lp);
    ChangeLoop(a, true, loop::Ids(lp, o), "Close loop");
    g_loopOffArea = -1;
    const double len = loop::Length(lp, o);
    if (crossed) Say("%s is a loop: the order you placed them crossed itself %d time(s), so it takes the shortest way round (%zu sticks, %.0f %s)%s",
                     ft.name.c_str(), crossed, o.size(), readout::Length(len), readout::Unit(), followNote());
    else Say("%s is a loop: %zu sticks in the order you placed them, %.0f %s round%s", ft.name.c_str(), o.size(), readout::Length(len), readout::Unit(), followNote());
    LoopEvent(crossed ? "on (tidied)" : "on", ft, o.size(), crossed, len);
}

static bool g_mapWantOwners = false;
static bool g_mapWantAreaSurvey = false;

// A radial edit passes through the same text field as a typed length. A short
// approach can cap it between steps. Preserve that exact value on the way in,
// and don't rewrite an existing fixed length when no more can fit.
static bool ProjectGradeStep(size_t fi, size_t pi, bool up, mapview::MapEvent& e) {
    double effective = 0, limit = 0;
    if (!GradeBreakLength(fi, pi, effective, limit)) return false;
    const double manual = g_design.f[fi].pts[pi].grade;
    if (!up && manual >= 0 && manual <= 1e-9) {
        e.kind = mapview::MapEvent::AutoGrade;
        return true;
    }
    const double length = bank::StepGrade(effective, limit, up ? 1 : -1);
    if (up && length == effective) {
        Say("Grade break maximum %.2f %s", readout::Length(effective), readout::Unit());
        return false;
    }
    char value[32];
    snprintf(value, sizeof value, "%.17g", length);
    e.kind = mapview::MapEvent::SetGrade;
    e.value = value;
    return true;
}

// A keyboard edit and radial release can both run in one frame. Resolve the
// target again so height actions never use a removed or already-edited stake.
static bool LiveStakeHeight(int area, const stake::P& q, double* height) {
    StickBatch batch;
    int idx; stake::Stick* ptr; stake::Stick current;
    if (!batch.Find(area, q.idx, q.id, idx, ptr, current) || !std::isfinite(current.mark)) return false;
    *height = current.mark;
    return true;
}
static bool CurrentEditHeight(int area, const stake::P& q, double* height) {
    if (!CanEdit()) return false;
    if (LiveStakeHeight(area, q, height)) return true;
    Say("Height edit: the selected game stake is gone or unreadable");
    return false;
}

static void ToGround(const std::vector<selection::StickRef>& refs, const std::vector<double>& ys);
// #55 / #56: the proposed road under a design point (To road), or the nearest road centre. Other visible roads only,
// as the map draws them (road_target.h); heights through the projection, so forks and pad transitions agree.
static double TargetHalf() { return g_independent ? ProjectSettings().width / 2 : g_roadHalf; }
static bool RoadTarget(size_t fi, size_t pi, bool centre, roadtarget::Hit* hit, std::string* why) {
    if (fi >= g_design.f.size() || pi >= g_design.f[fi].pts.size()) { *why = "select a point first"; return false; }
    const auto& q = g_design.f[fi].pts[pi];
    auto all = edgesnap::Roads(g_proj, fi);
    auto roads = all;
    std::erase_if(roads, [](const auto& s) { return g_map.mapHide.Has(s.area); });
    const roadtarget::HeightFn own = [](size_t f, double x, double z, double* y) { return g_proj.Height(f, x, z, y); };
    const double half = TargetHalf();
    if (centre) {
        *hit = roadtarget::Centre(roads, half, q.x, q.z, 30, own);
        if (!hit->ok) *why = roadtarget::Centre(all, half, q.x, q.z, 30, own).ok ? "the nearest road is hidden on the map" :
                             "no other road centre within " + settings_spec::FormatNum(readout::Length(30), 4) + " " + readout::Unit();
        return hit->ok;
    }
    size_t owner = SIZE_MAX; double oy; std::string on;
    proj::Elevation(g_proj, q.x, q.z, half, &oy, &on, &owner);
    *hit = roadtarget::Surface(roads, half, q.x, q.z, owner, own);
    if (!hit->ok) *why = roadtarget::Surface(all, half, q.x, q.z, owner, own).ok ? "the road under this point is hidden on the map" :
                         "no other road under this point (inside its width, not its side slopes)";
    return hit->ok;
}
// the map's preview line for To road / Road centre
static mapview::MapInput::RoadSnap RoadSnapPreview(size_t fi, size_t pi, bool centre) {
    mapview::MapInput::RoadSnap out;
    roadtarget::Hit h; std::string why;
    if (!RoadTarget(fi, pi, centre, &h, &why)) {
        out.describe = [why](l10n::Sentence& tr) {
            constexpr std::string_view prefix = "no other road centre within ";
            auto reason = why;
            if (auto msg = l10n::FindCaption(why.c_str())) reason = tr(*msg);
            else if (why.starts_with(prefix)) reason = tr(l10n::WheelNoCentre, {why.substr(prefix.size())});
            else tr.complete = false;
            return tr(l10n::WheelUnavailable, {reason});
        };
    } else {
        out.ok = true;
        out.describe = [centre, h, name = g_design.f[h.feature].name, y = g_design.f[fi].pts[pi].y](l10n::Sentence& tr) {
            const auto height = mapview::PreviewNumber(readout::Length(h.y));
            const auto unit = readout::Unit();
            if (centre) return tr(l10n::WheelCentre, {name, mapview::PreviewNumber(readout::Length(h.d)), unit, height, unit});
            return tr(l10n::WheelSurface, {name, height, unit, mapview::PreviewNumber(readout::Length(h.y - y), "%+.2f"),
                                           h.roads > 1 ? tr(l10n::WheelOverlap) : ""});
        };
    }
    l10n::Sentence english{0};
    out.text = out.describe(english);
    return out;
}
static void PreviewGameBake(const mapview::MapEvent& e);
// Ctrl+Num6, the radial and Properties share the Pads preview in both point
// sources. This opens the map in Edit and never plants.
static void PreviewRoadBake() {
    size_t fi, pi;
    if (!g_design.At(g_stake, &fi, &pi)) { Say("Select a road point before baking."); return; }
    const auto& road = g_design.f[fi];
    if (road.pad) { Say(g_independent ? "This is a pad. Use Bake on the map to copy it to game stakes." : "Bake: select a stick of a road (this is a pad)"); return; }
    if (!g_independent && Locked(road.area)) { RefuseLocked(road.area, "Bake"); return; }
    if (!g_fromSticks) { Say("Choose Game stakes as your configured design source to plant."); return; }
    if (g_map.gameBake) { Say("Confirm or cancel the current preview first."); return; }
    if (g_map.pen.kind) { Say("Finish or cancel drawing first."); return; }
    if (g_importBusy || g_clearBusy) { Say("Wait for the current stake changes to finish."); return; }
    mapview::MapEvent e{g_independent ? mapview::MapEvent::PreviewGameBake : mapview::MapEvent::BakeBank};
    e.area = road.area; e.stake = fi; e.elementId = road.elementId;
    e.nativeBake = !g_independent;
    if (g_independent) {
        if (crewpoints::CurrentRole() == crewpoints::Role::None) { Say("Waiting for your player number. Try again in a moment."); return; }
        if (!g_projectLoaded) { Say("Wait for the S&D project to load before baking."); return; }
        if (const char* why = mapview::RoadBakeBlock(road, &ShownProject(), g_curves)) { Say("%s", why); return; }
    } else if (!CanEdit()) return;
    if (!g_mapOpen) g_map.follow = true;
    g_mapOpen = true;
    g_map.focus = false;
    g_map.edit = true;
    // A second press of the shortcut or a click carried over from the radial must not plant.
    if (ImGui::GetCurrentContext()) g_map.bakeArmAt = ImGui::GetTime() + .6;
    if (g_independent) PreviewGameBake(e); else BakeRoad(fi, &e);
}
static void RoadWidthStep(size_t fi, size_t pi, int steps);
static void LegWidthStep(size_t fi, size_t pi, int steps);
static void EditKeys(bool have, const double* pos, int action = 0, bool shiftAtPoll = false, bool blocked = false) {
    const bool ctrlDown = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;   // Ctrl+Num8 / 2 are the radius keys
    const bool up = action == 1 || (!action && ShortcutPressed("raise stake", ctrlDown, false));
    const bool down = action == 2 || (!action && ShortcutPressed("lower stake", ctrlDown, false));
    const bool level = action == 6 || (!action && ShortcutPressed("level colour"));
    const bool grade = action == 7 || (!action && ShortcutPressed("grade road"));
    const bool undo = !action && ShortcutPressed("undo edit");
    const bool redoK = !action && ShortcutPressed("redo edit");   // Ctrl+Y: the map's REDO as a key
    const bool here = action == 5 || (!action && ShortcutPressed("move stake here", ctrlDown, false));
    const bool snap = action == 21 || (!action && ShortcutPressed("snap to curve", ctrlDown, false));
    const bool rup = action == 3 || (!action && ShortcutPressed("curve radius up"));
    const bool rdn = action == 9 || (!action && ShortcutPressed("curve radius down"));
    const bool shiftDown = shiftAtPoll || (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    const bool bup = action == 4 || (!action && ShortcutPressed("curve bank up", false, shiftDown));
    const bool bdn = action == 10 || (!action && ShortcutPressed("curve bank down", false, shiftDown));
    const bool gup = action == 11 || (!action && commands::Take("grade transition up"));
    const bool gdn = action == 12 || (!action && commands::Take("grade transition down"));        // radial: grade break transition raise / lower
    const bool place = action == 23 || (!action && ShortcutPressed("place curve sticks"));
    const bool bakeK = action == 24 || (!action && ShortcutPressed("bake bank to pad", false, shiftDown));
    const bool del = (action == 8) || (!action && (ShortcutPressed("delete stake")));
    const bool edgeK = action == 22 || (!action && ShortcutPressed("snap to edge", false, shiftDown));   // Ctrl+Num4 (plain Num4 is move here)
    const bool loopK = action == 25 || (!action && ShortcutPressed("loop road"));
    const bool laterK = action == 26 || (!action && ShortcutPressed("loop stick later"));   // Ctrl+Num7 / Ctrl+Num1
    const bool groundK = action == 27 || (!action && commands::Take("to ground"));                        // radial: the target to the current ground beneath it
    if (!action && !blocked && !g_typing && !MapInView()) {
        const int road = commands::Take("road width increase") ? 1 : commands::Take("road width decrease") ? -1 : 0;
        const int leg = commands::Take("leg width increase") ? 1 : commands::Take("leg width decrease") ? -1 : 0;
        if (road || leg) {
            size_t fi, pi;
            if (g_design.At(g_stake,&fi,&pi)) {
                if (road) RoadWidthStep(fi,pi,road);
                else LegWidthStep(fi,pi,leg);
            }
            return;
        }
    }
    const bool roadK = action == 28 || (!action && commands::Take("to road surface"));
    const bool centreK = action == 29 || (!action && commands::Take("to road centre"));  // #55 / #56: to the road surface under it, onto a road centre
    const bool undoK = undo && !del;                          // a key bound to both: delete wins (the loader matches Ctrl / Shift / Alt exactly)
    if (!(up || down || level || grade || undoK || redoK || here || snap || edgeK || rup || rdn || bup || bdn || gup || gdn || place || bakeK || del || loopK || laterK || groundK || roadK || centreK) || g_typing || blocked || MapInView()) return;
    if (g_independent && bakeK) { PreviewRoadBake(); return; }
    if (g_independent) {
        using E = mapview::MapEvent;
        E e;
        e.stake = g_stake;
        auto ref = independent::At(g_design, g_stake);
        if (ref.Ok()) e.refs = {ref};
        if (undoK || redoK) e.kind = undoK ? E::Undo : E::Redo;
        else if (place) e.kind = E::PlaceCurveSticks;
        else if (loopK) e.kind = E::LoopRoad;
        else if (laterK) e.kind = E::LoopStickLater;
        else if (snap || edgeK || grade) {
            size_t fi, pi;
            if (!g_design.At(g_stake,&fi,&pi)) { Say("Select an S&D point first"); return; }
            const auto& road = g_design.f[fi];
            const auto& q = road.pts[pi];
            if (grade) {
                ramp::Follow(g_map.ramp,road.area);
                const auto& marks = g_map.ramp;
                if (road.pad || road.pts.size()<3) { Say("Ramp needs a road with at least three points"); return; }
                if ((road.closed || ramp::Any(marks)) && !ramp::Full(marks)) { Say("Mark both ramp ends first"); return; }
                const auto preview = ramp::Full(marks) ?
                    ramp::Make2(road.pts,ramp::Find(road.pts,marks.from),ramp::Find(road.pts,marks.to)) :
                    ramp::MakeWhole(road.pts);
                if (!preview.ok) { Say("Ramp needs points between the two ends"); return; }
                if (!ramp::Allow(g_rampGate,road.area,marks.from,marks.to,road.pts,preview,NowSec())) {
                    Say("Ramp moves a point %.2f %s. Press again within 20 seconds to apply.",readout::Length(preview.maxMove), readout::Unit());
                    return;
                }
                e.kind = E::RampApply;
                e.refs = {{road.area, marks.from ? marks.from : road.pts.front().id},
                          {road.area, marks.to ? marks.to : road.pts.back().id}};
            } else if (snap) {
                auto hit = mapview::NearestRing(&g_align,fi,q.x,q.z,30,g_map.mapHide);
                if (!hit.ring) { Say("No curve ring on another visible road within %.4g %s", readout::Length(30), readout::Unit()); return; }
                e.kind = E::Move; e.x = hit.ring->p.x; e.z = hit.ring->p.z; e.y = hit.ring->p.y;
            } else {
                if (!edgesnap::CanSnapStick(road,pi)) { Say("Select a pad point or open road end"); return; }
                auto roads = edgesnap::Roads(g_proj,fi);
                std::erase_if(roads,[](const auto& s){ return g_map.mapHide.Has(s.area); });
                const auto hit = edgesnap::Nearest(roads,g_roadHalf,q.x,q.z,30,true);
                if (!hit.ok) { Say("No other visible road edge within %.4g %s", readout::Length(30), readout::Unit()); return; }
                e.kind = E::Move; e.x = hit.x; e.z = hit.z; e.y = hit.y;
            }
        }
        else if (del) e.kind = E::Delete;
        else if (groundK) {
            size_t fi, pi;
            if (!ref.Ok() || !g_design.At(g_stake, &fi, &pi)) { Say("Select an S&D point first"); return; }
            const auto& q = g_design.f[fi].pts[pi];
            float gy = 0;
            if (!g_site || !DtGround(g_site, float(q.x), float(q.z), &gy) || !std::isfinite(gy)) { Say("Snap to ground: no ground under this point"); return; }
            e.kind = E::ToGround; e.ys = {double(gy)};
        }
        else if (roadK || centreK) {
            size_t fi, pi;
            if (!ref.Ok() || !g_design.At(g_stake, &fi, &pi)) { Say("Select an S&D point first"); return; }
            roadtarget::Hit h; std::string why;
            if (!RoadTarget(fi, pi, centreK, &h, &why)) { Say("%s: %s", centreK ? "Road centre" : "To road", why.c_str()); return; }
            if (roadK) { e.kind = E::SetHeight; e.y = h.y; e.value = "road"; }
            else { e.kind = E::Move; e.x = h.x; e.z = h.z; e.y = h.y; }
            if (ProjectEdit(e))
                Say("%s point %d %s %s: %.2f %s", g_design.f[fi].Code().c_str(), int(pi + 1), centreK ? "onto the centre of" : "to the surface of",
                    g_design.f[h.feature].name.c_str(), readout::Length(h.y), readout::Unit());
            return;
        }
        else if (here && have) { e.kind = E::Move; e.x = pos[0]; e.z = pos[2]; }
        else if (gup || gdn) {
            size_t fi, pi;
            if (!g_design.At(g_stake, &fi, &pi)) { Say("Grade break: select a road point"); return; }
            if (!ProjectGradeStep(fi, pi, gup, e)) return;
        } else if (rup || rdn || bup || bdn) {
            e.kind = rup || rdn ? E::Radius : E::Bank;
            e.x = rup || bup ? 1 : -1;
        } else if (up || down) {
            e.kind = E::Heights;
            e.y = (up ? 1 : -1) * std::clamp(SettingNum("edit step", 0.1), 0.02, 5.0);
        } else if (level && ref.Ok()) {
            e.kind = E::Level;
            for (auto& f : g_design.f) if (f.area == ref.area)
                for (auto& q : f.pts) if (q.id != ref.id) e.refs.push_back({ref.area,q.id});
        } else { Say("Use the S&D map editor for this tool"); return; }
        ProjectEdit(e);
        return;
    }
    if (!PrepareNativeMutation()) return;
    guest_edit::Action guestAction;
    if (bakeK && CurrentToolAccess().RequestStakes()) {
        Say("Open Bake on the map to preview a guest bake and confirm the destination.");
        return;
    }
    if (!bakeK && !guestAction.Begin()) return;
    if ((undoK || redoK) && !(rup || rdn || bup || bdn || gup || gdn)) {     // undo / redo need no selected stake
        if (undoK) Undo(); else Redo();
        return;
    }
    size_t fi, pi;
    if (!g_design.At(g_stake, &fi, &pi)) { Say("Select a stake first (next / nearest stake, or click one on the map)"); return; }
    const auto& ft = g_design.f[fi]; const auto& q = ft.pts[pi];
    char tag = ft.name.empty() ? '?' : ft.name[0];
    if (!undoK && Locked(ft.area)) { RefuseLocked(ft.area, "Stick edit"); return; }   // keys and the radial menu: a locked colour is not edited
    if (loopK || laterK) { if (CanEdit()) LoopKey(ft, q, laterK && !loopK); return; }   // not a guest's, nor mid import / clear (#24)
    if (!(rup || rdn || bup || bdn || gup || gdn)) {
        if (!g_live) { Say("Editing works on the game's sticks: set stakeout from = sticks"); return; }
        if (undoK) { Undo(); return; }
        if (place) { PlaceCurveSticks(fi); return; }
        if (bakeK) { PreviewRoadBake(); return; }
        if (del && ft.area >= 0 && q.idx >= 0) { DeleteStick(ft.area, q.idx, q.id, q.n); return; }
        if (ft.area < 0 || q.idx < 0) return;                 // edits go by the game's index (idx) and id, never the shown n
    }
    if (roadK || centreK) {                                   // #55: onto another road's proposed surface / centre, one undo step
        roadtarget::Hit h; std::string why;
        if (!RoadTarget(fi, pi, centreK, &h, &why)) { Say("%s: %s", centreK ? "Road centre" : "To road", why.c_str()); return; }
        const std::string to = g_design.f[h.feature].name;
        if (roadK) {
            { UndoGroup group("To road surface"); SetHeights({{ft.area, q.idx, q.id, h.y}}); }
            Say("%c%d to the surface of %s: %.2f %s", tag, q.n, to.c_str(), readout::Length(h.y), readout::Unit());
        } else if (MoveStick(ft.area, q.idx, h.x, h.z, h.y, q.id, false))
            Say("%c%d onto the centre of %s, %.2f %s away, height %.2f", tag, q.n, to.c_str(), readout::Length(h.d), readout::Unit(), readout::Length(h.y));
        return;
    }
    if (groundK) {                                            // the stick to the current ground beneath it, one undo step
        float gy = 0;
        if (!g_site || !DtGround(g_site, float(q.x), float(q.z), &gy) || !std::isfinite(gy)) { Say("Snap to ground: no ground under %c%d", tag, q.n); return; }
        ToGround({{ft.area, q.id}}, {double(gy)});
        return;
    }
    if (here) {                                               // the stick to where you stand, its height kept
        if (!have) return;
        double nx = pos[0], nz = pos[2];
        if (MoveStick(ft.area, q.idx, pos[0], pos[2], NAN, q.id, true, &nx, &nz))
            Say("%c%d moved %.2f %s to E %.3f  N %.3f%s", tag, q.n, readout::Length(std::hypot(nx - q.x, nz - q.z)), readout::Unit(), readout::Length(nx + g_e0), readout::Length(-nz + g_n0), g_gapNote.c_str());
        return;
    }
    if (snap) {                                               // onto the nearest ring of another colour's road
        const align::Ring* best = nullptr; const align::Alignment* on = nullptr; double bd = 30;
        for (auto& a : g_align) {
            if (a.feature == fi) continue;
            for (auto& r : a.rings) { double d = std::hypot(r.p.x - q.x, r.p.z - q.z); if (d < bd) { bd = d; best = &r; on = &a; } }
        }
        if (!best) { Say("Snap: no ring within %.4g %s. Rings are on another colour's road with a bend", readout::Length(30), readout::Unit()); return; }
        if (MoveStick(ft.area, q.idx, best->p.x, best->p.z, best->p.y, q.id, false))
            Say("%c%d snapped %.2f %s onto %s ring %d%s%s, height %.2f", tag, q.n, readout::Length(bd), readout::Unit(), on->name.c_str(), best->num,
                best->tag.empty() ? "" : " ", best->tag.c_str(), readout::Length(best->p.y));
        return;
    }
    if (edgeK) {                                              // a pad stick / road end onto another road's edge (edgesnap.h)
        if (!ft.pad && ft.closed) { Say("Snap to edge: a loop road has no ends"); return; }
        if (!edgesnap::CanSnapStick(ft, pi)) { Say("Snap to edge: select a pad stick or a road's first or last stick"); return; }
        const auto h = edgesnap::Nearest(edgesnap::Roads(g_proj, fi), g_roadHalf, q.x, q.z, 30);
        if (!h.ok) { Say("Snap to edge: no road edge within %.4g %s (another colour's road, road half width %.1f %s)", readout::Length(30), readout::Unit(), readout::Length(g_roadHalf), readout::Unit()); return; }
        const auto& to = g_design.f[h.feature];
        if (MoveStick(ft.area, q.idx, h.x, h.z, h.y, q.id, false))
            Say("%c%d snapped %.2f %s onto the %s edge of %s%s, height %.2f", tag, q.n, readout::Length(h.d), readout::Unit(), h.side > 0 ? "left" : "right",
                to.name.c_str(), h.atEnd ? " (at its end)" : "", readout::Length(h.y));
        return;
    }
    if (rup || rdn) { BendRadiusStep(fi, pi, rup); return; }  // a bend's radius, from a list of round numbers
    if (bup || bdn) { EditBendBank(fi, pi, bup ? 1 : -1); return; }    // a bend's bank, in half-degree steps from 0 to 45
    if (gup || gdn) { EditGradeBreak(fi, pi, gup ? 1 : -1); return; }  // vertical grade break transition, in 0.5 m steps
    if (up || down) {
        double height;
        if (!CurrentEditHeight(ft.area, q, &height)) return;
        double step = std::clamp(std::round(SettingNum("edit step", 0.1) / 0.02) * 0.02, 0.02, 5.0);
        double to = height + (up ? step : -step);
        if (SetHeights({To(ft.area, q, to)})) Say("%c%d: %.2f (%+.2f)", tag, q.n, readout::Length(to), readout::Length(up ? step : -step));
        return;
    }
    if (level) {                                              // every stick of this colour to the selected one's live height
        double height;
        if (!CurrentEditHeight(ft.area, q, &height)) return;
        std::vector<HeightTo> to;
        for (auto& r : ft.pts) to.push_back(To(ft.area, r, height));
        int n = SetHeights(to);
        Say("%s levelled to %.2f: %d stick(s) changed", ft.name.c_str(), readout::Length(height), n);
        return;
    }
    if (grade) GradeRoad(ft, tag);                            // a road: an even slope from its first stick to its last
}

// a survey grid written on a worker thread (LandXML surface, PNEZD, game csv, picture); the DLL stays loaded until
// the writer is done (a hot reload / exit must not unmap its code under it)
static void WriteAsync(Grid g) {
    g.standard = readout::standard;
    if (!MakeDir(g.dir)) { Say("Survey: cannot make %s", g.dir.c_str()); return; }
    AcquireSRWLockExclusive(&g_lk);
    const bool busy = g_hud.writing; g_hud.writing = true;   // one writer at a time (same names, one WRITING flag)
    ReleaseSRWLockExclusive(&g_lk);
    if (busy) { Say("Survey: still writing the last one; try again in a moment"); return; }
    struct Arg { Grid g; HMODULE self; };
    Arg* arg = new Arg{std::move(g), nullptr};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&WriteGrid, &arg->self);
    auto proc = [](LPVOID v) -> DWORD {
        Arg* a = (Arg*)v; HMODULE self = a->self;
        WriteGrid(std::move(a->g)); delete a;
        if (self) FreeLibraryAndExitThread(self, 0);          // never returns into code that may be unloaded
        return 0;
    };
    HANDLE th = CreateThread(nullptr, 0, proc, arg, 0, nullptr);
    if (th) CloseHandle(th);
    else { if (arg->self) FreeLibrary(arg->self); WriteGrid(std::move(arg->g)); delete arg; }
}

// ------------------------------------------------------------------ the original ground (eg.h)
// Digging changes the ground, so the design is measured against a snapshot taken before: "area survey" (Ctrl+F4)
// captures the ground under the design (and 20 m round it) or, with no design, round you, and adds it to the site's
// snapshot <output>\<site>_original_ground.dteg. Cells already captured keep their first reading.
static std::string EgFile() { return SiteFile("_original_ground.dteg"); }
static std::string g_egDate;                                  // when the snapshot file was last written ("Dec 13")
static bool g_egAuto = false;                                 // this site's first-load check is done
static ULONGLONG g_egArm = 0;                                 // Ctrl+F4 pressed once on a full snapshot: re-take until then
static void EgDate() {
    g_egDate.clear();
    WIN32_FILE_ATTRIBUTE_DATA fa = {}; SYSTEMTIME u, t;
    if (!GetFileAttributesExW(W(g_egFile).c_str(), GetFileExInfoStandard, &fa) || !FileTimeToSystemTime(&fa.ftLastWriteTime, &u) ||
        !SystemTimeToTzSpecificLocalTime(nullptr, &u, &t)) return;
    static const char* const mon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char b[16]; snprintf(b, sizeof b, "%s %d", mon[(t.wMonth + 11) % 12], t.wDay); g_egDate = b;
}
// Which map a snapshot belongs to: <site>_original_ground.source.txt beside the .dteg ("source <map file>",
// "hash <its FNV-1a 64>", "map w h ox oz cell"). A map changed since the capture (an author's update, a game update,
// a site edit of the file) gives other ground under the same name: that snapshot is not used for cut / fill.
struct EgId { std::string source, hash, map; };
static std::string EgIdFile() { return g_egFile.substr(0, g_egFile.size() - 5) + ".source.txt"; }   // ".dteg" -> ".source.txt"
static std::string EgMapString() {                            // game memory: the game thread only
    DtMap m{};
    if (!g_site || !DtMapRect(g_site, &m)) return "";
    char b[96]; snprintf(b, sizeof b, "%u %u %d %d %g", m.w, m.h, m.ox, m.oz, m.cell); return b;
}
// hash: the map file's, when a worker has already read it (null: read it here)
static EgId EgIdNow(const std::string* hash = nullptr, bool* workshop = nullptr) {
    EgId id; const SiteInfo si = ReadSite();
    if (workshop) *workshop = si.workshop;
    id.source = si.source; id.hash = hash ? *hash : FileHash(si.sourceAbs);
    id.map = EgMapString();
    return id;
}
static bool EgIdReadFrom(const std::string& file, EgId* id) {   // no shared state: a worker may call it
    FILE* f = stake::Open(file, "r");
    if (!f) return false;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        std::string l = line; while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        const size_t sp = l.find(' '); if (sp == std::string::npos) continue;
        const std::string k = l.substr(0, sp), v = l.substr(sp + 1);
        if (k == "source") id->source = v; else if (k == "hash") id->hash = v; else if (k == "map") id->map = v;
    }
    fclose(f);
    return true;
}
static bool EgIdRead(EgId* id) { return EgIdReadFrom(EgIdFile(), id); }
static std::string EgIdText(const EgId& id) {
    char b[1536];
    snprintf(b, sizeof b, "# Survey and Design: the map this original ground was captured on\nsource %s\nhash %s\nmap %s\n",
             id.source.c_str(), id.hash.c_str(), id.map.c_str());
    return b;
}
static void EgIdWrite(const EgId& id) {
    if (id.source.empty() && id.map.empty()) return;          // nothing known about this map yet
    saveio::Job job; job.path = EgIdFile(); job.data = EgIdText(id); job.carryCrLf = true;
    Submit(g_bigQ, std::move(job));
}
static bool g_egStale = false;                                // changed or unverified snapshot: keep it unused
// What follows a successful load of the snapshot (the grid is already in g_eg): is it still this map's?
static void EgLoaded(const eg::Grid& gr, bool haveWas, const EgId& was, const std::string* hash) {
    ml->Log(MOD, "original ground: %d x %d at %g m (%.0f%% captured) from %s", gr.nx, gr.nz, gr.cell, gr.Coverage() * 100, g_egFile.c_str());
    EgDate();
    bool workshop = false;
    const EgId now = EgIdNow(hash, &workshop);
    // Different Workshop items can use the same title and hence the same old
    // ground filename. Only a matching recipe hash can identify a legacy grid.
    const bool missingWorkshop = now.source.empty() && was.source.starts_with("workshop-") &&
                                 WorkshopRecipe(std::string_view(was.source).substr(9));
    if (missingWorkshop || (workshop && (!haveWas || was.hash.empty() || now.hash.empty()))) {
        ml->Log(MOD, "original ground: NOT USED, cannot verify the Workshop recipe");
        g_eg.Clear(); g_egStale = true; g_egAuto = true;
        Say("Original ground: cannot verify this Workshop map. The snapshot is kept but unused. Check the recipe. Capture shortcut: %s.", KeyOr("area survey", "unbound").c_str());
        return;
    }
    if (!haveWas) { EgIdWrite(now); return; }                 // older local map with no metadata
    std::string why;
    if (!was.source.empty() && !now.source.empty() && was.source != now.source) why = "map file " + was.source + " -> " + now.source;
    else if (!was.hash.empty() && !now.hash.empty() && was.hash != now.hash) why = "map file " + now.source + " changed";
    else if (!was.map.empty() && !now.map.empty() && was.map != now.map) why = "map size " + was.map + " -> " + now.map;
    if (!why.empty()) {
        ml->Log(MOD, "original ground: NOT USED, captured on another version of this map (%s)", why.c_str());
        g_eg.Clear(); g_egStale = true; g_egAuto = true;      // no automatic capture over it: the player decides
        Say("Original ground: map changed since capture%s%s. Snapshot unused. Recapture shortcut: %s (old one kept as .bak)",
            g_egDate.empty() ? "" : " on ", g_egDate.c_str(), KeyOr("area survey", "unbound").c_str());
    } else {
        // Fill gaps only. A temporarily unreadable recipe or unknown map size
        // must not erase evidence from the original capture.
        EgId filled = was;
        if (filled.hash.empty()) filled.hash = now.hash;
        if (filled.map.empty()) filled.map = now.map;
        if (filled.source.empty() && filled.hash == now.hash) filled.source = now.source;
        if (filled.source != was.source || filled.hash != was.hash || filled.map != was.map) EgIdWrite(filled);
    }
}
// async save io: the snapshot is read on the worker; the next frame that sees it done applies it (EgLoadPoll). Until then
// there is no snapshot (g_egLoading): nothing captures over it and the HUD says so.
struct EgLoadRes { bool done = false, ok = false, haveWas = false; unsigned serial = 0; std::string file, err, hash, sourceAbs; eg::Grid grid; EgId was; };
static EgLoadRes g_egLoadRes;                                 // under g_lk
static unsigned g_egLoadSerial = 0;
static void EgLoadAsync() {
    // A load can start and finish between volume steps.
    if (g_volOn && !coop::SharedGround()) { g_vol.Cancel(); g_volOrigWait = true; }
    g_egLoading = true;
    const unsigned serial = g_egLoadSerial;
    const std::string file = g_egFile, idFile = EgIdFile(), sourceAbs = ReadSite().sourceAbs;
    saveio::Job j; j.kind = saveio::Kind::Task; j.path = "load:" + file;
    j.run = [serial, file, idFile, sourceAbs](std::string*) {
        EgLoadRes r; r.serial = serial; r.file = file; r.sourceAbs = sourceAbs;
        try {
            r.ok = eg::Load(file, &r.grid, &r.err);
            if (r.ok) { r.haveWas = EgIdReadFrom(idFile, &r.was); r.hash = FileHashRaw(sourceAbs); }
        } catch (...) {                                       // W6-4: always post a result, or g_egLoading stays set
            r.ok = false; r.err = "exception while reading"; r.grid = eg::Grid(); r.hash.clear();
        }
        r.done = true;
        AcquireSRWLockExclusive(&g_lk); g_egLoadRes = std::move(r); ReleaseSRWLockExclusive(&g_lk);
        return true;
    };
    Submit(g_bigQ, std::move(j));
}
static void EgLoadPoll() {
    if (!g_egLoading) return;
    EgLoadRes r;
    AcquireSRWLockExclusive(&g_lk);
    if (g_egLoadRes.done) { r = std::move(g_egLoadRes); g_egLoadRes = EgLoadRes(); }
    ReleaseSRWLockExclusive(&g_lk);
    if (!r.done || r.serial != g_egLoadSerial) return;        // none yet, or one for a load since replaced
    g_egLoading = false;
    if (!g_egLoaded || r.file != g_egFile) return;            // the site changed meanwhile
    g_egRev++;
    if (r.ok && g_eg.Set(r.grid)) EgLoaded(r.grid, r.haveWas, r.was, ReadSite().sourceAbs == r.sourceAbs ? &r.hash : nullptr);
    else g_egDate.clear();
}
static void LoadEg() {
    session::Timer timer{session::costs.io};
    // Snapshot reads and writes share the same FIFO, including the map ID.
    g_eg.Clear(); g_egOn = false; g_egFile = EgFile(); g_egLoaded = true; g_egAuto = false; g_egArm = 0; g_egStale = false; g_egRev++;
    g_egLoadSerial++; g_egLoading = false;                    // a load still running for an older one is dropped when it ends
    if (g_asyncIo.load()) { g_egDate.clear(); EgLoadAsync(); return; }
    eg::Grid gr; std::string err;
    if (eg::Load(g_egFile, &gr, &err) && g_eg.Set(gr)) { EgId was; const bool have = EgIdRead(&was); EgLoaded(gr, have, was, nullptr); }
    else g_egDate.clear();
}
// Is there a snapshot file (or one queued to be written)? The big queue holds the snapshot's writes.
static bool EgFileThere() {
    if (g_egFile.empty()) return false;
    const saveio::Last q = g_bigQ.Pending(g_egFile);
    if (q != saveio::Last::None) return q == saveio::Last::Exists;
    return GetFileAttributesW(W(g_egFile).c_str()) != INVALID_FILE_ATTRIBUTES;
}
// What Ctrl+F4 says when it stops a capture (after LoadEg): async, "being read back" only if there is a file (W6-3)
static const char* EgStopNote() {
    if (g_egLoading && EgFileThere()) return "Original ground: stopped. Nothing changed, your earlier snapshot is being read back";
    if (!g_egLoading && g_eg.Result().Valid() && !g_eg.Result().Empty()) return "Original ground: stopped. Nothing changed, your earlier snapshot is still the one in use";
    return "Original ground: stopped (nothing saved)";
}
// the snapshot already covers the whole map
static bool EgCoversMap(const DtMap& m) {
    const eg::Grid& g = g_eg.Result();
    if (!g.Valid() || g.Empty()) return false;
    const eg::Rect r = g.Bounds();
    return r.valid && r.x0 <= m.x0 + g.cell && r.z0 <= m.z0 + g.cell && r.x1 >= m.x1 - g.cell && r.z1 >= m.z1 - g.cell;
}
// Capture the original ground: the whole map when the game gives its rectangle (else the design + 20 m, or round you).
// Cells already captured keep their first reading, unless retake (the player asked to start again from the ground now).
static void StartEg(uintptr_t site, bool have, double px, double pz, bool retake = false, bool quiet = false) {
    if (g_egFile != EgFile()) LoadEg();                      // the site's name came late
    if (g_egLoading) { if (!quiet) Say("Original ground: still reading the saved snapshot; press again in a moment"); return; }
    if (g_egStale) { g_egStale = false; retake = true; }      // a changed map: start afresh (a re-take keeps the old as .bak)
    double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    DtMap m{};
    const bool rect = DtMapRect(site, &m);
    if (rect) { x0 = m.x0; z0 = m.z0; x1 = m.x1; z1 = m.z1; }
    else {
        for (auto& ft : g_design.f) for (auto& q : ft.pts) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); z0 = std::min(z0, q.z); z1 = std::max(z1, q.z); }
        if (x0 <= x1) { x0 -= 20; z0 -= 20; x1 += 20; z1 += 20; }
        else if (have) { const double r = kRadii[g_radiusIdx]; x0 = px - r; x1 = px + r; z0 = pz - r; z1 = pz + r; }
        else { Say("Original ground: no design and no position"); return; }
    }
    if (rect) {                                               // inside the map (its far edges are exclusive)
        x0 = std::max(x0, double(m.x0) + 0.05); z0 = std::max(z0, double(m.z0) + 0.05);
        x1 = std::min(x1, double(m.x1) - 0.05); z1 = std::min(z1, double(m.z1) - 0.05);
    }
    if (x1 <= x0 || z1 <= z0) { Say("Original ground: the area is off the map"); return; }
    const eg::Grid& old = g_eg.Result();
    // 1 m (the survey spacing), coarser on a map too big for the snapshot's 4000 cells a side
    if (retake) g_eg.Clear();                                // a re-take starts afresh, at today's spacing
    double cell = old.Valid() && !old.Empty() ? old.cell : std::max(0.25, double(g_spacing));
    while ((x1 - x0) / cell > eg::kMaxCells - 2 || (z1 - z0) / cell > eg::kMaxCells - 2) cell *= 2;
    if (!g_eg.Start(x0, z0, x1, z1, cell, retake)) { Say("Original ground: %s", g_eg.Error().c_str()); return; }
    g_egOn = true;
    if (retake) {                                             // keep the one we replace, in case
        {   // the copy of up to 64 MB goes after any save still queued, and before the new one (the same worker, in order)
            session::Timer timer{session::costs.io};
            saveio::Job c; c.kind = saveio::Kind::Copy; c.from = g_egFile; c.path = g_egFile + ".bak";
            if (g_asyncIo.load()) Submit(g_bigQ, std::move(c)); else CopyFileW(W(g_egFile).c_str(), W(g_egFile + ".bak").c_str(), FALSE);
        }
        Say("Original ground: re-taking %.0f x %.0f %s from the ground as it is now. Stop and keep the old one (.bak): %s", readout::Length(x1 - x0), readout::Length(z1 - z0), readout::Unit(), KeyOr("area survey", "unbound").c_str());
    } else if (quiet) Say("Original ground: first visit to this site, capturing the whole map (%.0f x %.0f %s)", readout::Length(x1 - x0), readout::Length(z1 - z0), readout::Unit());
    else Say("Original ground: capturing %.0f x %.0f %s at %.4g %s (cells already captured are kept). Stop: %s", readout::Length(x1 - x0), readout::Length(z1 - z0), readout::Unit(), readout::Length(cell), readout::Unit(), KeyOr("area survey", "unbound").c_str());
}
// async save io: the finished snapshot is copied (the worker never reads g_eg) and saved, with its map id, on the worker;
// the player is told, and the date re-read, by the next frame (g_egSaved). A failure comes back through ReportIoFailures.
static std::atomic<bool> g_egSaved{false};
static void EgSaveAsync(const eg::Grid& gr) {
    auto grid = std::make_shared<const eg::Grid>(gr);
    const std::string noHash;
    const EgId now0 = EgIdNow(&noHash);                       // source and map now (game memory); the hash is read by the worker
    const std::string file = g_egFile, idFile = EgIdFile(), sourceAbs = ReadSite().sourceAbs;
    char msg[160]; snprintf(msg, sizeof msg, "Original ground saved: %.0f x %.0f %s, %.0f%% captured", readout::Length(gr.Bounds().Width()), readout::Length(gr.Bounds().Depth()), readout::Unit(), gr.Coverage() * 100);
    const std::string note = msg;
    saveio::Job j; j.kind = saveio::Kind::Task; j.path = file;
    j.run = [grid, file, idFile, sourceAbs, now0, note](std::string* err) {
        if (!EnsureParent(W(file))) { *err = LastErr("cannot make the folder"); return false; }
        EgId id = now0; id.hash = FileHashRaw(sourceAbs);     // W6-5: hash the map first, so the id follows the snapshot at once
        if (!eg::Save(*grid, file, err)) return false;
        if (!(id.source.empty() && id.map.empty())) {
            saveio::Job w; w.kind = saveio::Kind::Write; w.path = idFile; w.data = EgIdText(id); w.carryCrLf = true;
            if (!ExecIo(w, err)) return false;
        }
        SayLater("%s", note.c_str()); g_egSaved = true;
        return true;
    };
    Submit(g_bigQ, std::move(j));
}
static void StepEg(uintptr_t site) {
    if (!g_egOn) return;
    g_eg.Step([site](float x, float z, float* y) { return DtGround(site, x, z, y) && std::isfinite(*y); }, 6000, 3.0);
    if (g_eg.Running()) return;
    g_egOn = false;
    ++g_egRev;
    if (g_volOn && !coop::SharedGround()) { g_vol.Cancel(); g_volOrigWait = true; } // capture may start and finish between volume steps
    const eg::Grid& gr = g_eg.Result();
    std::string err;
    if (!g_eg.Error().empty()) Say("Original ground: %s", g_eg.Error().c_str());
    else if (g_asyncIo.load()) EgSaveAsync(gr);
    else {
        session::Timer timer{session::costs.io};
        if (MakeDir(OutputRoot()), MakeDir(SitesDir()), eg::Save(gr, g_egFile, &err) && (EgDate(), EgIdWrite(EgIdNow()), true)) Say("Original ground saved: %.0f x %.0f %s, %.0f%% captured", readout::Length(gr.Bounds().Width()), readout::Length(gr.Bounds().Depth()), readout::Unit(), gr.Coverage() * 100);
        else Say("Original ground: saving failed: %s", err.c_str());
    }
}
// A missing baseline sample must never be supplied by live terrain.
static bool OriginalGround(float x, float z, float* y) {
    // A gap in a shared survey must stay a gap on every PC, including the host.
    if (const auto* shared = coop::SharedGround()) return shared->Height(x,z,y);
    const eg::Grid& gr = g_eg.Result();
    return !g_egOn && gr.Valid() && !gr.Empty() && gr.Height(x, z, y);
}
// the snapshot as a survey grid for the LandXML / PNEZD writer (Ctrl+E)
static bool EgToSurvey(const std::string& dir, const std::string& name, Grid* out) {
    const eg::Grid& gr = g_eg.Result();
    if (g_egOn || !gr.Valid() || gr.Empty() || gr.Coverage() <= 0) return false;
    Grid g; g.dir = dir; g.name = name; g.site = ReadSite().name; g.e0 = g_e0; g.n0 = g_n0;
    g.cmd = "in game: original ground snapshot " + g_egFile;
    for (int i = 0; i < gr.nx; i++) g.xs.push_back(gr.x0 + i * gr.cell);
    for (int j = 0; j < gr.nz; j++) g.zs.push_back(gr.z0 + j * gr.cell);
    g.y = gr.y;
    *out = std::move(g);
    return true;
}

static void ResetDesign() {
    g_diagnostics.Reset();
    guest_edit::Reset();
    g_pendingBake = {};
    g_dividedParts.clear();
    g_dividedSource.reset();
    g_roadBakes = {};
    g_bakeWarning.clear();
    coop::ResetSession();
#ifdef SURVEY_CREW_LAB
    crewlab::Close();
#endif
    vehicle_wizard::ReportInputStop("Stopped. The site was reset.");
    contour::StopProbe();
    vehicle_wizard::ui={};
    inspector::panel={};
    // Dirt Town can save as it leaves, after the final in-world poll. Use
    // only complete writes from this exact site load, never the next one.
    if (g_saveSolo && !g_projectLog.empty() && !g_atSite.empty() && crewpoints::OwnsSave()) {
        std::ifstream log(g_projectLog, std::ios::binary);
        for (const auto& save : g_saveWrites.Finish(log)) {
            if (save != g_atSave) CarrySave(save, true);
            if (save != g_atSave) break;
        }
    }
    g_saveWrites = {};
    g_startupSaveWrites = {};
    g_dormantSource.clear();
    g_dormantConflict = false;
    g_saveSolo = g_attachedOnline = false;
    g_lastNativeSlotCheck = "none";
    g_saveLogGeneration = 0;
    g_nextSoloCheck = 0;
    g_nextSourceRestore = 0;
    if (!g_projectDraft.empty() || !g_sourceDraft.empty()) {
        const auto& draft = g_projectDraft.empty() ? g_sourceDraft : g_projectDraft;
        const bool linked = project_draft::Finish(draft, g_projectLog.parent_path());
        ml->Log(MOD, "S&D points: %s", linked ? "linked draft to first save" : "kept pending draft");
        g_projectDraft.clear();
        g_sourceDraft.clear();
    }
    g_projectLog.clear();
    ResetRadial();
    g_sourceClick = mapview::SourceChoice::None;
    g_confirmProjectBake = -1;
    g_restorePoints = false;
    if (g_independent) {
        std::swap(g_worldHide, g_projectHide);
        g_follow = false;
    }
    g_projectHide = 0;
    g_projectVersion = 0;
    g_pass = {};
    g_passDepth[0] = g_startOffset[0] = 0;
    g_independent = g_projectLoaded = false;
    crewpoints::Reset();
    g_editor = {};
    crewpoints::shared = {};
    crewpoints::projectGuest = false;
    ++crewpoints::projectRevision;
    g_projectPath.clear();
    g_projectBytes.clear();
    StopContour();
    g_trial.reset();
    g_machine = 0;
    g_machinePicker = false;
    g_lastMachine = {};
    if (session::record) evidence::Event("reset", evidence::Object{}.Add("site", g_atSite)
        .Add("save", g_atSave).Add("undo_before", g_undo.Size()).Add("marked_before", ramp::Any(g_map.ramp)));
    g_design = {}; g_designPath.clear(); g_designTime = {};
    g_live = false; g_liveSig = 0; g_areas = 0;
    g_curvePlacements = {};
    g_postGround.Clear();
    g_align.clear(); g_bank.clear(); g_proj = {}; g_projSig = 0;
    g_nextSettings = 0; g_stake = kNoStake; g_pickArea = -1;
    g_undo.Clear(); g_redo.Clear(); g_rampGate = ramp::Gate(); g_importBusy = false; g_pendingSavedNative.reset(); g_pendingCleared.clear(); g_impOps.clear(); g_impArm = 0; g_impArmedIdx = -1; g_impAt = 0;
    g_impBake.clear(); g_impRadii = g_impBanks = false;
    g_clearAt = 0; g_clearRefused = 0; g_stickSearchAt = 0;
    g_stickSearchNext = 0;
    g_impRemoved.clear(); g_impAdded.clear();
    g_clearBusy = false; g_clearOps.clear(); g_clearUndo.clear();
    g_map.Reset(); g_map.edit = g_map.moveAll = g_mapOpen = g_typing = false;
    g_vol.Cancel(); g_volCurrent.Cancel(); g_volOn = false; g_volSig = 0; g_volOrigWait = false;
    session::Reset(); testguide::Reset();
    recorder::debug.ResetContext();
}
static void PlaytestSettings() {
    const bool external = settings_spec::TrimLower(SettingStr("external diagnostics")) == "on";
    g_diagnostics.Configure(external ? W(OutputRoot()+"\\diagnostics") : std::wstring{});
    std::string mode = datadir::Trim(SettingStr("playtest mode"));
    for (auto& c : mode) c = char(tolower((unsigned char)c));
    const bool debug = mode == "debug";
    const bool guided = mode == "guided", record = guided || mode == "record" || debug;
    auto& trace = recorder::debug;
    const unsigned hz = debug ? unsigned(std::clamp(SettingNum("debug sample hz",5),1.,10.)) : 0;
    const size_t budget = debug ? size_t(std::clamp(SettingNum("debug limit mb",64),1.,512.)) * 1024 * 1024 : 0;
    const bool active = record || mode == "benchmark";
    static std::string debugRoot;
    const auto root = active ? OutputRoot() : std::string{};
    const bool changed = (debug && debugRoot != root) || debug != trace.Enabled() || trace.budget != budget || (debug && trace.interval != 1000/hz);
    if (changed || guided != session::guided || record != session::record || active != evidence::Enabled()) {
        g_diagnostics.Reset();
        trace.ResetContext();
        debugRoot = debug ? root : std::string{};
        trace.budget = budget;
        if (debug) trace.interval = 1000/hz;
        session::Reset(); testguide::Reset();
        evidence::Configure(false, {}, {}, {}, {}, {});
    }
    session::guided = guided;
    session::record = record;
    if (active) evidence::Configure(true, W(root + "\\evidence"), kModVersion,
        ml->version >= 3 && ml->game_version ? ml->game_version : "",
        ml->version >= 3 && ml->game_id ? ml->game_id : "", SURVEY_COMMIT);
    if (debug && changed) trace.Write("debug_start", evidence::Object{}.Add("hz",hz).Add("budget_bytes",budget)
        .Add("bookmark", CurrentKey("debug bookmark")));
}

static void ClearPointSelection() {
    const bool had = g_stake != kNoStake || !g_map.multi.empty() ||
                     (g_independent && (g_map.addColour != mapview::kAddSel || g_map.placeStick));
    g_stake = kNoStake;
    g_pickArea = -1;
    g_map.multi.clear();
    if (g_independent) {
        g_map.addColour = mapview::kAddSel;
        g_map.placeStick = false;
    }
    if (had) Say(g_independent ? "No S&D point selected" : "No stake selected");
}

static void HandleClearSelectionKey(bool shift, bool editingBlocked) {
    // Drain blocked presses as well. Num- deletes a digit while typing.
    if (ShortcutPressed("clear selection", false, shift) && !editingBlocked) ClearPointSelection();
}

// Remember the last braking mode so the toggle can restore it, even after a restart.
static bool SaveLimiter(contour::Limiter mode) {
    if (!ml->SetSetting || ml->SetSetting(MOD, "excavator limiter", contour::LimiterName(mode)) != 1) return false;
    const auto braking = mode == contour::Limiter::Off ? contour::limiter.load() : mode;
    if (braking != contour::Limiter::Off &&
        settings_spec::TrimLower(SettingStr("excavator limiter resume")) != contour::LimiterName(braking))
        ml->SetSetting(MOD, "excavator limiter resume", contour::LimiterName(braking));
    contour::limiter = mode;
    return true;
}

// Hosts can report both the plain and shifted action. Drain both before dispatch.
static void HandleSlipKeys(bool shift, bool textInput, bool& on, SlipMode& mode) {
    const bool toggle = ShortcutPressed("show hud", false, shift);
    const bool cycle = ShortcutPressed("cycle slip", false, shift);
    const bool card = ShortcutPressed("show keys", false, shift);
    if (textInput) return;
    if (cycle) {
        mode = mode == SlipMode::Full ? SlipMode::Lite :
               mode == SlipMode::Lite ? SlipMode::Minimap : SlipMode::Full;
        on = true;
    } else if (toggle) on = !on;
    else if (card) { g_keysCard = !g_keysCard; g_keyPage = 0; }
}

static void HandleMinimapKeys(bool shift, bool textInput, bool on, minimap::Zoom& zoom) {
    // Drain blocked presses so leaving a text box or opening the slip never replays one.
    const bool closer = ShortcutPressed("minimap zoom in", false, shift);
    const bool farther = ShortcutPressed("minimap zoom out", false, shift);
    if (on && !g_mapOpen && !textInput) zoom.Step(closer, farther);
}

static void HandleVolumesKey(bool shift, bool typingNow, bool hasDesign) {
    // KeyPressed consumes the rising edge, including when Shift is down.
    const bool detail = commands::Take("volume detail");
    if ((!ShortcutPressed("volumes") && !detail) || typingNow) return;
    if (detail || shift) {
        if (!g_volOn) return;
        g_volDetail = !g_volDetail;
        Say(g_volDetail ? "Volumes: detailed survey slip" : "Volumes: summary on the survey slip");
    } else if (hasDesign) VolumesKey();
    else if (g_volOn) {
        g_vol.Cancel();
        g_volCurrent.Cancel();
        g_volOn = false;
        g_volOrigWait = false;
        Say("Volumes off");
    } else Say("Volumes: no design or sticks to measure");
}

// Changes the mode only. Arming, the target and the mount checks stay with tracking.
static void HandleLimiterKeys(bool shift, bool blocked) {
    // Drain both, even while blocked, so neither press replays later.
    const bool toggle = ShortcutPressed("toggle limiter", false, shift);
    const bool cycle = ShortcutPressed("cycle limiter", false, shift);
    if (blocked || (!toggle && !cycle)) return;
    using contour::Limiter;
    const auto now = contour::limiter.load();
    Limiter next = contour::NextLimiter(now);
    if (!cycle) next = now != Limiter::Off ? Limiter::Off :
        settings_spec::TrimLower(SettingStr("excavator limiter resume")) == "soft" ? Limiter::Soft : Limiter::Hard;
    if (!SaveLimiter(next)) { Say("Could not save. Check that survey_design.ini is writable."); return; }
    Say(next == Limiter::Off ? "Bucket limiter Off. No braking near grade." :
        next == Limiter::Soft ? "Bucket limiter Soft. Progressive braking near grade." :
        "Bucket limiter Hard. Firm braking near grade.");
}

static void SetHistoryLimit(double value) {
    const auto cap = undo::ClampCap(value);
    g_undo.SetCap(cap);
    g_redo.SetCap(cap);
    g_editor.TrimHistory(cap);
    crewpoints::TrimShared();
}

static void ProjectKey(uintptr_t site, bool confirmingBake = false) {
    using Choice = mapview::SourceChoice;
    auto choice = g_sourceClick;
    g_sourceClick = Choice::None;
    const bool key = ShortcutPressed("independent design");
    if (key && choice == Choice::None) choice = g_independent ? Choice::Configured : Choice::Points;
    const bool restoring = g_restorePoints && choice == Choice::None;
    if (restoring) choice = Choice::Points;
    if (choice != Choice::None && (g_typing || ImGuiWantsText())) choice = Choice::None;
    if (choice == Choice::None && !g_independent) return;
    using crewpoints::Role;
    const auto role = crewpoints::CurrentRole();
    const bool guest = role == Role::Guest;
    // Joining, or a session that is no longer the one these points belong to.
    const bool ready = role != Role::None && (!g_independent ||
        (guest == crewpoints::projectGuest && (!guest || g_projectPath == crewpoints::GuestPath())));
    if (!ready) {
        if (!g_independent) { if (!restoring) Say("Waiting for your player number. Try again in a moment."); return; }
        g_restorePoints = g_saveSolo || role == Role::None;   // release tracking now, return to this view in the same session
        choice = Choice::Configured; // never persist a forced multiplayer fallback
    }
    if (choice == Choice::None) return;
    const bool usePoints = choice == Choice::Points;
    if (ready && usePoints && !g_independent && (guest_edit::run || g_guestBake)) {
        if (!restoring) Say("Wait for the current stake changes to finish.");
        return;
    }
    const bool editing = !g_map.pen.draft.empty() || g_map.pendingPen || g_map.drag.on || g_map.all.on || g_map.box.on;
    if (ready && (editing || g_clearBusy || g_importBusy || (!g_independent && g_trial))) {
        if (!restoring) Say("Finish or cancel pending edits and remove any temporary test road first");
        return;
    }
    // After a host change the old guest file must not block opening the new one.
    // Never unload a project while its design is still active.
    if (ready && guest && usePoints && !g_independent && crewpoints::projectGuest &&
        g_projectPath != crewpoints::GuestPath()) crewpoints::Unload();
    if (ready && !restoring && (usePoints != g_independent || g_restorePoints) && !PrepareProjectMutation()) return;
    if (ready && restoring) {
        const ULONGLONG now = GetTickCount64();
        if (now < g_nextSourceRestore) return;
        if (guest ? crewpoints::GuestPath().empty() : !g_saveSolo || !FollowSave(true) || !crewpoints::OwnsSave()) { g_nextSourceRestore = now + 250; return; }
        g_nextSourceRestore = 0;
    }
    // Save detection can finish after the player opens the map. Defer the
    // automatic request while busy, but try an unreadable project only once.
    const bool pending = ready && std::exchange(g_restorePoints, false);
    if (usePoints == g_independent) {
        if (pending && !restoring && ready && !RememberSource()) Say("Could not remember the design source for this save.");
        return;
    }
    if (!g_independent && !LoadProject()) return;

    // Switching views manually discards the preview. Only its confirmation
    // can carry it to Game stakes.
    std::optional<mapview::MapEvent> bake;
    if (confirmingBake && g_independent && ready && !usePoints)
        bake = std::exchange(g_map.gameBake, std::nullopt);
    CheckSeat(site);
    StopContour();
    g_trial.reset();
    ResetRadial();
    std::swap(g_worldHide, g_projectHide);
    g_pass = {};
    g_passDepth[0] = g_startOffset[0] = 0;
    g_independent = usePoints;
    if (!usePoints) crewpoints::wire.AllowEdits(false);
    g_vol.Cancel(); g_volCurrent.Cancel(); g_volOn = false; g_volSig = 0; g_volOrigWait = false;
    crewpoints::Merge();
    g_design = g_independent ? ShownDesign() : stake::Design{};
    g_live = false; g_liveSig = 0;
    g_stickSearchNext = 0;
    g_stake = kNoStake; g_pickArea = -1; g_nextSettings = 0;
    g_designPath.clear(); g_designTime = {}; g_postGround.Clear();
    const bool placed = g_map.placed, follow = g_map.follow;
    g_projSig = 0; g_map.Reset(); g_typing = false;
    g_rampGate = {};
    if (g_mapOpen) { g_map.placed = placed; g_map.follow = follow; }
    if (ready && !usePoints && g_fromSticks && g_mapOpen && bake) g_map.PreviewBake(std::move(*bake));
    g_map.importOpen = false;
    g_map.addColour = mapview::kAddSel;
    g_map.placeStick = false;
    g_impArm = 0; g_impArmedIdx = -1;
    if (ready && g_independent && !guest && !g_atSave.empty() && g_projectPath.empty())
        Say("S&D points are separate from this save and may not reopen.");
    else if (ready && !restoring && !RememberSource()) Say("Source switched. Could not remember it for this save.");
    else if (!g_independent) Say(g_fromSticks ? "Using Game stakes." : "Using the configured design file.");
    else if (guest && !g_projectVersion && !crewpoints::sharing && project_draft::OtherGuestFiles(W(g_projectPath))) {
        Say("New guest project. Find earlier projects in Edit > File > Import > Recovery.");
        if (!restoring && g_mapOpen && syncsteam::hints.guestWorld.starts_with("join ")) {
            g_map.importOpen = g_map.importRecovery = g_map.importAll = true;
            g_map.importFromShare = false;
            ScanImports(2);
        }
    }
    else if (restoring) Say(guest ? "Restored S&D points." : "Restored S&D points for this save.");
    else if (guest) Say("Using S&D points. Your guest project stays on this PC for this lobby.");
    else if (g_projectPath.empty()) Say("S&D keeps a draft until the game saves.");
    else Say("Using S&D points. Changes save automatically.");
}

// The experiment uses the file-design rendering path. It never imports,
// plants, hides or removes stakes. Switching back re-reads the configured source.
static void TrialKey(uintptr_t site) {
    const bool pressed = ShortcutPressed("zero stake road") && !g_typing && !ImGuiWantsText();
    if (g_independent) {
        if (pressed) Say("Switch off S&D points before using the temporary road");
        return;
    }
    if (!pressed && !ZeroTrial()) return;
    CheckSeat(site);
    int player = -1;
    const bool solo = ml->version >= 5 && ml->Session && !ml->Session(&player);
    if (ZeroTrial()) {
        if (!pressed && solo && g_trial->machine == g_machine && trial::Empty(site)) return;
        StopContour();
        g_trial.reset();
        g_design = {}; g_designPath.clear(); g_designTime = {};
        g_stake = kNoStake; g_nextSettings = 0; g_projSig = 0;
        Say("Zero-stake test ended. Restoring the configured design.");
        return;
    }
    if (!solo || !contour::Supported()) { Say("Zero stakes requires solo play on a supported game build"); return; }
    if (!trial::Empty(site)) { Say("Zero stakes: use a test save with all eight groups empty"); return; }
    if (!g_machine || contour::Holding(g_machine) || g_importBusy || g_clearBusy || g_mapOpen) {
        Say("Zero stakes: sit in a dozer, release Hold grade and close the map"); return;
    }
    trial::Edge e{};
    float ground = 0, heading = 0;
    if (!trial::Pose(g_machine, &e) || std::hypot(e.dx, e.dz) < .9 ||
        !DtGround(site, float(e.x), float(e.z), &ground) || !std::isfinite(ground) ||
        !DtHeading(site, &heading) || !std::isfinite(heading)) {
        Say("Zero stakes: need a level blade, ground and a forward view"); return;
    }
    auto f = trial::Road(e, heading, ground);
    auto road = trial::Surface(trial::Alignment(f));
    if (!road.Banked() || e.width > 8) { Say("Zero stakes: road unavailable or blade wider than %.4g %s", readout::Length(8), readout::Unit()); return; }
    g_follow = false;
    g_live = false; g_liveSig = 0; g_areas = 0;
    g_stake = kNoStake; g_pickArea = -1; g_projSig = 0;
    g_design = {}; g_design.file = "Zero-stake experiment"; g_design.f.push_back(std::move(f));
    g_trial = std::make_shared<trial::Run>(trial::Run{site, g_machine, std::move(road)});
    ml->Log(MOD, "Zero stakes: blade (%.3f, %.3f) road elevation %.3f, 8 m wide, R20, 6%% bank", e.x, e.z, ground);
    Say("Zero stakes: temporary 3.4\xC2\xB0 bank at %.2f %s. Engage: %s. Remove: %s.", readout::Length(ground), readout::Unit(),
        KeyOr("follow curves", "tracking button").c_str(), KeyOr("zero stake road", "unbound").c_str());
}

static void ConfirmNativeBake(uint32_t element, int colour);
// Runs at the start of every frame: the loader reads the ground in that hook too (kit_cmd's `ground`), never in a tick.
static __declspec(noinline) void Update(uintptr_t site, coop::Frame* sync = nullptr) {
    if (!site) { guest_edit::Stop("Left the site."); StepGuestBake(true); return; }
    SayPending();
    static ULONGLONG s_siteCheckUntil = 0, s_nextSiteCheck = 0;
    static unsigned s_loads = SiteLoads();
    if (const unsigned n = SiteLoads(); n != s_loads) {        // a map (or the menu) loaded, even at the same address
        s_loads = n;
        if (site == g_site) { ml->Log(MOD, "site: a new load at the same address: closing the map, resetting"); g_site = 0; }
    }
    if (site != g_site) { s_siteCheckUntil = GetTickCount64() + 30000; g_siteSince = GetTickCount64(); }
    if (GetTickCount64() < s_siteCheckUntil && GetTickCount64() >= s_nextSiteCheck && site == g_site) {
        s_nextSiteCheck = GetTickCount64() + 2000;           // the log names the site late: reload its files when it does
        const std::string slug = SiteKey(ReadSite()), root = SitesDir() + "\\" + slug;
        if (g_egLoaded && !g_egOn && g_egFile != root + "_original_ground.dteg") LoadEg();
    }
    if (site != g_site) {
        StepGuestBake(true);
        g_guestBakeUnresolved = false;
        g_guestBakeLog.clear();
        g_guestBakePreview.reset();
        FlushSaves("the site changed");                       // the old site's queued files land before anything of the new one is read
        ResetDesign(); ResetRadii();
        g_site = site; g_anchor = false; g_eg.Clear(); g_egOn = false; g_egLoaded = false;
        if (g_rigs.scanned && LoadedModDirs() != g_rigDirs) ScanVehicles(false);   // mods can change at the main menu
        PrepareFolders();
    }
    guest_edit::CheckRole();
    FollowSave();
    EnsurePump();
    ReportIoFailures();
    EgLoadPoll();
    if (g_egSaved.exchange(false)) EgDate();
    ULONGLONG now = GetTickCount64();
    const int confirmedBakeColour = std::exchange(g_confirmProjectBake, -1);
    ProjectKey(site, confirmedBakeColour >= 0);
    TrialKey(site);
    if (now >= g_nextSettings) {
        g_nextSettings = now + 1000;
        PlaytestSettings();
        {   // async save io: off by default; turning it off waits for what is queued, so the sync writes never race a worker
            std::string a = datadir::Trim(SettingStr("async save io")); for (auto& ch : a) ch = (char)tolower((unsigned char)ch);
            const bool on = a == "on" || a == "yes" || a == "true" || a == "1";
            // Retry the setting next tick while a writer owns files. Never race it with synchronous I/O.
            if (on != g_asyncIo.load() && (on || (!g_saveQ.Busy() && !g_bigQ.Busy()))) {
                g_asyncIo = on;
                ml->Log(MOD, "async save io: %s", on ? "on (file writes run on worker threads)" : "off (file writes run in place)");
            }
        }
        g_e0 = std::clamp(SettingNum("origin easting", 0), -1e9, 1e9); g_n0 = std::clamp(SettingNum("origin northing", 0), -1e9, 1e9);
        g_spacing = float(std::clamp(SettingNum("survey spacing", 0.5), 0.25, 10.0));
        SetHistoryLimit(SettingNum("undo steps", undo::kDefaultCap));
        g_roadHalf = std::clamp(SettingNum("road half width", 4), 0.5, 50.0);
        {
            double pm = SettingNum("pad max edge m", 0);
            pm = pm > 0 ? std::clamp(pm, 2.0, 1000.0) : 0;       // 0 = the game's whole pad
            if (pm != g_padMaxEdge) {
                g_padMaxEdge = stake::g_padMaxEdge = pm;
                g_designTime = {}; // reload save designs; live sticks include the limit in their hash
                if (g_independent) {
                    // Rebuild from authored points so raising the limit restores removed faces.
                    g_design = ShownDesign();
                    g_vol.Cancel(); g_volCurrent.Cancel(); g_volOn = false; g_volOrigWait = false;
                }
            }
        }
        g_cutSlope = std::clamp(SettingNum("cut slope", 2), 0.0, 20.0);     // run:rise; 0 = no side slope
        g_fillSlope = std::clamp(SettingNum("fill slope", 2), 0.0, 20.0);
        g_slopeReach = std::clamp(SettingNum("slope reach m", 15), 0.0, 100.0);
        {
            std::string cv = SettingStr("road curves"); for (auto& ch : cv) ch = (char)tolower((unsigned char)ch);
            g_curves = !(cv == "off" || cv == "no" || cv == "false" || cv == "0");
            g_curveSpacing = std::clamp(SettingNum("curve stick spacing", 5), 1.0, 100.0);
            g_curveR = std::clamp(SettingNum("curve radius", 15), 2.0, 1000.0);
            std::string bf = SettingStr("blades follow curves"); for (auto& ch : bf) ch = (char)tolower((unsigned char)ch);
            if (bf != g_followSetting) {
                g_followSetting = bf; g_contourEnabled = bf.empty() ? settings_spec::Values{}.bladesFollowCurves : (bf == "on" || bf == "yes" || bf == "true" || bf == "1");
                if (!g_contourEnabled && g_follow && StopContour()) Say("S&D off. Game Hold Grade has control.");
            }
            contour::limiter=contour::ParseLimiter(settings_spec::TrimLower(SettingStr("excavator limiter")));
            g_trackUnderBlade = settings_spec::TrackUnderBlade(SettingStr("track target"));
            contour::coverageWaitMs = uint64_t(1000 * std::clamp(SettingNum("coverage wait s", settings_spec::Values{}.coverageWaitS),
                contour::kMinCoverageWaitS, contour::kMaxCoverageWaitS));
            g_offPlaneTol = std::clamp(SettingNum("off plane tolerance m", settings_spec::Values{}.offPlaneToleranceM), 0.02, 2.0);
            contour::tolerance.store(float(g_offPlaneTol), std::memory_order_relaxed);
            contour::holdHandover = float(settings_spec::HandoverCm(SettingStr("hold grade handover cm")) / 100);
            contour::loaderCaptureCm = settings_spec::LoaderCaptureCm(SettingStr("loader capture cm"));
            g_bankPct = BankSettingPct("bank angle deg", "bank percent", 0);
            g_speed = std::clamp(SettingNum("design speed kmh", 0), 0.0, 200.0);
            g_eMax = BankSettingPct("bank max deg", "bank max percent", 8);
            g_gradeRadius = std::clamp(SettingNum("grade radius m", 30), 0.0, 200.0);
            g_gradeLength = std::clamp(SettingNum("grade length m", 6), 0.0, 30.0);
            { std::string bat = datadir::Trim(SettingStr("bank auto transition")); for (auto& ch : bat) ch = (char)tolower((unsigned char)ch);
              g_bankAutoTrans = !(bat == "off" || bat == "0" || bat == "false" || bat == "no"); }
            g_bankRunoff = std::clamp(SettingNum("bank runoff m", 20), 0.0, 500.0);
            g_bankTan = std::clamp(SettingNum("bank runoff on tangent", 1), 0.0, 1.0);
            const double roadWidth = SettingNum("road width m", 6);
            g_roadWidth = roadWidth >= settings_spec::kMinRoadWidthM ? std::min(roadWidth, settings_spec::kMaxRoadWidthM) : 6;
            if (g_independent) g_roadHalf = g_roadWidth * .5;
            MakeVehicle();
            g_grades = turn::MakeGrades(SettingNum("grade ok percent", 15), SettingNum("grade max percent", 25));
            const bool wasStandard = readout::standard;
            ReadUnits();
            ReadLanguage();
            if (wasStandard != readout::standard) {
                // Discard pending text in the old units, keeping the design and active tracking intact.
                g_typing = false;
                g_map.relativeInput[0] = g_map.selHeightInput[0] = 0;
                ++g_map.heightRevision;
                g_passDepth[0] = g_startOffset[0] = 0;
                if (g_map.importOpen) ScanImports(g_map.ImportSource());
            }
            {
                std::string wd = datadir::Trim(SettingStr("world depth")); for (auto& ch : wd) ch = (char)tolower((unsigned char)ch);
                if (wd != g_worldDepthSetting) {
                    g_worldDepthSetting = wd;
                    g_worldDepth = !(wd == "off" || wd == "no" || wd == "false" || wd == "0");
                }
            }
        }
        std::string src = SettingStr("stakeout from");
        for (auto& ch : src) ch = (char)tolower((unsigned char)ch);
        const bool fromSticks = src.find("stick") != std::string::npos || src.find("save") != std::string::npos;
        g_fromSticks = fromSticks;
        // live sticks need no save file: skip reading the whole game log every second
        std::string dp = g_independent ? std::string() : fromSticks ? (g_live ? g_designPath : CurrentSave()) : SettingStr("design file");
        while (!dp.empty() && (dp.back() == ' ' || dp.back() == '"')) dp.pop_back();
        while (!dp.empty() && (dp.front() == ' ' || dp.front() == '"')) dp.erase(0, 1);
        WIN32_FILE_ATTRIBUTE_DATA fa = {};
        bool exists = !dp.empty() && GetFileAttributesExW(W(dp).c_str(), GetFileExInfoStandard, &fa);
        if (g_independent || ZeroTrial()) { /* keep the active S&D design */ }
        else if (fromSticks && g_live) { /* the game's own sticks, read below every frame */ }
        else if (dp != g_designPath || (exists && CompareFileTime(&fa.ftLastWriteTime, &g_designTime) != 0) || g_e0 != g_designE0 || g_n0 != g_designN0) {
            g_designPath = dp; g_designTime = fa.ftLastWriteTime; g_designE0 = g_e0; g_designN0 = g_n0;
            if (dp.empty()) g_design = stake::Design();
            else {
                g_design = fromSticks ? stake::LoadSticks(dp) : stake::Load(dp, g_e0, g_n0);
                for (auto& ft : g_design.f)                  // design files: number the stakes in file order
                    for (size_t k = 0; k < ft.pts.size(); k++) if (!ft.pts[k].n) ft.pts[k].n = int(k + 1);
                if (g_design.error.empty()) Say("%s: %zu feature(s), %zu stake(s)", fromSticks ? "Sticks from the save" : "Design loaded", g_design.f.size(), g_design.Stakes());
                else Say("Design: %s", g_design.error.c_str());
            }
            if (g_stake >= g_design.Stakes()) g_stake = kNoStake;   // stale: none (none stays none)
        }
        g_worldSideSlopes = settings_spec::ValidateSetting("world side slopes", SettingStr("world side slopes")).normalizedValue != "off";
        g_minimapLines = settings_spec::ValidateSetting("minimap lines", SettingStr("minimap lines")).normalizedValue != "off";
        std::string c = SettingStr("hud corner");
        for (auto& ch : c) ch = (char)tolower((unsigned char)ch);
        g_corner = c.find("bottom") != std::string::npos ? (c.find("right") != std::string::npos ? 3 : 2)
                                                          : (c.find("right") != std::string::npos ? 1 : 0);
    }
    if (session::record) {
        static std::string lastSite, lastSave;
        static bool mapOpen = false;
        if (mapOpen != g_mapOpen) {
            mapOpen = g_mapOpen;
            evidence::Event("map", evidence::Object{}.Add("open", mapOpen).Add("edit", g_map.edit));
        }
        if (lastSite != g_atSite || lastSave != g_atSave) {
            g_diagnostics.Reset();
            recorder::debug.ResetContext();
            lastSite = g_atSite; lastSave = g_atSave;
            evidence::Event("save", evidence::Object{}.Add("site", lastSite).Add("save", lastSave));
        }
    }
    if (sync) coop::PollNetwork(now);
    coop::holdView = guest_edit::run.has_value() || (confirmedBakeColour >= 0 && !g_independent && ProjectBakeGuest() > 0);
    crewpoints::Poll(now);
    if (g_fromSticks && !ZeroTrial() && !g_independent) {                       // live sticks: what you see, as you change it
        bool was = g_live;
        const auto picked = independent::At(g_design, g_stake);
        const auto before = g_liveSig;
        g_live = LiveSticks(&g_design, &g_liveSig, sync);
        // A native pull or re-link can put an unrelated stake at the old index.
        if (was && g_live && before != g_liveSig && picked.Ok() && g_pickArea < 0)
            g_stake = independent::Index(g_design, picked);
        if (g_live && !was) { g_designPath = "the game (live)"; Say("Sticks: read live from the game, %zu stake(s)", g_design.Stakes()); }
        if (!g_live && was) { g_typing = false; g_designPath.clear(); g_liveSig = 0; g_nextSettings = 0; }   // back to the save file
        if (g_stake >= g_design.Stakes()) g_stake = kNoStake;   // stale: none (none stays none)
        if (g_live && g_pruneAt && GetTickCount64() >= g_pruneAt) { g_pruneAt = 0; PruneBends(bendkeys::kFuture, "save loaded"); }
    } else {
        if (g_live) { g_live = false; g_liveSig = 0; }
        if (g_independent && g_map.gameBake && g_mapOpen && g_fromSticks) {
            Area native[8]{};
            ReadLiveAreas(native, reinterpret_cast<uintptr_t>(_AddressOfReturnAddress()) + 8);
        }
    }
    if (confirmedBakeColour >= 0 && !g_independent && g_map.gameBake && !g_map.gameBake->nativeBake) {
        if (g_live) ConfirmNativeBake(g_map.gameBake->elementId, confirmedBakeColour);
        else {
            g_map.gameBake.reset();
            Say("Waiting for live game stakes.");
        }
    }
    if (!g_live) coop::Stop();
    if (g_live && !g_pruneAt && !coop::viewing) {
        static uint64_t stretchSig = 0; static size_t stretchCount = 0;
        uint64_t sig = g_liveSig;
        if (g_stretchesDirty || sig != stretchSig || stretchCount != g_stretches.size()) { g_stretchesDirty = false; stretchSig = sig; stretchCount = g_stretches.size(); if (stretches::MarkEdited(g_stretches, g_design) && !Guest()) SaveStretches(); }
    }
    ResolveNativePendingPick();
    {   // gamefn T0 / T1: the game's stick object, logged when found and again 2 s later (its tick must have risen)
        static uintptr_t logged = 0; static ULONGLONG at = 0; static int32_t tick0 = 0;
        if (g_areas && g_areas != logged) {
            gfn::Probe pr;
            if (gfn::Read(g_areas, &pr)) {
                ml->Log(MOD, "gamefn T0: tick %d gen %u (at tick %u) tool area %u height-mode %d/%u take %u net %u", pr.tick, pr.gen, pr.genTick,
                        pr.selArea, pr.heightArea, pr.heightId, pr.take, pr.net);
                ml->Log(MOD, "gamefn T0: ctx step %.4f [1..4] %g %g %g %g reach %g pick %g min gap %g crease %g; grid %g %g %g",
                        pr.ctx[0], pr.ctx[1], pr.ctx[2], pr.ctx[3], pr.ctx[4], pr.ctx[5], pr.ctx[6], pr.ctx[7], pr.ctx[8], pr.grid[0], pr.grid[1], pr.grid[2]);
                for (int a = 0; a < 8; a++)
                    ml->Log(MOD, "gamefn T1: area %d tris %zu nbrs %zu loop %zu road order %zu", a, pr.tris[a], pr.nbrs[a], pr.loop[a], pr.order[a]);
                tick0 = pr.tick; at = GetTickCount64();
            } else ml->Log(MOD, "gamefn T0: reads failed at the stick object");
            logged = g_areas;
        }
        if (at && GetTickCount64() - at > 2000) {
            gfn::Probe pr;
            if (gfn::Read(g_areas, &pr)) ml->Log(MOD, "gamefn T0: 2 s later tick %d (+%d), gen %u", pr.tick, pr.tick - tick0, pr.gen);
            at = 0;
        }
    }
    double p[3];
    bool have = ml->PlayerPos(site, p) != 0;
    float elev = 0; bool ground = have && DtGround(site, float(p[0]), float(p[2]), &elev);

    float hd = 0; bool hok = DtHeading(site, &hd), travel = false;
    static float lastTravel = 0; static bool lastTravelOk = false;
    if (!g_anchor) lastTravelOk = false; // never point along the previous site's last movement
    if (have) {
        if (!g_anchor) { g_anchorX = p[0]; g_anchorZ = p[2]; g_anchor = true; }
        double dx = p[0] - g_anchorX, dz = p[2] - g_anchorZ;
        if (dx * dx + dz * dz > 0.6 * 0.6) {         // moved: the direction of travel (0 = north = -z)
            lastTravel = float(std::fmod(std::atan2(dx, -dz) * 180.0 / 3.14159265358979 + 360.0, 360.0));
            lastTravelOk = true; g_anchorX = p[0]; g_anchorZ = p[2];
        }
    }
    if (!hok && lastTravelOk) { hd = lastTravel; hok = true; travel = true; }

    AcquireSRWLockShared(&g_lk);
    bool on = g_hud.on;
    SlipMode mode = g_hud.mode;
    auto minimapZoom = g_hud.minimapZoom;
    ReleaseSRWLockShared(&g_lk);
    {
        const bool up = ShortcutPressed("radius up"), down = ShortcutPressed("radius down");
        if (up && g_radiusIdx < 4) g_radiusIdx++;
        if (down && g_radiusIdx > 0) g_radiusIdx--;
        if (up || down) {
            Say("Original ground covers the whole map; this size (%.4g %s round you) is only used when the game gives no map size and there is no design", readout::Length(kRadii[g_radiusIdx]), readout::Unit());
        }
    }
    // the loader lets a Ctrl+ key fire with Shift held too: Ctrl+Shift+ belongs to the editing keys
    const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    if (!g_egLoaded) LoadEg();
    // Ctrl+F4 does three things: capture, re-take (pressed twice) and stop (while one runs). A press within 0.8 s of
    // starting or stopping is ignored, so a hurried double or triple tap never re-takes and then stops, or stops
    // and then arms a re-take.
    static ULONGLONG s_egQuiet = 0;
    if ((g_mapWantAreaSurvey || ShortcutPressed("area survey", false, shift)) && GetTickCount64() >= s_egQuiet) {
        g_mapWantAreaSurvey = false;
        DtMap m{};
        if (g_egOn) {
            g_eg.Cancel(); g_egOn = false; LoadEg(); g_egAuto = true; g_egArm = 0; s_egQuiet = GetTickCount64() + 800;
            Say("%s", EgStopNote());
        }
        else if (DtMapRect(site, &m) && EgCoversMap(m)) {   // there is one: re-take only when pressed twice
            if (GetTickCount64() < g_egArm) { g_egArm = 0; s_egQuiet = GetTickCount64() + 800; StartEg(site, have, p[0], p[2], true); }
            else {
                g_egArm = GetTickCount64() + 4000;
                Say("Original ground is already captured%s%s. Repeat within 4 s to retake from current ground. Shortcut: %s",
                    g_egDate.empty() ? "" : " on ", g_egDate.c_str(), KeyOr("area survey", "unbound").c_str());
            }
        } else StartEg(site, have, p[0], p[2]);
    }
    // first load of a site (once its name is known): capture the whole map in the background if not yet captured;
    // never replaces readings already taken
    if (g_egLoaded && !g_egLoading && !g_egAuto && !g_egOn && GetTickCount64() > g_siteSince + 5000 &&
        g_egFile.find("\\site_original_ground.dteg") == std::string::npos) {
        DtMap m{};
        if (DtMapRect(site, &m)) {
            g_egAuto = true;
            if (!EgCoversMap(m)) StartEg(site, have, p[0], p[2], false, true);
        }
    }
    StepEg(site);

    // stakeout: pick a stake, then distance / bearing to it and the design under you
    const auto previousGeometry = g_geomRev;
    RefreshGeometry();
    KeepPassPlan();
    const char* bakeWarning = RoadBakeWarning();
    if (sync) sync->Ready();
#ifdef SURVEY_CREW_LAB
    // Capture this geometry before EditKeys, StepImport or StepClearAll can
    // finish a batch and make partially observed stakes look complete.
    if (sync && crewlab::open) crewlab::Advance(true, false, now);
#endif
    RefreshSyncQuantities();
    if (g_pass.Current() && !g_pass.scan.done && !g_pass.scan.failed) {
        auto& scan = g_pass.scan;
        scan.Advance(*g_pass.source, [site](float x,float z,float* y) { return DtGround(site,x,z,y); });
        if (scan.done && !g_pass.plan.Start(g_pass.plan.depth,scan.maxCut)) scan.failed = true;
        if (scan.failed) Say("Passes: could not measure all of %s. Check its ground and joins, then rescan.",
            mapview::SlotName(&g_design,scan.failedArea).c_str());
        else if (scan.done) Say("%s: %d passes, start %+.2f %s above grade",g_pass.name.c_str(),
            g_pass.plan.Last()+1,readout::Length(g_pass.plan.Offset()),readout::Unit());
    }
    auto staleSlope=[](const trial::Run::Slope& s) {
        return s.grid && (s.settings!=SlopeSettings() || s.revision!=g_egRev ||
                          s.shared!=coop::QuantityKey() || !SlopeGround());
    };
    if (g_follow && g_trial && (staleSlope(g_trial->slope) || staleSlope(g_trial->adjacent))) {
        StopContour();
        Say("S&D surface settings changed. Re-engage tracking when ready.");
    } else if (g_independent && g_follow && previousGeometry != g_geomRev &&
        (SoloSession() || !g_trial || TrackingElement() != g_trackingElement ||
         (g_trial->chain ? !SameTrackingChain(*g_trial) :
          SurfaceSource(g_trial->Area()) != g_trackingSource && !SameStakeSurface(*g_trial)))) {
        StopContour();
        Say("S&D surface settings changed. Re-engage tracking when ready.");
    } else if (StakesArmed() && g_live && previousGeometry != g_geomRev && TrackingElement()==g_trackingElement && !SameStakeSurface(*g_trial)) {
        StopContour();
        Say("S&D off. The tracked stakes changed. Check them, then start tracking again.");
    }
    CheckSeat(site);
    SyncTrackingRoad();
    if (auto s = contour::active.load(); s && s->stopped != contour::Stop::None) {
        const auto reason = s->stopped.load();
        const char* stop =
                reason == contour::Stop::Settled ? "height reached" : reason == contour::Stop::Guard ? "loader guard" :
                reason == contour::Stop::Refused ? "hold refused" :
                reason == contour::Stop::Pause ? "pause" : reason == contour::Stop::Target ? "target" :
                reason == contour::Stop::Native ? "native" : reason == contour::Stop::Manual ? "manual" :
                reason == contour::Stop::Timeout ? "timeout" : reason == contour::Stop::GraceExpired ? "coverage expired" :
                reason == contour::Stop::Coverage ? "tip" :
                reason == contour::Stop::Centre ? "centre" : reason == contour::Stop::Pose ? "pose" : "seat";
        if (recorder::debug.Enabled()) {
            evidence::Object report;
            report.Add("reason",stop).Add("driver",contour::DriverName(s->driver)).Add("updates",s->updates.load());
            if (s->driver == contour::Driver::Dozer)
                report.Add("lift_input",s->inputLift.load()).Add("tilt_input",s->inputTilt.load());
            if (s->driver == contour::Driver::Excavator) report.Add("boom_input",s->inputLift.load());
            if (s->driver == contour::Driver::Loader) loader_height::Record(report,*s);
            recorder::debug.Write("debug_tracking_stop",report);
            if (reason == contour::Stop::Timeout || reason == contour::Stop::GraceExpired ||
                reason == contour::Stop::Coverage || reason == contour::Stop::Centre || reason == contour::Stop::Pose)
                recorder::debug.Mark(GetTickCount64(), "debug_alert", stop);
        }
        ml->Log(MOD,"S&D controls stopped: reason=%s updates=%llu tipMisses=%u recovered=%u driver=%s", stop,
                (unsigned long long)s->updates.load(),s->tipMisses.load(),s->recovered.load(),
                contour::DriverName(s->driver));
        if (reason==contour::Stop::Manual && s->driver==contour::Driver::Dozer)
            ml->Log(MOD,"S&D manual override: lift=%.4f tilt=%.4f float=%d",
                    s->inputLift.load(),s->inputTilt.load(),s->floatState.load());
        if ((reason==contour::Stop::Coverage || reason==contour::Stop::Centre || reason==contour::Stop::GraceExpired) && s->run && g_machine) {
            trial::Edge edge{};
            if (trial::Pose(g_machine,&edge))
                ml->Log(MOD,"S&D stopped at: %s",trial::Explain(*s->run,edge).c_str());
        }
        const bool kept = StopContour();
        if (reason==contour::Stop::Guard) {
            const auto fault=s->loader.follow.fault.load();
            if (fault==loader_follow::Fault::Travel) Say("Loader follow off. Edge speed exceeded 2 m/s.");
            else Say("Loader test off. Check %s.",loader_follow::Reason(fault));
        } else Say(kept ? "S&D off. Game Hold Grade has control." :
            reason == contour::Stop::Refused ? "S&D off. The game would not start Hold Grade on this tool." :
            reason == contour::Stop::Settled ? "Loader test off. Bucket reached the height band." :
            reason == contour::Stop::Coverage && s->driver==contour::Driver::Loader ?
                "Loader test off. Keep the whole bucket on the same surface." :
            reason == contour::Stop::Manual && s->driver==contour::Driver::Loader ? "Loader test off. Manual control." :
            reason == contour::Stop::Native ? "S&D off. Game Hold Grade has control." :
            reason == contour::Stop::Pause ? "S&D off. Tracking released on pause." :
            reason == contour::Stop::Target ? "S&D off. Tracking target changed." :
            reason == contour::Stop::Manual ? "S&D off. Manual blade control." :
            reason == contour::Stop::Timeout ? "S&D off. No machine updates." :
            reason == contour::Stop::GraceExpired ? "S&D off. Coverage did not return in time." :
            reason == contour::Stop::Coverage ? "S&D off. Blade needs one continuous surface." :
            reason == contour::Stop::Centre ? "S&D off. Blade centre outside the design." :
            reason == contour::Stop::Pose ? "S&D off. Check tool position and attachment." : "S&D off. Seat or session changed.");
    }
    ReportHeldBlade();
    g_nativeSticks = gfn::GradeSticks(g_live && g_areas ? gfn::SiteFor(g_areas) : site, g_logSticks);
    const bool nativeInput = g_nativeSticks && !g_mapOpen;
    const bool typingBefore = g_typing;
    TypeKeys(nativeInput || CapturingBinding());
    // the frame that ends typing types nothing else either; nor while an ImGui text box (the settings) has the keyboard
    const bool textInput = g_typing || typingBefore || ImGuiWantsText();
    const bool editingBlocked = nativeInput || textInput || vehicle_wizard::ui.open;
    size_t ns = g_design.Stakes();
    if (ns) {
        // next / previous stay in the selected colour, by the shown number (1 of 4 ... 4 of 4, then 1 of 4): a road's
        // runs along the road, a pad's is the game's placing order;
        // the next colour key moves to another colour
        const bool ctrlNav = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool nxt = ShortcutPressed("next stake", ctrlNav, shift) && !editingBlocked;   // Ctrl+Num9: curve bank up
        const bool prv = ShortcutPressed("previous stake", ctrlNav, shift) && !editingBlocked;   // Ctrl+Num7: loop road
        if (nxt || prv) {
            size_t fi, pi, start = 0;
            if (g_design.At(g_stake, &fi, &pi)) {
                for (size_t k = 0; k < fi; k++) start += g_design.f[k].pts.size();
                const auto& pts = g_design.f[fi].pts; const size_t m = pts.size();
                auto num = [&](size_t i) { return pts[i].n ? size_t(pts[i].n) : i + 1; };   // 1..m
                size_t want = (num(pi) - 1 + (nxt ? 1 : m - 1)) % m + 1;
                for (size_t i = 0; i < m; i++) if (num(i) == want) { g_stake = start + i; break; }
            } else g_stake = 0;                                // none selected: start at the first stake
        }
        if (ShortcutPressed("next colour", ctrlNav, shift) && !editingBlocked) {   // Ctrl+Num1: loop stick later          // the first stake of the next feature (GreenPad, BlackRoad...)
            size_t fi = 0, pi = 0, start = 0;
            if (g_design.At(g_stake, &fi, &pi)) fi = (fi + 1) % g_design.f.size();
            else fi = 0;                                       // none selected: the first colour
            for (size_t k = 0; k < fi; k++) start += g_design.f[k].pts.size();
            g_stake = start;
        }
        if (ShortcutPressed("nearest stake", ctrlNav, shift) && have && !editingBlocked)   // Ctrl+Num3: curve bank down
            g_stake = selection::Nearest(g_design, p[0], p[2], g_stake, g_independent ? g_map.mapHide : slots::Mask{});
    }
    HandleClearSelectionKey(shift, editingBlocked);

    HandleSlipKeys(shift, textInput, on, mode);
    HandleMinimapKeys(shift, textInput, on, minimapZoom);
    // also with no sticks: undo puts back a Clear All or the last stick deleted
    EditKeys(have, p, 0, shift, editingBlocked);   // always drain presses, including while the game owns the tool
    AddPointKey(site, shift, editingBlocked);
    if (ShortcutPressed("export design", false, shift) && !editingBlocked) ExportDesign();
    if (ShortcutPressed("import design", false, shift) && !editingBlocked && !MapInView()) ImportKey();
    if (g_independent) ns = g_design.Stakes();
    else { StepImport(); StepClearAll(); }
    if (ShortcutPressed("show map", false, shift) && !textInput) { g_mapOpen = !g_mapOpen; if (g_mapOpen) g_map.follow = true; }
    if (g_contourEnabled && (g_independent ? SeatSession() : TrackStakes())) vehicle_wizard::WarnKeyClash();
    if (ShortcutPressed("follow curves", false, shift) && !editingBlocked) ToggleFollow();
    HandleLimiterKeys(shift, editingBlocked);
    HandleVolumesKey(shift, textInput, ns != 0);
    StepVolumes(site);

    struct ExLock { ExLock() { AcquireSRWLockExclusive(&g_lk); } ~ExLock() { ReleaseSRWLockExclusive(&g_lk); } } lock;   // released on any unwind (/EHa)
    g_hud.mode = mode;
    g_hud.minimapZoom = minimapZoom;
    g_hud.on = on; g_hud.have = have; g_hud.ground = ground;
    snprintf(g_hud.bakeWarning, sizeof g_hud.bakeWarning, "%s", bakeWarning);
    if (have) { g_hud.x = p[0]; g_hud.y = p[1]; g_hud.z = p[2]; }
    g_hud.elev = elev; g_hud.headingOk = hok; g_hud.heading = hd; g_hud.headingTravel = travel;
    g_hud.radiusIdx = g_radiusIdx; g_hud.spacing = g_spacing;
    g_hud.e0 = g_e0; g_hud.n0 = g_n0; g_hud.corner = g_corner;
    g_hud.design = ns > 0; g_hud.stakes = ns; g_hud.features = g_design.f.size();
    g_hud.mostInFeature = 0; for (auto& ft : g_design.f) g_hud.mostInFeature = std::max(g_hud.mostInFeature, ft.pts.size()); g_hud.stakeIdx = g_stake;
    snprintf(g_hud.designErr, sizeof g_hud.designErr, "%s", g_design.error.c_str());
    {
        const char* b = strrchr(g_designPath.c_str(), '\\');
        snprintf(g_hud.designName, sizeof g_hud.designName, "%s", b ? b + 1 : g_designPath.c_str());
    }
    size_t sfi = 0, spi = 0;
    g_hud.stakeSel = ns && g_design.At(g_stake, &sfi, &spi);
    if (!g_hud.stakeSel) { g_hud.stakeIdx = kNoStake; g_hud.stakeName[0] = 0; g_hud.dist = g_hud.bearing = 0; }
    else {
        const size_t fi = sfi, pi = spi;
        const auto& ft = g_design.f[fi]; const auto& q = ft.pts[pi];
        snprintf(g_hud.stakeName, sizeof g_hud.stakeName, "%s %zu/%zu", ft.name.c_str(), q.n ? size_t(q.n) : pi + 1, ft.pts.size());
        { char id[24]; snprintf(id, sizeof id, "  ID %u", q.id); strncat_s(g_hud.stakeName, id, _TRUNCATE); }
        g_hud.sx = q.x; g_hud.sz = q.z; g_hud.sy = q.y;
        if (have) {
            double dx = q.x - p[0], dz = q.z - p[2];
            g_hud.dist = std::hypot(dx, dz);
            g_hud.bearing = std::fmod(std::atan2(dx, -dz) * 180.0 / 3.14159265358979 + 360.0, 360.0);
        }
    }
    g_hud.hereTrimmed=false;
    if (ns && have) {                                             // the design under you: with or without a stake selected
        {
            double dy; std::string on;
            g_hud.here = proj::Elevation(g_proj, p[0], p[2], g_roadHalf, &dy, &on);   // the proposed surface (curves, banks)
            if (!g_hud.here && g_live && g_padMaxEdge>0)
                g_hud.hereTrimmed=std::any_of(g_design.f.begin(),g_design.f.end(),[&](const auto& f) {
                    return stake::OnTrimmedFace(f,p[0],p[2]);
                });
            // the game's own height of the feature you stand on (the one HERE uses), to compare the two
            float gh = 0; int onArea = -1;
            for (auto& f2 : g_design.f) if (g_hud.here && f2.name == on) onArea = f2.area;
            g_hud.gameH = g_live && onArea >= 0 && gfn::Height(g_areas, onArea, p[0], p[2], &gh);
            g_hud.gameHv = gh; snprintf(g_hud.gameHOn, sizeof g_hud.gameHOn, "%s", on.c_str());
            g_hud.hereDesign = dy; snprintf(g_hud.hereOn, sizeof g_hud.hereOn, "%s", on.c_str());
        }
    }
    g_hud.bend = false; g_hud.bendNote[0] = 0; g_hud.bendBank[0] = 0; g_hud.bendBankNote[0] = 0; g_hud.bendBankWarn[0] = 0; g_hud.bankHere = false;
    if (ns) {                                                     // the selected stake as a bend of its road
        size_t fi = 0, pi = 0; const bool okAt = g_design.At(g_stake, &fi, &pi);
        if (okAt) for (auto& a : g_align) {
            if (a.feature != fi) continue;
            if (!a.warn.empty()) snprintf(g_hud.bendNote, sizeof g_hud.bendNote, "%s", a.warn.front().c_str());
            const auto& q = g_design.f[fi].pts[pi];
            for (auto& b : a.bends) {
                if (b.n != q.n || b.st == align::Straight) continue;
                g_hud.bend = true; g_hud.bendState = b.st;
                if (b.st == align::Ok || b.st == align::Reduced) {
                    snprintf(g_hud.bendA, sizeof g_hud.bendA, "%.1f\xC2\xB0  R %.1f", b.delta * 180 / align::kPi, readout::Length(b.R));
                    snprintf(g_hud.bendB, sizeof g_hud.bendB, "T %.1f  L %.1f", readout::Length(b.T), readout::Length(b.L));
                    int how = kBankDefault;
                    const double e = BendBank(a.area, fi, q, b.R, &how);
                    const char* hw = how == kBankSet ? "set" : how == kBankAuto ? "auto" : "default";
                    if (e > 0) {
                        snprintf(g_hud.bendBank, sizeof g_hud.bendBank, "%.1f%s %s", readout::Slope(e), readout::SlopeUnit(), hw);
                        const auto sides = BendWidth(fi, q);
                        const double outside = b.turn > 0 ? sides.Right() : sides.Left();
                        snprintf(g_hud.bendBankNote, sizeof g_hud.bendBankNote, "outside +%.1f %s at %.4g %s", readout::Small(e * outside), readout::SmallUnit(), readout::Length(sides.total), readout::Unit());
                    } else snprintf(g_hud.bendBank, sizeof g_hud.bendBank, "%s %s", g_design.f[fi].crown > 0 ? "crown" : "level", hw);
                    const double rmin = bank::RMin(g_speed, g_eMax);
                    if (g_speed > 0 && b.R < rmin - 1e-6)
                        snprintf(g_hud.bendBankWarn, sizeof g_hud.bendBankWarn, "R below min for %.4g %s (R min %.0f %s)", readout::Speed(g_speed), readout::SpeedUnit(), std::ceil(readout::Length(rmin)), readout::Unit());
                } else { snprintf(g_hud.bendA, sizeof g_hud.bendA, "%.1f\xC2\xB0", b.delta * 180 / align::kPi); snprintf(g_hud.bendB, sizeof g_hud.bendB, "no curve"); }
                if (!b.note.empty()) snprintf(g_hud.bendNote, sizeof g_hud.bendNote, "%s", b.note.c_str());
            }
        }
    }
    if (have) {                                                   // where you stand on a banked road: its cross-slope
        double bd = g_independent ? 1e300 : g_roadHalf;
        for (auto& bs : g_bank) {
            bank::Where w;
            if (!(bs.Banked() || bs.Ridge() || !bs.falls.empty()) || !bank::Locate(bs, p[0], p[2], &w) || w.d > bd || w.s < -0.5 || w.s > bs.total + 0.5) continue;
            if (g_independent && w.d > bank::HalfAt(bs,w.s,ElementWidth(bs.area),w.off)) continue;
            double full = 0; const double banked = bank::Cross(bs, w.s, &full), q = bank::LanesAt(bs, w.s).On(w.off);
            bd = w.d; g_hud.bankHere = true; g_hud.bankQ = std::fabs(q) * 100; g_hud.bankShare = full > 0 ? std::fabs(banked) / full : 0;
            const double hx = q > 0 ? -w.tz : w.tz, hz = q > 0 ? w.tx : -w.tx;   // toward the high side (left of travel when q > 0)
            g_hud.bankUp = std::fmod(std::atan2(hx, -hz) * 180.0 / 3.14159265358979 + 360.0, 360.0);
        }
    }
    g_hud.typing = g_typing; snprintf(g_hud.typed, sizeof g_hud.typed, "%s", g_typed.c_str());
    g_hud.job = g_egOn; g_hud.egProg = g_eg.Progress(); g_hud.egLoading = g_egLoading;
    { const eg::Grid& gr = g_eg.Result(); const bool any = !g_egOn && gr.Valid() && !gr.Empty();
      snprintf(g_hud.egDate, sizeof g_hud.egDate, "%s", g_egDate.c_str());
      // the share of cells captured scans the whole grid: once per grid (a capture or a load ends with the job off,
      // or swaps the grid), not every frame
      static const float* s_y = nullptr; static size_t s_n = 0; static unsigned s_rev = ~0u; static bool s_any = false; static float s_cover = -1.f;
      if (any && (!s_any || s_rev != g_egRev || s_y != gr.y.data() || s_n != gr.y.size())) { s_cover = float(gr.Coverage()); s_rev = g_egRev; s_y = gr.y.data(); s_n = gr.y.size(); }
      s_any = any;
      g_hud.egCover = any ? s_cover : -1.f; g_hud.egW = any ? float(gr.Bounds().Width()) : 0; g_hud.egD = any ? float(gr.Bounds().Depth()) : 0; }
    if (g_stake != kNoStake && !strcmp(g_hud.msg, "No stake selected")) g_hud.msgUntil = 0;   // a stake got selected since: the note is stale
    g_hud.vol = !g_volOn ? 0 : (g_vol.Running() || g_volCurrent.Running() || g_volOrigWait) ? 1 : 2; g_hud.volProg = g_vol.Progress(); g_hud.volFeatOn = false;
    if (g_volOn) {
        const auto& r = g_vol.Result();
        g_hud.volStale = g_hud.vol == 2 && DesignSig() != g_volSig;
        g_hud.cut = r.total.cut; g_hud.fill = r.total.fill; g_hud.volMissing = r.total.missing;
        size_t fi, pi;
        if (ns && g_design.At(g_stake, &fi, &pi) && fi < r.f.size() && r.f.size() > 1) {
            g_hud.volFeatOn = true; snprintf(g_hud.volFeat, sizeof g_hud.volFeat, "%s", r.f[fi].name.c_str());
            g_hud.fcut = r.f[fi].cut; g_hud.ffill = r.f[fi].fill;
        }
    }
}

// Wrap slip notes at word boundaries using the width of the active font.
static void SlipNote(const char* text, ImFont* face = paper::fLabel) {
    auto caption = l10n::Caption(text, face);
    text = caption.text;
    paper::Font f(caption.font, paper::kSmall);
    ImGui::PushStyleColor(ImGuiCol_Text, paper::kMuted);
    for (const auto& line : testguide::BreakFit(text, ImGui::GetContentRegionAvail().x,
            [](const std::string& t) { return ImGui::CalcTextSize(t.c_str()).x; }))
        ImGui::TextUnformatted(line.c_str());
    ImGui::PopStyleColor();
}
static void SlipNote(const l10n::Line& line) {
    SlipNote(line.text.c_str(), line.font);
}
static void SlipNote(l10n::Message msg) {
    const auto note = l10n::Resolve(msg, paper::fLabel);
    SlipNote(note.text, note.font);
}

static l10n::Line SlipKeyHint(const std::string& map, const std::string& keys) {
    return l10n::Compose(paper::fLabel, [&](l10n::Sentence& t) {
        return t(l10n::SlipMapKeys, {map.empty() ? t(l10n::SlipUnbound) : map,
                                     keys.empty() ? t(l10n::SlipUnbound) : keys});
    });
}

// The map and evidence still use the English status and bank strings.
// Preserve the original measurements and show unknown messages verbatim.
static l10n::Line SlipProjectText(std::string_view status) {
    using namespace l10n;
    for (auto msg : {SlipSaved, SlipNewProject, SlipUnlinked, SlipDraft})
        if (status == msg.text[0]) return Format(msg, paper::fMonoBold);
    return {std::string(status), paper::fMonoBold};
}

using mapview::SlipBankText;
using mapview::SlipBankDetail;
// ------------------------------------------------------------------ frame: the slip
static void Row(ImDrawList* dl, const char* label, const char* value, ImU32 col = paper::kInk,
                ImFont* labelFace = paper::fBold, ImFont* valueFace = paper::fMonoBold, float rowHeight = 22) {
    using namespace paper;
    ImVec2 p = ImGui::GetCursorScreenPos(); float full = ImGui::GetContentRegionAvail().x, rh = std::floor(rowHeight * S());
    auto caption = l10n::Caption(label, labelFace);
    label = caption.text;
    labelFace = caption.font;
    ImVec2 ls, vs;
    { Font f(labelFace, kCaps); ls = ImGui::CalcTextSize(label); dl->AddText(ImVec2(p.x, p.y + std::floor((rh - ls.y) * 0.5f)), kMuted, label); }
    Font fv(valueFace, kMono * 1.1f); vs = ImGui::CalcTextSize(value);
    if (ls.x + vs.x + 12 * S() > full) {   // too long for one line (e.g. "Green pad" + "cut 147  fill 5978 m3"): value on its own line
        const auto lines = testguide::BreakFit(value, full, [](const std::string& t) { return ImGui::CalcTextSize(t.c_str()).x; });
        float y = p.y + rh + std::floor((rh - vs.y) * 0.5f);
        for (const auto& line : lines) {
            const float width = ImGui::CalcTextSize(line.c_str()).x;
            dl->AddText(ImVec2(p.x + std::max(0.0f, full - width), y), col, line.c_str()); y += rh;
        }
        ImGui::Dummy(ImVec2(full, (1 + lines.size()) * rh)); return;
    }
    dl->AddText(ImVec2(p.x + full - vs.x, p.y + std::floor((rh - vs.y) * 0.5f)), col, value);
    Leader(dl, p.x + ls.x + 6 * S(), p.x + full - vs.x - 6 * S(), p.y + rh * 0.62f);
    ImGui::Dummy(ImVec2(full, rh));
}

// Only the caption is translated. Numeric readouts and point names retain their original face.
static void Row(ImDrawList* dl, l10n::Message msg, const char* value, ImU32 col = paper::kInk,
                ImFont* valueFace = paper::fMonoBold) {
    const auto label = l10n::Resolve(msg, paper::fBold);
    Row(dl, label.text, value, col, label.font, valueFace);
}

static void Row(ImDrawList* dl, l10n::Message msg, const l10n::Line& value, ImU32 col = paper::kInk) {
    Row(dl, msg, value.text.c_str(), col, value.font);
}

static l10n::Line SlipVolumePair(double cut, double fill) {
    return l10n::Format(l10n::QtySlipPair, paper::fMonoBold,
        {mapview::PreviewNumber(VolU(cut), "%.1f"), mapview::PreviewNumber(VolU(fill), "%.1f"), VolUnit()});
}

static l10n::Line SlipVolumeNet(double m3) {
    using namespace l10n;
    const double net = VolU(m3);
    const auto amount = mapview::PreviewNumber(std::fabs(net), "%.1f");
    if (std::fabs(net) < 0.05) return {amount + " " + VolUnit(), paper::fMonoBold};
    return Compose(paper::fMonoBold, [&](Sentence& t) {
        return t(QtyNetValue, {amount, VolUnit(), t(net > 0 ? QtySpare : QtyShort)});
    });
}

static void SlipVolumeError(const std::string& error) {
    if (error == l10n::QtyGridTooLarge.text[0]) SlipNote(l10n::QtyGridTooLarge);
    else if (!error.empty()) SlipNote(error.c_str());
}

static void DrawSlipVolumes(ImDrawList* dl, const Hud& h) {
    if (!g_volOn) return;
    using namespace paper;
    Rule();
    { const auto title = l10n::Resolve(l10n::QtyEarthwork, fBlack);
      Font f(title.font, kCaps); ImGui::TextUnformatted(title.text); }

    const auto& original = g_vol.Result();
    const auto& remaining = g_volCurrent.Result();
    const auto& o = original.total;
    const auto& c = remaining.total;
    const bool hasOriginal = g_vol.Done() && (o.cells > o.missing || o.slopeArea > 0);
    const bool hasRemaining = g_volCurrent.Done() && (c.cells > c.missing || c.slopeArea > 0);
    const ImU32 fillColour = IM_COL32(40, 80, 160, 255);
    char value[96];
    auto amount = [&](l10n::Message label, double m3, ImU32 colour) {
        snprintf(value, sizeof value, "%.1f %s", VolU(m3), VolUnit());
        Row(dl, label, value, colour);
    };
    const bool working = g_volOrigWait || g_vol.Running() || g_volCurrent.Running();
    if (g_volOrigWait) SlipNote(l10n::QtyWaitOriginal);
    else if (working) {
        const float progress = std::min(g_vol.Running() ? g_vol.Progress() : 1.f,
                                        g_volCurrent.Running() ? g_volCurrent.Progress() : 1.f);
        snprintf(value, sizeof value, "%.0f %%", progress * 100);
        // Gauge uses a fixed label font. Draw its caption separately so fallback faces work.
        Gauge("", progress, value, Col(kRed, 0.75f), 110);
        const auto label = l10n::Resolve(l10n::QtyMeasureLabel, fLabel);
        Font f(label.font, kLabel * 0.95f);
        ImVec2 p = ImGui::GetItemRectMin();
        p.y += std::floor((ImGui::GetItemRectSize().y - ImGui::CalcTextSize(label.text).y) * 0.5f);
        dl->AddText(p, kInk, label.text);
    }

    if (hasOriginal && (g_volDetail || !hasRemaining)) {
        amount(l10n::QtyOriginalCut, o.cut, kRed);
        amount(l10n::QtyOriginalFill, o.fill, fillColour);
        if (g_volDetail) {
            Row(dl, l10n::QtyOriginalNet, SlipVolumeNet(o.Net()));
            if (h.volFeatOn && !h.volStale) {
                const auto pair = SlipVolumePair(h.fcut, h.ffill);
                Row(dl, h.volFeat, pair.text.c_str(), kInk, fBold, pair.font);
            }
        }
    }
    if (hasRemaining) {
        if (g_volDetail) Row(dl, l10n::QtyRemaining, SlipVolumePair(c.cut, c.fill));
        else {
            amount(l10n::QtyCutLeft, c.cut, kRed);
            amount(l10n::QtyFillLeft, c.fill, fillColour);
        }
        if (c.cells > c.missing) {
            snprintf(value, sizeof value, "%.1f %%", c.Completion());
            Row(dl, l10n::QtyComplete, value);
        }
    }

    SlipVolumeError(original.error);
    if (remaining.error != original.error) SlipVolumeError(remaining.error);
    if (!working && !hasOriginal && !hasRemaining && original.error.empty() && remaining.error.empty())
        SlipNote(l10n::QtyNoReadings);
    mapview::VolumeCoverageNotes(mapview::ReadVolumeCoverage(g_vol), mapview::ReadVolumeCoverage(g_volCurrent),
                                  g_volParams.maxReach, g_volDetail, [](const l10n::Line& line) { SlipNote(line); });
    if (h.volStale) SlipNote(l10n::QtySlipStale);
}

// Green only while the selected S&D surface is actively driving the blade.
static void FollowBox(ImDrawList* dl) {
    using namespace paper;
    if (g_followState == kFollowOff) return;
    const bool on = g_followState == kFollowOn, holding = on && contour::Following(GetTickCount64());
    const ImU32 c = holding ? IM_COL32(40, 120, 50, 255) : IM_COL32(190, 90, 20, 255);
    char head[48], sub[96];
    snprintf(head, sizeof head, "%s", holding ? "FOLLOWING CURVES" : on ? "SURFACE READY" : "CURVES: NOT IN EFFECT");
    switch (g_followState) {
    case kFollowOn: {
        const auto s = contour::active.load();
        const double remaining=s ? s->GraceSeconds() : 0;
        if (remaining>0) {
            snprintf(head,sizeof head,"COVERAGE WAIT  %.1f s",std::ceil(remaining*10)/10);
            const auto& run=*s->run;
            snprintf(sub,sizeof sub,"Return the blade to the same stretch of %s. Blade control is idle.",
                g_independent && TrackedFeature(run)<g_design.f.size() ? g_design.f[TrackedFeature(run)].Code().c_str() : "the test road");
        } else if (s && s->excavator) {
            snprintf(head, sizeof head, "BUCKET %s",s->Status());
            snprintf(sub, sizeof sub, "%s",s->bucket==contour::Bucket::Outside ? "Return both tips to the design" :
                s->mode==contour::Mode::Limit && contour::limiter==contour::Limiter::Off ? "Move the tool manually" :
                s->mode==contour::Mode::Limit ? "Automatic braking near grade" :
                s->bucket==contour::Bucket::Tracking ? "Lowest cutting point follows grade" :
                "Release boom near grade to follow");
        } else if (s && s->mode == contour::Mode::Guidance) {
            snprintf(head, sizeof head, "GUIDANCE ONLY");
            snprintf(sub, sizeof sub, "Move the tool manually");
        } else snprintf(sub, sizeof sub, "%s", !holding ? "Waiting for machine updates" :
            s && s->checks.lowestPoint ? "Lowest point of the lip follows grade" :
            s && s->mode == contour::Mode::Elevation ? "Tracking elevation only" :
            s && s->run->directPad ? "Tracking selected S&D pad" : "Tracking selected S&D road");
        break;
    }
    case kFollowNoLive: snprintf(sub, sizeof sub, "needs stakeout from = sticks"); break;
    case kFollowNoBuild: snprintf(sub, sizeof sub, "not on this game build (see log)"); break;
    default: snprintf(sub, sizeof sub, "no road has a bend yet: game's straight lines"); break;
    }
    const float k = S(), full = ImGui::GetContentRegionAvail().x, pad = 7 * k;
    ImVec2 hs, ss;
    { Font f(fBlack, kCaps); hs = ImGui::CalcTextSize(head); }
    const float wrap = std::max(full - 2 * pad, 40 * k);   // the reason wraps inside the box instead of running past it
    std::vector<std::string> lines;
    { Font f(fBold, kSmall); lines = testguide::BreakFit(sub, wrap, [](const std::string& t) { return ImGui::CalcTextSize(t.c_str()).x; });
      ss = ImVec2(0, ImGui::GetTextLineHeight() * lines.size()); }
    ImVec2 p = ImGui::GetCursorScreenPos(); p.y += 3 * k;
    const ImVec2 b(p.x + full, p.y + pad * 2 + hs.y + 2 * k + ss.y);
    dl->AddRectFilled(p, b, Col(c, holding ? 0.22f : 0.12f));
    Frame(dl, p, b, Px(2.0f), c);
    const float dot = 4.5f * k, dx = p.x + pad + dot, dy = p.y + pad + hs.y * 0.5f;   // a lamp: lit while holding
    if (holding || !on) dl->AddCircleFilled(ImVec2(dx, dy), dot, c); else dl->AddCircle(ImVec2(dx, dy), dot, c, 0, Px(1.5f));
    { Font f(fBlack, kCaps); dl->AddText(ImVec2(dx + dot + 6 * k, p.y + pad), c, head); }
    { Font f(fBold, kSmall); float y = p.y + pad + hs.y + 2 * k;
      for (const auto& line : lines) { dl->AddText(ImVec2(p.x + pad, y), kInk, line.c_str()); y += ImGui::GetTextLineHeight(); } }
    ImGui::Dummy(ImVec2(full, b.y - ImGui::GetCursorScreenPos().y + 4 * k));
}
static const char* Point(float d) {
    static const char* n[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    if (!std::isfinite(d)) return "?";
    float a = std::fmod(d + 22.5f, 360.0f); if (a < 0) a += 360.0f;
    return n[int(a / 45.0f) & 7];
}
static void DrawSlipReadings(ImDrawList* dl, const Hud& h, bool full) {
    using namespace paper;
    char v[64];
    if (h.have) {
        if (full) {
            snprintf(v, sizeof v, "%.3f", readout::Length(h.x + h.e0)); Row(dl, l10n::SlipEast, v);
            snprintf(v, sizeof v, "%.3f", readout::Length(-h.z + h.n0)); Row(dl, l10n::SlipNorth, v);
        }
        if (h.ground) snprintf(v, sizeof v, "%.3f", readout::Length(h.elev)); else snprintf(v, sizeof v, "--");
        Row(dl, l10n::SlipGround, v);
    } else Row(dl, l10n::SlipPosition, "--");
    if (h.headingOk) {
        snprintf(v, sizeof v, "%03.0f\xC2\xB0 %s%s", std::fmod(h.heading + 360.0f, 360.0f), Point(h.heading), h.headingTravel ? " ~" : "");
        Row(dl, l10n::SlipHeading, v);
    } else {
        const auto move = l10n::Resolve(l10n::SlipMove, fMonoBold);
        Row(dl, l10n::SlipHeading, move.text, kInk, move.font);
    }
}

static void Compass(ImDrawList* dl, float heading, bool ok) {
    using namespace paper;
    const float k = S();
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = std::floor(40 * k);
    ImVec2 a(p.x, p.y + 4 * k), b(p.x + w, p.y + h);
    dl->AddRectFilled(a, b, Col(kInk, 0.05f));
    Frame(dl, a, b, Px(1.5f), kInk);
    const float span = 120.0f, cx = (a.x + b.x) * 0.5f, ppd = (b.x - a.x - 8 * k) / span;
    dl->PushClipRect(ImVec2(a.x + 2 * k, a.y), ImVec2(b.x - 2 * k, b.y), true);
    if (ok) {
        int first = int(std::floor((heading - span / 2) / 5)) * 5;
        for (int d = first; d <= heading + span / 2 + 5; d += 5) {
            float x = std::floor(cx + (d - heading) * ppd);
            int dd = ((d % 360) + 360) % 360;
            bool major = dd % 45 == 0, ten = dd % 10 == 0;
            float len = major ? 12 * k : ten ? 8 * k : 4 * k;
            dl->AddRectFilled(ImVec2(x, b.y - len - 2 * k), ImVec2(x + Px(major ? 2 : 1.2f), b.y - 2 * k), Col(kInk, major ? 1 : 0.7f));
            if (major) {
                Font f(fBlack, kCaps); const char* t = Point(float(dd)); ImVec2 ts = ImGui::CalcTextSize(t);
                dl->AddText(ImVec2(x - ts.x * 0.5f + 1, a.y + 3 * k), dd == 0 ? kRed : kInk, t);
            } else if (dd % 30 == 0) {
                Font f(fMono, kSmall); char t[8]; snprintf(t, sizeof t, "%d", dd); ImVec2 ts = ImGui::CalcTextSize(t);
                dl->AddText(ImVec2(x - ts.x * 0.5f + 1, a.y + 5 * k), kMuted, t);
            }
        }
    }
    dl->PopClipRect();
    dl->AddTriangleFilled(ImVec2(cx - 6 * k, a.y), ImVec2(cx + 6 * k, a.y), ImVec2(cx, a.y + 8 * k), kRed);
    dl->AddRectFilled(ImVec2(cx - Px(1), a.y), ImVec2(cx + Px(1), b.y), Col(kRed, 0.8f));
    ImGui::Dummy(ImVec2(w, h + 2 * k));
}
// a circle with an arrow to the stake, turned by (bearing - heading): straight up = ahead
static void ToStake(ImDrawList* dl, const Hud& h) {
    using namespace paper;
    const float k = S();
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, hh = std::floor(56 * k), r = 22 * k;
    ImVec2 c(p.x + r + 4 * k, p.y + hh * 0.5f);
    dl->AddCircleFilled(c, r, Col(kInk, 0.06f), 32);
    dl->AddCircle(c, r, kInk, 32, Px(1.5f));
    {
        float rel = float((h.bearing - (h.headingOk ? h.heading : 0)) * 3.14159265358979 / 180.0);
        ImVec2 f(std::sin(rel), -std::cos(rel)), s(-f.y, f.x);
        ImVec2 tip(c.x + f.x * r * 0.8f, c.y + f.y * r * 0.8f), tail(c.x - f.x * r * 0.55f, c.y - f.y * r * 0.55f);
        dl->AddLine(tail, tip, kRed, Px(3));
        dl->AddTriangleFilled(tip, ImVec2(tip.x - f.x * 9 * k + s.x * 6 * k, tip.y - f.y * 9 * k + s.y * 6 * k),
                              ImVec2(tip.x - f.x * 9 * k - s.x * 6 * k, tip.y - f.y * 9 * k - s.y * 6 * k), kRed);
    }
    char a[48], b[48];
    if (h.dist < 1000) snprintf(a, sizeof a, "%.2f %s", readout::Length(h.dist), readout::Unit()); else snprintf(a, sizeof a, "%.0f %s", readout::Length(h.dist), readout::Unit());
    const auto bearing = l10n::Resolve(l10n::SlipBearing, fBold, " 0123456789\xC2\xB0 NESW");
    snprintf(b, sizeof b, "%s %03.0f\xC2\xB0 %s", bearing.text, h.bearing, Point(float(h.bearing)));
    float tx = c.x + r + 12 * k;
    { Font f(fMonoBold, kMono * 1.5f); dl->AddText(ImVec2(tx, p.y + 6 * k), h.dist < 0.25 ? kRed : kInk, a); }
    { Font f(bearing.font, kCaps); dl->AddText(ImVec2(tx, p.y + 34 * k), kMuted, b); }
    ImGui::Dummy(ImVec2(w, hh));
}

// ------------------------------------------------------------------ frame: the design drawn in the world
// Every colour at once, the way the game draws one colour while you hold its stick: a line at design height
// through the sticks (a pad closed, a road as a chain), each stick a post from the ground up to its mark, with
// labels the game has not got: stick number, design elevation, cut / fill at the stick, and each leg's length and
// slope. Drawn on ImGui's background list (under the slip), through the terrain (no depth test).
static bool g_world = true, g_worldNoCam = false;
static thread_local worlddepth::Builder* g_worldDepthBuild = nullptr;
struct View {
    double e[3], f[3], r[3], u[3], t, aspect, w, h;
    bool Cam(double x, double y, double z, double* c) const {      // camera space: right, up, depth
        double dx = x - e[0], dy = y - e[1], dz = z - e[2];
        c[0] = dx * r[0] + dy * r[1] + dz * r[2]; c[1] = dx * u[0] + dy * u[1] + dz * u[2]; c[2] = dx * f[0] + dy * f[1] + dz * f[2];
        return c[2] > 0.3;
    }
    ImVec2 Scr(const double* c) const {
        return ImVec2(float((c[0] / c[2] / t / aspect + 1) * 0.5 * w), float((1 - c[1] / c[2] / t) * 0.5 * h));
    }
    bool Point(double x, double y, double z, ImVec2* s, double* depth = nullptr) const {
        double c[3]; if (!Cam(x, y, z, c)) return false;
        *s = Scr(c); if (depth) *depth = c[2];
        return s->x > -200 && s->x < w + 200 && s->y > -200 && s->y < h + 200;
    }
};
static bool MakeView(uintptr_t site, float w, float h, View* v) {
    if (!std::isfinite(w) || !std::isfinite(h) || w < 1 || h < 1) return false;   // minimised
    DtCam c; if (!DtCamera(site, &c)) return false;
    for (int i = 0; i < 3; i++) if (!std::isfinite(c.eye[i]) || !std::isfinite(c.fwd[i])) return false;
    if (!std::isfinite(c.fov)) return false;
    for (int i = 0; i < 3; i++) { v->e[i] = c.eye[i]; v->f[i] = c.fwd[i]; }
    double rx = -v->f[2], rz = v->f[0], rl = std::sqrt(rx * rx + rz * rz);  // right = forward x world up
    if (rl < 1e-6) return false;
    const double r0[3] = {rx / rl, 0, rz / rl};
    // up = right x forward. luau_bridge.cpp:1471 has the y term's sign the other way round, which tips the view
    // the wrong way (right only at the screen's middle row); checked against a dump's [camera] and shot.jpg
    const double u0[3] = {-v->f[1] * r0[2], r0[2] * v->f[0] - r0[0] * v->f[2], v->f[1] * r0[0]};
    // cab view tilts with the machine: the game turns right and up about forward by roll (0 in chase and on foot)
    const double cr = std::cos(c.roll), sr = std::sin(c.roll);
    for (int i = 0; i < 3; i++) { v->r[i] = cr * r0[i] + sr * u0[i]; v->u[i] = cr * u0[i] - sr * r0[i]; }
    v->t = std::tan(c.fov * 0.5 * 3.14159265358979 / 180.0); v->w = w; v->h = h; v->aspect = w / (h > 1 ? h : 1);
    return true;
}
static void TagWorld(double x, double y, double z, ImVec2 pixel) {
    if (g_worldDepthBuild) g_worldDepthBuild->Tag({x, y, z, pixel});
}
// a world segment, cut at the near plane
static void Line3(ImDrawList* dl, const View& v, const stake::P& a, double ay, const stake::P& b, double by, ImU32 col, float th) {
    double ca[3], cb[3]; bool ia = v.Cam(a.x, ay, a.z, ca), ib = v.Cam(b.x, by, b.z, cb);
    if (!ia && !ib) return;
    double ax = a.x, az = a.z, aay = ay, bx = b.x, bz = b.z, bby = by;
    if (!ia || !ib) {
        double* o = ia ? cb : ca; const double* in = ia ? ca : cb;
        double k = (in[2] - 0.3) / (in[2] - o[2]);
        for (int i = 0; i < 3; i++) o[i] = in[i] + (o[i] - in[i]) * k;
        if (ia) { bx = ax + (bx - ax) * k; bby = aay + (bby - aay) * k; bz = az + (bz - az) * k; }
        else { ax = bx + (ax - bx) * k; aay = bby + (aay - bby) * k; az = bz + (az - bz) * k; }
    }
    const ImVec2 sa = v.Scr(ca), sb = v.Scr(cb);
    const int before = dl->VtxBuffer.Size;
    dl->AddLine(sa, sb, col, th);
    if (g_worldDepthBuild && dl->VtxBuffer.Size > before)
        g_worldDepthBuild->Line({ax, aay, az, sa}, {bx, bby, bz, sb});
}
// World labels never overlap (#66). While the scene draws, labels are only gathered; at its end label_place.h
// places them by priority (the selected colour, then sticks, bends, curve rings, banks ...), keeping last frame's
// winners in place so neighbours stop trading places as the camera bobs, and a stick's lines together. Placed labels go
// on channel 1, above every line on channel 0.
namespace wlbl {                                 // a label's kind: its priority, and part of its key
enum Kind { SelStick = 0, Stage = 5, Stick = 10, Bend = 20, Ring = 30, BankMid = 40, VTrans = 45, BankStation = 50, Leg = 70 };
inline constexpr int kOtherColour = 100;         // added to every label of a colour other than the selected one
}
struct WorldLabel {
    lblplace::Item item; ImVec2 p; ImU32 col; ImFont* font; float size; std::string text;
    double wx, wy, wz; ImVec2 anchor;
};
static std::vector<WorldLabel> g_lblQ; static bool g_lblOn = false; static int g_lblBase = 0, g_lblGroups = 0;
static uint64_t g_lblFeature = 0;
static lblplace::Placer g_lblPlacer;
static int NewLabelGroup() { return g_lblGroups++; }
static void DrawLabelBox(ImDrawList* dl, ImFont* font, float size, ImVec2 p, ImU32 col, const char* s, ImVec2 ts) {
    dl->AddRectFilled(ImVec2(p.x - 3, p.y - 1), ImVec2(p.x + ts.x + 3, p.y + ts.y + 1), IM_COL32(0, 0, 0, 150), 3);
    dl->AddText(font, size, p, col, s);
}
// kind / line: what the label says about the world spot (wx, wz), for its priority and to know it next frame
static void LabelAt(ImDrawList* dl, ImVec2 p, double wx, double wy, double wz, ImVec2 anchorPx, ImU32 col, const char* s,
                    int kind, int line = 0, int group = -1) {
    const ImVec2 ts = ImGui::CalcTextSize(s);
    p.x = std::floor(p.x - ts.x * 0.5f); p.y = std::floor(p.y);
    if (!g_lblOn) { DrawLabelBox(dl, ImGui::GetFont(), ImGui::GetFontSize(), p, col, s, ts); TagWorld(wx, wy, wz, anchorPx); return; }
    WorldLabel l;
    l.item.box = {p.x - 4, p.y - 2, p.x + ts.x + 4, p.y + ts.y + 2};
    l.item.pri = kind + g_lblBase;
    l.item.key = lblplace::Key(kind, wx, wz, line, g_lblFeature);
    l.item.group = group;
    l.p = p; l.col = col; l.font = ImGui::GetFont(); l.size = ImGui::GetFontSize(); l.text = s;
    l.wx = wx; l.wy = wy; l.wz = wz; l.anchor = anchorPx;
    g_lblQ.push_back(std::move(l));
}
static void PlaceWorldLabels(ImDrawList* dl) {
    std::vector<lblplace::Item> items;
    items.reserve(g_lblQ.size());
    for (auto& l : g_lblQ) items.push_back(l.item);
    const auto shift = g_lblPlacer.Place(items);
    dl->ChannelsSetCurrent(1);
    for (size_t i = 0; i < g_lblQ.size(); i++) {
        if (!lblplace::Placer::Shown(shift[i])) continue;
        const auto& l = g_lblQ[i];
        ImFont* font = l.font;
        const ImVec2 ts(l.item.box.x1 - l.item.box.x0 - 8, l.item.box.y1 - l.item.box.y0 - 4);
        DrawLabelBox(dl, font, l.size, ImVec2(l.p.x, l.p.y + shift[i]), l.col, l.text.c_str(), ts);
        TagWorld(l.wx, l.wy, l.wz, l.anchor);
    }
    dl->ChannelsSetCurrent(0);
    g_lblQ.clear();
}

// How much the world overlay says (the "world detail" key cycles it):
//   focus  the selected stake's colour in full (labels near you); other colours: faint lines, and shaded pads
//   full   everything for every colour
//   stakes stick labels (name, height, cut / fill) and lines; no curves
//   lines  lines and posts; only the selected stick is labelled; no curves
//   alignment / road  just the road centreline, without / with its cut and fill ribbon
enum Detail { kFocus, kFull, kStakes, kLines, kAlignmentOnly, kRoadOnly, kDetails };
static int g_detail = kFocus;
static bool RoadsOnly() { return g_detail == kAlignmentOnly || g_detail == kRoadOnly; }
static const char* WorldDetailName(bool compact = false) {
    switch (g_detail) {
    case kFocus: return compact ? "focus" : g_independent ? "focus on the selected element" : "focus on the selected colour";
    case kStakes:
        if (g_independent) return compact ? "points" : "points only";
        return compact ? "stakes" : "stakes only";
    case kLines: return compact ? "lines" : "lines only";
    case kAlignmentOnly: return compact ? "alignment" : "alignment only";
    case kRoadOnly: return compact ? "road" : "road only";
    default: return "everything";
    }
}
static void SetWorldDetail(int mode) {
    g_detail = mode;
    g_world = true;
    Say("World: %s", WorldDetailName());
}
static void CycleWorldDetail() { SetWorldDetail((g_detail + 1) % kDetails); }
// the posts of one feature: ground to mark, with the stick's number, its mark and cut / fill there
static void DrawPosts(ImDrawList* dl, const View& v, uintptr_t site, uint64_t now,
                      const stake::Feature& ft, size_t base, size_t n, size_t selected,
                      bool stickText, bool stickFull, double farLabel, double yOff) {
    using namespace paper;
    const float k = S();
    char tag; ImU32 col = mapview::FeatureCol(ft, &tag);
    const bool dark = col == IM_COL32(40, 40, 40, 255);
    const ImU32 edge = dark ? IM_COL32(235, 235, 235, 200) : IM_COL32(0, 0, 0, 170);
    for (size_t pass = 0; pass < 2; pass++) for (size_t i = 0; i < n; i++) {
            if ((base + i == selected) != (pass == 0)) continue;   // the selected stick's label first: it always shows
            const auto& q = ft.pts[i]; const bool sel = base + i == selected;
            const float g = g_postGround.At(site, now, base + i, float(q.x), float(q.z), DtGround);
            const double qy = q.y + yOff;
            const double gy = std::isfinite(g) ? double(g) : qy;
            if (!g_independent) {
                Line3(dl, v, q, gy, q, qy + 0.4, edge, (sel ? 6 : 4) * k);
                Line3(dl, v, q, gy, q, qy + 0.4, col, (sel ? 3.5f : 2) * k);
            }
            ImVec2 s, top; double d;
            if (v.Point(q.x, qy, q.z, &s, &d)) {
                if (stake::InteriorPoint(ft, i))
                    mapview::PadDiamond(dl, s, (sel ? 5.5f : 3.8f) * k, col, edge, 1.5f * k);
                else {
                    dl->AddCircleFilled(s, (sel ? 6 : 4) * k, edge);
                    dl->AddCircleFilled(s, (sel ? 4.5f : 3) * k, col);
                }
                TagWorld(q.x, qy, q.z, s);
            }
            if (!sel && !stickText) continue;
            const double topY = std::max(qy, gy) + 0.4;
            if (!v.Point(q.x, topY, q.z, &top, &d) || d > (sel ? 400 : farLabel)) continue;
            const bool full = sel || stickFull;
            char t[48];
            if (ft.elementId) {
                const auto number = q.n ? size_t(q.n) : i + 1;
                if (full) snprintf(t, sizeof t, "%s.%zu  %.2f", ft.Code().c_str(), number, readout::Length(q.y));
                else snprintf(t, sizeof t, "%s.%zu", ft.Code().c_str(), number);
            } else if (full) snprintf(t, sizeof t, "%c%zu  %.2f", tag, q.n ? size_t(q.n) : i + 1, readout::Length(q.y));
            else snprintf(t, sizeof t, "%c%zu", tag, q.n ? size_t(q.n) : i + 1);
            float y = top.y - 34 * k;
            const int kind = sel ? wlbl::SelStick : wlbl::Stick, group = NewLabelGroup();   // name and cut / fill together
            { Font f(fMonoBold, kMono); LabelAt(dl, ImVec2(top.x, y), q.x, topY, q.z, top, dark ? IM_COL32(235, 235, 235, 255) : col, t, kind, 0, group); }
            if (full && std::isfinite(g)) {
                double cut = g - qy;
                auto line = mapview::CutFillLine(cut);
                Font f(line.font, kSmall);
                LabelAt(dl, ImVec2(top.x, y + 17 * k), q.x, topY, q.z, top, std::fabs(cut) < 0.03 ? IM_COL32(90, 220, 100, 255) : cut > 0 ? IM_COL32(255, 90, 80, 255) : IM_COL32(90, 150, 255, 255), line.text.c_str(), kind, 1, group);
            }
        }
}
// Road strips and pad triangles share near-plane clipping and depth tags.
template<class Point, size_t N>
static void DrawGradeFace(ImDrawList* dl, const View& v, const Point (&in)[N], ImU32 color) {
    double depth[N];
    for (size_t i=0;i<N;++i) { double cam[3]; v.Cam(in[i].x,in[i].y,in[i].z,cam); depth[i]=cam[2]; }
    auto draw=[&](const Point* p, int n) {
        ImVec2 q[cutfill::kClipMax];
        for (int i=0;i<n;++i) { double cam[3]; v.Cam(p[i].x,p[i].y,p[i].z,cam); q[i]=v.Scr(cam); }
        for (int i=1;i+1<n;i+=2) {
            const int j=i+1, m=std::min(i+2,n-1);
            if (g_worldDepthBuild) g_worldDepthBuild->Quad(p[0],p[i],p[j],p[m],q[0],q[i],q[j],q[m],color);
            else dl->AddQuadFilled(q[0],q[i],q[j],q[m],color);
        }
    };
    if constexpr (N==4) cutfill::ClipQuad(in,depth,0.3,draw);
    else {
        Point clipped[N+1];
        const int n=cutfill::ClipNear(in,depth,0.3,clipped);
        if (n>=3) draw(clipped,n);
    }
}
// One side slope between two sections of a road shoulder or pad edge. raise(edge) is where a point is drawn,
// dy(edge) ground less design, strip the length of each coloured step. edge draws the outer line.
template<class Raise, class Delta, class Visible>
static void DrawSlopeFace(ImDrawList* dl, const View& v, const road_slope::Section& from, const road_slope::Section& to,
                          bool bar, bool edge, double strip, Raise raise, Delta dy, Visible inView) {
    using Edge = bank::Edge;
    const float k=paper::S();
    auto line=[&](const Edge& a, const Edge& b, ImU32 col, float w) {
        Line3(dl, v, {a.x, a.z, a.y}, a.y, {b.x, b.z, b.y}, b.y, col, w);
    };
    auto quad=[&](const Edge& a, const Edge& b, const Edge& c, const Edge& d, ImU32 color) {
        const Edge corners[]={a,b,c,d};
        DrawGradeFace(dl,v,corners,color);
    };
    const auto& a=from.start;
    const auto& b=to.start;
    if (from.length<=0 || to.length<=0 || from.rate*to.rate<=0) return;
    const auto endA=from.At(from.length), endB=to.At(to.length);
    // On the inside of a tight bend the outward normals can intersect.
    // Do not fill an inverted quad across the centre of the curve.
    // At a pad corner every section starts from the same point.
    const bool corner=a.x==b.x && a.z==b.z;
    if (!corner && (endB.x-endA.x)*(b.x-a.x)+(endB.z-endA.z)*(b.z-a.z)<=0) return;
    // The first-contact line stays solid. A faint continuation with
    // dashed crossbars shows the full design angle in see-through view.
    const bool beyond=!g_worldDepthBuild && (from.projected>from.length || to.projected>to.length);
    const auto farA=from.At(beyond ? std::max(from.length,from.projected) : from.length);
    const auto farB=to.At(beyond ? std::max(to.length,to.projected) : to.length);
    if (!inView({&a,&b,&endA,&endB,&farA,&farB})) return;
    const int strips=std::clamp(int(std::ceil(std::max(from.length,to.length)/strip)),1,32);
    const auto flags=dl->Flags;
    dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    auto prevA=raise(from.start), prevB=raise(to.start);
    for (int j=1;j<=strips;++j) {
        const double t=double(j)/strips;
        const auto nextA=raise(from.At(t*from.length)), nextB=raise(to.At(t*to.length));
        const auto m=from.At((t-.5/strips)*from.length), n=to.At((t-.5/strips)*to.length);
        const double delta=dy({(m.x+n.x)*.5,(m.z+n.z)*.5,(m.y+n.y)*.5});
        quad(prevA,prevB,nextB,nextA,mapview::CutFillCol(delta,43));
        if (bar) line(prevB,nextB,mapview::CutFillCol(delta,155),k);
        if (edge && j==strips) line(nextA,nextB,mapview::CutFillCol(delta,210),1.5f*k);
        prevA=nextA; prevB=nextB;
    }
    if (beyond && (corner || (farB.x-farA.x)*(b.x-a.x)+(farB.z-farA.z)*(b.z-a.z)>0)) {
        quad(prevA,prevB,raise(farB),raise(farA),IM_COL32(166,207,242,18));
        if (bar) for (double d=to.length;d<to.projected;d+=1.)
            line(raise(to.At(d)),raise(to.At(std::min(d+.55,to.projected))),IM_COL32(166,207,242,155),k);
    }
    dl->Flags=flags;
}
static bank::Surface StraightSurface(size_t fi, align::Alignment& a);
// Side slopes round the pads, and where each road's own stop for them. Worked out once per design, survey and slope
// setting, and only for the elements that get drawn.
struct SlopeCache {
    struct Key {
        uintptr_t site; uint64_t geometry, shared; unsigned survey; const eg::Grid* grid; const float* heights;
        size_t samples; road_slope::Settings settings;
        bool operator==(const Key&) const = default;
    };
    std::optional<Key> key;
    std::vector<std::optional<std::vector<pad_slope::Face>>> pads;
    std::vector<std::optional<pad_slope::RoadClip>> roads;
    std::optional<std::vector<pad_slope::Ribbon>> ribbons;     // the roads as drawn, by feature
};
static SlopeCache& Slopes(uintptr_t site, const eg::Grid& grid) {
    static SlopeCache cache;
    const SlopeCache::Key now{site,g_geomRev,coop::QuantityKey(),g_egRev,&grid,grid.y.data(),grid.y.size(),SlopeSettings()};
    if (cache.key!=now || cache.pads.size()!=g_design.f.size()) {
        cache.key=now;
        cache.pads.assign(g_design.f.size(),std::nullopt);
        cache.roads.assign(g_design.f.size(),std::nullopt);
        cache.ribbons.reset();
    }
    return cache;
}
static const std::vector<pad_slope::Face>& PadSlopes(uintptr_t site, size_t fi) {
    static const std::vector<pad_slope::Face> none;
    const auto* grid=SlopeGround();
    if (!grid || fi>=g_design.f.size()) return none;
    auto& cache=Slopes(site,*grid);
    if (!cache.ribbons) {
        cache.ribbons.emplace(g_design.f.size());
        for (size_t i=0;i<g_design.f.size();++i) {
            const auto& ft=g_design.f[i];
            if (ft.pad || ft.unlinked || ft.pts.size()<2) continue;
            const auto fitted=std::find_if(g_bank.begin(),g_bank.end(),[&](const auto& s) { return s.feature==i && !s.el.empty(); });
            align::Alignment a;
            (*cache.ribbons)[i]=pad_slope::RoadRibbon(fitted!=g_bank.end() ? *fitted : StraightSurface(i,a),ElementWidth(ft.area));
        }
    }
    auto& faces=cache.pads[fi];
    if (!faces) faces=pad_slope::Build(g_design.f,fi,*grid,SlopeSettings(),*cache.ribbons);
    return *faces;
}
static const pad_slope::RoadClip& RoadSlopeClip(uintptr_t site, const eg::Grid& grid, const bank::Surface& road) {
    static pad_slope::RoadClip none;
    none.reach=SlopeSettings().reach;
    if (road.feature>=g_design.f.size()) return none;
    auto& clip=Slopes(site,grid).roads[road.feature];
    if (!clip || clip->lo!=road.roadStart || clip->hi!=road.roadEnd) clip=pad_slope::ClipRoad(g_design.f,road,ElementWidth(road.area),SlopeSettings().reach);
    return *clip;
}
// Banked curves in the world: the road's two edges at the design height (centre +- width / 2 with the cross-slope)
// over each banked curve's runoff and arc, bars across every 3 m and a faint fill, coloured by cut / fill against the
// ground as the game's grade grid (cutfill.h): green on grade, red shades cut, blue shades fill, grey no ground. The
// labels keep the bank colour (grey level -> orange full). With the colour's text on: "bank 3.4 deg  R 25  high side ->"
// mid-curve and the critical stations ("level" where the runoff starts / ends, "full bank" where it reaches / leaves full).
static ImU32 BankCol(double f, int a = 235) {
    f = std::clamp(f, 0.0, 1.0);
    return IM_COL32(int(200 + 55 * f), int(200 - 60 * f), int(200 - 140 * f), a);
}
static void DrawBank(ImDrawList* dl, const View& v, uintptr_t site, const bank::Surface& bs, const align::Alignment& al, bool text, double yOff) {
    using namespace paper;
    const float k = S();
    const ImU32 halo = IM_COL32(0, 0, 0, 150);
    const double half = ElementWidth(bs.area) * 0.5, farLines = g_detail == kFull ? 150 : 90;
    static cutfill::GroundCache ground; static uintptr_t groundSite = 0;   // ground under the ribbon, 4 reads a second a spot
    if (site != groundSite) { ground.Clear(); groundSite = site; }
    const uint64_t now = GetTickCount64();
    auto dy = [&](const bank::Edge& e) {                       // ground - design (with active grade offset): + cut, - fill, NaN no ground
        return ground.At(e.x, e.z, now, [site](float x, float z, float* y) { return DtGround(site, x, z, y); }) - (e.y + yOff);
    };
    const auto* padJoin = bs.feature < g_proj.pads.size() ? g_proj.pads[bs.feature].get() : nullptr;
    auto fit = [&](bank::Edge& e) {
        if (padJoin) padJoin->Height(e.x,e.z,&e.y);
    };
    using Edge = bank::Edge;
    // where a point of the ribbon is drawn: at design height, or on the ground when that would bury it (depth view only)
    auto raise = [&](Edge e) {
        e.y += yOff;
        if (g_worldDepthBuild)
            e.y = cutfill::Drape(e.y, ground.At(e.x, e.z, now, [site](float x, float z, float* y) { return DtGround(site, x, z, y); }));
        return e;
    };
    auto line = [&](const Edge& a, const Edge& b, ImU32 col, float w) {   // a, b already raised
        Line3(dl, v, {a.x, a.z, a.y}, a.y, {b.x, b.z, b.y}, b.y, col, w);
    };
    // Any part of the strip in front of the eye and between the sides of the view. The 2 m margin allows for raised ground.
    auto inView = [&](std::initializer_list<const Edge*> corners) {
        bool ahead = false, left = true, right = true;
        for (const Edge* e : corners) {
            double c[3];
            ahead |= v.Cam(e->x, e->y + yOff, e->z, c);
            const double side = c[2] * v.t * v.aspect;
            left &= c[0] < -side - 2; right &= c[0] > side + 2;
        }
        return ahead && !left && !right;
    };
    auto quad = [&](const Edge& a, const Edge& b, const Edge& c, const Edge& d, ImU32 color) {
        const Edge corners[]={a,b,c,d};
        DrawGradeFace(dl,v,corners,color);
    };
    auto across = [&](const Edge& L, const Edge& R, float hw, float w) {
        const int split = g_worldDepthBuild ? 2 : 1;
        for (const bool shadow : {true, false})
            cutfill::Strips(L,R,L,R,[&](Edge a, Edge b, Edge, Edge, Edge sample) {
                fit(a); fit(b); fit(sample);
                line(raise(a), raise(b), shadow ? halo : mapview::CutFillCol(dy(sample),235), shadow ? hw : w);
            }, split);
    };
    const auto slopes=SlopeSettings();
    const auto* survey=g_worldSideSlopes && slopes.Enabled() ? SlopeGround() : nullptr;
    const auto* clip=survey ? &RoadSlopeClip(site,*survey,bs) : nullptr;     // a pad's own faces take over there
    const bool forkJoin=bs.feature<g_proj.forks.size() && g_proj.forks[bs.feature];
    using Section=road_slope::Section;
    auto trace=[&](Edge p,const Edge& other,const bank::El& el,double reach) {
        const double width=std::hypot(p.x-other.x,p.z-other.z);
        if (width<1e-6) return Section{};
        if ((padJoin || forkJoin) && !g_proj.Height(bs.feature,p.x,p.z,&p.y)) return Section{};
        const double dx=(p.x-other.x)/width,dz=(p.z-other.z)/width;
        auto limits=slopes;
        limits.reach=reach;
        if (el.arc) {
            const double centre=(el.cx-p.x)*dx+(el.cz-p.z)*dz;
            if (centre>0) limits.reach=std::min(limits.reach,centre-.01);
        }
        return road_slope::Trace(*survey,limits,p,dx,dz,[&](const Edge& q) {
            double y;
            return (padJoin || forkJoin) && g_proj.Height(bs.feature,q.x,q.z,&y);
        },!g_worldDepthBuild);
    };
    auto face=[&](const Section& from,const Section& to,bool bar,bool edge) {
        if (from.start.x==to.start.x && from.start.z==to.start.z) return;   // only a pad has corners to fan round
        DrawSlopeFace(dl,v,from,to,bar,edge,1,raise,dy,inView);
    };
    // a crowned road is drawn as its two lanes, meeting where they do in the design
    auto crownAt = [&](double st, const Edge& fallback) {
        const double full = bank::WidthAt(bs, st, half * 2) * 0.5;
        Edge c;
        return bs.Ridge() && bank::Across(bs, st, full, bank::LaneLine(bs, st, full), &c) ? c : fallback;
    };
    auto acrossAt = [&](double st, const Edge& L, const Edge& R, float hw, float w) {
        if (!(bs.Ridge())) { across(L, R, hw, w); return; }
        const Edge c = crownAt(st, L);
        across(L, c, hw, w); across(c, R, hw, w);
    };
    {   // the edges along the whole road, straights and curves alike, each in its cut / fill
        const pad_slope::Stations along(bs);
        const double lo = along.lo, hi = along.hi;
        const int n = along.n;
        bank::StationCursor stations(bs);
        // The section where a shoulder leaves or enters a pad, between two stations.
        auto traceAt = [&](double st, int side, double reach) {
            bank::StationCursor at(bs);
            Edge L, R;
            if (!at.Edges(st, bank::WidthAt(bs, st, half * 2) * 0.5, &L, &R)) return Section{};
            if (padJoin && padJoin->Distance(st) <= padJoin->finish) { fit(L); fit(R); }
            const auto& el = bs.el[at.ElementIndex()];
            return side ? trace(R, L, el, reach) : trace(L, R, el, reach);
        };
        Section previous[2];
        bool haveSections=false;
        bank::Edge pl, pr, pc; bool havePrev = false; double sinceBar = 1e9;
        auto between = [](const Edge& a, const Edge& b, double t) {
            return Edge{a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, a.y + (b.y - a.y) * t};
        };
        for (int i = 0; i <= n; i++) {
            const double st = along.At(i);
            bank::Edge L, R;
            if (!stations.Edges(st, bank::WidthAt(bs, st, half * 2) * 0.5, &L, &R)) { havePrev = false; continue; }
            const bank::Edge C = crownAt(st, L);
            if (padJoin && padJoin->Distance(st) <= padJoin->finish) { fit(L); fit(R); }
            double cl[3], cr[3];
            v.Cam(L.x, L.y + yOff, L.z, cl); v.Cam(R.x, R.y + yOff, R.z, cr);
            const double depth = std::min(cl[2], cr[2]);
            // A shoulder can be off screen while the slope is directly below the camera.
            const double sideLimit=(std::max(cl[2],cr[2])+slopes.reach)*v.t*v.aspect+slopes.reach+2;
            if (survey && depth<farLines+slopes.reach && std::max(cl[2],cr[2])>-slopes.reach-2 &&
                std::min(cl[0],cr[0])<sideLimit && std::max(cl[0],cr[0])>-sideLimit) {
                const auto& el=bs.el[stations.ElementIndex()];
                const Section sections[]={trace(L,R,el,clip->Reach(i,0)),trace(R,L,el,clip->Reach(i,1))};
                const bool bar=sinceBar>=3-1e-6 || i==n;
                for (int side=0;side<2;++side) {
                    if (havePrev && haveSections) clip->Between(i,side,previous[side],sections[side],
                        [&](double at,double reach) { return traceAt(at,side,reach); },
                        [&](const Section& from,const Section& to,bool edge) { face(from,to,bar,edge); });
                    previous[side]=sections[side];
                }
                haveSections=true;
            } else haveSections=false;
            // the ground is read only where the ribbon shows
            if (havePrev && depth < farLines && inView({&pl, &pr, &L, &R})) {
                const auto flags=dl->Flags;
                dl->Flags &= ~ImDrawListFlags_AntiAliasedFill; // shared strip edges must meet without fringes
                const int split = g_worldDepthBuild && depth < 30 ? 2 : 1;   // follow uneven ground closely near you
                for (int s = 0; s < split; s++) {
                    const Edge l0 = between(pl, L, double(s) / split), l1 = between(pl, L, double(s + 1) / split);
                    const Edge r0 = between(pr, R, double(s) / split), r1 = between(pr, R, double(s + 1) / split);
                    auto tint = [&](const Edge& a0, const Edge& b0, const Edge& a1, const Edge& b1) {
                        cutfill::Strips(a0,b0,a1,b1,[&](Edge a, Edge b, Edge c, Edge d, Edge sample) {
                            fit(a); fit(b); fit(c); fit(d); fit(sample);
                            quad(raise(a), raise(b), raise(c), raise(d), mapview::CutFillCol(dy(sample),55));
                        }, split);
                    };
                    if (bs.Ridge()) {
                        const Edge c0 = between(pc, C, double(s) / split), c1 = between(pc, C, double(s + 1) / split);
                        tint(l0, c0, l1, c1); tint(c0, r0, c1, r1);
                    } else tint(l0, r0, l1, r1);
                }
                dl->Flags=flags;
                for (int s = 0; s < split; s++) for (const auto& [from, to] : {std::pair{pl, L}, std::pair{pr, R}}) {
                    const Edge e0 = between(from, to, double(s) / split), e1 = between(from, to, double(s + 1) / split);
                    const Edge a = raise(e0), b = raise(e1);
                    line(a, b, halo, 4 * k);
                    line(a, b, mapview::CutFillCol((dy(e0) + dy(e1)) * 0.5, 235), 2 * k);
                }
            }
            sinceBar += (hi - lo) / n;
            if ((sinceBar >= 3 - 1e-6 || i == 0 || i == n) && depth < farLines && inView({&L, &R})) {   // a bar across every 3 m
                acrossAt(st, L, R, 3 * k, 1.5f * k);
            }
            if (sinceBar >= 3 - 1e-6) sinceBar = 0;             // counted off screen too, so bars stay put as the view turns
            pl = L; pr = R; pc = C; havePrev = true;
        }
    }
    for (auto& c : bs.cv) {
        double lo, hi;
        if (!bank::Span(bs, c, &lo, &hi)) continue;
        if (!text) continue;
        // the critical stations: a stronger bar and a word on the high side
        auto mark = [&](double st, l10n::Message word) {
            if (st < lo - 1e-6 || st > hi + 1e-6) return;
            bank::Edge L, R; double q;
            if (!bank::Edges(bs, st, bank::WidthAt(bs, st, half * 2) * 0.5, &L, &R, &q)) return;
            if (padJoin && padJoin->Distance(st) <= padJoin->finish) return; // authored bank is changing here
            const double f = c.e > 0 ? std::min(1.0, std::fabs(q) / c.e) : 0;
            acrossAt(st, L, R, 5 * k, 3 * k);
            const bank::Edge& hiE = q > 0 ? L : R;                // the label stands on the high (or, level, the outside) edge
            const bank::Edge& outE = c.turn > 0 ? R : L;
            const bank::Edge& at = std::fabs(q) > 1e-6 ? hiE : outE;
            ImVec2 sp; double dd;
            if (!v.Point(at.x, at.y + yOff + 0.3, at.z, &sp, &dd) || dd > 60) return;
            auto label = l10n::Resolve(word, fMono);
            Font fo(label.font, kSmall); LabelAt(dl, sp, at.x, at.y + yOff + 0.3, at.z, sp, BankCol(f, 255), label.text, wlbl::BankStation);
        };
        mark(c.sLevelIn, l10n::WorldLevel);
        mark(c.sLevelOut, l10n::WorldLevel);
        if (c.sFullIn <= c.sFullOut + 1e-9) { mark(c.sFullIn, l10n::WorldFull); mark(c.sFullOut, l10n::WorldFull); }
        double x, z, y, tx, tz;
        const double mid = (c.sPC + c.sPT) * 0.5;
        if (!bank::At(bs, mid, &x, &z, &y, &tx, &tz)) continue;
        ImVec2 sc, sh; double dd;
        const double ox = c.turn > 0 ? tz : -tz, oz = c.turn > 0 ? -tx : tx;   // toward the outside: the high side
        const double peak = std::fabs(bank::Cross(bs, mid)) * 100;
        if (!v.Point(x, y + yOff + 0.6, z, &sc, &dd) || dd > 90 || !v.Point(x + ox * half, y + yOff + 0.6 + peak / 100 * half, z + oz * half, &sh)) continue;
        const bool right = sh.x >= sc.x;                       // which way the high side lies on screen
        const align::Bend* b = c.bend < al.bends.size() ? &al.bends[c.bend] : nullptr;
        const auto line = l10n::Compose(fMonoBold, [&](l10n::Sentence& tr) {
            const auto target = mapview::PreviewNumber(readout::Slope(c.e * 100), "%.1f");
            const auto radius = mapview::PreviewNumber(readout::Length(b ? b->R : c.R), "%.0f");
            const auto bankText = c.sFullIn <= c.sFullOut + 1e-9 ? tr(readout::bankPercent ? l10n::WorldBankPct : l10n::WorldBank, {target, radius})
                : tr(readout::bankPercent ? l10n::WorldShortPct : l10n::WorldShort, {mapview::PreviewNumber(readout::Slope(peak), "%.1f"), target, radius});
            return tr(right ? l10n::WorldHighRight : l10n::WorldHighLeft, {bankText});
        });
        Font fo(line.font, kSmall);
        LabelAt(dl, sc, x, y + yOff + 0.6, z, sc, BankCol(1, 255), line.text.c_str(), wlbl::BankMid);
    }
}
// Plain two-stake roads and roads with curve fitting disabled may have no
// cached bank. Build their straight ribbon without changing the design.
// A road with no fitted alignment: straight legs, level across, at the widths set in Properties.
static bank::Surface StraightSurface(size_t fi, align::Alignment& a) {
    const auto& ft = g_design.f[fi];
    a = {};
    a.feature = fi; a.area = ft.area; a.pts = ft.pts;
    a.closed = ft.closed && a.pts.size() > 2;
    if (a.closed) a.pts.push_back(a.pts.front());
    a.bends.resize(a.pts.size() - 2); // all straight
    const double width = DefaultWidth(ft);
    std::vector<bank::Width> widths;
    for (size_t i = 1; i < a.pts.size(); ++i)
        widths.push_back(SegmentSides(ft.area, a.pts[i-1].id, a.pts[i].id, width));
    return bank::Make(a, nullptr, 0, 1, nullptr, widths);
}
// The road as drawn, with a join's own blend where one is fitted. straight holds a surface the caches do not have.
static mapview::MapInput::RoadShape RoadShapeOf(size_t fi, bank::Surface& straight) {
    mapview::MapInput::RoadShape shape;
    if (fi >= g_design.f.size() || g_design.f[fi].pad || g_design.f[fi].area < 0) return shape;
    for (const auto& bs : g_bank) if (bs.feature==fi && !bs.el.empty()) shape.surface=&bs;
    if (!shape.surface && !g_design.f[fi].unlinked && g_design.f[fi].pts.size()>1) {
        align::Alignment a;
        straight=StraightSurface(fi,a);
        if (!straight.el.empty()) shape.surface=&straight;
    }
    if ((fi<g_proj.pads.size() && g_proj.pads[fi]) || (fi<g_proj.forks.size() && g_proj.forks[fi]))
        shape.height=[fi](double x, double z, double* y) { return g_proj.Height(fi,x,z,y); };
    return shape;
}
static void DrawStraightRibbon(ImDrawList* dl, const View& v, uintptr_t site, size_t fi, double yOff) {
    align::Alignment a;
    const auto surface = StraightSurface(fi, a);
    DrawBank(dl, v, site, surface, a, false, yOff);
}
static void DrawCentreline(ImDrawList* dl, const View& v, const std::vector<stake::P>& path, bool close, ImU32 colour, double yOff) {
    auto segment = [&](const stake::P& a, const stake::P& b) {
        Line3(dl, v, a, a.y + yOff, b, b.y + yOff, colour, 2.5f * paper::S());
    };
    for (size_t i = 1; i < path.size(); ++i) segment(path[i-1], path[i]);
    if (close && path.size() > 2) segment(path.back(), path.front());
}
// A road in the Rough stage says so at the nearest of its fixed spots in view.
static void DrawRoughTag(ImDrawList* dl, const View& v, const std::vector<stake::P>& path, double yOff) {
    const stake::P* best = nullptr; ImVec2 at; double nearest = 120;
    const auto spots = mapview::RoughSpots(path);
    for (const auto& q : spots) {
        ImVec2 s; double depth;
        if (!v.Point(q.x, q.y + yOff + 1, q.z, &s, &depth) || depth >= nearest) continue;
        if (s.x < 0 || s.x > v.w || s.y < 0 || s.y > v.h) continue;
        best = &q; at = s; nearest = depth;
    }
    if (!best) return;
    const auto word = l10n::Resolve(l10n::RoadRoughTag, paper::fMonoBold);
    paper::Font font(word.font, paper::kSmall);
    LabelAt(dl, at, best->x, best->y + yOff + 1, best->z, at, mapview::kRoughWorldInk, word.text, wlbl::Stage);
}
// The pad S&D tracking is armed on, by element rather than index: the design can be rebuilt meanwhile.
static bool TrackedPad(const stake::Feature& ft) {
    const auto s = contour::active.load();
    if (!ft.pad || !g_follow || !s || s->stopped != contour::Stop::None || !s->run || !s->run->directPad) return false;
    const auto& top = s->run->directPad->top;
    return top.area == ft.area && top.elementId == ft.elementId;
}
// A pad's outline. Yellow casing: the selected pad, as its crosshair. White ticks on the inside: the tracked pad.
// Behind ground and machines it hides like the rest of the overlay. Ground left to cut and grass do not bury it.
static constexpr ImU32 kPadSelected = IM_COL32(255, 244, 114, 255), kPadTracked = IM_COL32(250, 250, 250, 255);
static bool (*g_grass)(uintptr_t, float, float) = DtGrass;   // replaced by the integration test
static void DrawPadOutline(ImDrawList* dl, const View& v, uintptr_t site, const stake::Feature& ft,
                           const std::vector<padtrim::Edge>& legs, size_t feature, bool selected, bool dim, ImU32 col, ImU32 edge, double yOff) {
    using padline::Point;
    const float k = paper::S();
    static cutfill::GroundCache ground; static uintptr_t groundSite = 0;
    static cutfill::GroundCache grass;                      // 1 where it grows
    grass.every = 2000;
    if (site != groundSite) { ground.Clear(); grass.Clear(); groundSite = site; }
    const uint64_t now = GetTickCount64();
    static std::vector<padline::Segment> line, ticks;       // render thread only; kept to reuse their storage
    line.clear(); ticks.clear();
    const bool depth = g_worldDepthBuild != nullptr, tracked = TrackedPad(ft);
    const Point eye{v.e[0], v.e[1], v.e[2]};
    auto at = [&](int i) { const auto& q = ft.pts[i]; return Point{q.x, q.y + yOff, q.z}; };
    auto height = [&](double x, double z) {
        return ground.At(x, z, now, [site](float gx, float gz, float* y) { return DtGround(site, gx, gz, y); });
    };
    // Depth view only: drawn where it was, in front of any grass on it.
    auto clear = [&](Point p) {
        if (!depth || std::hypot(p.x - eye.x, p.z - eye.z) > padline::kDrapeReach) return p;
        const double grows = grass.At(p.x, p.z, now, [site](float x, float z, float* y) { *y = g_grass(site, x, z); return true; });
        return grows > 0 ? padline::OverGrass(p, eye, height(p.x, p.z)) : p;
    };
    // Ground may lift a piece as far as eye level or so: keep it unless both heights are off the same side.
    auto visible = [&](const Point& a, const Point& b) {
        bool ahead = false, left = true, right = true;
        for (const Point& p : {a, b}) for (const double y : {p.y, std::max(p.y, eye.y)}) {
            double c[3];
            ahead |= v.Cam(p.x, y, p.z, c);
            const double side = c[2] * v.t * v.aspect;
            left &= c[0] < -side - 2; right &= c[0] > side + 2;
        }
        return ahead && !left && !right;
    };
    if (g_detail==kFull || g_detail==kFocus) {              // focus shades every pad, selected or not
        const auto flags=dl->Flags;
        dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
        for (const auto& t : ft.tri)
            padline::Tint(at(t[0]),at(t[1]),at(t[2]),eye,depth,visible,height,
                [&](Point a,Point b,Point c,double delta) {
                    const Point face[]={clear(a),clear(b),clear(c)};
                    DrawGradeFace(dl,v,face,mapview::CutFillCol(delta,55));
                });
        dl->Flags=flags;
    }
    // Side slopes show with the rest of an element's detail, as a road's do: everything, or focus on this pad.
    if (g_worldSideSlopes && SlopeSettings().Enabled() && (g_detail==kFull || (g_detail==kFocus && selected)) && !ft.pts.empty()) {
        constexpr double most = 90;                         // as the pad's own colours
        double x0 = ft.pts[0].x, x1 = x0, z0 = ft.pts[0].z, z1 = z0;
        for (const auto& q : ft.pts) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); z0 = std::min(z0, q.z); z1 = std::max(z1, q.z); }
        const double reach = SlopeSettings().reach;
        if (std::hypot(std::max({0., x0 - eye.x, eye.x - x1}), std::max({0., z0 - eye.z, eye.z - z1})) < most + reach) {
            static cutfill::GroundCache beside; static uintptr_t besideSite = 0;    // its own: slopes cover more ground than outlines
            beside.cap = 60000;
            if (site != besideSite) { beside.Clear(); besideSite = site; }
            auto under = [&](double x, double z) {
                return beside.At(x, z, now, [site](float gx, float gz, float* y) { return DtGround(site, gx, gz, y); });
            };
            auto raise = [&](const bank::Edge& e) {
                Point p{e.x, e.y + yOff, e.z};
                if (depth) { p.y = cutfill::Drape(p.y, under(p.x, p.z)); p = clear(p); }
                return bank::Edge{p.x, p.z, p.y};
            };
            auto delta = [&](const bank::Edge& e) { return under(e.x, e.z) - (e.y + yOff); };
            auto shown = [&](std::initializer_list<const bank::Edge*> corners) {
                bool ahead = false, left = true, right = true;
                for (const auto* e : corners) for (const double y : {e->y + yOff, std::max(e->y + yOff, eye.y)}) {
                    double c[3];
                    ahead |= v.Cam(e->x, y, e->z, c);
                    const double side = c[2] * v.t * v.aspect;
                    left &= c[0] < -side - 2; right &= c[0] > side + 2;
                }
                return ahead && !left && !right;
            };
            for (const auto& f : PadSlopes(site, feature)) {
                const auto a = f.from.At(f.from.length), b = f.to.At(f.to.length);
                const double away = std::min(padline::Away({f.from.start.x, 0, f.from.start.z}, {a.x, 0, a.z}, eye),
                                             padline::Away({f.to.start.x, 0, f.to.start.z}, {b.x, 0, b.z}, eye));
                if (away < most) DrawSlopeFace(dl, v, f.from, f.to, f.bar, f.edge, away < 30 ? 1 : away < 60 ? 2 : 4, raise, delta, shown);
            }
        }
    }
    for (const auto& leg : legs) {
        const Point a = at(leg.first), b = at(leg.second);
        if (depth) padline::Drape(a, b, eye, visible, height, [&](const Point& p, const Point& q) { line.push_back({p, q}); });
        else line.push_back({a, b});                        // see-through shows the true design line, even below ground
        const int c = tracked ? padline::Facing(ft.tri, leg.first, leg.second) : -1;
        if (c >= 0) padline::Ticks(a, b, at(c), eye, [&](Point p, Point q) {
            if (depth) {
                if (!visible(p, q)) return;
                p.y = cutfill::Drape(p.y, height(p.x, p.z)); q.y = cutfill::Drape(q.y, height(q.x, q.z));
            }
            ticks.push_back({p, q});
        });
    }
    for (auto* what : {&line, &ticks}) for (auto& s : *what) { s.a = clear(s.a); s.b = clear(s.b); }
    // One layer at a time, so a piece's dark edge never covers its neighbour's colour.
    auto layer = [&](const std::vector<padline::Segment>& what, ImU32 c, float w) {
        for (const auto& s : what) Line3(dl, v, {s.a.x, s.a.z, s.a.y}, s.a.y, {s.b.x, s.b.z, s.b.y}, s.b.y, c, w * k);
    };
    layer(ticks, IM_COL32(0, 0, 0, 170), 5);
    if (selected) {
        layer(line, IM_COL32(12, 16, 19, 240), 8.5f);
        layer(line, kPadSelected, 6.5f);
        layer(line, edge | IM_COL32_A_MASK, 4);
        layer(line, col, 2.5f);
    } else if (dim && !tracked) {
        layer(line, paper::Col(edge, 0.7f), 4.5f);
        layer(line, paper::Col(col, 0.95f), 2.5f);
    } else {
        layer(line, edge, 5);
        layer(line, col, 2.5f);
    }
    layer(ticks, kPadTracked, 2.5f);
}
static void DrawWorldScene(ImDrawList* dl, const View& v, uintptr_t site, size_t selected, double yOff) {
    using namespace paper;
    const float k = S();
    const ImU32 halo = IM_COL32(0, 0, 0, 170);
    const uint64_t now = GetTickCount64();
    size_t selF = SIZE_MAX;                                     // the selected stake's feature
    { size_t fi, pi; if (g_design.At(selected, &fi, &pi)) selF = fi; }
    std::vector<size_t> start(g_design.f.size(), 0), order;     // each feature's first stake; the selected one first
    for (size_t i = 1; i < start.size(); i++) start[i] = start[i - 1] + g_design.f[i - 1].pts.size();
    if (selF < g_design.f.size()) order.push_back(selF);
    for (size_t i = 0; i < g_design.f.size(); i++) if (i != selF) order.push_back(i);
    dl->ChannelsSplit(2); dl->ChannelsSetCurrent(0); g_lblQ.clear(); g_lblGroups = 0; g_lblOn = true;
    for (size_t fidx : order) {
        const auto& ft = g_design.f[fidx]; const size_t base = start[fidx];
        if (g_worldHide.Has(ft.area)) continue;   // hidden from the map's legend
        if (!g_pass.finished && g_pass.Includes(fidx)) continue;
        const align::Alignment* al = nullptr;
        for (const auto& a : g_align) if (a.feature == fidx) { al = &a; break; }
        const bool padJoin = fidx < g_proj.pads.size() && g_proj.pads[fidx];
        if (RoadsOnly()) {
            if (ft.pad || ft.unlinked || (!al && ft.pts.size() < 2)) continue;
            if (g_detail == kRoadOnly) {
                if (!al) DrawStraightRibbon(dl, v, site, fidx, yOff);
                else if (size_t ai = size_t(al - g_align.data()); ai < g_bank.size())
                    DrawBank(dl, v, site, g_bank[ai], *al, false, yOff);
            }
            // Draw above the ribbon. The joined path includes fitted heights.
            const bool fork = fidx < g_proj.forks.size() && g_proj.forks[fidx];
            const auto& path = padJoin || fork ? g_proj.d.f[fidx].pts : al ? al->path : ft.pts;
            DrawCentreline(dl, v, path, !al && ft.closed, IM_COL32(255, 215, 30, 235), yOff);
            if (g_detail == kRoadOnly && ft.rough) {
                g_lblBase = fidx == selF ? 0 : wlbl::kOtherColour;
                g_lblFeature = lblplace::FeatureKey(ft.elementId, ft.area, ft.chain, fidx);
                DrawRoughTag(dl, v, path, yOff);
            }
            continue;
        }
        g_lblBase = fidx == selF ? 0 : wlbl::kOtherColour;      // the selected colour's labels place first
        g_lblFeature = lblplace::FeatureKey(ft.elementId, ft.area, ft.chain, fidx);
        const bool focus = g_detail == kFull || (g_detail == kFocus && fidx == selF);   // this colour gets all its text
        // focus: every other colour (all of them with nothing selected) is a faint line only - no names, rings,
        // curves, banks or pad triangles. Pads keep their cut and fill shading.
        const bool other = g_detail == kFocus && fidx != selF;
        if (ft.rough && !ft.pad && !ft.unlinked && !other && g_detail != kLines)
            DrawRoughTag(dl, v, padJoin ? g_proj.d.f[fidx].pts : al ? al->path : ft.pts, yOff);
        const bool legText = focus && g_detail != kStakes;
        const bool stickText = g_detail != kLines && !other;       // name (and, unless dimmed, height / cut)
        const bool stickFull = focus || g_detail == kStakes;
        const bool curveText = focus;
        const bool ringText = g_detail == kFull || g_detail == kFocus;
        char tag; ImU32 col = mapview::FeatureCol(ft, &tag);
        const bool dark = col == IM_COL32(40, 40, 40, 255);               // black sticks: a light edge and label
        const ImU32 edge = dark ? IM_COL32(235, 235, 235, 200) : halo;
        const size_t n = ft.pts.size(), rn = stake::Ring(ft);         // a pad: its outline (rn), sticks inside after it
        const size_t nLegs = ft.unlinked ? 0 : ((ft.pad || ft.closed) && rn > 2 ? rn : (rn ? rn - 1 : 0));   // a loop road closes too
        // the legs: the outline (pad) or chain (road); a trimmed pad (pad max edge m): its kept triangles' outline
        std::vector<padtrim::Edge> legE, innerE;
        if (stake::Trimmed(ft)) padtrim::Edges(ft.tri, &legE, &innerE);
        else for (size_t i = 0; i < nLegs; i++) legE.push_back({int(i), int((i + 1) % rn)});
        const size_t legs = legE.size();
        // the design line, then a label for each leg: length and slope (rise over run, + uphill in stick order)
        if (ft.pad) DrawPadOutline(dl, v, site, ft, legE, fidx, fidx == selF, other, col, edge, yOff);
        else for (size_t i = 0; i < legs; i++) {
            const auto& a = ft.pts[legE[i].first]; const auto& b = ft.pts[legE[i].second];
            if (other) { Line3(dl, v, a, a.y + yOff, b, b.y + yOff, Col(edge, 0.5f), 3 * k); Line3(dl, v, a, a.y + yOff, b, b.y + yOff, Col(col, 0.55f), 1.5f * k); continue; }
            Line3(dl, v, a, a.y + yOff, b, b.y + yOff, edge, 5 * k);
            Line3(dl, v, a, a.y + yOff, b, b.y + yOff, col, 2.5f * k);
        }
        if (!ft.pad && !ft.unlinked && !ft.pts.empty() && (ft.tieStartId || ft.tieEndId)) {
            auto drawTie3 = [&](uint32_t anchorId, const stake::P& endPt) {
                size_t afi = 0, api = 0;
                if (!FindAnchorInDesign(ft.area, fidx, anchorId, &afi, &api)) return;
                const auto& a = g_design.f[afi].pts[api];
                if (other) { Line3(dl, v, a, a.y + yOff, endPt, endPt.y + yOff, Col(edge, 0.5f), 3 * k); Line3(dl, v, a, a.y + yOff, endPt, endPt.y + yOff, Col(col, 0.55f), 1.5f * k); }
                else { Line3(dl, v, a, a.y + yOff, endPt, endPt.y + yOff, edge, 5 * k); Line3(dl, v, a, a.y + yOff, endPt, endPt.y + yOff, col, 2.5f * k); }
            };
            drawTie3(ft.tieStartId, ft.pts.front());
            drawTie3(ft.tieEndId, ft.pts.back());
        }
        if (stake::Trimmed(ft) && g_detail != kStakes && !other)                  // a trimmed pad's inside edges, faint
            for (auto& e : innerE) Line3(dl, v, ft.pts[e.first], ft.pts[e.first].y + yOff, ft.pts[e.second], ft.pts[e.second].y + yOff, Col(col, 0.45f), 1.5f * k);
        else if (stake::HasInteriorPadPoints(ft) && g_detail != kStakes && !other)
            for (auto& t : ft.tri) for (int e = 0; e < 3; e++) {
                const int i = t[e], j = t[(e + 1) % 3];
                if (i < int(rn) && j < int(rn) && (j == (i + 1) % int(rn) || i == (j + 1) % int(rn))) continue;   // the outline
                Line3(dl, v, ft.pts[i], ft.pts[i].y + yOff, ft.pts[j], ft.pts[j].y + yOff, Col(col, 0.45f), 1.5f * k);
            }
        if (!other && (!g_independent || g_detail != kLines))
            DrawPosts(dl, v, site, now, ft, base, n, selected, stickText, stickFull, g_detail == kFull ? 60 : 40, yOff);
        for (size_t i = 0; i < legs && legText; i++) {
            const auto& a = ft.pts[legE[i].first]; const auto& b = ft.pts[legE[i].second];
            const double mx = (a.x + b.x) * 0.5, my = (a.y + b.y) * 0.5 + yOff, mz = (a.z + b.z) * 0.5;
            ImVec2 s; double d;
            if (!v.Point(mx, my, mz, &s, &d) || d > (g_detail == kFull ? 90 : 40)) continue;
            double run = std::hypot(b.x - a.x, b.z - a.z), slope = run > 0.01 ? (b.y - a.y) / run * 100 : 0;
            const turn::Band band = turn::Classify(slope, g_grades);   // works / at your own risk / too steep
            auto line = mapview::LegReading(run, slope, band, fMono, "  ");
            Font f(line.font, kSmall);
            LabelAt(dl, ImVec2(s.x, s.y + 4 * k), mx, my, mz, s, band == turn::Works ? IM_COL32(235, 235, 235, 255) : mapview::BandColWorld(band), line.text.c_str(), wlbl::Leg);
        }
        // the road's alignment: tangents and PC-PT arcs in yellow, numbered rings where the real road's sticks go
        // (filled once another colour's stick stands on one), and each bend's radius and state at its PI
        if (!al && focus && !ft.pad && !ft.unlinked && ft.pts.size()>=2)
            DrawStraightRibbon(dl,v,site,fidx,yOff);
        if (al && (g_detail == kFull || (g_detail == kFocus && !other))) {   // stakes / lines / focus's other colours: no curves
            const bool yel = ft.area == 2 || stake::Lower(ft.name).find("yellow") != std::string::npos;
            const ImU32 cc = yel ? IM_COL32(250, 250, 250, 230) : IM_COL32(255, 215, 30, 235);
            DrawCentreline(dl, v, padJoin ? g_proj.d.f[fidx].pts : al->path, false, cc, yOff);
            for (auto& r : al->rings) {
                const double ry = r.p.y + yOff;
                ImVec2 sp; double dd;
                if (!v.Point(r.p.x, ry, r.p.z, &sp, &dd) || dd > (g_detail == kFull ? 150 : 60)) continue;
                bool taken = false;
                for (auto& of : g_design.f) if (&of != &ft) for (auto& q : of.pts) if (std::hypot(q.x - r.p.x, q.z - r.p.z) < 0.3) taken = true;
                dl->AddCircle(sp, 6 * k, halo, 16, 3.5f * k);
                if (taken) dl->AddCircleFilled(sp, 5 * k, cc, 16); else dl->AddCircle(sp, 6 * k, cc, 16, 2 * k);
                TagWorld(r.p.x, ry, r.p.z, sp);
                if (!ringText || dd > (g_detail == kFull ? 60 : 25)) continue;
                char t[48];
                if (curveText) snprintf(t, sizeof t, "%d%s%s  %.2f", r.num, r.tag.empty() ? "" : " ", r.tag.c_str(), readout::Length(r.p.y));
                else snprintf(t, sizeof t, "%d  %.2f", r.num, readout::Length(r.p.y));   // another colour's ring: number and height to set
                Font f(fMono, kSmall); LabelAt(dl, ImVec2(sp.x, sp.y + 8 * k), r.p.x, ry, r.p.z, sp, cc, t, wlbl::Ring);
            }
            const size_t ai = size_t(al - g_align.data());
            if (ai < g_bank.size()) {
                DrawBank(dl, v, site, g_bank[ai], *al, curveText, yOff);   // the road's edges, its banks
                // Proposed vertical grade-break transitions: smoothed centreline curve in cyan with end ticks
                const bank::Surface& bs = g_bank[ai];
                const ImU32 vcol = IM_COL32(45, 225, 225, 235);
                for (const auto& gb : bs.grades) {
                    const double s0 = std::max(bs.roadStart, gb.station - gb.half);
                    const double s1 = std::min(bs.roadEnd, gb.station + gb.half);
                    if (s1 - s0 < 0.05) continue;
                    const int segs = std::clamp(int(std::ceil((s1 - s0) / 0.5)), 4, 48);
                    double px = 0, pz = 0, py = 0; bool haveP = false;
                    for (int kseg = 0; kseg <= segs; kseg++) {
                        const double st = s0 + (s1 - s0) * kseg / segs;
                        double x, z, y, tx, tz;
                        if (!bank::At(bs, st, &x, &z, &y, &tx, &tz)) continue;
                        y += yOff;
                        if (haveP) {
                            Line3(dl, v, {px, pz, py}, py, {x, z, y}, y, halo, 5 * k);
                            Line3(dl, v, {px, pz, py}, py, {x, z, y}, y, vcol, 2.5f * k);
                        }
                        if (kseg == 0 || kseg == segs) {
                            Line3(dl, v, {x, z, y}, y - 0.15, {x, z, y}, y + 0.35, halo, 4 * k);
                            Line3(dl, v, {x, z, y}, y - 0.15, {x, z, y}, y + 0.35, vcol, 2 * k);
                        }
                        px = x; pz = z; py = y; haveP = true;
                    }
                    if (curveText) {
                        double mx, mz, my, mtx, mtz; ImVec2 sp; double dd;
                        if (bank::At(bs, gb.station, &mx, &mz, &my, &mtx, &mtz) &&
                            v.Point(mx, my + yOff + 0.45, mz, &sp, &dd) && dd <= 90) {
                            auto line = l10n::Format(l10n::WorldVertical, fMonoBold,
                                {mapview::PreviewNumber(readout::Length(2 * gb.half), "%.1f"), readout::Unit()});
                            Font f(line.font, kSmall); LabelAt(dl, ImVec2(sp.x, sp.y - 12 * k), mx, my + yOff + 0.45, mz, sp, vcol, line.text.c_str(), wlbl::VTrans);
                        }
                    }
                }
            }
            for (auto& b : al->bends) {
                if (b.st == align::Straight || !curveText) continue;
                const double py = b.pi.y + yOff;
                ImVec2 sp; double dd;
                if (!v.Point(b.pi.x, py, b.pi.z, &sp, &dd) || dd > 120) continue;
                const bool tight = (b.st == align::Ok || b.st == align::Reduced) && turn::TooTight(g_vehicle, b.R);   // the design vehicle can't drive it
                const ImU32 sc = b.st == align::Ok && !tight ? IM_COL32(90, 220, 100, 255) : b.st == align::Reduced && !tight ? IM_COL32(255, 165, 40, 255) : IM_COL32(255, 90, 80, 255);
                const auto line = l10n::Compose(fMonoBold, [&](l10n::Sentence& tr) {
                    auto angle = mapview::PreviewNumber(b.delta * 180 / align::kPi, "%.0f");
                    if (b.st != align::Ok && b.st != align::Reduced) return tr(l10n::WorldNoCurve, {angle});
                    auto curve = tr(l10n::WorldRadius, {angle, mapview::PreviewNumber(readout::Length(b.R), "%.1f"),
                                                        mapview::PreviewNumber(readout::Length(b.L), "%.1f")});
                    return tight ? tr(l10n::WorldBelow, {curve, mapview::PreviewNumber(readout::Length(turn::MinRadius(g_vehicle)), "%.1f")}) : curve;
                });
                const int group = NewLabelGroup();                          // the bend and its note together
                { Font f(line.font, kSmall); LabelAt(dl, ImVec2(sp.x, sp.y + 10 * k), b.pi.x, py, b.pi.z, sp, sc, line.text.c_str(), wlbl::Bend, 0, group); }
                if (!b.note.empty() && dd < (g_detail == kFull ? 60 : 30)) {
                    auto note = mapview::BendExplanation(b.note, fMono);
                    Font f(note.font, kSmall);
                    LabelAt(dl, ImVec2(sp.x, sp.y + 27 * k), b.pi.x, py, b.pi.z, sp, sc, note.text.c_str(), wlbl::Bend, 1, group);
                }
            }
        }
    }
    // The final pass is still a working surface. Its grid coincides with the design.
    if (!RoadsOnly() && g_pass.Ready() && g_pass.working) {
        const double offset = g_pass.plan.Offset();
        for (const auto& line : g_pass.scan.lines) {
            if (g_worldHide.Has(line.area)) continue;
            const auto& a = line.a; const auto& b = line.b;
            if (std::max(std::abs(a.x-v.e[0]),std::abs(a.z-v.e[2])) > 160 &&
                std::max(std::abs(b.x-v.e[0]),std::abs(b.z-v.e[2])) > 160) continue;
            Line3(dl,v,{a.x,a.z,a.y},a.y+offset,{b.x,b.z,b.y},b.y+offset,IM_COL32(38,235,255,235),2*k);
        }
    }
    PlaceWorldLabels(dl);
    dl->ChannelsMerge(); g_lblOn = false;
}
// Keep only the active target above the depth pass. Use the true design
// elevation, even below ground, and leave hidden elements and the HUD alone.
static void DrawSelectionTarget(const View& v, size_t selected, double yOff) {
    if (RoadsOnly()) return;
    size_t fi,pi;
    if (!g_design.At(selected,&fi,&pi)) return;
    const auto& ft=g_design.f[fi];
    if (g_worldHide.Has(ft.area) || (!g_pass.finished && g_pass.Includes(fi))) return;
    const auto& q=ft.pts[pi];
    ImVec2 p;
    if (!v.Point(q.x,q.y+yOff,q.z,&p)) return;
    using namespace paper;
    auto* dl=ImGui::GetBackgroundDrawList();
    const float k=S();
    const ImU32 bright=IM_COL32(255,244,114,255);
    for (int pass=0;pass<2;++pass) {
        const auto colour=pass ? bright : IM_COL32(12,16,19,240);
        const float w=(pass ? 2.f : 4.5f)*k;
        dl->AddCircle(p,8*k,colour,24,w);
        for (float sign : {-1.f,1.f}) {
            dl->AddLine({p.x+sign*5*k,p.y},{p.x+sign*17*k,p.y},colour,w);
            dl->AddLine({p.x,p.y+sign*5*k},{p.x,p.y+sign*17*k},colour,w);
        }
    }
    Font f(fMonoBold,kSmall);
    char tag; mapview::FeatureCol(ft,&tag);
    const auto label=(ft.elementId ? ft.Code()+"." : std::string(1,tag))+std::to_string(q.n ? q.n : int(pi+1));
    const auto ts=ImGui::CalcTextSize(label.c_str());
    const float x=p.x+24*k+ts.x<v.w ? p.x+22*k : p.x-22*k-ts.x;
    DrawLabelBox(dl,ImGui::GetFont(),ImGui::GetFontSize(),{x,p.y-ts.y*.5f},bright,label.c_str(),ts);
}

// With Hold Grade on, tracking starts at the game's grade offset. Draw the road where the blade cuts.
static double TrackingOffset() {
    const auto s = contour::active.load();
    return g_follow && s && s->stopped == contour::Stop::None ? s->gameOffset : 0;
}
static void DrawWorld(uintptr_t site, size_t selected) {
    const size_t ns = g_design.Stakes();
    if (!ns) { worlddepth::Publish(); return; }
    ImGuiIO& io = ImGui::GetIO();
    View v; if (!MakeView(site, io.DisplaySize.x, io.DisplaySize.y, &v)) { g_worldNoCam = true; worlddepth::Publish(); return; }
    g_worldNoCam = false;
    const double yOff = g_independent ? TrackingOffset() : ZeroTrial() ? 0 : worlddepth::ActiveGradeOffset(ml, site);
    if (g_worldDepth && worlddepth::ready.load()) {
        const uintptr_t state = g_live && g_areas ? gfn::SiteFor(g_areas) : site;
        static thread_local std::vector<worlddepth::Vertex> tagScratch;
        worlddepth::Builder builder(v.e, state, io.DisplaySize, &tagScratch);
        g_worldDepthBuild = &builder;
        DrawWorldScene(&builder.list, v, site, selected, yOff);
        g_worldDepthBuild = nullptr;
        if (builder.Finish()) { DrawSelectionTarget(v,selected,yOff); return; }
        worlddepth::Publish();
    } else {
        worlddepth::Publish();
    }
    DrawWorldScene(ImGui::GetBackgroundDrawList(), v, site, selected, yOff);
    DrawSelectionTarget(v,selected,yOff);
}

// every key of the mod, as the player's settings have them now
static constexpr float kKeysCardW = 900;
static float KeysCardTop(float noticeBottom) {
    // NoticeBottom covers startup notices only. The loader draws its toast
    // after the mod frame at y=90 with 26 units of padding around one line.
    // Leave the band free even between messages so the key rows stay put.
    const float k = paper::S();
    const float toastBottom = (90 + 26 + paper::kCaps) * k;
    return std::ceil(std::max(noticeBottom, toastBottom) + 12 * k);
}
using RadialMouse = mapview::KeyMousePreset;
static RadialMouse RadialPreset() {
    return mapview::KeyMouse(stake::Lower(datadir::Trim(SettingStr("radial mouse"))));
}
static std::string KeyCardBinding(const char* name, const char* fixed, bool shift) {
    return mapview::KeyLabel(fixed ? std::string(fixed) : BoundKeys(name,true), shift);
}
// Card sizes in UI units. An area is one heading band and its rows.
static constexpr float kKeyHeadH = 25, kKeyRowH = 20, kKeyAreaGap = 14, kKeyColumnGap = 26;
struct KeySlot {
    int page, column;
    float y;
    int area, row; // row -1 is the area's heading
};
// Keeps each area whole. One taller than a column continues under a repeated heading.
static std::vector<KeySlot> KeyCardLayout(const std::vector<std::vector<float>>& areas, int columns, float height) {
    std::vector<KeySlot> out;
    int page = 0, column = 0;
    float y = 0;
    auto next = [&] { y = 0; if (++column == columns) { column = 0; ++page; } };
    for (int a = 0; a < int(areas.size()); ++a) {
        const auto& rows = areas[a];
        float whole = kKeyHeadH;
        for (float h : rows) whole += h;
        if (y > 0) {
            // An oversized area may start here if a few rows still fit.
            const float need = whole <= height ? whole : kKeyHeadH + 3*kKeyRowH;
            if (y + kKeyAreaGap + need > height) next(); else y += kKeyAreaGap;
        }
        out.push_back({page,column,y,a,-1});
        y += kKeyHeadH;
        for (int r = 0; r < int(rows.size()); ++r) {
            if (r && y + rows[r] > height) {
                next();
                out.push_back({page,column,y,a,-1});
                y += kKeyHeadH;
            }
            out.push_back({page,column,y,a,r});
            y += rows[r];
        }
    }
    return out;
}
static void KeysCard(float x, float y) {
    using namespace paper;
    const float k = S();
    const float displayWidth = ImGui::GetIO().DisplaySize.x;
    const float width = std::min(kKeysCardW * k, std::max(1.f, displayWidth - 16 * k));
    x = std::clamp(x, 0.f, std::max(0.f, displayWidth - width));
    mapview::MapInput in;
    in.independent = g_independent;
    in.isMultiplayer = mpown::g_online;
    in.keyMouse = RadialPreset();
    struct Entry { const char* action; std::string binding; bool stacked = false; };
    struct Area { const char* name; std::vector<Entry> rows; };
    std::vector<Area> areas;
    const char* group = "";
    for (const auto& spec : mapview::kKeySpecs) {
        if (*spec.group) group = mapview::KeySpecGroup(spec.group,in);
        if (spec.menu && std::find(g_commandKeys.begin(),g_commandKeys.end(),&spec)==g_commandKeys.end()) continue;
        if (!mapview::ShowKeySpec(spec,in)) continue;
        if (!spec.setting && spec.mousePreset != RadialMouse::Right) continue;
        auto key = KeyCardBinding(spec.setting,spec.setting ? nullptr : spec.defaultKey,spec.shift);
        if (spec.menu && key == "none") continue;
        if (areas.empty() || strcmp(areas.back().name,group)) areas.push_back({group,{}});
        areas.back().rows.push_back({mapview::KeySpecAction(spec,in),std::move(key)});
    }
    // The card is click-through, so page it instead of scrolling. The action is on
    // the left and its binding on the right. A pair too wide for one line stacks.
    const float pad = 14*k, inset = 7*k;
    const int columns = width >= 700*k ? 2 : 1;
    const float cell = std::floor((width - 2*pad - (columns-1)*kKeyColumnGap*k)/columns);
    std::vector<std::vector<float>> heights;
    for (auto& area : areas) {
        auto& out = heights.emplace_back();
        for (auto& entry : area.rows) {
            const auto label = l10n::Caption(entry.action,fBold);
            float w;
            { Font f(label.font,kSmall); w = ImGui::CalcTextSize(label.text).x; }
            { Font f(fMonoBold,kMono); w += ImGui::CalcTextSize(entry.binding.c_str()).x; }
            entry.stacked = w + 2*inset + 14*k > cell;
            out.push_back(entry.stacked ? 2*kKeyRowH - 3 : kKeyRowH);
        }
    }
    const float height = std::max(kKeyHeadH + kKeyRowH,(ImGui::GetIO().DisplaySize.y-y)/k - 100);
    const auto slots = KeyCardLayout(heights,columns,height);
    const int pages = slots.empty() ? 1 : slots.back().page+1;
    g_keyPage = (g_keyPage%pages + pages)%pages;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad,10*k));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8*k,0));
    if (mapview::BeginKeysCard(ImVec2(x,y),width)) {
        auto* dl = ImGui::GetWindowDrawList();
        const auto wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dl->PushClipRectFullScreen(); Paper(dl,wp,ImVec2(wp.x+ws.x,wp.y+ws.y)); dl->PopClipRect();
        { Font f(fBlack,kSection); l10n::ShowLine(g_independent ? l10n::UiCardPoints : l10n::UiCardKeys,{SD_BETA_LABEL}); }
        {
            Font f(fBold,kCaps);
            ImGui::Text("%d / %d    < %s    %s >    |    Map > Settings > Controls & bindings",
                        g_keyPage+1,pages,CurrentKey("key card previous").c_str(),CurrentKey("key card next").c_str());
        }
        Rule();
        ImVec2 origin = ImGui::GetCursorScreenPos();
        origin.y += 5*k;
        // Centred on the line at y. Text wider than the room given shrinks to fit.
        auto text = [&](const char* s, ImFont* face, float px, ImU32 ink, float left, float right, float top, float lineH, bool alignRight) {
            Font font(face,px);
            const float room = std::max(1.f,right-left), full = ImGui::CalcTextSize(s).x;
            const float scale = full > room ? room/full : 1.f;
            const float size = ImGui::GetFontSize()*scale;
            const float tx = alignRight ? right-full*scale : left;
            ImGui::SetCursorScreenPos({tx,top});
            if (ImGui::GetCurrentContext()->LogEnabled) ImGui::LogText("%s\n",s);
            dl->AddText(ImGui::GetFont(),size,{tx,top+std::floor((lineH-size)*.5f)},ink,s);
            return full*scale;
        };
        float bottom = 0;
        for (const auto& slot : slots) {
            if (slot.page != g_keyPage) continue;
            const auto& area = areas[slot.area];
            const float left = origin.x+slot.column*(cell+kKeyColumnGap*k), right = left+cell;
            const float top = origin.y+slot.y*k, rowH = kKeyRowH*k;
            if (slot.row < 0) {
                const float band = (kKeyHeadH-4)*k;
                dl->AddRectFilled({left,top},{right,top+band},kInk);
                const auto title = l10n::Caption(area.name,fBlack);
                text(title.text,title.font,kCaps,IM_COL32(240,226,180,255),left+inset,right-inset,top,band,false);
                bottom = std::max(bottom,slot.y+kKeyHeadH);
                continue;
            }
            const auto& entry = area.rows[slot.row];
            const float rowHeight = heights[slot.area][slot.row];
            const auto label = l10n::Caption(entry.action,fBold);
            const ImU32 keyInk = entry.binding=="none" ? kMuted : kInk;
            const float w = text(label.text,label.font,kSmall,kInk,left+inset,right-inset,top,rowH,false);
            const float keyTop = entry.stacked ? top+(kKeyRowH-3)*k : top;
            const float kw = text(entry.binding.c_str(),fMonoBold,kMono,keyInk,left+inset,right-inset,keyTop,rowH,true);
            if (!entry.stacked) Leader(dl,left+inset+w+6*k,right-inset-kw-6*k,top+rowH*.68f);
            bottom = std::max(bottom,slot.y+rowHeight);
        }
        ImGui::SetCursorScreenPos(origin);
        ImGui::Dummy(ImVec2(width-2*pad,bottom*k));
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

// ------------------------------------------------------------------ the map window (mapview.h): plan view, contours,
// design, curves, sticks; a click selects a stake. The mouse is freed while it is open.
static bool g_fpOpen = false;
static void MapMouse() {
    const bool inspecting = inspector::panel.machine && !inspector::panel.compact;
    bool want = g_mapOpen || g_machinePicker || inspecting || mpown::PanelOpen() || g_fpOpen || vehicle_wizard::ui.Editing();
#ifdef SURVEY_CREW_LAB
    want = want || crewlab::open;
#endif
    if (want != g_mapFree) { g_mapFree = want; ml->FreeMouse(MOD, want ? 1 : 0); }
}
// the sticks a batch event names, as they are now: found by (colour, id), never by index; locked colours left out
static std::vector<selection::Found> BatchSticks(const std::vector<selection::StickRef>& refs, unsigned locked, int* lockedOut = nullptr) {
    std::vector<selection::Found> f = selection::Resolve(g_design, refs), out;
    int skipped = 0;
    for (auto& x : f) {
        if (x.idx < 0 || x.ref.area < 0 || x.ref.area > 7) continue;      // not a game stick
        if ((locked >> x.ref.area) & 1) { skipped++; continue; }
        out.push_back(x);
    }
    if (lockedOut) *lockedOut = skipped;
    return out;
}
// every stick of all 8 colours that is not in the batch, where it is now: what a batch move keeps its gap from
static std::vector<gap::Pt> OthersExcept(const std::vector<selection::Found>& batch) {
    std::vector<gap::Pt> out;
    Area a[8] = {};
    if (!g_areas || !EditAreas(g_areas, a, true)) return out;
    for (int ar = 0; ar < 8; ar++)
        for (size_t k = 0, n = (a[ar].e - a[ar].b) / 24; k < n; k++) {
            stake::Stick s{};
            if (!PeekStick((stake::Stick*)a[ar].b + k, &s)) continue;
            bool in = false;
            for (auto& m : batch) if (m.ref.area == ar && m.ref.id == s.id) { in = true; break; }
            if (!in) out.push_back({s.x, s.z});
        }
    return out;
}
// the selected stick stays selected after an edit that re-sorts a road
static void KeepSelected() {
    size_t fi, pi;
    if (g_design.At(g_stake, &fi, &pi) && g_design.f[fi].area >= 0) { g_pickArea = g_design.f[fi].area; g_pickId = g_design.f[fi].pts[pi].id; }
}
// a batch move: every stick by (dx, dz) as one undo step, refused as a whole when one would land within the game's gap of
// a stick outside the batch, or off the map
static void MoveMany(const std::vector<selection::StickRef>& refs, double dx, double dz) {
    if (!CanEdit()) return;
    int lockedN = 0;
    const auto batch = BatchSticks(refs, g_lockedColours, &lockedN);
    if (lockedN) { Say("Move refused: %d stick(s) are in a locked colour", lockedN); return; }
    if (batch.empty() || !std::isfinite(dx) || !std::isfinite(dz)) return;
    DtMap m{}; const bool rect = g_site && DtMapRect(g_site, &m);
    for (auto& s : batch) {
        const double x = s.x + dx, z = s.z + dz;
        if (std::fabs(x) >= 1e5 || std::fabs(z) >= 1e5 || (rect && (x < m.x0 || x > m.x1 || z < m.z0 || z > m.z1))) {
            Say("Move refused: %s %d would leave the map", stake::kStickCol[s.ref.area & 7], g_design.f[s.feature].pts[s.point].n); return;
        }
    }
    const double mg = MinGap();
    const selection::MovePlan plan = selection::PlanMove(batch, dx, dz, OthersExcept(batch), mg);
    if (!plan.ok) {
        const auto& bad = batch[plan.bad];
        Say("Move refused: %s %d would end %.2f %s from another stick (the game keeps sticks %.1f %s apart). Nothing moved",
            stake::kStickCol[bad.ref.area & 7], g_design.f[bad.feature].pts[bad.point].n, readout::Length(plan.dist), readout::Unit(), readout::Length(mg), readout::Unit());
        return;
    }
    const std::string label = undo::Describe("Move", [&] { std::vector<Was> w; for (auto& s : batch) w.push_back({s.ref.area, s.idx, {}}); return w; }());
    int moved = 0;
    {
        UndoGroup g(label.c_str());
        for (size_t k : plan.order) {
            const auto& s = batch[k];
            if (MoveStick(s.ref.area, s.idx, s.x + dx, s.z + dz, NAN, s.ref.id, false, nullptr, nullptr, true)) moved++;
        }
    }
    KeepSelected();
    if (moved == int(batch.size())) Say("%s by dE %+.2f dN %+.2f %s (%.2f %s)", label.c_str(), readout::Length(dx), readout::Length(-dz), readout::Unit(), readout::Length(std::hypot(dx, dz)), readout::Unit());
    else Say("%s: %d of %zu moved (the game's sticks changed under it)", label.c_str(), moved, batch.size());
}
// Rebuild just this colour before editing. A manual road can share it with
// other chains and unlinked sticks. A tie refers to an existing trunk stick,
// so only the physical points on the selected chain belong in the snapshot.
static bool LiveRoad(const stake::Feature& f, undo::Step& snapshot, bool split) {
    if (!g_areas || f.area < 0 || f.area >= 8 || f.pad || f.closed || f.unlinked) return false;
    // Manual paths define the visible chains even if legacy loop metadata also
    // exists. Grading can use that verified chain; splitting stays conservative.
    if (g_loops.on[f.area] && (split || !g_roadPaths.col[f.area].manual)) return false;
    Area areas[8]{};
    if (!EditAreas(g_areas, areas, true)) return false;
    const auto& a = areas[f.area];
    const size_t count = (a.e - a.b) / sizeof(stake::Stick);
    if (!a.mode || !count || (split && count != f.pts.size())) return false;
    std::vector<stake::Stick> sticks(count);
    if (!CopySticks(a, sticks.data())) return false;
    stake::Design live;
    stake::AddArea(live, f.area, false, sticks.data(), count, nullptr, &g_roadPaths.col[f.area]);
    size_t chain = 0;
    std::vector<uint32_t> ids;
    for (const auto& shown : g_design.f) {
        if (shown.area != f.area) continue;
        if (chain >= live.f.size()) return false;
        const auto& now = live.f[chain++];
        if (shown.pad || shown.closed != now.closed || shown.unlinked != now.unlinked ||
            shown.tieStartId != now.tieStartId || shown.tieEndId != now.tieEndId || shown.pts.size() != now.pts.size()) return false;
        for (size_t i = 0; i < shown.pts.size(); ++i) {
            const auto& p = shown.pts[i];
            const auto& q = now.pts[i];
            if (!p.id || p.id != q.id || p.x != q.x || p.z != q.z || p.y != q.y) return false;
            ids.push_back(p.id);
            if (&shown == &f) snapshot.push_back(Removed(f.area, q.idx, sticks[q.idx], 1));
        }
    }
    std::sort(ids.begin(), ids.end());
    return chain == live.f.size() && snapshot.size() == f.pts.size() && ids.size() == count &&
           std::adjacent_find(ids.begin(), ids.end()) == ids.end();
}

static void SplitRoad(const roadtools::Run& run, int dest, const undo::Step& before) {
    const int src = run.road->area;
    const size_t cut = run.first + 1;
    std::string why = roadtools::SplitWhy(run);
    Area areas[8]{};
    if (!gfn::g_edit || !EditAreas(g_areas, areas, true) || dest < 0 || dest >= 8 || Locked(dest) ||
        g_loops.on[dest] || areas[dest].b != areas[dest].e || before.size()-cut > dtools::kMaxSticks)
        why = "Need an empty unlocked colour and live stick editing.";
    // Manual topology cannot be transferred safely by the stick-only split.
    if (why.empty() && g_roadPaths.col[src].manual)
        why = "Cannot split a road with Manual path; its links would not be preserved.";
    if (why.empty() && g_roadPaths.col[dest].manual)
        why = "Destination has saved Manual path data. Choose another empty colour.";
    // Destination metadata may describe a previous road. Source keys must
    // describe the currently visible road, so stale data stays untouched.
    std::map<uint32_t, size_t> positions;
    for (size_t i = 0; i < before.size(); ++i) positions[before[i].old.id] = i;
    bool hasRoadDefault = false;
    double roadDefault = g_roadWidth;
    if (why.empty()) for (const auto& [key, width] : g_roadWidths) {
        const auto [area, a, b] = key;
        if (area == dest) { why = "Destination has saved road width data. Choose another empty colour."; break; }
        if (area != src) continue;
        if (!std::isfinite(width.total) || width.total < settings_spec::kMinRoadWidthM || width.total > settings_spec::kMaxRoadWidthM || !bank::ValidSides(width)) {
            why = "Saved road width is invalid; split would not preserve it."; break;
        }
        const auto ia = positions.find(a), ib = positions.find(b);
        if (ia == positions.end() || ib == positions.end() ||
            (a != b && (ia->second + 1 != ib->second && ib->second + 1 != ia->second))) {
            why = "Saved road width history does not match this road; split would not preserve it."; break;
        }
        if (a == b) {
            if (hasRoadDefault && !(width == roadDefault)) {
                why = "Saved road width defaults disagree; split would not preserve them."; break;
            }
            hasRoadDefault = true;
            roadDefault = width.total;
        }
    }
    for (const auto& s : g_stretches) if (s.area == src || s.area == dest)
        why = "A saved ramp uses this colour. Splitting could lose its marks.";
    for (size_t i = cut; why.empty() && i < before.size(); ++i) {
        const Was& w = before[i];
        if (w.from || w.to) why = "Clear the ramp endpoints first.";
        else why = dtools::SpacingWhy(OtherSticks(src, w.old.id), {}, MinGap(), w.old.x, w.old.z);
    }
    if (!why.empty()) { Say("Split refused: %s", why.c_str()); return; }

    auto pull = [](const Was& w) {
        gfn::StickOp op; op.kind = gfn::kPull; op.area = uint8_t(w.area); op.id = w.old.id;
        return EditOperation(op);
    };
    int untrackedArea = -1;
    auto plant = [&](int area, const Was& w, Was& added) {
        const auto result = PlantStick(area, w.old.x, w.old.z, w.old.mark, added);
        if (result == PlantResult::Untracked) untrackedArea = area;
        if (result != PlantResult::Tracked) return false;
        stake::Stick* ptr;
        BendValues().Write(w, HistoryKey(added));
        if (!StickPtr(area, added.idx, &ptr) || !PokeStick(area, ptr, w.old)) return false;
        const uint32_t id = added.old.id;
        added.old = w.old; added.old.id = id;
        return true;
    };
    undo::Step step;
    std::map<uint32_t, uint32_t> movedIds;
    bool ok = true;
    for (size_t i = cut; i < before.size(); ++i) {
        const Was& w = before[i];
        if (!pull(w)) { ok = false; break; }
        step.push_back(w);
        Was added{};
        ok = plant(dest, w, added);
        if (added.added) step.push_back(added);
        if (!ok) break;
        movedIds[w.old.id] = added.old.id;
        if (i == cut) {
            gfn::StickOp mode; mode.kind = gfn::kMode; mode.area = uint8_t(dest); mode.road = 1;
            EditOperation(mode);
            if (!EditAreas(g_areas, areas, true) || !areas[dest].mode) { ok = false; break; }
        }
    }
    if (!ok) {
        // Roll back in pairs. Keep any refused recovery on the ordinary undo stack.
        undo::Step retry;
        while (!step.empty() && untrackedArea < 0) {
            if (step.back().added) {
                const Was a = step.back(); step.pop_back();
                if (!pull(a)) { retry.push_back(a); retry.push_back(step.back()); step.pop_back(); continue; }
                BendValues().Write(Was{}, HistoryKey(a));
            }
            const Was w = step.back(); step.pop_back();
            Was restored{};
            if (!plant(src, w, restored) && !restored.added) {
                if (untrackedArea >= 0) break; // this source replant may already be back
                retry.push_back(w); continue;
            }
            g_undo.Remap(src, w.old.id, restored.old.id);
            g_redo.Remap(src, w.old.id, restored.old.id);
            if (restored.old.id) RemapRoadWidths(src, w.old.id, restored.old.id);
            BendValues().Write(Was{}, HistoryKey(w));
        }
        if (untrackedArea >= 0) {
            // Keep known changes only. Do not replant over an uncertain
            // destination or repeat an accepted source recovery.
            retry.insert(retry.end(), step.begin(), step.end());
            PushUndo(std::move(retry), "Recover split");
            WarnUntracked("Split", untrackedArea);
        }
        else if (!retry.empty()) { PushUndo(std::move(retry), "Recover split"); Say("Split interrupted: check both colours and use Undo to recover remaining sticks."); }
        else Say("Split refused by game. Previous sticks replanted.");
    } else {
        // Record both sides before changing any width. The same undo step
        // restores the cut link and follows each side's replanted IDs.
        bank::RoadWidths widths;
        for (const auto& [key, value] : g_roadWidths) {
            const auto [area, a, b] = key;
            if (area != src) continue;
            const auto ma = movedIds.find(a), mb = movedIds.find(b);
            if (ma == movedIds.end() && mb == movedIds.end()) continue;
            widths[key] = 0; // moved defaults, moved legs and the severed link
            if (a != b && ma != movedIds.end() && mb != movedIds.end())
                bank::SetLegWidth(widths, dest, ma->second, mb->second, value);
        }
        if (hasRoadDefault) {
            // A side may contain only later extensions with no stored default.
            // Give each new road the same effective default as the original.
            for (size_t i = 0; i < before.size(); ++i) {
                const bool moved = i >= cut;
                const uint32_t id = moved ? movedIds.at(before[i].old.id) : before[i].old.id;
                widths[bank::RoadWidthKey(moved ? dest : src, id, id)] = roadDefault;
            }
        }
        for (const auto& [key, value] : widths) {
            const auto [area, a, b] = key;
            Was state = SegmentWidthState(area, a, b);
            if (state.width != value.total || state.widthShift != value.shift) step.push_back(std::move(state));
        }
        for (const auto& [key, value] : widths) {
            if (value.total > 0) g_roadWidths[key] = value;
            else g_roadWidths.erase(key);
        }
        for (size_t i = cut; i < before.size(); ++i) BendValues().Write(Was{}, HistoryKey(before[i]));
        PushUndo(std::move(step), "Split road");
        Say("Split after #%zu: %zu sticks moved to %s. Undo both sides: %s.", cut, before.size()-cut, stake::kStickCol[dest], KeyOr("undo edit", "Undo").c_str());
    }
    SaveRadii(); SaveBank();
}

static void RoadEdit(const mapview::MapEvent& e) {
    if (!CanEdit()) return;
    const bool split = e.kind == mapview::MapEvent::SplitRoad;
    // A split pulls each stake before replanting it in the new colour. If the
    // host refuses or drops the plant, a guest cannot safely restore the stake.
    if (split && guest_edit::planning) {
        Say("Split refused: a guest split could lose stakes. Ask the host to split the road.");
        return;
    }
    roadtools::Run r;
    const auto why = roadtools::Plan(g_design, e.refs, g_lockedColours, split ? 0 : e.y, r);
    if (!why.empty()) { Say("Road edit refused: %s", why.c_str()); return; }
    // Report the limitation before the live-count check, including a manual
    // branch sharing its colour with other chains or legacy loop metadata.
    if (split && g_roadPaths.col[r.road->area].manual) {
        Say("Split refused: cannot preserve Manual path links when moving sticks to another colour.");
        return;
    }
    if (split && (e.refs.size() != 2 || r.road->pts[r.first].id != e.refs.front().id)) {
        Say("Road order changed. Pick the segment again."); return;
    }
    undo::Step snapshot;
    if (!g_live || !LiveRoad(*r.road, snapshot, split)) { Say("Road changed or unavailable. Select the live sticks again."); return; }
    if (split) { SplitRoad(r, e.area, snapshot); return; }
    std::vector<HeightTo> targets;
    for (size_t i = 1; i < r.heights.size(); ++i) {
        const Was& w = snapshot[r.first+i];
        targets.push_back({w.area, w.idx, w.old.id, r.heights[i]});
    }
    int n = SetHeights(targets, false, "Grade selection");
    KeepSelected();
    Say("Grade %+.3f%% from #%zu in road order: %d height%s changed (game height steps)", e.y, r.first+1, n, n == 1 ? "" : "s");
}

// raise / lower (delta) or level (to) a batch: one undo step
static void ChangeHeights(const std::vector<selection::StickRef>& refs, bool level, double value) {
    if (!CanEdit()) return;
    int lockedN = 0;
    const auto batch = BatchSticks(refs, g_lockedColours, &lockedN);
    if (lockedN) { Say("Edit refused: %d stick(s) are in a locked colour", lockedN); return; }
    if (batch.empty() || (!std::isfinite(value) && !(level && std::isnan(value)))) return;
    std::vector<HeightTo> to;
    const double target = level && std::isnan(value) ? selection::LevelHeight(batch) : value;
    for (auto& s : batch) to.push_back({s.ref.area, s.idx, s.ref.id, level ? target : s.y + value});
    const std::string name = selection::Name(g_design, batch);
    const std::string label = level ? "Level " + name : std::string(value > 0 ? "Raise " : "Lower ") + name;
    const int n = SetHeights(to, false, label);
    if (level) Say("%s to %.2f: %d stick(s) changed", name.c_str(), readout::Length(target), n);
    else Say("%s by %+.2f %s: %d stick(s) changed", name.c_str(), readout::Length(value), readout::Unit(), n);
}
// the map's SNAP TO GROUND: each stick to the current ground under it (the map read it: ys[i] is refs[i]'s), one undo step
static void ToGround(const std::vector<selection::StickRef>& refs, const std::vector<double>& ys) {
    if (!CanEdit()) return;
    int lockedN = 0;
    const auto batch = BatchSticks(refs, g_lockedColours, &lockedN);
    if (lockedN) { Say("Edit refused: %d stick(s) are in a locked colour", lockedN); return; }
    std::vector<HeightTo> to; int off = 0;
    for (auto& s : batch) {
        double y = std::numeric_limits<double>::quiet_NaN();
        for (size_t i = 0; i < refs.size() && i < ys.size(); i++) if (refs[i] == s.ref) { y = ys[i]; break; }
        if (std::isfinite(y)) to.push_back({s.ref.area, s.idx, s.ref.id, y}); else off++;
    }
    if (to.empty()) { Say("Snap to ground: no ground under the selection"); return; }
    const std::string name = selection::Name(g_design, batch);
    const int n = SetHeights(to, false, "To ground " + name);
    if (off) Say("%s to the ground: %d stick(s) changed, %d with no ground left as they were", name.c_str(), n, off);
    else Say("%s to the ground: %d stick(s) changed", name.c_str(), n);
}
// the map's NEW ROAD / NEW PAD: every point of a drawn feature, planted as ONE undo step (one undo pulls them all, redo
// plants them back). Checked first, as the game would refuse them one by one: the colour not locked and a pad / road as
// drawn, 256 sticks a colour, the game's 0.5 m gap from every stick and between the new ones. Roll back refusals where possible.
enum class PlantManyResult { Applied, Refused, Partial };
static PlantManyResult PlantMany(const mapview::MapEvent& e) {
    if (!CanEdit()) return PlantManyResult::Refused;
    if (!g_live || !gfn::g_edit) { Say("New %s: needs live sticks and the game's stick edit", e.road ? "road" : "pad"); return PlantManyResult::Refused; }
    const int area = e.area;
    if (area < 0 || area > 7 || e.pts.empty() || e.pts.size() > size_t(dtools::kMaxSticks)) { Say("New %s: nothing to plant (%zu points)", e.road ? "road" : "pad", e.pts.size()); return PlantManyResult::Refused; }
    const char* col = stake::kStickCol[area];
    if ((g_lockedColours >> area) & 1) { Say("%s is locked: unlock it to draw into it", col); return PlantManyResult::Refused; }
    const int mode = ModeOf(area);                            // 0 pad, 1 road, -1 empty (or unknown)
    const int have = StickCount(area);
    const bool fresh = have == 0;
    if (!fresh && mode >= 0 && mode != (e.road ? 1 : 0)) { Say("%s is a %s: a %s cannot go in it", col, mode ? "road" : "pad", e.road ? "road" : "pad"); return PlantManyResult::Refused; }
    if (!fresh && !e.road) { Say("%s already has sticks: a new pad needs an empty colour", col); return PlantManyResult::Refused; }
    const std::string cap = dtools::CapacityWhy(size_t(have), e.pts.size(), 0);
    if (!cap.empty()) { Say("%s: %s (%zu more would not fit)", col, cap.c_str(), e.pts.size()); return PlantManyResult::Refused; }
    const auto others = OtherSticks(-1, 0);
    const double mg = MinGap();
    std::vector<dtools::PlantPoint> before;
    for (size_t i = 0; i < e.pts.size(); i++) {
        const dtools::PlantPoint& q = e.pts[i];
        if (!std::isfinite(q.x) || !std::isfinite(q.z) || !std::isfinite(q.y)) { Say("New %s refused: point %zu has no height", col, i + 1); return PlantManyResult::Refused; }
        const std::string why = dtools::SpacingWhy(others, before, mg, q.x, q.z);
        if (!why.empty()) { Say("New %s refused, point %zu: %s", col, i + 1, why.c_str()); return PlantManyResult::Refused; }
        before.push_back(q);
    }
    const std::string label = !e.name.empty() && e.name.size() <= 64 ? e.name : dtools::PlantLabel(area, e.road, e.pts.size(), !fresh);
    // Planted straight through the game with the undo entries kept here: nothing touches the user's undo / redo until every
    // point is in, so a refusal can take the others back without clearing redo or evicting an older step.
    undo::Step added;
    size_t planted = 0;
    for (const dtools::PlantPoint& q : e.pts) {
        Was w{};
        const auto result = PlantStick(area, q.x, q.z, q.y, w);
        if (result == PlantResult::Refused) break;
        if (result == PlantResult::Untracked) {
            PushUndo(std::move(added), label);
            WarnUntracked(e.road ? "New road" : "New pad", area); return PlantManyResult::Partial;
        }
        added.push_back(w);
        if (fresh && planted == 0) {                          // a colour's first stick: pad or road as drawn
            gfn::StickOp m; m.area = uint8_t(area); m.kind = gfn::kMode; m.road = e.road ? 1 : 0;
            EditOperation(m);
        }
        planted++;
    }
    if (planted < e.pts.size()) {                             // the game refused one anyway: take back what went in
        std::string stuck; size_t stuckN = 0;
        for (size_t i = added.size(); i-- > 0;) {
            gfn::StickOp op; op.area = uint8_t(area); op.kind = gfn::kPull; op.id = added[i].old.id;
            if (!EditOperation(op)) { stuckN++; if (stuckN <= 3) { if (!stuck.empty()) stuck += ", "; stuck += std::string(col) + " #" + std::to_string(added[i].old.id); } }
        }
        if (stuckN) { g_redo.Clear(); Say("New %s refused at point %zu; %zu point(s) could not be taken back: %s%s. Pull them by hand", col, planted + 1, stuckN, stuck.c_str(), stuckN > 3 ? " and more" : ""); }
        else Say("New %s refused: the game would not take point %zu (too close to a stick, or off the map)%s", col, planted + 1, planted ? "; the others were taken back" : "");
        return stuckN ? PlantManyResult::Partial : PlantManyResult::Refused;
    }
    g_pickArea = area; g_pickId = added.back().old.id;
    PushUndo(std::move(added), label);                        // one step: one undo pulls the whole feature
    Say("%s: %zu sticks planted%s%s (undo the whole %s: %s)", label.c_str(), planted, e.value.empty() ? "" : ", ", e.value == "insert" ? "inserted" : e.value.c_str(), e.road ? "road" : "pad", KeyOr("undo edit", "Undo").c_str());
    return PlantManyResult::Applied;
}
static bool BakeError(const std::string& name, const std::string& why, const std::string& hint) {
    g_map.bakeError=name+"  "+why+hint;
    g_map.bakeNameBytes=name.size()+2;
    const std::string detail = "Bake " + name + ": " + why + hint;
    // Loader 4.1.7 renders API toasts through its 96-byte HUD buffer.
    if (!g_mapOpen) ml->Toast(mapview::BakeNotice(name,detail,hint,96).c_str());
    KeepNotice(mapview::BakeNotice(name,detail,hint,sizeof g_hud.msg).c_str());
    ml->Log(MOD,"%s",detail.c_str());
    return false;
}

// Also check the other colours before switching sources. PlantMany
// repeats this check just before planting in case game stakes changed.
static bool BakeSpacing(const mapview::MapEvent& copy, const std::vector<gap::Pt>& existing,
                        const std::vector<int>& colours, double minGap, std::string& why) {
    g_map.bakeFault.clear();
    g_map.bakeSpacingPairs=true;
    for (size_t i=0; i<copy.pts.size(); ++i) {
        const auto& p=copy.pts[i];
        for (size_t hit=0;hit<existing.size();++hit) {
            const double distance=std::hypot(existing[hit].x-p.x,existing[hit].z-p.z);
            if (distance>=minGap) continue;
            if (g_map.bakeFault.empty())
                why=stake_convert::Spacing("Bake point #"+std::to_string(i+1)+" and the marked "+
                    stake::kStickCol[colours[hit]]+" game stake",distance,minGap);
            g_map.bakeFault.push_back({p.x,p.z,p.y});
            g_map.bakeFault.push_back({existing[hit].x,existing[hit].z,p.y});
        }
    }
    return g_map.bakeFault.empty();
}

static bool GamePadPoints(const stake::Feature& pad, mapview::MapEvent& copy, double minGap, std::string& why,
                          const std::vector<gap::Pt>& existing, bool* bank=nullptr, const bank::Surface* source=nullptr) {
    std::vector<bake::Pt> points;
    bake::Tin tin;
    if (source) {
        if (!stake_convert::RoadPadPoints(pad,*source,source->designWidth,minGap,points,tin,why,
                                          &copy.warning,&g_map.bakeFault,bank,&existing,copy.roadSection)) return false;
        const auto fit=stake_convert::FitRoadEnds(pad,*source,source->designWidth,minGap,existing,points,tin,
                                                  copy.longerEnds,copy.roadSection,&copy.warning);
        copy.endExtension=fit.distance;
        copy.insetEnds=fit.inset;
        copy.canAdjustEnds=fit.more;
        const auto rows=bake::Rows(points);
        for (size_t i=0;i<points.size();++i)
            if ((fit.start && i<rows) || (fit.end && i>=points.size()-rows)) copy.extendedRows.push_back(i);
    } else {
        if (!stake_convert::NativePadPoints(pad,minGap,points,why,&copy.warning,nullptr,nullptr,false,&existing) &&
            !stake_convert::NativePadPoints(pad,minGap,points,why,&copy.warning,&g_map.bakeFault,bank)) return false;
        tin=bake::PadTin(points);
    }
    SetBakeCoverage(copy,points,tin,pad.shapedPad);
    for (const auto& p : points) copy.pts.push_back({p.x, p.z, p.y});
    return true;
}

static bool PrepareGamePad(const stake::Feature& pad, mapview::MapEvent& copy) {
    std::string why;
    std::vector<int> colours;
    const auto existing=OtherSticks(-1,0,&colours);
    const double gap=MinGap();
    if (!GamePadPoints(pad,copy,gap,why,existing) || !BakeSpacing(copy,existing,colours,gap,why))
        return BakeError(copy.name,why);
    return true;
}

static void PlantGameCopy(mapview::MapEvent copy, int expectedColour) {
    if (!g_projectLoaded || !g_fromSticks || !g_areas || !CanEdit() || !ImportReady()) return;
    const int colour = FreeColour();
    if (colour < 0 || colour != expectedColour) { Say("Empty colours changed. Check the pad destination again."); return; }
    copy.area = colour;
    copy.name = "Copy " + copy.name + " to " + stake::kStickCol[colour] + (copy.road ? " road" : " pad");
    PlantMany(copy);
}

static void PlantProjectPad(uint32_t id, int expectedColour) {
    if (!crewpoints::OwnsSave() || !g_projectLoaded || !g_fromSticks || !id || !CanEdit()) return;
    const auto& features = g_editor.project.features;
    auto it = std::find_if(features.begin(), features.end(), [id](const auto& f) { return f.pad && f.elementId == id; });
    if (it == features.end()) { Say("Open the S&D pad again before copying it."); return; }
    mapview::MapEvent copy{mapview::MapEvent::PlantMany};
    copy.name = it->Code();
    if (PrepareGamePad(*it,copy)) PlantGameCopy(std::move(copy),expectedColour);
}

// Issue #45: game stakes -> S&D points. The chosen live colours as a native share (the same
// records File > Export writes), with each stake's bend radius, bank and grade settings.
static stake::Share LiveShare(unsigned mask) {
    stake::Share share;
    std::map<std::pair<int, uint32_t>, int> index;
    int count[8] = {};
    for (size_t fi = 0; fi < g_design.f.size(); ++fi) {
        const auto& ft = g_design.f[fi];
        const int a = ft.area;
        if (a < 0 || a > 7 || !((mask >> a) & 1)) continue;
        if (!ft.pad && ft.closed && ft.pts.size() >= 3 && !g_roadPaths.col[a].manual) share.loop[a] = true;
        for (const auto& q : ft.pts) {
            stake::ShareStick k;
            k.colour = a; k.road = !ft.pad; k.x = q.x; k.z = q.z; k.y = q.y;
            if (!ft.pad) {
                k.r = ChosenR(a, fi, q);
                k.b = ChosenBank(a, fi, q);
                const auto key = BendKey(a, fi, q);
                k.grade = GradeSetting(key);
                k.gradeRadius = GradeRadiusSetting(key);
            }
            if (q.id) index[{a, q.id}] = count[a];
            count[a]++;
            share.sticks.push_back(k);
        }
    }
    for (int a = 0; a < 8; a++) {
        if (!((mask >> a) & 1) || !g_roadPaths.col[a].manual) continue;
        share.manualPath[a] = true;
        auto at = [&](uint32_t id) { auto it = index.find({a, id}); return it != index.end() ? it->second : -1; };
        for (const auto& ft : g_design.f) {
            if (ft.area != a || ft.pad) continue;
            if (ft.unlinked) { for (const auto& q : ft.pts) if (int i = at(q.id); i >= 0) share.unlinked[a].push_back(i); continue; }
            stake::ShareChain chain;
            chain.colour = a; chain.closed = ft.closed;
            chain.tieStart = ft.tieStartId ? at(ft.tieStartId) : -1;
            chain.tieEnd = ft.tieEndId ? at(ft.tieEndId) : -1;
            chain.capStart = ft.capStart; chain.capEnd = ft.capEnd;
            for (const auto& q : ft.pts) if (int i = at(q.id); i >= 0) chain.idx.push_back(i);
            if (!chain.idx.empty()) share.chains.push_back(std::move(chain));
        }
    }
    return share;
}

static bool g_convertLoadTried = false;                     // the import panel tried LoadProject since it opened
// Appends new S&D elements as one S&D history step. Game stakes are not touched.
static bool CanCopyGameStakes() {
    return !g_independent && g_fromSticks && g_live && !g_pruneAt && !coop::viewing &&
           crewpoints::CurrentRole() != crewpoints::Role::None;
}
static void CopyStakesToProject(const mapview::MapEvent& request) {
    if (!g_mapOpen || !g_map.edit || !CanCopyGameStakes()) {
        Say("Copy to S&D: waiting for live game stakes."); return;
    }
    if (g_importBusy || g_clearBusy || guest_edit::run || guest_edit::planning || g_guestBake) {
        Say("Wait for the current stake changes to finish."); return;
    }
    // A project's view-only share survives switching to Game stakes and publishes every save.
    if (crewpoints::sharing) {
        Say("Turn off project sharing in S&D points before making a private copy."); return;
    }
    const bool selectedOnly = request.area == -2;
    unsigned mask = 0;
    for (const auto& r : request.refs) {
        if (r.area < 0 || r.area >= 8 || selectedOnly != (r.id != 0)) return;
        mask |= 1u << r.area;
    }
    if (!mask) { Say("Copy to S&D: choose at least one colour."); return; }
    if (!PrepareProjectMutation() || !LoadProject() || !crewpoints::RoleMatches()) return;
    const stake::Share share = LiveShare(selectedOnly ? 0xff : mask);
    if (share.sticks.empty()) { Say("Copy to S&D: the chosen colours have no stakes."); return; }
    independent::Project source;
    std::string error;
    if (!(selectedOnly ? independent::FromSelectedStakes(g_design, share, request.refs, source, error)
                       : independent::FromStakeShare(share, source, error))) {
        Say("Copy to S&D: %s", error.c_str()); return;
    }
    const size_t copied = selectedOnly ? selection::Index(request.refs).size() : share.sticks.size();
    for (auto& f : source.features) {
        for (int a = 0; a < 8; a++) {
            if (f.name != stake::kStickCol[a]) continue;
            if (!g_names[a].empty()) f.name = g_names[a];
            break;
        }
    }
    mapview::MapEvent e{mapview::MapEvent::Import};
    e.value = independent::Encode(source);
    if (e.value.empty()) { Say("Copy to S&D: the copy is not a valid S&D project."); return; }
    independent::Options opt;
    static_cast<independent::RoadSettings&>(opt) = ProjectSettings();
    opt.allowFork = g_curves;
    const auto view = independent::Design(g_editor.project);
    independent::Ref selected{};
    const size_t before = g_editor.project.features.size();
    if (!g_editor.ApplyWithBytes(view, e, selected, opt, g_undo.Cap(), StoreProject, error)) {
        Say("Copy to S&D: %s", error.c_str()); return;
    }
    crewpoints::RememberOwn();
    DebugAction("debug_project_commit",e);
    // A reused display slot starts visible in S&D points.
    for (size_t i = before; i < g_editor.project.features.size(); ++i) g_projectHide.Set(g_editor.project.features[i].area, false);
    ml->Log(MOD, "convert: copied %zu game stakes (colour mask 0x%02x) into %zu S&D elements", copied, mask,
            g_editor.project.features.size() - before);
    Say("Copied %zu game stakes into %zu new S&D elements. Game stakes are unchanged. In S&D points, Undo removes the copy.",
        copied, g_editor.project.features.size() - before);
}

// Issue #45: S&D points -> game stakes. Up to eight chosen elements, one game colour each,
// planted by the native import: chosen colours are replaced, the rest stay, one undo step.
struct ProjectPlantPreview {
    std::vector<selection::StickRef> picks;
    ImportTargets targets;
    stake::Share source;

    bool Matches(const stake::Share& next) const {
        // ToNative emits one element per colour. Manual chains follow the
        // emitted order, and ground (g) is absent on project conversions.
        for (int a=0; a<8; ++a)
            if (source.loop[a] != next.loop[a] || source.manualPath[a] != next.manualPath[a]) return false;
        return std::equal(source.sticks.begin(), source.sticks.end(), next.sticks.begin(), next.sticks.end(),
            [](const stake::ShareStick& a, const stake::ShareStick& b) {
                return a.colour==b.colour && a.road==b.road && a.x==b.x && a.z==b.z && a.y==b.y &&
                       a.r==b.r && a.b==b.b && a.grade==b.grade && a.gradeRadius==b.gradeRadius;
            });
    }
};
static std::optional<ProjectPlantPreview> g_plantPreview;
static bool BuildProjectElements(const std::vector<selection::StickRef>& refs, stake_convert::Plan& plan,
                                 std::string& preview, ImportTargets* capture) {
    if (g_independent || !g_fromSticks || !SoloSession() || !g_projectLoaded) {
        preview = "Choose Game stakes in solo play with an S&D project."; return false;
    }
    std::vector<stake_convert::Pick> picks;
    unsigned replace = 0;
    for (const auto& r : refs) {
        picks.push_back({r.id, r.area});
        if (r.area >= 0 && r.area < 8) replace |= 1u << r.area;
    }
    Area ar[8]{};
    if (!g_areas || !AreasAt(g_areas, ar, true)) { preview = "The live stakes are not readable just now."; return false; }
    std::vector<gap::Pt> fixed;
    for (int a = 0; a < 8; ++a) {
        if ((replace >> a) & 1) {
            if (capture && !capture->Capture(a, ar[a])) { preview = "The live stakes changed. Try again."; return false; }
            continue;
        }
        for (size_t i = 0, n = (ar[a].e - ar[a].b) / sizeof(stake::Stick); i < n; ++i) {
            stake::Stick s;
            if (!PeekStick((const stake::Stick*)ar[a].b + i, &s)) { preview = "The live stakes changed. Try again."; return false; }
            fixed.push_back({s.x, s.z});
        }
    }
    if (!stake_convert::ToNative(g_editor.project, picks, g_lockedColours, fixed, MinGap(), plan, preview)) return false;
    preview = std::to_string(plan.points) + " stakes. Widths, ramps and locks stay in S&D.";
    for (const auto& note : plan.notes) preview += "\n- " + note;
    return true;
}

static bool PlanProjectElements(const std::vector<selection::StickRef>& refs, stake_convert::Plan& plan, std::string& preview) {
    g_plantPreview.reset();
    ProjectPlantPreview review{refs};
    if (!BuildProjectElements(refs, plan, preview, &review.targets)) return false;
    review.source = plan.share;
    g_plantPreview = std::move(review);
    return true;
}

static void PlantProjectElements(const std::vector<selection::StickRef>& refs, const std::string& reviewed) {
    const auto before = std::exchange(g_plantPreview, std::nullopt);
    if (!CanEdit() || !ImportReady()) return;
    stake_convert::Plan plan;
    std::string preview;
    if (!BuildProjectElements(refs, plan, preview, nullptr)) { Say("Plant in game: %s", preview.c_str()); return; }
    if (!before || before->picks != refs || preview != reviewed || !before->Matches(plan.share)) {
        Say("Plant in game: the plan changed. Review it again."); return;
    }
    if (!PrepareNativeMutation()) return;
    for (const auto& note : plan.notes) ml->Log(MOD, "convert: %s", note.c_str());
    g_impArm = 0; g_impArmedIdx = -1; g_impFile.clear();
    g_imp = std::move(plan.share);
    StartImport(&before->targets);
    if (g_importBusy && !plan.notes.empty())
        Say("Planting %zu stakes from %zu S&D elements. %s%s", plan.points, refs.size(), plan.notes.front().c_str(),
            plan.notes.size() > 1 ? " More notes are in the log." : "");
}

// ---- DT-0433 / DT-0435: Per-site private Saved roads shelf & Recently cleared recovery
static saved_roads::Shelf g_savedShelf;
static std::string g_savedShelfError, g_savedShelfNotice;
static saved_roads::RecoveryReport g_savedRecovery;
static std::string g_savedRecoverySite, g_savedRecoverySave;
static std::optional<saved_roads::ProjectRestorePlan> g_savedProjectPreview;
struct SavedNativePreviewHold {
    saved_roads::NativeRestorePlan plan;
    ImportTargets targets;
};
static std::optional<SavedNativePreviewHold> g_savedNativePreview;
static saved_roads::SavedRoadsInput g_savedRoadsFrame;

static stake::ShareMap CurrentSiteMap() {
    stake::ShareMap here;
    DtMap m{};
    if (g_site && DtMapRect(g_site, &m)) here = {m.w, m.h, m.ox, m.oz, double(m.cell)};
    return here;
}

static bool SampleGroundM(double x, double z, double* y) {
    float g = 0;
    if (!g_site || !DtGround(g_site, float(x), float(z), &g) || !std::isfinite(g)) return false;
    *y = double(g);
    return true;
}

static saved_roads::CaptureMeta MakeCaptureMeta(const std::string& customName) {
    saved_roads::CaptureMeta meta;
    meta.siteSlug = g_atSite;
    meta.saveSlug = g_atSave;
    meta.customName = customName;
    meta.nowUnix = static_cast<int64_t>(std::time(nullptr));
    meta.map = CurrentSiteMap();
    meta.ground = SampleGroundM;
    return meta;
}

static std::string g_savedShelfBytes;
static uintptr_t g_savedRestoreSite = 0;
static ULONGLONG g_savedRestoreUntil = 0;
static void ResetSavedRoadPreviews() {
    g_savedRestoreSite = g_savedRestoreUntil = 0;
    g_savedProjectPreview.reset();
    g_savedNativePreview.reset();
    g_map.savedRoads.CancelPreview();
}

static constexpr size_t kMaxShelfBytes = 16 * 1024 * 1024;
static bool ReadShelfFile(const std::string& path, std::string& bytes) {
    bytes.clear();
    if (path.empty()) return false;
    FILE* f = stake::Open(path, "rb");
    if (!f) return errno == ENOENT && !Exists(path);
    char buffer[16384];
    while (size_t n = fread(buffer, 1, sizeof buffer, f)) {
        bytes.append(buffer,n);
        if (bytes.size() > kMaxShelfBytes) break;
    }
    const bool ok = !ferror(f) && !bytes.empty() && bytes.size() <= kMaxShelfBytes;
    fclose(f);
    return ok;
}

static void SyncSavedRoadsShelf() {
    if (g_savedShelfSite == g_atSite && g_savedShelfSave == g_atSave) return;
    g_savedShelfSite = g_atSite;
    g_savedShelfSave = g_atSave;
    g_savedShelf = {};
    g_savedShelfError.clear();
    g_savedShelfNotice.clear();
    g_savedShelfBytes.clear();
    g_map.savedRoads.removeArmId = 0;
    ResetSavedRoadPreviews();
    const auto path = saved_roads::ShelfPath(SitesDir(),g_atSite);
    if (path.empty()) return;
    std::string why;
    auto wrongSite = [](const auto& roads) {
        return std::any_of(roads.begin(),roads.end(),[](const auto& r){ return r.originSite != g_atSite; });
    };
    if (!ReadShelfFile(path,g_savedShelfBytes) ||
        (!g_savedShelfBytes.empty() && !saved_roads::DecodeShelf(g_savedShelfBytes,&g_savedShelf,&why)) ||
        wrongSite(g_savedShelf.saved) || wrongSite(g_savedShelf.recent)) {
        g_savedShelf = {};
        g_savedShelfError = "Cannot read this site's Saved roads file. Left untouched on disk. " + why;
    }
}

static bool ShelfCurrent() {
    std::string bytes;
    if (g_savedShelfError.empty() && g_atSite == g_savedShelfSite && g_atSave == g_savedShelfSave &&
        ReadShelfFile(saved_roads::ShelfPath(SitesDir(),g_atSite),bytes) && bytes == g_savedShelfBytes) return true;
    g_savedShelfSite.clear();
    ResetSavedRoadPreviews();
    return false;
}

static bool PersistSavedRoadsShelf(std::string& error) {
    saveio::Job j;
    j.kind = saveio::Kind::Write;
    j.path = saved_roads::ShelfPath(SitesDir(),g_atSite);
    j.createOnly = g_savedShelfBytes.empty();
    j.data = saved_roads::EncodeShelf(g_savedShelf);
    ResetSavedRoadPreviews();
    if (j.data.empty() || j.data.size() > kMaxShelfBytes || !ShelfCurrent() || !ExecIo(j,&error)) {
        if (error.empty()) error = "Saved roads file unavailable, full or changed. Reopen the shelf.";
        g_savedShelfSite.clear();
        Say("%s",error.c_str());
        return false;
    }
    g_savedShelfBytes = std::move(j.data);
    return true;
}

// Build a Game stakes Feature enriched with per-save radii, banks and grade overrides.
static bool BuildNativeRoadFeature(int area, stake::Feature& out) {
    if (area < 0 || area >= 8 || std::count_if(g_design.f.begin(),g_design.f.end(),
        [area](const auto& f){ return f.area == area; }) != 1) return false;
    for (size_t fi = 0; fi < g_design.f.size(); ++fi) {
        const auto& ft = g_design.f[fi];
        if (ft.area != area || ft.pad || ft.unlinked || ft.pts.size() < 2) continue;
        out = ft;
        for (auto& q : out.pts) {
            q.r = ChosenR(area, fi, q);
            q.b = ChosenBank(area, fi, q);
            const auto key = BendKey(area, fi, q);
            q.grade = GradeSetting(key);
            q.gradeRadius = GradeRadiusSetting(key);
        }
        return true;
    }
    return false;
}

static void ReportClearedRoads(std::vector<saved_roads::SavedRoad> entries, bool incomplete,
                               saved_roads::RecoveryProblem problem = saved_roads::RecoveryProblem::None) {
    using saved_roads::RecoveryProblem;
    g_savedRecoverySite = g_atSite;
    g_savedRecoverySave = g_atSave;
    g_savedRecovery = {entries.size(), 0, problem, incomplete};
    if (entries.empty() || problem != RecoveryProblem::None) return;
    SyncSavedRoadsShelf();
    if (!saved_roads::ValidSiteSlug(g_atSite) || !g_savedShelfError.empty()) {
        g_savedRecovery.problem = RecoveryProblem::ShelfUnreadable;
        return;
    }
    bool writeFailed = false;
    g_savedRecovery.kept = saved_roads::KeepClearedRoads(g_savedShelf, std::move(entries),
                                                        writeFailed, PersistSavedRoadsShelf);
    if (writeFailed) g_savedRecovery.problem = RecoveryProblem::WriteFailed;
}

static void RecordClearedProjectRoads(const independent::Project& before, const independent::Project& after) {
    std::vector<saved_roads::SavedRoad> entries;
    for (const auto& f : before.features) {
        if (f.pad || f.shapedPad || f.pts.size() < 2) continue;
        const bool stillExists = std::any_of(after.features.begin(), after.features.end(),
            [&](const auto& g) { return g.elementId == f.elementId; });
        if (stillExists) continue;
        saved_roads::SavedRoad entry;
        std::string err;
        if (!saved_roads::CaptureFromProject(before, f.elementId, MakeCaptureMeta(""), entry, err))
            entry = {}; // Count the attempt without publishing an invalid snapshot.
        entries.push_back(std::move(entry));
    }
    ReportClearedRoads(std::move(entries), false);
}

static void StageClearedNativeRoad(int area) {
    stake::Feature road;
    if (!BuildNativeRoadFeature(area,road)) return;
    saved_roads::SavedRoad entry;
    std::string err;
    const auto meta = MakeCaptureMeta("");
    if (!saved_roads::CaptureFromNative(road,g_roadWidths,g_names[area],meta,entry,err)) {
        entry = {};
        entry.originSite = meta.siteSlug;
        entry.originSave = meta.saveSlug;
        entry.originArea = area;
    }
    g_pendingCleared.push_back(std::move(entry));
}

static void FinishClearedNativeRoads(unsigned completeMask, bool incomplete) {
    auto entries = std::exchange(g_pendingCleared,{});
    if (Guest()) return;
    // First reject incomplete colours and stale snapshots, even if live stakes
    // can no longer be read. Then require positive evidence of an empty colour.
    std::erase_if(entries, [&](const auto& road) {
        return !saved_roads::ClearedNativeColour(road, g_atSite, g_atSave, completeMask, 0);
    });
    if (!entries.empty()) {
        Area current[8]{};
        if (!g_areas || !AreasAt(g_areas,current,true)) {
            ReportClearedRoads(std::move(entries), incomplete, saved_roads::RecoveryProblem::StakesUnreadable);
            return;
        }
        const auto occupied = LiveOccupiedMask(current);
        std::erase_if(entries, [&](const auto& road) {
            return !saved_roads::ClearedNativeColour(road, g_atSite, g_atSave, completeMask, occupied);
        });
    }
    ReportClearedRoads(std::move(entries), incomplete);
}

static stake::Design ShelfNativeDesign() {
    stake::Design result;
    for (int area = 0; area < 8; ++area) {
        stake::Feature road;
        if (BuildNativeRoadFeature(area,road)) result.f.push_back(std::move(road));
    }
    return result;
}

static bool ShelfEditable() {
    if (!g_mapOpen || !g_map.edit || coop::viewing || g_follow || g_trial || g_importBusy || g_clearBusy ||
        g_guestBake || guest_edit::run || guest_edit::planning) return false;
    return g_independent ? SoloSession() && g_projectLoaded :
        g_live && g_fromSticks && CurrentToolAccess().EditGameStakes() && !Guest() && !g_atSave.empty();
}

static void FindSavedRoadLive(const mapview::MapEvent& e) {
    SyncSavedRoadsShelf();
    const auto* entry = saved_roads::FindAnyById(g_savedShelf, e.savedRoadId);
    if (!entry) { Say("Saved roads: entry no longer found."); return; }
    saved_roads::LiveMatch match = g_independent
        ? saved_roads::MatchLiveProject(*entry, g_editor.project, g_atSite)
        : saved_roads::MatchLiveNative(*entry, ShelfNativeDesign(), g_roadWidths, g_atSite);
    if (match.status != saved_roads::LiveStatus::Exact && match.status != saved_roads::LiveStatus::Modified) {
        Say("Saved roads: %s is not live in the current source.", entry->name.c_str());
        return;
    }
    // Unhide, select its first point, and zoom without duplicating anything.
    g_map.mapHide.Set(match.area, false);
    g_worldHide.Set(match.area, false);
    size_t offset = 0;
    for (size_t fi = 0; fi < g_design.f.size(); ++fi) {
        const auto& f = g_design.f[fi];
        const bool hit = g_independent ? (f.elementId == match.elementId) : (f.area == match.area && !f.pad);
        if (hit && !f.pts.empty()) {
            g_stake = offset;
            g_map.RememberView();
            g_map.follow = false;
            g_map.multi.clear();
            double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
            for (const auto& q : f.pts) {
                x0 = std::min(x0, q.x); x1 = std::max(x1, q.x);
                z0 = std::min(z0, q.z); z1 = std::max(z1, q.z);
            }
            g_map.cx = (x0 + x1) * 0.5;
            g_map.cz = (z0 + z1) * 0.5;
            g_map.ppm = 320.0 / std::max({x1-x0,z1-z0,8.0});
            Say("Found live road %s (%s).", entry->name.c_str(), match.label.c_str());
            return;
        }
        offset += f.pts.size();
    }
}

static void SaveRoadToShelfAction(const mapview::MapEvent& e) {
    SyncSavedRoadsShelf();
    if (!saved_roads::ValidSiteSlug(g_atSite)) {
        g_savedShelfNotice = "Waiting for the game to identify the site.";
        Say("%s", g_savedShelfNotice.c_str());
        return;
    }
    std::string err;
    if (e.savedRoadRecent && e.savedRoadId != 0) {
        uint64_t newId = 0;
        if (!saved_roads::PromoteRecent(g_savedShelf, e.savedRoadId, e.name, newId, err)) {
            g_savedShelfNotice = err; Say("Saved roads: %s", err.c_str()); return;
        }
        if (!PersistSavedRoadsShelf(err)) { g_savedShelfNotice = err; Say("Saved roads: %s", err.c_str()); return; }
        g_savedShelfNotice = "Moved cleared road to Saved roads.";
        Say("%s", g_savedShelfNotice.c_str());
        return;
    }
    size_t fi = 0, pi = 0;
    if (!g_design.At(g_stake, &fi, &pi) || fi >= g_design.f.size()) {
        g_savedShelfNotice = "Select a road first."; Say("Saved roads: %s", g_savedShelfNotice.c_str()); return;
    }
    saved_roads::SavedRoad entry;
    bool ok = false;
    if (g_independent) {
        ok = saved_roads::CaptureFromProject(g_editor.project, g_design.f[fi].elementId,
                                             MakeCaptureMeta(e.name), entry, err);
    } else {
        stake::Feature road;
        if (!BuildNativeRoadFeature(g_design.f[fi].area, road)) err = "Select a connected Game stakes road.";
        else ok = saved_roads::CaptureFromNative(road, g_roadWidths, g_names[road.area],
                                                 MakeCaptureMeta(e.name), entry, err);
    }
    if (!ok) { g_savedShelfNotice = err; Say("Saved roads: %s", err.c_str()); return; }
    const auto review = std::exchange(g_map.savedRoads.update, saved_roads::UpdateConfirmation{});
    if (!saved_roads::SaveReviewed(g_savedShelf,entry,e.savedRoadId,review,ImGui::GetTime(),err,PersistSavedRoadsShelf)) {
        g_savedShelfNotice = err; Say("Saved roads: %s", err.c_str()); return;
    }
    g_savedShelfNotice = (e.savedRoadId ? "Updated saved road: " : "Saved road: ") + entry.name;
    Say("%s", g_savedShelfNotice.c_str());
}

static unsigned LiveOccupiedMask(Area ar[8]) {
    unsigned mask = 0;
    for (int a = 0; a < 8; ++a) if (ar[a].e > ar[a].b) mask |= 1u << a;
    return mask;
}

static unsigned LiveAllowedMask(int guestPlayer) {
    if (guestPlayer <= 0) return 0xFFu;
    unsigned mask = 0;
    for (int a = 0; a < 8; ++a) if (GuestColourAllowed(a, guestPlayer)) mask |= 1u << a;
    return mask;
}

static void PreviewSavedRoadRestore(const mapview::MapEvent& e) {
    SyncSavedRoadsShelf();
    ResetSavedRoadPreviews();
    const auto* entry = e.savedRoadRecent ? saved_roads::FindRecentById(g_savedShelf, e.savedRoadId)
                                          : saved_roads::FindSavedById(g_savedShelf, e.savedRoadId);
    auto& pv = g_map.savedRoads.preview;
    pv.active = true;
    pv.entryId = e.savedRoadId;
    pv.fromRecent = e.savedRoadRecent;
    pv.toProject = g_independent;
    if (!entry) { pv.ok = false; pv.error = "That saved road is no longer on the shelf."; return; }

    std::string err;
    if (g_independent) {
        saved_roads::ProjectRestorePlan plan;
        const bool canEdit = !MapInView() && SoloSession() && g_projectLoaded;
        if (!saved_roads::PlanProjectRestore(*entry, e.savedRoadRecent, g_editor.project, g_atSite,
                                             CurrentSiteMap(), SampleGroundM, canEdit, e.savedRoadCopy, plan, err)) {
            pv.ok = false; pv.error = err; return;
        }
        pv.ok = true;
        pv.destinationColour = plan.targetSlot;
        pv.confirmUntil = ImGui::GetTime() + 15.0;
        pv.summary = "Restore \"" + plan.roadName + "\" (" + std::to_string(plan.pointCount) +
                     " points) into a new free S&D slot. Existing elements stay untouched; Undo removes it.";
        pv.notes = plan.notes;
        g_savedProjectPreview = std::move(plan);
    } else {
        Area ar[8]{};
        if (!g_live || !g_areas || !AreasAt(g_areas, ar, true)) {
            pv.ok = false; pv.error = "The live game stakes are not readable just now."; return;
        }
        std::vector<gap::Pt> fixed;
        for (int a = 0; a < 8; ++a) {
            for (size_t i = 0, n = (ar[a].e - ar[a].b) / sizeof(stake::Stick); i < n; ++i) {
                stake::Stick st{};
                if (!PeekStick((const stake::Stick*)ar[a].b + i, &st)) {
                    pv.ok = false; pv.error = "The live game stakes changed. Try again."; return;
                }
                fixed.push_back({st.x, st.z});
            }
        }
        const int guestPlayer = GuestBakePlayer();
        const bool isGuest = Guest();
        const bool canEdit = !MapInView() && !g_importBusy && !g_clearBusy && !isGuest;
        if (isGuest) {
            pv.ok = false;
            pv.error = "Only the host can restore saved roads to Game stakes in multiplayer.";
            return;
        }
        const auto live = saved_roads::MatchLiveNative(*entry,ShelfNativeDesign(),g_roadWidths,g_atSite);
        if (live.status == saved_roads::LiveStatus::Exact ||
            (live.status == saved_roads::LiveStatus::Modified && !e.savedRoadCopy)) {
            pv.error = "This road is live. Use Find or explicitly restore a changed road as a copy."; return;
        }
        saved_roads::NativeRestorePlan plan;
        if (!saved_roads::PlanNativeRestore(*entry, e.savedRoadRecent, g_atSite, g_atSave, CurrentSiteMap(),
                                            SampleGroundM, e.area, LiveOccupiedMask(ar), g_lockedColours,
                                            LiveAllowedMask(guestPlayer), fixed, MinGap(), canEdit, false,
                                            plan, err)) {
            pv.ok = false; pv.error = err; return;
        }
        SavedNativePreviewHold hold{plan, ImportTargets{}};
        for (int a=0; a<8; ++a) if (!hold.targets.Capture(a, ar[a])) {
            pv.ok = false; pv.error = "Could not snapshot destination colour. Try again."; return;
        }
        pv.ok = true;
        pv.destinationColour = plan.colour;
        pv.confirmUntil = ImGui::GetTime() + 15.0;
        pv.summary = "Restore \"" + plan.roadName + "\" (" + std::to_string(plan.pointCount) +
                     " stakes) into empty colour " + stake::kStickCol[plan.colour] +
                     ". Existing colours stay untouched; Undo removes it.";
        pv.notes = plan.notes;
        g_savedNativePreview = std::move(hold);
    }
    g_savedRestoreSite = g_site;
    g_savedRestoreUntil = GetTickCount64() + 15000;
}

static void ConfirmSavedRoadRestore(const mapview::MapEvent& e) {
    SyncSavedRoadsShelf();
    const auto& preview = g_map.savedRoads.preview;
    const auto* current = saved_roads::FindAnyById(g_savedShelf,e.savedRoadId);
    if (!current || !preview.active || !preview.ok || !g_site || g_site != g_savedRestoreSite ||
        saved_roads::CheckTerrain(*current,CurrentSiteMap(),SampleGroundM).verdict == stake::Fit::kOther ||
        preview.toProject != g_independent || preview.entryId != e.savedRoadId ||
        preview.fromRecent != e.savedRoadRecent || e.area != preview.destinationColour ||
        GetTickCount64() >= g_savedRestoreUntil) {
        ResetSavedRoadPreviews();
        Say("Saved roads: preview expired. Preview again."); return;
    }
    g_savedRestoreUntil = 0;
    std::string err;
    if (g_independent) {
        const auto plan = std::exchange(g_savedProjectPreview, std::nullopt);
        g_map.savedRoads.CancelPreview();
        if (!plan || plan->entryId != e.savedRoadId || plan->fromRecent != e.savedRoadRecent) {
            g_savedShelfNotice = "Restore cancelled: preview expired. Preview again.";
            Say("%s", g_savedShelfNotice.c_str()); return;
        }
        if (!saved_roads::RevalidateProjectRestore(*plan, g_savedShelf, g_editor.project, g_atSite, err)) {
            g_savedShelfNotice = err; Say("%s", err.c_str()); return;
        }
        mapview::MapEvent apply{mapview::MapEvent::RestoreSavedRoad};
        apply.value = plan->encodedSingleRoad;
        if (ProjectEdit(apply)) {
            g_savedShelfNotice = "Restored saved road \"" + plan->roadName + "\" into a new S&D slot (Undo removes it).";
            Say("%s", g_savedShelfNotice.c_str());
        }
        return;
    }

    const auto hold = std::exchange(g_savedNativePreview, std::nullopt);
    g_map.savedRoads.CancelPreview();
    if (!hold || hold->plan.entryId != e.savedRoadId || hold->plan.fromRecent != e.savedRoadRecent) {
        g_savedShelfNotice = "Restore cancelled: preview expired. Preview again.";
        Say("%s", g_savedShelfNotice.c_str()); return;
    }
    if (!CanEdit() || !ImportReady()) return;
    Area ar[8]{};
    if (!g_areas || !AreasAt(g_areas, ar, true)) { Say("Restore cancelled: live stakes unreadable."); return; }
    for (int a=0; a<8; ++a) {
        const auto& before=hold->targets.groups[a];
        if (!before || before->mode != ar[a].mode || before->points.size() != (ar[a].e-ar[a].b)/sizeof(stake::Stick)) {
            Say("Restore cancelled: live stakes changed."); return;
        }
    }
    std::vector<gap::Pt> fixed;
    for (int a = 0; a < 8; ++a) {
        for (size_t i = 0, n = (ar[a].e - ar[a].b) / sizeof(stake::Stick); i < n; ++i) {
            stake::Stick st{};
            if (!PeekStick((const stake::Stick*)ar[a].b + i, &st) ||
                memcmp(&st,&hold->targets.groups[a]->points[i],sizeof st)) {
                Say("Restore cancelled: live stakes changed."); return;
            }
            fixed.push_back({st.x, st.z});
        }
    }
    const int guestPlayer = GuestBakePlayer();
    const auto* road = saved_roads::FindAnyById(g_savedShelf,e.savedRoadId);
    if (!road) return;
    const auto live = saved_roads::MatchLiveNative(*road,ShelfNativeDesign(),g_roadWidths,g_atSite);
    if (live.status == saved_roads::LiveStatus::Exact ||
        (live.status == saved_roads::LiveStatus::Modified && !e.savedRoadCopy)) {
        Say("Restore cancelled: live road changed. Preview again."); return;
    }
    if (!saved_roads::RevalidateNativeRestore(hold->plan, g_savedShelf, g_atSite, g_atSave,
                                              LiveOccupiedMask(ar), g_lockedColours, LiveAllowedMask(guestPlayer),
                                              fixed, MinGap(), true, err)) {
        g_savedShelfNotice = err; Say("%s", err.c_str()); return;
    }
    if (!PrepareNativeMutation()) return;
    g_impArm = 0; g_impArmedIdx = -1; g_impFile.clear();
    g_imp = hold->plan.share;
    g_pendingSavedNative = hold->plan;
    StartImport(&hold->targets);
    if (!g_importBusy) g_pendingSavedNative.reset();
}

static void DeleteSavedRoadAction(const mapview::MapEvent& e) {
    SyncSavedRoadsShelf();
    if (saved_roads::RemoveFromShelf(g_savedShelf, e.savedRoadId, e.savedRoadRecent)) {
        std::string err;
        if (!PersistSavedRoadsShelf(err)) { g_savedShelfNotice = err; Say("Saved roads: %s", err.c_str()); }
        else { g_savedShelfNotice = "Removed entry from Saved roads shelf."; Say("%s", g_savedShelfNotice.c_str()); }
    }
}

static void BuildSavedRoadsFrameInput(const ToolAccess& access) {
    SyncSavedRoadsShelf();
    auto& out = g_savedRoadsFrame;
    out = {};
    out.siteKnown = saved_roads::ValidSiteSlug(g_atSite);
    out.siteSlug = g_atSite;
    out.loadError = g_savedShelfError;
    if (g_savedRecoverySite == g_atSite && g_savedRecoverySave == g_atSave)
        out.recovery = g_savedRecovery;
    else
        g_savedRecovery = {};
    out.notice = g_savedShelfNotice;
    out.isGuest = !g_independent && access.multiplayer && !access.EditGameStakes();
    out.canRestore = ShelfEditable() && g_savedShelfError.empty();

    if (!g_independent && g_live && g_areas) {
        Area ar[8]{};
        if (AreasAt(g_areas, ar, true)) out.occupiedMask = LiveOccupiedMask(ar);
        out.lockedMask = g_lockedColours;
        out.allowedMask = LiveAllowedMask(GuestBakePlayer());
    }

    size_t fi = 0, pi = 0;
    if (g_design.At(g_stake, &fi, &pi) && fi < g_design.f.size()) {
        const auto& f = g_design.f[fi];
        if (!f.pad && !f.shapedPad && !f.unlinked && f.pts.size() >= 2) {
            out.canSave = out.canRestore && !(g_independent && crew::Foreign(f.elementId));
            if (g_independent) {
                for (const auto& pf : g_editor.project.features) {
                    if (pf.elementId == f.elementId) {
                        out.selectedRoadDefaultName = pf.name.empty() ? pf.Code() : pf.name;
                        break;
                    }
                }
            } else if (f.area >= 0 && f.area < 8) {
                out.selectedRoadDefaultName = g_names[f.area].empty()
                    ? (std::string(stake::kStickCol[f.area]) + " road") : g_names[f.area];
            }
        }
    }

    const auto native = g_independent ? stake::Design{} : ShelfNativeDesign();
    if (out.canSave && fi < g_design.f.size() && !g_savedShelf.saved.empty()) {
        const auto& selected = g_design.f[fi];
        // No terrain reads for the name/target shown in the panel.
        saved_roads::CaptureMeta meta;
        meta.siteSlug = g_atSite; meta.saveSlug = g_atSave;
        saved_roads::SavedRoad live;
        stake::Feature road;
        std::string err;
        const bool captured = g_independent
            ? saved_roads::CaptureFromProject(g_editor.project,selected.elementId,meta,live,err)
            : BuildNativeRoadFeature(selected.area,road) &&
              saved_roads::CaptureFromNative(road,g_roadWidths,g_names[road.area],meta,live,err);
        if (captured) out.update = saved_roads::PlanUpdate(g_savedShelf,live);
    }
    auto fillList = [&](const std::vector<saved_roads::SavedRoad>& src, bool recent,
                        std::vector<saved_roads::SavedRoadRow>& dst) {
        dst.reserve(src.size());
        for (const auto& r : src) {
            saved_roads::SavedRoadRow row;
            row.id = r.id; row.recent = recent; row.name = r.name; row.savedAt = r.savedAt;
            row.originSave = r.originSave;
            row.source = r.source; row.points = r.pointCount; row.lengthM = r.lengthM;
            row.crownPct = r.crownPct; row.maxBankPct = r.maxBankPct; row.closed = r.closed;
            row.hasCustomWidths = r.hasCustomWidths; row.hasLegFalls = r.hasLegFalls;
            row.hadJunctions = r.hadJunctions;
            row.live = g_independent
                ? saved_roads::MatchLiveProject(r, g_editor.project, g_atSite)
                : saved_roads::MatchLiveNative(r, native, g_roadWidths, g_atSite);
            if (row.live.status == saved_roads::LiveStatus::Missing && !g_independent && g_projectLoaded) {
                const auto other = saved_roads::MatchLiveProject(r, g_editor.project, g_atSite);
                if (other.status == saved_roads::LiveStatus::Exact || other.status == saved_roads::LiveStatus::Modified)
                    row.otherSourceHint = "Also live in S&D points (" + other.label + ").";
            }
            dst.push_back(std::move(row));
        }
    };
    fillList(g_savedShelf.saved, false, out.saved);
    fillList(g_savedShelf.recent, true, out.recent);
}

// Whole-element bake retains the fitted strip/pad copy. The selected-point
// command copies authored points in native order, with its own validation.
static bool PrepareSelectedBake(const mapview::MapEvent& request, mapview::MapEvent& copy, std::string& why) {
    stake::Feature selected;
    bool reordered=false;
    if (!stake_convert::SelectedPoints(ShownProject(),request.elementId,request.refs,MinGap(),selected,why,&g_map.bakeFault,&reordered)) return false;
    copy.warning=std::exchange(why,{});
    copy.road=!selected.pad;
    copy.refs=request.refs;
    if (reordered) {
        // Update retries once the live colours are readable, as for Auto subdivide.
        if (ProjectBakeDestination()==-2) { copy.autoDivide=true; return true; }
        return DivideSelectedRoad(selected,copy,why);
    }
    if (selected.pad) {
        std::string warning;
        std::vector<bake::Pt> points;
        if (!stake_convert::NativePadPoints(selected,MinGap(),points,why,&warning)) return false;
        if (!warning.empty()) copy.warning+=" " + warning;
        SetBakeCoverage(copy,points,bake::PadTin(points),false);
        for (const auto& p : points) copy.pts.push_back({p.x,p.z,p.y});
    } else for (const auto& p : selected.pts) copy.pts.push_back({p.x,p.z,p.y});
    return true;
}

// Try again without the road's own earlier bakes: one colour if that is enough, else all of them. Only
// unlocked pads whose every stake stands on the stretch being baked qualify. Confirm removes them.
// Solo only: in a session the older bake may be another player's, and a guest's request only plants.
static bool PrepareRoadPad(const stake::Feature& feature, size_t fi, const mapview::MapEvent& request,
                           mapview::MapEvent& copy, unsigned replace=0);
static bool ReplaceOwnBake(const stake::Feature& feature, size_t fi, const mapview::MapEvent& request,
                           const mapview::MapEvent& blank, mapview::MapEvent& copy, const bank::Surface& surface, double width) {
    stake::Feature strip;
    std::string why;
    Area areas[8]{};
    if (!SoloSession() || ProjectBakeDestination()<0 || !road_strip::Build(surface,width,&strip,&why) || !AreasAt(g_areas,areas,true)) return false;
    std::vector<mapview::MapEvent::Replaced> own;
    std::vector<unsigned> masks;
    unsigned all=0;
    for (int c=0;c<8;++c) {
        const size_t n=(areas[c].e-areas[c].b)/sizeof(stake::Stick);
        if (!n || areas[c].mode!=0 || Locked(c)) continue;
        std::vector<stake::Stick> sticks(n);
        if (!CopySticks(areas[c],sticks.data())) return false;
        std::vector<gap::Pt> at;
        for (const auto& s:sticks) at.push_back({s.x,s.z});
        if (!stake_convert::OwnBake(strip,surface,at)) continue;
        for (const auto& s:sticks) own.push_back({c,s});
        masks.push_back(1u<<c);
        all|=1u<<c;
    }
    if (masks.size()>1) masks.push_back(all);
    const auto fault=g_map.bakeFault;
    const bool pairs=g_map.bakeSpacingPairs;
    for (unsigned mask:masks) {
        auto trial=blank;
        g_map.ClearBakeFault();
        if (!PrepareRoadPad(feature,fi,request,trial,mask) || trial.pts.empty()) continue;
        for (const auto& old:own) if ((mask>>old.colour)&1) trial.replaced.push_back(old);
        g_map.ClearBakeFault();
        copy=std::move(trial);
        return true;
    }
    g_map.bakeFault=fault; g_map.bakeSpacingPairs=pairs;
    return false;
}

// replace: colours to leave out, for a quiet trial by ReplaceOwnBake.
static bool PrepareRoadPad(const stake::Feature& feature, size_t fi, const mapview::MapEvent& request,
                           mapview::MapEvent& copy, unsigned replace) {
    const auto blank=copy;
    if (feature.pad) return false;
    if (auto reason=mapview::RoadBakeBlock(feature,&ShownProject(),g_curves))
        return BakeError(feature.Code(),reason);
    if (g_independent && (g_joinErrors.count(fi) || (fi<g_proj.pads.size() && g_proj.pads[fi]) ||
        (fi<g_proj.forks.size() && g_proj.forks[fi])))
        return BakeError(feature.Code(),"Detach the junction before baking this road.");
    const auto settings=ElementSettings(feature.area);
    auto alignment=independent::RoadAlignment(feature,fi,settings);
    auto surface=independent::RoadSurface(alignment,settings,ShownProject().widths);
    copy.elementId=feature.elementId; copy.name=feature.Code();
    copy.roadStagePreview=true; copy.rough=surface.rough;
    copy.roadSection=request.roadSection; copy.refs=request.refs;
    copy.longerEnds=request.longerEnds;
    const auto whole=surface;
    std::pair<size_t,size_t> span;
    if (!ClipBakeRoad(feature,alignment,surface,copy,&span)) return false;
    stake::Feature strip;
    std::string why;
    if (request.autoDivide) {
        bool conflict=false;
        if (DivideRoad(surface,settings.width,copy,-1,&why,&conflict,false,replace)) return true;
        // The split planner cannot avoid an existing stake at the outer
        // boundary. Try the same single-pad recovery as Bake roadway section.
        if (!conflict) {
            if (replace) return false;
            return ReplaceOwnBake(feature,fi,request,blank,copy,surface,settings.width) || BakeError(copy.name,why);
        }
    }
    std::vector<int> colours;
    const auto existing=OtherSticks(-1,0,&colours,replace);
    const double gap=MinGap();
    bool bankLimit=false;
    if (road_strip::Build(surface,settings.width,&strip,&why,&g_map.bakeFault) &&
        GamePadPoints(strip,copy,gap,why,existing,&bankLimit,&surface) && BakeSpacing(copy,existing,colours,gap,why)) return true;
    // One colour would join the legs of a switchback. Split it only as far as needed.
    if (!request.autoDivide && (why==stake_convert::kLegsBridge || why==stake_convert::kNoSinglePad)) {
        if (ProjectBakeDestination()==-2) { copy.autoDivide=true; return true; }
        if (DivideRoad(surface,settings.width,copy,-1,&why,nullptr,true,replace)) return true;
    }
    // Neither one colour nor a plain split fits. Split with the ends continued past the stakes.
    if (request.autoDivide && ProjectBakeDestination()!=-2) {
        const auto fault=g_map.bakeFault;
        const bool pairs=g_map.bakeSpacingPairs;
        auto retry=copy;
        retry.pts.clear(); retry.coverage.clear(); retry.extraCoverage.clear(); retry.extendedRows.clear();
        retry.parts.clear(); retry.warning.clear(); retry.endExtension=0; retry.insetEnds=false; retry.canAdjustEnds=false;
        std::string unused;
        if (DivideRoad(surface,settings.width,retry,-1,&unused,nullptr,true,replace)) { g_map.ClearBakeFault(); copy=std::move(retry); return true; }
        g_map.bakeFault=fault; g_map.bakeSpacingPairs=pairs;
    }
    if (replace) return false;
    if (ReplaceOwnBake(feature,fi,request,blank,copy,surface,settings.width)) return true;
    if (auto limit=bankLimit ? stake_convert::BankLimit(alignment,whole,g_map.bakeFault,gap) : std::string{}; !limit.empty()) {
        why=std::move(limit);
    } else if (g_map.bakeFault.size()==2 || (g_map.bakeSpacingPairs && g_map.bakeFault.size()>2)) {
        const auto &a=g_map.bakeFault[0], &b=g_map.bakeFault[1];
        auto distance=[&](size_t i) {
            const auto& p=feature.pts[i];
            return std::hypot(p.x-(a.x+b.x)*.5,p.z-(a.z+b.z)*.5);
        };
        size_t nearPoint=span.first;
        for (size_t i=span.first+1; i<=span.second; ++i) if (distance(i)<distance(nearPoint)) nearPoint=i;
        why+=" Nearest road point #"+std::to_string(nearPoint+1)+".";
    }
    std::string hint;
    std::vector<int> free;
    std::vector<gap::Pt> occupied;
    if (!SplitColours(free,occupied) && free.size()>=2)
        hint=stake_convert::SectionHint(feature,alignment,surface,settings.width,gap,span.first,span.second,occupied);
    return BakeError(copy.name,why,hint);
}

static bool PrepareProjectBake(const mapview::MapEvent& e, mapview::MapEvent& copy) {
    const auto& features=ShownProject().features;
    const auto it=std::find_if(features.begin(),features.end(),[&](const auto& f){ return f.elementId==e.elementId; });
    if (it==features.end() || g_editor.project.locks.contains(e.elementId)) { Say("Choose an unlocked S&D element."); return false; }
    const auto& feature=*it;
    const auto fi=size_t(it-features.begin());
    copy.elementId=e.elementId;
    copy.name=feature.Code();
    if (e.kind==mapview::MapEvent::PreviewSelectedBake) {
        std::string why;
        std::vector<int> colours;
        const auto existing=OtherSticks(-1,0,&colours);
        if (!PrepareSelectedBake(e,copy,why) || !BakeSpacing(copy,existing,colours,MinGap(),why))
            return BakeError(copy.name,why);
        copy.name+=" selected points";
    } else if (feature.pad) {
        if (!PrepareGamePad(feature,copy)) return false;
    } else {
        if (!PrepareRoadPad(feature,fi,e,copy)) return false;
    }
    // Preserve the original action for confirmation after further edits.
    copy.kind = e.kind;
    return true;
}

static bool ProjectBakeCurrent(const mapview::MapEvent& preview) {
    const auto access = CurrentToolAccess();
    if (preview.projectPlayer != (access.multiplayer ? access.player : -1) ||
        !crewpoints::RoleMatches() || access.followingHost) return false;
    if (preview.projectPlayer <= 0) return access.EditGameStakes();
    const syncsteam::GuestSession now;
    return access.RequestStakes() && preview.projectHost == now.host &&
        preview.projectJoin == now.join && preview.projectLog == now.log;
}

static void PreviewGameBake(const mapview::MapEvent& e) {
    if (!g_independent || !g_projectLoaded || !g_fromSticks || crewpoints::CurrentRole() == crewpoints::Role::None || !e.elementId || !g_mapOpen) return;
    if (Guest() && g_guestBakeUnresolved) { Say("Check the last change with the host and reload before editing."); return; }
    g_map.ClearBakeFault();
    g_map.gameBake.reset();
    g_map.fitBake = false;
    // On a project-first load Update discovers native colours in short slices
    // while a preview is pending. A request without parts cannot be confirmed.
    if (e.autoDivide && ProjectBakeDestination()==-2) { g_map.PreviewBake(e); return; }
    mapview::MapEvent copy{mapview::MapEvent::PlantMany};
    // Validate the selection immediately. Refit the visible preview once
    // native stakes become readable, before offering Confirm.
    copy.recheckStakes=ProjectBakeDestination()==-2;
    if (!PrepareProjectBake(e, copy)) return;
    const auto access = CurrentToolAccess();
    copy.projectPlayer = access.multiplayer ? access.player : -1;
    if (copy.projectPlayer > 0) {
        const syncsteam::GuestSession session;
        copy.projectHost=session.host; copy.projectJoin=session.join; copy.projectLog=session.log;
    }
    g_map.PreviewBake(std::move(copy));
}

// Every part gets its own empty colour. Any refusal cancels the whole request before the host sees it.
static void PlanGuestParts(guest_edit::Action& action, const mapview::MapEvent& plan, const std::string& label) {
    undo::Step added;
    for (const auto& part : plan.parts) {
        if (part.colour < 0 || part.colour >= 8 || part.end <= added.size() || part.end > plan.pts.size() ||
            !action.plan.draft.groups[part.colour].points.empty()) { action.plan.invalid=true; return; }
        while (added.size()<part.end) {
            const auto& p = plan.pts[added.size()];
            Was w{};
            if (PlantStick(part.colour,p.x,p.z,p.y,w)!=PlantResult::Tracked) { action.plan.invalid=true; return; }
            added.push_back(w);
        }
        gfn::StickOp mode;
        mode.kind=gfn::kMode; mode.area=uint8_t(part.colour); mode.road=plan.road ? 1 : 0;
        if (!EditOperation(mode)) { action.plan.invalid=true; return; }
    }
    if (added.size()!=plan.pts.size()) { action.plan.invalid=true; return; }
    PushUndo(std::move(added),label);
}

static void ConfirmNativeBake(uint32_t element, int colour) {
    if (!g_mapOpen || g_independent || !g_map.gameBake || g_map.gameBake->elementId != element) return;
    auto copy = std::exchange(g_map.gameBake, std::nullopt);
    g_map.fitBake = false;
    if (copy->nativeBake) {
        if (colour >= 0 && colour < 8 && g_fromSticks) BakeRoad(copy->stake, &*copy, colour);
        return;
    }
    if (!ProjectBakeCurrent(*copy)) {
        Say("Bake changed. Preview the current design in Bake.");
        return;
    }
    const crewpoints::Scope shared;
    if (copy->projectPlayer >= 0) {
        // Switching to Game stakes can reveal a different live layout.
        // Refit all multiplayer copies, including plain pads, before any write.
        mapview::MapEvent checked{mapview::MapEvent::PlantMany};
        if (!g_projectLoaded || !g_fromSticks || !ImportReady() || colour < 0 || ProjectBakeDestination()!=colour ||
            !PrepareProjectBake(*copy,checked) || !SameBake(*copy,checked) ||
            !checked.replaced.empty() || checked.pts.empty() ||
            (checked.autoDivide && (checked.parts.empty() || checked.parts.front().colour!=colour))) {
            Say("Road or destinations changed. Preview again in Bake.");
            return;
        }
        if (copy->projectPlayer > 0) {
            guest_edit::Action action;
            if (!action.Begin() || !action.context || action.context->player!=copy->projectPlayer) return;
            action.context->BindSource(element);
            if (!checked.autoDivide) checked.parts={{colour,checked.pts.size()}};
            PlanGuestParts(action,checked,"Bake "+checked.name);
        } else if (CanEdit()) {
            if (checked.autoDivide) QueueDividedRoad(checked,{});
            else {
                checked.area=colour;
                PlantMany(checked);
            }
        }
        return;
    }
    if (copy->autoDivide) {
        mapview::MapEvent checked{mapview::MapEvent::PlantMany};
        if (!g_projectLoaded || !g_fromSticks || !CanEdit() || !ImportReady() ||
            !PrepareProjectBake(*copy,checked) || checked.parts.empty() ||
            checked.parts.front().colour!=colour || !SameBake(*copy,checked)) {
            Say("Road or destinations changed. Preview again in Bake."); return;
        }
        QueueDividedRoad(checked,{});
        return;
    }
    if (copy->roadSection || copy->roadStagePreview) {
        const auto& features = ShownProject().features;
        const auto it = std::find_if(features.begin(), features.end(), [&](const auto& f) { return f.elementId == element; });
        mapview::MapEvent checked;
        if (!g_projectLoaded || it == features.end() || g_editor.project.locks.contains(element) ||
            !PrepareRoadPad(*it, size_t(it - features.begin()), *copy, checked) || !SameBake(*copy, checked)) {
            Say("Road section changed. Preview again in Bake.");
            return;
        }
        if (!checked.replaced.empty()) {
            // Removing and planting share the import queue, so one Undo covers both.
            if (!CanEdit() || !ImportReady() || ProjectBakeDestination()!=colour || colour<0) {
                Say("Empty colours changed. Check the pad destination again."); return;
            }
            checked.parts={{colour,checked.pts.size()}};
            QueueDividedRoad(checked,{});
            return;
        }
    } else if (!copy->refs.empty()) {
        mapview::MapEvent checked;
        std::string why;
        if (!PrepareSelectedBake(*copy, checked, why) || !SameBake(*copy, checked)) {
            Say("Selection changed. Preview the current selection in Bake.");
            return;
        }
    }
    PlantGameCopy(std::move(*copy), colour);
}

// delete a batch: one undo step puts them all back
static void DeleteMany(const std::vector<selection::StickRef>& refs) {
    if (!CanEdit()) return;
    int lockedN = 0;
    const auto batch = BatchSticks(refs, g_lockedColours, &lockedN);
    if (lockedN) { Say("Delete refused: %d stick(s) are in a locked colour", lockedN); return; }
    if (batch.empty()) return;
    if (!g_live || !gfn::g_edit) { Say("Delete stick: needs live sticks and the game's stick edit"); return; }
    const std::string name = selection::Name(g_design, batch);
    int n = 0;
    {
        UndoGroup g(("Delete " + name).c_str());
        for (auto& s : batch) if (DeleteStick(s.ref.area, s.idx, s.ref.id, 0, false)) n++;
    }
    g_stake = kNoStake; g_map.multi.clear();
    Say("%s: %d stick(s) deleted (undo puts them back)", name.c_str(), n);
}
// the map's APPLY RAMP: the ramp key's job on the marked range, else the selected stick's road
static void ApplyRamp() {
    if (!g_live) { Say("Editing works on the game's sticks: set stakeout from = sticks"); return; }
    size_t fi, pi;
    const stake::Feature* road = g_design.At(g_stake, &fi, &pi) ? &g_design.f[fi] : nullptr;
    if (ramp::Any(g_map.ramp)) {
        const auto& m = g_map.ramp;
        const auto matches = [&](const stake::Feature& f) {
            return f.area == m.area && !f.pad && !f.unlinked &&
                (!m.from || ramp::Find(f.pts, m.from) >= 0) && (!m.to || ramp::Find(f.pts, m.to) >= 0);
        };
        if (!road) {
            for (const auto& f : g_design.f) if (matches(f)) { road = &f; break; }
        }
        if (!road || !matches(*road)) { ramp::Clear(g_map.ramp); g_rampGate = {}; return; }
    }
    if (!road || road->area < 0 || road->unlinked) { Say("Ramp: select a road stick first"); return; }
    GradeRoad(*road, road->name.empty() ? '?' : road->name[0]);
}
static settings_spec::Values SettingsSnapshot() {
    settings_spec::Values v;
    v.bankUnits = readout::bankPercent ? "percent" : "degrees";
    v.readoutUnits = readout::standard ? "standard" : "metric";
    v.volumeUnits = g_volumeUnits;
    v.language = l10n::codes[l10n::language];
    v.hudCorner = settings_spec::kHudCorners[g_corner];
    v.worldSideSlopes = g_worldSideSlopes;
    v.minimapLines = g_minimapLines;
    v.editStep = std::clamp(std::round(SettingNum("edit step", .1) / .02) * .02, .02, 5.0);
    v.undoSteps = int(g_undo.Cap()); v.roadHalfWidth = g_roadHalf; v.roadWidthM = g_roadWidth;
    v.roadCurves = g_curves; v.curveRadius = g_curveR; v.curveStickSpacing = g_curveSpacing;
    v.excavatorLimiter=contour::LimiterName();
    v.trackTarget = settings_spec::kTrackTargets[g_trackUnderBlade ? 0 : 1];
    v.bladesFollowCurves = g_contourEnabled; v.coverageWaitS = contour::coverageWaitMs / 1000.; v.offPlaneToleranceM = g_offPlaneTol; v.holdHandoverCm = std::round(contour::holdHandover * 100); v.bankAngleDeg = bank::PctToDeg(g_bankPct); v.bankMaxDeg = bank::PctToDeg(g_eMax);
    v.loaderCaptureCm = contour::loaderCaptureCm;
    v.gradeRadius = g_gradeRadius; v.gradeLength = g_gradeLength;
    v.designSpeedKmh = g_speed; v.bankRunoffM = g_bankRunoff; v.bankRunoffOnTangent = g_bankTan; v.bankAutoTransition = g_bankAutoTrans;
    v.cutSlope = g_cutSlope; v.fillSlope = g_fillSlope; v.slopeReachM = g_slopeReach; v.padMaxEdgeM = g_padMaxEdge;
    v.gradeOkPercent = g_grades.okPct; v.gradeMaxPercent = g_grades.maxPct;
    v.designVehicle = g_vehiclePick.empty() ? SettingStr("design vehicle") : g_vehiclePick;
    return v;
}
// a setting the map asks for (INTERFACES.md section 4): written, read back at once, and said
// Validate again at the write boundary. No fixed gesture or non-key setting can be changed here.
static std::string BindingError(const std::string& name, const std::string& value, bool take = false) {
    const auto* spec = mapview::BindingSpec(name);
    if (!spec) return "This control is fixed.";
    const auto choice = keybind::Parse(value);
    if (choice.Text(true) != value) return "Choose a key from the list.";
    if (auto problem = keybind::Check(name, choice); !problem.empty()) return problem;
    // A duplicate already in the INI must not block a change to this action's other shortcuts.
    const auto kept = keybind::Alternatives(SettingStr(name.c_str()));
    if (take || choice.key.empty() || std::any_of(kept.begin(),kept.end(),[&](const auto& key) { return key.Text(true) == value; })) return {};
    static mapview::AssignedKeys assigned;
    mapview::Refresh(assigned,[](const mapview::KeySpec& other) { return SettingStr(other.setting); });
    if (const auto* other = mapview::Taken(assigned,*spec,choice))
        return std::string("Already used by ") + other->setting + ". Change or clear that shortcut first.";
    return {};
}

// Cache the small set actually assigned. Never poll hundreds of empty host keys per frame.
static bool CommandAssigned(const mapview::KeySpec& spec) {
    const auto value = SettingStr(spec.setting);
    return (!value.empty() && !mapview::SameKey(value.c_str(),"none")) ||
           g_controllers.bindings.byAction.contains(spec.setting);
}
static void RefreshCommands() {
    g_commandKeys.clear();
    for (const auto& spec : mapview::kKeySpecs)
        if (spec.menu && CommandAssigned(spec)) g_commandKeys.push_back(&spec);
}
// The host rereads an INI saved during play. Check a few entries each frame, about
// a second for the whole list at 60 fps, rather than all of them in one frame.
static void WatchCommands() {
    static size_t next = 0;
    for (int i = 0; i < 8; ++i) {
        const auto& spec = mapview::kKeySpecs[next];
        next = (next + 1) % std::size(mapview::kKeySpecs);
        if (!spec.menu) continue;
        const auto it = std::find(g_commandKeys.begin(),g_commandKeys.end(),&spec);
        const bool listed = it != g_commandKeys.end();
        if (CommandAssigned(spec) == listed) continue;
        if (listed) g_commandKeys.erase(it);
        else g_commandKeys.push_back(&spec);
    }
}
static void PollCommands(bool enabled) {
    commands::Begin();
    WatchCommands();
    for (const auto* spec : g_commandKeys) {
        if (ShortcutPressed(spec->setting) && enabled && commands::pending.empty() &&
            g_typing == std::string_view(spec->setting).starts_with("height ") &&
            (!g_fpOpen || std::string_view(spec->setting).starts_with("radial ")))
            commands::Begin(spec->setting,spec->menu);
    }
}
static std::string WriteControllers(const controller::Bindings& bindings) {
    saveio::Job job;
    if (DataRoot().empty()) return "Could not locate the controller settings folder.";
    job.path = DataRoot() + "\\controllers.ini";
    job.data = bindings.Encode();
    std::string error;
    return ExecIo(job,&error) ? std::string{} : "Could not save controller buttons. " + error;
}
static std::string SaveController(const std::string& name, const std::string& token) {
    if (!mapview::BindingSpec(name)) return "This control is fixed.";
    auto next = g_controllers.bindings;
    if (token.starts_with('-')) {
        if (!next.Clear(name,controller::Button::Parse(std::string_view(token).substr(1))))
            return "This controller shortcut has changed. Select it again.";
    } else {
        // "+" is Clear other & save. Both changes go into one write, so a failed save keeps both bindings.
        const bool replace = token.starts_with('+');
        if (auto problem = next.Assign(name,std::string_view(token).substr(replace),replace); !problem.empty()) return problem;
    }
    if (auto problem = WriteControllers(next); !problem.empty()) return problem;
    g_controllers.bindings = std::move(next);
    RefreshCommands();
    return {};
}

// take is the shortcut in value that Clear other & save removes from other actions. Empty refuses a clash.
static std::string SaveBinding(const std::string& name, const std::string& value, const std::string& take = {}) {
    const auto options = keybind::Alternatives(value);
    if (options.size() > 4) return "This action already has four shortcuts.";
    std::string canonical;
    for (const auto& option : options) {
        if (!canonical.empty()) canonical += " or ";
        canonical += option.Text(true);
        if (auto problem = BindingError(name,option.Text(true),option.Text(true) == take); !problem.empty()) return problem;
    }
    if (canonical != value) return "Choose a key from the list.";
    std::vector<mapview::Displaced> others;
    if (!take.empty()) {
        if (std::none_of(options.begin(),options.end(),[&](const auto& key) { return !key.key.empty() && key.Text(true) == take; }))
            return "Choose a key from the list.";
        mapview::AssignedKeys assigned;
        mapview::Refresh(assigned,[](const mapview::KeySpec& other) { return SettingStr(other.setting); });
        others = mapview::TakenBy(assigned,*mapview::BindingSpec(name),keybind::Parse(take));
        for (const auto& other : others)
            if (!other.Clearable()) return keybind::Check(other.spec->setting,{});
    }
    const auto write = [](const char* setting, const std::string& text) {
        return ml->SetSetting && ml->SetSetting(MOD, setting, text.c_str()) == 1;
    };
    // The host writes one setting at a time. Put the other shortcuts back if any write fails.
    size_t cleared = 0;
    while (cleared < others.size() && write(others[cleared].spec->setting,others[cleared].kept)) ++cleared;
    if (cleared < others.size() || !write(name.c_str(),value)) {
        std::string lost;
        for (size_t i = 0; i < cleared; ++i)
            if (!write(others[i].spec->setting,others[i].before))
                lost += std::string(lost.empty() ? "" : ", ") + others[i].spec->setting + " = " + others[i].before;
        RefreshCommands();
        if (!lost.empty()) return "Could not save. Restore these shortcuts: " + lost;
        return "Could not save. Check that survey_design.ini is writable.";
    }
    for (const auto& other : others)
        ml->Log(MOD, "%s: cleared %s for %s", other.spec->setting, other.lost.c_str(), name.c_str());
    RefreshCommands();
    return {};
}

// Hosts retain old defaults in the INI. Check each upgrade once so players can rebind afterwards.
struct OldShortcut { const char *name, *oldKey; bool clearOnConflict = false; };
static void MoveDefaultKeys(const std::string& root, const char* marker, std::initializer_list<OldShortcut> changes) {
    if (root.empty() || !ml->SetSetting) return;
    const auto mark = root + "\\" + marker;
    if (GetFileAttributesW(W(mark).c_str()) != INVALID_FILE_ATTRIBUTES || !MakeDir(root)) return;
    for (const auto& change : changes) {
        const auto name = change.name;
        if (keybind::Compact(SettingStr(name)) != keybind::Compact(change.oldKey)) continue;
        const auto spec = mapview::BindingSpec(name);
        if (!spec) continue;
        auto next = keybind::Parse(spec->defaultKey).Text(true);
        if (auto problem = BindingError(name, next); !problem.empty()) {
            if (!change.clearOnConflict) {
                ml->Log(MOD, "%s: kept %s. %s", name, change.oldKey, problem.c_str());
                continue;
            }
            ml->Log(MOD, "%s: cannot use %s. %s", name, next.c_str(), problem.c_str());
            next = "none";
        }
        if (ml->SetSetting(MOD, name, next.c_str()) != 1) {
            ml->Log(MOD, "%s: could not save %s. Retrying next launch.", name, next.c_str());
            return;
        }
        ml->Log(MOD, "%s: moved %s to %s", name, change.oldKey, next.c_str());
    }
    if (FILE* f = stake::Open(mark, "w")) {
        fputs("Checked old shortcuts. Use Map > Keys F1 > Controls & bindings to rebind.\n", f);
        fclose(f);
    }
}

// Dirt Town still reads excavator hydraulics when Ctrl is held.
static void MoveExcavatorKeys(const std::string& root) {
    MoveDefaultKeys(root, "excavator_keys_moved.txt", {
        {"show hud","Ctrl+U"}, {"show keys","Ctrl+K"}, {"world detail","Ctrl+I"},
        {"show in world","Ctrl+O"}, {"area survey","Ctrl+L"}, {"import design","Ctrl+J"}
    });
}

// Both pass actions shipped unassigned through 1.5.0.0, so every existing INI says none.
static void AssignPassKeys(const std::string& root) {
    MoveDefaultKeys(root, "pass_keys_assigned.txt", {{"pass previous","none"}, {"pass next","none"}});
}

static void MoveSlipKey(const std::string& root) {
    MoveDefaultKeys(root, "slip_key_moved.txt", {{"cycle slip","Ctrl+Shift+End"}});
}

// Operations records routes on Alt+P. Dirt Town opens the coupler even with Alt held.
// Leave an action unbound if its replacement is taken instead of retaining either conflict.
static void MovePointAndLimiterKeys(const std::string& root) {
    MoveDefaultKeys(root, "point_limiter_keys_moved.txt", {
        {"add point here", "Alt+P", true}, {"cycle limiter", "Alt+Y", true}
    });
    // AutoDump records routes on both F7 chords. Older betas already wrote the first marker.
    MoveDefaultKeys(root, "autodump_keys_moved.txt", {
        {"zero stake road", "Ctrl+F7", true}, {"cycle limiter", "Alt+F7", true}
    });
}

static void ApplySetting(const std::string& name, const std::string& value, bool percentInput = false) {
    if (name.size() > 64 || value.size() > 64) { Say("Setting refused: name or value too long"); return; }
    if (name == "radial mouse") {
        for (const auto& choice : mapview::kRadialChoices) if (value == choice.value) {
            if (ml->SetSetting && ml->SetSetting(MOD, "radial mouse", choice.value) == 1)
                Say("Radial mouse preset: %s", choice.value);
            else Say("Could not save the radial mouse preset. Check that survey_design.ini is writable.");
            return;
        }
        Say("Unknown radial mouse preset");
        return;
    }
    const bool slope = percentInput && (name == "bank angle deg" || name == "bank max deg");
    double pct = 0;
    if (slope && !mapview::ParseBankAngle(value.c_str(),pct,true)) {
        Say("Enter a bank from 0 to 100 percent"); return;
    }
    // Keep the two INI degree keys and legacy fallback. Validate normally,
    // but don't persist the four-decimal display approximation of atan.
    char degrees[64]{};
    if (slope) snprintf(degrees,sizeof degrees,"%.17g",bank::PctToDeg(pct));
    auto result = settings_spec::ValidateSetting(name, slope ? std::string(degrees) : value, SettingsSnapshot());
    if (slope && result.ok && !result.clamped) result.normalizedValue=degrees;
    if (!result.ok) { Say("Setting refused: %s", result.message.c_str()); return; }
    const auto* spec = settings_spec::FindSpec(name);
    if (coop::viewing && settings_spec::HostDesignGroup(spec->group)) {
        Say("Close snapshot to change your local road, slope or pad settings.");
        return;
    }
    const bool saved = !strcmp(spec->name, "excavator limiter") ? SaveLimiter(contour::ParseLimiter(result.normalizedValue)) :
        ml->SetSetting && ml->SetSetting(MOD, spec->name, result.normalizedValue.c_str()) == 1;
    if (!saved) { Say("Setting refused by game: %s", spec->name); return; }
    g_nextSettings = 0;
    if (name == "bank units") {
        readout::bankPercent = result.normalizedValue == "percent";
        Say("%s",readout::bankPercent ? "Crown and bank units set to percent" : "Crown and bank units set to degrees");
        return;
    }
    if (slope) {
        Say(name=="bank angle deg" ? "Default bank = %s%%" : "Max auto bank = %s%%",settings_spec::FormatNum(pct).c_str());
        return;
    }
    if (name == "undo steps") SetHistoryLimit(std::stod(result.normalizedValue));
    if (std::string(spec->name) == "design vehicle") { g_vehiclePick.clear(); MakeVehicle(); }   // the setting decides again, not an older button pick
    double number;
    if (readout::standard && (!strcmp(spec->unit, "m") || !strcmp(spec->unit, "km/h")) &&
        settings_spec::ParseNumber(result.normalizedValue, &number)) {
        const bool speed = !strcmp(spec->unit, "km/h");
        Say("%s %s %.5g %s", spec->label, result.clamped ? "limited to" : "=", speed ? readout::Speed(number) : readout::Length(number),
            speed ? readout::SpeedUnit() : readout::Unit());
    } else if (!result.message.empty()) Say("%s", result.message.c_str());
    else Say("%s = %s", spec->name, result.normalizedValue.c_str());
}
// the map's EDIT mode: drag a stick to move it, right-click to add one (selected stick's colour), DELETE to pull one
static void MapEdit(const mapview::MapEvent& e, bool have = false, const double* pos = nullptr) {
    // Guard both point sources here, including requests from open panels after a mode change.
    // A native road bake only previews in this path. Planting has its own confirmation.
    if (MapInView() && !mapview::AllowedInView(e.kind)) {
        // Guest colour names and locks remain session-local in View.
        const bool localColour = !g_independent && (e.kind == mapview::MapEvent::LockColour ||
            e.kind == mapview::MapEvent::NameColour) && CurrentToolAccess().LocalColours();
        const bool guestConfirm = e.kind == mapview::MapEvent::ConfirmGameBake &&
            g_map.gameBake && g_map.gameBake->guestBake && GuestBakePlayer() > 0;
        if (!localColour && !guestConfirm && !(e.kind == mapview::MapEvent::BakeBank && !g_independent && e.nativeBake)) return;
    }
    if (e.kind == mapview::MapEvent::DesignSync) {
        if (e.name == "points_share") {
            if (g_recoveryJoin) { g_impArm = 0; g_impArmedIdx = -1; }
            crewpoints::SetShareProject(e.area==1);
        }
        else if (e.name == "drivers") {
            const auto access = CurrentToolAccess();
            if (e.area==0 || (access.multiplayer && access.player>=0 && access.player<crew::kPlayers))
                crewpoints::SetShareSeats(e.area==1);
        }
        else if (e.name == "points_edit") {
            const int player = crewpoints::Player();
            crewpoints::Publish(player);
            if (e.area==1 && (!g_independent || !crewpoints::sharing || !crewpoints::ReadyToShare(player))) return;
            const auto roster=crewpoints::SharingStatus();
            for (const auto& peer:roster.editors)
                if (std::find(e.editConnections.begin(),e.editConnections.end(),peer.connection)!=e.editConnections.end())
                    crewpoints::wire.Grant(peer.connection,e.area==1);
        }
        else if (e.name == "auto" || e.name == "manual") coop::SetAutomatic(e.name=="auto");
        else if (e.name == "stop") coop::Stop();
        else if (e.name == "folder") OpenFolder(ShareDir());
        else if (e.name=="open" || e.name=="export" || e.name=="survey") {
            coop::SetAutomatic(false);
            coop::Start(e.name);
        }
        return;
    }
    DebugAction("debug_request", e);
    // Reading loaded definitions and the current seat is independent of
    // the point source. Never queue a project edit or prepare a stake change.
    if (e.kind == mapview::MapEvent::ScanVehicles) { ScanVehicles(e.area == 1); return; }
    if (e.kind == mapview::MapEvent::BindController) {
        auto& edit = g_map.keyEditor;
        const bool row = edit.setting.empty();   // Clear in the list has no editor to show a problem
        edit.error = SaveController(e.name,e.value);
        if (row && !edit.error.empty()) { Say("%s",edit.error.c_str()); edit = {}; return; }
        if (edit.error.empty()) {
            edit = {};
            const auto& bindings = g_controllers.bindings;
            std::string buttons;
            for (const auto& [id,button] : bindings.For(e.name)) {
                if (!buttons.empty()) buttons += " / ";
                buttons += bindings.Label(button);
            }
            Say("Controller: %s = %s",e.name.c_str(),buttons.empty() ? "none" : buttons.c_str());
        }
        return;
    }
    if (e.kind == mapview::MapEvent::Rebind) {
        auto& edit = g_map.keyEditor;
        edit.error = SaveBinding(e.name, e.value, e.takeKey);
        if (edit.error.empty()) {
            edit = {};
            Say("Saved shortcut: %s = %s", e.name.c_str(), e.value.c_str());
            if (vehicle_wizard::ui.eligible) vehicle_wizard::RefreshBindings();   // the new key may clash too, or no longer
        }
        return;
    }
    // Opening a permissions panel is a view action in either design source.
    if (e.kind == mapview::MapEvent::GroupOwners) { g_mapWantOwners = true; return; }
    if (e.kind == mapview::MapEvent::SwitchSource) {
        ResetSavedRoadPreviews();
        g_sourceClick = g_independent ? mapview::SourceChoice::Configured : mapview::SourceChoice::Points;
        return;
    }
    if (e.kind >= mapview::MapEvent::SaveRoad && e.kind <= mapview::MapEvent::DeleteSavedRoad) {
        const bool write = e.kind != mapview::MapEvent::FindSavedRoad;
        if (!g_mapOpen || !g_map.savedRoads.open ||
            (write && (!ShelfEditable() || !(g_independent ? PrepareProjectMutation() : PrepareNativeMutation()))) ||
            !ShelfCurrent() ||
            (write && !ShelfEditable())) {
            ResetSavedRoadPreviews();
            Say("Saved roads: check the current site, shelf and edit access. Try again."); return;
        }
    }
    if (e.kind == mapview::MapEvent::SaveRoad) { SaveRoadToShelfAction(e); return; }
    if (e.kind == mapview::MapEvent::FindSavedRoad) { FindSavedRoadLive(e); return; }
    if (e.kind == mapview::MapEvent::PreviewSavedRoad) { PreviewSavedRoadRestore(e); return; }
    if (e.kind == mapview::MapEvent::RestoreSavedRoad) { ConfirmSavedRoadRestore(e); return; }
    if (e.kind == mapview::MapEvent::DeleteSavedRoad) { DeleteSavedRoadAction(e); return; }
    if (e.kind == mapview::MapEvent::PreviewAdoptElement || e.kind == mapview::MapEvent::AdoptElement) {
        if (!g_mapOpen) { crewpoints::EndAdoption(); return; }
        if (e.kind == mapview::MapEvent::PreviewAdoptElement) crewpoints::PreviewAdoption(e);
        else crewpoints::ConfirmAdoption(e);
        return;
    }
    // A cancelled or replaced drawing must not plant an old queued finish.
    if (e.kind == mapview::MapEvent::PlantMany && e.penFinish &&
        (!g_map.pendingPen || e.penFinish != g_map.pendingPenId)) return;
    struct PenCompletion {
        uint64_t id; bool retry = true;
        ~PenCompletion() { mapview::PenFinishResult(g_map, id, retry); }
    } penCompletion{e.kind == mapview::MapEvent::PlantMany ? e.penFinish : 0};
    if (g_independent) {
        using E = mapview::MapEvent;
        // Only view and selection actions are shared. New edit tools fail closed.
        switch (e.kind) {
        case E::Export: case E::ImportScan: case E::ImportFolder: case E::Import: break;
        case E::PreviewGameBake: case E::PreviewSelectedBake: PreviewGameBake(e); return;
        case E::ConfirmGameBake:
            if (g_mapOpen && g_projectLoaded && g_fromSticks && crewpoints::CurrentRole() != crewpoints::Role::None && g_map.gameBake &&
                g_map.gameBake->elementId == e.elementId && !g_map.gameBake->nativeBake) {
                if (!ProjectBakeCurrent(*g_map.gameBake)) {
                    g_map.gameBake.reset();
                    Say("Bake changed. Preview the current design in Bake.");
                    return;
                }
                if (e.area < 0 || e.area != ProjectBakeDestination()) {
                    Say("Empty colours changed. Check the pad destination again.");
                    return;
                }
                E checked{E::PlantMany};
                if (!PrepareProjectBake(*g_map.gameBake, checked) || !SameBake(*g_map.gameBake, checked)) {
                    g_map.gameBake.reset();
                    Say("Bake changed. Preview the current design in Bake.");
                    return;
                }
                g_confirmProjectBake = e.area;
                g_sourceClick = mapview::SourceChoice::Configured;
            }
            return;
        case E::RampApply: EditKeys(have,pos,7); return;
        case E::SnapToCurve: case E::SnapToEdge: case E::SnapToRoad: case E::SnapToCentre: case E::LoopRoad:
        case E::PlaceCurveSticks: case E::LoopStickLater:
        case E::Select: case E::SelectPrev: case E::SelectNext: case E::SelectNextColour:
        case E::SelectNearest: case E::MoveHere: case E::ToggleFollowCurves: case E::ToggleWorld:
        case E::ToggleWorldDepth: case E::CycleWorldDetail: case E::AreaSurvey: case E::ToggleVolumes:
        case E::ToggleHud: case E::Vehicle: case E::World: case E::Folder: case E::Setting:
            break;
        default: penCompletion.retry = !ProjectEdit(e); return;
        }
    }
    if (e.kind == mapview::MapEvent::Select) {
        g_stake = e.stake;
        if (g_stake == kNoStake) g_pickArea = -1;
        return;
    }
    // #36: Right-hand panel & dedicated bottom toolbar actions
    if (e.kind == mapview::MapEvent::SelectPrev || e.kind == mapview::MapEvent::SelectNext) {
        const size_t ns = g_design.Stakes();
        if (!ns) return;
        const bool nxt = e.kind == mapview::MapEvent::SelectNext;
        size_t fi = 0, pi = 0, start = 0;
        if (g_design.At(g_stake, &fi, &pi)) {
            for (size_t k = 0; k < fi; k++) start += g_design.f[k].pts.size();
            const auto& pts = g_design.f[fi].pts; const size_t m = pts.size();
            auto num = [&](size_t i) { return pts[i].n ? size_t(pts[i].n) : i + 1; };
            size_t want = (num(pi) - 1 + (nxt ? 1 : m - 1)) % m + 1;
            for (size_t i = 0; i < m; i++) if (num(i) == want) { g_stake = start + i; break; }
        } else g_stake = 0;
        return;
    }
    if (e.kind == mapview::MapEvent::SelectNextColour) {
        if (g_design.f.empty()) return;
        size_t fi = 0, pi = 0, start = 0;
        if (g_design.At(g_stake, &fi, &pi)) fi = (fi + 1) % g_design.f.size();
        else fi = 0;
        for (size_t k = 0; k < fi; k++) start += g_design.f[k].pts.size();
        g_stake = start;
        return;
    }
    if (e.kind == mapview::MapEvent::SelectNearest) {
        if (!g_design.Stakes() || !have || !pos) return;
        g_stake = selection::Nearest(g_design, pos[0], pos[2], g_stake, g_independent ? g_map.mapHide : slots::Mask{});
        return;
    }
    if (e.kind == mapview::MapEvent::MoveHere) { EditKeys(have, pos, 5); return; }
    if (e.kind == mapview::MapEvent::SnapToCurve) { EditKeys(have, pos, 21); return; }
    if (e.kind == mapview::MapEvent::SnapToEdge) { EditKeys(have, pos, 22); return; }
    if (e.kind == mapview::MapEvent::SnapToRoad) { EditKeys(have, pos, 28); return; }
    if (e.kind == mapview::MapEvent::SnapToCentre) { EditKeys(have, pos, 29); return; }
    if (e.kind == mapview::MapEvent::PlaceCurveSticks) { EditKeys(have, pos, 23); return; }
    if (e.kind == mapview::MapEvent::BakeBank) {
        if (e.nativeBake) {
            if (g_mapOpen && !g_map.gameBake && g_fromSticks) BakeRoad(e.stake,&e);
        } else EditKeys(have,pos,24);
        return;
    }
    if (e.kind == mapview::MapEvent::LoopRoad) { EditKeys(have, pos, 25); return; }
    if (e.kind == mapview::MapEvent::LoopStickLater) { EditKeys(have, pos, 26); return; }
    if (e.kind == mapview::MapEvent::ToggleFollowCurves) { ToggleFollow(); return; }
    if (e.kind == mapview::MapEvent::ToggleWorld) {
        g_world = !g_world;
        if (!g_world) worlddepth::Publish();
        Say("Design in the world: %s", g_world ? "on" : "off");
        return;
    }
    if (e.kind == mapview::MapEvent::ToggleWorldDepth) {
        g_worldDepth = !g_worldDepth;
        if (!g_world) g_world = true;
        if (ml->SetSetting) {
            const char* val = g_worldDepth ? "on" : "off";
            if (ml->SetSetting(MOD, "world depth", val) == 1) g_worldDepthSetting = val;
        }
        if (g_worldDepth && !worlddepth::ready.load()) Say("World overlay: depth-tested requested (active on supported build; using see-through)");
        else Say("World overlay: %s", g_worldDepth ? "depth-tested (hidden behind vehicles and ground)" : "see-through");
        return;
    }
    if (e.kind == mapview::MapEvent::CycleWorldDetail) {
        CycleWorldDetail();
        return;
    }
    if (e.kind == mapview::MapEvent::AreaSurvey) { g_mapWantAreaSurvey = true; return; }
    if (e.kind == mapview::MapEvent::ToggleVolumes) { VolumesKey(); return; }
    if (e.kind == mapview::MapEvent::ToggleHud) {
        AcquireSRWLockExclusive(&g_lk); g_hud.on = !g_hud.on; ReleaseSRWLockExclusive(&g_lk);
        return;
    }
    using E = mapview::MapEvent;
    // This writes only our own project. Never open a native edit batch or send guest requests.
    if (e.kind == E::CopyStakesToProject) { CopyStakesToProject(e); return; }
    guest_edit::Action guestAction;
    switch (e.kind) {
    case E::None: case E::Folder: case E::Export: case E::Import: case E::ImportScan:
    case E::ImportFolder: case E::Vehicle: case E::World: case E::Setting:
        break; // Import checks the slot when the player confirms planting.
    case E::LockColour: case E::NameColour: case E::ConfirmGameBake:
        if (!PrepareNativeMutation()) return;
        break; // Local labels and locks, or the bake's own checked request path.
    default:
        if (!PrepareNativeMutation() || !guestAction.Begin()) return;
        break;
    }
    if (e.kind == mapview::MapEvent::PathMode) {
        if (e.area < 0 || e.area > 7 || !CanEdit() || RefuseLocked(e.area, "Road pathing")) return;
        roadpath::ColourPath next = g_roadPaths.col[e.area];
        if (e.road) {
            SeedRoadPathIfNeeded(e.area, next);
            ChangeRoadPath(e.area, std::move(next), "Enable manual road pathing");
            Say("%s: manual path ON for the map and overlay. Game Hold Grade uses the game's route.", stake::kStickCol[e.area]);
        } else {
            next = roadpath::ColourPath{};
            ChangeRoadPath(e.area, std::move(next), "Reset to game auto-pathing");
            Say("%s: reset to game auto-pathing", stake::kStickCol[e.area]);
        }
        return;
    }
    if (e.kind == mapview::MapEvent::PathBreak) {
        if (e.area < 0 || e.area > 7 || e.refs.size() < 2 || !CanEdit() || RefuseLocked(e.area, "Break road link")) return;
        roadpath::ColourPath next = g_roadPaths.col[e.area];
        SeedRoadPathIfNeeded(e.area, next);
        std::string msg;
        if (!roadpath::BreakLeg(next, e.refs[0].id, e.refs[1].id, &msg)) { Say("Break link: %s", msg.c_str()); return; }
        ChangeRoadPath(e.area, std::move(next), "Break road link");
        Say("%s: %s", stake::kStickCol[e.area], msg.c_str());
        return;
    }
    if (e.kind == mapview::MapEvent::PathConnect) {
        if (e.area < 0 || e.area > 7 || e.refs.size() < 2 || !CanEdit() || RefuseLocked(e.area, "Connect sticks")) return;
        roadpath::ColourPath next = g_roadPaths.col[e.area];
        SeedRoadPathIfNeeded(e.area, next);
        std::string msg;
        if (!roadpath::Connect(next, e.refs[0].id, e.refs[1].id, &msg)) { Say("Connect sticks: %s", msg.c_str()); return; }
        ChangeRoadPath(e.area, std::move(next), "Connect road sticks");
        Say("%s: %s", stake::kStickCol[e.area], msg.c_str());
        return;
    }
    if (e.kind == mapview::MapEvent::PathAutoSnap) {
        if (e.area < 0 || e.area > 7 || e.refs.empty() || !CanEdit() || RefuseLocked(e.area, "Toggle auto-snap")) return;
        roadpath::ColourPath next = g_roadPaths.col[e.area];
        SeedRoadPathIfNeeded(e.area, next);
        if (!roadpath::SetAutoSnap(next, e.refs[0].id, e.road)) return;
        ChangeRoadPath(e.area, std::move(next), e.road ? "Re-enable stick auto-snap" : "Disable stick auto-snap");
        Say("%s: stick auto-snap %s", stake::kStickCol[e.area], e.road ? "re-enabled" : "disabled (unlinked)");
        return;
    }
    if (e.kind == mapview::MapEvent::PathCap) {
        if (e.area < 0 || e.area > 7 || e.refs.empty() || !CanEdit() || RefuseLocked(e.area, "Cap road endpoint")) return;
        roadpath::ColourPath next = g_roadPaths.col[e.area];
        SeedRoadPathIfNeeded(e.area, next);
        bool capped = false;
        if (!roadpath::ToggleCap(next, e.refs[0].id, &capped)) { Say("Cap endpoint: select an open road endpoint"); return; }
        ChangeRoadPath(e.area, std::move(next), capped ? "Cap road endpoint" : "Uncap road endpoint");
        Say("%s: endpoint %s", stake::kStickCol[e.area], capped ? "capped (new sticks will not auto-append here)" : "uncapped");
        return;
    }
    if (e.kind == mapview::MapEvent::PathDetachTie) {
        if (e.area < 0 || e.area > 7 || e.refs.empty() || !CanEdit() || RefuseLocked(e.area, "Detach T-junction")) return;
        roadpath::ColourPath next = g_roadPaths.col[e.area];
        if (!roadpath::DetachTie(next, e.refs[0].id)) return;
        ChangeRoadPath(e.area, std::move(next), "Detach T-junction");
        Say("%s: T-junction detached", stake::kStickCol[e.area]);
        return;
    }
    if (e.kind == mapview::MapEvent::PathBranchSame) {
        if (e.area < 0 || e.area > 7 || !CanEdit() || RefuseLocked(e.area, "Start branch")) return;
        if (!g_live || !gfn::g_edit) { Say("Start branch: needs live stick editing"); return; }
        UndoGroup ug("Start same-colour branch");
        roadpath::ColourPath next = g_roadPaths.col[e.area];
        SeedRoadPathIfNeeded(e.area, next);
        Was added{};
        const auto result = PlantStick(e.area, e.x, e.z, e.y, added);
        if (result == PlantResult::Untracked) { WarnUntracked("Start branch", e.area); return; }
        if (result == PlantResult::Refused) {
            Say("Start branch refused by game (too close to another stick or colour full)");
            return;
        }
        PushUndo({RoadPathState(e.area), added}, "Start same-colour branch");
        roadpath::StartBranchChain(next, added.old.id, 0);
        g_roadPaths.col[e.area] = std::move(next);
        if (g_loops.on[e.area]) { g_loops.on[e.area] = false; g_loops.ids[e.area].clear(); SaveLoops(); }
        SaveRoadPaths();
        g_pickArea = e.area; g_pickId = added.old.id;
        Say("%s: started new branch in the same colour (plant more sticks nearby to extend it)", stake::kStickCol[e.area]);
        return;
    }
    if (e.kind == mapview::MapEvent::Folder) { PrepareFolders(); OpenFolder(OutputRoot()); return; }
    if (e.kind == mapview::MapEvent::Export) { ExportDesign(); return; }
    if (e.kind == mapview::MapEvent::ImportScan) { ScanImports(e.area); return; }
    if (e.kind == mapview::MapEvent::ImportFolder) { PrepareFolders(); OpenFolder(e.area == 2 ? SitesDir() + "\\" + g_atSite : e.area == 1 ? ShareDir() : ImportDir()); return; }
    if (e.kind == mapview::MapEvent::Import) { ImportPick(e.stake); return; }
    if (e.kind == mapview::MapEvent::Vehicle) {          // a row of the list, or the one after or before the current one
        if (e.name.empty() && !g_rigs.scanned) ScanVehicles(false, true);
        const std::string key = e.name.empty() ? rig::Step(g_rigs, g_vehicleKey, e.area < 0 ? -1 : 1) : e.name;
        const auto* v = rig::FindKey(g_rigs, key);
        if (!v || !rig::Drives(*v)) { Say("Design vehicle: not available. Rescan the vehicle list."); return; }
        const bool saved = PickVehicle(rig::Key(*v));
        Say("Design vehicle: %s%s", g_vehicle.name, saved ? "" : " (this session: the settings file could not be written)");
        return;
    }
    if (e.kind == mapview::MapEvent::World) {
        if (e.area < 0 || (!g_independent && e.area > 7)) return;
        g_worldHide.Toggle(e.area);
        Say("World overlay: %s %s", g_independent ? mapview::SlotName(&g_design, e.area).c_str() : stake::kStickCol[e.area], g_worldHide.Has(e.area) ? "hidden" : "shown");
        return;
    }
    if (e.kind == mapview::MapEvent::NameColour) {          // the design manager's Rename (kept per save; a guest: this session)
        if (e.area < 0 || e.area > 7) return;
        SyncNames();
        const std::string name = design_names::Clean(e.name);
        g_names[e.area] = name;
        SaveNames();
        if (name.empty()) Say("%s: name cleared", stake::kStickCol[e.area]);
        else Say("%s is now \"%s\"%s", stake::kStickCol[e.area], name.c_str(),
                 Guest() ? " (this session: a guest's names are not saved)" : g_atSite.empty() ? " (saved once the site is known)" : "");
        return;
    }
    if (e.kind == mapview::MapEvent::LockColour) {
        if (e.area < 0 || e.area > 7) return;
        g_lockedColours ^= 1u << e.area;
        SaveLocks();
        Say("%s %s: %s", stake::kStickCol[e.area], Locked(e.area) ? "locked" : "unlocked",
            Locked(e.area) ? Guest() ? "the map and keys will not edit it (this session)" : "the map and keys will not edit it (kept per save)" : "editing allowed again");
        return;
    }
    if (e.kind == mapview::MapEvent::Setting) { ApplySetting(e.name, e.value, e.slopePercent); return; }
    if (e.kind == mapview::MapEvent::SegmentSides) {
        if (!CanEdit() || !g_live || e.refs.size() != 2) return;
        const auto selected = selection::Resolve(g_design, e.refs);
        if (selected.size() != 2 || selected[0].feature != selected[1].feature) return;
        const auto& road = g_design.f[selected.front().feature];
        const size_t count = road.pts.size();
        if (road.pad || road.unlinked || road.area < 0 || RefuseLocked(road.area, "Roadway width")) return;
        const size_t first = std::min(selected[0].point, selected[1].point), last = std::max(selected[0].point, selected[1].point);
        if (last != first + 1 && !(road.closed && first == 0 && last + 1 == count)) return;
        if (!settings_spec::ValidSideWidths(e.x, e.z)) { Say("Roadway width unchanged. Enter at least 0.01 m on each side and up to 25 m in total."); return; }
        // the refs name the direction of travel that left and right belong to
        const uint32_t from = e.refs[0].id, to = e.refs[1].id;
        if (!from || !to) return;
        const auto sides = bank::SeenSides(e.x, e.z);
        Was before = SegmentWidthState(road.area, from, to);
        if (before.width == sides.total && before.widthShift == sides.shift) return;
        bank::SetLegWidth(g_roadWidths, road.area, from, to, sides);
        PushUndo({std::move(before)}, "Roadway width");
        SaveBank();
        Say("Segment width set to %.4g %s left and %.4g %s right.", readout::Length(e.x), readout::Unit(), readout::Length(e.z), readout::Unit());
        return;
    }
    if (e.kind == mapview::MapEvent::SegmentWidth || e.kind == mapview::MapEvent::WholeRoadWidth) {
        if (!CanEdit() || !g_live) return;
        const bool wholeRoad = e.kind == mapview::MapEvent::WholeRoadWidth;
        const auto selected = selection::Resolve(g_design, e.refs);
        if (selected.size() != (wholeRoad ? 1 : 2)) return;
        const auto& road = g_design.f[selected.front().feature];
        const size_t count = road.pts.size();
        if (count < 2 || road.pad || road.unlinked || road.area < 0 || RefuseLocked(road.area, "Roadway width")) return;
        if (!wholeRoad && e.value == "auto") {                  // back to the road's own width
            if (selected[0].feature != selected[1].feature) return;
            const uint32_t from = std::min(e.refs[0].id, e.refs[1].id), to = std::max(e.refs[0].id, e.refs[1].id);
            if (!from || !OwnWidth(road.area, from, to)) return;
            Was before = SegmentWidthState(road.area, from, to);
            g_roadWidths.erase(bank::RoadWidthKey(road.area, from, to));
            PushUndo({std::move(before)}, "Roadway width");
            SaveBank();
            Say("Segment width follows the road: %.4g %s.", readout::Length(DefaultWidth(road)), readout::Unit());
            return;
        }
        const auto result = settings_spec::ValidateSetting("road width m", e.value, SettingsSnapshot());
        if (!result.ok) { Say("Roadway width unchanged. Enter at least 0.01 m (0.033 ft)."); return; }
        const double width = std::stod(result.normalizedValue);
        undo::Step before;
        auto remember = [&](size_t a, size_t b, double nextWidth) {
            const uint32_t from = road.pts[a].id, to = road.pts[b].id;
            if (!from || !to) return;
            Was state = SegmentWidthState(road.area, std::min(from, to), std::max(from, to));
            if (state.width != nextWidth) before.push_back(std::move(state));
        };
        if (wholeRoad) {
            for (size_t i = 0; i < count; ++i) remember(i, i, width);
            for (size_t i = 1; i < count; ++i) remember(i - 1, i, 0);
            if (road.closed && count > 2) remember(count - 1, 0, 0);
        } else {
            if (selected[0].feature != selected[1].feature) return;
            const size_t first = std::min(selected[0].point, selected[1].point);
            const size_t last = std::max(selected[0].point, selected[1].point);
            if (last != first + 1 && !(road.closed && first == 0 && last + 1 == count)) return;
            remember(first, last, width);
        }
        if (!before.empty()) {
            for (const auto& state : before) {
                const auto key = bank::RoadWidthKey(state.area, state.old.id, state.segmentEnd);
                if (wholeRoad && state.old.id != state.segmentEnd) g_roadWidths.erase(key);
                else if (wholeRoad) g_roadWidths[key] = width;
                else g_roadWidths[key] = bank::Resized({state.width > 0 ? state.width : width, state.widthShift}, width); // keep a wider side
            }
            PushUndo(std::move(before), wholeRoad ? "Whole road width" : "Roadway width");
            SaveBank();
        }
        if (result.message.empty() || readout::standard)
            Say("%s width %s %.4g %s.%s", wholeRoad ? "Whole road" : "Segment", result.clamped ? "limited to" : "set to",
                readout::Length(width), readout::Unit(), settings_spec::RoadWidthWarning(width) ? " Below the recommended minimum." : "");
        else Say("%s", result.message.c_str());
        return;
    }
    if (e.kind == mapview::MapEvent::Undo || e.kind == mapview::MapEvent::Redo) { if (e.kind == mapview::MapEvent::Undo) Undo(); else Redo(); return; }
    if (!g_live) {
        if (g_fromSticks) Say("Map editing: plant one stick with the game's stick tool first (the mod finds the sticks from it)");
        else Say("Map editing works on the game's sticks: set stakeout from = sticks");
        return;
    }
    size_t fi = 0, pi = 0;
    const bool sel = g_design.At(e.stake, &fi, &pi) && g_design.f[fi].area >= 0 && g_design.f[fi].pts[pi].idx >= 0;
    if (e.kind == mapview::MapEvent::Add) {
        const int area = e.area >= 0 ? e.area : sel ? g_design.f[fi].area : -1;
        if (area < 0 || area > 7) { Say("Map: pick a colour with the ADD button, or select a stick, then right-click"); return; }
        bool fresh = true;
        for (auto& ft : g_design.f) if (ft.area == area && !ft.pts.empty()) fresh = false;
        double y = e.y;
        if (!std::isfinite(y)) { Say("Map: no ground height there"); return; }
        if (!AddStick(area, e.x, e.z, y)) return;
        if (fresh) {                                          // a colour's first stick: pad or road as chosen
            gfn::StickOp m; m.area = uint8_t(area); m.kind = gfn::kMode; m.road = e.road ? 1 : 0;
            EditOperation(m);
            Say("New %s %s started: right-click to add its next sticks", stake::kStickCol[area], e.road ? "road" : "pad");
        }
        return;
    }
    switch (e.kind) {                                         // wave 1: batch edits name their sticks by (colour, id)
    case mapview::MapEvent::MoveMany: MoveMany(e.refs, e.x, e.z); return;
    case mapview::MapEvent::SetHeight: {
        int lockedN = 0; const auto batch = BatchSticks(e.refs, g_lockedColours, &lockedN);
        if (lockedN) { Say("Height edit refused: colour is locked"); return; }
        if (batch.size() != 1 || !std::isfinite(e.y)) return;
        const auto& q = batch[0]; const std::string label = "Height " + selection::Name(g_design, batch);
        { UndoGroup group(label.c_str()); SetHeights({{q.ref.area, q.idx, q.ref.id, e.y}}); }
        KeepSelected(); return;
    }
    case mapview::MapEvent::Heights: ChangeHeights(e.refs, false, e.y); return;
    case mapview::MapEvent::Level: ChangeHeights(e.refs, true, e.y); return;
    case mapview::MapEvent::RoadGrade: case mapview::MapEvent::SplitRoad: RoadEdit(e); return;
    case mapview::MapEvent::ToGround: ToGround(e.refs, e.ys); return;
    case mapview::MapEvent::DeleteMany: DeleteMany(e.refs); return;
    case mapview::MapEvent::RampApply: ApplyRamp(); return;
    case mapview::MapEvent::ConfirmGameBake:
        ConfirmNativeBake(e.elementId, e.area);
        return;
    case mapview::MapEvent::PlantProjectPad: PlantProjectPad(e.elementId, e.area); return;
    case mapview::MapEvent::PlantProjectElements: PlantProjectElements(e.refs, e.value); return;
    case mapview::MapEvent::PlantMany: penCompletion.retry = PlantMany(e) == PlantManyResult::Refused; return;
    case mapview::MapEvent::SetGradeRadius:
    case mapview::MapEvent::SetGrade: case mapview::MapEvent::AutoGrade: {
        if (!CanEdit()) return;
        const auto f = BatchSticks(e.refs, 0);
        if (f.size() != 1 || RefuseLocked(f[0].ref.area, "Grade break")) return;
        const auto& ft = g_design.f[f[0].feature];
        if (ft.pad) return;
        const auto key = BendKey(ft.area, f[0].feature, ft.pts[f[0].point]);
        BendHistory history(ft.area, f[0].feature, ft.pts[f[0].point], "Grade break");
        if (e.kind == mapview::MapEvent::AutoGrade) SetGradeChoice(key, {});
        else {
            double metres;
            const bool vertical = e.kind == mapview::MapEvent::SetGradeRadius;
            if (!mapview::ParseRange(e.value.c_str(), metres, 0, vertical ? 200 : 30)) {
                Say("Grade break: enter 0 to %.4g %s", readout::Length(vertical ? 200 : 30), readout::Unit()); return;
            }
            SetGradeChoice(key, vertical ? bank::GradeChoice{-1, metres} : bank::GradeChoice{metres});
        }
        SaveBank();
        return;
    }
    case mapview::MapEvent::Radius: case mapview::MapEvent::Bank: case mapview::MapEvent::SetBank: {
        const auto selected = BatchSticks(e.refs, 0);
        if (selected.size() == 1 && RefuseLocked(selected[0].ref.area, e.kind == mapview::MapEvent::Radius ? "Radius" : "Bank")) return;
        const auto f = BatchSticks(e.refs, g_lockedColours);
        if (f.size() != 1 || g_design.f[f[0].feature].pad) { Say("Bend: select one road stick"); return; }
        if (e.value == "auto" && !e.x && e.kind != mapview::MapEvent::Bank) {   // drop this bend's own value
            if (!CanEdit()) return;
            const auto& ft = g_design.f[f[0].feature]; const auto& q = ft.pts[f[0].point];
            const bool radius = e.kind == mapview::MapEvent::Radius;
            auto& chosen = radius ? g_radius : g_bankE;
            const auto key = BendKey(ft.area, f[0].feature, q);
            if (!chosen.count(key)) return;
            BendHistory history(ft.area, f[0].feature, q, radius ? "Curve radius" : "Automatic bank");
            chosen.erase(key);
            if (radius) SaveRadii(); else SaveBank();
            Say(radius ? "Bend radius back to the default." : "Bend bank back to automatic.");
            return;
        }
        if (e.kind == mapview::MapEvent::Radius) {
            double typed = -1;
            if (!e.x && !mapview::ParseRange(e.value.c_str(), typed, 3, 200)) { Say("Curve radius: enter %.4g to %.4g %s", readout::Length(3), readout::Length(200), readout::Unit()); return; }
            BendRadiusStep(f[0].feature, f[0].point, e.x > 0, typed);
        }
        else if (e.kind == mapview::MapEvent::SetBank) {
            double pct;
            if (!mapview::ParseBankAngle(e.value.c_str(), pct, e.slopePercent)) { Say("%s",e.slopePercent ? "Enter a bank from 0 to 100 percent" : "Bank: enter an angle from 0 to 45 degrees"); return; }
            EditBendBank(f[0].feature, f[0].point, 0, pct);
        } else EditBendBank(f[0].feature, f[0].point, e.x > 0 ? 1 : -1);
        return;
    }
    default: break;
    }
    if (e.kind == mapview::MapEvent::Clear && e.area >= 0 && e.area < 8) { ClearColour(e.area); return; }
    if (e.kind == mapview::MapEvent::ClearAll) { ClearAllSticks(); return; }
    if (e.kind == mapview::MapEvent::MoveAll) {
        int keepArea = -1; uint32_t keepId = 0;                 // the selected stick stays selected (ids are kept)
        if (sel) { keepArea = g_design.f[fi].area; keepId = g_design.f[fi].pts[pi].id; }
        if (MoveAllSticks(e.x, e.z) && keepArea >= 0) { g_pickArea = keepArea; g_pickId = keepId; }
        return;
    }
    if (!sel) { Say("Map: select a stick first"); return; }
    const int area = g_design.f[fi].area; const stake::P q = g_design.f[fi].pts[pi];
    if (e.kind == mapview::MapEvent::Clear) { ClearColour(area); return; }
    if (e.kind == mapview::MapEvent::Move) {
        double nx = e.x, nz = e.z;
        if (MoveStick(area, q.idx, e.x, e.z, e.y, q.id, true, &nx, &nz)) {
            g_stake = e.stake; g_pickArea = area; g_pickId = q.id;
            Say("%s %d moved %.2f %s to E %.3f  N %.3f%s", stake::kStickCol[area & 7], q.n, readout::Length(std::hypot(nx - q.x, nz - q.z)), readout::Unit(), readout::Length(nx + g_e0), readout::Length(-nz + g_n0), g_gapNote.c_str());
        } else if (!g_moveSaid) Say("Map: the move was refused");
    } else if (e.kind == mapview::MapEvent::Delete) {
        DeleteStick(area, q.idx, q.id, q.n);
    }
}
static bool ProposedHeight(size_t f, double x, double z, double* y) {
    if (g_proj.Height(f, x, z, y)) return true;
    float h; if (!g_live || !gfn::g_ok || f >= g_design.f.size() || g_design.f[f].area < 0 || !gfn::Height(g_areas, g_design.f[f].area, x, z, &h)) return false;
    *y = h; return true;
}
// the CHECK panel's report (validate.h): rebuilt only when the design, the alignments or the settings it reads change
static validate::Report g_validation; static uint64_t g_validationSig = 0; static bool g_validationOk = false;
static const validate::Report* ValidationReport() {
    const double minGap = g_independent ? 0 : MinGap(), vMin = turn::MinRadius(g_vehicle);
    uint64_t h = DesignSig();
    auto mix = [&](const void* p, size_t n) { for (size_t i = 0; i < n; i++) { h ^= ((const uint8_t*)p)[i]; h *= 1099511628211ull; } };
    mix(&readout::standard, sizeof readout::standard);
    mix(&readout::bankPercent, sizeof readout::bankPercent);
    mix(&minGap, 8); mix(&vMin, 8); mix(&g_grades.okPct, 8); mix(&g_grades.maxPct, 8); mix(&g_curveR, 8); mix(&g_curves, 1);
    mix(&g_bankPct, 8); mix(&g_speed, 8); mix(&g_eMax, 8); for (auto& [k, v] : g_bankE) { mix(&k, 8); mix(&v, 8); }
    for (auto& ft : g_design.f) { mix(&ft.area, sizeof ft.area); for (auto& q : ft.pts) { mix(&q.id, sizeof q.id); mix(&q.r, 8); } }
    for (auto& a : g_align) for (auto& b : a.bends) { mix(&b.R, 8); mix(&b.n, sizeof b.n); mix(&b.st, sizeof b.st); }
    for (auto& s : g_bank) for (auto& leg : s.skippedFalls) mix(&leg, sizeof leg);
    if (g_validationOk && h == g_validationSig) return &g_validation;
    validate::Input vi; vi.design = &g_design;
    vi.settings.gradeOkPct = g_grades.okPct; vi.settings.gradeMaxPct = g_grades.maxPct;
    vi.settings.independent = g_independent; vi.settings.minGap = minGap; vi.settings.vehicleMinRadius = vMin; vi.settings.vehicleName = g_vehicle.name;
    vi.bendRadius = [](size_t f, size_t p) {                       // the built alignments' bend at this road point, as in.bend
        if (f >= g_design.f.size() || p >= g_design.f[f].pts.size() || g_design.f[f].pad) return 0.0;
        const stake::P& q = g_design.f[f].pts[p];
        for (auto& a : g_align) if (a.feature == f) for (auto& b : a.bends)
            if (b.n == q.n && b.st != align::Straight) return b.fitR;     // too tight / too sharp bends too: their fitting radius
        return 0.0;
    };
    vi.bendBank = [](size_t f, size_t p) {                         // the same bank the blades follow, per bend
        if (f >= g_design.f.size() || p >= g_design.f[f].pts.size() || g_design.f[f].pad) return 0.0;
        const stake::P& q = g_design.f[f].pts[p];
        for (auto& a : g_align) if (a.feature == f) for (auto& b : a.bends)
            if (b.n == q.n && b.st != align::Straight) return BendBank(g_design.f[f].area, f, b.pi, b.R);
        return 0.0;
    };
    vi.bendCrown = [](size_t f, size_t p) {                        // a bend left at the crown, with the least radius that suits it
        if (f >= g_design.f.size() || p >= g_design.f[f].pts.size()) return 0.0;
        const auto& road = g_design.f[f];
        const stake::P& q = road.pts[p];
        if (road.pad || !(road.crown > 0)) return 0.0;
        for (auto& a : g_align) if (a.feature == f) for (auto& b : a.bends)
            if (b.n == q.n && b.st != align::Straight && !(BendBank(road.area, f, b.pi, b.R) > 0)) return bank::RMinCrowned(g_speed, road.crown / 100);
        return 0.0;
    };
    vi.fallSkipped = [](size_t f, uint32_t from, uint32_t to) {    // a leg crossfall the fitted bends left no room for
        return std::any_of(g_bank.begin(), g_bank.end(), [&](const auto& s) { return s.feature == f && s.FallSkipped(from, to); });
    };
    g_validation = validate::Check(vi); g_validationSig = h; g_validationOk = true;
    return &g_validation;
}

#include "pass_preview.h"

// A step, a jump and a manual restart all change the target. Rescan and clear
// are deliberately available on a different road, so the player can switch plans.
static const char* PassChangeBlock(bool inPlan) {
    if (g_follow) return "Turn tracking off to change passes.";
    if (!inPlan && g_pass.source && g_pass.source->directPad) return "Select the planned road or pad to arm tracking.";
    if (!inPlan) return "Select a road in the plan to change passes.";
    return nullptr;
}

static std::string PassRoadCode(size_t feature) {
    return feature != SIZE_MAX && feature != g_pass.source->Feature() ? g_design.f[feature].Code() : g_pass.name;
}

static std::string PassHeight(int index) {
    const double height = readout::Length(g_pass.plan.OffsetAt(index));
    return PassNumber(height) + " " + readout::Unit();
}

// Keep the original widget ID even when the player changes a binding or language.
// Long bindings fit in the tooltip, including alternate controller buttons.
static bool PassButton(const char* action, const char* id, l10n::Message msg, const char* blocked = nullptr,
                       float width = 0, bool primary = false) {
    const auto key = blocked ? std::string{} : CurrentKey(action);
    auto caption = l10n::Resolve(msg,ImGui::GetFont(),key.c_str());
    ImGui::PushFont(caption.font,0);
    const float room = width - 2*ImGui::GetStyle().FramePadding.x;
    if (std::string_view(action) == "pass next" && ImGui::CalcTextSize(caption.text).x > room) {
        ImGui::PopFont();
        caption = l10n::Resolve(l10n::UiMapNext,ImGui::GetFont(),key.c_str());
        ImGui::PushFont(caption.font,0);
    }
    std::string label = caption.text;
    if (!key.empty() && width > 0) {
        const auto full = label + "  " + key;
        if (ImGui::CalcTextSize(full.c_str()).x <= room) label = full;
    }
    if (label != id) label += std::string("###") + id;
    ImGui::BeginDisabled(blocked != nullptr);
    if (primary) {
        ImGui::PushStyleColor(ImGuiCol_Button,paper::kInk);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(20,89,87,255));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,IM_COL32(12,68,66,255));
        ImGui::PushStyleColor(ImGuiCol_Text,paper::kPaper);
    }
    const bool hit = commands::Hit(action, ImGui::Button(label.c_str(),{width,0}));
    if (primary) ImGui::PopStyleColor(4);
    if (blocked || !key.empty()) mapview::Tip(blocked ? blocked : key.c_str());
    ImGui::EndDisabled();
    ImGui::PopFont();
    return hit;
}

static void PassButtons(float width, const char* block) {
    auto& plan = g_pass.plan;
    const float available = width - ImGui::GetStyle().ItemSpacing.x;
    const float previous = std::floor(available * (available > 300*paper::S() ? .44f : .5f));
    paper::Font font(paper::fBold,paper::kCaps);
    if (PassButton("pass previous","Previous##pass",l10n::UiPassPrevious,
                   block ? block : !plan.index ? "Already on the first pass." : nullptr,previous)) plan.Step(-1);
    ImGui::SameLine();
    if (PassButton("pass next","Next pass",l10n::UiPassNextPass,
                   block ? block : plan.index == plan.Last() ? "Already on the last pass." : nullptr,available-previous,true)) plan.Step(1);
}

// The shortcuts work from the cab, where the slip has no pointer, and always say what happened.
static void PassShortcuts() {
    const int step = commands::Take("pass next") ? 1 : commands::Take("pass previous") ? -1 : 0;
    if (!step) return;
    auto& plan = g_pass.plan;
    if (!g_pass.source) { Say("No dig passes planned. Open Passes on the map first."); return; }
    if (!g_pass.Current()) { Say("Design changed. Rescan or clear the plan."); return; }
    if (g_pass.scan.failed) { Say("Check Passes on the map."); return; }
    if (!g_pass.scan.done) { Say("Scanning for passes..."); return; }
    const auto feature = SelectedFeature();
    if (const auto* block = PassChangeBlock(g_pass.Matches(feature))) { Say("%s",block); return; }
    const int before = plan.index;
    plan.Step(step);
    if (plan.index == before) Say(step > 0 ? "Already on the last pass." : "Already on the first pass.");
    else if (plan.Offset() > 0) Say("%s: pass %d of %d, %s above grade",PassRoadCode(feature).c_str(),plan.index+1,plan.Last()+1,
                                    PassHeight(plan.index).c_str());
    else Say("%s: pass %d of %d, at grade",PassRoadCode(feature).c_str(),plan.index+1,plan.Last()+1);
}

// Report the first hidden member, including branches and a fitted pad. Avoid
// walking the entire grid (many thousands of lines) on every popup frame.
static int HiddenPassArea(const trial::Run& run) {
    if (run.directPad) return g_worldHide.Has(run.directPad->top.area) ? run.directPad->top.area : -1;
    if (g_worldHide.Has(run.road.area)) return run.road.area;
    if (run.fork) for (const auto* road : run.fork->roads)
        if (g_worldHide.Has(road->surface.area)) return road->surface.area;
    if (run.pad && g_worldHide.Has(run.pad->pad.area)) return run.pad->pad.area;
    return -1;
}

static void PassOverlays(bool rough, float width) {
    ImGui::Checkbox(l10n::Display("Current pass in World (cyan)", true).get(),&g_pass.working);
    if (commands::Hit("pass show working",false)) g_pass.working = !g_pass.working;
    ImGui::Checkbox(l10n::Display(rough ? "Rough design in World" : "Finished design in World", true).get(),&g_pass.finished);
    if (commands::Hit("pass show finished",false)) g_pass.finished = !g_pass.finished;
    if (!g_pass.working && !g_pass.finished) return;
    if (!g_world) {
        mapview::PanelNote("Turn on World to see the surfaces.",width);
        if (ImGui::Button(l10n::Display("Turn on World",true).get()))
            MapEdit(mapview::MapEvent{mapview::MapEvent::ToggleWorld});
    } else if (g_pass.working && RoadsOnly()) {
        mapview::PanelNote(g_detail == kRoadOnly ? "Road only hides the cyan grid." : "Alignment only hides the cyan grid.",width);
        if (ImGui::Button(l10n::Display("Use Focus",true).get())) SetWorldDetail(kFocus);
    } else if (const int area = HiddenPassArea(*g_pass.source); area >= 0) {
        l10n::ShowLine(l10n::PassHidden,{mapview::SlotName(&g_design,area)});
        if (ImGui::Button(l10n::Display("Show in World",true).get())) {
            mapview::MapEvent show{mapview::MapEvent::World};
            show.area = area;
            MapEdit(show);
        }
    } else if (g_pass.working) {
        mapview::PanelNote(rough ? "Close the map to see this pass. The map shows rough grade." :
                                   "Close the map to see this pass. The map shows finished grade.",width);
    }
}

static void PassSettings(const TrackingTarget& target, const std::string& problem, const char* block, float width) {
    const auto& plan = g_pass.plan;
    const float k = paper::S();
    if (g_pass.Ready()) {
        // Rebound setup commands still work while the fields are folded.
        if (commands::pending == "pass scan" || commands::pending == "pass starting offset")
            g_pass.settingsOpen = true;
        ImGui::SetNextItemOpen(g_pass.settingsOpen);
        g_pass.settingsOpen = ImGui::CollapsingHeader(l10n::Display("Plan settings",true).get());
        if (!g_pass.settingsOpen) return;
        l10n::ShowLine(l10n::UiReadoutCut, {mapview::PreviewNumber(readout::Length(g_pass.scan.maxCut)), readout::Unit()});
    }
    ImGui::BeginDisabled(g_follow);
    const auto depthText = mapview::LengthField(plan.depth);
    ImGui::SetNextItemWidth(100*k);
    ImGui::InputTextWithHint("##passDepth",depthText.c_str(),g_passDepth,sizeof g_passDepth,
        ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
    ImGui::SameLine(); l10n::ShowLine(l10n::UiReadoutDepth, {readout::Unit()});
    double depth = plan.depth;
    const bool valid = !g_passDepth[0] || mapview::ParseRange(
        mapview::MetricLengthInput(g_passDepth,plan.depth).c_str(),depth,.01,10000);
    if (!valid) l10n::ShowLine(l10n::UiReadoutMinimum, {mapview::PreviewNumber(readout::Length(.01), "%.3g"), readout::Unit()});
    const auto scan = !g_pass.source ? l10n::UiPassPlanPasses : problem.empty() && !target.road ? l10n::UiPassRescanSelectedPad : l10n::UiPassRescanSelectedRoad;
    const char* noScan = g_follow ? block : !problem.empty() ? problem.c_str() : !valid ? "Enter a valid pass depth." : nullptr;
    if (PassButton("pass scan",scan.text[0],scan,noScan,width,!g_pass.source)) {
        g_pass = {};
        g_pass.source = std::make_shared<trial::Run>(target.Snapshot());
        g_pass.revision = g_geomRev;
        const auto& ft = g_design.f[target.feature];
        g_pass.element = ft.elementId;
        g_pass.name = ft.Code();
        g_pass.plan.depth = depth;
        g_passDepth[0] = g_startOffset[0] = 0;
    }
    if (g_pass.Ready()) {
        ImGui::BeginDisabled(block != nullptr);
        ImGui::SetNextItemWidth(100*k);
        ImGui::InputTextWithHint("##startOffset", l10n::Display(readout::standard ? "Start (ft)" : "Start (m)").get(),
            g_startOffset,sizeof g_startOffset,ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
        ImGui::SameLine();
        double start = 0;
        const bool parsed = mapview::ParseRange(mapview::MetricInput(g_startOffset).c_str(),start,0,10000);
        const char* noStart = block ? block : !valid ? "Enter a valid pass depth." : !parsed ? "Enter a starting offset at or above grade." : nullptr;
        if (PassButton("pass starting offset","Set starting offset",l10n::UiPassSetStartingOffset,noStart)) {
            g_pass.plan.FromOffset(depth,start);
            g_startOffset[0] = g_passDepth[0] = 0;
            g_pass.settingsOpen = false;
        }
        ImGui::EndDisabled();
    }
    ImGui::EndDisabled();
}

static void DrawPassControls() {
    TrackingTarget target;
    if (const auto selected = SelectedFeature(); selected == SIZE_MAX) target.error = "Select a point on an S&D road or pad.";
    else target = SurfaceFor(selected);
    const auto* road = target.road;
    const auto& problem = target.error;
    const bool planned = problem.empty() && g_pass.Matches(target.feature);
    const bool rough = g_pass.source && !planned ? g_pass.source->road.rough : road && road->rough;
    const char* block = PassChangeBlock(planned);
    const float k = paper::S();
    const float width = std::min(348*k,std::max(240.f,ImGui::GetIO().DisplaySize.x - 64*k));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{8*k,4*k});
    ImGui::PushStyleColor(ImGuiCol_FrameBg,IM_COL32(250,240,202,255));
    ImGui::PushStyleColor(ImGuiCol_Button,paper::Col(paper::kInk,.13f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,paper::Col(paper::kInk,.22f));
    ImGui::PushStyleColor(ImGuiCol_Header,paper::Col(paper::kInk,.1f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,paper::Col(paper::kInk,.18f));
    ImGui::PushStyleColor(ImGuiCol_CheckMark,passTeal);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
    {
        paper::Font title(paper::fBold,paper::kSection);
        ImGui::TextUnformatted(l10n::Display("S&D DIG PASSES").get());
    }
    if (g_pass.source) {
        l10n::ShowLine(l10n::UiReadoutPlan, {g_pass.name});
        if (!g_pass.source->directPad) {
            ImGui::SameLine();
            ImGui::TextUnformatted(l10n::Display(g_pass.source->road.rough ? "Rough road" : "Finished road").get());
        }
        if (g_pass.source->pad) l10n::ShowLine(l10n::UiReadoutLinked, {g_pass.source->pad->pad.Code()});
        if (g_pass.source->fork) l10n::ShowLine(l10n::UiReadoutNetwork, {std::to_string(g_pass.source->fork->roads.size())});
    }
    if (problem.empty() && !road && !planned) {
        l10n::ShowLine(l10n::PassSelected,{g_design.f[target.feature].name});
        if (const auto id = g_design.f[target.feature].elementId;
            std::any_of(g_proj.pads.begin(),g_proj.pads.end(),[id](const auto& join) { return join && join->pad.elementId == id; }))
            mapview::PanelNote("This pad only. Select a joined road to include its approach.",width);
    }
    if (road && (!planned || road->feature != g_pass.source->Feature()))
        l10n::ShowLine(planned ? l10n::PassIncluded : l10n::PassSelected,{g_design.f[road->feature].name});
    if (road && (!planned || road->rough != g_pass.source->road.rough))
        ImGui::TextUnformatted(l10n::Display(road->rough ? "Rough road" : "Finished road").get());
    if (!problem.empty() && (road || !g_pass.Ready())) mapview::PanelNote(problem.c_str(),width,paper::kRed);
    if (g_pass.source && !g_pass.Current()) mapview::PanelNote("Design changed. Rescan or clear the plan.",width,paper::kRed);
    else if (g_pass.scan.failed)
        l10n::ShowLine(l10n::UiReadoutUnmeasured, {mapview::SlotName(&g_design,g_pass.scan.failedArea)});
    else if (g_pass.source && !g_pass.scan.done) l10n::ShowLine(l10n::UiReadoutScan, {std::to_string(g_pass.scan.samples)});
    if (g_follow || (g_pass.Ready() && block)) mapview::PanelNote(block,width,paper::kRed);
    ImGui::Separator();
    if (g_pass.Ready()) {
        const auto& plan = g_pass.plan;
        const bool last = plan.index == plan.Last();
        {
            paper::Font font(paper::fBold,paper::kSection);
            l10n::ShowLine(l10n::PassCount, {std::to_string(plan.index+1),std::to_string(plan.Last()+1)});
            ImGui::PushStyleColor(ImGuiCol_Text,passTeal);
            if (!last) l10n::ShowLine(l10n::UiReadoutTarget,{PassNumber(readout::Length(plan.Offset())),readout::Unit()});
            else ImGui::TextUnformatted(l10n::Display(rough ? "Target at rough grade" : "Target at finished grade").get());
            ImGui::PopStyleColor();
        }
        if (!last) {
            const auto drop = plan.Offset() - plan.OffsetAt(plan.index+1);
            l10n::ShowLine(l10n::PassNextHeight,{PassHeight(plan.index+1),PassNumber(readout::Length(drop),false),readout::Unit()});
        } else if (plan.index && !block) mapview::PanelNote("Use Previous to return to a higher cut.",width);
        DrawPassPreview(plan,width);
        PassButtons(width,block);
        ImGui::Separator();
        PassOverlays(rough,width);
        ImGui::Separator();
        if (PassButton("pass finished grade",rough ? "Rough grade" : "Finished grade",
                       rough ? l10n::PassJumpRough : l10n::PassJumpFinished,
                       block ? block : last ? "Already on the last pass." : nullptr))
            g_pass.plan.Finish();
    }
    PassSettings(target,problem,block,width);
    if (g_pass.source) {
        ImGui::Separator();
        if (PassButton("pass clear","Clear plan",l10n::UiPassClearPlan,g_follow ? block : nullptr)) {
            g_pass = {};
            g_passDepth[0] = g_startOffset[0] = 0;
        }
    } else {
        mapview::PanelNote("The scan includes linked roads and pads. Cut depths can vary between samples.",width);
    }
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar();
}

static mapview::ToolObservation g_debugTools;
static vehicle_markers::MapFleet g_fleet;                // the map and the minimap share one 8 Hz sample
static void MapFrame(uintptr_t site, const Hud& h) {
    if (g_mapOpen) {
        double p[3] = {}; const bool have = ml->PlayerPos(site, p) != 0;
        DtMap m{}; const bool rect = DtMapRect(site, &m);
        mapview::MapInput in;
        in.settings = SettingsSnapshot();
        in.keyMouse = RadialPreset();
        const auto access = CurrentToolAccess();
        in.isMultiplayer = access.multiplayer;
        in.ownersOpen = mpown::PanelOpen();
        in.canSwitchSource = crewpoints::CurrentRole() != crewpoints::Role::None;
        if (in.isMultiplayer) in.sharing = crewpoints::SharingStatus();
        in.fromSticks = g_fromSticks;
        if (g_independent && g_projectPath.empty() && !g_atSave.empty())
            in.projectWarning = l10n::SourceUnlinked.text[0];
        in.originalVolumes = &g_vol.Result(); in.currentVolumes = &g_volCurrent.Result();
        in.volumeDensity = g_volCurrent.Design().Used().density;
        in.volumesReady = g_volOn && g_vol.Done() && g_volCurrent.Done();
        in.volumesStale = in.volumesReady && DesignSig() != g_volSig;
        in.volumesRunning = g_volOn && (g_volOrigWait || g_vol.Running() || g_volCurrent.Running());
        in.survey.originalCoverage = mapview::ReadVolumeCoverage(g_vol);
        in.survey.currentCoverage = mapview::ReadVolumeCoverage(g_volCurrent);
        in.survey.slopeReach = g_volParams.maxReach;
        in.design = &g_design; in.aligns = &g_align; in.selected = g_stake;
        if (g_live && !g_independent && !coop::viewing)
            in.curveRoles = mapview::CurveRoads(g_design,g_curvePlacements);
        in.have = have; in.px = p[0]; in.pz = p[2]; in.heading = h.heading; in.headingOk = h.headingOk;
        if (have) in.liveVehicles = g_fleet.Read(site,ml,{p[0],p[2]},GetTickCount64(),crewpoints::drivers);
        in.e0 = g_e0; in.n0 = g_n0; in.roadHalf = g_roadHalf; in.site = (uint64_t)site;
        // Keep the usual first-open map position unless the wider reference is visible.
        in.left = (h.corner & 1) ? 20.f : 18 + 270 + 12 + (g_keysCard ? kKeysCardW : 520) + 20;
        if (rect) { in.rect = true; in.rx0 = m.x0; in.rz0 = m.z0; in.rx1 = m.x1; in.rz1 = m.z1; }   // MOVE ALL stays on the map
        if (!g_independent) {
            SyncNames();
            for (int i = 0; i < 8; i++) {
                in.owners[i] = mpown::Legend(i);
                in.names[i] = g_names[i].c_str();
            }
        }
        in.banks = &g_bank; in.roadWidth = g_roadWidth;   // banked curves: edges in plan, the superelevation diagram
        in.segmentWidth = SegmentWidth; in.segmentSides = SegmentSides;
        in.roadDefaultWidth = DefaultWidth;
        in.ownWidth = OwnWidth;
        in.roadShape = [](size_t fi) { static bank::Surface straight; return RoadShapeOf(fi, straight); };
        {                                                  // secondary survey / site status moved off the HUD slip
            auto& sv = in.survey;
            sv.valid = true;
            sv.followState = g_followState == kFollowOn ? 1 : g_followState == kFollowNoLive ? 2 : g_followState == kFollowNoBuild ? 3 : g_followState == kFollowNoCurve ? 4 : 0;
            sv.followHolding = g_followState == kFollowOn && contour::Following(GetTickCount64());
            if (auto s = contour::active.load()) {
                sv.followWait=s->GraceSeconds();
                if (s->blade == contour::Blade::Game) { sv.followMode = "HOLD GRADE"; sv.followHolding = true; }
                else if (s->excavator) sv.followMode = s->Status();
                else if (s->mode == contour::Mode::Guidance) sv.followMode = "GUIDANCE ONLY";
                else if (s->mode == contour::Mode::Elevation) sv.followMode = "LIFT ONLY";
            }
            sv.followRoads = g_followN;
            if (g_world && h.design && g_worldNoCam) { sv.worldMode = "no camera yet"; sv.worldNoCam = true; }
            else if (g_world && h.design) {
                static char worldModeBuf[48];
                snprintf(worldModeBuf, sizeof worldModeBuf, "%s (%s)", WorldDetailName(true), (g_worldDepth && worlddepth::ready.load()) ? "depth" : "see-through");
                sv.worldMode = worldModeBuf;
            }
            else if (!g_world) sv.worldMode = "off";
            sv.egCapturing = h.job; sv.egProg = h.egProg; sv.egLoading = h.egLoading;
            sv.egCover = h.egCover; sv.egW = h.egW; sv.egD = h.egD; sv.egDate = h.egDate;
            sv.bend = h.bend; sv.bendState = h.bendState;
            sv.bendA = h.bendA; sv.bendB = h.bendB; sv.bendNote = h.bendNote;
            sv.bendBank = h.bendBank; sv.bendBankNote = h.bendBankNote; sv.bendBankWarn = h.bendBankWarn;
            sv.hasGameDiff = h.gameH && h.here && std::fabs(h.gameHv - h.hereDesign) >= 0.01;
            sv.gameHv = h.gameHv; sv.modHv = h.hereDesign;
            sv.features = h.features; sv.mostInFeature = h.mostInFeature;
            sv.designErr = h.designErr;
            sv.vol = h.vol; sv.volProg = h.volProg; sv.volStale = h.volStale;
            sv.volUnit = VolUnit(); sv.volScale = VolU(1.0);
            sv.origCut = h.cut; sv.origFill = h.fill;
            if (h.vol == 2) {
                const auto& c = g_volCurrent.Result().total;
                sv.remCut = c.cut; sv.remFill = c.fill; sv.completePct = c.Completion();
            }
            sv.volFeatOn = h.volFeatOn; sv.volFeat = h.volFeat; sv.fcut = h.fcut; sv.ffill = h.ffill;
        }
        // Pads needs the guest permission before a preview exists. Never carry
        // a host preview into a guest session, or a guest preview into solo.
        in.guestBake = !g_guestBake && GuestBakePlayer() > 0;
        in.guestBakeUnresolved = g_guestBakeUnresolved;
        in.guestBakeRunning = g_guestBake.has_value();
        in.guestEditing = guest_edit::run.has_value();
        if (g_map.gameBake) {
            const auto& preview = *g_map.gameBake;
            const bool allowed = preview.nativeBake
                ? !g_independent && (preview.guestBake ? in.guestBake : access.EditGameStakes())
                : in.canSwitchSource && g_projectLoaded;
            if (!g_fromSticks || !allowed) g_map.gameBake.reset();
        }
        if (!g_map.gameBake) g_guestBakePreview.reset();
        if (g_map.gameBake) {
            in.padDestination = g_independent ? ProjectBakeDestination() : g_live ? FreeColour() : -2;
            if (g_independent && in.padDestination!=-2 && (g_map.gameBake->recheckStakes ||
                (g_map.gameBake->autoDivide && g_map.gameBake->parts.empty()))) {
                const auto pending=*g_map.gameBake;
                PreviewGameBake(pending);
            }
        }
        in.canConvert = CanCopyGameStakes();
        if (g_map.importOpen && in.canConvert && SoloSession()) {
            // Offer S&D elements without a visit to S&D points first. Try once each time the panel opens.
            if (!g_projectLoaded && !g_convertLoadTried) { g_convertLoadTried = true; LoadProject(); }
            if (g_projectLoaded) {
                in.projectFeatures = &g_editor.project.features;
                in.previewPlant = [](const auto& refs, std::string& preview) {
                    stake_convert::Plan plan;
                    return PlanProjectElements(refs, plan, preview);
                };
            }
        }
        if (!g_map.importOpen) g_convertLoadTried = false;
        if (g_map.savedRoads.open) { BuildSavedRoadsFrameInput(access); in.savedRoads = &g_savedRoadsFrame; }
        else ResetSavedRoadPreviews();
        in.worldHide = g_worldHide; in.importArmed = GetTickCount64() < g_impArm ? g_impArmedIdx : -1; in.imports = &g_impList;
        if (h.recorder[0] && GetTickCount64() < h.recorderUntil) in.recorderNotice = h.recorder;
        if (h.msg[0] && GetTickCount64() < h.msgUntil) in.notice = h.msg;
        else if (g_map.full && h.bakeWarning[0]) in.notice = h.bakeWarning;
        in.now = (long long)std::time(nullptr);
        in.keyName = CurrentKey;
        in.bindingValue = SettingStr;
        if (const auto* clash=vehicle_wizard::TrackingClash()) {
            in.trackingShortcut=clash->shortcut;
            in.trackingControl=clash->control;
        }
        in.controllers = &g_controllers.bindings;
        in.deviceName = [](const controller::Button& b) { return U8(g_controllers.Name(b).c_str()); };
        if (g_map.keyEditor.gamepad) {
            in.deviceCount = g_controllers.Count();
            in.buttonPress = g_controllers.Capture();
            in.buttonHeld = g_controllers.Down(g_map.keyEditor.button);
        }
        if (g_bindingCapture.Active()) in.bindingStroke = g_bindingCapture.Read();
        if (g_map.helpOpen) {
            static std::string folder;
            folder = OutputRoot();
            in.folder = folder.c_str();
        }
        static char typingTarget[32] = "";
        if (h.typing) {                                    // Num5 manual height entry: shown inside map mode too
            in.typing = true;
            in.typed = h.typed;
            in.typingCursor = ((GetTickCount64() / 500) % 2) != 0;
            if (g_typeArea >= 0 && g_typeArea < 8 && g_typeN > 0)
                snprintf(typingTarget, sizeof typingTarget, "%s %d", g_independent ? mapview::SlotName(&g_design, g_typeArea).c_str() : stake::kStickCol[g_typeArea], g_typeN);
            else
                snprintf(typingTarget, sizeof typingTarget, "%s", h.stakeSel ? h.stakeName : "");
            in.typingTarget = typingTarget;
        }
        if (g_independent) in.continuation=[](uint32_t id,uint32_t first,uint32_t next,double x,double z) {
            const auto& project=ShownProject();
            const auto f=std::find_if(project.features.begin(),project.features.end(),[&](const auto& f){return f.elementId==id;});
            return independent::ContinueAt(project,id,first,next,x,z,
                f==project.features.end() ? ProjectSettings() : ElementSettings(f->area),g_curves);
        };
        in.exact = ProposedHeight;                         // curved roads banked, else the game's own surface
        in.surface = &g_proj.d; in.surfaceSig = g_projSig;
        in.cutSlope = g_cutSlope; in.fillSlope = g_fillSlope; in.slopeReach = g_slopeReach;
        in.vehicles = &g_rigs; in.vehicleKey = g_vehicleKey; in.vehicleNotice = g_vehicleNotice;
        in.vehicle = &g_vehicle; in.grades = g_grades;     // VEHICLE footprint, bends too tight for it, GRADES bands
        static std::string undoLab, redoLab;               // the next undo / redo step's name, on the map's buttons
        if (!g_undo.Empty()) { undoLab = g_undo.TopLabel(); in.undoLabel = undoLab.c_str(); }
        if (!g_redo.Empty()) { redoLab = g_redo.TopLabel(); in.redoLabel = redoLab.c_str(); }
        in.editStep = std::clamp(std::round(SettingNum("edit step", 0.1) / 0.02) * 0.02, 0.02, 5.0);
        in.stretches = &g_stretches;
        if (ramp::Armed(g_rampGate, NowSec())) in.rampConfirmation = g_rampGate;
        in.locked = g_lockedColours;
        in.manualPaths = 0;
        for (int a = 0; a < 8; a++) if (g_roadPaths.col[a].manual) in.manualPaths |= 1u << a;
        in.minGap = g_independent ? 0 : MinGap();
        if (g_independent) {
            in.independent = true;
            in.project = &ShownProject();
            if (g_curves) in.previewPad = PreviewPad;
            if (g_curves) in.previewFork = PreviewFork;
            if (crewpoints::CanAdopt()) in.adoptBlock = crewpoints::AdoptBlock;
            for (const auto& [tip,f] : g_forkFits)
                in.forkLength[tip] = f->finish - f->exit;
            for (const auto& join : g_proj.pads) if (join)
                in.padLength[join->road.surface.area] = join->finish - join->exit;
            in.locked = in.manualPaths = 0;
            for (const auto& f : ShownProject().features)
                if ((crew::Foreign(f.elementId) && !crewpoints::CanRequestEdit(f.area)) ||
                    g_editor.project.locks.contains(f.elementId)) in.projectLocks.Set(f.area);
            in.stretches = &g_editor.project.ramps;
            in.undoLabel = crewpoints::HistoryLabel(false);
            in.redoLabel = crewpoints::HistoryLabel(true);

        }
        if (g_map.checkOpen) in.validation = ValidationReport();   // CHECK panel: recomputed only when the design or settings change
        in.bend = [](size_t f, size_t p, mapview::MapInput::Bend* out) {   // the selection panel's radius and bank
            if (f >= g_design.f.size() || p >= g_design.f[f].pts.size() || g_design.f[f].pad) return false;
            const stake::Feature& ft = g_design.f[f]; const stake::P& q = ft.pts[p];
            for (size_t i = 0; i < g_align.size() && i < g_bank.size(); ++i) {
                const auto& a = g_align[i];
                if (a.feature != f) continue;
                out->manual = g_independent ? q.grade : GradeSetting(BendKey(ft.area, f, q));
                out->vertical = g_independent ? q.gradeRadius : GradeRadiusSetting(BendKey(ft.area, f, q));
                if (ft.area < 0 && out->manual < 0 && out->vertical < 0) {
                    out->manual = q.grade;
                    out->vertical = q.gradeRadius;
                }
                out->smoothingOff = (!g_independent && !g_live) || g_gradeRadius <= 0 || g_gradeLength <= 0 || g_followState == kFollowNoBuild;
                bank::EachGrade(g_bank[i], g_gradeRadius, g_gradeLength, GradeOverrides(a), [&](size_t j, bank::GradeBreak g) {
                    if (j < a.bends.size() && a.bends[j].n == q.n && out->breaks < 2)
                        out->length[out->breaks++] = 2 * g.half;
                });
            }
            for (auto& a : g_align) if (a.feature == f) for (auto& b : a.bends) {
                if (b.n != q.n || (b.st != align::Ok && b.st != align::Reduced)) continue;
                int how = kBankDefault;
                out->bend = true; out->R = b.R; out->requestedR = b.want; out->capR = b.capR; out->bank = BendBank(ft.area, f, q, b.R, &how);
                out->radiusSet = g_independent ? q.r > 0 : g_radius.count(BendKey(ft.area, f, q)) > 0; out->bankSet = how == kBankSet;
                return true;
            }
            return false;
        };
        if (const auto* shared = coop::SharedGround())
            in.original = [shared](float x, float z, float* y) { return shared->Height(x,z,y); };
        else if (!g_egOn && g_eg.Result().Valid() && !g_eg.Result().Empty())
            in.original = [](float x, float z, float* y) { return g_eg.Result().Height(x, z, y); };
        in.roadSnap = RoadSnapPreview;
        if (rect && dtg::g_cells) {
            in.photo = {int(m.w), int(m.h), m.x0, m.z0, m.cell,
                [site](ground_photo::Material* out) {
                    DtMaterial t[ground_photo::kMaterials];
                    const int n = DtMaterials(site, t, ground_photo::kMaterials);
                    for (int i = 0; i < n; i++) { memcpy(out[i].name, t[i].name, sizeof out[i].name); memcpy(out[i].rgb, t[i].rgb, sizeof out[i].rgb); }
                    return n;
                },
                [site](int row, int stride, int count, ground_photo::Cell* out) {
                    static std::vector<DtGroundCell> line;
                    line.resize(size_t(count));
                    if (!DtGroundCells(site, uint32_t(row), uint32_t(stride), uint32_t(count), line.data())) return false;
                    for (int i = 0; i < count; i++) out[i] = {line[i].y, line[i].material, line[i].grass};
                    return true;
                }};
        }
        in.ground = [site, rect, m](float x, float z, float* y) {
            if (rect && (x < m.x0 || x > m.x1 || z < m.z0 || z > m.z1)) return false;
            return DtGround(site, x, z, y);
        };
        if (g_map.profileOpen) {
            size_t fi=0, pi=0;
            if (g_design.At(g_stake, &fi, &pi) && !g_design.f[fi].pad && g_design.f[fi].area >= 0) {
                static profile::Road cached; static uint64_t sig=0, gen=0, cachedSite=0; static size_t feature=size_t(-1); static int area=-1; static bool valid=false; static unsigned egRev=0; static bool egOn=false; static const float* egData=nullptr;
                uint64_t nowSig=DesignSig() ^ coop::QuantityKey();
                for (const auto& q : g_design.f[fi].pts) { nowSig ^= q.id; nowSig *= 1099511628211ull; }
                if (!valid || sig!=nowSig || gen!=g_map.groundGen || feature!=fi || area!=g_design.f[fi].area || cachedSite!=uint64_t(site) || egRev!=g_egRev || egOn!=g_egOn || egData!=g_eg.Result().y.data()) {
                    const bank::Surface* surf=nullptr;                       // curves on: chainage along the arcs, as volumes / the overlay
                    for (const auto& bs : g_bank) if (bs.feature==fi && !bs.el.empty()) surf=&bs;
                    cached=profile::Build(g_design.f[fi], in.original, in.ground, 2, surf);
                    // The editable points retain their authored heights. The
                    // proposed profile follows the same blend as the blade.
                    if (fi < g_proj.pads.size() && g_proj.pads[fi])
                        for (auto& q : cached.samples) g_proj.Height(fi,q.x,q.z,&q.proposed);
                    sig=nowSig; gen=g_map.groundGen; feature=fi; area=g_design.f[fi].area; cachedSite=uint64_t(site); egRev=g_egRev; egOn=g_egOn; egData=g_eg.Result().y.data(); valid=true;
                }
                in.profileRoad=&cached; in.profileFeature=fi; in.profileArea=area;
                static bank::Surface straight;
                auto shape=RoadShapeOf(fi,straight);
                in.profileSurface=shape.surface;
                in.profileHeight=std::move(shape.height);
            }
        }
        in.worldOn = g_world;
        in.worldDepthOn = g_worldDepth;
        in.worldDetailName = WorldDetailName();
        in.followCurvesOn = g_follow;
        in.passPlanned = bool(g_pass.source);
        in.drawPassControls = DrawPassControls;
        in.hudOn = h.on;
        in.volumesOn = g_volOn;
        in.areaSurveyOn = g_egOn;
        in.followingHost = access.followingHost;
        if (in.isMultiplayer) {
            in.syncPlayer = access.player;
            in.autoSync = coop::enabled;
            in.networkStatus = coop::NetworkStatus();
            in.syncBusy = coop::state.requested || bool(coop::state.pending);
        }
        if (in.isMultiplayer && !in.independent) {
            in.syncSurvey = coop::LocalSurvey();
            in.syncExported = coop::state.player==0 && !coop::state.path.empty();
            in.syncStatus = coop::Status();
            in.syncChecks = coop::Panel();
            in.syncQuantities = coop::QuantityStatus();
        }
        crewpoints::CheckAdoption();
        if (!g_mapWinLoaded) LoadMapWindow();
        if (recorder::debug.Enabled()) mapview::observing = &g_debugTools;
        mapview::Draw(g_map, in, &g_mapOpen);
        mapview::observing = nullptr;
        SaveMapWindow();
        RefreshMapVolumes();
        for (const mapview::MapEvent& e : g_map.events) MapEdit(e, have, p);
        CheckTrackingTarget();
    } else if (g_map.edit || g_map.moveAll) mapview::LeaveEdit(g_map);   // closed by the key or a new site: EDIT off too
    if (!g_mapOpen || !g_map.convertConfirmUntil) g_plantPreview.reset();
    if (!g_mapOpen) { g_map.reportOpen = false; g_map.ClearBakeFault(); g_map.gameBake.reset(); g_map.continueRoad.reset(); g_map.keyEditor = {}; crewpoints::EndAdoption(); }
    MapMouse();
}

// What the mod costs each frame, logged once a minute (modloader.log "perf: ..."): its update and its drawing,
// average and worst in ms, against the time between frames, so a report of low FPS shows the mod's share.
namespace perf {
static double Now() { static LARGE_INTEGER f{}; if (!f.QuadPart) QueryPerformanceFrequency(&f); LARGE_INTEGER t; QueryPerformanceCounter(&t); return double(t.QuadPart) * 1000.0 / double(f.QuadPart); }
struct Acc { double sum = 0, max = 0; void Add(double ms) { sum += ms; if (ms > max) max = ms; } };
static Acc g_update, g_draw, g_frame; static unsigned g_n = 0, g_slow = 0; static double g_last = 0, g_since = 0;
static void Frame(double update, double draw) {
    const double now = Now();
    if (g_last > 0) g_frame.Add(now - g_last);
    g_last = now;
    if (!g_since) g_since = now;
    g_update.Add(update); g_draw.Add(draw); g_n++;
    if (update + draw > 2.0) g_slow++;
    if (now - g_since < 60000 || g_n < 2) return;
    ml->Log(MOD, "perf: %u frames, %.0f fps; the mod's update avg %.3f / max %.2f ms, drawing avg %.3f / max %.2f ms; "
                 "frames where the mod took over 2 ms: %u; frame time avg %.2f / max %.1f ms",
            g_n, g_n * 1000.0 / (now - g_since), g_update.sum / g_n, g_update.max, g_draw.sum / g_n, g_draw.max, g_slow,
            g_frame.sum / std::max(1u, g_n - 1), g_frame.max);
    g_update = g_draw = g_frame = Acc(); g_n = g_slow = 0; g_since = now;
}
}  // namespace perf
static size_t ActiveUndoDepth() { return g_independent ? g_editor.undo.size() : g_undo.Size(); }
static const char* ProjectStatus() {
    if (!g_projectPath.empty()) return g_projectVersion ? "Saved project" : "New project";
    return !g_projectDraft.empty() ? "Draft" : "Session only";
}
// Keep this label steady until the game confirms a save.
static const char* SlipProjectStatus() {
    if (!g_projectPath.empty()) return ProjectStatus();
    return g_atSave.empty() ? "Draft" : "Unlinked draft";
}
static void AddVolumeSnapshot(evidence::Object& snapshot, const Hud& h) {
    if (h.vol != 2) return;
    // Keep "missing" as the original footprint count for existing readers.
    snapshot.Add("cut_m3", h.cut).Add("fill_m3", h.fill).Add("stale", h.volStale).Add("missing", h.volMissing);
    evidence::Object coverage;
    coverage.Add("slope_reach_m", g_volParams.maxReach);
    auto addCoverage = [&](const char* name, const vol::Job& job) {
        const auto counts = mapview::ReadVolumeCoverage(job);
        if (counts.ready) coverage.Add(name, evidence::Object{}
            .Add("missing_footprint", counts.missingFootprint)
            .Add("missing_slope_band", counts.missingSlopeBand)
            .Add("clipped_slope_band", counts.clippedSlopeBand));
    };
    addCoverage("original", g_vol);
    addCoverage("current", g_volCurrent);
    snapshot.Add("volume_coverage", coverage);
    if (g_volCurrent.Done()) {
        const auto& c = g_volCurrent.Result().total;
        if (c.cells > c.missing || c.slopeArea > 0)
            snapshot.Add("remaining_cut_m3", c.cut).Add("remaining_fill_m3", c.fill);
        if (c.cells > c.missing) snapshot.Add("completion_pct", c.Completion());
    }
}

static void AddRadialSnapshot(evidence::Object& snapshot);
// Measure the cutting edge even before arming and after a dropout. The
// direction describes the edge in world space, not the tool's pitch joint.
static void CaptureEdge(evidence::Object& tracking, bool activeOnly = false) {
    if (!g_machine || !SeatSession() || !contour::Supported() ||
        contour::Detect(g_machine)==contour::Driver::None) return;
    trial::Edge e{},raw{};
    if (!vehicle_wizard::SeatEdge(e,&raw)) {
        // Preserve the rejected contact separately. Never use it for guidance.
        if (trial::Valid(raw)) {
            evidence::Object rejected;
            rejected.Add("x",raw.x).Add("y",raw.y).Add("z",raw.z).Add("width_m",raw.width)
                .Add("dx",raw.dx).Add("dy",raw.dy).Add("dz",raw.dz);
            tracking.Add("rejected_contact",rejected);
        }
        return;
    }
    evidence::Object pose;
    const bool teeth=vehicle_wizard::ui.machine==g_machine && vehicle_wizard::ui.estimatedTeeth;
    if (teeth) pose.Add("source","estimated tooth line");
    else if (raw.x!=e.x || raw.y!=e.y || raw.z!=e.z)
        pose.Add("contact_x",raw.x).Add("contact_y",raw.y).Add("contact_z",raw.z);
    pose.Add("x",e.x).Add("y",e.y).Add("z",e.z).Add("width_m",e.width)
        .Add("dx",e.dx).Add("dy",e.dy).Add("dz",e.dz)
        .Add("tip_delta_m",e.width*e.dy);
    auto compare = [&](const trial::Run& run) {
        trial::Errors errors{};
        if (trial::Sample(run,e,0,&errors)) {
            pose.Add("coverage","full").Add("target_y", e.y-errors.centre).Add("centre_error_m",errors.centre)
                .Add("plus_error_m",errors.plus).Add("minus_error_m",errors.minus)
                .Add("target_delta_m",e.width*e.dy-(errors.plus-errors.minus));
        } else {
            double y;
            if (trial::Target(run,e.x,e.z,&y))
                pose.Add("coverage","tip out").Add("centre_error_m",e.y-y);
            else pose.Add("coverage","centre out");
        }
    };
    if (g_trial && g_trial->machine==g_machine) compare(*g_trial);
    else if (!activeOnly && (g_independent || TrackStakes())) {
        const auto selected=SelectedTrackingTarget();
        if (selected.error.empty()) {
            auto run = selected.Snapshot();
            if (selected.road && !teeth) run.tipAllowance = contour::BladeTipAllowance(e.width);
            if (g_pass.Ready()) run.workingOffset = g_pass.plan.Offset();
            compare(run);
        }
    }
    tracking.Add("edge",pose);
}
static void CaptureBladeWarning(evidence::Object& out,const contour::Session& s,
                                const blade_warning::Reading& r,uint64_t now) {
    if (s.excavator || s.driver==contour::Driver::Guidance || s.driver==contour::Driver::Loader) return;
    evidence::Object blade;
    blade.Add("state",r.Settling(now) ? "SETTLING" : r.Alert(now) ? "OFF PLANE" : r.since ? "PENDING" : "ON GRADE")
        .Add("error_m",r.error).Add("at",std::isfinite(r.held) ? "lowest" : r.tip ? "tip" : "centre").Add("tolerance_m",r.tolerance)
        .Add("centre_error_m",r.errors.centre).Add("plus_error_m",r.errors.plus).Add("minus_error_m",r.errors.minus)
        .Add("measured",r.travel.measured);
    if (std::isfinite(r.held)) blade.Add("far_side_m",r.FarSide());
    if (s.easesDown) blade.Add("eased",s.eased.load()).Add("easing",s.easing==contour::Ease::Phase::Cut ? "no" :
        s.easing==contour::Ease::Phase::Raise ? "raising" : "holding");
    if (r.line.tip>0) blade.Add("crown_centre_m",r.line.centre).Add("crown_tip_m",r.line.tip);
    if (r.since) blade.Add("direction",r.Direction()).Add("limit",r.Stop());
    if (r.travel.measured) {
        const auto& rig=s.bladeRig;
        blade.Add("lift_deg",r.travel.lift).Add("tilt_deg",r.travel.tilt)
            .Add("lift_min_deg",rig.lift.low).Add("lift_max_deg",rig.lift.high)
            .Add("tilt_min_deg",rig.tilt.low).Add("tilt_max_deg",rig.tilt.high);
    }
    out.Add("blade_warning",blade);
}

static void AddBucketControls(evidence::Object& out, const contour::Session& s) {
    out.Add("boom_input",s.inputLift.load()).Add("boom_output",s.boomOutput.load())
       .Add("stick_input",s.stickInput.load()).Add("stick_output",s.stickOutput.load())
       .Add("curl_input",s.curlInput.load()).Add("curl_output",s.curlOutput.load());
}
static void AddBladeOwner(evidence::Object& out, const contour::Session& s) {
    if (s.driver==contour::Driver::Dozer) {
        out.Add("sd_lift_command",s.commandedLift.load()).Add("sd_tilt_command",s.commandedTilt.load())
           .Add("lowering_stalled",s.loweringStalled.load());
        if (const auto ram=s.stockLift.load(); ram.measured)
            out.Add("lift_deg",ram.angle).Add("lift_min_deg",ram.low).Add("lift_max_deg",ram.high)
               .Add("full_down",ram.FullDown());
    }
    if (!s.sharesHold) return;
    const auto blade = s.blade.load();
    out.Add("blade_owner",blade == contour::Blade::Game ? "hold grade" : blade == contour::Blade::Idle ? "released" : "s&d")
        .Add("hold_handovers",s.handovers.load()).Add("hold_returns",s.returns.load()).Add("hold_refusals",s.refusals.load())
        .Add("hold_offset_m",s.gameOffset);
    if (const float gap = s.holdGap; std::isfinite(gap)) out.Add("hold_surface_gap_m",gap);
    if (const float gap = s.roadGap; std::isfinite(gap)) out.Add("road_gap_m",gap);
}
static void CapturePlaytest() {
    session::Timer timer{session::costs.capture};
    using evidence::Object;
    Object settings, bindings, snapshot;
    settings.Add("pad max edge m", g_padMaxEdge).Add("blades follow curves", g_contourEnabled)
        .Add("track target", settings_spec::kTrackTargets[g_trackUnderBlade ? 0 : 1])
        .Add("excavator limiter",contour::LimiterName()).Add("coverage wait s", contour::coverageWaitMs / 1000.).Add("off plane tolerance m", g_offPlaneTol)
        .Add("hold grade handover cm", std::round(contour::holdHandover * 100))
        .Add("loader capture cm", contour::loaderCaptureCm)
        .Add("bank percent", g_bankPct).Add("bank max percent", g_eMax).Add("design speed kmh", g_speed)
        .Add("grade radius m", g_gradeRadius).Add("grade length m", g_gradeLength)
        .Add("bank runoff m", g_bankRunoff).Add("bank runoff on tangent", g_bankTan)
        .Add("road width m", g_roadWidth).Add("road half width", g_roadHalf)
        .Add("road curves", g_curves).Add("curve radius", g_curveR).Add("curve stick spacing", g_curveSpacing)
        .Add("cut slope", g_cutSlope).Add("fill slope", g_fillSlope).Add("slope reach m", g_slopeReach)
        .Add("origin easting", g_e0).Add("origin northing", g_n0).Add("survey spacing", g_spacing);
    for (const char* key : {"hud corner", "world side slopes", "minimap lines", "stakeout from", "design vehicle", "vehicle wheelbase m", "vehicle length m",
         "vehicle width m", "vehicle steer deg", "grade ok percent", "grade max percent", "readout units", "bank units", "volume units",
         "undo steps", "edit step", "playtest mode", "radial mouse"}) settings.Add(key, SettingStr(key));
    for (const char* key : {"show hud", "show map", "show keys", "cycle slip", "area survey", "radius up", "radius down",
         "minimap zoom in", "minimap zoom out",
         "next stake", "previous stake", "next colour", "nearest stake", "clear selection", "show in world",
         "radial key", "select target", "clear target", "select target alternate", "clear target alternate",
         "raise stake", "lower stake", "level colour", "grade road", "move stake here", "add point here", "snap to curve",
         "snap to edge", "curve radius up", "curve radius down", "curve bank up", "curve bank down",
         "place curve sticks", "bake bank to pad", "loop road", "loop stick later", "export design", "import design", "world detail", "volumes",
         "delete stake", "undo edit", "redo edit", "type height", "follow curves", "toggle limiter", "cycle limiter", "calibrate vehicle", "independent design", "group owners"}) {
        char keyName[96]{};
        if (ml->KeyName(MOD, key, keyName, sizeof keyName)) bindings.Add(key, keyName);
    }
    std::string sticks = "[";
    for (size_t fi = 0; fi < g_design.f.size(); ++fi) {
        const auto& ft = g_design.f[fi];
        for (const auto& q : ft.pts) {
            if (sticks.size() > 1) sticks += ',';
            Object pt;
            pt.Add("area", ft.area).Add("id", q.id).Add("number", q.n).Add("pad", ft.pad)
              .Add("x", q.x).Add("y", q.y).Add("z", q.z)
              .Add("radius", ChosenR(ft.area, fi, q)).Add("bank", ChosenBank(ft.area, fi, q));
            for (const auto& a : g_align) if (a.feature == fi) for (const auto& b : a.bends)
                if (q.n == b.n && (b.st == align::Ok || b.st == align::Reduced))
                    pt.Add("effective_radius", b.R).Add("effective_bank", BendBank(ft.area, fi, q, b.R));
            sticks += pt.Json();
        }
    }
    const auto& h = g_hud;
    Object tracking;
    if (g_pass.Ready()) tracking.Add("pass",g_pass.plan.index+1).Add("pass_count",g_pass.plan.Last()+1)
        .Add("working_offset_m",g_pass.plan.Offset()).Add("pass_depth_m",g_pass.plan.depth)
        .Add("sampled_max_cut_m",g_pass.scan.maxCut).Add("pass_target",g_pass.name);
    tracking.Add("enabled", g_follow).Add("following", contour::Following(GetTickCount64()))
        .Add("native_hold", contour::Holding(g_machine)).Add("machine",TrackingMachine());
    CaptureEdge(tracking);
    if (vehicle_wizard::ui.eligible) tracking.Add("calibration",vehicle_wizard::Snapshot());
    if (auto s = contour::active.load()) {
        tracking.Add("driver", contour::DriverName(s->driver)).Add("mode",grade_profile::Label(s->mode))
            .Add("edge_width_m",s->edgeWidth).Add("lift_reads",s->liftReads.load()).Add("cross_reads",s->crossReads.load())
            .Add("updates", s->updates.load()).Add("tip_misses", s->tipMisses.load())
            .Add("recovered", s->recovered.load());
        AddBladeOwner(tracking,*s);
        if (s->driver==contour::Driver::Loader) loader_height::Record(tracking,*s);
        if (auto face=s->adjacentFace.load()) tracking.Add("adjacent_slope",std::abs(face)==1?"cut":"fill");
        if (s->BucketGuide()) {
            tracking.Add("bucket_guidance",true).Add("braking",false);
            if (s->HasSample()) tracking.Add("lowest_clearance_m",s->gapM.load());
        }
        if (s->excavator) {
            if (s->driver==contour::Driver::Native)
                tracking.Add("hold_owned",s->hold.owned.load()).Add("hold_starts",s->hold.engaged.load())
                    .Add("loader_lift_limit",s->hold.liftLimit.load());
            tracking.Add("bucket_state",s->Status()).Add("limited_steps",s->limitReads.load())
                .Add("limiter",contour::LimiterName()).Add("stick_limited_steps",s->stickLimited.load())
                .Add("curl_limited_steps",s->curlLimited.load()).Add("last_down_cap",s->downScale.load());
            if (s->driver==contour::Driver::Excavator) {
                AddBucketControls(tracking,*s);
                tracking.Add("boom_limited_steps",s->boomLimited.load());
            }
            if (s->coverage!=contour::Coverage::None) tracking.Add("lowest_clearance_m",s->gapM.load());
        }
        if (s->HasSample()) {
            tracking.Add("lift_error_m", s->lift.load()).Add("tilt_error_m", s->tilt.load());
            CaptureBladeWarning(tracking,*s,s->bladeWarning.latest.load(),GetTickCount64());
        }
        if (g_independent) tracking.Add(s->run->directPad ? "pad" : "road", mapview::SlotName(&g_design,
            s->run->chain && SelectedFeature()<g_design.f.size() ? g_design.f[SelectedFeature()].area : s->run->Area()));
    }
    if (g_independent) snapshot.Add("project_status", ProjectStatus());
    snapshot.Add("solo", SoloSession()).Add("save_solo", g_saveSolo).Add("machine_detected", g_machine != 0).Add("restore_pending", g_restorePoints)
        .Add("independent", g_independent).Add("tracking", tracking).Add("grade_sticks_equipped", g_nativeSticks)
        .Add("draw_tool", g_mapOpen ? g_map.pen.kind : 0).Add("draft_points", g_mapOpen ? g_map.pen.draft.size() : 0)
        .Add("volumes_on", g_volOn).Add("volumes_detail", g_volOn && g_volDetail)
        .Add("site", g_atSite).Add("save", g_atSave).Add("live", g_live).Add("map_open", g_mapOpen)
        .Add("edit", g_mapOpen && g_map.edit).Add("world", g_world).Add("selected", h.stakeSel ? h.stakeName : "")
        .Add("settings", settings).Add("bindings", bindings).Add("undo_depth", ActiveUndoDepth()).Add("undo_cap", g_undo.Cap()).Raw("sticks", sticks + "]")
        .Add("layers", Object{}.Add("contours", g_map.contours).Add("proposed", g_map.proposed)
            .Add("tint", g_map.tint).Add("vehicle", g_map.vehicle).Add("grades", g_map.grades)
            .Add("curves", g_map.curves).Add("bank_panel", g_map.bankPanel).Add("ppm", g_map.ppm))
        .Add("ramp", Object{}.Add("area", g_map.ramp.area).Add("from", g_map.ramp.from).Add("to", g_map.ramp.to))
        .Add("perf", session::window.Summary(g_atSite, g_atSave));
    if (h.have) {
        snapshot.Add("x", h.x).Add("z", h.z);
        float original;
        const auto* survey = coop::SharedGround();
        if (!survey && coop::LocalSurvey()) survey = &g_eg.Result();
        if (survey && survey->Height(float(h.x), float(h.z), &original))
            snapshot.Add("original_m", original);
        if (h.ground) snapshot.Add("current_m", h.elev);
        if (h.here) snapshot.Add("design_m", h.hereDesign);
    }
    AddVolumeSnapshot(snapshot, h);
    AddRadialSnapshot(snapshot);
    evidence::Capture(snapshot);
}

static void MeasureSession(double frame, double update, double draw) {
    char name[192];
    snprintf(name, sizeof name, "%s/%zu/%.2f/%d%d%d%d%d%d%d%d/%d/%d", g_mapOpen ? "map" : "world",
        g_hud.stakes, g_mapOpen ? g_map.ppm : 0., g_world, g_mapOpen && g_map.contours, g_mapOpen && g_map.proposed,
        g_mapOpen && g_map.tint, g_mapOpen && g_map.curves, g_mapOpen && g_map.grades, g_mapOpen && g_map.vehicle,
        g_mapOpen && g_map.cfContours, g_detail, g_mapOpen ? int(g_map.shade) : 0);
    session::FinishFrame(name, frame, update, draw, g_atSite, g_atSave, evidence::Event);
}

static fpselect::Hold g_fpHold;
static fpselect::Ref g_fpTarget{-1, 0};
static bool g_fpWaitingForCentre = false;
static bool g_fpPickColour = false;
static bool g_fpClearLatch = false;
static fpselect::Vec g_fpLastForward{0,0,0};
static RadialMouse g_fpMouse = RadialMouse::Three;
static radial::MovePlan g_fpPlan;
static bool g_fpPreviewed = false;

// A gold target can override the turquoise selection. Record both IDs and
// the last displayed destination so a Move can be checked against its preview.
static void AddRadialSnapshot(evidence::Object& snapshot) {
    const auto selected = independent::At(g_design, g_stake);
    if (selected.Ok()) snapshot.Add("selected_ref", evidence::Object{}.Add("area", selected.area).Add("id", selected.id));
    evidence::Object wheel;
    wheel.Add("open", g_fpOpen);
    if (g_fpOpen) {
        wheel.Add("chooser", g_fpPickColour).Add("sector", g_fpHold.wheelSector).Add("page", g_fpHold.page);
        if (!g_fpPickColour && g_fpTarget.area >= 0) {
            wheel.Add("area", g_fpTarget.area).Add("id", g_fpTarget.id);
            if (g_fpPreviewed && g_fpPlan.point < g_fpPlan.after.size()) {
                const auto& dest = g_fpPlan.after[g_fpPlan.point];
                if (dest.id == g_fpTarget.id)
                    wheel.Add("move_x", dest.x).Add("move_z", dest.z).Add("automatic", g_fpPlan.automatic);
            }
        }
    }
    snapshot.Add("radial", wheel);
}

static void ResetRadial() {
    g_fpHold = {};
    g_fpHold.dismissed = true; // a press already in progress belongs to the old context
    g_fpTarget = {-1, 0};
    g_fpPreviewed = false;
    g_fpOpen = g_fpPickColour = g_fpWaitingForCentre = g_fpClearLatch = false;
    MapMouse();
}
void crewpoints::CancelPointWheel(int player) {
    if ((g_fpOpen || g_fpHold.down) && crew::Owner(g_fpTarget.area)==player) ResetRadial();
}
static void PlacePointHere(uintptr_t site, int area, bool road) {
    double pos[3]{};
    if (area < 0 || (!g_independent && area > 7)) return;
    if (!ml->PlayerPos(site, pos) || !std::isfinite(pos[0]) || !std::isfinite(pos[2])) {
        Say("Place %s: position unavailable", g_independent ? "point" : "stick");
        return;
    }
    float gy = NAN;
    const bool ground = DtGround(site, float(pos[0]), float(pos[2]), &gy) && std::isfinite(gy);
    if (!ground) { Say("Place %s: no ground elevation at your feet", g_independent ? "point" : "stick"); return; }
    if (g_independent) {
        mapview::MapEvent e;
        e.kind = mapview::MapEvent::Add;
        e.area = area; e.road = road;
        e.x = pos[0]; e.z = pos[2]; e.y = gy;
        if (ProjectEdit(e)) {
            g_map.addColour = area;
            g_map.addRoad = road;
            Say("%s point placed at your feet", mapview::SlotName(&g_design, area).c_str());
        }
        return;
    }
    guest_edit::Action action;
    if (PrepareNativeMutation() && action.Begin()) AddStick(area, pos[0], pos[2], double(gy));
}
// The road or pad the player last changed, otherwise the selected one. Baked
// pads are snapshots of a road, so an extra stake would spoil their grade.
static int LastEditedElement() {
    auto exists = [](int area) {
        return std::any_of(g_design.f.begin(), g_design.f.end(), [&](const auto& f) { return f.area == area && !f.pts.empty(); });
    };
    int area = -1;
    if (g_independent) area = g_lastProjectArea;
    else if (!g_undo.Empty() && !g_undo.At(g_undo.Size()-1).empty()) area = g_undo.At(g_undo.Size()-1).front().area;
    return area >= 0 && exists(area) ? area : independent::At(g_design, g_stake).area;
}
static void AddPointKey(uintptr_t site, bool shift, bool blocked) {
    // Drain blocked presses, as for the other edit keys.
    if (!ShortcutPressed("add point here", false, shift) || blocked || g_mapOpen) return;
    if (g_machine) { Say("Leave the machine to add a point where you stand."); return; }
    const int area = LastEditedElement();
    if (area < 0) { Say("Edit or select a road or pad first."); return; }
    const auto f = std::find_if(g_design.f.begin(), g_design.f.end(), [&](const auto& q) { return q.area == area; });
    if (!g_independent && !g_roadBakes[area].pad.empty()) { Say("That colour is a baked pad. Select a road or pad to add to."); return; }
    if (Locked(area)) { RefuseLocked(area, "Add point"); return; }
    PlacePointHere(site, area, !f->pad);
}
static HWND RadialWindow() {
    HWND window = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId() ? window : nullptr;
}
static bool CentreRadialCursor() {
    HWND window = RadialWindow();
    RECT client{};
    if (!window || !GetClientRect(window, &client) ||
        client.right <= 0 || client.bottom <= 0) return false;
    POINT centre{client.right / 2, client.bottom / 2};
    return ClientToScreen(window, &centre) && SetCursorPos(centre.x, centre.y);
}
static bool RadialHeld() {
    if (g_fpMouse == RadialMouse::Off) return false;
    if (g_fpMouse == RadialMouse::Right) return RadialWindow() && (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
    return ShortcutHeld(g_fpMouse == RadialMouse::Five ? "select target" : "select target alternate");
}
// Called after all wheel steps, including while hovering before the first step.
// Native marks and radius choices can change before the next geometry refresh.
static bool RadialBendTarget(size_t fi, size_t pi) {
    const auto& f=g_design.f[fi];
    return independent::BendControl(f,pi,PointBend(fi,f.pts[pi].n)!=nullptr);
}
static bool RadialValue(int sector, size_t fi, size_t pi, l10n::Line& value, ImFont* face = nullptr) {
    using mapview::PreviewNumber;
    if ((sector==1 || sector==2) && !RadialBendTarget(fi,pi)) return false;
    const auto& f = g_design.f[fi];
    const auto& q = f.pts[pi];
    if (sector == 0) {
        double y = q.y;
        if (!g_independent && !LiveStakeHeight(f.area, q, &y)) return false;
        value = l10n::Format(l10n::WheelHeight, face, {PreviewNumber(readout::Length(y)), readout::Unit()});
    } else if (sector == 3) {
        double length = 0, limit = 0;
        if (!GradeBreakLength(fi, pi, length, limit, false)) return false;
        const auto key = BendKey(f.area, fi, q);
        const double manual = g_independent ? q.grade : GradeSetting(key);
        const double radius = g_independent ? q.gradeRadius : GradeRadiusSetting(key);
        value = l10n::Compose(face, [&](l10n::Sentence& tr) {
            return tr(l10n::WheelBreak, {PreviewNumber(readout::Length(length)), readout::Unit(),
                                         manual >= 0 ? "" : tr(radius >= 0 ? l10n::WheelByRadius : l10n::WheelAuto)});
        });
    } else {
        const auto* b = PointBend(fi, q.n);
        const bool curve = b && (b->st == align::Ok || b->st == align::Reduced);
        if (sector == 1) {
            if (!b && !g_independent) return false;
            const double chosen = ChosenR(f.area, fi, q);
            // the drawn curve's radius, and the most its legs allow (align::LimitRadius stops the scroll there)
            const double r = b ? align::CurrentRadius(*b) : chosen > 0 ? chosen : g_curveR;
            auto radius = PreviewNumber(readout::Length(r));
            const auto unit = readout::Unit();
            if (curve && b->capR > 0 && r >= b->capR - 1e-6)
                value = l10n::Format(l10n::WheelLimit, face, {radius, unit});
            else if (curve && b->capR > 0)
                value = l10n::Format(l10n::WheelCap, face, {radius, unit, PreviewNumber(readout::Length(b->capR)), unit});
            else value = l10n::Format(l10n::WheelRadius, face, {radius, unit});
        } else {
            if (!curve && !g_independent) return false;
            int how = kBankDefault;
            double pct = q.b;
            if (curve) pct = BendBank(f.area, fi, q, b->R, &how);
            else if (pct >= 0) how = kBankSet;
            else pct = g_bankPct;
            value = l10n::Compose(face, [&](l10n::Sentence& tr) {
                return tr(readout::bankPercent ? l10n::WheelBankPct : l10n::WheelBank, {PreviewNumber(readout::Slope(pct), "%.1f"),
                                            how == kBankSet ? "" : tr(how == kBankAuto ? l10n::WheelAuto : l10n::WheelDefault)});
            });
        }
    }
    return true;
}
// #56: the radial's road tools. The whole road's width (as the map's WHOLE ROAD WIDTH: it replaces leg widths), and
// what Road centre / Road edge would do, for the hint.
static bool RoadWidthNow(size_t fi, double* width, bool* uniform) {
    if (fi >= g_design.f.size()) return false;
    const auto& road = g_design.f[fi];
    if (road.pad || road.unlinked || road.area < 0 || road.pts.size() < 2) return false;
    const double base = DefaultWidth(road);
    const size_t n = road.pts.size(), legs = road.closed && n > 2 ? n : n - 1;
    *width = SegmentWidth(road.area, road.pts[0].id, road.pts[1].id, base); *uniform = true;
    for (size_t i = 1; i < legs; ++i)
        if (SegmentWidth(road.area, road.pts[i].id, road.pts[(i + 1) % n].id, base) != *width) { *uniform = false; *width = base; break; }
    return true;
}
static void RoadWidthStep(size_t fi, size_t pi, int steps) {
    double width; bool uniform;
    if (!RoadWidthNow(fi, &width, &uniform)) { Say("Road width: aim at a road point"); return; }
    const double to = std::clamp(width + readout::WidthStepM() * steps, settings_spec::kMinRoadWidthM, settings_spec::kMaxRoadWidthM);
    if (uniform && std::fabs(to - width) < 1e-9) { Say("Road width: already %.4g %s", readout::Length(width), readout::Unit()); return; }
    mapview::MapEvent e{mapview::MapEvent::WholeRoadWidth};
    e.widthStep=readout::WidthStepM()*steps;
    e.refs = {{g_design.f[fi].area, g_design.f[fi].pts[pi].id}};
    e.value = settings_spec::WidthValue(to);
    MapEdit(e);
}
// the leg a radial Leg width step changes: the one ahead of the point, else (an open road's last point) the one behind
static bool LegOf(size_t fi, size_t pi, size_t* other) {
    if (fi >= g_design.f.size()) return false;
    const auto& road = g_design.f[fi];
    const size_t n = road.pts.size();
    if (road.pad || road.unlinked || road.area < 0 || n < 2 || pi >= n) return false;
    if (pi + 1 < n) *other = pi + 1;
    else if (road.closed && n > 2) *other = 0;
    else *other = pi - 1;
    return road.pts[pi].id && road.pts[*other].id;
}
static void LegWidthStep(size_t fi, size_t pi, int steps) {
    size_t o;
    if (!LegOf(fi, pi, &o)) { Say("Leg width: aim at a road point"); return; }
    const auto& road = g_design.f[fi];
    const double width = SegmentWidth(road.area, road.pts[pi].id, road.pts[o].id, DefaultWidth(road));
    const double to = std::clamp(width + readout::WidthStepM() * steps, settings_spec::kMinRoadWidthM, settings_spec::kMaxRoadWidthM);
    if (std::fabs(to - width) < 1e-9) { Say("Leg width: already %.4g %s", readout::Length(width), readout::Unit()); return; }
    mapview::MapEvent e{mapview::MapEvent::SegmentWidth};
    e.widthStep=readout::WidthStepM()*steps;
    e.refs = {{road.area, road.pts[pi].id}, {road.area, road.pts[o].id}};
    e.value = settings_spec::WidthValue(to);
    MapEdit(e);
}
// The same leg in road order, which the lanes, the grade and the crossfall follow.
static roadtools::Leg RadialLeg(size_t fi, size_t pi) {
    size_t o;
    return LegOf(fi, pi, &o) ? roadtools::LegAt(g_design, fi, pi, {}) : roadtools::Leg{};
}
static bank::Width LegLanes(const roadtools::Leg& leg) {
    return SegmentSides(leg.road->area, leg.From().id, leg.To().id, DefaultWidth(*leg.road));
}
// One side only. Left and right are as seen looking along the road (bank::SeenSides).
static void LaneWidthStep(size_t fi, size_t pi, int steps, bool left) {
    const auto leg = RadialLeg(fi, pi);
    if (!leg) { Say("Lane width: aim at a road point"); return; }
    const auto lanes = LegLanes(leg);
    const double seenLeft = lanes.Right(), seenRight = lanes.Left();
    const double now = left ? seenLeft : seenRight, other = left ? seenRight : seenLeft;
    const double to = std::clamp(now + readout::WidthStepM() * steps, settings_spec::kMinRoadWidthM,
        std::max(settings_spec::kMinRoadWidthM, settings_spec::kMaxRoadWidthM - other));
    if (std::fabs(to - now) < 1e-9) { Say("Lane width: already %.4g %s", readout::Length(now), readout::Unit()); return; }
    mapview::MapEvent e{mapview::MapEvent::SegmentSides};
    e.widthStep=readout::WidthStepM()*steps; e.leftLane=left;
    e.refs = {leg.From(), leg.To()};
    e.x = left ? to : other; e.z = left ? other : to;
    MapEdit(e);
}
// Point to point, in percent. Game stakes are read live, as the design catches up a little later.
static bool LegGradeNow(const roadtools::Leg& leg, double* pct, double* run) {
    const auto &a = leg.road->pts[leg.from], &b = leg.road->pts[leg.to];
    double ya = a.y, yb = b.y;
    if (!g_independent && (!LiveStakeHeight(leg.road->area, a, &ya) || !LiveStakeHeight(leg.road->area, b, &yb))) return false;
    *run = std::hypot(b.x - a.x, b.z - a.z);
    if (!(*run > 0)) return false;
    *pct = 100 * (yb - ya) / *run;
    return std::isfinite(*pct);
}
static void LegGradeStep(size_t fi, size_t pi, int steps) {
    const auto leg = RadialLeg(fi, pi);
    double now, run;
    if (!leg || leg.road->closed || !LegGradeNow(leg, &now, &run)) { Say("Leg grade: aim at a point on an open road"); return; }
    mapview::MapEvent e{mapview::MapEvent::RoadGrade};
    e.refs = {leg.From(), leg.To()};
    // Even half percents. Stakes move in 0.02 m steps, so a very short leg goes one of those at a time instead.
    e.y = !g_independent && run < 5 ? now + steps * 2 / run : std::round(now / 0.5 + steps) * 0.5;
    MapEdit(e);
}
// Half a degree a notch, as for Bank: right of level is a fall to the right, left of it a fall to the left.
static void CrossfallStep(size_t fi, size_t pi, int steps) {
    using Mode = stake::FallMode;
    const auto leg = RadialLeg(fi, pi);
    if (!g_independent || !leg) { Say("Crossfall: aim at an S&D road point"); return; }
    const auto fall = stake::LegFall(leg.road->falls, leg.From().id, leg.To().id);
    const double sign = fall.mode == Mode::Right ? 1 : fall.mode == Mode::Left ? -1 : 0;
    const double now = sign * bank::PctToDeg(fall.pct);
    double to = std::clamp(now + 0.5 * steps, -bank::kMaxCrownDeg, bank::kMaxCrownDeg);
    if (std::fabs(to) < 1e-6) to = 0;
    if (sign != 0 && std::fabs(to - now) < 1e-9) { Say("Crossfall: already at the limit of 10 degrees"); return; }
    mapview::MapEvent e{mapview::MapEvent::LegCrossfall};
    e.refs = {leg.From(), leg.To()};
    e.fallMode = to > 0 ? Mode::Right : to < 0 ? Mode::Left : Mode::Level;
    e.x = bank::DegToPct(std::fabs(to)); e.slopePercent = true;
    MapEdit(e);
}
// Points along one edge of a leg, for the highlight in the world. Empty when the road has no fitted surface.
static std::vector<bank::Edge> LaneEdge(const roadtools::Leg& leg, bool left) {
    std::vector<bank::Edge> out;
    for (size_t k = 0; leg && k < g_align.size() && k < g_bank.size(); ++k) {
        if (g_align[k].feature != leg.feature) continue;
        const auto& s = g_bank[k];
        const auto &a = leg.road->pts[leg.from], &b = leg.road->pts[leg.to];
        bank::Where from, to;
        if (!bank::Locate(s, a.x, a.z, &from) || !bank::Locate(s, b.x, b.z, &to)) return out;
        double length = to.s - from.s;
        if (length <= 0 && s.closed) length += s.total;       // the leg across a loop's seam
        if (!(length > 0)) return out;
        const int n = std::clamp(int(std::ceil(length / 2)), 1, 200);
        for (int i = 0; i <= n; ++i) {
            double st = from.s + length * i / n;
            if (s.closed && s.total > 0 && st > s.total) st -= s.total;
            bank::Edge L, R;
            if (bank::Edges(s, st, bank::SidesAt(s, st, DefaultWidth(*leg.road)).total / 2, &L, &R))
                out.push_back(left ? R : L);                  // bank.h's left is the player's right
        }
        return out;
    }
    return out;
}
// whether a Road tools wedge can act on this point
static bool RadialRoadOffered(int sector, size_t fi, size_t pi) {
    const auto& f = g_design.f[fi];
    if (sector == fpselect::levelSector) return true;
    if (sector == fpselect::roadBakeSector) return !f.pad && (g_independent || !CurrentToolAccess().RequestStakes());
    size_t o;
    return LegOf(fi, pi, &o) && (sector != fpselect::crossfallSector || g_independent) &&
           (sector != fpselect::legGradeSector || !f.closed);
}
static bool RadialRoadValue(int sector, size_t fi, size_t pi, l10n::Line& value, const char** why) {
    auto face = ImGui::GetFont();
    auto length = [](double metres) { return mapview::PreviewNumber(readout::Length(metres)); };
    const auto unit = readout::Unit();
    const auto& f = g_design.f[fi];
    if (sector == fpselect::legWidthSector) {
        size_t o;
        if (!LegOf(fi, pi, &o)) { *why = "Leg width needs a road point"; return false; }
        const double width = SegmentWidth(f.area, f.pts[pi].id, f.pts[o].id, DefaultWidth(f));
        value = l10n::Format(g_independent ? l10n::WheelLegPoint : l10n::WheelLegStake, face,
            {std::to_string(f.pts[o].n ? f.pts[o].n : int(o + 1)), length(width), unit});
        return true;
    }
    if (sector == fpselect::leftLaneSector || sector == fpselect::rightLaneSector ||
        sector == fpselect::legGradeSector || sector == fpselect::crossfallSector) {
        const auto leg = RadialLeg(fi, pi);
        if (!leg) { *why = "Aim at a road point to change this leg"; return false; }
        double pct = 0, run = 0;
        if (sector == fpselect::legGradeSector) {
            if (f.closed) { *why = "Leg grade needs an open road"; return false; }
            if (!LegGradeNow(leg, &pct, &run)) return false;
        }
        if (sector == fpselect::crossfallSector && !g_independent) { *why = "Crossfall is for S&D roads"; return false; }
        auto number = [&](size_t i) { return std::to_string(f.pts[i].n ? f.pts[i].n : int(i) + 1); };
        value = l10n::Compose(face, [&](l10n::Sentence& tr) {
            std::string detail;
            if (sector == fpselect::legGradeSector) detail = tr(l10n::WheelGrade, {mapview::PreviewNumber(pct, "%+.2f")});
            else if (sector == fpselect::crossfallSector) {
                static constexpr l10n::Message names[] = {l10n::UiMapAutomatic, l10n::UiFallCrown, l10n::PropFallLevel, l10n::UiFallLeft, l10n::UiFallRight};
                const auto fall = stake::LegFall(f.falls, leg.From().id, leg.To().id);
                detail = tr(names[int(fall.mode)]);
                if (fall.pct > 0) detail += " " + mapview::PreviewNumber(readout::Slope(fall.pct), "%.1f") + readout::SlopeUnit();
                for (const auto& s : g_bank) if (s.area == f.area && s.FallSkipped(leg.From().id, leg.To().id)) {
                    detail = tr(l10n::WheelFallNoRoom, {detail}); break;
                }
            } else {
                const auto lanes = LegLanes(leg);
                const bool left = sector == fpselect::leftLaneSector;
                detail = tr(left ? l10n::WheelLaneLeft : l10n::WheelLaneRight, {length(left ? lanes.Right() : lanes.Left()), unit});
            }
            return tr(l10n::WheelLeg, {number(leg.from), number(leg.to), detail});
        });
        return true;
    }
    if (sector == fpselect::roadBakeSector) {
        if (f.pad) { *why = "Aim at a road point to bake"; return false; }
        if (!RadialRoadOffered(sector,fi,pi)) { *why = "Guests bake from Bake on the map"; return false; }
        value = l10n::Format(l10n::WheelBake, face, {f.name});
        return true;
    }
    if (sector == fpselect::levelSector) {
        value = l10n::Format(l10n::WheelLevel, face, {f.name, std::to_string(f.pts.size()), length(f.pts[pi].y), unit});
        return true;
    }
    if (sector == fpselect::roadWidthSector) {
        double width; bool uniform;
        if (!RoadWidthNow(fi, &width, &uniform)) { *why = "Road width needs a road point"; return false; }
        value = l10n::Format(uniform ? l10n::WheelWidth : l10n::WheelVaries, face, {length(width), unit});
        return true;
    }
    return false;
}
static double PostVisibleY(uintptr_t site, uint64_t now, size_t idx, const stake::P& q) {
    return fpselect::VisibleHeight(q.y, g_postGround.At(site, now, idx, float(q.x), float(q.z), DtGround));
}

static void UpdateFirstPersonTarget(uintptr_t site, uint64_t now, const View& v, bool visible) {
    // g_fpLastForward is the aim when the target was last chosen, not last frame's aim (R2 #14).
    const fpselect::Vec aim{v.f[0],v.f[1],v.f[2]};
    const bool movedAim = fpselect::AimMoved(g_fpLastForward, aim);
    const fpselect::Ref was = g_fpTarget;
    fpselect::TargetScan targets({v.e[0],v.e[1],v.e[2]}, aim, .12, was, movedAim);
    if (visible && !g_fpOpen) {
        size_t idx = 0;
        for (const auto& ft : g_design.f) {
            const bool eligible = ft.area >= 0 && (!g_independent || !g_worldHide.Has(ft.area));
            for (const auto& q : ft.pts) {
                if (eligible) targets.Add({{ft.area, q.id}, {q.x, PostVisibleY(site, now, idx, q), q.z}});
                ++idx;
            }
        }
    }
    g_fpTarget = targets.Pick(g_fpOpen);
    if (!g_fpOpen && g_fpTarget.area >= 0 && (movedAim || !(g_fpTarget == was))) g_fpLastForward = aim;
}

// Only explicit Select gestures advance a stack. Wedges always edit the gold target.
static bool g_fpUsingSelection = false;
static size_t RadialPoint(bool cycle) {
    if (g_fpTarget.area < 0) return kNoStake;
    const auto aimed = independent::Index(g_design,{g_fpTarget.area,g_fpTarget.id});
    size_t fi, pi;
    if (!cycle || g_fpUsingSelection || !g_design.At(aimed,&fi,&pi)) return aimed;
    return selection::InStack(g_design,g_design.f[fi].pts[pi],aimed,g_stake,g_independent ? g_worldHide : slots::Mask{});
}
static bool ChooseRadialPoint(bool cycle) {
    const auto index = RadialPoint(cycle);
    if (index == kNoStake) return false;
    const auto ref = independent::At(g_design,index);
    g_stake = index;
    g_fpTarget = {ref.area,ref.id};
    if (!g_independent) { g_pickArea = ref.area; g_pickId = ref.id; }
    return true;
}

static void FirstPerson(uintptr_t site, bool held, bool keyboard) {
    static bool tapSelect = false;
    if (held && !g_fpHold.down) tapSelect = keyboard || g_fpMouse != RadialMouse::Right;
    ImGuiIO& io = ImGui::GetIO();
    const bool enabled = RadialWindow() && !g_machinePicker && !g_machine && !g_nativeSticks && !ImGui::IsKeyDown(ImGuiKey_Escape) &&
        fpselect::Enabled(g_mapOpen, mpown::PanelOpen(), io.WantCaptureMouse, g_typing || io.WantTextInput, g_fpOpen);
    const char* clearKey = g_fpMouse == RadialMouse::Five ? "clear target" :
        g_fpMouse == RadialMouse::Right ? "select target alternate" : "clear target alternate";
    const bool clear = (g_fpMouse != RadialMouse::Off && ShortcutPressed(clearKey) != 0) ||
                       commands::Take("radial clear");
    if (g_fpOpen && commands::Take("radial cancel")) {
        ResetRadial();
        g_fpHold.dismissed = held;
        MapMouse();
        return;
    }
    const float wheelDelta = commands::Take("radial wheel up") ? 1.f :
        commands::Take("radial wheel down") ? -1.f : io.MouseWheel;
    View v{};
    const bool visible = enabled && MakeView(site, io.DisplaySize.x, io.DisplaySize.y, &v);
    const uint64_t now = GetTickCount64();
    UpdateFirstPersonTarget(site, now, v, visible);
    if (!g_fpOpen) g_fpUsingSelection = false;
    if (clear) g_fpClearLatch = true;
    // Releasing Ctrl before Mouse3 must not start a fresh select gesture.
    if (g_fpClearLatch && !held && !clear && !ShortcutHeld(clearKey)) g_fpClearLatch = false;
    if (enabled && clear) ClearPointSelection();
    if (enabled && !g_fpOpen && commands::Take("radial choose")) ChooseRadialPoint(true);
    const ImVec2 centre(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    const radial::Wheel wheel{ImGui::GetForegroundDrawList(), centre, radial::Wheel::Scale(io.DisplaySize, ImGui::GetFontSize())};
    const float dx = io.MousePos.x - centre.x, dy = io.MousePos.y - centre.y;
    // FreeMouse takes effect on the next game input pass. Ignore stale coordinates
    // until ImGui sees the cursor in the hub, so a quick release cannot edit a point.
    if (enabled && g_fpOpen && g_fpWaitingForCentre) {
        if (dx*dx + dy*dy <= 28*28*wheel.k*wheel.k) g_fpWaitingForCentre = false;
        else CentreRadialCursor();
    }
    static int pickPage = 0;
    if (!g_fpPickColour) pickPage = 0;
    const auto selected = independent::At(g_design, g_stake);
    std::vector<int> choices;
    int newSlot = -1, pickPages = 1;
    if (g_independent && g_fpOpen) {
        for (const auto& f : ShownProject().features)
            if (!f.shapedPad && (crew::Owner(f.area)<0 || crewpoints::CanRequestEdit(f.area))) choices.push_back(f.area);
        const int preferred = g_map.addColour >= 0 ? g_map.addColour : selected.area;
        const auto destination = std::find(choices.begin(), choices.end(), preferred);
        if (destination != choices.end()) std::rotate(choices.begin(), destination, destination + 1);
        newSlot = independent::FirstFreeSlot(g_design);
        if (newSlot >= 0) choices.push_back(newSlot);
        pickPages = std::max(1, (int(choices.size()) + 7) / 8);
        if (g_fpPickColour && !g_fpWaitingForCentre && wheelDelta != 0)
            pickPage += wheelDelta < 0 ? 1 : pickPages - 1;
        pickPage %= pickPages;
    }
    auto slotFor = [&](int wedge) {
        if (!g_independent || wedge < 0) return wedge;
        const size_t index = size_t(pickPage) * 8 + wedge;
        return index < choices.size() ? choices[index] : -1;
    };
    int sector = g_fpOpen && !g_fpWaitingForCentre ? g_fpHold.Hit(dx, dy, wheel.k, g_fpPickColour) : -1;
    if (sector == fpselect::selectSector && g_fpTarget.area < 0) sector = -1;
    auto openMenu = [] {
        g_fpOpen = g_fpWaitingForCentre = true;
        MapMouse();
        CentreRadialCursor();
    };
    auto& plan = g_fpPlan;
    const bool wasPreviewed = g_fpPreviewed;
    g_fpPreviewed = false;
    const auto access = CurrentToolAccess();
    const bool canEdit = !(held || g_fpOpen || g_fpHold.down) || access.EditPoints(g_independent);
    if (enabled && !held && !g_fpOpen && canEdit && access.EditPoints(g_independent) &&
        commands::Take("radial place")) {
        if (!g_independent && selected.area >= 0) PlacePointHere(site,selected.area,true);
        else { g_fpPickColour = true; openMenu(); }
        return;
    }
    if (g_fpPickColour && !canEdit) { ResetRadial(); return; }
    if (g_fpPickColour) {
        const bool pick = !g_fpWaitingForCentre && (ImGui::IsMouseClicked(0) || commands::Take("radial confirm colour"));
        const bool cancel = !enabled || g_fpClearLatch || ImGui::IsMouseClicked(1);
        if (cancel || pick) {
            const int area = slotFor(sector);
            if (!cancel && area >= 0) {
                const auto* f = g_independent ? independent::Group(crewpoints::merged ? crewpoints::view : g_editor.project, area) : nullptr;
                PlacePointHere(site, area, !f || !f->pad);
            }
            g_fpOpen = g_fpPickColour = false;
            g_fpHold.dismissed = held;
            MapMouse();
        }
    } else {
        const auto gesture = g_fpHold.Update(held, GetTickCount64()/1000.0, 0.30, enabled && !g_fpClearLatch,
            sector, g_fpOpen ? wheelDelta : 0.0, canEdit);
        if (gesture == fpselect::Gesture::Tap && tapSelect) ChooseRadialPoint(true);
        if (gesture == fpselect::Gesture::Open) {
            if (g_fpTarget.area < 0 && selected.Ok()) {
                g_fpUsingSelection = true;
                g_fpTarget = {selected.area, selected.id};
            }
            openMenu();
        }
        if (gesture == fpselect::Gesture::Page) g_fpPreviewed = false;
        const bool roadPage = g_fpHold.page == fpselect::roadPage;
        if (roadPage && (gesture == fpselect::Gesture::Pick || gesture == fpselect::Gesture::Step) && sector != fpselect::selectSector) {
            const int steps = gesture == fpselect::Gesture::Step ? g_fpHold.TakeSteps() : 1;
            const int action = fpselect::EditAction(sector, steps < 0, fpselect::roadPage);
            size_t rf = 0, rp = 0;
            if (!action) {}
            else if (!ChooseRadialPoint(false) || !g_design.At(g_stake, &rf, &rp)) {
                Say(g_independent ? "Aim at an S&D point first" : "Aim at a game stake first");
                ResetRadial();
            } else if (sector == fpselect::roadWidthSector) RoadWidthStep(rf, rp, steps);
            else if (sector == fpselect::legWidthSector) LegWidthStep(rf, rp, steps);
            else if (sector == fpselect::leftLaneSector || sector == fpselect::rightLaneSector)
                LaneWidthStep(rf, rp, steps, sector == fpselect::leftLaneSector);
            else if (sector == fpselect::legGradeSector) LegGradeStep(rf, rp, steps);
            else if (sector == fpselect::crossfallSector) CrossfallStep(rf, rp, steps);
            else EditKeys(false, nullptr, action);
        } else if (gesture == fpselect::Gesture::Pick || gesture == fpselect::Gesture::Step) {
            const int steps = gesture == fpselect::Gesture::Step ? g_fpHold.TakeSteps() : 1;
            const int action = fpselect::EditAction(sector, steps < 0);
            if (sector == fpselect::placeSector) {
                if (!g_independent && selected.area >= 0) PlacePointHere(site, selected.area, true);
                else { g_fpPickColour = true; openMenu(); }
            } else if (sector == fpselect::moveSector && !wasPreviewed) {
                Say("Hover Move to preview the destination first");
            } else if (!ChooseRadialPoint(sector == fpselect::selectSector)) {
                Say(g_independent ? "Aim at an S&D point first" : "Aim at a game stake first");
                ResetRadial();
            } else if (sector != fpselect::selectSector) {
                double pos[3]{};
                const bool have = action == 5;
                if (have) {
                    // Use the last displayed destination, even if still walking.
                    pos[0] = plan.after[plan.point].x;
                    pos[2] = plan.after[plan.point].z;
                }
                size_t fi=0, pi=0;
                if ((sector!=1 && sector!=2) ||
                    (g_design.At(g_stake,&fi,&pi) && RadialBendTarget(fi,pi)))
                {
                    // One wheel release may contain several detents. Accumulate
                    // them on the same private copy before queuing the height.
                    guest_edit::Action wheel;
                    if (std::abs(steps)<=1 || g_independent || !CurrentToolAccess().RequestStakes() || wheel.Begin())
                        for (int i=0; i<std::abs(steps); ++i) EditKeys(have,pos,action);
                }
            }
        }
        if (gesture == fpselect::Gesture::Cancel || (gesture == fpselect::Gesture::Pick && !g_fpPickColour)) {
            g_fpOpen = false;
            MapMouse();
        }
    }
    if (visible && !g_fpOpen && (g_fpTarget.area >= 0 || g_stake != kNoStake)) {
        size_t idx = 0;
        for (const auto& ft : g_design.f) for (const auto& q : ft.pts) {
            const bool aimed = ft.area == g_fpTarget.area && q.id == g_fpTarget.id;
            const bool picked = idx == g_stake && (!g_independent || !g_worldHide.Has(ft.area));
            ImVec2 pt;
            if ((aimed || picked) && v.Point(q.x, PostVisibleY(site, now, idx, q), q.z, &pt)) wheel.Target(pt, aimed, picked);
            ++idx;
        }
    }
    if (!g_fpOpen) return;
    l10n::Line hint;
    if (g_fpPickColour) {
        static const ImU32 dots[] = {
            IM_COL32(220,60,50,255), IM_COL32(60,130,235,255), IM_COL32(235,205,50,255), IM_COL32(65,185,80,255),
            IM_COL32(90,90,95,255), IM_COL32(165,85,220,255), IM_COL32(235,115,175,255), IM_COL32(60,210,220,255)};
        for (int i=0; i<8; ++i) {
            const int slot = slotFor(i);
            if (slot < 0) continue;
            const std::string label = g_independent ? (slot == newSlot ? "New" : mapview::SlotName(&g_design,slot)) : stake::kStickCol[i];
            wheel.Wedge(i,label.c_str(),sector==i,true,g_independent ? mapview::ProjectColour(&g_design,slot) : dots[i], !g_independent || slot != newSlot);
        }
        wheel.Hub("Cancel",sector<0);
        if (pickPages > 1) wheel.Hint(l10n::Format(l10n::UiWheelPage, ImGui::GetFont(),
                                                   {std::to_string(pickPage+1), std::to_string(pickPages)}));
        else wheel.Hint(g_independent ? "Choose an element or New for a road" : "Click a game stake colour");
        return;
    }

    const auto index = RadialPoint(sector == fpselect::selectSector);
    size_t fi = 0, pi = 0;
    const bool target = g_fpTarget.area >= 0 && g_design.At(index,&fi,&pi);
    const bool editable = g_fpHold.editsAllowed;
    const bool bendTarget=editable && target && RadialBendTarget(fi,pi);
    const bool roadPage = g_fpHold.page == fpselect::roadPage;
    if (roadPage && editable && target && RadialRoadOffered(sector,fi,pi)) {   // what the scroll moves, under the wheel
        if (sector == fpselect::leftLaneSector || sector == fpselect::rightLaneSector) {
            ImVec2 last; bool drawn = false;
            for (const auto& p : LaneEdge(RadialLeg(fi,pi), sector == fpselect::leftLaneSector)) {
                ImVec2 pt;
                const bool seen = v.Point(p.x, p.y, p.z, &pt);
                if (seen && drawn) {
                    wheel.dl->AddLine(last, pt, radial::ink, 8*wheel.k);
                    wheel.dl->AddLine(last, pt, radial::gold, 4*wheel.k);
                }
                last = pt; drawn = seen;
            }
        } else if (sector == fpselect::legGradeSector) {
            const auto leg = RadialLeg(fi,pi);
            const auto& q = leg.road->pts[leg.to];
            ImVec2 pt;
            if (v.Point(q.x, q.y, q.z, &pt)) {
                wheel.dl->AddCircle(pt, 12*wheel.k, radial::ink, 24, 6*wheel.k);
                wheel.dl->AddCircle(pt, 12*wheel.k, radial::gold, 24, 2.5f*wheel.k);
            }
        }
    }
    for (int i=0; i<fpselect::sectorCount; ++i) {
        if (roadPage) wheel.Wedge(i,radial::roadLabels[i],i==sector,editable && target && RadialRoadOffered(i,fi,pi),0,false,false);
        else wheel.Wedge(i,radial::labels[i],i==sector,
            editable && ((i==1 || i==2) ? bendTarget : target || i==fpselect::placeSector));
    }
    const bool select = !g_fpHold.leftCentre && target && !g_fpHold.scrolled;
    wheel.Hub(select ? "Select" : "Cancel", sector < 0 || sector == fpselect::selectSector);
    if (!editable) {
        using fpselect::EditHint;
        const auto hint = fpselect::BlockedEditHint(access, canEdit);
        const auto* message = &l10n::UiRadialGameStakesReadOnly;
        if (hint == EditHint::Reopen) message = &l10n::UiRadialReleaseAndReopenToEdit;
        if (hint == EditHint::WaitForSlot) message = &l10n::UiRadialWaitForPlayerSlot;
        if (hint == EditHint::FollowHost) message = &l10n::UiRadialHostGameStakesReadOnly;
        wheel.Hint(l10n::Format(*message, ImGui::GetFont()));
        return;
    }
    if (roadPage) {                                         // #56: the road tools page
        if (!target) { wheel.Hint("Road tools 2/2   Aim at a point   Scroll in the centre for the main page"); return; }
        if (sector < 0 || sector == fpselect::selectSector) {
            wheel.Hint("Road tools 2/2   Scroll in the centre for the main page");
            return;
        }
        l10n::Line value{}; const char* why = "Unavailable here";
        if (!RadialRoadValue(sector, fi, pi, value, &why)) {
            if (value.text.empty()) wheel.Hint("Road tools 2/2   Release to cancel", why);
            else wheel.Hint("Road tools 2/2   Release to cancel", value);
            return;
        }
        wheel.Hint(sector == fpselect::roadWidthSector ? "Road tools 2/2   Scroll to resize   Replaces leg and lane widths" :
                   sector == fpselect::legGradeSector ? "Road tools 2/2   Scroll to raise or lower the ringed point" :
                   sector == fpselect::crossfallSector ? "Road tools 2/2   Scroll up to fall right, down to fall left" :
                   sector == fpselect::levelSector ? "Road tools 2/2   Release to level" :
                   sector == fpselect::roadBakeSector ? "Road tools 2/2   Release to preview a bake" :
                   "Road tools 2/2   Scroll up to widen, down to narrow", value);
        return;
    }
    if (g_fpHold.scrolled && !fpselect::Adjustable(sector)) {
        wheel.Hint("Release to close");
    } else if (sector == fpselect::placeSector) {
        if (g_independent || selected.area < 0)
            wheel.Hint(g_independent ? "Release to choose an element" : "Release to choose a colour");
        else {
            wheel.Hint(l10n::Format(l10n::UiWheelPlace, ImGui::GetFont(), {stake::kStickCol[selected.area & 7]}));
        }
    } else if (!target) {
        wheel.Hint(g_independent ? "Aim at an S&D point or use Place" : "Aim at a game stake or use Place");
    } else if (sector < 0 && !select) {
        wheel.Hint("Release to cancel   Scroll here for Road tools");
    } else {
        const auto& f = g_design.f[fi];
        const auto& q = f.pts[pi];
        auto prompt = [&](l10n::Message message, const auto&... values) {
            return l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& tr) {
                std::string tag;
                if (g_independent) tag = tr(l10n::UiWheelPoint, {f.Code(), std::to_string(q.n)});
                else {
                    const char* colour = stake::kStickCol[f.area & 7];
                    tag = std::string(colour) + " " + colour[0] + std::to_string(q.n);
                }
                auto value = [&](const auto& v) -> std::string {
                    if constexpr (std::is_same_v<std::decay_t<decltype(v)>, l10n::Message>) return tr(v);
                    else return std::string(v);
                };
                return tr(message, {tag, value(values)...});
            });
        };
        if (sector == fpselect::moveSector) {
            double pos[3]{};
            if (!ml->PlayerPos(site,pos) || !std::isfinite(pos[0]) || !std::isfinite(pos[2])) {
                wheel.Hint("Move unavailable here"); return;
            }
            double x = pos[0], z = pos[2];
            if (!g_independent) {
                const auto others = OtherSticks(f.area,q.id,nullptr);
                if (gap::Keep(others,MinGap(),true,&x,&z) == gap::Refused) {
                    wheel.Hint("No room here. Stakes need 0.5 m (1.64 ft) between them"); return;
                }
                x = float(x); z = float(z);
            }
            const bool automatic = !g_independent && !f.pad && !f.closed && !g_roadPaths.col[f.area & 7].manual;
            plan.Update(f,pi,x,z,automatic);
            plan.Draw(wheel,f);
            g_fpPreviewed = true;
            if (g_independent ? independent::SamePosition(q,x,z) : (q.x == x && q.z == z))
                hint = prompt(l10n::UiWheelSame);
            else hint = prompt(l10n::UiWheelMove, mapview::PreviewNumber(readout::Length(std::hypot(x-q.x,z-q.z))), readout::Unit());
        } else if (fpselect::Adjustable(sector)) {
            if ((sector==1 || sector==2) && !bendTarget) {
                wheel.Hint("Choose a road bend to change radius or bank.");
                return;
            }
            l10n::Line value{};
            if (RadialValue(sector, fi, pi, value, ImGui::GetFont())) {
                hint = prompt(l10n::UiWheelScroll);
                wheel.Hint(hint, value);
                return;
            }
            const auto action = sector == 0 ? l10n::UiRadialHeight : sector == 1 ? l10n::UiRadialRadius :
                                sector == 2 ? l10n::UiRadialBank : l10n::UiRadialGradeBreak;
            hint = prompt(l10n::UiWheelUnavailable, action);
        } else if (sector == 6) {
            float gy = 0;
            if (g_site && DtGround(g_site, float(q.x), float(q.z), &gy) && std::isfinite(gy))
                hint = prompt(l10n::UiWheelGround, mapview::PreviewNumber(readout::Length(gy)), readout::Unit(), mapview::PreviewNumber(readout::Length(gy-q.y), "%+.2f"));
            else hint = prompt(l10n::UiWheelMissing);
        } else if (sector == 7) {
            hint = prompt(l10n::UiWheelDelete);
        } else hint = prompt(l10n::UiWheelSelect);
        wheel.Hint(hint);
    }
}

static bool PostGameF8(HWND window);
#include "vehicle_wizard_ui.h"
// The loader has no dump API. Queue a complete tap for the game's next
// input pump, scoped to its window. Never send desktop-wide input or hold
// a key across frames. A successful post is not proof of a game dump.
static bool PostGameF8(HWND window) {
    const LPARAM key = 1 | (MapVirtualKeyW(VK_F8, MAPVK_VK_TO_VSC) << 16);
    return PostMessageW(window, WM_KEYDOWN, VK_F8, key) &&
           PostMessageW(window, WM_KEYUP, VK_F8, key | 0xc0000000u);
}

static bool BookmarkModifiersHeld() {
    for (int vk : {VK_MENU, VK_CONTROL, VK_SHIFT, VK_LWIN, VK_RWIN})
        if (GetAsyncKeyState(vk) & 0x8000) return true;
    return ImGui::GetCurrentContext() && ImGui::GetIO().KeyMods;
}
static void BookmarkF8(uint64_t now, bool mark) {
    auto& dump = recorder::debug.dump;
    if (dump.sent) {
        if (now - dump.sent < 5000) return;
        dump = {};
        RecorderNotice("F8 dump unconfirmed. Check Open Dumps Folder or press F8 manually.");
    }
    if (!mark && !dump.window) return;
    // A manual F8 during the shortcut already serves this bookmark.
    if (g_f8Key.held || now < g_f8Key.next) { dump = {}; return; }
    HWND window = RadialWindow();
    const auto game = ImGui::GetCurrentContext() ? ImGui::GetMainViewport()->PlatformHandleRaw : nullptr;
    if (!window || window != GetFocus() || (game && game != window) ||
        (dump.window && window != dump.window) ||
        CapturingBinding() || g_typing || ImGuiWantsText()) {
        dump = {};
        RecorderNotice("F8 skipped because game input changed. Press F8 when ready.");
        return;
    }
    if (dump.window && now >= dump.releaseBy) {
        dump = {};
        RecorderNotice("F8 skipped. Release bookmark keys within two seconds, or press F8.");
        return;
    }
    if (!dump.window) dump = {window, now + 2000};
    // The bookmark can be rebound. Do not turn it into Alt+F8, Ctrl+F8, etc.
    if (BookmarkModifiersHeld()) return;
    dump = {};
    if (PostGameF8(window)) dump.sent = now;
    else RecorderNotice("F8 request failed. Press F8 manually.");
}

// The game still pumps its queue and writes dumps while minimized. Name its one
// main window without focus, or give up if this process shows several.
static HWND BackgroundGameWindow() {
    const auto own=[](HWND window) {
        DWORD pid=0;
        GetWindowThreadProcessId(window,&pid);
        return pid==GetCurrentProcessId();
    };
    if (ImGui::GetCurrentContext())
        if (const auto game=HWND(ImGui::GetMainViewport()->PlatformHandleRaw); game && own(game)) return game;
    struct Search { HWND window=nullptr; int count=0; } search;
    EnumWindows([](HWND window,LPARAM out) -> BOOL {
        DWORD pid=0;
        GetWindowThreadProcessId(window,&pid);
        if (pid==GetCurrentProcessId() && IsWindowVisible(window) && !GetWindow(window,GW_OWNER)) {
            auto& found=*reinterpret_cast<Search*>(out);
            found.window=window;
            ++found.count;
        }
        return TRUE;
    },LPARAM(&search));
    return search.count==1 ? search.window : nullptr;
}

static void ExternalDiagnostics(uint64_t now) {
    auto& box=g_diagnostics;
    if (box.dir.empty() || now<box.nextPoll) return;
    int player=-1;
    const bool known=ml->version>=5 && ml->Session;
    const bool online=known && ml->Session(&player);
    const bool host=online && player==0;
    const char* role=!known ? "unknown" : !online ? "solo" : host ? "host" : player>0 ? "guest" : "joining";
    auto& trace=recorder::debug;
    evidence::Object status;
    status.Add("role",role).Add("debug_recording",trace.Enabled())
          .Add("save",host && !g_atSave.empty() ? g_atSave.c_str() : nullptr)
          .Add("game_version",ml->version>=3 ? ml->game_version : nullptr)
          .Add("game_build",ml->version>=3 ? ml->game_id : nullptr)
          .Add("mod_version",kModVersion).Add("revision",SURVEY_COMMIT).Add("edition",g_diagnosticEdition);
    if (host && coop::ready && coop::sessionPlayer==0 && coop::link.host && coop::link.host==coop::link.self)
        status.Add("sync_peers",coop::link.peers.size());
    else status.Raw("sync_peers","null");
    const auto identity=evidence::Object{}.Add("role",role).Add("site",g_atSite).Add("save",g_atSave)
        .Add("debug",trace.Enabled()).Json();
    if (!box.Poll(now,identity,host && trace.Enabled(),std::move(status))) return;
    auto& request=box.active;
    request.queued=trace.Mark(now,"debug_bookmark","external",request.id);
    auto& dump=trace.dump;
    if (dump.window || dump.sent || g_f8Key.held || now<g_f8Key.next ||
        (!g_dump.pending.empty() && now-g_dump.marked<60000)) {
        box.Finish("busy");
        return;
    }
    // Use the player's input checks. Never wait for a later foreground window
    // or send input to the desktop on the bridge's behalf. Unlike the player's
    // shortcut, a request can reach the game's own window in the background.
    if (BookmarkModifiersHeld() || g_typing || ImGuiWantsText() || CapturingBinding()) {
        box.Finish("input_blocked");
        return;
    }
    if (RadialWindow()) BookmarkF8(now,true);
    else if (const HWND window=BackgroundGameWindow(); window && PostGameF8(window)) dump.sent=now;
    if (dump.sent) request.sequence=g_dump.sequence+1;
    else {
        dump={};
        box.Finish("not_sent");
    }
}

// Observe after UI dispatch, including frames that skipped the HUD. Never
// rebuild the project or request a game dump to take a recorder sample.
static void DebugFrame() {
    using evidence::Object;
    auto& trace = recorder::debug;
    const uint64_t now = GetTickCount64();
    const bool mark = ShortcutPressed("debug bookmark") && !g_typing && !ImGuiWantsText() && RadialWindow();
    const auto& tools = g_debugTools;
    const bool following = contour::Following(now);
    const auto picked = independent::At(g_design,g_stake);
    Object state;
    state.Add("map",g_mapOpen).Add("edit",g_mapOpen && g_map.edit)
         .Add("tool",g_mapOpen ? g_map.pen.kind : 0).Add("draft",g_map.pen.draft.size())
         .Add("menu",tools.menu).Add("area",picked.area).Add("id",picked.id)
         .Add("multi",g_map.multi.size()).Add("undo",ActiveUndoDepth()).Add("points",g_hud.stakes)
         .Add("independent",g_independent).Add("world",g_world).Add("volumes",g_volOn)
         .Add("radial_open",g_fpOpen).Add("tracking",g_follow).Add("following",following);
    if (g_mapOpen) {
        state.Add("settings",g_map.settingsOpen).Add("profile",g_map.profileOpen).Add("keys",g_map.keysOpen)
            .Add("import",g_map.importOpen).Add("check",g_map.checkOpen).Add("survey",g_map.surveyOpen)
            .Add("help",g_map.helpOpen).Add("panel",g_map.panelOpen).Add("contours",g_map.contours)
            .Add("tint",g_map.tint).Add("proposed",g_map.proposed).Add("grades",g_map.grades);
    }
    if (g_fpOpen) state.Add("sector",g_fpHold.wheelSector).Add("page",g_fpHold.page);
    if (!g_map.multi.empty()) state.Add("last_area",g_map.multi.back().area).Add("last_id",g_map.multi.back().id);
    trace.State(state);
    // Independent of the sparse debug overview and bookmark history. Use real
    // elapsed time, never interpolate missed frames or log an invalid read as zero.
    if (g_machine && trace.Enabled()) {
        const uint64_t ms=std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if (ms>=trace.nextLoader) {
            trace.nextLoader=ms+50;
            const auto& wizard=vehicle_wizard::ui;
            if (wizard.machine==g_machine && wizard.model.id=="large_loader" &&
                wizard.model.revision=="stock" && SoloSession() && loader_diagnostic::Layout()) {
                Object row;
                if (loader_diagnostic::Sample(g_site,g_machine,wizard.name,ms,
                        [](uintptr_t m,trial::Edge* e){return trial::Pose(m,e);},row)) {
                    if (auto s=contour::active.load(); s && s->driver==contour::Driver::Loader &&
                        s->run->machine==g_machine) loader_height::Record(row,*s);
                    trace.Write("debug_loader",row);
                }
            }
        }
    }
    Object pointer;
    if (g_mapOpen && ImGui::GetCurrentContext()) {
        const auto& io = ImGui::GetIO();
        const bool pointerChanged = io.MouseClicked[0] || io.MouseClicked[1] || io.MouseClicked[2] ||
                           io.MouseReleased[0] || io.MouseReleased[1] || io.MouseReleased[2];
        if (pointerChanged || trace.Due(now)) {
            pointer.Add("hover",tools.hover).Add("point_index",tools.point);
            if (ImGui::IsMousePosValid()) pointer.Add("px",io.MousePos.x).Add("py",io.MousePos.y);
        }
        for (int button = 0; button < 3; ++button) {
            if (!io.MouseClicked[button] && !io.MouseReleased[button]) continue;
            Object click = pointer;
            trace.Write("debug_click",click.Add("button",button).Add("down",io.MouseClicked[button])
                .Add("menu",tools.menu).Add("ctrl",io.KeyCtrl).Add("shift",io.KeyShift).Add("alt",io.KeyAlt));
        }
    }
    if (trace.Due(now)) {
        Object sample;
        sample.Add("state",state);
        if (g_mapOpen) sample.Add("cursor",pointer).Add("cx",g_map.cx).Add("cz",g_map.cz).Add("ppm",g_map.ppm);
        AddRadialSnapshot(sample);
        Hud h;
        AcquireSRWLockShared(&g_lk); h = g_hud; ReleaseSRWLockShared(&g_lk);
        if (h.have) sample.Add("x",h.x).Add("y",h.y).Add("z",h.z);
        if (h.here) sample.Add("design_m",h.hereDesign);
        if (h.ground) sample.Add("ground_m",h.elev);
        if (g_machine && SeatSession()) {
            sample.Add("machine",TrackingMachine()).Add("native_hold",contour::Holding(g_machine));
            CaptureEdge(sample,true);
        }
        const auto t = contour::active.load();
        const auto blade=t ? t->bladeWarning.latest.load() : blade_warning::Reading{};
        if (t) {
            sample.Add("driver",contour::DriverName(t->driver)).Add("updates",t->updates.load())
                .Add("mode",grade_profile::Label(t->mode)).Add("tip_misses",t->tipMisses.load())
                .Add("working_offset_m",t->run->workingOffset).Add("target_element",g_trackingElement);
            if (t->driver == contour::Driver::Dozer)
                sample.Add("lift_input",t->inputLift.load()).Add("tilt_input",t->inputTilt.load());
            AddBladeOwner(sample,*t);
            if (t->driver == contour::Driver::Excavator) {
                AddBucketControls(sample,*t);
                sample.Add("limiter",contour::LimiterName());
                if (t->coverage!=contour::Coverage::None) sample.Add("lowest_clearance_m",t->gapM.load());
            }
            if (t->HasSample()) {
                sample.Add("lift_error_m",t->lift.load()).Add("tilt_error_m",t->tilt.load());
                CaptureBladeWarning(sample,*t,blade,now);
            }
            if (t->excavator) sample.Add("bucket",t->Status());
            if (t->BucketGuide()) {
                sample.Add("bucket_guidance",true).Add("braking",false);
                if (t->HasSample()) sample.Add("lowest_clearance_m",t->gapM.load());
            }
        }
        trace.Record(now,std::move(sample));
        trace.Deviation(now,following && g_followState == kFollowOn && t && t->OffPlane(now,blade));
    }
    if (mark) RecorderNotice(trace.Mark(now,"debug_bookmark","player") ?
        "S&D bookmark queued. Release keys for F8." : "S&D bookmark unavailable. Check recorder limit and output.");
    BookmarkF8(now, mark);
}
static void OnFrameBody(uintptr_t site, double* drawStart);
static void OnFrame(uintptr_t site) {
    gfn::frameSite = site;
    if (!site) { g_bindingCapture.Stop(); g_controllers.Close(); worlddepth::Publish(); }
#ifdef SURVEY_DEPTH_PROBE
    if (!site) depthprobe::Publish();
#endif
    MoveFromModFolder();                                         // once: an older install's files, before any is read
    MoveUndoKey();                                               // once: 0.9.0's Numpad0 undo key becomes Ctrl+Z
    static bool keysChecked = false;
    if (!keysChecked) {
        keysChecked = true;
        MoveExcavatorKeys(DataRoot());
        MoveSlipKey(DataRoot());
        MovePointAndLimiterKeys(DataRoot());
        AssignPassKeys(DataRoot());
        std::string buttons;
        if (!DataRoot().empty() && mpown::ReadText(DataRoot() + "\\controllers.ini",&buttons)) {
            g_controllers.bindings.Load(buttons,mapview::BindingSpec);
            size_t count = 0;
            for (const auto& [action,buttons] : g_controllers.bindings.byAction) count += buttons.size();
            ml->Log(MOD,"Loaded %zu controller shortcuts for %zu actions",count,g_controllers.bindings.byAction.size());
        }
        RefreshCommands();
    }
    const double t0 = perf::Now(); double t1 = 0;
    { session::Timer timer{session::costs.startup}; vehicle_startup::Frame(site); }
    if (!site) {
        if (g_site) {
            // Drain while the workers can still run. Process detach can strand locks.
            FlushSaves("return to menu");
            if (!g_bigQ.Flush(5000)) ml->Log(MOD, "original ground: still working after return to menu");
            ResetDesign(); ResetRadii(); g_site = 0;
            g_eg.Clear(); g_egOn = g_egLoaded = false;          // Clear: the old site's grid is not kept in the menu
            mpown::g_open = false; mpown::g_site = 0;            // mpown::Frame does not run in the menu
            MapMouse();
        }
        perf::g_update = perf::g_draw = perf::g_frame = perf::Acc(); perf::g_n = perf::g_slow = 0; perf::g_last = perf::g_since = 0;
        return;
    }
    const double prev = perf::g_last;
    session::ramped = session::undone = false;
    if (recorder::debug.Enabled()) g_debugTools = {};
    OnFrameBody(site, &t1);
    commands::Begin(); // Discard unavailable commands even on an early return.
    if (recorder::debug.Enabled()) DebugFrame();
    if (!g_diagnostics.dir.empty()) ExternalDiagnostics(GetTickCount64());
    // Arm on the click frame, before the next game input pump. Keep routing
    // through key-up so repeats and the release cannot trigger game actions.
    if (CapturingBinding()) {
        HWND window = RadialWindow();
        const auto game = ImGui::GetMainViewport()->PlatformHandleRaw;
        if (window && (!game || game == window) && window == GetFocus() && g_bindingCapture.Start(window)) {
            ImGui::SetNextFrameWantCaptureKeyboard(true);
        } else {
            g_map.keyEditor.input = g_map.keyEditor.gamepad ? keybind::Editor::Ready : keybind::Editor::Picker;
            g_map.keyEditor.error = "Could not capture game input. Focus the game and try again.";
        }
    }
    if (!CapturingBinding() && g_bindingCapture.Active()) g_bindingCapture.Stop();
    const double t2 = perf::Now();
    if (evidence::Enabled()) {
        const double frame = prev ? t2 - prev : 0;
        MeasureSession(frame, t1 - t0, t2 - t1);
    }
    perf::Frame(t1 - t0, t2 - t1);
}
// Use the same main-loop frame as the game's machine selection UI. No pointer
// survives a site reset, and a stale remembered index cannot select a replacement.
static bool g_switchFault = false;
static bool CanEnterMachine(uintptr_t site, uint64_t index) {
    if (g_switchFault) return false;
    __try {
        return reinterpret_cast<vehicle_switch::Eligible>(dtg::g_ib + dtg::g_b->eligible)(site,index);
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_switchFault = true; return false; }
}
static void EnterMachine(uintptr_t site, uint64_t index) {
    __try {
        reinterpret_cast<vehicle_switch::Enter>(dtg::g_ib + dtg::g_b->enter)(site,index);
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_switchFault = true; }
}
static vehicle_switch::Seat MachinePicker(const vehicle_switch::Fleet& fleet) {
    vehicle_switch::Seat chosen;
    const auto& io = ImGui::GetIO();
    const float k = paper::S();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x*.5f,io.DisplaySize.y*.45f),ImGuiCond_Always,ImVec2(.5f,.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0,0),ImVec2(io.DisplaySize.x*.95f,io.DisplaySize.y*.8f));
    ImGui::SetNextWindowSize(ImVec2(395*k,0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16*k,14*k));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(33,38,36,248));
    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(251,245,218,255));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,IM_COL32(72,111,99,255));
    if (ImGui::Begin("##sd_machines",nullptr,ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize)) {
        ImGui::TextColored(ImVec4(1,.81f,.38f,1),"%s",l10n::Display("S&D   /   CHOOSE MACHINE").get());
        ImGui::SameLine();
        if (commands::Hit("picker close", ImGui::SmallButton(l10n::Display("Close", true).get()))) g_machinePicker = false;
        if (g_follow) ImGui::TextWrapped("%s", l10n::Display("Switching ends S&D tracking.").get());
        ImGui::Separator();
        int rows = 0;
        for (int i = 0; i < fleet.count && !g_switchFault; ++i) {
            auto seat = fleet.At(i,CanEnterMachine);
            if (!seat.machine) continue;
            char name[224]{}, label[260]{};
            if (ml->MachineName) ml->MachineName(seat.machine,name,sizeof name);
            snprintf(label,sizeof label,"%03d   %s",i,*name ? name : "Machine");
            if (seat == g_lastMachine) ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(246,196,91,255));
            if (commands::Target("picker enter machine", ImGui::Selectable(label))) chosen = seat;
            if (seat == g_lastMachine) ImGui::PopStyleColor();
            ++rows;
        }
        if (!rows) ImGui::TextUnformatted(l10n::Display("No other machines available.").get());
    }
    ImGui::End();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
    return chosen;
}
static void MachineShortcuts(uintptr_t site, bool gui, bool escape) {
    using namespace vehicle_switch;
    const bool next = ShortcutPressed("cycle machine forward");
    const bool previous = ShortcutPressed("cycle machine backward");
    const bool back = ShortcutPressed("return to machine");
    const bool picker = ShortcutPressed("choose machine");
    const int presses = int(next) + int(previous) + int(back) + int(picker);
    if (!g_machinePicker && !presses) return;
    if (!gui || escape || !RadialWindow() || g_mapOpen || g_typing || ImGuiWantsText() ||
        (!g_machinePicker && (ImGui::GetIO().WantCaptureKeyboard || ImGui::GetIO().WantCaptureMouse)) ||
        vehicle_wizard::ui.open || mpown::PanelOpen() || g_fpOpen || g_fpHold.down ||
        g_trackingPause.blocked || presses > 1 || (picker && g_machinePicker)) {
        g_machinePicker = false;
        return;
    }
    Fleet fleet;
    const char* why = nullptr;
    if (!g_haveSeatTick || !Supported() || g_switchFault)
        why = "Machine switching unavailable on this build or session.";
    else if (!SoloSession()) why = "Machine switching requires solo play.";
    else if (g_nativeSticks) why = "Stow Grade Sticks before switching machines.";
    else if (!fleet.Read(site) || !ml->Controlled || ml->Controlled(site) != fleet.current.machine)
        why = "Wait for control of your character or machine.";
    if (why) { g_machinePicker = false; Say("%s", why); return; }
    if (picker) g_machinePicker = true;
    Seat target;
    if (next || previous) target = fleet.Cycle(next ? 1 : -1, CanEnterMachine);
    else if (back) target = g_lastMachine;
    else {
        target = MachinePicker(fleet);
        if (!target.machine && !g_switchFault) return;
    }
    g_machinePicker = false;
    if (!target.machine && !g_switchFault) {
        Say("%s", back ? "No previous machine on this site." : "No other machines available.");
        return;
    }
    const bool changed = !g_switchFault && SoloSession() &&
        fleet.Transfer(target,CanEnterMachine,EnterMachine,[] { StopContour(); });
    CheckSeat(site);
    if (g_switchFault || !changed || g_machine != target.machine) {
        ml->Log(MOD,"machine switch refused: from=%d to=%d fault=%d",fleet.current.index,target.index,int(g_switchFault));
        Say("%s",g_switchFault ? "Machine switching disabled after a game call failed." : "Could not enter that machine.");
        return;
    }
    if (fleet.current.index != fleet.walker) g_lastMachine = fleet.current;
    static const bool cameraSnap = [] {
        const bool ready=vehicle_switch::InstallCamera(ml,MOD);
        ml->Log(MOD,"machine switch camera: %s",ready ? "short transition verified" : "native transition; short transition unavailable");
        return ready;
    }();
    vehicle_switch::cameraJump={};
    double destination[3]{};
    DtCam camera{};
    if (cameraSnap && ml->PlayerPos && ml->PlayerPos(site,destination) &&
        DtCamera(site,&camera) && dtg::g_gameCamUsed)
        vehicle_switch::cameraJump.Arm(site,target,GetTickCount64(),destination,camera.eye);
    const auto name = TrackingMachine();
    Say("Machine %d   %s",target.index,name.c_str());
    if (session::record) evidence::Event("machine_switch", evidence::Object{}
        .Add("from",fleet.current.index).Add("to",target.index).Add("machine",name));
}

#include "machine_inspector_ui.h"
#include "crew_measurement.h"

static void LogCrewMeasurements(std::string& log, const coop::Checks& checks, const vol::Ground& readGround) {
    const auto& s = coop::state;
    const auto& used = g_volCurrent.Design().Used();
    const auto& report = g_volCurrent.Result();
    if (!g_site || !g_fromSticks || ZeroTrial() || g_independent || coop::viewing ||
        s.player != 0 || s.site != g_atSite || s.save != g_atSave ||
        g_atSite.empty() || g_atSite == "site" || !coop::Published() || checks != s.host ||
        !g_volOn || !g_volCurrent.Done() || !used.remaining || !report.error.empty() ||
        used.tolerance != g_map.tolerance || g_volSig != DesignSig() ||
        g_volSync != coop::QuantityKey() || report.probes.empty())
        return;

    // Remaining reflects live ground. A completed report can outlive another
    // grading pass. Require its retained sample to still agree at capture.
    const auto ground = report.CheckGround(readGround, 0);
    if (ground.changed || ground.checked != report.probes.size()) return;

    std::array<unsigned, 8> features{};
    for (const auto& row : report.f)
        if (row.colour >= 0 && row.colour < 8) ++features[row.colour];
    const auto view = coop::Current(s.layout).view;   // checks == s.host, so this is the published design
    for (const auto& row : report.f) {
        if (row.colour < 0 || row.colour >= 8 || features[row.colour] != 1) continue;
        const auto fingerprint = design_sync::ElementId(s.layout, view, row.colour, row.pad);
        const auto json = crew_measurement::Json(design_sync::Digest(s.site), fingerprint, s.code, s.revision,
                                               report.startedMs, used.tolerance, row);
        if (!json.empty()) SupportLog(log, "Crew measurement: %s", json.c_str());
    }
}

// Keep the old position/height checks for comparison across versions. Also
// compare exact ID-to-point assignments and inputs without logging coordinates.
static void LogCoopStakes(std::string& log, const vol::Ground& readGround = {}) {
    int player = -1;
    if (ml->version < 5 || !ml->Session) { SupportLog(log,"Session: unavailable"); return; }
    if (!ml->Session(&player)) { SupportLog(log,"Session: solo"); return; }
    SupportLog(log,"Session: %s player=%d planting=%d", player == 0 ? "host" : player > 0 ? "guest" : "unknown",
               player, int(g_importBusy));
    const auto seat=vehicle_markers::ReadSeat(g_site,ml,player);
    SupportLog(log,"Driver readout: player=%d state=%s machine=%s index=%d simulator=%d sharing=%d",
        player,seat.walking ? "foot" : seat.machine.Valid() ? "seated" : "unknown",
        seat.machine.Valid() ? seat.name : "-",seat.machine.Valid() ? int(seat.machine.index) : -1,
        seat.simulator,int(crewpoints::shareSeats));
    for (const auto& m:crewpoints::drivers.seats) {
        const int driver=crewpoints::drivers.Driver(m);
        if (driver>=0) SupportLog(log,"Reported seat: player=%d index=%u",driver,m.index);
    }
    SupportLog(log,"Game stake save check: last=%s save_solo=%d named=%d", g_lastNativeSlotCheck,
               int(g_saveSolo), int(!g_atSave.empty()));
    SupportLog(log,"Multiplayer controls: owners=%s redo=%s owners_open=%d source=%s project=%s ready_to_share=%d",
               CurrentKey("group owners").c_str(), CurrentKey("redo edit").c_str(), int(mpown::PanelOpen()),
               g_independent ? "points" : "game", !g_projectLoaded ? "closed" : SlipProjectStatus(),
               int(crewpoints::ReadyToShare(player)));
    SupportLog(log,"S&D points sharing: %s own=%d players=%zu shown=%zu view=%d edits=%d editable=%zu",
               crewpoints::sharing ? "on" : "off", int(crewpoints::RoleMatches()),
               size_t(std::count_if(crewpoints::wire.peers.begin(),crewpoints::wire.peers.end(),[](const auto& p) { return p.live; })),
               crewpoints::peers.size(), int(crewpoints::merged), int(crewpoints::wire.AllowsEdits()),
               size_t(std::count_if(crewpoints::peers.begin(),crewpoints::peers.end(),crewpoints::Editable)));
    SupportLog(log,"Design sync: %s overlay=%d", coop::Active() ? coop::Status(false).c_str() : "off", int(coop::viewing));
    SupportLog(log,"Auto sync: %s peers=%zu connected=%d live_rules=%d", coop::NetworkStatus().c_str(),
               coop::link.peers.size(),int(coop::Network().connected),int(mpown::HasLiveRules()));
    Area areas[8]{};
    if (!g_live || !g_areas || !AreasAt(g_areas, areas, true)) {
        SupportLog(log,"Game stakes: unavailable");
        return;
    }
    std::vector<stake::Stick> groups[8];
    unsigned roads=0;
    bool complete=true;
    for (int i = 0; i < 8; ++i) {
        const auto& area = areas[i];
        if (area.mode) roads |= 1u << i;
        auto& points=groups[i];
        points.resize((area.e - area.b) / sizeof(stake::Stick));
        if (!points.empty() && !CopySticks(area, points.data())) {
            complete=false;
            SupportLog(log,"Game stakes %s: unavailable", stake::kStickCol[i]);
            continue;
        }
        std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) {
            return std::tie(a.x,a.z,a.mark) < std::tie(b.x,b.z,b.mark);
        });
        std::string layout, heights, ids;
        for (const auto& p : points) {
            ids += std::to_string(p.id) + ";";
            layout += std::to_string(std::llround(p.x*1000.0)) + "," + std::to_string(std::llround(p.z*1000.0)) + ";";
            heights += std::to_string(std::llround(p.mark*1000.0)) + ";";
        }
        SupportLog(log,"Game stakes %s: %s count=%zu layout=%s heights=%s ids=%s", stake::kStickCol[i],
                   area.mode ? "road" : "pad", points.size(), calibration::Digest(layout).c_str(),
                   calibration::Digest(heights).c_str(),calibration::Digest(ids).c_str());
    }
    const auto layout=design_sync::Identify(groups,roads);
    if (!complete || !layout.signature) { SupportLog(log,"Design checks: no valid layout"); return; }
    auto snap=coop::Current(layout);
    const auto* shared=coop::SharedGround();
    snap.ground=shared ? coop::state.host.ground : coop::LocalSurvey() ? design_sync::GroundId(g_eg.Result()) : 0;
    const auto checks=coop::Describe(snap);
    SupportLog(log,"Design checks: stakes=%016llx settings=%016llx overrides=%016llx geometry=%016llx ground=%016llx source=%s inputs=%s",
        checks.layout,checks.settings,checks.overrides,checks.geometry,checks.ground,
        shared ? "host" : snap.ground ? "local" : "none",checks.Code().c_str());
    if (player == 0) {
        // The original ground ID in diagnostics can be local even when the
        // host published design only. Neither ground source is used by Remaining.
        auto publishedChecks = checks;
        publishedChecks.ground = coop::state.host.ground;
        LogCrewMeasurements(log, publishedChecks, readGround ? readGround : vol::Ground{
            [](float x, float z, float* y) { return DtGround(g_site, x, z, y); }
        });
    }
}
static bool CapturePressed(bool gui, uint64_t now) {
    auto& dump = recorder::debug.dump;
    // Some hosts deliver the tap entirely between frames. A fresh native
    // mark can supply the missing edge, once, before FinishDump consumes it.
    const bool native = dump.sent && g_dump.marked >= dump.sent &&
                        (!g_dump.pending.empty() || !g_dump.completed.empty());
    const bool fallback = native && g_f8Time < dump.sent;
    if (native && !g_dump.completed.empty()) {
        dump = {};
        RecorderNotice("Dirt Town finished the F8 dump.");
    }
    const bool down = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
    const bool queued = gui && ImGui::IsKeyDown(ImGuiKey_F8);
    if (!g_f8Key.Pressed(down, queued || fallback, now) || CapturingBinding()) return false;
    g_f8Time = now;
    return true;
}

static void FinishDump() {
    if (const int result=dump_log::result.exchange(0))
        ml->Log(MOD,"F8: %s",result>0 ? "added survey_design.log" : "could not attach survey_design.log");
    if (g_dump.completed.empty()) return;
    std::string excerpt=g_startLog;
    if (g_f8Time && g_f8Time+3000>=g_dump.marked && g_f8Time<=g_dump.marked+3000)
        excerpt+=g_f8Log;
    else
        excerpt+="S&D frame active. F8 key sample unavailable.\n";
    g_f8Time=0;
    std::string machine;
    const auto& wizard=vehicle_wizard::ui;
    if (wizard.eligible && wizard.machine==g_machine && SeatSession() &&
        (wizard.detected || wizard.samples.count || wizard.response.Valid() || !wizard.source.empty()) && vehicle_wizard::MountMatches()) {
        machine=vehicle_wizard::MachineReport().Json();
        if (machine.size()>1024*1024) {
            machine.clear();
            excerpt+="Calibration report too large. Use the local vehicle_profiles JSON.\n";
        }
    }
    auto receipt=g_diagnostics.Completed(g_dump,GetTickCount64());
    if (receipt) SupportLog(excerpt,"External bookmark: %s",g_diagnostics.active.id.c_str());
    dump_log::Submit(W(g_dump.completed),std::move(excerpt),std::move(machine),std::move(receipt));
    g_dump.completed.clear();
}
#if defined(SURVEY_BETA_BUILD) || defined(SD_PANEL_FIXTURE)
#include "paired_runtime.h"
#endif
static void DrawSurveySlip(uintptr_t site, const Hud& h, bool cursorFree);

static void OnFrameBody(uintptr_t site, double* drawStart) {
    MLImGui g;
    const bool gui = BindImGui(&g);                              // before Update: it reads ImGui too
    if (CapturingBinding() && (!gui || !g_bindingCapture.Active() || !RadialWindow()))
        g_map.keyEditor.input = keybind::Editor::Ready;
    const bool escape = !CapturingBinding() && ((gui && ImGui::IsKeyDown(ImGuiKey_Escape)) ||
                        ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) && RadialWindow()));
    g_trackingPause.Frame(GetTickCount64(), escape, g_haveSeatTick);
    const bool editing = g_mapOpen && !g_map.keyEditor.setting.empty();
    const bool listening = editing && g_map.keyEditor.gamepad;
    if (listening || !g_controllers.bindings.byAction.empty() || g_controllers.Open()) {
        session::Timer timer{session::costs.controllers};
        g_controllers.Frame(site == g_site ? RadialWindow() : nullptr,editing,listening);
        if (g_controllers.TakeRenamed()) {
            const auto problem = WriteControllers(g_controllers.bindings);
            ml->Log(MOD,"%s",problem.empty() ? "Controller shortcuts now follow each device's path" : problem.c_str());
            RefreshCommands();
        }
        // A disconnected stick must never confirm a radial edit on release.
        if (g_controllers.LostHold() && g_fpHold.down) ResetRadial();
    }
    PollCommands(gui && site && site == g_site && !editing && !escape &&
                 !ImGuiWantsText() && RadialWindow() && !ImGui::GetIO().AppFocusLost);
    if (g_keysCard) {
        if (commands::Take("key card next")) ++g_keyPage;
        if (commands::Take("key card previous")) --g_keyPage;
    }
    if (commands::Take("open controls") && !g_machinePicker && !vehicle_wizard::ui.open) {
        g_mapOpen = true;
        mapview::OpenControls(g_map);
    }
    coop::Frame sync;
    Update(site, &sync);
    *drawStart = perf::Now();
    {
        session::Timer timer{session::costs.mp};
        const bool openOwners = ShortcutPressed("group owners") || (g_mapWantOwners && !mpown::PanelOpen());
        g_mapWantOwners = false;
        mpown::Frame(ml, MOD, site, openOwners);   // multiplayer: who may edit which group
    }
#if defined(SURVEY_BETA_BUILD) || defined(SD_PANEL_FIXTURE)
    paired::Frame(gui,escape || vehicle_wizard::ui.open,site);
#endif
    PassShortcuts();
    guest_edit::Step(!site || !gui || escape || vehicle_wizard::ui.open);
    StepGuestBake(!site || !gui || escape || ImGuiWantsText() || vehicle_wizard::ui.open);
    MachineShortcuts(site,gui,escape);
    vehicle_wizard::Frame(gui,escape);
    inspector::Frame(site,gui,escape);
#ifdef SURVEY_CREW_LAB
    const bool toggleLab = gui && !CapturingBinding() && !ImGuiWantsText() && RadialWindow() &&
        ImGui::GetIO().KeyCtrl && ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_F9, false);
    crewlab::Frame(gui, toggleLab, GetTickCount64());
#endif
    MapMouse();                                                  // closed by the key: give the mouse back at once
    bool captured = false;
    {   // F8 (the game's debug dump): log the camera the overlay uses, to set against the dump's [camera] block
        if (CapturePressed(gui, GetTickCount64())) {
            g_f8Log = g_guestBakeLog;
            LogCoopStakes(g_f8Log);
            AcquireSRWLockShared(&g_lk); const bool hudOn=g_hud.on; ReleaseSRWLockShared(&g_lk);
            SupportLog(g_f8Log,"S&D frame active. F8: map_open=%d hud=%d independent=%d tracking=%d",
                       int(g_mapOpen),int(hudOn),int(g_independent),int(g_follow));
            SupportLog(g_f8Log,"Current keys: hud %s, map %s, key card %s",CurrentKey("show hud").c_str(),
                       CurrentKey("show map").c_str(),CurrentKey("show keys").c_str());
            if (g_independent) {
                const auto ref = independent::At(g_design, g_stake);
                const auto selectedCode = ref.Ok() ? mapview::SlotName(&g_design, ref.area) : "-";
                const auto targetCode = g_trial ? mapview::SlotName(&g_design, g_trial->Area()) : "-";
                SupportLog(g_f8Log, "S&D F8: features=%zu points=%zu saved=%d selected=%d/%u tracking=%d target=%d width=%.3f gameEmpty=%d element=%s trackingElement=%s",
                    g_design.f.size(), g_design.Stakes(), int(!g_projectPath.empty()), ref.area, ref.id,
                    int(g_follow), g_trial ? g_trial->Area() : -1, g_roadWidth, int(contour::Supported() && trial::Empty(site)), selectedCode.c_str(), targetCode.c_str());
            }
            if (g_machine && !contour::active.load() && contour::Supported() && SeatSession()) {
                vehicle_wizard::RefreshBlade();
                const auto family = contour::Detect(g_machine);
                const auto name = TrackingMachine();
                trial::Edge edge{};
                if (family != contour::Driver::None && vehicle_wizard::SeatEdge(edge)) {
                    auto profile = vehicle_wizard::ui.estimatedTeeth ?
                        grade_profile::Profile{contour::Mode::Guidance,"estimated tooth line",edge.width} :
                        TrackingProfile(family,name,edge.width);
                    // Report what the seat's own checks allow, as the calibration panel and Ctrl+T do.
                    const auto& seat = vehicle_wizard::ui;
                    if (profile.mode == contour::Mode::Guidance && seat.machine == g_machine && seat.name == name &&
                        seat.eligible && seat.automatic && !seat.guidance) {
                        profile.mode = seat.mode;
                        profile.reason = seat.reason.c_str();
                    }
                    SupportLog(g_f8Log,"S&D capability F8: machine=%s family=%s width=%.3f mode=%s reason=%s",
                            name.c_str(),contour::DriverName(family),edge.width,grade_profile::Label(profile.mode),profile.reason);
                } else SupportLog(g_f8Log,"S&D capability F8: machine=%s reason=no grade edge",name.c_str());
            }
            if (g_trial) {
                if (auto s = contour::active.load())
                    SupportLog(g_f8Log,"S&D controls F8: driver=%s updates=%llu liftError=%.4f tiltError=%.4f padLinks=%zu tipAllowance=%.2f tipMisses=%u recovered=%u machine=%s mode=%s liftReads=%llu crossReads=%llu",
                            contour::DriverName(s->driver),
                            (unsigned long long)s->updates.load(), s->lift.load(), s->tilt.load(), g_editor.project.pads.size(),
                            s->run->tipAllowance,s->tipMisses.load(),s->recovered.load(),TrackingMachine().c_str(),
                            grade_profile::Label(s->mode),(unsigned long long)s->liftReads.load(),(unsigned long long)s->crossReads.load());
                if (auto s = contour::active.load(); s && s->sharesHold)
                    SupportLog(g_f8Log,"S&D and Hold Grade F8: blade=%s handovers=%u returns=%u refused=%u limit=%.2f game gap=%+.3f road gap=%+.3f locked offset=%+.3f game offset=%+.3f",
                            s->blade == contour::Blade::Game ? "hold" : s->blade == contour::Blade::Idle ? "released" : "s&d",
                            s->handovers.load(),s->returns.load(),s->refusals.load(),contour::holdHandover.load(),s->holdGap.load(),
                            s->roadGap.load(),s->gameOffset,worlddepth::MachineGradeOffset(s->run->machine,dtg::g_b));
                trial::Edge edge{};
                trial::Errors errors{};
                const auto m = contour::Vehicle(site);
                if (m == g_trial->machine && trial::Pose(m, &edge) &&
                    trial::Sample(*g_trial, edge, 0, &errors)) {
                    if (g_trial->fork) for (const auto& fork : g_trial->fork->links)
                        SupportLog(g_f8Log,"S&D fork F8: main=%d branch=%d exit=%.3f finish=%.3f grade=%.4f tipAllowance=%.2f",
                            fork->main.surface.area,fork->branch.surface.area,fork->exit,fork->finish,fork->grade,g_trial->tipAllowance);
                    if (auto join = g_trial->pad)
                        SupportLog(g_f8Log,"S&D pad F8: road=%s pad=%s exit=%.3f finish=%.3f grade=%.4f",
                            mapview::SlotName(&g_design,join->road.surface.area).c_str(),join->pad.Code().c_str(),
                            join->exit,join->finish,join->grade);
                    const double actual = edge.width * edge.dy;
                    const double target = actual - (errors.plus - errors.minus);
                    SupportLog(g_f8Log, "S&D F8: blade=(%.3f,%.3f,%.3f) width=%.3f offset=%.3f m "
                        "tip delta actual=%+.3f target=%+.3f m error centre=%+.3f plus=%+.3f minus=%+.3f m",
                        edge.x, edge.y, edge.z, edge.width, g_trial->workingOffset, actual, target, errors.centre, errors.plus, errors.minus);
                }
            }
            SupportLog(g_f8Log, "S&D F8: enabled=%d following=%d nativeHold=%d",
                    int(g_follow),int(contour::Following(GetTickCount64())),int(contour::Holding(g_machine)));
            SupportLog(g_f8Log, "world depth F8: setting=%d pipeline=%d draws=%u live=%d world=%d offset=%.3f", int(g_worldDepth),
                    int(worlddepth::ready.load()), worlddepth::draws.load(), int(g_live), int(g_world), worlddepth::ActiveGradeOffset(ml, site));
#ifdef SURVEY_DEPTH_PROBE
            SupportLog(g_f8Log, "depth probe F8: pipeline=%d draws=%u live=%d world=%d", int(depthprobe::ready.load()),
                    depthprobe::draws.load(), int(g_live), int(g_world));
#endif
            if (session::record) { CapturePlaytest(); captured = true; }
            DtCam c{};
            if (DtCamera(site, &c)) {
                const double yaw = std::atan2(c.fwd[0], -c.fwd[2]) * 180 / 3.14159265358979, pitch = std::asin(std::clamp(double(c.fwd[1]), -1.0, 1.0)) * 180 / 3.14159265358979;
                SupportLog(g_f8Log, "camera at F8 (%s): eye %.3f %.3f %.3f forward %.4f %.4f %.4f (yaw %.2f pitch %.2f) fov %.2f roll %.2f",
                        dtg::g_gameCamUsed ? "render camera" : "fallback search", c.eye[0], c.eye[1], c.eye[2], c.fwd[0], c.fwd[1], c.fwd[2], yaw, pitch, c.fov, c.roll * 180 / 3.14159265358979);
            } else SupportLog(g_f8Log, "camera at F8: none");
        }
    }
    FinishDump();
    const bool depth = commands::Take("world depth toggle");
    if (ShortcutPressed("show in world") || depth) {
        if (depth || (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) {
            g_worldDepth = !g_worldDepth;
            if (!g_world) g_world = true;
            if (ml->SetSetting) {
                const char* val = g_worldDepth ? "on" : "off";
                if (ml->SetSetting(MOD, "world depth", val) == 1) g_worldDepthSetting = val;
            }
            if (g_worldDepth && !worlddepth::ready.load()) Say("World overlay: depth-tested requested (active on supported build; using see-through)");
            else Say("World overlay: %s", g_worldDepth ? "depth-tested (hidden behind vehicles and ground)" : "see-through");
        } else {
            g_world = !g_world;
            if (!g_world) worlddepth::Publish();
            Say("Design in the world: %s", g_world ? "on" : "off");
        }
    }
    if (ShortcutPressed("world detail")) CycleWorldDetail();
    Hud h; AcquireSRWLockShared(&g_lk); h = g_hud; ReleaseSRWLockShared(&g_lk);
    bool drawOverlay = g_world && h.design;
    if (!drawOverlay) worlddepth::Publish();
#ifdef SURVEY_DEPTH_PROBE
    depthprobe::Segment probe;
    if (drawOverlay && h.stakeSel && g_live && g_areas && depthprobe::ready)
        probe = depthprobe::Select(g_design, h.stakeIdx, gfn::SiteFor(g_areas), g_worldHide.Native());
    depthprobe::Publish(probe);
    h.depthTest = probe.state != 0;
    if (probe.state) drawOverlay = false; // isolate the segment, with no ImGui copy over the vehicle
#endif
    if (h.typing) h.on = true;                                   // the entry shows on the slip
    const auto preset = RadialPreset();
    if (preset != g_fpMouse) { g_fpMouse = preset; ResetRadial(); }
    const bool keyboard = !CapturingBinding() && ShortcutHeld("radial key");
    const bool fpHeld = keyboard || (!CapturingBinding() && RadialHeld());
    const bool fpWant = g_fpOpen || g_fpHold.down || g_fpHold.dismissed || fpHeld || commands::pending.starts_with("radial ");
    if (!h.on && !h.design && !g_keysCard && !g_mapOpen && !session::guided && !fpWant) return;
    if (!gui) { if (g_fpOpen || g_fpHold.down) ResetRadial(); return; }
    paper::Begin(g);                                             // again: mpown::Frame may have bound it meanwhile
    { session::Timer timer{session::costs.fp}; FirstPerson(site, fpHeld, keyboard); }
    if (drawOverlay) {                                             // a click-through window, so fonts have one to push on
        ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(ImVec2(1, 1)); ImGui::SetNextWindowBgAlpha(0);
        if (ImGui::Begin("##survey_design_world", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                         ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                         ImGuiWindowFlags_NoBringToFrontOnFocus))
        {
            session::Timer timer{session::costs.world};
            DrawWorld(site, h.stakeIdx);
        }
        ImGui::End();
    }
    g_map.timer = evidence::Enabled() ? mapview::LayerTimer{session::Now, &session::costs.ground,
        &session::costs.design, &session::costs.contours, &session::costs.tint} : mapview::LayerTimer{};
    { session::Timer timer{session::costs.map}; MapFrame(site, h); }
    if (session::guided) {
        const bool banked = std::any_of(g_bank.begin(), g_bank.end(), [](const auto& b) { return b.Banked(); });
        const bool trimmed = std::any_of(g_design.f.begin(), g_design.f.end(), stake::Trimmed);
        testguide::Draw(g_mapOpen, g_map.edit, ramp::Full(g_map.ramp), session::ramped, session::undone,
                        banked && (g_mapOpen ? g_map.curves : g_world), trimmed && g_padMaxEdge == 20, captured, CurrentKey);
    }
    if (g_keysCard) {                                            // beside the slip, on the side away from its corner
        ImGuiIO& io2 = ImGui::GetIO(); const float k2 = paper::S();
        const float top2 = KeysCardTop(ml->NoticeBottom());
        KeysCard((h.corner & 1) ? io2.DisplaySize.x - (18 + 270 + 12 + kKeysCardW) * k2 : (18 + 270 + 12) * k2, top2);
    }
    if (h.on) {
        CURSORINFO ci{}; ci.cbSize = sizeof ci;
        const bool cursorFree = g_mapOpen || (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) != 0);
        DrawSurveySlip(site, h, cursorFree);
    }
}

static void DrawSlipGrade(ImDrawList* dl, const Hud& h) {
    using namespace paper;
    char v[64];
    const auto here = l10n::Resolve(l10n::SlipHere, fBold);
    auto hereRow = [&](l10n::Message msg, ImU32 colour, double depth = 0) {
        auto value = l10n::Resolve(msg, fMonoBold);
        if (depth > 0) snprintf(v, sizeof v, "%s %.2f", value.text, readout::Length(depth));
        Row(dl, here.text, depth > 0 ? v : value.text, colour, here.font, value.font);
    };
    if (h.here && h.ground) {
        // ground above the design: cut. The game's own design height when it is known (what its grid shows)
        double d = h.elev - (h.gameH ? h.gameHv : h.hereDesign);
        if (std::fabs(d) < 0.03) hereRow(l10n::SlipOnGrade, IM_COL32(40, 120, 50, 255));
        else hereRow(d > 0 ? l10n::SlipCut : l10n::SlipFill, d > 0 ? kRed : IM_COL32(40, 80, 160, 255), std::fabs(d));
    } else if (h.hereTrimmed) hereRow(l10n::SlipTrimmed, kRed);
    else hereRow(l10n::SlipOutside, kInk);
}

static void DrawSlipPoint(ImDrawList* dl, const Hud& h) {
    using namespace paper;
    static bool s_slipExtra = false;
    const float k = S();
    char v[64];
    if (h.design) {
        Rule();
        { const auto title = l10n::Resolve(g_independent ? l10n::SlipElement : l10n::SlipStakeout, fBlack);
          Font f(title.font, kCaps); ImGui::TextUnformatted(title.text); }
        const auto target = g_independent ? l10n::SlipPoint : l10n::SlipStake;
        if (h.stakeSel) Row(dl, target, h.stakeName);
        else {
            const auto none = l10n::Resolve(l10n::SlipNone, fMonoBold);
            Row(dl, target, none.text, kMuted, none.font);
        }
        if (h.typing) {
            char t[40]; snprintf(t, sizeof t, "%s%s", h.typed, (GetTickCount64() / 500) % 2 ? "_" : " ");
            const auto label = l10n::Format(l10n::SlipSetHeight, fBold, {readout::Unit()});
            Row(dl, label.text.c_str(), t, kRed, label.font);
            SlipNote(l10n::SlipTypeHint);
        }
        if (h.stakeSel) {                                    // the way to the selected stake and its height
            ToStake(dl, h);
            snprintf(v, sizeof v, "%.3f", readout::Length(h.sy)); Row(dl, l10n::SlipDesign, v);
        }
        DrawSlipGrade(dl, h);
        if (h.bankHere) {                                    // the design cross-slope where you stand on a banked road
            const ImU32 colour = IM_COL32(190, 90, 20, 255);
            if (h.bankQ < 0.05) Row(dl, l10n::SlipCross, l10n::Format(l10n::SlipLevel, fMonoBold), colour);
            else {
                snprintf(v, sizeof v, "%.1f%s", readout::Slope(h.bankQ), readout::SlopeUnit());
                Row(dl, l10n::SlipCross, l10n::Format(l10n::SlipUphill, fMonoBold, {v, Point(float(h.bankUp))}), colour);
            }
        }
        // Toggleable extra point info section (click when cursor is free)
        const bool hasExtra = h.stakeSel || (h.here && h.hereOn[0]) || h.bend;
        if (hasExtra) {
            ImGui::Dummy(ImVec2(1, 2 * k));
            const char* exLab = s_slipExtra ? "[-] LESS POINT INFO##slipex" : "[+] MORE POINT INFO##slipex";
            if (commands::Hit("slip more", mapview::SlipButton(exLab, s_slipExtra ? l10n::SlipLess : l10n::SlipMore,
                                    ImGui::GetContentRegionAvail().x, s_slipExtra, std::floor(20 * k))))
                s_slipExtra = !s_slipExtra;
            if (s_slipExtra) {
                if (h.stakeSel) {
                    snprintf(v, sizeof v, "%.2f", readout::Length(h.sx + h.e0)); Row(dl, l10n::SlipPointEast, v);
                    snprintf(v, sizeof v, "%.2f", readout::Length(-h.sz + h.n0)); Row(dl, l10n::SlipPointNorth, v);
                }
                if (h.here && h.hereOn[0]) Row(dl, l10n::SlipOn, h.hereOn);
                if (h.bend) {
                    const ImU32 bc = h.bendState == 1 ? IM_COL32(40, 120, 50, 255) : h.bendState == 2 ? IM_COL32(190, 90, 20, 255) : kRed;
                    if (h.bendA[0]) Row(dl, l10n::SlipBend, h.bendA, bc);
                    if (!strcmp(h.bendB, l10n::SlipNoCurve.text[0]))
                        Row(dl, l10n::SlipCurve, l10n::Format(l10n::SlipNoCurve, fMonoBold));
                    else if (h.bendB[0]) Row(dl, l10n::SlipCurve, h.bendB);
                    if (h.bendBank[0]) Row(dl, l10n::SlipBank, SlipBankText(h.bendBank), IM_COL32(190, 90, 20, 255));
                    if (h.bendBankNote[0]) SlipNote(SlipBankDetail(h.bendBankNote));
                    if (h.bendBankWarn[0]) SlipNote(SlipBankDetail(h.bendBankWarn));
                    if (h.bendNote[0]) SlipNote(mapview::BendExplanation(h.bendNote, fLabel));
                }
                if (h.gameH && h.here && std::fabs(h.gameHv - h.hereDesign) >= 0.01) {
                    snprintf(v, sizeof v, "%.3f / %.3f", readout::Length(h.gameHv), readout::Length(h.hereDesign));
                    Row(dl, l10n::SlipGameMod, v, IM_COL32(120, 60, 160, 255));
                }
            }
        }
    } else if (h.designErr[0]) { Rule(); SlipNote(h.designErr); }
}

static SlipMode VisibleSlipMode(const Hud& h) {
    // Keep the height editor and live machine guidance available without changing the preferred view.
    return h.typing || g_follow ? SlipMode::Full : h.mode;
}

static l10n::Line SlipOverflowHint(const Hud& h) {
    using namespace l10n;
    const auto fallback = [] { return Format(SlipMapDetails, paper::fLabel); };
    if (!g_volOn || h.vol != 2 || h.volStale || g_machine || g_follow ||
        h.typing || g_typing || ImGuiWantsText() || CapturingBinding()) return fallback();

    const auto bindings = CurrentKey("volumes");
    // Show one usable chord to keep the hint short. A binding with Shift
    // already held changes detail and cannot hide the quantities.
    for (std::string_view choices = bindings; !choices.empty();) {
        const size_t next = choices.find(" / ");
        const std::string key(choices.substr(0, next));
        if (!key.empty() && !mapview::SameKey(key.c_str(), "none") &&
            (g_volDetail || key.find("Shift+") == std::string::npos) &&
            ((GetKeyState(VK_NUMLOCK) & 1) || !settings_spec::NeedsNumLockWarning(key))) {
            return Format(g_volDetail ? SlipUseSummary : SlipHideQuantities, paper::fLabel,
                          {mapview::KeyLabel(key, g_volDetail)});
        }
        if (next == std::string_view::npos) break;
        choices.remove_prefix(next + 3);
    }
    return fallback();
}

static void DrawSlipContents(uintptr_t site, const Hud& h, ImDrawList* dl, float maxHeight,
                             bool volumesFirst, bool overflowing);

static void DrawSurveySlip(uintptr_t site, const Hud& h, bool cursorFree) {
    using namespace paper;
    const float k = S();
    ImGuiIO& io = ImGui::GetIO();
    const bool right = h.corner & 1, bottom = h.corner & 2;
    const float top = std::max(ml->NoticeBottom(), 60 * k) + 12 * k;      // below the notes at the top
    ImGui::SetNextWindowPos(ImVec2(right ? io.DisplaySize.x - 18 * k : 18 * k, bottom ? io.DisplaySize.y - 18 * k : top),
                            ImGuiCond_Always, ImVec2(right ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f));
    ImGui::SetNextWindowSize(ImVec2(270 * k, 0));
    const float maxHeight = std::max(150 * k, io.DisplaySize.y - top - 18 * k);
    ImGui::SetNextWindowSizeConstraints({270 * k, 0}, {270 * k, maxHeight});
    ImGui::SetNextWindowBgAlpha(0);
    // A locked cursor cannot scroll past the design controls to read wrapped warnings.
    const bool volumesFirst = maxHeight <= 810 * k && h.mode == SlipMode::Full &&
                              g_volOn && (g_volDetail || (h.vol == 2 && !h.volStale)) &&
                              !g_machine && !g_follow && !h.typing;
    if (volumesFirst && !cursorFree) ImGui::SetNextWindowScroll(ImVec2(-1, 0));
    ImGuiWindowFlags fl = (ImGuiWindowFlags_NoDecoration & ~ImGuiWindowFlags_NoScrollbar) | ImGuiWindowFlags_NoNav |
                          ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus;
    if (!cursorFree) fl |= ImGuiWindowFlags_NoInputs;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 2 * k));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 10 * k));
    if (ImGui::Begin("##survey_design_hud", nullptr, fl)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        const auto* window = ImGui::GetCurrentWindow();
        ws.x -= window->ScrollbarSizes.x; // Begin drew the scrollbar before the paper.
        if (window->ScrollbarY) dl->PushClipRect(ImVec2(0, 0), ImVec2(wp.x + ws.x, io.DisplaySize.y));
        else dl->PushClipRectFullScreen();
        Paper(dl, wp, ImVec2(wp.x + ws.x, wp.y + ws.y));
        dl->PopClipRect();
        DrawSlipContents(site, h, dl, maxHeight, volumesFirst, window->ScrollbarY);
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

static void DrawSlipContents(uintptr_t site, const Hud& h, ImDrawList* dl, float maxHeight,
                             bool volumesFirst, bool overflowing) {
    using namespace paper;
    const float k = S();
    const SlipMode mode = VisibleSlipMode(h);
    if (mode != SlipMode::Minimap) {
        const auto title = l10n::Resolve(l10n::SlipSurvey, fBlack, readout::standard ? " (ft)" : " (m)");
        { Font f(title.font, kSection); ImGui::Text("%s (%s)", title.text, readout::Unit()); }
        ImGui::SameLine();
        const auto view = l10n::Resolve(mode == SlipMode::Lite ? l10n::SlipLite : l10n::SlipFull, fBold);
        Font label(view.font, kCaps);
        ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize(view.text).x);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kMuted), "%s", view.text);
    }
    if (h.bakeWarning[0]) SlipNote(h.bakeWarning);
    if (h.msg[0] && GetTickCount64() < h.msgUntil) {
        SlipNote(mapview::PlayerNotice(h.msg, fLabel));
    }
    if (const auto* clash=vehicle_wizard::TrackingClash(); clash && GetTickCount64()<vehicle_wizard::ui.clashUntil)
        SlipNote(l10n::Format(l10n::KeyClash,fLabel,{clash->shortcut,clash->control}));
    if (h.recorder[0] && GetTickCount64() < h.recorderUntil) SlipNote(mapview::PlayerNotice(h.recorder, fLabel));
    if (mode == SlipMode::Full && overflowing) { Rule(); SlipNote(SlipOverflowHint(h)); }
    const float height = mode == SlipMode::Minimap ? 218.f : mode == SlipMode::Lite ? 144.f :
                         maxHeight < 720 * k ? 92.f : 124.f;
    minimap::Draw(dl, height, {h.have, h.x, h.z, h.headingOk, h.heading}, h.minimapZoom.Current(), readout::standard,
                  g_minimapLines ? &g_design : nullptr, g_align, g_map.mapHide, g_map.curves,
                  h.have ? g_fleet.Read(site, ml, {h.x, h.z}, GetTickCount64(),crewpoints::drivers) : nullptr);
    if (mode == SlipMode::Lite) {
        DrawSlipReadings(dl, h, false);
        if (h.design) DrawSlipGrade(dl, h);
    }
    if (mode == SlipMode::Full) {
        { static bool mapDiscovered = false;
          if (g_mapOpen) mapDiscovered = true;
          if (!mapDiscovered) {
              SlipNote(SlipKeyHint(CurrentKey("show map"), CurrentKey("show keys")));
          }
          if (!(GetKeyState(VK_NUMLOCK) & 1)) {
              for (const char* binding : settings_spec::kNumLockBindings) {
                  char key[64] = {}; ml->KeyName(MOD, binding, key, sizeof key);
                  if (settings_spec::NeedsNumLockWarning(key)) { SlipNote(l10n::SlipNumLock); break; }
              }
          }
        }
        char v[64];
        DrawSlipReadings(dl, h, true);
        Compass(dl, h.heading, h.headingOk);
        if (volumesFirst) DrawSlipVolumes(dl, h);
        // Keep point guidance beside the short summary, ahead of the source and tracking controls.
        const bool pointFirst = volumesFirst && !g_volDetail;
        if (pointFirst) DrawSlipPoint(dl, h);
        Rule();
        const auto pointsKey = CurrentKey("independent design");
        const bool solo = SoloSession();
        if (solo && !pointsKey.empty()) Row(dl, l10n::SlipSource, pointsKey.c_str(), kMuted);
        else Row(dl, l10n::SlipSource, l10n::Format(solo ? l10n::SlipUnbound : l10n::SlipMultiplayer, fMonoBold), kMuted);
        const auto choice = mapview::SourceSelector(g_independent, g_fromSticks, g_mapOpen, crewpoints::CurrentRole() != crewpoints::Role::None);
        if (choice != mapview::SourceChoice::None) g_sourceClick = choice;
        if (coop::Active()) {
            SlipNote(mapview::SyncLine(coop::Status(false)));
            if (g_volOn) SlipNote(mapview::QuantityStatusLine(coop::QuantityStatus()));
        }
        if (g_independent) Row(dl, l10n::SlipProject, SlipProjectText(SlipProjectStatus()));
        // A published surface alone does not mean the machine is following it.
        {
            const uint64_t nowMs = GetTickCount64();
            const bool followOn = g_followState == kFollowOn && contour::Following(nowMs);
            const auto tracking = contour::active.load();
            const bool gameHold = g_machine && contour::Holding(g_machine);
            const bool sharing = tracking && tracking->sharesHold && gameHold;
            const bool gameBlade = sharing && tracking->blade == contour::Blade::Game;
            const auto blade=tracking ? tracking->bladeWarning.latest.load() : blade_warning::Reading{};
            const bool offPlane = followOn && tracking && tracking->OffPlane(nowMs,blade);
            const bool settling = followOn && blade.Settling(nowMs);
            const ImU32 dotCol = gameBlade ? IM_COL32(40, 145, 55, 255) : !followOn || settling ? IM_COL32(215, 125, 25, 255)
                               : offPlane  ? kRed
                                           : IM_COL32(40, 145, 55, 255);
            char waitText[40];
            const double remaining=tracking ? tracking->GraceSeconds() : 0;
            snprintf(waitText,sizeof waitText,"WAIT %.1f s",std::ceil(remaining*10)/10);
            const char* stateTxt = !SeatSession() && !g_follow ? "JOINING" : !g_follow || g_followState != kFollowOn ? "OFF" :
                                   gameBlade ? "HOLD GRADE" :
                                   tracking && tracking->excavator ? tracking->Status() :
                                   tracking && tracking->loader.follow.enabled ?
                                       (followOn && tracking->loader.follow.ready ? "FOLLOW" : "WAIT") :
                                   remaining>0 ? waitText :
                                   tracking && tracking->mode == contour::Mode::Guidance ? "GUIDE" :
                                   !followOn ? "READY" : settling ? "SETTLING" : offPlane ? "OFF PLANE" :
                                   tracking && tracking->mode == contour::Mode::Elevation ? "LIFT" : "ON";
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float r = 5.0f * k;
            const float rowH = std::max(16 * k, ImGui::GetTextLineHeight());
            const float fullW = ImGui::GetContentRegionAvail().x;
            if (ImGui::InvisibleButton("##std_contour_toggle", ImVec2(fullW, rowH))) ToggleFollow();
            if (ImGui::IsItemHovered()) {
                const auto fk = CurrentKey("follow curves");
                using namespace l10n;
                const auto tip = Compose(ImGui::GetFont(), [&](Sentence& tr) {
                    const auto action = fk.empty() ? tr(UiTrackClick) : tr(UiTrackShortcut, {fk});
                    if (!SeatSession()) return tr(UiCoopTrackingJoining);
                    if (tracking && tracking->BucketGuide())
                        return tr(tracking->estimatedTeeth ? EstimatedBucketGuide : ServoBucketGuide) + "\n" + tr(UiTrackDisarm, {action});
                    if (tracking && tracking->mode == contour::Mode::Limit && tracking->estimatedTeeth)
                        return tr(contour::limiter==contour::Limiter::Off ? UiTrackLimiterOffTip : EstimatedBucketLimit) + "\n" + tr(UiTrackDisarm, {action});
                    if (tracking && tracking->mode == contour::Mode::Limit)
                        return tr(contour::limiter==contour::Limiter::Off ? UiTrackLimiterOffTip : UiTrackLimitTip) + "\n" + tr(UiTrackDisarm, {action});
                    if (tracking && !tracking->directKey.empty())
                        return tr(UiTrackBoomTip) + "\n" + tr(UiTrackRelease, {action});
                    if (tracking && tracking->driver==contour::Driver::Native)
                        return tr(UiTrackSteady, {mapview::PreviewNumber(readout::Length(contour::kBreakawayM)), readout::Unit(),
                            mapview::PreviewNumber(readout::Length(tracking->hold.captureM)), readout::Unit()}) +
                            "\n" + tr(UiTrackRelease, {action});
                    if (tracking && tracking->excavator)
                        return tr(UiTrackSteady, {mapview::PreviewNumber(readout::Length(contour::kBreakawayM)), readout::Unit(),
                            mapview::PreviewNumber(readout::Length(contour::kCaptureM)), readout::Unit()}) +
                            "\n" + tr(UiTrackHardSoft) + "\n" + tr(UiTrackMomentum) + "\n" + tr(UiTrackRelease, {action});
                    return tr(g_trackUnderBlade ? TrackUnderBladeTip : UiTrackFollow, {action}) + "\n" + tr(UiTrackMidpoint) + "\n" +
                           tr(UiTrackTolerance, {mapview::PreviewNumber(readout::Length(g_offPlaneTol)), readout::Unit()});
                });
                ImGui::PushFont(tip.font, 0);
                ImGui::SetTooltip("%s", tip.text.c_str());
                ImGui::PopFont();
            }
            dl->AddCircleFilled(ImVec2(p.x + r + 1 * k, p.y + rowH * 0.5f), r, dotCol, 20);
            dl->AddCircle(ImVec2(p.x + r + 1 * k, p.y + rowH * 0.5f), r, Col(kInk, 0.45f), 20, Px(1.0f));
            ImGui::SetCursorScreenPos(ImVec2(p.x + r * 2 + 7 * k, p.y));
            { Font f(fBold, kSmall); ImGui::TextUnformatted(l10n::Display("S&D Contour Tracking").get()); }
            ImGui::SameLine();
            {
                auto stateCaption = l10n::Caption(stateTxt, fMonoBold);
                l10n::Line wait;
                if (stateTxt == waitText) {
                    wait = l10n::Format(l10n::UiTrackWait, fMonoBold, {mapview::PreviewNumber(std::ceil(remaining*10)/10, "%.1f")});
                    stateCaption = {wait.text.c_str(), wait.font};
                }
                stateTxt = stateCaption.text;
                Font f(stateCaption.font, kSmall);
                const float tw = ImGui::CalcTextSize(stateTxt).x;
                const float rx = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - tw;
                if (rx > ImGui::GetCursorScreenPos().x + 4 * k) ImGui::SetCursorScreenPos(ImVec2(rx, p.y));
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(dotCol), "%s", stateTxt);
            }
            if (tracking && vehicle_wizard::WorkInProgress()) SlipNote(l10n::VehicleWip);
            if (remaining>0) SlipNote("Return to the same stretch. Automatic blade control is idle.");
            auto statusRow = [&](const char* label, const char* value) {
                auto caption = l10n::Caption(value, fMonoBold);
                Row(dl, label, caption.text, kInk, fBold, caption.font);
            };
            if (g_machine) statusRow("GAME HOLD", gameHold ? "ON" : "OFF");
            std::optional<bool> trackingRough;
            if (g_independent && tracking && tracking->run && tracking->run->project && !tracking->run->directPad) {
                trial::Edge at{};
                trackingRough = g_machine == tracking->run->machine && vehicle_wizard::SeatEdge(at)
                    ? trial::RoughUnder(*tracking->run,at) : tracking->run->road.rough;
                statusRow("ROAD STAGE",*trackingRough ? "Rough" : "Finished");
            }
            if (tracking && tracking->run && tracking->run->slope.grid)
                statusRow("SLOPE",tracking->run->slope.direction>0 ? "Cut slope" : "Fill slope");
            else if (const int face=tracking ? tracking->adjacentFace.load() : 0)
                statusRow("SLOPE",std::abs(face)==1 ? "Cut slope" : "Fill slope");
            if (sharing) {
                statusRow("BLADE CONTROL", gameBlade ? "Hold Grade" : tracking->blade == contour::Blade::Idle ? "Released" : "S&D tracking");
                if (gameBlade && std::isfinite(tracking->roadGap.load()) &&
                    std::abs(tracking->roadGap.load()) > contour::holdHandover.load())
                    SlipNote("S&D surface out of reach. Hold Grade keeps the blade.");
            } else if (tracking && tracking->refusals && remaining > 0) SlipNote(HoldReleasedText());
            if (tracking && tracking->sharesHold && tracking->gameOffset != 0) {
                char offset[48];
                snprintf(offset,sizeof offset,"%+.2f %s",readout::Length(tracking->gameOffset),readout::Unit());
                statusRow("GRADE OFFSET",offset);
            }
            if (sharing && !tracking->onPass && std::abs(worlddepth::MachineGradeOffset(g_machine,dtg::g_b) - tracking->gameOffset) > .0005)
                SlipNote("Grade offset changed. Turn tracking off and on to use it.");
            if (tracking && tracking->mode == contour::Mode::Guidance && vehicle_wizard::ui.machine == g_machine &&
                (vehicle_wizard::ui.leverOnly ||
                 (vehicle_wizard::ui.model.id == "excavator" && vehicle_wizard::ui.model.revision == "stock")))
                statusRow("BUCKET LIMITER","Inactive");
            if (tracking && (tracking->excavator || tracking->BucketGuide())) {
                const auto coverage=tracking->coverage.load();
                const auto state=tracking->bucket.load();
                const double gap=tracking->gapM.load();
                if (tracking->driver==contour::Driver::Native) {} // GAME HOLD above already says who moves it
                else if (tracking->estimatedTeeth && tracking->BucketGuide()) statusRow("BUCKET LIMITER","Inactive (estimate)");
                else if (tracking->BucketGuide()) statusRow("BUCKET LIMITER","Inactive");
                else if (!tracking->directKey.empty()) statusRow("BOOM","Tested height");
                else statusRow("LIMITER",contour::limiter==contour::Limiter::Off ? "OFF" :
                    contour::limiter==contour::Limiter::Soft ? "SOFT" : "HARD");
                if (coverage!=contour::Coverage::None) {
                    auto distance = std::abs(gap) < .005 ? l10n::Format(l10n::UiTrackOnGrade, fMonoBold)
                        : l10n::Format(gap < 0 ? l10n::UiTrackBelowGap : l10n::UiTrackAboveGap, fMonoBold,
                                       {mapview::PreviewNumber(readout::Length(std::abs(gap))), readout::Unit()});
                    if (tracking->estimatedTeeth) distance.text="~"+distance.text;
                     Row(dl, tracking->lowCentre ? "CENTRE" : "LOW TIP", distance.text.c_str(), kInk, fBold, distance.font);
                }
                if (coverage==contour::Coverage::Partial) SlipNote("Tip out. Centre the bucket.");
                else if (coverage==contour::Coverage::None) SlipNote("Move both tips over the design.");
                else if (tracking->BucketGuide()) SlipNote(gap<-.005 ? "Below grade. Raise boom." : "Dig manually. Braking is off.");
                else if (tracking->mode==contour::Mode::Limit)
                    SlipNote(gap<-.005 ? "Below grade. Raise boom." :
                        contour::limiter==contour::Limiter::Off ? "Dig manually. Braking is off." : "Dig manually. Braking armed.");
                else if (state==contour::Bucket::Tracking && tracking->hold.liftLimit.load())
                    SlipNote(l10n::LoaderLiftLimit);
                else if (tracking->driver==contour::Driver::Native && state==contour::Bucket::Manual)
                    SlipNote("Raise clear of grade, then lower to track.");
                else if (state!=contour::Bucket::Tracking) {
                    if (gap < -contour::kBreakawayM) SlipNote("Below range. Raise boom.");
                    else if (gap > tracking->hold.captureM) SlipNote("Lower slowly toward grade.");
                    else if (state==contour::Bucket::Manual) SlipNote("Release boom to track.");
                    else SlipNote("Hold still to track.");
                }
            } else if (tracking && tracking->mode != contour::Mode::Full && tracking->HasSample()) {
                const float lift = tracking->lift.load();
                auto correction = l10n::Format(lift >= 0 ? l10n::UiTrackLiftUp : l10n::UiTrackLiftDown, fMonoBold,
                                               {mapview::PreviewNumber(readout::Length(std::abs(lift))), readout::Unit()});
                Row(dl, tracking->mode == contour::Mode::Guidance ? "MANUAL" : "LIFT ERROR",
                    correction.text.c_str(), kInk, fBold, correction.font);
            }
            const bool idle = !g_follow && g_machine && g_contourEnabled && SeatSession() && (g_independent || TrackStakes());
            const auto* preview = idle ? &PreviewTrackingTarget() : nullptr;
            if (preview && !preview->edge) preview = nullptr;
            auto targetRow = [&] {
                using State = TrackingPick::State;
                if (preview->pick.state == State::Found && preview->pick.slope)
                    statusRow("TARGET",preview->pick.slope>0 ? "Cut slope" : "Fill slope");
                else if (preview->pick.state == State::Found) Row(dl, "TARGET", preview->name.c_str());
                else if (preview->pick.state == State::Overlap) {
                    Row(dl, "TARGET", preview->pick.names.c_str());
                    SlipNote(l10n::TrackTargetOverlap);
                } else statusRow("TARGET", g_trackUnderBlade ? "None under blade" : "None selected");
            };
            if (g_independent) {
                if (g_pass.Ready()) {
                    const auto& plan = g_pass.plan;
                    const size_t feature = SelectedFeature();
                    const bool selected = g_pass.Matches(feature);
                    const auto code = PassRoadCode(selected ? feature : SIZE_MAX);
                    const bool rough = trackingRough.value_or(selected ? g_design.f[feature].rough : g_pass.source->road.rough);
                    char line[96];
                    snprintf(line,sizeof line,"%s   %d / %d",code.c_str(),plan.index+1,plan.Last()+1);
                    Row(dl,"PASS",line);
                    const auto height = PassHeight(plan.index);
                    statusRow("ABOVE GRADE",plan.Offset() > 0 ? height.c_str() : rough ? "Rough grade" : "Finished grade");
                    if (const auto* block = PassChangeBlock(selected)) {
                        if (!g_follow && g_trackUnderBlade && preview && preview->pick.state == TrackingPick::State::Found) targetRow();
                        SlipNote(block);
                    } else if (!(ImGui::GetCurrentWindow()->Flags & ImGuiWindowFlags_NoMouseInputs)) {
                        if (plan.index < plan.Last()) Row(dl,l10n::SlipNextTarget,PassHeight(plan.index+1).c_str());
                        PassButtons(ImGui::GetContentRegionAvail().x,block);
                    } else {
                        // Cab shortcuts point to the actual adjacent surface, including a short last step.
                        const auto next = CurrentKey("pass next"), previous = CurrentKey("pass previous");
                        if (plan.index < plan.Last()) {
                            if (next.empty()) Row(dl,l10n::SlipNextTarget,PassHeight(plan.index+1).c_str());
                            else Row(dl,l10n::SlipNextPass,(PassHeight(plan.index+1) + "  " + next).c_str());
                        }
                        if (plan.index && !previous.empty())
                            Row(dl,l10n::SlipPreviousPass,(PassHeight(plan.index-1) + "  " + previous).c_str());
                        if ((plan.index < plan.Last() && next.empty()) || (plan.index && previous.empty()))
                            SlipNote(l10n::PassUnbound);
                    }
                } else if (g_pass.source) {
                    SlipNote(g_pass.Current() && !g_pass.scan.failed ? "Scanning for passes..." : "Check Passes on the map.");
                } else if (g_trial && g_follow && TrackedFeature(*g_trial) < g_design.f.size())
                    Row(dl, "TARGET", g_design.f[TrackedFeature(*g_trial)].name.c_str());
                else if (preview) targetRow();
            } else if (preview) {
                targetRow();
            } else if (StakesArmed()) {
                if (TrackedFeature(*g_trial) < g_design.f.size()) Row(dl, "TARGET", g_design.f[TrackedFeature(*g_trial)].name.c_str());
            } else if (ZeroTrial()) {
                Row(dl, "TEST ROAD", "0 stakes / 6% bank");
                SlipNote(("Remove temporary road: " + KeyOr("zero stake road", "unbound")).c_str());
            }
            if (offPlane && !tracking->excavator) {
                char warn[64];
                snprintf(warn,sizeof warn,"%s %+.2f %s",std::isfinite(blade.held) ? "Low side" : blade.tip ? "Tip" : "Centre",
                         readout::Length(blade.error),readout::Unit());
                Row(dl,blade.Direction(),warn,kRed);
                // A dozer cuts its way down. The same note suits a modded one whose ram S&D can read.
                if (blade.FullDown() && !vehicle_wizard::WorkInProgress())
                    SlipNote(l10n::StockFullDown);
                else if (blade.limit!=blade_warning::Limit::None) SlipNote(blade.Stop());
                else if (tracking->loweringStalled && tracking->easing==contour::Ease::Phase::Cut) SlipNote(l10n::StockShallowPass);
            }
            if (followOn && tracking && tracking->easing!=contour::Ease::Phase::Cut) SlipNote(l10n::GraderEased);
            if (followOn && tracking && tracking->HasSample() && blade.FarSide()>g_offPlaneTol)
                SlipNote(l10n::Format(l10n::ScraperFarSide,fLabel,{mapview::PreviewNumber(readout::Length(blade.FarSide())),readout::Unit()}));
        }
        if (!pointFirst) DrawSlipPoint(dl, h);
        if (h.job || h.writing) {
            Rule();
            if (h.job) {
                snprintf(v, sizeof v, "%.0f %%", h.egProg * 100);
                Gauge("CAPTURING", h.egProg, v, Col(kRed, 0.75f), 110);
            }
            if (h.writing) Row(dl, "WRITING", "...", kRed);
        }
        if (!volumesFirst) DrawSlipVolumes(dl, h);
#ifdef SURVEY_DEPTH_PROBE
        if (h.depthTest) { Rule(); Row(dl, "WORLD", "depth test"); }
#endif
        if (!overflowing) { Rule(); SlipNote(l10n::SlipMapDetails); }
    }
}

#ifdef SURVEY_STANDALONE
void StartSurvey(const MLApi* api) {
    ml = api;
#else
BOOL WINAPI DllMain(HINSTANCE hi, DWORD why, LPVOID reserved) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(hi);
    if (!(ml = MLBind())) return TRUE;
#endif
#ifdef SURVEY_STANDALONE
    const char* edition = ml->loader_version && !strcmp(ml->loader_version,"S&D standalone") ? "Standalone" : "Complete";
#else
    const char* edition = "Plugin";
#endif
    g_diagnosticEdition=edition;
    g_startLog.clear();
    SupportLog(g_startLog,"S&D F8 excerpt | %s | revision %s | host %s",edition,SURVEY_COMMIT,
               ml->loader_version ? ml->loader_version : "unknown");
    SupportLog(g_startLog, "survey_design %s on game build %s", kModVersion, ml->version >= 3 && ml->game_id && *ml->game_id ? ml->game_id : "(unknown)");
    const bool ground = DtGameInit(ml, MOD);
    if (!ground || !dtg::g_grid || !dtg::g_rot || !gfn::Init(ml, MOD) || !gfn::g_edit) {
        ml->Log(MOD, "S&D inactive. The game build or required game functions could not be verified.");
#ifdef SURVEY_STANDALONE
        return;
#else
        return TRUE;
#endif
    }
    EnsureOutputFolders();
#ifdef SURVEY_DEPTH_PROBE
    ml->Log(MOD, "depth probe: %s", depthprobe::Install(ml, MOD) ? "hooks installed" : "unsupported build or hook failure, using ImGui");
#else
    ml->Log(MOD, "world depth: %s", worlddepth::Install(ml, MOD) ? "hooks installed" : "unsupported build or hook failure, using see-through");
#endif
    mpown::g_paths.file = [] {                               // per save, as the bend radii ("" until the log names the site)
        const std::string p = SaveFile("_owners.txt"), old = persave::Legacy(SitesDir(), g_atSite, "_owners.txt");
        if (p.empty()) return p;
        MakeDir(OutputRoot()); MakeDir(SitesDir()); MakeDir(SitesDir() + "\\" + g_atSite);
        if (persave::Seed(g_atSave, Exists(p), Exists(old)) && CopyFileW(W(old).c_str(), W(p).c_str(), TRUE))
            ml->Log(MOD, "group owners: %s started from the per-map %s", p.c_str(), old.c_str());
        return p;
    };
    mpown::g_paths.share = [] {                              // <save>_owners.txt: a guest takes the newest *_owners.txt
        if (g_atSite.empty()) return std::string();
        PrepareFolders(); return ShareDir() + "\\" + (g_atSave.empty() ? Slug(ReadSite().name) : g_atSave) + "_owners.txt";
    };
    mpown::g_paths.import = [] { return ImportDir(); };
    g_haveSeatTick = ml->Subscribe(MOD, ML_TICK, (void*)&CheckSeatTick);
    if (!g_haveSeatTick)
        ml->Log(MOD, "ML_TICK unavailable. S&D tracking disabled.");
    ml->Log(MOD, "machine switch: %s", g_haveSeatTick && vehicle_switch::Supported() ? "verified game routines" : "unavailable");
    bool f = ml->Subscribe(MOD, ML_FRAME, (void*)&OnFrame);
    char k1[24] = "", k2[24] = "", k3[24] = "";
    ml->KeyName(MOD, "show hud", k1, sizeof k1); ml->KeyName(MOD, "show map", k2, sizeof k2); ml->KeyName(MOD, "area survey", k3, sizeof k3);
    SupportLog(g_startLog, "ready: frame %d, ground %s; keys: hud %s, map %s, original ground %s", f, ground ? "yes" : "NO", k1, k2, k3);
#ifndef SURVEY_STANDALONE
    return TRUE;
#endif
}
