#define NOMINMAX
#include "../src/machine_inspector.h"
#include "../src/vehicle_presets.h"
#include <cassert>
#include <iostream>
using namespace inspector;

struct Comparison { double first=0, second=0; const char* verdict="no reading"; };
static Comparison CompareAxis(const Axis& a,const Reading* r) {
    if (!r || !r->count) return {};
    Comparison c;
    c.first=(a.value[1]<a.value[2]?r->low:r->high)-a.value[1];
    c.second=(a.value[1]<a.value[2]?r->high:r->low)-a.value[2];
    const double tol=a.unit=="deg"?.25:.005;
    auto [lo,hi]=std::minmax(a.value[1],a.value[2]);
    c.verdict=r->low<lo-tol || r->high>hi+tol ? "outside saved range" :
        std::abs(c.first)>tol || std::abs(c.second)>tol ? "end not visited" : "matched";
    return c;
}

// Offline comparison: identity comes from the pack and caller-supplied game build.
static int Compare(int argc,char** argv) {
    if (argc<7) { std::cerr<<"usage: --compare machine profile pack-directory game-build dump.zip [...]\n"; return 2; }
    auto read=[](const fs::path& path) {
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        auto size=in.tellg();
        if (size<=0 || size>=65536) return string{};
        in.seekg(0);
        string result(static_cast<size_t>(size),'\0');
        if (!in.read(result.data(),size)) return string{};
        return result;
    };
    Model m;
    const string name=argv[2]; m.id=Id(name); m.build=argv[5];
    string definition;
    const string pack=argv[4];
    m.revision=vehicle_presets::Resolve(std::vector<string>{pack},m.id,definition,
        [&](const string& path) {return read(fs::path(path));});
    if (m.revision.empty() || m.revision=="missing" || m.revision=="ambiguous") {
        std::cerr<<"refused: machine or pack revision unresolved\n"; return 2;
    }
    Definition(m,definition);
    Observations obs; int seat=-1;
    for (int i=6;i<argc;++i) {
        auto state=StateFile(argv[i]); Pose pose;
        if (state.empty() || !ParseSeat(state,name,pose) || pose.seat<0) {
            std::cerr<<"refused: corrupt dump or different seated machine: "<<argv[i]<<"\n"; return 2;
        }
        if (seat<0) {seat=pose.seat; m.attachment=pose.attachment;}
        if (!obs.Accept(m,seat,m.attachment,pose)) {
            std::cerr<<"refused: seat or attachment changed, or too many dumps\n"; return 2;
        }
    }
    if (m.attachment!="none") {
        std::cerr<<"refused: attachment revision cannot be established from dump\n"; return 2;
    }
    if (!vehicle_registration::Restore(m,m.fixedWidth,read(argv[3]))) {
        std::cerr<<"refused: invalid profile or machine, revision, build, attachment or width mismatch\n"; return 2;
    }
    std::cout<<"recorded evidence review; game build is caller supplied and cannot be checked from state.txt; "
                "attachment revision is not present in state.txt\n"<<std::setprecision(10);
    unsigned saved=0,usable=0; bool failed=false;
    for (const auto& a:m.axes) {
        if (!a.seen) continue;
        ++saved; const auto it=obs.joints.find(a.key);
        std::cout<<a.key<<" "<<a.unit<<" rest="<<a.value[0]<<(a.estimated?" (midpoint estimate)":"")<<" first="<<a.value[1]<<" second="<<a.value[2];
        std::cout<<" declared="; if (a.low) std::cout<<*a.low; else std::cout<<"unknown";
        std::cout<<".."; if (a.high) std::cout<<*a.high; else std::cout<<"unknown";
        if (it==obs.joints.end()) { std::cout<<" observed=unknown difference=unknown verdict=no reading\n"; failed=true; continue; }
        ++usable; auto& r=it->second;
        auto c=CompareAxis(a,&r);
        if (string_view(c.verdict)=="outside saved range") failed=true;
        std::cout<<" observed="<<r.low<<".."<<r.high<<" differences="<<c.first<<","<<c.second<<" verdict="<<c.verdict<<"\n";
    }
    std::cout<<"saved axes="<<saved<<"; unsaved axes were not compared\n";
    return failed || !usable ? 1 : 0;
}

