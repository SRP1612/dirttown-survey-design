#define NOMINMAX
#define WORLD_DEPTH_TEST
#include "../src/world_depth.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace worlddepth;

static int released, shadersFreed, forwards, copied, pushed, submitted, boundStorage, boundFragment;
static std::vector<unsigned char> stagingBuf(65536);
static int dev, nativePipe, depthPipe, meshStorage, meshStaging, atlasStorage, atlasStaging, vsHandle, fsHandle;
static int commands, renderPass, copyPass, state;
static int storageCreates, transferCreates;

static void Log(const char*, const char*, ...) {}

static H CreateShaderMock(H device, const Shader* s) {
    assert(device == &dev && s->format == 8 && s->buffers == 1);
    if (s->stage == 0) {
        assert(s->uniforms == 2 && strcmp(s->entry, "world_vs") == 0);
        return &vsHandle;
    }
    assert(s->stage == 1 && s->uniforms == 0 && strcmp(s->entry, "world_fs") == 0);
    return &fsHandle;
}

static void FreeShaderMock(H device, H shader) {
    assert(device == &dev && (shader == &vsHandle || shader == &fsHandle));
    ++shadersFreed;
}

static H CreatePipelineMock(H device, const unsigned char* desc) {
    assert(device == &dev);
    // Verify depth test enabled, depth write disabled, cull mode NONE, and reversed-Z depth bias enabled
    assert(desc[0x82] == 1 && desc[0x83] == 0 && desc[0x5c] == 5 && desc[0x90] == 2);
    unsigned cull = 1;
    memcpy(&cull, desc + 0x38, 4);
    assert(cull == 0);
    float biasConst = 0.f, biasSlope = 0.f;
    memcpy(&biasConst, desc + 0x40, 4);
    memcpy(&biasSlope, desc + 0x48, 4);
    assert(desc[0x4c] == 1 && biasConst > 0.f && biasSlope > 0.f);
    return &depthPipe;
}

static void FreeResourceMock(H device, H resource) {
    assert(device == &dev && (resource == &meshStorage || resource == &meshStaging ||
                              resource == &atlasStorage || resource == &atlasStaging ||
                              resource == &depthPipe));
    ++released;
}

static uintptr_t g_controlledMock = 0;
static uintptr_t ControlledMock(uintptr_t) { return g_controlledMock; }

