// Apple Silicon plugin. The loader owns all access to the game and the HUD.
#include "dtm_fleet.h"
#include "../src/readout.h"
#include "../src/volumes.h"
#include "panel.h"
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

using macsurvey::Point;
macsurvey::Panel panel;
macsurvey::Field field;
bool frameReady, mouse;
Point current{};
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

bool height(uintptr_t site, double x, double z, double& result) {
    DTMSurface surface{};
    if (!fleet || !fleet->Surface || !fleet->Surface(site,x,z,&surface) ||
        !(surface.valid & DTM_HEIGHT) || !std::isfinite(surface.height_m) ||
        std::abs(surface.height_m) > 1e6) return false;
    result = surface.height_m;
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
    if (!visible || !height(site, out.x, out.z, out.ground)) return Quality::Position;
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
        double target = survey.target;
        const char* label = survey.grading ? "Target" : nullptr;
        const auto& project = field.project;
        if (!label && !field.detached) {
            if (project.closed && project.hasDesign && macsurvey::inside(project,p.x,p.z)) {
                target = macsurvey::designAt(project,p.x,p.z);
                label = "Pad";
            } else if (project.road) {
                const auto road = macsurvey::roadReading(project,p);
                if (road.within) { target = road.elevation; label = "Road"; }
            }
        }
        if (label) {
            const auto result = vol::Classify(p.ground, target, tolerance);
            char change[36] = "ON GRADE";
            if (result != vol::Grade::OnGrade)
                snprintf(change, sizeof change, "%s %.3f %s",
                         result == vol::Grade::Cut ? "CUT" : "FILL",
                         Length(std::abs(p.ground - target)), unit);
            // Put the target beside the current reading, leaving the hint for the run.
            const size_t used = strlen(state);
            snprintf(state + used, sizeof state - used, "\n%s %.3f %s   %s",
                     label,Length(target), unit, change);
        }
    }
    const auto g = field.guide(p);
    if (g.segment >= 0)
        snprintf(hint, sizeof hint, "To %s%d   %.2f %s   E %+.2f   N %+.2f",
                 field.stake == macsurvey::Stake::Line ? "leg " : "P", g.segment+1,
                 Length(g.distance), unit, Length(g.east), Length(g.north));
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
    else if (frameReady) key("map", "Map");
    else key("units", "Units");
    api->Card(&card);
}

void releaseMouse() {
    if (mouse) api->FreeMouse(id, 0);
    mouse = false;
}
void closeMap() {
    panel.open = false;
    field.pending = macsurvey::Request::None;
    releaseMouse();
}
void update(uintptr_t site, uint64_t now) {
    // ML_TICK may be absent during load or pause. Retain only a comparison
    // fingerprint, never a site or machine handle beyond the callback.
    const uint32_t tag = uint32_t(site) ^ uint32_t(site >> 32);
    if (!site || tag != lastSite || now - lastTick > 5000) {
        closeMap();
        field.leave();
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
    const bool map = api->KeyPressed(id, "map");
    const bool record = api->KeyPressed(id, "record point");
    if (toggle) {
        visible = !visible;
        if (!visible) closeMap();
    }
    if (map && site) {
        if (panel.open) closeMap();
        else if (!frameReady) notify("Survey map requires loader frame support.");
        else { visible = true; panel.open = true; }
    }
    if (clear) {
        survey = {};
        field.stake = macsurvey::Stake::Off;
        notify("Survey cleared");
    }
    // While hidden, still discard a live measurement if we lose the player.
    const bool keepWatch = !field.detached && (field.project.count || field.project.hasDesign || field.scanning || field.contours.done);
    if (!site || (!visible && !survey.measuring && !survey.grading && !keepWatch)) return;
    const bool action = toggle || clear || reference || target || units || map || record;
    if (!action && now - lastDraw < 100 && quality != Quality::None && !field.running && !field.scanning) return;
    lastDraw = now;

    Point point{};
    const Quality next = sample(site, point);
    if (next == Quality::None) {
        closeMap();
        survey = {};
        if (quality != Quality::None || keepWatch) field.leave();
    }
    if (field.running || field.scanning)
        field.sample([site](double x, double z, double& h) { return height(site,x,z,h); });
    if (!visible) {
        quality = next;
        return;
    }
    if (next != quality) {
        quality = next;
        api->Log(id, "position %s, terrain %s", next == Quality::None ? "off" : "on",
                 next == Quality::Terrain ? "on" : "off");
    }
    if (quality == Quality::None) return;
    current = point;
    if (record && !clear && !map) {
        if (!frameReady) notify("Cannot record without the map.");
        else if (quality != Quality::Terrain) notify("No ground. Point skipped.");
        else if (field.pending == macsurvey::Request::None) {
            field.record(point);
            notify(field.status);
        }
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
    if (!panel.open) draw(point);
}

#ifndef SURVEY_MAC_TEST
uint64_t milliseconds() { return clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1000000; }
#else
uint64_t testTime;
uint64_t milliseconds() { return testTime; }
#endif
void tick(uintptr_t site) { update(site, milliseconds()); }

// A rendered frame need not have its own simulation step. Draw from the
// last fresh numeric sample only. Never use a site handle from a prior tick.
void frame(uintptr_t site) {
    if (!panel.open) return;
    if ((site && (uint32_t(site) ^ uint32_t(site >> 32)) != lastSite) ||
        quality == Quality::None || milliseconds() - lastTick > 500) {
        closeMap();
        return;
    }
    MLImGui ui{};
    if (!api->ImGui(&ui) || !ui.context || !ui.alloc || !ui.free) {
        closeMap();
        notify("No ImGui frame. Map closed.");
        return;
    }
    ImGui::SetAllocatorFunctions(ui.alloc, ui.free, ui.user);
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ui.context));
    if (!mouse) { api->FreeMouse(id,1); mouse = true; }
    panel.draw(field,current,quality == Quality::Terrain,eastOrigin,northOrigin,survey.grading,survey.target);
    if (!panel.open) closeMap();
}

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
    panel.init();
    frameReady = api->ImGui && api->FreeMouse && api->Subscribe(id, ML_FRAME, (void*)frame);
    api->Log(id, "M012 on %s, Fleet Surface %s, map %s", build,
             fleet && fleet->Surface ? "available" : "missing", frameReady ? "available" : "missing");
    return true;
}
} // namespace

#ifndef SURVEY_MAC_TEST
ML_MAC_INIT {
    return start(MLBind(), DTMFleetBind()) ? 1 : 0;
}
#endif
