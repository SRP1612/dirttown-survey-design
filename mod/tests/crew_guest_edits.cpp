// Offline crossover test. Only the native API boundary, clock and live stake buffers
// are simulated. The map, shortcuts, private history and guest pump are production code.
#include <windows.h>
static ULONGLONG clockMs=100000;
static SHORT NoKeys(int) { return 0; }
#define GetTickCount64() clockMs
#define GetAsyncKeyState NoKeys
#include "src/survey_design.cpp"
#undef GetAsyncKeyState
#undef GetTickCount64
#include "crew_lab_edits.h"

namespace trials {
using Host=crewlab::EditHost;
using E=mapview::MapEvent;
static Host host;
static int player, delay, sent;
static Area areas[40];
static stake::Stick data[8][256];
static const char* label;
static int passed, failed;
#define EXPECT(x) do { if (!(x)) { printf("FAIL %s/%d line %d %s [%s] sent=%d accepted=%u refused=%u\n", label,delay,__LINE__,#x,g_hud.msg,sent,host.accepted,host.refused); throw 1; } } while(0)

static bool Submit(void*,const void* item) {
    const auto& op=*static_cast<const gfn::StickOp*>(item);
    Host::Request r{};
    switch (op.kind) {
    case gfn::kPlant:r.kind=Host::Plant; break;
    case gfn::kPull:r.kind=Host::Pull; break;
    case gfn::kSteps:r.kind=Host::Height; break;
    case gfn::kMode:r.kind=Host::Mode; break;
    default:return false;
    }
    ++sent;
    r.area=op.area; r.id=op.id; r.x=op.x; r.z=op.z; r.y=op.y;
    r.road=op.road!=0; r.steps=op.steps;
    return host.RequestFromDesigner(r);
}
static void CopyIn() {
    g_design={};
    for (int i=0;i<8;++i) {
        auto& c=host.peers[0].view[i];
        EXPECT(c.points.size()<=256);
        auto* p=data[i];
        for (const auto& q:c.points) *p++={q.x,q.z,q.mark,q.base,q.steps,q.id};
        areas[i]={unsigned(c.road),c.next,uintptr_t(data[i]),uintptr_t(p),uintptr_t(data[i]+256)};
        stake::AddArea(g_design,i,!c.road,data[i],c.points.size(),
            g_loops.on[i]?&g_loops.ids[i]:nullptr, g_roadPaths.col[i].manual?&g_roadPaths.col[i]:nullptr);
    }
}
static void Unmodified() {
    for (int i=0;i<8;++i) {
        auto& c=host.peers[0].view[i];
        EXPECT(areas[i].mode==unsigned(c.road) && areas[i].next==c.next &&
               areas[i].b==uintptr_t(data[i]) && areas[i].e==uintptr_t(data[i]+c.points.size()));
        for (size_t j=0;j<c.points.size();++j) {
            auto& s=c.points[j]; auto& p=data[i][j];
            EXPECT(p.x==s.x && p.z==s.z && p.mark==s.mark && p.base==s.base && p.steps==s.steps && p.id==s.id);
        }
    }
}
static void Tick(int ms=10,bool stop=false) {
    Unmodified();
    clockMs+=ms;
    const auto before=host.peers[0].view;
    host.Tick(clockMs);
    if (before!=host.peers[0].view) CopyIn();
    guest_edit::Step(stop);
    StepGuestBake(stop);
    Unmodified();
}
static void Drain(bool all=true) {
    for (int i=0;i<30000 && (guest_edit::run || g_guestBake || !host.Settled());++i) Tick(delay>100 ? 50 : 10);
    EXPECT(!guest_edit::run && !g_guestBake && host.Settled() && !g_importBusy && !g_clearBusy);
    if (all) EXPECT(host.Shared());
}
static void Finish() {
    EXPECT(guest_edit::run || g_guestBake);
    const auto start=sent;
    Drain();
    EXPECT(sent>start && !host.refused && host.accepted==unsigned(sent) && !g_guestBakeUnresolved);
    EXPECT(strstr(g_hud.msg,"observed"));
}
static void Send(E e) { MapEdit(e); Finish(); }
static void Seed(int n=4,bool bend=false) {
    guest_edit::Reset();
    g_guestBake.reset(); g_guestBakePreview.reset(); g_guestBakeUnresolved=false;
    g_curvePlacements={}; g_map={}; g_map.edit=true; g_live=g_fromSticks=g_mapOpen=true;
    g_curves=true; g_stake=0; g_pickArea=-1; g_roadWidth=6; g_lockedColours=0;
    g_undo.Clear(); g_redo.Clear(); g_radius.clear(); g_bankE.clear(); g_gradeM.clear();
    g_gradeRadiusM.clear(); g_loops={}; g_roadPaths={}; g_stretches.clear(); g_roadWidths.clear();
    g_proj={}; g_roadHalf=3; g_impArm=0; g_align.clear(); g_bank.clear(); g_rampGate={};
    g_atSite="lab"; g_atSave="session"; g_site=0;
    g_hud.msg[0]=0;
    mpown::g_online=false; mpown::LiveRules("");
    g_logPath="no-log-in-lab"; g_logNext=clockMs+10000000;
    player=2; coop::viewing=false; sent=0; host={}; host.now=clockMs;
    host.peers[0].delay=delay;
    host.peers[1].delay=15; host.peers[2].delay=350;
    for (int i=0;i<n;++i) {
        const float x=bend && i>1 ? 40.f : 20.f+i*(bend?20.f:5.f);
        const float z=bend && i>1 ? 100.f : 80.f;
        EXPECT(host.Apply({Host::Plant,0,0,x,z,10},clockMs,true));
    }
    for (auto& p:host.peers) {p.view=host.site;p.deliveries.clear();}
    CopyIn();
    if (n>=3) {
        auto& f=g_design.f.front();
        g_align={align::Build(f,0,[](const stake::P&){return 10.;},5)};
        g_bank={bank::Make(g_align[0],0,20)};
    }
}
static E Add(int a=0,float x=50,float z=80) {
    E e{E::Add}; e.area=a; e.x=x; e.z=z; e.y=10; e.road=true; return e;
}
static E Road(int area=1,bool road=true) {
    E e{E::PlantMany}; e.area=area; e.road=road;
    double z=80+area*10;
    e.pts={{20,z,10},{25,z,10.4},{30,z+3,11}};
    return e;
}
static void Single() {
    Send(Add()); EXPECT(host.site[0].points.size()==5);
    Send(E{E::Undo}); EXPECT(host.site[0].points.size()==4);
    Send(E{E::Redo}); EXPECT(host.site[0].points.back().id==6);
    E del{E::Delete}; del.stake=independent::Index(g_design,{0,6});
    Send(del); EXPECT(host.site[0].points.size()==4);
    EXPECT(ApplyTypedHeight(0,1,1,10.14)); Finish();
    EXPECT(host.site[0].points.front().steps==7);
    g_stake=independent::Index(g_design,{0,1});
    EditKeys(false,nullptr,1); Finish();
    EXPECT(host.site[0].points.front().steps==12);
    E height{E::SetHeight}; height.refs={{0,1}}; height.y=9.9;
    Send(height); EXPECT(host.site[0].points.front().steps==-5);
}
static void Batch() {
    for (int a=1;a<8;++a) Send(Road(a,a%2!=0));
    for (int a=1;a<8;++a) EXPECT(host.site[a].road==(a%2!=0) && host.site[a].points.size()==3);
    E del{E::DeleteMany}; del.refs={{1,1},{2,3},{7,2}}; Send(del);
    EXPECT(host.site[1].points.size()==2 && host.site[2].points.size()==2 && host.site[7].points.size()==2);
    Send(E{E::Undo});
    EXPECT(host.site[7].points.size()==3 && host.site[2].points.size()==3 && !host.site[2].road);
    E clear{E::Clear}; clear.area=7; Send(clear);
    EXPECT(host.site[7].points.empty());
    g_lockedColours=1;
    Send(E{E::ClearAll});
    for (int i=0;i<8;++i) EXPECT(host.site[i].points.size()==(i?0:4));
    Send(E{E::Undo});
    for (int i=1;i<7;++i) EXPECT(host.site[i].points.size()==3 && host.site[i].road==(i%2!=0));
}
static void Grades() {
    E e{E::RoadGrade}; e.refs={{0,1},{0,2},{0,3},{0,4}}; e.y=2;
    Send(e); auto& v=host.site[0].points;
    for (int i=0;i<4;++i) EXPECT(v[i].steps==i*5);
    e.kind=E::Level; e.y=10; Send(e);
    for (auto& s:v) EXPECT(s.steps==0);
    e.kind=E::Heights; e.y=-.1; Send(e);
    for (auto& s:v) EXPECT(s.steps==-5);
    e.kind=E::ToGround; e.ys={10,10.1,10.16,10.3}; Send(e);
    EXPECT(v[2].steps==8);
    g_stake=0; Send(E{E::RampApply});
    EXPECT(v[2].steps==10);
}
static void Moves() {
    EXPECT(ApplyTypedHeight(0,1,1,10.24)); Finish();
    E e{E::Move}; e.stake=independent::Index(g_design,{0,1}); e.x=20.1; e.z=80;
    MapEdit(e); EXPECT(!guest_edit::run && sent==1);
    e.x=18; Send(e);
    auto& v=host.site[0].points;
    EXPECT(v.size()==4 && v.back().id==5 && v.back().x==18 && v.back().steps==12);
    Send(E{E::Undo}); EXPECT(v.back().x==20 && v.back().steps==12);
    Send(E{E::Redo}); EXPECT(v.back().x==18 && v.back().steps==12);
    e.kind=E::MoveMany; e.refs={{0,2},{0,3}}; e.x=0; e.z=2; Send(e);
    EXPECT(std::count_if(v.begin(),v.end(),[](auto& p){return p.z==82;})==2);
    e.kind=E::MoveAll; e.z=5; Send(e);
    for(auto& p:v) EXPECT(p.z>=85);
}
static void Split() {
    const auto initial=host.site;
    E split{E::SplitRoad}; split.area=1; split.refs={{0,2},{0,3}};
    for (int refusal=0;refusal<3;++refusal) {
        host.rejectNext=refusal==1; host.denied=refusal==2 ? 2 : 0;
        MapEdit(split); Drain();
        EXPECT(!sent && host.site==initial && !g_guestBakeUnresolved && g_undo.Empty());
        EXPECT(strstr(g_hud.msg,"Ask the host to split"));
    }
    host.rejectNext=false; host.denied=0;
    Send(Add()); // A refusal leaves other guest edits available.
}
static void Locked(const char* leftover=nullptr) {
    EXPECT(!guest_edit::run && g_guestBakeUnresolved && g_undo.Empty() && g_redo.Empty());
    EXPECT(strstr(g_hud.msg,"reload before editing."));
    EXPECT(leftover ? strstr(g_hud.msg,leftover)!=nullptr : !strstr(g_hud.msg,"duplicated"));
    const auto before=sent;
    MapEdit(Add()); Tick(); EXPECT(sent==before && !guest_edit::run);
}
static void Local() {
    Seed(3,true);
    // Permissions can arrive before a compatible host design. A guest still
    // edits local bend settings without disconnecting or sending requests.
    mpown::g_online=true; mpown::g_player=player; mpown::g_host=false;
    owners::Table rules; rules.on=true;
    EXPECT(mpown::LiveRules(owners::Serialise(rules)) && mpown::HasLiveRules());
    EXPECT(!coop::viewing && CurrentToolAccess().RequestStakes());
    const auto initial=host.site;
    E w{E::WholeRoadWidth}; w.refs={{0,1}}; w.value="8";
    MapEdit(w); EXPECT(DefaultWidth(g_design.f.front())==8);
    w.kind=E::SegmentWidth; w.refs={{0,1},{0,2}}; w.value="7"; MapEdit(w);
    EXPECT(SegmentWidth(0,1,2,8)==7);
    E e{E::SetBank}; e.refs={{0,2}}; e.value="5"; MapEdit(e); EXPECT(!g_bankE.empty());
    e.kind=E::Radius; e.value="12"; MapEdit(e); EXPECT(!g_radius.empty());
    e.kind=E::SetGradeRadius; e.value="40"; MapEdit(e); EXPECT(!g_gradeRadiusM.empty());
    e.kind=E::SetGrade; e.value="6"; MapEdit(e); EXPECT(!g_gradeM.empty());
    e.kind=E::AutoGrade; MapEdit(e); EXPECT(g_gradeM.empty());
    MapEdit(E{E::Undo}); EXPECT(!g_gradeM.empty());
    MapEdit(E{E::Redo}); EXPECT(g_gradeM.empty());
    EXPECT(!sent && host.Shared() && host.site==initial);
    player=0; Tick(); EXPECT(g_bankE.empty() && g_radius.empty() && g_roadWidths.empty() && g_undo.Empty());
}
static void Bake(bool divide,bool section,int n=5) {
    Seed(n);
    E e{E::BakeBank}; e.nativeBake=true; e.area=0; e.stake=0;
    e.autoDivide=divide; e.roadSection=section;
    if(section) e.refs={{0,1},{0,4}};
    MapEdit(e);
    EXPECT(!sent && g_map.gameBake && g_map.gameBake->guestBake);
    const auto preview=*g_map.gameBake;
    if (n>128) EXPECT(preview.parts.size()>1);
    E confirm{E::ConfirmGameBake}; confirm.area=preview.guestColour; confirm.elementId=preview.elementId;
    Send(confirm);
    EXPECT(host.site[0].points.size()==size_t(n) && !host.site[1].road);
    size_t total=0;
    for(int i=1;i<8;++i) total+=host.site[i].points.size();
    EXPECT(total==preview.pts.size() && total>=3);
    size_t at=0;
    for(int a=1;a<8;++a) for(auto& p:host.site[a].points) {
        auto& q=preview.pts[at++];
        EXPECT(!host.site[a].road && p.x==float(q.x) && p.z==float(q.z) && p.mark==dtools::NativeMark(q.y));
    }
    if(n>128) {
        Send(E{E::Undo});
        for(int a=1;a<8;++a) EXPECT(host.site[a].points.empty());
    }
}

static void Paths() {
    E e{E::PathMode}; e.area=0; e.road=true; MapEdit(e);
    auto& path=g_roadPaths.col[0];
    EXPECT(path.manual && path.chains.size()==1);
    e.refs={{0,2},{0,3}}; e.kind=E::PathBreak; MapEdit(e); EXPECT(path.chains.size()==2);
    e.kind=E::PathConnect; MapEdit(e); EXPECT(path.chains.size()==1);
    e.kind=E::PathCap; e.refs={{0,1}}; MapEdit(e);
    EXPECT(path.chains[0].capStart || path.chains[0].capEnd);
    e.kind=E::PathAutoSnap; e.road=false; MapEdit(e); EXPECT(path.unlinked.size()==1);
    e.road=true; MapEdit(e); EXPECT(path.unlinked.empty() && !sent);
    e.kind=E::PathBranchSame; e.x=25; e.z=90; e.y=10; Send(e);
    EXPECT(host.site[0].points.size()==5 && path.chains.size()==2);
    Send(E{E::Undo}); EXPECT(host.site[0].points.size()==4 && path.chains.size()==1);
}
static void Import() {
    stake::Share file;
    file.sticks={{1,true,20,100,10},{1,true,25,100,10.4},{2,false,20,110,10}};
    auto bytes=stake::ShareText(file);
    const char* name="lab.dtdesign";
    FILE* f=fopen(name,"wb"); EXPECT(f);
    auto written=fwrite(bytes.data(),1,bytes.size(),f);
    fclose(f); EXPECT(written==bytes.size());
    FILETIME stamp{1,2};
    ImportFile(name,stamp,"PLANT",-1); EXPECT(g_impArm && !sent);
    // The host changes the mode of an empty destination between clicks.
    host.site[1].road=!host.site[1].road;
    for (auto& peer:host.peers) peer.view=host.site;
    CopyIn();
    ImportFile(name,stamp,"PLANT",-1);
    EXPECT(!g_impArm && !guest_edit::run && !sent && g_undo.Empty());
    ImportFile(name,stamp,"PLANT",-1); EXPECT(g_impArm && !sent);
    ImportFile(name,stamp,"PLANT",-1); Finish();
    EXPECT(host.site[1].points.size()==2 && host.site[2].points.size()==1 && !host.site[2].road);
    ImportFile(name,stamp,"PLANT",-1); EXPECT(!g_impArm && !guest_edit::run);
    Send(E{E::Undo}); EXPECT(host.site[1].points.empty() && host.site[2].points.empty());
}
static void Blocked() {
    EXPECT(!guest_edit::run && g_guestBakeUnresolved && sent==1 && g_undo.Empty());
    MapEdit(Add()); Tick(); EXPECT(sent==1 && !guest_edit::run);
}
static void Resume(unsigned i) {
    host.peers[i].drop=false;
    host.Connect(i,false); host.Connect(i,true); Drain();
}
static void Deny() {
    mpown::g_online=true; mpown::g_player=player; mpown::g_host=false;
    owners::Table rules; rules.on=true; rules.mask[1]=0;
    EXPECT(mpown::LiveRules(owners::Serialise(rules)));
}

static void Snap(decltype(E::Add) kind) {
    const bool curve=kind==E::SnapToCurve;
    if (curve) Seed(3,true);
    auto point=Add(1,curve?36.f:27.f,82);
    point.y=11; point.road=false;
    Send(point);
    g_stake=independent::Index(g_design,{1,1});
    g_proj=proj::Build(g_design,g_bank,1.0);
    Send(E{kind});
    auto& pts=host.site[1].points;
    EXPECT(pts.size()==1 && pts[0].mark==10);
    if(kind==E::SnapToCentre) EXPECT(pts[0].z==80);
    if(kind==E::SnapToEdge) EXPECT(pts[0].z==83);
    if(curve) EXPECT(std::any_of(g_align[0].rings.begin(),g_align[0].rings.end(),
        [&](auto& r){return pts[0].x==float(r.p.x) && pts[0].z==float(r.p.z);}));
}
static void MoveHere() {
    Seed(3,true);
    E e{E::SetBank}; e.refs={{0,2}}; e.value="5"; MapEdit(e);
    EXPECT(g_bankE.size()==1 && uint32_t(g_bankE.begin()->first)==2);
    g_stake=independent::Index(g_design,{0,2});
    g_map.multi={{0,2}};
    double pos[3]={25,10,95};
    EditKeys(true,pos,5); Finish();
    EXPECT(host.site[0].points.back().z==95 && g_map.multi[0].id==4);
    EXPECT(g_bankE.size()==1 && uint32_t(g_bankE.begin()->first)==4);
}
static void FirstObserved() {
    Tick();
    for(int t=0;t<200 && guest_edit::run && guest_edit::run->pending;++t) Tick();
    EXPECT(guest_edit::run && guest_edit::run->at==1 && sent==1 && host.accepted==1);
}
static void InterruptedMove() {
    E e{E::Move}; e.stake=independent::Index(g_design,{0,1}); e.x=18; e.z=80;
    MapEdit(e); FirstObserved();
    auto& pts=host.site[0].points;
    EXPECT(pts.size()==5 && pts.back().x==18 && pts.front().x==20);
    host.rejectNext=true; Drain();
    EXPECT(sent==2 && host.refused==1 && pts.size()==5);
    // The replacement comes first along the road, so the original is now #2.
    Locked("Red #2 may be duplicated");
}
// The replacement is confirmed and the pull was never sent.
static void MoveStoppedBetween(bool escape) {
    E e{E::Move}; e.stake=independent::Index(g_design,{0,1}); e.x=18; e.z=80;
    MapEdit(e); FirstObserved();
    if (escape) Tick(10,true); else { g_lockedColours=1; Tick(); g_lockedColours=0; }
    EXPECT(sent==1 && host.site[0].points.size()==5);
    // The replacement comes first along the road, so the original is now #2.
    Locked("Red #2 may be duplicated");
}
// Between two moves of a group nothing is duplicated, but the group is partial.
static void GroupStoppedBetween() {
    E e{E::MoveMany}; e.refs={{0,2},{0,3}}; e.x=0; e.z=2;
    MapEdit(e); FirstObserved();
    for(int t=0;t<400 && guest_edit::run && guest_edit::run->at<2;++t) Tick();
    EXPECT(guest_edit::run && guest_edit::run->at==2 && !guest_edit::run->pending);
    Tick(10,true);
    EXPECT(sent==2 && host.site[0].points.size()==4);
    Locked();
}

static void Junction() {
    E e{E::PathMode}; e.area=0; e.road=true; MapEdit(e);
    e.kind=E::PathBranchSame; e.x=25; e.z=90; e.y=10; Send(e);
    auto& path=g_roadPaths.col[0];
    EXPECT(path.chains.size()==2);
    e.kind=E::PathConnect; e.refs={{0,5},{0,2}}; MapEdit(e);
    EXPECT(path.chains[1].tieStartId==2);
    e.kind=E::PathDetachTie; MapEdit(e);
    EXPECT(!path.chains[1].tieStartId && sent==1);
    MapEdit(E{E::Undo}); EXPECT(path.chains[1].tieStartId==2 && sent==1);
}
static void LoopOrder() {
    Seed(3,true); MapEdit(E{E::LoopRoad}); CopyIn();
    const auto ids=g_loops.ids[0];
    EXPECT(g_loops.on[0] && ids.size()==3);
    MapEdit(E{E::LoopStickLater});
    EXPECT(g_loops.ids[0]!=ids && !sent);
    MapEdit(E{E::Undo}); EXPECT(g_loops.ids[0]==ids && !sent);
}

template<class F> void Trial(const char* name,F test) {
    label=name;
    try { Seed(); test(); ++passed; printf("PASS %s/%d (%d requests)\n",name,delay,sent); }
    catch(int) { ++failed; }
}
static void Ignore(const char*,const char*,...) {}
int Run() {
    setvbuf(stdout,nullptr,_IONBF,0);
    MLApi api{}; api.version=5;
    api.Log=Ignore;
    api.Toast=[](const char*){}; api.FreeMouse=[](const char*,int){};
    api.Session=[](int* p){*p=player;return 1;};
    api.Setting=api.KeyName=[](const char*,const char*,char*,int){return 0;};
    ml=&api; gfn::g_edit=Submit;
    g_areas=uintptr_t(areas);
    *reinterpret_cast<float*>(g_areas+0x42c)=.02f;
    *reinterpret_cast<float*>(g_areas+0x448)=.5f;
    for (int ms:{0,155,650}) {
        delay=ms;
        if (!ToolAccess::kGuestStakeRequests) {
            Trial("disabled",[]{
                auto initial=host.site;
                MapEdit(Add()); MapEdit(Road()); EditKeys(false,nullptr,1);
                MapEdit(E{E::ClearAll}); MapEdit(E{E::LoopRoad});
                E bake{E::BakeBank}; bake.nativeBake=true; bake.area=0; bake.stake=0;
                MapEdit(bake); Tick();
                EXPECT(!sent && !guest_edit::run && GuestBakePlayer()<0 && !g_map.gameBake);
                EXPECT(host.site==initial && !g_loops.on[0] && g_undo.Empty());
            });
            continue;
        }
        Trial("snap surface",[]{Snap(E::SnapToRoad);});
        Trial("snap edge",[]{Snap(E::SnapToEdge);});
        Trial("snap centre",[]{Snap(E::SnapToCentre);});
        Trial("snap curve",[]{Snap(E::SnapToCurve);});
        Trial("move here",MoveHere);
        Trial("partial move",InterruptedMove);
        Trial("move stopped by Esc",[]{MoveStoppedBetween(true);});
        Trial("move stopped by lock",[]{MoveStoppedBetween(false);});
        Trial("group stopped between moves",GroupStoppedBetween);
        Trial("full colour",[]{
            Seed(256); MapEdit(Add(0,1500)); Drain(); EXPECT(!sent && host.site[0].points.size()==256);
        });
        Trial("local API refusal",[]{
            host.Connect(0,false); MapEdit(Road()); Drain(false);
            EXPECT(sent==1 && !host.accepted && !g_guestBakeUnresolved); Resume(0);
        });
        Trial("junction",Junction); Trial("loop order",LoopOrder);
        Trial("duplicate press",[]{
            MapEdit(Road()); Tick(); MapEdit(Add()); Drain();
            EXPECT(sent==3 && host.site[0].points.size()==4 && host.site[1].points.size()==3);
        });
        Trial("stop after reply",[]{
            MapEdit(Road()); FirstObserved(); Tick(10,true); Drain();
            EXPECT(sent==1 && host.site[1].points.size()==1);
            Locked();
        });
        Trial("last moment lock",[]{
            MapEdit(Road()); FirstObserved(); g_lockedColours=2; Drain();
            EXPECT(sent==1 && host.site[1].points.size()==1);
            Locked();
        });
        Trial("manual paths",Paths);
        Trial("loop",[]{ Seed(3,true); MapEdit(E{E::LoopRoad}); EXPECT(!sent && g_loops.on[0]); });
        Trial("curve sticks",[]{
            Seed(3,true);
            const auto guide = host.site[0];
            MapEdit(E{E::PlaceCurveSticks});
            EXPECT(guest_edit::run && !g_curvePlacements[1].placed && strstr(g_hud.msg,"queued"));
            Drain();
            EXPECT(host.site[0]==guide && host.site[1].points.size()>=2 && host.site[1].road);
            EXPECT(strstr(g_hud.msg,"Select Blue") && strstr(g_hud.msg,"Keep Red") && strstr(g_hud.msg,"Skipped"));
            EXPECT(mapview::CurveRoads(g_design,g_curvePlacements).targetFor[0]==2);
            Send(E{E::Undo});
            EXPECT(host.site[1].points.empty() && host.site[0]==guide);
            EXPECT(!mapview::CurveRoads(g_design,g_curvePlacements).targetFor[0]);
        });
        Trial("cancel curve stakes",[]{
            Seed(3,true); MapEdit(E{E::PlaceCurveSticks}); Tick(10,true); Drain();
            EXPECT(!sent && !g_curvePlacements[1].placed && !strstr(g_hud.msg,"Select Blue"));
        });
        Trial("import",Import);
        Trial("multi-colour bake",[]{Bake(true,false,129);});
        Trial("silent refusal",[]{
            host.rejectNext=true; MapEdit(Road()); Drain(); Blocked();
            EXPECT(host.refused==1 && host.site[1].points.empty());
        });
        Trial("cancel before send",[]{
            MapEdit(Road()); Tick(10,true); Drain(); EXPECT(!sent && !g_guestBakeUnresolved);
        });
        Trial("cancel in flight",[]{
            MapEdit(Road()); Tick(); Tick(10,true); Drain(); Blocked();
            EXPECT(host.site[1].points.size()==1);
        });
        Trial("close map",[]{MapEdit(Road()); g_mapOpen=false; Drain(); EXPECT(!sent);});
        Trial("lost slot",[]{MapEdit(Road()); Tick(); player=-1; Drain(); Blocked();});
        Trial("different guest",[]{MapEdit(Road()); player=3; Drain(); EXPECT(!sent);});
        Trial("different save",[]{MapEdit(Road()); g_atSave="other"; Drain(); EXPECT(!sent);});
        Trial("shared view",[]{coop::viewing=true; MapEdit(Add()); Tick(); EXPECT(!sent && !guest_edit::run);});
        Trial("new lock",[]{MapEdit(Road()); g_lockedColours=2; Drain(); EXPECT(!sent);});
        Trial("new owner rules",[]{MapEdit(Road()); Deny(); Drain(); MapEdit(Road()); Drain(); EXPECT(!sent);});
        Trial("missed observer",[]{
            host.peers[2].drop=true; MapEdit(Add()); Drain(false); Tick(60000);
            EXPECT(!host.Shared() && host.peers[0].view==host.site && host.peers[1].view==host.site && host.accepted==1);
            Resume(2);
        });
        Trial("lost designer",[]{
            MapEdit(Road()); Tick(); host.Connect(0,false); Drain(false);
            EXPECT(host.accepted==1 && !host.Shared()); Resume(0); Blocked();
        });
        Trial("deadline",[]{
            host.peers[0].delay=4050; MapEdit(Road()); Drain(); Blocked(); EXPECT(host.accepted==1);
        });
        Trial("deadline frame",[]{   // the copy lands on the frame the wait ends
            host.peers[0].delay=4000; MapEdit(Road()); Finish(); EXPECT(host.accepted==3);
        });
        Trial("freeze",[]{           // no frames for 9 s, the copy arrived meanwhile
            MapEdit(Road()); Tick(); EXPECT(sent==1 && guest_edit::run); Tick(9000); EXPECT(guest_edit::run);
            Drain(); EXPECT(sent==3 && host.accepted==3 && !g_guestBakeUnresolved);
        });
        Trial("conflict",[]{
            MapEdit(Road()); Tick();
            EXPECT(host.Apply({Host::Plant,1,0,99,99,10},clockMs,true));
            Drain(); Blocked(); EXPECT(host.site[1].points.front().x==99);
        });
        Trial("other colour",[]{
            MapEdit(Road()); Tick();
            EXPECT(host.Apply({Host::Plant,2,0,99,99,10},clockMs,true));
            Drain(); EXPECT(sent==3 && host.site[1].points.size()==3 && !g_guestBakeUnresolved);
        });
        Trial("stale undo",[]{
            Send(Add()); EXPECT(!g_undo.Empty());
            EXPECT(host.Apply({Host::Pull,0,1},clockMs,true));
            Drain(); MapEdit(E{E::Undo}); Drain(); EXPECT(sent==1 && g_undo.Empty());
        });
        Trial("single",Single); Trial("batch",Batch); Trial("grades",Grades);
        Trial("moves",Moves); Trial("split",Split); Trial("local",Local);
        Trial("whole",[]{Bake(false,false);}); Trial("section",[]{Bake(false,true);});
        Trial("divide",[]{Bake(true,false);}); Trial("divide section",[]{Bake(true,true);});
    }
    printf("Production guest: %d passed, %d failed\n",passed,failed);
    return failed ? 1 : 0;
}
} // namespace trials
int main() { return trials::Run(); }
