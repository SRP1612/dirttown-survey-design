// Depth-tested world overlay. Game build and call sites documented in dev/research/native_grade_rendering_2026-12-17.md.
#pragma once
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>
#include "dt_game.h"
#include "session_stats.h"

namespace worlddepth {
#ifndef WORLD_DEPTH_TEST
#include "../build/world_vs.h"
#include "../build/world_fs.h"
#else
constexpr unsigned char world_vs[]={0}, world_fs[]={1};
#endif

// Shift geometry vertically by the controlled machine's active grade offset (+0x608 on both supported builds)
// without altering design heights, auto-level servo targets, or cut/fill differences.
inline double MachineGradeOffset(uintptr_t machine, const dtg::Build* build) {
    if (!machine || (build != &dtg::kPublic && build != &dtg::kStaging)) return 0.0;
    constexpr uint32_t offField = 0x608;
    float off = 0.f;
    if (!dtg::Rd(machine + offField, &off) || !std::isfinite(off) || std::fabs(off) > 100.f) return 0.0;
    return std::fabs(off) < 1e-5f ? 0.0 : double(off);
}
inline double ActiveGradeOffset(const MLApi* ml, uintptr_t site) {
    if (!ml || !site || !dtg::g_b || !ml->Controlled) return 0.0;
    const uintptr_t m = ml->Controlled(site);
    if (!m) return 0.0;
    int32_t player = 0; int64_t walkers = 0; uintptr_t w = 0;
    if (dtg::Rd(site + dtg::g_b->player, &player) && dtg::Rd(site + dtg::g_b->walkers, &walkers))
        w = dtg::MachineAt(site, int64_t(player) + walkers);
    if (m == w) return 0.0;
    return MachineGradeOffset(m, dtg::g_b);
}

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


struct Vertex { float xyz[3]; unsigned color; float offset[2], uv[2]; };
static_assert(sizeof(Vertex)==32 && sizeof(H)==8);
struct Atlas { unsigned w{},h{}; std::vector<unsigned char> alpha; };
struct Mesh {
    uintptr_t state{};
    double eye[3]{};
    std::vector<Vertex> vertices;
    std::shared_ptr<const Atlas> atlas;
};
inline std::atomic<std::shared_ptr<const Mesh>> published;
inline void Publish(std::shared_ptr<const Mesh> mesh={}) { published.store(std::move(mesh)); }
inline void Fail(const char* why) {
    if (ready.exchange(false)) api->Log(mod,"world depth: %s, reverting to see-through",why);
    Publish();
}

// SDL GPU entry points per executable build. Verify all of them before installing any hook.
struct Entry { unsigned rva; const char* bytes; };
constexpr Entry entriesPublic[] = {
    {0x1436190,"48ff2581408e00"}, {0x1436150,"48ff25a1408e00"}, {0x14361d0,"48ff2561408e00"},
    {0x1438390,"450fb6c048ff25452f8e00"}, {0x14397e0,"48ff25c1248e00"}, {0x1435d50,"48ff25a1428e00"},
    {0x14398a0,"450fb6c948ff255d248e00"}, {0x14365f0,"48ff25513e8e00"}, {0x1435e00,"48ff2549428e00"},
    {0x1435e40,"48ff2529428e00"}, {0x1438700,"48ff25692d8e00"}, {0x1436550,"48ff25a13e8e00"},
    {0x14388c0,"48ff25892c8e00"}, {0x1438930,"48ff25512c8e00"}, {0x14388f0,"48ff25712c8e00"},
    {0x14361b0,"48ff2571408e00"}, {0x1438910,"48ff25612c8e00"}, {0x1435de0,"48ff2559428e00"}
};
constexpr Entry entriesStaging[] = {
    {0x130ad70,"48ff25c10a8400"}, {0x130ad30,"48ff25e10a8400"}, {0x130adb0,"48ff25a10a8400"},
    {0x130cf70,"450fb6c048ff2585f98300"}, {0x130e3c0,"48ff2501ef8300"}, {0x130a930,"48ff25e10c8400"},
    {0x130e480,"450fb6c948ff259dee8300"}, {0x130b1d0,"48ff2591088400"}, {0x130a9e0,"48ff25890c8400"},
    {0x130aa20,"48ff25690c8400"}, {0x130d2e0,"48ff25a9f78300"}, {0x130b130,"48ff25e1088400"},
    {0x130d4a0,"48ff25c9f68300"}, {0x130d510,"48ff2591f68300"}, {0x130d4d0,"48ff25b1f68300"},
    {0x130ad90,"48ff25b10a8400"}, {0x130d4f0,"48ff25a1f68300"}, {0x130a9c0,"48ff25990c8400"}
};
inline const Entry* activeEntries = nullptr;
inline unsigned nativePipelineOff = 0xcf0;
enum Fn { CreatePipeline, CreateBuffer, CreateTransfer, Map, Unmap, BeginCopy, Copy, EndCopy,
          BindPipeline, BindStorage, PushVertex, DrawPrimitives, FreeBuffer, FreeTransfer, FreePipeline, CreateShader, FreeShader, BindFragment };
#ifdef WORLD_DEPTH_TEST
inline H mock[BindFragment+1]{};
template<class T> inline T Sdl(Fn f) { return reinterpret_cast<T>(mock[f]); }
#else
template<class T> inline T Sdl(Fn f) { return reinterpret_cast<T>(api->game + activeEntries[f].rva); }
#endif
struct Info { unsigned usage,size,props; };
struct Region { H buffer; unsigned offset,size; };

struct Buffer { H storage{},transfer{}; unsigned capacity{}; };
struct Resources {
    H device{},native{},pipeline{};
    Buffer mesh,atlas;
    std::shared_ptr<const Atlas> uploaded;
};
inline Resources gpu{};
struct Frame {
    H renderer{},state{},cmd{};
    std::shared_ptr<const Mesh> mesh;
    struct Uniform { float delta[4]{}; unsigned width{},height{},pad[2]{}; } params;
};
inline thread_local Frame frame{};
inline void Free(Buffer& b) {
    if (b.storage) Sdl<Release>(FreeBuffer)(gpu.device,b.storage);
    if (b.transfer) Sdl<Release>(FreeTransfer)(gpu.device,b.transfer);
    b={};
}
inline bool Stage(Buffer& b,const void* data,unsigned bytes) {
    if (bytes>b.capacity) {
        Free(b);
        unsigned cap=4096;
        while (cap<bytes) cap*=2;
        const Info storage{8,cap,0}, transfer{0,cap,0};
        using Create=H (*)(H,const Info*);
        b.storage=Sdl<Create>(CreateBuffer)(gpu.device,&storage);
        if (b.storage) b.transfer=Sdl<Create>(CreateTransfer)(gpu.device,&transfer);
        if (!b.transfer) { Free(b); return false; }
        b.capacity=cap;
    }
    H dst=Sdl<H(*)(H,H,bool)>(Map)(gpu.device,b.transfer,true);
    if (!dst) return false;
    memcpy(dst,data,bytes);
    Sdl<void(*)(H,H)>(Unmap)(gpu.device,b.transfer);
    return true;
}
inline void Send(H pass,const Buffer& b,unsigned bytes) {
    const Region src{b.transfer,0,0}, target{b.storage,0,bytes};
    Sdl<void(*)(H,const Region*,const Region*,bool)>(Copy)(pass,&src,&target,true);
}
inline void Clear() {
    ready=false;
    Publish();
    frame={};
    Free(gpu.mesh);
    Free(gpu.atlas);
    if (gpu.pipeline) Sdl<Release>(FreePipeline)(gpu.device,gpu.pipeline);
    gpu={};
}
inline void ReleaseHook(H device,H pipeline) {
    if (device==gpu.device && pipeline==gpu.native) Clear();
    releaseNext(device,pipeline);
}
// SDL_GPUShaderCreateInfo on x64. Both shaders read one storage buffer.
struct Shader {
    size_t size; const unsigned char* code; const char* entry;
    unsigned format,stage,samplers,textures,buffers,uniforms,props;
};
static_assert(sizeof(Shader)==56);
inline H MakeHook(H ctx,const unsigned char* desc) {
    H native=makeNext(ctx,desc);
    if (!installed || !native) return native;
    if (gpu.device) Clear();
    H wrapper{},device{};
    if (!dtg::Rd(uintptr_t(ctx),&wrapper) || !wrapper || !dtg::Rd(uintptr_t(wrapper),&device) || !device ||
        desc[0x82] || desc[0x83] || desc[0x98]!=1 || desc[0x5c]!=5 || desc[0x90]!=2) {
        api->Log(mod,"world depth: unexpected pipeline descriptor, using see-through");
        return native;
    }
    const Shader vs{sizeof world_vs,world_vs,"world_vs",8,0,0,0,1,2,0};
    const Shader fs{sizeof world_fs,world_fs,"world_fs",8,1,0,0,1,0,0};
    auto create=Sdl<H(*)(H,const Shader*)>(CreateShader);
    H shaders[]={create(device,&vs),create(device,&fs)};
    gpu.device=device;
    gpu.native=native;
    if (shaders[0] && shaders[1]) {
        alignas(8) unsigned char copy[0xa8];
        memcpy(copy,desc,sizeof copy);
        memcpy(copy,shaders,sizeof shaders);
        memset(copy+0x38,0,4); // cull mode NONE for both windings of bank ribbons
        // Reversed-Z scene pass: bias towards camera so on-grade lines don't thin or gap over terrain detail.
        const float biasConstant=2.f, biasClamp=0.f, biasSlope=1.5f;
        memcpy(copy+0x40,&biasConstant,4);
        memcpy(copy+0x44,&biasClamp,4);
        memcpy(copy+0x48,&biasSlope,4);
        copy[0x4c]=1; // enable_depth_bias
        copy[0x82]=1; // keep reversed comparison and depth writes disabled
        gpu.pipeline=Sdl<Make>(CreatePipeline)(device,copy);
    }
    for (H shader:shaders) if (shader) Sdl<Release>(FreeShader)(device,shader);
    ready=gpu.pipeline!=nullptr;
    api->Log(mod,"world depth: %s",ready ? "pipeline ready" : "shader or pipeline creation failed, using see-through");
    return native;
}
inline void PrepareHook(H renderer,H state,H view,const double* origin) {
    frame={};
    auto mesh=published.load();
    if (ready && mesh && (!mesh->state || mesh->state==uintptr_t(state))) {
        session::DepthTimer timer{session::depthPrepare};
        H native{};
        if (dtg::Rd(uintptr_t(renderer)+nativePipelineOff,&native) && native==gpu.native) {
            frame.renderer=renderer;
            frame.state=state;
            frame.mesh=mesh;
            for (int k=0;k<3;++k) frame.params.delta[k]=float(mesh->eye[k]-origin[k]);
            frame.params.width=mesh->atlas->w;
            frame.params.height=mesh->atlas->h;
        }
    }
    prepareNext(renderer,state,view,origin);
}
inline void UploadHook(H renderer,H cmd,H state) {
    uploadNext(renderer,cmd,state);
    if (!ready || !frame.mesh || frame.renderer!=renderer || frame.state!=state) return;
    session::DepthTimer timer{session::depthUpload};
    const Mesh& m=*frame.mesh;
    const bool newAtlas=gpu.uploaded!=m.atlas;
    const size_t bytes=m.vertices.size()*sizeof(Vertex), pixels=m.atlas->alpha.size();
    if (!bytes || !pixels || bytes>128u*1024*1024 || pixels>64u*1024*1024 ||
        !Stage(gpu.mesh,m.vertices.data(),unsigned(bytes)) ||
        (newAtlas && !Stage(gpu.atlas,m.atlas->alpha.data(),unsigned(pixels)))) {
        Fail("buffer allocation or mapping failed");
        return;
    }
    H pass=Sdl<H(*)(H)>(BeginCopy)(cmd);
    if (!pass) { Fail("copy pass failed"); return; }
    Send(pass,gpu.mesh,unsigned(bytes));
    if (newAtlas) Send(pass,gpu.atlas,unsigned(pixels));
    Sdl<void(*)(H)>(EndCopy)(pass);
    gpu.uploaded=m.atlas;
    frame.cmd=cmd;
}
inline void DrawHook(H renderer,H cmd,H pass,H view,bool alt,H extra) {
    if (ready && cmd && frame.cmd==cmd && frame.renderer==renderer && pass && view && !alt && !extra) {
        session::DepthTimer timer{session::depthDraw};
        Sdl<void(*)(H,H)>(BindPipeline)(pass,gpu.pipeline);
        using Bind=void(*)(H,unsigned,H*,unsigned);
        Sdl<Bind>(BindStorage)(pass,0,&gpu.mesh.storage,1);
        Sdl<Bind>(BindFragment)(pass,0,&gpu.atlas.storage,1);
        auto push=Sdl<void(*)(H,unsigned,const void*,unsigned)>(PushVertex);
        push(cmd,0,view,64);
        push(cmd,1,&frame.params,sizeof frame.params);
        unsigned count=unsigned(frame.mesh->vertices.size());
        Sdl<void(*)(H,unsigned,unsigned,unsigned,unsigned)>(DrawPrimitives)(pass,count,1,0,0);
        if (++draws==1) api->Log(mod,"world depth: first draw, %u vertices",count);
    }
    frame={};
    drawNext(renderer,cmd,pass,view,alt,extra);
}
inline bool Install(const MLApi* loader,const char* name) {
    api=loader; mod=name;
    if (api->version<3 || !dtg::g_b || !api->HookCall) return false;
    struct WdBuild {
        const char* id; const Entry* entries; unsigned nativeOff;
        unsigned chkFlag1, chkFlag2, chkPrep, chkUpload, chkDraw;
        const char* patFlag1; const char* patFlag2; const char* patPrep; const char* patUpload; const char* patDraw;
        unsigned relSite, relFn, prepSite, prepFn, upSite, upFn, drawSite, drawFn, makeSite, makeFn;
    };
    static constexpr WdBuild kWdBuilds[] = {
        { "8bc760ee0dcf", entriesPublic, 0xcf8,
          0xc7e1a6, 0xc7e0ad, 0xcb4658, 0xcb467b, 0xcbc54a,
          "c68424e205000000", "c68424e305000000",
          "c5fe7f842450020000488dbb34170000c5f877",
          "488b9424382000004989e84889d9",
          "48c7442428000000004c8b4c24704d89e84889d9c744242000000000488b942438200000",
          0xc7a88a, 0x14388f0, 0xcb466b, 0xca2410, 0xcb4689, 0xcb2f90, 0xcbc56e, 0xc92950, 0xc7e1c6, 0x1ba3840 },
        { "d92831bb5c11", entriesStaging, 0xcf8,
          0xbcba8f, 0xbcb9c4, 0xbf8538, 0xbf855b, 0xbfff35,
          "c68424b205000000", "c68424b305000000",
          "c5fe7f842430020000488dbb34170000c5f877",
          "488b9424982200004989e84889d9",
          "48c7442428000000004c8b4c24504d89e84889d9c744242000000000488b942498220000",
          0xbc828a, 0x130d4d0, 0xbf854b, 0xbf4f60, 0xbf8569, 0xbd32f0, 0xbfff59, 0xbdff90, 0xbcbabf, 0x1a08cf0 },
    };
    const WdBuild* wb = nullptr;
    for (const auto& b : kWdBuilds) if (!strcmp(dtg::g_b->id, b.id)) wb = &b;
    if (!wb) return false;
    if (!dtg::Is(wb->chkFlag1,wb->patFlag1) || !dtg::Is(wb->chkFlag2,wb->patFlag2) ||
        !dtg::Is(wb->chkPrep,wb->patPrep) || !dtg::Is(wb->chkUpload,wb->patUpload) ||
        !dtg::Is(wb->chkDraw,wb->patDraw)) return false;
    for (int i = 0; i <= BindFragment; ++i) if (!dtg::Is(wb->entries[i].rva,wb->entries[i].bytes)) return false;
    activeEntries = wb->entries;
    nativePipelineOff = wb->nativeOff;
    // Creation last. A partial installation just forwards the original calls.
    installed=api->HookCall(mod,wb->relSite,wb->relFn,(H)ReleaseHook,(H*)&releaseNext) &&
              api->HookCall(mod,wb->prepSite,wb->prepFn,(H)PrepareHook,(H*)&prepareNext) &&
              api->HookCall(mod,wb->upSite,wb->upFn,(H)UploadHook,(H*)&uploadNext) &&
              api->HookCall(mod,wb->drawSite,wb->drawFn,(H)DrawHook,(H*)&drawNext) &&
              api->HookCall(mod,wb->makeSite,wb->makeFn,(H)MakeHook,(H*)&makeNext);
    return installed;
}
} // namespace worlddepth



