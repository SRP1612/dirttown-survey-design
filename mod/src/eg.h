// eg.h - original (existing) ground snapshot for survey_design: captures a regular height grid incrementally before or
// outside digging, grows it by merging new rectangles without overwriting earlier readings, interpolates heights
// bilinearly (compatible with vol::Ground and contour::Trace), and saves / loads compact checksummed DTEG files.
//
// Coordinates match the game and volumes.h / contours.h: x east, z south, y up, in metres.
// Grid samples sit on (x0 + i * cell, z0 + j * cell) for 0 <= i < nx, 0 <= j < nz (z-major: y[j * nx + i]).
#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace eg {

// ground height at (x, z); false (or a non-finite height) = no reading there
using Ground = std::function<bool(float x, float z, float* y)>;

// Hard dimension limit: at most 4000 x 4000 bilinear cells (4001 x 4001 sample vertices, ~64 MB of float32).
inline constexpr int kMaxCells = 4000;
inline constexpr int kMaxDim = kMaxCells + 1;
inline constexpr uint32_t kFormatVersion = 1;

struct Rect {
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    bool valid = false;
    double Width() const noexcept { return valid ? x1 - x0 : 0; }
    double Depth() const noexcept { return valid ? z1 - z0 : 0; }
    double Area() const noexcept { return valid ? (x1 - x0) * (z1 - z0) : 0; }
};

struct Grid;
inline bool Save(const Grid& g, const std::string& path, std::string* error = nullptr,
                 const std::function<bool()>& current = {},
                 const std::function<bool(const std::string&)>& prepare = {}) noexcept;
inline bool Load(const std::string& path, Grid* out, std::string* error = nullptr) noexcept;

struct Grid {
    double x0 = 0, z0 = 0, cell = 0;
    int nx = 0, nz = 0;
    std::vector<float> y;   // NaN = no reading

    bool Empty() const noexcept { return nx == 0 && nz == 0 && y.empty(); }

    bool Valid() const noexcept {
        if (nx < 2 || nz < 2 || nx > kMaxDim || nz > kMaxDim) return false;
        if (!std::isfinite(x0) || !std::isfinite(z0) || !std::isfinite(cell) || !(cell > 0)) return false;
        return y.size() == size_t(nx) * size_t(nz);
    }

    void Clear() noexcept {
        x0 = 0; z0 = 0; cell = 0;
        nx = 0; nz = 0;
        y.clear();
    }

    // Bilinear interpolation at (x, z); false if outside the grid or any of the 4 surrounding corners is missing.
    bool Height(double x, double z, float* outY) const noexcept {
        if (!outY || !Valid() || !std::isfinite(x) || !std::isfinite(z)) return false;
        double u = (x - x0) / cell;
        double v = (z - z0) / cell;
        const double maxU = double(nx - 1), maxV = double(nz - 1);
        constexpr double kEps = 1e-11;
        if (u < -kEps || v < -kEps || u > maxU + kEps || v > maxV + kEps) return false;
        u = std::clamp(u, 0.0, maxU);
        v = std::clamp(v, 0.0, maxV);
        const int i = std::min(int(u), nx - 2);
        const int j = std::min(int(v), nz - 2);
        const double tx = u - double(i), tz = v - double(j);
        const size_t a = size_t(j) * size_t(nx) + size_t(i), b = a + size_t(nx);
        const float y00 = y[a], y10 = y[a + 1], y01 = y[b], y11 = y[b + 1];
        if (!std::isfinite(y00) || !std::isfinite(y10) || !std::isfinite(y01) || !std::isfinite(y11)) return false;
        const double top = double(y00) * (1.0 - tx) + double(y10) * tx;
        const double bot = double(y01) * (1.0 - tx) + double(y11) * tx;
        *outY = float(top * (1.0 - tz) + bot * tz);
        return std::isfinite(*outY);
    }

    // Allows passing a Grid (or std::cref(grid)) directly wherever a Ground callback is expected.
    bool operator()(float x, float z, float* outY) const noexcept { return Height(x, z, outY); }

    Rect Bounds() const noexcept {
        if (!Valid()) return {};
        return {x0, z0, x0 + double(nx - 1) * cell, z0 + double(nz - 1) * cell, true};
    }

    bool Bounds(double* outX0, double* outZ0, double* outX1, double* outZ1) const noexcept {
        const Rect r = Bounds();
        if (!r.valid) return false;
        if (outX0) *outX0 = r.x0;
        if (outZ0) *outZ0 = r.z0;
        if (outX1) *outX1 = r.x1;
        if (outZ1) *outZ1 = r.z1;
        return true;
    }

