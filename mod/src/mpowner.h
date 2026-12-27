// mpowner.h - multiplayer: the host decides which players may edit which grade stick groups (colours).
//
// How a guest's stick edit reaches the host (dev/research/multiplayer_ownership_2026-12-13.md): the guest's game queues
// the 28-byte StickOp and sends it as a net frame of kind 0x22; the host's frame dispatcher
//     Dispatch(net, site, peer, frame)          peer+8 = the sender's player number
// decodes it and calls ApplyStickEditLogged(site, &op), the same apply the host's own stick tool ends in. This
// header hooks two calls with the loader's HookCall: the calls to the dispatcher (to note who sent the frame) and
// the one call of the apply inside the 0x22 case (to refuse an op on a group the sender may not edit). A refused op
// is simply not applied: the guest's game never applied it locally (it only queued it), so nothing is left behind,
// but the guest is not told (no message path back); the host gets a note and a log line.
//
// Nothing is hooked until this game hosts a session (ml->Session: online, player 0), so single player and guests
// run the game's code untouched. Every address is per game build (ml->game_id) and checked against its bytes
// first; any mismatch and nothing is hooked (logged once). An op whose sender is unknown is let through.
#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <string_view>
#include <vector>
#include "modloader.h"
#include "owners.h"
#include "caption_controls.h"
#include "commands.h"

