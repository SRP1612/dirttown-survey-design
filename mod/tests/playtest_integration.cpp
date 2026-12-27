// Exercise the mod's real edit, snapshot and reset paths with a local array of sticks.
// No game or loader process. The caller supplies an isolated evidence directory.
#include <windows.h>
#define SD_PANEL_FIXTURE
#define SD_N1_TEST_INPUTS
// The fixture supplies key presses and shiftAtPoll explicitly. A real modifier
// held while these tests run must not suppress a simulated edit.
static int fixtureHeld = 0;
static SHORT FixtureKeyState(int vk) { return fixtureHeld && vk == fixtureHeld ? SHORT(0x8000) : 0; }
// Only a message-only window owned by this test may receive a bookmark tap.
static HWND fixtureFocus = nullptr;
static HWND FixtureWindow() { return fixtureFocus; }
#define GetForegroundWindow FixtureWindow
#define GetFocus FixtureWindow
#define GetAsyncKeyState FixtureKeyState
#include "../src/survey_design.cpp"
#undef GetAsyncKeyState
#undef GetFocus
#undef GetForegroundWindow
#include <filesystem>
#include <fstream>
#include <iterator>
#include "panel_fixture_inputs.h"
#include "d6xe_fixture.h"

// Inspect the actual item rectangles and glyphs submitted by the panels.
static std::map<std::string_view,ImRect> panelItems;
static void ObservePanelItem(std::string_view action,const ImRect& rect) { panelItems[action]=rect; }
// Find the submitted child by its label, independent of tab IDs and child order.
static ImGuiWindow* PanelChild(const ImGuiWindow* parent,std::string_view label) {
    if (parent) for (auto* child:parent->DC.ChildWindows)
        if (child->Active && std::string_view(child->Name).find(label)!=std::string_view::npos) return child;
    return nullptr;
}
static bool PanelText(ImGuiWindow* window,const char* text,ImU32 color=0) {
    // Compare UVs and relative glyph positions with an unbroken reference.
    auto* ref=ImGui::GetForegroundDrawList();
    const int first=ref->VtxBuffer.Size;
    ref->AddText({0,0},IM_COL32_WHITE,text);
    const int n=ref->VtxBuffer.Size-first;
    const auto& actual=window->DrawList->VtxBuffer;
    for (int i=0;n && i+n<=actual.Size;i++) {
        const auto origin=actual[i].pos, base=ref->VtxBuffer[first].pos;
        int j=0;
        for (;j<n;j++) {
            const auto& a=actual[i+j]; const auto& b=ref->VtxBuffer[first+j];
            if (a.uv.x!=b.uv.x || a.uv.y!=b.uv.y || (color && a.col!=color) ||
                !window->InnerClipRect.Contains(a.pos) ||
                fabsf((a.pos.x-origin.x)-(b.pos.x-base.x))>1 ||
                fabsf((a.pos.y-origin.y)-(b.pos.y-base.y))>1) break;
        }
        if (j==n) return true;
    }
    return false;
}
// Convert synthetic ranges to public count and capacity fields.
static Area CountedFixture(uint32_t mode, uint32_t next, uintptr_t begin, uintptr_t end, uintptr_t cap) {
    return {mode,next,begin,(end-begin)/sizeof(stake::Stick),(cap-begin)/sizeof(stake::Stick)};
}
static void IgnoreLog(const char*, const char*, ...) {}
static std::filesystem::path accessLog;
static void CaptureAccessLog(const char*, const char* fmt, ...) {
    if (accessLog.empty()) return;
    char line[4096];
    va_list args; va_start(args,fmt);
    const int n=vsnprintf(line,sizeof line,fmt,args);
    va_end(args);
    if (n<0 || n>=sizeof line) std::exit(3);
    std::ofstream out(accessLog,std::ios::app|std::ios::binary);
    out<<line<<"\n"; out.close();
    if (!out) std::exit(3);
}
#define REQUIRE(expr) do { if (!(expr)) { printf("FAIL %d: %s\n", __LINE__, #expr); return 1; } } while (0)
// Only seed an independently produced file, a previous installation, or test evidence.
// Check the complete bytes after close, before the product can consume them.
static std::filesystem::path fixtureBoundary;
static void SeedInput(const std::string& path, std::string block, bool crlf=false, bool append=false) {
    namespace fs=std::filesystem;
    const auto file=fs::path(W(path)).lexically_normal();
    const auto relative=file.lexically_relative(fixtureBoundary);
    auto fail=[&] { fprintf(stderr,"FAIL external fixture input %s\n",path.c_str()); std::exit(1); };
    if (fixtureBoundary.empty() || relative.empty() || relative.is_absolute() || *relative.begin()==L"..") fail();
    fs::create_directories(file.parent_path());
    auto read=[&] {
        std::ifstream in(file,std::ios::binary);
        if (!in) fail();
        std::string actual{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
        if (in.bad()) fail();
        return actual;
    };
    const std::string prefix=append ? read() : std::string{};
    if (crlf) {
        std::string text;
        for (char ch:block) { if (ch=='\n') text+='\r'; text+=ch; }
        block=std::move(text);
    }
    std::ofstream out(file,std::ios::binary | (append ? std::ios::app : std::ios::trunc));
    out.write(block.data(),std::streamsize(block.size()));
    out.close();
    if (!out || read()!=prefix+block) fail();
}
#ifdef SURVEY_CREW_LAB
#include "crew_lab_ui_test.h"
#endif
// The game keeps its stick rules after the eight colours and the mod reads the minimum gap there (MinGap).
// Fake colours need room for it, or that read returns whatever sits next on the stack.
constexpr size_t kGameAreas = (0x448 + sizeof(float) + sizeof(Area) - 1) / sizeof(Area);

// The cut / fill ribbon must stay on every visible part of the road as the view turns and, with the depth test on,
// above ground still left to cut (DT-0306). Runs the real DrawBank against a stand-in ground. No renderer.
static double g_ribbonGround = 10;
static double g_ribbonBumps = 0;                                // height of the bumps on that ground
static float RibbonGround(uintptr_t, float x, float z) {
    return float(g_ribbonGround + g_ribbonBumps * std::sin(5 * x) * std::sin(5 * z));
}
static int TestRibbon() {
    const auto oldGround = dtg::g_ground;
    const auto oldWidth = g_roadWidth;
    auto* oldContext = ImGui::GetCurrentContext();
    auto* context = ImGui::CreateContext();
    ImGui::SetCurrentContext(context);
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr; io.DisplaySize = {1920,1080};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    ImGui::NewFrame();
    dtg::g_ground = reinterpret_cast<decltype(dtg::g_ground)>(&RibbonGround);
    g_roadWidth = 6;
    stake::Feature road{"Road",false,{{0,0,10,1,1},{0,-40,10,2,2},{0,-80,10,3,3}},0};
    const auto al = align::Build(road, 0, [](const stake::P&) { return 10.; }, 6);
    const auto bs = bank::Make(al, 0, 20);
    static uintptr_t site = 0x1000;
    struct Tri { ImVec2 p[3]; };
    auto draw = [&](const View& v, bool depth, std::vector<Tri>* tris, double* low, double* high, bool* red) {
        ++site;                                                 // a new site starts with an empty ground cache
        worlddepth::Builder b(v.e, 0, io.DisplaySize);
        g_worldDepthBuild = depth ? &b : nullptr;
        DrawBank(&b.list, v, site, bs, al, false, 0);
        g_worldDepthBuild = nullptr;
        *low = 1e9; *high = -1e9; *red = false;
        for (int i = 0; i + 2 < b.list.IdxBuffer.Size; i += 3) {
            const auto& first = b.list.VtxBuffer[b.list.IdxBuffer[i]];
            if (first.col >> 24 != 55) continue;                // the fill, not its lines
            Tri t;
            for (int j = 0; j < 3; j++) {
                const int at = b.list.IdxBuffer[i + j];
                t.p[j] = b.list.VtxBuffer[at].pos;
                if (depth && size_t(at) < b.tagged.size()) {        // nothing behind the near plane
                    const auto& w = b.tagged[at].xyz; double cam[3] = {w[0], w[1], w[2]};
                    if (cam[0]*v.f[0] + cam[1]*v.f[1] + cam[2]*v.f[2] < 0.299) return false;
                }
                if (depth) { const double y = b.tagged[at].xyz[1] + v.e[1]; *low = std::min(*low, y); *high = std::max(*high, y); }
            }
            *red |= (first.col & 255) > ((first.col >> 16) & 255);
            tris->push_back(t);
        }
        return !depth || int(b.tagged.size()) == b.list.VtxBuffer.Size;
    };
    auto camera = [&](double x, double yaw, double fov, double pitch = -15, double eye = 13.5) {
        yaw *= 3.14159265358979 / 180;
        pitch *= 3.14159265358979 / 180;
        View v{};
        v.e[0] = x; v.e[1] = eye; v.e[2] = -20;
        v.f[0] = std::sin(yaw) * std::cos(pitch); v.f[1] = std::sin(pitch); v.f[2] = -std::cos(yaw) * std::cos(pitch);
        v.r[0] = std::cos(yaw); v.r[2] = std::sin(yaw);
        v.u[0] = -v.f[1] * v.r[2]; v.u[1] = v.r[2] * v.f[0] - v.r[0] * v.f[2]; v.u[2] = v.f[1] * v.r[0];
        v.t = std::tan(fov * 0.5 * 3.14159265358979 / 180); v.w = 1920; v.h = 1080; v.aspect = v.w / v.h;
        return v;
    };
    double low, high; bool red;
    g_ribbonGround = 9.9;                                       // fill, so both views draw at design height
    int samples = 0;
    for (bool depth : {false, true}) for (double fov : {50., 60.}) for (double x : {0., 2., 4.})
        for (double yaw = -60; yaw <= 60; yaw += 20) {
            const View v = camera(x, yaw, fov);
            std::vector<Tri> tris;
            REQUIRE(draw(v, depth, &tris, &low, &high, &red));
            for (int py = 8; py < 1080; py += 24) for (int px = 8; px < 1920; px += 24) {
                const double cx = (px / v.w * 2 - 1) * v.t * v.aspect, cy = (1 - py / v.h * 2) * v.t;
                double d[3];
                for (int i = 0; i < 3; i++) d[i] = v.f[i] + cx * v.r[i] + cy * v.u[i];
                const double at = d[1] < 0 ? (10 - v.e[1]) / d[1] : -1;
                const double wx = v.e[0] + at * d[0], wz = v.e[2] + at * d[2];
                if (at < 0.4 || at > 60 || std::abs(wx) > 2.9 || wz > -0.1 || wz < -79.9) continue;
                samples++;
                bool hit = false;
                for (const auto& t : tris) {
                    auto side = [&](int a, int b) {
                        return (double(t.p[b].x) - t.p[a].x) * (py - t.p[a].y) - (double(t.p[b].y) - t.p[a].y) * (px - t.p[a].x);
                    };
                    const double a = side(0, 1), b = side(1, 2), c = side(2, 0);
                    if ((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) { hit = true; break; }
                }
                REQUIRE(hit);
            }
        }
    REQUIRE(samples > 10000);
    const View ahead = camera(0, 0, 50);
    for (double cut : {0.0, 0.03, 0.1, 0.3, 2.0}) {             // tint lies on the ground, never under it
        g_ribbonGround = 10 + cut;
        std::vector<Tri> tris;
        REQUIRE(draw(ahead, true, &tris, &low, &high, &red) && !tris.empty());
        REQUIRE(std::fabs(low - (10 + cut + cutfill::kDrapeLift)) < 1e-4 && std::fabs(high - low) < 1e-4);
        REQUIRE(red == (cut >= 0.1));
    }
    g_ribbonGround = 9.5;                                       // fill stays at design height
    std::vector<Tri> tris;
    REQUIRE(draw(ahead, true, &tris, &low, &high, &red) && !tris.empty() && !red);
    REQUIRE(std::fabs(low - 10) < 1e-4 && std::fabs(high - 10) < 1e-4);
    // Rough ground can put opposite corners of a strip behind the eye. That overran the clip buffer (DT-0396).
    g_ribbonGround = 11; g_ribbonBumps = 0.8;
    for (bool depth : {false, true}) for (double pitch : {-15., -40., -65.}) for (double x : {-2., 0.3, 2.})
        for (double yaw = 0; yaw < 360; yaw += 15) {
            const View v = camera(x, yaw, 60, pitch, 12.2);
            REQUIRE(draw(v, depth, &tris, &low, &high, &red));
            for (const auto& t : tris) for (const auto& p : t.p) REQUIRE(std::isfinite(p.x) && std::isfinite(p.y));
        }
    g_ribbonBumps = 0;
    ImGui::EndFrame();
    ImGui::DestroyContext(context);
    ImGui::SetCurrentContext(oldContext);
    dtg::g_ground = oldGround;
    g_roadWidth = oldWidth;
    puts("ribbon coverage and depth: ok");
    return 0;
}

// Exercise the real frame, including access checks before the first preview and
// the later frame that consumes Confirm. No game, renderer or native edit call.
#include "imgui_internal.h"
static int TestGuestBakeMap(MLApi& api, Area* areas, const std::vector<gfn::StickOp>& calls, const char*& setting) {
    auto oldMap = std::move(g_map);
    auto oldDesign = std::move(g_design);
    auto oldAlign = std::move(g_align);
    auto oldBank = std::move(g_bank);
    const auto oldStake = g_stake;
    const auto oldCheck = g_mapWinCheck;
    const bool loaded = g_mapWinLoaded, freeMouse = g_mapFree, curves = g_curves;
    auto oldContext = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(ImGui::CreateContext());
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1920,1080};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    api.PlayerPos = [](uintptr_t, double*) { return 0; };
    g_mapWinLoaded = g_curves = true;
    g_mapWinCheck = UINT64_MAX; // keep the fixture out of map_window.txt
    g_map = {};
    g_map.full = true;
    g_stake = 0;
    stake::Stick road[]={{20,80,10,10,0,1},{25,80,10,10,0,2},{30,80,10,10,0,3}}, pad[24]{};
    areas[0]=CountedFixture(1,4,uintptr_t(road),uintptr_t(road+3),uintptr_t(road+3));
    areas[1]=CountedFixture(1,1,uintptr_t(pad),uintptr_t(pad),uintptr_t(pad+24));
    g_design.f={{"Red road",false,{{20,80,10,1,1},{25,80,10,2,2},{30,80,10,3,3}},0}};
    g_align={align::Build(g_design.f[0],0,[](const stake::P&){return 10.;},5)};
    g_bank={bank::Make(g_align[0],0,20)};
    auto frame = [&] {
        ImGui::NewFrame();
        MapFrame(0, g_hud);
        ImGui::Render();
    };
    auto click = [&](ImGuiWindow* w, const char* label, float bottom, bool expectDisabled=false) {
        if (!w) return false;
        const auto id = w->GetID(label);
        for (float y=w->Pos.y+3; y<bottom; y+=10)
            for (float x=w->Pos.x+3; x<w->Pos.x+w->Size.x; x+=12) {
                io.AddMousePosEvent(x,y); frame();
                if (GImGui->HoveredId != id) continue;
                if (expectDisabled) return bool(GImGui->HoveredIdIsDisabled);
                if (GImGui->HoveredIdIsDisabled) return false;
                io.AddMouseButtonEvent(0,true); frame();
                io.AddMouseButtonEvent(0,false); frame();
                frame();
                return true;
            }
        return false;
    };
    setting = "off"; // A stale INI cannot disable this build.
    g_guestBakeUnresolved = true;
    frame(); frame(); frame();
    auto* window = ImGui::FindWindowByName("##survey_design_map");
    REQUIRE(MapInView() && click(window,"###pads",g_map.canvasMin.y));
    REQUIRE(!GImGui->OpenPopupStack.empty());
    auto* popup = GImGui->OpenPopupStack.back().Window;
    REQUIRE(popup && click(popup,"Bake roadway to game pad",popup->Pos.y+popup->Size.y,true));
    g_guestBakeUnresolved = false;
    frame(); frame();
    REQUIRE(click(popup,"Bake roadway to game pad",popup->Pos.y+popup->Size.y));
    REQUIRE(g_map.gameBake && g_map.gameBake->guestBake && calls.empty());
    g_guestBakeUnresolved = true;
    frame();
    REQUIRE(!g_map.gameBake && !g_guestBakePreview && calls.empty());
    g_guestBakeUnresolved = false;
    frame(); frame();
    REQUIRE(click(window,"###pads",g_map.canvasMin.y));
    REQUIRE(!GImGui->OpenPopupStack.empty());
    popup = GImGui->OpenPopupStack.back().Window;
    REQUIRE(popup && click(popup,"Bake roadway to game pad",popup->Pos.y+popup->Size.y));
    for (int i=0;i<40;++i) frame();
    REQUIRE(g_map.gameBake && g_map.gameBake->guestBake && g_map.gameBake->guestColour==1);
    REQUIRE(calls.empty() && !g_guestBake && MapInView());
    REQUIRE(click(window,"Cancel##cancelGameBake",g_map.canvasMin.y));
    for (int i=0;i<40;++i) { frame(); StepGuestBake(false); }
    REQUIRE(!g_map.gameBake && !g_guestBakePreview && !g_guestBake && calls.empty());
    REQUIRE(click(window,"###pads",g_map.canvasMin.y));
    REQUIRE(!GImGui->OpenPopupStack.empty());
    popup = GImGui->OpenPopupStack.back().Window;
    REQUIRE(popup && click(popup,"Bake roadway to game pad",popup->Pos.y+popup->Size.y));
    for (int i=0;i<40;++i) frame();
    REQUIRE(click(window,"Confirm bake##confirmGameBake1",g_map.canvasMin.y));
    REQUIRE(!g_map.gameBake && g_guestBake && calls.empty());
    StepGuestBake(false);
    REQUIRE(calls.size()==1 && calls[0].kind==gfn::kPlant && calls[0].area==1);
    REQUIRE(g_guestBakeLog.find("colour=1")!=std::string::npos);
    StepGuestBake(true);
    REQUIRE(!g_guestBake && g_guestBakeUnresolved);
    ImGui::DestroyContext();
    ImGui::SetCurrentContext(oldContext);
    g_map=std::move(oldMap); g_design=std::move(oldDesign);
    g_align=std::move(oldAlign); g_bank=std::move(oldBank);
    g_stake=oldStake; g_mapWinCheck=oldCheck; g_mapWinLoaded=loaded;
    g_mapFree=freeMouse; g_curves=curves;
    puts("guest Pads click through MapFrame, preview, confirm and first request: ok");
    return 0;
}

static int TestGuestBakeNative(MLApi& api) {
    static std::vector<gfn::StickOp> calls;
    static const char* setting;
    static bool refuse;
    static int player;
    const auto old = api;
    api.version = 5;
    api.Setting = [](const char*, const char* key, char* out, int n) {
        return setting && !strcmp(key, "experimental guest bake") ? snprintf(out,n,"%s",setting) : 0;
    };
    api.Session = [](int* out) { *out = player >= 0 ? player : 0; return player >= 0 ? 1 : 0; };
    const auto oldEdit = gfn::g_edit;
    static int directCalls;
    directCalls=0;
    gfn::g_edit=[](void*,const void*) { ++directCalls; return true; };
    REQUIRE(!gfn::RequestsAvailable());
    struct Endpoint {
        ~Endpoint() { gfn::mockRequestsEnabled=false; gfn::mockRequest=nullptr; }
    } endpoint;
    gfn::mockRequest=[](const gfn::StickOp& op) {
        calls.push_back(op);
        return !refuse;
    };
    const auto oldAreas = g_areas;
    const bool oldLive = g_live, oldMap = g_mapOpen, oldFrom = g_fromSticks;
    const unsigned oldLocks = g_lockedColours;
    g_live = g_mapOpen = g_fromSticks = true;
    g_lockedColours = 0;
    staging5::fixture::ScopedInputs guestInput;
    std::vector<uint8_t> host(0x18000);
    auto* areas=reinterpret_cast<Area*>(host.data()+0x1650);
    g_areas=uintptr_t(areas);
    const auto savedSite = std::exchange(g_site,uintptr_t(host.data()));
    player = 2;
    staging5::fixture::Load(g_site,g_areas-dtg::g_areasOff,1,2);
    REQUIRE(dtg::Authority(g_site)==staging5::Role::Guest);
    REQUIRE(staging5::PublishedRole()==staging5::Role::Guest);
    REQUIRE(staging5::ConfirmedContext().object==g_site && !dtg::WriteAreas(g_areas));
    *reinterpret_cast<float*>(g_areas + 0x42C) = .02f;
    stake::Stick source[]{ {0,0,2,2,0,1} }, target[3]{};
    const auto road = CountedFixture(1,2,uintptr_t(source),uintptr_t(source+1),uintptr_t(source+1));
    setting = "off";
    {   // Simulate delayed native replication. No callback writes the guest's copy.
        using E = mapview::MapEvent;
        auto saved = g_design;
        const auto selected = g_stake;
        const bool edit = g_map.edit, mapFree = g_mapFree;
        g_map.edit = true;
        g_stake = 0;
        for (int i=0;i<8;++i) areas[i]=CountedFixture(1,1,0,0,0);
        stake::Stick points[4]{{0,0,2,2,0,1},{5,0,2,2,0,2}};
        auto expose = [&](int n, uint32_t next) {
            areas[0]=CountedFixture(1,next,uintptr_t(points),uintptr_t(points+n),uintptr_t(points+4));
            g_design={};
            stake::AddArea(g_design,0,false,points,n);
            guest_edit::Step(false);
        };
        expose(2,3);
        E add{E::Add}; add.area=0; add.x=10; add.z=0; add.y=2;
        namespace mock=staging5::fixture;
        const auto origin=dtg::bound;
        const auto original=std::to_array(points);
        gfn::StickOp plant; plant.kind=gfn::kPlant; plant.x=10; plant.y=2;
        REQUIRE(!gfn::RequestsAvailable() && !guest_edit::RequestEdit(origin,2,plant));
        gfn::mockRequestsEnabled=true;
        REQUIRE(!gfn::Edit(g_areas,plant) && !gfn::Rebuild(g_areas,0) && !gfn::Share(g_areas,0));
        REQUIRE(!PokeMark(0,points,5,150) && !PokeStick(0,points,points[1]));
        const staging5::Pending pending{staging5::Action::Queue,origin};
        REQUIRE(!pending.Current(mock::observed,staging5::PublishedRole()));
        REQUIRE(!CurrentOwner(staging5::Action::Undo,origin) && !CaptureUndoOwner());
        REQUIRE(!directCalls && !memcmp(points,original.data(),sizeof points));
        for (int slot : {0,-1}) {
            player=slot; mock::PublishMockRole(slot==0,0);
            REQUIRE(dtg::Identify(g_site).role==(slot==0 ? staging5::Role::Host : staging5::Role::Solo));
            REQUIRE(!guest_edit::RequestEdit(origin,0,plant) && calls.empty());
            REQUIRE(!guest_edit::RequestEdit(origin,2,plant) && gfn::Edit(g_areas,plant));
        }
        REQUIRE(directCalls==2); directCalls=0;
        player=2; mock::PublishMockRole(1,2);
        auto bad=plant; bad.kind=gfn::kClear;
        REQUIRE(!guest_edit::RequestEdit(origin,2,bad));
        bad=plant; bad.area=8;
        REQUIRE(!guest_edit::RequestEdit(origin,2,bad));
        bad=plant; bad.x=NAN;
        REQUIRE(!guest_edit::RequestEdit(origin,2,bad));
        for (int fault=0;fault<10;++fault) {
            g_map.edit=true;
            MapEdit(add);
            REQUIRE(guest_edit::run && !guest_edit::run->pending);
            if (fault==0) mock::Site(1,3);
            if (fault==1) mock::Site(0,2);
            if (fault==2) mock::scanned=false;
            if (fault==3) ++mock::observed.generation;
            if (fault==4) ++mock::observed.object;
            if (fault==5) { player=3; mock::Site(1,3); }
            if (fault==6) mock::siteRead.readable=false;
            if (fault==7) gfn::mockRequestsEnabled=false;
            if (fault==8) { player=32; mock::Site(1,32); }
            if (fault==9) ++mock::observed.site;
            if (fault!=5 && fault!=7) REQUIRE(CurrentToolAccess().player==-1);
            guest_edit::Step(false);
            REQUIRE(!guest_edit::run && calls.empty() && !g_guestBakeUnresolved);
            mock::observed=origin; mock::scanned=true; player=2;
            gfn::mockRequestsEnabled=true; mock::PublishMockRole(1,2);
        }
        g_map.edit=true;
        const auto oldOnline=mpown::g_online, oldHost=mpown::g_host;
        const int oldPlayer=mpown::g_player;
        auto remote=mpown::g_remote; auto remoteText=mpown::g_remoteText;
        mpown::g_online=true; mpown::g_host=false; mpown::g_player=2;
        owners::Table rules{}; rules.on=true; rules.mask[0]=0;
        REQUIRE(mpown::LiveRules(owners::Serialise(rules)) && !GuestColourAllowed(0,2));
        REQUIRE(!guest_edit::RequestEdit(origin,2,plant) && calls.empty());
        mpown::g_online=oldOnline; mpown::g_host=oldHost; mpown::g_player=oldPlayer;
        mpown::g_remote=remote; mpown::g_remoteText=remoteText;
        MapEdit(add); guest_edit::Step(false);
        REQUIRE(calls.size()==1 && guest_edit::run && guest_edit::run->pending);
        ++mock::observed.generation;
        guest_edit::Step(false); guest_edit::Step(false);
        REQUIRE(!guest_edit::run && g_guestBakeUnresolved && calls.size()==1);
        REQUIRE(!directCalls && !memcmp(points,original.data(),sizeof points));
        mock::observed=origin; g_guestBakeUnresolved=false; g_map.edit=true; calls.clear();
        puts("PASS request default off, independent identity, guest direct denial, solo/host, invalid operations, permissions and stale reply");
        // R1/R2: identity still resolves at reused addresses. Only the old
        // operation's captured owner is stale. Match the exact late plant.
        for (bool sent:{false,true}) {
            MapEdit(add); REQUIRE(guest_edit::run && !guest_edit::run->pending);
            if (sent) {
                guest_edit::Step(false);
                REQUIRE(calls.size()==1 && guest_edit::run && guest_edit::run->pending);
            }
            mock::Load(g_site,g_site,1,2);
            REQUIRE(mock::observed==dtg::bound && dtg::bound.generation!=origin.generation);
            REQUIRE(dtg::Identify(g_site).slot==2 && gfn::RequestOwner(g_site,g_areas,dtg::bound,2));
            REQUIRE(!gfn::RequestOwner(g_site,g_areas,origin,2));
            guest_edit::Step(false);
            REQUIRE(!guest_edit::run && g_guestBakeUnresolved==sent && calls.size()==size_t(sent));
            REQUIRE(!memcmp(points,original.data(),sizeof points));
            if (sent) {
                const auto op=calls.front();
                REQUIRE(op.kind==gfn::kPlant && op.area==0);
                points[2]={op.x,op.z,op.y,op.y,0,3}; expose(3,4);
                guest_edit::Step(false);
                REQUIRE(g_guestBakeUnresolved && !guest_edit::run && calls.size()==1 && !directCalls);
                REQUIRE(g_undo.Empty() && g_redo.Empty() && !guest_edit::history);
                points[2]=original[2]; expose(2,3);
            }
            mock::observed=dtg::bound=origin; mock::PublishMockRole(1,2);
            g_guestBakeUnresolved=false; calls.clear(); g_map.edit=true;
        }
        puts("PASS valid Guest 2 reused addresses, stale edit before send and pending, exact late copy ignored");
        {
            guest_edit::Local previous;
            const auto priorFile=g_radiiFile;
            g_radiiFile=U8((fixtureBoundary/L"guest_curve_radii.txt").c_str());
            const auto file=BankFile(g_radiiFile);
            SeedInput(file,"width 0 1 1 7\nwidth 0 2 2 7\n");
            const auto before=FileHashRaw(file);
            REQUIRE(!before.empty() && !g_asyncIo.load());
            E width{E::WholeRoadWidth}; width.refs={{0,1}}; width.value="4";
            auto current=[&] { return DefaultWidth(g_design.f.front()); };
            for (int transition=0;transition<3;transition++) {
                g_roadWidths.clear(); ReadBank(g_radiiFile);
                REQUIRE(current()==7 && guest_edit::owner<0);
                g_map.edit=true; g_historyOwner=origin;
                g_undo.Push({Was{0,0,points[0]}},"prior undo");
                g_redo.Push({Was{0,0,points[1]}},"prior redo");
                MapEdit(width);
                REQUIRE(current()==4 && guest_edit::owner==2 && !g_historyOwner.Known());
                REQUIRE(g_undo.Size()==1 && g_redo.Empty());
                MapEdit(E{E::Undo});
                REQUIRE(current()==7 && g_undo.Empty() && g_redo.Size()==1);
                MapEdit(E{E::Redo});
                REQUIRE(current()==4 && g_undo.Size()==1 && g_redo.Empty() && calls.empty());
                if (!transition) { player=0; mock::PublishMockRole(1,0); }
                else mock::Load(g_site,g_site,1,2);
                guest_edit::CheckRole();
                REQUIRE(!guest_edit::prior && guest_edit::owner<0 && !guest_edit::history);
                if (!transition) {
                    REQUIRE(current()==7 && g_historyOwner==origin && g_undo.TopLabel()=="prior undo" &&
                            g_redo.TopLabel()=="prior redo");
                } else {
                    REQUIRE(g_undo.Empty() && g_redo.Empty() && !g_historyOwner.Known());
                    REQUIRE(g_roadWidths.empty() && !guest_edit::suspended);
                    if (transition==2) {
                        mock::observed=dtg::bound=origin; mock::PublishMockRole(1,2);
                        guest_edit::CheckRole();
                    }
                    REQUIRE(g_roadWidths.empty());
                    SaveBank();
                    printf("R6 generation return=%d width before reload=%g\n",transition==2,current());
                    REQUIRE(FileHashRaw(file)==before && !Exists(file+".tmp"));
                    g_roadWidths.clear(); ReadBank(g_radiiFile);
                    REQUIRE(current()==7 && guest_edit::owner<0 && !guest_edit::prior);
                }
                REQUIRE(FileHashRaw(file)==before && !directCalls && calls.empty());
                guest_edit::Forget(); player=2; mock::observed=dtg::bound=origin; mock::PublishMockRole(1,2);
            }
            // R6: no manual bank reload from the loss of evidence through
            // promotion, disk commit or Save As. Keep all paths synthetic.
            const auto settingsBefore=api.Setting;
            static std::string root;
            root=U8((fixtureBoundary/L"guest-return").c_str());
            api.Setting=[](const char*,const char* key,char* out,int n) {
                return !strcmp(key,"output folder") ? snprintf(out,n,"%s",root.c_str()) : 0;
            };
            const auto siteBefore=g_atSite, saveBefore=g_atSave;
            const auto namesBefore=g_names;
            const auto nameSite=g_namesSite, nameSave=g_namesSave;
            const bool soloBefore=g_saveSolo;
            g_saveSolo=false;
            for (int next:{0,-1}) {
                g_atSite="mock-map"; g_atSave=next ? "solo" : "host";
                g_radiiFile=SaveFile("_curve_radii.txt");
                const auto bank=BankFile(g_radiiFile);
                SeedInput(bank,"width 0 1 1 7\nwidth 0 2 2 7\n",true);
                const auto priorHash=FileHashRaw(bank);
                g_roadWidths.clear(); ReadBank(g_radiiFile);
                REQUIRE(current()==7 && !priorHash.empty());
                g_historyOwner=origin;
                g_undo.Push({Was{0,0,points[0]}},"local before");
                g_map.edit=true; MapEdit(width);
                REQUIRE(current()==4 && guest_edit::owner==2);
                mock::observed={}; mock::PublishMockRole(); guest_edit::CheckRole();
                REQUIRE(g_undo.Empty() && g_redo.Empty() && !g_historyOwner.Known());
                mock::observed=origin; player=next; mock::PublishMockRole(next==0,0);
                guest_edit::CheckRole();
                SaveBank(); REQUIRE(g_saveQ.Flush(5000));
                printf("R6 return online=%d width=%g original=%d undo=%zu\n",int(next==0),current(),
                       int(FileHashRaw(bank)==priorHash),g_undo.Size());
                REQUIRE(current()==7 && FileHashRaw(bank)==priorHash);
                REQUIRE(g_historyOwner==origin && g_undo.TopLabel()=="local before" && g_redo.Empty());
                CarrySave(g_atSave+"_copy",true);
                REQUIRE(current()==7 && FileHashRaw(BankFile(g_radiiFile))==priorHash && FileHashRaw(bank)==priorHash);
                guest_edit::Forget(); player=2; mock::PublishMockRole(1,2);
            }
            const auto oldLocks=g_lockedColours;
            const auto localAreas=g_areas;
            auto guest=[&] { player=2; mock::observed=dtg::bound=origin; mock::PublishMockRole(1,2); };
            auto promote=[&](int slot) { player=slot; mock::PublishMockRole(slot==0,0); };
            for (int mode=0;mode<5;++mode) {
                guest(); g_atSite="mock-map"; g_atSave="gap"+std::to_string(mode);
                g_radiiFile=SaveFile("_curve_radii.txt");
                const auto bank=BankFile(g_radiiFile), scratch=bank+".scratch", extra=bank+".extra";
                SeedInput(bank,"width 0 1 1 7\nwidth 0 2 2 7\n",true); SeedInput(scratch,"old");
                const auto bankHash=FileHashRaw(bank), scratchHash=FileHashRaw(scratch);
                g_roadWidths.clear(); ReadBank(g_radiiFile);
                g_undo.Push({Was{0,0,points[0]}},"saved Undo");
                g_redo.Push({Was{0,0,points[1]}},"saved Redo");
                g_historyOwner=origin;
                g_radius[52]=10; g_bankE[52]=3; g_gradeM[52]=5; g_gradeRadiusM[52]=6;
                g_loops.on[7]=true; g_loops.ids[7]={1,2,3}; g_roadPaths.col[7].manual=true;
                g_stretches={{7,1,2,1,"prior",false,{{1,1,0,0},{2,1,0,3}}}};
                g_map.edit=true; MapEdit(width); REQUIRE(current()==4 && guest_edit::PrivateValues());
                g_radius.clear(); g_bankE.clear(); g_gradeM.clear(); g_gradeRadiusM.clear();
                g_loops={}; g_roadPaths={}; g_stretches.clear();
                auto denied=[&] {
                    const auto before=g_saveQ.GetStats(); const auto slot=g_atSave;
                    for (bool async:{false,true}) {
                        g_asyncIo=async;
                        SaveBank(); PutFile(extra,"private",false,scratch); RemoveFile(bank);
                        CarrySave("unverified",true);
                    }
                    g_asyncIo=false;
                    return g_saveQ.Flush(5000) && g_saveQ.GetStats().pushed==before.pushed &&
                           !Exists(extra) && FileHashRaw(scratch)==scratchHash && FileHashRaw(bank)==bankHash && g_atSave==slot;
                };
                // Role flipped after CheckRole, with the guest geometry still live.
                promote(0); REQUIRE(denied()); guest();
                if (mode) { mock::observed={}; mock::PublishMockRole(); guest_edit::CheckRole(); }
                g_areas=0; guest_edit::CheckRole(); REQUIRE(guest_edit::suspended && denied());
                guest(); guest_edit::CheckRole();
                REQUIRE(guest_edit::suspended && g_undo.Empty() && g_redo.Empty());
                { guest_edit::Action unavailable; REQUIRE(!unavailable.Begin()); }
                promote(mode%2 ? -1 : 0); guest_edit::CheckRole(); REQUIRE(guest_edit::suspended && denied());
                g_areas=localAreas;
                if (mode==4) {
                    mock::Load(g_site,g_site,1,0); guest_edit::CheckRole();
                    REQUIRE(!guest_edit::PrivateValues() && g_roadWidths.empty() && g_undo.Empty() && g_redo.Empty());
                    REQUIRE(g_radius.empty() && g_stretches.empty() && !g_loops.on[7] && !g_roadPaths.col[7].manual);
                } else {
                    if (mode==2) { guest(); guest_edit::CheckRole(); REQUIRE(current()==7); promote(0); }
                    guest_edit::CheckRole();
                    REQUIRE(!guest_edit::PrivateValues() && current()==7 && g_historyOwner==origin);
                    REQUIRE(g_undo.TopLabel()=="saved Undo" && g_redo.TopLabel()=="saved Redo");
                    REQUIRE(g_radius.at(52)==10 && g_bankE.at(52)==3 && g_gradeM.at(52)==5 && g_gradeRadiusM.at(52)==6);
                    REQUIRE(g_loops.on[7] && g_roadPaths.col[7].manual && g_stretches.size()==1);
                    g_bankE.clear(); g_gradeM.clear(); g_gradeRadiusM.clear();
                    g_asyncIo=true; SaveBank(); PutFile(extra,"authorized",false,scratch);
                    REQUIRE(g_saveQ.Flush(5000) && Exists(extra) && !Exists(scratch) && FileHashRaw(bank)==bankHash);
                    g_asyncIo=false;
                }
                guest_edit::Forget(); g_radius.clear(); g_loops={}; g_roadPaths={}; g_stretches.clear();
            }
            puts("PASS F1/F4 missing areas, gaps, re-entry, other owner, metadata, Undo/Redo and private write refusal");
            // Colour-only gestures do not need a previous guest stake edit.
            guest(); g_namesSite=g_atSite="mock-map"; g_namesSave=g_atSave="colours";
            g_radiiFile=SaveFile("_curve_radii.txt"); g_names={}; g_names[1]="Original"; g_lockedColours=8;
            const auto names=SaveFile("_names.txt"), locks=SaveFile("_locks.txt");
            SeedInput(names,design_names::Serialize(g_names)); SeedInput(locks,colour_locks::Serialize(g_lockedColours));
            const auto namesHash=FileHashRaw(names), locksHash=FileHashRaw(locks);
            E rename{E::NameColour}; rename.area=1; rename.name="Visiting";
            E lock{E::LockColour}; lock.area=2;
            REQUIRE(!guest_edit::PrivateValues()); MapEdit(rename); MapEdit(lock);
            REQUIRE(g_names[1]=="Visiting" && g_lockedColours==12 && guest_edit::PrivateValues());
            promote(0); SaveNames(); SaveLocks();
            REQUIRE(FileHashRaw(names)==namesHash && FileHashRaw(locks)==locksHash);
            guest_edit::CheckRole(); REQUIRE(g_names[1]=="Original" && g_lockedColours==8);
            CarrySave("colourcopy",true); REQUIRE(g_atSave=="colourcopy");
            REQUIRE(FileHashRaw(SaveFile("_names.txt"))==namesHash && FileHashRaw(SaveFile("_locks.txt"))==locksHash);
            REQUIRE(FileHashRaw(names)==namesHash && FileHashRaw(locks)==locksHash);
            g_lockedColours=oldLocks; guest(); g_map.edit=true;
            puts("PASS F3 guest-only colour and lock, promotion and carried files");
            g_saveSolo=soloBefore; g_atSite=siteBefore; g_atSave=saveBefore;
            g_names=namesBefore; g_namesSite=nameSite; g_namesSave=nameSave;
            api.Setting=settingsBefore;
            puts("PASS R6 prior bank and history restored for Host and Solo, Save As retained width 7");
            previous.Swap(); g_radiiFile=priorFile; g_map.edit=true;
            puts("PASS private width Undo/Redo, same-owner host restoration, generation and return, unchanged bank bytes and reload");
        }
        const auto preMoveWidths=g_roadWidths;
        MapEdit(add);
        REQUIRE(calls.empty() && areas[0].next==3 && Guest() && !CanEdit());
        printf("Guest fixture player=%d toolPlayer=%d requests=%d active=%d\n",player,CurrentToolAccess().player,int(ToolAccess::kGuestStakeRequests),int(bool(guest_edit::run)));
        REQUIRE(bool(guest_edit::run)==ToolAccess::kGuestStakeRequests);
        if (ToolAccess::kGuestStakeRequests) {
            REQUIRE(g_undo.Empty() && GuestBakePlayer()<0);
            for (int i=0;i<4;++i) guest_edit::Step(false);
            MapEdit(add);
            REQUIRE(calls.size()==1 && calls.back().kind==gfn::kPlant && g_undo.Empty());
            points[2]={10,0,2,2,0,3};
            guest_edit::run->sent-=9000;                       // a freeze: the copy is here, the wait is over
            expose(3,4);
            REQUIRE(!guest_edit::run && g_undo.Size()==1 && !g_guestBakeUnresolved);
            MapEdit(E{E::Undo});
            guest_edit::Step(false);
            REQUIRE(calls.size()==2 && calls.back().kind==gfn::kPull && calls.back().id==3);
            expose(2,4);
            REQUIRE(!guest_edit::run && g_undo.Empty() && g_redo.Size()==1);
            REQUIRE(ApplyTypedHeight(0,2,2,2.1) && points[1].mark==2);
            guest_edit::Step(false);
            REQUIRE(calls.size()==3 && calls.back().kind==gfn::kSteps && calls.back().id==2 && calls.back().steps==5);
            points[1].steps=5; points[1].mark=2.1f;
            expose(2,4);
            REQUIRE(!guest_edit::run && g_undo.Size()==1);
            E width{E::WholeRoadWidth}; width.refs={{0,1}}; width.value="4";
            MapEdit(width);
            REQUIRE(!guest_edit::run && calls.size()==3 && DefaultWidth(g_design.f.front())==4);
            E move{E::Move}; move.stake=independent::Index(g_design,{0,1}); move.z=0; move.y=NAN;
            move.x=.1;
            MapEdit(move);
            REQUIRE(!guest_edit::run && points[0].x==0 && calls.size()==3);
            move.x=-3;
            MapEdit(move);
            guest_edit::Step(false);
            guest_edit::Step(false);
            REQUIRE(calls.size()==4 && calls.back().kind==gfn::kPlant && points[0].x==0);
            points[2]={-3,0,2,2,0,4}; expose(3,5);
            guest_edit::Step(false);
            REQUIRE(calls.size()==5 && calls.back().kind==gfn::kPull && calls.back().id==1);
            points[0]=points[1]; points[1]=points[2]; expose(2,5);
            REQUIRE(!guest_edit::run && g_pickId==4 && !g_undo.Empty());
            REQUIRE(g_undo.At(g_undo.Size()-1).front().old.id==4);
            const auto moveAreas=g_areas;
            REQUIRE(g_roadWidths!=preMoveWidths && points[1].x==-3 && points[1].id==4);
            REQUIRE(guest_edit::LocalColour());
            const auto oldName=g_names[1]; g_names[1]="Gap";
            const auto oldMask=g_lockedColours; g_lockedColours=8;
            g_areas=0; guest_edit::CheckRole(); guest_edit::CheckRole();
            REQUIRE(guest_edit::suspended && g_undo.Empty() && g_redo.Empty());
            g_areas=moveAreas; guest_edit::CheckRole();
            REQUIRE(!guest_edit::suspended && g_roadWidths==preMoveWidths && g_undo.Empty() && g_redo.Empty());
            REQUIRE(g_names[1]=="Gap" && g_lockedColours==8 && points[1].x==-3 && points[1].id==4 && calls.size()==5);
            g_names[1]=oldName; g_lockedColours=oldMask; g_map.edit=true;
            puts("PASS accepted Guest move through two misses, private road settings reset, names and locks retained");
            MapEdit(add);
            g_lockedColours=1;
            guest_edit::Step(false);
            REQUIRE(!guest_edit::run && calls.size()==5);
            g_lockedColours=0;
            MapEdit(add);
            points[0].x+=1;
            guest_edit::Step(false);
            REQUIRE(!guest_edit::run && calls.size()==5);
            refuse=true;
            MapEdit(add);
            guest_edit::Step(false);
            REQUIRE(!guest_edit::run && calls.size()==6 && !g_guestBakeUnresolved);
            refuse=false;
            MapEdit(add);
            guest_edit::Step(false);
            REQUIRE(calls.size()==7 && guest_edit::run && guest_edit::run->pending);
            guest_edit::run->sent-=8000;                       // no copy at all still times out
            guest_edit::Step(false);
            REQUIRE(!guest_edit::run && calls.size()==7 && g_guestBakeUnresolved);
            g_guestBakeUnresolved=false;
            MapEdit(add);
            guest_edit::Step(false);
            REQUIRE(calls.size()==8 && guest_edit::run && guest_edit::run->pending);
            player=0; staging5::fixture::PublishMockRole(1,0);
            guest_edit::Step(false);
            REQUIRE(!guest_edit::run && calls.size()==8 && g_guestBakeUnresolved);
            player=2; staging5::fixture::PublishMockRole(1,2);
            g_map.edit=true;
            MapEdit(add);
            REQUIRE(!guest_edit::run);
            g_guestBakeUnresolved=false;
        }
        calls.clear();
        g_design=std::move(saved); g_stake=selected; g_map.edit=edit; g_mapFree=mapFree;
    }
    if (!ToolAccess::kGuestStakeRequests) {
        setting = "on";
        REQUIRE(GuestBakePlayer() < 0 && !CanEdit() && calls.empty());
        api = old;
        g_site = savedSite;
        gfn::g_edit = oldEdit; g_areas = oldAreas; g_lockedColours = oldLocks;
        g_live = oldLive; g_mapOpen = oldMap; g_fromSticks = oldFrom;
        puts("disabled guest policy rejects legacy On: ok");
        return 0;
    }
    // Legacy settings cannot override the build policy.
    REQUIRE(GuestBakePlayer() == (ToolAccess::kGuestStakeRequests ? 2 : -1) && !CanEdit());
    setting = nullptr;
    for (int i=0;i<60;++i) StepGuestBake(false);
    REQUIRE(!g_guestBake && calls.empty());
    for (int i=0;i<8;++i) areas[i] = road;
    REQUIRE(GuestBakeColour(player) == -1 && calls.empty());
    auto begin = [&](bool pad) {
        calls.clear();
        g_guestBakeUnresolved = false;
        refuse = false;
        areas[0] = road;
        areas[1] = CountedFixture(pad ? 0u : 1u, 1, uintptr_t(target), uintptr_t(target), uintptr_t(target+3));
        g_guestBake = GuestBakeRun{{}, {}, g_areas, g_atSite, g_atSave, 2, 1, 0};
        auto& run = *g_guestBake;
        run.progress.plan = {{10,5,2},{20,5,3}};
        run.initialNext=areas[1].next;
        run.sourceNext=areas[0].next;
        run.progress.initialPad = pad;
        Area view[8]{};
        if (!AreasAt(g_areas,view) || !ReadGuestBakeGroup(view[0],run.source)) std::abort();
    };
    auto reply = [&](size_t i) {
        const auto op = calls.back();
        target[i] = {op.x,op.z,op.y,op.y,0,uint32_t(i+1)};
        areas[1].next = uint32_t(i+2);
        areas[1].e = i+1;
    };
    begin(false);
    ++staging5::fixture::observed.generation;
    StepGuestBake(false);
    REQUIRE(calls.empty() && !g_guestBake);
    staging5::fixture::observed=dtg::bound;
    begin(false); StepGuestBake(false);
    REQUIRE(calls.size()==1 && g_guestBake && g_guestBake->progress.pending);
    reply(0); ++staging5::fixture::observed.generation;
    StepGuestBake(false); StepGuestBake(false);
    REQUIRE(!g_guestBake && g_guestBakeUnresolved && calls.size()==1);
    staging5::fixture::observed=dtg::bound;
    for (bool sent:{false,true}) {
        begin(false);
        const auto savedOwner=dtg::bound;
        if (sent) { StepGuestBake(false); REQUIRE(g_guestBake && g_guestBake->progress.pending && calls.size()==1); }
        staging5::fixture::Load(g_site,g_site,1,2);
        REQUIRE(dtg::Identify(g_site).slot==2 && dtg::bound==staging5::fixture::observed);
        REQUIRE(gfn::RequestOwner(g_site,g_areas,dtg::bound,2) && !gfn::RequestOwner(g_site,g_areas,savedOwner,2));
        if (sent) reply(0);
        StepGuestBake(false); StepGuestBake(false);
        REQUIRE(!g_guestBake && calls.size()==size_t(sent) && g_guestBakeUnresolved==sent);
        REQUIRE(!strstr(g_hud.msg,"Pad observed"));
        staging5::fixture::observed=dtg::bound=savedOwner;
        staging5::fixture::PublishMockRole(1,2);
    }
    puts("PASS stale bake before send and pending with matching reply in a valid new Guest 2 generation");
    for (bool pad : {false,true}) {
        begin(pad);
        REQUIRE(GuestBakeColour(player)==1);
        StepGuestBake(false);
        REQUIRE(calls.size()==1 && calls[0].kind==gfn::kPlant);
        StepGuestBake(false);
        REQUIRE(calls.size()==1);
        reply(0);
        StepGuestBake(false);
        REQUIRE(calls.size()==1 && g_guestBake->progress.confirmed.size()==1);
        StepGuestBake(false);
        REQUIRE(calls.size()==2 && calls[1].kind==gfn::kPlant);
        reply(1);
        StepGuestBake(false);
        REQUIRE(calls.size()==2 && g_guestBake);
        StepGuestBake(false);
        if (!pad) {
            REQUIRE(calls.size()==3 && calls.back().kind==gfn::kMode && g_guestBake);
            StepGuestBake(false);
            REQUIRE(calls.size()==3 && g_guestBake);
            areas[1].mode=0;
            StepGuestBake(false);
        }
        REQUIRE(!g_guestBake && strstr(g_hud.msg,"Pad observed"));
    }
    for (int fault=0;fault<8;++fault) {
        begin(false);
        if (fault==0) refuse=true;
        StepGuestBake(false);
        REQUIRE(calls.size()==1);
        if (fault==1) { reply(0); target[0].z+=1; }
        if (fault==2) { player=0; staging5::fixture::PublishMockRole(1,0); }
        const auto save=g_atSave;
        if (fault==3) g_atSave += "_different";
        if (fault==4) g_guestBake->progress.submitted = GetTickCount64()-8000;
        if (fault==5) g_mapOpen=false;
        if (fault==6) { player=-1; staging5::fixture::PublishMockRole(0,0); }
        if (fault!=0) StepGuestBake(fault==7);
        REQUIRE(!g_guestBake && calls.size()==1 && !strstr(g_hud.msg,"Pad observed"));
        g_atSave=save;
        player=2; staging5::fixture::PublishMockRole(1,2);
        g_mapOpen=true;
    }
    {   // a freeze longer than the wait: copies already here still count
        begin(false);
        StepGuestBake(false);
        for (size_t i=0;i<2;++i) {
            reply(i);
            g_guestBake->progress.submitted -= 9000;
            StepGuestBake(false);
            REQUIRE(g_guestBake && g_guestBake->progress.confirmed.size()==i+1);
            StepGuestBake(false);
        }
        REQUIRE(calls.size()==3 && calls.back().kind==gfn::kMode);
        areas[1].mode=0;
        g_guestBake->progress.submitted -= 9000;
        StepGuestBake(false);
        REQUIRE(!g_guestBake && !g_guestBakeUnresolved && strstr(g_hud.msg,"Pad observed"));
    }
    for (bool foreign : {false,true}) {
        begin(false);
        StepGuestBake(false);
        reply(0);
        StepGuestBake(false);
        StepGuestBake(false);
        REQUIRE(calls.size()==2);
        reply(1);
        if (foreign) {
            target[2] = {30,5,3,3,0,3};
            areas[1].next = 4;
            areas[1].e = 3;
            StepGuestBake(false);
            REQUIRE(!g_guestBake && calls.size()==2 && strstr(g_hud.msg,"Conflict"));
        } else {
            StepGuestBake(false);
            StepGuestBake(false);
            REQUIRE(g_guestBake && calls.size()==3 && calls.back().kind==gfn::kMode);
            g_guestBake->progress.submitted = GetTickCount64()-8000;
            StepGuestBake(false);
            REQUIRE(!g_guestBake && calls.size()==3 && strstr(g_hud.msg,"Outcome unknown"));
        }
        REQUIRE(g_guestBakeUnresolved && GuestBakePlayer() < 0);
        StepGuestBake(false);
        REQUIRE(calls.size()==(foreign ? 2u : 3u));
    }
    g_guestBakeUnresolved = false;
    calls.clear();
    REQUIRE(TestRibbon() == 0);
    REQUIRE(TestGuestBakeMap(api, areas, calls, setting)==0);
    REQUIRE(directCalls==0);
    g_guestBakeUnresolved = false;
    api = old;
    g_site = savedSite;
    gfn::g_edit = oldEdit; g_areas = oldAreas; g_lockedColours = oldLocks;
    g_live = oldLive; g_mapOpen = oldMap; g_fromSticks = oldFrom;
    puts("native guest bake requests, delayed copies, mode and interruption: ok");
    return 0;
}

// Keep simulated public areas inside their object. The real access rules and
// operations consume the counted headers, including after simulated game edits.
struct NativeCase {
    // A simulated load owns its history. Preserve the enclosing case intact.
    staging5::Context priorOwner;
    undo::Stack priorUndo,priorRedo;
    staging5::fixture::ScopedInputs inputs;
    MLApi& api;
    MLApi saved;
    uintptr_t prior=g_site;
    std::vector<unsigned char> image=std::vector<unsigned char>(0x18000);
    explicit NativeCase(MLApi& a) : api(a), saved(a) {
        priorOwner=std::exchange(g_historyOwner,staging5::Context{});
        std::swap(g_undo,priorUndo); std::swap(g_redo,priorRedo);
        api.version=5;
        api.Session=staging5::fixture::Solo;
        dtg::g_ml=&api;
        g_site=uintptr_t(image.data());
        staging5::fixture::Load(g_site,g_site,0,0);
    }
    unsigned char* Bytes() { return image.data()+0x1650; }
    ~NativeCase() {
        g_historyOwner=std::move(priorOwner);
        std::swap(g_undo,priorUndo); std::swap(g_redo,priorRedo);
        api=saved; g_site=prior;
    }
};

static int TestRoadGrade(MLApi& api, const std::string& scratch) {
    const std::string previousRadiiFile = g_radiiFile;
    g_radiiFile = scratch + "\\mixed-road-fixture.txt";
    // One colour with a trunk, a two-stick branch tied to #1 and an unlinked
    // stick. Physical storage, road order and click order are all different.
    NativeCase activeCase(api);
    auto* areas=reinterpret_cast<Area*>(activeCase.Bytes());
    for (int i=0;i<8;++i) areas[i].next=1;
    const float heightStep=.02f;
    memcpy(activeCase.Bytes()+0x42c,&heightStep,sizeof heightStep);
    stake::Stick road[] = {{3,4,11.125f,11.125f,0,1}, {9,12,12.125f,12.125f,0,2}, {0,0,10.125f,10.125f,0,3},
                           {16,8,17.125f,17.125f,0,4}, {13,4,13.125f,13.125f,0,5}, {48,0,21,21,0,6}};
    stake::Stick other[] = {{0,0,23,23,0,1}, {3,4,27,27,0,2}};
    areas[0] = CountedFixture(1,7,uintptr_t(road),uintptr_t(road+6),uintptr_t(road+6));
    areas[1] = CountedFixture(1,3,uintptr_t(other),uintptr_t(other+2),uintptr_t(other+2));
    g_areas = uintptr_t(areas); g_live = true;
    auto& path = g_roadPaths.col[0];
    path = {true, {{{3,1,2}}, {{5,4}, false, 1}}, {6}};
    auto refresh = [&]() { g_liveSig = 0; return LiveSticks(&g_design, &g_liveSig); };
    REQUIRE(refresh() && g_design.f.size() == 4 && g_design.f[1].tieStartId == 1);
    const auto original = std::to_array(road);
    const auto untouched = std::to_array(other);
    auto restored = [&]() {
        return !memcmp(road, original.data(), sizeof road) && !memcmp(other, untouched.data(), sizeof other);
    };
    mapview::MapEvent grade{mapview::MapEvent::RoadGrade};
    grade.refs = {{0,2},{0,3},{0,1}}; grade.y = 2;
    MapEdit(grade);
    REQUIRE(g_undo.Size() == 1 && g_undo.At(0).size() == 2 && road[0].steps == -45 && road[1].steps == -85);
    REQUIRE(std::abs(road[0].mark - 10.225) < 1e-5 && std::abs(road[1].mark - 10.425) < 1e-5);
    REQUIRE(!memcmp(road+2, original.data()+2, sizeof(road[0])*4) && !memcmp(other, untouched.data(), sizeof other));
    Undo(); REQUIRE(restored());
    Redo(); REQUIRE(road[0].steps == -45 && road[1].steps == -85);
    Undo(); REQUIRE(restored());
    grade.refs = {{0,4},{0,5}}; grade.y = -2;
    MapEdit(grade);
    REQUIRE(g_undo.Size() == 1 && g_undo.At(0).size() == 1 && std::abs(road[3].mark - 13.025) < 1e-5);
    REQUIRE(!memcmp(road, original.data(), sizeof(road[0])*3) && !memcmp(road+4, original.data()+4, sizeof(road[0])*2));
    Undo(); REQUIRE(restored());
    auto valid = [&](size_t fi, bool split) {
        undo::Step snapshot;
        return LiveRoad(g_design.f[fi], snapshot, split);
    };
    auto refused = [&]() {
        auto before = std::to_array(road);
        MapEdit(grade);
        return g_undo.Empty() && !memcmp(road, before.data(), sizeof road) && !memcmp(other, untouched.data(), sizeof other);
    };
    REQUIRE(valid(0, false) && valid(1, false) && !valid(2, false));
    REQUIRE(!valid(0, true) && !valid(1, true)); // Split still requires every stick in the colour
    mapview::MapEvent branchSplit{mapview::MapEvent::SplitRoad}; branchSplit.refs = {{0,5},{0,4}}; branchSplit.area = 2;
    MapEdit(branchSplit);
    REQUIRE(g_undo.Empty() && restored() && strstr(g_hud.msg, "Manual path") != nullptr);
    grade.refs = {{0,1},{1,2}}; REQUIRE(refused()); // same IDs in another colour
    grade.refs = {{0,1},{0,5}}; REQUIRE(refused()); // a tie does not make a shared physical point
    grade.refs = {{0,3},{0,1}};
    g_lockedColours = 1; REQUIRE(refused()); g_lockedColours = 0;
    // Loop must not create a competing per-colour order over an active manual path.
    const auto oldPath = path;
    const size_t beforeLoopUndo = g_undo.Size();
    for (size_t fi : {size_t(0), size_t(1), size_t(2)}) { // trunk, tied branch, unlinked
        LoopKey(g_design.f[fi], g_design.f[fi].pts[0], false);
        REQUIRE(!g_loops.on[0] && g_undo.Size() == beforeLoopUndo && path == oldPath);
        REQUIRE(strstr(g_hud.msg, "Manual path") != nullptr);
    }
    LoopKey(g_design.f[0], g_design.f[0].pts[0], true);
    REQUIRE(!g_loops.on[0] && g_undo.Size() == beforeLoopUndo && path == oldPath);
    // A save may already contain both forms of metadata. Manual path takes
    // precedence in the visible design: a valid open chain remains gradeable.
    g_loops.on[0] = true; g_loops.ids[0] = {3,1,2}; REQUIRE(refresh());
    REQUIRE(valid(0, false) && !valid(0, true));
    MapEdit(grade);
    REQUIRE(g_undo.Size() == 1 && road[0].steps == -55);
    Undo(); REQUIRE(restored());
    grade.refs = {{0,4},{0,5}}; // the tied branch is still its own editable chain
    MapEdit(grade);
    REQUIRE(g_undo.Size() == 1 && std::abs(road[3].mark - 13.025) < 1e-5);
    REQUIRE(!memcmp(road, original.data(), sizeof(road[0])*3) && !memcmp(road+4, original.data()+4, sizeof(road[0])*2));
    Undo(); REQUIRE(restored());
    grade.refs = {{0,3},{0,1}};
    g_loops.on[0] = false; g_loops.ids[0].clear(); REQUIRE(refresh());
    areas[0].mode = 0; REQUIRE(refused()); areas[0].mode = 1;
    road[5].x = std::nextafter(road[5].x, 100.f); REQUIRE(refused()); road[5] = original[5];
    road[3].steps++; road[3].mark += .02f; REQUIRE(refused()); road[3] = original[3];
    path.chains[1].tieStartId = 0; REQUIRE(refused()); path.chains[1].tieStartId = 1;
    g_design.f.erase(g_design.f.begin() + 2); REQUIRE(refused() && refresh()); // omitted unlinked stick
    g_design.f[1].pts[0].id = 1; REQUIRE(refused() && refresh()); // duplicated trunk ID
    road[5].id = 1; REQUIRE(refresh() && !valid(0, false)); road[5] = original[5];
    path.chains[0].closed = true;
    REQUIRE(refresh() && !valid(0, false) && valid(1, false) && refused()); // only the selected chain must be open
    path = {true, {{{3,1,2,4,5,6}}}, {}}; // one open manual chain with legacy loop metadata
    g_loops.on[0] = true; g_loops.ids[0] = {3,1,2};
    REQUIRE(refresh() && valid(0, false) && !valid(0, true));
    g_loops.on[0] = false; g_loops.ids[0].clear();
    REQUIRE(refresh() && valid(0, false) && valid(0, true));
    // Keep the live signature between reads. The last ID in a road and the
    // first unlinked ID can trade places without changing the flat ID list.
    const auto linked = path;
    auto unlinked = path;
    unlinked.chains[0].ids.pop_back();
    unlinked.unlinked.push_back(6);
    path = unlinked;
    REQUIRE(refresh() && g_design.f.size() == 3 && g_design.f[1].unlinked);
    ChangeRoadPath(0, linked, "Re-enable stick auto-snap");
    REQUIRE(LiveSticks(&g_design, &g_liveSig) && g_design.f.size() == 2 && g_design.f[0].pts.size() == 6);
    Undo();
    REQUIRE(path == unlinked && g_design.f.size() == 3 && g_design.f[0].pts.size() == 5);
    REQUIRE(g_design.f[1].unlinked && g_design.f[1].pts[0].id == 6 && valid(0, false));
    Redo();
    REQUIRE(path == linked && g_design.f.size() == 2 && g_design.f[0].pts.size() == 6 && restored());
    path = {}; REQUIRE(refresh() && valid(0, false) && valid(0, true)); // single automatic road
    REQUIRE(restored());
    g_undo.Clear(); g_redo.Clear(); g_roadPaths = {}; g_live = false; g_liveSig = g_areas = 0; g_design = {};
    g_radiiFile = previousRadiiFile;
    return 0;
}
// Minimal live-stick edit fake: split still goes through the real mutation,
// preflight, undo and redo paths, but its storage is private to this fixture.
static Area* splitAreas = nullptr;
static int splitCalls = 0, refusePullAt = 0;
static int splitRefuseDestinationAt = 0, splitDestinationPlants = 0;
static bool splitRefuseSource = false;
static bool refusePadMode = false;
static int splitRefuseSourceAt = 0, splitSourcePlants = 0;
enum class PlantFault { None, OtherArea, TargetArea, NoAppend, WrongId, WrongPosition };
static PlantFault plantFault = PlantFault::None;
static int plantFaultAt = 0, plantAttempts = 0;
static bool FixtureSplitEdit(void*, const void* raw) {
    ++splitCalls;
    const auto& op = *static_cast<const gfn::StickOp*>(raw);
    Area& a = splitAreas[op.area];
    auto* data = reinterpret_cast<stake::Stick*>(a.b);
    const size_t count = a.e;
    if (count>a.c) return false;
    if (op.kind == gfn::kPull) {
        splitAreas[7].mode = 1; // end any transient fault in the unrelated empty area
        if (splitCalls == refusePullAt) return false;
        size_t i = 0; while (i < count && data[i].id != op.id) ++i;
        if (i == count) return false;
        memmove(data+i, data+i+1, (count-i-1)*sizeof(stake::Stick)); --a.e; return true;
    }
    if (op.kind == gfn::kPlant) {
        const auto fault = ++plantAttempts == plantFaultAt ? plantFault : PlantFault::None;
        if (op.area == 1 && ++splitDestinationPlants == splitRefuseDestinationAt) return false;
        if (op.area == 0 && (splitRefuseSource || ++splitSourcePlants == splitRefuseSourceAt)) return false;
        if (a.e >= a.c) return false;
        // The game checks every colour at plant time, including those whose
        // sticks will be pulled later in an incorrectly ordered import.
        const double gap = MinGap();
        for (int i = 0; i < 8; ++i) {
            const auto& area = splitAreas[i];
            const auto* sticks = reinterpret_cast<const stake::Stick*>(area.b);
            for (size_t j = 0; j < area.e; ++j)
                if (std::hypot(sticks[j].x-op.x, sticks[j].z-op.z) < gap) return false;
        }
        if (fault == PlantFault::NoAppend) return true;
        if (fault == PlantFault::WrongId) ++a.next;
        data[count] = {op.x,op.z,op.y,op.y,0,a.next++}; ++a.e;
        if (fault == PlantFault::WrongPosition) data[count].x += 1;
        if (fault == PlantFault::OtherArea) splitAreas[7].mode = 2;
        if (fault == PlantFault::TargetArea) a.mode = 2;
        return true;
    }
    if (op.kind == gfn::kMode) {
        if (refusePadMode && !op.road) return false;
        a.mode = op.road; return true;
    }
    return false;
}
// DT-0364. Activate the actual conversion buttons against the simulated native
// editor. The summary and the number of stakes stay the same across both edits.
static int TestConversionReview(const std::vector<selection::StickRef>& picks, const stake::Stick& target) {
    auto* old = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(ImGui::CreateContext());
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr; io.DisplaySize = {1200,900};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    mapview::MapInput in;
    in.design = &g_design;
    in.projectFeatures = &g_editor.project.features;
    in.previewPlant = [](const auto& refs, std::string& preview) {
        stake_convert::Plan plan;
        return PlanProjectElements(refs, plan, preview);
    };
    g_map.convertPicks = picks;
    auto frame = [&] {
        g_map.events.clear();
        ImGui::NewFrame();
        ImGui::SetNextWindowSize({900,750});
        ImGui::Begin("Conversion");
        mapview::DrawStakeConvert(g_map, in, ImGui::GetContentRegionAvail().x);
        ImGui::End();
        ImGui::EndFrame();
        for (const auto& event : g_map.events) MapEdit(event);
    };
    frame();
    auto* window = ImGui::FindWindowByName("Conversion");
    REQUIRE(window);
    auto press = [&](const char* label) {
        ImGui::ActivateItemByID(window->GetID(label));
        frame();
    };
    const auto initial = target.mark;
    for (bool undo : {false,true}) {
        press("Plant 2 in game##plantElements");
        REQUIRE(g_map.convertConfirmUntil && g_map.events.empty());
        if (undo) MapEdit(mapview::MapEvent{mapview::MapEvent::Undo});
        else EditKeys(false, nullptr, 1); // raise the selected stake
        REQUIRE(undo ? target.mark == initial : target.mark > initial);
        const auto height = target.mark;
        const int calls = splitCalls;
        press("Confirm plant##plantElements");
        REQUIRE(g_map.events.size()==1 && g_map.events.front().kind==mapview::MapEvent::PlantProjectElements);
        REQUIRE(!g_importBusy && splitCalls==calls && target.mark==height && StickCount(0)==3 && !StickCount(2));
        REQUIRE(g_undo.Size()==(undo ? 0 : 1) && g_redo.Size()==(undo ? 1 : 0));
        frame();
    }
    g_map.convertPicks.clear();
    g_redo.Clear();
    ImGui::DestroyContext();
    ImGui::SetCurrentContext(old);
    return 0;
}

static int TestFileImportReview(MLApi& api, const std::string& root, const stake::Stick& target) {
    static std::string folder;
    folder = root + "\\replacement preview";
    const auto setting = api.Setting;
    api.Setting = [](const char*, const char* key, char* out, int n) {
        return !strcmp(key,"output folder") ? snprintf(out,n,"%s",folder.c_str()) : 0;
    };
    REQUIRE(EnsureOutputFolders());
    stake::Share incoming;
    incoming.sticks = {{0,true,0,60,10},{0,true,10,60,10}};
    const auto path = ImportDir()+"\\replacement.dtdesign";
    SeedInput(path,stake::ShareText(incoming),false);
    using E = mapview::MapEvent;
    E scan{E::ImportScan};
    scan.area = 0;
    MapEdit(scan);
    REQUIRE(g_impPaths.size()==1 && g_impPaths.front()==path);
    const auto initial = target.mark;
    for (bool shortcut : {false,true}) {
        auto press = [&] {
            if (shortcut) ImportKey();
            else MapEdit(E{E::Import,0});
        };
        press();
        REQUIRE(g_impArm && !g_importBusy);
        if (shortcut) MapEdit(E{E::Undo});
        else EditKeys(false, nullptr, 1);
        REQUIRE(shortcut ? target.mark==initial : target.mark>initial);
        const auto height = target.mark;
        const int calls = splitCalls;
        press();
        REQUIRE(!g_impArm && !g_importBusy && splitCalls==calls && target.mark==height && StickCount(0)==3);
        REQUIRE(g_undo.Size()==(shortcut ? 0 : 1) && g_redo.Size()==(shortcut ? 1 : 0));
    }
    ImportKey();
    REQUIRE(g_impArm && !g_importBusy);
    ImportKey();
    REQUIRE(!g_impArm && g_importBusy);
    StepImport();
    REQUIRE(!g_importBusy && StickCount(0)==2 && g_undo.Size()==1);
    Undo();
    REQUIRE(StickCount(0)==3 && g_undo.Empty());
    api.Setting = setting;
    g_impList.clear(); g_impPaths.clear();
    return 0;
}

// A keyboard edit can precede radial release in the same frame. Read the
// selected native stake again for each height step and for Level.
static int TestNativeRadialLiveHeight(MLApi& api, const std::string& root) {
    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes();
    auto* areas = reinterpret_cast<Area*>(bytes);
    const float step = .02f, gap = .5f;
    memcpy(bytes+0x42c, &step, sizeof step); memcpy(bytes+0x448, &gap, sizeof gap);
    stake::Stick pool[8][16]{};
    const auto savedSetting = api.Setting;
    auto reset = [&] {
        for (int i=0; i<8; ++i) areas[i] = CountedFixture(1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+16));
        pool[0][0] = {0,0,11,11,0,1}; pool[0][1] = {10,0,10,10,0,2}; pool[0][2] = {20,0,13,13,0,3};
        areas[0].next = 4; areas[0].e = 3;
        splitAreas = areas; splitCalls = refusePullAt = splitRefuseSourceAt = splitRefuseDestinationAt = 0;
        splitRefuseSource = false; plantFault = PlantFault::None; plantFaultAt = 0;
        g_areas = uintptr_t(areas); gfn::g_edit = FixtureSplitEdit; g_live = true; g_independent = false;
        g_design = {}; g_undo.Clear(); g_redo.Clear(); g_liveSig = 0; g_roadPaths = {}; g_loops = {};
        g_stake = kNoStake; g_pickArea = -1; g_lockedColours = 0; g_importBusy = g_clearBusy = false;
        if (!LiveSticks(&g_design, &g_liveSig)) return false;
        g_stake = independent::Index(g_design, {0,2});
        return g_stake != kNoStake;
    };
    REQUIRE(reset());
    {   // Same live stakes on both peers. A bank-only change must rebuild the guest surface.
        auto oldApi = api;
        auto oldSite = g_atSite;
        auto oldPrune = g_pruneAt;
        bool from = g_fromSticks;
        design_sync::Design local;
        coop::SharedFields(local) = coop::LocalFields();
        static std::string folder;
        folder = root + "\\design sync";
        api.version = 5;
        api.Setting = [](const char*,const char* name,char* buf,int n) {
            return snprintf(buf,n,"%s",!strcmp(name,"output folder") ? folder.c_str() : "");
        };
        static int settingWrites;
        settingWrites=0;
        api.SetSetting=[](const char*,const char*,const char*){ ++settingWrites; return 1; };
        api.Session = [](int* p){ *p=0; return 1; };
        staging5::fixture::PublishMockRole(1,0);
        g_atSite = "sync_fixture"; g_fromSticks = true; g_pruneAt = 0;
        pool[0][2].x = 10; pool[0][2].z = 10;
        const uint64_t key = (1ull<<32)|2;
        g_curves = true; g_curveR = 4; g_bankE[key] = bank::DegToPct(12.5);
        g_roadHalf=3; g_roadWidth=7; g_cutSlope=3.5; g_fillSlope=1.25; g_slopeReach=8;
        g_map.tolerance=.09; coop::cell=.75; coop::density=2;
        const auto oldGround=g_eg.Result();
        eg::Grid survey{-6,-6,1,26,26,std::vector<float>(26*26,12)};
        survey.y[6*26+6]=NAN;
        REQUIRE(g_eg.Set(survey)); ++g_egRev;
        auto frame = [] {
            coop::Frame scope;
            if (!LiveSticks(&g_design,&g_liveSig,&scope)) return false;
            RefreshGeometry();
            scope.Ready();
            return true;
        };
        auto transfer = [&] { return frame() && coop::io.Flush(5000) && frame(); };
#ifdef SURVEY_CREW_LAB
        {
            // Real LiveSticks and RefreshGeometry, with the loader still reporting solo.
            const auto hostSession = api.Session;
            const auto permissions = mpown::g_table;
            const auto priorSave = g_atSave;
            g_atSave = "crew_lab";
            const auto rulesFile = SaveFile("_owners.txt");
            std::filesystem::create_directories(std::filesystem::path(W(rulesFile)).parent_path());
            const std::string savedRules = "enforce = on\nRed = 1\n";
            REQUIRE(mpown::WriteText(rulesFile, savedRules));
            api.Session = staging5::fixture::Solo;
            staging5::fixture::PublishMockRole(0,0);
            uint64_t now = 100;
            crewlab::Advance(true, true, now);
            auto& m = crewlab::mirror;
            REQUIRE(crewlab::open && !m.design);
            REQUIRE(m.host.rules.on && m.host.rules.mask[0] == (1u << 1));
            for (auto& guest : m.controls.config) guest.join = true;
            m.controls.overrideRules = true;
            m.controls.rules.on = true;
            m.controls.rules.mask[0] = 1u << 2;
            auto step = [&]() {
                if (!frame()) return false;
                crewlab::Advance(true, false, now += 16);
                return crewlab::open && !coop::Active() && !coop::Network().connected && !coop::viewing;
            };
            for (int i=0; i<24; ++i) REQUIRE(step());
            REQUIRE(m.host.design.revision == 1 && m.host.design.ground && m.host.design.width == 7);
            const auto attachment = m.survey;
            for (const auto& guest : m.lab.guests)
                REQUIRE(guest.ready && guest.hasSurvey && guest.rules == m.controls.rules &&
                        guest.design.geometry == g_projSig && guest.design.width == 7);
            m.controls.config[1].paused = true;
            g_roadWidth = 8;
            for (int i=0; i<24; ++i) REQUIRE(step());
            REQUIRE(m.survey == attachment && m.host.design.revision > 1);
            REQUIRE(m.lab.guests[0].design.width == 8 && m.lab.guests[1].design.width == 7);
            REQUIRE(!m.lab.guests[1].ready && m.lab.guests[2].design.width == 8);
            g_roadWidth = 7;
            g_importBusy = true;
            REQUIRE(step() && !m.design && !m.host.design.revision);
            g_importBusy = false;
            g_clearBusy = true;
            REQUIRE(step() && !m.design);
            g_clearBusy = false;
            REQUIRE(step() && m.design && m.host.design.width == 7);
            g_map.tolerance = 1;
            REQUIRE(step() && !m.design && m.rejectedGeometry);
            REQUIRE(step() && !m.design && m.rejectedGeometry);
            g_map.tolerance = .09;
            REQUIRE(step() && m.design && !m.rejectedGeometry);
            auto& v = m.vanilla;
            v.active = v.copyRoad = true;
            REQUIRE(step() && !v.copyRoad && v.source.starts_with("Frozen copy") && (v.occupied & 1));
            v.Sample();
            v.Submit(false);
            now += 10000;
            REQUIRE(step() && v.Shared() && !g_importBusy && !g_clearBusy);
            REQUIRE(areas[0].next == 4 && areas[1].next == 1 && g_roadWidth == 7);
            v.Adjust();
            REQUIRE(!v.Settled());
            std::string unchanged;
            REQUIRE(mpown::ReadText(rulesFile, &unchanged) && unchanged == savedRules);
            std::string log;
            LogCoopStakes(log);
            REQUIRE(log == "Session: solo\n" && !settingWrites && !splitCalls && mpown::g_table == permissions);
            api.Session = hostSession;
            staging5::fixture::PublishMockRole(1,0);
            crewlab::Advance(true, false, now += 16);
            REQUIRE(!crewlab::open && !m.controls.overrideRules && !m.lab.guests[0].hasRules);
            REQUIRE(!m.vanilla.active && m.vanilla.Settled() && m.vanilla.target.empty());
            crewlab::Advance(true, true, now += 16);
            REQUIRE(!crewlab::open);
            api.Session = nullptr;
            staging5::fixture::PublishMockRole(1,-1);
            crewlab::Advance(true, true, now += 16);
            REQUIRE(!crewlab::open);
            api.Session = staging5::fixture::Solo;
            staging5::fixture::PublishMockRole(0,0);
            crewlab::Advance(true, true, now += 16);
            REQUIRE(crewlab::open);
            g_atSave = priorSave;
            crewlab::Advance(true, false, now += 16);
            REQUIRE(!crewlab::open && !m.host.rules.on);
            api.Session = hostSession;
            staging5::fixture::PublishMockRole(1,0);
            puts("PASS Crew Lab solo mirror, transfer, live edit, isolation and online shutoff");
        }
#endif
        mapview::MapEvent event{mapview::MapEvent::DesignSync};
        auto readFile = [](const std::string& name) {
            std::ifstream file(W(name),std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(file),{});
        };
        // Automatic host, then a late guest with a different bank. No file
        // picker, settings writes or game edits may be needed for this path.
        coop::ResetSession();
        coop::ready=true; coop::sessionPlayer=0;
        coop::Network().connected=true;
        REQUIRE(frame() && coop::state.automatic.design);
        const auto initial=coop::state.automatic.design;
        REQUIRE(transfer() && coop::state.automatic.survey);
        const auto gridBytes=coop::state.automatic.survey;
        const auto rev=coop::state.revision;
        g_bankE[key]=bank::DegToPct(24);
        REQUIRE(frame());
        coop::state.automatic.due=0;
        REQUIRE(frame() && coop::state.revision>rev && coop::state.automatic.survey==gridBytes);
        const auto updated=coop::state.automatic.design;
        const auto code=coop::state.inputCode;
        REQUIRE(updated && updated!=initial && coop::state.path.empty());
        // Run the real protocol over two memory queues. The receiver must
        // reconstruct both streams before the fixture switches to guest mode.
        struct TestLink {
            uint64_t self,host=1,lobby=1;
            std::vector<uint64_t> peers;
            std::vector<std::string> inbox;
            TestLink* other=nullptr;
            bool Send(uint64_t id,const std::string& data) {
                if (id!=other->self) return false;
                other->inbox.push_back(data);
                return true;
            }
            bool Receive(uint64_t& id,std::string& data) {
                if (inbox.empty()) return false;
                id=other->self;
                data=std::move(inbox.front());
                inbox.erase(inbox.begin());
                return true;
            }
        };
        TestLink server{1,1,1,{5}}, client{5,1,1,{1}};
        server.other=&client; client.other=&server;
        syncwire::Wire receiver;
        owners::Table permissions;
        permissions.on=true; permissions.mask[1]=1u<<4;
        coop::Network().PublishRules(owners::Serialise(permissions));
        for (uint64_t ms=10;ms<1500 && !receiver.survey;ms+=16) {
            coop::Network().Tick(server,ms);
            receiver.Tick(client,ms);
        }
        REQUIRE(receiver.connected && receiver.design && receiver.survey);
        REQUIRE(*receiver.design==*updated && *receiver.survey==*gridBytes);
        REQUIRE(receiver.rules==owners::Serialise(permissions));
        coop::ResetSession();
        api.Session=[](int* p){ *p=4; return 1; };
        staging5::fixture::PublishMockRole(1,4);
        coop::ready=true; coop::sessionPlayer=4;
        coop::Network()=std::move(receiver);
        g_atSite="downloaded_copy"; // a custom map's folder differs on the guest
        g_bankE[key]=1;
        REQUIRE(transfer() && coop::state.grid && coop::state.inputCode==code);
        {
            coop::Frame scope;
            REQUIRE(LiveSticks(&g_design,&g_liveSig,&scope) && coop::viewing);
            RefreshGeometry(); scope.Ready();
            REQUIRE(coop::Matches() && coop::SharedGround() && g_bankE[key]==bank::DegToPct(24));
        }
        REQUIRE(g_bankE[key]==1 && !coop::viewing && !settingWrites && !splitCalls);
        pool[0][2].z+=1;
        REQUIRE(frame() && !coop::state.compatible);
        pool[0][2].z-=1;
        REQUIRE(frame() && coop::state.compatible);
        {
            // Overfill one receive batch. The host view hides, then returns
            // with the same decoded survey rather than reading it again.
            auto& net=coop::Network();
            const auto grid=coop::state.grid;
            const auto epoch=net.epoch;
            client.inbox.clear();
            coop::Network().Tick(client,1600);
            for (int i=0;i<syncwire::Wire::guestBatch;++i) client.inbox.push_back("x");
            net.Tick(client,1616);
            coop::FollowHost(epoch);
            REQUIRE(net.connected && coop::CatchingUp() && coop::Active());
            {
                coop::Frame scope;
                REQUIRE(LiveSticks(&g_design,&g_liveSig,&scope) && !coop::viewing);
                REQUIRE(!coop::Matches() && !coop::SharedGround() && g_bankE[key]==1);
            }
            REQUIRE(coop::Active() && grid && coop::state.grid==grid);
            net.Tick(client,1632);
            coop::FollowHost(epoch);
            REQUIRE(!coop::CatchingUp());
            {
                coop::Frame scope;
                REQUIRE(LiveSticks(&g_design,&g_liveSig,&scope) && coop::viewing);
                RefreshGeometry(); scope.Ready();
                REQUIRE(coop::Matches() && coop::SharedGround()==grid.get());
                REQUIRE(!coop::state.automatic.worker);
            }
        }
        coop::Network().connected=false;
        REQUIRE(frame() && !coop::Active() && g_bankE[key]==1);
        event.name="manual"; MapEdit(event);
        REQUIRE(!coop::enabled && !coop::ready);
        // A new guest slot invalidates the old overlay without opting back in.
        coop::state.player=4;
        api.Session=[](int* p){ *p=2; return 1; };
        staging5::fixture::PublishMockRole(1,2);
        coop::PollNetwork(100);
        REQUIRE(!coop::Active() && !coop::enabled && !coop::ready && coop::sessionPlayer==2);
        api.Session=staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
        coop::PollNetwork(200);
        api.Session=[](int* p){ *p=3; return 1; };
        staging5::fixture::PublishMockRole(1,3);
        coop::PollNetwork(300);
        REQUIRE(!coop::enabled && !coop::ready && coop::sessionPlayer==3);
        event.name="auto"; MapEdit(event);
        REQUIRE(coop::enabled);
        event.name="manual"; MapEdit(event);
        g_atSite="sync_fixture";
        coop::ResetSession();
        REQUIRE(coop::enabled && !coop::Active() && coop::sessionPlayer==-1);
        api.Session=[](int* p){ *p=0; return 1; };
        staging5::fixture::PublishMockRole(1,0);
        g_bankE[key]=bank::DegToPct(12.5);
        event.name = "export"; MapEdit(event);
        REQUIRE(coop::Active() && transfer() && coop::state.revision==1);
        const auto firstPath = coop::state.path;
        const auto first = readFile(firstPath);
        REQUIRE(first.starts_with("SD-SYNC-2 ") && !coop::state.host.ground);
        g_slopeReach=11;
        REQUIRE(transfer() && !coop::Published() && coop::state.revision==1 && readFile(firstPath)==first);
        event.name = "survey"; MapEdit(event);
        REQUIRE(transfer() && coop::state.revision==2 && coop::Published() && coop::state.host.ground);
        g_bankE[key] = bank::DegToPct(24);
        REQUIRE(transfer() && !coop::Published() && coop::state.revision==2);
        MapEdit(event);
        REQUIRE(transfer() && coop::state.revision==3);
        REQUIRE(coop::SharedGround() && coop::state.host.ground==design_sync::GroundId(survey));
        const auto hostInputs=coop::state.inputCode;
        std::string hostLog;
        LogCoopStakes(hostLog);
        REQUIRE(hostLog.find("inputs="+hostInputs)!=hostLog.npos);
        const auto measure=[] {
            VolumesKey();
            while (g_vol.Running())
                g_vol.Step([](float x,float z,float* y){ return OriginalGround(x,z,y); },10000);
            const auto total=g_vol.Result().total;
            VolumesKey();
            return total;
        };
        const auto hostTotal=measure();
        REQUIRE(hostTotal.cut>0 && hostTotal.missing>0);
        // F8 may carry a completed Remaining job for the published host road.
        // Simulate grading to within two centimetres of the actual banked surface.
        const vol::Ground finishedRoad=[](float x,float z,float* y) {
            double target=0;
            if (!g_proj.Height(0,x,z,&target)) return false;
            *y=float(target+.02);
            return true;
        };
        auto capture=[&](const vol::Ground& ground) {
            std::string log="S&D F8 excerpt | Plugin | revision synthetic | host fixture\n";
            const auto savedSite=g_site;
            g_site=uintptr_t(bytes);
            LogCoopStakes(log,ground);
            g_site=savedSite;
            return log;
        };
        auto withheld=[&] { return capture(finishedRoad).find("Crew measurement: ")==std::string::npos; };
        REQUIRE(withheld());
        VolumesKey();
        REQUIRE(g_volCurrent.Running() && withheld());
        while (g_volCurrent.Running()) g_volCurrent.Step(finishedRoad,10000);
        const auto& result=g_volCurrent.Result().total;
        REQUIRE(g_volCurrent.Done() && result.cells && !result.missing && result.onGrade==result.cells);
        const auto measured=capture(finishedRoad);
        REQUIRE(measured.find("Crew measurement: ")!=measured.npos);
        REQUIRE(measured.find("road:Red")!=measured.npos);
        REQUIRE(measured.find("sync_fixture")==measured.npos);
        REQUIRE(result.clipped>0);
        SeedInput(root+"\\crew-clipped.log",measured);
        REQUIRE(capture([](float,float,float*){ return false; }).find("Crew measurement: ")==measured.npos);
        REQUIRE(capture([&](float x,float z,float* y) {
            if (!finishedRoad(x,z,y)) return false;
            *y+=.01f;
            return true;
        }).find("Crew measurement: ")==measured.npos);
        const auto publishedRevision=coop::state.revision;
        ++coop::state.revision;
        REQUIRE(withheld());
        coop::state.revision=publishedRevision;
        pool[0][2].z+=1;
        REQUIRE(withheld());
        pool[0][2].z-=1;
        api.Session=[](int* p){ *p=3; return 1; };
        staging5::fixture::PublishMockRole(1,3);
        REQUIRE(withheld());
        api.Session=[](int* p){ *p=0; return 1; };
        staging5::fixture::PublishMockRole(1,0);
        REQUIRE(!withheld());
        VolumesKey();
        REQUIRE(!g_volOn && withheld());
        puts("PASS published host Remaining inspection and stale, guest or unreadable evidence");
        const auto second = readFile(coop::state.path);
        REQUIRE(coop::state.path!=firstPath && readFile(firstPath)==first && second.starts_with(design_sync::kBundle));
        // Publish a footprint-only scope separately. Removing the slope
        // search changes the design revision, never the old inspection.
        g_cutSlope=g_fillSlope=0;
        MapEdit(event);
        REQUIRE(transfer() && coop::Published() && coop::state.revision==4);
        VolumesKey();
        while (g_volCurrent.Running()) g_volCurrent.Step(finishedRoad,10000);
        const auto& footprint=g_volCurrent.Result().total;
        REQUIRE(g_volCurrent.Done() && footprint.cells && !footprint.missing && !footprint.clipped);
        REQUIRE(footprint.maxFootprintError>.019 && footprint.maxFootprintError<.021);
        const auto clean=capture(finishedRoad);
        REQUIRE(clean.find("Crew measurement: ")!=clean.npos);
        SeedInput(root+"\\crew-host.log",clean);
        VolumesKey();
        // The fingerprint follows the road. A new sharing session changes the
        // code and restarts the revision, and only a road edit changes the road.
        const auto field=[](const std::string& log,const char* name) {
            const auto at=log.find("\""+std::string(name)+"\":\"");
            if (at==log.npos) return std::string{};
            const auto from=at+strlen(name)+4;
            return log.substr(from,log.find('"',from)-from);
        };
        const auto roadId=field(clean,"fingerprint"), sessionCode=field(clean,"design");
        REQUIRE(roadId.size()==16 && roadId!=field(measured,"fingerprint"));
        coop::Stop();
        MapEdit(event);
        REQUIRE(transfer() && coop::Published() && coop::state.revision==1);
        VolumesKey();
        while (g_volCurrent.Running()) g_volCurrent.Step(finishedRoad,10000);
        const auto restarted=capture(finishedRoad);
        REQUIRE(field(restarted,"fingerprint")==roadId && field(restarted,"revision")=="r1");
        REQUIRE(field(restarted,"design")!=sessionCode);
        SeedInput(root+"\\crew-restarted.log",restarted);
        VolumesKey();
        coop::Stop();
        api.Session = [](int* p){ *p=2; return 1; };
        staging5::fixture::PublishMockRole(1,2);
        MapEdit(event); REQUIRE(!coop::Active());
        // Simulate the Windows file selection with a renamed attachment in Downloads.
        const auto download = root + "\\Downloads\\road (1).sdsync";
        auto saveAttachment = [&](const std::string& bytes) {
            saveio::Job file; file.data=bytes; file.path=download;
            std::string error;
            return ExecIo(file,&error);
        };
        auto openFile = [&] {
            coop::Start("open",download);
            return transfer();
        };
        REQUIRE(saveAttachment(second));
        coop::Start("open",download);
        g_bankE[key] = 1; g_curveR = 5;
        g_cutSlope=0; g_fillSlope=0; g_slopeReach=0; g_map.tolerance=.02;
        g_roadHalf=1; g_roadWidth=10; coop::cell=.5; coop::density=1.6;
        auto guestSurvey=survey;
        guestSurvey.y.assign(26*26,99);
        REQUIRE(g_eg.Set(guestSurvey)); ++g_egRev;
        REQUIRE(transfer() && coop::state.revision==3 && g_bankE[key]==1);
        {
            coop::Frame scope;
            REQUIRE(LiveSticks(&g_design,&g_liveSig,&scope) && coop::viewing && Guest());
            REQUIRE(g_bankE[key]==bank::DegToPct(24) && g_curveR==4);
            ApplySetting("curve radius","9");
            REQUIRE(strstr(g_hud.msg,"Close snapshot") && g_curveR==4);
            RefreshGeometry();
            scope.Ready();
            REQUIRE(coop::Matches() && coop::SharedGround() && coop::Panel().at(4).second=="MATCH");
            REQUIRE(g_cutSlope==3.5 && g_fillSlope==1.25 && g_slopeReach==11 && g_map.tolerance==.09);
            REQUIRE(g_roadHalf==3 && g_roadWidth==7 && coop::cell==.75 && coop::density==2);
            ApplySetting("cut slope","2");
            REQUIRE(strstr(g_hud.msg,"Close snapshot") && g_cutSlope==3.5);
            float height=0;
            REQUIRE(OriginalGround(3,3,&height) && height==12);
            REQUIRE(!OriginalGround(0,0,&height)); // guest has a value but host has a gap
            const auto guestTotal=measure();
            REQUIRE(guestTotal.cut==hostTotal.cut && guestTotal.fill==hostTotal.fill &&
                    guestTotal.cutTonnes==hostTotal.cutTonnes && guestTotal.missing==hostTotal.missing);
            std::string guestLog;
            LogCoopStakes(guestLog);
            REQUIRE(guestLog.find("inputs="+hostInputs)!=guestLog.npos);
            REQUIRE(guestLog.substr(guestLog.find("Design checks"))==hostLog.substr(hostLog.find("Design checks")));
            REQUIRE(!g_bank.empty() && !g_bank.front().cv.empty());
            REQUIRE(std::abs(g_bank.front().cv.front().e - bank::DegToPct(24)/100)<1e-8);
        }
        REQUIRE(!coop::viewing && g_bankE[key]==1 && g_curveR==5);
        REQUIRE(g_map.tolerance==.02 && g_roadWidth==10 && g_roadHalf==1 && g_cutSlope==0 && g_fillSlope==0 && g_slopeReach==0);
        REQUIRE(coop::cell==.5 && coop::density==1.6 && g_eg.Result().y[0]==99);
        std::swap(pool[0][0].id,pool[0][2].id);
        REQUIRE(frame() && !coop::state.compatible);
        std::swap(pool[0][0].id,pool[0][2].id);
        pool[0][1].steps = 1; pool[0][1].mark += .02f;
        REQUIRE(frame() && coop::state.note.find("Stakes differ")!=std::string::npos);
        pool[0][1].steps = 0; pool[0][1].mark = 10;
        REQUIRE(saveAttachment(first) && transfer() && coop::state.accepted && coop::state.revision==3);
        REQUIRE(openFile() && !coop::state.accepted);
        auto replace = [&](const std::string& bytes) { return saveAttachment(bytes) && openFile(); };
        REQUIRE(replace("bad") && !coop::state.accepted);
        design_sync::Snapshot wrong;
        REQUIRE(design_sync::Decode(first,wrong));
        wrong.revision=4; wrong.site++;
        REQUIRE(replace(design_sync::Encode(wrong)) && !coop::state.accepted);
        wrong.site--; wrong.code = wrong.code=="12345678" ? "23456789" : "12345678";
        REQUIRE(replace(design_sync::Encode(wrong)) && !coop::state.accepted);
        REQUIRE(replace(second) && coop::state.accepted);
        {
            coop::Frame scope;
            REQUIRE(LiveSticks(&g_design,&g_liveSig,&scope) && coop::viewing);
            event.name = "stop"; MapEdit(event);
            REQUIRE(!coop::Active());
        }
        REQUIRE(!coop::viewing && g_bankE[key]==1 && !splitCalls);
        coop::Start("open",download);
        REQUIRE(frame());
        api.Session=staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
        REQUIRE(frame() && !coop::Active() && coop::io.Flush(5000));
        api.Session = [](int* p){ *p=2; return 1; };
        staging5::fixture::PublishMockRole(1,2);
        REQUIRE(replace(first) && coop::state.accepted && !coop::state.grid);
        {
            coop::Frame scope;
            REQUIRE(LiveSticks(&g_design,&g_liveSig,&scope) && coop::viewing);
            RefreshGeometry(); scope.Ready();
            REQUIRE(coop::Matches() && !coop::SharedGround() && coop::QuantityStatus()=="Quantities LOCAL");
            RefreshSyncQuantities();
            VolumesKey();
            REQUIRE(g_volOn && g_vol.Running());
        }
        REQUIRE(replace(second) && coop::state.grid);
        {
            coop::Frame scope;
            REQUIRE(LiveSticks(&g_design,&g_liveSig,&scope));
            RefreshGeometry(); scope.Ready();
            REQUIRE(coop::SharedGround() && coop::QuantityKey()!=g_volSync);
            g_map.cfDirty=false;
            RefreshSyncQuantities();
            REQUIRE(g_map.cfDirty && g_volOn && g_vol.Running() && g_volSync==coop::QuantityKey());
            float height=0;
            REQUIRE(!OriginalGround(0,0,&height));
            VolumesKey();
            REQUIRE(!g_volOn);
            const auto actual=g_projSig;
            ++g_projSig;
            REQUIRE(!coop::Matches() && !coop::SharedGround() && coop::Panel().at(3).second=="DIFFERENT");
            g_projSig=actual;
        }
        REQUIRE(g_eg.Set(oldGround)); ++g_egRev;
        REQUIRE(!settingWrites && !splitCalls && readFile(download)==second);
        puts("PASS guest defaults, bundled survey, gaps, matching volumes and F8, no settings or stake writes");
        g_atSite = "other_site";
        REQUIRE(frame() && !coop::Active());
        puts("PASS manual snapshots, explicit updates only, renamed attachment and site switch");
        api = oldApi; staging5::fixture::PublishMockRole(0,0); g_atSite = oldSite; g_pruneAt = oldPrune; g_fromSticks = from;
        coop::Exchange(local);
        REQUIRE(reset());
        puts("PASS design sync host and guest, 24 degree bank, stake mismatch, wrong site, stale file and stop");
    }
    {
        const auto oldSession = api.Session;
        const auto version = api.version;
        const bool oldFrom = g_fromSticks;
        api.version = 5;
        g_projectLoaded = g_fromSticks = true;
        auto& pad = g_editor.project.Create(9,true);
        pad.pts = {{30,10,5},{40,10,6},{40,16,7},{30,16,6}};
        for (auto& q : pad.pts) q.id=g_editor.project.nextId++;
        const auto corners = pad.pts;
        mapview::MapEvent copy{mapview::MapEvent::PlantProjectPad};
        copy.elementId = pad.elementId; copy.area = 1;
        api.Session = [](int*) { return 1; };
        staging5::fixture::PublishMockRole(1,-1);
        MapEdit(copy);
        REQUIRE(splitCalls == 0);
        api.Session = staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
        g_lockedColours = 255;
        MapEdit(copy);
        REQUIRE(splitCalls == 0);
        g_lockedColours = 0;
        pad.pts.resize(257);
        MapEdit(copy);
        REQUIRE(splitCalls == 0);
        pad.pts = corners;
        pad.pts[0] = {0,0,5};
        MapEdit(copy);
        REQUIRE(splitCalls == 0);
        pad.pts = corners;
        MapEdit(copy);
        REQUIRE(StickCount(1) == 4 && areas[1].mode == 0 && pool[1][2].mark == 7 && g_undo.Size() == 1);
        Undo();
        REQUIRE(StickCount(1) == 0 && StickCount(0) == 3);
        pad.shapedPad = true;
        MapEdit(copy);
        REQUIRE(StickCount(1) == 4 && g_undo.Size() == 1 && pad.pts.size() == 4);
        Undo();
        REQUIRE(StickCount(1) == 0);
        // A feasible plan-view bake with a dropped pair loses the crest.
        const auto savedAlign = g_align;
        const auto savedBank = g_bank;
        const auto savedDesign = g_design;
        const double savedWidth = g_roadWidth;
        stake::Feature road;
        road.pts = {{20,80,10}, {50,80,16}, {80,80,10}};
        g_align = {align::Build(road, 0, [](const stake::P&) { return 15.; }, 5)};
        g_bank = {bank::Make(g_align.front(), 0, 20)};
        bank::SmoothGrades(g_bank.front(), 30, 6);
        g_roadWidth = 6;
        stake::Feature obstructions;
        for (double st : bake::Stations(g_bank.front(), 6, 0, g_bank.front().total)) {
            if (st > 1 && st < g_bank.front().total - 1) obstructions.pts.push_back({20+st,77,10});
        }
        g_design.f = {road, obstructions};
        const size_t queued = g_impOps.size();
        BakeRoad(0);
        REQUIRE(!g_importBusy && g_impOps.size() == queued);
        REQUIRE(strstr(g_hud.msg, "off the design") != nullptr);
        // Real bake and native edit queue, with simulated host and guest roles.
        const auto originalBlue = areas[1];
        stake::Stick blue[256]{};
        areas[1] = CountedFixture(1,1,uintptr_t(blue),uintptr_t(blue),uintptr_t(blue+256));
        road.name = "Red road"; road.area = 0;
        road.pts = {{20,80,10,1}, {40,80,10,2}, {40,100,10,3}};
        g_design.f = {road};
        g_align = {align::Build(road,0,[](const stake::P&) { return 10.; },5)};
        g_bank = {bank::Make(g_align.front(),6,20)};
        auto host = [](int* p) { *p = 0; return 1; };
        auto guest = [](int* p) { *p = 2; return 1; };
        api.Session = guest;
        staging5::fixture::PublishMockRole(1,2);
        const bool oldTick = g_haveSeatTick;
        g_haveSeatTick = true;
        ToggleFollow();
        g_haveSeatTick = oldTick;
        REQUIRE(!g_follow && strstr(g_hud.msg,"Hold Grade"));
        BakeRoad(0);
        REQUIRE(!g_importBusy && !StickCount(1));
        api.Session = host;
        staging5::fixture::PublishMockRole(1,0);
        mapview::MapEvent hostBake{mapview::MapEvent::BakeBank};
        hostBake.area=0; hostBake.stake=0; hostBake.nativeBake=true;
        BakeRoad(0,&hostBake);
        REQUIRE(g_map.gameBake && !g_map.gameBake->coverage.empty() && !g_importBusy && !StickCount(1));
        auto preview=std::move(*g_map.gameBake);
        g_map.gameBake.reset();
        {   // Ctrl+Num6 and the radial open the same preview and plant nothing.
            const auto oldSource = std::exchange(g_fromSticks,true);
            const auto oldStake = std::exchange(g_stake,size_t(0));
            for (int action : {24,24}) {
                g_mapOpen = false; g_map.edit = false;
                EditKeys(false,nullptr,action);
                REQUIRE(g_mapOpen && g_map.edit && g_map.gameBake && g_map.gameBake->nativeBake);
                REQUIRE(g_map.gameBake->pts.size()==preview.pts.size() && !g_importBusy && !StickCount(1) && g_undo.Empty());
                EditKeys(false,nullptr,action);  // repeating the shortcut never confirms
                REQUIRE(g_map.gameBake && !g_importBusy && strstr(g_hud.msg,"Confirm or cancel"));
                g_map.gameBake.reset();
            }
            g_design.f[0].pad = true;
            EditKeys(false,nullptr,24);
            REQUIRE(!g_map.gameBake && strstr(g_hud.msg,"this is a pad"));
            g_design.f[0].pad = false;
            g_lockedColours = 1;
            EditKeys(false,nullptr,24);
            REQUIRE(!g_map.gameBake);
            g_lockedColours = 0;
            g_fromSticks = oldSource; g_stake = oldStake; g_mapOpen = false;
        }
        BakeRoad(0,&preview,2);
        REQUIRE(!g_importBusy && !StickCount(1));
        BakeRoad(0,&preview,1);
        REQUIRE(g_importBusy);
        api.Session = guest;
        staging5::fixture::PublishMockRole(1,2);
        StepImport();
        REQUIRE(!g_importBusy && !StickCount(1) && g_undo.Empty());
        api.Session = host;
        staging5::fixture::PublishMockRole(1,0);
        for (bool refuse : {true, false}) {
            refusePadMode = refuse;
            g_design.f = {road};
            BakeRoad(0);
            REQUIRE(g_importBusy);
            for (int i=0; i<4 && g_importBusy; ++i) StepImport();
            REQUIRE(!g_importBusy && StickCount(1)>3 && g_undo.Size()==1);
            REQUIRE(bool(areas[1].mode)==refuse);
            REQUIRE(strstr(g_hud.msg, refuse ? "Do not grade" : "Blue for Hold Grade"));
            REQUIRE(g_roadBakes[1].pad.empty() == refuse);
            if (!refuse) {
                // Only the verified pad follows its source, even when the feature
                // order changes. Repeated bank clicks must not flood the host.
                const auto originalToast = api.Toast;
                static int warnings;
                warnings = 0;
                api.Toast = [](const char*) { ++warnings; };
                const auto original = g_bank.front();
                stake::Feature dest;
                dest.area = 1; dest.pad = true;
                for (int i=StickCount(1)-1; i>=0; --i)
                    dest.pts.push_back({blue[i].x,blue[i].z,blue[i].mark});
                g_design.f = {dest,road};
                g_bank.front().feature = 1;
                CheckRoadBakes();
                REQUIRE(g_bakeWarning.empty() && !warnings);
                g_bank.front() = bank::Make(g_align.front(),bank::DegToPct(11.5),20);
                g_bank.front().feature = 1;
                ++g_geomRev;
                api.Session = guest;
                staging5::fixture::PublishMockRole(1,2);
                REQUIRE(!*RoadBakeWarning() && !warnings);
                api.Session = host;
                staging5::fixture::PublishMockRole(1,0);
                REQUIRE(*RoadBakeWarning());
                REQUIRE(warnings==1 && g_bakeWarning.find("Red road changed. Blue pad") == 0);
                g_bank.front().cv.front().e += .01;
                ++g_geomRev;
                REQUIRE(*RoadBakeWarning());
                REQUIRE(warnings==1 && !g_bakeWarning.empty());
                g_bank.front() = original;
                g_design.f = {road,dest};
                CheckRoadBakes();
                REQUIRE(g_bakeWarning.empty());
                g_roadWidth += 1;
                CheckRoadBakes();
                REQUIRE(warnings==2 && !g_bakeWarning.empty());
                g_design.f.back().pts.front().y += 1;
                CheckRoadBakes();
                REQUIRE(g_bakeWarning.empty());
                g_design.f = {road};
                g_roadWidth -= 1;
                api.Toast = originalToast;
                std::string a,b,c;
                LogCoopStakes(a);
                REQUIRE(a.find("Session: host")!=a.npos && a.find("Blue: pad count=")!=a.npos);
                api.Session = guest;
                staging5::fixture::PublishMockRole(1,2);
                std::swap(blue[0],blue[1]);
                LogCoopStakes(b);
                REQUIRE(b.find("Session: guest player=2")!=b.npos);
                REQUIRE(a.substr(a.find("Game stakes"))==b.substr(b.find("Game stakes")));
                ++blue[0].steps; blue[0].mark += .02f;
                LogCoopStakes(c);
                REQUIRE(b!=c && b.substr(0,b.find("heights=",b.find("Blue:")))==c.substr(0,c.find("heights=",c.find("Blue:"))));
                --blue[0].steps; blue[0].mark = blue[0].base;
                std::swap(blue[0],blue[1]);
                api.Session = host;
                staging5::fixture::PublishMockRole(1,0);
            }
            Undo();
            REQUIRE(!StickCount(1) && g_undo.Empty());
            CheckRoadBakes();
            REQUIRE(g_bakeWarning.empty());
            areas[1].mode = 1;
        }
        // A 129-pair road exceeds one game colour. Exercise the real queue,
        // including the frame where a second destination becomes locked.
        {
            const auto originalSecond=areas[2];
            stake::Stick second[256]{};
            areas[2]=CountedFixture(1,1,uintptr_t(second),uintptr_t(second),uintptr_t(second+256));
            road.pts.clear();
            for (int i=0;i<129;++i) road.pts.push_back({20.+4*i,80,10+.1*(i%2),i+1,uint32_t(i+1)});
            g_design.f={road};
            g_align={align::Build(road,0,[](const stake::P&){return 10.;},5)};
            g_bank={bank::Make(g_align.front(),0,20)};
            auto multi=hostBake;
            multi.autoDivide=true;
            multi.roadSection=true;
            multi.refs={{0,129},{0,3}};
            BakeRoad(0,&multi);
            REQUIRE(g_map.gameBake && g_map.gameBake->parts.size()==1 && g_map.gameBake->pts.size()==254);
            REQUIRE(g_map.gameBake->pts.front().x==28 && g_map.gameBake->pts.back().x==532);
            g_map.gameBake.reset();
            multi.roadSection=false;
            multi.refs.clear();
            g_lockedColours=0xfc;
            BakeRoad(0,&multi);
            REQUIRE(!g_map.gameBake && !g_importBusy);
            g_lockedColours=0;
            BakeRoad(0,&multi);
            REQUIRE(g_map.gameBake && g_map.gameBake->parts.size()==2 && !g_importBusy);
            auto plan=std::move(*g_map.gameBake);
            g_map.gameBake.reset();
            REQUIRE(plan.parts[0].colour==1 && plan.parts[1].colour==2 && plan.pts.size()==262);
            g_lockedColours=4;
            BakeRoad(0,&plan,1);
            REQUIRE(!g_importBusy && !StickCount(1) && !StickCount(2));
            g_lockedColours=0;
            refusePadMode=true;
            BakeRoad(0,&plan,1);
            StepImport();
            REQUIRE(!g_importBusy && StickCount(1)==1 && g_undo.Size()==1 && strstr(g_hud.msg,"Do not grade"));
            refusePadMode=false;
            Undo();
            REQUIRE(!StickCount(1) && !StickCount(2));
            BakeRoad(0,&plan,1);
            StepImport();
            REQUIRE(g_importBusy && StickCount(1)==64);
            g_lockedColours=4;
            StepImport();
            REQUIRE(!g_importBusy && g_undo.Size()==1 && strstr(g_hud.msg,"Do not grade"));
            g_lockedColours=0;
            Undo();
            REQUIRE(!StickCount(1) && !StickCount(2));
            BakeRoad(0,&plan,1);
            for (int i=0;i<6 && g_importBusy;++i) StepImport();
            REQUIRE(!g_importBusy && StickCount(1)==256 && StickCount(2)==6 && g_undo.Size()==1);
            REQUIRE(!areas[1].mode && !areas[2].mode);
            REQUIRE(g_roadBakes[1].pad.size()==256 && g_roadBakes[2].pad.size()==6);
            Undo();
            REQUIRE(!StickCount(1) && !StickCount(2) && StickCount(0)==3 && g_undo.Empty());
            g_roadBakes[1]={}; g_roadBakes[2]={};
            api.Session = staging5::fixture::Solo;
            staging5::fixture::PublishMockRole(0,0);
            const auto savedPad=pad;
            pad=road; pad.elementId=savedPad.elementId; pad.area=savedPad.area;
            g_independent=true; g_mapOpen=true;
            mapview::MapEvent project{mapview::MapEvent::PreviewGameBake};
            project.autoDivide=true; project.elementId=pad.elementId;
            PreviewGameBake(project);
            REQUIRE(g_map.gameBake && !g_map.gameBake->parts.empty() && !g_importBusy);
            {   // The shortcut previews an S&D road too and leaves the project alone.
                const auto divided = std::exchange(g_map.gameBake,std::nullopt);
                const auto whole = pad;
                pad.pts.resize(3);               // short enough for one colour
                const auto shown = g_design;
                g_design = {}; g_design.f = {pad};
                const auto oldStake = std::exchange(g_stake,size_t(0));
                const auto elements = g_editor.project.features.size();
                g_mapOpen = false;
                EditKeys(false,nullptr,24);
                REQUIRE(g_mapOpen && !g_importBusy && g_editor.project.features.size()==elements && !StickCount(1));
                REQUIRE(g_map.edit && g_map.gameBake && g_map.gameBake->elementId==pad.elementId && !g_map.gameBake->nativeBake);
                pad = whole;
                g_design = shown; g_stake = oldStake; g_map.gameBake = divided; g_mapOpen = true;
            }
            g_independent=false;
            ConfirmNativeBake(project.elementId,1);
            REQUIRE(g_importBusy);
            for (int i=0;i<6 && g_importBusy;++i) StepImport();
            REQUIRE(!g_importBusy && StickCount(1)>0 && g_undo.Size()==1);
            Undo();
            REQUIRE(!StickCount(1) && !StickCount(2) && g_undo.Empty());
            // DT-0425. A switchback far below 256 stakes, where one colour would join its legs.
            {
                const Area original[]={areas[3],areas[4],areas[5]};
                static stake::Stick more[3][256];
                for (int c=0;c<3;++c)
                    areas[3+c]=CountedFixture(1,1,uintptr_t(more[c]),uintptr_t(more[c]),uintptr_t(more[c]+256));
                auto empty=[&]{ return !StickCount(1) && !StickCount(2) && !StickCount(3) && !StickCount(4) && !StickCount(5); };
                auto finish=[&]{ for (int i=0;i<12 && g_importBusy;++i) StepImport(); };
                auto switchback=[&](int legs) {
                    pad.pts.clear();
                    for (int i=0;i<legs;++i) for (double t : {0.,.5,1.}) {
                        const uint32_t id=uint32_t(pad.pts.size()+1);
                        pad.pts.push_back({100+(i%2 ? 120-120*t : 120*t),200+i*14.,10+.5*(i+.8*t),int(id),id});
                    }
                };
                auto all=[&](mapview::MapEvent& e) {
                    e.refs.clear();
                    for (const auto& q : pad.pts) e.refs.push_back({pad.area,q.id});
                };
                g_design.f={g_design.f.front()};
                mapview::MapEvent links{mapview::MapEvent::PreviewSelectedBake};
                links.elementId=pad.elementId;
                mapview::MapEvent whole{mapview::MapEvent::PreviewGameBake};
                whole.elementId=pad.elementId;

                // Copied points: Blue to Black in road order.
                switchback(4); all(links);
                const auto source=independent::Encode(g_editor.project);
                g_lockedColours=0xe0;            // Purple, Pink and Cyan are locked: four are free
                g_independent=true;
                PreviewGameBake(links);
                REQUIRE(g_map.gameBake && g_map.gameBake->road && g_map.gameBake->autoDivide && g_map.gameBake->parts.size()==4);
                REQUIRE(g_map.gameBake->pts.size()==18 && empty() && !g_importBusy && g_undo.Empty());
                for (int c=0;c<4;++c) REQUIRE(g_map.gameBake->parts[c].colour==c+1);
                const auto shown=*g_map.gameBake;
                // A colour locked after the preview stops the confirmation.
                g_independent=false;
                g_lockedColours=0xf0;
                ConfirmNativeBake(pad.elementId,1);
                REQUIRE(!g_importBusy && empty() && g_undo.Empty());
                // Three free colours for four sections.
                g_independent=true; g_map.gameBake.reset();
                PreviewGameBake(links);
                REQUIRE(!g_map.gameBake && empty() && !g_importBusy);
                REQUIRE(g_map.bakeError.find("Need at least 4 empty, unlocked colours. Available: 3.")!=std::string::npos);
                g_lockedColours=0xe0;
                g_map.gameBake=shown;
                g_independent=false;
                ConfirmNativeBake(pad.elementId,1);
                REQUIRE(g_importBusy);
                finish();
                REQUIRE(!g_importBusy && g_undo.Size()==1 && strstr(g_hud.msg,"4 road colours"));
                size_t at=0;
                for (int c=1;c<=4;++c) {
                    REQUIRE(areas[c].mode==1);
                    std::vector<stake::P> planted;
                    const auto* s=reinterpret_cast<const stake::Stick*>(areas[c].b);
                    for (int i=0;i<StickCount(c);++i,++at) {
                        REQUIRE(s[i].x==float(shown.pts[at].x) && s[i].z==float(shown.pts[at].z));
                        planted.push_back({s[i].x,s[i].z,s[i].mark});
                    }
                    REQUIRE(at==shown.parts[c-1].end && stake::GameKeepsOrder(planted));   // no shortcut between legs
                }
                Undo();
                REQUIRE(empty() && StickCount(0)==3 && g_undo.Empty() && independent::Encode(g_editor.project)==source);

                // The whole road as pads. The plain bake splits by itself.
                g_lockedColours=0;
                g_independent=true;
                PreviewGameBake(whole);
                REQUIRE(g_map.gameBake && !g_map.gameBake->road && g_map.gameBake->autoDivide && g_map.gameBake->parts.size()==5);
                g_map.gameBake.reset();
                g_lockedColours=0xe0;
                PreviewGameBake(whole);
                REQUIRE(!g_map.gameBake && empty() && g_map.bakeError.find("Need at least 5 empty, unlocked colours. Available: 4.")!=std::string::npos);
                // Combined project path. Preview and rejection leave the
                // authored crown and the live original completely untouched.
                pad.crown=2;
                const auto crownedSource=independent::Encode(g_editor.project);
                const auto liveBefore=pool[0][1];
                g_lockedColours=0;
                PreviewGameBake(whole);
                REQUIRE(g_map.gameBake && g_map.gameBake->autoDivide && !g_map.gameBake->road);
                const auto crowned=*g_map.gameBake;
                REQUIRE(crowned.parts.size()>1 && crowned.parts.size()<=5 && empty());
                REQUIRE(crowned.warning.find("overlap at joins")!=std::string::npos);
                size_t start=0;
                for (const auto& part:crowned.parts) {
                    REQUIRE(part.end>start && (part.end-start)%3==0 && part.end-start<=255);
                    start=part.end;
                }
                REQUIRE(start==crowned.pts.size());
                g_lockedColours=0xfe;
                PreviewGameBake(whole);
                REQUIRE(!g_map.gameBake && !g_importBusy && empty() && g_undo.Empty());
                REQUIRE(independent::Encode(g_editor.project)==crownedSource);
                g_lockedColours=0; PreviewGameBake(whole);
                REQUIRE(g_map.gameBake && SameBake(crowned,*g_map.gameBake));
                g_independent=false;
                ConfirmNativeBake(pad.elementId,1);
                REQUIRE(g_importBusy);
                finish();
                REQUIRE(!g_importBusy && g_undo.Size()==1);
                size_t plantedCount=0;
                for (const auto& part:crowned.parts) {
                    REQUIRE(!areas[part.colour].mode);
                    plantedCount+=StickCount(part.colour);
                    REQUIRE(plantedCount==part.end);
                }
                Undo();
                REQUIRE(empty() && StickCount(0)==3 && g_undo.Empty() && !memcmp(&liveBefore,&pool[0][1],sizeof liveBefore));
                REQUIRE(independent::Encode(g_editor.project)==crownedSource);
                pad.crown=0;
                g_independent=true;
                // More sections than an automatic split allows.
                g_lockedColours=0;
                switchback(6); all(links);
                for (const auto* e : {&links,&whole}) {
                    PreviewGameBake(*e);
                    REQUIRE(!g_map.gameBake && empty() && !g_importBusy && g_undo.Empty());
                    REQUIRE(g_map.bakeError.find("Automatic splits use up to 5. Available: 7.")!=std::string::npos);
                }
                // One colour is still enough for a gentle road.
                pad.pts={{100,200,10,1,1},{140,205,10,2,2},{180,225,10,3,3},{200,260,10,4,4}};
                all(links);
                PreviewGameBake(links);
                REQUIRE(g_map.gameBake && !g_map.gameBake->autoDivide && g_map.gameBake->parts.empty() && g_map.gameBake->pts.size()==4);
                g_map.gameBake.reset();

                // The same switchback already drawn in Game stakes.
                switchback(4);
                g_independent=false;
                road.pts=pad.pts;
                g_design.f={road};
                g_align={align::Build(road,0,[](const stake::P&){return 10.;},5)};
                g_bank={bank::Make(g_align.front(),0,20)};
                BakeRoad(0,&hostBake);
                REQUIRE(g_map.gameBake && g_map.gameBake->nativeBake && g_map.gameBake->parts.size()==5 && empty());
                const auto pads=*g_map.gameBake;
                g_map.gameBake.reset();
                BakeRoad(0,&pads,1);
                REQUIRE(g_importBusy);
                finish();
                REQUIRE(!g_importBusy && g_undo.Size()==1 && !areas[1].mode && !areas[5].mode && StickCount(5)>0);
                Undo();
                REQUIRE(empty() && StickCount(0)==3 && g_undo.Empty());
                g_lockedColours=0xe0;
                BakeRoad(0,&hostBake);
                REQUIRE(!g_map.gameBake && empty() && g_map.bakeError.find("Available: 4.")!=std::string::npos);
                g_lockedColours=0xfe; // keep the source editable, lock every destination
                g_map.ClearBakeFault();
                const auto beforeRefusal=DesignSig();
                BakeRoad(0,&hostBake);
                REQUIRE(g_map.bakeError.find("Need at least 5 empty, unlocked colours. Available: 0.")!=std::string::npos);
                REQUIRE(!g_map.gameBake && !g_importBusy && empty() && StickCount(0)==3 && g_undo.Empty());
                REQUIRE(DesignSig()==beforeRefusal);
                g_lockedColours=0;
                g_map.ClearBakeFault();
                for (int c=1;c<6;++c) g_roadBakes[c]={};
                for (int c=0;c<3;++c) areas[3+c]=original[c];
                puts("PASS switchback split, four road colours, five pads, refusals, confirm and undo");
            }
            pad=savedPad;
            areas[2]=originalSecond;
            puts("PASS multi-colour road preview, lock change, interruption, host and project planting, grouped undo");
        }
        api.Session = staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
        areas[1] = originalBlue;
        g_align = savedAlign; g_bank = savedBank; g_design = savedDesign; g_roadWidth = savedWidth;
        // A new lock, a changed destination or a guest session invalidates a bake.
        g_mapOpen = true;
        mapview::MapEvent direct{mapview::MapEvent::PlantMany};
        direct.name = pad.Code(); direct.elementId = pad.elementId;
        REQUIRE(PrepareGamePad(pad,direct) && direct.pts.size()==4 && direct.warning.empty());
        mapview::MapEvent confirm{mapview::MapEvent::ConfirmGameBake};
        confirm.elementId = pad.elementId; confirm.area = 1;
        g_map.edit = false; g_map.gameBake = direct; g_lockedColours = 0;
        MapEdit(confirm);
        REQUIRE(g_map.gameBake && !StickCount(1) && g_undo.Empty());
        g_map.edit = true;
        g_map.gameBake = direct; g_lockedColours = 255;
        MapEdit(confirm);
        REQUIRE(!g_map.gameBake && StickCount(1)==0 && g_undo.Empty());
        g_map.gameBake = direct; g_lockedColours = 2;
        MapEdit(confirm);
        REQUIRE(!g_map.gameBake && StickCount(1)==0 && StickCount(2)==0);
        g_map.gameBake = direct; g_lockedColours = 0;
        api.Session = [](int*) { return 1; };
        staging5::fixture::PublishMockRole(1,-1);
        MapEdit(confirm);
        REQUIRE(StickCount(1)==0 && g_undo.Empty());
        api.Session = staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
        g_map.gameBake = direct;
        const auto originalToast = api.Toast;
        static int hostToasts;
        hostToasts = 0;
        api.Toast = [](const char*) { ++hostToasts; };
        MapEdit(confirm);
        REQUIRE(!g_map.gameBake && StickCount(1)==4 && g_undo.Size()==1);
        REQUIRE(!hostToasts && strstr(g_hud.msg,"4 sticks planted") && strstr(g_hud.msg,"undo the whole pad"));
        Undo();
        REQUIRE(!StickCount(1) && StickCount(0)==3);
        REQUIRE(!hostToasts && strstr(g_hud.msg,"Undone"));
        api.Toast = originalToast;
        MapEdit(confirm);
        REQUIRE(!StickCount(1) && g_undo.Empty());
        mapview::MapEvent request{mapview::MapEvent::PreviewSelectedBake};
        request.elementId=pad.elementId;
        for (const auto& q : pad.pts) request.refs.push_back({pad.area,q.id});
        mapview::MapEvent selectedCopy{mapview::MapEvent::PlantMany};
        selectedCopy.name=pad.Code()+" selected points";
        selectedCopy.elementId=pad.elementId;
        std::string selectionWhy;
        pad.shapedPad=false;
        REQUIRE(PrepareSelectedBake(request,selectedCopy,selectionWhy) && selectedCopy.pts.size()==4);
        {
            using Choice = mapview::SourceChoice;
            const bool live = g_live;
            const auto savedSource = g_sourceClick;
            g_independent = true;
            g_live = false;
            g_sourceClick = Choice::None;
            MapEdit(request);
            REQUIRE(g_map.gameBake && g_map.gameBake->kind == request.kind && g_independent);
            REQUIRE(ProjectBakeDestination() == 1 && g_sourceClick == Choice::None && !StickCount(1));
            ++pad.pts.front().y;
            MapEdit(confirm);
            REQUIRE(!g_map.gameBake && g_sourceClick == Choice::None && !StickCount(1));
            --pad.pts.front().y;
            MapEdit(request);
            g_lockedColours = 2;
            MapEdit(confirm);
            REQUIRE(g_map.gameBake && g_sourceClick == Choice::None && !StickCount(1));
            g_lockedColours = 0;
            MapEdit(confirm);
            REQUIRE(g_independent && g_sourceClick == Choice::Configured && g_confirmProjectBake == 1 && !StickCount(1));
            g_map.gameBake.reset();
            g_confirmProjectBake = -1;
            g_sourceClick = savedSource;
            g_independent = false;
            g_live = live;
        }
        auto stale=selectedCopy;
        stale.pts.front().y+=1;
        g_map.gameBake=stale;
        MapEdit(confirm);
        REQUIRE(!StickCount(1) && g_undo.Empty());
        const auto sourceBefore=independent::Encode(g_editor.project);
        REQUIRE(!sourceBefore.empty());
        g_map.gameBake=selectedCopy;
        MapEdit(confirm);
        REQUIRE(!g_map.gameBake && StickCount(1)==4 && g_undo.Size()==1);
        Undo();
        REQUIRE(!StickCount(1) && StickCount(0)==3 && independent::Encode(g_editor.project)==sourceBefore);
        pad.shapedPad=true;
        // Issue #45: chosen S&D elements to chosen game colours through the native import.
        {
            const uint32_t padId = pad.elementId;
            auto& road = g_editor.project.Create(10,false);
            road.pts = {{0,40,8},{15,40,9},{30,45,10}};
            for (auto& q : road.pts) q.id = g_editor.project.nextId++;
            road.pts[1].r = 30;
            const uint32_t roadId = road.elementId;
            mapview::MapEvent plant{mapview::MapEvent::PlantProjectElements};
            plant.refs = {{2,roadId},{0,padId}};
            REQUIRE(reset() && TestConversionReview(plant.refs,pool[0][1])==0);
            // The first click is read-only. A stale preview cannot replace existing colours.
            stake_convert::Plan preview;
            REQUIRE(PlanProjectElements(plant.refs, preview, plant.value));
            REQUIRE(!g_importBusy && StickCount(0)==3 && StickCount(2)==0 && g_undo.Empty());
            REQUIRE(plant.value.find("sampled") != std::string::npos);
            auto stale = plant;
            stale.value.clear();
            MapEdit(stale);
            REQUIRE(!g_importBusy && StickCount(0)==3 && StickCount(2)==0 && g_undo.Empty());
            // Identical picks, count and notes cannot authorize new project geometry.
            REQUIRE(reset() && PlanProjectElements(plant.refs, preview, plant.value));
            auto& sourceHeight = g_editor.project.features.back().pts.front().y;
            const double reviewedHeight = sourceHeight;
            sourceHeight += .5;
            MapEdit(plant);
            REQUIRE(!g_importBusy && !splitCalls && g_undo.Empty() && strstr(g_hud.msg,"plan changed"));
            sourceHeight = reviewedHeight;
            REQUIRE(reset() && PlanProjectElements(plant.refs, preview, plant.value));
            const auto previousSave = g_atSave;
            g_atSave += "-renamed";
            MapEdit(plant);
            REQUIRE(!g_importBusy && !splitCalls && g_undo.Empty() && strstr(g_hud.msg,"site or save changed"));
            g_atSave = previousSave;
            // An empty destination fills after preview. Refuse the entire set,
            // even though the other colour and the project have not changed.
            REQUIRE(reset() && PlanProjectElements(plant.refs, preview, plant.value));
            pool[2][0] = {80,80,10,10,0,1};
            areas[2].e = 1; areas[2].next = 2;
            MapEdit(plant);
            REQUIRE(!g_importBusy && !splitCalls && StickCount(0)==3 && StickCount(2)==1 && g_undo.Empty());
            REQUIRE(reset() && PlanProjectElements(plant.refs, preview, plant.value));
            pool[0][0].x += 1;
            MapEdit(plant);
            REQUIRE(!g_importBusy && !splitCalls && pool[0][0].x==1 && g_undo.Empty());
            REQUIRE(reset() && PlanProjectElements(plant.refs, preview, plant.value));
            areas[3].mode = 0; // an unrelated change cannot invalidate either destination
            MapEdit(plant);
            REQUIRE(g_importBusy); StepImport();
            REQUIRE(!g_importBusy && StickCount(0)==4 && StickCount(2)==3 && areas[0].mode==0 && areas[2].mode==1 && g_undo.Size()==1);
            Undo();
            REQUIRE(StickCount(0)==3 && StickCount(2)==0);
            g_undo.Clear(); g_redo.Clear();
            // A stake left in place (Red) blocks a point closer than the game's gap. Nothing is planted.
            g_editor.project.features.back().pts[0] = {0.2,0,8,0,g_editor.project.features.back().pts[0].id};
            plant.refs = {{2,roadId}};
            MapEdit(plant);
            REQUIRE(!g_importBusy && StickCount(2)==0 && g_undo.Empty() && strstr(g_hud.msg,"stays"));
            g_editor.project.features.back().pts[0] = {0,40,8,0,g_editor.project.features.back().pts[0].id};
            g_lockedColours = 4;
            MapEdit(plant);
            REQUIRE(!g_importBusy && StickCount(2)==0 && strstr(g_hud.msg,"locked"));
            g_lockedColours = 0;
            plant.refs = {{2,roadId},{3,roadId}};
            MapEdit(plant);
            REQUIRE(!g_importBusy && StickCount(2)==0 && StickCount(3)==0);
            g_editor.project.features.pop_back();
        }
        REQUIRE(reset() && TestFileImportReview(api,root,pool[0][1])==0);
        g_map.edit = false; g_mapOpen = false;
        g_editor.undo.resize(5); g_editor.redo.resize(4);
        g_editor.undo.back().nextId = 77;
        SetHistoryLimit(2);
        REQUIRE(g_undo.Cap() == 2 && g_redo.Cap() == 2 && g_editor.undo.size() == 2 &&
                g_editor.redo.size() == 2 && g_editor.undo.back().nextId == 77);
        SetHistoryLimit(undo::kDefaultCap);
        g_editor = {}; g_projectLoaded = false; g_fromSticks = oldFrom;
        api.version = version; api.Session = oldSession;
        staging5::fixture::PublishMockRole(0,0);
    }
    REQUIRE(reset() && DeleteStick(0,1,2,2));
    const auto deletedHistory = g_undo.Size();
    EditKeys(false, nullptr, 6);
    REQUIRE(pool[0][0].mark == 11 && pool[0][1].mark == 13 && g_undo.Size() == deletedHistory && strstr(g_hud.msg,"gone"));
    EditKeys(false, nullptr, 1);
    REQUIRE(pool[0][0].mark == 11 && pool[0][1].mark == 13 && g_undo.Size() == deletedHistory && strstr(g_hud.msg,"gone"));
    REQUIRE(reset()); pool[0][1].steps = 200; pool[0][1].mark = 14;
    EditKeys(false, nullptr, 6);
    REQUIRE(pool[0][0].mark == 14 && pool[0][1].mark == 14 && pool[0][2].mark == 14 && g_undo.Size() == 1);
    REQUIRE(reset()); EditKeys(false, nullptr, 6);
    REQUIRE(pool[0][0].mark == 10 && pool[0][1].mark == 10 && pool[0][2].mark == 10 && g_undo.Size() == 1);
    // A matching level does not create undo history or discard existing redo.
    Undo(); REQUIRE(g_undo.Empty() && g_redo.Size() == 1);
    for (int i=0; i<3; ++i) pool[0][i].base = pool[0][i].mark = 10;
    g_liveSig = 0; REQUIRE(LiveSticks(&g_design, &g_liveSig));
    EditKeys(false, nullptr, 6);
    REQUIRE(g_undo.Empty() && g_redo.Size() == 1);
    // Locked and busy edits keep their refusal notice and produce no history.
    REQUIRE(reset()); g_lockedColours = 1; EditKeys(false, nullptr, 6);
    REQUIRE(g_undo.Empty() && strstr(g_hud.msg, "locked"));
    g_lockedColours = 0; g_importBusy = true; EditKeys(false, nullptr, 1);
    REQUIRE(g_undo.Empty() && strstr(g_hud.msg, "import")); g_importBusy = false;
    REQUIRE(reset());
    // Three wheel notches delivered in one frame and their independent undo.
    l10n::Line value{};
    size_t fi = 0, pi = 0;
    REQUIRE(g_design.At(g_stake, &fi, &pi));
    REQUIRE(RadialValue(0, fi, pi, value) && value.text == "Height  10.00 m");
    for (int i=0; i<3; ++i) EditKeys(false, nullptr, 1);
    REQUIRE(std::fabs(pool[0][1].mark - 10.3) < .001 && g_undo.Size() == 3);
    REQUIRE(RadialValue(0, fi, pi, value) && value.text == "Height  10.30 m");
    readout::standard = true;
    REQUIRE(RadialValue(0, fi, pi, value) && value.text == "Height  33.79 ft");
    readout::standard = false;
    Undo(); REQUIRE(std::fabs(pool[0][1].mark - 10.2) < .001);
    Undo(); REQUIRE(std::fabs(pool[0][1].mark - 10.1) < .001);
    Undo(); REQUIRE(std::fabs(pool[0][1].mark - 10.0) < .001);
    Redo(); Redo(); Redo(); REQUIRE(std::fabs(pool[0][1].mark - 10.3) < .001 && g_undo.Size() == 3);
    // The configured 3 cm step rounds to two 2 cm game increments, against a non-round ground base.
    REQUIRE(reset()); pool[0][1].base = pool[0][1].mark = 10.125f;
    api.Setting = [](const char*,const char* key,char* out,int n) {
        if (strcmp(key,"edit step")) return 0;
        snprintf(out,n,"0.03"); return 1;
    };
    for (int i=0; i<3; ++i) EditKeys(false, nullptr, 1);
    REQUIRE(pool[0][1].steps == 6 && std::fabs(pool[0][1].mark - 10.245) < .001 && g_undo.Size() == 3);
    for (int i=0; i<3; ++i) EditKeys(false, nullptr, 2);
    REQUIRE(pool[0][1].steps == 0 && std::fabs(pool[0][1].mark - 10.125) < .001 && g_undo.Size() == 6);
    EditKeys(false, nullptr, 2); // Native marks can be below the planted base.
    REQUIRE(pool[0][1].steps == -2 && std::fabs(pool[0][1].mark - 10.085) < .001 && g_undo.Size() == 7);
    api.Setting = savedSetting;
    // The existing finite-height bound refuses in either direction without an undo step.
    REQUIRE(reset()); pool[0][1].base = pool[0][1].mark = 9999.98f;
    EditKeys(false, nullptr, 1);
    REQUIRE(pool[0][1].mark == 9999.98f && g_undo.Empty());
    REQUIRE(reset()); pool[0][1].base = pool[0][1].mark = -9999.98f;
    EditKeys(false, nullptr, 2);
    REQUIRE(pool[0][1].mark == -9999.98f && g_undo.Empty());
    g_undo.Clear(); g_redo.Clear(); g_areas = 0; g_live = false; g_design = {};
    return 0;
}
static int TestNativeUndoSafety(MLApi& api) {
    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes();
    auto* areas = reinterpret_cast<Area*>(bytes);
    const float step = .02f, gap = .5f;
    memcpy(bytes+0x42c, &step, sizeof step); memcpy(bytes+0x448, &gap, sizeof gap);
    stake::Stick pool[8][16]{};
    splitAreas = areas; gfn::g_edit = FixtureSplitEdit;
    auto refresh = [&] {
        g_areas = uintptr_t(areas); g_live = true; g_liveSig = 0;
        return LiveSticks(&g_design, &g_liveSig);
    };
    auto reset = [&] {
        for (int i=0; i<8; ++i) areas[i] = CountedFixture(1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+16));
        for (int i=0; i<3; ++i) pool[0][i] = {float(i*10),0,10,10,0,uint32_t(i+1)};
        areas[0].next = 4; areas[0].e = 3;
        splitCalls = refusePullAt = splitRefuseSourceAt = splitRefuseDestinationAt = 0;
        splitRefuseSource = false; plantFault = PlantFault::None; plantFaultAt = 0;
        g_undo.Clear(); g_redo.Clear(); g_design = {}; g_loops = {}; g_roadPaths = {};
        return refresh();
    };
    // Grade Sticks change the native records without adding to the mod's history.
    auto game = [&](int area, int kind, unsigned id, float x = 0, float z = 0) {
        gfn::StickOp op{}; op.area = uint8_t(area); op.kind = uint8_t(kind); op.id = id;
        op.x = x; op.z = z; op.y = 8; op.road = uint8_t(id);
        return gfn::Edit(g_areas, op) && refresh();
    };
    auto move = [&] { return MoveStick(0,1,10,10,NAN,2) && refresh(); };
    {   // Direct writes skip the game's apply. While hosting they must flag the colour for the guests.
        auto* g=activeCase.image.data();
        api.Session=staging5::fixture::Host;
        staging5::fixture::PublishMockRole(1,0);
        const auto offset = std::exchange(dtg::g_areasOff,0x1650u);
        const auto shareWas = std::exchange(gfn::g_share,true);
        auto* fixture = areas;
        areas = reinterpret_cast<Area*>(g+0x1650);
        memcpy(g+0x1650+0x42c,&step,sizeof step); memcpy(g+0x1650+0x448,&gap,sizeof gap);
        splitAreas = areas;
        auto& sent = g[0x1A79];
        g[0x163B8] = g[0x1A5C] = 1; // leave the independent native host marker false
        REQUIRE(reset() && move() && !sent);
        g[0x15B39] = 1;
        REQUIRE(reset() && move() && sent==1);
        sent = 0; Undo();
        REQUIRE(sent==1 && pool[0][1].z==0);
        sent = 0;
        REQUIRE(refresh() && SetHeights({{0,1,2,11}})==1 && sent==1);
        sent = 0;
        REQUIRE(reset() && MoveAllSticks(1,1)==3 && sent==1); // only colours that hold stakes
        sent = 0; gfn::g_share = false;
        REQUIRE(reset() && move() && !sent); // unknown game code: never write
        dtg::g_areasOff = offset; gfn::g_share = shareWas;
        areas = splitAreas = fixture;
        api.Session=staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
    }
    REQUIRE(reset() && move() && game(1,gfn::kPlant,0,10,0));
    Undo(); REQUIRE(pool[0][1].z==10 && pool[1][0].z==0 && g_undo.Size()==1 && g_redo.Empty());
    REQUIRE(game(1,gfn::kPull,1));
    Undo(); REQUIRE(pool[0][1].z==0 && g_undo.Empty() && g_redo.Size()==1);
    REQUIRE(game(0,gfn::kPlant,0,10,10));
    Redo(); REQUIRE(pool[0][1].z==0 && g_undo.Empty() && g_redo.Size()==1);
    REQUIRE(game(0,gfn::kPull,4) && game(0,gfn::kPlant,0,10.5f,10));
    Redo(); REQUIRE(pool[0][1].z==10 && g_redo.Empty()); // exactly at the gap
    REQUIRE(reset() && move() && game(0,gfn::kPull,2) && game(0,gfn::kPlant,0,10,0));
    auto replaced = std::to_array(pool[0]);
    Undo(); REQUIRE(!memcmp(replaced.data(),pool[0],sizeof pool[0]) && g_undo.Empty() && g_redo.Empty());
    REQUIRE(reset() && move());
    areas[7].mode=2; Undo(); areas[7].mode=1;
    REQUIRE(g_undo.Size()==1 && g_redo.Empty() && pool[0][1].z==10);
    Undo(); REQUIRE(pool[0][1].z==0);

    REQUIRE(reset() && MoveAllSticks(10,0)==3 && game(1,gfn::kPlant,0,0,0));
    Undo(); REQUIRE(pool[0][0].x==10 && pool[0][1].x==20 && pool[0][2].x==30 && g_undo.Size()==1);
    REQUIRE(game(1,gfn::kPull,1));
    Undo(); REQUIRE(pool[0][0].x==0 && pool[0][1].x==10 && pool[0][2].x==20);
    {
        UndoGroup swap("Swap");
        REQUIRE(MoveStick(0,0,10,0,NAN,1,false,nullptr,nullptr,true));
        REQUIRE(MoveStick(0,1,0,0,NAN,2,false,nullptr,nullptr,true));
    }
    Undo(); REQUIRE(pool[0][0].x==0 && pool[0][1].x==10);
    Redo(); REQUIRE(pool[0][0].x==10 && pool[0][1].x==0);

    REQUIRE(reset() && DeleteStick(0,1,2) && game(0,gfn::kMode,0));
    Undo(); REQUIRE(!areas[0].mode && StickCount(0)==2 && g_undo.Size()==1);
    REQUIRE(game(0,gfn::kMode,1));
    Undo(); REQUIRE(areas[0].mode && StickCount(0)==3 && pool[0][2].id==4);
    REQUIRE(reset() && ClearColour(0)==3 && game(0,gfn::kMode,0) && game(0,gfn::kPlant,0,25,20));
    Undo(); REQUIRE(!areas[0].mode && StickCount(0)==1 && pool[0][0].id==4 && g_undo.Size()==1);
    REQUIRE(game(0,gfn::kPull,4));
    Undo(); REQUIRE(areas[0].mode && StickCount(0)==3 && g_undo.Empty());
    Redo(); REQUIRE(StickCount(0)==0 && g_redo.Empty());

    // Redrawing after the last point of a branch is deleted removes that
    // chain from the current path. Undo must not auto-append it to the trunk.
    using E = mapview::MapEvent;
    auto edit = [&](E event) {
        MapEdit(event);
        if (!refresh()) return false;
        BuildAlignments();
        return true;
    };
    REQUIRE(reset());
    auto& path = g_roadPaths.col[0];
    auto starter = [&](uint32_t id) {
        return path.manual && path.chains.size()==2 && path.chains[0].ids.size()==3 &&
               path.chains[1].ids==std::vector<uint32_t>{id};
    };
    E branch{E::PathBranchSame}; branch.area=0; branch.x=10; branch.z=10; branch.y=10;
    REQUIRE(edit(branch) && starter(4));
    E remove{E::Delete}; remove.stake=independent::Index(g_design,{0,4});
    REQUIRE(edit(remove) && StickCount(0)==3 && path.chains.size()==1);
    REQUIRE(game(1,gfn::kPlant,0,10,10) && edit(E{E::Undo}) && g_undo.Size()==2 && g_redo.Empty());
    REQUIRE(game(1,gfn::kPull,1) && edit(E{E::Undo}) && starter(5));
    REQUIRE(edit(E{E::Undo}) && !path.manual && StickCount(0)==3);
    REQUIRE(edit(E{E::Redo}) && starter(6));
    REQUIRE(edit(E{E::Redo}) && StickCount(0)==3 && path.chains.size()==1);
    REQUIRE(edit(E{E::Undo}) && starter(7));
    REQUIRE(reset() && game(0,gfn::kPlant,0,10,10) && game(0,gfn::kPlant,0,15,15));
    path = {true, {{{1,2,3}}, {{4,5},false,2}}, {}};
    REQUIRE(refresh());
    E batch{E::DeleteMany}; batch.refs={{0,4},{0,5}};
    REQUIRE(edit(batch) && path.chains.size()==1 && g_undo.Size()==1);
    REQUIRE(edit(E{E::Undo}) && path.chains.size()==2 && path.chains[1].tieStartId==2 &&
            path.chains[1].ids==std::vector<uint32_t>({6,7}));
    REQUIRE(edit(E{E::Redo}) && StickCount(0)==3 && path.chains.size()==1);
    g_roadPaths = {};
    gfn::g_edit = nullptr; splitAreas = nullptr; g_areas = 0; g_live = false; g_design = {};
    g_undo.Clear(); g_redo.Clear(); g_stake = kNoStake; g_pickArea = -1;
    return 0;
}
static int TestPlantReadback(MLApi& api) {
    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes();
    auto* areas = reinterpret_cast<Area*>(bytes);
    const float step = .02f; memcpy(bytes+0x42c, &step, sizeof step);
    stake::Stick pool[8][16]{};
    splitAreas = areas; gfn::g_edit = FixtureSplitEdit; g_live = true;
    auto refresh = [&]() {
        g_areas = uintptr_t(areas); g_liveSig = 0; g_stickSearchAt = GetTickCount64();
        return LiveSticks(&g_design, &g_liveSig);
    };
    auto reset = [&](PlantFault fault, int at = 1) {
        plantAttempts = splitCalls = splitSourcePlants = splitDestinationPlants = 0;
        splitRefuseSourceAt = splitRefuseDestinationAt = 0; splitRefuseSource = false;
        plantFault = fault; plantFaultAt = at;
        for (int i=0; i<8; ++i) areas[i] = CountedFixture(1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+16));
        for (int i=0; i<4; ++i) pool[0][i] = {float(i*10),0,10,10,0,uint32_t(i+1)};
        areas[0].next = 5; areas[0].e = 4;
        g_undo.Clear(); g_redo.Clear(); g_loops = {}; g_roadPaths = {}; g_design = {};
        return refresh();
    };
    auto warning = [] { return strstr(g_hud.msg, "ID") && strstr(g_hud.msg, "check"); };
    // Another colour failing validation cannot orphan the new stick or
    // make Redo use the pre-delete ID. Restore its readability after Undo.
    REQUIRE(reset(PlantFault::OtherArea) && DeleteStick(0,3,4));
    Undo(); areas[7].mode = 1; REQUIRE(refresh());
    REQUIRE(plantAttempts==1 && g_redo.Size()==1 && g_redo.At(0)[0].old.id==5 && pool[0][3].id==5);
    Redo(); REQUIRE(StickCount(0)==3 && g_redo.Empty());
    mapview::MapEvent split{mapview::MapEvent::SplitRoad}; split.refs={{0,2},{0,3}}; split.area=1;
    for (int at : {1,2}) {
        REQUIRE(reset(PlantFault::OtherArea, at)); MapEdit(split);
        areas[7].mode = 1; REQUIRE(refresh());
        REQUIRE(StickCount(0)==4 && !StickCount(1) && g_undo.Empty());
    }
    // A true return can never justify guessing the previous last stick,
    // the counter, or an unrelated append. A new edit invalidates redo.
    for (auto fault : {PlantFault::TargetArea, PlantFault::NoAppend, PlantFault::WrongId, PlantFault::WrongPosition}) {
        REQUIRE(reset(fault)); g_redo.Push({Was{0,0,pool[0][0]}});
        REQUIRE(!AddStick(0,40,0,10) && warning() && g_undo.Empty() && g_redo.Empty());
        REQUIRE(plantAttempts==1 && splitCalls==1 && pool[0][3].id==4);
    }
    REQUIRE(reset(PlantFault::TargetArea) && DeleteStick(0,3,4));
    Undo(); REQUIRE(warning() && g_redo.Empty() && g_undo.Empty() && plantAttempts==1);
    areas[0].mode = 1; REQUIRE(refresh() && StickCount(0)==4);
    Undo(); Redo(); REQUIRE(plantAttempts==1 && StickCount(0)==4);
    // If the destination is unreadable, keep the known source removal
    // for recovery. Never immediately replant into an uncertain position.
    REQUIRE(reset(PlantFault::TargetArea)); MapEdit(split);
    REQUIRE(warning() && plantAttempts==1 && g_undo.Size()==1 && g_undo.At(0).size()==1 && g_undo.At(0)[0].removed);
    areas[1].mode = 1; REQUIRE(refresh() && StickCount(0)==3 && StickCount(1)==1);
    // An accepted but unreadable source rollback must not be queued again.
    REQUIRE(reset(PlantFault::TargetArea,2)); splitRefuseDestinationAt = 1; MapEdit(split);
    REQUIRE(warning() && plantAttempts==2 && g_undo.Empty());
    areas[0].mode = 1; REQUIRE(refresh() && StickCount(0)==4 && !StickCount(1));
    mapview::MapEvent many{mapview::MapEvent::PlantMany}; many.area=1; many.road=true;
    many.pts={{50,0,11},{60,0,12},{70,0,13}};
    // MAN-PARTIAL-1. A native pull bypasses the mod's history. Remove an
    // interior stake so the next stake also changes its slot in the array.
    {
        REQUIRE(reset(PlantFault::None));
        auto road = many;
        road.pts.push_back({80,0,14});
        MapEdit(road);
        REQUIRE(StickCount(1)==4 && g_undo.Size()==1);
        const auto label = g_undo.TopLabel();
        REQUIRE(MoveStick(1,1,60,8,NAN,2) && g_undo.Size()==2);
        gfn::StickOp pull{};
        pull.kind=gfn::kPull; pull.area=1; pull.id=2;
        REQUIRE(FixtureSplitEdit(nullptr,&pull) && refresh());
        Undo();
        REQUIRE(strstr(g_hud.msg,"Cannot undo") && strstr(g_hud.msg,"missing"));
        REQUIRE(StickCount(1)==3 && g_undo.Size()==1 && g_redo.Empty());
        Undo();
        REQUIRE(!StickCount(1) && strstr(g_hud.msg,"Partial undo") && strstr(g_hud.msg,"Applied 3 of 4"));
        REQUIRE(g_redo.TopLabel()=="part of "+label);
        Redo();
        REQUIRE(StickCount(1)==3 && StickCount(0)==4 && g_redo.Empty());
        REQUIRE(strstr(g_hud.msg,("Redone part of "+label).c_str()));
        for (int i=0;i<3;++i) {
            const auto& original = road.pts[i==0 ? 0 : i+1];
            const auto& restored = pool[1][i];
            REQUIRE(restored.x==original.x && restored.z==original.z && restored.mark==original.y);
        }
    }
    REQUIRE(reset(PlantFault::TargetArea,2)); MapEdit(many);
    REQUIRE(warning() && plantAttempts==2 && g_undo.Size()==1 && g_undo.At(0).size()==1);
    areas[1].mode = 1; REQUIRE(refresh() && StickCount(1)==2);
    Undo(); REQUIRE(StickCount(1)==1 && pool[1][0].id==2);
    mapview::MapEvent branch{mapview::MapEvent::PathBranchSame}; branch.area=0; branch.x=40; branch.z=3; branch.y=12;
    REQUIRE(reset(PlantFault::TargetArea)); MapEdit(branch);
    REQUIRE(warning() && g_undo.Empty() && !g_roadPaths.col[0].manual && plantAttempts==1);
    REQUIRE(reset(PlantFault::TargetArea,2)); g_imp={}; g_imp.sticks={{1,true,50,0,11},{1,true,60,0,12},{1,true,70,0,13}};
    StartImport(); REQUIRE(g_importBusy); StepImport();
    REQUIRE(warning() && !g_importBusy && plantAttempts==2 && g_undo.Size()==1 && g_undo.At(0).size()==1);
    areas[1].mode=1; REQUIRE(refresh() && StickCount(1)==2);
    Undo(); REQUIRE(StickCount(1)==1 && pool[1][0].id==2);
    plantFault = PlantFault::None; plantFaultAt = 0; g_imp = {}; gfn::g_edit = nullptr; splitAreas = nullptr;
    g_undo.Clear(); g_redo.Clear(); g_live = false; g_liveSig = g_areas = g_stickSearchAt = 0; g_design = {};
    return 0;
}
// S&D roads have a surface even with two points. Check the actual heights before, during and after crown.
static int TestRoadCrown() {
    const bool independent = g_independent, curves = g_curves, bankPercent = readout::bankPercent;
    const double oldWidth = g_roadWidth, oldHalf = g_roadHalf, oldCurveR = g_curveR;
    g_independent = g_curves = true; g_editor = {};
    g_roadWidth = 6; g_roadHalf = g_roadWidth * .5;
    auto& road = g_editor.project.Create(0,false);
    road.pts = {{0,0,10},{40,0,10}}; road.pts[0].id = 1; road.pts[1].id = 2; g_editor.project.nextId = 3;
    auto refresh = [] { g_design = independent::Design(g_editor.project); RefreshGeometry(); return g_projSig; };
    const auto level = refresh();
    auto flat = [] {
        if (g_bank.size()!=1 || g_bank.front().crown!=0) return false;
        double y; std::string on;
        for (double z : {-2., 0., 2.})
            if (!proj::Elevation(g_proj,20,z,g_roadHalf,&y,&on) || std::fabs(y-10)>1e-9) return false;
        return true;
    };
    REQUIRE(flat());
    g_editor.project.features[0].crown = 2;
    REQUIRE(refresh() != level && g_bank.size() == 1 && std::fabs(g_bank.front().crown-.02)<1e-9);
    double y = 0; std::string on;
    REQUIRE(proj::Elevation(g_proj,20,2,g_roadHalf,&y,&on) && std::fabs(y-9.96) < 1e-9);
    REQUIRE(proj::Elevation(g_proj,20,-2,g_roadHalf,&y,&on) && std::fabs(y-9.96) < 1e-9);
    REQUIRE(proj::Elevation(g_proj,20,0,g_roadHalf,&y,&on) && std::fabs(y-10) < 1e-9);
    // Road curves off keeps the crown. A width on another road must not switch it on or off.
    g_curves = false;
    for (bool width : {false,true,false}) {
        g_editor.project.widths.clear();
        if (width) g_editor.project.widths[bank::RoadWidthKey(0,1,2)] = 6;
        refresh();
        REQUIRE(g_bank.size() == 1 && proj::Elevation(g_proj,20,2,g_roadHalf,&y,&on) && std::fabs(y-9.96) < 1e-9);
    }
    g_curves = true; refresh();
    mapview::MapEvent request{mapview::MapEvent::PreviewGameBake}, copy;
    request.elementId = g_editor.project.features[0].elementId;
    REQUIRE(PrepareProjectBake(request,copy) && copy.pts.size() == 6 && copy.coverage.size() == 4);
    REQUIRE(std::fabs(copy.pts[2].y-10) < 1e-6 && std::fabs(copy.pts[0].y-(10-.02*g_roadHalf)) < .011);
    const auto finished=copy;
    g_editor.project.features[0].rough=true;
    const auto roughSig=refresh();
    REQUIRE(g_bank.front().rough && !g_bank.front().Ridge());
    REQUIRE(proj::Elevation(g_proj,20,2,g_roadHalf,&y,&on) && std::fabs(y-10)<1e-9);
    copy={};
    REQUIRE(PrepareProjectBake(request,copy) && copy.rough && copy.pts.size()==4 && !SameBake(finished,copy));
    const auto roughPreview=copy;
    g_editor.project.features[0].rough=false;
    REQUIRE(refresh()!=roughSig && g_bank.front().Ridge());
    copy={}; REQUIRE(PrepareProjectBake(request,copy) && SameBake(finished,copy));
    auto stale=roughPreview; stale.rough=false;
    REQUIRE(!SameBake(stale,roughPreview)); // even equal heights need a new review
    g_editor.project.features[0].crown = 0;
    REQUIRE(refresh() == level && flat());
    stake::SetFall(g_editor.project.features[0].falls,1,2,{stake::FallMode::Right,2});
    for (bool curvesOn:{false,true}) {
        g_curves=curvesOn;
        REQUIRE(refresh()!=level);
        REQUIRE(proj::Elevation(g_proj,20,2,g_roadHalf,&y,&on) && std::fabs(y-9.96)<1e-9);
        REQUIRE(proj::Elevation(g_proj,20,-2,g_roadHalf,&y,&on) && std::fabs(y-10.04)<1e-9);
    }
    copy={}; REQUIRE(PrepareProjectBake(request,copy) && copy.pts.size()==4);
    g_editor.project.features[0].falls.clear();
    REQUIRE(refresh()==level && flat());
    {
        g_curves = true; g_curveR = 15;
        g_editor.project.features[0].pts = {{0,0,10},{40,0,10},{40,40,10}};
        g_editor.project.features[0].pts[0].id = 1; g_editor.project.features[0].pts[1].id = 2; g_editor.project.features[0].pts[2].id = 3;
        g_editor.project.features[0].pts[1].b = 12;
        g_editor.project.nextId = 4;
        refresh();
        auto bankMsg = []() -> std::string {
            const auto* rep = ValidationReport();
            if (!rep) return {};
            for (const auto& f : rep->findings) if (f.code == "bank-high") return f.message;
            return {};
        };
        readout::bankPercent = false;
        const std::string degText = bankMsg();
        REQUIRE(degText.find("6.8\xC2\xB0") != std::string::npos && degText.find("5.7\xC2\xB0") != std::string::npos);
        readout::bankPercent = true;
        const std::string pctText = bankMsg();
        REQUIRE(pctText.find("12.0%") != std::string::npos && pctText.find("10.0%") != std::string::npos);
        readout::bankPercent = false;
        REQUIRE(bankMsg() == degText);
    }
    readout::bankPercent = bankPercent; g_curveR = oldCurveR;
    g_roadWidth = oldWidth; g_roadHalf = oldHalf;
    g_editor = {}; g_design = {}; g_independent = independent; RefreshGeometry(); g_curves = curves;
    return 0;
}
static int TestDrawingRefusal(MLApi& api) {
    using E = mapview::MapEvent;
    g_map.Reset(); g_design = {}; g_editor = {}; g_independent = true; g_saveSolo = false;
    auto finish = [&](bool independent, bool start) {
        g_map.events.clear();
        if (start) {
            mapview::PenStart(g_map,1);
            g_map.pen.draft = {{0,0,10},{10,0,10},{20,0,10}};
        }
        mapview::MapInput in; in.design = &g_design; in.independent = independent;
        mapview::PenIn input; input.enter = true;
        mapview::PenUpdate(g_map,in,input);
        return g_map.events.size() == 1 && g_map.events[0].kind == E::PlantMany;
    };
    REQUIRE(finish(true,true)); MapEdit(g_map.events[0]); // Project identity is not ready.
    REQUIRE(g_editor.project.features.empty() && g_editor.undo.empty() && g_map.pen.kind == 1 && g_map.pen.draft.size() == 3);
    mapview::PenExit(g_map);

    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes();
    auto* areas = reinterpret_cast<Area*>(bytes);
    const float step = .02f, gap = .5f;
    memcpy(bytes+0x42c,&step,sizeof step); memcpy(bytes+0x448,&gap,sizeof gap);
    stake::Stick pool[8][16]{};
    auto reset = [&]() {
        for (int i=0; i<8; ++i) areas[i] = CountedFixture(1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+16));
        splitAreas = areas; g_areas = uintptr_t(areas); g_live = true; gfn::g_edit = FixtureSplitEdit;
        g_independent = false; g_projectLog.clear(); g_design = {}; g_undo.Clear(); g_redo.Clear();
        plantAttempts = splitCalls = splitSourcePlants = splitDestinationPlants = 0;
        splitRefuseSourceAt = splitRefuseDestinationAt = refusePullAt = 0; splitRefuseSource = false;
        plantFault = PlantFault::None; plantFaultAt = 0;
        g_map.Reset();
    };
    reset();
    g_live = false; REQUIRE(finish(false,true)); MapEdit(g_map.events[0]);
    REQUIRE(g_map.pen.kind == 1 && g_map.pen.draft.size() == 3 && g_undo.Empty());
    reset(); REQUIRE(finish(false,true));
    const E cancelled = g_map.events[0];
    mapview::PenExit(g_map); MapEdit(cancelled);
    REQUIRE(areas[0].e == 0 && g_undo.Empty() && plantAttempts == 0);
    REQUIRE(finish(false,true));
    const auto active = g_map.pendingPenId;
    MapEdit(cancelled); // A late result must not consume or plant the newer drawing.
    REQUIRE(g_map.pendingPenId == active && g_map.pendingPen && plantAttempts == 0);
    mapview::PenExit(g_map);
    reset(); splitRefuseSourceAt = 2;
    g_redo.Push({Was{0,0,stake::Stick{0,0,10,10,0,1}}});
    REQUIRE(finish(false,true)); MapEdit(g_map.events[0]);
    REQUIRE(areas[0].e == 0 && g_undo.Empty() && g_redo.Size() == 1 && g_map.pen.draft.size() == 3);
    splitRefuseSourceAt = 0; splitCalls = splitSourcePlants = 0;
    REQUIRE(finish(false,false)); MapEdit(g_map.events[0]);
    REQUIRE(areas[0].e == 3 && g_undo.Size() == 1 && g_redo.Empty() && g_map.pen.kind == 0 && !g_map.pendingPen);

    reset(); splitRefuseSourceAt = 2; refusePullAt = 4;
    g_redo.Push({Was{0,0,stake::Stick{0,0,10,10,0,1}}});
    REQUIRE(finish(false,true)); MapEdit(g_map.events[0]);
    REQUIRE(areas[0].e == 1 && g_undo.Empty() && g_redo.Empty() && g_map.pen.kind == 0 && !g_map.pendingPen);
    REQUIRE(strstr(g_hud.msg,"could not be taken back") != nullptr);

    reset(); plantFault = PlantFault::TargetArea; plantFaultAt = 2;
    g_redo.Push({Was{0,0,stake::Stick{0,0,10,10,0,1}}});
    REQUIRE(finish(false,true)); MapEdit(g_map.events[0]);
    REQUIRE(g_undo.Size() == 1 && g_redo.Empty() && g_map.pen.kind == 0 && !g_map.pendingPen);
    REQUIRE(strstr(g_hud.msg,"unknown ID") != nullptr && plantAttempts == 2);
    areas[0].mode = 1; Undo();
    REQUIRE(areas[0].e == 1 && pool[0][0].id == 2);

    mapview::LeaveEdit(g_map); plantFault = PlantFault::None; plantFaultAt = 0;
    gfn::g_edit = nullptr; splitAreas = nullptr; g_undo.Clear(); g_redo.Clear();
    g_live = false; g_areas = g_liveSig = 0; g_design = {};
    return 0;
}

static int TestMissingPendingNativePick(MLApi& api) {
    // Radial selection records the ID before Delete; a live refresh must not
    // redirect that pending pick to a different stick at the old index.
    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes();
    auto* areas = reinterpret_cast<Area*>(bytes);
    const float step=.02f, gap=.5f;
    memcpy(bytes+0x42c,&step,sizeof step); memcpy(bytes+0x448,&gap,sizeof gap);
    stake::Stick pool[8][16]{};
    for (int i=0;i<8;++i) areas[i]=CountedFixture(1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+16));
    for (int i=0;i<3;++i) pool[0][i]={float(i*10),0,10,10,0,uint32_t(i+1)};
    areas[0].next=4; areas[0].e=3;
    splitAreas=areas; splitCalls=refusePullAt=0;
    splitRefuseSourceAt=splitRefuseDestinationAt=0; splitRefuseSource=false;
    plantFault=PlantFault::None; plantFaultAt=0;
    g_areas=uintptr_t(areas); gfn::g_edit=FixtureSplitEdit; g_live=true; g_independent=false;
    g_design={}; g_liveSig=0; g_undo.Clear(); g_redo.Clear();
    REQUIRE(LiveSticks(&g_design,&g_liveSig));
    g_stake=independent::Index(g_design,{0,2}); REQUIRE(g_stake==1);
    g_pickArea=0; g_pickId=2;
    REQUIRE(DeleteStick(0,1,2));
    REQUIRE(LiveSticks(&g_design,&g_liveSig) && g_design.Stakes()==2);
    ResolveNativePendingPick();
    REQUIRE(g_stake==kNoStake && pool[0][0].mark==10 && pool[0][1].mark==10 && g_undo.Size()==1);
    g_stake=0; g_pickArea=0; g_pickId=3; ResolveNativePendingPick();
    REQUIRE(g_stake==1 && independent::At(g_design,g_stake).id==3);
    g_stake=0; ResolveNativePendingPick(); REQUIRE(g_stake==0);
    gfn::g_edit=nullptr; splitAreas=nullptr; g_undo.Clear(); g_redo.Clear();
    g_live=false; g_areas=g_liveSig=0; g_design={}; g_stake=kNoStake;
    return 0;
}

static int TestRadialGround(MLApi& api) {
    auto oldPos=api.PlayerPos; auto oldGround=dtg::g_ground;
    const auto oldLog=g_projectLog;
    api.PlayerPos=[](uintptr_t,double* p) { p[0]=50; p[1]=99; p[2]=50; return 1; };
    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes(); auto* areas=reinterpret_cast<Area*>(bytes);
    const float step=.02f,gap=.5f;
    memcpy(bytes+0x42c,&step,sizeof step); memcpy(bytes+0x448,&gap,sizeof gap);
    stake::Stick pool[8][16]{};
    for(int i=0;i<8;++i) areas[i]=CountedFixture(1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+16));
    splitAreas=areas; splitCalls=refusePullAt=0; splitRefuseSourceAt=splitRefuseDestinationAt=0;
    splitRefuseSource=false; plantFault=PlantFault::None; plantFaultAt=0;
    g_areas=uintptr_t(areas); gfn::g_edit=FixtureSplitEdit; g_live=true;
    g_projectLog.clear(); g_independent=false; g_undo.Clear(); g_redo.Clear(); dtg::g_ground=nullptr;
    PlacePointHere(uintptr_t(bytes),0,true);
    REQUIRE(areas[0].e==0 && g_undo.Empty() && strstr(g_hud.msg,"no ground elevation"));
    g_independent=true; g_editor={};
    PlacePointHere(uintptr_t(bytes),0,true);
    REQUIRE(g_editor.project.features.empty() && strstr(g_hud.msg,"no ground elevation"));
    g_independent=false; dtg::g_ground=[](uintptr_t,float,float){return 12.34f;};
    const auto validPos = api.PlayerPos;
    api.PlayerPos=[](uintptr_t,double* p) { p[0]=NAN; return 1; };
    PlacePointHere(uintptr_t(bytes),0,true);
    REQUIRE(areas[0].e==0 && g_undo.Empty() && strstr(g_hud.msg,"position unavailable"));
    api.PlayerPos=validPos;
    PlacePointHere(uintptr_t(bytes),0,true);
    REQUIRE(areas[0].e==1 && std::fabs(pool[0][0].mark-12.34f)<.011 && g_undo.Size()==1);
    {   // Alt+Insert adds to the element edited last, not to the selected one.
        static bool addKey;
        auto oldKey=api.KeyPressed;
        api.KeyPressed=[](const char*,const char* key) { return int(addKey && !strcmp(key,"add point here")); };
        const auto standing=[](uintptr_t,double* p) { p[0]=70; p[1]=99; p[2]=50; return 1; };
        const auto count=[&](int area) { return areas[area].e; };
        const auto site=uintptr_t(bytes);
        g_mapOpen=false; g_machine=0; addKey=true;
        REQUIRE(LiveSticks(&g_design,&g_liveSig));
        g_stake=kNoStake;
        api.PlayerPos=standing;
        AddPointKey(site,false,true);                    // typing or a blocked frame
        REQUIRE(count(0)==1);
        AddPointKey(site,false,false);
        REQUIRE(count(0)==2 && g_undo.Size()==2);
        REQUIRE(LiveSticks(&g_design,&g_liveSig));
        g_machine=1; AddPointKey(site,false,false); g_machine=0;
        REQUIRE(count(0)==2 && strstr(g_hud.msg,"Leave the machine"));
        g_lockedColours=1; AddPointKey(site,false,false); g_lockedColours=0;
        REQUIRE(count(0)==2);
        g_roadBakes[0].pad={{0,0,0}}; AddPointKey(site,false,false); g_roadBakes[0]={};
        REQUIRE(count(0)==2 && strstr(g_hud.msg,"baked pad"));
        g_undo.Clear(); AddPointKey(site,false,false);
        REQUIRE(count(0)==2 && strstr(g_hud.msg,"Edit or select a road or pad"));
        api.KeyPressed=oldKey;
    }
    api.PlayerPos=oldPos; dtg::g_ground=oldGround; g_projectLog=oldLog;
    gfn::g_edit=nullptr; splitAreas=nullptr; g_undo.Clear(); g_redo.Clear();
    g_live=false; g_areas=g_liveSig=0; g_design={}; g_pickArea=-1;
    return 0;
}

static int TestImportSafety(MLApi& api) {
    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes();
    auto* areas = reinterpret_cast<Area*>(bytes);
    const float step = .02f, gap = .5f;
    memcpy(bytes+0x42c, &step, sizeof step);
    memcpy(bytes+0x448, &gap, sizeof gap);
    stake::Stick pool[8][16]{};
    for (int a=0; a<8; ++a) areas[a] = CountedFixture(1,1,uintptr_t(pool[a]),uintptr_t(pool[a]),uintptr_t(pool[a]+16));
    for (int a=0; a<2; ++a) {
        for (int i=0; i<3; ++i) pool[a][i] = {float(a*30+i*5),float(i==1),10,10,0,uint32_t(i+1)};
        areas[a].e = 3; areas[a].next = 4;
    }
    areas[1].mode = 0;
    pool[2][0] = {50,0,10,10,0,1}; areas[2].e = 1; areas[2].next = 2;
    const auto original = std::to_array(pool[2]);
    const Area untouched = areas[2];
    auto sameThird = [&]() { return !memcmp(&untouched, &areas[2], sizeof(Area)) && !memcmp(original.data(), pool[2], sizeof(pool[2])); };
    splitAreas = areas; splitCalls = splitRefuseDestinationAt = splitRefuseSourceAt = 0; splitRefuseSource = false;
    g_areas = uintptr_t(areas); g_live = true; gfn::g_edit = FixtureSplitEdit;
    g_undo.Clear(); g_redo.Clear(); g_loops = {}; g_roadPaths = {}; g_roadWidths.clear();
    g_lockedColours = 1u << 2; // a locked colour outside the file stays in the gap check
    roadpath::SeedFromOrder(g_roadPaths.col[0], {3,2,1});
    auto refresh = [&]() { g_liveSig = 0; return LiveSticks(&g_design, &g_liveSig); };
    REQUIRE(refresh());
    // Exchange a road and pad. Both colours use the same original IDs and
    // every requested position is initially occupied by the other colour.
    stake::Share incoming;
    for (int i=0; i<3; ++i) for (int a=0; a<2; ++a) {
        const auto& s = pool[1-a][i];
        incoming.sticks.push_back({a, a==1, s.x, s.z, 12});
    }
    incoming.manualPath[1] = true;
    incoming.chains.push_back({1,false,-1,-1,false,false,{1,2,0}});
    std::string error;
    REQUIRE(stake::ReadShare(stake::ShareText(incoming), &g_imp, &error));
    auto layout = [&](bool swapped) {
        if (!refresh() || !sameThird() || StickCount(0)!=3 || StickCount(1)!=3) return false;
        for (int a=0; a<2; ++a) {
            const int src = swapped ? 1-a : a;
            if (areas[a].mode != uint32_t(src==0)) return false;
            for (int i=0; i<3; ++i) {
                const auto& s = pool[a][i];
                if (s.x!=src*30+i*5 || s.z!=float(i==1) || s.mark!=(swapped ? 12 : 10)) return false;
            }
        }
        const int a = swapped ? 1 : 0;
        const auto& path = g_roadPaths.col[a];
        return !g_roadPaths.col[1-a].manual && path.manual && path.chains.size()==1 &&
            path.chains[0].ids == std::vector<uint32_t>{pool[a][swapped?1:2].id, pool[a][swapped?2:1].id, pool[a][0].id};
    };
    REQUIRE(layout(false));
    StartImport(); REQUIRE(g_importBusy); StepImport();
    REQUIRE(!g_importBusy && g_impPulled==6 && g_impSkipped[0]==0 && g_impSkipped[1]==0 && layout(true));
    REQUIRE(g_undo.Size()==1); Undo(); REQUIRE(layout(false));
    Redo(); REQUIRE(layout(true)); Undo(); REQUIRE(layout(false));
    // Failure before the first removal must preserve both history stacks,
    // old path, modes and sticks. A live read failure is not an empty site.
    splitCalls = 0; areas[7].mode = 2; StartImport(); areas[7].mode = 1;
    REQUIRE(!g_importBusy && !splitCalls && g_impOps.empty() && g_undo.Empty() && g_redo.Size()==1 && layout(false));
    g_clearBusy = true; StartImport(); g_clearBusy = false;
    REQUIRE(!g_importBusy && !splitCalls && g_undo.Empty() && g_redo.Size()==1 && layout(false));
    refusePullAt = 1; StartImport(); REQUIRE(g_importBusy); StepImport(); refusePullAt = 0;
    REQUIRE(!g_importBusy && splitCalls==1 && g_undo.Empty() && g_redo.Size()==1 && layout(false));
    // Stop at a refused pull after the first colour was cleared. Do not
    // start planting or change the second colour. The removals are undoable.
    const auto second = std::to_array(pool[1]);
    splitCalls = 0; refusePullAt = 4; StartImport(); REQUIRE(g_importBusy); StepImport(); refusePullAt = 0;
    REQUIRE(!g_importBusy && splitCalls==4 && !StickCount(0) && g_impPulled==3 && g_undo.Size()==1 && sameThird());
    REQUIRE(!memcmp(second.data(),pool[1],sizeof(pool[1])) && !g_roadPaths.col[1].manual && refresh());
    Undo(); REQUIRE(layout(false));
    // Every candidate is blocked by the untouched colour. Do not discard
    // a whole road to import nothing. Refuse before touching either colour.
    splitCalls = 0;
    g_imp = {}; g_imp.sticks = {{0,true,50.25,0,10},{1,false,30,0,10},{0,true,50,0,10}};
    StartImport();
    REQUIRE(!g_importBusy && !splitCalls && g_impOps.empty() && g_undo.Empty() && g_redo.Size()==1 && layout(false));
    // A partial import is supported. A point exactly at the live gap can
    // plant, its blocked neighbour is skipped, and undo restores the road.
    g_imp.sticks = {{0,true,50.25,0,10},{0,true,50.5,0,10}};
    StartImport(); REQUIRE(g_importBusy); StepImport();
    REQUIRE(!g_importBusy && refresh() && g_impSkipped[0]==1 && StickCount(0)==1 && pool[0][0].x==50.5f && sameThird());
    Undo(); REQUIRE(layout(false));
    // The float distance rounds to the native threshold. Do not impose a
    // stricter double-precision refusal before the game checks the plant.
    g_imp.sticks = {{0,true,50.001,0.499999,10}};
    StartImport(); REQUIRE(g_importBusy); StepImport();
    REQUIRE(!g_importBusy && refresh() && !g_impSkipped[0] && StickCount(0)==1 && sameThird());
    Undo(); REQUIRE(layout(false));
    const float smaller = .25f; memcpy(bytes+0x448, &smaller, sizeof smaller);
    g_imp.sticks = {{0,true,50.25,0,10}};
    StartImport(); REQUIRE(g_importBusy); StepImport();
    REQUIRE(!g_importBusy && refresh() && !g_impSkipped[0] && StickCount(0)==1 && pool[0][0].x==50.25f && sameThird());
    Undo(); REQUIRE(layout(false));
    g_lockedColours = 0; g_imp = {}; gfn::g_edit = nullptr; splitAreas = nullptr;
    g_undo.Clear(); g_redo.Clear(); g_loops = {}; g_roadPaths = {}; g_live = false; g_liveSig = g_areas = 0; g_design = {};
    return 0;
}
static int TestSplitSafety(MLApi& api, const std::string& scratch) {
    const std::string oldFile = g_radiiFile; g_radiiFile = scratch + "\\split-safety-fixture.txt";
    NativeCase activeCase(api);
    auto* bytes=activeCase.Bytes();
    auto* areas = reinterpret_cast<Area*>(bytes);
    const float step = .02f; memcpy(bytes+0x42c, &step, sizeof step);
    stake::Stick pool[8][16]{};
    for (int i=0; i<8; ++i) areas[i] = CountedFixture(1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+16));
    for (int i=0; i<4; ++i) pool[0][i] = {float(10*i),0,float(10+i),float(10+i),0,uint32_t(i+1)};
    areas[0].e = 4; areas[0].next = 5;
    splitAreas = areas; splitCalls = splitRefuseDestinationAt = splitDestinationPlants = 0; splitRefuseSourceAt = splitSourcePlants = 0; splitRefuseSource = false;
    g_areas = uintptr_t(areas); g_live = true; gfn::g_edit = FixtureSplitEdit;
    g_undo.Clear(); g_redo.Clear(); g_loops = {}; g_roadPaths = {}; g_roadWidths.clear();
    g_liveSig = 0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    const auto initial = std::to_array(pool[0]);
    mapview::MapEvent split{mapview::MapEvent::SplitRoad}; split.refs={{0,2},{0,3}}; split.area=1;
    g_roadWidths[bank::RoadWidthKey(0,1,1)] = 8; // only first point owns the default; later points are extensions
    g_roadWidths[bank::RoadWidthKey(0,1,2)] = 9; // kept-side leg
    g_roadWidths[bank::RoadWidthKey(0,2,3)] = 7; // cut link
    g_roadWidths[bank::RoadWidthKey(0,3,4)] = 5; // moved-side leg
    g_roadWidths[bank::RoadWidthKey(2,1,1)] = 11; // another colour stays unchanged
    MapEdit(split);
    REQUIRE(splitCalls > 0 && g_undo.Size() == 1 && areas[0].e == 2 && areas[1].e == 2);
    auto checkSplitWidths = [&]() {
        g_liveSig=0; if (!LiveSticks(&g_design,&g_liveSig) || g_design.f.size()!=2) return false;
        const auto& a=g_design.f[0]; const auto& b=g_design.f[1];
        if (a.area!=0 || b.area!=1 || a.pts.size()!=2 || b.pts.size()!=2) return false;
        for (const auto& [key, value] : g_roadWidths) {
            const auto [area, x, y] = key;
            const auto* road = area == 0 ? &a : area == 1 ? &b : nullptr;
            if (!road) continue;
            auto onRoad = [&](uint32_t id) { return id == road->pts[0].id || id == road->pts[1].id; };
            if (!onRoad(x) || !onRoad(y)) return false; // no cut-link or old-ID residue
        }
        auto renderedWidth = [&](const stake::Feature& f) {
            align::Alignment al; al.area=f.area; al.pts=f.pts;
            const double fallback = DefaultWidth(f);
            const std::vector<bank::Width> legs{SegmentWidth(f.area,f.pts[0].id,f.pts[1].id,fallback)};
            const auto surface = bank::Make(al, {}, 20, 1, nullptr, legs);
            return bank::WidthAt(surface,surface.total*0.5,fallback);
        };
        return DefaultWidth(a)==8 && DefaultWidth(b)==8 &&
            renderedWidth(a)==9 && renderedWidth(b)==5 &&
            g_roadWidths.size()==7 && g_roadWidths.at(bank::RoadWidthKey(2,1,1))==11;
    };
    auto checkWholeWidths = [&]() {
        g_liveSig=0; if (!LiveSticks(&g_design,&g_liveSig) || g_design.f.size()!=1) return false;
        const auto& f=g_design.f[0]; if (f.pts.size()!=4 || DefaultWidth(f)!=8) return false;
        return SegmentWidth(0,f.pts[0].id,f.pts[1].id,8)==9 &&
            SegmentWidth(0,f.pts[1].id,f.pts[2].id,8)==7 &&
            SegmentWidth(0,f.pts[2].id,f.pts[3].id,8)==5 &&
            g_roadWidths.size()==5 && g_roadWidths.at(bank::RoadWidthKey(2,1,1))==11 &&
            std::none_of(g_roadWidths.begin(),g_roadWidths.end(),[](const auto& kv){return std::get<0>(kv.first)==1;});
    };
    REQUIRE(checkSplitWidths());
    Undo(); REQUIRE(checkWholeWidths());
    Redo(); REQUIRE(checkSplitWidths());
    // During Undo the second source replant can fail. Dependent width records
    // remain queued until the missing stick is restored, then both partial
    // inverse steps can be redone without losing either side's footprint.
    splitRefuseSourceAt=2; splitSourcePlants=0;
    Undo(); REQUIRE(g_undo.Size()==1 && areas[0].e==3 && areas[1].e==0);
    splitRefuseSourceAt=0; Undo(); REQUIRE(checkWholeWidths());
    Redo(); Redo(); REQUIRE(checkSplitWidths());
    Undo(); Undo(); REQUIRE(checkWholeWidths());
    Redo(); // the first partial inverse
    splitRefuseDestinationAt=2; splitDestinationPlants=0;
    Redo(); // second destination replant refuses; dependent widths must wait
    REQUIRE(g_redo.Size()==1 && areas[1].e==1);
    splitRefuseDestinationAt=0; Redo(); REQUIRE(checkSplitWidths());
    Undo(); Undo(); Undo(); REQUIRE(checkWholeWidths());
    // Opposite case: the sole default owner moves, and the retained side is all extensions.
    memcpy(pool[0],initial.data(),sizeof pool[0]); areas[0].e=4; areas[0].next=5;
    areas[1].e=0; areas[1].next=1; g_undo.Clear(); g_redo.Clear(); splitCalls=0;
    g_roadWidths.clear();
    g_roadWidths[bank::RoadWidthKey(0,4,4)]=8;
    g_roadWidths[bank::RoadWidthKey(0,1,2)]=9;
    g_roadWidths[bank::RoadWidthKey(0,2,3)]=7;
    g_roadWidths[bank::RoadWidthKey(0,3,4)]=5;
    g_roadWidths[bank::RoadWidthKey(2,1,1)]=11;
    g_liveSig=0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    MapEdit(split); REQUIRE(checkSplitWidths());
    Undo(); REQUIRE(checkWholeWidths());
    REQUIRE(g_roadWidths.count(bank::RoadWidthKey(0,g_design.f[0].pts[3].id,g_design.f[0].pts[3].id)) == 1);
    REQUIRE(!g_roadWidths.count(bank::RoadWidthKey(0,g_design.f[0].pts[0].id,g_design.f[0].pts[0].id)));
    // Restore the initial fixture for the independent refusal cases below.
    memcpy(pool[0],initial.data(),sizeof pool[0]); areas[0].e=4; areas[0].next=5;
    areas[1].e=0; areas[1].next=1; g_undo.Clear(); g_redo.Clear(); splitCalls=0;
    g_roadWidths.clear(); g_liveSig=0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    {   // One-sided legs: the same edges survive undo, a replaced stick and both directions of a split.
        auto legSides = [](size_t f, size_t i) {
            const auto& r=g_design.f[f];
            return SegmentSides(r.area,r.pts[i].id,r.pts[i+1].id,6);
        };
        mapview::MapEvent sides{mapview::MapEvent::SegmentSides};
        sides.refs={{0,4},{0,3}}; sides.x=3; sides.z=8; // named against the road's direction
        MapEdit(sides);
        REQUIRE(legSides(0,2)==bank::Sides(3,8) && g_undo.Size()==1);
        MapEdit(sides); REQUIRE(g_undo.Size()==1); // no change, no step
        sides.x=0; MapEdit(sides); REQUIRE(legSides(0,2)==bank::Sides(3,8) && g_undo.Size()==1);
        mapview::MapEvent full{mapview::MapEvent::SegmentWidth}; full.refs={{0,3},{0,4}}; full.value="12";
        MapEdit(full); REQUIRE(legSides(0,2)==bank::Sides(3.5,8.5));
        Undo(); REQUIRE(legSides(0,2)==bank::Sides(3,8));
        Undo(); REQUIRE(g_roadWidths.empty());
        Redo(); REQUIRE(legSides(0,2)==bank::Sides(3,8));
        REQUIRE(RemapRoadWidths(0,3,50) && SegmentSides(0,50,4,6)==bank::Sides(3,8)); // 50 sorts after 4
        REQUIRE(RemapRoadWidths(0,50,3) && legSides(0,2)==bank::Sides(3,8));
        MapEdit(split); g_liveSig=0; REQUIRE(LiveSticks(&g_design,&g_liveSig) && g_design.f.size()==2);
        REQUIRE(legSides(1,0)==bank::Sides(3,8));
        Undo(); g_liveSig=0; REQUIRE(LiveSticks(&g_design,&g_liveSig) && g_design.f.size()==1);
        REQUIRE(legSides(0,2)==bank::Sides(3,8));
        memcpy(pool[0],initial.data(),sizeof pool[0]); areas[0].e=4; areas[0].next=5;
        areas[1].e=0; areas[1].next=1; g_undo.Clear(); g_redo.Clear(); splitCalls=0;
        g_roadWidths.clear(); g_liveSig=0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    }
    roadpath::SeedFromOrder(g_roadPaths.col[0], {1,2,3,4});
    g_liveSig = 0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    const auto sourcePath = g_roadPaths.col[0];
    MapEdit(split);
    REQUIRE(splitCalls == 0 && g_undo.Empty() && g_roadPaths.col[0] == sourcePath);
    REQUIRE(strstr(g_hud.msg,"manual") != nullptr || strstr(g_hud.msg,"Manual") != nullptr);
    g_roadPaths = {};
    roadpath::SeedFromOrder(g_roadPaths.col[1], {7,8});
    g_liveSig = 0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    const auto destinationPath = g_roadPaths.col[1];
    MapEdit(split);
    REQUIRE(splitCalls == 0 && g_undo.Empty() && g_roadPaths.col[1] == destinationPath);
    REQUIRE(strstr(g_hud.msg,"manual") != nullptr || strstr(g_hud.msg,"Manual") != nullptr);
    g_roadPaths = {};
    g_roadWidths[bank::RoadWidthKey(1,7,8)] = 4; // empty destination can retain old width choices
    g_liveSig = 0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    MapEdit(split);
    REQUIRE(splitCalls == 0 && g_undo.Empty() && strstr(g_hud.msg,"width") != nullptr);
    REQUIRE(g_roadWidths.at(bank::RoadWidthKey(1,7,8)) == 4);
    g_roadWidths.clear();
    g_roadWidths[bank::RoadWidthKey(0,3,99)] = 4; // orphaned source history is ambiguous
    MapEdit(split);
    REQUIRE(splitCalls == 0 && g_undo.Empty() && strstr(g_hud.msg,"history") != nullptr);
    REQUIRE(g_roadWidths.at(bank::RoadWidthKey(0,3,99)) == 4);
    g_roadWidths.clear();
    g_roadWidths[bank::RoadWidthKey(0,98,99)] = 4; // preserve unrelated stale source data too
    MapEdit(split);
    REQUIRE(splitCalls == 0 && g_undo.Empty() && strstr(g_hud.msg,"history") != nullptr);
    REQUIRE(g_roadWidths.at(bank::RoadWidthKey(0,98,99)) == 4);
    g_roadWidths.clear();
    g_roadWidths[bank::RoadWidthKey(0,1,1)] = 8;
    g_roadWidths[bank::RoadWidthKey(0,4,4)] = 9; // conflicting stored defaults must not be normalized away
    MapEdit(split);
    REQUIRE(splitCalls == 0 && g_undo.Empty() && strstr(g_hud.msg,"default") != nullptr);
    REQUIRE(g_roadWidths.at(bank::RoadWidthKey(0,1,1)) == 8 && g_roadWidths.at(bank::RoadWidthKey(0,4,4)) == 9);
    g_roadWidths.clear();
    g_roadWidths[bank::RoadWidthKey(0,3,4)] = NAN;
    MapEdit(split);
    REQUIRE(splitCalls == 0 && g_undo.Empty() && strstr(g_hud.msg,"invalid") != nullptr);
    REQUIRE(std::isnan(g_roadWidths.at(bank::RoadWidthKey(0,3,4)).total));
    g_roadWidths.clear();
    g_roadWidths[bank::RoadWidthKey(2,1,1)] = 9; // unrelated colour stays untouched
    g_liveSig = 0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    MapEdit(split);
    REQUIRE(splitCalls > 0 && g_undo.Size() == 1 && areas[0].e == 2 && areas[1].e == 2);
    REQUIRE(g_roadWidths.size() == 1 && g_roadWidths.at(bank::RoadWidthKey(2,1,1)) == 9);
    Undo(); REQUIRE(areas[0].e == 4 && areas[1].e == 0);
    Redo(); REQUIRE(areas[0].e == 2 && areas[1].e == 2);
    REQUIRE(g_roadWidths.size() == 1 && g_roadWidths.at(bank::RoadWidthKey(2,1,1)) == 9);
    Undo(); REQUIRE(areas[0].e == 4 && areas[1].e == 0);
    g_liveSig = 0; REQUIRE(LiveSticks(&g_design,&g_liveSig));
    split.refs = {{0, g_design.f[0].pts[1].id}, {0, g_design.f[0].pts[2].id}};
    g_undo.Clear(); g_redo.Clear();
    const auto& beforeFailure = g_design.f[0];
    g_roadWidths[bank::RoadWidthKey(0,beforeFailure.pts[0].id,beforeFailure.pts[0].id)] = 8;
    g_roadWidths[bank::RoadWidthKey(0,beforeFailure.pts[1].id,beforeFailure.pts[2].id)] = 7;
    g_roadWidths[bank::RoadWidthKey(0,beforeFailure.pts[2].id,beforeFailure.pts[3].id)] = 5;
    auto restoredAfterRefusal = [&]() {
        g_liveSig=0; if (!LiveSticks(&g_design,&g_liveSig) || g_design.f.size()!=1) return false;
        const auto& f=g_design.f[0];
        return f.pts.size()==4 && f.pts[0].x==0 && f.pts[3].x==30 && DefaultWidth(f)==8 &&
            SegmentWidth(0,f.pts[1].id,f.pts[2].id,8)==7 && SegmentWidth(0,f.pts[2].id,f.pts[3].id,8)==5 &&
            g_roadWidths.size()==4 && g_roadWidths.at(bank::RoadWidthKey(2,1,1))==9;
    };
    splitRefuseDestinationAt = 2; splitDestinationPlants = splitCalls = 0;
    MapEdit(split); // game refuses the second plant after one pair already moved
    REQUIRE(splitCalls >= 7 && areas[0].e == 4 && areas[1].e == 0);
    REQUIRE(g_undo.Empty() && restoredAfterRefusal());
    split.refs = {{0, g_design.f[0].pts[1].id}, {0, g_design.f[0].pts[2].id}};
    splitRefuseDestinationAt = 1; splitDestinationPlants = 0; splitRefuseSource = true;
    MapEdit(split); // destination and immediate source recovery both refuse
    REQUIRE(g_undo.Size() == 1 && areas[0].e == 3 && areas[1].e == 0);
    splitRefuseSource = false; splitRefuseDestinationAt = 0;
    Undo(); REQUIRE(g_undo.Empty() && areas[0].e == 4);
    REQUIRE(restoredAfterRefusal());
    gfn::g_edit = nullptr; splitAreas = nullptr;
    g_undo.Clear(); g_redo.Clear(); g_roadWidths.clear(); g_live = false; g_liveSig = g_areas = 0; g_design = {}; g_radiiFile = oldFile;
    return 0;
}
static int TestTrackingNoTickGuard() {
    // Without an ML_TICK subscription, a released Escape key does not prove
    // simulation resumed. Never allow a new session to arm in that state.
    g_haveSeatTick = false;
    g_trackingPause.Frame(100,true,false);
    REQUIRE(g_trackingPause.blocked);
    g_trackingPause.Frame(116,false,false);
    REQUIRE(!g_trackingPause.blocked); // This fallback has no resume signal.
    g_independent = false; g_follow = false; g_trial.reset();
    ToggleFollow();
    REQUIRE(!g_follow && strstr(g_hud.msg,"requires simulation ticks"));
    // A previously armed session can always be switched off.
    g_follow = true;
    ToggleFollow();
    REQUIRE(!g_follow && strstr(g_hud.msg,"tracking off"));
    g_trackingPause.previousFrame = 0; g_trackingPause.idleMs = 0;
    g_trackingPause.blocked = false; g_trackingPause.stepped.store(false);
    return 0;
}

#include "crew_save_isolation.h"

// Commands assigned in the INI during play start working without a restart or another save in game.
static int TestLiveCommandBindings() {
    static std::map<std::string,std::string> ini;
    static std::string down;
    ini.clear(); down.clear();
    const auto* host = ml;
    const auto keys = g_commandKeys;
    const auto buttons = g_controllers.bindings;
    MLApi api = *host;
    api.Setting = [](const char*, const char* name, char* out, int n) {
        const auto it = ini.find(name);
        return snprintf(out,n,"%s",it == ini.end() ? "none" : it->second.c_str());
    };
    api.KeyPressed = [](const char*, const char* name) { return int(down == name); };
    ml = &api;
    g_controllers.bindings = {};
    auto pass = [] { for (size_t i = 0; i <= std::size(mapview::kKeySpecs)/8; ++i) PollCommands(true); };
    RefreshCommands();
    REQUIRE(g_commandKeys.empty());
    ini["to ground"] = "Alt+G"; ini["map fit"] = "Alt+J"; down = "to ground";
    pass();
    REQUIRE(commands::pending == "to ground" && g_commandKeys.size() == 2);
    pass(); pass();
    REQUIRE(g_commandKeys.size() == 2);
    ini["to ground"] = "none";
    pass();
    REQUIRE(commands::pending.empty() && g_commandKeys.size() == 1);
    // A joystick button keeps its action when the keyboard key goes.
    REQUIRE(g_controllers.bindings.Assign("map fit",controller::Button{"00112233445566778899AABBCCDDEEFF",3}.Encode()).empty());
    ini.clear();
    pass();
    REQUIRE(g_commandKeys.size() == 1 && !strcmp(g_commandKeys.front()->setting,"map fit"));
    commands::Begin();
    g_controllers.bindings = buttons;
    g_commandKeys = keys;
    ml = host;
    return 0;
}

// Exercise a genuine S&D enqueue with no current site before seeding external inputs.
static int PreSiteQueue(const std::string& root) {
    const std::string path=root+"\\pre-site-refusal.txt";
    auto clear=[] {
        return dtg::bound==staging5::Context{} && !dtg::tickSite &&
               staging5::ConfirmedContext()==staging5::Context{} &&
               staging5::PublishedRole()==staging5::Role::Unknown;
    };
    REQUIRE(clear() && !g_asyncIo.load() && !g_saveQ.Busy());
    REQUIRE(!Exists(path) && !Exists(path+".tmp"));
    const auto before=g_saveQ.GetStats();
    g_asyncIo=true;
    PutFile(path,"unexpected",false);
    const bool drained=g_saveQ.Flush(5000);
    g_asyncIo=false;
    REQUIRE(drained && !g_saveQ.Busy() && clear());
    const auto after=g_saveQ.GetStats();
    REQUIRE(after.pushed==before.pushed && after.failed==before.failed && after.written==before.written);
    REQUIRE(after.coalesced==before.coalesced && g_saveQ.TakeFailures().empty());
    REQUIRE(!Exists(path) && !Exists(path+".tmp"));
    puts("PASS pre-site S&D queue refused one write with empty contexts and unknown worker role");
    return 0;
}

// Synthetic observer, separate from the log reader. Tests supply the event
// and its offset explicitly, including when the event has not appeared yet.
static void WitnessLoad(size_t offset,const std::string& line="site 'Sample' loaded in 1 ms\n") {
    const auto path=std::filesystem::path(W(g_logPath));
    if (path.parent_path()!=fixtureBoundary) {
        const auto rel=path.lexically_normal().lexically_relative(fixtureBoundary);
        if (fixtureBoundary.filename()!=L"origin" || rel.empty() || rel.is_absolute() || *rel.begin()==L"..") std::exit(2);
    }
    const auto file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                nullptr,OPEN_EXISTING,0,nullptr);
    BY_HANDLE_FILE_INFORMATION info{};
    if (file==INVALID_HANDLE_VALUE || !GetFileInformationByHandle(file,&info)) std::exit(2);
    CloseHandle(file);
    staging5::fixture::observed.load={g_logPath,line,offset,info.dwVolumeSerialNumber,
        (uint64_t(info.nFileIndexHigh)<<32)|info.nFileIndexLow,
        (uint64_t(info.ftCreationTime.dwHighDateTime)<<32)|info.ftCreationTime.dwLowDateTime};
}

static int TestLocal(MLApi& api, const wchar_t* directory) {
    namespace fs=std::filesystem;
    namespace mock=staging5::fixture;
    using E=mapview::MapEvent;
    fixtureBoundary=fs::path(directory).lexically_normal();
    REQUIRE(fixtureBoundary.is_absolute() && fixtureBoundary.filename()==L"colours");
    REQUIRE(fs::equivalent(fixtureBoundary.parent_path()/L"tmp",fs::temp_directory_path()));
    REQUIRE(!fs::exists(fixtureBoundary) && fs::create_directory(fixtureBoundary));
    static const auto root=U8(directory);
    api.Setting=[](const char*,const char* key,char* out,int n) {
        return !strcmp(key,"output folder") ? snprintf(out,n,"%s",root.c_str()) : 0;
    };
    api.KeyPressed=[](const char*,const char*) {return 0;};
    NativeCase activeCase(api);
    REQUIRE(OutputRoot()==root);
    const auto areas=g_site+dtg::g_areasOff;
    auto guest=[&] {api.Session=mock::GuestTwo; mock::PublishMockRole(1,2);};
    auto host=[&] {api.Session=mock::Host; mock::PublishMockRole(1,0);};
    auto solo=[&] {api.Session=mock::Solo; mock::PublishMockRole(0,0);};
    E rename{E::NameColour}; rename.area=1; rename.name="Visiting";
    E lock{E::LockColour}; lock.area=2;
    auto load=[&](unsigned n) {
        ResetDesign(); ResetRadii();
        const auto name="group"+std::to_string(n);
        g_logPath=root+"\\run.groups."+name+".log"; g_logNext=GetTickCount64()+60000;
        SeedInput(g_logPath,"save: loaded from x/saves/"+name+".save\nsite 'Sample' loaded in 1 ms\n");
        mock::observed={g_site,g_site,n,"sample",name};
        WitnessLoad(("save: loaded from x/saves/"+name+".save\n").size());
        guest(); FollowSave(); guest();
        g_names[1]="Original"; g_lockedColours=8;
        bank::SetLegWidth(g_roadWidths,0,1,2,{7,0});
        g_map.edit=true;
    };
    const auto width=[] {return bank::LegWidth(g_roadWidths,0,1,2,0);};
    auto resetCase=[&](int suspend) {
        load(suspend==2 ? 5 : suspend ? 1 : 2);
        g_areas=areas; g_fromSticks=true;
        REQUIRE(!g_saveSolo && width()==7 && g_atSite=="sample");
        MapEdit(rename); MapEdit(lock);
        REQUIRE(g_names[1]=="Visiting" && g_lockedColours==12 && guest_edit::PrivateValues());
        // Model an accepted guest road change without issuing a native operation.
        bank::SetLegWidth(g_roadWidths,0,1,2,{4,0});
        REQUIRE(width()==4);
        g_areas=0;
        if (suspend==2) {
            const auto identity=mock::observed;
            mock::observed={}; guest_edit::CheckRole();
            REQUIRE(guest_edit::suspended.has_value());
            mock::observed=identity;
        } else if (suspend) guest_edit::CheckRole();
        solo(); g_nextSoloCheck=0; CheckLateSolo(GetTickCount64());
        REQUIRE(g_saveSolo);
        SeedInput(g_logPath,"save: wrote x/saves/exitcopy.save at tick 8\n",false,true);
        const auto target=[&](const char* suffix) {return persave::File(SitesDir(),"sample","exitcopy",suffix);};
        ResetDesign();
        printf("P2 reset suspend=%d prior width=%g names=%s locks=%u\n",int(suspend),width(),g_names[1].c_str(),g_lockedColours);
        REQUIRE(!guest_edit::PrivateValues() && width()==7 && g_names[1]=="Original" && g_lockedColours==8);
        REQUIRE(!Exists(target("_names.txt")) && !Exists(target("_locks.txt")) && !Exists(target("_curve_bank.txt")));
        return 0;
    };
    auto colours=[&](bool configured) {
        load(configured ? 3 : 4);
        g_fromSticks=!configured; g_areas=configured ? 0 : areas;
        const auto names=SaveFile("_names.txt"),locks=SaveFile("_locks.txt");
        MapEdit(rename); MapEdit(lock);
        g_areas=0;
        guest_edit::CheckRole(); guest_edit::CheckRole();
        printf("P1 configured=%d name=%s locks=%u\n",int(configured),g_names[1].c_str(),g_lockedColours);
        REQUIRE(g_names[1]=="Visiting" && g_lockedColours==12 && guest_edit::PrivateValues());
        auto again=rename; again.name="Still here"; MapEdit(again); MapEdit(lock);
        REQUIRE(g_names[1]=="Still here" && g_lockedColours==8 && !Exists(names) && !Exists(locks));
        guest_edit::Action denied; REQUIRE(!denied.Begin());
        host(); guest_edit::CheckRole();
        REQUIRE(!guest_edit::PrivateValues() && g_names[1]=="Original" && g_lockedColours==8 && width()==7);
        SaveNames(); SaveLocks(); REQUIRE(g_saveQ.Flush(5000));
        REQUIRE(ProjectStillMatches(names,design_names::Serialize(g_names)) &&
                ProjectStillMatches(locks,colour_locks::Serialize(g_lockedColours)));
        return 0;
    };
    int failures=0;
    for (int variant:{0,1,2}) failures+=resetCase(variant);
    for (bool variant:{true,false}) failures+=colours(variant);
    auto visit=[&](bool gap) {
        load(gap ? 7 : 8);
        g_areas=areas; g_fromSticks=true;
        MapEdit(rename); MapEdit(lock);
        REQUIRE(g_names[1]=="Visiting" && g_lockedColours==12 && guest_edit::PrivateValues());
        const auto dest=std::string(gap ? "visitgap" : "visitlive");
        const auto initial=g_saveQ.GetStats().pushed;
        SeedInput(g_logPath,"save: wrote x/saves/"+dest+".save at tick 8\n",false,true);
        if (gap) {
            const auto identity=mock::observed;
            mock::observed={}; guest_edit::CheckRole();
            REQUIRE(guest_edit::suspended);
            mock::observed=identity;
        }
        mock::observed.save=dest; mock::published=staging5::Role::Guest;
        if (gap) {
            api.Session=[](int* player){*player=3;return 1;};
            mock::Site(1,3); g_followAt=0;
            REQUIRE(!FollowSave() && guest_edit::suspended && g_atSave!=dest && g_saveQ.GetStats().pushed==initial);
            api.Session=mock::GuestTwo; mock::Site(1,2);
        }
        g_followAt=0;
        REQUIRE(FollowSave() && g_atSave==dest && !SaveGate()() && g_saveQ.GetStats().pushed==initial);
        guest_edit::CheckRole();
        if (!gap) REQUIRE(g_names[1]=="Visiting" && g_lockedColours==12);
        host(); guest_edit::CheckRole();
        REQUIRE(!guest_edit::PrivateValues() && g_names[1]=="Original" && g_lockedColours==8 && width()==7);
        REQUIRE(!Exists(SaveFile("_names.txt")) && !Exists(SaveFile("_locks.txt")) && !Exists(BankFile(g_radiiFile)));
        return 0;
    };
    failures+=visit(false); failures+=visit(true);
    REQUIRE(!failures);
    puts("PASS P1 configured, stake loss, repeated checks and promotion without stakes, P2 actual ResetDesign pristine settings");
    static int calls=0;
    gfn::mockRequest=[](const gfn::StickOp&){++calls; return false;};
    gfn::mockRequestsEnabled=true;
    unsigned generation=10;
    for (bool changed:{false,true}) for (int transition:{0,1,2,3}) {
        load(++generation);
        g_live=g_mapOpen=g_fromSticks=true; g_areas=areas;
        auto* table=reinterpret_cast<Area*>(areas);
        for (int i=0;i<8;++i) table[i]=CountedFixture(1,1,0,0,0);
        *reinterpret_cast<float*>(areas+0x42C)=.02f;
        stake::Stick pts[4]{{0,0,2,2,0,1},{5,0,2,2,0,2}};
        table[0]=CountedFixture(1,3,uintptr_t(pts),uintptr_t(pts+2),uintptr_t(pts+4));
        g_design={}; stake::AddArea(g_design,0,false,pts,2); g_stake=0;
        g_roadWidths.clear();
        bank::SetLegWidth(g_roadWidths,0,1,1,{7,0});
        bank::SetLegWidth(g_roadWidths,0,2,2,{7,0});
        g_historyOwner=dtg::bound;
        g_undo.Push({Was{0,0,pts[0]}},"Host width");
        const auto bankFile=BankFile(g_radiiFile), names=SaveFile("_names.txt"), locks=SaveFile("_locks.txt");
        SeedInput(bankFile,"width 0 1 1 7\nwidth 0 2 2 7\n",true);
        SeedInput(names,design_names::Serialize(g_names)); SeedInput(locks,colour_locks::Serialize(g_lockedColours));
        auto disk=[&] {return FileHashRaw(bankFile)+FileHashRaw(names)+FileHashRaw(locks);};
        const auto before=disk();
        if (changed) {MapEdit(rename); MapEdit(lock);}
        E edit{E::WholeRoadWidth}; edit.refs={{0,1}}; edit.value="4";
        MapEdit(edit);
        REQUIRE(guest_edit::stakeSession && guest_edit::owner==2 && DefaultWidth(g_design.f.front())==4);
        g_areas=0; guest_edit::CheckRole(); guest_edit::CheckRole();
        REQUIRE(guest_edit::suspended && g_undo.Empty());
        rename.name="During gap"; MapEdit(rename); MapEdit(lock); rename.name="Visiting";
        if (changed) REQUIRE(g_names[1]=="During gap" && g_lockedColours==8);
        else REQUIRE(g_names[1].empty() && !g_lockedColours);
        SaveBank(); SaveNames(); SaveLocks(); REQUIRE(disk()==before);
        if (transition==2) {
            solo(); g_nextSoloCheck=0; CheckLateSolo(GetTickCount64());
            REQUIRE(g_saveSolo); ResetDesign();
            REQUIRE(g_names[1]=="Original" && g_lockedColours==8 && disk()==before);
            REQUIRE(g_roadWidths.at(bank::RoadWidthKey(0,1,1)).total==7);
            continue;
        }
        if (transition==3) {
            mock::scanned=false; guest_edit::CheckRole();
            REQUIRE(g_names[1].empty() && !g_lockedColours && disk()==before);
            mock::scanned=true;
        }
        if (transition==0) {
            host(); guest_edit::CheckRole();
            REQUIRE(guest_edit::suspended && !SaveGate()());
        }
        g_areas=areas; guest_edit::CheckRole();
        if (changed && transition==1) REQUIRE(g_names[1]=="During gap" && g_lockedColours==8);
        host(); guest_edit::CheckRole();
        REQUIRE(!guest_edit::PrivateValues() && g_names[1]=="Original" && g_lockedColours==8);
        REQUIRE(g_historyOwner==dtg::bound && g_undo.TopLabel()=="Host width" && DefaultWidth(g_design.f.front())==7);
        SaveBank(); SaveNames(); SaveLocks();
        REQUIRE(g_saveQ.Flush(5000) && disk()==before && !calls);
    }
    gfn::mockRequestsEnabled=false; gfn::mockRequest=nullptr;
    puts("PASS L1 MapEdit width with/without guest colours, stake gaps, Host promotion in both orders, suspended Solo reset and Unknown");
    return 0;
}

static int TestDraft(MLApi& api, const wchar_t* directory, int mode=0) {
    namespace fs=std::filesystem;
    namespace mock=staging5::fixture;
    fixtureBoundary=fs::path(directory).lexically_normal();
    REQUIRE(fixtureBoundary.is_absolute() && fixtureBoundary.filename()==(mode>=13 ? L"access" : mode==12 ? L"marker" : mode>=10 ? L"guidance" : mode>=8 ? L"marker" : mode==7 ? L"hold" : mode==6 ? L"carry" : mode==5 ? L"origin" : mode==4 ? L"proof" : mode==3 ? L"claims" : mode==2 ? L"crew" : mode==1 ? L"shelf" : L"draft"));
    REQUIRE(fs::equivalent(fixtureBoundary.parent_path()/L"tmp",fs::temp_directory_path()));
    if (mode==9 || mode==11 || mode==12 || mode==14) { REQUIRE(fs::is_directory(fixtureBoundary)); }
    else if (mode==5) {
        REQUIRE(fs::is_directory(fixtureBoundary) && !fs::exists(fixtureBoundary/L"site_data"));
    } else REQUIRE(!fs::exists(fixtureBoundary) && fs::create_directory(fixtureBoundary));
    static const std::string root=U8(directory);
    api.Setting=[](const char*,const char* key,char* out,int n) {
        return !strcmp(key,"output folder") ? snprintf(out,n,"%s",root.c_str()) : 0;
    };
    api.KeyPressed=[](const char*,const char*) {return 0;};
    NativeCase activeCase(api);
    REQUIRE(OutputRoot()==root);
    const auto bytes=[](const fs::path& path) {
        std::ifstream in(path,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());
    };
    const auto points=[] {g_sourceClick=mapview::SourceChoice::Points; ProjectKey(0);};
    unsigned index=0;
    auto start=[&](int fault) {
        ResetDesign(); ResetRadii();
        g_logNext=GetTickCount64()+60000;
        g_logPath=root+"\\run.new."+std::to_string(++index)+".log";
        SeedInput(g_logPath,(fault==11 ? std::string("save: loaded from x/saves/wrong.save\n") : std::string{})+
                  "site 'Sample' loaded in 1 ms\n");
        mock::observed={g_site,g_site,index,"sample","~unsaved",true};
        WitnessLoad(0);
        dtg::tickSite=g_site; mock::scanned=true; api.Session=mock::Solo; mock::Site(0,0);
        switch(fault) {
        case 1: api.Session=mock::Host; mock::Site(1,0); break;
        case 2: api.Session=mock::GuestTwo; mock::Site(1,2); break;
        case 3: api.Session=nullptr; break;
        case 4: mock::scanned=false; break;
        case 5: mock::Site(0,1); break;
        case 6: mock::observed.save.clear(); break;
        case 7: mock::observed.verifiedNewGame=false; break;
        case 8: mock::observed.generation=0; break;
        case 9: mock::observed.map="wrong"; break;
        case 10: ++mock::observed.site; break;
        case 12: mock::observed.save="named"; mock::observed.verifiedNewGame=false; break;
        case 13: dtg::tickSite=0; break;
        case 14: mock::siteRead.readable=false; break;
        }
        FollowSave(); mock::PublishMockRole(); points();
    };
    std::string why;
    if (mode==13 || mode==14) {
        static std::string output;
        api.Setting=[](const char*,const char* key,char* out,int n) {
            return !strcmp(key,"output folder") ? snprintf(out,n,"%s",output.c_str()) : 0;
        };
        api.Log=CaptureAccessLog;
        const auto write=[](const fs::path& file,const std::string& data){SeedInput(U8(file.c_str()),data);};
        const std::string line="site 'Sample' loaded in 1 ms\n",prefix="save: loaded from x/saves/owner.save\n";
        const auto event=line+"save: wrote x/saves/owner.save at tick 7\n";
        const auto different=line+"save: wrote x/saves/other.save at tick 3\n";
        independent::Project existing, draft;
        existing.Create(0,false).pts={{0,0,2,0,1},{10,0,2,0,2}}; existing.nextId=3;
        draft.Create(2,false).pts={{0,2,3,0,1},{15,4,8,0,2}}; draft.nextId=3;
        const auto occupied=independent::Encode(existing),pending=independent::Encode(draft);
        REQUIRE(!occupied.empty() && !pending.empty() && occupied!=pending);
        auto trial=[&](int kind,int files,bool beside) {
            // 0 absent, 1 damaged, 2 locked then simulated absence, 3 multiple absent,
            // 4 ten absent, 5 changed bytes, 6 marker appeared, 7 role loss, 8 collision.
            accessLog.clear(); project_draft::fixtureAbsent.clear();
            ResetDesign(); ResetRadii();
            const auto base=fixtureBoundary/(std::to_string(kind)+"-"+std::to_string(files)+(beside ? "x" : "n"));
            output=U8(base.c_str());
            const auto logs=base/L"Dirt Town"/L"101"/L"log";
            const auto folder=fs::path(W(SitesDir()))/L"sample";
            const auto target=folder/L"owner_points.sdpoints",choice=folder/L"owner_design_source.txt";
            const auto report=base/L"private.log";
            const auto match=logs/L"run.20261204-181142.5260.log";
            const auto lost=logs/L"run.20261204-182319.6741.log";
            const int count=kind==3 ? 2 : kind==4 ? 10 : 1;
            const auto other=[&](int i){return i==0 ? lost : logs/("run.20261204-182319."+std::to_string(6741+i)+".log");};
            std::vector<std::pair<fs::path,std::string>> kept;
            auto pair=[&](const fs::path& log,const auto& data) {
                auto file=project_draft::Path(folder,log,0);
                kept.emplace_back(file,data);
                kept.emplace_back(file.replace_extension(L".source"),"points\n");
            };
            if (beside) pair(match,pending);
            for (int i=0;i<count;++i) pair(other(i),occupied);
            const bool valid=files==1 || files==2 || files==3;
            const std::string preference=files==2 || files==4 ? "points\n" : files==3 ? "configured\n" : "";
            if (mode==13) {
                for (const auto& [file,data]:kept) write(file,data);
                if (beside) write(match,event);
                if (kind==1) write(lost,line+"save: wr");
                if (kind==2 || kind==8) write(lost,different);
                if (kind==8) write(base/L"Dirt Town"/L"202"/L"log"/lost.filename(),different);
                if (valid || files==5) write(target,valid ? occupied : "not a project");
                if (!preference.empty()) write(choice,preference);
                accessLog=report;
            } else {
                const auto saved=bytes(report);
                REQUIRE(saved.find("site_data/sample/pending")!=std::string::npos &&
                    saved.find("Back up")!=std::string::npos && saved.find("reopen")!=std::string::npos &&
                    saved.find("restore")!=std::string::npos);
                for (const auto& [file,data]:kept)
                    REQUIRE(bytes(file)==data && saved.find(U8(file.filename().c_str()))!=std::string::npos);
                if (valid) REQUIRE(saved.find("existing project")!=std::string::npos);
                if (files!=0) return 0;
                for (int i=0;i<count;++i) write(other(i),different);
            }
            auto intact=[&] {
                for (const auto& [file,data]:kept) if (bytes(file)!=data) return false;
                return (valid ? bytes(target)==occupied : files==5 ? bytes(target)=="not a project" : !fs::exists(target)) &&
                    (preference.empty() ? !fs::exists(choice) : bytes(choice)==preference);
            };
            const auto current=logs/("run.load"+std::to_string(mode)+".log");
            write(current,prefix+line); g_logPath=U8(current.c_str()); g_logNext=GetTickCount64()+60000;
            mock::observed={g_site,g_site,++index,"sample","owner"};
            REQUIRE(fs::canonical(logs)==logs && fs::canonical(current)==current &&
                logs==fixtureBoundary/base.filename()/L"Dirt Town"/L"101"/L"log");
            const auto outer=std::exchange(fixtureBoundary,logs); WitnessLoad(prefix.size()); fixtureBoundary=outer;
            dtg::tickSite=g_site; mock::scanned=true; api.Session=mock::Solo; mock::Site(0,0);
            HANDLE lock=INVALID_HANDLE_VALUE;
            if (kind==2) {
                lock=CreateFileW(lost.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
                REQUIRE(lock!=INVALID_HANDLE_VALUE);
            }
            g_followAt=0; const bool ok=FollowSave(); mock::PublishMockRole();
            if (mode==14) {
                REQUIRE(ok && !g_recoveryPending && g_restorePoints && bytes(target)==pending && bytes(choice)=="points\n");
                for (size_t i=2;i<kept.size();++i) REQUIRE(bytes(kept[i].first)==kept[i].second);
                printf("after exit verified files=%d missing=%d\n",files,count);
                return 0;
            }
            const auto reads=project_draft::fixtureClaimReads;
            for (int i=0;i<10;++i) {g_nextSoloCheck=0; CheckLateSolo(GetTickCount64());}
            const auto extra=project_draft::fixtureClaimReads-reads;
            if (kind==2) {
                points();
                const bool waited=g_recoveryPending && !g_projectLoaded && !g_independent && intact() && extra>0 &&
                    g_recoveryNotice.find("Waiting for access")!=std::string::npos &&
                    g_recoveryNotice.find(U8(lost.filename().c_str()))!=std::string::npos;
                CloseHandle(lock); REQUIRE(waited);
                project_draft::fixtureAbsent=lost;
                g_nextSoloCheck=0; CheckLateSolo(GetTickCount64());
            }
            if (!kind && beside) REQUIRE(!extra);
            if (kind==5) write(target,pending);
            if (kind==6) write(folder/L"owner_save_as.incomplete","test");
            if (kind==7) mock::scanned=false;
            const bool available=valid && !(kind>=5 && kind<=7);
            const bool autoRestore=g_restorePoints;
            if (autoRestore) ProjectKey(0);
            if (!g_independent) points();
            const bool viewed=g_projectLoaded && g_independent && independent::Encode(g_editor.project)==occupied;
            printf("G1 kind=%d files=%d match=%d held=%d viewed=%d auto=%d reads=%u\n",
                kind,files,beside,g_recoveryPending,viewed,autoRestore,extra);
            REQUIRE(ok && g_recoveryPending && !g_recoveryNotice.empty() && !RememberSource() && !StoreProject(draft,why));
            if (kind==5) REQUIRE(bytes(target)==pending);
            else REQUIRE(intact());
            REQUIRE(available==viewed && autoRestore==(files==2));
            if (available) {
                REQUIRE(!ProjectEdit(mapview::MapEvent{mapview::MapEvent::ClearAll}));
                g_sourceClick=mapview::SourceChoice::Configured; ProjectKey(0);
                REQUIRE(!g_independent && intact());
            }
            if (kind==8) REQUIRE(g_recoveryNotice.find("same log name")!=std::string::npos);
            if (kind==1) REQUIRE(g_recoveryNotice.find("Incomplete log")!=std::string::npos);
            return 0;
        };
        int failures=0;
        if (mode==13) {
            for (int kind:{0,1,2}) for (bool beside:{false,true}) for (int files:{1,2,3}) failures+=trial(kind,files,beside);
            for (int files:{0,4,5}) failures+=trial(0,files,true);
            for (int kind:{3,4,5,6,7,8}) failures+=trial(kind,kind<5 ? 0 : 1,true);
        } else {
            for (int files:{0,1,2,3,4,5}) failures+=trial(0,files,true);
            for (int kind:{3,4}) failures+=trial(kind,0,true);
        }
        accessLog.clear(); REQUIRE(!failures);
        return 0;
    }
    if (mode==10 || mode==11) {
        static std::string output;
        api.Setting=[](const char*,const char* key,char* out,int n) {
            return !strcmp(key,"output folder") ? snprintf(out,n,"%s",output.c_str()) : 0;
        };
        auto write=[](const fs::path& file,const std::string& data){SeedInput(U8(file.c_str()),data);};
        auto exercise=[&](int fault,bool reverse) {
            ResetDesign(); ResetRadii();
            const auto base=fixtureBoundary/(std::to_string(fault)+(reverse ? "z" : "a"));
            output=U8(base.c_str());
            const auto logs=base/L"Dirt Town"/L"101"/L"log";
            const auto folder=fs::path(W(SitesDir()))/L"sample";
            const auto first=logs/L"run.a.log",last=logs/L"run.z.log";
            const auto lost=reverse ? last : first, match=reverse ? first : last;
            const auto target=folder/L"owner_points.sdpoints",choice=folder/(std::string("owner")+project_draft::SourceSuffix);
            const auto path=[&](const fs::path& log){return project_draft::Path(folder,log,0);};
            const auto pref=[&](const fs::path& log){return path(log).replace_extension(L".source");};
            const std::string line="site 'Sample' loaded in 1 ms\n";
            const auto event=[&](const std::string& slot){return line+"save: wrote x/saves/"+slot+".save at tick 7\n";};
            independent::Project project;
            project.Create(0,false).pts={{0,0,2,0,project.nextId++},{8,0,2,0,project.nextId++}};
            const auto data=independent::Encode(project);
            project.Create(1,false).pts={{3,0,4,0,project.nextId++},{7,0,4,0,project.nextId++}};
            const auto other=independent::Encode(project);
            REQUIRE(!data.empty() && !other.empty() && data!=other);
            const bool locked=fault==1 || fault==2;
            const bool sibling=fault==3;
            const auto third=logs/L"run.m.log";
            if (mode==10) {
                for (const auto& f:{first,last}) {
                    write(path(f),f==match ? data : other);
                    if (!(f==lost && fault==4)) write(pref(f),f==match ? "points\n" : "configured\n");
                }
                write(match,event("owner"));
                if (locked) write(lost,event(fault==1 ? "different" : "owner"));
                if (sibling) write(base/L"Dirt Town"/L"202"/L"log"/lost.filename(),event("owner"));
                if (fault==5) write(target,other);
                if (fault==6) {write(path(third),other); write(pref(third),"configured\n");}
            }
            auto intact=[&] {
                return bytes(path(match))==data && bytes(pref(match))=="points\n" &&
                    bytes(path(lost))==other && (fault==4 ? !fs::exists(pref(lost)) : bytes(pref(lost))=="configured\n") &&
                    (fault!=6 || (bytes(path(third))==other && bytes(pref(third))=="configured\n")) &&
                    (fault==5 ? bytes(target)==other : !fs::exists(target)) && !fs::exists(choice);
            };
            REQUIRE(intact());
            HANDLE h=INVALID_HANDLE_VALUE;
            if (locked) {
                h=CreateFileW(lost.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
                REQUIRE(h!=INVALID_HANDLE_VALUE);
            }
            const auto live=logs/("run.current"+std::to_string(mode)+".log");
            const std::string prefix="save: loaded from x/saves/owner.save\n";
            write(live,prefix+line); g_logPath=U8(live.c_str()); g_logNext=GetTickCount64()+60000;
            mock::observed={g_site,g_site,++index,"sample","owner"};
            REQUIRE(fs::canonical(logs)==logs && fs::canonical(live)==live &&
                logs==fixtureBoundary/base.filename()/L"Dirt Town"/L"101"/L"log");
            const auto outer=std::exchange(fixtureBoundary,logs);
            WitnessLoad(prefix.size());
            fixtureBoundary=outer;
            dtg::tickSite=g_site; mock::scanned=true; api.Session=mock::Solo; mock::Site(0,0);
            g_followAt=0; const bool loaded=FollowSave(); mock::PublishMockRole();
            const std::string shortNotice=g_hud.msg;
            auto retry=[] {for (int i=0;i<10;++i) {g_nextSoloCheck=0; CheckLateSolo(GetTickCount64());}};
            retry(); points();
            const std::string note=g_recoveryNotice;
            const bool held=loaded && g_recoveryPending && !RememberSource() && !StoreProject(project,why) && intact();
            const bool view=fault==5 ? g_projectLoaded && g_independent && independent::Encode(g_editor.project)==other :
                !g_independent && !g_projectLoaded;
            REQUIRE(view);
            printf("Q22 phase=%d fault=%d reverse=%d held=%d %s\n",mode,fault,reverse,held,note.c_str());
            if (locked) CloseHandle(h);
            REQUIRE(held && note.find(output)==std::string::npos && note.find('?')==std::string::npos);
            const auto has=[&](const auto& file){return note.find("pending/"+U8(file.filename().c_str()))!=std::string::npos;};
            if (locked) {
                REQUIRE(g_retryOriginal && note.find("Waiting for access")!=std::string::npos &&
                    note.find("missing")==std::string::npos && note.find("Move")==std::string::npos);
                retry();
                if (fault==1) REQUIRE(!g_recoveryPending && bytes(target)==data && bytes(choice)=="points\n" &&
                    bytes(path(lost))==other && bytes(pref(lost))=="configured\n");
                else REQUIRE(g_recoveryPending && intact() && g_recoveryNotice.find("Multiple drafts")!=std::string::npos);
            } else if (sibling) {
                REQUIRE(note.find("another account")!=std::string::npos && note.find("missing")==std::string::npos);
            } else {
                REQUIRE(!g_retryOriginal && has(path(match)) && has(pref(match)) && has(path(lost)) &&
                    has(pref(lost))==(fault!=4) && (fault!=6 || (has(path(third)) && has(pref(third)))));
                REQUIRE(note.find("matching draft")!=std::string::npos && note.find("Back up")!=std::string::npos &&
                    note.find("together")!=std::string::npos && note.find("reopen")!=std::string::npos &&
                    note.find("unsure")!=std::string::npos);
                REQUIRE(shortNotice.size()<sizeof(g_hud.msg)-1 && shortNotice.find("Back up")!=std::string::npos &&
                    shortNotice.find("map")!=std::string::npos);
            }
            return 0;
        };
        int failures=0;
        for (int n=0;n<=6;++n) if (mode==10 || (n!=1 && n!=2))
            for (bool reverse:{false,true}) failures+=exercise(n,reverse);
        REQUIRE(!failures);
        return 0;
    }
    if (mode==8 || mode==9 || mode==12) {
        namespace own=mpown;
        fixturePollOnly=true;
        own::g_ml=&api; own::g_mod=MOD; own::g_hookState=-1;
        api.ImGui=[](MLImGui*){return 0;};
        own::frozenRules=FrozenRules;
        own::logWaiting=OwnerWait;
        own::g_paths.file=OwnerFile;
        auto path=[&](const std::string& slot,const char* ext){return persave::File(SitesDir(),"sample",slot,ext);};
        const char* mark="_save_as.incomplete";
        auto frame=[&](bool open=false) {
            g_followAt=0; Update(g_site);
            own::Frame(&api,MOD,g_site,open);
        };
        auto load=[&](const std::string& name,bool guest=false) {
            ResetDesign(); ResetRadii();
            own::g_open=false; own::g_site=0; own::g_online=false; own::g_host=false;
            auto prefix="save: loaded from x/saves/"+name+".save\n";
            g_logPath=root+"\\run."+std::to_string(mode)+"."+std::to_string(++index)+".log";
            g_logNext=GetTickCount64()+60000;
            SeedInput(g_logPath,prefix+"site 'Sample' loaded in 1 ms\n");
            mock::observed={g_site,g_site,index,"sample",name}; WitnessLoad(prefix.size());
            dtg::tickSite=g_site; mock::scanned=true;
            api.Session=guest ? mock::GuestTwo : mock::Host; mock::Site(1,guest ? 2 : 0);
            mock::published=guest ? staging5::Role::Guest : staging5::Role::Host;
            frame();
        };
        auto follow=[&](const std::string& b) {
            SeedInput(g_logPath,"save: wrote x/saves/"+b+".save at tick 9\n",false,true);
            mock::observed.save=b; frame();
        };
        const auto rules=[](unsigned mask){owners::Table r; r.on=true; r.mask[0]=mask; return owners::Serialise(r);};
        auto blocked=[&](const std::string& b) {
            const auto file=path(b,"_owners.txt");
            const bool had=Exists(file); const auto data=bytes(W(file));
            load(b); frame(true);
            const bool closed=!dtg::bound.Loaded() && !SaveGate()() && !own::g_open &&
                !own::GuestMayEdit(0,2) && !own::Save() && g_radius.empty() &&
                g_slotNotice.find("incomplete")!=std::string::npos;
            printf("restart %s closed=%d\n",b.c_str(),closed);
            REQUIRE(closed && Exists(file)==had && bytes(W(file))==data && Exists(path(b,mark)));
            load(b,true); frame();
            api.Session=mock::Host; mock::Site(1,0); mock::published=staging5::Role::Host; frame(true);
            REQUIRE(!SaveGate()() && !own::Save() && !own::g_open && Exists(file)==had && bytes(W(file))==data);
            return 0;
        };
        if (mode==12) {
            static std::string toasts;
            api.Toast=[](const char* s) {toasts+=s; toasts+='\n';};
            api.game_id=staging5::id;
            REQUIRE(!strcmp(api.game_id,"d92831bb5c11") && !api.game && !api.HookCall);
            REQUIRE(std::none_of(std::begin(own::kBuilds),std::end(own::kBuilds),
                [](const auto& row){return !strcmp(row.id,staging5::id);}));
            own::g_hookState=0; own::Install();
            REQUIRE(own::g_hookState<0 && !own::g_origApply && !own::g_origDispatch[0] && !own::g_origDispatch[1]);
            puts("M1 unsupported staging5 ID, no install capability");
            const auto unchecked=[] {return toasts.find("not checked")!=std::string::npos;};
            auto disk=[&](const std::string& slot) {
                std::vector<std::pair<bool,std::string>> out;
                for (auto ext:companionSuffix) out.emplace_back(Exists(path(slot,ext)),bytes(W(path(slot,ext))));
                out.emplace_back(Exists(path(slot,mark)),bytes(W(path(slot,mark))));
                return out;
            };
            auto cold=[&](bool prior) {
                const std::string b=prior ? "dest2" : "dest1";
                const auto before=disk(b);
                if (prior) {
                    SeedInput(path("earlier","_owners.txt"),rules(64)); load("earlier");
                    REQUIRE(own::g_on && own::g_mask[0]==64);
                }
                fixtureSubmits.clear(); toasts.clear(); fixtureInspections=0;
                load(b);
                const int checked=fixtureInspections;
                frame(); frame();
                const bool stale=own::g_mask[0]==64;
                const bool warned=g_slotNotice.find(b+mark)!=std::string::npos &&
                    g_slotNotice.find("older")!=std::string::npos && g_slotNotice.find("unsaved")!=std::string::npos;
                printf("M1 cold=%d stale=%d unchecked=%d host=%d M2 guidance=%d checks=%d/%d\n",
                    !prior,stale,unchecked(),own::g_host,warned,checked,fixtureInspections);
                REQUIRE(!SaveGate()() && disk(b)==before && fixtureSubmits.empty() && checked && checked==fixtureInspections);
                REQUIRE(!stale && own::g_host && unchecked() && warned);
                api.Session=mock::GuestTwo; mock::Site(1,2); mock::published=staging5::Role::Guest; frame();
                REQUIRE(!own::g_host && !own::g_on && own::g_player==2 && disk(b)==before && fixtureSubmits.empty());
                return 0;
            };
            int failures=cold(false);
            failures+=cold(true);
            auto recover=[&](int n) {
                const auto a="source"+std::to_string(n),b="dest"+std::to_string(n),c="fresh"+std::to_string(n);
                const auto before=disk(b),original=disk(a);
                REQUIRE(before.back().first && !before.back().second.empty() && original[7].second==rules(8));
                load(a);
                REQUIRE(SaveGate()() && own::g_file==path(a,"_owners.txt"));
                follow(c);
                const bool ok=SaveGate()() && g_atSave==c && !Exists(path(c,mark)) &&
                    bytes(W(path(c,"_owners.txt")))==rules(8) && disk(a)==original && disk(b)==before;
                printf("M2 original to free %d=%d\n",n,ok);
                REQUIRE(ok);
                load(c); REQUIRE(SaveGate()() && own::g_table.mask[0]==8 && disk(b)==before && disk(a)==original);
                return 0;
            };
            failures+=recover(1); failures+=recover(2);
            auto inspect=[&] {
                SeedInput(path("probe","_owners.txt"),rules(16));
                fixtureInspectError=path("probe",mark);
                const auto before=disk("probe");
                fixtureSubmits.clear(); load("probe");
                const bool paused=!SaveGate()() && fixtureInspectError.empty() &&
                    g_slotNotice.find("check")!=std::string::npos && g_slotNotice.find("incomplete")==std::string::npos;
                const auto gen=mock::observed.generation;
                frame(); frame();
                printf("M3 paused=%d resumed=%d\n",paused,SaveGate()());
                REQUIRE(paused && SaveGate()() && mock::observed.generation==gen && own::g_table.mask[0]==16 &&
                    disk("probe")==before && fixtureSubmits.empty());
                return 0;
            };
            failures+=inspect();
            auto visit=[&](bool guest) {
                const std::string a=guest ? "visitorx" : "hostx",b=guest ? "limitg" : "limith";
                owners::Table table; table.on=true;
                for (int i=0;i<8;++i) table.mask[i]=1u<<(i+1);
                SeedInput(path(b,"_owners.txt"),owners::Serialise(table));
                SeedInput(path(a,"_owners.txt"),rules(64));
                const auto before=disk(b),old=disk(a);
                load(a,guest); fixtureSubmits.clear(); toasts.clear(); follow(b);
                if (guest) {
                    api.Session=mock::Host; mock::Site(1,0); mock::published=staging5::Role::Host; frame();
                }
                bool exact=own::g_on;
                for (int i=0;i<8;++i) exact&=own::g_mask[i].load()==table.mask[i];
                printf("M1 promoted=%d published=%d host=%d unchecked=%d\n",guest,exact,own::g_host,unchecked());
                REQUIRE(disk(a)==old && disk(b)==before && fixtureSubmits.empty() && !own::Save());
                api.Session=mock::GuestTwo; mock::Site(1,2); mock::published=staging5::Role::Guest; frame();
                const bool lost=!own::g_host && !own::g_on && own::g_player==2;
                printf("M1 Host lost=%d\n",lost);
                REQUIRE(lost && exact && unchecked() && disk(a)==old && disk(b)==before && fixtureSubmits.empty());
                return 0;
            };
            failures+=visit(true); failures+=visit(false);
            auto guestMarker=[&] {
                const auto before=disk("dest1");
                toasts.clear(); load("dest1",true); frame();
                REQUIRE(disk("dest1")==before && !SaveGate()() && g_slotNotice.find("Guest")!=std::string::npos &&
                    g_slotNotice.find("Reopen the original")==std::string::npos);
                return 0;
            };
            failures+=guestMarker();
            // Simulated outcomes only. No dispatch, image reads, hooks or game calls.
            static int forwarded=0;
            own::g_origApply=[](void*,const void*){++forwarded; return true;};
            auto controls=[&](int d0,int d1,int apply) {
                toasts.clear();
                own::RecordInstall("inert fixture",d0,d1,apply);
                load("limith");
                const bool complete=d0 && d1 && apply;
                const bool reported=complete ? own::g_hookState==1 && !unchecked() :
                    own::g_hookState!=1 && unchecked();
                printf("M1 simulated %d%d%d reported=%d\n",d0,d1,apply,reported);
                if (complete) {
                    for (int i=0;i<8;++i) {
                        uint8_t op[2]={uint8_t(i),0};
                        own::g_sender=i+1; REQUIRE(own::OnApply(nullptr,op));
                        own::g_sender=i+2; REQUIRE(!own::OnApply(nullptr,op));
                    }
                    uint8_t op[2]{};
                    own::g_sender=-1;
                    REQUIRE(own::OnApply(nullptr,op) && forwarded==9 && own::g_unknown==1);
                    frame();
                    REQUIRE(unchecked() && own::g_unknown==0);
                }
                REQUIRE(reported);
                return 0;
            };
            failures+=controls(1,1,1); failures+=controls(0,0,0); failures+=controls(1,0,1);
            failures+=controls(0,1,1); failures+=controls(1,1,0);
            own::g_origApply=nullptr;
            REQUIRE(!failures);
            return 0;
        }
        if (mode==9) {
            for (int legacy:{0,1}) {
                if (legacy) {
                    SeedInput(persave::Legacy(SitesDir(),"sample","_owners.txt"),rules(32));
                    SeedInput(persave::Legacy(SitesDir(),"sample","_curve_radii.txt"),"42 17\n");
                }
                for (const auto& slot:{"dest1","dest2"}) {
                    REQUIRE(!blocked(slot));
                    const auto a=std::string("retry")+slot;
                    SeedInput(path(a,"_owners.txt"),rules(16)); load(a);
                    REQUIRE(SaveGate()()); fixtureSubmits.clear(); follow(slot);
                    REQUIRE(fixtureSubmits.empty() && g_slotNotice.find("incomplete")!=std::string::npos &&
                        !SaveGate()() && bytes(W(path(a,"_owners.txt")))==rules(16));
                }
            }
            const auto held=path("occupied","_locks.txt"), absent=path("occupied","_owners.txt");
            SeedInput(held,colour_locks::Serialize(4));
            load("visitor",true);
            mapview::MapEvent rename{mapview::MapEvent::NameColour}; rename.area=1; rename.name="Private"; MapEdit(rename);
            REQUIRE(guest_edit::PrivateValues());
            follow("occupied"); REQUIRE(g_atSave=="occupied" && !Exists(absent));
            api.Session=mock::Host; mock::Site(1,0); mock::published=staging5::Role::Host;
            frame(true); own::Load();
            REQUIRE(!own::g_open && !own::Save() && !SaveGate()() && !Exists(absent) &&
                bytes(W(held))==colour_locks::Serialize(4));
            load("dest0"); REQUIRE(SaveGate()() && own::g_table.mask[0]==8 && !Exists(path("dest0",mark)));
            return 0;
        }
        auto transfer=[&](int fault) {
            const auto a="source"+std::to_string(fault),b="dest"+std::to_string(fault);
            const auto source=path(a,"_owners.txt"),target=path(b,"_owners.txt"),marker=path(b,mark);
            SeedInput(source,rules(8)); load(a);
            REQUIRE(own::g_file==source && own::g_table.mask[0]==8 && SaveGate()());
            g_bankE[42]=3; g_radius[42]=7; g_names[1]="From"; g_lockedColours=8;
            const auto old=SaveGate();
            fixtureSubmits.clear();
            bool hit=false;
            if (fault==1 || fault==3) fixtureFailWrite=path(b,"_ramps.txt");
            if (fault==2) fixtureBeforeFinish=true;
            if (fault==4) fixtureBeforeMove=[&](const auto& file) {
                if (file==target) {mock::published=staging5::Role::Unknown; hit=true;}
            };
            if (fault==3) {own::g_unsavedFile=source; own::g_unsavedSite=g_site;}
            follow(b);
            fixtureBeforeMove={}; fixtureFailWrite.clear(); fixtureBeforeFinish=false;
            mock::published=staging5::Role::Host;
            printf("marker fault=%d committed=%d present=%d\n",fault,int(g_atSave==b),Exists(marker));
            REQUIRE(!old() && bytes(W(source))==rules(8));
            if (fault) {
                REQUIRE(g_atSave==a && !SaveGate()() && g_waitingSlot && Exists(path(b,"_curve_bank.txt")));
                REQUIRE((fault==2)==Exists(target) && (fault!=4 || hit));
                if (fault==3) {
                    own::Frame(&api,MOD,g_site,true);
                    const bool closed=!own::g_open && !own::Save() && own::g_unsavedFile==source;
                    const auto published=own::g_mask[0].load();
                    own::g_table.mask[0]=16; own::Publish();
                    const bool frozen=published==8 && own::g_mask[0].load()==published;
                    own::g_table.mask[0]=8;
                    REQUIRE(closed && frozen && bytes(W(source))==rules(8));
                    HANDLE lock=CreateFileW(W(path(b,"_curve_bank.txt")).c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
                    REQUIRE(lock!=INVALID_HANDLE_VALUE);
                    fixtureSubmits.clear(); frame(); CloseHandle(lock);
                    REQUIRE(g_waitingSlot && fixtureSubmits.empty() && Exists(marker));
                }
                REQUIRE(Exists(marker) && g_slotNotice.find("incomplete")!=std::string::npos);
                if (fault==1 || fault==2) return 0;
                frame();
            }
            REQUIRE(!Exists(marker) && g_atSave==b && SaveGate()() && !old() && own::g_unsavedFile.empty());
            if (fault==3) REQUIRE(own::PanelOpen());
            REQUIRE(own::g_file==target && bytes(W(target))==rules(8) && bytes(W(source))==rules(8));
            if (fault==3) {
                own::g_table.mask[0]=16; REQUIRE(own::Save() && bytes(W(target))==rules(16) && bytes(W(source))==rules(8));
            }
            return 0;
        };
        int failures=0;
        for (int fault:{0,3,4,1,2}) failures+=transfer(fault);
        auto panel=[&](int variant) {
            const auto slot="panel"+std::to_string(variant);
            const auto file=path(slot,"_owners.txt");
            SeedInput(file,rules(8)); load(slot);
            if (!variant) frame(true);
            REQUIRE(own::PanelOpen()==(variant==0));
            HANDLE lock=CreateFileW(W(g_logPath).c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
            REQUIRE(lock!=INVALID_HANDLE_VALUE);
            frame(variant!=0);
            const bool paused=dtg::logPaused && !own::PanelOpen() && !own::g_open && !own::Save() &&
                own::deferred.wanted && own::g_table.mask[0]==8;
            if (variant==2) {
                api.Session=mock::GuestTwo; mock::Site(1,2); mock::published=staging5::Role::Guest;
                frame();
                api.Session=mock::Host; mock::Site(1,0); mock::published=staging5::Role::Host;
            }
            CloseHandle(lock);
            REQUIRE(paused && bytes(W(file))==rules(8));
            frame();
            REQUIRE(!dtg::logPaused && own::PanelOpen()==(variant!=2) && own::g_table.mask[0]==8 &&
                bytes(W(file))==rules(8) && !own::deferred.wanted);
            printf("H8 variant=%d resumed=%d\n",variant,own::PanelOpen());
            return 0;
        };
        for (int variant:{0,1,2}) failures+=panel(variant);
        const auto bad=path("bad",mark);
        SeedInput(bad,"damaged");
        HANDLE h=CreateFileW(W(bad).c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        REQUIRE(h!=INVALID_HANDLE_VALUE); failures+=blocked("bad"); CloseHandle(h);
        failures+=blocked("bad"); REQUIRE(bytes(W(bad))=="damaged");
        REQUIRE(!failures);
        return 0;
    }
    if (mode==7) {
        using E=mapview::MapEvent;
        using staging5::Role;
        fixturePollOnly=true;
        static int direct=0;
        gfn::g_edit=[](void*,const void*) {++direct; return false;};
        static int sends=0;
        gfn::mockRequestsEnabled=true;
        gfn::mockRequest=[](const gfn::StickOp& op){++sends; return op.kind==gfn::kPlant;};
        auto frame=[] {g_followAt=0; Update(g_site); guest_edit::Step(false); StepGuestBake(false);};
        auto test=[&](Role role,int fault) {
            ResetDesign(); ResetRadii(); g_guestBakeUnresolved=false; sends=0;
            const bool guest=role==Role::Guest,solo=role==Role::Solo;
            const std::string a="base"+std::to_string(++index), b="next"+std::to_string(index);
            printf("Update role=%d fault=%d\n",int(role),fault);
            const auto prefix="save: loaded from x/saves/"+a+".save\n";
            g_logPath=root+"\\run.hold."+a+".log"; g_logNext=GetTickCount64()+60000;
            SeedInput(g_logPath,prefix+"site 'Sample' loaded in 1 ms\n");
            mock::observed={g_site,g_site,index,"sample",a}; WitnessLoad(prefix.size());
            dtg::tickSite=g_site; mock::scanned=true;
            api.Session=guest ? mock::GuestTwo : solo ? mock::Solo : mock::Host;
            mock::Site(!solo,guest ? 2 : 0); mock::published=role;
            frame(); REQUIRE(g_atSave==a && dtg::Identify(g_site).role==role);
            g_live=g_fromSticks=g_mapOpen=g_map.edit=true;
            g_areas=g_site+dtg::g_areasOff;
            auto* table=reinterpret_cast<Area*>(g_areas);
            stake::Stick pts[4]{{0,0,2,2,0,1},{5,0,2,2,0,2}};
            for (int i=0;i<8;++i) table[i]=CountedFixture(1,1,0,0,0);
            auto expose=[&](int n){table[0]=CountedFixture(1,n+1,uintptr_t(pts),uintptr_t(pts+n),uintptr_t(pts+4));};
            expose(2); *reinterpret_cast<float*>(g_areas+0x42C)=.02f;
            g_design={}; stake::AddArea(g_design,0,false,pts,2); g_stake=0;
            g_lockedColours=8; g_names[1]="Original";
            bank::SetLegWidth(g_roadWidths,0,1,2,{7,0});
            g_historyOwner=dtg::bound;
            g_undo.Push({Was{0,0,pts[0]}},"back"); g_redo.Push({Was{0,1,pts[1]}},"ahead");
            const auto queued=SaveGate(); REQUIRE(queued()==!guest);
            fixtureSubmits.clear();
            const bool pending=guest && fault!=5;
            if (guest) {
                E rename{E::NameColour}; rename.area=1; rename.name="Visiting"; MapEdit(rename);
                E lock{E::LockColour}; lock.area=2; MapEdit(lock);
                bank::SetLegWidth(g_roadWidths,0,1,2,{4,0});
                REQUIRE(guest_edit::PrivateValues() && g_lockedColours==12 && g_names[1]=="Visiting");
                if (pending) {
                    E add{E::Add}; add.area=0; add.x=10; add.z=0; add.y=2;
                    MapEdit(add); guest_edit::Step(false);
                    REQUIRE(sends==1 && guest_edit::run && guest_edit::run->pending);
                }
            }
            const auto epoch=g_loadEpoch.load();
            const auto append=[&]{SeedInput(g_logPath,"save: wrote x/saves/"+b+".save at tick 9\n",false,true);};
            if (fault==0) {
                HANDLE h=CreateFileW(W(g_logPath).c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
                REQUIRE(h!=INVALID_HANDLE_VALUE);
                frame(); CloseHandle(h);
            } else if (fault==1) {
                fixtureAppend=[&]{SeedInput(g_logPath,"ordinary line\n",false,true);};
                frame(); REQUIRE(!fixtureAppend);
            } else if (fault==2) {
                SeedInput(g_logPath,"save: wro",false,true); frame();
                SeedInput(g_logPath,"te x/saves/"+a+".save at tick 7\n",false,true);
            } else {
                if (fault==4) append(); else mock::observed.save=b;
                frame();
            }
            REQUIRE(!queued() && !SaveGate()() && !dtg::Identify(g_site).context.Loaded() && g_atSave==a);
            REQUIRE(fixtureSubmits.empty() && !g_guestBakeUnresolved);
            if (pending) REQUIRE(guest_edit::run && guest_edit::run->pending && sends==1);
            if (fault<=2) REQUIRE(!g_loadHold && g_loadEpoch.load()==epoch);
            else REQUIRE(g_waitingSlot && g_loadEpoch.load()!=epoch);
            if (fault==3) mock::observed.save=a;
            if (fault==4) mock::observed.save=b;
            if (fault>=5) append();
            if (pending) {pts[2]={10,0,2,2,0,3}; expose(3);}
            frame(); frame();
            REQUIRE(g_atSave==(fault>=4 ? b : a) && dtg::Identify(g_site).role==role && !g_waitingSlot);
            REQUIRE(queued()==(!guest && fault<=2) && SaveGate()()==!guest);
            if (guest) {
                REQUIRE(!guest_edit::run && !g_guestBakeUnresolved && sends==int(pending) && fixtureSubmits.empty());
                REQUIRE(g_names[1]=="Visiting" && g_lockedColours==12 && bank::LegWidth(g_roadWidths,0,1,2,0)==4);
                api.Session=mock::Host; mock::PublishMockRole(1,0); frame();
                REQUIRE(g_names[1]=="Original" && g_lockedColours==8 && bank::LegWidth(g_roadWidths,0,1,2,0)==7);
            } else {
                REQUIRE(g_undo.TopLabel()=="back" && g_redo.TopLabel()=="ahead");
                REQUIRE(fixtureSubmits.empty());
            }
            return 0;
        };
        int failures=0;
        for (int n=0;n<=6;++n) {
            if (n<=2) failures+=test(Role::Solo,n);
            if (n<=3) failures+=test(Role::Host,n);
            failures+=test(Role::Guest,n);
        }
        REQUIRE(!failures && !direct);
        puts("PASS Update poll boundary, locked log, append race, partial line, cancelled change, Guest visit and pending replies");
        return 0;
    }
    if (mode==6) {
        const std::vector<std::string> suffix{"_curve_radii.txt","_curve_bank.txt","_ramps.txt","_locks.txt",
                                               "_loops.txt","_road_paths.txt","_names.txt","_owners.txt"};
        auto path=[&](const std::string& slot,int i){return persave::File(SitesDir(),"sample",slot,suffix[i].c_str());};
        auto list=[&](const std::string& slot) {
            std::vector<std::string> out;
            for (int i=0;i<8;++i) out.push_back(bytes(W(path(slot,i))));
            return out;
        };
        auto host=[&]{api.Session=mock::Host; mock::PublishMockRole(1,0);};
        auto load=[&](const std::string& slot,bool guest) {
            ResetDesign(); ResetRadii();
            const auto prefix="save: loaded from x/saves/"+slot+".save\n";
            g_logPath=root+"\\run.carry."+std::to_string(++index)+".log";
            g_logNext=GetTickCount64()+60000;
            SeedInput(g_logPath,prefix+"site 'Sample' loaded in 1 ms\n");
            mock::observed={g_site,g_site,index,"sample",slot}; WitnessLoad(prefix.size());
            dtg::tickSite=g_site;
            if (guest) {api.Session=mock::GuestTwo; mock::PublishMockRole(1,2);} else host();
            g_followAt=0; const bool ok=FollowSave(); mock::PublishMockRole();
            return ok && g_atSave==slot;
        };
        auto poll=[] {g_followAt=0; return FollowSave();};
        auto append=[&](const std::string& slot){SeedInput(g_logPath,"save: wrote x/saves/"+slot+".save at tick 9\n",false,true);};
        auto observe=[&](const std::string& slot){mock::observed.save=slot; mock::published=staging5::Resolve(mock::Evidence(g_site));};
        auto occupied=[&] {
            const std::string a="visit",b="occupied";
            for (int i=0;i<8;++i) {
                SeedInput(path(a,i),"first"+std::to_string(i));
                SeedInput(path(b,i),"second"+std::to_string(i));
            }
            const auto first=list(a),second=list(b);
            REQUIRE(load(a,true)); fixtureSubmits.clear();
            append(b); observe(b);
            REQUIRE(poll() && g_atSave==b && fixtureSubmits.empty());
            host(); guest_edit::CheckRole();
            g_names[2]="Host"; g_lockedColours=2; g_bankE[42]=3;
            SaveBank(); SaveNames(); SaveLocks(); SaveRadii(); SaveStretches(); SaveLoops(); SaveRoadPaths();
            REQUIRE(g_saveQ.Flush(5000));
            const bool kept=list(a)==first && list(b)==second && !SaveGate()();
            printf("S1 promotion occupied preserved=%d\n",kept);
            REQUIRE(kept);
            REQUIRE(load(b,false) && SaveGate()());
            g_lockedColours=4; SaveLocks(); REQUIRE(g_saveQ.Flush(5000));
            REQUIRE(bytes(W(path(b,3)))==colour_locks::Serialize(4) && list(a)==first);
            return 0;
        };
        auto carry=[&](int fault) {
            const auto a="from"+std::to_string(fault), b="into"+std::to_string(fault);
            owners::Table own; own.on=true; own.mask[0]=8;
            SeedInput(path(a,7),owners::Serialise(own));
            REQUIRE(load(a,false));
            g_areas=g_site+dtg::g_areasOff;
            auto* table=reinterpret_cast<Area*>(g_areas);
            stake::Stick stakes[3]{{1,0,2,2,0,1},{4,0,2,2,0,2},{4,4,2,2,0,3}};
            for (int i=0;i<8;++i) table[i]=CountedFixture(1,1,0,0,0);
            table[0]=CountedFixture(1,4,uintptr_t(stakes),uintptr_t(stakes+3),uintptr_t(stakes+3));
            g_live=g_fromSticks=true;
            const uint64_t k=(1ull<<32)|2;
            g_radius[k]=11; g_bankE[k]=2;
            g_names[0]="East"; g_lockedColours=8;
            g_loops.on[0]=true; g_loops.ids[0]={1,2,3}; g_roadPaths.col[0].manual=true;
            g_stretches={{0,1,2,1,"prior",false,{{1,1,0,0},{2,1,0,3}}}};
            SaveRadii(); SaveBank(); SaveStretches(); SaveLocks(); SaveLoops(); SaveRoadPaths(); SaveNames();
            REQUIRE(g_saveQ.Flush(5000) && g_saveQ.TakeFailures().empty());
            const auto original=list(a);
            REQUIRE(std::none_of(original.begin(),original.end(),[](auto& s){return s.empty();}));
            fixtureSubmits.clear();
            const auto cursor=g_startupSaveWrites.next;
            if (!fault) {
                observe(b);
                REQUIRE(!poll() && g_atSave==a && fixtureSubmits.empty());
            }
            append(b); observe(b);
            if (fault==1) fixtureFailWrite=path(b,2);
            bool dropped=false;
            if (fault>=2) mock::beforeWorkerRole=[&] {
                if (Exists(path(b,0)) && Exists(path(b,1))) {mock::published=staging5::Role::Unknown; dropped=true;}
            };
            const bool result=poll();
            mock::beforeWorkerRole={}; fixtureFailWrite.clear(); mock::published=staging5::Role::Host;
            printf("S7 fault=%d result=%d attempts=%zu dropped=%d\n",fault,result,fixtureSubmits.size(),dropped);
            REQUIRE(list(a)==original);
            if (fault) {
                REQUIRE(!result && g_atSave==a && !dtg::bound.Known() && g_startupSaveWrites.next==cursor);
                REQUIRE((fault==1 || dropped) && bytes(W(path(b,0)))==original[0] && bytes(W(path(b,1)))==original[1]);
                for (int i=2;i<8;++i) REQUIRE(!Exists(path(b,i)));
                if (fault==3) {
                    SeedInput(path(b,1),"foreign");
                    REQUIRE(!poll() && bytes(W(path(b,1)))=="foreign" && list(a)==original);
                    return 0;
                }
                fixtureSubmits.clear();
                REQUIRE(poll() && fixtureSubmits.size()==6);
            } else REQUIRE(result && fixtureSubmits.size()==8);
            REQUIRE(list(a)==original && list(b)==original && g_atSave==b && g_startupSaveWrites.next>cursor);
            fixtureSubmits.clear(); REQUIRE(poll() && fixtureSubmits.empty());
            return 0;
        };
        int failures=occupied();
        for (int i:{0,1,2,3}) failures+=carry(i);
        REQUIRE(!failures);
        return 0;
    }

    if (mode==5) {
        const auto game=fixtureBoundary/L"game";
        const auto accounts=fixtureBoundary/L"roaming"/L"Dirt Town";
        const auto primary=accounts/L"101"/L"log", sibling=accounts/L"202"/L"log";
        const auto alias=game/L"out/home/101/log";
        REQUIRE(fs::equivalent(primary,alias));
        SeedInput(U8((game/L"steam_appid.txt").c_str()),"1");
        const std::string line="site 'Sample' loaded in 1 ms\n";
        auto write=[](const auto& file,const std::string& data){SeedInput(U8(file.c_str()),data);};
        auto open=[&](const std::string& slot,int layout) {
            ResetDesign(); ResetRadii();
            const auto name="run.named."+std::to_string(++index)+".log";
            const auto canonical=primary/name;
            const auto prefix="save: loaded from x/saves/"+slot+".save\n";
            write(canonical,prefix+line);
            const auto local=dump_log::LocalRun(canonical.wstring(),game);
            if (fs::path(local)==canonical || !fs::equivalent(local,canonical)) return false;
            auto use=layout==1 ? fs::path(local) : canonical;
            if (layout==2) {
                const auto fake=fixtureBoundary/L"other";
                write(fake/L"steam_appid.txt","1");
                use=fake/L"out/home/101/log"/name;
                write(use,prefix+line);
                if (dump_log::LocalRun(canonical.wstring(),fake)!=canonical.wstring()) return false;
            }
            g_logPath=U8(use.c_str()); g_logNext=GetTickCount64()+60000;
            mock::observed={g_site,g_site,index,"sample",slot}; WitnessLoad(prefix.size());
            dtg::tickSite=g_site; mock::scanned=true; api.Session=mock::Solo; mock::Site(0,0);
            g_followAt=0; const bool ok=FollowSave(); mock::PublishMockRole();
            return ok && g_saveSolo;
        };
        auto retry=[](int n=7){for (int i=1;i<=n;++i) CheckLateSolo(GetTickCount64()+60000ull*i);};
        auto locked=[](const fs::path& file,DWORD share) {
            return CreateFileW(file.c_str(),GENERIC_READ,share,nullptr,OPEN_EXISTING,0,nullptr);
        };
        independent::Project project;
        project.Create(0,false).pts={{0,0,2,0,project.nextId++},{8,0,2,0,project.nextId++}};
        const auto data=independent::Encode(project);
        REQUIRE(!data.empty());
        int failures=0;
        auto exercise=[&](int fault) {
            const auto slot="origin"+std::to_string(fault);
            const auto log=primary/("run.origin"+std::to_string(fault)+".log");
            const auto other=sibling/log.filename();
            const auto folder=fs::path(W(SitesDir()))/L"sample";
            const auto pending=project_draft::Path(folder,log,0);
            const auto source=fs::path(pending).replace_extension(L".source");
            const auto target=folder/(slot+"_points.sdpoints");
            const auto choice=folder/(slot+project_draft::SourceSuffix);
            const auto event="save: wrote x/saves/"+slot+".save at tick 7\n";
            const auto full=line+event;
            write(pending,data); write(source,"points\n");
            if (fault!=3) write(log,full);
            if (fault==3 || fault==4) write(other,full);
            if (fault==5) write(log,line+"ordinary frame interrupted");
            if (fault==6 || fault==7) write(log,line+(fault==6 ? "save: wr" : event.substr(0,event.size()-1)));
            if (fault==13 || fault==14) {
                const auto adjacent=primary/("run.other"+std::to_string(fault)+".log");
                const auto otherDraft=project_draft::Path(folder,adjacent,0);
                write(adjacent,full); write(otherDraft,data);
                write(log,line+(fault==13 ? "ordinary frame" : "save: wr"));
                REQUIRE(open(slot,0)); retry();
                if (fault==13) return int(g_recoveryPending || bytes(target)!=data || fs::exists(otherDraft) ||
                    bytes(pending)!=data || bytes(source)!="points\n" || fs::exists(choice));
                REQUIRE(g_recoveryPending && !fs::exists(target) && !fs::exists(choice));
                write(log,full); retry();
                return int(!g_recoveryPending || fs::exists(target) || fs::exists(choice) ||
                    bytes(otherDraft)!=data || bytes(pending)!=data || bytes(source)!="points\n");
            }
            if (fault==15) {
                const auto blocked=accounts/L"303"/L"log";
                write(blocked,"not a log directory");
                REQUIRE(open(slot,0)); retry();
                return int(!g_recoveryPending || fs::exists(target) || fs::exists(choice) ||
                    bytes(pending)!=data || bytes(source)!="points\n");
            }
            if (fault>=8) {
                const auto hold=locked(log,0);
                REQUIRE(hold!=INVALID_HANDLE_VALUE);
                const bool loaded=open(slot,0);
                retry();
                const bool waited=g_recoveryPending && !fs::exists(target) && !fs::exists(choice);
                CloseHandle(hold);
                REQUIRE(loaded && waited);
                const auto second=locked(fault==8 ? pending : source,FILE_SHARE_READ);
                REQUIRE(second!=INVALID_HANDLE_VALUE);
                retry(1);
                const bool held=g_recoveryPending && !fs::exists(choice) &&
                    (fault==8 ? !fs::exists(target) && bytes(pending)==data : bytes(target)==data);
                CloseHandle(second);
                if (fault==10 && fs::exists(target)) write(target,"changed");
                if (fault==11) write(log,line+"save: wrote x/saves/other.save at tick 8\n");
                if (fault==12) {mock::scanned=false; retry(1); REQUIRE(!fs::exists(choice)); mock::scanned=true;}
                retry();
                if (fault==10 || fault==11) return int(!held || bytes(source)!="points\n" || fs::exists(choice) ||
                    bytes(target)!=(fault==10 ? "changed" : data));
                return int(!held || g_recoveryPending || bytes(target)!=data || bytes(choice)!="points\n");
            }
            const int layout=fault==1 || fault==4 ? 1 : fault==2 ? 2 : 0;
            REQUIRE(open(slot,layout)); retry();
            const auto intact=[&]{return !fs::exists(target) && bytes(pending)==data && bytes(source)=="points\n";};
            if (fault<2) return int(g_recoveryPending || bytes(target)!=data || bytes(choice)!="points\n");
            if (fault==2 || fault==4) return int(!g_recoveryPending || !intact() || fs::exists(choice));
            if (fault==3 || fault==5) {
                points();
                const bool once=g_independent && intact() && bytes(choice)=="points\n";
                REQUIRE(open(slot,0)); retry();
                return int(!once || g_recoveryPending || !g_restorePoints || !intact() || bytes(choice)!="points\n");
            }
            const bool safe=g_recoveryPending && intact() && !fs::exists(choice) &&
                g_recoveryNotice.find(U8(pending.stem().c_str()))!=std::string::npos &&
                g_recoveryNotice.find(U8(pending.filename().c_str()))!=std::string::npos &&
                g_recoveryNotice.find(U8(source.filename().c_str()))!=std::string::npos &&
                g_recoveryNotice.find(".source")!=std::string::npos;
            write(log,full); retry();
            return int(!safe || g_recoveryPending || bytes(target)!=data || bytes(choice)!="points\n");
        };
        // A failed case must not leave its pending pair in the scan of the next case.
        fs::create_directories(sibling);
        bool denied=false;
        const auto inaccessible=[&](const wchar_t* path)->DWORD {
            if (fs::path(path)==sibling) {denied=true; SetLastError(ERROR_ACCESS_DENIED); return INVALID_FILE_ATTRIBUTES;}
            return GetFileAttributesW(path);
        };
        REQUIRE(project_draft::Locate(primary,L"run.check.log",inaccessible)==project_draft::Origin::Unknown && denied);
        for (int i=0;i<=15;++i) {
            const auto result=exercise(i);
            printf("origin %d failure=%d\n",i,result);
            failures+=result;
            ResetDesign(); ResetRadii();
            const auto pending=fs::path(W(SitesDir()))/L"sample"/L"pending";
            REQUIRE(pending==fixtureBoundary/L"site_data/sample/pending");
            if (fs::exists(pending)) fs::rename(pending,fixtureBoundary/("kept"+std::to_string(i)));
        }
        REQUIRE(!failures);
        return 0;
    }
    if (mode==4) {
        const std::string prefix="save: loaded from x/saves/owner.save\n";
        const std::string line="site 'Sample' loaded in 1 ms\n";
        const auto first=prefix+line;
        const auto poll=[] {g_followAt=0; return FollowSave();};
        auto observe=[&](unsigned generation,int load) {
            mock::observed={g_site,g_site,generation,"sample","owner"};
            WitnessLoad(prefix.size()+(load-1)*line.size());
        };
        stake::Stick pts[2]{{1,0,2,2,0,1},{2,0,2,2,0,2}};
        auto init=[&](int n) {
            ResetDesign(); ResetRadii(); api.Session=mock::Solo; mock::scanned=true;
            g_logNext=GetTickCount64()+60000;
            g_logPath=root+"\\run.proof"+std::to_string(n)+".log";
            SeedInput(g_logPath,first);
            dtg::tickSite=g_site; mock::Site(0,0); observe(n,1);
            if (!poll() || !g_saveSolo) return false;
            mock::PublishMockRole();
            g_areas=g_site+dtg::g_areasOff;
            auto* table=reinterpret_cast<Area*>(g_areas);
            pts[0].x=1;
            for (int i=0;i<8;++i) table[i]=CountedFixture(1,1,0,0,0);
            table[0]=CountedFixture(1,3,uintptr_t(pts),uintptr_t(pts+2),uintptr_t(pts+2));
            g_historyOwner=dtg::bound;
            g_undo.Push({Was{0,0,pts[0]}},"before");
            g_redo.Push({Was{0,1,pts[1]}},"after");
            return true;
        };
        auto blocked=[&] {
            return !poll() && !dtg::bound.Loaded() && !SaveGate()() && !RememberSource() &&
                !StoreProject(g_editor.project,why) && g_undo.Empty() && g_redo.Empty();
        };
        auto skipped=[&](bool early) {
            const int n=early ? 10 : 20;
            REQUIRE(init(n));
            SeedInput(g_logPath,line,false,true);
            if (early) observe(n+2,3);
            REQUIRE(blocked() && blocked());
            SeedInput(g_logPath,line,false,true);
            if (!early) {observe(n+1,2); REQUIRE(blocked() && blocked());}
            observe(n+2,3);
            REQUIRE(poll() && poll() && g_saveSolo && dtg::bound==mock::observed);
            REQUIRE(g_undo.Empty() && g_redo.Empty());
            return 0;
        };
        auto reread=[&](int fault) {
            const int n=30+fault*10;
            REQUIRE(init(n));
            const auto path=g_logPath;
            const auto queued=SaveGate(); REQUIRE(queued());
            g_logPath=root+"\\run.other"+std::to_string(n)+".log";
            SeedInput(g_logPath,first);
            REQUIRE(blocked() && !queued());
            g_logPath=path;
            if (fault==5) SeedInput(g_logPath,"ordinary frame\nsave: wrote x/saves/owner.save at tick 9\n",false,true);
            if (fault==6) {
                mock::observed.load.line="site 'Sample' loaded in 2 ms\n";
                REQUIRE(blocked() && !queued());
                observe(n,1);
            }
            if (fault==1) pts[0].x=9; // same IDs, different targets
            if (fault==2) {
                const auto replacement=path+".new";
                SeedInput(replacement,first);
                REQUIRE(MoveFileExW(W(replacement).c_str(),W(path).c_str(),MOVEFILE_REPLACE_EXISTING));
                REQUIRE(blocked() && blocked());
                observe(n+1,1);
            }
            if (fault==3) {mock::scanned=false; REQUIRE(blocked()); mock::scanned=true;}
            if (fault==4) {api.Session=mock::Host; mock::Site(1,0);}
            REQUIRE(poll() && dtg::bound==mock::observed);
            REQUIRE(!queued());
            if (fault==0 || fault==3 || fault==5 || fault==6) {
                REQUIRE(g_saveSolo && g_historyOwner==dtg::bound && g_undo.TopLabel()=="before" && g_redo.TopLabel()=="after");
                REQUIRE(ProjectGate()());
            } else REQUIRE(g_undo.Empty() && g_redo.Empty());
            return 0;
        };
        auto menu=[&] {
            REQUIRE(init(100));
            const auto old=mock::observed;
            dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
            dtg::tickSite=g_site; mock::observed=old;
            g_logPath=root+"\\run.menu.log"; SeedInput(g_logPath,first);
            mock::scanned=false; REQUIRE(blocked()); mock::scanned=true; REQUIRE(blocked());
            observe(101,1); REQUIRE(poll() && g_saveSolo && g_undo.Empty() && g_redo.Empty());
            return 0;
        };
        int faults=0;
        for (bool early:{false,true}) faults+=skipped(early);
        for (int n:{0,1,2,3,4,5,6}) faults+=reread(n);
        faults+=menu();
        REQUIRE(!faults);
        puts("PASS independent load witness, late/early skipped load, identical reread, replacement, reused IDs, role gap, role change, menu");
        return 0;
    }
    if (mode==2) {
        static bool online=false;
        static int player=0;
        api.Session=[](int* p){*p=player;return int(online);};
        auto load=[&](const std::string& name,bool early=false,bool newGame=false) {
            ResetDesign(); ResetRadii();
            g_logNext=GetTickCount64()+60000;
            g_logPath=root+"\\run.crew."+std::to_string(++index)+".log";
            std::string log=name.empty() ? "" : "save: loaded from x/saves/"+name+".save\n";
            SeedInput(g_logPath,log+"site 'Sample' loaded in 1 ms\n");
            mock::observed={g_site,g_site,index,"sample",newGame ? "~unsaved" : name,newGame};
            WitnessLoad(log.size());
            dtg::tickSite=g_site; mock::PublishMockRole(online,player);
            g_mapOpen=early; FollowSave(); mock::PublishMockRole(online,player); ProjectKey(0);
        };
        return TestCrewSaveIsolation(root,load,online,player);
    }
    if (mode==1 || mode==3) {
        using E=mapview::MapEvent;
        ImGui::CreateContext();
        auto makeRoad=[] {
            auto& p=g_editor.project;
            p.Create(0,false).pts={{10,15,7,0,p.nextId++},{12,24,8,0,p.nextId++}};
            g_design=independent::Design(p); g_stake=0;
        };
        auto loadNamed=[&](const std::string& slot) {
            g_logNext=GetTickCount64()+60000;
            g_logPath=root+"\\run.named."+std::to_string(++index)+".log";
            SeedInput(g_logPath,"save: loaded from x/saves/"+slot+".save\nsite 'Sample' loaded in 1 ms\n");
            mock::observed={g_site,g_site,index,"sample",slot};
            WitnessLoad(("save: loaded from x/saves/"+slot+".save\n").size());
            dtg::tickSite=g_site; mock::Site(0,0); g_followAt=0; FollowSave(); mock::PublishMockRole();
        };
        static fs::path temp;
        static int fault;
        static bool hit;
        auto arm=[&](int which,const fs::path& file) {
            fault=which; hit=false; temp=file.wstring()+L".tmp";
            api.Session=[](int* player) {
                if (!hit && ((fault<=2 && fs::exists(temp)) || (fault>=3 && g_saveSolo))) {
                    hit=true;
                    if (fault==0) ++mock::observed.generation;
                    if (fault==1) SeedInput(g_logPath,"save: wrote x/saves/foreign.save at tick 9\n",false,true);
                    if (fault==2) SeedInput(g_logPath,"site 'Sample' loaded in 2 ms\n",false,true);
                    if (fault==3) SeedInput(g_logPath,"partial",false,true);
                    if (fault==4) mock::scanned=false;
                }
                return mock::Solo(player);
            };
        };
        if (mode==3) {
            auto seed=[&](std::string slot) {
                start(0); makeRoad();
                if (!StoreProject(g_editor.project,why)) std::exit(2);
                const auto claim=g_projectDraft;
                SeedInput(g_logPath,"save: wrote x/saves/"+slot+".save at tick 4\n",false,true);
                dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
                return claim;
            };
            auto missing=[&](int which) {
                const auto slot="claim"+std::to_string(which);
                const auto first=seed(slot);
                const auto original=W(g_logPath);
                const auto data=bytes(first);
                const auto other=which==2 ? seed(slot) : fs::path{};
                HANDLE held=INVALID_HANDLE_VALUE;
                if (which==3) {
                    REQUIRE(fs::path(original).parent_path()==fixtureBoundary && fs::remove(original));
                } else {
                    held=CreateFileW(original.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
                    REQUIRE(held!=INVALID_HANDLE_VALUE);
                }
                loadNamed(slot); points();
                const auto dest=W(SaveFile("_points.sdpoints")), choice=W(SaveFile(project_draft::SourceSuffix));
                const bool blocked=g_recoveryPending && !g_recoveryNotice.empty() && !g_independent &&
                    !g_projectLoaded && !fs::exists(dest) && !fs::exists(choice);
                if (held!=INVALID_HANDLE_VALUE) CloseHandle(held);
                printf("S1 original log case %d blocked=%d pending=%d points=%d choice=%d\n",
                       which,blocked,g_recoveryPending,int(fs::exists(dest)),int(fs::exists(choice)));
                REQUIRE(blocked && !data.empty() && bytes(first)==data);
                g_nextSoloCheck=0; g_followAt=0; FollowSave();
                if (which==1) {
                    points();
                    REQUIRE(g_independent && !fs::exists(first) && bytes(dest)==data && bytes(choice)=="points\n");
                } else if (which==2) {
                    REQUIRE(g_recoveryPending && !g_recoveryNotice.empty() && fs::exists(first) && fs::exists(other));
                    REQUIRE(!fs::exists(dest) && !fs::exists(choice));
                } else {
                    for (int retry=0; retry<8; ++retry) CheckLateSolo(GetTickCount64()+60000ull*(retry+1));
                    REQUIRE(!g_recoveryNotice.empty() && fs::exists(first) && !fs::exists(dest) && !fs::exists(choice));
                    REQUIRE(!g_recoveryPending && g_recoveryAttempts==kRecoveryLimit && !g_restorePoints);
                }
                return 0;
            };
            auto existing=[&](int count,int kind) {
                const auto slot="old"+std::to_string(count)+std::to_string(kind);
                std::vector<fs::path> kept;
                for (int i=0;i<count;++i) kept.push_back(seed(slot));
                const auto project=persave::File(SitesDir(),"sample",slot,"_points.sdpoints");
                const auto choice=persave::File(SitesDir(),"sample",slot,project_draft::SourceSuffix);
                independent::Project old;
                old.Create(0,false).pts={{0,0,7,0,old.nextId++},{5,0,7,0,old.nextId++}};
                const auto encoded=independent::Encode(old);
                REQUIRE(!encoded.empty() && encoded!=bytes(kept.front()));
                if (kind!=2) SeedInput(project,encoded);
                if (kind!=1) SeedInput(choice,"points\n");
                loadNamed(slot);
                REQUIRE(!g_recoveryNotice.empty());
                const auto notice=g_recoveryNotice;
                if (kind==2) {
                    points();
                    REQUIRE(!g_projectLoaded && !g_independent && g_recoveryPending && !fs::exists(W(project)));
                } else {
                    REQUIRE(!g_recoveryPending && g_restorePoints==(kind==0));
                    REQUIRE(LoadProject() && independent::Encode(g_editor.project)==encoded && bytes(W(project))==encoded);
                    if (kind==1) REQUIRE(!fs::exists(W(choice)));
                }
                CheckLateSolo(GetTickCount64()+60000);
                REQUIRE(g_recoveryNotice==notice);
                for (auto f:kept) REQUIRE(fs::exists(f) && bytes(f.replace_extension(L".source"))=="points\n");
                return 0;
            };
            auto interrupted=[&](int failure) {
                const auto slot="move"+std::to_string(failure);
                auto pending=seed(slot);
                const auto original=bytes(pending);
                const auto pref=fs::path(pending).replace_extension(L".source");
                HANDLE h=CreateFileW(pref.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
                REQUIRE(h!=INVALID_HANDLE_VALUE);
                loadNamed(slot);
                if (failure==6) {
                    for (int retry=0;retry<8;++retry) CheckLateSolo(GetTickCount64()+60000ull*(retry+1));
                    CloseHandle(h);
                    REQUIRE(g_recoveryAttempts==kRecoveryLimit && !g_recoveryPending && !g_recoveryNotice.empty());
                    REQUIRE(!g_restorePoints && LoadProject() && independent::Encode(g_editor.project)==original);
                    REQUIRE(bytes(pref)=="points\n" && !fs::exists(W(SaveFile(project_draft::SourceSuffix))));
                    return 0;
                }
                CloseHandle(h);
                const auto project=SaveFile("_points.sdpoints"), choice=SaveFile(project_draft::SourceSuffix);
                REQUIRE(g_recoveryPending && !g_recoveryProof.target.empty() && !fs::exists(pending));
                REQUIRE(bytes(W(project))==original && bytes(pref)=="points\n" && !fs::exists(W(choice)));
                if (failure==1) SeedInput(project,"changed");
                if (failure==2) SeedInput(U8(pref.c_str()),"configured\n");
                if (failure==3) {ResetDesign(); ResetRadii(); loadNamed(slot);}
                if (failure==4) SeedInput(choice,"existing");
                if (failure==5) {
                    mock::scanned=false; CheckLateSolo(GetTickCount64()+60000);
                    REQUIRE(g_recoveryPending && fs::exists(pref) && !fs::exists(W(choice)));
                    mock::scanned=true;
                }
                CheckLateSolo(GetTickCount64()+120000);
                if (!failure || failure==5) {
                    REQUIRE(!g_recoveryPending && bytes(W(choice))=="points\n" && !fs::exists(pref));
                } else {
                    REQUIRE(!g_recoveryNotice.empty() && bytes(pref)==(failure==2 ? "configured\n" : "points\n"));
                    REQUIRE(bytes(W(choice))==(failure==4 ? "existing" : ""));
                    if (failure==3) REQUIRE(!g_recoveryPending && LoadProject() && !g_restorePoints);
                }
                REQUIRE(bytes(W(project))==(failure==1 ? "changed" : original));
                return 0;
            };
            auto late=[&] {
                const auto pending=seed("late");
                const auto original=bytes(pending);
                api.Session=mock::Host;
                loadNamed("late");
                REQUIRE(!g_saveSolo && !g_projectLoaded);
                api.Session=mock::Solo; mock::PublishMockRole(0,0);
                g_map.importOpen=g_fromSticks=g_live=true; g_convertLoadTried=false;
                REQUIRE(SoloSession() && !PrepareProjectImport() && !g_convertLoadTried);
                CopyStakesToProject({{0,1}});
                REQUIRE(!g_projectLoaded && !LoadProject() && !RememberSource() && fs::exists(pending));
                g_nextSoloCheck=0; FollowSave();
                REQUIRE(g_saveSolo && PrepareProjectImport() && g_projectLoaded);
                REQUIRE(independent::Encode(g_editor.project)==original && !fs::exists(pending));
                return 0;
            };
            int errors=0;
            for (int count:{1,2}) for (int kind:{0,1,2}) errors+=existing(count,kind);
            for (int fault=0;fault<=6;++fault) errors+=interrupted(fault);
            errors+=late();
            // Exercise each recovery state on a clean set of synthetic logs.
            auto retryAll=[] {
                for (int i=1;i<=8;++i) CheckLateSolo(GetTickCount64()+60000ull*i);
            };
            auto missingChoice=[&](int choice) {
                const auto slot="noedit"+std::to_string(choice);
                const auto old=seed("unrelated");
                const auto log=g_logPath;
                const auto data=bytes(old), text=bytes(W(log));
                REQUIRE(fs::path(W(log)).parent_path()==fixtureBoundary && fs::remove(W(log)));
                const auto pref=persave::File(SitesDir(),"sample",slot,project_draft::SourceSuffix);
                const auto dest=persave::File(SitesDir(),"sample",slot,"_points.sdpoints");
                const std::string before=choice==2 ? "configured\n" : "points\n";
                if (choice) SeedInput(pref,before);
                loadNamed(slot); retryAll();
                if (!choice) points();
                const bool once=!g_recoveryPending && bytes(W(pref))==before && !fs::exists(W(dest));
                dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
                loadNamed(slot); retryAll();
                const bool twice=!g_recoveryPending && g_restorePoints==(choice!=2) &&
                    bytes(W(pref))==before && !fs::exists(W(dest)) && bytes(old)==data;
                SeedInput(log,text);
                printf("C1 choice=%d initial=%d reload=%d\n",choice,once,twice);
                REQUIRE(once && twice);
                return 0;
            };
            auto lostWith=[&](bool lostFirst,int count) {
                const auto slot="lost"+std::to_string(lostFirst)+std::to_string(count);
                std::vector<std::pair<fs::path,std::string>> kept;
                std::string log,text;
                for (int i=0;i<=count;++i) {
                    const bool lost=i==(lostFirst ? 0 : count);
                    auto path=seed(lost ? "unrelated" : slot);
                    kept.emplace_back(path,bytes(path));
                    path.replace_extension(L".source");
                    kept.emplace_back(path,bytes(path));
                    if (lost) { log=g_logPath; text=bytes(W(log)); }
                }
                REQUIRE(fs::path(W(log)).parent_path()==fixtureBoundary && fs::remove(W(log)));
                bool ok=true;
                for (int i=0;i<2;++i) {
                    loadNamed(slot); retryAll(); points();
                    ok=ok && g_recoveryPending && !g_independent &&
                        g_recoveryNotice.find("matching draft")!=std::string::npos &&
                        g_recoveryNotice.find(U8(fs::path(W(log)).filename().c_str()))!=std::string::npos &&
                        g_recoveryNotice.find(".source")!=std::string::npos &&
                        !fs::exists(W(SaveFile("_points.sdpoints"))) && !fs::exists(W(SaveFile(project_draft::SourceSuffix)));
                    for (auto& [path,data]:kept) ok=ok && !data.empty() && bytes(path)==data;
                    dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
                }
                SeedInput(log,text);
                REQUIRE(ok);
                return 0;
            };
            auto uncertain=[&](int type,bool beside) {
                const auto slot="uncertain"+std::to_string(type)+std::to_string(beside);
                const auto old=seed(slot);
                const auto log=g_logPath;
                const auto text=bytes(W(log)), data=bytes(old);
                const auto other=beside ? seed(slot) : fs::path{};
                const auto second=beside ? bytes(other) : "";
                HANDLE h=INVALID_HANDLE_VALUE;
                if (type==0) {
                    h=CreateFileW(W(log).c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
                    REQUIRE(h!=INVALID_HANDLE_VALUE);
                } else if (type==1) SeedInput(log,"");
                else if (type==2) SeedInput(log,text.substr(0,text.size()-1));
                else {
                    // Byte-range lock permits opening and fails the actual read.
                    h=CreateFileW(W(log).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                  nullptr,OPEN_EXISTING,0,nullptr);
                    REQUIRE(h!=INVALID_HANDLE_VALUE && LockFile(h,DWORD(text.size()-2),0,1,0));
                }
                loadNamed(slot); retryAll();
                if (g_recoveryPending) points();
                const auto dest=W(SaveFile("_points.sdpoints")), choice=W(SaveFile(project_draft::SourceSuffix));
                const bool held=g_recoveryPending && !g_recoveryNotice.empty() && !g_projectLoaded &&
                    !fs::exists(dest) && !fs::exists(choice) && bytes(old)==data &&
                    (!beside || bytes(other)==second);
                if (type==3) UnlockFile(h,DWORD(text.size()-2),0,1,0);
                if (h!=INVALID_HANDLE_VALUE) CloseHandle(h); else SeedInput(log,text);
                retryAll();
                const bool later=beside ? g_recoveryPending && bytes(old)==data && bytes(other)==second &&
                    !fs::exists(dest) && !fs::exists(choice) :
                    !g_recoveryPending && bytes(dest)==data && bytes(choice)=="points\n";
                printf("C3/C6 fault=%d beside=%d held=%d later=%d\n",type,beside,held,later);
                REQUIRE(held && later);
                return 0;
            };
            for (int i:{0,1,2}) errors+=missingChoice(i);
            for (bool first:{false,true}) for (int n:{1,2}) errors+=lostWith(first,n);
            for (int i:{0,1,2,3}) for (bool other:{false,true}) errors+=uncertain(i,other);
            auto accounts=[&](bool opposite) {
                const auto base=fixtureBoundary/(opposite ? L"alt" : L"orig");
                const auto a=base/L"Dirt Town"/L"101"/L"log";
                const auto b=base/L"Dirt Town"/L"202"/L"log";
                const auto run=L"run.same.log";
                const auto one=a/run, two=b/run;
                const auto folder=base/L"project";
                const auto item=project_draft::Path(folder,one,0);
                const auto target=folder/L"account_points.sdpoints";
                const auto source=fs::path(item).replace_extension(L".source");
                const std::string load="site 'Sample' loaded in 1 ms\n";
                const auto record=load+"save: wrote x/saves/account.save at tick 1\n";
                SeedInput(U8((opposite ? two : one).c_str()),record);
                SeedInput(U8((opposite ? one : two).c_str()),record);
                SeedInput(U8(item.c_str()),"unscoped");
                SeedInput(U8(source.c_str()),"points\n");
                for (auto root:{a,b}) {
                    auto result=project_draft::RecoverChecked(folder,root,"account",[]{return true;});
                    REQUIRE(result==project_draft::Recovery::Unreadable && !fs::exists(target) &&
                        bytes(item)=="unscoped" && bytes(source)=="points\n");
                }
                REQUIRE(fs::remove(one));
                REQUIRE(project_draft::RecoverChecked(folder,a,"account",[]{return true;})==project_draft::Recovery::Unreadable);
                REQUIRE(!fs::exists(target) && bytes(item)=="unscoped" && bytes(source)=="points\n");
                return 0;
            };
            errors+=accounts(false); errors+=accounts(true);
            auto truncated=[&] {
                const auto base=fixtureBoundary/L"short";
                const auto log=base/L"run.short.log";
                const auto pending=project_draft::Path(base,log,120);
                SeedInput(U8(log.c_str()),"short\n");
                SeedInput(U8(pending.c_str()),"short draft");
                REQUIRE(project_draft::RecoverChecked(base,base,"short",[]{return true;})==project_draft::Recovery::Unreadable);
                REQUIRE(bytes(pending)=="short draft" && !fs::exists(base/L"short_points.sdpoints"));
                return 0;
            };
            errors+=truncated();
            for (int which:{1,2,3}) errors+=missing(which);
            puts("S1-S6 claims, precedence, interrupted moves, late Solo, backoff controls completed");
            ImGui::DestroyContext();
            REQUIRE(!errors);
            return 0;
        }
        auto shelfCase=[&] {
            start(0); makeRoad();
            g_mapOpen=g_map.edit=g_map.savedRoads.open=true;
            saved_roads::Shelf seed; saved_roads::SavedRoad entry; uint64_t id=0;
            REQUIRE(saved_roads::CaptureFromProject(g_editor.project,g_design.f.front().elementId,MakeCaptureMeta("Original"),entry,why));
            REQUIRE(saved_roads::SaveToShelf(seed,entry,0,id,why));
            const auto path=saved_roads::ShelfPath(SitesDir(),g_atSite);
            const auto original=saved_roads::EncodeShelf(seed);
            SeedInput(path,original); SyncSavedRoadsShelf();
            E save{E::SaveRoad}; save.name="Separate"; MapEdit(save);
            const bool saveHeld=bytes(W(path))==original;
            E remove{E::DeleteSavedRoad}; remove.savedRoadId=id; MapEdit(remove);
            const bool deleteHeld=bytes(W(path))==original;
            REQUIRE(ProjectEdit(E{E::ClearAll}) && g_editor.project.features.empty());
            const bool clearHeld=bytes(W(path))==original;
            REQUIRE(strstr(g_hud.msg,"Save the game first"));
            printf("D1 unnamed shelf unchanged save=%d delete=%d clear=%d\n",saveHeld,deleteHeld,clearHeld);
            ResetDesign(); ResetRadii(); api.Session=mock::Solo; loadNamed("shelf"); points(); makeRoad();
            g_mapOpen=g_map.edit=g_map.savedRoads.open=true;
            SyncSavedRoadsShelf();
            const auto before=bytes(W(path));
            REQUIRE(ShelfEditable() && !before.empty());
            arm(0,W(path)); save.name="Interrupted"; MapEdit(save);
            const bool staleHeld=hit && bytes(W(path))==before && !fs::exists(temp);
            printf("D1 named revocation fired=%d unchanged=%d\n",hit,staleHeld);
            api.Session=mock::Solo; mock::observed=dtg::bound; SyncSavedRoadsShelf();
            save.name="Authorized"; MapEdit(save);
            REQUIRE(bytes(W(path))!=before);
            REQUIRE(saveHeld && deleteHeld && clearHeld && staleHeld);
            return 0;
        };
        auto retryCase=[&](int which) {
            api.Session=mock::Solo; mock::scanned=true;
            start(0); makeRoad(); REQUIRE(StoreProject(g_editor.project,why));
            const auto pending=g_projectDraft, pref=g_sourceDraft;
            const auto data=bytes(pending);
            const auto slot="retry"+std::to_string(which);
            SeedInput(g_logPath,"save: wrote x/saves/"+slot+".save at tick 4\n",false,true);
            dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
            arm(which,{}); loadNamed(slot);
            const auto destination=W(SaveFile("_points.sdpoints")), choice=W(SaveFile(project_draft::SourceSuffix));
            REQUIRE(hit && g_saveSolo && !data.empty());
            points();
            REQUIRE(!g_independent && !g_projectLoaded && !fs::exists(destination) && !fs::exists(choice));
            REQUIRE(bytes(pending)==data && bytes(pref)=="points\n");
            if (which==3) SeedInput(g_logPath,"\n",false,true);
            api.Session=mock::Solo; mock::scanned=true; mock::PublishMockRole();
            g_nextSoloCheck=g_followAt=0; FollowSave(); points();
            printf("D2 retry fault=%d loaded=%d recovered=%d\n",which,g_projectLoaded,bytes(destination)==data);
            REQUIRE(g_independent && g_projectLoaded && bytes(destination)==data && bytes(choice)=="points\n");
            REQUIRE(!fs::exists(pending) && !fs::exists(pref) && independent::Encode(g_editor.project)==data);
            return 0;
        };
        auto collision=[&](int which) {
            const auto slot="occupied"+std::to_string(which);
            std::vector<fs::path> claims;
            for (int i=0;i<(which==0 ? 2 : 1);++i) {
                api.Session=mock::Solo; mock::scanned=true; start(0); makeRoad();
                REQUIRE(StoreProject(g_editor.project,why));
                claims.push_back(g_projectDraft);
                SeedInput(g_logPath,"save: wrote x/saves/"+slot+".save at tick 9\n",false,true);
                dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
            }
            const auto target=persave::File(SitesDir(),"sample",slot,"_points.sdpoints");
            const auto choice=persave::File(SitesDir(),"sample",slot,project_draft::SourceSuffix);
            if (which==1) SeedInput(target,"existing");
            if (which==2) SeedInput(choice,"points\n");
            loadNamed(slot); points();
            REQUIRE(g_recoveryPending && !g_recoveryNotice.empty() && !g_projectLoaded && !RememberSource());
            REQUIRE(bytes(W(target))==(which==1 ? "existing" : "") && bytes(W(choice))==(which==2 ? "points\n" : ""));
            for (const auto& claim:claims) REQUIRE(fs::exists(claim) && bytes(fs::path(claim).replace_extension(L".source"))=="points\n");
            return 0;
        };
        int failures=shelfCase();
        for (int which:{0,1,2}) failures+=collision(which);
        for (int which:{3,4}) failures+=retryCase(which);
        for (int which:{1,2}) for (bool preference:{false,true}) {
            api.Session=mock::Solo; mock::scanned=true; start(0); makeRoad();
            REQUIRE(StoreProject(g_editor.project,why));
            const auto path=preference ? g_sourceDraft : g_projectDraft;
            const auto before=bytes(path);
            arm(which,path); g_independent=false;
            const bool wrote=preference ? RememberSource() : StoreProject(g_editor.project,why,std::string("stale"));
            REQUIRE(hit && !wrote && !fs::exists(temp) && !before.empty() && bytes(path)==before);
        }
        puts("PASS D1/D2 supporting control, log rename and load at both source and points commits");
        ImGui::DestroyContext();
        REQUIRE(!failures);
        return 0;
    }
    for (int fault=1;fault<=14;++fault) {
        start(fault);
        REQUIRE(!g_independent && !g_saveSolo && !RememberSource() && !StoreProject(g_editor.project,why));
        REQUIRE(g_sourceDraft.empty() && g_projectDraft.empty());
    }
    for (const auto& entry:fs::recursive_directory_iterator(fixtureBoundary))
        REQUIRE(!entry.is_regular_file() || entry.path().extension()==L".log");
    for (bool named:{false,true}) {
        ResetDesign(); ResetRadii(); api.Session=mock::Solo;
        g_logNext=GetTickCount64()+60000;
        g_logPath=root+"\\run.generation."+std::to_string(++index)+".log";
        const std::string prefix=named ? "save: loaded from x/saves/again.save\n" : "";
        SeedInput(g_logPath,prefix+"site 'Sample' loaded in 1 ms\n");
        mock::observed={g_site,g_site,index,"sample",named ? "again" : "~unsaved",!named};
        WitnessLoad(prefix.size());
        dtg::tickSite=g_site; mock::PublishMockRole(0,0);
        REQUIRE(FollowSave() && ProjectSolo());
        mapview::MapInput input;
        input.SetAccess(CurrentToolAccess(),true);
        REQUIRE(input.canSwitchSource && input.Access().EditPoints(true));
        REQUIRE(input.Access().EditGameStakes()==named && input.Access().StartTracking()==named);
        REQUIRE(!input.Access().RequestStakes() && !input.Access().LocalColours());
        const auto stale=ProjectGate();
        const auto oldOffset=g_projectLoadOffset;
        SeedInput(g_logPath,"site 'Sample' loaded in 2 ms\n",false,true);
        g_followAt=0; REQUIRE(!FollowSave());
        points();
        REQUIRE(!g_saveSolo && !g_independent && !dtg::bound.Loaded() && !stale());
        REQUIRE(!RememberSource() && !StoreProject(g_editor.project,why));
        mock::observed.generation=++index; g_followAt=0;
        WitnessLoad(prefix.size()+std::string("site 'Sample' loaded in 1 ms\n").size(),"site 'Sample' loaded in 2 ms\n");
        REQUIRE(FollowSave() && ProjectSolo() && g_projectLoadOffset!=oldOffset && !stale());
        points(); REQUIRE(g_independent && StoreProject(g_editor.project,why));
    }
    puts("PASS stale generation held until fresh named and unnamed observations, map permissions and source switching");
    start(0);
    const auto access=CurrentToolAccess();
    REQUIRE(g_saveSolo && g_independent && ProjectSolo() && !SoloSession() && !NativeSlotReady() && !SaveGate()());
    REQUIRE(!access.multiplayer && !access.EditGameStakes() && !access.StartTracking() &&
            !access.RequestStakes() && !access.LocalColours() && !dtg::WriteAreas(g_site+dtg::g_areasOff,false));
    auto& project=g_editor.project;
    project.Create(0,false).pts={{10,15,7,0,project.nextId++},{12,24,8,0,project.nextId++}};
    REQUIRE(StoreProject(project,why));
    const auto first=g_projectDraft, source=g_sourceDraft;
    const auto encoded=independent::Encode(project);
    REQUIRE(bytes(first)==encoded && bytes(source)=="points\n");
    const auto held=ProjectGate();
    const auto owner=mock::observed;
    ++mock::observed.generation;
    REQUIRE(!held() && !RememberSource() && !StoreProject(project,why));
    mock::observed=owner;
    static fs::path interrupt;
    for (bool preference:{false,true}) {
        interrupt=(preference ? source : first).wstring()+L".tmp";
        api.Session=[](int* player) {
            if (fs::exists(interrupt)) ++mock::observed.generation;
            return mock::Solo(player);
        };
        g_independent=false;
        REQUIRE(!(preference ? RememberSource() : StoreProject(project,why,std::string("stale"))));
        REQUIRE(mock::observed!=owner && !fs::exists(interrupt));
        REQUIRE(bytes(first)==encoded && bytes(source)=="points\n");
        g_independent=true; api.Session=mock::Solo; mock::observed=owner;
    }
    REQUIRE(held());
    SeedInput(g_logPath,"site 'Sample' loaded in 2 ms\n",false,true);
    REQUIRE(!held() && !RememberSource() && !StoreProject(project,why));
    mock::observed.generation=++index; g_followAt=0;
    WitnessLoad(std::string("site 'Sample' loaded in 1 ms\n").size(),"site 'Sample' loaded in 2 ms\n");
    REQUIRE(FollowSave()); points();
    REQUIRE(g_independent && g_editor.project.features.empty() && !held() && g_sourceDraft!=source);
    REQUIRE(StoreProject(project,why) && g_projectDraft!=first && bytes(first)==encoded && bytes(source)=="points\n");
    const auto second=g_projectDraft, pref=g_sourceDraft;
    const auto secondBytes=bytes(second);
    REQUIRE(!secondBytes.empty());
    SeedInput(g_logPath,"save: wrote x/saves/fresh.save at tick 3",false,true);
    REQUIRE(!RememberSource() && !StoreProject(project,why));
    SeedInput(g_logPath,"\n",false,true);
    REQUIRE(!RememberSource() && !StoreProject(project,why));
    dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
    REQUIRE(bytes(second)==secondBytes && bytes(pref)=="points\n");
    auto reload=[&] {
        g_logPath=root+"\\run.reload."+std::to_string(++index)+".log";
        SeedInput(g_logPath,"save: loaded from x/saves/fresh.save\nsite 'Sample' loaded in 1 ms\n");
        mock::observed={g_site,g_site,index,"sample","fresh"};
        WitnessLoad(std::string("save: loaded from x/saves/fresh.save\n").size());
        dtg::tickSite=g_site;
        FollowSave(); mock::PublishMockRole(); ProjectKey(0);
    };
    reload();
    const auto target=W(SaveFile("_points.sdpoints")), choice=W(SaveFile(project_draft::SourceSuffix));
    REQUIRE(g_independent && !fs::exists(second) && !fs::exists(pref));
    REQUIRE(bytes(target)==secondBytes && bytes(choice)=="points\n" && bytes(first)==encoded);
    ResetDesign(); ResetRadii(); reload();
    REQUIRE(g_independent && bytes(target)==secondBytes && bytes(choice)=="points\n" && bytes(first)==encoded);
    start(0);
    REQUIRE(g_independent && StoreProject(project,why));
    const auto occupiedDraft=g_projectDraft, occupiedChoice=g_sourceDraft;
    const auto occupiedBytes=bytes(occupiedDraft);
    SeedInput(g_logPath,"save: wrote x/saves/fresh.save at tick 4\n",false,true);
    dtg::tickSite=0; mock::observed={}; ResetDesign(); ResetRadii();
    reload();
    REQUIRE(g_independent && bytes(target)==secondBytes && bytes(choice)=="points\n");
    REQUIRE(!occupiedBytes.empty() && bytes(occupiedDraft)==occupiedBytes && bytes(occupiedChoice)=="points\n");
    for (const auto& entry:fs::recursive_directory_iterator(fixtureBoundary))
        REQUIRE(!entry.path().filename().wstring().starts_with(L"~unsaved"));
    puts("14 denied draft loads, Solo-only source and points, both commit gates, distinct loads, pending exit and named recovery passed");
    return 0;
}

static int TestOwnedIo(MLApi& api, const wchar_t* directory) {
    namespace fs=std::filesystem;
    namespace mock=staging5::fixture;
    fixtureBoundary=fs::path(directory).lexically_normal();
    REQUIRE(fixtureBoundary.is_absolute() && fixtureBoundary.filename()==L"fixture");
    REQUIRE(fixtureBoundary.parent_path()==fs::temp_directory_path().parent_path() ||
            fixtureBoundary.parent_path()==fs::temp_directory_path().parent_path().parent_path());
    REQUIRE(!fs::exists(fixtureBoundary) && fs::create_directory(fixtureBoundary));
    static const std::string root=U8(directory);
    api.Setting=[](const char*,const char* key,char* out,int n) {
        return !strcmp(key,"output folder") ? snprintf(out,n,"%s",root.c_str()) : 0;
    };
    REQUIRE(OutputRoot()==root && PreSiteQueue(root)==0);
    NativeCase activeCase(api);
    auto solo=[&] { api.Session=mock::Solo; mock::PublishMockRole(0,0); };
    auto guest=[&] { api.Session=mock::GuestTwo; mock::PublishMockRole(1,2); };
    auto host=[&] { api.Session=mock::Host; mock::PublishMockRole(1,0); };
    auto disk=[](const std::string& file) { return fs::exists(fs::path(W(file))); };
    auto bytes=[](const std::string& file) {
        std::ifstream f(fs::path(W(file)),std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());
    };
    const auto first=root+"\\saved.txt", fresh=root+"\\fresh.txt", scratch=root+"\\scratch.txt";
    SeedInput(first,"original"); SeedInput(scratch,"old");
    auto unchanged=[&] { return bytes(first)=="original" && bytes(scratch)=="old" &&
                                !disk(fresh) && !disk(fresh+".tmp") && !disk(first+".tmp"); };
    bool ran=false;
    auto refuse=[&] {
        const auto before=g_saveQ.GetStats();
        PutFile(first,"overwrite",false); RemoveFile(first);
        PutFile(fresh,"new",false); RemoveFile(fresh);
        PutFile(fresh,"first save",false,scratch);
        saveio::Job task; task.kind=saveio::Kind::Task; task.path=first;
        task.run=[&](std::string*) { ran=true; return true; };
        Submit(g_saveQ,std::move(task));
        const auto after=g_saveQ.GetStats();
        return before.pushed==after.pushed && before.coalesced==after.coalesced &&
               before.written==after.written && !ran && unchanged();
    };
    for (bool queued:{false,true}) {
        g_asyncIo=queued;
        guest(); REQUIRE(refuse());
        mock::scanned=false; mock::PublishMockRole(); REQUIRE(refuse());
        mock::scanned=true; host(); REQUIRE(g_saveQ.Flush(5000) && unchanged());
    }
    // Hold the queue in the caller, then dispatch the real jobs serially after
    // the simulated role switch. No concurrent mutation of mock observations.
    auto hold=[] {
        saveio::Job barrier; barrier.kind=saveio::Kind::Task; barrier.path="test barrier";
        barrier.run=[](std::string*) { return true; };
        return g_saveQ.Push(std::move(barrier));
    };
    solo(); REQUIRE(hold());
    PutFile(first,"valid",false);
    guest(); REQUIRE(refuse());
    solo(); saveio::Work(g_saveQ,ExecIo,1);
    REQUIRE(bytes(first)=="valid" && g_saveQ.TakeFailures().empty());
    SeedInput(first,"original");
    REQUIRE(hold());
    PutFile(fresh,"pending",false,scratch); RemoveFile(first);
    guest(); saveio::Work(g_saveQ,ExecIo,1);
    REQUIRE(g_saveQ.TakeFailures().size()==2 && unchanged());
    solo(); REQUIRE(hold());
    PutFile(first,"wrong owner",false);
    host(); saveio::Work(g_saveQ,ExecIo,1);
    REQUIRE(g_saveQ.TakeFailures().size()==1 && unchanged());
    solo(); REQUIRE(hold());
    PutFile(fresh,"old generation",false,scratch);
    mock::Load(g_site,g_site,0,0); saveio::Work(g_saveQ,ExecIo,1);
    REQUIRE(g_saveQ.TakeFailures().size()==1 && unchanged());
    PutFile(fresh,"committed",false,scratch);
    REQUIRE(g_saveQ.Flush(5000) && bytes(fresh)=="committed" && !disk(scratch));
    RemoveFile(fresh); REQUIRE(g_saveQ.Flush(5000) && !disk(fresh) && g_saveQ.TakeFailures().empty());
    puts("PASS R4 Guest/Unknown sync and queued denials, promotion, same-path pending Solo, demotion, role/generation, real Solo save/retire/delete");
    // The same host can resume a valid pending job after an observation-only
    // visit. Entering private edit mode invalidates the old captured epoch.
    for (bool edit:{false,true}) {
        host(); REQUIRE(hold());
        const auto file=root+(edit ? "\\held-edit.txt" : "\\held-view.txt");
        SeedInput(file,"old");
        const auto value=std::string("pending Host bytes");
        PutFile(file,value,false);
        guest(); guest_edit::CheckRole();
        if (edit) {
            REQUIRE(guest_edit::LocalColour());
            g_names[2]="Visitor";
        }
        host(); guest_edit::CheckRole();
        REQUIRE(!guest_edit::PrivateValues() && g_names[2]!="Visitor");
        saveio::Work(g_saveQ,ExecIo,1);
        const auto failures=g_saveQ.TakeFailures();
        REQUIRE(failures.size()==size_t(edit));
        if (edit) {
            REQUIRE(failures.front().path==file && !failures.front().error.empty() && bytes(file)=="old");
            PutFile(file,value,false);
            REQUIRE(g_saveQ.Flush(5000) && g_saveQ.TakeFailures().empty());
        }
        REQUIRE(bytes(file)==value);
    }
    puts("PASS held Host work through Guest view and edit, reported refusal and fresh resubmission");
    host(); REQUIRE(hold());
    const auto during=root+"\\held-guest.txt";
    SeedInput(during,"prior");
    PutFile(during,"host change",false); guest(); guest_edit::CheckRole();
    const auto previousFailed=g_saveQ.GetStats().failed;
    int attempts=0;
    saveio::Work(g_saveQ,[&](const saveio::Job& job,std::string* err) {
        if (job.path==during) ++attempts;
        return ExecIo(job,err);
    });
    REQUIRE(attempts==3 && bytes(during)=="prior" && g_saveQ.GetStats().failed==previousFailed+1);
    g_hud.msg[0]=0; ReportIoFailures();
    REQUIRE(strstr(g_hud.msg,"Could not save") && strstr(g_hud.msg,"held-guest.txt"));
    host(); guest_edit::CheckRole();
    REQUIRE(bytes(during)=="prior");
    PutFile(during,"host change",false);
    REQUIRE(g_saveQ.Flush(5000) && bytes(during)=="host change" && g_saveQ.TakeFailures().empty());
    puts("PASS held Host work refused during visit, notice, no automatic retry, fresh save");
    for (bool adopt:{false,true}) {
        host(); REQUIRE(hold());
        const auto file=root+(adopt ? "\\retry-edit.txt" : "\\retry-view.txt");
        SeedInput(file,"old"); PutFile(file,"host retry",false);
        guest(); guest_edit::CheckRole();
        if (adopt) { REQUIRE(guest_edit::LocalColour()); g_names[2]="Visitor"; }
        int calls=0; bool denied=false;
        saveio::Work(g_saveQ,[&](const saveio::Job& job,std::string* err) {
            if (job.path==file && ++calls==2) { host(); guest_edit::CheckRole(); }
            const bool ok=ExecIo(job,err);
            if (job.path==file && calls==1) denied=!ok && bytes(file)=="old";
            return ok;
        });
        REQUIRE(denied && calls==(adopt ? 3 : 2) && g_saveQ.TakeFailures().size()==size_t(adopt));
        REQUIRE(bytes(file)==(adopt ? "old" : "host retry"));
    }
    puts("PASS default three attempts, observation-only return and revoked private adoption");
    // Revoke the actual published role only once the outer Task has passed.
    g_asyncIo=false; SeedInput(scratch,"old");
    bool revoked=false;
    mock::beforeWorkerRole=[&] {
        if (disk(fresh+".tmp")) { revoked=true; mock::published=staging5::Role::Guest; }
    };
    PutFile(fresh,"interrupted",false,scratch);
    mock::beforeWorkerRole={}; solo();
    REQUIRE(revoked && !disk(fresh) && !disk(fresh+".tmp") && bytes(scratch)=="old");
    revoked=false;
    mock::beforeWorkerRole=[&] {
        if (disk(fresh)) { revoked=true; mock::published=staging5::Role::Guest; }
    };
    PutFile(fresh,"committed",false,scratch);
    mock::beforeWorkerRole={}; solo();
    REQUIRE(revoked && bytes(fresh)=="committed" && bytes(scratch)=="old");
    host(); RemoveFile(fresh); REQUIRE(!disk(fresh)); solo(); g_asyncIo=true;
    puts("PASS real nested first-save rename and scratch gates, Host delete");

    g_logPath=root+"\\io.log"; g_logNext=GetTickCount64()+60000;
    const auto recipe=root+"\\sites\\ridge\\ridge.toml";
    SeedInput(recipe,"test recipe");
    SeedInput(g_logPath,"3 row(s) from "+recipe+"'s recipe\nsite 'ridge' loaded in 1 ms\n");
    REQUIRE(ReadSite().sourceAbs==recipe && SiteKey(ReadSite())=="ridge");
    REQUIRE(FileHashRaw(recipe,4).empty() && !FileHashRaw(recipe,11).empty());
    REQUIRE(fs::create_directories(fs::path(W(SitesDir()))));
    const auto file=EgFile();
    eg::Grid grid{0,0,1,2,2,{1,2,3,4}};
    REQUIRE(eg::Save(grid,file));
    const auto original=bytes(file);
    // A denied read is not proof that this site has never been surveyed.
    SeedInput(file+".bak","existing backup");
    SeedInput(root+"\\prior.dteg",original);
    SeedInput(root+"\\prior.bak",bytes(file+".bak"));
    const auto groundBefore=dtg::g_ground;
    dtg::g_ground=[](uintptr_t,float,float) { return 41.0f; };
    auto finish=[&] {
        for (unsigned i=0;i<1000 && g_egOn;++i) StepEg(g_site);
        return !g_egOn && g_bigQ.Flush(5000);
    };
    mock::scanned=false; mock::PublishMockRole();
    LoadEg(); REQUIRE(!g_egLoading && g_eg.Result().Empty());
    mock::scanned=true; solo();
    StartEg(g_site,true,0,0);
    const bool startedUnread=g_egOn;
    REQUIRE(finish());
    printf("denied then Solo started=%d original=%d backup=%d\n",int(startedUnread),
           int(bytes(file)==original),int(bytes(file+".bak")=="existing backup"));
    REQUIRE(!startedUnread && bytes(file)==original && bytes(file+".bak")=="existing backup");
    auto retry=[&] {
        g_egRetryAt=0; EgLoadPoll();
        if (!g_bigQ.Flush(5000)) return false;
        EgLoadPoll();
        return !g_egLoading && g_egReceipt && g_eg.Result().y==grid.y;
    };
    auto safe=[&] {
        StartEg(g_site,true,0,0);
        return !g_egOn && bytes(file)==original && bytes(file+".bak")=="existing backup";
    };
    guest(); REQUIRE(retry() && !disk(EgIdFile()));
    // Hold work in FIFO, then drop publication only at worker execution.
    saveio::Job barrier; barrier.kind=saveio::Kind::Task; barrier.path="hold";
    barrier.run=[](std::string*) { return true; };
    REQUIRE(g_bigQ.Push(std::move(barrier)));
    LoadEg(); EgLoadPoll();
    REQUIRE(g_egLoading && g_egRead && g_egRead->until==UINT64_MAX);
    mock::published=staging5::Role::Unknown;
    saveio::Work(g_bigQ,ExecIo,1); guest(); EgLoadPoll();
    REQUIRE(!g_egLoading && !g_egReceipt && g_egRetry);
    solo(); REQUIRE(safe());
    guest(); REQUIRE(retry());
    LoadEg(); REQUIRE(g_bigQ.Flush(5000)); g_egRead->until=0; EgLoadPoll();
    solo(); REQUIRE(safe()); guest(); REQUIRE(retry());
    LoadEg(); REQUIRE(g_bigQ.Flush(5000)); mock::Load(g_site,g_site,1,2); EgLoadPoll();
    solo(); REQUIRE(safe()); guest(); REQUIRE(retry());
    HANDLE writer=CreateFileW(W(recipe).c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    REQUIRE(writer!=INVALID_HANDLE_VALUE);
    LoadEg(); REQUIRE(g_bigQ.Flush(5000)); EgLoadPoll();
    REQUIRE(!g_egReceipt && g_egRetry && !g_egStale);
    CloseHandle(writer); REQUIRE(retry());
    const auto sourceLog=g_logPath;
    g_logPath=root+"\\unsupported.log";
    SeedInput(g_logPath,"3 row(s) from "+root+"\\remote\\ridge\\ridge.toml's recipe\nsite 'ridge' loaded in 1 ms\n");
    solo(); LoadEg();
    REQUIRE(!g_egLoading && !g_egReceipt && safe() && strstr(g_hud.msg,"unsupported recipe"));
    g_logPath=sourceLog; guest(); REQUIRE(retry());
    puts("PASS F1 held FIFO, worker refusal, expired and dropped reads, blocked capture, automatic retry, locked recipe and unsupported remote");
    dtg::g_ground=groundBefore;
    guest(); LoadEg();
    REQUIRE(g_egLoading && g_bigQ.Flush(5000)); EgLoadPoll();
    REQUIRE(!g_egLoading && g_eg.Result().y==grid.y && !disk(EgIdFile()));
    EgSaveAsync(grid); REQUIRE(g_bigQ.Flush(5000) && !disk(EgIdFile()) && bytes(file)==original);
    mock::scanned=false; mock::PublishMockRole();
    const auto before=g_bigQ.GetStats(); LoadEg();
    REQUIRE(!g_egLoading && !g_egRead && g_eg.Result().Empty() && before.pushed==g_bigQ.GetStats().pushed);
    mock::scanned=true; guest();
    g_egFile=first; EgLoadAsync(); REQUIRE(!g_egLoading && !g_egRead && bytes(first)=="original");
    for (int mode=0;mode<5;mode++) {
        guest(); LoadEg(); REQUIRE(g_egLoading && g_bigQ.Flush(5000));
        const auto rev=g_egRev;
        if (mode==0) mock::Load(g_site,g_site,1,2);
        if (mode==1) host();
        if (mode==2) g_egRead->until=0;
        if (mode==3) g_egLoaded=false;
        if (mode==4) SeedInput(g_logPath,"site 'ridge' loaded in 2 ms\n",false,true);
        EgLoadPoll();
        REQUIRE(!g_egLoading && !g_egRead && g_egRev==rev && g_eg.Result().Empty() && !disk(EgIdFile()));
    }
    g_logPath=root+"\\io2.log";
    SeedInput(g_logPath,"3 row(s) from "+recipe+"'s recipe\nsite 'ridge' loaded in 2 ms\n");
    LoadEg(); auto old=g_egRead; LoadEg();
    REQUIRE(old && old!=g_egRead && g_bigQ.Flush(5000)); old->grid.y.clear(); EgLoadPoll();
    REQUIRE(!g_egLoading && g_eg.Result().y==grid.y && !disk(EgIdFile()));
    SeedInput(EgIdFile(),std::string(4100,'x'));
    LoadEg(); REQUIRE(g_bigQ.Flush(5000)); EgLoadPoll();
    REQUIRE(!g_egLoading && g_egStale && g_eg.Result().Empty() && bytes(EgIdFile()).size()==4100);
    SeedInput(EgIdFile(),"source ridge/ridge.toml\nhash \nmap \n");
    const auto incomplete=bytes(EgIdFile());
    g_asyncIo=false; LoadEg();
    REQUIRE(!g_egLoading && g_eg.Result().y==grid.y && bytes(EgIdFile())==incomplete);
    SeedInput(file,"corrupt"); LoadEg();
    REQUIRE(!g_egLoading && g_egStale && g_eg.Result().Empty() && bytes(file)=="corrupt");
    SeedInput(file,original);
    solo(); LoadEg();
    EgId id; REQUIRE(EgIdRead(&id) && id.hash==FileHashRaw(recipe) && g_eg.Result().y==grid.y);
    puts("PASS ground Guest read without repair, Unknown, wrong path, matched new generation, role, timeout, unload, log, replacement, bounded reads, corrupt grid, Solo repair");

    grid.y[0]=99;
    std::string error;
    auto failAtRename=[&] { return !disk(file+".tmp"); };
    REQUIRE(!eg::Save(grid,file,&error,failAtRename) && error=="snapshot owner changed");
    REQUIRE(bytes(file)==original && !disk(file+".tmp"));
    const auto metadata=bytes(EgIdFile());
    saveio::Job meta; meta.path=EgIdFile(); meta.data="wrong";
    meta.current=[&] { return !disk(meta.path+".tmp"); };
    REQUIRE(!ExecIo(meta,&error) && bytes(meta.path)==metadata && !disk(meta.path+".tmp"));
    g_asyncIo=true; EgSaveAsync(grid);
    REQUIRE(g_bigQ.Flush(5000) && g_bigQ.TakeFailures().empty() && g_egSaved && g_egSaved->done);
    const auto date=g_egDate; mock::Load(g_site,g_site,0,0); EgSavePoll();
    REQUIRE(!g_egSaved && g_egDate==date);
    eg::Grid result;
    REQUIRE(eg::Load(file,result) && result.y==grid.y && EgIdRead(&id) && id.hash==FileHashRaw(recipe));
    puts("PASS cancelled grid and metadata renames keep originals, current Solo pair, stale completion discarded");
    g_asyncIo=false; host(); LoadEg();
    REQUIRE(g_egReceipt && g_eg.Result().y==grid.y);
    const auto kept=bytes(file), keptId=bytes(EgIdFile());
    auto denyBackup=CreateFileW(W(file+".bak").c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
    REQUIRE(denyBackup!=INVALID_HANDLE_VALUE);
    dtg::g_ground=[](uintptr_t,float,float) { return 31.0f; };
    StartEg(g_site,true,0,0,true);
    REQUIRE(g_egOn && finish()); CloseHandle(denyBackup);
    REQUIRE(g_egSaved && bytes(file)==kept && bytes(file+".bak")=="existing backup" && !disk(file+".pending"));
    const auto sameCapture=g_eg.Result().y;
    g_egRetryAt=0; EgSavePoll(); EgSavePoll();
    REQUIRE(g_egReceipt && g_eg.Result().y==sameCapture);
    dtg::g_ground=groundBefore;
    REQUIRE(bytes(file)!=kept && bytes(file+".bak")==kept && !disk(file+".pending") && !g_egSaved);
    LoadEg(); REQUIRE(g_egReceipt && g_eg.Result().Valid());
    puts("PASS Host load and retake, failed backup protected both files, successful backup verified");
    // Distinct sites keep incomplete recovery evidence for both interruptions.
    for (int cut=0;cut<3;cut++) {
        const std::string slug=cut==2 ? "complete" : cut ? "between" : "rename";
        g_logPath=root+"\\"+slug+".log";
        SeedInput(g_logPath,"site '"+slug+"' loaded in 1 ms\n");
        g_egFile=EgFile(); const auto pair=g_egFile;
        SeedInput(pair,original);
        SeedInput(EgIdFile(),"# test\nsource \nhash \nmap \n");
        LoadEg(); REQUIRE(g_egReceipt);
        const auto beforeId=bytes(EgIdFile());
        revoked=false;
        mock::beforeWorkerRole=[&] {
            if (disk(pair+".pending") && (cut==2 ? bytes(EgIdFile())!=beforeId :
                cut==1 ? bytes(pair)!=original : disk(pair+".tmp"))) {
                revoked=true; mock::published=staging5::Role::Guest;
            }
        };
        EgSaveAsync(grid);
        mock::beforeWorkerRole={}; host();
        REQUIRE(revoked && !g_egSaved && !disk(pair+".tmp"));
        REQUIRE((bytes(pair)==original)==(cut==0) && (bytes(EgIdFile())==beforeId)==(cut!=2) && disk(pair+".pending"));
        const auto record=bytes(pair+".pending"), data=bytes(pair), side=bytes(EgIdFile());
        // New generation at the same addresses. Guests cannot finalize.
        guest(); mock::Load(g_site,g_site,1,2); LoadEg();
        REQUIRE(!g_egReceipt && bytes(pair+".pending")==record && bytes(pair)==data && bytes(EgIdFile())==side);
        host(); mock::Load(g_site,g_site,1,0); LoadEg();
        REQUIRE(bytes(pair)==data && bytes(EgIdFile())==side && !g_egLoading);
        if (cut==1) {
            REQUIRE(!g_egReceipt && g_eg.Result().Empty() && !g_egRetry && bytes(EgIdFile())==beforeId);
            REQUIRE(bytes(pair+".pending")==record && strstr(g_hud.msg,"incomplete snapshot pair"));
        } else {
            REQUIRE(g_egReceipt && !disk(pair+".pending") && g_eg.Result().y.front()==(cut ? 99 : 1));
        }
    }
    puts("PASS F6 real save gate revoked at grid rename and between grid and metadata, no incomplete pair published");
    // DT-0495: restart with the previous grid intact after the failed rename.
    g_logPath=root+"\\rename.log";
    LoadEg();
    bool intact=g_egReceipt && g_eg.Result().y==std::vector<float>({1,2,3,4}) && !disk(g_egFile+".pending");
    printf("N2 intact old pair recovered=%d pending=%d\n",int(intact),int(disk(g_egFile+".pending")));
    const auto firstRecipe=root+"\\sites\\first\\first.toml";
    SeedInput(firstRecipe,"fixed");
    g_logPath=root+"\\first.log";
    SeedInput(g_logPath,"3 row(s) from "+firstRecipe+"'s recipe\nsite 'first' loaded in 1 ms\n");
    solo(); LoadEg(); REQUIRE(g_egReceipt && g_egReceipt->missing);
    static int samples=0; static float terrain=12;
    dtg::g_ground=[](uintptr_t,float,float) { ++samples; return terrain; };
    StartEg(g_site,true,0,0); REQUIRE(g_egOn);
    HANDLE block=CreateFileW(W(firstRecipe).c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    REQUIRE(block!=INVALID_HANDLE_VALUE && finish());
    const auto captured=g_eg.Result().y;
    const int used=samples;
    REQUIRE(!captured.empty() && used>0 && !disk(g_egFile));
    REQUIRE(eg::Save(g_eg.Result(),root+"\\first-captured.dteg"));
    terrain=91;
    g_egRetryAt=0; EgLoadPoll(); EgSavePoll();
    CloseHandle(block);
    const bool retained=g_eg.Result().y==captured && g_egAuto;
    printf("N1 original=%g terrain now=%g cells after poll=%zu\n",captured.front(),terrain,g_eg.Result().y.size());
    printf("N1 retained=%d samples=%d auto suppressed=%d\n",int(retained),samples,int(g_egAuto));
    REQUIRE(retained && intact && samples==used);
    int commits=0;
    auto retrySave=[&] {
        bool replaced=false;
        const auto before=bytes(g_egFile);
        mock::beforeWorkerRole=[&] {
            if (!replaced && disk(g_egFile+".pending") && bytes(g_egFile)!=before) { ++commits; replaced=true; }
        };
        EgSavePoll(); g_egRetryAt=0; EgSavePoll(); EgSavePoll();
        mock::beforeWorkerRole={};
        return !g_egSaved && g_egReceipt;
    };
    REQUIRE(retrySave() && samples==used && bytes(g_egFile)==bytes(root+"\\first-captured.dteg"));
    REQUIRE(!disk(g_egFile+".pending") && g_eg.Result().y==captured);
    REQUIRE(commits==1);
    const auto firstCommit=bytes(g_egFile);
    const auto firstId=bytes(EgIdFile());
    auto lockFile=[](const std::string& path) {
        return CreateFileW(W(path).c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
    };
    auto sideLock=lockFile(EgIdFile()); REQUIRE(sideLock!=INVALID_HANDLE_VALUE);
    LoadEg(); REQUIRE(!g_egReceipt && g_egRetry && !g_egStale);
    CloseHandle(sideLock); g_egRetryAt=0; EgLoadPoll();
    REQUIRE(g_egReceipt && bytes(EgIdFile())==firstId && g_eg.Result().y==captured);
    // Extend into new cells with a transient failure at marker creation.
    terrain=24; StartEg(g_site,true,125,0); REQUIRE(g_egOn);
    const auto marker=g_egFile+".pending";
    SeedInput(marker,"unknown marker");
    REQUIRE(finish() && g_egSaved && bytes(marker)=="unknown marker" && bytes(g_egFile)==firstCommit);
    const auto partial=g_eg.Result().y; const auto sampleCount=samples;
    const auto partialFile=root+"\\expected-partial.dteg";
    REQUIRE(eg::Save(g_eg.Result(),partialFile));
    auto sameHeights=[](const auto& a,const auto& b) {
        return std::equal(a.begin(),a.end(),b.begin(),b.end(),[](float x,float y) {
            return x==y || (std::isnan(x) && std::isnan(y));
        });
    };
    REQUIRE(sampleCount>used && std::count(partial.begin(),partial.end(),12.f)==used);
    REQUIRE(std::count(partial.begin(),partial.end(),24.f)==sampleCount-used);
    terrain=92;
    REQUIRE(DeleteFileW(W(marker).c_str())); // release this fixture's fault only
    REQUIRE(retrySave() && samples==sampleCount);
    REQUIRE(commits==2);
    printf("N1 first samples=%d total after extension=%d commits=%d\n",used,sampleCount,commits);
    eg::Grid extended;
    REQUIRE(eg::Load(g_egFile,extended) && sameHeights(extended.y,partial) && bytes(g_egFile)==bytes(partialFile) && !disk(marker));
    // Persistent fault: no auto-survey or unbounded loop after three attempts.
    StartEg(g_site,true,235,0); REQUIRE(g_egOn);
    block=lockFile(firstRecipe); REQUIRE(block!=INVALID_HANDLE_VALUE && finish());
    const auto savedSamples=samples;
    for (int i=0;i<9;i++) { g_egRetryAt=0; EgLoadPoll(); EgSavePoll(); }
    CloseHandle(block);
    REQUIRE(g_egSaved && g_egSaved->attempts==3 && g_egAuto && samples==savedSamples);
    const auto retainedGrid=g_eg.Result().y;
    LoadEg(); StartEg(g_site,true,0,0);
    REQUIRE(!g_egOn && sameHeights(g_eg.Result().y,retainedGrid) && samples==savedSamples);
    mock::Load(g_site,g_site,0,0); EgSavePoll();
    REQUIRE(!g_egSaved && eg::Load(g_egFile,extended) && sameHeights(extended.y,partial) && bytes(g_egFile)==bytes(partialFile));
    SeedInput(marker,"unidentified");
    LoadEg(); REQUIRE(!g_egReceipt && bytes(marker)=="unidentified" && strstr(g_hud.msg,"incomplete snapshot pair"));
    puts("PASS N1 first/extension original heights, no resample, bounded retry, owner change, locked metadata");
    puts("PASS N2 guest refusal, intact old, complete new, mixed and unidentified pairs");
    dtg::g_ground=groundBefore;

    ImGui::CreateContext(); ImGui::GetIO().IniFilename=nullptr;
    LoadMapWindow(); guest();
    g_map.win={21,32,800,600};
    const auto layout=MapWindowFile();
    ImGui::GetIO().MouseDown[0]=true; SaveMapWindow();
    REQUIRE(!disk(layout));
    ImGui::GetIO().MouseDown[0]=false;
    HANDLE lock=CreateFileW(W(layout).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    REQUIRE(lock!=INVALID_HANDLE_VALUE);
    SaveMapWindow(); CloseHandle(lock);
    REQUIRE(g_mapWinSaved!=MapWindowNow() && bytes(layout).empty() && !disk(layout+".tmp"));
    SeedInput(layout+".tmp","orphan");
    g_mapWinCheck=0; SaveMapWindow();
    REQUIRE(bytes(layout+".tmp")=="orphan");
    REQUIRE(g_mapWinSaved==MapWindowNow() && bytes(layout)==map_window::Serialize(MapWindowNow()));
    mock::scanned=false; mock::PublishMockRole();
    g_map.legendFolded=true; g_mapWinCheck=0; SaveMapWindow();
    REQUIRE(g_mapWinSaved.legendFolded && bytes(layout)==map_window::Serialize(MapWindowNow()));
    REQUIRE(!g_saveQ.Busy() && !g_bigQ.Busy() && bytes(first)=="original");
    ImGui::DestroyContext();
    puts("PASS global map preference drag, locked commit, dirty retry, Guest and Unknown fixed output");
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    REQUIRE(argc == 2 || (argc==3 && (!wcscmp(argv[1],L"--access-only") || !wcscmp(argv[1],L"--after-only") || !wcscmp(argv[1],L"--rules-only") || !wcscmp(argv[1],L"--guidance-only") || !wcscmp(argv[1],L"--return-only") || !wcscmp(argv[1],L"--marker-only") || !wcscmp(argv[1],L"--reopen-only") || !wcscmp(argv[1],L"--hold-only") || !wcscmp(argv[1],L"--carry-only") || !wcscmp(argv[1],L"--origin-only") || !wcscmp(argv[1],L"--proof-only") || !wcscmp(argv[1],L"--claims-only") || !wcscmp(argv[1],L"--shelf-only") || !wcscmp(argv[1],L"--crew-only") || !wcscmp(argv[1],L"--local-only") || !wcscmp(argv[1],L"--io-only") || !wcscmp(argv[1],L"--draft-only"))));
    fixture::Profile publicInput;
#ifdef SURVEY_CREW_LAB
    REQUIRE(TestCrewLabUi() == 0);
#endif
    MLApi api{};
    api.Log = IgnoreLog;
    api.FreeMouse = [](const char*, int) {}; // source changes reset radial capture on an open map
    api.Toast = [](const char*) {};
    api.Setting = api.KeyName = [](const char*, const char*, char*, int) { return 0; };
    ml = &api;
    if (argc==3 && !wcscmp(argv[1],L"--access-only")) return TestDraft(api,argv[2],13);
    if (argc==3 && !wcscmp(argv[1],L"--after-only")) return TestDraft(api,argv[2],14);
    if (argc==3 && !wcscmp(argv[1],L"--rules-only")) return TestDraft(api,argv[2],12);
    if (argc==3 && !wcscmp(argv[1],L"--guidance-only")) return TestDraft(api,argv[2],10);
    if (argc==3 && !wcscmp(argv[1],L"--return-only")) return TestDraft(api,argv[2],11);
    if (argc==3 && !wcscmp(argv[1],L"--marker-only")) return TestDraft(api,argv[2],8);
    if (argc==3 && !wcscmp(argv[1],L"--reopen-only")) return TestDraft(api,argv[2],9);
    if (argc==3 && !wcscmp(argv[1],L"--hold-only")) return TestDraft(api,argv[2],7);
    if (argc==3 && !wcscmp(argv[1],L"--carry-only")) return TestDraft(api,argv[2],6);
    if (argc==3 && !wcscmp(argv[1],L"--origin-only")) return TestDraft(api,argv[2],5);
    if (argc==3 && !wcscmp(argv[1],L"--proof-only")) return TestDraft(api,argv[2],4);
    if (argc==3 && !wcscmp(argv[1],L"--claims-only")) return TestDraft(api,argv[2],3);
    if (argc==3 && !wcscmp(argv[1],L"--shelf-only")) return TestDraft(api,argv[2],1);
    if (argc==3 && !wcscmp(argv[1],L"--crew-only")) return TestDraft(api,argv[2],2);
    if (argc==3 && !wcscmp(argv[1],L"--local-only")) return TestLocal(api,argv[2]);
    if (argc==3 && !wcscmp(argv[1],L"--draft-only")) return TestDraft(api,argv[2]);
    if (argc==3) return TestOwnedIo(api,argv[2]);
    if (!wcscmp(argv[1],L"--guest-only")) {
        fixtureBoundary=std::filesystem::temp_directory_path()/"guest-private";
        REQUIRE(std::filesystem::create_directory(fixtureBoundary));
        return TestGuestBakeNative(api);
    }
    {
        const double previousLimit=g_padMaxEdge;
        g_padMaxEdge=3;
        mapview::MapEvent preview{mapview::MapEvent::PreviewGameBake};
        const std::vector<bake::Pt> points={{0,0,1,0},{0,6,1,0},{1,1,1,1},{2,0,1,2}};
        bake::Tin tin; tin.tri={{0,1,2},{0,2,3}};
        SetBakeCoverage(preview,points,tin,true);
        REQUIRE(preview.extraCoverage.size()==2 && preview.extraCoverage.back());
        REQUIRE(preview.warning.find("Orange")!=std::string::npos);
        REQUIRE(preview.warning.find("1 of 2 triangles")!=std::string::npos);
        g_padMaxEdge=0;
        mapview::MapEvent full{mapview::MapEvent::PreviewGameBake};
        SetBakeCoverage(full,points,tin,true);
        REQUIRE(full.warning.find("Pad max edge")==std::string::npos && !SameBake(full,preview));
        g_padMaxEdge=previousLimit;
    }
    // The key card, map, notifications and guide share the host's current binding.
    REQUIRE(CurrentKey("show map").empty() && KeyOr("undo edit", "Undo") == "Undo");
    api.KeyName = [](const char*, const char* name, char* out, int n) {
        return snprintf(out, n, "%s", !strcmp(name, "show in world") ? "Alt+O" : "none");
    };
    REQUIRE(KeyCardBinding("show in world", nullptr, true) == "Alt+Shift+O");
    REQUIRE(KeyCardBinding("show map", nullptr, false) == "none");
    REQUIRE(KeyOr("loop road", "Loop road") == "Loop road");
    REQUIRE(testguide::Action(testguide::kSteps[5], CurrentKey).find("Alt+O") != std::string::npos);
    api.KeyName = api.Setting;
    {
        static std::map<std::string,std::string> values{
            {"show map","Ctrl+M"}, {"next stake","Numpad9"}, {"show in world","Ctrl+O or Alt+K"}};
        const auto previous = api;
        api.Setting = [](const char*, const char* name, char* out, int n) {
            return snprintf(out,n,"%s",values[name].c_str());
        };
        api.KeyName = [](const char*, const char* name, char* out, int n) {
            const auto key = keybind::Alternatives(values[name]).front();
            return snprintf(out,n,"%s",key.key.empty() ? "" : key.Text().c_str());
        };
        // The game host still consumes the edge while the map owns the shortcut.
        static int pollsDuringCapture;
        api.KeyPressed = [](const char*, const char*) { ++pollsDuringCapture; return 1; };
        g_mapOpen = true;
        g_map.keyEditor.input = keybind::Editor::Listening;
        REQUIRE(!ShortcutPressed("show map") && !ShortcutPressed("delete stake") && pollsDuringCapture == 2);
        g_map.keyEditor.input = keybind::Editor::Releasing;
        REQUIRE(!ShortcutPressed("follow curves") && pollsDuringCapture == 3);
        g_map.keyEditor = {};
        g_mapOpen = false;
        REQUIRE(ShortcutPressed("show map"));
        REQUIRE(!SaveBinding("show map","Alt+M").empty()); // no setter
        mapview::MapEvent preset{mapview::MapEvent::Setting};
        preset.name = "radial mouse"; preset.value = "off";
        values["radial mouse"] = "right mouse";
        MapEdit(preset);
        REQUIRE(RadialPreset()==RadialMouse::Right && strstr(g_hud.msg,"Could not save"));
        api.SetSetting = [](const char*, const char* name, const char* value) {
            values[name] = value;
            return 1;
        };
        REQUIRE(!SaveBinding("output folder","A").empty());
        for (const auto& choice : mapview::kRadialChoices) {
            g_independent = choice.preset == RadialMouse::Five;
            preset.value = choice.value;
            MapEdit(preset);
            REQUIRE(RadialPreset() == choice.preset && CurrentKey("show map") == "Ctrl+M");
        }
        preset.value = "off\nshow map = A";
        MapEdit(preset);
        REQUIRE(RadialPreset()==RadialMouse::Off && values["radial mouse"]=="off");
        const auto originalMouse = g_fpMouse;
        g_fpMouse = RadialPreset();
        REQUIRE(!RadialHeld());
        g_fpMouse = originalMouse;
        REQUIRE(!SaveBinding("show map","none").empty());
        REQUIRE(!SaveBinding("show map","Ctrl+D").empty());
        REQUIRE(!SaveBinding("show map","Alt+K").empty());
        REQUIRE(!SaveBinding("show map","Ctrl+Shift+O").empty());
        REQUIRE(!SaveBinding("show map","Numpad9").empty());
        REQUIRE(!SaveBinding("show map","Alt+M\nshow hud = B").empty());
        REQUIRE(CurrentKey("show map") == "Ctrl+M");
        REQUIRE(!ShortcutPressed("next stake",true,false));
        REQUIRE(SaveBinding("next stake","Ctrl+Alt+Q").empty());
        REQUIRE(ShortcutPressed("next stake",true,false));
        REQUIRE(SaveBinding("grade road","NumpadSlash").empty() && CurrentKey("grade road") == "Num/");
        REQUIRE(SaveBinding("grade road","none").empty() && CurrentKey("grade road").empty());
        mapview::MapEvent change{mapview::MapEvent::Rebind};
        change.name = "show map"; change.value = "Alt+Shift+M";
        g_independent = true;
        MapEdit(change);
        REQUIRE(g_map.keyEditor.error.empty() && CurrentKey("show map") == "Alt+Shift+M");
        REQUIRE(ShortcutPressed("show map",false,true));
        g_independent = false;
        change.value = "Ctrl+O";
        MapEdit(change);
        REQUIRE(!g_map.keyEditor.error.empty() && CurrentKey("show map") == "Alt+Shift+M");
        g_map.keyEditor = {};
        values = {{"show hud","Ctrl+U"}, {"show keys","Ctrl+K"}, {"show in world","Ctrl+O"},
                  {"world detail","Ctrl+I"}, {"area survey","Ctrl+L"}, {"import design","Ctrl+J"}};
        const auto root = U8(argv[1]);
        MoveExcavatorKeys(root);
        REQUIRE(values["show hud"]=="Ctrl+Home" && values["show keys"]=="Ctrl+End");
        REQUIRE(values["world detail"]=="Ctrl+F2" && values["show in world"]=="Ctrl+F3");
        REQUIRE(values["area survey"]=="Ctrl+F4" && values["import design"]=="Ctrl+Insert");
        values["cycle slip"]="Ctrl+Shift+End";
        MoveSlipKey(root); // already migrated excavator controls
        REQUIRE(values["cycle slip"]=="Ctrl+Shift+Home" && values["show hud"]=="Ctrl+Home");
        REQUIRE(SaveBinding("cycle slip","Ctrl+Shift+End").empty());
        MoveSlipKey(root);
        REQUIRE(values["cycle slip"]=="Ctrl+Shift+End"); // deliberately restored
        values["cycle slip"]="Alt+H";
        MoveSlipKey(root+"\\custom");
        REQUIRE(values["cycle slip"]=="Alt+H");
        values["show hud"]="Ctrl+U";
        MoveExcavatorKeys(root);
        REQUIRE(values["show hud"]=="Ctrl+U"); // intentionally restored after upgrade
        values = {{"show hud","Ctrl+U"}, {"show keys","none"}, {"show in world","Ctrl+O or Alt+K"},
                  {"show map","Ctrl+Shift+Home"}, {"world detail","Alt+A"}, {"area survey","ctrl + l"}};
        MoveExcavatorKeys(root+"\\custom");
        values["cycle slip"]="Ctrl+Shift+End";
        MoveSlipKey(root+"\\conflict");
        REQUIRE(values["cycle slip"]=="Ctrl+Shift+End");
        REQUIRE(values["show hud"]=="Ctrl+U" && values["show map"]=="Ctrl+Shift+Home");
        REQUIRE(values["show keys"]=="none" && values["world detail"]=="Alt+A");
        REQUIRE(values["show in world"]=="Ctrl+O or Alt+K" && values["area survey"]=="Ctrl+F4");
        values = {{"add point here","alt + p"}, {"cycle limiter","Alt+Y"}, {"toggle limiter","Alt+T"}};
        MovePointAndLimiterKeys(root);
        REQUIRE(values["add point here"]=="Alt+Insert" && CurrentKey("add point here")=="Alt+Ins");
        REQUIRE(values["cycle limiter"]=="Alt+F5" && values["toggle limiter"]=="Alt+T");
        values["cycle limiter"]="Alt+Y";
        MovePointAndLimiterKeys(root);
        REQUIRE(values["cycle limiter"]=="Alt+Y"); // intentional rebind after migration
        values = {{"add point here","Alt+P or F11"}, {"cycle limiter","none"}};
        MovePointAndLimiterKeys(root+"\\custom");
        REQUIRE(values["add point here"]=="Alt+P or F11" && values["cycle limiter"]=="none");
        values = {{"add point here","Alt+P"}, {"cycle limiter","Alt+Y"},
                  {"show map","Alt+Insert"}, {"show keys","Alt+Shift+F5"}};
        MovePointAndLimiterKeys(root+"\\conflict");
        REQUIRE(values["show map"]=="Alt+Insert" && values["show keys"]=="Alt+Shift+F5");
        REQUIRE(values["add point here"]=="none" && values["cycle limiter"]=="none");
        const auto beta = root+"\\beta";
        MoveDefaultKeys(beta, "point_limiter_keys_moved.txt", {});
        values = {{"zero stake road","ctrl + f7"}, {"cycle limiter","Alt+F7"}};
        MovePointAndLimiterKeys(beta);
        REQUIRE(values["zero stake road"]=="Ctrl+F1" && values["cycle limiter"]=="Alt+F5");
        values["cycle limiter"]="Alt+F7";
        MovePointAndLimiterKeys(beta);
        REQUIRE(values["cycle limiter"]=="Alt+F7"); // intentional rebind after upgrade
        values = {{"zero stake road","Ctrl+F7 or F11"}, {"cycle limiter","none"}};
        MovePointAndLimiterKeys(root+"\\alternatives");
        REQUIRE(values["zero stake road"]=="Ctrl+F7 or F11" && values["cycle limiter"]=="none");
        values = {{"zero stake road","Ctrl+F7"}, {"cycle limiter","Alt+F7"},
                  {"show map","Ctrl+Shift+F1"}, {"show keys","F11 or Alt+F5"}};
        MovePointAndLimiterKeys(root+"\\taken");
        REQUIRE(values["zero stake road"]=="none" && values["cycle limiter"]=="none");
        REQUIRE(values["show map"]=="Ctrl+Shift+F1" && values["show keys"]=="F11 or Alt+F5");
        api = previous;
    }
    REQUIRE(TestLiveCommandBindings() == 0);
    REQUIRE(TestTrackingNoTickGuard() == 0);
    {
        // Steam 27535554 uses counts for both native arrays. Two identical
        // machines must still be distinguished by instance when switching seats.
        staging5::fixture::ScopedInputs seatInput;
        dtg::g_ml = &api;
        stake::Stick sticks[] = {{3,4,11,11,0,1},{9,12,12,12,0,2}};
        Area raw[8]{}, view[8]{};
        for (auto& a : raw) a.next = 1;
        raw[0] = {1,3,uintptr_t(sticks),2,4};
        REQUIRE(AreasAt(uintptr_t(raw),view) && view[0].e == uintptr_t(sticks+2));
        REQUIRE(raw[0].e == 2 && raw[0].c == 4);
        raw[0].e = 5;
        REQUIRE(!AreasAt(uintptr_t(raw),view));
        std::vector<unsigned char> site(0x18000);
        static unsigned char machines[2][0x1D00]{};
        uintptr_t rows[] = {uintptr_t(machines[0]),uintptr_t(machines[1])};
        uintptr_t base = uintptr_t(site.data());
        *reinterpret_cast<uintptr_t**>(base+0x15760) = rows;
        *reinterpret_cast<size_t*>(base+0x15768) = 2;
        *reinterpret_cast<int64_t*>(base+0x15690) = 2;
        *reinterpret_cast<int*>(base+0x15B60) = 2;
        auto saved = api;
        api.Controlled = [](uintptr_t s) { return dtg::MachineAt(s, *reinterpret_cast<int*>(s+0x15B5C)); };
        api.version=5;
        api.Session=staging5::fixture::Solo;
        staging5::fixture::Load(base,base,0,0);
        auto run = std::make_shared<trial::Run>();
        run->site = base; run->machine = rows[0];
        auto session = std::make_shared<contour::Session>(run,contour::Driver::Dozer,GetTickCount64());
        contour::active.store(session);
        ValidateSeat(base,false);
        REQUIRE(session->stopped == contour::Stop::None);
        *reinterpret_cast<int*>(base+0x15B5C) = 1;
        ValidateSeat(base,false);
        REQUIRE(session->stopped == contour::Stop::Seat);
        // Game Hold Grade on. Only a stock dozer that shares the blade keeps tracking,
        // and a seat change or co-op session still stops it without touching the hold.
        *reinterpret_cast<int*>(base+0x15B5C) = 0;
        machines[0][0x5EC] = 1;
        auto start = [&](bool shares) {
            session = std::make_shared<contour::Session>(run,contour::Driver::Dozer,GetTickCount64());
            session->sharesHold = shares;
            contour::active.store(session);
            ValidateSeat(base,false);
            return session->stopped.load();
        };
        REQUIRE(start(false) == contour::Stop::Native && start(true) == contour::Stop::None);
        *reinterpret_cast<int*>(base+0x15B5C) = 1;
        ValidateSeat(base,false);
        REQUIRE(session->stopped == contour::Stop::Seat);
        *reinterpret_cast<int*>(base+0x15B5C) = 0;
        REQUIRE(start(true) == contour::Stop::None);
        api.Session = [](int*) { return 1; };
        staging5::fixture::PublishMockRole(1,-1);
        REQUIRE(dtg::Authority(base)==staging5::Role::Unknown);
        ValidateSeat(base,false);
        REQUIRE(session->stopped == contour::Stop::Seat);
        REQUIRE(contour::Holding(rows[0]) && !contour::blockedHold && !g_holdReleased);
        api.Session = staging5::fixture::Solo;
        for (auto role : {staging5::Role::Host,staging5::Role::Guest,staging5::Role::Unknown}) {
            using namespace staging5;
            api.Session=staging5::fixture::Solo;
            staging5::fixture::PublishMockRole(0,0);
            REQUIRE(start(true)==contour::Stop::None && PublishedRole()==Role::Solo);
            const auto previous=staging5::fixture::observed;
            const staging5::Pending old{staging5::Action::Track,previous};
            const staging5::Pending save{staging5::Action::Queue,previous};
            REQUIRE(save.Current(ConfirmedContext(),PublishedRole()));
            REQUIRE(old.Current(ConfirmedContext(),PublishedRole()));
            if (role==Role::Host) api.Session=staging5::fixture::Host;
            else if (role==Role::Guest) api.Session=staging5::fixture::GuestTwo;
            else ++staging5::fixture::observed.generation;
            staging5::fixture::PublishMockRole(role==Role::Unknown ? 0 : 1,role==Role::Guest ? 2 : 0);
            REQUIRE(dtg::Authority(base)==role && PublishedRole()==role);
            REQUIRE(!old.Current(ConfirmedContext(),PublishedRole()));
            REQUIRE(save.Current(ConfirmedContext(),PublishedRole())==(role==Role::Host));
            ValidateSeat(base,false);
            REQUIRE(session->stopped==contour::Stop::Seat);
            REQUIRE(contour::Holding(rows[0]) && !contour::blockedHold && !g_holdReleased);
            staging5::fixture::observed=previous;
        }
        api.Session=staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
        puts("PASS same seated machine stopped for host 0, guest 2 and changed generation");
        // Turning tracking off. The key and slip call ToggleFollow, the map goes through its
        // event, and the S&D tracking setting calls StopContour. All must judge the hold alike.
        static uintptr_t accessors[90]{};
        accessors[0x268/8]=uintptr_t(&fixture::WrongSlot);
        accessors[0x278/8] = uintptr_t(+[](uintptr_t, trial::Edge* e) { *e = {100,10.05,200,0,0,0,1,0,4}; return true; });
        *reinterpret_cast<uintptr_t*>(rows[0]) = uintptr_t(accessors);
        static float moved[2];
        const auto oldHydraulics = std::exchange(contour::hydraulics,
            contour::Hydraulics(+[](uintptr_t,float lift,float,float,float tilt,float,float) { moved[0] = lift; moved[1] = tilt; }));
        const auto oldSite = std::exchange(g_site,base), oldMachine = std::exchange(g_machine,rows[0]);
        const bool oldFollow = g_follow;
        auto put = [&](size_t at, float v) { memcpy(machines[0]+at,&v,sizeof v); };
        auto hold = [&](bool on) { machines[0][0x5EC] = on; };
        auto release = +[](uintptr_t) { machines[0][0x5EC] = 0; return 0; };
        auto viaToggle = [] { ToggleFollow(); };
        auto viaMap = [] { mapview::MapEvent e; e.kind = mapview::MapEvent::ToggleFollowCurves; MapEdit(e); };
        auto viaSetting = [] { StopContour(); };
        for (void (*turnOff)() : {+viaToggle,+viaMap,+viaSetting}) {
            const bool says = turnOff != +viaSetting;
            // Height and cross slope of the game surface, handover distance, owner and expected result.
            struct Case { float y, slope, reach; contour::Blade blade; bool kept; };
            for (const Case c : {Case{10,0,.15f,contour::Blade::SD,true}, {9,0,.15f,contour::Blade::SD,false},
                                 {10,.12f,.15f,contour::Blade::SD,false}, {NAN,0,.15f,contour::Blade::Idle,false},
                                 {10.05f,0,0,contour::Blade::SD,false}, {9,0,.15f,contour::Blade::Game,true}}) {
                hold(true); g_follow = true; g_hud.msg[0] = 0;
                put(0x5F0,c.y); put(0x604,c.slope); contour::holdHandover = c.reach;
                REQUIRE(start(true) == contour::Stop::None);
                session->blade = c.blade;
                turnOff();
                REQUIRE(!g_follow && !contour::active.load() && contour::Holding(rows[0]));
                contour::Drive(rows[0],.8f,0,0,-.6f,.5f,.02f);
                REQUIRE(c.kept ? moved[0] == .8f && moved[1] == -.6f && !contour::blockedHold
                               : !moved[0] && !moved[1] && contour::blockedHold == rows[0]);
                if (says) REQUIRE(!strcmp(g_hud.msg,c.kept ? "S&D off. Game Hold Grade has control." : "S&D contour tracking off"));
                g_holdReleased = contour::ReleaseBlockedHold(base,release);
                REQUIRE(g_holdReleased == !c.kept && contour::Holding(rows[0]) == c.kept);
                ReportHeldBlade();
                if (!c.kept) REQUIRE(!strcmp(g_hud.msg,c.reach > 0 ? "Hold Grade released. Its surface is out of reach of the blade."
                                                                 : "Hold Grade released. Hold Grade handover is Off."));
            }
            // Ctrl+T alone never blocks or warns.
            hold(false); g_follow = true; g_hud.msg[0] = 0;
            REQUIRE(start(true) == contour::Stop::None);
            turnOff(); ReportHeldBlade();
            REQUIRE(!g_follow && !contour::blockedHold && !g_holdReleased);
            REQUIRE(!strcmp(g_hud.msg,says ? "S&D contour tracking off" : ""));
        }
        contour::holdHandover = .15f; contour::hydraulics = oldHydraulics;
        g_site = oldSite; g_machine = oldMachine; g_follow = oldFollow;
        puts("PASS turning tracking off by toggle, map and setting applies the handover limit and reports the result");
        contour::Clear();
        api = saved;
        puts("PASS public stake counts, same-model seat change and Hold Grade sharing stops");
    }
    // The loader appends new keys to existing configs. Its sentinel preserves old slopes.
    REQUIRE(BankSettingPct("bank max deg", "bank max percent", 8) == 8);
    api.Setting = [](const char*, const char* key, char* out, int n) {
        return snprintf(out, n, "%s", !strcmp(key, "bank angle deg") ? "default" :
                        !strcmp(key, "bank max deg") ? "30" : "12.75");
    };
    REQUIRE(BankSettingPct("bank angle deg", "bank percent", 0) == 12.75);
    REQUIRE(std::fabs(BankSettingPct("bank max deg", "bank max percent", 8) - 100.0 / std::sqrt(3.0)) < 1e-9);
    api.Setting = api.KeyName;
    // A source describes the recipe in ground metadata and shares. It never
    // exposes the private profile path or changes an existing Workshop site key.
    {
        SiteInfo site;
        site.name = "blue_creek_claims";
        site.source = RelSource(R"(C:\private\account\Workshop\3853318507\Alaska_Claims4.toml)", site.workshop);
        REQUIRE(site.workshop && site.source == "workshop-3853318507/alaska_claims4.toml");
        REQUIRE(SiteKey(site) == "blue_creek_claims");
        site.source = RelSource("C:/Users/Sites/AppData/Roaming/Dirt Town/mock-profile/Workshop/3853318507/Alaska_Claims4.toml", site.workshop);
        REQUIRE(site.workshop && site.source == "workshop-3853318507/alaska_claims4.toml");
        stake::Share share; share.source = site.source;
        REQUIRE(stake::ShareText(share).find("mock-profile") == std::string::npos && SiteKey(site) == "blue_creek_claims");
        site.source = RelSource("X:/Workshop/3853318507/sites/Alaska_Claims4.toml", site.workshop);
        REQUIRE(site.workshop && site.source == "workshop-3853318507/sites/alaska_claims4.toml");
        site.source = RelSource("X:/Workshop/123/mock-profile/Workshop/3853318507/Alaska_Claims4.toml", site.workshop);
        REQUIRE(site.workshop && site.source == "workshop-3853318507/alaska_claims4.toml");
        site.source = RelSource("D:/Dirt Town/data/sites/Valley/versions/17/Valley.toml", site.workshop);
        REQUIRE(!site.workshop && site.source == "valley/versions/17/valley.toml" && SiteKey(site) == "valley");
        site.source = RelSource("x/sites/workshop-local/map.toml", site.workshop);
        REQUIRE(!site.workshop && SiteKey(site) == "workshop_local");
        site.source = RelSource("x/sites/workshop/map.toml", site.workshop);
        REQUIRE(!site.workshop && site.source == "workshop/map.toml");
        for (auto bad : {"C:/private/account/file.toml", "x/workshop/not-an-id/file.toml", "x/workshop/1/",
                         "x/workshop//file.toml", "x/workshop/1", "x/workshop/7/../private/map.toml",
                         "x/workshop/7/./map.toml", "x/workshop/7//map.toml", "x/workshop/7/D:/map.toml",
                         "x/sites/account/workshop/not-an-id/file.toml", "x/workshop/7/../sites/map.toml"}) {
            REQUIRE(RelSource(bad, site.workshop).empty() && !site.workshop);
        }
    }
    // Startup must work before any site/frame, including a missing custom output tree.
    static std::string fixtureRoot = U8(argv[1]);
    fixtureBoundary=std::filesystem::path(W(fixtureRoot)).lexically_normal();
    REQUIRE(PreSiteQueue(fixtureRoot)==0);
    // The game may already have completed a dump before the mod's first log read.
    // Only newly appended, matching events may attach the selected log excerpt.
    {
        const auto account=fixtureRoot+"\\123";
        const auto mark=account+"/dumps/mark_123-20261221-170110_t987";
        const auto run=account+"\\log\\run.20261221-170100."+std::to_string(GetCurrentProcessId())+".log";
        const auto events="mark tick 987 -> "+mark+"\ndebug dump done in 1.2 s -> "+mark+".zip\n";
        g_logPath=run;
        g_logNext=GetTickCount64()+60000;
        REQUIRE(!Exists(run));
        SeedInput(run,events);
        SiteLoads();
        REQUIRE(g_logTextFile==run && g_logText==events);
        REQUIRE(g_dump.completed.empty());
        SeedInput(run,events,false,true);
        puts("PASS external fixture log exact initial bytes, unchanged prefix and appended event pair");
        Sleep(510);
        SiteLoads();
        REQUIRE(g_logTextFile==run && g_logText==events+events);
        REQUIRE(g_dump.completed==mark+".zip");
        SupportLog(g_startLog,"ready: frame %d, ground yes",1);
        SupportLog(g_f8Log,"Current keys: map %s","Alt+M");
        ml->Log(MOD,"excluded private path: %s",fixtureRoot.c_str());
        g_f8Time=GetTickCount64();
        FinishDump();
        for (int i=0;i<500 && !dump_log::result.load();i++) Sleep(10);
        REQUIRE(dump_log::result.exchange(0)==1 && g_dump.completed.empty());
        REQUIRE(calibration::StateFile(W(mark+".zip"))=="[world]\ntick 987\n");
        g_startLog.clear(); g_f8Log.clear();
        g_logNext=0;
        puts("PASS automatic F8 log attachment, replay guard and calibration reader");
    }
    static std::string output = fixtureRoot + "\\fresh install\\survey_design";
    api.Setting = [](const char*, const char* key, char* out, int n) {
        if (strcmp(key, "output folder") != 0) return 0;
        snprintf(out, n, "%s", output.c_str()); return 1;
    };
    REQUIRE(!IsDir(output) && EnsureOutputFolders());
    for (const char* dir : {"site_data", "import", "share", "civil3d"})
        REQUIRE(IsDir(output + "\\" + dir));
    REQUIRE(Exists(output + "\\README.txt") && Exists(output + "\\import\\README.txt"));
    auto readNote = [](const std::string& path) {
        std::string text;
        if (FILE* file = stake::Open(path, "rb")) {
            char b[512]; size_t n;
            while ((n = fread(b, 1, sizeof b, file))) text.append(b, n);
            fclose(file);
        }
        return text;
    };
    const auto intro = readNote(output + "\\README.txt");
    const auto planting = readNote(output + "\\import\\README.txt");
    for (const char* label : {"_points.sdpoints", "_design_source.txt", "_road_paths.txt", "game save", "Back up"})
        REQUIRE(intro.find(label) != std::string::npos);
    REQUIRE(planting.find("colours will be replaced") != std::string::npos);
    REQUIRE(planting.find("10 seconds") != std::string::npos);
    SeedInput(output + "\\README.txt", "keep", false);
    const auto importNote = output + "\\import\\sentinel.keep";
    const auto oldSites = output + "\\sites\\sample\\";
    SeedInput(importNote, "inert placeholder", false);
    SeedInput(oldSites + "sample.toml", "unrelated map", false);
    SeedInput(oldSites + "slot_curve_radii.txt", "12 6\n", true);
    REQUIRE(RemoveDirectoryW(W(ShareDir()).c_str()));
    PrepareFolders();
    REQUIRE(IsDir(ShareDir()));
    REQUIRE(Exists(oldSites + "sample.toml") && Exists(oldSites + "slot_curve_radii.txt"));
    REQUIRE(!Exists(SitesDir() + "\\sample\\sample.toml") && Exists(SitesDir() + "\\sample\\slot_curve_radii.txt"));
    REQUIRE(Exists(importNote) && !IsDir(output + "\\sites_old"));
    REQUIRE(readNote(output + "\\import\\README.txt") == planting);
    const auto mixed = fixtureRoot + "\\mixed";
    SeedInput(mixed + "\\sites\\demo\\slot_curve_bank.txt", "1 0\n", true);
    REQUIRE(MakeDirsW(W(mixed + "\\sites\\empty")));
    REQUIRE(!MoveOld({mixed + "\\sites", mixed + "\\site_data"}, true));
    REQUIRE(IsDir(mixed + "\\sites\\empty") && !IsDir(mixed + "\\site_data\\empty"));
    REQUIRE(Exists(mixed + "\\sites\\demo\\slot_curve_bank.txt") &&
            Exists(mixed + "\\site_data\\demo\\slot_curve_bank.txt"));
    WIN32_FIND_DATAW entry{};
    entry.dwFileAttributes = FILE_ATTRIBUTE_REPARSE_POINT;
    entry.dwReserved0 = IO_REPARSE_TAG_MOUNT_POINT; REQUIRE(SiteLink(entry));
    entry.dwReserved0 = IO_REPARSE_TAG_SYMLINK; REQUIRE(SiteLink(entry));
    entry.dwReserved0 = IO_REPARSE_TAG_CLOUD; REQUIRE(!SiteLink(entry));
    const auto prepared = output;
    output = fixtureRoot + "\\note conflict";
    REQUIRE(MakeDirsW(W(output + "\\README.txt")));
    static int setupErrors = 0;
    api.Log = [](const char*, const char* fmt, ...) { if (strstr(fmt, "folders: cannot create")) ++setupErrors; };
    REQUIRE(EnsureOutputFolders() && setupErrors == 1 && IsDir(output + "\\README.txt") &&
            Exists(output + "\\import\\README.txt"));
    api.Log = IgnoreLog;
    output = prepared;
    FILE* note = stake::Open(output + "\\README.txt", "rb");
    char text[8]{};
    REQUIRE(note && fread(text, 1, sizeof text, note) == 4 && !strcmp(text, "keep"));
    fclose(note);
    puts("PASS seeded upgrade samples, migration, unrelated file and custom note preservation");
    output = fixtureRoot;
    // Keep calibration in the fixture. Never grant controls from a saved range.
    {
        using namespace vehicle_wizard;
        ui={}; ui.open=true; ui.model.id="dozer"; ui.toolName=ui.model.attachment="none";
        SetTracking(true,grade_profile::Mode::Full);
        REQUIRE(!NeedsPrompt());
        SetTracking(true,grade_profile::Mode::Elevation);
        REQUIRE(!NeedsPrompt());
        SetTracking(true,grade_profile::Mode::Guidance);
        REQUIRE(NeedsPrompt());
        calibration::StockAxes(ui.model);
        ui.index=2; ui.sequence=true; ui.slot=0;
        calibration::Pose d11;
        d11.attachment="none"; d11.joints={{"angle",-.0044},{"tilt",-2.18}};
        Accept(d11);
        d11.joints={{"angle",-.0056},{"tilt",8.50}};
        Accept(d11);
        REQUIRE(ui.slot==1 && ui.model.axes[2].seen==1 && ui.notice.find("Blade tilt")!=string::npos);
        d11.joints["angle"]=-24; Accept(d11);
        d11.joints["angle"]=24; Accept(d11);
        REQUIRE(ui.Editing() && ui.model.axes[2].Valid());
        ui={}; ui.open=true; ui.model.id="excavator";ui.model.build="fixture";ui.model.revision="stock";
        calibration::StockAxes(ui.model);
        calibration::Pose pose;
        pose.attachment="bucket";
        ui.toolName=ui.model.attachment=pose.attachment;
        ui.model.pinned=false; // exercise file persistence without a live game site
        REQUIRE(ui.Editing() && ui.model.attachment=="bucket");
        ui.sequence=true;ui.slot=0;
        for (double angle:{30.,-45.,65.}) {pose.joints["boom"]=angle;Accept(pose);}
        REQUIRE(ui.Editing() && ui.model.axes[0].Valid());
        ui.sequence=false;ui.slot=1;pose.joints["boom"]=-44;Accept(pose);
        REQUIRE(ui.Editing() && ui.model.axes[0].value[1]==-44);
        Save();
        REQUIRE(!ui.open && Exists(File(ui.model)) && Exists(File(ui.model)+".json"));
        ui.model.axes[0].seen=0; Load();
        REQUIRE(ui.source=="Local" && ui.model.axes[0].Valid() && !contour::active.load());
        ui.slot=1;pose.attachment="other_bucket";Accept(pose);
        REQUIRE(ui.slot==-1 && !ui.model.axes[0].seen && ui.source.empty());
        ui={};ui.model.pinned=true;ui.toolName=ui.model.attachment="bucket";
        ui.slot=3;Accept(pose); // stale dump cannot identify a replacement
        REQUIRE(ui.slot==-1 && ui.toolName.empty() && ui.model.axes.empty());
        ui.toolName=ui.model.attachment="other_bucket";ui.slot=3;
        Accept(pose);
        REQUIRE(ui.discovered && ui.model.axes.size()==1);
        ClearTool();
        REQUIRE(ui.model.axes.empty() && ui.toolName.empty());
        ui={};
    }
    // A whole automatic sweep has a single rest pose. Reject interrupted and
    // obstructed runs, and keep measured values separate from control authority.
    {
        using namespace vehicle_wizard;
        ui={}; ui.open=true;
        auto& m=ui.model;
        m.id="fixture_digger";m.revision="rev1";m.attachment="none";m.build="fixture";
        calibration::Definition(m,R"(
[scripts]
step="step.luau"
[[grade_hold]]
name="grade"
edge={body="bucket",across=[1,0,0],width=2}
[[joint]]
name="arm"
kind="hinge"
child="boom"
min_deg=-40
max_deg=60
[[ram]]
joint="arm"
ask="boom.value"
[[control]]
name="boom"
kind="axis"
ends=["lower","raise"]
key="I / K"
)");
        ui.bindings=inspector::Overrides("[mod.fixture_digger.boom]\nkey='J / K'\n",m.id,true);
        auto begin=[&] {
            ui.samples={};
            auto& b=ui.sweep;
            b.driver=contour::Driver::Script;b.phase=Sweep::Capture;
            b.axes={0};b.seat=2;b.draft=m.axes;
        };
        calibration::Pose sample;
        sample.seat=2;sample.attachment="none";sample.speed=.005;
        auto take=[&](double angle){
            sample.joints["arm"]=angle;
            SweepSample(sample,"",1000,{});
        };
        begin();take(5);
        REQUIRE(contour::probe.load() && !contour::probe.load()->direction && !m.axes[0].seen);
        sample.seat=3;take(-40);
        REQUIRE(!ui.sweep.Running() && !contour::probe.load() && !m.axes[0].seen);
        sample.seat=2;
        begin();ui.sweep.target=42;
        SweepFrame(1100);
        REQUIRE(!ui.sweep.Running() && ui.notice.find("Target or pass changed")!=string::npos);
        begin();ui.sweep.target=42;take(5);take(-20);take(60);
        REQUIRE(ui.open && !ui.limiter && !g_follow && ui.notice.find("Tracking stayed off")!=string::npos);
        REQUIRE(!m.axes[0].seen && Limiter(m).mode==grade_profile::Mode::Guidance);
        begin();take(5);take(-40);take(60);
        REQUIRE(ui.review && !ui.sweep.Running() && !contour::probe.load() && !ui.limiter);
        REQUIRE(ui.samples.count==3 && FullTravel(m.axes[0]) && Limiter(m).mode==grade_profile::Mode::Limit);
        REQUIRE(ui.results.at("arm")=="Matched declared limits");
        {   // A fixed blade keeps the player's rest. The sweep's start pose never replaces it.
            const auto before=ui;
            m.fixedBlade=true;
            auto& arm=m.axes[0];
            auto sweep=[&] {
                begin();take(5);take(-40);take(60);
                return !ui.sweep.Running() && FullTravel(arm);
            };
            arm.Clear();REQUIRE(sweep());
            REQUIRE(arm.estimated && arm.value[0]==10);
            arm.Set(0,22,false);REQUIRE(sweep());
            REQUIRE(!arm.estimated && arm.value[0]==22 && !(arm.manual&1));
            arm.Set(0,-7,true);REQUIRE(sweep());
            REQUIRE(!arm.estimated && arm.value[0]==-7 && (arm.manual&1));
            arm.Set(0,90,true);REQUIRE(sweep()); // outside the measured travel
            REQUIRE(arm.estimated && arm.value[0]==10 && !(arm.manual&1));
            ui=before;
        }
        // Simulate the game boundary only. The fixture has no signed driver or
        // executable hooks, so enter at the first rest capture after installation.
        auto interruptions=[&]() -> int {
            const auto before=ui;
            const auto oldApi=api;
            const auto oldSite=g_site,oldMachine=g_machine;
            const auto oldDesign=g_design;
            const auto oldBank=g_bank;
            const auto oldPass=g_pass;
            const auto oldStake=g_stake;
            const auto oldDump=g_dump;
            const auto oldRev=g_geomRev;
            const bool independent=g_independent,curves=g_curves,enabled=g_contourEnabled,
                tick=g_haveSeatTick,map=g_mapOpen;
            staging5::fixture::ScopedInputs sweepInput;
            const auto oldBuild=dtg::g_b;
            const auto oldImage=dtg::g_ib;
            const auto oldMl=dtg::g_ml;
            std::vector<uint8_t> image(0x1F3FAF8),site(0x18000),machine(0x1D00),tool(0x1100);
            // Same read-only layout checks as trial::Supported and MountLayout.
            auto signature=[&](size_t at,const char* bytes) {
                for (;*bytes;bytes+=2) image[at++]=uint8_t(strtoul(string(bytes,2).c_str(),nullptr,16));
            };
            signature(0xD2B8AA,"41ff9078020000");signature(0xD2BDD9,"ff9078020000");
            signature(0x11BE86F,"488d8704060000");signature(0x11BE88D,"488d8700060000");
            signature(0x11BE899,"488d87f0050000");signature(0x11BE8AC,"e80fccb6ff");
            signature(0x116E631,"498b97f01b0100");signature(0x116E648,"498b87e81b0100");
            signature(0x116E68A,"4d8b064939985010000075e7");
            dtg::g_b=&dtg::kPublic; dtg::g_machShift=0x30; dtg::capabilities.edge=true;dtg::g_ib=image.data();dtg::g_ml=&api;
            g_site=uintptr_t(site.data());g_machine=uintptr_t(machine.data());
            static trial::Edge edge;
            uintptr_t table[90]{},rows[]={0,0,g_machine},mount=uintptr_t(tool.data());
            table[0x268/8]=uintptr_t(&fixture::WrongSlot);
            table[0x278/8]=uintptr_t(+[](uintptr_t,trial::Edge* e){*e=edge;return true;});
            *reinterpret_cast<uintptr_t**>(g_machine)=table;
            *reinterpret_cast<uintptr_t**>(g_site+0x15760)=rows;
            *reinterpret_cast<size_t*>(g_site+0x15768)=3;
            auto& seat=*reinterpret_cast<int*>(g_site+dtg::g_b->seat);
            *reinterpret_cast<int*>(g_site+dtg::g_b->seat+4)=2;
            *reinterpret_cast<uintptr_t**>(g_site+0x11BE8)=&mount;
            *reinterpret_cast<uintptr_t*>(mount+0x1050)=g_machine;
            auto& mounted=*reinterpret_cast<uint64_t*>(g_site+0x11BF0);
            auto& hold=machine[0x5EC];
            machine[0xCD4]=2;
            static bool key,online;
            static double x;
            static string sweepLog;
            api.version=5;
            api.Controlled=[](uintptr_t s){return dtg::MachineAt(s,*reinterpret_cast<int*>(s+dtg::g_b->seat));};
            api.Session=[](int* p){if(p)*p=0;return int(online);};
            staging5::fixture::Load(g_site,g_site,0,0);
            api.PlayerPos=[](uintptr_t,double* p){p[0]=x;p[1]=p[2]=0;return 1;};
            api.KeyPressed=[](const char*,const char* name){return int(key && !strcmp(name,"calibrate vehicle"));};
            api.Log=[](const char*,const char* fmt,...) {
                char line[512];va_list args;va_start(args,fmt);
                vsnprintf(line,sizeof line,fmt,args);va_end(args);sweepLog+=line;
            };
            auto* previous=ImGui::GetCurrentContext();
            auto* context=ImGui::CreateContext();
            ImGui::SetCurrentContext(context);
            ImGui::GetIO().IniFilename=nullptr;
            ImGui::GetIO().DisplaySize={1920,1080};
            ImGui::GetIO().BackendFlags|=ImGuiBackendFlags_RendererHasTextures;
            const HWND game=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
            REQUIRE(game && contour::Supported() && grade_vehicle::MountLayout());
            stake::Feature road;road.elementId=42;road.pts={{20,80,10,1},{80,80,10,2}};
            g_design.f={road};
            g_bank={bank::Make(align::Build(road,0,[](const stake::P&){return 10.;},5),6,20)};
            g_independent=g_curves=g_contourEnabled=true;
            g_pass={};g_pass.source=std::make_shared<trial::Run>(ProjectRun(g_bank.front()));
            g_pass.element=42;g_pass.scan.done=true;g_pass.revision=g_geomRev;
            REQUIRE(g_pass.plan.FromOffset(.5,1));
            auto reset=[&] {
                fixtureFocus=game;seat=2;mounted=hold=0;x=0;
                edge={50,10,80,0,0,0,1,0,2};
                g_stake=0;g_geomRev=oldRev;g_pass.plan.index=0;
                g_haveSeatTick=true;g_dump={};
                key=online=g_mapOpen=mpown::g_open=g_machinePicker=g_typing=g_trackingPause.blocked=false;
                staging5::fixture::PublishMockRole(int(online),0);
            };
            reset();
            ui.machine=g_machine;ui.eligible=ui.automatic=true;ui.width=2;ui.source="Local";
            ui.toolName="none";ui.name=m.id;
            ui.saved={m.axes,ui.source};
            const auto ready=ui;
            const string original=calibration::Encode(m);
            const auto path=File(m);
            REQUIRE(mpown::WriteText(path,original));
            REQUIRE(SweepTarget()==42);
            // An edge reading is one visual unit, even when the panel needs more rows.
            for (float width : {525.f,235.f}) {
                const bool narrow=width<525;
                edge.y=narrow?-12345.678:30.8937;
                edge.dy=narrow?.25f:-.3014f;
                edge.dz=std::sqrt(1-edge.dy*edge.dy);
                ImGui::NewFrame();
                ImGui::SetNextWindowPos({0,0});
                ImGui::SetNextWindowSize({width,200});
                ImGui::Begin("Edge preview layout",nullptr,ImGuiWindowFlags_NoSavedSettings);
                ImGui::PushFont(nullptr,22);
                auto& draw=*ImGui::GetWindowDrawList();
                const auto start=ImGui::GetCursorScreenPos();
                const float right=start.x+ImGui::GetContentRegionAvail().x;
                const int first=draw.VtxBuffer.Size;
                EdgePreview();
                const int end=draw.VtxBuffer.Size;
                int actual=first;
                for (const char* item : {"Edge height (m)",narrow?"Tip -12345.928":"Tip 31.195",
                                         narrow?"Centre -12345.678":"Centre 30.894",
                                         narrow?"Tip -12345.428":"Tip 30.592"}) {
                    // Reference glyphs drawn together. Compare UVs and positions within
                    // each item so the test allows either a shared row or a fresh row.
                    const int ref=draw.VtxBuffer.Size;
                    draw.AddText(start,IM_COL32_WHITE,item);
                    const int count=draw.VtxBuffer.Size-ref;
                    REQUIRE(count>0 && actual+count<=end);
                    const ImVec2 origin=draw.VtxBuffer[actual].pos,expected=draw.VtxBuffer[ref].pos;
                    for (int i=0;i<count;++i) {
                        const auto& a=draw.VtxBuffer[actual+i];
                        const auto& b=draw.VtxBuffer[ref+i];
                        REQUIRE(a.uv.x==b.uv.x && a.uv.y==b.uv.y);
                        REQUIRE(a.pos.x-origin.x==b.pos.x-expected.x);
                        REQUIRE(a.pos.y-origin.y==b.pos.y-expected.y);
                        REQUIRE(a.pos.x<=right);
                    }
                    actual+=count;
                }
                REQUIRE(actual==end);
                ImGui::PopFont();
                ImGui::End();
                ImGui::EndFrame();
            }
            reset();
            // Single-member F8 archive with one uncompressed DEFLATE block.
            auto dump=[&](int angle) {
                const string state="[machine 2 fixture_digger]\nseated 1\ncarries -\nspeed 0\njoints arm "+std::to_string(angle)+"\n";
                uint32_t crc=~0u;
                for (unsigned char c:state) {
                    crc^=c;
                    for (int i=0;i<8;++i) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
                }
                auto word=[](size_t v){return string{char(v),char(v>>8)};};
                auto dword=[&](size_t v){return word(v)+word(v>>16);};
                const string fields=word(20)+word(0)+word(8)+dword(0)+dword(~crc)+dword(state.size()+5)+
                    dword(state.size())+word(9)+word(0);
                const string file=dword(0x04034b50)+fields+"state.txt"+char(1)+word(state.size())+word(~state.size())+state;
                const string dir=dword(0x02014b50)+word(20)+fields+string(14,'\0')+"state.txt";
                const string zip=file+dir+dword(0x06054b50)+dword(0)+word(1)+word(1)+dword(dir.size())+dword(file.size())+word(0);
                const string name=fixtureRoot+"\\sweep"+std::to_string(angle)+".zip";
                SeedInput(name,zip,false);
                return name;
            };
            const string rest=dump(8),low=dump(-40),high=dump(60);
            auto capture=[&](const string& file) {
                g_dump.completed=file;g_dump.marked=GetTickCount64();
                SweepFrame(g_dump.marked);
                g_dump.completed.clear();
            };
            auto start=[&] {
                begin();
                auto& b=ui.sweep;
                b.target=SweepTarget();b.revision=g_geomRev;b.offset=g_pass.plan.Offset();
                b.anchor=edge;b.since=GetTickCount64();b.stable=b.since-800;
                // A previous capture can finish while a retry awaits its own mark.
                g_dump.completed=low;g_dump.marked=b.since-1;
                SweepFrame(b.since);
                if (b.phase!=Sweep::Capture || ui.samples.count || contour::probe.load()) return false;
                capture(rest);
                if (b.phase!=Sweep::Move) return false;
                b.since-=401;
                auto p=contour::probe.load();
                if (!p || p->key!="boom" || p->Input("J",.02)!=.02 || p->read || p->Input("boom",0)!=0) return false;
                SweepFrame(GetTickCount64());
                return b.phase==Sweep::Move && p->Input("boom",0)==-.55;
            };
            auto wizardText=[&] {
                ImGui::NewFrame();
                ImGui::LogToBuffer();
                vehicle_wizard::Frame(true,false);
                const string text=GImGui->LogBuffer.c_str();
                ImGui::LogFinish();
                ImGui::EndFrame();
                return text;
            };
            ui=ready;
            ui.open=ui.configure=true;
            ui.nextMountCheck=UINT64_MAX;
            std::snprintf(ui.binding,sizeof ui.binding,"Ctrl+F9");
            // Model a detected script driver without calling its pose slot.
            signature(0x1E1F40,"534881ece0000000c5f811b424d0000000");
            auto* scriptTable=reinterpret_cast<uintptr_t*>(image.data()+0x1F3F870);
            scriptTable[0x268/8]=uintptr_t(&fixture::WrongSlot);
            scriptTable[0x278/8]=uintptr_t(image.data()+0x1E1F40);
            *reinterpret_cast<uintptr_t**>(g_machine)=scriptTable;
            ImGui::GetIO().DisplaySize={1600,1000};
            wizardText(); // Let the details scrollbar settle before checking the footer.
            const string options=wizardText();
            *reinterpret_cast<uintptr_t**>(g_machine)=table;
            const auto startButton=options.find("Move to all extents + record");
            REQUIRE(startButton!=string::npos);
            const string warning=string("Park clear on a test site.")+IM_NEWLINE+
                "The tool can move as soon as you start."+IM_NEWLINE+
                "Ground contact can lift or tip the vehicle."+IM_NEWLINE+
                "The tool can dig or hit objects."+IM_NEWLINE+
                "Travel stopped by soil is not saved as a limit."+IM_NEWLINE+
                "The tool will not return to rest."+IM_NEWLINE+
                "Esc or Ctrl+F9 stops the sweep."+IM_NEWLINE;
            REQUIRE(options.find(warning)<startButton);
            const auto trackButton=options.find("Sweep, save and track");
            REQUIRE(trackButton!=string::npos && trackButton>startButton);
            // Synthetic K11 v11 with the four distinct axis roles and two
            // automatic levers. Keep the simulated script away from Pose().
            const auto originalUi=ui;
            auto& ioPanel=ImGui::GetIO();
            auto* zhPanel=ioPanel.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyh.ttc",18);
            REQUIRE(zhPanel);
            const int languageBefore=l10n::language;
            commands::observeItem=ObservePanelItem;
            const auto savedEdge=edge;
            for (int language : {0,1}) for (bool automatic : {false,true}) {
                l10n::language=language;
                // Start unmeasured. The preceding digger sweep left Review open,
                // with its own notice, samples, bindings and saved axes.
                ui={};
                ui.machine=g_machine;
                ui.open=ui.eligible=true;
                REQUIRE(!ui.guidance && ui.guidance==originalUi.guidance);
                ui.nextMountCheck=UINT64_MAX;
                ui.review=false;
                ui.configure=automatic;
                std::snprintf(ui.binding,sizeof ui.binding,"Ctrl+F9");
                vehicle_wizard::SetTracking(true,grade_profile::Mode::Full,7.4f);
                edge.width=ui.width;
                auto& machine=ui.model;
                machine.id="jk_k11_giant";machine.revision="11-1034978788951196449";
                machine.attachment="none";machine.build="8bc760ee0dcf";
                machine.fixedBlade=true;machine.fixedWidth=7.4f;
                machine.axes={{"lift","Blade lift","lower","raise"},
                    {"blade_tilt","Blade tilt","right down","left down"},
                    {"blade_angle","Blade angle","angle right","angle left"},
                    {"blade_pitch","Blade pitch","top forward","top back"}};
                for (auto& axis:machine.axes) {
                    axis.low=-12;axis.high=12;
                    machine.joints[axis.key].kind="hinge";
                    machine.joints[axis.key].child="blade";
                    machine.leverForJoint[axis.key]=axis.key;
                    machine.controls.push_back({axis.key,axis.label,"axis",
                        {{"key","Ctrl+Numpad 8 / Ctrl+Numpad 2"},{"stick","Stick 1 Axis 4"},{"pad","Left trigger / Right trigger"}}});
                    ui.bindings[axis.key]=machine.controls.back();
                }
                ui.name=machine.id;
                ui.toolName=machine.attachment;
                ui.saved={machine.axes,ui.source};
                auto detected=std::make_shared<vehicle_catalog::Draft>();
                detected->model=machine;
                detected->file.edgeBody="blade";
                detected->file.edgeWidth=ui.width;
                ui.detected=detected;
                REQUIRE(vehicle_presets::Find(machine,ui.width));
                REQUIRE(vehicle_wizard::Offered(machine,machine.axes[0],contour::Driver::Script));
                REQUIRE(vehicle_wizard::Offered(machine,machine.axes[1],contour::Driver::Script));
                REQUIRE(!vehicle_wizard::Offered(machine,machine.axes[2],contour::Driver::Script));
                REQUIRE(!vehicle_wizard::Offered(machine,machine.axes[3],contour::Driver::Script));
                if (automatic) *reinterpret_cast<uintptr_t**>(g_machine)=scriptTable;
                const char* lang=language?"zh-CN":"en";
                const char* page=automatic?"automatic":"manual";
                printf("K11 calibration %s %s at %.0fx%.0f\n",lang,page,ioPanel.DisplaySize.x,ioPanel.DisplaySize.y);
                REQUIRE(ioPanel.DisplaySize.x==1600 && ioPanel.DisplaySize.y==1000 && paper::S()==1);
                bool stress=false;
                auto framePanel=[&](bool inspect=false) {
                    panelItems.clear();
                    ImGui::NewFrame();
                    ImGui::PushFont(language?zhPanel:nullptr,20);
                    // Stress the manual page with extra vertical spacing too.
                    if (stress) ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(ImGui::GetStyle().ItemSpacing.x,16));
                    vehicle_wizard::Frame(true,false);
                    auto* win=ImGui::FindWindowByName("##sd_vehicle_calibration");
                    if (inspect) {
                        REQUIRE(win && win->DC.ChildWindows.Size);
                        auto* details=PanelChild(win,"##calibration_details");
                        REQUIRE(details);
                        printf("K11 %s %s spacing=%.1f parentMax=%.1f childMax=%.1f content=%.1f inner=%.1f\n",
                            lang,page,ImGui::GetStyle().ItemSpacing.y,win->ScrollMax.y,details->ScrollMax.y,
                            details->ContentSize.y,details->InnerRect.GetHeight());
                        REQUIRE(!ui.review && ui.index==0 && ui.configure==automatic && !panelItems.contains("calibration save"));
                        if (automatic) REQUIRE(panelItems.contains("calibration record extents") && panelItems.contains("calibration back"));
                        else REQUIRE(panelItems.contains("calibration next") && panelItems.contains("calibration review"));
                        REQUIRE(win->ScrollMax.y==0 && win->Scroll.y==0);
                        if (automatic || stress) REQUIRE(win->ScrollMax.y==0 && details->ScrollMax.y>0);
                        REQUIRE(win->Pos.y>=0 && win->Pos.y+win->Size.y<=1000);
                        REQUIRE(win->DC.CursorMaxPos.y<=win->InnerRect.Max.y+1);
                        for (auto name:{"calibration guidance","calibration close"}) {
                            REQUIRE(panelItems.contains(name));
                            const auto rect=panelItems.at(name);
                            REQUIRE(rect.Min.y>=details->Pos.y+details->Size.y && win->InnerClipRect.Contains(rect));
                        }
                        REQUIRE(PanelText(details,automatic?"Park clear on a test site.":"F8 exports a game dump."));
                        if (automatic) {
                            REQUIRE(PanelText(details,"Esc or Ctrl+F9 stops the sweep."));
                            for (auto word:{"Defaults","overrides","bindings."}) REQUIRE(PanelText(details,word));
                        } else REQUIRE(PanelText(details,"manually."));
                    }
                    if (stress) ImGui::PopStyleVar();
                    ImGui::PopFont();
                    ImGui::EndFrame();
                    return 0;
                };
                REQUIRE(!framePanel() && !framePanel());
                auto* win=ImGui::FindWindowByName("##sd_vehicle_calibration");
                REQUIRE(win && win->DC.ChildWindows.Size);
                auto* child=PanelChild(win,"##calibration_details");
                REQUIRE(child);
                // The previous page may have ended at the bottom. Check both pages
                // with the normal style before adding the manual spacing stress.
                ImGui::SetScrollY(child,0);
                REQUIRE(!framePanel() && !framePanel(true));
                stress=!automatic;
                REQUIRE(!framePanel() && !framePanel());
                const auto pointer=child->InnerRect.GetCenter();
                ioPanel.AddMousePosEvent(pointer.x,pointer.y);
                REQUIRE(!framePanel());
                ioPanel.AddMouseWheelEvent(0,100);
                REQUIRE(!framePanel() && !framePanel(true));
                REQUIRE(child==PanelChild(win,"##calibration_details"));
                REQUIRE(child->Scroll.y==0);
                const auto guidance=panelItems.at("calibration guidance"),close=panelItems.at("calibration close");
                ioPanel.AddMouseWheelEvent(0,-100);
                REQUIRE(!framePanel() && !framePanel());
                REQUIRE(child->Scroll.y>0 && child->Scroll.y==child->ScrollMax.y);
                REQUIRE(win->ScrollMax.y==0 && win->Scroll.y==0);
                REQUIRE(panelItems.contains("calibration guidance") && panelItems.contains("calibration close"));
                const auto last=automatic?"calibration back":"calibration review";
                REQUIRE(panelItems.contains(last) &&
                    (automatic?child->InnerClipRect:win->InnerClipRect).Contains(panelItems.at(last)));
                REQUIRE(panelItems.at("calibration guidance").Min.y==guidance.Min.y && panelItems.at("calibration close").Min.y==close.Min.y);
                if (panelItems.contains("calibration sweep and track"))
                    REQUIRE(child->InnerClipRect.Contains(panelItems.at("calibration sweep and track")));
                for (auto name:{"calibration guidance","calibration close"}) {
                    const auto rect=panelItems.at(name);
                    const auto& initial=std::string_view(name)=="calibration guidance"?guidance:close;
                    REQUIRE(rect.Min.x==initial.Min.x && rect.Max.x==initial.Max.x && rect.Max.y==initial.Max.y);
                    REQUIRE(win->InnerClipRect.Contains(rect) && rect.Min.y>=child->Pos.y+child->Size.y);
                }
                const auto button=(automatic?guidance:close).GetCenter();
                ioPanel.AddMousePosEvent(button.x,button.y);
                REQUIRE(!framePanel());
                ioPanel.AddMouseButtonEvent(0,true); REQUIRE(!framePanel());
                ioPanel.AddMouseButtonEvent(0,false); REQUIRE(!framePanel());
                REQUIRE(!ui.open && ui.guidance==(automatic?!originalUi.guidance:originalUi.guidance));
                printf("PASS K11 %s %s wheel, fixed footer and %s click\n",lang,page,automatic?"Guidance":"Close");
                *reinterpret_cast<uintptr_t**>(g_machine)=table;
            }
            commands::observeItem=nullptr;
            l10n::language=languageBefore;
            ui=originalUi;
            edge=savedEdge;
            // Restore the details scroll before checking Review below.
            wizardText();wizardText();
            auto* details=PanelChild(ImGui::FindWindowByName("##sd_vehicle_calibration"),"##calibration_details");
            REQUIRE(details);
            ImGui::SetScrollY(details,0);

            ImGui::GetIO().DisplaySize={1920,1080};
            bool correctCounts=true;
            for (unsigned count : {0u,1u,2u,5u}) {
                ui=ready;
                ui.open=true;
                begin();
                ui.sweep.since=GetTickCount64();
                ui.sweep.anchor=edge;
                ui.samples.count=count;
                const string expected="Waiting for F8   /   "+std::to_string(count)+(count==1?" sample":" samples")+IM_NEWLINE;
                if (wizardText().find(expected)==string::npos) {
                    printf("FAIL sweep sample-count wording at %u\n",count);
                    correctCounts=false;
                }
            }
            ui=ready;
            ui.open=ui.review=true;
            ui.nextMountCheck=UINT64_MAX;
            ui.results[m.axes.front().key]="Measured travel";
            auto& disabled=ImGui::GetStyle().Colors[ImGuiCol_TextDisabled];
            const auto oldDisabled=disabled;
            const ImU32 gameDisabled=IM_COL32(100,92,61,255);
            disabled=ImGui::ColorConvertU32ToFloat4(gameDisabled);
            wizardText(); // Settle the details area after leaving the compact sweep.
            REQUIRE(wizardText().find("Last sweep: Measured travel")!=string::npos);
            const auto* wizard=ImGui::FindWindowByName("##sd_vehicle_calibration");
            REQUIRE(wizard && wizard->DC.ChildWindows.Size>0);
            ImGui::NewFrame();
            vehicle_wizard::Frame(true,false);
            auto* reviewDetails=PanelChild(wizard,"##calibration_details");
            REQUIRE(reviewDetails);
            const bool legibleStatus=PanelText(reviewDetails,"Last sweep: Measured travel",IM_COL32(180,170,140,255));
            ImGui::EndFrame();
            REQUIRE(ImGui::ColorConvertFloat4ToU32(disabled)==gameDisabled);
            disabled=oldDisabled;
            ui=ready;
            if (!legibleStatus) puts("FAIL sweep outcome inherits low-contrast game color");
            REQUIRE(correctCounts && legibleStatus);
            enum Stop { Shortcut,Escape,Focus,Map,Panel,Picker,Typing,Pause,Seat,Mount,Moved,Lost,Width,
                Ticks,Timeout,Tracking,Session,Hold,Road,Pass,Geometry,Gui,Coop,Manual,Refresh,Read,NeutralExpiry };
            for (auto phase:{Sweep::Move,Sweep::Settle,Sweep::Capture}) {
                for (int stop=Shortcut;stop<=(phase==Sweep::Move?NeutralExpiry:Coop);++stop) {
                    ui=ready;
                    REQUIRE(start());
                    auto& b=ui.sweep;
                    auto p=contour::probe.load();
                    if (phase!=Sweep::Move) {
                        b.stable=GetTickCount64()-800;
                        SweepFrame(GetTickCount64());
                        REQUIRE(b.phase==Sweep::Settle && p->cancelled && !contour::probe.load());
                    }
                    if (phase==Sweep::Capture) {
                        b.stable=GetTickCount64()-800;
                        SweepFrame(GetTickCount64());
                        MSG msg{};
                        REQUIRE(PeekMessageW(&msg,game,WM_KEYDOWN,WM_KEYDOWN,PM_REMOVE) && msg.wParam==VK_F8);
                        REQUIRE(PeekMessageW(&msg,game,WM_KEYUP,WM_KEYUP,PM_REMOVE) && msg.wParam==VK_F8);
                    }
                    REQUIRE(b.phase==phase);
                    sweepLog.clear();g_hud.msg[0]=0;ui.notice.clear();
                    bool frame=false;
                    const auto now=GetTickCount64();
                    switch (stop) {
                    case Shortcut:key=frame=true;break;
                    case Escape:frame=true;break;
                    case Focus:fixtureFocus=nullptr;break;
                    case Map:g_mapOpen=frame=true;break;
                    case Panel:mpown::g_open=frame=true;break;
                    case Picker:g_machinePicker=true;break;
                    case Typing:g_typing=true;break;
                    case Pause:g_trackingPause.blocked=true;break;
                    case Seat:seat=1;ValidateSeat(g_site,false);break;
                    case Mount:mounted=1;frame=true;ui.nextMountCheck=0;break;
                    case Moved:x=.21;break;
                    case Lost:edge.width=0;break;
                    case Width:edge.width+=.02f;break;
                    case Ticks:g_haveSeatTick=false;break;
                    case Timeout:b.since=now-30001;break;
                    case Tracking:g_follow=frame=true;break;
                    case Session:contour::active.store(std::make_shared<contour::Session>(g_pass.source,contour::Driver::Script,now));break;
                    case Hold:hold=1;ValidateSeat(g_site,false);frame=true;break;
                    case Road:g_stake=kNoStake;break;
                    case Pass:g_pass.plan.Step(1);break;
                    case Geometry:++g_geomRev;break;
                    case Gui:frame=true;break;
                    case Coop:online=frame=true;staging5::fixture::PublishMockRole(int(online),0);break;
                    case Manual:REQUIRE(p->Input("boom",.061)==.061 && p->cancelled);break;
                    case Refresh:p->refreshed=now-251;break;
                    case Read:p->read=now-251;break;
                    case NeutralExpiry:p->direction=0;p->read=now-251;break;
                    }
                    if (frame) {
                        ImGui::NewFrame();
                        vehicle_wizard::Frame(stop!=Gui,stop==Escape);
                        ImGui::EndFrame();
                    }
                    else SweepFrame(now);
                    const string reason=ui.open?ui.notice:g_hud.msg;
                    REQUIRE(!b.Running() && !contour::probe.load() && p->cancelled && p->Input("boom",.02)==.02);
                    REQUIRE(!reason.empty() && sweepLog.find(reason)!=string::npos);
                    if (stop==Mount) REQUIRE(reason.find("mounted tool")!=string::npos);
                    if (stop==NeutralExpiry) REQUIRE(reason=="Control stopped responding.");
                    REQUIRE(!g_follow && !contour::active.load());
                    string disk;
                    REQUIRE(mpown::ReadText(path,&disk) && disk==original && calibration::Encode(m)==original);
                    REQUIRE(ui.saved.axes[0].value==ready.saved.axes[0].value);
                    reset();
                    capture(low);
                    REQUIRE(ui.samples.count==1 && !b.Running() && !contour::probe.load() && !g_follow);
                    g_dump={};ui.open=true;
                    REQUIRE(start() && p->Input("boom",0)==0);
                    AbortSweep("Retry stopped.");
                }
            }
            // Raw levers follow the declared end order. Grade callbacks instead
            // need the physical lift/tilt sign for reversed blade labels.
            ui=ready;
            auto& axis=m.axes[0];
            axis.first="raise";axis.second="lower";
            REQUIRE(ReversedLever(axis) && start());
            auto p=contour::probe.load();
            AbortSweep("Raw lever checked.");
            ui.mode=grade_profile::Mode::Full;
            m.fixedBlade=true;m.fixedBucket=false;
            m.joints.at("arm").child="blade";
            m.controls[0].name=m.leverForJoint["arm"]="lift";
            begin();ui.sweep.anchor=edge;ui.sweep.since=GetTickCount64();ui.sweep.stable=ui.sweep.since-800;
            capture(rest);
            p=contour::probe.load();
            REQUIRE(p && p->blade==1 && p->key=="lift" && p->Input("lift",0)==0);
            ui.sweep.since-=401;
            SweepFrame(GetTickCount64());
            REQUIRE(p->direction==1 && p->Input("lift",0)==0);
            ui.sweep.position=2;
            SweepFrame(GetTickCount64());
            REQUIRE(p->direction==-1);
            AbortSweep("Direction checked.");
            // Closing on Esc drops an unsaved draft along with the sweep.
            ui=ready;
            m.axes[0].Set(1,-39,false);ui.source="Draft";
            REQUIRE(start());
            ImGui::NewFrame();vehicle_wizard::Frame(true,true);ImGui::EndFrame();
            REQUIRE(!ui.open && !ui.sweep.Running() && ui.source=="Local" && calibration::Encode(m)==original);
            // One blocked axis keeps tracking off and the saved file as it was.
            // The other axis still reaches Review as a draft.
            ui=ready;
            REQUIRE(start());
            ui.sweep.axes.push_back(1);
            auto blocked=m.axes[0];blocked.key="blocked";blocked.Set(1,-20,false);
            ui.sweep.draft.push_back(blocked);
            m.axes.push_back(blocked);
            ui.sweep.draft[0].Set(1,-40,false);ui.sweep.draft[0].Set(2,60,false);
            CompleteSweep();
            string kept;
            REQUIRE(ui.source=="Draft" && ui.review && FullTravel(m.axes[0]) && m.axes[1].value==blocked.value);
            REQUIRE(ui.results.at("blocked")!="Matched declared limits" && !g_follow && !contour::probe.load());
            REQUIRE(mpown::ReadText(path,&kept) && kept==original);
            REQUIRE(ui.notice.find("Tracking stayed off")!=string::npos && sweepLog.find(ui.notice)!=string::npos);
            // The stock save path needs no workshop files. The substitute edge
            // accessor can arm guidance, never a native hydraulic hook.
            ui=ready;m.revision="stock";
            const auto stockPath=File(m);
            REQUIRE(start());
            for (const auto& file:{low,high}) {
                auto& b=ui.sweep;
                auto probe=contour::probe.load();
                REQUIRE(probe);
                probe->Input("boom",0);
                b.since=GetTickCount64()-401;
                SweepFrame(GetTickCount64());
                REQUIRE(probe->Input("boom",0)==(file==low?-.55:.55));
                b.stable=GetTickCount64()-800;
                SweepFrame(GetTickCount64());
                REQUIRE(b.phase==Sweep::Settle && probe->cancelled);
                b.stable=GetTickCount64()-800;
                SweepFrame(GetTickCount64());
                REQUIRE(b.phase==Sweep::Capture);
                capture(file);
            }
            if (!g_follow) printf("Sweep did not arm: %s %s\n",ui.notice.c_str(),sweepLog.c_str());
            REQUIRE(g_follow && contour::active.load() && !ui.open && !contour::probe.load());
            string saved;
            REQUIRE(mpown::ReadText(stockPath,&saved) && saved==calibration::Encode(m) && m.axes[0].value[0]==8);
            StopContour();

            // Same frame gates with a D6XE input guard attached from acquisition
            // through F8. The native control reader is substituted at this boundary.
            ui=ready;
            m=D6XEFixtureModel();
            ui.name=m.id;ui.mode=grade_profile::Mode::Full;ui.width=m.fixedWidth;
            for (auto& a:m.axes) {
                a.Set(0,*a.low*.25+*a.high*.75,true);
                a.Set(1,*a.low,true);
                a.Set(2,*a.high,true);
            }
            ui.saved={m.axes,ui.source};
            const auto d6xe=ui;
            const auto d6xePath=File(m),d6xeOriginal=calibration::Encode(m);
            REQUIRE(mpown::WriteText(d6xePath,d6xeOriginal));
            REQUIRE(Offered(m,*m.Find("lift"),contour::Driver::Script));
            REQUIRE(Offered(m,*m.Find("blade_mount.tilt"),contour::Driver::Script));
            for (const auto manual:{"blade_mount.angle","blade_mount.pitch","ripper_lift"})
                REQUIRE(!Offered(m,*m.Find(manual),contour::Driver::Script));
            std::vector<size_t> powered;
            for (size_t i=0;i<m.axes.size();++i)
                if (Offered(m,m.axes[i],contour::Driver::Script)) powered.push_back(i);
            REQUIRE(powered.size()==2);
            REQUIRE(SweepBinding(R"(["Ctrl+Numpad 8", "Ctrl+Numpad 2"])")=="Ctrl+Numpad 8, Ctrl+Numpad 2");
            REQUIRE(SweepBinding(R"(["Left, right", 'Axis 2'])")=="Left, right, Axis 2");
            REQUIRE(SweepBinding("[]")=="Unbound" && SweepBinding("Axis 2")=="Axis 2");
            // Draw the verified linkage model with synthetic binding and seat inputs.
            const auto previousSize=ImGui::GetIO().DisplaySize;
            const auto previousD6XELanguage=l10n::language;
            commands::observeItem=ObservePanelItem;
            for (const auto size:{previousSize,ImVec2(1600,1000),ImVec2(2560,1440)}) {
                ImGui::GetIO().DisplaySize=size;
                for (int language:{0,1}) {
                    l10n::language=language;
                    for (int page:{0,1,2}) {
                        ui=d6xe;
                        ui.open=ui.eligible=true;
                        ui.nextMountCheck=UINT64_MAX;
                        ui.configure=page==1;
                        ui.review=page==2;
                        ui.index=0;
                        ui.model.axes[0].Clear();
                        for (auto& control:ui.model.controls)
                            if (control.name=="blade_tilt")
                                control.bindings["key"]=R"(["Left / Right", "LMB / RMB"])";
                        *reinterpret_cast<uintptr_t**>(g_machine)=scriptTable;
                        edge.width=4.18f;
                        for (int frame=0;frame<2;++frame) {
                            panelItems.clear();
                            ImGui::NewFrame();
                            ImGui::PushFont(language?zhPanel:nullptr,20);
                            vehicle_wizard::Frame(true,false);
                            if (!frame) { ImGui::PopFont();ImGui::EndFrame();continue; }
                            auto* win=ImGui::FindWindowByName("##sd_vehicle_calibration");
                            REQUIRE(win && win->Pos.y>=0 && win->Pos.y+win->Size.y<=size.y);
                            auto* details=PanelChild(win,"##calibration_details");
                            REQUIRE(details && win->ScrollMax.y==0);
                            if (page==0) {
                                for (auto key:{"calibration next","calibration review"}) {
                                    REQUIRE(panelItems.contains(key));
                                    const auto rect=panelItems.at(key);
                                    REQUIRE(win->InnerClipRect.Contains(rect) && rect.Min.y>=details->Rect().Max.y);
                                }
                            } else {
                                REQUIRE(PanelText(details,"manual only"));
                                if (page==1) REQUIRE(PanelText(details,"Left / Right, LMB / RMB"));
                            }
                            ImGui::PopFont();
                            ImGui::EndFrame();
                        }
                    }
                }
            }
            *reinterpret_cast<uintptr_t**>(g_machine)=table;
            commands::observeItem=nullptr;
            l10n::language=previousD6XELanguage;
            ImGui::GetIO().DisplaySize=previousSize;
            ui=d6xe;
            puts("PASS verified D6XE fixture layout in en and zh-CN at 1600x1000 and 2560x1440");
            // Install the production hook chain into a fake signed image. The
            // callbacks return sentinel originals, which this test never invokes.
            signature(0x1922E10,"488b4118480568060000c3");
            signature(0x42AA5A,"400fb6d6");signature(0x42EEFC,"0fb65424214889d9");
            signature(0x42EE92,"4889d9");signature(0x42EE02,"4889d9");
            signature(0x42A9A6,"c5fb104c24384889d9");
            signature(0x191CC60,"5756534883ec304889ce89d74c89c385");
            signature(0x42A98F,"4c8d4c24374c8d442438ffd584c0");
            signature(0x1D5594,"4c8b7908488b2a4c8b52084d8ba7701d0000");
            signature(0x1D56D7,"486396c8000000498b87501e0000c5fa5a0490");
            REQUIRE(contour::D6XEControlLayout());
            image[0x1D56D7]^=1;
            REQUIRE(!contour::D6XEControlLayout());
            image[0x1D56D7]^=1;
            static std::vector<uint32_t> scriptHooks;
            api.HookCall=[](const char*,uint32_t site,uint32_t target,void*,void** original) {
                scriptHooks.push_back(site);
                *original=dtg::g_ib+target;
                return 1;
            };
            *reinterpret_cast<uintptr_t**>(g_machine)=scriptTable;
            REQUIRE(contour::Install(&api,MOD,g_machine,contour::Mode::Full,true)==contour::Driver::Script);
            const std::vector<uint32_t> expectedHooks{0x42A9AF,0x43255F,0x42EE95,0x42EE05,0x42EF04,0x42AA5E};
            REQUIRE(scriptHooks==expectedHooks);
            StartSweep();
            REQUIRE(!ui.sweep.Running() && !contour::probe.load()); // fixture has no executable native pose
            contour::lever=nullptr;contour::argument=nullptr;contour::originalStep=nullptr;
            contour::error=nullptr;contour::cross=nullptr;contour::locked=nullptr;contour::engaged=nullptr;
            api.HookCall=oldApi.HookCall;
            *reinterpret_cast<uintptr_t**>(g_machine)=table;
            puts("PASS D6XE synthetic hook chain, signature mismatch and blocked startup without native pose");
            static double range, pitch, ripper, floatInput;
            auto startD6XE=[&] {
                reset();ui=d6xe;ui.samples={};ui.results.clear();
                ui.open=true;
                range=.56;pitch=ripper=floatInput=0;edge.width=4.18f;
                auto& b=ui.sweep;
                b.anchor=edge;b.seat=seat;b.since=b.stable=GetTickCount64();
                b.axes=powered;b.draft=m.axes;b.driver=contour::Driver::Script;b.phase=Sweep::Settle;
                b.inputGuard=std::make_shared<contour::Probe>(g_site,g_machine,b.driver,"",b.since,
                    +[](uintptr_t,std::string_view key,double& value) {
                        value=key=="range"?range:key=="blade_pitch"?pitch:key=="ripper"?ripper:
                            key=="float"?floatInput:0;
                        return true;
                    });
                b.inputGuard->fixedTool=true;
                contour::probe.store(b.inputGuard);
                return b.inputGuard;
            };
            auto sampleD6XE=[&](double lift,double tilt) {
                calibration::Pose pose;
                pose.seat=seat;pose.toolSeat=-1;pose.attachment="none";pose.speed=0;
                pose.joints={{"lift",lift},{"blade_mount.tilt",tilt}};
                pose.inputs={{"range",.56}};
                g_dump.completed.clear();
                SweepSample(std::move(pose),"",GetTickCount64(),edge);
            };
            auto& b=ui.sweep;
            for (const auto fault:{"focus","ESC","shortcut","range","direct pitch","direct ripper","float","hold","seat","mount","lost input"}) {
                const auto guard=startD6XE();
                const std::string_view kind=fault;
                b.target=SweepTarget();b.revision=g_geomRev;b.offset=g_pass.plan.Offset();
                REQUIRE(b.target!=0);
                if (kind!="lost input") REQUIRE(guard->D6XEInputs(0,true,.56));
                b.since=GetTickCount64()-251;
                if (kind!="lost input") {
                    b.phase=Sweep::Capture;
                    sampleD6XE(4,1);
                    REQUIRE(b.phase==Sweep::Move && b.inputGuard==guard && ui.samples.count==1);
                    guard->Input("blade_lift",0);
                    b.since=GetTickCount64()-401;
                    SweepFrame(GetTickCount64());
                    REQUIRE(guard->direction==-1);
                }
                bool frame=false;
                if (kind=="focus") fixtureFocus=nullptr;
                else if (kind=="ESC") frame=true;
                else if (kind=="shortcut") key=frame=true;
                else if (kind=="range") { range=.79; REQUIRE(!guard->D6XEInputs(0,true,range)); }
                else if (kind=="direct pitch") { pitch=.5; REQUIRE(!guard->D6XEInputs(0,false)); }
                else if (kind=="direct ripper") { ripper=.5; REQUIRE(!guard->D6XEInputs(0,false)); }
                else if (kind=="float") { floatInput=1; REQUIRE(!guard->D6XEInputs(0,false)); }
                else if (kind=="hold") { hold=1;ValidateSeat(g_site,false);frame=true; }
                else if (kind=="seat") { seat=1;ValidateSeat(g_site,false); }
                else if (kind=="mount") mounted=1;
                sweepLog.clear();
                if (frame) {
                    ImGui::NewFrame();vehicle_wizard::Frame(true,kind=="ESC");ImGui::EndFrame();
                } else SweepFrame(GetTickCount64());
                REQUIRE(!b.Running() && guard->cancelled && !guard->direction && !contour::probe.load());
                REQUIRE(sweepLog.find("D6XE calibration first stop:")!=string::npos);
                REQUIRE(!g_follow && !contour::active.load());
                REQUIRE(mpown::ReadText(d6xePath,&saved) && saved==d6xeOriginal && calibration::Encode(m)==d6xeOriginal);
                REQUIRE(!guard->D6XEInputs(0,true,.56));
            }
            for (auto age:{250u,251u}) {
                const auto pending=startD6XE();
                REQUIRE(pending->D6XEInputs(0,true,.56));
                b.phase=Sweep::Capture;
                sampleD6XE(4,1);
                const auto now=GetTickCount64();
                pending->selectorRead=now-age;
                pending->refreshed=now;
                b.since=now-400;
                SweepFrame(now);
                REQUIRE(b.phase==Sweep::Move && !pending->direction && !pending->cancelled);
                REQUIRE(pending->D6XEInputs(0,true,.56));
                pending->Input("blade_lift",0);
                SweepFrame(GetTickCount64());
                REQUIRE(b.phase==Sweep::Move && pending->direction==-1 && !pending->cancelled);
                const auto activeNow=GetTickCount64();
                pending->selectorRead=activeNow-age;
                pending->refreshed=activeNow;
                pending->read=activeNow;
                SweepFrame(activeNow);
                if (age==251) {
                    REQUIRE(!b.Running() && pending->cancelled && !pending->direction);
                    REQUIRE(std::string_view(pending->FirstStop().reason)=="range read expired");
                } else REQUIRE(b.Running() && pending->direction==-1 && !pending->cancelled);
            }
            const auto expired=startD6XE();
            REQUIRE(expired->D6XEInputs(0,true,.56));
            b.phase=Sweep::Capture;
            sampleD6XE(4,1);
            const auto acquisitionNow=GetTickCount64();
            b.since=acquisitionNow-651;
            expired->refreshed=acquisitionNow;
            SweepFrame(acquisitionNow);
            REQUIRE(!b.Running() && expired->cancelled && !expired->direction);
            REQUIRE(std::string_view(expired->FirstStop().reason)=="actuator acquisition expired");
            const auto guard=startD6XE();
            REQUIRE(guard->D6XEInputs(0,true,.56));
            b.phase=Sweep::Capture;
            guard->refreshed=guard->selectorRead.load()-251;
            guard->selectorRead=guard->refreshed.load();
            SweepFrame(GetTickCount64());
            REQUIRE(b.phase==Sweep::Capture && !ui.samples.count && !guard->cancelled);
            REQUIRE(guard->D6XEInputs(0,true,.56));
            sampleD6XE(4,1);
            for (const auto& [lift,tilt]:std::array<std::pair<double,double>,4>{{{-16,1},{25,1},{25,-8.5},{25,8.5}}}) {
                REQUIRE(b.phase==Sweep::Move && b.inputGuard==guard);
                REQUIRE(guard->D6XEInputs(0,true,.56));
                guard->Input(guard->blade==1?"blade_lift":"blade_tilt",0);
                b.since=GetTickCount64()-401;
                b.stable=b.since-400;
                SweepFrame(GetTickCount64());
                REQUIRE(b.phase==Sweep::Settle && b.inputGuard==guard && !guard->direction && !guard->blade && !guard->cancelled);
                b.phase=Sweep::Capture;
                sampleD6XE(lift,tilt);
            }
            REQUIRE(!b.Running() && guard->cancelled && ui.samples.count==5 && ui.review && ui.source=="Draft");
            REQUIRE(ui.results.size()==2 && !g_follow && !contour::active.load() && !contour::probe.load());
            REQUIRE(mpown::ReadText(d6xePath,&saved) && saved==d6xeOriginal);
            for (size_t i=0;i<m.axes.size();++i)
                if (!Offered(m,m.axes[i],contour::Driver::Script))
                    REQUIRE(m.axes[i].value==d6xe.model.axes[i].value);
            puts("PASS D6XE five simulated samples, frame stops, existing manual ranges and no profile write");
            const auto cueDir=fs::path(W(fixtureRoot))/"d6xe-cue";
            const auto oldBudget=recorder::debug.budget;
            recorder::debug.budget=1024*1024;
            evidence::Configure(true,cueDir.wstring(),kModVersion,"fixture","fixture",SURVEY_COMMIT);
            // The production startup path rejects the fixture's unverified setup.
            ui=d6xe;reset();edge.width=4.18f;
            StartSweep();
            REQUIRE(!b.Running() && !b.inputGuard);
            // Other vehicles must not publish D6XE startup/refusal rows.
            ui=ready;
            StartSweep();
            REQUIRE(!b.Running() && !b.debugRun);
            auto cueRun=[&](uint64_t runTick) {
                const auto cue=startD6XE();
                b.debugRun=runTick;
                D6XEDebugEvent("start",b.since);
                REQUIRE(cue->D6XEInputs(0,true,.56));
                b.phase=Sweep::Capture;
                sampleD6XE(4,1);
                REQUIRE(b.phase==Sweep::Move && !cue->direction);
                return 0;
            };
            REQUIRE(!cueRun(GetTickCount64()-2));
            const auto staleCue=b.inputGuard;
            edge.y-=.02;
            auto now=GetTickCount64();
            staleCue->selectorRead=now-251;
            staleCue->refreshed=now;
            SweepFrame(now);
            REQUIRE(!b.debugCommand && !b.debugMotion && !staleCue->direction);
            REQUIRE(staleCue->D6XEInputs(0,true,.56));
            staleCue->Input("blade_lift",0);
            b.since=GetTickCount64()-401;
            SweepFrame(GetTickCount64());
            REQUIRE(b.debugCommand && !b.debugMotion && staleCue->direction==-1);
            edge.y-=.02;
            now=GetTickCount64();
            staleCue->selectorRead=now-251;
            SweepFrame(now);
            REQUIRE(!b.Running() && staleCue->cancelled);
            REQUIRE(!cueRun(GetTickCount64()-1));
            const auto motionCue=b.inputGuard;
            motionCue->Input("blade_lift",0);
            b.since=GetTickCount64()-401;
            SweepFrame(GetTickCount64());
            REQUIRE(b.debugCommand && !b.debugMotion && motionCue->direction==-1);
            edge.y-=.002;
            SweepFrame(GetTickCount64());
            REQUIRE(!b.debugMotion);
            edge.y-=.008;
            SweepFrame(GetTickCount64());
            REQUIRE(b.debugMotion);
            edge.y-=.008;
            SweepFrame(GetTickCount64()); // one-shot even during continued lowering
            ImGui::NewFrame();vehicle_wizard::Frame(true,true);ImGui::EndFrame();
            REQUIRE(!b.Running() && motionCue->cancelled);
            for (bool delayed:{true,false}) {
                REQUIRE(!cueRun(GetTickCount64()));
                const auto stalled=b.inputGuard;
                stalled->Input("blade_lift",0);
                b.since=GetTickCount64()-401;
                SweepFrame(GetTickCount64());
                REQUIRE(b.debugCommand && !b.debugMotion && !b.debugActive && stalled->direction==-1);
                if (delayed) {
                    b.stable=b.debugCommand;
                    stalled->read=b.debugCommand; stalled->selectorRead=b.debugCommand;
                    SweepFrame(b.debugCommand+249);
                    REQUIRE(!b.debugActive && b.phase==Sweep::Move);
                    SweepFrame(b.debugCommand+250);
                    REQUIRE(b.debugActive && b.phase==Sweep::Move && stalled->direction==-1);
                    Sleep(260); // Let the real fixture clock catch up before recording the terminal row.
                    REQUIRE(stalled->D6XEInputs(0,true,.56));
                    stalled->Input("blade_lift",0);
                }
                b.stable=GetTickCount64()-701;
                SweepFrame(GetTickCount64());
                REQUIRE(b.phase==Sweep::Settle && !b.debugMotion && !stalled->direction && !stalled->cancelled);
                ImGui::NewFrame();vehicle_wizard::Frame(true,true);ImGui::EndFrame();
                REQUIRE(!b.Running() && stalled->cancelled);
            }
            REQUIRE(evidence::Flush() && !evidence::Dropped());
            REQUIRE(fs::exists(cueDir));
            size_t starts=0,commands=0,motions=0,stops=0,refusals=0,active=0,settling=0;
            for (const auto& file:fs::directory_iterator(cueDir)) {
                std::ifstream stream(file.path());
                for (string row;std::getline(stream,row);) {
                    if (row.find("\"event\":\"d6xe_calibration\"")==string::npos) continue;
                    REQUIRE((row.find("\"session\":")!=string::npos) && (row.find("\"run_tick_ms\":")!=string::npos) &&
                        (row.find("\"target\":0")!=string::npos) && (row.find("\"vehicle\":\"cat_d6xe\"")!=string::npos));
                    starts+=(row.find("\"state\":\"start\"")!=string::npos);
                    commands+=(row.find("\"state\":\"command\"")!=string::npos);
                    motions+=(row.find("\"state\":\"first_motion\"")!=string::npos);
                    stops+=(row.find("\"state\":\"stop\"")!=string::npos);
                    refusals+=(row.find("\"state\":\"refused\"")!=string::npos);
                    active+=(row.find("\"state\":\"command_active\"")!=string::npos);
                    settling+=(row.find("\"state\":\"settling_without_motion\"")!=string::npos);
                }
            }
            REQUIRE(starts==4 && commands==4 && motions==1 && stops==4 && refusals==1 && active==1 && settling==2);
            recorder::debug.budget=oldBudget;
            evidence::Configure(false,{},{},{},{},{});
            puts("PASS D6XE debug journal starts, commands, simulated first displacement and terminal rows");

            fixtureFocus=nullptr;DestroyWindow(game);
            ImGui::DestroyContext(context);ImGui::SetCurrentContext(previous);
            ui=before;api=oldApi;g_site=oldSite;g_machine=oldMachine;
            dtg::g_b=oldBuild;dtg::g_ib=oldImage;dtg::g_ml=oldMl;
            g_design=oldDesign;g_bank=oldBank;g_pass=oldPass;g_stake=oldStake;
            g_dump=oldDump;g_geomRev=oldRev;g_independent=independent;g_curves=curves;
            g_contourEnabled=enabled;g_haveSeatTick=tick;g_mapOpen=map;
            puts("PASS sweep interruptions, probe cancellation, retry, partial travel and save-and-track");
            return 0;
        };
        REQUIRE(interruptions()==0);
        const string json=MachineReport().Json();
        REQUIRE(json.find("J / K")!=string::npos && json.find("sd.machine.v1")!=string::npos);
        SeedInput(fixtureRoot+"\\machine.json",json,false);
        REQUIRE(dump_log::Attach(W(fixtureRoot+"\\machine.zip"),"test",json));
        m.axes[0].Set(1,-40,true);
        REQUIRE(Limiter(m).mode==grade_profile::Mode::Guidance);
        // An F8 export with an unreadable mount is skipped without losing the readings.
        ui.machine=g_machine+1;
        REQUIRE(m.revision!="stock" && !MountMatches() && ui.samples.count==3 && ui.results.contains("arm"));
        REQUIRE(!CheckMount() && !ui.samples.count && ui.results.empty());
        ui={};
        puts("PASS vehicle sweep, interrupted capture, obstruction, limiter choice and machine ZIP");
    }
    // the ImGui context (Gemini round 2 #1): Update reads ImGui before the draw half, so the frame binds it first
    {
        api.ImGui = [](MLImGui*) { return 0; };                  // the loader has no ImGui this frame
        MLImGui g{};
        REQUIRE(!BindImGui(&g) && !ImGui::GetCurrentContext() && !ImGuiWantsText());   // nothing bound, no crash
        static ImGuiContext* ctx = ImGui::CreateContext();
        ImGui::SetCurrentContext(nullptr);
        api.ImGui = [](MLImGui* o) {
            *o = MLImGui{}; o->context = ctx; o->scale = 1;
            o->alloc = [](size_t n, void*) { return malloc(n); }; o->free = [](void* p, void*) { free(p); };
            return 1;
        };
        REQUIRE(BindImGui(&g) && ImGui::GetCurrentContext() == ctx && !ImGuiWantsText());
        {
            auto& io=ImGui::GetIO();
            io.IniFilename=nullptr;
            io.DisplaySize={1280,720};
            io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
            auto& wizard=vehicle_wizard::ui;
            wizard.model.id="excavator";
            calibration::StockAxes(wizard.model);
            wizard.model.axes[0].first="Lower the front of the attachment to its minimum travel";
            for (int i=0;i<6;++i) {
                ImGui::NewFrame();
                ImGui::SetNextWindowSize({350,510});
                ImGui::Begin("Tool calibration");
                if (i<3) vehicle_wizard::EditAxis(); else vehicle_wizard::Review();
                if (i==2 || i==5) REQUIRE(ImGui::GetScrollMaxX()==0);
                ImGui::End();
                ImGui::Render();
            }
            REQUIRE(ImGui::GetDrawData()->TotalVtxCount>0);
            auto& inspection=inspector::panel;
            inspection.attachment="bucket"; inspection.binding="Alt+I";
            inspection.overrides=inspector::Overrides("[excavator.boom]\nkey='I / K'\n","excavator",false);
            calibration::Pose snapshot;
            snapshot.seat=2; snapshot.attachment="bucket";
            snapshot.joints["boom"]=45; snapshot.inputs["lift"]=.5;
            REQUIRE(inspection.data.Accept(wizard.model,2,"bucket",snapshot));
            for (int i=0;i<6;++i) {
                inspection.compact=i>=3;
                ImGui::NewFrame();
                inspector::Draw(wizard.model);
                if (!inspection.compact) {
                    ImGui::Begin("Inspection tables");
                    inspector::ControlsTable(wizard.model);
                    inspector::InputTable();
                    ImGui::End();
                }
                ImGui::Render();
                if (i==2 || i==5) REQUIRE(ImGui::GetDrawData()->TotalVtxCount>0);
            }
            const auto savedInspection=inspection;
            const int previousLanguage=l10n::language;
            auto* zh=io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyh.ttc",16);
            REQUIRE(zh);
            commands::observeItem=ObservePanelItem;
            for (int language : {0,1}) {
                l10n::language=language;
                inspection=savedInspection;inspection.data={};inspection.compact=false;
                float rowY=-1;
                snapshot.speed=12.34;snapshot.yaw=-45.6;
                for (unsigned count : {0u,1u,2u}) {
                    if (count) REQUIRE(inspection.data.Accept(wizard.model,2,"bucket",snapshot));
                    REQUIRE(inspection.data.count==count);
                    for (int pass=0;pass<2;pass++) {
                        panelItems.clear();
                        ImGui::NewFrame();
                        ImGui::PushFont(language?zh:nullptr,16);
                        inspector::Draw(wizard.model);
                        auto* win=ImGui::FindWindowByName("##sd_machine_inspector");
                        REQUIRE(win && panelItems.contains("inspector close"));
                        const auto close=panelItems.at("inspector close");
                        REQUIRE(win->InnerClipRect.Contains(close));
                        if (rowY<0) rowY=close.Min.y; else REQUIRE(close.Min.y==rowY);
                        const auto samples=l10n::Format(l10n::UiReadoutSamples,ImGui::GetFont(),
                            {wizard.model.id,inspection.attachment,std::to_string(count)});
                        const auto line=l10n::Format(l10n::UiReadoutSpeed,ImGui::GetFont(),{"12.34","-45.6"});
                        const auto caption=l10n::Caption("Close",ImGui::GetFont());
                        if (language) {
                            REQUIRE(samples.font==zh && line.font==zh && caption.font==zh);
                            REQUIRE(samples.text.find("F8 samples")==std::string::npos && line.text.find("Speed")==std::string::npos);
                            REQUIRE(std::string_view(caption.text)!="Close" && l10n::Supports(zh,caption.text));
                            REQUIRE(l10n::Supports(zh,line.text.c_str()) && l10n::Supports(zh,samples.text.c_str()));
                        }
                        if (pass) {
                            REQUIRE(PanelText(win,caption.text));
                            REQUIRE(PanelText(win,line.text.c_str())==(count>0));
                        }
                        ImGui::PopFont(); ImGui::Render();
                    }
                }
                const auto button=panelItems.at("inspector close").GetCenter();
                io.AddMousePosEvent(button.x,button.y);
                for (int click=0;click<3;click++) {
                    if (click) io.AddMouseButtonEvent(0,click==1);
                    ImGui::NewFrame();ImGui::PushFont(language?zh:nullptr,16);
                    inspector::Draw(wizard.model);ImGui::PopFont();ImGui::Render();
                }
                REQUIRE(!inspection.data.count && inspection.attachment.empty());
                printf("PASS Inspector %s samples 0/1/2, speed, yaw and Close reset\n",language?"zh-CN":"en");

                // Stay in the same language and use the same font for the long Joints tab.
                inspection=savedInspection; inspection.compact=false;
                const auto savedDeclared=wizard.model.declared;
                for (int i=0;i<28;++i) {
                    const std::string key="joint_"+std::to_string(i);
                    wizard.model.declared[key]={key,key,"","","deg"};
                }
                auto frameInspector=[&] {
                    panelItems.clear();
                    ImGui::NewFrame();
                    ImGui::PushFont(language?zh:nullptr,16);
                    inspector::Draw(wizard.model);
                    ImGui::PopFont();
                    ImGui::Render();
                };
                frameInspector(); frameInspector();
                auto* win=ImGui::FindWindowByName("##sd_machine_inspector");
                REQUIRE(win && win->DC.ChildWindows.Size && panelItems.contains("inspector close"));
                auto* tableChild=PanelChild(win,"##inspector_joints");
                REQUIRE(tableChild);
                ImGui::SetScrollY(tableChild,0);
                frameInspector(); frameInspector();
                REQUIRE(tableChild==PanelChild(win,"##inspector_joints") && tableChild->Scroll.y==0);
                printf("Inspector %s 28 joints parentMax=%.1f childMax=%.1f\n",
                    language?"zh-CN":"en",win->ScrollMax.y,tableChild->ScrollMax.y);
                REQUIRE(panelItems.contains("inspector close"));
                const auto closeBefore=panelItems.at("inspector close");
                REQUIRE(win->ScrollMax.y==0 && tableChild->ScrollMax.y>0 && win->InnerClipRect.Contains(closeBefore));
                const auto mid=tableChild->InnerRect.GetCenter();
                io.AddMousePosEvent(mid.x,mid.y); frameInspector();
                io.AddMouseWheelEvent(0,-100); frameInspector(); frameInspector();
                REQUIRE(tableChild->Scroll.y>0 && win->Scroll.y==0);
                REQUIRE(panelItems.contains("inspector close") &&
                        panelItems.at("inspector close").Min.y==closeBefore.Min.y &&
                        win->InnerClipRect.Contains(panelItems.at("inspector close")));
                const auto closeAfter=panelItems.at("inspector close");
                REQUIRE(win->ScrollMax.y==0 && closeAfter.Min.x==closeBefore.Min.x &&
                        closeAfter.Max.x==closeBefore.Max.x && closeAfter.Max.y==closeBefore.Max.y);
                const auto centre=closeAfter.GetCenter();
                io.AddMousePosEvent(centre.x,centre.y); frameInspector();
                io.AddMouseButtonEvent(0,true); frameInspector();
                io.AddMouseButtonEvent(0,false); frameInspector();
                REQUIRE(!inspection.data.count && inspection.attachment.empty());
                printf("PASS Inspector %s 28 joints, wheel and fixed clickable Close\n",language?"zh-CN":"en");
                wizard.model.declared=savedDeclared;
            }
            commands::observeItem=nullptr;
            l10n::language=previousLanguage;
            inspection=savedInspection;

            REQUIRE(!wizard.model.axes.front().seen && inspection.data.count==1);
            inspection={};
            wizard={};
        }
        ImGui::GetIO().WantTextInput = true;
        REQUIRE(ImGuiWantsText());                               // a settings text box has the keyboard
        ImGui::GetIO().WantTextInput = false;
        api.ImGui = [](MLImGui*) { return 0; };
        REQUIRE(!BindImGui(&g) && !ImGui::GetCurrentContext() && !ImGuiWantsText());   // unbound again
    }
    {
        static int polls = 0;
        api.KeyPressed = [](const char*, const char* key) { return int(!strcmp(key, "volumes") && ++polls == 1); };
        g_volOn = true; g_volDetail = false;
        HandleVolumesKey(true, false, true);
        REQUIRE(polls == 1 && g_volOn && g_volDetail);
        polls = 0;
        HandleVolumesKey(true, true, true);
        REQUIRE(polls == 1 && g_volDetail);
        g_volOn = g_volDetail = false; api.KeyPressed = nullptr;
    }
    {
        // Num- and radial Clear share one selection. A placement destination
        // can outlive the primary point, and must still be clearable on its own.
        static int clearPress = 0;
        api.KeyPressed = [](const char*, const char* key) { return int(!strcmp(key, "clear selection") && ++clearPress == 1); };
        const auto prior = g_stake;
        g_independent = true; g_stake = 3; g_pickArea = 8;
        g_map.multi = {{8, 1}, {8, 4}}; g_map.addColour = 8; g_map.placeStick = true;
        HandleClearSelectionKey(false, true);
        HandleClearSelectionKey(false, false);
        REQUIRE(clearPress == 2 && g_stake == 3 && g_map.addColour == 8 && g_map.placeStick && g_map.multi.size() == 2);
        clearPress = 0; HandleClearSelectionKey(true, false);
        REQUIRE(g_stake == 3 && g_pickArea == 8);
        clearPress = 0; HandleClearSelectionKey(false, false);
        REQUIRE(g_stake == kNoStake && g_pickArea == -1 && g_map.multi.empty());
        REQUIRE(g_map.addColour == mapview::kAddSel && !g_map.placeStick);
        g_map.addColour = 12; clearPress = 0; HandleClearSelectionKey(false, false);
        REQUIRE(g_map.addColour == mapview::kAddSel);
        g_independent = false; g_map.addColour = 2; g_map.placeStick = true; g_stake = 4;
        clearPress = 0; HandleClearSelectionKey(false, false);
        REQUIRE(g_stake == kNoStake && g_map.addColour == 2 && g_map.placeStick);
        g_map.addColour = mapview::kAddSel; g_map.placeStick = false; g_stake = prior;
        api.KeyPressed = nullptr;
    }
    REQUIRE(TestGuestBakeNative(api) == 0);
    REQUIRE(TestRoadGrade(api, fixtureRoot) == 0);
    REQUIRE(TestSplitSafety(api, fixtureRoot) == 0);
    REQUIRE(TestImportSafety(api) == 0);
    puts("PASS RoadGrade, split and import with isolated histories");
    REQUIRE(TestNativeRadialLiveHeight(api, fixtureRoot) == 0);
    REQUIRE(TestNativeUndoSafety(api) == 0);
    puts("PASS radial, native Undo, host share positive and refusal controls");
    REQUIRE(TestPlantReadback(api) == 0);
    REQUIRE(TestMissingPendingNativePick(api) == 0);
    REQUIRE(TestRadialGround(api) == 0);
    REQUIRE(TestRoadCrown() == 0);
    REQUIRE(TestDrawingRefusal(api) == 0);
    // The live readers also consult the step and gap beyond the eight areas.
    auto nativeCase=std::make_unique<NativeCase>(api);
    auto* storage=nativeCase->Bytes();
    auto* areas = reinterpret_cast<Area*>(storage);
    const float heightStep = .02f, minGap = .5f;
    memcpy(storage+0x42c, &heightStep, sizeof heightStep); memcpy(storage+0x448, &minGap, sizeof minGap);
    for (int a = 0; a < 8; ++a) areas[a].next = 1;
    stake::Stick sticks[] = {{0,0,0,0,0,1}, {1,0,3,3,0,2}, {2,0,6,6,0,3}, {3,0,3,3,0,4}};
    areas[0] = CountedFixture(1, 5, uintptr_t(sticks), uintptr_t(sticks + 4), uintptr_t(sticks + 4));
    g_areas = uintptr_t(areas);
    g_atSite = "fixture"; g_atSave = "slot1";
    g_live = true;
    stake::AddArea(g_design, 0, false, sticks, 4);
    REQUIRE(g_design.Stakes() == 4);
    const uint64_t openSig = DesignSig();
    g_design.f[0].closed = true;
    REQUIRE(DesignSig() != openSig);
    g_design.f[0].closed = false;
    g_stake = 0;
    api.version = 5; api.Session = [](int* player) { *player = 1; return 1; };
    staging5::fixture::PublishMockRole(1,1);
    api.KeyPressed = [](const char*, const char* key) { return int(strcmp(key, "loop road") == 0); };
    EditKeys(false, nullptr);
    REQUIRE(!g_loops.on[0] && (strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
    api.KeyPressed = [](const char*, const char* key) { return int(strcmp(key, "loop stick later") == 0); };
    g_loops.on[0] = true; g_loops.ids[0] = {1, 2, 3, 4};
    EditKeys(false, nullptr);
    REQUIRE(g_loops.ids[0] == std::vector<uint32_t>({1, 2, 3, 4}) && (strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
    g_loops = loop::Set(); api.version = 5; api.Session = staging5::fixture::Solo; api.KeyPressed = nullptr;
    staging5::fixture::PublishMockRole(0,0);
    // R1-5: a capture after a completed estimate marks it for a fresh run.
    g_volOn = true; g_volOrigWait = false; g_egOn = true;
    StepVolumes(0);
    REQUIRE(g_volOrigWait);
    g_volOn = false; g_volOrigWait = false; g_egOn = false;
    // R1-2: both free-colour users must bypass locked empty colours and detect exhaustion.
    REQUIRE(FreeColour() == 1);
    g_lockedColours = 1u << 1;
    REQUIRE(FreeColour() == 2);
    g_lockedColours = 0xfe;
    REQUIRE(FreeColour() == -1);
    g_lockedColours = 0;
    // R1-3: both map bend actions report the selected colour's lock.
    g_lockedColours = 1;
    for (auto kind : {mapview::MapEvent::Radius, mapview::MapEvent::Bank}) {
        mapview::MapEvent e; e.kind = kind; e.refs.push_back({0, 1}); e.x = 1;
        MapEdit(e);
        REQUIRE(strstr(g_hud.msg, "locked") && strstr(g_hud.msg, stake::kStickCol[0]));
    }
    g_lockedColours = 0;
    // R1-4: a guest may mark a stretch edited but must not overwrite the host file.
    g_stretches = {{0, 1, 2, 1, "fixture", false, {{1, 999, 0, 0}, {2, 1, 0, 3}}}};
    SaveStretches();
    const std::string rampFile = SaveFile("_ramps.txt");
    auto readRamp = [&]() { std::string v; if (FILE* f = stake::Open(rampFile, "rb")) { char b[512]; size_t n; while ((n = fread(b, 1, sizeof b, f))) v.append(b, n); fclose(f); } return v; };
    const std::string hostRamp = readRamp(); REQUIRE(!hostRamp.empty());
    // Exercise the real worker, atomic replacement and deletion in the isolated fixture.
    REQUIRE(!g_asyncIo.load());
    g_asyncIo = true;
    PutFile(rampFile, "first", false);
    RemoveFile(rampFile);
    PutFile(rampFile, "latest\n", true);
    REQUIRE(g_saveQ.Flush(5000) && readRamp() == "latest\r\n");
    RemoveFile(rampFile);
    REQUIRE(g_saveQ.Flush(5000) && !Exists(rampFile));
    SaveStretches();
    REQUIRE(g_saveQ.Flush(5000) && readRamp() == hostRamp && g_saveQ.TakeFailures().empty());
    // Seed a specific loaded site and use only its fixed, isolated snapshot.
    g_logPath = fixtureRoot + "\\snapshot.log";
    g_logNext = GetTickCount64()+60000;
    SeedInput(g_logPath,"site 'fixture' loaded in 1 ms\n");
    REQUIRE(ReadSite().name=="fixture");
    g_pumpAlive = true;
    LoadEg();
    REQUIRE(g_bigQ.Flush(5000)); EgLoadPoll();
    REQUIRE(g_egReceipt && g_egReceipt->missing);
    eg::Grid grid{0, 0, 1.0, 2, 2, {1, 2, 3, 4}};
    EgSaveAsync(grid);
    grid.y[0] = 99;
    g_volOn = true;
    EgLoadAsync();
    REQUIRE(g_volOrigWait && g_egLoading);
    REQUIRE(g_bigQ.Flush(5000) && g_bigQ.TakeFailures().empty());
    EgLoadPoll();
    REQUIRE(!g_egLoading && g_eg.Result().y.size() == 4 && g_eg.Result().y[0] == 1);
    // W6-3 (REVIEW_W6): Ctrl+L stopping a capture while an async load runs names an earlier snapshot only if one exists
    g_eg.Clear(); g_egLoading = true;
    REQUIRE(strstr(EgStopNote(), "being read back"));
    g_egFile = fixtureRoot + "\\none.dteg";
    REQUIRE(strstr(EgStopNote(), "nothing saved"));
    g_egFile = EgFile(); g_egLoading = false;
    g_volOn = g_volOrigWait = false;
    g_egLoaded = false;
    g_egSaved.reset();
    g_egFile.clear();
    // Reuse the isolated output folder for a real incremental log read.
    g_logPath = fixtureRoot + "\\fixture.log";
    g_logNext = GetTickCount64() + 60000;
    SeedInput(g_logPath, "site 'test' loaded in 1 ms\nsite 'next", false);
    REQUIRE(g_saveQ.Flush(5000));
    PumpOnce();
    REQUIRE(ReadSite().name == "test");
    SeedInput(g_logPath, "' loaded in 2 ms\n", false, true);
    REQUIRE(g_saveQ.Flush(5000));
    PumpOnce();
    REQUIRE(ReadSite().name == "next");
    g_logNext = 0;
    g_pumpAlive = false;
    g_asyncIo = false;
    api.version = 5; api.Session = [](int* player) { *player = 1; return 1; };
    staging5::fixture::PublishMockRole(1,1);
    REQUIRE(stretches::MarkEdited(g_stretches, g_design));
    SaveStretches(); REQUIRE(g_stretches[0].edited && readRamp() == hostRamp);
    api.version = 5; api.Session = staging5::fixture::Solo; g_stretches.clear();
    staging5::fixture::PublishMockRole(0,0);
    // Without the native request API a guest cannot start an action on these paths and
    // writes no radii / bank file; a lone player's (or the host's) still works.
    {
        g_radiiFile = SaveFile("_curve_radii.txt");
        const std::string bankFile = BankFile(g_radiiFile);
        REQUIRE(!g_radiiFile.empty() && !bankFile.empty());
        RemoveFile(g_radiiFile); RemoveFile(bankFile);
        const auto& bendStick = g_design.f[0].pts[1];
        align::Alignment al; al.area = 0; al.feature = 0;
        align::Bend bend; bend.n = bendStick.n; bend.id = bendStick.id; bend.st = align::Ok; bend.R = bend.want = 10; bend.capR = 20;
        bend.pi = bendStick; al.bends.push_back(bend);
        g_align = {al};
        g_radius.clear(); g_bankE.clear();
        size_t sfi = 0, spi = 0; size_t bendIdx = 0;
        while (g_design.At(bendIdx, &sfi, &spi) && !(sfi == 0 && spi == 1)) bendIdx++;
        REQUIRE(sfi == 0 && spi == 1);
        g_stake = bendIdx;
        auto noBend = [&]() { return g_radius.empty() && g_bankE.empty() && !Exists(g_radiiFile) && !Exists(bankFile); };
        api.version = 5; api.Session = [](int* player) { *player = 1; return 1; };
        staging5::fixture::PublishMockRole(1,1);
        g_hud.msg[0] = 0; BendRadiusStep(0, 1, true);
        REQUIRE(noBend() && (strstr(g_hud.msg,"only the host") || strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
        g_hud.msg[0] = 0; EditBendBank(0, 1, 1);
        REQUIRE(noBend() && (strstr(g_hud.msg,"only the host") || strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
        for (int action : {3, 4, 9, 10}) {                     // the radial menu: radius up, bank up, radius down, bank down
            g_hud.msg[0] = 0; EditKeys(false, nullptr, action);
            REQUIRE(noBend() && (strstr(g_hud.msg,"only the host") || strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
        }
        static const char* s_key = nullptr;
        api.KeyPressed = [](const char*, const char* key) { return int(s_key && strcmp(key, s_key) == 0); };
        for (const char* k : {"curve radius up", "curve radius down", "curve bank up", "curve bank down"}) {   // numpad keys
            s_key = k; g_hud.msg[0] = 0; EditKeys(false, nullptr);
            REQUIRE(noBend() && (strstr(g_hud.msg,"only the host") || strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
        }
        for (const char* k : {"curve bank up", "curve bank down"}) {
            s_key = k; g_hud.msg[0] = 0; EditKeys(false, nullptr, 0, true);
            REQUIRE(noBend() && !g_hud.msg[0]);
        }
        s_key = nullptr; api.KeyPressed = nullptr;
        for (auto kind : {mapview::MapEvent::Radius, mapview::MapEvent::Bank}) {   // the map's selection panel
            mapview::MapEvent e; e.kind = kind; e.refs.push_back({0, bendStick.id}); e.x = 1;
            g_hud.msg[0] = 0; MapEdit(e);
            REQUIRE(noBend() && (strstr(g_hud.msg,"only the host") || strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
        }
        g_radius[12345] = 9; g_bankE[12345] = 2;                // the writers themselves never write a guest's file
        SaveRadii(); SaveBank();
        REQUIRE(!Exists(g_radiiFile) && !Exists(bankFile));
        g_radius.clear(); g_bankE.clear();
        api.version = 5; api.Session = staging5::fixture::Solo;                // alone: both steps apply and are saved
        staging5::fixture::PublishMockRole(0,0);
        BendRadiusStep(0, 1, true);
        REQUIRE(g_radius.size() == 1 && g_radius.begin()->second == 12 && Exists(g_radiiFile));
        l10n::Line value{};
        // Simulate the alignment rebuild after the step and then a shorter neighbouring leg.
        auto& fitted = g_align[0].bends[0];
        fitted.R = fitted.want = g_radius.begin()->second;
        REQUIRE(RadialValue(1, 0, 1, value) && value.text == "Radius  12.00 m  (limit 20.00 m)");
        fitted.st = align::Reduced;
        fitted.R = fitted.capR = 10;
        REQUIRE(RadialValue(1, 0, 1, value) && value.text == "Radius  10.00 m  (limit)");
        g_align[0].bends[0] = bend;
        EditBendBank(0, 1, 1);
        REQUIRE(g_bankE.size() == 1 && Exists(bankFile));
        EditBendBank(0, 1, 1); EditBendBank(0, 1, 1);
        REQUIRE(strstr(g_hud.msg, "outside edge +7.9 cm, inside -7.9 cm") != nullptr);
        mapview::MapEvent bankInput{mapview::MapEvent::SetBank};
        bankInput.refs.push_back({0, bendStick.id});
        readout::bankPercent=true;
        bankInput.slopePercent=true; bankInput.value="6"; MapEdit(bankInput);
        REQUIRE(g_bankE.begin()->second==6 && strstr(g_hud.msg,"6.0%"));
        REQUIRE(RadialValue(2,0,1,value) && value.text=="Bank  6.0%");
        bankInput.value="100.01"; MapEdit(bankInput);
        REQUIRE(g_bankE.begin()->second==6);
        readout::bankPercent=false; bankInput.slopePercent=false;
        bankInput.value = "30";
        MapEdit(bankInput);
        REQUIRE(std::fabs(g_bankE.begin()->second - 100.0 / std::sqrt(3.0)) < 1e-9);
        REQUIRE(RadialValue(2, 0, 1, value) && value.text == "Bank  30.0\xC2\xB0");
        // #42: a short approach caps the radial value even between half-metre steps.
        g_bank.resize(1);
        auto& el = g_bank[0].el;
        el = {bank::El{}, bank::El{}};
        el[0].len = 1.25; el[0].endBend = 0;
        el[1].len = 10; el[1].by = 1;
        const auto key = BendKey(0, 0, bendStick);
        SetGradeChoice(key, {1.0});
        EditGradeBreak(0, 1, 1);
        REQUIRE(GradeSetting(key) == 1.25);
        EditGradeBreak(0, 1, 1);
        REQUIRE(GradeSetting(key) == 1.25 && strstr(g_hud.msg, "maximum"));
        REQUIRE(RadialValue(3, 0, 1, value) && value.text == "Grade break  1.25 m");
        REQUIRE(!RadialValue(3, 0, 0, value) && strstr(g_hud.msg, "maximum"));
        EditGradeBreak(0, 1, -1);
        REQUIRE(GradeSetting(key) == 1.0);
        // Flower Hill, a short straight. Rounding its length to six decimal
        // places used to create another S&D edit for every notch at the cap.
        const double shortLeg = .76190483491269;
        el[0].len = shortLeg;
        SetGradeChoice(key, {1.0});
        g_hud.msg[0] = 0;
        EditGradeBreak(0, 1, 1);
        REQUIRE(GradeSetting(key) == 1.0 && strstr(g_hud.msg, "maximum"));
        g_independent = true;
        auto& grade = g_design.f[0].pts[1].grade;
        const double priorGrade = grade;
        grade = g_align[0].bends[0].pi.grade = .261905;
        mapview::MapEvent gradeEdit;
        REQUIRE(ProjectGradeStep(0, 1, true, gradeEdit) && gradeEdit.kind == mapview::MapEvent::SetGrade);
        double length = -1;
        REQUIRE(mapview::ParseRange(gradeEdit.value.c_str(), length, 0, 30) && length == shortLeg);
        for (double saved : {shortLeg, .761905, 3.0}) {
            grade = g_align[0].bends[0].pi.grade = saved;
            g_hud.msg[0] = 0;
            REQUIRE(!ProjectGradeStep(0, 1, true, gradeEdit) && strstr(g_hud.msg, "maximum"));
            REQUIRE(RadialValue(3, 0, 1, value) && value.text == "Grade break  0.76 m");
        }
        REQUIRE(ProjectGradeStep(0, 1, false, gradeEdit) && gradeEdit.kind == mapview::MapEvent::SetGrade);
        REQUIRE(mapview::ParseRange(gradeEdit.value.c_str(), length, 0, 30) && length == .5);
        grade = g_align[0].bends[0].pi.grade = 0;
        REQUIRE(ProjectGradeStep(0, 1, false, gradeEdit) && gradeEdit.kind == mapview::MapEvent::AutoGrade);
        grade = g_align[0].bends[0].pi.grade = priorGrade;
        g_independent = false;
        SetGradeChoice(key, {}); g_bank.clear();
        g_importBusy = true;                                   // mid import: refused like every other edit
        BendRadiusStep(0, 1, true);
        REQUIRE(g_radius.begin()->second == 12 && strstr(g_hud.msg, "imported") != nullptr);
        g_importBusy = false;
        RemoveFile(g_radiiFile); RemoveFile(bankFile);
        g_align.clear(); g_radius.clear(); g_bankE.clear(); g_radiiFile.clear(); g_stake = 0;
    }
    // W6-1 (REVIEW_W6): a guest's SaveLoops writes no <save>_loops.txt, sync or through the worker, as SaveRadii /
    // SaveBank / SaveLocks / SaveStretches; BuildAlignments (loop::Sync) and DesignSig call it with no guest edit.
    {
        g_radiiFile = SaveFile("_curve_radii.txt");
        const std::string loops = LoopsFile(g_radiiFile);
        REQUIRE(!loops.empty());
        RemoveFile(loops);
        api.version = 5; api.Session = [](int* player) { *player = 1; return 1; };
        staging5::fixture::PublishMockRole(1,1);
        g_loops.on[0] = true; g_loops.ids[0] = {1, 2, 3};
        SaveLoops();
        REQUIRE(!Exists(loops));
        g_asyncIo = true;
        SaveLoops();
        REQUIRE(g_saveQ.Flush(5000) && !Exists(loops));
        g_asyncIo = false;
        api.version = 5; api.Session = staging5::fixture::Solo;                // alone: written
        staging5::fixture::PublishMockRole(0,0);
        SaveLoops();
        REQUIRE(Exists(loops));
        RemoveFile(loops);
        g_loops = loop::Set(); g_radiiFile.clear();
    }
    // W6-2 (REVIEW_W6): a colour locked on the map before the log names the site survives LoadRadii (held, as radii
    // are) and is written to the save's _locks.txt once the file is known; the same on a new game.
    {
        ResetRadii();                                          // a new site, its name not in the log yet
        mapview::MapEvent e; e.kind = mapview::MapEvent::LockColour; e.area = 2;
        MapEdit(e);
        REQUIRE(Locked(2));
        LoadRadii("fixture", "lockslot");                     // the log names the site and the save (no _locks.txt yet)
        const std::string locks = SaveFile("_locks.txt");
        REQUIRE(Locked(2) && Exists(locks));
        RemoveFile(locks);
        ResetRadii();
        MapEdit(e);                                            // a new game (no save yet)
        LoadRadii("fixture", "");
        REQUIRE(Locked(2));
        RemoveFile(SaveFile("_locks.txt"));
        ResetRadii();
        g_atSite = "fixture"; g_atSave = "slot1";
    }
    // 6.6D #2: a guest reads no _locks.txt (an earlier solo / host session's on this PC); the host does
    {
        g_lockedColours = 1u << 3; SaveLocks(); g_lockedColours = 0;
        const std::string locks = SaveFile("_locks.txt");
        REQUIRE(Exists(locks));
        api.version = 5; api.Session = [](int* player) { *player = 1; return 1; };
        staging5::fixture::PublishMockRole(1,1);
        LoadLocks();
        REQUIRE(!Locked(3));
        api.version = 5; api.Session = staging5::fixture::Solo;
        staging5::fixture::PublishMockRole(0,0);
        LoadLocks();
        REQUIRE(Locked(3));
        RemoveFile(locks); g_lockedColours = 0;
    }
    // W6-6 (REVIEW_W6): another save opened while the save queue is busy waits for it, but at most kLoadWaitMs
    REQUIRE(!HoldLoad(false, 1000));
    REQUIRE(HoldLoad(true, 1000) && HoldLoad(true, 1000 + kLoadWaitMs - 1));
    g_hud.msg[0] = 0;
    REQUIRE(!HoldLoad(true, 1000 + kLoadWaitMs) && strstr(g_hud.msg, "anyway"));
    REQUIRE(HoldLoad(true, 9000000) && !HoldLoad(false, 9000001) && HoldLoad(true, 9000002));   // a new wait each time
    HoldLoad(false, 0);
    // W6-8 (REVIEW_W6): two worker notes in one frame are both toasted (the second used to replace the first)
    {
        SayPending();                                          // the snapshot save's note from earlier
        static int s_toasts = 0;
        api.Toast = [](const char*) { s_toasts++; };
        SayLater("Survey written"); SayLater("Original ground saved");
        SayPending();
        REQUIRE(s_toasts == 2 && strstr(g_hud.msg, "Original ground saved"));
        SayPending();
        REQUIRE(s_toasts == 2);
        api.Toast = [](const char*) {};
    }
    // 6.6A: a ramp with one end marked names the map's real shortcut, Ctrl+Shift+click (Ctrl+click is multi-select)
    ramp::Clear(g_map.ramp); ramp::Put(g_map.ramp, 0, 1, false);
    g_map.site = (uint64_t)g_site;
    REQUIRE(RampRange(g_design.f[0], 'R') && strstr(g_hud.msg, "Ctrl+Shift+click") != nullptr);
    ramp::Clear(g_map.ramp);
    api.Setting = [](const char*, const char*, char*, int) { return 0; };
    // R1-1: an import touching a locked colour must refuse before planning any pulls or plants.
    g_imp.sticks = {stake::ShareStick{}, stake::ShareStick{}};
    g_imp.sticks[1].colour = 1;
    g_lockedColours = 1;
    StartImport();
    REQUIRE(!g_importBusy && g_impOps.empty() && strstr(g_hud.msg, stake::kStickCol[0]));
    g_lockedColours = 0; g_imp.sticks.clear();
    ramp::Put(g_map.ramp, 0, 1, false); ramp::Put(g_map.ramp, 0, 4, true);
    stake::P q{}; q.id = 1;
    g_radius[BendKey(0, 0, q)] = 8;
    g_bankE[BendKey(0, 0, q)] = 0;
    const Was w = Removed(0, 0, sticks[0]);
    REQUIRE(w.from && !w.to && w.radius == 8 && w.bank == 0);
    RestoreBend(w, 7);
    REQUIRE(g_map.ramp.from == 7 && g_map.ramp.to == 4);
    REQUIRE(ChosenR(0, 0, q) == 0 && ChosenBank(0, 0, q) == -1);
    q.id = 7;
    REQUIRE(ChosenR(0, 0, q) == 8 && ChosenBank(0, 0, q) == 0);
    ramp::Put(g_map.ramp, 0, 1, false);
    evidence::Configure(true, argv[1], kModVersion, "fixture", "fixture", SURVEY_COMMIT);
    // R1-1 height: NaN levels to the first stick; infinity is refused.
    ChangeHeights({{0, 1}, {0, 2}}, true, std::numeric_limits<double>::quiet_NaN());
    REQUIRE(sticks[1].mark == sticks[0].mark);
    Undo();
    ChangeHeights({{0, 1}, {0, 2}}, true, std::numeric_limits<double>::infinity());
    REQUIRE(sticks[1].mark == 3);
    session::record = true;
    REQUIRE(RampRange(g_design.f[0], 'R'));
    REQUIRE(!session::ramped && sticks[1].mark == 3 && sticks[2].mark == 6);
    REQUIRE(RampRange(g_design.f[0], 'R'));
    REQUIRE(session::ramped && std::fabs(sticks[1].mark - 1) < 0.001 && std::fabs(sticks[2].mark - 2) < 0.001);
    // R1-3c: a locked step is refused atomically, then succeeds after unlock.
    const size_t undoBefore = g_undo.Size(), redoBefore = g_redo.Size();
    g_lockedColours = 1; Undo();
    REQUIRE(g_undo.Size() == undoBefore && g_redo.Size() == redoBefore && sticks[1].mark == 1 && strstr(g_hud.msg, stake::kStickCol[0]));
    g_lockedColours = 0; Undo();
    REQUIRE(session::undone && sticks[1].mark == 3 && sticks[2].mark == 6);
    session::ramped = false;
    ramp::Put(g_map.ramp, 0, 4, false); ramp::Put(g_map.ramp, 0, 1, true);
    REQUIRE(RampRange(g_design.f[0], 'R'));
    if (!session::ramped) REQUIRE(RampRange(g_design.f[0], 'R'));
    REQUIRE(session::ramped);
    Undo();
    {
        const size_t before = g_undo.Size(), redo = g_redo.Size();
        static int movePolls = 0;
        api.KeyPressed = [](const char*, const char* name) { return int(!strcmp(name,"move stake here") && ++movePolls == 1); };
        double position[] = {44.856,9.62,145.387};
        g_nativeSticks = true;
        const auto originalSelection = g_stake;
        g_stake = 3;
        EditKeys(true,position,0,false,g_nativeSticks && !g_mapOpen);
        g_nativeSticks = false;
        EditKeys(true,position);
        REQUIRE(movePolls == 2 && sticks[3].x == 3 && sticks[3].z == 0);
        g_stake = originalSelection;
        api.KeyPressed = nullptr;
        REQUIRE(!MoveStick(0, 1, 1.000000001, 0, NAN, 2));
        REQUIRE(g_undo.Size() == before && g_redo.Size() == redo);
        REQUIRE(strstr(g_hud.msg, "Already there"));
        radial::MovePlan preview;
        stake::Feature road;
        road.pts = {{18,156,9.62,1,1},{106,156,9.62,2,2},{106,114,9.62,3,3},{18,114,9.62,4,4}};
        road.closed = true;
        preview.Update(road,3,44.856,145.387,false);
        REQUIRE(road.pts[3].x == 18 && preview.after[3].x == 44.856 && preview.order.empty());
        road.closed = false;
        preview.Update(road,3,44.856,145.387,true);
        REQUIRE(preview.order == stake::GameRoadOrder(preview.after));
        road.pts[1].x = 33;
        preview.Update(road,3,44.856,145.387,true);
        REQUIRE(preview.after[1].x == 33 && preview.order == stake::GameRoadOrder(preview.after));
        // The wheel's gold target may differ from the stake on the slip.
        g_stake = 0;
        g_fpTarget = {0,4}; g_fpOpen = g_fpPreviewed = true;
        g_fpHold.wheelSector = fpselect::moveSector; g_fpPlan = preview;
        evidence::Object shot;
        AddRadialSnapshot(shot);
        const auto json = shot.Json();
        REQUIRE(json.find("\"selected_ref\":{\"area\":0,\"id\":1}") != std::string::npos);
        REQUIRE(json.find("\"sector\":5,\"page\":0,\"area\":0,\"id\":4") != std::string::npos);
        REQUIRE(json.find("\"move_x\"") != std::string::npos && json.find("\"automatic\":true") != std::string::npos);
        g_fpOpen = false;
        evidence::Object closed;
        AddRadialSnapshot(closed);
        REQUIRE(closed.Json().find("\"radial\":{\"open\":false}") != std::string::npos);
        g_fpPreviewed = false; g_fpHold = {}; g_fpTarget = {-1,0}; g_fpPlan = {};
        g_stake = originalSelection;
    }
    REQUIRE(MoveStick(0, 1, 1, 0, 5, 2));
    REQUIRE(g_pickArea == 0 && g_pickId == 2);
    // R2 #28: a deleted stick's undo entry carries its colour's mode (road here; a pad colour: 0)
    REQUIRE(Deleted(0, 0, sticks[0]).road == 1);
    {
        stake::Design keep = g_design; g_design = stake::Design();
        stake::AddArea(g_design, 3, true, sticks, 4);
        REQUIRE(Deleted(3, 0, sticks[0]).road == 0 && Deleted(5, 0, sticks[0]).road == -1);
        g_design = keep;
    }
    // A guest without a native request API must not get a false success.
    api.version = 5;
    api.Session = [](int* player) { *player = 1; return 1; };
    staging5::fixture::PublishMockRole(1,1);
    REQUIRE(!ApplyTypedHeight(0, 3, 3, sticks[2].mark) && (strstr(g_hud.msg,"Guest edit needs") || strstr(g_hud.msg,"player slot")));
    api.version = 5; api.Session = staging5::fixture::Solo;
    staging5::fixture::PublishMockRole(0,0);
    // R2 #5: a typed height on a locked colour is refused, and no success line overwrites the refusal
    g_lockedColours = 1;
    REQUIRE(!ApplyTypedHeight(0, 3, 3, 9.0) && sticks[2].mark != 9.0f && strstr(g_hud.msg, "refused") != nullptr);
    g_lockedColours = 0;
    REQUIRE(ApplyTypedHeight(0, 3, 3, 9.0) && std::fabs(sticks[2].mark - 9.0f) < 0.011 && strstr(g_hud.msg, "R3: 9.00") != nullptr);
    Undo();
    for (int i = 0; i < 400; ++i) MeasureSession(16, .01, .02);
    CapturePlaytest();
    // A native pull between Move and Undo must not be described as restored.
    session::record = false;
    REQUIRE(MoveStick(0, 3, 44.856, 145.387, NAN, 4));
    areas[0].e = 3;
    Undo();
    REQUIRE(strstr(g_hud.msg, "Cannot undo") && strstr(g_hud.msg, "missing") && strstr(g_hud.msg, "Skipped"));
    // A later group operation can partially succeed. Redo may only cover
    // the surviving post and must not claim to repeat both changes.
    auto previous = sticks[0]; previous.mark -= 0.02f; --previous.steps;
    REQUIRE(stake::StickOk(previous, areas[0].next));
    g_undo.Push({Was{0, 0, previous}, Was{0, 3, sticks[3]}}, "Height 2 sticks (Red)");
    Undo();
    REQUIRE(strstr(g_hud.msg, "Partial undo") && strstr(g_hud.msg, "Applied 1 of 2") && sticks[0].mark == previous.mark);
    REQUIRE(g_redo.TopLabel() == "part of Height 2 sticks (Red)");
    Redo();
    REQUIRE(strstr(g_hud.msg, "Redone part of Height 2 sticks (Red)") && sticks[0].mark != previous.mark);
    session::record = true;
    ResetDesign();
    REQUIRE(!g_live && !g_areas && !g_design.Stakes() && g_undo.Empty() && !ramp::Any(g_map.ramp));
    REQUIRE(g_pickArea == -1 && !contour::active.load());
    REQUIRE(evidence::Flush() && !evidence::Dropped());
    // Keep the counted storage valid for later owner-transition cases. No
    // authority is carried from these direct edits into the save/log cases.
    auto retainedStorage=std::move(nativeCase->image);
    nativeCase.reset();
    // Use the real log reader and project editor without touching a game installation.
    session::record = false;
    api.Setting = [](const char*, const char* key, char* out, int n) {
        return !strcmp(key, "output folder") ? snprintf(out, n, "%s", fixtureRoot.c_str()) : 0;
    };
    api.version = 5;
    static bool online = false, shortcut = false;
    static int sessionPlayer = 0;
    api.Session = [](int* player) { if (player) *player = sessionPlayer; return int(online); };
    staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    {
        // The site and guest role stay the same as the join assigns a real number.
        online = true;
        NativeCase ownersCase(api);
        api.Session=[](int* p){if (p) *p=sessionPlayer; return int(online);};
        auto ownersFrame = [&] {
            staging5::fixture::PublishMockRole(int(online),sessionPlayer);
            mpown::Frame(&api, MOD, 1, false);
        };
        sessionPlayer = -123456;
        ownersFrame();
        REQUIRE(mpown::g_online && !mpown::g_host && !mpown::g_on && mpown::g_player == -1);
        sessionPlayer = 4;
        ownersFrame();
        REQUIRE(mpown::g_player == 4 && !mpown::g_host && !mpown::g_on);
        REQUIRE(!mpown::GuestSnapshot());
        mpown::g_from = "example_owners.txt";
        mpown::g_table.on = true;
        mpown::g_table.mask[1] = 1u << 4;
        const char* legend = mpown::Legend(1);
        REQUIRE(mpown::GuestSnapshot() && legend && strstr(legend, "snapshot"));
        owners::Table live;
        live.on=true; live.mask[1]=1u<<7;
        REQUIRE(mpown::LiveRules(owners::Serialise(live)) && mpown::HasLiveRules());
        REQUIRE(Guest() && CurrentToolAccess().EditPoints(false)==ToolAccess::kGuestStakeRequests);
        REQUIRE(strstr(mpown::Legend(1),"7") && mpown::g_table.mask[1]==(1u<<4));
        REQUIRE(!mpown::LiveRules("invalid") && !mpown::HasLiveRules());
        REQUIRE(strstr(mpown::Legend(1),"snapshot"));
        sessionPlayer = 7;
        ownersFrame();
        REQUIRE(mpown::g_player == 7 && !mpown::g_host && !mpown::g_on);
        REQUIRE(mpown::LiveRules(owners::Serialise(live)) && Guest()); // native permission only
        mpown::LiveRules("");
        mpown::g_err = "invalid colour"; // a damaged copy still limits this guest
        REQUIRE(mpown::GuestSnapshot() && strstr(mpown::Legend(1),"snapshot"));
        sessionPlayer = owners::kMaxPlayer + 1;
        ownersFrame();
        REQUIRE(mpown::g_player == -1 && !mpown::g_host && !mpown::g_on);
        sessionPlayer = 0;
        ownersFrame();
        REQUIRE(mpown::g_host && !mpown::GuestSnapshot() && !mpown::g_on);
        REQUIRE(!Guest() && CurrentToolAccess().EditPoints(false));
        const auto readSession = api.Session;
        api.Session = [](int*) { return 1; }; // online but the loader did not supply an ID
        staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        ownersFrame();
        REQUIRE(Guest() && !CurrentToolAccess().LocalColours());
        REQUIRE(mpown::g_player == -1 && !mpown::g_host && !mpown::g_on);
        api.Session = readSession;
        staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        online = false;
        mpown::Frame(&api, MOD, 0, false);
        REQUIRE(!mpown::g_online && !mpown::g_host && !mpown::g_player && !mpown::Legend(1));
    }
    api.KeyPressed = [](const char*, const char* key) { return int(shortcut && !strcmp(key, "independent design")); };
    using Choice = mapview::SourceChoice;
    int run = 0;
    // Provide only the new observation. FollowSave owns the actual binding.
    auto projectInputs=std::make_unique<staging5::fixture::ScopedInputs>();
    const auto priorSite=std::exchange(g_site,uintptr_t(retainedStorage.data()));
    auto load = [&](const std::string& name, bool earlyMap = false, bool newGame = false) {
        ResetDesign(); ResetRadii();
        g_logNext = GetTickCount64() + 60000;
        g_logPath = fixtureRoot + "\\run.fixture." + std::to_string(++run) + ".log";
        std::string log = name.empty() ? "" : "save: loaded from x/saves/" + name + ".save\n";
        SeedInput(g_logPath, log + "site 'Sample' loaded in 1 ms\n", false);
        staging5::fixture::observed={g_site,g_site,uint64_t(run),"sample",newGame ? "~unsaved" : name,newGame};
        WitnessLoad(log.size());
        dtg::tickSite=g_site;
        dtg::capabilities.session=dtg::capabilities.stakeWrite=true;
        staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        g_mapOpen = earlyMap; // save detection can lag behind the player's first Ctrl+M
        FollowSave();
        staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        // Only a live gesture delays restoration. An idle map can switch sources.
        g_map.drag.on = earlyMap;
        ProjectKey(0);
        g_map.drag.on = false;
    };
    load("",false,true);
    REQUIRE(g_atSite == "sample" && !g_independent);
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent && !g_sourceDraft.empty());
    REQUIRE(!strcmp(ProjectStatus(), "Session only"));
    auto& p = g_editor.project;
    p.Create(0, false).pts = {{10, 15, 7, 0, p.nextId++}, {12, 24, 8, 0, p.nextId++}};
    std::string err;
    REQUIRE(StoreProject(p, err));
    REQUIRE(!strcmp(ProjectStatus(), "Draft"));
    {
        // Simulate the verified site's timer fields without advancing wall time.
        std::vector<unsigned char> memory(0x174BC + sizeof(int));
        const uintptr_t site = uintptr_t(memory.data());
        float hz = 60.f;
        char text[64];
        auto label = [&](int tick, float minutes, bool map = false) {
            memcpy(memory.data() + 0x2C94, &minutes, sizeof minutes);
            memcpy(memory.data() + 0x174BC, &tick, sizeof tick);
            return std::string(DraftStatus(site, text, map));
        };
        REQUIRE(label(0, 5) == "Awaiting autosave");
        dtg::g_autosaveHz = uintptr_t(&hz);
        REQUIRE(label(0, 5) == "Autosave in 5:00");
        REQUIRE(label(59, 5) == "Autosave in 5:00");
        REQUIRE(label(60, 5, true) == "Draft - first autosave in 4:59");
        REQUIRE(label(17999, 5) == "Autosave in 0:01");
        REQUIRE(label(18000, 5) == "Awaiting autosave");
        REQUIRE(label(18001, 5, true) == "Draft - awaiting game autosave");
        REQUIRE(g_atSave.empty() && !strcmp(ProjectStatus(), "Draft"));
        hz = 30.f;
        REQUIRE(label(30, 1.5f) == "Autosave in 1:29");
        REQUIRE(label(30, 0) == "Awaiting autosave");
        REQUIRE(label(-1, 5) == "Awaiting autosave");
        g_atSave = "occupied";
        REQUIRE(label(30, 5) == "Unlinked draft");
        REQUIRE(label(30, 5, true) == "Unlinked draft - may not reopen");
        g_atSave.clear();
        dtg::g_autosaveHz = 0;
    }
    const auto bytes = independent::Encode(p);
    SeedInput(g_logPath, "save: wrote x/saves/first.save at tick 30\nmain menu\n", true, true);
    load("first");
    REQUIRE(g_independent && !g_follow && independent::Encode(p) == bytes);
    REQUIRE(!strcmp(ProjectStatus(), "Saved project"));
    REQUIRE(ActiveUndoDepth() == 0);
    g_editor.undo.push_back(p);
    REQUIRE(ActiveUndoDepth() == 1 && g_undo.Empty());
    g_editor.undo.clear();
    const auto source = W(SaveFile(project_draft::SourceSuffix));
    REQUIRE(project_draft::WantsPoints(source));
    load("first", true);
    REQUIRE(!g_independent && !g_projectLoaded && g_restorePoints);
    g_mapOpen = false; g_typing = true; ProjectKey(0);
    REQUIRE(!g_independent && g_restorePoints);
    g_typing = false; g_importBusy = true; ProjectKey(0);
    REQUIRE(!g_independent && g_restorePoints);
    g_importBusy = false; ProjectKey(0);
    REQUIRE(g_independent && !g_restorePoints && independent::Encode(p) == bytes);
    load("first", true);
    g_mapOpen = false; g_sourceClick = Choice::Configured; ProjectKey(0);
    REQUIRE(!g_independent && !g_restorePoints && !project_draft::WantsPoints(source));
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent && project_draft::WantsPoints(source));
    g_mapOpen = true;
    {
        const bool from = g_fromSticks, curves = g_curves;
        g_fromSticks = g_curves = true;
        g_stake = 0; RefreshGeometry();
        l10n::Line radialValue{};
        REQUIRE(!RadialValue(1,0,0,radialValue) && !RadialValue(2,0,0,radialValue));
        REQUIRE(!RadialBendTarget(0,p.features[0].pts.size()-1));
        REQUIRE(MapInView());
        EditKeys(false, nullptr, 1);
        mapview::MapEvent raise{mapview::MapEvent::Heights};
        raise.refs = {{0,p.features[0].pts.front().id}}; raise.y = 1;
        MapEdit(raise);
        REQUIRE(independent::Encode(p)==bytes && g_editor.undo.empty());
        // Planning is temporary and pinned to a specific project surface.
        const auto* selected = ProjectRoad();
        REQUIRE(selected && !g_pass.source);
        {
            // Select a pad by its point with no fitted road or curves required.
            const size_t first=g_design.Stakes(), index=g_design.f.size();
            auto& pad=g_design.f.emplace_back();
            pad.area=37; pad.elementId=91; pad.pad=true;
            pad.pts={{0,0,3},{5,0,3},{10,0,3}};
            stake::ShapePad(pad);
            g_curves=false; g_stake=first;
            REQUIRE(!SelectedTrackingTarget().error.empty());
            pad.pts[2].z=5;
            stake::ShapePad(pad);
            const auto chosen=SelectedTrackingTarget();
            REQUIRE(chosen.error.empty() && !chosen.road && chosen.feature==index);
            auto run=std::make_shared<trial::Run>(chosen.Snapshot());
            REQUIRE(run->project && run->directPad && run->Area()==37 && run->Feature()==index);
            REQUIRE(!run->pad && !run->fork && !run->tipAllowance && !run->workingOffset);
            g_pass.source=std::make_shared<trial::Run>(ProjectRun(*selected));
            REQUIRE(SelectedTrackingTarget().error.find("Passes")!=std::string::npos);
            g_pass.source.reset();
            auto session=std::make_shared<contour::Session>(run,contour::Driver::Dozer,100);
            g_trackingElement=TrackingElement();
            g_follow=true;
            contour::active.store(session);
            ++g_stake;
            CheckTrackingTarget();
            REQUIRE(g_trackingElement==91 && session->stopped==contour::Stop::None);
            g_stake=0;
            CheckTrackingTarget();
            REQUIRE(session->stopped==contour::Stop::Target);
            StopContour();
            g_design.f.pop_back();
            REQUIRE(!SelectedTrackingTarget().error.empty());
            g_curves=true;
            REQUIRE(SelectedTrackingTarget().road==selected && SelectedTrackingTarget().error.empty());
        }
        auto tracking=std::make_shared<contour::Session>(std::make_shared<trial::Run>(ProjectRun(*selected)),
            contour::Driver::Dozer,100);
        tracking->coverageDeadlineMs = GetTickCount64() + contour::coverageWaitMs;
        g_trackingElement=TrackingElement();
        g_follow=true;
        contour::active.store(tracking);
        CheckTrackingTarget();
        REQUIRE(tracking->stopped==contour::Stop::None);
        g_stake=kNoStake;
        CheckTrackingTarget();
        REQUIRE(tracking->stopped==contour::Stop::Target && !tracking->HasSample());
        StopContour();
        g_stake=0;
        g_pass.source = std::make_shared<trial::Run>(ProjectRun(*selected));
        g_pass.revision = g_geomRev;
        g_pass.element = g_design.f[selected->feature].elementId;
        auto& scan = g_pass.scan;
        while (!scan.done && !scan.failed)
            scan.Advance(*g_pass.source,[](float,float,float* y){ *y = 50; return true; });
        REQUIRE(g_pass.Ready() && g_pass.Matches(*selected));
        auto crossing = *selected;
        ++crossing.feature;
        REQUIRE(!g_pass.Matches(crossing));
        REQUIRE(g_pass.plan.Start(.5,scan.maxCut));
        g_pass.plan.Step(1);
        REQUIRE(independent::Encode(p)==bytes && g_editor.undo.empty());
        ++g_geomRev;
        REQUIRE(!g_pass.Ready() && !g_pass.Matches(*selected));
        mapview::MapEvent preview{mapview::MapEvent::PreviewGameBake};
        preview.elementId = p.features[0].elementId;
        auto section=preview;
        section.roadSection=true;
        section.refs={{0,p.features[0].pts.back().id},{0,UINT32_MAX}};
        MapEdit(section);
        REQUIRE(!g_map.gameBake && g_independent && g_editor.undo.empty());
        section.refs.back().id=p.features[0].pts.front().id;
        MapEdit(section);
        REQUIRE(g_map.gameBake && g_map.gameBake->roadSection && !g_map.gameBake->road &&
                !g_map.gameBake->coverage.empty() && g_map.gameBake->name.ends_with("#1 to #2"));
        ProjectKey(0);
        REQUIRE(g_independent && g_map.gameBake && g_map.gameBake->roadSection);
        g_sourceClick=Choice::Configured; ProjectKey(0);
        REQUIRE(!g_independent && !g_map.gameBake);
        g_sourceClick=Choice::Points; ProjectKey(0);
        REQUIRE(g_independent && !g_map.gameBake && independent::Encode(p)==bytes);
        RefreshGeometry();
        MapEdit(preview);
        REQUIRE(g_map.gameBake && g_map.gameBake->pts.size()>=4 && g_independent);
        ProjectKey(0);
        REQUIRE(g_independent && g_map.gameBake && g_map.gameBake->elementId==preview.elementId);
        g_sourceClick=Choice::Configured; ProjectKey(0,true);
        REQUIRE(!g_independent && !g_pass.source && g_map.gameBake && g_map.gameBake->elementId==preview.elementId);
        REQUIRE(independent::Encode(p)==bytes && g_editor.undo.empty());
        g_sourceClick = Choice::Points; ProjectKey(0);
        REQUIRE(g_independent && !g_map.gameBake && independent::Encode(p)==bytes);
        g_fromSticks = from; g_curves = curves;
    }
    g_map.drag.on = true;
    g_sourceClick = Choice::Configured; ProjectKey(0);
    REQUIRE(g_independent && project_draft::WantsPoints(source));
    g_map.drag.on = false;
    g_sourceClick = Choice::Configured; ProjectKey(0);
    REQUIRE(!g_independent && !project_draft::WantsPoints(source));
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent && project_draft::WantsPoints(source));
    g_mapOpen = false;
    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer); ProjectKey(0);
    REQUIRE(!g_independent && project_draft::WantsPoints(source));
    load("first");
    REQUIRE(!g_independent && !g_projectLoaded);
    // Continuing a real Flower Hill save can identify the slot before the
    // loader reports solo. The log doesn't need to change a second time.
    REQUIRE(!g_saveSolo && !g_restorePoints);
    const auto earlyChoice = FileHashRaw(SaveFile(project_draft::SourceSuffix));
    const auto earlyProject = FileHashRaw(SaveFile("_points.sdpoints"));
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(!g_independent && !g_projectLoaded);
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    FollowSave(); ProjectKey(0);
    REQUIRE(g_saveSolo && g_independent && g_projectLoaded && independent::Encode(p) == bytes);
    REQUIRE(g_saveWrites.next && !g_restorePoints && !g_follow);
    REQUIRE(FileHashRaw(SaveFile(project_draft::SourceSuffix)) == earlyChoice);
    REQUIRE(FileHashRaw(SaveFile("_points.sdpoints")) == earlyProject);
    g_sourceClick = Choice::Configured; ProjectKey(0);
    REQUIRE(!g_independent && !project_draft::WantsPoints(source));
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent && project_draft::WantsPoints(source));
    // A partial line and a different slot cannot attach the old project.
    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer); load("first"); online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    SeedInput(g_logPath, "save: loaded from x/saves/other.save", true, true);
    FollowSave(); ProjectKey(0);
    REQUIRE(!g_saveSolo && !g_independent && !g_projectLoaded);
    REQUIRE(!PrepareNativeMutation());
    SeedInput(g_logPath, "\n", true, true);
    g_nextSoloCheck = 0;
    FollowSave(); ProjectKey(0);
    REQUIRE(!g_saveSolo && !g_independent && !g_projectLoaded);
    REQUIRE(FileHashRaw(SaveFile("_points.sdpoints")) == earlyProject);
    // Another load of the same name is also a different project context.
    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer); load("first"); online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    SeedInput(g_logPath, "site 'Sample' loaded in 2 ms\n", true, true);
    FollowSave(); ProjectKey(0);
    REQUIRE(!g_saveSolo && !g_independent && !g_projectLoaded);
    puts("delayed solo confirmation, partial log, different save and load boundary: ok");
    load("other");
    REQUIRE(!g_independent && !g_projectLoaded);
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent && !strcmp(ProjectStatus(), "New project") && ActiveUndoDepth() == 0);
    g_sourceClick = Choice::Configured; ProjectKey(0);
    REQUIRE(!g_independent && ActiveUndoDepth() == g_undo.Size());
    const auto legacy = SaveFile("_points.sdpoints");
    SeedInput(legacy, "SDPROJECT 1 3 1\nroad 7 0 2 0 0 \"\"\np 1 0 0 1 0 -1 -1 -1\np 2 1 0 1 0 -1 -1 -1\nend\n", false);
    const auto original = FileHashRaw(legacy);
    load("other");
    REQUIRE(!g_independent && !g_projectLoaded);
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent && g_projectVersion == 1 && g_design.Stakes() == 2);
    load("other");
    REQUIRE(g_independent && g_projectVersion == 1 && g_design.Stakes() == 2);
    REQUIRE(!original.empty() && FileHashRaw(legacy) == original);
    g_sourceClick = Choice::Configured; ProjectKey(0);
    REQUIRE(!g_independent && FileHashRaw(legacy) == original);
    load("first");
    REQUIRE(g_independent && independent::Encode(p) == bytes);
    shortcut = true; ProjectKey(0); shortcut = false;
    REQUIRE(!g_independent && !project_draft::WantsPoints(source));
    load("first");
    REQUIRE(!g_independent);
    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent && independent::Encode(p) == bytes);
    SeedInput(g_logPath, "save: wrote x/saves/copy.save at tick 40\n", true, true);
    g_followAt = 0; FollowSave();
    REQUIRE(g_atSave == "copy" && project_draft::WantsPoints(W(SaveFile(project_draft::SourceSuffix))));
    load("copy");
    REQUIRE(g_independent && independent::Encode(p) == bytes);
    SeedInput(SaveFile("_points.sdpoints"), "invalid", false);
    load("copy");
    REQUIRE(!g_independent && !g_projectLoaded && !g_follow && !g_restorePoints);
    puts("design source restore, legacy saves, multiplayer, Save As and invalid project: ok");
    REQUIRE(TestCrewSaveIsolation(fixtureRoot, load, online, sessionPlayer) == 0);

    load("first");
    REQUIRE(g_independent && independent::Encode(p) == bytes);
    const auto firstProject = SaveFile("_points.sdpoints");
    const auto firstHash = FileHashRaw(firstProject);
    auto append = [&](const char* line) {
        SeedInput(g_logPath,line,false,true);
        g_followAt = GetTickCount64() + 2000;
    };
    mapview::MapEvent add{mapview::MapEvent::Add};
    add.area = 0; add.road = true; add.x = 18; add.z = 27; add.y = 8.5;
    append("save: wrote x/saves/immediate_edit.save at tick 41\n");
    REQUIRE(ProjectEdit(add));
    REQUIRE(FileHashRaw(firstProject) == firstHash);
    REQUIRE(g_atSave == "immediate_edit" && g_design.Stakes() == 3);
    const auto editedProject = SaveFile("_points.sdpoints");
    const auto editedHash = FileHashRaw(editedProject);
    const auto editedChoice = W(SaveFile(project_draft::SourceSuffix));
    REQUIRE(!editedHash.empty() && editedHash != firstHash);

    // The reader may have a stale cache or see only the first part of the line.
    g_asyncIo = true;
    g_pumpAlive = true;
    append("save: wrote x/saves/immediate_switch.save at tick 42");
    add.x = 25;
    REQUIRE(!ProjectEdit(add));
    g_sourceClick = Choice::Configured; ProjectKey(0);
    REQUIRE(g_independent && FileHashRaw(editedProject) == editedHash && project_draft::WantsPoints(editedChoice));
    append("\n");
    g_sourceClick = Choice::Configured; ProjectKey(0);
    g_pumpAlive = false;
    g_asyncIo = false;
    REQUIRE(!g_independent && g_atSave == "immediate_switch");
    REQUIRE(FileHashRaw(SaveFile("_points.sdpoints")) == editedHash && project_draft::WantsPoints(editedChoice));
    REQUIRE(Exists(SaveFile(project_draft::SourceSuffix)) && !project_draft::WantsPoints(W(SaveFile(project_draft::SourceSuffix))));

    g_sourceClick = Choice::Points; ProjectKey(0);
    REQUIRE(g_independent);
    const auto currentProject = SaveFile("_points.sdpoints");
    append("save: loaded from x/saves/first.save\n");
    REQUIRE(!ProjectEdit(add));
    REQUIRE(FileHashRaw(currentProject) == editedHash && FileHashRaw(firstProject) == firstHash);
    puts("immediate Save As edits, incomplete log and source switch: ok");

    load("native_original");
    REQUIRE(!g_independent);
    mapview::MapEvent rename{mapview::MapEvent::NameColour};
    rename.area = 0; rename.name = "Old yard";
    MapEdit(rename);
    REQUIRE(g_names[0] == "Old yard");
    mapview::MapEvent lock{mapview::MapEvent::LockColour};
    lock.area = 1;
    MapEdit(lock);
    const auto originalNames = SaveFile("_names.txt");
    const auto originalNamesHash = FileHashRaw(originalNames);
    REQUIRE(!originalNamesHash.empty() && g_lockedColours == 2);
    append("save: wrote x/saves/native_fork.save at tick 43\n");
    rename.name = "New yard";
    MapEdit(rename);
    REQUIRE(FileHashRaw(originalNames) == originalNamesHash);
    REQUIRE(g_atSave == "native_fork" && g_names[0] == "New yard" && g_lockedColours == 2);
    REQUIRE(FileHashRaw(SaveFile("_names.txt")) != originalNamesHash);
    const auto forkLocks = SaveFile("_locks.txt");
    const auto forkLocksHash = FileHashRaw(forkLocks);
    REQUIRE(!forkLocksHash.empty());

    g_asyncIo = true;
    g_pumpAlive = true;
    append("save: wrote x/saves/native_next.save at tick 44");
    lock.area = 2;
    MapEdit(lock);
    REQUIRE(g_atSave == "native_fork" && g_lockedColours == 2 && FileHashRaw(forkLocks) == forkLocksHash);
    append("\n");
    MapEdit(lock);
    REQUIRE(g_saveQ.Flush(5000) && g_saveQ.TakeFailures().empty());
    g_pumpAlive = false;
    g_asyncIo = false;
    REQUIRE(g_atSave == "native_next" && g_lockedColours == 6 && FileHashRaw(forkLocks) == forkLocksHash);
    REQUIRE(FileHashRaw(SaveFile("_locks.txt")) != forkLocksHash);
    REQUIRE(g_names[0] == "New yard");
    puts("immediate native Save As rename, incomplete log and locks: ok");

    int sessionRegressions = 0;
    auto sessionCheck = [&](bool ok, const char* description) {
        printf("%s %s\n", ok ? "PASS" : "FAIL", description);
        if (!ok) ++sessionRegressions;
    };
    // A native batch spans frames. The next save can reuse the same array
    // address, colours and stick IDs inside the normal two-second poll window.
    for (bool importing : {false, true}) for (bool reload : {true, false}) {
        load(importing ? "batchimport" : "batchclear");
        std::array<stake::Stick, 80> batch{};
        auto fill = [&](int offset) {
            for (int i = 0; i < 80; ++i) batch[i] = {float(offset+10*i),0,10,10,0,uint32_t(i+1)};
            for (int a = 0; a < 8; ++a) areas[a] = {1, 1, 0, 0, 0};
            const auto end = uintptr_t(batch.data()+batch.size());
            areas[0] = CountedFixture(1, 81, uintptr_t(batch.data()), end, end);
            splitAreas = areas; g_areas = uintptr_t(areas); gfn::g_edit = FixtureSplitEdit;
            g_fromSticks = g_live = true; splitCalls = 0;
            return LiveSticks(&g_design, &g_liveSig) && g_design.Stakes() == 80;
        };
        REQUIRE(fill(0));
        if (importing) {
            g_imp = {}; g_imp.sticks = {{0,true,2000,0,8},{0,true,2010,0,8}};
            REQUIRE(PrepareNativeMutation());
            StartImport(); StepImport();
        } else {
            MapEdit(mapview::MapEvent{mapview::MapEvent::ClearAll}); StepClearAll();
        }
        REQUIRE((importing ? g_importBusy : g_clearBusy) && splitCalls == 64 && StickCount(0) == 16);
        if (reload) {
            append("save: loaded from x/saves/batchother.save\nsite 'Sample' loaded in 2 ms\n");
            REQUIRE(fill(4000));
            const auto before = batch;
            REQUIRE(FollowSave()); // the ordinary poll is still cached
            StepImport(); StepClearAll();
            sessionCheck(!splitCalls && StickCount(0) == 80 && !memcmp(batch.data(), before.data(), sizeof batch),
                         importing ? "pending import cannot edit another save" : "pending clear cannot edit another save");
            g_followAt = 0;
            REQUIRE(FollowSave() && g_atSave == "batchother");
            REQUIRE(!g_clearBusy && !g_importBusy && g_undo.Empty() && g_redo.Empty());
        } else {
            append("save: wrote x/saves/batchcopy.save at tick 45");
            StepImport(); StepClearAll();
            sessionCheck((importing ? g_importBusy : g_clearBusy) && splitCalls == 64 && StickCount(0) == 16,
                         importing ? "partial line pauses import" : "partial line pauses clear");
            append("\n");
            StepImport(); StepClearAll();
            sessionCheck(g_atSave == "batchcopy" && !g_clearBusy && !g_importBusy && g_undo.Size() == 1 &&
                         StickCount(0) == (importing ? 2 : 0),
                         importing ? "same-load Save As resumes import" : "same-load Save As resumes clear");
        }
        gfn::g_edit = nullptr; splitAreas = nullptr; g_areas = 0; g_live = false; g_imp = {};
    }
    // The site can first look solo, then report host for the rest of the load.
    // Repeated autosaves must not pin the edit cursor behind the first write.
    {
        load("hostroad");
        REQUIRE(g_saveSolo && !g_independent);
        std::array<stake::Stick, 3> road{};
        for (int i = 0; i < 3; ++i) road[i] = {float(10*i),0,10,10,0,uint32_t(i+1)};
        for (int a = 0; a < 8; ++a) areas[a] = {1, 1, 0, 0, 0};
        const auto end = uintptr_t(road.data()+road.size());
        areas[1] = CountedFixture(1, 4, uintptr_t(road.data()), end, end);
        g_areas = uintptr_t(areas);
        g_fromSticks = g_live = true;
        REQUIRE(LiveSticks(&g_design, &g_liveSig) && g_design.Stakes() == 3);
        online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        append("save: wrote x/saves/hostroad.save at tick 10\n");
        g_followAt = 0;
        FollowSave();
        mapview::MapEvent width{mapview::MapEvent::WholeRoadWidth};
        width.refs = {{1,1}};
        width.value = "4";
        MapEdit(width);
        sessionCheck(g_roadWidths.size() == 3 && DefaultWidth(g_design.f.front()) == 4 && g_undo.Size() == 1,
                     "host can set whole road width after an autosave");
        append("save: wrote x/saves/hostroad.save at tick 20\nsave: wrote x/saves/hostroad.save at tick 30\n");
        mapview::MapEvent unlink{mapview::MapEvent::PathAutoSnap};
        unlink.area = 1; unlink.refs = {{1,1}}; unlink.road = false;
        MapEdit(unlink);
        sessionCheck(roadpath::HasId(g_roadPaths.col[1].unlinked, 1) && g_undo.Size() == 2 &&
                     g_saveWrites.next == g_logText.size(), "host can unlink across consecutive autosaves");
        sessionPlayer = 2; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        width.value = "5";
        MapEdit(width);
        sessionCheck(g_undo.Size() == 2 && DefaultWidth(g_design.f.front()) == 4, "no request API keeps host state intact");
        g_mapOpen = true;
        REQUIRE(MapInView());
        mapview::MapEvent localLock{mapview::MapEvent::LockColour};
        localLock.area = 2;
        MapEdit(localLock);
        REQUIRE(Locked(2));
        MapEdit(localLock);
        REQUIRE(!Locked(2));
        sessionPlayer = 0; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        MapEdit(localLock);
        REQUIRE(!Locked(2)); // Host locks still require Edit.
        g_mapOpen = false;
        MapEdit(mapview::MapEvent{mapview::MapEvent::Undo});
        REQUIRE(g_roadPaths.col[1].unlinked.empty() && g_roadWidths.size() == 3);
        MapEdit(mapview::MapEvent{mapview::MapEvent::Undo});
        REQUIRE(g_roadWidths.empty() && g_undo.Empty());
        MapEdit(mapview::MapEvent{mapview::MapEvent::Redo});
        MapEdit(mapview::MapEvent{mapview::MapEvent::Redo});
        REQUIRE(g_saveQ.Flush(5000) && g_saveQ.TakeFailures().empty());
        append("save: wrote x/saves/hostroad.save at tick 40");
        REQUIRE(!PrepareNativeMutation());
        std::string report;
        LogCoopStakes(report);
        REQUIRE(report.find("last=partial-log save_solo=1 named=1") != report.npos && report.find("hostroad") == report.npos);
        append("\nsave: wrote x/saves/otherroad.save at tick 50\nsave: wrote x/saves/hostroad.save at tick 60\n");
        REQUIRE(!PrepareNativeMutation());
        report.clear();
        LogCoopStakes(report);
        REQUIRE(report.find("last=pending-save-as") != report.npos);
        load("hostroad");
        sessionCheck(g_roadWidths.size() == 3 && g_roadWidths.at(bank::RoadWidthKey(1,1,1)) == 4 &&
                     roadpath::HasId(g_roadPaths.col[1].unlinked, 1), "host edits survive undo, redo and reload");
        online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
        g_areas = 0; g_live = false;
    }
    load("first", true);
    REQUIRE(g_saveSolo && g_restorePoints && !g_independent);
    const auto firstSource = W(SaveFile(project_draft::SourceSuffix));
    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_mapOpen = false;
    ProjectKey(0);
    REQUIRE(!g_independent && !g_follow && project_draft::WantsPoints(firstSource));
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    FollowSave(); ProjectKey(0);
    sessionCheck(g_independent && g_projectLoaded && !g_follow && independent::Encode(p) == bytes,
                 "pending project restores after a transient online report");

    load("first");
    REQUIRE(g_saveSolo && g_independent && project_draft::WantsPoints(firstSource));
    g_follow = true;
    append("save: wrote x/saves/brief_online.save at tick 45\n");
    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_followAt = 0;
    FollowSave(); ProjectKey(0);
    REQUIRE(!g_independent && !g_follow && g_atSave == "first");
    REQUIRE(project_draft::WantsPoints(firstSource));
    sessionCheck(!PrepareNativeMutation(), "a pending solo Save As also blocks native writes during the online report");
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_followAt = 0;
    FollowSave(); ProjectKey(0);
    sessionCheck(g_atSave == "brief_online" && g_independent && !g_follow &&
                 FileHashRaw(SaveFile("_points.sdpoints")) == firstHash &&
                 project_draft::WantsPoints(W(SaveFile(project_draft::SourceSuffix))) &&
                 PrepareProjectMutation() && PrepareNativeMutation(),
                 "a transient online report cannot drop Save As or lock later edits");
    REQUIRE(project_draft::WantsPoints(firstSource) && FileHashRaw(firstProject) == firstHash);

    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    load("first");
    REQUIRE(!g_saveSolo);
    const auto firstGeneration = g_saveLogGeneration;
    // Force identical cached attributes. The fresh solo check detects the
    // replaced bytes even when the site, slot, size and timestamp match.
    const auto logTime = std::filesystem::last_write_time(W(g_logPath));
    SeedInput(g_logPath, "save: loaded from x/saves/first.save\nsite 'Sample' loaded in 9 ms\n", false);
    std::filesystem::last_write_time(W(g_logPath), logTime);
    REQUIRE(std::filesystem::last_write_time(W(g_logPath)) == logTime);
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_followAt = 0;
    FollowSave(); ProjectKey(0);
    sessionCheck(g_saveLogGeneration != firstGeneration && g_saveSolo && g_independent &&
                 !g_follow && FileHashRaw(firstProject) == firstHash && project_draft::WantsPoints(firstSource),
                 "replaced startup log attaches the same slot from its new generation");
    REQUIRE(sessionRegressions == 0);

    // The loader can still report online when the first Save As finishes.
    // Retain the initial slot and writes observed after that exact load.
    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    load("first");
    REQUIRE(!g_saveSolo && !g_independent);
    const auto earlyFile = [&](const char* slot, const char* suffix) {
        return persave::File(SitesDir(), "sample", slot, suffix);
    };
    const auto preSoloProject = earlyFile("before_solo", "_points.sdpoints");
    const auto preSoloSource = earlyFile("before_solo", project_draft::SourceSuffix);
    append("save: wrote x/saves/before_solo.save at tick 46");
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_followAt = 0;
    FollowSave(); ProjectKey(0);
    REQUIRE(!g_saveSolo && !g_independent && !Exists(preSoloProject) && !Exists(preSoloSource));
    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    append("\n");
    g_followAt = 0; FollowSave(); ProjectKey(0);
    REQUIRE(g_atSave == "before_solo" && !g_saveSolo && !g_independent);
    REQUIRE(!Exists(preSoloProject) && !Exists(preSoloSource));
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_nextSoloCheck = 0; g_followAt = 0; FollowSave(); ProjectKey(0);
    sessionCheck(g_saveSolo && g_independent && !g_follow && g_atSave == "before_solo" &&
                 FileHashRaw(preSoloProject) == firstHash && project_draft::WantsPoints(W(preSoloSource)),
                 "a startup Save As receives the project only after solo confirmation");
    REQUIRE(FileHashRaw(firstProject) == firstHash && project_draft::WantsPoints(firstSource));

    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    load("first");
    REQUIRE(!g_saveSolo && !g_independent);
    const auto occupiedProject = earlyFile("existing_project", "_points.sdpoints");
    const auto occupiedSource = earlyFile("existing_choice", project_draft::SourceSuffix);
    SeedInput(occupiedProject, "existing project bytes", false);
    SeedInput(occupiedSource, "configured\n", false);
    const auto protectedProjectHash = FileHashRaw(occupiedProject);
    const auto protectedSourceHash = FileHashRaw(occupiedSource);
    append("save: wrote x/saves/existing_project.save at tick 47\n"
           "save: wrote x/saves/existing_choice.save at tick 48\n"
           "save: wrote x/saves/after_both.save at tick 49\n");
    g_followAt = 0; FollowSave(); ProjectKey(0);
    REQUIRE(g_atSave == "after_both" && !g_independent && !Exists(earlyFile("after_both", "_points.sdpoints")));
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_nextSoloCheck = 0; g_followAt = 0; FollowSave(); ProjectKey(0);
    REQUIRE(FileHashRaw(occupiedProject) == protectedProjectHash &&
            FileHashRaw(occupiedSource) == protectedSourceHash &&
            !Exists(earlyFile("existing_project", project_draft::SourceSuffix)) &&
            !Exists(earlyFile("existing_choice", "_points.sdpoints")));
    sessionCheck(g_independent && !g_follow && FileHashRaw(firstProject) == firstHash &&
                 FileHashRaw(earlyFile("after_both", "_points.sdpoints")) == firstHash &&
                 project_draft::WantsPoints(W(earlyFile("after_both", project_draft::SourceSuffix))),
                 "startup recovery keeps occupied destinations and copies the next free slot");

    online = true; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    load("first");
    append("save: wrote x/saves/before_boundary.save at tick 50\n"
           "save: loaded from x/saves/after_boundary.save\n"
           "site 'Sample' loaded in 2 ms\n");
    online = false; staging5::fixture::PublishMockRole(int(online),sessionPlayer);
    g_nextSoloCheck = 0; g_followAt = 0; FollowSave(); ProjectKey(0);
    sessionCheck(g_atSave == "after_boundary" && !g_independent &&
                 !Exists(earlyFile("before_boundary", "_points.sdpoints")) &&
                 !Exists(earlyFile("after_boundary", "_points.sdpoints")) &&
                 !Exists(earlyFile("after_boundary", project_draft::SourceSuffix)),
                 "a later load cannot claim writes from the unconfirmed startup");
    REQUIRE(sessionRegressions == 0);
    // A loaded title can slug to the same string as the unknown-site
    // sentinel. Keep the menu inert and keep those real saves independent.
    {
        auto readSiteLog = [&](const std::string& log) {
            ResetDesign(); ResetRadii();
            g_logNext = GetTickCount64() + 60000;
            g_logPath = fixtureRoot + "\\title." + std::to_string(++run) + ".log";
            SeedInput(g_logPath, log, false);
            g_followAt = 0;
            return FollowSave();
        };
        const std::string slot = "save: loaded from x/saves/test.1.save\n";
        REQUIRE(readSiteLog(slot) && g_atSite.empty() && g_atSave.empty() && SiteKey(ReadSite()) == "site");
        REQUIRE(readSiteLog("site 'site' loaded in 1 ms\n") && ReadSite().loadOffset == 0);
        const auto literal = g_atSite;
        REQUIRE(literal.size() > 2 && literal.size() <= 15 && literal.starts_with("~s") &&
                literal.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyz", 2) == literal.npos);
        REQUIRE(readSiteLog(slot + "site 'Site' loaded in 2 ms\n") && g_atSite == literal && g_atSave == "test_1");
        const std::string east = "\xe6\x9d\xb1", west = "\xe8\xa5\xbf";
        const auto openTitle = [&](const std::string& title) {
            return readSiteLog(slot + "site '" + title + "' loaded in 3 ms\n") && g_atSave == "test_1";
        };
        REQUIRE(openTitle(east) && g_atSite != literal && g_atSite.starts_with("~s") && g_atSite.size() <= 15);
        const auto eastKey = g_atSite;
        g_names[0] = "East"; SaveNames();
        const auto names = SaveFile("_names.txt");
        REQUIRE(Exists(names) && openTitle(west) && g_atSite != eastKey && g_atSite != literal);
        REQUIRE(g_names[0].empty() && SaveFile("_names.txt") != names && !Exists(SaveFile("_names.txt")));
        REQUIRE(openTitle(east) && g_atSite == eastKey && g_names[0] == "East");
        REQUIRE(openTitle(east + "Main" + west) && g_atSite == "main"); // keep a usable old slug
        REQUIRE(openTitle(east + "Site") && g_atSite != literal && g_atSite != "site");
        REQUIRE(readSiteLog("site 'start' loaded in 1 ms\n") && g_atSite.empty() && SiteKey(ReadSite()) == "site");
        SiteInfo fallback;
        fallback.name = east; fallback.workshop = true; fallback.source = "workshop-7/map.toml";
        const auto item = SiteKey(fallback);
        fallback.source = "workshop-7/renamed.toml";
        REQUIRE(SiteKey(fallback) == item && item != eastKey);
        fallback.source = "workshop-8/map.toml";
        REQUIRE(SiteKey(fallback) != item);
        fallback.workshop = false; fallback.source = "valley/map.toml";
        REQUIRE(SiteKey(fallback) == "valley");
        fallback.source.clear();
        for (int i = 0; i < 500; ++i) fallback.name += east;
        const auto longKey = SiteKey(fallback);
        REQUIRE(longKey.starts_with("~s") && longKey.size() <= 15 && longKey != eastKey);
        const std::string root = R"(C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\mod_configs\survey_design\site_data)";
        const auto longest = persave::File(root, longKey, std::string(128, 'a'), project_draft::SourceSuffix);
        REQUIRE(W(longest + ".tmp").size() < MAX_PATH);
    }
    g_site=priorSite;
    projectInputs.reset();
    // WORKSHOP-ID-1. The original terrain file belongs to a site title, so
    // two different Workshop items can present the very same old grid.
    {
        ResetDesign(); ResetRadii();
        REQUIRE(!g_asyncIo.load() && !g_pumpAlive.load() && !g_site);
        NativeCase workshopOwner(api);
        const std::string recipe = fixtureRoot + "\\mock-profile\\Workshop\\3853318507\\Alaska_Claims4.toml";
        const std::string other = fixtureRoot + "\\mock-profile\\Workshop\\777\\Alaska_Claims4.toml";
        const std::string source = "workshop-3853318507/alaska_claims4.toml";
        const std::string dimensions = "1024 1008 0 0 1";
        SeedInput(recipe, "mock terrain", false); SeedInput(other, "mock terrain", false);
        const auto hash = FileHashRaw(recipe);
        REQUIRE(!hash.empty() && hash == FileHashRaw(other));
        auto mapLog = [&](const std::string& path) {
            g_logNext = GetTickCount64() + 60000;
            g_logPath = fixtureRoot + "\\ground." + std::to_string(++run) + ".log";
            SeedInput(g_logPath, "3 row(s) from " + path + "'s recipe\nsite 'blue_creek_claims' loaded in 1 ms\n", false);
        };
        mapLog(recipe);
        REQUIRE(ReadSite().workshop && ReadSite().source == source);
        const auto file = EgFile();
        REQUIRE(eg::Save(eg::Grid{0, 0, 1., 2, 2, {1, 2, 3, 4}}, file));
        const auto gridHash = FileHashRaw(file);
        auto unused = [&]() {
            return g_egStale && g_egAuto && g_eg.Result().Empty() && FileHashRaw(file) == gridHash;
        };
        LoadEg();
        REQUIRE(!gridHash.empty() && unused() && !Exists(EgIdFile()) && strstr(g_hud.msg, "cannot verify"));
        auto keepUnused = [&](EgId previous) {
            SeedInput(EgIdFile(), EgIdText(previous), true);
            const auto before = FileHashRaw(EgIdFile());
            LoadEg();
            return !before.empty() && unused() && before == FileHashRaw(EgIdFile());
        };
        REQUIRE(keepUnused({"", "", dimensions}));
        REQUIRE(keepUnused({source, "", dimensions}));
        REQUIRE(keepUnused({"", "different", dimensions}));
        SeedInput(EgIdFile(), EgIdText({"", hash, dimensions}), true);
        LoadEg();
        EgId filled;
        REQUIRE(EgIdRead(&filled) && filled.source == source && filled.hash == hash && filled.map == dimensions);
        REQUIRE(!g_egStale && g_eg.Result().Valid() && FileHashRaw(file) == gridHash);
        mapLog(other);
        REQUIRE(EgFile() == file && keepUnused(filled)); // same bytes, different public item ID
        mapLog(fixtureRoot + "\\Workshop\\3853318507\\missing.toml");
        REQUIRE(keepUnused({"", hash, ""}));
        mapLog(fixtureRoot + "\\sites\\valley\\map.toml");
        REQUIRE(EgFile() != file && eg::Save(eg::Grid{0, 0, 1., 2, 2, {1, 2, 3, 4}}, EgFile()));
        LoadEg();
        EgId local;
        REQUIRE(!g_egStale && g_eg.Result().Valid() && EgIdRead(&local) && local.source == "valley/map.toml");
    }
    // Exercise the debug mode with the same settings, shortcuts and writer
    // used in game. Keep the original checklist fixture separate.
    {
        ResetDesign();
        static const char* mode = "debug";
        api.Setting = [](const char*, const char* key, char* out, int n) {
            if (!strcmp(key,"output folder")) return snprintf(out,n,"%s",fixtureRoot.c_str());
            if (!strcmp(key,"playtest mode")) return snprintf(out,n,"%s",mode);
            if (!strcmp(key,"debug sample hz")) return snprintf(out,n,"99");
            return 0;
        };
        const HWND game = CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
        REQUIRE(game);
        fixtureFocus = game;
        MSG msg{};
        auto tap = [&] { return PeekMessageW(&msg,game,WM_KEYFIRST,WM_KEYLAST,PM_REMOVE) != 0; };
        static bool bookmark = false;
        api.KeyPressed = [](const char*, const char* key) { return int(bookmark && !strcmp(key,"debug bookmark")); };
        static std::string notice;
        api.Toast = [](const char* message) { notice = message; };
        PlaytestSettings();
        REQUIRE(session::record && !session::guided && recorder::debug.interval == 100);
        auto& dump = recorder::debug.dump;
        recorder::debug.Deviation(GetTickCount64(),true);
        REQUIRE(!tap() && !dump.window && !dump.sent);
        bookmark = true;
        fixtureHeld = VK_MENU;
        g_mapOpen = true;
        Say("Bake: refused, fixture"); // The capture must keep the result it was made for.
        notice.clear();
        DebugFrame();
        bookmark = false;
        REQUIRE(recorder::debug.history.size() == 1 && dump.window == game && !tap());
        REQUIRE(notice.empty() && !strcmp(g_hud.msg,"Bake: refused, fixture") && strstr(g_hud.recorder,"bookmark queued"));
        PlaytestSettings();
        REQUIRE(recorder::debug.history.size() == 1);
        fixtureHeld = 0;
        DebugFrame();
        REQUIRE(tap() && msg.message == WM_KEYDOWN && msg.wParam == VK_F8);
        REQUIRE(HIWORD(msg.lParam) == MapVirtualKeyW(VK_F8, MAPVK_VK_TO_VSC));
        REQUIRE(tap() && msg.message == WM_KEYUP && msg.wParam == VK_F8 && (HIWORD(msg.lParam)&0xc000) == 0xc000);
        REQUIRE(!tap() && dump.sent && !dump.window);
        const auto sent = dump.sent;
        BookmarkF8(sent+1,true);
        REQUIRE(!tap() && !CapturePressed(false,sent+1)); // stale fixture dump is not a fresh mark
        // Both key events passed between frames. Only a new validated game
        // log entry can trigger the missing snapshot and confirm completion.
        const auto run = fixtureRoot+"\\123\\log\\run.20261221-170100."+std::to_string(GetCurrentProcessId())+".log";
        const auto target = fixtureRoot+"\\123/dumps/mark_123-20261221-170115_t988";
        g_dump.Line(run,"mark tick 988 -> "+target,GetCurrentProcessId(),sent+100);
        REQUIRE(CapturePressed(false,sent+100));
        CapturePlaytest();
        g_dump.Line(run,"debug dump done in 1.2 s -> "+target+".zip",GetCurrentProcessId(),sent+1300);
        REQUIRE(!CapturePressed(false,sent+1300) && !dump.sent);
        REQUIRE(notice.empty() && !strcmp(g_hud.msg,"Bake: refused, fixture") && strstr(g_hud.recorder,"finished the F8 dump"));
        g_mapOpen = false;
        g_dump = {};
        // Typing and leaving the game cannot forward the shortcut. A manual
        // F8 during the wait for modifiers consumes the request only once.
        bookmark = true;
        g_typing = true;
        DebugFrame();
        g_typing = false;
        // The earlier no-GUI host test deliberately unbound its context.
        auto* textContext = ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui::GetIO().WantTextInput = true;
        DebugFrame();
        ImGui::DestroyContext(textContext);
        g_mapOpen = true;
        g_map.keyEditor.input = keybind::Editor::Listening;
        DebugFrame();
        g_map.keyEditor.input = keybind::Editor::Ready;
        g_mapOpen = false;
        bookmark = false;
        REQUIRE(!tap() && !dump.window && !dump.sent);
        fixtureHeld = VK_CONTROL;
        BookmarkF8(sent+2000,true);
        REQUIRE(dump.window == game);
        fixtureFocus = nullptr;
        BookmarkF8(sent+2010,false);
        fixtureFocus = game;
        REQUIRE(!dump.window && !tap() && notice.find("game input changed") != std::string::npos);
        BookmarkF8(sent+2100,true);
        BookmarkF8(sent+4100,false);
        REQUIRE(!dump.window && !tap() && notice.find("within two seconds") != std::string::npos);
        BookmarkF8(sent+4200,true);
        fixtureHeld = VK_F8;
        REQUIRE(CapturePressed(false,sent+4300));
        BookmarkF8(sent+4300,false);
        fixtureHeld = 0;
        REQUIRE(!CapturePressed(false,sent+4400) && !dump.window && !tap());
        BookmarkF8(sent+5500,true);
        REQUIRE(tap() && tap() && !tap());
        BookmarkF8(sent+10500,false);
        REQUIRE(!dump.sent && !tap() && notice.find("unconfirmed") != std::string::npos);
        fixtureHeld = VK_MENU;
        BookmarkF8(sent+11000,true);
        REQUIRE(dump.window == game);
        DebugAction("debug_request",mapview::MapEvent{mapview::MapEvent::Delete});
        ResetDesign();
        fixtureHeld = 0;
        REQUIRE(recorder::debug.history.empty() && !dump.window && !dump.sent && !tap());
        fixtureFocus = nullptr;
        REQUIRE(DestroyWindow(game));
        mode = "off";
        PlaytestSettings();
        REQUIRE(!recorder::debug.Enabled() && !session::record && !evidence::Enabled() && evidence::Flush());
        size_t files = 0, snapshots = 0;
        for (const auto& file : std::filesystem::directory_iterator(W(fixtureRoot + "\\evidence"))) {
            if (file.path().filename().string().ends_with("_survey.json")) { ++snapshots; continue; }
            REQUIRE(file.path().extension() == ".jsonl");
            ++files;
            std::ifstream in(file.path());
            std::string journal(std::istreambuf_iterator<char>{in}, {});
            REQUIRE(journal.find("debug_start") != std::string::npos && journal.find("debug_bookmark") != std::string::npos);
            REQUIRE(journal.find("\"history\":[{") != std::string::npos && journal.find("\"action\":\"Delete\"") != std::string::npos);
            const std::string capture = "\"event\":\"capture\"";
            const auto at = journal.find(capture);
            REQUIRE(at != std::string::npos && journal.find(capture,at+1) == std::string::npos);
        }
        REQUIRE(files == 1 && snapshots == 1);
        puts("PASS debug bookmark, window-scoped F8, one capture, cancellation and reset");
    }
    puts("playtest integration: ok");
}

