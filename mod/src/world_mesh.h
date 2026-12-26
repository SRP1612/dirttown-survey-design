// Keep the world's ImGui tessellation, font metrics and label ordering. Each
// vertex has a world anchor and a screen-space offset from that anchor.
#pragma once
#include "world_depth.h"
#include "imgui.h"

namespace worlddepth {
struct Anchor { double x,y,z; ImVec2 pixel; };

inline std::shared_ptr<const Atlas> FontPixels(ImTextureData* tex) {
    static std::shared_ptr<Atlas> cached;
    static int id=-1;
    static ImTextureData* previous=nullptr;
    if (!tex || !tex->Pixels || tex->Width<=0 || tex->Height<=0 ||
        (tex->BytesPerPixel!=1 && tex->BytesPerPixel!=4)) return {};
    size_t n=size_t(tex->Width)*tex->Height;
    if (n>64*1024*1024) return {};
    if (cached && previous==tex && id==tex->UniqueID && tex->Status==ImTextureStatus_OK &&
        cached->w==unsigned(tex->Width) && cached->h==unsigned(tex->Height)) return cached;
    auto a=std::make_shared<Atlas>();
    a->w=tex->Width; a->h=tex->Height;
    a->alpha.resize((n+3)&~size_t(3));
    if (tex->BytesPerPixel==1) memcpy(a->alpha.data(),tex->Pixels,n);
    else for (size_t i=0;i<n;i++) a->alpha[i]=tex->Pixels[i*4+3];
    previous=tex; id=tex->UniqueID; cached=a;
    return a;
}

struct Builder {
    static constexpr size_t kRetainedTags = 131072; // Keep at most 4 MiB of frame-local tag storage.

    ImDrawList list;
    ImTextureData* texture;
    Mesh mesh;
    std::vector<Vertex> tagged;
    float sx,sy;
    Builder(const double* eye,uintptr_t state,ImVec2 size,std::vector<Vertex>* tagScratch=nullptr)
        : list(ImGui::GetDrawListSharedData()),texture(ImGui::GetIO().Fonts->TexData),
          sx(2.f/size.x),sy(-2.f/size.y),tagScratch_(tagScratch) {
        mesh.state=state;
        memcpy(mesh.eye,eye,sizeof mesh.eye);
        list._ResetForNewFrame();
        list.Flags |= ImDrawListFlags_AllowVtxOffset | ImDrawListFlags_AntiAliasedLines;
        list.PushClipRect(ImVec2(0,0),size);
        list.PushTexture(ImGui::GetIO().Fonts->TexRef);
        if (tagScratch_) tagged.swap(*tagScratch_);
    }
    ~Builder() {
        if (!tagScratch_ || tagged.capacity()>kRetainedTags) return;
        tagged.clear();
        tagged.swap(*tagScratch_);
    }
    Builder(const Builder&)=delete;
    Builder& operator=(const Builder&)=delete;

    void Tag(Anchor a, int end=-1) {
        if (end<0) end=list.VtxBuffer.Size;
        const float x=float(a.x-mesh.eye[0]), y=float(a.y-mesh.eye[1]), z=float(a.z-mesh.eye[2]);
        while (int(tagged.size())<end) {
            const auto& v=list.VtxBuffer[int(tagged.size())];
            tagged.push_back({{x,y,z},v.col,{(v.pos.x-a.pixel.x)*sx,(v.pos.y-a.pixel.y)*sy},{v.uv.x,v.uv.y}});
        }
    }
    // Anti-aliased AddLine emits the same number of vertices at each endpoint.
    void Line(Anchor a,Anchor b) {
        Tag(a,(int(tagged.size())+list.VtxBuffer.Size)/2);
        Tag(b);
    }
    template<class T> void Quad(const T& a,const T& b,const T& c,const T& d,
                                ImVec2 pa,ImVec2 pb,ImVec2 pc,ImVec2 pd,ImU32 color) {
        const auto flags=list.Flags;
        list.Flags &= ~ImDrawListFlags_AntiAliasedFill;
        list.AddQuadFilled(pa,pb,pc,pd,color);
        list.Flags=flags;
        if (int(tagged.size())==list.VtxBuffer.Size) return;
        Tag({a.x,a.y,a.z,pa},list.VtxBuffer.Size-3);
        Tag({b.x,b.y,b.z,pb},list.VtxBuffer.Size-2);
        Tag({c.x,c.y,c.z,pc},list.VtxBuffer.Size-1);
        Tag({d.x,d.y,d.z,pd});
    }
    bool Finish() {
        if (list._Splitter._Count>1) list.ChannelsMerge();
        list.PopTexture();
        list.PopClipRect();
        if (!list.IdxBuffer.Size) { Publish(); return true; }
        if (texture!=ImGui::GetIO().Fonts->TexData) return false; // atlas grew while text was laid out
        if (tagged.size()!=size_t(list.VtxBuffer.Size) || !(mesh.atlas=FontPixels(texture))) return false;
        mesh.vertices.reserve(list.IdxBuffer.Size);
        for (const auto& cmd:list.CmdBuffer) for (unsigned i=0;i<cmd.ElemCount;++i) {
            const size_t index=cmd.VtxOffset+list.IdxBuffer[cmd.IdxOffset+i];
            if (index>=tagged.size()) return false;
            mesh.vertices.push_back(tagged[index]);
        }
        Publish(std::make_shared<Mesh>(std::move(mesh)));
        return true;
    }

private:
    std::vector<Vertex>* tagScratch_;
};
} // namespace worlddepth
