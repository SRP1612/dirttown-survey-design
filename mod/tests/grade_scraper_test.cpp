// Reviewed graders and scrapers: which files qualify, where the 627F lip is, what a scraper holds over a
// bank or crown, and when S&D lets go. Fake machine and memory. Nothing here is a game run.
//   grade_scraper_test --installed <workshop-mods folder>   checks the real files, read only
#define NOMINMAX
#include <windows.h>
static ULONGLONG fixtureClock=10000;
static ULONGLONG FixtureTickCount() { return fixtureClock; }
#define GetTickCount64 FixtureTickCount
#include "../src/contour_control.h"
#include "../src/vehicle_catalog.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace contour;
using std::string;
using std::string_view;
using trial::Edge;
using trial::Errors;
using trial::Run;
using trial::blade_midpoint::Frame;
using trial::blade_midpoint::Vec;
using trial::scraper_lip::Box;
constexpr double kRad=3.14159265358979323846/180;

// ---- which files qualify
static calibration::Model Reviewed(const vehicle_presets::Grade& g) {
    calibration::Model m;
    m.build="d92831bb5c11";m.id=g.id;m.revision=g.revision;m.attachment="none";m.fixedWidth=g.width;
    std::string_view rest=g.linkage;
    auto next=[&] {
        const auto cut=rest.find('/');
        std::string part(rest.substr(0,cut));
        rest.remove_prefix(cut==rest.npos?rest.size():cut+1);
        return part;
    };
    std::string parent=next();
    m.bodies.emplace(parent,0);
    while (!rest.empty()) {
        const auto joint=next(), child=next();
        const auto colon=joint.find(':');
        auto& j=m.joints[joint.substr(0,colon)];
        j.parent=parent;j.child=child;j.kind=joint.substr(colon+1);
        m.bodies.emplace(child,int(m.bodies.size()));
        parent=child;
    }
    return m;
}
static void Matching() {
    using namespace vehicle_presets;
    for (const auto& g:grades) {
        const auto good=Reviewed(g);
        auto refused=[&](auto change,float width=0) {
            auto m=good;
            change(m);
            const auto r=MatchGrade(m,width?width:g.width);
            return !r.grade && r.refusal;
        };
        const auto r=MatchGrade(good,g.width);
        assert(r.grade==&g && !r.refusal && CuttingBody(good)==good.bodies.at(std::string(g.body)));
        const auto p=Tracking(g,g.width);
        assert(p.checks.reviewed && p.excavator==Boom::None && !p.stick && !p.curl);
        assert(p.checks.lowestPoint==(p.mode==Mode::Elevation));
        const std::string body(g.body);
        assert(refused([](auto& m){m.revision+="1";}));
        assert(refused([](auto& m){m.build="25c710534b58";}));
        assert(refused([](auto& m){m.pinned=true;}));
        assert(refused([](auto& m){m.attachment="ripper";}));
        assert(refused([](auto& m){m.attachment.clear();}));
        assert(refused([](auto& m){m.ambiguous.insert("anything");}));
        assert(refused([&](auto& m){m.bodies.erase(body);}));
        assert(refused([&](auto& m){for (auto& [k,j]:m.joints) if (j.child==body) j.kind="gimbal2";}));
        assert(refused([&](auto& m){m.joints["second"]={"elsewhere",body,"hinge"};}));
        assert(refused([](auto& m){m.joints.erase(m.joints.begin());}));
        assert(refused([](auto& m){m.fixedWidth+=.05f;}));
        assert(refused([](auto&){},g.width+.05f));
        assert(refused([](auto&){},NAN));
        assert(ReviewedPack(g.id));
        // Patterns alone never pass one of these, delivered or not, whatever the width reads.
        for (const auto& name:{string(g.id),"delivered_"+string(g.id),"delivered_"+string(g.id)+"_2"}) for (float width:{g.width,0.f}) {
            const auto held=Withhold(name,width);
            assert(held && held->mode==Mode::Guidance && held->width==width && *held->reason);
        }
        assert(p.checks.lip==(g.id=="scraper_627f") && NeedsLip(good)==p.checks.lip);
        assert(WorkInProgress(good,p.mode) && WorkInProgress(good,Mode::Guidance));
    }
    // Supported: stock machines with stock tools and recognized dozers. Everything else carries the label.
    calibration::Model seat;
    assert(!WorkInProgress(seat,Mode::Guidance));
    seat.id="excavator";seat.revision="stock";seat.pinned=true;
    for (auto tool:{"","none","excavator_bucket"}) {seat.attachment=tool;assert(!WorkInProgress(seat,Mode::Limit));}
    seat.attachment="drm_solo_gp175@48-1";
    assert(WorkInProgress(seat,Mode::Guidance));
    calibration::Model dozer;
    dozer.id="somebody_elses_dozer";dozer.revision="1-2";dozer.attachment="none";dozer.fixedBlade=true;dozer.bodies["blade"]=2;
    assert(!WorkInProgress(dozer,Mode::Full) && WorkInProgress(dozer,Mode::Guidance) && WorkInProgress(dozer,Mode::Elevation));
    dozer.bodies["moldboard"]=3;
    assert(WorkInProgress(dozer,Mode::Full));
    assert(Withhold("gh_140h_dozer",3.658f) && Withhold("delivered_gh_140h_dozer",3.658f));
    for (auto name:{"","dozer","bulldozer_d11","scraper","cat24","gh_140h","delivered_somebody_elses_grader"})
        assert(!Withhold(name,4));
    // A joint loop ends instead of running on.
    calibration::Model loop;
    loop.joints["a"]={"y","x","hinge"};loop.joints["b"]={"x","y","hinge"};
    assert(Linkage(loop,"x").empty());
    calibration::Model other;
    other.build="d92831bb5c11";other.id="somebody_elses_grader";other.revision="1-2";other.attachment="none";other.fixedWidth=4;
    assert(!MatchGrade(other,4).grade && !MatchGrade(other,4).refusal && !ReviewedPack(other.id));
    // Its blade levers can be switched to the front blade, so letting go cannot be promised.
    other.id="gh_140h_dozer";
    assert(!MatchGrade(other,3.658f).grade && MatchGrade(other,3.658f).refusal && ReviewedPack(other.id));
    const grade_profile::Profile usual{Mode::Full,"scripted blade",4};
    assert(!usual.checks.reviewed && !usual.checks.lowestPoint && usual.checks.stepGap==1);
}

