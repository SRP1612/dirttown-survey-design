#define NOMINMAX
#include "../src/calibration.h"
#include <cassert>
#include <iostream>
using namespace calibration;

int main(int argc,char** argv) {
    Model m;
    m.id="excavator"; m.build="test"; m.revision="1"; m.attachment="bucket";
    m.axes.push_back({"boom","Boom"});
    auto& a=m.axes.front();
    a.Set(0,10,false);a.Set(1,60,true);
    assert(!a.Valid());
    a.Set(2,-40,false);
    assert(a.Valid() && a.manual==2);
    auto data=Encode(m);
    auto loaded=m; loaded.axes[0].seen=0;
    assert(Decode(loaded,data) && loaded.axes[0].value==a.value);
    assert(!Decode(loaded,data+"boom 0 1 2 0\n"));
    loaded.attachment="ripper";assert(!Decode(loaded,data));
    loaded=m; loaded.revision="2";assert(!Decode(loaded,data));
    a.Set(0,100,false);assert(!a.Valid());
    Pose p;
    string seat="[machine 12 excavator_2]\r\nseated 1\r\ncarries 2 delivered_bucket\r\njoints boom 64.98 stick 100 bucket -40\n";
    assert(ParseSeat(seat,"excavator_2",p) && p.attachment=="bucket" && p.joints.at("boom")==64.98);
    assert(!ParseSeat(seat,"excavator",p) && !ParseSeat(seat+seat,"excavator_2",p));
    Model test;
    Definition(test,R"(
[[body]]
name="base"
[[body]]
name="tool"
[[joint]]
name="curl"
kind="hinge"
parent="base"
child="tool"
axis=[1,0,0]
min_deg=-40
max_deg=120
[[ram]]
joint="curl"
ask="bucket.value"
[[control]]
name="bucket"
label="Bucket curl"
ends=["dump","curl"]
)");
    assert(test.axes.size()==1 && test.axes[0].second=="curl" && test.axes[0].low==-40);
    p.bodies={{0,{0,0,0,1}},{1,{.5,0,0,std::sqrt(.75)}}};
    Measure(test,p);assert(std::abs(p.joints.at("curl")-60)<.0001);
    std::cout<<"PASS axis discovery, reversed limits, seat, attachment and version checks\n";
    // Optional local replay. Never depends on a particular Steam account.
    if (argc<4) return 0;
    Model vehicle;
    std::ifstream in(argv[2]);std::ostringstream def;def<<in.rdbuf();
    Definition(vehicle,def.str());
    for (int i=3;i<argc;++i) {
        Pose actual;
        assert(ParseSeat(StateFile(argv[i]),argv[1],actual));
        Measure(vehicle,actual);
        std::cout<<actual.attachment<<" ";
        for (auto& [key,value]:actual.joints) std::cout<<key<<"="<<value<<" ";
        std::cout<<"\n";
        assert(!actual.joints.empty());
    }
}
