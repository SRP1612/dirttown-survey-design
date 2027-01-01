// Pad side slopes in the world: the boundary they start from, where they stop, and what they cost (src/pad_slope.h).
#include "../src/pad_slope.h"
#include "../src/volumes.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)
using Faces=std::vector<pad_slope::Face>;

static eg::Grid Ground(double (*height)(double,double),double cell=.5,double from=-60,int n=241) {
    eg::Grid g{from,from,cell,n,n};
    for (int z=0;z<n;++z) for (int x=0;x<n;++x) g.y.push_back(float(height(from+x*cell,from+z*cell)));
    return g;
}
static stake::Feature Pad(std::vector<stake::P> pts,bool drawn=false,double maxEdge=0) {
    stake::Feature f{"Pad",true,std::move(pts),0};
    f.drawnOutline=drawn;
    stake::ShapePad(f);
    stake::TrimPad(f,maxEdge);
    CHECK(!f.tri.empty());
    return f;
}
static stake::Feature Road(std::vector<stake::P> pts) { return {"Road",false,std::move(pts),1}; }
static Faces Build(const std::vector<stake::Feature>& f,const eg::Grid& g,road_slope::Settings s={2,2,15},size_t self=0) {
    return pad_slope::Build(f,self,g,s,[](size_t) { return 3.; });
}
// The face over a spot: its height, or NAN with none. count: how many faces cover it.
static double Over(const Faces& faces,double x,double z,int* count=nullptr) {
    double found=NAN;
    if (count) *count=0;
    for (const auto& f : faces) {
        const auto a=f.from.start, b=f.to.start, c=f.to.At(f.to.length), d=f.from.At(f.from.length);
        const stake::P p[4]={{a.x,a.z,a.y},{b.x,b.z,b.y},{c.x,c.z,c.y},{d.x,d.z,d.y}};
        double y;
        if (stake::InTri(p[0],p[1],p[2],x,z,&y) || stake::InTri(p[0],p[2],p[3],x,z,&y)) { found=y; if (count) ++*count; }
    }
    return found;
}
static bool Near(double a,double b,double tolerance=1e-4) { return std::abs(a-b)<=tolerance; }
static double Longest(const Faces& faces) {
    double most=0;
    for (const auto& f : faces) most=std::max({most,f.from.length,f.to.length});
    return most;
}
static const std::vector<stake::P> kSquare{{-10,-10,10},{10,-10,10},{10,10,10},{-10,10,10}};

