// Solo S&D controller. Never toggles, captures or refreshes Dirt Town Hold Grade.
// The only outputs are lift/tilt requests for the current machine step.
#pragma once
#include "grade_vehicle.h"
#include "grade_profile.h"
#include "stakeless.h"

namespace contour {
using grade_vehicle::Vehicle;
using grade_vehicle::Holding;

using grade_profile::Mode;
enum class Driver { None, Dozer, Script, Guidance };
inline const char* DriverName(Driver driver) {
    switch (driver) {
    case Driver::Dozer: return "stock";
    case Driver::Script: return "script";
    case Driver::Guidance: return "guidance";
    default: return "none";
    }
}
enum class Stop { None, Native, Manual, Coverage, Seat, Timeout, Pose, Centre, Pause };
inline constexpr double kTipAllowance = 1.25; // metres of steering room, lateral shoulders only
inline constexpr unsigned kTipWait = 50; // one second at 50 Hz, no output while waiting
inline constexpr unsigned kTimeoutTicks = 75;
static_assert(kTipWait < kTimeoutTicks);
struct Session {
    std::shared_ptr<const trial::Run> run;
    Driver driver;
    Mode mode;
    float edgeWidth;
    // Scripts can query engagement many times per tick, including before a
    // manual release. Each tick gets one measurement and one coverage vote.
    std::atomic<uint64_t> tick{1}, measuredTick{0}, liftReads{0}, crossReads{0};
    uint64_t start;
    std::atomic<Stop> stopped{Stop::None};
    std::atomic<uint64_t> updates{0}, last{0}, offSince{0};
    std::atomic<unsigned> tipMisses{0}, recovered{0};
    std::atomic<float> inputLift{0}, inputTilt{0};
    std::atomic<int> floatState{-1};
    // Only the main-thread simulation tick advances the watchdog.
    unsigned idleTicks=0;
    uint64_t observed=0;
    std::atomic<int> centreMm{0}, tipMm{0};
    std::atomic<float> lift{0}, tilt{0};
    Session(std::shared_ptr<const trial::Run> r, Driver d, uint64_t now,
            Mode axes = Mode::Full, float width = 0)
        : run(std::move(r)), driver(d), mode(axes), edgeWidth(width), start(now) {}
    void Tick() {
        ++tick;
        const auto count=driver == Driver::Script ? liftReads.load() : updates.load();
        if (observed!=count) { observed=count; idleTicks=0; }
        else if (++idleTicks>=kTimeoutTicks) Cancel(Stop::Timeout);
    }
    bool HasSample() const { return updates && !tipMisses && stopped==Stop::None; }
    void Cancel(Stop why) {
        auto expected = Stop::None;
        stopped.compare_exchange_strong(expected,why);
    }
};
inline std::atomic<std::shared_ptr<Session>> active;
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
            if (auto s = active.load()) s->Cancel(Stop::Pause);
        }
    }
};
inline std::atomic<float> tolerance{.2f};
inline void Clear() {
    if (auto s = active.exchange(nullptr)) s->Cancel(Stop::Seat);
}
inline bool Following(uint64_t now) {
    auto s = active.load();
    return s && s->driver != Driver::Guidance && s->HasSample() &&
        (s->driver != Driver::Script || s->liftReads) && now-s->last.load()<750;
}
inline bool Matches(const Session& s, uintptr_t m, Driver d) {
    return s.driver == d && s.run->machine == m && s.stopped == Stop::None;
}
inline bool Available(Session& s) {
    const auto m = s.run->machine;
    uint8_t native = 0, driver = 0;
    if (!dtg::Rd(m+0x5BC+dtg::g_machShift,&native) || native) { s.Cancel(Stop::Native); return false; }
    if (!dtg::Rd(m+0xCA4+dtg::g_machShift,&driver) || driver != 2) { s.Cancel(Stop::Seat); return false; }
    return s.stopped == Stop::None;
}

