// Read-only format-2 drafts. No stored report or control input is
// consulted here. The wizard overlays measurements only after identifying a seat.
#pragma once
#include "vehicle_presets.h"
#include "machine_inspector.h"

namespace vehicle_catalog {
using namespace calibration;
using evidence::Object;

inline void Point(Object& out,string_view key,string_view raw) {
    if (!raw.starts_with("[") || !raw.ends_with("]")) return;
    raw=raw.substr(1,raw.size()-2);
    Object xyz;
    for (auto axis:{"x","y","z"}) {
        auto comma=raw.find(',');
        auto value=Number(Trim(raw.substr(0,comma)));
        if (!value || (comma==raw.npos)!=(axis[0]=='z')) return;
        xyz.Add(axis,*value);
        if (comma!=raw.npos) raw.remove_prefix(comma+1);
    }
    out.Add(key,xyz);
}

struct Draft {
    Model model;
    FileData file;
    grade_profile::Profile capability;
    string source;
    Object Tool() const {
        Object tool,faces;
        tool.Add("item",model.id).Add("revision",model.revision);
        if (file.edgeWidth && SimpleName(file.edgeBody))
            tool.Add("grade_body",file.edgeBody).Add("grade_width_m",file.edgeWidth);
        for (const auto& [name,f]:file.faces) {
            Object face;
            if (f.width) face.Add("width_m",f.width);
            if (f.height) face.Add("height_m",f.height);
            if (f.thickness) face.Add("thickness_m",f.thickness);
            Point(face,"origin_m",f.origin);
            Point(face,"at_m",f.at);
            faces.Add(name,face);
        }
        return tool.Add("cut_faces",faces);
    }
    double Width() const {
        if (file.edgeWidth && SimpleName(file.edgeBody)) return file.edgeWidth;
        return file.faces.size()==1?file.faces.begin()->second.width:0;
    }
    bool Fits(double width) const {
        const auto declared=Width();
        return !declared || std::abs(declared-width)<=.01;
    }
    Object Report() const {
        Object out,axes,linkage,rams,controls;
        out.Add("source",source).Add("revision",model.revision)
           .Add("kind",file.hooks && !file.seat?"implement":file.seat?"machine":"item")
           .Add("pinned",model.pinned).Add("script_match",grade_profile::Label(capability.mode))
           .Add("reason",capability.reason);
        for (const auto& [key,j]:model.joints) {
            Object row;
            row.Add("parent",j.parent).Add("child",j.child).Add("kind",j.kind);
            Point(row,"pivot_m",j.pivot);
            linkage.Add(key,row);
        }
        for (const auto& [name,joint]:file.rams) rams.Add(name,joint);
        for (const auto& [key,a]:inspector::Axes(model,{})) {
            Object row;
            row.Add("unit",a.unit);
            if (a.low) row.Add("declared_min",*a.low);
            if (a.high) row.Add("declared_max",*a.high);
            if (a.low && a.high && *a.high>*a.low)
                row.Add("estimated_midpoint",*a.low*.5+*a.high*.5);
            auto it=model.leverForJoint.find(key);
            if (it!=model.leverForJoint.end() && !model.ambiguous.contains(it->second) &&
                !model.ambiguous.contains(key) && !model.ambiguous.contains(key.substr(0,key.find('.'))) &&
                model.declared.contains(key) && std::any_of(model.controls.begin(),model.controls.end(),
                    [&](const auto& c){return c.name==it->second && c.kind=="axis";}))
                row.Add("lever",it->second).Add("first_action",a.first).Add("second_action",a.second);
            axes.Add(key,row);
        }
        for (const auto& c:model.controls) if (!model.ambiguous.contains(c.name))
            controls.Add(c.name,Object{}.Add("kind",c.kind).Add("label",c.label).Add("defaults",inspector::Bindings(c)));
        return out.Add("joints",linkage).Add("rams",rams).Add("axes",axes)
                  .Add("controls",controls).Add("implement",Tool());
    }
};

using Entry=std::shared_ptr<const Draft>;
struct Index {
    string build;
    std::vector<string> dirs;
    std::map<string,Entry> items;
    std::map<string,string> unresolved;
    unsigned skipped=0;
    Entry Match(const string& id,const string& revision) const {
        auto it=items.find(id);
        return it!=items.end() && it->second->model.revision==revision?it->second:nullptr;
    }
    // Recompute combinations from the current set, even if a chassis is unchanged.
    Object Reviewed(const Draft& machine) const {
        Object setups;
        for (const auto& p:vehicle_presets::catalog) {
            if (p.id!=machine.model.id || p.revision!=machine.model.revision) continue;
            Model m=machine.model;
            m.attachment=p.tool;
            if (&p!=vehicle_presets::Find(m,p.width)) continue;
            if (m.pinned) {
                const auto sep=m.attachment.find('@');
                if (sep==string::npos) continue;
                auto tool=Match(m.attachment.substr(0,sep),m.attachment.substr(sep+1));
                if (!tool || !tool->Fits(p.width)) continue;
            } else if (!machine.Fits(p.width)) continue;
            setups.Add(p.tool,Object{}.Add("width_m",p.width).Add("requires_live_check",true));
        }
        return setups;
    }
    string Json(bool offline=false) const {
        Object profiles,issues;
        for (const auto& [id,p]:items)
            profiles.Add(id,p->Report().Add("reviewed_setups",Reviewed(*p)));
        for (const auto& [id,reason]:unresolved) issues.Add(id,reason);
        return Object{}.Add("schema","sd.vehicle_drafts.v1").Add("game_build",build)
            .Add("scope",offline?"offline candidates":"loaded packs").Add("source","file declarations")
            .Add("skipped",skipped).Add("profiles",profiles).Add("unresolved",issues).Json()+"\n";
    }
};

// Use the same byte-for-byte revision as saved profiles. Read each referenced
// file once per pass, including scripts shared by multiple items.
template<class Reader>
Index Scan(string build,std::vector<string> dirs,Reader read,const Index* previous=nullptr,bool offline=false) {
    Index result;
    result.build=std::move(build);
    std::sort(dirs.begin(),dirs.end());
    dirs.erase(std::unique(dirs.begin(),dirs.end()),dirs.end());
    result.dirs=std::move(dirs);
    std::map<string,string> files,owners;
    size_t total=0;
    auto get=[&](const string& path)->const string& {
        auto [it,fresh]=files.try_emplace(path);
        if (fresh && total<16*1024*1024) {
            auto bytes=read(path);
            total+=bytes.size();
            if (total<=16*1024*1024 && !bytes.empty() && bytes.size()<grade_profile::kMaxFile && bytes.find('\0')==string::npos &&
                MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(bytes.size()),nullptr,0))
                it->second=std::move(bytes);
        }
        return it->second;
    };
    for (const auto& dir:result.dirs) {
        const auto& manifest=get(dir+"/mod.toml");
        bool format=false;
        string_view lines=manifest;
        while (!lines.empty()) {
            auto line=Line(lines);
            if (line.starts_with("[")) break;
            if (Field(Trim(line.substr(0,line.find('#'))),"format")=="2") format=true;
        }
        if (!format) {++result.skipped;continue;}
        grade_profile::Items(manifest,[&](string_view name,string_view file) {
            string id(name);
            if (owners.size()>=1024 && !owners.contains(id)) {++result.skipped;return;}
            if (!owners.emplace(id,dir).second) result.unresolved[id]="duplicate item";
            else if (!SimpleName(file) || !file.ends_with(".toml")) result.unresolved[id]="invalid item file";
        });
    }
    for (const auto& [id,dir]:owners) {
        if (result.unresolved.contains(id)) continue;
        string def;
        const std::vector<string> pack{dir};
        const auto rev=vehicle_presets::Resolve(pack,id,def,get);
        if (rev.empty() || rev=="missing" || rev=="ambiguous" || def.empty()) {
            result.unresolved[id]="missing definition or script";continue;
        }
        const string source=offline?"zip":dir.find("/workshop-mods/")!=string::npos?"workshop":"manual";
        if (previous && previous->build==result.build) {
            auto old=previous->Match(id,rev);
            if (old && old->source==source) {result.items[id]=old;continue;}
        }
        auto draft=std::make_shared<Draft>();
        auto& m=draft->model;
        m.id=id;m.build=result.build;m.revision=rev;
        Definition(m,def,&draft->file);
        if (m.bodies.empty() || !m.ambiguous.empty()) {
            result.unresolved[id]="missing body or ambiguous definition";continue;
        }
        draft->source=source;
        draft->capability=grade_profile::Resolve(id,pack,get);
        result.items.emplace(id,std::move(draft));
    }
    return result;
}
} // namespace vehicle_catalog
