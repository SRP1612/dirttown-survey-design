// Included by survey_design.cpp after the seat, input and log helpers.
// Calibration observes game-generated snapshots. It never sends machine input.
#pragma once
namespace vehicle_wizard {
using namespace calibration;
struct Wizard {
    uintptr_t machine=0;
    Model model;
    string name,account,notice,lastZip,source,capability;
    std::vector<string> dirs;
    bool open=false, guidance=false, review=false, eligible=false, sequence=false;
    bool automatic=false, discovered=false;
    std::map<string,double> restJoints;
    string restAxis;
    int slot=-1; // -1 editor, 0 rest, 1 first end, 2 second end, 3 optional joint list
    uintptr_t tool=0;
    string toolName;
    uint64_t nextMountCheck=0;
    size_t index=0;
    uint64_t nextPoll=0, promptUntil=0, retryAt=0;
    char binding[64]{};
    bool Editing() const { return open && slot<0; }
    void Close() {open=false;slot=-1;promptUntil=0;}
};
static Wizard ui;

static string File(const Model& m) {
    return OutputRoot()+"\\vehicle_profiles\\"+Digest(m.Key())+".sdcal";
}
static string Read(const string& path) {
    string s;
    return mpown::ReadText(path,&s) && s.size()<65536?s:string{};
}
static string Resolve(const std::vector<string>& dirs,const string& id,string& definition) {
    string rev;
    for (const auto& dir:dirs) {
        const auto manifest=Read(dir+"/mod.toml");
        auto file=grade_profile::ItemFile(manifest,id);
        if (!SimpleName(file) || !file.ends_with(".toml")) continue;
        if (!rev.empty()) {definition.clear();return "ambiguous";}
        definition=Read(dir+"/"+string(file));
        if (definition.empty()) return "missing";
        string_view text=manifest;
        string version;
        while (!text.empty()) {
            auto l=Line(text);
            if (l.starts_with("[")) break;
            auto v=Field(l,"version");
            if (!v.empty() && SimpleName(v)) version=v;
        }
        string script;
        auto step=grade_profile::Definition(definition).step;
        if (SimpleName(step) && step.ends_with(".luau")) script=Read(dir+"/"+string(step));
        rev=version+"-"+Digest(manifest+definition+script);
    }
    return rev;
}
static void Load() {
    auto& m=ui.model;
    ui.source.clear();
    // Reviewed release profiles are compiled in. Never trust a local file
    // to declare official support or change a tracking driver's capabilities.
    static constexpr std::array<string_view,0> reviewed{};
    for (auto profile:reviewed) if (Decode(m,profile)) {ui.source="Reviewed";return;}
    if (Decode(m,Read(File(m)))) ui.source="Local";
}
static void SetTracking(bool readable,grade_profile::Mode mode) {
    ui.automatic=readable && mode!=grade_profile::Mode::Guidance;
    ui.capability=readable?grade_profile::Label(mode):"No grading edge detected";
}
static bool NeedsPrompt() { return !ui.automatic && ui.source.empty(); }
static void Enter() {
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
        ui.dirs=grade_profile::Loaded(log,ui.account);
    },true);
    if (ui.account.empty()) {ui.retryAt=GetTickCount64()+2000;return;}
    std::sort(ui.dirs.begin(),ui.dirs.end());
    ui.dirs.erase(std::unique(ui.dirs.begin(),ui.dirs.end()),ui.dirs.end());
    string def;
    m.id=Id(ui.name);
    m.revision=Resolve(ui.dirs,m.id,def);
    if (m.revision.empty() && ui.name.starts_with("delivered_")) {
        ui.notice="Waiting for the loaded vehicle definition.";
        ui.retryAt=GetTickCount64()+5000;
        return;
    }
    if (m.revision.empty()) {
        m.id=ClassId(m.id);
        m.revision="stock";
        StockAxes(m);
    } else if (!def.empty()) Definition(m,def);
    if (m.revision=="ambiguous" || m.revision=="missing") {
        ui.notice="Vehicle definition unavailable or ambiguous. Check the installed mods.";return;
    }
    trial::Edge e{};
    auto family=contour::Detect(g_machine);
    bool readable=family!=contour::Driver::None && trial::Pose(g_machine,&e);
    if (!readable && m.axes.empty() && !m.pinned) return;
    SetTracking(readable,readable?TrackingProfile(family,ui.name,e.width).mode:grade_profile::Mode::Guidance);
    ui.eligible=true;
    ml->KeyName(MOD,"calibrate vehicle",ui.binding,sizeof ui.binding);
    if (!m.pinned) {ui.toolName=m.attachment="none";Load();}
    if (NeedsPrompt()) ui.promptUntil=GetTickCount64()+12000;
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
        item.Add("unit",a.unit).Add("measured_or_entered",a.seen).Add("valid_range",a.Valid()).Add("manual_mask",a.manual);
        if (a.low) item.Add("declared_min",*a.low);
        if (a.high) item.Add("declared_max",*a.high);
        if (a.seen&1) item.Add("rest",a.value[0]);
        if (a.seen&2) item.Add("first",a.value[1]).Add("first_action",a.first);
        if (a.seen&4) item.Add("second",a.value[2]).Add("second_action",a.second);
        if (a.Valid()) item.Add("min",std::min(a.value[1],a.value[2])).Add("max",std::max(a.value[1],a.value[2]))
                           .Add("reversed",a.value[1]>a.value[2]);
        axes.Add(a.key,item);
    }
    record.Add("machine",m.id).Add("revision",m.revision).Add("game_build",m.build)
          .Add("attachment",m.attachment).Add("source",ui.source).Add("axes",axes);
    return record;
}
// A fixed edge never needs identification. A genuinely interchangeable
// tool must be matched to this carrier, even with duplicate machines on site.
static void ClearTool() {
    auto& m=ui.model;
    ui.restJoints.clear(); ui.restAxis.clear();
    if (ui.discovered) {m.axes.clear();ui.discovered=false;}
    for (auto& a:m.axes) {a.seen=a.manual=0;a.value={};}
    ui.index=0;ui.review=false;ui.slot=-1;ui.sequence=false;
    ui.tool=0;ui.toolName.clear();m.attachment.clear();ui.source.clear();
}
static bool CheckMount() {
    if (!ui.model.pinned) return true;
    uintptr_t tool=0;
    char name[224]{};
    if (ui.machine!=g_machine || !grade_vehicle::MountLayout() ||
        !grade_vehicle::Mounted(g_site,g_machine,tool) ||
        (tool && (!ml->MachineName || !ml->MachineName(tool,name,sizeof name) || !SimpleName(name)))) {
        ClearTool();
        ui.notice="Cannot verify one attached tool. Check the mount and try again.";
        return false;
    }
    const string id=tool?Id(name):"none";
    if (tool==ui.tool && ui.toolName==id) return true;
    const bool changed=!ui.toolName.empty();
    ClearTool();
    string key=id;
    if (tool) {
        string definition;
        auto version=Resolve(ui.dirs,id,definition);
        if (version=="ambiguous" || version=="missing") {ui.notice="Cannot identify this attachment.";return false;}
        if (!version.empty()) key+="@"+version;
    }
    ui.tool=tool;ui.toolName=id;ui.model.attachment=key;
    Load();
    ui.review=!ui.source.empty();
    trial::Edge edge{};
    const auto family=contour::Detect(g_machine);
    const bool readable=family!=contour::Driver::None && trial::Pose(g_machine,&edge);
    SetTracking(readable,readable?TrackingProfile(family,ui.name,edge.width).mode:grade_profile::Mode::Guidance);
    ui.notice=!tool?"No tool mounted. Attach a tool to calibrate it.":
        changed?"Attachment changed. Check the new tool.":"";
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
        if (!m.pinned) ui.toolName=m.attachment="none";
        ui.notice="Attachment mismatch. Check the tool before recording again.";
        return;
    }
    if (ui.slot==3 && m.axes.empty()) {
        // Optional joint discovery for mods without declared lever mappings.
        // The mount was already identified independently of this dump.
        for (const auto& [key,value]:p.joints) m.axes.push_back({key,key});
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
        if (ui.sequence) {a.seen=a.manual=0; a.value={};}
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
    ui.source="Draft";
    ui.notice.clear();
    if (!ui.sequence || ++ui.slot==3) {
        ui.slot=-1;
        if (a.TooLittleTravel()) ui.notice="Too little travel. Check the control and retake both ends.";
        else ui.notice=a.Valid()?"Check the range and direction before continuing.":"Position recorded. Check the other positions.";
    }
    evidence::Event("vehicle_calibration",Snapshot());
}
static void Save() {
    if (!CheckMount()) return;
    auto& m=ui.model;
    auto path=File(m);
    MakeDir(OutputRoot());MakeDir(OutputRoot()+"\\vehicle_profiles");
    if (!mpown::WriteText(path,Encode(m))) {ui.notice="Could not save. Check the output folder.";return;}
    ui.source="Local";
    auto record=Snapshot();
    evidence::Event("vehicle_calibration",record);
    bool shared=mpown::WriteText(path+".json",record.Json());
    ui.Close();
    Say(shared?"Calibration saved in vehicle_profiles. Tracking controls unchanged.":"Calibration saved. Could not write the JSON report.");
}
} // namespace vehicle_wizard
