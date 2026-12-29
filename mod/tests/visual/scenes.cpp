// Offline pictures of the production map and minimap (mapview::Draw, minimap::Draw) from simulated data.
//   scenes.exe --list            one case name per line
//   scenes.exe <case> <out.ppm>  draw one case. A process per case keeps function statics from leaking between them.
// visual.py builds this, runs every case and compares the pictures. dev/VISUAL_TESTS.md explains how to add one.
//
// Nothing here reads the game, the clock, the mouse or the keyboard. Terrain is a formula, the design is made with the
// mod's own stake::AddArea / align / bank / proj, and machines are bare positions.
#include "modloader.h"
#include "paper.h"
#include "imgui_internal.h"
#include "../../src/stakeout.h"
#include "../../src/radial.h"
#include "../../src/align.h"
#include "../../src/bank.h"
#include "../../src/proj.h"
#include "../../src/contours.h"
#include "../../src/mapview.h"
#include "../../src/minimap_draw.h"
#include "raster.h"

#include <cstring>
#include <functional>
#include <memory>

// ---- simulated site ----------------------------------------------------------------------------------------------------
static bool Ground(float x, float z, float* y) {
    if (std::fabs(x) > 1024 || std::fabs(z) > 1024) return false;                 // the map's edge
    *y = 20 + 6 * std::sin(x * .02f) + 5 * std::cos(z * .025f) + .015f * x + .5f * std::sin(x * .11f) * std::cos(z * .09f);
    return true;
}
// Broad hills. At the widest zoom the grid samples too coarsely for the ground above.
static bool Hills(float x, float z, float* y) {
    if (std::fabs(x) > 1024 || std::fabs(z) > 1024) return false;
    *y = 40 + 11 * std::sin(x * .0045f + .6f) + 9 * std::cos(z * .0052f) + 3 * std::sin((x + z) * .008f);
    return true;
}

struct Site {
    stake::Design d;
    std::vector<align::Alignment> al;
    std::vector<bank::Surface> banks;
    proj::Projection pj;
    vehicle_markers::Snapshot fleet;
    uint32_t nextId = 1;

    using Points = std::vector<std::pair<double, double>>;
    // lift: metres above the ground at each point
    void Add(int colour, bool pad, const Points& points, double lift) {
        std::vector<stake::Stick> sticks;
        for (auto [x, z] : points) {
            float y = 0; Ground(float(x), float(z), &y);
            y = std::round((y + float(lift)) * 100) / 100;
            sticks.push_back({float(x), float(z), y, y, 0, nextId++});
        }
        stake::AddArea(d, colour, pad, sticks.data(), sticks.size());
    }
    void Fit() {                                                                  // curves, banks and surfaces, as the mod builds them
        for (size_t i = 0; i < d.f.size(); i++)
            if (!d.f[i].pad && d.f[i].pts.size() >= 3) al.push_back(align::Build(d.f[i], i, [](const stake::P&) { return 15.0; }, 5.0));
        for (auto& a : al) banks.push_back(bank::Make(a, 4.0, 20, .67));
        pj = proj::Build(d, banks, 1.0);
    }
    void Machines(const Points& at) { for (auto [x, z] : at) fleet.others.push_back({x, z}); }
};

// A winding haul road, a side road, a yard and a small pad, with machines spread around.
static void Standard(Site& s) {
    Site::Points road, side;
    for (int i = 0; i < 16; i++) road.push_back({-90 + 13.0 * i, 14 * std::sin(i * .7)});
    for (int i = 0; i < 6; i++) side.push_back({-20 + 9.0 * i, -28 - 7.0 * i});
    s.Add(0, false, road, .6);
    s.Add(1, true, {{0, 28}, {42, 28}, {42, 56}, {0, 56}}, -.4);
    s.Add(3, false, side, 1.2);
    s.Add(2, true, {{-62, 30}, {-34, 26}, {-30, 48}, {-58, 54}}, .8);
    s.Fit();
    s.Machines({{-24, 24}, {8, 38}, {30, 46}, {-70, -26}, {62, -14}, {64, 40}, {300, 200}, {-420, 300}, {-10, -52}});
}

// Labels compete for room: close sticks, a small pad inside a road bend, and machines parked together.
static void Clustered(Site& s) {
    Site::Points tight, beside;
    for (int i = 0; i < 18; i++) tight.push_back({-26 + 3.1 * i, 6 * std::sin(i * .9)});
    for (int i = 0; i < 12; i++) beside.push_back({-18 + 3.4 * i, 11 + 2 * std::cos(i * .8)});
    s.Add(0, false, tight, .4);
    s.Add(1, false, beside, .9);
    s.Add(4, true, {{-8, -16}, {-3, -17}, {2, -16}, {3, -12}, {-2, -10}, {-8, -12}}, .2);
    s.Add(6, true, {{10, -18}, {16, -18}, {16, -13}, {10, -13}}, -.3);
    s.Fit();
    s.Machines({{4, 20}, {5, 20.5}, {4.4, 21}, {7, 20}, {7.2, 22}, {9.5, 21}, {-14, -8}, {-13, -8.6}, {-11, -7}, {13, -15.5}, {24, 4}});
}

