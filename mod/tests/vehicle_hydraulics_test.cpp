#define NOMINMAX
#include "../src/contour_control.h"
#include "../src/vehicle_presets.h"
#include <cassert>
#include <iostream>

using namespace calibration;
using namespace vehicle_response;

static void Presets() {
    const string manifest="[[item]]\nid=\"hoe\"\nfile=\"hoe.toml\"\n";
    const string def="[scripts]\nstep=\"step.luau\"\n[[grade_hold]]\nname=\"hold\"\n"
                     "edge={body=\"bucket\",across=[1,0,0],width=3}\n";
    string script,found;
    auto read=[&](const string& path){return path=="d/mod.toml"?manifest:path=="d/hoe.toml"?def:script;};
    assert(vehicle_presets::Resolve({"d"},"hoe",found,read)=="missing");
    script="function step(dt)\nram:ask(machine.lever(\"hoist\"))\nend";
    const auto rev=vehicle_presets::Resolve({"d"},"hoe",found,read);
    assert(!rev.empty() && rev!="missing" && grade_profile::Resolve("hoe",{"d"},read).leverOnly);
    script+="\nlocal h=machine.grade(\"hold\")";
    assert(!grade_profile::Resolve("hoe",{"d"},read).leverOnly);
    assert(vehicle_presets::Resolve({"d"},"hoe",found,read)!=rev);
    script="-- function step(dt) ram:ask(machine.lever(\"hoist\"))";
    assert(!grade_profile::Resolve("hoe",{"d"},read).leverOnly);
    for (const auto* revision:{"11-1034978788951196449","21-5994956421737838004"}) {
        Model m;
        m.id="jk_k11_giant";m.revision=revision;m.attachment="none";m.build="8bc760ee0dcf";
        m.fixedBlade=true;m.fixedWidth=7.4f;
        const auto* preset=vehicle_presets::Find(m,m.fixedWidth);
        assert(preset && preset->kind==vehicle_presets::Kind::LiftTiltOnly);
        assert(!vehicle_presets::ManualOnly(m,Role::Lift) && !vehicle_presets::ManualOnly(m,Role::Tilt));
        assert(vehicle_presets::ManualOnly(m,Role::Angle) && vehicle_presets::ManualOnly(m,Role::Pitch));
        m.fixedWidth=7.42f;
        assert(!vehicle_presets::ManualOnly(m,Role::Angle) && !vehicle_presets::ManualOnly(m,Role::Pitch));
    }
    for (const auto& p:vehicle_presets::catalog) {
        Model m;
        m.id=p.id;m.revision=p.revision;m.attachment=p.tool;m.build="8bc760ee0dcf";
        m.pinned=p.kind==vehicle_presets::Kind::Coupler;
        const auto record=vehicle_presets::Registration(m,p.width);
        assert(!record.empty() && vehicle_registration::Restore(m,p.width,record));
        assert(!vehicle_registration::Measured(m));
        if (p.id=="jk_k11_giant" || p.id=="jk_k8") {
            m.fixedBlade=true;m.fixedWidth=p.width;
            assert(!vehicle_presets::ManualOnly(m,Role::Lift));
            assert(!vehicle_presets::ManualOnly(m,Role::Tilt));
            for (auto role:{Role::Angle,Role::Pitch})
                assert(vehicle_presets::ManualOnly(m,role));
        }
        assert(!vehicle_presets::Find(m,p.width+.02f));
        m.attachment+="other";
        assert(!vehicle_presets::ManualOnly(m,Role::Angle));
        assert(!vehicle_presets::Find(m,p.width));
        m.attachment=p.tool;m.revision+="2";
        assert(!vehicle_presets::ManualOnly(m,Role::Pitch));
        assert(!vehicle_presets::Find(m,p.width));
        m.revision=p.revision;m.build="other";
        assert(!vehicle_presets::Find(m,p.width));
    }
}
// Revisions read from the PC900LC-11 v114 and K8 v32 packs. The rock tool lost
// its cutting edge in v114, so neither its old width nor preset carries over.
static void Updated() {
    auto find=[](string id,string revision,string tool,float width) {
        Model m;
        m.id=id;m.revision=revision;m.attachment=tool;m.build="8bc760ee0dcf";m.pinned=tool!="none";
        return vehicle_presets::Find(m,width);
    };
    using vehicle_presets::Kind;
    const string quick="114-7542211026249265004";
    auto k8=find("jk_k8","32-14978955479029329050","none",5.5f);
    assert(k8 && k8->kind==Kind::LiftTiltOnly);
    auto dig=find("pc900lc11_test_quick",quick,"pc900lc11_test_dig@114-14236396730729258166",2.15f);
    assert(dig && dig->kind==Kind::Coupler);
    auto grade=find("pc900lc11_test_quick",quick,"pc900lc11_test_grade@114-14115259273887382844",3.2f);
    assert(grade && grade->kind==Kind::Coupler);
    assert(!find("pc900lc11_test_quick",quick,"pc900lc11_test_rock@114-13276289962353220339",1.96f));
    // Chassis and tool must come from the same pack version.
    assert(!find("pc900lc11_test_quick",quick,"pc900lc11_test_dig@81-16049708280087456588",2.15f));
    assert(!find("pc900lc11_test_quick","81-3202158293012301224","pc900lc11_test_dig@114-14236396730729258166",2.15f));
}
static void Mapping() {
    Model m;
    m.id="test";m.build="game";m.revision="3";m.attachment="none";
    Definition(m,R"(
[scripts]
step="step.luau"
[[body]]
name="boom"
[[body]]
name="bucket"
[[joint]]
name="raise"
child="boom"
kind="hinge"
min_deg=-30
max_deg=45
[[control]]
name="hoist"
kind="axis"
ends=["Raise","Lower"]
[[ram]]
joint="raise"
ask="hoist.value"
[[grade_hold]]
name="hold"
edge={body="bucket",across=[1,0,0],width=3}
)");
    assert(vehicle_presets::CuttingBody(m)==1);
    auto a=vehicle_presets::BoomAxis(m,3);
    assert(a && ReversedLever(*a) && m.leverForJoint.at(a->key)=="hoist");
    assert(!vehicle_presets::BoomAxis(m,4));
    m.pinned=true;
    assert(!vehicle_presets::BoomAxis(m,3) && Implement(m,*a)==Role::None);
    m.pinned=false;
    m.leverForJoint["raise"]=m.controls[0].name="steer";
    assert(!vehicle_presets::BoomAxis(m,3));
    m.leverForJoint["raise"]=m.controls[0].name="boom";
    m.axes.push_back(m.axes[0]);m.axes.back().key="other";
    m.joints["other"]=m.joints["raise"];
    m.controls.push_back(m.controls[0]);m.controls.back().name=m.leverForJoint["other"]="lift";
    assert(!vehicle_presets::BoomAxis(m,3));
}
static void Geometry() {
    trial::Edge e{12,5,-8,0,.8f,.6f,0,0,4};
    auto p=vehicle_geometry::Points(e);
    assert(std::abs(p.minus.y-3.8)<1e-6 && std::abs(p.plus.y-6.2)<1e-6 && p.centre.y==5);
    assert(vehicle_geometry::Centred(e,{12.6,4.2,-8},{.8,.6,0}));
    assert(!vehicle_geometry::Centred(e,{12.6,4.2,-8},{1,0,0}));
    e.x+=1;
    assert(!vehicle_geometry::Centred(e,{12.6,4.2,-8},{.8,.6,0}));
}
static void Timing() {
    Test test;
    test.Begin(0,5);
    double y=5,v=0;
    // Simulated lever ramp and coast, 50 frames/s.
    for (unsigned t=20;t<=5000 && test.phase!=Test::Done;t+=20) {
        v+=std::clamp(test.Direction()*.36-v,-.06,.06);
        y+=v*.02;
        test.Sample(t,y);
    }
    assert(test.phase==Test::Done && test.result.Valid());
    assert(test.result.up.delay>0 && test.result.down.coast>0);
    for (double initial:{.14,-.22}) {
        Controller control{test.result};
        double gap=initial;
        v=0;
        for (unsigned t=20;t<=4000;t+=20) {
            auto output=control.Demand(t,gap);
            assert(!control.fault && std::abs(output)<=testInput && gap*output<=0);
            v+=std::clamp(output*.36/testInput-v,-.06,.06);
            gap+=v*.02;
        }
        assert(std::abs(gap)<.007);
    }
    Controller high{test.result};
    assert(!high.Demand(100,.16) && high.fault);
    for (unsigned interval:{5u,20u,50u}) {
        Controller stuck{test.result};
        for (unsigned t=interval;t<1300;t+=interval) stuck.Demand(t,.10+(t/interval%2)*.0002);
        assert(stuck.fault);
    }
    Controller wrongWay{test.result};
    for (unsigned i=1;i<12;i++) wrongWay.Demand(i*20,.09+i*.004);
    assert(wrongWay.fault);
    Controller late{test.result};
    assert(late.Demand(10,.1)<0 && !late.Demand(300,.1) && late.fault);
    for (double movement:{0.,-.01,.5}) {
        test.Begin(0,0);
        for (unsigned t=20;t<=1100;t+=20) test.Sample(t,t>=500?movement:0);
        assert(test.phase==Test::Failed);
    }
    test.Begin(0,0);test.Sample(500,0);assert(test.phase==Test::Failed);
}
static void Dispatch() {
    dtg::g_b = &dtg::kPublic;
    using namespace contour;
    std::vector<uint8_t> site(0x11c00),machine(0x1100),tool(0x1100);
    machine[0xca4]=2;
    auto run=std::make_shared<trial::Run>();
    run->site=uintptr_t(site.data());run->machine=uintptr_t(machine.data());run->project=true;
    Session s(run,Driver::Script,1,Mode::Elevation,4,Boom::Boom);
    s.directKey="hoist";s.directSign=-1;
    s.bucket=Bucket::Tracking;s.updates=1;s.lastLiftTick=1;s.measuredTick=1;s.direct.output=.09;
    assert(DirectLever(s,"stick",0)==0 && DirectLever(s,"hoist",0)==-.09);
    assert(DirectLever(s,"hoist",.8)==.8 && s.stopped==Stop::Manual);
    assert(DirectLever(s,"hoist",0)==0);
    Session pinned(run,Driver::Script,1,Mode::Elevation,2,Boom::Lift,"reach","tilt",uintptr_t(tool.data()));
    uintptr_t ptr=uintptr_t(tool.data()),list=uintptr_t(&ptr);
    memcpy(site.data()+0x11be8,&list,sizeof list);
    site[0x11bf0]=1;
    memcpy(tool.data()+0x1050,&run->machine,sizeof run->machine);
    assert(Available(pinned));
    site[0x11bf0]=0;
    assert(!Available(pinned) && pinned.stopped==Stop::Pose);

    // Model the live script call rather than calling DirectLever directly.
    uintptr_t lua[4]{},global[210]{},context[9]{},input[2]{};
    uint8_t commands[240]{};
    lua[3]=uintptr_t(global);global[0x668/8]=uintptr_t(context);
    context[0]=uintptr_t(input);context[1]=uintptr_t(commands);context[8]=2;
    input[0]=uintptr_t(dtg::g_ib)+0x1D4BF98;input[1]=run->machine;
    static double returned;
    argument=[](void*,int,size_t* len)->const char*{*len=5;return "hoist";};
    lever=[](void*,double v){returned=v;};
    auto pulse=std::make_shared<Probe>(run->site,run->machine,Driver::Script,"hoist",GetTickCount64());
    pulse->fixedTool=true;pulse->strength=testInput;pulse->direction=-1;probe.store(pulse);
    Lever(lua,0);assert(returned==-testInput);
    site[0x11bf0]=1;
    Lever(lua,0);assert(returned==0 && pulse->cancelled);
    StopProbe();site[0x11bf0]=0;
    auto live=std::make_shared<Session>(run,Driver::Script,1,Mode::Elevation,4.f,Boom::Boom);
    live->directKey="hoist";live->directSign=-1;live->direct.output=.08;
    live->bucket=Bucket::Tracking;live->updates=1;live->lastLiftTick=1;live->measuredTick=1;
    active.store(live);
    Lever(lua,0);assert(returned==-.08 && !Script(lua));
    commands[0xe0]=1;Lever(lua,0);
    assert(returned==0 && live->stopped==Stop::Manual);
    Clear();
}
// Optional read-only check against unpacked Workshop folders provided on
// the command line. Ordinary test runs use synthetic definitions only.
static void Fleet(const std::vector<string>& dirs) {
    auto read=[](const string& path) {
        std::ifstream f(path,std::ios::binary);
        std::ostringstream out;out<<f.rdbuf();return out.str();
    };
    std::map<string,bool> matched;
    for (const auto& p:vehicle_presets::catalog) {
        Model m;
        string def;
        m.build=dtg::kPublic.id;m.id=p.id;
        m.revision=vehicle_presets::Resolve(dirs,m.id,def,read);
        // Only one revision can be installed, and a newer pack may drop an item.
        if (m.revision.empty()) {std::cout<<"SKIP "<<m.id<<" not installed\n";continue;}
        matched[m.id]|=m.revision==p.revision;
        if (m.revision!=p.revision) continue;
        Definition(m,def);
        m.attachment="none";
        float width=m.fixedWidth;
        if (m.pinned) {
            const string id(p.tool.substr(0,p.tool.find('@')));
            m.attachment=id+"@"+vehicle_presets::Resolve(dirs,id,def,read);
            auto pos=def.find("half_width = ");
            if (pos==def.npos) {std::cout<<"SKIP "<<id<<" has no cutting edge\n";continue;}
            string_view tail=string_view(def).substr(pos+13);
            width=float(2*Number(Line(tail)).value());
        }
        const auto* installed=vehicle_presets::Find(m,width);
        assert(installed && installed->id==p.id && installed->tool==p.tool);
        // One installed revision is checked for each vehicle and tool combination.
        if (installed!=&p) continue;
        if (m.pinned) {m.verifiedMount=true;m.fixedWidth=width;}
        unsigned count=0;
        for (auto& a:m.axes) if (UniqueRole(m,a)!=Role::None) ++count;
        assert(count==(m.fixedBlade?4:3));
        const auto profile=grade_profile::Resolve(m.id,dirs,read);
        auto mode=profile.mode;
        if (p.kind==vehicle_presets::Kind::LeverBucket)
            assert(vehicle_presets::BoomAxis(m,width) && profile.leverOnly && mode==grade_profile::Mode::Guidance);
        if (p.kind==vehicle_presets::Kind::Standard) assert(mode!=grade_profile::Mode::Guidance);
        if (p.kind==vehicle_presets::Kind::LiftTiltOnly) {
            assert(mode==grade_profile::Mode::Full);
            unsigned automatic=0;
            for (const auto& a:m.axes) {
                const auto role=UniqueRole(m,a);
                if (role!=Role::None && !vehicle_presets::ManualOnly(m,role)) ++automatic;
            }
            assert(automatic==2);
        }
        std::cout<<m.id<<" "<<m.attachment<<" "<<width<<" m "<<count<<" axes\n";
    }
    for (const auto& [id,known]:matched) {
        if (!known) std::cerr<<id<<" has no preset for the installed revision\n";
        assert(known);
    }
}
int main(int argc,char** argv) {
    Presets();Updated();Mapping();Geometry();Timing();Dispatch();
    if (argc>1) Fleet(std::vector<string>(argv+1,argv+argc));
    std::cout<<"PASS presets, mapping, geometry, response, height control, manual release and mount loss\n";
}
