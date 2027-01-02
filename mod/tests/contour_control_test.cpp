// Independent controller replay. Fake machine, no native grade functions.
#define NOMINMAX
#include <windows.h>
static ULONGLONG fixtureClock = 10000;
static ULONGLONG FixtureTickCount() { return fixtureClock; }
#define GetTickCount64 FixtureTickCount
#include "../src/contour_control.h"
#include "../src/vehicle_switch.h"
#include <array>
#include <cassert>
#include <cstdio>

static trial::Edge edge;
static bool Pose(uintptr_t,trial::Edge* out) { *out=edge; return true; }
static float liftOut, tiltOut;
static int forwarded;
static void Original(uintptr_t,float lift,float a,float b,float tilt,float speed,float dt) {
    assert(a==.7f && b==-.3f && speed==.5f && dt==.02f);
    liftOut=lift; tiltOut=tilt; ++forwarded;
}
static contour::ExcavatorDemand seen;
static void ExcavatorOriginal(uintptr_t,const contour::ExcavatorDemand* d,float power,float dt) {
    assert(power==.8f && dt==.02f);
    seen=*d;
    ++forwarded;
}
// Off-centre on a crown: the commanded line clears it, settles, and leaves flat roads alone.
static void CrownReplay() {
    using namespace contour;
    stake::Feature f;
    f.area=0;
    f.pts={{0,0,10},{60,0,10}};
    f.pts[0].id=1; f.pts[1].id=2;
    auto make=[&](double crown) {
        f.crown=crown;
        trial::Run run{1,1,bank::Make(align::Build(f,0,[](const auto&){ return 20.; },5),nullptr,20,1,nullptr,{8})};
        run.road.halfWidth=4;
        run.tipAllowance=2.22;
        return run;
    };
    trial::Edge e{};
    e.x=30; e.y=10; e.z=1.85; e.dz=1; e.width=7.4f;
    Demand d{};
    trial::Errors err{};
    const auto level=make(0);
    assert(Calculate(level,e,d,err) && d.lift==-double(err.centre) && Clearance(level,e,err)==Clearance(err));
    f.rough=true;
    const auto rough=make(5);
    assert(rough.road.rough && Calculate(rough,e,d,err) && trial::CrownRaise(rough,e,err)==0);
    assert(!std::isfinite(trial::CrownGap(rough,e)));
    f.rough=false;
    const auto run=make(5);
    assert(Calculate(run,e,d,err));
    assert(std::abs(err.centre-.0925)<1e-5);              // still the measured difference
    assert(std::abs(d.lift-(.05*.925-.0925))<1e-4);       // c*(d-d*d/a) above the centre's own design
    // Below design at the crown alone. The centre and both tips cannot see it.
    e.y=float(10-.0925); e.dy=-.025f;
    assert(trial::Sample(run,e,0,&err) && Clearance(err)>-1e-4 && Clearance(run,e,err)<-.04);
    // Half the error each step, wandering across the crown. It never hunts or cuts.
    e.y=10.3; e.dy=0;
    for (int i=0;i<400;++i) {
        e.z=1.85*std::cos(i*.01);
        assert(Calculate(run,e,d,err));
        e.y+=.5*d.lift;
        e.dy-=float(.5*d.tilt/e.width);
        if (i>30) assert(std::abs(d.lift)<.004 && trial::CrownGap(run,e)>-.004);
    }
    // DT-0442. Settled on that line a wide blade's tips stand well above the falling lanes. That is
    // where it was sent, so it is neither BLADE HIGH nor out of reach. Real errors still are.
    trial::CrownLine line{1,1};
    assert(Calculate(level,e,d,err,&line) && line.centre==0 && line.tip==0);
    assert(Calculate(rough,e,d,err,&line) && line.centre==0 && line.tip==0);
    for (const double crown:{5.,6.}) for (const double across:{0.,.3,-.3,1.85}) {
        const auto road=make(crown);
        auto settle=[&](double lift,float tilt) {
            e.y=10; e.z=float(across); e.dy=0;
            for (int i=0;i<60;++i) {
                assert(Calculate(road,e,d,err));
                e.y+=float(d.lift); e.dy-=float(d.tilt/e.width);
            }
            e.y+=float(lift); e.dy+=tilt;
            assert(Calculate(road,e,d,err,&line));
            blade_warning::Monitor m;
            for (int ms=0;ms<=600;ms+=50) m.Update(10000,10000+ms,err,.15f,{},{},line);
            return m.latest.load();
        };
        auto r=settle(0,0);
        const auto off=line.From(err);
        assert(!r.since && !r.Alert(10600) && r.errors.plus==err.plus && r.line.tip==line.tip);
        assert(std::abs(off.centre)<1e-4 && std::abs(off.plus)<1e-4 && std::abs(off.minus)<1e-4 && line.centre>=0 && line.tip>0);
        assert(trial::CrownGap(road,e)>-1e-4);                                   // and the crown is untouched
        if (across<1) assert(err.plus>.15f && !WithinHandover(err) && WithinHandover(off)); // the old false alarm
        if (!across) assert(line.centre==0 && std::abs(line.tip-crown*.01*3.7)<1e-4);
        r=settle(.16,0);
        assert(r.Alert(10600) && r.error>.15f && !strcmp(r.Direction(),"BLADE HIGH"));
        r=settle(-.16,0);
        assert(r.Alert(10600) && r.error<-.15f && !strcmp(r.Direction(),"BLADE LOW") && !WithinHandover(line.From(err)));
        assert(trial::CrownGap(road,e)<-.15);                                    // a real cut into the crown
        r=settle(0,.05f);
        assert(r.Alert(10600) && r.tip && !WithinHandover(line.From(err)));      // one tip 18 cm out
    }
}
static void DirectPadReplay() {
    using namespace contour;
    stake::Feature pad;
    pad.pad=true; pad.area=7; pad.elementId=8;
    pad.pts={{0,0,10},{10,0,11},{10,10,11.5},{0,10,10.5}};
    stake::ShapePad(pad);
    trial::Run run{1,1,{}};
    run.project=true;
    run.directPad=std::make_shared<trial::PadSurface>(3,pad);
    assert(run.Area()==7 && run.Feature()==3 && !run.pad && !run.fork);
    pad.pts.clear(); // editor changes cannot alter the armed surface
    trial::Edge e{5,11,5,0,1,0,0,0,4};
    trial::Errors err{};
    Demand d{};
    double y,gx,gz;
    assert(trial::Gradient(run,5,5,&y,&gx,&gz));
    assert(std::abs(y-10.75)<1e-6 && std::abs(gx-.1)<1e-6 && std::abs(gz-.05)<1e-6);
    assert(!trial::CentreLocation(run,e).road && Calculate(run,e,d,err));
    assert(std::abs(d.lift+.25)<1e-5 && std::abs(d.tilt+.4)<1e-5);
    run.workingOffset=.25;
    assert(Calculate(run,e,d,err) && std::abs(d.lift)<1e-5 && std::abs(d.tilt+.4)<1e-5);
    assert(trial::Target(run,5,5,&y) && std::abs(y-11)<1e-6);
    run.tipAllowance=2;
    e.x=2;
    assert(Calculate(run,e,d,err));
    e.x=1.99;
    const auto previous=err;
    assert(!Calculate(run,e,d,err) && err.minus==previous.minus && err.plus==previous.plus);
    assert(!trial::Target(run,-.01,5,&y) && !trial::Gradient(run,-.01,5,&y,&gx,&gz));
    assert(!trial::Target(run,NAN,5,&y));

    // The middle and both tips are inside, but a notch cuts the right half.
    pad={}; pad.pad=true; pad.drawnOutline=true;
    pad.pts={{0,0,10},{10,0,10},{10,10,10},{8,10,10},{8,4,10},{7,4,10},{7,10,10},{0,10,10}};
    stake::ShapePad(pad);
    assert(stake::FollowsOutline(pad) && !stake::PadTop(pad,7.5,5,&y));
    run.directPad=std::make_shared<trial::PadSurface>(3,pad);
    e.x=5; e.width=8;
    for (double x : {1.,5.,9.}) assert(trial::Target(run,x,5,&y));
    assert(!Calculate(run,e,d,err));
    const auto left=trial::CentreLocation(run,e);
    e.x=9;
    assert(!left.SameStretch(trial::CentreLocation(run,e)));
    e.x=5; e.z=3;
    assert(Calculate(run,e,d,err));

    pad.drawnOutline=false;
    pad.pts={{0,0,10},{4,0,10},{0,4,10},{20,20,20}};
    stake::ShapePad(pad);
    stake::TrimPad(pad,6);
    assert(stake::Trimmed(pad));
    run.directPad=std::make_shared<trial::PadSurface>(3,pad);
    assert(trial::Target(run,1,1,&y) && !trial::Target(run,8,8,&y));
}
static void ToothReplay() {
    using namespace trial::blade_midpoint;
    using vehicle_geometry::r9350;
    Frame stick{{0,0,0},{1,0,0},{0,1,0},{0,0,1}};
    {
        const auto& cat=vehicle_geometry::cat245b;
        auto arm=stick, tool=stick;
        cat.Rebase(arm,tool);
        trial::Edge lip;
        assert(cat.Estimate(arm,tool,lip) && lip.width==1.97f);
        assert(std::abs(lip.y-1.2431)<1e-6 && std::abs(lip.z-6.2177)<1e-6);
        tool.up={0,0,1}; tool.forward={0,-1,0};
        assert(cat.Estimate(arm,tool,lip) && std::abs(lip.y-4.7571)<1e-6);
        tool.origin.z+=.05;
        assert(!cat.Estimate(arm,tool,lip));
    }
    Frame bucket=stick;
    bucket.origin.z=5.208;
    trial::Edge tooth{};
    assert(r9350.Estimate(stick,bucket,tooth) && std::abs(tooth.y+1.699)<1e-6 &&
        std::abs(tooth.z-10.039)<1e-6 && tooth.width==r9350.width);
    bucket.up={0,0,1};bucket.forward={0,-1,0};
    assert(r9350.Estimate(stick,bucket,tooth) && std::abs(tooth.y+4.831)<1e-6);
    bucket.origin.y=.05;
    assert(!r9350.Estimate(stick,bucket,tooth));
    bucket.origin.y=0;bucket.up=bucket.across;
    assert(!r9350.Estimate(stick,bucket,tooth));
    // Parked R9350 read from the running game, 28 December 2026. Memory holds
    // both transforms at the definition's origin. The F8 dump of the same pose
    // reports the hinges at (72.478,7.999,94.916) and (68.192,5.240,93.851).
    Frame s{{82.7335,11.6836,98.0536},{-.2768,.0598,.9591},{-.4959,.8460,-.1959},{-.8231,-.5299,-.2045}};
    Frame b{{83.1187,.4757,98.8644},{-.2769,.0598,.9590},{.1488,.9887,-.0187},{-.9493,.1375,-.2826}};
    assert(!r9350.Estimate(s,b,tooth));
    r9350.Rebase(s,b);
    assert(std::hypot(s.origin.x-72.478,s.origin.y-7.999,s.origin.z-94.916)<.005);
    assert(std::hypot(b.origin.x-68.192,b.origin.y-5.240,b.origin.z-93.851)<.005);
    assert(r9350.Estimate(s,b,tooth) && std::abs(tooth.y-(5.240-1.699*.9887+4.831*.1375))<.005);
}
static void StockBucketReplay() {
    ToothReplay();
    using namespace contour;
    std::array<uint8_t,0x1080> carrier{}, bucket{};
    std::array<uintptr_t,90> table{};
    table[0x278/8]=uintptr_t(&Pose);
    uintptr_t m=uintptr_t(carrier.data()), tool=uintptr_t(bucket.data()), vt=uintptr_t(table.data()), iface=tool+0x1058;
    memcpy(carrier.data(),&vt,sizeof vt);
    memcpy(carrier.data()+0x1060,&iface,sizeof iface);
    memcpy(bucket.data()+0x1050,&m,sizeof m);
    carrier[0xCA4]=2;
    auto before=carrier;
    edge={100,11.336,200,0,0,0,1,0,1.397f};
    auto road=trial::Surface(trial::Alignment(trial::Road(edge,90,10)));
    auto run=std::make_shared<trial::Run>(trial::Run{1,m,road});
    run->project=true;
    auto arm=[&] {
        auto s=std::make_shared<Session>(run,Driver::Excavator,GetTickCount64(),Mode::Limit,
            1.397f,Boom::Lift,nullptr,nullptr,tool);
        active.store(s);
        return s;
    };
    excavatorStep=ExcavatorOriginal;
    auto drive=[&](float lift,float stick=0,float curl=0,uintptr_t who=0) {
        const ExcavatorDemand d{lift,stick,curl,.83f,-.42f};
        const auto original=d;
        int n=forwarded;
        DriveExcavator(who ? who : m,&d,.8f,.02f);
        assert(forwarded==n+1 && !memcmp(&original,&d,sizeof d));
        assert(seen.slew==d.slew && seen.auxiliary==d.auxiliary);
    };
    // Flower Hill edge and approach clearance, followed by synthetic passes.
    limiter=Limiter::Hard;
    {
        stake::Feature pad;
        pad.pad=true;
        pad.pts={{95,195,10},{105,195,10},{105,205,10},{95,205,10}};
        stake::ShapePad(pad);
        auto saved=run;
        run=std::make_shared<trial::Run>(trial::Run{1,m,{}});
        run->project=true;
        run->directPad=std::make_shared<trial::PadSurface>(0,pad);
        const auto initial=edge;
        edge.y=10.01;
        auto session=arm();
        drive(-1); assert(session->coverage==Coverage::Full && !seen.boom);
        edge.z=204.8;
        session->Tick(); drive(-1); assert(session->coverage==Coverage::Partial && !seen.boom);
        edge.z=207;
        session->Tick(); drive(-1); assert(session->coverage==Coverage::None && seen.boom==-1);
        Clear(); run=saved; edge=initial;
    }
    // Under-blade road lock: a surveyed cut can brake, its visual extension cannot.
    {
        const auto initial=edge;
        auto saved=run;
        stake::Feature f; f.pts={{80,200,10},{120,200,10}};
        align::Alignment a; a.pts=f.pts;
        run=std::make_shared<trial::Run>(trial::Run{1,m,bank::Make(a,nullptr,0,1,nullptr,{6})});
        run->road.halfWidth=3; run->project=true;
        eg::Grid ground{80,180,.5,81,81}; ground.y.assign(81*81,12.f);
        run->adjacent={{2,2,15},std::make_shared<const eg::Grid>(ground)};
        auto session=arm();
        drive(-1); assert(session->coverage==Coverage::Full && seen.boom==-1);
        edge.z=206; edge.y=11.18;
        session->Tick(); drive(-1);
        assert(session->coverage==Coverage::Full && session->adjacentFace==1 && !seen.boom);
        edge.z=209;
        session->Tick(); drive(-1);
        assert(session->coverage==Coverage::None && !session->adjacentFace && seen.boom==-1);
        edge=initial;
        session->Tick(); drive(-1);
        assert(session->coverage==Coverage::Full && !session->adjacentFace && seen.boom==-1);
        Clear(); run=saved;
    }
    auto s=arm();
    drive(-1);
    assert(s->excavator && seen.boom==-1 && s->coverage==Coverage::Full && !s->limitReads);
    edge.y=10.03;
    s->Tick(); drive(-1,.9f,-.7f);
    assert(seen.boom==0 && seen.stick==.9f && seen.curl==-.7f && s->boomLimited==1);
    s->Tick(); edge.y-=.02; drive(-1,.9f,-.7f);
    assert(!seen.boom && !seen.stick && !seen.curl && s->limitReads==2 && s->stickLimited==1 && s->curlLimited==1);
    assert(!strcmp(s->Status(),"LIMIT") && !Following(GetTickCount64()));
    drive(-1,.9f,-.7f); assert(!seen.stick && !seen.curl && s->limitReads==2);
    drive(1,-.6f,.7f); assert(seen.boom==1 && seen.stick==-.6f && seen.curl==.7f);
    s->Tick(); drive(0); assert(!seen.boom && !seen.stick && !seen.curl);
    drive(-1,0,0,tool); assert(seen.boom==-1);
    edge.z+=40;
    for (unsigned i=0;i<kTimeoutTicks+5;++i) { s->Tick(); drive(-1); assert(seen.boom==-1); }
    assert(s->bucket==Bucket::Outside && s->stopped==Stop::None);
    assert(!strcmp(s->Status(),"OUTSIDE"));
    edge.z-=40;
    edge.y=8.83;
    s->Tick(); drive(0);
    assert(!seen.boom && !strcmp(s->Status(),"BELOW GRADE"));
    s->Tick(); drive(-1); assert(!seen.boom && s->bucket==Bucket::Ready);
    assert(!strcmp(s->Status(),"LIMIT"));
    s->Tick(); drive(1); assert(seen.boom==1);
    edge.y=10.01;
    s->Tick(); drive(0); assert(!seen.boom && !strcmp(s->Status(),"READY"));
    edge.y=10.15;
    s=arm(); drive(-1); const auto hard=seen.boom;
    limiter=Limiter::Soft;
    s=arm(); drive(-1); assert(hard<0 && seen.boom<hard && seen.boom>-1);
    edge.y=10; s->Tick(); drive(-1); assert(!seen.boom);
    limiter=Limiter::Hard;
    run->workingOffset=1.5;
    edge.y=11.51;
    s=arm(); drive(-1); assert(!seen.boom && std::abs(s->gapM.load()-.01)<.001);
    // The same pass near a shoulder, then a bank with one low tooth.
    edge.z+=3.75;
    s->Tick(); drive(-1); assert(s->coverage==Coverage::Partial && !seen.boom);
    limiter=Limiter::Soft;
    s->Tick(); drive(-1); assert(s->coverage==Coverage::None && seen.boom==-1);
    edge.z-=3.75;
    edge.y=11.62; edge.dy=.2f; edge.dz=std::sqrt(.96f);
    s->Tick(); drive(-1); assert(s->coverage==Coverage::Full && s->gapM<0 && !seen.boom);
    edge.dy=0; edge.dz=1;
    // Stock stick and curl release as soon as the cutting edge moves
    // away, just as in 1.3.0.0. No boom assist or lever reversal required.
    limiter=Limiter::Hard;
    edge.y=11.54;
    s=arm(); drive(0,.8f,-.7f);
    s->Tick(); edge.y-=.01; drive(0,.8f,-.7f);
    assert(!seen.stick && !seen.curl);
    s->Tick(); edge.y+=.002; drive(0,.8f,-.7f);
    assert(seen.stick==.8f && seen.curl==-.7f);
    // Fine coordinated cuts use the projected clearance at the lowest tooth.
    // At 6 cm, closing 1 mm/step, the old Hard cap flattened all three to 2.6%.
    auto approach=[&](double gap,double closing,float boom,float stick,float curl) {
        edge.y=11.5+gap+closing;
        s=arm(); drive(boom,stick,curl);
        s->Tick(); edge.y=11.5+gap; drive(boom,stick,curl);
    };
    approach(.06,.001,-.12f,.16f,-.08f);
    assert(seen.boom<-.06f && seen.stick>.09f && seen.curl<-.045f);
    assert(std::abs(seen.boom+.75*seen.stick)<1e-6 && std::abs(seen.curl+.5*seen.stick)<1e-6);
    assert(s->stickLimited==1 && s->curlLimited==1 && s->boomOutput==seen.boom);
    assert(s->stickInput==.16f && s->stickOutput==seen.stick && s->curlInput==-.08f && s->curlOutput==seen.curl);
    drive(0,0,.08f);
    assert(!seen.boom && !seen.stick && seen.curl==.08f); // release and reverse in the same tick
    assert(s->inputLift==0 && s->stickOutput==0 && s->curlInput==.08f && s->curlOutput==.08f);
    approach(.06,.001,0,.16f,-.08f);
    assert(seen.stick>.09f && std::abs(seen.curl+.5*seen.stick)<1e-6);
    approach(.06,.001,.12f,-.16f,0);
    assert(seen.boom==.12f && seen.stick<-.09f && !seen.curl);
    approach(.06,.001,-.12f,0,0);
    assert(std::abs(seen.boom+s->downCap)<1e-6); // one lever
    approach(.06,.001,-.9f,.8f,-.7f);
    assert(std::abs(seen.boom+s->downCap)<1e-6 && seen.stick<.03f); // bulk digging
    approach(.09,.004,-.12f,.16f,-.08f);
    assert(std::abs(seen.boom+s->downCap)<1e-6); // rapid closing
    approach(.047,.001,-.12f,.16f,-.08f);
    assert(!seen.boom && !seen.stick && !seen.curl); // coasting distance reaches the stop
    edge.z+=3.75;
    approach(.06,.001,-.12f,.16f,-.08f);
    assert(s->coverage==Coverage::Partial && std::abs(seen.boom+s->downCap)<1e-6);
    edge.z-=3.75;
    edge.dy=.1f; edge.dz=std::sqrt(.99f);
    approach(.10,.001,-.12f,.16f,-.08f);
    assert(s->coverage==Coverage::Full && !seen.boom && !seen.stick && !seen.curl); // low tip
    edge.dy=0; edge.dz=1;
    limiter=Limiter::Soft;
    approach(.024,.001,-.12f,.16f,-.08f);
    assert(seen.boom<-.10f && seen.stick==.16f && seen.curl==-.08f);
    approach(.013,.001,-.12f,.16f,-.08f);
    assert(!seen.boom && seen.stick<=.12f && seen.curl==-.08f);
    limiter=Limiter::Hard;
    for (double lag:{.05,.15,.4,1.}) {
        double gap=.10, speed=0;
        float last=.16f;
        s=arm();
        for (int i=0;i<400;++i) {
            edge.y=11.5+gap; s->Tick(); drive(-.12f,.16f,-.08f);
            assert(seen.stick-last<.05f); // a slower step cannot restore the entire lever
            last=seen.stick;
            speed+=(.012*(-seen.boom+seen.stick-seen.curl)-speed)*lag;
            gap-=speed;
        }
        assert(gap>0 && -seen.boom+seen.stick-seen.curl<.001f);
    }
    puts("PASS stock multi-axis fine cuts, fast approaches, low tooth, partial coverage and hydraulic lag");
    // Combined lever sweeps. A limiter can only reduce a command toward
    // zero. Test both directions and a second call in the same tick.
    for (auto setting:{Limiter::Soft,Limiter::Hard}) {
        limiter=setting;
        for (int i=0;i<1000;++i) {
            s->Tick();
            edge.y=11.5+.42*std::sin(i*.04);
            for (int k=0;k<2;++k) {
                float lift=std::sin(.05f*i+k), stick=std::cos(.1f*i+k), curl=std::sin(.12f*i-k);
                drive(lift,stick,curl);
                auto reduced=[](float value,float raw){return value*raw>=0 && std::abs(value)<=std::abs(raw);};
                assert(reduced(seen.boom,lift) && reduced(seen.stick,stick) && reduced(seen.curl,curl));
                if (lift>=0) assert(seen.boom==lift);
            }
        }
    }
    // Cofibot's steep-grade report: hold stick and boom together so the bucket
    // travels along the slope. Hydraulics lag the demand. The gap must settle
    // without the stick lurching between the brake and full speed.
    for (auto setting:{Limiter::Hard,Limiter::Soft}) for (float lift:{.3f,.5f,.7f}) for (double lag:{.05,.15,.4}) {
        limiter=setting;
        double gap=setting==Limiter::Hard ? .3 : .15, boom=0, stick=0, low=1, travelled=0;
        float last=1; int lurches=0;
        s=arm();
        for (int i=0;i<400;++i) {
            s->Tick(); edge.y=11.5+gap; drive(lift,1);
            assert(seen.boom==lift && seen.stick>=0 && seen.stick<=1);
            lurches+=std::abs(seen.stick-last)>.25f; last=seen.stick; travelled+=seen.stick;
            boom+=(seen.boom-boom)*lag; stick+=(seen.stick-stick)*lag;
            gap+=.012*(boom-stick); low=std::min(low,gap);
        }
        assert(lurches<=1);                                  // one brake on approach, no staircase
        assert(low>0 && travelled/400>.8*lift);             // above grade and still making progress
    }
    // Without lift the same stick input still stops firmly in Hard, and noise
    // that sinks on balance never earns travel back.
    limiter=Limiter::Hard;
    {
        double gap=.3; s=arm();
        for (int i=0;i<400;++i) { s->Tick(); edge.y=11.5+gap; drive(0,1); gap-=.012*seen.stick; }
        assert(gap>.035 && seen.stick<.001f);
        Motion m; uint64_t t=1; double height=0;
        m.Limit(t,1,0,0,true); assert(m.Limit(++t,1,.002,0,true)==0);
        for (int i=0;i<500;++i) {
            const double closing=i%2 ? -.001 : .0011;
            height-=closing; m.Limit(++t,1,closing,0,true);
            assert(m.output<=.0401);
        }
        assert(height<0 && m.output<=.0401);
        for (int i=0;i<30;++i) m.Limit(++t,1,-.002,0,true);
        assert(m.output==1);                                // a sustained lift frees the stick
        assert(m.Limit(++t,-1,0,0,true)==-1);               // so does reversing it
    }
    // Off reads clearance and coverage but passes every input through.
    limiter=Limiter::Off;
    assert(!strcmp(LimiterName(),"off") && ParseLimiter("off")==Limiter::Off && ParseLimiter("junk")==Limiter::Hard);
    assert(NextLimiter(Limiter::Off)==Limiter::Soft && NextLimiter(Limiter::Soft)==Limiter::Hard && NextLimiter(Limiter::Hard)==Limiter::Off);
    s=arm();
    for (double gap:{.3,.1,.01,-.004}) {
        s->Tick(); edge.y=11.5+gap; drive(-1,.9f,-.7f);
        assert(seen.boom==-1 && seen.stick==.9f && seen.curl==-.7f && std::abs(s->gapM.load()-gap)<.001);
        assert(!strcmp(s->Status(),"GUIDE"));
    }
    assert(!s->limitReads && s->stopped==Stop::None);
    // Switch modes while armed and cutting. Braking starts and ends on the next step.
    limiter=Limiter::Hard;
    s->Tick(); drive(-1); assert(!seen.boom && !strcmp(s->Status(),"LIMIT"));
    limiter=Limiter::Off;
    s->Tick(); drive(-1); assert(seen.boom==-1 && !strcmp(s->Status(),"GUIDE"));
    edge.y=11.2; s->Tick(); drive(-1); assert(seen.boom==-1 && !strcmp(s->Status(),"BELOW GRADE"));
    for (unsigned i=0;i<kTimeoutTicks+5;++i) { s->Tick(); drive(0); }
    assert(s->stopped==Stop::None);
    limiter=Limiter::Hard;
    edge.y=11.51;
    edge.width=1.5f; s->Tick(); drive(-1); assert(s->stopped==Stop::Pose && seen.boom==-1);
    edge.width=1.397f;
    s=arm(); carrier[0x1060]^=1; drive(-1); assert(s->stopped==Stop::Pose && seen.boom==-1);
    carrier=before;
    s=arm(); bucket[0x1050]^=1; drive(-1); assert(s->stopped==Stop::Pose && seen.boom==-1);
    bucket[0x1050]^=1;
    s=arm(); carrier[0xCA4]=0; drive(-1); assert(s->stopped==Stop::Seat && seen.boom==-1);
    carrier=before;
    s=arm(); carrier[0x5BC]=1; drive(-1); assert(s->stopped==Stop::Native && seen.boom==-1);
    carrier=before;
    s=arm(); s->Cancel(Stop::Pause); drive(-1); assert(seen.boom==-1);
    s=arm(); for (unsigned i=0;i<kTimeoutTicks;++i) s->Tick();
    drive(-1); assert(seen.boom==-1 && s->stopped==Stop::Timeout);
    Clear();
    drive(-1); assert(seen.boom==-1 && carrier==before);
    puts("PASS stock digging bucket limiter, pass offset, controls, mount changes, release and fallback");
}
static int flag;
static double result;
static void Boolean(void*,int v) { flag=v; }
static void Number(void*,double v) { result=v; }
static const char* axis="lift";
static const char* ArgumentName(void*,int index,size_t* n) {
    assert(index==1);
    *n=strlen(axis);
    return axis;
}
static void* Data(void* L) { return L; }

