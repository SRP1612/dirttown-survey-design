// Read-only blade diagnostics. No correction here is sent to the machine.
#pragma once
#include "stakeless.h"
#include "calibration.h"

namespace blade_warning {
using trial::blade_midpoint::Frame;

struct Range {
    double low=0,high=0;
    bool Valid() const { return low>=-90 && high<=90 && high-low>1; }
    bool Contains(double a) const { return a>=low-.15 && a<=high+.15; }
    bool Against(double a,double request) const {
        return (request<0 && a<=low+.1) || (request>0 && a>=high-.1);
    }
};
// Pinned loader buckets follow the lift arm, not the articulated rear frame.
// Use the loaded rig's physical lower stop, never a saved calibration or a timeout.
struct LoaderLift {
    Range range;
    unsigned parent=0,arm=0,count=0;
    static LoaderLift From(const calibration::Model& m) {
        if (!m.pinned || !dtg::ReviewedBuild(m.build) || !m.ambiguous.empty() ||
            m.revision.empty() || m.revision=="stock" || m.revision=="missing" || m.revision=="ambiguous") return {};
        for (const auto& [key,mount]:m.joints) {
            if (mount.kind!="gimbal" || mount.level.empty()) continue;
            auto j=m.joints.find(mount.level);
            auto axis=m.declared.find(mount.level);
            auto lever=m.leverForJoint.find(mount.level);
            if (j==m.joints.end() || axis==m.declared.end() ||
                lever==m.leverForJoint.end() || lever->second!="lift") continue;
            const auto& h=j->second;
            const auto& a=axis->second;
            if (h.kind!="hinge" || h.axis!="-00" || h.child!=mount.parent ||
                a.unit!="deg" || !a.low || !a.high) continue;
            auto p=m.bodies.find(h.parent), b=m.bodies.find(h.child);
            if (p==m.bodies.end() || b==m.bodies.end() || p->second==b->second ||
                unsigned(p->second)>4 || unsigned(b->second)>4) continue;
            return {{*a.low,*a.high},unsigned(p->second),unsigned(b->second),unsigned(m.bodies.size())};
        }
        return {};
    }
    bool AtStop(const Frame& base,const Frame& boom) const {
        if (!range.Valid() || !base.Orthonormal() || !boom.Orthonormal() ||
            base.across.Dot(boom.across)<.9999) return false;
        double angle=180/std::numbers::pi*std::atan2(base.up.Dot(boom.forward),base.forward.Dot(boom.forward));
        return range.Contains(angle) && range.Against(angle,-1);
    }
    bool Read(uintptr_t m) const {
        using namespace trial::blade_midpoint;
        uintptr_t definition=0,bodies=0;
        size_t n=0;
        Frame base{},boom{};
        return count && m && Layout() && dtg::Rd(m+0x1D70,&definition) && definition &&
            dtg::Rd(definition+0x28,&n) && n==count && parent<n && arm<n &&
            dtg::Rd(m+0x1D80,&bodies) && ReadBody(bodies,parent,base) &&
            ReadBody(bodies,arm,boom) && AtStop(base,boom);
    }
};

struct Travel { double lift=0,tilt=0; bool measured=false; };
struct Rig {
    Range lift,tilt;
    bool Valid() const { return lift.Valid() && tilt.Valid(); }
    Travel Measure(const Frame& cab,const Frame& arms,const Frame& blade) const {
        // Same axes as calibration::Measure. The linked level joint cancels
        // the lift rotation, so blade roll is relative to the chassis.
        if (!Valid() || !cab.Orthonormal() || !arms.Orthonormal() || !blade.Orthonormal() ||
            cab.across.Dot(arms.across)<.9999) return {};
        constexpr double deg=180/std::numbers::pi;
        double a=deg*std::atan2(cab.up.Dot(arms.forward),cab.forward.Dot(arms.forward));
        double b=-deg*std::asin(std::clamp(cab.up.Dot(blade.across),-1.,1.));
        if (!lift.Contains(a) || !tilt.Contains(b)) return {};
        return {a,b,true};
    }
    Travel Read(uintptr_t machine,const trial::Edge& e) const {
        using namespace trial::blade_midpoint;
        if (!Valid()) return {};
        uintptr_t bodies=0;
        Frame cab{},arms{},blade{};
        if (!FixedBladeBodies(machine,bodies) || !ReadBody(bodies,0,cab) ||
            !ReadBody(bodies,1,arms) || !ReadBody(bodies,2,blade) ||
            !(blade.across.Dot({e.dx,e.dy,e.dz})>.999)) return {};
        return Measure(cab,arms,blade);
    }
};

// Resolve the loaded definition once at engagement. A saved calibration,
// entered range or blade width by itself cannot establish a physical stop.
inline Rig DeclaredRig(const calibration::Model& m) {
    if (!m.fixedBlade || m.pinned || m.fixedBucket || !m.ambiguous.empty() ||
        m.attachment!="none" || !dtg::ReviewedBuild(m.build) ||
        m.revision.empty() || m.revision=="stock" || m.revision=="missing" || m.revision=="ambiguous") return {};
    auto body=[&](const std::string& name,int index) {
        auto it=m.bodies.find(name);
        return it!=m.bodies.end() && it->second==index;
    };
    auto range=[&](const std::string& key) -> Range {
        auto it=m.declared.find(key);
        if (it==m.declared.end() || it->second.unit!="deg" || !it->second.low || !it->second.high) return {};
        return {*it->second.low,*it->second.high};
    };
    for (const auto& [key,mount]:m.joints) {
        if (mount.kind!="gimbal" || mount.keys.size()!=3 ||
            mount.vectors!=std::vector<std::string>{"0+0","00-","-00"} ||
            !body(mount.child,2) || !grade_profile::BladeBody(mount.child)) continue;
        auto it=m.joints.find(mount.level);
        if (it==m.joints.end()) continue;
        const auto& hinge=it->second;
        if (hinge.kind=="hinge" && hinge.axis=="-00" && hinge.child==mount.parent &&
            body(hinge.parent,0) && body(hinge.child,1))
            return {range(mount.level),range(mount.keys[1])};
    }
    return {};
}

// Steam 27535554, stock dozer. The hydraulic step clamps the lift ram to two
// angles in the machine's spec, in degrees, and treats the last degree above
// the lower one as resting on the stop. The joint itself is in radians.
struct StockLift {
    double angle=0,low=0,high=0;
    bool measured=false;
    bool FullDown() const { return measured && angle<=low+1; }
    static StockLift At(uintptr_t machine) {
        uintptr_t spec=0;
        float joint=0,low=0,high=0;
        if (!machine || !dtg::Rd(machine+0x1090,&spec) || !spec || !dtg::Rd(machine+0x1C10,&joint) ||
            !dtg::Rd(spec+0x4BC,&low) || !dtg::Rd(spec+0x4C0,&high)) return {};
        const StockLift r{joint*180/std::numbers::pi,low,high,true};
        // One degree of slack covers the ram giving under load.
        if (!(low>=-90 && high<=90 && high-low>5 && r.angle>=low-1 && r.angle<=high+1)) return {};
        return r;
    }
    static StockLift Read(uintptr_t machine) {
        static const bool layout=dtg::Is(0x2D0746,"488b8190100000") &&
            dtg::Is(0x2D083C,"c5c259a5c0040000c5c25995bc040000") &&
            dtg::Is(0x2D0F48,"c5f810cfc4e2419988bc040000c5f82f8e101c0000");
        return dtg::g_b==&dtg::kPublic && layout ? At(machine) : StockLift{};
    }
};

enum class Limit { None, Lift, Tilt };
struct Reading {
    uint64_t since=0,settleUntil=0;
    trial::Errors errors{};   // from the design under the centre and each tip
    trial::CrownLine line{};  // how far above it S&D holds them across a crown
    float tolerance=0;
    float error=0; // signed error at the largest deviation from that line
    bool tip=false;
    float held=NAN; // height only: the lowest point of the lip, which is all the machine can put on grade
    Limit limit=Limit::None;
    Travel travel{};
    bool Settling(uint64_t now) const { return since && now<settleUntil; }
    bool Alert(uint64_t now) const { return since && now>=since && now-since>=250 && !Settling(now); }
    const char* Direction() const { return error<0 ? "BLADE LOW" : "BLADE HIGH"; }
    // How far the design falls away from a lip that cannot tilt to match it.
    float FarSide() const { return std::isfinite(held) ? std::max({errors.centre,errors.plus,errors.minus})-held : 0; }
    // The lift ram has run out with the blade still above the design, not below it.
    bool FullDown() const { return limit==Limit::Lift && line.From(errors).centre>0; }
    const char* Stop() const { return limit==Limit::Lift ? "LIFT LIMIT" : limit==Limit::Tilt ? "TILT LIMIT" : ""; }
};

struct Monitor {
    // Single machine-step writer. Publish one consistent reading to the slip
    // and recorder, including the joint travel from that same step.
    std::atomic<Reading> latest{Reading{}};
    bool initial=true;
    float best=0;
    uint64_t progress=0,since=0;
    void Lost() { initial=false; since=0; latest.store({}); }
    void Update(uint64_t start,uint64_t now,const trial::Errors& err,float tolerance,
                const Rig& rig,Travel travel,const trial::CrownLine& line={},bool fullDown=false,float held=NAN) {
        Reading r{};
        r.errors=err;
        r.line=line;
        r.tolerance=tolerance;
        r.travel=travel;
        r.held=held;
        // Judge the blade by the line it was told to follow, or by the one point a height-only machine holds.
        const auto off=std::isfinite(held) ? trial::Errors{held,held,held} : line.From(err);
        float tip=std::abs(off.plus)>=std::abs(off.minus) ? off.plus : off.minus;
        r.tip=std::abs(tip)>std::abs(off.centre);
        r.error=r.tip ? tip : off.centre;
        if (std::abs(r.error)<=tolerance) {
            initial=false; since=0; latest.store(r); return;
        }
        if (!since) { since=now; best=r.error; progress=now; }
        r.since=since;
        if (travel.measured && rig.Valid()) {
            if (std::abs(off.centre)>tolerance && rig.lift.Against(travel.lift,-off.centre))
                r.limit=Limit::Lift;
            else if (std::abs(tip)>tolerance && std::abs(off.plus-off.minus)>.01f &&
                     rig.tilt.Against(travel.tilt,off.plus-off.minus))
                r.limit=Limit::Tilt;
        } else if (fullDown && off.centre>tolerance) r.limit=Limit::Lift;
        // The normal 250 ms timer runs throughout. Allow only the initial
        // descent from above, while closing by at least 5 mm per 250 ms.
        // Never mask an overcut, a growing error, a measured stop or a retry.
        if (initial) {
            if (now<start || now-start>=1000 || now-progress>=250 || r.error>best+.01f ||
                std::min({off.centre,off.plus,off.minus}) < -tolerance ||
                r.limit!=Limit::None || r.error<0) initial=false;
            else {
                if (r.error<=best-.005f) { best=r.error; progress=now; }
                r.settleUntil=std::min(start+1000,progress+250);
            }
        }
        latest.store(r);
    }
};
} // namespace blade_warning
