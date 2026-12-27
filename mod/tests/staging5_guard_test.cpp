// All simulated. No executable image input, host writes, subscriptions or hooks.
#define NOMINMAX
#include "../src/gamefn.h"
#include "../src/grade_vehicle.h"
#include <vector>
#include <cstdio>

using namespace staging5;
static int checks, failed;
#define CHECK(x) do { ++checks; if (!(x)) { ++failed; printf("FAIL %d %s\n", __LINE__, #x); } } while (0)
static constexpr Capabilities all{true,true,true,true,true,true,true,true,true};
static constexpr struct Sample { unsigned rva; const char* data; unsigned n; Stop error; } ranges[] = {
    {0x1BF26C1,"d92831bb5c11\0" "0.2.0",19,Stop::Host},
    {0x1C3777B,"d92831bb5c11\0" "0.2.0",19,Stop::Host},
    {0x1A317F0,"\x56\x53\x48\x81\xec\xe8\x00\x00\x00\xc5\xf8\x11\x74\x24\x40\xc5",16,Stop::Host},
    {0x1A31D90,"\x48\x81\xec\xb8\x00\x00\x00\xc5\xf8\x11\x74\x24\x10\xc5\xf8\x11",16,Stop::Host},
    {0xC39920,"\xc5\xd8\x57\xe4\x44\x8b\x81\xf8\x10\x00\x00\xc5\xfa\x10\x99\x64",16,Stop::Host},
    {0x924A0D,"\x48\x89\xfa\x48\x8d\x8c\x24\x90\x32\x00\x00",11,Stop::Host},
    {0x1718A90,"\x48\x8b\x05\x31\xd2\x94\x00\x48\x8b\x09\x83\x88\x58\x20\x00\x00\x02\x48\x89\x88\x7c\x20\x00\x00",24,Stop::Host},
    {0x176ACCE,"\x48\x8b\x15\x6b\xb0\x8f\x00\x48\x89\xcb\xb9\x60\x2d\x00\x00\xff\x15\xb5\xbf\x3e\x00",21,Stop::Host},
    {0x8B6410,"\x48\x83\xec\x28\x89\xd0\x41\x89\xd1\x31\xd2\x49\x89\xc8\xf7\xb1\x9c\x00\x00\x00",20,Stop::Terrain},
    {0x8B6C00,"\x41\x57\x41\x56\x55\x57\x56\x53\x48\x83\xec\x58\x0f\x11\x74\x24\x40",17,Stop::Terrain},
    {0x8CAD28,"\xe8\xd3\xbe\xfe\xff",5,Stop::Terrain}
};
static void Image() {
    std::vector<uint8_t> data(0x20B0000);
    for (auto r:ranges) memcpy(data.data()+r.rva,r.data,r.n);
    const Call sites[] = {{0xE514A4,0xC54450},{0xE54317,0xC54450},{0x92498D,0x9075A0},{0x924A18,0xC60EA0},{0x92006F,0}};
    for (auto [at,target]:sites) {
        if (!target) { memcpy(data.data()+at,"\x3a\x84\x24\x60\x04\x00\x00",7); continue; }
        data[at]=0xE8;
        int32_t rel=int32_t(target-at-5);
        memcpy(data.data()+at+1,&rel,4);
    }
    CHECK(Resolve(Session{}) == Role::Unknown && !ConfirmedContext().Known() && PublishedRole()==Role::Unknown);
    CHECK(Refusal(id,fileSize) && Missing(verified) == Stop::Digest);
    CHECK(!Extent(data.data()));
    for (auto edition:{Edition::Plugin,Edition::Complete,Edition::Standalone}) {
        int attempted=0, reached=0;
        auto expect = [&](Stop reason, const Capabilities& c=all, size_t extent=mappedSize, uint64_t bytes=fileSize) {
            const int old = reached;
            ++attempted;
            const auto actual = Preflight(edition,id,bytes,data.data(),extent,c,[&]{ ++reached; });
            CHECK(actual == reason);
            CHECK(reached == old + (reason == Stop::None));
        };
        expect(Stop::None);
        expect(Stop::Identity,all,mappedSize,fileSize-1);
        expect(Stop::Mapping,all,mappedSize-1);
        expect(Stop::Mapping,all,mappedSize+1);
        CHECK(Inspect(edition,nullptr,mappedSize) == Stop::Mapping);
        for (auto r:ranges) for (unsigned i=0;i<r.n;++i) {
            data[r.rva+i]^=1;
            expect(r.error);
            data[r.rva+i]^=1;
        }
        if (edition == Edition::Standalone) {
            for (auto [at,target]:sites) for (unsigned i=0;i<(target?5u:7u);++i) {
                data[at+i]^=1;
                expect(Stop::Event);
                data[at+i]^=1;
            }
        }
        for (auto [field, reason] : {std::pair{&Capabilities::digest,Stop::Digest},
            {&Capabilities::site,Stop::Site},{&Capabilities::stakeRead,Stop::Read},
            {&Capabilities::stakeWrite,Stop::Write},{&Capabilities::share,Stop::Share},
            {&Capabilities::camera,Stop::Camera},{&Capabilities::edge,Stop::Edge},
            {&Capabilities::session,Stop::Session},{&Capabilities::functions,Stop::Functions}}) {
            auto c=all; c.*field=false;
            expect(reason,c);
        }
        expect(Stop::None);
        CHECK(reached == 2);
        printf("%s downstream checks %d, matched continuations %d, each failure reason verified\n",
            edition==Edition::Standalone?"Standalone":edition==Edition::Plugin?"Plugin":"Complete",attempted,reached);
    }
}
static void Loader() {
    for (int mode=0;mode<4;++mode) {
        int patched=0, menu=0, engine=0, started=0, reported=0;
        const bool eligible=mode>=2 ? true : !Refusal(id,fileSize);
        bool run=LoaderStart(mode!=1,eligible,[&]{++patched; return mode!=3;},[&]{++menu;},[&]{++engine; return true;});
        bool ready=Worker(run,[&]{++started;return true;},[&]{++reported;});
        CHECK(patched==(mode!=1) && menu==(mode==1) && reported==1);
        CHECK(started==(mode==2) && ready==(mode==2) && engine==(mode==2));
        if (!eligible) CHECK(strstr(Duplicate(eligible),"inactive"));
    }
    CHECK(!Worker(true,[]{return false;},[]{}));
    puts("Complete mock patch success with S&D denied, MenuNote, eligible control and unsupported loader");
    for (auto edition:{Edition::Plugin,Edition::Complete,Edition::Standalone}) {
        for (int fault=0; fault<4; ++fault) {
            Pair pair;
            int ticks=0,frames=0,setup=0,operative=0;
            auto callback=[&]{pair.Dispatch([&]{++operative;});};
            bool ok=pair.Bind([&]{++ticks;callback();return fault!=1;},[&]{++frames;callback();return fault!=2;},
                              [&]{++setup;callback();return fault!=3;});
            callback();
            CHECK(ticks==1 && frames==1 && setup==(fault==0 || fault==3));
            CHECK(ok==(fault==0) && operative==(fault==0));
        }
        printf("edition %d subscriptions tick, frame, deferred setup and success control\n",int(edition));
    }
}
static void Ownership() {
    Context a{1,2,3,"hill","dir/a.save"};
    Session s{1,1,true,true,true,true,true,0,0,0,0};
    CHECK(Resolve(s)==Role::Solo);
    CHECK(Permit(Action::Track,a,a,Resolve(s)) && !Permit(Action::Share,a,a,Resolve(s)));
    auto reject=[&](Session q) {
        CHECK(Resolve(q)==Role::Unknown);
        CHECK(!Permit(Action::Edit,a,a,Resolve(q)) && !Permit(Action::Track,a,a,Resolve(q)));
    };
    for (auto field:{&Session::confirmed,&Session::scanned,&Session::sdkRead,&Session::onlineRead,&Session::playerRead}) {
        auto q=s; q.*field=false; reject(q);
    }
    auto q=s; q.site=0; reject(q);
    q=s; q.tickSite=0; reject(q);
    q=s; q.tickSite=2; reject(q);
    q=s; q.online=1; reject(q);
    q=s; q.player=1; reject(q);
    s.online=s.sdkOnline=1;
    CHECK(Resolve(s)==Role::Host && Permit(Action::Edit,a,a,Resolve(s)) && Permit(Action::Share,a,a,Resolve(s)));
    CHECK(!Permit(Action::Track,a,a,Resolve(s)));
    s.player=s.sdkPlayer=-1; reject(s);
    s.player=s.sdkPlayer=1;
    CHECK(Resolve(s)==Role::Guest && !Permit(Action::Edit,a,a,Resolve(s)) && !Permit(Action::Track,a,a,Resolve(s)));
    CHECK(!ConfirmedContext().Known() && PublishedRole()==Role::Unknown);
    CHECK(!gfn::RequestsAvailable());
    CHECK(Permit(Action::Request,a,a,Role::Guest));
    for (auto role:{Role::Unknown,Role::Solo,Role::Host}) CHECK(!Permit(Action::Request,a,a,role));
    for (auto action:{Action::Edit,Action::Undo,Action::Draft,Action::Queue,Action::Share,Action::Track})
        CHECK(!Permit(action,a,a,Role::Guest));
    const Context draft{1,2,3,"hill","~unsaved",true};
    CHECK(draft.Loaded() && !draft.Known());
    for (auto action:{Action::Edit,Action::Undo,Action::Draft,Action::Queue,Action::Track,Action::Share,Action::Request})
        for (auto role:{Role::Unknown,Role::Solo,Role::Host,Role::Guest})
            CHECK(Permit(action,draft,draft,role)==(action==Action::Draft && role==Role::Solo));
    for (const auto& bad : {Context{0,2,3,"hill","~unsaved",true},Context{1,0,3,"hill","~unsaved",true},
          Context{1,2,0,"hill","~unsaved",true},Context{1,2,3,"site","~unsaved",true},
          Context{1,2,3,"start","~unsaved",true},Context{1,2,3,"","~unsaved",true},
          Context{1,2,3,"hill","",true},Context{1,2,3,"hill","~unsaved"},Context{1,2,3,"hill","a",true}})
        CHECK(!bad.Loaded() && !Permit(Action::Draft,bad,bad,Role::Solo));
    auto later=draft; ++later.generation;
    CHECK(!Permit(Action::Draft,draft,later,Role::Solo));
    auto next=a; ++next.generation;
    CHECK(!Permit(Action::Request,a,next,Role::Guest));
    for (auto op:{Action::Edit,Action::Undo,Action::Draft,Action::Queue}) {
        int sink=0;
        auto commit=[&](Pending work,const Context& now){ if (work.Current(now,Role::Solo)) ++sink; };
        Pending old{op,a};
        commit(old,a); CHECK(sink==1);
        commit(old,{}); // menu
        for (Context b : {Context{9,10,4,"quarry","b.save"},Context{1,10,4,"quarry","b.save"},
                          Context{1,2,3,"hill","else/a.save"},Context{1,7,3,"hill","dir/a.save"},
                          Context{1,2,4,"hill","dir/a.save"}}) {
            // Last case reuses site, save, stake object and ID without a menu frame or a new log line.
            const int previous=sink;
            commit(old,b); CHECK(sink==previous);
            commit({op,b},b); CHECK(sink==previous+1);
        }
        auto unknown=a; unknown.generation=0;
        CHECK(!old.Current(unknown,Role::Solo) && !old.Current(a,Role::Unknown));
    }
    puts("independent SDK/site agreement, guest, joining, no tick, reused identity and commit-time checks");
}
static void CapabilityEntries() {
    // Deliberately inert public-shaped fixture. No native call target is installed.
    dtg::g_b = &dtg::kPublic;
    dtg::capabilities = all;
    CHECK(!dtg::CameraReady() && !dtg::EdgeReady() && !dtg::ReadAreas());
    CHECK(!dtg::WriteAreas(108) && !dtg::WriteAreas(108,true));
    dtg::g_renderCam = 1;
    dtg::g_areasOff = 8;
    dtg::g_machShift = 0x30;
    Context owner{10,100,1,"hill","a.save"};
    auto can = [&](bool sharing) { return dtg::CanWrite(108,sharing,owner,owner,Role::Host); };
    CHECK(dtg::ReadAreas() && can(false) && can(true) && dtg::CameraReady() && dtg::EdgeReady());
    dtg::g_renderCam=0; CHECK(!dtg::CameraReady() && dtg::EdgeReady() && can(true)); dtg::g_renderCam=1;
    dtg::g_machShift=UINT32_MAX; CHECK(!dtg::EdgeReady() && dtg::CameraReady() && can(true)); dtg::g_machShift=0x30;
    dtg::g_areasOff=0; CHECK(!dtg::ReadAreas() && !can(false) && !can(true)); dtg::g_areasOff=8;
    dtg::capabilities.stakeRead=false;
    CHECK(!dtg::ReadAreas() && !can(false) && !can(true) && !gfn::Sane(108));
    dtg::capabilities=all; dtg::capabilities.stakeWrite=false;
    CHECK(dtg::ReadAreas() && !can(false) && !can(true));
    dtg::capabilities=all; dtg::capabilities.share=false;
    CHECK(can(false) && !can(true));
    dtg::capabilities=all; dtg::capabilities.camera=false;
    DtCam camera{};
    CHECK(!dtg::CameraReady() && !DtCamera(1,&camera) && dtg::EdgeReady());
    dtg::capabilities=all; dtg::capabilities.edge=false;
    CHECK(!dtg::EdgeReady() && !grade_vehicle::Holding(1) && dtg::CameraReady());
    dtg::capabilities=all;
    CHECK(!dtg::CanWrite(109,false,owner,owner,Role::Host));
    auto other=owner; ++other.generation;
    CHECK(!dtg::CanWrite(108,false,owner,other,Role::Host));
    dtg::g_b=nullptr;
    CHECK(!dtg::ReadAreas() && !can(false) && !can(true) && !dtg::CameraReady() && !dtg::EdgeReady());
    dtg::g_b=&dtg::kStaging5;
    CHECK(!dtg::ReadAreas() && !can(false) && !can(true) && !dtg::CameraReady() && !dtg::EdgeReady());
    puts("legacy capability entry gates: read, write, share, camera, edge, null and staging5");
}
int main() {
    Image(); Loader(); Ownership();
    dtg::g_b=nullptr;
    CHECK(!dtg::ReadAreas() && !dtg::CameraReady() && !dtg::EdgeReady() && !gfn::Sane(1));
    CHECK(!dtg::g_areasOff && !dtg::g_renderCam && dtg::g_machShift==UINT32_MAX);
    dtg::g_b=&dtg::kStaging5;
    CHECK(!dtg::WriteAreas(1) && !dtg::WriteAreas(1,true) && dtg::Authority(1)==Role::Unknown);
    CapabilityEntries();
    printf("staging5 guard: %d checks, %d failed\n",checks,failed);
    return failed!=0;
}
