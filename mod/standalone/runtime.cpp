// Survey and Design only. Portions adapted from Dirt Town Mod Loader v4.0.6,
// Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
#include "paper.h"
#include "../src/staging5_guard.h"
#include "mod_config.h"
#include "style.h"
#include <tlhelp32.h>
#include <algorithm>
#include <cstdarg>
#include <iterator>
#include <map>
#include <mutex>

extern "C" {
    uint8_t g_modMouse = 0;
    extern uintptr_t g_kitHudNext, g_kitLateNext, g_kitLightSprings, g_kitMouseNext;
    void KitHudThunkRdi(), KitHudLateThunkRdi(), KitLightSprings(), KitMouseThunkAl();
}
bool StartSurvey(const MLApi* api, bool(*install)(const void*), const void* arg);

namespace {
uint8_t* g_game;
FILE* logFile;
void Log(const char* fmt, ...) {
    if (!logFile) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(logFile, fmt, args);
    va_end(args);
    fputc('\n', logFile);
    fflush(logFile);
}

#include "hooks.h"
#include "keys.h"
#include "site.h"

constexpr auto& buildId = staging5::id;
constexpr uint32_t imguiContext = 0x2065CC8, allocFn = 0x1B56C98, freeFn = 0x1B56C90, allocUser = 0x2065D40;

using Callback = void (*)(uintptr_t);
Callback tick, frame;
uintptr_t currentSite;
MLImGui gui{};
MLApi api{};
bool ready;
int faults;
int lastFrame = -1;
ImGuiContext* lastContext;
char toast[256];
ULONGLONG expires;
std::mutex toastLock;

int Subscribe(const char*, int event, void* fn) {
    if (!fn || (event != ML_FRAME && event != ML_TICK)) return 0;
    auto& slot = event == ML_FRAME ? frame : tick;
    if (slot) return 0;
    slot = reinterpret_cast<Callback>(fn);
    return 1;
}
int Session(int* player) {
    // Never report host privileges on an unreadable site.
    if (player) *player = -1;
    if (!currentSite) return 1;
    __try {
        const auto online = At<uint8_t>(currentSite + g_site.online);
        const int n = At<int>(currentSite + g_site.player);
        if (online > 1 || n < 0 || (!online && n)) return 1;
        if (player) *player = n;
        return online;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 1; }
}
void Toast(const char* msg) {
    std::lock_guard lock(toastLock);
    snprintf(toast, sizeof toast, "%s", msg ? msg : "");
    expires = GetTickCount64() + 2500;
}
void ShowToast() {
    std::lock_guard lock(toastLock);
    if (!toast[0] || GetTickCount64() >= expires) return;
    auto dl = ImGui::GetForegroundDrawList();
    auto size = ImGui::CalcTextSize(toast);
    float x = (ImGui::GetIO().DisplaySize.x - size.x) / 2, y = 18 * gui.scale;
    dl->AddRectFilled({x-10,y-6}, {x+size.x+10,y+size.y+6}, paper::kPaper);
    dl->AddText({x,y}, paper::kInk, toast);
}
void CallbackFault(DWORD code) {
    Log("S&D callback fault %08lX", code);
    if (++faults >= 3) {
        ready = false;
        g_modMouse = 0;
        Log("S&D callbacks disabled until restart");
    }
}
void Dispatch(Callback fn, uintptr_t site) {
    currentSite = site;
    __try { fn(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { CallbackFault(GetExceptionCode()); }
}

void Draw(uintptr_t site) {
    auto ctx = At<ImGuiContext*>(uintptr_t(g_game + imguiContext));
    if (!ctx || !ctx->WithinFrameScope || (lastContext == ctx && lastFrame == ctx->FrameCount)) return;
    lastFrame = ctx->FrameCount;
    gui.context = ctx;
    gui.alloc = At<ImGuiMemAllocFunc>(uintptr_t(g_game + allocFn));
    gui.free = At<ImGuiMemFreeFunc>(uintptr_t(g_game + freeFn));
    gui.user = At<void*>(uintptr_t(g_game + allocUser));
    if (!gui.alloc || !gui.free) return;
    ImGui::SetAllocatorFunctions(gui.alloc, gui.free, gui.user);
    ImGui::SetCurrentContext(ctx);
    if (lastContext != ctx) {
        auto face = [](const char* name, ImFont* fallback) {
            for (auto font : ImGui::GetIO().Fonts->Fonts)
                for (auto source : font->Sources)
                    if (source && !_strnicmp(source->Name, name, strlen(name))) return font;
            return fallback;
        };
        auto bold = face("Roboto-Bold", ImGui::GetFont());
        auto regular = face("Roboto-Regular", ImGui::GetFont());
        auto mono = face("CourierPrime-Regular", regular);
        gui.font_bold = bold;
        gui.font_regular = regular;
        gui.font_black = face("Roboto-Black", bold);
        gui.font_mono = mono;
        gui.font_mono_bold = face("CourierPrime-Bold", mono);
        lastContext = ctx;
        Log("S&D frame active");
    }
    gui.scale = standalone::Scale();
    ImGuiStyle saved = ctx->Style;
    standalone::Style(ctx->Style, gui.scale);
    Dispatch(frame, site);
    ctx->Style = saved;
    ShowToast();
    gui.context = nullptr;
}

// The published event contract alone never authorizes the first write.
bool Matches(size_t size) {
    return !staging5::Refusal(buildId, size) &&
        staging5::Preflight(staging5::Edition::Standalone,buildId,size,g_game,staging5::Extent(g_game),
                            staging5::verified, [] {}) == staging5::Stop::None;
}
bool AttachEvents(size_t size) {
    if (!Matches(size)) return false;
    struct Event {
        uint32_t at, target;
        void* thunk;
        uintptr_t* original;
        uint8_t* stub = nullptr;
        DWORD protection = 0;
    };
    Event events[] = {
        {0xE514A4, 0xC54450, (void*)KitLightSprings, &g_kitLightSprings},
        {0xE54317, 0xC54450, (void*)KitLightSprings, &g_kitLightSprings},
        {0x92498D, 0x9075A0, (void*)KitHudThunkRdi, &g_kitHudNext},
        {0x924A18, 0xC60EA0, (void*)KitHudLateThunkRdi, &g_kitLateNext},
        {0x92006F, 0, (void*)KitMouseThunkAl, &g_kitMouseNext},
    };
    for (auto& e : events) {
        auto p = g_game + e.at;
        if (e.target) {
            if (*p != 0xE8 || e.at + 5 + At<int32_t>(uintptr_t(p+1)) != e.target) return false;
        } else if (memcmp(p, "\x3a\x84\x24\x60\x04\x00\x00", 7)) return false;
    }
    g_loaderWrites.reserve(std::size(events));
    for (auto& e : events) {
        auto p = g_game + e.at;
        e.stub = NewStub(e.thunk);
        if (!e.stub || !Near(e.stub, p+5)) return false;
        if (e.target) *e.original = uintptr_t(g_game + e.target);
        else {
            auto replay = NewStub(p + 7, 7);
            if (!replay) return false;
            memcpy(replay, p, 7);
            FlushInstructionCache(GetCurrentProcess(), replay, 21);
            *e.original = uintptr_t(replay);
        }
    }
    // Both HUD calls share a page. Restore protections in reverse acquisition order.
    bool ok = true;
    for (auto& e : events)
        if (!VirtualProtect(g_game + e.at, 7, PAGE_EXECUTE_READWRITE, &e.protection)) { ok = false; break; }
    for (auto& e : events) {
        auto p = g_game + e.at;
        if (!e.protection) break;
        if (ok) {
            p[0] = e.target ? 0xE8 : 0xE9;
            int32_t rel = int32_t(e.stub - (p + 5));
            memcpy(p+1, &rel, 4);
            if (!e.target) p[5] = p[6] = 0x90;
            g_loaderWrites.push_back({p, e.target ? 5u : 7u});
            FlushInstructionCache(GetCurrentProcess(), p, 7);
        }
    }
    for (auto it = std::rbegin(events); it != std::rend(events); ++it) {
        DWORD ignored;
        if (it->protection) VirtualProtect(g_game + it->at, 7, it->protection, &ignored);
    }
    return ok;
}

// Called only after S&D preflight, game-function checks and both subscriptions.
bool InstallStandalone(const void* arg) {
    const auto& exe = *static_cast<const std::filesystem::path*>(arg);
    const auto root = exe.parent_path();
    const auto size = std::filesystem::file_size(exe);
    if (!Matches(size)) return false;
    cfg::Declare("survey_design", "Survey and Design", {
#include "settings.inc"
    });
    cfg::Init(root.c_str(), Log);
    if (!AttachEvents(size)) { Log("Event checks failed. S&D inactive."); return false; }
    return true;
}

void Start(const std::filesystem::path& exe) {
    auto root = exe.parent_path();
    logFile = _wfopen((root / "survey_design.log").c_str(), L"w");
    Log("Survey and Design standalone");
    const auto size = std::filesystem::file_size(exe);
    if (!Matches(size)) {
        Log("Unsupported Dirt Town executable. S&D inactive. Requires verified staging5 27700264 (%s).", buildId);
        return;
    }
    api.version = ML_API_VERSION;
    api.loader_version = "S&D standalone";
    api.game = g_game;
    api.Log = ApiLog;
    api.Subscribe = Subscribe;
    api.KeyHeld = ApiKeyHeld;
    api.KeyPressed = ApiKeyPressed;
    api.KeyName = ApiKeyName;
    api.Setting = ApiSetting;
    api.SetSetting = ApiSetSetting;
    api.Toast = Toast;
    api.FreeMouse = [](const char*, int on) { g_modMouse = on != 0; };
    api.ImGui = [](MLImGui* out) { if (!gui.context || !out) return 0; *out = gui; return 1; };
    api.NoticeBottom = [] { return 0.0f; };
    api.Controlled = ApiControlled;
    api.PlayerPos = ApiPlayerPos;
    api.MachineName = ApiMachineName;
    api.HookCall = ApiHookCall;
    api.game_id = buildId;
    api.game_version = "0.2.0";
    api.steam_branch = staging5::branch;
    api.engine = 1;
    api.Session = Session;
    ready = StartSurvey(&api, InstallStandalone, &exe) && tick && frame;
    if (!ready) Log("Survey startup declined. S&D inactive.");
}
} // namespace

extern "C" void KitLightTick(uintptr_t site) { if (ready) Dispatch(tick, site); }
extern "C" void SurveyFrame(uintptr_t site) {
    if (!ready) return;
    __try { Draw(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { CallbackFault(GetExceptionCode()); }
}
extern "C" void KitHudLate(uintptr_t site) { SurveyFrame(site); }

BOOL WINAPI DllMain(HINSTANCE dll, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(dll);
    try {
        wchar_t path[MAX_PATH], self[MAX_PATH];
        auto n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        auto m = GetModuleFileNameW(dll, self, MAX_PATH);
        if (!n || !m || n >= MAX_PATH || m >= MAX_PATH) return TRUE;
        std::filesystem::path exe(path);
        if (_wcsicmp(exe.filename().c_str(), L"dirttown.exe") ||
            _wcsicmp((exe.parent_path() / L"version.dll").c_str(), self)) return TRUE;
        g_game = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        Start(exe);
    } catch (...) { Log("S&D startup failed. Standalone disabled."); }
    return TRUE;
}
