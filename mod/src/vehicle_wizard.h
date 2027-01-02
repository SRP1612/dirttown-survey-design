// Included by survey_design.cpp after the seat, input and log helpers.
// Calibration pairs game snapshots with bounded, explicitly started tool sweeps.
#pragma once
#include "vehicle_catalog.h"
namespace vehicle_wizard {
using namespace calibration;
struct Sweep {
    enum Phase { Idle, Settle, Capture, Move, Response } phase=Idle;
    vehicle_response::Test test;
    std::vector<size_t> axes;
    std::vector<Axis> draft;
    std::map<string,unsigned> clear; // ends of each axis recorded with the edge held off the ground
    vehicle_geometry::Endpoint end;
    size_t current=0;
    int seat=-1,position=0;
    uint64_t since=0,stable=0;
    uint32_t target=0;
    uint64_t revision=0;
    double offset=0;
    double origin[3]{};
    trial::Edge anchor{};
    trial::blade_midpoint::SweepReference blade;
    bool usedPlate=false;
    uint64_t debugRun=0,debugCommand=0;
    double debugBaseline=0;
    bool debugMotion=false,debugActive=false;
    std::shared_ptr<contour::Probe> inputGuard;
    contour::Driver driver=contour::Driver::None;
    bool Running() const {return phase!=Idle;}
    bool Still(const trial::Edge& e,uint64_t now) {
        const auto& a=anchor;
        if (std::hypot(e.x-a.x,e.y-a.y,e.z-a.z)>.004 ||
            e.width*std::hypot(e.dx-a.dx,e.dy-a.dy,e.dz-a.dz)>.008) {
            anchor=e; stable=now;
        }
        return now>=stable+700;
    }
};
struct Wizard {
    uintptr_t machine=0;
    Model model;
    vehicle_catalog::Entry detected,implement;
    const vehicle_catalog::Draft* CuttingTool() const {
        return model.pinned?implement.get():detected.get();
    }
    string name,account,notice,lastZip,source,reason;
    grade_profile::Mode mode=grade_profile::Mode::Guidance;
    float width=0;
    bool bladeSeen=false, estimatedTeeth=false;
    vehicle_registration::Saved saved;
    std::vector<string> dirs;
    bool open=false, guidance=false, review=false, eligible=false, sequence=false;
    bool automatic=false, discovered=false, leverOnly=false;
    bool bridge=false; // follows S&D through the game's own Hold Grade
    std::map<string,double> restJoints;
    inspector::Controls bindings;
    std::optional<inspector::Shared> sharedInput;
    std::optional<inspector::KeyClash> keyClash; // a vehicle control on the tracking shortcut
    // Separate from the seat-entry toast so an arming message cannot replace it.
    uint64_t clashUntil=0;
    inspector::Observations samples;
    std::map<string,string> results;
    Sweep sweep;
    vehicle_response::Response response;
    bool height=false;
    bool configure=false,limiter=false;
    string restAxis;
    int slot=-1; // -1 editor, 0 rest, 1 first end, 2 second end, 3 optional joint list
    uintptr_t tool=0;
    string toolName;
    uint64_t nextMountCheck=0;
    size_t index=0;
    uint64_t nextPoll=0, promptUntil=0, retryAt=0;
    char binding[64]{};
    bool Editing() const { return open && slot<0 && !sweep.Running(); }
    void StopSweep() {contour::StopProbe(); sweep={}; configure=false;}
    void Close() {
        StopSweep();
        saved.Cancel(model,source);
        restJoints.clear();restAxis.clear();notice.clear();
        open=false;slot=-1;promptUntil=0;index=0;sequence=false;
    }
};
static Wizard ui;
static void D6XEDebugEvent(const char* state,uint64_t now,const trial::Edge* edge=nullptr,const char* reason=nullptr) {
    const auto& b=ui.sweep;
    if (!b.debugRun || !recorder::debug.Enabled()) return;
    evidence::Object row;
    row.Add("state",state).Add("run_tick_ms",b.debugRun).Add("tick_ms",now)
        .Add("target",b.target).Add("seat",b.seat).Add("vehicle",ui.model.id).Add("revision",ui.model.revision);
    if (edge)
        row.Add("axis","blade_lift").Add("phase",string_view(state)=="settling_without_motion"?"settle":"move")
            .Add("position",b.position).Add("direction","down")
            .Add("command_tick_ms",b.debugCommand).Add("baseline_y_m",b.debugBaseline).Add("edge_y_m",edge->y);
    if (reason) row.Add("reason",reason);
    evidence::Event("d6xe_calibration",row);
}
static void ReportInputStop(const char* reason) {
    if (auto p=ui.sweep.inputGuard) {
        p->Cancel(reason);
        const auto stop=p->FirstStop();
        D6XEDebugEvent("stop",GetTickCount64(),nullptr,stop.reason?stop.reason:reason);
        ml->Log(MOD,"D6XE calibration first stop: %s key=%s value=%.9g elapsed_ms=%llu refresh_age_ms=%llu",
            stop.reason?stop.reason:reason,stop.key[0]?stop.key:"-",stop.value,
            static_cast<unsigned long long>(stop.at>=p->started?stop.at-p->started:0),
            static_cast<unsigned long long>(stop.at>=stop.refresh?stop.at-stop.refresh:0));
    } else D6XEDebugEvent("refused",GetTickCount64(),nullptr,reason);
}

// Frame-owned snapshot. The scanner never touches the active wizard or a live seat.
static std::shared_ptr<const vehicle_catalog::Index> catalog;
static bool CatalogMatches() {
    return catalog && catalog->build==ui.model.build && catalog->dirs==ui.dirs;
}
static vehicle_catalog::Entry Detected(const string& id,const string& revision,const string& definition) {
    if (CatalogMatches()) {
        if (auto draft=catalog->Match(id,revision)) return draft;
    }
    // A seat can arrive before startup discovery finishes.
    if (definition.empty() || revision.empty() || revision=="missing" || revision=="ambiguous") return {};
    auto draft=std::make_shared<vehicle_catalog::Draft>();
    draft->model.id=id;draft->model.revision=revision;draft->model.build=ui.model.build;
    Definition(draft->model,definition,&draft->file);
    if (draft->model.bodies.empty() || !draft->model.ambiguous.empty()) return {};
    return draft;
}

static string File(const Model& m) {
    return OutputRoot()+"\\vehicle_profiles\\"+Digest(m.Key())+".sdcal";
}
static string Read(const string& path) {
    string s;
    return mpown::ReadText(path,&s,grade_profile::kMaxFile) && s.size()<grade_profile::kMaxFile?s:string{};
}
static string Resolve(const std::vector<string>& dirs,const string& id,string& definition) {
    return vehicle_presets::Resolve(dirs,id,definition,Read);
}
static string ResolveCopy(const std::vector<string>& dirs,string& id,string& definition) {
    return vehicle_presets::ResolveCopy(dirs,id,definition,Read);
}
static void Load() {
    auto& m=ui.model;
    ui.source.clear();
    // Reviewed release profiles are compiled in. Never trust a local file
    // to declare official support or change a tracking driver's capabilities.
    const auto preset=vehicle_presets::Registration(m,ui.width);
    const std::array<string_view,1> reviewed{preset};
    const string local=Read(File(m));
    ui.source=vehicle_registration::Load(m,ui.width,local,reviewed);
    ui.saved={m.axes,ui.source};
    if (!local.empty() && ui.source!="Local")
        ui.notice=m.axes.empty()?"Profile not loaded. Read the joint list to check saved ranges.":
            "Local profile does not match this setup or contains invalid readings.";
}
static void SetTracking(bool readable,grade_profile::Mode mode,float width=0,const char* reason="") {
    ui.automatic=readable && mode!=grade_profile::Mode::Guidance;
    ui.leverOnly=ui.bridge=false;
    ui.mode=mode;ui.width=readable?width:0;ui.reason=reason;
    if (readable && ui.model.fixedBlade) ui.bladeSeen=true;
}
// Raise a guidance answer for a reviewed grader or scraper only. The machine must match in full, and a
// near miss keeps guidance and says why. ToggleFollow checks the files again before every start.
static void ApplyReviewed() {
    if (!ui.width || ui.mode!=grade_profile::Mode::Guidance || contour::Detect(g_machine)!=contour::Driver::Script) return;
    const auto match=vehicle_presets::MatchGrade(ui.model,ui.width);
    if (match.grade) SetTracking(true,match.grade->mode,ui.width,vehicle_presets::Tracking(*match.grade,ui.width,match.updated).reason);
    else if (match.refusal && !ui.model.attachment.empty() && !ui.bridge) ui.reason=match.refusal;
}
// Exact manifest, vehicle and step script digest. No native hold or powered descent.
static const vehicle_geometry::ToothProfile* ToothProfile() {
    const auto& m=ui.model;
    if (!ui.machine || ui.machine!=g_machine || !dtg::ReviewedBuild(m.build) ||
        !grade_profile::Is(ui.name,m.id) || m.pinned || m.attachment!="none" ||
        !ui.detected || !ui.detected->file.faces.contains("bucket")) return nullptr;
    const auto* profile=m.id=="liebherr_r9350" && m.revision=="2-6187603064407535344" ? &vehicle_geometry::r9350 :
        m.id=="cat245bme" && m.revision=="32-4759541128381160461" ? &vehicle_geometry::cat245b : nullptr;
    return profile && std::abs(ui.detected->Width()-profile->width)<.001 ? profile : nullptr;
}
static bool ReadTeeth(trial::Edge& edge) {
    uintptr_t actual=0;
    const auto* profile=ToothProfile();
    return profile && grade_vehicle::MountLayout() &&
        grade_vehicle::Mounted(g_site,g_machine,actual) && !actual && profile->Read(g_machine,edge);
}
static bool SeatEdge(trial::Edge& edge,trial::Edge* raw=nullptr) {
    return ui.machine==g_machine && ui.estimatedTeeth ? ReadTeeth(edge) : trial::Pose(g_machine,&edge,raw);
}
static void CheckTracking() {
    trial::Edge edge{};
    const auto family=contour::Detect(g_machine);
    ui.estimatedTeeth=false;
    if (family==contour::Driver::None || !trial::Pose(g_machine,&edge)) {
        if (family==contour::Driver::Script && ReadTeeth(edge)) {
            ui.estimatedTeeth=true;
            return SetTracking(true,grade_profile::Mode::Limit,edge.width,"fixed tooth estimate, lever braking");
        }
        return SetTracking(false,grade_profile::Mode::Guidance);
    }
    const auto p=TrackingProfile(family,ui.name,edge.width);
    SetTracking(true,p.mode,edge.width,p.reason);
    ui.leverOnly=p.leverOnly;
    // Any edge the game reports will do to get here. From now on it is read at the middle of the bucket.
    if (p.leverOnly && ui.model.fixedBucket && !ui.model.pinned)
        trial::blade_row::Use(g_machine,vehicle_presets::CuttingBody(ui.model),true);
    ui.bridge=BridgeTool(family,ui.name,p) && contour::BridgeLayout();
    ApplyReviewed();
}
// The lowest contact can change while the player measures the same fixed blade.
// Recheck the cheap pose first. Only resolve scripts on recovery, not every frame.
static void RefreshBlade() {
    if (ui.eligible && ToothProfile()) { CheckTracking(); return; }
    if (!ui.eligible || ui.machine!=g_machine || !ui.model.fixedBlade || ui.model.pinned ||
        ui.toolName!="none" || ui.sweep.Running()) return;
    trial::Edge e{};
    using vehicle_registration::BladeUpdate;
    const auto update=vehicle_registration::CheckBlade(ui.model,ui.width,trial::Pose(g_machine,&e)?e.width:0);
    if (update==BladeUpdate::Unavailable) return SetTracking(false,grade_profile::Mode::Guidance);
    if (update==BladeUpdate::Unchanged) return;
    CheckTracking();
    if (ui.width && ui.source.empty() && ui.slot<0) {
        ui.notice.clear();
        Load();
        ui.review=vehicle_registration::Measured(ui.model);
    }
}
static bool WorkInProgress() {
    const auto& m=ui.model;
    return ui.machine && ui.machine==g_machine && (ui.width>0 || m.pinned || m.fixedBucket) &&
        (ui.bridge || vehicle_presets::WorkInProgress(m,ui.mode)); // no bucket has been driven on Hold Grade yet
}
static bool NeedsPrompt() {
    // A matching automatic driver already works without a saved calibration.
    return ui.source.empty() && !ui.automatic && !ui.estimatedTeeth && !ui.bridge;
}
static const char* Support() {
    if (ui.bridge && ui.width>0 && !ui.guidance && !ui.limiter)
        return "Automatic height through the vehicle's own Hold Grade. No calibration needed.";
    return vehicle_registration::Support(ui.width>0,ui.mode,ui.guidance,ui.limiter);
}
// An explicit seat choice may enable braking only. Never synthesize a grade
// controller or give a local file the ability to name an input to write.
static grade_profile::Profile Limiter(const Model& m) {
    using namespace grade_profile;
    Profile p;
    if (!m.fixedBucket || m.attachment!="none" || m.revision=="stock") return p;
    unsigned seen=0; // one bit per role: this runs every frame
    for (const auto& a:m.axes) {
        auto role=Implement(m,a);
        if (role==Role::None) continue;
        const unsigned bit=1u<<unsigned(role);
        if (seen&bit) return {};
        seen|=bit;
        if (a.manual || !FullTravel(a) || ReversedLever(a)) continue;
        const auto& k=m.leverForJoint.at(a.key);
        if (role==Role::Boom && (k=="lift" || k=="boom")) p.excavator=k=="lift"?Boom::Lift:Boom::Boom;
        if (role==Role::Stick && (k=="reach" || k=="stick")) p.stick=k=="reach"?"reach":"stick";
        if (role==Role::Curl && (k=="tilt" || k=="bucket" || k=="curl")) p.curl=k=="tilt"?"tilt":k=="bucket"?"bucket":"curl";
    }
    if (p.excavator==Boom::None) return {};
    p.mode=Mode::Limit;p.width=m.fixedWidth;p.reason="selected calibrated bucket limiter";
    return p;
}
static bool CurrentSetup();
static grade_profile::Profile SelectedProfile(contour::Driver family,const string& name,float width,
                                              grade_profile::Profile standard,uintptr_t& mount,const Axis*& direct) {
    const bool usual=!vehicle_presets::ReviewedPack(ui.model.id) &&
        (ui.limiter || ui.height || ui.model.verifiedMount);
    const auto reviewed=usual?vehicle_presets::GradeMatch{}:vehicle_presets::MatchGrade(ui.model,width);
    if (reviewed.refusal && ui.machine==g_machine && ui.name==name && standard.mode==grade_profile::Mode::Guidance)
        standard.reason=reviewed.refusal;
    if ((!usual && !reviewed.grade) || ui.guidance || !ui.eligible || ui.machine!=g_machine || ui.name!=name ||
        family!=contour::Driver::Script || standard.mode!=grade_profile::Mode::Guidance ||
        ui.model.build!=dtg::g_b->id || std::abs(ui.model.fixedWidth-width)>.01f) return standard;
    if (!CurrentSetup()) {
        if (reviewed.grade) standard.reason="the vehicle files or setup changed, leave and re-enter the seat";
        return standard;
    }
    if (reviewed.grade) return vehicle_presets::Tracking(*reviewed.grade,width,reviewed.updated);
    if (ui.model.verifiedMount && ui.tool && vehicle_presets::Find(ui.model,width)) {
        mount=ui.tool;
        return {grade_profile::Mode::Elevation,"matched quick coupler",width,grade_profile::Boom::Lift,"reach","tilt"};
    }
    if (ui.height && standard.leverOnly && ui.response.Valid()) {
        direct=vehicle_presets::BoomAxis(ui.model,width);
        if (direct) return {grade_profile::Mode::Elevation,"tested boom lever",width,grade_profile::Boom::Boom};
    }
    return ui.limiter?Limiter(ui.model):standard;
}
static bool CheckMount();
static void RefreshBindings() {
    ui.bindings=inspector::Overrides(Read(ui.account+"/player/bindings.toml"),ui.model.id,ui.model.revision!="stock");
    ui.sharedInput.reset();
    if (auto g=vehicle_presets::MatchGrade(ui.model,ui.width).grade)
        ui.sharedInput=inspector::SharedInput(ui.model,ui.bindings,g->drive,g->release);
    auto clash=inspector::SharedKey(ui.model,ui.bindings,keybind::Alternatives(SettingStr("follow curves")));
    if (!clash || !ui.keyClash || clash->control!=ui.keyClash->control || clash->shortcut!=ui.keyClash->shortcut)
        ui.clashUntil=0;
    ui.keyClash=std::move(clash);
}
// Said once per vehicle and shortcut, on taking the seat, before the first press can move anything.
static const inspector::KeyClash* TrackingClash() {
    return ui.keyClash && ui.machine && ui.machine==g_machine && (ui.width>0 || ui.model.fixedBlade || ui.model.fixedBucket)
        ? &*ui.keyClash : nullptr;
}
static void RemindKeyClash(uint64_t now) {
    if (TrackingClash() && !ui.clashUntil) ui.clashUntil=now+8000;
}
static void ShowKeyClash(const inspector::KeyClash& clash) {
    // Loader 4.1.7 has a 96-byte toast buffer. Keep the full rebind path on the wrapping slip.
    const auto args=std::initializer_list<std::string_view>{clash.shortcut,clash.control};
    const auto brief=l10n::Sentence{0}(l10n::VehicleShortcut,args);
    const auto detail=l10n::Sentence{0}(l10n::KeyClash,args);
    const char* banner=brief.size()<96 ? brief.c_str() : "Tracking shares a vehicle key. Check Controls.";
    if (!g_mapOpen) ml->Toast(banner);
    KeepNotice(detail.size()<sizeof g_hud.msg ? detail.c_str() : banner);
    ml->Log(MOD,"%s",detail.c_str());
}
static void WarnKeyClash() {
    if (!TrackingClash()) return;
    static std::set<string> warned;
    const auto& clash=*ui.keyClash;
    if (!warned.insert(ui.model.id+"\n"+clash.shortcut+"\n"+clash.control).second) return;
    ml->Log(MOD,"S&D shared key: machine=%s control=%s shortcut=%s",ui.name.c_str(),clash.control.c_str(),clash.shortcut.c_str());
    ShowKeyClash(clash);
}
static void Enter() {
    contour::StopProbe();
    trial::blade_row::Use(0,-1);
    ui={};ui.machine=g_machine;
    if (!g_machine) return;
    ui.name=TrackingMachine();
    if (!SimpleName(ui.name)) return;
    auto& m=ui.model;
    m.build=dtg::g_b->id;
    WithLogText([&](const string& log,unsigned) {
        auto pos=g_logTextFile.rfind("\\log\\");
        if (pos==string::npos || !g_logTextFile.ends_with("."+std::to_string(GetCurrentProcessId())+".log")) return;
        ui.account=g_logTextFile.substr(0,pos);
        ui.dirs=grade_profile::Loaded(log,ui.account,HostMods());
    },true);
    if (ui.account.empty()) {ui.retryAt=GetTickCount64()+2000;return;}
    std::sort(ui.dirs.begin(),ui.dirs.end());
    ui.dirs.erase(std::unique(ui.dirs.begin(),ui.dirs.end()),ui.dirs.end());
    string def;
    m.id=Id(ui.name);
    m.revision=ResolveCopy(ui.dirs,m.id,def);
    if (m.revision.empty() && ui.name.starts_with("delivered_")) {
        ui.notice="Waiting for the loaded vehicle definition.";
        ui.retryAt=GetTickCount64()+5000;
        return;
    }
    if (m.revision.empty()) {
        m.id=ClassId(m.id);
        m.revision="stock";
        StockAxes(m);
    } else if (auto draft=Detected(m.id,m.revision,def)) {
        ui.detected=draft;
        m=draft->model; // copy before applying local measurements, mount or preset
        m.core=vehicle_presets::Core(ui.dirs,m.id,Read);
        // The K11 has its own measured line, and the graders were reviewed on the game's reading.
        if (m.tracked && m.fixedBlade && !m.pinned && m.id!="jk_k11_giant")
            trial::blade_row::Use(g_machine,vehicle_presets::CuttingBody(m));
    } else {
        ui.notice="Vehicle definition unavailable or ambiguous. Check the installed mods.";return;
    }
    if (m.pinned) CheckMount();
    else {
        CheckTracking();
        if (!ui.width && m.axes.empty()) {
            ui.notice="Tracking unavailable. S&D cannot read a grading edge on this vehicle.";
            return;
        }
        if (m.revision=="stock") {ui.toolName=m.attachment="none";Load();}
        else CheckMount();
    }
    ui.eligible=true;
    RefreshBindings();
    ml->KeyName(MOD,"calibrate vehicle",ui.binding,sizeof ui.binding);
    // Players open calibration with the shortcut. Only debug mode offers it on entry.
    if (recorder::debug.Enabled() && NeedsPrompt()) ui.promptUntil=GetTickCount64()+12000;
}
static string Latest(bool fresh=false) {
    string result;
    WithLogText([&](const string& log,unsigned) {
        if (!g_logTextFile.ends_with("."+std::to_string(GetCurrentProcessId())+".log")) return;
        auto pos=log.rfind("\ndebug dump done in ");
        if (pos==string::npos) return;
        string_view tail(log.data()+pos+1,log.size()-pos-1);
        auto line=Line(tail);
        auto slash=line.find_last_of("/\\");
        if (slash==line.npos) return;
        auto name=line.substr(slash+1);
        if (SimpleName(name) && name.starts_with("mark_") && name.ends_with(".zip")) result=name;
    },fresh);
    return result;
}
static void Start(int slot,bool sequence=false) {
    ui.sequence=sequence;
    ui.lastZip=Latest(true);ui.slot=slot;ui.notice.clear();
    ui.nextPoll=GetTickCount64()+300;
}
static evidence::Object Snapshot() {
    const auto& m=ui.model;
    evidence::Object axes,record;
    for (const auto& a:m.axes) {
        evidence::Object item;
        item.Add("unit",a.unit).Add("measured_or_entered",a.estimated?6u:a.seen).Add("valid_range",a.Valid()).Add("manual_mask",a.manual);
        if (auto it=m.leverForJoint.find(a.key);it!=m.leverForJoint.end()) item.Add("control",it->second);
        if (a.low && a.high) item.Add("full_travel",FullTravel(a));
        if (ui.results.contains(a.key)) item.Add("last_sweep",ui.results.at(a.key));
        if (a.low) item.Add("declared_min",*a.low);
        if (a.high) item.Add("declared_max",*a.high);
        if (a.seen&1) item.Add("rest",a.value[0]).Add("rest_source",a.estimated?"midpoint":(a.manual&1)?"entered":"sample");
        if (a.seen&2) item.Add("first",a.value[1]).Add("first_action",a.first);
        if (a.seen&4) item.Add("second",a.value[2]).Add("second_action",a.second);
        if (a.Valid()) item.Add("min",std::min(a.value[1],a.value[2])).Add("max",std::max(a.value[1],a.value[2]))
                           .Add("reversed",a.value[1]>a.value[2]);
        axes.Add(a.key,item);
    }
    record.Add("machine",m.id).Add("revision",m.revision).Add("game_build",m.build)
          .Add("attachment",m.attachment).Add("source",ui.source).Add("axes",axes)
          .Add("edge_width_m",ui.width).Add("tracking",Support());
    if (ui.estimatedTeeth) record.Add("edge_source","estimated tooth line");
    if (ui.response.Valid()) {
        auto response=[](const vehicle_response::Leg& leg) {
            evidence::Object r;
            r.Add("speed_m_s",leg.speed).Add("delay_s",leg.delay).Add("coast_m",leg.coast);
            return r;
        };
        record.Add("boom_up",response(ui.response.up)).Add("boom_down",response(ui.response.down));
    }
    return record;
}
// Match interchangeable tools to the actual carrier. A fixed mod profile
// saved with no attachment cannot describe an additional mounted tool.
static void ClearTool() {
    ui.StopSweep();ui.samples={};ui.results.clear();ui.limiter=false;ui.response={};ui.height=false;
    auto& m=ui.model;
    ui.restJoints.clear(); ui.restAxis.clear();
    if (ui.discovered) {m.axes.clear();ui.discovered=false;}
    if (m.pinned) {m.verifiedMount=false;m.fixedWidth=0;}
    for (auto& a:m.axes) {a.Clear();}
    ui.index=0;ui.review=false;ui.slot=-1;ui.sequence=false;
    ui.tool=0;ui.implement.reset();ui.toolName.clear();m.attachment.clear();ui.source.clear();
    ui.saved={};ui.bladeSeen=false;ui.estimatedTeeth=false;
    SetTracking(false,grade_profile::Mode::Guidance);
}
// A mod's native grade servo never passes through the scripted lever limiter.
// Recognize the digging bucket for measurements only, never as a stock carrier.
static bool ServoCarrier() {
    return ui.model.pinned && ui.detected && ui.detected->file.gradeServo;
}
// Keep the instance name for the mount check. A versioned pack tool is never
// the game's bucket, and this match must never authorize a hydraulic driver.
static bool ServoBucket(string_view id) {
    return ServoCarrier() && (id=="excavator_bucket" || grade_profile::CopyOf(id)=="excavator_bucket");
}
static bool StockBucketPair(const string& id) {
    return ui.model.revision=="stock" && ui.model.id=="excavator" && id=="excavator_bucket";
}
// A second bucket on the site is "excavator_bucket_2". ReadMount still checks its live interface.
static bool StockBucketName(const string& id) {
    return StockBucketPair(id) || StockBucketPair(string(grade_profile::CopyOf(id)));
}
// The game's own tools have no mod version to look up, even when delivery adds its prefix to their name.
static bool GameTool(const string& id) {
    const auto item=grade_profile::CopyOf(id).empty()?string_view(id):grade_profile::CopyOf(id);
    for (auto name:{"excavator_bucket","large_loader_bucket","medium_loader_bucket","planing_bucket","rock_bucket",
                    "loader_planing_bucket","loader_rock_bucket","large_bucket"}) if (item==name) return true;
    return false;
}
static bool ReadMount(uintptr_t& tool,char (&name)[224]) {
    return ui.machine==g_machine && grade_vehicle::MountLayout() &&
        grade_vehicle::Mounted(g_site,g_machine,tool) && (!tool || ui.model.pinned) &&
        (!tool || (ml->MachineName && ml->MachineName(tool,name,sizeof name) && SimpleName(name) &&
            (!StockBucketName(Id(name)) || contour::SameBucket(g_machine,tool))));
}
// The same answer as CheckMount, leaving the calibration untouched. For exports.
static bool MountMatches() {
    if (!ui.model.pinned && ui.model.revision=="stock") return true;
    uintptr_t tool=0;
    char name[224]{};
    if (!ReadMount(tool,name)) return false;
    if (!ui.model.pinned) return ui.toolName=="none";
    return tool==ui.tool && ui.toolName==(tool?Id(name):"none");
}
// F8 and Ctrl+T require the same unversioned stock identity as the panel.
// Re-read the carrier and bucket interface even when the cached name matches.
static uintptr_t StockDiggingBucket(const string& name) {
    if (ui.name!=name || !ui.model.pinned || !ui.tool || !StockBucketPair(ui.model.attachment) ||
        ClassId(name)!="excavator" || !MountMatches()) return 0;
    return ui.tool;
}
static bool CheckMount() {
    if (!ui.model.pinned && ui.model.revision=="stock") return true;
    uintptr_t tool=0;
    char name[224]{};
    if (!ReadMount(tool,name)) {
        ClearTool();
        ui.notice=ui.model.pinned?"Cannot verify one attached tool. Check the mount and try again.":
            "Cannot confirm a fixed tool. Remove any additional attachment and retry.";
        return false;
    }
    if (!ui.model.pinned) {
        if (ui.toolName=="none") return true;
        ui.toolName=ui.model.attachment="none";
        ui.notice.clear();
        if (!ui.width) CheckTracking();
        else ApplyReviewed();
        Load();
        return false;
    }
    const string id=tool?Id(name):"none";
    if (tool==ui.tool && ui.toolName==id) return true;
    const bool changed=!ui.toolName.empty();
    ClearTool();
    string key=id;
    if (tool) {
        string definition, item=id;
        auto version=ResolveCopy(ui.dirs,item,definition);
        if (version.empty() && StockBucketName(id)) item="excavator_bucket";
        key=item;
        // The game also prefixes its own digging bucket on delivery. ReadMount
        // verified its live interface. A native servo can only read guidance from the unversioned digging bucket.
        if (version=="ambiguous" || version=="missing" ||
            (version.empty() && string_view(name).starts_with("delivered_") && !StockBucketPair(item) &&
                !ServoBucket(id) && !GameTool(id))) {
            ui.notice="Cannot identify this attachment.";return false;
        }
        if (!version.empty()) {
            key+="@"+version;
            ui.implement=Detected(item,version,definition);
            if (!ui.implement) {ui.notice="Cannot identify this attachment.";return false;}
        }
    }
    ui.tool=tool;ui.toolName=id;ui.model.attachment=key;
    ui.notice=!tool?"No tool mounted. Attach a tool to calibrate it.":
        changed?"Attachment changed. Check the new tool.":"";
    if (tool) {
        CheckTracking();
        if (auto p=vehicle_presets::Find(ui.model,ui.width); p && p->kind==vehicle_presets::Kind::Coupler &&
            ui.implement && ui.implement->Fits(ui.width)) {
            ui.model.verifiedMount=true;
            ui.model.fixedWidth=p->width;
            if (contour::Detect(g_machine)==contour::Driver::Script)
                SetTracking(true,grade_profile::Mode::Elevation,ui.width,"matched quick coupler");
        }
        Load();
    }
    ui.review=vehicle_registration::Measured(ui.model);
    return false; // cancel any action requested for the previous mount
}
static void Accept(Pose& p);
static void Poll() {
    const auto now=GetTickCount64();
    if (ui.slot<0 || now<ui.nextPoll) return;
    ui.nextPoll=now+350;
    auto file=Latest();
    if (file.empty() || file==ui.lastZip) return;
    ui.lastZip=file;
    auto state=StateFile(fs::path(W(ui.account))/L"dumps"/W(file));
    if (state.empty()) {ui.notice="Could not read the dump. Retry F8 or return to the panel.";return;}
    Pose p;
    if (!ParseSeat(state,ui.name,p)) {ui.notice="Seat mismatch. Stay in this vehicle and retry F8.";return;}
    Accept(p);
}
static void Accept(Pose& p) {
    auto& m=ui.model;
    if (p.attachment!=ui.toolName) {
        ClearTool();
        if (!m.pinned && m.revision=="stock") ui.toolName=m.attachment="none";
        ui.notice="Attachment mismatch. Check the tool before recording again.";
        return;
    }
    if (ui.slot==3 && m.axes.empty()) {
        // Optional joint discovery for mods without declared lever mappings.
        // The mount was already identified independently of this dump.
        Measure(m,p);
        for (const auto& [key,value]:p.joints) {
            auto it=m.declared.find(key);
            Axis axis=it==m.declared.end()?Axis{key,key}:it->second;
            axis.label=key;
            m.axes.push_back(axis);
        }
        ui.discovered=!m.axes.empty();
        ui.slot=-1;
        if (ui.discovered) Load();
        ui.notice=ui.discovered?"Check the axes before recording.":"No joint readings in this dump.";
        return;
    }
    if (ui.slot<0 || ui.slot>2 || ui.index>=m.axes.size()) return;
    Measure(m,p);
    auto& a=m.axes.at(ui.index);
    auto it=p.joints.find(a.key);
    if (it==p.joints.end()) {
        ui.notice="Angle unavailable. Enter the values manually or skip this axis.";ui.slot=-1;return;
    }
    if (ui.slot==0) {
        ui.restJoints=p.joints; ui.restAxis=a.key;
        if (ui.sequence) a.Clear();
    } else if (ui.restAxis==a.key && !(a.manual&1) && std::abs(it->second-a.value[0])<a.MinTravel()) {
        for (const auto& other:m.axes) {
            if (other.key==a.key) continue;
            auto before=ui.restJoints.find(other.key), after=p.joints.find(other.key);
            if (before!=ui.restJoints.end() && after!=p.joints.end() &&
                std::abs(after->second-before->second)>other.MinTravel()) {
                ui.notice=other.label+" moved. Check the "+a.label+" keys and retry F8.";
                return;
            }
        }
    }
    a.Set(ui.slot,it->second,false);
    if (m.fixedBlade && !(a.seen&1)) a.EstimateRest();
    ui.source="Draft";
    ui.notice.clear();
    if (!ui.sequence || ++ui.slot==3) {
        ui.slot=-1;
        if (a.TooLittleTravel()) ui.notice="Too little travel. Check the control and retake both ends.";
        else if ((a.seen&6)==6 && !(a.seen&1)) ui.notice="Check both limits or record a known rest.";
        else ui.notice=a.Valid()?"Check the range and direction before continuing.":"Position recorded. Check the other positions.";
    }
    evidence::Event("vehicle_calibration",Snapshot());
}
static void AddDetected(evidence::Object& report) {
    if (!ui.detected) return;
    evidence::Object detected;
    detected.Add("machine",ui.detected->model.id).Add("revision",ui.detected->model.revision)
            .Add("source","file declarations");
    if (const auto* tool=ui.CuttingTool()) detected.Add("implement",tool->Tool());
    report.Add("detected",detected);
}
static evidence::Object MachineReport() {
    auto report=inspector::Report(ui.model,ui.model.attachment,ui.bindings,ui.samples);
    AddDetected(report);
    report.Add("calibration",Snapshot());
    return report;
}
// Resolve again at the write boundary. The seat and mount can remain the
// same while a workshop update replaces the vehicle or its attachment.
static bool CurrentSetup() {
    if (!CheckMount()) return false;
    const auto& m=ui.model;
    if (!vehicle_registration::Identified(m)) return false;
    if (m.revision=="stock" && !m.pinned) return true;
    string def;
    if (!g_machine || ui.machine!=g_machine || TrackingMachine()!=ui.name ||
        !dtg::g_b || m.build!=dtg::g_b->id || grade_vehicle::Vehicle(g_site)!=g_machine ||
        (m.revision!="stock" && Resolve(ui.dirs,m.id,def)!=m.revision)) return false;
    if (m.pinned) {
        string item=ui.toolName;
        const auto rev=ResolveCopy(ui.dirs,item,def);
        if (rev.empty() && StockBucketName(item)) item="excavator_bucket";
        if (!ui.tool || (rev.empty()?item:item+"@"+rev)!=m.attachment) return false;
    }
    trial::Edge edge{};
    if (!ui.width) return !ui.bladeSeen;
    return SeatEdge(edge) && std::abs(edge.width-ui.width)<=.01f;
}
static bool Save() {
    RefreshBlade();
    if (!CurrentSetup()) {
        ui.notice="Setup changed or unavailable. Check the mount and re-enter the vehicle.";
        return false;
    }
    auto& m=ui.model;
    auto path=File(m);
    const bool adding=!vehicle_registration::Measured(m);
    const auto data=vehicle_registration::Record(m,ui.width);
    Model checked=m;
    if (!vehicle_registration::Restore(checked,ui.width,data)) {
        ui.notice="Cannot verify this profile. Check the edge and ranges.";
        return false;
    }
    string existing;
    if ((adding || (m.fixedBlade && !ui.width)) && mpown::ReadText(path,&existing) &&
        (adding || existing.starts_with("SDVEH1 "))) {
        ui.notice="Profile already exists. Check the edge or read the joint list to review it.";
        return false;
    }
    MakeDir(OutputRoot());MakeDir(OutputRoot()+"\\vehicle_profiles");
    if (!mpown::WriteText(path,data)) {ui.notice="Could not save. Check the output folder.";return false;}
    m.axes=std::move(checked.axes);
    ui.source="Local";
    ui.saved={m.axes,ui.source};
    auto record=Snapshot();
    evidence::Event("vehicle_calibration",record);
    bool shared=mpown::WriteText(path+".json",MachineReport().Json());
    ui.Close();
    if (!shared) Say("Profile saved. Could not write the JSON report.");
    else if (adding) Say("Vehicle added locally. %s",vehicle_registration::Support(ui.width>0,ui.mode,ui.guidance,ui.limiter));
    else Say("Calibration saved in vehicle_profiles.");
    return true;
}
} // namespace vehicle_wizard
