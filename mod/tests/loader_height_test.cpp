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
static float expectedTilt,expectedAux;
static void Original(uintptr_t m,uintptr_t world,float lift,float tilt,float aux,float speed,float dt) {
    assert(expected==m && world==123 && tilt==expectedTilt && aux==expectedAux && speed==1 && dt==.02f);
    ++calls; received=lift;
}
int main() {
    using namespace contour;
    namespace lh=loader_height;
    SetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST",nullptr);
    assert(!lh::Requested(true));
    SetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST","1");
    assert(!lh::Requested(true));
    SetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST","arm-only-v1");
    assert(!lh::Requested(false) && lh::Requested(true));
    dtg::g_b=&dtg::kPublic; dtg::g_machShift=0x30;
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
        lh::Drive(expected,123,lift,tilt,aux,1,.02f);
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
    powered();s->Cancel(Stop::Pause);assert(!step());
    powered();s->Cancel(Stop::Target);assert(!step());
    powered();active.store(nullptr);assert(!step());
    start(.13);assert(!step() && s->stopped==Stop::Guard);
    start();edge.x+=.02;assert(!step() && s->stopped==Stop::Guard);
    start();edge.dy=.02f;assert(!step() && s->stopped==Stop::Guard);
    start(.002);for(int i=0;i<10;i++) assert(!step());assert(s->stopped==Stop::Settled && !s->loader.commands);
    assert(arm==pristine);
    puts("PASS loader opt-in, bounded lift both ways, neutral settle, exact passthrough, manual/seat/mount/coverage/response releases");
}