// ---- 627F lip
static Box Plate(float x,float y,float z,float hx,float hy,float hz,double degrees=0) {
    Box b{};
    b.centre[0]=x;b.centre[1]=y;b.centre[2]=z;
    b.half[0]=hx;b.half[1]=hy;b.half[2]=hz;
    b.q[0]=float(std::sin(degrees*kRad/2));b.q[3]=float(std::cos(degrees*kRad/2));
    return b;
}
// An invented bowl with the same kind of parts: floor, tilted lip, sides and cutters that stand out past it.
static std::array<Box,12> Bowl() {
    std::array<Box,12> b;
    b.fill(Plate(0,1,-1,.5f,.1f,.1f));
    b[0]=Plate(0,-.60f,-.4f,1.5f,.02f,1.5f);
    b[1]=Plate(0,-.61f,1.23f,1.54f,.02f,.22f,6);
    b[2]=Plate(1.54f,.4f,-.8f,.04f,1.02f,1.2f);b[3]=b[2];b[3].centre[0]*=-1;
    b[4]=Plate(1.56f,-.5f,1.6f,.02f,.12f,.15f);b[5]=b[4];b[5].centre[0]*=-1;
    return b;
}
static Frame Pose3(double roll,double pitch,double yaw,Vec origin={100,10,200}) {
    const double cr=std::cos(roll*kRad),sr=std::sin(roll*kRad),cp=std::cos(pitch*kRad),sp=std::sin(pitch*kRad),
        cy=std::cos(yaw*kRad),sy=std::sin(yaw*kRad);
    auto turn=[&](Vec v) {
        v={v.x*cr-v.y*sr,v.x*sr+v.y*cr,v.z};
        v={v.x,v.y*cp-v.z*sp,v.y*sp+v.z*cp};
        return Vec{v.x*cy+v.z*sy,v.y,-v.x*sy+v.z*cy};
    };
    return {origin,turn({1,0,0}),turn({0,1,0}),turn({0,0,1})};
}
// What the game's reader returns: the lowest of each shape's four corners at the middle of its width.
static Edge GameEdge(const Frame& f,const Box* boxes,size_t n,float width) {
    Vec best{0,1e9,0};
    for (size_t i=0;i<n;++i) for (int k=0;k<4;++k) {
        const auto p=trial::scraper_lip::World(f,boxes[i].Corner(k));
        if (p.y<best.y) best=p;
    }
    return {best.x,best.y,best.z,0,float(f.across.x),float(f.across.y),float(f.across.z),0,width};
}
static unsigned LipCases(const Box* boxes,size_t n) {
    using namespace trial::scraper_lip;
    unsigned side=0;
    Vec lip{};
    assert(Find(boxes,n,lip) && std::abs(lip.x)<1e-6);
    for (double roll:{-12.,-4.,-1.5,0.,1.5,4.,12.}) for (double pitch:{-8.,-2.,0.,2.,8.}) for (double yaw:{0.,73.,190.}) {
        const auto f=Pose3(roll,pitch,yaw);
        assert(f.Orthonormal());
        auto e=GameEdge(f,boxes,n,kWidth);
        const auto want=World(f,lip);
        side+=std::hypot(e.x-want.x,e.y-want.y,e.z-want.z)>.05;
        assert(Resolve(f,boxes,n,e));
        assert(std::hypot(e.x-want.x,e.y-want.y,e.z-want.z)<1e-6 && vehicle_geometry::Centred(e,f.origin,f.across));
        for (auto spoil:{0,1,2,3}) {
            auto bad=GameEdge(f,boxes,n,kWidth);
            if (spoil==0) bad.y+=.01;
            if (spoil==1) bad.x+=.3;
            if (spoil==2) bad.width=3.2f;
            if (spoil==3) {bad.dx*=-1;bad.dy*=-1;bad.dz*=-1;}
            const auto kept=bad;
            assert(!Resolve(f,boxes,n,bad) && bad.x==kept.x && bad.y==kept.y); // never half changed
        }
    }
    return side;
}
static void Lip() {
    using namespace trial::scraper_lip;
    const auto good=Bowl();
    assert(LipCases(good.data(),good.size())>50);   // the raw reading really is a side or heel in most of these
    Vec lip{};
    auto refuses=[&](auto change) {auto b=good;change(b);return !Find(b.data(),b.size(),lip);};
    assert(!Find(good.data(),11,lip));
    assert(refuses([](auto& b){b[6]=b[1];}));                  // two candidates
    assert(refuses([](auto& b){b[1].half[0]=1.6f;}));          // none
    assert(refuses([](auto& b){b[1].centre[0]=.1f;}));         // off centre
    assert(refuses([](auto& b){b[1]=Plate(0,-.61f,1.23f,1.54f,.02f,.22f,-6);}));
    assert(refuses([](auto& b){b[1]=Plate(0,-.61f,1.23f,1.54f,.02f,.22f,0);}));
    assert(refuses([](auto& b){b[9].q[3]=NAN;}));
    assert(refuses([](auto& b){b[9].half[1]=0;}));
}

// ---- a dozer blade made of a middle plate, swept segments and side plates
static std::vector<Box> Row() {
    std::vector<Box> b{Plate(0,-1.03f,5.15f,2,.04f,.217f,51)};
    for (float side:{-1.f,1.f}) {
        for (int i=0;i<4;++i) b.push_back(Plate(side*(2.14f+.29f*i),-1.03f,5.23f+.105f*i,.144f,.04f,.217f,51));
        b.push_back(Plate(side*3.1f,-.65f,5.07f,.045f,.35f,.2f));
    }
    b.push_back(Plate(0,.2f,4.6f,2.1f,.7f,.08f));
    return b;
}
static void RowLine() {
    namespace row=trial::blade_row;
    const auto good=Row();
    Vec line{};
    assert(row::Find(good.data(),good.size(),line) && line.x==0);
    unsigned side=0;
    for (double roll:{-12.,-4.,-.05,0.,.05,4.,12.}) for (double pitch:{-15.,-2.,0.,2.,15.}) for (double yaw:{0.,73.,190.}) {
        const auto f=Pose3(roll,pitch,yaw);
        auto e=GameEdge(f,good.data(),good.size(),6.3f);
        side+=!vehicle_geometry::Centred(e,f.origin,f.across);
        const auto want=trial::scraper_lip::World(f,line);
        assert(row::Resolve(f,good.data(),good.size(),e) && vehicle_geometry::Centred(e,f.origin,f.across));
        assert(std::hypot(e.x-want.x,e.y-want.y,e.z-want.z)<1e-6);                 // one line at every angle
        for (int spoil:{0,1,2}) {
            auto bad=GameEdge(f,good.data(),good.size(),6.3f);
            if (spoil==0) bad.y+=.01;
            if (spoil==1) bad.x+=.3;
            if (spoil==2) {bad.dx*=-1;bad.dy*=-1;bad.dz*=-1;}
            const auto kept=bad;
            assert(!row::Resolve(f,good.data(),good.size(),bad) && bad.x==kept.x && bad.y==kept.y && bad.z==kept.z);
        }
    }
    assert(side>=60);                                                             // even 0.05 degrees moves the raw answer
    auto refuses=[&](auto change) {auto b=good;change(b);return !row::Find(b.data(),b.size(),line);};
    assert(refuses([](auto& b){b.resize(1);}));                                    // one plate needs no help
    assert(refuses([](auto& b){b.resize(65,b[0]);}));
    assert(refuses([](auto& b){b[0].centre[0]=.5f;b.pop_back();}));                // no middle plate
    assert(refuses([](auto& b){b[0].centre[1]+=.05f;}));                           // it is not the edge that cuts
    assert(refuses([](auto& b){b[3].q[3]=NAN;}));
    assert(refuses([](auto& b){b[3].half[1]=0;}));
}

