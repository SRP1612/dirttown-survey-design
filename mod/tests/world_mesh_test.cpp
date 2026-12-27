#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WORLD_DEPTH_TEST
#include "../src/world_mesh.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    ImGuiContext* ctx = ImGui::CreateContext();
    ImGui::SetCurrentContext(ctx);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1920, 1080);
    io.DeltaTime = 1.0f / 60.f;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    ImGui::NewFrame();

    // Ensure font atlas pixels exist for FontPixels()
    ImTextureData* tex = io.Fonts->TexData;
    assert(tex && tex->Pixels && tex->Width > 0 && tex->Height > 0);
    tex->Status = ImTextureStatus_OK;

    const double eye[3] = {100.0, 20.0, -50.0};
    const uintptr_t state = 0x12345678u;
    std::vector<worlddepth::Vertex> tagScratch;

    {
        worlddepth::Builder b(eye, state, io.DisplaySize, &tagScratch);
        ImDrawList* dl = &b.list;
        dl->ChannelsSplit(2);
        dl->ChannelsSetCurrent(0);

        // Channel 0: line + quad + circle
        const ImVec2 p0(400.f, 500.f), p1(800.f, 520.f);
        dl->AddLine(p0, p1, IM_COL32(255, 215, 30, 235), 2.5f);
        b.Line({105.0, 23.0, -60.0, p0}, {115.0, 23.0, -65.0, p1});

        struct Pt { double x, y, z; };
        b.Quad(Pt{105, 23, -60}, Pt{108, 23, -60}, Pt{108, 23, -65}, Pt{105, 23, -65},
               ImVec2(400, 500), ImVec2(450, 500), ImVec2(450, 550), ImVec2(400, 550),
               IM_COL32(90, 220, 100, 55));

        const ImVec2 ringPx(600.f, 510.f);
        dl->AddCircle(ringPx, 6.f, IM_COL32(0, 0, 0, 170), 16, 3.5f);
        dl->AddCircleFilled(ringPx, 5.f, IM_COL32(255, 215, 30, 235), 16);
        b.Tag({110.0, 23.0, -62.5, ringPx});

        // Channel 1: label rect + text (simulating LabelAt)
        dl->ChannelsSetCurrent(1);
        const ImVec2 lblAnchor(600.f, 490.f);
        dl->AddRectFilled(ImVec2(580, 480), ImVec2(620, 498), IM_COL32(0, 0, 0, 150), 3.f);
        dl->AddText(ImVec2(583, 481), IM_COL32(255, 255, 255, 255), "R1  23.00");
        dl->ChannelsSetCurrent(0);
        b.Tag({110.0, 23.4, -62.5, lblAnchor});

        dl->ChannelsMerge();
        assert(b.Finish());
    }

    auto mesh = worlddepth::published.load();
    assert(mesh != nullptr);
    assert(mesh->state == state);
    assert(mesh->atlas != nullptr && mesh->atlas->w == unsigned(tex->Width) && mesh->atlas->h == unsigned(tex->Height));
    assert(!mesh->vertices.empty() && (mesh->vertices.size() % 3) == 0);

    // The line comes first: three quads across its width. Dear ImGui picks the vertex order, so check that each one
    // is anchored to the end it was drawn at. Relative to the eye the ends are (5, 3, -10) and (15, 3, -15).
    // The wrong end would put the pixel offset hundreds of pixels away.
    int ends[2] = {};
    assert(mesh->vertices.size() > 18);
    for (int i = 0; i < 18; i++) {
        const auto& v = mesh->vertices[i];
        const bool atEnd = v.xyz[0] > 10.f;
        assert(std::fabs(v.xyz[0] - (atEnd ? 15.f : 5.f)) < 1e-4f);
        assert(std::fabs(v.xyz[1] - 3.f) < 1e-4f);
        assert(std::fabs(v.xyz[2] - (atEnd ? -15.f : -10.f)) < 1e-4f);
        assert(std::fabs(v.offset[0]) * 1920 / 2 < 10.f && std::fabs(v.offset[1]) * 1080 / 2 < 10.f);
        ends[atEnd]++;
    }
    assert(ends[0] == 9 && ends[1] == 9);

    // Check last vertices belong to channel 1 label (y = 23.4 - 20 = 3.4)
    const auto& lastVtx = mesh->vertices.back();
    assert(std::fabs(lastVtx.xyz[1] - 3.4f) < 1e-4f);

    // Draw the same line with retained and fresh scratch. The mesh data is
    // identical while the retained tag storage has zero growth allocations.
    assert(tagScratch.empty() && tagScratch.capacity() >= 18);
    const size_t warmCapacity = tagScratch.capacity();
    auto lineFrame = [&](std::vector<worlddepth::Vertex>* scratch, bool staleAtlas) {
        worlddepth::Builder b(eye, state, io.DisplaySize, scratch);
        const ImVec2 p0(400.f, 500.f), p1(800.f, 520.f);
        b.list.AddLine(p0, p1, IM_COL32(255, 215, 30, 235), 2.5f);
        b.Line({105.0, 23.0, -60.0, p0}, {115.0, 23.0, -65.0, p1});
        if (staleAtlas) b.texture = nullptr;
        const bool finished = b.Finish();
        assert(finished != staleAtlas);
        return b.tagged.capacity();
    };
    const auto firstFrameVertices = mesh->vertices;
    // AddText above can dirty the atlas by requesting new glyphs. Without a
    // renderer, explicitly acknowledge that upload before checking cache reuse.
    assert(tex == io.Fonts->TexData);
    tex->Status = ImTextureStatus_OK;
    assert(lineFrame(nullptr, false) > 0);
    const auto fresh = worlddepth::published.load();
    assert(lineFrame(&tagScratch, false) == warmCapacity);
    const auto reused = worlddepth::published.load();
    auto same = [](const auto& a, const auto& b) {
        return a.size() == b.size() && memcmp(a.data(), b.data(), a.size() * sizeof(worlddepth::Vertex)) == 0;
    };
    assert(fresh != reused);
    assert(fresh->atlas == reused->atlas);
    assert(same(fresh->vertices, reused->vertices));
    assert(same(mesh->vertices, firstFrameVertices));
    assert(lineFrame(&tagScratch, true) == warmCapacity);
    assert(worlddepth::published.load() == reused && tagScratch.empty());
    puts("PASS retained tags: zero growth on repeat geometry, identical mesh, immutable old frame and atlas fallback");

    // Empty frame unpublishes cleanly, and an oversized scratch allocation is released.
    {
        worlddepth::Builder empty(eye, state, io.DisplaySize, &tagScratch);
        empty.tagged.reserve(worlddepth::Builder::kRetainedTags + 1);
        assert(empty.Finish());
    }
    assert(worlddepth::published.load() == nullptr && tagScratch.capacity() == 0);

    ImGui::Render();
    ImGui::DestroyContext(ctx);
    puts("PASS world mesh builder tessellation, channel ordering, anchors and empty reset");
    return 0;
}