// ---- cases -------------------------------------------------------------------------------------------------------------
static void Settled(bool ok, const char* why) { if (!ok) { fprintf(stderr, "scene error: %s\n", why); exit(3); } }

struct Rig {
    Site site;
    mapview::MapState st;
    mapview::MapInput in;
    bool open = true;

    explicit Rig(void (*build)(Site&)) {
        build(site);
        in.design = &site.d; in.aligns = &site.al; in.banks = &site.banks; in.liveVehicles = &site.fleet;
        in.surface = &site.pj.d; in.surfaceSig = 1;
        in.exact = [this](size_t f, double x, double z, double* y) { return site.pj.Height(f, x, z, y); };
        in.ground = Ground;
        in.e0 = 1000; in.n0 = 5000; in.roadHalf = 4; in.roadWidth = 6; in.site = 7;
        in.have = true; in.px = 20; in.pz = 14; in.heading = 60; in.headingOk = true;
        st.site = in.site; st.placed = true; st.follow = false;
        // Production fills these grids for a few milliseconds a frame. Fill them whole, so CPU speed cannot matter.
        st.groundMs = st.designMs = 1e9; st.designPerFrame = 1 << 30;
    }
    void View(double x, double z, double ppm) { st.cx = x; st.cz = z; st.ppm = ppm * paper::S(); }
    std::function<void()> Frame() { return [this] { mapview::Draw(st, in, &open); }; }
    void Check() const {
        Settled(open, "the map closed itself");
        Settled(st.ground.w && !st.groundNext.w && !st.designNext.w, "the ground or design grid did not finish");
    }
};

using Run = std::function<void(const std::function<void()>&)>;   // runs a frame until the layout is steady, then keeps the picture
struct Case { const char* name; int w, h; float scale; int language; void (*draw)(const Run&); };

static void Map(const Run& run) {
    Rig r(Standard); r.View(15, 12, 5); r.in.selected = 3;
    run(r.Frame()); r.Check();
}
static void MapClustered(const Run& run) {
    Rig r(Clustered); r.View(3, 1, 13); r.in.px = 20; r.in.pz = 16;
    run(r.Frame()); r.Check();
}
static void MapWide(const Run& run) {                                            // asks past the limit, so the limit is in the picture
    Rig r(Standard); r.View(15, 12, .01); r.in.ground = Hills;
    run(r.Frame()); r.Check();
}
static void MapContours(const Run& run) {                                        // existing, proposed and cut / fill lines over a banded tint
    Rig r(Standard); r.View(5, 22, 7);
    r.st.proposed = r.st.tint = r.st.cfContours = true; r.st.shade = 2;
    r.in.cutSlope = r.in.fillSlope = 2; r.in.slopeReach = 15;
    r.site.fleet.seated = r.site.fleet.directed = true; r.site.fleet.fx = .6f; r.site.fleet.fz = -.8f;
    run(r.Frame()); r.Check();
}
// An unmarked gravel road, a paved one and a sand flat in grass, as the game's cells would give them.
static void MapSatellite(const Run& run) {
    Rig r(Standard); r.View(15, 12, 5); r.in.selected = 3; r.st.satellite = true; r.st.photoRows = 1 << 20;
    r.in.photo = {1200, 1200, -150, -150, .25,
        [](ground_photo::Material* m) {
            const ground_photo::Material all[] = {{"sand", {.88f, .78f, .51f}}, {"gravel", {.56f, .56f, .55f}}, {"asphalt", {.36f, .35f, .34f}}, {"dirt", {.59f, .38f, .28f}}, {"duff", {.36f, .25f, .17f}}};
            std::copy(std::begin(all), std::end(all), m);
            return int(std::size(all));
        },
        [](int row, int stride, int count, ground_photo::Cell* out) {
            const float z = -150 + (row + .5f) * .25f;
            for (int i = 0; i < count; i++) {
                const float x = -150 + (i * stride + .5f) * .25f;
                auto& c = out[i]; c = {0, 3, 3};
                Ground(x, z, &c.y);
                if (std::sin(x * .05f) + std::cos(z * .06f) > .6f) c.material = 4;
                if (std::fabs(z - 48 - 10 * std::sin(x * .04f)) < 4) c = {c.y, 1, 1};
                if (std::fabs(x + 62 + .15f * z) < 5) c = {c.y, 2, 0};
                if (std::hypot(x - 85, z + 40) < 22) c = {c.y, 0, 1};
            }
            return true;
        }};
    run(r.Frame()); r.Check();
    Settled(r.st.photo.whole, "the satellite picture did not finish");
}
static void Minimap(const Run& run) {                                            // every zoom, then the states without a position, heading or design
    Site s; Standard(s);
    run([&] {
        const float k = paper::S();
        int cell = 0;
        auto slip = [&](minimap::Position at, minimap::Scale scale, bool feet, const stake::Design* d, slots::Mask hidden = {}) {
            char id[16]; snprintf(id, sizeof id, "slip%d", cell);
            ImGui::SetNextWindowPos({(12 + cell % 4 * 285) * k, (12 + cell / 4 * 240) * k});
            ImGui::SetNextWindowSize({270 * k, 230 * k});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * k, 6 * k});
            ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration);
            const ImVec2 a = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
            paper::Paper(ImGui::GetWindowDrawList(), a, {a.x + size.x, a.y + size.y});
            minimap::Draw(ImGui::GetWindowDrawList(), 218, at, scale, feet, d, s.al, hidden, true);
            ImGui::End(); ImGui::PopStyleVar();
            cell++;
        };
        const minimap::Position here{true, 20, 14, true, 60};
        minimap::Zoom zoom;
        for (int i = 0; i < 16; i++) zoom.Step(true, false);
        for (int last = 0; zoom.Current().widthM != last; zoom.Step(false, true)) {
            last = zoom.Current().widthM;
            slip(here, zoom.Current(), cell % 2 == 1, &s.d);
        }
        const minimap::Scale usual = minimap::Zoom{}.Current();
        slip({true, 20, 14, false, 0}, usual, false, &s.d);
        slots::Mask roadOff; roadOff.Set(0, true);
        slip(here, usual, false, &s.d, roadOff);
        slip(here, usual, false, nullptr);
        slip({false, 0, 0, false, 0}, usual, false, &s.d);
        Settled(cell <= 12, "the minimap sheet needs more rows");
    });
}