int main() {
    MLApi loader{};
    loader.Log = Log;
    loader.Controlled = ControlledMock;
    api = &loader;
    installed = true;

    makeNext = [](H, const unsigned char* desc) -> H { assert(!desc[0x82]); return &nativePipe; };
    prepareNext = [](H, H, H, const double*) { ++forwards; };
    uploadNext = [](H, H, H) { ++forwards; };
    drawNext = [](H, H, H, H, bool, H) { ++forwards; };
    releaseNext = [](H, H pipe) { assert(pipe == &nativePipe); ++forwards; };

    mock[CreateShader] = (H)CreateShaderMock;
    mock[FreeShader] = (H)FreeShaderMock;
    mock[CreatePipeline] = (H)CreatePipelineMock;
    mock[CreateBuffer] = (H)+[](H, const Info* i) -> H {
        assert(i->usage == 8 && i->size >= 4096);
        return (++storageCreates == 1) ? &meshStorage : &atlasStorage;
    };
    mock[CreateTransfer] = (H)+[](H, const Info* i) -> H {
        assert(i->usage == 0 && i->size >= 4096);
        return (++transferCreates == 1) ? &meshStaging : &atlasStaging;
    };
    mock[Map] = (H)+[](H, H buf, bool cycle) -> H {
        assert(cycle && (buf == &meshStaging || buf == &atlasStaging));
        return stagingBuf.data();
    };
    mock[Unmap] = (H)+[](H, H) {};
    mock[BeginCopy] = (H)+[](H cmd) -> H { assert(cmd == &commands); return &copyPass; };
    mock[Copy] = (H)+[](H p, const Region* src, const Region* dst, bool cycle) {
        assert(p == &copyPass && cycle);
        assert((src->buffer == &meshStaging && dst->buffer == &meshStorage) ||
               (src->buffer == &atlasStaging && dst->buffer == &atlasStorage));
        ++copied;
    };
    mock[EndCopy] = (H)+[](H p) { assert(p == &copyPass); };
    mock[BindPipeline] = (H)+[](H p, H pipe) { assert(p == &renderPass && pipe == &depthPipe); };
    mock[BindStorage] = (H)+[](H, unsigned slot, H* buf, unsigned n) {
        assert(slot == 0 && *buf == &meshStorage && n == 1);
        ++boundStorage;
    };
    mock[BindFragment] = (H)+[](H, unsigned slot, H* buf, unsigned n) {
        assert(slot == 0 && *buf == &atlasStorage && n == 1);
        ++boundFragment;
    };
    mock[PushVertex] = (H)+[](H cmd, unsigned slot, const void*, unsigned size) {
        assert(cmd == &commands && (slot == 0 || slot == 1) && size == (slot ? 32 : 64));
        ++pushed;
    };
    mock[DrawPrimitives] = (H)+[](H p, unsigned n, unsigned count, unsigned, unsigned) {
        assert(p == &renderPass && n == 3 && count == 1);
        ++submitted;
    };
    mock[FreeBuffer] = mock[FreeTransfer] = mock[FreePipeline] = (H)FreeResourceMock;

    unsigned char desc[0xa8]{}, view[64]{};
    H device = &dev, wrapper = &device;
    // Invalid descriptor falls back cleanly
    assert(MakeHook(&wrapper, desc) == &nativePipe && !ready);
    // Valid descriptor creates pipeline + depth bias and frees temporary shader handles
    desc[0x98] = 1; desc[0x5c] = 5; desc[0x90] = 2;
    assert(MakeHook(&wrapper, desc) == &nativePipe && ready && shadersFreed == 2 && !desc[0x82]);

    auto atlas = std::make_shared<Atlas>();
    atlas->w = 4; atlas->h = 4;
    atlas->alpha.assign(16, 255);

    auto mesh = std::make_shared<Mesh>();
    mesh->state = uintptr_t(&state);
    mesh->eye[0] = 100.0; mesh->eye[1] = 30.0; mesh->eye[2] = -50.0;
    mesh->atlas = atlas;
    mesh->vertices = {
        {{1.f, 2.f, 3.f}, 0xffffffffu, {0.f, 0.f}, {0.5f, 0.5f}},
        {{2.f, 2.f, 3.f}, 0xffffffffu, {0.f, 0.f}, {0.5f, 0.5f}},
        {{1.f, 3.f, 3.f}, 0xffffffffu, {0.f, 0.f}, {0.5f, 0.5f}},
    };

    const double origin[] = {98.0, 25.0, -40.0};
    alignas(8) unsigned char renderer[0xd00]{};
    memcpy(renderer + 0xcf0, &gpu.native, sizeof(H));

    auto run = [&](H game) {
        PrepareHook(renderer, game, view, origin);
        UploadHook(renderer, &commands, game);
        DrawHook(renderer, &commands, &renderPass, view, false, nullptr);
    };

    Publish(mesh);
    // Wrong game state skipped
    run(&dev);
    assert(copied == 0 && submitted == 0);

    // Matching game state uploads mesh + atlas and draws
    run(&state);
    assert(copied == 2 && boundStorage == 1 && boundFragment == 1 && pushed == 2 && submitted == 1 && draws == 1);

    // Second frame with unchanged atlas skips atlas re-upload
    run(&state);
    assert(copied == 3 && submitted == 2 && draws == 2);

    // Unpublish (e.g. see-through toggle or overlay off) skips GPU draw
    Publish();
    run(&state);
    assert(copied == 3 && submitted == 2);

    ReleaseHook(&dev, &nativePipe);
    assert(!ready && released == 5 && forwards == 13);

    // Issue #25: Grade offset visual shift check (+0x5D8 on controlled machine, 0 on walker / NaN / out-of-range)
    alignas(16) unsigned char fakeMachine[0x600]{};
    alignas(16) unsigned char fakeWalker[0x600]{};
    float offsetVal = 3.0f;
    memcpy(fakeMachine + 0x5D8, &offsetVal, sizeof(float));
    float walkerVal = 2.5f;
    memcpy(fakeWalker + 0x5D8, &walkerVal, sizeof(float));

    const dtg::Build* b25c7 = &dtg::kBuilds[6]; // 25c710534b58
    dtg::g_b = b25c7;
    assert(std::fabs(MachineGradeOffset(uintptr_t(fakeMachine), b25c7) - 3.0) < 1e-6);

    float negOffset = -1.25f;
    memcpy(fakeMachine + 0x5D8, &negOffset, sizeof(float));
    assert(std::fabs(MachineGradeOffset(uintptr_t(fakeMachine), b25c7) - (-1.25)) < 1e-6);

    float badOffset = NAN;
    memcpy(fakeMachine + 0x5D8, &badOffset, sizeof(float));
    assert(MachineGradeOffset(uintptr_t(fakeMachine), b25c7) == 0.0);

    memcpy(fakeMachine + 0x5D8, &offsetVal, sizeof(float));
    // Site with machines vector [fakeMachine, fakeWalker], player=0, walkers=1 -> walker is index 1
    uintptr_t machines[2] = {uintptr_t(fakeMachine), uintptr_t(fakeWalker)};
    std::vector<unsigned char> fakeSite(0x16000, 0);
    uintptr_t vecBegin = uintptr_t(machines), vecEnd = uintptr_t(machines + 2);
    int32_t playerIdx = 0; int64_t walkerBase = 1;
    memcpy(fakeSite.data() + b25c7->mach, &vecBegin, 8);
    memcpy(fakeSite.data() + b25c7->mach + 8, &vecEnd, 8);
    memcpy(fakeSite.data() + b25c7->player, &playerIdx, 4);
    memcpy(fakeSite.data() + b25c7->walkers, &walkerBase, 8);

    // Seated in machine -> +3.0 m grade offset
    g_controlledMock = uintptr_t(fakeMachine);
    assert(std::fabs(ActiveGradeOffset(&loader, uintptr_t(fakeSite.data())) - 3.0) < 1e-6);

    // On foot (controlled == walker) -> 0.0 m offset
    g_controlledMock = uintptr_t(fakeWalker);
    assert(ActiveGradeOffset(&loader, uintptr_t(fakeSite.data())) == 0.0);

    // staging3 (6b14b4017d86): grade offset shifted +0x30 to +0x608
    alignas(16) unsigned char fakeMachine6b14[0x640]{};
    float offset6b14 = 1.75f;
    memcpy(fakeMachine6b14 + 0x608, &offset6b14, sizeof(float));
    const dtg::Build* b6b14 = &dtg::kBuilds[7]; // 6b14b4017d86
    assert(std::fabs(MachineGradeOffset(uintptr_t(fakeMachine6b14), b6b14) - 1.75) < 1e-6);

    puts("PASS world depth pipeline, bias, atlas caching, fallback, release and grade offset");
    return 0;
}
