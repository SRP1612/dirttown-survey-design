// S&D controller for the machine this player drives. On the stock dozer S&D and Dirt Town Hold Grade can both stay on
// and one of them moves the blade at a time (hold_share.h). Loaders and many modded excavators follow S&D through their
// own Hold Grade (hold_bridge.h). Every other driver never captures or refreshes it.
// Outputs affect only the current machine step, including manual bucket limits.
#pragma once
#include "grade_vehicle.h"
#include "grade_profile.h"
#include "stakeless.h"
#include "blade_warning.h"
#include "vehicle_geometry.h"
#include "vehicle_response.h"
#include "loader_follow.h"
#include <mutex>

namespace contour {
using grade_vehicle::Vehicle;
using grade_vehicle::Holding;

using grade_profile::Mode;
using grade_profile::Boom;
enum class Driver { None, Dozer, Script, Guidance, Excavator, Loader, Native };
inline const char* DriverName(Driver driver) {
    switch (driver) {
    case Driver::Native: return "game hold";
    case Driver::Loader: return "stock loader test";
    case Driver::Excavator: return "stock excavator";
    case Driver::Dozer: return "stock";
    case Driver::Script: return "script";
    case Driver::Guidance: return "guidance";
    default: return "none";
    }
}
enum class Stop { None, Native, Manual, Coverage, Seat, Timeout, Pose, Centre, Pause, GraceExpired, Target, Settled, Guard, Refused };
// Wide blades need room to steer even on a road wider than the tool.
inline double BladeTipAllowance(double width) {
    return std::clamp(.30 * width, 1.25, junction::Road::kMaxTipMargin);
}
// How long a blade may stay off the surface before tracking lets go. Tracking resumes
// by itself within this time, so it stays bounded.
inline constexpr double kMinCoverageWaitS = 5, kMaxCoverageWaitS = 60;
inline std::atomic<uint64_t> coverageWaitMs{5000}; // settings_spec::Values::coverageWaitS
inline constexpr unsigned kReturnTicks = 8;
inline constexpr unsigned kTimeoutTicks = 75;
// Buckets stay armed during swings. Only scripted machines can power a return to grade.
// An armed session never supplies a cached error during a swing or manual lift.
enum class Bucket { Disabled, Manual, Outside, Ready, Tracking };
inline const char* BucketLabel(Bucket state) {
    switch (state) {
    case Bucket::Manual: return "MANUAL";
    case Bucket::Outside: return "OUTSIDE";
    case Bucket::Ready: return "READY";
    case Bucket::Tracking: return "TRACKING";
    default: return "";
    }
}
inline constexpr double kCaptureM=.15, kBreakawayM=.30;
inline double loaderCaptureCm = 60.96; // main thread, copied when arming a wheel loader
inline constexpr unsigned kSettleSteps=8, kBlendSteps=12;
// Off keeps the session armed for clearance readings but never reduces an input.
enum class Limiter { Hard, Soft, Off };
inline std::atomic<Limiter> limiter{Limiter::Hard};
inline const char* LimiterName(Limiter mode) {
    return mode==Limiter::Off ? "off" : mode==Limiter::Soft ? "soft" : "hard";
}
inline const char* LimiterName() { return LimiterName(limiter); }
// Unknown text keeps the strongest brake.
inline Limiter ParseLimiter(std::string_view name) {
    return name=="off" ? Limiter::Off : name=="soft" ? Limiter::Soft : Limiter::Hard;
}
inline Limiter NextLimiter(Limiter mode) {
    return mode==Limiter::Off ? Limiter::Soft : mode==Limiter::Soft ? Limiter::Hard : Limiter::Off;
}
enum class Coverage { None, Partial, Full };
// Who moves the stock dozer's blade while S&D and game Hold Grade are both on.
enum class Blade { SD, Idle, Game };
struct ReturnWindow {
    uint64_t lastVote=0;
    unsigned stable=0;
    trial::Location anchor, previous;
    bool haveAnchor=false;

