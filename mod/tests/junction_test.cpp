#define NOMINMAX
#include "../src/junction.h"
#include "../src/independent_fork.h"
#include "../src/proj.h"
#include <cassert>
#include <cstdio>

static junction::Road Road(std::vector<stake::P> points, double width, align::Tie tie = {}, double bank = 0) {
    stake::Feature f;
    f.pts = std::move(points);
    const auto a = align::Build(f,0,[](const auto&) { return 15.; },5,2,tie);
    auto s = bank::Make(a,bank,20);
    s.halfWidth = width*.5;
    bank::SmoothGrades(s,30,6);
    return {s,width};
}

static void FlowerHill() {
    // 2026-12-19, R2.4. Main R2, red branch R3 with a virtual tangent
    // back to R2.3. The requested R15 reduces to 10.944 m here.
    const stake::P p3{27.0357933,143.363922,7.78}, p4{11.6319075,138.624268,9};
    independent::Project project, loaded;
    project.features.resize(2);
    for (auto& f : project.features) f.elementId = project.nextElementId++;
    project.features[0].pts = {{77.5921326,166.904221,7.24},{56.1846848,150.552399,7.20},p3,p4,
                               {7.76118755,115.715919,10.04},{38.920578,50.7129745,8.38}};
    project.features[1].pts = {p4,{41.1370087,101.854683,3.44},{61.5175285,92.8682938,-1.46}};
    for (int i=0; i<2; ++i) {
        project.features[i].area = i+1;
        for (auto& p : project.features[i].pts) p.id = project.nextId++;
    }
    const auto legacy = independent::Encode(project);
    assert(legacy.starts_with("SDPROJECT 3 ") && independent::Decode(legacy,&loaded) && loaded.forks.empty());
    project.forks.push_back({4,7,3});
    const auto saved = independent::Encode(project);
    assert(saved.starts_with("SDPROJECT 3 ") && independent::Decode(saved,&loaded));
    assert(loaded.forks.size() == 1 && independent::Encode(loaded) == saved);
    for (auto bad : {"forks 2", "forks 0 extra", "forks 1 fork 4 7 3 0", "forks 1 fork 4 7 3 0 nan",
                     "forks 1 fork 4 7 3 -1 .2", "forks 1 fork 4 7 3 0 0", "forks 1 fork 4 7 99 0 .2",
                     "forks 1 fork 4 8 3 0 .2", "forks 1 fork 4 7 1 0 .2", "forks 1 fork 4 2 3 0 .2"}) {
        assert(!independent::Decode(saved.substr(0,saved.find("forks ")) + bad + "\nend\n",&loaded));
        assert(independent::Encode(loaded) == saved);
    }
    auto reversed = loaded;
    auto& pts = reversed.features[1].pts;
    std::reverse(pts.begin(),pts.end());
    std::swap(reversed.features[0],reversed.features[1]);
    independent::ForkRef ref;
    assert(independent::Validate(reversed) && independent::ResolveFork(reversed,reversed.forks[0],ref));
    assert(ref.atEnd && ref.main==1 && ref.branch==0 && ref.tangent.on && ref.tangent.dx>0);
    reversed.forks.push_back(loaded.forks[0]);
    assert(!independent::Validate(reversed));
    const auto design = independent::Design(loaded);
    assert(design.f.size()==2 && design.f[0].pts[3].id != design.f[1].pts[0].id);

    junction::Fork f;
    std::string why;
    independent::RoadSettings settings;
    settings.width = 10;
    assert(independent::FitFork(loaded,loaded.forks.front(),settings,&f,&why));
    const auto main = f.main, branch = f.branch;
    auto projection = proj::Build(design,{main.surface,branch.surface});
    proj::Attach(projection,std::make_shared<const junction::Fork>(f));
    assert(projection.forks[0] == projection.forks[1]);
    const auto first = f.Point(0,0);
    const auto& centre = projection.d.f[1].pts.front();
    assert(std::hypot(centre.x-first.x,centre.z-first.z)<1e-6);
    printf("Flower Hill exit %.2f finish %.2f anchors %zu\n",f.exit,f.finish,f.edge.size());

    // Blade centres and projected blade axes recovered from dozer body 2
    // rotations and blade_edge in the eight F8 captures. Last column is the
    // previous held target (metres), not a desired new elevation.
    struct Sample { double x,z,ax,az,held; };
    const Sample samples[] = {
        {17.85696,135.25149,-.54369,-.83879,7.401},
        {24.11141,127.90680,-.92744,-.37321,7.067},
        {22.40497,132.40872,-.58535,-.80996,7.313},
        {20.94900,133.48563,-.57382,-.81853,7.357},
        {19.62310,134.59928,-.51424,-.85712,7.390},
        {18.62558,135.37071,-.43902,-.89765,7.408},
        {16.97544,136.20143,-.43147,-.90172,8.039},
        {13.98520,137.55920,-.46282,-.87693,8.808}
    };
    assert(f.exit > 11 && f.exit < 11.5 && f.finish-f.exit < 30);
    double peak = 0, tilt = 0, bow = 0, oldRise = 0, rise = 0;
    auto height = [&](double x, double z) {
        double y;
        assert(f.Height(x,z,&y));
        return y;
    };
    auto sample = [&](const Sample& a, const Sample& b, double t) {
        const double x=std::lerp(a.x,b.x,t), z=std::lerp(a.z,b.z,t);
        const double dx=2.04*std::lerp(a.ax,b.ax,t), dz=2.04*std::lerp(a.az,b.az,t);
        junction::Fork::Blade blade;
        assert(f.SampleBlade(x,z,dx,dz,&blade,.5));
        double h,gx,gz;
        assert(f.HeightGrad(x,z,&h,&gx,&gz));
        assert(h == blade.centre && h == height(x,z));
        for (size_t fi : {0,1}) {
            double proposed;
            assert(projection.Height(fi,x,z,&proposed) && proposed == h);
        }
        peak = std::max(peak,std::hypot(gx,gz));
        tilt = std::max(tilt,std::abs(blade.plus-blade.minus)/4.08);
        bow = std::max(bow,std::abs((blade.plus+blade.minus)*.5-h));
        return blade;
    };
    for (const auto& p : samples) sample(p,p,0);
    // First shot was stationary before a separate pass. Densely sample the
    // reverse run between the next seven poses and retrace in the other order.
    for (int i=2;i<8;++i) {
        const auto a=samples[i-1], b=samples[i];
        auto prev = sample(a,a,0);
        for (int k=1;k<=100;++k) {
            const double t = k*.01;
            auto now = sample(a,b,t), reverse = sample(b,a,1-t);
            assert(std::abs(now.centre-reverse.centre)<1e-8);
            assert(std::abs(now.plus-reverse.plus)<1e-8 && std::abs(now.minus-reverse.minus)<1e-8);
            assert(std::abs(now.centre-prev.centre)<.015);
            assert(std::abs(now.plus-prev.plus)<.025 && std::abs(now.minus-prev.minus)<.025);
            prev = now;
        }
    }
    const auto& p=samples[5];
    const auto& q=samples[7];
    oldRise=q.held-p.held;
    rise=height(q.x,q.z)-height(p.x,p.z);
    printf("Last section: recorded rise %.3f m, fork %.3f m; peak centre %.3f, tip slope %.3f, bow %.3f m\n",
           oldRise,rise,peak,tilt,bow);
    assert(oldRise > 1.39 && rise > .15 && rise < .17);
    assert(peak < .201 && tilt < .20 && bow < .11);
    // Across the entire width and the rejoin. The through road must remain unchanged.
    double worst = 0;
    for (double t=0;t<f.finish+1;t+=.125) for (int i=-32;i<=32;++i) {
        const auto pt=f.Point(t,i/32.);
        double y,gx,gz,m;
        assert(f.HeightGrad(pt.x,pt.z,&y,&gx,&gz,.025));
        worst=std::max(worst,std::hypot(gx,gz));
        if (std::abs(i)<32) assert(std::hypot(gx,gz) < .203);
        bank::Where w;
        if (bank::Height(main.surface,pt.x,pt.z,&m,&w) && main.Contains(w,pt.x,pt.z)) assert(y==m);
        if (t>=f.finish) assert(std::abs(y-pt.y)<1e-6);
    }
    printf("Peak full-width sampled slope %.4f\n",worst);
    assert(worst < .203);
    // The steep branch needs more room than the original one-metre blend.
    assert(!junction::Build(main,branch,{false,1},&f,&why) && !why.empty());
    assert(f.grade == .2); // failed builds cannot replace the last good surface
    assert(junction::Build(main,branch,{false,32},&f,&why) && f.grade < .2);
    assert(junction::Build(main,branch,{},&f,&why) && f.grade == .25);
}
static void StraightJunctions() {
    auto main = Road({{-40,0,9},{40,0,11}},10);
    auto branch = Road({{0,0,10},{0,45,6}},8);
    branch.surface.widths = {{0,8},{25,10},{45,10}};
    junction::Fork f;
    std::string why;
    assert(junction::Build(main,branch,{},&f,&why));
    assert(std::abs(f.exit-5)<1e-5);
    double y, gx, gz;
    assert(f.HeightGrad(1,5,&y,&gx,&gz,.005));
    assert(std::abs(y-10.025)<1e-6 && std::abs(gx-.025)<.002 && std::abs(gz)<.003);
    assert(f.HeightGrad(0,40,&y,&gx,&gz));
    assert(std::abs(gz+4./45)<1e-6 && std::abs(gx)<1e-7);
    assert(f.Height(4.9,40,&y) && !f.Height(5.1,40,&y));
    // Tip allowance cannot extend a centre, an end or a design footprint.
    junction::Fork::Blade blade{91,92,93};
    assert(!f.SampleBlade(3,40,2.4,0,&blade));
    assert(blade.centre==91 && blade.plus==92 && blade.minus==93);
    // Half width 5 here: the shoulder allowance (one third of the 10 m width)
    // lets a tip reach about 8.33 m from the centreline, more than either blade margin.
    assert(f.SampleBlade(3,40,2.4,0,&blade,.5));
    assert(f.SampleBlade(3,40,5.3,0,&blade,.5));
    assert(!f.SampleBlade(3,40,5.4,0,&blade,.5));
    assert(!f.SampleBlade(5.1,40,.1,0,&blade,.5));
    assert(!f.SampleBlade(0,44.5,0,.7,&blade,.5));
    assert(f.SampleBlade(2.73,40,5.6,0,&blade,.75,5.6));
    assert(!f.SampleBlade(2.74,40,5.6,0,&blade,.75,5.6));
    assert(!f.SampleBlade(0,44.5,5.5,.7,&blade,.75,5.6));
    assert(!f.Height(0,45.1,&y) && !f.Height(10,10,&y));
    assert(!f.Height(NAN,0,&y) && !f.Height(0,0,nullptr));

    // The same branch digitized in reverse attaches at its last point.
    auto reversed = Road({{0,45,6},{0,0,10}},8);
    reversed.surface.widths = {{0,10},{20,10},{45,8}};
    junction::Fork back;
    assert(junction::Build(main,reversed,{true},&back));
    for (double z=0;z<45;z+=.2) {
        double a,b;
        assert(f.Height(1,z,&a) && back.Height(1,z,&b) && std::abs(a-b)<1e-7);
    }
    // Both signs of the elevation mismatch, including a level through road.
    auto level = Road({{-40,0,10},{40,0,10}},10);
    const auto up = Road({{0,0,10},{0,45,14}},8);
    auto down = Road({{0,0,10},{0,45,6}},8);
    assert(junction::Build(level,up,{},&f));
    assert(junction::Build(level,down,{},&back));
    for (double z=0;z<45;z+=.2) {
        double a,b;
        assert(f.Height(0,z,&a) && back.Height(0,z,&b) && std::abs(a+b-20)<1e-7);
    }

    // Bank must carry through the shared edge, with no artificial flat spot.
    auto banked = Road({{-40,0,10},{0,0,10},{0,40,10}},8,{},6);
    auto spur = Road({{-10,0,10},{-10,-50,7}},6);
    assert(junction::Build(banked,spur,{},&f));
    auto edge = f.Point(f.exit,0);
    double inside, outside;
    assert(f.Height(edge.x,edge.z,&y));
    assert(f.Height(edge.x,edge.z+.02,&inside) && f.Height(edge.x,edge.z-.02,&outside));
    assert(std::abs(inside-y)>.0005 && std::abs(inside+outside-2*y)<.001);

    // Bad or ambiguous joins must not silently create an extrapolated surface.
    assert(!junction::Build(main,Road({{0,8,10},{0,50,8}},10),{},&f,&why));
    assert(!junction::Build(main,Road({{0,0,10},{0,4,8}},10),{},&f));
    assert(!junction::Build(main,Road({{0,0,10},{0,8,0}},10),{},&f));
    assert(!junction::Build(main,branch,{false,-1},&f));
    assert(!junction::Build(main,branch,{false,0,NAN},&f));
    assert(!junction::Build(main,branch,{false,0,.01},&f));
    assert(!junction::Build(main,branch,{},nullptr));
    branch.surface.widths[0].second=-1;
    assert(!junction::Build(main,branch,{},&f));
    assert(!junction::Build(main,{}, {},&f));
}

int main() {
    FlowerHill();
    StraightJunctions();
    puts("junction: all checks passed");
}
