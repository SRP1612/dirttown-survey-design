// mapview_test.cpp - headless input test of the map window: a real Dear ImGui context with no renderer, fed mouse and
// key events, checking what mapview::Draw reports (MapState::events). mapview_test.bat builds and runs it with the
// mod's flags (it needs ImGui, so run_tests.bat calls that instead of building it itself).
#include "modloader.h"
#include "paper.h"
#include "imgui_internal.h"
#include "../src/stakeout.h"
#include "../src/radial.h"
#include "../src/align.h"
#include "../src/contours.h"
#include "../src/mapview.h"
#include "../src/mpowner.h"
#include "../src/independent_edit.h"
#include "../src/proj.h"
#include "../src/edgesnap.h"
#include "../src/datadir.h"
// Ignore any modifiers the user happens to be holding while tests run.
static int preheldModifier = 0;
#define GetKeyState(vk) ((vk) == preheldModifier ? 0x8000 : 0)
#include "../src/binding_capture.h"
#undef GetKeyState

#include <cstdio>
#include <cstring>

using mapview::MapEvent;

static int g_fails = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool Near(double a, double b, double tol = 1e-3) { return std::fabs(a - b) <= tol; }

struct Rig {
    stake::Design d;
    std::vector<align::Alignment> al;
    mapview::MapState st;
    mapview::MapInput in;
    bool open = true;
    std::vector<MapEvent> log;                           // every event since Clear()
    int hit = -1;                                        // the last click Draw returned
    bool applySelect = false;                            // a Select event moves in.selected at once (the mod does)

    Rig(ImVec2 display = ImVec2(1920, 1080)) {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = display;  // The map chooses its initial size and position on the first frame.
        io.DeltaTime = 1.0f / 60;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;

        // sticks 0-2: a red road along z = 0; 3-4: a blue road along z = 20
        d.f.push_back({"Red road", false, {{0, 0, 10, 1, 1}, {20, 0, 11, 2, 2}, {40, 0, 12, 3, 3}}, 0});
        d.f.push_back({"Blue road", false, {{0, 20, 9, 1, 1}, {40, 20, 9, 2, 2}}, 1});
        align::Alignment red; red.area = 0; red.feature = 0; red.name = "Red road";
        red.rings.push_back({{22, -8, 10.5}, 1, "own"});
        align::Alignment blue; blue.area = 1; blue.feature = 1; blue.name = "Blue road";
        blue.rings.push_back({{30, 8, 13.25}, 3, "PC"});
        al = {red, blue};

        in.design = &d; in.aligns = &al; in.selected = 0;
        in.e0 = 1000; in.n0 = 5000; in.roadHalf = 4; in.site = 7;
        in.ground = [](float x, float, float* y) { if (x < -20) return false; *y = 5 + 0.1f * x; return true; };
        st.site = in.site;                               // so the first Draw keeps the view below
        View();
        Frame(3);
        Clear();
    }
    ~Rig() { ImGui::DestroyContext(); }

    void View() { st.cx = 20; st.cz = 0; st.ppm = 10; st.follow = false; st.placed = true; }
    // the sticks left of the selection panel and the stick card, which sit over the map's right side
    void Left() { st.cx = 20; st.cz = 10; st.ppm = 6; applySelect = true; Frame(2); }
    void Clear() { log.clear(); hit = -1; }
    void Frame(int n = 1, std::string* text = nullptr) {
        for (int i = 0; i < n; i++) {
            ImGui::NewFrame();
            if (text) ImGui::LogToBuffer();
            const int r = mapview::Draw(st, in, &open);
            if (r >= 0) hit = r;
            for (auto& e : st.events) { log.push_back(e); if (applySelect && e.kind == MapEvent::Select) in.selected = e.stake; }   // as the mod's MapEdit does
            if (text) {
                *text = GImGui->LogBuffer.c_str();
                ImGui::LogFinish();
            }
            ImGui::Render();
        }
    }
    // screen pixel (whole, as ImGui keeps the mouse) of a world point, and the world point of a pixel
    ImVec2 Mid() const { return ImVec2(st.canvasMin.x + (st.canvasMax.x - st.canvasMin.x) * 0.5f, st.canvasMin.y + (st.canvasMax.y - st.canvasMin.y) * 0.5f); }
    ImVec2 Px(double x, double z) const { return ImVec2(std::floor(Mid().x + float((x - st.cx) * st.ppm)), std::floor(Mid().y + float((z - st.cz) * st.ppm))); }
    double WX(ImVec2 p) const { return st.cx + (p.x - Mid().x) / st.ppm; }
    double WZ(ImVec2 p) const { return st.cz + (p.y - Mid().y) / st.ppm; }

    void Move(ImVec2 p) { ImGui::GetIO().AddMousePosEvent(p.x, p.y); Frame(); }
    void Button(int b, bool down) { ImGui::GetIO().AddMouseButtonEvent(b, down); Frame(); }
    void Click(int b, ImVec2 p) { Move(p); Button(b, true); Button(b, false); Frame(); }
    void Drag(int b, ImVec2 from, ImVec2 to) {           // press, move in steps, release
        Move(from); Button(b, true);
        for (int i = 1; i <= 5; i++) Move(ImVec2(std::floor(from.x + (to.x - from.x) * i / 5), std::floor(from.y + (to.y - from.y) * i / 5)));
        Button(b, false); Frame();
    }
    void Key(ImGuiKey key, bool down) { ImGui::GetIO().AddKeyEvent(key, down); Frame(); }
    void Press(ImGuiKey key) { Key(key, true); Key(key, false); }
    void Shift(bool down) { ImGui::GetIO().AddKeyEvent(ImGuiMod_Shift, down); Key(ImGuiKey_LeftShift, down); }

    void Ctrl(bool down) { ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, down); Key(ImGuiKey_LeftCtrl, down); }
    void Cancel() { Ctrl(true); Press(ImGuiKey_D); Ctrl(false); }
    void Alt(bool down) { ImGui::GetIO().AddKeyEvent(ImGuiMod_Alt, down); Key(ImGuiKey_LeftAlt, down); }

    // a toolbar button, found by moving the mouse over the toolbar until ImGui says it is the hovered item
    bool Hover(const char* label) {
        ImGuiWindow* w = ImGui::FindWindowByName("##survey_design_map");
        if (!w) return false;
        const ImGuiID id = w->GetID(label);
        for (float y = w->Pos.y + 2; y < st.canvasMin.y; y += 12)
            for (float x = w->Pos.x + 2; x < w->Pos.x + w->Size.x; x += 12) {
                Move(ImVec2(x, y));
                if (GImGui->HoveredId == id) return true;
            }
        return false;
    }
    // a toolbar button: on the toolbar itself, or in one of its drop-down menus (opened, the button clicked, closed again)
    bool Button(const char* label) {
        if (Hover(label)) { Button(0, true); Button(0, false); Frame(); return true; }
        static const char* const menus[] = {"###mfile", "###mlay", "###mqty", "###mdraw", "###mramp", "###mmore"};
        for (const char* m : menus) {
            if (!Hover(m)) continue;
            const ImVec2 at = ImGui::GetIO().MousePos;
            Button(0, true); Button(0, false); Frame();  // opens the menu
            const bool found = GImGui->OpenPopupStack.Size > 0 && HoverIn(GImGui->OpenPopupStack.back().Window, label);
            if (found) { Button(0, true); Button(0, false); Frame(); }
            // Drawing tools close their own menu and replace the row beneath it.
            if (GImGui->OpenPopupStack.Size) { Move(at); Button(0, true); Button(0, false); Frame(2); }
            if (found) return true;
        }
        return false;
    }
    bool HoverIn(ImGuiWindow* w, const char* label, const char* scope=nullptr) {
        if (!w) return false;
        const ImGuiID id = scope ? ImHashStr(label,0,w->GetID(scope)) : w->GetID(label);
        for (float y = w->Pos.y + 2; y < w->Pos.y + w->Size.y; y += 12)
            for (float x = w->Pos.x + 2; x < w->Pos.x + w->Size.x; x += 12) {
                Move(ImVec2(x, y));
                if (GImGui->HoveredId == id) return true;
            }
        return false;
    }

    size_t Count(MapEvent::Kind k) const { size_t n = 0; for (auto& e : log) if (e.kind == k) n++; return n; }
};

static ImVec2 Add(ImVec2 p, float x, float y) { return ImVec2(p.x + x, p.y + y); }

// edit mode off: clicks select, and nothing else is reported
static void TestOff() {
    Rig r;
    CHECK(!r.st.edit);
    CHECK(r.st.canvasMax.x - r.st.canvasMin.x > 600);
    mapview::ToolObservation observation;
    mapview::observing = &observation;
    CHECK(r.Hover("###mfile") && observation.hover.find("File") == 0);
    r.Move(r.Px(20, 0));
    CHECK(observation.point == 1);
    mapview::observing = nullptr;

    r.Click(0, r.Px(20, 0));
    CHECK(r.hit == 1);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Select && r.log[0].stake == 1);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 20) && Near(r.log[0].z, 0) && Near(r.log[0].y, 11));
    r.Clear();

    r.Click(1, r.Px(10, 8));                             // right-click on empty map
    r.Press(ImGuiKey_Delete);
    CHECK(r.log.size() == 1 && r.log.front().kind == MapEvent::Select && r.log.front().stake == size_t(-1));
    r.Clear();

    const double cx = r.st.cx;
    r.Drag(0, r.Px(20, 0), Add(r.Px(20, 0), 60, 0));     // dragging a stick pans, as before
    CHECK(r.log.empty() && r.hit == -1);
    CHECK(r.st.cx < cx - 3);
    CHECK(!r.st.drag.on);
}

static void TestToolbar() {
    Rig r;
    const float top = r.st.canvasMin.y;
    CHECK(r.Button("Fit"));
    const double fitted = r.st.ppm;
    CHECK(r.Button("Fit") && r.st.previous.size() == 1);
    CHECK(!Near(fitted, 10));
    CHECK(r.Button("<##previous") && Near(r.st.ppm, 10));
    CHECK(r.Button(">##next") && Near(r.st.ppm, fitted));
    CHECK(r.Button("<##previous"));
    CHECK(r.Button("Focus") && r.st.focus);
    CHECK(r.st.canvasMin.y < top && r.st.legendHead.z == 0 && r.st.cardRect.z == 0);
    r.Press(ImGuiKey_Tab);
    CHECK(!r.st.focus && r.st.canvasMin.y == top);
    CHECK(r.Button("Edit"));
    CHECK(r.st.edit && r.st.canvasMin.y > top);
    CHECK(r.log.empty());

    r.in.selected = 2;
    CHECK(r.Button("Delete"));
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Delete && r.log[0].stake == 2);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 40) && Near(r.log[0].y, 12));
    r.Clear();

    r.in.selected = size_t(-1);                          // nothing selected: the button does nothing
    r.Button("Delete");
    CHECK(r.log.empty());

    CHECK(r.Button("View"));
    CHECK(!r.st.edit);
    CHECK(!r.Button("Delete"));                          // and is not there with edit mode off
}

static void TestDrag() {
    Rig r;
    r.st.edit = true;
    r.Frame();

    r.Click(0, r.Px(20, 0));                             // a plain click still selects
    CHECK(r.hit == 1);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Select && r.log[0].stake == 1);
    r.Clear();

    r.Drag(0, r.Px(20, 0), Add(r.Px(20, 0), 3, 0));      // under the threshold: a click
    CHECK(r.Count(MapEvent::Move) == 0 && r.Count(MapEvent::Select) == 1);
    r.Clear();

    // past it: one Move on release, by the cursor's travel, although the press was 4 px off the stick
    const double cx = r.st.cx, cz = r.st.cz;
    r.Move(Add(r.Px(20, 0), 4, -3));
    r.Button(0, true);
    r.Move(Add(r.Px(20, 0), 30, 10));
    r.Move(Add(r.Px(20, 0), 54, 27));
    CHECK(r.log.empty());                                // nothing until let go
    CHECK(r.st.drag.on && r.st.drag.moved);
    r.Button(0, false);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Move && r.log[0].stake == 1);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 25) && Near(r.log[0].z, 3));
    CHECK(r.log.size() == 1 && std::isnan(r.log[0].y));
    CHECK(r.hit == -1);
    CHECK(Near(r.st.cx, cx) && Near(r.st.cz, cz));       // the map did not pan
    CHECK(!r.st.drag.on);
    r.Frame();
    CHECK(r.log.size() == 1);
    r.Clear();

    r.Drag(0, r.Px(10, 8), Add(r.Px(10, 8), 50, 0));     // the empty map still pans
    CHECK(r.log.empty());
    CHECK(r.st.cx < cx - 3);
    r.View(); r.Frame();

    const ImVec2 from = r.Px(40, 20);                    // another feature's stick: index in Design order
    r.Drag(0, from, Add(from, -20, -40));
    CHECK(r.log.size() == 1 && r.log[0].stake == 4 && Near(r.log[0].x, 38) && Near(r.log[0].z, 16));
    r.Clear();

    r.Drag(0, r.Px(20, 0), r.st.canvasMax);              // the last canvas pixel is still the map ...
    CHECK(r.Count(MapEvent::Move) == 1);
    r.Clear();
    r.Drag(0, r.Px(20, 0), Add(r.st.canvasMax, 40, 10)); // ... outside it cancels
    CHECK(r.log.empty());
    CHECK(!r.st.drag.on);
}

static void TestSnap() {
    Rig r;
    r.st.edit = true;
    r.Frame();

    r.Shift(true);
    r.Drag(0, r.Px(20, 0), r.Px(29, 7));                 // within 3 m of the blue ring at (30, 8)
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Move && r.log[0].stake == 1);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 30, 1e-9) && Near(r.log[0].z, 8, 1e-9) && Near(r.log[0].y, 13.25, 1e-9));
    r.Clear();

    r.Drag(0, r.Px(20, 0), r.Px(24, 7));                 // 6 m away: no snap
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 24, 0.11) && Near(r.log[0].z, 7, 0.11) && std::isnan(r.log[0].y));
    r.Clear();

    r.Drag(0, r.Px(20, 0), r.Px(22, -7));                // its own road's ring does not count
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 22, 0.11) && std::isnan(r.log[0].y));
    r.Clear();
    r.Shift(false);

    r.Drag(0, r.Px(20, 0), r.Px(29, 7));                 // no Shift: no snap
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 29, 0.11) && std::isnan(r.log[0].y));
}

static void TestAdd() {
    Rig r;
    r.st.edit = true;
    r.in.selected = 3;
    r.Frame();

    const ImVec2 p = r.Px(10, 8);
    r.Click(1, p);                                       // idle Edit: right-click on open ground does not add
    CHECK(r.log.size() == 1 && r.log.front().kind == MapEvent::Select && r.log.front().stake == size_t(-1));
    r.Clear();
    CHECK(r.Button("Place stick##placestk") && r.st.placeStick);
    r.Click(0, p);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Add && r.log[0].stake == 3);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, r.WX(p)) && Near(r.log[0].z, r.WZ(p)));
    CHECK(r.log.size() == 1 && Near(r.log[0].y, 5 + 0.1 * r.WX(p), 1e-4));
    r.Clear();

    r.Click(0, r.Px(-25, 8));                            // off the map: the height is not known
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Add && std::isnan(r.log[0].y));
    r.Clear();

    r.in.selected = size_t(-1);
    r.Click(0, p);
    CHECK(r.log.size() == 1 && r.log[0].stake == size_t(-1));
    r.Clear();
    r.Click(1, p);                                       // right-click exits Place stick back to idle Edit
    CHECK(!r.st.placeStick && r.log.empty() && GImGui->OpenPopupStack.Size == 0);

    r.Click(1, r.Px(20, 0));                             // on a stick: its menu opens and selects it, nothing is added or moved
    CHECK(r.Count(MapEvent::Add) == 0 && r.Count(MapEvent::Move) == 0 && r.Count(MapEvent::Select) == 1 && GImGui->OpenPopupStack.Size == 1);
    r.Click(0, r.Px(5, 15)); r.Clear();                  // a click elsewhere closes it
    CHECK(GImGui->OpenPopupStack.Size == 0);

    const double cx = r.st.cx;
    r.Drag(1, p, Add(p, 60, 0));                         // a right-drag pans, it does not add
    CHECK(r.log.empty());
    CHECK(r.st.cx < cx - 3);
}

static void TestDelete() {
    Rig r;
    r.st.edit = true;
    r.in.selected = 4;
    r.Frame();
    r.Click(0, r.Px(10, 8));                             // focus the map
    CHECK(r.log.empty());
    r.Click(2, r.Px(20, 0));                             // middle-click on a stick does not delete
    CHECK(r.log.empty());

    r.Key(ImGuiKey_Delete, true);
    r.Frame(30);                                         // held: once
    r.Key(ImGuiKey_Delete, false);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Delete && r.log[0].stake == 4);
    r.Clear();

    r.in.selected = 99;                                  // no such stick
    r.Press(ImGuiKey_Delete);
    CHECK(r.log.empty());
    r.in.selected = 4;

    // another window has the focus: the key is not the map's
    ImGui::NewFrame();
    mapview::Draw(r.st, r.in, &r.open);
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::Begin("other"); ImGui::TextUnformatted("x"); ImGui::SetWindowFocus(); ImGui::End();
    ImGui::Render();
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, true);
    ImGui::NewFrame();
    ImGui::Begin("other"); ImGui::End();
    mapview::Draw(r.st, r.in, &r.open);
    CHECK(r.st.events.empty());
    ImGui::Render();
}

static void TestCancel() {
    Rig r;
    r.st.edit = true;
    r.Frame();
    const double cx = r.st.cx;

    r.Move(r.Px(20, 0));                                 // right-click during a drag: no Move, no Add, no pan
    r.Button(0, true);
    r.Move(r.Px(25, 5));
    r.Button(1, true);
    r.Button(1, false);
    r.Move(r.Px(28, 9));
    r.Button(0, false);
    r.Frame();
    CHECK(r.log.empty());
    CHECK(Near(r.st.cx, cx));
    CHECK(!r.st.drag.on);

    r.Move(r.Px(20, 0));                                 // the map shut under a drag, then opened again
    r.Button(0, true);
    r.Move(r.Px(25, 5));
    CHECK(r.st.drag.on);
    r.open = false; r.Frame(3);
    r.open = true; r.Frame(2);
    r.Button(0, false);
    r.Frame();
    CHECK(r.log.empty());
    CHECK(!r.st.drag.on);
    r.View(); r.Frame();

    r.Move(r.Px(20, 0));                                 // the same when the mod just stops calling Draw
    r.Button(0, true);
    r.Move(r.Px(25, 5));
    for (int i = 0; i < 3; i++) { ImGui::NewFrame(); ImGui::Render(); }
    ImGui::GetIO().AddMouseButtonEvent(0, false);
    r.Frame(3);
    CHECK(r.Count(MapEvent::Move) == 0);
    CHECK(!r.st.drag.on);
}

// MOVE ALL: the rigid offset's pure parts
static void TestExtent() {
    stake::Design d;
    CHECK(!mapview::SticksExtent(&d).ok && !mapview::SticksExtent(nullptr).ok);
    d.f.push_back({"Red road", false, {{0, 0, 10, 1, 1}, {20, 0, 11, 2, 2}, {40, 0, 12, 3, 3}}, 0});
    d.f.push_back({"Blue road", false, {{0, 20, 9, 1, 1}, {40, 20, 9, 2, 2}}, 1});
    d.f.push_back({"Blue road", false, {{-5, 30, 9, 3, 3}}, 1});
    const mapview::Extent e = mapview::SticksExtent(&d);
    CHECK(e.ok && e.sticks == 6 && e.colours == 2);
    CHECK(Near(e.x0, -5) && Near(e.x1, 40) && Near(e.z0, 0) && Near(e.z1, 30));
    double dx = 3, dz = -4;                              // inside: unchanged
    CHECK(!mapview::ClampOffset(e, -100, -100, 100, 100, &dx, &dz) && Near(dx, 3) && Near(dz, -4));
    dx = 70; dz = -120;                                  // past the edges: stops with the extent on them
    CHECK(mapview::ClampOffset(e, -100, -100, 100, 100, &dx, &dz) && Near(dx, 60) && Near(dz, -100));
    dx = -200; dz = 200;
    CHECK(mapview::ClampOffset(e, -100, -100, 100, 100, &dx, &dz) && Near(dx, -95) && Near(dz, 70));
    dx = 5; dz = 5;                                      // a map narrower than the design: no move on that axis
    CHECK(mapview::ClampOffset(e, 0, -100, 30, 100, &dx, &dz) && Near(dx, 0) && Near(dz, 5));
    dx = -3; dz = 0;                                     // a stick already off the map (x -5 < 0): never pushed further out
    CHECK(mapview::ClampOffset(e, 0, -100, 100, 100, &dx, &dz) && Near(dx, 0));
    dx = 10; dz = 0;                                     // ... but may come back in
    CHECK(!mapview::ClampOffset(e, 0, -100, 100, 100, &dx, &dz) && Near(dx, 10));
}

static void TestMoveAll() {
    Rig r;
    r.st.edit = true;
    r.Frame();
    const double cx = r.st.cx, cz = r.st.cz;
    CHECK(r.Button("Move all##mva"));
    CHECK(r.st.moveAll);
    r.Clear();

    // the empty map: a drag moves the whole design, not the view; one event on release, by the cursor's travel
    const ImVec2 from = r.Px(10, 8);
    r.Move(from); r.Button(0, true);
    r.Move(Add(from, 20, -10)); r.Move(Add(from, 50, -30));
    CHECK(r.log.empty() && r.st.all.on && r.st.all.moved);
    r.Button(0, false); r.Frame();
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::MoveAll);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 5) && Near(r.log[0].z, -3));
    CHECK(Near(r.st.cx, cx) && Near(r.st.cz, cz) && !r.st.all.on);
    r.Clear();

    // on a stick too (no single-stick Move)
    r.Drag(0, r.Px(20, 0), Add(r.Px(20, 0), 30, 0));
    CHECK(r.Count(MapEvent::MoveAll) == 1 && r.Count(MapEvent::Move) == 0);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, 3) && Near(r.log[0].z, 0));
    r.Clear();

    // the map's rectangle known: stops with the outermost stick on the edge (x 40 + 2 = 42)
    r.in.rect = true; r.in.rx0 = -10; r.in.rz0 = -50; r.in.rx1 = 42; r.in.rz1 = 50;
    r.Drag(0, r.Px(10, 8), Add(r.Px(10, 8), 50, 0));
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::MoveAll && Near(r.log[0].x, 2) && Near(r.log[0].z, 0));
    r.in.rect = false;
    r.Clear();

    // right-click cancels the drag and leaves MOVE ALL (CAD style); Esc cancels just the drag
    r.Move(from); r.Button(0, true); r.Move(Add(from, 30, 10));
    r.Button(1, true); r.Button(1, false); r.Move(Add(from, 40, 10));
    r.Button(0, false); r.Frame();
    CHECK(r.log.empty() && !r.st.all.on && !r.st.moveAll && r.st.edit);
    CHECK(Near(r.st.cx, cx));
    r.st.moveAll = true; r.Frame();
    r.Move(from); r.Button(0, true); r.Move(Add(from, 30, 10));
    r.Cancel(); r.Move(Add(from, 40, 10));
    r.Button(0, false); r.Frame();
    CHECK(r.log.empty() && !r.st.all.on);
    CHECK(Near(r.st.cx, cx) && r.st.moveAll);            // a cancelled move does not pan either; Esc keeps MOVE ALL

    // a plain right-click on the empty map leaves MOVE ALL (back to EDIT) and adds no stick
    r.Clear();
    r.Click(1, r.Px(10, 8));
    CHECK(!r.st.moveAll && r.st.edit && r.log.empty());
    r.st.moveAll = true; r.Frame();

    // MOVE ALL off: the empty map pans again; Alt+drag on a stick moves everything
    CHECK(r.Button("Move all##mva"));
    CHECK(!r.st.moveAll);
    r.Clear();
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Alt, true); r.Key(ImGuiKey_LeftAlt, true);
    r.Drag(0, r.Px(40, 20), Add(r.Px(40, 20), -20, 10));
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Alt, false); r.Key(ImGuiKey_LeftAlt, false);
    CHECK(r.Count(MapEvent::MoveAll) == 1 && r.Count(MapEvent::Move) == 0);
    CHECK(r.log.size() == 1 && Near(r.log[0].x, -2) && Near(r.log[0].z, 1));
    r.Clear();
    r.Drag(0, r.Px(10, 8), Add(r.Px(10, 8), 50, 0));     // plain drag on the empty map: a pan
    CHECK(r.log.empty() && r.st.cx < cx - 3);
    r.View(); r.Frame();

    // EDIT off: nothing held, no MoveAll
    r.st.moveAll = true; r.st.edit = false; r.Frame();
    r.Drag(0, r.Px(10, 8), Add(r.Px(10, 8), 50, 0));
    CHECK(r.Count(MapEvent::MoveAll) == 0);
}

static void TestClearAll() {
    Rig r;
    r.st.edit = true;
    r.Frame();
    CHECK(r.Button("###mmore"));
    auto clearAll = [&]() {
        if (!GImGui->OpenPopupStack.Size || !r.HoverIn(GImGui->OpenPopupStack.back().Window, "Clear all##clra")) return false;
        r.Button(0, true); r.Button(0, false); r.Frame();
        return true;
    };
    CHECK(clearAll());
    CHECK(r.st.clearAllArm && r.log.empty());
    r.Button(0, true); r.Button(0, false); r.Frame();
    CHECK(r.Count(MapEvent::ClearAll) == 1 && !r.st.clearAllArm);
    r.Clear();
    CHECK(clearAll() && r.st.clearAllArm);
    r.Frame(200);
    CHECK(!r.st.clearAllArm);
    CHECK(clearAll() && r.st.clearAllArm);
    r.Cancel(); r.Frame(2);
    CHECK(!r.st.clearAllArm && r.Count(MapEvent::ClearAll) == 0);
    stake::Design none; r.in.design = &none; r.Frame(2);
    CHECK(r.Button("###mmore"));
    clearAll(); clearAll();
    CHECK(!r.st.clearAllArm && r.Count(MapEvent::ClearAll) == 0);
}

static void TestDesignChanges() {
    Rig r;
    r.st.edit = true;
    r.Frame();

    r.Move(r.Px(20, 0));                                 // the design rebuilt in another order: the same stick
    r.Button(0, true);
    r.Move(r.Px(25, 5));
    std::swap(r.d.f[0], r.d.f[1]);
    r.al[0].feature = 1; r.al[1].feature = 0;
    r.Frame();
    r.Button(0, false);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Move && r.log[0].stake == 3);
    r.Clear();

    r.Move(r.Px(20, 0));                                 // the stick deleted while held: nothing
    r.Button(0, true);
    r.Move(r.Px(25, 5));
    r.d.f[1].pts.erase(r.d.f[1].pts.begin() + 1);
    r.Frame();
    r.Button(0, false);
    CHECK(r.log.empty());
    CHECK(!r.st.drag.on);

    r.in.design = nullptr;                               // and no design at all is fine
    r.st.placeStick = true; r.Frame();
    r.Click(0, r.Px(10, 8));
    r.Press(ImGuiKey_Delete);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Add && r.log[0].stake == size_t(-1));
}

// VEHICLE: the footprint lines up with the nearest road, Shift+right-click pins it (and lets it go), Ctrl+wheel turns it
// instead of zooming; in EDIT a right-click still adds a stick. GRADES and the bend check only draw.
static void TestVehicle() {
    Rig r;
    CHECK(r.Button("Vehicle##veh"));
    CHECK(r.st.vehicle && !r.st.vPinned && std::isnan(r.st.vAngle));
    CHECK(r.log.empty());

    // Off road, left-drag sets the free heading. Hover, jitter and panning do not change it.
    const auto centre = r.Px(20, 0);
    r.in.design = nullptr; r.in.aligns = nullptr;
    r.Move(centre); r.Button(0, true);
    for (const auto delta : {ImVec2(30,0), ImVec2(30,30), ImVec2(0,30), ImVec2(-30,30),
                             ImVec2(-30,0), ImVec2(-30,-30), ImVec2(0,-30), ImVec2(30,-30)}) {
        const auto at = ImGui::GetIO().MousePos;
        r.Move(Add(at, delta.x, delta.y));
        CHECK(Near(r.st.vShown, std::atan2(double(delta.y), double(delta.x)), 1e-6));
    }
    r.Move(Add(centre, 1, 0)); r.Button(0, false);
    r.Move(Add(centre, -10, 30));
    CHECK(Near(r.st.vShown, -turn::kPi / 4, 1e-6) && Near(r.st.cx, 20) && Near(r.st.cz, 0));
    r.Drag(2, centre, Add(centre, 50, 0));
    CHECK(r.st.cx < 17 && Near(r.st.vShown, -turn::kPi / 4, 1e-6) && r.log.empty());
    r.in.design = &r.d; r.in.aligns = &r.al; r.View(); r.Frame();

    r.Move(r.Px(10, 1)); r.Frame();                      // beside the red road (east): along it
    CHECK(Near(std::fabs(r.st.vShown), 0, 1e-6));
    r.Move(r.Px(30, 19)); r.Frame();                     // beside the blue road: east too
    CHECK(Near(std::fabs(r.st.vShown), 0, 1e-6));

    const ImVec2 p = r.Px(10, 8);
    r.Shift(true); r.Click(1, p); r.Shift(false);         // pin it
    CHECK(r.st.vPinned && Near(r.st.vx, r.WX(p)) && Near(r.st.vz, r.WZ(p)));
    CHECK(r.log.empty());                                // no Add: EDIT is off
    r.Move(r.Px(30, 8)); r.Frame();
    CHECK(r.st.vPinned && Near(r.st.vx, r.WX(p)));       // stays put when the mouse moves

    const double ppm = r.st.ppm;                         // Ctrl+wheel: a quarter turn in six notches, no zoom
    r.Key(ImGuiMod_Ctrl, true); r.Key(ImGuiKey_LeftCtrl, true);
    for (int i = 0; i < 6; i++) { ImGui::GetIO().AddMouseWheelEvent(0, 1); r.Frame(); }
    r.Key(ImGuiKey_LeftCtrl, false); r.Key(ImGuiMod_Ctrl, false);
    CHECK(Near(r.st.ppm, ppm));
    CHECK(Near(r.st.vAngle, turn::kPi / 2, 1e-6) && Near(r.st.vShown, turn::kPi / 2, 1e-6));
    ImGui::GetIO().AddMouseWheelEvent(0, 1); r.Frame();  // the wheel alone still zooms
    CHECK(r.st.ppm > ppm * 1.1);
    r.View(); r.Frame();

    r.Ctrl(true); r.Click(1, r.Px(30, 8)); r.Ctrl(false);   // Ctrl+right-click: along the road again, the pin stays
    CHECK(std::isnan(r.st.vAngle) && Near(std::fabs(r.st.vShown), 0, 1e-6));
    CHECK(r.st.vPinned && Near(r.st.vx, r.WX(p)) && Near(r.st.vz, r.WZ(p)));
    CHECK(r.log.empty());

    r.Click(1, r.Px(10, 8));                             // right-click again lets it go
    CHECK(!r.st.vPinned);
    r.Click(1, r.Px(10, 8));
    CHECK(!r.st.vehicle && r.log.empty());
    r.st.vehicle = true;
    const double cx = r.st.cx;
    r.Drag(1, p, Add(p, 60, 0));                         // a right-drag pans and does not pin
    CHECK(!r.st.vPinned && r.st.cx < cx - 3);
    r.View(); r.Frame();

    r.st.edit = true; r.st.placeStick = true; r.Frame(); // EDIT + Place stick: left-click adds, vehicle stays unpinned
    r.Click(0, r.Px(10, 8));
    CHECK(r.Count(MapEvent::Add) == 1 && !r.st.vPinned);
    r.st.placeStick = false; r.Clear();

    // EDIT: Shift+right-click pins and lets go, Ctrl+wheel turns, Ctrl+right-click lines up again; none of it adds,
    // moves or deletes a stick (on a stick or off one)
    const ImVec2 q = r.Px(10, 8), onStick = r.Px(20, 0);
    r.Shift(true); r.Click(1, q); r.Shift(false);
    CHECK(r.st.vPinned && Near(r.st.vx, r.WX(q)) && Near(r.st.vz, r.WZ(q)));
    r.Ctrl(true);
    ImGui::GetIO().AddMouseWheelEvent(0, 1); r.Frame();
    CHECK(Near(r.st.vAngle, turn::kPi / 12, 1e-6));
    r.Click(1, onStick);
    r.Ctrl(false);
    CHECK(std::isnan(r.st.vAngle) && r.st.vPinned);
    r.Shift(true); r.Click(1, onStick); r.Shift(false);
    CHECK(!r.st.vPinned);
    r.Shift(true); r.Click(1, onStick); r.Shift(false);   // pins on a stick too
    CHECK(r.st.vPinned);
    CHECK(r.log.empty());                                // no Add, Move, Delete or Select
    r.st.placeStick = true; r.Frame();
    r.Click(0, r.Px(10, 8));                             // Place stick left-click adds, and leaves the pin alone
    CHECK(r.Count(MapEvent::Add) == 1 && r.log.size() == 1 && r.st.vPinned);
    r.st.placeStick = false;
    r.st.vehicle = false; r.Clear();                     // idle Edit: right-click on open ground does not add
    r.Click(1, r.Px(10, 12));
    CHECK(r.Count(MapEvent::Add) == 0);
    r.st.vehicle = true; r.st.vPinned = false;
    r.st.edit = false; r.Clear();

    // the button beside VEHICLE names the design vehicle: a click opens the list, a right-click asks for the one before
    // (the mod then hands the map that vehicle)
    CHECK(r.Button("haul truck >##vp"));
    CHECK(r.st.vehiclesOpen && r.Count(MapEvent::Vehicle) == 0 && r.Count(MapEvent::ScanVehicles) == 1);
    r.st.vehiclesOpen = false;
    r.in.vehicle = &turn::kPreset[1]; r.Clear(); r.Frame();
    CHECK(r.Hover("###mlay"));                          // the preset button is in the LAYERS menu
    {
        const ImVec2 at = ImGui::GetIO().MousePos;
        r.Button(0, true); r.Button(0, false); r.Frame();
        CHECK(GImGui->OpenPopupStack.Size > 0 && r.HoverIn(GImGui->OpenPopupStack.back().Window, "dump truck >##vp"));
        r.Button(1, true); r.Button(1, false); r.Frame();
        r.Move(at); r.Button(0, true); r.Button(0, false); r.Frame(2);
        CHECK(GImGui->OpenPopupStack.Size == 0);
    }
    CHECK(r.Count(MapEvent::Vehicle) == 1 && r.log.back().area == -1 && r.log.back().name.empty() && !r.st.vehiclesOpen);
    r.in.vehicle = nullptr; r.Clear(); r.Frame();

    CHECK(r.st.lines && r.Button("Lines##ln") && !r.st.lines);
    CHECK(r.Button("Lines##ln") && r.st.lines);
    CHECK(r.Button("Grades##gr"));                       // GRADES and a vehicle that can't make the bends: draws, reports nothing
    CHECK(r.st.grades);
    turn::Vehicle big = turn::Make("haul truck", 0, 0, 0, 0);
    r.in.vehicle = &big;
    r.d.f[0].pts[1].y = 13;                              // a 15 % leg: at your own risk
    r.Frame(3);
    CHECK(r.log.empty());
    CHECK(r.Button("Vehicle##veh"));
    CHECK(!r.st.vehicle);
}

// SWEPT PATH: pick, rescan, pin, flip, turn and cancel. A drawing only: the design never changes. One choice of vehicle
// drives the drawing, the footprint and the bend checks.
static void TestSweptPath() {
    Rig r;
    auto points = [&] { std::vector<double> v; for (auto& f : r.d.f) for (auto& p : f.pts) v.insert(v.end(), {p.x, p.z, p.y, double(p.id)}); return v; };
    const auto before = points();
    auto text = [&] { std::string t; r.Frame(1, &t); return t; };
    CHECK(r.Button("Swept path##sweep"));
    CHECK(r.st.vehicle && r.st.sweep && !r.st.flipRoute && r.log.empty());
    r.Move(r.Px(10, 1)); r.Frame();
    CHECK(Near(r.st.vShown, 0));
    r.Move(r.Px(10, 10)); r.Frame();                     // no road within 6 m: straight, no crash
    CHECK(Near(r.st.vShown, 0));
    r.Drag(0, r.Px(10, 10), r.Px(5, 10));
    CHECK(Near(std::fabs(r.st.vShown), turn::kPi) && Near(r.st.cx, 20) && r.log.empty());
    r.Shift(true); r.Click(1, r.Px(5, 10)); r.Shift(false);
    r.Move(r.Px(10, 1)); // pinned off the route
    CHECK(r.st.vPinned && Near(std::fabs(r.st.vShown), turn::kPi));
    r.Shift(true); r.Click(1, r.Px(10, 1)); r.Shift(false);
    r.Frame();
    CHECK(!r.st.vPinned && Near(r.st.vShown, 0)); // road following resumes
    r.Shift(true); r.Click(1, r.Px(10, 1)); r.Shift(false);
    CHECK(r.st.vPinned && r.Button("Flip route##sweepflip"));
    CHECK(r.st.flipRoute && Near(std::fabs(r.st.vShown), turn::kPi));
    r.Move(r.Px(10, 1)); r.Frame();
    r.Ctrl(true); ImGui::GetIO().AddMouseWheelEvent(0, 1); r.Frame();
    CHECK(std::isfinite(r.st.vAngle));
    r.Click(1, r.Px(10, 1)); r.Ctrl(false);
    CHECK(std::isnan(r.st.vAngle) && r.st.vPinned);
    r.Click(1, r.Px(10, 1)); CHECK(!r.st.vPinned && !r.st.vehicle && !r.st.sweep);
    r.st.edit = true;
    CHECK(r.Button("Swept path##sweep"));
    r.Clear();
    r.Click(1, r.Px(0, 0));  // a bare right-click exits before the point menu can take it
    CHECK(!r.st.vehicle && !r.st.sweep && r.st.edit && r.log.empty() && GImGui->OpenPopupStack.empty());
    r.st.edit = false;
    CHECK(r.Button("Swept path##sweep") && r.st.vehicle && r.st.sweep);
    CHECK(r.Button("Vehicle##veh"));                     // over to the plain footprint, and back off
    CHECK(r.st.vehicle && !r.st.sweep && !r.st.vPinned);
    CHECK(r.Button("Vehicle##veh") && !r.st.vehicle && r.log.empty());

    // The list. Opening it before a scan asks for one. View mode allows it.
    CHECK(mapview::AllowedInView(MapEvent::ScanVehicles));
    CHECK(r.Button("Vehicles...##vehlist") && r.st.vehiclesOpen);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::ScanVehicles && r.log[0].area == 0);
    r.Clear();
    rig::Library lib;
    lib.scanned = true; lib.notice = "2 mod vehicles and trailers measured, 1 not available.";
    auto mod = [&](const char* id, const char* name, const char* like) {
        auto v = *lib.Find(like);
        v.id = id; v.name = name; v.source = "test v1"; v.stock = false;
        return v;
    };
    lib.all.push_back(mod("modtruck", "Mod truck", "truck"));
    lib.all.push_back(mod("modtrailer", "Mod trailer", "trailer"));
    lib.all.push_back(mod("broken", "Broken rig", "truck"));
    lib.all.back().problem = "Only one axle in its file."; lib.all.back().sec.clear();
    r.in.vehicles = &lib; r.Frame(2);
    auto t = text();
    CHECK(t.find(lib.notice) != t.npos && t.find("Broken rig: Only one axle in its file.") == t.npos);
    CHECK(r.Button("Not available##rigProblems"));
    t = text();
    CHECK(t.find("Broken rig: Only one axle in its file.") != t.npos);
    CHECK(r.Button("Not available##rigProblems"));
    auto pick = [&](const char* field, const char* label) {
        if (!r.Hover(field)) return false;
        r.Button(0, true); r.Button(0, false); r.Frame(2);
        if (!GImGui->OpenPopupStack.Size) return false;
        auto* popup = GImGui->OpenPopupStack.back().Window;
        if (!r.HoverIn(popup, label)) return false;
        r.Button(0, true); r.Button(0, false); r.Frame(2);
        return !GImGui->OpenPopupStack.Size;
    };
    turn::Vehicle design;
    auto use = [&](const std::string& key) {            // what the mod does with the choice
        const auto* v = rig::FindKey(lib, key);
        if (!v) { CHECK(false); return; }
        design = v->stock ? turn::kPreset[turn::Find(v->name)] : rig::Footprint(*v);
        r.in.vehicle = &design; r.in.vehicleKey = rig::Key(*v);
    };
    r.Clear();
    CHECK(pick("##rigTow", "Mod truck##vt.modtruck"));
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Vehicle && r.log[0].name == "mod:modtruck");
    CHECK(r.st.vehicle && r.st.sweep && r.st.rigNotice.empty());
    use("mod:modtruck"); r.Clear(); r.Frame(2);
    CHECK(pick("##rigTrailer", "Mod trailer##vr.modtrailer") && r.st.rigTrailer == "modtrailer");
    r.Move(r.Px(10, 1));
    t = text();
    CHECK(t.find("Straight length") != t.npos && t.find("Not available") != t.npos);
    auto shot = [&] { r.Frame(); int n = 0; for (auto* l : ImGui::GetDrawData()->CmdLists) n += l->VtxBuffer.Size; return n; };
    const int combo = shot();
    r.st.rigTrailer.clear();
    CHECK(shot() < combo);                               // the trailer was drawn
    r.st.rigTrailer = "modtrailer"; r.Frame();

    // A tow vehicle without a hitch drops the trailer and says so.
    CHECK(pick("##rigTow", "dump truck##vt.hooklift"));
    CHECK(r.log.size() == 1 && r.log[0].name == "dump truck");
    use("dump truck"); r.Clear(); r.Frame();
    CHECK(r.st.rigTrailer.empty() && r.st.rigNotice.find("does not hitch") != std::string::npos);
    use("mod:modtruck"); r.st.rigTrailer = "modtrailer"; r.st.rigNotice.clear(); r.Frame();
    CHECK(r.st.rigNotice.empty() && r.log.empty());

    // The footprint is the same vehicle. Changing it while the footprint is up does not start the swept path.
    r.st.sweep = false; r.Frame();
    CHECK(text().find("Mod truck") != std::string::npos);
    CHECK(pick("##rigTow", "loader##vt.large_loader") && r.st.vehicle && !r.st.sweep);
    CHECK(r.log.size() == 1 && r.log[0].name == "loader");
    r.Clear();
    CHECK(r.Button("Mod truck >##vp") && r.st.vehiclesOpen && r.log.empty());   // already open and scanned
    r.st.sweep = true; r.Frame();

    // Rescan asks again. What it removes or can't measure is dropped with a note.
    CHECK(r.Button("Rescan##vehscan") && r.Count(MapEvent::ScanVehicles) == 1 && r.log.back().area == 0);
    CHECK(r.Button("Use current##vehuse") && r.Count(MapEvent::ScanVehicles) == 2 && r.log.back().area == 1);
    rig::Library next;
    next.scanned = true;
    r.in.vehicles = &next; r.Clear();
    r.in.vehicle = nullptr; r.in.vehicleKey = "haul truck"; // the mod's own fallback, with its reason
    r.in.vehicleNotice = rig::Missing(next, "mod:modtruck") + " Using the haul truck.";
    CHECK(text().find("modtruck is no longer loaded. Using the haul truck.") != std::string::npos);
    CHECK(r.st.rigTrailer.empty() && r.st.rigNotice.find("modtrailer is no longer loaded") != std::string::npos);
    r.in.vehicleNotice.clear();
    r.in.vehicleKey = "mod:broken"; r.in.vehicles = &lib; r.Frame();   // never drawn from a list entry without sizes
    use("mod:modtruck");
    lib.useSeq = 1; r.st.vehicle = r.st.sweep = false; r.Frame();
    CHECK(r.st.sweep && r.st.rigNotice.empty());         // Use current shows it
    r.st.vehicle = r.st.sweep = false; r.Frame();
    CHECK(!r.st.vehicle);                                // once
    CHECK(r.Button("Close##vehcls") && !r.st.vehiclesOpen);
    CHECK(r.log.empty() && points() == before);
}

// Clearance reads the road's own width: whole road, then one leg, then the banked surface's stations.
static void TestSharedRoadWidth() {
    // Another player's road is drawn and measured at the default width it was built with, not at mine.
    Rig r;
    r.in.roadWidth = 6;
    r.al = {align::Build(r.d.f[0], 0, [](const stake::P&) { return 15.; }, 5)};
    std::vector<bank::Surface> banks{bank::Make(r.al[0], 0, 20)};
    banks[0].designWidth = 9;
    r.in.banks = &banks;
    auto at = [&] { const auto road = mapview::FindRigRoad(r.in, r.st, {10, 1}); return road.surface ? mapview::RigRoadWidth(r.in, road, road.hit.at) : -1; };
    CHECK(Near(at(), 6));                                // Game stakes keep the map's width
    r.in.independent = true;
    CHECK(Near(at(), 9) && r.in.SurfaceWidth(banks[0]) == 9);
    r.in.banks = nullptr;
}
static void TestRigRoadWidth() {
    Rig r;
    r.in.roadWidth = 6;
    auto at = [&](double x, double z) { const auto road = mapview::FindRigRoad(r.in, r.st, {x, z}); return road.hit.road ? mapview::RigRoadWidth(r.in, road, road.hit.at) : -1; };
    CHECK(Near(at(10, 1), 6) && at(10, 10) == -1);
    r.in.roadDefaultWidth = [](const stake::Feature& f) { return f.area == 0 ? 8. : 7.; };
    CHECK(Near(at(10, 1), 8) && Near(at(10, 19), 7));
    r.in.segmentWidth = [](int area, uint32_t a, uint32_t b, double w) { return area == 0 && a == 2 && b == 3 ? 5. : w; };
    CHECK(Near(at(10, 1), 8) && Near(at(30, 1), 5));
    r.st.mapHide.Toggle(0);
    CHECK(at(10, 1) == -1);                              // a hidden road is not followed
    r.st.mapHide.Toggle(0);
    r.al[0].path = {r.d.f[0].pts[0], r.d.f[0].pts[2]};
    std::vector<bank::Surface> banks(2);
    bank::El e{}; e.ax = 0; e.az = 0; e.bx = 40; e.bz = 0; e.tx = 1; e.len = 40;
    banks[0].el = {e}; banks[0].total = banks[0].roadEnd = 40; banks[0].widths = {{0, 4}, {40, 8}};
    r.in.banks = &banks;
    CHECK(Near(at(20, 1), 6, .01) && Near(at(40, 1), 8, .01));
}

static void TestGridZoom() {                       // samples kept across a zoom (cell x2 or /2)
    auto fill = [](mapview::Grid& g) { g.Fill(1 << 30, [](double x, double z) { return float(x * 10 + z); }); };
    mapview::Grid fine; fine.Make(0, 0, 8, 8, 0.5); fill(fine);
    mapview::Grid coarse; coarse.Make(0, 0, 8, 8, 1.0); coarse.CopyFrom(fine);
    CHECK(coarse.left == 0);                         // zoom out: every coarse point was in the fine grid
    bool ok = true;
    for (size_t a = 0; a < coarse.Size(); a++) ok = ok && coarse.y[a] == float(coarse.X(int(a % coarse.w)) * 10 + coarse.Z(int(a / coarse.w)));
    CHECK(ok);
    mapview::Grid finer; finer.Make(0, 0, 8, 8, 0.25); finer.CopyFrom(fine);
    CHECK(finer.left == finer.Size() - fine.Size()); // zoom in: every other point, both ways
    mapview::Grid odd; odd.Make(0, 0, 8, 8, 0.75); odd.CopyFrom(fine);
    CHECK(odd.left == odd.Size());                   // not a power of 2: nothing shared
}

static void TestRampAndBands() {
    auto R = [](ImU32 c) { return int((c >> IM_COL32_R_SHIFT) & 0xFF); };
    auto G = [](ImU32 c) { return int((c >> IM_COL32_G_SHIFT) & 0xFF); };
    auto B = [](ImU32 c) { return int((c >> IM_COL32_B_SHIFT) & 0xFF); };
    auto A = [](ImU32 c) { return int((c >> IM_COL32_A_SHIFT) & 0xFF); };

    // zero = paper tint, NaN = transparent
    const ImU32 c0 = mapview::RampColour(0.0);
    CHECK(R(c0) == 246 && G(c0) == 236 && B(c0) == 196 && A(c0) == 16);
    CHECK(mapview::RampColour(std::numeric_limits<double>::quiet_NaN()) == 0);

    // diverging: cut is redder, fill is bluer, alpha symmetric and strictly increasing up to kRampMax
    const double ds[] = {0.0, 0.1, 0.3, 0.75, 1.5, 3.0};
    for (size_t i = 1; i < std::size(ds); i++) {
        const ImU32 cut = mapview::RampColour(ds[i]);
        const ImU32 fill = mapview::RampColour(-ds[i]);
        const ImU32 prev = mapview::RampColour(ds[i - 1]);
        CHECK(R(cut) > B(cut));
        CHECK(B(fill) > R(fill));
        CHECK(A(cut) == A(fill));
        CHECK(A(cut) > A(prev));
    }
    // saturation past kRampMax
    CHECK(mapview::RampColour(mapview::kRampMax) == mapview::RampColour(10.0));
    CHECK(mapview::RampColour(-mapview::kRampMax) == mapview::RampColour(-10.0));

    // band indexing and quantization
    CHECK(mapview::BandIndex(0.0, 0.25) == 0);
    CHECK(mapview::BandIndex(0.02, 0.25) == 0);
    CHECK(mapview::BandIndex(-0.02, 0.25) == 0);
    CHECK(mapview::BandIndex(0.05, 0.25) == 1);
    CHECK(mapview::BandIndex(0.24, 0.25) == 1);
    CHECK(mapview::BandIndex(0.26, 0.25) == 2);
    CHECK(mapview::BandIndex(-0.05, 0.25) == -1);
    CHECK(mapview::BandIndex(-0.26, 0.25) == -2);

    CHECK(Near(mapview::QuantizeBand(0.01, 0.25), 0.0, 1e-9));
    CHECK(Near(mapview::QuantizeBand(0.05, 0.25), 0.125, 1e-9));
    CHECK(Near(mapview::QuantizeBand(0.26, 0.25), 0.375, 1e-9));
    CHECK(Near(mapview::QuantizeBand(-0.26, 0.25), -0.375, 1e-9));
    CHECK(std::isnan(mapview::QuantizeBand(std::numeric_limits<double>::quiet_NaN(), 0.25)));
    CHECK(mapview::BandColour(std::numeric_limits<double>::quiet_NaN(), 0.25) == 0);

    // band colour constant within a band, distinct across band boundary (0.1, 0.25, 0.5 m)
    for (double step : mapview::kBandSteps) {
        CHECK(mapview::BandColour(step * 1.1, step) == mapview::BandColour(step * 1.9, step));
        CHECK(mapview::BandColour(step * 0.9, step) != mapview::BandColour(step * 1.1, step));
        CHECK(mapview::BandColour(-step * 1.1, step) == mapview::BandColour(-step * 1.9, step));
    }
}

static void TestShadeAndCfContours() {
    Rig r;
    // defaults match the classic look
    CHECK(r.st.shade == mapview::ShadeClassic);
    CHECK(r.st.bandStep == 1);
    CHECK(!r.st.cfContours);
    CHECK(!r.st.design.w && !r.st.designNext.w); // hidden layers do not sample
    CHECK(!r.Hover("Cut/fill##cftb"));
    CHECK(r.Button("Cut / fill") && r.st.tint);
    r.Frame(10);                                         // let ground and design grids finish
    const double classicCell = r.st.design.cell;
    CHECK(classicCell > 0);

    // cycle Shade: classic -> smooth -> bands -> classic
    CHECK(r.Button("Shade: classic##shade"));
    CHECK(r.st.shade == mapview::ShadeSmooth);
    r.Frame(15);                                         // finer design grid builds & swaps in
    CHECK(r.st.design.cell > 0 && r.st.design.cell < classicCell);

    CHECK(r.Button("Shade: smooth##shade"));
    CHECK(r.st.shade == mapview::ShadeBands);
    r.Frame(2);

    // cycle Band step: 0.25 -> 0.5 -> 0.1 -> 0.25
    CHECK(r.Button("Band 0.25##band"));
    CHECK(r.st.bandStep == 2);
    CHECK(r.Button("Band 0.5##band"));
    CHECK(r.st.bandStep == 0);
    CHECK(r.Button("Band 0.1##band"));
    CHECK(r.st.bandStep == 1);

    CHECK(r.Button("Shade: bands##shade"));
    CHECK(r.st.shade == mapview::ShadeClassic);

    // cut / fill contours: make ground cross the red road (design ~10..12 m) so daylight (0) exists
    r.in.ground = [](float x, float, float* y) { *y = 9.0f + 0.15f * x; return true; };
    r.st.ground = r.st.groundNext = mapview::Grid();
    CHECK(r.Button("C/F lines##cf"));
    CHECK(r.st.cfContours);
    r.Frame(20);
    CHECK(!r.st.cfSegs.empty());
    bool hasZero = false, hasCut = false, hasFill = false;
    for (auto& s : r.st.cfSegs) {
        if (std::fabs(s.level) < 1e-4f) hasZero = true;
        else if (s.level > 0) hasCut = true;
        else hasFill = true;
    }
    CHECK(hasZero && hasCut && hasFill);

    // turning off clears cached segments
    CHECK(r.Button("C/F lines##cf"));
    CHECK(!r.st.cfContours);
    r.Frame(1);
    CHECK(r.st.cfSegs.empty());
}

// A finer grid of the same surface must not drop the interval: over the cap, the trace samples coarser first.
static void TestTraceCappedKeepsInterval() {
    auto make = [](double cell) {
        mapview::Grid g; g.Make(-20, -20, 20, 20, cell);
        for (int j = 0; j < g.h; j++) for (int i = 0; i < g.w; i++) {
            const double x = g.X(i), z = g.Z(j);
            g.y[size_t(j) * size_t(g.w) + size_t(i)] = float(0.1 * x + 0.05 * z + std::sin(x * 0.3));
        }
        return g;
    };
    const mapview::Grid coarse = make(0.25), fine = make(0.125);
    std::vector<contour::Seg> segs;
    const size_t coarseN = coarse.Trace(0.25).size();
    CHECK(fine.Trace(0.25).size() > coarseN);            // the finer grid needs more segments
    const double got = mapview::TraceCapped(fine, 0.25, coarseN, segs);
    CHECK(Near(got, 0.25));                               // same interval, on the halved grid
    CHECK(segs.size() <= coarseN && !segs.empty());
    const mapview::Grid h = mapview::Halved(fine);
    CHECK(Near(h.cell, 0.25) && h.X(0) >= fine.X(0) - 1e-9 && h.Z(0) >= fine.Z(0) - 1e-9);
    CHECK(Near(h.y[0], coarse.y[size_t(std::llround((h.Z(0) - coarse.Z(0)) / 0.25)) * coarse.w + size_t(std::llround((h.X(0) - coarse.X(0)) / 0.25))]));
    CHECK(mapview::TraceCapped(fine, 0.25, 10, segs) > 0.25);   // a tiny cap still coarsens the interval
}

// the IMPORT panel: the last 7 days by default, ALL FILES for the rest, in a scrolling region; PLANT's index is into
// the full list either way
static ImGuiWindow* ImportsChild() {
    for (ImGuiWindow* w : GImGui->Windows)
        if (w->ParentWindow && !w->Hidden && strstr(w->Name, "##survey_design_map/") && strstr(w->Name, "##imports")) return w;
    return nullptr;
}
static bool PlantRow(Rig& r, int i, const char* label = "Plant") {
    ImGuiWindow* c = ImportsChild();
    if (!c) return false;
    const ImGuiID id = ImHashStr(label, 0, ImHashData(&i, sizeof i, c->ID));
    for (float sy = 0; sy <= c->ScrollMax.y + 1; sy += 20) {
        c->Scroll.y = std::min(sy, c->ScrollMax.y); r.Frame(2);
        c = ImportsChild(); if (!c) return false;
        for (float y = c->Pos.y + 2; y < c->Pos.y + c->Size.y; y += 5)
            for (float x = c->Pos.x + (strcmp(label, "Plant") ? 4 : c->Size.x * 0.5f); x < c->Pos.x + c->Size.x; x += 6) {
                r.Move(ImVec2(x, y));
                if (GImGui->HoveredId == id) { r.Button(0, true); r.Button(0, false); r.Frame(); return true; }
            }
    }
    return false;
}
static void TestDesignSyncMenu() {
    // Both source views have a route to the basic controls, without a selection,
    // the beta test panel, or permission to change Game stakes.
    auto press=[](Rig& r,const char* label,const char* scope=nullptr) {
        r.in.isMultiplayer=true;
        r.in.autoSync=true;
        r.in.syncPlayer=2;
        r.in.networkStatus="Connected";
        r.in.selected=size_t(-1);
        r.Frame(3);
        CHECK(r.Button("###point_sharing"));
        if (!GImGui->OpenPopupStack.Size) { CHECK(false); return; }
        auto* window=GImGui->OpenPopupStack.back().Window;
        CHECK(window && window->Pos.y+window->Size.y<=ImGui::GetIO().DisplaySize.y);
        if (!r.HoverIn(window,label,scope)) { CHECK(false); return; }
        r.Button(0,true); r.Button(0,false); r.Frame();
    };
    for (bool points : {false,true}) {
        Rig r({1280,800});
        r.in.independent=points; r.in.canSwitchSource=true; r.in.followingHost=!points;
        press(r,"##crew_owners");
        CHECK(r.Count(MapEvent::GroupOwners)==1 && !r.Count(MapEvent::DesignSync) && !r.Count(MapEvent::Redo));
    }
    {
        Rig r({1280,800}); r.in.canSwitchSource=true;
        press(r,"Open S&D points");
        CHECK(r.Count(MapEvent::SwitchSource)==1 && !r.Count(MapEvent::DesignSync));
    }
    {
        Rig r({1280,800}); r.in.independent=true; r.in.canSwitchSource=true;
        press(r,"##crew_sync");
        CHECK(r.Count(MapEvent::DesignSync)==1 && r.log.back().name=="manual");
    }
    {
        Rig r({1280,800}); r.in.canSwitchSource=false;
        press(r,"Share driver labels this session");
        CHECK(r.Count(MapEvent::DesignSync)==1 && r.log.back().name=="drivers" && r.log.back().area==1);
    }
    {
        Rig r({1280,800}); r.in.independent=r.in.canSwitchSource=true;
        r.in.sharing.needsSave=true;
        press(r,"Export##crew");
        CHECK(r.Count(MapEvent::Export)==1 && !r.Count(MapEvent::DesignSync));
    }
    // Each reason sits under the disabled box. A first save, an unlinked draft and a rejoin never read alike.
    const auto menuText=[](Rig& r) {
        r.in.isMultiplayer=r.in.canSwitchSource=true;
        r.Frame(3);
        CHECK(r.Button("###point_sharing"));
        std::string text;
        r.Frame(2,&text);
        std::replace(text.begin(),text.end(),'\n',' '); std::erase(text,'\r');
        for (size_t at; (at=text.find("  "))!=text.npos;) text.erase(at,1);
        return text;
    };
    const auto shows=[](const std::string& text,const char* part) { return text.find(part)!=text.npos; };
    for (bool points : {false,true}) for (int state=0; state<4; ++state) {
        Rig r({1280,800});
        r.in.independent=points; r.in.syncPlayer=state==3 ? 2 : 0;
        r.in.sharing.firstSave=state==0;
        r.in.sharing.needsSave=state<2;
        r.in.sharing.again=state==3;
        r.in.sharing.ready=points && state>1;
        const auto text=menuText(r);
        CHECK(shows(text,"Save the game first.")==(state==0));
        CHECK(shows(text,"Unlinked draft. These points")==(points && state==1));
        CHECK(shows(text,"Sharing turned off when you left")==(state==3));
        if (points && state<2) {
            const auto box=text.find("Share my project this session");
            const auto reason=text.find(state ? "Unlinked draft. These points" : "Save the game first.");
            CHECK(box<reason && reason-box<40);
            CHECK(reason<text.find("Your project is private."));
        }
    }
    {   // The host is told which connected player has nothing to show, and why, before sharing anything itself.
        Rig r({1280,800});
        r.in.independent=true; r.in.syncPlayer=0;
        r.in.sharing.ready=true; r.in.sharing.connected=2;
        r.in.sharing.editors={{2,123,false},{5,456,false}};
        r.in.sharing.projects={{2,false}};
        const auto text=menuText(r);
        CHECK(shows(text,"P2 View only") && shows(text,"P5 Not sharing") && !shows(text,"P2 Not sharing"));
        CHECK(shows(text,"that player must open S&D points and share again"));
        CHECK(!shows(text,"Allow P2 to edit") && !shows(text,"Revoke all"));
    }
    // Exercise the actual S&D toolbar menu and both consent actions, including
    // a receiver with Game stakes Auto sync running in the background.
    for (bool shared : {false,true}) {
        Rig r({1280,800});
        r.in.isMultiplayer=true; r.in.syncPlayer=shared ? 0 : 2;
        r.in.canSwitchSource=r.in.independent=r.in.autoSync=true;
        r.in.sharing.ready=true; r.in.sharing.active=shared;
        r.in.sharing.connected=1;
        r.in.sharing.editors={{2,123,false}};
        r.in.sharing.projects={{shared ? 2 : 0,true}};
        r.Frame(3);
        CHECK(r.Button("###point_sharing"));
        CHECK(GImGui->OpenPopupStack.Size && r.HoverIn(GImGui->OpenPopupStack.back().Window,
            shared ? "##crew_allow" : "Share my project this session"));
        r.Button(0,true); r.Button(0,false); r.Frame();
        CHECK(r.Count(MapEvent::DesignSync)==1 && r.log.back().name==(shared ? "points_edit":"points_share") &&
              r.log.back().area==1 && r.in.autoSync);
        if (shared) CHECK(r.log.back().editConnections==std::vector<uint64_t>{123});
    }
    for (bool revoke : {false,true}) {
        Rig r({1280,800});
        r.in.canSwitchSource=r.in.independent=r.in.sharing.ready=r.in.sharing.active=true;
        r.in.sharing.connected=2;
        r.in.sharing.editors={{1,123,false},{3,456,true}};
        press(r,revoke ? "Allow P3 to edit" : "Allow P1 to edit",revoke ? "456" : "123");
        CHECK(r.Count(MapEvent::DesignSync)==1 && r.log.back().name=="points_edit" &&
              r.log.back().editConnections==std::vector<uint64_t>{revoke ? 456ull : 123ull} &&
              r.log.back().area==!revoke);
    }
    // Both bulk actions name the whole listed roster. Each is off when it would change nothing.
    for (int granted=0; granted<3; ++granted) for (bool allow : {false,true}) {
        Rig r({1280,800});
        r.in.canSwitchSource=r.in.independent=r.in.sharing.ready=r.in.sharing.active=true;
        r.in.sharing.connected=3; // one connected player is not identified yet and is not listed
        r.in.sharing.editors={{1,123,granted>0},{3,456,granted>1}};
        press(r,allow ? "##crew_allow" : "##crew_revoke");
        const bool acts=allow ? granted<2 : granted>0;
        CHECK(r.Count(MapEvent::DesignSync)==size_t(acts));
        const std::vector<uint64_t> listed{123,456};
        if (acts) CHECK(r.log.back().name=="points_edit" && r.log.back().area==int(allow) &&
                        r.log.back().editConnections==listed);
    }
    for (int player : {0,4,7}) for (bool on : {false,true}) {
        Rig r;
        r.in.isMultiplayer=true; r.in.syncPlayer=player;
        r.in.autoSync=on; r.in.networkStatus=on ? "Connected" : "Manual snapshots";
        CHECK(r.Button(on ? "Auto sync: on##syncAuto" : "Auto sync: off##syncAuto"));
        CHECK(r.Count(MapEvent::DesignSync)==1 && r.log.back().name==(on ? "manual" : "auto"));
    }
    for (int player : {0,2}) {
        Rig r;
        r.in.isMultiplayer = true;
        r.in.syncPlayer = player;
        CHECK(r.Button(player ? "Open snapshot" : "Export design"));
        CHECK(r.Count(MapEvent::DesignSync) == 1);
        CHECK(!r.log.empty() && r.log.back().name == (player ? "open" : "export") && r.log.back().value.empty());
    }
    for (bool exported : {false,true}) {
        Rig r;
        r.in.isMultiplayer = true;
        r.in.syncPlayer = 0;
        r.in.syncSurvey = true;
        r.in.syncExported = exported;
        if (exported) r.in.syncStatus="Exported r1\nhost-12345678-r1.sdsync";
        CHECK(r.Button(exported ? "Open share folder" : "Export with survey"));
        CHECK(!r.log.empty() && r.log.back().name == (exported ? "folder" : "survey"));
    }
    for (const char* menu : {"###mfile","###mqty"}) {
        Rig r;
        r.in.isMultiplayer = true;
        r.in.syncPlayer = 2;
        r.in.followingHost = true;
        r.in.syncStatus = "Host snapshot r1";
        r.in.syncChecks = {{"Game stakes","MATCH"},{"Engineering settings","MATCH"},{"Road overrides","MATCH"},
            {"Road geometry","MATCH"},{"Design view","MATCH"},{"Original ground","MATCH"}};
        r.in.syncQuantities = "Original HOST abcd1234 | Remaining LIVE";
        CHECK(r.Hover(menu));
        r.Button(0,true); r.Button(0,false); r.Frame(2);
        std::string text;
        r.Frame(1,&text);
        CHECK(text.find("Original HOST abcd1234")!=text.npos);
        const bool file = !strcmp(menu,"###mfile");
        if (file) {
            CHECK(text.find("Engineering settings")!=text.npos && text.find("MATCH")!=text.npos);
            CHECK(text.find("Original ground")!=text.npos && text.find("Road geometry")!=text.npos);
        } else {
            CHECK(text.find("Host tolerance")!=text.npos);
        }
        // Paper buttons use the draw list. Exercise the actual hit target.
        CHECK(GImGui->OpenPopupStack.Size && r.HoverIn(GImGui->OpenPopupStack.back().Window,
              file ? "Close snapshot" : "Refresh quantities"));
        r.Button(0,true); r.Button(0,false); r.Frame();
        if (file) CHECK(!r.log.empty() && r.log.back().name=="stop");
        else CHECK(r.st.refreshVolumes && r.st.tolerance==.03);
    }
}
static void TestImportPanel() {
    TestDesignSyncMenu();
    {
        Rig guest;
        guest.in.independent = guest.in.isMultiplayer = true;
        guest.in.syncPlayer = 1;
        guest.Frame(2);
        std::vector<mapview::ImportItem> prior(1);
        prior[0].file = "Guest project"; prior[0].date = "Jan 1 18:22"; prior[0].verdict = 0;
        guest.in.imports = &prior;
        guest.st.importOpen = guest.st.importRecovery = guest.st.importAll = true;
        guest.st.edit = false;
        guest.Frame(2);
        CHECK(guest.Button("Edit"));
        CHECK(guest.st.edit && guest.st.importOpen);
        guest.Clear();
        CHECK(PlantRow(guest,0,"Add"));
        CHECK(guest.Count(MapEvent::Import)==1 && guest.log.back().stake==0);
        guest.in.importArmed = 0;
        guest.in.sharing.active = true;
        guest.Frame(2); guest.Clear();
        PlantRow(guest,0,"Sure? add");
        CHECK(guest.Count(MapEvent::Import)==0);
        guest.in.sharing.active = false;
        guest.Frame(2);
        CHECK(PlantRow(guest,0,"Sure? add"));
        CHECK(guest.Count(MapEvent::Import)==1);
    }
    const long long now = 1765600000, day = 86400;
    mapview::ImportItem a; a.when = now - day;
    CHECK(mapview::Recent(a, now));
    a.when = now - 7 * day; CHECK(mapview::Recent(a, now));
    a.when = now - 7 * day - 1; CHECK(!mapview::Recent(a, now));
    a.when = now + day; CHECK(mapview::Recent(a, now));           // a clock that is off
    a.when = 0; CHECK(mapview::Recent(a, now));                   // time not known
    a.when = now - 30 * day; CHECK(mapview::Recent(a, 0));        // no clock: everything

    Rig r; r.st.edit = true;
    std::vector<mapview::ImportItem> files;
    for (int i = 0; i < 12; i++) {                       // newest first: 3 of this week, 9 older
        mapview::ImportItem it;
        char n[32]; snprintf(n, sizeof n, "site_%02d.dtdesign", i); it.file = n;
        it.about = "Flower Hill, 12 sticks: Red road 12"; it.fit = "same terrain"; it.verdict = 1;
        it.when = i < 3 ? now - i * day : now - (10 + i) * day; it.date = "Dec 1 08:00";
        files.push_back(it);
    }
    r.in.imports = &files; r.in.now = now;
    CHECK(r.Button("Import##imp"));
    CHECK(r.st.importOpen && r.Count(MapEvent::ImportScan) == 1);
    r.Frame(2);
    ImGuiWindow* c = ImportsChild();
    CHECK(c != nullptr);
    if (c) CHECK(c->ScrollMax.y == 0);                   // 3 rows: no scrolling
    r.Clear();
    CHECK(PlantRow(r, 2));
    CHECK(r.Count(MapEvent::Import) == 1 && r.log.back().kind == MapEvent::Import && r.log.back().stake == 2);
    CHECK(!PlantRow(r, 5));                              // older: not listed
    files[0].padMaxEdge = 20;
    r.in.settings.padMaxEdgeM = 0;
    r.Clear(); r.Frame(2);
    CHECK(PlantRow(r, 0));
    CHECK(r.Count(MapEvent::Import) == 1 && r.Count(MapEvent::Setting) == 0);
    r.Clear();
    CHECK(PlantRow(r, 0, "Apply to all pads"));
    CHECK(r.Count(MapEvent::Import) == 0 && r.Count(MapEvent::Setting) == 1 &&
          r.log.back().name == "pad max edge m" && r.log.back().value == "20");
    files[0].padMaxEdge = -1;
    r.Frame(2);

    CHECK(r.Button("All files (12)##impall"));
    CHECK(r.st.importAll);
    r.Frame(2);
    c = ImportsChild();
    CHECK(c != nullptr);
    if (c) { CHECK(c->ScrollMax.y > 0); CHECK(c->Size.y <= std::floor(4.5f * 52) + 1); }
    r.Clear();
    CHECK(PlantRow(r, 11));                              // the last one, scrolled to
    CHECK(r.Count(MapEvent::Import) == 1 && r.log.back().stake == 11);
    CHECK(r.Button("Last 7 days##imp7"));
    CHECK(!r.st.importAll);

    // the HOW TO SHARE slip opens and closes
    CHECK(r.Button("How to share##help"));
    CHECK(r.st.helpOpen);
    CHECK(r.Button("Close##help"));
    CHECK(!r.st.helpOpen);

    // Issue #23: FILE menu stays inside window bounds, closes after action, and IMPORT panel has folder/refresh/close
    r.Clear();
    CHECK(r.Button("File  v###mfile"));
    r.Frame(2);
    CHECK(r.st.fileMenuRect.z > r.st.fileMenuRect.x);
    CHECK(r.st.fileMenuRect.x >= 0.0f && r.st.fileMenuRect.z <= r.st.win.x + r.st.win.w + 1.0f);
    r.Click(0, r.Px(10, 8)); r.Frame(); r.Clear(); CHECK(r.Button("Share folder##impsrc1"));
    CHECK(r.st.importFromShare && r.Count(MapEvent::ImportScan) == 1 && r.log.back().area == 1);
    r.Clear();
    CHECK(r.Button("Refresh##impref"));
    CHECK(r.Count(MapEvent::ImportScan) == 1 && r.log.back().area == 1);
    r.Clear();
    CHECK(r.Button("Open folder##impdir"));
    CHECK(r.Count(MapEvent::ImportFolder) == 1 && r.log.back().area == 1);
    r.Clear();
    CHECK(r.Button("Import folder##impsrc0"));
    CHECK(!r.st.importFromShare && r.Count(MapEvent::ImportScan) == 1 && r.log.back().area == 0);
    r.in.independent = true; r.Frame(2); r.Clear();
    CHECK(r.Button("Recovery##impsrc2"));
    CHECK(r.st.importRecovery && r.Count(MapEvent::ImportScan) == 1 && r.log.back().area == 2);
    r.Clear();
    CHECK(r.Button("Refresh##impref"));
    CHECK(r.Count(MapEvent::ImportScan) == 1 && r.log.back().area == 2);
    CHECK(r.Button("Import folder##impsrc0"));
    CHECK(r.st.ImportSource() == 0);
    r.in.independent = false; r.Frame(2);
    CHECK(r.Button("Close##impcls"));
    CHECK(!r.st.importOpen);

    // Export confirmation uses the same banner in the windowed and full-screen map.
    r.in.notice = "Exported 12 sticks. To share: send share\\site_01.dtdesign";
    r.st.full = false;
    r.Frame(2);
    CHECK(r.st.noticeDrawn);
    r.st.full = true;
    r.Frame(2);
    CHECK(r.st.noticeDrawn);
    r.in.notice = nullptr;
    r.Frame(2);
    CHECK(!r.st.noticeDrawn);
    r.st.full = false;
}

static void TestWindowedMapNotices() {
    Rig r;
    ImGui::GetIO().DisplaySize = {1600,1000};
    r.st.winSet = {840,100,736,860}; // default right-hand map at 100% UI scale
    r.Frame(3);
    const auto top = r.st.canvasMin.y;
    for (auto notice : {
        "Copy R01 selected points to Red road: 2 sticks planted (undo the whole road: Ctrl+Z)",
        "Undone Copy R01 selected points to Red road",
        "Copy P01 to Red pad: 4 sticks planted (undo the whole pad: Ctrl+Z)",
        "Undone Copy P01 to Red pad",
        "S&D bookmark queued. Release keys for F8.",
        "Dirt Town finished the F8 dump.",
    }) {
        r.in.notice = notice;
        r.Frame();
        const auto box = r.st.noticeRect;
        CHECK(r.st.noticeDrawn && r.st.win.x == 840 && r.st.canvasMin.y == top);
        CHECK(box.x >= r.st.canvasMin.x && box.z <= r.st.canvasMax.x);
        CHECK(box.y >= r.st.canvasMin.y && box.w <= r.st.canvasMax.y);
    }
    auto apart = [](const ImVec4& p, const ImVec4& q) {
        return q.z <= q.x || p.z <= q.x || p.x >= q.z || p.w <= q.y || p.y >= q.w;
    };
    // Results and recorder status both clear the legend and the lower toolbar.
    r.in.recorderNotice = "S&D bookmark queued. Release keys for F8.";
    for (float width : {736.f, 1100.f}) {
        r.st.winSet = {840-(width-736),100,width,860};
        r.Frame(3);
        const auto a = r.st.noticeRect, b = r.st.recorderRect;
        CHECK(a.z > a.x && b.z > b.x && apart(a,b));
        for (const auto& box : {a,b}) {
            CHECK(apart(box,r.st.legendBounds) && apart(box,r.st.panelRect));
            CHECK(box.x >= r.st.canvasMin.x && box.z <= r.st.canvasMax.x && box.w <= r.st.canvasMax.y);
        }
    }
    r.in.notice = nullptr;
    r.Frame();
    CHECK(r.st.recorderRect.z > r.st.recorderRect.x && r.st.noticeRect.z == 0);
    r.in.recorderNotice = nullptr;
    r.Frame();
    CHECK(!r.st.noticeDrawn);
}

// RAMP FROM / TO: the buttons mark the selected road stick, Ctrl+click marks FROM then TO, another colour or a gone
// stick drops the marks, a new site forgets them
static void TestRampRange() {
    Rig r; r.Left();
    auto ctrl = [&](bool down) { ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, down); r.Key(ImGuiKey_LeftCtrl, down); };
    r.in.selected = 0; r.Frame();                        // red 1
    CHECK(r.Button("Edit"));
    CHECK(r.Button("###rampf"));
    CHECK(r.st.ramp.area == 0 && r.st.ramp.from == 1 && r.st.ramp.to == 0);
    r.in.selected = 2; r.Frame();                        // red 3
    CHECK(r.Button("###rampt"));
    CHECK(ramp::Full(r.st.ramp) && r.st.ramp.from == 1 && r.st.ramp.to == 3);
    CHECK(r.Button("Clear##rampc"));
    CHECK(!ramp::Any(r.st.ramp));

    r.Clear();                                           // Ctrl+Shift+click: FROM, then TO (and each click still selects)
    ctrl(true); r.Shift(true);
    r.Click(0, r.Px(40, 0));
    CHECK(r.st.ramp.area == 0 && r.st.ramp.from == 3 && r.st.ramp.to == 0);
    r.Click(0, r.Px(0, 0));
    r.Shift(false); ctrl(false);
    CHECK(r.st.ramp.from == 3 && r.st.ramp.to == 1);
    CHECK(r.Count(MapEvent::Select) == 2);
    r.Click(0, r.Px(20, 0));                             // a plain click marks nothing
    CHECK(r.st.ramp.from == 3 && r.st.ramp.to == 1);

    r.in.selected = 3; r.Frame();                        // the selection goes to blue: the marks go
    CHECK(!ramp::Any(r.st.ramp));
    r.in.selected = 0; r.Frame();

    ramp::Put(r.st.ramp, 0, 1, false); ramp::Put(r.st.ramp, 0, 3, true);
    r.d.f[0].pts.pop_back(); r.Frame();                  // red 3 pulled: TO goes, FROM stays
    CHECK(r.st.ramp.area == 0 && r.st.ramp.from == 1 && r.st.ramp.to == 0);

    r.in.site = 8; r.Frame();                            // another site (a new load)
    CHECK(!ramp::Any(r.st.ramp));
}

// no stick selected: a plain left-click on the empty map, outside EDIT, selects none; a click on a stick still selects
static void TestSelectNone() {
    Rig r;
    r.Frame();
    const auto card = r.st.cardRect;
    CHECK(card.z > card.x && card.w > card.y);
    r.Click(0, ImVec2(card.x + 10, card.y + 10));
    CHECK(r.log.empty());
    r.Clear();
    CHECK(r.in.selected == 0);
    const ImVec2 empty = r.Px(10, 8);
    r.Click(0, empty);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Select && r.log[0].stake == size_t(-1));
    CHECK(r.hit == -1);
    r.Clear();

    r.in.selected = size_t(-1);                          // already none: nothing to report
    r.Click(0, empty);
    CHECK(r.log.empty());
    r.Click(0, r.Px(20, 0));                             // a stick: selected again
    CHECK(r.hit == 1 && r.log.size() == 1 && r.log[0].kind == MapEvent::Select && r.log[0].stake == 1);
    r.Clear();

    r.in.selected = 1;
    const double cx = r.st.cx;                           // a drag on the empty map pans and keeps the selection
    r.Drag(0, empty, Add(empty, 60, 0));
    CHECK(r.log.empty() && r.st.cx < cx - 3);
    r.View(); r.Frame(); r.Clear();

    r.Ctrl(true); r.Click(0, empty); r.Ctrl(false);      // Ctrl / Shift + click on the empty map: nothing
    r.Shift(true); r.Click(0, empty); r.Shift(false);
    CHECK(r.log.empty());
    r.Click(2, empty); CHECK(r.log.empty());
    r.Click(1, empty);
    CHECK(r.log.size() == 1 && r.log.front().kind == MapEvent::Select && r.log.front().stake == size_t(-1));
    r.Clear();

    CHECK(r.Button("Bank diagram##se"));                 // a click on the bank diagram is not the empty map
    CHECK(r.st.bankPanel);
    r.Clear();
    ImVec2 pe{r.st.bankRect.z,r.st.bankRect.w};
    r.Click(0, ImVec2(std::floor(pe.x - 20), std::floor(pe.y - 20)));
    CHECK(r.log.empty());
    r.Click(0, empty);                                   // beside it: none
    CHECK(r.log.size() == 1 && r.log[0].stake == size_t(-1));
    r.Clear();

    CHECK(r.Button("Edit"));                             // EDIT: a click on the empty map does what it did (nothing)
    CHECK(r.st.edit);
    r.Clear();
    r.Click(0, empty);
    CHECK(r.Count(MapEvent::Select) == 0);
    r.Clear();

    // nothing selected (or a stale index) with every panel on: drawn without touching a stick that is not there
    for (size_t sel : {size_t(-1), size_t(99)}) {
        r.in.selected = sel;
        r.Frame(3);
        r.Click(0, empty);
        CHECK(r.Count(MapEvent::Select) == 0);
        r.st.placeStick = true; r.Frame();
        r.Click(0, empty);                                   // Place stick left-click: Add with no stick to take a colour from
        CHECK(r.Count(MapEvent::Add) == 1 && r.log.back().stake == size_t(-1));
        r.st.placeStick = false;
        r.Press(ImGuiKey_Delete);
        CHECK(r.Count(MapEvent::Delete) == 0);
        r.Clear();
    }
    CHECK(r.Button("View"));
    CHECK(!r.st.edit);
    r.in.selected = 99; r.Clear();                       // a stale index: the click reports none
    r.Click(0, empty);
    CHECK(r.log.size() == 1 && r.log[0].stake == size_t(-1));
}

// the stick card: a road stick added mid-road gets its number along the road, and both legs (the 2026-12-14 dump:
// red R1..R5 placed, R4 at the start and R5 in the middle; the game links R4 R1 R5 R2 R3)
static void TestCardPlace() {
    stake::Stick s[5] = {{58.97f, 69.33f, 1, 1, 0, 10}, {64.90f, 42.11f, 2, 2, 0, 11}, {93.48f, 39.09f, 3, 3, 0, 12},
                         {59.07f, 74.21f, 4, 4, 0, 13}, {73.65f, 66.44f, 5, 5, 0, 14}};
    stake::Design d; stake::AddArea(d, 0, false, s, 5);
    CHECK(d.f.size() == 1 && d.f[0].pts.size() == 5);
    if (d.f.size() != 1 || d.f[0].pts.size() != 5) return;
    const auto& ft = d.f[0];
    for (size_t i = 0; i < 5; i++) {
        const mapview::CardPlace c = mapview::CardPlaceOf(ft, i);
        CHECK(c.num == i + 1 && c.of == 5);
        CHECK(c.prev == (i > 0) && c.next == (i < 4));
    }
    const mapview::CardPlace mid = mapview::CardPlaceOf(ft, 2);   // the stick placed 5th, mid-road
    CHECK(ft.pts[2].idx == 4 && mid.num == 3 && mid.prev && mid.next);
    CHECK(mapview::RoadOrder(ft, mid, false, false) == "auto  (stick 3 of 5)");
    CHECK(mapview::RoadOrder(ft, mid, true, false) == "3 of 5");
    CHECK(mapview::RoadOrder(ft, mid, true, true) == "3 of 5");
    auto special = ft;
    special.closed = true; special.chain = 1;
    l10n::Sentence chineseOrder{settings_spec::LanguageIndex("zh-CN")};
    CHECK(mapview::RoadOrderText(chineseOrder,special,mid,false,true) ==
          chineseOrder(l10n::PropChain,{"2",chineseOrder(l10n::PropLoop)}));
    CHECK(mapview::RoadOrderText(chineseOrder,special,mid,true,true) ==
          chineseOrder(l10n::PropOrder,{"3","5"}));
    CHECK(mapview::RoadOrder(special, mid, false, true) == "manual  chain 2 (loop)");
    special.unlinked = true;
    CHECK(mapview::RoadOrder(special, mid, false, true) == "unlinked (auto-snap off)");
    CHECK(mapview::RoadOrder(special, mid, true, true) == "3 of 5");
    const mapview::CardPlace end = mapview::CardPlaceOf(ft, 4);   // the end: 5 of 5, no TO NEXT
    CHECK(ft.pts[4].idx == 2 && end.num == 5 && end.prev && !end.next);
    stake::Design pd; stake::AddArea(pd, 3, true, s, 4);         // a pad: no legs
    const mapview::CardPlace p = mapview::CardPlaceOf(pd.f[0], 1);
    CHECK(!p.prev && !p.next && p.of == 4);

    const ImVec2 a(10, 80), b(1268, 644), size(155, 70);
    const ImVec4 properties(1090, 125, 1263, 450);
    auto origin = [&](float x, float y) { return mapview::DraftLabelOrigin({x,y}, size, a, b, properties, 1); };
    auto middle = origin(500, 200);
    CHECK(middle.x == 514 && middle.y == 216);
    // Flower Hill: moving toward the right-hand panel must not hide the
    // corner height, terrain and cut/fill readout under the selected point.
    auto nearCard = origin(1072, 126);
    CHECK(nearCard.x + size.x < 1072 && nearCard.y >= a.y);
    auto lowerRight = origin(1259, 638);
    CHECK(lowerRight.x + size.x < b.x && lowerRight.y + size.y < b.y);
    auto small = mapview::DraftLabelOrigin({15, 85}, size, a, {60, 120}, {}, 1);
    CHECK(small.x >= a.x && small.y >= a.y);
    // Windowed Flower Hill: the folded card crosses every clamped quadrant.
    // The readout fits below it or farther left of the cursor.
    const ImVec4 folded(1895, 563, 2239, 609);
    const ImVec2 corner = mapview::DraftLabelOrigin({2190, 520}, {380, 140}, {1072, 482}, {2253, 1106}, folded, 1.25f);
    CHECK(corner.x >= 1072 && corner.x + 380 <= 2253 && corner.y >= 482 && corner.y + 140 <= 1106);
    CHECK(corner.x + 380 < folded.x || corner.y > folded.w);
    // When there is room, also leave the opposite corner and the pad outline visible.
    const auto clear = mapview::DraftLabelOrigin({2190, 520}, {390, 150}, {1072, 482}, {2253, 1106}, folded, 1.25f,
        {1082, 574, 1580, 680}, {1082, 492, 1232, 565}, {1080, 1060, 1258, 1098}, {1975, 520, 2190, 738});
    CHECK(clear.x + 390 < 1975 || clear.y > 738);
    CHECK(clear.x + 390 < folded.x || clear.y > folded.w);
    CHECK(clear.x > 1580 || clear.y > 680);
    CHECK(clear.x >= 1072 && clear.x + 390 <= 2253 && clear.y >= 482 && clear.y + 150 <= 1106);
}

// ---- wave 1: multiple selection, box select, the stick menu, the selection panel, undo / redo, ramp preview

// find a button inside a window (a child or a popup) by moving the mouse over its rectangle until ImGui hovers it
static bool PressIn(Rig& r, ImGuiWindow* w, const char* label) {
    if (!w) return false;
    const ImGuiID id = w->GetID(label);
    for (float y = w->Pos.y + 2; y < w->Pos.y + w->Size.y; y += 5)
        for (float x = w->Pos.x + 2; x < w->Pos.x + w->Size.x; x += 5) {
            r.Move(ImVec2(x, y));
            if (GImGui->HoveredId == id) { r.Button(0, true); r.Button(0, false); r.Frame(); return true; }
        }
    return false;
}
static ImGuiWindow* Named(const char* part) {
    for (ImGuiWindow* w : GImGui->Windows) if (w->WasActive && strstr(w->Name, part)) return w;
    return nullptr;
}
// The last frame drew this text on a button in w: its glyphs, in order, are among the window's vertices.
static bool DrewCaps(ImGuiWindow* w, const char* text, ImU32 colour = 0) {
    if (!w) return false;
    ImDrawList want(ImGui::GetDrawListSharedData());
    want._ResetForNewFrame();
    want.PushClipRect(ImVec2(0, 0), ImVec2(4000, 4000));
    want.AddText(paper::fBold ? paper::fBold : ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : ImGui::GetIO().Fonts->Fonts[0],
                 std::floor(paper::kCaps * paper::S() + 0.5f), ImVec2(10, 10), IM_COL32_WHITE, text);
    const auto &a = want.VtxBuffer, &b = w->DrawList->VtxBuffer;
    for (int at = 0; a.Size && at + a.Size <= b.Size; at++) {
        if (colour && b[at].col != colour) continue;
        int i = 0;
        while (i < a.Size && a[i].uv.x == b[at + i].uv.x && a[i].uv.y == b[at + i].uv.y) i++;
        if (i == a.Size) return true;
    }
    return false;
}
static ImGuiWindow* Popup() { return GImGui->OpenPopupStack.Size ? GImGui->OpenPopupStack[0].Window : nullptr; }
static bool Same(const std::vector<mapview::StickRef>& v, std::initializer_list<mapview::StickRef> w) {
    if (v.size() != w.size()) return false;
    for (auto& x : w) if (!selection::Has(v, x)) return false;
    return true;
}
using mapview::StickRef;

static void TestMeasure() {
    using namespace mapview;
    Rig r; r.Left();
    r.st.multi = {{0,1},{0,2}};
    r.Frame(2);
    auto& m = r.st.ruler;
    CHECK(r.Button("###measure") && PressIn(r, Popup(), "Point to point"));
    CHECK(m.mode == Ruler::Points);
    r.Click(0, Add(r.Px(0,0),2,1));
    CHECK(m.from && m.from->x == 0 && m.from->y == 10 && !m.to);
    r.Click(0, r.Px(20,0));
    CHECK(m.to && m.to->x == 20 && m.to->y == 11);
    const auto text = RulerReadout({0,0,10},{20,0,11}).text;
    CHECK(text.find("20.00 m") != std::string::npos && text.find("090.0 deg") != std::string::npos &&
          text.find("+5.00%") != std::string::npos && text.find("20.02 m") != std::string::npos);
    readout::standard = true;
    CHECK(RulerReadout({0,0,0},{0,-3.048,0}).text.find("10.00 ft") != std::string::npos);
    readout::standard = false;
    CHECK(RulerReadout({0,0,0},{0,0,0}).text.find("Grade") == std::string::npos);
    r.Click(0, r.Px(8,-8));
    CHECK(m.from && Near(m.from->y,5+0.1*m.from->x) && !m.to);
    r.in.ground = nullptr;
    r.Click(0, r.Px(18,-8));
    CHECK(m.to && !std::isfinite(m.to->y) && m.from &&
          RulerReadout(*m.from,*m.to).text.find("unavailable") != std::string::npos);
    r.Click(1,r.Px(20,0));
    CHECK(!m.Active() && !Popup() && r.log.empty() && Same(r.st.multi,{{0,1},{0,2}}));
    r.st.edit = true; r.in.independent = true; r.st.placeStick = true;
    r.Frame(3);
    CHECK(r.Button("###measure") && PressIn(r, Popup(), "Entire road"));
    CHECK(m.mode == Ruler::Road && !r.st.placeStick);
    r.Click(0, r.Px(10,0));
    CHECK(m.road == 0);
    r.Click(0, r.Px(0,20));
    CHECK(m.road == 1);
    r.st.mapHide.Set(1,true);
    r.Click(0, r.Px(0,20));
    CHECK(m.road == size_t(-1));
    r.Shift(true); r.Drag(0,r.Px(0,0),r.Px(10,10)); r.Shift(false);
    CHECK(!r.st.box.on && !r.st.drag.on && Same(r.st.multi,{{0,1},{0,2}}));
    r.Cancel();
    CHECK(!m.Active() && r.st.edit && r.log.empty() && r.in.selected == 0);
    m.mode = Ruler::Points;
    r.Click(0,r.Px(0,0));
    r.st.Reset();
    CHECK(!m.Active() && !m.from);
}

static void TestSelectedPointRows() {
    Rig r; r.Left();
    r.st.multi = {{0, 3}, {1, 1}, {0, 1}};
    r.in.selected = 0; r.Frame(4);
    std::string text;
    r.Frame(1, &text);
    CHECK(text.find("Red 3") != std::string::npos && text.find("12.00 m") != std::string::npos);
    CHECK(text.find("Blue 1") != std::string::npos);
    // The primary leaves in View. Blue 1 and Red 1 share an ID but remain distinct.
    CHECK(PressIn(r, Named("##selectedPoints"), "-##deselect0_1"));
    CHECK((r.st.multi == std::vector<StickRef>{{0, 3}, {1, 1}}));
    CHECK(r.in.selected == 3 && r.log.size() == 1 && r.Count(MapEvent::Select) == 1);
    r.st.edit = true; r.Clear(); r.Frame(2);
    CHECK(PressIn(r, Named("##selectedPoints"), "-##deselect1_1"));
    CHECK(r.st.multi.empty() && r.in.selected == 2 && r.log.size() == 1 && r.Count(MapEvent::Select) == 1);
    // More project points than fit. The last row remains usable without scrolling the map.
    r.in.independent = true;
    r.d.f[0].elementId = 12;
    r.st.multi = {{0, 1}, {0, 2}, {0, 3}};
    for (uint32_t id = 4; id <= 18; ++id) {
        r.d.f[0].pts.push_back({20.0 * (id - 1), 0, 12, int(id), id});
        r.st.multi.push_back({0, id});
    }
    r.Clear(); r.Frame(4);
    ImGuiWindow* list = Named("##selectedPoints");
    CHECK(list && list->ScrollMax.y > 0 && list->Size.y < 130);
    if (!list) return;
    list->Scroll.y = list->ScrollMax.y; r.Frame(2);
    r.Frame(1, &text);
    CHECK(text.find("R12.18") != std::string::npos);
    CHECK(PressIn(r, list, "-##deselect0_18"));
    CHECK(r.st.multi.size() == 17 && !selection::Has(r.st.multi, {0, 18}) && r.log.empty());
}

static void TestMultiSelect() {
    Rig r; r.Left();
    r.in.selected = 0; r.Frame();                        // red 1 selected
    r.Ctrl(true);
    r.Click(0, r.Px(40, 0));                             // Ctrl+click red 3: both
    r.Ctrl(false);
    CHECK(Same(r.st.multi, {StickRef{0, 1}, StickRef{0, 3}}));
    CHECK(r.Count(MapEvent::Select) == 1 && r.log[0].stake == 2);
    CHECK(r.st.ramp.area < 0);                           // Ctrl+click no longer marks the ramp
    r.in.selected = 2; r.Clear(); r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(20, 0)); r.Ctrl(false);   // a third
    CHECK(r.st.multi.size() == 3 && r.Count(MapEvent::Select) == 1 && r.log[0].stake == 1);
    r.in.selected = 1; r.Clear(); r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(20, 0)); r.Ctrl(false);   // the primary out again: another takes over
    CHECK(Same(r.st.multi, {StickRef{0, 1}, StickRef{0, 3}}) && r.Count(MapEvent::Select) == 1);
    r.in.selected = r.log[0].stake; r.Clear(); r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(0, 0)); r.Ctrl(false);    // down to one: single selection, that stick selected
    CHECK(r.st.multi.empty() && r.Count(MapEvent::Select) == 1 && r.log[0].stake == 2);
    // a plain click replaces a multiple selection
    r.in.selected = 0; r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(40, 0)); r.Ctrl(false);
    CHECK(r.st.multi.size() == 2);
    r.in.selected = 2; r.Clear(); r.Frame();
    r.Click(0, r.Px(20, 0));
    CHECK(r.st.multi.empty() && r.Count(MapEvent::Select) == 1 && r.log[0].stake == 1);
    // a click on the empty map drops a multiple selection too (it used to keep st.multi, so the sticks came back)
    r.in.selected = 0; r.Clear(); r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(40, 0)); r.Ctrl(false);
    CHECK(r.st.multi.size() == 2);
    r.in.selected = 2; r.Clear(); r.Frame();
    r.Click(0, r.Px(10, 8));
    CHECK(r.st.multi.empty() && r.Count(MapEvent::Select) == 1 && r.log[0].stake == size_t(-1));
    // another colour's stick joins (ids repeat per colour: (1, 1) is not (0, 1))
    r.in.selected = 0; r.Clear(); r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(0, 20)); r.Ctrl(false);
    CHECK(Same(r.st.multi, {StickRef{0, 1}, StickRef{1, 1}}));
    // Esc with the map focused drops it; a stick that is gone drops out by itself
    r.in.selected = 3; r.Frame();
    r.Cancel();
    CHECK(r.st.multi.empty());
    r.in.selected = 0; r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(40, 0)); r.Click(0, r.Px(20, 0)); r.Ctrl(false);
    r.in.selected = 1; r.Frame();
    CHECK(r.st.multi.size() == 3);
    r.d.f[0].pts.pop_back(); r.Frame();                  // red 3 pulled
    CHECK(Same(r.st.multi, {StickRef{0, 1}, StickRef{0, 2}}));
    r.d.f[0].pts.pop_back(); r.Frame();                  // and red 2: one left, so it is a single selection again
    CHECK(r.st.multi.empty());
}
static void TestMultiLocked() {
    // locked colours are not selectable
    Rig q; q.Left(); q.in.locked = 1u << 1; q.in.selected = 0; q.Frame();
    q.Ctrl(true); q.Click(0, q.Px(0, 20)); q.Ctrl(false);
    CHECK(q.st.multi.empty() || !selection::Has(q.st.multi, StickRef{1, 1}));
}

static void TestSelectionDrawAfterToggle() {
    Rig r; r.Left();
    r.st.multi = {{0, 1}, {0, 2}};
    const auto blue = r.Px(0, 20);                        // same stick ID as red 1, a different slot
    auto ring = [&] {
        const auto* map = ImGui::FindWindowByName("##survey_design_map");
        if (!map) return false;
        for (const auto& v : map->DrawList->VtxBuffer)
            if (v.col == mapview::kRampMark && std::hypot(v.pos.x - blue.x, v.pos.y - blue.y) < 20) return true;
        return false;
    };

    r.Ctrl(true); r.Move(blue); r.Button(0, true);
    CHECK(!ring());
    r.Button(0, false);                                   // check the release frame, before another Draw
    const std::vector<StickRef> added{{0, 1}, {0, 2}, {1, 1}};
    CHECK(r.st.multi == added && ring());

    r.in.selected = 0;
    r.Button(0, true);
    CHECK(ring());
    r.Button(0, false);
    const std::vector<StickRef> removed{{0, 1}, {0, 2}};
    CHECK(r.st.multi == removed && !ring());
    r.Ctrl(false);
}

static void TestBoxSelect() {
    Rig r; r.Left();
    r.in.selected = 3; r.Frame();                        // blue 1
    const double cx = r.st.cx, cz = r.st.cz;
    r.Shift(true);
    // A leftward box adds to Blue 1. Empty additions leave even the primary alone.
    r.Drag(0, r.Px(25, 5), r.Px(-5, -5));
    CHECK((r.st.multi == std::vector<StickRef>{{1, 1}, {0, 1}, {0, 2}}));
    r.Clear();
    r.Drag(0, r.Px(8, 12), r.Px(5, 8));
    CHECK(r.log.empty() && r.in.selected == 0 && r.st.multi.size() == 3);
    // Changing direction while dragging affects the final mode. Cancellation never commits it.
    r.Move(r.Px(25, 5)); r.Button(0, true); r.Move(r.Px(45, -5));
    CHECK(!r.st.box.Adds(ImGui::GetIO().MousePos));
    r.Move(r.Px(-5, -5));
    CHECK(r.st.box.Adds(ImGui::GetIO().MousePos));
    r.Cancel(); r.Button(0, false);
    CHECK(r.log.empty() && r.st.multi.size() == 3);
    r.Drag(0, r.Px(-5, -5), r.Px(25, 5));                // a box round red 1 and 2
    r.Shift(false);
    CHECK(Same(r.st.multi, {StickRef{0, 1}, StickRef{0, 2}}) && r.Count(MapEvent::Select) == 1 && r.log[0].stake == 0);
    CHECK(r.st.cx == cx && r.st.cz == cz && !r.st.box.on);   // it did not pan
    r.in.selected = 0; r.Clear(); r.Frame();
    r.Ctrl(true); r.Shift(true);                         // with Ctrl: added to it
    r.Drag(0, r.Px(35, -5), r.Px(45, 25));               // red 3 (x = 40) and, in the box's z range, nothing of blue (x 40, z 20 is in)
    r.Shift(false); r.Ctrl(false);
    CHECK(r.st.multi.size() == 4 && selection::Has(r.st.multi, StickRef{0, 3}) && selection::Has(r.st.multi, StickRef{1, 2}));
    // an empty box selects none; a bare drag still pans; Shift+click on the empty map does nothing
    r.in.selected = 0; r.Clear(); r.Frame();
    r.Shift(true); r.Drag(0, r.Px(5, 8), r.Px(8, 12)); r.Shift(false);
    CHECK(r.st.multi.empty() && r.Count(MapEvent::Select) == 1 && r.log[0].stake == size_t(-1));
    r.Clear();
    const double x0 = r.st.cx;
    r.Drag(0, r.Px(5, 8), Add(r.Px(5, 8), 60, 0));
    CHECK(r.st.cx < x0 - 3 && r.log.empty());
    r.Shift(true); r.Click(0, r.Px(5, 8)); r.Shift(false);
    CHECK(r.log.empty());
    // Esc cancels a box in progress
    r.Shift(true);
    r.Move(r.Px(-5, -5)); r.Button(0, true); r.Move(r.Px(25, 5)); CHECK(r.st.box.on);
    r.Cancel(); CHECK(r.st.box.dead);       // cancelled, the button still down
    // R2 #20: moving on with the left button held does not pan; letting go ends it
    const double px0 = r.st.cx, pz0 = r.st.cz;
    r.Move(r.Px(40, 15)); r.Move(Add(r.Px(40, 15), 80, 40));
    CHECK(r.st.cx == px0 && r.st.cz == pz0);
    r.Button(0, false); r.Shift(false);
    CHECK(r.st.multi.empty() && !r.st.box.on);
}

static void TestMultiDrag() {
    Rig r; r.Left();
    r.st.edit = true;
    r.in.selected = 0; r.Frame();
    r.Ctrl(true); r.Click(0, r.Px(20, 0)); r.Ctrl(false);   // red 1 and 2
    r.in.selected = 1; r.Clear(); r.Frame();
    r.Drag(0, r.Px(20, 0), r.Px(20, 5));                 // drag red 2: both go 5 m south (+z)
    CHECK(r.Count(MapEvent::MoveMany) == 1 && r.Count(MapEvent::Move) == 0);
    const MapEvent& e = r.log[0];
    CHECK(Near(e.x, 0, 0.2) && Near(e.z, 5, 0.2) && Same(e.refs, {StickRef{0, 1}, StickRef{0, 2}}));
    // a stick outside the selection moves alone
    r.Clear();
    r.Drag(0, r.Px(40, 0), r.Px(40, 5));
    CHECK(r.Count(MapEvent::Move) == 1 && r.Count(MapEvent::MoveMany) == 0);

    // Matching names, IDs and coordinates must not retarget a drag to another slot.
    auto design = r.d;
    design.f[1].area = 64; design.f[1].elementId = 9;
    design.f[1].name = design.f[0].name;
    design.f[1].pts.front() = design.f[0].pts.front();
    mapview::StickDrag held;
    held.name = design.f[1].name; held.ref = {64, 1};
    CHECK(mapview::FindStick(&design, held) == 3);
    design.f[1].pts.erase(design.f[1].pts.begin());
    CHECK(mapview::FindStick(&design, held) == -1);
}

static void TestRoadTools() {
    Rig r; r.st.edit = true; r.Left();
    r.st.multi = {{0,3},{0,2}}; r.in.selected = 1; r.st.roadGradePct = -2.5; r.Frame(2);
    CHECK(PressIn(r, Named("selpanel"), "Apply grade"));
    CHECK(r.Count(MapEvent::RoadGrade) == 1 && r.log.back().y == -2.5 && r.log.back().refs.size() == 2);
    r.st.multi.clear(); r.Clear();
    r.d.f[0].pts.push_back({60,0,13,4,4}); r.Frame(2);
    r.Click(1, r.Px(30,0)); r.Frame(2);
    CHECK(!r.Count(MapEvent::Add) && Popup());
    CHECK(PressIn(r, Popup(), "Split road (move later sticks)"));
    CHECK(r.Count(MapEvent::SplitRoad) == 1 && r.log.back().area == 2 &&
          Same(r.log.back().refs, {StickRef{0,2},StickRef{0,3}}));
    r.Clear(); r.Click(1, r.Px(30,0)); r.Frame(2);
    CHECK(PressIn(r, Popup(), "Start branch here"));
    CHECK(r.st.pen.kind == 1 && r.st.pen.colour == 2 && r.st.pen.draft.size() == 1 &&
          Near(r.st.pen.draft.front().y,11.5) && !r.Count(MapEvent::PlantMany));
}

static void TestProjectRampHistory() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{0,0,10,1,1},{20,0,9,2,2},{40,0,12,3,3},
                              {60,0,11,4,4},{80,0,14,5,5}};
    p.nextId = 6;
    independent::Ref picked{65,1};
    std::string error;
    auto apply = [&](const E& e) {
        return ed.Apply(independent::Design(p),e,picked,{},10,[](const auto& q,std::string&){
            return !independent::Encode(q).empty();
        },error);
    };
    E grade{E::RampApply}; grade.refs = {{65,1},{65,3}};
    p.locks.insert(1);
    CHECK(!apply(grade) && p.ramps.empty() && ed.undo.empty());
    p.locks.clear();
    CHECK(apply(grade) && p.ramps.size()==1 && Near(p.features[0].pts[1].y,11));
    CHECK(!apply(grade) && ed.undo.size()==1);
    Rig r; r.st.edit = true; r.Left();
    r.d = independent::Design(p);
    r.in.independent = true; r.in.project = &p; r.in.stretches = &p.ramps;
    r.in.selected = 0; r.Frame(2);
    r.Click(1,r.Px(0,0)); r.Frame();
    CHECK(PressIn(r,Popup(),"Start a ramp from here##cx1"));
    CHECK(r.st.ramp.area==65 && r.st.ramp.from==1);
    ramp::Clear(r.st.ramp);
    r.st.cx = 60; r.Frame(2);
    r.Click(1,r.Px(80,0)); r.in.selected = 4; r.Frame();
    CHECK(PressIn(r,Popup(),"End a ramp here##cx2"));
    CHECK(r.st.ramp.from==3 && r.st.ramp.to==5);
    grade.refs = {{65,3},{65,5}};
    CHECK(apply(grade) && p.ramps.size()==2 && stretches::NextFrom(p.ramps,65)==5);
    E height{E::SetHeight}; height.refs={{65,4}}; height.y=16;
    CHECK(apply(height) && stretches::NextFrom(p.ramps,65)==3);
    CHECK(apply(E{E::Undo}) && stretches::NextFrom(p.ramps,65)==5);
    CHECK(apply(E{E::Redo}) && stretches::NextFrom(p.ramps,65)==3);
    grade.refs={{65,5},{65,1}};
    CHECK(apply(grade) && p.ramps.size()==1 && Near(p.ramps.front().gradePct,-5));
    CHECK(apply(E{E::Undo}) && p.ramps.size()==2);
    E remove{E::DeleteMany}; remove.refs={{65,3}};
    CHECK(apply(remove) && p.ramps.empty());
}

static void TestStickMenu() {
    // #70: open the long endpoint menu at the bottom-right, including a short viewport
    // where the final rows must scroll above the game's tool bank.
    for (const ImVec2 display : {ImVec2(1280, 720), ImVec2(960, 360)}) {
        Rig edge; ImGui::GetIO().DisplaySize = display;
        edge.st.full = edge.st.focus = edge.st.edit = true;
        edge.Frame(4);
        const ImVec2 corner = Add(edge.st.canvasMax, -16, -16);
        edge.st.cx = 40 + (edge.Mid().x - corner.x) / edge.st.ppm;
        edge.st.cz = (edge.Mid().y - corner.y) / edge.st.ppm;
        const ImVec2 point = edge.Px(40, 0);
        edge.Click(1, point); edge.Frame(3);
        ImGuiWindow* menu = Popup();
        CHECK(menu != nullptr);
        if (!menu) continue;
        CHECK(menu->Pos.x >= 0 && menu->Pos.x + menu->Size.x <= point.x);
        CHECK(menu->Pos.y >= 0 && menu->Pos.y + menu->Size.y <= std::min(point.y, display.y - 128));
        if (display.y == 360) {
            CHECK(menu->ScrollMax.y > 0);
            edge.Move(Add(menu->Pos, 30, 30));
            ImGui::GetIO().AddMouseWheelEvent(0, -10); edge.Frame(3);
            CHECK(menu->Scroll.y > 0);
        }
        edge.Move(ImVec2(menu->Pos.x + 30, menu->InnerRect.Max.y - 16));
        CHECK(GImGui->HoveredId == menu->GetID("Select none##cx9"));
        edge.Button(0, true); edge.Button(0, false); edge.Frame();
        CHECK(!Popup() && !edge.log.empty() && edge.log.back().kind == MapEvent::Select && edge.log.back().stake == size_t(-1));
    }
    Rig r; r.st.edit = true; r.Left();
    r.Click(1, r.Px(20, 0));                             // right-click red 2: selects it, opens the menu
    CHECK(r.Count(MapEvent::Select) == 1 && r.log[0].stake == 1 && Popup());
    CHECK(PressIn(r, Popup(), "Select entire road##cxRoad"));
    CHECK(Same(r.st.multi, {{0, 1}, {0, 2}, {0, 3}}) && !Popup());
    r.st.multi.clear();
    // Panels and previews from a point, in View as well. None of them edits.
    for (bool project : {false, true}) for (bool edit : {true, false}) {
        r.in.independent = r.in.canSwitchSource = project; r.st.edit = edit; r.st.panelOpen = false; r.Left();
        auto open = [&] { r.Click(1, r.Px(20, 0)); r.Frame(2); r.Clear(); return Popup() != nullptr; };
        CHECK(open() && PressIn(r, Popup(), "Open Properties##cxProp")); r.Frame(2);
        CHECK(r.st.panelOpen && r.st.propTab == mapview::PropTab::Point && r.log.empty());
        CHECK(open() && PressIn(r, Popup(), "Edit entire road##cxWhole")); r.Frame(2);
        CHECK(r.st.propTab == mapview::PropTab::Road && r.log.empty());
        CHECK(open() && PressIn(r, Popup(), "View profile here##cxProfile"));
        CHECK(r.st.profileOpen && Near(r.st.profileX, 20) && r.log.empty());
        r.st.profileOpen = false; r.Left();
        const auto kind = project ? MapEvent::PreviewGameBake : MapEvent::BakeBank;
        CHECK(open() && PressIn(r, Popup(), "Preview bake...##cxBake"));
        CHECK(r.log.size() == 1 && r.Count(kind) == 1 && !r.log[0].roadSection);
        const std::string lock = "Lock " + mapview::SlotLabel(r.in, 0) + " (stops edits)##cxL";
        CHECK(open() && PressIn(r, Popup(), lock.c_str()) && r.Count(MapEvent::LockColour) == int(edit));
        if (Popup()) r.Click(0, r.Px(20, 30));               // View: the row is off and the menu stays
        r.Left();
        r.st.multi = {{0, 2}, {0, 3}};
        CHECK(open() && PressIn(r, Popup(), "Preview section bake...##cxBake"));
        CHECK(r.log.size() == 1 && r.Count(kind) == 1 && r.log[0].roadSection && Same(r.log[0].refs, {{0, 2}, {0, 3}}));
        r.st.multi = {{0, 2}, {1, 1}};                       // two roads have no section
        CHECK(open() && !r.HoverIn(Popup(), "Preview section bake...##cxBake"));
        CHECK(PressIn(r, Popup(), "Open Properties##cxProp") && r.st.multi.size() == 2);
        r.st.multi.clear(); r.Frame(2);
    }
    r.in.independent = r.in.canSwitchSource = false; r.st.edit = true; r.st.panelOpen = true; r.st.propTab = mapview::PropTab::Point;
    r.View(); r.Left();
    r.Click(1, r.Px(0, 0));
    r.in.selected = 1; r.Frame();
    CHECK(PressIn(r, Popup(), "Start a ramp from here##cx1"));
    CHECK(r.st.ramp.area == 0 && r.st.ramp.from == 1 && !Popup());
    r.d.f[0].pts[1].y = 16;                             // a large change must still require confirmation
    r.Click(1, r.Px(40, 0)); r.in.selected = 2; r.Frame();
    CHECK(PressIn(r, Popup(), "End a ramp here##cx2"));
    CHECK(ramp::Full(r.st.ramp) && r.st.ramp.to == 3 && Popup());
    CHECK(PressIn(r, Popup(), "Apply ramp##cxRamp") && r.Count(MapEvent::RampApply) == 1 && Popup());
    auto old = r.d.f[0].pts;
    old[1].y = 6;                                      // same maximum movement, opposite direction
    CHECK(!ramp::Allow(r.in.rampConfirmation.emplace(), 0, 1, 3, old, ramp::MakeWhole(old), 0));
    r.Frame();
    CHECK(!r.HoverIn(Popup(), "Apply ramp now##cxRamp"));
    CHECK(!ramp::Allow(*r.in.rampConfirmation, 0, 1, 3, r.d.f[0].pts, ramp::MakeWhole(r.d.f[0].pts), 1));
    r.Frame();
    CHECK(PressIn(r, Popup(), "Apply ramp now##cxRamp") && r.Count(MapEvent::RampApply) == 2 && !Popup());
    r.in.rampConfirmation.reset();
    r.Clear();
    r.Click(1, r.Px(40, 0)); r.in.selected = 2; r.Frame();
    CHECK(PressIn(r, Popup(), "Raise 0.1 m##cx3"));
    CHECK(r.Count(MapEvent::Heights) == 1 && Near(r.log.back().y, 0.1) && Same(r.log.back().refs, {StickRef{0, 3}}));
    r.Clear();
    r.Click(1, r.Px(40, 0)); r.in.selected = 2; r.Frame();
    CHECK(PressIn(r, Popup(), "Level this colour to 12.00##cx6"));
    CHECK(r.Count(MapEvent::Level) == 1 && r.log.back().refs.size() == 3 && Near(r.log.back().y, 12));
    r.Clear();
    r.Click(1, r.Px(40, 0)); r.in.selected = 2; r.Frame();
    CHECK(PressIn(r, Popup(), "Delete stick##cx7"));
    CHECK(r.Count(MapEvent::DeleteMany) == 1 && Same(r.log.back().refs, {StickRef{0, 3}}));
    r.Clear();
    r.Click(1, r.Px(40, 0)); r.in.selected = 2; r.Frame();
    const double cx = r.st.cx;
    CHECK(PressIn(r, Popup(), "Zoom to selection##cx8"));
    r.Frame(2);
    CHECK(r.st.cx != cx && !r.st.follow);
    // on a multiple selection the menu acts on all of it, and deleting asks twice
    r.st.multi = {StickRef{0, 1}, StickRef{0, 3}}; r.in.selected = 0; r.Frame(); r.Clear();
    r.Click(1, r.Px(40, 0));
    CHECK(Same(r.st.multi, {StickRef{0, 1}, StickRef{0, 3}}) && r.Count(MapEvent::Select) == 0);   // already part of it: kept
    CHECK(PressIn(r, Popup(), "Raise 0.1 m##cx3"));
    CHECK(r.Count(MapEvent::Heights) == 1 && r.log.back().refs.size() == 2);
    r.Clear();
    r.Click(1, r.Px(40, 0));
    CHECK(PressIn(r, Popup(), "Delete 2 sticks (click twice)##cx7") && r.Count(MapEvent::DeleteMany) == 0 && Popup());
    r.st.delUntil = ImGui::GetTime() + 100;
    CHECK(PressIn(r, Popup(), "Sure? delete 2 sticks##cx7") && r.Count(MapEvent::DeleteMany) == 1 && r.log.back().refs.size() == 2);
}
static void TestMenuVehicle() {
    // VEHICLE on, EDIT off: Shift+right-click pins the vehicle (no menu); Alt+right-click opens it
    Rig v; v.Left(); v.st.vehicle = true; v.Frame();
    v.Shift(true); v.Click(1, v.Px(20, 0)); v.Shift(false);
    CHECK(!Popup() && v.st.vPinned);
    v.Click(1, v.Px(20, 0)); CHECK(!v.st.vPinned && v.st.vehicle);
    v.Click(1, v.Px(20, 0)); CHECK(!v.st.vehicle && !Popup());
    v.st.vehicle = true; v.Frame();
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Alt, true); v.Key(ImGuiKey_LeftAlt, true);
    v.Click(1, v.Px(20, 0));
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Alt, false); v.Key(ImGuiKey_LeftAlt, false);
    CHECK(Popup());
}

// a ToGround event: every ys[i] is the rig's ground under refs[i]
static bool GroundOk(Rig& r, const MapEvent& e) {
    if (e.refs.size() != e.ys.size()) return false;
    for (const auto& f : selection::Resolve(*r.in.design, e.refs)) {
        float gy = 0; bool hit = false;
        if (!r.in.ground(float(f.x), float(f.z), &gy)) return false;
        for (size_t i = 0; i < e.refs.size(); i++) if (e.refs[i] == f.ref) { hit = Near(e.ys[i], gy); break; }
        if (!hit) return false;
    }
    return true;
}
static bool HoverBottom(Rig& r, const char* label) {
    ImGuiWindow* w = ImGui::FindWindowByName("##survey_design_map");
    if (!w) return false;
    const ImGuiID id = w->GetID(label);
    for (float y = r.st.canvasMax.y + 4; y < w->Pos.y + w->Size.y; y += 8)
        for (float x = w->Pos.x + 2; x < w->Pos.x + w->Size.x; x += 10) {
            r.Move(ImVec2(x, y));
            if (GImGui->HoveredId == id) return true;
        }
    return false;
}
static bool PressBottom(Rig& r, const char* label) {
    if (!HoverBottom(r, label)) return false;
    r.Button(0, true); r.Button(0, false); r.Frame();
    return true;
}


static bool Intersects(ImVec4 a, ImVec4 b) {
    return a.z > a.x && a.w > a.y && b.z > b.x && b.w > b.y &&
           a.x < b.z && a.z > b.x && a.y < b.w && a.w > b.y;
}

static void TestSweptPathPropertiesPlacement() {
    Rig r;
    ImGui::GetIO().DisplaySize = ImVec2(1600, 1000);
    ImGui::GetStyle().AntiAliasedLinesUseTex = false;
    r.st.full = true;
    r.d.f.front().pts.back().z = 5; // a gentle bend at point 2
    r.st.vehicle = r.st.sweep = r.st.vPinned = true;
    r.in.vehicle = &turn::kPreset[4];
    r.st.rigTrailer = "trailer";
    r.st.vx = 20;
    r.st.vz = 0;
    r.Frame(4);

    const auto opened = r.st.panelRect;
    CHECK(opened.z > opened.x && opened.w > opened.y);
    // Pan so the pinned rig's nose sits just inside the Properties palette.
    r.st.cx = 2 * r.st.vx - r.WX(ImVec2(opened.x + 10, 0));
    r.st.cz = 2 * r.st.vz - r.WZ(ImVec2(0, (opened.y + opened.w) / 2));
    auto checkLabels = [&] {
        r.Frame();
        const auto* map = ImGui::FindWindowByName("##survey_design_map");
        const auto white = ImGui::GetFontTexUvWhitePixel();
        // The amber glyphs belong to the trailer and hitch labels. Hull and
        // track geometry uses the white texel with textured lines disabled.
        int glyphVertices = 0;
        bool covered = false;
        for (const auto& v : map->DrawList->VtxBuffer) {
            if (v.col != IM_COL32(159, 68, 8, 255) || (v.uv.x == white.x && v.uv.y == white.y)) continue;
            ++glyphVertices;
            const auto p = r.st.panelRect;
            covered |= v.pos.x > p.x && v.pos.x < p.z && v.pos.y > p.y && v.pos.y < p.w;
        }
        CHECK(glyphVertices > 4 * 25); // both lines emitted
        CHECK(!covered);
    };
    checkLabels();
    r.st.flipRoute = true;
    checkLabels();
    r.st.panelOpen = false;
    r.Frame(3);
    CHECK(r.st.panelRect.w - r.st.panelRect.y < opened.w - opened.y);
    checkLabels();
    CHECK(r.st.rigTrailer == "trailer" && r.st.vPinned && r.log.empty());
}

static void TestSweptPathScalePlacement() {
    Rig r;
    ImGui::GetIO().DisplaySize = {1600, 1000};
    ImGui::GetStyle().AntiAliasedLinesUseTex = false;
    r.st.winSet = {840, 100, 736, 860};
    r.in.independent = true;
    r.in.selected = 1;
    r.in.roadWidth = 6;
    r.in.segmentWidth = [](int area, uint32_t a, uint32_t b, double width) {
        return area == 1 && a == 1 && b == 2 ? 4.8 : width;
    };
    r.d.f[0].pts.resize(2);
    r.d.f[1].pts = {{24.894, 74.158, 30, 1, 1}, {39.098, 74.158, 30, 2, 2}, {48.189, 66.431, 30, 3, 3}};
    r.al = {align::Build(r.d.f[1], 1, [](const stake::P&) { return 15.; }, 5)};
    r.st.vehicle = r.st.sweep = r.st.vPinned = true;
    r.in.vehicle = &turn::kPreset[4];
    r.st.rigTrailer = "trailer";
    r.st.vx = 41;
    r.st.vz = 72.5;
    r.st.ppm = 8.8;
    r.Frame(4);
    CHECK(Near(r.st.win.w, 736) && Near(r.st.win.h, 860));
    CHECK(!r.st.edit && r.st.panelOpen && r.st.panelRect.w > r.st.panelRect.y);

    // Place the pinned rig low and left of the expanded Properties palette,
    // where the bottom blue line can run through the 0–10 m scale.
    r.st.cx += r.st.vx - r.WX({r.st.canvasMin.x + 20, 0});
    r.st.cz += r.st.vz - r.WZ({0, r.st.canvasMax.y - 147});
    auto checkLabels = [&](ImVec4 obstacle, bool wrapped = false) {
        const auto* map = ImGui::FindWindowByName("##survey_design_map");
        const auto white = ImGui::GetFontTexUvWhitePixel();
        const auto& vertices = map->DrawList->VtxBuffer;
        const auto scale = r.st.scaleRect;
        CHECK(scale.z > scale.x && scale.w > scale.y);
        // With textured lines disabled, only the cab's text uses non-white
        // texels in this colour. ImGui emits one quad per visible glyph.
        int blueLines = 0, glyphs = 0;
        bool previousBlue = false, covered = false;
        for (int i = 0; i < vertices.Size;) {
            const auto& v = vertices[i++];
            const bool blue = v.col == IM_COL32(15, 68, 155, 255) && (v.uv.x != white.x || v.uv.y != white.y);
            if (blue && !previousBlue) ++blueLines;
            previousBlue = blue;
            if (!blue) continue;
            const auto& opposite = vertices[i + 1].pos;
            covered |= Intersects({v.pos.x, v.pos.y, opposite.x, opposite.y}, obstacle);
            ++glyphs;
            i += 3;
        }
        CHECK(wrapped ? blueLines > 5 : blueLines == 5); // pickup, size, road use, here and tightest shown
        CHECK(!covered);
        return glyphs;
    };
    for (bool flip : {false, true}) {
        r.st.flipRoute = flip;
        r.Frame();
        checkLabels(r.st.scaleRect);
    }

    const auto dock = r.st.panelRect;
    const ImVec2 title{dock.x + 40, dock.y + 18};
    r.Drag(0, title, {r.st.canvasMin.x + 50, dock.y + 340});
    CHECK(r.st.panelRect.x < dock.x && r.st.panelRect.y > dock.y);
    CHECK(PressIn(r, Named("selpanel"), "Hide##sph"));
    CHECK(PressIn(r, Named("selpanel"), "Show##sph"));
    r.st.cx += r.st.vx - r.WX({dock.x + 5, 0});
    r.st.cz += r.st.vz - r.WZ({0, dock.y + 30});
    r.Frame(25);
    const ImVec2 movedTitle{r.st.panelRect.x + 40, r.st.panelRect.y + 18};
    r.Click(0, movedTitle);
    r.Button(0, true); // double-click queues docking while this frame still draws the moved child
    CHECK(Near(r.st.panelOffset.x, 0) && Near(r.st.panelOffset.y, 0));
    CHECK(r.st.panelRect.x < dock.x);
    r.Button(0, false); // the first rendered frame with the child at its dock
    CHECK(Near(r.st.panelRect.x, dock.x) && Near(r.st.panelRect.y, dock.y));
    checkLabels(r.st.panelRect);
    r.Frame();
    const int dockedGlyphs = checkLabels(r.st.panelRect);
    // The centered, expanded palette leaves too little room for the full-width readout.
    r.st.winSet = {840, 100, 736, 630};
    r.in.selected = 2;
    r.in.original = r.in.ground;
    r.Frame(4);
    const ImVec2 narrowTitle{r.st.panelRect.x + 40, r.st.panelRect.y + 18};
    r.Drag(0, narrowTitle, {r.st.canvasMin.x + 180, narrowTitle.y});
    CHECK(r.st.panelRect.x < dock.x);
    CHECK(checkLabels(r.st.panelRect, true) == dockedGlyphs);
    CHECK(r.st.rigTrailer == "trailer" && r.st.vPinned && r.log.empty());
}

static void TestNoticeAndFooterGeometry() {
    for (const ImVec2 display : {ImVec2(2560, 1440), ImVec2(1280, 720)}) {
        Rig r; ImGui::GetIO().DisplaySize = display;
        r.st.full = true; r.st.edit = true; r.in.independent = true;
        r.in.notice = "Pad joined - 3.5 m transition, 20.0% slope limit";
        r.in.typing = true; r.in.typed = "12.5"; r.Frame(3);
        CHECK(r.Hover("###mmore"));
        r.Button(0, true); r.Button(0, false); r.Frame(3);
        ImGuiWindow* popup = Popup();
        CHECK(popup != nullptr);
        if (!popup) continue;
        const ImVec4 pr(popup->Pos.x, popup->Pos.y, popup->Pos.x + popup->Size.x, popup->Pos.y + popup->Size.y);
        CHECK(r.st.noticeDrawn && r.st.noticeRect.z > r.st.noticeRect.x);
        CHECK(r.st.typingRect.z > r.st.typingRect.x);
        CHECK(!Intersects(pr, r.st.noticeRect) && !Intersects(pr, r.st.typingRect));
        CHECK(!Intersects(r.st.panelRect, r.st.noticeRect) && !Intersects(r.st.panelRect, r.st.typingRect));
        CHECK(!Intersects(r.st.noticeRect, r.st.typingRect));
        CHECK(r.st.typingRect.w <= r.st.canvasMax.y);
        CHECK(PressIn(r, popup, "Clear all##clra")); // menu remains usable
        CHECK(Popup() != nullptr);
    }
}

static void TestViewAndRightClick() {
    for (bool project : {false, true}) {
        Rig r; r.in.independent = project; r.st.full = true; r.Left();
        r.in.selected = 1; r.Frame(3);
        CHECK(PressBottom(r, "Level##btlv") && GImGui->HoveredIdIsDisabled);
        CHECK(r.Count(MapEvent::Level) == 0);
        r.Click(1, r.Px(10, 0));
        CHECK(Popup());
        CHECK(PressIn(r, Popup(), project ? "Break link here" : "Break link here (same colour)"));
        CHECK(r.Count(MapEvent::PathBreak) == 0);
        r.Press(ImGuiKey_Escape);
        r.Ctrl(true); r.Press(ImGuiKey_Z); r.Press(ImGuiKey_Y); r.Ctrl(false);
        CHECK(!r.Count(MapEvent::Undo) && !r.Count(MapEvent::Redo));
        for (bool edit : {false, true}) {
            r.st.edit = edit; r.Left(); r.in.selected = 1;
            r.st.multi = {{0,1},{0,2}}; r.Frame(2); r.Clear();
            const auto empty = r.Px(10, 12);
            r.Drag(1, empty, Add(empty, 35, 0));
            CHECK(r.st.multi.size() == 2 && r.log.empty());
            r.Click(1, empty);
            CHECK(r.st.multi.empty() && r.in.selected == size_t(-1) && r.Count(MapEvent::Select) == 1);
            r.in.selected = 1; r.st.placeStick = edit; r.Frame(); r.Clear();
            if (edit) {
                r.Click(1, empty);
                CHECK(!r.st.placeStick && r.in.selected == 1 && r.log.empty());
            }
            r.Click(1, empty);
            CHECK(r.in.selected == size_t(-1) && r.Count(MapEvent::Select) == 1);
        }
    }
}

// #43: Connect needs EDIT; in View it is greyed out and says so instead of arming and silently dropping
static void TestConnectNeedsEdit() {
    {
        Rig r; r.Left(); r.st.full = true; r.in.selected = 0; r.Frame(3);
        CHECK(PressBottom(r, "Connect##btcn") && GImGui->HoveredIdIsDisabled);   // greyed out in View
        CHECK(!r.st.connectFrom.Ok());
        CHECK(mapview::EditOnlyTip(r.st, "x").rfind(mapview::kEditOnlyHint, 0) == 0);
        r.st.edit = true; r.Frame(2);
        CHECK(mapview::EditOnlyTip(r.st, "x") == "x");
        CHECK(PressBottom(r, "Connect##btcn") && !GImGui->HoveredIdIsDisabled);
        r.Frame(2);
        CHECK(r.st.connectFrom.Ok());
    }
    {
        Rig r; r.Left();
        r.Click(1, r.Px(20, 0)); r.in.selected = 1; r.Frame();
        CHECK(Popup());
        CHECK(PressIn(r, Popup(), "Connect to stick (Edit only)##cxPC") && GImGui->HoveredIdIsDisabled);
        r.Frame(2);
        CHECK(!r.st.connectFrom.Ok());
    }
    {
        Rig r; r.Left(); r.st.edit = true; r.Frame(2);
        r.Click(1, r.Px(20, 0)); r.in.selected = 1; r.Frame();
        CHECK(PressIn(r, Popup(), "Connect to stick...##cxPC"));
        CHECK(r.st.connectFrom.Ok());
    }
}

static void TestFooterTooltips() {
    Rig r; r.Left(); r.st.full = true; r.in.have = true; r.in.selected = 0; r.Frame(3);
    CHECK(PressBottom(r, "Manual path##btmp"));
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    r.Frame(60);
    ImVec4 tip = mapview::LastTipRect();
    CHECK(tip.z > tip.x && tip.w < mouse.y);
    r.in.independent = true; r.Frame(60); // the loop tool replaces manual mode for projects
    tip = mapview::LastTipRect();
    CHECK(tip.z > tip.x && tip.w < mouse.y);
}

static void TestOverlayToolbar() {
    Rig r;
    auto* map = ImGui::FindWindowByName("##survey_design_map");
    r.in.drawPassControls = []() { ImGui::TextUnformatted("Pass depth"); };
    r.Frame(2);
    CHECK(!DrewCaps(map, "PASSES")); // Game stakes
    r.in.independent = true; r.Left(); r.Frame(3);
    auto tip = [&]() {
        std::string text;
        r.Frame(30); r.Frame(1, &text);
        return text;
    };
    CHECK(DrewCaps(map, "PASSES", paper::kInk));
    CHECK(HoverBottom(r, "Passes##btpasses"));
    auto text = tip();
    CHECK(text.find("Plan stepped cuts") != text.npos && text.find("Shortcut:") == text.npos);
    r.in.keyName = [](const char* name) {
        if (!strcmp(name, "selection dig passes")) return "Alt+P / Mouse4";
        if (!strcmp(name, "selection world")) return "Alt+W";
        if (!strcmp(name, "selection depth")) return "Alt+D";
        if (!strcmp(name, "selection detail")) return "Alt+I";
        if (!strcmp(name, "show in world")) return "Ctrl+F7";
        if (!strcmp(name, "world depth toggle")) return "F8";
        if (!strcmp(name, "world detail")) return "Ctrl+F9";
        return "none";
    };
    text = tip();
    CHECK(text.find("Alt+P") != text.npos && text.find("Mouse4") != text.npos);
    auto command = [&](const char* name) {
        commands::Begin(name); r.Frame();
        CHECK(commands::pending.empty());
        commands::Begin(); r.Frame(2);
    };
    command("selection dig passes");
    CHECK(Popup() && DrewCaps(map, "PASSES", paper::kPaper) && !r.Count(MapEvent::ToggleFollowCurves));
    command("map cancel");
    CHECK(!Popup() && DrewCaps(map, "PASSES", paper::kInk));
    r.in.passPlanned = true; r.Frame();
    CHECK(DrewCaps(map, "PASSES", paper::kPaper));
    r.in.passPlanned = false; r.Frame();
    CHECK(DrewCaps(map, "PASSES", paper::kInk));

    CHECK(PressBottom(r, "World##btwo") && r.Count(MapEvent::ToggleWorld) == 1);
    text = tip();
    CHECK(text.find("Alt+W") != text.npos && text.find("Ctrl+F7") != text.npos);
    CHECK(DrewCaps(map, "TERRAIN DEPTH", paper::kPaper));
    CHECK(PressBottom(r, "Depth##btwd") && r.Count(MapEvent::ToggleWorldDepth) == 1);
    text = tip();
    CHECK(text.find("Alt+D") != text.npos && text.find("F8") != text.npos && text.find("Ctrl+Shift+F7") != text.npos);
    CHECK(PressBottom(r, "Detail##btdet") && r.Count(MapEvent::CycleWorldDetail) == 1);
    text = tip();
    CHECK(text.find("Alt+I") != text.npos && text.find("Ctrl+F9") != text.npos && text.find("focus") != text.npos);

    r.in.worldDepthOn = false; r.Frame(3);
    CHECK(DrewCaps(map, "SEE-THRU", paper::kInk));
    CHECK(PressBottom(r, "See-thru##btwd") && r.Count(MapEvent::ToggleWorldDepth) == 2);
    command("selection depth");
    CHECK(r.Count(MapEvent::ToggleWorldDepth) == 3);
    r.in.keyName = [](const char* name) { return !strcmp(name, "world depth toggle") ? "Alt+F8" : ""; };
    text = tip();
    CHECK(text.find("Alt+F8") != text.npos && text.find("unbound") == text.npos);

    r.in.worldDepthOn = true;
    for (const char* locale : {"de", "zh-CN"}) {
        l10n::language = settings_spec::LanguageIndex(locale); r.Frame(3);
        const auto caption = mapview::BarCaption(l10n::UiMapTerrainDepth);
        CHECK(DrewCaps(map, caption.text ? caption.text : "TERRAIN DEPTH", paper::kPaper));
    }
    l10n::language = 0;
}

static void TestDraftHintGeometry() {
    const char* font = "C:/Windows/Fonts/msyh.ttc";
    for (bool chinese : {false, true})
    for (bool full : {false, true}) for (bool open : {false, true})
        for (bool independent : {false, true}) for (int kind : {1, 2}) {
            Rig r;
            if (chinese) {
                if (GetFileAttributesA(font) == INVALID_FILE_ATTRIBUTES) continue;
                ImGui::GetIO().Fonts->AddFontFromFileTTF(font, 16);
                l10n::language = settings_spec::LanguageIndex("zh-CN");
            }
            r.st.full = full; r.st.panelOpen = open;
            r.in.independent = independent; r.in.selected = 1;
            mapview::PenStart(r.st, kind); r.st.pen.snap = false; r.Frame(4);
            const auto a = r.st.canvasMin, b = r.st.canvasMax;
            const auto checkReadout = [&]() {
                const auto block = r.st.draftReadoutRect;
                CHECK(block.z > block.x && block.w > block.y);
                CHECK(block.x >= a.x && block.z <= b.x && block.y >= a.y && block.w <= b.y);
                CHECK(!Intersects(block, r.st.panelRect));
                CHECK(!Intersects(block, r.st.draftHintRect));
                CHECK(!Intersects(block, r.st.legendBounds));
                CHECK(!Intersects(block, r.st.scaleRect));
            };
            r.Click(0, Add(r.Mid(), -50, 40));
            CHECK(r.st.pen.draft.size() == 1 && AtDraftTip(r.st.pen));
            checkReadout();
            for (const auto& pos : {ImVec2(b.x - 50, a.y + 30), ImVec2(a.x + 20, b.y - 60),
                                    ImVec2(a.x + 200, a.y + 45), ImVec2(b.x - 300, b.y - 12)}) {
                r.Move(pos); r.Frame();
                checkReadout();
            }
            r.Move({a.x, a.y - 20}); r.Frame();
            CHECK(r.st.draftReadoutRect.z == 0);
            l10n::language = 0;
        }
    for (bool independent : {false, true}) {
        Rig r; r.st.full = true; r.st.edit = true; r.in.independent = independent; r.in.selected = 1;
        r.in.canSwitchSource = true;
        r.Frame(3);
        CHECK(r.Button("###mmore"));
        if (GImGui->OpenPopupStack.Size > 0 && r.HoverIn(GImGui->OpenPopupStack.back().Window, "Bake bank##sprb")) {
            r.Button(0, true); r.Button(0, false); r.Frame(2);
        }
        // Native stakes route this event through EditKeys to the same preview.
        CHECK(r.Count(independent ? MapEvent::PreviewGameBake : MapEvent::BakeBank) == 1 && r.log.size() == 1 && !GImGui->OpenPopupStack.Size);
    }
    for (const ImVec2 display : {ImVec2(2560, 1440), ImVec2(1280, 720)})
        for (bool independent : {false, true}) for (int kind : {1, 2}) {
            Rig r; ImGui::GetIO().DisplaySize = display;
            r.st.full = true; r.in.independent = independent;
            // A full legend is the tight case on a reduced display.
            for (int area = 2; area < 8; ++area)
                r.d.f.push_back({"Road", false, {{double(area * 10), 30, 10, 1, 1}}, area});
            r.in.selected = 1; mapview::PenStart(r.st, kind); r.Frame(3);
            CHECK(std::string(mapview::DraftFooter(r.st.pen).text[0]).starts_with(kind == 1 ? "NEW ROAD" : "NEW PAD"));
            r.st.pen.note = "Cannot finish: at least two points are needed.";
            r.st.pen.noteUntil = ImGui::GetTime() + 100;
            r.Frame(2);
            CHECK(r.st.legendBounds.z > r.st.legendBounds.x);
            CHECK(r.st.scaleRect.z > r.st.scaleRect.x);
            CHECK(r.st.panelRect.z > r.st.panelRect.x);
            CHECK(r.st.draftHintRect.z > r.st.draftHintRect.x);
            CHECK(!Intersects(r.st.draftHintRect, r.st.legendBounds));
            CHECK(!Intersects(r.st.draftHintRect, r.st.scaleRect));
            CHECK(!Intersects(r.st.draftHintRect, r.st.panelRect));
            CHECK(r.st.draftHintRect.x >= r.st.canvasMin.x && r.st.draftHintRect.z <= r.st.canvasMax.x);
            CHECK(r.st.draftHintRect.y >= r.st.canvasMin.y && r.st.draftHintRect.w <= r.st.canvasMax.y);
        }
}

// Inspect renderer order, not vertex creation order: the splitter reorders indices.
static bool DraftBeforeBackground(const Rig& r, ImVec4 box, ImU32 bg) {
    const ImU32 pen=mapview::SlotColour(r.in,r.st.pen.target.area);
    auto* w=ImGui::FindWindowByName("##survey_design_map");
    if (!w) return false;
    auto* dl=w->DrawList; int seq=0, lastPen=-1, firstBg=INT_MAX;
    bool clipped=true;
    for (const auto& cmd:dl->CmdBuffer) for (unsigned i=0;i+2<cmd.ElemCount;i+=3,++seq) {
        const ImDrawVert* v[3];
        for (int j=0;j<3;++j) v[j]=&dl->VtxBuffer[cmd.VtxOffset+dl->IdxBuffer[cmd.IdxOffset+i+j]];
        const float minx=std::min({v[0]->pos.x,v[1]->pos.x,v[2]->pos.x});
        const float maxx=std::max({v[0]->pos.x,v[1]->pos.x,v[2]->pos.x});
        const float miny=std::min({v[0]->pos.y,v[1]->pos.y,v[2]->pos.y});
        const float maxy=std::max({v[0]->pos.y,v[1]->pos.y,v[2]->pos.y});
        if (minx>=box.z || maxx<=box.x || miny>=box.w || maxy<=box.y) continue;
        if (v[0]->col==bg && v[1]->col==bg && v[2]->col==bg) firstBg=std::min(firstBg,seq);
        if (((v[0]->col|v[1]->col|v[2]->col)&0x00ffffff)==(pen&0x00ffffff) &&
            (v[0]->col==pen || v[1]->col==pen || v[2]->col==pen)) {
            lastPen=std::max(lastPen,seq);
            clipped &= cmd.ClipRect.x>=r.st.canvasMin.x-1 && cmd.ClipRect.y>=r.st.canvasMin.y-1 &&
                       cmd.ClipRect.z<=r.st.canvasMax.x+1 && cmd.ClipRect.w<=r.st.canvasMax.y+1;
        }
    }
    return lastPen>=0 && firstBg<INT_MAX && lastPen<firstBg && clipped;
}
static void TestDraftControlsLayer() {
    for (const ImVec2 display : {ImVec2(2560,1440), ImVec2(1280,720)}) {
        Rig r; ImGui::GetIO().DisplaySize=display; r.st.full=true;
        r.in.independent=true; r.st.panelOpen=false; r.in.selected=1;
        mapview::PenStart(r.st,1); r.st.pen.colour=7; r.st.pen.snap=false; r.Frame(4);
        r.Move({0,0});
        const float k=paper::S();
        const ImVec4 north{r.st.canvasMax.x-42*k,r.st.canvasMin.y+18*k,
                           r.st.canvasMax.x-6*k,r.st.canvasMin.y+54*k};
        const ImVec4 boxes[]={r.st.panelRect,r.st.legendBounds,r.st.scaleRect,north};
        const ImU32 bg[]={IM_COL32(246,236,196,245),IM_COL32(246,236,196,235),
                          IM_COL32(246,236,196,235),IM_COL32(246,236,196,235)};
        for (int test=0;test<4;++test) {
            const auto box=boxes[test]; CHECK(box.z>box.x && box.w>box.y);
            const float y=(box.y+box.w)*.5f;
            const ImVec2 left{r.st.canvasMin.x+2*k,y}, right{r.st.canvasMax.x-2*k,y};
            r.st.pen.draft={{r.WX(left),r.WZ(left),10},{r.WX(right),r.WZ(right),10}};
            r.Frame(); CHECK(DraftBeforeBackground(r,box,bg[test]));
        }
        // The real two-corner preview intersects the folded Properties panel.
        for (bool independent : {false,true}) {
            r.in.independent=independent; mapview::PenStart(r.st,2);
            r.st.pen.colour=7; r.st.pen.snap=false; r.Frame(3);
            const auto box=r.st.panelRect;
            r.Click(0,{box.x+20*k,box.y-10*k});
            r.Move({box.x+120*k,box.w+20*k}); r.Frame();
            CHECK(r.st.pen.cursor && r.st.pen.draft.size()==1 && r.st.pen.preview.size()==4);
            CHECK(DraftBeforeBackground(r,box,IM_COL32(246,236,196,245)));
            if (!independent) { mapview::PenExit(r.st); r.Frame(25); } // separate the first clicks
        }
        CHECK(!r.st.panelOpen);
        CHECK(PressIn(r,Named("selpanel"),"Show##sph"));
        CHECK(r.st.panelOpen && r.st.pen.kind==2);
    }
}

// Issue #45: the import panel's copies between game stakes and S&D points (Game stakes view).
static void TestStakeConvertPanel() {
    Rig r; r.st.edit = true; r.Left();
    r.st.importOpen = true;
    r.in.canConvert = true;
    r.Frame(2);
    // Game stakes -> S&D: both colours with stakes start chosen. Leave Blue out, then confirm.
    CHECK(r.Button("Blue 2##copyCol1") && !((r.st.copyColours >> 1) & 1));
    CHECK(r.Button("Copy to S&D##copyStakes") && r.Count(MapEvent::CopyStakesToProject) == 0);
    CHECK(r.st.copyConfirmUntil > ImGui::GetTime());
    r.Button(0,true); r.Button(0,false); r.Frame();
    CHECK(r.Count(MapEvent::CopyStakesToProject) == 1);
    CHECK(r.log.back().refs.size() == 1 && r.log.back().refs[0].area == 0);

    // S&D -> game: nothing offered without a project, and nothing to plant without picks.
    std::vector<stake::Feature> features(3);
    features[0].elementId = 4; features[0].name = "Haul"; features[0].pts = {{0,0,1}};
    features[1].elementId = 7; features[1].pad = true; features[1].pts = {{0,0,1},{5,0,1},{0,5,1}};
    features[2].elementId = 9; features[2].pts = {{0,0,1}};
    r.in.projectFeatures = &features;
    int previews = 0;
    r.in.previewPlant = [&](const auto& picks, std::string& preview) {
        ++previews;
        CHECK(picks.size() == 2);
        preview = previews == 1 ? "Different heights" : "A notch fills in.";
        return previews > 1;
    };
    r.st.convertPicks = {{3, 7}, {0, 4}, {5, 99}};       // 99: an element that is gone
    r.Frame(2);
    CHECK(r.st.convertPicks.size() == 2);
    r.Clear();
    CHECK(r.Button("Plant 2 in game##plantElements") && r.Count(MapEvent::PlantProjectElements) == 0);
    CHECK(!r.st.convertConfirmUntil && r.st.convertPreview == "Different heights");
    r.Frame(60);
    CHECK(mapview::LastTipRect().z == 0 && r.st.convertPreview == "Different heights");
    std::string refusedText;
    r.Frame(1, &refusedText);
    CHECK(refusedText.find("Different heights") != std::string::npos);
    CHECK(r.Button("Plant 2 in game##plantElements") && r.Count(MapEvent::PlantProjectElements) == 0);
    CHECK(r.st.convertConfirmUntil > ImGui::GetTime() && r.st.convertPreview == "A notch fills in.");
    std::string armedText;
    r.Frame(60);
    CHECK(mapview::LastTipRect().z == 0);
    r.Frame(1, &armedText);
    CHECK(armedText.find("replaces the stakes in Red") != std::string::npos);
    CHECK(armedText.find("A notch fills in.") != std::string::npos);
    r.st.convertConfirmUntil = ImGui::GetTime() - 1;
    r.Frame();
    CHECK(r.st.convertPreview.empty() && r.Count(MapEvent::PlantProjectElements) == 0);
    CHECK(r.Button("Plant 2 in game##plantElements"));
    r.Button(0,true); r.Button(0,false); r.Frame();
    CHECK(r.Count(MapEvent::PlantProjectElements) == 1);
    const auto& e = r.log.back();
    CHECK(previews == 3 && e.value == "A notch fills in." && r.st.convertPreview.empty());
    CHECK(e.refs.size() == 2 && e.refs[0].area == 3 && e.refs[0].id == 7 && e.refs[1].area == 0 && e.refs[1].id == 4);
    r.Clear();
    CHECK(r.Button("Plant 2 in game##plantElements") && r.st.convertConfirmUntil > 0);
    features[1].elementId = 77;
    r.Frame();
    CHECK(r.st.convertPicks.size() == 1 && r.st.convertPreview.empty() &&
          !r.st.convertConfirmUntil && r.Count(MapEvent::PlantProjectElements) == 0);
    r.st.Reset();
    CHECK(r.st.convertPicks.empty() && !r.st.convertConfirmUntil && r.st.copyColours == 0xFF);
}

static void TestGroundChange() {
    mapview::MapInput in;
    mapview::MapState st;
    vol::Report report;
    report.Observe({5, 3, 12});
    report.Observe({-2, 6, 7});
    in.currentVolumes = &report;
    float delta = 0;
    int reads = 0;
    in.ground = [&](float x, float z, float* y) {
        ++reads;
        CHECK((x == 5 && z == 3) || (x == -2 && z == 6));
        *y = x == 5 ? 12.f + delta : 7.f;
        return true;
    };
    st.ppm = 2.5;
    auto check = st.groundCheck.Read(in, .03, 1, 0);
    CHECK(check.checked == 2 && !check.changed && reads == 2);
    st.ppm = 15; st.cx += 1000; st.unfinished = true;
    st.ground.Make(100,100,110,110,2);
    st.design.Make(-5,-5,5,5,1);
    check = st.groundCheck.Read(in, .03, 2, 1);
    CHECK(check.checked == 2 && !check.changed && reads == 4);
    delta = -.05f;
    CHECK(!st.groundCheck.Read(in, .03, 3, 1.1).changed && reads == 4);
    CHECK(st.groundCheck.Read(in, .03, 4, 2).changed == 1 && reads == 6);
    CHECK(!st.groundCheck.Read(in, .10, 5, 2.1).changed && reads == 8);
    delta = .25f;
    CHECK(st.groundCheck.Read(in, .10, 8, 2.2).changed == 1 && reads == 10);
    report.probes[0].ground += delta;
    report.completed += std::chrono::seconds(1);
    CHECK(!st.groundCheck.Read(in, .10, 9, 2.3).changed && reads == 12);
    in.site++;
    in.ground = {};
    CHECK(!st.groundCheck.Read(in, .10, 10, 2.4).checked);
}

static void TestQuantitiesCoverage() {
    Rig r;
    CHECK(mapview::RoadWidthNote(r.in).text == "Road width measured 8.00 m, drawn 6.00 m");
    r.in.roadDefaultWidth = [](const stake::Feature&) { return 8.; };
    CHECK(mapview::RoadWidthNote(r.in).text.empty());
    r.in.segmentWidth = [](int area, uint32_t a, uint32_t, double base) {
        return area == 0 && a == 2 ? 7. : base;
    };
    CHECK(mapview::RoadWidthNote(r.in).text == "Road width measured 8.00 m, drawn 7.00-8.00 m");
    CHECK(mapview::RoadWidthNote(r.in, 0, 0, 1).text.empty());
    CHECK(mapview::RoadWidthNote(r.in, 0, 1, 2).text == "Road width measured 8.00 m, drawn 7.00 m");
    CHECK(mapview::RoadWidthNote(r.in, 1).text.empty());
    r.al[0] = align::Build(r.d.f[0], 0, [](const stake::P&) { return 0.; }, 5, 2);
    std::vector<bank::Surface> fits{bank::Make(r.al[0], nullptr, 0, 1, nullptr, {8., 7.})};
    r.in.banks = &fits;
    CHECK(mapview::RoadWidthNote(r.in, 0, 0, 1).text == "Road width measured 8.00 m, drawn 7.50-8.00 m");
    CHECK(mapview::RoadWidthNote(r.in, 0, 1, 2).text == "Road width measured 8.00 m, drawn 7.00-7.50 m");
    r.in.banks = nullptr;
    r.in.independent = true;
    CHECK(mapview::RoadWidthNote(r.in).text.empty());
    r.in.independent = false;
    r.in.roadDefaultWidth = {};
    r.in.segmentWidth = {};
    readout::standard = true;
    CHECK(mapview::RoadWidthNote(r.in).text == "Road width measured 26.25 ft, drawn 19.69 ft");
    readout::standard = false;
    vol::Report original, current;
    r.in.originalVolumes = &original;
    r.in.currentVolumes = &current;
    r.in.volumesReady = true;
    r.in.survey.slopeReach = 8;
    current.total.cells = original.total.cells = 100;
    CHECK(r.Hover("###mqty"));
    r.Button(0,true); r.Button(0,false); r.Frame();
    auto capture = [&]() {
        std::string text;
        r.Frame(1, &text);
        return text;
    };
    r.in.survey.originalCoverage = {true, 0, 286, 0};
    r.in.survey.currentCoverage = {true, 0, 1471, 0};
    auto text = capture();
    CHECK(text.find("Road width measured") != std::string::npos);
    CHECK(text.find("Footprint complete") != std::string::npos && text.find("missing 0.0%") != std::string::npos);
    CHECK(text.find("Slope search-band readings missing") != std::string::npos);
    CHECK(text.find("clipped") == std::string::npos);
    CHECK(text.find("No ground samples available for comparison") != std::string::npos);
    current.Observe({0,0,5});
    current.Observe({10,0,7});
    current.Observe({-21,0,2}); // outside this fixture's readable ground
    current.completed = std::chrono::steady_clock::now();
    text = capture();
    CHECK(text.find("Ground change beyond tolerance (1/2 checked)") != std::string::npos);
    CHECK(text.find("Samples unavailable for recheck (1)") != std::string::npos);
    r.in.survey.originalCoverage = {true, 2, 0, 0};
    r.in.survey.currentCoverage = {true, 2, 0, 0};
    current.total.missing = original.total.missing = 2;
    text = capture();
    CHECK(text.find("Footprint readings missing") != std::string::npos && text.find("missing 2.0%") != std::string::npos);
    CHECK(text.find("search-band") == std::string::npos);
    r.in.survey.currentCoverage.clippedSlopeBand = 3;
    r.in.volumesStale = true;
    text = capture();
    CHECK(text.find("Ground change beyond tolerance") == std::string::npos);
    CHECK(text.find("Quantities are stale") != std::string::npos && text.find("Slope cells clipped") != std::string::npos);
    r.in.volumesReady = r.in.volumesStale = false;
    r.in.volumesRunning = true;
    text = capture();
    CHECK(text.find("Recomputing quantities") != std::string::npos && text.find("Footprint complete") == std::string::npos);
    using namespace l10n;
    const int zh = settings_spec::LanguageIndex("zh-CN");
    language = zh;
    CHECK(capture().find("Recomputing quantities") != std::string::npos);
    CHECK(mapview::PlayerNotice("Volumes off", nullptr).text == "Volumes off");
    language = settings_spec::LanguageIndex("de");
    CHECK(mapview::CutFillLine(.03).text == "ABTRAG 0.03");
    CHECK(mapview::CutFillLine(-.03).text == "AUFTRAG 0.03");
    CHECK(mapview::CutFillLine(-.029).text == "IM SOLL");
    CHECK(mapview::PlayerNotice("Volumes: unknown", nullptr).text == "Volumes: unknown");
    language = zh;
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) {
        auto* face = ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16);
        r.Frame();
        Sentence t{zh};
        CHECK(mapview::CutFillLine(.03).text == t(SlipCut) + " 0.03");
        CHECK(mapview::CutFillLine(-.03).text == t(SlipFill) + " 0.03");
        CHECK(mapview::CutFillLine(-.029).text == t(SlipOnGrade));
        CHECK(capture().find(t(QtyRecomputing)) != std::string::npos);
        CHECK(mapview::PlayerNotice("Volumes off", nullptr).font == face);
        CHECK(mapview::PlayerNotice("Volumes off", nullptr).text == t(QtyOff));
        CHECK(mapview::PlayerNotice("Volumes: unknown", nullptr).text == "Volumes: unknown");
        CHECK(mapview::QuantityStatusLine("Quantities LOCAL").text == t(QtyLocal));
        CHECK(mapview::RoadWidthNote(r.in).text == t(QtyRoadWidths, {"8.00 m","6.00 m"}));
        CHECK(mapview::QuantityStatusLine("Unknown {0}%").text == "Unknown {0}%");
        r.in.syncQuantities = "Original HOST abcd1234 | Remaining LIVE";
        r.in.followingHost = true;
        r.in.volumesRunning = false;
        r.in.volumesReady = true;
        r.in.survey.volUnit = "yd3";
        r.in.survey.volScale = 1.30795062;
        current.total.cut = 10; current.total.fill = 20; current.total.onGrade = 49;
        text = capture();
        CHECK(text.find(t(QtyHost, {"abcd1234"})) != text.npos);
        CHECK(text.find(t(QtyHostTolerance, {"3", "cm"})) != text.npos);
        CHECK(text.find(t(QtyBalance, {"13", "26", "-13", "yd3"})) != text.npos);
        CHECK(text.find(t(QtyProgress, {"50.0", "2.0"})) != text.npos);
        CHECK(text.find(t(QtyBothCounts, {t(QtyFootprintGap), "2", "2"})) != text.npos);
        CHECK(text.find(t(QtyClipped, {"8", "m"})) != text.npos);
        current.total.cut = 30;
        r.in.volumesStale = true;
        text = capture();
        CHECK(text.find(t(QtyBalance, {"39", "26", "+13", "yd3"})) != text.npos);
        CHECK(text.find(t(QtyStale)) != text.npos);
        CHECK(PressIn(r, Popup(), "Refresh quantities") && r.st.refreshExplicit);
        r.in.followingHost = false;
        r.Frame(2);
        CHECK(PressIn(r, Popup(), "Tolerance: 3 cm##tol") && Near(r.st.tolerance, .04));
        CHECK(PressIn(r, Popup(), "UNFINISHED") && r.st.unfinished);
    }
    language = 0;
}

static void TestGroupOwnersAboveMap() {
    Rig r;
    r.in.isMultiplayer = true;
    const auto rules = mpown::g_table;
    mpown::g_open = true;
    auto frame = [&] {
        ImGui::NewFrame();
        if (mpown::PanelOpen()) mpown::Panel();  // Submitted before the map, as in the game.
        r.in.ownersOpen = mpown::PanelOpen();
        mapview::Draw(r.st, r.in, &r.open);
        ImGui::Render();
    };
    frame(); frame(); frame();
    auto* owners = Named("##survey_design_owners");
    auto* map = Named("##survey_design_map");
    CHECK(owners && map && ImGui::IsWindowAbove(owners, map));
    if (owners && map) {
        // Click the exposed canvas. It can take focus without burying the panel.
        auto& io = ImGui::GetIO();
        io.AddMousePosEvent(r.st.canvasMin.x + 48, r.Mid().y); frame();
        CHECK(GImGui->HoveredWindow == map);
        io.AddMouseButtonEvent(0, true); frame();
        io.AddMouseButtonEvent(0, false); frame();
        CHECK(mpown::PanelOpen() && ImGui::IsWindowAbove(owners, map));
        ImRect overlap = owners->Rect();
        overlap.ClipWith(map->Rect());
        CHECK(!overlap.IsInverted());
        io.AddMousePosEvent(overlap.GetCenter().x, overlap.GetCenter().y); frame();
        CHECK(GImGui->HoveredWindow == owners && mpown::g_table == rules);
    }
    mpown::g_open = false;
    frame();
    CHECK(map && !(map->Flags & ImGuiWindowFlags_NoBringToFrontOnFocus));
}

static void TestEarthworkReport() {
    Rig r;
    r.Left();
    r.st.edit = true;
    r.Frame(2); // Edit changes the canvas origin when its toolbar appears.
    r.Click(0,r.Px(20,0));
    CHECK(r.in.selected==1);
    r.Ctrl(true); r.Click(0,r.Px(0,0)); r.Ctrl(false);
    CHECK(Same(r.st.multi,{{0,1},{0,2}}));
    r.Clear();
    CHECK(r.Button("###mqty") && PressIn(r,Popup(),"Earthwork report"));
    CHECK(r.st.reportSection && r.st.refreshVolumes && r.st.refreshExplicit);
    CHECK(r.st.reportOpen && !Popup());
    r.Frame(3);
    auto* report = Named("###earthworkReport");
    CHECK(report);
    if (!report) return;
    auto spot = ImVec2(r.Mid().x, r.st.canvasMax.y - 55);
    double before = r.st.cx;
    r.Drag(1, spot, Add(spot, 40, 0));
    CHECK(r.st.cx != before && r.st.reportOpen && r.st.reportSection && report->Active);
    const double zoom = r.st.ppm;
    ImGui::GetIO().AddMouseWheelEvent(0, 1);
    r.Frame(2);
    CHECK(r.st.ppm != zoom && report->Active);
    r.Press(ImGuiKey_Tab);
    CHECK(r.st.focus && report->Active);
    r.Press(ImGuiKey_Tab);
    CHECK(!r.st.focus && report->Active);
    auto title = Add(report->Pos, 100, 8);
    r.Drag(0, title, Add(title, 45, 22));
    CHECK(report->Pos.x > title.x - 70 && r.log.empty());
    r.Frame(25);
    title = Add(report->Pos, 100, 8);
    r.Click(0, title); r.Click(0, title); r.Frame(2);
    CHECK(report->Collapsed && r.st.reportOpen);
    r.Frame(25);
    r.Click(0, title); r.Click(0, title); r.Frame(2);
    CHECK(!report->Collapsed && r.st.reportSection);
    r.st.refreshVolumes = r.st.refreshExplicit = false;
    r.in.volumesOn = r.in.volumesRunning = true;
    auto capture = [&]() {
        std::string text;
        r.Frame(2);
        r.Frame(1,&text);
        return text;
    };
    CHECK(capture().find("Measuring cut and fill") != std::string::npos);
    vol::Job job;
    vol::Params params;
    params.remaining = true;
    params.density = 2;
    CHECK(job.Start(r.d,params,&r.d));
    while (job.Running()) job.Step([](float x,float,float* y){ *y = 9 + x*.05f; return true; },512);
    r.in.originalVolumes = r.in.currentVolumes = &job.Result();
    r.in.volumeDensity = params.density;
    r.in.volumesRunning = false; r.in.volumesReady = true;
    auto text = capture();
    CHECK(text.find("Red 1 to Red 2") != std::string::npos);
    CHECK(text.find("Fill left  160.0") != std::string::npos && text.find("320.0 t") != std::string::npos);
    CHECK(text.find("On grade %") == std::string::npos);
    CHECK(text.find("metric tonnes at 2 t/") != std::string::npos);
    r.in.survey.volUnit = "yd3"; r.in.survey.volScale = readout::cubicYardsPerCubicMetre;
    text = capture();
    CHECK(text.find("209.3 yd3") != std::string::npos && text.find("320.0 t") != std::string::npos);
    CHECK(PressIn(r,Named("###earthworkReport"),"Whole project"));
    text = capture();
    CHECK(!r.st.reportSection && text.find("Remaining by element") != std::string::npos);
    CHECK(text.find("Blue road") != std::string::npos && text.find("Red road") != std::string::npos);
    auto elements = job.Result();
    elements.f[0].cells = 11;
    elements.f[0].missing = 3;
    elements.f[0].onGrade = 3;
    elements.f[1].cells = elements.f[1].missing = 7;
    elements.f[1].slopeArea = 1; // Measured slopes do not provide a footprint completion value.
    elements.f[1].cut = 0;
    elements.f[1].fill = 0;
    elements.f[1].cutTonnes = 0;
    elements.f[1].fillTonnes = 0;
    elements.total.missing = 10;
    r.in.currentVolumes = &elements;
    const auto display = ImGui::GetIO().DisplaySize;
    for (float width : {display.x, 540.0f}) {
        ImGui::GetIO().DisplaySize.x = width;
        text = capture();
        const auto red = text.find("Red road *",text.find("On grade %"));
        const auto blue = text.find("Blue road *",red);
        CHECK(red != text.npos && blue != text.npos);
        if (red != text.npos && blue != text.npos) {
            CHECK(text.substr(red,blue-red).find("37.5%") != text.npos);
            const auto end = text.find("* Missing readings",blue);
            CHECK(end != text.npos);
            const auto unmeasured = text.substr(blue,end-blue);
            CHECK(unmeasured.find("--",unmeasured.find("0.0")) != text.npos);
            CHECK(unmeasured.find('%') == text.npos);
        }
    }
    ImGui::GetIO().DisplaySize = display;
    r.in.currentVolumes = &job.Result();
    r.Frame(3);
    CHECK(PressIn(r,Named("###earthworkReport"),"Road section") && r.st.reportSection);
    vol::Job gaps;
    CHECK(gaps.Start(r.d,params,&r.d));
    while (gaps.Running()) gaps.Step([](float x,float,float* y){ *y=10; return x>30; },512);
    r.in.currentVolumes = &gaps.Result();
    text = capture();
    CHECK(text.find("No usable ground readings") != std::string::npos && text.find("Fill left")==std::string::npos);
    CHECK(text.find("Footprint readings missing") != std::string::npos);
    using namespace l10n;
    language = settings_spec::LanguageIndex("zh-CN");
    text = capture(); // no CJK face yet
    CHECK(text.find("Earthwork report") != text.npos);
    CHECK(text.find("No usable ground readings") != text.npos);
    const char* font = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(font) != INVALID_FILE_ATTRIBUTES) {
        ImGui::GetIO().Fonts->AddFontFromFileTTF(font, 16);
        r.in.syncQuantities = "Quantities LOCAL";
        text = capture();
        Sentence zh{language};
        CHECK(text.find(zh(QtyReport)) != text.npos && Named("###earthworkReport") == report);
        CHECK(text.find(zh(QtyReportNoGround)) != text.npos);
        CHECK(text.find(zh(QtyFootprintGap)) != text.npos);
        CHECK(text.find(zh(QtyLocal)) != text.npos);
        r.in.syncQuantities.clear();
        r.in.currentVolumes = &job.Result();
        text = capture();
        CHECK(text.find(zh(QtyReportEndpoints, {"Red 1", "Red 2", "Red road"})) != text.npos);
        CHECK(text.find("209.3 yd3") != text.npos && text.find("320.0 t") != text.npos);
        CHECK(text.find(zh(QtyReportBringIn, {"320.0 t"})) != text.npos);
        CHECK(text.find(zh(QtyReportOnGrade)) == text.npos);
        CHECK(PressIn(r, report, "Whole project") && !r.st.reportSection);
        r.in.currentVolumes = &elements;
        r.st.multi.clear();
        text = capture();
        CHECK(text.find(zh(QtyReportSelect, {"Ctrl"})) != text.npos);
        CHECK(text.find(zh(QtyReportGrade)) != text.npos && text.find(zh(QtyReportElements)) != text.npos);
        CHECK(text.find(zh(QtyReportCutVolume, {"yd3"})) != text.npos);
        CHECK(text.find(zh(QtyReportFillVolume, {"yd3"})) != text.npos);
        CHECK(text.find(zh(QtyReportCutMass, {"t"})) != text.npos && text.find(zh(QtyReportFillMass, {"t"})) != text.npos);
        CHECK(text.find(zh(QtyReportOriginal)) != text.npos && text.find(zh(QtyReportRemaining)) != text.npos);
        CHECK(text.find(zh(QtyReportOnGrade)) != text.npos && text.find(zh(QtyReportIncomplete)) != text.npos);
        CHECK(text.find("Blue road *") != text.npos && text.find("Red road *") != text.npos);
        elements.total.cut = 100; elements.total.cutTonnes = 200;
        elements.total.fill = elements.total.fillTonnes = 0;
        CHECK(capture().find(zh(QtyReportHaulAway, {"200.0 t"})) != text.npos);
        elements.total.cut = elements.total.cutTonnes = 0;
        CHECK(capture().find(zh(QtyReportBalanced, {"0.05 t"})) != text.npos);
        r.in.volumesReady = false;
        CHECK(capture().find(zh(QtyReportRefresh)) != text.npos);
        r.in.volumesRunning = true;
        CHECK(capture().find(zh(QtyReportRunning)) != text.npos);
        r.in.volumesRunning = false;
        r.in.volumesReady = true;
        r.st.multi = {{0,1},{0,2}};
        CHECK(PressIn(r, report, "Road section") && r.st.reportSection);
        CHECK(PressIn(r, report, "Close") && !r.st.reportOpen);
        CHECK(r.Button("###mqty") && PressIn(r, Popup(), "Earthwork report") && r.st.reportOpen && r.st.reportSection);
    }
    language = 0;
    r.in.currentVolumes = &job.Result();
    r.in.volumesStale = true;
    text = capture();
    CHECK(text.find("Design changed") != std::string::npos && text.find("320.0 t") == std::string::npos);
    CHECK(text.find("Earthwork report") != text.npos && Named("###earthworkReport") == report);
    CHECK(PressIn(r,Named("###earthworkReport"),"Refresh quantities") && r.st.refreshVolumes && r.st.refreshExplicit);
    CHECK(PressIn(r,Named("###earthworkReport"),"Close"));
    CHECK(!r.st.reportOpen && !Popup() && Same(r.st.multi,{{0,1},{0,2}}) && r.log.empty());

    r.st.multi = {{0,1},{1,2}};
    CHECK(mapview::ReportEndpoints(r.in,r.st).empty());
    r.st.multi = {{0,1},{0,2}};
    for (bool* invalid : {&r.d.f[0].closed,&r.d.f[0].pad,&r.d.f[0].unlinked}) {
        *invalid = true;
        CHECK(mapview::ReportEndpoints(r.in,r.st).empty());
        *invalid = false;
    }
    r.d.f[0].elementId = 12;
    r.in.independent = true;
    CHECK(mapview::ReportEndpoints(r.in,r.st).size()==2);
}

static void TestAutoDivide() {
    Rig r; r.Left();
    r.in.padDestination=1;
    CHECK(r.Button("###pads") && !r.st.bakeHelp && PressIn(r,Popup(),"How baking works##bakeHelp") && r.st.bakeHelp && Popup());
    CHECK(PressIn(r,Popup(),"How baking works##bakeHelp") && !r.st.bakeHelp);
    CHECK(PressIn(r,Popup(),"Auto subdivide road"));
    CHECK(r.Count(MapEvent::BakeBank)==1 && r.log.back().autoDivide && !r.log.back().roadSection);
    r.Clear();
    r.in.independent=r.in.canSwitchSource=true;
    r.st.multi={{0,1},{0,3}}; r.Frame(3);
    CHECK(r.Button("###pads") && PressIn(r,Popup(),"Auto subdivide section"));
    CHECK(r.Count(MapEvent::PreviewGameBake)==1 && r.log.back().autoDivide && r.log.back().refs.size()==2);
    MapEvent preview{MapEvent::PreviewGameBake};
    preview.autoDivide=true;
    preview.pts={{0,0,0},{0,6,0},{6,0,0},{6,6,0},{5,0,0},{5,6,0},{10,0,0},{10,6,0}};
    preview.parts={{1,4},{3,8}};
    r.st.PreviewBake(preview);
    std::string text;
    r.Frame(3,&text);
    CHECK(text.find("Blue (4)")!=text.npos && text.find("Green (4)")!=text.npos);
    CHECK(!r.st.edit && !r.Count(MapEvent::ConfirmGameBake));
    CHECK(r.Button("Cancel##cancelGameBake") && !r.st.gameBake && !r.Count(MapEvent::ConfirmGameBake));

    CHECK(text.find("Road width measured")==text.npos);
    r.in.independent=false;
    preview.nativeBake=true; preview.stake=0; preview.area=0;
    preview.warning="Pads overlap at joins. Select each colour separately for Hold Grade.";
    r.st.PreviewBake(preview); text.clear(); r.Frame(3,&text);
    CHECK(text.find("Road width measured")!=text.npos && text.find("Blue (4)")!=text.npos);
    CHECK(text.find("Hold Grade")!=text.npos && text.find("Green (4)")!=text.npos);
    r.st.gameBake.reset(); r.in.independent=true;

    // A split switchback lists all four colours in road order.
    MapEvent road{MapEvent::PreviewSelectedBake};
    road.autoDivide=road.road=true;
    for (int leg=0;leg<4;++leg) {
        road.pts.push_back({leg%2 ? 30. : 0.,leg*8.,0});
        road.pts.push_back({leg%2 ? 0. : 30.,leg*8.,0});
        road.parts.push_back({leg+1,road.pts.size()});
    }
    r.st.PreviewBake(road);
    r.Frame(3,&text);
    for (const char* name : {"Blue (2)","Yellow (2)","Green (2)","Black (2)"}) CHECK(text.find(name)!=text.npos);
    CHECK(text.find("game stakes in road order")!=text.npos);
}

static void TestMultiplayerPads() {
    {
        Rig r;
        r.in.isMultiplayer = true;
        r.in.syncPlayer = 3;
        r.in.autoSync = true;
        r.in.followingHost = true;
        r.Frame(2);
        CHECK(!r.in.Access().EditGameStakes() && r.in.Access().LocalColours());
        CHECK(r.Hover("Edit") && GImGui->HoveredIdIsDisabled);
        r.in.followingHost = false;
        r.in.autoSync = false;
        CHECK(r.Hover("Edit") && bool(GImGui->HoveredIdIsDisabled)==!ToolAccess::kGuestStakeRequests);
        r.in.isMultiplayer = false;
        CHECK(r.Button("Edit") && r.st.edit);
    }
    for (int player : {-1, 2}) {
        Rig guest;
        guest.in.isMultiplayer = true;
        guest.in.syncPlayer = 0;
        CHECK(guest.Button("Edit") && guest.st.edit);
        guest.st.placeStick = true;
        guest.st.importOpen = true;
        guest.in.syncPlayer = player;
        guest.Frame(2);
        CHECK(!guest.st.edit && !guest.st.placeStick && !guest.st.importOpen);
        const bool allowed = player>0 && ToolAccess::kGuestStakeRequests;
        CHECK(guest.Hover("Edit") && bool(GImGui->HoveredIdIsDisabled)==!allowed);
        guest.Button(0,true); guest.Button(0,false);
        CHECK(guest.st.edit==allowed);
        // A guest with a number tracks with their own machine. A player still joining cannot.
        CHECK(PressBottom(guest, "Tracking##btfc") && bool(GImGui->HoveredIdIsDisabled)==(player<0));
        CHECK(guest.Count(MapEvent::ToggleFollowCurves)==int(player>=0));
        guest.Clear();
        CHECK(PressBottom(guest, "Next##btnxt") && guest.Count(MapEvent::SelectNext)==1);
        CHECK(guest.Button("###mfile"));
        CHECK(PressIn(guest,Popup(),"Import##imp"));
        CHECK(guest.st.importOpen==allowed && guest.Count(MapEvent::ImportScan)==int(allowed));
        if (allowed) { guest.st.importOpen=false; guest.Frame(2); CHECK(guest.Button("###mfile")); }
        CHECK(PressIn(guest,Popup(),"Export") && guest.Count(MapEvent::Export)==1);
        guest.Frame(2);
        guest.in.syncPlayer = 0;
        guest.Frame(2);
        CHECK(!guest.st.edit);
        CHECK(guest.Button("Edit") && guest.st.edit);
        guest.Clear();
        CHECK(PressBottom(guest, "Tracking##btfc") && guest.Count(MapEvent::ToggleFollowCurves)==1);
        guest.Clear();
        guest.in.syncPlayer = -1;
        guest.in.followCurvesOn = true;                        // stopping always works
        CHECK(PressBottom(guest, "Tracking##btfc") && guest.Count(MapEvent::ToggleFollowCurves)==1);
    }
    Rig r;
    r.in.isMultiplayer=true; r.in.syncPlayer=0;
    r.st.multi={{0,1},{0,3}};
    r.Frame(2);
    CHECK(r.Button("###pads"));
    CHECK(PressIn(r,Popup(),"Bake roadway section"));
    CHECK(r.Count(MapEvent::BakeBank)==1 && r.log.back().nativeBake && r.log.back().roadSection &&
          r.log.back().stake==0 && r.log.back().refs.size()==2);
    r.Clear();
    MapEvent preview{MapEvent::BakeBank};
    preview.nativeBake=true;
    preview.stake=0; preview.area=0;
    preview.pts={{0,0,1},{3,0,1},{0,4,1}};
    preview.coverage={{0,1,2}};
    r.st.PreviewBake(preview);
    r.in.padDestination=3;
    r.Frame(2);
    std::string widthText;
    r.Frame(1, &widthText);
    CHECK(widthText.find("Road width measured") != std::string::npos);
    // View offers the switch itself. It keeps the preview, and a double-click must not plant (BAKE-VIEW-11).
    CHECK(!r.Hover("Confirm bake##confirmGameBake3"));
    CHECK(r.Button("Switch to Edit##editGameBake") && r.st.edit && r.st.gameBake && r.st.gameBake->pts.size()==3);
    r.Button(0,true); r.Button(0,false); r.Frame();
    CHECK(!r.Count(MapEvent::ConfirmGameBake) && r.st.gameBake);
    r.Frame(40);
    CHECK(!r.Hover("Switch to Edit##editGameBake"));
    CHECK(r.Button("Confirm bake##confirmGameBake3") && r.Count(MapEvent::ConfirmGameBake)==1);
    CHECK(r.Button("Cancel##cancelGameBake") && !r.st.gameBake && !r.Count(MapEvent::SwitchSource));
    r.in.syncPlayer=2; r.Frame(2);
    CHECK(r.Button("###pads"));
    std::string text;
    r.Frame(2,&text);
    CHECK(text.find(ToolAccess::kGuestStakeRequests ? "Guest bake unavailable" : "Only the host")!=text.npos);
    CHECK(PressIn(r,Popup(),"Bake roadway to game pad") && GImGui->HoveredIdIsDisabled);
    CHECK(!r.Count(MapEvent::BakeBank));
    ImGui::ClosePopupToLevel(0, true);
    r.Frame(2);
    CHECK(r.Button("###mfile"));
    CHECK(PressIn(r,Popup(),"Open snapshot"));
    CHECK(r.Count(MapEvent::DesignSync)==1 && r.log.back().name=="open");
    if (!ToolAccess::kGuestStakeRequests) return;
    r.in.guestBake=true; r.Clear();
    {
        auto in=r.in;
        in.independent=true;
        in.canSwitchSource=true;
        in.settings.roadCurves=true;
        in.guestBakeUnresolved=true;
        CHECK(BakePreviewBlock(r.st,in,in.design->f[0]) && GuestBakeBlock(in));
        in.guestBakeUnresolved=false;
        in.guestEditing=true;
        CHECK(GuestBakeBlock(in));
        in.guestEditing=false;
        CHECK(!GuestBakeBlock(in));
    }
    ImGui::ClosePopupToLevel(0, true);
    r.Frame(25);
    CHECK(r.Button("###pads"));
    CHECK(PressIn(r,Popup(),"Bake roadway to game pad") && r.Count(MapEvent::BakeBank)==1);
    CHECK(r.log.back().nativeBake && !r.log.back().roadSection && !r.log.back().autoDivide);
    preview.guestBake=true; preview.guestColour=4;
    r.st.PreviewBake(preview);
    r.Frame(40);
    CHECK(!r.st.edit && !r.Hover("Switch to Edit##editGameBake"));
    CHECK(r.Button("Confirm bake##confirmGameBake4") && r.Count(MapEvent::ConfirmGameBake)==1);
    CHECK(r.log.back().area==4);
    CHECK(r.Button("Cancel##cancelGameBake") && !r.st.gameBake);

}

// Red vertices above the map canvas, where the bake messages are drawn.
static int PanelRed(Rig& r) {
    int n=0;
    for (auto& v : ImGui::FindWindowByName("##survey_design_map")->DrawList->VtxBuffer)
        n += v.col==paper::kRed && v.pos.y<r.st.canvasMin.y;
    return n;
}

static void TestBakeRefusalNotice() {
    struct Case { const char* name; const char* why; const char* hint; };
    const Case captured[] = {
        {"R02", "The bank changes too fast between road points #6 and #7 for stakes 1.64 ft apart. Lower Bank at point #7.",
         " Try Bake > Bake roadway section from #1 to #5 (34 stakes)."},
        {"R04", "Right edge samples #1 and #2 are 1.312 ft apart. Game stakes need at least 1.64 ft. Nearest road point #1.",
         " Try Bake > Bake roadway section from #2 to #3 (4 stakes)."},
        {"R03", "Right edge samples #22 and #23 are 1.287 ft apart. Game stakes need at least 1.64 ft. Nearest road point #6.",
         " Try Bake > Bake roadway section from #1 to #4 (6 stakes)."},
        {"R01", "This fit needs 262 stakes. One colour holds 256.",
         " Try Bake > Bake roadway section from #1 to #64 (130 stakes)."},
    };
    for (const ImVec2 display : {ImVec2(2560,1440),ImVec2(800,600),ImVec2(480,360)}) {
        Rig r;
        ImGui::GetIO().DisplaySize = display;
        r.st.full = true;
        for (const auto& c : captured) {
            const std::string detail = std::string("Bake ") + c.name + ": " + c.why + c.hint;
            const std::string notice = mapview::BakeNotice(c.name,detail,c.hint,160);
            CHECK(notice.size() < 160 && notice.find(c.hint) != std::string::npos);
            CHECK(detail.size() < 160 ? notice == detail : notice.ends_with("See map banner."));
            const std::string hostNotice = mapview::BakeNotice(c.name,detail,c.hint,96);
            CHECK(hostNotice.size() < 96 && hostNotice.ends_with("See map banner."));
            CHECK(hostNotice.find(c.hint) != std::string::npos);
            r.st.bakeError = std::string(c.name) + "  " + c.why + c.hint;
            r.in.notice = notice.c_str();
            r.Frame(2);
            const auto rect = r.st.noticeRect;
            CHECK(r.st.noticeDrawn && rect.x >= r.st.canvasMin.x && rect.z <= r.st.canvasMax.x);
            CHECK(rect.y >= r.st.canvasMin.y && rect.w <= r.st.canvasMax.y);
            ImGui::NewFrame();
            {
                paper::Font font(paper::fBold,paper::kSmall);
                for (float width : {80.f, 160.f, 400.f, 652.f}) {
                    std::string wrapped = mapview::NoticeText(detail.c_str(),width);
                    CHECK(wrapped.find('\n') != std::string::npos || ImGui::CalcTextSize(detail.c_str()).x <= width);
                    std::replace(wrapped.begin(),wrapped.end(),'\n',' ');
                    CHECK(wrapped == detail);
                }
            }
            ImGui::EndFrame();
        }
        r.in.notice = "Export completed.";
        r.Frame(2);
        const float oneLineHeight = r.st.noticeRect.w - r.st.noticeRect.y;
        const std::string exportName(150,'W');
        r.in.notice = exportName.c_str();
        r.Frame(2);
        CHECK(r.st.noticeRect.w - r.st.noticeRect.y > oneLineHeight);
    }
    CHECK(mapview::BakeNotice(std::string(200,'X'),std::string(200,'X'),{},160) ==
          "Bake refused. See the map banner.");
}


#include "../src/guest_bake.h"
static void TestGuestBakeObservedCopies() {
    using namespace guest_bake;
    using R = Result;
    Progress empty;
    empty.Submitted(1);
    CHECK(empty.Observe({},true,2,100)==R::Conflict);

    const Point first{1,2,3}, second{4,5,6};
    const Stake stakes[]{{18,first,3,0},{19,second,6,0}};
    const auto one = std::span(stakes).first(1);
    for (bool initialPad : {false,true}) {
        Progress run{{first,second},{},initialPad};
        CHECK(run.Observe({},initialPad,1,10)==R::Ready);
        run.Submitted(2);
        CHECK(run.Observe({},initialPad,3,10)==R::Waiting);
        CHECK(run.Observe(stakes,initialPad,4,10)==R::Conflict);
        CHECK(run.Observe(one,initialPad,5,10)==R::Waiting);
        CHECK(run.Observe(one,initialPad,6,10)==R::Ready);
        run.Submitted(7);
        const Stake duplicate[]{stakes[0],{18,second,6,0}};
        CHECK(run.Observe(duplicate,initialPad,8,10)==R::Conflict);
        const Stake changed[]{{17,first,3,0},stakes[1]};
        CHECK(run.Observe(changed,initialPad,8,10)==R::Conflict);
        CHECK(run.Observe(one,initialPad,16,10)==R::Waiting);
        CHECK(run.Observe(one,initialPad,17,10)==R::Unknown);    // no copy by the deadline
        CHECK(run.Observe(stakes,initialPad,30,10)==R::Waiting);  // a frame after a freeze: the copy is here
        CHECK(run.Observe(stakes,initialPad,31,10)==(initialPad ? R::Observed : R::Ready));
        if (!initialPad) {
            run.Submitted(10);
            CHECK(run.Observe(stakes,false,11,10)==R::Waiting);
            CHECK(run.Observe(stakes,false,20,10)==R::Unknown);
            CHECK(run.Observe(stakes,true,30,10)==R::Observed);
        }
    }
}

static void TestDirectBake() {
    Rig r; r.st.edit = true;
    independent::Project project;
    project.Create(68,false).pts = {{0,0,10,1,1},{30,0,10,2,2}};
    project.Create(72,true).pts = {{30,10,5,1,3},{40,10,6,2,4},{40,16,7,3,5},{30,16,6,4,6}};
    project.nextId = 7;
    auto& road=project.features[0];
    auto block=[&]() { return mapview::RoadBakeBlock(road,&project,true); };
    CHECK(!block() && mapview::RoadBakeBlock(road,&project,false));
    road.closed=true;
    CHECK(block() && std::string(block()).find("Open loop")!=std::string::npos);
    road.closed=false;
    project.forks.push_back({1,7});
    CHECK(block() && std::string(block()).find("fork")!=std::string::npos);
    project.forks[0]={7,2};
    CHECK(block());
    project.forks.clear();
    project.pads.push_back({1,2});
    CHECK(block() && std::string(block()).find("pad transition")!=std::string::npos);
    CHECK(!mapview::RoadBakeBlock(project.features[1],&project,true));
    project.pads.clear();
    CHECK(!block());
    r.in.independent = r.in.canSwitchSource = r.in.fromSticks = true;
    r.in.project = &project;
    r.d = independent::Design(project);
    r.in.selected=0;
    r.d.f[0].closed=true;
    r.Frame(2); r.Clear();
    CHECK(r.Button("###pads"));
    std::string blocked;
    r.Frame(2,&blocked);
    CHECK(blocked.find("Open loop")!=std::string::npos);
    PressIn(r,Popup(),"Bake roadway to game pad");
    CHECK(!r.Count(MapEvent::PreviewGameBake));
    r.Click(0,r.Mid());
    r.d.f[0].closed=false;
    // Until player identity is known, the design strip action stays local. Game bake previews are unavailable.
    r.in.canSwitchSource = false;
    r.Frame(2); r.Clear();
    CHECK(r.Button("###pads"));
    for (const auto* action : {"bake roadway", "bake selected"}) {
        commands::Begin(action); r.Frame();
        CHECK(!commands::pending.empty());
        commands::Begin(); r.Frame();
    }
    CHECK(!r.Count(MapEvent::PreviewGameBake) && !r.Count(MapEvent::PreviewSelectedBake));
    CHECK(PressIn(r,Popup(),"Create S&D surface strip") && r.Count(MapEvent::BakeBank)==1);

    r.in.canSwitchSource = true;
    r.st.bakeError="Edge samples too close";
    r.st.bakeFault={{7,12,0},{7.2,12,0}};
    r.Frame(2);
    CHECK(r.Button("Show on map##bakeFault"));
    CHECK(Near(r.st.cx,7.1) && Near(r.st.cz,12) && !r.st.follow);
    CHECK(r.Button("Dismiss##bakeError") && r.st.bakeError.empty() && r.st.bakeFault.empty());
    for (size_t pick : {0,2}) {
        r.in.selected = pick;
        r.Frame(2);
        r.Clear();
        CHECK(r.Button("###pads"));
        CHECK(PressIn(r,Popup(),"Copy selected points to game stakes"));
        CHECK(r.Count(MapEvent::PreviewSelectedBake)==1 && r.log.back().elementId==(pick ? 2u : 1u));
        CHECK(!r.Count(MapEvent::ConfirmGameBake));
    }
    r.in.selected=0;
    r.st.multi={{68,1},{68,2}};
    r.Frame(2); r.Clear();
    CHECK(r.Button("###pads"));
    CHECK(PressIn(r,Popup(),"Bake roadway section"));
    CHECK(r.Count(MapEvent::PreviewGameBake)==1 && r.log.back().roadSection && r.log.back().refs.size()==2);
    r.st.PreviewBake(MapEvent{MapEvent::PlantMany});
    r.st.gameBake->elementId = 1;
    r.st.gameBake->pts = {{0,0,10},{30,0,10},{20,12,10},{15,18,10}};
    r.st.gameBake->coverage={{0,1,2},{0,2,3}};
    r.st.gameBake->extraCoverage={false,true};
    r.in.padDestination = 3;
    r.Frame(2);
    bool teal=false,orange=false;
    for (auto& v : ImGui::FindWindowByName("##survey_design_map")->DrawList->VtxBuffer) {
        teal |= v.col==IM_COL32(16,150,129,68);
        orange |= v.col==IM_COL32(247,115,23,115);
    }
    CHECK(teal && orange);
    r.st.gameBake->endExtension=.52;
    r.st.gameBake->canAdjustEnds=true;
    r.st.gameBake->extendedRows={0,1};
    r.st.gameBake->roadSection=true;
    r.st.gameBake->refs={{68,1},{68,2}};
    r.Frame(2); r.Clear();
    CHECK(r.Button("Longer overlap"));
    CHECK(r.Count(MapEvent::PreviewGameBake)==1 && r.log.back().longerEnds &&
          r.log.back().roadSection && r.log.back().refs.size()==2 && r.log.back().elementId==1);
    CHECK(!r.Count(MapEvent::ConfirmGameBake));
    r.st.gameBake->longerEnds=true;
    r.Frame(2);
    CHECK(r.Button("Shorter overlap") && !r.log.back().longerEnds);
    r.Frame(45);
    CHECK(r.Button("Confirm bake##confirmGameBake3"));
    CHECK(r.Count(MapEvent::ConfirmGameBake)==1 && r.Count(MapEvent::SwitchSource)==0);
    CHECK(r.Button("Cancel##cancelGameBake") && !r.st.gameBake && r.Count(MapEvent::SwitchSource)==0);
    r.in.independent = false;
    r.in.project = nullptr;
    r.d = {};
    r.st.gameBake.emplace(MapEvent::PlantMany);
    r.st.gameBake->elementId = 2;
    r.st.gameBake->name = "P02";
    r.st.gameBake->pts.resize(4);
    r.in.padDestination = -1;
    r.Frame(2); r.Clear();
    CHECK(!r.Hover("Confirm bake##confirmGameBake7") && r.log.empty());
    r.in.padDestination = 7;
    r.st.gameBake->warning = "The game may grade across the notch in this pad.";
    std::string shown;
    r.Frame(2, &shown);
    CHECK(shown.find("grade across the notch") != std::string::npos);
    // Advice is not a refusal: ink, never the red used for errors (BAKE-COVERAGE-11).
    const int advised=PanelRed(r);
    auto advice=std::exchange(r.st.gameBake->warning,{});
    r.Frame(2);
    const int plain=PanelRed(r);
    CHECK(advised==plain);
    r.st.bakeError="Edge samples too close"; r.Frame(2);
    CHECK(PanelRed(r)>plain);
    r.st.ClearBakeFault(); r.st.gameBake->warning=std::move(advice); r.Frame(2);
    CHECK(r.log.empty());
    CHECK(r.Button("Confirm bake##confirmGameBake7"));
    CHECK(r.Count(MapEvent::ConfirmGameBake)==1 && r.log.back().area==7 && r.log.back().elementId==2);
    r.Clear();
    CHECK(r.Button("Cancel##cancelGameBake") && !r.st.gameBake && r.Count(MapEvent::SwitchSource)==1);
    r.st.gameBake.emplace(MapEvent::PlantMany);
    r.st.Reset();
    CHECK(!r.st.gameBake);
}

static void TestReversePickLevel() {
    for (bool independent : {false, true}) {
        Rig r; r.Left(); r.in.independent = independent; r.st.edit = true; r.Frame(2);
        r.Click(0, r.Px(40, 0));
        r.Ctrl(true); r.Click(0, r.Px(0, 0)); r.Ctrl(false); r.Frame(2);
        CHECK(r.st.multi.size() == 2 && r.st.multi[0] == (StickRef{0, 3}));
        r.Clear();
        CHECK(PressIn(r, Named("selpanel"), "Level to first##lv"));
        CHECK(r.Count(MapEvent::Level) == 1 && Near(r.log.back().y, 12));
        r.Clear();
        CHECK(PressIn(r, Named("selpanel"), "-1##hd1"));
        const ImVec2 down = ImGui::GetIO().MousePos;
        r.Clear();
        r.Click(0, {down.x + 12, down.y + 36});
        ImGui::GetIO().AddInputCharactersUTF8("14.36"); r.Frame(2);
        r.Press(ImGuiKey_Enter); r.Frame(2);
        CHECK(r.Count(MapEvent::Level) == 1 && Near(r.log.back().y,14.36) && r.log.back().refs.size() == 2);
        // Signed group offset has its own field below absolute height. Snap once on native stakes.
        r.Clear();
        r.Click(0, {down.x + 12, down.y + 62});
        ImGui::GetIO().AddInputCharactersUTF8("-2.35"); r.Frame(2);
        r.Press(ImGuiKey_Enter); r.Frame(2);
        CHECK(r.Count(MapEvent::Heights) == 1 && Near(r.log.back().y,independent ? -2.35 : -2.36) && r.log.back().refs.size() == 2);
        CHECK(!r.st.relativeInput[0] && !r.Count(MapEvent::Level));
        readout::standard = true;
        r.Clear(); r.Frame(2);
        r.Click(0, {down.x + 12, down.y + 62});
        ImGui::GetIO().AddInputCharactersUTF8("+1"); r.Frame(2);
        r.Press(ImGuiKey_Enter); r.Frame(2);
        CHECK(r.Count(MapEvent::Heights)==1 && Near(r.log.back().y,independent ? .3048 : .30));
        readout::standard = false;
    }
}

static void TestLocalizedSelectionPanel() {
    using namespace l10n;
    Rig r;
    r.Left();
    r.in.independent = true;
    r.d.f[0].elementId = 3;
    r.d.f[0].name = "Player {0} 50%";
    r.st.multi = {{0,2},{0,1}};
    auto capture = [&] {
        std::string text;
        r.Frame(2);
        r.Frame(1, &text);
        return text;
    };
    language = settings_spec::LanguageIndex("zh-CN");
    auto text = capture();
    CHECK(text.find("2 points (R03)") != text.npos && text.find("Selected points") != text.npos);
    auto* panel = Named("selpanel");
    CHECK(panel && PressIn(r, panel, "Selected points"));
    const char* font = "C:/Windows/Fonts/msyh.ttc";
    if (panel && GetFileAttributesA(font) != INVALID_FILE_ATTRIBUTES) {
        CHECK(ImGui::GetIO().Fonts->AddFontFromFileTTF(font, 16));
        Sentence zh{language};
        text = capture();
        CHECK(text.find(zh(HistorySelectedPoints, {"2", "R03"})) != text.npos);
        CHECK(text.find(zh(UiActionsSelectedPoints)) != text.npos);
        CHECK(text.find("R03.2") == text.npos); // the same collapsed header across languages
        CHECK(PressIn(r, panel, "Selected points"));
        text = capture();
        CHECK(text.find("R03.2") != text.npos && text.find("R03.1") != text.npos);
        CHECK(r.HoverIn(panel, "##sphdr"));
        r.Frame(45);
        text = capture();
        CHECK(text.find(zh(PropEditPrompt)) != text.npos);
        CHECK(text.find(zh(PropDockTip).substr(0, 12)) != text.npos);
        r.st.multi = {{0,2}};
        r.in.selected = 1;
        CHECK(capture().find("Player {0} 50%") != text.npos);
    }
    language = 0;
}

static void TestSelectionPanel() {
    Rig r; r.st.edit = true; r.Left();
    r.in.selected = 1; r.Frame(2);
    CHECK(r.st.panelRect.z > r.st.panelRect.x);          // a stick is selected: the panel is there
    ImGuiWindow* pw = Named("selpanel");
    CHECK(pw != nullptr);
    CHECK(PressIn(r, pw, "+1##hu1"));
    CHECK(r.Count(MapEvent::Heights) == 1 && Near(r.log[0].y, 1) && Same(r.log[0].refs, {StickRef{0, 2}}));
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "-0.1##hd"));
    CHECK(r.Count(MapEvent::Heights) == 1 && Near(r.log[0].y, -0.1));
    r.Clear();
    CHECK(PressBottom(r, "Level##btlv"));
    CHECK(r.Count(MapEvent::Level) == 1 && Near(r.log[0].y, 11) && r.log[0].refs.size() == 3);
    r.Clear();
    CHECK(PressBottom(r, "To ground##bttg"));   // snap to ground: the ground under the stick, read by the map
    CHECK(r.Count(MapEvent::ToGround) == 1 && Same(r.log[0].refs, {StickRef{0, 2}}) && r.log[0].ys.size() == 1 && GroundOk(r, r.log[0]));
    r.Clear();
    // #55: To road / Road centre are offered when the main thread finds a road, greyed out (no event) when not
    r.in.roadSnap = [](size_t, size_t, bool centre) { return mapview::MapInput::RoadSnap{!centre, centre ? "Unavailable: no road" : "R01 surface"}; };
    r.Frame(2);
    CHECK(PressBottom(r, "To road##btrs") && r.Count(MapEvent::SnapToRoad) == 1);
    r.Clear();
    PressBottom(r, "Road centre##btrc");
    CHECK(r.Count(MapEvent::SnapToCentre) == 0);
    r.in.roadSnap = nullptr; r.Frame(2); r.Clear();
    r.Click(1, r.Px(20, 0)); r.Frame();
    CHECK(PressIn(r, Popup(), "Delete stick##cx7"));  // one stick: no second press
    CHECK(r.Count(MapEvent::DeleteMany) == 1 && Same(r.log.back().refs, {StickRef{0, 2}}));
    // a bend: radius and bank
    r.Clear();
    r.in.bend = [](size_t f, size_t p, mapview::MapInput::Bend* b) { if (f != 0 || p != 1) return false; b->bend = true; b->R = 12; b->bank = 2.5; b->breaks = 2; b->length[0] = 3; b->length[1] = 2; b->radiusSet = true; return true; };
    r.Frame(2);
    CHECK(PressIn(r, Named("selpanel"), "Bigger##ru"));
    CHECK(r.Count(MapEvent::Radius) == 1 && Near(r.log[0].x, 1));
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "Transitions##propTab3"));   // Banking is open there
    CHECK(PressIn(r, Named("selpanel"), "-0.5##bd"));
    CHECK(r.Count(MapEvent::Bank) == 1 && Near(r.log[0].x, -1));
    r.Clear();
    // The bank field sits directly above the decrement button.
    const ImVec2 down = ImGui::GetIO().MousePos;
    r.Click(0, {down.x + 12, down.y - 10});
    ImGui::GetIO().AddInputCharactersUTF8("12.75"); r.Frame(2);
    r.Press(ImGuiKey_Enter); r.Frame(2);
    CHECK(r.Count(MapEvent::SetBank) == 1 && r.log[0].value == "12.75" &&
          Same(r.log[0].refs, {{0, 2}}));
    r.Clear();
    readout::bankPercent=true; r.Frame(2);
    r.Click(0,{down.x+12,down.y-10});
    ImGui::GetIO().AddInputCharactersUTF8("6"); r.Frame(2);
    r.Press(ImGuiKey_Enter); r.Frame(2);
    CHECK(r.Count(MapEvent::SetBank)==1 && r.log[0].slopePercent && r.log[0].value=="6");
    readout::bankPercent=false; r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "Grade transition"));
    CHECK(PressIn(r, Named("selpanel"), "+0.5##gu"));
    CHECK(r.Count(MapEvent::SetGrade) == 1 && r.log[0].value == "3.5" && Same(r.log[0].refs, {{0, 2}}));
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "Auto##ga"));
    CHECK(r.Count(MapEvent::AutoGrade) == 1 && Same(r.log[0].refs, {{0, 2}}));
    r.st.propTab = mapview::PropTab::Point;
    // Pressing Enter on the rounded radius above Smaller keeps the original metres.
    readout::standard = true;
    r.in.bend = [](size_t, size_t, mapview::MapInput::Bend* b) {
        b->bend = true; b->R = 19; b->requestedR = 19; return true;
    };
    r.Frame(2);
    CHECK(PressIn(r, Named("selpanel"), "Smaller##rd"));
    const ImVec2 smaller = ImGui::GetIO().MousePos;
    r.Clear();
    r.Click(0, {smaller.x + 12, smaller.y - 10});
    CHECK(!strcmp(GImGui->InputTextState.GetText(), "62.34"));
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::Radius) == 1 && r.log.back().value == "19");
    readout::standard = false;
    // The radius buttons say what a press changes: round numbers in the stick design, a metre for S&D points
    CHECK(mapview::RadiusChange(12, 0, 1, false) == "+3 m" && mapview::RadiusChange(12, 0, -1, false) == "-2 m");
    CHECK(mapview::RadiusChange(100, 0, 1, false) == "+50 m" && mapview::RadiusChange(13.37, 0, 1, false) == "+1.63 m");
    CHECK(mapview::RadiusChange(12, 0, 1, true) == "+1 m" && mapview::RadiusChange(3.4, 0, -1, true) == "-0.4 m");
    CHECK(mapview::RadiusChange(12, 13.5, 1, false) == "+1.5 m");         // cut short by the legs' limit
    CHECK(mapview::RadiusChange(200, 0, 1, false).empty() && mapview::RadiusChange(3, 0, -1, true).empty());
    readout::standard = true;
    CHECK(mapview::RadiusChange(12, 0, 1, true) == "+3.28 ft");
    // The panel draws those amounts in English too, where a caption normally gives way to the button's own name
    r.in.bend = [](size_t, size_t, mapview::MapInput::Bend* b) {
        b->bend = true; b->R = 20; b->requestedR = 20; b->capR = 54.53; b->radiusSet = true; return true;
    };
    r.Frame(2);
    CHECK(l10n::language == 0 && DrewCaps(Named("selpanel"), "AUTO RADIUS"));
    CHECK(DrewCaps(Named("selpanel"), "-16.4 ft") && DrewCaps(Named("selpanel"), "+16.4 ft"));
    CHECK(!DrewCaps(Named("selpanel"), "SMALLER") && !DrewCaps(Named("selpanel"), "BIGGER"));
    readout::standard = false;
    // #54: a saved request past the legs' limit shows the drawn radius, and Bigger stops there
    r.in.bend = [](size_t, size_t, mapview::MapInput::Bend* b) {
        b->bend = true; b->R = 6.37; b->requestedR = 7; b->capR = 6.37; b->radiusSet = true; return true;
    };
    r.Frame(2); r.Clear();
    PressIn(r, Named("selpanel"), "Bigger##ru");
    CHECK(r.Count(MapEvent::Radius) == 0);
    CHECK(PressIn(r, Named("selpanel"), "Smaller##rd") && r.Count(MapEvent::Radius) == 1 && Near(r.log.back().x, -1));
    const ImVec2 smallerAtCap = ImGui::GetIO().MousePos;
    r.Clear();
    r.Click(0, {smallerAtCap.x + 12, smallerAtCap.y - 30});   // above the limit line
    CHECK(!strcmp(GImGui->InputTextState.GetText(), "6.37"));
    r.Press(ImGuiKey_Escape); r.Frame(2);
    // nothing selected: no panel
    r.in.selected = size_t(-1); r.Frame(2);
    CHECK(!(r.st.panelRect.z > r.st.panelRect.x));
    // several: batch buttons, one event each; delete asks twice and the arm expires
    r.st.multi = {StickRef{0, 1}, StickRef{0, 2}, StickRef{1, 1}}; r.in.selected = 0; r.Clear(); r.Frame(2);
    CHECK(PressIn(r, Named("selpanel"), "+1##hu1"));
    CHECK(r.Count(MapEvent::Heights) == 1 && r.log[0].refs.size() == 3);
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "N##nn"));
    CHECK(r.Count(MapEvent::MoveMany) == 1 && Near(r.log[0].x, 0) && Near(r.log[0].z, -0.5) && r.log[0].refs.size() == 3);
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "Level to first##lv"));
    CHECK(r.Count(MapEvent::Level) == 1 && Near(r.log[0].y, 10));
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "To ground##tg"));   // each stick its own ground height, one event
    CHECK(r.Count(MapEvent::ToGround) == 1 && r.log[0].refs.size() == 3 && r.log[0].ys.size() == 3 && GroundOk(r, r.log[0]));
    {                                                    // a stick off the ground (no read) is left out; none on it: no event
        MapEvent e; auto keep = r.in.ground;
        r.in.ground = [](float, float, float*) { return false; };
        CHECK(!mapview::GroundEvent(r.in, r.st.multi, &e));
        r.in.ground = nullptr;
        CHECK(!mapview::GroundEvent(r.in, r.st.multi, &e));
        r.in.ground = keep;
    }
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "Delete 3##dl") && r.Count(MapEvent::DeleteMany) == 0);
    CHECK(r.st.delArm == 3);
    r.st.delUntil = ImGui::GetTime() + 100;              // (the search for a button takes the test's clock past 3 s)
    CHECK(PressIn(r, Named("selpanel"), "Sure? delete 3##dl") && r.Count(MapEvent::DeleteMany) == 1 && r.log[0].refs.size() == 3);
    r.Clear();
    CHECK(PressIn(r, Named("selpanel"), "Delete 3##dl"));                  // armed again ...
    r.st.delUntil = ImGui::GetTime() - 1; r.Frame(2);                      // ... and it runs out
    CHECK(r.st.delArm == 0);
    CHECK(PressIn(r, Named("selpanel"), "Delete 3##dl") && r.Count(MapEvent::DeleteMany) == 0 && r.st.delArm == 3);   // still needs two
}
// R2 #5: right-click on a locked colour's stick opens a menu with Unlock only; it selects nothing and edits nothing
static void TestLockedStickMenu() {
    Rig r; r.st.edit = true; r.Left(); r.in.locked = 1u; r.in.selected = size_t(-1); r.Frame(); r.Clear();
    r.Click(1, r.Px(40, 0));                              // red 3, Red locked
    CHECK(Popup() && r.Count(MapEvent::Select) == 0);
    CHECK(!PressIn(r, Popup(), "Raise 0.1 m##cx3") && r.Count(MapEvent::Heights) == 0);
    if (!Popup()) r.Click(1, r.Px(40, 0));
    CHECK(PressIn(r, Popup(), "Unlock Red##cxL"));
    size_t n = 0; for (auto& e : r.log) if (e.kind == MapEvent::LockColour && e.area == 0) n++;
    CHECK(n == 1);
}

static void TestPanelLocked() {
    // a locked colour's sticks: no edit buttons act (disabled)
    Rig l; l.st.edit = true; l.Left(); l.in.locked = 1u; l.in.selected = 0; l.Frame(2); l.Clear();
    PressIn(l, Named("selpanel"), "+1##hu1");
    CHECK(l.Count(MapEvent::Heights) == 0);
}

static void TestLegendZoom() {
    Rig r; r.Left();
    CHECK(r.st.legend[1].z > r.st.legend[1].x);          // blue's row is in the legend
    const ImVec4 L = r.st.legend[1];
    const ImVec2 at(L.z - 12, (L.y + L.w) * 0.5f);
    r.Click(0, at);                                      // one click: the active colour, as before
    CHECK(r.st.addColour == 1);
    const double ppm = r.st.ppm, cz = r.st.cz;
    r.Click(0, at); r.Click(0, at);                      // a double-click: zoom to blue (z = 20), blue stays active
    r.Frame(2);
    CHECK(r.st.addColour == 1 && r.st.cz > cz + 4 && r.st.ppm != ppm && !r.st.follow);
}

// ---- Wave 5 task 3: the legend shows locked colours (a padlock and LOCKED), an empty locked colour too
static void TestLegendLocks() {
    Rig r; r.st.edit = true; r.Left();
    CHECK(r.st.legendLocked == 0 && r.st.legend[5].z <= r.st.legend[5].x);   // nothing locked; Purple (empty) not listed
    mapview::Group g; g.sticks = 3; g.roads = 1;
    CHECK(mapview::LegendLabel(1, g, false, true, nullptr) == "Blue road  3  LOCKED");
    CHECK(mapview::LegendLabel(1, g, true, true, "Ann") == "Blue road  3  (world off)  LOCKED  edit: Ann");
    CHECK(mapview::LegendLabel(1, g, false, false, nullptr) == "Blue road  3");
    CHECK(!mapview::LegendShows(mapview::Group{}, false) && mapview::LegendShows(mapview::Group{}, true));
    r.in.locked = (1u << 1) | (1u << 5); r.Frame(2);       // Blue (in use) and Purple (empty) locked
    CHECK(r.st.legendLocked == ((1u << 1) | (1u << 5)));
    CHECK(r.st.legend[1].z > r.st.legend[1].x && r.st.legend[5].z > r.st.legend[5].x);
    CHECK(r.st.legend[0].z > r.st.legend[0].x);            // Red still listed, not locked
    const ImVec4 L = r.st.legend[5];                       // right-click Purple's name: its menu, Unlock asked for
    r.Clear(); r.Click(1, ImVec2(L.z - 12, (L.y + L.w) * 0.5f));
    CHECK(Popup() && r.st.colMenu == 5 && r.Count(MapEvent::LockColour) == 0);   // (Wave 7 D: a menu, no direct toggle)
    CHECK(PressIn(r, Popup(), "Unlock Purple##dmL"));
    size_t n = 0; for (auto& e : r.log) if (e.kind == MapEvent::LockColour && e.area == 5) n++;
    CHECK(n == 1);
    r.in.locked = 0; r.Frame(2);                           // unlocked: Purple leaves the legend again
    CHECK(r.st.legendLocked == 0 && r.st.legend[5].z <= r.st.legend[5].x);
}

static void StartPen(Rig& r, const char* button);
// ---- Wave 7 D: the design manager (the legend is the list; right-click a row's name for the colour menu)
static bool OpenColourMenu(Rig& r, int area) {
    const ImVec4 L = r.st.legend[area];
    if (!(L.z > L.x)) return false;
    r.Click(1, ImVec2(L.z - 12, (L.y + L.w) * 0.5f));
    return Popup() && r.st.colMenu == area;
}
static size_t CountKind(Rig& r, MapEvent::Kind k, int area) { size_t n = 0; for (auto& e : r.log) if (e.kind == k && e.area == area) n++; return n; }
// B034.9: shortcuts into the same copy. They never copy more than the player reviewed.
static void TestStakeCopyShortcuts() {
    {
        // Bake > Convert to S&D opens the existing panel with every colour chosen. It copies nothing itself.
        Rig r; r.st.edit = true; r.Left(); r.in.canConvert = true;
        r.st.focus = false; r.Frame(2); r.Clear();
        CHECK(r.Button("###pads"));
        CHECK(PressIn(r, Popup(), "Convert to S&D...##convertStakes"));
        r.Frame(2);
        CHECK(r.st.importOpen && !Popup() && r.st.copyColours == 0xFF);
        CHECK(r.Count(MapEvent::ImportScan) == 1 && r.Count(MapEvent::CopyStakesToProject) == 0);
        CHECK(r.Button("Copy to S&D##copyStakes") && r.st.copyConfirmUntil > 0);
        // A stake planted between the two clicks needs a new review.
        r.d.f[1].pts.push_back({60, 20, 9, 3, 3}); r.Frame();
        CHECK(!r.st.copyConfirmUntil);
        r.Button(0, true); r.Button(0, false); r.Frame();
        CHECK(r.Count(MapEvent::CopyStakesToProject) == 0 && r.st.copyConfirmUntil > 0);
        r.Button(0, true); r.Button(0, false); r.Frame();
        CHECK(r.Count(MapEvent::CopyStakesToProject) == 1);
        CHECK(r.log.back().area == -1 && Same(r.log.back().refs, {{0, 0}, {1, 0}}));
    }
    {
        // A legend colour's menu chooses that colour only. Closing the panel restores the usual choice.
        Rig r; r.st.edit = true; r.Left(); r.in.canConvert = true; r.Frame(2);
        CHECK(OpenColourMenu(r, 1) && PressIn(r, Popup(), "Copy to S&D...##dmCS"));
        r.Frame(2);
        CHECK(r.st.importOpen && r.st.copyColours == 1u << 1 && r.Count(MapEvent::CopyStakesToProject) == 0);
        CHECK(r.Button("Copy to S&D##copyStakes"));
        r.Button(0, true); r.Button(0, false); r.Frame();
        CHECK(r.Count(MapEvent::CopyStakesToProject) == 1 && Same(r.log.back().refs, {{1, 0}}));
        r.st.importOpen = false; r.Frame();
        CHECK(r.st.copyColours == 0xFF && !r.st.copyPrefilled);
        // Not offered for S&D points. Disabled until the game stakes are live.
        r.in.canConvert = false; r.Frame(2);
        CHECK(OpenColourMenu(r, 1) && PressIn(r, Popup(), "Copy to S&D...##dmCS"));
        CHECK(!r.st.importOpen);
    }
    {
        // Only the selected stakes, across colours, after a confirmation that shows the counts.
        Rig r; r.st.edit = true; r.in.canConvert = true; r.in.selected = 0;
        r.st.multi = {{0, 1}, {0, 3}, {1, 2}}; r.Frame(2); r.Clear();
        const char* ask = "Copy selected stakes to S&D##copySelected";
        CHECK(r.Button("###pads") && PressIn(r, Popup(), ask));
        CHECK(r.st.copySelection.size() == 3 && r.Count(MapEvent::CopyStakesToProject) == 0);
        std::string text; r.Frame(1, &text);
        CHECK(text.find("Selected stakes: 3. Game colours: 2.") != std::string::npos);
        // The selection grows, then shrinks. Neither keeps the old confirmation.
        r.st.multi.push_back({0, 2}); r.Frame();
        CHECK(r.st.copySelection.empty() && !r.st.copySelectionUntil);
        CHECK(PressIn(r, Popup(), ask) && r.st.copySelection.size() == 4);
        r.d.f[1].pts.pop_back(); r.Frame();
        CHECK(r.st.copySelection.empty() && r.Count(MapEvent::CopyStakesToProject) == 0);
        // A move or height change can keep the same IDs.
        CHECK(PressIn(r, Popup(), ask) && r.st.copySelection.size() == 3);
        ++r.in.surfaceSig; r.Frame();
        CHECK(r.st.copySelection.empty());
        // The confirmation runs out.
        CHECK(PressIn(r, Popup(), ask) && r.st.copySelection.size() == 3);
        r.st.copySelectionUntil = ImGui::GetTime(); r.Frame();
        CHECK(r.st.copySelection.empty());
        // Closing the menu forgets it too.
        CHECK(PressIn(r, Popup(), ask) && r.st.copySelectionUntil > 0);
        ImGui::ClosePopupToLevel(0, true); r.Frame(30);
        CHECK(r.Button("###pads") && !r.st.copySelectionUntil);
        CHECK(PressIn(r, Popup(), ask) && r.st.copySelectionUntil > 0);
        r.Button(0, true); r.Button(0, false); r.Frame();      // the same button, now Confirm copy
        CHECK(r.Count(MapEvent::CopyStakesToProject) == 1);
        for (const auto& e : r.log) if (e.kind == MapEvent::CopyStakesToProject)
            CHECK(e.area == -2 && Same(e.refs, {{0, 1}, {0, 3}, {0, 2}}));
        CHECK(r.st.copySelection.empty() && !r.st.importOpen);
    }
    {
        // View mode and an unavailable source copy nothing.
        Rig r; r.in.canConvert = true; r.st.edit = false; r.Frame(2);
        CHECK(r.Button("###pads") && PressIn(r, Popup(), "Copy selected stakes to S&D##copySelected"));
        CHECK(r.st.copySelection.empty());
        r.in.canConvert = false; r.st.edit = true; r.Frame();
        CHECK(PressIn(r, Popup(), "Copy selected stakes to S&D##copySelected") && r.st.copySelection.empty());
        CHECK(PressIn(r, Popup(), "Convert to S&D...##convertStakes") && !r.st.importOpen);
        CHECK(r.Count(MapEvent::CopyStakesToProject) == 0);
    }
    for (int player : {0, 2}) {
        // Multiplayer host and guest: copy into S&D only. Planting is never drawn, even with a project supplied.
        Rig r; r.in.isMultiplayer = true; r.in.syncPlayer = player; r.in.canConvert = true;
        std::vector<stake::Feature> features(1);
        features[0].elementId = 4; features[0].pts = {{0, 0, 1}};
        r.in.projectFeatures = &features;
        r.in.previewPlant = [](const auto&, std::string&) { CHECK(false); return true; };
        r.Frame(2); r.st.edit = true; r.st.OpenStakeCopy(); r.st.convertPicks = {{3, 4}};
        std::string text; r.Frame(2, &text);
        CHECK(r.st.importOpen && r.st.convertPicks.empty());
        CHECK(text.find("GAME STAKES TO S&D POINTS") != std::string::npos);
        CHECK(text.find("S&D POINTS TO GAME STAKES") == std::string::npos);
        std::replace(text.begin(), text.end(), '\n', ' ');     // the note can wrap
        CHECK(text.find("only if you share that project") != std::string::npos);
        CHECK(!r.Hover("Plant 1 in game##plantElements") && !r.Hover("Plant 0 in game##plantElements"));
        CHECK(r.Button("Copy to S&D##copyStakes"));
        r.Button(0, true); r.Button(0, false); r.Frame();
        CHECK(r.Count(MapEvent::CopyStakesToProject) == 1 && r.Count(MapEvent::PlantProjectElements) == 0);
        r.in.sharing.active = true;
        r.Frame(2);
        CHECK(r.Button("Copy to S&D##copyStakes") && !r.st.copyConfirmUntil);
        CHECK(r.Count(MapEvent::CopyStakesToProject) == 1);
    }
}

// DM-1: names in the legend rows (a named empty colour is listed too)
static void TestDmNames() {
    mapview::Group g; g.sticks = 3; g.roads = 1;
    CHECK(mapview::LegendLabel(0, g, false, false, nullptr, "North haul") == "Red \"North haul\" road  3");
    CHECK(mapview::LegendLabel(0, g, true, true, nullptr, "N", true) == "Red \"N\" road  3  (map off)  (world off)  LOCKED");
    CHECK(mapview::LegendLabel(0, g, false, false, nullptr, "", false) == "Red road  3");
    CHECK(mapview::LegendShows(mapview::Group{}, false, true));
    Rig r; r.Left();
    CHECK(!(r.st.legend[6].z > r.st.legend[6].x));        // Pink: no sticks, no name: not listed
    r.in.names[6] = "Future pad"; r.in.names[0] = "North haul"; r.Frame(2);
    CHECK(r.st.legend[6].z > r.st.legend[6].x && r.st.legend[0].z > r.st.legend[0].x);
}
// DM-2: Rename... types a name (Enter keeps it); CLEAR NAME sends an empty one
static void TestDmRename() {
    {
        Rig r; r.st.edit = true; r.in.independent = true;
        r.d.f[0].elementId = 42; r.d.f[0].name = "R42 Road";
        r.Left(); r.Clear();
        CHECK(OpenColourMenu(r, 0));
        CHECK(PressIn(r, Popup(), "Rename...##dmR") && Popup() && r.st.colRename);
        r.Frame(2);
        ImGui::GetIO().AddInputCharactersUTF8("North haul"); r.Frame(2);
        r.Press(ImGuiKey_Enter); r.Frame(2);
        CHECK(r.Count(MapEvent::NameColour) == 1 && r.log.back().elementId == 42 && r.log.back().name == "North haul");
    }
    Rig r; r.st.edit = true; r.Left(); r.Clear();
    CHECK(OpenColourMenu(r, 0));
    CHECK(PressIn(r, Popup(), "Rename...##dmR") && Popup() && r.st.colRename);
    r.Frame(2);
    ImGui::GetIO().AddInputCharactersUTF8("  North   haul "); r.Frame(2);
    r.Press(ImGuiKey_Enter); r.Frame(2);
    const MapEvent* e = nullptr; for (auto& x : r.log) if (x.kind == MapEvent::NameColour) e = &x;
    CHECK(e && e->area == 0 && e->name == "North haul");
    CHECK(!Popup() && !r.st.colRename);
    r.in.names[0] = "North haul"; r.Frame(2); r.Clear();
    CHECK(OpenColourMenu(r, 0));
    CHECK(PressIn(r, Popup(), "Rename...##dmR"));
    CHECK(std::string(r.st.colName) == "North haul");      // the box starts from the name it has
    CHECK(PressIn(r, Popup(), "Clear name##dmC"));
    e = nullptr; for (auto& x : r.log) if (x.kind == MapEvent::NameColour) e = &x;
    CHECK(e && e->area == 0 && e->name.empty());
}
// DM-3: Select all (edit): the colour's sticks become the selection and the active colour; refused for a locked colour
static void TestDmSelectAll() {
    {
    Rig r; r.Left(); r.in.selected = size_t(-1); r.Frame(); r.Clear();
    CHECK(OpenColourMenu(r, 0));
    CHECK(PressIn(r, Popup(), "Select all 3 sticks (edit)##dmE"));
    CHECK(Same(r.st.multi, {StickRef{0, 1}, StickRef{0, 2}, StickRef{0, 3}}) && r.Count(MapEvent::Select) == 1 && r.st.addColour == 0);
    }
    Rig l; l.Left(); l.in.locked = 1u; l.in.selected = size_t(-1); l.Frame(2); l.Clear();
    CHECK(OpenColourMenu(l, 0));
    PressIn(l, Popup(), "Select all 3 sticks (edit)##dmE");   // greyed out: a click does nothing
    CHECK(l.st.multi.empty() && l.Count(MapEvent::Select) == 0 && l.st.addColour != 0);
}
// DM-4: Zoom to
static void TestDmZoom() {
    Rig r; r.Left();
    const double cz = r.st.cz;
    CHECK(OpenColourMenu(r, 1));
    CHECK(PressIn(r, Popup(), "Zoom to Blue##dmZ"));
    r.Frame(2);
    CHECK(r.st.cz > cz + 4 && !r.st.follow);               // blue runs along z = 20
}
// DM-5: Hide on the map: not drawn, not picked, not box-selected, not snapped to; the selection leaves it; shown again
static void TestDmHide() {
    Rig r; r.Left(); r.in.selected = 0; r.Frame(2); r.Clear();   // red 1 selected
    CHECK(OpenColourMenu(r, 0));
    CHECK(PressIn(r, Popup(), "Hide on the map##dmM"));
    CHECK(r.st.mapHide == 1u);
    bool none = false; for (auto& e : r.log) if (e.kind == MapEvent::Select && e.stake == size_t(-1)) none = true;
    CHECK(none);                                           // the selected red stick: selected none
    r.Frame(2); r.Clear();
    r.Click(0, r.Px(20, 0));                               // red 2's place: nothing to pick (a click on empty map)
    for (auto& e : r.log) CHECK(!(e.kind == MapEvent::Select && e.stake == 1));
    r.Clear();
    r.Shift(true); r.Drag(0, r.Px(-5, -5), r.Px(45, 25)); r.Shift(false);   // a box round everything: blue only
    CHECK(Same(r.st.multi, {StickRef{1, 1}, StickRef{1, 2}}));
    CHECK(r.st.legend[0].z > r.st.legend[0].x);           // the row stays, to show it again
    mapview::Group g; g.sticks = 3; g.roads = 1;
    // the snaps: NEW ROAD near red's centreline finds only the cursor point
    r.st.multi.clear(); r.in.selected = size_t(-1); r.Frame();
    StartPen(r, "New road##pen1");
    r.Click(0, r.Px(5, 8));
    r.Move(r.Px(14, 1.5));
    CHECK(r.st.pen.cands.size() == 1 && r.st.pen.cands[0].kind == dtools::SnapKind::Free);
    r.Cancel(); r.Cancel(); r.Frame(2);
    CHECK(r.st.pen.kind == 0);
    CHECK(OpenColourMenu(r, 0));
    CHECK(PressIn(r, Popup(), "Show on the map##dmM") && r.st.mapHide == 0);
    r.Frame(2); r.Clear();
    r.Click(0, r.Px(20, 0));
    bool picked = false; for (auto& e : r.log) if (e.kind == MapEvent::Select && e.stake == 1) picked = true;
    CHECK(picked);
    r.st.mapHide = 1; r.st.Reset(); CHECK(r.st.mapHide == 0);   // another site: nothing hidden
}
// DM-6: hide in the world and lock / unlock from the menu (the existing World / LockColour events)
static void TestDmWorldLock() {
    Rig r; r.st.edit = true; r.Left(); r.Clear();
    CHECK(OpenColourMenu(r, 1));
    CHECK(PressIn(r, Popup(), "Hide in the world##dmW") && CountKind(r, MapEvent::World, 1) == 1);
    r.in.worldHide = 2; r.Frame(2);
    CHECK(OpenColourMenu(r, 1));
    CHECK(PressIn(r, Popup(), "Show in the world##dmW") && CountKind(r, MapEvent::World, 1) == 2);
    CHECK(OpenColourMenu(r, 1));
    CHECK(PressIn(r, Popup(), "Lock Blue (stops edits)##dmL") && CountKind(r, MapEvent::LockColour, 1) == 1);
}

static void TestUndoRedo() {
    Rig r; r.st.edit = true; r.Left();
    r.Button("Undo##undo"); CHECK(r.Count(MapEvent::Undo) == 0);     // nothing to undo: the button is off (and says only UNDO)
    r.in.undoLabel = "Move 5 sticks (Red)"; r.in.redoLabel = nullptr; r.Frame(2);
    r.Button("Redo##redo"); CHECK(r.Count(MapEvent::Redo) == 0);
    CHECK(r.Button("Undo##undo") && r.Count(MapEvent::Undo) == 1);
    r.in.undoLabel = nullptr; r.in.redoLabel = "Clear All"; r.Frame(2); r.Clear();
    CHECK(r.Button("Redo##redo") && r.Count(MapEvent::Redo) == 1);
    r.in.undoLabel = "x"; r.Frame(2);
    // the keys, with the map focused: Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z
    r.Clear(); r.Click(0, r.Px(10, 10));                 // focus the map
    // The loader handles configured shortcuts. The focused map must not repeat them.
    r.in.keyName = [](const char* name) { return !strcmp(name, "undo edit") ? "Ctrl+Z" : "ctrl + y"; };
    r.Clear(); r.Ctrl(true); r.Press(ImGuiKey_Z); r.Press(ImGuiKey_Y); r.Ctrl(false);
    CHECK(r.Count(MapEvent::Undo) == 0 && r.Count(MapEvent::Redo) == 0);
    r.in.keyName=[](const char* name) {
        return !strcmp(name,"redo edit") ? "Alt+R / Ctrl+Y / Button 6" : "Ctrl+Z or Num5";
    };
    r.Clear(); r.Ctrl(true); r.Press(ImGuiKey_Z); r.Press(ImGuiKey_Y); r.Ctrl(false);
    CHECK(!r.Count(MapEvent::Redo) && !r.Count(MapEvent::Undo) && !r.Count(MapEvent::GroupOwners));
    CHECK(!keybind::Check("group owners",keybind::Parse("Ctrl+Y")).empty());
    CHECK(keybind::Check("redo edit",keybind::Parse("Ctrl+Y")).empty());
    CHECK(keybind::OwnersOnRedo("Ctrl+Y or Ctrl+G",true) && !keybind::OwnersOnRedo("Ctrl+Y or Ctrl+G",false));
    r.in.keyName = [](const char* name) { return !strcmp(name, "undo edit") ? "Numpad0" : ""; };
    r.Clear(); r.Ctrl(true); r.Press(ImGuiKey_Z); r.Ctrl(false);
    CHECK(r.Count(MapEvent::Undo) == 1);
    r.Clear(); r.Ctrl(true); r.Press(ImGuiKey_Y); r.Ctrl(false);
    CHECK(r.Count(MapEvent::Redo) == 1);
    r.Clear(); r.Ctrl(true); r.Shift(true); r.Press(ImGuiKey_Z); r.Shift(false); r.Ctrl(false);
    CHECK(r.Count(MapEvent::Redo) == 1 && r.Count(MapEvent::Undo) == 0);
}

static void TestRoadMenuScope() {
    for (bool unlinked : {false, true}) {
        Rig r;
        r.st.edit = true; r.in.manualPaths = 1;
        r.d.f[0].pts[1].y = 12;
        auto& f = r.d.f[1];
        f.area = 0; f.chain = unlinked ? -1 : 1; f.unlinked = unlinked;
        f.name = unlinked ? "Red unlinked" : "Second road";
        f.pts = {{0,20,10,1,4},{20,20,11,2,5},{40,20,10,3,6}};
        r.al[1].area = f.area;
        r.Left();
        r.Click(1,r.Px(0,0)); r.Frame(2);
        CHECK(PressIn(r,Popup(),"Start a ramp from here##cx1"));
        r.Click(1,r.Px(40,0)); r.Frame(2);
        CHECK(PressIn(r,Popup(),"End a ramp here##cx2") && ramp::Full(r.st.ramp));
        r.Click(0,r.Px(-18,-10)); r.Frame(3);
        r.Clear();
        r.Click(1,r.Px(20,20)); r.Frame(3);
        CHECK(Popup() && r.in.selected == 4 && r.st.ctx.id == 5);
        CHECK(!ramp::Any(r.st.ramp) && !r.HoverIn(Popup(),"Apply ramp##cxRamp"));
        CHECK(!r.Count(MapEvent::RampApply));
        CHECK(r.HoverIn(Popup(),"Select entire road##cxRoad") == !unlinked);
        if (unlinked) {
            CHECK(!r.HoverIn(Popup(),"Edit entire road##cxWhole") && !r.HoverIn(Popup(),"Preview bake...##cxBake"));
            CHECK(r.HoverIn(Popup(),"Re-enable auto-snap##cxPA"));
        }
    }
}

static void TestRampPreview() {
    Rig r; r.st.edit = true; r.Left();                                               // red: heights 10, 11, 12 at 0, 20, 40 m: already on the line
    r.in.selected = 0; r.Frame();
    ramp::Put(r.st.ramp, 0, 1, false); ramp::Put(r.st.ramp, 0, 3, true); r.Frame(2); r.Clear();
    r.Button("Apply ramp##rampa"); CHECK(r.Count(MapEvent::RampApply) == 0);   // applied (read back from the sticks): nothing to apply
    r.d.f[0].pts[1].y = 12.5;                            // an edit: now 1.5 m off the line
    r.Frame(2);
    CHECK(r.Button("Apply ramp##rampa") && r.Count(MapEvent::RampApply) == 1);
    r.Clear();
    r.d.f[0].pts[1].y = 3.0;                             // 8 m off: over 3 m, so the first press only shows the plan
    r.Frame(2);
    r.Clear(); r.Button("Sure? apply##rampa"); CHECK(r.Count(MapEvent::RampApply) == 0);   // not armed: the plain label
    CHECK(r.Button("Apply ramp##rampa") && r.Count(MapEvent::RampApply) == 1);
    CHECK(!ramp::Allow(r.in.rampConfirmation.emplace(), 0, 1, 3, r.d.f[0].pts, ramp::MakeWhole(r.d.f[0].pts), 0));
    r.Frame(2); r.Clear();
    CHECK(r.Button("Sure? apply##rampa") && r.Count(MapEvent::RampApply) == 1);
    // the panel has the same button; a stick within 1 cm of the line counts as applied
    r.d.f[0].pts[1].y = 11.009; r.in.rampConfirmation.reset(); r.Frame(2); r.Clear();
    r.Button("Apply ramp##rampa"); CHECK(r.Count(MapEvent::RampApply) == 0);
    r.d.f[0].pts[1].y = 11.012; r.Frame(2);
    r.Button("Apply ramp##rampa"); CHECK(r.Count(MapEvent::RampApply) == 1);
    // no marks, but armed with a big change: the whole road is the plan
    ramp::Clear(r.st.ramp); r.d.f[0].pts[1].y = 3.0;
    CHECK(!ramp::Allow(r.in.rampConfirmation.emplace(), 0, 0, 0, r.d.f[0].pts, ramp::MakeWhole(r.d.f[0].pts), 0));
    r.Frame(2); r.Clear();
    CHECK(r.Button("Sure? apply##rampa") && r.Count(MapEvent::RampApply) == 1);
    r.in.rampConfirmation.reset(); r.Frame(2);
    r.Clear(); r.Button("Apply ramp##rampa"); CHECK(r.Count(MapEvent::RampApply) == 0);   // not armed, no marks: only the key applies the whole road
}


// ---- NEW ROAD / NEW PAD (wave 2): drawing tools, snap candidates, planted as one PlantMany
static const MapEvent* Planted(const Rig& r) { for (auto& e : r.log) if (e.kind == MapEvent::PlantMany) return &e; return nullptr; }
static void StartPen(Rig& r, const char* button) {
    r.Left();
    CHECK(r.Button("Edit"));
    CHECK(r.Button(button));
    r.Frame(2);
    r.in.selected = size_t(-1); r.Frame();                // nothing selected: no card in the way
    r.Clear();
}
// Gemini R2 #3: NEW ROAD's Lock buttons take what the preview showed, though the cursor is on the toolbar (off the
// map, where no preview is computed) when one is clicked; with no preview seen yet they refuse instead of locking 0
static void TestPenMark() {
    for (bool project : {false, true}) for (int kind : {1, 2}) {
        Rig r;
        r.in.independent = project;
        r.in.ground = [](float x, float, float* y) { *y = x < 10 ? 6.853f : 6.949f; return true; };
        mapview::PenStart(r.st, kind);
        auto& pen = r.st.pen;
        pen.snap = false;
        mapview::PenIn pi;
        pi.cursor = pi.click = true; pi.cx = 5; pi.cz = 8;
        mapview::PenUpdate(r.st, r.in, pi);
        CHECK(pen.draft.size() == 1 && Near(pen.draft.front().y, 6.853));
        pi.click = false; pi.cx = 15; pi.cz = kind == 1 ? 8 : 12;
        mapview::PenUpdate(r.st, r.in, pi);
        CHECK(pen.ok && Near(pen.place.y, 6.949));
        if (kind == 1) {
            CHECK(pen.haveSeen && Near(pen.seen.y, project ? 6.949 : 6.94));
            CHECK(Near(pen.seen.grade, project ? .96 : .8, 1e-5));
            CHECK(Near(pen.seen.cutFill, project ? 0 : .009));
            CHECK(mapview::PenToggleLock(pen, 2, 1) && Near(pen.locks.elevM, project ? 6.95 : 6.94));
        } else {
            CHECK(pen.havePadTarget && Near(pen.padTarget, project ? 6.853 : 6.86));
            const auto lines = mapview::PadSummary(pen, true, r.in);
            CHECK(lines.size() == 3 && lines[1].text == (project ? "H 6.85" : "H 6.86"));
            CHECK(lines.size() == 3 && lines[2].text.find(project ? "0.10 m, fill up to 0.00" : "0.09 m, fill up to 0.01") != std::string::npos);
            CHECK(pen.haveBuilt && pen.built.ok && Near(pen.built.pts[2].y, 6.853));
        }
    }
}
static void TestPenLocks() {
    {
    Rig r; r.st.roadPrecision = true; StartPen(r, "New road##pen1");
    r.Click(0, r.Px(5, 8)); r.Click(0, r.Px(5, 18));
    r.Move(r.Px(8, 25)); r.Frame();
    CHECK(r.st.pen.haveSeen && r.st.pen.draft.size() == 2);
    r.st.pen.reqReverse = true; r.Move(ImVec2(1, 1)); r.Frame();
    CHECK(!r.st.pen.haveSeen);
    CHECK(r.Button("Lock Length##pl0") && !r.st.pen.locks.length);
    }
    {
    Rig r; r.st.roadPrecision = true; StartPen(r, "New road##pen1");
    CHECK(r.Button("Lock Length##pl0"));                      // nothing previewed yet: refused, not locked at 0.5 m
    CHECK(!r.st.pen.locks.length && !r.st.pen.note.empty());
    r.Click(0, r.Px(5, 8));
    CHECK(r.st.pen.draft.size() == 1);
    r.Move(r.Px(5, 18)); r.Frame();
    const dtools::Placement seen = r.st.pen.place;
    CHECK(r.st.pen.cursor && seen.haveFrom && seen.length > 5 && std::isfinite(seen.y));
    CHECK(r.Button("Lock Length##pl0"));
    CHECK(r.st.pen.locks.length && Near(r.st.pen.locks.lengthM, std::max(0.5, std::round(seen.length * 100) / 100), 1e-9));
    CHECK(r.Button("Lock Grade##pl1"));
    CHECK(r.st.pen.locks.grade && Near(r.st.pen.locks.gradePct, std::round(seen.grade * 10) / 10, 1e-9));
    CHECK(r.Button("Lock Height##pl2"));
    CHECK(r.st.pen.locks.elev && Near(r.st.pen.locks.elevM, std::round(seen.y * 100) / 100, 1e-9));
    CHECK(r.Button("Lock Bearing##pl3"));
    CHECK(r.st.pen.locks.bearing && Near(r.st.pen.locks.bearingDeg, std::round(seen.bearing), 1e-9));
    char blab[32]; snprintf(blab, sizeof blab, "%.6g deg##pl3", r.st.pen.locks.bearingDeg);
    CHECK(r.Hover(blab)); r.Button(1, true); r.Button(1, false); CHECK(Popup());
    r.Frame(2);
    ImGui::GetIO().AddInputCharactersUTF8("123.5"); r.Frame();
    r.Key(ImGuiKey_Enter, true); r.Key(ImGuiKey_Enter, false);
    CHECK(!Popup() && r.st.pen.locks.bearingDeg == 123.5);
    CHECK(!PenEnterLock(r.st.pen, 3, "-2.5") && !PenEnterLock(r.st.pen, 3, "361"));
    CHECK(PenEnterLock(r.st.pen, 3, "360") && r.st.pen.locks.bearingDeg == 0);
    r.Key(ImGuiKey_Minus, true); r.Key(ImGuiKey_Minus, false);
    CHECK(r.st.pen.locks.bearingDeg == 355);
    r.Key(ImGuiKey_KeypadAdd, true); r.Key(ImGuiKey_KeypadAdd, false);
    CHECK(r.st.pen.locks.bearingDeg == 0);
    CHECK(PenEnterLock(r.st.pen, 3, "357.5") && r.st.pen.locks.bearingDeg == 357.5);
    CHECK(r.Button("+##plp") && r.st.pen.locks.bearingDeg == 2.5);
    CHECK(PenEnterLock(r.st.pen, 2, "-4.25") && r.st.pen.locks.elevM == -4.25);
    char gradeLabel[40];
    snprintf(gradeLabel, sizeof gradeLabel, "%+.8g %%##pl1", r.st.pen.locks.gradePct);
    CHECK(r.Hover(gradeLabel));
    r.Button(1, true); r.Button(1, false); r.Frame(2);
    CHECK(Popup());
    ImGui::GetIO().AddInputCharactersUTF8("-2.375"); r.Frame();
    r.Press(ImGuiKey_Enter);
    CHECK(!Popup() && r.st.pen.locks.gradePct == -2.375);
    CHECK(r.st.pen.locks.grade && !r.st.pen.locks.elev && r.st.pen.lockSel == 1);
    CHECK(PenEnterLock(r.st.pen, 1, "+4.125") && r.st.pen.locks.gradePct == 4.125);
    for (const char* bad : {"", "4.5%", "nan", "-inf", "100.1", "-100.1"})
        CHECK(!PenEnterLock(r.st.pen, 1, bad) && r.st.pen.locks.gradePct == 4.125);
    mapview::Pen empty;
    CHECK(!PenEnterLock(empty, 1, "3"));
    CHECK(PenEnterLock(r.st.pen, 0, "12.75") && r.st.pen.locks.lengthM == 12.75);
    CHECK(!PenEnterLock(r.st.pen, 0, "0.2") && !PenEnterLock(r.st.pen, 0, "1.2.3"));
    r.Frame();
    char lab[40]; snprintf(lab, sizeof lab, "%.2f m##pl0", r.st.pen.locks.lengthM);
    CHECK(r.Button(lab) && !r.st.pen.locks.length);           // a locked one clicked again: released
    }
    {
    Rig b; b.st.roadPrecision = true; StartPen(b, "New road##pen1");                     // the preview seen is from before the last point changed: refused
    b.Click(0, b.Px(5, 8)); b.Move(b.Px(5, 18)); b.Frame();
    b.st.pen.draft.push_back({5, 12, 5});
    CHECK(b.Button("Lock Length##pl0"));
    CHECK(!b.st.pen.locks.length);
    }
}
// DT-0372: the first road needs only the common tools. Active constraints stay visible when folded.
static void UseRoadLanguage(Rig& r, int language) {
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (language && GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16);
    l10n::language = language;
    r.Frame(3);
}
static void TestFirstRoadTools() {
    for (int language : {0, settings_spec::LanguageIndex("zh-CN"), settings_spec::LanguageIndex("fr")}) {
        Rig r({1280, 800});
        UseRoadLanguage(r, language);
        StartPen(r, "New road##pen1");
        auto& pen = r.st.pen;
        CHECK(pen.kind == 1 && !r.st.roadPrecision);
        for (const char* shown : {"Snap##psn", "Grid off##pgr", "Undo point##pbk", "Finish##pfn", "Cancel##pcn", "Precision##ppr"})
            CHECK(r.Hover(shown));
        for (const char* folded : {"Lock Length##pl0", "Lock Grade##pl1", "Lock Height##pl2", "Lock Bearing##pl3", "-##plm", "+##plp",
                                   "Level##plv", "Reverse##prv", "Offset left##pol", "Offset right##por"})
            CHECK(!r.Hover(folded));
        // Draw, preview, take a point back and finish without opening Precision.
        r.Click(0, r.Px(5, 8)); r.Click(0, r.Px(15, 11)); r.Click(0, r.Px(25, 8));
        CHECK(pen.draft.size() == 3);
        CHECK(r.Button("Undo point##pbk") && pen.draft.size() == 2);
        r.Move(r.Px(25, 14)); r.Frame();
        CHECK(pen.cursor && pen.ok && pen.place.haveFrom);
        CHECK(r.Button("Finish##pfn") && r.Count(MapEvent::PlantMany) == 1 && Planted(r) && Planted(r)->pts.size() == 2);
        if (Planted(r)) mapview::PenFinishResult(r.st, Planted(r)->penFinish, false);
        r.Clear();

        // Lock a grade, fold the rest away, then adjust and release that lock.
        CHECK(r.Button("New road##pen1") && pen.kind == 1);
        r.Click(0, r.Px(5, 8)); r.Move(r.Px(15, 11)); r.Frame();
        CHECK(r.Button("Precision##ppr") && r.st.roadPrecision);
        for (const char* shown : {"Lock Length##pl0", "Lock Height##pl2", "Lock Bearing##pl3", "Level##plv", "Offset right##por",
                                  "Undo point##pbk", "Finish##pfn"})
            CHECK(r.Hover(shown));
        CHECK(r.Button("Lock Grade##pl1") && pen.locks.grade);
        CHECK(PenEnterLock(pen, 1, "2")); r.Frame();
        CHECK(r.Button("Precision##ppr") && !r.st.roadPrecision);
        CHECK(pen.locks.grade && !r.Hover("Lock Length##pl0") && !r.Hover("Level##plv"));
        CHECK(r.Hover("+2 %##pl1"));
        CHECK(r.Button("+##plp") && Near(pen.locks.gradePct, 2.5));
        r.Press(ImGuiKey_Minus);
        CHECK(Near(pen.locks.gradePct, 2));
        CHECK(r.Hover("+2 %##pl1"));                      // a value can still be typed
        r.Button(1, true); r.Button(1, false); r.Frame(2);
        CHECK(Popup());
        ImGui::GetIO().AddInputCharactersUTF8("3"); r.Frame();
        r.Press(ImGuiKey_Enter);
        CHECK(!Popup() && Near(pen.locks.gradePct, 3));
        CHECK(r.Button("+3 %##pl1") && !pen.locks.grade);
        CHECK(!r.Hover("Lock Grade##pl1") && !r.Hover("-##plm"));
        CHECK(r.Button("Precision##ppr") && r.st.roadPrecision);
        readout::standard = true;
        CHECK(r.Button("##offsetDistance"));
        ImGui::GetIO().AddInputCharactersUTF8("25"); r.Frame(2);
        r.Press(ImGuiKey_Enter);
        CHECK(Near(pen.offsetM, 7.62) && pen.draft.size() == 1);
        CHECK(r.Button("##offsetDistance"));
        ImGui::GetIO().AddInputCharactersUTF8("0"); r.Frame(2);
        r.Press(ImGuiKey_Enter);
        CHECK(Near(pen.offsetM, 7.62));
        readout::standard = false;
        // Pads have no road locks to fold.
        CHECK(r.Button("Cancel##pcn") && r.Button("Cancel##pcn") && pen.kind == 0);
        CHECK(r.Button("New pad##pen2") && pen.kind == 2 && !r.Hover("Precision##ppr"));
        CHECK(r.Hover("Height: Level##pm") && r.Hover("+##padrotp") && r.Hover("Finish##pfn"));
        l10n::language = 0;
    }
}
static void TestFoldedRoadCommands() {
    for (int language : {0, settings_spec::LanguageIndex("zh-CN"), settings_spec::LanguageIndex("fr")}) {
        Rig r({1280,800}); UseRoadLanguage(r,language);
        auto press = [&](const char* name) {
            r.Clear(); commands::Begin(name); r.Frame();
            const bool consumed = commands::pending.empty();
            commands::Begin(); r.Frame();
            return consumed;
        };
        StartPen(r,"New road##pen1");
        CHECK(r.st.pen.kind == 1 && !r.st.edit && !r.st.roadPrecision);
        const double before = r.st.pen.offsetM;
        r.in.typing = true; press("draw offset distance");
        CHECK(!r.st.roadPrecision && r.st.pen.offsetM == before);
        r.in.typing = false; CHECK(press("draw offset distance"));
        CHECK(r.st.roadPrecision && r.st.pen.offsetM == before);
        ImGui::GetIO().AddInputCharactersUTF8("7"); r.Frame(2);
        r.Press(ImGuiKey_Enter);
        CHECK(Near(r.st.pen.offsetM, 7));
        CHECK(press("draw precision")); CHECK(!r.st.roadPrecision);
        press("draw type lock"); CHECK(!r.st.roadPrecision);
        CHECK(!Popup());
        CHECK(press("draw previous offset"));
        CHECK(r.st.roadPrecision && r.st.pen.offsetM == before);
        CHECK(press("draw precision") && !r.st.roadPrecision);
        r.Click(0,r.Px(5,8)); r.Move(r.Px(15,11)); r.Frame();
        CHECK(r.st.pen.draft.size()==1 && r.st.pen.haveSeen && r.st.pen.seen.haveFrom);
        CHECK(press("lock grade")); CHECK(r.st.roadPrecision && r.st.pen.locks.grade);
        CHECK(press("draw precision")); CHECK(!r.st.roadPrecision && r.st.pen.locks.grade);
        // An active lock is still addressable at the pointer while folded.
        char grade[48];
        snprintf(grade, sizeof grade, "%+.8g %%##pl1", r.st.pen.locks.gradePct);
        CHECK(r.Hover(grade));
        CHECK(press("draw type lock") && Popup());
        ImGui::GetIO().AddInputCharactersUTF8("3"); r.Frame();
        r.Press(ImGuiKey_Enter); r.Frame(2);
        CHECK(!Popup() && !r.st.roadPrecision && r.st.pen.locks.grade && Near(r.st.pen.locks.gradePct, 3));
        press("draw cancel"); CHECK(r.st.pen.kind && r.st.pen.draft.empty());
        press("draw cancel"); CHECK(!r.st.pen.kind);
        press("draw offset distance");
        CHECK(!r.st.roadPrecision && r.st.pen.offsetM == before);
        r.st.edit=true; r.Left(); r.in.selected=1;
        r.in.bend=[](size_t,size_t,mapview::MapInput::Bend* b) {
            b->bend=true; b->R=b->requestedR=12; b->breaks=1; b->length[0]=4; return true;
        };
        r.Frame(2);
        r.st.edit=false; press("properties bank up"); CHECK(!r.Count(MapEvent::Bank));
        r.st.edit=true; r.in.locked=1u; press("properties grade up"); CHECK(!r.Count(MapEvent::SetGrade));
        r.in.locked=0; r.Frame(2);
        press("properties bank up"); CHECK(r.Count(MapEvent::Bank)==1);
        press("properties grade up"); CHECK(r.Count(MapEvent::SetGrade)==1);
        press("properties auto grade"); CHECK(r.Count(MapEvent::AutoGrade)==1);
        l10n::language=0;
    }
}
static void TestRoadPropertySections() {
    for (int language : {0, settings_spec::LanguageIndex("zh-CN"), settings_spec::LanguageIndex("fr")}) {
        Rig r({1280, 800});
        UseRoadLanguage(r, language);
        r.st.edit = true; r.Left();
        r.in.selected = 1;
        r.in.roadDefaultWidth = [](const stake::Feature&) { return 6.0; };
        r.in.segmentWidth = [](int, uint32_t, uint32_t, double fallback) { return fallback; };
        mapview::MapInput::Bend bend;
        bend.bend = true; bend.R = bend.requestedR = 12; bend.breaks = 1; bend.length[0] = 4;
        r.in.bend = [&](size_t f, size_t, mapview::MapInput::Bend* out) { if (f) return false; *out = bend; return true; };
        auto capture = [&] { std::string text; r.Frame(2); r.Frame(1, &text); return text; };
        auto caption = [](const char* text) { return std::string(l10n::Caption(text, nullptr).text); };
        auto has = [](const std::string& text, const std::string& part) { return text.find(part) != text.npos; };

        // Open sections can be taller than this screen: look at the top, then at the end.
        auto press = [&](const char* label) {
            for (bool end : {false, true}) {
                ImGuiWindow* panel = Named("selpanel");
                if (!panel) return false;
                ImGui::SetScrollY(panel, end ? panel->ScrollMax.y : 0.f);
                r.Frame(2);
                if (PressIn(r, panel, label)) return true;
            }
            return false;
        };

        // Each tab holds its own controls. A folded section shows only its heading.
        auto tab = [&](mapview::PropTab to) { r.st.propTab = to; r.Frame(2); };
        tab(mapview::PropTab::Road);
        auto text = capture();
        CHECK(has(text, caption("WHOLE ROAD WIDTH (m)")));
        tab(mapview::PropTab::Transitions);
        CHECK(has(capture(), caption("BANK \xC2\xB0 (auto)")));
        CHECK(press("Banking"));                          // folds it
        text = capture();
        CHECK(has(text, l10n::Resolve(l10n::SettingBankGroup, nullptr).text) &&
              has(text, l10n::Resolve(l10n::HistoryStepGradeTransition, nullptr).text));
        CHECK(!has(text, caption("WHOLE ROAD WIDTH (m)")));
        CHECK(!has(text, caption("BANK \xC2\xB0 (auto)")) && !has(text, caption("GRADE BREAK")));
        tab(mapview::PropTab::Point); r.Clear();
        CHECK(press("+1##hu1") && r.Count(MapEvent::Heights) == 1);
        CHECK(press("Bigger##ru") && r.Count(MapEvent::Radius) == 1);
        for (const char* folded : {"-0.5##bd", "Auto##ga"})
            CHECK(!PressIn(r, Named("selpanel"), folded));
        tab(mapview::PropTab::Transitions);

        // Folded: set values and the smoothing warning stay visible.
        bend.bankSet = true; bend.bank = bank::DegToPct(7.25); bend.vertical = 87.5; bend.smoothingOff = true;
        text = capture();
        CHECK(has(text, caption("BANK \xC2\xB0")) && has(text, "7.25"));
        CHECK(has(text, caption("GRADE BREAK")) && has(text, caption("Vertical R (m)")) && has(text, "87.5"));
        CHECK(has(text, caption("Smoothing off - check settings")));
        bend.vertical = -1; bend.manual = 4;
        text = capture();
        CHECK(has(text, caption("(fixed length)")) && !has(text, caption("Vertical R (m)")));
        // A short leg limits the actual length without changing the saved request.
        bend.manual = 12.5;
        text = capture();
        CHECK(has(text, "12.5") && has(text, "4.0"));

        // View and locked colours can open the sections and change nothing.
        r.st.edit = false; r.Frame(2); r.Clear();
        CHECK(press("Banking"));
        CHECK(press("Grade transition"));
        CHECK(has(capture(), caption("Vertical R (m)")));
        press("-0.5##bd");
        press("Auto##ga");
        CHECK(r.Count(MapEvent::Bank) == 0 && r.Count(MapEvent::AutoGrade) == 0);
        r.st.edit = true; r.in.locked = 1u; r.Frame(2); r.Clear();
        press("-0.5##bd");
        CHECK(r.Count(MapEvent::Bank) == 0);

        // Editing works, and the sections stay open for the next point.
        r.in.locked = 0; r.in.selected = 0; r.Frame(2); r.Clear();
        CHECK(press("-0.5##bd") && r.Count(MapEvent::Bank) == 1);
        CHECK(press("Auto##ga") && r.Count(MapEvent::AutoGrade) == 1);
        CHECK(!r.log.empty() && Same(r.log.back().refs, {{0, 1}}));

        // Following a host disables mutation even if the sections were open in Edit.
        r.in.isMultiplayer = true; r.in.syncPlayer = 2; r.in.followingHost = true;
        r.Frame(2); r.Clear();
        CHECK(!r.st.edit);
        CHECK(has(capture(), caption("Vertical R (m)")));
        CHECK(Named("selpanel"));
        if (ImGuiWindow* panel = Named("selpanel")) {
            ImGui::SetScrollY(panel, 0.f); r.Frame(2);
            CHECK(r.HoverIn(panel, "##sphdr"));
            r.Frame(45);
            // The header tooltip wraps at the current font width. ImGui's
            // text log also inserts blank lines between the rendered rows.
            const auto logged = capture();
            CHECK(GImGui->HoveredId == panel->GetID("##sphdr"));
            std::string words;
            for (char c : logged) {
                if (c == '\n' || c == '\r' || c == ' ' || c == '\t') {
                    if (!words.empty() && words.back() != ' ') words += ' ';
                } else words += c;
            }
            const std::string header = r.d.f[0].name + " #1 ";
            const auto start = words.find(header);
            const auto dock = words.find(l10n::Resolve(l10n::PropDockTip, nullptr).text, start);
            CHECK(start != words.npos && dock != words.npos);
            const std::string tip = start == words.npos || dock == words.npos ? "" :
                words.substr(start + header.size(), dock - start - header.size());
            const std::string want = l10n::Resolve(l10n::MapGuestEdit, nullptr).text;
            const std::string stale = l10n::Resolve(l10n::UiCoopOnlyTheHostCanEditGame, nullptr).text;
            CHECK(has(tip, want) && !has(tip, stale));
        }
        press("-0.5##bd");
        press("Auto##ga");
        CHECK(!r.Count(MapEvent::Bank) && !r.Count(MapEvent::AutoGrade));

        // A baked strip is a read-only pad. Even with the headings previously
        // expanded, switching back to a local project cannot expose bend edits.
        r.in.isMultiplayer = r.in.followingHost = false;
        r.in.independent = true;
        r.d.f[0].pad = r.d.f[0].shapedPad = true;
        r.d.f[0].pts[1].z = 10;
        r.Frame(2); r.st.edit = true; r.Clear();
        text = capture();
        CHECK(mapview::BakedPad(r.in, 0) && Named("selpanel"));
        CHECK(!has(text, l10n::Resolve(l10n::SettingBankGroup, nullptr).text) &&
              !has(text, l10n::Resolve(l10n::HistoryStepGradeTransition, nullptr).text));
        press("+1##hu1");
        CHECK(!r.Count(MapEvent::Heights));
        l10n::language = 0;
    }
}
static void TestLocalization() {
    using namespace l10n;
    Rig r;
    CHECK(!language && !strcmp(Resolve(PadNew, nullptr).text, "New pad"));
    const int de = settings_spec::LanguageIndex("de");
    CHECK(de > 0);
    if (de < 1) return;
    language = de;
    CHECK(!strcmp(Resolve(DrawRoadNew, nullptr).text, "Neue Stra\303\237e"));
    CHECK(!strcmp(Resolve(SlipGround, nullptr).text, "H\303\226HE"));
    CHECK(!strcmp(Caption("Cycle language##key", nullptr).text, "Sprache wechseln"));
    CHECK(Format(UiMenuZoom, nullptr, {"\xef\xbf\xbf"}).text == "Zoom to \xef\xbf\xbf");
    language = 0;
    const int zh = settings_spec::LanguageIndex("zh-CN");
    CHECK(zh > 0);
    if (zh < 1) return;
    language = zh;
    const char* addId = "Add##import";
    CHECK(Caption(addId, nullptr).text == addId);
    CHECK(Format(UiMenuDeletePoints, nullptr, {"3"}).text == "Delete 3 points (click twice)");
    CHECK(!strcmp(Resolve(PadNew, nullptr).text, "New pad")); // default atlas has no Han glyphs
    const Message roadMessages[] = {RoadLockLength, RoadLockGrade, RoadLockHeight, RoadLockBearing,
                                    RoadLevel, RoadReverse, RoadOffsetLeft, RoadOffsetRight,
                                    RoadLengthM, RoadLengthFt, RoadLock, RoadFirstPoint, RoadStartFirst, RoadInvalidLock,
                                    RoadLockTip, RoadBearingTip, RoadGradeInput, RoadHeightFt, RoadHeightM,
                                    RoadBearingInput, RoadAdjustTip, RoadLevelTip, RoadReverseAutoTip, RoadReverseTip,
                                    RoadOffsetTip, RoadDistanceTip, RoadPreviewFirst, RoadSelectFirst};
    for (const auto& msg : roadMessages)
        CHECK(!strcmp(Resolve(msg, nullptr).text, msg.text[0]));
    CHECK(!strcmp(Resolve({"missing", nullptr}, nullptr).text, "missing"));
    ImFont* helpFont = nullptr;
    CHECK(mapview::DrawHelp(PadNewTip, "F11", helpFont) == std::string(PadNewTip.text[0]) + " F11 undoes this.");
    CHECK(!strcmp(Resolve(PadRotation, nullptr, ": 5").text, "Pad Rot"));
    // A system font is optional for this fixture. Never add a font to the actual game's atlas.
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) {
        auto* font = ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16);
        r.Frame();
        CHECK(font && Resolve(PadNew, nullptr).font == font);
        for (auto msg : {UiImportAdd, UiOwnersGroupOwners, UiActionsRename, UiMapSetAll, UiPropsLevelToMean,
                         UiPropsJoin, UiMapApplyRamp, UiMapOutlineAsDrawn, UiOtherConfirmBake, UiMapOwners,
                         UiMapTracking, UiInspectorResetSamples, UiRadialHeight, UiBindingsTitle}) {
            const auto id = std::string(msg.text[0]) + "##test";
            auto caption = Caption(id.c_str(), nullptr);
            CHECK(caption.font == font && !strcmp(caption.text, msg.text[zh]));
        }
        CHECK(!strcmp(Caption("Addendum", nullptr).text, "Addendum"));
        auto name = Format(UiMenuZoom, nullptr, {"Pad {0} 50%"});
        CHECK(name.font == font && name.text.find("Pad {0} 50%") != std::string::npos);
        auto fallback = Format(UiMenuZoom, nullptr, {"\xef\xbf\xbf"});
        CHECK(fallback.text == "Zoom to \xef\xbf\xbf");
        CHECK(mapview::PlayerNotice("Import: no elements", nullptr).text == UiSayImportNoElements.text[zh]);
        Sentence world{zh};
        CHECK(mapview::PlayerNotice("The blade midpoint is 3.2 m outside the selected road. Move it onto the road or its linked surface.", nullptr).text == world(GradeOutside,{"3.2 m"}));
        CHECK(mapview::PlayerNotice("One end of the blade is 1.5 ft too far outside the road. Move toward the middle.", nullptr).text == world(GradeTipOutside,{"1.5 ft"}));
        CHECK(mapview::PlayerNotice("S&D armed. Stick 1 drives and also moves the blade, so using it turns tracking off. Check the game bindings.", nullptr).text == world(GradeInput,{"Stick 1"}));
        CHECK(mapview::PlayerNotice("Ctrl+T also works \"Frame articulation\" on this vehicle. Rebind that in the game's controls, or S&D tracking in Map > Keys F1 > Controls & bindings.", nullptr).text == world(KeyClash,{"Ctrl+T","Frame articulation"}));
        CHECK(mapview::PlayerNotice(UiGradeReason3.text[0], nullptr).text == UiGradeReason3.text[zh]);
        CHECK(Format(PlotBank,font,{"  North {0} 50%"}).text == world(PlotBank,{"  North {0} 50%"}));
        CHECK(Format(PlotBank,font,{"  \xef\xbf\xbf"}).text == "SUPERELEVATION  \xef\xbf\xbf");
        CHECK(Format(PropExact,font,{"ft","Ctrl+F8"}).text == world(PropExact,{"ft","Ctrl+F8"}));
        CHECK(mapview::PlayerNotice("Saved shortcut: undo edit = Ctrl+F10",font).text ==
              world(ResultShortcut,{world(UiKeysUndo),"Ctrl+F10"}));
        CHECK(mapview::PlayerNotice("Setting refused: edit step: expected a number (kept 0.10)",font).text ==
              world(ResultKeptValue,{world(MapStep),world(UiRejectExpectedANumber),"0.10"}));
        CHECK(mapview::PlayerNotice("Edit step limited to 3.28 ft",font).text ==
              world(ResultLimitedValue,{world(MapStep),"3.28 ft"}));
        CHECK(mapview::PlayerNotice("S&D points - No more history",font).text ==
              world(FileEditFailed,{world(UiRejectNoMoreHistory)}));
        CHECK(mapview::HistoryLabel(world,"Rename element") == world(HistoryStepRenameElement));
        CHECK(mapview::HistoryLabel(world,"Start same-colour branch") == world(HistoryStepStartSameColourBranch));
        CHECK(mapview::HistoryLabel(world,"Ramp West {0} 50%") == world(HistoryRampName,{"West {0} 50%"}));
        CHECK(mapview::HistoryLabel(world,"Custom {0} 50%") == "Custom {0} 50%");
        const auto selectedGroup = world(HistorySelected,{"8",world(HistoryGroupTotal,{"4"})});
        CHECK(mapview::HistoryLabel(world,"Raise 8 sticks (4 colours)") == world(HistoryRaise,{selectedGroup}));
        CHECK(mapview::PlayerNotice("8 sticks (4 colours) by +1.00 m: 8 stick(s) changed",font).text ==
              world(ResultOffset,{selectedGroup,"+1.00 m","8"}));
        CHECK(mapview::PlayerNotice("Redone New Blue road (5)",font).text ==
              world(HistoryAgain,{world(HistoryNewRoad,{"Blue","5"})}));
        CHECK(mapview::PlayerNotice("Cannot undo. Original stake missing. Skipped Clear Blue.",font).text ==
              world(HistoryMissing,{world(HistoryUndo),world(HistoryClearGroup,{"Blue"})}));
        CHECK(mapview::PlayerNotice("New Blue road (5): 5 sticks planted, 5 points, 31.0 m (undo the whole road: F10)",font).text ==
              world(HistoryPlant,{world(HistoryNewRoad,{"Blue","5"}),"5",", "+world(HistoryRoadSize,{"5","31.0 m"}),world(LegendRoad),"F10"}));
        CHECK(mapview::PlayerNotice("Bake R01: refused, a curve of R 3.0 is too tight for a 6 m road (R 4 or more)",font).text ==
              world(BakeRefusal,{"R01",world(BakeTight,{"3.0","6 m","4"})}));
        const char* unknownBake = "Bake R01: refused, unknown detail";
        CHECK(mapview::PlayerNotice(unknownBake,font).text == unknownBake);
        const char* unknownHistory = "Undone Ramp \xef\xbf\xbf";
        CHECK(mapview::PlayerNotice(unknownHistory,font).text == unknownHistory);
        CHECK(mapview::PlayerNotice("same terrain. Manual ties copy anchor positions. ADD again within 10 s to add 3 elements (10 points).",font).text ==
              world(FileAgainAdd,{world(UiImportSameTerrain)+world(FileAgainTies),world(FileAgainButton),"3","10"}));
        CHECK(mapview::PlayerNotice("F10 again within 10 s to plant 7 sticks, replacing 1 colour. Pad trim 2 m here, 3 m in file. Use Import panel to apply (same terrain)",font).text ==
              world(FileAgainPlant,{"F10","7",world(UiImportSameTerrain)}) + world(FileAgainReplace,{"1"}) + world(FileAgainTrim,{"2 m","3 m"}));
        CHECK(mapview::PlayerNotice("MADE ON OTHER TERRAIN (ground 1.5 ft off). PLANT again within 10 s to plant 6 sticks anyway",font).text ==
              world(FileAnyway,{world(FileAgainDiff,{"1.5 ft"}),world(FileAgainStake),"6"}));
        const auto reason = world(FileParseLine,{"17",world(FileParseColour,{"Blue## {0}"})});
        CHECK(mapview::PlayerNotice("Import: A 50%.txt: line 17: unknown colour \"Blue## {0}\"",font).text ==
              world(FileParseImport,{world(FileParseNamed,{"A 50%.txt",reason})}));
        CHECK(mapview::PlayerNotice("North {0} by -0.25 ft: 2 stick(s) changed",font).text ==
              world(ResultOffset,{"North {0}","-0.25 ft","2"}));
        CHECK(mapview::PlayerNotice("R2 bank 3.0\xC2\xB0: outside edge +10.0 cm, inside -10.0 cm at 4 m wide (R 32.0)",font).text ==
              world(ResultBank,{"R2","3.0","10.0 cm","10.0 cm","4 m","32.0"}));
        CHECK(mapview::PlayerNotice("New Blue: nothing to plant (0 points)",font).text == "New Blue: nothing to plant (0 points)");
        CHECK(mapview::PlayerNotice("New pad: nothing to plant (0 points)",font).text ==
              world(ResultNothing,{world(LegendPad),"0"}));
        const char* badUnit = "North by -0.25 yd: 2 stick(s) changed";
        CHECK(mapview::PlayerNotice(badUnit,font).text == badUnit);
        const char* badFile = "Import: project.txt: line 5: unrecognized data";
        CHECK(mapview::PlayerNotice(badFile,font).text == badFile);
        CHECK(mapview::PlayerNotice("Design vehicle: \xef\xbf\xbf",font).text == "Design vehicle: \xef\xbf\xbf");
        CHECK(mapview::PlayerNotice("Exported 4 points to share\\A {0} 50% and CAD files to civil3d.",font).text ==
              world(FileSharedPoints,{"4","A {0} 50%"}));
        CHECK(mapview::PlayerNotice("Import: still planting (4 of 6)",font).text == world(FilePlantProgress,{"4","6"}));
        CHECK(Format(WheelCap,font,{"10.00","ft","20.00","ft"}).text == world(WheelCap,{"10.00","ft","20.00","ft"}));
        const auto moved = world(HistoryStakes,{world(HistoryMoved),"2"," (Blue)"});
        CHECK(mapview::HistoryLabel(world,"Move 2 sticks (Blue)") == moved);
        CHECK(mapview::PlayerNotice("Undone Move 2 sticks (Blue)",font).text == world(HistoryDone,{moved}));
        CHECK(mapview::HistoryLabel(world,"Move A {0} 50%") == "Move A {0} 50%");
        const auto pair = world(BakeSelection,{"1","4"});
        CHECK(bake_text::Preview("A##  Selected points #1 and #4 are 0.125 m apart. Game stakes need at least 0.50 m.",font,5).text ==
              "A##  " + world(BakeSpacing,{pair,"0.125 m","0.50 m"}));
        CHECK(bake_text::Preview("3 stakes. Widths, ramps and locks stay in S&D.\n- A {0} 50% is sampled to 3 stakes.",font).text ==
              world(BakePlan,{"3"}) + "\n- " + world(BakeSampled,{"A {0} 50%","3"}));
        CHECK(bake_text::Preview("3 stakes. Widths, ramps and locks stay in S&D.\n- R01 Haul: the crown or leg crossfall will be lost. Plant in game copies the points only. To keep the shape, use Bake roadway to game pad.",font).text ==
              world(BakePlan,{"3"}) + "\n- " + world(BakeRoadLevel,{"R01 Haul"}));
        CHECK(bake_text::Preview("Selected points 1 2. The game uses 2 cm height steps. Straight links in the shown order. Curves, banking and junction transitions stay in S&D. The crown or leg crossfall will be lost. To keep the shape, use Bake roadway to game pad. The game would link one colour out of order. Colours overlap at joins. Select each colour separately for Hold Grade.",font).text ==
              world(BakeSelected,{" 1 2"}) + " " + world(BakeStraight) + " " + world(BakePointsLevel) + " " + world(BakeReordered));
        const char* unexpected = "3 stakes. Widths, ramps and locks stay in S&D.\n- unknown";
        CHECK(bake_text::Preview(unexpected,font).text == unexpected);
        CHECK(bake_text::Preview("This road needs at least 6 colours. Automatic splits use up to 5. Available: 7. Select a shorter section.",font).text ==
              world(BakeColourCap,{"6","5","7"}));
        CHECK(bake_text::Preview("Selected points 1 2. The game uses 2 cm height steps. Straight links in the shown order. Curves, banking and junction transitions stay in S&D. The game would link one colour out of order. Colours overlap at joins. Select each colour separately for Hold Grade.",font).text ==
              world(BakeSelected,{" 1 2"}) + " " + world(BakeStraight) + " " + world(BakeReordered));
        CHECK(mapview::BendExplanation("too tight (R 3.2 fits): move G1 or G3 further away", font).text ==
              world(WorldTight, {"3.2", "G1", "G3"}));
        const auto reduced = world(WorldReduced, {"20", "8.5"});
        const auto tangent = world(WorldTangent, {"R02"});
        CHECK(mapview::BendExplanation("R 20 does not fit: 8.5 is the most the legs allow; joins R02 on a tangent", font).text ==
              world(WorldJoinNotes, {reduced, tangent}));
        const char* unknownNote = "joins R02 on a tangent; unknown detail";
        CHECK(mapview::BendExplanation(unknownNote, font).text == unknownNote);
        CHECK(mapview::LegReading(8, -12.0, turn::Risky, font, "  ").text.ends_with(WorldRisk.text[zh]));
        for (const auto& msg : roadMessages) {
            const auto caption = Resolve(msg, nullptr);
            CHECK(caption.font == font && !strcmp(caption.text, msg.text[zh]));
        }
        CHECK(!strcmp(Resolve(PadNew, nullptr).text, PadNew.text[zh]));
        CHECK(Supports(font, PadShapeTip.text[zh]));
        CHECK(mapview::DrawHelp(PadNewTip, "F11", helpFont) ==
              std::string(PadNewTip.text[zh]) + " F11 " + DrawUndoSuffix.text[zh] && helpFont == font);
        CHECK(Resolve(PadRotation, nullptr, ": 5\xc2\xb0").font == font);
        CHECK(Resolve(DrawGrid, nullptr, " 3.281 ft").font == font);
        CHECK(Resolve(SlipSurvey, font, " (ft)").font == font);
        CHECK(!strcmp(Resolve(SlipSurvey, font, "\xef\xbf\xbf").text, "SURVEY")); // missing suffix glyph
        CHECK(Supports(font, SlipHere.text[zh]) && Supports(font, SlipCut.text[zh]) && Supports(font, SlipFill.text[zh]));
        ImGui::NewFrame();
        {
            paper::Font scope(font, paper::kSmall);
            const char* destination = "Blue (replaces 7)";
            const auto destinationId = ImGui::GetID(destination);
            mapview::ReadingSelectable(destination,Format(PropReplace,font,{"Blue","7"}),false);
            CHECK(ImGui::GetItemID() == destinationId);
            CHECK(ImGui::GetFont() == font);
            const char* original = "Delete point##cx7";
            const auto hash = ImGui::GetID(original);
            CHECK(ImGui::GetID(l10n::Display(original, true).get()) == hash);
            CHECK(ImGui::GetFont() == font);
            const std::string source = PadShapeTip.text[zh];
            const auto comma = source.rfind("\xef\xbc\x8c");
            CHECK(comma != std::string::npos);
            // Recreate the exact break before the second comma, plus TipNow's width and narrower layouts.
            for (float width : {ImGui::CalcTextSize(source.substr(0, comma).c_str()).x,
                                ImGui::GetFontSize() * 28, 160.f, 100.f}) {
                auto tip = mapview::WrappedText(source.c_str(), width);
                CHECK(tip.find('\n') != std::string::npos);
                CHECK(tip.find("\n\xef\xbc\x8c") == std::string::npos && tip.find("\n\xe3\x80\x82") == std::string::npos);
                CHECK(tip.find("\xe6\x8c\x89 Enter \xe9\x94\xae") != std::string::npos);
                CHECK(ImGui::CalcTextSize(tip.c_str()).x <= width);
                std::erase(tip, '\n');
                CHECK(tip == source);
            }
        }
        ImGui::Render();
        puts("Chinese pilot exercised with Microsoft YaHei");
    }
    StartPen(r, "New pad##pen2");
    CHECK(r.st.pen.kind == 2 && r.Button("2 corners##pk") && r.st.pen.freeform);
    language = 0;
    CHECK(r.Button("Freeform##pk") && !r.st.pen.freeform);
    CHECK(!strcmp(Resolve(SlipHere, nullptr).text, "HERE"));
    language = zh;
    r.Click(0, r.Px(5, 8));
    CHECK(r.st.pen.draft.size() == 1);
    std::string visible;
    r.Frame(1, &visible);
    CHECK(visible.find(Resolve(PadOppositeFooter, paper::fLabel).text) != std::string::npos);
    r.Click(1, r.Px(15, 12));
    CHECK(r.st.pen.draft.empty() && !Planted(r));
    language = 0;
}
static void TestDrawingMessages() {
    using namespace l10n;
    Rig r;
    const int zh = settings_spec::LanguageIndex("zh-CN");
    language = zh;
    const char* gap = "Corner 3: 0.25 m from a point you already placed: sticks need 0.50 m between them.";
    CHECK(DrawingReason(gap, nullptr, true).text == std::string("REFUSED: ") + gap);
    CHECK(mapview::GroundPreview(5, 1).text == "ground 5.00  CUT 1.00 m");
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) {
        auto* font = ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16);
        r.Frame();
        Sentence t{zh};
        const auto message = DrawingReason(gap, nullptr, true);
        CHECK(message.font == font && message.text == t(ReasonRefused, {t(ReasonCorner, {"3", t(ReasonDraftGap, {"0.25 m", "0.50 m"})})}));
        CHECK(DrawingReason("Red is locked.", nullptr).text == t(ReasonColourLocked, {"Red"}));
        CHECK(DrawingReason("R01 is in use. Choose a free slot or continue an open road.", nullptr).text == t(ReasonElementUsed, {"R01"}));
        CHECK(DrawingReason("Grade -7.5% is steeper than the 5.0% limit.", nullptr).text == t(ReasonGrade, {"-7.5", "5.0"}));
        CHECK(DrawingReason("Enter a height offset from -328.084 to 328.084.", nullptr).text == t(ReasonPadOffset, {"-328.084", "328.084"}));
        CHECK(DrawingReason("Custom is locked.", nullptr, true).text == "REFUSED: Custom is locked.");
        CHECK(DrawingReason("Corner 3: unknown", nullptr, true).text == "REFUSED: Corner 3: unknown");
        CHECK(Format(DestLocked, nullptr, {"A{0}%"}).text.find("A{0}%") != std::string::npos);
        CHECK(Format(DestLocked, nullptr, {"\xef\xbf\xbf"}).text == "\xef\xbf\xbf  LOCKED");
        CHECK(Compose(nullptr, [](Sentence& tr) { return tr(ReasonRefused, {tr({"unknown", nullptr})}); }).text == "REFUSED: unknown");
        CHECK(mapview::GroundPreview(5, 1).text == t(PreviewGround, {"5.00", t(SlipCut) + " 1.00 m"}));
        CHECK(mapview::GroundPreview(5, -.004).text == t(PreviewGround, {"5.00", t(PreviewOnGrade)}));
        readout::standard = true;
        CHECK(mapview::GroundPreview(5, -1).text == t(PreviewGround, {"16.40", t(SlipFill) + " 3.28 ft"}));
        readout::standard = false;
        mapview::Pen pen;
        pen.picked = 0;
        pen.cands.emplace_back();
        pen.cands[0].kind = dtools::SnapKind::Edge;
        pen.cands[0].label = "East, {0}, segment 7 (left edge)";
        CHECK(mapview::SnapPreview(pen, true).text == t(SnapEdge) + ": " + t(SnapLeftDetail, {"East, {0}", "7"}));
        pen.cands[0].kind = dtools::SnapKind::Centreline;
        pen.cands[0].label = "insert on draft";
        CHECK(mapview::SnapPreview(pen, false).text == t(SnapCentreline) + ": " + t(SnapInsert));
        language = 0;
        CHECK(mapview::SnapPreview(pen, false).text == "Centreline: insert on draft");
        language = zh;
        pen.padMode = 2; pen.padOffset = -0.5; pen.padAngle = 90;
        CHECK(mapview::PadHeightHint(pen).text == t(PreviewOffsetHint, {"-0.50 m"}) + "  |  " + t(PreviewRotation, {"90"}));
        pen.kind = 2; pen.target = {0, false};
        r.d.f[0].elementId = 1; r.in.independent = true;
        CHECK(mapview::DraftDestination(r.in, pen).text == t(DestBannerSlot, {t(DestNewPad), r.d.f[0].Code()}));
        r.in.independent = false; r.d.f[0].elementId = 0;
    }
    r.Left();
    CHECK(r.Button("Edit") && r.Button("New road##pen1"));
    CHECK(r.Button("Colour: auto (Yellow)  v##pc") && Popup());
    CHECK(PressIn(r, Popup(), "Blue     road, 2 sticks (continue)##pcr1"));
    r.Frame();
    CHECK(r.st.pen.colour == 1 && r.st.pen.target.extend);
    CHECK(mapview::DraftDestination(r.in, r.st.pen).text.find("Blue") != std::string::npos);
    CHECK(r.Button("Colour: Blue (continue)  v##pc") && Popup());
    CHECK(PressIn(r, Popup(), "Auto  (first free colour)##pcr_auto"));
    r.Frame();
    CHECK(r.st.pen.colour == -1 && r.st.pen.target.area == 2);
    language = 0;
}
static void TestLocalizedDrawing() {
    using namespace l10n;
    Rig r;
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES)
        ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16);
    const int zh = settings_spec::LanguageIndex("zh-CN");
    language = zh;
    StartPen(r, "New pad##pen2");
    auto& pen = r.st.pen;
    CHECK(r.Button("+##padrotp") && pen.padAngle == 5);
    CHECK(r.Hover("Pad Rot: 5\xc2\xb0##padrot"));
    r.Button(1, true); r.Button(1, false);
    CHECK(pen.padAngle == 0);
    CHECK(r.Button("Height: Level##pm") && pen.padMode == 1);
    CHECK(r.Button("+##pgrp") && pen.padGrade == 0.5);
    CHECK(r.Button("+##psdp") && pen.padDir == 15);
    CHECK(r.Button("Grade: 0.5%##pgrv"));
    std::string visible;
    r.Frame(2, &visible);
    CHECK(visible.find(Resolve(PadGrade, nullptr).text) != std::string::npos);
    r.Press(ImGuiKey_Enter);
    CHECK(pen.padGrade == 0.5);
    CHECK(r.Button("Height: Sloped##pm") && pen.padMode == 2);
    CHECK(r.Button("+##pabp") && Near(pen.padOffset, r.in.editStep));
    CHECK(r.Button("Height: Offset##pm") && pen.padMode == 0);
    CHECK(r.Button("Grid off##pgr") && pen.gridIdx == 1);
    readout::standard = true;
    CHECK(r.Button("Grid 3.281 ft##pgr") && pen.gridIdx == 2);
    readout::standard = false;
    CHECK(r.Button("Snap##psn") && !pen.snap);
    CHECK(r.Button("2 corners##pk") && pen.freeform);
    r.Click(0, r.Px(5, 8));
    r.Click(0, r.Px(15, 8));
    CHECK(r.Button("Undo point##pbk") && pen.draft.size() == 1);
    CHECK(r.Button("Cancel##pcn") && pen.kind == 2 && pen.draft.empty());
    CHECK(r.Button("Cancel##pcn") && pen.kind == 0 && !Planted(r));
    CHECK(r.Button("New road##pen1") && pen.kind == 1);
    CHECK(r.Button("Precision##ppr") && r.st.roadPrecision);
    CHECK(r.Button("Lock Length##pl0") && !pen.locks.length && pen.note == RoadStartFirst.text[0]);
    CHECK(pen.noteMessage.text[zh] == RoadStartFirst.text[zh]);
    mapview::PenNote(pen, "Untranslated note", ImGui::GetTime());
    CHECK(!pen.noteMessage.text[0] && pen.note == "Untranslated note");
    r.Click(0, r.Px(5, 8));
    CHECK(r.Button("Level##plv") && pen.locks.elev && pen.draft.size() == 1 && Near(pen.locks.elevM, pen.draft[0].y));
    CHECK(r.Hover("Lock Length##pl0"));
    r.Button(1, true); r.Button(1, false);
    r.Frame(2, &visible);
    CHECK(Popup() && visible.find(Resolve(RoadLengthM, nullptr).text) != std::string::npos);
    // Changing the language or units must leave the same lock editor open.
    language = 0;
    readout::standard = true;
    r.Frame(1, &visible);
    CHECK(Popup() && visible.find(RoadLengthFt.text[0]) != std::string::npos);
    language = zh;
    r.Frame(1, &visible);
    CHECK(Popup() && visible.find(Resolve(RoadLengthFt, nullptr).text) != std::string::npos);
    ImGui::GetIO().AddInputCharactersUTF8("1"); r.Frame();
    r.Press(ImGuiKey_Enter);
    CHECK(Popup() && !pen.locks.length && pen.noteMessage.text[zh] == RoadInvalidLock.text[zh]);
    CHECK(PressIn(r, Popup(), "##number"));
    r.Ctrl(true); r.Press(ImGuiKey_A); r.Ctrl(false);
    ImGui::GetIO().AddInputCharactersUTF8("10"); r.Frame();
    CHECK(PressIn(r, Popup(), "Lock"));
    CHECK(!Popup() && pen.locks.length && Near(pen.locks.lengthM, 3.048));
    CHECK(r.Button("10.00 ft##pl0") && !pen.locks.length);
    readout::standard = false;
    r.Click(0, r.Px(15, 8));
    CHECK(r.Button("Reverse##prv") && pen.draft.size() == 2 && pen.draft[0].x > pen.draft[1].x);
    CHECK(r.Button("Finish##pfn") && r.Count(MapEvent::PlantMany) == 1);
    CHECK(Planted(r) && Planted(r)->road && Planted(r)->pts.size() == 2);
    if (Planted(r)) mapview::PenFinishResult(r.st, Planted(r)->penFinish, false);
    r.Clear();
    r.in.selected = 0; r.Frame(2);
    CHECK(r.Button("New road##pen1") && pen.kind == 1);
    CHECK(r.Button("Offset right##por"));
    const auto* copy = Planted(r);
    CHECK(copy && copy->road && copy->pts.size() == 3 && Near(copy->pts[0].z, 6));
    language = 0;
}
static void TestPenPad() {
    // two opposite corners: one PlantMany of 4 sticks, level from the first corner, in the first free colour
    {
    Rig r; StartPen(r, "New pad##pen2");
    CHECK(r.st.pen.kind == 2 && !r.st.edit);
    r.Click(0, r.Px(5, 8));
    CHECK(r.st.pen.draft.size() == 1 && Planted(r) == nullptr);
    r.Frame(2);
    CHECK(AtDraftTip(r.st.pen) && !r.st.pen.ok);
    CHECK(std::string(mapview::DraftFooter(r.st.pen).text[0]).find("opposite corner") != std::string::npos);
    r.Move(r.Px(5.2, 8.1));
    CHECK(!AtDraftTip(r.st.pen) && !r.st.pen.ok);  // a genuinely too-close next corner
    r.Move(r.Px(15, 12));
    auto& pen = r.st.pen;
    CHECK(!AtDraftTip(pen));
    CHECK(pen.havePadTarget && pen.built.ok && Near(pen.padTarget, pen.built.pts[2].y));
    CHECK(pen.place.haveGround && Near(pen.place.ground - pen.padTarget, 1, 0.05));
    pen.padMode = 1; pen.padGrade = 10; pen.padDir = 90;
    r.Frame(2);
    CHECK(pen.havePadTarget && Near(pen.place.ground, pen.padTarget, 0.01));
    pen.padMode = 0;
    r.Click(0, r.Px(15, 12));
    const MapEvent* e = Planted(r);
    CHECK(e && r.Count(MapEvent::PlantMany) == 1);
    CHECK(e && e->area == 2 && !e->road && e->pts.size() == 4 && e->name == "New Yellow pad (4)" && e->value.find("level") == 0);
    CHECK(e && Near(e->pts[0].x, 5, 0.3) && Near(e->pts[2].x, 15, 0.3) && Near(e->pts[0].z, 8, 0.3) && Near(e->pts[2].z, 12, 0.3));
    CHECK(e && Near(e->pts[0].y, 5.5, 0.05) && Near(e->pts[1].y, e->pts[0].y) && Near(e->pts[3].y, e->pts[0].y));
    CHECK(r.st.pen.kind == 0 && r.st.pen.draft.empty());
    if (e) {
        const auto id = e->penFinish;
        mapview::PenFinishResult(r.st,id+1,true); // An unrelated result cannot consume the draft.
        CHECK(r.st.pendingPen && r.st.pen.kind == 0);
        mapview::PenFinishResult(r.st,id,true);
        CHECK(r.st.pen.kind == 2 && r.st.pen.draft.size() == 1 && Near(r.st.pen.draft[0].x,5,.3));
        r.Clear(); r.Move(r.Px(15,12)); r.Frame(40); r.Click(0,r.Px(15,12));
        const auto* retry = Planted(r);
        CHECK(retry && retry->pts.size() == 4 && retry->penFinish != id);
        if (retry) mapview::PenFinishResult(r.st,retry->penFinish,false);
        CHECK(r.st.pen.kind == 0 && !r.st.pendingPen);
    }
    // sloped: 10 % rising east
    }
    {
    Rig s; StartPen(s, "New pad##pen2");
    s.st.pen.padMode = 1; s.st.pen.padGrade = 10; s.st.pen.padDir = 90;
    s.Click(0, s.Px(5, 8)); s.Click(0, s.Px(15, 12));
    const MapEvent* e = Planted(s);
    CHECK(e && e->pts.size() == 4 && e->value.find("sloped") == 0 && Near(e->pts[2].y - e->pts[0].y, 0.1 * (e->pts[2].x - e->pts[0].x), 1e-6));
    CHECK(e && Near(e->pts[0].y, e->pts[1].y) && Near(e->pts[2].y, e->pts[3].y));
    // freeform: three outline clicks and Enter; the first colour is Yellow, so the second pad goes in Green
    }
    {
    Rig f; StartPen(f, "New pad##pen2");
    CHECK(f.Button("2 corners##pk") && f.st.pen.freeform);
    f.Frame(2);
    f.Click(0, f.Px(5, 8)); f.Click(0, f.Px(15, 8)); f.Click(0, f.Px(10, 14));
    CHECK(f.st.pen.draft.size() == 3 && Planted(f) == nullptr);
    f.Move(f.Px(4, 13));                                  // R2 #4: the readout shows the built pad, as a rectangle's does
    {
        const auto& pen = f.st.pen;
        CHECK(pen.havePadTarget && pen.built.ok && Near(pen.padTarget, pen.built.pts.back().y));
        CHECK(pen.place.haveGround && pen.place.ground < pen.padTarget);
        const auto ro = mapview::PadSummary(f.st.pen, false, f.in);
        CHECK(f.st.pen.haveBuilt && f.st.pen.built.ok && ro.size() == 3);
        CHECK(ro.size() == 3 && ro[0].text.find("4 corners") != std::string::npos && ro[1].text.rfind("H ", 0) == 0 && ro[2].text.find("cut up to") != std::string::npos);
    }
    f.Press(ImGuiKey_Enter);
    const MapEvent* e = Planted(f);
    CHECK(e && e->pts.size() == 3 && e->name == "New Yellow pad (3)" && !e->road);
    if (e) mapview::PenFinishResult(f.st,e->penFinish,true);
    CHECK(f.st.pen.kind == 2 && f.st.pen.freeform && f.st.pen.draft.size() == 3);
    mapview::PenExit(f.st);
    CHECK(!f.st.pendingPen && f.st.pen.kind == 0);
    // a rectangle with two corners on the same spot is refused with a reason, nothing planted
    }
    {
    Rig t; StartPen(t, "New pad##pen2");
    t.Click(0, t.Px(5, 8)); t.Click(0, t.Px(5, 8));
    CHECK(Planted(t) == nullptr && t.st.pen.kind == 2 && t.st.pen.draft.size() == 1 && !t.st.pen.note.empty());
    // Esc drops the corner, a second Esc leaves the tool
    t.Cancel(); CHECK(t.st.pen.draft.empty() && t.st.pen.kind == 2);
    t.Cancel(); CHECK(t.st.pen.kind == 0);
    // View leaves the drawing tool, Edit restores the drawing choices
    }
    {
    Rig u; StartPen(u, "New pad##pen2");
    CHECK(u.Button("View") && u.st.pen.kind == 0);
    CHECK(u.Button("Edit"));
    CHECK(u.Button("New road##pen1") && u.st.pen.kind == 1);
    CHECK(u.Button("Edit"));
    CHECK(u.Button("New pad##pen2") && u.st.pen.kind == 2);
    CHECK(u.Button("Edit") && u.st.edit && u.st.pen.kind == 0);       // EDIT and the drawing tools do not run together
    }
}
static void TestIndependentPages() {
    Rig r; r.st.edit = true;
    independent::Project project;
    for (int i = 0; i < 9; ++i) {
        auto& road = project.Create(i == 8 ? 65 : i, false);
        road.pts = {{0, i * 10., 10, 1, project.nextId++}, {40, i * 10., 11, 2, project.nextId++}};
    }
    r.d = independent::Design(project);
    r.in.independent = true;
    r.in.project = &project;
    r.Left();
    CHECK(r.st.legend.size() == 8 && !r.st.legend.contains(65));
    const double scale = r.st.ppm;
    r.Move({r.st.legendHead.x + 8, r.st.legendHead.y + 5});
    ImGui::GetIO().AddMouseWheelEvent(0, -1);
    r.Frame(2);
    CHECK(r.st.legendPage == 1 && r.st.ppm == scale && r.st.legend.size() == 1);
    CHECK(r.st.legend.contains(65) && r.st.legendTotal == 18);
    CHECK(mapview::SlotName(&r.d, 65) == "R09");
    const auto row = r.st.legend.at(65);
    r.Clear();
    r.Click(0, {row.x + 8, (row.y + row.w)/2});
    CHECK(r.Count(MapEvent::World) == 1 && r.log.back().area == 65);
    CHECK(OpenColourMenu(r, 65));
    CHECK(PressIn(r, Popup(), "Lock R09 (stops edits)##dmL"));
    CHECK(r.Count(MapEvent::LockColour) == 1 && r.log.back().elementId == 9);
    r.in.projectLocks.Set(65);
    r.Frame(2);
    CHECK(r.in.Locked(65) && !r.in.Locked(1));
    CHECK(OpenColourMenu(r, 65));
    CHECK(PressIn(r, Popup(), "Unlock R09##dmL"));
    CHECK(r.Count(MapEvent::LockColour) == 2);
    r.st.mapHide.Toggle(65);
    CHECK(!r.st.mapHide.Has(1) && r.st.mapHide.Has(65));
    r.st.Reset();
    CHECK(r.st.legendPage == 0 && !r.st.mapHide.Has(65));
}

// Only the host is offered a copy of a guest's element, after a prompt that asks for the owner's agreement.
static void TestAdoptSharedElement() {
    using E=MapEvent;
    Rig r; r.st.edit=true;
    independent::Project project;
    project.Create(0,false).pts={{0,0,10,0,1},{40,0,11,0,2}};
    project.nextId=3;
    r.d=independent::Design(project);
    stake::Feature shared=r.d.f[0];
    shared.area=300001; shared.elementId=3*stake::kCrewIds+4; shared.name=shared.Code()+" Road"; // player 2's R04
    for (auto& q:shared.pts) { q.z+=20; q.id+=3*stake::kCrewIds; }
    r.d.f.push_back(shared);
    r.in.independent=true; r.in.project=&project;
    r.Left();
    const char *copy="Copy to my project...##dmAd", *yes="The owner agreed. Copy it##dmAy", *no="Cancel copy##dmAn";
    // A guest sees no such action.
    CHECK(OpenColourMenu(r,300001) && !PressIn(r,Popup(),copy));
    CHECK(!r.Count(E::PreviewAdoptElement));
    r.Click(0,r.Mid());
    const char* block="Ask the owner to allow you to edit in Multiplayer before copying.";
    r.in.adoptBlock=[&](int area){ CHECK(area==300001); return block; };
    r.Frame(2);
    CHECK(OpenColourMenu(r,0) && !PressIn(r,Popup(),copy)); // my own element
    r.Click(0,r.Mid());
    CHECK(OpenColourMenu(r,300001));
    PressIn(r,Popup(),copy);                                // no permission: disabled
    CHECK(!r.Count(E::PreviewAdoptElement));
    block=nullptr;
    r.Frame(2);
    if (!Popup()) CHECK(OpenColourMenu(r,300001));
    CHECK(PressIn(r,Popup(),copy) && Popup());
    CHECK(r.Count(E::PreviewAdoptElement)==1 && r.log.back().elementId==shared.elementId && r.log.back().area==300001);
    CHECK(!r.Count(E::AdoptElement) && !r.st.adoptElement); // the host's own checks open the prompt
    r.st.adoptElement=shared.elementId;
    std::string text;
    r.Frame(2,&text);
    for (char& ch:text) if (ch=='\r' || ch=='\n') ch=' '; // the prompt wraps
    for (size_t i; (i=text.find("  "))!=std::string::npos;) text.erase(i,1);
    CHECK(text.find("Ask P2 first.")!=std::string::npos && text.find("can't tell if they locked")!=std::string::npos);
    CHECK(PressIn(r,Popup(),no) && Popup() && !r.st.adoptElement && !r.Count(E::AdoptElement));
    // Closing the menu withdraws the prompt too.
    r.st.adoptElement=shared.elementId; r.Frame(2);
    r.Click(0,r.Mid()); r.Frame(2);
    CHECK(!Popup() && !r.st.adoptElement);
    CHECK(OpenColourMenu(r,300001));
    r.st.adoptElement=shared.elementId; r.Frame(2);
    CHECK(PressIn(r,Popup(),yes));
    CHECK(r.Count(E::AdoptElement)==1 && r.log.back().elementId==shared.elementId && r.log.back().area==300001);
    CHECK(!mapview::AllowedInView(E::PreviewAdoptElement) && !mapview::AllowedInView(E::AdoptElement));
    r.Frame(2);
    CHECK(!Popup() && !r.st.adoptElement);
}

static void TestIndependentOverlap() {
    Rig r;
    r.in.independent=true;
    r.in.selected=size_t(-1);
    r.d.f[0].elementId=1;
    r.d.f[1].elementId=2;
    r.d.f[1].pts[1]={40,0,12.1,2,5};
    r.d.f.push_back({"P03 Yard",true,{{40,0,12,1,6}},2});
    r.d.f.back().elementId=3;
    r.d.f.push_back({"R04 Nearby",false,{{40.001,0,12,1,7}},3});
    r.d.f.back().elementId=4;
    r.Left();
    auto pick=[&](int index) {
        r.Clear();
        size_t fi=0, pi=0;
        CHECK(r.d.At(index,&fi,&pi));
        const auto& f=r.d.f[fi];
        const auto& q=f.pts[pi];
        r.Click(0,r.Px(40,0));
        CHECK(Popup() && !r.Count(MapEvent::Select));
        char line[128];
        snprintf(line,sizeof line,"%s point %d   %.2f %s##%u",f.Code().c_str(),q.n,
                 readout::Length(q.y),readout::Unit(),q.id);
        CHECK(PressIn(r,Popup(),line));
        CHECK(r.in.selected==size_t(index) && r.Count(MapEvent::Select)==1 && !r.Count(MapEvent::Move));
    };
    pick(2); pick(4); pick(5); pick(6); pick(4); pick(2);
    r.st.edit=true;
    r.st.mapHide.Set(1,true);
    r.Frame(2);
    pick(5);
    CHECK(r.st.overlap.size()==3);
    r.st.mapHide.Set(1,false);
    r.Frame(2);
    pick(4);
    r.Clear();
    r.Drag(0,r.Px(40,0),r.Px(42,8));
    CHECK(r.Count(MapEvent::Move)==1 && r.log.back().stake==4 && !r.Count(MapEvent::Select));
    r.in.independent=false;
    r.Frame(2);
    r.Clear();
    r.Click(0,r.Px(40,0));
    CHECK(r.in.selected==2 && r.Count(MapEvent::Select)==1);
}

static void TestContinueAndRowActions() {
    using E=MapEvent;
    independent::Editor editor;
    auto& project=editor.project;
    auto& road=project.Create(0,false);
    road.pts={{0,0,10,1,1},{40,0,10,2,2,18},{40,40,10,3,3}};
    project.nextId=4;
    const auto trunk=road.pts;
    independent::Options opt;
    auto ref=selection::StickRef{0,1};
    auto apply=[&](const E& e) {
        std::string why;
        const bool ok=editor.Apply(independent::Design(project),e,ref,opt,30,
            [](const auto&,auto&){return true;},why);
        if (!ok) fprintf(stderr,"Continuation fixture: %s\n",why.c_str());
        return ok;
    };
    const auto from=independent::ContinueAt(project,1,2,0,40,0,opt,true);
    CHECK(from.error.empty() && from.branch && from.moved);
    const auto segment=independent::ContinueAt(project,1,1,2,15,0,opt,true);
    CHECK(segment.error.empty() && segment.branch && Near(segment.start.x,15) && Near(segment.start.z,0));
    E e{E::ContinueRoad};
    e.area=0; e.elementId=1; e.refs={{0,2}}; e.x=40; e.road=true;
    e.pts={{from.start.x,from.start.z,from.start.y},{55,-20,10}};
    if (!apply(e)) { CHECK(false); return; }
    CHECK(project.features.size()==2 && project.forks.size()==1 && project.forks[0].surfaceAnchor);
    CHECK(project.features[0].elementId==1 && project.features[0].pts.size()==3 &&
          project.features[0].pts[1].x==trunk[1].x && project.features[0].pts[1].id==trunk[1].id);
    independent::Project loaded;
    CHECK(independent::Decode(independent::Encode(project),&loaded) && loaded.forks[0].surfaceAnchor);
    const auto branchId=project.features[1].elementId;
    CHECK(apply(E{E::Undo}) && project.features.size()==1 && project.forks.empty());
    CHECK(apply(E{E::Redo}) && project.features[1].elementId==branchId);
    e.refs={{0,1}}; e.x=0; e.road=false; e.pts={{0,0,10},{-12,2,10}};
    CHECK(apply(e) && project.features.size()==2 && project.features[0].pts[1].id==1);
    E colour{E::RecolourElement}; colour.area=0; colour.elementId=1; colour.x=3;
    CHECK(apply(colour));
    colour.area=1; colour.elementId=branchId;
    CHECK(apply(colour));
    CHECK(independent::Encode(project).starts_with("SDPROJECT 11 ") &&
          independent::Decode(independent::Encode(project),&loaded) &&
          loaded.features[0].displayColour==3 && loaded.features[1].displayColour==3);
    Rig r; r.st.edit = true;
    r.d=independent::Design(project);
    r.in.independent=r.in.canSwitchSource=r.in.fromSticks=true;
    r.in.project=&project;
    r.Left();
    r.in.selected=0;
    CHECK(OpenColourMenu(r,1));
    CHECK(PressIn(r,Popup(),"Bake roadway to game pad"));
    CHECK(!r.Count(E::PreviewGameBake));
    r.Click(0,r.Mid());
    project.forks.clear();
    r.d=independent::Design(project);
    r.in.selected=0;
    r.Frame(2);
    CHECK(OpenColourMenu(r,1));
    CHECK(PressIn(r,Popup(),"Bake roadway to game pad"));
    CHECK(!r.log.empty() && r.log.back().kind==E::PreviewGameBake && r.log.back().elementId==branchId && r.in.selected==0);
    CHECK(OpenColourMenu(r,1));
    CHECK(PressIn(r,Popup(),"Delete element..."));
    CHECK(!r.Count(E::Clear));
    CHECK(PressIn(r,Popup(),"Confirm delete this element"));
    CHECK(r.log.back().kind==E::Clear && r.log.back().elementId==branchId);
    CHECK(OpenColourMenu(r,1));
    CHECK(PressIn(r,Popup(),"Move entire element"));
    CHECK(r.st.edit && r.st.multi.size()==2 && r.st.multi.front().area==1 && r.st.multi.back().area==1);
    r.in.selected=0;
    r.Clear();
    CHECK(r.Button("###elements"));
    const auto* list=Popup();
    CHECK(list && !list->DC.ChildWindows.empty());
    if (!list || list->DC.ChildWindows.empty()) return;
    const auto* rows=list->DC.ChildWindows.front();
    const ImVec2 second{rows->WorkRect.Min.x+30,rows->WorkRect.Min.y+rows->ContentSize.y*.75f};
    r.Click(0,second);
    CHECK(Popup()==list && r.log.size()==1 && r.log.back().kind==E::Select && r.log.back().stake!=0);
    CHECK(!r.st.follow && Near(r.st.cx, r.d.f[1].pts.front().x) && Near(r.st.cz, r.d.f[1].pts.front().z));
    r.Clear();
    r.in.selected=0;
    r.Click(1,second);
    CHECK(GImGui->OpenPopupStack.Size==2);
    CHECK(PressIn(r,GImGui->OpenPopupStack.back().Window,"Bake roadway to game pad"));
    CHECK(GImGui->OpenPopupStack.Size==0);
    CHECK(r.Count(E::PreviewGameBake)==1 && r.log.back().elementId==branchId && r.in.selected==0);

    // Guest right-clicks R01 in Elements while the matching game colour is locked.
    r.in.isMultiplayer=true; r.in.syncPlayer=2; r.in.locked=1;
    r.Frame(2); r.st.edit=true; r.Clear();
    CHECK(r.Button("###elements"));
    const auto* guestList=Popup();
    CHECK(guestList && !guestList->DC.ChildWindows.empty());
    if (!guestList || guestList->DC.ChildWindows.empty()) return;
    const auto* guestRows=guestList->DC.ChildWindows.front();
    r.Click(1,{guestRows->WorkRect.Min.x+30,guestRows->WorkRect.Min.y+guestRows->ContentSize.y*.25f});
    CHECK(GImGui->OpenPopupStack.Size==2);
    if (GImGui->OpenPopupStack.Size!=2) return;
    CHECK(PressIn(r,GImGui->OpenPopupStack.back().Window,"Bake roadway to game pad"));
    CHECK(r.Count(E::PreviewGameBake)==1 && r.log.back().elementId==project.features[0].elementId);
}

static void TestIndependentSnaps() {
    // SDE-11: the first Shift+click can be slightly off the trunk point. Even
    // if its centreline is closer, start a draft, never insert into the trunk.
    for (double x : {20.0, 20.2, 21.0, 40.2}) {
        Rig r; r.in.independent = true; StartPen(r, "New road##pen1");
        const double anchor = x < 30 ? 20 : 40, height = x < 30 ? 11 : 12;
        r.Shift(true); r.Move(r.Px(x, 0));
        CHECK(r.st.pen.ok && r.st.pen.place.x == anchor && r.st.pen.place.z == 0 && r.st.pen.place.y == height);
        r.Click(0, r.Px(x, 0)); r.Shift(false);
        CHECK(r.log.empty() && r.st.pen.kind == 1 && r.st.pen.draft.size() == 1);
        r.Click(0, r.Px(anchor, -15)); r.Press(ImGuiKey_Enter);
        const auto* e = Planted(r);
        CHECK(r.log.size() == 1 && e && e->area == 2 && e->road && e->pts.size() == 2 &&
              e->pts[0].x == anchor && e->pts[0].z == 0 && e->pts[0].y == height);
    }
    for (double x : {10.0, 9.96, 10.2}) {
        Rig r; r.in.independent = true;
        // The cursor can be closer to Blue's centreline than to Red's midpoint.
        if (x > 10) for (auto& p : r.d.f[1].pts) p.z = 0.1;
        StartPen(r, "New road##pen1");
        const auto cursor = r.Px(x, x > 10 ? 0.1 : 0);
        r.Shift(true); r.Move(cursor);
        CHECK(r.st.pen.ok && r.st.pen.cands.at(r.st.pen.picked).kind == dtools::SnapKind::Midpoint);
        r.Click(0, cursor); r.Shift(false);
        const auto* e = Planted(r);
        CHECK(e && e->area == 0 && e->value == "insert" && e->pts.size() == 1);
        CHECK(e && e->pts.size() == 1 && e->pts[0].x == 10 && e->pts[0].z == 0 && e->pts[0].y == 10.5);
    }
    for (const bool road : {false, true}) {
        Rig r; r.in.independent = true; StartPen(r, road ? "New road##pen1" : "New pad##pen2");
        r.Move(r.Px(40.2, 0));
        CHECK(r.st.pen.ok && r.st.pen.place.x == 40 && r.st.pen.place.z == 0 && r.st.pen.place.y == 12);
        r.Click(0, r.Px(40.2, 0));
        r.Click(0, r.Px(50, 10));
        if (road) r.Press(ImGuiKey_Enter);
        const auto* e = Planted(r);
        CHECK(e && e->area == 2 && e->road == road && !e->pts.empty() &&
              e->pts.front().x == 40 && e->pts.front().z == 0 && e->pts.front().y == 12);
    }
    Rig r; r.in.independent = true; r.st.edit = true; r.Left();
    r.Shift(true); r.Drag(0, r.Px(20, 0), r.Px(39.5, 20)); r.Shift(false);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Move && r.log[0].stake == 1 &&
          r.log[0].x == 40 && r.log[0].z == 20 && r.log[0].y == 9);
    r.Clear(); r.st.placeStick = true; r.st.addColour = 2; r.Frame();
    r.Shift(true); r.Click(0, r.Px(40, 20)); r.Shift(false);
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Add && r.log[0].area == 2 &&
          r.log[0].x == 40 && r.log[0].z == 20 && r.log[0].y == 9);
    r.Clear(); r.st.mapHide = 1u << 1; r.Frame();
    r.Shift(true); r.Click(0, r.Px(40, 20)); r.Shift(false);
    CHECK(!r.Count(MapEvent::Add));
    r.st.placeStick = false; r.st.mapHide = 0; r.in.selected = 4;
    r.d.f[1].pts[1].z = 0; r.Frame(); r.Clear();
    r.Drag(0, r.Px(40, 0), r.Px(42, 8));
    CHECK(r.log.size() == 1 && r.log[0].kind == MapEvent::Move && r.log[0].stake == 4);
}

static void TestNativeRoadPreview() {
    Rig r;
    StartPen(r, "New road##pen1");
    auto& pen = r.st.pen;
    // Flower Hill Pass 5, survey 226. The west side was open in the
    // drawing, but the native chain 3 0 1 2 leaves the north side open.
    pen.draft = {{18.01727867126465,156.01287841796875,9.62}, {106.09590911865234,156.01287841796875,9.62},
                 {106.09590911865234,114.080078125,9.62}, {18.01727867126465,114.080078125,9.62}};
    r.Frame();
    CHECK(pen.finishRoad.order == std::vector<size_t>({3,0,1,2}));
    CHECK(pen.finishRoad.relinked && pen.finishRoad.Linked(3,0) && !pen.finishRoad.Linked(2,3));
    CHECK(Near(pen.finishRoad.Length(), 171.9442));
    pen.reqReverse = true; r.Frame();
    CHECK(pen.finishRoad.order == std::vector<size_t>({0,3,2,1}));
    CHECK(pen.finishRoad.relinked && Near(pen.finishRoad.Length(), 171.9442));
    pen.reqReverse = true; r.Frame();
    r.Press(ImGuiKey_Enter);
    const auto* event = Planted(r);
    CHECK(event && event->value == "4 points, 171.9 m" && event->pts.size() == 4);
    CHECK(event && event->pts.front().z > 156 && event->pts.back().z < 115);
    CHECK(r.Count(MapEvent::PlantMany) == 1);

    StartPen(r, "New road##pen1");
    pen.snap = false;
    pen.draft = {{35,10,7}, {25,10,7}, {15,10,7}};
    r.Frame();
    CHECK(!pen.finishRoad.relinked && pen.finishRoad.order == std::vector<size_t>({2,1,0}));
    // A point between the first two sticks adds two links. A hover must
    // leave the Finish path alone until the click.
    r.Move(r.Px(30,10));
    CHECK(pen.nextRoad.relinked && pen.nextRoad.Linked(3,0) && pen.nextRoad.Linked(3,1));
    CHECK(pen.finishRoad.Linked(0,1) && pen.draft.size() == 3);
    r.Click(0, r.Px(30,10));
    CHECK(pen.finishRoad.relinked && !pen.finishRoad.Linked(0,1));
    r.Press(ImGuiKey_Backspace);
    CHECK(pen.draft.size() == 3 && !pen.finishRoad.relinked);

    // Ctrl+click on the new west edge takes the height of that link.
    pen.draft = {{5,18,10}, {35,18,11}, {35,4,12}, {5,4,14}};
    r.Ctrl(true); r.Move(r.Px(6,11));
    CHECK(pen.finishRoad.Linked(3,0) && pen.ok && Near(pen.place.x,5) && Near(pen.place.y,12,0.1));
    r.Click(0,r.Px(6,11)); r.Ctrl(false);
    CHECK(pen.draft.size() == 5 && Near(pen.draft[3].x,5) && Near(pen.draft[3].y,12,0.1));

    // Continue Blue, including its existing links. A move at the same
    // point count must invalidate the preview.
    pen.colour = 1; pen.draft = {{20,20,9}}; r.Frame();
    CHECK(pen.target.extend && pen.finishRoad.order == std::vector<size_t>({0,2,1}));
    CHECK(pen.finishRoad.relinked && Near(pen.finishRoad.Length(), 40));
    r.d.f[1].pts[1].x = 10; r.Frame();
    CHECK(!pen.finishRoad.relinked && Near(pen.finishRoad.Length(), 20));
    r.in.manualPaths = 2;
    CHECK(!mapview::AutoRoad(pen,r.in));
    r.in.manualPaths = 0; r.in.independent = true;
    CHECK(!mapview::AutoRoad(pen,r.in));
    r.in.independent = false; pen.kind = 2;
    CHECK(!mapview::AutoRoad(pen,r.in));
}

static void TestPenPendingLifecycle() {
    Rig r; r.d = {}; r.in.independent = true;
    auto finish = [&] {
        r.st.events.clear(); mapview::PenStart(r.st,1);
        r.st.pen.draft = {{0,0,10},{10,0,10},{20,0,10}};
        mapview::PenIn input; input.enter = true;
        mapview::PenUpdate(r.st,r.in,input);
        return r.st.events.empty() ? MapEvent{} : r.st.events.back();
    };
    auto event = finish();
    independent::Editor editor; independent::Options options; independent::Ref selected; std::string error;
    CHECK(event.penFinish && !editor.Apply(independent::Design(editor.project),event,selected,options,20,
        [](const independent::Project&, std::string& why) { why = "disk full"; return false; },error));
    CHECK(error == "disk full" && editor.project.features.empty() && editor.undo.empty());
    mapview::PenFinishResult(r.st,event.penFinish,true);
    CHECK(r.st.pen.kind == 1 && r.st.pen.draft.size() == 3);
    mapview::PenExit(r.st);
    event = finish(); mapview::LeaveEdit(r.st); mapview::PenFinishResult(r.st,event.penFinish,true);
    CHECK(r.st.pen.kind == 0 && !r.st.pendingPen);
    event = finish(); r.st.Reset(); mapview::PenFinishResult(r.st,event.penFinish,true);
    CHECK(r.st.pen.kind == 0 && !r.st.pendingPen);
}

static void TestPenRoad() {
    // A parallel snap can be off the mouse by a few centimetres. After accepting
    // it the next preview is Free, so its invalid "next" leg is not length zero.
    {
    Rig r;
    mapview::PenStart(r.st, 1);
    auto& pen = r.st.pen;
    mapview::PenIn pi;
    pi.cursor = pi.click = true; pi.reach = 0.52; pi.cx = 5; pi.cz = 8;
    const auto update = [&] { mapview::PenUpdate(r.st, r.in, pi); };
    update();
    pi.cx = 15.5; pi.cz = 8.11; update();
    CHECK(pen.draft.size() == 2 && Near(pen.draft.back().z, 8));
    pi.click = false; update(); update();
    CHECK(!pen.ok && Near(pen.place.z, 8.11) && AtDraftTip(pen));
    // With ME active the idle player moves by fractions of a millimetre.
    // The pointer has not left the accepted snap.
    pi.cx += 0.00000016; pi.cz -= 0.00000044; update();
    CHECK(AtDraftTip(pen) && !pen.ok && pen.draft.size() == 2);
    pi.cx = 15.5; pi.cz = 8.11;
    pi.cz += 0.18; update();
    CHECK(!pen.ok && !AtDraftTip(pen));
    pi.click = true; update();
    CHECK(pen.draft.size() == 2 && pen.note.find("0.29 m") != std::string::npos);
    pi.cz = 8.11; pi.click = false; update();
    CHECK(!AtDraftTip(pen)); // returning to the same place after movement
    pi.cx = 25; pi.click = true; update();
    CHECK(pen.draft.size() == 3 && pen.note.empty());
    pi.click = false; update();
    CHECK(AtDraftTip(pen));
    pi.click = true; update();
    CHECK(pen.draft.size() == 3 && !pen.note.empty() && !AtDraftTip(pen));
    pi.click = false; pi.back = true; update();
    CHECK(pen.draft.size() == 2 && !AtDraftTip(pen));
    }
    // click points, Enter plants one road of them
    {
    Rig r; StartPen(r, "New road##pen1");
    CHECK(r.st.pen.kind == 1 && r.st.pen.target.area == 2);
    r.Click(0, r.Px(5, 8)); r.Click(0, r.Px(15, 11)); r.Click(0, r.Px(25, 8));
    CHECK(r.st.pen.draft.size() == 3 && Planted(r) == nullptr);
    r.Frame(2);
    CHECK(AtDraftTip(r.st.pen));
    r.Press(ImGuiKey_Enter);
    const MapEvent* e = Planted(r);
    CHECK(e && r.Count(MapEvent::PlantMany) == 1 && e->area == 2 && e->road && e->pts.size() == 3 && e->name == "New Yellow road (3)");
    CHECK(e && Near(e->pts[1].x, 15, 0.3) && Near(e->pts[1].z, 11, 0.3) && Near(e->pts[1].y, 5 + 0.1 * e->pts[1].x, 0.05));
    CHECK(r.st.pen.kind == 0);
    if (e) mapview::PenFinishResult(r.st,e->penFinish,true);
    CHECK(r.st.pen.kind == 1 && r.st.pen.draft.size() == 3);
    mapview::LeaveEdit(r.st);
    CHECK(r.st.pen.kind == 0 && !r.st.pendingPen);
    // double-click on the last point finishes (without a fourth point)
    }
    {
    Rig d; StartPen(d, "New road##pen1");
    d.Click(0, d.Px(5, 8)); d.Click(0, d.Px(15, 10)); d.Click(0, d.Px(25, 9)); d.Click(0, d.Px(25, 9));
    const MapEvent* e = Planted(d);
    CHECK(e && e->pts.size() == 3 && e->road);
    // a single point cannot be a road: refused, the tool stays
    }
    {
    Rig o; StartPen(o, "New road##pen1");
    o.Click(0, o.Px(5, 8)); o.Press(ImGuiKey_Enter);
    CHECK(Planted(o) == nullptr && o.st.pen.kind == 1 && o.st.pen.note.find("2 points") != std::string::npos);
    // Esc cancels the drawing (nothing planted), again leaves the tool
    }
    {
    Rig c; StartPen(c, "New road##pen1");
    c.Click(0, c.Px(5, 8)); c.Click(0, c.Px(15, 10));
    c.Cancel();
    CHECK(Planted(c) == nullptr && c.st.pen.draft.empty() && c.st.pen.kind == 1);
    c.Cancel(); CHECK(c.st.pen.kind == 0 && Planted(c) == nullptr);
    // Backspace takes the last point back; a right-click cancels the drawing and leaves the tool (CAD style)
    }
    {
    Rig b; StartPen(b, "New road##pen1");
    b.Click(0, b.Px(5, 8)); b.Click(0, b.Px(15, 10)); b.Click(0, b.Px(25, 9));
    b.Press(ImGuiKey_Backspace); CHECK(b.st.pen.draft.size() == 2);
    b.Click(1, b.Px(30, 9)); CHECK(b.st.pen.kind == 0 && b.st.pen.draft.empty() && Planted(b) == nullptr && b.log.empty());
    b.st.vehicle = true; StartPen(b, "New pad##pen2");   // ... with VEHICLE on it does not pin the vehicle either
    b.Click(1, b.Px(30, 9)); CHECK(b.st.pen.kind == 0 && !b.st.vPinned && b.log.empty());
    // the other gestures are off while drawing: a click on a stick does not select it
    }
    {
    Rig k; StartPen(k, "New road##pen1");
    k.Click(0, k.Px(20, 0));
    CHECK(k.Count(MapEvent::Select) == 0);
    // the colour override: Blue is a road in use, so the new points continue it from its last stick
    }
    {
    Rig v; StartPen(v, "New road##pen1");
    v.st.pen.colour = 1; v.Frame();
    CHECK(v.st.pen.target.area == 1 && v.st.pen.target.extend);
    v.Click(0, v.Px(55, 20)); v.Click(0, v.Px(55, 12)); v.Press(ImGuiKey_Enter);
    const MapEvent* e = Planted(v);
    CHECK(e && e->area == 1 && e->road && e->pts.size() == 2 && e->name == "Extend Blue road (2)");
    // a parallel copy of the selected road, to its left (north of an eastward road)
    }
    {
    Rig p; p.Left(); CHECK(p.Button("Edit") && p.Button("New road##pen1")); p.Frame(2); p.Clear();
    p.in.selected = 0; p.Frame(2);
    CHECK(p.Button("Precision##ppr") && p.Button("Offset left##pol"));
    const MapEvent* e = Planted(p);
    CHECK(e && e->area == 2 && e->road && e->pts.size() == 3 && Near(e->pts[0].z, -6) && Near(e->pts[2].x, 40) && Near(e->pts[1].y, 11) && e->value.find("left") != std::string::npos);
    CHECK(p.st.pen.kind == 0);
    // Shift+click on a road segment puts one point on it (the colour of that road)
    }
    {
    Rig q; StartPen(q, "New road##pen1");
    q.Shift(true); q.Click(0, q.Px(10, 1)); q.Shift(false);
    const MapEvent* e = Planted(q);
    CHECK(e && e->area == 0 && e->pts.size() == 1 && e->value == "insert" && Near(e->pts[0].x, 10, 0.3) && Near(e->pts[0].z, 0) && Near(e->pts[0].y, 10.5, 0.1));
    // Ctrl+click puts a point on the drawing itself
    }
    {
    Rig i; StartPen(i, "New road##pen1");
    i.Click(0, i.Px(5, 8)); i.Click(0, i.Px(25, 8));
    i.Ctrl(true); i.Click(0, i.Px(15, 9)); i.Ctrl(false);
    CHECK(i.st.pen.draft.size() == 3 && Near(i.st.pen.draft[1].x, 15, 0.3) && Near(i.st.pen.draft[1].z, i.st.pen.draft[0].z, 0.5));
    }
}
static void TestPenSnaps() {
    {
    Rig r; StartPen(r, "New road##pen1");
    r.Click(0, r.Px(5, 8));                               // free (no feature within reach)
    CHECK(r.st.pen.draft.size() == 1 && Near(r.st.pen.draft[0].z, 8, 0.2));
    // the cursor near the red centreline: the candidates are the centreline, then the plain cursor point
    r.Move(r.Px(14, 1.5));
    const mapview::Pen& pen = r.st.pen;
    CHECK(pen.cands.size() == 2 && pen.cands[0].kind == dtools::SnapKind::Centreline && pen.cands[1].kind == dtools::SnapKind::Free);
    CHECK(pen.picked == 0 && pen.ok && Near(pen.place.z, 0, 1e-6) && Near(pen.place.y, 10.7, 0.1) && Near(pen.cands[0].angleDeg, 41.6, 1.5));
    // Tab picks the next one: the cursor point; again wraps
    r.Press(ImGuiKey_Tab);
    CHECK(pen.picked == 1 && pen.cands[size_t(pen.picked)].kind == dtools::SnapKind::Free && Near(pen.place.z, 1.5, 0.2));
    r.Press(ImGuiKey_Tab);
    CHECK(pen.picked == 0);
    r.Press(ImGuiKey_Tab); r.Press(ImGuiKey_Tab);          // 0 -> 1 -> 0 (two more)
    CHECK(pen.picked == 0);
    // moving the cursor starts again from the best
    r.Press(ImGuiKey_Tab); CHECK(pen.picked == 1);
    r.Move(r.Px(26, 2.0)); CHECK(pen.picked == 0);
    // Alt holds snapping off: only the cursor point
    r.Alt(true);
    CHECK(pen.cands.size() == 1 && pen.cands[0].kind == dtools::SnapKind::Free);
    r.Alt(false);
    CHECK(pen.cands.size() >= 2);
    // the snap button too
    CHECK(r.Button("Snap##psn") && !r.st.pen.snap);
    r.Move(r.Px(14, 1.5));
    CHECK(pen.cands.size() == 1);
    CHECK(r.Button("Snap##psn") && r.st.pen.snap);
    // a click takes the picked candidate: the point lands on the road, at its height
    r.Move(r.Px(14, 1.5));
    r.Click(0, r.Px(14, 1.5));
    CHECK(r.st.pen.draft.size() == 2 && Near(r.st.pen.draft[1].z, 0, 1e-6) && Near(r.st.pen.draft[1].y, 10 + (r.st.pen.draft[1].x) / 20, 0.01));
    // the grid: 5 m cells
    }
    {
    Rig g; StartPen(g, "New road##pen1");
    CHECK(g.Button("Grid off##pgr") && g.st.pen.gridIdx == 1);
    g.st.pen.gridIdx = 3; g.Frame();
    g.Move(g.Px(11, 9));
    CHECK(g.st.pen.cands[0].kind == dtools::SnapKind::Grid && Near(g.st.pen.place.x, 10) && Near(g.st.pen.place.z, 10));
    }
}
static void TestPenBlocked() {
    // continue Red (a road in use): a join back onto Red's own centreline is the same colour: refused with the reason, no point added
    {
    Rig r; StartPen(r, "New road##pen1");
    r.st.pen.colour = 0; r.Frame();
    CHECK(r.st.pen.target.area == 0 && r.st.pen.target.extend);
    r.Move(r.Px(25, 1.5));
    const mapview::Pen& pen = r.st.pen;
    int ci = -1;
    for (size_t i = 0; i < pen.cands.size(); i++) if (pen.cands[i].kind == dtools::SnapKind::Centreline) ci = int(i);
    CHECK(ci >= 0 && !pen.cands[size_t(ci)].valid && pen.cands[size_t(ci)].why.find("Same colour (Red)") == 0);
    for (int n = 0; n < 5 && pen.picked != ci; n++) r.Press(ImGuiKey_Tab);       // Tab to it
    CHECK(pen.picked == ci && !pen.ok && pen.why.find("Same colour (Red)") == 0);
    r.Click(0, r.Px(25, 1.5));
    CHECK(pen.draft.empty() && pen.note.find("Same colour") == 0);
    // with snapping held off a point right on a stick is refused for the 0.5 m gap
    }
    {
    Rig s; StartPen(s, "New road##pen1");
    s.Alt(true);
    s.Move(s.Px(20, 0)); CHECK(!s.st.pen.ok && s.st.pen.why.find("existing stick") != std::string::npos);
    s.Click(0, s.Px(20, 0));
    CHECK(s.st.pen.draft.empty());
    s.Alt(false);
    // ... but the snap to that stick keeps the gap by itself and is fine
    s.Move(s.Px(20, 0.3)); CHECK(s.st.pen.ok && s.st.pen.cands[0].kind == dtools::SnapKind::Stick && s.st.pen.cands[0].nudged);
    // all eight colours in use: a clear message, nothing can be drawn
    }
    {
    Rig f; f.Left();
    for (int a = 2; a < 8; a++) f.d.f.push_back({"x", false, {{double(a * 3), 50, 1, 1, 1}}, a});
    f.Frame();
    CHECK(f.Button("Edit") && f.Button("New road##pen1")); f.Frame(2); f.Clear();
    CHECK(f.st.pen.target.area < 0 && f.st.pen.colourWhy.find("All 8 colours are in use") == 0);
    f.Click(0, f.Px(5, 8));
    CHECK(f.st.pen.draft.empty() && f.st.pen.note.find("All 8") == 0 && Planted(f) == nullptr);
    // a locked colour is skipped: Yellow locked, so the next free one is Green
    }
    {
    Rig l; l.Left(); l.in.locked = 1u << 2; l.Frame();
    CHECK(l.Button("Edit") && l.Button("New pad##pen2")); l.Frame(2);
    CHECK(l.st.pen.target.area == 3);
    // the colour button cycles the eight; a pad cannot go in a used colour
    CHECK(l.Button("Colour: auto (Green)  v##pc"));
    CHECK(Popup() != nullptr && PressIn(l, Popup(), "Red      road, 3 sticks (in use)##pcr0"));
    l.Frame();
    CHECK(l.st.pen.colour == 0 && l.st.pen.target.area < 0 && !l.st.pen.colourWhy.empty());
    }
}

static void TestReadoutUnits() {
    using namespace mapview;
    CHECK(!readout::standard);
    readout::standard = true;
    CHECK(Near(readout::Length(0.3048), 1) && Near(readout::Length(-3.048), -10));
    CHECK(Near(readout::Small(2.54), 1) && Near(readout::Area(0.09290304), 1));
    CHECK(Near(readout::Speed(80.4672), 50) && MetricInput("50", true) == "80.4672");
    CHECK(MetricInput("-10") == "-3.048" && MetricInput("invalid").empty());
    CHECK(LengthField(19) == "62.34" && LengthField(0.2875, "%.1f") == "0.94");
    CHECK(MetricLengthInput("9.84", 3) == "3" && MetricLengthInput("656.17", 200) == "200");
    CHECK(MetricLengthInput("10.125", 3) == "3.0861");
    char text[48];
    CHECK(!strcmp(CutFill(-0.3048, text, sizeof text), "FILL 1.00"));
    CHECK(!strcmp(CutFill(0.3048, text, sizeof text), "CUT 1.00"));
    MapInput in; in.typed = "10";
    CHECK(HeightEntryValue(in) == "10_ ft");
    Pen pen;
    pen.draft.emplace_back();
    CHECK(PenEnterLock(pen, 0, "10") && Near(pen.locks.lengthM, 3.048));
    pen.locks.lengthM = 0.5;
    CHECK(PenEnterLock(pen, 0, "1.64") && pen.locks.lengthM == 0.5);
    CHECK(PenEnterLock(pen, 2, "-10") && Near(pen.locks.elevM, -3.048));
    CHECK(PenEnterLock(pen, 1, "5") && Near(pen.locks.gradePct, 5));
    readout::standard = false;
    CHECK(LengthField(19.12345) == "19.12345" && LengthField(0.2875, "%.1f") == "0.3");
    CHECK(!strcmp(CutFill(-0.3048, text, sizeof text), "FILL 0.30"));
    CHECK(HeightEntryValue(in) == "10_ m" && MetricInput("10") == "10");
}

static void TestSettingsSnapshot() {
    Rig r; r.st.settingsOpen = true;
    r.in.settings.roadHalfWidth = 8; r.in.settings.roadWidthM = 12;
    r.Frame();
    CHECK(r.in.settings.roadHalfWidth == 8 && r.in.settings.roadWidthM == 12);
    for (const auto& e : r.log) CHECK(e.kind != MapEvent::Setting);
    r.Frame(2);
    ImGuiWindow* panel = Named("##settings");
    CHECK(panel);
    if (!panel) return;
    auto choose = [&](const char* setting, const char* value) {
        r.Clear();
        const ImGuiID id = ImHashStr(value, 0, panel->GetID(setting));
        for (float y = panel->Pos.y + 4; y < panel->Pos.y + panel->Size.y; y += 8)
            for (float x = panel->Pos.x + 4; x < panel->Pos.x + std::min(530.f,panel->Size.x); x += 10) {
                r.Move({x, y});
                if (GImGui->HoveredId != id) continue;
                r.Click(0, {x, y});
                return r.Count(MapEvent::Setting)==1 && r.log.back().name==setting && r.log.back().value==value;
            }
        return false;
    };
    CHECK(PressIn(r,panel,"Tracking & Bucket Limiter"));
    r.Frame(3);
    CHECK(panel->Scroll.y==0 && choose("excavator limiter","soft"));
    r.in.settings.excavatorLimiter="soft";
    r.Frame(2);
    CHECK(choose("excavator limiter","hard"));
    CHECK(choose("excavator limiter","off"));
    CHECK(PressIn(r,panel,"Tracking & Bucket Limiter"));
    r.Frame(3);
    CHECK(PressIn(r,panel,"Units & HUD"));
    r.Frame(2);
    CHECK(choose("bank units","percent"));
    r.in.settings.bankUnits="percent"; r.Frame(2);
    CHECK(choose("bank units","degrees"));
    r.in.settings.bankUnits="degrees"; r.Frame(2);
    CHECK(choose("readout units","standard"));
    CHECK(choose("language","de"));
    l10n::language = settings_spec::LanguageIndex("de");
    r.in.settings.language = "de";
    std::string german;
    r.Frame(3, &german);
    CHECK(german.find("Sprache (Test)") != german.npos && german.find("Einheiten & HUD") != german.npos);
    CHECK(l10n::Format(l10n::SnapPointDetail, paper::fLabel, {"R03 {1} 25%", "2"}).text == "R03 {1} 25%, Punkt 2");
    CHECK(choose("language","en"));
    l10n::language = 0;
    r.in.settings.language = "en";
    r.Frame(2);
    CHECK(choose("language","zh-CN"));
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16);
    l10n::language = settings_spec::LanguageIndex("zh-CN");
    r.in.settings.language = "zh-CN";
    r.in.settings.readoutUnits = "standard";
    std::string text;
    r.Frame(3, &text);
    CHECK(text.find(l10n::Resolve(l10n::MapLanguage, nullptr).text) != std::string::npos);
    CHECK(choose("readout units","metric"));
    CHECK(PressIn(r,panel,"Units & HUD"));
    CHECK(PressIn(r,panel,"Tracking & Bucket Limiter"));
    r.in.settings.excavatorLimiter="hard";
    r.Frame(3);
    CHECK(choose("excavator limiter","soft"));
    CHECK(PressIn(r,panel,"Tracking & Bucket Limiter"));
    CHECK(PressIn(r,panel,"Units & HUD"));
    r.Frame(3);
    CHECK(PressIn(r,panel,"Units & HUD"));
    r.in.isMultiplayer = true; r.in.syncPlayer = 1; r.in.followingHost = true;
    CHECK(PressIn(r,panel,"Roads & Curves"));
    text.clear(); r.Frame(2, &text);
    const auto closeSnapshot = l10n::Resolve(l10n::FileStop, paper::fLabel);
    const auto sync = l10n::Resolve(l10n::FileAutoHeading, paper::fLabel);
    CHECK(text.find(closeSnapshot.text) != text.npos);
    r.in.autoSync = true;
    text.clear(); r.Frame(2, &text);
    CHECK(text.find(sync.text == l10n::FileAutoHeading.text[0] ? "Auto sync" : sync.text) != text.npos);
    CHECK(text.find(closeSnapshot.text) == text.npos);
    CHECK(PressIn(r,panel,"Roads & Curves"));
    CHECK(PressIn(r,panel,"Units & HUD"));
    r.Frame(3);
    CHECK(choose("language","en"));
    l10n::language = 0;
}

// DT-0447: the road menu targets the leg and spot under the pointer. Opening it selects and changes nothing.
// Another player's road offers no lock and no shelf, in any of its menus. It can still be previewed for a bake.
static void TestSharedMenus() {
    for (bool shared : {false, true}) {
        Rig r; r.in.independent = true; r.in.canSwitchSource = true; r.in.fromSticks = true; r.st.edit = true;
        r.d.f[0].elementId = shared ? 5 * stake::kCrewIds + 1 : 1;
        r.d.f[1].elementId = 2;
        if (shared) r.in.projectLocks.Set(0);
        r.Left();
        r.in.selected = 4; r.Frame(2); r.Clear();
        const std::string name = mapview::SlotName(&r.d, 0);
        const auto lock = [&](const char* id) { return "Lock " + name + " (stops edits)" + id; };
        const auto unlock = [&](const char* id) { return "Unlock " + name + id; };
        CHECK(OpenColourMenu(r, 0));
        CHECK(!PressIn(r, Popup(), unlock("##dmL").c_str()));
        if (!Popup()) CHECK(OpenColourMenu(r, 0));
        CHECK(r.HoverIn(Popup(), "Save road to shelf...##dmSR") == !shared);
        CHECK(PressIn(r, Popup(), lock("##dmL").c_str()) == !shared);
        CHECK(r.Count(MapEvent::LockColour) == size_t(!shared));
        if (Popup()) { r.Click(0, r.Px(-10, 40)); r.Frame(2); }
        r.Clear();
        r.Click(1, r.Px(40, 0)); r.Frame(2);
        CHECK(Popup() && !PressIn(r, Popup(), unlock("##cxL").c_str()));
        if (!Popup()) { r.Click(1, r.Px(40, 0)); r.Frame(2); }
        CHECK(PressIn(r, Popup(), lock("##cxL").c_str()) == !shared);
        CHECK(r.Count(MapEvent::LockColour) == size_t(!shared));
        if (Popup()) { r.Click(0, r.Px(-10, 40)); r.Frame(2); }
        r.Clear();
        r.Click(1, r.Px(12, 0)); r.Frame(2);
        CHECK(Popup() && !PressIn(r, Popup(), "Unlock road"));
        if (!Popup()) { r.Click(1, r.Px(12, 0)); r.Frame(2); }
        CHECK(PressIn(r, Popup(), "Preview bake...") && r.Count(MapEvent::PreviewGameBake) == 1 && !r.Count(MapEvent::LockColour));
    }
}
static void TestRoadMenu() {
    using E = MapEvent;
    for (bool project : {false, true}) {
        Rig r; r.in.independent = project; r.in.canSwitchSource = true; r.st.edit = true; r.Left();
        r.in.selected = 4; r.Frame(2); r.Clear();
        auto spot = [&] { return r.Px(12, 0); };         // between points 1 (0, 0) and 2 (20, 0), nearer 2
        auto open = [&] { r.Clear(); r.Click(1, spot()); r.Frame(2); return Popup() != nullptr; };
        auto close = [&] {
            if (Popup()) r.Click(0, Add(spot(), -60, 0)); // click outside the popup
            r.Frame(2); CHECK(!Popup());
        };
        CHECK(open() && r.log.empty() && r.in.selected == 4);
        CHECK(Same(r.st.segment, {{0,1},{0,2}}) && Near(r.st.branchT, .6, .02));
        for (const char* row : {"Edit segment", "Edit entire road", "Select entire road", "View profile here", "Insert point here", "Set width...",
                                "Save road to shelf...", "Preview bake..."})
            CHECK(r.HoverIn(Popup(), row));
        CHECK(r.log.empty());

        // Edit segment selects the nearer end and opens that leg.
        r.applySelect = false;
        CHECK(PressIn(r, Popup(), "Edit segment")); r.Frame(2);
        CHECK(r.in.selected == 4 && r.st.propGoal.point.Ok());
        r.applySelect = true;
        if (!r.log.empty()) r.in.selected = r.log.front().stake;
        r.Frame(2);
        CHECK(r.log.size() == 1 && r.Count(E::Select) == 1 && r.log[0].stake == 1);
        CHECK(r.st.panelOpen && r.st.propTab == mapview::PropTab::Segment && Same(r.st.propLeg, {{0,1},{0,2}}) && Near(r.st.propLegAt,.6,.02) && !r.st.propGoal.point.Ok());
        CHECK(open() && PressIn(r, Popup(), "Edit entire road")); r.Frame(2);
        CHECK(r.log.size() == r.Count(E::Select) && r.st.propTab == mapview::PropTab::Road);
        CHECK(open() && PressIn(r, Popup(), "Select entire road")); r.Frame(3);
        CHECK(r.log.size() == 1 && r.Count(E::Select) == 1 && r.st.multi.size() == r.d.f[0].pts.size());
        for (const auto& q : r.d.f[0].pts) CHECK(selection::Has(r.st.multi, {r.d.f[0].area, q.id}));
        r.st.multi.clear();
        CHECK(open() && PressIn(r, Popup(), "Set width...")); r.Frame(2);
        CHECK(r.log.size() == r.Count(E::Select) && r.st.propTab == mapview::PropTab::Segment);
        ImGui::ClearActiveID(); r.Frame(2);
        CHECK(open() && PressIn(r, Popup(), "Set crossfall...") == project); close();

        // The profile opens at the spot once its road is ready.
        CHECK(open() && PressIn(r, Popup(), "View profile here"));
        CHECK(r.log.size() == r.Count(E::Select) && r.st.profileOpen);
        const auto road = profile::Build(r.d.f[0], {}, {});
        r.in.profileRoad = &road; r.in.profileArea = 0; r.in.profileFeature = 0; r.Frame(2);
        CHECK(Near(r.st.sectionAt, 12, .2) && !r.st.profileGoal.point.Ok());
        r.st.profileOpen = false; r.in.profileRoad = nullptr; r.in.profileArea = -1; r.Left();

        // One insert request on the leg, as Shift+click makes. The host checks it again.
        CHECK(open() && PressIn(r, Popup(), "Insert point here") && r.log.size() == 1 && r.Count(E::PlantMany) == 1);
        if (r.Count(E::PlantMany)) {
            const auto& e = r.log.back();
            CHECK(e.value == "insert" && e.road && e.area == 0 && e.pts.size() == 1 && Near(e.pts[0].x, 12, .2) && Near(e.pts[0].z, 0) && Near(e.pts[0].y, 10.6, .02));
        }
        // Preview only. No menu row can confirm a bake.
        CHECK(open() && PressIn(r, Popup(), "Preview bake...") && r.log.size() == 1);
        CHECK(r.Count(project ? E::PreviewGameBake : E::BakeBank) == 1 && r.log.back().nativeBake == !project && !r.Count(E::ConfirmGameBake));
        CHECK(open() && PressIn(r, Popup(), "Preview section bake...") && r.log.size() == 1);
        CHECK(r.Count(project ? E::PreviewGameBake : E::BakeBank) == 1 && r.log.back().roadSection && Same(r.log.back().refs, {{0,1},{0,2}}));
        r.in.fromSticks = false;
        CHECK(open() && PressIn(r, Popup(), "Preview bake...") && r.log.empty());
        CHECK(PressIn(r, Popup(), "Preview section bake...") && r.log.empty()); close();
        r.in.fromSticks = true;
        CHECK(open() && PressIn(r, Popup(), "Save road to shelf...") && r.st.savedRoads.open && r.log.size() == r.Count(E::Select));
        r.st.savedRoads.open = false; r.Left();

        // A road that moved or was reordered under the open menu offers nothing.
        CHECK(open());
        r.d.f[0].pts[1].x += 1; r.Frame(2);
        for (const char* row : {"Edit segment", "Insert point here", project ? "Break link here" : "Break link here (same colour)"})
            CHECK(!PressIn(r, Popup(), row));
        r.d.f[0].pts[1].x -= 1; r.Frame(2);
        std::swap(r.d.f[0].pts[0], r.d.f[0].pts[1]); r.Frame(2);
        CHECK(!PressIn(r, Popup(), "Edit segment") && r.log.empty());
        std::swap(r.d.f[0].pts[0], r.d.f[0].pts[1]); close();

        // Locked: only Unlock works. View: inspect, change nothing.
        if (project) r.in.projectLocks.Set(0, true); else r.in.locked = 1u;
        CHECK(open());
        for (const char* row : {"Edit segment", "Edit entire road", "Select entire road", "View profile here", "Insert point here", "Set width...", "Preview bake...",
                                project ? "Break link here" : "Break link here (same colour)"})
            CHECK(PressIn(r, Popup(), row) && r.log.empty());
        CHECK(PressIn(r, Popup(), "Unlock road") && r.log.size() == 1 && r.Count(E::LockColour) == 1 && r.log[0].area == 0);
        if (project) r.in.projectLocks.Set(0, false); else r.in.locked = 0;
        close();
        r.st.edit = false; r.Left();
        CHECK(open());
        for (const char* row : {"Select entire road", "Insert point here", "Set width...", "Save road to shelf...", project ? "Break link here" : "Break link here (same colour)"})
            CHECK(PressIn(r, Popup(), row) && r.log.empty());
        CHECK(PressIn(r, Popup(), "Edit segment") && r.log.size() == 1 && r.Count(E::Select) == 1);

        // Right-drag still pans, and a tool in hand is cancelled before any menu opens.
        r.st.edit = true; r.Left(); r.Clear();
        const double cx = r.st.cx;
        r.Drag(1, spot(), Add(spot(), 40, 0));
        CHECK(!Popup() && r.st.cx < cx - 3 && !r.Count(E::Select));
        r.Left(); r.st.placeStick = true; r.Frame(); r.Click(1, spot());
        CHECK(!r.st.placeStick && !Popup());
    }
}

// DT-0448: four scopes for one road point. Looking around them edits nothing.
static void TestPropertyTabs() {
    using E = MapEvent;
    using Tab = mapview::PropTab;
    static constexpr const char* tabs[] = {"Point##propTab0", "Segment##propTab1", "Road##propTab2", "Transitions##propTab3"};
    for (int language : {0, settings_spec::LanguageIndex("zh-CN"), settings_spec::LanguageIndex("fr"), settings_spec::LanguageIndex("de")}) {
        Rig r({1280, 800});
        UseRoadLanguage(r, language);
        r.st.edit = true; r.in.independent = true; r.in.selected = 1; r.st.propLeg.clear(); r.Left();
        r.Clear(); r.Click(1,r.Px(12,0)); r.Frame(3);
        auto* menu = Popup();
        CHECK(menu && menu->Pos.x >= 0 && menu->Pos.y >= 0 &&
              menu->Pos.x + menu->Size.x <= 1280 && menu->Pos.y + menu->Size.y <= 800 &&
              menu->ScrollMax.y == 0 && r.log.empty());
        r.Click(0, r.Px(-5,0)); r.Frame(2); CHECK(!Popup());
        std::set<std::pair<uint32_t, uint32_t>> own{{1, 2}};
        r.in.roadDefaultWidth = [](const stake::Feature&) { return 8.; };
        r.in.segmentWidth = [&](int, uint32_t a, uint32_t b, double width) { return own.count(std::minmax(a, b)) ? 6. : width; };
        r.in.segmentSides = [&](int area, uint32_t a, uint32_t b, double width) { return bank::Width(r.in.segmentWidth(area, a, b, width)); };
        r.in.ownWidth = [&](int, uint32_t a, uint32_t b) { return own.count(std::minmax(a, b)) > 0; };
        mapview::MapInput::Bend bend; bend.bend = bend.radiusSet = bend.bankSet = true; bend.R = bend.requestedR = 12; bend.bank = 3;
        r.in.bend = [&](size_t, size_t, mapview::MapInput::Bend* out) { *out = bend; return true; };
        bank::Surface surface;
        r.in.roadShape = [&](size_t fi) {
            align::Alignment a; a.feature = fi; a.area = r.d.f[fi].area; a.pts = r.d.f[fi].pts; a.bends.resize(a.pts.size() - 2);
            surface = bank::Make(a, nullptr, 0, 1, nullptr, std::vector<bank::Width>(a.pts.size() - 1, 8.));
            return mapview::MapInput::RoadShape{&surface, {}};
        };
        r.Frame(2); r.Clear();
        auto text = [&] { std::string s; r.Frame(2); r.Frame(1, &s); return s; };
        auto line = [](l10n::Message m, std::initializer_list<std::string_view> args) { return l10n::Format(m, nullptr, args).text; };
        // Leg controls sit under the road and the selected point's IDs.
        auto pressLeg = [&](const char* label, bool press = true) {
            ImGuiWindow* w = Named("selpanel");
            if (!w) return false;
            const int ids[] = {0, 2};
            const ImGuiID id = ImHashStr(label, 0, ImHashData(&ids[1], sizeof(int), ImHashData(&ids[0], sizeof(int), w->ID)));
            // Longer French rows leave a shorter panel: look where it is scrolled, then at the end.
            for (bool end : {false, true}) {
                if (end) { ImGui::SetScrollY(w, w->ScrollMax.y); r.Frame(2); }
                for (float y = w->Pos.y + 2; y < w->Pos.y + w->Size.y; y += 6)
                    for (float x = w->Pos.x + 8; x < w->Pos.x + w->Size.x; x += 12) {
                        r.Move({x, y});
                        if (GImGui->HoveredId != id) continue;
                        if (press) r.Click(0, {x, y});
                        return true;
                    }
            }
            return false;
        };
        const float width = r.st.panelRect.z - r.st.panelRect.x, right = r.st.panelRect.z, top = r.st.panelRect.y;
        for (int i : {1, 2, 3, 0}) {
            CHECK(PressIn(r, Named("selpanel"), tabs[i]) && r.st.propTab == Tab(i));
            r.Frame(2);
            CHECK(Near(r.st.panelRect.z - r.st.panelRect.x, width) && Near(r.st.panelRect.z, right) && Near(r.st.panelRect.y, top));
            CHECK(r.st.panelRect.w <= r.st.canvasMax.y);
        }
        CHECK(r.log.empty());

        // The scope and where a value comes from are written out.
        r.st.propTab = Tab::Segment;
        auto shown = text();
        CHECK(pressLeg("###leg1", false) && pressLeg("###leg3", false));
        CHECK(Same(r.st.propLeg, {{0,2},{0,3}}) && shown.find(line(l10n::PropFromRoad, {"8", "m"})) != shown.npos);
        CHECK(shown.find(line(l10n::PropFallFromRoad, {"0", "\xC2\xB0"})) != shown.npos);
        CHECK(!pressLeg("Use road width##widthauto", false));

        // The other leg is one press away, in View too. It is still one leg.
        r.st.edit = false; r.Frame(2);
        CHECK(pressLeg("###leg1") && Same(r.st.propLeg, {{0,1},{0,2}}) && r.log.empty());
        shown = text();
        CHECK(shown.find(line(l10n::PropFromRoad, {"8", "m"})) == shown.npos);
        auto scrollToWidth = [&] {
            auto* panel = Named("selpanel");
            if (panel) ImGui::SetScrollY(panel, std::min(90.f, panel->ScrollMax.y));
            r.Frame(2);
        };
        scrollToWidth();
        CHECK(pressLeg("Use road width##widthauto") && r.log.empty());
        r.st.edit = true; r.Frame(2);
        scrollToWidth();
        CHECK(pressLeg("Use road width##widthauto") && r.log.size() == 1 && r.Count(E::SegmentWidth) == 1);
        CHECK(!r.log.empty() && r.log.back().value == "auto" && Same(r.log.back().refs, {{0,1},{0,2}}));
        r.Clear();
        // A neighbour keeps the leg they share. A point beyond it shows its own.
        r.in.selected = 0; r.Frame(2); CHECK(Same(r.st.propLeg, {{0,1},{0,2}}));
        r.in.selected = 2; r.Frame(2); CHECK(Same(r.st.propLeg, {{0,2},{0,3}}));
        r.in.selected = 1; r.st.propLeg = {{0,1},{0,2}};
        r.st.propTab = Tab::Road;
        shown = text();
        CHECK(shown.find(l10n::Caption("WHOLE ROAD WIDTH (m)", nullptr).text) != shown.npos && r.log.empty());

        // A shortcut finds its control from any tab. Without edit access it leaves the tab alone.
        auto shortcut = [&](const char* name) { r.Clear(); commands::Begin(name); r.Frame(); commands::Begin(); r.Frame(); };
        r.st.edit = false; shortcut("properties raise metre");
        CHECK(r.st.propTab == Tab::Road && r.log.empty());
        r.st.edit = true; r.in.projectLocks.Set(0, true); shortcut("properties raise metre");
        CHECK(r.st.propTab == Tab::Road && r.log.empty());
        r.in.projectLocks.Set(0, false); shortcut("properties raise metre");
        CHECK(r.st.propTab == Tab::Point && r.Count(E::Heights) == 1);
        shortcut("properties bank up");
        CHECK(r.st.propTab == Tab::Transitions && r.Count(E::Bank) == 1);
        r.st.panelToolsOpen = false; shortcut("properties snap curve");
        CHECK(r.st.propTab == Tab::Point && r.st.panelToolsOpen && r.Count(E::SnapToCurve) == 1);
        r.st.panelToolsOpen = false; r.Clear();

        // Several points and pads keep one list without tabs.
        r.st.multi = {{0,1},{0,2}}; r.Frame(2);
        CHECK(!r.HoverIn(Named("selpanel"), tabs[1]) && r.HoverIn(Named("selpanel"), "+1##hu1"));
        r.st.multi.clear(); r.Frame(2);
        l10n::language = 0;
    }
}

// Each reset clears one value, as a single undo step, and is refused when there is nothing to clear.
static void TestPropertyResets() {
    using E = MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{0,0,1,1,1},{20,0,1,2,2},{20,20,1,3,3}};
    p.nextId = 4;
    independent::Ref selected{65,2};
    std::string why;
    auto apply = [&](E::Kind kind, std::vector<independent::Ref> refs, const char* value) {
        E e{kind}; e.refs = std::move(refs); e.value = value;
        return ed.Apply(independent::Design(p),e,selected,{},20,[](const auto&,std::string&){ return true; },why);
    };
    const auto clean = independent::Encode(p);
    const std::vector<independent::Ref> leg{{65,2},{65,1}}, point{{65,2}};
    for (auto kind : {E::SegmentWidth, E::Radius, E::SetBank}) {
        const auto& refs = kind == E::SegmentWidth ? leg : point;
        CHECK(!apply(kind,refs,"auto") && independent::Encode(p) == clean);
        CHECK(apply(kind,refs,"5"));
        const auto set = independent::Encode(p);
        CHECK(set != clean);
        p.locks.insert(p.features[0].elementId);
        CHECK(!apply(kind,refs,"auto"));
        p.locks.clear();
        CHECK(independent::Encode(p) == set && apply(kind,refs,"auto") && independent::Encode(p) == clean);
        CHECK(apply(E::Undo,{},"") && independent::Encode(p) == set && apply(E::Undo,{},"") && independent::Encode(p) == clean);
    }
    CHECK(!apply(E::SegmentWidth,{{65,1},{65,3}},"auto"));       // not one leg
    CHECK(!apply(E::WholeRoadWidth,point,"auto"));                // the whole road has no such reset
}

static void TestRoadWidthControls(bool project) {
    Rig r; r.st.edit = true; r.in.independent = project; r.Left();
    r.in.selected = 1;
    r.in.roadDefaultWidth = [](const stake::Feature&) { return 8.0; };
    r.in.segmentWidth = [](int, uint32_t a, uint32_t b, double fallback) { return a == 1 || b == 1 ? 6.0 : fallback; };
    r.Frame(2);
    // The whole road and one leg are separate tabs.
    auto show = [&](int other) {
        r.st.propTab = other ? mapview::PropTab::Segment : mapview::PropTab::Road;
        if (other) r.st.propLeg = {{0, other == 1 ? 1u : 2u}, {0, other == 1 ? 2u : 3u}};
        r.Frame(2);
    };
    auto clickWidth = [&](int other, const char* label) {
        show(other);
        ImGuiWindow* panel = Named("selpanel");
        if (!panel) return false;
        const int area = 0, selected = 2;
        const ImGuiID areaId = ImHashData(&area, sizeof area, panel->ID);
        const ImGuiID selectedId = ImHashData(&selected, sizeof selected, areaId);
        const ImGuiID id = ImHashStr(label, 0, ImHashData(&other, sizeof other, selectedId));
        for (float y = panel->Pos.y + 3; y < panel->Pos.y + panel->Size.y; y += 6)
            for (float x = panel->Pos.x + 5; x < panel->Pos.x + 175; x += 8) {
                r.Move({x, y});
                if (GImGui->HoveredId == id) { r.Click(0, {x, y}); return true; }
            }
        return false;
    };
    r.Clear();
    CHECK(clickWidth(0, "##width"));
    ImGui::GetIO().AddInputCharactersUTF8("10"); r.Frame(2);
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::WholeRoadWidth) == 1 && r.log.back().value == "10" &&
          Same(r.log.back().refs, {{0, 2}}));
    r.Clear();
    CHECK(clickWidth(3, "+##width"));
    CHECK(r.Count(MapEvent::SegmentWidth) == 1 && r.log.back().value == "8.5" &&
          Same(r.log.back().refs, {{0, 2}, {0, 3}}));
    readout::standard = true;
    r.Frame(2); r.Clear();
    CHECK(clickWidth(1, "##width"));
    CHECK(!strcmp(GImGui->InputTextState.GetText(), "19.69"));
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::SegmentWidth) == 1 && r.log.back().value == "6");
    r.Clear();
    CHECK(clickWidth(0, "##width"));
    ImGui::GetIO().AddInputCharactersUTF8("10"); r.Frame(2);
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::WholeRoadWidth) == 1 && r.log.back().value == "3.048");
    r.Clear();
    CHECK(clickWidth(3, "+##width"));
    CHECK(r.Count(MapEvent::SegmentWidth) == 1 && r.log.back().value == "8.3048");
    r.Clear();
    CHECK(clickWidth(1, "-##width"));
    CHECK(r.Count(MapEvent::SegmentWidth) == 1 && r.log.back().value == "5.6952");
    readout::standard = false;
    // One side of a leg. Both neighbours report left and right along the road, whichever end is selected.
    r.in.segmentSides = [](int, uint32_t a, uint32_t b, double fallback) {
        return a == 2 && b == 3 ? bank::SeenSides(3, 5) : a == 3 && b == 2 ? bank::SeenSides(5, 3) : bank::Width(fallback);
    };
    r.Frame(2);
    auto clickSide = [&](int other, const char* label) {
        show(other);
        ImGuiWindow* panel = Named("selpanel");
        if (!panel) return false;
        const int area = 0, selected = 2;
        const ImGuiID id = ImHashStr(label, 0, ImHashData(&other, sizeof other,
            ImHashData(&selected, sizeof selected, ImHashData(&area, sizeof area, panel->ID))));
        for (float y = panel->Pos.y + 3; y < panel->Pos.y + panel->Size.y; y += 6)
            for (float x = panel->Pos.x + 5; x < panel->Pos.x + panel->Size.x; x += 8) {
                r.Move({x, y});
                if (GImGui->HoveredId == id) { r.Click(0, {x, y}); return true; }
            }
        return false;
    };
    r.Clear();
    CHECK(clickSide(3, "##right"));
    CHECK(!strcmp(GImGui->InputTextState.GetText(), "5"));
    ImGui::GetIO().AddInputCharactersUTF8("8"); r.Frame(2);
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::SegmentSides) == 1 && Near(r.log.back().x, 3) && Near(r.log.back().z, 8) &&
          Same(r.log.back().refs, {{0, 2}, {0, 3}}));
    r.Clear();
    CHECK(clickSide(1, "##left"));
    ImGui::GetIO().AddInputCharactersUTF8("2"); r.Frame(2);
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::SegmentSides) == 1 && Near(r.log.back().x, 2) && Near(r.log.back().z, 4) &&
          Same(r.log.back().refs, {{0, 1}, {0, 2}}));
    // The crown is an S&D road's own. Game stakes have no field for it.
    auto clickCrown = [&] {
        show(0);
        ImGuiWindow* panel = Named("selpanel");
        if (!panel) return false;
        const int area = 0, selected = 2;
        const ImGuiID id = ImHashStr(readout::bankPercent ? "##crownPercent" : "##crown", 0, ImHashData(&selected, sizeof selected, ImHashData(&area, sizeof area, panel->ID)));
        for (float y = panel->Pos.y + 3; y < panel->Pos.y + panel->Size.y; y += 6)
            for (float x = panel->Pos.x + 5; x < panel->Pos.x + panel->Size.x; x += 8) {
                r.Move({x, y});
                if (GImGui->HoveredId == id) { r.Click(0, {x, y}); return true; }
            }
        return false;
    };
    const bool independent = r.in.independent;
    r.in.independent = false; r.Frame(2); r.Clear();
    CHECK(!clickCrown());
    r.in.independent = true; r.Frame(2);
    CHECK(clickCrown());
    ImGui::GetIO().AddInputCharactersUTF8("1.15"); r.Frame(2);
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::RoadCrown) == 1 && Near(r.log.back().x, 1.15) && Same(r.log.back().refs, {{0, 2}}));
    readout::bankPercent=true; r.Frame(2); r.Clear();
    CHECK(clickCrown());
    ImGui::GetIO().AddInputCharactersUTF8("2"); r.Frame(2);
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::RoadCrown)==1 && r.log.back().slopePercent && Near(r.log.back().x,2));
    // An S&D leg's width taper. Game stakes have no field for it.
    r.Clear();
    CHECK(clickSide(3, "##taper"));
    CHECK(!strcmp(GImGui->InputTextState.GetText(), "0"));
    ImGui::GetIO().AddInputCharactersUTF8("-7.5"); r.Frame(2);
    r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::SegmentTaper) == 1 && Near(r.log.back().x, -7.5) && Same(r.log.back().refs, {{0, 2}, {0, 3}}));
    r.in.independent = false; r.Frame(2);
    CHECK(!clickSide(3, "##taper"));
    r.in.independent = true; r.Frame(2);
    stake::SetFall(r.d.f[0].falls,1,2,{stake::FallMode::Right,3});
    r.Frame(2); r.Clear();
    CHECK(clickSide(1,"##fallPercent"));
    ImGui::GetIO().AddInputCharactersUTF8("2"); r.Frame(2); r.Press(ImGuiKey_Enter);
    CHECK(r.Count(MapEvent::LegCrossfall)==1 && r.log.back().slopePercent && Near(r.log.back().x,2) &&
          r.log.back().fallMode==stake::FallMode::Right && Same(r.log.back().refs,{{0,1},{0,2}}));
    r.Clear();
    CHECK(clickSide(1,"##crossfall"));
    CHECK(Popup() && PressIn(r,Popup(),"Level"));
    CHECK(r.Count(MapEvent::LegCrossfall)==1 && r.log.back().fallMode==stake::FallMode::Level &&
          Same(r.log.back().refs,{{0,1},{0,2}}));
    stake::SetFall(r.d.f[0].falls,1,2,{stake::FallMode::Level,0});
    {
        const int prevLang=l10n::language;
        const int zh=settings_spec::LanguageIndex("zh-CN");
        const char* font="C:/Windows/Fonts/msyh.ttc";
        if (GetFileAttributesA(font)!=INVALID_FILE_ATTRIBUTES) {
            UseRoadLanguage(r,zh);
            std::string logged; r.Frame(2); r.Frame(1,&logged);
            // The first leg is level. Inspect that combo only: the contour
            // interval in the status line legitimately includes the radial word.
            const auto first=logged.find(l10n::UiLegFall.text[zh]);
            CHECK(first!=logged.npos);
            const auto zhText=first==logged.npos ? std::string{} :
                logged.substr(first,logged.find_first_of("\r\n",first)-first);
            CHECK(zhText == std::string(l10n::UiLegFall.text[zh]) + " { " + l10n::PropFallLevel.text[zh] + " }");
            CHECK(zhText.find(l10n::PropFallLevel.text[zh])!=std::string::npos);
            CHECK(zhText.find(l10n::UiRadialLevel.text[zh])==std::string::npos);
        }
        l10n::language=prevLang;
    }
    readout::bankPercent=false;
    r.in.independent = independent;
}

// the CHECK panel: findings listed by severity; a click selects the sticks the finding names
static bool ClickFinding(Rig& r, int i) {
    ImGuiWindow* c = nullptr;
    for (ImGuiWindow* w : GImGui->Windows) if (w->Name && strstr(w->Name, "##checks") && w->Active) c = w;
    if (!c) return false;
    const ImGuiID id = ImHashStr("##finding", 0, ImHashData(&i, sizeof i, c->ID));
    for (float y = c->Pos.y + 2; y < c->Pos.y + c->Size.y; y += 3)
        for (float x = c->Pos.x + c->Size.x * 0.5f; x < c->Pos.x + c->Size.x; x += 6) {
            r.Move(ImVec2(x, y));
            if (GImGui->HoveredId == id) { r.Button(0, true); r.Button(0, false); r.Frame(); return true; }
        }
    return false;
}
static void TestCheckLanguage() {
    Rig r;
    r.d.f[0].pts[0].y = 17;
    validate::Input input; input.design = &r.d;
    const auto rep = validate::Check(input);
    CHECK(rep.findings.size() == 1 && rep.Has("grade-max"));
    if (rep.findings.empty()) return;
    const auto& finding = rep.findings.front();
    r.in.validation = &rep;
    const int zh = settings_spec::LanguageIndex("zh-CN");
    l10n::language = zh;
    CHECK(r.Button("Check design##chk"));
    std::string text;
    r.Frame(2, &text);
    CHECK(text.find("Red stick 1") != std::string::npos); // missing glyphs fall back as a whole
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) {
        CHECK(ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16) != nullptr);
        r.Frame(3, &text);
        l10n::Sentence t{zh};
        CHECK(text.find(t(l10n::CheckWarning, {"1"})) != std::string::npos);
        CHECK(text.find(t(l10n::CheckStickNumber, {"Red", "1"})) != std::string::npos);
        CHECK(text.find("30.0%") != std::string::npos && text.find("25.0%") != std::string::npos);
        CHECK(l10n::Resolve(finding.Display(), nullptr).text == finding.Display().text[zh]);
        r.Clear();
        CHECK(ClickFinding(r, 0) && r.Count(MapEvent::Select) == 1 && r.log.back().refs == finding.refs);
        r.in.locked = 1u; r.Clear(); r.Frame(2);
        CHECK(ClickFinding(r, 0) && r.Count(MapEvent::Select) == 0);
    }
    l10n::language = 0;
    r.Frame(2, &text);
    CHECK(text.find("Warning (1)") != std::string::npos && text.find("Red stick 1") != std::string::npos);
}
static void TestCheckPanel() {
    Rig r;
    validate::Report rep;
    validate::Finding w; w.severity = validate::Severity::Warning; w.code = "grade-max"; w.message = "Red stick 1 to Red stick 3: grade 20% is over the max 15%.";
    w.refs = {StickRef{0, 1}, StickRef{0, 3}};
    validate::Finding e; e.severity = validate::Severity::Error; e.code = "gap"; e.message = "Blue stick 2 is too close.";
    e.refs = {StickRef{1, 2}};
    rep.findings = {e, w};                               // sorted: errors first, as Check returns them
    r.applySelect = true; r.in.validation = &rep;
    CHECK(r.Button("Check design##chk"));
    CHECK(r.st.checkOpen);
    r.Frame(2);
    r.Clear();
    CHECK(ClickFinding(r, 0));                           // the error: one stick, a single selection
    CHECK(r.Count(MapEvent::Select) == 1 && r.log.back().stake == 4 && r.log.back().refs.size() == 1 && r.st.multi.empty());
    CHECK(!r.st.follow && Near(r.st.cx, 40) && Near(r.st.cz, 20));
    r.in.selected = 4; r.Clear(); r.Frame(2);
    CHECK(ClickFinding(r, 1));                           // the warning: two sticks, a multiple selection
    CHECK(r.Count(MapEvent::Select) == 1 && r.log.back().refs.size() == 2 && r.log.back().stake == 0);
    CHECK(r.st.multi.size() == 2 && (r.st.multi[0] == StickRef{0, 1}) && (r.st.multi[1] == StickRef{0, 3}));
    CHECK(Near(r.st.cx, 20) && Near(r.st.cz, 0));
    // a finding whose sticks are gone selects nothing
    rep.findings[0].refs = {StickRef{1, 99}};
    r.in.selected = 0; r.Clear(); r.Frame(2);
    CHECK(ClickFinding(r, 0) && r.Count(MapEvent::Select) == 0);
    // R2 #18: a locked colour's sticks are not selected from a finding
    r.in.locked = 1u; r.st.multi.clear(); r.in.selected = size_t(-1); r.Clear(); r.Frame(2);
    CHECK(ClickFinding(r, 1) && r.Count(MapEvent::Select) == 0 && r.st.multi.empty());
    r.in.locked = 0;
}
// R2 #6: Ctrl+Shift+click on a locked colour's stick neither selects it nor marks a ramp
static void TestRampClickLocked() {
    Rig r; r.Left(); r.in.locked = 1u; r.in.selected = size_t(-1); r.Frame(); r.Clear();
    r.Ctrl(true); r.Shift(true); r.Click(0, r.Px(20, 0)); r.Shift(false); r.Ctrl(false);
    CHECK(r.Count(MapEvent::Select) == 0 && !ramp::Any(r.st.ramp));
    r.in.locked = 0; r.Frame(); r.Clear();
    r.Ctrl(true); r.Shift(true); r.Click(0, r.Px(20, 0)); r.Shift(false); r.Ctrl(false);
    CHECK(r.Count(MapEvent::Select) == 1 && ramp::Any(r.st.ramp));   // unlocked: as before
}

static void TestProfilePanel() {
    using namespace l10n;
    Rig r; r.applySelect=true; r.st.profileOpen=true;
    language = settings_spec::LanguageIndex("zh-CN");
    std::string text;
    r.Frame(2, &text);
    CHECK(text.find(ProfileSelectStake.text[0]) != std::string::npos);
    const char* path = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
        ImGui::GetIO().Fonts->AddFontFromFileTTF(path, 16);
        r.in.independent = true;
        text.clear(); r.Frame(2, &text);
        CHECK(text.find(ProfileSelectPoint.text[language]) != std::string::npos);
        r.in.independent = false;
    }
    auto road=profile::Build(r.d.f[0], {}, {}); r.in.profileRoad=&road; r.in.profileArea=0; r.in.profileFeature=0;
    r.Frame(3); r.Clear();
    ImVec2 a=r.st.profileChartMin, b=r.st.profileChartMax;
    // Heights 10..12, with the chart's 0.5 m margin.
    auto marker=[&](int i) { return ImVec2(a.x+(b.x-a.x)*float(i)/2, b.y-(b.y-a.y)*float((road.sticks[i].height-9.5)/3)); };
    r.Click(0,marker(1));
    CHECK(r.Count(MapEvent::Select)==1 && r.in.selected==1);
    CHECK(r.log[0].refs.size()==1 && (r.log[0].refs[0]==mapview::StickRef{0,2}));
    r.Drag(0,marker(1),ImVec2(marker(1).x,marker(1).y-20));
    CHECK(PressIn(r,Named("profileSlip"),"+##profileHeight") && !r.Count(MapEvent::SetHeight));
    r.st.edit = true; r.Frame(2);
    a=r.st.profileChartMin; b=r.st.profileChartMax;
    r.Clear(); r.Drag(0,marker(1),ImVec2(marker(1).x,marker(1).y-20));
    CHECK(r.Count(MapEvent::SetHeight)==1);
    for (auto& e:r.log) if (e.kind==MapEvent::SetHeight) { CHECK(e.refs.size()==1 && (e.refs[0]==mapview::StickRef{0,2})); CHECK(e.y>11); }
    r.Clear(); CHECK(PressIn(r,Named("profileSlip"),"+##profileHeight"));
    CHECK(r.Count(MapEvent::SetHeight)==1);
    for (auto& e:r.log) if (e.kind==MapEvent::SetHeight) { CHECK(e.refs.size()==1 && (e.refs[0]==mapview::StickRef{0,2})); CHECK(Near(e.y,11.1)); }
    r.in.locked=1; r.Frame(2); r.Clear(); r.Drag(0,marker(1),ImVec2(marker(1).x,marker(1).y-20)); CHECK(r.Count(MapEvent::SetHeight)==0);
    text.clear(); r.Frame(1, &text);
    CHECK(text.find(Resolve(ProfileLocked, nullptr).text) != std::string::npos);
    r.in.locked=0; r.in.isMultiplayer=true; r.in.syncPlayer=2;
    r.Frame(2);
    r.st.edit=true;
    r.Frame(2); r.Clear();
    CHECK(PressIn(r,Named("profileSlip"),"+##profileHeight"));
    CHECK(r.Count(MapEvent::SetHeight)==int(ToolAccess::kGuestStakeRequests));
    r.in.followingHost=true;
    readout::standard=true;
    text.clear(); r.Frame(2, &text);
    CHECK(text.find(Resolve(ProfileHost, nullptr).text) != std::string::npos);
    CHECK(text.find("36.09 ft") != std::string::npos);
    readout::standard=false;
    language=0;
    text.clear(); r.Frame(2, &text);
    CHECK(text.find("Selected: 11.00 m (view only)") != std::string::npos);
    // Two quick presses on a shared point must carry signed offsets,
    // even though both frames still show the owner's original height.
    r.in.followingHost=false; r.in.independent=true; r.st.edit=true;
    r.d.f[0].elementId=stake::kCrewIds+1;
    r.d.f[0].area=r.in.profileArea=100000;
    for (auto& p:r.d.f[0].pts) p.id+=stake::kCrewIds;
    road=profile::Build(r.d.f[0], {}, {});
    r.in.editStep=.08;
    r.Frame(3); r.Clear();
    CHECK(PressIn(r,Named("profileSlip"),"-##profileHeight"));
    CHECK(PressIn(r,Named("profileSlip"),"-##profileHeight"));
    CHECK(r.Count(MapEvent::Heights)==2 && !r.Count(MapEvent::SetHeight));
    for (auto& e:r.log) if (e.kind==MapEvent::Heights) {
        CHECK(Same(e.refs,{mapview::StickRef{100000,stake::kCrewIds+2}}) && Near(e.y,-.08));
    }
}
// Profile's cross-section: picked on the chart, typed or stepped. It follows the selection and never edits.
static void TestProfileSection() {
    Rig r; r.applySelect = true; r.st.profileOpen = true; r.st.edit = true;
    r.d.f[0].crown = 2;
    const auto surface = bank::Make(align::Build(r.d.f[0], 0, [](const stake::P&) { return 0.0; }, 5),
        [](const align::Bend&) { return 0.0; }, 20);
    const auto road = profile::Build(r.d.f[0], {}, {}, 2, &surface);
    r.in.profileRoad = &road; r.in.profileArea = 0; r.in.profileFeature = 0;
    r.Frame(3); r.Clear();
    const char* toggle = "Cross-section##section";
    auto at = [&](double chain) {                        // low on the chart, clear of the markers
        const ImVec2 a = r.st.profileChartMin, b = r.st.profileChartMax;
        return ImVec2(std::floor(a.x + (b.x - a.x) * float(chain / 40)), std::floor(b.y - 6));
    };
    auto pixel = [&] { return 80.0 / (r.st.profileChartMax.x - r.st.profileChartMin.x); };   // two of them, in metres
    // without a drawn road there is nothing to cut, and the chart is as it was
    CHECK(!PressIn(r, Named("profileSlip"), toggle));
    r.Click(0, at(30));
    CHECK(!r.st.sectionOpen && !r.st.sectionShown);

    r.in.profileSurface = &surface; r.Frame(3);
    CHECK(!r.st.sectionShown);                           // closed until asked for
    CHECK(PressIn(r, Named("profileSlip"), toggle));
    r.Frame(2);
    CHECK(r.st.sectionShown && Near(r.st.section.station, 0));   // at the selected point
    // Opening the section scrolls the readout into view. Return to the header as a player would.
    auto* slip = Named("profileSlip");
    CHECK(slip);
    if (slip && slip->Scroll.y > 0) {
        r.Move(slip->InnerRect.GetCenter());
        ImGui::GetIO().AddMouseWheelEvent(0, 10); r.Frame(3);
        CHECK(slip->Scroll.y == 0);
    }
    CHECK(PressIn(r, Named("profileSlip"), toggle));
    r.Frame(2);
    CHECK(!r.st.sectionOpen && !r.st.sectionShown);

    r.Clear(); r.Click(0, at(30)); r.Frame(2);
    CHECK(r.st.sectionOpen && r.st.sectionShown && Near(r.st.section.station, 30, pixel()));
    CHECK(Near(r.st.section.left.width, 3) && Near(r.st.section.right.width, 3));
    CHECK(Near(r.st.section.left.rise, -.06) && Near(r.st.section.right.rise, -.06));
    CHECK(Near(r.st.section.line.y, 10 + r.st.section.station / 20));
    std::string text; r.Frame(1, &text);
    CHECK(text.find("Left edge: 3.00 m from the survey line, 6.0 cm lower (1.15\xC2\xB0). Height") != std::string::npos);
    CHECK(text.find("Right edge: 3.00 m from the survey line, 6.0 cm lower (1.15\xC2\xB0). Height") != std::string::npos);
    CHECK(text.find("Full width 6.00 m.") != std::string::npos);
    r.Drag(0, at(30), at(10));
    CHECK(Near(r.st.section.station, 10, pixel()));
    r.in.locked = 1; r.Frame(2); r.Click(0, at(35));      // looking at a locked road is fine
    CHECK(Near(r.st.section.station, 35, pixel()));
    r.in.locked = 0; r.Frame(2);
    CHECK(r.log.empty() && r.in.selected == 0);          // none of it edits or selects

    // another point: back to following the selection
    r.in.selected = 2; r.Frame(2);
    CHECK(std::isnan(r.st.sectionAt) && Near(r.st.section.station, 40));
    CHECK(PressIn(r, Named("profileSlip"), "+##section") && Near(r.st.section.station, 40));   // no further than the end
    CHECK(PressIn(r, Named("profileSlip"), "-##section")); r.Frame();
    CHECK(Near(r.st.section.station, 39));
    readout::standard = true;
    CHECK(PressIn(r, Named("profileSlip"), "-##section")); r.Frame();
    CHECK(Near(r.st.section.station, 39 - readout::Metres(1)));
    text.clear(); r.Frame(1, &text);
    CHECK(text.find("9.84 ft from the survey line, 2.4 in lower") != std::string::npos);
    readout::standard = false;
    CHECK(PressIn(r, Named("profileSlip"), "##sectionAt")); r.Frame(2);
    ImGui::GetIO().AddInputCharactersUTF8("12.5"); r.Frame(2);
    r.Press(ImGuiKey_Enter); r.Frame();
    CHECK(Near(r.st.section.station, 12.5));

    // a marker selects its point and takes the section there
    const ImVec2 a = r.st.profileChartMin, b = r.st.profileChartMax;
    r.Clear(); r.Click(0, ImVec2(a.x + (b.x - a.x) * 0.5f, b.y - (b.y - a.y) * 0.5f)); r.Frame(2);
    CHECK(r.Count(MapEvent::Select) == 1 && r.in.selected == 1 && !r.Count(MapEvent::SetHeight));
    CHECK(std::isnan(r.st.sectionAt) && Near(r.st.section.station, 20));

    r.in.profileRoad = nullptr; r.in.profileSurface = nullptr; r.in.profileArea = -1; r.in.selected = size_t(-1); r.Frame(2);
    CHECK(!r.st.sectionShown);                           // nothing selected: nothing left on the map

}
// Profile and Bank diagram open together: one drawer, one set of stations, one marker.
static void TestProfileBank() {
    for (const bool loop : {false, true}) {
        Rig r({1280, 800}); r.applySelect = true; r.st.edit = true;
        auto& ft = r.d.f[0];
        if (loop) { ft.pts = {{0, 0, 10, 1, 1}, {80, 0, 10, 2, 2}, {80, 80, 10, 3, 3}, {0, 80, 10, 4, 4}}; ft.closed = true; }
        else ft.pts = {{0, 0, 10, 1, 1}, {80, 0, 10, 2, 2}, {160, 60, 11, 3, 3}, {240, 60, 12, 4, 4}};
        const std::vector<align::Alignment> aligns{align::Build(ft, 0, [](const stake::P&) { return 20.0; }, 5.0)};
        const std::vector<bank::Surface> banks{bank::Make(aligns[0], 12.0, 20.0, 1.0)};
        const auto road = profile::Build(ft, {}, {}, 2, &banks[0]);
        const double length = road.samples.back().chain;
        CHECK(banks[0].Banked() && (road.start > 0) == loop);
        r.in.aligns = &aligns; r.in.banks = &banks; r.in.selected = 1;
        r.st.bankPanel = true; r.Frame(3);
        CHECK(r.st.bankRect.z > r.st.bankRect.x);            // alone: over the map
        r.st.profileOpen = true;
        r.in.profileRoad = &road; r.in.profileSurface = &banks[0]; r.in.profileArea = 0; r.in.profileFeature = 0;
        r.Frame(3); r.Clear();
        CHECK(!(r.st.bankRect.z > r.st.bankRect.x));         // clear of the map
        const ImVec2 a = r.st.profileBankMin, b = r.st.profileBankMax;
        CHECK(a.x == r.st.profileChartMin.x && b.x == r.st.profileChartMax.x && a.y > r.st.profileChartMax.y && b.y > a.y + 40);
        auto* slip = Named("profileSlip");
        CHECK(slip && slip->InnerClipRect.Contains(ImRect(a, b)));
        // Each curve's band starts at its PC on the profile's own chainage.
        for (const auto& c : banks[0].cv) {
            const double chain = loop ? std::fmod(c.sPC - road.start + 2 * length, length) : c.sPC;
            const float x = a.x + (b.x - a.x) * float(chain / length);
            bool found = false;
            for (const auto& v : slip->DrawList->VtxBuffer) found |= v.col == IM_COL32(250, 210, 30, 60) && std::fabs(v.pos.x - x) < 1;
            CHECK(found);
        }
        auto at = [&](double t) { return ImVec2(std::floor(a.x + (b.x - a.x) * float(t)), std::floor((a.y + b.y) / 2)); };
        const double pixel = 2 * length / (b.x - a.x);
        r.Drag(0, at(.75), at(.25));
        CHECK(r.st.sectionOpen && r.st.sectionShown && Near(r.st.sectionAt, length * .25, pixel));
        CHECK(r.log.empty() && r.in.selected == 1);          // scrubbing edits and selects nothing
        r.st.profileOpen = false; r.Frame(2);
        CHECK(r.st.bankRect.z > r.st.bankRect.x);
    }
}
static void TestSmallSectionDrag() {
    // Opening a section can introduce a scrollbar. Neither the chart nor a
    // stationary pick may move, including with a scaled, wider map.
    auto exercise = [](ImVec2 display, float scale) {
        paper::g_k = scale;
        Rig small(display);
        ImGui::GetStyle().ScrollbarSize *= scale;
        small.applySelect = true; small.st.profileOpen = true; small.st.edit = true;
        small.d.f[0].crown = 2;
        const auto surface = bank::Make(align::Build(small.d.f[0],0,[](const stake::P&){return 0.;},5),0.,20.);
        const auto road = profile::Build(small.d.f[0], {}, {}, 2, &surface);
        small.in.profileRoad = &road; small.in.profileSurface = &surface; small.in.profileArea = 0; small.in.profileFeature = 0;
        small.Frame(3); small.Clear();
        CHECK(!small.st.sectionOpen && !small.st.sectionShown);
        auto smallAt = [&](double chain) {
            const ImVec2 a = small.st.profileChartMin, b = small.st.profileChartMax;
            return ImVec2(std::floor(a.x + (b.x - a.x) * float(chain / 40)), std::floor(b.y - 6));
        };
        const double smallPx = 80.0 / (small.st.profileChartMax.x - small.st.profileChartMin.x);
        const ImVec2 start = smallAt(30), dest = smallAt(10);
        const auto a = small.st.profileChartMin, b = small.st.profileChartMax;
        auto* smallSlip = Named("profileSlip");
        CHECK(smallSlip && b.x > a.x);
        if (!smallSlip || b.x <= a.x) return;
        auto held = [&](ImVec2 mouse) {
            CHECK(small.st.sectionDragging && small.st.sectionShown && smallSlip->Scroll.y == 0);
            CHECK(small.st.profileChartMin.x == a.x && small.st.profileChartMin.y == a.y &&
                  small.st.profileChartMax.x == b.x && small.st.profileChartMax.y == b.y);
            CHECK(smallSlip->InnerClipRect.Contains(ImRect(a,b)));
            const double atPointer = 40.0 * (mouse.x - a.x) / (b.x - a.x);
            CHECK(Near(small.st.sectionAt, atPointer) && Near(small.st.section.station, atPointer));
        };
        small.Move(start);
        small.Button(0, true);
        const double picked = small.st.section.station;
        CHECK(Near(picked, 30, smallPx));
        held(start);
        for (int i = 0; i < 2; ++i) {
            small.Frame();
            held(start);
            CHECK(small.st.sectionReveal && Near(small.st.section.station, picked));
        }
        CHECK(smallSlip && small.st.sectionOpen && small.st.sectionDragging && smallSlip->Scroll.y == 0);
        if (!smallSlip) return;
        CHECK(small.st.profileChartMin.y >= smallSlip->InnerClipRect.Min.y - 1 &&
              small.st.profileChartMax.y <= smallSlip->InnerClipRect.Max.y + 1);
        for (int i = 1; i <= 5; ++i) {
            const ImVec2 mouse(std::floor(start.x + (dest.x - start.x) * i / 5), start.y);
            small.Move(mouse);
            held(mouse);
        }
        CHECK(small.st.sectionDragging && smallSlip->Scroll.y == 0 && Near(small.st.section.station, 10, smallPx));
        const double dragged = small.st.section.station;
        small.Button(0, false);
        CHECK(!small.st.sectionDragging && !small.st.sectionReveal && Near(small.st.section.station, dragged));
        small.Frame(2);
        CHECK(!small.st.sectionDragging && smallSlip->Scroll.y > 0 && Near(small.st.section.station, 10, smallPx));
        CHECK(Near(small.st.section.station, dragged) && small.st.profileChartMin.x == a.x && small.st.profileChartMax.x == b.x);

        // Return to the chart and drag back with the section already open.
        // There is no pending reveal this time.
        small.Move(smallSlip->InnerRect.GetCenter());
        ImGui::GetIO().AddMouseWheelEvent(0, 10); small.Frame(3);
        CHECK(smallSlip->Scroll.y == 0);
        small.Move(dest); small.Button(0, true); held(dest);
        small.Move(start); held(start);
        small.Button(0, false); small.Frame(2);
        CHECK(!small.st.sectionDragging && smallSlip->Scroll.y == 0 && Near(small.st.section.station, picked));
        CHECK(small.log.empty() && small.in.selected == 0);
    };
    const float previousScale = paper::S();
    exercise({1024, 640}, 1.0f);
    exercise({1600, 1000}, 1.25f);
    paper::g_k = previousScale;
}

// ---- Wave 5: a loop road (loop.h) on the map: the card goes round past its ends, New Road refuses to continue it,
// and the pen snaps to its closing leg
static void TestLoopRoad() {
    Rig r;
    stake::Feature& red = r.d.f[0];                       // Red becomes a 20 m square loop: R4 (0,-20) -> R1 (0,0) closes it
    red.pts = {{0, 0, 10, 1, 1}, {20, 0, 10, 2, 2}, {20, -20, 10, 3, 3}, {0, -20, 10, 4, 4}};
    CHECK(mapview::DesignLegs(red) == 3);                 // open: a chain of 3 legs
    red.closed = true;
    CHECK(mapview::DesignLegs(red) == 4);                 // the map draws the closing leg R4 -> R1 too (Gemini r2 #2)
    for (size_t i = 0; i < 4; i++) {
        const mapview::CardPlace c = mapview::CardPlaceOf(red, i);
        CHECK(c.num == i + 1 && c.of == 4 && c.prev && c.next);   // R1 has a TO PREV (R4), R4 a TO NEXT (R1)
    }
    r.Left(); r.in.selected = 0; r.Frame(2);               // the card of R1 and of R4 draw (their legs wrap round)
    r.in.selected = 3; r.Frame(2);
    CHECK(r.open);
    StartPen(r, "New road##pen1");
    r.st.pen.colour = 0; r.Frame();                        // continue Red: refused, a loop has no end
    CHECK(r.st.pen.target.area < 0 && r.st.pen.colourWhy.find("loop road") != std::string::npos);
    r.st.pen.colour = -1; r.Frame();                       // the next free colour: the closing leg is a centreline to snap to
    CHECK(r.st.pen.target.area >= 2);
    r.Move(r.Px(1.5, -6));
    const mapview::Pen& pen = r.st.pen;
    CHECK(!pen.cands.empty() && pen.cands[0].kind == dtools::SnapKind::Centreline && Near(pen.cands[0].x, 0, 1e-6) && Near(pen.cands[0].z, -6, 0.2));
    r.Move(r.Px(0.3, 0.3));                                // at R1: a stick, not a road end
    bool endpoint = false; for (auto& c : pen.cands) endpoint = endpoint || c.kind == dtools::SnapKind::Endpoint;
    CHECK(!endpoint);
}


// ---- Wave 6.3: the map window full screen and back, a saved place applied (fitted), the legend folded
static void TestMapWindow() {
    Rig r;
    ImGuiWindow* w = ImGui::FindWindowByName("##survey_design_map");
    CHECK(w && !r.st.full && r.st.win.Ok());
    const map_window::Rect was = r.st.win;
    CHECK(r.Hover("##full"));
    r.Button(0, true); r.Button(0, false); r.Frame(2);
    CHECK(r.st.full && w->Pos.x == 0 && w->Pos.y == 0 && w->Size.x == 1920 && w->Size.y == 1080);
    CHECK(r.st.win == was);                                // full screen is not the hand-placed place
    CHECK(r.st.canvasMax.x - r.st.canvasMin.x > 1800);     // the map itself got the room
    CHECK(r.Hover("##full"));
    r.Button(0, true); r.Button(0, false); r.Frame(2);
    CHECK(!r.st.full && r.st.win == was && w->Pos.x == was.x && w->Size.x == was.w);
    // a saved place from a bigger monitor: fitted onto this display, whole
    r.st.winSet = map_window::Rect{1500, 900, 2400, 1400}; r.Frame(2);
    CHECK(r.st.win == (map_window::Rect{0, 0, 1920, 1080}) && !r.st.winSet.Ok());
    r.st.winSet = map_window::Rect{300, 120, 900, 700}; r.Frame(2);
    CHECK(r.st.win == (map_window::Rect{300, 120, 900, 700}));
    // Reset (another site) keeps the window and the legend as they are
    r.st.legendFolded = true; r.st.Reset(); r.View(); r.Frame(2);
    CHECK(r.st.win == (map_window::Rect{300, 120, 900, 700}) && r.st.legendFolded);
}

static void TestLegendFold() {
    Rig r; r.Left();
    CHECK(!r.st.legendFolded && r.st.legendHead.z > r.st.legendHead.x && r.st.legend[0].z > r.st.legend[0].x);
    const size_t sel = r.in.selected;
    const ImVec4 H = r.st.legendHead;
    const ImVec2 at(H.x + 10, (H.y + H.w) * 0.5f);
    r.Clear(); r.Click(0, at);
    CHECK(r.st.legendFolded && r.st.legend[0].z <= r.st.legend[0].x && r.st.legend[1].z <= r.st.legend[1].x);
    CHECK(r.in.selected == sel && r.Count(MapEvent::Select) == 0);   // the click is the legend's, not a select-none
    const ImVec4 H2 = r.st.legendHead;
    CHECK(H2.z > H2.x && H2.y == H.y);
    r.Click(0, ImVec2(H2.x + 10, (H2.y + H2.w) * 0.5f));
    CHECK(!r.st.legendFolded && r.st.legend[0].z > r.st.legend[0].x);
}

// ---- Wave 6.4: the status bar's tool, snapping and grade at the cursor
// Wave 7 MP2-1: a dashed edge (cut pad triangles, ramp stretches, pen drafts) is cut to the map's draw area first, so a
// long edge at high zoom costs only its visible dashes, and the dashes keep their place as the view pans.
static void TestDashClip() {
    Rig r;
    ImGui::NewFrame();
    ImDrawList dl(ImGui::GetDrawListSharedData());
    dl._ResetForNewFrame();
    dl.PushClipRect(ImVec2(0, 0), ImVec2(100, 100));
    mapview::Dashed(&dl, ImVec2(-1e6f, 50), ImVec2(1e6f, 50), IM_COL32_WHITE, 1, 6, 5);
    CHECK(dl.VtxBuffer.Size > 0 && dl.VtxBuffer.Size < 20 * 8);          // about 10 dashes, not 180 000
    int outside = 0;
    for (auto& v : dl.VtxBuffer) outside += v.pos.x < -10 || v.pos.x > 110;
    CHECK(outside == 0);
    ImGui::EndFrame();
    // the dashes in a window sit where the unclipped line's dashes are (period 11: dash 0-6, 11-17, ...)
    std::vector<std::pair<float, float>> sp;
    auto keep = [&](ImVec2 u, ImVec2 v) { sp.push_back({u.x, v.x}); };
    CHECK(mapview::DashSpans(ImVec2(0, 0), ImVec2(1000, 0), 6, 5, 0, ImVec2(20, -1), ImVec2(40, 1), keep) == 2);
    CHECK(sp.size() == 2 && Near(sp[0].first, 22) && Near(sp[0].second, 28) && Near(sp[1].first, 33) && Near(sp[1].second, 39));
    sp.clear();                                          // a window starting mid-dash cuts that dash, not the pattern
    mapview::DashSpans(ImVec2(0, 0), ImVec2(1000, 0), 6, 5, 0, ImVec2(25, -1), ImVec2(36, 1), keep);
    CHECK(sp.size() == 2 && Near(sp[0].first, 25) && Near(sp[0].second, 28) && Near(sp[1].first, 33) && Near(sp[1].second, 36));
    sp.clear();                                          // a path's second segment carries the pattern on (start 4: dash ends at 2)
    mapview::DashSpans(ImVec2(0, 0), ImVec2(30, 0), 6, 5, 4, ImVec2(-1, -1), ImVec2(100, 1), keep);
    CHECK(!sp.empty() && Near(sp[0].first, 0) && Near(sp[0].second, 2) && Near(sp[1].first, 7));
    sp.clear();
    CHECK(mapview::DashSpans(ImVec2(0, 50), ImVec2(1000, 50), 6, 5, 0, ImVec2(0, 0), ImVec2(100, 10), keep) == 0 && sp.empty());
    CHECK(mapview::DashSpans(ImVec2(0, 0), ImVec2(0.1f, 0), 6, 5, 0, ImVec2(-1, -1), ImVec2(1, 1), keep) == 0);
}

// Wave 7 MP2-2: the HOW TO SHARE slip names the folders the mod really uses (datadir.h, OutputRoot, its README.txt):
// <game>\mod_configs\survey_design with share, import, civil3d, site_data; Ctrl+E writes <site>_<date>.dtdesign.
static void TestFileLanguage() {
    using namespace l10n;
    const int zh = settings_spec::LanguageIndex("zh-CN");
    const char* path = "C:/Windows/Fonts/msyh.ttc";
    {
        Rig r;
        language = zh;
        CHECK(mapview::SyncLine("Exported  r4\nx.sdsync").text == "Exported  r4\nx.sdsync");
        CHECK(mapview::ShareSteps(r.in).front().line.text == "SEND YOUR DESIGN");
        language = 0;
    }
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) return;
    for (int player : {-1,0,2}) {
        Rig r;
        CHECK(ImGui::GetIO().Fonts->AddFontFromFileTTF(path,16) != nullptr);
        language = zh;
        r.in.keyName = [](const char* key) { return !strcmp(key, "export design") ? "Alt+F7" : "none"; };
        r.in.folder = "D:\\S&D 50%\\{1}";
        r.Frame(2);
        Sentence t{zh};
        CHECK(mapview::SyncLine("Exported  r42\nA{1}50%.sdsync").text == t(FileExported) + "  r42\nA{1}50%.sdsync");
        CHECK(mapview::SyncLine("Receiving survey 74%").text == t(FileProgress, {"74"}));
        CHECK(mapview::SyncLine("Connected guests: 2").text == t(FileCount, {"2"}));
        CHECK(mapview::SyncLine("Exported  r?").text == "Exported  r?");
        CHECK(mapview::SyncLine("Receiving survey ?%").text == "Receiving survey ?%");
        CHECK(mapview::SyncLine("New status").text == "New status");
        std::string visible;
        if (player < 0) {
            CHECK(mapview::PlayerNotice(FileLinkFailed.text[0], nullptr).text == t(FileLinkFailed));
            const std::string conflict = std::string("S&D points - ") + FileUnreadable.text[0];
            CHECK(mapview::PlayerNotice(conflict.c_str(), nullptr).text == t(FileEditFailed, {t(FileUnreadable)}));
            CHECK(mapview::PlayerNotice("S&D write failed (disk {0} 99%). Current points may not reopen.", nullptr).text ==
                  t(FileWriteFailed, {"disk {0} 99%"}));
            auto steps = mapview::ShareSteps(r.in);
            CHECK(steps[1].line.text == t(FileSaveStakes, {t(FileShortcut, {"Alt+F7"})}));
            CHECK(steps.back().line.text == t(FilePath, {r.in.folder}));
            CHECK(r.Button("How to share##help") && r.st.helpOpen);
            r.Frame(2, &visible);
            CHECK(visible.find(t(FileHelpTitle)) != visible.npos && visible.find("Alt+F7") != visible.npos);
            r.in.independent = true;
            steps = mapview::ShareSteps(r.in);
            CHECK(steps.back().line.text == t(FileConflict));
            CHECK(steps[steps.size()-2].line.text == t(FileDraft));
            CHECK(r.Button("Close##help") && !r.st.helpOpen);
        } else {
            r.in.isMultiplayer = true; r.in.syncPlayer = player;
            r.in.autoSync = false;
            r.in.syncStatus = "Host snapshot  r17";
            r.in.syncChecks = {{"Design view", "MATCH"}, {"Original ground", "NOT INCLUDED"}};
            CHECK(mapview::ShareSteps(r.in).front().line.text == t(FileAutoHeading));
            CHECK(r.Button("###mfile"));
            r.Frame(3, &visible);
            CHECK(visible.find(t(FileSnapshot)) != visible.npos && visible.find("r17") != visible.npos);
            CHECK(visible.find(t(FileView)) != visible.npos && visible.find(t(FileMatch)) != visible.npos);
            CHECK(r.st.fileMenuRect.x >= 0 && r.st.fileMenuRect.z <= r.st.win.x + r.st.win.w + 1);
            CHECK(PressIn(r, Popup(), player ? "Open snapshot" : "Export design"));
            CHECK(r.Count(MapEvent::DesignSync) == 1 && r.log.back().name == (player ? "open" : "export"));
        }
        language = 0;
    }
}

static void TestShareSteps() {
    mapview::MapInput in;
    auto all = [&] { std::string t; for (auto& l : mapview::ShareSteps(in)) t += l.line.text + "\n"; return t; };
    auto has = [](const std::string& t, const char* s) { return t.find(s) != std::string::npos; };
    std::string t = all();
    CHECK(has(t, "<game folder>\\mod_configs\\survey_design"));
    CHECK(!has(t, "mods\\survey_design") && !has(t, "mod's folder") && !has(t, "<map>_"));
    CHECK(has(t, "<site>_<date>.dtdesign"));
    for (const char* d : {"share", "import", "civil3d", datadir::kSites}) CHECK(has(t, d));
    CHECK(datadir::Root("D:\\Games\\Dirt Town\\DirtTown.exe", "survey_design") == "D:\\Games\\Dirt Town\\mod_configs\\survey_design");
    in.folder = "E:\\out";
    in.keyName = [](const char* name) {
        if (!strcmp(name, "export design")) return "F8";
        if (!strcmp(name, "import design")) return "F9";
        if (!strcmp(name, "loop road")) return "Alt+L";
        if (!strcmp(name, "undo edit")) return "Alt+U";
        return "";
    };
    t = all();
    CHECK(has(t, "The folder: E:\\out (") && has(t, "(or F8)") && has(t, "Alt+U") && has(t, "(F9 previews"));
    CHECK(has(t, "Alt+L") && !has(t, "Ctrl+Num7") && !has(t, "Ctrl+Z"));
    CHECK(!has(t, ".sdsync"));
    in.isMultiplayer = true;
    for (int player : {0, 4}) {
        in.syncPlayer = player;
        t = all();
        CHECK(has(t, "File > Export design") && has(t, ".sdsync") && has(t, "File > Open snapshot"));
        CHECK(has(t, "AUTOMATIC SYNC") && has(t, "Auto sync"));
        CHECK(has(t, "Export with survey") && has(t, "Original HOST"));
        CHECK(has(t, "Design view MATCH") && has(t, "revision") && has(t, "Close snapshot"));
        CHECK(has(t, ".dtdesign") && !has(t, "PLANT") && !has(t, "Undo"));
    }
    in.isMultiplayer = false;
    in.independent = true;
    t = all();
    CHECK(has(t, ".sdpoints") && has(t, ".dtdesign") && has(t, "(or F8)") && has(t, "append"));
    in.independent = false;
    in.keyName = [](const char*) { return "none"; };
    t = all();
    CHECK(!has(t, "none") && !has(t, "(or ") && !has(t, "Ctrl+") && has(t, "Use Undo"));
    CHECK(mapview::KeyHint(in, "show in world", true) == "unbound");
    in.keyName = [](const char*) { return "Alt+O / Ctrl+Shift+F4"; };
    CHECK(mapview::KeyHint(in, "show in world", true) == "Alt+Shift+O / Ctrl+Shift+F4");
}

// Wave 7 MP2-3: Layers > OPACITY fades every drawing layer by the right control: the design's lines and sticks by Design,
// every label patch by Labels (a design label by both), the ground contours by Ground; the legend stays solid.
struct VtxCount { int full = 0, faint = 0; };
static VtxCount CountRGB(ImU32 rgb, int fullA) {         // vertices of this colour drawn at alpha fullA, and fainter
    VtxCount n;
    ImDrawData* dd = ImGui::GetDrawData();
    for (int l = 0; dd && l < dd->CmdLists.Size; l++)
        for (auto& v : dd->CmdLists[l]->VtxBuffer) {
            if ((v.col & 0x00FFFFFF) != (rgb & 0x00FFFFFF)) continue;
            const int al = int(v.col >> IM_COL32_A_SHIFT);
            if (al == fullA) n.full++; else if (al > 0 && al < fullA) n.faint++;
        }
    return n;
}
static void TestOpacity() {
    CHECK(map_perf::NextOpacity(1) == 0.75f && map_perf::NextOpacity(0.75f) == 0.5f && map_perf::NextOpacity(0.5f) == 0.25f && map_perf::NextOpacity(0.25f) == 1);
    CHECK(map_perf::PrevOpacity(1) == 0.25f && map_perf::PrevOpacity(0.25f) == 0.5f && map_perf::PrevOpacity(0.75f) == 1);
    {
        Rig r0; ImGui::NewFrame();
        ImDrawList dl(ImGui::GetDrawListSharedData()); dl._ResetForNewFrame(); dl.PushClipRectFullScreen();
        dl.AddLine(ImVec2(0, 0), ImVec2(10, 0), IM_COL32(10, 20, 30, 200));
        const int first = dl.VtxBuffer.Size;
        { mapview::Fade fd(&dl, 0.5f); dl.AddLine(ImVec2(0, 5), ImVec2(10, 5), IM_COL32(10, 20, 30, 200)); }
        CHECK((dl.VtxBuffer[0].col >> 24) == 200);
        bool half = first < dl.VtxBuffer.Size;
        for (int i = first; i < dl.VtxBuffer.Size; i++) half = half && (dl.VtxBuffer[i].col >> 24) <= 100 && (dl.VtxBuffer[i].col & 0xFFFFFF) == (IM_COL32(10, 20, 30, 0) & 0xFFFFFF);
        CHECK(half);
        mapview::g_labelAlpha = 0.5f;
        { mapview::Fade fd(&dl, 0.5f, true); CHECK(mapview::g_labelAlpha == 1); }
        CHECK(mapview::g_labelAlpha == 0.5f);
        mapview::g_labelAlpha = 1;
        ImGui::EndFrame();
    }
    Rig r;
    char tag; const ImU32 red = mapview::FeatureCol("Red road", &tag);
    const ImU32 patch = IM_COL32(246, 236, 196, 0), brown = IM_COL32(120, 82, 36, 0);
    r.st.contours = true;
    r.Frame(2);
    const VtxCount red1 = CountRGB(red, 255), patch1 = CountRGB(patch, 215), brown1 = CountRGB(brown, 255);
    CHECK(red1.full > 0 && patch1.full > 0);
    // the controls: Layers > OPACITY, click for the next step
    CHECK(r.Button("Design###opd")); CHECK(r.st.designOpacity == 0.75f);
    CHECK(r.Button("Design###opd")); CHECK(r.Button("Design###opd")); CHECK(r.st.designOpacity == 0.25f);
    CHECK(r.Button("Labels###opl")); CHECK(r.Button("Labels###opl")); CHECK(r.Button("Labels###opl")); CHECK(r.st.annotationOpacity == 0.25f);
    r.Move(ImVec2(2, 2)); r.Frame(2);
    const VtxCount red2 = CountRGB(red, 255), patch2 = CountRGB(patch, 215);
    CHECK(red2.full < red1.full / 2);                    // only the legend swatch and the stick card stay solid
    CHECK(red2.faint > 0);
    CHECK(patch2.full == 0);                             // no label patch is drawn solid
    CHECK(r.Button("Ground###opg")); CHECK(r.st.terrainOpacity == 0.75f);
    r.Move(ImVec2(2, 2)); r.Frame(2);
    const VtxCount brown3 = CountRGB(brown, 255);
    CHECK(brown1.full == 0 || brown3.full == 0);         // the ground's index contours, when the rig draws any, are faded
    r.st.terrainOpacity = r.st.designOpacity = r.st.annotationOpacity = 1;
    r.Frame(2);
    CHECK(CountRGB(red, 255).full == red1.full);
}

static void TestStatusBar() {
    Rig r;
    CHECK(std::string(r.st.statusMode) == "VIEW" && r.st.statusSnap.empty());
    r.Move(r.Px(20, -30)); r.Frame(30);                      // off the roads: the ground's grade (5 + 0.1 x: 10 %)
    CHECK(std::isfinite(r.st.statusGrade) && Near(r.st.statusGrade, 10, 0.5));
    r.Move(ImVec2(r.st.canvasMin.x - 50, r.st.canvasMin.y - 50)); r.Frame();   // off the map, no player: no grade
    CHECK(!std::isfinite(r.st.statusGrade));
    r.st.edit = true; r.Frame();
    CHECK(std::string(r.st.statusMode) == "EDIT" && r.st.statusSnap == "Shift: rings");
    r.st.moveAll = true; r.Frame();
    CHECK(std::string(r.st.statusMode) == "MOVE ALL" && r.st.statusSnap.empty());
    r.st.moveAll = false; r.st.edit = false;
    mapview::MapState s; s.pen.kind = 1;
    CHECK(std::string(mapview::StatusMode(s)) == "NEW ROAD" && mapview::StatusSnap(s, false, false, false) == "on");
    CHECK(mapview::StatusSnap(s, true, false, false) == "off (Alt held)");
    s.pen.gridIdx = 3; CHECK(mapview::StatusSnap(s, false, false, false) == "on, grid 5 m");
    s.pen.snap = false; CHECK(mapview::StatusSnap(s, false, false, false) == "off");
    s.pen.kind = 2; CHECK(std::string(mapview::StatusMode(s)) == "NEW PAD");
    mapview::MapState t; t.drag.on = true;
    CHECK(mapview::StatusSnap(t, false, false, false) == "Shift: rings" && mapview::StatusSnap(t, false, true, false) == "rings (Shift)" && mapview::StatusSnap(t, false, true, true) == "ring");
    t.drag.many = true; CHECK(mapview::StatusSnap(t, false, true, false).empty());
    // Grid::Slope: a plane rising 1 in 4 along x and 1 in 4 along z is sqrt(2) * 25 %
    mapview::Grid g; g.Make(0, 0, 10, 10, 1);
    for (int j = 0; j < g.h; j++) for (int i = 0; i < g.w; i++) g.y[size_t(j) * g.w + i] = float(0.25 * g.X(i) + 0.25 * g.Z(j));
    double pct = 0;
    CHECK(g.Slope(3.3, 4.7, &pct) && Near(pct, 35.355, 0.01));
    CHECK(!g.Slope(-1, 4, &pct) && !g.Slope(4, 50, &pct));
    g.y[size_t(4) * g.w + 3] = std::numeric_limits<float>::quiet_NaN();
    CHECK(!g.Slope(3.3, 4.7, &pct));
}

static void TestGroundLines() {
    Rig r;
    ImGui::NewFrame();
    mapview::GroundLines cache;
    mapview::Proj view{0, 0, 1, {0, 0}};
    std::vector<contour::Seg> segs;
    for (int i = 0; i < 20000; ++i)
        segs.push_back({float(i % 500), float(i / 500), float(i % 500 + 1), 42, 5, i % 5 == 0});
    auto draw = [&](ImDrawList& dl, mapview::GroundLines* lines, int prefix) {
        dl._ResetForNewFrame();
        dl.Flags |= ImDrawListFlags_AllowVtxOffset;
        dl.PushClipRectFullScreen();
        for (int i = 0; i < prefix; ++i) dl.AddRectFilled({0,0}, {4,4}, IM_COL32_WHITE);
        std::vector<ImVec4> taken;
        mapview::DrawContours(&dl, segs, view, {0,0}, {600,500}, 0xff000001, 0xff000002, 1, 2, taken, lines);
        dl.AddLine({0,0}, {10,10}, IM_COL32_WHITE);
    };
    ImDrawList warm(ImGui::GetDrawListSharedData()), ref(ImGui::GetDrawListSharedData()), hit(ImGui::GetDrawListSharedData());
    draw(warm, &cache, 1);
    draw(warm, &cache, 1);
    CHECK(cache.ready && cache.runs.size() > 1);
    draw(ref, nullptr, 23);
    draw(hit, &cache, 23);
    CHECK(ref.VtxBuffer.Size == hit.VtxBuffer.Size &&
          !std::memcmp(ref.VtxBuffer.Data, hit.VtxBuffer.Data, ref.VtxBuffer.Size * sizeof(ImDrawVert)));
    auto absolute = [](const ImDrawList& dl) {
        std::vector<unsigned> indices;
        for (auto& cmd : dl.CmdBuffer)
            for (unsigned i = 0; i < cmd.ElemCount; ++i)
                indices.push_back(cmd.VtxOffset + dl.IdxBuffer[cmd.IdxOffset + i]);
        return indices;
    };
    CHECK(absolute(ref) == absolute(hit));
    view.cx += 1;
    draw(hit, &cache, 0);
    CHECK(!cache.ready);
    ImGui::EndFrame();
}

static void TestBankEdgeSampling() {
    stake::Feature ft;
    ft.pts = {{0, 0, 10}, {80, 0, 10}};
    const auto al = align::Build(ft, 0, [](const stake::P&) { return 15.; }, 5);
    const auto road = bank::Make(al, 0, 20);
    const mapview::Proj p{0, 0, 0.1, {0, 0}};
    mapview::MapState st;
    st.ground.Make(0, -4, 80, 4, 2);
    st.ground.Fill(int(st.ground.Size()), [](double, double) { return 7.f; });
    mapview::MapInput in;
    bool hole = false;
    in.original = [&](float x, float, float* y) {
        *y = 9 + x * 0.1f;
        return !hole || x != 40;
    };
    std::vector<double> reads, depths;
    std::vector<std::pair<float, float>> spans;
    auto draw = [&](float x0, float x1, bool original) {
        reads.clear(); depths.clear(); spans.clear();
        // Two 4 px legs on each side. The negative-Z edge is outside this window.
        mapview::ForVisibleBankEdges(road, 4, p, {x0, 0.1f}, {x1, 0.3f}, p.ppm, 1,
            [&](double x, double z, double* y) {
                reads.push_back(x);
                CHECK(Near(z, 2));
                return mapview::SampleGround(st, in, original, x, z, y);
            },
            [&](const ImVec2& a, const ImVec2& b, double dy, float fraction) {
                depths.push_back(dy);
                spans.emplace_back(a.x, b.x);
                CHECK(fraction == 0);
            });
    };
    draw(1, 2, true);
    CHECK((reads == std::vector<double>{0, 40}));
    CHECK((spans == std::vector<std::pair<float, float>>{{0, 4}}));  // both true endpoints are offscreen
    CHECK(depths.size() == 1 && Near(depths[0], 1));
    draw(1, 2, false);
    CHECK(depths.size() == 1 && Near(depths[0], -3));     // live grid, same endpoint geometry
    hole = true;
    draw(1, 7, true);
    CHECK((reads == std::vector<double>{0, 40, 80}));     // shared missing endpoint sampled once
    CHECK(depths.size() == 2 && std::isnan(depths[0]) && std::isnan(depths[1]));
    draw(20, 21, true);
    CHECK(reads.empty() && spans.empty());
}

static void TestBankEdgeReentry() {
    // Two visible legs of a banked hairpin with the middle outside the view.
    stake::Feature ft;
    ft.pts = {{0, 0, 10}, {80, 0, 10}, {80, 60, 10}, {0, 60, 10}};
    auto road = bank::Make(align::Build(ft, 0, [](const stake::P&) { return 15.; }, 5), 6, 20);
    CHECK(road.cv.size() == 2);
    const mapview::Proj p{0, 0, 2, {0, 0}};
    const ImVec2 a{-10, -10}, b{145, 130};
    int first = 0, last = 0, banked = 0, missing = 0;
    auto draw = [&] {
        mapview::ForVisibleBankEdges(road, 4, p, a, b, p.ppm, 1,
            [](double x, double, double* y) {
                *y = 12;
                return x < 28 || x > 32; // missing ground across a station
            },
            [&](ImVec2 from, ImVec2 to, double dy, float fraction) {
                CHECK(!mapview::Outside(from, to, a, b));
                CHECK(std::abs(to.y - from.y) < 10); // no chord across the hidden bend
                if (from.y < 60) ++first; else ++last;
                if (fraction > 0) ++banked;
                if (std::isnan(dy)) ++missing;
            });
    };
    draw();
    CHECK(first && last && banked && missing);
    const int emitted = first + last;
    road.el.clear(); // station lookup fails, no edge may be emitted
    draw();
    CHECK(first + last == emitted);
}

static void TestFrameSurfaceHashes() {
    stake::Design design;
    design.f.emplace_back().pts = {{0, 0, 10}, {40, 0, 10}};
    auto proposed = design;
    for (auto& pt : proposed.f.front().pts) pt.y = 20;
    mapview::MapInput in;
    mapview::MapState st;
    in.design = &design;
    mapview::FrameSurfaceHashes fallback(in);
    CHECK(fallback.ProposedHash() == fallback.design && !fallback.distinctSurface);
    in.surface = &design;
    mapview::FrameSurfaceHashes alias(in);
    CHECK(alias.ProposedHash() == alias.design && !alias.distinctSurface);
    in.surface = &proposed;

    mapview::FrameSurfaceHashes first(in);
    mapview::UpdateDesign(st, first, {50, 50, 60, 60}, 10); // grid has no design in sight
    CHECK(!first.distinctSurface);
    const mapview::Box visible{5, -2, 15, 2};
    mapview::UpdateDesign(st, first, visible, 10);
    CHECK(first.distinctSurface && *first.distinctSurface != first.design);
    const uint64_t before = st.surfHash;
    CHECK(before && mapview::SyncSurf(st, first) == before); // footer shares the raw proposed hash

    for (auto& pt : proposed.f.front().pts) pt.y = 25;   // same pointer and surfaceSig, new contents
    mapview::FrameSurfaceHashes edited(in);
    mapview::UpdateDesign(st, edited, visible, 10);
    CHECK(st.surfHash != before && edited.design == first.design);
    CHECK(edited.distinctSurface != first.distinctSurface);
    vol::Hit hit;
    CHECK(st.surf.At(10, 0, {}, &hit) && Near(hit.y, 25));

    const uint64_t editedHash = st.surfHash;
    ++in.surfaceSig;                                    // bank/exact changes may keep the same geometry
    mapview::FrameSurfaceHashes changedBank(in);
    CHECK(mapview::SyncSurf(st, changedBank) != editedHash && changedBank.distinctSurface == edited.distinctSurface);
}

static void TestBranchEdges() {
    Rig r;
    r.st.curves = true;
    r.in.ground = [](float, float, float* y) { *y = 9; return true; };
    std::vector<bank::Surface> banks;
    // A straight tie changes only the virtual approach, never the visible blue edges.
    auto drawn = [&](double approach) {
        r.al = {align::Build(r.d.f[1], 1, [](const stake::P&) { return 15.; }, 5, 2,
                             align::Tie{approach > 0, 1, 0, 0, approach})};
        banks = {bank::Make(r.al.front(), 0, 20)};
        r.in.banks = &banks;
        r.Frame(2);
        return CountRGB(mapview::CutFillCol(0), 255).full;
    };
    r.Frame();
    const int baseline = CountRGB(mapview::CutFillCol(0), 255).full;
    const int plain = drawn(0);
    CHECK(plain > baseline);
    CHECK(drawn(15) == plain);
}

static void TestBankDock() {
    Rig r;
    r.st.bankPanel = true;
    for (auto size : {ImVec2(560,520),ImVec2(800,600),ImVec2(1280,720),ImVec2(1920,1080)}) {
        ImGui::GetIO().DisplaySize = size;
        r.st.full = true;
        r.Frame(4);
        const auto bank = r.st.bankRect, prop = r.st.panelRect;
        CHECK(bank.z > bank.x && bank.x >= r.st.canvasMin.x && bank.z <= r.st.canvasMax.x);
        if (prop.z > prop.x) CHECK(bank.z <= prop.x || bank.y >= prop.w);
    }
    r.st.edit = r.st.moveAll = true;
    auto rect = r.st.bankRect;
    r.Drag(0,{rect.x+45,rect.y+17},{rect.x+90,rect.y-12});
    CHECK(!r.st.all.on && r.st.bankFloating && r.log.empty());
    r.st.moveAll = false;
    r.st.pen.kind = 1;
    r.Click(0,{r.st.bankRect.z-25,r.st.bankRect.y+16});
    CHECK(r.st.bankFolded && r.st.pen.draft.empty() && r.log.empty());

}
static void TestLegBankPlot() {
    // Straight road with leg crossfall (no bend bank, no road crown): bank plot stays visible and scaled to the fall.
    {
        Rig fall;
        fall.d.f[0].pts = {{0, 0, 10, 1, 1}, {80, 0, 10, 2, 2}};
        fall.d.f[0].crown = 0;
        stake::SetFall(fall.d.f[0].falls, 1, 2, {stake::FallMode::Right, 12});
        std::vector<align::Alignment> aligns{align::Build(fall.d.f[0], 0, [](const stake::P&) { return 0.0; }, 5.0)};
        std::vector<bank::Surface> banks{bank::Make(aligns[0], 0.0, 20.0)};
        fall.in.aligns = &aligns; fall.in.banks = &banks; fall.in.selected = 0; fall.st.bankPanel = true;
        fall.in.independent = true;
        const bool oldBankPct = readout::bankPercent;
        const ImU32 colLeft = IM_COL32(40, 80, 170, 255), colRight = IM_COL32(178, 59, 40, 255);
        for (bool pct : {false, true}) {
            readout::bankPercent = pct;
            banks[0].rough = pct;
            fall.Frame(2);
            const auto br = fall.st.bankRect;
            CHECK(br.z > br.x && br.w > br.y);
            int leftVtx = 0, rightVtx = 0;
            bool inBounds = true;
            for (auto* w : GImGui->Windows) {
                if (!w->WasActive) continue;
                for (const auto& v : w->DrawList->VtxBuffer) {
                    if (v.col != colLeft && v.col != colRight) continue;
                    if (v.pos.x < br.x + 42 || v.pos.x > br.z - 8 || v.pos.y < br.y + 38) continue;
                    if (v.col == colLeft) ++leftVtx; else ++rightVtx;
                    if (v.pos.y < br.y + 50 || v.pos.y > br.w - 18) inBounds = false;
                }
            }
            CHECK(leftVtx > 0 && rightVtx > 0 && inBounds);
        }
        readout::bankPercent = oldBankPct;
    }
}

// A road in the Rough stage carries one tag on the map. A finished, hidden or off-screen one has none.
static void TestRoughTag() {
    const auto spots = mapview::RoughSpots({{0,0,0},{100,0,10}});
    CHECK(spots.size() == 3 && Near(spots[0].x,50) && Near(spots[0].y,5));
    CHECK(mapview::RoughSpots({}).empty() && mapview::RoughSpots({{1,1,1}}).empty() && mapview::RoughSpots({{1,1,1},{1,1,1}}).empty());
    for (int lang : {0,1}) {
        l10n::language = lang;
        Rig r; r.in.independent = true; r.Frame(2);
        auto ink = [&] {
            int n = 0;
            for (auto* w : GImGui->Windows) if (w->WasActive)
                for (const auto& v : w->DrawList->VtxBuffer) n += v.col == mapview::kRoughMapInk;
            return n;
        };
        CHECK(!ink());
        r.d.f[0].rough = true; r.Frame(2);
        const int one = ink(); CHECK(one > 0 && one <= 5 * 4);
        const double cx = r.st.cx;
        r.st.cx += 1e5; r.Frame(2); CHECK(!ink());
        r.st.cx = cx; r.Frame(2); CHECK(ink() == one);
        r.d.f[0].rough = false; r.Frame(2); CHECK(!ink());
    }
    l10n::language = 0;
}

static void TestBankResizeAndSurveyPanel() {
    {
        Rig small({1280,800});
        small.in.selected = 1; small.st.panelOpen = true;
        small.Frame(3); CHECK(small.Button("Bank diagram##se")); small.Frame(3);
        const auto box = small.st.bankRect;
        CHECK(small.st.bankPanel && box.z < small.st.panelRect.x);
        // Fix the width with the resize handle before undocking into the wider canvas.
        small.Drag(0,{box.x+2,box.y+60},{box.x-30,box.y+60});
        const auto resized = small.st.bankRect;
        CHECK(resized.x < box.x-25 && resized.z < small.st.panelRect.x);
        small.Drag(0,{resized.x+60,resized.y+17},{resized.x+20,resized.y+7});
        CHECK(small.st.bankFloating && small.st.bankRect.x < resized.x-35);
        CHECK(small.st.bankRect.z < small.st.panelRect.x);
        small.Click(0,{small.st.bankRect.z-25,small.st.bankRect.y+16});
        CHECK(small.st.panelOpen && small.st.bankFolded && small.st.bankRect.w-small.st.bankRect.y < 40);
        small.Click(0,{small.st.bankRect.z-25,small.st.bankRect.y+16});
        CHECK(!small.st.bankFolded && small.st.bankRect.w-small.st.bankRect.y > 100 && small.log.empty());
    }
    Rig r;
    r.d.f[0].pts = {{0, 0, 10, 1, 1}, {80, 0, 10, 2, 2}, {160, 60, 11, 3, 3}, {240, 60, 12, 4, 4}, {320, 0, 12, 5, 5}, {400, 0, 11, 6, 6}};
    std::vector<align::Alignment> aligns;
    aligns.push_back(align::Build(r.d.f[0], 0, [](const stake::P&) { return 25.0; }, 5.0));
    std::vector<bank::Surface> banks;
    for (const auto& a : aligns) banks.push_back(bank::Make(a, 12.0, 20.0, 1.0));
    r.in.aligns = &aligns; r.in.banks = &banks; r.in.selected = 1;
    r.Frame(3);
    CHECK(r.Button("Bank diagram##se"));
    CHECK(r.st.bankPanel);
    r.Frame(2);

    ImVec2 po0, pe0;
    po0 = {r.st.bankRect.x,r.st.bankRect.y}; pe0 = {r.st.bankRect.z,r.st.bankRect.w};
    CHECK(pe0.x < r.st.panelRect.x || po0.y > r.st.panelRect.w);
    const float w0 = pe0.x - po0.x, h0 = pe0.y - po0.y;
    const double cx0 = r.st.cx, cz0 = r.st.cz;
    CHECK(mapview::BankPanelEdge(ImVec2(po0.x + 6, po0.y + 6), po0, pe0) == 3);
    CHECK(mapview::BankPanelEdge(ImVec2(po0.x + 2, (po0.y + pe0.y) * 0.5f), po0, pe0) == 1);
    CHECK(mapview::BankPanelEdge(ImVec2((po0.x + pe0.x) * 0.5f, po0.y + 2), po0, pe0) == 2);

    // Drag the top-left corner up-left to grow both width and height without panning the map.
    r.Drag(0, ImVec2(po0.x + 6, po0.y + 6), ImVec2(po0.x - 160, po0.y - 90));
    CHECK(r.st.bankW > w0 + 100 && r.st.bankH > h0 + 50);
    CHECK(Near(r.st.cx, cx0, 1e-6) && Near(r.st.cz, cz0, 1e-6));
    CHECK(r.log.empty());

    const auto sized = r.st.bankRect;
    r.Drag(0,{sized.x+60,sized.y+17},{sized.x+115,sized.y-23});
    CHECK(r.st.bankFloating && !r.st.bankMoving && Near(r.st.bankRect.x,sized.x+55,2) && Near(r.st.bankRect.y,sized.y-40,2));
    CHECK(Near(r.st.cx,cx0) && Near(r.st.cz,cz0) && r.log.empty());
    // The rightward move can put Hide behind Properties. A covered click belongs to Properties.
    const auto moved = r.st.bankRect;
    const ImVec2 covered(moved.z-25,moved.y+16);
    if (ImRect(r.st.panelRect).Contains(covered)) {
        r.Move(covered);
        CHECK(GImGui->HoveredWindow == Named("selpanel"));
        r.Click(0,covered);
        CHECK(!r.st.bankFolded && r.log.empty());
    }
    // Drag the exposed title back into the clear without closing Properties.
    r.Drag(0,{moved.x+60,moved.y+17},{moved.x-50,moved.y+17});
    CHECK(r.st.panelOpen && r.st.bankRect.z < r.st.panelRect.x && Near(r.st.bankRect.x,moved.x-110,2));
    r.Click(0,{r.st.bankRect.z-25,r.st.bankRect.y+16});
    CHECK(r.st.bankFolded && r.st.bankRect.w-r.st.bankRect.y < 40);
    r.Click(0,{r.st.bankRect.z-25,r.st.bankRect.y+16});
    CHECK(!r.st.bankFolded && r.st.bankRect.w-r.st.bankRect.y > h0 && r.log.empty());
    // Clamping: oversized custom dimensions stay inside the canvas.
    ImVec2 poBig, peBig;
    mapview::BankPanelBox(r.st.canvasMin, r.st.canvasMax, 0, &poBig, &peBig, 50000, 50000);
    CHECK(poBig.x >= r.st.canvasMin.x && poBig.y >= r.st.canvasMin.y);
    CHECK(peBig.x <= r.st.canvasMax.x && peBig.y <= r.st.canvasMax.y);

    // Survey status panel in the map UI (secondary HUD info).
    r.in.survey.valid = true;
    r.in.survey.followState = 1; r.in.survey.followRoads = 1; r.in.survey.followHolding = true;
    r.in.survey.worldMode = "focus";
    r.in.survey.egCover = 0.98f; r.in.survey.egW = 500; r.in.survey.egD = 500; r.in.survey.egDate = "2026-12-17";
    r.in.survey.bend = true; r.in.survey.bendState = align::Ok; r.in.survey.bendA = "R 25 m"; r.in.survey.bendB = "T 14 m / L 28 m";
    r.in.survey.bendBank = "6.8\xC2\xB0"; r.in.survey.bendBankNote = "outside +36 cm at 6 m";
    r.in.survey.vol = 2; r.in.survey.origCut = 1200; r.in.survey.origFill = 950;
    r.in.survey.remCut = 300; r.in.survey.remFill = 220; r.in.survey.completePct = 74.5;
    CHECK(r.Button("Survey##survey"));
    CHECK(r.st.surveyOpen);
    r.Frame(2);
    CHECK(r.Button("Close##survey"));
    CHECK(!r.st.surveyOpen);
}

static void TestAddToDrafts() {
    for (int kind : {1,2}) {
        Rig r; r.Left(); r.in.independent = true;
        r.st.edit = true; r.st.placeStick = true; r.st.pen.colour = 1;
        r.Frame(2); r.Clear();
        CHECK(r.Button("Add to: as selected  v##add"));
        CHECK(PressIn(r,Popup(),kind == 1 ? "New road" : "New pad"));
        CHECK(!Popup() && !r.st.edit && !r.st.placeStick && r.st.pen.kind == kind && r.st.pen.colour == -1);
        r.Frame(3);
        r.Click(0, r.Px(10,8));
        CHECK(r.st.pen.draft.size()==1 && r.log.empty());
        r.Cancel();
        CHECK(r.st.pen.draft.empty() && r.log.empty());
    }
}

static void TestEditNoneAndCancel() {
    Rig r; r.Left();
    r.in.selected = 1;
    CHECK(r.Button("Edit") && r.st.edit);
    CHECK(!r.st.placeStick && r.st.addColour == mapview::kAddSel);
    r.Clear();

    // Idle Edit: right-click on open ground does NOT add; right-clicking a stick opens its context menu; dragging moves it.
    r.Click(1, r.Px(10, 8));
    CHECK(r.Count(MapEvent::Add) == 0);
    r.Click(1, r.Px(20, 0));
    CHECK(Popup() != nullptr && r.Count(MapEvent::Add) == 0);
    r.Click(0, r.Px(5, 15)); r.Clear();
    r.Drag(0, r.Px(20, 0), r.Px(22, 0));
    CHECK(r.Count(MapEvent::Move) == 1);
    r.Clear();

    // Activate Place stick: left-click on open ground places a stick, right-click exits Place stick.
    CHECK(r.Button("Place stick##placestk") && r.st.placeStick);
    r.Click(0, r.Px(10, 8));
    CHECK(r.Count(MapEvent::Add) == 1 && r.log.back().area == mapview::kAddSel);
    r.Clear();
    r.Click(1, r.Px(10, 8));
    CHECK(!r.st.placeStick && r.Count(MapEvent::Add) == 0);

    // Pick "None" from the "Add to:" dropdown popup turns placement off; picking a colour activates Place stick.
    CHECK(r.Button("Add to: as selected  v##add") && Popup() != nullptr);
    CHECK(PressIn(r, Popup(), "None  (placement off)##rnone") && r.st.addColour == mapview::kAddNone && !r.st.placeStick);
    CHECK(r.Button("Place stick##placestk") && r.st.placeStick && r.st.addColour == mapview::kAddSel);

    // Cancel / Ctrl+D steps out cleanly: Move all -> Place stick -> Selection.
    r.st.moveAll = true; r.st.placeStick = true; r.in.selected = 1; r.Frame(); r.Clear();
    CHECK(r.Button("Cancel##ecancel") && !r.st.moveAll && r.st.placeStick);
    CHECK(r.Button("Cancel##ecancel") && !r.st.placeStick && r.in.selected == 1);
    r.Click(0, r.Px(10, 8)); // focus map
    r.Cancel();
    CHECK(r.Count(MapEvent::Select) == 1 && r.log.back().stake == size_t(-1) && r.in.selected == size_t(-1));
    CHECK(!mapview::CanCancelEdit(r.st, false, false));

    // Esc during an active single-stick drag cancels only the drag.
    r.in.selected = 1; r.Frame(); r.Clear();
    r.Move(r.Px(20, 0)); r.Button(0, true); r.Move(r.Px(25, 4));
    CHECK(r.st.drag.on && r.st.drag.moved);
    r.Cancel();
    r.Button(0, false); r.Frame();
    CHECK(r.Count(MapEvent::Move) == 0 && r.Count(MapEvent::Select) == 0 && r.in.selected == 1);

    // Middle-click finishes Draw Road (unified confirm/finish).
    StartPen(r, "New road##pen1");
    r.Click(0, r.Px(5, 8));
    r.Click(0, r.Px(15, 10));
    r.Click(2, r.Px(15, 10));
    CHECK(r.Count(MapEvent::PlantMany) == 1 && r.st.pen.kind == 0);
}

static void TestManualHeightDisplay() {
    mapview::MapInput in;
    CHECK(mapview::HeightEntryTitle(in) == "SET HEIGHT");
    in.typingTarget = "Red 2"; in.typed = "14.25"; in.typingCursor = true;
    CHECK(mapview::HeightEntryTitle(in) == "SET HEIGHT  (Red 2)");
    CHECK(mapview::HeightEntryValue(in) == "14.25_ m");
    in.typingCursor = false;
    CHECK(mapview::HeightEntryValue(in) == "14.25  m");
    in.typed = "-3.5"; in.typingCursor = true;
    CHECK(mapview::HeightEntryValue(in) == "-3.5_ m");

    {
        Rig r; r.Left();
        r.in.selected = 1; r.Frame(2);
        CHECK(!(r.st.typingRect.z > r.st.typingRect.x));

        // Active Num5 entry draws visibly in windowed, Focus, and Full-screen (below any full-screen notice).
        r.in.typing = true; r.in.typed = "14.25"; r.in.typingTarget = "Red 2"; r.in.typingCursor = true;
        r.Frame(2);
        CHECK(r.st.typingRect.z > r.st.typingRect.x && r.st.typingRect.w > r.st.typingRect.y);
        CHECK(r.st.typingRect.x >= r.st.canvasMin.x && r.st.typingRect.z <= r.st.canvasMax.x);

        r.st.focus = true; r.Frame(2);
        CHECK(r.st.typingRect.z > r.st.typingRect.x);
        r.st.focus = false;

        r.st.full = true; r.in.notice = "Toast notice"; r.Frame(2);
        CHECK(r.st.noticeDrawn && r.st.typingRect.z > r.st.typingRect.x);
        CHECK(r.st.typingRect.y > r.st.canvasMin.y + 30);
        r.st.full = false; r.in.notice = nullptr;
    }

    // While Num5 typing is active, Enter does not prematurely finish a road drawing.
    {
        Rig r2;
        StartPen(r2, "New road##pen1");
        r2.in.typing = true;
        r2.Click(0, r2.Px(5, 8)); r2.Click(0, r2.Px(15, 10));
        r2.Press(ImGuiKey_Enter);
        CHECK(r2.st.pen.kind == 1 && r2.Count(MapEvent::PlantMany) == 0);
        r2.in.typing = false; r2.Frame();
        CHECK(!(r2.st.typingRect.z > r2.st.typingRect.x));
    }
}

static void TestKeysCardLayer() {
    Rig r;
    r.st.winSet = map_window::Rect{120,120,1200,780};
    r.Frame(2);
    auto* map = ImGui::FindWindowByName("##survey_design_map");
    auto& io = ImGui::GetIO();
    auto frame = [&](bool show) {
        ImGui::NewFrame();
        mapview::Draw(r.st, r.in, &r.open);
        if (show) {
            if (mapview::BeginKeysCard(ImVec2(300,400),520)) ImGui::TextUnformatted("KEYS");
            ImGui::End();
        }
        ImGui::Render();
    };
    // Open, refocus the map, hide and reopen. Check actual renderer order,
    // not just the boolean for the shortcut.
    for (int i = 0; i < 2; ++i) {
        mapview::ToggleFull(r.st);
        frame(false); frame(false);
        CHECK((map->Size.x == io.DisplaySize.x) == (i == 0));
        frame(true); frame(true);
        ImGui::FocusWindow(map);
        frame(true);
        auto* card = ImGui::FindWindowByName("##survey_design_keys");
        CHECK(card && !card->Hidden && card->Pos.x == 300 && card->Size.x == 520);
        CHECK(card && (card->Flags & ImGuiWindowFlags_NoMouseInputs) && GImGui->NavWindow == map);
        // Start the pan inside both windows. The card must let the map
        // receive the entire gesture, even when the map regains focus.
        if (card) {
            const auto x = card->Pos.x + card->Size.x * .75f;
            const auto y = card->Pos.y + card->Size.y * .5f;
            const auto before = r.st.cx;
            io.AddMousePosEvent(x,y); frame(true);
            CHECK(GImGui->HoveredWindow == map);
            io.AddMouseButtonEvent(2,true); frame(true);
            io.AddMousePosEvent(x+40,y); frame(true);
            io.AddMouseButtonEvent(2,false); frame(true);
            CHECK(r.st.cx < before && card->Active && GImGui->NavWindow == map);
        }
        int mapIndex = -1, cardIndex = -1, j = 0;
        for (auto* list : ImGui::GetDrawData()->CmdLists) {
            if (list == map->DrawList) mapIndex = j;
            if (card && list == card->DrawList) cardIndex = j;
            ++j;
        }
        CHECK(mapIndex >= 0 && cardIndex > mapIndex);
        frame(false);
        CHECK(card && !card->Active);
    }
}

static void TestLocalizedLayers() {
    using namespace l10n;
    Rig r; r.Left();
    language = settings_spec::LanguageIndex("zh-CN");
    CHECK(!strcmp(Resolve(LayerContours, nullptr).text, "Contours"));
    const char* path = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
        auto* face = ImGui::GetIO().Fonts->AddFontFromFileTTF(path, 16);
        r.Frame();
        Sentence t{language};
        for (auto msg : {LayerGround, LayerDesign, LayerGradesTip, LayerOpacity, LayerVehicleCycle,
                         LayerTerrainTip, LayerDesignTip, LayerLabelTip, LayerStepTip, LayerHideWorld, LayerHideMap,
                         MapGuestView, MapGuestEdit, MapMinimap, MapMinimapTip})
            CHECK(Resolve(msg, nullptr).font == face);
        const Message presets[] = {LayerHaul, LayerDump, LayerLoader, LayerExcavator, LayerPickup, LayerDozer};
        static_assert(std::size(presets) == turn::kPresets);
        for (int i = 0; i < turn::kPresets; ++i) {
            CHECK(!strcmp(presets[i].text[0], turn::kPreset[i].name));
            CHECK(Format(LayerVehicleTip, nullptr, {t(presets[i])}).font == face);
        }
        CHECK(Format(LayerGradesTip, nullptr, {"4.5", "11"}).text == t(LayerGradesTip, {"4.5", "11"}));
        const auto mini = mapview::SettingCaption(*settings_spec::FindSpec("minimap lines"));
        CHECK(t(mini.label) == t(MapMinimap));
    }
    CHECK(OpenColourMenu(r, 0) && PressIn(r, Popup(), "Hide on the map##dmM"));
    CHECK(r.st.mapHide.Has(0) && !r.in.worldHide.Has(0));
    CHECK(OpenColourMenu(r, 0) && PressIn(r, Popup(), "Show on the map##dmM"));
    CHECK(!r.st.mapHide.Has(0));
    CHECK(OpenColourMenu(r, 0) && PressIn(r, Popup(), "Hide in the world##dmW"));
    CHECK(CountKind(r, MapEvent::World, 0) == 1 && !r.st.mapHide.Has(0));
    r.st.step = 0;  // exercise Auto explicitly, the normal starting interval is 0.5 m
    CHECK(r.Button("###mlay"));
    CHECK(PressIn(r, Popup(), "Contours") && !r.st.contours);
    CHECK(PressIn(r, Popup(), "Step auto##step") && r.st.step == 1);
    CHECK(PressIn(r, Popup(), "Detail: Normal") && r.st.detail == map_perf::Detail::High);
    CHECK(PressIn(r, Popup(), "Ground###opg") && r.st.terrainOpacity == .75f);
    CHECK(r.st.designOpacity == 1 && r.st.annotationOpacity == 1);
    language = 0;
    r.Frame(2);
    CHECK(PressIn(r, Popup(), "Ground###opg") && r.st.terrainOpacity == .5f);
    language = settings_spec::LanguageIndex("zh-CN");
    r.Frame(2);
    CHECK(PressIn(r, Popup(), "haul truck >##vp") && r.st.vehiclesOpen && r.Count(MapEvent::ScanVehicles) == 1);
    language = 0;
}
static void TestLocalizedMapControls() {
    using namespace l10n;
    Rig r;
    language = settings_spec::LanguageIndex("zh-CN");
    CHECK(mapview::HistoryHelp(false, nullptr, "").text == "Nothing to undo. Takes back the whole step (Ctrl+Z with the map focused).");
    CHECK(mapview::RulerReadout({0,0,10}, {20,0,9}).text.find("Grade  -5.00%") != std::string::npos);
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) {
        auto* face = ImGui::GetIO().Fonts->AddFontFromFileTTF(file, 16);
        r.Frame();
        Sentence t{language};
        const auto undo = mapview::HistoryHelp(false, "New Blue road {0}", "F11");
        CHECK(undo.font == face && undo.text == t(HistoryUndoTip, {t(HistoryAction, {t(HistoryUndo), "New Blue road {0}"}), t(HistoryOr, {"F11", "Ctrl+Z"})}));
        CHECK(mapview::HistoryHelp(true, "", "F12").text.find("Ctrl+Shift+Z") != std::string::npos);
        CHECK(mapview::HistoryHelp(false, "\xef\xbf\xbf", "").text.starts_with("Undo: "));
        const auto measure = mapview::RulerReadout({0,0,10}, {20,0,9});
        CHECK(measure.font == face && measure.text.starts_with(t(MapHorizontal, {"20.00 m"})));
        CHECK(measure.text.find(t(MapBearing, {"090.0"})) != std::string::npos);
        CHECK(measure.text.find(t(MapGrade, {"-5.00"})) != std::string::npos);
        CHECK(measure.text.find(t(MapRise, {"-1.00 m"})) != std::string::npos);
        readout::standard = true;
        CHECK(mapview::RulerReadout({0,0,0}, {0,-3.048,0}).text.find("10.00 ft") != std::string::npos);
        ImGui::NewFrame();
        CHECK(mapview::ProjectWarning("Unlinked draft - may not reopen").text == t(SourceUnlinked));
        CHECK(mapview::ProjectWarning("Other status").text == "Other status");
        CHECK(mapview::SettingChoice("volume units", "auto", true).text == t(MapAuto, {"yd3"}));
        CHECK(mapview::SettingChoice("loader capture cm", "60.96", true).text == "2 ft");
        CHECK(mapview::SettingChoice("loader capture cm", "91.44").text == "3 ft");
        CHECK(mapview::SettingChoice("loader capture cm", "30").text == "30 cm");
        readout::standard = false;
        CHECK(mapview::SettingChoice("loader capture cm", "60.96").text == "61 cm");
        CHECK(mapview::SettingChoice("loader capture cm", "91.44", true).text == "91 cm");
        readout::standard = true;
        CHECK(mapview::SettingChoice("volume units", "auto").text == t(MapAutomatic));
        const auto& step = *settings_spec::FindSpec("edit step");
        CHECK(mapview::SettingHelp(step, mapview::SettingCaption(step), "").text == t(MapStepFeetTip));
        language = 0;
        CHECK(mapview::SettingChoice("volume units", "auto").text == "auto");
        language = settings_spec::LanguageIndex("zh-CN");
        CHECK(mapview::SettingChoice("hud corner", "bottom right").text == t(MapBottomRight));
        for (const auto* group : settings_spec::kGroups)
            CHECK(Resolve(mapview::SettingGroup(group), nullptr).font == face);
        for (const auto& spec : settings_spec::kSettings) {
            if (!strcmp(spec.name, "road width m")) continue;  // separate width editor
            const auto caption = mapview::SettingCaption(spec);
            CHECK(Resolve(caption.label, nullptr).font == face);
            CHECK(Resolve(caption.tip, nullptr).font == face);
            CHECK(!strcmp(caption.label.text[0], spec.label) && !strcmp(caption.tip.text[0], spec.help));
        }
        auto help = [](const char* name, const char* key = "") {
            const auto& spec = *settings_spec::FindSpec(name);
            return mapview::SettingHelp(spec, mapview::SettingCaption(spec), key).text;
        };
        CHECK(help("curve radius") == t(SettingFeet, {"6.56", "3280.84", t(SettingRadiusTip)}));
        CHECK(help("design speed kmh") == t(SettingMph, {"124.27", t(SettingSpeedTip)}));
        CHECK(help("off plane tolerance m") == t(SettingDefaultFeet,
            {t(SettingFeet, {"0.07", "6.56", t(SettingOffPlaneTip)}), "0.49"}));
        CHECK(help("bank angle deg") == t(SettingBankTip));
        readout::bankPercent=true;
        CHECK(help("bank angle deg")==t(SettingBankPctTip) && help("bank max deg")==t(SettingMaxBankPctTip));
        CHECK(help("bank units")==t(SettingBankUnitsTip));
        CHECK(std::string(Caption("CROWN %",face).text)==t(UiPropsCrownPct));
        CHECK(std::string(Caption("BANK %",face).text)==t(UiPropsBankPct));
        readout::bankPercent=false;
        CHECK(help("blades follow curves", "F11") == t(SettingShortcut, {t(SettingTrackingTip), "F11"}));
        CHECK(help("blades follow curves") == t(SettingShortcut, {t(SettingTrackingTip), t(SlipUnbound)}));
        CHECK(help("blades follow curves", "\xef\xbf\xbf").starts_with(SettingTrackingTip.text[0]));
        CHECK(mapview::SettingChoice("design vehicle", "haul truck").text == t(LayerHaul));
        CHECK(mapview::SettingChoice("design vehicle", "prototype").text == "prototype");
        readout::standard = false;
        CHECK(help("curve radius") == t(SettingRadiusTip));
        CHECK(help("design speed kmh") == t(SettingSpeedTip));
        auto changed = *settings_spec::FindSpec("cut slope");
        changed.help = "Updated slope help";
        CHECK(mapview::SettingHelp(changed, mapview::SettingCaption(changed), "").text == changed.help);
        CHECK(mapview::ProfileStretchLabel("Leg {1} 5%", true).text == t(ProfileEdited, {"Leg {1} 5%"}));
        CHECK(mapview::ProfileStretchLabel("Leg {1} 5%", false).text == "Leg {1} 5%");
        { paper::Font f(face, paper::kSmall);
          for (auto msg : {SourceStakes, SourceFile, SourcePoints}) CHECK(ImGui::CalcTextSize(msg.text[language]).x <= 115); }
        ImGui::Render();
        readout::standard = false;
    }
    r.Left(); r.in.canSwitchSource = true; r.in.undoLabel = "Road 1"; r.in.redoLabel = "Pad 2"; r.Frame(3);
    CHECK(r.Button("Edit") && r.st.edit);
    CHECK(r.Button("Undo##undo") && r.Count(MapEvent::Undo) == 1);
    CHECK(r.Button("Redo##redo") && r.Count(MapEvent::Redo) == 1);
    CHECK(r.Button("S&D points##source") && r.Count(MapEvent::SwitchSource) == 1);
    CHECK(r.Button("View") && !r.st.edit);
    CHECK(r.Button("###measure") && PressIn(r, Popup(), "Point to point"));
    CHECK(r.st.ruler.mode == mapview::Ruler::Points);
    r.Click(1,r.Mid());
    CHECK(!r.st.ruler.Active());
    language = 0;
}
static void TestSourceSelector() {
    using Choice = mapview::SourceChoice;
    Rig r;
    auto& io = ImGui::GetIO();
    auto frame = [&](bool points, bool sticks, bool freeMouse, bool solo) {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(20, 40));
        ImGui::SetNextWindowSize(ImVec2(270, 100));
        ImGui::Begin("##slip", nullptr, ImGuiWindowFlags_NoDecoration | (freeMouse ? 0 : ImGuiWindowFlags_NoInputs));
        const auto clicked = mapview::SourceSelector(points, sticks, false, solo);
        ImGui::End();
        ImGui::Render();
        return clicked;
    };
    auto click = [&](bool points, bool right, Choice expected, bool sticks=true, bool freeMouse=true, bool solo=true) {
        auto draw = [&] { return frame(points, sticks, freeMouse, solo); };
        draw();
        io.AddMousePosEvent(right ? 218.f : 80.f, 58.f);
        CHECK(draw() == Choice::None);
        io.AddMouseButtonEvent(0, true);
        CHECK(draw() == Choice::None);
        io.AddMouseButtonEvent(0, false);
        CHECK(draw() == expected);
        CHECK(draw() == Choice::None);
    };
    click(false, true, Choice::Points);
    click(true, false, Choice::Configured);
    click(true, false, Choice::Configured, false);
    click(false, false, Choice::None);
    click(true, true, Choice::None);
    click(false, true, Choice::None, true, false);
    click(false, true, Choice::None, true, true, false);
    const char* file = "C:/Windows/Fonts/msyh.ttc";
    if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) io.Fonts->AddFontFromFileTTF(file, 16);
    l10n::language = settings_spec::LanguageIndex("zh-CN");
    click(false, true, Choice::Points);
    click(true, false, Choice::Configured);
    click(true, false, Choice::Configured, false);
    click(false, true, Choice::None, true, true, false);
    l10n::language = 0;
}

// Stand-in for the game's window procedure. Input that makes it past the
// recorder is observable here without touching the desktop or a real game.
static LRESULT CALLBACK TestGameInput(HWND hwnd, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if ((msg >= WM_KEYFIRST && msg <= WM_KEYLAST) || (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST))
        return 77;
    return DefSubclassProc(hwnd, msg, w, l);
}

// A shortcut may open a toolbar menu to reach its command. That menu must never swallow the next shortcut.
static void TestCommandMenus() {
    auto press = [](Rig& r, const char* name) {
        const auto* spec = mapview::BindingSpec(name);
        CHECK(spec && spec->menu);
        if (!spec || !spec->menu) return;
        commands::Begin(spec->setting,spec->menu);
        r.Frame();
        commands::Begin();
    };
    auto open = [] { return GImGui->OpenPopupStack.Size; };
    auto zooms = [&](Rig& r) { const double was = r.st.ppm; press(r,"map zoom in"); return r.st.ppm > was; };
    {
        // Every command behind a toolbar menu, available or not, leaves the next shortcut working.
        size_t count = 0;
        for (const auto& spec : mapview::kKeySpecs) {
            if (!spec.menu || !*spec.menu || std::string_view(spec.setting).starts_with("menu ")) continue;
            Rig r; r.st.edit = true; r.Frame();
            press(r,spec.setting); r.Frame(3);
            const std::string_view name = spec.setting;
            const bool stays = strstr(spec.what,"at pointer") || name == "layer previous opacity" || name == "bake help" ||
                name.starts_with("more clear") || name.ends_with("tolerance") || name == "ramp apply";
            if (!stays && open()) printf("%s left a menu open\n",spec.setting);
            CHECK(stays || !open());
            const bool zoomed = zooms(r);
            if (!zoomed) printf("%s blocked the next shortcut\n",spec.setting);
            CHECK(zoomed && !open());
            ++count;
        }
        CHECK(count > 50);
    }
    {
        Rig r;
        const bool lines = r.st.lines;
        press(r,"map cut fill"); CHECK(r.st.tint && !open());
        press(r,"layer cut fill"); CHECK(!r.st.tint && !open());
        press(r,"layer lines"); press(r,"layer lines"); press(r,"layer lines");
        CHECK(r.st.lines != lines && !open());
        // A menu the player opened stays theirs. Its own shortcut or Cancel closes it.
        press(r,"menu layers"); CHECK(open() == 1);
        press(r,"map cut fill"); CHECK(!r.st.tint && open() == 1);
        CHECK(PressIn(r, Popup(), "Cut / fill") && r.st.tint);
        CHECK(PressIn(r, Popup(), "Cut / fill") && !r.st.tint);
        press(r,"layer lines"); CHECK(r.st.lines == lines && open() == 1);
        CHECK(!zooms(r) && open() == 1);
        press(r,"menu layers"); r.Frame(); CHECK(!open());
        press(r,"menu layers"); CHECK(open() == 1);
        press(r,"map cancel"); r.Frame(); CHECK(!open());
        CHECK(zooms(r));
        // A click takes over a menu that a shortcut left open earlier.
        press(r,"quantities tolerance"); CHECK(open() == 1);
        press(r,"menu quantities"); r.Frame(); CHECK(!open());
        CHECK(r.Hover("Quantities  v###mqty"));
        r.Click(0,ImGui::GetIO().MousePos); CHECK(open() == 1);
        CHECK(!zooms(r) && open() == 1);
        r.in.typing = true; press(r,"map cancel"); r.in.typing = false; CHECK(open() == 1);
        press(r,"map cancel"); r.Frame(); CHECK(!open());
    }
    {
        // The value is only visible in the menu, so it stays up until the next command.
        Rig r;
        const double tolerance = r.st.tolerance;
        press(r,"quantities tolerance"); CHECK(r.st.tolerance != tolerance && open() == 1);
        press(r,"quantities previous tolerance"); CHECK(Near(r.st.tolerance,tolerance) && open() == 1);
        const bool contours = r.st.contours;
        press(r,"layer contours"); CHECK(r.st.contours != contours && !open()); // straight from one menu to another
    }
    {
        // Two presses clear the design. Anything in between disarms it.
        Rig r; r.st.edit = true; r.Frame(); r.Clear();
        press(r,"more clear all"); CHECK(r.st.clearAllArm && open() == 1 && !r.Count(MapEvent::ClearAll));
        CHECK(zooms(r) && !r.st.clearAllArm);
        press(r,"more clear all"); CHECK(!r.Count(MapEvent::ClearAll));
        press(r,"map cancel"); r.Frame(); CHECK(!open() && !r.st.clearAllArm && r.st.edit);
        press(r,"more clear all"); press(r,"more clear all");
        CHECK(r.Count(MapEvent::ClearAll) == 1 && !open());
    }
    {
        Rig r;
        press(r,"bake help"); CHECK(r.st.bakeHelp && open() == 1);
        press(r,"bake help"); CHECK(!r.st.bakeHelp && !open());
    }
    {
        // The editor previews the whole result, including INI alternatives it keeps.
        Rig r;
        r.in.bindingValue = [](const char* name) { return std::string(strcmp(name,"map fit") ? "none" : "Ctrl+K or Ctrl+J or Mouse4"); };
        r.st.keysOpen = r.st.controlsOpen = true;
        mapview::EditBinding(r.st.keyEditor,r.in,"map fit",false);
        r.st.keyEditor.slot = 1;
        r.st.keyEditor.Select(keybind::Parse("Ctrl+L"));
        std::string text;
        r.Frame(2,&text);
        CHECK(text.find("Ctrl+L or Ctrl+J or Mouse4") != std::string::npos);
    }
}

static void TestActionBindings() {
    Rig r;
    auto press = [&](const char* name) {
        const auto* spec = mapview::BindingSpec(name);
        CHECK(spec && spec->menu);
        if (!spec || !spec->menu) return;
        commands::Begin(spec->setting,spec->menu);
        r.Frame();
        commands::Begin(); // same end-of-frame discard as the host
    };
    size_t count=0;
    for (const auto& entry : mapview::kKeySpecs) {
        if (!mapview::EditableKey(entry)) continue;
        ++count;
        CHECK(mapview::BindingSpec(entry.setting)==&entry);
        controller::Bindings assigned, loaded;
        controller::Button button{"00112233445566778899AABBCCDDEEFF",128};
        CHECK(assigned.Assign(entry.setting,button.Encode()).empty());
        loaded.Load(assigned.Encode(),mapview::BindingSpec);
        CHECK(loaded.Get(entry.setting,button.device)==button);
    }
    CHECK(count>=489);
    const double ppm = r.st.ppm;
    press("map zoom in"); CHECK(r.st.ppm > ppm);
    press("map zoom out"); CHECK(Near(r.st.ppm,ppm));
    press("cycle world side slopes");
    CHECK(r.Count(MapEvent::Setting)==1 && r.log.back().name=="world side slopes" && r.log.back().value=="off");
    r.Clear();
    press("cycle minimap lines");
    CHECK(r.Count(MapEvent::Setting)==1 && r.log.back().name=="minimap lines");
    r.Clear();
    press("map edit"); CHECK(r.st.edit);
    r.Left();
    r.Move(r.Px(0,0));
    press("map drag point"); CHECK(r.st.drag.on);
    r.Move(r.Px(5,3)); press("map cancel");
    CHECK(!r.st.drag.on && !r.Count(MapEvent::Move));
    r.Move(r.Px(0,0)); press("map drag point"); r.Move(r.Px(5,3)); press("map drag point");
    CHECK(r.Count(MapEvent::Move)==1);
    r.Clear();
    press("map edit"); CHECK(!r.st.edit); // one action goes both ways
    press("map edit"); CHECK(r.st.edit);
    r.st.moveAll = true; r.st.clearArm = 0;
    press("map edit"); CHECK(!r.st.edit && !r.st.moveAll && r.st.clearArm == -1);
    press("map view"); CHECK(!r.st.edit); // hidden, but an older binding still only goes to View
    press("map edit"); press("map view"); CHECK(!r.st.edit);
    r.st.pen.kind = 1; press("map edit"); CHECK(!r.st.edit && !r.st.pen.kind); // drawing counts as editing
    r.st.pen.kind = 1; r.st.pen.draft.push_back({5,12,5});
    press("map edit"); CHECK(r.st.pen.kind == 1 && r.st.pen.draft.size() == 1); // never drops a draft
    r.st.pen = {};
    const bool independent = r.in.independent, fromSticks = r.in.fromSticks;
    r.in.independent = false; r.in.fromSticks = true; r.in.isMultiplayer = true; r.in.syncPlayer = 2; r.in.followingHost = true;
    press("map edit"); CHECK(!r.st.edit); // a shared view cannot enter Edit
    r.in.isMultiplayer = r.in.followingHost = false; r.in.syncPlayer = 0;
    press("map edit"); CHECK(r.st.edit); press("map edit"); CHECK(!r.st.edit);
    r.in.independent = independent; r.in.fromSticks = fromSticks;
    CHECK(!mapview::Offered(*mapview::BindingSpec("map view")));
    CHECK(mapview::Offered(*mapview::BindingSpec("map edit")));
    CHECK(!strcmp(mapview::BindingSpec("map edit")->defaultKey,"none"));
    press("map delete"); press("map edit");
    CHECK(!r.Count(MapEvent::DeleteMany));
    r.in.typing = true;
    press("map zoom in"); r.in.typing = false;
    r.Frame(); CHECK(Near(r.st.ppm,6));
    const bool old = r.st.contours;
    press("layer contours"); CHECK(old != r.st.contours);
    r.Frame(); CHECK(old != r.st.contours);
    r.Cancel();
    r.st.keysOpen = r.st.controlsOpen = true;
    std::string list;
    r.Frame(3,&list);
    CHECK(list.find("Common & assigned") != list.npos);
    CHECK(list.find("Overlay type (depth / see-through)") != list.npos);
    CHECK(list.find("Ctrl+Shift+F3") != list.npos && list.find("Ctrl+Shift+B") != list.npos);
    CHECK(list.find("Map pan west") == list.npos && list.find("Fit design to map") != list.npos);
    r.in.trackingShortcut="Ctrl+T";
    r.in.trackingControl="Hitch";
    mapview::OpenControls(r.st,"follow curves");
    r.Frame(2,&list);
    CHECK(list.find("Hitch")!=list.npos);
    r.in.trackingControl.clear();
    r.Frame(2,&list);
    CHECK(list.find("Hitch")==list.npos);
    mapview::OpenControls(r.st);
    r.st.controlCategory = "*";
    r.Frame(2,&list);
    CHECK(list.find("Map pan west") != list.npos);
    CHECK(list.find("Overlay type (depth / see-through)") == list.rfind("Overlay type (depth / see-through)"));
    mapview::OpenControls(r.st,"map pan west");
    r.Frame(2,&list);
    CHECK(list.find("Map pan west") != list.npos);
    r.in.bindingValue = [](const char* name) -> std::string {
        if (!strcmp(name,"map pan west")) return "Alt+P";
        if (!strcmp(name,"show in world")) return "Alt+O or Mouse5";
        return "none";
    };
    mapview::OpenControls(r.st);
    r.Frame(2,&list);
    CHECK(list.find("Map pan west") != list.npos && list.find("Alt+P") != list.npos);
    CHECK(list.find("Alt+Shift+O") != list.npos && list.find("Shift+Mouse5") != list.npos);
    CHECK(list.find("Ctrl+Shift+F3") == list.npos);
    r.in.bindingValue = nullptr;
    mapview::OpenControls(r.st,"ctrl+shift+f3");
    r.Frame(3,&list);
    CHECK(list.find("Overlay type (depth / see-through)") != list.npos && list.find("survey slip") == list.npos);
    auto* window = ImGui::FindWindowByName("##survey_design_map");
    auto* controls = ImGui::TableFindByID(window->GetID("##controls"));
    CHECK(controls);
    if (controls) {
        r.Click(0,ImVec2(controls->Columns[1].WorkMinX+6,controls->RowPosY2-8));
        r.Frame(2,&list);
        CHECK(r.st.keyEditor.setting == "world depth toggle" && r.st.keyEditor.draft.key.empty());
        CHECK(list.find("This cell sets an extra shortcut.") != list.npos);
    }
    mapview::OpenControls(r.st,"minimap");
    r.Frame(2);
    CHECK(r.st.keyEditor.setting.empty());
    const controller::Button a{"00112233445566778899AABBCCDDEEFF",0}, b{"00112233445566778899AABBCCDDEE00",0};
    CHECK(mapview::DeviceButton(r.in,a)!=mapview::DeviceButton(r.in,b));
    controller::Bindings sticks;
    r.in.controllers = &sticks;
    CHECK(sticks.Assign("minimap zoom in",a.Encode()).empty());
    CHECK(sticks.Assign("minimap zoom out",b.Encode()).empty());
    CHECK(!sticks.Assign("map fit",a.Encode()).empty());
    const controller::Button extra{a.device,3};
    CHECK(sticks.Assign("map pan west",extra.Encode()).empty());
    const controller::Button overlay{a.device,20}, direct{b.device,4};
    CHECK(sticks.Assign("show in world",overlay.Encode()).empty());
    CHECK(sticks.Assign("world depth toggle",direct.Encode()).empty());
    // Wrapped cells only draw when visible. Bring each assigned row into view.
    mapview::OpenControls(r.st,"map pan west");
    r.Frame(2,&list);
    CHECK(list.find("Map pan west") != list.npos && list.find("Button 4") != list.npos);
    mapview::OpenControls(r.st,"ctrl+shift+f3");
    r.Frame(2,&list);
    CHECK(list.find(sticks.Label(direct)) < list.find("Shift+" + sticks.Label(overlay)));
    CHECK(list.find("Shift+" + sticks.Label(overlay)) != list.npos);
    mapview::OpenControls(r.st,"minimap");
    std::string text;
    r.Frame(1,&text);
    CHECK(text.find("zoom in on minimap")!=std::string::npos);
    CHECK(text.find("zoom out on minimap")!=std::string::npos);
    CHECK(text.find("Fit design to map")==std::string::npos);
    CHECK(text.find(a.device)!=text.npos && text.find(b.device)!=text.npos);
    CHECK(text.find("Stick 1 Button 1") != text.npos && text.find("Stick 2 Button 1") != text.npos);
    // The first item of this section is filtered out. Keep exactly one heading.
    const auto first = text.find("PANELS & VIEW");
    CHECK(first != text.npos && first < text.find("zoom in on minimap"));
    CHECK(first == text.rfind("PANELS & VIEW"));
    CHECK(text.find("S&D POINTS") == text.npos);
    strcpy_s(r.st.controlSearch,"Fit design to map");
    r.Frame(2,&text);
    CHECK(text.find("Fit design to map")!=std::string::npos);
    CHECK(text.find("zoom in on minimap")==std::string::npos);
    r.st.controlCategory = "EDIT STICKS";
    r.in.independent = true;
    r.Frame(2,&text);
    CHECK(text.find("No matching actions") != text.npos);
    r.st.controlSearch[0] = 0;
    r.Frame(2,&text);
    CHECK(text.find("EDIT POINTS") != text.npos && text.find("EDIT STICKS") == text.npos);
    CHECK(text.find("raise by edit step") != text.npos);
    r.in.controllers = nullptr;
}

static void TestDuplicateShortcuts() {
    Rig r(ImVec2(2560,1440));
    r.st.full = true;
    const char* note = "Some shortcuts are used by more than one action.";
    std::string list;
    // The shipped defaults never overlap.
    mapview::OpenControls(r.st);
    r.Frame(3,&list);
    CHECK(list.find(note) == list.npos && list.find("Also used by") == list.npos);

    static std::string fit, showMap;
    fit = "Alt+P or Mouse4"; showMap = "none";
    r.in.bindingValue = [](const char* name) -> std::string {
        if (!strcmp(name,"map fit")) return fit;
        if (!strcmp(name,"show map")) return showMap;
        if (!strcmp(name,"to ground")) return "Alt+Shift+P";   // the loader also fires Alt+P with Shift held
        if (!strcmp(name,"map edit")) return "Alt+J";
        // These presets are never active together.
        if (!strcmp(name,"select target") || !strcmp(name,"select target alternate")) return "Mouse5";
        return "none";
    };
    const controller::Button a{"00112233445566778899AABBCCDDEEFF",0}, b{"00112233445566778899AABBCCDDEE00",0};
    controller::Bindings sticks;
    // The same number on another stick is a different button.
    sticks.Load("map edit=" + b.Encode() + "\nmap fit=" + a.Encode() + "\nnearest stake=" + a.Encode() + "\n",mapview::BindingSpec);
    r.in.controllers = &sticks;
    mapview::AssignedKeys all;
    mapview::Refresh(all,r.in);
    const auto shared = mapview::FindDuplicates(all,&sticks);
    const auto *fitSpec = mapview::BindingSpec("map fit"), *ground = mapview::BindingSpec("to ground"),
               *nearest = mapview::BindingSpec("nearest stake");
    CHECK(shared.size() == 3);
    CHECK((shared.at(fitSpec) == mapview::Duplicates{ground,nullptr,nearest}));
    CHECK((shared.at(ground) == mapview::Duplicates{fitSpec,nullptr,nullptr}));
    CHECK((shared.at(nearest) == mapview::Duplicates{nullptr,nullptr,fitSpec}));

    r.Frame(2,&list);
    CHECK(list.find(note) != list.npos);
    r.st.controlCategory = "!";
    r.st.resetControlScroll = true;
    r.Frame(3,&list);
    CHECK(list.find("Fit design to map") != list.npos && list.find("Snap selected point to ground") != list.npos);
    CHECK(list.find("Also used by Snap selected point to ground") != list.npos);
    CHECK(list.find("Also used by nearest stake") != list.npos);
    CHECK(list.find("Map edit") == list.npos);

    // Clear in the row removes only this action's button, without opening the editor.
    mapview::OpenControls(r.st,"Fit design to map");
    r.Frame(3);
    auto* window = ImGui::FindWindowByName("##survey_design_map");
    auto* table = ImGui::TableFindByID(window->GetID("##controls"));
    CHECK(table);
    if (!table) return;
    r.Clear();
    const float top = table->RowPosY1 + table->RowCellPaddingY + ImGui::GetFontSize()*.5f;
    r.Click(0,ImVec2(table->Columns[3].WorkMaxX-8,top));
    CHECK(r.Count(MapEvent::BindController) == 1 && r.log.back().name == "map fit" && r.log.back().value == "-" + a.Encode());
    CHECK(r.st.keyEditor.setting.empty());
    CHECK(sticks.Clear("map fit",a));
    r.Frame(2,&list);
    CHECK(list.find("Also used by nearest stake") == list.npos);
    CHECK(list.find("Also used by Snap selected point to ground") != list.npos);
    fit = "Mouse4";
    mapview::OpenControls(r.st);
    r.Frame(3,&list);
    CHECK(list.find(note) == list.npos);

    // The editor names the other action before Save.
    mapview::EditBinding(r.st.keyEditor,r.in,"map fit");
    r.st.keyEditor.slot = 1;
    r.st.keyEditor.input = keybind::Editor::Ready;
    r.st.keyEditor.Select(keybind::Parse("Alt+J"));
    r.Frame(2,&list);
    CHECK(list.find("Already used by Toggle View / Edit.") != list.npos);
    CHECK(r.HoverIn(Named("##bindingEditor"),"Save##binding") && GImGui->HoveredIdIsDisabled);
    // Clear other & save names the shortcut to take and keeps this action's mouse button.
    r.Clear();
    CHECK(r.HoverIn(Named("##bindingEditor"),"Clear other & save##binding") && !GImGui->HoveredIdIsDisabled);
    r.Button(0,true); r.Button(0,false); r.Frame();
    CHECK(r.Count(MapEvent::Rebind) == 1 && r.log.back().name == "map fit" &&
          r.log.back().value == "Mouse4 or Alt+J" && r.log.back().takeKey == "Alt+J");
    // Alt+Shift+P is a different shortcut that still clashes, so the message shows it.
    r.st.keyEditor.Select(keybind::Parse("Alt+P"));
    r.Frame(2,&list);
    CHECK(list.find("(Alt+Shift+P)") != list.npos);
    // The map must keep a shortcut. Offer the button only when it has another one.
    showMap = "Alt+K";
    r.st.keyEditor.Select(keybind::Parse("Alt+K"));
    r.Frame(2,&list);
    CHECK(list.find("Change or clear that shortcut first.") != list.npos);
    CHECK(!r.HoverIn(Named("##bindingEditor"),"Clear other & save##binding"));
    showMap = "Alt+K or Ctrl+M";
    r.Frame(2,&list);
    CHECK(r.HoverIn(Named("##bindingEditor"),"Clear other & save##binding"));
    mapview::Refresh(all,r.in);
    const auto displaced = mapview::TakenBy(all,*fitSpec,keybind::Parse("Alt+K"));
    CHECK(displaced.size() == 1 && displaced[0].kept == "Ctrl+M" && displaced[0].lost == "Alt+K");
    showMap = "none";
    r.Frame(2,&list);
    CHECK(list.find("Already used by") == list.npos);
    CHECK(r.HoverIn(Named("##bindingEditor"),"Save##binding") && !GImGui->HoveredIdIsDisabled);
}

static void TestOfferedActions() {
    for (const auto name : mapview::kOffered) CHECK(mapview::BindingSpec(std::string(name)) != nullptr);
    int offered = 0;
    for (const auto& spec : mapview::kKeySpecs)
        if (mapview::EditableKey(spec)) {
            offered += mapview::Offered(spec);
            // Nothing with a default shortcut or on the short list can disappear.
            if (strcmp(spec.defaultKey,"none") || mapview::CommonControl(spec)) CHECK(mapview::Offered(spec));
        }
    CHECK(offered > 100 && offered < 140);

    Rig r(ImVec2(2560,1440));
    r.st.full = true;
    static std::string key;
    key = "none";
    r.in.bindingValue = [](const char* name) { return !strcmp(name,"cycle bank units") ? key : std::string("none"); };
    controller::Bindings sticks;
    r.in.controllers = &sticks;
    std::string list;
    auto find = [&](const char* setting, const char* label) {
        mapview::OpenControls(r.st,setting);
        r.Frame(3,&list);
        return list.find(label) != list.npos;
    };
    const auto* units = mapview::BindingSpec("cycle bank units");
    CHECK(units && !find("cycle bank units",units->what) && list.find("No matching actions") != list.npos);
    key = "Alt+U";   // assigned before the list was shortened
    CHECK(find("cycle bank units",units->what) && list.find("Alt+U") != list.npos);
    r.st.controlSearch[0] = 0;
    r.Frame(2,&list);
    CHECK(list.find(units->what) != list.npos);   // Common & assigned
    key = "none";
    const controller::Button a{"00112233445566778899AABBCCDDEEFF",0};
    CHECK(sticks.Assign("cycle bank units",a.Encode()).empty());
    CHECK(find("cycle bank units",units->what));
    CHECK(sticks.Clear("cycle bank units",a));
    CHECK(!find("cycle bank units",units->what));
}

static void TestOverlayControllerCell() {
    const int oldLanguage = l10n::language;
    const int zh = settings_spec::LanguageIndex("zh-CN");
    for (int language : {0, zh}) {
        for (const ImVec2 display : {ImVec2(2560,1440), ImVec2(700,900)}) {
            Rig r(display);
            r.st.full = true;
            if (language && GetFileAttributesA("C:/Windows/Fonts/msyh.ttc") != INVALID_FILE_ATTRIBUTES)
                ImGui::GetIO().Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyh.ttc",16);
            l10n::language = language;
            r.in.settings.language = language ? "zh-CN" : "en";
            controller::Bindings saved, loaded;
            const controller::Button linked{"00112233445566778899AABBCCDDEEFF",20};
            const controller::Button other{"00112233445566778899AABBCCDDEE00",11};
            CHECK(saved.Assign("show in world",linked.Encode()).empty());
            r.in.controllers = &loaded;
            r.in.deviceName = [language](const controller::Button& button) {
                return std::string(160,'X') + (language ? "\xE6\x91\x87\xE6\x9D\x86 " : "123 Model ") +
                    (button.device.ends_with("EEFF") ? "LinkedDevice" : "OtherDevice");
            };
            const controller::Button same{linked.device,11}, replacement{other.device,14};
            CHECK(saved.Assign("world depth toggle",same.Encode()).empty());
            for (const auto& direct : {same, other, replacement}) {
                CHECK(saved.Assign("world depth toggle",direct.Encode()).empty());
                const auto encoded = saved.Encode();
                loaded.Load(encoded,mapview::BindingSpec);
                CHECK(loaded.Get("show in world",linked.device) == linked);
                CHECK(loaded.Get("world depth toggle",direct.device) == direct);
                CHECK(loaded.Get("world depth toggle",same.device) == same);
                mapview::OpenControls(r.st,"ctrl+shift+f3");
                r.Frame(3);
                auto* window = ImGui::FindWindowByName("##survey_design_map");
                auto* table = window ? ImGui::TableFindByID(window->GetID("##controls")) : nullptr;
                CHECK(table);
                if (!table) continue;
                if (display.x < 800) {
                    CHECK(table->InnerWindow->ScrollMax.x > 0);
                    ImGui::SetScrollX(table->InnerWindow,table->InnerWindow->ScrollMax.x);
                }
                // Each device has its own row, so a long list can need scrolling to reach the last one.
                std::string rendered, below;
                r.Frame(2,&rendered);
                ImGui::SetScrollY(table->InnerWindow,table->InnerWindow->ScrollMax.y);
                r.Frame(3,&below);
                rendered += below;
                const auto directText = mapview::DeviceButton(r.in,direct);
                if (language && GetFileAttributesA("C:/Windows/Fonts/msyh.ttc") != INVALID_FILE_ATTRIBUTES)
                    CHECK(l10n::Supports(mapview::ControllerFont(directText),directText.c_str()));
                const auto linkedText = "Shift+" + mapview::DeviceButton(r.in,linked);
                const auto first = rendered.find(directText);
                CHECK(first != rendered.npos && rendered.find(linkedText,first) != rendered.npos);
                CHECK(rendered.find(mapview::DeviceButton(r.in,same)) != rendered.npos);
                CHECK(rendered.find(direct.device) != rendered.npos && rendered.find(linked.device) != rendered.npos);
                if (direct == replacement) CHECK(rendered.find(mapview::DeviceButton(r.in,other)) == rendered.npos);
                CHECK(table->Columns[3].IsVisibleX);
                CHECK(table->RowPosY2 - table->RowPosY1 > 3 * ImGui::GetFontSize());
                // Scroll the last wrapped line into the visible part of the controller cell.
                auto* inner = table->InnerWindow;
                ImGui::SetScrollY(inner,inner->ScrollMax.y);
                r.Frame(3);
                const ImVec2 hit(table->Columns[3].WorkMaxX-8,table->RowPosY2-8);
                CHECK(inner->InnerClipRect.Contains(hit));
                r.Click(0,hit);
                CHECK(r.st.keyEditor.setting == "world depth toggle" && r.st.keyEditor.gamepad);
                CHECK(loaded.Encode() == encoded);
            }
            if (display.x < 800) {
                // A third direct device and long model names must still leave a reachable editor footer.
                const controller::Button third{"FF112233445566778899AABBCCDDEE00",3};
                CHECK(loaded.Assign("world depth toggle",third.Encode()).empty());
                r.in.buttonPress = controller::Button{third.device,6};
                r.Frame(); r.in.buttonPress = {}; r.Frame(3);
                auto* editor = Named("##bindingEditor");
                CHECK(editor && editor->ScrollMax.y > 0);
                if (editor) {
                    ImGui::SetScrollY(editor,editor->ScrollMax.y);
                    r.Frame(3);
                    std::string summary;
                    r.Frame(1,&summary);
                    CHECK(summary.find(mapview::DeviceButton(r.in,third)) != summary.npos);
                    CHECK(summary.find(mapview::DeviceButton(r.in,{third.device,6})) != summary.npos);
                    CHECK(r.HoverIn(editor,"Save##controller") && !GImGui->HoveredIdIsDisabled);
                    CHECK(r.HoverIn(editor,"Cancel##controller"));
                    r.Button(0,true); r.Button(0,false); r.Frame();
                    CHECK(r.st.keyEditor.setting.empty() && loaded.Get("world depth toggle",third.device)==third);
                }
            }
            CHECK(saved.Clear("world depth toggle",replacement));
            loaded.Load(saved.Encode(),mapview::BindingSpec);
            CHECK(loaded.Get("world depth toggle",replacement.device).device.empty());
            CHECK(loaded.Get("world depth toggle",same.device) == same);
            CHECK(loaded.Get("show in world",linked.device) == linked);
            l10n::language = oldLanguage;
        }
    }
}

static void TestKeybindsPanel() {
    mapview::MapInput in;
    const mapview::KeySpec* typeSpec = nullptr;
    const mapview::KeySpec* mapCtrl = nullptr;
    const mapview::KeySpec* keysSpec = nullptr;
    const mapview::KeySpec* trackSpec = nullptr;
    const mapview::KeySpec* radialSpec = nullptr;
    const mapview::KeySpec* pointsSpec = nullptr;
    const mapview::KeySpec* boxSpec = nullptr;
    for (const auto& s : mapview::kKeySpecs) {
        if (s.setting && strcmp(s.setting, "type height") == 0) typeSpec = &s;
        if (!s.setting && strcmp(s.what, "select / multi-select") == 0) mapCtrl = &s;
        if (s.setting && strcmp(s.setting, "show keys") == 0) keysSpec = &s;
        if (s.setting && strcmp(s.setting, "follow curves") == 0) trackSpec = &s;
        if (s.setting && strcmp(s.setting, "radial key") == 0) radialSpec = &s;
        if (s.setting && strcmp(s.setting, "independent design") == 0) pointsSpec = &s;
        if (!s.setting && strcmp(s.defaultKey, "Shift+drag") == 0) boxSpec = &s;
    }
    CHECK(boxSpec && strcmp(boxSpec->what, "left adds, right replaces") == 0);
    CHECK(pointsSpec != nullptr);
    CHECK(radialSpec && mapview::ResolveKeySpec(*radialSpec, in) == "R");
    CHECK(mapview::KeyLabel("Ctrl+Shift+T", true) == "Ctrl+Shift+T");
    CHECK(mapview::KeyLabel("", true) == "none" && mapview::KeyLabel("none", true) == "none");
    if (pointsSpec) {
        CHECK(mapview::ResolveKeySpec(*pointsSpec, in) == "Ctrl+F6");
        CHECK(strcmp(pointsSpec->what, "switch design source") == 0);
        mapview::MapInput custom;
        custom.keyName = [](const char*) -> std::string { return "Alt+P"; };
        CHECK(mapview::ResolveKeySpec(*pointsSpec, custom) == "Alt+P");
        custom.keyName = [](const char*) -> std::string { return ""; };
        CHECK(mapview::ResolveKeySpec(*pointsSpec, custom) == "none");
    }
    mapview::MapInput project; project.independent = true;
    const char* nativeOnly[] = {"group owners"};
    for (const char* name : nativeOnly) {
        const mapview::KeySpec* found = nullptr;
        for (const auto& s : mapview::kKeySpecs) if (s.setting && !strcmp(s.setting,name)) found = &s;
        CHECK(found && mapview::ShowKeySpec(*found,in) && !mapview::ShowKeySpec(*found,project));
        project.isMultiplayer=true;
        CHECK(found && mapview::ShowKeySpec(*found,project));
        project.isMultiplayer=false;
    }
    for (const auto& s : mapview::kKeySpecs) {
        if (!s.setting && !strcmp(s.defaultKey,"Ctrl+Shift+click")) CHECK(mapview::ShowKeySpec(s,in) && mapview::ShowKeySpec(s,project));
        if (s.setting && !strcmp(s.setting,"bake bank to pad")) CHECK(mapview::ShowKeySpec(s,project));
        if (s.setting && (!strcmp(s.setting,"place curve sticks") || !strcmp(s.setting,"loop stick later")))
            CHECK(mapview::ShowKeySpec(s,project) && mapview::ShowKeySpec(s,in));
        if (s.setting && !strcmp(s.setting,"next colour")) CHECK(!strcmp(mapview::KeySpecAction(s,project),"next element"));
        if (s.setting && !strcmp(s.setting,"level colour")) CHECK(!strcmp(mapview::KeySpecAction(s,project),"level the element"));
        if (!s.setting && !strcmp(s.defaultKey,"Edit: Place stick / point"))
            CHECK(mapview::ResolveKeySpec(s,project)=="Edit: Place point" && mapview::ResolveKeySpec(s,in)=="Edit: Place stick");
    }
    CHECK(!strcmp(mapview::KeySpecGroup("EDIT STICKS",project),"EDIT POINTS"));
    CHECK(!strcmp(mapview::KeySpecGroup("STAKEOUT & PICKING",project),"POINTS & PICKING"));
    CHECK(!strcmp(mapview::KeySpecGroup("EDIT STICKS",in),"EDIT STICKS"));
    CHECK(typeSpec != nullptr && mapCtrl != nullptr && keysSpec != nullptr && trackSpec != nullptr);
    if (typeSpec && mapCtrl && keysSpec && trackSpec) {
        CHECK(mapview::ResolveKeySpec(*typeSpec, in) == "Num5");
        CHECK(mapview::ResolveKeySpec(*mapCtrl, in) == "Left-click / Ctrl+click");
        CHECK(mapview::ResolveKeySpec(*keysSpec, in) == "Ctrl+End");
        CHECK(mapview::ResolveKeySpec(*trackSpec, in) == "Ctrl+T");
        in.keyName = [](const char* n) -> std::string { return strcmp(n, "type height") == 0 ? "F7" : ""; };
        CHECK(mapview::ResolveKeySpec(*typeSpec, in) == "F7");
        for (const auto& s : mapview::kKeySpecs)
            if (s.setting && strcmp(s.setting, "show map") == 0)
                CHECK(mapview::ResolveKeySpec(s, in) == "none");
    }

    Rig r;
    CHECK(!r.st.keysOpen);
    r.st.focus = true; r.Frame();
    CHECK(r.Button("Keys F1##mkeys") && r.st.keysOpen && !r.st.focus);
    r.Frame(2);
    CHECK(Named("##keybinds") != nullptr);
    r.st.controlCategory = "DEBUG";
    CHECK(r.Button("Controls & bindings##allControls"));
    CHECK(r.st.controlsOpen && r.st.controlCategory.empty() && r.st.keyEditor.setting.empty());
    std::string rows;
    r.Frame(2,&rows);
    CHECK(rows.find("PANELS & VIEW") < rows.find("survey slip"));
    CHECK(rows.find("S&D POINTS") < rows.find("S&D contour tracking"));
    const auto previousPreset = r.in.keyMouse;
    r.in.keyMouse = mapview::KeyMousePreset::Right;
    mapview::OpenControls(r.st, "right mouse mode");
    r.Frame(3,&rows);
    CHECK(rows.find("clear selection (right mouse mode)") != rows.npos);
    CHECK(rows.find("3-button select / hold radial") == rows.npos);
    r.in.keyMouse = previousPreset;
    CHECK(r.Button("Key reference##backToKeys") && !r.st.controlsOpen);
    // Clicking a shortcut in the reference filters the same table, without starting capture.
    mapview::OpenControls(r.st,"show map");
    r.Frame(3,&rows);
    CHECK(rows.find("map window") != rows.npos && rows.find("survey slip") == rows.npos);
    auto* mapWindow = ImGui::FindWindowByName("##survey_design_map");
    auto* bindings = ImGui::TableFindByID(mapWindow->GetID("##controls"));
    CHECK(bindings && bindings->ColumnsCount == 4 && !r.st.keyEditor.Capturing());
    if (!bindings) return;
    const float x = bindings->Columns[1].WorkMinX + 6;
    const float y = bindings->RowPosY2 - 8;
    r.Click(0,ImVec2(x,y));
    r.Frame(2);
    CHECK(r.st.keyEditor.setting == "show map" && r.st.keyEditor.slot == 1 && r.st.keyEditor.draft.Text() == "Ctrl+M");
    auto editButton = [&](const char* label) {
        if (!r.HoverIn(Named("##bindingEditor"),label)) return false;
        r.Button(0,true); r.Button(0,false); r.Frame();
        return true;
    };
    using Editor = keybind::Editor;
    auto& edit = r.st.keyEditor;
    CHECK(edit.input == Editor::Listening);
    for (const auto& choice : mapview::kRadialChoices) {
        r.Clear();
        CHECK(editButton(choice.label));
        CHECK(r.Count(MapEvent::Setting) == 1 && r.log.back().name == "radial mouse" && r.log.back().value == choice.value);
        CHECK(!r.Count(MapEvent::Rebind) && edit.input == Editor::Ready && edit.draft.Text() == "Ctrl+M");
        r.in.keyMouse = mapview::KeyMouse(choice.value);
        CHECK(r.in.keyMouse == choice.preset);
        r.Clear();
        CHECK(editButton(choice.label) && !r.Count(MapEvent::Setting));
    }
    CHECK(editButton("Press a key##record") && edit.input == Editor::Listening);
    r.Clear();
    HWND window = CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,nullptr,nullptr);
    CHECK(window && SetWindowSubclass(window, TestGameInput, 1, 0));
    keybind::BindingCapture recorder;
    auto send = [&](UINT msg, WPARAM w, LPARAM l = 0) { return SendMessageW(window,msg,w,l); };
    auto frame = [&] {
        r.in.bindingStroke = recorder.Read();
        r.Frame();
        r.in.bindingStroke = {};
        if (!edit.Capturing()) recorder.Stop();
    };
    auto key = [&](unsigned vk, bool down) {
        CHECK(send(down ? WM_KEYDOWN : WM_KEYUP,vk) == 0);
        frame();
    };
    auto press = [&](unsigned vk) { key(vk,true); key(vk,false); };
    CHECK(send(WM_KEYDOWN,'A') == 77);
    CHECK(!recorder.Start(nullptr) && recorder.Start(window));
    CHECK(send(WM_KEYUP,'A') == 77); // release a pre-existing game key
    CHECK(send(WM_LBUTTONDOWN,0) == 77); // UI remains clickable
    key(VK_CONTROL,true); key(VK_MENU,true);
    CHECK(edit.input == Editor::Listening && edit.draft.Text() == "Ctrl+M");
    CHECK(send(WM_SYSKEYDOWN,'P') == 0);
    frame();
    CHECK(edit.input == Editor::Releasing && edit.draft.Text() == "Ctrl+Alt+P");
    CHECK(send(WM_SYSKEYDOWN,'P',1L<<30)==0 && send(WM_SYSCHAR,'p')==0);
    CHECK(send(WM_SYSKEYUP,'P') == 0);
    key(VK_MENU,false);
    CHECK(edit.input == Editor::Releasing);
    key(VK_CONTROL,false);
    CHECK(!recorder.Active() && send(WM_KEYDOWN,'P') == 77 && send(WM_KEYUP,'P') == 77);
    CHECK(edit.input == Editor::Ready && !r.Count(MapEvent::Rebind));
    CHECK(editButton("Save##binding"));
    CHECK(r.Count(MapEvent::Rebind)==1 && r.log.back().value=="Ctrl+Alt+P");
    r.Clear();
    CHECK(editButton("Press a key##record") && recorder.Start(window));
    press(VK_ESCAPE);
    CHECK(edit.input == Editor::Ready && edit.draft.Text() == "Ctrl+Alt+P");
    auto listen = [&] {
        mapview::EditBinding(edit, r.in, "show map"); r.Frame();
        CHECK(recorder.Start(window));
    };
    listen();
    CHECK(send(WM_KEYDOWN,'W') == 0 && send(WM_CHAR,'w') == 0 && send(WM_KEYUP,'W') == 0);
    frame();
    CHECK(edit.input == Editor::Ready && edit.draft.Text()=="W");
    preheldModifier = VK_SHIFT;
    listen(); press('U');
    CHECK(edit.input == Editor::Releasing && edit.draft.Text()=="Shift+U");
    preheldModifier = 0;
    CHECK(send(WM_KEYUP,VK_SHIFT)==77);
    frame();
    CHECK(edit.input == Editor::Ready && !recorder.Active());
    listen(); key(VK_SPACE,true); key(VK_MENU,true);
    CHECK(send(WM_SYSKEYDOWN,VK_SPACE,(1L<<29)|(1L<<30)) == 0);
    CHECK(send(WM_SYSKEYUP,VK_SPACE,1L<<29) == 0);
    key(VK_MENU,false);
    CHECK(edit.input == Editor::Ready && edit.draft.Text()=="Space" && !recorder.Active());
    listen(); press(VK_F1);
    CHECK(r.st.keysOpen && edit.draft.Text()=="F1" && !keybind::Check(edit.setting,edit.draft).empty());
    listen(); key(VK_CONTROL,true); press('Z'); key(VK_CONTROL,false);
    CHECK(edit.draft.Text()=="Ctrl+Z" && !r.Count(MapEvent::Undo));
    listen(); key(VK_CONTROL,true); press('D'); key(VK_CONTROL,false);
    CHECK(r.st.keysOpen && edit.draft.Text()=="Ctrl+D");
    listen(); press(VK_TAB);
    CHECK(!r.st.focus && edit.input == Editor::Listening && !edit.error.empty());
    press(VK_DIVIDE);
    CHECK(edit.draft.Text(true)=="NumpadSlash");
    listen(); key(VK_SHIFT,true); press(VK_F7); key(VK_SHIFT,false);
    CHECK(edit.draft.Text()=="Shift+F7");
    for (int b : {2,3,4}) {
        listen();
        WPARAM w = MAKEWPARAM(0,b-2);
        CHECK(send(b==2 ? WM_MBUTTONDOWN : WM_XBUTTONDOWN,w) != 77);
        frame();
        CHECK(send(b==2 ? WM_MBUTTONUP : WM_XBUTTONUP,w) != 77);
        frame();
        CHECK(edit.draft.Text()=="Mouse"+std::to_string(b+1) && edit.input==Editor::Ready);
    }
    listen();
    CHECK(send(WM_SYSKEYDOWN,VK_F4,1L<<29)==77);
    send(WM_KILLFOCUS,0);
    CHECK(!recorder.Active() && send(WM_KEYDOWN,'W')==77);
    CHECK(!r.Count(MapEvent::Rebind));
    listen();
    CHECK(editButton("Pick from list##picker"));
    frame();
    CHECK(!recorder.Active() && send(WM_KEYDOWN,'W')==77);
    CHECK(recorder.Start(window) && DestroyWindow(window) && !recorder.Active());
    r.Frame(2);
    CHECK(editButton("Alt##mod"));
    CHECK(editButton("P") && r.st.keyEditor.draft.Text() == "Ctrl+Alt+P");
    r.Clear();
    CHECK(editButton("Save##binding"));
    CHECK(r.Count(MapEvent::Rebind) == 1 && r.log.back().name == "show map" && r.log.back().value == "Ctrl+Alt+P");
    r.Clear();
    CHECK(editButton("Default##binding") && r.st.keyEditor.draft.Text() == "Ctrl+M");
    mapview::EditBinding(r.st.keyEditor, r.in, "grade road");
    r.Frame(2);
    CHECK(editButton("Clear##binding") && r.st.keyEditor.draft.Text() == "none");
    CHECK(editButton("Cancel##binding") && r.st.keyEditor.setting.empty());
    CHECK(!r.Count(MapEvent::Rebind));
    controller::Bindings controllers;
    r.in.controllers = &controllers;
    r.in.deviceCount = 2;
    const controller::Button previous{"00112233445566778899AABBCCDDEEFF",3};
    const controller::Button retained{"00112233445566778899AABBCCDDEE00",7};
    CHECK(controllers.Assign("follow curves",previous.Encode()).empty());
    CHECK(controllers.Assign("follow curves",retained.Encode()).empty());
    r.in.bindingValue = [](const char* name) {
        return std::string(!strcmp(name,"follow curves") ? "Ctrl+T or Mouse4" : "none");
    };
    mapview::EditBinding(edit,r.in,"follow curves");
    r.Frame(2);
    CHECK(editButton("Joystick / controller##device") && edit.gamepad && edit.Capturing());
    const controller::Button joy{"00112233445566778899AABBCCDDEEFF",4};
    r.in.buttonPress = joy;
    r.Frame();
    r.in.buttonPress = {};
    r.in.buttonHeld = true;
    r.Frame();
    CHECK(edit.input == Editor::Releasing && edit.button == joy && edit.draft.Text()=="Ctrl+T");
    r.in.buttonHeld = false;
    r.Frame(2);
    CHECK(!edit.Capturing() && editButton("Save##controller"));
    CHECK(r.Count(MapEvent::BindController)==1 && r.log.back().name=="follow curves" && r.log.back().value==joy.Encode());
    CHECK(!r.Count(MapEvent::Rebind) && edit.original == "Ctrl+T or Mouse4");
    CHECK(controllers.Get("follow curves",previous.device) == previous);
    CHECK(controllers.Assign("follow curves",r.log.back().value).empty());
    CHECK(controllers.Get("follow curves",joy.device) == joy);
    CHECK(controllers.Get("follow curves",retained.device) == retained);
    r.Clear();
    CHECK(controllers.Clear("follow curves",retained));
    mapview::EditBinding(edit,r.in,"follow curves",true);
    r.in.bindingStroke.cancel = true;
    r.Frame();
    r.in.bindingStroke = {};
    CHECK(!edit.Capturing() && edit.button.device.empty());
    const auto clear = "Clear##controller" + joy.device;
    CHECK(editButton(clear.c_str()) && edit.clearButton && edit.button == joy);
    CHECK(editButton("Cancel##controller") && edit.setting.empty());
    CHECK(!r.Count(MapEvent::BindController) && controllers.Get("follow curves",joy.device) == joy);
    mapview::EditBinding(edit,r.in,"follow curves",true);
    r.Frame(2);
    CHECK(editButton(clear.c_str()) && edit.clearButton && edit.button == joy);
    CHECK(editButton("Save##controller") && r.Count(MapEvent::BindController)==1 &&
          r.log.back().value == "-" + joy.Encode());
    CHECK(editButton("Cancel##controller") && edit.setting.empty());
    // A button on another action blocks Save. Clear other & save asks for the move explicitly.
    CHECK(controllers.Assign("nearest stake",previous.Encode()).empty());
    r.Clear();
    mapview::EditBinding(edit,r.in,"follow curves",true);
    r.in.buttonPress = previous;
    r.Frame();
    r.in.buttonPress = {};
    r.Frame(2);
    std::string conflict;
    r.Frame(1,&conflict);
    CHECK(conflict.find("Already used by nearest stake.") != conflict.npos);
    CHECK(r.HoverIn(Named("##bindingEditor"),"Save##controller") && GImGui->HoveredIdIsDisabled);
    CHECK(!r.Count(MapEvent::BindController));
    CHECK(editButton("Clear other & save##controller") && r.Count(MapEvent::BindController)==1 &&
          r.log.back().name=="follow curves" && r.log.back().value == "+" + previous.Encode());
    CHECK(controllers.Assign("follow curves",previous.Encode(),true).empty() && controllers.For("nearest stake").empty());
    r.Frame(2,&conflict);
    CHECK(conflict.find("Already used by") == conflict.npos);
    CHECK(!r.HoverIn(Named("##bindingEditor"),"Clear other & save##controller"));
    CHECK(editButton("Cancel##controller") && edit.setting.empty());
    r.in.controllers = nullptr;
    r.Frame(2);
    CHECK(r.Button("Close##keys") && !r.st.keysOpen);

    // Hotkeys inside the focused map window: F1 and ? (Shift+/), and Esc closes in View mode.
    r.Click(0, r.Px(10, 8));
    r.Press(ImGuiKey_F1);
    CHECK(r.st.keysOpen);
    r.Cancel();
    CHECK(!r.st.keysOpen);

    r.Shift(true); r.Press(ImGuiKey_Slash); r.Shift(false);
    CHECK(r.st.keysOpen);
    r.Shift(true); r.Press(ImGuiKey_Slash); r.Shift(false);
    CHECK(!r.st.keysOpen);

    r.st.full = true;
    r.st.keysOpen = true;
    auto drawTable = [&](ImVec2 size) -> ImGuiTable* {
        ImGui::GetIO().DisplaySize = size;
        r.Frame(2);
        ImGuiWindow* keys = Named("##keybinds");
        return keys ? ImGui::TableFindByID(keys->GetID("##map_keys_table")) : nullptr;
    };
    auto* wide = drawTable(ImVec2(2560, 1440));
    CHECK(wide && wide->ColumnsCount == 2 && wide->OuterRect.GetWidth() <= 880 * paper::S());
    if (wide && wide->ColumnsCount == 2)
        CHECK(wide->Columns[1].WorkMinX - wide->Columns[0].WorkMaxX >= 24 * paper::S());
    auto* middle = drawTable(ImVec2(850, 900));
    CHECK(middle && middle->ColumnsCount == 1);
    r.in.independent = true;
    auto* projectWide = drawTable(ImVec2(2560, 1440));
    CHECK(projectWide && projectWide->ColumnsCount == 2);
    r.in.independent = false;
    auto* narrow = drawTable(ImVec2(660, 900));
    CHECK(narrow && narrow->ColumnsCount == 1 && narrow->OuterRect.GetWidth() < 660);

    // Capture the table's rendered words, not just the availability helpers.
    auto capture = [&](bool independent, mapview::KeyMousePreset preset = mapview::KeyMousePreset::Three) {
        ImGui::GetIO().DisplaySize = ImVec2(1800,4000);
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0,0)); ImGui::SetNextWindowSize(ImVec2(1200,3600));
        ImGui::Begin("##keys_capture");
        ImGui::LogToBuffer();
        mapview::MapInput input; input.independent = independent; input.keyMouse = preset;
        input.keyName = [](const char* name) -> std::string {
            if (!strcmp(name,"select target")) return "F5";
            if (!strcmp(name,"clear target")) return "F6";
            if (!strcmp(name,"select target alternate")) return "F3";
            if (!strcmp(name,"clear target alternate")) return "F4";
            if (!strcmp(name,"undo edit")) return "F11";
            if (!strcmp(name,"redo edit")) return "F12";
            if (!strcmp(name,"volumes")) return "F2";
            if (!strcmp(name,"show in world")) return "Alt+W";
            return "X";
        };
        mapview::DrawKeyReference(input);
        const std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish(); ImGui::End(); ImGui::Render();
        return text;
    };
    const auto nativeText = capture(false), projectText = capture(true);
    CHECK(projectText.find("Alt+Shift+W") != std::string::npos && nativeText.find("Alt+Shift+W") != std::string::npos);
    CHECK(nativeText.find("EDIT STICKS") != std::string::npos && nativeText.find("snap onto a ring") != std::string::npos);
    CHECK(nativeText.find("SHARE & MP") != std::string::npos && nativeText.find("export / share file") != std::string::npos);
    CHECK(projectText.find("EDIT POINTS") != std::string::npos && projectText.find("POINTS & PICKING") != std::string::npos);
    CHECK(projectText.find("next element") != std::string::npos && projectText.find("preview a road bake") != std::string::npos);
    CHECK(projectText.find("EDIT STICKS") == std::string::npos && projectText.find("snap onto a ring") != std::string::npos);
    CHECK(projectText.find("export S&D project and CAD") != std::string::npos && projectText.find("add a shared design") != std::string::npos);
    CHECK(projectText.find("SHARE & MP") == std::string::npos && projectText.find("export / share file") == std::string::npos);
    CHECK(projectText.find("3-button select") != std::string::npos && projectText.find("F3") != std::string::npos && projectText.find("F4") != std::string::npos);
    CHECK(projectText.find("5-button select") == std::string::npos && projectText.find("Right mouse") == std::string::npos);
    const auto fiveText = capture(true,mapview::KeyMousePreset::Five);
    CHECK(fiveText.find("5-button select") != std::string::npos && fiveText.find("F5") != std::string::npos && fiveText.find("F6") != std::string::npos);
    CHECK(fiveText.find("3-button select") == std::string::npos && fiveText.find("Right mouse") == std::string::npos);
    const auto rightText = capture(true,mapview::KeyMousePreset::Right);
    CHECK(rightText.find("Right mouse") != std::string::npos && rightText.find("clear selection") != std::string::npos && rightText.find("F3") != std::string::npos);
    CHECK(rightText.find("3-button select") == std::string::npos && rightText.find("5-button select") == std::string::npos);
    const auto offText = capture(true,mapview::KeyMousePreset::Off);
    CHECK(offText.find("hold: radial") != std::string::npos && offText.find("Right mouse") == std::string::npos);
    CHECK(offText.find("3-button") == std::string::npos && offText.find("5-button") == std::string::npos);
    CHECK(projectText.find("F11") != std::string::npos && projectText.find("F12") != std::string::npos && projectText.find("F2") != std::string::npos);

    // The box action fits on one line in a normal two-column cell, across UI scales.
    if (boxSpec) for (float scale : {1.f,1.25f,1.5f}) {
        paper::g_k = scale;
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(10,10));
        ImGui::SetNextWindowSize(ImVec2(440*scale,180*scale));
        ImGui::Begin("##keys_box_row");
        mapview::DrawKeyReferenceRow(*boxSpec, {});
        float oneLine;
        { paper::Font font(paper::fLabel,paper::kSmall); oneLine = ImGui::GetTextLineHeight(); }
        CHECK(ImGui::GetItemRectSize().y <= oneLine + 1);
        ImGui::End(); ImGui::Render();
    }
    paper::g_k = 1;

    // The action stays beside a short key and follows a long rebound key within the same row group.
    if (pointsSpec) {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(20, 40));
        ImGui::SetNextWindowSize(ImVec2(300, 220));
        ImGui::Begin("##keys_row_test");
        const ImVec2 start = ImGui::GetCursorScreenPos();
        mapview::DrawKeyReferenceRow(*pointsSpec, {});
        CHECK(Near(ImGui::GetItemRectMin().y, start.y) && ImGui::GetItemRectMin().x > start.x);
        const ImVec2 reboundStart = ImGui::GetCursorScreenPos();
        const float right = reboundStart.x + ImGui::GetContentRegionAvail().x;
        mapview::MapInput rebound;
        rebound.keyName = [](const char*) { return "Ctrl+Shift+Alt+Win+NumpadDecimal"; };
        mapview::DrawKeyReferenceRow(*pointsSpec, rebound);
        CHECK(Near(ImGui::GetItemRectMin().x, reboundStart.x) && ImGui::GetItemRectMin().y > reboundStart.y);
        CHECK(ImGui::GetItemRectMax().x <= right);
        ImGui::End();
        ImGui::Render();
    }
}

// Tests for the Map update track: #38 (Draw Pad right-click -> Edit), #37 (Rotation Angle),
// #35 (Colour dropdown), #31 (Stake quantities + total), #39 (Full-screen bottom tooltips), #36 (Bottom toolbar + right-panel tools)
static void TestMapUpdateTrack() {
    // #38: Draw Pad right-click cancels action and lands back in Edit mode without adding a stick
    {
        Rig r; r.Left();
        CHECK(r.Button("Edit") && r.st.edit);
        CHECK(r.Button("New pad##pen2") && r.st.pen.kind == 2 && !r.st.edit);
        r.Clear();
        r.Click(0, r.Px(10, -5));                                // 1st corner placed
        CHECK(r.st.pen.draft.size() == 1);
        r.Click(1, r.Px(18, -5));                                // right-click cancels and returns to Edit
        CHECK(r.st.pen.kind == 0 && r.st.pen.draft.empty() && r.st.edit && r.log.empty());
        // Entering New road from Edit and right-clicking immediately also lands back in Edit
        CHECK(r.Button("New road##pen1") && r.st.pen.kind == 1);
        r.Click(1, r.Px(10, -5));
        CHECK(r.st.pen.kind == 0 && r.st.edit && r.log.empty());
    }
    // #37: Rotation Angle (0/360 = up) replaces Turn - / +
    {
        Rig r; r.Left();
        CHECK(r.Button("Edit") && r.Button("New pad##pen2"));
        CHECK(Near(r.st.pen.padAngle, 0.0));
        CHECK(r.Button("+##padrotp") && Near(r.st.pen.padAngle, 5.0));
        CHECK(r.Button("-##padrotm") && Near(r.st.pen.padAngle, 0.0));
        CHECK(r.Button("-##padrotm") && Near(r.st.pen.padAngle, 355.0));
        CHECK(r.Button("+##padrotp") && Near(r.st.pen.padAngle, 0.0));
        CHECK(Near(mapview::NormalizeAngleDeg(360.0), 0.0));
        CHECK(Near(mapview::NormalizeAngleDeg(-15.0), 345.0));
    }
    // #35: Colour dropdown selects Auto, empty colour, or continuing road
    {
        Rig r; r.Left();
        CHECK(r.Button("Edit") && r.Button("New road##pen1"));
        CHECK(r.Button("Colour: auto (Yellow)  v##pc") && Popup() != nullptr);
        CHECK(PressIn(r, Popup(), "Blue     road, 2 sticks (continue)##pcr1"));
        r.Frame();
        CHECK(r.st.pen.colour == 1 && r.st.pen.target.area == 1 && r.st.pen.target.extend);
        CHECK(r.Button("Colour: Blue (continue)  v##pc") && Popup() != nullptr);
        CHECK(PressIn(r, Popup(), "Auto  (first free colour)##pcr_auto"));
        r.Frame();
        CHECK(r.st.pen.colour == -1 && r.st.pen.target.area == 2);
    }
    // #31: Total stake count tracked for legend & Quantities menu
    {
        Rig r; r.Frame(2);
        CHECK(r.st.legendTotal == 5);
        r.d.f[0].pts.push_back({50, 0, 12, 4, 4});
        r.Frame(2);
        CHECK(r.st.legendTotal == 6);
    }
    // #39: Bottom tooltips flip above cursor and stay inside DisplaySize in full-screen mode
    {
        Rig r; r.st.full = true; r.Frame(3);
        const ImVec2 disp = ImGui::GetIO().DisplaySize;
        ImGui::NewFrame();
        ImGui::GetIO().MousePos = ImVec2(disp.x * 0.5f, disp.y - 6.0f);
        mapview::TipNow("Bottom tooltip test in full-screen mode that should flip above the cursor.");
        ImGui::Render();
        const ImVec4 tr = mapview::LastTipRect();
        CHECK(tr.z > tr.x && tr.w > tr.y);
        CHECK(tr.w <= disp.y - 8.0f && tr.y >= 8.0f);
    }
    // Only fitted game bends need the guide prompt. A planted colour is a
    // snapshot, and reusing that colour must not label an unrelated road.
    {
        Rig r;
        CHECK(!strcmp(mapview::CurveStakeCaption().text,"Place Curve Stakes"));
        CHECK(mapview::CurveStakeHint(r.in,0).text.empty());
        r.al[0].bends.push_back({});
        r.al[0].bends.back().st = align::Reduced;
        r.in.keyName=[](const char*){return std::string("Alt+F7");};
        const auto hint = mapview::CurveStakeHint(r.in,0).text;
        CHECK(hint.find("Place Curve Stakes")!=std::string::npos && hint.find("Alt+F7")!=std::string::npos);
        std::array<mapview::CurvePlacement,8> batches{};
        batches[1]={0,1,2,2,1,1};
        r.d.f[1].pts[0].idx=0; r.d.f[1].pts[1].idx=1;
        r.in.curveRoles=mapview::CurveRoads(r.d,batches);
        for (int index : {0,1}) {
            const auto pair = mapview::CurveStakeHint(r.in,index).text;
            CHECK(pair.find("Keep Red")!=std::string::npos && pair.find("Select Blue")!=std::string::npos);
        }
        r.in.independent=true;
        CHECK(mapview::CurveStakeHint(r.in,0).text.empty());
        r.in.independent=false; r.in.fromSticks=false;
        CHECK(mapview::CurveStakeHint(r.in,1).text.empty());
        r.d.f[1].pts[0].id=7;
        CHECK(!mapview::CurveRoads(r.d,batches).guideFor[1]);
    }
    // #36: Right-hand panel More tools + dedicated bottom toolbar emit expected MapEvents
    {
        Rig r; r.st.edit = true; r.Left(); r.in.have = true; r.in.px = 5; r.in.pz = 5; r.in.selected = 0; r.Frame(2);
        r.Clear(); CHECK(PressBottom(r, "To ground##bttg") && r.Count(MapEvent::ToGround) == 1);
        r.Clear(); CHECK(PressBottom(r, "Manual path##btmp") && r.Count(MapEvent::PathMode) == 1);
        r.Clear(); CHECK(PressBottom(r, "Unlink##btul") && r.Count(MapEvent::PathAutoSnap) == 1);
        r.Clear(); CHECK(PressBottom(r, "Snap curve##btsc") && r.Count(MapEvent::SnapToCurve) == 1);
        r.Clear(); CHECK(PressBottom(r, "Snap edge##btse") && r.Count(MapEvent::SnapToEdge) == 1);
        r.Clear(); CHECK(PressBottom(r, "Move here##btmv") && r.Count(MapEvent::MoveHere) == 1);
        r.Clear(); CHECK(PressBottom(r, "Tracking##btfc") && r.Count(MapEvent::ToggleFollowCurves) == 1);
        r.Clear(); CHECK(PressBottom(r, "World##btwo") && r.Count(MapEvent::ToggleWorld) == 1);
        r.Clear(); CHECK(PressBottom(r, "Side slopes##btslopes") && r.Count(MapEvent::Setting)==1 &&
                         r.log.back().name=="world side slopes" && r.log.back().value=="off");
        r.in.settings.worldSideSlopes=false;
        r.Clear(); CHECK(PressBottom(r, "Side slopes##btslopes") && r.Count(MapEvent::Setting)==1 &&
                         r.log.back().value=="on");
        r.Clear(); CHECK(PressBottom(r, "Prev##btprv") && r.Count(MapEvent::SelectPrev) == 1);
        r.Clear(); CHECK(PressBottom(r, "Next##btnxt") && r.Count(MapEvent::SelectNext) == 1);
        r.st.edit = true; r.Frame(2);
        r.Clear(); CHECK(r.Button("Curve sticks##sprc") && r.Count(MapEvent::PlaceCurveSticks) == 1);
        r.Clear(); CHECK(r.Button("Bake bank##sprb") && r.Count(MapEvent::BakeBank) == 1);
        r.Clear(); CHECK(r.Button("Loop road##sprl") && r.Count(MapEvent::LoopRoad) == 1);
    }
}

static void TestProjectRoadCommands() {
    using E = MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{0,0,1.123456,1,1},{60,0,3,2,2},{60,60,4,3,3},{0,60,2,4,4}};
    p.nextId = 5;
    independent::Options opt;
    independent::Ref selected{65,4};
    std::string why;
    auto apply = [&](E::Kind kind) {
        E e{kind}; e.refs={selected};
        return ed.Apply(independent::Design(p),e,selected,opt,10,[](const auto& project,auto&){
            independent::Project decoded;
            return independent::Decode(independent::Encode(project),&decoded);
        },why);
    };
    CHECK(!apply(E::LoopStickLater) && !apply(E::PlaceCurveSticks));
    const auto open = independent::RoadAlignment(independent::Design(p).f.front(),0,opt);
    opt.alignment = &open;
    CHECK(apply(E::PlaceCurveSticks) && p.features.size()==2 && !p.features.back().closed &&
          p.features.back().pts.front().y==1.123456 && p.features.back().pts.back().z==60);
    CHECK(apply(E::Undo));
    selected = {65,4};
    CHECK(apply(E::LoopRoad));
    opt.radius=40;
    const auto tight = independent::RoadAlignment(independent::Design(p).f.front(),0,opt);
    opt.alignment = &tight;
    CHECK(apply(E::PlaceCurveSticks) && p.features.size()==2 && p.features.back().pts.size()+1==tight.rings.size());
    CHECK(apply(E::Undo));
    opt.radius=15;
    selected = {65,4};
    CHECK(apply(E::LoopStickLater));
    CHECK(p.features.front().pts.front().id==4 && p.features.front().pts.back().id==1 && selected.id==4);
    CHECK(apply(E::Undo) && p.features.front().pts.front().id==1);
    CHECK(apply(E::Redo) && p.features.front().pts.front().id==4);
    const auto a = independent::RoadAlignment(independent::Design(p).f.front(),0,opt);
    opt.alignment = &a;
    CHECK(a.closed && a.rings.size()>4 && apply(E::PlaceCurveSticks));
    if (p.features.size()!=2) { CHECK(false); return; }
    const auto& copy = p.features.back();
    CHECK(copy.closed && copy.area==0 && selected.area==0 && copy.pts.size()==a.rings.size());
    for (size_t i=0; i<copy.pts.size() && i<a.rings.size(); ++i) {
        auto& q = copy.pts[i]; auto& ring = a.rings[i].p;
        CHECK(q.id>=5 && q.x==ring.x && q.z==ring.z && q.y==ring.y);
    }
    CHECK(apply(E::Undo) && p.features.size()==1);
    CHECK(apply(E::Redo) && p.features.size()==2);
}

// #57: an S&D pad's outline switches between drawn and hull (one undo step, refused when locked); a new point on a
// drawn outline goes onto its nearest leg; a pad drawn with the pen keeps its outline
static void TestPadBoundaryRoundTrip() {
    using E = MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    auto& pad = p.Create(3, true);
    pad.pts = {{0,0,1,0,1},{20,0,1,0,2},{20,20,1,0,3},{0,20,1,0,4}};
    pad.drawnOutline = true;
    p.nextId = 5;
    E toggle{E::PadOutline}; toggle.area = 3; toggle.elementId = pad.elementId;
    independent::Ref selected{3,1};
    std::string error;
    auto apply = [&](E e) {
        return ed.Apply(independent::Design(p), e, selected, {}, 20, [](const auto&,std::string&){return true;}, error);
    };
    E add{E::Add}; add.area = 3; add.x = add.z = 10; add.y = 4;
    CHECK(apply(add) && apply(toggle));
    CHECK(independent::Decode(independent::Encode(p), &p));
    CHECK(apply(toggle) && p.features.front().ring == 4);
    auto surface = independent::Design(p).f.front();
    double y;
    CHECK(stake::PadTop(surface, 2, 10, &y) && stake::PadTop(surface, 10, 10, &y) && Near(y,4));
    CHECK(!stake::InteriorPoint(surface,3) && stake::InteriorPoint(surface,4));
    CHECK(apply(E{E::Undo}) && !p.features.front().drawnOutline);
    CHECK(apply(E{E::Redo}) && p.features.front().ring == 4);
    // Moving an existing interior point near the edge doesn't reclassify it on toggle.
    E move{E::Move}; move.stake = 4; move.x = .5; move.z = 10;
    CHECK(apply(move) && apply(toggle) && apply(toggle) && p.features.front().ring == 4);
}

static void TestProjectPadOutline() {
    using E = MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    auto& pad = p.Create(3,true);
    pad.pts = {{0,0,1,0,1},{20,0,1,0,2},{20,10,1,0,3},{10,10,1,0,4},{10,20,1,0,5},{0,20,1,0,6}};
    p.nextId = 7;
    const uint32_t element = pad.elementId;
    independent::Options opt;
    independent::Ref selected{3,1};
    std::string why;
    auto apply = [&](E e) {
        return ed.Apply(independent::Design(p),e,selected,opt,20,[](const auto&,std::string&){ return true; },why);
    };
    E outline{E::PadOutline}; outline.area = 3; outline.elementId = element;
    double y;
    CHECK(stake::PadTop(independent::Design(p).f[0],15,15,&y));                 // the hull fills the notch
    CHECK(apply(outline) && p.features[0].drawnOutline && !stake::PadTop(independent::Design(p).f[0],15,15,&y));
    CHECK(ed.undo.back().label && std::string(ed.undo.back().label) == "Pad outline");
    E add{E::Add}; add.area = 3; add.x = 15; add.z = 10.5; add.y = 2;            // beside the notch's inner leg
    CHECK(apply(add) && p.features[0].pts.size() == 7 && p.features[0].pts[3].x == 15 && p.features[0].pts[4].x == 10);
    CHECK(apply(E{E::Undo}) && apply(E{E::Undo}) && !p.features[0].drawnOutline);
    p.locks.insert(element);
    CHECK(!apply(outline) && !p.features[0].drawnOutline);
    p.locks.clear();
    // 06:01 playtest: Place Point inside a drawn pad cut a slot in it. Further than 1 m inside is now an inside point
    CHECK(apply(outline) && p.features[0].drawnOutline && p.features[0].ring == 0);
    E inner{E::Add}; inner.area = 3; inner.x = 5; inner.z = 5; inner.y = 4;
    CHECK(apply(inner) && p.features[0].pts.size() == 7 && p.features[0].ring == 6 && p.features[0].pts[6].x == 5);
    auto shaped = independent::Design(p).f[0];
    CHECK(shaped.ring == 6 && !shaped.strayInside && stake::PadTop(shaped,5,5,&y) && Near(y,4) && !stake::PadTop(shaped,15,15,&y));
    E second = inner; second.x = 4; second.z = 14; second.y = 3;                   // a second one: still inside, outline unchanged
    CHECK(apply(second) && p.features[0].ring == 6 && p.features[0].pts.size() == 8);
    E edge{E::Add}; edge.area = 3; edge.x = 0.5; edge.z = 10; edge.y = 1;        // within 1 m of the closing west leg: outline
    CHECK(apply(edge) && p.features[0].ring == 7 && p.features[0].pts[6].x == 0.5 && p.features[0].pts[7].x == 5);
    CHECK(apply(outline) && !p.features[0].drawnOutline && p.features[0].ring == 7);   // the hull keeps the outline count
    CHECK(apply(outline) && p.features[0].drawnOutline && p.features[0].ring == 7);    // and back: the drawn outline again
    E del{E::Delete}; del.stake = 7;                                              // delete an inside point
    CHECK(apply(del) && p.features[0].ring == 7 && p.features[0].pts.size() == 8);
    del.stake = 7;
    CHECK(apply(del) && p.features[0].ring == 0 && p.features[0].pts.size() == 7);     // the last one: every point outline
    E draw{E::PlantMany}; draw.area = 4; draw.road = false;
    draw.pts = {{40,0,1},{60,0,1},{60,20,1},{40,20,1}};
    CHECK(apply(draw) && independent::Group(p,4) && independent::Group(p,4)->drawnOutline);
}

// #54: S&D Points radius edits step from the fitted curve and stop at the legs' limit, with no history at the limit
static void TestProjectRadiusLimit() {
    using E = MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{0,0,1,1,1},{20,0,1,2,2},{20,20,1,3,3}};   // 90 degrees, 20 m legs: the limit is R 20
    p.nextId = 4;
    independent::Options opt;
    independent::Ref selected{65,2};
    std::string why;
    align::Alignment a;
    auto radius = [&](int dir, const char* typed = nullptr) {
        a = independent::RoadAlignment(independent::Design(p).f.front(),0,opt);
        opt.alignment = &a;
        E e{E::Radius}; e.refs={selected}; e.x = dir; if (typed) e.value = typed;
        return ed.Apply(independent::Design(p),e,selected,opt,20,[](const auto&,std::string&){ return true; },why);
    };
    auto r = [&]{ return p.features.front().pts[1].r; };
    const auto original=independent::Encode(p);
    for (uint32_t id : {1u,3u}) for (auto kind : {E::Radius,E::Bank,E::SetBank}) {
        E edit{kind}; edit.refs={{65,id}}; edit.x=1; edit.value="12";
        CHECK(!ed.Apply(independent::Design(p),edit,selected,opt,20,[](const auto&,auto&){return true;},why));
        CHECK(why.find("bend")!=std::string::npos && ed.undo.empty() && independent::Encode(p)==original);
    }
    CHECK(independent::BendControl(p.features[0],0,true));
    auto loop=p.features[0]; loop.closed=true;
    CHECK(independent::BendControl(loop,0,false) && independent::BendControl(loop,2,false));
    CHECK(radius(0,"50") && Near(r(),20) && ed.undo.size()==1);          // typed over the limit: stops at it
    CHECK(!radius(1) && ed.undo.size()==1 && why.find("most") != std::string::npos);   // Bigger at the limit: nothing, no step
    CHECK(!radius(0,"60") && ed.undo.size()==1);                          // typed over again: no change, no step
    CHECK(radius(-1) && Near(r(),19) && ed.undo.size()==2);              // Smaller answers on the first press
    p.features.front().pts[1].r = 30;                                     // an old save asking past the limit
    CHECK(!radius(1) && Near(r(),30) && ed.undo.size()==2);               // not repaired by a step up
    CHECK(radius(-1) && Near(r(),19));                                    // down from the drawn 20, not from 30
    CHECK(radius(0,"12") && Near(r(),12));                                // inside the limit: as typed
}

static void TestProjectPaths() {
    using E = MapEvent;
    TestProjectRoadCommands();
    TestProjectRadiusLimit();
    TestPadBoundaryRoundTrip();
    TestProjectPadOutline();
    {
        Rig r; r.in.independent=true; r.st.edit=true; r.Left();
        r.in.continuation=[](uint32_t,uint32_t,uint32_t,double x,double z) {
            return independent::Continuation{{x,z,11.5},{},true};
        };
        r.Click(1,r.Px(30,0)); r.Frame(2);
        CHECK(PressIn(r,Popup(),"Continue from here"));
        CHECK(r.st.continueRoad && !r.st.pen.kind &&
              Near(r.st.continueRoad->pts.front().y,11.5) && !r.Count(E::ContinueRoad));
        r.Click(1,r.Px(20,15));
        CHECK(!r.st.continueRoad && !r.Count(E::ContinueRoad));
        r.Click(1,r.Px(30,0)); r.Frame(2);
        CHECK(PressIn(r,Popup(),"Continue from here"));
        r.Click(0,r.Px(24,15));
        CHECK(!r.st.continueRoad && r.Count(E::ContinueRoad)==1 &&
              r.log.back().refs.size()==2 && r.log.back().pts.size()==2);
    }
    {
        Rig r; r.in.independent=true; r.d.f.front().closed=true; r.st.edit=true; r.Left();
        CHECK(r.Button("Curve points##sprc") && r.Count(E::PlaceCurveSticks)==1);
        CHECK(r.Button("Swap next##sprs") && r.Count(E::LoopStickLater)==1);
    }
    {
        Rig r; r.in.independent = true;
        r.in.drawPassControls = [](){ ImGui::TextUnformatted("Pass depth"); };
        r.Left(); r.Frame(3);
        CHECK(PressBottom(r,"Passes##btpasses"));
        r.Frame(2); CHECK(Popup() && !r.Count(E::ToggleFollowCurves));
        r.Press(ImGuiKey_Escape); r.Frame(2);
    }
    {
        Rig r; r.in.independent = true; r.in.canSwitchSource = true; r.in.fromSticks = true;
        r.d.f[1].pts[0].id = 4; r.d.f[1].pts[1].id = 5;
        r.Left(); r.st.edit = true; r.in.selected = 0; r.Frame(3);
        CHECK(r.Button("Game stakes##source") && r.Count(E::SwitchSource)==1);
        r.Clear(); CHECK(PressBottom(r,"Unlink##btul") && r.Count(E::PathAutoSnap)==1);
        r.Clear(); CHECK(PressBottom(r,"Connect##btcn"));
        r.Frame(2); CHECK(r.st.connectFrom.Ok());
        r.Click(0,r.Px(0,20));
        CHECK(r.Count(E::PathConnect)==1 && !r.st.connectFrom.Ok());
        r.Clear(); CHECK(PressBottom(r,"Ramp##btrmp") && r.Count(E::RampApply)==1);
    }
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{0,0,0,1,1},{30,0,1,2,2},{60,0,2,3,3},{90,0,3,4,4},{120,0,4,5,5}};
    p.nextId = 6;
    independent::Options opt;
    independent::Ref selected{65,3};
    std::string saved,why;
    auto apply = [&](E::Kind kind, std::vector<independent::Ref> refs = {}, std::string value = "") {
        E e{kind}; e.refs=refs; e.value=value;
        return ed.Apply(independent::Design(p),e,selected,opt,40,[&](const auto& candidate,auto&){
            saved=independent::Encode(candidate);
            independent::Project decoded;
            return independent::Decode(saved,&decoded) && independent::Encode(decoded)==saved;
        },why);
    };
    CHECK(apply(E::WholeRoadWidth,{{65,3}},"10"));
    CHECK(apply(E::SegmentWidth,{{65,5},{65,4}},"4"));
    CHECK(!apply(E::SegmentWidth,{{65,1},{65,3}},"6"));
    CHECK(!apply(E::WholeRoadWidth,{{65,3}},"nan"));
    CHECK(independent::ProjectVersion(p)==6);
    const auto al = independent::RoadAlignment(independent::Design(p).f[0],0,opt);
    const auto bs = independent::RoadSurface(al,opt,p.widths);
    CHECK(Near(bank::WidthAt(bs,0,6),10) && Near(bank::WidthAt(bs,bs.total,6),4));
    auto view = proj::Build(independent::Design(p),{bs});
    std::string on; double y;
    auto hitEdge = edgesnap::Nearest({bs},3,10,7,30,true);
    CHECK(hitEdge.ok && Near(hitEdge.z,5));
    hitEdge = edgesnap::Nearest({bs},3,110,6,30,true);
    CHECK(hitEdge.ok && Near(hitEdge.z,2));
    CHECK(proj::Elevation(view,10,4,3,&y,&on));
    CHECK(!proj::Elevation(view,110,2.5,3,&y,&on));
    vol::Surface surface; surface.Set(view.d,{});
    vol::Hit hit;
    CHECK(surface.At(10,4,{},&hit) && !hit.slope);
    CHECK(!surface.At(110,2.5,{},&hit));
    auto bad = p; bad.widths[{65,1,4}] = 2;
    CHECK(!independent::Validate(bad));
    E grade{E::RoadGrade}; grade.y=5; grade.refs={{65,3},{65,2}};
    auto candidate=p;
    CHECK(independent::Change(candidate,independent::Design(p),grade,selected,opt,why));
    CHECK(Near(candidate.features[0].pts[2].y,2.5));
    CHECK(apply(E::PathAutoSnap,{{65,3}}));
    CHECK(p.features.size()==3 && selected.area==1 && selected.id==3);
    CHECK(bank::LegWidth(p.widths,0,4,5,6)==4);
    CHECK(apply(E::Undo) && selected.area==65 && p.features.size()==1);
    CHECK(apply(E::Redo) && selected.area==1);
    CHECK(apply(E::PathConnect,{{65,2},{1,3}}));
    CHECK(apply(E::PathConnect,{{65,3},{0,4}}));
    CHECK(p.features.size()==1 && p.features[0].pts.size()==5 && bank::LegWidth(p.widths,65,4,5,6)==4);
    CHECK(apply(E::PathBreak,{{65,2},{65,3}}) && p.features.size()==2);
    CHECK(apply(E::PathConnect,{{0,3},{65,2}}) && p.features[0].pts.front().id==1);
    CHECK(apply(E::PathConnect,{{0,1},{0,5}}) && p.features[0].closed);
    CHECK(apply(E::PathBreak,{{0,5},{0,1}}) && !p.features[0].closed);
    CHECK(apply(E::WholeRoadWidth,{{0,2}},"8") && p.widths.size()==1);
    CHECK(apply(E::ClearAll) && p.widths.empty());
    CHECK(apply(E::Undo) && p.widths.size()==1);
    p.Create(3,false).pts = {{60,35,2,0,6},{60,10,2,0,7}};
    p.nextId=8;
    CHECK(apply(E::PathConnect,{{3,7},{0,3}}) && p.forks.size()==1);
    CHECK(apply(E::PathAutoSnap,{{0,3}}) && p.forks.empty());
}

static void TestNearestProjectEnd() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{0,0,10,1,1},{20,0,10,2,2},{40,0,10,3,3}};
    p.nextId = 4;
    p.widths[bank::RoadWidthKey(65,1,2)] = 8;
    independent::Ref selected{65,3};
    std::string error;
    auto apply = [&](const E& e) {
        return ed.Apply(independent::Design(p),e,selected,{},10,
            [](const auto& q,auto&) { return !independent::Encode(q).empty(); },error);
    };
    auto ids = [&]() {
        std::vector<uint32_t> result;
        for (auto& q : p.features.front().pts) result.push_back(q.id);
        return result;
    };
    {
        Rig r; r.d=independent::Design(p); r.in.independent=true;
        auto& pen=r.st.pen; pen.kind=1; pen.colour=65; pen.snap=false;
        mapview::PenIn mouse{true,-10,0};
        mapview::PenUpdate(r.st,r.in,mouse);
        CHECK(pen.target.extend && pen.ok && pen.place.haveFrom && Near(pen.place.length,10));
        mouse.cx=52;
        mapview::PenUpdate(r.st,r.in,mouse);
        CHECK(pen.ok && Near(pen.place.length,12));
    }
    E point{E::Add}; point.stake=2; point.area=-1; point.x=-10; point.z=2; point.y=18;
    CHECK(apply(point) && ids()==std::vector<uint32_t>({4,1,2,3}) && selected.id==4);
    CHECK(p.widths.at(bank::RoadWidthKey(65,1,2))==8);
    CHECK(apply(E{E::Undo}) && ids()==std::vector<uint32_t>({1,2,3}));
    CHECK(apply(E{E::Redo}) && ids()==std::vector<uint32_t>({4,1,2,3}));
    E draw{E::PlantMany}; draw.area=65; draw.road=true;
    draw.pts={{-20,2,18},{-30,2,17}};
    CHECK(apply(draw) && ids()==std::vector<uint32_t>({6,5,4,1,2,3}) && selected.id==6);
    point.area=65; point.x=50;
    CHECK(apply(point) && ids().back()==7);
    point.x=7; point.z=3; point.y=19;
    CHECK(apply(point) && ids()==std::vector<uint32_t>({6,5,4,1,8,2,3,7}) && selected.id==8);
    const auto& inserted = p.features.front().pts[4];
    CHECK(inserted.x==7 && inserted.z==3 && inserted.y==19);
    CHECK(!p.widths.contains(bank::RoadWidthKey(65,1,2)));
    CHECK(p.widths.at(bank::RoadWidthKey(65,1,8))==8 && p.widths.at(bank::RoadWidthKey(65,8,2))==8);
    CHECK(apply(E{E::Undo}) && ids()==std::vector<uint32_t>({6,5,4,1,2,3,7}));
    CHECK(apply(E{E::Redo}) && ids()==std::vector<uint32_t>({6,5,4,1,8,2,3,7}));
    draw.pts={{-25,2,17}}; draw.value="insert";
    CHECK(apply(draw) && ids()==std::vector<uint32_t>({6,9,5,4,1,8,2,3,7}));
}

static void TestInsertOnClosingLeg() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    auto& loop = p.Create(65,false);
    loop.closed = true;
    loop.pts = {{0,0,10,1,1},{40,0,10,2,2},{40,40,10,3,3},{0,40,10,4,4}};
    p.nextId = 5;
    p.widths[bank::RoadWidthKey(65,4,1)] = 8;
    independent::Ref selected;
    std::string error;
    E point{E::Add}; point.area=65; point.x=-3; point.z=15; point.y=11;
    CHECK(ed.Apply(independent::Design(p),point,selected,{},10,
        [](const auto&, auto&) { return true; },error));
    CHECK(p.features.front().closed && p.features.front().pts.back().id==5);
    CHECK(p.widths.size()==2);
    CHECK(p.widths.at(bank::RoadWidthKey(65,4,5))==8 && p.widths.at(bank::RoadWidthKey(65,5,1))==8);
}

static void TestTrimmedProjectTransition() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{-60,0,11,1,1},{2,0,11,2,2}};
    p.Create(9,true).pts = {{0,-10,10,1,3},{20,-10,10,2,4},{20,10,10,3,5},{0,10,10,4,6},{100,0,10,5,7}};
    p.nextId = 8;
    independent::Ref selected{65,2};
    std::string error;
    auto apply = [&](const E& event) {
        error.clear();
        return ed.Apply(independent::Design(p),event,selected,{},10,
                        [](const auto&,std::string&) { return true; },error);
    };
    E join{E::JoinPad}; join.refs = {selected}; join.elementId = 2; join.x = 0;
    stake::g_padMaxEdge = 30;
    CHECK(!apply(join) && error.find("Pad max edge") != std::string::npos);
    stake::g_padMaxEdge = 0;
    CHECK(apply(join));
    stake::g_padMaxEdge = 30;
    E rename{E::NameColour}; rename.area = 65; rename.elementId = 1; rename.name = "Entrance";
    CHECK(apply(rename) && p.pads.size() == 1);
    join.kind = E::DetachPad;
    CHECK(apply(join) && p.pads.empty());
    stake::g_padMaxEdge = 0;
}

static void TestPadTransitionEditor() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{-60,0,11,1,1},{2,0,11,2,2}};
    p.Create(9,true).pts = {{0,-10,10,1,3},{20,-10,10,2,4},{20,10,10,3,5},{0,10,10,4,6}};
    p.nextId = 7;
    Rig rig;
    rig.in.independent = true;
    rig.in.project = &p;
    rig.d = independent::Design(p);
    rig.in.selected = 1;
    rig.st.edit = true;
    rig.Frame(2);
    if (rig.d.f.size()!=2) { CHECK(false); return; }
    // ShapePad has triangulated the display copy. This is still an editable pad.
    CHECK(rig.d.f[1].shapedPad && !mapview::BakedPad(rig.in,1));
    // Preview from either feature in View. Only Edit can commit the join.
    int previews = 0;
    rig.in.previewPad = [&](uint32_t tip, uint32_t pad) {
        ++previews;
        CHECK(tip==2 && pad==2);
        return mapview::PadFit{15.0,{}};
    };
    rig.st.edit = false;
    rig.st.mapHide.Set(9,true);
    rig.Frame(2);
    CHECK(previews==0);
    rig.st.mapHide.Set(9,false);
    for (bool edit : {false,true}) for (size_t pick : {0,2}) {
        rig.st.edit = edit;
        rig.in.selected = pick;
        rig.Frame(2);
        rig.Clear();
        CHECK(PressIn(rig,Named("selpanel"),"Join R01 #2 to P02##quickpad2_2"));
        CHECK(rig.Count(E::JoinPad)==size_t(edit));
        if (rig.Count(E::JoinPad)) {
            const auto& quick = rig.log.back();
            CHECK(quick.refs.size()==1 && quick.refs[0].area==65 && quick.refs[0].id==2 && quick.elementId==2 && quick.x==0);
        }
    }
    CHECK(previews>0);
    rig.in.selected = 1;
    rig.st.edit = true;
    rig.Frame(2);
    rig.Clear();
    CHECK(rig.Button("Join pad P02##joinpad2_2") && rig.Count(E::JoinPad)==1);
    if (!rig.Count(E::JoinPad)) return;
    const auto join = rig.log.back();
    CHECK(join.refs.size()==1 && join.refs[0].area==65 && join.refs[0].id==2 && join.elementId==2 && join.x==0);
    independent::Options opt;
    independent::Ref selection{65,2};
    std::string saved = independent::Encode(p), error;
    const auto original = saved;
    auto apply = [&](const E& event) {
        const bool changed = ed.Apply(rig.d,event,selection,opt,20,
            [&](const independent::Project& next, std::string&) {
                saved = independent::Encode(next);
                return !saved.empty();
            },error);
        if (changed) rig.d = independent::Design(p);
        return changed;
    };
    CHECK(apply(join) && p.pads.size()==1 && saved.starts_with("SDPROJECT 5 "));
    if (p.pads.empty()) return;
    CHECK(p.features[0].pts.back().y==11 && p.features[1].pts[0].y==10);
    const auto linked = saved;
    CHECK(apply(E{E::Undo}) && saved==original && p.pads.empty());
    CHECK(apply(E{E::Redo}) && saved==linked && p.pads.size()==1);
    rig.in.selected = 2;
    rig.Frame(2);
    rig.Clear();
    CHECK(PressIn(rig,Named("selpanel"),"Select R01 (joined)##padroad2"));
    CHECK(rig.Count(E::Select)==1 && rig.log.back().stake==1);
    // Adjustments from the other end of the road still address the linked tip.
    rig.in.selected = 0;
    rig.in.padLength[65] = 15;
    rig.Frame(2);
    rig.Clear();
    CHECK(PressIn(rig,Named("selpanel"),"+5 m##padmore"));
    CHECK(rig.Count(E::PadLength)==1 && rig.log.back().refs==join.refs && rig.log.back().x==20);
    rig.Clear();
    CHECK(rig.Button("+5 m##padmore") && rig.Count(E::PadLength)==1);
    if (!rig.Count(E::PadLength)) return;
    auto change = rig.log.back();
    CHECK(change.x==20 && change.elementId==2 && change.refs==join.refs);
    change.x = 500; // longer than the whole approach
    CHECK(!apply(change) && saved==linked && independent::Encode(p)==linked && ed.undo.size()==1);
    change.x = 20;
    CHECK(apply(change) && p.pads.size()==1 && p.pads.front().length==20);
    rig.Clear();
    CHECK(rig.Button("Auto##padauto") && rig.Count(E::PadLength)==1 && rig.log.back().x==0);
    if (rig.Count(E::PadLength)) CHECK(apply(rig.log.back()) && saved==linked);
    rig.Clear();
    CHECK(rig.Button("Detach pad##padoff") && rig.Count(E::DetachPad)==1);
    if (!rig.Count(E::DetachPad)) return;
    CHECK(apply(rig.log.back()) && saved==original && p.pads.empty());
    CHECK(!apply(change) && saved==original);
    CHECK(apply(E{E::Undo}) && saved==linked);
    CHECK(apply(E{E::Redo}) && saved==original);
}

static void TestTwoPadEntrances() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(9,true).pts = {{0,-10,10,1,1},{20,-10,10,2,2},{20,10,10,3,3},{0,10,10,4,4}};
    p.Create(1,false).pts = {{2,0,10,1,5},{-60,0,10,2,6}};
    p.Create(2,false).pts = {{80,0,11,1,7},{50,0,11,2,8},{18,0,11,3,9}};
    p.nextId = 10;
    Rig rig; rig.st.edit = true;
    rig.in.independent = true;
    rig.in.project = &p;
    rig.d = independent::Design(p);
    rig.in.selected = 0;
    independent::Ref selected{9,1};
    independent::Options opt;
    std::string error;
    auto apply = [&](E event) {
        if (!ed.Apply(rig.d,event,selected,opt,20,[](const auto&,std::string&) { return true; },error)) return false;
        rig.d = independent::Design(p);
        rig.Frame(2);
        return true;
    };
    int tips = 0;
    rig.in.previewPad = [&](uint32_t tip,uint32_t pad) {
        tips |= tip==5 ? 1 : tip==9 ? 2 : 4;
        return mapview::PadFit{tip==5 ? 6.0 : 9.5,{}};
    };
    rig.in.settings.roadCurves = false;
    rig.Frame(2);
    CHECK(tips==0);
    rig.in.settings.roadCurves = true;
    rig.st.mapHide.Set(1,true);
    rig.Frame(2);
    CHECK(tips==2);
    rig.st.mapHide.Set(1,false);
    rig.Frame(2);
    CHECK(tips==3 && p.pads.empty());
    for (const char* button : {"Join R03 #3 to P01##quickpad9_1","Join R02 #1 to P01##quickpad5_1"}) {
        rig.Clear();
        CHECK(PressIn(rig,Named("selpanel"),button));
        if (rig.Count(E::JoinPad)!=1) { CHECK(false); return; }
        CHECK(apply(rig.log.back()));
    }
    CHECK(p.pads.size()==2 && selected.id==1);
    rig.applySelect = true;
    CHECK(PressIn(rig,Named("selpanel"),"Select R03 (joined)##padroad9"));
    CHECK(rig.in.selected==8);
    rig.Clear();
    CHECK(PressIn(rig,Named("selpanel"),"Detach pad##padoff"));
    if (rig.Count(E::DetachPad)!=1) { CHECK(false); return; }
    CHECK(apply(rig.log.back()) && p.pads.size()==1 && p.pads.front().tip==5);
    CHECK(apply(E{E::Undo}) && p.pads.size()==2);
}

static void ExerciseJunctionNetwork(ImVec2 display) {
    using E=mapview::MapEvent;
    independent::Editor ed;
    auto& p=ed.project;
    p.Create(0,false).pts={{-80,0,10,1,1},{80,0,10,2,2}};
    p.Create(1,false).pts={{0,0,10,1,3},{0,100,10,2,4}};
    p.Create(2,false).pts={{50,50,10,1,5},{0,50,10,2,6}};
    p.Create(3,false).pts={{-80,100,10,1,7},{80,100,10,2,8}};
    p.nextId=9;
    p.widths[bank::RoadWidthKey(0,1,2)]=8;
    Rig r(display);
    r.in.independent=true;
    r.in.project=&p;
    r.in.settings.roadCurves=true;
    r.st.edit=true;
    independent::Ref selected{1,4}; // free end selected after drawing
    std::string error, saved;
    auto refresh=[&]{
        r.d=independent::Design(p);
        r.in.selected=independent::Index(r.d,selected);
        r.Frame(3);
    };
    auto apply=[&](const E& e){
        const bool ok=ed.Apply(r.d,e,selected,{},20,[&](const auto& next,auto&){
            independent::Project copy;
            saved=independent::Encode(next);
            return independent::Decode(saved,&copy) && independent::Encode(copy)==saved;
        },error);
        if (ok) refresh();
        return ok;
    };
    auto press=[&](const char* label){
        r.Clear();
        auto* panel = Named("selpanel");
        if (!panel) return false;
        // Wrapped tabs and previous connections can push later forks below the fold.
        auto wheel = [&](float amount) {
            r.Move(panel->InnerClipRect.GetCenter());
            ImGui::GetIO().AddMouseWheelEvent(0,amount);
            r.Frame(3);
        };
        if (panel->Scroll.y > 0) wheel(100);
        while (!r.HoverIn(panel,label)) {
            const float before = panel->Scroll.y;
            if (before >= panel->ScrollMax.y) return false;
            wheel(-2);
            if (panel->Scroll.y <= before) return false;
        }
        CHECK(panel->InnerClipRect.Contains(ImGui::GetIO().MousePos));
        r.Button(0,true); r.Button(0,false); r.Frame();
        if (r.log.size()!=1) return false;
        const E event=r.log.back();
        return apply(event);
    };
    refresh();
    CHECK(p.forks.empty() && p.nextId==9);
    if (!press("T fork##t3_1")) { CHECK(false); return; }
    CHECK(p.forks.size()==1 && p.features[0].pts.size()==3 && p.widths.size()==2);
    CHECK(p.widths.at(bank::RoadWidthKey(0,1,9))==8 && p.widths.at(bank::RoadWidthKey(0,9,2))==8);
    CHECK(apply(E{E::Undo}) && p.forks.empty() && p.features[0].pts.size()==2 && p.widths.size()==1);
    CHECK(apply(E{E::Redo}) && p.forks.size()==1);
    if (!press("T fork##t6_3")) { CHECK(false); return; }
    CHECK(saved.starts_with("SDPROJECT 7 ") && p.forks.size()==2);
    if (!press("T fork##t4_7")) { CHECK(false); return; }
    CHECK(p.forks.size()==3 && p.features[1].pts.size()==3);
    auto unchanged=saved;
    E stale{E::JoinFork};
    stale.value="segment"; stale.refs={{0,1},{1,3}}; stale.elementId=2;
    CHECK(!apply(stale) && saved==unchanged);
    auto projection=proj::Build(r.d,{});
    for (const auto& link : p.forks) {
        auto fit=std::make_shared<junction::Fork>();
        if (!independent::FitFork(p,link,{},fit.get(),&error)) { CHECK(false); return; }
        proj::Attach(projection,fit);
    }
    CHECK(projection.forks[0]==projection.forks[3] && projection.forks[1]==projection.forks[2]);
    const auto& net=*projection.forks[0];
    CHECK(net.links.size()==3 && net.roads.size()==4);
    double y,gx,gz;
    junction::Fork::Blade blade;
    for (auto [x,z] : {std::pair{40.,0.},{0.,3.5},{0.,50.},{20.,50.},{0.,96.5},{40.,100.}}) {
        CHECK(net.HeightGrad(x,z,&y,&gx,&gz) && Near(y,10));
        CHECK(net.SampleBlade(x,z,1,0,&blade,0,1) && Near(blade.centre,10));
    }
    CHECK(!net.Height(40,40,&y));
    CHECK(press("Via R01 1##via1_3_9") && p.forks.front().approach==1);
    CHECK(press("Detach fork##forkoff_3") && p.forks.size()==2 && p.forks[0].tip==6 && p.forks[1].tip==4);
    CHECK(apply(E{E::Undo}) && p.forks.size()==3);
    CHECK(apply(E{E::Redo}) && p.forks.size()==2);
    auto same=p;
    same.forks.push_back(same.forks.front());
    CHECK(!independent::Validate(same));
}

static void TestJunctionNetwork() {
    ExerciseJunctionNetwork({1920,1080});
    ExerciseJunctionNetwork({1280,800});
}

static void TestForkEditor() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    independent::Options opt;
    independent::Ref selection;
    std::string saved, error;
    bool writable = true;
    auto apply = [&](const E& event) {
        return ed.Apply(independent::Design(ed.project),event,selection,opt,20,
            [&](const independent::Project& p, std::string& why) {
                if (!writable) { why = "disk full"; return false; }
                saved = independent::Encode(p);
                return !saved.empty();
            },error);
    };
    E add{E::PlantMany};
    add.road = true; add.area = 0; add.pts = {{-40,0,10},{0,0,10},{40,0,10}};
    CHECK(apply(add));
    add.area = 1; add.pts = {{0,0,10},{0,45,6}};
    CHECK(apply(add) && ed.project.forks.empty());
    Rig rig;
    rig.in.independent = true;
    rig.in.project = &ed.project;
    rig.d = independent::Design(ed.project);
    rig.in.selected = 3;
    rig.in.settings.roadCurves = true;
    rig.st.edit = true;
    rig.Frame(2);
    rig.Clear();
    CHECK(rig.Button("T fork##t4_2") && rig.Count(E::JoinFork)==1);
    if (!rig.Count(E::JoinFork)) return;
    E join = rig.log.back();
    CHECK(join.refs.size()==2 && join.refs[0].id==2 && join.refs[1].id==4);
    rig.Clear();
    CHECK(rig.Button("Via R01 1##via1_4_2") && rig.Count(E::JoinFork)==1);
    CHECK(!rig.log.empty() && rig.log.back().refs.size()==3 && rig.log.back().refs[2].id==1);
    writable = false;
    CHECK(!apply(join) && error == "disk full" && ed.project.forks.empty() && ed.undo.size()==2);
    writable = true;
    CHECK(apply(join) && saved.starts_with("SDPROJECT 3 ") && ed.project.forks.size() == 1);
    if (ed.project.forks.empty()) { CHECK(false); return; }
    rig.in.forkLength[4] = 10;
    rig.Clear();
    CHECK(rig.Button("+5 m##forkmore_4") && rig.Count(E::JoinFork)==1 && rig.log.back().x==15);
    rig.Clear();
    CHECK(rig.Button("Detach fork##forkoff_4") && rig.Count(E::DetachFork)==1);
    const auto original = saved;
    join.x = .1;
    CHECK(!apply(join) && saved == original && ed.undo.size()==3);
    join.x = 15;
    CHECK(apply(join) && ed.project.forks.size()==1 && ed.project.forks[0].length==15);
    CHECK(apply(E{E::Undo}) && saved==original);
    CHECK(apply(E{E::Redo}) && ed.project.forks[0].length==15);
    E move{E::Move,3,1,0,10.125};
    CHECK(apply(move) && ed.project.features[0].pts[1].x==1 && ed.project.features[0].pts[1].y==10.125);
    E raise{E::Heights}; raise.refs = {{0,2}}; raise.y = .25;
    CHECK(apply(raise) && ed.project.features[1].pts[0].y==10.375);
    raise.refs.push_back({1,4});
    CHECK(apply(raise) && ed.project.features[1].pts[0].y==10.625);
    E ground{E::ToGround}; ground.refs = raise.refs; ground.ys = {9,10};
    CHECK(!apply(ground) && ed.project.features[0].pts[1].y==10.625);
    CHECK(!apply(E{E::Delete,3}));
    E clear{E::Clear}; clear.area = 0;
    CHECK(apply(clear) && ed.project.forks.empty());
    CHECK(apply(E{E::Undo}) && ed.project.forks.size()==1);
    E detach{E::DetachFork}; detach.refs = {{1,4}};
    CHECK(apply(detach) && saved.starts_with("SDPROJECT 3 ") && ed.project.forks.empty());
    move.x = 2;
    CHECK(apply(move) && ed.project.features[0].pts[1].x==1);
    CHECK(!apply(join));
    CHECK(apply(E{E::Undo}) && apply(E{E::Undo}) && ed.project.forks.size()==1);
    CHECK(apply(E{E::ClearAll}) && ed.project.forks.empty());
}

static void TestIndependentNoOpHistory() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& road = ed.project.Create(0,false);
    road.pts = {{0,0,10,0,1},{10,0,10,0,2}};
    ed.project.nextId = 3;
    independent::Options opt;
    independent::Ref selected{0,2};
    std::string error;
    int saves = 0;
    auto apply = [&](const E& event) {
        return ed.Apply(independent::Design(ed.project),event,selected,opt,20,
                        [&](const independent::Project&, std::string&) { ++saves; return true; },error);
    };
    E raise{E::Heights}; raise.refs = {{0,1}}; raise.y = 1;
    CHECK(apply(raise) && apply(E{E::Undo}));
    const auto before = independent::Encode(ed.project);
    const auto oldSelection = selected;
    const auto undoCount = ed.undo.size(), redoCount = ed.redo.size();
    const auto oldSaves = saves;
    E level{E::Level}; level.refs = {{0,1},{0,2}}; level.y = 10;
    CHECK(!apply(level) && error.find("No change") != std::string::npos);
    E ground{E::ToGround}; ground.refs = level.refs; ground.ys = {10,10};
    CHECK(!apply(ground));
    E move{E::MoveAll}; move.x = move.z = 0;
    CHECK(!apply(move));
    E rename{E::NameColour}; rename.area = 0; rename.elementId = 1; rename.name = "";
    CHECK(!apply(rename));
    CHECK(independent::Encode(ed.project) == before && selected == oldSelection);
    CHECK(ed.undo.size() == undoCount && ed.redo.size() == redoCount && saves == oldSaves);
    CHECK(apply(E{E::Redo}) && ed.project.features[0].pts[0].y == 11);
    CHECK(ed.project.features[0].pts[0].id == 1 && ed.project.nextId == 3);
    CHECK(apply(E{E::Undo}));
    raise.y = 2;
    CHECK(apply(raise) && ed.redo.empty() && ed.project.features[0].pts[0].y == 12);
}

static void TestIndependentHistoryRefitHint() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    ed.project.Create(0,false).pts = {{-40,0,10,0,1},{0,0,10,0,2},{40,0,10,0,3}};
    ed.project.Create(1,false).pts = {{0,0,10,0,4},{0,8,10,0,5}};
    ed.project.nextId = 6;
    ed.project.forks.push_back({2,4,0,0,.25});
    independent::Options opt;
    independent::Ref selected{1,4};
    std::string error;
    int saves = 0;
    auto apply = [&](const E& event) {
        return ed.Apply(independent::Design(ed.project),event,selected,opt,20,
                        [&](const independent::Project&, std::string&) { ++saves; return true; },error);
    };
    E detach{E::DetachFork}; detach.refs = {{1,4}};
    CHECK(apply(detach));
    const auto before = independent::Encode(ed.project);
    opt.width = 20;
    CHECK(!apply(E{E::Undo}) && error.find("road settings") != std::string::npos);
    CHECK(ed.undo.size() == 1 && ed.redo.empty() && saves == 1 && selected == (independent::Ref{1,4}));
    CHECK(independent::Encode(ed.project) == before);
    opt.width = 6;
    CHECK(apply(E{E::Undo}) && ed.project.forks.size() == 1);
}

static void TestProjectLocksAndHistory() {
    using E = mapview::MapEvent;
    independent::Editor ed;
    auto& p = ed.project;
    p.Create(65,false).pts = {{0,0,4,1,1},{10,0,5,2,2}};
    p.Create(1,true).pts = {{0,10,4,1,3}};
    p.nextId = 4;
    independent::Ref selected{65,1};
    std::string error, saved;
    bool writable = true;
    auto apply = [&](const E& e) {
        return ed.Apply(independent::Design(p),e,selected,{},2,
            [&](const auto& project,std::string&) {
                if (!writable) return false;
                saved = independent::Encode(project);
                return !saved.empty();
            },error);
    };
    E lock{E::LockColour}; lock.area=65; lock.elementId=1;
    CHECK(apply(lock) && !selected.Ok() && saved.starts_with("SDPROJECT 8 "));
    independent::Project copy;
    CHECK(independent::Decode(saved,&copy) && copy.locks.contains(1) && independent::Encode(copy)==saved);
    copy.locks.insert(99);
    CHECK(!independent::Validate(copy));
    const auto original = saved;
    E move{E::MoveAll}; move.x=1;
    CHECK(!apply(move) && !apply(E{E::ClearAll}) && saved == original);
    E batch{E::Heights}; batch.refs={{1,3},{65,1}}; batch.y=1;
    CHECK(!apply(batch) && independent::Encode(p)==original);
    CHECK(ed.undo.size()==1 && std::string(ed.undo.back().label)=="Lock element");
    batch.refs.resize(1);
    CHECK(apply(batch) && p.features[1].pts[0].y==5);
    writable=false;
    CHECK(!apply(E{E::Undo}) && ed.redo.empty() && ed.undo.size()==2);
    writable=true;
    CHECK(apply(E{E::Undo}) && saved==original);
    CHECK(!ed.redo.empty() && std::string(ed.redo.back().label)=="Offset heights");
    CHECK(apply(E{E::Redo}) && !ed.undo.empty() && std::string(ed.undo.back().label)=="Offset heights");
    CHECK(apply(lock) && p.locks.empty() && saved.starts_with("SDPROJECT 4 "));
    CHECK(ed.undo.size()==2 && std::string(ed.undo.back().label)=="Unlock element");
    CHECK(apply(E{E::Undo}) && p.locks.contains(1));
    lock.elementId=2;
    CHECK(!apply(lock) && p.locks.contains(1));

    lock.elementId=1;
    CHECK(apply(lock) && p.locks.empty());
    const auto beforeBatch = saved;
    E batchMove{E::MoveMany}; batchMove.z = 3; batchMove.refs = {{1, 3}, {65, 1}};
    CHECK(apply(batchMove));
    const auto moved = selection::Resolve(independent::Design(p), batchMove.refs);
    CHECK(moved.size() == 2 && moved[0].ref.area == 65 && moved[0].z == 3 && moved[1].z == 13);
    CHECK(apply(E{E::Undo}) && saved == beforeBatch);
    const auto restored = selection::Resolve(independent::Design(p), batchMove.refs);
    const auto* first = selection::FirstPicked(restored, batchMove.refs);
    CHECK(first && first->ref.area == 1 && first->z == 10);
}

static void TestIndependentEditor() {
    using E = mapview::MapEvent;
    independent::Editor editor;
    independent::Options opt;
    independent::Ref selection;
    std::string saved, error;
    bool writable = true;
    auto apply = [&](const E& event) {
        return editor.Apply(independent::Design(editor.project), event, selection, opt, 10,
            [&](const independent::Project& p, std::string& why) {
                if (!writable) { why = "disk full"; return false; }
                saved = independent::Encode(p);
                return !saved.empty();
            }, error);
    };
    E road{E::PlantMany};
    road.area = 0; road.road = true;
    road.pts = {{0,0,12.125}, {40,0,12.125}, {40,40,12.125}};
    CHECK(apply(road));
    CHECK(editor.undo.size() == 1 && selection.id == 3);
    CHECK(!apply(E{E::Move,2,40,40,NAN}) && editor.undo.size() == 1 && selection.id == 3);
    // Releasing Move twice at the same resting player position must not
    // create an invisible history entry, change the file or discard Redo.
    CHECK(apply(E{E::Move,2,83.516707428691049,147.76785168254648,NAN}));
    CHECK(apply(E{E::Move,2,83.516707428691049,147.76785168254648,12.25}));
    CHECK(apply(E{E::Undo}) && editor.redo.size() == 1);
    const auto atFeet = saved;
    CHECK(!apply(E{E::Move,2,83.516707447875362,147.76785173738062,NAN}));
    CHECK(error.find("Already there") != std::string::npos && saved == atFeet);
    CHECK(editor.undo.size() == 2 && editor.redo.size() == 1 && selection.id == 3);
    CHECK(apply(E{E::Move,2,83.517707428691049,147.76785168254648,NAN}));
    CHECK(apply(E{E::Undo}) && saved == atFeet);
    CHECK(apply(E{E::Undo}) && editor.undo.size() == 1);
    E insert{E::PlantMany};
    insert.area = 0; insert.road = true; insert.value = "insert";
    insert.pts = {{15,0,12.125}};
    CHECK(apply(insert) && editor.project.features[0].pts[1].id == 4);
    CHECK(apply(E{E::Undo}) && editor.project.features[0].pts.size() == 3);
    E add{E::Add};
    add.area = 1; add.y = 12.125;
    CHECK(apply(add) && selection.id == 5 && editor.redo.empty());
    const auto shared = selection;
    CHECK(independent::Index(independent::Design(editor.project), shared) == 3);
    const auto before = saved;
    CHECK(!apply(add) && saved == before && selection == shared);
    E move{E::Move,3,.01,0,12.333333333};
    writable = false;
    CHECK(!apply(move) && error == "disk full" && independent::Encode(editor.project) == before);
    CHECK(!apply(E{E::Undo}) && editor.undo.size() == 2 && editor.redo.empty());
    writable = true;
    CHECK(apply(move) && editor.project.features[0].pts[0].x == 0);
    CHECK(apply(E{E::Undo}) && editor.project.features[1].pts[0].x == 0);
    CHECK(apply(E{E::Redo}) && editor.project.features[1].pts[0].y == move.y);
    E heights{E::Heights}; heights.y = 1; heights.refs = {shared,{1,99}};
    const auto snapshot = saved;
    CHECK(!apply(heights) && independent::Encode(editor.project) == snapshot);
    opt.bounds = true; opt.x1 = 100; opt.z1 = 100;
    move.x = -1;
    CHECK(!apply(move) && saved == snapshot);
    opt.bounds = false;
    E bankEdit{E::SetBank}; bankEdit.refs = {{0,2}}; bankEdit.value = "0.5";
    E bankDown{E::Bank}; bankDown.refs = bankEdit.refs; bankDown.x = -1;
    bankEdit.slopePercent=true; bankEdit.value="6";
    CHECK(apply(bankEdit) && editor.project.features[0].pts[1].b==6);
    for (auto bad : {"-1","100.01","nan","6%","inf","6x",""}) {
        bankEdit.value=bad; CHECK(!apply(bankEdit) && editor.project.features[0].pts[1].b==6);
    }
    bankEdit.value="100"; CHECK(apply(bankEdit) && editor.project.features[0].pts[1].b==100);
    bankEdit.value="0"; CHECK(apply(bankEdit) && editor.project.features[0].pts[1].b==0);
    CHECK(apply(bankDown) && editor.project.features[0].pts[1].b==-1);
    bankEdit.slopePercent=false; bankEdit.value="0.5";
    CHECK(apply(bankEdit));
    CHECK(apply(bankDown) && editor.project.features[0].pts[1].b == 0);
    CHECK(apply(bankDown) && editor.project.features[0].pts[1].b == -1);
    CHECK(apply(E{E::Undo}) && editor.project.features[0].pts[1].b == 0);
    CHECK(apply(E{E::Redo}) && editor.project.features[0].pts[1].b == -1);
    bankEdit.value = "6";
    CHECK(apply(bankEdit) && Near(editor.project.features[0].pts[1].b, 10.5104235266, 1e-9));
    bankEdit.value = "45.01";
    CHECK(!apply(bankEdit) && Near(bank::PctToDeg(editor.project.features[0].pts[1].b), 6, 1e-9));
    const auto d = independent::Design(editor.project);
    const auto al = align::Build(d.f[0], 0, [](auto&){ return 15.; }, 5);
    const auto surface = bank::Make(al, [](const align::Bend& b){ return b.pi.b; }, 10, 1);
    opt.road = &surface;
    CHECK(apply(E{E::BakeBank}));
    independent::Project copy;
    CHECK(independent::Decode(saved, &copy, &error));
    if (copy.features.size() != 3) { CHECK(false); return; }
    const auto baked = independent::Design(copy);
    double y;
    CHECK(baked.f[2].shapedPad && !baked.f[2].tri.empty());
    CHECK(!stake::PadTop(baked.f[2],20,20,&y) && stake::PadTop(baked.f[2],10,0,&y));
    move.stake = independent::Index(baked, selection);
    CHECK(!apply(move));
    CHECK(apply(E{E::Undo}) && editor.project.features.size() == 2);
    CHECK(apply(E{E::Redo}) && editor.project.features[2].tri == baked.f[2].tri);
    CHECK(apply(E{E::ClearAll}) && editor.project.features.empty());
    CHECK(apply(E{E::Undo}) && editor.project.features.size() == 3);
    E rename{E::NameColour};
    rename.area = 2; rename.elementId = 3; rename.name = "  Red   quarry ";
    CHECK(apply(rename) && editor.project.features[2].name == "Red quarry");
    auto named = independent::Design(editor.project);
    CHECK(named.f[2].name == "P03 Red quarry");
    char tag;
    CHECK(mapview::FeatureCol(named.f[2], &tag) == mapview::ProjectColour(2) && tag == 'P');
    CHECK(mapview::FeatureCol(named.f[2], &tag) != mapview::FeatureCol("Red road", &tag));
    CHECK(apply(E{E::Undo}) && editor.project.features[2].name.empty());
    CHECK(apply(E{E::Redo}) && editor.project.features[2].name == "Red quarry");
    CHECK(apply(E{E::ClearAll}) && apply(road) && editor.project.features.front().Code() == "R04");
    CHECK(apply(E{E::Undo}) && apply(road) && editor.project.features.front().Code() == "R05");
    rename.area = 0; rename.elementId = 1;
    CHECK(!apply(rename) && editor.project.features.front().name.empty());
}

static void TestRadialLayout() {
    Rig r;
    for (ImVec2 screen : {ImVec2(800,600), ImVec2(1280,720), ImVec2(2560,1440)}) {
        ImGui::GetIO().DisplaySize = screen;
        ImGui::NewFrame();
        const float scale = radial::Wheel::Scale(screen,screen.y / 55.f);
        auto dl = ImGui::GetForegroundDrawList();
        radial::Wheel wheel{dl,{screen.x/2,screen.y/2},scale};
        for (const auto* labels : {radial::labels, radial::roadLabels}) for (int i=0; i<8; ++i) {
            const int start = dl->VtxBuffer.Size;
            wheel.Wedge(i,labels[i],i==5,true);
            // Textured glyph vertices must stay in their own wedge.
            for (int j=start; j<dl->VtxBuffer.Size; ++j) {
                const auto& v = dl->VtxBuffer[j];
                const auto white = ImGui::GetFontTexUvWhitePixel();
                if (v.uv.x == white.x && v.uv.y == white.y) continue;
                CHECK(fpselect::Sector(v.pos.x-wheel.c.x,v.pos.y-wheel.c.y,8,44*scale)==i);
            }
        }
        wheel.Hub("Cancel",false);
        wheel.Hint("Move R4   41.24 m   Release to move");
        radial::MovePlan plan;
        plan.Update(r.d.f[0],1,44,145,true);
        plan.Draw(wheel,r.d.f[0]);
        const int hintStart = dl->VtxBuffer.Size;
        wheel.Hint("R04 point 12   Scroll up to increase, down to decrease", "Radius  656.17 ft  (fits 126.34 ft)");
        bool valueDrawn = false;
        for (int j=hintStart; j<dl->VtxBuffer.Size; ++j) {
            const auto& v = dl->VtxBuffer[j];
            if (v.col == radial::gold) {
                valueDrawn = true;
                CHECK(v.pos.y > wheel.At(0,188).y && v.pos.y < wheel.At(0,220).y);
            }
        }
        CHECK(valueDrawn);
        CHECK(dl->VtxBuffer.Size > 100);
        bool fits = true;
        for (auto& v : dl->VtxBuffer)
            fits &= v.pos.x>=0 && v.pos.x<=screen.x && v.pos.y>=0 && v.pos.y<=screen.y;
        CHECK(fits);
        ImGui::Render();
    }
}

static void TestValueParsing() {
    double pct;
    CHECK(mapview::ParseBankAngle("12.75", pct) && Near(bank::PctToDeg(pct), 12.75, 1e-9));
    CHECK(mapview::ParseRange("17.625", pct, 3, 200) && pct == 17.625);
    CHECK(!mapview::ParseRange("2.99", pct, 3, 200));
    CHECK(mapview::ParseRange("0", pct, 0, 200) && mapview::ParseRange("200", pct, 0, 200));
    for (const char* bad : {"", "-0.1", "200.01", "3m", "nan", "inf"})
        CHECK(!mapview::ParseRange(bad, pct, 0, 200));
    CHECK(mapview::ParseBankAngle("0", pct) && pct == 0);
    CHECK(mapview::ParseBankAngle("30", pct) && Near(pct, 100 / std::sqrt(3.), 1e-9));
    CHECK(mapview::ParseBankAngle("45", pct) && pct == 100);
    for (const char* bad : {"", "-1", "45.01", "100", "1.2.3", "nan", "inf"})
        CHECK(!mapview::ParseBankAngle(bad, pct));
}

static void TestDefaults() {
    mapview::MapState defaults;
    CHECK(!defaults.unfinished && Near(defaults.tolerance, 0.03));
    CHECK(Near(mapview::NextTolerance(defaults.tolerance), 0.04) && Near(mapview::NextTolerance(0.50), 0.01));
    vol::Totals coverage; CHECK(!mapview::MissingCoverage(coverage)); coverage.missing = 1; CHECK(mapview::MissingCoverage(coverage));
    CHECK(defaults.contours && defaults.curves && !defaults.proposed && !defaults.tint && !defaults.cfContours);
    CHECK(defaults.detail == map_perf::Detail::Normal);
    CHECK(defaults.terrainOpacity == 1 && defaults.designOpacity == 1 && defaults.annotationOpacity == 1);
    CHECK(!map_perf::NeedsDesign(defaults.proposed, defaults.tint, defaults.cfContours));
    CHECK(map_perf::Opacity(defaults.terrainOpacity, true) == 0.5f);
}

static void TestClipEdge() {
    ImVec2 p(-20000, 5), q(20000, 5);
    CHECK(mapview::ClipEdge(p, q, {0, 0}, {10, 10}));
    CHECK(Near(p.x, 0, .01) && Near(q.x, 10, .01));
    p = {-10, -5}; q = {30, -5};
    CHECK(!mapview::ClipEdge(p, q, {0, 0}, {10, 10}));
}

static void TestFleetMarkers() {
    using namespace vehicle_markers;
    Rig r;
    Snapshot fleet;
    auto put = [&](double x, double z, const char* id) {
        Machine m; Identify(id, m); m.x = x; m.z = z; fleet.others.push_back(m);
    };
    // on a stick, beside it, in a tight cluster, unnamed, and out of view
    put(20, 0, "dozer"); put(23, 1, "large_loader_2"); put(24, 1, "delivered_volvo_l350h"); put(24, 1.2, "hauler");
    put(0, 10, ""); put(5000, 0, "truck");
    auto vertices = [&] { r.Frame(2); int n = 0; for (auto* w : GImGui->Windows) n += w->DrawList->VtxBuffer.Size; return n; };
    const int bare = vertices();
    r.in.liveVehicles = &fleet;
    const int marked = vertices();
    CHECK(marked > bare);
    r.st.annotationOpacity = 0;
    r.in.liveVehicles = nullptr;
    const int faded = vertices();
    r.in.liveVehicles = &fleet;
    CHECK(vertices() == faded);
    r.st.annotationOpacity = 1;

    // The stick under a machine is still the thing a click finds, and nothing else changes.
    r.Clear();
    r.Click(0, r.Px(20, 0));
    CHECK(r.hit == 1);
    r.Clear();
    r.Click(0, r.Px(0, 10));
    CHECK(r.hit < 0);

    // Placement at three paper scales, including the cluster.
    r.Frame();
    ImGui::NewFrame();
    ImGui::Begin("##fleet");
    for (float k : {1.f, 4/3.f, 2.f}) for (double ppm : {0.1, 1., 10., 40.}) {
        paper::g_k = k;
        const ImVec2 a(0, 0), b(1000*k, 700*k);
        const mapview::Proj P{20, 0, ppm, ImVec2(500*k, 350*k)};
        Visible seen;
        Gather(fleet, P, a, b, nullptr, k, seen);
        int stood = seen.count;
        for (int i = 0; i < seen.count; ++i) stood += seen.marks[i].more;
        CHECK(stood == (ppm == .1 ? 6 : 5) || ppm == 40.);  // merged, never lost
        CHECK(ppm > 1 || seen.count <= 3);
        const ImVec2 stick = P(20, 0);
        std::vector<ImVec4> avoid{Around(stick, 8*k, 8*k), {stick.x + 8*k, stick.y - 17*k, stick.x + 30*k, stick.y - 2*k}};
        const auto before = avoid;
        std::vector<ImVec4> labels;
        DrawLabels(seen, a, b, k, paper::kSmall, avoid, [&](ImVec2 p, const char* s) {
            const ImVec2 ts = ImGui::CalcTextSize(s);
            labels.push_back({p.x, p.y, p.x + ts.x, p.y + ts.y});
        });
        CHECK(!labels.empty() && avoid.size() == before.size());
        for (size_t i = 0; i < labels.size(); ++i) {
            const auto& l = labels[i];
            CHECK(l.x >= a.x && l.y >= a.y && l.z <= b.x && l.w <= b.y);
            for (const auto& o : before) CHECK(!Hits(l, o));
            for (size_t j = 0; j < i; ++j) CHECK(!Hits(l, labels[j]));
            for (int j = 0; j < seen.count; ++j)
                CHECK(!Hits(l, Around(ImVec2(float(seen.marks[j].x), float(seen.marks[j].y)), kHalfW*k, kHalfH*k)));
        }
    }
    paper::g_k = 1;
    ImGui::End();
    ImGui::Render();

    // A machine spawned beside the player, zoomed right out: drawn once, on foot and seated. A mod's own bucket or
    // blade stays off the seated machine, and mod machines are drawn like the rest on foot.
    {
        const mapview::Proj P{0, 0, .5, ImVec2(500, 350)};
        const ImVec2 me = P(0, 0);
        Snapshot beside;
        for (const char* id : {"dozer", "my_bucket"}) { Machine m; Identify(id, m); m.x = beside.others.empty() ? 6 : -60; beside.others.push_back(m); }
        auto count = [&] { Visible seen; Gather(beside, P, ImVec2(0, 0), ImVec2(1000, 700), &me, 1, seen); return seen.count; };
        CHECK(count() == 2);
        beside.others[1].x = -6;
        beside.seated = true;
        CHECK(count() == 1);
        beside.others[0].x = -100;
        beside.seated = false;
        CHECK(count() == 2);
    }
    // Seated with no known heading: still a vehicle symbol, not a dot.
    r.in.have = true;
    fleet.seated = true; fleet.directed = false;
    r.Frame();
    auto reds = [&](ImVec2 at) {
        float most = 0;
        for (auto* w : GImGui->Windows) for (const auto& v : w->DrawList->VtxBuffer)
            if (v.col == paper::kRed && std::abs(v.pos.x - at.x) < 12 && std::abs(v.pos.y - at.y) < 12) most = std::max(most, std::abs(v.pos.y - at.y));
        return most;
    };
    CHECK(reds(r.Px(r.in.px, r.in.pz)) > 8);                  // the old dot reached 6
    fleet.seated = false;

    const Visible::Mark lone{0, 0, &fleet.others[0], 0}, group{0, 0, &fleet.others[1], 2}, modded{0, 0, &fleet.others[2], 0}, blank{0, 0, &fleet.others[4], 0};
    CHECK(Name(lone, nullptr).text == "dozer" && Name(group, nullptr).text == "loader +2");
    CHECK(Name(modded, nullptr).text == "volvo l350h" && Name(blank, nullptr).text == "machine");
    fleet.others[0].driver=0;
    fleet.others[1].driver=2;
    fleet.others[2].driver=3;
    CHECK(Name(lone,nullptr).text=="P0  dozer" && Name(modded,nullptr).text=="P3  volvo l350h");
    CHECK(Name(group,nullptr).text=="loader +2"); // no single driver for a cluster

    // The wheel reaches both ends of the wider range and stops there.
    r.Move(r.Mid());
    for (int i = 0; i < 60; ++i) { ImGui::GetIO().AddMouseWheelEvent(0, -1); r.Frame(); }
    CHECK(Near(r.st.ppm, .1));
    for (int i = 0; i < 60; ++i) { ImGui::GetIO().AddMouseWheelEvent(0, 1); r.Frame(); }
    CHECK(Near(r.st.ppm, 80));
}

struct Case { const char* name; void (*run)(); };

static void TestSavedRoadsPanel() {
    Rig r;
    r.st.edit = true;
    r.st.savedRoads.open = true;
    saved_roads::SavedRoadsInput sr;
    sr.siteKnown = true;
    sr.siteSlug = "flower_hill";
    sr.canSave = true;
    sr.canRestore = true;
    sr.selectedRoadDefaultName = "North haul";
    sr.occupiedMask = (1u << 2); // Blue occupied
    sr.lockedMask = (1u << 0);   // Red locked
    sr.allowedMask = 0xFF;
    saved_roads::SavedRoadRow liveRow;
    liveRow.id = 1; liveRow.name = "North haul"; liveRow.points = 4; liveRow.lengthM = 95.0;
    liveRow.crownPct = 2.5; liveRow.live = {saved_roads::LiveStatus::Exact, 1, 1, 0, "R01"};
    saved_roads::SavedRoadRow missingRow;
    missingRow.id = 2; missingRow.name = "South spur"; missingRow.points = 3; missingRow.lengthM = 60.0;
    missingRow.live = {saved_roads::LiveStatus::Missing, -1, 0, SIZE_MAX, ""};
    sr.saved = {liveRow, missingRow};
    r.in.independent = true;
    r.in.savedRoads = &sr;
    r.Frame(2);
    CHECK(r.st.savedRoads.open);
    CHECK(std::string(r.st.savedRoads.saveName) == "North haul");
    sr.update.id=1; sr.update.previousName="Final haul";
    r.Frame(2);
    CHECK(std::string(r.st.savedRoads.saveName) == "Final haul");
    CHECK(!r.st.savedRoads.update.Click(sr.update,"Final haul",ImGui::GetTime()));
    sr.update.id=2;
    r.Frame(2);
    CHECK(!r.st.savedRoads.update.target.id);
    r.st.Reset();
    CHECK(!r.st.savedRoads.open && !r.st.savedRoads.preview.active);
}

// Layers > Satellite reads the site only while it is on, keeps one texture and follows digging and a change of site.
static void TestSatelliteLayer() {
    Rig r;
    int reads = 0; uint8_t top = 1;
    auto site = [&](int w, int h) {
        r.in.photo = {w, h, -20, -30, .5,
            [](ground_photo::Material* m) { m[0] = {"gravel", {.56f, .56f, .55f}}; m[1] = {"dirt", {.59f, .38f, .28f}}; return 2; },
            [&](int row, int, int count, ground_photo::Cell* out) {
                reads++;
                for (int i = 0; i < count; i++) out[i] = {5, uint8_t(row == 10 ? 0 : top), 1};
                return true;
            }};
    };
    auto press = [&](const char* name) {
        const auto* spec = mapview::BindingSpec(name);
        CHECK(spec && spec->menu);
        if (!spec || !spec->menu) return;
        commands::Begin(spec->setting,spec->menu); r.Frame();
        commands::Begin(); r.Frame();
    };
    auto images = [&] {
        int n = 0;
        for (const ImDrawList* dl : ImGui::GetDrawData()->CmdLists) for (const auto& c : dl->CmdBuffer)
            if (r.st.photoTexture.tex && c.TexRef._TexData == r.st.photoTexture.tex && c.ElemCount) n++;
        return n;
    };
    // the renderer's side of the contract, as the game's backend does it after each frame
    auto backend = [&] {
        auto* t = r.st.photoTexture.tex;
        if (!t) return;
        if (t->Status == ImTextureStatus_WantDestroy) { t->SetTexID(ImTextureID_Invalid); t->SetStatus(ImTextureStatus_Destroyed); }
        else if (t->Status == ImTextureStatus_WantCreate) { t->SetTexID(ImTextureID(77)); t->SetStatus(ImTextureStatus_OK); }
        else if (t->Status == ImTextureStatus_WantUpdates) t->SetStatus(ImTextureStatus_OK);
    };
    r.st.photoRows = 50;
    press("layer satellite"); CHECK(!r.st.satellite);      // no ground materials on this game: stays off
    site(120, 100);
    r.Frame(4); CHECK(!reads && !r.st.photoTexture.tex);
    press("layer satellite"); CHECK(r.st.satellite);
    r.Frame(4); backend();
    auto* tex = r.st.photoTexture.tex;
    CHECK(tex && tex->Width == 120 && tex->Height == 100 && images() == 1);
    CHECK(ImGui::GetPlatformIO().Textures.contains(tex));
    r.Frame(4); CHECK(tex->Status == ImTextureStatus_OK);   // nothing dug, nothing uploaded
    top = 0; bool sent = false;
    for (int i = 0; i < 20; i++) { r.Frame(); sent |= tex->Status == ImTextureStatus_WantUpdates; backend(); }
    CHECK(sent && images() == 1);
    CHECK(!memcmp(tex->Pixels, r.st.photo.rgba.data(), size_t(tex->GetSizeInBytes())));
    r.in.site = 8; site(60, 80);                            // another site: the same texture object at its new size
    for (int i = 0; i < 12; i++) { r.Frame(); backend(); }
    CHECK(r.st.photoTexture.tex == tex && tex->Width == 60 && tex->Height == 80 && images() == 1);
    press("layer satellite"); reads = 0;
    r.Frame(3); CHECK(!r.st.satellite && !reads && !images());
}

#define CASE(f) {#f, f}
// Every case builds its own Rig, so native_tests.py can run them in separate processes.
static const Case kCases[] = {
    CASE(TestFleetMarkers),
    CASE(TestSatelliteLayer),
    CASE(TestRadialLayout),
    CASE(TestNearestProjectEnd),
    CASE(TestInsertOnClosingLeg),
    CASE(TestTrimmedProjectTransition),
    CASE(TestPadTransitionEditor),
    CASE(TestMultiplayerPads),
    CASE(TestAutoDivide),
    CASE(TestDirectBake),
    CASE(TestGuestBakeObservedCopies),
    CASE(TestBakeRefusalNotice),
    CASE(TestWindowedMapNotices),
    CASE(TestGroundChange),
    CASE(TestQuantitiesCoverage),
    CASE(TestGroupOwnersAboveMap),
    CASE(TestEarthworkReport),
    CASE(TestTwoPadEntrances),
    CASE(TestForkEditor),
    CASE(TestJunctionNetwork),
    CASE(TestIndependentNoOpHistory),
    CASE(TestIndependentHistoryRefitHint),
    CASE(TestProjectLocksAndHistory),
    CASE(TestIndependentEditor),
    CASE(TestBranchEdges),
    CASE(TestGroundLines),
    CASE(TestBankEdgeSampling),
    CASE(TestBankEdgeReentry),
    CASE(TestFrameSurfaceHashes),
    CASE(TestValueParsing),
    CASE(TestProfilePanel),
    CASE(TestProfileSection),
    CASE(TestSmallSectionDrag),
    CASE(TestProfileBank),
    CASE(TestReadoutUnits),
    CASE(TestSettingsSnapshot),
    {"TestRoadWidthControls(false)", [] { TestRoadWidthControls(false); }},
    {"TestRoadWidthControls(true)", [] { TestRoadWidthControls(true); }},
    CASE(TestProjectPaths),
    CASE(TestCheckPanel),
    CASE(TestCheckLanguage),
    CASE(TestDefaults),
    CASE(TestClipEdge),
    CASE(TestCardPlace),
    CASE(TestSelectNone),
    CASE(TestTraceCappedKeepsInterval),
    CASE(TestGridZoom),
    CASE(TestRampAndBands),
    CASE(TestShadeAndCfContours),
    CASE(TestOff),
    CASE(TestMeasure),
    CASE(TestViewAndRightClick),
    CASE(TestToolbar),
    CASE(TestDrag),
    CASE(TestSnap),
    CASE(TestAdd),
    CASE(TestDelete),
    CASE(TestCancel),
    CASE(TestDesignChanges),
    CASE(TestImportPanel),
    CASE(TestSavedRoadsPanel),
    CASE(TestExtent),
    CASE(TestMoveAll),
    CASE(TestClearAll),
    CASE(TestRampRange),
    CASE(TestVehicle),
    CASE(TestSweptPath),
    CASE(TestSweptPathPropertiesPlacement),
    CASE(TestSweptPathScalePlacement),
    CASE(TestRigRoadWidth),
    CASE(TestSharedRoadWidth),
    CASE(TestSelectedPointRows),
    CASE(TestMultiSelect),
    CASE(TestMultiLocked),
    CASE(TestSelectionDrawAfterToggle),
    CASE(TestBoxSelect),
    CASE(TestMultiDrag),
    CASE(TestRoadTools),
    CASE(TestProjectRampHistory),
    CASE(TestStickMenu),
    CASE(TestMenuVehicle),
    CASE(TestLockedStickMenu),
    CASE(TestRampClickLocked),
    CASE(TestSelectionPanel),
    CASE(TestLocalizedSelectionPanel),
    CASE(TestPanelLocked),
    CASE(TestStakeConvertPanel),
    CASE(TestStakeCopyShortcuts),
    CASE(TestReversePickLevel),
    CASE(TestNoticeAndFooterGeometry),
    CASE(TestFooterTooltips),
    CASE(TestOverlayToolbar),
    CASE(TestConnectNeedsEdit),
    CASE(TestDraftHintGeometry),
    CASE(TestDraftControlsLayer),
    CASE(TestLegendZoom),
    CASE(TestLegendLocks),
    CASE(TestDmNames),
    CASE(TestDmRename),
    CASE(TestDmSelectAll),
    CASE(TestDmZoom),
    CASE(TestDmHide),
    CASE(TestDmWorldLock),
    CASE(TestUndoRedo),
    CASE(TestRoadMenuScope),
    CASE(TestRampPreview),
    CASE(TestIndependentPages), CASE(TestAdoptSharedElement),
    CASE(TestIndependentOverlap),
    CASE(TestContinueAndRowActions),
    CASE(TestIndependentSnaps),
    CASE(TestLocalization),
    CASE(TestLocalizedDrawing),
    CASE(TestDrawingMessages),
    CASE(TestPenPad),
    CASE(TestNativeRoadPreview),
    CASE(TestPenPendingLifecycle),
    CASE(TestPenRoad),
    CASE(TestPenSnaps),
    CASE(TestPenBlocked),
    CASE(TestPenMark),
    CASE(TestPenLocks),
    CASE(TestFirstRoadTools),
    CASE(TestFoldedRoadCommands),
    CASE(TestRoadPropertySections),
    CASE(TestRoadMenu),
    CASE(TestSharedMenus),
    CASE(TestPropertyTabs),
    CASE(TestPropertyResets),
    CASE(TestLoopRoad),
    CASE(TestMapWindow),
    CASE(TestLegendFold),
    CASE(TestStatusBar),
    CASE(TestDashClip),
    CASE(TestShareSteps),
    CASE(TestFileLanguage),
    CASE(TestOpacity),
    CASE(TestBankDock),
    CASE(TestLegBankPlot),
    CASE(TestRoughTag),
    CASE(TestBankResizeAndSurveyPanel),
    CASE(TestAddToDrafts),
    CASE(TestEditNoneAndCancel),
    CASE(TestManualHeightDisplay),
    CASE(TestKeysCardLayer),
    CASE(TestLocalizedLayers),
    CASE(TestLocalizedMapControls),
    CASE(TestSourceSelector),
    CASE(TestActionBindings),
    CASE(TestOverlayControllerCell),
    CASE(TestDuplicateShortcuts),
    CASE(TestOfferedActions),
    CASE(TestCommandMenus),
    CASE(TestKeybindsPanel),
    CASE(TestMapUpdateTrack),
};
#undef CASE

// No arguments: every case in order. --list: the case names. Otherwise the named cases.
int main(int argc, char** argv) {
    if (argc == 2 && !strcmp(argv[1], "--list")) {
        for (const Case& c : kCases) puts(c.name);
        return 0;
    }
    if (argc < 2) for (const Case& c : kCases) c.run();
    for (int i = 1; i < argc; i++) {
        const Case* found = nullptr;
        for (const Case& c : kCases) if (!strcmp(c.name, argv[i])) found = &c;
        if (!found) { printf("Unknown case %s\n", argv[i]); return 2; }
        found->run();
    }
    printf("mapview: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