#define BOTH(name, language, draw) {name "-1080", 1920, 1080, 1, language, draw}, {name "-1440", 2560, 1440, 4 / 3.f, language, draw}
static const Case kCases[] = {
    BOTH("map", 0, Map),
    BOTH("map-clustered", 0, MapClustered),
    BOTH("map-wide", 0, MapWide),
    BOTH("map-contours", 0, MapContours),
    BOTH("map-satellite", 0, MapSatellite),
    BOTH("map-zh", 1, Map),
    {"minimap-1080", 1152, 740, 1, 0, Minimap},                                   // a contact sheet at each UI scale
    {"minimap-1440", 1536, 987, 4 / 3.f, 0, Minimap},
};

// ---- harness -----------------------------------------------------------------------------------------------------------
// Stand-ins for the game's faces, in the order visual.py passes them. The last one only covers Chinese.
static bool Fonts(int count, char** files) {
    if (count != 6) return false;
    ImFont* faces[6];
    for (int i = 0; i < 6; i++) if (!(faces[i] = ImGui::GetIO().Fonts->AddFontFromFileTTF(files[i]))) return false;
    paper::fLabel = faces[0]; paper::fBold = faces[1]; paper::fBlack = faces[2]; paper::fMono = faces[3]; paper::fMonoBold = faces[4];
    return true;
}

int main(int argc, char** argv) {
    if (argc == 2 && !strcmp(argv[1], "--list")) { for (auto& c : kCases) puts(c.name); return 0; }
    if (argc < 3) { fprintf(stderr, "scenes --list | <case> <out.ppm> <six fonts>\n"); return 2; }
    const Case* c = nullptr;
    for (auto& each : kCases) if (!strcmp(each.name, argv[1])) c = &each;
    if (!c) { fprintf(stderr, "no case %s\n", argv[1]); return 2; }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {float(c->w), float(c->h)};
    io.DeltaTime = 1 / 60.f;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    if (!Fonts(argc - 3, argv + 3)) { fprintf(stderr, "could not load the fonts\n"); return 2; }
    // What the loader puts around ML_FRAME (paper.h): square corners, ink text, no window background.
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = style.FrameRounding = 0; style.WindowBorderSize = 0;
    style.Colors[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(paper::kInk);
    style.Colors[ImGuiCol_WindowBg] = {0, 0, 0, 0};
    paper::g_k = c->scale;
    l10n::language = c->language;

    raster::Image image(c->w, c->h, {.35f, .35f, .35f, 1});                      // flat grey where the game would be
    std::string error;
    c->draw([&](const std::function<void()>& frame) {
        constexpr int frames = 30;                                               // layout and caches use last frame's sizes
        for (int i = 0; i < frames; i++) {
            ImGui::NewFrame();
            frame();
            ImGui::Render();
            for (ImTextureData* t : ImGui::GetPlatformIO().Textures) if (t->Status != ImTextureStatus_OK) t->SetStatus(ImTextureStatus_OK);
        }
        error = raster::Draw(image, *ImGui::GetDrawData());
    });
    if (error.empty() && !raster::SavePpm(argv[2], image)) error = "could not write the picture";
    if (!error.empty()) { fprintf(stderr, "%s: %s\n", c->name, error.c_str()); return 3; }
    return 0;
}