namespace mpown {

struct Build {
    const char* id;
    uint32_t dispatchSite[2], dispatcher;   // the calls of the frame dispatcher, and it
    const char* dispatchPat;                // dispatcher fn+0 prologue
    uint32_t moveArgs;                      // in the dispatcher: mov r13, rdx; mov r14, r8 (r14 = the peer)
    uint32_t peerUse; const char* peerPat;  // ... and its read of the sender's number, [r14 + 8]
    uint32_t decodeSite, decode;            // the 0x22 case: decode the frame into a StickOp ...
    uint32_t applySite, apply;              // ... then ApplyStickEditLogged(site, &op)
    const char* beforeApply;                // 11 bytes before applySite
    const char* applyPat2;                  // apply fn+0x4A: ctx & areas offsets
};
inline const Build kBuilds[] = {
    {"8bc760ee0dcf", {0xC28E37, 0xC28EA1}, 0xC1CE20, "4157415641554154555756534881ec180b0000", 0xC1CE90, 0xC1CF41, "8b5508", 0xC26864, 0x8D9490, 0xC2687C, 0x11C4FD0, "488d9424900600004889d9", "488da97c1a0000488db950160000"},
};
constexpr const char* kMoveArgsPat = "4889d34c89c5";
constexpr const char* kDecodePat = "4989c94885d27e118039220f95c0";               // fn+0: size > 0, frame[0] == 0x22
constexpr const char* kApplyPat = "4157415641554154555756534881ecc8000000";      // fn+0

using DispatchFn = uintptr_t (*)(void* net, void* site, void* peer, void* frame);
using ApplyFn = bool (*)(void* g, const void* op);

inline const MLApi* g_ml = nullptr;
inline const char* g_mod = "";
inline DispatchFn g_origDispatch[2] = {};
inline ApplyFn g_origApply = nullptr;
inline int g_hookState = 0;                  // 0 not tried, 1 in, -1 off (mismatch / refused)

// the table the hooks read (written on the frame thread, read wherever the game applies ops)
inline std::atomic<bool> g_on{false};
inline std::atomic<uint32_t> g_mask[8];
inline thread_local int g_sender = -1;
inline std::atomic<int> g_unknown{0};        // ops let through: sender not known (logged from the frame)
struct Refusal { int player, area, kind; };
inline SRWLOCK g_rlk = SRWLOCK_INIT;
inline std::vector<Refusal> g_refused;       // to report from the frame

// ---- byte checks (the image base is ml->game)
inline bool Is(uint32_t rva, const char* hex) {
    if (!g_ml || !g_ml->game || !rva) return false;
    const uint8_t* b = g_ml->game;
    __try {
        for (size_t i = 0; hex[2 * i] && hex[2 * i + 1]; i++) {
            unsigned v = 0; sscanf_s(hex + 2 * i, "%2x", &v);
            if (b[rva + i] != (uint8_t)v) return false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return true;
}
inline bool CallsTo(uint32_t site, uint32_t target) {
    if (!g_ml || !g_ml->game) return false;
    const uint8_t* b = g_ml->game;
    __try {
        if (b[site] != 0xE8) return false;
        int32_t d; memcpy(&d, b + site + 1, 4);
        return uint32_t(int64_t(site) + 5 + d) == target;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline int ReadI32(const void* p, int def) {
    __try { return *(const int32_t*)p; } __except (EXCEPTION_EXECUTE_HANDLER) { return def; }
}
inline int ReadU8(const void* p, int def) {
    __try { return *(const uint8_t*)p; } __except (EXCEPTION_EXECUTE_HANDLER) { return def; }
}

// ---- the hooks
template <int N> uintptr_t OnDispatch(void* net, void* site, void* peer, void* frame) {
    const int who = peer ? ReadI32((const uint8_t*)peer + 8, -1) : -1;
    const int was = g_sender;
    g_sender = who;
    const uintptr_t r = g_origDispatch[N](net, site, peer, frame);
    g_sender = was;
    return r;
}
inline bool OnApply(void* g, const void* op) {
    if (g_on.load() && op) {
        const int who = g_sender;
        const int area = ReadU8(op, -1), kind = ReadU8((const uint8_t*)op + 1, -1);
        if (who < 0 || area < 0) g_unknown++;
        else if (area <= 7 && !owners::Allowed(true, g_mask[area].load(), who)) {
            AcquireSRWLockExclusive(&g_rlk);
            if (g_refused.size() < 64) g_refused.push_back({who, area, kind});
            ReleaseSRWLockExclusive(&g_rlk);
            return false;                                  // not applied: the guest's game never showed it
        }
    }
    return g_origApply(g, op);
}

// Keep installation outcome reporting testable without installing anything.
inline void RecordInstall(const char* id,int d0,int d1,int a) {
    // A missing sender path makes enforcement incomplete even when
    // the apply callback was installed.
    g_hookState = a && d0 && d1 ? 1 : a ? -2 : -1;
    g_ml->Log(g_mod, "group owners: build %s, sender hooks %d %d, apply hook %d: %s", id, d0, d1, a,
              g_hookState==1 ? "both sender paths available" : "guest edits not fully checked");
}
// every address checked, then the hooks in; once, when this game first hosts a session
inline void Install() {
    if (g_hookState) return;
    g_hookState = -1;
    const char* id = g_ml->version >= 3 && g_ml->game_id ? g_ml->game_id : "";
    const Build* b = nullptr;
    for (const Build& x : kBuilds) if (strcmp(x.id, id) == 0) b = &x;
    if (!b) { g_ml->Log(g_mod, "group owners: game build '%s' is not one this mod knows: guests' stick edits are not checked", id); return; }
    if (g_ml->version < 2 || !g_ml->HookCall) { g_ml->Log(g_mod, "group owners: the loader has no HookCall: off"); return; }
    const bool ok = Is(b->dispatcher, b->dispatchPat) && Is(b->moveArgs, kMoveArgsPat) && Is(b->peerUse, b->peerPat) &&
                    CallsTo(b->dispatchSite[0], b->dispatcher) && CallsTo(b->dispatchSite[1], b->dispatcher) &&
                    CallsTo(b->decodeSite, b->decode) && Is(b->decode, kDecodePat) &&
                    Is(b->applySite - 11, b->beforeApply) && CallsTo(b->applySite, b->apply) &&
                    Is(b->apply, kApplyPat) && Is(b->apply + 0x4A, b->applyPat2);
    if (!ok) { g_ml->Log(g_mod, "group owners: PATTERN MISMATCH on build %s: guests' stick edits are not checked", id); return; }
    const int d0 = g_ml->HookCall(g_mod, b->dispatchSite[0], b->dispatcher, (void*)&OnDispatch<0>, (void**)&g_origDispatch[0]);
    const int d1 = g_ml->HookCall(g_mod, b->dispatchSite[1], b->dispatcher, (void*)&OnDispatch<1>, (void**)&g_origDispatch[1]);
    const int a = (d0 || d1) ? g_ml->HookCall(g_mod, b->applySite, b->apply, (void*)&OnApply, (void**)&g_origApply) : 0;
    RecordInstall(id,d0,d1,a);
}

// ---- the table, its file and the panel
struct Paths {
    std::function<std::string()> file;       // this save's table: <output>\sites\<site>\<save>_owners.txt ("" = not known yet)
    std::function<std::string()> share;      // a copy for the guests: <output>\share\<save>_owners.txt
    std::function<std::string()> import;     // the import folder (a guest reads the host's copy from it)
};
inline Paths g_paths;
inline owners::Table g_table;
inline std::string g_file, g_from, g_err;     // the file used; where the table was read; its first bad line
inline bool g_unread = false;                 // the file exists but cannot be read: retried, never replaced
inline std::string g_unsavedFile;             // the last save to this file failed: g_table is newer than the disk
inline uintptr_t g_unsavedSite = 0;           // ... in this visit only
inline std::string g_unclaimed;               // unnamed path not yet written by this site load
inline bool g_open = false, g_online = false, g_host = false;
inline int g_player = 0;
inline uintptr_t g_site = 0;
inline char g_legend[8][48] = {};

// The panel, retry-on-open and the network publisher must all honour
// the same frame-thread freeze. Keep the in-memory dirty table intact.
inline bool requireReload=false, transferPaused=false;
inline bool (*logWaiting)()=nullptr;
inline bool (*frozenRules)(uintptr_t,owners::Table&)=nullptr;
inline bool Blocked() { return transferPaused || requireReload || (logWaiting && logWaiting()); }
struct PanelWait {
    uintptr_t site=0;
    int player=-1;
    bool online=false, wanted=false;
};
inline PanelWait deferred;
// Published rules and installation status are independent. A disabled
// or stale table cannot provide evidence that a guest was checked.
inline void PublishMasks(const owners::Table* table) {
    if (!table) g_on=false;
    for (int i=0;i<8;++i) g_mask[i]=table ? table->mask[i] : 0;
    if (table) g_on=table->on;
}
inline void Publish() {
    if (!Blocked()) PublishMasks(&g_table);
}
inline void ReportChecks(bool host,bool changed,bool frozen) {
    static int previous=0;
    const int unknown=g_unknown.exchange(0);
    const int reason=!host ? 0 : g_hookState!=1 ? 1 : frozen && !g_on ? 2 : 0;
    if (host && g_ml->Toast && (unknown || (reason && (changed || previous!=reason))))
        g_ml->Toast(unknown ? "Group Owners: an edit from an unknown sender was not checked." :
            reason==1 ? "Group Owners: guest edits are not checked reliably on this build." :
                        "Group Owners: rules unavailable. Guest edits are not checked.");
    if (unknown || (reason && (changed || previous!=reason)))
        g_ml->Log(g_mod,"group owners: unchecked edits possible, status %d, unknown senders %d",reason,unknown);
    previous=reason;
}
inline std::wstring Wide(const std::string& s) {
    std::wstring w;
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n > 1) { w.resize(size_t(n)); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n); w.resize(size_t(n - 1)); }
    return w;
}
inline bool ReadText(const std::string& path, std::string* out) {
    FILE* f = _wfopen(Wide(path).c_str(), L"rb");
    if (!f) return false;
    char buf[4096]; size_t n; out->clear();
    while ((n = fread(buf, 1, sizeof buf, f)) > 0 && out->size() < 65536) out->append(buf, n);
    const bool ok = !ferror(f);
    fclose(f);
    return ok;
}
inline bool Missing(const std::string& path) {
    if (GetFileAttributesW(Wide(path).c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    const DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}
inline bool Save();
inline bool WriteText(const std::string& path, const std::string& text) {
    const std::wstring w = Wide(path), t = Wide(path + ".tmp");
    FILE* f = _wfopen(t.c_str(), L"wb");
    if (!f) return false;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    if (fclose(f) == 0 && ok && MoveFileExW(t.c_str(), w.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(t.c_str());
    return false;
}
// the host's own file; a guest: the newest *_owners.txt in its import folder (the host's copy)
inline void Load() {
    if (Blocked()) return;
    std::string path;
    const bool own = g_host || !g_online;
    if (own) {
        path = g_paths.file ? g_paths.file() : "";
        // The disk is behind the rules in use. Try the save again, never go back to the old file.
        if (!path.empty() && path == g_unsavedFile && g_site == g_unsavedSite) { g_file = path; Save(); return; }
    }
    const owners::Table was = g_table;
    const std::string from = g_from;
    g_table = owners::Table(); g_err.clear(); g_from.clear(); g_unread = false; g_unsavedFile.clear();
    if (own) {
        if (path == g_unclaimed) path.clear(); // Save resolves the path on an actual edit
        g_file = path;
    } else if (g_paths.import) {
        const std::string dir = g_paths.import();
        const std::wstring wd = Wide(dir);
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((wd + L"\\*_owners.txt").c_str(), &fd);
        FILETIME best{}; std::wstring name;
        if (h != INVALID_HANDLE_VALUE) {
            do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (name.empty() || CompareFileTime(&fd.ftLastWriteTime, &best) > 0)) { best = fd.ftLastWriteTime; name = fd.cFileName; } }
            while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        if (!name.empty()) {
            char u[MAX_PATH * 3] = ""; WideCharToMultiByte(CP_UTF8, 0, name.c_str(), -1, u, sizeof u, nullptr, nullptr);
            path = dir + "\\" + u;
        }
    }
    std::string text;
    if (!path.empty() && ReadText(path, &text)) {
        owners::Parse(text, &g_table, &g_err);
        g_from = path;
        if (!g_err.empty()) g_ml->Log(g_mod, "group owners: %s: %s (anything unclear is limited to the host)", path.c_str(), g_err.c_str());
        if (!g_err.empty() && !g_open) {
            if (g_host) g_ml->Toast("Group owners: the rules file has a mistake. Unclear rules allow only the host. Check the panel.");
            else if (g_online) g_ml->Toast("Group owners: the imported rules have a mistake. Unclear rules allow only the host. Ask the host for a new copy.");
        }
    } else if (!path.empty() && !Missing(path)) {
        // Another program can hold the file for a moment. That must not open every colour to guests.
        g_unread = true;
        if (from == path) { g_table = was; g_from = from; }
        else if (!own) { g_table.on = true; for (uint32_t& m : g_table.mask) m = 0; }   // never read: host only until it is
    }
    if (g_host || !g_online) Publish();
}
inline bool Save() {
    if (Blocked()) return false;
    // The rules on disk were never read. Do not write defaults over them or into another save.
    if (g_unread && g_from.empty()) return false;
    Publish();
    g_unread = false;
    if (g_file.empty() && g_paths.file) g_file = g_paths.file();
    const std::string text = owners::Serialise(g_table);
    const bool a = !g_file.empty() && WriteText(g_file, text);
    if (a && g_file == g_unclaimed) g_unclaimed.clear();
    if (a) { g_from = g_file; g_err.clear(); }
    g_unsavedFile = a ? std::string() : g_file;
    g_unsavedSite = g_site;
    const std::string sh = g_paths.share ? g_paths.share() : "";
    const bool b = !sh.empty() && WriteText(sh, text);
    if (!a) g_ml->Log(g_mod, "group owners: could not write %s", g_file.c_str());
    else g_ml->Log(g_mod, "group owners: saved %s%s%s", g_file.c_str(), b ? ", guests' copy " : "", b ? sh.c_str() : "");
    return a; // the save's own file, independently of the guests' copy
}
// Live rules are only for display. Never publish, save or mix them with
// the host's file or the guest's manually imported fallback.
inline owners::Table g_remote;
inline std::string g_remoteText;
inline bool LiveRules(std::string_view text) {
    if (text==g_remoteText) return !text.empty();
    g_remoteText.clear();
    if (text.empty() || text.size()>4096) return false;
    std::string bytes(text);
    if (!owners::Parse(bytes,&g_remote) || owners::Serialise(g_remote)!=bytes) return false;
    g_remoteText=std::move(bytes);
    return true;
}
inline bool HasLiveRules() { return g_online && !g_host && g_player>0 && !g_remoteText.empty(); }
// A copy with a mistake or one that cannot be read still counts: on a host without S&D nothing else checks a guest.
inline bool GuestSnapshot() {
    return g_online && !g_host && (!g_from.empty() || g_unread);
}
// May this guest edit a colour, as far as the known rules say? Limits guessed from a damaged copy give way to the
// host's live rules, which are exact.
inline bool GuestMayEdit(int colour, int player) {
    if (transferPaused) return false;
    if (HasLiveRules() && !owners::Allowed(g_remote, colour, player)) return false;
    if (!GuestSnapshot() || (HasLiveRules() && (g_unread || !g_err.empty()))) return true;
    return owners::Allowed(g_table, colour, player);
}
// legend text for the map: a group's owners when the table is on and the group is not open to everyone
inline const char* Legend(int i) {
    const auto& table=HasLiveRules() ? g_remote : g_table;
    if (i < 0 || i > 7 || !g_online || !table.on || table.mask[i] == owners::kEveryone) return nullptr;
    if (!g_host && !HasLiveRules() && !GuestSnapshot()) return nullptr;
    snprintf(g_legend[i], sizeof g_legend[i], "%s%s", g_host || HasLiveRules() ? "" : "snapshot ", owners::Describe(table.mask[i]).c_str());
    return g_legend[i];
}
inline bool PanelOpen() { return g_open && !Blocked(); }

inline void Panel() {
    if (Blocked()) return;
    using namespace paper;
    const float k = S();
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.3f), ImGuiCond_Appearing, ImVec2(0.5f, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16 * k, 14 * k));
    if (ImGui::Begin("##survey_design_owners", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground)) {
        Sheet();
        KeepOnScreen();
        auto ownerNote = [](const char* text) {
            ImGui::PushTextWrapPos(0);
            mapview::CaptionDim(text);
            ImGui::PopTextWrapPos();
        };
        const auto heading = l10n::Resolve(l10n::UiOwnersGroupOwners, fBlack);
        if (heading.text == l10n::UiOwnersGroupOwners.text[0]) {
            if (Title("GROUP OWNERS", "Close")) g_open = false;
        } else {
            { Font title(heading.font, kTitle); ImGui::TextUnformatted(heading.text); }
            ImGui::SameLine();
            if (commands::Hit("owners close", mapview::CaptionButton("##close", ImVec2(0,0), false, kCaps, 0, l10n::Resolve(l10n::UiImportClose, fBold)))) g_open = false;
            Rule();
        }
        const bool edit = g_host || !g_online;
        char t[160];
        if (!g_online) mapview::CaptionDim("Not in a session: this takes effect when you host one.");
        else if (g_host) mapview::CaptionDim("You host: guests' stick edits are checked against this.");
        else if (g_player < 0) mapview::CaptionDim("Waiting for your player number.");
        else { l10n::ShowLine(l10n::UiOwnerPlayer, {std::to_string(g_player)}); }
        if (g_online && g_host && g_hookState < 0) mapview::CaptionDim("Off on this game build (see the log): nothing is checked.", kRed);
        Rule();
        if (edit && g_unread) mapview::CaptionDim("Cannot read the saved rules. Changes are paused until the file can be read.", kRed);
        if (edit && !g_unsavedFile.empty()) mapview::CaptionDim("Could not save. These rules last until you leave the site.", kRed);
        bool changed = false;
        const owners::Table before = g_table;
        if (edit) {
            ImGui::PushID("enforce");
            if (commands::Hit("owners checking", mapview::CaptionButton(g_table.on ? "Checking: on" : "Checking: off", ImVec2(0, 0), g_table.on))) { g_table.on = !g_table.on; changed = true; }
            ImGui::PopID();
        } else if (HasLiveRules()) {
            mapview::CaptionDim(g_remote.on ? "Live host rules · checking on" : "Live host rules · checking off", kInk);
        } else if (GuestSnapshot()) {
            mapview::CaptionDim(g_table.on ? "Imported snapshot: checking on" : "Imported snapshot: checking off", kInk);
            mapview::CaptionDim("The host's current rules may differ.");
            if (g_unread) mapview::CaptionDim(g_from.empty() ? "Cannot read the imported rules. Only the host can edit until the file can be read."
                                                             : "Cannot read the imported rules. The last rules still apply.", kRed);
        } else mapview::CaptionDim("Host permissions unknown. No valid snapshot loaded.", kInk);
        const float bw = std::floor(30 * k), bh = std::floor(24 * k);
        if (edit || HasLiveRules() || GuestSnapshot()) for (int i = 0; i < 8; i++) {
            ImGui::PushID(i);
            uint32_t& m = g_table.mask[i];
            { Font f(fBold, kCaps); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(owners::kGroup[i]); }
            ImGui::SameLine(86 * k);
            if (edit) {
                if (commands::Target("owners all", mapview::CaptionButton("All", ImVec2(std::floor(40 * k), 0), m == owners::kEveryone, kCaps, bh))) { m = owners::kEveryone; changed = true; }
                ImGui::SameLine(0, 4 * k);
                if (commands::Target("owners host", mapview::CaptionButton("Host", ImVec2(std::floor(48 * k), 0), m == 0, kCaps, bh))) { m = 0; changed = true; }
                for (int p = 1; p <= 7; p++) {
                    ImGui::SameLine(0, 4 * k);
                    char n[4]; snprintf(n, sizeof n, "%d", p);
                    const bool on = m != owners::kEveryone && ((m >> p) & 1u);
                    if (commands::Target("owners player", mapview::CaptionButton(n, ImVec2(bw, 0), on, kCaps, bh))) {
                        if (m == owners::kEveryone) m = 1u << p; else m ^= 1u << p;
                        changed = true;
                    }
                }
            } else {
                const auto editors = owners::Describe(HasLiveRules() ? g_remote.mask[i] : m);
                if (editors.starts_with("host + ")) l10n::ShowLine(l10n::UiOwnerList, {editors.substr(7)});
                else mapview::CaptionDim(editors.c_str(), kInk);
            }
            ImGui::PopID();
        }
        Rule();
        if (edit) ownerNote("All allows everyone. Host reserves a colour for you. Pick guest numbers to allow those players too. Compatible guests see changes automatically with Auto sync on. A manual copy is in the share folder.");
        else if (HasLiveRules()) ownerNote("Rules update automatically for the game's stick tool and S&D stake requests. If following the host design, turn off Auto sync in File to edit. Bend radius and bank changes stay on your PC for this session.");
        else {
            ownerNote("Put the host's <save>_owners.txt from the share folder in your import folder. Read again loads the newest copy. S&D checks it before requesting stake changes. Bend radius and bank changes stay on your PC for this session.");
            ImGui::PushID("reload");
            if (commands::Hit("owners reload", mapview::CaptionButton("Read again", ImVec2(0, 0), false))) Load();
            ImGui::PopID();
        }
        if (!g_err.empty()) {
            snprintf(t, sizeof t, "File: %s", g_err.c_str()); mapview::CaptionDim(t, kRed);
            if (edit) mapview::CaptionDim("Unclear rules allow only the host. A change here rewrites the file.", kRed);
            else if (!HasLiveRules()) mapview::CaptionDim("Unclear rules allow only the host. Ask the host for a new copy.", kRed);
        }
        if (changed && g_unread) g_table = before;             // saving would replace rules nobody has seen
        else if (changed) Save();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

// once a frame: session state, hooks on the host, the refusals to report, the panel. key = the panel key went down
inline void Frame(const MLApi* ml, const char* mod, uintptr_t site, bool key) {
    g_ml = ml; g_mod = mod;
    int p = -1;
    const bool online = ml->version >= 5 && ml->Session && ml->Session(&p) == 1;
    const bool host = online && p == 0;
    // A guest's number can settle after joining or change on reconnect without a site or role change.
    const int player = !online ? 0 : (p < 0 || p > owners::kMaxPlayer ? -1 : p);
    // Observe session changes even when we cannot touch this save's
    // rules. Suspend the panel and remember toggles only for this player.
    const bool same=site && deferred.site==site && deferred.online==online && deferred.player==player;
    static bool refresh=false;
    const bool changed = online!=g_online || host!=g_host || site!=g_site;
    if (Blocked()) {
        bool want=same ? deferred.wanted :
            g_open && g_site==site && g_online==online && g_player==player;
        if (key) want=!want;
        if ((key || g_open) && ml->Toast) ml->Toast(requireReload ?
            "Group Owners paused. Reload this save to read its local settings." :
            "Group Owners paused until the save is confirmed.");
        deferred={site,player,online,want};
        const bool entering=!refresh || changed;
        refresh=true;
        g_open=false;
        g_online=online; g_host=host; g_site=site; g_player=player;
        // No writes, fallback, panel edits or installation during a freeze.
        // The dirty editing table is independent of the current Host masks.
        owners::Table active;
        if (!host || !site) PublishMasks(nullptr);
        else if (transferPaused || requireReload)
            PublishMasks(frozenRules && frozenRules(site,active) ? &active : nullptr);
        else if (changed) PublishMasks(nullptr);
        ReportChecks(host,entering,true);
        return;
    }
    if (same && deferred.wanted && !g_open) key=!key;
    deferred={};
    const bool resumed=refresh;
    refresh=false;
    static ULONGLONG retryAt = 0;
    if (changed || resumed) {
        retryAt = 0;                                       // a new visit or role gets its own notice
        if (site != g_site) g_unsavedFile.clear();         // another visit reads its own file
        g_online = online; g_host = host; g_site = site;
        if (online && (changed || !host || g_unsavedFile.empty() || !g_paths.file || g_file!=g_paths.file())) Load();
        else if (online && host) Publish();                // same loaded file, including unsaved rules
        else if (g_unsavedFile.empty()) { g_table = owners::Table(); g_file.clear(); g_from.clear(); g_err.clear(); g_unread = false; }
        if (!host) PublishMasks(nullptr);
    }
    if (changed || player != g_player) {
        g_player = player;
        if (host) ml->Log(mod, "group owners: Host requested limits %s", g_table.on ? "on" : "off");
        else if (online && player >= 0) ml->Log(mod, "group owners: in a session as player %d, %s", player,
            GuestSnapshot() ? "imported snapshot" : "host permissions unknown");
    }
    if (g_unread) {
        const ULONGLONG now = GetTickCount64();
        if (!retryAt) {
            if (online && !host) {
                ml->Log(mod, "group owners: cannot read the imported rules. Trying again.");
                ml->Toast(g_from.empty() ? "Group owners: cannot read the imported rules. Only the host can edit until the file can be read."
                                         : "Group owners: cannot read the imported rules. The last rules still apply.");
            } else ml->Log(mod, "group owners: cannot read %s. Checking stays %s. Trying again.", g_file.c_str(), g_table.on ? "on" : "off");
            if (host) ml->Toast(g_table.on ? "Group owners: cannot read the saved rules. The last rules still apply."
                                           : "Group owners: cannot read the saved rules. Guests' edits are not checked yet.");
            retryAt = now + 2000;
        } else if (now >= retryAt) {
            retryAt = now + 2000;
            Load();
            if (!g_unread) ml->Log(mod, "group owners: rules read, checking %s", g_table.on ? "on" : "off");
        }
    }
    if (!g_unread) retryAt = 0;
    if (host && g_table.on && g_hookState == 0) Install();
    ReportChecks(host,changed || resumed,false);
    std::vector<Refusal> r;
    AcquireSRWLockExclusive(&g_rlk); r.swap(g_refused); ReleaseSRWLockExclusive(&g_rlk);
    static ULONGLONG lastNote = 0;
    for (const Refusal& x : r) {
        ml->Log(mod, "group owners: player %d's stick edit (kind %d) on %s refused: %s may edit it", x.player, x.kind,
                owners::kGroup[x.area & 7], owners::Describe(g_table.mask[x.area & 7]).c_str());
        if (GetTickCount64() - lastNote > 4000) {
            char t[160];
            snprintf(t, sizeof t, "Group owners: player %d's stick on %s refused (%s)", x.player, owners::kGroup[x.area & 7],
                     owners::Describe(g_table.mask[x.area & 7]).c_str());
            ml->Toast(t); lastNote = GetTickCount64();
        }
    }
    if (key) { g_open = !g_open; if (g_open) Load(); }
    if (!g_open) return;
    MLImGui g;
    if (!ml->ImGui(&g)) return;
    paper::Begin(g);
    Panel();
}

}  // namespace mpown
