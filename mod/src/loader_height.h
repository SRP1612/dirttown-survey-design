#pragma once
#include "contour_control.h"
#include "loader_diagnostic.h"

// Private height tests. No automatic profile or saved preference.
// Ordinary tracking moves a wheel loader through the game's own Hold Grade instead (hold_bridge.h).
namespace loader_height {
using namespace contour;
enum class Test { Off, Parked, Follow };
inline Test Requested(bool debug) {
    char value[32]{};
    const auto n=debug ? GetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST",value,sizeof value) : 0;
    if (!n || n>=sizeof value) return Test::Off;
    const std::string_view flag(value,n);
    if (flag=="arm-only-v1") return Test::Parked;
    if (flag=="follow-v1") return Test::Follow;
    return Test::Off;
}
inline bool Layout() {
    if (dtg::Staging()) {
        // Staging5 27700264. +8/+C are paired in that order before native Hold.
        // After Hold, low/high go to XMM2/XMM3. The step scales XMM2 by lift
        // rate and dt when float is off. HookCall checks the original call target.
        return loader_diagnostic::Layout() &&
            dtg::Is(0x3EE0B9,"c5fa104d00") && dtg::Is(0x3EE9E0,"c57a104d04") &&
            dtg::Is(0x3D90E0,"4883ec58488b81a01000004989d14885") &&
            dtg::Is(0x3EE36B,"c5fa104508c4417810d5c5782fe87704c5225dd0c5fa10450c") &&
            dtg::Is(0x3EE3A1,"c52814d1") && dtg::Is(0x3EE43B,"c578139370140000") &&
            dtg::Is(0x3EE65E,"c5f96ed6c5f857c048c1ee20c5f82e83e8060000c5f96ede") &&
            dtg::Is(0x3EE704,"c5fa114424284889fa4889d9c57a11442430c57a116c2420") &&
            dtg::Is(0x3ECEA0,"415641554154555756534881ec80010000") &&
            dtg::Is(0x3ECF34,"c57810eac57810d3") && dtg::Is(0x3ED4A0,"c51259c7");
    }
    // Public 27535554. +8/+C are paired in that order before native Hold.
    // After Hold, low/high go to XMM2/XMM3. The step scales XMM2 by lift
    // rate and dt when float is off. HookCall checks the original call target.
    return loader_diagnostic::Layout() &&
        dtg::Is(0x3BC179,"c5fa104d00") && dtg::Is(0x3BC9D0,"c5fa104504") &&
        dtg::Is(0x3B2190,"4883ec58488b81a01000004989d14885") &&
        dtg::Is(0x3BC40B,"c5fa104508c4417810d5c5782fe87704c5225dd0c5fa10450c") &&
        dtg::Is(0x3BC441,"c52814d1") && dtg::Is(0x3BC527,"c578139370140000c57a11ab78140000") &&
        dtg::Is(0x3BC75D,"c5f96ed6c5f857c048c1ee20c5f82e83e8060000c5f96ede") &&
        dtg::Is(0x3BC803,"c5fa114424284889fa4889d9c57a11442430c57a116c2420") &&
        dtg::Is(0x3BACD0,"4157415641554154555756534881ecd8") &&
        dtg::Is(0x3BAD58,"c57810e2c5f810fb") && dtg::Is(0x3BB340,"c4411a59f6");
}
inline bool Stock(uintptr_t site,uintptr_t m,uintptr_t& tool) {
    uintptr_t table=0,tick=0,pose=0;
    char name[224]{};
    const auto base=uintptr_t(dtg::g_ib);
    return site && m && Layout() && Vehicle(site)==m && loader_diagnostic::NativeLoader(site,m) &&
        dtg::Rd(m,&table) && table==base+(dtg::Staging() ? 0x1D1EFB0 : 0x1F41C30) &&
        dtg::Rd(table+0x18,&tick) && tick==base+(dtg::Staging() ? 0x3EDE80 : 0x3BBF40) &&
        dtg::Rd(table+dtg::g_b->poseSlot,&pose) && pose==base+(dtg::Staging() ? 0x3D90E0 : 0x3B2190) &&
        grade_vehicle::Mounted(site,m,tool) && tool && dtg::g_ml->MachineName &&
        dtg::g_ml->MachineName(tool,name,sizeof name) && std::string_view(name)=="large_loader_bucket";
}
using loader_follow::Fault;
// gap: the clearance the lift command uses, including a crown between the tips.
inline Fault EdgeFault(const trial::Edge& e,const trial::Errors& err,double gap) {
    if (!trial::Valid(e) || std::abs(e.width-2.7198f)>.01f) return Fault::Width;
    if (!(std::abs(e.dy*e.width)<=.025)) return Fault::Roll;
    if (!(std::abs(gap)<=.12)) return Fault::Gap;
    if (!(std::abs(err.centre-gap)<=.025 && std::abs(err.plus-gap)<=.025 &&
          std::abs(err.minus-gap)<=.025)) return Fault::Crossfall;
    return Fault::None;
}
inline Fault EdgeFault(const trial::Edge& e,const trial::Errors& err) { return EdgeFault(e,err,Clearance(err)); }
inline Stop Reject(Session& s,Fault fault) {
    s.loader.follow.fault=fault;
    return fault==Fault::Surface ? Stop::Coverage : Stop::Guard;
}
inline bool OnRoad(const trial::Run& run,const trial::Edge& edge) {
    return trial::CentreLocation(run,edge).road!=nullptr;
}
inline Stop Guard(const Session& s,float lift,float tilt,float aux) {
    const auto site=s.run->site,m=s.run->machine;
    int seat=-1,mode=0,pending=0;
    uint8_t online=1,floating=1;
    uintptr_t tool=0,inputs=0;
    uint64_t count=0;
    float throttle=0,steer=0;
    float rawLift=0,rawTilt=0;
    if (!dtg::SupportedBuild() || !site || !m || !s.run->project || s.mode!=Mode::Elevation ||
        !dtg::Rd(site+dtg::g_b->online,&online) || online || !dtg::Rd(site+dtg::g_b->pending,&pending) || pending!=-1 ||
        !dtg::Rd(site+dtg::g_b->seat,&seat) || seat<0 || dtg::MachineAt(site,seat)!=m ||
        !dtg::Rd(site+dtg::g_b->seat+4,&mode) || mode!=2 ||
        !dtg::Rd(site+dtg::g_b->inputs,&inputs) || !inputs || !dtg::Rd(site+dtg::g_b->inputs+8,&count) ||
        count>4096 || uint64_t(seat)>=count) return Stop::Seat;
    if (!s.mountedTool || !grade_vehicle::Mounted(site,m,tool) || tool!=s.mountedTool) return Stop::Pose;
    const auto row=inputs+uintptr_t(seat)*dtg::g_b->inputStride;
    const bool driving=s.loader.follow.enabled && s.loader.follow.ready;
    if (!dtg::Rd(row,&throttle) || !dtg::Rd(row+4,&steer) ||
        !(std::abs(throttle)<=1 && std::abs(steer)<=1) || (!driving && (throttle!=0 || steer!=0)) ||
        !dtg::Rd(m+0xCFC,&floating) || floating || !dtg::Rd(m+0x1470,&rawLift) ||
        !dtg::Rd(m+0x1474,&rawTilt) || rawLift!=0 || rawTilt!=0 ||
        lift!=0 || tilt!=0 || aux!=0) return Stop::Manual;
    return Stop::None;
}
inline Stop Correction(Session& s,float dt,float& command) {
    trial::Edge edge{};
    trial::Errors err{};
    if (!trial::Pose(s.run->machine,&edge)) return Stop::Pose;
    if (!trial::Sample(*s.run,edge,0,&err)) return Stop::Coverage;
    auto& a=s.loader;
    const double gap=Clearance(*s.run,edge,err),distance=std::abs(gap);
    s.lift=float(-gap);
    a.plus=err.plus;
    a.minus=err.minus;
    a.roll=float(std::atan2(edge.dy,std::hypot(edge.dx,edge.dz))*57.29577951);
    if (auto fault=EdgeFault(edge,err,gap); fault!=Fault::None) return Reject(s,fault);
    if (a.follow.enabled) {
        float arm=0;
        if (!dtg::Rd(s.run->machine+0x13B4,&arm)) return Stop::Pose;
        const auto fault=a.follow.Step(*s.run,a.anchor,edge,edge.y-err.centre,gap,arm,dt,command);
        return fault==Fault::None ? Stop::None : Reject(s,fault);
    }
    if (std::hypot(edge.x-a.anchor.x,edge.z-a.anchor.z)>.12 ||
        std::hypot(edge.dx-a.anchor.dx,edge.dz-a.anchor.dz)>.015) return Reject(s,Fault::ParkedMotion);
    a.elapsed+=dt;
    if (a.elapsed>2.5) return Reject(s,Fault::Duration);
    if (!a.direction) {
        // Require a quiet approach before sending even the first command.
        if (std::hypot(edge.x-a.anchor.x,edge.z-a.anchor.z)>.01 ||
            std::abs(edge.y-a.anchor.y)>.005) return Reject(s,Fault::Entry);
        if (a.elapsed<.15) return Stop::None;
        a.direction=gap>0 ? -1 : 1;
        a.best=distance;
        a.progressAt=a.elapsed;
    }
    if (distance<=.012) return Stop::Settled;
    if (a.direction*gap>=0 || distance>a.best+.008 || a.elapsed-a.progressAt>.45) return Reject(s,Fault::Response);
    if (distance<=a.best-.002) { a.best=distance; a.progressAt=a.elapsed; }
    // One approach only. No reversal, integral, powered reacquisition or curl.
    command=float(a.direction*std::min({.12,2.0*distance,.6*(a.elapsed-.15)}));
    return Stop::None;
}

using Step=void (*)(uintptr_t,uintptr_t,float,float,float,float,float);
inline Step original=nullptr;
inline void Drive(uintptr_t m,uintptr_t world,float lift,float tilt,float aux,float gain,float dt) {
    auto s=active.load();
    if (s && Matches(*s,m,Driver::Loader)) {
        const auto now=GetTickCount64();
        s->inputLift=lift; s->inputTilt=tilt; s->loader.output=0;
        s->loader.gain=gain; s->loader.dt=dt;
        float command=0;
        auto stop=Guard(*s,lift,tilt,aux);
        if (stop==Stop::None) {
            if (!(dt>0 && dt<=.05f)) stop=Reject(*s,Fault::Timestep);
            else if (!(gain>0 && gain<=1)) stop=Reject(*s,Fault::Gain);
            else if (now-std::max(s->start,s->last.load())>300) stop=Reject(*s,Fault::Stale);
            else if (!s->loader.follow.enabled && now-s->start>4000) stop=Reject(*s,Fault::Duration);
        }
        if (stop==Stop::None && Available(*s)) {
            stop=Correction(*s,dt,command);
            s->last=now; ++s->updates;
        }
        if (stop!=Stop::None) s->Cancel(stop);
        else if (command!=0 && s->stopped==Stop::None && active.load()==s) {
            lift=command;
            s->loader.output=command;
            s->loader.lastApplied=command;
            ++s->loader.commands;
        }
    }
    original(m,world,lift,tilt,aux,gain,dt);
}
inline Driver Install(const MLApi* api,const char* mod) {
    if (!api || api->version<5 || !api->HookCall || !Layout()) return Driver::None;
    if (!original && !(api->HookCall(mod,dtg::Staging() ? 0x3EE71C : 0x3BC81B,
                                    dtg::Staging() ? 0x3ECEA0 : 0x3BACD0,(void*)Drive,(void**)&original) && original))
        return Driver::None;
    return Driver::Loader;
}
inline void Record(evidence::Object& row,const Session& s) {
    // Pause and target changes can cancel between hydraulic calls.
    const auto& a=s.loader;
    const bool armed=s.stopped==Stop::None && active.load().get()==&s;
    row.Add("sd_lift_command",armed ? a.output.load() : 0.f).Add("sd_lift_steps",a.commands.load())
       .Add("sd_lift_armed",armed).Add("sd_lift_last_applied",a.lastApplied.load())
       .Add("sd_lift_mode",a.follow.enabled ? "follow" : "parked")
       .Add("sd_lift_error_m",s.lift.load())
       .Add("sd_lift_gain",a.gain.load()).Add("sd_lift_dt_s",a.dt.load())
       .Add("sd_last_plus_error_m",a.plus.load()).Add("sd_last_minus_error_m",a.minus.load())
       .Add("sd_last_roll_deg",a.roll.load()).Add("sd_follow_guard",loader_follow::Reason(a.follow.fault.load()));
    if (a.follow.enabled)
        row.Add("sd_edge_speed_mps",a.follow.edgeSpeed.load())
           .Add("sd_follow_ready",armed && a.follow.ready);
}
} // namespace loader_height
