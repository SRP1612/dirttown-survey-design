#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>
namespace map_perf {
enum class Detail { Low = 0, Normal = 1, High = 2 };
inline double CellScale(Detail d) { return d == Detail::Low ? 2.0 : d == Detail::High ? 0.5 : 1.0; }
inline int Budget(int base, Detail d) { return std::max(1, int(base / CellScale(d))); }
inline size_t Cap(size_t base, Detail d) { return std::max<size_t>(1, size_t(base / CellScale(d))); }
inline float Opacity(float value, bool fade = false) { return std::clamp(value, 0.0f, 1.0f) * (fade ? 0.5f : 1.0f); }
// the OPACITY buttons' steps: 100, 75, 50, 25 % and round (never 0: a layer you cannot see is still clickable)
inline float NextOpacity(float v) { return v > 0.875f ? 0.75f : v > 0.625f ? 0.5f : v > 0.375f ? 0.25f : 1.0f; }
inline float PrevOpacity(float v) { return v > 0.875f ? 0.25f : v > 0.625f ? 1.0f : v > 0.375f ? 0.75f : 0.5f; }
inline bool NeedsDesign(bool proposed, bool tint, bool cf) { return proposed || tint || cf; }
inline bool Settling(bool input, int& frames) { if (input) frames = 3; else if (frames > 0) --frames; return frames > 0; }
struct Key {
    uint64_t surfaceSig = 0, designHash = 0, groundGen = 0, layers = 0;
    double cx = 0, cz = 0, ppm = 0, width = 0, height = 0;
    Detail detail = Detail::Normal;
    bool operator==(const Key& b) const { return surfaceSig == b.surfaceSig && designHash == b.designHash && groundGen == b.groundGen && layers == b.layers && cx == b.cx && cz == b.cz && ppm == b.ppm && width == b.width && height == b.height && detail == b.detail; }
    bool operator!=(const Key& b) const { return !(*this == b); }
};
}
