#define NOMINMAX
#include "../src/vehicle_registration.h"
#include <cassert>
#include <iostream>
#include <limits>

int main() {
    using namespace vehicle_registration;
    using grade_profile::Mode;
    Model blade;
    blade.id="test";blade.revision="1";blade.build="build";blade.attachment="none";
    blade.fixedBlade=true;blade.fixedWidth=7.4f;
    blade.axes={{"lift","Lift"}};
    auto& lift=blade.axes.front();
    lift.low=-8;lift.high=15;
    lift.Set(1,-7.93,false);lift.Set(2,14.94,false);
    assert(lift.EstimateRest());
    assert(CheckBlade(blade,0,0)==BladeUpdate::Unavailable);
    assert(CheckBlade(blade,0,7.4f)==BladeUpdate::Resolve);
    assert(CheckBlade(blade,7.4f,7.4f)==BladeUpdate::Unchanged);
    assert(CheckBlade(blade,7.4f,0)==BladeUpdate::Unavailable);
    assert(CheckBlade(blade,7.4f,5.5f)==BladeUpdate::Unavailable);
    auto recovered=Record(blade,7.4f);
    assert(recovered.starts_with("SDVEH1 ") && !Restore(blade,0,recovered));
    assert(Restore(blade,7.4f,recovered) && blade.axes[0].estimated);
    blade.pinned=true;
    assert(CheckBlade(blade,0,7.4f)==BladeUpdate::Unavailable);
    Model m;
    m.build="game";m.id="custom";m.revision="v1-123";m.attachment="none";
    // A readable edge is enough to register a vehicle with no travel data.
    const auto edge=Record(m,4);
    assert(!edge.empty() && Load(m,4,edge,{})=="Local" && m.axes.empty());
    assert(!Restore(m,0,edge) && !Restore(m,4.02f,edge));
    assert(!Restore(m,4,edge+"mode full\n"));
    assert(!Restore(m,4,"SDVEH1 "+m.Key()+"\nnan\n"));
    assert(!Restore(m,4,"SDVEH1 "+m.Key()+"\n"));
    assert(Record(m,0).empty() && Record(m,std::numeric_limits<float>::infinity()).empty());
    m.fixedWidth=3;
    assert(!Restore(m,4,edge) && Record(m,4).empty());
    m.fixedWidth=4;
    m.pinned=true;
    assert(!Restore(m,4,edge) && Record(m,4).empty());
    m.attachment="bucket@v2-999";
    m.axes={{"boom","Boom"},{"stick","Stick"}};
    auto& a=m.axes.front();
    a.Set(0,0,false);a.Set(1,20,true);a.Set(2,-40,false);
    const auto expected=a.value;
    const auto local=Record(m,4);
    const auto legacy=calibration::Encode(m);
    Model roundtrip=m; roundtrip.axes[0].Clear();
    assert(Restore(roundtrip,4,local));
    assert(roundtrip.axes[0].value==expected && roundtrip.axes[0].seen==7 &&
           roundtrip.axes[0].manual==2 && !roundtrip.axes[0].estimated && !roundtrip.axes[1].seen);
    for (const auto& broken:{local.substr(0,5), local+"invalid row\n"}) {
        const auto before=roundtrip.axes;
        assert(!Restore(roundtrip,4,broken));
        assert(roundtrip.axes[0].value==before[0].value && roundtrip.axes[0].seen==before[0].seen &&
               roundtrip.axes[0].manual==before[0].manual && roundtrip.axes[0].estimated==before[0].estimated);
    }
    assert(Restore(m,4,legacy) && m.axes[0].manual==2);
    m.axes[0].Set(1,30,false);
    const auto preset=Record(m,4);
    const std::array<string_view,1> presets{preset};
    m.axes[1].Set(0,10,false);
    assert(Load(m,4,local,presets)=="Local" && m.axes[0].value[1]==20 && !m.axes[1].seen);
    assert(!Restore(m,4,preset+"boom 0 -90 90 0\n") && m.axes[0].value[1]==20);
    assert(Load(m,4,local+"other 0 1 2 0\n",presets)=="Reviewed" && m.axes[0].value[1]==30);
    assert(!Restore(m,4,edge+legacy));
    for (auto field:{&Model::id,&Model::build,&Model::revision,&Model::attachment}) {
        auto other=m;
        (other.*field)+="2";
        assert(Load(other,4,local,presets).empty() && !Restore(other,4,legacy));
        assert(!Measured(other) && !other.axes[0].manual);
    }
    auto unknown=m;
    unknown.revision="ambiguous";
    assert(Record(unknown,4).empty());
    Saved saved{m.axes,"Reviewed"};
    string shown="Draft";
    m.axes[0].Set(1,80,true);
    saved.Cancel(m,shown);
    assert(shown=="Reviewed" && !m.axes[0].manual && m.axes[0].value[1]==30);
    assert(string_view(Support(false,Mode::Full,true,true)).starts_with("Unavailable"));
    assert(string_view(Support(true,Mode::Full,true,false)).starts_with("Guidance only"));
    assert(string_view(Support(true,Mode::Guidance,false,false)).starts_with("Guidance only"));
    assert(string_view(Support(true,Mode::Full,false,false)).starts_with("Automatic lift and tilt"));
    assert(string_view(Support(true,Mode::Elevation,false,false)).starts_with("Automatic height only"));
    assert(string_view(Support(true,Mode::Limit,false,false)).starts_with("Bucket braking only"));
    assert(string_view(Support(true,Mode::Guidance,false,true)).starts_with("Bucket braking only"));
    std::cout<<"PASS vehicle registration, presets, profile isolation, cancellation and support\n";
}
