// Stock loader call replay. Fake seat, mount, edge accessor and hydraulics.
#define NOMINMAX
#include <windows.h>
static ULONGLONG nowMs=1000;
static ULONGLONG ClockMs(){ return nowMs; }
#define GetTickCount64 ClockMs
#include "../src/loader_height.h"
#include <cassert>

static trial::Edge edge{};
static bool Pose(uintptr_t,trial::Edge* out) { *out=edge; return true; }
static int calls;
static float received;
static uintptr_t expected;
static float expectedTilt,expectedAux,expectedGain=1,expectedDt=.02f;
static void Original(uintptr_t m,uintptr_t world,float lift,float tilt,float aux,float speed,float dt) {
    assert(expected==m && world==123 && tilt==expectedTilt && aux==expectedAux && speed==expectedGain && dt==expectedDt);
    ++calls; received=lift;
}
int main() {
    using namespace contour;
    namespace lh=loader_height;
    SetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST",nullptr);
    assert(lh::Requested(true)==lh::Test::Off);
    SetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST","1");
    assert(lh::Requested(true)==lh::Test::Off);
    SetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST","arm-only-v1");
    assert(lh::Requested(false)==lh::Test::Off && lh::Requested(true)==lh::Test::Parked);
    SetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST","follow-v1");
    assert(lh::Requested(false)==lh::Test::Off && lh::Requested(true)==lh::Test::Follow);
    dtg::g_b=&dtg::kPublic; dtg::g_machShift=0x30; dtg::capabilities.edge=true;
    assert(!lh::Layout() && lh::Install(nullptr,"test")==Driver::None);
    std::vector<uint8_t> site(0x16400),arm(0x1600),bucket(0x1060),inputs(2*0xe4);
    uintptr_t table[90]{};
    table[0x278/8]=uintptr_t(&Pose);
    const auto m=uintptr_t(arm.data()),tool=uintptr_t(bucket.data());
    uintptr_t machines[]={tool,m};
    auto put=[](auto& buf,size_t offset,auto value){memcpy(buf.data()+offset,&value,sizeof value);};
    put(arm,0,uintptr_t(table)); arm[0xcd4]=2;
    put(site,0x15760,uintptr_t(machines));put(site,0x15768,uint64_t(2));
    put(site,0x15958,uintptr_t(inputs.data()));put(site,0x15960,uint64_t(2));
    put(inputs,0,1.f); // other seat
    put(site,0x15b5c,1);put(site,0x15b60,2);put(site,0x15e28,-1);
    put(site,0x11be8,uintptr_t(&tool));put(site,0x11bf0,uint64_t(1));
    put(bucket,0x1050,m);
    const auto pristine=arm;
    edge={100,10.06,200,0,0,0,1,0,2.7198f};
    auto road=trial::Surface(trial::Alignment(trial::Road(edge,90,10)));
    auto run=std::make_shared<trial::Run>(trial::Run{uintptr_t(site.data()),m,road});
    run->project=true;
    std::shared_ptr<Session> s;
    auto start=[&](double delta=.06) {
        edge={100,10+delta,200,0,0,0,1,0,2.7198f};
        s=std::make_shared<Session>(run,Driver::Loader,nowMs,Mode::Elevation,edge.width,Boom::None,nullptr,nullptr,tool);
        s->loader.anchor=edge;
        active.store(s);
    };
    lh::original=Original;
    auto step=[&](float lift=0,float tilt=0,float aux=0,uintptr_t other=0) {
        expected=other?other:m;expectedTilt=tilt;expectedAux=aux;
        nowMs+=20;
        const auto before=calls;
        lh::Drive(expected,123,lift,tilt,aux,expectedGain,expectedDt);
        assert(calls==before+1);
        return received;
    };
    assert(step(.4f,.2f)==.4f);
    for (double delta:{-.11,-.05,.05,.11}) {
        start(delta);
        for(int i=0;i<130 && s->stopped==Stop::None;++i) {
            float out=step();
            assert(std::abs(out)<=.12f && out*delta<=0 && (i>=7 || out==0));
            edge.y+=out*.02*1.15; // idealized plant, not measured partial power
        }
        assert(s->stopped==Stop::Settled && s->loader.commands && !received && std::abs(edge.y-10)<=.01201);
        edge.y=10.05;assert(!step());
    }
    assert(arm==pristine);
    auto powered=[&] {
        start();
        for (int i=0;i<12;++i) step();
        assert(received<0 && s->stopped==Stop::None);
        evidence::Object row;lh::Record(row,*s);
        assert(row.fields.find("sd_lift_command")!=row.fields.npos);
    };
    powered();assert(step(-.7f,.3f,.1f,m+1)==-.7f && s->stopped==Stop::None);
    assert(step(.01f)==.01f && s->stopped==Stop::Manual && step()==0);
    powered();assert(!step(0,-.5f) && s->stopped==Stop::Manual && !step());
    powered();assert(!step(0,0,.5f) && s->stopped==Stop::Manual);
    for (auto offset:{0xe4,0xe8}) {
        powered();put(inputs,offset,.1f);
        assert(!step() && s->stopped==Stop::Manual);
        put(inputs,offset,0.f);
    }
    powered();put(arm,0x1474,.2f);assert(!step() && s->stopped==Stop::Manual);put(arm,0x1474,0.f);
    for (auto offset:{0x5ec,0xcfc,0xcd4}) {
        powered();arm[offset]=1;
        assert(!step() && s->stopped==(offset==0x5ec?Stop::Native:offset==0xcfc?Stop::Manual:Stop::Seat));
        arm[offset]=pristine[offset];
    }
    powered();site[0x163b8]=1;assert(!step() && s->stopped==Stop::Seat);site[0x163b8]=0;
    powered();put(site,0x15e28,0);assert(!step() && s->stopped==Stop::Seat);put(site,0x15e28,-1);
    powered();machines[1]=tool;assert(!step() && s->stopped==Stop::Seat);machines[1]=m;
    powered();put(bucket,0x1050,uintptr_t(0));assert(!step() && s->stopped==Stop::Pose);put(bucket,0x1050,m);
    powered();edge.z+=3;assert(!step() && s->stopped==Stop::Coverage);
    powered();edge.width=1;assert(!step() && s->stopped==Stop::Guard);
    powered();edge.y=NAN;assert(!step() && s->stopped==Stop::Pose);
    powered();edge.y+=.01;assert(!step() && s->stopped==Stop::Guard);
    powered();edge.y=9.97;assert(!step() && s->stopped==Stop::Guard);
    powered();nowMs+=350;assert(!step() && s->stopped==Stop::Guard);
    powered();for(int i=0;i<30;i++) step();assert(!received && s->stopped==Stop::Guard);
    powered();s->Cancel(Stop::Pause);
    // B032 paused between callbacks, retaining the previous nonzero output.
    evidence::Object paused;
    lh::Record(paused,*s);
    assert(received<0 && paused.fields.find("\"sd_lift_command\":0,")!=paused.fields.npos);
    assert(paused.fields.find("\"sd_lift_armed\":false")!=paused.fields.npos);
    assert(paused.fields.find(evidence::Object{}.Add("sd_lift_last_applied",received).fields)!=paused.fields.npos);
    assert(!step());
    powered();s->Cancel(Stop::Target);assert(!step());
    powered();active.store(nullptr);assert(!step());
    start(.13);assert(!step() && s->stopped==Stop::Guard);
    start();edge.x+=.02;assert(!step() && s->stopped==Stop::Guard);
    start();edge.dy=.02f;assert(!step() && s->stopped==Stop::Guard);
    start(.002);for(int i=0;i<10;i++) assert(!step());assert(s->stopped==Stop::Settled && !s->loader.commands);
    assert(arm==pristine);
    puts("PASS loader opt-in, bounded lift both ways, neutral settle, exact passthrough, manual/seat/mount/coverage/response releases");

    auto follow=[&](double delta=0.) {
        start(delta);
        s->loader.follow.enabled=true;
        for (int i=0;i<9;++i) assert(!step() && !s->loader.follow.ready && !Following(nowMs));
        evidence::Object wait;lh::Record(wait,*s);
        assert(wait.fields.find("\"sd_follow_ready\":false")!=wait.fields.npos);
        step();step();
        assert(s->loader.follow.ready && s->stopped==Stop::None && Following(nowMs));
    };
    // Grade and working offset are supplied by the real road sampler.
    // The hydraulic response below is synthetic, with a first-order lag.
    auto feature=trial::Road(edge,90,10);
    feature.pts.resize(2);
    for (auto& pt:feature.pts) pt.y=10+.02*(pt.x-100);
    run->road=trial::Surface(trial::Alignment(feature));
    run->workingOffset=.035;
    for (double gain:{.65,1.15,1.5}) {
        follow(.035);
        double velocity=0,peak=0;
        int sign=0,neutral=0;
        for (int leg:{1,0,-1,0}) {
            put(inputs,0xe4,float(leg));
            put(inputs,0xe8,float(leg)*.15f);
            const auto controls=inputs;
            bool corrected=false;
            for (int i=0;i<(leg?450:125);++i) {
                edge.x+=leg*.02;
                edge.z+=leg*.001;
                s->Tick();
                const float out=step();
                assert(s->stopped==Stop::None && std::abs(out)<=.12f && inputs==controls);
                if (!out) ++neutral;
                else {
                    const int next=out>0?1:-1;
                    if (sign && sign!=next) assert(neutral>=5);
                    sign=next;neutral=0;
                    if (sign==leg) corrected=true;
                }
                velocity+=.25*(gain*out-velocity);
                edge.y+=velocity*.02;
                put(arm,0x13b4,float((edge.y-10)*.34));
                const double error=std::abs(edge.y-(10.035+.02*(edge.x-100)));
                peak=std::max(peak,error);
                assert(error<.035);
            }
            if (leg) assert(corrected);
            else assert(!received && std::abs(s->lift.load())<.015f);
        }
        assert(s->loader.commands && Following(nowMs));
        printf("PASS 18 m bidirectional follow, simulated gain %.2f, peak error %.1f mm\n",gain,peak*1000);
        Clear();
        assert(!step());
        put(arm,0x13b4,0.f);
    }
    run->workingOffset=0;
    // Constant chassis height, changing longitudinal grade. Synthetic full
    // lift rate 1.25 m/s gives 0.15 m/s at the 12% cap. No game simulation.
    for (double travel:{1.,1.5,1.9}) for (double slope:{.02,.08,.10,.12,.15}) {
        for (auto& pt:feature.pts) pt.y=10+slope*(pt.x-100);
        run->road=trial::Surface(trial::Alignment(feature));
        follow();
        expectedDt=1.f/60;
        double velocity=0,peak=0;
        put(inputs,0xe4,.5f);
        for (int i=0;i<600 && s->stopped==Stop::None;++i) {
            edge.x+=travel*expectedDt;
            const double error=10+slope*(edge.x-100)-edge.y;
            peak=std::max(peak,std::abs(error));
            s->Tick();
            const auto out=step();
            assert(out>=0 && out<=.12f);
            velocity+=.25*(1.25*out-velocity);
            edge.y+=velocity*expectedDt;
            put(arm,0x13b4,float((edge.y-10)*.34));
        }
        const bool held=s->stopped==Stop::None;
        printf("grid %.1f m/s %.0f%% %s peak %.1f mm\n",travel,slope*100,held?"held":"gap stop",peak*1000);
        fflush(stdout);
        // At 1.9 m/s on 8%, the 2 mm/s deficit takes longer than this
        // ten-second run to reach the 120 mm cutoff.
        if (travel*slope<=.150001) assert(held && peak<.065);
        else if (travel*slope<.16) assert(held && peak<.10);
        else assert(!held && s->loader.follow.fault==loader_follow::Fault::Gap && !received);
        put(inputs,0xe4,0.f);put(arm,0x13b4,0.f);
        expectedDt=.02f;
    }
    run->road=road;
    using loader_follow::Fault;
    auto stoppedBy=[&](Fault cause) {
        assert(!received && s->stopped==Stop::Guard && s->loader.follow.fault==cause);
        evidence::Object stop;lh::Record(stop,*s);
        assert(stop.fields.find(evidence::Object{}.Add("sd_follow_guard",loader_follow::Reason(cause)).fields)!=stop.fields.npos);
        assert(stop.fields.find("\"sd_follow_ready\":false")!=stop.fields.npos);
        return stop.fields;
    };
    follow();expectedGain=1.1f;step();
    assert(stoppedBy(Fault::Gain).find("\"sd_lift_gain\":1.1")!=std::string::npos);expectedGain=1;
    follow();expectedDt=.06f;step();
    assert(stoppedBy(Fault::Timestep).find("\"sd_lift_dt_s\":0.06")!=std::string::npos);expectedDt=.02f;
    follow();edge.dy=.008f;step();assert(s->stopped==Stop::None);
    edge.dy=.0092f;step();
    const auto roll=stoppedBy(Fault::Roll);
    assert(roll.find("\"sd_last_roll_deg\":0.52")!=roll.npos);
    assert(roll.find("\"sd_last_plus_error_m\":0.012")!=roll.npos && roll.find("\"sd_last_minus_error_m\":-0.012")!=roll.npos);
    edge.dy=0;
    assert(lh::EdgeFault(edge,{.011f,-.011f,0})==Fault::None);
    assert(lh::EdgeFault(edge,{.0126f,-.0126f,0})==Fault::Crossfall);
    // A crown between the tips can stand closer to the edge than any of the three samples.
    const trial::Errors over{.02f,.02f,.018f};
    assert(lh::EdgeFault(edge,over)==Fault::None && lh::EdgeFault(edge,over,.01)==Fault::None);
    assert(lh::EdgeFault(edge,over,-.02)==Fault::Crossfall && lh::EdgeFault(edge,over,-.13)==Fault::Gap);
    auto pad=std::make_shared<junction::PadTransition>();
    pad->pad.pad=true;
    pad->pad.pts={{95,195,10},{105,195,10},{105,205,10},{95,205,10}};
    stake::ShapePad(pad->pad);
    assert(lh::OnRoad(*run,edge));
    run->pad=pad;assert(!lh::OnRoad(*run,edge));run->pad.reset();
    follow();auto other=road;
    s->loader.follow.previous.road=&other;
    assert(!step() && s->stopped==Stop::Coverage && s->loader.follow.fault==Fault::Surface);
    follow();edge.y+=.014;for (int i=0;i<250;++i) assert(!step());
    assert(s->stopped==Stop::None); // quiet at grade beyond parked timeout
    edge.y+=.005;assert(step()<0);
    edge.y=9.96;assert(!step()); // sign change cannot reverse immediately
    for (int i=0;i<6;++i) step();
    assert(received>0);
    assert(!step(0,.2f) && s->stopped==Stop::Manual && !step());
    follow(.05);assert(step(-.2f)==-.2f && s->stopped==Stop::Manual && !step());
    follow(.05);edge.x+=.05;assert(!step() && s->loader.follow.fault==loader_follow::Fault::Travel);
    evidence::Object travelStop;lh::Record(travelStop,*s);
    assert(travelStop.fields.find("\"sd_follow_guard\":\"edge motion\"")!=travelStop.fields.npos);
    assert(travelStop.fields.find("\"sd_lift_mode\":\"follow\"")!=travelStop.fields.npos);
    follow(.05);s->loader.follow.lastTarget+=.05;
    assert(!step() && s->stopped==Stop::Coverage && s->loader.follow.fault==loader_follow::Fault::Surface);
    follow(.05);edge.y+=.09;assert(!step() && s->stopped==Stop::Guard);
    follow(.05);edge.z+=3;assert(!step() && s->stopped==Stop::Coverage);edge.z-=3;assert(!step());
    follow(.05);arm[0xcfc]=1;assert(!step() && s->stopped==Stop::Manual);arm[0xcfc]=0;
    follow(.05);machines[1]=tool;assert(!step() && s->stopped==Stop::Seat);machines[1]=m;
    follow(.05);s->Cancel(Stop::Target);assert(!step());
    follow(.05);arm[0x5ec]=1;assert(!step() && s->stopped==Stop::Native);arm[0x5ec]=0;
    follow(.05);put(bucket,0x1050,uintptr_t(0));assert(!step() && s->stopped==Stop::Pose);put(bucket,0x1050,m);
    follow(.05);site[0x163b8]=1;assert(!step() && s->stopped==Stop::Seat);site[0x163b8]=0;
    follow(.05);nowMs+=350;step();stoppedBy(Fault::Stale);
    follow(.05);put(arm,0x13b4,.003f);assert(!step() && s->loader.follow.fault==loader_follow::Fault::Response);
    put(arm,0x13b4,0.f);
    follow(.05);for(int i=0;i<25;++i) step();
    assert(!received && s->loader.follow.fault==loader_follow::Fault::Response);
    follow(.05);put(inputs,0xe4,NAN);assert(!step() && s->stopped==Stop::Manual);put(inputs,0xe4,0.f);
    follow(.05);PauseGuard pause;pause.Frame(nowMs,true,true);assert(!step() && s->stopped==Stop::Pause);
    start();s->loader.follow.enabled=true;edge.x+=.02;
    assert(!step() && s->loader.follow.fault==loader_follow::Fault::Entry);
    start();s->loader.follow.enabled=true;put(inputs,0xe4,1.f);
    assert(!step() && s->stopped==Stop::Manual);put(inputs,0xe4,0.f);
    assert(arm==pristine);
    puts("PASS continuous lift hysteresis, reversal delay, command telemetry, travel, override and response guards");
}