static std::map<std::string_view,double> d6xeInputs;
static bool D6XEInput(uintptr_t,std::string_view name,double& value) {
    const auto it=d6xeInputs.find(name);
    if (it==d6xeInputs.end()) return false;
    value=it->second;
    return true;
}
static void D6XEProbeReplay() {
    using namespace contour;
    std::vector<uintptr_t> site(0x11BF0/8+1),tool(0x1050/8+1);
    std::array<uint8_t,0xD00> machine{};
    const auto m=uintptr_t(machine.data());
    uintptr_t mount=uintptr_t(tool.data());
    site[0x11BE8/8]=uintptr_t(&mount);
    tool.back()=m;
    auto& count=site[0x11BF0/8];
    auto& hold=machine[0x5BC];
    auto& seat=machine[0xCA4];
    uintptr_t lua[4]{},global[210]{},context[9]{},input[2]{};
    uint8_t commands[240]{};
    lua[3]=uintptr_t(global);global[0x668/8]=uintptr_t(context);
    context[0]=uintptr_t(input);context[1]=uintptr_t(commands);context[8]=2;
    input[0]=uintptr_t(dtg::g_ib)+0x1D4BF98;input[1]=m;
    const auto clock=fixtureClock;
    auto start=[&](double range=.56) {
        Clear();
        fixtureClock+=1000;
        seat=2;hold=0;count=0;commands[0xE0]=0;
        d6xeInputs={{"range",range},{"steer",0},{"throttle",0},{"blade_lift",0},{"blade_tilt",0},
            {"blade_angle",0},{"blade_pitch",0},{"ripper",0},{"float",0},{"brake",0},{"attach",0}};
        auto p=std::make_shared<Probe>(uintptr_t(site.data()),m,Driver::Script,"",fixtureClock,D6XEInput);
        p->fixedTool=true;
        probe.store(p);
        return p;
    };
    auto leverRead=[&](const char* name,double value) {
        axis=name;
        Lever(lua,value);
        assert(result==value); // Grade callbacks are the only sweep outputs.
    };
    auto sample=[&] {
        leverRead("range",d6xeInputs.at("range"));
        leverRead("steer",0);
        leverRead("blade_lift",0);
        leverRead("blade_tilt",0);
        leverRead("float",0);
        leverRead("blade_angle",0);
    };
    for (double range:{.31,.42,.56,.79,1.0}) {
        const auto p=start(range);
        // No acquisition yet. Neutral reads can't arm a command.
        p->blade=1;p->direction=1;
        leverRead("blade_lift",0);
        assert(!p->read);
        p->direction=0;p->blade=0;
        ++fixtureClock;sample();
        assert(!p->cancelled && p->selectorRead==fixtureClock && !p->direction && !p->read);
        Engaged(lua,0);assert(!flag);
        for (int blade:{1,2}) {
            p->blade=blade;p->read=0;p->direction=0;
            ++fixtureClock;sample();
            assert(p->read==fixtureClock);
            p->direction=1;
            Engaged(lua,0);assert(flag);
            Locked(lua,0);assert(flag==(blade==2));
            Error(lua,99);assert(result==(blade==1?.05:0));
            Cross(lua,99);assert(result==(blade==2?.05:0));
            p->direction=0;
            Engaged(lua,0);assert(!flag);
        }
        assert(p->Finish());
        Engaged(lua,0);assert(!flag);
        assert(p->cancelled && !p->Command(1) && !p->direction && !p->Finish());
    }
    {
        auto p=start();
        sample();p->blade=1;p->direction=1;
        fixtureClock+=250;sample();Engaged(lua,0);
        assert(flag && !p->cancelled);
        ++fixtureClock;leverRead("range",.56);
        assert(p->cancelled && !p->direction);
        const auto stop=p->FirstStop();
        assert(std::string_view(stop.reason)=="command expired" &&
            std::string_view(stop.key)=="range" && stop.value==.56 && stop.at-stop.refresh==251);
    }
    for (double bad:{0.,.5,std::numeric_limits<double>::quiet_NaN()}) {
        auto p=start();
        axis="range";Lever(lua,bad);
        assert(p->cancelled && !p->selectorRead && !p->Finish());
        assert(std::string_view(p->FirstStop().reason)=="invalid range selector");
    }
    {
        auto p=start();
        sample();p->blade=1;
        d6xeInputs["range"]=.79;
        sample();
        assert(p->cancelled && !p->read && !p->Finish());
        d6xeInputs["range"]=.56;
        sample();
        assert(p->cancelled && !p->read);
        p->Cancel("later failure");
        const auto stop=p->FirstStop();
        assert(std::string_view(stop.reason)=="range selector changed or unavailable" && stop.value==.79);
    }
    {
        auto p=start();
        d6xeInputs["range"]=.79;
        leverRead("range",.56); // disagreement with the native effective control
        assert(p->cancelled && !p->selectorRead);
    }
    for (const auto key:{"throttle","steer","blade_lift","blade_tilt","blade_angle",
                        "blade_pitch","ripper","brake","float","attach"}) {
        auto p=start();
        sample();p->blade=2;sample();p->direction=-1;
        d6xeInputs[key]=.2; // including controls absent from the Lua lever calls
        Cross(lua,99);
        const auto stop=p->FirstStop();
        assert(result==99 && p->cancelled && std::string_view(stop.key)==key && stop.value==.2);
        Engaged(lua,0);assert(!flag);
    }
    {
        auto p=start();
        d6xeInputs["float"]=.001;
        sample();
        assert(p->cancelled && std::string_view(p->FirstStop().reason)=="float enabled");
    }
    {
        auto p=start();
        d6xeInputs.erase("blade_pitch");
        sample();
        assert(p->cancelled && std::string_view(p->FirstStop().reason)=="control unavailable");
    }
    {
        auto p=start();
        sample();
        leverRead("unexpected\n",0);
        assert(p->cancelled && std::string_view(p->FirstStop().key)=="unexpected?");
    }
    for (const auto fault:{"hold","seat","mount","release","let go","stop","pause","stale range","stale actuator"}) {
        auto p=start();
        sample();p->blade=1;sample();
        const std::string_view kind=fault;
        if (kind!="let go") p->direction=1;
        if (kind=="hold") hold=1;
        else if (kind=="seat") seat=0;
        else if (kind=="mount") count=1;
        else if (kind=="release") commands[0xE0]=1;
        else if (kind=="let go") Release(lua);
        else if (kind=="stop") StopProbe("stop shortcut");
        else if (kind=="pause") { PauseGuard pause;pause.Frame(fixtureClock,true,true); }
        else {
            fixtureClock+=251;p->refreshed=fixtureClock;
            if (kind=="stale range") p->read=fixtureClock;
            else p->selectorRead=fixtureClock;
        }
        Engaged(lua,0);
        assert(!flag && p->cancelled && p->FirstStop().reason && !p->Finish());
        if (kind=="stale actuator") assert(std::string_view(p->FirstStop().key)=="blade_lift");
        assert(!active.load());
    }
    Clear();axis="lift";fixtureClock=clock;
    puts("PASS D6XE selector acquisition, phase continuity, native direct inputs, cancellation and no rearm");
}