    // Fraction (0..1) of grid sample cells that hold a finite height reading.
    double Coverage() const noexcept {
        if (!Valid()) return 0.0;
        size_t ok = 0;
        for (float v : y) if (std::isfinite(v)) ok++;
        return double(ok) / double(y.size());
    }

    bool Save(const std::string& path, std::string* error = nullptr) const noexcept { return eg::Save(*this, path, error); }
    bool Load(const std::string& path, std::string* error = nullptr) noexcept { return eg::Load(path, this, error); }
};

inline bool Height(const Grid& g, double x, double z, float* outY) noexcept { return g.Height(x, z, outY); }
inline Rect Bounds(const Grid& g) noexcept { return g.Bounds(); }
inline double Coverage(const Grid& g) noexcept { return g.Coverage(); }

namespace detail {

inline constexpr float QuietNaN() noexcept { return std::numeric_limits<float>::quiet_NaN(); }

inline void SetErr(std::string* err, const char* msg) noexcept {
    if (!err) return;
    try { *err = msg ? msg : ""; } catch (...) {}
}

// IEEE 802.3 CRC-32 (same polynomial 0xEDB88320 as PNG / Ethernet / ZIP).
inline uint32_t Crc32Update(const uint8_t* data, size_t len, uint32_t crc = 0xFFFFFFFFu) noexcept {
    static const std::array<uint32_t, 256> kTable = []() noexcept {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t v = i;
            for (int k = 0; k < 8; k++) v = (v & 1u) ? (0xEDB88320u ^ (v >> 1)) : (v >> 1);
            t[i] = v;
        }
        return t;
    }();
    for (size_t i = 0; i < len; i++) crc = kTable[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    return crc;
}

inline void PutU32LE(uint8_t* p, uint32_t v) noexcept {
    p[0] = uint8_t(v); p[1] = uint8_t(v >> 8); p[2] = uint8_t(v >> 16); p[3] = uint8_t(v >> 24);
}
inline void PutU64LE(uint8_t* p, uint64_t v) noexcept {
    PutU32LE(p, uint32_t(v)); PutU32LE(p + 4, uint32_t(v >> 32));
}
inline uint32_t GetU32LE(const uint8_t* p) noexcept {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
inline uint64_t GetU64LE(const uint8_t* p) noexcept {
    return uint64_t(GetU32LE(p)) | (uint64_t(GetU32LE(p + 4)) << 32);
}

// Compute shifted origin avoiding cumulative rounding drift when origin lies on an integer multiple of `cell`.
inline double ShiftOrigin(double base0, long long deltaIdx, double cell) noexcept {
    const double q = base0 / cell;
    if (std::isfinite(q) && std::fabs(q) < 1e12) {
        const double rq = std::nearbyint(q);
        if (std::fabs(base0 - rq * cell) <= 1e-12 * cell) return (rq + double(deltaIdx)) * cell;
    }
    return base0 + double(deltaIdx) * cell;
}

#ifdef _WIN32
inline bool Utf8ToWide(const std::string& s, std::wstring* out) noexcept {
    if (s.empty() || s.size() > 32767 || s.find('\0') != std::string::npos) return false;
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    if (n <= 0) return false;
    try {
        out->assign(size_t(n), L'\0');
    } catch (...) {
        return false;
    }
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), out->data(), n) == n;
}

struct HandleGuard {
    HANDLE h = INVALID_HANDLE_VALUE;
    ~HandleGuard() noexcept { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    void Close() noexcept { if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); h = INVALID_HANDLE_VALUE; } }
};

inline bool WriteAllWin(HANDLE h, const uint8_t* p, size_t n) noexcept {
    while (n > 0) {
        const DWORD chunk = DWORD(std::min<size_t>(n, 1u << 20));
        DWORD wrote = 0;
        if (!WriteFile(h, p, chunk, &wrote, nullptr) || wrote != chunk) return false;
        p += wrote; n -= wrote;
    }
    return true;
}

inline bool ReadAllWin(HANDLE h, uint8_t* p, size_t n) noexcept {
    while (n > 0) {
        const DWORD chunk = DWORD(std::min<size_t>(n, 1u << 20));
        DWORD got = 0;
        if (!ReadFile(h, p, chunk, &got, nullptr) || got != chunk) return false;
        p += got; n -= got;
    }
    return true;
}
#endif

}  // namespace detail