    // Some step scripts skip machine ticks. gap is the most that may pass between two votes in a row.
    bool Fresh(uint64_t step, const trial::Location* here, double bladeWidth, unsigned gap=1) {
        if (!here) stable=0;
        if (step==lastVote) return false;
        const bool continuous=here && haveAnchor && anchor.SameStretch(*here,bladeWidth) &&
            std::hypot(here->x-anchor.x,here->z-anchor.z)<=12+bladeWidth;
        const bool consecutive=continuous && stable && step>lastVote && step-lastVote<=gap &&
            std::hypot(here->x-previous.x,here->z-previous.z)<=.35 && previous.SameStretch(*here);
        stable=continuous ? (consecutive ? stable+1 : 1) : 0;
        lastVote=step;
        if (continuous) previous=*here;
        return stable>=kReturnTicks;
    }
};
// Boom and stick together hold a steady gap along a slope. Releasing the
// stick outright on each tiny rise made it lurch from the cap to full
// speed and back, cutting a staircase. Give travel back in proportion to the
// height regained, and take it away at the same rate. Net descent therefore
// never earns travel, and the stop at grade is as firm as before.
inline constexpr double kReleasePerM=40, kReleaseStep=.05;
struct Motion {
    uint64_t tick=0;
    int direction=0;
    bool braking=false;
    double output=0, reach=1;
    // The same lever may be read repeatedly in a single vehicle step.
    // Infer closing motion from actual edge travel, never from a fixed
    // stick/curl sign: the same lever can raise the teeth at another angle.
    double Limit(uint64_t now,double value,double closing,double cap,bool hard,bool freeOpening=false) {
        if (tick==now) return output;
        const int sign=value>.065 ? 1 : value<-.065 ? -1 : 0;
        const double travel=hard ? cap : .12+.88*cap;
        if (!sign || !tick || tick+1!=now || sign!=direction || cap>=1 || (freeOpening && closing<-.0005)) braking=false;
        else if (braking) reach=std::clamp(reach-std::max(kReleasePerM*closing,-kReleaseStep),travel,1.);
        else if (closing>.0005) { braking=true; reach=travel; }
        tick=now;direction=sign;
        output=braking ? std::clamp(value,-reach,reach) : value;
        return output;
    }
};
inline double Clearance(const trial::Errors& err) {
    return std::min({err.centre,err.plus,err.minus});
}
// The same, including a crown between the centre and a tip.
inline double Clearance(const trial::Run& run,const trial::Edge& e,const trial::Errors& err) {
    return std::min(Clearance(err),trial::CrownGap(run,e));
}
// Set by hold_bridge.h. Everything but owned and lostSurface belongs to the main thread.
struct NativeHold {
    double captureM=kCaptureM;
    blade_warning::LoaderLift loaderLift;
    unsigned limitTicks=0;
    std::atomic<bool> liftLimit{false};
    void CheckLimit(bool atStop) {
        // Ignore brief touches while crossing uneven ground.
        limitTicks=atStop ? std::min(15u,limitTicks+1) : 0u;
        liftLimit=limitTicks==15;
    }
    std::atomic<bool> owned{false};       // S&D turned the game's hold on and answers it
    std::atomic<bool> lostSurface{false}; // S&D had no height for the last question
    bool leaveFirst=false;                // the operator took over, so wait for a fresh approach
    uint64_t engagedAt=0,retryAt=0,sampledAt=0;
    unsigned retries=0,refused=0;
    double gap=0;
    std::atomic<unsigned> engaged{0};
};
// Watches for a blade that is asked to move and gets no closer: at the end of its travel, stalled in soil
// or lifting the machine. Counted in machine ticks, so a paused game or a slow frame is never a stall.
inline constexpr unsigned kBlockedTicks=120;
inline constexpr double kBlockedProgressM=.005;
struct Demand { double lift, tilt; };
struct Blocked {
    double best=0;
    uint64_t since=0;
    int direction=0;
    void Reset() { direction=0; }
    bool Update(uint64_t tick,double lift,double limit) {
        const double off=std::abs(lift);
        if (!(limit>0) || off<=limit) { Reset(); return false; }
        const int sign=lift>0?1:-1;
        if (sign!=direction || off<=best-kBlockedProgressM) { direction=sign; best=off; since=tick; return false; }
        return tick-since>=kBlockedTicks;
    }
};
// A parked grader can press its blade into hard ground until the front wheels lift and it can no longer
// drive off. S&D cannot read wheel load, so watch for a blade that stays high while the machine and the
// edge both stand still. Ease it up, then hold until the machine moves on. Counted in machine ticks.
struct Ease {
    static constexpr double kHighM=.10, kProgressM=.015, kStillM=.08, kMovedM=.25, kLiftM=.02;
    static constexpr float kRaise=.05f;
    static constexpr unsigned kStillTicks=60, kRaiseTicks=90;
    enum class Phase { Cut, Raise, Hold };
    Phase phase=Phase::Cut;
    double x=0,z=0,best=0,low=0;
    uint64_t since=0;
    bool watching=false;
    void Reset() { phase=Phase::Cut; watching=false; }
    // highest is the worst point of the edge above the line S&D follows. True while S&D holds off.
    bool Update(uint64_t tick,const trial::Edge& e,double highest,const Demand& cmd) {
        if (highest<=kHighM || cmd.lift>.02) { Reset(); return false; }
        const double moved=watching ? std::hypot(e.x-x,e.z-z) : 0;
        const double tip=e.y-std::abs(e.dy)*e.width*.5;
        if (phase!=Phase::Cut) {
            if (moved>kMovedM) Reset();
            else {
                low=std::min(low,tip);
                if (phase==Phase::Raise && (tip>=low+kLiftM || tick-since>=kRaiseTicks)) phase=Phase::Hold;
                return true;
            }
        }
        if (!watching || moved>kStillM || highest<=best-kProgressM) {
            watching=true; x=e.x; z=e.z; best=highest; since=tick;
        } else if (tick-since>=kStillTicks) {
            phase=Phase::Raise; low=tip; since=tick;
            return true;
        }
        return false;
    }
};
struct Session {
    grade_profile::Checks checks; // set once, before the session is armed
    std::string releaseKey;       // a float toggle S&D must watch itself. Set once, before the session is armed
    bool easesDown=false;         // graders. Set once, before the session is armed
    Ease ease;
    std::atomic<Ease::Phase> easing{Ease::Phase::Cut}; // what the step script is told this step
    std::atomic<unsigned> eased{0};
    Blocked blocked;
    std::atomic<bool> loweringStalled{false};
    std::atomic<blade_warning::StockLift> stockLift{blade_warning::StockLift{}};
    std::shared_ptr<const trial::Run> run;
    std::atomic<size_t> chainFeature{SIZE_MAX}; // last fully covered centre, published to the frame thread
    Driver driver;
    Mode mode;
    float edgeWidth;
    const Boom boom;
    const bool excavator;
    const uintptr_t mountedTool;
    const vehicle_geometry::ToothProfile* estimatedTeeth=nullptr; // immutable reviewed geometry
    bool BucketGuide() const {
        return driver==Driver::Guidance && mode==Mode::Guidance && (mountedTool || estimatedTeeth) && run->project;
    }
    vehicle_response::Controller direct;
    std::string directKey;
    int directSign=1;
    int edgeBody=-1;
    std::atomic<uint64_t> limitedTick{0}, limitReads{0};
    std::atomic<float> downScale{1}, boomOutput{0};
    std::atomic<float> stickInput{0}, stickOutput{0}, curlInput{0}, curlOutput{0};
    std::atomic<uint64_t> boomLimited{0};
    const char *stickKey, *curlKey;
    Motion stick, curl;
    std::atomic<uint64_t> stickLimited{0}, curlLimited{0};
    std::atomic<float> gapM{0};
    std::atomic<bool> lowCentre{false};
    std::atomic<int> adjacentFace{0}; // signed by road side, 1 cut, 2 fill
    std::atomic<Coverage> coverage{Coverage::None};
    uint64_t checkedTick=0, outsideTick=0;
    double clearance=0, downCap=1, fineCap=1, closing=0;
    trial::Edge sampledEdge{};
    trial::Errors sampledErrors{};
    std::atomic<Bucket> bucket;
    // Owned by the machine step. Count distinct ticks, not calls to engaged().
    unsigned settled=0, blend=0;
    trial::Edge previous{};
    std::atomic<uint64_t> waitingTick{0}, lastLiftTick{0};
    // Scripts can query engagement many times per tick, including before a
    // manual release. Each tick gets one measurement and one coverage vote.
    std::atomic<uint64_t> tick{1}, measuredTick{0}, liftReads{0}, crossReads{0};
    uint64_t start;
    std::atomic<Stop> stopped{Stop::None};
    std::atomic<uint64_t> updates{0}, last{0}, offSince{0};
    std::atomic<unsigned> tipMisses{0}, recovered{0};
    std::atomic<uint64_t> coverageDeadlineMs{0}, observedBladeTick{0};
    ReturnWindow returning;
    std::atomic<float> inputLift{0}, inputTilt{0};
    std::atomic<float> commandedLift{0}, commandedTilt{0}; // S&D contribution only
    struct LoaderMotion {
        loader_follow::Controller follow;
        trial::Edge anchor{};
        double elapsed=0, progressAt=0, best=0;
        int direction=0;
        std::atomic<float> output{0}, lastApplied{0};
        std::atomic<float> gain{NAN}, dt{NAN}, plus{NAN}, minus{NAN}, roll{NAN};
        std::atomic<unsigned> commands{0};
    } loader;
    std::atomic<int> floatState{-1};
    NativeHold hold;
    // Stock dozer with game Hold Grade. Fixed when tracking starts.
    bool sharesHold=false, onPass=false;
    double gameOffset=0;
    std::atomic<Blade> blade{Blade::SD};
    unsigned lost=0;
    uint64_t lostTick=0;
    std::atomic<unsigned> handovers{0}, returns{0}, refusals{0};
    // Worst signed distance to the game surface at the last handover check, and
    // to the S&D road while Hold Grade has the blade. NAN when unreadable.
    std::atomic<float> holdGap{NAN}, roadGap{NAN};
    // Only the main-thread simulation tick advances the watchdog.
    unsigned idleTicks=0;
    uint64_t observed=0;
    blade_warning::Rig bladeRig;
    blade_warning::Monitor bladeWarning;
    bool OffPlane(uint64_t now,const blade_warning::Reading& reading) const {
        if (!excavator) return reading.Alert(now);
        const auto since=offSince.load();
        return since && now>=since && now-since>=250;
    }
    std::atomic<float> lift{0}, tilt{0};
    Session(std::shared_ptr<const trial::Run> r, Driver d, uint64_t now,
            Mode axes = Mode::Full, float width = 0, Boom axis = Boom::None,
            const char* arm=nullptr, const char* tool=nullptr, uintptr_t mount=0)
        : run(std::move(r)), driver(d), mode(axes), edgeWidth(width),
          boom(axis), excavator(run->project && ((axis!=Boom::None && d==Driver::Script && (axes==Mode::Elevation || axes==Mode::Limit)) ||
              (d==Driver::Excavator && axes==Mode::Limit && mount) || d==Driver::Native)), mountedTool(mount),
          stickKey(arm),curlKey(tool),bucket(excavator ? Bucket::Ready : Bucket::Disabled), start(now) {}
    const char* Status() const {
        if (limiter!=Limiter::Off && coverage!=Coverage::None && limitedTick && limitedTick+1>=tick) return "LIMIT";
        if (coverage==Coverage::Partial) return "EDGE";
        const auto state = bucket.load();
        if (mode==Mode::Limit && state==Bucket::Ready && coverage==Coverage::Full && gapM<-.005f)
            return "BELOW GRADE";
        if (mode==Mode::Limit && state==Bucket::Ready && limiter==Limiter::Off) return "GUIDE";
        return BucketLabel(state);
    }
    void Wait(Bucket phase) {
        bucket=phase;
        if (phase!=Bucket::Ready) settled=0;
        blend=0; lift=0; tilt=0; offSince=0; lastLiftTick=0;
        waitingTick=tick.load();
    }
    void Manual() {
        if (!excavator) { Cancel(Stop::Manual); return; }
        Wait(outsideTick==tick ? Bucket::Outside : Bucket::Manual);
        measuredTick=tick.load(); // a second engaged() this step cannot take over
    }
    bool Capture(const trial::Edge& edge, double gap) {
        const double distance=std::abs(gap);
        if (bucket==Bucket::Tracking && measuredTick+1==tick && distance<=kBreakawayM) return true;
        // A high return, a rapid swing through the area or an unsettled
        // bucket must never start a powered descent.
        const bool stable=settled && waitingTick+1==tick && std::hypot(edge.x-previous.x,edge.z-previous.z)<.04 &&
            std::abs(edge.y-previous.y)<.015 &&
            std::hypot(edge.dx-previous.dx,edge.dz-previous.dz)<.01;
        previous=edge;
        // A shallow overcut may recover upward, but never power down
        // from above the original capture height on a high return.
        settled=(gap>kCaptureM || gap < -kBreakawayM) ? 0 : stable ? settled+1 : 1;
        if (settled<kSettleSteps) { Wait(Bucket::Ready); return false; }
        settled=0;
        bucket=Bucket::Tracking;
        return true;
    }
    void Tick() {
        const auto completed=tick++;
        if (const auto deadline = coverageDeadlineMs.load(); deadline && GetTickCount64() >= deadline)
            Cancel(Stop::GraceExpired);
        const auto count=driver == Driver::Script && mode!=Mode::Limit ? liftReads.load() : updates.load();
        if (((excavator || BucketGuide()) && waitingTick==completed) || (coverageDeadlineMs && observedBladeTick==completed) || observed!=count) {
            observed=count; idleTicks=0;
        }
        else if (++idleTicks>=kTimeoutTicks) Cancel(Stop::Timeout);
    }
    double GraceSeconds() const {
        const auto deadline = coverageDeadlineMs.load(), now = GetTickCount64();
        return blade != Blade::Game && deadline > now && stopped == Stop::None ? (deadline - now) / 1000. : 0.;
    }
    bool HasSample() const { return updates && !coverageDeadlineMs && !tipMisses && stopped==Stop::None &&
        (!excavator || bucket==Bucket::Tracking) && (!BucketGuide() || coverage==Coverage::Full); }
    void Cancel(Stop why) {
        auto expected = Stop::None;
        stopped.compare_exchange_strong(expected,why);
    }
};
inline std::atomic<std::shared_ptr<Session>> active;
// The D6XE script never queries some live controls, including the two direct
// ram inputs. Read the same effective controls as machine.lever, even for
// those channels, before any grade callback can supply a command.
using ProbeControl = bool (*)(uintptr_t input, std::string_view key, double& value);
struct ProbeStop {
    const char* reason=nullptr;
    char key[32]{};
    double value=0;
    uint64_t at=0,refresh=0;
};
// A calibration command expires independently of the UI. Only one named
// actuator can receive it. No drive keys or latched input state are written.
struct Probe {
    const uintptr_t site,machine;
    const Driver driver;
    const std::string key;
    // Full blade scripts often read hand levers solely to release grade.
    // Their grade callbacks (1 lift, 2 tilt) actually command the rams.
    std::atomic<int> blade{0};
    double strength=.55;
    uintptr_t mount=0;
    bool fixedTool=false;
    std::atomic<uint64_t> refreshed,read{0};
    std::atomic<int> direction{0};
    std::atomic<bool> cancelled{false};
    const ProbeControl d6xeControl;
    const uint64_t started;
    std::atomic<uint64_t> selectorRead{0};
    Probe(uintptr_t where,uintptr_t who,Driver d,std::string name,uint64_t now,ProbeControl control=nullptr)
        :site(where),machine(who),driver(d),key(std::move(name)),refreshed(now),d6xeControl(control),started(now) {}

