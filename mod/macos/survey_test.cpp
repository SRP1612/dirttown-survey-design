// Offline host. On Mac also load the packaged dylib through its actual entry point.
#ifdef NDEBUG
#error The simulated host requires active assertions
#endif
#define NOMINMAX
#define SURVEY_MAC_TEST
#include "survey_mac.cpp"
#include "canvas_test.h"
#include "storage_test.h"
#include "geometry_test.h"
#include "contours_test.h"
#include "road_test.h"
#include "exchange_test.h"
#ifdef _WIN32
#include "../tests/visual/raster.h"
#endif
#include <cassert>
#include <cstdarg>
#include <string>
#include <map>

namespace fixture {
std::map<std::string, std::string> settings = {
    {"origin easting", "0"}, {"origin northing", "0"}, {"readout units", "metric"},
    {"target elevation m", "here"}
};
void (*callback)(uintptr_t);
void (*render)(uintptr_t);
bool pointerFree = false, allowGrid = false;
int queries = 0;
std::string pressed, state, hint, toast, logs;
bool havePosition = true, haveSurface = true, controlled = true;
double x = 64, z = 70, ground = 30;
unsigned flags = DTM_HEIGHT;
int cards = 0;
MLApi host{};
DTMFleetV1 table{};

void log(const char*, const char* fmt, ...) {
    char text[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    logs += text;
    logs += '\n';
}
void setup() {
    host.version = 5;
    host.game_id = "8bc760ee0dcf";
    host.engine = 1;
    host.Log = log;
    host.Subscribe = [](const char* mod, int event, void* fn) {
        assert(!strcmp(mod, "survey_mac") && (event == ML_TICK || event == ML_FRAME));
        (event == ML_TICK ? callback : render) = reinterpret_cast<void(*)(uintptr_t)>(fn);
        return 1;
    };
    host.FreeMouse = [](const char*, int on) { pointerFree = on != 0; };
    host.ImGui = [](MLImGui* ui) {
        ui->context = ImGui::GetCurrentContext();
        ImGui::GetAllocatorFunctions(&ui->alloc, &ui->free, &ui->user);
        ui->scale = 1;
        return int(ui->context != nullptr);
    };
    host.Controlled = [](uintptr_t site) -> uintptr_t { return site && controlled ? 42 : 0; };
    host.PlayerPos = [](uintptr_t, double* p) {
        p[0] = x; p[1] = 30.920; p[2] = z;
        return int(havePosition);
    };
    host.KeyPressed = [](const char*, const char* key) { return int(pressed == key); };
    host.KeyName = [](const char*, const char* key, char* out, int n) {
        return snprintf(out, n, "%s", key);
    };
    host.Setting = [](const char*, const char* key, char* out, int n) {
        return snprintf(out, n, "%s", settings.at(key).c_str());
    };
    host.Toast = [](const char* message) { toast = message; };
    host.Card = [](const MLCard* card) {
        assert(!strcmp(card->title, "S&D Survey") && card->keys == 3);
        state = card->state;
        hint = card->hint;
        ++cards;
    };
    table.version = DTM_FLEET_VERSION;
    table.size = sizeof table;
    table.Surface = [](uintptr_t site, double sx, double sz, DTMSurface* surface) {
        assert(site && (allowGrid || (sx == x && sz == z)));
        ++queries;
        *surface = {flags, ground, 0};
        return int(haveSurface);
    };
}
void step(const char* key = "", uintptr_t site = 1, int elapsed = 120) {
    testTime += elapsed;
    toast.clear(); hint.clear(); state.clear();
    pressed = key;
    callback(site);
}
bool has(const std::string& text, const char* piece) {
    return text.find(piece) != std::string::npos;
}
void initUi() {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1280, 800);
    unsigned char* pixels;
    int w,h;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
}
void drawFrames() {
    assert(render);
    for (int i=0; i<3; ++i) {
        ImGui::NewFrame();
        render(i == 1 ? 0 : 1);
        ImGui::Render();
        assert(pointerFree);
    }
    assert(ImGui::GetDrawData()->TotalVtxCount > 200);
}
void designTests(const char* folder) {
    using namespace macsurvey;
    Project sample{};
    char message[128];
    assert(importWindows(std::getenv("SURVEY_EXAMPLE_DIR"),9,sample,message,sizeof message));
    assert(sample.road && sample.roadWidth==6 && stationAt(sample,2)==35 &&
           roadReading(sample,{74,70,0}).grade==5 && !strcmp(sample.featureName,"Access road"));
    Field f;
    assert(f.record({0,0,12,"Origin"}) && f.record({10,0,12}) &&
           f.record({10,-10,12}) && f.record({0,-10,12}) && f.boundary());
    assert(!f.amend({0,0,3}) && !f.amend({5,2,4}) && !f.amend({NAN,2,1}));
    assert(f.amend({0,-10,11,"Drain"}) && f.project.points[3].ground==11);
    assert(f.drain(12,2) && f.project.northGrade==-2 &&
           std::abs(designAt(f.project,0,-10)-11.8)<1e-9);
    assert(!f.drain(12,-1) && !f.level(12,101,0) && !f.align(6));
    assert(f.calculate());
    while (f.running) f.sample([](double,double,double& h){ h=12; return true; });
    assert(f.estimate.done && std::abs(f.estimate.cut-10)<1e-8 && f.estimate.fill==0);
    assert(f.level(12,2,3) && !f.estimate.done && designAt(f.project,10,-10)==12.5);
    assert(f.calculate());
    while (f.running) f.sample([](double,double,double& h){ h=12; return true; });
    assert(std::abs(f.estimate.fill-25)<1e-8);
    assert(f.level(12) && !f.project.northGrade && !f.project.eastGrade);
    f.undo();
    assert(f.project.northGrade==3);
    assert(!f.request(Request::Import,folder) && !f.request(Request::Import,folder,true));
    assert(f.project.count==4 && f.project.northGrade==3 && f.dirty);
    assert(!f.request(Request::Export,folder) && f.request(Request::Export,folder,true));
    assert(!f.request(Request::Import,folder) && f.request(Request::Import,folder,true));
    assert(!f.project.hasDesign && f.project.closed && f.project.points[2].ground==12.5 && f.dirty);
    assert(f.boundary() && f.align(6) && !f.boundary());
    f.clearDesign();
    assert(!f.project.road && !f.align(0) && !f.align(26));
    f.undo();
    assert(f.project.road && f.project.roadWidth==6);
    assert(f.scan({}) && f.scanning);
    f.leave();
    assert(!f.scanning && !f.contours.done);
}
void projectTests(const char* folder) {
    using namespace macsurvey;
    step("record point");
    step("record point");
    assert(field.project.count == 1 && has(toast,"Already"));
    haveSurface = false;
    step("record point");
    assert(field.project.count == 1 && has(toast,"skipped"));
    haveSurface = true;
    x += 4; step("record point");
    z += 3; step("record point");
    x -= 4; step("record point");
    assert(field.boundary() && area(field.project) == 12);
    assert(field.level(ground - .5));
    field.stake = Stake::Line;
    z += 1; step();
    assert(has(hint, "To leg") && has(hint,"1.00 m"));
    step("map");
    drawFrames();
    assert(field.calculate());
    allowGrid = true;
    for (int i=0; i<5 && field.running; ++i) {
        queries = 0;
        step();
        assert(queries <= 25);
    }
    assert(field.estimate.done && !field.estimate.missing &&
           std::abs(field.estimate.cut - 6) < 1e-9 && field.estimate.fill == 0);
    assert(field.scan(current));
    for (int i=0;i<50 && field.scanning;++i) {
        queries=0; step(); assert(queries<=25);
    }
    assert(field.contours.hasData() && field.contours.samples==Contours::total);
    assert(field.scan(current));
    const auto hill = [](double sx,double sz,double& h){
        const double dx=sx-x,dz=sz-z;
        h=dx*.18+dz*.23+std::sin(dx*.83+dz*.24)*.4;
        return true;
    };
    while (field.scanning) field.sample(hill);
    for (int i=0;i<4;++i) {
        field.selected=i;
        auto a=field.project.points[i];
        hill(a.x,a.z,a.ground);
        if (i==3) std::strcpy(a.name,"Outlet");
        assert(field.amend(a));
    }
    assert(field.drain(ground,2));
    panel.interval=.1;
    for (panel.page=0;panel.page<5;++panel.page) drawFrames();
    panel.page=2;
    assert(field.calculate());
    while (field.running) field.sample(hill);
    drawFrames();
#ifdef _WIN32
    if (const auto* path = std::getenv("SURVEY_FRAME_PPM")) {
        raster::Image image(1280,800,{.23f,.26f,.25f,1});
        assert(raster::Draw(image,*ImGui::GetDrawData()).empty());
        assert(raster::SavePpm(path,image));
    }
#endif
    step("map");
    z-=2; step("clear"); assert(has(state,"Pad "));
    step("target"); assert(has(state,"Target ") && !has(state,"Pad "));
    step("clear");
    z+=2; step(); assert(!has(state,"Pad "));
    assert(field.boundary());
    field.clearDesign();
    assert(field.align(2));
    z-=1; step(); assert(has(state,"Road "));
    z+=1;
    step("map");
    panel.page=4;
    drawFrames();
#ifdef _WIN32
    if (const auto* path = std::getenv("SURVEY_FRAME_PPM")) {
        raster::Image image(1280,800,{.23f,.26f,.25f,1});
        assert(raster::Draw(image,*ImGui::GetDrawData()).empty());
        assert(raster::SavePpm(std::string(path)+".road.ppm",image));
    }
#endif
    field.clearDesign();
    assert(field.boundary() && field.level(ground-.5));
    panel.page=0;
    assert(field.request(Request::Save, folder) && !field.dirty);
    assert(!field.request(Request::Save, folder) && field.pending == Request::Save);
    field.pending = Request::None;
    field.remove();
    assert(!field.estimate.done && !field.project.closed && field.dirty);
    field.undo();
    assert(field.project.closed && !field.canUndo);
    assert(!field.request(Request::New,folder) && field.project.count == 4);
    assert(field.request(Request::New,folder,true) && !field.project.count);
    assert(!field.request(Request::Load,folder) && field.request(Request::Load,folder,true));
    assert(field.project.closed && field.project.count == 4);
    assert(field.calculate());
    step("",2);
    assert(field.detached && !field.running && !pointerFree && !panel.open);
    assert(!field.record({5,5,5}) && field.project.count == 4);
    allowGrid = false;
    step("map");
    drawFrames();
    testTime += 600;
    render(0);
    assert(!pointerFree && !panel.open);
}
} // namespace fixture