// Merge `src` into `dst` (must share cell size and sample lattice). Keeps finite readings already in `dst` unless
// `overwrite` is true. Leaves `dst` untouched if limits or alignment checks fail.
inline bool Merge(Grid& dst, const Grid& src, bool overwrite = false, std::string* error = nullptr) noexcept {
    try {
        detail::SetErr(error, "");
        if (!src.Valid()) { detail::SetErr(error, "source grid is invalid"); return false; }
        if (dst.Empty()) { dst = src; return true; }
        if (!dst.Valid()) { detail::SetErr(error, "destination grid is invalid"); return false; }
        if (std::fabs(dst.cell - src.cell) > 1e-9 * dst.cell) {
            detail::SetErr(error, "cell size mismatch");
            return false;
        }
        const double c = dst.cell;
        const double fx = (src.x0 - dst.x0) / c, fz = (src.z0 - dst.z0) / c;
        if (!std::isfinite(fx) || !std::isfinite(fz) || std::fabs(fx) > 1e9 || std::fabs(fz) > 1e9) {
            detail::SetErr(error, "grid offset out of range");
            return false;
        }
        const long long ox = std::llround(fx), oz = std::llround(fz);
        if (std::fabs(fx - double(ox)) > 1e-4 || std::fabs(fz - double(oz)) > 1e-4) {
            detail::SetErr(error, "grid origins are not aligned to the same lattice");
            return false;
        }
        const long long ui0 = std::min(0LL, ox), ui1 = std::max<long long>(dst.nx - 1, ox + src.nx - 1);
        const long long uj0 = std::min(0LL, oz), uj1 = std::max<long long>(dst.nz - 1, oz + src.nz - 1);
        const long long newNx = ui1 - ui0 + 1, newNz = uj1 - uj0 + 1;
        if (newNx < 2 || newNz < 2 || newNx > kMaxDim || newNz > kMaxDim) {
            detail::SetErr(error, "merged grid exceeds maximum size");
            return false;
        }
        Grid out;
        out.x0 = detail::ShiftOrigin(dst.x0, ui0, c);
        out.z0 = detail::ShiftOrigin(dst.z0, uj0, c);
        out.cell = c;
        out.nx = int(newNx);
        out.nz = int(newNz);
        out.y.assign(size_t(out.nx) * size_t(out.nz), detail::QuietNaN());

        const int dx0 = int(-ui0), dz0 = int(-uj0);
        for (int j = 0; j < dst.nz; j++) {
            const float* srow = dst.y.data() + size_t(j) * size_t(dst.nx);
            float* drow = out.y.data() + size_t(dz0 + j) * size_t(out.nx) + dx0;
            std::copy(srow, srow + dst.nx, drow);
        }
        const int sx0 = int(ox - ui0), sz0 = int(oz - uj0);
        for (int j = 0; j < src.nz; j++) {
            const float* srow = src.y.data() + size_t(j) * size_t(src.nx);
            float* drow = out.y.data() + size_t(sz0 + j) * size_t(out.nx) + sx0;
            for (int i = 0; i < src.nx; i++) {
                const float sv = srow[i];
                if (overwrite) drow[i] = std::isfinite(sv) ? sv : detail::QuietNaN();
                else if (!std::isfinite(drow[i]) && std::isfinite(sv)) drow[i] = sv;
            }
        }
        dst = std::move(out);
        return true;
    } catch (...) {
        detail::SetErr(error, "out of memory");
        return false;
    }
}

// Incremental original-ground capture job, modelled on vol::Job.
//
// Start(x0, z0, x1, z1, cell, overwrite) snaps the requested rectangle outward to integer multiples of `cell` (or to
// the existing grid's lattice when growing). When the job already holds a snapshot (or is given `target`), the new
// rectangle is merged into it, preserving finite readings already captured unless `overwrite` is true.
// A failed Start or a Cancel() leaves any previously completed snapshot untouched.
class Job {
public:
    Job() noexcept = default;
    explicit Job(const Grid& initial) noexcept { Set(initial); }

    bool Set(const Grid& g) noexcept {
        try {
            Cancel();
            if (!g.Empty() && !g.Valid()) { error_ = "invalid initial grid"; return false; }
            grid_ = g;
            target_ = nullptr;
            error_.clear();
            return true;
        } catch (...) {
            error_ = "out of memory";
            return false;
        }
    }

    // Start capturing [x0..x1] x [z0..z1] into the job's own snapshot (growing it if non-empty).
    bool Start(double x0, double z0, double x1, double z1, double cell, bool overwrite = false) noexcept {
        target_ = nullptr;
        return StartImpl(grid_, x0, z0, x1, z1, cell, overwrite);
    }

