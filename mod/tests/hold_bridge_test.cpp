// Offline replay of buckets that follow S&D through the game's own Hold Grade. The fake game below copies what
// the disassembly shows: the toggle, a level hold without stakes, one height question per tick and lever release.
#define NOMINMAX
#include <windows.h>
static ULONGLONG fixtureClock = 10000;
static ULONGLONG FixtureTickCount() { return fixtureClock; }
#define GetTickCount64 FixtureTickCount
#include "../src/contour_control.h"
#include <cassert>
#include <cstdio>
using namespace contour;

static trial::Edge edge;
static bool Pose(uintptr_t,trial::Edge* out) { *out=edge; return true; }
static std::vector<uint8_t> site(0x18000), machine(0x2100), tool(0x1100);
static uintptr_t mount=0, m=0, world=0;
static int toggles=0, refusal=0, asked=0;
template<class T> static T& At(uint32_t at) { return *reinterpret_cast<T*>(machine.data()+at+dtg::g_machShift); }
static uint8_t& On() { return At<uint8_t>(HoldFields::on); }
static int Toggle(uintptr_t) {
    ++toggles;
    if (On()) { On()=0; return 1; }
    if (refusal) return refusal;
    // No stakes nearby: level at the edge, and the player's offset is lost.
    At<float>(HoldFields::height)=float(edge.y); At<float>(HoldFields::offset)=0;
    At<uint8_t>(HoldFields::level)=At<uint8_t>(HoldFields::keptLevel)=1; On()=1;
    return 0;
}
static bool Stakes(uintptr_t,int colour,float,float,float* y,float*,float*) {
    ++asked;
    if (unsigned(colour)>7) return false;
    *y=77; return true;
}
static std::shared_ptr<Session> s;
static double hand=0;      // the player's own boom speed, m per tick
static double lowest=1e9;   // lowest clearance seen while S&D held
static double Gap() {
    trial::Errors err{};
    return trial::Sample(*s->run,edge,0,&err) ? Clearance(*s->run,edge,err) : NAN;
}
static void Tick() {
    fixtureClock+=20;
    s->Tick();
    StepHold(*s,Toggle);
    if (s->stopped!=Stop::None) ReleaseHold(*s,Toggle);
    if (On() && !At<uint8_t>(HoldFields::level) &&
        !Query(world,At<int>(HoldFields::colour),float(edge.x),float(edge.z),&At<float>(HoldFields::height),
               &At<float>(HoldFields::slopeX),&At<float>(HoldFields::slopeZ))) {
        On()=0; At<float>(HoldFields::slopeX)=At<float>(HoldFields::slopeZ)=0;
    }
    if (hand) On()=0;      // the machine lets go for a hand on the boom
    if (On()) edge.y+=std::clamp((At<float>(HoldFields::height)+At<float>(HoldFields::offset)-edge.y)*.2,-.02,.02);
    else edge.y+=hand;
    if (s->hold.owned && On()) lowest=std::min(lowest,Gap());
}
static void Run(int n) { while (n--) Tick(); }

static std::shared_ptr<trial::Run> target;
static void Arm(double above=1,uintptr_t mounted=uintptr_t(tool.data())) {
    if (s) ReleaseHold(*s,Toggle);
    active.store(nullptr);
    On()=0; hand=0; refusal=0; toggles=0; lowest=1e9; asked=0;
    At<float>(HoldFields::offset)=2; At<int>(HoldFields::colour)=6;
    {
        mount=mounted; *reinterpret_cast<uintptr_t*>(tool.data()+0x1060)=mounted ? m : 0;
        *reinterpret_cast<uint64_t*>(site.data()+0xE5E0)=mounted ? 1 : 0;
    }
    edge={100,0,200,0,0,0,1,0,3};
    double y=0; assert(trial::Target(*target,edge.x,edge.z,&y));
    edge.y=y+above;
    s=std::make_shared<Session>(target,Driver::Native,fixtureClock,Mode::Elevation,3.f,Boom::None,nullptr,nullptr,mounted);
    active.store(s);
}
static bool Held() { return s->hold.owned && On() && s->bucket==Bucket::Tracking && s->HasSample(); }

