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
        m.attachment!="none" || m.build!=dtg::kPublic.id ||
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
            !body(mount.child,2) || (mount.child!="blade" && mount.child!="moldboard")) continue;
        auto it=m.joints.find(mount.level);
        if (it==m.joints.end()) continue;
        const auto& hinge=it->second;
        if (hinge.kind=="hinge" && hinge.axis=="-00" && hinge.child==mount.parent &&
            body(hinge.parent,0) && body(hinge.child,1))
            return {range(mount.level),range(mount.keys[1])};
    }
    return {};
}

enum class Limit { None, Lift, Tilt };
struct Reading {
    uint64_t since=0,settleUntil=0;
    trial::Errors errors{};
    float tolerance=0;
    float error=0; // signed error at the largest deviation
    bool tip=false;
    Limit limit=Limit::None;
    Travel travel{};
    bool Settling(uint64_t now) const { return since && now<settleUntil; }
    bool Alert(uint64_t now) const { return since && now>=since && now-since>=250 && !Settling(now); }
    const char* Direction() const { return error<0 ? "BLADE LOW" : "BLADE HIGH"; }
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
                const Rig& rig,Travel travel) {
        Reading r{};
        r.errors=err;
        r.tolerance=tolerance;
        r.travel=travel;
        float tip=std::abs(err.plus)>=std::abs(err.minus) ? err.plus : err.minus;
        r.tip=std::abs(tip)>std::abs(err.centre);
        r.error=r.tip ? tip : err.centre;
        if (std::abs(r.error)<=tolerance) {
            initial=false; since=0; latest.store(r); return;
        }
        if (!since) { since=now; best=r.error; progress=now; }
        r.since=since;
        if (travel.measured && rig.Valid()) {
            if (std::abs(err.centre)>tolerance && rig.lift.Against(travel.lift,-err.centre))
                r.limit=Limit::Lift;
            else if (std::abs(tip)>tolerance && std::abs(err.plus-err.minus)>.01f &&
                     rig.tilt.Against(travel.tilt,err.plus-err.minus))
                r.limit=Limit::Tilt;
        }
        // The normal 250 ms timer runs throughout. Allow only the initial
        // descent from above, while closing by at least 5 mm per 250 ms.
        // Never mask an overcut, a growing error, a measured stop or a retry.
        if (initial) {
            if (now<start || now-start>=1000 || now-progress>=250 || r.error>best+.01f ||
                std::min({err.centre,err.plus,err.minus}) < -tolerance ||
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
