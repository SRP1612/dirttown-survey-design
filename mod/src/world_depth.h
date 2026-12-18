// Depth-tested world overlay. Game build and call sites documented in dev/research/native_grade_rendering_2026-12-17.md.
#pragma once
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>
#include "dt_game.h"

namespace worlddepth {
#ifndef WORLD_DEPTH_TEST
#include "../build/world_vs.h"
#include "../build/world_fs.h"
#else
constexpr unsigned char world_vs[]={0}, world_fs[]={1};
#endif

// Shift geometry vertically by the controlled machine's active grade offset (+0x5D8 on 5c25/25c7, +0x608 on 6b14)
// without altering design heights, auto-level servo targets, or cut/fill differences.
inline double MachineGradeOffset(uintptr_t machine, const dtg::Build* build) {
    if (!machine || !build) return 0.0;
    uint32_t offField = 0;
    if (!strcmp(build->id, "25c710534b58") || !strcmp(build->id, "5c25db8fe242")) offField = 0x5D8;
    else if (!strcmp(build->id, "6b14b4017d86")) offField = 0x608;
    else return 0.0;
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
constexpr Entry entries25c7[] = {
    {0x13bd790,"48ff2561c98600"}, {0x13bd750,"48ff2581c98600"}, {0x13bd7d0,"48ff2541c98600"},
    {0x13bf990,"450fb6c048ff2525b88600"}, {0x13c0de0,"48ff25a1ad8600"}, {0x13bd350,"48ff2581cb8600"},
    {0x13c0ea0,"450fb6c948ff253dad8600"}, {0x13bdbf0,"48ff2531c78600"}, {0x13bd400,"48ff2529cb8600"},
    {0x13bd440,"48ff2509cb8600"}, {0x13bfd00,"48ff2549b68600"}, {0x13bdb50,"48ff2581c78600"},
    {0x13bfec0,"48ff2569b58600"}, {0x13bff30,"48ff2531b58600"}, {0x13bfef0,"48ff2551b58600"},
    {0x13bd7b0,"48ff2551c98600"}, {0x13bff10,"48ff2541b58600"}, {0x13bd3e0,"48ff2539cb8600"}
};
constexpr Entry entries6b14[] = {
    {0x1496010,"48ff25e1318800"}, {0x1495fd0,"48ff2501328800"}, {0x1496050,"48ff25c1318800"},
    {0x1498210,"450fb6c048ff25a5208800"}, {0x1499660,"48ff2521168800"}, {0x1495bd0,"48ff2501348800"},
    {0x1499720,"450fb6c948ff25bd158800"}, {0x1496470,"48ff25b12f8800"}, {0x1495c80,"48ff25a9338800"},
    {0x1495cc0,"48ff2589338800"}, {0x1498580,"48ff25c91e8800"}, {0x14963d0,"48ff2501308800"},
    {0x1498740,"48ff25e91d8800"}, {0x14987b0,"48ff25b11d8800"}, {0x1498770,"48ff25d11d8800"},
    {0x1496030,"48ff25d1318800"}, {0x1498790,"48ff25c11d8800"}, {0x1495c60,"48ff25b9338800"}
};
inline const Entry* activeEntries = entries25c7;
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
        const char* patPrep; const char* patUpload; const char* patDraw;
        unsigned relSite, relFn, prepSite, prepFn, upSite, upFn, drawSite, drawFn, makeSite, makeFn;
    };
    static constexpr WdBuild kWdBuilds[] = {
        { "25c710534b58", entries25c7, 0xcf0,
          0xc51cc2, 0xc51bc9, 0xc5c054, 0xc5c07b, 0xc62d1c,
          "c5fe6f00488dbb34170000c5fe7f842430020000c5f877",
          "488b9424982000004d89f84889d9",
          "48c7442428000000004c8b4c24504d89e04889d9c744242000000000488b942498200000",
          0xc1db4a, 0x13bfef0, 0xc5c06b, 0xc452c0, 0xc5c089, 0xc5a680, 0xc62d40, 0xc34cd0, 0xc51ce2, 0x1a8f540 },
        { "6b14b4017d86", entries6b14, 0xcf8,
          0xcd4097, 0xcd3f9e, 0xcde3a1, 0xcde3c8, 0xce511c,
          "c5fe6f00488dbb34170000c5fe7f842420020000c5f877",
          "488b9424882000004d89f84889d9",
          "48c7442428000000004c8b4c24504d89e04889d9c744242000000000488b942488200000",
          0xc9fe0a, 0x1498770, 0xcde3b8, 0xcc7740, 0xcde3d6, 0xcdca80, 0xce5140, 0xcb6f90, 0xcd40b7, 0x1b71e70 },
    };
    const WdBuild* wb = nullptr;
    for (const auto& b : kWdBuilds) if (!strcmp(dtg::g_b->id, b.id)) wb = &b;
    if (!wb) return false;
    if (!dtg::Is(wb->chkFlag1,"c684247206000000") || !dtg::Is(wb->chkFlag2,"c684247306000000") ||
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



