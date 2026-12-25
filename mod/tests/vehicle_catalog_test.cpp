#define NOMINMAX
#include "../src/vehicle_catalog.h"
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
    using namespace vehicle_catalog;
    const string workshop="account/workshop-mods/25",manual="account/mods/test";
    const string manifest="format = 2\nversion=1\n[[item]]\nid=\"dozer\"\nfile=\"machine.toml\"\n";
    std::map<string,string> files{
        {workshop+"/mod.toml",manifest},
        {workshop+"/machine.toml",R"([scripts]
step="dozer.luau"
[[body]]
name="blade"
origin=[0,1,2]
cut={face={width=7.4, height=3.25, at=[0,1,2]}}
[[joint]]
name="lift"
kind="hinge"
at=[1,2,3]
min_deg=-8
max_deg=15
[[ram]]
name="lift_ram"
joint="lift"
ask="lever.value"
[[control]]
name="lever"
kind="axis"
ends=["raise","lower"]
[[grade_hold]]
name="grade"
edge={body="blade",width=7.4,across=[1,0,0]}
)"},
        {workshop+"/dozer.luau","-- data"},
        {manual+"/mod.toml","format=2\n[[item]]\nid=\"bucket\"\nfile=\"bucket.toml\"\n"},
        {manual+"/bucket.toml","[[body]]\nname=\"bucket\"\ncut={face={width=2.15}}\n[hooks]\n"}
    };
    auto read=[&](const string& path){return files[path];};
    auto index=Scan("build",{manual,workshop,workshop},read);
    assert(index.items.size()==2 && index.unresolved.empty());
    auto blade=index.items.at("dozer"),tool=index.items.at("bucket");
    assert(blade->source=="workshop" && tool->source=="manual" && tool->file.hooks);
    assert(blade->Width()==7.4 && tool->Width()==2.15);
    assert(blade->model.axes.size()==1 && !blade->model.axes[0].seen && !vehicle_registration::Measured(blade->model));
    assert(blade->model.axes[0].first=="raise" && blade->model.axes[0].second=="lower");
    assert(index.Json().find("\"estimated_midpoint\":3.5")!=string::npos);
    assert(index.Json().find("\"height_m\":3.25")!=string::npos);
    auto seated=blade->model;
    seated.attachment="none";
    auto& lift=seated.axes[0];
    lift.Set(1,15,false);lift.Set(2,-8,false);
    assert(lift.EstimateRest());
    auto local=vehicle_registration::Record(seated,7.4f);
    lift.Clear();
    assert(vehicle_registration::Load(seated,7.4f,local,{})=="Local");
    assert(seated.axes[0].estimated && !blade->model.axes[0].seen);

    // A coupler suggestion depends on both revisions, even on a cache hit.
    Index fixtures;
    auto quick=std::make_shared<Draft>(),dig=std::make_shared<Draft>(*tool);
    const auto& p=*std::find_if(std::begin(vehicle_presets::catalog),std::end(vehicle_presets::catalog),
        [](const auto& x){return x.kind==vehicle_presets::Kind::Coupler;});
    quick->model.id=p.id;quick->model.build="8bc760ee0dcf";
    quick->model.revision=p.revision;quick->model.pinned=true;
    dig->model.id=p.tool.substr(0,p.tool.find('@'));
    dig->model.revision=p.tool.substr(p.tool.find('@')+1);
    fixtures.items.emplace(dig->model.id,dig);
    auto matches=[&]{return fixtures.Reviewed(*quick).Json().find(p.tool)!=string::npos;};
    assert(matches());
    dig->file.faces.at("bucket").width=3.2;
    assert(!matches());
    dig->file.faces.at("bucket").width=2.15;
    dig->model.revision+="changed";
    assert(!matches());
    fixtures.items.clear();
    assert(!matches());
    auto same=Scan("build",index.dirs,read,&index);
    assert(same.items==index.items && same.Json()==index.Json());
    files[workshop+"/dozer.luau"]+=" changed";
    auto changed=Scan("build",index.dirs,read,&index);
    assert(!changed.Match("dozer",blade->model.revision) && changed.items.at("bucket")==tool);
    assert(Scan("next",index.dirs,read,&index).items.at("bucket")!=tool);
    assert(Scan("build",{manual},read,&index).items.size()==1);
    files.erase(workshop+"/dozer.luau");
    assert(Scan("build",index.dirs,read,&index).unresolved.contains("dozer"));
    files[manual+"/mod.toml"]=manifest;
    assert(Scan("build",index.dirs,read).unresolved.at("dozer")=="duplicate item");
    files[manual+"/mod.toml"]+=manifest;
    assert(Scan("build",{manual},read).unresolved.at("dozer")=="duplicate item");
    string def;
    assert(vehicle_presets::Resolve({manual},"dozer",def,read)=="ambiguous");
    assert(grade_profile::Resolve("dozer",{manual},read).reason==string("ambiguous vehicle"));
    files[manual+"/mod.toml"]="format=2\n[[item]]\nid=\"bad\"\nfile=\"../bad.toml\"\n";
    assert(Scan("build",{manual},read).unresolved.contains("bad") && !files.contains(manual+"/../bad.toml"));
    if (argc>1) {
        std::vector<string> dirs;
        for (int i=1;i<argc;i++) for (const auto& dir:fs::directory_iterator(argv[i]))
            if (dir.is_directory()) dirs.push_back(dir.path().generic_string());
        auto collection=Scan("8bc760ee0dcf",dirs,[](const string& path) {
            std::ifstream input(path,std::ios::binary);
            return string(std::istreambuf_iterator<char>(input),{});
        });
        std::cout<<collection.Json();
    } else std::cout<<"PASS vehicle drafts, provenance, revision reuse, removal, duplicates and missing data\n";
}