// The R 9800 HD bucket from its pack file: shell plates across the full width and two side walls that stand
// out past the lip. Each profile step is a plate from one point to the next, with its thickness outwards.
static std::vector<Box> Shovel() {
    std::vector<Box> b;
    auto step=[&](float x,float width,float thick,double y0,double z0,double y1,double z1) {
        const double length=std::hypot(y1-y0,z1-z0),s=-(y1-y0)/length,c=(z1-z0)/length;
        b.push_back(Plate(x,float((y0+y1+c*thick)/2),float((z0+z1+s*thick)/2),width/2,thick/2,float(length/2),std::atan2(s,c)/kRad));
    };
    const double shell[][2]{{.25,.05},{1,.5},{1.65,.68},{2.15,.85},{2.6,1.4},{2.75,2.15},{2.3,2.9},{1.25,3.7},{-.65,4.5}};
    for (size_t i=1;i<std::size(shell);++i) step(0,4.9f,.12f,shell[i-1][0],shell[i-1][1],shell[i][0],shell[i][1]);
    const double wall[][4]{{.121,.264,.871,.714},{.933,.741,1.583,.921},{1.57,.917,2.07,1.087},{1.957,1.008,2.407,1.558},
        {2.355,1.449,2.505,2.199},{2.536,2.021,2.086,2.771},{2.148,2.701,1.098,3.501},{1.153,3.47,-.747,4.27}};
    for (float x:{-2.4f,2.4f}) for (const auto& w:wall) step(x,.1f,.5f,w[0],w[1],w[2],w[3]);
    return b;
}
static void BucketLine() {
    namespace row=trial::blade_row;
    const auto good=Shovel();
    {   // F8 dump of 1 January 2027, parked 12 degrees over: body 12 and the edge S&D read from the game.
        const double x=-.1583,y=.7447,z=-.6482,w=.0131;
        const Frame f{{98.188,12.215,144.459},{1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)},
            {2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w)},{2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)}};
        auto e=GameEdge(f,good.data(),good.size(),4.9f);
        assert(std::hypot(e.x-97.093,e.y-6.998,e.z-144.690)<.01);                  // the fixture repeats the game
        assert(!vehicle_geometry::Centred(e,f.origin,f.across));                   // so the limiter never armed
        auto blade=e;
        assert(!row::Resolve(f,good.data(),good.size(),blade));                    // a dozer's rule does not fit
        assert(row::Resolve(f,good.data(),good.size(),e,true) && vehicle_geometry::Centred(e,f.origin,f.across));
        assert(std::abs(std::hypot(e.x-97.093,e.y-6.998,e.z-144.690)-2.4)<.01);
    }
    // At any roll and curl: centred, and level with the lowest line the whole bucket has across its width.
    unsigned side=0;
    for (double roll:{-25.,-12.,-.05,0.,.05,12.,25.}) for (double yaw:{0.,73.}) {
        double last=NAN;
        for (double curl=-180;curl<=180;curl+=.5) {
            const auto f=Pose3(roll,curl,yaw);
            auto e=GameEdge(f,good.data(),good.size(),4.9f);
            side+=!vehicle_geometry::Centred(e,f.origin,f.across);
            const auto raw=e;
            assert(row::Resolve(f,good.data(),good.size(),e,true) && vehicle_geometry::Centred(e,f.origin,f.across));
            double want=1e9;
            for (const auto& b:good) for (int k=0;k<4;++k) {
                auto p=b.Corner(k);p.x=0;
                want=std::min(want,trial::scraper_lip::World(f,p).y);
            }
            assert(std::abs(e.y-want)<1e-6);
            if (roll==0) assert(std::abs(e.y-raw.y)<1e-6);                         // level: the game's own height
            assert(std::isnan(last) || std::abs(e.y-last)<.06);                    // no jump as the low plate changes
            last=e.y;
        }
    }
    assert(side>1000);
    const auto f=Pose3(12,90,30);
    const auto game=GameEdge(f,good.data(),good.size(),4.9f);
    for (int spoil:{0,1,2}) {
        auto bad=game;
        if (spoil==0) bad.y+=.01;
        if (spoil==1) bad.x+=.3;
        if (spoil==2) {bad.dx*=-1;bad.dy*=-1;bad.dz*=-1;}
        const auto kept=bad;
        assert(!row::Resolve(f,good.data(),good.size(),bad,true) && bad.x==kept.x && bad.y==kept.y && bad.z==kept.z);
    }
    auto refuses=[&](auto change) {
        auto b=good;change(b);
        auto e=GameEdge(f,b.data(),b.size(),4.9f);
        return !row::Resolve(f,b.data(),b.size(),e,true);
    };
    assert(!refuses([](auto&){}));
    assert(refuses([](auto& b){b.erase(b.begin()+8,b.begin()+16);}));               // one wall only: no middle to find
    assert(refuses([](auto& b){for (size_t i=8;i<16;++i) b[i].centre[0]=-1.9f;}));
    assert(refuses([](auto& b){b.resize(65,b[0]);}));
    assert(refuses([](auto& b){b[3].half[1]=0;}));
    // Separate teeth with none in the middle, as on the PC7000.
    std::vector<Box> teeth{Plate(0,-.4134f,0,2.6f,.125f,.95f)};
    for (float x:{.42f,1.26f,2.1f}) for (float s:{-1.f,1.f}) teeth.push_back(Plate(s*x,-.5541f,1.8f,.16f,.14f,.42f));
    for (double roll:{-12.,0.,12.}) {
        const auto pose=Pose3(roll,5,0);
        auto e=GameEdge(pose,teeth.data(),teeth.size(),5.2f);
        assert(!vehicle_geometry::Centred(e,pose.origin,pose.across));
        assert(row::Resolve(pose,teeth.data(),teeth.size(),e,true) && vehicle_geometry::Centred(e,pose.origin,pose.across));
    }
}

