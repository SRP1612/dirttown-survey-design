// Software renderer for Dear ImGui draw lists. No GPU, window or driver, so the same input always gives the same
// pixels on one build. It follows the ImGui DirectX backends where the picture depends on it: integer scissor,
// top-left fill rule, bilinear texture filtering and straight alpha blending.
#pragma once
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace raster {

struct Image {
    int w = 0, h = 0;
    std::vector<float> rgb;                              // blended unrounded, quantized once in Bytes()
    Image(int w_, int h_, ImVec4 back) : w(w_), h(h_), rgb(size_t(w_) * h_ * 3) {
        for (size_t i = 0; i < rgb.size(); i += 3) { rgb[i] = back.x; rgb[i+1] = back.y; rgb[i+2] = back.z; }
    }
    std::vector<uint8_t> Bytes() const {
        std::vector<uint8_t> out(rgb.size());
        for (size_t i = 0; i < rgb.size(); i++) out[i] = uint8_t(std::clamp(rgb[i], 0.f, 1.f) * 255 + .5f);
        return out;
    }
};

struct Texel { float c[4]; };
inline Texel Fetch(ImTextureData& t, int x, int y) {
    const auto* p = (const unsigned char*)t.GetPixelsAt(std::clamp(x, 0, t.Width - 1), std::clamp(y, 0, t.Height - 1));
    if (t.BytesPerPixel == 1) return {{1, 1, 1, p[0] / 255.f}};
    return {{p[0] / 255.f, p[1] / 255.f, p[2] / 255.f, p[3] / 255.f}};
}
inline Texel Sample(ImTextureData& t, double u, double v) {
    const double x = u * t.Width - .5, y = v * t.Height - .5;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const float fx = float(x - x0), fy = float(y - y0);
    const Texel a = Fetch(t, x0, y0), b = Fetch(t, x0+1, y0), c = Fetch(t, x0, y0+1), d = Fetch(t, x0+1, y0+1);
    Texel out;
    for (int i = 0; i < 4; i++)
        out.c[i] = (a.c[i]*(1-fx) + b.c[i]*fx)*(1-fy) + (c.c[i]*(1-fx) + d.c[i]*fx)*fy;
    return out;
}

inline void Triangle(Image& out, const ImVec4& clip, ImTextureData& tex, ImDrawVert v0, ImDrawVert v1, ImDrawVert v2) {
    ImDrawVert v[3] = {v0, v1, v2};
    double area = (double(v[1].pos.x) - v[0].pos.x) * (double(v[2].pos.y) - v[0].pos.y) -
                  (double(v[2].pos.x) - v[0].pos.x) * (double(v[1].pos.y) - v[0].pos.y);
    if (!area || !std::isfinite(area)) return;
    if (area < 0) { std::swap(v[1], v[2]); area = -area; }       // both windings are drawn, one fill rule below
    const auto [minX, maxX] = std::minmax({v[0].pos.x, v[1].pos.x, v[2].pos.x});
    const auto [minY, maxY] = std::minmax({v[0].pos.y, v[1].pos.y, v[2].pos.y});
    const int x0 = int(std::floor(std::max({0.f, std::trunc(clip.x), minX}))), y0 = int(std::floor(std::max({0.f, std::trunc(clip.y), minY})));
    const int x1 = int(std::ceil(std::min({float(out.w), std::trunc(clip.z), maxX}))), y1 = int(std::ceil(std::min({float(out.h), std::trunc(clip.w), maxY})));
    // A pixel centre exactly on an edge belongs to one of the two triangles that share it.
    bool owns[3];
    for (int i = 0; i < 3; i++) {
        const ImVec2 p = v[(i+1)%3].pos, q = v[(i+2)%3].pos;
        owns[i] = q.y < p.y || (q.y == p.y && q.x > p.x);
    }
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        const double px = x + .5, py = y + .5;
        double w[3]; bool in = true;
        for (int i = 0; i < 3 && in; i++) {
            const ImVec2 p = v[(i+1)%3].pos, q = v[(i+2)%3].pos;
            w[i] = (double(q.x) - p.x) * (py - p.y) - (double(q.y) - p.y) * (px - p.x);
            in = w[i] > 0 || (w[i] == 0 && owns[i]);
        }
        if (!in) continue;
        double u = 0, t = 0; float col[4] = {};
        for (int i = 0; i < 3; i++) {
            w[i] /= area;
            u += w[i] * v[i].uv.x; t += w[i] * v[i].uv.y;
            for (int c = 0; c < 4; c++) col[c] += float(w[i]) * ((v[i].col >> (8*c)) & 255) / 255.f;
        }
        const Texel s = Sample(tex, u, t);
        const float alpha = col[3] * s.c[3];
        float* d = &out.rgb[(size_t(y) * out.w + x) * 3];
        for (int c = 0; c < 3; c++) d[c] = d[c] * (1 - alpha) + col[c] * s.c[c] * alpha;
    }
}

// Empty on success. Anything this renderer cannot draw is an error, never a silent gap in the picture.
inline std::string Draw(Image& out, const ImDrawData& data) {
    for (const ImDrawList* dl : data.CmdLists) for (const ImDrawCmd& cmd : dl->CmdBuffer) {
        if (cmd.UserCallback) {
            if (cmd.UserCallback == ImDrawCallback_ResetRenderState) continue;
            return "a draw callback needs a GPU renderer";
        }
        ImTextureData* tex = cmd.TexRef._TexData;
        if (!cmd.ElemCount) continue;
        if (!tex || !tex->Pixels) return "a draw command uses a texture with no pixels in memory";
        for (unsigned e = 0; e + 2 < cmd.ElemCount; e += 3) {
            auto at = [&](unsigned n) { return dl->VtxBuffer[int(cmd.VtxOffset + dl->IdxBuffer[int(cmd.IdxOffset + e + n)])]; };
            Triangle(out, cmd.ClipRect, *tex, at(0), at(1), at(2));
        }
    }
    return {};
}

inline bool SavePpm(const std::string& path, const Image& image) {
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") || !f) return false;
    const auto bytes = image.Bytes();
    fprintf(f, "P6\n%d %d\n255\n", image.w, image.h);
    const bool ok = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return fclose(f) == 0 && ok;
}

} // namespace raster