    // Start capturing [x0..x1] x [z0..z1] to grow an external `target` grid (committed when Done()).
    // If `cell <= 0` and `target` is already non-empty, `target.cell` is reused.
    bool Start(Grid& target, double x0, double z0, double x1, double z1, double cell = 0, bool overwrite = false) noexcept {
        const double useCell = (cell == 0 && !target.Empty()) ? target.cell : cell;
        target_ = &target;
        if (!StartImpl(target, x0, z0, x1, z1, useCell, overwrite)) {
            target_ = nullptr;
            return false;
        }
        return true;
    }

    // Reads at most `maxSamples` ground points and, if `maxMs > 0`, stops after about that many milliseconds.
    // Returns progress 0..1.
    float Step(const Ground& ground, size_t maxSamples = 1024, double maxMs = 0) noexcept {
        try {
            if (!running_) return Progress();
            using Clock = std::chrono::steady_clock;
            const Clock::time_point t0 = Clock::now();
            if (maxSamples < 1) maxSamples = 1;
            const size_t maxVisit = maxSamples < SIZE_MAX / 16 ? maxSamples * 8 + 64 : SIZE_MAX;
            size_t used = 0, seen = 0;

            while (cursor_ < subTotal_) {
                if (used >= maxSamples || seen >= maxVisit) break;
                if (maxMs > 0 && seen && !(seen & 63) &&
                    std::chrono::duration<double, std::milli>(Clock::now() - t0).count() >= maxMs) break;

                const int dx = int(cursor_ % size_t(subW_));
                const int dz = int(cursor_ / size_t(subW_));
                const int wi = subX0_ + dx;
                const int wj = subZ0_ + dz;
                float& dst = work_.y[size_t(wj) * size_t(work_.nx) + size_t(wi)];
                seen++;
                cursor_++;

                if (!overwrite_ && std::isfinite(dst)) continue;

                const double wx = work_.x0 + double(wi) * work_.cell;
                const double wz = work_.z0 + double(wj) * work_.cell;
                float h = 0;
                used++;
                if (ground && ground(float(wx), float(wz), &h) && std::isfinite(h)) dst = h;
                else dst = detail::QuietNaN();
            }

            samples_ += used;
            if (cursor_ >= subTotal_) Finish();
            return Progress();
        } catch (...) {
            Cancel();
            error_ = "exception in ground callback";
            return 0.0f;
        }
    }

    bool Running() const noexcept { return running_; }
    bool Done() const noexcept { return done_; }

    float Progress() const noexcept {
        if (done_) return 1.0f;
        if (!running_ || subTotal_ == 0) return 0.0f;
        return float(double(cursor_) / double(subTotal_));
    }

    // While running, returns the in-progress working grid; once Done() (or after Cancel()), returns the committed grid.
    const Grid& Result() const noexcept {
        if (running_) return work_;
        if (target_) return *target_;
        return grid_;
    }
    const Grid& Snapshot() const noexcept { return Result(); }

    Grid Take() noexcept {
        Cancel();
        target_ = nullptr;
        return std::move(grid_);
    }

    size_t Samples() const noexcept { return samples_; }
    const std::string& Error() const noexcept { return error_; }

    // Stops any running capture without discarding the previously committed snapshot.
    void Cancel() noexcept {
        work_.Clear();
        subX0_ = subZ0_ = subW_ = subH_ = 0;
        subTotal_ = cursor_ = 0;
        running_ = false;
        done_ = false;
        overwrite_ = false;
    }

    // Resets both the capture state and the stored snapshot.
    void Clear() noexcept {
        Cancel();
        grid_.Clear();
        target_ = nullptr;
        samples_ = 0;
        error_.clear();
    }

private:
    bool Fail(const char* why) noexcept {
        Cancel();
        try { error_ = why ? why : ""; } catch (...) {}
        return false;
    }

    void Finish() noexcept {
        running_ = false;
        done_ = true;
        if (target_) {
            *target_ = std::move(work_);
        } else {
            grid_ = std::move(work_);
        }
        work_.Clear();
    }