// Valley R10, K11 Giant on a 9.14 m road. The first pose has one tip
// 2.039 m beyond the shoulder. The second is fully inside the bend.
static void TimberRoadReplay() {
    stake::Feature road,pad;
    road.pts={{381.235014,200.997770,30.380451},{393.747709,200.997770,30.074059},
              {400.345312,190.760111,31.416525},{400.345312,166.872239,31.723232},
              {410.355468,166.872239,31.113984}};
    pad.pad=true;
    pad.pts={{357.347142,196.220196,30.504833},{362.807227,189.850097,30.504833},
             {380.097496,189.850097,30.504833},{384.647567,194.400167,30.504833},
             {384.647567,203.727813,30.504833},{377.822461,210.552919,30.504833},
             {357.347142,210.552919,30.504833}};
    stake::ShapePad(pad);
    auto al=align::Build(road,9,[](const auto&){return 15.;},5);
    auto s=bank::Make(al,0,20);
    bank::SmoothGrades(s,30,6);
    s.widths={{0,9.14},{s.total,9.14}};
    auto link=std::make_shared<junction::PadTransition>();
    assert(junction::BuildPad({s,6},pad,{false,0,.2},link.get()));
    trial::Run run{1,1,s};
    run.project=true;
    run.pad=link;
    trial::Edge e{397.049864,31.767221,185.876975,0,-.8956261f,-.23974414f,-.3746692f,0,7.4f};
    trial::Errors err{};
    contour::Demand d{};
    run.tipAllowance=contour::BladeTipAllowance(e.width);
    assert(contour::Calculate(run,e,d,err));
    assert(std::abs(err.centre-.2893814)<1e-5);
    e.x-=.25; // the wider shoulder still covers the tip
    double y;
    assert(trial::Target(run,e.x,e.z,&y) && contour::Calculate(run,e,d,err));
    e={407.061096,31.924886,168.271857,0,-.45128918f,.013213176f,-.8922801f,0,7.4f};
    assert(contour::Calculate(run,e,d,err));
    assert(std::abs(err.centre-.6990719)<1e-5 && std::abs(err.plus-.7389526)<1e-5 &&
           std::abs(err.minus-.6711330)<1e-5);
}

