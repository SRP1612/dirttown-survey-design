// Included by survey_design.cpp after the live stake reader and file helpers.
// Game state stays on the frame thread. A worker owns each file transfer until
// the queue reports completion. Stop discards even a late result from a prior site.
#pragma once
namespace coop {
using namespace design_sync;
struct Checks {
    bool operator==(const Checks&) const = default;
    uint64_t layout=0, settings=0, overrides=0, geometry=0, ground=0;
    string Code() const {
        return Hex(Digest("SD-SYNC-2/"+Hex(layout)+Hex(settings)+Hex(overrides)+Hex(geometry)+Hex(ground))).substr(0,8);
    }
};
static Checks Describe(const Snapshot& snap) {
    return {snap.layout,Digest(Settings(snap.view)),Digest(RoadOverrides(snap.view)),snap.geometry,snap.ground};
}
static bool LocalSurvey() {
    return !g_egOn && !g_egLoading && g_eg.Result().Valid();
}
// Geometry already has a generation counter. Track the other inputs cheaply
// after an export, including changes made while the file is being written.
struct Stamp {
    uint64_t layout=0, geometryRev=0;
    unsigned groundRev=0;
    bool hasSurvey=false;
    double half=0, cut=0, fill=0, reach=0, tolerance=0, gridCell=0, tonnes=0, trim=0;
    bool operator==(const Stamp&) const = default;
};
static Stamp Inputs(uint64_t layout) {
    return {layout,g_geomRev,g_egRev,LocalSurvey(),g_roadHalf,g_cutSlope,
            g_fillSlope,g_slopeReach,g_map.tolerance,cell,density,g_padMaxEdge};
}
using Bytes = std::shared_ptr<const string>;
struct SurveyWork {
    Bytes attachment;
    std::shared_ptr<eg::Grid> grid;
    uint64_t ground = 0;
};
struct Automatic {
    bool enabled=false, triedSurvey=false;
    uint64_t due=0, ground=0;
    unsigned groundRev=0;
    Stamp latest;
    Bytes design, survey;
    std::shared_ptr<eg::Grid> copying;
    std::shared_ptr<SurveyWork> worker;
};
struct Transfer {
    bool ok = false, cancelled = false;
    std::shared_ptr<Snapshot> decoded;
    std::shared_ptr<const eg::Grid> grid;
    Stamp stamp;
    string path;
};
struct Session {
    int player = -1;
    string site, save, code, path, note;
    bool requested = false, includeSurvey = false;
    bool compatible = false;
    uint64_t raw = 0, revision = 0;
    Layout layout;
    std::shared_ptr<Transfer> pending;
    std::shared_ptr<Snapshot> accepted;
    Checks host;
    std::shared_ptr<const eg::Grid> grid;
    Stamp published;
    bool settingsMatch=false, overridesMatch=false;
    string inputCode;
    Automatic automatic;
};
static Session state;
static saveio::Queue io;
static bool holdView = false;   // a guest's S&D bake is planting: stake requests need the local design

static bool Active() { return state.player >= 0; }
static void Stop() {
    if (state.automatic.enabled && !state.player && !g_independent) Network().Publish({}, {}, {});
    state = {};
}
static void AutoReset() { if (state.automatic.enabled) Stop(); }
static bool Published() {
    return state.revision && (!state.automatic.enabled || state.automatic.design) &&
           state.published == Inputs(state.layout.signature) &&
           !state.requested && !state.pending && !g_pruneAt && !g_importBusy && !g_clearBusy;
}
static bool Matches() {
    return viewing && state.accepted && state.compatible && state.settingsMatch &&
        state.overridesMatch && state.host.geometry == g_projSig;
}
static const eg::Grid* SharedGround() {
    if (!Active() || !state.host.ground) return nullptr;
    if (state.player) return Matches() ? state.grid.get() : nullptr;
    return LocalSurvey() && state.published.groundRev == g_egRev &&
           (!state.automatic.enabled || Published()) ? &g_eg.Result() : nullptr;
}
static uint64_t QuantityKey() {
    if (!Active() || !state.revision || (state.player && !viewing)) return 0;
    // Distinguish provisional local totals from those using the verified grid.
    return Digest(state.code) ^ (state.revision<<1) ^ (SharedGround()!=nullptr);
}
static string QuantityStatus() {
    if (!Active()) return {};
    if (!state.player && !Published()) return "Quantities LOCAL";
    if (!SharedGround()) return "Quantities LOCAL";
    return "Original HOST " + state.inputCode + " | Remaining LIVE";
}
static int Player() {
    int p = -1;
    return ml->version >= 5 && ml->Session && ml->Session(&p) ? p : -1;
}
static mapview::SyncChecks Panel() {
    const auto& s = state;
    mapview::SyncChecks rows;
    if (!Active() || (s.player ? !s.accepted : !Published())) return rows;
    if (s.player) {
        rows.emplace_back("Game stakes",viewing ? "MATCH" : s.compatible ? "WAIT" : "DIFFERENT");
        auto check = [&](const char* name, bool match) {
            rows.emplace_back(name,!viewing ? "LOCAL" : match ? "MATCH" : "DIFFERENT");
        };
        check("Engineering settings",s.settingsMatch);
        check("Road overrides",s.overridesMatch);
        check("Road geometry",s.host.geometry == g_projSig);
        rows.emplace_back("Design view",Matches() ? "MATCH" : viewing ? "CHECK DESIGN" : "LOCAL");
    }
    rows.emplace_back("Original ground",SharedGround() ? (s.player ? "MATCH" : "HOST") :
        !s.host.ground ? "NOT INCLUDED" : "LOCAL");
    return rows;
}
static string Status(bool details = true) {
    if (!Active()) return {};
    const auto& s = state;
    string status = s.note;
    if (!s.player && s.note=="Exported" && !Published()) status = "Design changed. Export again.";
    if (s.revision) status += "  r" + std::to_string(s.revision);
    if (details && !s.player && !s.path.empty()) status += "\n" + SaveLeaf(s.path);
    return status;
}
static void BeginSession(int player) {
    auto& s = state;
    s.player = player;
    s.site = g_atSite;
    s.save = g_atSave;
    if (!player) {
        FILETIME time;
        GetSystemTimeAsFileTime(&time);
        s.code = std::to_string(10000000 + ((uint64_t(time.dwHighDateTime) << 32 | time.dwLowDateTime)
                                         ^ GetCurrentProcessId()) % 90000000);
    }
}
static void Start(const string& action, const string& selected = {}) {
    const int player = Player();
    if (player < 0 || (player ? action!="open" : action!="export" && action!="survey")) return;
    if (!g_live || !g_fromSticks || ZeroTrial() || g_independent || g_atSite.empty() || g_atSite == "site") {
        Say("Snapshots need a known site with live Game stakes.");
        return;
    }
    auto& s = state;
    if (s.pending || s.requested || (Active() && (s.player!=player || s.site!=g_atSite || s.save!=g_atSave))) return;
    if (!Active()) BeginSession(player);
    if (player) s.path = selected;
    s.requested = true;
    s.includeSurvey = action=="survey";
    s.note = "Waiting for stakes";
}
// Borrow the host's design and calculation inputs for this frame only.
// Neither polling local settings next frame nor leaving a session sees host overrides.
static auto LocalFields() {
    return std::tie(g_curves,g_bankAutoTrans,g_curveR,g_curveSpacing,g_roadWidth,g_roadHalf,
        g_bankPct,g_eMax,g_speed,g_bankRunoff,g_bankTan,g_gradeRadius,g_gradeLength,g_padMaxEdge,
        g_cutSlope,g_fillSlope,g_slopeReach,g_map.tolerance,cell,density,
        g_radius,g_bankE,g_gradeM,g_gradeRadiusM,g_roadWidths,g_loops,g_roadPaths);
}
static auto SharedFields(Design& d) {
    return std::tie(d.curves,d.smooth,d.radius,d.spacing,d.width,d.half,d.bank,d.maxBank,
        d.speed,d.runoff,d.tangent,d.vertical,d.length,d.trim,d.cut,d.fill,d.reach,d.tolerance,
        d.cell,d.density,d.radii,d.banks,d.grades,
        d.verticals,d.widths,d.loops,d.paths);
}
static void Exchange(Design& d) {
    auto local = LocalFields();
    auto shared = SharedFields(d);
    local.swap(shared);
    stake::g_padMaxEdge = g_padMaxEdge;
}
inline Frame::~Frame() {
    if (applied) { Exchange(applied->view); viewing = false; }
}

static Snapshot Current(const Layout& layout) {
    Snapshot snap;
    snap.layout = layout.signature;
    snap.geometry = g_projSig;
    SharedFields(snap.view) = LocalFields();
    snap.view.Filter(layout);
    return snap;
}
// Open only the attachment chosen by the guest. The Windows picker runs on
// the file worker, so the game can keep simulating while the player browses.
static bool PickFile(HWND owner, Transfer& request) {
    std::vector<wchar_t> path(32768);
    OPENFILENAMEW dialog{sizeof dialog};
    dialog.hwndOwner = owner;
    dialog.lpstrTitle = L"Open the host's design snapshot";
    dialog.lpstrFilter = L"Survey and Design (*.sdsync)\0*.sdsync\0";
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = DWORD(path.size());
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (!GetOpenFileNameW(&dialog)) {
        request.cancelled = !CommDlgExtendedError();
        return false;
    }
    request.path = U8(path.data());
    return true;
}
static void Submit(Session& s, std::shared_ptr<Snapshot> outgoing = {}) {
    auto request = std::make_shared<Transfer>();
    request->stamp = Inputs(s.layout.signature);
    if (outgoing) {
        request->path = ShareDir() + "\\host-" + s.code + "-r" + std::to_string(outgoing->revision) + ".sdsync";
        if (s.includeSurvey) request->grid = std::make_shared<eg::Grid>(g_eg.Result());
    } else request->path.swap(s.path);

    saveio::Job job;
    job.kind = saveio::Kind::Task;
    job.run = [request,outgoing,owner=GetActiveWindow()](string* err) {
        if (outgoing) {
            if (request->grid) {
                outgoing->ground = GroundId(*request->grid);
                if (!outgoing->ground) return true;
            }
            request->decoded = outgoing;
            saveio::Job file;
            file.path = request->path;
            file.data = Attachment(*outgoing,request->grid.get());
            file.createOnly = true;
            request->ok = !file.data.empty() && ExecIo(file,err);
        } else {
            if (request->path.empty() && !PickFile(owner,*request)) return true;
            std::ifstream in(std::filesystem::path(W(request->path)),std::ios::binary|std::ios::ate);
            const std::streamoff size = in.tellg();
            if (size<=0 || size>std::streamoff(kMaxAttachment)) return true;
            string bytes(size_t(size),'\0');
            if (!in.seekg(0).read(bytes.data(),size)) return true;
            auto snap = std::make_shared<Snapshot>();
            auto grid = std::make_shared<eg::Grid>();
            if (ReadAttachment(bytes,*snap,*grid)) {
                request->decoded = snap;
                if (snap->ground) request->grid = std::move(grid);
                request->ok = true;
            }
        }
        return true; // Explicit handoff. Never retry, poll, or overwrite a previous export.
    };
    s.pending = request;
    if (io.Push(std::move(job))) StartIoWorker(io);
}
static void Finish(Session& s) {
    auto result = std::move(s.pending);
    auto snap = result->decoded;
    if (!s.player) {
        if (!result->ok) { s.note = "Export failed. Check the share folder."; return; }
        s.path = result->path;
        s.published = result->stamp;
        s.note = "Exported";
    } else {
        if (result->cancelled) {
            if (!s.accepted) Stop();
            return;
        }
        s.accepted.reset();
        s.grid.reset();
        if (!result->ok || !snap) { s.note = "Cannot read snapshot. Local view."; return; }
        if (snap->site!=Digest(s.site)) { s.note = "Wrong site. Local view."; return; }
        if (s.revision && snap->code!=s.code) { s.note = "Different host file. Close view first."; return; }
        if (snap->revision<s.revision || (snap->revision==s.revision && !(Describe(*snap)==s.host))) {
            s.note = "Older or conflicting snapshot. Local view.";
            return;
        }
        s.code = snap->code;
        s.grid = std::move(result->grid);
        s.accepted = snap;
    }
    s.revision = snap->revision;
    s.host = Describe(*snap);
    s.inputCode = s.host.Code();
}
#include "sync_bridge.h"
inline void Frame::Live(const std::vector<stake::Stick> (&groups)[8], unsigned roads, uint64_t hash) {
    if (AutoActive()) {
        if (!Active() && !g_atSite.empty() && g_atSite!="site" && !g_independent && g_fromSticks && !ZeroTrial()) {
            const int player=Player();
            if (player>=0) {
                BeginSession(player);
                state.automatic.enabled=true;
                state.note="Waiting for stakes";
            }
        }
    } else if (!CatchingUp()) AutoReset();
    if (!Active()) return;
    auto& s = state;
    if (s.player != Player() || s.site != g_atSite || s.save != g_atSave || g_independent || !g_fromSticks || ZeroTrial()) {
        Stop();
        return;
    }
    if (g_pruneAt || g_importBusy || g_clearBusy) {
        if (s.automatic.enabled && !s.player) PausePublication(s);
        return;
    }
    // Leave the layout unread so a stake change here is still noticed afterwards.
    if (s.automatic.enabled && CatchingUp()) { s.note = "Receiving updates"; return; }
    const bool changed = s.raw != hash || !s.layout.signature;
    if (changed) { s.raw = hash; s.layout = Identify(groups,roads); }
    bool received = false;
    if (s.automatic.enabled) {
        if (s.player) received=ReceiveDesign(s);
        else if (s.layout.signature) publish=true;
        else PausePublication(s);
    } else if (!io.Busy()) {
        if (s.pending) {
            Finish(s);
            if (!Active()) return;
            received = true;
        }
        if (s.requested && s.layout.signature) {
            s.requested = false;
            if (s.player) { s.note = "Opening snapshot"; Submit(s); }
            else publish = true; // wait for this frame's projection
        }
    }
    if (!s.layout.signature) { s.note = "Waiting for valid stakes"; return; }
    if (!s.player && !s.requested && !s.pending && s.revision && s.note=="Waiting for valid stakes") s.note="Exported";
    if (!s.accepted) return;
    // Path validation allocates sets. Do it only on a new file or stake layout.
    if (changed || received)
        s.compatible = s.accepted->layout == s.layout.signature && s.accepted->view.Matches(s.layout);
    if (!s.compatible) {
        s.note = "Stakes differ. Local view.";
        return;
    }
    if (holdView) { s.note = "Baking. Local view."; return; }
    applied = s.accepted;
    verify = changed || received;
    Exchange(applied->view);
    viewing = true;
    s.note = s.automatic.enabled ? "Synced" : "Host snapshot";
}
inline void Frame::Ready() {
    auto& s = state;
    if (applied && verify) {
        const auto effective = Describe(Current(s.layout));
        s.settingsMatch = effective.settings == s.host.settings;
        s.overridesMatch = effective.overrides == s.host.overrides;
    }
    if (applied && !Matches()) s.note = "Design differs. Check F8.";
    else if (applied && s.automatic.enabled && s.host.ground && !s.grid)
        s.note = s.automatic.triedSurvey && !s.automatic.worker ?
            "Survey rejected. Quantities LOCAL" : "Design synced. Receiving survey";
    if (!publish || !Active() || s.player) return;
    if (s.automatic.enabled) { PublishDesign(s); return; }
    if (s.includeSurvey && !LocalSurvey()) { s.note = "Survey unavailable. Export design only."; return; }
    auto snap = std::make_shared<Snapshot>(Current(s.layout));
    snap->code=s.code; snap->site=Digest(s.site); snap->revision=s.revision+1;
    Snapshot check;
    if (!Decode(Encode(*snap),check) || !check.view.Matches(s.layout)) { s.note="Unsupported design"; return; }
    s.note="Exporting";
    Submit(s,std::move(snap));
}
} // namespace coop