    bool StartImpl(const Grid& base, double x0, double z0, double x1, double z1, double cell, bool overwrite) noexcept {
        try {
            Cancel();
            samples_ = 0;
            error_.clear();

            if (!std::isfinite(x0) || !std::isfinite(z0) || !std::isfinite(x1) || !std::isfinite(z1))
                return Fail("non-finite capture bounds");
            if (!std::isfinite(cell) || !(cell > 0))
                return Fail("invalid cell size");
            if (x0 > x1) std::swap(x0, x1);
            if (z0 > z1) std::swap(z0, z1);

            const double spanX = (x1 - x0) / cell, spanZ = (z1 - z0) / cell;
            if (!std::isfinite(spanX) || !std::isfinite(spanZ) || spanX > kMaxCells + 1 || spanZ > kMaxCells + 1)
                return Fail("grid exceeds maximum size");

            constexpr double kSnapEps = 1e-11;

            if (base.Empty()) {
                const double ux0 = x0 / cell, uz0 = z0 / cell, ux1 = x1 / cell, uz1 = z1 / cell;
                if (!std::isfinite(ux0) || !std::isfinite(uz0) || !std::isfinite(ux1) || !std::isfinite(uz1) ||
                    std::fabs(ux0) > 1e12 || std::fabs(uz0) > 1e12 || std::fabs(ux1) > 1e12 || std::fabs(uz1) > 1e12)
                    return Fail("coordinates out of range for cell size");

                const long long i0 = (long long)std::floor(ux0 + kSnapEps);
                const long long i1 = std::max(i0 + 1, (long long)std::ceil(ux1 - kSnapEps));
                const long long j0 = (long long)std::floor(uz0 + kSnapEps);
                const long long j1 = std::max(j0 + 1, (long long)std::ceil(uz1 - kSnapEps));
                const long long nx = i1 - i0 + 1, nz = j1 - j0 + 1;
                if (nx < 2 || nz < 2 || nx > kMaxDim || nz > kMaxDim)
                    return Fail("grid exceeds maximum size");

                work_.x0 = double(i0) * cell;
                work_.z0 = double(j0) * cell;
                work_.cell = cell;
                work_.nx = int(nx);
                work_.nz = int(nz);
                work_.y.assign(size_t(nx) * size_t(nz), detail::QuietNaN());

                subX0_ = 0; subZ0_ = 0;
                subW_ = int(nx); subH_ = int(nz);
            } else {
                if (!base.Valid()) return Fail("existing grid is invalid");
                if (std::fabs(cell - base.cell) > 1e-9 * base.cell)
                    return Fail("cell size does not match existing grid");
                const double c = base.cell;

                const double rx0 = (x0 - base.x0) / c, rz0 = (z0 - base.z0) / c;
                const double rx1 = (x1 - base.x0) / c, rz1 = (z1 - base.z0) / c;
                if (!std::isfinite(rx0) || !std::isfinite(rz0) || !std::isfinite(rx1) || !std::isfinite(rz1) ||
                    std::fabs(rx0) > 1e12 || std::fabs(rz0) > 1e12 || std::fabs(rx1) > 1e12 || std::fabs(rz1) > 1e12)
                    return Fail("coordinates out of range for existing grid");

                const long long ri0 = (long long)std::floor(rx0 + kSnapEps);
                const long long ri1 = std::max(ri0 + 1, (long long)std::ceil(rx1 - kSnapEps));
                const long long rj0 = (long long)std::floor(rz0 + kSnapEps);
                const long long rj1 = std::max(rj0 + 1, (long long)std::ceil(rz1 - kSnapEps));

                const long long ui0 = std::min(0LL, ri0), ui1 = std::max<long long>(base.nx - 1, ri1);
                const long long uj0 = std::min(0LL, rj0), uj1 = std::max<long long>(base.nz - 1, rj1);
                const long long nx = ui1 - ui0 + 1, nz = uj1 - uj0 + 1;
                if (nx < 2 || nz < 2 || nx > kMaxDim || nz > kMaxDim)
                    return Fail("merged grid exceeds maximum size");

                work_.x0 = detail::ShiftOrigin(base.x0, ui0, c);
                work_.z0 = detail::ShiftOrigin(base.z0, uj0, c);
                work_.cell = c;
                work_.nx = int(nx);
                work_.nz = int(nz);
                work_.y.assign(size_t(nx) * size_t(nz), detail::QuietNaN());

                const int ox = int(-ui0), oz = int(-uj0);
                for (int j = 0; j < base.nz; j++) {
                    const float* srow = base.y.data() + size_t(j) * size_t(base.nx);
                    float* drow = work_.y.data() + size_t(oz + j) * size_t(work_.nx) + ox;
                    std::copy(srow, srow + base.nx, drow);
                }

                subX0_ = int(ri0 - ui0);
                subZ0_ = int(rj0 - uj0);
                subW_ = int(ri1 - ri0 + 1);
                subH_ = int(rj1 - rj0 + 1);
            }

            overwrite_ = overwrite;
            subTotal_ = size_t(subW_) * size_t(subH_);
            cursor_ = 0;

            // Check whether at least one sample in the sub-rectangle actually needs a reading.
            bool anyNeed = overwrite_;
            if (!anyNeed) {
                for (int dz = 0; dz < subH_ && !anyNeed; dz++) {
                    const float* row = work_.y.data() + size_t(subZ0_ + dz) * size_t(work_.nx) + subX0_;
                    for (int dx = 0; dx < subW_; dx++) {
                        if (!std::isfinite(row[dx])) { anyNeed = true; break; }
                    }
                }
            }
            if (!anyNeed) {
                cursor_ = subTotal_;
                Finish();
            } else {
                running_ = true;
                done_ = false;
            }
            return true;
        } catch (...) {
            return Fail("out of memory");
        }
    }

