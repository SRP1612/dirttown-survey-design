#undef NDEBUG
#include "../src/ground_photo.h"
#include <cassert>
#include <cstdio>
#include <string>
using namespace ground_photo;

struct Site {
    int w = 40, h = 30, rows = 0, maxStride = 0;
    std::vector<Cell> c;
    bool ok = true;
    Site(int w_, int h_) : w(w_), h(h_), c(size_t(w_) * h_, Cell{10, 1, 1}) {}
    Source Src() {
        return {w, h, -10, 20, .25,
            [](Material* m) {
                strcpy_s(m[0].name, "gravel"); m[0].rgb[0] = m[0].rgb[1] = m[0].rgb[2] = .56f;
                strcpy_s(m[1].name, "dirt"); m[1].rgb[0] = .59f; m[1].rgb[1] = .38f; m[1].rgb[2] = .28f;
                return 2;
            },
            [this](int row, int stride, int count, Cell* out) {
                assert(row >= 0 && row < h && (count - 1) * stride < w);
                rows++; maxStride = std::max(maxStride, stride);
                if (!ok) return false;
                for (int i = 0; i < count; i++) out[i] = c[size_t(row) * w + i * stride];
                return true;
            }};
    }
};
static int R(uint32_t v) { return v & 255; }
static int G(uint32_t v) { return v >> 8 & 255; }
static int B(uint32_t v) { return v >> 16 & 255; }

int main() {
    {   // a gravel road through grass: grey against green, bare soil brown, unknown and missing ground still painted
        Site s(40, 30);
        for (int x = 0; x < 40; x++) s.c[15 * 40 + x] = {10, 0, 1};
        s.c[0] = {10, 1, 0}; s.c[1] = {10, kBare, 0}; s.c[2] = {NAN, 1, 0}; s.c[3] = {10, 9, 7};
        Picture p; const Source src = s.Src();
        assert(!p.Step(src, 29) && !p.whole);
        assert(p.Step(src, 1) && p.whole && p.dirty0 == 0 && p.dirty1 == 30);
        const uint32_t road = p.rgba[15 * 40 + 20], grass = p.rgba[10 * 40 + 20], bare = p.rgba[0];
        assert(R(road) == G(road) && std::abs(R(road) - B(road)) <= 1);
        assert(G(grass) > R(grass) + 15 && G(grass) > B(grass) + 30);
        assert(R(bare) > G(bare) + 30);
        assert(p.rgba[1] >> 24 == 255 && p.rgba[2] == 0 && p.rgba[3] >> 24 == 255);
        assert(p.x0 == -10 && p.z0 == 20 && p.x1 == 0 && p.z1 == 27.5);
        // nothing dug: a whole pass reports no change. Digging reports only its rows (and the shading of the next)
        assert(!p.Step(src, 30));
        s.c[20 * 40 + 5] = {9.5f, 0, 0};
        assert(p.Step(src, 30) && p.dirty0 == 20 && p.dirty1 == 22);
        // a failed read leaves the picture alone and carries on later
        const auto before = p.rgba; s.ok = false;
        assert(!p.Step(src, 30) && p.whole && p.rgba == before);
        s.ok = true; assert(!p.Step(src, 30));
    }
    {   // light from the north-west: a bank facing it is brighter than one facing away
        Site s(40, 30);
        for (int z = 0; z < 30; z++) for (int x = 0; x < 40; x++) s.c[z * 40 + x] = {10 + .1f * std::min(x, 39 - x), 0, 0};
        Picture p; p.Step(s.Src(), 30);
        assert(R(p.rgba[10 * 40 + 10]) > R(p.rgba[10 * 40 + 30]) + 20);
    }
    {   // a huge site is thinned to fit, inside its bounds. A new site starts over.
        Site s(5000, 100); Picture p; const Source src = s.Src();
        while (!p.Step(src, 16)) {}
        assert(p.stride == 3 && s.maxStride == 3 && p.w == 1666 && p.h == 33 && p.w <= kMaxSide);
        Site t(40, 30); assert(!p.Step(t.Src(), 5) && !p.whole && p.w == 40);
        assert(!Picture().Step(Source{}, 5));
    }
    puts("ground_photo_test: ok");
}