struct Demand { double lift, tilt; };
inline bool Calculate(const trial::Run& run, const trial::Edge& e, Demand& cmd, trial::Errors& err) {
    // No native area, hold height, tilt lock or offset. Sample the centre and
    // both tips on the same immutable project surface, including joined pads.
    if (!trial::Sample(run,e,0,&err)) return false;
    cmd = {-double(err.centre),double(err.plus)-err.minus};
    return std::isfinite(cmd.lift) && std::isfinite(cmd.tilt);
}
inline bool Measure(Session& s, Demand& cmd) {
    trial::Edge edge{};
    trial::Errors err{};
    if (!trial::Pose(s.run->machine,&edge) || (s.edgeWidth && std::abs(edge.width-s.edgeWidth) > .01f)) {
        s.Cancel(Stop::Pose);
        return false;
    }
    if (!Calculate(*s.run,edge,cmd,err)) {
        double centre;
        if (!trial::Target(*s.run,edge.x,edge.z,&centre)) s.Cancel(Stop::Centre);
        else if (++s.tipMisses >= kTipWait) s.Cancel(Stop::Coverage);
        s.offSince=0;
        return false; // no lift, tilt or cached script error while either tip lacks support
    }
    if (!Available(s)) return false;
    if (s.tipMisses.exchange(0)) ++s.recovered;
    const auto now = GetTickCount64();
    const float tip = std::max(std::abs(err.plus),std::abs(err.minus));
    const float centre = std::abs(err.centre);
    s.centreMm = int(std::min(100000.f,centre)*1000+.5f);
    s.tipMm = int(std::min(100000.f,tip)*1000+.5f);
    if (std::max(tip,centre) <= tolerance.load()) s.offSince=0;
    else if (!s.offSince) s.offSince=now;
    s.lift = float(cmd.lift); s.tilt = float(cmd.tilt);
    s.last = now; ++s.updates;
    return true;
}

// 8bc7 stock dozer. Inputs at the hydraulic step are machine, lift,
// two auxiliary controls, tilt, hydraulic speed and elapsed seconds.
using Hydraulics = void (*)(uintptr_t,float,float,float,float,float,float);
inline Hydraulics hydraulics = nullptr;
inline void Drive(uintptr_t m,float lift,float a,float b,float tilt,float speed,float dt) {
    {
        auto s = active.load();
        if (s && Matches(*s,m,Driver::Dozer) && Available(*s)) {
            uint8_t floating = 0;
            const bool known=dtg::Rd(m+0xCCC+dtg::g_machShift,&floating);
            if (!known || floating || !(std::abs(lift)<=.1f && std::abs(tilt)<=.1f)) {
                s->inputLift=lift; s->inputTilt=tilt; s->floatState=known ? int(floating) : -1;
                s->Cancel(Stop::Manual);
            } else {
                Demand cmd;
                if (Measure(*s,cmd)) {
                    lift = float(std::clamp(10*cmd.lift,-1.,1.));
                    tilt = float(std::clamp(10*cmd.tilt,-1.,1.));
                }
            }
        }
    }
    hydraulics(m,lift,a,b,tilt,speed,dt);
}

