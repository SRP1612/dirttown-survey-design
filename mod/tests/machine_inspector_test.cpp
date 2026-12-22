#define NOMINMAX
#include "../src/machine_inspector.h"
#include <cassert>
#include <iostream>
using namespace inspector;

int main(int argc,char** argv) {
    Model m;
    m.id="loader"; m.build="fixture"; m.revision="test";
    Definition(m,R"(
[[joint]]
name="lift"
kind="hinge"
min_deg=-10
max_deg=80
[[joint]]
name="extend"
kind="slider"
min=0
max=2
[[ram]]
joint="lift"
ask="arm.value"
[[control]]
name="arm"
label="Lift arm"
kind="axis"
key=["Down / Up", "I / K"]
pad="LB"
)");
    assert(m.declared.at("extend").unit=="m" && m.declared.at("lift").low==-10);
    assert(m.controls.at(0).bindings.at("pad")=="\"LB\"" && m.leverForJoint.at("lift")=="arm");
    auto keys=Overrides(R"(
[loader.arm]
key="wrong"
[mod.loader.arm]
key='J / K'
pad=''
stick_alt="button 3"
[mod.loader2.arm]
key='wrong'
[mod.loader.arm.extra]
key="wrong"
)",m.id,true);
    assert(keys.size()==1 && keys.at("arm").bindings.at("key")=="J / K");
    assert(keys.at("arm").bindings.at("pad")=="Unbound");
    assert(Overrides("[loader.arm]\nkey='a'\n",m.id,false).size()==1);
    Pose p;
    string sample=R"([machine 13 delivered_loader]
seated 1
carries 2 delivered_bucket
input brake 0 walk 1 0 steer -0.5
speed 2.5
yaw -12.75
joints lift 14.5 unknown 90
body 1 id 20 position 0 1 2 rotation 0 0 0 1
[machine 2 bucket]
body 0 id 21 position 1 2 3 rotation 0 0 0 1
carrier 13 delivered_loader
[machine 3 bucket]
body 0 id 22 position 99 2 3 rotation 0 0 0 1
carrier 13 delivered_loader
)";
    assert(ParseSeat(sample,m.id,p) && p.seat==13 && p.inputs.size()==2);
    assert(p.inputs.at("steer")==-.5 && p.speed==2.5 && p.yaw==-12.75);
    Observations data;
    assert(!data.Accept(m,14,"bucket",p) && !data.Accept(m,13,"fork",p) && !data.count);
    assert(data.Accept(m,13,"bucket",p,sample));
    assert(data.poses.find("machine.1")!=string::npos && data.poses.find("tool.0")!=string::npos);
    assert(data.poses.find("99")==string::npos);
    sample.replace(sample.find("carrier 13"),10,"carrier 11");
    assert(BodyPoses(sample,p).Json().find("tool.0")==string::npos);
    p.joints={{"lift",-5}}; p.inputs={{"steer",.5}};
    assert(data.Accept(m,13,"bucket",p) && data.count==2);
    assert(data.joints.at("lift").low==-5 && data.joints.at("lift").high==14.5);
    assert(data.inputs.at("steer").high==.5 && Axes(m,data).at("unknown").unit=="raw");
    assert(Samples(data.inputs.at("brake"),2).Json().find("last")==string::npos);
    assert(!m.axes.front().seen && m.axes.front().high==80);
    if (argc!=1) { // machine dump.zip [definition.toml|-] [bindings.toml]
        assert(argc>=3 && argc<=5);
        auto read=[](const char* path) {
            std::ifstream f(path,std::ios::binary);
            assert(f);
            return string(std::istreambuf_iterator<char>(f),{});
        };
        const string name=argv[1];
        const bool mod=name.starts_with("delivered_");
        m={}; m.id=mod?Id(name):ClassId(name); m.build="replay";
        m.revision=mod?"unresolved":"stock";
        if (argc>=4 && string(argv[3])!="-") {
            auto def=read(argv[3]);
            m.revision=Digest(def);
            Definition(m,def);
        } else if (!mod) StockAxes(m);
        auto state=StateFile(argv[2]);
        assert(ParseSeat(state,name,p) && p.seat>=0);
        keys=argc==5?Overrides(read(argv[4]),m.id,mod):Controls{};
        data={};
        assert(data.Accept(m,p.seat,p.attachment,p,state));
    }
    auto report=Report(m,p.attachment,keys,data).Json();
    assert(report.find("\"schema\":\"sd.machine.v1\"")!=string::npos);
    std::cout<<report<<"\n";
}
