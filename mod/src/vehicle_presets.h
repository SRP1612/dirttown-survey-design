// Built from the installed format-2 declarations. No travel or response
// measurements are implied by a match. Local files cannot select a driver.
#pragma once
#include "vehicle_registration.h"

namespace vehicle_presets {
using namespace calibration;
template<class Reader>
inline string Resolve(const std::vector<string>& dirs,const string& id,string& definition,Reader Read) {
    string rev;
    for (const auto& dir:dirs) {
        const auto manifest=Read(dir+"/mod.toml");
        unsigned count=0;
        auto file=grade_profile::ItemFile(manifest,id,&count);
        if (count>1) {definition.clear();return "ambiguous";}
        if (!count) continue;
        if (!SimpleName(file) || !file.ends_with(".toml")) {definition.clear();return "missing";}
        if (!rev.empty()) {definition.clear();return "ambiguous";}
        definition=Read(dir+"/"+string(file));
        if (definition.empty()) return "missing";
        string_view text=manifest;
        string version;
        while (!text.empty()) {
            auto l=Line(text);
            if (l.starts_with("[")) break;
            auto v=Field(l,"version");
            if (!v.empty() && SimpleName(v)) version=v;
        }
        string script;
        auto step=grade_profile::Definition(definition).step;
        if (!step.empty()) {
            if (!SimpleName(step) || !step.ends_with(".luau")) return "missing";
            script=Read(dir+"/"+string(step));
            if (script.empty()) return "missing";
        }
        rev=version+"-"+Digest(manifest+definition+script);
    }
    return rev;
}
enum class Kind { Standard, LeverBucket, Coupler, LiftTiltOnly };
struct Preset {
    string_view id, revision, tool;
    float width;
    Kind kind=Kind::Standard;
};
inline constexpr Preset catalog[]{
    {"jk_k11_giant","11-1034978788951196449","none",7.4f,Kind::LiftTiltOnly},
    {"jk_k8","19-15241371194625315579","none",5.5f,Kind::LiftTiltOnly},
    {"jk_k8","32-14978955479029329050","none",5.5f,Kind::LiftTiltOnly},
    {"r9800_hd_standard","29-6538455964286571347","none",4.9f,Kind::LeverBucket},
    // v114 dropped the fixed buckets below, and its rock tool became a screen
    // without a cutting edge. Only the dig and grade buckets carry over.
    {"pc900lc11_test_quick","114-7542211026249265004","pc900lc11_test_dig@114-14236396730729258166",2.15f,Kind::Coupler},
    {"pc900lc11_test_quick","114-7542211026249265004","pc900lc11_test_grade@114-14115259273887382844",3.2f,Kind::Coupler},
    {"pc900lc11_default_dig","81-5277325140586993609","none",2.15f},
    {"pc900lc11_default_rock","81-3069928201840054984","none",1.96f},
    {"pc900lc11_default_grade","81-3855420559133920212","none",3.2f},
    {"pc900lc11_test_quick","81-3202158293012301224","pc900lc11_test_dig@81-16049708280087456588",2.15f,Kind::Coupler},
    {"pc900lc11_test_quick","81-3202158293012301224","pc900lc11_test_rock@81-7538482610299951673",1.96f,Kind::Coupler},
    {"pc900lc11_test_quick","81-3202158293012301224","pc900lc11_test_grade@81-4066034719066942102",3.2f,Kind::Coupler},
    {"jk_k11_giant","21-5994956421737838004","none",7.4f,Kind::LiftTiltOnly}
};
inline const Preset* Find(const Model& m,float width) {
    if (m.build!="8bc760ee0dcf" || !vehicle_registration::Matches(m,width)) return nullptr;
    for (const auto& p:catalog)
        if (m.id==p.id && m.revision==p.revision && m.attachment==p.tool &&
            m.pinned==(p.kind==Kind::Coupler) && std::abs(width-p.width)<=.01f) return &p;
    return nullptr;
}
// The K11 and K8 step scripts read lift and tilt. Angle and pitch use direct ram
// inputs, so the lever probe cannot command or verify those two ranges.
inline bool ManualOnly(const Model& m,Role role) {
    if (!m.fixedBlade || (role!=Role::Angle && role!=Role::Pitch)) return false;
    const auto* p=Find(m,m.fixedWidth);
    return p && p->kind==Kind::LiftTiltOnly;
}
inline string Registration(const Model& m,float width) {
    auto p=Find(m,width);
    if (!p) return {};
    return "SDVEH1 "+m.Key()+"\n"+std::to_string(p->width)+"\n";
}
inline int CuttingBody(const Model& m) {
    if (m.pinned || !m.fixedWidth || (!m.fixedBlade && !m.fixedBucket)) return -1;
    const auto key=m.fixedBucket?"bucket":m.bodies.contains("blade")?"blade":"moldboard";
    const auto it=m.bodies.find(key);
    return it!=m.bodies.end() && !m.ambiguous.contains(key)?it->second:-1;
}

// A local profile never chooses the lever. Only an unambiguous direct
// boom ram on a fixed shaft can be probed for closed-loop height control.
inline const Axis* BoomAxis(const Model& m,float width) {
    if (m.pinned || m.revision=="stock" || !m.fixedBucket || m.attachment!="none" ||
        !vehicle_registration::Matches(m,width) || !m.bodies.contains("bucket") ||
        !m.bodies.contains("boom") || m.ambiguous.contains("bucket") || m.ambiguous.contains("boom")) return nullptr;
    for (const auto& a:m.axes)
        if (UniqueRole(m,a)==Role::Boom) return &a;
    return nullptr;
}
} // namespace vehicle_presets
