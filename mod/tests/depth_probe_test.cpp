#define NOMINMAX
#define DEPTH_PROBE_TEST
#include "../src/depth_probe.h"
#include <cassert>

using namespace depthprobe;
static int released, forwards, copied, pushed, submitted;
static Instance mapped;
static int dev, nativePipe, testPipe, storage, staging, commands, renderPass, copyPass, state;
static void Log(const char*,const char*,...) {}
static H Pipeline(H device,const unsigned char* desc) {
    assert(device==&dev && desc[0x82]==1 && desc[0x83]==0 && desc[0x5c]==5);
    return &testPipe;
}
static void Free(H device,H resource) {
    assert(device==&dev && (resource==&storage || resource==&staging || resource==&testPipe));
    ++released;
}
int main() {
    MLApi loader{};
    loader.Log=Log;
    api=&loader;
    installed=true;
    makeNext=[](H,const unsigned char* desc)->H { assert(!desc[0x82]); return &nativePipe; };
    prepareNext=[](H,H,H,const double*){ ++forwards; };
    uploadNext=[](H,H,H){ ++forwards; };
    drawNext=[](H,H,H,H,bool,H){ ++forwards; };
    releaseNext=[](H,H pipe){ assert(pipe==&nativePipe); ++forwards; };
    mock[CreatePipeline]=(H)Pipeline;
    mock[CreateBuffer]=(H)+[](H,const Info* i)->H { assert(i->size==64 && i->usage==8); return &storage; };
    mock[CreateTransfer]=(H)+[](H,const Info* i)->H { assert(i->size==64 && !i->usage); return &staging; };
    mock[Map]=(H)+[](H,H buf,bool cycle)->H { assert(cycle && buf==&staging); return &mapped; };
    mock[Unmap]=(H)+[](H,H){};
    mock[BeginCopy]=(H)+[](H cmd)->H { assert(cmd==&commands); return &copyPass; };
    mock[Copy]=(H)+[](H p,const Region* src,const Region* dst,bool cycle){
        assert(p==&copyPass && cycle && src->buffer==&staging && dst->buffer==&storage && dst->size==64);
        ++copied;
    };
    mock[EndCopy]=(H)+[](H p){ assert(p==&copyPass); };
    mock[BindPipeline]=(H)+[](H p,H pipe){ assert(p==&renderPass && pipe==&testPipe); };
    mock[BindStorage]=(H)+[](H,unsigned slot,H* buf,unsigned n){ assert(!slot && *buf==&storage && n==1); };
    mock[PushVertex]=(H)+[](H cmd,unsigned slot,const void*,unsigned size){
        assert(cmd==&commands && slot==unsigned(pushed) && size==(slot?16:0x850)); ++pushed;
    };
    mock[DrawPrimitives]=(H)+[](H p,unsigned n,unsigned count,unsigned,unsigned){
        assert(p==&renderPass && n==6 && count==1 && copied==1 && pushed==2); ++submitted;
    };
    mock[FreeTransfer]=mock[FreeBuffer]=mock[FreePipeline]=(H)Free;
    unsigned char desc[0xa8]{}, view[0x850]{};
    H device=&dev, wrapper=&device;
    assert(MakeHook(&wrapper,desc)==&nativePipe && !ready);
    desc[0x98]=1; desc[0x5c]=5;
    assert(MakeHook(&wrapper,desc)==&nativePipe && ready && !desc[0x82]);
    stake::Design design;
    auto& road=design.f.emplace_back();
    road.area=1;
    road.pts={{11,35,22},{13,37,24},{16,39,26}};
    auto select=[&](size_t i,unsigned mask=0){ return Select(design,i,uintptr_t(&state),mask); };
    assert(!select(SIZE_MAX).state && !select(0,2).state);
    assert(select(2).xyz[0][0]==13);
    road.closed=true;
    assert(select(2).xyz[1][0]==11);
    road.pad=true;
    assert(!select(1).state);
    road.pad=false;
    const double origin[]={10,20,30};
    alignas(8) unsigned char renderer[0xd00]{};
    unsigned size[]={1920,1080};
    memcpy(renderer+0x140,size,sizeof size);
    memcpy(renderer+0xcf0,&gpu.native,sizeof(H));
    auto run=[&](H game){
        PrepareHook(renderer,game,view,origin);
        UploadHook(renderer,&commands,game);
        DrawHook(renderer,&commands,&renderPass,view,false,nullptr);
    };
    Publish(select(0));
    run(&dev); // wrong game state
    assert(!copied && !submitted);
    run(&state);
    assert(submitted==1 && draws==1 && mapped.ends[0].xyz[0]==1 && mapped.ends[0].xyz[1]==2 &&
           mapped.ends[0].xyz[2]==5 && mapped.ends[1].xyz[0]==3 && mapped.ends[1].rgba[3]==1);
    Publish();
    run(&state);
    assert(submitted==1 && copied==1);
    ReleaseHook(&dev,&nativePipe);
    assert(!ready && released==3 && forwards==10);
    puts("PASS depth probe selection, projection inputs, upload, draw, fallback and release");
}
