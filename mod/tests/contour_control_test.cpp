// Independent controller replay. Fake machine, no native grade functions.
#define NOMINMAX
#include "../src/contour_control.h"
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
static int flag;
static double result;
static void Boolean(void*,int v) { flag=v; }
static void Number(void*,double v) { result=v; }
static void* Data(void* L) { return L; }

int main() {
    using namespace contour;
    std::array<uint8_t,0xD00> vehicle{}, other{};
    std::array<uintptr_t,90> table{};
    table[0x268/8]=uintptr_t(&Pose);
    auto p=uintptr_t(table.data());
    memcpy(vehicle.data(),&p,sizeof p);
    vehicle[0xCA4]=2;
    const auto m=uintptr_t(vehicle.data());
    // A fixed native colour and a 2 m native offset must not affect S&D.
    vehicle[0x5DC]=6;
    float offset=2;
    memcpy(vehicle.data()+0x5D8,&offset,sizeof offset);
    const auto before=vehicle;
    edge={100,10.05,200,0,0,0,1,0,4};
    auto road=trial::Surface(trial::Alignment(trial::Road(edge,90,10)));
    auto target=std::make_shared<trial::Run>(trial::Run{1,m,road});
    auto arm=[&](Driver driver=Driver::Dozer) {
        active.store(std::make_shared<Session>(target,driver,GetTickCount64()));
    };
    auto drive=[&](uintptr_t machine,float lift=0,float tilt=0){
        const int n=forwarded;
        Drive(machine,lift,.7f,-.3f,tilt,.5f,.02f);
        assert(forwarded==n+1);
    };
    hydraulics=Original;
    drive(m,.2f,.4f);
    assert(liftOut==.2f && tiltOut==.4f);
    arm();
    drive(uintptr_t(other.data()),.2f,.4f);
    assert(liftOut==.2f && tiltOut==.4f && !active.load()->updates);
    drive(m);
    assert(std::abs(liftOut+.5f)<.001 && tiltOut==0 && vehicle==before);
    edge.x+=15;
    drive(m);
    assert(std::abs(tiltOut)==1 && vehicle==before);
    drive(m,.25f);
    assert(active.load()->stopped==Stop::Manual && liftOut==.25f);
    drive(m);
    assert(!liftOut && !tiltOut);
    arm();
    vehicle[0xCCC]=1;
    drive(m);
    assert(active.load()->stopped==Stop::Manual && !liftOut);
    vehicle[0xCCC]=0;
    arm();
    vehicle[0x5BC]=1;
    drive(m,.65f,-.3f);
    assert(active.load()->stopped==Stop::Native && liftOut==.65f && tiltOut==-.3f);
    Clear();
    assert(vehicle[0x5BC]==1);
    vehicle[0x5BC]=0;
    arm();
    edge.z+=3;
    drive(m);
    assert(active.load()->stopped==Stop::Coverage && !liftOut && !tiltOut);
    edge.z-=3;
    // Model the D11 step accessor. No script or game state is written.
    uintptr_t lua[4]{},global[210]{},context[4]{},input[2]{};
    uint8_t commands[240]{};
    lua[3]=uintptr_t(global); global[0x668/8]=uintptr_t(context);
    context[0]=uintptr_t(input); context[1]=uintptr_t(commands); context[3]=2;
    input[0]=uintptr_t(dtg::g_ib)+0x1C5BCF0; input[1]=m;
    engaged=locked=Boolean; error=cross=Number; originalStep=Data;
    arm(Driver::Script);
    Engaged(lua,0); assert(flag==1);
    Error(lua,5); assert(std::abs(result+.05)<.001);
    Cross(lua,5); assert(std::abs(std::abs(result)-.24)<.001);
    input[1]=uintptr_t(other.data());
    Engaged(lua,0); assert(!flag);
    Error(lua,5); assert(result==5);
    input[1]=m;
    assert(Release(lua)==lua && active.load()->stopped==Stop::Manual);
    arm(Driver::Script);
    vehicle[0x5BC]=1;
    Error(lua,2.5); assert(result==2.5 && active.load()->stopped==Stop::Native);
    Clear();
    vehicle[0x5BC]=0;
    assert(vehicle==before);
    puts("PASS independent blade demand, lift and tilt, float, hand release and native priority");
}