    void Cancel(const char* reason,std::string_view name={},double value=0) {
        if (cancelled) return;
        std::lock_guard lock(stopMutex);
        if (cancelled.exchange(true)) return;
        stop.reason=reason;
        stop.value=value;
        stop.at=GetTickCount64();
        stop.refresh=refreshed.load();
        const size_t count=std::min(name.size(),sizeof stop.key-1);
        for (size_t i=0;i<count;++i) {
            const char c=name[i];
            stop.key[i]=(c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' ? c : '?';
        }
        direction=0;
    }
    ProbeStop FirstStop() {
        std::lock_guard lock(stopMutex);
        return stop;
    }
    bool Command(int sign) {
        std::lock_guard lock(stopMutex);
        if (cancelled) return false;
        direction=sign;
        return true;
    }
    // Seal a completed capture before publishing any ranges.
    bool Finish() {
        std::lock_guard lock(stopMutex);
        direction=0;
        return !cancelled.exchange(true);
    }
    bool Safe(uint64_t now,std::string_view name={},double value=0) {
        if (cancelled) return false;
        uintptr_t actual=0;
        uint8_t hold=0,seat=0;
        // F8 can block a passive capture. The 250 ms command lease applies
        // from actuator selection until it is cleared, even at direction zero.
        if ((!d6xeControl || blade) && now>refreshed.load()+250) Cancel("command expired",name,value);
        else if ((mount || fixedTool) && (!grade_vehicle::Mounted(site,machine,actual) || actual!=mount))
            Cancel("mount changed or unavailable",name,value);
        else if (!dtg::Rd(machine+0x5BC+dtg::g_machShift,&hold) || hold)
            Cancel("native Hold on or unavailable",name,value);
        else if (!dtg::Rd(machine+0xCA4+dtg::g_machShift,&seat) || seat!=2)
            Cancel("seat changed or unavailable",name,value);
        return !cancelled;
    }
    bool CheckSelector(double value,bool acquire) {
        constexpr double detents[]{.31,.42,.56,.79,1.0};
        int detent=-1;
        for (int i=0;i<5;++i)
            if (std::abs(value-detents[i])<=1e-6) detent=i;
        if (detent<0) Cancel("invalid range selector","range",value);
        else {
            int unset=-1;
            if (acquire) selector.compare_exchange_strong(unset,detent);
            if (selector.load()!=detent) Cancel("range selector changed or unavailable","range",value);
        }
        return !cancelled;
    }
    bool D6XEInputs(uintptr_t input,bool acquire,double leverRange=0) {
        if (cancelled) return false;
        double value=0;
        if (!d6xeControl(input,"range",value)) Cancel("control unavailable","range");
        else if (!CheckSelector(acquire?leverRange:value,acquire) || !CheckSelector(value,false)) return false;
        for (const auto name:{"throttle","steer","blade_lift","blade_tilt","blade_angle","blade_pitch",
                              "ripper","brake","float","attach"}) {
            if (cancelled) return false;
            const std::string_view key=name;
            if (!d6xeControl(input,key,value)) Cancel("control unavailable",key);
            else if (!(std::abs(value)<=(key=="brake" || key=="float" || key=="attach" ? 0.0 : .06)))
                Cancel(key=="float"?"float enabled":"manual or invalid input",key,value);
        }
        if (acquire && !cancelled) selectorRead=GetTickCount64();
        return !cancelled;
    }
    double Input(std::string_view name,double value) {
        const auto now=GetTickCount64();
        if (!Safe(now,name,value)) return value;
        if (d6xeControl && name=="range") {
            CheckSelector(value,false);
            return value;
        }
        if (d6xeControl && name!="throttle" && name!="steer" && name!="blade_lift" &&
            name!="blade_tilt" && name!="blade_angle" && name!="float") {
            Cancel("unexpected lever",name,value);
            return value;
        }
        if (!(std::abs(value)<=(d6xeControl && name=="float"?0.0:.06))) {
            Cancel(name=="float"?"float enabled":"manual or invalid input",name,value);
            return value;
        }
        if (d6xeControl) {
            const auto axis=blade.load();
            const auto range=selectorRead.load();
            if (range && now<=range+250 && ((axis==1 && name=="blade_lift") ||
                (axis==2 && name=="blade_tilt"))) read=now;
            return value;
        }
        if (name!=key) return value;
        read=now;
        const int sign=direction.load();
        return sign && !blade && !cancelled ? sign*strength : value;
    }
private:
    std::atomic<int> selector{-1};
    std::mutex stopMutex;
    ProbeStop stop;
};
inline std::atomic<std::shared_ptr<Probe>> probe;
inline void StopProbe(const char* reason="probe stopped") {
    if (auto p=probe.exchange(nullptr)) p->Cancel(reason);
}
// ML_TICK stops in the solo site menu but ML_FRAME continues. Release on
// Escape immediately. Also cover pauses where no key was seen by counting
// rendered time without simulation progress. Bound each frame's contribution
// so a slow F8 dump or one long frame can't look like an open menu.
struct PauseGuard {
    std::atomic<bool> stepped{false};
    uint64_t previousFrame = 0;
    unsigned idleMs = 0;
    bool blocked = false;
    void Tick() { stepped.store(true); }
    void Frame(uint64_t now, bool escape, bool haveTicks) {
        if (stepped.exchange(false) || !haveTicks) {
            idleMs = 0;
            blocked = false;
        } else if (!blocked) {
            idleMs += unsigned(std::min<uint64_t>(now - previousFrame, 50));
            blocked = idleMs >= 250;
        }
        previousFrame = now;
        if (escape) blocked = true;
        if (blocked) {
            StopProbe("simulation paused");
            if (auto s = active.load()) s->Cancel(Stop::Pause);
        }
    }
};
inline std::atomic<float> tolerance{.15f}; // settings_spec::Values::offPlaneToleranceM before settings load
inline void Clear() {
    StopProbe();
    if (auto s = active.exchange(nullptr)) s->Cancel(Stop::Seat);
}
inline bool Following(uint64_t now) {
    auto s = active.load();
    return s && s->driver != Driver::Guidance && s->HasSample() &&
        (!s->loader.follow.enabled || s->loader.follow.ready) &&
        (s->driver != Driver::Script || (s->excavator ? s->lastLiftTick.load() : s->liftReads.load())) && now-s->last.load()<750;
}
inline bool Matches(const Session& s, uintptr_t m, Driver d) {
    return s.driver == d && s.run->machine == m && s.stopped == Stop::None;
}
inline bool Available(Session& s) {
    const auto m = s.run->machine;
    if (s.estimatedTeeth || s.BucketGuide() || s.driver==Driver::Native ||
        (s.driver==Driver::Script && (s.mountedTool || !s.directKey.empty()))) {
        uintptr_t actual=0;
        if (!grade_vehicle::Mounted(s.run->site,m,actual) || actual!=s.mountedTool) {
            if (s.BucketGuide()) s.coverage=Coverage::None;
            s.Cancel(Stop::Pose);return false;
        }
    }
    uint8_t native = 0, driver = 0;
    if (!dtg::Rd(m+0x5BC+dtg::g_machShift,&native) || (native && !s.sharesHold && !s.hold.owned)) { s.Cancel(Stop::Native); return false; }
    if (!dtg::Rd(m+0xCA4+dtg::g_machShift,&driver) || driver != 2) { s.Cancel(Stop::Seat); return false; }
    return s.stopped == Stop::None;
}

inline bool Calculate(const trial::Run& run, const trial::Edge& e, Demand& cmd, trial::Errors& err, trial::CrownLine* over=nullptr) {
    // No native area, hold height, tilt lock or offset. Sample the centre and
    // both tips on the same immutable project surface, including joined pads.
    if (!trial::Sample(run,e,0,&err)) return false;
    // Astride a crown the centre rides just high enough to leave the crown uncut. err stays the
    // measured difference, so the centre then reads that much above design.
    const auto line=trial::LineOver(run,e,err);
    if (over) *over=line;
    cmd = {line.centre-err.centre,double(err.plus)-err.minus};
    return std::isfinite(cmd.lift) && std::isfinite(cmd.tilt);
}
// One grade sample per step, shared by the lever, release and hold
// callbacks. Never extend a road beyond its shoulders for a bucket.
inline Coverage ReadBucket(Session& s) {
    const auto tick=s.tick.load();
    if (s.checkedTick==tick) return s.coverage.load();
    auto& edge=s.sampledEdge;
    auto& err=s.sampledErrors;
    const bool valid=s.estimatedTeeth ?
        !s.mountedTool && (s.BucketGuide() || (s.driver==Driver::Script && s.mode==Mode::Limit)) &&
            s.estimatedTeeth->Read(s.run->machine,edge) :
        trial::Pose(s.run->machine,&edge);
    // The mount check already proves the tool. Its reported edge may change width as a bucket curls.
    if (!valid || (s.driver!=Driver::Native && std::abs(edge.width-s.edgeWidth)>.01f) ||
        (s.edgeBody>=0 && !vehicle_geometry::Check(s.run->machine,s.edgeBody,edge,s.checks.lip))) {
        s.Cancel(Stop::Pose);
        s.coverage=Coverage::None;
        return Coverage::None;
    }
    Coverage coverage=Coverage::Full;
    const bool road=trial::Sample(*s.run,edge,0,&err);
    const int face=!road && s.mode==Mode::Limit ? trial::AdjacentFace(*s.run,edge,err) : 0;
    const bool changed=s.adjacentFace.exchange(face)!=face;
    if (changed) { s.stick={}; s.curl={}; s.limitedTick=0; }
    if (!road && !face) {
        double y=0;
        // Hard still protects the portion on the design. Never command
        // automatic tracking on incomplete coverage or invent tip heights.
        if (!s.BucketGuide() && s.directKey.empty() && limiter==Limiter::Hard && trial::Target(*s.run,edge.x,edge.z,&y)) {
            coverage=Coverage::Partial;
            err.centre=float(edge.y-y);
            auto tip=[&](double arm) {
                double target;
                return trial::Target(*s.run,edge.x+arm*edge.dx,edge.z+arm*edge.dz,&target)
                    ? float(edge.y+arm*edge.dy-target) : err.centre;
            };
            err.plus=tip(edge.width*.5);err.minus=tip(-edge.width*.5);
        } else coverage=Coverage::None;
    }
    if (coverage!=Coverage::Full) {
        s.outsideTick=tick;
        s.Wait(Bucket::Outside);
    }
    if (coverage==Coverage::None) {
        s.stick={}; s.curl={}; s.limitedTick=0;
        s.coverage=coverage; s.checkedTick=tick;
        return coverage;
    }
    const double crown=face ? double(err.centre) : trial::CrownGap(*s.run,edge);
    const double gap=std::min(Clearance(err),crown);
    const bool consecutive=!changed && s.checkedTick && s.checkedTick+1==tick && s.coverage==coverage;
    const double previousClosing=s.closing;
    s.closing=consecutive ? s.clearance-gap : 0;
    const auto setting=s.BucketGuide()?Limiter::Off:limiter.load();
    const bool hard=setting==Limiter::Hard;
    const double stop=hard ? .04 : .01;
    const double start=hard ? .50 : .25;
    // With a 0.25 s linear release, full input coasts for the equivalent
    // of 7.5 steps at 60 Hz. Round up and allow a reaction step on Hard.
    // Multiple rams can close together. Do not clip their combined travel.
    double lead=s.estimatedTeeth ? std::max(0.,(hard ? 9 : 8)*s.closing)
        : std::clamp((hard ? 8 : 4)*s.closing,0.,hard ? .45 : .20);
    if (s.estimatedTeeth==&vehicle_geometry::cat245b && s.closing>0) {
        // CAT v32 uses critically damped valves. For the slowest (boom)
        // zero-demand response, remaining travel is 2v/w + a/w^2.
        // Allow for rising demand as well as speed at 60 steps per second.
        constexpr double steps=60.*(.6*.9)/3.9;
        lead=2*steps*s.closing + steps*steps*std::max(0.,s.closing-previousClosing);
    }
    s.downCap=setting==Limiter::Off ? 1 : std::clamp((gap-lead-stop)/(start-stop),0.,1.);
    if (s.driver==Driver::Excavator) {
        // Feather over the last quarter of the normal braking distance only
        // at low closing speeds. Keep the same coast allowance and stop.
        // Give travel back gradually so braking itself can't cause a surge.
        const double slow=std::clamp((.003-s.closing)/.002,0.,1.);
        s.fineCap=std::min(s.downCap*(1+3*slow),consecutive ? s.fineCap+.01 : 1.);
    }
    s.downScale=float(s.downCap);
    s.checkedTick=tick; s.clearance=gap;
    s.gapM=float(gap); s.lowCentre=std::min<double>(err.centre,crown)<std::min(err.plus,err.minus);
    s.coverage=coverage;
    return coverage;
}
inline bool Measure(Session& s, Demand& cmd) {
    const auto now = GetTickCount64();
    trial::Edge edge{};
    trial::Errors err{};
    trial::CrownLine line;
    if (s.BucketGuide()) {
        // Check the actual mount even during a swing outside the design.
        if (!Available(s) || ReadBucket(s)!=Coverage::Full) return false;
        s.lift=float(-s.clearance); s.last=now; ++s.updates;
        return true;
    }
    if (s.excavator) {
        if (ReadBucket(s)!=Coverage::Full || !Available(s)) return false;
        err=s.sampledErrors;
        cmd={-s.clearance,0};
        if (!s.Capture(s.sampledEdge,s.clearance)) return false;
    } else {
        if (!trial::Pose(s.run->machine,&edge) || (s.edgeWidth && std::abs(edge.width-s.edgeWidth) > .01f) ||
            (s.edgeBody>=0 && !vehicle_geometry::Check(s.run->machine,s.edgeBody,edge,s.checks.lip))) {
            s.Cancel(Stop::Pose);
            return false;
        }
        if (!Available(s)) return false;
        const auto step=s.tick.load();
        s.observedBladeTick=step;
        const auto here=trial::CentreLocation(*s.run,edge);
        bool full=Calculate(*s.run,edge,cmd,err,&line) && (s.coverageDeadlineMs || !s.returning.haveAnchor ||
            (!here.chain && here.road!=s.returning.anchor.road) || s.returning.anchor.SameStretch(here));
        // Height alone cannot level a blade that rolls with its machine. Hold the point of the lip that
        // stands lowest over its own design, so neither end nor a crown between them is cut below grade.
        if (full && s.checks.lowestPoint) cmd={-trial::LipClearance(*s.run,edge,err),0};
        if (!full && !s.coverageDeadlineMs) {
            if (!s.returning.haveAnchor) {
                double centre;
                s.Cancel(trial::Target(*s.run,edge.x,edge.z,&centre) ? Stop::Coverage : Stop::Centre);
                return false;
            }
            s.coverageDeadlineMs = now + coverageWaitMs;
            s.returning.stable=0;
            s.blocked.Reset(); s.loweringStalled=false;
            s.ease.Reset(); s.easing=Ease::Phase::Cut;
            s.bladeWarning.Lost();
            s.offSince=0; s.lift=0; s.tilt=0;
            ++s.tipMisses;
        }
        if (const auto deadline = s.coverageDeadlineMs.load()) {
            if (now >= deadline) { s.Cancel(Stop::GraceExpired); return false; }
            if (!s.returning.Fresh(step,full ? &here : nullptr,edge.width,s.checks.stepGap)) return false;
            s.coverageDeadlineMs=0;
        }
        // A deep cut puts the ram on its lower stop until the tracks or wheels follow the blade down,
        // exactly as game Hold Grade does. Keep the demand and report the stop, or missing progress,
        // instead of disarming.
        if (s.driver==Driver::Dozer) s.stockLift=blade_warning::StockLift::Read(s.run->machine);
        if (s.driver!=Driver::Loader)
            s.loweringStalled=s.blocked.Update(step,std::min(cmd.lift,0.),std::max(.1f,tolerance.load()));
        if (s.easesDown) {
            const auto off=line.From(err);
            const bool was=s.ease.phase!=Ease::Phase::Cut;
            const bool holding=s.ease.Update(step,edge,std::max({off.centre,off.plus,off.minus}),cmd);
            if (holding && !was) ++s.eased;
            s.easing=s.ease.phase;
        }
        if (here.chain && here.road) s.chainFeature=here.road->feature;
        s.returning.anchor=here;
        s.returning.haveAnchor=true;
    }
    if (s.tipMisses.exchange(0)) ++s.recovered;
    if (s.excavator) {
        if (std::abs(cmd.lift)<=tolerance.load()) s.offSince=0;
        else if (!s.offSince) s.offSince=now;
    } else {
        s.bladeWarning.Update(s.start,now,err,tolerance.load(),s.bladeRig,s.bladeRig.Read(s.run->machine,edge),line,
            s.driver==Driver::Dozer && s.stockLift.load().FullDown(),
            s.checks.lowestPoint ? float(-cmd.lift) : NAN);
    }
    s.lift = float(cmd.lift); s.tilt = float(cmd.tilt);
    s.last = now; ++s.updates;
    return true;
}

#include "hold_share.h"
#include "hold_bridge.h"

// 8bc7 stock dozer. Inputs at the hydraulic step are machine, lift,
// two auxiliary controls, tilt, hydraulic speed and elapsed seconds.
using Hydraulics = void (*)(uintptr_t,float,float,float,float,float,float);
inline Hydraulics hydraulics = nullptr;
inline void Drive(uintptr_t m,float lift,float a,float b,float tilt,float speed,float dt) {
    {
        auto s = active.load();
        const bool shared=s && s->sharesHold && s->driver==Driver::Dozer && s->run->machine==m;
        const bool holding=(shared || blockedHold==m) && Holding(m);
        // The hold has already replaced both arguments. Read the player's levers instead.
        Levers hand{lift,tilt};
        if (holding && !RawLevers(m,hand)) hand={NAN,NAN};
        const bool neutral=std::abs(hand.lift)<=.1f && std::abs(hand.tilt)<=.1f;
        bool commanded=false;
        if (auto p=probe.load(); !s && p && p->machine==m && p->driver==Driver::Dozer) {
            uint8_t floating=0;
            if (!dtg::Rd(m+0xCCC+dtg::g_machShift,&floating) || floating ||
                !(std::max({std::abs(lift),std::abs(a),std::abs(b),std::abs(tilt)})<=.06f)) p->cancelled=true;
            if (p->key=="lift") lift=float(p->Input("lift",lift));
            if (p->key=="tilt") tilt=float(p->Input("tilt",tilt));
        } else if (s && Matches(*s,m,Driver::Dozer) && Available(*s)) {
            uint8_t floating = 0;
            const bool known=dtg::Rd(m+0xCCC+dtg::g_machShift,&floating);
            // Keep the requested inputs separate from S&D's hydraulic outputs.
            s->inputLift.store(hand.lift,std::memory_order_relaxed);
            s->inputTilt.store(hand.tilt,std::memory_order_relaxed);
            if (!known || floating || !neutral) {
                s->floatState=known ? int(floating) : -1;
                s->Cancel(Stop::Manual);
            } else {
                Demand cmd;
                commanded = holding ? Share(*s,cmd) : Measure(*s,cmd);
                if (commanded) {
                    s->lost = 0;
                    lift = float(std::clamp(10*cmd.lift,-1.,1.));
                    tilt = float(std::clamp(10*cmd.tilt,-1.,1.));
                }
                if (!holding || commanded) s->blade = Blade::SD;
            }
            s->commandedLift=commanded ? lift : 0;
            s->commandedTilt=commanded ? tilt : 0;
        }
        if (holding && !commanded) {
            // Tracking ended by itself. The hold gets the blade only within reach.
            if (shared && s->stopped!=Stop::None && s->stopped!=Stop::Seat) GateHold(*s);
            if (blockedHold==m || (shared && s->stopped==Stop::None && s->blade!=Blade::Game)) {
                auto free=[](float v) { return std::abs(v)>.1f ? v : 0.f; };
                lift=free(hand.lift); tilt=free(hand.tilt);
            }
        }
    }
    hydraulics(m,lift,a,b,tilt,speed,dt);
}

// Vehicle step scripts drive their own valves. Only the selected return sites
// inside those step methods see the S&D demand. Cab, UI, controller state
// and every other machine keep their original values.
using PushBool = void (*)(void*,int);
using PushNumber = void (*)(void*,double);
using StepData = void* (*)(void*);
inline StepData originalStep = nullptr;
inline PushBool engaged = nullptr, locked = nullptr;
inline PushNumber error = nullptr, cross = nullptr;
struct Step { uintptr_t machine=0, commands=0, input=0; };
inline bool Context(void* L, Step& step) {
    uintptr_t global=0, context=0, table=0;
    uint8_t phase=0;
    return L && dtg::Rd(uintptr_t(L)+0x18,&global) && global &&
        dtg::Rd(global+0x668,&context) && context &&
        dtg::Rd(context+0x40,&phase) && phase==2 &&
        dtg::Rd(context,&step.input) && step.input && dtg::Rd(step.input,&table) &&
        table==uintptr_t(dtg::g_ib)+(dtg::Staging() ? 0x1B6D7B0 : 0x1D4BF98) && dtg::Rd(step.input+8,&step.machine) &&
        dtg::Rd(context+8,&step.commands) && step.commands;
}
// machine.lever resolves the name through a build-specific slot on
// this step input interface. Pass the same {length, text} view to the getter.
inline bool D6XEControlLayout() {
    if (dtg::Staging()) {
        return dtg::Is(0x467761,"4c8d4c24374c8d442438ffd584c0") &&
            dtg::Is(0x1B29F0,"4c8b6908488b3a4c8b72084d8ba5701d0000") &&
            dtg::Is(0x1B2B1D,"486393c8000000498b85501e0000c5f157c9c5f25a0490");
    }
    return dtg::Is(0x42A98F,"4c8d4c24374c8d442438ffd584c0") &&
        dtg::Is(0x1D5594,"4c8b7908488b2a4c8b52084d8ba7701d0000") &&
        dtg::Is(0x1D56D7,"486396c8000000498b87501e0000c5fa5a0490");
}
inline bool D6XEControl(uintptr_t input,std::string_view key,double& value) {
    struct Name { size_t length; const char* text; };
    using ReadControl = bool (*)(uintptr_t,const Name*,double*,uint8_t*);
    uintptr_t table=0,reader=0;
    const auto base=uintptr_t(dtg::g_ib);
    if (!base || !dtg::Rd(input,&table) || table!=base+(dtg::Staging() ? 0x1B6D7B0 : 0x1D4BF98) ||
        !dtg::Rd(table+(dtg::Staging() ? 0x1C8 : 0x1B8),&reader) || reader!=base+(dtg::Staging() ? 0x1B29E0 : 0x1D5580)) return false;
    const Name name{key.size(),key.data()};
    uint8_t press=0;
    __try {
        // Lua refuses press controls in lever(). The native getter still
        // returns the value used by the D6XE hitch's attach.value channel.
        return reinterpret_cast<ReadControl>(reader)(input,&name,&value,&press) &&
            press==uint8_t(key=="attach");
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline ProbeControl releaseControl=D6XEControl; // replaced only by tests
inline bool ProbeRelease(Probe& p,const Step& step) {
    uint8_t release=0;
    if (!dtg::Rd(step.commands+0xE0,&release)) p.Cancel("grade release unavailable","hold_release");
    else if (release) p.Cancel("grade release enabled","hold_release",release);
    return !p.cancelled;
}
// machine.lever(name) has already validated its first argument. Read it
// before the result is pushed. No writes to the input table or Workshop files.
using Argument = const char* (*)(void*,int,size_t*);
inline Argument argument=nullptr;
inline PushNumber lever=nullptr;
inline double BucketInput(Session& s,std::string_view key,double value) {
    const bool boom=key==(s.boom==Boom::Lift ? "lift" : "boom");
    const bool stick=s.stickKey && key==s.stickKey;
    const bool curl=s.curlKey && key==s.curlKey;
    if (!boom && !stick && !curl) return value;
    if (!Available(s)) return value;
    if (s.mode==Mode::Limit && boom) {
        ++s.updates;s.last=GetTickCount64();s.inputLift=float(value);
    }
    if (ReadBucket(s)==Coverage::None) return value;
    if (s.mode==Mode::Limit) s.bucket=Bucket::Ready;
    const auto tick=s.tick.load();
    double result=value;
    if (boom) {
        if (s.mode!=Mode::Limit && value<-.065) s.Manual();
        result=std::max(value,-s.downCap); // raising the boom is always unrestricted
    } else {
        auto& motion=stick ? s.stick : s.curl;
        const bool first=motion.tick!=tick;
        result=motion.Limit(tick,value,s.closing,s.downCap,limiter==Limiter::Hard);
        if (first && result!=value) ++(stick ? s.stickLimited : s.curlLimited);
    }
    if (s.stopped!=Stop::None) return value;
    if (result!=value && s.limitedTick.exchange(tick)!=tick) ++s.limitReads;
    return result;
}
#include "vehicle_lever.h"
inline void Lever(void* L,double value) {
    auto s=active.load();
    Step step;
    if (auto p=probe.load(); !s && p && p->driver==Driver::Script && Context(L,step) && p->machine==step.machine) {
        size_t length=0;
        const auto key=argument(L,1,&length);
        if (!key || !length || length>159) p->Cancel("invalid lever name");
        else {
            const std::string_view name{key,length};
            if (p->d6xeControl && name=="range") {
                if (p->Safe(GetTickCount64(),name,value) && ProbeRelease(*p,step))
                    p->D6XEInputs(step.input,true,value);
            } else value=p->Input(name,value);
        }
    } else if (s && s->excavator && (std::abs(value)<=1 || !s->directKey.empty()) && Context(L,step) &&
        Matches(*s,step.machine,Driver::Script)) {
        size_t length=0;
        const auto key=argument(L,1,&length);
        if (!s->directKey.empty()) {
            uint8_t release=0;
            if (!key || length>159 || !dtg::Rd(step.commands+0xE0,&release) || release) s->Cancel(Stop::Manual);
            else value=DirectLever(*s,{key,length},value);
        } else if (key && length<=159) value=BucketInput(*s,{key,length},value);
    }
    lever(L,value);
}
inline std::shared_ptr<Session> Script(void* L) {
    auto s=active.load();
    Step step;
    if (!s || s->mode==Mode::Limit || !s->directKey.empty() || s->driver!=Driver::Script || !Context(L,step) ||
        !Matches(*s,step.machine,Driver::Script) || !Available(*s)) return {};
    uint8_t release=0;
    if (!dtg::Rd(step.commands+0xE0,&release)) { s->Cancel(Stop::Manual); return {}; }
    if (release) { s->Manual(); return {}; }
    // An unreadable toggle counts as on. Never keep driving a blade the player may have floated.
    if (double on=0; !s->releaseKey.empty() && (!releaseControl(step.input,s->releaseKey,on) || on!=0)) {
        s->Manual(); return {};
    }
    return s;
}
inline std::shared_ptr<Probe> BladeProbe(void* L) {
    auto p=probe.load();
    Step step;
    if (!p || !p->blade || !p->direction || p->cancelled || !Context(L,step) ||
        p->machine!=step.machine || active.load()) return {};
    const auto now=GetTickCount64();
    if (!p->Safe(now) || !ProbeRelease(*p,step)) return {};
    const auto read=p->read.load();
    if (!read || now>read+250) {
        const std::string_view actuator=p->d6xeControl ? (p->blade==1?"blade_lift":"blade_tilt") : std::string_view(p->key);
        p->Cancel("actuator read expired",actuator);
    }
    if (p->d6xeControl && !p->cancelled) {
        const auto range=p->selectorRead.load();
        if (!range || now>range+250) p->Cancel("range read expired","range");
        else p->D6XEInputs(step.input,false);
    }
    return p->cancelled?nullptr:p;
}
// The step script may skip engaged() entirely on float. Observe its
// let_go() immediately, even for a one-tick hand override.
inline void* Release(void* L) {
    if (auto p=probe.load(); p && p->d6xeControl) {
        Step step;
        if (Context(L,step) && p->machine==step.machine) p->Cancel("script released Hold");
    } else if (auto blade=BladeProbe(L)) blade->Cancel("script released Hold");
    if (auto s=Script(L)) s->Manual();
    return originalStep(L);
}
inline void Engaged(void* L,int value) {
    if (BladeProbe(L)) value=1;
    if (auto s=Script(L)) {
        const auto tick = s->tick.load();
        if (s->measuredTick != tick) {
            Demand cmd;
            Measure(*s,cmd);
            s->measuredTick = tick;
        }
        if (s->HasSample()) value=1;
    }
    engaged(L,value);
}
inline void Locked(void* L,int value) {
    if (auto p=BladeProbe(L)) value=p->blade==2;
    // Dozers check locked() before engaged() to decide whether a tilt
    // lever should release control. Keep that manual release available
    // during the coverage wait. Engaged, Error and Cross require fresh coverage.
    if (auto s=Script(L); s && s->mode == Mode::Full) value=1;
    locked(L,value);
}
inline void Error(void* L,double value) {
    if (auto p=BladeProbe(L)) value=p->blade==1 ? .05*p->direction.load() : 0;
    if (auto s=Script(L); s && s->measuredTick == s->tick && s->HasSample()) {
        const auto easing=s->easing.load();
        value=easing==Ease::Phase::Raise ? Ease::kRaise : easing==Ease::Phase::Hold ? 0 : s->lift.load();
        if (s->excavator) {
            const auto tick=s->tick.load();
            if (s->lastLiftTick.exchange(tick)!=tick && s->blend<kBlendSteps) ++s->blend;
            value*=double(s->blend)/kBlendSteps;
        }
        ++s->liftReads;
    }
    error(L,value);
}
inline void Cross(void* L,double value) {
    if (auto p=BladeProbe(L)) value=p->blade==2 ? .05*p->direction.load() : 0;
    if (auto s=Script(L); s && s->mode == Mode::Full && s->measuredTick == s->tick && s->HasSample()) {
        value=s->easing==Ease::Phase::Cut ? s->tilt.load() : 0;
        ++s->crossReads;
    }
    cross(L,value);
}
// The stock excavator builds a five-float demand after
// input smoothing. Limit a private copy at the hydraulic step. Do not
// modify the cab controls, game Hold Grade, or the actuator's saved state.
struct ExcavatorDemand { float boom, stick, curl, slew, auxiliary; };
static_assert(sizeof(ExcavatorDemand)==20);
// Preserve a common fraction of a small combined input. Fade in with
// the second lever and out as the strongest lever leaves fine control.
// A free lever (lift, reversal or opening stroke) always keeps its travel.
inline float FineTravel(const Session& s,const ExcavatorDemand& hand) {
    if (s.fineCap<=s.downCap || s.downCap>=1) return 0;
    const float b=std::abs(hand.boom), a=std::abs(hand.stick), c=std::abs(hand.curl);
    const float peak=std::max({b,a,c});
    const float second=b+a+c-peak-std::min({b,a,c});
    if (second<=.04f || peak>=.50f) return 0;
    const float mix=std::min({1.f,(second-.04f)/.04f,(.50f-peak)/.25f});
    return std::min(1.f,float(s.downCap+mix*(s.fineCap-s.downCap))/peak);
}
using ExcavatorStep = void (*)(uintptr_t,const ExcavatorDemand*,float,float);
inline ExcavatorStep excavatorStep=nullptr;

inline bool SameBucket(uintptr_t machine,uintptr_t tool) {
    // Check the tool interface and its carrier on every step.
    const auto owner = dtg::Staging() ? 0x1060 : 0x1050;
    uintptr_t iface=0,carrier=0;
    return machine && tool && dtg::Rd(machine+owner+16,&iface) && iface==tool+owner+8 &&
        dtg::Rd(tool+owner,&carrier) && carrier==machine;
}
inline void DriveExcavator(uintptr_t m,const ExcavatorDemand* demand,float power,float dt) {
    ExcavatorDemand out{};
    auto s=active.load();
    if (s && s->excavator && Matches(*s,m,Driver::Excavator) && Available(*s)) {
        if (!SameBucket(m,s->mountedTool) || !demand || !(std::abs(demand->boom)<=1 &&
            std::abs(demand->stick)<=1 && std::abs(demand->curl)<=1)) {
            s->Cancel(Stop::Pose);
        } else {
            const auto tick=s->tick.load();
            const bool fresh=s->checkedTick!=tick;
            const auto coverage=ReadBucket(*s);
            if (fresh && s->stopped==Stop::None) {
                ++s->updates;
                s->last=GetTickCount64();
            }
            const auto* hand=demand;
            if (coverage!=Coverage::None && s->stopped==Stop::None) {
                out=*demand;
                if (coverage==Coverage::Full) s->bucket=Bucket::Ready;
                const float fraction=coverage==Coverage::Full ? FineTravel(*s,*demand) : 0;
                const float down=std::max(float(s->downCap),-out.boom*fraction);
                out.boom=std::max(out.boom,-down);
                s->downScale=down;
                if (fresh && out.boom!=demand->boom) ++s->boomLimited;
                auto brake=[&](Motion& motion,float input,std::atomic<uint64_t>& count) {
                    // A second call in a tick may carry a new input. Never
                    // replay a previous value over a release or reversal.
                    if (motion.tick==tick && (!motion.braking || motion.direction*input<=0)) return input;
                    // Restore immediate release on an opening stroke. Keep the
                    // anti-lurch ramp when lifting and pulling together on a slope.
                    const float limited=float(motion.Limit(tick,input,s->closing,s->downCap,
                        limiter==Limiter::Hard,demand->boom<=.065f));
                    const float v=std::abs(limited)<std::abs(input)
                        ? std::copysign(std::max(std::abs(limited),std::abs(input)*fraction),input) : input;
                    if (fresh && v!=input) ++count;
                    return v;
                };
                out.stick=brake(s->stick,out.stick,s->stickLimited);
                out.curl=brake(s->curl,out.curl,s->curlLimited);
                if ((out.boom!=demand->boom || out.stick!=demand->stick || out.curl!=demand->curl) &&
                    s->stopped==Stop::None) {
                    if (s->limitedTick.exchange(tick)!=tick) ++s->limitReads;
                    demand=&out;
                }
            }
            if (s->stopped==Stop::None) {
                s->inputLift=hand->boom; s->boomOutput=demand->boom;
                s->stickInput=hand->stick; s->stickOutput=demand->stick;
                s->curlInput=hand->curl; s->curlOutput=demand->curl;
            }
        }
    }
    excavatorStep(m,demand,power,dt);
}
inline bool ExcavatorLayout() {
    if (dtg::Staging()) {
        return grade_vehicle::MountLayout() && dtg::Is(0x337895,"4881e968100000488b8170100000") &&
            dtg::Is(0x319C7C,"c4c17a104e08") && dtg::Is(0x319C00,"c4c17a104e0c") &&
            dtg::Is(0x319CBA,"c4c17a10561cc5fa119c2470010000") &&
            dtg::Is(0x319CFD,"c5e814d0c5f810c6c5f813942474010000c4c17a105618") &&
            dtg::Is(0x319D26,"c5fa1184247c010000") && dtg::Is(0x319D54,"c57a119c2480010000") &&
            dtg::Is(0x31A248,"c4c17a105640488b9424e8000000c57811c34889d9488dbc2420010000") &&
            dtg::Is(0x310410,"4157415641554154555756534881ec78060000");
    }
    return grade_vehicle::MountLayout() && dtg::Is(0x313AE5,"4881e958100000488b8160100000") &&
        dtg::Is(0x2F97C9,"c4c17a104e08") && dtg::Is(0x2F974D,"c4c17a104e0c") &&
        dtg::Is(0x2F980A,"c4c17a10561cc5fa11a42480010000") &&
        dtg::Is(0x2F984D,"c5e814d0c57811c8c5f813942484010000c4c17a105618") &&
        dtg::Is(0x2F9876,"c5fa1184248c010000") && dtg::Is(0x2F98A4,"c57a11ac2490010000") &&
        dtg::Is(0x2F9DA4,"c4c17a10563c488b9424a0000000c5f810df4889d9488dbc2450010000") &&
        dtg::Is(0x2EA690,"4157415641554154555756534881ecb8060000");
}
inline bool Supported() {
    return trial::Supported();
}
inline Driver Detect(uintptr_t m) {
    uintptr_t table=0, pose=0;
    if (!Supported() || !m ||
        !dtg::Rd(m,&table) || !table || !dtg::Rd(table+dtg::g_b->poseSlot,&pose)) return Driver::None;
    const auto base = uintptr_t(dtg::g_ib);
    if (dtg::Staging()) {
        if (table==base+0x1D20EB0 && pose==base+0x2FC9E0 &&
            dtg::Is(0x2FC9E0,"5756534881ec900000004889ce488d5c245f488d89701000004889d7") &&
            ExcavatorLayout()) return Driver::Excavator;
        if (pose==base+0x1A2FB60 && table==base+0x1D1DFB0 &&
            dtg::Is(0x1A2FB60,"5756534883ec70488d5c243f4889ce")) return Driver::Dozer;
        if (table==base+0x1D1CB60 && pose==base+0x1C2DE0 && dtg::Is(0x1C2DE0,"534881ece0000000c5f811b424d0000000"))
            return Driver::Script;
    } else {
        if (table==base+0x1F43A20 && pose==base+0x2DEB80 &&
            dtg::Is(0x2DEB80,"5756534881ec900000004889ce488d5c245f488d89601000004889d7") &&
            ExcavatorLayout()) return Driver::Excavator;
        if (pose==base+0x1BDF310 && table==base+0x1F40CD0 &&
            dtg::Is(0x1BDF310,"5756534883ec70488d5c243f4889ce")) return Driver::Dozer;
        if (table==base+0x1F3F870 && pose==base+0x1E1F40 && dtg::Is(0x1E1F40,"534881ece0000000c5f811b424d0000000"))
            return Driver::Script;
    }
    // The common grade readout calls this slot on other stock machines.
    return pose && trial::Supported() ? Driver::Guidance : Driver::None;
}
// When a vehicle's own script fails, the game carries on without it and stops reporting a grading edge.
// This is the state its edge reader tests first. Used only to explain the refusal, never to track.
inline bool ScriptStopped(uintptr_t m) {
    if (dtg::Staging()) {
        uintptr_t script=0;
        uint8_t state=0;
        return Detect(m)==Driver::Script &&
            dtg::Is(0x1C2E17,"488b91c02200004885d2740d80babc01000002") &&
            dtg::Rd(m+0x22C0,&script) && script && dtg::Rd(script+0x1BC,&state) && state==2;
    }
    uintptr_t script=0;
    uint8_t state=0;
    return dtg::g_b==&dtg::kPublic && Detect(m)==Driver::Script &&
        dtg::Is(0x1E1F77,"488b91602000004885d2740d80baac01000002") &&
        dtg::Rd(m+0x2060,&script) && script && dtg::Rd(script+0x1AC,&state) && state==2;
}
inline Driver Install(const MLApi* api,const char* mod,uintptr_t m,Mode mode,bool excavator=false) {
    const auto driver = Detect(m);
    if (driver == Driver::None) return Driver::None;
    if (mode == Mode::Guidance || driver == Driver::Guidance) return Driver::Guidance;
    if (!api || api->version<5 || !api->HookCall) return Driver::None;
    if (driver==Driver::Excavator) {
        if (!excavator || mode!=Mode::Limit) return Driver::Guidance;
        if (excavatorStep || (api->HookCall(mod,dtg::Staging() ? 0x31A265 : 0x2F9DC1,
                dtg::Staging() ? 0x310410 : 0x2EA690,(void*)DriveExcavator,(void**)&excavatorStep) &&
            excavatorStep)) return Driver::Excavator;
        return Driver::None;
    }
    if (driver==Driver::Dozer) {
        if (hydraulics) return Driver::Dozer;
        if (dtg::Staging()) {
            if (!dtg::Is(0x2F42F4,"c57a11442430c4c17a104424404889e9c57a11542420c5fa11442428") ||
                !dtg::Is(0x2F3470,"41574156555756534881ec08010000")) return Driver::None;
            if (api->HookCall(mod,0x2F4310,0x2F3470,(void*)Drive,(void**)&hydraulics) && hydraulics)
                return Driver::Dozer;
        } else {
            if (!dtg::Is(0x2D15C4,"c57a11442430c4c17a1044243c4889e9c57a11542420c5fa11442428") ||
                !dtg::Is(0x2D06E0,"41574156555756534881ec18010000")) return Driver::None;
            if (api->HookCall(mod,0x2D15E0,0x2D06E0,(void*)Drive,(void**)&hydraulics) && hydraulics)
                return Driver::Dozer;
        }
        return Driver::None;
    }
    auto hook=[&](uint32_t at,uint32_t target,void* fn,void** orig) {
        return *orig || (api->HookCall(mod,at,target,fn,orig) && *orig);
    };
    if (dtg::Staging()) {
        if (!dtg::Is(0x17F7A10,"488b4118480568060000c3") ||
            !dtg::Is(0x46735C,"400fb6d6") || !dtg::Is(0x46759E,"0fb65424214889d9") ||
            !dtg::Is(0x4674F8,"4889d9") || !dtg::Is(0x467428,"4889d9")) return Driver::None;
        if (excavator && !lever) {
            // Signed Steam staging5 27700264. Only the machine step's lever accessor,
            // never the cab accessor or a global input / Lua function.
            if (!dtg::Is(0x467778,"c5fb104c24384889d9") ||
                !dtg::Is(0x17F1860,"5756534883ec304889ce89d74c89c385")) return Driver::None;
            argument=reinterpret_cast<Argument>(uintptr_t(dtg::g_ib)+0x17F1860);
            if (!hook(0x467781,0x17F3F00,(void*)Lever,(void**)&lever)) return Driver::None;
        }
        // Install the engagement answer last. A partial install stays passive.
        return hook(0x4670BE,0x17F7A10,(void*)Release,(void**)&originalStep) &&
               hook(0x4674FB,0x17F3F00,(void*)Error,(void**)&error) &&
               hook(0x46742B,0x17F3F00,(void*)Cross,(void**)&cross) &&
               hook(0x4675A6,0x17F4470,(void*)Locked,(void**)&locked) &&
               hook(0x467360,0x17F4470,(void*)Engaged,(void**)&engaged)
            ? Driver::Script : Driver::None;
    }
    if (!dtg::Is(0x1922E10,"488b4118480568060000c3") ||
        !dtg::Is(0x42AA5A,"400fb6d6") || !dtg::Is(0x42EEFC,"0fb65424214889d9") ||
        !dtg::Is(0x42EE92,"4889d9") || !dtg::Is(0x42EE02,"4889d9")) return Driver::None;
    if (excavator && !lever) {
        // Signed Steam 27535554. Only the machine step's lever accessor,
        // never the cab accessor or a global input / Lua function.
        if (!dtg::Is(0x42A9A6,"c5fb104c24384889d9") ||
            !dtg::Is(0x191CC60,"5756534883ec304889ce89d74c89c385")) return Driver::None;
        argument=reinterpret_cast<Argument>(uintptr_t(dtg::g_ib)+0x191CC60);
        if (!hook(0x42A9AF,0x191F300,(void*)Lever,(void**)&lever)) return Driver::None;
    }
    // Install the engagement answer last. A partial install stays passive.
    return hook(0x43255F,0x1922E10,(void*)Release,(void**)&originalStep) &&
           hook(0x42EE95,0x191F300,(void*)Error,(void**)&error) &&
           hook(0x42EE05,0x191F300,(void*)Cross,(void**)&cross) &&
           hook(0x42EF04,0x191F870,(void*)Locked,(void**)&locked) &&
           hook(0x42AA5E,0x191F870,(void*)Engaged,(void**)&engaged)
        ? Driver::Script : Driver::None;
}
} // namespace contour