// Stock dozer with S&D tracking and game Hold Grade both on. Offline fixture. The game's
// refresh, its hold command and the clearing of the flag are simulated here.
static uintptr_t toggledSite;
static std::array<uint8_t,0x1D00> shared;
static int FakeToggle(uintptr_t site) { toggledSite=site; shared[0x5BC]=!shared[0x5BC]; return 0; }
static void SharedHoldReplay() {
    using namespace contour;
    shared.fill(0);
    std::array<uintptr_t,90> table{};
    table[0x268/8]=table[0x278/8]=uintptr_t(&Pose);
    const auto m=uintptr_t(shared.data());
    const auto vt=uintptr_t(table.data());
    memcpy(shared.data(),&vt,sizeof vt);
    shared[0xCA4]=2;
    auto put=[&](size_t at,float v) { memcpy(shared.data()+at,&v,sizeof v); };
    const trial::Edge on{100,10.05,200,0,0,0,1,0,4};
    trial::Edge off=on; off.z+=20;
    edge=on;
    auto road=trial::Surface(trial::Alignment(trial::Road({100,10,200,0,0,0,1,0,4},90,10)));
    auto target=std::make_shared<trial::Run>(trial::Run{1,m,road});
    target->project=true; target->tipAllowance=BladeTipAllowance(4);
    hydraulics=Original;
    std::shared_ptr<Session> s;
    // The game's surface, read as a plane through the grading edge.
    auto surface=[&](double y,float gz=0,float offset=0) { put(0x5C0,float(y)); put(0x5D4,gz); put(0x5D8,offset); };
    auto hold=[&](bool v) { shared[0x5BC]=v; };
    auto levers=[&](float lift,float tilt) { put(0x1CE8,lift); put(0x1CEC,tilt); };
    auto arm=[&](bool held) {
        blockedHold=0; holdHandover=.15f; hold(held); levers(0,0); edge=on; surface(10);
        s=std::make_shared<Session>(target,Driver::Dozer,GetTickCount64(),Mode::Full,4.f);
        s->sharesHold=true;
        s->returning.anchor=trial::CentreLocation(*target,edge); s->returning.haveAnchor=true;
        active.store(s);
    };
    // Held arguments are the game's command. Unheld they are the levers.
    auto step=[&](float lift=.8f,float tilt=-.6f) {
        fixtureClock+=20; s->Tick();
        const int n=forwarded;
        Drive(m,lift,.7f,-.3f,tilt,.5f,.02f);
        assert(forwarded==n+1);
    };
    auto native=[&] { return liftOut==.8f && tiltOut==-.6f; };
    auto idle=[&] { return liftOut==0 && tiltOut==0; };
    auto tracks=[&] { return std::abs(liftOut+.5f)<.001f && std::abs(tiltOut)<.001f; };
    auto leave=[&] { edge=off; for (unsigned i=1;i<kReturnTicks;++i) { step(); assert(idle() && s->blade==Blade::Idle); } step(); };

    // Hold Grade alone, then Ctrl+T alone. Both keep their existing rules.
    active.store(nullptr); blockedHold=0; hold(true);
    Drive(m,.8f,.7f,-.3f,-.6f,.5f,.02f); assert(native());
    arm(false);
    step(0,0); assert(tracks() && s->blade==Blade::SD);
    levers(0,0); step(.2f,0); assert(s->stopped==Stop::Manual && liftOut==.2f); // stored levers are ignored unheld
    arm(false); edge=off;
    for (int i=0;i<30;++i) { step(0,0); assert(idle() && s->GraceSeconds()>0 && !s->handovers); }
    arm(true); s->sharesHold=false; step(); assert(s->stopped==Stop::Native && native()); // unverified layout

    // Both on. A large hold command is not a hand on the lever.
    arm(true);
    for (int i=0;i<200;++i) { step(-1,1); assert(tracks() && s->stopped==Stop::None && s->blade==Blade::SD); }
    assert(s->inputLift==0 && Holding(m));
    levers(.09f,-.09f); step(); assert(tracks());
    levers(0,.2f); step(); assert(s->stopped==Stop::Manual && s->inputTilt==.2f && native() && Holding(m));
    // The same lever input with the game surface out of reach moves the blade by hand only.
    arm(true); surface(9); levers(.2f,0); step();
    assert(s->stopped==Stop::Manual && blockedHold==m && liftOut==.2f && tiltOut==0);
    arm(true); shared[0xCCC]=1; step(); assert(s->stopped==Stop::Manual); shared[0xCCC]=0;

    // Off the road, within reach. S&D stays armed far beyond the coverage wait.
    arm(true); step(); leave();
    assert(native() && s->blade==Blade::Game && s->handovers==1 && std::abs(s->holdGap-.05f)<.001f);
    for (int i=0;i<1000;++i) { step(); assert(native() && s->stopped==Stop::None && !s->GraceSeconds() && !Following(fixtureClock)); }
    // Back on, 8 m farther back. Eight steady steps, then S&D takes over.
    edge=on; edge.x=92;
    for (unsigned i=1;i<kReturnTicks;++i) { step(); assert(native()); }
    step(); assert(tracks() && s->blade==Blade::SD && s->returns==1 && Following(fixtureClock));
    // Too high above the S&D road, or one tip out of reach. Hold Grade keeps the blade.
    leave(); edge=on; edge.y=10.4;
    for (int i=0;i<40;++i) { step(); assert(native() && std::abs(s->roadGap-.4f)<.001f); }
    edge.y=10.05; edge.dy=.1f; edge.dz=std::sqrt(.99f); // centre 5 cm, one tip 25 cm
    for (int i=0;i<40;++i) { step(); assert(native() && s->blade==Blade::Game); }
    edge=on;
    for (unsigned i=0;i<kReturnTicks;++i) step();
    assert(tracks() && s->returns==2);

    // One missed step is not a handover, and neither side moves the blade in between.
    edge=off; step(); assert(idle());
    edge=on; for (unsigned i=1;i<kReturnTicks;++i) { step(); assert(idle()); }
    step(); assert(tracks() && s->handovers==2);
    // A tip off the S&D road with its centre still on it hands over as well.
    edge.z+=3.75; edge.width=6; s->edgeWidth=0; for (unsigned i=0;i<kReturnTicks;++i) step();
    assert(native() && s->handovers==3);

    // Out of reach: nothing is sent and the hold is blocked until released.
    for (double gap:{.16,.5,-.2}) {
        arm(true); step(); surface(10.05-gap); leave();
        assert(idle() && s->blade==Blade::Idle && blockedHold==m && s->refusals==1 && s->stopped==Stop::None);
        step(); assert(idle() && s->refusals==1);
        hold(false); blockedHold=0;              // released, S&D alone keeps its usual wait
        step(0,0); assert(idle() && s->GraceSeconds()>0);
        edge=on; for (unsigned i=0;i<kReturnTicks;++i) step(0,0);
        assert(tracks());
    }
    // The centre is within reach but a banked game surface would let one tip dig.
    arm(true); step(); surface(10,.12f); leave();
    assert(idle() && blockedHold==m && std::abs(s->holdGap)>.15f);
    arm(true); holdHandover=.3f; step(); surface(10,.12f); leave(); assert(native());
    // The game's grade offset moves its surface.
    arm(true); step(); surface(9.5,0,.5f); leave(); assert(native());
    arm(true); step(); surface(10,0,.5f); leave(); assert(idle() && blockedHold==m);
    put(0x5C0,NAN); blockedHold=0; step(); assert(blockedHold==m && idle());
    // Off never hands over, however close.
    arm(true); holdHandover=0; step(); surface(10.05); leave(); assert(idle() && blockedHold==m);

    // A hold that drops itself leaves S&D running, on the road and off it.
    arm(true); step(); hold(false); step(0,0); assert(tracks() && s->stopped==Stop::None);
    hold(true); step(); assert(tracks());
    leave(); step(); assert(s->blade==Blade::Game);
    hold(false); step(0,0);
    assert(idle() && s->blade==Blade::SD && s->stopped==Stop::None && s->GraceSeconds()>4.9);
    for (int i=0;i<249;++i) step(0,0);
    step(0,0); assert(s->stopped==Stop::GraceExpired);

    // The player turns S&D off, as StopContour does. The hold needs the same reach.
    auto turnOff=[&] { GateHold(*s); Clear(); Drive(m,.8f,.7f,-.3f,-.6f,.5f,.02f); };
    auto kept=[&] { return native() && !blockedHold && Holding(m); };
    auto refused=[&] { return idle() && blockedHold==m && s->refusals==1; };
    arm(true); step(); turnOff(); assert(kept() && s->handovers==1);
    for (double y:{9.,10.25}) { arm(true); step(); surface(y); turnOff(); assert(refused()); }
    levers(.4f,0); Drive(m,.8f,.7f,-.3f,-.6f,.5f,.02f); assert(liftOut==.4f && tiltOut==0); // only the hand moves it
    arm(true); step(); surface(10,.12f); turnOff(); assert(refused());     // one tip out of reach
    arm(true); step(); put(0x5C0,NAN); turnOff(); assert(refused());
    arm(true); holdHandover=0; surface(10.05); step(); turnOff(); assert(refused());
    arm(true); step(); leave(); surface(9); holdHandover=0; turnOff(); assert(kept() && s->handovers==1); // already its blade
    arm(true); step(); surface(9); edge=off; step(); assert(s->blade==Blade::Idle); turnOff(); assert(refused());
    arm(false); step(0,0); GateHold(*s); Clear(); Drive(m,.2f,.7f,-.3f,.1f,.5f,.02f);
    assert(liftOut==.2f && tiltOut==.1f && !blockedHold && !s->handovers); // Ctrl+T alone
    // S&D ending by itself follows the same rule. Pause, seat and co-op stops.
    for (auto why:{Stop::Pause,Stop::Target,Stop::Timeout}) {
        arm(true); surface(9); step(); s->Cancel(why); step(); assert(idle() && blockedHold==m);
        arm(true); step(); s->Cancel(why); step(); assert(native() && !blockedHold);
        arm(true); step(); leave(); surface(9); s->Cancel(why); step(); assert(native() && !blockedHold); // already its blade
    }
    arm(true); step(); leave();
    PauseGuard pause; pause.Frame(1000,true,true); step(); assert(s->stopped==Stop::Pause && native());
    arm(true); surface(9); step(); s->Cancel(Stop::Seat); step(); assert(native() && !blockedHold); // left to the game
    arm(true); shared[0xCA4]=0; step(); assert(s->stopped==Stop::Seat); shared[0xCA4]=2;

    // The grade offset is part of the target. A pass replaces it. Neither is added twice.
    auto raised=std::make_shared<trial::Run>(*target); raised->workingOffset=.3;
    for (bool pass:{false,true}) {
        arm(true); put(0x5D8,.3f);
        if (pass) raised->workingOffset=1.5;
        s=std::make_shared<Session>(raised,Driver::Dozer,GetTickCount64(),Mode::Full,4.f);
        s->sharesHold=true; s->onPass=pass; s->gameOffset=pass ? 0 : .3; active.store(s);
        edge.y=10.05+raised->workingOffset;
        step(); assert(tracks());
        put(0x5D8,.6f); step(); assert(tracks()); // locked until rearmed
    }

    // DT-0442. Astride a crown, Hold Grade returns the blade on the line S&D follows there, where the
    // tips stand 18 cm over a 5% road. Too high, or cutting the crown, it keeps the blade.
    {
        stake::Feature f; f.area=0; f.crown=5;
        f.pts={{60,200,10},{140,200,10}}; f.pts[0].id=1; f.pts[1].id=2;
        auto over=std::make_shared<trial::Run>(trial::Run{1,m,bank::Make(align::Build(f,0,[](const auto&){return 20.;},5),nullptr,20,1,nullptr,{8})});
        over->project=true; over->tipAllowance=2.22; over->road.halfWidth=4;
        for (const double across:{0.,.3}) for (const double lift:{0.,.16,-.16}) {
            arm(true); surface(10);
            edge.width=7.4f; edge.y=10; edge.z=200+across;
            Demand d{};
            trial::Errors err{};
            for (int i=0;i<60;++i) {
                assert(Calculate(*over,edge,d,err));
                edge.y+=float(d.lift); edge.dy-=float(d.tilt/edge.width);
            }
            assert(err.plus>.17f && !WithinHandover(err));
            edge.y+=float(lift);
            s=std::make_shared<Session>(over,Driver::Dozer,GetTickCount64(),Mode::Full,7.4f);
            s->sharesHold=true; s->blade=Blade::Game;
            s->returning.anchor=trial::CentreLocation(*over,edge); s->returning.haveAnchor=true;
            active.store(s);
            for (unsigned i=1;i<kReturnTicks;++i) { step(); assert(native() && !s->returns); }
            step();
            if (lift) assert(native() && !s->returns && s->blade==Blade::Game && std::abs(s->roadGap-lift)<.001f);
            else assert(s->returns==1 && s->blade==Blade::SD && std::abs(liftOut)<.01f && std::abs(tiltOut)<.01f && !s->bladeWarning.latest.load().since);
        }
    }

    // Main thread release. Only the seated machine, and never a toggle that would engage.
    const auto savedBuild=dtg::g_b; const auto savedLoader=dtg::g_ml;
    std::vector<uint8_t> site(0x18000);
    const auto base=uintptr_t(site.data());
    uintptr_t rows[]={m};
    *reinterpret_cast<uintptr_t**>(base+0x15760)=rows;
    *reinterpret_cast<size_t*>(base+0x15768)=1;
    *reinterpret_cast<int64_t*>(base+0x15690)=1;
    *reinterpret_cast<int*>(base+0x15B60)=2;
    MLApi api{};
    api.Controlled=[](uintptr_t v) { return dtg::MachineAt(v,*reinterpret_cast<int*>(v+0x15B5C)); };
    dtg::g_b=&dtg::kPublic; dtg::g_ml=&api;
    hold(true); blockedHold=m; toggledSite=0;
    assert(!ReleaseBlockedHold(base,nullptr) && blockedHold==m && Holding(m));
    assert(ReleaseBlockedHold(base,FakeToggle) && toggledSite==base && !Holding(m) && !blockedHold);
    toggledSite=0; assert(!ReleaseBlockedHold(base,FakeToggle) && !toggledSite);
    blockedHold=m; assert(ReleaseBlockedHold(base,FakeToggle) && !toggledSite && !Holding(m)); // dropped by itself
    hold(true); blockedHold=m+8;
    assert(!ReleaseBlockedHold(base,FakeToggle) && !toggledSite && !blockedHold && Holding(m)); // another seat
    dtg::g_b=savedBuild; dtg::g_ml=savedLoader;
    Clear(); holdHandover=.15f; blockedHold=0;
    puts("PASS stock dozer with Hold Grade: levers, handover both ways, tips, Off, self-drop, offset, pass and stops (simulated)");
}

