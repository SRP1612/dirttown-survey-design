#pragma once
// ground_photo.h - the map's Satellite layer: the game's terrain cells painted from above in their own material
// colours, so gravel, sand, pavement and bare ground stand apart from grass. No ImGui and nothing of the game here.
// Row 0 is north (lowest z), so the picture lies on the map as it is.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

namespace ground_photo {

inline constexpr int kMaterials = 32, kBare = 255, kMaxSide = 2048;
struct Cell { float y = NAN; uint8_t material = kBare, grass = 0; };
struct Material { char name[24]{}; float rgb[3]{}; };

struct Source {
    int w = 0, h = 0;                                    // cells
    double x0 = 0, z0 = 0, cell = 0;
    std::function<int(Material*)> materials;             // up to kMaterials, returns how many
    std::function<bool(int row, int stride, int count, Cell* out)> row;   // every stride-th cell of a row
    explicit operator bool() const { return w > 0 && h > 0 && cell > 0 && materials && row; }
};

// Grass hides the soil it grows on. On gravel, sand or pavement the surface matters more than a few blades.
inline bool GrowsGrass(const char* name) {
    for (const char* soil : {"dirt", "topsoil", "duff", "clay", "moraine"}) if (!strcmp(name, soil)) return true;
    return false;
}

struct Picture {
    int w = 0, h = 0, stride = 1;
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    std::vector<uint32_t> rgba;                          // R in the low byte
    bool whole = false;                                  // every row read at least once
    int dirty0 = 0, dirty1 = 0;                          // rows changed in the finished pass [dirty0, dirty1)

    void Clear() { *this = {}; }

    // Reads a few more rows, then starts over to pick up digging. True when a pass ends with something new to show.
    bool Step(const Source& s, int rows) {
        if (!s) return false;
        const int step = std::max(1, (std::max(s.w, s.h) + kMaxSide - 1) / kMaxSide);
        const int nw = s.w / step, nh = s.h / step;
        if (nw < 2 || nh < 2) return false;
        if (nw != w || nh != h || step != stride || s.x0 != x0 || s.z0 != z0 || s.cell != cell_) {
            Clear();
            w = nw; h = nh; stride = step; x0 = s.x0; z0 = s.z0; cell_ = s.cell;
            x1 = x0 + double(w) * stride * s.cell; z1 = z0 + double(h) * stride * s.cell;
            rgba.assign(size_t(w) * h, 0); line_.resize(w); above_.assign(w, NAN);
        }
        for (; rows > 0; rows--) {
            if (!next_) {
                Material m[kMaterials];
                const int n = std::clamp(s.materials(m), 0, kMaterials);
                if (!n) return false;
                for (int i = 0; i < kMaterials; i++) {
                    const float none[3] = {.5f, .48f, .45f};
                    memcpy(rgb_[i], i < n ? m[i].rgb : none, sizeof none);
                    soil_[i] = i < n && GrowsGrass(m[i].name);
                }
                lo_ = h; hi_ = 0;
            }
            if (!s.row(next_ * stride, stride, w, line_.data())) return false;   // tried again next frame
            Paint(next_);
            if (++next_ < h) continue;
            next_ = 0;
            const bool first = !whole;
            whole = true;
            dirty0 = first ? 0 : lo_; dirty1 = first ? h : hi_;
            return dirty1 > dirty0;
        }
        return false;
    }

private:
    double cell_ = 0;
    int next_ = 0, lo_ = 0, hi_ = 0;
    std::vector<Cell> line_;
    std::vector<float> above_;                           // heights of the row before
    float rgb_[kMaterials][3]{};
    bool soil_[kMaterials]{};

    void Paint(int row) {
        const float run = float(cell_ * stride);
        uint32_t* out = rgba.data() + size_t(row) * w;
        bool changed = false;
        for (int x = 0; x < w; x++) {
            const Cell& c = line_[x];
            uint32_t v = 0;                              // off the site: clear
            if (std::isfinite(c.y)) {
                const float bare[3] = {.5f, .48f, .45f}, grass[3] = {.34f, .50f, .24f};
                const bool known = c.material < kMaterials, green = known && c.grass && soil_[c.material];
                const float* base = known ? rgb_[c.material] : bare;
                // Light from the north-west, as on a printed map: ground rising to the south or east is lit.
                const float west = x ? line_[x - 1].y : NAN, north = above_[x];
                const float gx = std::isfinite(west) ? (c.y - west) / run : 0, gz = row && std::isfinite(north) ? (c.y - north) / run : 0;
                const float light = std::clamp(1 + (gx + gz) * .3f, .65f, 1.3f);
                uint32_t q[3];
                for (int i = 0; i < 3; i++)
                    q[i] = uint32_t(std::clamp((green ? base[i] * .25f + grass[i] * .75f : base[i]) * light, 0.f, 1.f) * 255 + .5f);
                v = q[0] | q[1] << 8 | q[2] << 16 | 0xFF000000u;
            }
            if (out[x] != v) { out[x] = v; changed = true; }
        }
        for (int x = 0; x < w; x++) above_[x] = line_[x].y;
        if (changed) { lo_ = std::min(lo_, row); hi_ = std::max(hi_, row + 1); }
    }
};

}  // namespace ground_photo