int main(int argc,char** argv) {
    if (argc>1 && string_view(argv[1])=="--compare") return Compare(argc,argv);
    // An actual deflated archive exercises the same bounded ZIP reader as replay.
    const unsigned char zip[] = {80,75,3,4,20,0,0,0,8,0,34,178,152,93,50,5,134,66,54,0,0,0,52,0,0,0,9,0,0,0,115,116,97,116,101,46,116,120,116,139,206,77,76,206,200,204,75,85,48,84,200,201,79,76,73,45,138,229,42,78,77,44,73,77,81,48,228,74,78,44,42,202,76,45,86,208,229,202,202,207,204,43,41,86,200,201,76,43,81,48,229,2,0,80,75,1,2,20,0,20,0,0,0,8,0,34,178,152,93,50,5,134,66,54,0,0,0,52,0,0,0,9,0,0,0,0,0,0,0,0,0,0,0,128,1,0,0,0,0,115,116,97,116,101,46,116,120,116,80,75,5,6,0,0,0,0,1,0,1,0,55,0,0,0,93,0,0,0,0,0};
    fs::path tmp;
    for (int n=0;n<1000 && tmp.empty();++n) {
        auto candidate=fs::temp_directory_path()/("sd-inspector-fixture-"+std::to_string(n));
        std::error_code ec; if (fs::create_directory(candidate,ec)) tmp=candidate;
    }
    assert(!tmp.empty());
    const auto archive=tmp/"fixture.zip";
    auto writeZip=[&](const string& bytes) { std::ofstream f(archive,std::ios::binary); f.write(bytes.data(),bytes.size()); };
    string bytes(reinterpret_cast<const char*>(zip),sizeof zip);
    writeZip(bytes); Pose zipped;
    assert(ParseSeat(StateFile(archive),"loader",zipped) && zipped.joints.at("lift")==5);
    writeZip(bytes.substr(0,bytes.size()-3)); assert(StateFile(archive).empty());
    bytes[40]^=1; writeZip(bytes); assert(StateFile(archive).empty());
    fs::remove(archive); fs::remove(tmp);
    Axis fixture{"lift","Lift"}; fixture.value={0,-10,10}; fixture.seen=7;
    Reading reading; reading.Add(-10,1); reading.Add(10,2);
    assert(string_view(CompareAxis(fixture,&reading).verdict)=="matched");
    fixture.value={0,10,-10};
    assert(string_view(CompareAxis(fixture,&reading).verdict)=="matched");
    reading={}; reading.Add(-5,1); reading.Add(10,2);
    assert(string_view(CompareAxis(fixture,&reading).verdict)=="end not visited");
    reading.Add(11,3);
    assert(string_view(CompareAxis(fixture,&reading).verdict)=="outside saved range");
    assert(string_view(CompareAxis(fixture,nullptr).verdict)=="no reading");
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
    {   // a vehicle control on the main key of a shortcut
        Model v; v.id="grader";
        v.controls.push_back({"frame_bend","Frame articulation","axis",{{"key","\"T / R\""}}});
        v.controls.push_back({"tilt","","axis",{{"key","[\"Left / Right\", \"Keypad 7 / LMB\"]"}}});
        auto clash=[&](string_view text,const char* shortcut){return SharedKey(v,Overrides(text,"grader",true),keybind::Alternatives(shortcut));};
        auto c=clash("","Ctrl+T");
        assert(c && c->control=="Frame articulation" && c->shortcut=="Ctrl+T");
        assert(!clash("","Ctrl+G") && !clash("","none") && !clash("","Ctrl+F5"));
        assert(clash("","Ctrl+G or Alt+R")->shortcut=="Alt+R");
        assert(clash("","Ctrl+Num7")->control=="tilt" && clash("","Ctrl+Left"));
        assert(!clash("[mod.grader.frame_bend]\nkey='G / H'\n","Ctrl+T") && clash("[mod.grader.frame_bend]\nkey='G / H'\n","Ctrl+G"));
        assert(!clash("[mod.grader.frame_bend]\nkey=''\n","Ctrl+T"));
        assert(clash("[mod.grader.frame_bend]\nkey_alt='B'\n","Ctrl+T") && clash("[mod.grader.frame_bend]\nkey_alt='B'\n","Ctrl+B"));
        assert(clash("[mod.grader.frame_bend]\nstick='left x'\n","Ctrl+T"));                    // another device leaves the key alone
        assert(clash("[mod.grader.horn]\nkey='J'\n","Ctrl+J")->control=="horn");
        assert(!clash("[mod.other.horn]\nkey='J'\n","Ctrl+J"));
    }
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
