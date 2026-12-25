#include "../src/design_sync.h"
#include "../src/proj.h"
#include <cassert>
#include <iostream>

namespace {

constexpr unsigned roads = 0b101;
constexpr int openRoad = 0, pad = 1, loopRoad = 2;

struct Site {
    std::vector<stake::Stick> stakes[8];
    eg::Grid ground;
};

Site SyntheticSite() {
    Site s;
    s.stakes[openRoad] = {{0,0,8,8,0,1}, {20,0,10,10,0,2}, {20,20,14,14,0,3}};
    s.stakes[pad] = {{40,0,12,12,0,1}, {46,0,12,12,0,2}, {46,4,12,12,0,3}, {40,4,12,12,0,4}};
    s.stakes[loopRoad] = {{60,0,10,10,0,1}, {90,0,10,10,0,2}, {90,25,10,10,0,3}, {60,25,10,10,0,4}};
    s.ground = {-8,-8,1,107,44,std::vector<float>(107*44,10)};
    // Bilinear interpolation needs both neighboring columns. The missing
    // samples at x=42 withhold readings throughout 41 <= x < 43.
    for (int j = 0; j < s.ground.nz; ++j)
        s.ground.y[j*s.ground.nx + 50] = std::numeric_limits<float>::quiet_NaN();
    return s;
}

uint64_t BendKey(int area, uint32_t id) { return (uint64_t(area + 1) << 32) | id; }

double Value(const design_sync::Overrides& values, uint64_t key, double fallback) {
    const auto it = values.find(key);
    return it == values.end() ? fallback : it->second;
}

// Use the shared Game stakes builders with explicit inputs on each side.
// These isolated features have no inferred ties to other roads.
struct Refitted {
    stake::Design controls;
    proj::Projection projection;
};

Refitted Refit(const Site& site, const design_sync::Design& view) {
    Refitted out;
    std::vector<bank::Surface> surfaces;
    for (int area = 0; area != 8; ++area) {
        const auto& sticks = site.stakes[area];
        stake::AddArea(out.controls,area,!(roads & (1u << area)),sticks.data(),sticks.size(),
            view.loops.on[area] ? &view.loops.ids[area] : nullptr,&view.paths.col[area]);
    }
    assert(out.controls.f.size() == 3);
    for (int f : {openRoad,loopRoad}) {
        const auto& feature = out.controls.f[f];
        const int area = feature.area;
        const auto alignment = align::Build(feature,f,[&](const stake::P& p) {
            return Value(view.radii,BendKey(area,p.id),view.radius);
        },view.spacing);
        const double fallback = bank::RoadDefaultWidth(view.widths,feature,view.width);
        const auto& pts = alignment.pts;
        std::vector<bank::Width> widths;
        for (size_t i = 1; i < pts.size(); ++i)
            widths.push_back(bank::LegSides(view.widths,area,pts[i-1].id,pts[i].id,fallback));
        if (alignment.closed && widths.size() > 1)
            widths.front() = widths.back() = bank::LegSides(view.widths,area,pts[pts.size()-2].id,pts[1].id,fallback);
        auto surface = bank::Make(alignment,[&](const align::Bend& bend) {
            return Value(view.banks,BendKey(area,bend.pi.id),view.bank);
        },view.runoff,view.tangent,nullptr,widths);
        bank::SmoothGrades(surface,view.vertical,view.length,[&](size_t bend) {
            const auto key = BendKey(area,alignment.bends.at(bend).pi.id);
            return bank::GradeChoice{Value(view.grades,key,-1),Value(view.verticals,key,-1)};
        });
        surfaces.push_back(std::move(surface));
    }
    out.projection = proj::Build(out.controls,surfaces);
    return out;
}

struct Section {
    bank::Edge left, right;
    double slope = 0;
};

Section CrossSection(const bank::Surface& s, double station, double fallback) {
    Section out;
    assert(bank::Edges(s,station,bank::WidthAt(s,station,fallback)*.5,&out.left,&out.right,&out.slope));
    return out;
}

void Near(double a, double b) { assert(std::abs(a-b) < 1e-8); }

void EqualSection(const Section& a, const Section& b) {
    Near(a.slope,b.slope);
    Near(a.left.x,b.left.x);
    Near(a.left.z,b.left.z);
    Near(a.left.y,b.left.y);
    Near(a.right.x,b.right.x);
    Near(a.right.z,b.right.z);
    Near(a.right.y,b.right.y);
}

vol::Report Quantities(const Refitted& fit, const design_sync::Design& d, const eg::Grid& ground, size_t budget) {
    const auto& p = fit.projection;
    vol::Params pr;
    pr.roadHalf = d.half;
    pr.cell = d.cell;
    pr.density = d.density;
    pr.tolerance = d.tolerance;
    pr.cutSlope = d.cut;
    pr.fillSlope = d.fill;
    pr.maxReach = d.reach;
    vol::Job job;
    job.SetExact([&](int f,double x,double z,double* y) {
        return f >= 0 && p.Height(size_t(f),x,z,y);
    });
    assert(job.Start(p.d,pr,&fit.controls,&p.sections));
    while (job.Running()) job.Step(std::cref(ground),budget);
    assert(job.Done() && job.Result().error.empty());
    return job.Result();
}

void EqualTotals(const vol::Totals& a, const vol::Totals& b) {
    Near(a.cut,b.cut);
    Near(a.fill,b.fill);
    Near(a.area,b.area);
    Near(a.cutTonnes,b.cutTonnes);
    Near(a.fillTonnes,b.fillTonnes);
    assert(a.cells == b.cells && a.missing == b.missing && a.missingBand == b.missingBand);
    assert(a.onGrade == b.onGrade && a.unfinishedCut == b.unfinishedCut && a.unfinishedFill == b.unfinishedFill);
}

void RehearseSurface() {
    const auto host = SyntheticSite();
    auto guest = SyntheticSite();
    std::swap(guest.stakes[openRoad].front(),guest.stakes[openRoad].back());
    std::swap(guest.stakes[loopRoad][0],guest.stakes[loopRoad][2]);
    guest.ground.y.assign(guest.ground.y.size(),99.f);
    const auto layout = design_sync::Identify(host.stakes,roads);
    design_sync::Snapshot sent{"12345678",32,layout.signature,4};
    auto& view = sent.view;
    view.radii[BendKey(openRoad,2)] = 5;
    view.radius = 6;
    view.banks[BendKey(openRoad,2)] = 12;
    view.bank = 5;
    view.runoff = 6;
    view.grades[BendKey(openRoad,2)] = 2;
    view.widths[bank::RoadWidthKey(openRoad,1,2)] = 6;
    view.widths[bank::RoadWidthKey(openRoad,2,3)] = 10;
    view.cut = view.fill = 0;
    view.cell = 1;
    view.density = 2;
    roadpath::SeedFromOrder(view.paths.col[openRoad],{1,2,3});
    roadpath::SeedFromOrder(view.paths.col[loopRoad],{1,2,3,4},true);
    sent.geometry = 1; // The fixture verifies geometry numerically below.
    sent.ground = design_sync::GroundId(host.ground);
    assert(sent.ground && view.Matches(layout));

    const auto wireAttachment = design_sync::Attachment(sent,&host.ground);
    design_sync::Snapshot received;
    eg::Grid sharedGround;
    assert(design_sync::Decode(design_sync::Encode(sent),received));
    const auto guestLayout = design_sync::Identify(guest.stakes,roads);
    assert(received.layout == guestLayout.signature && received.view.Matches(guestLayout));
    design_sync::Snapshot bundle;
    assert(design_sync::ReadAttachment(wireAttachment,bundle,sharedGround));
    assert(design_sync::Encode(bundle) == design_sync::Encode(received));
    assert(design_sync::GroundId(sharedGround) == sent.ground);
    assert(design_sync::GroundId(guest.ground) != sent.ground);
    auto badGround = host.ground;
    badGround.y.back() += 1;
    assert(!design_sync::ReadAttachment(design_sync::Attachment(sent,&badGround),bundle,sharedGround));
    assert(design_sync::GroundId(sharedGround) == sent.ground);

    const auto hostFit = Refit(host,view);
    const auto guestFit = Refit(guest,received.view);
    const auto& h = hostFit.projection.surf.at(0);
    const auto& g = guestFit.projection.surf.at(0);
    assert(h.cv.size() == 1 && g.cv.size() == 1 && !g.grades.empty());
    const double pc = 15, pt = pc + 5*align::kPi/2;
    Near(g.cv.front().sPC,pc);
    Near(g.cv.front().sPT,pt);
    Near(g.total,pt + 15);
    for (double st : {0.,6.,pc-3,pc,(pc+pt)/2,pt,pt+3,g.total})
        EqualSection(CrossSection(h,st,view.width),CrossSection(g,st,received.view.width));
    const auto straight = CrossSection(g,6,view.width);
    Near(straight.left.y,8.6);
    Near(straight.left.z,3);
    Near(straight.right.z,-3);
    const auto runoff = CrossSection(g,pc-3,view.width);
    Near(runoff.slope,-.06);
    Near(runoff.left.y,9.02);
    Near(runoff.right.y,9.38);
    const auto curve = CrossSection(g,(pc+pt)/2,view.width);
    Near(curve.slope,-.12);
    Near(curve.right.y-curve.left.y,.96);
    Near(std::hypot(curve.left.x-curve.right.x,curve.left.z-curve.right.z),8);
    const auto curvedStart = CrossSection(g,pc,view.width);
    Near((curvedStart.left.y+curvedStart.right.y)*.5,9.5+(1.5/(pt-pc)-.1)/4);
    const auto& hLoop = hostFit.projection.surf.at(1);
    const auto& gLoop = guestFit.projection.surf.at(1);
    assert(gLoop.closed && gLoop.cv.size() == 4);
    Near(hLoop.total,gLoop.total);
    for (double st : {0.,gLoop.total/3,gLoop.total})
        EqualSection(CrossSection(hLoop,st,view.width),CrossSection(gLoop,st,view.width));
    EqualSection(CrossSection(gLoop,0,view.width),CrossSection(gLoop,gLoop.total,view.width));

    float height = 0;
    assert(!sharedGround.Height(41.5,2,&height));
    assert(guest.ground.Height(41.5,2,&height) && height == 99);
    assert(sharedGround.Height(44.5,2,&height) && height == 10);
    const auto expected = Quantities(hostFit,view,host.ground,1024);
    const auto measured = Quantities(guestFit,received.view,sharedGround,31);
    EqualTotals(expected.total,measured.total);
    assert(measured.f.size() == 3);
    for (size_t i = 0; i < measured.f.size(); ++i) EqualTotals(expected.f[i],measured.f[i]);
    assert(measured.f[openRoad].cut > 0 && measured.f[openRoad].fill > 0);
    assert(measured.f[pad].pad && measured.f[pad].area == 24 && measured.f[pad].cut == 0);
    assert(measured.f[pad].cells == 24 && measured.f[pad].missing == 8 && measured.f[pad].unfinishedFill == 16);
    Near(measured.f[pad].fill,32);
    Near(measured.f[pad].fillTonnes,64);
    assert(measured.f[loopRoad].cells && !measured.f[loopRoad].missing);
    vol::Totals firstHost, firstGuest;
    assert(expected.Section(openRoad,0,1,&firstHost) && measured.Section(openRoad,0,1,&firstGuest));
    EqualTotals(firstHost,firstGuest);
    assert(firstGuest.cells && !firstGuest.missing);
    std::cout << "Crew geometry and original quantities passed. Pad fill " << measured.f[pad].fill
              << " m3 across " << measured.f[pad].cells-measured.f[pad].missing << " surveyed cells, "
              << measured.f[pad].missing << " missing.\n";
}

}

int main() { RehearseSurface(); }
