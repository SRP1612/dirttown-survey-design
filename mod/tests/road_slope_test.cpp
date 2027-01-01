// The face, machine and map must agree on both sides of a surveyed road.
#include "../src/stakeless.h"
#include "../src/volumes.h"
#include "../src/settings_spec.h"
#include <cassert>
#include <cstdio>

int main() {
    eg::Grid grid{0,-20,.5,81,81};
    for (int row=0;row<grid.nz;++row)
        for (int col=0;col<grid.nx;++col) grid.y.push_back(row>=40 ? 13.125f : 8.f);
    road_slope::Settings settings{2,3,15};
    const auto cut=road_slope::Trace(grid,settings,{20,3,10},0,1);
    const auto fill=road_slope::Trace(grid,settings,{20,-3,10},0,-1);
    assert(cut.length==6.25 && cut.At(cut.length).y==13.125);
    assert(fill.length==6 && fill.At(fill.length).y==8);
    assert(road_slope::Trace(grid,{0,3,15},cut.start,0,1).length==0);
    assert(road_slope::Trace(grid,{2,0,15},fill.start,0,-1).length==0);
    assert(road_slope::Trace(grid,{2,3,2.25},cut.start,0,1).length==2.25);
    assert(road_slope::Trace(grid,{2,3,0},cut.start,0,1).length==0);
    auto rough=grid;
    rough.y[50*81+40]=9;
    assert(road_slope::Trace(rough,settings,cut.start,0,1).length<2);
    rough.y[50*81+40]=NAN;
    assert(road_slope::Trace(rough,settings,cut.start,0,1).length<2);

    auto projection=[&](const eg::Grid& g,double block) {
        return road_slope::Trace(g,settings,cut.start,0,1,[&](const bank::Edge& p){return p.z>=block;},true);
    };
    auto projected=projection(grid,100);
    assert(cut.projected==0 && projected.length==cut.length && projected.projected==cut.length+2.55);
    auto down=road_slope::Trace(grid,settings,fill.start,0,-1,[](auto){return false;},true);
    assert(down.length==fill.length && down.projected==fill.length+2.55);
    assert(road_slope::Trace(grid,{2,3,6.4},cut.start,0,1,[](auto){return false;},true).projected==6.4);
    assert(projection(grid,11).projected==7.5 && projection(rough,100).projected==0);
    auto narrow=grid;
    for (auto& y:narrow.y) y=10.125f;
    projected=projection(narrow,100);
    assert(projected.length==.25 && projected.projected==.25+2.55);
    narrow.y[50*81+40]=NAN;
    projected=projection(narrow,100);
    assert(projected.length==.25 && projected.projected>0 && projected.projected<2);
    stake::Feature road;
    road.pts={{0,0,10},{40,0,10}};
    align::Alignment a; a.pts=road.pts;
    auto s=bank::Make(a,nullptr,0,1,nullptr,{6});
    s.halfWidth=3;
    trial::Run run{0,0,s};
    trial::Edge e{20,11,6,0,0,0,1,0,2};
    trial::Errors errors{};
    assert(!trial::Sample(run,e,0,&errors));
    stake::Design design; design.f={road};
    vol::Params p;
    p.cutSlope=2; p.fillSlope=3; p.roadHalf=3;
    vol::Surface surface;
    surface.Set(design,p);
    for (const int sign : {1,-1}) {
        e.z=sign*6;
        int side=0, direction=0;
        assert(trial::SlopeBlade(run,grid,settings,e,side,direction,errors));
        assert(side==sign && direction==sign);
        run.slope={settings,std::make_shared<const eg::Grid>(grid),side,direction};
        assert(trial::Sample(run,e,0,&errors));
        const auto& face=sign>0 ? cut : fill;
        for (const int arm : {0,1,-1}) {
            vol::Hit hit;
            double y;
            assert(trial::Target(run,e.x,e.z+arm,&y));
            assert(surface.At(e.x,e.z+arm,grid,&hit) && hit.slope);
            assert(std::abs(y-hit.y)<1e-6 && std::abs(y-face.At(3+arm*sign).y)<1e-6);
            assert(std::abs(e.y-y-(arm>0 ? errors.plus : arm<0 ? errors.minus : errors.centre))<1e-6);
        }
        double y;
        assert(!trial::Target(run,e.x,-e.z,&y) && !trial::Target(run,-1,e.z,&y));
        assert(!trial::Target(run,e.x,sign*10,&y));
        assert(!trial::Target(run,e.x,0,&y));
        run.tipAllowance=2;
        e.z=sign*8.5;
        assert(!trial::Sample(run,e,0,&errors)); // outer tip beyond contact
        e.z=sign*3.5;
        assert(!trial::Sample(run,e,0,&errors)); // inner tip on road
        e.z=sign*6;
        run.workingOffset=.25;
        assert(trial::Sample(run,e,0,&errors) && std::abs(errors.centre-(e.y-face.At(3).y-.25))<1e-6);
        run.workingOffset=0;
        run.slope={};
        run.adjacent={settings,std::make_shared<const eg::Grid>(grid)};
        assert(trial::AdjacentFace(run,e,errors)==(sign>0?1:-2));
        assert(std::abs(errors.centre-(e.y-face.At(3).y))<1e-6);
        assert(!trial::Sample(run,e,0,&errors)); // never feeds powered height control
        for (double dz:{0.,3.5,8.5,12.}) {
            e.z=sign*dz;
            assert(!trial::AdjacentFace(run,e,errors));
        }
        run.adjacent={};
    }
    e.z=0;
    assert(trial::Sample(run,e,0,&errors) && errors.centre==1);
    // Widen only the left shoulder. The crown changes its starting elevation.
    run.road.widths={{0,8,1},{40,8,1}};
    run.road.crown=.04;
    bank::Edge left,right;
    assert(bank::Edges(run.road,20,4,&left,&right));
    assert(left.z==5 && right.z==-3 && left.y<10);
    run.slope={settings,std::make_shared<const eg::Grid>(grid),1,1};
    double y;
    assert(trial::Target(run,20,7,&y) && std::abs(y-left.y-1)<1e-6);
    assert(!trial::Target(run,20,4,&y));
    // A blade aligned along a bend follows the actual shoulder, not a straight chord.
    road.pts={{2,0,10},{20,0,10},{20,18,10}};
    a=align::Build(road,0,[](const stake::P&) {return 12.;},1);
    run.road=bank::Make(a,.05,1);
    run.road.halfWidth=3;
    assert(!run.road.cv.empty());
    const auto& bend=run.road.cv.front();
    const double station=(bend.sPC+bend.sPT)*.5;
    assert(bank::Edges(run.road,station,3,&left,&right));
    const double dx=(left.x-right.x)/6,dz=(left.z-right.z)/6;
    assert(trial::Target(run,left.x+dx,left.z+dz,&y) && std::abs(y-left.y-.5)<1e-5);
    settings_spec::Values values;
    assert(values.worldSideSlopes && settings_spec::ChoicesFor("world side slopes").isBool);
    assert(settings_spec::ValidateSetting("world side slopes","off").normalizedValue=="off");
    puts("Road slope section, first contact, map, machine and switch checks passed");
}
