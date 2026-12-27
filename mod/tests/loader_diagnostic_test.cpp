// No game required. Two seats and two input rows so a wrong index is visible.
#define NOMINMAX
#include "../src/loader_diagnostic.h"
#include <cassert>
#include <vector>

static uintptr_t controlled;
static const char* toolName="large_loader_bucket";
int main() {
    using namespace loader_diagnostic;
    MLApi api{};
    api.Controlled=[](uintptr_t){return controlled;};
    api.MachineName=[](uintptr_t,char* s,int n){return snprintf(s,n,"%s",toolName);};
    dtg::g_ml=&api;
    dtg::g_b=&dtg::kPublic;
    dtg::g_machShift=0x30; dtg::capabilities.edge=true;
    assert(!Layout()); // no game image
    std::vector<uint8_t> site(0x16400),arm(0x1400),bucket(0x1060),inputs(2*0xe4);
    auto put=[](auto& buf,size_t offset,auto value){memcpy(buf.data()+offset,&value,sizeof value);};
    auto s=uintptr_t(site.data()),m=uintptr_t(arm.data()),tool=uintptr_t(bucket.data());
    controlled=m;
    uintptr_t machines[]={tool,m},registry[]={uintptr_t(&machines[1]),1};
    put(site,0x15760,uintptr_t(machines));put(site,0x15768,uint64_t(2));
    put(site,0x15b5c,1);put(site,0x15b60,2);put(site,0x15e28,-1);
    put(site,0x11bd8,uintptr_t(registry));
    put(site,0x11be8,uintptr_t(&tool));put(site,0x11bf0,uint64_t(1));
    put(bucket,0x1050,m);
    put(site,0x15958,uintptr_t(inputs.data()));put(site,0x15960,uint64_t(2));
    put(inputs,8,.875f);put(arm,0x13b4,.25f);put(arm,0x13b8,-.5f);
    trial::Edge edge{12,31.25,20,0,1,0,0,0,2.7198f};
    auto read=[&] {
        evidence::Object out;
        const bool ok=Sample(s,m,"large_loader_2",1234,
            [&](uintptr_t who,trial::Edge* e){assert(who==m);*e=edge;return true;},out);
        assert(ok==!out.fields.empty());
        return out.fields;
    };
    // No hold, byte 0xCD4 zero. Seat validity is independent of hold engagement.
    auto row=read();
    assert(row.find("\"machine\":\"large_loader\",\"machine_instance\":\"large_loader_2\"")!=row.npos);
    assert(row.find("\"mono_ms\":1234")!=row.npos && row.find("\"seat\":1")!=row.npos);
    assert(row.find("\"lift_input\":0,\"tilt_input\":0")!=row.npos);
    assert(row.find("\"lift_deg\":14.32")!=row.npos && row.find("\"tilt_deg\":-28.64")!=row.npos);
    assert(row.find("\"native_hold\":false,\"hold_engaged\":false")!=row.npos);
    assert(row.find("hold_y_m")==row.npos && row.find("\"edge_y_m\":31.25")!=row.npos);
    for (float lift:{.5f,-.5f,0.f}) {
        put(inputs,0xe4+8,lift);
        assert(read().find(evidence::Object{}.Add("lift_input",lift).fields)!=row.npos);
    }
    put(inputs,0xe4+12,-.75f);arm[0x5ec]=1;put(arm,0x5f0,31.5f);
    assert(read().find("\"native_hold\":true,\"hold_engaged\":false")!=row.npos);
    arm[0xcd4]=2;
    row=read();
    assert(row.find("\"lift_input\":0,\"tilt_input\":-0.75")!=row.npos);
    assert(row.find("\"hold_engaged\":true")!=row.npos && row.find("\"hold_y_m\":31.5")!=row.npos);
    arm[0x5ec]=2;assert(read().empty());arm[0x5ec]=0;
    controlled=0;assert(read().empty());controlled=m;
    site[0x163b8]=1;assert(read().empty());site[0x163b8]=0;
    registry[1]=0;assert(read().empty());registry[1]=1;
    toolName="forks";assert(read().empty());toolName="large_loader_bucket";
    put(site,0x15960,uint64_t(1));assert(read().empty());put(site,0x15960,uint64_t(2));
    put(inputs,0xe4+8,NAN);assert(read().empty());put(inputs,0xe4+8,0.f);
    edge.width=1.397f;assert(read().empty());edge.width=2.7198f;
    put(bucket,0x1050,uintptr_t(0));assert(read().empty());
    puts("PASS stock loader input timeline, seat, joints, hold, curl and invalid readings");
}
