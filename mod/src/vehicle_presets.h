// Built from the installed format-2 declarations. No travel or response
// measurements are implied by a match. Local files cannot select a driver.
#pragma once
#include "game_build.h"
#include "vehicle_registration.h"
#include "vehicle_core.h"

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
// The same for a live name. A numbered copy resolves to its item, and id becomes that item's.
template<class Reader>
inline string ResolveCopy(const std::vector<string>& dirs,string& id,string& definition,Reader Read) {
    auto rev=Resolve(dirs,id,definition,Read);
    const string item(grade_profile::CopyOf(id));
    if (!rev.empty() || item.empty()) return rev;
    rev=Resolve(dirs,item,definition,Read);
    if (!rev.empty()) id=item;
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
    if (!dtg::ReviewedBuild(m.build) || !vehicle_registration::Matches(m,width)) return nullptr;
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
inline Role D6XESweepRole(const Model& m,const Axis& a) {
    if (!D6XELinkage(m)) return Role::None;
    const auto checked=[&](const Axis& axis, const char* lever, Role role) {
        auto it=m.leverForJoint.find(axis.key);
        return it!=m.leverForJoint.end() && it->second==lever && UniqueRole(m,axis)==role;
    };
    bool lift=false,tilt=false;
    for (const auto& axis:m.axes) {
        if (axis.key=="lift") lift=checked(axis,"blade_lift",Role::Lift);
        if (axis.key=="blade_mount.tilt") tilt=checked(axis,"blade_tilt",Role::Tilt);
    }
    if (!lift || !tilt) return Role::None;
    if (a.key=="lift") return Role::Lift;
    if (a.key=="blade_mount.tilt") return Role::Tilt;
    return Role::None;
}
inline string Registration(const Model& m,float width) {
    auto p=Find(m,width);
    if (!p) return {};
    return "SDVEH1 "+m.Key()+"\n"+std::to_string(p->width)+"\n";
}
// Graders and scrapers whose own Hold Grade script was read line by line. Each entry fixes the file bytes or
// the part of them that moves the edge, plus the edge body, width and the chain of joints that carries it.
// Anything else is left to the game's own Hold Grade (hold_bridge.h), or to guidance without one.
struct Grade {
    string_view id, revision, body, linkage;
    float width;
    grade_profile::Mode mode;
    grade_profile::Checks checks;
    const char* reason;
    // The controls that drive and the ones whose movement makes the script let go of the blade.
    string_view drive, release;
    // The functions that move the edge, and the fingerprint of everything they depend on. An update that keeps
    // the fingerprint keeps the review. Empty when the script's names change with every release.
    string_view roots{}, core{};
};
inline constexpr string_view kCat24Links="front/drawbar_bank:hinge/bank_frame/height:slider/blade_lift/turntable:hinge/circle/board_tip:hinge/saddle/traverse:slider/moldboard";
inline constexpr string_view kCat24Release="blade_height blade_left blade_right slope";
// The left and right stick lifts, the paired cylinders and the hold itself.
inline constexpr string_view kCat24Roots="updateGrade pairedLift";
// The same from v39 to v46. v36 and v38 moved the blade differently.
inline constexpr string_view kCat24Core="13621274499186090633";
inline constexpr Grade grades[]{
    {"cat24m","39-16578276292075309252","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v39","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    {"cat24m_centennial","39-7290672477772999054","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v39","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    // v41 adds automatic parking after coasting to rest. Blade control, linkage and edge match v39. It calls
    // machine.signal, which public 27535554 lacks, so its script stops there and only staging can track it.
    {"cat24m","41-12024347702267257081","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v41","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    {"cat24m_centennial","41-11718039380236216805","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v41","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    // v42 changes only the automatic parking and no longer calls machine.signal, so it can run on 27535554.
    {"cat24m","42-16004812992599436230","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v42","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    {"cat24m_centennial","42-9693043373497339922","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v42","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    // v44 and v46 change the alarm switch, side shift, engine braking and parking.
    {"cat24m","46-15366042504589773154","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v46","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    {"cat24m_centennial","46-11787046724381125770","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v46","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    {"cat24m_no_ripper","46-7671124109258656177","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v46","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    {"cat24m_centennial_no_ripper","46-6041986774167255107","moldboard",kCat24Links,7.3152f,grade_profile::Mode::Full,
        {true,false,1},"reviewed grader v46","pedal front_steer",kCat24Release,kCat24Roots,kCat24Core},
    // This script skips steps until 30 ms have passed. Every release renames everything in it, so an update
    // has no fingerprint to compare and goes to the game's own Hold Grade.
    {"gh_140h_gewicht","88-17479925857716848312","blade",
        "front/drawbar_mount:gimbal/drawbar/circle:hinge/circle/tip:hinge/carrier/shift:slider/blade",3.658f,
        grade_profile::Mode::Full,{true,false,5},"reviewed grader v88","throttle steering",
        "blade_lift blade_tilt lift_left lift_right"},
    {"scraper_627f","63-11939536009698230098","bowl",
        "tractor/hitch:hinge/swivel/hitch_roll:articulation/goose/lift:hinge/rear/bowl_mount:hinge/bowl",3.16f,
        grade_profile::Mode::Elevation,{true,true,1,true},"reviewed scraper v63, height only","throttle steer","lift","step","4049790269923573380"},
    {"cat_657ng","17-3111368817321597347","grade_datum",
        "tractor/hitch:articulation/gooseneck/bowl_lift:hinge/rear_module/bowl_blade_lock:articulation/bowl_blade/grade_datum_lock:articulation/grade_datum",
        3.846f,grade_profile::Mode::Elevation,{true,true,1},"reviewed scraper v17, height only","throttle steer","bowl_ctrl","step","1302038423082603918"}
};
// The joints from the frame to a body, or nothing when more than one path leads there.
inline string Linkage(const Model& m,string body) {
    string chain=body;
    for (int i=0;i<12;++i) {
        const Joint* carrier=nullptr;
        string name;
        for (const auto& [key,j]:m.joints) {
            if (j.child!=body) continue;
            if (carrier) return {};
            carrier=&j;name=key;
        }
        if (!carrier) return chain;
        chain=carrier->parent+"/"+name+":"+carrier->kind+"/"+chain;
        body=carrier->parent;
    }
    return {};
}
struct GradeMatch {
    const Grade* grade=nullptr;
    const char* refusal=nullptr; // set only for a machine from one of the reviewed packs
    bool updated=false;          // newer files with the same reviewed blade controls
};
inline GradeMatch MatchGrade(const Model& m,float width) {
    if (m.id=="gh_140h_dozer") return {nullptr,"front blade variant: its blade levers can move the other blade"};
    const Grade* named=nullptr;
    for (const auto& g:grades) {
        if (g.id!=m.id) continue;
        if (g.revision==m.revision) {named=&g;break;}
        if (!named || (!m.core.empty() && g.core==m.core)) named=&g;
    }
    if (!named) return {};
    const auto& g=*named;
    if (!dtg::ReviewedBuild(m.build)) return {nullptr,"not reviewed on this game build"};
    const bool updated=g.revision!=m.revision;
    if (updated && (m.core.empty() || g.core!=m.core)) return {nullptr,"the blade controls changed in this version of the vehicle"};
    if (m.pinned || m.attachment!="none") return {nullptr,"an attachment is mounted or unconfirmed"};
    if (!m.ambiguous.empty() || !m.bodies.contains(string(g.body)) || Linkage(m,string(g.body))!=g.linkage)
        return {nullptr,"blade linkage differs from the reviewed vehicle"};
    if (!(std::abs(m.fixedWidth-g.width)<=.01f) || !(std::abs(width-g.width)<=.01f))
        return {nullptr,"edge width differs from the reviewed vehicle"};
    return {&g,nullptr,updated};
}
inline bool ReviewedPack(string_view id) {
    return id=="gh_140h_dozer" || std::any_of(std::begin(grades),std::end(grades),[&](const auto& g){return g.id==id;});
}
// Read once per seat. CurrentSetup checks the exact files again before every start.
template<class Reader>
inline string Core(const std::vector<string>& dirs,const string& id,Reader Read) {
    const auto g=std::find_if(std::begin(grades),std::end(grades),[&](const auto& x){return x.id==id && !x.core.empty();});
    if (g==std::end(grades)) return {};
    for (const auto& dir:dirs) {
        const auto manifest=Read(dir+"/mod.toml");
        const auto file=grade_profile::ItemFile(manifest,id);
        if (file.empty()) continue;
        const auto definition=Read(dir+"/"+string(file));
        const string step(grade_profile::Definition(definition).step);
        if (!SimpleName(step)) return {};
        return vehicle_core::Fingerprint(definition,Read(dir+"/"+step),g->roots,g->linkage,g->release);
    }
    return {};
}
// The same for a live machine name, delivered or numbered.
inline bool ReviewedName(const string& machine) {
    const auto id=Id(machine);
    return ReviewedPack(id) || ReviewedPack(grade_profile::CopyOf(id));
}
// Script patterns alone never give one of these packs automatic control, however ordinary a changed
// script looks. Only MatchGrade can, after the seat, files and setup have been checked.
inline std::optional<grade_profile::Profile> Withhold(const string& machine,float width) {
    if (!ReviewedName(machine)) return {};
    return grade_profile::Profile{grade_profile::Mode::Guidance,"this vehicle has not passed its seat, file and project checks",width};
}
// Supported: the game's own vehicles with their own tools, and dozers whose blade script S&D recognizes.
// Graders, scrapers, modded excavators and modded attachments still work as before but are labelled.
inline bool WorkInProgress(const Model& m,grade_profile::Mode mode) {
    if (m.id.empty() || m.revision.empty()) return false;
    if (m.revision=="stock") return m.attachment.find('@')!=string::npos; // only a modded tool has a version
    return mode!=grade_profile::Mode::Full || !m.fixedBlade || (m.bodies.contains("moldboard") && !m.tracked) || ReviewedPack(m.id);
}
inline bool NeedsLip(const Model& m) {
    const auto* g=MatchGrade(m,m.fixedWidth).grade;
    return g && g->checks.lip;
}
inline grade_profile::Profile Tracking(const Grade& g,float width,bool updated=false) {
    grade_profile::Profile p{g.mode,updated?"reviewed blade controls in newer vehicle files":g.reason,width};
    p.checks=g.checks;
    return p;
}
inline int CuttingBody(const Model& m) {
    if (const auto* g=MatchGrade(m,m.fixedWidth).grade) return m.bodies.at(string(g->body));
    if (m.pinned || !m.fixedWidth || (!m.fixedBlade && !m.fixedBucket)) return -1;
    const auto key=m.scoop?"scoop":m.fixedBucket?"bucket":m.bodies.contains("blade")?"blade":m.bodies.contains("lame")?"lame":"moldboard";
    const auto it=m.bodies.find(key);
    return it!=m.bodies.end() && !m.ambiguous.contains(key)?it->second:-1;
}

// A local profile never chooses the lever. Only an unambiguous direct
// boom ram on a fixed shaft can be probed for closed-loop height control.
inline const Axis* BoomAxis(const Model& m,float width) {
    if (m.pinned || m.scoop || m.revision=="stock" || !m.fixedBucket || m.attachment!="none" ||
        !vehicle_registration::Matches(m,width) || !m.bodies.contains("bucket") ||
        !m.bodies.contains("boom") || m.ambiguous.contains("bucket") || m.ambiguous.contains("boom")) return nullptr;
    for (const auto& a:m.axes)
        if (UniqueRole(m,a)==Role::Boom) return &a;
    return nullptr;
}
} // namespace vehicle_presets