int main() {
    dtg::g_b = &dtg::kPublic;
    DirectPadReplay();
    CrownReplay();
    SharedHoldReplay();
    TimberRoadReplay();
    StockBucketReplay();
    using namespace contour;
    std::array<uint8_t,0xD00> vehicle{}, other{};
    std::array<uintptr_t,90> table{};
    table[0x278/8]=uintptr_t(&Pose);
    auto p=uintptr_t(table.data());
    memcpy(vehicle.data(),&p,sizeof p);
    vehicle[0xCA4]=2;
    const auto m=uintptr_t(vehicle.data());
    // The mounted tool belongs to the exact carrier, even on duplicate machines.
    std::vector<uintptr_t> site(0x11bf0/8+1),tool(0x1050/8+1),second(tool);
    uintptr_t list[]{uintptr_t(tool.data()),uintptr_t(second.data())}, matched=42;
    site[0x11be8/8]=uintptr_t(list);site[0x11bf0/8]=2;
    auto lookup=[&]{return grade_vehicle::Mounted(uintptr_t(site.data()),m,matched);};
    second.back()=uintptr_t(other.data());
    assert(lookup() && !matched);
    tool.back()=m;assert(lookup() && matched==list[0]);
    second.back()=m;assert(!lookup());
    site.back()=4097;assert(!lookup());
    // A fixed native colour and a 2 m native offset must not affect S&D.
    vehicle[0x5DC]=6;
    float offset=2;
    memcpy(vehicle.data()+0x5D8,&offset,sizeof offset);
    const auto before=vehicle;
    edge={100,10.05,200,0,0,0,1,0,4};
    auto road=trial::Surface(trial::Alignment(trial::Road(edge,90,10)));
    auto target=std::make_shared<trial::Run>(trial::Run{1,m,road});
    target->tipAllowance=BladeTipAllowance(edge.width);
    assert(target->tipAllowance==1.25 && BladeTipAllowance(3.658)==1.25);
    {
        auto working = *target;
        Demand finished{}, raised{};
        trial::Errors err{};
        assert(Calculate(working,edge,finished,err));
        working.workingOffset = 1.5;
        assert(Calculate(working,edge,raised,err));
        assert(std::abs(raised.lift-finished.lift-1.5)<1e-5 && raised.tilt==finished.tilt);
    }
    auto arm=[&](Driver driver=Driver::Dozer) {
        active.store(std::make_shared<Session>(target,driver,GetTickCount64()));
    };
    auto drive=[&](uintptr_t machine,float lift=0,float tilt=0){
        const int n=forwarded;
        Drive(machine,lift,.7f,-.3f,tilt,.5f,.02f);
        assert(forwarded==n+1);
    };
    hydraulics=Original;
    {
        stake::Feature pad;
        pad.pad=true;
        pad.pts={{95,195,10},{105,195,10},{105,205,10},{95,205,10}};
        stake::ShapePad(pad);
        auto saved=target;
        target=std::make_shared<trial::Run>(trial::Run{1,m,{}});
        target->project=true;
        target->directPad=std::make_shared<trial::PadSurface>(0,pad);
        arm(); drive(m);
        auto s=active.load();
        assert(s->HasSample() && liftOut<0 && tiltOut==0);
        edge.z=204;
        s->Tick(); drive(m);
        assert(s->GraceSeconds()>0 && !liftOut && !tiltOut);
        edge.z=200;
        for (unsigned i=0;i<kReturnTicks;++i) { s->Tick(); drive(m); }
        assert(s->recovered==1 && s->HasSample() && liftOut<0);
        drive(m,.25f);
        assert(s->stopped==Stop::Manual && liftOut==.25f);
        Clear(); target=saved;
    }
    // Solo stock response on a descending cut and around the public
    // 10 cm saturation point, without a near-start gate or blocked timer.
    {
        auto prior=edge;
        arm();
        auto s=active.load();
        for (double gap:{1.543,.667,.328,.1,.05,.0,-.05,-.1}) {
            edge.y=10+gap;
            s->Tick(); drive(m);
            assert(std::abs(liftOut-std::clamp(-10*gap,-1.,1.))<.001 && tiltOut==0);
            assert(s->commandedLift==liftOut && s->commandedTilt==tiltOut);
        }
        edge.y=10.667;
        for (unsigned i=0;i<=kBlockedTicks;++i) {s->Tick();drive(m);}
        assert(s->loweringStalled && liftOut==-1 && s->stopped==Stop::None);
        edge.y-=.02; s->Tick(); drive(m);
        assert(!s->loweringStalled && liftOut==-1);
        // A real crown between the centre and a tip must still be protected.
        stake::Feature f; f.area=0; f.crown=5;
        f.pts={{60,200,10},{140,200,10}};f.pts[0].id=1;f.pts[1].id=2;
        auto crowned=std::make_shared<trial::Run>(trial::Run{1,m,bank::Make(align::Build(f,0,[](const auto&){return 20.;},5),nullptr,20,1,nullptr,{8})});
        crowned->project=true; crowned->road.halfWidth=4;
        edge.y=10;edge.z=201;
        s=std::make_shared<Session>(crowned,Driver::Dozer,GetTickCount64(),Mode::Full,4.f);
        active.store(s);
        trial::Errors err{};
        assert(trial::Sample(*crowned,edge,0,&err) && trial::LineOver(*crowned,edge,err).centre>.01);
        drive(m);
        assert(std::abs(liftOut-10*(trial::LineOver(*crowned,edge,err).centre-err.centre))<.001);
        drive(m,.11f);
        assert(s->stopped==Stop::Manual && !s->commandedLift && !s->commandedTilt);
        edge=prior;
        Clear();
    }
    drive(m,.2f,.4f);
    assert(liftOut==.2f && tiltOut==.4f);
    arm();
    drive(uintptr_t(other.data()),.2f,.4f);
    assert(liftOut==.2f && tiltOut==.4f && !active.load()->updates);
    drive(m,.02f,-.03f);
    assert(active.load()->inputLift==.02f && active.load()->inputTilt==-.03f);
    assert(std::abs(liftOut+.5f)<.001 && tiltOut==0 && vehicle==before);
    edge.x+=15;
    drive(m);
    assert(std::abs(tiltOut)==1 && vehicle==before);
    drive(m,.25f);
    assert(active.load()->stopped==Stop::Manual && liftOut==.25f && active.load()->inputLift==.25f);
    drive(m);
    assert(!liftOut && !tiltOut);
    arm();
    vehicle[0xCCC]=1;
    drive(m);
    assert(active.load()->stopped==Stop::Manual && !liftOut && active.load()->floatState==1);
    vehicle[0xCCC]=0;
    arm();
    vehicle[0x5BC]=1;
    drive(m,.65f,-.3f);
    assert(active.load()->stopped==Stop::Native && liftOut==.65f && tiltOut==-.3f);
    Clear();
    assert(vehicle[0x5BC]==1);
    vehicle[0x5BC]=0;
    arm();
    const auto banked=edge;
    edge.z+=2.65;
    drive(m);
    assert(active.load()->HasSample() && tiltOut!=0);
    // The 8 m road's 2.67 m shoulder allowance keeps a 4 m blade's tips in
    // whenever its centre is on the road. Use a 6 m blade to put one tip out.
    edge.z+=1.10; edge.width=6;
    uint64_t stepMs = 16;
    auto advance=[&] { fixtureClock += stepMs; active.load()->Tick(); drive(m); };
    // At 60 Hz the former 250-tick deadline would expire during this drive.
    for (unsigned i=0;i<278;++i) {
        advance();
        assert(!liftOut && !tiltOut && !Following(GetTickCount64()));
    }
    assert(active.load()->GraceSeconds()>.5 && active.load()->GraceSeconds()<.7);
    edge=banked;
    for (unsigned i=1;i<kReturnTicks;++i) {
        advance();
        drive(m); // a duplicate callback gets no stability vote
        assert(!liftOut && !tiltOut && !active.load()->HasSample());
    }
    advance();
    assert(active.load()->recovered==1 && tiltOut!=0 && active.load()->HasSample());
    for (const uint64_t interval : {16, 20, 33}) {
        stepMs = interval;
        edge = banked;
        arm();
        advance();
        edge.z += 3.75; edge.width = 6;
        advance();
        const auto deadline = active.load()->coverageDeadlineMs.load();
        assert(deadline == fixtureClock + 5000);
        while (fixtureClock + stepMs < deadline) advance();
        assert(active.load()->stopped==Stop::None && !liftOut && !tiltOut);
        edge=banked;
        stepMs = deadline - fixtureClock;
        advance(); // coverage at the deadline is too late
        assert(active.load()->stopped==Stop::GraceExpired && !liftOut && !tiltOut);
    }
    stepMs = 16;
    auto loseCentre=[&] {
        edge=banked;
        arm();
        drive(m);
        edge.z+=4.01;
        advance();
        assert(active.load()->coverageDeadlineMs && !liftOut && !tiltOut);
    };
    loseCentre();
    vehicle[0x5BC]=1;
    drive(m,.32f,.28f);
    assert(active.load()->stopped==Stop::Native && liftOut==.32f && tiltOut==.28f);
    vehicle[0x5BC]=0;
    loseCentre();
    drive(m,0,.12f);
    assert(active.load()->stopped==Stop::Manual && tiltOut==.12f);
    edge=banked;
    for (unsigned i=0;i<kReturnTicks+2;++i) advance();
    assert(!liftOut && !tiltOut);
    loseCentre();
    contour::PauseGuard waitingPause;
    waitingPause.Frame(107,true,true);
    assert(active.load()->stopped==Stop::Pause);
    loseCentre();
    auto beforeToggle=active.load();
    Clear();
    assert(!active.load() && beforeToggle->stopped==Stop::Seat);
    loseCentre();
    edge.dx=NAN;
    advance();
    assert(active.load()->stopped==Stop::Pose);
    edge=banked;
    arm();
    drive(m);
    auto session=active.load();
    session->Tick();
    for (unsigned i=1;i<kTimeoutTicks;++i) session->Tick();
    assert(session->stopped==Stop::None);
    drive(m);
    session->Tick();
    assert(!session->idleTicks);
    for (unsigned i=0;i<kTimeoutTicks;++i) session->Tick();
    assert(session->stopped==Stop::Timeout);
    // A rendered Escape menu stops ticks. No new arm until play advances,
    // and the old session stays dead even if the next machine step comes first.
    PauseGuard pause;
    arm();
    drive(m);
    pause.Tick();
    pause.Frame(1000,true,true);
    assert(pause.blocked && active.load()->stopped==Stop::Pause);
    pause.Frame(1016,false,true);
    assert(pause.blocked);
    pause.Tick();
    drive(m);
    assert(!liftOut && !tiltOut && vehicle==before);
    pause.Frame(1024,false,true);
    assert(!pause.blocked && !Following(GetTickCount64()));
    drive(m);
    assert(!liftOut && !tiltOut && active.load()->updates==1);
    // MAN-PAUSE-1. A quick menu visit can resume simulation before the
    // next rendered frame. Neither the tick nor the frame may rearm it.
    arm();
    drive(m);
    pause.Tick();
    pause.Frame(1040,true,true);
    assert(pause.blocked && active.load()->stopped==Stop::Pause);
    pause.Tick();
    drive(m);
    assert(!liftOut && !tiltOut);
    pause.Frame(1056,false,true);
    drive(m);
    assert(!pause.blocked && !liftOut && !tiltOut && active.load()->updates==1);
    // A fresh manual arm works. One long F8 stall cannot consume the pause
    // interval, but continuously rendering with zero steps must release.
    arm();
    drive(m);
    pause.Frame(4024,false,true);
    assert(!pause.blocked && active.load()->HasSample());
    pause.Tick();
    pause.Frame(4032,false,true);
    for (unsigned i=1;i<25;++i) pause.Frame(4032+i*10,false,true);
    assert(!pause.blocked && active.load()->HasSample());
    pause.Frame(4282,false,true);
    assert(pause.blocked && active.load()->stopped==Stop::Pause);
    pause.Tick();
    pause.Frame(4300,false,true);
    drive(m);
    assert(!liftOut && !tiltOut && vehicle==before);
    // A shoulder may support the tip. It must never extend the end of a road.
    double y;
    const double allowance=target->tipAllowance;
    assert(!trial::Target(road,89.9,200,&y,allowance));
    road.widths={{0,6},{road.total,6}};
    assert(trial::Target(road,115,203.7,&y,allowance));
    assert(std::abs(y-(10+3.7*bank::Cross(road,25)))<1e-5);
    assert(trial::Target(road,115,204.9,&y,allowance));  // 2 m shoulder allowance on 6 m
    assert(!trial::Target(road,115,205.1,&y,allowance));
    // Model the shared scripted step accessor. No script or game state is written.
    uintptr_t lua[4]{},global[210]{},context[9]{},input[2]{};
    uint8_t commands[240]{};
    lua[3]=uintptr_t(global); global[0x668/8]=uintptr_t(context);
    context[0]=uintptr_t(input); context[1]=uintptr_t(commands); context[8]=2;
    input[0]=uintptr_t(dtg::g_ib)+0x1D4BF98; input[1]=m;
    engaged=locked=Boolean; error=cross=Number; originalStep=Data;
    // Automatic calibration owns one control only, with no latched output.
    Clear();argument=ArgumentName;lever=Number;
    auto testProbe=std::make_shared<Probe>(1,m,Driver::Script,"bucket",fixtureClock);
    probe.store(testProbe);
    axis="bucket";Lever(lua,0);assert(result==0 && testProbe->read==fixtureClock);
    testProbe->direction=-1;
    input[1]=uintptr_t(other.data());Lever(lua,0);assert(result==0);
    input[1]=m;Lever(lua,0);assert(result==-.55);
    axis="stick";Lever(lua,0);assert(result==0);
    Lever(lua,.3);assert(result==.3 && testProbe->cancelled);
    axis="bucket";Lever(lua,0);assert(result==0);
    testProbe=std::make_shared<Probe>(1,m,Driver::Script,"blade_tilt",fixtureClock);
    testProbe->blade=2;testProbe->direction=1;probe.store(testProbe);
    axis="blade_tilt";Lever(lua,0);assert(result==0);
    Engaged(lua,0);assert(flag);Locked(lua,0);assert(flag);
    Error(lua,99);assert(result==0);Cross(lua,99);assert(result==.05);
    fixtureClock+=251;
    Engaged(lua,0);assert(!flag && testProbe->cancelled);
    Cross(lua,99);assert(result==99);
    Clear();axis="lift";
    D6XEProbeReplay();
    // K11 on a 6 m road. Its 0.7 m overhang leaves 1.55 m to steer
    // before the 2.25 m shoulder cap stops supporting the outer tip.
    auto narrow=std::make_shared<trial::Run>(*target);
    narrow->road=road;
    narrow->tipAllowance=BladeTipAllowance(7.4f);
    assert(std::abs(narrow->tipAllowance-2.22)<1e-6);
    auto giant=std::make_shared<Session>(narrow,Driver::Script,GetTickCount64(),Mode::Full,7.4f);
    active.store(giant);
    edge.width=7.4f;
    for (unsigned i=0;i<100;++i) {
        edge.z=banked.z+(i%2 ? 1.55 : -1.55);
        giant->Tick();
        Engaged(lua,0); assert(flag && giant->HasSample());
        Error(lua,5); assert(giant->liftReads==i+1);
        Cross(lua,5); assert(giant->crossReads==i+1);
        assert(std::abs(result+7.4*bank::Cross(road,25))<1e-5);
    }
    edge.z=banked.z+1.56;
    for (unsigned i=1;i<50;++i) {
        giant->Tick();
        Engaged(lua,0); assert(!flag && giant->tipMisses==1 && giant->stopped==Stop::None);
        Error(lua,9); assert(result==9);
        Cross(lua,9); assert(result==9);
    }
    edge.z=banked.z+.25;
    for (unsigned i=0;i<kReturnTicks;++i) {
        giant->Tick();
        Engaged(lua,0); assert(flag==(i+1==kReturnTicks));
    }
    assert(giant->recovered==1);
    // Flower Hill's 10 degree bank. A blade parallel to the design must
    // demand zero tilt even with one or both tips beyond the road surface.
    auto steep = *narrow;
    steep.road.e=steep.road.cv[0].e=std::tan(10*align::kPi/180);
    for (int sign : {-1,1}) {
        steep.road.cv[0].turn=sign;
        const double slope=bank::Cross(steep.road,25);
        assert(std::abs(std::abs(slope)-std::tan(10*align::kPi/180))<1e-6);
        for (double off : {-1.55,0.,1.55}) {
            auto e=edge;
            e.z=banked.z+off; e.y=10+off*slope;
            e.dz=float(1/std::hypot(1.,slope)); e.dy=float(e.dz*slope);
            Demand d; trial::Errors err;
            assert(Calculate(steep,e,d,err));
            assert(std::abs(d.tilt)<1e-5 && std::abs(d.lift)<1e-5);
        }
    }
    trial::Errors errors{};
    assert(!trial::Sample(road,edge,0,&errors)); // no steering allowance in the standalone trial
    edge.width=10.6f; edge.z=banked.z;
    assert(!trial::Sample(*narrow,edge,0,&errors)); // overhang exceeds 2.25 m
    edge.width=7.4f; edge.x=90.1; edge.dx=.1f; edge.dz=.995f;
    assert(!trial::Sample(*narrow,edge,0,&errors)); // no extension past the road start
    {   // Shoulder allowance: one third of the road width past each edge.
        using junction::Road;
        auto same=[](double a,double b){ return std::abs(a-b)<1e-9; };
        assert(same(Road::ShoulderAllowance(3.66),2.44));
        assert(Road::TipMargin(0,2.75,3.66)==0);                  // standalone trial: none
        assert(same(Road::TipMargin(1.65,2.75,3.66),2.44));       // K8 on 7.32 m: shoulder wins
        assert(same(Road::TipMargin(2.22,3.7,3.0),2.25));         // K11 on 6 m: blade cap wins
        assert(same(Road::TipMargin(1.65,2.75,6.0),4.0));         // 12 m road: past the 2.25 m cap
        // The Valley K8 refusals put the outside tip up to 5.99 m from the centreline.
        auto valley=*narrow;
        valley.road.widths={{0,7.32},{valley.road.total,7.32}};
        valley.tipAllowance=BladeTipAllowance(5.5);
        auto k8=banked;
        k8.width=5.5f;
        k8.z+=3.25;
        assert(trial::Sample(valley,k8,0,&errors));
        k8.z+=.25;
        assert(!trial::Sample(valley,k8,0,&errors)); // tip still has a finite boundary
        // The refusal says how far out the blade is, and says nothing once it samples.
        k8.z-=.25;
        assert(trial::OutsideRoad(valley,k8).centre==0 && trial::OutsideRoad(valley,k8).tip<1e-9);
        k8.z+=.3;
        const double tip=trial::OutsideRoad(valley,k8).tip;
        assert(trial::OutsideRoad(valley,k8).centre==0 && tip>0 && tip<=.3);
        k8.z+=20;
        const double centre=trial::OutsideRoad(valley,k8).centre;
        k8.x+=2;
        assert(centre>15 && std::abs(std::abs(trial::OutsideRoad(valley,k8).centre-centre)-2)<.05);
        const std::string why=trial::Explain(*narrow,edge);
        assert(why.find("edge=(")!=std::string::npos && why.find("plus=(")!=std::string::npos &&
               why.find("minus=(")!=std::string::npos && why.find("OUT")!=std::string::npos);
    }
    edge=banked;
    arm(Driver::Script);
    Locked(lua,0); assert(flag); // first-tick tilt lever can release before engaged()
    assert(Release(lua)==lua && active.load()->stopped==Stop::Manual);
    Engaged(lua,0); assert(!flag);
    arm(Driver::Script);
    Engaged(lua,0); assert(flag==1);
    Engaged(lua,0); assert(flag==1 && active.load()->updates==1);
    assert(!Following(GetTickCount64()));
    Error(lua,5); assert(std::abs(result+.05)<.001);
    Cross(lua,5); assert(std::abs(std::abs(result)-.24)<.001);
    assert(Following(GetTickCount64()));
    active.load()->Tick();
    Error(lua,5); assert(result==5);
    edge.z+=3.75; edge.width=6;
    Engaged(lua,0); assert(!flag);
    for (int i=0; i<30; ++i) Engaged(lua,0);
    assert(active.load()->tipMisses==1 && active.load()->stopped==Stop::None);
    Locked(lua,0); assert(flag); // tilt input can still release while waiting
    Error(lua,5); assert(result==5);
    Cross(lua,4); assert(result==4);
    edge=banked;
    for (unsigned i=0;i<kReturnTicks;++i) {
        active.load()->Tick();
        Engaged(lua,0); assert(flag==(i+1==kReturnTicks));
    }
    assert(active.load()->recovered==1);
    input[1]=uintptr_t(other.data());
    Engaged(lua,0); assert(!flag);
    Error(lua,5); assert(result==5);
    input[1]=m;
    assert(Release(lua)==lua && active.load()->stopped==Stop::Manual);
    arm(Driver::Script);
    Engaged(lua,0); assert(flag);
    pause.Frame(4400,true,true);
    pause.Tick();
    pause.Frame(4416,false,true);
    Engaged(lua,0); assert(!flag && active.load()->stopped==Stop::Pause);
    Locked(lua,0); assert(!flag);
    Error(lua,5); assert(result==5);
    Cross(lua,4); assert(result==4);
    arm(Driver::Script);
    vehicle[0x5BC]=1;
    Error(lua,2.5); assert(result==2.5 && active.load()->stopped==Stop::Native);
    Clear();
    vehicle[0x5BC]=0;
    auto height = std::make_shared<Session>(target,Driver::Script,GetTickCount64(),Mode::Elevation,4.f);
    active.store(height);
    Engaged(lua,0); assert(flag);
    Locked(lua,0); assert(!flag);
    Cross(lua,9); assert(result==9 && !height->crossReads);
    Error(lua,9); assert(std::abs(result+.05)<.001 && height->liftReads==1);
    edge.width=3;
    height->Tick();
    Engaged(lua,0); assert(!flag && height->stopped==Stop::Pose);
    edge=banked;
    // PC900-style fixed bucket: stay armed across a swing, yield to the
    // operator, then blend in once per machine step over the new cut.
    auto project=std::make_shared<trial::Run>(*target);
    project->project=true; project->tipAllowance=0;
    // A native servo supplies measurements only. Ignore Hard even over a partial cut.
    {
        auto padRun=std::make_shared<trial::Run>(*project);
        padRun->site=uintptr_t(site.data());
        stake::Feature pad;
        pad.pad=true; pad.area=5; pad.elementId=7;
        pad.pts={{90,190,10},{110,190,10},{110,210,10},{90,210,10}};
        stake::ShapePad(pad);
        padRun->directPad=std::make_shared<trial::PadSurface>(0,pad);
        site.back()=2;tool.back()=m;second.back()=0;
        auto guide=std::make_shared<Session>(padRun,Driver::Guidance,fixtureClock,Mode::Guidance,
                                            4.f,Boom::None,nullptr,nullptr,list[0]);
        active.store(guide);
        const auto saved=edge;
        const auto setting=limiter.exchange(Limiter::Hard);
        edge={100,10.05,200,0,0,.1f,.9949874f,0,4};
        Demand d{};
        auto read=[&]{guide->Tick();return Measure(*guide,d);};
        assert(guide->BucketGuide() && !guide->excavator && read() && guide->HasSample());
        assert(std::abs(guide->gapM.load()+.15)<.001 && guide->downScale==1);
        axis="boom";Lever(lua,-1);assert(result==-1 && !guide->limitReads);
        edge.z=209;
        for (unsigned i=0;i<kTimeoutTicks+2;++i) assert(!read() && !guide->HasSample());
        assert(guide->coverage==Coverage::None && guide->stopped==Stop::None);
        edge.z=200;assert(read());
        edge.z=230;assert(!read());
        tool.back()=0;second.back()=m;
        assert(!read() && guide->stopped==Stop::Pose && guide->coverage==Coverage::None);
        limiter=setting;edge=saved;axis="lift";Clear();
    }
    {
        auto brake=std::make_shared<Session>(project,Driver::Script,fixtureClock,Mode::Limit,4.f,Boom::Boom,"stick","bucket");
        active.store(brake);
        const auto saved=edge;
        edge.dy=0;edge.dz=1;edge.y=10;
        axis="boom";Lever(lua,-1);assert(result==0 && brake->updates==1);
        Lever(lua,1);assert(result==1);
        Engaged(lua,0);assert(!flag);
        Error(lua,99);assert(result==99);
        axis="bucket";Lever(lua,1);assert(result==1);
        edge.y-=.02;brake->Tick();Lever(lua,1);assert(result==0);
        axis="swing";Lever(lua,.8);assert(result==.8);
        axis="lift";edge=saved;Clear();
    }
    limiter=Limiter::Soft;
    auto bucket=std::make_shared<Session>(project,Driver::Script,GetTickCount64(),Mode::Elevation,4.f,Boom::Lift);
    active.store(bucket);
    argument=ArgumentName; lever=Number;
    auto waitFor=[&](Bucket state,unsigned count) {
        for (unsigned i=0;i<count;++i) {
            bucket->Tick();
            Engaged(lua,0); Engaged(lua,0);
            assert(!flag && bucket->bucket==state && bucket->stopped==Stop::None);
            Error(lua,9); assert(result==9 && !Following(GetTickCount64()));
        }
    };
    edge.x=100; edge.y=17;
    waitFor(Bucket::Ready,kTimeoutTicks*2);
    edge.y=10.05;
    waitFor(Bucket::Ready,kSettleSteps-1);
    for (unsigned i=1;i<=kBlendSteps;++i) {
        bucket->Tick();
        Engaged(lua,0); assert(flag && bucket->bucket==Bucket::Tracking);
        Error(lua,9); Error(lua,9);
        assert(std::abs(result+.05*i/kBlendSteps)<.0001 && Following(GetTickCount64()));
    }
    Release(lua); Engaged(lua,0); assert(!flag && !Following(GetTickCount64()));
    Error(lua,9); assert(result==9 && !bucket->HasSample());
    commands[0xE0]=1;
    waitFor(Bucket::Manual,kTimeoutTicks+5);
    commands[0xE0]=0;
    edge.z+=2.25; // one tip out
    waitFor(Bucket::Outside,2);
    Lever(lua,-1); assert(result==-1);
    Release(lua); assert(bucket->bucket==Bucket::Outside);
    edge.z+=20;
    waitFor(Bucket::Outside,kTimeoutTicks+5);
    edge.z=200; edge.y=12;
    waitFor(Bucket::Ready,20);
    edge.y=10.05;
    for (unsigned i=0;i<2*kSettleSteps;++i) {
        edge.x+=.08;
        waitFor(Bucket::Ready,1);
    }
    edge.x=100;
    edge.y=10.13;
    bucket->Tick();
    for (auto name : {"slew","reach","tilt","boom","lift_extra"}) {
        axis=name; Lever(lua,-1); assert(result==-1);
    }
    axis="lift";
    input[1]=uintptr_t(other.data()); Lever(lua,-1); assert(result==-1);
    input[1]=m;
    Lever(lua,1); assert(result==1);
    Lever(lua,-1); assert(std::abs(result+.5)<.001);
    Lever(lua,-.2); assert(result==-.2 && bucket->limitReads==1);
    assert(!strcmp(bucket->Status(),"LIMIT"));
    edge.y=10.10; // approaching quickly, brake early
    bucket->Tick(); Lever(lua,-1); assert(result==0);
    edge.y=10;
    for (unsigned i=0;i<kTimeoutTicks*2;++i) {
        bucket->Tick(); Lever(lua,-1); assert(result==0 && bucket->stopped==Stop::None);
        Release(lua);
    }
    Engaged(lua,0); assert(!flag);
    Lever(lua,1); assert(result==1);
    edge=banked; // one tip below grade even though the centre is high
    bucket->Tick(); Lever(lua,-1); assert(result==0);
    waitFor(Bucket::Ready,kSettleSteps-1);
    bucket->Tick(); Engaged(lua,0); assert(flag);
    Error(lua,9); assert(result>0 && result<.01);
    edge.y+=1;
    waitFor(Bucket::Ready,2);
    edge.width=3;
    bucket->Tick(); Lever(lua,-1);
    assert(result==-1 && bucket->stopped==Stop::Pose);
    edge=banked;
    // Reproduce the last Flower Hill release: one tip on grade and
    // the other 22.2 cm below, with all three samples over the road.
    for (auto mode:{Limiter::Soft,Limiter::Hard}) {
        limiter=mode;
        bucket=std::make_shared<Session>(project,Driver::Script,GetTickCount64(),Mode::Elevation,4.f,Boom::Lift,"reach","tilt");
        active.store(bucket);
        edge=banked;edge.x=100;edge.z=220;
        waitFor(Bucket::Outside,kSettleSteps);
        edge.z=200;edge.y=12;
        waitFor(Bucket::Ready,2*kSettleSteps); // no powered descent on high return
        edge.y=9.889;edge.dy=-.0555f;edge.dz=float(std::sqrt(1-edge.dy*edge.dy));
        waitFor(Bucket::Ready,kSettleSteps-1);
        bucket->Tick(); Engaged(lua,0); assert(flag);
        Error(lua,9);assert(result>0 && result<.025 && std::abs(bucket->gapM+.222)<.001);
        assert(!bucket->lowCentre && !strcmp(bucket->Status(),"TRACKING") && Following(GetTickCount64()));
        edge.y=9.5;waitFor(Bucket::Ready,kSettleSteps+1); // deep re-entry remains manual
    }
    edge.dy=0;edge.dz=1;edge.y=10.13;
    bucket->Tick(); Lever(lua,-1);assert(result>-.21 && result<-.18);
    for(auto mode:{Limiter::Hard,Limiter::Soft}) {
        limiter=mode;
        for(auto key:{"reach","tilt"}) {
            axis=key;
            edge.y=10.08;bucket->Tick();Lever(lua,.9);assert(result==.9);
            edge.y=10.02;bucket->Tick();Lever(lua,.9);Lever(lua,.9);
            assert(result==(mode==Limiter::Hard?0:.12));
            bucket->Tick();Lever(lua,-.8);assert(result==-.8); // reversal always free
            edge.y=10.09;bucket->Tick();Lever(lua,-.8);assert(result==-.8);
            edge.z+=20;bucket->Tick();Lever(lua,.9);assert(result==.9);
            edge.z-=20;
        }
    }
    assert(bucket->stickLimited==2 && bucket->curlLimited==2);
    limiter=Limiter::Off;
    for (auto key:{"reach","tilt","lift"}) {
        axis=key;edge.y=10.02;bucket->Tick();Lever(lua,-.9);assert(result==-.9);
        edge.y=10;bucket->Tick();Lever(lua,-.9);assert(result==-.9);
    }
    assert(bucket->bucket==Bucket::Manual && bucket->stickLimited==2); // a hand on the boom still releases tracking
    limiter=Limiter::Hard;
    axis="lift"; edge.z+=2.25;edge.y=10;
    {
        auto raised = std::make_shared<trial::Run>(*project);
        raised->workingOffset = 1.5;
        auto pass = std::make_shared<Session>(raised,Driver::Script,GetTickCount64(),Mode::Elevation,4.f,Boom::Lift);
        active.store(pass);
        edge.y+=1.5;
        pass->Tick(); Lever(lua,-1);
        assert(result==0 && pass->coverage==Coverage::Partial && std::abs(pass->gapM.load())<.01);
        edge.y-=1.5;
        active.store(bucket);
    }
    bucket->Tick();Lever(lua,-1);assert(result==0 && bucket->coverage==Coverage::Partial);
    Engaged(lua,0); assert(!flag);
    Lever(lua,1);assert(result==1);
    edge.z+=20;
    bucket->Tick();Lever(lua,-1);assert(result==-1 && bucket->coverage==Coverage::None);
    edge=banked;
    auto stalled=std::make_shared<Session>(project,Driver::Script,GetTickCount64(),Mode::Elevation,4.f,Boom::Lift);
    active.store(stalled);
    for (unsigned i=0;i<=kTimeoutTicks;++i) stalled->Tick();
    assert(stalled->stopped==Stop::Timeout);
    auto native=std::make_shared<Session>(project,Driver::Script,GetTickCount64(),Mode::Elevation,4.f,Boom::Lift);
    active.store(native);
    vehicle[0x5BC]=1;
    Lever(lua,-1); assert(result==-1 && native->stopped==Stop::Native);
    vehicle[0x5BC]=0;
    auto guide = std::make_shared<Session>(target,Driver::Guidance,GetTickCount64(),Mode::Guidance,4.f);
    active.store(guide);
    Demand demand;
    assert(Measure(*guide,demand) && guide->HasSample() && !Following(GetTickCount64()));
    // Flower Hill #26: GUIDE has a readable edge but no automatic bucket control.
    for (auto setting : {Limiter::Hard,Limiter::Soft,Limiter::Off}) {
        limiter=setting;
        Lever(lua,-1);
        assert(result==-1 && !guide->excavator && guide->bucket==Bucket::Disabled && !guide->limitReads);
    }
    limiter=Limiter::Hard;
    Engaged(lua,0); assert(!flag);
    Error(lua,7); assert(result==7);
    drive(m,.6f,.3f); assert(liftOut==.6f && tiltOut==.3f);
    arm(Driver::Script);
    for (unsigned i=0; i<kTimeoutTicks; ++i) {
        Engaged(lua,0);
        active.load()->Tick();
    }
    assert(active.load()->stopped==Stop::Timeout);
    Clear();
    assert(vehicle==before);
    {
        // A four-control-point folded road, unrelated to any saved site.
        stake::Feature f;
        f.pts={{0,0,4},{30,0,4},{30,6.5,5.5},{0,6.5,5.5}};
        auto path=align::Build(f,0,[](const stake::P&){return 0.;},2);
        auto folded=bank::Make(path,0.,0.);
        folded.halfWidth=3;
        auto blade=banked;
        blade.x=8; blade.y=4; blade.z=1.205; blade.width=4.08f;
        assert(!trial::Sample(folded,blade,0,&errors,1.25));
        blade.z+=.01;
        assert(!trial::Sample(folded,blade,0,&errors,1.25));
        blade.z=1.15;
        assert(trial::Sample(folded,blade,0,&errors,1.25) && std::abs(errors.minus-errors.plus)<.01);
        auto run=*target;
        run.road=folded;
        ReturnWindow grace;
        grace.haveAnchor=true;
        grace.anchor=trial::CentreLocation(run,blade);
        blade.z=6.5;
        const auto wrong=trial::CentreLocation(run,blade);
        assert(trial::Sample(folded,blade,0,&errors));
        constexpr unsigned outsideSteps = 300;
        for (unsigned i=1;i<outsideSteps;++i) assert(!grace.Fresh(i,&wrong,4));
        blade.z=0;
        const auto right=trial::CentreLocation(run,blade);
        assert(!grace.Fresh(outsideSteps,&right,4));
        assert(!grace.Fresh(outsideSteps+1,nullptr,4));
        for (unsigned i=0;i<kReturnTicks;++i)
            assert(grace.Fresh(outsideSteps+2+i,&right,4)==(i+1==kReturnTicks));
        bank::Surface loop;
        loop.closed=true; loop.total=30;
        assert(bank::StationGap(loop,.2,29.8)<.41);
    }
    {
        vehicle_switch::CameraJump jump;
        const vehicle_switch::Seat first{1,11}, second{2,22};
        const double adjacent[]={10,0,1}, distant[]={300,0,1}, eye[]={0,0,0};
        jump.Arm(9,first,100,adjacent,eye);
        assert(!jump.cut && jump.Consume(9,first,101,10,1));    // near: short glide
        assert(!jump.Consume(9,first,102,10,1));                // once per switch
        jump.Arm(9,first,100,distant,eye);
        assert(jump.cut && !jump.Consume(9,first,101,10,1));    // stale camera target
        assert(jump.Consume(9,first,101,300,1) && jump.cut);
        jump.Arm(9,first,100,distant,eye);
        jump.Arm(9,second,102,distant,eye);                     // rapid return replaces the request
        assert(!jump.Consume(9,first,102,300,1));
        assert(!jump.Consume(8,second,102,300,1));
        assert(jump.Consume(9,second,103,300,1));
        jump.Arm(9,first,200,distant,eye);
        assert(!jump.Consume(9,first,950,300,1));               // expired
        jump.Arm(0,first,200,distant,eye);
        assert(!jump.Consume(0,first,201,300,1));
    }
    puts("PASS stock and script control, shoulder limits, local blade coverage, five-second recovery, camera request and pause release, tick timeout, float, hand release and native priority");
}
