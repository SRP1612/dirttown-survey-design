// Single-segment experiment for 25c710534b58 only. See dev/research/native_grade_rendering_2026-12-17.md.
// Compiled only by build.bat probe. Never modify the game's pipeline, buffers or stick data.
#pragma once
#include <atomic>
#include <cmath>
#include <cstring>
#include "dt_game.h"
#include "stakeout.h"

namespace depthprobe {
using H = void*;
using Make = H (*)(H, const unsigned char*);
using Prepare = void (*)(H,H,H,const double*);
using Upload = void (*)(H,H,H);
using Draw = void (*)(H,H,H,H,bool,H);
using Release = void (*)(H,H);
inline Make makeNext{};
inline Prepare prepareNext{};
inline Upload uploadNext{};
inline Draw drawNext{};
inline Release releaseNext{};
inline const MLApi* api{};
inline const char* mod{};
inline bool installed{};
inline std::atomic<bool> ready{};
inline std::atomic<unsigned> draws{};

struct Segment { uintptr_t state{}; double xyz[2][3]{}; };
struct Vertex { float xyz[3], pad, rgba[4]; };
struct Instance { Vertex ends[2]; };
static_assert(sizeof(Instance)==64 && sizeof(H)==8);
inline Segment selected{};
inline SRWLOCK selectionLock = SRWLOCK_INIT;
inline void Publish(Segment s = {}) {
    AcquireSRWLockExclusive(&selectionLock);
    selected = s;
    ReleaseSRWLockExclusive(&selectionLock);
}
inline Segment Select(const stake::Design& design, size_t index, uintptr_t state, unsigned hidden) {
    size_t f, i;
    if (!state || !design.At(index, &f, &i)) return {};
    const auto& road = design.f[f];
    if (road.pad || road.area < 0 || road.area >= 8 || (hidden & (1u << road.area)) || road.pts.size()<2) return {};
    size_t j = i+1;
    if (j==road.pts.size()) {
        if (road.closed) j=0;
        else { j=i; --i; }
    }
    const auto& a=road.pts[i];
    const auto& b=road.pts[j];
    if (!(std::hypot(a.x-b.x,a.z-b.z)>0.01)) return {};
    return {state, {{a.x,a.y,a.z},{b.x,b.y,b.z}}};
}
inline bool Pack(const Segment& s, const double* origin, Instance& out) {
    for (int i=0;i<2;++i) {
        Vertex v{{},0,{0.02f,1.f,1.f,1.f}};
        for (int k=0;k<3;++k) {
            double d=s.xyz[i][k]-origin[k];
            if (!std::isfinite(d) || std::abs(d)>100000) return false;
            v.xyz[k]=float(d);
        }
        out.ends[i]=v;
    }
    return true;
}

// SDL GPU entry points in this executable. Verify all of them before installing any hook.
struct Entry { unsigned rva; const char* bytes; };
constexpr Entry entries[] = {
    {0x13bd790,"48ff2561c98600"}, {0x13bd750,"48ff2581c98600"}, {0x13bd7d0,"48ff2541c98600"},
    {0x13bf990,"450fb6c048ff2525b88600"}, {0x13c0de0,"48ff25a1ad8600"}, {0x13bd350,"48ff2581cb8600"},
    {0x13c0ea0,"450fb6c948ff253dad8600"}, {0x13bdbf0,"48ff2531c78600"}, {0x13bd400,"48ff2529cb8600"},
    {0x13bd440,"48ff2509cb8600"}, {0x13bfd00,"48ff2549b68600"}, {0x13bdb50,"48ff2581c78600"},
    {0x13bfec0,"48ff2569b58600"}, {0x13bff30,"48ff2531b58600"}, {0x13bfef0,"48ff2551b58600"}
};
enum Fn { CreatePipeline, CreateBuffer, CreateTransfer, Map, Unmap, BeginCopy, Copy, EndCopy,
          BindPipeline, BindStorage, PushVertex, DrawPrimitives, FreeBuffer, FreeTransfer, FreePipeline };
#ifdef DEPTH_PROBE_TEST
inline H mock[FreePipeline+1]{};
template<class T> inline T Sdl(Fn f) { return reinterpret_cast<T>(mock[f]); }
#else
template<class T> inline T Sdl(Fn f) { return reinterpret_cast<T>(api->game + entries[f].rva); }
#endif
struct Info { unsigned usage,size,props; };
struct Region { H buffer; unsigned offset,size; };
struct Resources { H device{}, native{}, pipeline{}, buffer{}, transfer{}; };
inline Resources gpu{};
struct Frame { H renderer{},state{},cmd{}; Instance data{}; };
inline thread_local Frame frame{};
inline void Clear() {
    ready=false;
    frame={};
    if (gpu.buffer) Sdl<Release>(FreeBuffer)(gpu.device,gpu.buffer);
    if (gpu.transfer) Sdl<Release>(FreeTransfer)(gpu.device,gpu.transfer);
    if (gpu.pipeline) Sdl<Release>(FreePipeline)(gpu.device,gpu.pipeline);
    gpu={};
}
inline void ReleaseHook(H device,H pipeline) {
    if (device==gpu.device && pipeline==gpu.native) Clear();
    releaseNext(device,pipeline);
}
inline H MakeHook(H ctx,const unsigned char* desc) {
    H native=makeNext(ctx,desc);
    if (!installed || !native) return native;
    if (gpu.device) Clear();
    // The game passes a tracker whose first field points to its device wrapper.
    H wrapper{},device{};
    if (!dtg::Rd(uintptr_t(ctx),&wrapper) || !wrapper || !dtg::Rd(uintptr_t(wrapper),&device) || !device ||
        desc[0x82] || desc[0x83] || desc[0x98]!=1 || desc[0x5c]!=5) {
        api->Log(mod,"depth probe: unexpected pipeline descriptor, disabled");
        return native;
    }
    alignas(8) unsigned char copy[0xa8];
    memcpy(copy,desc,sizeof copy);
    copy[0x82]=1; // inherit the game's reversed depth comparison, leave depth writes off
    gpu.device=device;
    gpu.native=native;
    gpu.pipeline=Sdl<Make>(CreatePipeline)(device,copy);
    const Info storage{8,sizeof(Instance),0}, transfer{0,sizeof(Instance),0};
    using Create=H (*)(H,const Info*);
    if (gpu.pipeline) gpu.buffer=Sdl<Create>(CreateBuffer)(device,&storage);
    if (gpu.buffer) gpu.transfer=Sdl<Create>(CreateTransfer)(device,&transfer);
    if (!gpu.transfer) { Clear(); api->Log(mod,"depth probe: GPU resource creation failed"); }
    else { ready=true; api->Log(mod,"depth probe: separate pipeline ready, depth test on, writes off"); }
    return native;
}
inline void PrepareHook(H renderer,H state,H view,const double* origin) {
    frame={};
    if (ready) {
        AcquireSRWLockShared(&selectionLock);
        Segment s=selected;
        ReleaseSRWLockShared(&selectionLock);
        H native{};
        if (s.state && s.state==uintptr_t(state) && dtg::Rd(uintptr_t(renderer)+0xcf0,&native) &&
            native==gpu.native && Pack(s,origin,frame.data)) {
            frame.renderer=renderer;
            frame.state=state;
        }
    }
    prepareNext(renderer,state,view,origin);
}
inline void UploadHook(H renderer,H cmd,H state) {
    uploadNext(renderer,cmd,state);
    if (!ready || !frame.renderer || frame.renderer!=renderer || frame.state!=state) return;
    H dst=Sdl<H(*)(H,H,bool)>(Map)(gpu.device,gpu.transfer,true);
    if (!dst) return;
    memcpy(dst,&frame.data,sizeof frame.data);
    Sdl<void(*)(H,H)>(Unmap)(gpu.device,gpu.transfer);
    H pass=Sdl<H(*)(H)>(BeginCopy)(cmd);
    if (!pass) return;
    const Region src{gpu.transfer,0,0}, target{gpu.buffer,0,sizeof(Instance)};
    Sdl<void(*)(H,const Region*,const Region*,bool)>(Copy)(pass,&src,&target,true);
    Sdl<void(*)(H)>(EndCopy)(pass);
    frame.cmd=cmd;
}
inline void DrawHook(H renderer,H cmd,H pass,H view,bool alt,H extra) {
    // This call follows the optional native strings draw even when that list is empty.
    if (ready && cmd && frame.cmd==cmd && frame.renderer==renderer && pass && view && !alt && !extra) {
        unsigned w{},h{};
        if (dtg::Rd(uintptr_t(renderer)+0x140,&w) && dtg::Rd(uintptr_t(renderer)+0x144,&h) && w && h) {
            const float width[4]={4.f/w,4.f/h,0,0};
            Sdl<void(*)(H,H)>(BindPipeline)(pass,gpu.pipeline);
            Sdl<void(*)(H,unsigned,H*,unsigned)>(BindStorage)(pass,0,&gpu.buffer,1);
            auto push=Sdl<void(*)(H,unsigned,const void*,unsigned)>(PushVertex);
            push(cmd,0,view,0x850);
            push(cmd,1,width,sizeof width);
            Sdl<void(*)(H,unsigned,unsigned,unsigned,unsigned)>(DrawPrimitives)(pass,6,1,0,0);
            if (++draws==1) api->Log(mod,"depth probe: first cyan segment submitted");
        }
    }
    frame={};
    drawNext(renderer,cmd,pass,view,alt,extra);
}
inline bool Install(const MLApi* loader,const char* name) {
    api=loader; mod=name;
    if (api->version<3 || !dtg::g_b || strcmp(dtg::g_b->id,"25c710534b58") || !api->HookCall ||
        !dtg::Is(0xc51cc2,"c684247206000000") || !dtg::Is(0xc51bc9,"c684247306000000") ||
        !dtg::Is(0xc5c054,"c5fe6f00488dbb34170000c5fe7f842430020000c5f877") ||
        !dtg::Is(0xc5c07b,"488b9424982000004d89f84889d9") ||
        !dtg::Is(0xc62d1c,"48c7442428000000004c8b4c24504d89e04889d9c744242000000000488b942498200000")) return false;
    for (auto e: entries) if (!dtg::Is(e.rva,e.bytes)) return false;
    // Creation last. A partial installation just forwards the original calls.
    installed=api->HookCall(mod,0xc1db4a,0x13bfef0,(H)ReleaseHook,(H*)&releaseNext) &&
              api->HookCall(mod,0xc5c06b,0xc452c0,(H)PrepareHook,(H*)&prepareNext) &&
              api->HookCall(mod,0xc5c089,0xc5a680,(H)UploadHook,(H*)&uploadNext) &&
              api->HookCall(mod,0xc62d40,0xc34cd0,(H)DrawHook,(H*)&drawNext) &&
              api->HookCall(mod,0xc51ce2,0x1a8f540,(H)MakeHook,(H*)&makeNext);
    return installed;
}
} // namespace depthprobe
