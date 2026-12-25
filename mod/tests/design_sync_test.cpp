#include "../src/design_sync.h"
#include <cassert>
#include <iostream>

static void Fingerprints() {
    using namespace design_sync;
    std::vector<stake::Stick> groups[8];
    groups[0] = {{0,0,1,1,0,1},{9,0,2,2,0,2},{9,9,3,3,0,3}};
    groups[1] = {{1,2,3,4,0,1},{4,5,6,7,0,2},{7,9,8,1,0,3}};
    const auto key = [](int area,uint32_t id) { return (uint64_t(area)+1)<<32 | id; };
    Design d;
    d.banks[key(0,2)] = 5; d.banks[key(1,2)] = 6;
    d.widths[bank::RoadWidthKey(1,1,2)] = 7;
    const auto road = [&](const Design& view) { return ElementId(Identify(groups,3),view,1,false); };
    const auto pad = [&](const Design& view) { return ElementId(Identify(groups,1),view,1,true); };
    const auto was = road(d), padWas = pad(d);
    assert(was && padWas && was!=padWas && was!=ElementId(Identify(groups,3),d,0,false));
    assert(!ElementId(Identify(groups,3),d,2,false) && !ElementId(Identify(groups,3),d,8,false));

    // Another colour, storage order, tolerance and measuring grid leave it alone.
    auto other = d;
    other.banks[key(0,2)] = 9; other.radii[key(0,2)] = 20;
    other.widths[bank::RoadWidthKey(0,1,2)] = 9;
    other.loops.on[0] = true; other.loops.ids[0] = {1,2,3};
    other.paths.col[0].manual = true;
    other.trim = 20; other.tolerance = .2; other.cell = 1; other.density = 2;
    assert(road(other)==was);
    groups[0][1].mark += 1; groups[0].pop_back();
    std::reverse(groups[1].begin(),groups[1].end());
    assert(road(d)==was && pad(d)==padWas);

    // Every input that shapes this road changes it.
    const auto changed = [&](auto edit) { auto view=d; edit(view); return road(view)!=was; };
    assert(changed([](Design& v){ v.curves=false; }) && changed([](Design& v){ v.smooth=false; }));
    for (auto field : {&Design::radius,&Design::spacing,&Design::width,&Design::half,&Design::bank,
            &Design::maxBank,&Design::speed,&Design::runoff,&Design::tangent,&Design::vertical,
            &Design::length,&Design::cut,&Design::fill,&Design::reach})
        assert(changed([&](Design& v){ v.*field += .5; }));
    for (auto field : {&Design::radii,&Design::banks,&Design::grades,&Design::verticals})
        assert(changed([&](Design& v){ (v.*field)[key(1,2)] = 11; }));
    assert(changed([](Design& v){ v.widths[bank::RoadWidthKey(1,2,3)] = 8; }));
    assert(changed([](Design& v){ v.loops.on[1] = true; v.loops.ids[1] = {1,2,3}; }));
    assert(changed([](Design& v){ v.paths.col[1].manual = true; v.paths.col[1].unlinked = {2}; }));

    // Road settings never shape a pad. Its edge trim and slopes do.
    auto view = d;
    view.radius = 30; view.width = 9; view.banks[key(1,2)] = 9;
    assert(pad(view)==padWas);
    for (auto field : {&Design::trim,&Design::cut,&Design::fill,&Design::reach}) {
        view = d; view.*field += 3;
        assert(pad(view)!=padWas);
    }
    for (auto field : {&stake::Stick::x,&stake::Stick::z,&stake::Stick::mark}) {
        auto& value = groups[1][0].*field;
        const auto old = value;
        value += .01f;
        assert(road(d)!=was && pad(d)!=padWas);
        value = old;
    }
    assert(road(d)==was);
}

