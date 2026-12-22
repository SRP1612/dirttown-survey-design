// Timing and travel measured from the live edge. Never deserialize this as
// control authority. A response is valid only for the current seat and tool.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vehicle_response {
inline constexpr double testInput=.14;
struct Leg {
    double speed=0, delay=0, coast=0;
    bool Valid() const {
        return speed>=.04 && speed<=2 && delay>=0 && delay<=.35 && coast>=0 && coast<=.12;
    }
};
struct Response {
    Leg up,down;
    bool Valid() const {
        return up.Valid() && down.Valid() && up.speed<=down.speed*4 && down.speed<=up.speed*4;
    }
};

// A short raise, neutral coast, short lower and second coast. Release early
// on travel, never chase a missing reading or try to recover automatically.
struct Test {
    enum Phase { Neutral, Raise, UpperStop, Lower, LowerStop, Done, Failed } phase=Neutral;
    uint64_t since=0,last=0,onset=0,stable=0;
    double base=0,start=0,release=0,anchor=0;
    Response result;
    int Direction() const {return phase==Raise?1:phase==Lower?-1:0;}
    void Begin(uint64_t now,double y) {
        *this={};since=last=stable=now;base=start=anchor=y;
    }
    void Sample(uint64_t now,double y) {
        if (phase==Failed || phase==Done) return;
        if (!(y>=base-.03 && y<=base+.38) || now<last || now-last>150 || now-since>2500) {
            phase=Failed;return;
        }
        last=now;
        if (std::abs(y-anchor)>.002) {anchor=y;stable=now;}
        const int sign=Direction();
        if (sign) {
            const double moved=sign*(y-start);
            if (moved<-.006) {phase=Failed;return;}
            if (moved>.004 && !onset) onset=now;
            if (now-since<500 && moved<.19 && !(sign<0 && y<=base+.035)) return;
            if (!onset || now<=onset+50 || moved<.025) {phase=Failed;return;}
            auto& leg=sign>0?result.up:result.down;
            leg.delay=double(onset-since)/1000;
            leg.speed=moved*1000/double(now-onset);
            if (!leg.Valid()) {phase=Failed;return;}
            release=y;
            phase=sign>0?UpperStop:LowerStop;
            since=stable=now;anchor=y;
            return;
        }
        if (now-stable<450) return;
        if (phase==Neutral && std::abs(y-base)>.004) {phase=Failed;return;}
        if (phase==UpperStop || phase==LowerStop) {
            const bool up=phase==UpperStop;
            auto& leg=up?result.up:result.down;
            const double coast=(up?1:-1)*(y-release);
            leg.coast=std::max(0.,coast);
            if (coast<-.005 || !leg.Valid() || (up && y-base<.075)) {phase=Failed;return;}
            if (!up) {phase=result.Valid()?Done:Failed;return;}
        }
        phase=phase==Neutral?Raise:Lower;
        start=y;since=now;onset=0;
    }
};

// Only used after the ordinary project, full coverage and settled-bucket
// capture checks. Gap is positive above target. Never exceed the test input.
struct Controller {
    Response response;
    double previous=0,output=0;
    uint64_t last=0,watchSince=0;
    double watchGap=0;
    bool fault=false;
    void Reset() {previous=output=0;last=watchSince=0;}
    double Demand(uint64_t now,double gap) {
        if (fault || !response.Valid() || !(gap>=-.30 && gap<=.15) ||
            (last && (now<last || now-last>200))) {
            fault=true;return 0;
        }
        const double dt=last?std::max(.001,double(now-last)/1000):.01;
        const double rate=last?(gap-previous)/dt:0;
        // Measure progress over elapsed time, independent of the frame rate.
        // A small amount of sensor noise cannot keep a stalled ram running.
        if (last && std::abs(gap-previous)>.06) {fault=true;return 0;}
        if (std::abs(output)<.02) watchSince=0;
        else {
            const double progress=std::copysign(1.,output)*(gap-watchGap);
            if (!watchSince || progress>.001) {watchSince=now;watchGap=gap;}
            else if (progress<-.02 || now-watchSince>=1000) {fault=true;return 0;}
        }
        previous=gap;last=now;
        const auto& leg=gap<0?response.up:response.down;
        // Account for the measured release distance and motion already
        // closing the gap. Stop before changing direction across the target.
        const double closing=std::max(0.,gap<0?rate:-rate);
        const double remaining=std::abs(gap)-.006-closing*(leg.delay+leg.coast/leg.speed);
        if (remaining<=0 || output*gap>0) return output=0;
        const double want=std::min(testInput,remaining*testInput/(leg.speed*.45));
        output=std::copysign(std::min(want,std::abs(output)+dt*.6),-gap);
        return output;
    }
};
} // namespace vehicle_response
