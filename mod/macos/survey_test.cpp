// Offline host. On Mac also load the packaged dylib through its actual entry point.
#ifdef NDEBUG
#error The simulated host requires active assertions
#endif
#define NOMINMAX
#define SURVEY_MAC_TEST
#include "survey_mac.cpp"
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
        assert(!strcmp(mod, "survey_mac") && event == ML_TICK);
        callback = reinterpret_cast<void(*)(uintptr_t)>(fn);
        return 1;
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
        assert(site && sx == x && sz == z);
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
        puts("Packaged dylib initialized, sampled, measured and set target.");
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
    puts("M001 survey and M002 measurement host checks passed.");
}
