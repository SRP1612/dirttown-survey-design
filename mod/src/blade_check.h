// A short powered check for a blade that hangs under its machine, as on a grader. Its lower stop is under flat ground
// and a full slope digs a tip in, so a stop to stop sweep can never finish. Move a little in the air instead, and
// see that the lever, the joint and the live edge agree. Grants no control: a caller owns the probe and the start.
#pragma once
#include "calibration.h"
#include <limits>

namespace blade_check {
using namespace calibration;
struct Axes { const Axis* lift=nullptr; const Axis* slope=nullptr; };

// Every joint between the machine and its blade, nearest the blade first. Empty if the chain is unclear.
inline std::vector<string> Carriers(const Model& m) {
    const string blade=m.bodies.contains("moldboard")?"moldboard":"blade";
    std::vector<string> out;
    for (string body=blade;out.size()<=m.joints.size();) {
        const string* next=nullptr;
        for (const auto& [name,j]:m.joints) if (j.child==body) {
            if (next || m.ambiguous.contains(name)) return {};
            next=&name;
        }
        if (!next) return out;
        out.push_back(*next);
        body=m.joints.at(*next).parent;
    }
    return {};
}
inline Axes Find(const Model& m) {
    if (!m.fixedBlade || m.pinned || !m.fixedWidth) return {};
    Axes out;
    unsigned lifts=0,slopes=0;
    for (const auto& name:Carriers(m)) {
        const auto lever=m.leverForJoint.find(name);
        const auto axis=std::find_if(m.axes.begin(),m.axes.end(),[&](const Axis& a){return a.key==name;});
        if (lever==m.leverForJoint.end() || axis==m.axes.end() || !axis->low || !axis->high || *axis->low>=*axis->high ||
            m.ambiguous.contains(lever->second) ||
            std::count_if(m.leverForJoint.begin(),m.leverForJoint.end(),[&](auto& v){return v.second==lever->second;})!=1 ||
            std::none_of(m.controls.begin(),m.controls.end(),[&](auto& c){return c.name==lever->second && c.kind=="axis";}))
            continue;
        const auto& j=m.joints.at(name);
        const auto pair=Lower(axis->first)+"/"+Lower(axis->second);
        if (j.kind=="slider" && j.axis=="0+0" && (pair=="lower/raise" || pair=="down/up")) {++lifts;out.lift=&*axis;}
        if (j.kind=="hinge" && (j.axis=="00+" || j.axis=="00-") &&
            (pair=="right end up/left end up" || pair=="left end up/right end up")) {++slopes;out.slope=&*axis;}
    }
    return lifts==1 && slopes==1?out:Axes{};
}

// Lowest point of the edge above the live ground. Not finite if any sample is missing.
template<class Ground> double Clearance(double x,double y,double z,double dx,double dy,double dz,double width,Ground ground) {
    double low=std::numeric_limits<double>::infinity();
    for (int i=-8;i<=8;++i) {
        const double arm=width*i/16;
        double g=0;
        if (!ground(x+arm*dx,z+arm*dz,g) || !std::isfinite(g)) return std::numeric_limits<double>::quiet_NaN();
        low=std::min(low,y+arm*dy-g);
    }
    return low;
}
// The outer limits below take a 7.3 m edge down 0.41 m at most.
inline constexpr double startClear=.45, stopClear=.05;

struct Sample { double y=0, slope=0; };   // the edge's centre in metres and its cross slope in degrees
struct Test {
    // Slope will not move at the upper stop, so come down a little first. Finish level and back up.
    enum Phase { Neutral, Up, Lower, First, Second, Level, Raise, Done, Failed } phase=Neutral;
    static constexpr double drop=.10, lean=3;
    bool moving=false;
    uint64_t since=0,last=0,stable=0;
    Sample home,start,rest,top;
    double firstLean=0, secondLean=0, lowered=0, raised=0;
    const char* reason="";
    bool Lift() const { return phase==Up || phase==Lower || phase==Raise; }
    bool LiftLever() const { return phase==Neutral || Lift(); }
    // Which end of the lever to hold: -1 the first, 1 the second, 0 neither.
    int Direction() const {
        if (!moving) return 0;
        return phase==Up || phase==Raise || phase==Second?1:phase==Lower || phase==First || phase==Level?-1:0;
    }
    // The slope lever's second end lifts the edge's plus tip (1) or its minus tip (-1).
    int SlopeSign() const { return phase==Done?(secondLean>0?1:-1):0; }
    void Begin(uint64_t now,Sample s) { *this={}; since=last=stable=now; home=start=rest=s; }
    void Fail(const char* why) { phase=Failed; moving=false; reason=why; }
    void Next(uint64_t now,Sample s) {
        phase=Phase(phase+1);
        moving=phase!=Done;
        since=stable=now; start=rest=s;
    }
    void Update(uint64_t now,Sample s) {
        if (phase==Done || phase==Failed) return;
        if (!std::isfinite(s.y) || !std::isfinite(s.slope) || now<last || now-last>150) return Fail("Edge reading lost.");
        last=now;
        if (std::abs(s.y-rest.y)>.004 || std::abs(s.slope-rest.slope)>.1) { rest=s; stable=now; }
        const bool still=now-stable>=700;
        if (phase==Neutral) {
            if (now-since>5000) return Fail("The blade did not settle.");
            if (std::abs(s.slope)>2) return Fail("Level the blade first.");
            if (still) Next(now,s);
            return;
        }
        const double rise=s.y-start.y, tilt=s.slope-start.slope;
        // The part that should stay put, and the furthest the moving part may go.
        if (Lift() ? std::abs(tilt)>1 : std::abs(rise)>.15) return Fail("Another part of the blade moved.");
        if (std::abs(s.slope-home.slope)>lean+1 || s.y<home.y-drop-.05) return Fail("The blade moved too far.");
        if (moving) {
            const auto held=now-since;
            bool there=false;
            if (phase==Up) {
                if (rise<-.01) return Fail("Raise lowered the blade.");
                there=held>=400 && still;                       // the upper stop, or already on it
                if (held>8000) return Fail("The upper stop was not reached.");
            } else {
                if (phase==Lower) {
                    if (rise>.01) return Fail("Lower raised the blade.");
                    there=rise<=-drop;
                } else if (phase==Raise) {
                    if (rise<-.01) return Fail("Raise lowered the blade.");
                    there=rise>=drop*.8;
                } else if (phase==First) there=std::abs(tilt)>=lean;
                else {
                    // Both remaining slope moves go against the lean before them.
                    const double way=phase==Second?-firstLean:-secondLean;
                    if (tilt*way<0 && std::abs(tilt)>.3) return Fail("Slope moved the wrong way.");
                    const double from=s.slope-top.slope;
                    there=phase==Second?from*way>0 && std::abs(from)>=lean:from*secondLean<=0 || std::abs(from)<=.3;
                }
                if (!there && still && held>=1200) return Fail("The blade did not respond.");
                if (held>6000) return Fail("The move took too long.");
            }
            if (there) { moving=false; stable=now; rest=s; }
            return;
        }
        if (now-since>10000) return Fail("The blade did not settle.");
        if (!still) return;
        switch (phase) {
            case Lower: lowered=-rise; top=s; break;            // slope is judged from here
            case First: firstLean=tilt; break;
            case Second: secondLean=s.slope-top.slope; break;
            case Raise: raised=rise; break;
            default: break;
        }
        Next(now,s);
    }
};
// The joints read from two F8 dumps moved as far as the live edge did between them.
inline bool HeightAgrees(double jointMetres,double edgeMetres) {
    return std::abs(edgeMetres)>=.05 && std::abs(jointMetres-edgeMetres)<=.02;
}
inline bool SlopeAgrees(double jointDegrees,double edgeDegrees) {
    return std::abs(edgeDegrees)>=2 && std::abs(std::abs(jointDegrees)-std::abs(edgeDegrees))<=.5;
}
} // namespace blade_check
