// Survey and Design only. Portions adapted from Dirt Town Mod Loader v4.0.6,
// Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
#include "../src/game_build.h"
#include "paper.h"
#include "mod_config.h"
#include "style.h"
#include <tlhelp32.h>
#include <algorithm>
#include <cstdarg>
#include <map>
#include <mutex>

extern "C" {
    uint8_t g_modMouse = 0;
    extern uintptr_t g_kitHudNext, g_kitLateNext, g_kitLightSprings, g_kitMouseNext;
    void KitHudThunkRdi(), KitHudLateThunkRdi(), KitMouseThunkAl();
    void KitHudThunkR14(), KitHudLateThunkR14(), KitLightSprings(), KitMouseThunkBl();
}
void StartSurvey(const MLApi* api);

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
// The standalone host must identify the executable before the S&D callbacks
// exist. Borrow the same game layout that DtGameInit independently verifies.
struct HostProfile {
    const dtg::Build& build;
    const char* branch;
    int positionSlot;
    uint32_t imguiContext, allocFn, freeFn, allocUser;
};
constexpr HostProfile publicHost{dtg::kPublic, "public", 30, 0x22BA728, 0x1D25678, 0x1D25670, 0x22BA7A0};
constexpr HostProfile stagingHost{dtg::kStaging, "staging5", 31, 0x2065CC8, 0x1B56C98, 0x1B56C90, 0x2065D40};
const HostProfile* hostProfile = nullptr;
#include "site.h"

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
    if (!currentSite) return 0;
    __try {
        bool online = At<uint8_t>(currentSite + hostProfile->build.online) != 0;
        if (player) *player = online ? At<int>(currentSite + hostProfile->build.player) : 0;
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
    auto ctx = At<ImGuiContext*>(uintptr_t(g_game + hostProfile->imguiContext));
    if (!ctx || !ctx->WithinFrameScope || (lastContext == ctx && lastFrame == ctx->FrameCount)) return;
    lastFrame = ctx->FrameCount;
    gui.context = ctx;
    gui.alloc = At<ImGuiMemAllocFunc>(uintptr_t(g_game + hostProfile->allocFn));
    gui.free = At<ImGuiMemFreeFunc>(uintptr_t(g_game + hostProfile->freeFn));
    gui.user = At<void*>(uintptr_t(g_game + hostProfile->allocUser));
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

// Fail before reading any build-specific data on a size or image mismatch.
const HostProfile* IdentifyHost(uintmax_t size) {
    if (size == publicHost.build.size && ImageSize() == 0x2305000 &&
        !memcmp(g_game + 0x1E075B9, "8bc760ee0dcf\0" "0.2.0", 19) &&
        !memcmp(g_game + 0x1BE01D0, "\x56\x53\x48\x83\xEC\x58", 6) &&
        !memcmp(g_game + 0x1843E90, "\x48\x8b\x05\x91\x68\xa7\x00\x48\x8b\x09\x83\x88\x58\x20\x00\x00\x02", 17) &&
        !memcmp(g_game + 0x18960CE, "\x48\x8b\x15\xcb\x46\xa2\x00\x48\x89\xcb\xb9\x60\x2d\x00\x00\xff\x15\x95\xf5\x48\x00", 21) &&
        !memcmp(g_game + 0x974640, "\x4c\x89\xf2\x4c\x89\xe9", 6)) return &publicHost;
    if (size == stagingHost.build.size && ImageSize() == 0x20B0000 &&
        !memcmp(g_game + 0x1BF26C1, "d92831bb5c11\0" "0.2.0", 19) &&
        !memcmp(g_game + 0x1A317F0, "\x56\x53\x48\x81\xec\xe8", 6) &&
        !memcmp(g_game + 0x1718A90, "\x48\x8b\x05\x31\xd2\x94\x00\x48\x8b\x09\x83\x88\x58\x20\x00\x00\x02", 17) &&
        !memcmp(g_game + 0x176ACCE, "\x48\x8b\x15\x6b\xb0\x8f\x00\x48\x89\xcb\xb9\x60\x2d\x00\x00\xff\x15\xb5\xbf\x3e\x00", 21) &&
        !memcmp(g_game + 0x924A0D, "\x48\x89\xfa\x48\x8d\x8c\x24\x90\x32\x00\x00", 11)) return &stagingHost;
    return nullptr;
}

bool AttachEvents(const HostProfile& profile) {
    struct Event {
        uint32_t at, target;
        void* thunk;
        uintptr_t* original;
        uint8_t* stub = nullptr;
        DWORD protection = 0;
    };
    Event publicEvents[] = {
        {0xFAC204, 0xD3DD70, (void*)KitLightSprings, &g_kitLightSprings},
        {0xFAED43, 0xD3DD70, (void*)KitLightSprings, &g_kitLightSprings},
        {0x97AAA4, 0x947150, (void*)KitHudThunkR14, &g_kitHudNext},
        {0x974646, 0xD486E0, (void*)KitHudLateThunkR14, &g_kitLateNext},
        {0x971330, 0, (void*)KitMouseThunkBl, &g_kitMouseNext},
    };
    Event stagingEvents[] = {
        {0xE514A4, 0xC54450, (void*)KitLightSprings, &g_kitLightSprings},
        {0xE54317, 0xC54450, (void*)KitLightSprings, &g_kitLightSprings},
        {0x92498D, 0x9075A0, (void*)KitHudThunkRdi, &g_kitHudNext},
        {0x924A18, 0xC60EA0, (void*)KitHudLateThunkRdi, &g_kitLateNext},
        {0x92006F, 0, (void*)KitMouseThunkAl, &g_kitMouseNext},
    };
    const bool staging = &profile.build == &dtg::kStaging;
    const char* mouse = staging ? "\x3a\x84\x24\x60\x04\x00\x00" : "\x3a\x9c\x24\x50\x02\x00\x00";
    auto& events = staging ? stagingEvents : publicEvents;
    for (auto& e : events) {
        auto p = g_game + e.at;
        if (e.target) {
            if (*p != 0xE8 || e.at + 5 + At<int32_t>(uintptr_t(p+1)) != e.target) return false;
        } else if (memcmp(p, mouse, 7)) return false;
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
    // On staging5 both HUD calls share a page. Restore protections in reverse order.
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
    for (auto e = std::rbegin(events); e != std::rend(events); ++e) {
        DWORD ignored;
        if (e->protection) VirtualProtect(g_game + e->at, 7, e->protection, &ignored);
    }
    return ok;
}

void Start(const std::filesystem::path& exe) {
    auto root = exe.parent_path();
    logFile = _wfopen((root / "survey_design.log").c_str(), L"w");
    Log("Survey and Design standalone");
    hostProfile = IdentifyHost(std::filesystem::file_size(exe));
    if (!hostProfile) {
        Log("Unsupported Dirt Town executable. S&D inactive. Expected public %s or staging5 %s.",
            dtg::kPublic.id, dtg::kStaging.id);
        return;
    }
    if (!AttachEvents(*hostProfile)) { Log("Event checks failed. S&D inactive."); return; }
    Log("Game profile: %s (%s)", hostProfile->branch, hostProfile->build.id);
    cfg::Declare("survey_design", "Survey and Design", {
#include "settings.inc"
    });
    cfg::Init(root.c_str(), Log);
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
    api.game_id = hostProfile->build.id;
    api.game_version = "0.2.0";
    api.steam_branch = hostProfile->branch;
    api.engine = 1;
    api.Session = Session;
    StartSurvey(&api);
    ready = tick && frame;
    if (!ready) Log("Missing tick or frame callback. S&D inactive.");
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
