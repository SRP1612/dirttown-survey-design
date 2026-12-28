// In-memory Workshop replay. Only the Python collector touches Workshop files.
// Never load a DLL, evaluate Luau or simulate a live seat.
#define NOMINMAX
#include "../src/dt_game.h"
#include "../src/vehicle_catalog.h"
#include <fcntl.h>
#include <io.h>
#include <iostream>

using namespace calibration;

static const char* RoleName(Role role) {
    switch (role) {
    case Role::Boom: return "boom";
    case Role::Stick: return "stick";
    case Role::Curl: return "curl";
    case Role::Lift: return "lift";
    case Role::Tilt: return "tilt";
    case Role::Angle: return "angle";
    case Role::Pitch: return "pitch";
    default: return "-";
    }
}

int main() {
    // NUL-separated (path, raw UTF-8 text) pairs keep CRLF and revision hashes intact.
    _setmode(_fileno(stdin),_O_BINARY);
    std::vector<string> dirs;
    std::map<string,string> files;
    std::set<string> ids;
    string path, data;
    while (std::getline(std::cin,path,'\0')) {
        if (!std::getline(std::cin,data,'\0')) return 2;
        if (path=="item") {
            if (!SimpleName(data)) return 2;
            ids.insert(data);
        } else {
            if (path.ends_with("/mod.toml")) dirs.push_back(path.substr(0,path.size()-9));
            files.emplace(Lower(path),data);
        }
    }
    if (ids.empty() || dirs.empty()) return 2;
    auto read=[&](const string& key) {
        auto it=files.find(Lower(key));
        return it!=files.end() && it->second.size()<65536 ? it->second : string{};
    };
    auto scanned=vehicle_catalog::Scan(dtg::kStaging.id,dirs,read);
    std::cout<<"build\t"<<dtg::kStaging.id<<"\n";
    for (const auto& id:ids) {
        Model m;
        m.id=id;
        m.build=dtg::kStaging.id;
        m.attachment="none";
        string def;
        m.revision=vehicle_presets::Resolve(dirs,id,def,read);
        auto field=[&](const string& key,const auto& value) {
            std::cout<<id<<'\t'<<key<<'\t'<<value<<'\n';
        };
        field("revision",m.revision.empty()?"unresolved":m.revision);
        auto issue=scanned.unresolved.find(id);
        field("catalog_status",issue!=scanned.unresolved.end()?issue->second:
              scanned.items.contains(id)?"resolved":"not scanned");
        if (def.empty() || !vehicle_registration::Identified(m)) continue;
        Definition(m,def);
        auto p=grade_profile::Resolve("delivered_"+id,dirs,read);
        // Use the same exact revision and linkage check as the cab. A file
        // match is conditional on that setup still being present at the seat.
        if (vehicle_presets::ReviewedPack(id)) {
            const auto match=vehicle_presets::MatchGrade(m,m.fixedWidth);
            if (match.grade) {
                p=vehicle_presets::Tracking(*match.grade,m.fixedWidth);
                field("reviewed_grade",1);
            } else {
                p={grade_profile::Mode::Guidance,match.refusal,m.fixedWidth};
            }
        }
        field("mode",grade_profile::Label(p.mode));
        field("reason",p.reason);
        field("profile_width",p.width);
        field("profile_boom",p.excavator==grade_profile::Boom::Lift?"lift":
                             p.excavator==grade_profile::Boom::Boom?"boom":"-");
        field("profile_stick",p.stick?p.stick:"-");
        field("profile_curl",p.curl?p.curl:"-");
        field("width",m.fixedWidth);
        field("edge",m.pinned?"pinned":m.fixedBlade?"blade":m.fixedBucket?"bucket":m.fixedWidth?"other":"-");
        field("cutting_body",vehicle_presets::CuttingBody(m));
        field("controls",m.controls.size());
        for (const auto& control:m.controls) {
            string details=control.kind+"\n"+control.label;
            for (const auto& [key,value]:control.bindings) details+="\n"+key+"="+value;
            field("control."+control.name,Digest(details));
        }
        field("joints",m.joints.size());
        field("lever_only",p.leverOnly);
        field("boom_probe",vehicle_presets::BoomAxis(m,m.fixedWidth)!=nullptr);
        for (const auto& key:m.ambiguous)
            if (SimpleName(key)) field("ambiguous."+key,1);
        auto axes=[&](const string& prefix) {
            for (const auto& a:m.axes) {
                std::ostringstream value;
                value<<RoleName(UniqueRole(m,a))<<" "<<m.leverForJoint.at(a.key)
                     <<" "<<(ReversedLever(a)?"reversed":"normal")
                     <<" "<<std::setprecision(12);
                if (a.low) value<<*a.low; else value<<"?";
                value<<"..";
                if (a.high) value<<*a.high; else value<<"?";
                field(prefix+"axis."+a.key,value.str()+a.unit);
            }
        };
        axes("");
        // Try each catalog pairing using the actual installed tool revision.
        // Width on a pinned carrier is a hypothesis until measured in-game.
        for (const auto& preset:vehicle_presets::catalog) {
            if (preset.id!=id) continue;
            const string tool(preset.tool.substr(0,preset.tool.find('@')));
            if (tool!="none") {
                string attachment;
                const auto rev=vehicle_presets::Resolve(dirs,tool,attachment,read);
                m.attachment=tool+"@"+rev;
                if (m.revision==preset.revision && (rev.empty() || rev=="missing" || rev=="ambiguous"))
                    field("attachment_unresolved."+tool,rev.empty()?"missing":rev);
            } else m.attachment="none";
            const auto width=m.pinned?preset.width:m.fixedWidth;
            if (vehicle_presets::Find(m,width)!=&preset) continue;
            auto copy=m;
            if (!vehicle_registration::Restore(copy,width,vehicle_presets::Registration(m,width))) return 3;
            field("preset."+tool,width);
            if (m.pinned) {
                m.verifiedMount=true;
                m.fixedWidth=width;
                axes(tool+".");
                m.fixedWidth=0;
                m.verifiedMount=false;
            }
        }
    }
}