int main() {
    m=uintptr_t(machine.data()); world=uintptr_t(site.data());
    static uintptr_t table[90]{};
    table[0x268/8]=table[0x278/8]=table[0x280/8]=uintptr_t(&Pose);
    *reinterpret_cast<uintptr_t*>(machine.data())=uintptr_t(table);
    At<uint8_t>(0xCA4)=2;
    *reinterpret_cast<uintptr_t*>(site.data()+0xE5D8)=uintptr_t(&mount);
    dtg::g_b=&dtg::kStaging;
    static MLApi api{};
    api.Controlled=[](uintptr_t) { return m; };
    dtg::g_ml=&api;
    *reinterpret_cast<int*>(site.data()+dtg::g_b->seat)=0; *reinterpret_cast<int*>(site.data()+dtg::g_b->seat+4)=2;
    *reinterpret_cast<int64_t*>(site.data()+dtg::g_b->walkers)=5;
    assert(Vehicle(world)==m);
    holdQuery=Stakes;
    stake::Feature f;
    f.pts={{20,200,10},{400,200,29}};     // climbs 5 %
    f.pts[0].id=1; f.pts[1].id=2;
    target=std::make_shared<trial::Run>(trial::Run{world,m,bank::Make(align::Build(f,0,[](const auto&){ return 20.; },5),nullptr,20,1,nullptr,{8})});
    target->road.halfWidth=6; target->project=true;
    Arm(.25); Run(20); assert(!On()); // unchanged non-loader window
    Arm(.08); Run(20);
    for (int i=0;i<15;++i) s->hold.CheckLimit(true);
    assert(s->hold.liftLimit && Held());
    hand=.01; Run(2);
    assert(!s->hold.liftLimit && !On());
    Arm(.25); s->hold.captureM=.30; Run(20); assert(Held());
    Arm(.31); s->hold.captureM=.30; Run(20); assert(!On());
    Arm(-.31); s->hold.captureM=.30; Run(20); assert(!On());
    // Stay engaged through the approach, including the old 30 cm breakaway.
    for (double height : {.6096, .9144}) {
        Arm(height+.005); s->hold.captureM=height; Run(20); assert(!On());
        Arm(height-.005); s->hold.captureM=height; Run(20); assert(Held() && toggles==1);
        Run(60); assert(Held() && toggles==1 && std::abs(Gap())<.003);
        edge.y+=height+.01; Tick(); assert(!On());
        Arm(.75); s->hold.captureM=height; Run(20);
        assert(Held()==(height>.75));
        if (height<.75) { edge.y-=.25; Run(20); assert(Held()); }
        Run(60);
        hand=.01; Run(40); hand=0; Run(30);
        assert(!On() && s->bucket==Bucket::Manual && toggles==1);
        edge.y+=height; Tick(); edge.y-=height; Run(60);
        assert(Held() && toggles==2);
        Arm(-.31); s->hold.captureM=height; Run(20); assert(!On());
    }

    // High above grade it waits. Lowered by hand and released near grade, it takes the bucket to the design.
    Arm(); Run(200);
    assert(!toggles && !s->HasSample() && s->stopped==Stop::None && std::abs(Gap()-1)<1e-4);
    hand=-.01; while (Gap()>.10) Tick();
    assert(!On()); hand=0; Run(60);
    assert(Held() && Following(fixtureClock) && std::abs(Gap())<.003 && toggles==1 && !asked);
    assert(At<float>(HoldFields::offset)==2 && !At<uint8_t>(HoldFields::level) && !At<uint8_t>(HoldFields::keptLevel));
    // Drive up the grade. Hold Grade follows the S&D slope, never the stakes and never the player's offset.
    for (int i=0;i<1000;++i) { edge.x+=.04; Tick(); assert(Held() && std::abs(Gap())<.015); }
    assert(edge.y>13 && !asked && At<float>(HoldFields::slopeX)>.049f && toggles==1);

    // The operator raises the bucket. It stays theirs near grade until a fresh approach from above.
    hand=.004; Run(20); hand=0; Run(300);
    assert(!On() && !s->hold.owned && s->bucket==Bucket::Manual && Gap()>.05 && Gap()<.15 && toggles==1);
    hand=.01; Run(20); hand=-.01; while (Gap()>.08) Tick(); hand=0; Run(60);
    assert(Held() && toggles==2);

    // A swing off the design lets go at once and never drops the bucket. Coming back is enough to resume.
    const double y=edge.y;
    edge.z+=30; Run(100);
    assert(!On() && s->bucket==Bucket::Outside && edge.y==y && s->stopped==Stop::None);
    edge.z-=30; Run(30); assert(Held());

    // A high return is never pulled down.
    edge.z+=30; Run(3); edge.z-=30; edge.y+=.6; Run(200);
    assert(!On() && Gap()>.5);
    // Deep below grade is not lifted either.
    Arm(-.5); Run(200); assert(!On() && !toggles);
    // A shallow overcut recovers.
    Arm(-.1); Run(60); assert(Held() && std::abs(Gap())<.003);

    // A lever still creeping down does not count as taking over. It starts once released.
    Arm(.14); hand=-.0002; Run(60); assert(!On() && toggles>=1 && !s->hold.leaveFirst);
    hand=0; Run(60); assert(Held());
    // Held for good, it stops trying.
    Arm(.14); hand=-.00001; Run(2000); assert(s->hold.leaveFirst && s->hold.engaged==kHoldRetries && s->stopped==Stop::None);

    // A tilted edge keeps its low tip on the design.
    Arm(.12); edge.dy=.05f; edge.dz=std::sqrt(1-.05f*.05f); Run(80);
    assert(Held() && std::abs(Gap())<.003 && lowest>-.003 && edge.y-(10+.05*80)>.07);

    // The player's own hold ends tracking and keeps running.
    Arm(); Run(5); On()=1; At<uint8_t>(HoldFields::level)=1; Tick();
    assert(s->stopped==Stop::Native && On() && !toggles);
    // The player's key turns off the hold S&D started. S&D does not fight it.
    Arm(.1); Run(40); assert(Held()); Toggle(world); Run(200);
    assert(!On() && !s->hold.owned && s->hold.leaveFirst && s->stopped==Stop::None && s->hold.engaged==1);

    // Ctrl+T, a changed tool and a lost seat all leave the hold off.
    Arm(.1); Run(40); assert(Held()); ReleaseHold(*s,Toggle); assert(!On());
    Arm(.1); Run(40); *reinterpret_cast<uint64_t*>(site.data()+0xE5E0)=0; Tick();
    assert(s->stopped==Stop::Pose && !On());
    Arm(.1,0); Run(40); assert(Held());         // a fixed bucket has no mounted tool
    s->Cancel(Stop::Target); Tick(); assert(!On());
    // Without S&D the colour it leaves has no stakes, so the game ends the hold itself.
    Arm(.1); Run(40); active.store(nullptr); float h=0,gx=0,gz=0;
    assert(!Query(world,At<int>(HoldFields::colour),100,200,&At<float>(HoldFields::height),&gx,&gz));
    // Another machine still gets its stakes, also while S&D holds.
    Arm(.1); Run(40); assert(Held() && Query(world,3,100,200,&h,&gx,&gz) && h==77);

    // The game refuses, for example with the driver elsewhere. Say so instead of trying forever.
    Arm(.1); refusal=3; Run(200); assert(s->stopped==Stop::Refused && toggles==3 && !On());

    assert(StockLoader("large_loader") && StockLoader("large_loader_2") && StockLoader("delivered_medium_loader") &&
           !StockLoader("grader") && !StockLoader("large_loader_bucket") && !StockLoader(""));
    puts("PASS buckets follow S&D through Hold Grade: approach, slope, takeover, swing, tool and refusal (simulated)");
}