#ifdef __APPLE__
extern "C" const MLApi* ModLoaderApi(int version) {
    return version == 5 ? &fixture::host : nullptr;
}
extern "C" const DTMFleetV1* DTMGetFleetApi(uint32_t version) {
    return version == DTM_FLEET_VERSION ? &fixture::table : nullptr;
}
#endif

int main(int argc, char** argv) {
    using namespace fixture;
    setup();
    initUi();
#ifdef __APPLE__
    if (argc == 2) {
        void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
        if (!lib) { fprintf(stderr, "%s\n", dlerror()); return 1; }
        auto init = reinterpret_cast<int(*)()>(dlsym(lib, "MLModInit"));
        assert(init && init() == 1 && callback);
        step("reference");
        assert(has(state, "Elev 30.000 m"));
        x += 10; ground += 1;
        step("target");
        assert(has(hint, "+10.00%") && has(state, "ON GRADE"));
        step("record point");
        assert(has(toast,"P1 recorded"));
        step("map");
        drawFrames();
        step("map");
        assert(!pointerFree);
        ImGui::DestroyContext();
        puts("Packaged dylib measured, recorded a point and rendered the interactive map.");
        return 0;
    }
#else
    (void)argc; (void)argv;
#endif
    assert(!start(nullptr, &table));
    host.game_id = "unknown";
    assert(!start(&host, &table));
    host.game_id = "8bc760ee0dcf";
    host.version = 3;
    assert(!start(&host, &table));
    host.version = 5;
    settings["origin easting"] = "NaN";
    assert(!start(&host, &table) && !callback);
    settings["origin easting"] = "0";
    assert(start(&host, &table) && callback);
    step("", 0);
    assert(cards == 0);
    step();
    assert(state == "E 64.000   N -70.000   Elev 30.000 m");
    step("", 1, 20);
    assert(cards == 1);
    step("show hud");
    step("reference");
    assert(!survey.measuring && cards == 1);
    step("show hud");
    assert(cards == 2);
    step("reference");
    assert(has(hint, "Grade --"));
    step("target");
    assert(has(state, "ON GRADE"));
    x += 3; z += 4; ground += 0.5;
    step();
    assert(has(state, "CUT 0.500 m") && has(hint, "Run 5.00 m   Rise +0.500 m   Grade +10.00%"));
    step("units");
    assert(has(state, "CUT 1.640 ft") && has(hint, "Run 16.40 ft") && has(hint, "+10.00%"));
    ground = 29.5;
    step("units");
    assert(has(state, "FILL 0.500 m") && has(hint, "-10.00%"));
    ground = 30.02;
    step();
    assert(has(state, "ON GRADE"));
    settings["target elevation m"] = "29.25";
    step("target");
    assert(has(state, "CUT 0.770 m"));
    for (const char* bad : {"", "nan", "inf", "3m", "1e300"}) {
        settings["target elevation m"] = bad;
        step("target");
        assert(has(toast, "unchanged") && has(state, "Target 29.250"));
    }
    settings["target elevation m"] = "here";
    flags = 0;
    step("reference");
    assert(has(state, "unavailable") && !has(state, "Target") && !has(hint, "Run"));
    flags = DTM_HEIGHT;
    ground = NAN;
    step("target");
    assert(has(toast, "No change") && survey.target == 29.25);
    ground = 0;
    haveSurface = false;
    step();
    assert(has(state, "unavailable"));
    haveSurface = true;
    step();
    assert(has(state, "Elev 0.000") && has(hint, "Run 5.00 m"));
    step("clear");
    assert(hint.empty() && !has(state, "Target"));
    step("reference");
    step("target");
    step("", 2);
    assert(hint.empty() && !has(state, "Target"));
    step("reference", 2);
    step("", 2, 5100);
    assert(hint.empty());
    step("reference");
    step("target");
    step("show hud");
    step("clear");
    assert(!survey.measuring && !survey.grading && state.empty());
    step("show hud");
    step("reference");
    step("show hud");
    havePosition = false;
    step();
    havePosition = true;
    step("show hud");
    assert(!survey.measuring && hint.empty());
    step("target");
    havePosition = false;
    step();
    assert(state.empty() && !survey.grading);
    havePosition = true;
    controlled = false;
    step();
    assert(state.empty());
    controlled = true;
    x = NAN;
    step();
    assert(state.empty());
    x = 64; z = 70;
    settings["origin easting"] = "100";
    settings["origin northing"] = "-20";
    settings["readout units"] = "standard";
    assert(start(&host, nullptr));
    step();
    assert(has(state, "E 538.058") && has(state, "N -295.276") && has(state, "unavailable"));
    assert(has(logs, "Fleet Surface missing"));
    const char* folder = std::getenv("SURVEY_TEST_DIR");
    assert(folder && *folder);
    macsurvey::geometryTests();
    macsurvey::canvasTests();
    macsurvey::storageTests(folder);
    macsurvey::contourTests();
    macsurvey::roadTests();
    macsurvey::exchangeTests(folder);
    designTests(folder);
    settings["readout units"] = "metric";
    assert(start(&host,&table));
    projectTests(folder);
    ImGui::DestroyContext();
    puts("M001-M012 simulated host, editing, grade, terrain, roads and Windows interchange passed.");
}