int main() {
    const auto low=Ground([](double,double) { return 8.; }), high=Ground([](double,double) { return 13.; });
    const auto square=Pad(kSquare);

    // Flat pad: fill 2:1 down 2 m, cut 1.5:1 up 3 m, rounded at the corners. Winding never matters.
    for (bool reversed : {false,true}) for (bool fan : {false,true}) {
        auto pts=kSquare;
        if (reversed) std::reverse(pts.begin(),pts.end());
        const auto pad=fan ? stake::Feature{"Pad",true,pts,0} : Pad(pts);
        const auto fill=Build({pad},low), cut=Build({pad},high,{1.5,2,15});
        CHECK(!fill.empty() && !cut.empty());
        for (const auto& f : fill) CHECK(Near(f.from.length,4) && Near(f.to.length,4) && f.from.rate==-.5 && f.edge && !f.to.gap);
        for (const auto& f : cut) CHECK(Near(f.from.length,4.5) && Near(f.to.At(f.to.length).y,13));
        for (double at=-13.9;at<14;at+=.55) for (double side : {-1.,1.}) {
            CHECK(Near(Over(fill,at>10||at<-10 ? 0 : at,side*12),9));
            CHECK(Near(Over(fill,side*12,std::clamp(at,-9.9,9.9)),9));
        }
        int count;
        CHECK(Near(Over(fill,12,12,&count),10-std::sqrt(8)/2,.02) && count==1);
        CHECK(std::isnan(Over(fill,13.2,13.2)) && std::isnan(Over(fill,0,0)) && std::isnan(Over(fill,0,9.9)));
        CHECK(Near(fill[0].to.projected,4+2.55));       // the See-thru dashes
    }

    // Switches and limits.
    CHECK(Build({square},low,{2,0,15}).empty() && Build({square},high,{0,2,15}).empty());
    CHECK(!Build({square},low,{0,2,15}).empty() && Build({square},low,{2,2,0}).empty());
    CHECK(Near(Longest(Build({square},low,{2,2,2.25})),2.25));
    CHECK(Build({square},Ground([](double,double) { return 10.; })).empty());                                // on grade
    CHECK(Build({square},Ground([](double x,double z) { return 10+.003*std::sin(9*x)*std::cos(7*z); })).empty()); // survey noise
    CHECK(Build({square},low,{2,2,15},3).empty() && Build({Road({{0,0,10},{20,0,10}})},low).empty());
    auto loose=square; loose.unlinked=true;
    CHECK(Build({loose},low).empty());

    // Mixed grade: ground rises to the east, so the pad turns from fill to cut at x = 0. Each side ends at the crossing.
    const auto hill=Ground([](double x,double) { return 10+x*.1; });
    const auto mixed=Build({square},hill);
    bool cut=false, fill=false;
    for (const auto& f : mixed) {
        CHECK(f.from.rate*f.to.rate>0 && (f.from.rate>0)==(f.from.start.x>0) && (f.to.rate>0)==(f.to.start.x>0));
        (f.from.rate>0 ? cut : fill)=true;
    }
    CHECK(cut && fill && !std::isnan(Over(mixed,-.3,-10.005)) && !std::isnan(Over(mixed,.3,-10.005)));
    // A sloped pad starts each section from its own edge height.
    const auto ramp=Pad({{-10,-10,10},{10,-10,14},{10,10,14},{-10,10,10}});
    const auto sloped=Build({ramp},low);
    CHECK(Near(Over(sloped,0,-12),12-1,1e-3) && Near(Over(sloped,11,0),14-.5,1e-3));
    // A point between two corners has its own height. The corner ring leaves it out.
    const auto raised=Pad({{-10,-10,10},{0,-10,12},{10,-10,10},{10,10,10},{-10,10,10}});
    CHECK(stake::Ring(raised)==4 && Near(Over(Build({raised},low),.001,-11),11.5,1e-3));

    // First contact stays the end, even where the ground dips again. A survey gap ends the face there.
    const auto berm=Ground([](double x,double) { return x>12 && x<13 ? 9.5 : 5.; });
    const auto stopped=Build({square},berm);
    CHECK(!std::isnan(Over(stopped,11.5,0)) && std::isnan(Over(stopped,13.5,0)) && !std::isnan(Over(stopped,-18,0)));
    for (double hole : {0.,1.25}) {                                 // on the sections, and between two of them
        auto torn=low;
        for (int z=0;z<torn.nz;++z) for (int x=0;x<torn.nx;++x)
            if (std::abs(-60+x*.5-12)<.1 && std::abs(-60+z*.5-hole)<.3) torn.y[size_t(z)*torn.nx+x]=NAN;
        const auto faces=Build({square},torn);
        for (double x=10.05;x<14;x+=.1) for (double z=-3;z<4;z+=.1) {
            float y;
            if (!torn.Height(x,z,&y)) CHECK(std::isnan(Over(faces,x,z)));
        }
        CHECK(!std::isnan(Over(faces,10.9,hole)) && !std::isnan(Over(faces,13,5)));
    }
    auto half=low;                                                  // no survey west of x = 0
    for (int z=0;z<half.nz;++z) for (int x=0;x<half.nx;++x) if (-60+x*.5<0) half.y[size_t(z)*half.nx+x]=NAN;
    for (const auto& f : Build({square},half)) CHECK(f.from.start.x>=-1e-9 && f.to.start.x>=-1e-9);

    // Inside corner: the two faces meet on the bisector, without overlap or a contact line between them.
    const auto ell=Pad({{-10,-10,10},{10,-10,10},{10,0,10},{0,0,10},{0,10,10},{-10,10,10}},true);
    const auto inside=Build({ell},low);
    int covered=0;
    for (double x=.13;x<3.9;x+=.37) for (double z=.17;z<3.9;z+=.37) {
        if (std::abs(x-z)<.05) continue;
        int count;
        CHECK(Near(Over(inside,x,z,&count),10-std::min(x,z)/2,1e-3) && count==1);
        ++covered;
    }
    CHECK(covered>80 && std::isnan(Over(inside,-1,-1)));
    bool seam=false;
    for (const auto& f : inside) {
        const auto p=f.from.At(f.from.length), q=f.to.At(f.to.length);
        const bool meet=p.x>.01 && p.x<3.9 && q.x<3.9 && Near(p.x,p.z,.01) && Near(q.x,q.z,.01);
        if (meet) { CHECK(!f.edge); seam=true; } else if (p.x<-10) CHECK(f.edge);
    }
    CHECK(seam);

    // Trimmed pad: slopes start at the kept triangles, never at the cut ones. Two kept parts that touch at one point
    // each keep to their own ground.
    std::vector<stake::P> grid;
    for (int x=0;x<=4;++x) for (int z=0;z<=2;++z) grid.push_back({x*5.,z*5.,10});
    grid.push_back({10,40,10});
    const auto trimmed=Pad(grid,false,8);
    CHECK(stake::Trimmed(trimmed));
    const auto kept=Build({trimmed},low);
    CHECK(Near(Over(kept,10,11),9.5,1e-3) && std::isnan(Over(kept,10,20)) && std::isnan(Over(kept,10,39)));
    stake::Feature touch{"Pad",true,{{0,0,10},{-5,-5,10},{5,-5,10},{5,5,10},{-5,5,10}},0};
    touch.shapedPad=true; touch.tri={{0,1,2},{0,3,4}};
    for (const auto& f : Build({touch},low)) for (const auto* s : {&f.from,&f.to}) for (double d=.05;d<s->length;d+=.25) {
        const auto p=s->At(d); double y;
        CHECK(!stake::PadTop(touch,p.x,p.z,&y));
    }

    // A road leaving the pad: nothing across it, and each side stops halfway to the shoulder's own slope.
    const auto road=Road({{0,0,10},{0,40,10}});
    const auto joined=Build({square,road},low);
    for (double x=-2.95;x<3;x+=.1) CHECK(std::isnan(Over(joined,x,10.05)) && std::isnan(Over(joined,x,12)));
    for (double side : {-1.,1.}) {
        CHECK(!std::isnan(Over(joined,side*3.5,10.4)) && std::isnan(Over(joined,side*3.5,10.6)));
        CHECK(!std::isnan(Over(joined,side*3.02,10.01)) && Near(Over(joined,side*7.5,13),8.5));
    }
    CHECK(Near(Over(joined,0,-12),9));
    // A road past the pad that never touches it also keeps its own side. An unlinked one has no surface.
    auto passing=Road({{-40,17,10},{40,17,10}});
    CHECK(!std::isnan(Over(Build({square,passing},low),0,11.9)) && std::isnan(Over(Build({square,passing},low),0,12.1)));
    passing.unlinked=true;
    CHECK(!std::isnan(Over(Build({square,passing},low),0,13.9)));
    // Pads that share part of an edge, lie inside another, or sit on top of each other.
    const auto beside=Pad({{10,-4,10},{30,-4,10},{30,4,10},{10,4,10}});
    const auto shared=Build({square,beside},low);
    CHECK(std::isnan(Over(shared,10.05,0)) && std::isnan(Over(shared,10.05,3.9)) && !std::isnan(Over(shared,10.3,5)));
    const auto inner=Pad({{-2,-2,12},{2,-2,12},{2,2,12},{-2,2,12}});
    CHECK(Build({inner,square},low).empty());
    const auto broad=Pad({{-55,-55,10},{55,-55,10},{55,55,10},{-55,55,10}});
    CHECK(Build({inner,broad},low).empty());
    CHECK(Build({square,square},low).size()==Build({square},low).size());

    // The faces agree with the map and quantities, which are left as they were: compare every half metre.
    {
        stake::Design design; design.f={ell,Road({{-10,0,10},{-40,8,9}}),Pad({{6,6,11},{20,6,11},{20,20,11},{6,20,11}})};
        const auto rolling=Ground([](double x,double z) { return 9+.8*std::sin(x/9)+.7*std::cos(z/8); });
        vol::Params p; p.cutSlope=1.5; p.fillSlope=2; p.maxReach=15; p.roadHalf=3;
        vol::Surface surface; surface.Set(design,p);
        const auto faces=pad_slope::Build(design.f,0,rolling,{1.5,2,15},[](size_t) { return 3.; });
        int both=0, either=0;
        for (double x=-30;x<30;x+=.5) for (double z=-30;z<30;z+=.5) {
            vol::Hit hit;
            const bool map=surface.At(x+.01,z+.02,rolling,&hit) && hit.slope && hit.feature==0;
            const double y=Over(faces,x+.01,z+.02);
            either+=map || !std::isnan(y);
            if (!map || std::isnan(y)) continue;
            ++both;
            CHECK(Near(y,hit.y,.05));
        }
        printf("Pad faces cover %d of %d map slope spots\n",both,either);
        CHECK(both>300 && both>either*.93);
    }

    // Cost. One build per design or survey change, here for a 60 m pad with 40 neighbours and a 1 m road centreline.
    {
        std::vector<stake::Feature> site;
        for (int i=0;i<41;++i) {
            const double x=(i%7-3)*70, z=(i/7-3)*70;
            site.push_back(Pad({{x-30,z-30,10},{x+30,z-30,10},{x+30,z+30,10},{x-30,z+30,10}}));
        }
        std::vector<stake::P> line;
        for (int i=-200;i<200;++i) line.push_back({double(i),35+2*std::sin(i*.1),10});
        site.push_back(Road(line));
        const auto wide=Ground([](double,double) { return 4.; },1,-300,601);
        const auto start=std::chrono::steady_clock::now();
        size_t n=0;
        for (int i=0;i<41;++i) n+=Build(site,wide,{2,2,15},i).size();
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        printf("41 pads, %zu faces: %.1f ms to build, %.2f ms a pad\n",n,ms,ms/41);
        CHECK(n>5000 && n<20000 && ms<400);
    }
    puts("Pad slope faces, corners, trims, joins, gaps and limits passed");
}
