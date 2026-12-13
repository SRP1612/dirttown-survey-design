// eg_test.cpp - tests for eg.h (original ground snapshot, incremental merge, bilinear height, DTEG save/load, limits)
#include "../src/eg.h"
#include "../src/contours.h"
#include "../src/volumes.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

static int g_fails = 0, g_tests = 0;
static bool g_ok = true;
static const char* g_name = "";

static void Begin(const char* name) { g_name = name; g_ok = true; g_tests++; }
static void End() { printf("%s  %s\n", g_ok ? "PASS" : "FAIL", g_name); if (!g_ok) g_fails++; }
static void Check(const char* what, bool v) {
    if (!v) { printf("      %s\n", what); g_ok = false; }
}
static void NearAbs(const char* what, double got, double want, double tol) {
    if (!std::isfinite(got) || std::fabs(got - want) > tol) {
        printf("      %s: got %.6f, want %.6f (tol %.6f)\n", what, got, want, tol);
        g_ok = false;
    }
}

static eg::Ground Plane(double y0, double sx, double sz) {
    return [=](float x, float z, float* y) {
        *y = float(y0 + sx * double(x) + sz * double(z));
        return true;
    };
}

static eg::Ground Paraboloid(double y0, double cx, double cz, double ax, double az) {
    return [=](float x, float z, float* y) {
        const double dx = double(x) - cx, dz = double(z) - cz;
        *y = float(y0 + ax * dx * dx + az * dz * dz);
        return true;
    };
}