// The same through the live memory path, with the layout bytes the reader insists on.
static Edge gameEdge;
static bool Accessor(uintptr_t,Edge* e) { *e=gameEdge; return true; }
static const char* machineName="delivered_scraper_627f";
static int NameOf(uintptr_t,char* out,int n) { if (!machineName) return 0; strcpy_s(out,size_t(n),machineName); return 1; }
static void LiveMemory(const MLApi& api) {
    constexpr size_t size=0x2000000;
    auto* image=static_cast<uint8_t*>(VirtualAlloc(nullptr,size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
    assert(image);
    auto put=[&](uint32_t at,const char* hex) {
        for (;*hex;hex+=2,++at) {unsigned v=0;sscanf_s(hex,"%2x",&v);image[at]=uint8_t(v);}
    };
    put(0x1C2DF1,"4c8b89701d0000450fb691f0110000");put(0x1C2E30,"4180b988110000007466");
    put(0x1C2EA0,"4d638184110000");put(0x1C2EC6,"e8d5faffff");put(0x1C2A12,"49c1e2084c0392801d0000");
    put(0x1C2ABD,"c4c17d106260c4410057ffc4c17c5a6a20c4c17c5a5a30c4c17c5a5240");
    put(0x1C2A9A,"4d69c0d00100004c0346204d8b5858498b405049c1e307");put(0x1C2AE0,"c57a106818c57a105014");
    put(0x1C2AFA,"c578104030");
    put(0x1C2DE0,"ff2500000000");
    const auto target=uintptr_t(&Accessor);
    memcpy(image+0x1C2DE6,&target,8);
    const auto accessor=uintptr_t(image)+0x1C2DE0;
    memcpy(image+0x1D1CB60+0x280,&accessor,8);

    std::vector<uint8_t> machine(0x2000),def(0x1200),parts(5*0x1D0),bodies(5*0x100),shapes(12*0x80);
    auto set=[](std::vector<uint8_t>& to,size_t at,const auto& v){memcpy(to.data()+at,&v,sizeof v);};
    set(machine,0,uintptr_t(image)+0x1D1CB60);
    set(machine,0x1D70,uintptr_t(def.data()));set(machine,0x1D80,uintptr_t(bodies.data()));
    set(def,0x20,uintptr_t(parts.data()));set(def,0x1184,int(4));
    set(parts,4*0x1D0+0x50,uintptr_t(shapes.data()));set(parts,4*0x1D0+0x58,size_t(12));
    const auto boxes=Bowl();
    for (int i=0;i<12;++i) set(shapes,i*0x80,boxes[i]);
    const auto f=Pose3(4,2,30);
    auto column=[&](size_t at,Vec v){const float c[]{float(v.x),float(v.y),float(v.z)};set(bodies,4*0x100+at,c);};
    column(0x20,f.across);column(0x30,f.up);column(0x40,f.forward);set(bodies,4*0x100+0x60,f.origin);

    dtg::g_b=&dtg::kStaging;dtg::g_ib=image;dtg::g_ml=&api;
    const auto m=uintptr_t(machine.data());
    gameEdge=GameEdge(f,boxes.data(),12,3.16f);
    Edge e{},raw{};
    Vec lip{};
    assert(trial::scraper_lip::Find(boxes.data(),12,lip));
    const auto want=trial::scraper_lip::World(f,lip);
    assert(trial::Pose(m,&e,&raw) && raw.x==gameEdge.x && std::hypot(e.x-want.x,e.y-want.y,e.z-want.z)<1e-3);
    assert(std::hypot(raw.x-e.x,raw.z-e.z)>1.4 && vehicle_geometry::Check(m,4,e,true) && !vehicle_geometry::Check(m,4,raw,true));
    assert(!vehicle_geometry::Check(m,3,e,true));
    // A shape that no longer matches leaves the game's reading for guidance, and the check keeps tracking off.
    auto changed=boxes[1];changed.half[2]=.3f;set(shapes,0x80,changed);
    assert(trial::Pose(m,&e) && e.x==gameEdge.x && !vehicle_geometry::Check(m,4,e,true));
    set(shapes,0x80,boxes[1]);
    // A heel contact sits on the centreline, so only the lip check can refuse it.
    gameEdge=GameEdge(f,boxes.data(),12,3.16f);
    const auto heel=trial::scraper_lip::World(f,boxes[0].Corner(0));
    auto low=gameEdge;low.x=heel.x;low.y=heel.y;low.z=heel.z;
    assert(vehicle_geometry::Centred(low,f.origin,{float(f.across.x),float(f.across.y),float(f.across.z)}) &&
           !vehicle_geometry::Check(m,4,low,true));
    // The refusal needs neither the machine's name nor its usual width.
    auto wide=low;wide.width=3.162f;
    // The second and later copies on a site are the same scraper.
    for (const char* name:{"delivered_scraper_627f_2","scraper_627f_12"}) {
        machineName=name;
        assert(trial::scraper_lip::Named(m,3.16f));
    }
    for (const char* name:{"scraper_627f_","scraper_627f_x","scraper_627f_1","my_scraper_627f"}) {
        machineName=name;
        assert(!trial::scraper_lip::Named(m,3.16f));
    }
    for (const char* name:{"delivered_scraper_627f","another_scraper",""}) {
        machineName=name;
        assert(!vehicle_geometry::Check(m,4,low,true) && !vehicle_geometry::Check(m,4,wide,true));
        // The right place at another width is refused too, since the lip was reviewed at one width only.
        e.x=want.x;e.y=want.y;e.z=want.z;e.width=3.16f;
        assert(vehicle_geometry::Check(m,4,e,true));
        e.width=3.162f;assert(!vehicle_geometry::Check(m,4,e,true));
    }
    // A running session keeps the lip check it started with. The next reading stops it.
    // Level and pitched back, the middle of the floor's back edge is the lowest point: centred, 3.16 m wide
    // and exactly what the game reports. Only the lip check tells it from the lip.
    auto short_=boxes;short_[2].half[2]=short_[3].half[2]=1;
    for (int i:{2,3}) set(shapes,i*0x80,short_[i]);
    auto back=Pose3(0,-8,30);
    if (GameEdge(back,short_.data(),12,3.16f).y>GameEdge(Pose3(0,8,30),short_.data(),12,3.16f).y) back=Pose3(0,8,30);
    column(0x20,back.across);column(0x30,back.up);column(0x40,back.forward);
    low=GameEdge(back,short_.data(),12,3.16f);
    wide=low;wide.width=3.162f;
    const auto middle=trial::scraper_lip::World(back,lip);
    assert(vehicle_geometry::Check(m,4,low) && !vehicle_geometry::Check(m,4,low,true));
    stake::Feature pad;
    pad.pad=true;
    for (auto [x,z]:{std::pair{-20.,-20.},{20.,-20.},{20.,20.},{-20.,20.}}) pad.pts.push_back({middle.x+x,middle.z+z,middle.y});
    stake::ShapePad(pad);
    auto run=std::make_shared<Run>(Run{1,m,{}});
    set(machine,0xCA4,uint8_t(2));
    run->project=true;run->directPad=std::make_shared<trial::PadSurface>(0,pad);
    for (int fault:{0,1,2}) {
        machineName="delivered_scraper_627f";gameEdge=low;
        auto s=std::make_shared<Session>(run,Driver::Script,GetTickCount64(),Mode::Elevation,3.16f);
        s->edgeBody=4;s->checks={true,true,1,true};
        Demand d;
        assert(contour::Measure(*s,d) && s->stopped==Stop::None);               // corrected onto the lip
        if (fault==0) machineName=nullptr;                                       // the name stops reading
        if (fault==1) gameEdge.width=3.162f;
        if (fault==2) {changed=boxes[1];changed.half[2]=.3f;set(shapes,0x80,changed);}
        assert(!contour::Measure(*s,d) && s->stopped==Stop::Pose);
        machineName="delivered_scraper_627f";gameEdge=low;set(shapes,0x80,boxes[1]);
        assert(!contour::Measure(*s,d) && s->stopped==Stop::Pose);               // and it stays stopped
    }
    machineName="another_scraper";      // other machines are never corrected or refused here
    assert(trial::Pose(m,&e) && e.x==gameEdge.x && vehicle_geometry::Check(m,4,low) && vehicle_geometry::Check(m,4,wide));
    {
        auto s=std::make_shared<Session>(run,Driver::Script,GetTickCount64(),Mode::Elevation,3.16f);
        s->edgeBody=4;
        Demand d;
        assert(contour::Measure(*s,d) && s->stopped==Stop::None);
    }
    // A row of edge boxes on the dozer in use tracks from its middle. Any other machine keeps the raw answer.
    machineName="delivered_dozer";
    const auto blade=Row();
    std::vector<uint8_t> plates(blade.size()*0x80);
    for (size_t i=0;i<blade.size();++i) set(plates,i*0x80,blade[i]);
    set(parts,4*0x1D0+0x50,uintptr_t(plates.data()));set(parts,4*0x1D0+0x58,blade.size());
    column(0x20,f.across);column(0x30,f.up);column(0x40,f.forward);
    gameEdge=GameEdge(f,blade.data(),blade.size(),6.3f);
    assert(trial::Pose(m,&e) && e.x==gameEdge.x && !vehicle_geometry::Check(m,4,e));
    for (auto [who,index]:{std::pair{m+8,4},{m,3},{m,-1}}) {
        trial::blade_row::Use(who,index);
        assert(trial::Pose(m,&e) && e.x==gameEdge.x);
    }
    trial::blade_row::Use(m,4);
    assert(trial::Pose(m,&e,&raw) && raw.x==gameEdge.x && vehicle_geometry::Check(m,4,e));
    assert(std::hypot(raw.x-e.x,raw.z-e.z)>2.9);
    {
        auto s=std::make_shared<Session>(run,Driver::Script,GetTickCount64(),Mode::Full,6.3f);
        s->edgeBody=4;
        Demand d;
        assert(contour::Measure(*s,d) && s->stopped==Stop::None);
        trial::blade_row::Use(0,-1);                                               // leaving the seat ends it
        assert(!contour::Measure(*s,d) && s->stopped==Stop::Pose);
    }
    // A lever-driven bucket on a slope: its limiter session runs only from the corrected middle.
    machineName="delivered_r9800_hd_standard";
    const auto scoop=Shovel();
    std::vector<uint8_t> plates2(scoop.size()*0x80);
    for (size_t i=0;i<scoop.size();++i) set(plates2,i*0x80,scoop[i]);
    set(parts,4*0x1D0+0x50,uintptr_t(plates2.data()));set(parts,4*0x1D0+0x58,scoop.size());
    const auto lean=Pose3(12,95,30,{middle.x,middle.y+5,middle.z});
    column(0x20,lean.across);column(0x30,lean.up);column(0x40,lean.forward);set(bodies,4*0x100+0x60,lean.origin);
    gameEdge=GameEdge(lean,scoop.data(),scoop.size(),4.9f);
    trial::blade_row::Use(m,4);
    assert(trial::Pose(m,&e) && !vehicle_geometry::Check(m,4,e));
    trial::blade_row::Use(m,4,true);
    assert(trial::Pose(m,&e,&raw) && raw.x==gameEdge.x && vehicle_geometry::Check(m,4,e));
    {
        auto s=std::make_shared<Session>(run,Driver::Script,GetTickCount64(),Mode::Limit,4.9f,grade_profile::Boom::Boom,"stick","bucket");
        s->edgeBody=4;
        assert(contour::ReadBucket(*s)==Coverage::Full && s->stopped==Stop::None);
        trial::blade_row::Use(0,-1);
        s->Tick();
        assert(contour::ReadBucket(*s)==Coverage::None && s->stopped==Stop::Pose);
    }
    machineName="delivered_scraper_627f";
    dtg::g_ib=nullptr;dtg::g_ml=nullptr;
    VirtualFree(image,0,MEM_RELEASE);
}

// ---- a float toggle the script leaves to the game
static double floatOn=0;
static bool floatReads=true;
static std::string floatKey;
static bool FloatControl(uintptr_t,std::string_view key,double& value) { floatKey=key;value=floatOn;return floatReads; }
static void WatchedFloat() {
    static uint8_t image[1];
    dtg::g_b=&dtg::kStaging;dtg::g_ib=image;
    std::vector<uint8_t> machine(0x2100),commands(0x100),lua(0x20),global(0x670),context(0x48),input(0x10);
    auto set=[](auto& to,size_t at,const auto& v){memcpy(to.data()+at,&v,sizeof v);};
    const auto m=uintptr_t(machine.data());
    set(machine,0xCA4+dtg::g_machShift,uint8_t(2));
    set(lua,0x18,uintptr_t(global.data()));set(global,0x668,uintptr_t(context.data()));
    set(context,0,uintptr_t(input.data()));set(context,8,uintptr_t(commands.data()));set(context,0x40,uint8_t(2));
    set(input,0,uintptr_t(image)+0x1B6D7B0);set(input,8,m);
    auto run=std::make_shared<Run>(Run{1,m,{}});
    const auto original=contour::releaseControl;
    contour::releaseControl=FloatControl;
    auto keeps=[&](const char* key,double on,bool reads) {
        floatOn=on;floatReads=reads;floatKey.clear();
        auto s=std::make_shared<Session>(run,Driver::Script,GetTickCount64(),Mode::Full,4);
        s->releaseKey=key;
        contour::active.store(s);
        const bool kept=contour::Script(lua.data())==s;
        assert(kept==(s->stopped==Stop::None) && (kept || s->stopped==Stop::Manual));
        assert(floatKey==key);
        floatOn=0;floatReads=true;                          // switching float off again never resumes by itself
        assert(kept || !contour::Script(lua.data()));
        contour::active.store(nullptr);
        return kept;
    };
    assert(keeps("float",0,true) && keeps("free",0,true));
    assert(!keeps("float",1,true) && !keeps("blade_float",1,true) && !keeps("float",0,false));
    assert(keeps("",1,false));                              // scripts that drop grade themselves are not read
    contour::releaseControl=original;
    dtg::g_ib=nullptr;
}

// ---- lowest clearance along the lip
static Run Road(double crown,double halfWidth=6) {
    stake::Feature f;
    f.area=0;f.crown=crown;
    f.pts={{0,0,10},{60,0,10}};
    f.pts[0].id=1;f.pts[1].id=2;
    Run run{1,1,bank::Make(align::Build(f,0,[](const auto&){return 20.;},5),nullptr,20,1,nullptr,{2*halfWidth})};
    run.road.halfWidth=halfWidth;run.tipAllowance=1.25;
    return run;
}
static Edge Across(double z,double y,double roll,float width) {
    Edge e{};
    e.x=30;e.y=y;e.z=z;e.width=width;
    e.dz=float(std::cos(roll));e.dy=float(std::sin(roll));
    return e;
}
static double Brute(const Run& run,const Edge& e) {
    double low=1e9;
    for (int i=0;i<=4000;++i) {
        const double arm=e.width*(i/4000.-.5);
        double y;
        if (trial::Target(run,e.x+arm*e.dx,e.z+arm*e.dz,&y)) low=std::min(low,e.y+arm*e.dy-y);
    }
    return low;
}
static Run Pad(std::vector<stake::P> pts) {
    stake::Feature pad;
    pad.pad=true;pad.pts=std::move(pts);
    stake::ShapePad(pad);
    Run run{1,1,{}};
    run.project=true;run.directPad=std::make_shared<trial::PadSurface>(0,pad);
    return run;
}
static void Clearances() {
    Errors err{};
    constexpr float w=3.846f;
    // A plane falling 6% toward +Z with the bowl rolled the same way but further, then the opposite way.
    const auto plane=Pad({{0,-20,11.2},{60,-20,11.2},{60,20,8.8},{0,20,8.8}});
    for (double roll:{-.10,-.06,0.,.05}) {
        const auto e=Across(2,10,roll,w);
        assert(trial::Sample(plane,e,0,&err));
        const double gap=trial::LipClearance(plane,e,err);
        assert(std::abs(gap-Brute(plane,e))<1e-4 && std::abs(gap-std::min(err.plus,err.minus))<1e-4);
        const double plusY=e.y+w/2*e.dy, minusY=e.y-w/2*e.dy;
        if (roll==0.) assert(plusY==minusY && gap==err.minus);                 // level bowl: the uphill end
    }
    {   // The end nearest the design is the physically higher one. World height alone would pick the other.
        const auto e=Across(2,10,-.03,w);
        assert(trial::Sample(plane,e,0,&err) && e.y-w/2*e.dy>e.y+w/2*e.dy && err.minus<err.plus);
        assert(std::abs(trial::LipClearance(plane,e,err)-err.minus)<1e-5);
    }
    // A crown under the middle, off centre and just inside a tip, level and rolled.
    const auto crowned=Road(4);
    for (double z:{0.,.6,-1.1,1.80}) for (double roll:{0.,.03,-.03}) {
        const auto e=Across(z,10.2,roll,w);
        assert(trial::Sample(crowned,e,0,&err));
        const double gap=trial::LipClearance(crowned,e,err);
        assert(std::abs(gap-Brute(crowned,e))<1e-3);
        if (roll==0.) assert(std::abs(gap-.2)<1e-3 && gap<=contour::Clearance(err)+1e-6);
        if (z==.6 && roll==0.) assert(gap<contour::Clearance(err)-.02);        // centre and both ends miss it
    }
    {   // A fold that is no road crown, seen only between the sampled points.
        const auto ridge=Pad({{0,-10,9},{60,-10,9},{60,.37,10},{60,10,9},{0,10,9},{0,.37,10}});
        const auto e=Across(0,10.1,0,w);
        double y;
        assert(trial::Target(ridge,30,.37,&y) && std::abs(y-10)<.01 && trial::Sample(ridge,e,0,&err));
        assert(std::abs(trial::LipClearance(ridge,e,err)-Brute(ridge,e))<2e-3);
    }
    auto pass=crowned;
    pass.workingOffset=.3;
    const auto e=Across(.6,10.5,0,w);
    assert(trial::Sample(pass,e,0,&err) && std::abs(trial::LipClearance(pass,e,err)-.2)<1e-3);
    // One end on the shoulder allowance still counts. Off the design altogether there is no answer at all.
    const auto narrow=Road(4,2);
    const auto out=Across(.6,10.1,0,w);
    assert(trial::Sample(narrow,out,0,&err) && std::abs(trial::LipClearance(narrow,out,err)-.1)<1e-3);
    assert(!trial::Sample(narrow,Across(3.5,10.1,0,w),0,&err));
}

// ---- the machine step
static int flag;
static double result;
static void Boolean(void*,int v) {flag=v;}
static void Number(void*,double v) {result=v;}
static void* Data(void* L) {return L;}
static Edge edge;
static bool EdgeNow(uintptr_t,Edge* out) {*out=edge;return true;}
static void Steps() {
    std::array<uint8_t,0xD00> vehicle{};
    std::array<uintptr_t,90> table{};
    table[0x268/8]=table[0x280/8]=uintptr_t(&EdgeNow);
    const auto vt=uintptr_t(table.data()), m=uintptr_t(vehicle.data());
    memcpy(vehicle.data(),&vt,sizeof vt);
    vehicle[0xCA4]=2;
    uintptr_t lua[4]{},global[210]{},context[9]{},input[2]{};
    uint8_t commands[240]{};
    lua[3]=uintptr_t(global);global[0x668/8]=uintptr_t(context);
    context[0]=uintptr_t(input);context[1]=uintptr_t(commands);context[8]=2;
    input[0]=uintptr_t(dtg::g_ib)+0x1B6D7B0;input[1]=m;
    engaged=locked=Boolean;error=cross=Number;originalStep=Data;
    std::shared_ptr<Run> run;
    auto on=[&](Run r) {r.machine=m;r.project=true;run=std::make_shared<Run>(std::move(r));};
    on(Road(4));
    const auto idle=vehicle;
    auto arm=[&](Mode mode,grade_profile::Checks checks) {
        vehicle=idle;commands[0xE0]=0;
        auto s=std::make_shared<Session>(run,Driver::Script,GetTickCount64(),mode,edge.width);
        s->checks=checks;
        s->returning.anchor=trial::CentreLocation(*run,edge);s->returning.haveAnchor=true;
        active.store(s);
        return s;
    };
    std::shared_ptr<Session> s;
    auto step=[&](unsigned ticks=1) {
        for (unsigned i=0;i<ticks;++i) {fixtureClock+=8;s->Tick();}
        Engaged(lua,0);
        return flag!=0;
    };
    const grade_profile::Checks scraper{true,true,1}, grader{true,false,5};
    const float w=3.846f;

    // A scraper answers height only, from the lowest clearance, and never claims the tilt or its lock.
    edge=Across(.6,10.1,.03,w);
    s=arm(Mode::Elevation,scraper);
    assert(step());
    Errors err{};
    assert(trial::Sample(*run,edge,0,&err));
    Error(lua,7);assert(std::abs(result+trial::LipClearance(*run,edge,err))<1e-6 && result<0);
    Cross(lua,7);assert(result==7);
    Locked(lua,0);assert(!flag);
    // Closing on that answer leaves nothing below the crowned design and something touching it.
    for (int i=0;i<60;++i) {assert(step());Error(lua,7);edge.y+=.5*result;}
    assert(trial::Sample(*run,edge,0,&err) && std::abs(trial::LipClearance(*run,edge,err))<1e-4 && err.centre>.005);
    // An ordinary height blade still follows its centre.
    s=arm(Mode::Elevation,{});
    edge.y+=.02;
    assert(step());Error(lua,7);assert(trial::Sample(*run,edge,0,&err));
    assert(std::abs(result-(trial::CrownRaise(*run,edge,err)-err.centre))<1e-6);
    // A grader answers both.
    edge=Across(3,9.95,.02,w);
    s=arm(Mode::Full,grader);
    assert(step());
    Error(lua,7);assert(result!=7);Cross(lua,7);assert(result!=7);Locked(lua,0);assert(flag);

    // Hand levers, float and a cancelled grade reach S&D through the script's own let_go.
    Release(lua);assert(s->stopped==Stop::Manual && !step());Error(lua,7);assert(result==7);
    s=arm(Mode::Elevation,scraper);assert(step());Release(lua);assert(s->stopped==Stop::Manual && !step());
    s=arm(Mode::Elevation,scraper);assert(step());commands[0xE0]=1;assert(!step() && s->stopped==Stop::Manual);
    s=arm(Mode::Full,grader);assert(step());vehicle[0x5BC]=1;assert(!step() && s->stopped==Stop::Native && vehicle[0x5BC]==1);
    s=arm(Mode::Full,grader);assert(step());vehicle[0xCA4]=1;assert(!step() && s->stopped==Stop::Seat);
    s=arm(Mode::Full,grader);assert(step());edge.width+=.1f;assert(!step() && s->stopped==Stop::Pose);edge.width=w;

    // Letting go for one tick is enough, also while waiting off the road, and nothing S&D said lingers.
    for (auto [mode,checks]:{std::pair{Mode::Elevation,scraper},std::pair{Mode::Full,grader}}) {
        edge=Across(3,9.93,-.02,w);
        s=arm(mode,checks);
        assert(step());Error(lua,7);assert(result!=7);
        const auto near_=edge;
        edge.z+=9;
        assert(!step() && s->coverageDeadlineMs);
        Error(lua,7);assert(result==7);Cross(lua,7);assert(result==7);
        Release(lua);
        assert(s->stopped==Stop::Manual);
        edge=near_;
        for (int i=0;i<60;++i) {
            assert(!step());
            Error(lua,7);assert(result==7);Cross(lua,7);assert(result==7);
        }
    }

    // Every reviewed machine, on a plane falling each way and on a crown, starting rolled the wrong way.
    const auto cross=[](double fall) {return Pad({{0,-20,10-20*fall},{60,-20,10-20*fall},{60,20,10+20*fall},{0,20,10+20*fall}});};
    for (const auto& g:vehicle_presets::grades) for (int shape:{-1,0,1}) {
        on(shape?cross(.05*shape):Road(4,12));
        double roll=-.03*(shape?shape:1);
        double height=10.08;
        auto place=[&] {edge=Across(.2,height,roll,g.width);};
        place();
        s=arm(g.mode,g.checks);
        for (int i=0;i<200;++i) {
            assert(step(g.checks.stepGap));
            Error(lua,7);assert(result!=7);
            const double lift=result;
            Cross(lua,7);assert((result!=7)==(g.mode==Mode::Full));
            Locked(lua,0);assert(bool(flag)==(g.mode==Mode::Full));
            height+=.3*lift;
            if (g.mode==Mode::Full) roll+=.3*result/g.width;
            place();
        }
        assert(trial::Sample(*run,edge,0,&err) && s->stopped==Stop::None);
        const double low=Brute(*run,edge);
        assert(std::abs(low)<2e-3);                                             // touching, never below
        if (g.mode==Mode::Full) assert(std::abs(err.plus-err.minus)<2e-3);     // and lying along the design
        else assert(roll==-.03*(shape?shape:1));
    }
    on(Road(4));

    // Starting high works like a dozer: the blade is driven down at once.
    edge=Across(3,10.6,.1,w);
    s=arm(Mode::Full,grader);
    assert(step());Error(lua,7);assert(result<-.4);
    // Leaving the road and coming back high: it waits for steady coverage, then resumes from any height,
    // even when the script runs only every fourth tick.
    for (auto [mode,checks,gap]:{std::tuple{Mode::Elevation,scraper,1u},std::tuple{Mode::Full,grader,4u}}) {
        edge=Across(3,9.93,-.02,w);
        s=arm(mode,checks);
        assert(step(gap));
        const auto was=edge;
        edge.z+=9;
        assert(!step(gap) && s->coverageDeadlineMs && s->stopped==Stop::None);
        edge=was;edge.y+=.4;
        unsigned taken=0;
        while (!step(gap)) assert(++taken<20);
        assert(taken+1==kReturnTicks && s->recovered==1);
        Error(lua,7);assert(result<-.2);
    }
    {   // A machine without that allowance keeps the old rule: every tick, or the count starts again.
        edge=Across(3,9.93,-.02,w);
        s=arm(Mode::Full,{});
        assert(step());
        const auto was=edge;
        edge.z+=9;assert(!step());edge=was;
        for (unsigned i=0;i<30;++i) assert(!step(2));
        for (unsigned i=2;i<kReturnTicks;++i) assert(!step());               // the last of those counts as the first
        assert(step());
    }

    // Asked to move and getting nowhere: on its stop, in hard soil or lifting the machine. It keeps
    // tracking so the machine can work down, and the slip says so only for a blade that stays high.
    for (double off:{.3,-.3}) for (auto [mode,checks]:{std::pair{Mode::Elevation,scraper},std::pair{Mode::Full,grader}}) {
        edge=Across(3,10-.12+off,-.04,w);
        s=arm(mode,checks);
        for (unsigned i=0;i<400;++i) {assert(step());Error(lua,7);assert(result!=7);}
        assert(s->stopped==Stop::None && s->loweringStalled==(off>0));
        edge.y-=off;assert(step() && !s->loweringStalled);
    }
    {   // A parked grader stops pressing on ground that will not give, lifts a little and waits to be driven.
        edge=Across(3,10.1,-.04,w);
        s=arm(Mode::Full,grader);
        s->easesDown=true;
        unsigned pressed=0;
        for (;;++pressed) {assert(step());Error(lua,7);if (result>0) break;assert(result<0 && pressed<200);}
        assert(pressed>=Ease::kStillTicks-1 && s->eased==1);
        Cross(lua,7);assert(result==0);
        for (int i=0;i<10;++i) {assert(step());Error(lua,7);assert(result>0);}      // the frame settles first
        edge.y+=.03;assert(step());Error(lua,7);assert(result==0);                 // then the edge comes free
        for (int i=0;i<600;++i) {assert(step());Error(lua,7);assert(result==0);Cross(lua,7);assert(result==0);}
        assert(s->eased==1 && s->stopped==Stop::None);
        edge.x+=.3;assert(step());Error(lua,7);assert(result<0);Cross(lua,7);assert(result!=0); // driving resumes the cut
        for (int i=0;i<600;++i) {edge.x+=.01;assert(step());Error(lua,7);assert(result<0);}      // and keeps it
        for (int i=0;i<100;++i) {assert(step());Error(lua,7);}
        assert(s->easing!=Ease::Phase::Cut);
        Release(lua);assert(s->stopped==Stop::Manual);
        edge=Across(3,10.6,-.04,w);                 // a blade still coming down is left alone
        s=arm(Mode::Full,grader);s->easesDown=true;
        for (int i=0;i<250;++i) {assert(step());Error(lua,7);assert(result<0);edge.y-=.001;}
        edge=Across(3,10.1,-.04,w);                 // dozers never opt in
        s=arm(Mode::Full,{});
        for (int i=0;i<600;++i) {assert(step());Error(lua,7);assert(result<0);}
        assert(!s->eased);
    }
    {   // A scraper on a crossfall is on grade when its low side is.
        on(cross(.09));
        edge=Across(.2,10,0,3.16f);
        s=arm(Mode::Elevation,scraper);
        for (int i=0;i<100;++i) {assert(step());Error(lua,7);edge.y+=.5*result;}
        const auto r=s->bladeWarning.latest.load();
        assert(!r.since && !r.Alert(fixtureClock) && std::abs(r.FarSide()-.09*3.16)<.01);
        edge.y+=.3;
        for (int i=0;i<100;++i) {assert(step());Error(lua,7);}
        const auto high=s->bladeWarning.latest.load();
        assert(high.Alert(fixtureClock) && !high.tip && std::abs(high.error-.3)<.01);
        edge.y-=.6;
        for (int i=0;i<100;++i) {assert(step());Error(lua,7);}
        assert(s->bladeWarning.latest.load().Alert(fixtureClock) && s->bladeWarning.latest.load().error<0);
        on(Road(4));
    }
    edge=Across(3,10,-.04,w);                       // slow but moving is fine
    s=arm(Mode::Elevation,scraper);
    for (int i=0;i<400;++i) {assert(step() && !s->loweringStalled);Error(lua,7);edge.y+=std::clamp(result,-.0001,.0001);}
    edge=Across(3,9.88,-.04,w);                     // so is a small steady error
    s=arm(Mode::Elevation,scraper);
    edge.y+=.03;
    for (int i=0;i<400;++i) {assert(step());Error(lua,7);}
    Clear();
    assert(!step() && s->stopped==Stop::Seat);
}
static void Guards() {
    Blocked b;
    for (uint64_t t=0;t<1000;++t) assert(!b.Update(t,.5,0));
    for (uint64_t t=0;t<1000;++t) assert(!b.Update(t,t%100<50?.2:-.2,.05)); // changing direction is movement
}

// ---- shared sticks and uncertain stops
static void SharedSticks() {
    using namespace inspector;
    Model m;
    auto add=[&](const char* name,const char* stick,const char* pad="") {
        Control c{name,name,"axis"};
        if (*stick) c.bindings["stick"]=stick;
        if (*pad) c.bindings["pad"]=pad;
        m.controls.push_back(c);
    };
    add("pedal","[\"left hat up / left hat down\", \"pedals x / pedals y\"]","\"RT / LT\"");
    add("front_steer","\"-left x\"","\"-LS x\"");
    add("blade_height","","\"LB + RS y\"");
    add("blade_left","\"left y\"");add("blade_right","\"right y\"");
    const auto& g=vehicle_presets::grades[0];
    auto shared=[&](string_view text){return SharedInput(m,Overrides(text,"cat24m",true),g.drive,g.release);};
    assert(!shared(""));                                                     // the pack's own defaults are apart
    auto s=shared("[mod.cat24m.pedal]\nstick = '-left y'\nstick_alt = 'pedals x / pedals y'\n");
    assert(s && s->drive=="pedal" && s->release=="blade_left" && s->input=="left y");
    s=shared("[mod.cat24m.pedal]\nstick_alt = 'Right Y'\n");
    assert(s && s->release=="blade_right");
    assert(!shared("[mod.cat24m.pedal]\nstick = '-left y'\n[mod.cat24m.blade_left]\nstick = ''\n"));     // unbound
    assert(!shared("[mod.cat24m.pedal]\nstick = '-left y'\n[mod.cat24m.blade_left]\nstick = 'left z'\n")); // moved away
    assert(!shared("[mod.cat24m_centennial.pedal]\nstick = '-left y'\n"));    // another machine's section
    assert(!shared("[mod.cat24m.pedal]\nstick = 'left yaw'\n"));
    assert(!shared("[mod.cat24m.pedal]\npad = 'RS y'\n"));                    // LB + RS y needs LB held
    assert(!shared("[mod.cat24m.pedal]\nkey = 'left y'\n"));                  // a key is not the stick
}
static void Stops() {
    calibration::Axis a{"lift","Blade lift"};
    a.Set(0,2,false);a.Set(1,-6,false);a.Set(2,12,false);
    assert(a.Valid());
    for (unsigned clear=0;clear<8;++clear) assert(calibration::ConfirmedTravel(a,clear)==((clear&6)==6));
    a.low=-20;a.high=12;                                                      // soil stopped it short
    assert(!calibration::ConfirmedTravel(a,6));
    a.low=-6;
    assert(calibration::ConfirmedTravel(a,0));                                // declared ends reached
    a.Clear();
    assert(!calibration::ConfirmedTravel(a,6));
}

// The end of a calibration move, from the stop until its reading.
static void SweepEnds() {
    using vehicle_geometry::ClearOfGround;
    using vehicle_geometry::Endpoint;
    double soil=9.94,ridge=0,at=.5,half=.05;
    bool missing=false;
    auto ground=[&](float,float z,float* y) {
        *y=float(soil+(std::abs(z-at)<half?ridge:0));
        return !(missing && std::abs(z-at)<half);
    };
    const auto e=Across(0,10,0,4);
    auto clear=[&](const Edge& edge) {return ClearOfGround(edge,ground);};
    assert(clear(e));
    soil=9.96;assert(!clear(e));soil=9.5;
    // Anything 10 cm wide is found wherever it sits. The old probes stood a metre apart.
    ridge=.48;
    for (at=-1.98;at<2;at+=.03) assert(!clear(e));
    at=3;assert(clear(e));
    ridge=0;missing=true;at=.5;assert(!clear(e));missing=false;
    assert(clear(Across(0,10,.2,4)) && !clear(Across(0,10,.3,4)));               // a low end counts
    auto bad=e;bad.dz=NAN;assert(!clear(bad));
    auto end=[&](auto change) {
        Endpoint p;
        p.Begin(e,true);p.Watch(e,true);
        assert(p.proven);
        auto now=e;
        const bool ok=change(now);
        p.Watch(now,ok);
        const bool kept=p.proven;
        p.Watch(e,true);
        assert(p.proven==kept);                                                   // never proven again later
        return kept;
    };
    assert(end([](Edge& x){x.y-=.008;return true;}));
    assert(!end([](Edge& x){x.y-=.06;return true;}));                             // settled, even if still clear
    assert(!end([](Edge&){return false;}));                                       // soil came to it
    assert(!end([](Edge& x){x.dy=.01f;return true;}));                            // one end dropped 2 cm
    assert(!end([](Edge& x){x.x=NAN;return true;}));
    Endpoint p;
    p.Begin(e,false);p.Watch(e,true);assert(!p.proven);
}

// ---- installed files
static string LoadFile(const string& path) {
    std::ifstream in(path,std::ios::binary);
    return string(std::istreambuf_iterator<char>(in),{});
}
static std::vector<Box> Shapes(string_view text,string_view body) {
    std::vector<Box> out;
    bool here=false;
    while (!text.empty()) {
        const auto line=calibration::Line(text);
        if (line=="[[body]]") here=false;
        else if (line.starts_with("name =")) here=calibration::Literal(calibration::Field(line,"name"))==body;
        if (!here || !line.starts_with("{ box")) continue;
        auto numbers=[&](string_view key,double (&v)[3]) {
            const auto at=line.find(string(key)+" = [");
            return at!=line.npos && sscanf_s(string(line.substr(at+key.size()+4)).c_str(),"%lf,%lf,%lf",v,v+1,v+2)==3;
        };
        double half[3],at[3],rot[3]{};
        assert(numbers("box",half) && numbers("at",at));
        numbers("rot_deg",rot);
        assert(!rot[1] && !rot[2]);
        out.push_back(Plate(float(at[0]),float(at[1]),float(at[2]),float(half[0]),float(half[1]),float(half[2]),rot[0]));
    }
    return out;
}
static int Installed(const string& root) {
    const std::vector<string> dirs{root+"/3857045197",root+"/3856439828",root+"/3855889043",root+"/3860672674"};
    const auto found=vehicle_catalog::Scan("d92831bb5c11",dirs,LoadFile);
    unsigned matched=0;
    std::set<string_view> machines,present; // a machine can have several reviewed revisions, one installed
    for (const auto& g:vehicle_presets::grades) {
        machines.insert(g.id);
        const auto draft=found.Match(string(g.id),string(g.revision));
        if (!draft) {printf("NOT INSTALLED at the reviewed revision: %.*s\n",int(g.id.size()),g.id.data());continue;}
        auto m=draft->model;
        m.attachment="none";
        printf("%-18s edge body %d, generic answer %s (%s)\n",m.id.c_str(),
            m.bodies.contains(string(g.body))?m.bodies.at(string(g.body)):-1,
            grade_profile::Label(draft->capability.mode),draft->capability.reason);
        const auto r=vehicle_presets::MatchGrade(m,g.width);
        if (!r.grade) {printf("  refused: %s\n  linkage %s\n",r.refusal,vehicle_presets::Linkage(m,string(g.body)).c_str());return 1;}
        if (draft->capability.mode!=Mode::Guidance || r.grade!=&g) return 1;
        const auto text=[&](string_view names) {
            for (string_view rest=names;!rest.empty();) {
                const auto cut=rest.find(' ');
                const auto name=rest.substr(0,cut);
                if (std::none_of(m.controls.begin(),m.controls.end(),[&](const auto& c){return c.name==name;})) return false;
                if (cut==rest.npos) break;
                rest.remove_prefix(cut+1);
            }
            return true;
        };
        if (!text(g.drive) || !text(g.release)) {puts("  a listed control is missing");return 1;}
        if (inspector::SharedInput(m,{},g.drive,g.release)) {puts("  default bindings overlap");return 1;}
        ++matched;
        present.insert(g.id);
    }
    for (const auto& [id,d]:found.items) if (id=="gh_140h_dozer") {
        auto m=d->model;m.attachment="none";
        assert(!vehicle_presets::MatchGrade(m,3.658f).grade);
    }
    unsigned dozers=0;
    const std::vector<string> dozerDirs{root+"/3855290306",root+"/3855705419"};
    const auto tracked=vehicle_catalog::Scan("8bc760ee0dcf",dozerDirs,LoadFile);
    for (const auto& [id,d]:tracked.items) {
        auto m=d->model;m.attachment="none";
        const auto p=grade_profile::Resolve(id,dozerDirs,LoadFile);
        if (p.mode!=grade_profile::Mode::Full || vehicle_presets::WorkInProgress(m,p.mode) ||
            !blade_warning::DeclaredRig(m).Valid()) {printf("  %s is not a supported dozer\n",id.c_str());return 1;}
        ++dozers;
    }
    printf("PASS %u installed dozers have lift, tilt and readable stops\n",dozers);
    const auto bowl=Shapes(LoadFile(dirs[2]+"/scraper_627f.toml"),"bowl");
    printf("627F bowl shapes %zu, readings that were not the lip %u of 105\n",bowl.size(),LipCases(bowl.data(),bowl.size()));
    printf("PASS %u installed machines match the reviewed files, no files written\n",matched);
    return present==machines?0:1;
}
int main(int argc,char** argv) {
    if (argc==3 && string_view(argv[1])=="--installed") return Installed(argv[2]);
    MLApi api{};
    api.MachineName=NameOf;
    Matching();
    Lip();
    RowLine();
    BucketLine();
    LiveMemory(api);
    WatchedFloat();
    Clearances();
    Guards();
    Steps();
    SharedSticks();
    Stops();
    SweepEnds();
    puts("PASS reviewed graders and scrapers: exact files, 627F lip, segmented dozer blades, lowest clearance, start and return from any height, "
         "release, stalled blade kept, shared sticks and uncertain stops (simulated)");
}