int main() {
    using namespace design_sync;
    Fingerprints();
    std::vector<stake::Stick> groups[8];
    auto& blue = groups[1];
    blue = {{1,2,3,4,0,7},{4,5,6,7,0,8},{7,9,8,1,0,9}};
    auto layout = Identify(groups,2);
    assert(layout.signature && layout.Has(1,8));
    std::reverse(blue.begin(),blue.end());
    blue[1].base += 1;
    assert(Identify(groups,2).signature == layout.signature);
    assert(Identify(groups,0).signature != layout.signature);
    blue[1].mark += .02f;
    assert(Identify(groups,2).signature != layout.signature);
    blue[1].id = 9;
    assert(!Identify(groups,2).signature);
    Snapshot s{"12345678",32,layout.signature,1};
    s.geometry=456;
    eg::Grid ground{0,0,1,2,2,{1,2,3,NAN}};
    s.ground=GroundId(ground);
    assert(s.ground);
    Snapshot loaded;
    eg::Grid survey;
    auto file=Attachment(s,&ground);
    assert(ReadAttachment(file,loaded,survey) && GroundId(survey)==s.ground);
    assert(!ReadAttachment(file.substr(0,file.size()-1),loaded,survey));
    assert(!ReadAttachment(file+"x",loaded,survey));
    assert(!ReadAttachment(Encode(s),loaded,survey));
    file[file.size()-8]^=1;
    assert(!ReadAttachment(file,loaded,survey));
    auto small=s;
    small.ground=0;
    assert(ReadAttachment(Attachment(small,nullptr),loaded,survey) && survey.Empty() && !loaded.ground);
    ground.y[3]=-NAN;
    assert(GroundId(ground)==s.ground);
    ground.x0++;
    assert(GroundId(ground)!=s.ground);
    ground.x0--; ground.y[3]=4;
    assert(GroundId(ground)!=s.ground && !GroundId({}));
    ground.y.assign(4,NAN);
    assert(!GroundId(ground));
    auto& d = s.view;
    d.cut=3.25; d.fill=.75; d.reach=32; d.tolerance=.11; d.cell=.75; d.density=2;
    uint64_t key = (2ull<<32) | 8;
    d.banks[key] = bank::DegToPct(24);
    d.radii[key] = 9.25;
    d.grades[key] = 0;
    d.verticals[key] = 12;
    d.widths[bank::RoadWidthKey(1,8,9)] = 4;
    assert(RoadOverrides(d).find("1 8 9 4\n")!=string::npos); // even widths keep the earlier format
    d.loops.on[1] = true;
    d.loops.ids[1] = {7,8,9};
    d.paths.col[1].manual = true;
    d.paths.col[1].chains.push_back({{7,8,9},true});
    d.radii[key+3] = 5;
    assert(!d.Matches(layout));
    d.Filter(layout);
    assert(d.Matches(layout) && d.radii.size()==1);
    Snapshot guest;
    auto bytes = Encode(s);
    assert(Decode(bytes,guest) && Encode(guest)==bytes && guest.view.Matches(layout));
    assert(guest.ground==s.ground && guest.geometry==s.geometry && guest.view.tolerance==.11);
    auto sided=s;
    sided.view.widths[bank::RoadWidthKey(1,8,9)] = bank::Sides(3,8);
    bytes=Encode(sided);
    assert(Decode(bytes,guest) && Encode(guest)==bytes && guest.view.widths==sided.view.widths);
    sided.view.widths[bank::RoadWidthKey(1,8,9)] = {4,3};
    assert(!Decode(Encode(sided),guest)); // an edge on the wrong side of the line
    bytes=Encode(s);
    auto invalid=s;
    invalid.view.cut=21;
    assert(!Decode(Encode(invalid),guest));
    assert(Settings(invalid.view)!=Settings(d) && RoadOverrides(invalid.view)==RoadOverrides(d));
    invalid=s; invalid.view.banks[key]=3;
    assert(Settings(invalid.view)==Settings(d) && RoadOverrides(invalid.view)!=RoadOverrides(d));
    for (auto field : {&Design::fill,&Design::reach,&Design::tolerance,&Design::cell,&Design::density}) {
        invalid=s; invalid.view.*field=-.01;
        assert(!Decode(Encode(invalid),guest));
    }
    invalid=s; invalid.geometry=0;
    assert(!Decode(Encode(invalid),guest));
    assert(guest.view.banks.at(key)==d.banks.at(key) && guest.view.paths.col[1]==d.paths.col[1]);
    assert(!Decode(bytes.substr(0,bytes.size()-3),guest));
    bytes[5]='!';
    assert(!Decode(bytes,guest));
    assert(!Decode(string(kMaxBytes+1,'x'),guest));
    s.view.banks[key]=101;
    assert(!Decode(Encode(s),guest));
    s.view.banks[key]=0;
    s.view.paths.col[1].unlinked={8};
    assert(!s.view.Matches(layout));
    s.code="../12345";
    assert(!Decode(Encode(s),guest));
    std::cout << "Design sync snapshot tests passed\n";
}