    Grid grid_;
    Grid work_;
    Grid* target_ = nullptr;
    int subX0_ = 0, subZ0_ = 0, subW_ = 0, subH_ = 0;
    size_t subTotal_ = 0, cursor_ = 0, samples_ = 0;
    bool running_ = false, done_ = false, overwrite_ = false;
    std::string error_;
};

// Binary DTEG layout (all little-endian):
//   [0..3]    magic "DTEG"
//   [4..7]    uint32 version (= 1)
//   [8..15]   float64 cell
//   [16..23]  float64 x0
//   [24..31]  float64 z0
//   [32..35]  int32 nx
//   [36..39]  int32 nz
//   [40..40 + 4*nx*nz - 1]  float32 heights (z-major, quiet NaN = no reading)
//   [last 4]  uint32 CRC-32 of bytes [0 .. 40 + 4*nx*nz - 1]
inline bool Save(const Grid& g, const std::string& path, std::string* error,
                 const std::function<bool()>& current,
                 const std::function<bool(const std::string&)>& prepare) noexcept {
    auto staged = [&](const std::string& tmp) noexcept {
        try { return !prepare || prepare(tmp); } catch (...) { return false; }
    };
    auto owned = [&]() noexcept {
        try { return !current || current(); } catch (...) { return false; }
    };
    if (!owned()) { detail::SetErr(error, "snapshot owner changed"); return false; }
    static_assert(sizeof(float) == 4 && sizeof(double) == 8, "IEEE-754 float32/float64 required");
    try {
        detail::SetErr(error, "");
        if (!g.Valid()) { detail::SetErr(error, "cannot save an invalid or empty grid"); return false; }
        if (path.empty() || path.find('\0') != std::string::npos) { detail::SetErr(error, "invalid file path"); return false; }

        uint8_t hdr[40];
        std::memcpy(hdr, "DTEG", 4);
        detail::PutU32LE(hdr + 4, kFormatVersion);
        detail::PutU64LE(hdr + 8, std::bit_cast<uint64_t>(g.cell));
        detail::PutU64LE(hdr + 16, std::bit_cast<uint64_t>(g.x0));
        detail::PutU64LE(hdr + 24, std::bit_cast<uint64_t>(g.z0));
        detail::PutU32LE(hdr + 32, uint32_t(int32_t(g.nx)));
        detail::PutU32LE(hdr + 36, uint32_t(int32_t(g.nz)));

        uint32_t crc = detail::Crc32Update(hdr, sizeof hdr);
        const std::string tmpPath = path + ".tmp";

        constexpr size_t kChunkFloats = 16384;   // 64 KB staging buffer
        std::array<uint8_t, kChunkFloats * 4> buf{};
        const uint32_t nanBits = std::bit_cast<uint32_t>(detail::QuietNaN());

#ifdef _WIN32
        std::wstring wpath, wtmp;
        if (!detail::Utf8ToWide(path, &wpath) || !detail::Utf8ToWide(tmpPath, &wtmp)) {
            detail::SetErr(error, "invalid UTF-8 file path");
            return false;
        }
        detail::HandleGuard f{CreateFileW(wtmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
        if (f.h == INVALID_HANDLE_VALUE) { detail::SetErr(error, "cannot open temporary file for writing"); return false; }

        auto failWin = [&](const char* why) noexcept {
            f.Close();
            DeleteFileW(wtmp.c_str());
            detail::SetErr(error, why);
            return false;
        };

        if (!detail::WriteAllWin(f.h, hdr, sizeof hdr)) return failWin("failed writing file header");

        const size_t total = g.y.size();
        for (size_t off = 0; off < total; off += kChunkFloats) {
            const size_t n = std::min(kChunkFloats, total - off);
            for (size_t k = 0; k < n; k++) {
                const float v = g.y[off + k];
                const uint32_t bits = std::isfinite(v) ? std::bit_cast<uint32_t>(v) : nanBits;
                detail::PutU32LE(buf.data() + k * 4, bits);
            }
            const size_t bytes = n * 4;
            crc = detail::Crc32Update(buf.data(), bytes, crc);
            if (!detail::WriteAllWin(f.h, buf.data(), bytes)) return failWin("failed writing grid heights");
        }

        uint8_t tail[4];
        detail::PutU32LE(tail, crc ^ 0xFFFFFFFFu);
        if (!detail::WriteAllWin(f.h, tail, sizeof tail)) return failWin("failed writing file checksum");
        f.Close();

        if (!staged(tmpPath)) return failWin("snapshot transaction not prepared");
        if (!owned()) return failWin("snapshot owner changed");
        if (!MoveFileExW(wtmp.c_str(), wpath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileW(wtmp.c_str());
            detail::SetErr(error, "failed renaming temporary file into place");
            return false;
        }
        return true;
#else
        FILE* f = std::fopen(tmpPath.c_str(), "wb");
        if (!f) { detail::SetErr(error, "cannot open temporary file for writing"); return false; }
        auto failStd = [&](const char* why) noexcept {
            if (f) { std::fclose(f); f = nullptr; }
            std::remove(tmpPath.c_str());
            detail::SetErr(error, why);
            return false;
        };
        if (std::fwrite(hdr, 1, sizeof hdr, f) != sizeof hdr) return failStd("failed writing file header");
        const size_t total = g.y.size();
        for (size_t off = 0; off < total; off += kChunkFloats) {
            const size_t n = std::min(kChunkFloats, total - off);
            for (size_t k = 0; k < n; k++) {
                const float v = g.y[off + k];
                const uint32_t bits = std::isfinite(v) ? std::bit_cast<uint32_t>(v) : nanBits;
                detail::PutU32LE(buf.data() + k * 4, bits);
            }
            const size_t bytes = n * 4;
            crc = detail::Crc32Update(buf.data(), bytes, crc);
            if (std::fwrite(buf.data(), 1, bytes, f) != bytes) return failStd("failed writing grid heights");
        }
        uint8_t tail[4];
        detail::PutU32LE(tail, crc ^ 0xFFFFFFFFu);
        if (std::fwrite(tail, 1, sizeof tail, f) != sizeof tail) return failStd("failed writing file checksum");
        if (std::fflush(f) != 0 || std::fclose(f) != 0) { f = nullptr; return failStd("failed closing temporary file"); }
        f = nullptr;
        if (!staged(tmpPath)) return failStd("snapshot transaction not prepared");
        if (!owned()) return failStd("snapshot owner changed");
        if (std::rename(tmpPath.c_str(), path.c_str()) != 0) return failStd("failed renaming temporary file into place");
        return true;
#endif
    } catch (...) {
        detail::SetErr(error, "out of memory");
        return false;
    }
}

inline bool Save(const std::string& path, const Grid& g, std::string* error = nullptr) noexcept {
    return Save(g, path, error);
}

inline bool Load(const std::string& path, Grid* out, std::string* error) noexcept {
    static_assert(sizeof(float) == 4 && sizeof(double) == 8, "IEEE-754 float32/float64 required");
    try {
        detail::SetErr(error, "");
        if (!out) { detail::SetErr(error, "null output grid"); return false; }
        if (path.empty() || path.find('\0') != std::string::npos) { detail::SetErr(error, "invalid file path"); return false; }

        constexpr uint64_t kHeaderBytes = 40;
        constexpr uint64_t kTrailerBytes = 4;
        constexpr size_t kChunkFloats = 16384;
        std::array<uint8_t, kChunkFloats * 4> buf{};

#ifdef _WIN32
        std::wstring wpath;
        if (!detail::Utf8ToWide(path, &wpath)) { detail::SetErr(error, "invalid UTF-8 file path"); return false; }
        detail::HandleGuard f{CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        if (f.h == INVALID_HANDLE_VALUE) { detail::SetErr(error, "cannot open file"); return false; }

        LARGE_INTEGER fsz{};
        if (!GetFileSizeEx(f.h, &fsz) || fsz.QuadPart < int64_t(kHeaderBytes + kTrailerBytes)) {
            detail::SetErr(error, "file too small");
            return false;
        }
        const uint64_t fileBytes = uint64_t(fsz.QuadPart);

        uint8_t hdr[40];
        if (!detail::ReadAllWin(f.h, hdr, sizeof hdr)) { detail::SetErr(error, "failed reading header"); return false; }
#else
        FILE* raw = std::fopen(path.c_str(), "rb");
        if (!raw) { detail::SetErr(error, "cannot open file"); return false; }
        struct FileCloser { FILE* p; ~FileCloser() { if (p) std::fclose(p); } } closer{raw};
        if (std::fseek(raw, 0, SEEK_END) != 0) { detail::SetErr(error, "seek failed"); return false; }
        const long endPos = std::ftell(raw);
        if (endPos < long(kHeaderBytes + kTrailerBytes) || std::fseek(raw, 0, SEEK_SET) != 0) {
            detail::SetErr(error, "file too small");
            return false;
        }
        const uint64_t fileBytes = uint64_t(endPos);
        uint8_t hdr[40];
        if (std::fread(hdr, 1, sizeof hdr, raw) != sizeof hdr) { detail::SetErr(error, "failed reading header"); return false; }
#endif

        if (std::memcmp(hdr, "DTEG", 4) != 0) { detail::SetErr(error, "bad magic"); return false; }
        const uint32_t ver = detail::GetU32LE(hdr + 4);
        if (ver != kFormatVersion) { detail::SetErr(error, "unsupported version"); return false; }

        const double cell = std::bit_cast<double>(detail::GetU64LE(hdr + 8));
        const double x0 = std::bit_cast<double>(detail::GetU64LE(hdr + 16));
        const double z0 = std::bit_cast<double>(detail::GetU64LE(hdr + 24));
        const int32_t nx = int32_t(detail::GetU32LE(hdr + 32));
        const int32_t nz = int32_t(detail::GetU32LE(hdr + 36));

        if (!std::isfinite(cell) || !(cell > 0) || !std::isfinite(x0) || !std::isfinite(z0)) {
            detail::SetErr(error, "invalid grid origin or cell size");
            return false;
        }
        if (nx < 2 || nz < 2 || nx > kMaxDim || nz > kMaxDim) {
            detail::SetErr(error, "grid dimensions out of bounds");
            return false;
        }

        const uint64_t count = uint64_t(uint32_t(nx)) * uint64_t(uint32_t(nz));
        const uint64_t expectedBytes = kHeaderBytes + count * 4ULL + kTrailerBytes;
        if (fileBytes != expectedBytes) {
            detail::SetErr(error, "file size does not match header dimensions");
            return false;
        }

        Grid g;
        g.x0 = x0; g.z0 = z0; g.cell = cell;
        g.nx = int(nx); g.nz = int(nz);
        g.y.resize(size_t(count));

        uint32_t crc = detail::Crc32Update(hdr, sizeof hdr);
        for (size_t off = 0; off < size_t(count); off += kChunkFloats) {
            const size_t n = std::min(kChunkFloats, size_t(count) - off);
            const size_t bytes = n * 4;
#ifdef _WIN32
            if (!detail::ReadAllWin(f.h, buf.data(), bytes)) { detail::SetErr(error, "failed reading heights"); return false; }
#else
            if (std::fread(buf.data(), 1, bytes, raw) != bytes) { detail::SetErr(error, "failed reading heights"); return false; }
#endif
            crc = detail::Crc32Update(buf.data(), bytes, crc);
            for (size_t k = 0; k < n; k++) {
                const float v = std::bit_cast<float>(detail::GetU32LE(buf.data() + k * 4));
                g.y[off + k] = std::isfinite(v) ? v : detail::QuietNaN();
            }
        }

        uint8_t tail[4];
#ifdef _WIN32
        if (!detail::ReadAllWin(f.h, tail, sizeof tail)) { detail::SetErr(error, "failed reading checksum"); return false; }
#else
        if (std::fread(tail, 1, sizeof tail, raw) != sizeof tail) { detail::SetErr(error, "failed reading checksum"); return false; }
#endif
        const uint32_t wantCrc = detail::GetU32LE(tail);
        if ((crc ^ 0xFFFFFFFFu) != wantCrc) {
            detail::SetErr(error, "checksum mismatch");
            return false;
        }

        *out = std::move(g);
        return true;
    } catch (...) {
        detail::SetErr(error, "out of memory");
        return false;
    }
}

inline bool Load(const std::string& path, Grid& out, std::string* error = nullptr) noexcept {
    return Load(path, &out, error);
}

}  // namespace eg