// Vehicle step scripts drive their own valves. Only the four return sites
// inside those step methods see the S&D demand. Cab, UI, controller state
// and every other machine keep their original values.
using PushBool = void (*)(void*,int);
using PushNumber = void (*)(void*,double);
using StepData = void* (*)(void*);
inline StepData originalStep = nullptr;
inline PushBool engaged = nullptr, locked = nullptr;
inline PushNumber error = nullptr, cross = nullptr;
struct Step { uintptr_t machine=0, commands=0; };
inline bool Context(void* L, Step& step) {
    uintptr_t global=0, context=0, input=0, table=0;
    uint8_t phase=0;
    return L && dtg::Rd(uintptr_t(L)+0x18,&global) && global &&
        dtg::Rd(global+0x668,&context) && context &&
        dtg::Rd(context+0x40,&phase) && phase==2 &&
        dtg::Rd(context,&input) && input && dtg::Rd(input,&table) &&
        table==uintptr_t(dtg::g_ib)+0x1D4BF98 && dtg::Rd(input+8,&step.machine) &&
        dtg::Rd(context+8,&step.commands) && step.commands;
}
inline std::shared_ptr<Session> Script(void* L) {
    auto s=active.load();
    Step step;
    if (!s || s->driver!=Driver::Script || !Context(L,step) ||
        !Matches(*s,step.machine,Driver::Script) || !Available(*s)) return {};
    uint8_t release=0;
    if (!dtg::Rd(step.commands+0xE0,&release) || release) {
        s->Cancel(Stop::Manual);
        return {};
    }
    return s;
}
// The step script may skip engaged() entirely on float. Observe its
// let_go() immediately, even for a one-tick hand override.
inline void* Release(void* L) {
    if (auto s=Script(L)) s->Cancel(Stop::Manual);
    return originalStep(L);
}
inline void Engaged(void* L,int value) {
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
    // Dozers check locked() before engaged() to decide whether a tilt
    // lever should release control, including on the first armed step.
    if (auto s=Script(L); s && s->mode == Mode::Full &&
        (s->measuredTick != s->tick || !s->tipMisses)) value=1;
    locked(L,value);
}
inline void Error(void* L,double value) {
    if (auto s=Script(L); s && s->measuredTick == s->tick && s->HasSample()) {
        value=s->lift.load();
        ++s->liftReads;
    }
    error(L,value);
}
inline void Cross(void* L,double value) {
    if (auto s=Script(L); s && s->mode == Mode::Full && s->measuredTick == s->tick && s->HasSample()) {
        value=s->tilt.load();
        ++s->crossReads;
    }
    cross(L,value);
}
inline bool Supported() {
    return trial::Supported();
}
inline Driver Detect(uintptr_t m) {
    uintptr_t table=0, pose=0;
    if (!Supported() || !m ||
        !dtg::Rd(m,&table) || !table || !dtg::Rd(table+0x278,&pose)) return Driver::None;
    const auto base = uintptr_t(dtg::g_ib);
    if (pose==base+0x1BDF310 && table==base+0x1F40CD0 &&
        dtg::Is(0x1BDF310,"5756534883ec70488d5c243f4889ce")) return Driver::Dozer;
    if (table==base+0x1F3F870 && pose==base+0x1E1F40 && dtg::Is(0x1E1F40,"534881ece0000000c5f811b424d0000000"))
        return Driver::Script;
    // The common grade readout calls this slot on other stock machines.
    return pose && trial::Supported() ? Driver::Guidance : Driver::None;
}
inline Driver Install(const MLApi* api,const char* mod,uintptr_t m,Mode mode) {
    const auto driver = Detect(m);
    if (driver == Driver::None) return Driver::None;
    if (mode == Mode::Guidance || driver == Driver::Guidance) return Driver::Guidance;
    if (!api || api->version<5 || !api->HookCall) return Driver::None;
    if (driver==Driver::Dozer) {
        if (hydraulics) return Driver::Dozer;
        if (!dtg::Is(0x2D15C4,"c57a11442430c4c17a1044243c4889e9c57a11542420c5fa11442428") ||
            !dtg::Is(0x2D06E0,"41574156555756534881ec18010000")) return Driver::None;
        if (api->HookCall(mod,0x2D15E0,0x2D06E0,(void*)Drive,(void**)&hydraulics) && hydraulics)
            return Driver::Dozer;
        return Driver::None;
    }
    if (!dtg::Is(0x1922E10,"488b4118480568060000c3") ||
        !dtg::Is(0x42AA5A,"400fb6d6") || !dtg::Is(0x42EEFC,"0fb65424214889d9") ||
        !dtg::Is(0x42EE92,"4889d9") || !dtg::Is(0x42EE02,"4889d9")) return Driver::None;
    auto hook=[&](uint32_t at,uint32_t target,void* fn,void** orig) {
        return *orig || (api->HookCall(mod,at,target,fn,orig) && *orig);
    };
    // Install the engagement answer last. A partial install stays passive.
    return hook(0x43255F,0x1922E10,(void*)Release,(void**)&originalStep) &&
           hook(0x42EE95,0x191F300,(void*)Error,(void**)&error) &&
           hook(0x42EE05,0x191F300,(void*)Cross,(void**)&cross) &&
           hook(0x42EF04,0x191F870,(void*)Locked,(void**)&locked) &&
           hook(0x42AA5E,0x191F870,(void*)Engaged,(void**)&engaged)
        ? Driver::Script : Driver::None;
}
} // namespace contour