// Helper to read/write raw bytes of a test file (supports UTF-8 paths on Windows via eg::detail::Utf8ToWide).
static bool ReadBytes(const std::string& path, std::vector<uint8_t>* out) {
    out->clear();
#ifdef _WIN32
    std::wstring wp;
    if (!eg::detail::Utf8ToWide(path, &wp)) return false;
    eg::detail::HandleGuard f{CreateFileW(wp.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (f.h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(f.h, &sz) || sz.QuadPart < 0) return false;
    out->resize(size_t(sz.QuadPart));
    return out->empty() || eg::detail::ReadAllWin(f.h, out->data(), out->size());
#else
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n > 0) { out->resize(size_t(n)); std::fread(out->data(), 1, size_t(n), f); }
    std::fclose(f);
    return true;
#endif
}

static bool WriteBytes(const std::string& path, const uint8_t* data, size_t len) {
#ifdef _WIN32
    std::wstring wp;
    if (!eg::detail::Utf8ToWide(path, &wp)) return false;
    eg::detail::HandleGuard f{CreateFileW(wp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (f.h == INVALID_HANDLE_VALUE) return false;
    return len == 0 || eg::detail::WriteAllWin(f.h, data, len);
#else
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = len == 0 || std::fwrite(data, 1, len, f) == len;
    std::fclose(f);
    return ok;
#endif
}

static bool FileExists(const std::string& path) {
#ifdef _WIN32
    std::wstring wp;
    if (!eg::detail::Utf8ToWide(path, &wp)) return false;
    return GetFileAttributesW(wp.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
#endif
}

static void RemoveFile(const std::string& path) {
#ifdef _WIN32
    std::wstring wp;
    if (eg::detail::Utf8ToWide(path, &wp)) DeleteFileW(wp.c_str());
#else
    std::remove(path.c_str());
#endif
}

int main() {
    {
        Begin("capture of a tilted plane gives exact bilinear heights and clean outside checks");
        eg::Job j;
        Check("idle before Start", !j.Running() && !j.Done() && j.Progress() == 0.0f);
        Check("Start ok", j.Start(-12.0, 4.0, 20.0, 28.0, 0.3));   // non-power-of-two decimal cell size
        auto plane = Plane(15.25, 0.35, -0.2);
        while (j.Running()) j.Step(plane, 500);
        Check("done", j.Done() && !j.Running() && j.Progress() == 1.0f);

        const eg::Grid& g = j.Result();
        Check("valid grid", g.Valid() && !g.Empty());
        NearAbs("coverage 100%", g.Coverage(), 1.0, 1e-12);
        const eg::Rect b = g.Bounds();
        Check("bounds cover requested rect", b.valid && b.x0 <= -12.0 + 1e-9 && b.z0 <= 4.0 + 1e-9 &&
                                             b.x1 >= 20.0 - 1e-9 && b.z1 >= 28.0 - 1e-9);

        // Interior points at arbitrary fractional offsets: bilinear on a plane is exact to float32 precision
        bool exact = true;
        for (double z = 4.0; z <= 28.0; z += 0.73) {
            for (double x = -12.0; x <= 20.0; x += 0.91) {
                float got = 0, want = 0;
                plane(float(x), float(z), &want);
                if (!g.Height(x, z, &got) || std::fabs(double(got) - double(want)) > 2e-5) exact = false;
            }
        }
        Check("bilinear exact across tilted plane", exact);

        // Exact outer boundary corners and edges succeed
        float hy = 0;
        Check("min corner ok", g.Height(b.x0, b.z0, &hy));
        Check("max corner ok", g.Height(b.x1, b.z1, &hy));
        Check("free Height helper ok", eg::Height(g, 0.5 * (b.x0 + b.x1), 0.5 * (b.z0 + b.z1), &hy));

        // Outside points and invalid queries return false
        Check("outside west", !g.Height(b.x0 - 1e-4, b.z0 + 1.0, &hy));
        Check("outside east", !g.Height(b.x1 + 1e-4, b.z0 + 1.0, &hy));
        Check("outside north", !g.Height(b.x0 + 1.0, b.z0 - 1e-4, &hy));
        Check("outside south", !g.Height(b.x0 + 1.0, b.z1 + 1e-4, &hy));
        Check("NaN query refused", !g.Height(NAN, 10.0, &hy) && !g.Height(0.0, INFINITY, &hy));
        Check("null output refused", !g.Height(0.0, 10.0, nullptr));
        End();
    }

    {
        Begin("capture of a paraboloid matches exact vertices and tight bilinear error bound");
        const double cell = 0.5, cx = 10.0, cz = -5.0, ax = 0.02, az = 0.03, y0 = 42.0;
        auto para = Paraboloid(y0, cx, cz, ax, az);
        eg::Job j;
        Check("Start ok", j.Start(-10.0, -25.0, 30.0, 15.0, cell));
        while (j.Running()) j.Step(para, 2000);
        const eg::Grid& g = j.Result();

        // At grid vertices: exact to float32; inside cells: bilinear error on ax*x^2 + az*z^2 is <= 0.25*(ax+az)*cell^2
        const double maxTheoryErr = 0.25 * (ax + az) * cell * cell + 5e-5;
        bool verticesExact = true, interiorBounded = true;
        for (int kz = 0; kz < g.nz; kz += 5) {
            for (int kx = 0; kx < g.nx; kx += 5) {
                const double x = g.x0 + kx * g.cell, z = g.z0 + kz * g.cell;
                float got = 0, want = 0;
                para(float(x), float(z), &want);
                if (!g.Height(x, z, &got) || std::fabs(double(got) - double(want)) > 1e-5) verticesExact = false;
            }
        }
        double worstErr = 0;
        for (double z = -24.83; z < 14.9; z += 0.67) {
            for (double x = -9.71; x < 29.9; x += 0.83) {
                float got = 0, want = 0;
                para(float(x), float(z), &want);
                if (!g.Height(x, z, &got)) { interiorBounded = false; continue; }
                const double err = std::fabs(double(got) - double(want));
                worstErr = std::max(worstErr, err);
                if (err > maxTheoryErr) interiorBounded = false;
            }
        }
        Check("vertices exact", verticesExact);
        Check("interior within 0.25*(ax+az)*cell^2 (~3.1 mm)", interiorBounded && worstErr < maxTheoryErr);
        End();
    }

    {
        Begin("incremental job obeys sample and time budgets, monotonic progress, and Cancel");
        size_t calls = 0;
        auto base = Plane(10.0, 0.05, -0.04);
        eg::Ground counted = [&](float x, float z, float* y) { calls++; return base(x, z, y); };

        eg::Job j;
        Check("Start 40x30 at 0.5m (81x61 = 4941 samples)", j.Start(0, 0, 40, 30, 0.5));
        float prev = 0.0f;
        int steps = 0;
        bool inBudget = true, rises = true;
        while (j.Running()) {
            calls = 0;
            const float pr = j.Step(counted, 120);
            inBudget = inBudget && calls <= 120;
            rises = rises && pr >= prev && pr >= 0.0f && pr <= 1.0f;
            prev = pr;
            if (++steps > 10000) break;
        }
        Check("completed in expected steps", j.Done() && steps == (4941 + 119) / 120);
        Check("sample budget never exceeded", inBudget && j.Samples() == 4941);
        Check("progress rose monotonically to 1", rises && prev == 1.0f);

        // Time budget (maxMs > 0): slow callback yields across multiple steps even when maxSamples is huge
        eg::Job jTime;
        Check("Start time-budget job", jTime.Start(0, 0, 20, 20, 1.0));   // 441 samples, > 64-sample timer check stride
        int tSteps = 0;
        while (jTime.Running()) {
            jTime.Step([&](float x, float z, float* y) {
                const auto t0 = std::chrono::steady_clock::now();
                while (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() < 0.05) {}
                return base(x, z, y);
            }, 100000, /*maxMs=*/1.0);
            if (++tSteps > 1000) break;
        }
        Check("maxMs yielded across multiple steps and completed", jTime.Done() && tSteps > 1);

        // Cancel mid-capture during a growth pass leaves the already-captured snapshot unharmed
        eg::Job j2;
        j2.Start(0, 0, 10, 10, 1.0);
        while (j2.Running()) j2.Step(Plane(25.0, 0, 0), 500);
        Check("initial snapshot ready", j2.Done() && j2.Result().nx == 11);

        Check("Start growth", j2.Start(5, 5, 40, 40, 1.0));
        j2.Step(Plane(99.0, 0, 0), 30);
        Check("running mid-growth", j2.Running() && !j2.Done() && j2.Progress() > 0.0f && j2.Progress() < 1.0f);
        j2.Cancel();
        Check("cancelled cleanly", !j2.Running() && !j2.Done() && j2.Progress() == 0.0f);
        float h = 0;
        Check("prior 0..10 snapshot preserved intact after Cancel",
              j2.Result().nx == 11 && j2.Result().Height(7.5, 7.5, &h) && std::fabs(h - 25.0f) < 1e-5f);
        End();
    }

    {
        Begin("merging overlapping rectangles preserves original readings unless overwrite=true");
        // Original ground before digging: y = 100 + 0.1*x
        auto beforeDig = Plane(100.0, 0.1, 0.0);
        // Excavated ground after digging: 8 m lower everywhere
        auto afterDig = Plane(92.0, 0.1, 0.0);

        eg::Job j;
        // 1) Capture [0, 0] .. [20, 20] at 1 m before digging (21 x 21 = 441 samples)
        Check("capture 1", j.Start(0, 0, 20, 20, 1.0));
        while (j.Running()) j.Step(beforeDig, 200);

        // 2) Grow with [-10, 10] .. [10, 30] after digging (overlaps [0..10, 10..20] = 11 x 11 = 121 existing samples)
        size_t calls2 = 0;
        eg::Ground afterCounted = [&](float x, float z, float* y) { calls2++; return afterDig(x, z, y); };
        Check("capture 2 (grow, overwrite=false)", j.Start(-10, 10, 10, 30, 1.0));
        while (j.Running()) j.Step(afterCounted, 200);

        const eg::Grid& g = j.Result();
        const eg::Rect b = g.Bounds();
        NearAbs("merged x0", b.x0, -10.0, 1e-9);
        NearAbs("merged z0", b.z0, 0.0, 1e-9);
        NearAbs("merged x1", b.x1, 20.0, 1e-9);
        NearAbs("merged z1", b.z1, 30.0, 1e-9);
        Check("only uncaptured points in rect 2 were sampled (441 - 121 = 320)", calls2 == 320);

        float h = 0;
        // In first-only region [12..19, 2..9]: original ground (100 + 0.1*x)
        Check("first-only region ok", g.Height(15.5, 5.5, &h));
        NearAbs("first-only height", h, 100.0 + 0.1 * 15.5, 1e-4);

        // In overlapping region [0..10, 10..20]: MUST keep original ground (100 + 0.1*x), NOT 92 + 0.1*x
        Check("overlap region ok", g.Height(5.25, 15.75, &h));
        NearAbs("overlap kept original reading", h, 100.0 + 0.1 * 5.25, 1e-4);

        // In newly grown region [-10..0, 10..30] and [0..10, 20..30]: excavated ground (92 + 0.1*x)
        Check("new west wing ok", g.Height(-5.5, 18.25, &h));
        NearAbs("new west wing height", h, 92.0 + 0.1 * (-5.5), 1e-4);
        Check("new south wing ok", g.Height(4.5, 25.5, &h));
        NearAbs("new south wing height", h, 92.0 + 0.1 * 4.5, 1e-4);

        // In uncaptured corners of the bounding box ([-10..-1, 0..9] and [11..20, 21..30]): NaN -> false
        Check("uncaptured NW corner is missing", !g.Height(-5.0, 5.0, &h));
        Check("uncaptured SE corner is missing", !g.Height(15.0, 25.0, &h));

        // Total samples in 31x31 grid = 961; captured = 441 + 441 - 121 = 761
        NearAbs("L-union coverage = 761 / 961", g.Coverage(), 761.0 / 961.0, 1e-9);

        // Re-capturing an already-captured sub-rectangle with overwrite=false finishes immediately with 0 calls
        size_t calls3 = 0;
        Check("re-capture covered sub-rect", j.Start(0, 0, 10, 10, 1.0, false));
        while (j.Running()) j.Step([&](float x, float z, float* y) { calls3++; return afterDig(x, z, y); }, 100);
        Check("zero redundant calls when already captured", j.Done() && calls3 == 0);

        // 3) Re-capturing [4, 12] .. [8, 16] WITH overwrite=true updates that sub-rectangle while keeping outside
        Check("overwrite sub-rect", j.Start(4, 12, 8, 16, 1.0, /*overwrite=*/true));
        while (j.Running()) j.Step(afterDig, 200);
        Check("overwritten inside sub-rect", j.Result().Height(6.0, 14.0, &h));
        NearAbs("overwritten height = afterDig", h, 92.0 + 0.1 * 6.0, 1e-4);
        Check("outside sub-rect still original", j.Result().Height(2.0, 14.0, &h));
        NearAbs("outside sub-rect height = beforeDig", h, 100.0 + 0.1 * 2.0, 1e-4);

        // 4) Standalone eg::Merge and external-Grid Job::Start(Grid&, ...)
        eg::Grid ext;
        eg::Job jExt;
        Check("external Grid Start 1", jExt.Start(ext, 0, 0, 6, 6, 1.0));
        while (jExt.Running()) jExt.Step(Plane(50.0, 0, 0), 100);
        Check("external Grid Start 2 (default cell reuse)", jExt.Start(ext, 3, 3, 9, 9));
        while (jExt.Running()) jExt.Step(Plane(30.0, 0, 0), 100);
        Check("external overlap kept 50", ext.Height(4.5, 4.5, &h) && std::fabs(h - 50.0f) < 1e-5f);
        Check("external new kept 30", ext.Height(7.5, 7.5, &h) && std::fabs(h - 30.0f) < 1e-5f);

        eg::Grid patch;
        jExt.Clear();
        jExt.Start(patch, 0, 0, 4, 4, 1.0);
        while (jExt.Running()) jExt.Step(Plane(77.0, 0, 0), 100);
        Check("Merge overwrite=false keeps 50", eg::Merge(ext, patch, false) && ext.Height(2.0, 2.0, &h) && std::fabs(h - 50.0f) < 1e-5f);
        Check("Merge overwrite=true writes 77", eg::Merge(ext, patch, true) && ext.Height(2.0, 2.0, &h) && std::fabs(h - 77.0f) < 1e-5f);
        End();
    }

    {
        Begin("missing readings (false, NaN, Inf) stored as NaN and rejected in all 4 touching cells");
        // 10x10 cells (11x11 = 121 vertices) at 1 m; knock out (3, 4), (7, 7), (8, 7)
        eg::Ground holed = [](float x, float z, float* y) {
            if (std::fabs(x - 3.0f) < 0.01f && std::fabs(z - 4.0f) < 0.01f) return false;
            if (std::fabs(x - 7.0f) < 0.01f && std::fabs(z - 7.0f) < 0.01f) { *y = NAN; return true; }
            if (std::fabs(x - 8.0f) < 0.01f && std::fabs(z - 7.0f) < 0.01f) { *y = INFINITY; return true; }
            *y = 20.0f + 0.5f * x + 0.25f * z;
            return true;
        };
        eg::Job j;
        Check("Start ok", j.Start(0, 0, 10, 10, 1.0));
        while (j.Running()) j.Step(holed, 500);
        const eg::Grid& g = j.Result();

        NearAbs("coverage 118 / 121", eg::Coverage(g), 118.0 / 121.0, 1e-9);
        Check("hole stored as NaN", std::isnan(g.y[4 * g.nx + 3]) && std::isnan(g.y[7 * g.nx + 7]) && std::isnan(g.y[7 * g.nx + 8]));

        float h = 0;
        // All 4 cells touching vertex (3, 4): [2..3, 3..4], [3..4, 3..4], [2..3, 4..5], [3..4, 4..5] must return false
        Check("NW of hole false", !g.Height(2.5, 3.5, &h));
        Check("NE of hole false", !g.Height(3.5, 3.5, &h));
        Check("SW of hole false", !g.Height(2.5, 4.5, &h));
        Check("SE of hole false", !g.Height(3.5, 4.5, &h));
        Check("on hole vertex false", !g.Height(3.0, 4.0, &h));

        // Neighbouring cell [1..2, 3..4] has all 4 corners finite -> returns true (including on its east edge x = 2.0)
        Check("adjacent valid cell ok", g.Height(1.5, 3.5, &h) && std::fabs(h - (20.0f + 0.75f + 0.875f)) < 1e-4f);
        Check("shared corner x=2,z=4 via valid cell [1..2,3..4] ok", g.Height(1.999, 3.999, &h));

        // Growing later when the missing chunk becomes available fills ONLY the NaN holes, keeping original readings
        Check("fill holes pass", j.Start(0, 0, 10, 10, 1.0, /*overwrite=*/false));
        while (j.Running()) j.Step(Plane(999.0, 0, 0), 500);
        NearAbs("coverage now 100%", j.Result().Coverage(), 1.0, 1e-12);
        Check("formerly missing vertex filled with 999", j.Result().Height(3.0, 4.0, &h) && std::fabs(h - 999.0f) < 1e-4f);
        Check("valid neighbours kept original ~20", j.Result().Height(1.5, 3.5, &h) && std::fabs(h - 21.625f) < 1e-4f);
        End();
    }

    {
        Begin("Save / Load round-trip (UTF-8 path, atomic overwrite, NaNs and heights preserved)");
        // UTF-8 filename containing Greek pi and CJK character ("eg_pi_soil.dteg") inside build/
        const std::string path = "build\\eg_\xCF\x80_\xE5\x9C\x9F.dteg";
        const std::string tmpPath = path + ".tmp";
        RemoveFile(path);
        RemoveFile(tmpPath);

        eg::Job j;
        j.Start(-7.5, 12.0, 17.5, 32.0, 0.5);
        while (j.Running()) {
            j.Step([](float x, float z, float* y) {
                if (x > 2.0f && x < 4.0f && z > 18.0f && z < 20.0f) return false;   // hole
                *y = 33.3f + 0.125f * x - 0.0625f * z;
                return true;
            }, 500);
        }
        const eg::Grid orig = j.Result();

        // First save, then overwrite existing destination (tests MoveFileExW MOVEFILE_REPLACE_EXISTING)
        eg::Grid dummy{0, 0, 1.0, 2, 2, {1.0f, 2.0f, 3.0f, 4.0f}};
        Check("initial Save to create destination", eg::Save(dummy, path));
        std::string err;
        Check("atomic overwrite Save ok", orig.Save(path, &err) && err.empty());
        Check("no leftover .tmp file", FileExists(path) && !FileExists(tmpPath));

        eg::Grid loaded;
        Check("Load ok", eg::Load(path, &loaded, &err) && err.empty());
        Check("metadata exact", loaded.x0 == orig.x0 && loaded.z0 == orig.z0 && loaded.cell == orig.cell &&
                                loaded.nx == orig.nx && loaded.nz == orig.nz && loaded.y.size() == orig.y.size());
        NearAbs("coverage matches", loaded.Coverage(), orig.Coverage(), 1e-12);

        bool bitsMatch = true;
        for (size_t k = 0; k < orig.y.size(); k++) {
            if (std::isnan(orig.y[k])) {
                if (!std::isnan(loaded.y[k])) bitsMatch = false;
            } else if (orig.y[k] != loaded.y[k]) {
                bitsMatch = false;
            }
        }
        Check("all finite heights and NaN holes round-trip identically", bitsMatch);

        float h1 = 0, h2 = 0;
        Check("interpolated height matches", orig.Height(8.37, 24.61, &h1) && loaded.Height(8.37, 24.61, &h2) && h1 == h2);
        Check("hole still rejected", !loaded.Height(3.0, 19.0, &h2));

        RemoveFile(path);
        End();
    }

    {
        Begin("Load rejects corrupted files (bad magic, version, flipped bytes, truncated, oversized, bad dims)");
        const std::string path = "build\\eg_corrupt_test.dteg";
        eg::Grid base{-2.0, 3.0, 0.5, 6, 5, {}};
        base.y.resize(30);
        for (int k = 0; k < 30; k++) base.y[k] = float(10.0 + 0.5 * k);
        Check("write baseline valid file", eg::Save(base, path));

        std::vector<uint8_t> good;
        Check("read raw bytes (40 hdr + 120 data + 4 crc = 164)", ReadBytes(path, &good) && good.size() == 164);

        // Sentinel grid to ensure failed Load never clobbers the caller's existing Grid
        eg::Grid sentinel = base;
        auto expectReject = [&](const char* label, const std::vector<uint8_t>& bytes) {
            WriteBytes(path, bytes.data(), bytes.size());
            std::string err;
            const bool ok = eg::Load(path, &sentinel, &err);
            Check(label, !ok && !err.empty() && sentinel.nx == base.nx && sentinel.y == base.y);
        };

        // 1) Bad magic
        { auto b = good; b[0] = 'X'; expectReject("bad magic rejected", b); }
        // 2) Bad version (even with valid recomputed CRC!)
        {
            auto b = good;
            eg::detail::PutU32LE(b.data() + 4, 99);
            const uint32_t crc = eg::detail::Crc32Update(b.data(), b.size() - 4) ^ 0xFFFFFFFFu;
            eg::detail::PutU32LE(b.data() + b.size() - 4, crc);
            expectReject("unsupported version (with valid CRC) rejected", b);
        }
        // 3) Flip a byte in the header (origin / cell)
        { auto b = good; b[19] ^= 0x04; expectReject("flipped header byte rejected", b); }
        // 4) Flip a bit in the float32 height payload
        { auto b = good; b[40 + 17] ^= 0x01; expectReject("flipped payload bit rejected", b); }
        // 5) Flip a bit in the CRC32 checksum trailer
        { auto b = good; b.back() ^= 0x80; expectReject("flipped checksum bit rejected", b); }
        // 6) Truncated files: empty, partial header, header only, 1 byte short
        { expectReject("empty 0-byte file rejected", {}); }
        { expectReject("truncated 12-byte header rejected", std::vector<uint8_t>(good.begin(), good.begin() + 12)); }
        { expectReject("truncated 40-byte header rejected", std::vector<uint8_t>(good.begin(), good.begin() + 40)); }
        { expectReject("truncated by 1 byte rejected", std::vector<uint8_t>(good.begin(), good.end() - 1)); }
        // 7) Trailing garbage byte appended
        { auto b = good; b.push_back(0); expectReject("oversized file with trailing byte rejected", b); }
        // 8) Crafted header with dims > kMaxDim and valid CRC
        {
            auto b = good;
            eg::detail::PutU32LE(b.data() + 32, 5000);
            eg::detail::PutU32LE(b.data() + 36, 5000);
            const uint32_t crc = eg::detail::Crc32Update(b.data(), b.size() - 4) ^ 0xFFFFFFFFu;
            eg::detail::PutU32LE(b.data() + b.size() - 4, crc);
            expectReject("crafted >4000 dim header rejected", b);
        }
        // 9) Crafted header with non-positive cell size and valid CRC
        {
            auto b = good;
            eg::detail::PutU64LE(b.data() + 8, std::bit_cast<uint64_t>(-1.0));
            const uint32_t crc = eg::detail::Crc32Update(b.data(), b.size() - 4) ^ 0xFFFFFFFFu;
            eg::detail::PutU32LE(b.data() + b.size() - 4, crc);
            expectReject("crafted negative cell size rejected", b);
        }

        RemoveFile(path);
        std::string err;
        Check("missing file rejected", !eg::Load(path, &sentinel, &err) && !err.empty());
        Check("null output rejected", !eg::Load(path, nullptr, &err));
        End();
    }

    {
        Begin("limits enforced (>4000x4000 cells, non-positive/non-finite cell or bounds) and no exceptions escape");
        eg::Job j;
        Check("cell = 0 refused", !j.Start(0, 0, 10, 10, 0.0) && !j.Running() && !j.Error().empty());
        Check("cell < 0 refused", !j.Start(0, 0, 10, 10, -0.5));
        Check("cell = NaN refused", !j.Start(0, 0, 10, 10, NAN));
        Check("cell = Inf refused", !j.Start(0, 0, 10, 10, INFINITY));
        Check("tiny cell overflowing 4000 refused", !j.Start(0, 0, 10, 10, 1e-300));
        Check("NaN bounds refused", !j.Start(NAN, 0, 10, 10, 1.0) && !j.Start(0, 0, 10, INFINITY, 1.0));
        Check("4001 cells wide refused", !j.Start(0, 0, 4001, 10, 1.0));
        Check("4001 cells deep refused", !j.Start(0, 0, 10, 4001, 1.0));
        Check("5000x5000 refused", !j.Start(0, 0, 5000, 5000, 1.0));

        // Exact 4000 x 2 cells (4001 x 3 samples) is within the limit
        Check("exact 4000 cells wide allowed", j.Start(0, 0, 4000, 2, 1.0));
        j.Cancel();

        // Growing an existing grid past 4000 cells is refused and preserves the existing grid
        j.Clear();
        Check("seed 100x10", j.Start(0, 0, 100, 10, 1.0));
        while (j.Running()) j.Step(Plane(12.0, 0, 0), 2000);
        Check("growth to 4200 wide refused", !j.Start(4100, 0, 4200, 10, 1.0));
        Check("mismatched cell size refused", !j.Start(50, 0, 150, 10, 0.5));
        float h = 0;
        Check("existing snapshot preserved after refused Start",
              j.Result().nx == 101 && j.Result().Height(50.0, 5.0, &h) && std::fabs(h - 12.0f) < 1e-5f);

        // Save refuses invalid / oversized manually constructed Grid
        eg::Grid bad{0, 0, -1.0, 4, 4, std::vector<float>(16, 1.0f)};
        Check("Save refuses negative cell", !eg::Save(bad, "build\\should_not_exist.dteg"));

        // Exception thrown by user ground callback is caught without escaping Step
        eg::Job jThrow;
        Check("Start throw test", jThrow.Start(0, 0, 4, 4, 1.0));
        bool escaped = false;
        try {
            jThrow.Step([](float, float, float*) -> bool { throw std::runtime_error("boom"); }, 100);
        } catch (...) {
            escaped = true;
        }
        Check("callback exception did not escape", !escaped && !jThrow.Running() && !jThrow.Error().empty());
        End();
    }

    {
        Begin("interoperability with volumes.h and contours.h after simulated digging");
        auto originalTerrain = Plane(10.0, 0.1, 0.0);
        eg::Job cap;
        cap.Start(-5, -5, 25, 15, 0.5);
        while (cap.Running()) cap.Step(originalTerrain, 2000);
        const eg::Grid& egSnap = cap.Result();

        // Trace contours straight from eg::Grid
        const auto segs = contour::Trace(egSnap.y.data(), egSnap.nx, egSnap.nz, egSnap.x0, egSnap.z0, egSnap.cell, 0.5);
        Check("contour::Trace produces segments from eg::Grid", !segs.empty());

        // Compute cut/fill volume of a pad at y=10 over [0..20, 0..10] against egSnap (cut = 10 * int_0^20 0.1*x dx = 200 m3)
        stake::Design d;
        stake::Feature pad; pad.name = "Pad"; pad.pad = true;
        pad.pts = {{0, 0, 10}, {20, 0, 10}, {20, 10, 10}, {0, 10, 10}};
        d.f = {pad};
        vol::Job vj;
        vj.Start(d);
        while (vj.Running()) vj.Step(std::cref(egSnap), 2000);
        NearAbs("vol::Job cut against eg::Grid = 200 m3", vj.Result().total.cut, 200.0, 0.5);
        NearAbs("vol::Job fill against eg::Grid = 0 m3", vj.Result().total.fill, 0.0, 0.05);
        Check("zero missing cells in vol::Job", vj.Result().total.missing == 0);
        End();
    }

    printf("eg: %d of %d tests passed\n", g_tests - g_fails, g_tests);
    return g_fails ? 1 : 0;
}
