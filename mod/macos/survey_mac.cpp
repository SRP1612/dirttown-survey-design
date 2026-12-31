// Apple Silicon plugin. The loader owns all access to the game and the HUD.
#include "dtm_fleet.h"
#include "../src/readout.h"
#include "../src/volumes.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <ctime>

namespace {
constexpr char id[] = "survey_mac";
constexpr char build[] = "8bc760ee0dcf";
constexpr double tolerance = 0.03; // metres, as in the Windows survey
const MLApi* api;
const DTMFleetV1* fleet;

struct Point { double x, z, ground; };
struct Survey {
    Point from{};
    double target = 0;
    bool measuring = false, grading = false;
};
Survey survey;
bool visible = true;
double eastOrigin, northOrigin;
enum class Quality { None, Position, Terrain };
Quality quality = Quality::None;
uint64_t lastTick, lastDraw;
uint32_t lastSite;

void notify(const char* message) {
    api->Toast(message);
    api->Log(id, "%s", message);
}

bool number(const char* key, double& result, const double* here = nullptr) {
    char text[64]{};
    const int n = api->Setting(id, key, text, sizeof text);
    if (n <= 0 || n >= int(sizeof text)) return false;
    if (here && !strcmp(text, "here")) {
        result = *here;
        return true;
    }
    char* end = nullptr;
    double value = std::strtod(text, &end);
    if (end == text || *end || !std::isfinite(value) || std::abs(value) > 1e7) return false;
    result = value;
    return true;
}

Quality sample(uintptr_t site, Point& out) {
    double pos[3]{};
    if (!site || !api->Controlled(site) || !api->PlayerPos(site, pos) ||
        !std::isfinite(pos[0]) || !std::isfinite(pos[2]) ||
        std::abs(pos[0]) > 1e6 || std::abs(pos[2]) > 1e6) return Quality::None;
    out.x = pos[0];
    out.z = pos[2];
    // Player Y measures the avatar or machine, never substitute it for terrain.
    DTMSurface surface{};
    if (!visible || !fleet || !fleet->Surface || !fleet->Surface(site, out.x, out.z, &surface) ||
        !(surface.valid & DTM_HEIGHT) || !std::isfinite(surface.height_m) ||
        std::abs(surface.height_m) > 1e6) return Quality::Position;
    out.ground = surface.height_m;
    return Quality::Terrain;
}

void draw(const Point& p) {
    using readout::Length;
    const char* unit = readout::Unit();
    char state[112], hint[96]{}, elevation[32] = "unavailable";
    if (quality == Quality::Terrain)
        snprintf(elevation, sizeof elevation, "%.3f", Length(p.ground));
    snprintf(state, sizeof state, "E %.3f   N %.3f   Elev %s %s",
             Length(p.x + eastOrigin), Length(northOrigin - p.z), elevation, unit);

    if (quality != Quality::Terrain) {
        snprintf(hint, sizeof hint, "No terrain reading. Measurements suspended.");
    } else {
        if (survey.measuring) {
            const double run = std::hypot(p.x - survey.from.x, p.z - survey.from.z);
            const double rise = p.ground - survey.from.ground;
            char grade[24] = "--";
            if (run >= 0.01) snprintf(grade, sizeof grade, "%+.2f%%", 100 * rise / run);
            snprintf(hint, sizeof hint, "Run %.2f %s   Rise %+.3f %s   Grade %s",
                     Length(run), unit, Length(rise), unit, grade);
        }
        if (survey.grading) {
            const auto result = vol::Classify(p.ground, survey.target, tolerance);
            char change[36] = "ON GRADE";
            if (result != vol::Grade::OnGrade)
                snprintf(change, sizeof change, "%s %.3f %s",
                         result == vol::Grade::Cut ? "CUT" : "FILL",
                         Length(std::abs(p.ground - survey.target)), unit);
            // Put the target beside the current reading, leaving the hint for the run.
            const size_t used = strlen(state);
            snprintf(state + used, sizeof state - used, "\nTarget %.3f %s   %s",
                     Length(survey.target), unit, change);
        }
    }
    MLCard card{};
    card.title = "S&D Survey";
    card.state = state;
    card.hint = hint;
    char chips[3][16]{};
    auto key = [&](const char* setting, const char* label) {
        char* chip = chips[card.keys];
        int n = api->KeyName(id, setting, chip, sizeof chips[0]);
        if (n > 0 && n < int(sizeof chips[0])) {
            card.key[card.keys] = chip;
            card.what[card.keys++] = label;
        }
    };
    key("reference", survey.measuring ? "Reset start" : "Start");
    key("target", "Target");
    if (survey.measuring || survey.grading) key("clear", "Clear");
    else key("units", "Units");
    api->Card(&card);
}

void update(uintptr_t site, uint64_t now) {
    // ML_TICK may be absent during load or pause. Retain only a comparison
    // fingerprint, never a site or machine handle beyond the callback.
    const uint32_t tag = uint32_t(site) ^ uint32_t(site >> 32);
    if (!site || tag != lastSite || now - lastTick > 5000) {
        survey = {};
        quality = Quality::None;
    }
    lastTick = now;
    lastSite = tag;

    // Poll every binding even when hidden. The loader tracks edges per setting.
    const bool toggle = api->KeyPressed(id, "show hud");
    const bool clear = api->KeyPressed(id, "clear");
    const bool reference = api->KeyPressed(id, "reference");
    const bool target = api->KeyPressed(id, "target");
    const bool units = api->KeyPressed(id, "units");
    if (toggle) visible = !visible;
    if (clear) {
        survey = {};
        notify("Survey cleared");
    }
    // While hidden, still discard a live measurement if we lose the player.
    if (!site || (!visible && !survey.measuring && !survey.grading)) return;
    const bool action = toggle || clear || reference || target || units;
    if (!action && now - lastDraw < 100 && quality != Quality::None) return;
    lastDraw = now;

    Point point{};
    const Quality next = sample(site, point);
    if (!visible) {
        if (next == Quality::None) survey = {};
        return;
    }
    if (next != quality) {
        quality = next;
        api->Log(id, "position %s, terrain %s", next == Quality::None ? "off" : "on",
                 next == Quality::Terrain ? "on" : "off");
    }
    if (quality == Quality::None) {
        survey = {};
        return;
    }
    if (units) readout::standard = !readout::standard;
    if (!clear && (reference || target)) {
        if (reference && target) notify("Assign separate reference and target keys");
        else if (quality != Quality::Terrain) notify("Ground unavailable. No change.");
        else if (reference) {
            survey.from = point;
            survey.measuring = true;
            notify("Reference set");
        } else if (number("target elevation m", survey.target, &point.ground)) {
            survey.grading = true;
            notify("Target set");
        } else notify("Use here or a number in metres. Target unchanged.");
    }
    if (action && quality == Quality::Terrain)
        api->Log(id, "X %.3f Z %.3f ground %.3f m", point.x, point.z, point.ground);
    draw(point);
}

#ifndef SURVEY_MAC_TEST
void tick(uintptr_t site) {
    update(site, clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1000000);
}
#else
uint64_t testTime;
void tick(uintptr_t site) { update(site, testTime); }
#endif

bool start(const MLApi* host, const DTMFleetV1* extension) {
    if (!host || host->version < 5 || !host->Log || !host->game_id ||
        strcmp(host->game_id, build) || !host->engine || !host->Subscribe ||
        !host->KeyPressed || !host->KeyName || !host->Controlled || !host->PlayerPos ||
        !host->Card || !host->Setting || !host->Toast) return false;
    api = host;
    fleet = extension;
    char units[24]{};
    api->Setting(id, "readout units", units, sizeof units);
    readout::standard = !strcmp(units, "standard");
    if (!number("origin easting", eastOrigin) || !number("origin northing", northOrigin)) {
        api->Log(id, "Invalid survey origin. Check both values in metres.");
        return false;
    }
    if (!api->Subscribe(id, ML_TICK, (void*)tick)) return false;
    api->Log(id, "M002 on %s, Fleet Surface %s", build, fleet && fleet->Surface ? "available" : "missing");
    return true;
}
} // namespace

#ifndef SURVEY_MAC_TEST
ML_MAC_INIT {
    return start(MLBind(), DTMFleetBind()) ? 1 : 0;
}
#endif
