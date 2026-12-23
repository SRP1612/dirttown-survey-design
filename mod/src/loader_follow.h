// Low-speed stock loader trial. The simulation step owns this state.
#pragma once
#include "stakeless.h"
#include <atomic>

namespace loader_follow {
enum class Fault {
    None, Entry, Travel, Surface, Response, Width, Roll, Gap, Crossfall,
    Gain, Timestep, Stale, Debug, ParkedMotion, Duration
};
inline const char* Reason(Fault f) {
    switch (f) {
    case Fault::Entry: return "moving at entry";
    case Fault::Travel: return "edge motion";
    case Fault::Surface: return "surface discontinuity";
    case Fault::Response: return "arm response";
    case Fault::Width: return "bucket width";
    case Fault::Roll: return "bucket roll";
    case Fault::Gap: return "height gap";
    case Fault::Crossfall: return "unequal edge clearances";
    case Fault::Gain: return "hydraulic gain";
    case Fault::Timestep: return "invalid timestep";
    case Fault::Stale: return "stale hydraulic step";
    case Fault::Debug: return "debug recording disabled";
    case Fault::ParkedMotion: return "parked bucket moved";
    case Fault::Duration: return "parked time limit";
    default: return "";
    }
}

struct Controller {
    // Published once at arming. The parked experiment never enables this.
    bool enabled=false;
    std::atomic<bool> ready{false};
    std::atomic<float> edgeSpeed{0};
    std::atomic<Fault> fault{Fault::None};
    trial::Location previous{};
    double lastTarget=0, quiet=0, neutral=0, demand=0;
    double armReference=0, noProgress=0;
    int direction=0;

    Fault Step(const trial::Run& run,const trial::Edge& anchor,const trial::Edge& edge,
               double target,double gap,double radians,double dt,float& command) {
        command=0;
        if (!(radians>=-.735 && radians<=.785)) return Fault::Response;
        const auto here=trial::CentreLocation(run,edge);
        if (!here.road) return Fault::Surface;
        if (!ready) {
            if (std::hypot(edge.x-anchor.x,edge.z-anchor.z)>.01 ||
                std::abs(edge.y-anchor.y)>.005) return Fault::Entry;
            quiet+=dt;
            if (quiet<.20) return Fault::None;
            ready=true;
        } else {
            // The hydraulic gain argument is not vehicle speed. Measure actual
            // horizontal edge travel, including steering, in simulation time.
            const double travel=std::hypot(here.x-previous.x,here.z-previous.z);
            edgeSpeed=float(travel/dt);
            if (travel>2*dt) return Fault::Travel;
            if (!previous.SameStretch(here) || std::abs(target-lastTarget)>.005+.12*travel)
                return Fault::Surface;
        }
        previous=here;
        lastTarget=target;

        // Stay armed at grade. Require a wider error to restart, and a
        // neutral interval between powered strokes, including sign changes.
        const double distance=std::abs(gap);
        if (direction && (distance<=.008 || direction*gap>=0)) {
            direction=0;
            demand=0;
            neutral=.10;
        }
        if (!direction) {
            if (neutral>0) { neutral-=dt; return Fault::None; }
            if (distance<.015) return Fault::None;
            direction=gap>0 ? -1 : 1;
            armReference=radians;
            noProgress=0;
        } else {
            // The road can rise as quickly as the edge. Watch actual arm
            // rotation rather than requiring a shrinking world-space error.
            const double progress=direction*(radians-armReference);
            if (progress<-.002) return Fault::Response;
            if (progress>=.0004) { armReference=radians; noProgress=0; }
            else if ((noProgress+=dt)>.45) return Fault::Response;
        }
        demand=std::min({.12,3*distance,demand+.6*dt});
        command=float(direction*demand);
        return Fault::None;
    }
};
} // namespace loader_follow
