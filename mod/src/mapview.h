#include "profile.h"
#include "tool_access.h"
#include "settings_spec.h"
#include "keybind.h"
#include "commands.h"
#include "map_perf.h"
#include "ground_photo.h"
#include "map_window.h"
#include "design_names.h"
#include "independent.h"
#include "saved_roads.h"
#include <unordered_map>
#include <optional>
// mapview.h - the survey_design mod's MAP WINDOW: a plan view on the loader's paper with existing-ground contours,
// the design (pads, roads, its own contours and cut / fill tint), road alignments, the sticks and the player.
// Header only: ImGui + paper.h + stakeout.h + align.h + contours.h. It touches nothing of the game itself: ground
// heights come from the caller's function.
//
//     static mapview::MapState st;  static bool open = false;
//     // in ML_FRAME, after ml->ImGui(&g) and paper::Begin(g):
//     if (open) {
//         mapview::MapInput in;
//         in.design = &design;  in.aligns = &aligns;      // either may be null
//         in.selected = stakeIndex;                       // Design order, as stake::Design::At counts
//         in.have = ...; in.px = x; in.pz = z; in.heading = deg; in.headingOk = ...;
//         in.e0 = originE; in.n0 = originN; in.roadHalf = ...; in.site = (uint64_t)site;
//         in.ground = [site](float x, float z, float* y) { return DtGround(site, x, z, y); };   // false off the map
//         int hit = mapview::Draw(st, in, &open);         // hit >= 0: the stick clicked, else -1
//         if (hit >= 0) stakeIndex = size_t(hit);
//         for (const mapview::MapEvent& e : st.events) ...    // edit mode: apply Move / Add / Delete (below)
//     }
//     ml->FreeMouse(MOD, open ? 1 : 0);                   // after Draw: its red X clears `open`
//
// In the window: drag (any button) pans, the wheel zooms about the cursor, a click on a stick selects it (outside EDIT,
// a click on the empty map selects nothing), hovering
// shows E / N / ground / design there. ME centres and then follows the player until a drag or zoom; set
// st.follow = true to do that from outside (on opening, say). East is right, north is up (game +x, -z).
//
// EDIT (st.edit, the toolbar button, off by default): the map only REPORTS what the player did, in st.events (cleared
// and refilled by every Draw); the mod applies it, and the sticks move when in.design does. The int Draw returns is
// unchanged (a click also appears as a Select event). Stake indices are in the order of the design given to that Draw,
// so apply an event before the design is rebuilt.
//   Select  a click on a stick (edit mode or not). x, z, y: that stick and its mark. Outside edit mode, a plain
//           left-click on the empty map (no drag, no Ctrl / Shift / Alt, not on the legend or the bank diagram) while
//           a stick is selected: stake = size_t(-1), nothing selected. A plain right-click on empty ground
//           also clears selection in View and Edit once no tool or vehicle action consumes it.
//   Move    a stick dragged (left button, past 4 px) and released on the map. x, z: its new place; y: NaN (keep its
//           height), or the ring's height when snapped. Shift while dragging snaps to the nearest alignment ring of
//           another feature within st.snapDist (3 m). A right-click during the drag, or letting go outside the map,
//           cancels.
//   Add     a left-click on open ground with placement active. x, z: the spot; y: the ground there, NaN if unknown;
//           stake: the selected stick (for its feature / colour), size_t(-1) if none.
//   Delete  the DELETE button, or the Delete key while the map window is focused: stake = the selected stick (x, z,
//           y: where it is). A middle-click on a stick: stake = that stick.
//   Clear   the CLEAR <colour> button, pressed twice within 3 s: every stick of the selected stick's colour.
//           stake: the selected stick, area: its colour.
//   MoveAll the whole design (every stick, every colour) dragged as one: with the MOVE ALL button on, a left-drag
//           anywhere on the map; or Alt + left-drag on a stick. x, z: the offset (game metres, rigid in plan; heights
//           are kept). Clamped while dragging so every stick stays inside in.rect* when that is known. Esc or letting
//           go outside the map cancels the drag; a right-click cancels it and leaves MOVE ALL.
// Right-click cancels a tool, as in CAD: in NEW ROAD / NEW PAD it drops the drawing and leaves the tool; with MOVE ALL
// on it leaves MOVE ALL (back to EDIT). That right-click does nothing else (no stick menu, no stick added, no pin).
//   ClearAll the CLEAR ALL button, pressed twice within 3 s: every stick of every colour.
// Dragging the empty map (or with another button) still pans in edit mode.
//
// SELECTION (wave 1; INTERFACES.md section 1). A stick is named by StickRef (colour, game id), never by an index.
//   Click          selects one stick (and drops a multiple selection). On empty map (EDIT off): selects none.
//   Ctrl+click     adds the stick to the selection or takes it out (MapState::multi holds two or more sticks; the
//                  newest one is the Select event's stick). Ctrl+Shift+click marks the ramp's FROM / TO (it was
//                  Ctrl+click before multiple selection; the RAMP buttons and the right-click menu do it too).
//   Shift+drag     on empty map: drag left to add, right to replace (Ctrl always adds). Plain drag
//                  still pans, right / middle drag too. Esc or a right-click cancels the box; Esc with the map
//                  focused clears a multiple selection.
//   Right-click    on a stick (not with VEHICLE on and EDIT off, where it cancels the vehicle: Alt+right-click then):
//                  the stick menu (ramp from / to, level, raise, lower, delete, zoom to, select none). On empty map
//                  EDIT adds a stick, VEHICLE releases or hides the preview.
//   EDIT + drag    on a stick of a multiple selection moves all of them by the same offset.
// The selection panel (right side, below the stick card, only with something selected) edits a single stick's
// height, bend radius and bank, and runs batch raise / lower / level / nudge / delete (delete: click twice within 3 s)
// on several; the UNDO / REDO tooltips show what the next step is (Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z in the
// focused map do the same). Batch events carry their sticks in MapEvent::refs; one event = one undo step.
//
// RAMP: a marked range is drawn dashed until its heights are on the line, with "press <key> to ramp" and an APPLY RAMP
// button; applied (every stick between the ends within 1 cm of the line, read back from the game's sticks) it is
// solid with a check mark and its grade. The sticks a ramp would move are labelled with their change; when any would
// move more than 3 m the first key press / APPLY only shows the plan and the second applies that same plan.
//
// Cost: ground is read only inside Draw, at most st.groundPerFrame calls per frame while a grid fills, then
// st.refreshPerFrame per frame so that digging shows up, plus up to two calls for the readout (cursor, hovered
// stick). The design surface (stake::Elevation) is sampled the same way, st.designPerFrame a frame, and again
// when the design changes. Where the contour segments would overflow the draw list, the interval shown is coarser
// than the one asked for (the line under the map names the one in use).
#pragma once
#include "independent_fork.h"
#include "readout.h"
#include <algorithm>
#include <bit>
#include <cctype>
#include <chrono>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>
#include "imgui.h"
#include "paper.h"
#include "caption_controls.h"
#include "drawing_reason.h"
#include "bake_text.h"
#include "history_text.h"
#include "word_wrap.h"
#include "stakeout.h"
#include "align.h"
#include "measure.h"
#include "bank.h"
#include "road_section.h"
#include "bake.h"
#include "bake_sections.h"
#include "cutfill.h"
#include "contours.h"
#include "volumes.h"
#include "ramp.h"
#include "stretches.h"
#include "turn.h"
#include "vehicle_markers.h"
#include "vehicle_library.h"
#include "selection.h"
#include "slot_mask.h"
#include <array>
#include <map>
#include "road_tools.h"
#include "design_tools.h"
#include "validate.h"
#include "fleet_draw.h"

namespace mapview {


using selection::StickRef;                              // (area, id): a stick by identity, never by index

// a file in the import folder, as the IMPORT panel lists it
struct ImportItem {
    std::string file;                                    // the name in the import folder
    std::string about;                                   // "Flower Hill, 2026-12-13 08:16, 34 sticks: Green pad 8, ..."
    std::string fit;                                     // "same terrain" / "DIFFERENT TERRAIN" / "can't tell" / the read error
    int verdict = 0;                                     // 0 can't tell, 1 same terrain, 2 other terrain, -1 unreadable
    long long when = 0;                                  // the file's time (unix seconds; 0: not known)
    std::string date;                                    // the same, as the panel shows it: "Dec 13 08:34"
    double padMaxEdge = -1;
    // Display data only. Recompose when the language or units change.
    std::string site, exported;
    struct Part { int area, count; bool road, loop; };
    std::vector<Part> parts;
    size_t stakes = 0, previewCount = 0, previewOther = 0;
    int terrainDifference = 0; // 1 other, 2 uncertain
    double median = 0;
};

// the IMPORT panel lists the files of the last week unless ALL FILES is pressed
constexpr long long kRecentDays = 7;
// a file of the last `days` days (one dated ahead, by a clock that is off, or of no known time, counts too)
inline bool Recent(const ImportItem& it, long long now, long long days = kRecentDays) {
    return it.when <= 0 || now <= 0 || now - it.when <= days * 86400;
}

inline double NextTolerance(double value) { int cm = int(std::round(value * 100)); return (cm >= 50 ? 1 : std::max(1, cm + 1)) / 100.0; }
inline double PrevTolerance(double value) { int cm = int(std::round(value * 100)); return (cm <= 1 ? 50 : std::min(50, cm - 1)) / 100.0; }
inline bool MissingCoverage(const vol::Totals& t) { return t.missing > 0; }

struct VolumeCoverage {
    bool ready = false;
    size_t missingFootprint = 0, missingSlopeBand = 0, clippedSlopeBand = 0;
};

inline VolumeCoverage ReadVolumeCoverage(const vol::Job& job) {
    if (!job.Done()) return {};
    const auto& total = job.Result().total;
    return {true, total.missing, total.missingBand, total.clipped};
}

template<class Note>
void VolumeCoverageNotes(const VolumeCoverage& original, const VolumeCoverage& current,
                         double slopeReach, bool details, Note note) {
    using namespace l10n;
    auto show = [&](Message label, size_t orig, size_t now, std::initializer_list<std::string_view> args = {}) {
        if (!orig && !now) return;
        note(Compose(paper::fLabel, [&](Sentence& t) {
            const auto reason = t(label, args);
            if (!details) return t(QtyBrief, {reason});
            if (original.ready && current.ready)
                return t(QtyBothCounts, {reason, std::to_string(orig), std::to_string(now)});
            return t(original.ready ? QtyOriginalCount : QtyCurrentCount, {reason, std::to_string(original.ready ? orig : now)});
        }));
    };
    show(QtyFootprintGap, original.missingFootprint, current.missingFootprint);
    show(QtySlopeGap, original.missingSlopeBand, current.missingSlopeBand);
    if (original.clippedSlopeBand || current.clippedSlopeBand) {
        char reach[32];
        snprintf(reach, sizeof reach, "%.4g", readout::Length(slopeReach));
        show(QtyClipped, original.clippedSlopeBand, current.clippedSlopeBand, {reach, readout::Unit()});
    }
}

// Keep sync diagnostics and the shared survey code intact outside presentation.
inline l10n::Line QuantityStatusLine(std::string_view status) {
    using namespace l10n;
    if (status == QtyLocal.text[0]) return Format(QtyLocal, paper::fLabel);
    constexpr std::string_view prefix = "Original HOST ", suffix = " | Remaining LIVE";
    if (status.starts_with(prefix) && status.ends_with(suffix) && status.size() > prefix.size() + suffix.size())
        return Format(QtyHost, paper::fLabel, {status.substr(prefix.size(), status.size() - prefix.size() - suffix.size())});
    return {std::string(status), paper::fLabel};
}

inline std::string HistoryLabel(l10n::Sentence& tr, std::string_view step) {
    return l10n::history_text::Label(tr,step);
}

inline std::string BendText(l10n::Sentence& tr, std::string_view raw);

// The prefix is generated by the command, the reason by the tool. Only
// display the translation when both parts can be rendered in one language.
inline bool CompoundNotice(std::string_view raw, ImFont* face, l10n::Line& out) {
    using namespace l10n;
    if (raw.starts_with("Bake ") || raw.starts_with("Planting ")) {
        out = bake_text::Notice(raw,face);
        return true;
    }
    std::string_view args[2]{};
    for (auto msg : {HistoryRadiusError,HistoryBankError}) {
        if (!notice_fields::Fields(raw,{msg,"ps"},args)) continue;
        out = Compose(face,[&](Sentence& tr) {
            if (!tr.index) return std::string(raw);
            const std::string reason(args[1]);
            if (auto word = FindCaption(reason.c_str()); word && args[1] == word->text[0])
                return tr(msg,{args[0],tr(*word)});
            return tr(msg,{args[0],BendText(tr,args[1])});
        });
        return true;
    }
    for (auto msg : {HistoryRampError,HistoryBreakError,HistoryConnectError,HistorySplitError,
                     HistoryRoadError,HistoryCentreError,HistorySurfaceError,HistoryOriginal,
                     HistoryWorld,HistoryCopyError,HistoryJunction,HistoryLink}) {
        const bool colour = msg.text[0] == HistoryLink.text[0];
        if (!notice_fields::Fields(raw,{msg,colour ? "ss" : "s"},args)) continue;
        if (colour && std::find(std::begin(stake::kStickCol), std::end(stake::kStickCol), args[0]) == std::end(stake::kStickCol))
            continue;
        out = Compose(face,[&](Sentence& tr) {
            if (!tr.index) return std::string(raw);
            const std::string reason(args[colour ? 1 : 0]);
            if (auto word = FindCaption(reason.c_str()); word && reason == word->text[0])
                return colour ? tr(msg,{args[0],tr(*word)}) : tr(msg,{tr(*word)});
            std::string_view distance[1]{};
            if (notice_fields::Fields(reason,{WheelNoCentre,"u"},distance))
                return tr(msg,{tr(WheelNoCentre,{distance[0]})});
            if (colour) { tr.complete = false; return std::string(raw); }
            return tr(msg,{drawing_reason::Detail(tr,reason)});
        });
        return true;
    }
    return false;
}

inline bool SettingNotice(std::string_view raw, ImFont* face, l10n::Line& out);

// Native toasts and logs retain the original message. Resolve the HUD and map copies at draw time.
inline l10n::Line PlayerNotice(const char* text, ImFont* face) {
    using namespace l10n;
    if (language) {
        const std::string_view raw(text);
        if (raw.starts_with("The blade midpoint ") ||
            raw.starts_with("One end of the blade ") || raw.starts_with("S&D armed. ") ||
            raw.find(" also works \"") != raw.npos) {
            for (auto rule : {notice_fields::Rule{GradeOutside,"u"},
                              notice_fields::Rule{GradeTipOutside,"u"}, notice_fields::Rule{GradeInput,"s"},
                              notice_fields::Rule{KeyClash,"ss"}}) {
                std::string_view args[2]{};
                if (notice_fields::Fields(raw,rule,args)) return Format(rule.msg,face,{args[0],args[1]});
            }
        }
        if (raw.starts_with("Export") || raw.starts_with("Import") || raw.starts_with("Design imported:")) {
            static constexpr notice_fields::Rule files[] = {
                {FileCreateDir,"s"}, {FileWriteDir,"s"}, {FileDisk,"s"}, {FileSharedPoints,"ds"},
                {FileSharedStakes,"ds"}, {FileHalted,"dd"}, {FileImportedAll,"dd"}, {FileImportedSome,"dd"}, {FileLockedList,"s"},
                {FileStickConflict,"s"}, {FilePlantingNow,"d"}, {FilePlantProgress,"dd"}
            };
            for (auto rule : files) {
                std::string_view args[5]{};
                if (notice_fields::Fields(raw,rule,args)) return Format(rule.msg,face,{args[0],args[1]});
            }
        }
        if (raw.find(" again within 10 s to ") != std::string_view::npos)
            return result_text::ConfirmImport(raw,face);
        Line result{};
        if (SettingNotice(raw,face,result)) return result;
        if (history_text::Notice(raw,face,result)) return result;
        if (result_text::Translate(raw,face,result)) return result;
        if (!FindCaption(text) && CompoundNotice(raw,face,result)) return result;
        if (raw.starts_with("Import: ") && !FindCaption(text)) return result_text::Import(raw,face);
        if (raw.starts_with("Guest bake: ") && !FindCaption(text)) {
            std::string_view args[5]{};
            for (auto rule : {notice_fields::Rule{GuestBakeProgress,"dd"}, notice_fields::Rule{GuestBakeWaiting,"d"}})
                if (notice_fields::Fields(raw,rule,args)) return Format(rule.msg,face,{args[0],args[1]});
            if (notice_fields::Fields(raw,{GuestBakeStopped,"sdd"},args)) return Compose(face,[&](Sentence& tr) {
                return tr(GuestBakeStopped,{bake_text::Detail(tr,args[0]),args[1],args[2]});
            });
        }
        for (auto msg : {HistoryDone, HistoryAgain, BakePlantFailure}) {
            const std::string_view pattern(msg.text[0]);
            const auto prefix = pattern.substr(0,pattern.find('{'));
            if (raw.starts_with(prefix)) return Compose(face,[&](Sentence& tr) {
                const auto detail = raw.substr(prefix.size());
                return tr(msg,{msg.text[0] == BakePlantFailure.text[0] ?
                    bake_text::Detail(tr,detail) : HistoryLabel(tr,detail)});
            });
        }
        static constexpr Message messages[] = {
            QtyOff, QtyEmpty, QtyWaiting, QtyMeasuringGround, QtyDetailed, QtySummary, QtyNoDesign, QtyBusy, QtyTooLarge,
            FileIdentify, FileNoProject, FileReadFailed, FileExisting, FileCopyFailed, FileSeparate, FileLinkFailed,
            FileUnlinked, FileAutosave, FileRestored, FileSaving, FileNoSource, FileSwitched, FileWaitSave, FileNeedSite, FileCloseFirst
        };
        for (auto msg : messages) if (raw == msg.text[0]) return Format(msg, face);
        constexpr std::string_view write = "S&D write failed (", suffix = "). Current points may not reopen.";
        constexpr std::string_view edit = "S&D points - ";
        const bool failed = raw.starts_with(write) && raw.ends_with(suffix);
        if (failed || raw.starts_with(edit)) {
            const auto reason = failed ? raw.substr(write.size(), raw.size() - write.size() - suffix.size()) : raw.substr(edit.size());
            for (auto msg : {FileExists, FileUnreadable})
                if (reason == msg.text[0]) return Compose(face, [&](Sentence& t) {
                    return t(failed ? FileWriteFailed : FileEditFailed, {t(msg)});
                });
            const std::string key(reason);
            if (auto msg = FindCaption(key.c_str()); msg && reason == msg->text[0])
                return Compose(face,[&](Sentence& tr) {
                    return tr(failed ? FileWriteFailed : FileEditFailed,{tr(*msg)});
                });
            if (failed) return Format(FileWriteFailed, face, {reason});
        }
    }
    const auto caption = Caption(text, face);
    return {caption.text, caption.font};
}

inline constexpr const char* kCoopTracking =
    "Waiting for your player number. S&D tracking works once you have joined.";

enum class KeyMousePreset { Any, Three, Five, Right, Off };
struct RadialChoice { KeyMousePreset preset; const char* value; const char* label; };
inline constexpr RadialChoice kRadialChoices[] = {
    {KeyMousePreset::Right, "right mouse", "Right mouse##radialRight"},
    {KeyMousePreset::Three, "3 button", "3 button##radialThree"},
    {KeyMousePreset::Five, "5 button", "5 button##radialFive"},
    {KeyMousePreset::Off, "off", "Off##radialOff"},
};
// Caller passes the normalized radial mouse setting, as the runtime does.
inline KeyMousePreset KeyMouse(const std::string& value) {
    for (const auto& choice : kRadialChoices) if (value == choice.value) return choice.preset;
    return KeyMousePreset::Three; // legacy fallback
}

struct MapEvent;
struct PadFit { double length = 0; std::string error; };
using SyncChecks = std::vector<std::pair<std::string,std::string>>;
// Only label roads from an observed placement on this site. Native plants append
// consecutive IDs in placement order, even when the road links in another order.
struct CurvePlacement {
    int guide = -1, target = -1, placed = 0, skipped = 0;
    uint32_t guideId = 0, firstId = 0;
};
struct CurveRoles {
    int guideFor[8]{}; // source colour + 1, indexed by grading colour
    int targetFor[8]{}; // grading colour + 1, indexed by source colour
};
inline CurveRoles CurveRoads(const stake::Design& design, const std::array<CurvePlacement,8>& batches) {
    CurveRoles roles;
    for (const auto& b : batches) {
        if (b.placed < 2 || b.guide < 0 || b.guide >= 8 || b.target < 0 || b.target >= 8) continue;
        bool source = false;
        int matched = 0;
        for (const auto& f : design.f) {
            if (f.pad || f.unlinked) continue;
            if (f.area == b.guide)
                for (const auto& p : f.pts) if (p.id == b.guideId) source = true;
            if (f.area == b.target && f.pts.size() == size_t(b.placed))
                for (const auto& p : f.pts)
                    if (p.idx >= 0 && p.id == b.firstId + p.idx) ++matched;
        }
        if (source && matched == b.placed) {
            roles.guideFor[b.target] = b.guide + 1;
            roles.targetFor[b.guide] = b.target + 1;
        }
    }
    return roles;
}

struct MapInput {
    CurveRoles curveRoles;
    KeyMousePreset keyMouse = KeyMousePreset::Three;
    const std::vector<stretches::Stretch>* stretches = nullptr;
    const profile::Road* profileRoad = nullptr;
    size_t profileFeature = size_t(-1);
    int profileArea = -1;
    const bank::Surface* profileSurface = nullptr;       // that road as drawn, for its cross-section
    road_section::Height profileHeight;                  // set where a join shapes it: the fitted surface
    settings_spec::Values settings;
    const vol::Report* originalVolumes = nullptr;
    const vol::Report* currentVolumes = nullptr;
    double volumeDensity = vol::Params{}.density;
    bool volumesReady = false, volumesStale = false, volumesRunning = false;
    const stake::Design* design = nullptr;
    const std::vector<align::Alignment>* aligns = nullptr;
    size_t selected = size_t(-1);                        // the selected stick, in Design order
    slots::Mask worldHide;                              // colours (bit = area) hidden in the world overlay
    const char* owners[8] = {};                          // multiplayer: who may edit each group (null: anyone / not in a session)
    const char* names[8] = {};                           // the design manager's colour names (null / "": none), kept per save by the mod
    const std::vector<ImportItem>* imports = nullptr;    // the IMPORT panel's files, newest first
    const saved_roads::SavedRoadsInput* savedRoads = nullptr; // per-site Saved roads shelf + Recently cleared
    bool guestBake = false;
    bool guestBakeUnresolved = false, guestBakeRunning = false, guestEditing = false;
    int padDestination = -1;
    const std::vector<stake::Feature>* projectFeatures = nullptr; // opened solo project, while viewing Game stakes
    // First click checks the live stakes. Confirmation rechecks the plan before planting.
    std::function<bool(const std::vector<StickRef>&, std::string&)> previewPlant;
    bool canConvert = false;                              // live Game stakes can be copied to S&D, including in multiplayer
    int importArmed = -1;                                // the file PLANT was pressed for once (the next press plants it)
    long long now = 0;                                   // unix seconds, for the panel's last-7-days filter (0: show all)
    const char* folder = nullptr;                        // null: "<game folder>\mod_configs\survey_design" (datadir::Root)
    bool have = false;                                   // px, pz are good
    double px = 0, pz = 0;
    float heading = 0; bool headingOk = false;           // compass degrees: 0 = north = -z, 90 = east = +x
    const vehicle_markers::Snapshot* liveVehicles = nullptr; // this frame only, independent of the VEHICLE tool
    double e0 = 0, n0 = 0;                               // easting = x + e0, northing = -z + n0
    double roadHalf = 4;
    // banked curves (bank.h): one surface per entry of aligns (same order); null or none banked: nothing drawn
    const std::vector<bank::Surface>* banks = nullptr;
    double roadWidth = 6;                                // the width the banked edges are drawn at
    std::function<double(int, uint32_t, uint32_t, double)> segmentWidth;
    std::function<bank::Width(int, uint32_t, uint32_t, double)> segmentSides;   // left and right of travel from the first point
    std::function<double(const stake::Feature&)> roadDefaultWidth;
    // An S&D surface keeps its owner's default. Mine can differ from another player's.
    double SurfaceWidth(const bank::Surface& s) const { return independent ? s.designWidth : roadWidth; }
    std::function<bool(int, uint32_t, uint32_t)> ownWidth;   // this leg has its own width. The road's own: a == b, or 0, 0 for S&D
    // a road as drawn (index in design), for the cross-section in Properties. No surface: nothing to show
    struct RoadShape { const bank::Surface* surface = nullptr; road_section::Height height; };
    std::function<RoadShape(size_t feature)> roadShape;
    std::function<independent::Continuation(uint32_t,uint32_t,uint32_t,double,double)> continuation;
    float left = 580;                                    // where the map first opens (px at 100 % UI): past the slip and key card
    uint64_t site = 0;                                   // any value that changes with the site: drops the caches
    bool rect = false; double rx0 = 0, rz0 = 0, rx1 = 0, rz1 = 0;   // the map's rectangle (game x, z) when known: MOVE ALL stays inside
    std::function<bool(float x, float z, float* y)> ground;
    ground_photo::Source photo;                          // optional: the ground's materials, for Satellite
    // #55: what To road / Road centre would do to point (feature, point): ok and the target ("R01 Road  30.98 m
    // (+1.48)"), else why not. Null: the tools are not offered.
    struct RoadSnap {
        bool ok = false;
        std::string text;
        std::function<std::string(l10n::Sentence&)> describe;
        std::string Read(l10n::Sentence& tr) const {
            if (describe) return describe(tr);
            if (!text.empty()) tr.complete = false;
            return text;
        }
    };
    std::function<RoadSnap(size_t feature, size_t point, bool centre)> roadSnap;
    // optional: the exact design height of feature (index in design) at (x, z), e.g. the game's own surface
    std::function<bool(size_t feature, double x, double z, double* y)> exact;
    // optional: the original ground (before digging) where captured; the cut / fill tint can measure against it
    std::function<bool(float x, float z, float* y)> original;
    // optional: the PROPOSED surface the cut / fill tint, the proposed contours and the readout measure against (proj.h:
    // curved roads as dense centrelines, same feature order as design); null = design. surfaceSig: anything else it
    // depends on (banks) - a change redraws. exact (above) gives the heights on it, by feature index.
    const stake::Design* surface = nullptr;
    uint64_t surfaceSig = 0;
    // side slopes (run:rise, 0 = none) from the road shoulders / pad edges down or up to the ground, followed at most
    // slopeReach m: the tint and the proposed contours then show the whole earthwork out to its daylight line
    double cutSlope = 0, fillSlope = 0, slopeReach = 0;
    // the design vehicle (turn.h): the VEHICLE footprint, bends tighter than it can drive (always flagged with the
    // curves), the widening a bend needs; null: the first preset. grades: the GRADES bands on road and pad legs.
    const turn::Vehicle* vehicle = nullptr;
    const rig::Library* vehicles = nullptr;              // stock and loaded mod vehicles; null: the stock sizes
    std::string vehicleKey, vehicleNotice;               // rig::Key of `vehicle` ("" = its preset), and why a saved one is not used
    turn::Grades grades;
    // history: the label of the step Undo / Redo would take, null when there is none ("" = a step without a label)
    const char* undoLabel = nullptr;
    const char* redoLabel = nullptr;
    double editStep = 0.1;                               // metres: one press of the selection panel's raise / lower (the `edit step` setting)
    // the bend at road point (feature, point): its radius and bank as they are now (the selection panel edits them)
    struct Bend { bool bend = false; double R = 0, bank = 0; bool radiusSet = false, bankSet = false;
        int breaks = 0;
        double length[2]{}, manual = -1, vertical = -1, requestedR = 0, capR = 0;   // capR: the most its legs allow (0: unknown)
        bool smoothingOff = false;
    };
    std::function<bool(size_t feature, size_t point, Bend* out)> bend;
    std::optional<ramp::Gate> rampConfirmation;          // the exact large move already previewed
    slots::Mask projectLocks;
    bool Locked(int slot) const { return independent ? projectLocks.Has(slot) : slots::NativeFlag(locked, slot); }
    // A shared element can be tracked or baked without its owner granting point edits.
    static bool Shared(const stake::Feature& f) { return f.elementId >= stake::kCrewIds; }
    slots::Mask LockedSlots() const { return independent ? projectLocks : slots::Mask(locked); }
    unsigned locked = 0;                                 // colours (bit = area) whose sticks the map will not select or edit
    double minGap = gap::kDefault;                       // the game's minimum gap between sticks (NEW ROAD / NEW PAD keep it)
    const validate::Report* validation = nullptr;        // the CHECK panel's findings (validate.h), kept by the main thread; null: not checked yet
    // Secondary survey / site status moved off the HUD slip into the map's Survey section.
    struct SurveyInfo {
        bool valid = false;
        int followState = 0;                             // 0 off, 1 on, 2 no live, 3 no build, 4 no bends
        bool followHolding = false;
        const char* followMode = nullptr;
        double followWait=0;
        int followRoads = 0;
        std::string worldMode;                           // current detail name, "no camera yet" or "off"
        bool worldNoCam = false;
        bool egCapturing = false; float egProg = 0;
        bool egLoading = false;
        float egCover = -1, egW = 0, egD = 0;
        std::string egDate;
        bool bend = false; int bendState = 0;
        std::string bendA, bendB, bendNote, bendBank, bendBankNote, bendBankWarn;
        bool hasGameDiff = false; double gameHv = 0, modHv = 0;
        size_t features = 0, mostInFeature = 0;
        std::string designErr;
        int vol = 0; float volProg = 0; bool volStale = false;
        std::string volUnit = "m\xC2\xB3";
        double volScale = 1.0;                           // 1.0 for m3, 1.30795062 for yd3
        double origCut = 0, origFill = 0;
        double remCut = 0, remFill = 0, completePct = 0;
        bool volFeatOn = false; std::string volFeat; double fcut = 0, ffill = 0;
        VolumeCoverage originalCoverage, currentCoverage;
        double slopeReach = 0;
    };
    SurveyInfo survey;
    const char* recorderNotice = nullptr;                // bookmark and dump status, shown beside a notice
    const char* notice = nullptr;                        // active toast / status message shown on the map canvas
    // Num5 manual height entry (TypeKeys in survey_design.cpp): rendered inside map mode as well as on the survey slip
    bool typing = false;
    const char* typed = "";                              // characters typed so far (without cursor)
    const char* typingTarget = "";                       // target stick label, e.g. "Red 3" ("" if unknown)
    bool typingCursor = true;                            // blinking underscore state
    // optional live binding lookup (setting name -> current key string, e.g. "Ctrl+M" or "none"); null uses defaults
    std::function<std::string(const char* name)> keyName;
    keybind::Stroke bindingStroke;
    const controller::Bindings* controllers = nullptr;
    controller::Button buttonPress;
    bool buttonHeld = false;
    size_t deviceCount = 0;
    std::function<std::string(const controller::Button&)> deviceName;
    std::string trackingShortcut, trackingControl; // shared with the current vehicle
    std::function<std::string(const char*)> bindingValue; // INI text includes alternatives omitted by KeyName
    // Live global/tool states for the dedicated bottom toolbar (#36)
    bool worldOn = false;
    bool worldDepthOn = true;
    const char* worldDetailName = "focus";
    bool followCurvesOn = false;
    bool passPlanned = false;
    void (*drawPassControls)() = nullptr;
    bool hudOn = true;
    bool volumesOn = false;
    bool areaSurveyOn = false;
    bool isMultiplayer = false;
    bool ownersOpen = false;
    struct PointSharing {
        bool ready = false, active = false, edits = false, needsSave = false;
        bool firstSave = false; // the host's site has no save yet, unlike an unlinked draft
        bool again = false;     // this project was shared before a rejoin ended it
        bool drivers = false, empty = false;
        int connected = 0;
        struct Editor { int player; uint64_t connection; bool granted; };
        std::vector<Editor> editors; // live connections, including players keeping their own design private
        std::map<int,int> newSlots; // explicit Draw destinations for approved projects, display slot -> player
        std::vector<std::pair<int,bool>> projects; // remote player number and current point permission
    } sharing;
    int syncPlayer = -1;
    bool syncBusy = false, syncSurvey = false, syncExported = false;
    bool autoSync = false;
    std::string networkStatus;
    std::string syncStatus, syncQuantities;
    SyncChecks syncChecks;
    bool followingHost = false;
    ToolAccess Access() const { return {isMultiplayer, syncPlayer, followingHost}; }
    bool canSwitchSource = false, fromSticks = true;
    const char* projectWarning = nullptr;
    unsigned manualPaths = 0;                            // bitmask of road colours using roadpath.h manual topology
    bool independent = false;                            // S&D project points, no game stake spacing or capacity
    const independent::Project* project = nullptr;
    std::map<uint32_t,double> forkLength; // keyed by stable branch endpoint ID
    std::function<std::string(const MapEvent&)> previewFork;
    std::function<PadFit(uint32_t,uint32_t)> previewPad;
    std::function<const char*(int)> adoptBlock; // host only: why a shared element cannot be copied, nullptr when it can
    std::map<int,double> padLength;  // fitted distance from the pad edge, by road slot
};

// what the player did (MapState::events)
struct MapEvent {
    enum Kind { None, Select, Move, Add, Delete, Clear, Folder, Export, Import, World, ImportScan,
                MoveAll, ClearAll, Vehicle,           // MoveAll: x, z = the offset; ClearAll: every colour
                Undo, Redo, Setting, Rebind,                  // the UNDO / REDO buttons (as the keys); Setting: a change request, name + value
                MoveMany, Heights, Level, RoadGrade, SplitRoad, DeleteMany, Radius, Bank, RampApply,
                PlantMany, SetHeight,                            // PlantMany: a generated road or pad (below)
                LockColour,                                      // LockColour: area = the colour whose lock to toggle (kept per save)
                NameColour,                                      // NameColour: area = the colour, name = its new name ("" clears it; kept per save)
                ToGround, SetBank, SetGrade, AutoGrade, SetGradeRadius, ImportFolder,
                // #36: right-hand panel & dedicated bottom toolbar actions (equivalent keybind tools)
                MoveHere, SnapToCurve, SnapToEdge, PlaceCurveSticks, BakeBank, LoopRoad, LoopStickLater,
                SelectPrev, SelectNext, SelectNextColour, SelectNearest,
                ToggleFollowCurves, ToggleWorld, ToggleWorldDepth, CycleWorldDetail,
                AreaSurvey, ToggleVolumes, ToggleHud, GroupOwners,
                // Issue #30: same-colour road pathing (roadpath.h)
                PathBreak, PathConnect, PathAutoSnap, PathCap, PathDetachTie, PathMode, PathBranchSame, SegmentWidth, WholeRoadWidth,
                // JoinFork: refs = main, branch tip, optional approach. x = length (0 auto), z = slope fraction.
                // For value "segment", refs[0] and elementId bound the leg to split.
                // DetachFork: refs = either linked point.
                JoinFork, DetachFork,
                // Pad transitions use the road tip in refs[0], the pad elementId and x for length (0 auto).
                JoinPad, DetachPad, PadLength, SwitchSource, PlantProjectPad, PreviewGameBake, ConfirmGameBake,
                PreviewSelectedBake, ContinueRoad, RecolourElement,
                BindController,
                // Issue #45, Game stakes view. CopyStakesToProject: refs[i].area = a game colour to copy into
                // the S&D project, or area = -2 and refs = exactly the stakes to copy. PlantProjectElements: refs[i] = {game colour, S&D element ID}, at most 8.
                CopyStakesToProject, PlantProjectElements,
                // #57: area / elementId = an S&D pad: switch between its drawn outline and the convex hull
                PadOutline,
                // #55: the selected point to the proposed road under it (height only), or onto the nearest road centre
                SnapToRoad, SnapToCentre, DesignSync,
                // Swept path: read the loaded mods' vehicles again. area 1 = and pick the one you sit in. Changes no design.
                ScanVehicles,
                // One leg's two sides: refs = its points in the direction of travel, x = left and z = right metres as seen on the map.
                SegmentSides,
                // An S&D road's fall from the survey line to both edges: refs = one of its points, x = degrees or percent per slopePercent (0 = level).
                RoadCrown, LegCrossfall, RoadStage,
                // An S&D leg's width taper: refs = its points in the direction of travel, x = metres (0 = the usual ease).
                SegmentTaper,
                SaveRoad, FindSavedRoad, PreviewSavedRoad, RestoreSavedRoad, DeleteSavedRoad,
                // The host keeps an independent copy of one guest element. area / elementId = the shared element.
                PreviewAdoptElement, AdoptElement };
    // Vehicle: the design vehicle picked, name = its rig::Key. No name: area = 1 for the next in the list, -1 the previous
    // Folder / Export: the FILES / EXPORT buttons. ImportScan: the IMPORT panel opened (list the folder again);
    // Import: PLANT on the panel, stake = the file's index in MapInput::imports. World: a legend row clicked, area = the colour to
    // show or hide in the world overlay
    Kind kind = None;
    size_t stake = size_t(-1);                            // Design order, as stake::Design::At counts
    double x = 0, z = 0, y = std::numeric_limits<double>::quiet_NaN();   // game coordinates, height
    int area = -1;                                        // Add: the colour (0-7) to add to; -1 = the selected stick's
    bool road = false;                                    // Add to a colour with no sticks: a road (else a pad)
    // wave 1 kinds name their sticks in refs (never indices). MoveMany: x, z = the offset (game m); Heights: y = the
    // change in metres (+ raises); Level: y = the height (NaN: the first ref's); DeleteMany; Radius / Bank: one ref,
    // x = +1 / -1 (next / previous step), Radius x = 0 uses typed metres in value. RampApply: the ramp key's job (the marked range, else the road
    // of the selected stick); Setting: name, value (INTERFACES.md section 4)
    std::vector<StickRef> refs;
    std::vector<double> ys;                               // ToGround: refs[i]'s height (the current ground, read by the map); NaN: none
    std::string name, value;
    std::string takeKey; // Rebind: Clear other & save takes this shortcut, one of those in value, from other actions
    // PlantMany (wave 2, NEW ROAD / NEW PAD): plant every point of `pts` in order into colour `area` (a new feature of
    // kind `road`, or more of the colour's own road) as ONE undo step. name: its label ("New Green pad (4)"); value: a
    // description for the message ("insert" = one point put on an existing road's segment). Checked again by the main
    // thread (locks, 256 sticks, the gap) before anything is planted.
    std::vector<dtools::PlantPoint> pts;
    uint32_t elementId = 0; // Stable rename or pad target even if a slot is reused.
    std::string warning; // Predicted extra native coverage shown before confirmation.
    std::vector<std::array<int,3>> coverage; // Native triangulation, calculated once per preview.
    std::vector<bool> extraCoverage; // One flag per triangle, in coverage order.
    bool nativeBake = false, roadSection = false;
    bool guestBake = false;
    int guestColour = -1;
    // A project preview belongs to the session where it was reviewed.
    int projectPlayer = -1;
    uint64_t projectHost = 0, projectJoin = 0;
    unsigned projectLog = 0;
    std::vector<uint64_t> editConnections; // connection challenges from this menu, never reusable player slots
    double widthStep = 0; // signed metres for shared wheel/button steps, zero for typed widths
    bool leftLane = false;
    bool roadStagePreview = false;
    double endExtension = 0;
    bool insetEnds = false;
    bool longerEnds = false, canAdjustEnds = false, recheckStakes = false;
    std::vector<size_t> extendedRows; // point indices in the proposed game pad
    bool rough = false; // road stage edit or the reviewed bake stage
    bool autoDivide = false;
    struct Replaced { int colour; stake::Stick stake; };
    std::vector<Replaced> replaced; // the road's own earlier bake, removed on confirmation
    std::vector<bake_sections::Part> parts; // confirmed in this exact order, one pad per colour
    stake::FallMode fallMode = stake::FallMode::Automatic;
    bool slopePercent = false; // unit at entry, independent of later preference changes
    uint64_t penFinish = 0; // Matches the drawing awaiting this placement's result.
    uint64_t savedRoadId = 0; // Target saved_roads::SavedRoad::id (0 = create new on SaveRoad).
    bool savedRoadRecent = false; // True when acting on a Recently cleared entry.
    bool savedRoadCopy = false; // True when explicitly restoring a copy alongside a modified live road.
};

// View permits navigation, display and inspection. Require Edit for new design commands by default.
inline bool AllowedInView(MapEvent::Kind kind) {
    using E = MapEvent;
    switch (kind) {
    case E::Select: case E::SelectPrev: case E::SelectNext: case E::SelectNextColour: case E::SelectNearest:
    case E::Folder: case E::Export: case E::ImportScan: case E::ImportFolder:
    case E::World: case E::Vehicle: case E::ScanVehicles: case E::ToggleFollowCurves: case E::ToggleWorld:
    case E::ToggleWorldDepth: case E::CycleWorldDetail: case E::ToggleVolumes: case E::ToggleHud:
    case E::AreaSurvey: case E::GroupOwners: case E::Setting: case E::Rebind: case E::BindController:
    case E::SwitchSource: case E::DesignSync: case E::PreviewGameBake: case E::PreviewSelectedBake:
    case E::FindSavedRoad: case E::PreviewSavedRoad:
        return true;
    default: return false;
    }
}

// a stick held in edit mode; found again each frame by feature name, id and place, as the design may be rebuilt
struct StickDrag {
    bool shortcut = false, snapOnDrop = false;
    ImVec2 anchor{};
    bool on = false, moved = false, dead = false;        // held; past the threshold; cancelled, waiting for release
    std::string name; StickRef ref;                     // feature name also distinguishes imported lines
    double x = 0, z = 0;                                 // where it was
    double offX = 0, offZ = 0;                           // stick minus cursor at the press, so it does not jump
    bool many = false;                                   // part of a multiple selection: the whole selection moves by the same offset
};

// Shift+drag on the empty map: the box select
struct BoxDrag {
    bool shortcut = false;
    ImVec2 anchor{};
    bool on = false, moved = false, forceAdd = false;    // held; past the threshold; Ctrl held at the start
    bool dead = false;                                   // cancelled (Esc / right-click) with the left button still down: no pan
                                                         // until it is let go (R2 #20), as StickDrag::dead
    ImVec2 from{0, 0};                                   // where it began (screen)
    bool Adds(ImVec2 to) const { return forceAdd || to.x < from.x; }
};

// the whole design held (MOVE ALL, or Alt+drag on a stick): a rigid move in plan, heights kept
struct AllDrag {
    bool shortcut = false;
    ImVec2 anchor{};
    bool on = false, moved = false, dead = false;        // held; past the threshold; cancelled, waiting for release
    double x = 0, z = 0;                                 // the world point under the press
};

// NEW ROAD / NEW PAD (wave 2): the drawing tool's state. The map computes what the next click would do (snap candidates,
// the point with its locks, why not) every frame in PenUpdate; a finished feature leaves as MapEvent::PlantMany.
struct Pen {
    static constexpr int chooseAgain = -2;
    int kind = 0;                                        // 0 off, 1 NEW ROAD, 2 NEW PAD
    int colour = -1;                                     // -1: the next free colour; else the one picked (an empty one, or a road's to continue)
    bool freeform = false;                               // pad: a drawn boundary (else two opposite corners)
    int padMode = 0;                                     // pad heights: 0 level from the first corner, 1 sloped, 2 offset from the design
    double padGrade = 0, padDir = 0, padOffset = 0, padAngle = 0;   // % rising along compass degrees; metres above the design; the rectangle's rotation angle (0/360 = up)
    int gridIdx = 0;                                     // snap grid: 0 off, then 1 / 2 / 5 / 10 m
    bool snap = true;                                    // the SNAP button (Alt held turns snapping off meanwhile)
    bool returnToEdit = false;                           // #38: restore Edit mode when leaving the draw tool
    char lockInput[32]{};
    char padRotInput[32]{};
    dtools::Locks locks; int lockSel = -1;               // the lock the - / + buttons adjust: 0 length, 1 grade, 2 elevation, 3 bearing
    double offsetM = 6;                                  // OFFSET ROAD distance, m
    std::vector<dtools::PlantPoint> draft;               // the points placed so far
    bool atClick = false; double clickX = 0, clickZ = 0; // unsnapped cursor at the most recent accepted point
    dtools::SnapPick pick;
    std::string note; double noteUntil = 0;              // the last refusal / message, shown for a few seconds
    l10n::Message noteMessage{};                        // resolve localized notes at draw time, keep English for evidence
    // asked by the toolbar, done in the next PenUpdate
    bool reqFinish = false, reqBack = false, reqReverse = false, reqLevel = false; int reqOffset = 0;
    // computed each frame (read by the overlay and the tests)
    dtools::Target target; std::string colourWhy;
    bool cursor = false;                                 // the cursor is on the map
    std::vector<dtools::SnapCandidate> cands;            // ranked; the plain cursor point last
    int picked = -1;                                     // index of the one in use
    double padTarget = 0;
    bool havePadTarget = false;
    dtools::Placement place;                             // the next point with the locks applied
    bool ok = false; std::string why;                    // may it go in; if not, why
    std::vector<dtools::PlantPoint> preview;             // a pad's corners as they would be planted (heights set), when buildable
    dtools::Built built; bool haveBuilt = false;
    dtools::RoadPreview finishRoad, nextRoad;            // automatic Game stakes links now and after one more click
    // the preview as last seen on the map: the toolbar's Lock buttons read it, as the cursor is off the map (and
    // `place` empty) when one is clicked. Good while the drawing has as many points as when it was seen.
    dtools::Placement seen; bool haveSeen = false; size_t seenDraft = 0;
};

// samples at the multiples of `cell`, so grids of one cell size share their points
struct Grid {
    long long i0 = 0, j0 = 0; int w = 0, h = 0; double cell = 0;
    std::vector<float> y;                                // NaN: not read yet, or nothing there
    std::vector<uint8_t> done;
    size_t next = 0, left = 0;

    size_t Size() const { return size_t(w) * size_t(h); }
    double X(int i) const { return double(i0 + i) * cell; }
    double Z(int j) const { return double(j0 + j) * cell; }
    void Make(double x0, double z0, double x1, double z1, double c) {
        cell = c; i0 = (long long)std::floor(x0 / c); j0 = (long long)std::floor(z0 / c);
        w = int(std::clamp((long long)std::ceil(x1 / c) - i0 + 1, 2LL, 1024LL));
        h = int(std::clamp((long long)std::ceil(z1 / c) - j0 + 1, 2LL, 1024LL));
        y.assign(Size(), std::numeric_limits<float>::quiet_NaN()); done.assign(Size(), 0);
        next = 0; left = Size();
    }
    // the steepest grade (%) of the cell holding (x, z), from its four corners; false: outside, or a corner unread
    bool Slope(double x, double z, double* pct) const {
        if (!w || !(cell > 0) || int(y.size()) < w * h) return false;
        const double fi = x / cell - double(i0), fj = z / cell - double(j0);
        const int i = int(std::floor(fi)), j = int(std::floor(fj));
        if (i < 0 || j < 0 || i + 1 >= w || j + 1 >= h) return false;
        const float a = y[size_t(j) * w + i], b = y[size_t(j) * w + i + 1], c = y[size_t(j + 1) * w + i], d = y[size_t(j + 1) * w + i + 1];
        if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) || !std::isfinite(d)) return false;
        const double u = fi - i, v = fj - j;             // the bilinear patch's gradient at the point
        const double gx = ((b - a) * (1 - v) + (d - c) * v) / cell, gz = ((c - a) * (1 - u) + (d - b) * u) / cell;
        *pct = 100 * std::hypot(gx, gz);
        return true;
    }
    bool Covers(double x0, double z0, double x1, double z1) const {
        return w && x0 >= X(0) - 1e-6 && z0 >= Z(0) - 1e-6 && x1 <= X(w - 1) + 1e-6 && z1 <= Z(h - 1) + 1e-6;
    }
    // the samples both hold: the same cell, or one a power of 2 of the other (points at multiples of the larger
    // cell are in both), so zooming keeps what was read
    void CopyFrom(const Grid& o) {
        if (!o.w || !w || !(o.cell > 0)) return;
        const double r = cell / o.cell;
        long long up = 1, down = 1;                      // this index -> o's: * up, or / down (when divisible)
        if (r >= 1) { up = std::llround(r); if (std::fabs(r - double(up)) > 1e-9 || (up & (up - 1))) return; }
        else { down = std::llround(1 / r); if (std::fabs(1 / r - double(down)) > 1e-9 || (down & (down - 1))) return; }
        for (int j = 0; j < h; j++) {
            const long long gj = j0 + j; if (gj % down) continue;
            const long long oj = gj * up / down - o.j0; if (oj < 0 || oj >= o.h) continue;
            for (int i = 0; i < w; i++) {
                const long long gi = i0 + i; if (gi % down) continue;
                const long long oi = gi * up / down - o.i0; if (oi < 0 || oi >= o.w) continue;
                const size_t a = size_t(j) * w + i, b = size_t(oj) * o.w + size_t(oi);
                if (o.done[b] && !done[a]) { y[a] = o.y[b]; done[a] = 1; left--; }
            }
        }
    }
    // up to `budget` unread samples through fn(x, z)
    template <class F> void Fill(int budget, F&& fn) {
        while (left && budget > 0 && next < Size()) {
            if (!done[next]) { y[next] = fn(X(int(next % w)), Z(int(next / w))); done[next] = 1; left--; budget--; }
            next++;
        }
    }
    bool At(double x, double z, double* v) const {       // bilinear; false outside or beside a hole
        if (!w) return false;
        const double u = x / cell - double(i0), t = z / cell - double(j0);
        if (!(u >= 0 && t >= 0 && u <= w - 1 && t <= h - 1)) return false;
        const int i = std::min(int(u), w - 2), j = std::min(int(t), h - 2);
        const double fu = u - i, ft = t - j;
        const size_t a = size_t(j) * w + i;
        *v = (y[a] * (1 - fu) + y[a + 1] * fu) * (1 - ft) + (y[a + w] * (1 - fu) + y[a + w + 1] * fu) * ft;
        return std::isfinite(*v);
    }
    std::vector<contour::Seg> Trace(double interval) const { return contour::Trace(y.data(), w, h, X(0), Z(0), cell, interval); }
};

struct LayerTimer {
    double (*now)() = nullptr;
    double *ground = nullptr, *design = nullptr, *contours = nullptr, *tint = nullptr;
    double Start() const { return now ? now() : 0; }
    void End(double start, double* cost) const { if (now && cost) *cost += now() - start; }
};
// Keep only the ground lines. Labels, fades and the layers above them stay live.
// Each run fits one ImGui vertex offset, even with 16-bit indices on a large site.
struct GroundLines {
    struct Run { int vertices, indices; };
    std::vector<Run> runs;
    std::vector<ImDrawVert> vertices;
    std::vector<ImDrawIdx> indices;
    struct Key {
        double cx, cz, ppm;
        float mx, my, left, top, right, bottom, thinW, thickW, fringe, whiteX, whiteY;
        ImU32 thin, thick;
        ImDrawListFlags flags;
        bool operator==(const Key&) const = default;
    } key{};
    bool ready = false;
    void Save(const ImDrawList& dl, int cmd, int v, int i) {
        if (v == dl.VtxBuffer.Size) return;
        vertices.assign(dl.VtxBuffer.begin() + v, dl.VtxBuffer.end());
        indices.resize(dl.IdxBuffer.Size - i);
        runs.clear();
        int dst = 0;
        for (; cmd < dl.CmdBuffer.Size; ++cmd) {
            const auto& c = dl.CmdBuffer[cmd];
            const int end = int(c.IdxOffset + c.ElemCount);
            if (end <= i) continue;
            const int next = cmd + 1 < dl.CmdBuffer.Size ? int(dl.CmdBuffer[cmd+1].VtxOffset) : dl.VtxBuffer.Size;
            runs.push_back({next - v, end - i});
            const int base = v - int(c.VtxOffset);
            for (; i < end; ++i) indices[dst++] = ImDrawIdx(dl.IdxBuffer[i] - base);
            v = next;
        }
        ready = true;
    }
    void Replay(ImDrawList& dl) const {
        const auto* v = vertices.data();
        const auto* i = indices.data();
        for (auto run : runs) {
            dl.PrimReserve(run.indices, run.vertices);
            const unsigned base = dl._VtxCurrentIdx;
            std::memcpy(dl._VtxWritePtr, v, run.vertices * sizeof(*v));
            for (int j = 0; j < run.indices; ++j) dl._IdxWritePtr[j] = ImDrawIdx(base + i[j]);
            dl._VtxCurrentIdx += run.vertices;
            dl._VtxWritePtr += run.vertices;
            dl._IdxWritePtr += run.indices;
            v += run.vertices;
            i += run.indices;
        }
    }
};
// A measurement is local to the map. Never use the edit selection for its endpoints.
struct Ruler {
    enum Mode { Off, Points, Road } mode = Off;
    std::optional<stake::P> from, to;
    size_t road = size_t(-1);
    uint64_t designHash = 0;
    bool Active() const { return mode != Off; }
};
// Recheck on opening Quantities and once per second while it stays open.
// Panning, zooming and toggling display layers do not invalidate the measurement.
struct GroundCheckCache {
    vol::Report::GroundCheck result;
    std::chrono::steady_clock::time_point measured{};
    uint64_t site = 0;
    double tolerance = 0, next = 0;
    int lastFrame = -2;

    vol::Report::GroundCheck Read(const MapInput& in, double tol, int frame, double now) {
        const auto& report = *in.currentVolumes;
        if (frame > lastFrame + 1 || frame < lastFrame || now >= next ||
            site != in.site || measured != report.completed || tolerance != tol) {
            result = report.CheckGround(in.ground, tol);
            site = in.site;
            measured = report.completed;
            tolerance = tol;
            next = now + 1.0;
        }
        lastFrame = frame;
        return result;
    }
};
// Properties for one road point: what its controls change
enum class PropTab { Point, Segment, Road, Transitions };
struct PropGoal {
    enum Field { None, Width, Crossfall };
    StickRef point;
    PropTab tab = PropTab::Point;
    Field field = None;
    double until = 0;                                    // dropped after this time (ImGui::GetTime)
    std::vector<StickRef> leg;
    double fraction = 0.5;
};

// The satellite picture on the GPU. The game's ImGui renderer uploads any registered texture. It stays registered for the
// life of the ImGui context, since frames in flight may still be using it.
struct PhotoTexture {
    ImTextureData* tex = nullptr;
    ImGuiContext* owner = nullptr;

    // rows: the picture changed there. False: nothing to draw yet
    bool Sync(const ground_photo::Picture& p, bool rows) {
        if (!p.whole || !(ImGui::GetIO().BackendFlags & ImGuiBackendFlags_RendererHasTextures)) return false;
        if (owner != ImGui::GetCurrentContext()) { owner = ImGui::GetCurrentContext(); tex = nullptr; }
        if (!tex) { tex = IM_NEW(ImTextureData)(); ImGui::RegisterUserTexture(tex); }
        if (tex->Status == ImTextureStatus_Destroyed) {
            tex->WantDestroyNextFrame = false;
            tex->Create(ImTextureFormat_RGBA32, p.w, p.h);
            tex->UseColors = true;
            memcpy(tex->Pixels, p.rgba.data(), size_t(tex->GetSizeInBytes()));
            return true;
        }
        if (tex->Width != p.w || tex->Height != p.h) { tex->WantDestroyNextFrame = true; return false; }   // another site: made again once freed
        if (tex->WantDestroyNextFrame) return false;
        if (rows) {
            memcpy(tex->GetPixelsAt(0, p.dirty0), p.rgba.data() + size_t(p.dirty0) * p.w, size_t(p.dirty1 - p.dirty0) * tex->GetPitch());
            ImTextureDataQueueUpload(tex, 0, p.dirty0, p.w, p.dirty1 - p.dirty0);
        }
        return true;
    }
};

struct KeySpec;
// Every shortcut in the settings. Text is parsed again only after it changes.
struct AssignedKeys {
    struct Row { const KeySpec* spec; std::string raw; std::vector<keybind::Choice> keys; };
    std::vector<Row> rows;
};

struct MapState {
    Ruler ruler;
    LayerTimer timer;
    ImVec4 cardRect{}; // previous frame, like the colour legend
    // tuning
    int groundPerFrame = 600;                            // ground reads a frame while a grid fills (at least)
    double groundMs = 3;                                 // ... and more while the frame has spent less than this (0: no)
    int refreshPerFrame = 150;                           // and after, re-reading it in turn (digging)
    int designPerFrame = 4000;                           // maximum design surface samples a frame
    double designMs = 3;                                 // incremental sampling time budget per frame
    // view (kept while the window is shut)
    double cx = 0, cz = 0, ppm = 0;                      // world point at the middle, pixels per metre
    bool placed = false, follow = true;
    struct View { double x, z, scale; bool follow; };
    std::vector<View> previous, next;
    bool focus = false, panning = false;
    double lastZoom = -1;

    View CurrentView() const { return {cx, cz, ppm, follow}; }
    void RememberView() {
        if (!placed || ppm <= 0) return;
        if (previous.size() == 32) previous.erase(previous.begin());
        previous.push_back(CurrentView());
        next.clear();
        lastZoom = -1;
    }
    void StepView(bool forward) {
        auto& from = forward ? next : previous;
        if (from.empty()) return;
        (forward ? previous : next).push_back(CurrentView());
        const View v = from.back();
        from.pop_back();
        cx = v.x; cz = v.z; ppm = v.scale; follow = v.follow;
        lastZoom = -1;
    }
    bool contours = true, proposed = false, tint = false, curves = true, tintOrig = false;
    bool unfinished = false, refreshVolumes = false, refreshExplicit = false;   // explicit: the Refresh quantities button (starts volumes if off)
    GroundCheckCache groundCheck;
    bool reportOpen = false;
    bool reportSection = false;                           // Earthwork report scope, independent of selection and the slip
    double tolerance = 0.03;
    map_perf::Detail detail = map_perf::Detail::Normal;
    float terrainOpacity = 1, designOpacity = 1, annotationOpacity = 1;
    int settleFrames = 0;
    map_perf::Key cacheKey{}; bool cacheKeyValid = false;
    bool bankPanel = false;                              // the superelevation diagram of the selected road
    bool BankInProfile() const { return bankPanel && profileOpen; }   // plotted under Profile on its stations, not over the map
    float bankW = 0, bankH = 0;                          // custom size in screen pixels (0 = default; kept in map_window.txt)
    int bankResize = 0;                                  // active drag-resize edge mask: 1 = left, 2 = top, 3 = top-left corner
    float bankStartW = 0, bankStartH = 0;
    ImVec2 bankStartMouse{0, 0};
    bool bankFolded = false, bankMoving = false, bankFloating = false;
    ImVec2 bankOffset{}, bankStartOffset{};
    ImVec4 bankRect{};
    bool vehicle = false;                                // VEHICLE: the design vehicle's footprint and turn circle at the cursor
    // Swept path: the design vehicle and, for this session only, a trailer. A drawing.
    bool sweep = false, flipRoute = false, vehiclesOpen = false;
    std::string rigTrailer, rigNotice;                   // its library ID, and why a choice was dropped
    unsigned rigUse = 0;                                 // the last Library::useSeq taken
    bool vPinned = false; double vx = 0, vz = 0;         // ... pinned there (Shift+right-click; again lets it go)
    double vAngle = std::numeric_limits<double>::quiet_NaN();   // its heading (rad, game x toward z), turned by hand (Ctrl+wheel);
                                                         // NaN: along the nearest road (Ctrl+right-click goes back to that)
    double vShown = 0;                                   // the heading it was last drawn at
    double vFree = 0;                                    // last deliberate drag heading away from roads
    bool vSteering = false;
    ImVec2 vSteerFrom{};
    bool lines = true;                                   // LINES: the straight links between points
    bool grades = false;                                 // GRADES: each road / pad leg tinted works / at your own risk / too steep   // tintOrig: cut / fill vs the original ground
    bool satellite = false;                              // SATELLITE: the ground painted in its material colours (map_window.txt keeps it)
    int shade = 0;                                       // cut / fill style: 0 classic, 1 smooth (per-vertex), 2 bands
    int bandStep = 1;                                    // band / cut-fill contour step: 0 = 0.1, 1 = 0.25, 2 = 0.5 m
    bool cfContours = false;                             // cut / fill contour lines (with 0 / daylight line emphasised)
    int step = 1;                                        // contour interval: 0 auto, else 0.5 / 1 / 2 / 5 m (0.5 to start;
                                                         // coarser by itself when a wide view would draw too many)
    // editing
    int editPlayer = -2;                                 // invalidate gestures on a role change
    bool edit = false;                                   // the EDIT button
    int addColour = -1; bool addRoad = false;
    bool placeStick = false;                             // Place stick tool in EDIT mode: left-click on open ground adds a stick
    std::map<int,ImVec4> legend;
    ImVec4 legendBounds{};
    ImVec4 scaleRect{}, draftHintRect{}, draftReadoutRect{};
    static constexpr int legendPageSize = 8;
    int legendPage = 0;
    char elementSearch[80] = {};                               // the legend's rows on screen last frame (x0, y0, x1, y1)
    float legendBox = 0;                                 // the swatch column's right edge (a click left of it: show / hide)
    unsigned legendLocked = 0;                           // the legend rows drawn as locked last frame (bit = colour)
    bool legendFolded = false;                           // the legend folded to its header (map_window.txt keeps it)
    ImVec4 legendHead{};                                 // the legend's header row on screen last frame (a click folds / opens it)
    int legendTotal = 0;                                 // total stakes shown in the legend last frame (#31)
    float lastFootH = 0;                                 // measured footer height (bottom toolbar + status + wrapped hint) (#39/#36)
    float lastBottomBarH = 0;                            // measured bottom toolbar height (#36)
    std::vector<StickRef> heightRefs;
    int heightRevision = 0;
    char relativeInput[32]{};
    char selHeightInput[32]{};                           // right-hand panel exact height input (#36)
    // the design manager (Wave 7 D): the legend is the list of colours; right-click a row's name for its menu
    slots::Mask mapHide;                                // colours (bit = area) hidden on the map: drawing, picking and snapping only
    int colMenu = -1; ImVec2 colMenuAt{0, 0};            // the colour whose menu is open, and where it opened
    uint32_t renameId = 0;
    uint32_t menuElement = 0;
    bool openElementMenu = false, confirmElementDelete = false;
    uint32_t adoptElement = 0; // the shared element whose copy awaits confirmation in its menu
    std::vector<StickRef> overlap;
    ImVec2 overlapAt{};
    std::optional<MapEvent> continueRoad;
    bool colRename = false, colFocus = false;           // the menu's rename box is showing; give it the keyboard next frame
    char colName[64] = {};                               // the rename box's text
    // the window (Wave 6.3): where it is now, a place to put it next frame (the saved one, or the one before full
    // screen), full screen and the place to go back to. Kept by the mod in map_window.txt; Reset() leaves them alone.
    map_window::Rect win, winSet, winBack;
    bool full = false;
    // the status bar last frame (for the tests): the tool, what snaps ("" none), the grade at the cursor (NaN none)
    const char* statusMode = "VIEW"; std::string statusSnap; double statusGrade = 0;
    // Review the bake in the current view. Only explicit confirmation plants it.
    std::optional<MapEvent> gameBake;
    bool fitBake = false;
    bool bakeHelp = false;                               // Pads: the How baking works steps are open
    double bakeArmAt = 0;                                // Confirm bake waits this long after Switch to Edit
    std::vector<stake::P> bakeFault;
    bool bakeSpacingPairs = false;
    std::string bakeError;
    size_t bakeNameBytes = 0;
    void ClearBakeFault() { bakeFault.clear(); bakeSpacingPairs=false; bakeError.clear(); bakeNameBytes = 0; }
    void PreviewBake(MapEvent copy) {
        ClearBakeFault();
        fitBake = true;
        gameBake = std::move(copy);
    }
    // Issue #45 copies on the import panel (Game stakes view). convertPicks: {game colour, S&D element ID}.
    unsigned copyColours = 0xFF;
    double copyConfirmUntil = 0;
    bool copyPrefilled = false;                          // opened for one colour: closing the panel restores all colours
    std::vector<StickRef> copyReviewed;                  // the stakes behind Confirm copy: any change needs a new review
    std::vector<StickRef> copySelection;                 // the same for Bake > Copy selected stakes
    double copySelectionUntil = 0;
    uint64_t copySurface = 0;                            // moving a stake also invalidates a confirmation
    void CancelStakeCopy() { copyConfirmUntil = copySelectionUntil = 0; copyReviewed.clear(); copySelection.clear(); }
    // colour < 0: every colour, unless the player already left some out on the panel
    void OpenStakeCopy(int colour = -1) {
        if (colour >= 0) { copyColours = 1u << colour; copyPrefilled = true; }
        else if (copyPrefilled) { copyColours = 0xFF; copyPrefilled = false; }
        CancelStakeCopy();
        focus = importRecovery = false; importOpen = true;
        MapEvent e{MapEvent::ImportScan}; e.area = ImportSource(); events.push_back(e);
    }
    std::vector<StickRef> convertPicks;
    double convertConfirmUntil = 0;
    std::string convertPreview;
    void CancelPlantPreview() { convertConfirmUntil = 0; convertPreview.clear(); }
    bool importOpen = false;                             // the IMPORT panel
    saved_roads::SavedRoadsUiState savedRoads;           // per-site Saved roads panel & preview
    bool importAll = false;                              // ... lists every file, not only the last 7 days'
    bool importRecovery = false;
    int ImportSource() const { return importRecovery ? 2 : importFromShare ? 1 : 0; }
    bool importFromShare = false;                        // ... list exported files in share/ instead of import/
    ImVec4 recorderRect{};                                // recorder status banner under it
    ImVec4 noticeRect{};                                  // full-screen notice screen rect last frame
    bool noticeDrawn = false;                            // notice banner drawn last frame (tests)
    ImVec4 fileMenuRect{};                               // FILE popup screen rect last frame (tests)
    bool settingsOpen = false;
    bool profileOpen = false;
    bool profileDragging = false, profileMoved = false;
    StickRef profileDragRef; double profileDragY = 0, profileStartY = 0; float profileMouseY = 0, profileScaleY = 1;
    ImVec2 profileChartMin{}, profileChartMax{};
    ImVec2 profileBankMin{}, profileBankMax{};           // the bank plot under it (empty when not shown)
    // Profile's cross-section. Follows the selected point until a station is picked on the chart. View only.
    bool sectionOpen = false, sectionDragging = false, sectionShown = false, sectionReveal = false;   // shown: section is this frame's
    StickRef sectionFor;                                 // the point the picked station belongs with
    double sectionAt = std::numeric_limits<double>::quiet_NaN();   // chainage picked, NaN = at the point
    road_section::Section section;
    bool checkOpen = false;                              // the CHECK panel (design validation findings)
    bool surveyOpen = false;                             // the SURVEY status panel (secondary HUD details)
    bool helpOpen = false;                               // the HOW TO SHARE slip
    keybind::Editor keyEditor;
    AssignedKeys assignedKeys;
    bool controlsOpen = false;
    char controlSearch[96]{};
    bool resetControlScroll = false;
    std::string controlCategory;
    bool keysOpen = false;                               // the KEYBINDS & MAP CONTROLS slip
    ImVec4 typingRect{};                                 // Num5 SET HEIGHT banner screen rect last frame (0 if hidden)
    int clearArm = -1; double clearUntil = 0;           // CLEAR pressed once for this colour, until this time            // edit mode: the colour a right-click adds to (-1: the selected stick's)
    double snapDist = 3;                                 // metres: Shift-drag snaps to a ring this near
    std::vector<MapEvent> events;                        // what the player did in the last Draw
    StickDrag drag;
    bool moveAll = false;                                // the MOVE ALL button: a left-drag moves the whole design
    AllDrag all;
    bool clearAllArm = false; double clearAllUntil = 0;  // CLEAR ALL pressed once, until this time
    ramp::Mark ramp;                                     // RAMP FROM / TO (or Ctrl+Shift+click): the part of a road the ramp key grades
    std::vector<StickRef> multi;                         // the multiple selection (two or more sticks; fewer: the single selection rules)
    BoxDrag box;
    Pen pen;                                             // NEW ROAD / NEW PAD
    std::optional<Pen> pendingPen;
    uint64_t penSequence = 0, pendingPenId = 0;
    StickRef ctx; ImVec2 ctxAt{0, 0};                    // the right-click menu's stick, and where it opened
    StickRef connectFrom;                                // Issue #30: two-click manual stick-to-stick connect
    ImVec2 panelOffset{0, 0};                            // movable Properties panel offset from default right dock
    bool panelDrag = false; ImVec2 panelDragMouse{0, 0}, panelDragStart{0, 0};
    std::vector<StickRef> segment;
    dtools::PlantPoint segmentAt[2]{};                   // where its ends were when the menu opened
    double branchT = 0;
    dtools::PlantPoint branchPoint{}; // closest position on the displayed S&D road
    double roadGradePct = 0;
    int delArm = 0; double delUntil = 0;                 // DELETE of several sticks pressed once: this many, until this time
    bool panelOpen = true;                               // the selection panel (its header collapses it)
    PropTab propTab = PropTab::Point;                    // what one road point's Properties edits
    std::vector<StickRef> propLeg; double propLegAt = 0.5;   // the Segment tab's leg, and how far along it the section is cut
    PropGoal propGoal;                                   // the road menu's choice, waiting for its point to be selected
    PropGoal::Field propField = PropGoal::None;          // scroll to this field once
    PropGoal profileGoal; double profileX = 0, profileZ = 0; // View profile here, waiting for the road's profile
    bool roadPrecision = false;                          // New road: show the unused locks, Level, Reverse and offsets
    bool panelToolsOpen = false;                         // #36: expandable Position/Snap & Road Tools section in selection panel
    ImVec4 panelRect{};                                  // where it was drawn last frame
    int lastFrame = -1;                                  // ImGui frame of the last Draw: a gap drops the drag
    ImVec2 canvasMin, canvasMax;                         // where the map was last drawn (screen)
    // caches: the grid on screen and the one filling behind it
    uint64_t site = 0;
    Grid ground, groundNext, design, designNext;
    uint64_t designHash = 0, designNextHash = 0;
    vol::Surface surf; uint64_t surfHash = 0;            // the proposed surface the design grid is sampled from
    vol::Surface::Row designRow; uint64_t designRowSurf = 0;   // the fill's current row (kept across frames: its vectors keep their capacity, and a row cut off by the frame budget carries on); valid while designRowSurf == surfHash
    GroundLines groundLines;
    ground_photo::Picture photo;
    int photoRows = 64;                                  // rows read a frame for the first look (a 1056-row site: 17 frames), a quarter of it to follow digging
    PhotoTexture photoTexture;
    uint64_t groundGen = 0;                              // bumped when the ground grid changes (side slopes follow it)
    std::vector<contour::Seg> egSegs, fgSegs, cfSegs;    // existing, finished, and cut / fill contours
    double egWant = 0, fgWant = 0, egStep = 0, fgStep = 0;   // interval asked for, and used
    double cfWant = 0, cfStep = 0;
    bool egDirty = false, fgDirty = false, cfDirty = false, cfWasOrig = false, changed = false;
    size_t refreshAt = 0;
    int sincePartial = 0;

    void Reset() {                                       // another site: forget the ground and the view
        ruler = {};
        keyEditor = {};
        ground = groundNext = design = designNext = Grid();
        groundLines.ready = false;
        photo.Clear();
        egSegs.clear(); fgSegs.clear(); cfSegs.clear();
        designHash = designNextHash = 0; surfHash = 0; designRowSurf = 0; groundGen++; egWant = fgWant = egStep = fgStep = cfWant = cfStep = 0;
        egDirty = fgDirty = cfDirty = cfWasOrig = changed = false; refreshAt = 0; sincePartial = 0;
        reportOpen = reportSection = false;
        previous.clear(); next.clear(); lastZoom = -1; panning = focus = false;
        placed = false; follow = true; cardRect = {}; settleFrames = 0; cacheKeyValid = false;
        propTab = PropTab::Point; propLeg.clear(); propGoal = profileGoal = {}; propField = PropGoal::None;
        connectFrom = {}; segment.clear(); moveAll = placeStick = false; clearArm = -1;
        drag = StickDrag(); all = AllDrag(); clearAllArm = false; profileDragging = sectionDragging = sectionShown = sectionReveal = false; sectionFor = {}; bankResize = 0; bankMoving = panelDrag = false; events.clear();
        ramp::Clear(ramp); multi.clear(); box = BoxDrag(); ctx = StickRef(); delArm = 0; panelRect = {}; typingRect = {}; pen = Pen(); pendingPen.reset(); pendingPenId = 0;
        legend.clear(); legendBounds = {}; legendPage = 0; elementSearch[0] = 0;
        mapHide = 0; colMenu = -1; colRename = false;        // hidden colours belong to the old site's design
        menuElement=adoptElement=0; openElementMenu=confirmElementDelete=false; overlap.clear(); continueRoad.reset();
        copyColours = 0xFF; copyPrefilled = false; CancelStakeCopy(); convertPicks.clear(); CancelPlantPreview(); gameBake.reset(); fitBake=false; ClearBakeFault();
        savedRoads.Reset();
        legendTotal = 0; lastFootH = 0; lastBottomBarH = 0; relativeInput[0] = selHeightInput[0] = 0;
        vSteering = false; vFree = 0;
        vPinned = false; vAngle = std::numeric_limits<double>::quiet_NaN();   // a pinned vehicle belongs to the old map
    }
};

// ------------------------------------------------------------------ small things

inline double NiceCell(double v, double least) { double c = least; while (c < v && c < 64) c *= 2; return c; }
inline double NiceStep(double v) {                       // 1, 2, 5, 10, 20, 50 ...
    double b = 1;
    while (b * 10 <= v && b < 1e7) b *= 10;
    return v <= b ? b : v <= 2 * b ? 2 * b : v <= 5 * b ? 5 * b : 10 * b;
}
inline double AutoInterval(double span) { return span <= 120 ? 0.5 : span <= 300 ? 1 : span <= 700 ? 2 : 5; }
inline double Coarser(double v) {
    const double l[] = {0.1, 0.25, 0.5, 1, 2, 5, 10, 20, 50, 100};
    for (double x : l) if (x > v + 1e-9) return x;
    return v * 2;
}

// ------------------------------------------------------------------ cut / fill ramp & bands

enum ShadeMode { ShadeClassic = 0, ShadeSmooth = 1, ShadeBands = 2 };
inline constexpr double kBandSteps[3] = {0.1, 0.25, 0.5};
inline constexpr double kOnGrade = cutfill::kOnGrade;    // |dy| < 0.03 m counts as on grade
inline constexpr double kRampMax = 3.0;                  // metres where the diverging ramp saturates

// diverging cut/fill colour ramp: dy = ground - design (+ = cut red, - = fill blue, 0 = paper)
inline ImU32 RampColour(double dy, double maxDepth = kRampMax) {
    if (!std::isfinite(dy)) return IM_COL32(0, 0, 0, 0);
    if (!(maxDepth > 0)) maxDepth = kRampMax;
    struct Stop { double t; uint8_t r, g, b, a; };
    static const Stop cutStops[5] = {
        {0.00, 246, 236, 196,  16},
        {0.08, 238, 165, 134,  72},
        {0.25, 226, 108,  82, 115},
        {0.55, 204,  58,  42, 152},
        {1.00, 152,  24,  22, 192},
    };
    static const Stop fillStops[5] = {
        {0.00, 246, 236, 196,  16},
        {0.08, 138, 178, 228,  72},
        {0.25,  84, 136, 220, 115},
        {0.55,  46,  94, 206, 152},
        {1.00,  24,  52, 168, 192},
    };
    const double t = std::clamp(std::fabs(dy) / maxDepth, 0.0, 1.0);
    const Stop* s = dy >= 0 ? cutStops : fillStops;
    for (int i = 0; i < 4; i++) {
        if (t <= s[i + 1].t) {
            const double u = (t - s[i].t) / (s[i + 1].t - s[i].t);
            auto lerp = [&](uint8_t a, uint8_t b) { return int(std::lround(a + (b - a) * u)); };
            return IM_COL32(lerp(s[i].r, s[i + 1].r), lerp(s[i].g, s[i + 1].g), lerp(s[i].b, s[i + 1].b), lerp(s[i].a, s[i + 1].a));
        }
    }
    return IM_COL32(s[4].r, s[4].g, s[4].b, s[4].a);
}

// signed band index: 0 = on grade, +1/+2/... = cut bands of width `step`, -1/-2/... = fill bands
inline int BandIndex(double dy, double step) {
    if (!std::isfinite(dy) || !(step > 0)) return 0;
    const double dead = std::min(kOnGrade, step * 0.5);
    if (std::fabs(dy) < dead) return 0;
    const int k = int(std::floor(std::fabs(dy) / step)) + 1;
    return dy > 0 ? k : -k;
}

// midpoint depth of the band containing `dy` (0 when on grade)
inline double QuantizeBand(double dy, double step) {
    if (!std::isfinite(dy)) return std::numeric_limits<double>::quiet_NaN();
    if (!(step > 0)) return dy;
    const int b = BandIndex(dy, step);
    if (b == 0) return 0.0;
    return b > 0 ? (double(b) - 0.5) * step : (double(b) + 0.5) * step;
}

// the game's grade-grid colours (cutfill.h): green on grade, red shades cut, blue shades fill, grey = no ground
inline ImU32 CutFillCol(double dy, int a = 255) { const cutfill::Rgb c = cutfill::Colour(dy); return IM_COL32(c.r, c.g, c.b, a); }

inline ImU32 BandColour(double dy, double step, double maxDepth = kRampMax) {
    if (!std::isfinite(dy)) return IM_COL32(0, 0, 0, 0);
    return RampColour(QuantizeBand(dy, step), maxDepth);
}
// every second sample of g (cell * 2, on the same world lattice): half the segments for the same interval
inline Grid Halved(const Grid& g) {
    Grid o;
    if (g.w < 4 || g.h < 4) return o;
    const long long ei = (g.i0 & 1) ? 1 : 0, ej = (g.j0 & 1) ? 1 : 0;   // first even world index
    o.cell = g.cell * 2; o.i0 = (g.i0 + ei) / 2; o.j0 = (g.j0 + ej) / 2;
    o.w = int((g.w - ei + 1) / 2); o.h = int((g.h - ej + 1) / 2);
    o.y.resize(o.Size());
    for (int j = 0; j < o.h; j++)
        for (int i = 0; i < o.w; i++)
            o.y[size_t(j) * size_t(o.w) + size_t(i)] = g.y[size_t(ej + 2 * j) * size_t(g.w) + size_t(ei + 2 * i)];
    return o;
}
// contour a grid at `want`. Over `cap` segments (the draw list's room): first the same interval on a coarser
// sampling of the grid (so a finer grid arriving does not drop the interval the player sees), then coarser intervals.
inline double TraceCapped(const Grid& g, double want, size_t cap, std::vector<contour::Seg>& out, bool ground = false) {
    auto trace = [ground](const Grid& grid, double step) {
        return ground ? contour::GroundTrace(grid.y.data(), grid.w, grid.h, grid.X(0), grid.Z(0), grid.cell, step)
                      : grid.Trace(step);
    };
    out = trace(g, want);
    if (out.size() <= cap) return want;
    Grid h1 = Halved(g), h2;
    if (h1.w) { out = trace(h1, want); if (out.size() <= cap) return want; h2 = Halved(h1); }
    if (h2.w) { out = trace(h2, want); if (out.size() <= cap) return want; }
    const Grid& c = h2.w ? h2 : h1.w ? h1 : g;
    double iv = want;
    for (int n = 0; n < 8; n++) {
        iv = Coarser(iv);
        out = trace(c, iv);
        if (out.size() <= cap) return iv;
    }
    out.resize(cap);
    return iv;
}

inline ImU32 FeatureCol(const std::string& name, char* tag) {   // as FeatureCol in survey_design.cpp
    static const struct { const char* n; char t; ImU32 c; } k[] = {
        {"red", 'R', IM_COL32(230, 55, 45, 255)},     {"blue", 'B', IM_COL32(50, 120, 240, 255)},
        {"yellow", 'Y', IM_COL32(245, 205, 35, 255)}, {"green", 'G', IM_COL32(60, 190, 80, 255)},
        {"black", 'K', IM_COL32(40, 40, 40, 255)},    {"purple", 'P', IM_COL32(160, 80, 215, 255)},
        {"pink", 'p', IM_COL32(245, 120, 190, 255)},  {"cyan", 'C', IM_COL32(45, 205, 225, 255)}};
    std::string n = stake::Lower(name); size_t best = std::string::npos; int bi = -1;
    for (int i = 0; i < 8; i++) { size_t at = n.find(k[i].n); if (at < best) { best = at; bi = i; } }
    if (bi < 0) { *tag = name.empty() ? '?' : (char)toupper((unsigned char)name[0]); return IM_COL32(240, 240, 240, 255); }
    *tag = k[bi].t;
    return k[bi].c;
}

// Project swatches are visual slots only. Never parse a user name for a colour.
inline ImU32 ProjectColour(int slot) {
    static constexpr ImU32 colours[] = {
        IM_COL32(0,146,136,255), IM_COL32(225,113,23,255),
        IM_COL32(85,91,188,255), IM_COL32(167,55,99,255),
        IM_COL32(116,143,25,255), IM_COL32(155,87,36,255),
        IM_COL32(51,110,143,255), IM_COL32(123,83,151,255)
    };
    return colours[slot & 7];
}
inline ImU32 FeatureCol(const stake::Feature& f, char* tag) {
    if (!f.elementId) return FeatureCol(f.name, tag);
    *tag = f.pad ? 'P' : 'R';
    return ProjectColour(f.displayColour < 0 ? f.area : f.displayColour);
}
inline ImU32 ProjectColour(const stake::Design* design,int slot) {
    char tag;
    if (design) for (const auto& f : design->f)
        if (f.area==slot) return FeatureCol(f,&tag);
    return ProjectColour(slot);
}
inline uint64_t Hash(const stake::Design& d, double roadHalf) {     // FNV-1a over what the surface is made of
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](double v) { const unsigned char* p = (const unsigned char*)&v; for (size_t i = 0; i < sizeof v; i++) { h ^= p[i]; h *= 1099511628211ull; } };
    mix(roadHalf);
    for (auto& ft : d.f) {
        mix(ft.pad ? 2 : 1); mix(double(ft.pts.size()));
        for (auto& q : ft.pts) { mix(q.x); mix(q.z); mix(q.y); }
        mix(double(ft.tri.size())); mix(double(ft.cut.size()));   // pad max edge m: the same sticks, other triangles
        for (auto& t : ft.tri) for (int k : t) mix(double(k));
    }
    return h;
}
struct Box {
    double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    bool Ok() const { return x1 >= x0 && z1 >= z0; }
};
inline Box Bounds(const stake::Design* d, double roadHalf, double padM = 0) {
    Box b;
    if (!d) return b;
    for (auto& ft : d->f) {
        double m = ft.pad ? padM : roadHalf;
        if (!ft.pad) for (const auto& q : ft.pts) m = std::max(m,q.projectedHalf+std::fabs(q.projectedShift)+padM);
        for (auto& q : ft.pts) { b.x0 = std::min(b.x0, q.x - m); b.z0 = std::min(b.z0, q.z - m); b.x1 = std::max(b.x1, q.x + m); b.z1 = std::max(b.z1, q.z + m); }
    }
    return b;
}

// ------------------------------------------------------------------ editing

// the selected stick card's place line: its number, of how many, and (a road) whether it has a TO PREV / TO NEXT leg.
// A road's n runs along pts (stakeout.h RoadOrder), so "N of M" and the legs agree.
struct CardPlace { size_t num = 0, of = 0; bool prev = false, next = false; };
inline CardPlace CardPlaceOf(const stake::Feature& ft, size_t i) {
    CardPlace c;
    if (i >= ft.pts.size()) return c;
    c.num = ft.pts[i].n ? size_t(ft.pts[i].n) : i + 1; c.of = ft.pts.size();
    if (!ft.pad) { c.prev = i > 0 || ft.closed; c.next = i + 1 < stake::Ring(ft) || ft.closed; }   // a loop: round past its ends
    return c;
}

// A project's road follows its own point order. It never uses the game's
// automatic links or the saved manual chain for the same colour.
inline std::string RoadOrderText(l10n::Sentence& tr, const stake::Feature& ft, CardPlace place, bool independent, bool manual) {
    if (independent) return tr(l10n::PropOrder,{std::to_string(place.num),std::to_string(place.of)});
    if (ft.unlinked) return tr(l10n::PropLoose);
    if (manual) return tr(l10n::PropChain,{std::to_string(ft.chain+1),ft.closed ? tr(l10n::PropLoop) : ""});
    return tr(l10n::PropAuto,{std::to_string(place.num),std::to_string(place.of)});
}
inline std::string RoadOrder(const stake::Feature& ft, CardPlace place, bool independent, bool manual) {
    l10n::Sentence english{0};
    return RoadOrderText(english,ft,place,independent,manual);
}

// the held stick's index in the design now, -1 when it is gone (or something else moved it)
inline int FindStick(const stake::Design* d, const StickDrag& h) {
    if (!d) return -1;
    int idx = 0;
    for (auto& ft : d->f) {
        if (ft.area != h.ref.area || ft.name != h.name) { idx += int(ft.pts.size()); continue; }
        for (auto& q : ft.pts) {
            if (q.id == h.ref.id && std::fabs(q.x - h.x) < 0.01 && std::fabs(q.z - h.z) < 0.01) return idx;
            idx++;
        }
    }
    return -1;
}

// every stick of the design: its plan extent and how many sticks / colours (MOVE ALL, CLEAR ALL)
struct Extent { bool ok = false; double x0 = 0, z0 = 0, x1 = 0, z1 = 0; int sticks = 0, colours = 0; };
inline Extent SticksExtent(const stake::Design* d) {
    Extent e;
    if (!d) return e;
    std::set<int> col;
    for (auto& ft : d->f) for (auto& q : ft.pts) {
        if (!e.ok) { e.x0 = e.x1 = q.x; e.z0 = e.z1 = q.z; e.ok = true; }
        e.x0 = std::min(e.x0, q.x); e.x1 = std::max(e.x1, q.x); e.z0 = std::min(e.z0, q.z); e.z1 = std::max(e.z1, q.z);
        e.sticks++;
        if (ft.area >= 0) col.insert(ft.area);
    }
    e.colours = int(col.size());
    return e;
}
// a rigid offset (dx, dz) cut down so every stick of e stays inside the rectangle; true when it had to be. A design
// wider than the rectangle (or already outside it on both sides) cannot move along that axis: 0.
inline bool ClampOffset(const Extent& e, double rx0, double rz0, double rx1, double rz1, double* dx, double* dz) {
    if (!e.ok) return false;
    bool cut = false;
    auto one = [&](double lo, double hi, double* v) {    // lo, hi: the offsets allowed
        if (lo > hi) { if (*v != 0) cut = true; *v = 0; return; }
        const double c = std::clamp(*v, std::min(lo, 0.0), std::max(hi, 0.0));   // already outside: never pushed further, never pulled in
        if (c != *v) { cut = true; *v = c; }
    };
    one(rx0 - e.x0, rx1 - e.x1, dx);
    one(rz0 - e.z0, rz1 - e.z1, dz);
    return cut;
}

struct SnapTo {
    const align::Alignment* on = nullptr;
    const align::Ring* ring = nullptr;
    const stake::P* point = nullptr;
};
// Exact S&D points win ties with sampled rings. Never snap back onto the moving group.
inline const stake::P* NearestPoint(const stake::Design& d, int skipArea, const slots::Mask& hidden, double x, double z, double within) {
    const stake::P* best = nullptr;
    for (const auto& f : d.f) {
        if (f.area == skipArea || f.area < 0 || hidden.Has(f.area)) continue;
        for (const auto& q : f.pts) {
            const double dist = std::hypot(q.x - x, q.z - z);
            if (dist <= within) { best = &q; within = dist; }
        }
    }
    return best;
}
// the nearest ring within `within` metres, leaving out the held stick's own road (its rings move with it)
inline SnapTo NearestRing(const std::vector<align::Alignment>* aligns, size_t skipFeature, double x, double z, double within, const slots::Mask& hidden = {}) {
    SnapTo best;
    if (!aligns) return best;
    double bd = within;
    for (auto& al : *aligns) {
        if (al.feature == skipFeature || hidden.Has(al.area)) continue;
        for (auto& r : al.rings) {
            const double d = std::hypot(r.p.x - x, r.p.z - z);
            if (d <= bd) { bd = d; best.on = &al; best.ring = &r; }
        }
    }
    return best;
}

// ------------------------------------------------------------------ the caches

inline void UpdateGround(MapState& st, const MapInput& in, const Box& view, double cell) {
    if (!in.ground) return;
    auto read = [&](double x, double z) {
        float y = 0;
        return in.ground(float(x), float(z), &y) ? y : std::numeric_limits<float>::quiet_NaN();
    };
    const Grid& target = st.groundNext.w ? st.groundNext : st.ground;
    if (!target.w || target.cell != cell || !target.Covers(view.x0, view.z0, view.x1, view.z1)) {
        const double mx = (view.x1 - view.x0) * 0.15, mz = (view.z1 - view.z0) * 0.15;   // room to pan
        Grid g; g.Make(view.x0 - mx, view.z0 - mz, view.x1 + mx, view.z1 + mz, cell);
        g.CopyFrom(st.ground); g.CopyFrom(st.groundNext);
        // what is not read yet starts as the original ground (a quick lookup in the snapshot), so the contours are
        // whole at once and only change where the ground has been dug since; the live reads replace it
        if (in.original)
            for (size_t a = 0; a < g.Size(); a++) if (!g.done[a]) {
                float v = 0;
                if (in.original(float(g.X(int(a % g.w))), float(g.Z(int(a / g.w))), &v) && std::isfinite(v)) g.y[a] = v;
            }
        st.groundNext = std::move(g);
    }
    if (st.groundNext.w) {
        st.groundNext.Fill(map_perf::Budget(st.groundPerFrame, st.detail), read);
        if (st.groundMs > 0 && st.groundNext.left) {      // the frame has time to spare: keep reading, in chunks
            const auto t0 = std::chrono::steady_clock::now();
            while (st.groundNext.left && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() < st.groundMs)
                st.groundNext.Fill(128, read);
        }
        if (!st.groundNext.left) {
            st.ground = std::move(st.groundNext); st.groundNext = Grid();
            st.egDirty = true; st.cfDirty = true; st.changed = false; st.refreshAt = 0; st.sincePartial = 0; st.groundGen++;
        }
    } else {
        Grid& g = st.ground;
        for (int n = 0; n < st.refreshPerFrame && g.w; n++) {
            const size_t a = st.refreshAt++;
            const float v = read(g.X(int(a % g.w)), g.Z(int(a / g.w)));
            if (std::isfinite(v) != std::isfinite(g.y[a]) || std::fabs(v - g.y[a]) > 0.01f) { g.y[a] = v; st.changed = true; }
            if (st.refreshAt >= g.Size()) {
                st.refreshAt = 0;
                if (st.changed) { st.egDirty = true; st.cfDirty = true; st.changed = false; st.groundGen++; }
                break;
            }
        }
    }
}

inline bool Slopes(const MapInput& in) { return (in.cutSlope > 0 || in.fillSlope > 0) && in.slopeReach > 0; }
inline const stake::Design* Proposed(const MapInput& in) { return in.surface ? in.surface : in.design; }

// The grid and the readout use the same inputs during one Draw. Hash a
// distinct proposed surface only if one of them needs it.
struct FrameSurfaceHashes {
    const MapInput& in;
    const uint64_t design;
    std::optional<uint64_t> distinctSurface;

    explicit FrameSurfaceHashes(const MapInput& input)
        : in(input), design(in.design ? Hash(*in.design, in.roadHalf) : 0) {}

    uint64_t ProposedHash() {
        if (!in.surface || in.surface == in.design) return design;
        if (!distinctSurface) distinctSurface = Hash(*in.surface, in.roadHalf);
        return *distinctSurface;
    }
};

// the proposed surface (st.surf) up to date with the input; returns its hash (0: no design)
inline uint64_t SyncSurf(MapState& st, FrameSurfaceHashes& hashes) {
    const auto& in = hashes.in;
    const stake::Design* sd = Proposed(in);
    if (!sd) { st.surfHash = 0; return 0; }
    const bool slopes = Slopes(in);
    uint64_t sh = hashes.ProposedHash() ^ (in.surfaceSig * 0x9E3779B97F4A7C15ull);
    {
        auto mix = [&](double v) { const unsigned char* p = (const unsigned char*)&v; for (size_t i = 0; i < sizeof v; i++) { sh ^= p[i]; sh *= 1099511628211ull; } };
        mix(slopes ? in.cutSlope : 0); mix(slopes ? in.fillSlope : 0); mix(slopes ? in.slopeReach : 0); mix(in.exact ? 1 : 0);
    }
    if (!sh) sh = 1;
    if (st.surfHash != sh) {
        vol::Params pr; pr.roadHalf = in.roadHalf;
        if (slopes) { pr.cutSlope = in.cutSlope; pr.fillSlope = in.fillSlope; pr.maxReach = in.slopeReach; }
        st.surf.Set(*sd, pr);
        if (in.exact) { auto ex = in.exact; st.surf.SetExact([ex](int f, double x, double z, double* y) { return f >= 0 && ex(size_t(f), x, z, y); }); }
        else st.surf.SetExact(nullptr);
        st.surfHash = sh;
    }
    return sh;
}

inline void UpdateDesign(MapState& st, FrameSurfaceHashes& hashes, const Box& view, double span, bool fine = false) {
    const auto& in = hashes.in;
    const stake::Design* sd = Proposed(in);
    const bool slopes = Slopes(in);
    const double reach = slopes ? in.slopeReach : 0;
    Box need = Bounds(sd, in.roadHalf + reach, reach);
    const Box all = need;
    need.x0 = std::max(need.x0, view.x0); need.z0 = std::max(need.z0, view.z0);
    need.x1 = std::min(need.x1, view.x1); need.z1 = std::min(need.z1, view.z1);
    if (!all.Ok() || !need.Ok()) {                        // no design in sight
        st.design = st.designNext = Grid(); st.fgSegs.clear(); st.cfSegs.clear(); st.designHash = st.designNextHash = 0;
        return;
    }
    const uint64_t sh = SyncSurf(st, hashes);
    const uint64_t h = slopes ? sh ^ (st.groundGen * 0xC2B2AE3D27D4EB4Full + 1) : sh;   // slopes daylight on the ground: redo when it changes
    const double cell = fine ? NiceCell(span / 400 * map_perf::CellScale(st.detail), 0.125) : NiceCell(span / 200 * map_perf::CellScale(st.detail), 0.25);
    const bool filling = st.designNext.w != 0;
    const Grid& target = filling ? st.designNext : st.design;
    if (!target.w || target.cell != cell || (filling ? st.designNextHash : st.designHash) != h || !target.Covers(need.x0, need.z0, need.x1, need.z1)) {
        const double m = span * 0.15;
        Grid g;
        g.Make(std::max(all.x0, view.x0 - m) - cell, std::max(all.z0, view.z0 - m) - cell,
               std::min(all.x1, view.x1 + m) + cell, std::min(all.z1, view.z1 + m) + cell, cell);
        if (st.designHash == h) g.CopyFrom(st.design);
        if (st.designNext.w && st.designNextHash == h) g.CopyFrom(st.designNext);
        st.designNext = std::move(g); st.designNextHash = h;
    }
    if (st.designNext.w) {
        const vol::Ground ground = [&st](float x, float z, float* y) { double g; if (!st.ground.At(x, z, &g)) return false; *y = float(g); return true; };
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double, std::milli>(st.designMs);
        int budget = map_perf::Budget(st.designPerFrame, st.detail);
        vol::Surface::Row& row = st.designRow;
        do {
            st.designNext.Fill(1, [&](double x, double z) {
                vol::Hit hit;
                if (st.designRowSurf != st.surfHash || row.z != z) {   // a new row, or the surface changed (surfHash is never 0 here)
                    st.surf.PrepareRow(z, row);
                    st.designRowSurf = st.surfHash;
                }
                if (!st.surf.AtRow(x, row, ground, &hit)) return std::numeric_limits<float>::quiet_NaN();
                return float(hit.y);
            });
        } while (--budget > 0 && st.designNext.left && std::chrono::steady_clock::now() < deadline);
        if (!st.designNext.left) {
            st.design = std::move(st.designNext); st.designNext = Grid();
            st.designHash = st.designNextHash; st.fgDirty = true; st.cfDirty = true;
        }
    }
}

// ------------------------------------------------------------------ drawing

struct Proj {
    double cx, cz, ppm; ImVec2 mid;
    ImVec2 operator()(double x, double z) const { return ImVec2(mid.x + float((x - cx) * ppm), mid.y + float((z - cz) * ppm)); }
    double X(float sx) const { return cx + (sx - mid.x) / ppm; }
    double Z(float sy) const { return cz + (sy - mid.y) / ppm; }
};
// Clip before subdividing a dashed edge. A long line at high zoom can otherwise
// consume the entire draw list even when only a few pixels are visible.
inline bool ClipEdge(ImVec2& p, ImVec2& q, ImVec2 a, ImVec2 b) {
    float lo = 0, hi = 1;
    auto limit = [&](float start, float delta, float left, float right) {
        if (!delta) return start >= left && start <= right;
        float u = (left - start) / delta, v = (right - start) / delta;
        lo = std::max(lo, std::min(u, v)); hi = std::min(hi, std::max(u, v));
        return lo <= hi;
    };
    const float dx = q.x - p.x, dy = q.y - p.y;
    if (!limit(p.x, dx, a.x, b.x) || !limit(p.y, dy, a.y, b.y)) return false;
    q = ImVec2(p.x + hi * dx, p.y + hi * dy);
    p = ImVec2(p.x + lo * dx, p.y + lo * dy);
    return true;
}
inline bool Outside(const ImVec2& p, const ImVec2& q, const ImVec2& a, const ImVec2& b) {
    return (p.x < a.x && q.x < a.x) || (p.x > b.x && q.x > b.x) || (p.y < a.y && q.y < a.y) || (p.y > b.y && q.y > b.y);
}
inline bool Inside(const ImVec2& p, const ImVec2& a, const ImVec2& b) { return p.x >= a.x && p.x <= b.x && p.y >= a.y && p.y <= b.y; }

// The symbols only. Their names wait until every survey point and label has its place.
inline void DrawFleet(ImDrawList* dl, const MapInput& in, const Proj& P, ImVec2 a, ImVec2 b, float k, float opacity,
                      vehicle_markers::Visible& visible) {
    if (!in.liveVehicles || !(opacity > 0)) return;
    const ImVec2 here = P(in.px,in.pz);
    vehicle_markers::Gather(*in.liveVehicles,P,a,b,in.have ? &here : nullptr,k,visible);
    vehicle_markers::DrawSymbols(dl,visible,k,opacity);
}

inline void DrawSeated(ImDrawList* dl, const vehicle_markers::Snapshot& v, ImVec2 p, float k) {
    using namespace paper;
    constexpr auto white = IM_COL32(255,255,255,255);
    if (!v.directed) { vehicle_markers::DrawSymbol(dl,p,k,kRed); return; }   // still a vehicle, just no known heading
    auto at = [&](float side, float forward) {
        return ImVec2(p.x+k*(forward*v.fx-side*v.fz), p.y+k*(forward*v.fz+side*v.fx));
    };
    const ImVec2 hull[] = {at(-6,-10),at(-6,7),at(-4,10),at(4,10),at(6,7),at(6,-10)};
    dl->AddPolyline(hull,6,white,ImDrawFlags_Closed,Px(4));
    dl->AddPolyline(hull,6,kRed,ImDrawFlags_Closed,Px(2));
    for (float side : {-7.f,7.f}) for (float axle : {-6.f,5.f})
        dl->AddLine(at(side,axle-2),at(side,axle+2),kInk,Px(2.5f));
    dl->AddTriangleFilled(at(0,16),at(-4,11),at(4,11),kRed);
    dl->AddLine(at(-4,4),at(4,4),kRed,Px(2));
    dl->AddCircleFilled(p,2*k,kRed);
}

// Opacity (Layers > OPACITY): a layer is drawn in full, then the alpha of every vertex it added is scaled at once.
// Ground layers take terrainOpacity, the design's lines, sticks, surfaces and cut / fill designOpacity, and the
// annotations (labels, grid, alignment path and rings, findings) annotationOpacity. A label on a ground or design layer
// takes both: Tag fades by g_labelAlpha, and the layer's Fade fades it again. Tool feedback (the player, VEHICLE, a
// stick on its way, the pens, the crosshair) and the sheet's furniture (legend, scale, north arrow) stay solid.
inline float g_labelAlpha = 1;                           // annotationOpacity while the sheet's layers draw; 1 otherwise
inline void FadeSince(ImDrawList* dl, int first, float alpha) {
    if (!(alpha < 1)) return;
    alpha = std::max(alpha, 0.0f);
    for (int i = std::max(first, 0); i < dl->VtxBuffer.Size; ++i) {
        ImU32& c = dl->VtxBuffer[i].col;
        c = (c & ~IM_COL32_A_MASK) | (ImU32(float((c & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT) * alpha + 0.5f) << IM_COL32_A_SHIFT);
    }
}
struct Fade {                                            // a layer's scope: what it draws is faded by alpha at the end
    ImDrawList* dl; float alpha; int first; float label; bool own;
    // annotation: the layer is itself annotation, so its labels take alpha once, not twice
    Fade(ImDrawList* d, float a, bool annotation = false) : dl(d), alpha(a), first(d->VtxBuffer.Size), label(g_labelAlpha), own(annotation) { if (own) g_labelAlpha = 1; }
    ~Fade() { FadeSince(dl, first, alpha); if (own) g_labelAlpha = label; }
    Fade(const Fade&) = delete; Fade& operator=(const Fade&) = delete;
};

// text on a patch of paper; false (nothing drawn) when it would sit on a patch already taken
inline bool Tag(ImDrawList* dl, ImVec2 p, ImU32 col, const char* s, std::vector<ImVec4>& taken, bool always = false) {
    const ImVec2 ts = ImGui::CalcTextSize(s);
    p.x = std::floor(p.x); p.y = std::floor(p.y);
    const ImVec4 r(p.x - 2, p.y - 1, p.x + ts.x + 2, p.y + ts.y + 1);
    if (!always) for (auto& t : taken) if (r.x < t.z && r.z > t.x && r.y < t.w && r.w > t.y) return false;
    taken.push_back(r);
    const int first = dl->VtxBuffer.Size;
    dl->AddRectFilled(ImVec2(r.x, r.y), ImVec2(r.z, r.w), IM_COL32(246, 236, 196, 215), 2);
    dl->AddText(p, col, s);
    FadeSince(dl, first, g_labelAlpha);
    return true;
}
// Fixed places along a road for its ROUGH tag, about 40 m apart, the middle one first.
inline constexpr ImU32 kRoughMapInk = IM_COL32(150, 72, 8, 255), kRoughWorldInk = IM_COL32(255, 176, 92, 255);
inline std::vector<stake::P> RoughSpots(const std::vector<stake::P>& path) {
    double total = 0;
    for (size_t i = 1; i < path.size(); ++i) total += std::hypot(path[i].x - path[i-1].x, path[i].z - path[i-1].z);
    std::vector<stake::P> out;
    if (!(total > 0.1) || !std::isfinite(total)) return out;
    const int n = std::clamp(int(std::ceil(total / 40)), 1, 64);
    double before = 0;
    for (size_t i = 1; i < path.size() && int(out.size()) < n; ++i) {
        const auto& a = path[i-1]; const auto& b = path[i];
        const double run = std::hypot(b.x - a.x, b.z - a.z);
        while (int(out.size()) < n) {
            const double at = total * (out.size() + 0.5) / n - before;
            if (at > run || run <= 0) break;
            const double t = at / run;
            out.push_back({a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, a.y + (b.y - a.y) * t});
        }
        before += run;
    }
    const size_t mid = out.size() / 2;
    std::vector<stake::P> sorted;
    for (size_t d = 0; d <= out.size(); ++d) {
        if (d && d <= mid) sorted.push_back(out[mid - d]);
        if (mid + d < out.size()) sorted.push_back(out[mid + d]);
    }
    return sorted;
}
inline std::string PreviewNumber(double value, const char* fmt = "%.2f") {
    char text[64];
    snprintf(text, sizeof text, fmt, value);
    return text;
}
// Keep the original Selectable ID (including any hidden suffix) and hover bounds.
inline bool ReadingSelectable(const char* id, const l10n::Line& line, bool selected) {
    if (!l10n::language) return ImGui::Selectable(id,selected);
    ImGui::PushFont(line.font,0);
    const auto p = ImGui::GetCursorScreenPos();
    const auto colour = ImGui::GetColorU32(ImGuiCol_Text);
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0,0,0,0));
    const bool hit = ImGui::Selectable(id,selected);
    ImGui::PopStyleColor();
    if (ImGui::IsItemVisible()) ImGui::GetWindowDrawList()->AddText(p,colour,line.text.c_str());
    ImGui::PopFont();
    return hit;
}
inline void ReadingTag(ImDrawList* dl, ImVec2 p, ImU32 colour, const l10n::Line& line, std::vector<ImVec4>& taken) {
    paper::Font font(line.font,paper::kSmall);
    Tag(dl,p,colour,line.text.c_str(),taken,true);
}
inline std::string VehicleCaption(l10n::Sentence& tr, const turn::Vehicle& vehicle) {
    using namespace l10n;
    static constexpr Message names[] = {LayerHaul, LayerDump, LayerLoader, LayerExcavator, LayerPickup, LayerDozer};
    const int index = turn::Find(vehicle.name);
    return index >= 0 && tr.index && !strcmp(vehicle.name, turn::kPreset[index].name)
        ? tr(names[index]) : std::string(vehicle.name);
}
// The same vehicle in the list, for its own outline and hitch. Null for a stock preset, which can carry the player's sizes.
inline const rig::Vehicle* ScannedVehicle(const MapInput& in) {
    const auto* v = in.vehicles && rig::ModKey(in.vehicleKey) ? rig::FindKey(*in.vehicles, in.vehicleKey) : nullptr;
    return v && rig::Drives(*v) ? v : nullptr;
}

// The folded Properties card can cross all four positions beside the cursor.
// Also try sliding the block just past the edge of each piece of map furniture.
inline ImVec2 DraftLabelOrigin(ImVec2 tip, ImVec2 size, ImVec2 a, ImVec2 b, ImVec4 panel, float k,
                               ImVec4 instructions = {}, ImVec4 legend = {}, ImVec4 scale = {}, ImVec4 preview = {}) {
    const float pad = 5 * k;
    const float left = tip.x - 14 * k - size.x, right = tip.x + 14 * k;
    const float above = tip.y - 16 * k - size.y, below = tip.y + 16 * k;
    const float minX = a.x + pad, maxX = std::max(minX, b.x - pad - size.x);
    const float minY = a.y + pad, maxY = std::max(minY, b.y - pad - size.y);
    const ImVec4 cursor(tip.x - 8*k, tip.y - 8*k, tip.x + 8*k, tip.y + 8*k);
    const ImVec4 north(b.x - 43*k, a.y, b.x, a.y + 55*k);
    // On a tiny canvas protect the frontmost child and text first.
    const ImVec4 avoid[] = {panel, instructions, legend, cursor, scale, north, preview};
    float xs[2 + 2 * std::size(avoid)] = {right, left};
    float ys[2 + 2 * std::size(avoid)] = {below, above};
    int count = 2;
    for (const auto& r : avoid) {
        if (r.z <= r.x || r.w <= r.y) continue;
        xs[count] = r.z + pad;          ys[count++] = r.w + pad;
        xs[count] = r.x - pad - size.x; ys[count++] = r.y - pad - size.y;
    }
    ImVec2 best;
    int bestHits = -1;
    float bestDistance = 0;
    for (int j = 0; j < count; ++j) for (int i = 0; i < count; ++i) {
        const ImVec2 p(std::clamp(xs[i], minX, maxX), std::clamp(ys[j], minY, maxY));
        int hits = 0;
        for (const auto& r : avoid) {
            const bool overlaps = r.z > r.x && r.w > r.y &&
                p.x < r.z + pad && p.x > r.x - pad - size.x &&
                p.y < r.w + pad && p.y > r.y - pad - size.y;
            hits = hits * 2 + int(overlaps);
        }
        const float distance = std::min(std::fabs(p.x - left), std::fabs(p.x - right)) +
                               std::min(std::fabs(p.y - above), std::fabs(p.y - below));
        if (hits == 0 && distance == 0) return p;
        if (bestHits < 0 || hits < bestHits || (hits == bestHits && distance < bestDistance)) {
            best = p; bestHits = hits; bestDistance = distance;
        }
    }
    return best;
}

inline bool SampleGround(const MapState& st, const MapInput& in, bool orig, double x, double z, double* g) {
    if (orig) {
        float og = 0;
        if (!in.original(float(x), float(z), &og) || !std::isfinite(og)) return false;
        *g = og;
        return true;
    }
    return st.ground.At(x, z, g);
}

template<class Ground, class Emit>
inline void ForVisibleBankEdges(const bank::Surface& road, double width, const Proj& p,
                                const ImVec2& a, const ImVec2& b, double ppm, float scale, Ground sample, Emit emit) {
    const double lo = road.roadStart, hi = road.roadEnd;
    if (!(hi > lo)) return;
    const int n = std::clamp(int((hi - lo) * ppm / (4 * scale)), 2, 4000);
    struct End {
        bank::Edge edge;
        ImVec2 screen;
        double dy = NAN;
        bool sampled = false;
    };
    auto delta = [&](End& end) {
        if (!end.sampled) {
            double ground = NAN;
            if (sample(end.edge.x, end.edge.z, &ground)) end.dy = ground - end.edge.y;
            end.sampled = true;
        }
        return end.dy;
    };
    auto line = [&](End& prev, End& next, float bankFraction) {
        // Keep the original endpoint samples even when the segment crosses
        // the viewport with neither endpoint inside. Reuse a shared endpoint.
        const double from = delta(prev), to = delta(next);
        emit(prev.screen, next.screen, (from + to) * 0.5, bankFraction);
    };
    bank::StationCursor cursor(road);
    End pl{}, pr{};
    bool have = false;
    for (int i = 0; i <= n; ++i) {
        const double station = lo + (hi - lo) * i / n;
        bank::Edge l, r;
        double cross;
        if (!cursor.Edges(station, bank::WidthAt(road, station, width) * 0.5, &l, &r, &cross)) {
            have = false;
            continue;
        }
        End left{l, p(l.x, l.z)}, right{r, p(r.x, r.z)};
        if (have) {
            const bool seesLeft = !Outside(pl.screen, left.screen, a, b);
            const bool seesRight = !Outside(pr.screen, right.screen, a, b);
            if (seesLeft || seesRight) {
                double full = 0;
                bank::Cross(road, station, &full);
                const float fraction = float(full > 0 ? std::min(1.0, std::fabs(cross) / full) : 0);
                if (seesLeft) line(pl, left, fraction);
                if (seesRight) line(pr, right, fraction);
            }
        }
        pl = left; pr = right; have = true;
    }
}

inline void DrawTintSmooth(ImDrawList* dl, const MapState& st, const MapInput& in, bool orig, const Proj& P, const ImVec2& a, const ImVec2& b, int quadCap) {
    const Grid& d = st.design;
    if (d.w < 2 || d.h < 2) return;
    const int i0 = int(std::clamp((long long)std::floor(P.X(a.x) / d.cell) - d.i0 - 1, 0LL, (long long)d.w - 1));
    const int i1 = int(std::clamp((long long)std::ceil(P.X(b.x) / d.cell) - d.i0 + 1, 0LL, (long long)d.w - 1));
    const int j0 = int(std::clamp((long long)std::floor(P.Z(a.y) / d.cell) - d.j0 - 1, 0LL, (long long)d.h - 1));
    const int j1 = int(std::clamp((long long)std::ceil(P.Z(b.y) / d.cell) - d.j0 + 1, 0LL, (long long)d.h - 1));
    if (i1 <= i0 || j1 <= j0) return;

    int stride = 1;
    while ((long long)((i1 - i0) / stride) * (long long)((j1 - j0) / stride) > quadCap) stride *= 2;
    const int cols = (i1 - i0) / stride + 1;
    const size_t nCols = size_t(cols);
    std::vector<float> prevDy(nCols, std::numeric_limits<float>::quiet_NaN()), currDy(nCols);
    std::vector<ImVec2> prevPt(nCols), currPt(nCols);
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();

    auto sampleRow = [&](int j, std::vector<float>& dyRow, std::vector<ImVec2>& ptRow) {
        const double z = d.Z(j);
        const float sy = P(0, z).y;
        const size_t rowBase = size_t(j) * size_t(d.w);
        for (int c = 0; c < cols; c++) {
            const int i = std::min(i0 + c * stride, i1);
            const double x = d.X(i);
            ptRow[c] = ImVec2(P(x, 0).x, sy);
            const float want = d.y[rowBase + size_t(i)];
            double g = 0;
            if (std::isfinite(want) && SampleGround(st, in, orig, x, z, &g)) dyRow[c] = float(g - want);
            else dyRow[c] = std::numeric_limits<float>::quiet_NaN();
        }
    };

    int quads = 0;
    sampleRow(j0, prevDy, prevPt);
    for (int j = j0 + stride; j <= j1 && quads < quadCap; j += stride) {
        sampleRow(j, currDy, currPt);
        for (int c = 0; c + 1 < cols && quads < quadCap; c++) {
            const float v0 = prevDy[c], v1 = prevDy[c + 1], v2 = currDy[c + 1], v3 = currDy[c];
            const int mask = (std::isfinite(v0) ? 1 : 0) | (std::isfinite(v1) ? 2 : 0) |
                             (std::isfinite(v2) ? 4 : 0) | (std::isfinite(v3) ? 8 : 0);
            if (mask == 15) {
                const ImVec2 p0 = prevPt[c], p1 = prevPt[c + 1], p2 = currPt[c + 1], p3 = currPt[c];
                const ImVec2 pc((p0.x + p2.x) * 0.5f, (p0.y + p2.y) * 0.5f);
                const float vc = 0.25f * (v0 + v1 + v2 + v3);
                dl->PrimReserve(12, 5);
                const ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
                dl->PrimWriteVtx(p0, uv, RampColour(v0));
                dl->PrimWriteVtx(p1, uv, RampColour(v1));
                dl->PrimWriteVtx(p2, uv, RampColour(v2));
                dl->PrimWriteVtx(p3, uv, RampColour(v3));
                dl->PrimWriteVtx(pc, uv, RampColour(vc));
                dl->PrimWriteIdx(base + 0); dl->PrimWriteIdx(base + 1); dl->PrimWriteIdx(base + 4);
                dl->PrimWriteIdx(base + 1); dl->PrimWriteIdx(base + 2); dl->PrimWriteIdx(base + 4);
                dl->PrimWriteIdx(base + 2); dl->PrimWriteIdx(base + 3); dl->PrimWriteIdx(base + 4);
                dl->PrimWriteIdx(base + 3); dl->PrimWriteIdx(base + 0); dl->PrimWriteIdx(base + 4);
                quads++;
            } else if (mask == 7 || mask == 11 || mask == 13 || mask == 14) {
                const ImVec2 pts[4] = {prevPt[c], prevPt[c + 1], currPt[c + 1], currPt[c]};
                const float vs[4] = {v0, v1, v2, v3};
                dl->PrimReserve(3, 3);
                const ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
                int k = 0;
                for (int q = 0; q < 4; q++) if ((mask >> q) & 1) {
                    dl->PrimWriteVtx(pts[q], uv, RampColour(vs[q]));
                    dl->PrimWriteIdx((ImDrawIdx)(base + k++));
                }
                quads++;
            }
        }
        std::swap(prevDy, currDy);
        std::swap(prevPt, currPt);
    }
}

inline void DrawTintBands(ImDrawList* dl, const MapState& st, const MapInput& in, bool orig, const Proj& P, const ImVec2& a, const ImVec2& b, int cap) {
    const Grid& d = st.design;
    const double step = kBandSteps[std::clamp(st.bandStep, 0, 2)];
    const int maxBand = int(std::ceil(kRampMax / step)) + 1;
    const int kNone = std::numeric_limits<int>::min();
    int rects = 0;
    const double half = d.cell * 0.5;
    for (int j = 0; j < d.h && rects < cap; j++) {
        const float y0 = std::floor(P(0, d.Z(j) - half).y), y1 = std::floor(P(0, d.Z(j) + half).y);
        if (y1 < a.y || y0 > b.y) continue;
        int run = kNone, from = 0;
        for (int i = 0; i <= d.w; i++) {
            int band = kNone;
            if (i < d.w) {
                const float want = d.y[size_t(j) * d.w + i];
                double g = 0;
                if (std::isfinite(want) && SampleGround(st, in, orig, d.X(i), d.Z(j), &g)) {
                    const int bidx = BandIndex(g - want, step);
                    if (bidx != 0) band = std::clamp(bidx, -maxBand, maxBand);
                }
            }
            if (band == run) continue;
            if (run != kNone) {
                const float x0 = std::floor(P(d.X(from) - half, 0).x), x1 = std::floor(P(d.X(i) - half, 0).x);
                if (x1 >= a.x && x0 <= b.x) {
                    const double q = run > 0 ? (double(run) - 0.5) * step : (double(run) + 0.5) * step;
                    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), RampColour(q));
                    rects++;
                }
            }
            run = band; from = i;
        }
    }
}

inline void DrawTint(ImDrawList* dl, const MapState& st, const MapInput& in, const Proj& P, const ImVec2& a, const ImVec2& b, int cap, bool bigLists) {
    const Grid& d = st.design;
    const bool orig = st.tintOrig && in.original;                // the whole job (vs the original) or what is left (vs now)
    if (!d.w || (!orig && !st.ground.w)) return;
    if (st.shade == ShadeSmooth) {
        DrawTintSmooth(dl, st, in, orig, P, a, b, bigLists ? 12000 : 1500);
        return;
    }
    if (st.shade == ShadeBands) {
        DrawTintBands(dl, st, in, orig, P, a, b, bigLists ? 16000 : cap);
        return;
    }
    static const ImU32 col[7] = {IM_COL32(40, 80, 200, 135), IM_COL32(40, 90, 210, 90), IM_COL32(60, 110, 220, 50),   // fill
                                 IM_COL32(40, 150, 60, 60),                                                          // on grade
                                 IM_COL32(210, 60, 40, 50), IM_COL32(200, 50, 35, 90), IM_COL32(185, 40, 25, 135)};  // cut
    int rects = 0;
    const double half = d.cell * 0.5;
    for (int j = 0; j < d.h && rects < cap; j++) {
        const float y0 = std::floor(P(0, d.Z(j) - half).y), y1 = std::floor(P(0, d.Z(j) + half).y);
        if (y1 < a.y || y0 > b.y) continue;
        int run = -1, from = 0;
        for (int i = 0; i <= d.w; i++) {
            int bin = -1;
            if (i < d.w) {
                const float want = d.y[size_t(j) * d.w + i];
                double g = 0;
                if (std::isfinite(want) && SampleGround(st, in, orig, d.X(i), d.Z(j), &g)) {
                    const double dy = g - want, m = std::fabs(dy);
                    const int depth = m < 0.5 ? 1 : m < 1.5 ? 2 : 3;
                    bin = m < 0.03 ? 3 : dy > 0 ? 3 + depth : 3 - depth;
                }
            }
            if (bin == run) continue;
            if (run >= 0) {
                const float x0 = std::floor(P(d.X(from) - half, 0).x), x1 = std::floor(P(d.X(i) - half, 0).x);
                if (x1 >= a.x && x0 <= b.x) { dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), col[run]); rects++; }
            }
            run = bin; from = i;
        }
    }
}

inline void DrawCfContours(ImDrawList* dl, const std::vector<contour::Seg>& segs, const Proj& P, const ImVec2& a, const ImVec2& b, std::vector<ImVec4>& taken) {
    using namespace paper;
    for (auto& s : segs) {
        if (std::fabs(s.level) < 1e-4f) continue;
        const ImVec2 p = P(s.x0, s.z0), q = P(s.x1, s.z1);
        if (Outside(p, q, a, b)) continue;
        const bool cut = s.level > 0;
        const ImU32 thin = cut ? IM_COL32(150, 30, 22, 185) : IM_COL32(25, 68, 175, 185);
        const ImU32 thick = cut ? IM_COL32(125, 18, 12, 235) : IM_COL32(16, 46, 145, 235);
        dl->AddLine(p, q, s.index ? thick : thin, s.index ? Px(1.8f) : 1.0f);
    }
    // zero (daylight) line on top, with a paper halo so it stands out cleanly
    for (int pass = 0; pass < 2; pass++) {
        const ImU32 c = pass ? kInk : IM_COL32(250, 244, 218, 225);
        const float w = pass ? Px(2.0f) : Px(3.8f);
        for (auto& s : segs) {
            if (std::fabs(s.level) >= 1e-4f) continue;
            const ImVec2 p = P(s.x0, s.z0), q = P(s.x1, s.z1);
            if (!Outside(p, q, a, b)) dl->AddLine(p, q, c, w);
        }
    }
    const float k = S();
    std::vector<ImVec2> at;
    Font f(fMono, 11.5f);
    for (auto& s : segs) {
        if (!s.index || at.size() >= 30) continue;
        const ImVec2 m = P((s.x0 + s.x1) * 0.5, (s.z0 + s.z1) * 0.5);
        if (!Inside(m, ImVec2(a.x + 40 * k, a.y + 24 * k), ImVec2(b.x - 40 * k, b.y - 34 * k))) continue;
        bool nearOne = false;
        for (auto& o : at) if ((o.x - m.x) * (o.x - m.x) + (o.y - m.y) * (o.y - m.y) < 150 * k * 150 * k) { nearOne = true; break; }
        if (nearOne) continue;
        const double lv = std::round(double(s.level) * 100.0) / 100.0;
        char t[24];
        if (std::fabs(lv) < 1e-4) snprintf(t, sizeof t, "0");
        else snprintf(t, sizeof t, "%+.4g", readout::Length(lv));
        const ImU32 lc = std::fabs(lv) < 1e-4 ? kInk : lv > 0 ? IM_COL32(125, 18, 12, 255) : IM_COL32(16, 46, 145, 255);
        const ImVec2 ts = ImGui::CalcTextSize(t);
        if (Tag(dl, ImVec2(m.x - ts.x * 0.5f, m.y - ts.y * 0.5f), lc, t, taken)) at.push_back(m);
    }
}

// The superelevation diagram of the selected road (as Civil 3D draws one): station along x, the cross-slope of the
// left and right edges along y (+ = the edge above the centreline; left / right of travel from the road's first
// stick), the PC / PT of each curve shaded, its level and full-bank stations dashed, and where you stand. Sits in the
// canvas's bottom right corner (above the cut / fill ramp legend when that shows).
// where the diagram sits on the map (a, b: the map's corners), o top left, e bottom right.
// customW / customH <= 0 use the default size; custom sizes are clamped to the available canvas.
inline void BankPanelBox(const ImVec2& a, const ImVec2& b, float lift, ImVec2* o, ImVec2* e, float customW = 0, float customH = 0) {
    const float k = paper::S();
    const float maxW = std::max(120 * k, (b.x - a.x) - 20 * k);
    const float maxH = std::max(100 * k, (b.y - a.y) - lift - 20 * k);
    const float minW = std::min(280 * k, maxW), minH = std::min(140 * k, maxH);
    const float defW = std::min(460 * k, (b.x - a.x) * 0.62f), defH = 192 * k;
    const float w = std::floor(customW > 0 ? std::clamp(customW, minW, maxW) : std::min(defW, maxW));
    const float h = std::floor(customH > 0 ? std::clamp(customH, minH, maxH) : std::min(defH, maxH));
    *o = ImVec2(b.x - 10 * k - w, b.y - 10 * k - lift - h); *e = ImVec2(o->x + w, o->y + h);
}
// Resize hit-test for the bottom-right-anchored bank diagram: bit 1 = left edge, bit 2 = top edge, 3 = top-left corner.
inline int BankPanelEdge(const ImVec2& mouse, const ImVec2& o, const ImVec2& e) {
    const float k = paper::S();
    const float outPad = 4 * k, inPad = 7 * k, grip = 16 * k;
    if (mouse.x < o.x - outPad || mouse.x > e.x || mouse.y < o.y - outPad || mouse.y > e.y) return 0;
    if (mouse.x <= o.x + grip && mouse.y <= o.y + grip) return 3;
    int mask = 0;
    if (mouse.x <= o.x + inPad && mouse.y >= o.y && mouse.y <= e.y) mask |= 1;
    if (mouse.y <= o.y + inPad && mouse.x >= o.x && mouse.x <= e.x) mask |= 2;
    return mask;
}
// Whether the bank diagram has anything to plot for this road.
inline bool HasBank(const bank::Surface& s) {
    return (s.Banked() || s.Ridge() || s.rough || !s.falls.empty()) && s.total > 0.1;
}
// The cross-slope plot in p0..p1, with its labels just outside. start: the station at the left end (profile::Road::start).
inline void DrawBankPlot(ImDrawList* dl, const MapInput& in, const bank::Surface& bs, ImVec2 p0, ImVec2 p1, double start = 0) {
    using namespace paper;
    const float k = S();
    char t[128];
    double maxSlope = std::max(bs.e, bs.rough ? 0. : bs.crown);
    for (const auto& f : bs.falls)
        if (!bs.rough || f.value.mode!=stake::FallMode::Crown) maxSlope = std::max(maxSlope, f.value.pct * 0.01);
    const double ym = std::max(2.0, std::ceil(readout::Slope(maxSlope * 100)));
    const double S0 = 0, S1 = bs.total;
    // A loop's chart starts at its first point, not at the surface's station 0.
    auto X = [&](double st) {
        if (start > 0) { st = std::fmod(st - start, S1); if (st < 0) st += S1; }
        return float(p0.x + (st - S0) / (S1 - S0) * (p1.x - p0.x));
    };
    auto Y = [&](double deg) { return float(p0.y + (ym - deg) / (2 * ym) * (p1.y - p0.y)); };
    // Non-overlapping horizontal label slots on the top (PC/PT) and bottom (station / lvl / full) rows.
    std::vector<std::pair<float, float>> topSlots, botSlots;
    auto placeLabel = [&](std::vector<std::pair<float, float>>& slots, float cx, float y, ImU32 col, const char* lab, bool force = false) {
        const ImVec2 ts = ImGui::CalcTextSize(lab);
        const float lx = std::clamp(std::floor(cx - ts.x * 0.5f), p0.x, std::max(p0.x, p1.x - ts.x));
        const float rx = lx + ts.x;
        const float pad = 3 * k;
        if (!force) {
            for (const auto& s : slots) if (lx < s.second + pad && rx + pad > s.first) return;
        }
        slots.push_back({lx, rx});
        dl->AddText(ImVec2(lx, y), col, lab);
    };
    {                                                         // reserve the axis station endpoints first so lvl/full never overwrite them
        Font f(fMono, 11.0f);
        snprintf(t, sizeof t, "0 %s", readout::Unit());
        const ImVec2 ts0 = ImGui::CalcTextSize(t);
        botSlots.push_back({p0.x, p0.x + ts0.x});
        dl->AddText(ImVec2(p0.x, p1.y + 2 * k), kMuted, t);
        snprintf(t, sizeof t, "%.0f %s", readout::Length(S1), readout::Unit());
        const ImVec2 ts1 = ImGui::CalcTextSize(t);
        const float ex = std::max(p0.x + ts0.x + 6 * k, p1.x - ts1.x);
        botSlots.push_back({ex, ex + ts1.x});
        dl->AddText(ImVec2(ex, p1.y + 2 * k), kMuted, t);
    }
    for (auto& c : bs.cv) {                                 // each curve: PC..PT shaded, critical stations
        if (!(c.e > 0)) continue;
        const float pc = X(c.sPC), pt = X(c.sPT);
        const ImU32 band = IM_COL32(250, 210, 30, 60);
        if (pc <= pt) dl->AddRectFilled(ImVec2(pc, p0.y), ImVec2(pt, p1.y), band);
        else {                                               // round the chart's start
            dl->AddRectFilled(ImVec2(pc, p0.y), p1, band);
            dl->AddRectFilled(p0, ImVec2(pt, p1.y), band);
        }
        auto vline = [&](double st, ImU32 col, const char* lab, bool top) {
            if (st < S0 - 1e-6 || st > S1 + 1e-6) return;
            const float x = X(st);
            for (float y = p0.y; y < p1.y; y += 6 * k) dl->AddLine(ImVec2(x, y), ImVec2(x, std::min(y + 3 * k, p1.y)), col, Px(1));
            const auto mark = top ? l10n::Label{lab,fMono} : l10n::Resolve(!strcmp(lab,"lvl") ? l10n::PlotLevel : l10n::PlotFull,fMono);
            Font f(mark.font, 11.0f);
            lab = mark.text;
            const ImVec2 ts = ImGui::CalcTextSize(lab);
            placeLabel(top ? topSlots : botSlots, x, top ? p0.y - ts.y - 1 * k : p1.y + 2 * k, col, lab);
        };
        vline(c.sPC, kInk, "PC", true); vline(c.sPT, kInk, "PT", true);
        vline(c.sLevelIn, kMuted, "lvl", false); vline(c.sLevelOut, kMuted, "lvl", false);
        if (c.sFullIn <= c.sFullOut + 1e-9 && (c.sFullIn > c.sPC + 0.05 || c.sFullOut < c.sPT - 0.05)) {
            vline(c.sFullIn, IM_COL32(170, 70, 20, 255), "full", false); vline(c.sFullOut, IM_COL32(170, 70, 20, 255), "full", false);
        }
    }
    {                                                         // the axes: 0, full banks, and mid-levels when tall
        Font f(fMono, 11.0f);
        dl->AddLine(ImVec2(p0.x, Y(0)), ImVec2(p1.x, Y(0)), Col(kInk, 0.7f), Px(1));
        dl->AddRect(p0, p1, Col(kInk, 0.5f));
        const bool showMid = (p1.y - p0.y) >= 130 * k;
        auto yTick = [&](double v, bool grid) {
            if (grid) dl->AddLine(ImVec2(p0.x, Y(v)), ImVec2(p1.x, Y(v)), Col(kInk, 0.16f), Px(1));
            snprintf(t, sizeof t, v > 0 ? "+%g%s" : "%g%s", v, readout::SlopeUnit());
            const ImVec2 ts = ImGui::CalcTextSize(t);
            dl->AddText(ImVec2(p0.x - ts.x - 4 * k, Y(v) - ts.y * 0.5f), kMuted, t);
        };
        yTick(ym, false);
        if (showMid) yTick(std::round(ym * 5.0) / 10.0, true);
        yTick(0.0, false);
        if (showMid) yTick(-std::round(ym * 5.0) / 10.0, true);
        yTick(-ym, false);
    }
    // the two edges' cross-slopes (outward from the centreline: + = the edge higher)
    const ImU32 cl = IM_COL32(40, 80, 170, 255), cr = IM_COL32(178, 59, 40, 255);
    const int n = std::clamp(int(p1.x - p0.x), 20, 2400);
    ImVec2 pl, pr;
    for (int i = 0; i <= n; i++) {
        const double chain = S0 + (S1 - S0) * i / n;
        const double st = start > 0 ? std::fmod(start + chain, S1) : chain;
        const float x = float(p0.x + (p1.x - p0.x) * i / n);
        const auto lanes = bank::LanesAt(bs, st);               // equal without a crown: the two lines mirror
        auto deg = [](double q) { return readout::Slope(q * 100); };
        const ImVec2 l(x, Y(deg(lanes.left))), r(x, Y(-deg(lanes.right)));
        if (i) { dl->AddLine(pl, l, cl, Px(2)); dl->AddLine(pr, r, cr, Px(2)); }
        pl = l; pr = r;
    }
    if (in.have) {                                            // where you stand along it
        bank::Where wh;
        if (bank::Locate(bs, in.px, in.pz, &wh) && wh.d < std::max(in.roadHalf, in.SurfaceWidth(bs)) && wh.s >= S0 && wh.s <= S1) {
            const float x = X(wh.s);
            dl->AddLine(ImVec2(x, p0.y), ImVec2(x, p1.y), kInk, Px(2));
            const auto here = l10n::Format(readout::bankPercent ? l10n::PlotHerePct : l10n::PlotHere,fMonoBold,
                {PreviewNumber(readout::Slope(std::fabs(bank::LanesAt(bs, wh.s).On(wh.off)) * 100),"%.1f")});
            Font f(here.font,11.0f);
            const ImVec2 ts = ImGui::CalcTextSize(here.text.c_str());
            const float tx = (x + 3 * k + ts.x <= p1.x) ? (x + 3 * k) : std::max(p0.x + 2 * k, x - 3 * k - ts.x);
            dl->AddText(ImVec2(tx, p0.y + 1 * k), kInk, here.text.c_str());
        }
    }
}
inline void DrawBankKey(ImDrawList* dl, const MapInput& in, const align::Alignment* al, ImVec2 at) {
    using namespace paper;
    const float k = S();
    const ImU32 cl = IM_COL32(40, 80, 170, 255), cr = IM_COL32(178, 59, 40, 255);
    {                                                         // the key: which line is which
        const auto left = l10n::Compose(fMono,[&](l10n::Sentence& tr) {
            std::string from;
            if (al && !al->pts.empty() && al->pts.front().n) {
                const auto number = std::to_string(al->pts.front().n);
                from = in.independent ? tr(l10n::PlotFromPoint,{number})
                    : tr(l10n::PlotFrom,{std::string(1,al->name.empty() ? '?' : al->name[0])+number});
            }
            return tr(l10n::PlotLeft,{from});
        });
        Font f(left.font,11.0f);
        dl->AddLine(ImVec2(at.x, at.y + 7 * k), ImVec2(at.x + 16 * k, at.y + 7 * k), cl, Px(2));
        dl->AddText(ImVec2(at.x + 20 * k, at.y), kInk, left.text.c_str());
        const float x2 = at.x + 28 * k + ImGui::CalcTextSize(left.text.c_str()).x;
        dl->AddLine(ImVec2(x2, at.y + 7 * k), ImVec2(x2 + 16 * k, at.y + 7 * k), cr, Px(2));
        const auto right = l10n::Resolve(l10n::UiMapRightEdge,fMono);
        Font rightFont(right.font,11.0f);
        dl->AddText(ImVec2(x2 + 20 * k, at.y), kInk, right.text);
    }
}
inline void DrawBankPanel(ImDrawList* dl, const MapInput& in, bool hasSel, size_t selFeature, ImVec2 o, ImVec2 e,
                          bool folded, int resizeHover) {
    using namespace paper;
    const float k = S();
    const float w = e.x - o.x;
    dl->AddRectFilled(o, e, IM_COL32(246, 236, 196, 242), 3);
    dl->AddRect(o, e, kInk, 3, 0, Px(1.5f));
    {                                                         // top-left resize grip (and active edge highlight)
        const ImU32 gc = resizeHover ? kRed : Col(kInk, 0.55f);
        for (int i = 0; i < 3; i++) {
            const float d = (5.0f + i * 3.5f) * k;
            dl->AddLine(ImVec2(o.x + 3 * k, o.y + d), ImVec2(o.x + d, o.y + 3 * k), gc, Px(1.2f));
        }
        if (resizeHover & 1) dl->AddLine(ImVec2(o.x, o.y + 3 * k), ImVec2(o.x, e.y - 3 * k), kRed, Px(2.0f));
        if (resizeHover & 2) dl->AddLine(ImVec2(o.x + 3 * k, o.y), ImVec2(e.x - 3 * k, o.y), kRed, Px(2.0f));
    }
    const bank::Surface* bs = nullptr; const align::Alignment* al = nullptr;
    if (hasSel && in.banks && in.aligns)
        for (size_t i = 0; i < in.aligns->size() && i < in.banks->size(); i++)
            if ((*in.aligns)[i].feature == selFeature) { al = &(*in.aligns)[i]; bs = &(*in.banks)[i]; }
    dl->PushClipRect(ImVec2(o.x + 1, o.y + 1), ImVec2(e.x - 1, e.y - 1), true);
    {
        const auto title = l10n::Compose(fBold,[&](l10n::Sentence& tr) {
            std::string tag;
            if (bs && in.independent) tag = "  " + tr(bs->rough ? l10n::UiRoadRough : l10n::UiRoadFinished);
            if (al) tag += "  " + al->name;
            return tr(l10n::PlotBank,{tag});
        });
        Font f(title.font, kCaps);
        dl->PushClipRect(o,ImVec2(e.x-66*k,e.y),true);
        dl->AddText(ImVec2(o.x + 18 * k, o.y + 5 * k), kInk, title.text.c_str());
        dl->PopClipRect();
        dl->AddRect(ImVec2(e.x-62*k,o.y+4*k),ImVec2(e.x-5*k,o.y+25*k),kInk,2);
        const auto toggle = l10n::Resolve(folded ? l10n::UiMapShow : l10n::UiMapHide,fBold);
        Font button(toggle.font,kCaps);
        dl->AddText(ImVec2(e.x-53*k,o.y+6*k),kInk,toggle.text);
    }
    if (folded) { dl->PopClipRect(); return; }
    if (!bs || !HasBank(*bs)) {
        const auto message = l10n::Resolve(!al ? l10n::PlotBend : l10n::PlotRaise,fMono);
        Font f(message.font,kSmall);
        const char* why = message.text;
        dl->AddText(nullptr, 0, ImVec2(o.x + 8 * k, o.y + 30 * k), kMuted, why, nullptr, std::max(40 * k, w - 16 * k));
        dl->PopClipRect();
        return;
    }
    DrawBankPlot(dl, in, *bs, ImVec2(o.x + 44 * k, o.y + 54 * k), ImVec2(e.x - 10 * k, e.y - 22 * k));
    DrawBankKey(dl, in, al, ImVec2(o.x + 8 * k, o.y + 22 * k));
    dl->PopClipRect();
}

inline void DrawRampLegend(ImDrawList* dl, const MapState& st, const ImVec2& b) {
    using namespace paper;
    const float k = S();
    const float barW = std::floor(180 * k), barH = std::floor(11 * k), pad = std::floor(8 * k);
    const float boxW = barW + pad * 2, boxH = std::floor(46 * k);
    const ImVec2 o(b.x - 10 * k - boxW, b.y - 10 * k - boxH), e(o.x + boxW, o.y + boxH);
    dl->AddRectFilled(o, e, IM_COL32(246, 236, 196, 235), 3);
    dl->AddRect(o, e, Col(kInk, 0.6f), 3);

    const float bx = o.x + pad, by = o.y + std::floor(17 * k);
    {
        const auto left = l10n::Resolve(l10n::SlipFill, fBold);
        const auto right = l10n::Resolve(l10n::SlipCut, fBold);
        { Font f(left.font, kCaps);
          dl->AddText(ImVec2(bx, o.y + 3 * k), IM_COL32(24, 62, 165, 255), left.text); }
        { Font f(right.font, kCaps);
          const float rw = ImGui::CalcTextSize(right.text).x;
          dl->AddText(ImVec2(bx + barW - rw, o.y + 3 * k), IM_COL32(150, 28, 20, 255), right.text); }
        char step[32];
        snprintf(step, sizeof step, "%.4g", readout::Length(kBandSteps[std::clamp(st.bandStep, 0, 2)]));
        const auto mid = st.shade == ShadeBands ? l10n::Format(l10n::QtyLegendBands, fBold, {step, readout::Unit()})
                                                : l10n::Format(l10n::QtyLegendSmooth, fBold);
        Font f(mid.font, kCaps);
        const float mw = ImGui::CalcTextSize(mid.text.c_str()).x;
        dl->AddText(ImVec2(std::floor(bx + (barW - mw) * 0.5f), o.y + 3 * k), kMuted, mid.text.c_str());
    }

    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + barW, by + barH), IM_COL32(246, 236, 196, 255));
    if (st.shade == ShadeBands) {
        const double step = kBandSteps[std::clamp(st.bandStep, 0, 2)];
        const int n = 24;
        for (int i = 0; i < n; i++) {
            const double dy = -kRampMax + (2.0 * kRampMax) * (double(i) + 0.5) / double(n);
            const float x0 = bx + barW * float(i) / float(n), x1 = bx + barW * float(i + 1) / float(n);
            dl->AddRectFilled(ImVec2(x0, by), ImVec2(x1, by + barH), BandColour(dy, step));
        }
    } else {
        const int n = 24;
        for (int i = 0; i < n; i++) {
            const double dy0 = -kRampMax + (2.0 * kRampMax) * double(i) / double(n);
            const double dy1 = -kRampMax + (2.0 * kRampMax) * double(i + 1) / double(n);
            const ImU32 c0 = RampColour(dy0), c1 = RampColour(dy1);
            const float x0 = bx + barW * float(i) / float(n), x1 = bx + barW * float(i + 1) / float(n);
            dl->AddRectFilledMultiColor(ImVec2(x0, by), ImVec2(x1, by + barH), c0, c1, c1, c0);
        }
    }
    dl->AddRect(ImVec2(bx, by), ImVec2(bx + barW, by + barH), kInk);
    const float midX = std::floor(bx + barW * 0.5f);
    dl->AddLine(ImVec2(midX, by - 1), ImVec2(midX, by + barH + 1), kInk, 1.0f);

    {
        Font f(fMono, 11.0f);
        char lo[16], hi[16];
        snprintf(lo, sizeof lo, "-%.4g %s", readout::Length(kRampMax), readout::Unit());
        snprintf(hi, sizeof hi, "+%.4g %s", readout::Length(kRampMax), readout::Unit());
        const float ty = by + barH + 2 * k;
        dl->AddText(ImVec2(bx, ty), kInk, lo);
        const float zw = ImGui::CalcTextSize("0").x;
        dl->AddText(ImVec2(std::floor(midX - zw * 0.5f), ty), kInk, "0");
        const float hw = ImGui::CalcTextSize(hi).x;
        dl->AddText(ImVec2(bx + barW - hw, ty), kInk, hi);
    }
}

inline void DrawContours(ImDrawList* dl, const std::vector<contour::Seg>& segs, const Proj& P, const ImVec2& a, const ImVec2& b,
                         ImU32 thin, ImU32 thick, float thinW, float thickW, std::vector<ImVec4>& taken, GroundLines* cache = nullptr) {
    const auto white = ImGui::GetFontTexUvWhitePixel();
    const GroundLines::Key key{P.cx, P.cz, P.ppm, P.mid.x, P.mid.y, a.x, a.y, b.x, b.y,
                               thinW, thickW, dl->_FringeScale, white.x, white.y, thin, thick, dl->Flags};
    const bool same = cache && cache->key == key;
    if (same && cache->ready) cache->Replay(*dl);
    else {
        const int cmd = dl->CmdBuffer.Size - 1, v = dl->VtxBuffer.Size, i = dl->IdxBuffer.Size;
        for (auto& s : segs) {
            const ImVec2 p = P(s.x0, s.z0), q = P(s.x1, s.z1);
            if (!Outside(p, q, a, b)) dl->AddLine(p, q, s.index ? thick : thin, s.index ? thickW : thinW);
        }
        if (cache) {
            cache->ready = false;
            cache->key = key;
            // Skip the extra copy during continuous panning or zooming.
            if (same) cache->Save(*dl, cmd, v, i);
        }
    }
    // heights on the index contours, spread out
    const float k = paper::S();
    std::vector<ImVec2> at;
    paper::Font f(paper::fMono, 11.5f);
    for (auto& s : segs) {
        if (at.size() >= 40) break;
        if (!s.index) continue;
        const ImVec2 m = P((s.x0 + s.x1) * 0.5, (s.z0 + s.z1) * 0.5);
        if (!Inside(m, ImVec2(a.x + 40 * k, a.y + 24 * k), ImVec2(b.x - 40 * k, b.y - 34 * k))) continue;
        bool nearOne = false;
        for (auto& o : at) if ((o.x - m.x) * (o.x - m.x) + (o.y - m.y) * (o.y - m.y) < 150 * k * 150 * k) { nearOne = true; break; }
        if (nearOne) continue;
        char t[24]; snprintf(t, sizeof t, "%g", std::round(readout::Length(s.level) * 100.0) / 100.0);
        const ImVec2 ts = ImGui::CalcTextSize(t);
        if (Tag(dl, ImVec2(m.x - ts.x * 0.5f, m.y - ts.y * 0.5f), thick, t, taken)) at.push_back(m);
    }
}

// a tooltip on the paper's colours (the last item, hovered a moment; disabled items too)
inline std::string WrappedText(const char* text, float width) {
    std::string result;
    for (const auto& line : wordwrap::BreakFit(text, width, [](const std::string& s) { return ImGui::CalcTextSize(s.c_str()).x; })) {
        if (!result.empty()) result += '\n';
        result += line;
    }
    return result;
}
inline std::string NoticeText(const char* text, float width) {
    std::string result;
    for (const auto& line : wordwrap::BreakLines(text, width, [](const std::string& s) { return ImGui::CalcTextSize(s.c_str()).x; })) {
        if (!result.empty()) result += '\n';
        result += line;
    }
    return result;
}
inline std::string BakeNotice(const std::string& name, const std::string& detail,
                              const std::string& hint, size_t capacity) {
    if (detail.size() < capacity) return detail;
    const std::string brief = "Bake " + name + " refused." + hint + " See map banner.";
    if (brief.size() < capacity) return brief;
    return "Bake refused. See the map banner.";
}
inline void PanelNote(const char* text, float width, ImU32 colour = paper::kMuted, ImFont* face = paper::fLabel, bool literal = false) {
    auto c = literal ? l10n::Label{text, face} : l10n::Caption(text, face);
    text = c.text;
    paper::Font font(c.font,paper::kSmall);
    ImGui::PushStyleColor(ImGuiCol_Text,colour);
    ImGui::TextUnformatted(WrappedText(text,width).c_str());
    ImGui::PopStyleColor();
}
inline void CaptionNote(const char* text) {
    PanelNote(text, ImGui::GetContentRegionAvail().x);
}
inline ImVec4& LastTipRect() { static ImVec4 r{}; return r; }
inline void TipNow(const char* t, bool above = false, ImFont* face = nullptr) {
    const float k = paper::S();
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(paper::kPaper));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(paper::kInk));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(paper::kInk));
    {
        auto c = l10n::Caption(t, face ? face : paper::fLabel);
        t = c.text;
        paper::Font f(c.font, paper::kSmall);
        const std::string wrapped = WrappedText(t, ImGui::GetFontSize() * 28);
        const ImVec2 ts = ImGui::CalcTextSize(wrapped.c_str());
        const ImGuiStyle& style = ImGui::GetStyle();
        const float tipW = ts.x + style.WindowPadding.x * 2.0f + 4.0f * k;
        const float tipH = ts.y + style.WindowPadding.y * 2.0f + 4.0f * k;
        const ImVec2 disp = ImGui::GetIO().DisplaySize;
        const ImVec2 m = ImGui::GetIO().MousePos;
        if (ImGui::IsMousePosValid(&m) && disp.x > 0 && disp.y > 0) {
            const float margin = std::floor(10.0f * k);
            const float offX = std::floor(14.0f * k), offY = std::floor(18.0f * k);
            float tx = m.x + offX;
            float ty = above ? ImGui::GetItemRectMin().y - offY - tipH : m.y + offY;
            if (ty + tipH > disp.y - margin) ty = m.y - offY - tipH;   // #39: flip above cursor near bottom edge
            if (tx + tipW > disp.x - margin) tx = disp.x - margin - tipW;
            tx = std::clamp(tx, margin, std::max(margin, disp.x - margin - tipW));
            ty = std::clamp(ty, margin, std::max(margin, disp.y - margin - tipH));
            ImGui::SetNextWindowPos(ImVec2(std::floor(tx), std::floor(ty)), ImGuiCond_Always);
        }
        if (ImGui::BeginTooltip()) {
            ImGui::TextUnformatted(wrapped.c_str());
            const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
            LastTipRect() = ImVec4(wp.x, wp.y, wp.x + ws.x, wp.y + ws.y);
            ImGui::EndTooltip();
        }
    }
    ImGui::PopStyleColor(3);
}
inline void Tip(const char* t, bool above = false) {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) TipNow(t, above);
}

inline void ParagraphTip(std::initializer_list<l10n::Message> lines) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    const auto tip = l10n::Compose(paper::fLabel,[&](l10n::Sentence& tr) {
        std::string out;
        for (auto msg : lines) {
            if (!out.empty()) out += '\n';
            out += tr(msg);
        }
        return out;
    });
    TipNow(tip.text.c_str(),false,tip.font);
}

inline void ValueTip(l10n::Message message, std::initializer_list<std::string_view> args) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    const auto tip = l10n::Format(message,paper::fLabel,args);
    TipNow(tip.text.c_str(),false,tip.font);
}

inline void Tip(l10n::Message message, bool above = false) {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
        const auto tip = l10n::Resolve(message, paper::fLabel);
        TipNow(tip.text, above, tip.font);
    }
}

// The configured Undo key belongs to the player. Fall back for the whole
// tooltip if a single font cannot draw both sentences and the binding.
inline std::string DrawHelp(l10n::Message msg, const char* undo, ImFont*& face) {
    using namespace l10n;
    if (language && DrawUndoSuffix.text[language]) {
        const std::string tail = std::string(" ") + undo + " " + DrawUndoSuffix.text[language];
        const auto tip = Resolve(msg, paper::fLabel, tail.c_str());
        if (tip.text == msg.text[language]) {
            face = tip.font;
            return tip.text + tail;
        }
    }
    face = paper::fLabel;
    return std::string(msg.text[0]) + " " + undo + " " + DrawUndoSuffix.text[0];
}
inline void DrawTip(l10n::Message msg, const char* undo) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    ImFont* face;
    const auto text = DrawHelp(msg, undo, face);
    TipNow(text.c_str(), false, face);
}

// what each of the game's 8 stick colours holds: sticks, and whether it is a pad or a road
struct Group { int sticks = 0, pads = 0, roads = 0; };
inline const char* KindOf(const Group& g) {
    return !g.sticks ? "empty" : g.pads && g.roads ? "pad + road" : g.pads ? "pad" : "road";
}
inline const char* const kColourNames[8] = {"Red", "Blue", "Yellow", "Green", "Black", "Purple", "Pink", "Cyan"};
inline std::string SlotName(const stake::Design* design, int slot) {
    if (design) for (const auto& f : design->f)
        if (f.area == slot && f.elementId) return f.Code();
    return "New";
}
inline std::string SlotLabel(const MapInput& in, int slot) {
    return in.independent ? SlotName(in.design, slot) : kColourNames[slot & 7];
}
inline ImU32 SlotColour(const MapInput& in, int slot) {
    char tag;
    return in.independent ? ProjectColour(in.design,slot) : FeatureCol(kColourNames[slot & 7], &tag);
}
// the legs the map draws for a feature's design line (leg i: point i to (i + 1) % Ring): a pad's outline and a loop
// road close back to the first point; an open road is a chain
inline size_t DesignLegs(const stake::Feature& ft) {
    if (ft.unlinked) return 0;
    const size_t n = stake::Ring(ft);
    return (ft.pad || ft.closed) && n > 2 ? n : (n ? n - 1 : 0);
}
// a legend row's text: "Red road  5" (named: "Red "North haul" road  5"), then "  (map off)" (hidden on the map),
// "  (world off)" (in the world overlay), "  LOCKED", the multiplayer editors. A locked or named colour shows even with
// no sticks ("Purple empty  0  LOCKED"): New Road skips a locked one, so the player can see why and unlock it.
inline bool LegendShows(const Group& g, bool locked, bool named = false) { return g.sticks > 0 || locked || named; }
inline std::string LegendLabel(int area, const Group& g, bool hidden, bool locked, const char* owner, const char* name = nullptr, bool mapOff = false, bool manualPath = false, const char* code = nullptr) {
    char t[240];
    const std::string title = design_names::Title(code ? code : kColourNames[area & 7], name ? name : "");
    snprintf(t, sizeof t, "%s %s  %d%s%s%s%s%s%s", title.c_str(), KindOf(g), g.sticks, manualPath ? "  [M]" : "",
             mapOff ? "  (map off)" : "", hidden ? "  (world off)" : "",
             locked ? "  LOCKED" : "", owner ? "  edit: " : "", owner ? owner : "");
    return t;
}

// a toolbar button, on the same row while it fits; minW (a label's width) keeps a button whose label changes from
// moving the ones after it; newRow starts a row
// the toolbar is labelled groups (VIEW, SHARE, SHOW, EDIT): a group's buttons that wrap start under its first
// button, past the label column, so the labels stand alone on the left
inline float& ToolIndent() { static float v = 0; return v; }
inline float ToolLabelW() {                                // the label column: as wide as the widest label
    paper::Font f(paper::fBold, paper::kCaps);
    float w = 0;
    for (const char* t : {"SHARE", "GROUND", "DESIGN", "CUT/FILL", "VEHICLE", "OPACITY"}) w = std::max(w, ImGui::CalcTextSize(t).x);
    return std::ceil(w) + 10 * paper::S();
}
// The loader draws paper buttons directly with opaque ink, bypassing ImGui's disabled alpha.
// Optional frame-local observer. Copy labels while they are valid.
struct ToolObservation {
    std::string menu, hover;
    int point = -1;
};
inline ToolObservation* observing = nullptr;
inline void ObserveTool(const char* label) {
    if (observing && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        observing->hover = std::string_view(label).substr(0, strcspn(label, "#"));
}
inline bool MapButton(const char* label, ImVec2 size, bool on, float fontSize, float height, l10n::Label caption = {}) {
    const bool hit = CaptionButton(label, size, on, fontSize, height, caption);
    ObserveTool(label);
    if (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled)
        ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), paper::Col(paper::kPaper, 0.60f));
    return hit;
}
// label remains the original ImGui ID and evidence key even when the caption changes.
inline bool Tool(const char* label, bool on, float full, float* used, const char* minW = nullptr, bool newRow = false,
                 bool flat = false, l10n::Label caption = {}) {
    const float k = paper::S(), gap = 5 * k;
    float w;
    if (!caption.text) {
        auto c = l10n::Caption(label, paper::fBold);
        if (c.text != label) caption = c;
    }
    if (caption.text) {
        paper::Font font(caption.font, paper::kCaps);
        w = std::floor(ImGui::CalcTextSize(caption.text).x + 26 * k);
    } else w = CaptionWidth(label);
    if (minW) w = std::max(w, CaptionWidth(minW));
    if (flat) w -= 14 * k;
    if (*used > 0 && !newRow && *used + gap + w <= full) { ImGui::SameLine(0, gap); *used += gap + w; }
    else {
        const float ind = ToolIndent();
        if (ind > 0) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ind);
        *used = ind + w;
    }
    if (!flat && !caption.text) return MapButton(label, ImVec2(w, 0), on, paper::kCaps, std::floor(26 * k));
    // Leave the paper bare between groups. Only active tools get a solid ink background.
    using namespace paper;
    const bool hit = ImGui::InvisibleButton(label, ImVec2(w, std::floor(26 * k)));
    ObserveTool(label);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    auto* dl = ImGui::GetWindowDrawList();
    const bool selected = on || ImGui::IsItemActive();
    if (selected || ImGui::IsItemHovered()) dl->AddRectFilled(a, b, selected ? kInk : Col(kInk, 0.11f));
    if (!flat && !selected) Frame(dl, a, b, Px(2.0f), kInk);
    char up[96];
    if (!caption.text) { Upper(label, up, sizeof up); caption = {up, fBold}; }
    Font font(caption.font, kCaps);
    const ImVec2 ts = ImGui::CalcTextSize(caption.text);
    const bool disabled = ImGui::GetItemFlags() & ImGuiItemFlags_Disabled;
    const ImU32 ink = selected ? kPaper : kInk;
    dl->AddText(ImVec2(a.x + std::floor((w - ts.x) / 2), a.y + std::floor((b.y - a.y - ts.y) / 2)),
                disabled ? Col(ink, 0.38f) : ink, caption.text);
    return hit;
}
inline bool LocalTool(const char* id, l10n::Message msg, bool on, float full, float* used, const char* minW = nullptr) {
    auto caption = l10n::Resolve(msg, paper::fBold);
    if (caption.text == msg.text[0] && std::string_view(id).substr(0, strcspn(id, "#")) == msg.text[0])
        return Tool(id, on, full, used, minW);
    return Tool(id, on, full, used, minW, false, false, caption);
}
// Only the visible caption changes. In the bundled ImGui, ### hashes the
// following ID exactly as it was hashed before translation.
template<class Widget>
inline bool LocalWidget(const char* id, l10n::Message msg, Widget draw) {
    const auto caption = l10n::Resolve(msg, ImGui::GetFont());
    if (caption.text == msg.text[0]) return draw(id);
    const std::string label = std::string(caption.text) + "###" + id;
    ImGui::PushFont(caption.font, 0);
    const bool hit = draw(label.c_str());
    ImGui::PopFont();
    return hit;
}
// The visible part of these IDs includes a count, unit or element code.
// Keep the exact original bytes after ### for selection and popup state.
template<class Draw>
inline bool MenuValue(const char* id, l10n::Message message, std::initializer_list<std::string_view> args,
                      Draw draw, bool enabled = true, bool keep = false) {
    if (!l10n::language) return draw(id, enabled, keep);
    auto line = l10n::Format(message, ImGui::GetFont(), args);
    line.text += "###";
    line.text += id;
    ImGui::PushFont(line.font, 0);
    const bool result = draw(line.text.c_str(), enabled, keep);
    ImGui::PopFont();
    return result;
}
inline void LocalPopupText(l10n::Message msg) {
    const auto label = l10n::Resolve(msg, ImGui::GetFont());
    ImGui::PushFont(label.font, 0);
    ImGui::TextUnformatted(label.text);
    ImGui::PopFont();
}
inline bool LocalPopupButton(l10n::Message msg) {
    return LocalWidget(msg.text[0], msg, [](const char* label) { return ImGui::Button(label); });
}

inline void LocalWrappedText(const l10n::Line& line) {
    ImGui::PushFont(line.font, 0);
    ImGui::TextUnformatted(WrappedText(line.text.c_str(), ImGui::GetContentRegionAvail().x).c_str());
    ImGui::PopFont();
}

// Another player's element has no Lock or Unlock here. Say whose it is instead.
inline void OwnerNote(const MapInput& in, const stake::Feature& f, float width) {
    const uint32_t owner = f.elementId / stake::kCrewIds;
    const auto line = l10n::Format(in.Locked(f.area) ? l10n::UiNoticeCrewOwner : l10n::CrewCanEdit, paper::fLabel,
                                   {owner > 1 ? "Player " + std::to_string(owner - 1) : std::string("The host")});
    PanelNote(line.text.c_str(), width, paper::kMuted, line.font, true);
}

inline l10n::Message SettingGroup(const char* name) {
    using namespace l10n;
    for (auto group : {SettingTrackGroup, MapUnits, SettingRoadGroup, SettingBankGroup, SettingSlopeGroup, SettingGradeGroup})
        if (!std::strcmp(group.text[0], name)) return group;
    return {{name}};
}

struct SettingText { l10n::Message label, tip; };
inline SettingText SettingCaption(const settings_spec::SettingMeta& spec) {
    using namespace l10n;
    if (readout::bankPercent) {
        if (!strcmp(spec.name,"bank angle deg")) return {SettingBankPct,SettingBankPctTip};
        if (!strcmp(spec.name,"bank max deg")) return {SettingMaxBankPct,SettingMaxBankPctTip};
    }
    static constexpr SettingText captions[] = {
        {SettingBankUnits, SettingBankUnitsTip},
        {MapReadout, MapReadoutTip}, {MapVolume, MapVolumeTip}, {MapLanguage, MapLanguageTip},
        {WorldSlopes, WorldSlopesTip},
        {MapMinimap, MapMinimapTip}, {MapCorner, MapCornerTip}, {MapStep, MapStepTip}, {MapUndoSteps, MapUndoStepsTip},
        {SettingHalfWidth, SettingHalfWidthTip}, {SettingRoadCurves, SettingRoadCurvesTip},
        {SettingRadius, SettingRadiusTip}, {SettingSpacing, SettingSpacingTip},
        {SettingTracking, SettingTrackingTip}, {SettingLimiter, SettingLimiterTip},
        {SettingTrackTarget, SettingTrackTargetTip},
        {SettingCoverageWait, SettingCoverageWaitTip}, {SettingOffPlane, SettingOffPlaneTip}, {SettingHandover, SettingHandoverTip},
        {SettingLoaderCapture, SettingLoaderCaptureTip}, {SettingBank, SettingBankTip},
        {SettingMaxBank, SettingMaxBankTip}, {SettingSpeed, SettingSpeedTip},
        {SettingGradeRadius, SettingGradeRadiusTip}, {SettingGradeLength, SettingGradeLengthTip},
        {SettingSmoothBank, SettingSmoothBankTip}, {SettingRunoff, SettingRunoffTip},
        {SettingTangent, SettingTangentTip}, {SettingCut, SettingCutTip},
        {SettingFill, SettingFillTip}, {SettingReach, SettingReachTip},
        {SettingPadEdge, SettingPadEdgeTip}, {SettingGradeOk, SettingGradeOkTip},
        {SettingGradeMax, SettingGradeMaxTip}, {SettingVehicle, SettingVehicleTip}
    };
    for (const auto& item : captions)
        if (!std::strcmp(spec.label, item.label.text[0]) && !std::strcmp(spec.help, item.tip.text[0])) return item;
    // A revised English setting must not inherit an obsolete translation.
    return {{{spec.label}}, {{spec.help}}};
}

inline l10n::Line SettingHelp(const settings_spec::SettingMeta& spec, const SettingText& caption,
                              std::string_view shortcut) {
    using namespace l10n;
    return Compose(paper::fLabel, [&](Sentence& t) {
        auto text = t(caption.tip);
        if (readout::standard) {
            if (caption.tip.text[0] == MapStepTip.text[0]) text = t(MapStepFeetTip);
            else if (!std::strcmp(spec.unit, "m") && spec.range.high > 0) {
                const auto feet = [](double m) { return settings_spec::FormatNum(readout::Length(m), 2); };
                text = t(SettingFeet, {feet(spec.range.low), feet(spec.range.high), text});
                if (!std::strcmp(spec.name, "off plane tolerance m"))
                    text = t(SettingDefaultFeet, {text, feet(settings_spec::Values{}.offPlaneToleranceM)});
            }
            else if (!std::strcmp(spec.unit, "km/h") && spec.range.high > 0)
                text = t(SettingMph, {settings_spec::FormatNum(readout::Speed(spec.range.high), 2), text});
        }
        if (spec.shortcut)
            text = t(SettingShortcut, {text, shortcut.empty() ? t(SlipUnbound) : shortcut});
        return text;
    });
}
inline l10n::Line ProfileStretchLabel(const std::string& name, bool edited) {
    if (edited) return l10n::Format(l10n::ProfileEdited, ImGui::GetFont(), {name});
    return {name, ImGui::GetFont()};
}

inline l10n::Line SettingChoice(const char* key, const char* value, bool preview = false) {
    using namespace l10n;
    auto* face = ImGui::GetFont();
    if (!std::strcmp(key, "volume units") && !std::strcmp(value, "auto"))
        return preview ? Format(MapAuto, face, {readout::standard ? "yd3" : "m3"}) : Format(MapAutomatic, face);
    if (!std::strcmp(key, "loader capture cm")) {
        if (!std::strcmp(value, "60.96")) return {readout::standard ? "2 ft" : "61 cm", face};
        if (!std::strcmp(value, "91.44")) return {readout::standard ? "3 ft" : "91 cm", face};
        return {std::string(value) + " cm", face};
    }
    if (!std::strcmp(key, "hold grade handover cm"))
        return !std::strcmp(value, "off") ? Format(MapOff, face) : Line{std::string(value) + " cm", face};
    if (!std::strcmp(key, "design vehicle"))
        for (const auto& msg : {LayerHaul, LayerDump, LayerLoader, LayerExcavator, LayerPickup, LayerDozer})
            if (!std::strcmp(value, msg.text[0])) return Format(msg, face);
    if (!std::strcmp(key, "hud corner"))
        for (const auto& msg : {MapTopLeft, MapTopRight, MapBottomLeft, MapBottomRight})
            if (!std::strcmp(value, msg.text[0])) return Format(msg, face);
    return {value, face};
}
// The displayed value is also part of the original button ID. Format it
// once, and translate only the prefix on the visible copy.
inline bool LocalValueTool(l10n::Message msg, const char* value, const char* tag, bool on,
                           float full, float* used, const char* minW = nullptr) {
    const std::string id = std::string(msg.text[0]) + value + tag;
    const auto label = l10n::Resolve(msg, paper::fBold, value);
    if (label.text == msg.text[0]) return Tool(id.c_str(), on, full, used, minW);
    const std::string caption = std::string(label.text) + value;
    return Tool(id.c_str(), on, full, used, minW, false, false, {caption.c_str(), label.font});
}
inline bool BarTool(const char* label, bool on, float full, float* used) {
    return Tool(label, on, full, used, nullptr, false, true);
}
// Keep evidence and control IDs in English. The original paper button handles
// English caps, including when the atlas cannot render a translation.
inline l10n::Label BarCaption(l10n::Message msg) {
    const auto label = l10n::Resolve(msg, paper::fBold);
    return label.text == msg.text[0] ? l10n::Label{} : label;
}
inline float BarWidth(l10n::Message msg) {
    const auto label = BarCaption(msg);
    if (!label.text) return CaptionWidth(msg.text[0]);
    paper::Font font(label.font, paper::kCaps);
    return std::floor(ImGui::CalcTextSize(label.text).x + 26 * paper::S());
}
inline bool LocalBar(const char* id, l10n::Message msg, bool on, float full, float* used) {
    // The visible English caption can change while the control keeps its original ID.
    auto caption = BarCaption(msg);
    char up[96];
    if (!caption.text) {
        paper::Upper(msg.text[0], up, sizeof up);
        caption = {up, paper::fBold};
    }
    return Tool(id, on, full, used, nullptr, false, true, caption);
}

inline l10n::Line HistoryHelp(bool redo, const char* step, std::string_view extraKey) {
    using namespace l10n;
    return Compose(paper::fLabel, [&](Sentence& t) {
        auto action = step ? t(redo ? HistoryRedo : HistoryUndo) : t(redo ? HistoryEmptyRedo : HistoryEmptyUndo);
        if (step && *step) action = t(HistoryAction, {action, HistoryLabel(t,step)});
        auto keys = redo ? t(HistoryRedoKeys) : std::string("Ctrl+Z");
        if (!extraKey.empty()) keys = t(HistoryOr, {extraKey, keys});
        return t(redo ? HistoryRedoTip : HistoryUndoTip, {action, keys});
    });
}
inline void HistoryTip(bool redo, const char* step, std::string_view extraKey) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    const auto tip = HistoryHelp(redo, step, extraKey);
    TipNow(tip.text.c_str(), false, tip.font);
}
// the last toolbar button was right-clicked: a cycling button steps back (left-click steps forward)
inline bool ToolBack() { return ImGui::IsItemHovered() && ImGui::IsMouseReleased(1); }
// a divider between toolbar buttons on one row
inline void ToolSep(float* used) {
    using namespace paper;
    if (*used <= 0) return;
    const float k = S(), sep = 12 * k, h = std::floor(26 * k);
    ImGui::SameLine(0, sep);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float x = std::floor(p.x - sep * 0.5f - 2 * k);
    ImGui::GetWindowDrawList()->AddLine(ImVec2(x, p.y + 3 * k), ImVec2(x, p.y + h - 3 * k), Col(kInk, 0.35f), Px(2));
    ImGui::Dummy(ImVec2(0, h));
    *used += sep;
}
// the toolbar's drop-down menus (File, Layers, Quantities, Draw, Ramp): a button that opens a paper popup under it;
// the popup stays open while its buttons are clicked (so toggles can be tried), a click outside or the button closes it
inline ImVec4& ToolMenuRect() { static ImVec4 r{}; return r; }
inline double& ToolMenuSeen() { static double t = -1; return t; }   // when a menu was last open (a click that closes one is not a map click)
inline bool BeginToolMenu(const char* label, const char* id, bool on, float full, float* used, float menuW,
                          bool rightAlign = false, l10n::Label caption = {}, bool fitHeight = false) {
    using namespace paper;
    const float k = S();
    static std::unordered_map<ImGuiID, double> seen;       // the button closes its own menu (the press outside already did)
    const ImGuiID pid = ImGui::GetID(id);
    const double now = ImGui::GetTime();
    const double ago = now - (seen.count(pid) ? seen[pid] : -1.0);
    const bool wasOpen = ago >= 0 && ago < 0.35;           // (a clock that went back: a new ImGui context, never)
    const bool clicked = Tool(label, on || ImGui::IsPopupOpen(id), full, used, nullptr, false, true, caption);
    if (clicked && !wasOpen) { commands::ownedPopup = 0; ImGui::OpenPopup(id); }
    else if (commands::Open(id,pid)) ImGui::OpenPopup(id);
    const ImVec2 r0 = ImGui::GetItemRectMin(), r1 = ImGui::GetItemRectMax();
    const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    const float dw = ImGui::GetIO().DisplaySize.x;
    const float winRight = wp.x + ws.x - ImGui::GetStyle().WindowPadding.x;
    if (rightAlign) {
        const float anchorR = std::max(0.0f, std::min(dw - 8 * k, winRight));
        ImGui::SetNextWindowPos(ImVec2(anchorR, r1.y + 2 * k), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    } else {
        ImGui::SetNextWindowPos(ImVec2(std::max(0.0f, std::min(r0.x, dw - menuW - 40 * k)), r1.y + 2 * k));
    }
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(kPaper));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(kInk));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, Px(2));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10 * k, 10 * k));
    if (fitHeight) {
        const float room = ImGui::GetIO().DisplaySize.y-r1.y-12*k;
        ImGui::SetNextWindowSizeConstraints({0,0},{FLT_MAX,std::max(90*k,room)});
    }
    if (ImGui::BeginPopup(id, ImGuiWindowFlags_NoNav)) {
        if (observing) observing->menu = id;
        seen[pid] = now; ToolMenuSeen() = now; ToolIndent() = 0;
        if (commands::Enter(id,pid)) ImGui::CloseCurrentPopup();
        return true; }
    ImGui::PopStyleVar(2); ImGui::PopStyleColor(2);
    return false;
}
inline void EndToolMenu() {
    if (commands::Leave()) ImGui::CloseCurrentPopup();
    const ImVec2 p = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
    ToolMenuRect() = ImVec4(p.x, p.y, p.x + s.x, p.y + s.y);
    ToolIndent() = 0; ImGui::EndPopup(); ImGui::PopStyleVar(2); ImGui::PopStyleColor(2); }

// Re-resolve the same stable identities as the edit tools. Neither changing the
// report scope nor closing it changes the selection, the design or the slip.
inline std::vector<selection::Found> ReportEndpoints(const MapInput& in, const MapState& st) {
    if (!in.design || st.multi.size() != 2) return {};
    auto pair = selection::Resolve(*in.design, st.multi);
    if (pair.size() != 2 || pair[0].feature != pair[1].feature) return {};
    const auto& road = in.design->f[pair[0].feature];
    if (road.pad || road.unlinked || road.closed) return {};
    return pair; // Resolve returns design order regardless of click order.
}

// Game stakes measure a fixed strip even when the drawn legs have custom widths.
// In S&D points the footprint already follows the road. Keep those views quiet.
inline l10n::Line RoadWidthNote(const MapInput& in, size_t feature = size_t(-1),
                                size_t first = 0, size_t last = size_t(-1)) {
    if (in.independent || !in.fromSticks || !in.design) return {};
    double low = INFINITY, high = 0;
    auto include = [&](double w) { low = std::min(low, w); high = std::max(high, w); };
    for (size_t i = 0; i < in.design->f.size(); ++i) {
        if (feature != size_t(-1) && i != feature) continue;
        const auto& road = in.design->f[i];
        const auto& pts = road.pts;
        if (road.pad || road.unlinked || pts.size() < 2) continue;
        // Width varies linearly between fitted knots. A section can end in
        // the middle of a taper or a curve, even on a nominally constant leg.
        if (in.banks && in.aligns) {
            const auto it = std::find_if(in.banks->begin(), in.banks->end(),
                [i](const auto& s) { return s.feature == i && !s.el.empty(); });
            if (it != in.banks->end() && size_t(it - in.banks->begin()) < in.aligns->size()) {
                double lo = it->roadStart, hi = it->roadEnd > 0 ? it->roadEnd : it->total;
                if (last != size_t(-1) && (first >= pts.size() || last >= pts.size() ||
                    !road_strip::SectionRange((*in.aligns)[it - in.banks->begin()], *it,
                                              pts[first].id, pts[last].id, lo, hi))) continue;
                include(bank::WidthAt(*it, lo, in.SurfaceWidth(*it)));
                include(bank::WidthAt(*it, hi, in.SurfaceWidth(*it)));
                for (const auto& knot : it->widths)
                    if (knot.first > lo && knot.first < hi) include(knot.second);
                continue;
            }
        }
        const double base = in.roadDefaultWidth ? in.roadDefaultWidth(road) : in.roadWidth;
        const size_t end = std::min(last, road.closed ? pts.size() : pts.size() - 1);
        for (size_t j = first; j < end; ++j) {
            const double w = in.segmentWidth
                ? in.segmentWidth(road.area, pts[j].id, pts[(j+1) % pts.size()].id, base) : base;
            include(w);
        }
    }
    if (low > high) return {};
    auto length = [](double m) { return PreviewNumber(readout::Length(m)); };
    const auto measured = length(2 * in.roadHalf), narrow = length(low), wide = length(high);
    if (narrow == measured && wide == measured) return {};
    const std::string unit = std::string(" ") + readout::Unit();
    return l10n::Format(l10n::QtyRoadWidths, paper::fLabel,
                        {measured + unit, (narrow == wide ? narrow : narrow + "-" + wide) + unit});
}

inline void EarthworkResults(const MapInput& in, bool section, const std::vector<selection::Found>& pair) {
    using namespace paper;
    using namespace l10n;
    if (!in.design || !in.design->Stakes()) { LocalPopupText(QtyReportEmpty); return; }
    if (in.volumesRunning) { LocalPopupText(QtyReportRunning); return; }
    if (in.volumesStale) { ShowLine(QtyReportStale, {}, true); return; }
    if (!in.volumesReady || !in.currentVolumes || !in.originalVolumes) {
        ShowLine(QtyReportRefresh, {}, true);
        return;
    }
    const auto& orig = *in.originalVolumes;
    const auto& now = *in.currentVolumes;
    vol::Totals o = orig.total, c = now.total;
    if (section) {
        if (pair.size() != 2) { ShowLine(QtyReportLostSection, {}, true); return; }
        const auto& a = pair.front();
        const auto& b = pair.back();
        ShowLine(QtyReportEndpoints, {selection::Name(*in.design,{a}), selection::Name(*in.design,{b}),
            in.design->f[a.feature].name}, true);
        if (!orig.Section(a.feature,a.point,b.point,&o) || !now.Section(a.feature,a.point,b.point,&c)) {
            ShowLine(QtyReportMissingEndpoints, {}, true);
            return;
        }
    }
    const double scale = in.survey.volScale;
    const char* unit = in.survey.volUnit.c_str();
    auto measured = [](const vol::Totals& t) { return t.cells > t.missing || t.slopeArea > 0; };
    auto coverage = [](const vol::Totals& t) { return VolumeCoverage{true,t.missing,t.missingBand,t.clipped}; };
    auto warn = [](const l10n::Line& line) {
        PanelNote(line.text.c_str(), ImGui::GetContentRegionAvail().x, kRed, line.font);
    };
    if (c.cells > c.missing) {
        Font title(fMonoBold,kSection);
        ShowLine(QtyReportSummary, {PreviewNumber(c.fill*scale, "%.1f") + " " + unit,
            PreviewNumber(c.fillTonnes, "%.1f") + " t", PreviewNumber(c.Completion(), "%.1f")}, true);
    } else warn(Format(QtyReportNoGround, fLabel));
    VolumeCoverageNotes(coverage(o),coverage(c),in.survey.slopeReach,true,warn);
    ShowLine(QtyReportDensity, {PreviewNumber(in.volumeDensity, "%.3g") + " t/m\xC2\xB3"}, true);
    const auto widths = section ? RoadWidthNote(in, pair.front().feature, pair.front().point, pair.back().point)
                                : RoadWidthNote(in);
    if (!widths.text.empty()) LocalWrappedText(widths);
    if (!in.syncQuantities.empty()) {
        const auto status = QuantityStatusLine(in.syncQuantities);
        PanelNote(status.text.c_str(), ImGui::GetContentRegionAvail().x, kMuted, status.font);
    }

    // Keep amount columns content-sized so the element name can wrap on narrow displays.
    Font body(fMono,kSmall);
    const float k = S();
    auto begin = [&](const char* id, Message first, bool showCompletion) {
        const int columns = showCompletion ? 6 : 5;
        if (!ImGui::BeginTable(id,columns,ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingFixedFit |
                               ImGuiTableFlags_RowBg)) return false;
        ImGui::TableSetupColumn(first.text[0],ImGuiTableColumnFlags_WidthStretch);
        for (const char* label : {"Cut","Fill","Cut (t)","Fill (t)"})
            ImGui::TableSetupColumn(label,ImGuiTableColumnFlags_WidthFixed);
        if (showCompletion) ImGui::TableSetupColumn("On grade %",ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableNextRow();
        Font head(fBold,kCaps);
        ImGui::TableNextColumn();
        ShowLine(first, {}, true);
        for (auto heading : {QtyReportCutVolume, QtyReportFillVolume}) {
            ImGui::TableNextColumn();
            ShowLine(heading, {unit});
        }
        for (auto heading : {QtyReportCutMass, QtyReportFillMass}) {
            ImGui::TableNextColumn();
            ShowLine(heading, {"t"});
        }
        if (showCompletion) {
            ImGui::TableNextColumn();
            LocalPopupText(QtyReportOnGrade);
        }
        return true;
    };
    auto row = [&](const Line& name, const vol::Totals& t) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushFont(name.font, 0);
        ImGui::TextWrapped("%s", name.text.c_str());
        ImGui::PopFont();
        for (double value : {t.cut*scale,t.fill*scale,t.cutTonnes,t.fillTonnes}) {
            ImGui::TableNextColumn();
            if (measured(t)) ImGui::Text("%.1f",value);
            else ImGui::TextUnformatted("--");
        }
    };
    ImGui::Dummy(ImVec2(0,3*k));
    if (begin("##earthTotals", QtyReportGrade, false)) {
        row(Format(QtyReportOriginal, ImGui::GetFont()), o);
        row(Format(QtyReportRemaining, ImGui::GetFont()), c);
        ImGui::EndTable();
    }
    if (measured(c)) {
        if (std::abs(c.NetTonnes()) < .05) ShowLine(QtyReportBalanced, {"0.05 t"});
        else ShowLine(c.Net()<0 ? QtyReportBringIn : QtyReportHaulAway,
            {PreviewNumber(std::abs(c.NetTonnes()), "%.1f") + " t"});
    }
    if (!section && !now.f.empty()) {
        ImGui::Dummy(ImVec2(0,4*k));
        if (begin("##earthFeatures", QtyReportElements, true)) {
            for (size_t i=0; i<now.f.size(); ++i) {
                const auto& t = now.f[i];
                std::string label = t.name;
                if (i < in.design->f.size()) {
                    const auto& ft = in.design->f[i];
                    if (ft.elementId) label = ft.Code() + "  " + ft.name;
                    else if (ft.area>=0 && ft.area<8 && in.names[ft.area] && *in.names[ft.area])
                        label = design_names::Title(t.name.c_str(),in.names[ft.area]);
                }
                if (t.missing || t.missingBand || t.clipped) label += " *";
                row({std::move(label), ImGui::GetFont()}, t);
                ImGui::TableNextColumn();
                if (t.cells > t.missing) ImGui::Text("%.1f%%",t.Completion());
                else ImGui::TextUnformatted("--");
            }
            ImGui::EndTable();
        }
        if (c.missing || c.missingBand || c.clipped) ShowLine(QtyReportIncomplete, {}, true);
    }
}

inline void EarthworkReport(MapState& st, const MapInput& in, bool open) {
    using namespace paper;
    using namespace l10n;
    if (!open && !st.reportOpen) return;
    const auto pair = ReportEndpoints(in,st);
    if (open) {
        st.reportOpen = true;
        st.reportSection = !pair.empty();
        if (!in.volumesOn && in.design && in.design->Stakes()) st.refreshVolumes = st.refreshExplicit = true;
        ImGui::SetNextWindowCollapsed(false);
        ImGui::SetNextWindowFocus();
    }
    // A normal window lets the canvas keep handling clicks, panning and zoom.
    const auto display = ImGui::GetIO().DisplaySize;
    const float k = S(), width = std::min(740*k,display.x*.94f);
    ImGui::SetNextWindowPos(ImVec2(display.x*.5f,display.y*.22f),ImGuiCond_FirstUseEver,ImVec2(.5f,0));
    ImGui::SetNextWindowSizeConstraints(ImVec2(width,0),ImVec2(width,display.y*.75f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,kPaper);
    ImGui::PushStyleColor(ImGuiCol_Border,kInk);
    ImGui::PushStyleColor(ImGuiCol_TitleBg,kPaper);
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive,kPaper);
    ImGui::PushStyleColor(ImGuiCol_TitleBgCollapsed,kPaper);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,Px(2));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16*k,14*k));
    const auto caption = Resolve(QtyReport, fBold);
    const std::string label = std::string(caption.text) + "###earthworkReport";
    Font title(caption.font,kLabel);
    const bool expanded = ImGui::Begin(label.c_str(), &st.reportOpen,
        ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    KeepOnScreen();
    if (expanded) {
        Font body(fLabel,kLabel);
        float used=0;
        const float full = ImGui::GetContentRegionAvail().x;
        if (commands::Hit("report whole project", LocalTool("Whole project", QtyReportProject, !st.reportSection, full, &used))) st.reportSection=false;
        ImGui::BeginDisabled(pair.empty());
        if (commands::Hit("report road section", LocalTool("Road section", QtyReportSection, st.reportSection, full, &used))) st.reportSection=true;
        ImGui::EndDisabled();
        ImGui::BeginDisabled(in.volumesRunning);
        if (commands::Hit("report refresh", LocalTool("Refresh quantities", QtyRefresh, false, full, &used))) st.refreshVolumes = st.refreshExplicit = true;
        ImGui::EndDisabled();
        if (commands::Hit("report close", LocalTool("Close", FileClose, false, full, &used))) st.reportOpen = false;
        if (pair.empty()) ShowLine(QtyReportSelect, {"Ctrl"}, true);
        ImGui::Separator();
        EarthworkResults(in,st.reportSection,pair);
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(5);
}

// starts a group: on a new row, or after the last group on this row (with a divider) when the label and its
// first button (fitW wide) still fit
inline void ToolGroup(const char* label, float full, float* used, bool newRow, float fitW = 0, ImFont* face = paper::fBold) {
    using namespace paper;
    const float k = S(), h = std::floor(26 * k), lw = ToolLabelW(), sep = 18 * k;
    ToolIndent() = 0;
    if (*used > 0 && !newRow && *used + sep + lw + fitW <= full) {
        ImGui::SameLine(0, sep);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float x = std::floor(p.x - sep * 0.5f);
        ImGui::GetWindowDrawList()->AddLine(ImVec2(x, p.y + 3 * k), ImVec2(x, p.y + h - 3 * k), Col(kInk, 0.35f), Px(2));
        *used += sep + lw;
    } else {
        if (*used > 0) ImGui::Dummy(ImVec2(0, 2 * k));    // a little air between rows of groups
        *used = lw;
    }
    const ImVec2 p = ImGui::GetCursorScreenPos();
    {
        Font f(face, kCaps);
        const ImVec2 ts = ImGui::CalcTextSize(label);
        ImGui::GetWindowDrawList()->AddText(ImVec2(p.x, p.y + std::floor((h - ts.y) * 0.5f)), kMuted, label);
    }
    ImGui::Dummy(ImVec2(lw - 5 * k, h));                  // Tool's own 5 px gap makes up the rest
    ToolIndent() = lw;                                     // buttons that wrap line up past the label column
}

// a scrolling region on the paper (no background of its own): as tall as its content, up to maxH
inline void BeginSlip(const char* id, float maxH) {
    using namespace paper;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.35f)));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.55f)));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.75f)));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, maxH));
    ImGui::BeginChild(id, ImVec2(0, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoNav);
}
inline void EndSlip() { ImGui::EndChild(); ImGui::PopStyleColor(5); }

inline const char* CutFill(double d, char* out, size_t n) {      // d = ground - design
    if (std::fabs(d) < 0.03) snprintf(out, n, "ON GRADE");
    else snprintf(out, n, "%s %.2f", d > 0 ? "CUT" : "FILL", readout::Length(std::fabs(d)));
    return out;
}

// ------------------------------------------------------------------ design vehicle, grade bands (turn.h)

inline const turn::Vehicle& VehicleOf(const MapInput& in) { return in.vehicle ? *in.vehicle : turn::kPreset[0]; }
// a grade band's colour on the paper (dark enough to read) and in the world (light, on the game's picture)
inline ImU32 BandCol(turn::Band b) {
    return b == turn::Works ? IM_COL32(40, 130, 55, 255) : b == turn::Risky ? IM_COL32(215, 130, 10, 255) : IM_COL32(178, 59, 40, 255);
}
inline ImU32 BandColWorld(turn::Band b) {
    return b == turn::Works ? IM_COL32(150, 235, 150, 255) : b == turn::Risky ? IM_COL32(255, 195, 70, 255) : IM_COL32(255, 110, 95, 255);
}
// ------------------------------------------------------------------ swept path (vehicle_library.h, swept_path.h)

inline const rig::Library& VehiclesOf(const MapInput& in) { static const rig::Library stock; return in.vehicles ? *in.vehicles : stock; }
inline void StartSweep(MapState& st) {
    if (st.vehicle && st.sweep) return;
    st.vehicle = st.sweep = true;
    st.flipRoute = st.vPinned = false;
    st.vFree = 0;
    st.vAngle = std::numeric_limits<double>::quiet_NaN();
}
inline void AskVehicle(MapState& st, std::string key, int step = 0) {
    MapEvent e{MapEvent::Vehicle}; e.name = std::move(key); e.area = step; st.events.push_back(std::move(e));
}
inline void AskScan(MapState& st, bool current = false) {
    MapEvent e{MapEvent::ScanVehicles}; e.area = current; st.events.push_back(std::move(e));
}
inline std::string VehicleLabel(const rig::Library& lib, const rig::Vehicle& v) {
    const bool twin = std::any_of(lib.all.begin(), lib.all.end(), [&](const auto& o) { return &o != &v && o.name == v.name; });
    return v.name + (twin ? " (" + v.source + ")" : "") + (v.onSite ? " *" : "");
}
// The design vehicle's name as a list or button shows it.
inline l10n::Line VehicleLine(const MapInput& in, ImFont* face) {
    if (const auto* v = ScannedVehicle(in)) return {VehicleLabel(VehiclesOf(in), *v), face};
    return l10n::Compose(face, [&](l10n::Sentence& tr) { return VehicleCaption(tr, VehicleOf(in)); });
}
// Every vehicle that drives. Trailers and those without sizes stay out. True when one was picked.
inline bool VehicleRows(MapState& st, const MapInput& in) {
    const auto& lib = VehiclesOf(in);
    const auto* mod = ScannedVehicle(in);
    const auto now = mod ? rig::Key(*mod) : std::string(turn::kPreset[std::max(0, turn::Find(VehicleOf(in).name))].name);
    if (ImGui::IsWindowAppearing() && !lib.scanned) AskScan(st);
    bool picked = false;
    for (const auto& v : lib.all) {
        if (!rig::Drives(v)) continue;
        const auto key = rig::Key(v);
        const auto id = VehicleLabel(lib, v) + "##vt." + v.id;
        const auto line = l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& tr) {
            if (!v.stock) return VehicleLabel(lib, v);
            turn::Vehicle stock; stock.name = v.name.c_str();
            return VehicleCaption(tr, stock) + (v.onSite ? " *" : "");
        });
        if (commands::Target("vehicles select row", v.stock ? ReadingSelectable(id.c_str(), line, key == now)
                                                            : ImGui::Selectable(id.c_str(), key == now))) {
            picked = true;
            AskVehicle(st, key);
        }
        if (key == now) ImGui::SetItemDefaultFocus();
        Tip((v.source + (v.onSite ? ". On this site. " : ". ") + v.note).c_str());
    }
    return picked;
}

struct RigChoice { rig::Vehicle tow; const rig::Vehicle* trailer = nullptr; };
// The design vehicle and the picked trailer as the library knows them now. A rescan can remove or refuse a trailer.
// That choice goes back to none and says so, so an outdated size is never drawn.
inline RigChoice ChosenRig(MapState& st, const MapInput& in) {
    const auto& lib = VehiclesOf(in);
    if (st.rigUse != lib.useSeq) {                         // Use current
        st.rigUse = lib.useSeq;
        st.rigNotice.clear();
        if (!st.vehicle) StartSweep(st);
    }
    RigChoice c;
    const auto* tow = ScannedVehicle(in);
    c.tow = tow ? *tow : rig::FromPreset(VehicleOf(in));
    if (!st.rigTrailer.empty()) {
        const auto* t = lib.Find(st.rigTrailer);
        if (t && rig::Coupling(c.tow, *t)) c.trailer = t;
        else {
            if (!st.rigNotice.empty()) st.rigNotice += " ";
            st.rigNotice += !t ? st.rigTrailer + " is no longer loaded." : !t->problem.empty() ? t->name + " can no longer be measured."
                                                                        : t->name + " does not hitch to " + c.tow.name + ".";
            st.rigNotice += " Showing no trailer.";
            st.rigTrailer.clear();
        }
    }
    return c;
}

// Pointers in the hit are good for this frame only. Use the drawn curves instead of cutting across their PIs.
struct RigRoad {
    rig::Hit hit;
    const bank::Surface* surface = nullptr;              // the road's own widths by station
    const stake::Feature* feature = nullptr;
};
inline RigRoad FindRigRoad(const MapInput& in, const MapState& st, rig::Point cursor) {
    RigRoad out;
    std::vector<size_t> curved;
    if (in.aligns) for (size_t i = 0; i < in.aligns->size(); ++i) {
        const auto& al = (*in.aligns)[i];
        if (al.path.size() < 2) continue;
        curved.push_back(al.feature);
        if (st.mapHide.Has(al.area)) continue;
        rig::Nearest(out.hit, cursor, al.path, al.closed, 6);
        if (out.hit.road != &al.path) continue;
        out.surface = in.banks && i < in.banks->size() && !(*in.banks)[i].el.empty() ? &(*in.banks)[i] : nullptr;
        out.feature = in.design && al.feature < in.design->f.size() ? &in.design->f[al.feature] : nullptr;
    }
    if (in.design) for (size_t f = 0; f < in.design->f.size(); ++f) {
        const auto& ft = in.design->f[f];
        if (ft.pad || ft.unlinked || st.mapHide.Has(ft.area) ||
            std::find(curved.begin(), curved.end(), f) != curved.end()) continue;
        rig::Nearest(out.hit, cursor, ft.pts, ft.closed, 6);
        if (out.hit.road == &ft.pts) { out.surface = nullptr; out.feature = &ft; }
    }
    return out;
}
// The road's full design width beside a point on its line, as its drawn edges and Properties have it.
inline double RigRoadWidth(const MapInput& in, const RigRoad& r, rig::Point at) {
    bank::Where w;
    if (r.surface && bank::Locate(*r.surface, at.x, at.z, &w)) return bank::WidthAt(*r.surface, w.s, in.SurfaceWidth(*r.surface));
    if (!r.feature) return in.roadWidth;
    const double whole = in.roadDefaultWidth ? in.roadDefaultWidth(*r.feature) : in.roadWidth;
    rig::Hit leg;
    rig::Nearest(leg, at, r.feature->pts, r.feature->closed, 1e9);
    if (!leg.road || !in.segmentWidth) return whole;
    const auto& p = r.feature->pts;
    return in.segmentWidth(r.feature->area, p[leg.segment].id, p[(leg.segment + 1) % p.size()].id, whole);
}

struct RigReadout {
    ImVec2 nose{};
    std::vector<std::pair<ImU32, std::string>> lines;
};

inline void DrawRigReadout(ImDrawList* dl, const MapState& st, RigReadout& readout,
                           float k, std::vector<ImVec4>& taken) {
    if (readout.lines.empty()) return;
    paper::Font font(paper::fMonoBold, paper::kSmall);
    const auto a = st.canvasMin, b = st.canvasMax;
    const auto panel = st.panelRect;
    auto width = [](const std::string& text) { return ImGui::CalcTextSize(text.c_str()).x; };
    auto measure = [&](const auto& lines) {
        ImVec2 size(0, 18 * k * lines.size());
        for (const auto& line : lines) size.x = std::max(size.x, width(line.second));
        return size;
    };
    auto place = [&](ImVec2 size) {
        return DraftLabelOrigin(readout.nose, size, a, b, panel, k, {}, st.legendBounds, st.scaleRect);
    };
    auto coversPanel = [&](ImVec2 at, ImVec2 size) {
        return panel.z > panel.x && panel.w > panel.y &&
            at.x < panel.z && at.x + size.x > panel.x &&
            at.y < panel.w && at.y + size.y > panel.y;
    };
    const ImVec2 size = measure(readout.lines);
    ImVec2 at = place(size);
    // A floating palette can leave room on either side only after wrapping.
    const float side = std::max(panel.x - a.x, b.x - panel.z) - 10 * k;
    if (coversPanel(at, size) && side > 0 && side < size.x) {
        std::vector<std::pair<ImU32, std::string>> wrapped;
        for (const auto& [ink, text] : readout.lines)
            for (auto& line : wordwrap::BreakLines(text, side, width))
                wrapped.emplace_back(ink, std::move(line));
        const ImVec2 wrappedSize = measure(wrapped);
        const ImVec2 wrappedAt = place(wrappedSize);
        if (wrappedSize.x <= side && wrappedSize.y <= b.y - a.y - 10 * k &&
            !coversPanel(wrappedAt, wrappedSize)) {
            readout.lines.swap(wrapped);
            at = wrappedAt;
        }
    }
    for (const auto& [ink, text] : readout.lines) {
        Tag(dl, at, ink, text.c_str(), taken, true);
        at.y += 18 * k;
    }
}

inline void DrawRig(ImDrawList* dl, const Proj& P, const MapInput& in, MapState& st,
                    rig::Point cursor, RigReadout& readout) {
    using namespace paper;
    using rig::Point;
    const auto choice = ChosenRig(st, in);
    const auto r = rig::Combine(choice.tow, choice.trailer);
    if (!r.Ok()) return;
    const bool manual = std::isfinite(st.vAngle);
    const auto road = manual ? RigRoad{} : FindRigRoad(in, st, cursor);
    const auto trace = rig::Simulate(r, road.hit, st.flipRoute);
    const bool moving = !trace.samples.empty();
    rig::Pose pose{cursor};
    pose.h.fill(manual ? st.vAngle : st.vFree + (st.flipRoute ? turn::kPi : 0.));
    if (moving) pose = trace.samples[trace.here].pose;
    st.vShown = pose.h[0];
    constexpr ImU32 cab = IM_COL32(15, 68, 155, 255), deck = IM_COL32(159, 68, 8, 255);
    const size_t rear = r.sec.size() - 1;
    auto screen = [&](Point p) { return P(p.x, p.z); };

    // The ground every outline passes over, against the design road's edges.
    double here = 0, worst = 1e9;
    struct Edge { ImVec2 a, b; bool out; };
    std::vector<Edge> edges;
    if (moving) {
        const auto flags = dl->Flags;
        dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;   // soft quad borders would show as stripes across the band
        const auto* at = trace.Here();
        const rig::Room* prev = nullptr;
        bool outL = false, outR = false;
        for (const auto& m : trace.room) {
            const double half = RigRoadWidth(in, road, m.at) / 2, left = half - m.left, right = half - m.right;
            worst = std::min({worst, left, right});
            if (&m == at) here = std::min(left, right);
            if (prev) {
                const Point a = prev->at - prev->side * prev->left, b = prev->at + prev->side * prev->right;
                const Point c = m.at + m.side * m.right, d = m.at - m.side * m.left;
                const ImVec2 q[] = {screen(a), screen(b), screen(c), screen(d)};
                dl->AddQuadFilled(q[0], q[1], q[2], q[3], Col(cab, .13f));
                edges.push_back({q[0], q[3], outL || left < -.005});
                edges.push_back({q[1], q[2], outR || right < -.005});
            }
            outL = left < -.005; outR = right < -.005;
            prev = &m;
        }
        dl->Flags = flags;
        for (size_t i = trace.first + 1; i <= trace.last; ++i) {
            const auto &a = trace.samples[i-1], &b = trace.samples[i];
            const bool warn = b.overLock || b.folded;
            dl->AddLine(screen(a.pose.front), screen(b.pose.front), warn ? kRed : cab, Px(2));
            const auto& s = r.sec[rear];
            for (double side : {-s.tyre, s.tyre})
                dl->AddLine(screen(rig::On(r, a.pose, rear, {s.axle, side})), screen(rig::On(r, b.pose, rear, {s.axle, side})),
                            warn ? kRed : deck, Px(1.6f));
        }
        for (const auto& e : edges) dl->AddLine(e.a, e.b, e.out ? kRed : Col(cab, .7f), Px(e.out ? 2.2f : 1.2f));   // over the tyre tracks
    }
    for (size_t i = 0; i <= rear; ++i) {
        const auto& s = r.sec[i];
        const ImU32 ink = i < r.tow ? cab : deck;
        std::vector<ImVec2> q;
        for (auto p : s.hull) q.push_back(screen(rig::On(r, pose, i, p)));
        dl->AddConvexPolyFilled(q.data(), int(q.size()), Col(ink, 0.32f));
        dl->AddPolyline(q.data(), int(q.size()), IM_COL32_WHITE, ImDrawFlags_Closed, Px(3.6f));
        dl->AddPolyline(q.data(), int(q.size()), ink, ImDrawFlags_Closed, Px(1.8f));
        for (double x : s.axles)
            dl->AddLine(screen(rig::On(r, pose, i, {x, -s.tyre})), screen(rig::On(r, pose, i, {x, s.tyre})), ink, Px(1.5f));
    }
    for (size_t i = 1; i <= rear; ++i) {                 // hitches and frame hinges
        const auto c = screen(rig::Pivot(r, pose, i));
        dl->AddCircleFilled(c, Px(4), IM_COL32_WHITE);
        dl->AddCircleFilled(c, Px(2.7f), kInk);
    }
    const double nose = r.sec[0].Front();
    dl->AddTriangleFilled(screen(rig::On(r, pose, 0, {nose + 1.5, 0})), screen(rig::On(r, pose, 0, {nose, 1})),
                          screen(rig::On(r, pose, 0, {nose, -1})), cab);

    readout.nose = screen(pose.front);
    auto label = [&](ImU32 ink, std::string text) { readout.lines.emplace_back(ink, std::move(text)); };
    const char* unit = readout::Unit();
    char t[200];
    label(cab, rig::ShortName(choice.tow.name) + (st.vPinned ? "  (pinned)" : ""));
    if (choice.trailer) label(deck, "+ " + rig::ShortName(choice.trailer->name));
    snprintf(t, sizeof t, "%.1f x %.1f %s", readout::Length(rig::Length(r)), readout::Length(rig::Width(r)), unit);
    label(cab, t);
    if (!moving) {
        label(kMuted, manual ? "Turned by hand, drawn straight" : "Move near a road to see the turn");
        return;
    }
    // Only the angle that matters most: the hitch, else the vehicle's own frame hinge.
    const size_t joint = r.tow < r.sec.size() ? r.tow : r.steer == rig::Steer::Hinge && rear ? 1 : 0;
    std::string turnText;
    if (joint) {
        snprintf(t, sizeof t, "%s %.0f deg  |  ", joint == r.tow ? "hitch" : "frame hinge",
                 std::fabs(rig::Delta(pose.h[joint-1], pose.h[joint])) / rig::kDeg);
        turnText = t;
    }
    if (std::fabs(trace.cutIn) < .05) snprintf(t, sizeof t, "rear axles on the line");
    else snprintf(t, sizeof t, "rear axles %.1f %s %s of the line", readout::Length(std::fabs(trace.cutIn)), unit, trace.cutIn < 0 ? "left" : "right");
    label(deck, turnText + t);
    auto clearance = [&](const char* where, double v) {
        snprintf(t, sizeof t, v < -.005 ? "%s: %.1f %s past the road edge" : "%s: %.1f %s to the road edge", where, readout::Length(std::fabs(v)), unit);
        label(v < -.005 ? kRed : cab, t);
    };
    if (const auto* at = trace.Here()) {
        snprintf(t, sizeof t, "uses %.1f %s left, %.1f right", readout::Length(at->left), unit, readout::Length(at->right));
        label(cab, t);
        clearance("here", here);
        if (worst < here - .05) clearance("tightest shown", worst);
    }
    if (trace.folded) label(kRed, "Trailer folds past its limit - path unreliable");
    if (trace.overLock) label(kRed, "Bend is past the steering limit - path unreliable");
}

// The list of vehicles and trailers: pick, rescan, or take the one you sit in. The vehicle is the design vehicle, so
// bend checks follow it. It never touches the design.
inline void DrawVehiclePanel(MapState& st, const MapInput& in) {
    using namespace paper;
    const float k = S(), h = std::floor(24 * k), gap = 5 * k, full = ImGui::GetContentRegionAvail().x;
    auto choice = ChosenRig(st, in);
    const auto& lib = VehiclesOf(in);
    auto name = [&](const rig::Vehicle& v) { return VehicleLabel(lib, v); };
    const float actions = CaptionWidth("Rescan") + CaptionWidth("Use current") + CaptionWidth("Close") + 2 * gap;
    const bool wide = full >= 490 * k + actions + 2 * gap;
    const bool pair = full >= 490 * k;
    const float field = wide ? (full - actions - 2 * gap) / 2 : pair ? (full - gap) / 2 : full;
    ImGui::PushStyleColor(ImGuiCol_PopupBg, kPaper);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Col(kInk, 0.10f));
    ImGui::PushStyleColor(ImGuiCol_Header, Col(kInk, 0.18f));
    auto picker = [&](bool trailer) {
        const bool noHitch = trailer && choice.tow.hitches.empty();
        const auto label = l10n::Resolve(trailer ? l10n::RigTrailer : l10n::LayerVehicle, fBold);
        { Font f(label.font, kCaps); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(label.text); }
        const float labelW = ImGui::GetItemRectSize().x;
        ImGui::SameLine(0, gap);
        const auto fallback = !trailer ? VehicleLine(in, ImGui::GetFont()) : l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& tr) {
            return tr(noHitch ? l10n::RigNoHitch : l10n::RigNoTrailer);
        });
        const auto* current = !trailer ? ScannedVehicle(in) : st.rigTrailer.empty() ? nullptr : lib.Find(st.rigTrailer);
        const std::string visible = current ? name(*current) : fallback.text;
        ImGui::SetNextItemWidth(std::max(field - labelW - gap, 50 * k));
        if (noHitch) ImGui::BeginDisabled();
        ImGui::PushFont(current ? ImGui::GetFont() : fallback.font, 0);
        const bool opened = ImGui::BeginCombo(trailer ? "##rigTrailer" : "##rigTow", visible.c_str(), ImGuiComboFlags_HeightLarge);
        ImGui::PopFont();
        if (noHitch) ImGui::EndDisabled();
        if (!opened) {
            if (noHitch) Tip("No hitch position is known for this vehicle.");
            else if (current) Tip((visible + " - " + current->source + " " + current->note).c_str());
            return;
        }
        if (!trailer) {
            if (VehicleRows(st, in)) {
                st.rigNotice.clear();
                if (!st.vehicle) StartSweep(st);         // show the pick; a footprint already up stays a footprint
            }
            ImGui::EndCombo();
            return;
        }
        auto choose = [&](const std::string& id) {
            st.rigTrailer = id;
            st.rigNotice.clear();
            StartSweep(st);
        };
        if (commands::Target("vehicles fallback", ReadingSelectable("No trailer##vr.", fallback, st.rigTrailer.empty()))) choose("");
        if (st.rigTrailer.empty()) ImGui::SetItemDefaultFocus();
        for (const auto& v : lib.all) {
            if (!rig::Coupling(choice.tow, v)) continue;
            const bool selected = st.rigTrailer == v.id;
            const auto row = name(v) + "##vr." + v.id;
            if (commands::Target("vehicles select row", ImGui::Selectable(row.c_str(), selected))) choose(v.id);
            if (selected) ImGui::SetItemDefaultFocus();
            Tip((v.source + (v.onSite ? ". On this site. " : ". ") + v.note).c_str());
        }
        ImGui::EndCombo();
    };
    picker(false);
    if (pair) ImGui::SameLine(0, gap);
    picker(true);
    ImGui::PopStyleColor(3);
    if (wide) ImGui::SameLine(0, gap);
    if (commands::Hit("vehicles rescan", CaptionButton("Rescan##vehscan", ImVec2(0, 0), false, kCaps, h))) AskScan(st);
    Tip("Read the vehicle and trailer mods this game has loaded again. Updated mods replace their old sizes and removed ones leave the list.");
    ImGui::SameLine(0, gap);
    if (commands::Hit("vehicles use current", CaptionButton("Use current##vehuse", ImVec2(0, 0), false, kCaps, h))) AskScan(st, true);
    Tip("Rescan and select your current vehicle. Choose its trailer separately.");
    ImGui::SameLine(0, gap);
    if (commands::Hit("vehicles close", CaptionButton("Close##vehcls", ImVec2(0, 0), false, kCaps, h))) st.vehiclesOpen = false;
    PanelNote(lib.notice.empty() ? "Stock sizes. Choose Rescan to add the vehicle mods this game has loaded." : lib.notice.c_str(), full);
    if (!in.vehicleNotice.empty()) PanelNote(in.vehicleNotice.c_str(), full, kRed);
    if (!st.rigNotice.empty()) PanelNote(st.rigNotice.c_str(), full, kRed);

    if (const auto r = rig::Combine(choice.tow, choice.trailer); r.Ok()) {
        char t[200];
        snprintf(t, sizeof t, "Straight length %.1f %s, width %.1f %s.", readout::Length(rig::Length(r)), readout::Unit(), readout::Length(rig::Width(r)), readout::Unit());
        std::string line = choice.tow.name + (choice.trailer ? " + " + choice.trailer->name : "") + ". " + t;
        if (const double m = rig::MinRadius(choice.tow); m > 0) {
            snprintf(t, sizeof t, " R min %.1f %s.", readout::Length(m), readout::Unit());
            line += t;
        }
        if (choice.tow.steer == rig::Steer::Tracks) line += " Turns on the spot.";
        if (!choice.tow.note.empty()) line += " " + choice.tow.note;
        if (choice.trailer && !choice.trailer->note.empty()) line += " " + choice.trailer->note;
        PanelNote(line.c_str(), full, kInk);
    }
    if (std::any_of(lib.all.begin(), lib.all.end(), [](const auto& v) { return v.onSite; }))
        PanelNote("* on this site at the last scan", full);
    if (std::any_of(lib.all.begin(), lib.all.end(), [](const auto& v) { return !v.problem.empty(); }) &&
        ImGui::CollapsingHeader(l10n::Display("Not available##rigProblems", true).get())) {
        BeginSlip("##vehicles", std::floor(72 * k));
        for (const auto& v : lib.all) if (!v.problem.empty())
            PanelNote((name(v) + ": " + v.problem).c_str(), ImGui::GetContentRegionAvail().x);
        EndSlip();
    }
    Rule();
}

// the direction (unit dx, dz) of the road line nearest (x, z) within `within` m: a curve's path where the road has
// one, else the legs between its sticks. false: no road that near.
inline bool NearestRoadDir(const MapInput& in, double x, double z, double within, double* dx, double* dz) {
    double best = within * within; bool got = false;
    auto seg = [&](double ax, double az, double bx, double bz) {
        const double ux = bx - ax, uz = bz - az, l2 = ux * ux + uz * uz;
        if (!(l2 > 1e-6)) return;
        const double t = std::clamp(((x - ax) * ux + (z - az) * uz) / l2, 0.0, 1.0);
        const double px = ax + ux * t - x, pz = az + uz * t - z, d2 = px * px + pz * pz;
        if (d2 < best) { best = d2; const double l = std::sqrt(l2); *dx = ux / l; *dz = uz / l; got = true; }
    };
    std::vector<size_t> curved;
    if (in.aligns) for (auto& al : *in.aligns) {
        if (al.path.size() < 2) continue;
        curved.push_back(al.feature);
        for (size_t i = 0; i + 1 < al.path.size(); i++) seg(al.path[i].x, al.path[i].z, al.path[i + 1].x, al.path[i + 1].z);
    }
    if (in.design) for (size_t f = 0; f < in.design->f.size(); f++) {
        const stake::Feature& ft = in.design->f[f];
        if (ft.pad || std::find(curved.begin(), curved.end(), f) != curved.end()) continue;
        for (size_t i = 0; i + 1 < ft.pts.size(); i++) seg(ft.pts[i].x, ft.pts[i].z, ft.pts[i + 1].x, ft.pts[i + 1].z);
        if (ft.closed && ft.pts.size() > 2) seg(ft.pts.back().x, ft.pts.back().z, ft.pts.front().x, ft.pts.front().z);
    }
    return got;
}

// ------------------------------------------------------------------ the window

// the ramp range (MapState::ramp): its road in the design given to Draw (null: none), and a marked stick's name ("G3")
inline constexpr ImU32 kRampMark = IM_COL32(215, 110, 0, 255);
inline const stake::Feature* RampRoad(const MapInput& in, const ramp::Mark& m) {
    if (!in.design || m.area < 0) return nullptr;
    const uint32_t want = m.from ? m.from : m.to;
    if (want) {
        for (auto& ft : in.design->f)
            if (ft.area == m.area && !ft.pad && !ft.unlinked && ramp::Find(ft.pts, want) >= 0) return &ft;
        return nullptr;
    }
    for (auto& ft : in.design->f) if (ft.area == m.area && !ft.pad && !ft.unlinked) return &ft;
    return nullptr;
}
inline std::string RampName(const stake::Feature* f, uint32_t id) {
    const long i = f ? ramp::Find(f->pts, id) : -1;
    if (i < 0) return "?";
    if (f->elementId) return f->Code() + " #" + std::to_string(i+1);
    char tag; FeatureCol(f->name, &tag);
    char t[24]; snprintf(t, sizeof t, "%c%d", tag, f->pts[size_t(i)].n ? f->pts[size_t(i)].n : int(i) + 1);
    return t;
}

// The dashes of p-q that fall inside the rectangle a-b, each as emit(from, to); returns how many. `start` is how far
// along the dash pattern p sits (a path dashed across several segments). The line is clipped first, so a long edge at
// high zoom costs only its visible dashes, and the dashes stay put in the world as the view pans.
template <class F> inline int DashSpans(ImVec2 p, ImVec2 q, float dash, float gap, float start, ImVec2 a, ImVec2 b, F&& emit) {
    const float dx = q.x - p.x, dy = q.y - p.y, len = std::sqrt(dx * dx + dy * dy);
    if (!(len > 0.5f) || !(dash > 0.1f) || !(gap >= 0) || !std::isfinite(len)) return 0;
    ImVec2 c = p, d = q;
    if (!ClipEdge(c, d, a, b)) return 0;
    const float ux = dx / len, uy = dy / len, period = dash + gap;
    const float t0 = std::hypot(c.x - p.x, c.y - p.y), t1 = std::hypot(d.x - p.x, d.y - p.y);
    int n = 0;
    for (float t = std::floor((start + t0) / period) * period - start; t < t1; t += period) {
        const float s = std::max(t, t0), e = std::min(t + dash, t1);
        if (e > s) { emit(ImVec2(p.x + ux * s, p.y + uy * s), ImVec2(p.x + ux * e, p.y + uy * e)); n++; }
    }
    return n;
}
// a dashed line (the marked ramp: not applied yet), cut to the draw list's clip rectangle (the map's draw area)
inline void Dashed(ImDrawList* dl, ImVec2 p, ImVec2 q, ImU32 col, float w, float dash, float gap) {
    ImVec2 a(-1e30f, -1e30f), b(1e30f, 1e30f);
    if (dl->_ClipRectStack.Size) { a = dl->GetClipRectMin(); b = dl->GetClipRectMax(); a.x -= w; a.y -= w; b.x += w; b.y += w; }
    DashSpans(p, q, dash, gap, 0, a, b, [&](ImVec2 u, ImVec2 v) { dl->AddLine(u, v, col, w); });
}
inline void CheckMark(ImDrawList* dl, ImVec2 c, float r, ImU32 col, float w) {      // a tick
    dl->AddLine(ImVec2(c.x - r * 0.9f, c.y), ImVec2(c.x - r * 0.25f, c.y + r * 0.7f), col, w);
    dl->AddLine(ImVec2(c.x - r * 0.25f, c.y + r * 0.7f), ImVec2(c.x + r, c.y - r * 0.8f), col, w);
}
// two key names the same, ignoring case and spaces ("Ctrl+Y" = "ctrl + y"); null or "" match nothing
inline bool SameKey(const char* a, const char* b) {
    if (!a || !b || !*a || !*b) return false;
    for (;;) {
        while (*a == ' ') a++;
        while (*b == ' ') b++;
        if (!*a || !*b) return !*a && !*b;
        if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
        a++; b++;
    }
}

// a small stepper button in a row of them (the selection panel)
inline bool Step(const char* label, float w, bool* first, bool off = false, l10n::Label caption = {}) {
    const float k = paper::S();
    if (!*first) ImGui::SameLine(0, 4 * k);
    *first = false;
    ImGui::BeginDisabled(off);
    const bool hit = MapButton(label, ImVec2(w, 0), false, paper::kCaps, std::floor(24 * k),caption);
    ImGui::EndDisabled();
    return hit;
}

// SNAP TO GROUND: the sticks in refs, each to the current ground under it (in.ground, read now). Sticks off the
// ground (no read) are left out. False when nothing could be read (no ground function, or no stick on the ground).
inline bool GroundEvent(const MapInput& in, const std::vector<StickRef>& refs, MapEvent* out) {
    if (!in.ground || !in.design) return false;
    MapEvent e{MapEvent::ToGround};
    for (const auto& f : selection::Resolve(*in.design, refs)) {
        float gy = 0;
        if (!in.ground(float(f.x), float(f.z), &gy) || !std::isfinite(gy)) continue;
        e.refs.push_back(f.ref); e.ys.push_back(double(gy));
    }
    if (e.refs.empty()) return false;
    *out = std::move(e);
    return true;
}

// EDIT mode's placement target (MapState::addColour):
//   kAddNone (-2): off ("Add to: none") - placement is disabled
//   kAddSel  (-1): the selected stick's colour ("Add to: as selected", default)
//   0..7:          that colour explicitly
inline constexpr int kAddNone = -2;
inline constexpr int kAddSel  = -1;

// Cancel / deselect shortcut inside the map window: Ctrl+D (avoids Escape, which opens the game's pause menu).
inline bool CancelKeyPressed(const ImGuiIO& io) {
    return io.KeyCtrl && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_D, false);
}

// Cancel active placement / sub-tool in EDIT mode (Cancel button or Ctrl+D):
// leaves Connect / MOVE ALL / Place stick first, then clears selection.
inline bool CanCancelEdit(const MapState& st, bool hasSel, bool many) {
    return st.edit && !st.pen.kind && (st.ruler.Active() || st.moveAll || st.placeStick || st.connectFrom.Ok() || many || hasSel);
}
inline void CancelEdit(MapState& st, bool hasSel, bool many) {
    if (st.ruler.Active()) { st.ruler = {}; return; }
    st.clearArm = -1; st.clearAllArm = false; st.delArm = 0;
    if (st.connectFrom.Ok()) { st.connectFrom = {}; return; }
    if (st.moveAll) { st.moveAll = false; st.all = AllDrag(); return; }
    if (st.placeStick) { st.placeStick = false; return; }
    if (many || hasSel) {
        st.multi.clear();
        st.events.push_back(MapEvent{MapEvent::Select});
        return;
    }
}

// Num5 manual height entry formatting for map mode
inline std::string HeightEntryTitle(const MapInput& in) {
    std::string s = "SET HEIGHT";
    if (in.typingTarget && *in.typingTarget) { s += "  ("; s += in.typingTarget; s += ")"; }
    return s;
}
inline std::string HeightTitle(l10n::Sentence& tr, const MapInput& in) {
    auto title = tr(l10n::UiExtraSetHeight);
    if (in.typingTarget && *in.typingTarget) title += std::string("  (") + in.typingTarget + ")";
    return title;
}
inline std::string HeightEntryValue(const MapInput& in) {
    std::string s = in.typed ? in.typed : "";
    s += in.typingCursor ? "_" : " ";
    s += " "; s += readout::Unit();
    return s;
}

// Fixed-width paper buttons on the narrow survey slip. Keep the same hit area
// and original ImGui ID when drawing the translated caption.
inline bool SlipButton(const char* id, l10n::Message msg, float width, bool selected, float height) {
    using namespace paper;
    const auto label = BarCaption(msg);
    if (!label.text) return Button(id, ImVec2(width, 0), selected, kSmall, height);
    if (ImGui::GetCurrentWindow()->SkipItems) return false;
    Font font(label.font, kSmall);
    const bool hit = ImGui::InvisibleButton(id, ImVec2(width, height));
    const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    auto* dl = ImGui::GetWindowDrawList();
    const bool inked = selected || ImGui::IsItemActive();
    if (inked) dl->AddRectFilled(a, b, kInk);
    else {
        if (ImGui::IsItemHovered()) dl->AddRectFilled(a, b, Col(kInk, 0.11f));
        Frame(dl, a, b, Px(2), kInk);
    }
    const auto size = ImGui::CalcTextSize(label.text);
    dl->AddText(ImVec2(a.x + std::floor((width - size.x) / 2), a.y + std::floor((height - size.y) / 2)),
                inked ? kPaper : kInk, label.text);
    return hit;
}

inline l10n::Line ProjectWarning(std::string_view original) {
    using namespace l10n;
    if (original == SourceUnlinked.text[0]) return Format(SourceUnlinked, ImGui::GetFont());
    return {std::string(original), ImGui::GetFont()};
}

enum class SourceChoice { None, Configured, Points };
inline SourceChoice SourceSelector(bool points, bool fromSticks, bool mapOpen, bool solo) {
    using namespace l10n;
    const float k = paper::S(), gap = 4 * k;
    const float width = std::floor((ImGui::GetContentRegionAvail().x - gap) / 2);
    auto button = [&](Message label, Message hint, bool selected, bool available) {
        ImGui::BeginDisabled(!available);
        const bool click = SlipButton(label.text[0], label, width, selected, std::floor(23 * k));
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            const auto note = !available ? SourceSolo : mapOpen ? SourceFinish : SourceRemember;
            const auto tip = Compose(ImGui::GetFont(), [&](Sentence& t) { return t(hint) + "\n" + t(note); });
            ImGui::PushFont(tip.font, 0);
            ImGui::SetTooltip("%s", tip.text.c_str());
            ImGui::PopFont();
        }
        ImGui::EndDisabled();
        return click && !selected && available;
    };
    const bool configured = button(fromSticks ? SourceStakes : SourceFile,
        fromSticks ? SourceStakesTip : SourceFileTip, !points, true);
    ImGui::SameLine(0, gap);
    const bool project = button(SourcePoints, SourcePointsTip, points, solo);
    return configured ? SourceChoice::Configured : project ? SourceChoice::Points : SourceChoice::None;
}

// Use a named window on the tooltip layer. It stays above a focused map
// without taking input or replacing the map's own hover tooltip.
inline bool BeginKeysCard(ImVec2 pos, float width) {
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(width, 0));
    ImGui::SetNextWindowBgAlpha(0);
    return ImGui::Begin("##survey_design_keys", nullptr, ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoDecoration |
                        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings |
                        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);
}

// Keybinds & map controls reference table (setting == nullptr: fixed map or numpad-typing gesture)
struct KeySpec {
    const char* group;
    const char* setting;
    const char* defaultKey;
    const char* what;
    bool unavailableInProject = false;
    KeyMousePreset mousePreset = KeyMousePreset::Any;
    bool shift = false;
    const char* menu = nullptr; // non-null for extra commands, empty outside a toolbar menu
};
inline constexpr KeySpec kKeySpecs[] = {
    {"MAP MOUSE & CONTROLS", nullptr, "Left-click / Ctrl+click", "select / multi-select"},
    {"", nullptr, "Left-drag / Middle-drag", "move stick or pan / always pan"},
    {"", nullptr, "Shift+drag", "left adds, right replaces"},
    {"", nullptr, "Ctrl+Shift+drag", "add box either way"},
    {"", nullptr, "Wheel", "zoom (Ctrl+wheel: turn vehicle)"},
    {"", nullptr, "Right-click", "cancel tool, menu or clear on empty map"},
    {"", nullptr, "Middle-click (Draw)", "confirm / finish road or pad"},
    {"", nullptr, "Ctrl+Shift+click", "mark ramp FROM / TO"},
    {"", nullptr, "Tab / F1 or ?", "focus (hide bars) / keybinds"},
    {"", nullptr, "Edit: Place stick / point", "left-click open ground adds"},
    {"", nullptr, "Edit: Drag / Shift", "move stick / snap to ring"},
    {"", nullptr, "Edit: Alt+drag", "move whole design"},
    {"", nullptr, "Edit: Delete / Ctrl+D", "delete stick / cancel or deselect"},
    {"", nullptr, "Draw: Tab / Alt / Back", "cycle snap / free / undo point"},
    {"", nullptr, "Draw: Enter / Mid-click", "finish (R-click or Ctrl+D: cancel)"},
    {"", nullptr, "Shift+right-click / Ctrl+right-click", "vehicle: pin or release / follow road"},
    {"PANELS & VIEW", "show hud", "Ctrl+Home", "survey slip"},
    {"", "show map", "Ctrl+M", "map window"},
    {"", "show keys", "Ctrl+End", "HUD key card"},
    {"", "cycle slip", "Ctrl+Shift+Home", "Full / Lite / Minimap only"},
    {"", "minimap zoom in", "Ctrl+=", "zoom in on minimap"},
    {"", "minimap zoom out", "Ctrl+-", "zoom out on minimap"},
    {"S&D POINTS", "independent design", "Ctrl+F6", "switch design source"},
    {"", "follow curves", "Ctrl+T", "S&D contour tracking"},
    {"", "toggle limiter", "Alt+T", "bucket limiter on / off"},
    {"", "cycle limiter", "Alt+F5", "cycle bucket limiter mode"},
    {"", "choose machine", "Alt+V", "choose a machine (solo)"},
    {"", "cycle machine forward", "Alt+PgDn", "next machine (solo)"},
    {"", "cycle machine backward", "Alt+PgUp", "previous machine (solo)"},
    {"", "return to machine", "Alt+Home", "return to last machine (solo)"},
    {"", "machine inspector", "Alt+I", "machine inspector (solo)"},
    {"", "calibrate vehicle", "Ctrl+F5", "Calibrate vehicle tool"},
    {"SURVEY & WORLD", "show in world", "Ctrl+F3", "design in world"},
    {"", "show in world", "Ctrl+F3", "Overlay type (depth / see-through)", false, KeyMousePreset::Any, true},
    {"", "world detail", "Ctrl+F2", "world detail"},
    {"", "volumes", "Ctrl+B", "cut / fill volumes (Shift: detail)"},
    {"", "volumes", "Ctrl+B", "cut / fill detail", false, KeyMousePreset::Any, true},
    {"", "area survey", "Ctrl+F4", "capture original ground"},
    {"", "radius up", "Ctrl+PgUp", "increase survey radius"},
    {"", "radius down", "Ctrl+PgDn", "decrease survey radius"},
    {"", "zero stake road", "Ctrl+F1", "temporary test road (solo)", true},
    {"STAKEOUT & PICKING", "previous stake", "Num7", "previous stake"},
    {"", "next stake", "Num9", "next stake"},
    {"", "next colour", "Num1", "next colour"},
    {"", "nearest stake", "Num3", "nearest stake"},
    {"", "clear selection", "Num-", "select no stake"},
    {"RADIAL ON FOOT", "radial key", "R", "select (hold: radial)"},
    {"", "select target", "Mouse4", "5-button select / hold radial", false, KeyMousePreset::Five},
    {"", "clear target", "Mouse5", "5-button clear selection", false, KeyMousePreset::Five},
    {"", "select target alternate", "Mouse3", "3-button select / hold radial", false, KeyMousePreset::Three},
    {"", "clear target alternate", "Ctrl+Mouse3", "3-button clear selection", false, KeyMousePreset::Three},
    {"", nullptr, "Right mouse", "hold for radial", false, KeyMousePreset::Right},
    {"", "select target alternate", "Mouse3", "clear selection", false, KeyMousePreset::Right},
    {"EDIT STICKS", "raise stake", "Num8", "raise by edit step"},
    {"", "lower stake", "Num2", "lower by edit step"},
    {"", "type height", "Num5", "type a height"},
    {"", "level colour", "Num*", "level the colour"},
    {"", "grade road", "Num/", "ramp the road"},
    {"", "move stake here", "Num4", "move to where I stand"},
    {"", "add point here", "Alt+Ins", "add to the last road or pad"},
    {"", "snap to curve", "Num6", "snap onto a ring"},
    {"", "snap to edge", "Ctrl+Num4", "snap onto road edge"},
    {"", "delete stake", "Ctrl+Num0", "delete the stick"},
    {"", "undo edit", "Ctrl+Z", "undo"},
    {"", "redo edit", "Ctrl+Y", "redo"},
    {"TYPING HEIGHT", nullptr, "Num 0-9 / . / Num+", "type height / +/-"},
    {"", nullptr, "Num-", "delete (empty: cancel)"},
    {"", nullptr, "Enter / Ctrl+D or Num*", "set height / cancel"},
    {"ROAD CURVES", "curve radius up", "Ctrl+Num8", "bend radius bigger"},
    {"", "curve radius down", "Ctrl+Num2", "bend radius smaller"},
    {"", "curve bank up", "Ctrl+Num9", "bend bank +0.5\xC2\xB0 (0-45)"},
    {"", "curve bank down", "Ctrl+Num3", "bend bank -0.5\xC2\xB0 (0-45)"},
    {"", "place curve sticks", "Ctrl+Num5", "place curve stakes for Hold Grade"},
    {"", "bake bank to pad", "Ctrl+Num6", "preview a road bake"},
    {"", "loop road", "Ctrl+Num7", "loop road on / tidy"},
    {"", "loop stick later", "Ctrl+Num1", "loop: swap with next"},
    {"SHARE & MP", "export design", "Ctrl+E", "export / share file"},
    {"", "import design", "Ctrl+Ins", "import shared design"},
    {"", "group owners", "Ctrl+G", "group owners (MP)", true},
    {"DEBUG", "debug bookmark", "Alt+End", "bookmark + F8 (debug mode)"},
    // Additional actions. Empty menu strings designate contextual or field commands.
    {"FIELD", "world depth toggle", "none", "Toggle depth or see-through", false, KeyMousePreset::Any, false, ""},
    {"", "volume detail", "none", "Toggle cut and fill detail", false, KeyMousePreset::Any, false, ""},
    {"", "grade transition up", "none", "Grade transition up", false, KeyMousePreset::Any, false, ""},
    {"", "grade transition down", "none", "Grade transition down", false, KeyMousePreset::Any, false, ""},
    {"", "to ground", "none", "Snap selected point to ground", false, KeyMousePreset::Any, false, ""},
    {"", "to road surface", "none", "Snap selected point to road surface", false, KeyMousePreset::Any, false, ""},
    {"", "to road centre", "none", "Snap selected point to road centre", false, KeyMousePreset::Any, false, ""},
    {"", "road width increase", "none", "Road width increase", false, KeyMousePreset::Any, false, ""},
    {"", "road width decrease", "none", "Road width decrease", false, KeyMousePreset::Any, false, ""},
    {"", "leg width increase", "none", "Leg width increase", false, KeyMousePreset::Any, false, ""},
    {"", "leg width decrease", "none", "Leg width decrease", false, KeyMousePreset::Any, false, ""},
    {"", "key card next", "Ctrl+Alt+PgDn", "Next page of shortcuts", false, KeyMousePreset::Any, false, ""},
    {"", "key card previous", "Ctrl+Alt+PgUp", "Previous page of shortcuts", false, KeyMousePreset::Any, false, ""},
    {"", "open controls", "none", "Open Controls & bindings", false, KeyMousePreset::Any, false, ""},
    {"MAP", "map zoom in", "none", "Map zoom in", false, KeyMousePreset::Any, false, ""},
    {"", "map zoom out", "none", "Map zoom out", false, KeyMousePreset::Any, false, ""},
    {"", "map pan west", "none", "Map pan west", false, KeyMousePreset::Any, false, ""},
    {"", "map pan east", "none", "Map pan east", false, KeyMousePreset::Any, false, ""},
    {"", "map pan north", "none", "Map pan north", false, KeyMousePreset::Any, false, ""},
    {"", "map pan south", "none", "Map pan south", false, KeyMousePreset::Any, false, ""},
    {"", "vehicle turn left", "none", "Vehicle turn left", false, KeyMousePreset::Any, false, ""},
    {"", "vehicle turn right", "none", "Vehicle turn right", false, KeyMousePreset::Any, false, ""},
    {"", "map primary", "none", "Select or place at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map secondary", "none", "Context menu or cancel at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map middle", "none", "Finish drawing at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map add selection", "none", "Toggle selection at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map ramp mark", "none", "Mark ramp start or end at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map snap cycle", "none", "Map snap cycle", false, KeyMousePreset::Any, false, ""},
    {"", "map cancel", "none", "Map cancel", false, KeyMousePreset::Any, false, ""},
    {"", "map finish", "none", "Map finish", false, KeyMousePreset::Any, false, ""},
    {"", "map undo point", "none", "Map undo point", false, KeyMousePreset::Any, false, ""},
    {"", "map legend fold", "none", "Map legend fold", false, KeyMousePreset::Any, false, ""},
    {"", "map legend next", "none", "Map legend next", false, KeyMousePreset::Any, false, ""},
    {"", "map legend previous", "none", "Map legend previous", false, KeyMousePreset::Any, false, ""},
    {"", "map focus mode", "none", "Map focus mode", false, KeyMousePreset::Any, false, ""},
    {"", "map key reference", "none", "Map key reference", false, KeyMousePreset::Any, false, ""},
    {"", "menu file", "none", "Menu file", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "menu measure", "none", "Menu measure", false, KeyMousePreset::Any, false, "##m_measure"},
    {"", "menu elements", "none", "Menu elements", false, KeyMousePreset::Any, false, "##elements_list"},
    {"", "menu pads", "none", "Bake menu", false, KeyMousePreset::Any, false, "##pads"},
    {"", "menu quantities", "none", "Menu quantities", false, KeyMousePreset::Any, false, "##m_qty"},
    {"", "menu layers", "none", "Menu layers", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "menu draw", "none", "Menu draw", false, KeyMousePreset::Any, false, "##m_draw"},
    {"", "menu ramp", "none", "Menu ramp", false, KeyMousePreset::Any, false, "##m_ramp"},
    {"", "menu more", "none", "Menu more", false, KeyMousePreset::Any, false, "##m_more"},
    {"", "map fullscreen", "none", "Toggle full screen", false, KeyMousePreset::Any, false, ""},
    {"", "map settings", "none", "Map settings", false, KeyMousePreset::Any, false, ""},
    {"", "map previous view", "none", "Map previous view", false, KeyMousePreset::Any, false, ""},
    {"", "map next view", "none", "Map next view", false, KeyMousePreset::Any, false, ""},
    {"", "map follow me", "none", "Centre on me", false, KeyMousePreset::Any, false, ""},
    {"", "map fit", "none", "Fit design to map", false, KeyMousePreset::Any, false, ""},
    {"", "map undo", "none", "Map undo", false, KeyMousePreset::Any, false, ""},
    {"", "map redo", "none", "Map redo", false, KeyMousePreset::Any, false, ""},
    {"", "map view", "none", "Map view", false, KeyMousePreset::Any, false, ""},
    {"", "map edit", "none", "Toggle View / Edit", false, KeyMousePreset::Any, false, ""},
    {"", "map game stakes", "none", "Switch to configured source", false, KeyMousePreset::Any, false, ""},
    {"", "map design points", "none", "Switch to S&D points", false, KeyMousePreset::Any, false, ""},
    {"", "map profile", "none", "Map profile", false, KeyMousePreset::Any, false, ""},
    {"", "map check design", "none", "Map check design", false, KeyMousePreset::Any, false, ""},
    {"", "map survey", "none", "Map survey", false, KeyMousePreset::Any, false, ""},
    {"", "map cut fill", "none", "Map cut fill", false, KeyMousePreset::Any, false, ""},
    {"", "map place point", "none", "Map place point", false, KeyMousePreset::Any, false, ""},
    {"", "map add target", "none", "Map add target", false, KeyMousePreset::Any, false, ""},
    {"", "map road or pad", "none", "Map road or pad", false, KeyMousePreset::Any, false, ""},
    {"", "map move all", "none", "Map move all", false, KeyMousePreset::Any, false, ""},
    {"", "map delete", "none", "Map delete", false, KeyMousePreset::Any, false, ""},
    {"", "map cancel edit", "none", "Map cancel edit", false, KeyMousePreset::Any, false, ""},
    {"", "profile lower", "none", "Profile lower", false, KeyMousePreset::Any, false, ""},
    {"", "profile raise", "none", "Profile raise", false, KeyMousePreset::Any, false, ""},
    {"", "survey close", "none", "Survey close", false, KeyMousePreset::Any, false, ""},
    {"", "help close", "none", "Help close", false, KeyMousePreset::Any, false, ""},
    {"", "keys close", "none", "Keys close", false, KeyMousePreset::Any, false, ""},
    {"", "vehicle pin", "none", "Vehicle pin", false, KeyMousePreset::Any, false, ""},
    {"", "vehicle align", "none", "Vehicle align", false, KeyMousePreset::Any, false, ""},
    {"", "vehicles fallback", "none", "Vehicles fallback at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "plant colour", "none", "Plant colour at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "element pick", "none", "Element pick at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map add colour", "none", "Map add colour at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map add element", "none", "Map add element at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "check show finding", "none", "Check show finding at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "map overlap pick", "none", "Map overlap pick at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "bank fold", "none", "Bank fold", false, KeyMousePreset::Any, false, ""},
    {"", "bank dock", "none", "Bank dock", false, KeyMousePreset::Any, false, ""},
    {"", "bank reset size", "none", "Bank reset size", false, KeyMousePreset::Any, false, ""},
    {"", "properties dock", "none", "Properties dock", false, KeyMousePreset::Any, false, ""},
    {"", "profile cross-section", "none", "Toggle road cross-section", false, KeyMousePreset::Any, false, ""},
    {"", "profile previous station", "none", "Previous cross-section station", false, KeyMousePreset::Any, false, ""},
    {"", "profile next station", "none", "Next cross-section station", false, KeyMousePreset::Any, false, ""},
    {"", "profile pick", "none", "Profile pick", false, KeyMousePreset::Any, false, ""},
    {"", "legend zoom", "none", "Legend zoom", false, KeyMousePreset::Any, false, ""},
    {"", "legend select", "none", "Legend select", false, KeyMousePreset::Any, false, ""},
    {"", "legend world", "none", "Legend world", false, KeyMousePreset::Any, false, ""},
    {"", "legend menu", "none", "Legend menu", false, KeyMousePreset::Any, false, ""},
    {"", "map drag point", "none", "Move point or selection in two presses", false, KeyMousePreset::Any, false, ""},
    {"", "map drag and snap", "none", "Move and snap in two presses", false, KeyMousePreset::Any, false, ""},
    {"", "map drag design", "none", "Move design in two presses", false, KeyMousePreset::Any, false, ""},
    {"", "map box select", "none", "Box selection in two presses", false, KeyMousePreset::Any, false, ""},
    {"", "map box add", "none", "Add a box in two presses", false, KeyMousePreset::Any, false, ""},
    {"REPORT", "report whole project", "none", "Report whole project", false, KeyMousePreset::Any, false, ""},
    {"", "report road section", "none", "Report road section", false, KeyMousePreset::Any, false, ""},
    {"", "report refresh", "none", "Report refresh", false, KeyMousePreset::Any, false, ""},
    {"", "report close", "none", "Report close", false, KeyMousePreset::Any, false, ""},
    {"VEHICLES", "vehicles rescan", "none", "Vehicles rescan", false, KeyMousePreset::Any, false, ""},
    {"", "vehicles use current", "none", "Vehicles use current", false, KeyMousePreset::Any, false, ""},
    {"", "vehicles close", "none", "Vehicles close", false, KeyMousePreset::Any, false, ""},
    {"", "vehicles select row", "none", "Vehicles select row at pointer", false, KeyMousePreset::Any, false, ""},
    {"TRANSFER", "copy toggle colour", "none", "Copy toggle colour at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "copy to design", "none", "Copy to design", false, KeyMousePreset::Any, false, ""},
    {"", "plant toggle element", "none", "Plant toggle element at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "plant in game", "none", "Plant in game", false, KeyMousePreset::Any, false, ""},
    {"", "selection remove row", "none", "Selection remove row at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "selection set all", "none", "Selection set all", false, KeyMousePreset::Any, false, ""},
    {"", "selection offset", "none", "Selection offset", false, KeyMousePreset::Any, false, ""},
    {"SELECTION", "properties more tools", "none", "Properties more tools", false, KeyMousePreset::Any, false, ""},
    {"", "properties move here", "none", "Properties move here", false, KeyMousePreset::Any, false, ""},
    {"", "properties snap curve", "none", "Properties snap curve", false, KeyMousePreset::Any, false, ""},
    {"", "properties snap edge", "none", "Properties snap edge", false, KeyMousePreset::Any, false, ""},
    {"", "properties place curve points", "none", "Properties place curve points", false, KeyMousePreset::Any, false, ""},
    {"", "properties loop", "none", "Properties loop", false, KeyMousePreset::Any, false, ""},
    {"", "properties swap next", "none", "Properties swap next", false, KeyMousePreset::Any, false, ""},
    {"", "selection previous", "none", "Selection previous", false, KeyMousePreset::Any, false, ""},
    {"", "selection next", "none", "Selection next", false, KeyMousePreset::Any, false, ""},
    {"", "selection nearest", "none", "Selection nearest", false, KeyMousePreset::Any, false, ""},
    {"", "selection ground", "none", "Selection ground", false, KeyMousePreset::Any, false, ""},
    {"", "selection snap curve", "none", "Selection snap curve", false, KeyMousePreset::Any, false, ""},
    {"", "selection snap edge", "none", "Selection snap edge", false, KeyMousePreset::Any, false, ""},
    {"", "selection to road", "none", "Selection to road", false, KeyMousePreset::Any, false, ""},
    {"", "selection centre", "none", "Selection centre", false, KeyMousePreset::Any, false, ""},
    {"", "selection level", "none", "Selection level", false, KeyMousePreset::Any, false, ""},
    {"", "selection move here", "none", "Selection move here", false, KeyMousePreset::Any, false, ""},
    {"", "selection ramp", "none", "Selection ramp", false, KeyMousePreset::Any, false, ""},
    {"", "selection loop", "none", "Selection loop", false, KeyMousePreset::Any, false, ""},
    {"", "selection manual path", "none", "Selection manual path", false, KeyMousePreset::Any, false, ""},
    {"", "selection connect", "none", "Selection connect", false, KeyMousePreset::Any, false, ""},
    {"", "selection unlink", "none", "Selection unlink", false, KeyMousePreset::Any, false, ""},
    {"", "selection tracking", "none", "Selection tracking", false, KeyMousePreset::Any, false, ""},
    {"", "selection dig passes", "none", "Selection dig passes", false, KeyMousePreset::Any, false, ""},
    {"", "selection world", "none", "Selection world", false, KeyMousePreset::Any, false, ""},
    {"", "selection depth", "none", "Selection depth", false, KeyMousePreset::Any, false, ""},
    {"", "selection detail", "none", "Selection detail", false, KeyMousePreset::Any, false, ""},
    {"", "selection hud", "none", "Selection hud", false, KeyMousePreset::Any, false, ""},
    {"", "selection owners", "none", "Selection owners", false, KeyMousePreset::Any, false, ""},
    {"DRAWING", "draw colour", "none", "Draw colour", false, KeyMousePreset::Any, false, ""},
    {"", "draw select colour", "none", "Draw select colour at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "draw snap", "none", "Draw snap", false, KeyMousePreset::Any, false, ""},
    {"", "draw grid", "none", "Draw grid", false, KeyMousePreset::Any, false, ""},
    {"", "pad decrease dimension", "none", "Pad decrease dimension at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "pad edit dimension", "none", "Pad edit dimension at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "pad apply dimension", "none", "Pad apply dimension", false, KeyMousePreset::Any, false, ""},
    {"", "pad increase dimension", "none", "Pad increase dimension at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "pad rotate left", "none", "Pad rotate left", false, KeyMousePreset::Any, false, ""},
    {"", "pad angle", "none", "Pad angle", false, KeyMousePreset::Any, false, ""},
    {"", "pad apply rotation", "none", "Pad apply rotation", false, KeyMousePreset::Any, false, ""},
    {"", "pad rotate right", "none", "Pad rotate right", false, KeyMousePreset::Any, false, ""},
    {"", "pad freeform", "none", "Pad freeform", false, KeyMousePreset::Any, false, ""},
    {"", "pad height mode", "none", "Pad height mode", false, KeyMousePreset::Any, false, ""},
    {"", "draw undo", "none", "Draw undo", false, KeyMousePreset::Any, false, ""},
    {"", "draw finish", "none", "Draw finish", false, KeyMousePreset::Any, false, ""},
    {"", "draw cancel", "none", "Draw cancel", false, KeyMousePreset::Any, false, ""},
    {"", "draw precision", "none", "Draw precision", false, KeyMousePreset::Any, false, ""},
    {"", "lock length", "none", "Lock length", false, KeyMousePreset::Any, false, ""},
    {"", "lock grade", "none", "Lock grade", false, KeyMousePreset::Any, false, ""},
    {"", "lock elevation", "none", "Lock elevation", false, KeyMousePreset::Any, false, ""},
    {"", "lock bearing", "none", "Lock bearing", false, KeyMousePreset::Any, false, ""},
    {"", "draw apply lock", "none", "Draw apply lock", false, KeyMousePreset::Any, false, ""},
    {"", "draw decrease", "none", "Decrease active precision lock", false, KeyMousePreset::Any, false, ""},
    {"", "draw increase", "none", "Increase active precision lock", false, KeyMousePreset::Any, false, ""},
    {"", "draw level", "none", "Draw level", false, KeyMousePreset::Any, false, ""},
    {"", "draw reverse", "none", "Draw reverse", false, KeyMousePreset::Any, false, ""},
    {"", "draw offset left", "none", "Draw offset left", false, KeyMousePreset::Any, false, ""},
    {"", "draw offset right", "none", "Draw offset right", false, KeyMousePreset::Any, false, ""},
    {"", "draw offset distance", "none", "Draw offset distance", false, KeyMousePreset::Any, false, ""},
    {"", "draw new road", "none", "Draw new road", false, KeyMousePreset::Any, false, "##m_draw"},
    {"", "draw new pad", "none", "Draw new pad", false, KeyMousePreset::Any, false, "##m_draw"},
    {"", "draw colour auto", "none", "Draw colour auto", false, KeyMousePreset::Any, false, ""},
    {"", "draw previous grid", "none", "Draw previous grid", false, KeyMousePreset::Any, false, ""},
    {"", "pad reset dimension", "none", "Pad reset dimension at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "pad reset angle", "none", "Pad reset angle", false, KeyMousePreset::Any, false, ""},
    {"", "map stop placing", "none", "Map stop placing", false, KeyMousePreset::Any, false, ""},
    {"", "pad previous height", "none", "Pad previous height", false, KeyMousePreset::Any, false, ""},
    {"", "draw type lock", "none", "Draw type lock at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "draw previous offset", "none", "Draw previous offset", false, KeyMousePreset::Any, false, ""},
    {"JOINS", "pad auto length", "none", "Pad auto length", false, KeyMousePreset::Any, false, ""},
    {"", "pad shorter", "none", "Pad shorter", false, KeyMousePreset::Any, false, ""},
    {"", "pad longer", "none", "Pad longer", false, KeyMousePreset::Any, false, ""},
    {"", "pad detach", "none", "Pad detach", false, KeyMousePreset::Any, false, ""},
    {"", "pad join target", "none", "Pad join target at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "pad show joined road", "none", "Pad show joined road at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "pad fit join", "none", "Pad fit join at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "junction type", "none", "Junction type at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "detach fitted join", "none", "Detach fitted join at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "fork auto", "none", "Fork auto at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "fork shorter", "none", "Fork shorter at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "fork longer", "none", "Fork longer at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "fork detach", "none", "Fork detach at pointer", false, KeyMousePreset::Any, false, ""},
    {"FILE", "sync automatic", "none", "Sync automatic", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "sync export design", "none", "Sync export design", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "sync export survey", "none", "Sync export survey", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "sync share folder", "none", "Sync share folder", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "sync open snapshot", "none", "Sync open snapshot", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "sync close snapshot", "none", "Sync close snapshot", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "file export", "none", "File export", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "file import", "none", "File import", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "file folder", "none", "File folder", false, KeyMousePreset::Any, false, "##m_file"},
    {"", "file help", "none", "File help", false, KeyMousePreset::Any, false, "##m_file"},
    {"ELEMENT MENU", "element rename", "none", "Element rename", false, KeyMousePreset::Any, false, ""},
    {"", "element save name", "none", "Element save name", false, KeyMousePreset::Any, false, ""},
    {"", "element clear name", "none", "Element clear name", false, KeyMousePreset::Any, false, ""},
    {"", "element select all", "none", "Element select all", false, KeyMousePreset::Any, false, ""},
    {"", "element move", "none", "Element move", false, KeyMousePreset::Any, false, ""},
    {"", "element bake", "none", "Element bake", false, KeyMousePreset::Any, false, ""},
    {"", "element display colour", "none", "Element display colour at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "element delete", "none", "Element delete", false, KeyMousePreset::Any, false, ""},
    {"", "element keep", "none", "Element keep", false, KeyMousePreset::Any, false, ""},
    {"", "element zoom", "none", "Element zoom", false, KeyMousePreset::Any, false, ""},
    {"", "element map visibility", "none", "Element map visibility", false, KeyMousePreset::Any, false, ""},
    {"", "element world visibility", "none", "Element world visibility", false, KeyMousePreset::Any, false, ""},
    {"", "element lock", "none", "Element lock", false, KeyMousePreset::Any, false, ""},
    {"", "element path mode", "none", "Element path mode", false, KeyMousePreset::Any, false, ""},
    {"MEASURE", "measure points", "none", "Measure points", false, KeyMousePreset::Any, false, "##m_measure"},
    {"", "measure road", "none", "Measure road", false, KeyMousePreset::Any, false, "##m_measure"},
    {"", "measure stop", "none", "Measure stop", false, KeyMousePreset::Any, false, "##m_measure"},
    {"QUANTITIES", "quantities unfinished", "none", "Quantities unfinished", false, KeyMousePreset::Any, false, "##m_qty"},
    {"", "quantities tolerance", "none", "Quantities tolerance", false, KeyMousePreset::Any, false, "##m_qty"},
    {"", "quantities refresh", "none", "Quantities refresh", false, KeyMousePreset::Any, false, "##m_qty"},
    {"", "quantities report", "none", "Quantities report", false, KeyMousePreset::Any, false, "##m_qty"},
    {"", "quantities previous tolerance", "none", "Quantities previous tolerance", false, KeyMousePreset::Any, false, "##m_qty"},
    {"LAYERS", "layer contours", "none", "Layer contours", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer satellite", "none", "Layer satellite", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer interval", "none", "Next contour interval", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer detail", "none", "Layer detail", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer proposed", "none", "Layer proposed", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer lines", "none", "Layer lines", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer curves", "none", "Layer curves", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer bank diagram", "none", "Layer bank diagram", false, KeyMousePreset::Any, false, ""},
    {"", "layer grades", "none", "Layer grades", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer cut fill", "none", "Layer cut fill", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer reference surface", "none", "Layer reference surface", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer shade", "none", "Layer shade", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer band", "none", "Layer band", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer cut fill lines", "none", "Layer cut fill lines", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer vehicle", "none", "Layer vehicle", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer vehicle type", "none", "Layer vehicle type", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer swept path", "none", "Layer swept path", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer vehicles", "none", "Layer vehicles", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer flip route", "none", "Layer flip route", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer follow road", "none", "Layer follow road", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer terrain opacity", "none", "Layer terrain opacity", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer design opacity", "none", "Layer design opacity", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer label opacity", "none", "Layer label opacity", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer previous interval", "none", "Layer previous interval", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer previous detail", "none", "Layer previous detail", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer previous shade", "none", "Layer previous shade", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer previous band", "none", "Layer previous band", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer previous vehicle", "none", "Layer previous vehicle", false, KeyMousePreset::Any, false, "##m_layers"},
    {"", "layer previous opacity", "none", "Layer previous opacity at pointer", false, KeyMousePreset::Any, false, "##m_layers"},
    {"RAMP", "ramp from", "none", "Ramp from", false, KeyMousePreset::Any, false, "##m_ramp"},
    {"", "ramp to", "none", "Ramp to", false, KeyMousePreset::Any, false, "##m_ramp"},
    {"", "ramp apply", "none", "Ramp apply", false, KeyMousePreset::Any, false, "##m_ramp"},
    {"", "ramp clear", "none", "Ramp clear", false, KeyMousePreset::Any, false, "##m_ramp"},
    {"", "ramp saved row", "none", "Ramp saved row at pointer", false, KeyMousePreset::Any, false, "##m_ramp"},
    {"MORE", "more curve points", "none", "More curve points", false, KeyMousePreset::Any, false, "##m_more"},
    {"", "more swap next", "none", "More swap next", false, KeyMousePreset::Any, false, "##m_more"},
    {"", "more bake bank", "none", "More bake bank", false, KeyMousePreset::Any, false, "##m_more"},
    {"", "more loop road", "none", "More loop road", false, KeyMousePreset::Any, false, "##m_more"},
    {"", "more clear colour", "none", "Clear colour (confirm twice)", false, KeyMousePreset::Any, false, "##m_more"},
    {"", "more clear all", "none", "Clear all (confirm twice)", false, KeyMousePreset::Any, false, "##m_more"},
    {"BAKE", "bake help", "none", "Bake help", false, KeyMousePreset::Any, false, "##pads"},
    {"", "bake show fault", "none", "Bake show fault", false, KeyMousePreset::Any, false, ""},
    {"", "bake adjust ends", "none", "Bake adjust ends", false, KeyMousePreset::Any, false, ""},
    {"", "bake dismiss fault", "none", "Bake dismiss fault", false, KeyMousePreset::Any, false, ""},
    {"", "bake switch edit", "none", "Bake switch edit", false, KeyMousePreset::Any, false, ""},
    {"", "bake confirm colour", "none", "Bake confirm colour at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "bake cancel", "none", "Bake cancel", false, KeyMousePreset::Any, false, ""},
    {"", "bake subdivide", "none", "Bake subdivide", false, KeyMousePreset::Any, false, "##pads"},
    {"", "bake section", "none", "Bake section", false, KeyMousePreset::Any, false, "##pads"},
    {"", "bake selected", "none", "Bake selected", false, KeyMousePreset::Any, false, "##pads"},
    {"", "bake design pad", "none", "Bake design pad", false, KeyMousePreset::Any, false, "##pads"},
    {"", "bake game pad", "none", "Bake game pad", false, KeyMousePreset::Any, false, "##pads"},
    {"", "bake roadway", "none", "Bake roadway", false, KeyMousePreset::Any, false, "##pads"},
    {"IMPORT", "import local", "none", "Import local", false, KeyMousePreset::Any, false, ""},
    {"", "import share", "none", "Import share", false, KeyMousePreset::Any, false, ""},
    {"", "import recent", "none", "Import recent", false, KeyMousePreset::Any, false, ""},
    {"", "import all", "none", "Import all", false, KeyMousePreset::Any, false, ""},
    {"", "import refresh", "none", "Import refresh", false, KeyMousePreset::Any, false, ""},
    {"", "import folder", "none", "Import folder", false, KeyMousePreset::Any, false, ""},
    {"", "import close", "none", "Import close", false, KeyMousePreset::Any, false, ""},
    {"", "import apply all pads", "none", "Import apply all pads", false, KeyMousePreset::Any, false, ""},
    {"", "import selected file", "none", "Import selected file at pointer", false, KeyMousePreset::Any, false, ""},
    {"POINT MENU", "point continue", "none", "Point continue", false, KeyMousePreset::Any, false, ""},
    {"", "point break link", "none", "Point break link", false, KeyMousePreset::Any, false, ""},
    {"", "point break same colour", "none", "Point break same colour", false, KeyMousePreset::Any, false, ""},
    {"", "point branch same colour", "none", "Point branch same colour", false, KeyMousePreset::Any, false, ""},
    {"", "point split road", "none", "Point split road", false, KeyMousePreset::Any, false, ""},
    {"", "point start branch", "none", "Point start branch", false, KeyMousePreset::Any, false, ""},
    {"", "point lock", "none", "Point lock", false, KeyMousePreset::Any, false, ""},
    {"", "point connect", "none", "Point connect", false, KeyMousePreset::Any, false, ""},
    {"", "point unlink", "none", "Point unlink", false, KeyMousePreset::Any, false, ""},
    {"", "point ramp from", "none", "Point ramp from", false, KeyMousePreset::Any, false, ""},
    {"", "point ramp to", "none", "Point ramp to", false, KeyMousePreset::Any, false, ""},
    {"", "point ramp apply", "none", "Apply marked ramp from point menu", false, KeyMousePreset::Any, false, ""},
    {"", "point select road", "none", "Select entire road from point menu", false, KeyMousePreset::Any, false, ""},
    {"", "point auto snap", "none", "Point auto snap", false, KeyMousePreset::Any, false, ""},
    {"", "point cap", "none", "Cap or uncap endpoint", false, KeyMousePreset::Any, false, ""},
    {"", "point detach junction", "none", "Point detach junction", false, KeyMousePreset::Any, false, ""},
    {"", "point raise", "none", "Point raise", false, KeyMousePreset::Any, false, ""},
    {"", "point lower", "none", "Point lower", false, KeyMousePreset::Any, false, ""},
    {"", "point ground", "none", "Point ground", false, KeyMousePreset::Any, false, ""},
    {"", "point level selection", "none", "Point level selection", false, KeyMousePreset::Any, false, ""},
    {"", "point level colour", "none", "Point level colour", false, KeyMousePreset::Any, false, ""},
    {"", "point delete", "none", "Point delete", false, KeyMousePreset::Any, false, ""},
    {"", "point zoom", "none", "Point zoom", false, KeyMousePreset::Any, false, ""},
    {"", "point deselect", "none", "Point deselect", false, KeyMousePreset::Any, false, ""},
    {"PROPERTIES", "properties fold", "none", "Properties fold", false, KeyMousePreset::Any, false, ""},
    {"", "properties pad outline", "none", "Properties pad outline", false, KeyMousePreset::Any, false, ""},
    {"", "properties lower metre", "none", "Properties lower metre", false, KeyMousePreset::Any, false, ""},
    {"", "properties lower", "none", "Properties lower", false, KeyMousePreset::Any, false, ""},
    {"", "properties raise", "none", "Properties raise", false, KeyMousePreset::Any, false, ""},
    {"", "properties raise metre", "none", "Properties raise metre", false, KeyMousePreset::Any, false, ""},
    {"", "properties narrow", "none", "Properties narrow at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "properties widen", "none", "Properties widen at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "properties smaller bend", "none", "Properties smaller bend", false, KeyMousePreset::Any, false, ""},
    {"", "properties bigger bend", "none", "Properties bigger bend", false, KeyMousePreset::Any, false, ""},
    {"", "properties bank down", "none", "Properties bank down", false, KeyMousePreset::Any, false, ""},
    {"", "properties bank up", "none", "Properties bank up", false, KeyMousePreset::Any, false, ""},
    {"", "properties smooth bank", "none", "Properties smooth bank", false, KeyMousePreset::Any, false, ""},
    {"", "properties grade down", "none", "Properties grade down", false, KeyMousePreset::Any, false, ""},
    {"", "properties grade up", "none", "Properties grade up", false, KeyMousePreset::Any, false, ""},
    {"", "properties auto grade", "none", "Properties auto grade", false, KeyMousePreset::Any, false, ""},
    {"", "properties west", "none", "Properties west", false, KeyMousePreset::Any, false, ""},
    {"", "properties north", "none", "Properties north", false, KeyMousePreset::Any, false, ""},
    {"", "properties south", "none", "Properties south", false, KeyMousePreset::Any, false, ""},
    {"", "properties east", "none", "Properties east", false, KeyMousePreset::Any, false, ""},
    {"", "properties level first", "none", "Properties level first", false, KeyMousePreset::Any, false, ""},
    {"", "properties level mean", "none", "Properties level mean", false, KeyMousePreset::Any, false, ""},
    {"", "properties apply grade", "none", "Properties apply grade", false, KeyMousePreset::Any, false, ""},
    {"", "properties ground", "none", "Properties ground", false, KeyMousePreset::Any, false, ""},
    {"", "properties remove", "none", "Properties remove", false, KeyMousePreset::Any, false, ""},
    {"", "properties apply ramp", "none", "Properties apply ramp", false, KeyMousePreset::Any, false, ""},
    {"CALIBRATION", "calibration test boom", "none", "Calibration test boom", false, KeyMousePreset::Any, false, ""},
    {"", "calibration start boom", "none", "Calibration start boom", false, KeyMousePreset::Any, false, ""},
    {"", "calibration automatic", "none", "Calibration automatic", false, KeyMousePreset::Any, false, ""},
    {"", "calibration record extents", "none", "Calibration record extents", false, KeyMousePreset::Any, false, ""},
    {"", "calibration back", "none", "Calibration back", false, KeyMousePreset::Any, false, ""},
    {"", "calibration sweep and track", "none", "Calibration sweep and track", false, KeyMousePreset::Any, false, ""},
    {"", "calibration record ends", "none", "Calibration record ends", false, KeyMousePreset::Any, false, ""},
    {"", "calibration record positions", "none", "Calibration record positions", false, KeyMousePreset::Any, false, ""},
    {"", "calibration record row", "none", "Calibration record row at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "calibration zero row", "none", "Calibration zero row at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "calibration midpoint", "none", "Calibration midpoint", false, KeyMousePreset::Any, false, ""},
    {"", "calibration previous", "none", "Calibration previous", false, KeyMousePreset::Any, false, ""},
    {"", "calibration next", "none", "Next axis, skip or review", false, KeyMousePreset::Any, false, ""},
    {"", "calibration review", "none", "Calibration review", false, KeyMousePreset::Any, false, ""},
    {"", "calibration edit axis", "none", "Calibration edit axis at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "calibration save", "none", "Calibration save", false, KeyMousePreset::Any, false, ""},
    {"", "calibration apply and track", "none", "Calibration apply and track", false, KeyMousePreset::Any, false, ""},
    {"", "calibration check mount", "none", "Calibration check mount", false, KeyMousePreset::Any, false, ""},
    {"", "calibration add vehicle", "none", "Calibration add vehicle", false, KeyMousePreset::Any, false, ""},
    {"", "calibration read joints", "none", "Calibration read joints", false, KeyMousePreset::Any, false, ""},
    {"", "calibration guidance", "none", "Calibration guidance", false, KeyMousePreset::Any, false, ""},
    {"", "calibration close", "none", "Calibration close", false, KeyMousePreset::Any, false, ""},
    {"INSPECTOR", "inspector observe", "none", "Inspector observe", false, KeyMousePreset::Any, false, ""},
    {"", "inspector reset", "none", "Inspector reset", false, KeyMousePreset::Any, false, ""},
    {"", "inspector export", "none", "Inspector export", false, KeyMousePreset::Any, false, ""},
    {"", "inspector close", "none", "Inspector close", false, KeyMousePreset::Any, false, ""},
    {"", "inspector joints", "none", "Inspector joints", false, KeyMousePreset::Any, false, ""},
    {"", "inspector controls", "none", "Inspector controls", false, KeyMousePreset::Any, false, ""},
    {"", "inspector inputs", "none", "Inspector inputs", false, KeyMousePreset::Any, false, ""},
    {"OWNERS", "owners close", "none", "Owners close", false, KeyMousePreset::Any, false, ""},
    {"", "owners checking", "none", "Owners checking", false, KeyMousePreset::Any, false, ""},
    {"", "owners all", "none", "Owners all at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "owners host", "none", "Owners host at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "owners player", "none", "Owners player at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "owners reload", "none", "Owners reload", false, KeyMousePreset::Any, false, ""},
    {"PASSES", "pass previous", "Alt+,", "Previous dig pass", false, KeyMousePreset::Any, false, ""},
    {"", "pass next", "Alt+.", "Next dig pass", false, KeyMousePreset::Any, false, ""},
    {"", "pass scan", "none", "Pass scan", false, KeyMousePreset::Any, false, ""},
    {"", "pass clear", "none", "Pass clear", false, KeyMousePreset::Any, false, ""},
    {"", "pass finished grade", "none", "Pass finished grade", false, KeyMousePreset::Any, false, ""},
    {"", "pass starting offset", "none", "Pass starting offset", false, KeyMousePreset::Any, false, ""},
    {"", "pass show working", "none", "Pass show working", false, KeyMousePreset::Any, false, ""},
    {"", "pass show finished", "none", "Pass show finished", false, KeyMousePreset::Any, false, ""},
    {"MACHINES", "picker close", "none", "Picker close", false, KeyMousePreset::Any, false, ""},
    {"", "picker enter machine", "none", "Picker enter machine at pointer", false, KeyMousePreset::Any, false, ""},
    {"", "slip more", "none", "Show more or less on the slip", false, KeyMousePreset::Any, false, ""},
    {"SETTINGS", "cycle excavator limiter", "none", "Cycle excavator limiter", false, KeyMousePreset::Any, false, ""},
    {"", "cycle track target", "none", "Cycle track target", false, KeyMousePreset::Any, false, ""},
    {"", "cycle hold grade handover cm", "none", "Cycle hold grade handover cm", false, KeyMousePreset::Any, false, ""},
    {"", "cycle loader capture cm", "none", "Cycle loader capture cm", false, KeyMousePreset::Any, false, ""},
    {"", "cycle bank units", "none", "Cycle crown and bank units", false, KeyMousePreset::Any, false, ""},
    {"", "cycle readout units", "none", "Cycle readout units", false, KeyMousePreset::Any, false, ""},
    {"", "cycle language", "none", "Cycle language", false, KeyMousePreset::Any, false, ""},
    {"", "cycle volume units", "none", "Cycle volume units", false, KeyMousePreset::Any, false, ""},
    {"", "cycle hud corner", "none", "Cycle hud corner", false, KeyMousePreset::Any, false, ""},
    {"", "cycle design vehicle", "none", "Cycle design vehicle", false, KeyMousePreset::Any, false, ""},
    {"", "cycle world side slopes", "none", "Cycle world side slopes", false, KeyMousePreset::Any, false, ""},
    {"", "cycle minimap lines", "none", "Cycle minimap lines", false, KeyMousePreset::Any, false, ""},
    {"", "cycle road curves", "none", "Cycle road curves", false, KeyMousePreset::Any, false, ""},
    {"", "cycle blades follow curves", "none", "Allow or disable S&D tracking", false, KeyMousePreset::Any, false, ""},
    {"", "cycle bank auto transition", "none", "Cycle bank auto transition", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting edit step", "none", "Edit edit step", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting undo steps", "none", "Edit max undo steps (1-500)", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting road half width", "none", "Edit grading half-width", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting curve radius", "none", "Edit default curve radius", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting curve stick spacing", "none", "Edit curve stick spacing", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting coverage wait s", "none", "Edit coverage wait", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting off plane tolerance m", "none", "Edit off-plane tolerance", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting bank angle deg", "none", "Edit default bank", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting bank max deg", "none", "Edit max auto bank", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting design speed kmh", "none", "Edit design speed", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting grade radius m", "none", "Edit grade radius", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting grade length m", "none", "Edit max grade length", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting bank runoff m", "none", "Edit bank runoff", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting bank runoff on tangent", "none", "Edit runoff on tangent", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting cut slope", "none", "Edit cut slope", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting fill slope", "none", "Edit fill slope", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting slope reach m", "none", "Edit slope reach", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting pad max edge m", "none", "Edit pad max edge", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting grade ok percent", "none", "Edit grade ok limit", false, KeyMousePreset::Any, false, ""},
    {"", "edit setting grade max percent", "none", "Edit grade max limit", false, KeyMousePreset::Any, false, ""},
    {"GUIDED TEST", "guide skip", "none", "Skip guide step", false, KeyMousePreset::Any, false, ""},
    {"", "guide next", "none", "Next guide step", false, KeyMousePreset::Any, false, ""},
    {"HEIGHT ENTRY", "height digit 0", "none", "Height digit 0", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 1", "none", "Height digit 1", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 2", "none", "Height digit 2", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 3", "none", "Height digit 3", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 4", "none", "Height digit 4", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 5", "none", "Height digit 5", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 6", "none", "Height digit 6", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 7", "none", "Height digit 7", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 8", "none", "Height digit 8", false, KeyMousePreset::Any, false, ""},
    {"", "height digit 9", "none", "Height digit 9", false, KeyMousePreset::Any, false, ""},
    {"", "height decimal", "none", "Height decimal", false, KeyMousePreset::Any, false, ""},
    {"", "height sign", "none", "Height sign", false, KeyMousePreset::Any, false, ""},
    {"", "height delete", "none", "Height delete", false, KeyMousePreset::Any, false, ""},
    {"", "height cancel", "none", "Height cancel", false, KeyMousePreset::Any, false, ""},
    {"", "height accept", "none", "Height accept", false, KeyMousePreset::Any, false, ""},
    {"RADIAL", "radial choose", "none", "Radial choose", false, KeyMousePreset::Any, false, ""},
    {"", "radial clear", "none", "Radial clear", false, KeyMousePreset::Any, false, ""},
    {"", "radial cancel", "none", "Radial cancel", false, KeyMousePreset::Any, false, ""},
    {"", "radial place", "none", "Radial place", false, KeyMousePreset::Any, false, ""},
    {"", "radial wheel up", "none", "Radial increase or next page", false, KeyMousePreset::Any, false, ""},
    {"", "radial wheel down", "none", "Radial decrease or previous page", false, KeyMousePreset::Any, false, ""},
    {"", "radial confirm colour", "none", "Radial confirm colour", false, KeyMousePreset::Any, false, ""},
};
inline std::string KeyLabel(std::string binding, bool shift) {
    if (binding.empty() || SameKey(binding.c_str(), "none")) return "none";
    // A setting can list several alternatives. Shift applies to each one.
    if (shift) {
        for (size_t pos = 0; pos < binding.size();) {
            auto next = binding.find(" / ", pos);
            if (binding.find("Shift+", pos) >= next) {
                size_t insert = pos;
                if (binding.compare(insert,5,"Ctrl+") == 0) insert += 5;
                if (binding.compare(insert,4,"Alt+") == 0) insert += 4;
                binding.insert(insert, "Shift+");
                if (next != std::string::npos) next += 6;
            }
            if (next == std::string::npos) break;
            pos = next + 3;
        }
    }
    return binding;
}
inline std::string ResolveKeySpec(const KeySpec& s, const MapInput& in) {
    if (!s.setting) {
        if (!strcmp(s.defaultKey,"Edit: Place stick / point")) return in.independent ? "Edit: Place point" : "Edit: Place stick";
        return s.defaultKey;
    }
    return KeyLabel(in.keyName ? in.keyName(s.setting) : std::string(s.defaultKey), s.shift);
}

// An empty response from a live host means the shortcut is disabled.
inline std::string BoundKey(const MapInput& in, const char* setting, bool shift = false) {
    std::string key;
    if (in.keyName) key = in.keyName(setting);
    else {
        for (const auto& spec : kKeySpecs)
            if (spec.setting && !strcmp(spec.setting, setting)) { key = spec.defaultKey; break; }
    }
    key = KeyLabel(key, shift);
    return key == "none" ? "" : key;
}
inline std::string KeyHint(const MapInput& in, const char* setting, bool shift = false) {
    const auto key = BoundKey(in, setting, shift);
    return key.empty() ? "unbound" : key;
}
inline std::string ShortcutSuffix(const MapInput& in, const char* setting) {
    const auto key = BoundKey(in, setting);
    return key.empty() ? "" : " (or " + key + ")";
}

// S&D points have their own editor and do not operate the game's stakes.
inline bool ShowKeySpec(const KeySpec& spec, const MapInput& in) {
    return (!in.independent || !spec.unavailableInProject ||
            (in.isMultiplayer && spec.setting && !strcmp(spec.setting,"group owners"))) &&
           (spec.mousePreset == KeyMousePreset::Any || spec.mousePreset == in.keyMouse);
}
inline const char* KeySpecAction(const KeySpec& spec, const MapInput& in) {
    if (!in.independent) return spec.what;
    if (!spec.setting) {
        if (!strcmp(spec.defaultKey, "Left-drag / Middle-drag")) return "move point or pan / always pan";
        if (!strcmp(spec.defaultKey, "Edit: Drag / Shift")) return "move point / snap to point or ring";
        if (!strcmp(spec.defaultKey, "Edit: Delete / Ctrl+D")) return "delete point / cancel or deselect";
        return spec.what;
    }
    if (!strcmp(spec.setting,"loop road")) return "close / open road loop";
    if (!strcmp(spec.setting,"place curve sticks")) return "new road from curve rings";
    if (!strcmp(spec.setting,"loop stick later")) return "swap loop points";
    if (!strcmp(spec.setting,"export design")) return "export S&D project and CAD";
    if (!strcmp(spec.setting,"import design")) return "add a shared design";
    if (!strcmp(spec.setting,"previous stake")) return "previous point";
    if (!strcmp(spec.setting,"next stake")) return "next point";
    if (!strcmp(spec.setting,"next colour")) return "next element";
    if (!strcmp(spec.setting,"nearest stake")) return "nearest point";
    if (!strcmp(spec.setting,"clear selection")) return "select no point";
    if (!strcmp(spec.setting,"level colour")) return "level the element";
    if (!strcmp(spec.setting,"delete stake")) return "delete the point";
    return spec.what;
}
inline const char* KeySpecGroup(const char* group, const MapInput& in) {
    if (in.independent && !strcmp(group,"SHARE & MP")) return "SHARE";
    if (in.independent && !strcmp(group,"EDIT STICKS")) return "EDIT POINTS";
    if (in.independent && !strcmp(group,"STAKEOUT & PICKING")) return "POINTS & PICKING";
    return group;
}

// A shifted variant and the right-mouse preset share their base setting.
inline bool EditableKey(const KeySpec& spec) {
    return spec.setting && !spec.shift && spec.mousePreset != KeyMousePreset::Right;
}
// Shift with a base shortcut still works when the player also assigns a direct button.
// Show both on one row next to the base action, not a second empty row in Field.
struct ShiftBinding { const char* base; const char* direct; };
inline constexpr ShiftBinding kShiftBindings[] = {
    {"show in world", "world depth toggle"}, {"volumes", "volume detail"}
};
inline const ShiftBinding* ShiftLink(const KeySpec& spec) {
    if (spec.setting && (spec.shift || spec.menu))
        for (const auto& link : kShiftBindings)
            if (!strcmp(spec.setting, spec.shift ? link.base : link.direct)) return &link;
    return nullptr;
}
// Additional actions the list offers. The others repeat one of these, change a set-once option or
// press a button in a panel that needs the mouse anyway. They still work, and stay listed, once assigned.
// dev/action_bindings.py reads this for the guide.
inline constexpr std::string_view kOffered[] = {
    // Field
    "world depth toggle", "cycle world side slopes", "volume detail", "grade transition up", "grade transition down",
    "to ground", "to road surface", "to road centre", "road width increase", "road width decrease",
    "leg width increase", "leg width decrease", "key card next", "key card previous", "open controls",
    // Map view and pointer
    "map zoom in", "map zoom out", "map pan west", "map pan east", "map pan north", "map pan south",
    "map fit", "map follow me", "map previous view", "map next view", "map fullscreen", "map focus mode",
    "map settings", "map key reference", "map primary", "map secondary", "map middle", "map add selection",
    "map ramp mark", "map drag point", "map box select", "vehicle turn left", "vehicle turn right",
    // Map modes and drawing
    "map edit", "map place point", "map move all", "map snap cycle", "map finish",
    "map undo point", "map cancel", "draw new road", "draw new pad", "measure points",
    // Panels and menus
    "map profile", "map check design", "map survey", "menu draw", "menu pads", "menu layers",
    // Layers and passes
    "layer contours", "layer satellite", "layer proposed", "layer grades", "layer cut fill", "layer vehicles",
    "pass previous", "pass next",
    // Radial
    "radial choose", "radial clear", "radial cancel", "radial place", "radial wheel up", "radial wheel down",
    "radial confirm colour",
};
inline bool Offered(const KeySpec& spec) {
    return !spec.menu || std::find(std::begin(kOffered),std::end(kOffered),spec.setting) != std::end(kOffered);
}
inline bool CommonControl(const KeySpec& spec) {
    if (!spec.menu || strcmp(spec.defaultKey,"none")) return true;
    const std::string_view name = spec.setting;
    return name == "map zoom in" || name == "map zoom out" || name == "map fit" ||
           name == "map follow me" || name == "map edit" || name == "layer contours" ||
           name == "to ground" || name == "to road surface";
}
inline const char* BindingAction(const KeySpec& spec, const MapInput& in) {
    if (in.keyMouse == KeyMousePreset::Right && !strcmp(spec.setting, "select target alternate"))
        return "clear selection (right mouse mode)";
    if (!strcmp(spec.setting,"world depth toggle")) return "Overlay type (depth / see-through)";
    if (!strcmp(spec.setting,"volume detail")) return "cut / fill detail";
    return KeySpecAction(spec, in);
}
inline const KeySpec* BindingSpec(const std::string& setting) {
    for (const auto& spec : kKeySpecs)
        if (EditableKey(spec) && setting == spec.setting) return &spec;
    return nullptr;
}
inline bool SettingNotice(std::string_view raw, ImFont* face, l10n::Line& out) {
    using namespace l10n;
    if (!raw.starts_with("Setting refused") && raw.find(" = ") == std::string_view::npos &&
        raw.find(" limited to ") == std::string_view::npos && raw.find(" clamped to ") == std::string_view::npos)
        return false;
    static constexpr notice_fields::Rule rules[] = {
        {ResultController,"ss"}, {ResultShortcut,"ss"}, {ResultGame,"s"},
        {ResultKeptValue,"sss"}, {ResultClampedValue,"sss"}, {ResultLimitedValue,"su"}, {ResultSavedValue,"ss"}
    };
    for (const auto& rule : rules) {
        std::string_view a[3]{};
        if (!notice_fields::Fields(raw,rule,a)) continue;
        const std::string name(a[0]);
        const std::string_view pattern(rule.msg.text[0]);
        if (pattern == ResultShortcut.text[0] || pattern == ResultController.text[0]) {
            const auto* binding = BindingSpec(name);
            const auto* action = binding ? FindCaption(binding->what) : nullptr;
            if (!action) { out = Format(rule.msg,face,{a[0],a[1]}); return true; }
            out = Compose(face,[&](Sentence& tr) {
                if (!tr.index) return std::string(raw);
                return tr(rule.msg,{tr(*action),a[1]});
            });
            return true;
        }
        auto* spec = settings_spec::FindSpec(name);
        if (!spec) for (const auto& entry : settings_spec::kSettings)
            if (a[0] == entry.label) { spec = &entry; break; }
        if (!spec && pattern == ResultGame.text[0]) { out = Format(rule.msg,face,{a[0]}); return true; }
        if (!spec) return false;
        const auto label = SettingCaption(*spec).label;
        out = Compose(face,[&](Sentence& tr) {
            if (!tr.index) return std::string(raw);
            if (pattern == ResultKeptValue.text[0]) {
                const std::string reason(a[1]);
                const auto* why = FindCaption(reason.c_str());
                if (!why || a[1] != why->text[0]) { tr.complete = false; return std::string(raw); }
                return tr(rule.msg,{tr(label),tr(*why),a[2]});
            }
            return tr(rule.msg,{tr(label),a[1],a[2]});
        });
        return true;
    }
    return false;
}

template<class Lookup>
inline void Refresh(AssignedKeys& all, Lookup value) {
    if (all.rows.empty())
        for (const auto& spec : kKeySpecs)
            if (EditableKey(spec)) all.rows.push_back({&spec,{},{}});
    for (auto& row : all.rows) {
        std::string raw = value(*row.spec);
        if (raw == row.raw) continue;
        row.keys = keybind::Alternatives(raw);
        std::erase_if(row.keys,[](const auto& key) { return key.key.empty(); });
        row.raw = std::move(raw);
    }
}
inline void Refresh(AssignedKeys& all, const MapInput& in) {
    Refresh(all,[&](const KeySpec& spec) {
        return in.bindingValue ? in.bindingValue(spec.setting) : std::string(spec.defaultKey);
    });
}
inline bool KeysClash(const KeySpec& spec, const keybind::Choice& choice, const KeySpec& other, const keybind::Choice& key) {
    const std::string_view name = spec.setting;
    if (!keybind::Overlap(choice,key) || name == other.setting) return false;
    // 3-button and 5-button controls are never active together.
    if (spec.mousePreset != KeyMousePreset::Any && other.mousePreset != KeyMousePreset::Any &&
        spec.mousePreset != other.mousePreset) return false;
    // HandleSlipKeys separates both the current Home pair and the older End pair.
    auto panel = [](std::string_view s) { return s == "show hud" || s == "show keys"; };
    return choice.shift == key.shift || !((panel(name) && !strcmp(other.setting,"cycle slip")) ||
                                          (name == "cycle slip" && panel(other.setting)));
}
// The first other action on the same shortcut. The editor refuses these unless the player clears
// the other one, but an INI edit or a new default in an update can still create one.
inline const KeySpec* Taken(const AssignedKeys& all, const KeySpec& spec, const keybind::Choice& choice) {
    for (const auto& row : all.rows)
        for (const auto& key : row.keys)
            if (KeysClash(spec,choice,*row.spec,key)) return row.spec;
    return nullptr;
}
// Every other action on the shortcut, for Clear other & save.
struct Displaced {
    const KeySpec* spec;
    std::string before, kept, lost; // INI text now, INI text without the clash, and the shortcuts that go
    bool Clearable() const { return kept != "none" || keybind::Check(spec->setting,{}).empty(); }
};
inline std::vector<Displaced> TakenBy(const AssignedKeys& all, const KeySpec& spec, const keybind::Choice& choice) {
    std::vector<Displaced> out;
    for (const auto& row : all.rows) {
        Displaced other{row.spec,row.raw,{},{}};
        for (const auto& key : row.keys) {
            const bool clash = KeysClash(spec,choice,*row.spec,key);
            auto& list = clash ? other.lost : other.kept;
            list += (list.empty() ? "" : " or ") + key.Text(!clash);
        }
        if (other.lost.empty()) continue;
        if (other.kept.empty()) other.kept = "none";
        out.push_back(std::move(other));
    }
    return out;
}
// Other actions sharing this action's keyboard, mouse and controller inputs.
using Duplicates = std::array<const KeySpec*,3>;
inline std::map<const KeySpec*,Duplicates> FindDuplicates(const AssignedKeys& all, const controller::Bindings* controllers) {
    std::map<const KeySpec*,Duplicates> found;
    for (const auto& row : all.rows)
        for (const auto& key : row.keys)
            if (const auto* other = Taken(all,*row.spec,key)) {
                auto& slot = found[row.spec][key.key.starts_with("Mouse")];
                if (!slot) slot = other;
            }
    if (controllers)
        for (const auto& [name,buttons] : controllers->byAction)
            for (const auto& [id,button] : buttons) {
                const auto other = controllers->Conflict(name,button);
                const auto* spec = other.empty() ? nullptr : BindingSpec(name);
                if (spec) found[spec][2] = BindingSpec(std::string(other));
            }
    return found;
}
inline void EditBinding(keybind::Editor& edit, const MapInput& in, const char* setting, bool gamepad = false) {
    edit = {};
    edit.setting = setting;
    edit.original = in.bindingValue ? in.bindingValue(setting) : BoundKey(in, setting);
    edit.Select(keybind::Alternatives(edit.original).front());
    edit.gamepad = gamepad;
    edit.input = in.typing ? keybind::Editor::Picker : keybind::Editor::Listening;
}

inline void RecordButton(keybind::Editor& edit, const MapInput& in) {
    using Editor = keybind::Editor;
    if (in.bindingStroke.cancel || ImGui::GetIO().AppFocusLost) edit.input = Editor::Ready;
    else if (edit.input == Editor::Listening && !in.buttonPress.device.empty()) {
        edit.button = in.buttonPress;
        edit.clearButton = false;
        edit.input = Editor::Releasing;
        edit.error.clear();
    } else if (edit.input == Editor::Releasing && !in.buttonHeld) edit.input = Editor::Ready;
}

inline void RecordBinding(keybind::Editor& edit, const keybind::Stroke& stroke) {
    using Editor = keybind::Editor;
    if (stroke.cancel || ImGui::GetIO().AppFocusLost) {
        edit.input = Editor::Releasing;
    } else if (edit.input == Editor::Listening && stroke.pressed) {
        if (!stroke.choice.Category()) {
            edit.error = "Unsupported key. Try another shortcut or use the picker.";
        } else {
            edit.Select(stroke.choice);
            edit.input = Editor::Releasing;
        }
    }
    if (edit.input == Editor::Releasing && !stroke.held) edit.input = Editor::Ready;
}

inline std::string DeviceButton(const MapInput& in, const controller::Button& b) {
    if (b.device.empty()) return "none";
    const auto name = in.deviceName ? in.deviceName(b) : std::string();
    // Identical model names are common on twin-stick rigs. Include the instance ID.
    const auto label = in.controllers ? in.controllers->Label(b) : b.Label();
    return label + "  [" + b.device + "]  " + name;
}
// Device names come from Windows and can use a different script than the UI.
inline ImFont* ControllerFont(const std::string& text) {
    auto* current = ImGui::GetFont();
    if (std::any_of(text.begin(),text.end(),[](unsigned char c) { return c >= 128; }) &&
        !l10n::Supports(current,text.c_str()))
        for (auto* face : ImGui::GetIO().Fonts->Fonts)
            if (face != current && l10n::Supports(face,text.c_str())) return face;
    return current;
}
// Reserve one selectable for the entire wrapped controller cell.
inline bool ControllerBindingCell(const std::string& text, float reserve = 0) {
    const char* begin = text.c_str();
    const char* end = begin + text.size();
    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x - reserve);
    const float height = ImGui::CalcTextSize(begin,end,false,width).y;
    const auto pos = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::Selectable("##controllerBinding",false,0,ImVec2(width,height));
    if (ImGui::IsItemVisible()) ImGui::RenderTextWrapped(pos,begin,end,width);
    return pressed;
}
inline void OpenControls(MapState& st, const char* setting = "") {
    st.focus = st.settingsOpen = false;
    st.keysOpen = st.controlsOpen = st.resetControlScroll = true;
    st.keyEditor = {};
    st.controlCategory.clear();
    snprintf(st.controlSearch, sizeof st.controlSearch, "%s", setting);
}

inline void Controls(MapState& st, const MapInput& in) {
    using namespace paper;
    const float k = S();
    const float width = ImGui::GetContentRegionAvail().x;
    // The host can use a dark theme. Keep both the popup and the table on paper.
    ImGui::PushStyleColor(ImGuiCol_Text, kInk);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, IM_COL32(94, 78, 44, 255));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, kPaper);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(250, 240, 202, 255));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(255, 247, 219, 255));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(255, 247, 219, 255));
    ImGui::PushStyleColor(ImGuiCol_Button, Col(kInk, .12f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Col(kInk, .20f));
    ImGui::PushStyleColor(ImGuiCol_Header, Col(kInk, .14f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Col(kInk, .10f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, Col(kInk, .20f));
    ImGui::SetNextItemWidth(std::min(280*k,width));
    if (ImGui::InputTextWithHint("##findAction",l10n::Display("Search all actions or bindings").get(),
                                 st.controlSearch,sizeof st.controlSearch)) st.resetControlScroll = true;
    if (width > 520*k) ImGui::SameLine();
    ImGui::SetNextItemWidth(std::min(210*k,ImGui::GetContentRegionAvail().x));
    const auto query = keybind::Compact(st.controlSearch);
    auto category = [&](const char* id) {
        if (!*id) return "Common & assigned";
        if (!strcmp(id,"!")) return "Duplicate shortcuts";
        return !strcmp(id,"*") ? "All actions" : KeySpecGroup(id,in);
    };
    Refresh(st.assignedKeys,in);
    const auto duplicates = FindDuplicates(st.assignedKeys,in.controllers);
    auto listed = [&](const KeySpec& spec) {
        if (Offered(spec) || (in.controllers && !in.controllers->For(spec.setting).empty())) return true;
        for (const auto& row : st.assignedKeys.rows)
            if (row.spec == &spec) return !row.keys.empty();
        return false;
    };
    if (ImGui::BeginCombo("##actionGroup",l10n::Display(category(st.controlCategory.c_str())).get())) {
        auto option = [&](const char* id) {
            if (ImGui::Selectable(l10n::Display(category(id),true).get(),st.controlCategory == id)) {
                st.controlCategory = id;
                st.resetControlScroll = true;
            }
        };
        option("");
        option("*");
        if (!duplicates.empty() || st.controlCategory == "!") option("!");
        ImGui::Separator();
        const char* section = "";
        bool added = false;
        for (const auto& spec : kKeySpecs) {
            if (*spec.group) { section = spec.group; added = false; }
            if (!added && EditableKey(spec) && listed(spec)) { option(section); added = true; }
        }
        ImGui::EndCombo();
    }
    if (!duplicates.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s",l10n::Display("Some shortcuts are used by more than one action. Choose Duplicate shortcuts in the list to review them.").get());
        ImGui::PopStyleColor();
    }
    ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, IM_COL32(218, 197, 134, 255));
    ImGui::PushStyleColor(ImGuiCol_TableRowBg, IM_COL32(249, 238, 197, 255));
    ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, kPaper);
    ImGui::PushStyleColor(ImGuiCol_TableBorderLight, kRule);
    ImGui::PushStyleColor(ImGuiCol_TableBorderStrong, kRule);
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(7*k, 3*k));
    const auto flags = ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                       ImGuiTableFlags_ScrollX | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings;
    if (ImGui::BeginTable("##controls",4,flags,ImVec2(0,285*k),std::max(770*k,width-ImGui::GetStyle().ScrollbarSize))) {
        if (st.resetControlScroll) {
            ImGui::SetScrollY(0);
            ImGui::SetScrollX(0);
            st.resetControlScroll = false;
        }
        ImGui::TableSetupScrollFreeze(1,1);
        ImGui::TableSetupColumn(l10n::Display("Action").get(),ImGuiTableColumnFlags_WidthStretch,2.6f);
        ImGui::TableSetupColumn(l10n::Display("Keyboard").get(),ImGuiTableColumnFlags_WidthStretch,1.3f);
        ImGui::TableSetupColumn(l10n::Display("Mouse").get(),ImGuiTableColumnFlags_WidthStretch,1.f);
        ImGui::TableSetupColumn(l10n::Display("Joystick / controller").get(),ImGuiTableColumnFlags_WidthStretch,2.7f);
        ImGui::TableHeadersRow();
        const bool common = st.controlCategory.empty() && query.empty();
        const bool filtered = !st.controlCategory.empty() && st.controlCategory != "*" && st.controlCategory != "!";
        const char* group = "";
        bool heading = false, any = false;
        for (const auto& row : kKeySpecs) {
            if (*row.group) {
                group = row.group;
                heading = true;
            }
            if (filtered && st.controlCategory != group) continue;
            const auto* link = ShiftLink(row);
            if (link ? !row.shift : !EditableKey(row) || !listed(row)) continue;
            const auto& spec = link ? *BindingSpec(link->direct) : row;
            const auto raw = in.bindingValue ? in.bindingValue(spec.setting) : std::string(spec.defaultKey);
            const auto shared = duplicates.find(&spec);
            if (st.controlCategory == "!" && shared == duplicates.end()) continue;
            if (common && !CommonControl(row) && (!in.controllers || in.controllers->For(spec.setting).empty()) &&
                (raw.empty() || SameKey(raw.c_str(),"none"))) continue;
            std::string keyboard, mouse, joystick, linkedStick;
            auto append = [](std::string& cell, const std::string& value) {
                if (!cell.empty()) cell += " / ";
                cell += value;
            };
            auto shortcuts = [&](const std::string& value, bool shift) {
                for (auto option : keybind::Alternatives(value)) {
                    if (option.key.empty()) continue;
                    if (shift) option.shift = true;
                    append(option.key.starts_with("Mouse") ? mouse : keyboard, option.Text());
                }
            };
            auto controllerLines = [&](const char* setting, bool linked) {
                if (!in.controllers) return;
                for (const auto& [id,button] : in.controllers->For(setting)) {
                    if (!joystick.empty()) joystick += '\n';
                    const auto line = (linked ? "Shift+" : "") + DeviceButton(in,button);
                    joystick += line;
                    if (linked) linkedStick += (linkedStick.empty() ? "" : "\n") + line;
                }
            };
            shortcuts(raw,false);
            controllerLines(spec.setting,false);
            if (link) {
                shortcuts(in.bindingValue ? in.bindingValue(link->base) : row.defaultKey,true);
                controllerLines(link->base,true);
            }
            const auto label = BindingAction(spec,in);
            const auto section = KeySpecGroup(group,in);
            if (!query.empty()) {
                std::string terms = std::string(section) + spec.setting + label + keyboard + mouse + joystick;
                if (l10n::language) {
                    terms += l10n::Caption(section,ImGui::GetFont()).text;
                    terms += l10n::Caption(label,ImGui::GetFont()).text;
                }
                if (keybind::Compact(terms).find(query) == std::string::npos) continue;
            }
            // Delay the full-width band until the first match, even if the first action was filtered out.
            if (heading) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None, 21*k);
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, kInk);
                if (ImGui::TableSetColumnIndex(0)) {
                    Font f(fBlack,kCaps);
                    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240,226,180,255));
                    ImGui::TextUnformatted(l10n::Display(section).get());
                    ImGui::PopStyleColor();
                }
                heading = false;
            }
            any = true;
            ImGui::PushID(spec.setting);
            ImGui::TableNextRow();
            if (ImGui::TableSetColumnIndex(0)) {
                ImGui::TextWrapped("%s",l10n::Display(label).get());
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s / %s",section,spec.setting);
                if (!strcmp(spec.setting,"follow curves") && !in.trackingControl.empty()) {
                    ImGui::PushStyleColor(ImGuiCol_Text,kRed);
                    l10n::ShowLine(l10n::VehicleShortcut,{in.trackingShortcut,in.trackingControl},true);
                    ImGui::PopStyleColor();
                }
            }
            for (int column=1; column<=3; ++column) {
                if (!ImGui::TableSetColumnIndex(column)) continue;
                const auto& text = column==1 ? keyboard : column==2 ? mouse : joystick;
                std::string visible = text.empty() || text=="none" ? "Assign" : text;
                ImGui::PushID(column);
                const bool controllerCell = column == 3 && !joystick.empty();
                if (controllerCell) ImGui::PushFont(ControllerFont(visible),0);
                const auto* other = shared == duplicates.end() ? nullptr : shared->second[column-1];
                if (other) ImGui::PushStyleColor(ImGuiCol_Text, kRed);
                bool pressed = false;
                if (controllerCell) {
                    if (in.controllers) for (const auto& [id,button] : in.controllers->For(spec.setting)) {
                        ImGui::PushID(id.c_str());
                        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
                        const float clearWidth = ImGui::CalcTextSize(l10n::Display("Clear").get()).x + 2*ImGui::GetStyle().FramePadding.x;
                        pressed |= ControllerBindingCell(DeviceButton(in,button),clearWidth + ImGui::GetStyle().ItemSpacing.x);
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s",visible.c_str());
                        ImGui::SameLine();
                        ImGui::SetCursorPosX(right - clearWidth);
                        ImGui::PushStyleColor(ImGuiCol_Text, kInk);
                        if (ImGui::SmallButton((std::string(l10n::Display("Clear").get()) + "###clear").c_str())) {
                            MapEvent e{MapEvent::BindController};
                            e.name = spec.setting;
                            e.value = "-" + button.Encode();
                            st.events.push_back(std::move(e));
                        }
                        ImGui::PopStyleColor();
                        ImGui::PopID();
                    }
                    if (!linkedStick.empty()) pressed |= ControllerBindingCell(linkedStick);
                } else pressed = ImGui::Selectable(l10n::Display(visible.c_str(),true).get());
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s",visible.c_str());
                if (other) {
                    l10n::ShowLine(l10n::UiBindDuplicate,{l10n::Display(BindingAction(*other,in)).get()},true);
                    ImGui::PopStyleColor();
                }
                if (pressed) {
                    auto& edit = st.keyEditor;
                    EditBinding(edit,in,spec.setting,column==3);
                    // Switching back from a controller must also preserve other device bindings.
                    edit.slot = column == 2 ? 2 : 1;
                    edit.Select({});
                    for (const auto& old : keybind::Alternatives(raw))
                        if (old.key.starts_with("Mouse") == (edit.slot == 2)) { edit.Select(old); break; }
                    if (edit.slot == 2) edit.group = keybind::Choice{"Mouse3"}.Category();
                }
                if (controllerCell) ImGui::PopFont();
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        if (!any) { ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(l10n::Display("No matching actions").get()); }
        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(16);
}
inline void DrawBindingEditor(MapState& st, const MapInput& in) {
    using namespace paper;
    using Editor = keybind::Editor;
    auto& edit = st.keyEditor;
    const float width = ImGui::GetContentRegionAvail().x;
    float used = 0;
    const auto& spec = *BindingSpec(edit.setting);
    const char* device = edit.gamepad ? "Joystick / controller" : edit.slot == 2 ? "Mouse" : "Keyboard";
    ImGui::TextWrapped("%s  /  %s", l10n::Display(device).get(), l10n::Display(BindingAction(spec,in)).get());
    if (const auto* link = ShiftLink(spec))
        CaptionNote(!strcmp(link->base,"show in world") ?
            "Shift + design in world also toggles overlay type. This cell sets an extra shortcut." :
            "Shift + cut / fill volumes also toggles detail. This cell sets an extra shortcut.");
    CaptionNote("Radial mouse preset (saves immediately)");
    ImGui::BeginDisabled(edit.input == Editor::Releasing);
    for (const auto& choice : kRadialChoices) {
        const bool active = in.keyMouse == choice.preset;
        if (Tool(choice.label, active, width, &used) && !active) {
            MapEvent e{MapEvent::Setting};
            e.name = "radial mouse";
            e.value = choice.value;
            st.events.push_back(std::move(e));
            if (edit.input == Editor::Listening) edit.input = Editor::Ready;
        }
    }
    ImGui::EndDisabled();
    const auto mouse = in.keyMouse == KeyMousePreset::Off ? "off" :
        in.keyMouse == KeyMousePreset::Right ? "Right mouse" :
        KeyHint(in, in.keyMouse == KeyMousePreset::Five ? "select target" : "select target alternate");
    l10n::ShowLine(l10n::UiBindHold, {mouse, KeyHint(in,"radial key")}, true);
    Rule();
    auto& c = edit.draft;
    const auto before = c.Text();
    used = 0;
    if (in.controllers) {
        ImGui::BeginDisabled(in.typing || edit.input == Editor::Releasing);
        if (Tool("Joystick / controller##device",edit.gamepad,width,&used)) {
            edit.gamepad = true;
            edit.input = Editor::Listening;
            edit.error.clear();
        }
        ImGui::EndDisabled();
    }
    if (edit.gamepad && in.controllers) {
        ImGui::BeginDisabled(edit.input == Editor::Releasing);
        if (Tool(edit.slot == 2 ? "Mouse##device" : "Keyboard##device",false,width,&used)) {
            edit.gamepad = false;
            edit.input = Editor::Ready;
            edit.error.clear();
        }
        ImGui::EndDisabled();
        if (edit.input == Editor::Listening)
            CaptionNote(in.deviceCount ? "Press a button or a D-pad direction. Esc stops listening." :
                                  "No controller detected. Connect one or press Esc to stop listening.");
        else if (edit.input == Editor::Releasing) CaptionNote("Release the button to continue.");
        else CaptionNote("Click Joystick / controller to listen again.");
        CaptionNote("Choose a spare button. Dirt Town can still use it. Keyboard and mouse shortcuts stay active after saving.");
        CaptionNote("A new button replaces the direct shortcut for that controller.");
        if (!in.controllers->For(edit.setting).empty()) CaptionNote("Direct controller shortcuts");
        for (const auto& [id,button] : in.controllers->For(edit.setting)) {
            const auto name = DeviceButton(in,button);
            ImGui::PushFont(ControllerFont(name),0);
            ImGui::TextWrapped("%s",name.c_str());
            ImGui::PopFont();
            const auto clear = "Clear##controller" + id;
            ImGui::BeginDisabled(edit.input == Editor::Releasing);
            float rowUsed = 0;
            if (LocalTool(clear.c_str(),l10n::UiBindControllerClear,edit.clearButton && edit.button == button,width,&rowUsed)) {
                edit.button = button;
                edit.clearButton = true;
                edit.input = Editor::Ready;
                edit.error.clear();
            }
            ImGui::EndDisabled();
        }
        const auto current = in.controllers->Get(edit.setting,edit.button.device);
        const auto conflicts = edit.clearButton ? std::vector<std::string_view>{} :
                               in.controllers->Conflicts(edit.setting,edit.button);
        if (!conflicts.empty()) {
            std::string names;
            for (const auto conflict : conflicts) {
                const std::string name(conflict);
                const auto* other = BindingSpec(name);
                const auto label = other ? BindingAction(*other,in) : name;
                names += (names.empty() ? "" : ", ") + std::string(l10n::Display(label.c_str()).get());
            }
            l10n::ShowLine(l10n::UiBindControllerConflict,{names},true);
        }
        const auto beforeButton = current.device.empty() ? "none" : DeviceButton(in,current);
        const auto afterButton = edit.clearButton || edit.button.device.empty() ? "none" : DeviceButton(in,edit.button);
        if (!edit.button.device.empty()) {
            ImGui::PushFont(ControllerFont(beforeButton + afterButton),0);
            l10n::ShowLine(l10n::UiBindCurrent, {beforeButton,afterButton}, true);
            ImGui::PopFont();
        }
        if (!edit.error.empty()) ImGui::TextWrapped("%s", l10n::Display(edit.error.c_str()).get());
        used = 0;
        ImGui::BeginDisabled(edit.input == Editor::Releasing);
        ImGui::BeginDisabled(edit.Capturing() || edit.button.device.empty() || !conflicts.empty() ||
                             (edit.clearButton ? current != edit.button : current == edit.button));
        if (Tool("Save##controller",true,width,&used)) {
            MapEvent e{MapEvent::BindController};
            e.name = edit.setting;
            e.value = (edit.clearButton ? "-" : "") + edit.button.Encode();
            st.events.push_back(std::move(e));
        }
        ImGui::EndDisabled();
        if (!conflicts.empty()) {
            ImGui::BeginDisabled(edit.Capturing());
            if (Tool("Clear other & save##controller",true,width,&used)) {
                MapEvent e{MapEvent::BindController};
                e.name = edit.setting;
                e.value = "+" + edit.button.Encode();
                st.events.push_back(std::move(e));
            }
            ImGui::EndDisabled();
        }
        if (Tool("Cancel##controller",false,width,&used)) edit = {};
        ImGui::EndDisabled();
        return;
    }
    ImGui::BeginDisabled(edit.input == Editor::Releasing);
    ImGui::BeginDisabled(in.typing);
    if (Tool(edit.input == Editor::Listening ? "Stop listening##record" : "Press a key##record",
             edit.input == Editor::Listening, width, &used)) {
        edit.input = edit.input == Editor::Listening ? Editor::Ready : Editor::Listening;
        edit.error.clear();
    }
    ImGui::EndDisabled();
    if (Tool("Pick from list##picker", edit.input == Editor::Picker, width, &used)) {
        edit.input = Editor::Picker;
        edit.error.clear();
    }
    ImGui::EndDisabled();
    if (edit.input == Editor::Listening) {
        CaptionNote(edit.slot == 2 ? "Choose Mouse3, Mouse4 or Mouse5." : "Choose a keyboard shortcut.");
        CaptionNote("Hold Ctrl, Alt or Shift for a combination.");
        CaptionNote("Esc stops listening. Use Save to apply the new shortcut.");
    } else if (edit.input == Editor::Releasing) {
        CaptionDim("Release the shortcut to continue.", kInk);
    } else if (edit.input == Editor::Picker) {
        used = 0;
        if (Tool("Ctrl##mod", c.ctrl, width, &used)) c.ctrl = !c.ctrl;
        if (Tool("Alt##mod", c.alt, width, &used)) c.alt = !c.alt;
        if (Tool("Shift##mod", c.shift, width, &used)) c.shift = !c.shift;
        used = 0;
        for (const auto& group : keybind::groups)
            if (BarTool(group.label, edit.group == &group, width, &used)) edit.group = &group;
        used = 0;
        for (const auto& key : edit.group->keys)
            if (Tool(key.c_str(), key == c.key, width, &used, nullptr, false, false, {key.c_str(), fBold})) c.key = key;
    }
    Rule();
    if (before != c.Text()) edit.error.clear();
    const auto updated = keybind::ReplaceSlot(edit.original,edit.slot,c);
    l10n::ShowLine(l10n::UiBindCurrent, {edit.original.empty() ? "none" : edit.original.c_str(), (edit.slot ? updated : c.Text()).c_str()}, true);
    auto problem = keybind::Check(edit.setting,c);
    if (c.key.empty() && updated != "none") problem.clear();
    if (edit.slot && !c.key.empty() && c.key.starts_with("Mouse") != (edit.slot==2))
        problem = edit.slot == 2 ? "Choose Mouse3, Mouse4 or Mouse5." : "Choose a keyboard shortcut.";
    if (keybind::Alternatives(updated).size() > 4) problem = "This action already has four shortcuts.";
    Refresh(st.assignedKeys,in);
    const auto taken = problem.empty() && !c.key.empty() ? TakenBy(st.assignedKeys,spec,c) : std::vector<Displaced>{};
    const bool canTake = !taken.empty() && std::all_of(taken.begin(),taken.end(),[](const auto& other) { return other.Clearable(); });
    const bool invalid = !problem.empty() || !taken.empty();
    if (problem.empty()) problem = edit.error;
    if (!taken.empty()) {
        std::string names;
        for (const auto& other : taken) {
            names += (names.empty() ? "" : ", ") + std::string(l10n::Display(BindingAction(*other.spec,in)).get());
            // Ctrl+Shift+F3 also clashes with Ctrl+F3. Say which one goes when it differs.
            if (other.lost != c.Text()) names += " (" + other.lost + ")";
        }
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        l10n::ShowLine(canTake ? l10n::UiBindTakenClear : l10n::UiBindTaken,{names},true);
        if (!edit.error.empty()) ImGui::TextWrapped("%s", l10n::Display(edit.error.c_str()).get());
        ImGui::PopStyleColor();
    } else if (!problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s", l10n::Display(problem.c_str()).get());
        ImGui::PopStyleColor();
    } else if (!edit.slot && keybind::Alternatives(edit.original).size() > 1)
        CaptionNote("Saving replaces all shortcuts for this action. Use the INI to keep multiple shortcuts.");
    used = 0;
    ImGui::BeginDisabled(edit.input == Editor::Releasing);
    ImGui::BeginDisabled(invalid || edit.input == Editor::Listening);
    if (Tool("Save##binding",true,width,&used)) {
        MapEvent e{MapEvent::Rebind};
        e.name = edit.setting;
        e.value = updated;
        st.events.push_back(std::move(e));
    }
    ImGui::EndDisabled();
    if (canTake) {
        ImGui::BeginDisabled(edit.input == Editor::Listening);
        if (Tool("Clear other & save##binding",true,width,&used)) {
            MapEvent e{MapEvent::Rebind};
            e.name = edit.setting;
            e.value = updated;
            e.takeKey = c.Text(true);
            st.events.push_back(std::move(e));
        }
        ImGui::EndDisabled();
    }
    if (Tool("Default##binding",false,width,&used)) {
        auto reset = keybind::Parse(BindingSpec(edit.setting)->defaultKey);
        if (edit.slot && reset.key.starts_with("Mouse") != (edit.slot==2)) reset = {};
        edit.Select(reset);
        edit.input = Editor::Ready;
    }
    ImGui::BeginDisabled(edit.setting == "show map" && keybind::ReplaceSlot(edit.original,edit.slot,{}) == "none");
    if (Tool("Clear##binding",false,width,&used)) { edit.Select({}); edit.input = Editor::Ready; }
    ImGui::EndDisabled();
    if (Tool("Cancel##binding",false,width,&used)) edit = {};
    ImGui::EndDisabled();
}

inline void DrawKeyReferenceRow(const KeySpec& spec, const MapInput& in, MapState* controls = nullptr) {
    using namespace paper;
    const float k = S(), left = ImGui::GetCursorPosX();
    const float width = ImGui::GetContentRegionAvail().x;
    const float keySlot = std::min(186 * k, width * 0.52f);
    const std::string key = ResolveKeySpec(spec, in);
    bool inlineKey;
    ImGui::PushTextWrapPos(left + width);
    {
        Font f(fMonoBold, kSmall);
        const float keyWidth = ImGui::CalcTextSize(key.c_str()).x;
        inlineKey = keyWidth <= keySlot;
        if (inlineKey) ImGui::SetCursorPosX(left + keySlot - keyWidth);
        ImGui::PushStyleColor(ImGuiCol_Text, key == "none" ? kMuted : kInk);
        if (controls && spec.setting && inlineKey) {
            ImGui::PushID(spec.setting);
            if (ImGui::Selectable(key.c_str(), false, 0, ImVec2(keyWidth, ImGui::GetTextLineHeight()))) {
                // Use the same device picker as Settings rather than replacing all shortcuts.
                const auto* link = ShiftLink(spec);
                OpenControls(*controls,link ? link->direct : spec.setting);
            }
            Tip("Change this shortcut");
            ImGui::PopID();
        } else ImGui::TextUnformatted(key.c_str());
        ImGui::PopStyleColor();
    }
    if (inlineKey) ImGui::SameLine(0, 10 * k);
    {
        Font f(fLabel, kSmall);
        ImGui::TextUnformatted(l10n::Display(KeySpecAction(spec, in)).get());
    }
    ImGui::PopTextWrapPos();
}

inline void DrawKeyReference(const MapInput& in, MapState* controls = nullptr) {
    using namespace paper;
    const float k = S();
    const float width = std::min(ImGui::GetContentRegionAvail().x, 880 * k);
    const int columns = width >= 860 * k ? 2 : 1;
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(14 * k, 0));
    ImGui::PushStyleColor(ImGuiCol_TableBorderLight, kRule);
    if (ImGui::BeginTable("##map_keys_table", columns,
                          ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV |
                          ImGuiTableFlags_NoPadOuterX | ImGuiTableFlags_NoSavedSettings,
                          ImVec2(width, 0))) {
        ImGui::TableNextColumn();
        bool firstGroup = true;
        const char* group = nullptr;
        for (const auto& spec : kKeySpecs) {
            if (spec.group[0]) group = spec.group;
            if (!ShowKeySpec(spec, in)) continue;
            // The quick reference shows assigned commands. Controls lists every action.
            if (spec.menu && BoundKey(in,spec.setting).empty()) continue;
            if (columns == 2 && group && std::strcmp(group, "EDIT STICKS") == 0) {
                ImGui::TableNextColumn();
                firstGroup = true;
            }
            if (group) {
                if (!firstGroup) Rule();
                firstGroup = false;
                Font f(fBlack, kCaps);
                ImGui::TextUnformatted(l10n::Display(KeySpecGroup(group, in)).get());
                group = nullptr;
            }
            DrawKeyReferenceRow(spec, in, controls);
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

// closing the map leaves EDIT mode: nothing held, nothing armed, MOVE ALL off
inline void LeaveEdit(MapState& st) {
    st.ruler = {};
    st.edit = false; st.moveAll = false; st.placeStick = false; st.connectFrom = {}; st.drag = StickDrag(); st.all = AllDrag(); st.box = BoxDrag();
    st.continueRoad.reset(); st.profileDragging = false; st.copyConfirmUntil = 0; st.CancelPlantPreview();
    st.clearArm = -1; st.clearAllArm = false; st.delArm = 0; st.pen = Pen(); st.pendingPen.reset(); st.pendingPenId = 0; st.focus = false;
}

// full screen on / off: on keeps the window's place to go back to; off puts it back there next frame
inline void ToggleFull(MapState& st) {
    if (!st.full) { st.winBack = st.win; st.full = true; }
    else { st.full = false; st.winSet = st.winBack; }
}
// ---- NEW ROAD / NEW PAD: what the player did this frame (PenIn), and what the tool makes of it. No ImGui in here.
struct PenIn {
    bool cursor = false; double cx = 0, cz = 0;          // the cursor is on the map, and where (game metres)
    double reach = 3;                                    // snap reach in metres (a few pixels at this zoom)
    double now = 0;                                      // seconds, for how long a message stays
    bool click = false, dbl = false, rclick = false, mclick = false;     // left click (dbl: double-click), right click (cancel), middle click (confirm/finish)
    bool tab = false, enter = false, esc = false, back = false;
    bool alt = false, ctrl = false, shift = false;
};
inline void PenNote(Pen& p, const std::string& s, double now) {
    p.note = s; p.noteMessage = {}; p.noteUntil = now + 4;
}
inline void PenNote(Pen& p, l10n::Message msg, double now) {
    PenNote(p, msg.text[0], now);
    p.noteMessage = msg;
}
// a Lock button (0 length, 1 grade, 2 height, 3 bearing): on, at the value the preview showed (the cursor's last
// point on the map), or off. Refused, with a note, when no preview of the next point has been seen since the drawing
// last changed (it would lock 0 m / 0 % / H 0 / 0 deg).
inline bool PenToggleLock(Pen& pen, int i, double now) {
    bool* flag = i == 0 ? &pen.locks.length : i == 1 ? &pen.locks.grade : i == 2 ? &pen.locks.elev : &pen.locks.bearing;
    if (*flag) { *flag = false; if (pen.lockSel == i) pen.lockSel = -1; return true; }
    const dtools::Placement& pl = pen.seen;
    const bool fresh = pen.haveSeen && pen.seenDraft == pen.draft.size();
    if (!fresh || (i != 2 && !pl.haveFrom) || (i == 2 && !std::isfinite(pl.y))) {
        PenNote(pen, i == 2 || !pen.draft.empty() ? l10n::RoadPreviewFirst : l10n::RoadStartFirst, now);
        return false;
    }
    *flag = true; pen.lockSel = i;
    if (i == 0) pen.locks.lengthM = std::max(0.5, std::round(pl.length * 100) / 100);
    else if (i == 1) pen.locks.gradePct = std::round(pl.grade * 10) / 10;
    else if (i == 2) pen.locks.elevM = std::round(pl.y * 100) / 100;
    else pen.locks.bearingDeg = std::round(pl.bearing);
    return true;
}
inline bool ParseRange(const char* input, double& value, double low, double high) {
    char* end = nullptr;
    value = std::strtod(input, &end);
    return end != input && !*end && std::isfinite(value) && value >= low && value <= high;
}
// Text controls use display units. Both design backends receive the same metric events.
inline std::string LengthField(double metres, const char* metricFormat = "%.12g") {
    if (readout::standard) return settings_spec::FormatNum(readout::Length(metres), 2);
    char buf[64];
    snprintf(buf, sizeof buf, metricFormat, metres);
    return buf;
}
// What one press of the bend's radius buttons changes, such as "+3 m". Empty when it changes nothing: the button is
// then off and keeps its word. capR: the most the legs allow (0: unknown).
inline std::string RadiusChange(double radius, double capR, int dir, bool metre) {
    double to = align::StepRadius(radius, dir, metre);
    if (capR >= align::kMinEditR) to = std::min(to, capR);
    const double by = (to - radius) * dir;
    if (!(by > 1e-6)) return "";
    return (dir > 0 ? "+" : "-") + settings_spec::FormatNum(std::max(readout::Length(by), 0.01), 2) + " " + readout::Unit();
}
inline std::string MetricInput(const char* text, bool speed = false) {
    if (!readout::standard) return text;
    double value;
    if (!settings_spec::ParseNumber(text, &value)) return "";
    const double metric = speed ? readout::Kmh(value) : readout::Metres(value);
    if (!std::isfinite(metric)) return "";
    return settings_spec::FormatNum(metric, 9);
}
// Accepting a rounded field must not move the design or push a limit out of range.
inline std::string MetricLengthInput(const char* text, double original) {
    if (readout::standard && std::isfinite(original) && LengthField(original) == text)
        return settings_spec::FormatNum(original, 9);
    return MetricInput(text);
}
inline bool ParseBankAngle(const char* input, double& pct, bool percent = false) {
    if (percent) return ParseRange(input, pct, 0, bank::kMaxBankPct);
    double deg;
    if (!ParseRange(input, deg, 0, bank::kMaxBankDeg)) return false;
    pct = bank::DegToPct(deg);
    return true;
}

inline bool PenEnterLock(Pen& pen, int i, const char* input) {
    char* end = nullptr;
    const double value = std::strtod(input, &end);
    if (end == input || *end || !std::isfinite(value) || (i != 2 && pen.draft.empty())) return false;
    if (i == 0) {
        const double metres = readout::standard && pen.locks.length && LengthField(pen.locks.lengthM) == input
            ? pen.locks.lengthM : readout::Metres(value);
        if (metres < 0.5) return false;
        pen.locks.lengthM = metres;
        pen.locks.length = true;
    } else if (i == 1) {
        if (std::fabs(value) > 100) return false;
        pen.locks.gradePct = value;
        pen.locks.grade = true;
        pen.locks.elev = false;
    } else if (i == 2) {
        if (!readout::standard || !pen.locks.elev || LengthField(pen.locks.elevM) != input)
            pen.locks.elevM = readout::Metres(value);
        pen.locks.elev = true;
    } else if (i == 3) {
        if (value < 0 || value > 360) return false;
        pen.locks.bearingDeg = value == 360 ? 0 : value;
        pen.locks.bearing = true;
    } else return false;
    pen.lockSel = i;
    return true;
}
inline double NormalizeAngleDeg(double deg) {
    if (!std::isfinite(deg)) return 0.0;
    double a = std::fmod(std::fmod(deg, 360.0) + 360.0, 360.0);
    if (a >= 360.0 - 1e-9 || a < 1e-9) a = 0.0;
    return a;
}
// the tool off; what the player set (snap, grid, pad mode ...) stays for the next feature
inline void PenEnd(Pen& p) { p.kind = 0; p.target = {}; p.draft.clear(); p.haveSeen = p.atClick = false; p.locks = dtools::Locks(); p.lockSel = -1; p.pick.Reset(); p.reqFinish = p.reqBack = p.reqReverse = p.reqLevel = false; p.reqOffset = 0; }
inline void PenExit(MapState& st, bool keepPending = false) {
    if (!keepPending) { st.pendingPen.reset(); st.pendingPenId = 0; }
    const bool restore = st.pen.returnToEdit;
    st.pen.returnToEdit = false;
    PenEnd(st.pen);
    if (restore) st.edit = true;
}
inline void PenFinishResult(MapState& st, uint64_t id, bool retry) {
    if (!id || id != st.pendingPenId || !st.pendingPen) return;
    if (retry) { st.pen = std::move(*st.pendingPen); st.edit = false; }
    st.pendingPen.reset(); st.pendingPenId = 0;
}
inline void PenStart(MapState& st, int kind) {
    st.pendingPen.reset(); st.pendingPenId = 0;
    if (st.pen.kind == kind) { PenExit(st); return; }                     // the button again: off (land back in the mode it started in)
    const bool wasEdit = st.edit || st.pen.returnToEdit;
    st.edit = false; st.moveAll = false; st.placeStick = false; st.connectFrom = {}; st.drag = StickDrag(); st.all = AllDrag(); st.box = BoxDrag();
    st.clearArm = -1; st.clearAllArm = false; st.delArm = 0;
    PenEnd(st.pen); st.pen.kind = kind; st.pen.returnToEdit = wasEdit; st.pen.note.clear();
}
constexpr double kGridSteps[5] = {0, 1, 2, 5, 10};
// the status bar's right side (Wave 6.4): the tool in use and what snapping will do. No ImGui in here.
inline const char* StatusMode(const MapState& st) {
    if (st.ruler.Active()) return "MEASURE";
    return st.pen.kind == 1 ? "NEW ROAD" : st.pen.kind == 2 ? "NEW PAD" : st.moveAll ? "MOVE ALL" : st.placeStick ? "PLACE STICK" : st.edit ? "EDIT" : "VIEW";
}
// "" when nothing snaps in this mode (VIEW without a drag)
inline std::string StatusSnap(const MapState& st, bool alt, bool shift, bool ringSnapped) {
    if (st.ruler.Active()) return st.ruler.mode == Ruler::Points ? "points" : "road";
    if (st.pen.kind) {
        if (!st.pen.snap) return "off";
        if (alt) return "off (Alt held)";
        const int g = std::clamp(st.pen.gridIdx, 0, 4);
        if (!g) return "on";
        char t[32]; snprintf(t, sizeof t, "on, grid %.4g %s", readout::Length(kGridSteps[g]), readout::Unit()); return t;
    }
    if (st.drag.on && !st.drag.many) return ringSnapped ? "ring" : shift ? "rings (Shift)" : "Shift: rings";
    if (st.edit && !st.moveAll) return "Shift: rings";
    return "";
}

// Keep all precision, rounding, signs and units in the drawing code.
inline l10n::Line ImportSummary(const ImportItem& file, ImFont* face) {
    using namespace l10n;
    if (file.parts.empty()) {
        if (file.verdict < 0) return Compose(face, [&](Sentence& tr) { return result_text::Reader(tr,file.about); });
        auto c = Caption(file.about.c_str(), face);
        return {c.text, c.font};
    }
    return Compose(face, [&](Sentence& tr) {
        if (!tr.index) return file.about;
        std::string parts;
        for (const auto& p : file.parts) {
            if (!parts.empty()) parts += ", ";
            parts += tr(UiImportGroup, {stake::kStickCol[p.area], tr(!p.road ? LegendPad : p.loop ? UiImportLoop : LegendRoad),
                                        std::to_string(p.count)});
        }
        return tr(UiImportSummary, {file.site.empty() ? tr(UiImportSite) : file.site,
            file.exported.empty() ? "" : ", " + file.exported, std::to_string(file.stakes), parts});
    });
}

inline l10n::Line SlipBankText(std::string_view value) {
    using namespace l10n;
    const auto gap = value.find(' ');
    if (gap != value.npos) {
        const auto angle = value.substr(0, gap);
        const auto word = angle == SlipLevel.text[0] ? SlipLevel : SlipCrown;
        for (auto mode : {SlipBankSet, SlipBankAuto, SlipBankDefault}) {
            if (value.substr(gap + 1) != mode.text[0]) continue;
            return Compose(paper::fMonoBold, [&](Sentence& t) {
                return (angle == word.text[0] ? t(word) : std::string(angle)) + " " + t(mode);
            });
        }
    }
    return {std::string(value), paper::fMonoBold};
}

inline l10n::Line SlipBankDetail(std::string_view text) {
    using namespace l10n;
    constexpr std::string_view outside = "outside +", speed = "R below min for ", radius = " (R min ";
    if (text.starts_with(outside)) {
        const auto at = text.find(" at ", outside.size());
        if (at != text.npos) return Format(SlipOutsideRise, paper::fLabel,
            {text.substr(outside.size(), at - outside.size()), text.substr(at + 4)});
    }
    if (text.starts_with(speed) && text.ends_with(')')) {
        const auto at = text.find(radius, speed.size());
        if (at != text.npos) return Format(SlipRadiusWarn, paper::fLabel,
            {text.substr(speed.size(), at - speed.size()), text.substr(at + radius.size(), text.size() - at - radius.size() - 1)});
    }
    return {std::string(text), paper::fLabel};
}
inline l10n::Line LegReading(double run, double slope, turn::Band band, ImFont* face, const char* gap) {
    char text[64];
    snprintf(text, sizeof text, "%.1f %s  %+.1f%%", readout::Length(run), readout::Unit(), slope);
    if (band == turn::Works) return {text, face};
    return l10n::Compose(face, [&](l10n::Sentence& tr) {
        return std::string(text) + gap + tr(band == turn::Risky ? l10n::WorldRisk : l10n::WorldSteep);
    });
}

// Alignment notes also go to logs and exports. Only decode complete known
// forms here, leaving the original number formatting and point tags alone.
inline std::string BendText(l10n::Sentence& tr, std::string_view raw) {
    using namespace l10n;
    using namespace l10n::drawing_reason;
    if (!tr.index) return std::string(raw);
    std::string_view rest = raw, args[3];
    std::string result;
    constexpr std::string_view join = "joins ", tangent = " on a tangent";
    while (!rest.empty()) {
        const auto sep = rest.find("; ");
        std::string_view part = rest.substr(0, sep);
        std::string note;
        if (Match(part, WorldSharp.text[0], Field::Number, args) == 1)
            note = tr(WorldSharp, {args[0]});
        else if (Match(part, WorldReduced.text[0], Field::Number, args) == 2)
            note = tr(WorldReduced, {args[0], args[1]});
        else if (Match(part, WorldSame.text[0], Field::PointTag, args) == 2)
            note = tr(WorldSame, {args[0], args[1]});
        else if (MatchFields(part, WorldTight.text[0], {Field::Number, Field::PointTag, Field::PointTag}, args) == 3)
            note = tr(WorldTight, {args[0], args[1], args[2]});
        else if (part.starts_with(join) && part.ends_with(tangent) && part.size() > join.size() + tangent.size())
            note = tr(WorldTangent, {part.substr(join.size(), part.size() - join.size() - tangent.size())});
        if (note.empty()) { tr.complete = false; return {}; }
        result = result.empty() ? note : tr(WorldJoinNotes, {result, note});
        if (sep == std::string_view::npos) break;
        rest.remove_prefix(sep + 2);
        if (rest.empty()) tr.complete = false;
    }
    return result;
}

inline l10n::Line BendExplanation(std::string_view raw, ImFont* face) {
    return l10n::Compose(face, [&](l10n::Sentence& tr) { return BendText(tr, raw); });
}

inline std::string CutFillText(l10n::Sentence& tr, double delta) {
    if (std::fabs(delta) < 0.03) return tr(l10n::SlipOnGrade);
    return tr(delta > 0 ? l10n::SlipCut : l10n::SlipFill) + " " + PreviewNumber(readout::Length(std::fabs(delta)));
}

inline l10n::Line CutFillLine(double delta) {
    return l10n::Compose(paper::fMonoBold, [&](l10n::Sentence& tr) { return CutFillText(tr, delta); });
}
inline std::string PreviewDistance(double metres, const char* fmt = "%.2f") {
    return PreviewNumber(readout::Length(metres), fmt) + " " + readout::Unit();
}

// One edge of a road's cross-section against its survey line, for Profile.
inline l10n::Line SectionEdge(const road_section::Side& side, bool left) {
    return l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& t) {
        std::string fall = t(l10n::SectionLevel);
        if (std::fabs(side.rise) >= 5e-4) {
            const auto by = PreviewNumber(readout::Small(std::fabs(side.rise) * 100), "%.1f") + " " + readout::SmallUnit();
            const auto lower = readout::bankPercent ? l10n::SectionLowerPct : l10n::SectionLower;
            const auto higher = readout::bankPercent ? l10n::SectionHigherPct : l10n::SectionHigher;
            const auto slope = side.width > 0 ? readout::Slope(100 * std::fabs(side.rise) / side.width) : 0;
            fall = t(side.rise < 0 ? lower : higher, {by, PreviewNumber(slope)});
        }
        return t(left ? l10n::SectionLeft : l10n::SectionRight, {PreviewDistance(side.width), fall, PreviewDistance(side.edge.y)});
    });
}
// The section itself, left edge to right edge. Heights are drawn up to ten times too tall, so a crown of a few
// centimetres shows. The dashed line is level with the survey line.
inline void DrawSection(ImDrawList* dl, const road_section::Section& cut, ImVec2 o, ImVec2 e) {
    using namespace paper;
    const float k = S();
    dl->AddRectFilled(o, e, IM_COL32(255, 252, 235, 255)); dl->AddRect(o, e, IM_COL32(70, 60, 45, 255));
    const double full = cut.left.width + cut.right.width;
    const ImVec2 a(o.x + 12 * k, o.y + 22 * k), b(e.x - 12 * k, e.y - 22 * k);
    if (!(full > 0) || !(b.x > a.x) || !(b.y > a.y)) return;
    double lo = cut.line.y, hi = lo;
    for (const auto& p : cut.top) { lo = std::min(lo, p.y); hi = std::max(hi, p.y); }
    const double across = (b.x - a.x) / full;
    const double times = std::min(10.0, (b.y - a.y) / (std::max(hi - lo, 1e-6) * across));
    auto at = [&](double off, double y) {
        return ImVec2(a.x + float((off + cut.left.width) * across), (a.y + b.y) * 0.5f - float((y - (lo + hi) * 0.5) * across * times));
    };
    const ImVec2 line = at(0, cut.line.y);
    Dashed(dl, ImVec2(a.x, line.y), ImVec2(b.x, line.y), Col(kInk, 0.45f), Px(1), 5 * k, 4 * k);
    dl->AddLine(ImVec2(line.x, a.y), ImVec2(line.x, b.y), Col(kInk, 0.6f), Px(1));
    const ImU32 road = IM_COL32(30, 105, 210, 255);
    for (size_t i = 1; i < cut.top.size(); ++i)
        dl->AddLine(at(cut.top[i - 1].across, cut.top[i - 1].y), at(cut.top[i].across, cut.top[i].y), road, Px(2.5f));
    for (const ImVec2& p : {at(-cut.left.width, cut.left.edge.y), line, at(cut.right.width, cut.right.edge.y)})
        dl->AddCircleFilled(p, 3.5f * k, road);
    // The edges come first in each row. A label that would touch another is left out: the text below has them all.
    std::vector<std::pair<float, float>> used[2];
    auto label = [&](const l10n::Line& text, float centre, int row) {
        Font f(text.font, kSmall);
        const float w = ImGui::CalcTextSize(text.text.c_str()).x;
        const float x = std::floor(std::clamp(centre - w * 0.5f, a.x, std::max(a.x, b.x - w)));
        for (const auto& taken : used[row]) if (x < taken.second + 6 * k && x + w + 6 * k > taken.first) return;
        used[row].push_back({x, x + w});
        dl->AddText(ImVec2(x, row ? b.y + 4 * k : o.y + 3 * k), kInk, text.text.c_str());
    };
    auto rise = [](double metres) {
        const double v = readout::Small(metres * 100);
        const bool level = std::fabs(v) < 0.05;
        return l10n::Line{PreviewNumber(level ? 0.0 : v, level ? "%.0f" : "%+.1f") + " " + readout::SmallUnit(), fMonoBold};
    };
    label(l10n::Format(l10n::UiPropsSideLeft, fBold), a.x, 0);
    label(l10n::Format(l10n::UiPropsSideRight, fBold), b.x, 0);
    label(l10n::Format(l10n::SectionLine, fLabel), line.x, 0);
    label(rise(cut.left.rise), a.x, 1);
    label(rise(cut.right.rise), b.x, 1);
    label(l10n::Format(l10n::SectionScale, fLabel, {PreviewNumber(times, "%.2g")}), (a.x + b.x) * 0.5f, 1);
}

inline l10n::Line SnapPreview(const Pen& pen, bool independent) {
    using namespace l10n;
    using dtools::SnapKind;
    const auto& sc = pen.cands[size_t(pen.picked)];
    static constexpr Message kinds[] = {SnapFree, SnapEndpoint, SnapStick, SnapMidpoint, SnapCentreline,
                                        SnapEdge, SnapRing, SnapPerpendicular, SnapParallel, DrawGrid};
    static_assert(std::size(kinds) == size_t(SnapKind::Grid) + 1);
    return Compose(paper::fMonoBold, [&](Sentence& t) {
        auto head = t(independent && sc.kind == SnapKind::Stick ? SnapPoint : kinds[size_t(sc.kind)]);
        if (!sc.label.empty() && sc.kind != SnapKind::Free) {
            // Translate only the generated suffix. Names can themselves contain commas or braces.
            std::string_view label = sc.label;
            auto detail = [&]() -> std::string {
                if (sc.kind == SnapKind::Centreline && label == SnapInsert.text[0]) return t(SnapInsert);
                if (sc.kind == SnapKind::Grid && label.starts_with("Grid "))
                    return t(DrawGrid) + sc.label.substr(4);
                const auto comma = label.rfind(", ");
                if (comma == label.npos) return sc.label;
                const auto name = label.substr(0, comma), suffix = label.substr(comma + 2);
                const auto space = suffix.find(' ');
                if (space == suffix.npos) return sc.label;
                const auto kind = suffix.substr(0, space);
                auto number = suffix.substr(space + 1);
                Message msg;
                if (kind == "point") msg = SnapPointDetail;
                else if (kind == "stick") msg = SnapStickDetail;
                else if (kind == "midpoint") msg = SnapMidDetail;
                else if (kind == "ring") msg = SnapRingDetail;
                else if (kind == "segment") {
                    msg = SnapSegDetail;
                    if (number.ends_with(" (left edge)")) msg = SnapLeftDetail;
                    else if (number.ends_with(" (right edge)")) msg = SnapRightDetail;
                    if (sc.kind == SnapKind::Edge) number = number.substr(0, number.find(' '));
                } else return sc.label;
                return t(msg, {name, number});
            };
            head += ": " + detail();
        }
        if (pen.cands.size() > 1) head += "  [" + std::to_string(pen.picked + 1) + "/" + std::to_string(pen.cands.size()) + " Tab]";
        if (sc.nudged) head += "  " + t(SnapNudge, {readout::standard ? "1.64 ft" : "0.5 m"});
        return head;
    });
}

inline l10n::Line PadHeightHint(const Pen& pen) {
    using namespace l10n;
    return Compose(paper::fMonoBold, [&](Sentence& t) {
        std::string h;
        if (pen.padMode == 1) h = t(PreviewSlopeHint, {PreviewNumber(pen.padGrade, "%+.1f"), PreviewNumber(pen.padDir, "%.0f")});
        else if (pen.padMode == 2) h = t(PreviewOffsetHint, {PreviewDistance(pen.padOffset, "%+.2f")});
        else h = t(PreviewLevelHint);
        if (!pen.freeform) h += "  |  " + t(PreviewRotation, {PreviewNumber(NormalizeAngleDeg(pen.padAngle), "%.4g")});
        return h;
    });
}

inline l10n::Line GroundPreview(double ground, double delta) {
    using namespace l10n;
    return Compose(paper::fMonoBold, [&](Sentence& t) {
        const auto status = std::fabs(delta) < 0.005 ? t(PreviewOnGrade)
            : t(delta > 0 ? SlipCut : SlipFill) + " " + PreviewDistance(std::fabs(delta));
        return t(PreviewGround, {PreviewNumber(readout::Length(ground)), status});
    });
}

// the New Pad readout once the pad can be built: its kind and size, its heights, and the corners' cut / fill against the
// ground. A rectangle: width x depth; a freeform pad (R2 #4: it had only the cursor's height): its corner count. Empty
// while nothing is built yet.
inline std::vector<l10n::Line> PadSummary(const Pen& pen, bool rect, const MapInput& in) {
    using namespace l10n;
    std::vector<Line> out;
    if (pen.draft.empty() || !pen.haveBuilt || !pen.built.ok || pen.built.pts.size() < 3) return out;
    double mn = 1e300, mx = -1e300, cutMax = -1e300, fillMax = 1e300; bool anyG = false;
    for (auto& q : pen.built.pts) {
        const double y = in.independent ? q.y : dtools::NativeMark(q.y);
        mn = std::min(mn, y); mx = std::max(mx, y);
        float g = 0;
        if (in.ground && in.ground(float(q.x), float(q.z), &g)) { anyG = true; cutMax = std::max(cutMax, double(g) - y); fillMax = std::min(fillMax, double(g) - y); }
    }
    auto* face = paper::fMonoBold;
    out.push_back(Compose(face, [&](Sentence& t) {
        auto line = t(pen.padMode == 1 ? PreviewSloped : pen.padMode == 2 ? PreviewOffset : PreviewLevel) + "  ";
        if (rect) {
            const auto &a0 = pen.draft[0], &a1 = pen.built.pts[1], &a2 = pen.built.pts[2];
            line += PreviewNumber(readout::Length(std::hypot(a1.x - a0.x, a1.z - a0.z)), "%.1f") + " x " +
                    PreviewDistance(std::hypot(a2.x - a1.x, a2.z - a1.z), "%.1f");
        } else line += t(PreviewCorners, {std::to_string(pen.built.pts.size())});
        return line + "  " + PreviewNumber(readout::Area(pen.built.area), "%.0f") + " " + readout::AreaUnit();
    }));
    const auto low = PreviewNumber(readout::Length(mn));
    if (mx - mn < 0.005) out.push_back(Format(PreviewHeight, face, {low, ""}));
    else out.push_back(Format(PreviewRange, face, {low, PreviewNumber(readout::Length(mx))}));
    if (anyG) out.push_back(Format(PreviewEarth, face, {PreviewDistance(std::max(0.0, cutMax)),
                                                       PreviewDistance(std::max(0.0, -fillMax))}));
    return out;
}

inline bool AutoRoad(const Pen& pen, const MapInput& in) {
    return pen.kind == 1 && pen.target.area >= 0 && !in.independent && in.design &&
           !slots::NativeFlag(in.manualPaths, pen.target.area);
}

// Snapping can move a point away from the cursor. On the next frame the same
// mouse position can resolve to a different, invalid snap. Only change the hint.
inline bool AtDraftTip(const Pen& pen) {
    return pen.atClick && pen.cursor && pen.picked >= 0 && !pen.ok && pen.target.area >= 0 && !pen.draft.empty();
}

inline l10n::Message DraftFooter(const Pen& pen) {
    if (pen.kind == 2 && !pen.freeform)
        return pen.draft.empty() ? l10n::PadFirstFooter : l10n::PadOppositeFooter;
    return pen.kind == 1 ? l10n::RoadFooter : l10n::PadOutlineFooter;
}

inline void PenUpdate(MapState& st, const MapInput& in, const PenIn& pi) {
    using namespace dtools;
    Pen& pen = st.pen;
    pen.cands.clear(); pen.picked = -1; pen.place = Placement(); pen.ok = false; pen.why.clear(); pen.preview.clear();
    pen.havePadTarget = false; pen.haveBuilt = false; pen.built = Built(); pen.cursor = pi.cursor;
    // ME follows tiny changes in the idle player's coordinates. Ignore that
    // drift only for the hint. Every actual click still runs spacing checks.
    if (!pi.cursor || std::abs(pi.cx - pen.clickX) > kPointTolerance ||
        std::abs(pi.cz - pen.clickZ) > kPointTolerance || pi.click || pi.tab || pi.back || pi.esc ||
        pi.enter || pi.mclick || pen.reqBack || pen.reqReverse || pen.reqFinish || pen.reqLevel || pen.reqOffset)
        pen.atClick = false;
    if (pen.kind == 0) { pen.draft.clear(); return; }
    static const stake::Design kNone;
    const stake::Design& d = in.design ? *in.design : kNone;
    const bool road = pen.kind == 1;
    pen.target = ResolveColour(d, pen.colour, road, in.locked, &pen.colourWhy, in.independent);
    if (in.independent && pen.colour==Pen::chooseAgain) {
        pen.target = {};
        pen.colourWhy = l10n::UiRejectChooseAnSDElementFirst.text[0];
    } else if (in.independent && in.Locked(pen.colour)) {
        pen.target = {};
        pen.colourWhy = "Unlock this element first";
    }
    const int area = pen.target.area; const bool extend = pen.target.extend;
    const double minGap = in.independent ? kPointTolerance : in.minGap > 0 ? in.minGap : gap::kDefault;
    const auto others = SpacingPoints(d, area, in.independent);
    const size_t existing = extend ? size_t(SticksIn(d, area)) : 0;
    PlantPoint endPt{}, cursorPoint{pi.cx,pi.cz};
    const bool haveEnd = extend && pen.draft.empty() && RoadEnd(d,area,&endPt,in.independent ? &cursorPoint : nullptr);
    auto elev = [&](const PlantPoint& first) {
        PadElev e; e.mode = PadMode(std::clamp(pen.padMode, 0, 2)); e.y0 = first.y; e.ox = first.x; e.oz = first.z;
        e.gradePct = pen.padGrade; e.dirDeg = pen.padDir; e.offset = pen.padOffset;
        e.designAt = [&d, &in](double x, double z, double* y) { std::string on; return stake::Elevation(d, x, z, in.roadHalf, y, &on); };
        return e;
    };
    auto emit = [&](int a, bool rd, std::vector<PlantPoint> pts, const std::string& label, const std::string& desc, bool rectangle = false) {
        MapEvent e{MapEvent::PlantMany}; e.area = a; e.road = rd; e.pts = std::move(pts); e.name = label; e.value = desc;
        st.pendingPen = pen;
        if (rectangle && st.pendingPen->draft.size() == 2) {
            st.pendingPen->draft.pop_back(); // Re-click the opposite corner after a refusal.
            st.pendingPen->atClick = st.pendingPen->haveSeen = false;
            st.pendingPen->pick.Reset();
        }
        if (!++st.penSequence) ++st.penSequence;
        e.penFinish = st.pendingPenId = st.penSequence;
        st.events.push_back(std::move(e));
        PenExit(st, true);
    };
    auto finish = [&]() {
        if (area < 0) { PenNote(pen, pen.colourWhy, pi.now); return; }
        Built b; std::string desc; char t[96];
        if (road) {
            b = BuildRoad(pen.draft, existing, minGap, others, in.independent);
            if (b.ok) {
                if (AutoRoad(pen, in)) {
                    pen.finishRoad.Update(d, pen.target, b.pts);
                    snprintf(t, sizeof t, "%zu points, %.1f %s%s", b.pts.size(), readout::Length(pen.finishRoad.Length()), readout::Unit(), extend ? " total" : "");
                } else {
                    double len = 0;
                    for (size_t i = 1; i < b.pts.size(); i++) len += std::hypot(b.pts[i].x - b.pts[i-1].x, b.pts[i].z - b.pts[i-1].z);
                    snprintf(t, sizeof t, "%zu points, %.1f %s", b.pts.size(), readout::Length(len), readout::Unit());
                }
                desc = t;
            }
        } else {
            std::vector<PlantPoint> c = pen.draft;
            if (!pen.freeform) {
                if (c.size() < 2) { PenNote(pen, "Click the opposite corner first.", pi.now); return; }
                c = PadRect(c[0], c[1], pen.padAngle);
            }
            if (c.empty()) { PenNote(pen, "Click the pad's corners first.", pi.now); return; }
            b = BuildPad(c, elev(pen.draft[0]), minGap, others, in.independent);
            if (b.ok) { snprintf(t, sizeof t, "%s pad, %.0f %s", PadModeName(PadMode(pen.padMode)), readout::Area(b.area), readout::AreaUnit()); desc = t; }
        }
        if (!b.ok) { PenNote(pen, b.why, pi.now); return; }
        emit(area, road, b.pts, PlantLabel(area, road, b.pts.size(), extend, in.independent), desc, !road && !pen.freeform);
    };

    // ---- the toolbar's requests
    if (pen.reqReverse) { if (pen.draft.size() >= 2) { Reverse(&pen.draft); pen.haveSeen = false; } pen.reqReverse = false; }
    if (pen.reqBack) { if (!pen.draft.empty()) { pen.draft.pop_back(); pen.haveSeen = false; } pen.reqBack = false; }
    if (pen.reqLevel) {                                           // keep the next point at the height of the last
        pen.reqLevel = false;
        if (!pen.draft.empty()) { pen.locks.elev = true; pen.locks.elevM = pen.draft.back().y; pen.lockSel = 2; }
        else if (haveEnd) { pen.locks.elev = true; pen.locks.elevM = endPt.y; pen.lockSel = 2; }
    }
    if (pen.reqOffset != 0) {                                     // a parallel copy of the selected road, in the next free colour
        const int sign = pen.reqOffset; pen.reqOffset = 0;
        if (pen.colour==Pen::chooseAgain) { PenNote(pen,pen.colourWhy,pi.now); return; }
        size_t fi = 0, pt = 0; std::string w;
        if (!in.design || !in.design->At(in.selected, &fi, &pt) || d.f[fi].pad || d.f[fi].area < 0) { PenNote(pen, l10n::RoadSelectFirst, pi.now); }
        else {
            const int a2 = FirstFreeColour(d, (pen.colour >= 0 && !extend) ? pen.colour : -1, in.locked, &w, in.independent);
            if (a2 < 0) PenNote(pen, w, pi.now);
            else {
                std::vector<PlantPoint> line;
                for (auto& q : d.f[fi].pts) line.push_back({q.x, q.z, q.y});
                Built o = ParallelOffset(line, sign * pen.offsetM, minGap, d.f[fi].closed);
                if (o.ok) o = BuildRoad(o.pts, 0, minGap, others, in.independent);
                if (!o.ok) PenNote(pen, o.why, pi.now);
                else {
                    char t[96]; snprintf(t, sizeof t, "%.1f %s %s of %s", readout::Length(pen.offsetM), readout::Unit(), sign > 0 ? "left" : "right", d.f[fi].name.c_str());
                    emit(a2, true, o.pts, PlantLabel(a2, true, o.pts.size(), false, in.independent), t);
                    return;
                }
            }
        }
    }
    // ---- keys
    if (pi.esc) { if (!pen.draft.empty()) { pen.draft.clear(); pen.haveSeen = false; pen.locks = Locks(); pen.lockSel = -1; PenNote(pen, "Drawing cancelled.", pi.now); } else { PenExit(st); return; } }
    if (pi.rclick && pi.cursor) { PenExit(st); return; }          // a right-click on the map cancels the drawing and lands back in Edit mode (#38)
    if (pi.back) { if (!pen.draft.empty()) { pen.draft.pop_back(); pen.haveSeen = false; } }
    if (pi.enter || pi.mclick || pen.reqFinish) { pen.reqFinish = false; finish(); if (pen.kind == 0) return; }
    if (!pi.cursor) return;

    // ---- the snaps and the point the next click would place
    const bool rect = !road && !pen.freeform;
    const PlantPoint* from = nullptr;
    if (!pen.draft.empty()) from = &pen.draft.back(); else if (haveEnd) from = &endPt;
    if (rect && pen.draft.size() != 1) from = nullptr;
    SnapCtx c;
    c.design = in.design; c.aligns = in.aligns; c.roadHalf = in.roadHalf; c.colour = area; c.road = road;
    c.haveFrom = from != nullptr; if (from) c.from = *from;
    c.draft = &pen.draft; c.existing = existing;
    c.grid = kGridSteps[std::clamp(pen.gridIdx, 0, 4)]; c.reach = pi.reach; c.minGap = minGap; c.independent = in.independent;
    c.enabled = pen.snap && !pi.alt;
    c.hidden = st.mapHide;                                        // colours hidden on the map: nothing to snap onto
    if (in.ground) c.ground = [&in](double x, double z, double* y) { float g = 0; if (!in.ground(float(x), float(z), &g) || !std::isfinite(g)) return false; *y = g; return true; };
    if (pi.ctrl && !pi.dbl && AutoRoad(pen, in) && pen.draft.size() >= 2) {
        // Pick the displayed link, even when its ends were not consecutive
        // clicks. Insert before the later click without reordering the draft.
        auto& path = pen.finishRoad;
        path.Update(d, pen.target, pen.draft);
        std::vector<PlantPoint> line;
        for (size_t i : path.order) {
            const auto& q = path.points[i];
            line.push_back({q.x, q.z, q.y});
        }
        const OnLine o = NearestOnLine(line, pi.cx, pi.cz);
        if (o.seg >= 0 && o.dist <= pi.reach) {
            const size_t later = std::max(path.order[o.seg], path.order[o.seg+1]);
            if (later >= existing) {
                SnapCandidate sc{SnapKind::Centreline, o.x, o.z, o.y};
                sc.label = l10n::SnapInsert.text[0];
                pen.cands.push_back(sc); pen.picked = 0;
                pen.place = Place(nullptr, o.x, o.z, o.y, {}, c.ground);
                pen.seen = NativeReadout(pen.place, nullptr, false);
                pen.haveSeen = true; pen.seenDraft = pen.draft.size();
                pen.why = RoadPointWhy(others, pen.draft, existing, minGap, o.x, o.z);
                pen.ok = pen.why.empty();
                if (pi.click) {
                    if (pen.ok) pen.draft.insert(pen.draft.begin() + (later - existing), {o.x, o.z, o.y});
                    else PenNote(pen, pen.why, pi.now);
                }
                return;
            }
        }
    }
    pen.cands = FindSnaps(c, pi.cx, pi.cz);
    bool insertOnRoad = pi.shift && road && pen.draft.empty() && in.design;
    if (insertOnRoad && in.independent) {
        // A near miss on a trunk point can rank its centreline first at low zoom.
        // Give the visible point priority for both preview and click. Keep Tab
        // cycling within the draft, without inserting a point into the trunk.
        const auto lines = std::stable_partition(pen.cands.begin(), pen.cands.end(), [](const SnapCandidate& s) {
            return s.kind == SnapKind::Stick || s.kind == SnapKind::Endpoint;
        });
        insertOnRoad = c.enabled && lines == pen.cands.begin();
    }
    const SnapCandidate* sc = PickSnap(pen.cands, &pen.pick, pi.cx, pi.cz, pi.tab);
    if (!sc) return;
    pen.picked = int(sc - pen.cands.data());
    const Locks lk = rect ? Locks() : pen.locks;
    if (haveEnd && in.independent) {
        const PlantPoint snapped{sc->x,sc->z};
        RoadEnd(d,area,&endPt,&snapped);
    }
    pen.place = Place(from, sc->x, sc->z, sc->y, lk, c.ground);
    // Pad mode determines the corner elevation before the game rounds each stick.
    if (!road) {
        const PlantPoint cursor{pen.place.x, pen.place.z, pen.place.y};
        pen.padTarget = PadHeightAt(elev(pen.draft.empty() ? cursor : pen.draft.front()), cursor.x, cursor.z, &pen.havePadTarget);
        if (!in.independent && pen.havePadTarget) pen.padTarget = NativeMark(pen.padTarget);
    }
    pen.seen = road && !in.independent ? NativeReadout(pen.place, from, !pen.draft.empty()) : pen.place;
    pen.haveSeen = true; pen.seenDraft = pen.draft.size();
    pen.ok = sc->valid; pen.why = sc->why;
    if (!SnapHolds(*sc, pen.place)) {                              // the locks pulled the point off its snap: no join is claimed, judge it as a free point
        SnapCtx fc = c; fc.enabled = false; fc.grid = 0;
        const std::vector<SnapCandidate> fv = FindSnaps(fc, pen.place.x, pen.place.z);
        const bool noGround = !fv.empty() && !fv.back().valid && fv.back().why.find("No ground height") == 0 && std::isfinite(pen.place.y);   // the lock gave it a height
        pen.ok = !fv.empty() && (fv.back().valid || noGround); pen.why = pen.ok || fv.empty() ? std::string() : fv.back().why;
        pen.picked = int(pen.cands.size()) - 1;                    // the free cursor candidate (always last)
    }
    if (haveEnd && in.independent && pen.place.moved) {
        const PlantPoint placed{pen.place.x,pen.place.z};
        PlantPoint actual;
        if (RoadEnd(d,area,&actual,&placed) && (actual.x != endPt.x || actual.z != endPt.z)) {
            pen.ok = false;
            pen.why = "Locks move the point nearer the other end. Adjust the locks or cursor.";
        }
    }
    if (area < 0) { pen.ok = false; pen.why = pen.colourWhy; }
    if (pen.ok && (pen.place.moved || lk.elev || lk.grade)) {
        const std::string w = SpacingWhy(others, pen.draft, minGap, pen.place.x, pen.place.z);
        if (!w.empty()) { pen.ok = false; pen.why = w; }
        else if (!std::isfinite(pen.place.y)) { pen.ok = false; pen.why = "No ground height there: the point cannot be given an elevation."; }
    }
    if (!road && pen.ok && !pen.draft.empty() && rect) {          // the rectangle as it would be planted
        std::vector<PlantPoint> corners = PadRect(pen.draft[0], {pen.place.x, pen.place.z, pen.place.y}, pen.padAngle);
        pen.built = BuildPad(corners, elev(pen.draft[0]), minGap, others, in.independent); pen.haveBuilt = true;
        if (!pen.built.ok) { pen.ok = false; pen.why = pen.built.why; } else pen.preview = pen.built.pts;
    } else if (!road && !rect && pen.ok && pen.draft.size() >= 2) {
        std::vector<PlantPoint> poly = pen.draft; poly.push_back({pen.place.x, pen.place.z, pen.place.y});
        pen.built = BuildPad(poly, elev(pen.draft[0]), minGap, others, in.independent); pen.haveBuilt = true;
        if (pen.built.ok) pen.preview = pen.built.pts;
        else if (pen.built.why.find("cross") != std::string::npos) { pen.ok = false; pen.why = pen.built.why; }
    }

    // ---- the click
    if (!pi.click) return;
    if (pi.dbl) { finish(); return; }
    if (pi.ctrl && pen.draft.size() >= 2 && !AutoRoad(pen, in)) { // Ctrl+click: a point put on the nearest side of the drawing
        const OnLine o = NearestOnLine(pen.draft, pi.cx, pi.cz);
        if (o.seg >= 0 && o.dist <= pi.reach) {
            std::string w;
            if (InsertOnLine(&pen.draft, pi.cx, pi.cz, minGap, &w, existing, in.independent) < 0) PenNote(pen, w, pi.now);
            return;
        }
    }
    if (insertOnRoad) {                                           // Shift+click on a road: a point put on its segment
        // The cursor may be several centimetres off the displayed midpoint.
        // Use that snap's road and interpolated height, even near another road.
        const bool midpoint = in.independent && sc->kind == SnapKind::Midpoint && SnapHolds(*sc, pen.place);
        double best = pi.reach; int bf = -1; OnLine bo;
        for (size_t fi = 0; fi < d.f.size(); fi++) {
            if (d.f[fi].pad || d.f[fi].area < 0 || (in.Locked(d.f[fi].area) || st.mapHide.Has(d.f[fi].area))) continue;   // locked, or hidden on the map
            if (midpoint) {
                if (d.f[fi].area != sc->area) continue;
                bf = int(fi);
                bo.x = sc->x; bo.z = sc->z; bo.y = sc->y;
                break;
            }
            const auto line = RoadLine(d.f[fi]);
            const OnLine o = NearestOnLine(line, pi.cx, pi.cz);
            if (o.seg >= 0 && o.dist < best) { best = o.dist; bf = int(fi); bo = o; }
        }
        if (bf >= 0) {
            const int a2 = d.f[size_t(bf)].area;
            std::string w = in.independent ? SpacingWhy(SpacingPoints(d, a2, true), {}, minGap, bo.x, bo.z)
                                           : CapacityWhy(size_t(SticksIn(d, a2)), 0);
            if (!in.independent && w.empty()) w = SpacingWhy(others, {}, minGap, bo.x, bo.z);
            if (!w.empty()) PenNote(pen, w, pi.now);
            else emit(a2, true, {PlantPoint{bo.x, bo.z, bo.y}}, std::string("Insert ") + SlotLabel(in, a2) + " road point", "insert");
            return;
        }
    }
    if (!pen.ok) { PenNote(pen, pen.why.empty() ? "That point cannot go there." : pen.why, pi.now); return; }
    pen.draft.push_back({pen.place.x, pen.place.z, pen.place.y});
    pen.atClick = true; pen.clickX = pi.cx; pen.clickZ = pi.cz;
    pen.note.clear();
    pen.pick.Reset();
    if (rect && pen.draft.size() == 2) finish();                  // two opposite corners: that is the pad
}

// The HOW TO SHARE slip's lines: "#" a heading, "~" a muted note, "" a gap. Every folder and file name here matches
// datadir.h / OutputRoot and the README.txt the mod writes there: <game>\mod_configs\survey_design\ (not the mod's own
// folder) with share\ (Ctrl+E writes <site>_<date>.dtdesign), import\, civil3d\ and site_data\.
inline std::string FileShortcutText(l10n::Sentence& t, const MapInput& in, const char* setting) {
    const auto key = BoundKey(in, setting);
    return key.empty() ? "" : t(l10n::FileShortcut, {key});
}

struct ShareStep {
    enum Style { Body, Heading, Muted, Space } style;
    l10n::Line line;
};
inline std::vector<ShareStep> ShareSteps(const MapInput& in) {
    using namespace l10n;
    std::vector<ShareStep> steps;
    auto add = [&](Message msg, ShareStep::Style style = ShareStep::Body) {
        steps.push_back({style, Format(msg, style == ShareStep::Heading ? paper::fBold : paper::fLabel)});
    };
    auto shortcut = [&](Message msg, const char* key, ShareStep::Style style = ShareStep::Body) {
        steps.push_back({style, Compose(paper::fLabel, [&](Sentence& t) {
            return t(msg, {FileShortcutText(t, in, key)});
        })});
    };
    if (in.independent) {
        add(FileProjectHeading, ShareStep::Heading);
        if (in.isMultiplayer) add(FileSoloNote);
        shortcut(FileProjectSave, "export design");
        add(FileProjectSend);
        add(FileAddHeading, ShareStep::Heading);
        add(FileAddFolder);
        add(FileAddConfirm);
        add(FileAddUndo);
        add(FileBranches, ShareStep::Muted);
        add(FileRecovery, ShareStep::Heading);
        if (in.isMultiplayer && in.syncPlayer > 0) add(UiNoticeGuestRecovery);
        else { add(FileDraft); add(FileConflict); }
    } else if (in.isMultiplayer) {
        add(FileAutoHeading, ShareStep::Heading);
        add(FileAutoIntro);
        add(FileAutoCheck);
        add(FileAutoPause);
        add(FileManualHeading, ShareStep::Heading);
        add(FileManualHost);
        add(FileManualSurvey);
        add(FileManualGuest);
        add(FileManualUpdate);
        add(FileManualClose);
        add(FileManualExport, ShareStep::Muted);
    } else {
        add(FileSendHeading, ShareStep::Heading);
        shortcut(FileSaveStakes, "export design");
        add(FileFindStakes);
        add(FileSendStakes);
        steps.push_back({ShareStep::Space, {}});
        add(FilePlantHeading, ShareStep::Heading);
        add(FilePlantFolder);
        add(FilePlantMap);
        add(FilePlantChoose);
        add(FilePlantConfirm);
        const auto undo = BoundKey(in, "undo edit"), importKey = BoundKey(in, "import design");
        steps.push_back({ShareStep::Body, Compose(paper::fLabel, [&](Sentence& t) {
            return t(FilePlantUndo, {undo.empty() ? t(HistoryUndo) : undo, importKey.empty() ? "" : t(FilePreviewKey, {importKey})});
        })});
        shortcut(FileLoop, "loop road", ShareStep::Muted);
        steps.push_back({ShareStep::Space, {}});
        const char* dir = in.folder && *in.folder ? in.folder : "<game folder>\\mod_configs\\survey_design";
        steps.push_back({ShareStep::Muted, Format(FilePath, paper::fLabel, {dir})});
    }
    return steps;
}

// Keep pad interiors distinct at small sizes and with any element colour.
inline void PadDiamond(ImDrawList* dl, ImVec2 p, float radius, ImU32 fill, ImU32 edge, float stroke) {
    const float r = radius * 1.35f;
    const ImVec2 a(p.x, p.y-r), b(p.x+r, p.y), c(p.x, p.y+r), d(p.x-r, p.y);
    dl->AddQuadFilled(a, b, c, d, fill);
    dl->AddQuad(a, b, c, d, edge, stroke);
}

// Issue #45, on the import panel while viewing Game stakes. Both copies are explicit and confirmed.
// Game -> S&D appends elements and leaves the stakes. S&D -> game is solo only. It gives each chosen
// element (up to the game's 8 colours) its own colour, replacing that colour's stakes.
} // namespace mapview
#include "saved_roads_ui.h"
namespace mapview {

inline bool CanCopyStakes(const MapInput& in) {
    return in.canConvert && !in.independent && in.Access().EditPoints(false);
}
inline const char* StakeCopyNote(const MapInput& in) {
    if (in.sharing.active) return "Turn off project sharing in S&D points before making a private copy.";
    return in.isMultiplayer
        ? "Game stakes stay. The copies go into your own S&D project. Other players see them only if you share that project."
        : "Game stakes stay. The copies are new S&D elements.";
}
// Same stakes, whatever order they were picked in.
inline bool SameStakes(const std::vector<StickRef>& a, const std::vector<StickRef>& b) {
    return a.size() == b.size() && std::is_permutation(a.begin(), a.end(), b.begin());
}

inline void DrawStakeConvert(MapState& st, const MapInput& in, float full) {
    using namespace paper;
    const float k = S(), h = std::floor(24 * k), gapX = 5 * k;
    int count[8] = {};
    if (in.design) for (const auto& f : in.design->f) if (f.area >= 0 && f.area < 8) count[f.area] += int(f.pts.size());
    const double now = ImGui::GetTime();
    {
        Font f(fBold, kCaps);
        ImGui::TextUnformatted(l10n::Display("GAME STAKES TO S&D POINTS").get());
    }
    bool any = false;
    unsigned chosen = 0;
    float x = 0;
    for (int a = 0; a < 8; a++) {
        if (!count[a]) continue;
        any = true;
        char label[48];
        snprintf(label, sizeof label, "%s %d##copyCol%d", kColourNames[a], count[a], a);
        const float w = CaptionWidth(label);
        if (x > 0 && x + gapX + w <= full) ImGui::SameLine(0, gapX); else x = 0;
        const bool on = (st.copyColours >> a) & 1;
        if (commands::Target("copy toggle colour", Button(label, ImVec2(w, 0), on, kCaps, h))) { st.copyColours ^= 1u << a; st.copyConfirmUntil = 0; }
        x += (x > 0 ? gapX : 0) + w;
        if (on) chosen |= 1u << a;
    }
    if (!any) { CaptionDim("No game stakes to copy."); st.copyConfirmUntil = 0; }
    else {
        std::vector<StickRef> stakes;
        for (const auto& f : in.design->f) if (f.area >= 0 && f.area < 8 && ((chosen >> f.area) & 1))
            for (const auto& q : f.pts) stakes.push_back({f.area, q.id});
        // Another player can plant between the two clicks. Never confirm more than was reviewed.
        if (st.copyConfirmUntil && stakes != st.copyReviewed) st.copyConfirmUntil = 0;
        const bool armed = now < st.copyConfirmUntil;
        ImGui::BeginDisabled(!st.edit || !chosen || in.sharing.active);
        if (commands::Hit("copy to design", MapButton(armed ? "Confirm copy##copyStakes" : "Copy to S&D##copyStakes", ImVec2(0, 0), armed, kCaps, h))) {
            if (armed) {
                MapEvent e{MapEvent::CopyStakesToProject};
                for (int a = 0; a < 8; a++) if ((chosen >> a) & 1) e.refs.push_back({a, 0});
                st.events.push_back(e);
                st.copyConfirmUntil = 0;
            } else { st.copyConfirmUntil = now + 10; st.copyReviewed = std::move(stakes); }
        }
        Tip("Add the chosen colours to your S&D project as new elements. Game stakes stay. Undo in S&D points removes the copy.");
        ImGui::EndDisabled();
        if (armed) { ImGui::SameLine(0, gapX); CaptionDim("Click again within 10 s to copy."); }
        CaptionNote(StakeCopyNote(in));
    }

    // Planting S&D elements replaces whole colours, so it stays solo even if a project is supplied.
    const auto* features = in.isMultiplayer ? nullptr : in.projectFeatures;
    if (!features || features->empty()) {
        st.convertPicks.clear();
        st.CancelPlantPreview();
        return;
    }
    // Drop picks whose element is gone, for example after an S&D undo.
    if (std::erase_if(st.convertPicks, [&](const StickRef& r) {
        return std::none_of(features->begin(), features->end(), [&](const auto& f) { return f.elementId == r.id; });
    })) st.CancelPlantPreview();
    ImGui::Dummy(ImVec2(0, 4 * k));
    {
        Font f(fBold, kCaps);
        ImGui::TextUnformatted(l10n::Display("S&D POINTS TO GAME STAKES").get());
    }
    CaptionNote("Choose up to 8 elements. Each one gets its own game colour. A colour that has stakes is replaced.");
    auto pickOf = [&](uint32_t id) {
        return std::find_if(st.convertPicks.begin(), st.convertPicks.end(), [&](const StickRef& r) { return r.id == id; });
    };
    auto colourFree = [&](int a) {
        return !in.Locked(a) && std::none_of(st.convertPicks.begin(), st.convertPicks.end(), [&](const StickRef& r) { return r.area == a; });
    };
    auto colourText = [&](int a, ImFont* face) {
        if (in.Locked(a)) return l10n::Format(l10n::PropLocked,face,{kColourNames[a]});
        if (count[a]) return l10n::Format(l10n::PropReplace,face,{kColourNames[a],std::to_string(count[a])});
        return l10n::Format(l10n::PropEmpty,face,{kColourNames[a]});
    };
    const float rowH = h + ImGui::GetStyle().ItemSpacing.y;
    const float listH = std::min(float(features->size()), 6.f) * rowH + 4 * k;
    const float comboW = std::clamp(full * .4f, 120 * k, 190 * k);
    if (ImGui::BeginChild("##convertList", ImVec2(full, listH))) {
        for (const auto& f : *features) {
            ImGui::PushID(int(f.elementId));
            auto it = pickOf(f.elementId);
            const bool on = it != st.convertPicks.end();
            const std::string name = f.Code() + " " + (f.name.empty() ? (f.shapedPad ? "Baked pad" : f.pad ? "Pad" : "Road") : f.name)
                                   + " (" + std::to_string(f.pts.size()) + ")";
            const float nameW = std::max(60 * k, ImGui::GetContentRegionAvail().x - comboW - gapX);
            ImGui::BeginDisabled(!on && st.convertPicks.size() >= 8);
            const auto feature = l10n::Compose(fBold,[&](l10n::Sentence& tr) {
                const auto kind = f.shapedPad ? l10n::LegendBaked : f.pad ? l10n::UiActionsPad : l10n::UiActionsRoad;
                return tr(l10n::PropFeature,{f.Code(),f.name.empty() ? tr(kind) : f.name,std::to_string(f.pts.size())});
            });
            if (commands::Target("plant toggle element", CaptionButton(name.c_str(), ImVec2(nameW, 0), on, kCaps, h,{feature.text.c_str(),feature.font}))) {
                st.CancelPlantPreview();
                if (on) st.convertPicks.erase(it);
                else {
                    int colour = -1;
                    for (int a = 0; a < 8 && colour < 0; a++) if (colourFree(a) && !count[a]) colour = a;
                    for (int a = 0; a < 8 && colour < 0; a++) if (colourFree(a)) colour = a;
                    if (colour >= 0) st.convertPicks.push_back({colour, f.elementId});
                }
            }
            ImGui::EndDisabled();
            if (!on && st.convertPicks.size() >= 8) Tip("The game has 8 stake colours. Clear another element first.");
            it = pickOf(f.elementId);
            if (it != st.convertPicks.end()) {
                ImGui::SameLine(0, gapX);
                ImGui::SetNextItemWidth(comboW);
                auto* face = ImGui::GetFont();
                const auto preview = colourText(it->area,face);
                ImGui::PushFont(preview.font,0);
                const bool opened = ImGui::BeginCombo("##colour",preview.text.c_str());
                ImGui::PopFont();
                if (opened) {
                    for (int a = 0; a < 8; a++) {
                        ImGui::BeginDisabled(in.Locked(a));
                        const auto option = colourText(a,face);
                        l10n::Sentence english{0};
                        const auto original = in.Locked(a) ? english(l10n::PropLocked,{kColourNames[a]})
                            : count[a] ? english(l10n::PropReplace,{kColourNames[a],std::to_string(count[a])})
                                       : english(l10n::PropEmpty,{kColourNames[a]});
                        const bool selected = commands::Target("plant colour", ReadingSelectable(original.c_str(),option,it->area == a));
                        if (selected && it->area != a) {
                            // Two elements never share a colour: swap with the element using it.
                            for (auto& other : st.convertPicks) if (other.area == a) other.area = it->area;
                            it->area = a;
                            st.CancelPlantPreview();
                        }
                        ImGui::EndDisabled();
                    }
                    ImGui::EndCombo();
                }
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    if (st.convertConfirmUntil && now >= st.convertConfirmUntil) st.CancelPlantPreview();
    const bool armed = st.convertConfirmUntil > 0;
    char label[64];
    snprintf(label, sizeof label, armed ? "Confirm plant##plantElements" : "Plant %zu in game##plantElements", st.convertPicks.size());
    ImGui::BeginDisabled(!st.edit || st.convertPicks.empty() || !in.previewPlant);
    const auto display = armed ? l10n::Format(l10n::UiActionsConfirmPlant,fBold)
        : l10n::Format(l10n::PropPlant,fBold,{std::to_string(st.convertPicks.size())});
    if (commands::Hit("plant in game", MapButton(label, ImVec2(0, 0), armed, kCaps, h,{display.text.c_str(),display.font}))) {
        if (armed) {
            MapEvent e{MapEvent::PlantProjectElements};
            e.refs = st.convertPicks;
            e.value = st.convertPreview;
            st.events.push_back(std::move(e));
            st.CancelPlantPreview();
        } else if (in.previewPlant(st.convertPicks, st.convertPreview)) {
            st.convertConfirmUntil = now + 30;
        }
    }
    if (st.convertPreview.empty()) Tip("Plant the chosen S&D elements as game stakes. Chosen colours are replaced and other colours stay. One Undo takes it back. Joins, widths, crowns, crossfall and ramps stay in S&D. Dirt Town needs game stakes at least 0.5 m (1.64 ft) apart, even in different colours.");
    ImGui::EndDisabled();
    if (st.convertConfirmUntil) {
        std::string replaced;
        for (const auto& r : st.convertPicks)
            if (r.area >= 0 && r.area < 8 && count[r.area]) replaced += (replaced.empty() ? "" : ", ") + std::string(kColourNames[r.area]);
        ImGui::TextWrapped(replaced.empty() ? "Confirm within 30 s to plant into empty colours."
                                            : "Confirm within 30 s. This replaces the stakes in %s.", replaced.c_str());
    }
    if (!st.convertPreview.empty()) {
        // Shared roads can produce a warning for every point. Keep the controls in view.
        BeginSlip("##plantPreview", 110 * k);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(st.convertConfirmUntil ? kInk : kRed));
        const auto preview = l10n::bake_text::Preview(st.convertPreview, ImGui::GetFont());
        ImGui::PushFont(preview.font, 0);
        ImGui::TextWrapped("%s", preview.text.c_str());
        ImGui::PopFont();
        ImGui::PopStyleColor();
        EndSlip();
    }
}

// #68: Display in design order, but deselect by stable reference so Level to first keeps pick order.
inline StickRef DrawSelectedPoints(const MapInput& in, const std::vector<selection::Found>& found,
                                   const Proj& project, ImDrawList* map, float availH) {
    using namespace paper;
    StickRef remove;
    if (!LocalWidget("Selected points", l10n::UiActionsSelectedPoints, [](const char* label) {
        return ImGui::CollapsingHeader(label, ImGuiTreeNodeFlags_DefaultOpen);
    })) return remove;
    const float k = S(), buttonH = std::floor(20 * k);
    const float stride = buttonH + ImGui::GetStyle().ItemSpacing.y;
    const float rows = std::min(float(found.size()), std::clamp(std::floor(availH * 0.25f / stride), 2.f, 4.f));
    if (ImGui::BeginChild("##selectedPoints", ImVec2(0, rows * stride), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav)) {
        Font font(fMonoBold, kSmall);
        ImGuiListClipper clip;
        clip.Begin(int(found.size()));
        while (clip.Step()) for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
            const auto& item = found[i];
            const auto& feature = in.design->f[item.feature];
            char button[48];
            snprintf(button, sizeof button, "-##deselect%d_%u", item.ref.area, item.ref.id);
            ImGui::BeginGroup();
            if (commands::Target("selection remove row", Button(button, ImVec2(buttonH, 0), false, kLabel, buttonH))) remove = item.ref;
            Tip("Deselect this point. The point stays in the design.");
            ImGui::SameLine(0, 6 * k);
            ImGui::Text("%-10s %8.2f %s", selection::Name(*in.design, {item}).c_str(), readout::Length(item.y), readout::Unit());
            Tip(feature.name.c_str());
            ImGui::EndGroup();
            if (ImGui::IsItemHovered()) {
                const ImVec2 at = project(item.x, item.z);
                map->AddCircle(at, 16 * k, kPaper, 0, Px(5));
                map->AddCircle(at, 16 * k, kRed, 0, Px(3));
            }
        }
    }
    ImGui::EndChild();
    return remove;
}

// #36: Right-hand panel exact height entry (equivalent to Num5 without needing a numpad)
inline void DrawSelHeightInput(MapState& st, const MapInput& in, const std::vector<StickRef>& chosen, const stake::P& pq, float inner) {
    const float k = paper::S();
    const bool many = chosen.size() > 1;
    const float setW = std::floor((many ? 78 : 52) * k);
    const float boxW = std::max(60 * k, inner - setW - 4 * k);
    if (st.heightRefs != chosen) {
        st.heightRefs = chosen;
        st.relativeInput[0] = st.selHeightInput[0] = 0;
        ++st.heightRevision;
    }
    ImGui::PushID(st.heightRevision);
    char buf[32]{};
    if (st.selHeightInput[0]) snprintf(buf, sizeof buf, "%s", st.selHeightInput);
    else if (!many) snprintf(buf, sizeof buf, "%.2f", readout::Length(pq.y));
    ImGui::SetNextItemWidth(boxW);
    const bool enter = ImGui::InputTextWithHint("##selHeight", l10n::Display(readout::standard ? "Height (ft)" : "Height (m)").get(), buf, sizeof buf,
        ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::IsItemEdited()) snprintf(st.selHeightInput, sizeof st.selHeightInput, "%s", buf);
    ImGui::SameLine(0, 4 * k);
    const bool click = commands::Hit("selection set all", MapButton(many ? "Set all##seth" : "Set##seth", ImVec2(setW, 0), false, paper::kCaps, std::floor(22 * k)));
    if (enter || click) {
        const char* src = enter ? buf : (st.selHeightInput[0] ? st.selHeightInput : buf);
        double h = 0;
        if (ParseRange(MetricInput(src).c_str(), h, -10000.0, 10000.0)) {
            MapEvent e{many ? MapEvent::Level : MapEvent::SetHeight}; e.y = h; e.refs = chosen;
            st.events.push_back(std::move(e));
            st.selHeightInput[0] = 0;
        }
    }
    if (many) Tip("Set every selected point to this elevation. Use +/- above to keep the height differences.");
    else ValueTip(l10n::PropExact,{readout::Unit(),KeyHint(in,"type height")});
    if (many) {
        ImGui::SetNextItemWidth(boxW);
        const bool submit = ImGui::InputTextWithHint("##relative", l10n::Display(readout::standard ? "Offset (ft)" : "Offset (m)").get(),
            st.relativeInput, sizeof st.relativeInput, ImGuiInputTextFlags_CharsDecimal |
            ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine(0, 4 * k);
        double dy = 0;
        const bool valid = ParseRange(MetricInput(st.relativeInput).c_str(), dy, -10000, 10000);
        // Round once for the entire batch so half-steps never change the slope.
        if (valid && !in.independent) dy = std::round(dy * 50) / 50;
        ImGui::BeginDisabled(!valid || dy == 0);
        const bool apply = commands::Hit("selection offset", MapButton("Offset##offset", ImVec2(setW, 0), false, paper::kCaps, std::floor(22 * k)));
        ImGui::EndDisabled();
        Tip(in.independent ? "Add a signed offset to every selected height. Keeps the slope." :
            "Add a signed offset to every selected height. Game stakes round to the nearest 0.02 m.", true);
        if (valid && dy != 0 && (apply || submit)) {
            MapEvent e{MapEvent::Heights}; e.y = dy; e.refs = chosen;
            st.events.push_back(std::move(e));
            st.relativeInput[0] = 0;
            ++st.heightRevision;
        }
    }
    ImGui::PopID();
}

inline l10n::Label CurveStakeCaption() {
    auto caption = l10n::Resolve(l10n::UiMapCurveStakes,paper::fBold);
    caption.always = true; // keep the original widget ID in all languages
    return caption;
}
inline l10n::Line CurveStakeHint(const MapInput& in, size_t feature) {
    if (in.independent || !in.fromSticks || !in.design || feature >= in.design->f.size()) return {};
    const auto& road = in.design->f[feature];
    const int area = road.area;
    if (road.pad || road.unlinked || area < 0 || area >= 8) return {};
    const auto& roles = in.curveRoles;
    int target = roles.guideFor[area] ? area : roles.targetFor[area] - 1;
    if (target >= 0)
        return l10n::Format(l10n::PropCurvePair,paper::fLabel,
            {stake::kStickCol[roles.guideFor[target]-1],stake::kStickCol[target]});
    if (in.aligns) for (const auto& line : *in.aligns) if (line.feature == feature)
        for (const auto& bend : line.bends) if (bend.st == align::Ok || bend.st == align::Reduced)
            return l10n::Format(l10n::PropCurveGuide,paper::fLabel,{KeyHint(in,"place curve sticks")});
    return {};
}

// #36: Right-hand panel additional tools (exact height, position/snap & road curve/loop tools)
inline void DrawSelExtraTools(MapState& st, const MapInput& in, size_t feature, size_t selPoint, float inner) {
    const auto& pf = in.design->f[feature];
    using namespace paper;
    const float k = S();
    const float hw3 = std::floor((inner - 4 * k) / 2);
    auto btn = [&](const char* label, float w, bool* first, bool off = false) {
        if (!*first) ImGui::SameLine(0, 4 * k); *first = false;
        ImGui::BeginDisabled(off);
        const bool h = MapButton(label, ImVec2(w, 0), false, kCaps, std::floor(22 * k));
        ImGui::EndDisabled();
        return h && !off;
    };
    const bool canEdge = pf.pad || (!pf.closed && (selPoint == 0 || selPoint + 1 == pf.pts.size()));
    ImGui::Dummy(ImVec2(1, 2 * k));
    const auto hint = CurveStakeHint(in,feature);
    if (!hint.text.empty()) LocalWrappedText(hint);
    if (commands::Hit("properties more tools", CaptionButton(st.panelToolsOpen ? "Hide tools##spxt" : "More tools...##spxt", ImVec2(inner, 0), st.panelToolsOpen, kCaps, std::floor(22 * k))))
        st.panelToolsOpen = !st.panelToolsOpen;
    Tip(in.independent ? "Show move, snapping, curve points and loop tools." : "Show or hide Move to me, Snap to curve/edge, and Road Tools (Place Curve Stakes, Loop road).");
    if (!st.panelToolsOpen) return;

    { Font f(fBold, kCaps); ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kMuted), "%s", l10n::Display("POSITION / SNAP").get()); }
    bool first = true;
    if (commands::Hit("properties move here", btn("Move to me##spm", hw3, &first, !in.have))) st.events.push_back(MapEvent{MapEvent::MoveHere});
    ValueTip(in.independent ? l10n::PropMovePoint : l10n::PropMoveStake,{KeyHint(in,"move stake here")});
    if (commands::Hit("properties snap curve", btn("Snap curve##spc", hw3, &first, false))) st.events.push_back(MapEvent{MapEvent::SnapToCurve});
    ValueTip(in.independent ? l10n::PropCurvePoint : l10n::PropCurveStake,{KeyHint(in,"snap to curve")});
    first = true;
    if (commands::Hit("properties snap edge", btn("Snap edge##spe", inner, &first, !canEdge))) st.events.push_back(MapEvent{MapEvent::SnapToEdge});
    ValueTip(in.independent ? l10n::PropEdgePoint : l10n::PropEdgeStake,{KeyHint(in,"snap to edge")});

    if (!pf.pad && pf.area >= 0) {
        ImGui::Dummy(ImVec2(1, 2 * k));
        { Font f(fBold, kCaps); ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kMuted), "%s", l10n::Display("ROAD TOOLS").get()); }
        first = true;
        const bool plant = in.independent ? btn("Curve points##sprc", hw3, &first)
            : MapButton("Curve sticks##sprc", ImVec2(inner,0), false, kCaps, std::floor(22*k), CurveStakeCaption());
        if (commands::Hit("properties place curve points", plant)) st.events.push_back(MapEvent{MapEvent::PlaceCurveSticks});
        ValueTip(in.independent ? l10n::PropRingsPoint : l10n::PropRingsStake,{KeyHint(in,"place curve sticks")});
        first = true;
        if (commands::Hit("properties loop", btn(pf.closed ? (in.independent ? "Open loop##sprl" : "Tidy / unloop##sprl") : "Loop road##sprl", pf.closed ? hw3 : inner, &first))) st.events.push_back(MapEvent{MapEvent::LoopRoad});
        ValueTip(in.independent ? l10n::PropLoopPoint : l10n::PropLoopStake,{KeyHint(in,"loop road")});
        if (pf.closed) {
            if (commands::Hit("properties swap next", btn("Swap next##sprs", hw3, &first))) st.events.push_back(MapEvent{MapEvent::LoopStickLater});
            ValueTip(in.independent ? l10n::PropSwapPoint : l10n::PropSwapStake,{KeyHint(in,"loop stick later")});
        }
    }
}

// ---- Properties for one road point: Point, Segment, Road and Transitions
struct PropMark { bool own = false, warn = false; };
// In the Point tab's folded tools. A shortcut unfolds them.
inline bool FoldedPropTool(std::string_view action) {
    for (const char* a : {"properties move here", "properties snap curve", "properties snap edge",
                          "properties place curve points", "properties loop", "properties swap next"})
        if (action == a) return true;
    return false;
}
// The tab with a command's control. Its shortcut opens that tab, so every binding works from any of them.
inline std::optional<PropTab> PropTabFor(std::string_view action) {
    for (const char* a : {"properties bank up", "properties bank down", "properties smooth bank",
                          "properties grade up", "properties grade down", "properties auto grade"})
        if (action == a) return PropTab::Transitions;
    for (const char* a : {"properties raise", "properties raise metre", "properties lower", "properties lower metre",
                          "selection set all", "properties smaller bend", "properties bigger bend", "properties more tools"})
        if (action == a) return PropTab::Point;
    return FoldedPropTool(action) ? std::optional(PropTab::Point) : std::nullopt;
}
// Returns the tab under the pointer. A dot marks a tab with its own values, red when something needs a look.
inline std::optional<PropTab> PropTabs(MapState& st, float inner, const PropMark (&marks)[4]) {
    using namespace paper;
    static constexpr const char* ids[] = {"Point##propTab0", "Segment##propTab1", "Road##propTab2", "Transitions##propTab3"};
    static constexpr l10n::Message names[] = {l10n::PropTabPoint, l10n::PropTabSegment, l10n::PropTabRoad, l10n::PropTabTransitions};
    static constexpr l10n::Message tips[] = {l10n::PropTabPointTip, l10n::PropTabSegmentTip, l10n::PropTabRoadTip, l10n::PropTabTransitionsTip};
    const float k = S(), gap = 3 * k;
    l10n::Label text[4];
    float width[4], sum = 0;
    for (int i = 0; i < 4; ++i) {
        text[i] = l10n::Resolve(names[i], fBold);
        // English paper buttons draw uppercase. Measure the actual caption and leave room for the dot.
        width[i] = CaptionWidth(ids[i], kCaps, text[i]) - 26 * k;
        sum += width[i];
    }
    const float pad = (inner - 3 * gap - sum) / 4;
    const bool twoRows = pad < 17 * k;
    std::optional<PropTab> over;
    for (int i = 0; i < 4; ++i) {
        if (i && !(twoRows && i == 2)) ImGui::SameLine(0, gap);
        const bool on = st.propTab == PropTab(i);
        const float w = twoRows ? (inner - gap) / 2 : width[i] + pad;
        if (MapButton(ids[i], ImVec2(std::floor(w), 0), on, kCaps, std::floor(24 * k), text[i])) {
            st.propTab = PropTab(i);
            st.propField = PropGoal::None;
            ImGui::SetScrollY(0);
        }
        if (ImGui::IsItemHovered()) over = PropTab(i);
        if (marks[i].own || marks[i].warn) {
            const ImVec2 at(ImGui::GetItemRectMax().x - 5 * k, ImGui::GetItemRectMin().y + 5 * k);
            ImGui::GetWindowDrawList()->AddCircleFilled(at, 2.5f * k, marks[i].warn ? kRed : on ? kPaper : kInk);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
            const auto tip = l10n::Compose(fLabel, [&](l10n::Sentence& tr) {
                auto line = tr(tips[i]);
                if (marks[i].warn) line += "\n" + tr(l10n::PropTabWarn);
                else if (marks[i].own) line += "\n" + tr(l10n::PropTabOwn);
                return line;
            });
            TipNow(tip.text.c_str(), false, tip.font);
        }
    }
    return over;
}
// Distance along the road from its first point: on the drawn surface, else along the straight legs.
inline double RoadChain(const stake::Feature& road, const MapInput::RoadShape& shape, double x, double z) {
    bank::Where at, start;
    if (road.pts.empty()) return 0;
    if (shape.surface && bank::Locate(*shape.surface, x, z, &at) &&
        bank::Locate(*shape.surface, road.pts[0].x, road.pts[0].z, &start)) {
        double s = road_section::OnRoad(*shape.surface, at.s) - road_section::OnRoad(*shape.surface, start.s);
        return s < 0 && shape.surface->closed ? s + shape.surface->total : std::max(0.0, s);
    }
    const auto line = dtools::RoadLine(road);
    const auto hit = dtools::NearestOnLine(line, x, z);
    double s = 0;
    for (int i = 0; i < hit.seg; ++i) s += std::hypot(line[i + 1].x - line[i].x, line[i + 1].z - line[i].z);
    return hit.seg < 0 ? 0 : s + std::hypot(hit.x - line[hit.seg].x, hit.z - line[hit.seg].z);
}
inline double RoadStation(const stake::Feature& road, const bank::Surface& s, double chain) {
    bank::Where start;
    if (road.pts.empty() || !bank::Locate(s, road.pts[0].x, road.pts[0].z, &start)) return chain;
    return road_section::OnRoad(s, road_section::OnRoad(s, start.s) + chain);
}
// Both ends of a leg. A loop's closing leg ends at the road's full length.
inline std::pair<double, double> LegChain(const roadtools::Leg& leg, const MapInput::RoadShape& shape) {
    const auto &a = leg.road->pts[leg.from], &b = leg.road->pts[leg.to];
    const double from = RoadChain(*leg.road, shape, a.x, a.z);
    double to = RoadChain(*leg.road, shape, b.x, b.z);
    if (leg.to < leg.from) {
        if (shape.surface) to = shape.surface->total;
        else {
            const auto line = dtools::RoadLine(*leg.road);
            to = 0;
            for (size_t i = 1; i < line.size(); ++i) to += std::hypot(line[i].x - line[i-1].x, line[i].z - line[i-1].z);
        }
    }
    return {from, to};
}
// The road cut across, as it is now. Nothing is drawn where the road has no surface.
inline void PropSection(const MapInput& in, const stake::Feature& road, const MapInput::RoadShape& shape, double chain, float inner) {
    road_section::Section cut;
    if (!shape.surface || !road_section::Cut(*shape.surface, RoadStation(road, *shape.surface, chain), in.SurfaceWidth(*shape.surface), &cut, shape.height)) return;
    const float height = std::floor(88 * paper::S());
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(inner, height));
    DrawSection(ImGui::GetWindowDrawList(), cut, at, ImVec2(at.x + inner, at.y + height));
    const auto where = l10n::Format(l10n::PropSectionAt, paper::fLabel, {PreviewNumber(readout::Length(chain), "%.1f"), readout::Unit()});
    PanelNote(where.text.c_str(), inner, paper::kMuted, where.font, true);
}
// Show on the map what a tab changes.
inline void HighlightRoad(ImDrawList* map, const Proj& project, const stake::Feature& road, const MapInput::RoadShape& shape,
                          PropTab tab, size_t point, const roadtools::Leg& leg) {
    using namespace paper;
    const float k = S();
    if (tab == PropTab::Point || tab == PropTab::Transitions) {
        const ImVec2 at = project(road.pts[point].x, road.pts[point].z);
        map->AddCircle(at, 16 * k, kPaper, 0, Px(5));
        map->AddCircle(at, 16 * k, kRed, 0, Px(3));
        return;
    }
    const bool whole = tab == PropTab::Road;
    if (!whole && !leg) return;
    std::vector<ImVec2> line;
    if (shape.surface) {
        const auto& s = *shape.surface;
        double from = 0, to = s.closed ? s.total : std::max(s.roadStart, s.roadEnd > 0 ? s.roadEnd : s.total) - s.roadStart;
        if (!whole) std::tie(from, to) = LegChain(leg, shape);
        const int steps = int(std::clamp(to - from, 8.0, 400.0));    // about a metre apart
        const double base = RoadStation(road, s, 0);
        for (int i = 0; i <= steps; ++i) {
            // Stop just short of a loop's end, which is its start again.
            const double chain = from + (to - from) * (i == steps ? 1 - 1e-9 : double(i) / steps);
            double x, z, y, tx, tz;
            if (bank::At(s, road_section::OnRoad(s, base + chain), &x, &z, &y, &tx, &tz)) line.push_back(project(x, z));
        }
    }
    if (line.size() < 2) {
        line.clear();
        if (whole) for (const auto& q : dtools::RoadLine(road)) line.push_back(project(q.x, q.z));
        else for (size_t i : {leg.from, leg.to}) line.push_back(project(road.pts[i].x, road.pts[i].z));
    }
    map->AddPolyline(line.data(), int(line.size()), kPaper, 0, Px(8));
    map->AddPolyline(line.data(), int(line.size()), kRed, 0, Px(4));
}

// #43: a tool that needs EDIT mode says so in its tooltip while greyed out in View
inline constexpr const char* kEditOnlyHint = "Enter edit mode to use";
inline std::string EditOnlyTip(const MapState& st, const char* tip) {
    if (st.edit) return tip;
    return std::string(kEditOnlyHint) + " (Edit button, top toolbar). " + tip;
}

// Consolidated CAD bottom toolbar: SELECT | SNAP & GRADE | ROAD PATH | VIEW
inline void DrawBottomToolbar(MapState& st, const MapInput& in, bool hasSel, size_t selFeature, size_t selPoint,
                              const std::vector<StickRef>& chosen, bool lockedSel, float full) {
    using namespace paper;
    const float k = S();
    const float y0 = ImGui::GetCursorScreenPos().y;
    float used = 0;
    const bool anySticks = in.design && in.design->Stakes() > 0;
    const bool single = chosen.size() == 1 && hasSel;
    const bool canEditSel = st.edit && !chosen.empty() && !lockedSel;
    const stake::Feature* pf = hasSel ? &in.design->f[selFeature] : nullptr;
    const bool isRoad = single && pf && !pf->pad && pf->area >= 0 && !lockedSel;
    const bool isManual = isRoad && (slots::NativeFlag(in.manualPaths, pf->area));
    const bool canSnapEdge = single && pf && (pf->pad || (!pf->unlinked && !pf->closed && (selPoint == 0 || selPoint + 1 == pf->pts.size())));
    const bool canRamp = hasSel && pf && !pf->pad && !pf->unlinked && !lockedSel;

    auto barTip = [](auto build) {
        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
        const auto line = l10n::Compose(paper::fLabel, build);
        TipNow(line.text.c_str(), true, line.font);
    };
    auto shortcutTip = [&](l10n::Message message, std::initializer_list<std::string_view> values) {
        barTip([&](l10n::Sentence& tr) { return tr(message, values); });
    };
    // 1. SELECT / NAVIGATE
    ImGui::BeginDisabled(!anySticks);
    if (commands::Hit("selection previous", BarTool("Prev##btprv", false, full, &used))) st.events.push_back(MapEvent{MapEvent::SelectPrev});
    shortcutTip(in.independent ? l10n::UiHintPreviousPointOfTheSelectedElement : l10n::UiHintPreviousStakeOfTheSelectedColour, {KeyHint(in, "previous stake")});
    if (commands::Hit("selection next", BarTool("Next##btnxt", false, full, &used))) st.events.push_back(MapEvent{MapEvent::SelectNext});
    shortcutTip(in.independent ? l10n::UiHintNextPointOfTheSelectedElement : l10n::UiHintNextStakeOfTheSelectedColour, {KeyHint(in, "next stake")});
    ImGui::BeginDisabled(!in.have);
    if (commands::Hit("selection nearest", BarTool("Nearest##btnr", false, full, &used))) st.events.push_back(MapEvent{MapEvent::SelectNearest});
    ImGui::EndDisabled();
    shortcutTip(in.independent ? l10n::UiHintSelectThePointNearestToYou : l10n::UiHintSelectTheStakeNearestToYou, {KeyHint(in, "nearest stake")});
    ImGui::EndDisabled();

    ToolSep(&used);

    // 2. SNAP & GRADE (Height +/- lives in the movable Properties palette)
    ImGui::BeginDisabled(!canEditSel);
    ImGui::BeginDisabled(!in.ground);
    if (commands::Hit("selection ground", BarTool("To ground##bttg", false, full, &used))) {
        MapEvent e; if (GroundEvent(in, chosen, &e)) st.events.push_back(std::move(e));
    }
    ImGui::EndDisabled();
    Tip(in.independent ? "Snap selected points to the ground height under them." : "Snap selected stick(s) to the current ground height under them.", true);
    ImGui::BeginDisabled(!single);
    if (commands::Hit("selection snap curve", BarTool("Snap curve##btsc", false, full, &used))) st.events.push_back(MapEvent{MapEvent::SnapToCurve});
    ImGui::EndDisabled();
    shortcutTip(in.independent ? l10n::UiHintSnapToACurveRingOn : l10n::UiHintSnapSelectedStickOntoAnotherRoad, {(KeyHint(in, "snap to curve"))});
    ImGui::BeginDisabled(!canSnapEdge);
    if (commands::Hit("selection snap edge", BarTool("Snap edge##btse", false, full, &used))) st.events.push_back(MapEvent{MapEvent::SnapToEdge});
    ImGui::EndDisabled();
    shortcutTip(in.independent ? l10n::UiHintSnapAPadPointOrRoad : l10n::UiHintSnapSelectedPadStickOrRoad, {(KeyHint(in, "snap to edge"))});
    if (in.roadSnap) {                                       // #55: another road's proposed surface / centreline
        MapInput::RoadSnap surface, centre;
        if (single && pf) { surface = in.roadSnap(selFeature, selPoint, false); centre = in.roadSnap(selFeature, selPoint, true); }
        ImGui::BeginDisabled(!surface.ok);
        if (commands::Hit("selection to road", BarTool("To road##btrs", false, full, &used))) st.events.push_back(MapEvent{MapEvent::SnapToRoad});
        ImGui::EndDisabled();
        auto roadTip = [&](l10n::Message help, const MapInput::RoadSnap& snap) {
            if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
            const auto line = l10n::Compose(fLabel, [&](l10n::Sentence& tr) {
                const auto detail = snap.Read(tr);
                return tr(help) + (detail.empty() ? "" : "\n" + detail);
            });
            TipNow(line.text.c_str(), true, line.font);
        };
        roadTip(l10n::WheelSurfaceTip, surface);
        ImGui::BeginDisabled(!centre.ok);
        if (commands::Hit("selection centre", BarTool("Road centre##btrc", false, full, &used))) st.events.push_back(MapEvent{MapEvent::SnapToCentre});
        ImGui::EndDisabled();
        roadTip(l10n::WheelCentreTip, centre);
    }
    if (commands::Hit("selection level", BarTool("Level##btlv", false, full, &used)) && pf) {
        MapEvent e{MapEvent::Level};
        if (single) {
            e.y = pf->pts[selPoint].y;
            for (auto& q : pf->pts) if (q.id) e.refs.push_back({pf->area, q.id});
        } else {
            e.y = pf->pts[selPoint].y;
            e.refs = chosen;
        }
        st.events.push_back(std::move(e));
    }
    shortcutTip(in.independent ? l10n::UiHintLevelThisElementOrSelectionTo : l10n::UiHintLevelThisChainColourOrSelection, {KeyHint(in, "level colour")});
    ImGui::BeginDisabled(!single || !in.have);
    if (commands::Hit("selection move here", BarTool("Move here##btmv", false, full, &used))) st.events.push_back(MapEvent{MapEvent::MoveHere});
    ImGui::EndDisabled();
    shortcutTip(in.independent ? l10n::UiHintMoveTheSelectedPointToWhere : l10n::UiHintMoveSelectedStickToWhereYou, {KeyHint(in, "move stake here")});
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!st.edit || !canRamp);
    if (commands::Hit("selection ramp", BarTool("Ramp##btrmp", false, full, &used))) st.events.push_back(MapEvent{MapEvent::RampApply});
    ImGui::EndDisabled();
    shortcutTip(in.independent ? l10n::UiHintGradeTheRoadOrMarkedStretch : l10n::UiHintGradeRoadOrMarkedRampStretch, {(KeyHint(in, "grade road"))});

    ToolSep(&used);

    // 3. ROAD PATHING (Issue #30: lock order so dragging never scrambles the road, connect/T-junction, unlink)
    ImGui::BeginDisabled(!st.edit || !isRoad);
    if (in.independent) {
        if (commands::Hit("selection loop", BarTool(pf && pf->closed ? "Open loop##btloop" : "Loop road##btloop", pf && pf->closed, full, &used)))
            st.events.push_back(MapEvent{MapEvent::LoopRoad});
        Tip("S&D keeps point order. Close the road between its ends or open the loop.",true);
    } else {
        if (commands::Hit("selection manual path", BarTool("Manual path##btmp", isManual, full, &used)) && pf) {
            MapEvent e{MapEvent::PathMode}; e.area = pf->area; e.road = !isManual; st.events.push_back(e);
        }
        Tip(isManual ? "Manual road pathing is ON: stick order stays locked while dragging, and branches/T-junctions work in one colour. Click to reset to game auto-pathing."
                     : "Turn ON manual road pathing for this colour: locks stick order so dragging never scrambles the road, and enables branches & T-junctions.", true);
    }
    // #43: Connect works only in EDIT (View drops an armed connect each frame), so it greys out there
    if (commands::Hit("selection connect", BarTool("Connect##btcn", st.connectFrom.Ok(), full, &used)) && pf && st.edit) {
        if (st.connectFrom.Ok()) st.connectFrom = {};
        else {
            st.connectFrom = {pf->area, pf->pts[selPoint].id};
            st.placeStick = st.moveAll = false;
        }
    }
    if (!in.Access().EditPoints(in.independent))
        Tip(in.syncPlayer < 0 ? l10n::UiRadialWaitForPlayerSlot : l10n::UiRadialHostGameStakesReadOnly,true);
    else Tip(EditOnlyTip(st, in.independent ? "Click another end to join roads or close a loop. Connect an end to an interior point for a T fork." : "Connect the selected stick to another stick in the same colour (merge chains, close a loop, or attach a T-junction to a trunk stick).").c_str(), true);
    if (commands::Hit("selection unlink", BarTool(pf && pf->unlinked ? "Relink##btul" : "Unlink##btul", pf && pf->unlinked, full, &used)) && pf) {
        MapEvent e{MapEvent::PathAutoSnap}; e.area = pf->area; e.refs = {{pf->area, pf->pts[selPoint].id}}; e.road = pf->unlinked;
        st.events.push_back(e);
    }
    Tip(in.independent ? "Detach a junction, or separate this point from its neighbours. Connect joins the ends again." : pf && pf->unlinked ? "Re-enable auto-snap for this stick." : "Disable auto-snap (unlink) this stick so it stays detached from road legs.", true);
    ImGui::EndDisabled();

    ToolSep(&used);

    // 4. VIEW / OVERLAY
    ImGui::BeginDisabled(!in.Access().StartTracking() && !in.followCurvesOn); // always allow stopping
    if (commands::Hit("selection tracking", BarTool("Tracking##btfc", in.followCurvesOn, full, &used))) st.events.push_back(MapEvent{MapEvent::ToggleFollowCurves});
    ImGui::EndDisabled();
    if (in.followCurvesOn) Tip("Stop S&D tracking.", true);
    else if (!in.Access().StartTracking()) Tip(kCoopTracking, true);
    else shortcutTip(l10n::UiHintStartOrStopSDTracking, {KeyHint(in, "follow curves")});
    if (in.independent && in.drawPassControls) {
        const bool active = in.passPlanned || ImGui::IsPopupOpen("Dig passes");
        if (commands::Hit("selection dig passes", BarTool("Passes##btpasses", active, full, &used))) ImGui::OpenPopup("Dig passes");
        barTip([&](l10n::Sentence& tr) {
            const auto hint = tr(l10n::UiMapPlanSteppedCutsOnTheSelected);
            const auto key = BoundKey(in, "selection dig passes");
            return key.empty() ? hint : tr(l10n::SettingShortcut, {hint, key});
        });
        if (ImGui::BeginPopup("Dig passes")) {
            in.drawPassControls();
            ImGui::EndPopup();
        }
    }
    // The map buttons and field actions can have separate bindings.
    auto overlayKeys = [](l10n::Sentence& tr, std::initializer_list<std::string_view> bindings) {
        std::string keys;
        for (auto it = bindings.begin(); it != bindings.end(); ++it) {
            if (it->empty() || std::find(bindings.begin(), it, *it) != it) continue;
            if (!keys.empty()) keys += " / ";
            keys += *it;
        }
        return keys.empty() ? tr(l10n::SlipUnbound) : keys;
    };
    if (commands::Hit("selection world", BarTool("World##btwo", in.worldOn, full, &used))) st.events.push_back(MapEvent{MapEvent::ToggleWorld});
    barTip([&](l10n::Sentence& tr) {
        const auto keys = overlayKeys(tr, {BoundKey(in, "selection world"), BoundKey(in, "show in world")});
        return tr(l10n::UiHintShowOrHideTheDesignIn, {keys});
    });
    if (commands::Hit("selection depth", LocalBar(in.worldDepthOn ? "Depth##btwd" : "See-thru##btwd",
            in.worldDepthOn ? l10n::UiMapTerrainDepth : l10n::UiMapSeeThru, in.worldDepthOn, full, &used)))
        st.events.push_back(MapEvent{MapEvent::ToggleWorldDepth});
    barTip([&](l10n::Sentence& tr) {
        const auto keys = overlayKeys(tr, {BoundKey(in, "selection depth"), BoundKey(in, "world depth toggle"),
                                           BoundKey(in, "show in world", true)});
        return tr(l10n::UiHintSeeThrough, {keys});
    });
    if (commands::Hit("selection detail", BarTool("Detail##btdet", false, full, &used))) st.events.push_back(MapEvent{MapEvent::CycleWorldDetail});
    barTip([&](l10n::Sentence& tr) {
        const char* mode = in.worldDetailName ? in.worldDetailName : "focus";
        const auto* label = l10n::FindCaption(mode);
        const auto keys = overlayKeys(tr, {BoundKey(in, "selection detail"), BoundKey(in, "world detail")});
        return tr(l10n::UiHintCycleWorldOverlayDetailNow0, {label ? tr(*label) : std::string(mode), keys}) + "\n" + tr(l10n::HintDetailModes);
    });
    if (LocalBar("Side slopes##btslopes", l10n::WorldSlopes, in.settings.worldSideSlopes, full, &used)) {
        MapEvent change{MapEvent::Setting};
        change.name="world side slopes";
        change.value=in.settings.worldSideSlopes ? "off" : "on";
        st.events.push_back(change);
    }
    Tip(l10n::WorldSlopesTip, true);
    if (commands::Hit("selection hud", BarTool("HUD##bthud", in.hudOn, full, &used))) st.events.push_back(MapEvent{MapEvent::ToggleHud});
    shortcutTip(l10n::UiHintShowOrHideTheSurveySlip, {KeyHint(in, "show hud")});
    if (!in.independent && in.isMultiplayer) {
        if (commands::Hit("selection owners", BarTool("Owners##btown", false, full, &used))) st.events.push_back(MapEvent{MapEvent::GroupOwners});
        shortcutTip(l10n::UiHintOpenMultiplayerGroupOwnersPanel0, {KeyHint(in, "group owners")});
    }
    const float y1 = ImGui::GetCursorScreenPos().y;
    st.lastBottomBarH = std::max(std::floor(28 * k), y1 - y0 + 2 * k);
}

inline std::string DrawSlotLabel(const MapInput& in,int slot,l10n::Sentence& t) {
    if (in.independent) {
        if (const auto i=in.sharing.newSlots.find(slot); i!=in.sharing.newSlots.end())
            return "P"+std::to_string(i->second)+":"+t(l10n::DestNew);
    }
    const auto code=SlotLabel(in,slot);
    return in.independent && code=="New" ? t(l10n::DestNew) : code;
}
inline l10n::Line DraftDestination(const MapInput& in, const Pen& pen) {
    using namespace l10n;
    const auto slot = pen.target.area < 0 ? std::string() : SlotLabel(in, pen.target.area);
    return Compose(paper::fMonoBold, [&](Sentence& t) {
        const auto mode = t(pen.kind == 1 ? DestNewRoad : DestNewPad);
        if (pen.target.area < 0) return t(in.independent ? DestBannerNoSlot : DestBannerNoColour, {mode});
        if (!in.independent) return t(pen.target.extend ? DestBannerContinueColour : DestBannerColour, {mode, slot});
        if (slot == "New" && !in.sharing.newSlots.contains(pen.target.area)) return t(DestBannerNew, {mode});
        return t(pen.target.extend ? DestBannerContinueSlot : DestBannerSlot, {mode, DrawSlotLabel(in,pen.target.area,t)});
    });
}

// #35: Dropdown colour picker for NEW ROAD / NEW PAD (matches Add to: dropdown style)
inline void DrawPenColourDropdown(const MapInput& in, Pen& pen, std::map<int,Group>& grp, const std::vector<int>& destinations, float full, float* used) {
    using namespace paper;
    using namespace l10n;
    const float k = S();
    const bool road = pen.kind == 1;
    const int slot = pen.colour < 0 ? pen.target.area : pen.colour;
    const auto name = slot < 0 ? std::string() : SlotLabel(in, slot);
    // Colour names and project codes must still match the legend. Only "New" is a placeholder.
    auto button = [&](Sentence& t) {
        if (slot < 0) return t(in.independent ? DestNoSlot : DestNoColour);
        const auto label = DrawSlotLabel(in,slot,t);
        if (pen.colour < 0) return t(in.independent ? DestAutoSlot : DestAutoColour, {label});
        if (pen.target.area < 0) return t(in.independent ? DestInvalidSlot : DestInvalidColour, {label});
        if (pen.target.extend) return t(in.independent ? DestContinueSlot : DestContinueColour, {label});
        return t(in.independent ? DestSlot : DestColour, {label});
    };
    Sentence english{0};
    std::string id = button(english);
    const auto caption = language ? Compose(fBold, button) : l10n::Line{};
    const Label display = !language || caption.text == id ? Label{} : Label{caption.text.c_str(), caption.font};
    id += "##pc";
    const bool openCol = commands::Hit("draw colour", Tool(id.c_str(), pen.colour >= 0, full, used, "Colour: Yellow (continue)  v", false, false, display));
    if (commands::Hit("draw colour auto", ToolBack())) pen.colour = -1;                               // right-click resets quickly to Auto
    const ImVec2 r0 = ImGui::GetItemRectMin(), r1 = ImGui::GetItemRectMax();
    if (pen.target.area >= 0 || pen.colourWhy.empty()) Tip(in.independent ? DestSlotTip : DestColourTip);
    else if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
        const auto why = DrawingReason(pen.colourWhy, fLabel);
        TipNow(why.text.c_str(), false, why.font);
    }
    const int barCol = pen.colour >= 0 ? pen.colour : pen.target.area;
    if (barCol >= 0) {
        const ImU32 c = SlotColour(in, barCol);
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(r0.x + 3 * k, r1.y - 5 * k), ImVec2(r1.x - 3 * k, r1.y - 2 * k), c);
    }
    if (openCol) ImGui::OpenPopup("##pencol");
    ImGui::SetNextWindowPos(ImVec2(r0.x, r1.y + 2 * k));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(kPaper));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(kInk));
    ImGui::PushStyleColor(ImGuiCol_Header, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.16f)));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.10f)));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.22f)));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, Px(2));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8 * k, 8 * k));
    if (ImGui::BeginPopup("##pencol")) {
      {
        const float rowW = 310 * k, sw = 18 * k;
        auto select = [&](int index, bool locked, const auto& describe) {
            // Hash the entire original row (including padding and ## tag) in either language.
            auto row = describe(english);
            const auto local = language ? Compose(fLabel, describe) : l10n::Line{};
            const bool translated = language && row != local.text;
            Font font(translated ? local.font : fLabel, kLabel);
            const float width = translated ? std::max(rowW, ImGui::CalcTextSize(local.text.c_str()).x) : rowW;
            row += index < 0 ? "##pcr_auto" : "##pcr" + std::to_string(index);
            if (translated) row = local.text + "###" + row;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sw + 6 * k);
            if (commands::Target("draw select colour", ImGui::Selectable(row.c_str(), pen.colour == index, locked ? ImGuiSelectableFlags_Disabled : 0, ImVec2(width, 0))))
                pen.colour = index;
        };
        select(-1, false, [&](Sentence& t) {
            if (!in.independent && pen.colour < 0 && pen.target.area >= 0) return t(DestFirstFree, {name});
            return t(in.independent ? DestNewElement : DestFirstColour);
        });
        if (in.independent) for (const auto& [slot,player]:in.sharing.newSlots)
            select(slot,false,[&](Sentence& t){return t(DestElement,{DrawSlotLabel(in,slot,t)});});
        for (int i : destinations) {
            const bool lk = in.Locked(i);
            const auto code = SlotLabel(in, i);
            const auto& g = grp[i];
            select(i, lk, [&](Sentence& t) {
                auto label = in.independent && code == "New" ? t(DestNew) : code;
                if (!t.index && label.size() < 7) label.resize(7, ' ');
                if (lk) return t(DestLocked, {label});
                if (!g.sticks) return t(in.independent ? DestElement : DestEmpty, {label});
                const auto units = in.independent ? (g.sticks == 1 ? DestPoint : DestPoints)
                                                  : (g.sticks == 1 ? DestStick : DestSticks);
                const auto countText = t(units, {std::to_string(g.sticks)});
                if (road && g.roads && !g.pads) return t(DestExtend, {label, countText});
                const auto kind = g.pads ? (g.roads ? DestMixed : DestPad) : DestRoad;
                return t(DestInUse, {label, t(kind), countText});
            });
            const ImVec2 q0 = ImGui::GetItemRectMin(), q1 = ImGui::GetItemRectMax();
            const ImU32 c = SlotColour(in, i);
            const float cy = std::floor((q0.y + q1.y) * 0.5f);
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(q0.x - sw - 4 * k, cy - 6 * k), ImVec2(q0.x - 4 * k, cy + 6 * k), c);
            ImGui::GetWindowDrawList()->AddRect(ImVec2(q0.x - sw - 4 * k, cy - 6 * k), ImVec2(q0.x - 4 * k, cy + 6 * k), kInk);
        }
      }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(5);
}

inline void DrawSnapControls(Pen& pen, float full, float* used) {
    if (commands::Hit("draw snap", LocalTool("Snap##psn", l10n::DrawSnap, pen.snap, full, used))) pen.snap = !pen.snap;
    Tip(l10n::DrawSnapTip);
    const char* minW = readout::standard ? "Grid 32.81 ft" : "Grid 10 m";
    char spacing[48];
    snprintf(spacing, sizeof spacing, " %.4g %s", readout::Length(kGridSteps[std::clamp(pen.gridIdx, 0, 4)]), readout::Unit());
    const bool next = pen.gridIdx ? commands::Hit("draw grid", LocalValueTool(l10n::DrawGrid, spacing, "##pgr", true, full, used, minW))
                                  : commands::Hit("draw grid", LocalTool("Grid off##pgr", l10n::DrawGridOff, false, full, used, minW));
    if (next) pen.gridIdx = (pen.gridIdx + 1) % 5;
    else if (commands::Hit("draw previous grid", ToolBack())) pen.gridIdx = (pen.gridIdx + 4) % 5;
    Tip(l10n::DrawGridTip);
}

// Enterable numeric control with -/+ steppers (click value to type, right-click resets to 0)
inline void DrawPadNumControl(Pen& pen, l10n::Message name, const char* unit, const char* idTag, double* val,
                              double step, double lo, double hi, bool wrap360, l10n::Message tip, float full, float* used) {
    const char* label = name.text[0];
    char bm[48], bp[48], bv[64], pop[64], inp[48], tag[48];
    snprintf(tag, sizeof tag, "##p%sv", idTag);
    snprintf(bm, sizeof bm, "-##p%sm", idTag);
    snprintf(bp, sizeof bp, "+##p%sp", idTag);
    snprintf(pop, sizeof pop, "Enter %s##p%s", label, idTag);
    snprintf(inp, sizeof inp, "##p%snum", idTag);
    if (commands::Target("pad decrease dimension", Tool(bm, false, full, used))) *val = wrap360 ? NormalizeAngleDeg(*val - step) : std::clamp(*val - step, lo, hi);
    Tip(tip);
    const bool length = !strcmp(unit, " m");
    if (length && readout::standard) unit = " ft";
    const double shown = length ? readout::Length(*val) : *val;
    const double low = length ? readout::Length(lo) : lo, high = length ? readout::Length(hi) : hi;
    if (length && readout::standard)
        snprintf(bv, sizeof bv, ": %s%s", LengthField(*val).c_str(), unit);
    else snprintf(bv, sizeof bv, ": %.4g%s", shown, unit);
    const bool open = commands::Target("pad edit dimension", LocalValueTool(name, bv, tag, *val != 0.0, full, used));
    if (commands::Target("pad reset dimension", ToolBack())) *val = 0.0;
    Tip(tip);
    if (open) {
        if (length) snprintf(pen.padRotInput, sizeof pen.padRotInput, "%s", LengthField(*val, "%.9g").c_str());
        else snprintf(pen.padRotInput, sizeof pen.padRotInput, "%.9g", shown);
        ImGui::OpenPopup(pop);
    }
    if (ImGui::BeginPopup(pop)) {
        char range[64];
        snprintf(range, sizeof range, " (%g ~ %g%s)", low, high, unit);
        const auto heading = l10n::Resolve(name, ImGui::GetFont(), range);
        if (heading.text == label) ImGui::Text("%s (%g to %g%s)", label, low, high, unit);
        else {
            ImGui::PushFont(heading.font, 0);
            ImGui::Text("%s%s", heading.text, range);
            ImGui::PopFont();
        }
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(180 * paper::S());
        const bool enter = ImGui::InputText(inp, pen.padRotInput, sizeof pen.padRotInput,
            ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
        if (commands::Hit("pad apply dimension", LocalPopupButton(l10n::DrawApply)) || enter) {
            double v = 0;
            if (ParseRange(length ? MetricLengthInput(pen.padRotInput, *val).c_str() : pen.padRotInput, v, lo, hi)) {
                *val = wrap360 ? NormalizeAngleDeg(v) : v;
                ImGui::CloseCurrentPopup();
            } else {
                char msg[96];
                snprintf(msg, sizeof msg, "Enter a %s from %g to %g.", length ? "height offset" : label, low, high);
                PenNote(pen, msg, ImGui::GetTime());
            }
        }
        ImGui::EndPopup();
    }
    if (commands::Target("pad increase dimension", Tool(bp, false, full, used))) *val = wrap360 ? NormalizeAngleDeg(*val + step) : std::clamp(*val + step, lo, hi);
    Tip(tip);
}

// #37: Pad Rotation control for 2-corner NEW PAD (0/360 = up / North, clockwise)
inline void DrawPadRotationControl(Pen& pen, float full, float* used) {
    pen.padAngle = NormalizeAngleDeg(pen.padAngle);
    if (commands::Hit("pad rotate left", Tool("-##padrotm", false, full, used))) pen.padAngle = NormalizeAngleDeg(pen.padAngle - 5.0);
    Tip(l10n::PadRotateLeft);
    char rotLab[64];
    snprintf(rotLab, sizeof rotLab, ": %.4g\xC2\xB0", pen.padAngle);
    const bool openRot = commands::Hit("pad angle", LocalValueTool(l10n::PadRotation, rotLab, "##padrot", pen.padAngle != 0.0, full, used, "Pad Rot: 355\xC2\xB0"));
    if (commands::Hit("pad reset angle", ToolBack())) pen.padAngle = 0.0;
    Tip(l10n::PadRotationTip);
    if (openRot) {
        snprintf(pen.padRotInput, sizeof pen.padRotInput, "%.6g", pen.padAngle);
        ImGui::OpenPopup("Enter rotation angle");
    }
    if (ImGui::BeginPopup("Enter rotation angle")) {
        const auto heading = l10n::Resolve(l10n::PadRotationHeading, ImGui::GetFont());
        ImGui::PushFont(heading.font, 0);
        ImGui::TextUnformatted(heading.text);
        ImGui::PopFont();
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(180 * paper::S());
        const bool enter = ImGui::InputText("##padrotnum", pen.padRotInput, sizeof pen.padRotInput,
            ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
        if (commands::Hit("pad apply rotation", LocalPopupButton(l10n::DrawApply)) || enter) {
            double deg = 0;
            if (ParseRange(pen.padRotInput, deg, 0.0, 360.0)) {
                pen.padAngle = NormalizeAngleDeg(deg);
                ImGui::CloseCurrentPopup();
            } else {
                PenNote(pen, "Enter a Rotation Angle from 0 to 360 degrees.", ImGui::GetTime());
            }
        }
        ImGui::EndPopup();
    }
    if (commands::Hit("pad rotate right", Tool("+##padrotp", false, full, used))) pen.padAngle = NormalizeAngleDeg(pen.padAngle + 5.0);
    Tip(l10n::PadRotateRight);
}

// ShapePad triangulates ordinary pads on the display copy. Only the
// authored feature distinguishes a read-only baked strip from an editable pad.
inline bool BakedPad(const MapInput& in, size_t fi) {
    const auto& f = in.design->f[fi];
    if (!f.pad) return false;
    if (!in.project || fi >= in.project->features.size()) return f.shapedPad;
    const auto& source = in.project->features[fi];
    return source.elementId != f.elementId || source.shapedPad;
}

inline const independent::PadLink* LinkedPad(const independent::Project& project, const stake::Feature& road) {
    if (road.pts.empty()) return nullptr;
    for (const auto& link : project.pads)
        if (road.pts.front().id == link.tip || road.pts.back().id == link.tip) return &link;
    return nullptr;
}

// The road and pad can have different elevations at the same plan position.
inline void PadTools(MapState& st, const MapInput& in, const stake::Feature& road, size_t pi,
                     const independent::PadLink* link, float full, float& used) {
    auto emit = [&](MapEvent::Kind kind, uint32_t pad, double length = 0.) {
        MapEvent e{kind};
        e.refs = {{road.area,link ? link->tip : road.pts[pi].id}};
        e.elementId = pad;
        e.x = length;
        st.events.push_back(e);
    };
    if (link) {
        independent::PadRef ref;
        if (!independent::ResolvePad(*in.project,*link,ref)) return;
        const auto fitted = in.padLength.find(road.area);
        const double length = fitted == in.padLength.end() ? 0 : fitted->second;
        const auto& pad = in.project->features[ref.pad];
        const auto distance = l10n::Compose(ImGui::GetFont(),[&](l10n::Sentence& tr) {
            return tr(l10n::PropPadRun,{road.Code(),pad.Code(),PreviewNumber(readout::Length(length),"%.1f"),
                readout::Unit(),length <= 0 ? tr(l10n::PropUnavailable) : link->length ? "" : tr(l10n::PropAutomatic)});
        });
        LocalWrappedText(distance);
        used = 0;
        if (commands::Hit("pad auto length", Tool("Auto##padauto", !link->length, full, &used))) emit(MapEvent::PadLength,link->pad);
        Tip("Fit the transition length from the pad edge along the road within the slope limit.");
        const double run = link->length ? link->length : length;
        ImGui::BeginDisabled(run <= 5);
        if (commands::Hit("pad shorter", Tool(readout::standard ? "-16.4 ft##padless" : "-5 m##padless", false, full, &used))) emit(MapEvent::PadLength,link->pad,run-5);
        ImGui::EndDisabled();
        if (commands::Hit("pad longer", Tool(readout::standard ? "+16.4 ft##padmore" : "+5 m##padmore", false, full, &used))) emit(MapEvent::PadLength,link->pad,run+5);
        Tip("Extend the transition farther along the road for a gentler grade.");
        if (commands::Hit("pad detach", Tool("Detach pad##padoff", false, full, &used))) emit(MapEvent::DetachPad,link->pad);
        Tip("Remove the transition and keep the original road and pad heights.");
        return;
    }
    if (pi && pi+1 != road.pts.size()) return;
    const auto& q = road.pts[pi];
    for (size_t i = 0; i < in.design->f.size(); ++i) {
        const auto& pad = in.design->f[i];
        double top;
        if (!pad.pad || BakedPad(in,i) || st.mapHide.Has(pad.area) || !stake::PadTop(pad,q.x,q.z,&top)) continue;
        char button[80];
        snprintf(button,sizeof button,"Join pad %s##joinpad%u_%u",pad.Code().c_str(),q.id,pad.elementId);
        const auto caption = l10n::Format(l10n::PropPadJoin,paper::fBold,{pad.Code()});
        if (commands::Target("pad join target", Tool(button,false,full,&used,nullptr,false,false,{caption.text.c_str(),caption.font})))
            emit(MapEvent::JoinPad,pad.elementId);
        ValueTip(l10n::PropBlend,{road.Code(),pad.Code(),PreviewNumber(readout::Length(top),"%.3f"),readout::Unit()});
    }
}

inline const char* PadFitHint(const std::string& why) {
    if (why == "Insufficient length for pad transition")
        return "Lengthen the approach or bring the road and pad heights closer.";
    if (why == "Pad face exceeds transition grade") return "Reduce the pad slope below 20%.";
    if (why == "Road never leaves the pad") return "Extend the other end beyond the pad.";
    if (why == "Road returns to this pad") return "Route the road so it enters the pad only once.";
    if (why == "Choose a triangulated pad") return "Use an untrimmed pad with at least three corners.";
    return why.c_str();
}

// Start at either feature. Only the endpoint inside the pad is sent to the editor,
// even when the selected point is a yard corner or the other end of the road.
inline void PadConnections(MapState& st, const MapInput& in, size_t fi, float full) {
    const auto& features = in.design->f;
    const auto& sel = features[fi];
    if (BakedPad(in,fi) || sel.pts.size()<(sel.pad ? 3u : 2u) || (!sel.pad && sel.closed)) return;
    const auto& project = *in.project;
    auto note = [full](const char* message) {
        PanelNote(message,full);
    };
    const auto button = [&](const char* text, const l10n::Line& caption) {
        return MapButton(text,ImVec2(full,0),false,paper::kCaps,std::floor(24*paper::S()),{caption.text.c_str(),caption.font});
    };
    if (!sel.pad) {
        if (auto* link = LinkedPad(project,sel)) {
            if (!in.settings.roadCurves) note("Turn on Road curves in Roads & Curves.");
            float used = 0;
            ImGui::BeginDisabled(!st.edit);
            PadTools(st,in,sel,0,link,full,used);
            ImGui::EndDisabled();
            ImGui::Separator();
            return;
        }
    }
    bool offered = false, hasPad = sel.pad;
    size_t next = 0;
    for (size_t i=0; i<features.size(); ++i) {
        const size_t first = next;
        next += features[i].pts.size();
        if (i==fi || st.mapHide.Has(features[i].area) || sel.pad==features[i].pad) continue;
        const auto& road = sel.pad ? features[i] : sel;
        const auto& pad = sel.pad ? sel : features[i];
        if (road.closed || road.pts.size()<2 || BakedPad(in,sel.pad ? fi : i) || pad.pts.size()<3) continue;
        hasPad = true;
        char label[128];
        if (const auto* link = sel.pad ? LinkedPad(project,road) : nullptr) {
            if (link->pad != pad.elementId) continue;
            snprintf(label,sizeof label,"Select %s (joined)##padroad%u",road.Code().c_str(),link->tip);
            if (commands::Target("pad show joined road", button(label,l10n::Format(l10n::PropJoined,paper::fBold,{road.Code()})))) {
                st.multi.clear();
                st.events.push_back({MapEvent::Select,first+(road.pts.front().id==link->tip ? 0 : road.pts.size()-1)});
            }
            Tip("Select this road to adjust the entrance, detach it or use S&D tracking.");
            offered = true;
            continue;
        }
        for (size_t pi : {size_t(0),road.pts.size()-1}) {
            const auto& q = road.pts[pi];
            double top;
            if (!stake::PadTop(pad,q.x,q.z,&top)) continue;
            offered = true;
            const auto fit = in.settings.roadCurves && in.previewPad ? in.previewPad(q.id,pad.elementId) : PadFit{};
            char pair[64];
            snprintf(pair,sizeof pair,"%s #%d to %s",road.Code().c_str(),q.n ? int(q.n) : int(pi)+1,pad.Code().c_str());
            const bool blocked = !in.settings.roadCurves || !fit.error.empty();
            const auto caption = l10n::Compose(blocked ? paper::fLabel : paper::fBold,[&](l10n::Sentence& tr) {
                auto path = tr(l10n::PropPair,{road.Code(),std::to_string(q.n ? int(q.n) : int(pi)+1),pad.Code()});
                if (!blocked) return tr(l10n::PropJoin,{path});
                const auto* reason = !in.settings.roadCurves ? "Turn on Road curves in Roads & Curves." : PadFitHint(fit.error);
                const auto* message = l10n::FindCaption(reason);
                if (!message || strcmp(message->text[0],reason)) tr.complete = false;
                return tr(l10n::PropReason,{path,message && tr.complete ? tr(*message) : std::string(reason)});
            });
            if (blocked) {
                PanelNote(caption.text.c_str(),full,paper::kMuted,caption.font,true);
                continue;
            }
            snprintf(label,sizeof label,"Join %s##quickpad%u_%u",pair,q.id,pad.elementId);
            ImGui::BeginDisabled(!st.edit);
            if (commands::Target("pad fit join", button(label,caption))) {
                MapEvent e{MapEvent::JoinPad};
                e.refs = {{road.area,q.id}};
                e.elementId = pad.elementId;
                st.events.push_back(e);
            }
            ImGui::EndDisabled();
            Tip("Fit the road to the pad edge. Both keep their original point heights.");
            if (fit.length>0) {
                const auto distance = l10n::Format(l10n::PropAutoEdge,paper::fLabel,
                    {PreviewNumber(readout::Length(fit.length),"%.1f"),readout::Unit()});
                PanelNote(distance.text.c_str(),full,paper::kMuted,distance.font,true);
            }
        }
    }
    if (!offered && hasPad)
        note(sel.pad ? "Place an open road end inside this pad to join it." : "Place either road end on a visible pad to join it.");
    if (offered || hasPad) ImGui::Separator();
}

// Offer both ends even when the last point placed was the free end.
// Nothing is inserted or moved until the player chooses an approach.
inline void ForkTools(MapState& st, const MapInput& in, size_t fi, size_t pi, float full, float& used, bool properties=false) {
    if (!in.project) return;
    const auto& selected = in.design->f[fi];
    if (selected.pad) return;
    const auto& project = *in.project;
    auto note = [&](const char* text) {
        PanelNote(text,full);
        used=0;
    };
    if (!properties) PadTools(st,in,selected,pi,LinkedPad(project,selected),full,used);
    if (selected.closed || selected.pts.size()<2 || LinkedPad(project,selected)) {
        note(selected.closed ? "Open the loop to join roads." : selected.pts.size()<2 ?
             "A junction needs at least two points on the branch." : "Detach the pad to join another road.");
        return;
    }
    const bool curves=in.settings.roadCurves;
    if (!curves) note("Junctions need Road curves. Turn them on in Roads & Curves.");
    bool shown=false;
    auto offer = [&](const stake::Feature& main,const stake::Feature& branch,const stake::P& tip,
                     size_t at,bool segment,const independent::ForkLink* link) {
        const auto& anchor=main.pts[at];
        const auto& left=main.pts[segment ? at : at-1];
        const auto& right=main.pts[at+1];
        shown=true;
        char label[180];
        ImGui::Separator();
        const auto junction = l10n::Compose(paper::fLabel,[&](l10n::Sentence& tr) {
            const auto number = std::to_string(anchor.n);
            return tr(link ? l10n::PropFork : l10n::PropConnect,{branch.Code(),std::to_string(tip.n),main.Code(),
                segment ? tr(l10n::PropSegment,{number}) : "#" + number});
        });
        PanelNote(junction.text.c_str(),full,paper::kMuted,junction.font,true);
        used = 0;
        if (segment) note("Join to insert a point at road height. Via uses the current point numbers.");
        if (!segment && anchor.y!=tip.y) {
            note("Heights differ. Shift-drag the road end onto the point to match its height.");
            return;
        }
        if (LinkedPad(project,main) || LinkedPad(project,branch)) {
            note("Detach the pad before joining these roads.");
            return;
        }
        auto event = [&](uint32_t via,double length) {
            MapEvent e{MapEvent::JoinFork};
            e.refs={{main.area,anchor.id},{branch.area,tip.id}};
            if (via) e.refs.push_back({main.area,via});
            if (segment) { e.value="segment"; e.elementId=right.id; }
            e.x=length;
            if (link) e.z=link->gradeLimit;
            return e;
        };
        if (curves) {
            for (const auto* via : {static_cast<const stake::P*>(nullptr),&left,&right}) {
                const uint32_t id=via ? via->id : 0;
                const bool current=link && link->approach==id;
                auto e=event(id,link ? link->length : 0.);
                const auto why=in.previewFork ? in.previewFork(e) : std::string{};
                if (!via) snprintf(label,sizeof label,"T fork##t%u_%u",tip.id,anchor.id);
                else snprintf(label,sizeof label,"Via %s %d##via%u_%u_%u",main.Code().c_str(),
                              via->n,id,tip.id,anchor.id);
                ImGui::BeginDisabled(current || !why.empty());
                const auto caption = via ? l10n::Format(l10n::PropVia,paper::fBold,
                    {main.Code(),std::to_string(via->n)}) : l10n::Line{};
                if (commands::Target("junction type", Tool(label,current,full,&used,nullptr,false,false,
                         via ? l10n::Label{caption.text.c_str(),caption.font} : l10n::Label{}))) st.events.push_back(e);
                ImGui::EndDisabled();
                Tip(via ? "Curve into the branch from this neighbouring point." : "Enter the through road directly.");
                if (!why.empty()) note(why.c_str());
            }
        }
        if (!link) return;
        auto fit=in.forkLength.find(tip.id);
        const double run=link->length ? link->length : fit==in.forkLength.end() ? 0 : fit->second;
        const auto transition = l10n::Compose(paper::fLabel,[&](l10n::Sentence& tr) {
            return tr(l10n::PropRun,{PreviewNumber(readout::Length(run),"%.1f"),readout::Unit(),
                link->length ? "" : tr(l10n::PropAutomatic)});
        });
        PanelNote(transition.text.c_str(),full,paper::kMuted,transition.font,true);
        used = 0;
        auto control=[&](const char* text,bool on=false) {
            snprintf(label,sizeof label,"%s_%u",text,tip.id);
            return Tool(label,on,full,&used);
        };
        ImGui::BeginDisabled(!curves);
        auto change=[&](double length){st.events.push_back(event(link->approach,length));};
        if (commands::Target("fork auto", control("Auto##forkauto",!link->length))) change(0);
        ImGui::BeginDisabled(run<=5);
        if (commands::Target("fork shorter", control(readout::standard ? "-16.4 ft##forkless" : "-5 m##forkless"))) change(run-5);
        ImGui::EndDisabled();
        if (commands::Target("fork longer", control(readout::standard ? "+16.4 ft##forkmore" : "+5 m##forkmore"))) change(run+5);
        ImGui::EndDisabled();
        if (commands::Target("fork detach", control("Detach fork##forkoff"))) {
            MapEvent e{MapEvent::DetachFork};
            e.refs={{branch.area,tip.id}};
            st.events.push_back(e);
        }
        Tip("Keep both roads and let these points move independently again.");
    };
    // Show all existing connections on either road and unlinked ends on
    // the selected road. Also offer branches touching the selected trunk.
    for (const auto& branch : in.design->f) {
        if (branch.pad || branch.closed || branch.pts.size()<2) continue;
        for (const auto* tip : {&branch.pts.front(),&branch.pts.back()}) {
            auto link=std::find_if(project.forks.begin(),project.forks.end(),[&](const auto& l){return l.tip==tip->id;});
            if (link==project.forks.end() && st.mapHide.Has(branch.area)) continue;
            // Only the selected branch needs a scan of all through roads.
            const size_t first = &branch==&selected ? 0 : fi;
            const size_t end = &branch==&selected ? in.design->f.size() : fi+1;
            for (size_t mi=first;mi<end;++mi) {
                const auto& main=in.design->f[mi];
                if (&main==&branch || main.pad || main.closed ||
                    main.pts.size()<2 || (link==project.forks.end() && st.mapHide.Has(main.area))) continue;
                for (size_t j=0; j+1<main.pts.size(); ++j) {
                    const auto& a=main.pts[j];
                    if (link!=project.forks.end()) {
                        if (link->main==a.id && link->surfaceAnchor) {
                            shown=true;
                            note(("Fitted join " + branch.Code() + " to " + main.Code()).c_str());
                            ImGui::PushID(int(tip->id));
                            if (commands::Target("detach fitted join", Tool("Detach fitted join",false,full,&used))) {
                                MapEvent e{MapEvent::DetachFork}; e.refs={{branch.area,tip->id}};
                                st.events.push_back(std::move(e));
                            }
                            ImGui::PopID();
                        } else if (j && link->main==a.id) offer(main,branch,*tip,j,false,&*link);
                    } else if (j && a.x==tip->x && a.z==tip->z) {
                        offer(main,branch,*tip,j,false,nullptr);
                    } else {
                        stake::P projected;
                        if (independent::SegmentAnchor(a,main.pts[j+1],*tip,projected))
                            offer(main,branch,*tip,j,true,nullptr);
                    }
                }
            }
        }
    }
    if (!shown && curves) note("Junctions: snap a road end to a segment or interior point. Shift-drag to match a point.");
    ImGui::Separator();
    used=0;
}

// Only translate known display strings. Network state, diagnostics, revisions
// and the filename after the first newline stay exactly as the host supplied them.
inline l10n::Line SyncLine(std::string_view raw) {
    using namespace l10n;
    auto* face = paper::fLabel;
    if (language) {
        constexpr std::string_view guests = "Connected guests: ", progress = "Receiving survey ";
        auto digits = [](std::string_view s) { return !s.empty() && s.find_first_not_of("0123456789") == s.npos; };
        if (raw.starts_with(guests) && digits(raw.substr(guests.size())))
            return Format(FileCount, face, {raw.substr(guests.size())});
        if (raw.starts_with(progress) && raw.ends_with("%")) {
            const auto value = raw.substr(progress.size(), raw.size() - progress.size() - 1);
            if (digits(value)) return Format(FileProgress, face, {value});
        }
        auto note = raw.substr(0, raw.find('\n'));
        const auto rev = note.rfind("  r");
        if (rev != note.npos && digits(note.substr(rev + 3))) note = note.substr(0, rev);
        static constexpr Message labels[] = {
            SourceStakes, FileEngineering, FileOverrides, FileGeometry, FileView, FileGround,
            FileMatch, FileDifferent, FileInvalid, FileCheck, FileWait, FileLocal, FileHost, FileOmitted,
            FileManual, FileSession, FileSteamNone, FileSteam, FileIdentity, FileConnection, FileGuests,
            FileHostWait, FileReceiving, FileConnected, FileChanged, FileWaitStakes, FileFailed, FileExported,
            FileCannotRead, FileWrongSite, FileOtherHost, FileOlder, FileOpening, FileValidStakes, FileMismatch,
            FileSynced, FileSnapshot, FileDiffers, FileRejected, FileGettingSurvey, FileNoSurvey, FileUnsupported,
            FileExporting, FileUpdating, FileWaitGuests, FileSurveyMissing, FilePreparing, FileSharing,
            FileWaitingDesign, FileInvalidDesign
        };
        for (auto m : labels) if (note == m.text[0])
            return Compose(face, [&](Sentence& t) { return t(m) + std::string(raw.substr(note.size())); });
    }
    return {std::string(raw), face};
}

inline void FileNote(l10n::Message msg, float width) {
    const auto label = l10n::Resolve(msg, paper::fLabel);
    PanelNote(label.text, width, paper::kMuted, label.font);
}
inline void MultiplayerMenu(MapState& st, const MapInput& in, float width) {
    using namespace l10n;
    const auto& s = in.sharing;
    const bool joined = in.syncPlayer >= 0 && in.syncPlayer < 8;
    auto note = [&](Message msg, std::initializer_list<std::string_view> args = {}) {
        const auto line = Format(msg,paper::fLabel,args);
        PanelNote(line.text.c_str(),width,paper::kInk,line.font,true);
    };
    auto toggle = [&](Message label, bool checked, bool enabled, const char* name) {
        ImGui::BeginDisabled(!enabled);
        if (LocalWidget(label.text[0],label,[&](const char* text) { return ImGui::Checkbox(text,&checked); })) {
            MapEvent change{MapEvent::DesignSync};
            change.name=name; change.area=checked ? 1 : 0;
            st.events.push_back(std::move(change));
        }
        ImGui::EndDisabled();
    };
    if (!joined) note(UiRadialWaitForPlayerSlot);
    else if (in.syncPlayer==0) note(CrewHost);
    else note(CrewGuest,{std::to_string(in.syncPlayer)});
    note(CrewCounts,{std::to_string(s.connected),std::to_string(s.projects.size())});
    for (const auto& [player,edits] : s.projects)
        note(edits ? CrewPlayerEdits : CrewPlayerView,{std::to_string(player)});
    for (const auto& p : s.editors)
        if (std::none_of(s.projects.begin(),s.projects.end(),[&](const auto& q){ return q.first==p.player; }))
            note(CrewPlayerPrivate,{std::to_string(p.player)});
    if (s.connected>int(s.projects.size())) FileNote(CrewNoProject,width);
    ImGui::Separator();
    auto warn = [&](Message msg) {
        const auto line = Resolve(msg,paper::fLabel);
        PanelNote(line.text,width,paper::kRed,line.font,true);
    };
    if (!in.independent) {
        ImGui::BeginDisabled(!joined || !in.canSwitchSource || !st.pen.draft.empty() || st.pendingPen.has_value());
        if (LocalWidget("Open S&D points",CrewOpenPoints,[](const char* text){return ImGui::Button(text);})) {
            st.events.push_back(MapEvent{MapEvent::SwitchSource});
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        if (!s.active && s.firstSave) warn(CrewSaveFirst);
        else if (s.again) warn(CrewShareAgain);
        FileNote(CrewSwitch,width);
    }
    if (in.independent || s.active) {
        toggle(UiShareMyProject,s.active,s.active || (joined && in.independent && s.ready),"points_share");
        if (!s.active && !s.ready) {
            // The reason belongs right under the disabled box and on hover.
            const auto reason = s.firstSave ? CrewSaveFirst : s.needsSave ? CrewUnlinked : CrewWaiting;
            Tip(reason);
            if (s.needsSave) warn(reason);
            else note(reason);
            if (s.needsSave && !s.firstSave) {
                if (!s.empty && LocalWidget("Export##crew",FileExport,[](const char* text){return ImGui::Button(text);})) {
                    st.events.push_back(MapEvent{MapEvent::Export});
                    ImGui::CloseCurrentPopup();
                }
            }
        }
        if (s.again) warn(CrewShareAgain);
        if (s.active && s.empty) note(CrewEmpty);
        FileNote(s.active ? UiShareMyProjectHelp : CrewPrivate,width);
        if (in.independent && s.active) {
            auto permission=[&](bool allow,uint64_t connection) {
                MapEvent change{MapEvent::DesignSync};
                change.name="points_edit"; change.area=allow;
                for (const auto& p:s.editors)
                    if (!connection || p.connection==connection) change.editConnections.push_back(p.connection);
                st.events.push_back(std::move(change));
            };
            for (const auto& p:s.editors) {
                auto label=Format(CrewAllowPlayer,paper::fLabel,{std::to_string(p.player)});
                bool granted=p.granted;
                ImGui::PushFont(label.font,0);
                ImGui::PushID(std::to_string(p.connection).c_str());
                if (ImGui::Checkbox(label.text.c_str(),&granted)) permission(granted,p.connection);
                ImGui::PopID();
                ImGui::PopFont();
            }
            // Two actions on the players listed above. A checkbox would leave a partial grant ambiguous.
            auto some=[&](bool granted) {
                return std::any_of(s.editors.begin(),s.editors.end(),[&](const auto& p){return p.granted==granted;});
            };
            float used=0;
            ImGui::BeginDisabled(!joined || !some(false));
            if (LocalTool("##crew_allow",CrewAllowEdits,false,width,&used)) permission(true,0);
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!some(true));
            if (LocalTool("##crew_revoke",CrewRevokeEdits,false,width,&used)) permission(false,0);
            ImGui::EndDisabled();
            FileNote(CrewEditHelp,width);
        }
    }
    ImGui::Separator();
    toggle(UiShareDriverLabels,s.drivers,joined || s.drivers,"drivers");
    FileNote(UiShareDriverHelp,width);
    ImGui::Separator();
    note(FileMultiplayer);
    float used = 0;
    ImGui::BeginDisabled(!joined || in.syncBusy || !in.fromSticks);
    if (LocalTool("##crew_sync",in.autoSync ? FileAutoOn : FileAutoOff,in.autoSync,width,&used)) {
        MapEvent e{MapEvent::DesignSync};
        e.name=in.autoSync ? "manual" : "auto";
        st.events.push_back(std::move(e));
    }
    Tip(FileAutoTip);
    ImGui::EndDisabled();
    if (LocalTool("##crew_owners",UiOwnersGroupOwners,false,width,&used)) {
        st.events.push_back(MapEvent{MapEvent::GroupOwners});
        ImGui::CloseCurrentPopup();
    }
    note(CrewKeys,{KeyHint(in,"group owners"),KeyHint(in,"redo edit")});
    if (keybind::HasCtrlKey(BoundKey(in,"group owners"),"Y")) note(CrewKeyConflict);
    if (!in.networkStatus.empty()) {
        const auto line=SyncLine(in.networkStatus);
        PanelNote(line.text.c_str(),width,paper::kMuted,line.font);
    }
    FileNote(CrewStakes,width);
}

inline void SnapshotTools(MapState& st, const MapInput& in, float full) {
    using namespace paper;
    using namespace l10n;
    if (in.isMultiplayer && !in.independent && in.syncPlayer >= 0) {
        ImGui::Separator();
        FileNote(FileMultiplayer, full);
        float used = 0;
        MapEvent e{MapEvent::DesignSync};
        ImGui::BeginDisabled(in.syncBusy);
        if (commands::Hit("sync automatic", LocalTool(in.autoSync ? "Auto sync: on##syncAuto" : "Auto sync: off##syncAuto",
                      in.autoSync ? FileAutoOn : FileAutoOff, in.autoSync, full, &used)))
            e.name = in.autoSync ? "manual" : "auto";
        Tip(FileAutoTip);
        auto statusNote = [&](const std::string& text) {
            const auto line = SyncLine(text);
            PanelNote(line.text.c_str(), full, kMuted, line.font);
        };
        if (!in.networkStatus.empty()) statusNote(in.networkStatus);
        used = 0;
        FileNote(FilePause, full);
        if (in.syncPlayer==0) {
            if (commands::Hit("sync export design", LocalTool("Export design", FileDesign, false, full, &used))) e.name = "export";
            Tip(FileDesignTip);
            if (in.syncSurvey) {
                if (commands::Hit("sync export survey", LocalTool("Export with survey", FileSurvey, false, full, &used))) e.name = "survey";
                Tip(FileSurveyTip);
            }
            if (in.syncExported && commands::Hit("sync share folder", LocalTool("Open share folder", FileOpenShare, false, full, &used))) e.name = "folder";
            if (!in.autoSync && in.syncStatus.empty()) FileNote(FileSend, full);
        } else {
            if (commands::Hit("sync open snapshot", LocalTool("Open snapshot", FileOpen, false, full, &used))) e.name = "open";
            if (!in.autoSync && in.syncStatus.empty()) FileNote(FileChoose, full);
        }
        if (!in.syncStatus.empty()) {
            if (!in.autoSync && commands::Hit("sync close snapshot", LocalTool(in.syncPlayer ? "Close snapshot" : "Done", in.syncPlayer ? FileStop : FileDone, true, full, &used))) e.name = "stop";
            statusNote(in.syncStatus);
            if (!in.syncChecks.empty() && ImGui::BeginTable("##designChecks",2,
                    ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerH,ImVec2(full,0))) {
                Font f(fLabel,kSmall);
                for (const auto& [name,result] : in.syncChecks) {
                    ImGui::TableNextColumn();
                    LocalWrappedText(SyncLine(name));
                    ImGui::TableNextColumn();
                    const auto colour = result=="MATCH" ? IM_COL32(40,120,50,255) :
                        result=="DIFFERENT" || result=="INVALID" || result=="CHECK DESIGN" ? kRed : kInk;
                    ImGui::PushStyleColor(ImGuiCol_Text, colour);
                    LocalWrappedText(SyncLine(result));
                    ImGui::PopStyleColor();
                }
                ImGui::EndTable();
            }
            const auto status = QuantityStatusLine(in.syncQuantities);
            PanelNote(status.text.c_str(), full, kMuted, status.font);
        }
        ImGui::EndDisabled();
        if (!e.name.empty()) st.events.push_back(std::move(e));
    }
}

// Check saved links, including transitions which could not be fitted.
// Use the same rule for Elements, Bake and the final game copy.
inline const char* RoadBakeBlock(const stake::Feature& road, const independent::Project* project, bool curves) {
    if (road.pad) return nullptr;
    if (road.closed) return "Choose Open loop before baking this road.";
    if (!curves) return "Turn on Road curves before baking.";
    if (road.pts.size()<2) return "Add another road point before baking.";
    if (!project) return nullptr;
    auto owns = [&](uint32_t id) {
        return id && std::any_of(road.pts.begin(),road.pts.end(),[&](const auto& p){return p.id==id;});
    };
    for (const auto& link : project->forks)
        if (owns(link.main) || owns(link.tip)) return "Detach the fork before baking this road.";
    for (const auto& link : project->pads)
        if (owns(link.tip)) return "Detach the pad transition before baking this road.";
    return nullptr;
}

inline MapEvent WholeGameBake(const MapInput& in, size_t feature) {
    const auto& element = in.design->f[feature];
    MapEvent e{in.independent ? MapEvent::PreviewGameBake : MapEvent::BakeBank};
    e.area = element.area;
    e.elementId = element.elementId;
    e.stake = feature;
    e.nativeBake = !in.independent;
    return e;
}

inline const char* GuestBakeBlock(const MapInput& in) {
    if (in.Access().EditGameStakes()) return nullptr;
    if (in.guestBakeUnresolved) return "Stake change unresolved. Check with the host and reload the site before editing.";
    if (in.guestEditing) return "Waiting for the host copy. Esc stops remaining requests.";
    if (in.guestBakeRunning) return "Guest bake in progress. Keep the map open.";
    return nullptr;
}
// Why a menu cannot preview a bake of this element, or of the stretch between selected points. Null when it can.
inline const char* BakePreviewBlock(const MapState& st, const MapInput& in, const stake::Feature& ft, bool section = false) {
    if (auto why = GuestBakeBlock(in)) return why;
    if (in.Locked(ft.area) && !in.Shared(ft)) return "Unlock the selection first.";
    if (!in.independent && ft.pad) return "This is already a game pad. Select its colour for Hold Grade.";
    if (in.independent)
        if (const char* why = RoadBakeBlock(ft, in.project, in.settings.roadCurves)) return why;
    if (section && ft.closed) return "Choose Open loop before baking this road.";
    if (!in.fromSticks) return "Choose Game stakes as your configured design source to plant.";
    if (in.independent && !in.canSwitchSource) return "Wait for your player number before copying S&D elements to game stakes.";
    if (st.gameBake) return "Confirm or cancel the current preview first.";
    if (st.pen.kind) return "Finish or cancel drawing first.";
    if (!in.independent && !in.Access().EditGameStakes() && !in.guestBake)
        return "Guest bake unavailable. Check the live Game stakes and your session.";
    return nullptr;
}
// refs: two or more points of one road, for the stretch between the outermost ones
inline MapEvent SectionGameBake(const MapInput& in, size_t feature, std::vector<StickRef> refs) {
    MapEvent e = WholeGameBake(in, feature);
    e.roadSection = true; e.refs = std::move(refs);
    return e;
}

// Bake menu, Game stakes view: into S&D, the other way from baking.
inline void StakeCopyTools(MapState& st, const MapInput& in, const std::vector<StickRef>& chosen,
                           bool resolved, float width) {
    using namespace paper;
    const float h = std::floor(25*S());
    const bool can = CanCopyStakes(in);
    ImGui::Separator();
    if (l10n::language) ImGui::TextUnformatted(l10n::Display("Game stakes to S&D").get());
    else Sub("Game stakes to S&D");
    PanelNote(StakeCopyNote(in),width);
    if (!can) PanelNote(in.followingHost ? "Turn off Auto sync and close the snapshot to copy live stakes." : "Copying needs live Game stakes.",width);
    ImGui::BeginDisabled(!can);
    if (MapButton("Convert to S&D...##convertStakes",ImVec2(width,0),false,kCaps,h)) {
        st.OpenStakeCopy();
        ImGui::CloseCurrentPopup();
    }
    Tip("Open the import panel to choose whole colours and confirm the copy.");
    ImGui::EndDisabled();

    // The confirmation covers exactly the stakes counted here. A reopened menu or any change starts over.
    const double now = ImGui::GetTime();
    const bool ready = can && st.edit && !in.sharing.active && chosen.size() >= 2 && resolved &&
        std::all_of(chosen.begin(),chosen.end(),[](const StickRef& r) { return r.Ok() && r.area < 8; });
    if (!ready || ImGui::IsWindowAppearing() || now >= st.copySelectionUntil || !SameStakes(st.copySelection,chosen)) {
        st.copySelectionUntil = 0; st.copySelection.clear();
    }
    const bool armed = st.copySelectionUntil > 0;
    ImGui::BeginDisabled(!ready);
    if (MapButton(armed ? "Confirm copy##copySelected" : "Copy selected stakes to S&D##copySelected",ImVec2(width,0),armed,kCaps,h)) {
        if (armed) {
            MapEvent e{MapEvent::CopyStakesToProject};
            e.area = -2;
            e.refs = std::move(st.copySelection);
            st.events.push_back(std::move(e));
            st.copySelectionUntil = 0; st.copySelection.clear();
            ImGui::CloseCurrentPopup();
        } else { st.copySelection = chosen; st.copySelectionUntil = now + 10; }
    }
    Tip("Copy only the selected stakes. The road connects the points you keep. Undo in S&D points removes the copy.");
    ImGui::EndDisabled();
    if (chosen.size() < 2) PanelNote("Select at least 2 stakes per road or 3 per pad.",width);
    else {
        unsigned colours = 0;
        for (const auto& r : chosen) if (r.area >= 0 && r.area < 8) colours |= 1u << r.area;
        const auto line = l10n::Format(l10n::StakeCopyCounts,fLabel,{std::to_string(chosen.size()),std::to_string(std::popcount(colours))});
        PanelNote(line.text.c_str(),width,kInk,line.font,true);
        if (armed) PanelNote("Click again within 10 s to copy.",width);
        else if (can && !st.edit) PanelNote("Choose Edit to copy the selected stakes.",width);
    }
}

inline void BakeToolsMenu(MapState& st, const MapInput& in, const std::vector<StickRef>& chosen, float width) {
    using namespace paper;
    using E = MapEvent;
    const auto found = in.design ? selection::Resolve(*in.design,chosen) : std::vector<selection::Found>{};
    const bool single = !found.empty() && found.size()==chosen.size() &&
        std::all_of(found.begin(),found.end(),[&](const auto& q){ return q.feature==found.front().feature; });
    const auto* ft = single ? &in.design->f[found.front().feature] : nullptr;
    const bool guest = !in.Access().EditGameStakes();
    ImGui::Dummy(ImVec2(width,0));
    if (l10n::language) ImGui::TextUnformatted(l10n::Display("Grade with Dirt Town").get());
    else Sub("Grade with Dirt Town");
    PanelNote("Bake a road or pad for Dirt Town's Hold Grade. Check the preview for which game colours it will use. Dirt Town needs game stakes at least 0.5 m (1.64 ft) apart, even in different colours.",width);
    if (commands::Hit("bake help", MapButton("How baking works##bakeHelp",ImVec2(width,0),st.bakeHelp,kCaps,std::floor(25*S())))) {
        st.bakeHelp = !st.bakeHelp || ImGui::IsWindowAppearing();
        if (st.bakeHelp) commands::Keep();
    }
    if (st.bakeHelp) {
        PanelNote("1. Preview. Check the shaded area, colour and stake count. Nothing is planted yet.",width);
        PanelNote("2. Confirm bake. S&D plants stakes along both road edges in that colour. Your road stays unchanged.",width);
        PanelNote("3. Check. Close the map, select the new colour in Dirt Town and compare its grade grid before using Hold Grade.",width);
        PanelNote(guest ? "4. Compare. Ask the host to confirm the pad before anyone grades." :
                          "4. Redo. A bake does not follow later road changes. Undo it, adjust the road and bake again.",width);
    }
    const auto* waiting = GuestBakeBlock(in);
    if (waiting) PanelNote(waiting,width);
    else if (guest && in.independent) PanelNote("The host plants your bake in a colour open to you. Keep the map open. Esc stops remaining requests.",width);
    else if (guest && in.guestBake) PanelNote("Get host agreement. For more than 40 m or 24 stakes, use Auto subdivide.",width);
    else if (guest && ToolAccess::kGuestStakeRequests && in.followingHost) PanelNote("Turn off Auto sync and close the shared design before baking.",width);
    else if (guest && ToolAccess::kGuestStakeRequests) PanelNote("Guest bake unavailable. Check the live Game stakes and your session.",width);
    else if (guest) PanelNote("Only the host can plant. Choose the host's pad colour and compare the grade grid before grading.",width);
    if (st.gameBake) PanelNote("Confirm or cancel the current preview first.",width);
    else if (st.pen.kind) PanelNote("Finish or cancel drawing first.",width);
    else if (!ft) PanelNote(chosen.empty() ? "Select a road or pad on the map." : "Choose points from one element.",width);
    else if (in.Locked(ft->area) && !in.Shared(*ft)) PanelNote("Unlock the selection first.",width);
    else {
        PanelNote(ft->name.empty() ? SlotLabel(in,ft->area).c_str() : ft->name.c_str(),width,kInk,fLabel,true);
        auto action = [&](const char* label, E::Kind kind, bool section=false, bool divide=false) {
            const char* command = divide ? "bake subdivide" : section ? "bake section" :
                kind == E::PreviewSelectedBake ? "bake selected" : kind == E::BakeBank && in.independent ? "bake design pad" :
                ft->pad ? "bake game pad" : "bake roadway";
            if (!commands::Hit(command,MapButton(label,ImVec2(width,0),false,kCaps,std::floor(25*S())))) return;
            E e = WholeGameBake(in, found.front().feature);
            e.kind = kind;
            e.roadSection=section;
            e.autoDivide=divide;
            if (section || kind==E::PreviewSelectedBake) e.refs=chosen;
            st.events.push_back(std::move(e));
            ImGui::CloseCurrentPopup();
        };
        const char* block=in.independent ? RoadBakeBlock(*ft,in.project,in.settings.roadCurves) : nullptr;
        if (block) PanelNote(block,width,kRed);
        if (!in.fromSticks) PanelNote("Choose Game stakes as your configured design source to plant.",width);
        else if (!in.independent && ft->pad) PanelNote("This is already a game pad. Select its colour for Hold Grade.",width);
        else if (!in.independent || in.canSwitchSource) {
            ImGui::BeginDisabled(waiting || (guest && !in.independent && (!in.guestBake || ft->pad)));
            if (ft->pad) action("Bake design pad to game pad",E::PreviewGameBake);
            else {
                const auto kind=in.independent ? E::PreviewGameBake : E::BakeBank;
                ImGui::BeginDisabled(block!=nullptr);
                action("Bake roadway to game pad",kind);
                ImGui::EndDisabled();
                ImGui::BeginDisabled(block || chosen.size()<2 || ft->closed);
                action("Bake roadway section",kind,true);
                ImGui::EndDisabled();
                ImGui::BeginDisabled(block || ft->closed || ft->unlinked);
                action(chosen.size()>1 ? "Auto subdivide section" : "Auto subdivide road",kind,chosen.size()>1,true);
                ImGui::EndDisabled();
                if (!guest) {
                    PanelNote("Auto subdivide uses empty, unlocked colours as needed. Select one point for the whole open road or two ends for a section.",width);
                    PanelNote("Ctrl+click two ends on one open road. A section includes all points between them and ends midway around selected bends.",width);
                }
            }
            if (in.independent && !BakedPad(in,found.front().feature)) {
                action("Copy selected points to game stakes",E::PreviewSelectedBake);
                PanelNote("Copies only the selected points. Road points make straight links without banking.",width);
            }
            ImGui::EndDisabled();
        }
        if (in.independent && !ft->pad) {
            ImGui::Separator();
            if (l10n::language) ImGui::TextUnformatted(l10n::Display("Project only").get());
            else Sub("Project only");
            ImGui::BeginDisabled(!st.edit || block);
            action("Create S&D surface strip",E::BakeBank);
            ImGui::EndDisabled();
            PanelNote("Keep a read-only strip in Elements. This does not plant game stakes.",width);
        }
    }
    if (!in.independent && in.fromSticks) StakeCopyTools(st,in,chosen,found.size()==chosen.size(),width);
}

inline const align::Alignment* RulerAlignment(const MapInput& in, bool curves, size_t fi) {
    if (curves && in.aligns)
        for (const auto& al : *in.aligns) if (al.feature == fi) return &al;
    return nullptr;
}

inline size_t PickRoad(const MapState& st, const MapInput& in, int hover, double x, double z) {
    if (!in.design) return size_t(-1);
    size_t fi, pi;
    if (hover >= 0 && in.design->At(size_t(hover), &fi, &pi) && measure::IsRoad(in.design->f[fi])) return fi;
    double best = 11 * paper::S() / st.ppm;
    size_t hit = size_t(-1);
    for (size_t i = 0; i < in.design->f.size(); ++i) {
        const auto& f = in.design->f[i];
        if (st.mapHide.Has(f.area) || !measure::IsRoad(f)) continue;
        const double d = measure::RoadDistance(f, RulerAlignment(in, st.curves, i), x, z);
        if (d < best) { best = d; hit = i; }
    }
    return hit;
}

inline l10n::Line RulerReadout(const stake::P& p, const stake::P& q) {
    using namespace l10n;
    const double dx = q.x-p.x, dz = q.z-p.z, h = std::hypot(dx,dz), rise = q.y-p.y;
    return Compose(paper::fMonoBold, [&](Sentence& t) {
        auto text = t(MapHorizontal, {PreviewDistance(h)});
        if (h > 1e-6) text += "\n" + t(MapBearing, {PreviewNumber(dtools::Bearing(dx,dz), "%05.1f")});
        if (!std::isfinite(rise)) return text + "\n" + t(MapNoHeight);
        text += "\n" + t(MapSlopeLength, {PreviewDistance(std::hypot(h,rise))});
        text += "\n" + t(MapRise, {PreviewDistance(rise, "%+.2f")});
        if (h > 1e-6) text += "    " + t(MapGrade, {PreviewNumber(100*rise/h, "%+.2f")});
        return text;
    });
}

inline void DrawRuler(ImDrawList* dl, const MapState& st, const MapInput& in, const Proj& P,
                      ImVec2 a, ImVec2 b, const std::optional<stake::P>& cursor) {
    using namespace paper;
    const auto& r = st.ruler;
    const float k = S();
    const ImU32 teal = IM_COL32(0, 109, 114, 255);
    auto mark = [&](const stake::P& q) {
        const auto p = P(q.x,q.z);
        dl->AddCircleFilled(p, 5*k, kPaper);
        dl->AddCircle(p, 6*k, teal, 0, Px(2.5f));
    };
    auto line = [&](const stake::P& p, const stake::P& q) {
        const auto u = P(p.x,p.z), v = P(q.x,q.z);
        if (Outside(u,v,a,b)) return;
        dl->AddLine(u,v,kPaper,Px(5));
        Dashed(dl,u,v,teal,Px(3),10*k,5*k);
    };
    l10n::Line label{};
    const auto& tip = r.to ? r.to : cursor;
    if (r.mode == Ruler::Road && in.design && r.road < in.design->f.size()) {
        const auto& road = in.design->f[r.road];
        const auto* al = RulerAlignment(in, st.curves, r.road);
        measure::RoadSegments(road,al,line);
        const auto distance = PreviewDistance(measure::RoadLength(road,al));
        label = l10n::Compose(fMonoBold, [&](l10n::Sentence& t) {
            return (road.elementId ? road.Code() + "  " : "") + t(l10n::MapRoadLength, {distance});
        });
    } else if (r.mode == Ruler::Points) {
        if (r.from && tip) {
            line(*r.from,*tip);
            label = RulerReadout(*r.from,*tip);
        }
        if (r.from) mark(*r.from);
        if (tip) mark(*tip);
    }
    if (label.text.empty() || !tip) return;
    Font font(label.font, kMono);
    const ImVec2 size = ImGui::CalcTextSize(label.text.c_str());
    const ImVec2 box(size.x+16*k, size.y+12*k);
    const auto o = DraftLabelOrigin(P(tip->x,tip->z), box, a,b,st.panelRect,k,{},st.legendBounds,st.scaleRect);
    const ImVec2 end(o.x+box.x,o.y+box.y);
    dl->AddRectFilled(o,end,kPaper,3*k);
    dl->AddRect(o,end,teal,3*k,0,Px(2));
    dl->AddText(ImVec2(o.x+8*k,o.y+6*k),kInk,label.text.c_str());
}

inline int Draw(MapState& st, const MapInput& in, bool* open) {
    st.events.clear();
    g_labelAlpha = 1;
    if (open && !*open) { st.reportOpen = false; LeaveEdit(st); return -1; }
    using namespace paper;
    if (in.site != st.site) { st.Reset(); st.site = in.site; }
    if (!st.keyEditor.Capturing() && !in.typing) commands::Dismiss();
    const int editPlayer = in.isMultiplayer ? in.syncPlayer : -3;
    if (st.editPlayer != -2 && st.editPlayer != editPlayer) {
        LeaveEdit(st);
        st.gameBake.reset();
        st.importOpen = false;
    }
    st.editPlayer = editPlayer;
    const bool guestStakes = !in.Access().EditPoints(in.independent);
    const bool localColours = !in.independent && in.Access().LocalColours();
    const char* editHint = !guestStakes ? kEditOnlyHint : in.syncPlayer < 0 ?
        l10n::UiRadialWaitForPlayerSlot.text[0] : l10n::UiRadialHostGameStakesReadOnly.text[0];
    if (guestStakes) {
        if (st.edit || st.pen.kind || st.pendingPen) LeaveEdit(st);
        st.importOpen = false;
    }
    const bool guestFiles = !in.independent && !in.Access().EditGameStakes();
    if (guestFiles) {
        if (!in.guestBake || (st.gameBake && !st.gameBake->guestBake)) st.gameBake.reset();
    }
    const auto undoKey = BoundKey(in, "undo edit"), redoKey = BoundKey(in, "redo edit");
    const auto rampKey = BoundKey(in, "grade road");
    const char* undo = undoKey.empty() ? "Ctrl+Z (map focused)" : undoKey.c_str();
    auto undoTip = [&](l10n::Message text, bool clearStakes = false) {
        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
        const auto line = l10n::Compose(paper::fLabel, [&](l10n::Sentence& tr) {
            const auto key = undoKey.empty() ? tr(l10n::FootDefaultUndo) : undoKey;
            return clearStakes ? tr(text,{key}) : tr(l10n::HistoryReverse, {tr(text), key});
        });
        TipNow(line.text.c_str(), false, line.font);
    };
    const bool extraUndo = !undoKey.empty() && !SameKey(undoKey.c_str(), "Ctrl+Z");
    const bool extraRedo = !redoKey.empty() && !SameKey(redoKey.c_str(), "Ctrl+Y");
    const int frame = ImGui::GetFrameCount();
    if (frame - st.lastFrame > 1) { st.drag = StickDrag(); st.all = AllDrag(); st.box = BoxDrag(); st.ruler = {}; }   // the window was away: nothing is held
    st.lastFrame = frame;
    size_t selFeature = 0, selPoint = 0;
    const bool hasSel = in.design && in.design->At(in.selected, &selFeature, &selPoint);
    // the multiple selection: gone sticks and locked colours drop out; one left (or the primary stick moved off it) = single
    StickRef selRef;
    if (hasSel) selRef = {in.design->f[selFeature].area, in.design->f[selFeature].pts[selPoint].id};
    if (in.design) selection::Prune(st.multi, *in.design); else st.multi.clear();
    if (!st.multi.empty()) st.multi.erase(std::remove_if(st.multi.begin(), st.multi.end(), [&](const StickRef& r) { return in.Locked(r.area); }), st.multi.end());
    if (st.multi.size() < 2 || (hasSel && !selection::Has(st.multi, selRef))) st.multi.clear();
    const bool many = st.multi.size() >= 2;
    std::vector<StickRef> chosen;                        // what the panel and the batch buttons act on
    if (many) chosen = st.multi; else if (selRef.Ok()) chosen.push_back(selRef);
    if (!st.edit || !CanCopyStakes(in) || in.sharing.active || st.copySurface != in.surfaceSig)
        st.CancelStakeCopy();
    st.copySurface = in.surfaceSig;
    if (!st.importOpen || !in.canConvert) { st.copyConfirmUntil = 0; st.CancelPlantPreview(); }
    if (in.isMultiplayer) { st.convertPicks.clear(); st.CancelPlantPreview(); }
    if (!st.importOpen && st.copyPrefilled) { st.copyColours = 0xFF; st.copyPrefilled = false; }
    // Marks belong to one linked road. A colour can contain several separate chains.
    if (ramp::Any(st.ramp)) {
        const stake::Feature* rf = RampRoad(in, st.ramp);
        if (hasSel && rf != &in.design->f[selFeature]) ramp::Clear(st.ramp);
        else ramp::Prune(st.ramp, [&](uint32_t id) { return rf && ramp::Find(rf->pts, id) >= 0; });
    }
    // the ramp as the key would apply it, and whether it already is: the heights are read back from the game's sticks
    // (in.design), so "applied" is what the game holds, not what the mod asked for
    ramp::Preview rv; bool rvWhole = false; const stake::Feature* rvRoad = nullptr;
    if (ramp::Full(st.ramp)) {
        rvRoad = RampRoad(in, st.ramp);
        const long i0 = rvRoad ? ramp::Find(rvRoad->pts, st.ramp.from) : -1, i1 = rvRoad ? ramp::Find(rvRoad->pts, st.ramp.to) : -1;
        if (i0 >= 0 && i1 >= 0) rv = ramp::Make2(rvRoad->pts, size_t(i0), size_t(i1));
    } else if (!ramp::Any(st.ramp) && in.rampConfirmation && hasSel && !in.design->f[selFeature].pad && !in.design->f[selFeature].unlinked) {
        rvRoad = &in.design->f[selFeature]; rv = ramp::MakeWhole(rvRoad->pts); rvWhole = true;   // armed with no marks: the whole road
    }
    if (in.independent && rv.ok) rv.applied = rv.maxErr < 1e-8;
    const bool rampBig = rv.ok && rv.maxMove > ramp::kConfirmMove;
    const bool rampArmed = rampBig && in.rampConfirmation && rvRoad && ramp::Same(*in.rampConfirmation,
        rvRoad->area, rvWhole ? 0 : st.ramp.from, rvWhole ? 0 : st.ramp.to, rvRoad->pts, rv);
    if (rvWhole && !rampArmed) { rv = {}; rvRoad = nullptr; rvWhole = false; }
    // A level stretch can still be saved for continuation and Profile.
    const bool saveRampRange = in.independent && ramp::Full(st.ramp) && in.stretches &&
        std::none_of(in.stretches->begin(), in.stretches->end(), [&](const auto& s) {
            return !s.edited && s.area == st.ramp.area && s.fromId == st.ramp.from && s.toId == st.ramp.to;
        });
    const auto canApplyRamp = [&] {
        return st.edit && rvRoad && rv.ok && !in.Locked(rvRoad->area) &&
            (!rv.applied || saveRampRange);
    };
    const auto applyMarks = [&] {
        st.events.push_back(MapEvent{MapEvent::RampApply});
        if (rampBig && !rampArmed) commands::Keep();
    };
    auto mapOff = [&](int area) { return st.mapHide.Has(area); };   // hidden on the map (design manager)
    // A display slot may be sparse, even after all other elements are deleted.
    // Only materialize the rows that exist plus available placement destinations.
    std::map<int,Group> grp;
    std::vector<int> destinations;
    if (!in.independent) for (int i = 0; i < 8; ++i) destinations.push_back(i);
    std::map<int,const char*> labels;
    if (in.independent && in.project) {
        for (const auto& f : in.project->features) labels[f.area] = f.name.c_str();
    } else {
        for (int i = 0; i < 8; ++i) labels[i] = in.names[i];
    }
    auto nameFor = [&](int slot) {
        auto it = labels.find(slot);
        return it != labels.end() && it->second ? it->second : "";
    };
    int totalSticks = 0;
    if (in.design) for (auto& ft : in.design->f)
        if (ft.area >= 0 && (ft.area < 8 || in.independent) && !ft.pts.empty()) { Group& g = grp[ft.area]; g.sticks += int(ft.pts.size()); totalSticks += int(ft.pts.size()); (ft.pad ? g.pads : g.roads)++; }
    if (in.independent && in.design) {
        for (const auto& f : in.design->f) destinations.push_back(f.area);
        const int freeSlot = dtools::FirstFreeColour(*in.design,-1,0,nullptr,true);
        if (freeSlot >= 0) destinations.insert(destinations.begin(), freeSlot);
    }
    for (int slot : destinations) grp.try_emplace(slot);
    std::vector<int> visibleRows;
    if (in.independent && in.design) {
        for (const auto& f : in.design->f) if (!f.pts.empty()) visibleRows.push_back(f.area);
    } else {
        for (int i : destinations) if (LegendShows(grp[i], in.Locked(i), *nameFor(i))) visibleRows.push_back(i);
    }
    constexpr int pageSize = MapState::legendPageSize;
    const int pages = std::max(1, (int(visibleRows.size()) + pageSize - 1) / pageSize);
    st.legendPage = std::clamp(st.legendPage, 0, pages - 1);
    st.legendTotal = totalSticks;
    LastTipRect() = ImVec4{};
    ToolMenuRect() = ImVec4{};
    auto stickEvent = [&](MapEvent::Kind kind, size_t i) {      // about stick i, where it is now
        size_t fi = 0, pi = 0;
        if (!in.design || !in.design->At(i, &fi, &pi)) return;
        const stake::P& q = in.design->f[fi].pts[pi];
        st.events.push_back({kind, i, q.x, q.z, q.y});
    };
    auto stakeOf = [&](const StickRef& r) {                     // a stick's place in the design now (size_t(-1): gone)
        if (!in.design || !r.Ok()) return size_t(-1);
        size_t i = 0;
        for (auto& ft : in.design->f) for (auto& q : ft.pts) { if (ft.area == r.area && q.id == r.id) return i; i++; }
        return size_t(-1);
    };
    st.noticeDrawn = false;
    st.noticeRect = st.recorderRect = ImVec4{};
    st.fileMenuRect = ImVec4{};
    st.typingRect = ImVec4{};
    st.scaleRect = st.draftHintRect = st.draftReadoutRect = ImVec4{};
    const float k = S();
    bool listOpen = false;
    std::vector<StickRef> menuZoom;
    bool closeElementsForBake=false;
    auto colourMenu = [&]() {
        // ---- the colour menu (design manager: right-click a legend row's name)
        if (std::exchange(st.openElementMenu,false)) {
            st.colRename=st.confirmElementDelete=false; st.adoptElement=0;
            ImGui::OpenPopup("##colctx");
        }
        ImGui::SetNextWindowPos(ImVec2(st.colMenuAt.x + 4 * k, st.colMenuAt.y + 4 * k), ImGuiCond_Appearing);
        if (ImGui::BeginPopup("##colctx")) {
            {                                          // scope: the font must pop before EndPopup
                Font f(fLabel, kLabel);
                const int ca = st.colMenu;
                const stake::Feature* element=nullptr;
                if (in.independent && in.design) for (const auto& f : in.design->f)
                    if (f.area==ca && f.elementId==st.menuElement) { element=&f; break; }
                if (ca < 0 || !grp.contains(ca) || (in.independent && !element)) ImGui::CloseCurrentPopup();
                else {
                    const bool lk = in.Locked(ca), off = mapOff(ca), wOff = in.worldHide.Has(ca);
                    const char* nm = nameFor(ca);
                    const float rowW = 250 * k;
                    std::vector<StickRef> all;               // the colour's sticks (the game's ids)
                    if (in.design) for (auto& ft : in.design->f) if (ft.area == ca) for (auto& q : ft.pts) if (q.id) all.push_back({ca, q.id});
                    LocalWrappedText(l10n::Compose(fLabel, [&](l10n::Sentence& tr) {
                        const auto& g = grp[ca];
                        return tr(in.independent ? l10n::UiElementHeader : l10n::UiStickHeader, {
                            design_names::Title(SlotLabel(in, ca).c_str(), nm),
                            tr(!g.sticks ? l10n::LegendEmpty : g.pads && g.roads ? l10n::LegendBoth : g.pads ? l10n::LegendPad : l10n::LegendRoad),
                            std::to_string(g.sticks), tr.index || g.sticks == 1 ? "" : "s"});
                    }));
                    auto item = [&](const char* lab, bool on = true, bool keep = false) {
                        ImGui::BeginDisabled(!on);
                        const bool h = ImGui::Selectable(l10n::Display(lab, true).get(), false, keep ? ImGuiSelectableFlags_NoAutoClosePopups : 0, ImVec2(rowW, 0));
                        ImGui::EndDisabled();
                        return h && on;
                    };
                    auto rename = [&](const char* to) {
                        MapEvent e{MapEvent::NameColour}; e.area = ca; e.name = design_names::Clean(to);
                        if (in.independent) e.elementId = st.renameId;
                        st.events.push_back(e);
                        st.colRename = false; ImGui::CloseCurrentPopup();
                    };
                    char lab[96];
                    // Guest names and locks are local to the session.
                    ImGui::BeginDisabled(!st.edit && !localColours);
                    if (!st.colRename) {
                        if (commands::Hit("element rename", item("Rename...##dmR", !in.independent || !lk, true))) {
                            st.colRename = true; st.colFocus = true; st.renameId = 0;
                            if (in.independent && in.design) for (const auto& ft : in.design->f)
                                if (ft.area == ca) st.renameId = ft.elementId;
                            snprintf(st.colName, sizeof st.colName, "%s", nm);
                        }
                    } else {                                 // the rename box: Enter or SAVE keeps it, CLEAR NAME goes back to the colour's own
                        if (st.colFocus) { ImGui::SetKeyboardFocusHere(); st.colFocus = false; }
                        ImGui::SetNextItemWidth(rowW);
                        if (ImGui::InputText("##dmName", st.colName, design_names::kMaxBytes + 1, ImGuiInputTextFlags_EnterReturnsTrue)) rename(st.colName);
                        else if (commands::Hit("element save name", CaptionButton("Save name##dmS", ImVec2(0, 0), false, paper::kCaps))) rename(st.colName);
                        else { ImGui::SameLine(0, 6 * k); if (commands::Hit("element clear name", CaptionButton("Clear name##dmC", ImVec2(0, 0), false, paper::kCaps))) rename(""); }
                    }
                    ImGui::EndDisabled();
                    snprintf(lab, sizeof lab, in.independent ? "Select all %zu points (edit)##dmE" : "Select all %zu sticks (edit)##dmE", all.size());
                    if (commands::Hit("element select all", MenuValue(lab, in.independent ? l10n::UiMenuSelectPoints : l10n::UiMenuSelectStakes, {std::to_string(all.size())}, item, !lk && !off && !all.empty()))) {   // the colour's sticks as the selection, and the active colour
                        if (all.size() >= 2) st.multi = all; else st.multi.clear();
                        stickEvent(MapEvent::Select, stakeOf(all[0]));
                        st.addColour = ca;
                    }
                    if (element) {
                        auto editElement=[&](MapEvent::Kind kind) {
                            MapEvent e{kind};
                            e.area=ca; e.elementId=element->elementId;
                            return e;
                        };
                        if (commands::Hit("element move", item("Move entire element", st.edit && !lk && !all.empty()))) {
                            st.mapHide.Set(ca,false);
                            st.multi=all.size()>1 ? all : std::vector<StickRef>{};
                            st.moveAll=st.placeStick=false; st.continueRoad.reset();
                            st.connectFrom={};
                            menuZoom=all;
                            stickEvent(MapEvent::Select,stakeOf(all.front()));
                        }
                        if (!all.empty() && !element->pad && !element->shapedPad && element->pts.size() >= 2 && !in.Shared(*element)) {
                            if (item("Save road to shelf...##dmSR", st.edit)) {
                                st.focus = false; st.savedRoads.open = true; st.savedRoads.showRecent = false;
                                stickEvent(MapEvent::Select, stakeOf(all.front()));
                                ImGui::CloseCurrentPopup();
                            }
                        }
                        if (in.adoptBlock && in.Shared(*element)) {
                            const char* why=in.adoptBlock(ca);
                            if (st.adoptElement!=element->elementId) {
                                if (item("Copy to my project...##dmAd",st.edit && !why,true)) st.events.push_back(editElement(MapEvent::PreviewAdoptElement));
                                if (why) Tip(why);
                            } else {
                                const auto ask=l10n::Format(l10n::UiCrewAdoptPrompt,fLabel,{std::to_string(element->elementId/stake::kCrewIds-1)});
                                PanelNote(ask.text.c_str(),rowW,kInk,ask.font,true);
                                if (item("The owner agreed. Copy it##dmAy",st.edit && !why)) st.events.push_back(editElement(MapEvent::AdoptElement));
                                if (item("Cancel copy##dmAn",true,true)) st.adoptElement=0;
                            }
                        }
                        const char* block=BakePreviewBlock(st,in,*element);
                        if (commands::Hit("element bake", item(element->pad ? "Bake design pad to game pad" : "Bake roadway to game pad",
                                 !block))) {
                            const size_t fi = size_t(element - in.design->f.data());
                            st.events.push_back(WholeGameBake(in, fi));
                            closeElementsForBake=true;
                        }
                        if (block) Tip(block);
                        if (ImGui::BeginMenu(l10n::Display("Display colour", true).get(),st.edit && !lk)) {
                            static constexpr const char* names[]={"Teal","Orange","Indigo","Rose","Olive","Brown","Blue","Purple"};
                            for (int i=-1; i<8; ++i) {
                                ImGui::PushID(i);
                                const int shade=i<0 ? ca : i;
                                ImGui::ColorButton("##swatch",ImGui::ColorConvertU32ToFloat4(ProjectColour(shade)),
                                    ImGuiColorEditFlags_NoTooltip,ImVec2(ImGui::GetTextLineHeight(),ImGui::GetTextLineHeight()));
                                ImGui::SameLine();
                                if (commands::Target("element display colour", ImGui::MenuItem(l10n::Display(i<0 ? "Automatic" : names[i], true).get(),nullptr,element->displayColour==i))) {
                                    auto e=editElement(MapEvent::RecolourElement);
                                    e.x=i;
                                    st.events.push_back(std::move(e));
                                }
                                ImGui::PopID();
                            }
                            ImGui::EndMenu();
                        }
                        if (commands::Hit("element delete", item(st.confirmElementDelete ? "Confirm delete this element" : "Delete element...",
                                 st.edit && !lk,!st.confirmElementDelete))) {
                            if (st.confirmElementDelete) st.events.push_back(editElement(MapEvent::Clear));
                            else st.confirmElementDelete=true;
                        }
                        if (st.confirmElementDelete && commands::Hit("element keep", item("Keep element",true,true))) st.confirmElementDelete=false;
                    }
                    snprintf(lab, sizeof lab, "Zoom to %s##dmZ", SlotLabel(in, ca).c_str());
                    if (commands::Hit("element zoom", MenuValue(lab, l10n::UiMenuZoom, {SlotLabel(in, ca)}, item, !all.empty()))) menuZoom=all;
                    if (LocalWidget(off ? "Show on the map##dmM" : "Hide on the map##dmM",
                                    off ? l10n::LayerShowMap : l10n::LayerHideMap, [&](const char* id) { return commands::Hit("element map visibility", item(id)); })) {
                        st.mapHide.Toggle(ca);
                        if (!off) {                          // now hidden: nothing of it stays selected or active
                            st.multi.erase(std::remove_if(st.multi.begin(), st.multi.end(), [&](const StickRef& r) { return r.area == ca; }), st.multi.end());
                            if (st.multi.size() == 1) { stickEvent(MapEvent::Select, stakeOf(st.multi[0])); st.multi.clear(); }
                            else {
                                size_t fi = 0, pi = 0;
                                if (in.design && in.design->At(in.selected, &fi, &pi) && in.design->f[fi].area == ca) {
                                    if (st.multi.size() >= 2) stickEvent(MapEvent::Select, stakeOf(st.multi[0]));
                                    else st.events.push_back(MapEvent{MapEvent::Select});
                                }
                            }
                            if (st.addColour == ca) st.addColour = -1;
                        }
                    }
                    if (LocalWidget(wOff ? "Show in the world##dmW" : "Hide in the world##dmW",
                                    wOff ? l10n::LayerShowWorld : l10n::LayerHideWorld, [&](const char* id) { return commands::Hit("element world visibility", item(id)); })) { MapEvent e{MapEvent::World}; e.area = ca; st.events.push_back(e); }
                    if (!in.independent && in.fromSticks) {
                        if (item("Copy to S&D...##dmCS", CanCopyStakes(in) && ca < 8 && grp[ca].sticks > 0)) st.OpenStakeCopy(ca);
                        Tip("Open the import panel with only this colour chosen. Nothing is copied until you confirm.");
                    }
                    if (element && in.Shared(*element)) OwnerNote(in, *element, rowW);
                    else {
                    ImGui::BeginDisabled(!st.edit && !localColours);
                    snprintf(lab, sizeof lab, lk ? "Unlock %s##dmL" : "Lock %s (stops edits)##dmL", SlotLabel(in, ca).c_str());
                    if (commands::Hit("element lock", MenuValue(lab, lk ? l10n::UiMenuUnlock : l10n::UiMenuLock, {SlotLabel(in, ca)}, item, !in.independent || !all.empty()))) {
                        MapEvent e{MapEvent::LockColour}; e.area = ca;
                        if (in.independent && in.design) for (const auto& f : in.design->f)
                            if (f.area == ca) e.elementId = f.elementId;
                        st.events.push_back(e);
                    }
                    ImGui::EndDisabled();
                    }
                    ImGui::BeginDisabled(!st.edit);
                    if (!in.independent && !lk && grp[ca].roads > 0) {
                        const bool man = slots::NativeFlag(in.manualPaths, ca);
                        if (commands::Hit("element path mode", item(man ? "Reset to game auto-pathing##dmRP" : "Manual road pathing (branches / T-junctions)##dmRP"))) {
                            MapEvent e{MapEvent::PathMode}; e.area = ca; e.road = !man; st.events.push_back(e);
                        }
                    }
                    ImGui::EndDisabled();
                }
            }
            ImGui::EndPopup();
        } else if (st.colMenu >= 0 && !ImGui::IsPopupOpen("##colctx")) { st.colMenu = -1; st.colRename = false; st.adoptElement = 0; }
    };
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 disp = io.DisplaySize;
    // right of the survey slip and the key card (in.left: where they end, at 100 % UI), when the screen has room
    const float left = in.left * k, room = disp.x - left - 24 * k;
    const float minW = std::min(520 * k, disp.x), minH = std::min(440 * k, disp.y);
    if (st.full) {                                         // full screen: the whole display, not moved or sized by hand
        ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
        ImGui::SetNextWindowSize(disp, ImGuiCond_Always);
    } else if (st.winSet.Ok()) {                           // the saved place (or the one before full screen), once
        const map_window::Rect r = map_window::Fit(st.winSet, disp.x, disp.y, minW, minH);
        st.winSet = map_window::Rect{};
        ImGui::SetNextWindowPos(ImVec2(r.x, r.y), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(r.w, r.h), ImGuiCond_Always);
    } else if (room >= minW) {
        ImGui::SetNextWindowPos(ImVec2(left, disp.y * 0.53f), ImGuiCond_FirstUseEver, ImVec2(0, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::min(980 * k, room), std::min(860 * k, disp.y * 0.86f)), ImGuiCond_FirstUseEver);
    } else {
        ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.53f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::min(980 * k, disp.x * 0.8f), std::min(860 * k, disp.y * 0.86f)), ImGuiCond_FirstUseEver);
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(minW, minH), ImVec2(disp.x, disp.y));
    ImGui::SetNextWindowBgAlpha(0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16 * k, 12 * k));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kInk));
    int clicked = -1;
    bool openReport = false;
    const ImGuiWindowFlags fl = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                                ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoNav |
                                (st.reportOpen || in.ownersOpen ? ImGuiWindowFlags_NoBringToFrontOnFocus : 0) |
                                (st.full ? ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize : 0);
    if (ImGui::Begin("##survey_design_map", nullptr, fl)) {
        if (!st.full) KeepOnScreen();
        Sheet();
        {                                                  // where it is now (map_window.txt keeps the hand-placed one)
            const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
            if (!st.full) st.win = map_window::Rect{wp.x, wp.y, ws.x, ws.y};
        }
        if (Title("SURVEY MAP", "close the map") && open) *open = false;
        {                                                  // full screen: a square left of the close X (two when full)
            const ImVec2 back = ImGui::GetCursorScreenPos(), wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
            const float c = 22 * k, pad = ImGui::GetStyle().WindowPadding.x;
            const ImVec2 q(wp.x + ws.x - pad - 2 * c - 10 * k, wp.y + ImGui::GetStyle().WindowPadding.y + 8 * k);
            ImGui::SetCursorScreenPos(q);
            if (commands::Hit("map fullscreen", ImGui::InvisibleButton("##full", ImVec2(c, c)))) ToggleFull(st);
            const bool hv = ImGui::IsItemHovered();
            Tip(st.full ? l10n::MapRestore : l10n::MapFull);
            ImDrawList* wdl = ImGui::GetWindowDrawList();
            const float in2 = hv ? 2 * k : 3.5f * k, t = 2.6f * k;
            if (st.full) {                                 // two overlapping squares: restore
                wdl->AddRect(ImVec2(q.x + in2 + 4 * k, q.y + in2), ImVec2(q.x + c - in2, q.y + c - in2 - 4 * k), kInk, 0, 0, t);
                wdl->AddRectFilled(ImVec2(q.x + in2, q.y + in2 + 4 * k), ImVec2(q.x + c - in2 - 4 * k, q.y + c - in2), IM_COL32(246, 236, 196, 255));
                wdl->AddRect(ImVec2(q.x + in2, q.y + in2 + 4 * k), ImVec2(q.x + c - in2 - 4 * k, q.y + c - in2), kInk, 0, 0, t);
            } else wdl->AddRect(ImVec2(q.x + in2, q.y + in2), ImVec2(q.x + c - in2, q.y + c - in2), kInk, 0, 0, t);
            ImGui::SetCursorScreenPos(back);
        }

        // Keep the recording and release frames out of fixed map gestures as well as loader shortcuts.
        const bool recording = st.keyEditor.Capturing();
        if (recording) {
            if (!st.keysOpen || st.focus || in.typing || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) ||
                !ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows))
                st.keyEditor.input = keybind::Editor::Ready;
            else if (st.keyEditor.gamepad) RecordButton(st.keyEditor,in);
            else RecordBinding(st.keyEditor, in.bindingStroke);
        }
        const bool hotkeys = !recording && !io.WantTextInput && !in.typing && commands::Available();
        if (recording || in.typing || io.WantTextInput) commands::Begin();
        const bool cancelPressed = !recording && (CancelKeyPressed(io) || (hotkeys && commands::Take("map cancel")));
        if (hotkeys && commands::Take("map focus mode")) st.focus = !st.focus;
        if (hotkeys && commands::Take("map key reference")) { st.keysOpen = !st.keysOpen || st.controlsOpen; st.controlsOpen = st.focus = false; }

        const auto* focusSetting = hotkeys && commands::pending.starts_with("edit setting ") ?
            settings_spec::FindSpec(std::string(commands::pending.substr(13))) : nullptr;
        if (focusSetting) {
            commands::Begin();
            if (in.followingHost && settings_spec::HostDesignGroup(focusSetting->group)) focusSetting = nullptr;
            else { st.settingsOpen = true; st.focus = st.keysOpen = false; }
        }
        if (hotkeys && commands::pending.starts_with("cycle ")) {
            const std::string setting(commands::pending.substr(6));
            if (setting == "design vehicle") AskVehicle(st, {}, 1);
            const auto* spec = settings_spec::FindSpec(setting.c_str());
            const auto options = settings_spec::ChoicesFor(setting.c_str());
            if (setting != "design vehicle" && spec && options.count && !(in.followingHost && settings_spec::HostDesignGroup(spec->group))) {
                const auto current = settings_spec::CurrentValueString(spec->name,in.settings);
                int next = 0;
                for (int i=0; i<options.count; ++i)
                    if (current == options.items[i]) next = (i+1)%options.count;
                MapEvent change{MapEvent::Setting};
                change.name = setting;
                change.value = options.items[next];
                st.events.push_back(std::move(change));
            }
            commands::Begin();
        }
        // ---- toolbar
        bool fit = false, wantDelete = false;
        Pen& pen = st.pen;
        const float menuW = std::floor(std::min(600 * k, disp.x - 40 * k));
        if (!pen.kind && !recording && !io.WantTextInput && !io.KeyCtrl && !io.KeyAlt && !io.KeyShift && !io.KeySuper &&
            ImGui::IsWindowFocused() && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
            ImGui::IsKeyPressed(ImGuiKey_Tab, false)) st.focus = !st.focus;
        if (!recording && !io.WantTextInput && !in.typing && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) &&
            !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
            ((!io.KeyCtrl && !io.KeyAlt && !io.KeyShift && !io.KeySuper && ImGui::IsKeyPressed(ImGuiKey_F1, false)) ||
             (!io.KeyCtrl && !io.KeyAlt && io.KeyShift && !io.KeySuper && ImGui::IsKeyPressed(ImGuiKey_Slash, false)))) {
            st.keysOpen = !st.keysOpen;
            if (st.keysOpen) st.focus = false;
        }
        {
            // Right-align the file and display controls before the title's full screen and close buttons.
            const ImVec2 back = ImGui::GetCursorScreenPos();
            const float full = ImGui::GetContentRegionAvail().x;
            const float width = BarWidth(l10n::FileMenu) + BarWidth(l10n::MapSettings) + BarWidth(l10n::MapKeys) + BarWidth(l10n::MapFocus) - 41 * k;
            const float x = back.x + full - 66 * k - width;
            float used = 0;
            const bool inTitle = x >= back.x + 204 * k;
            if (inTitle) ImGui::SetCursorScreenPos(ImVec2(x, ImGui::GetWindowPos().y + ImGui::GetStyle().WindowPadding.y + 6 * k));
            if (BeginToolMenu("File  v###mfile", "##m_file", st.helpOpen || st.importOpen, full, &used, menuW, true, BarCaption(l10n::FileMenu))) {
                using namespace l10n;
                { const ImVec2 mp = ImGui::GetWindowPos(), ms = ImGui::GetWindowSize(); st.fileMenuRect = ImVec4(mp.x, mp.y, mp.x + ms.x, mp.y + ms.y); }
                const float full = menuW; float used = 0;
                auto fileTip = [&](auto build) {
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
                        const auto tip = Compose(fLabel, build);
                        TipNow(tip.text.c_str(), false, tip.font);
                    }
                };
                if (commands::Hit("file export", LocalTool("Export", FileExport, false, full, &used))) { st.events.push_back(MapEvent{MapEvent::Export}); ImGui::CloseCurrentPopup(); }
                if (in.independent) Tip(FileExportProject);
                else if (in.isMultiplayer) Tip(FileExportMulti);
                else fileTip([&](Sentence& t) { return t(FileExportStakes, {FileShortcutText(t, in, "export design")}); });
                ImGui::BeginDisabled(guestStakes);
                if (commands::Hit("file import", LocalTool("Import##imp", FileImport, st.importOpen, full, &used))) {
                    st.focus = false; st.importOpen = !st.importOpen;
                    if (st.importOpen) { MapEvent e{MapEvent::ImportScan}; e.area = st.ImportSource(); st.events.push_back(e); }
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndDisabled();
                if (guestStakes) Tip(FileGuest);
                else if (guestFiles) Tip("Guest import can plant only in empty colours allowed by the host.");
                else if (in.independent) Tip(FileAppend);
                else fileTip([&](Sentence& t) { return t(FilePlant, {undoKey.empty() ? t(FileUndoKey) : undoKey}); });
                if (LocalTool("Saved roads##sroads", UiSavedRoadsMenu, st.savedRoads.open, full, &used)) {
                    st.focus = false; st.savedRoads.open = !st.savedRoads.open;
                    if (!st.savedRoads.open) st.savedRoads.CancelPreview();
                    ImGui::CloseCurrentPopup();
                }
                Tip("Save a finished road for this site, find it live, or restore a single cleared road without replacing other work.");
                if (commands::Hit("file folder", LocalTool("Files", FileFolder, false, full, &used))) { st.events.push_back(MapEvent{MapEvent::Folder}); ImGui::CloseCurrentPopup(); }
                Tip(FileFolderTip);
                if (commands::Hit("file help", LocalTool("How to share##help", FileHelp, st.helpOpen, full, &used))) { st.focus = false; st.helpOpen = !st.helpOpen; ImGui::CloseCurrentPopup(); }
                Tip(in.isMultiplayer ? FileHelpMulti : FileHelpSolo);
                SnapshotTools(st,in,menuW);
                EndToolMenu();
            }
            if (commands::Hit("map settings", LocalBar("Settings", l10n::MapSettings, st.settingsOpen, full, &used))) { st.focus = false; st.settingsOpen = !st.settingsOpen; }
            Tip(l10n::MapSettingsTip);
            if (LocalBar("Keys F1##mkeys", l10n::MapKeys, st.keysOpen, full, &used)) { st.focus = false; st.keysOpen = !st.keysOpen; }
            Tip(l10n::MapKeysTip);
            if (LocalBar("Focus", l10n::MapFocus, st.focus, full, &used)) st.focus = !st.focus;
            Tip(l10n::MapFocusTip);
            if (inTitle) ImGui::SetCursorScreenPos(back);
        }
        if (!st.focus) {
            const float full = ImGui::GetContentRegionAvail().x;
            float used = 0;
            ImGui::BeginDisabled(st.previous.empty());
            if (commands::Hit("map previous view", BarTool("<##previous", false, full, &used))) st.StepView(false);
            ImGui::EndDisabled();
            Tip(l10n::MapPreviousTip);
            ImGui::BeginDisabled(st.next.empty());
            if (commands::Hit("map next view", BarTool(">##next", false, full, &used))) st.StepView(true);
            ImGui::EndDisabled();
            Tip(l10n::MapNextTip);
            if (commands::Hit("map follow me", LocalBar("Me", l10n::MapMe, st.follow, full, &used)) && !st.follow) { st.RememberView(); st.follow = true; }
            Tip(l10n::MapMeTip);
            if (commands::Hit("map fit", LocalBar("Fit", l10n::MapFit, false, full, &used))) fit = true;
            Tip(in.independent ? l10n::MapFitPoints : l10n::MapFitStakes);
            ImGui::BeginDisabled(pen.kind || st.pendingPen.has_value() || st.continueRoad.has_value());
            if (BeginToolMenu("Measure  v###measure", "##m_measure", st.ruler.Active(), full, &used, menuW, false, BarCaption(l10n::MapMeasure))) {
                float row = 0;
                auto mode = [&](l10n::Message label, Ruler::Mode choice) {
                    if (!commands::Hit(choice==Ruler::Points ? "measure points" : choice==Ruler::Road ? "measure road" : "measure stop", LocalTool(label.text[0], label, st.ruler.mode == choice, menuW, &row))) return;
                    st.placeStick = st.moveAll = false;
                    st.connectFrom = {};
                    st.ruler = Ruler{choice};
                    ImGui::CloseCurrentPopup();
                };
                mode(l10n::MapTwoPoints, Ruler::Points);
                mode(l10n::MapEntireRoad, Ruler::Road);
                if (st.ruler.Active()) mode(l10n::MapStop, Ruler::Off);
                const auto hint = l10n::Resolve(l10n::MapMeasureHint, fLabel);
                PanelNote(hint.text, menuW, kMuted, hint.font);
                EndToolMenu();
            }
            ImGui::EndDisabled();
            ToolSep(&used);
            {
                ImGui::BeginDisabled(!st.edit || !in.undoLabel);
                if (commands::Hit("map undo", LocalBar("Undo##undo", l10n::HistoryUndo, false, full, &used))) st.events.push_back(MapEvent{MapEvent::Undo});
                ImGui::EndDisabled();
                HistoryTip(false, in.undoLabel, extraUndo ? undoKey.c_str() : "");
                ImGui::BeginDisabled(!st.edit || !in.redoLabel);
                if (commands::Hit("map redo", LocalBar("Redo##redo", l10n::HistoryRedo, false, full, &used))) st.events.push_back(MapEvent{MapEvent::Redo});
                ImGui::EndDisabled();
                HistoryTip(true, in.redoLabel, extraRedo ? redoKey.c_str() : "");
            }
            ToolSep(&used);
            ImGui::BeginDisabled(!pen.draft.empty());
            const bool editing = st.edit || pen.kind;
            // "map edit" goes both ways. While editing it is this button, otherwise the Edit button below.
            bool toView = commands::Hit("map view", LocalTool("View", l10n::MapView, !editing, full, &used));
            if (editing) toView = commands::Hit("map edit", toView);
            if (toView && editing) {
                pen.returnToEdit = false; PenEnd(pen); st.edit = st.moveAll = st.placeStick = false; st.connectFrom = {};
                st.drag = StickDrag(); st.all = AllDrag(); st.box = BoxDrag();
                st.clearArm = -1; st.clearAllArm = false; st.delArm = 0;
                st.continueRoad.reset(); st.profileDragging = false; st.copyConfirmUntil = 0; st.CancelPlantPreview();
            }
            ImGui::EndDisabled();
            Tip(guestStakes ? l10n::MapGuestView : l10n::MapViewTip);
            ImGui::BeginDisabled(guestStakes || !pen.draft.empty());
            if (commands::Hit("map edit", LocalTool("Edit", l10n::MapEdit, st.edit || pen.kind, full, &used)) && !st.edit) { pen.returnToEdit = false; PenEnd(pen); st.edit = true; }
            ImGui::EndDisabled();
            if (!in.independent && in.Access().RequestStakes())
                Tip("Game stake requests go to the host. Allow room for a replacement when moving. Road settings stay local.", true);
            else if (in.followingHost && ToolAccess::kGuestStakeRequests)
                Tip("Turn off Auto sync and close the shared design to edit Game stakes.", true);
            else Tip(guestStakes ? l10n::MapGuestEdit : in.independent ? l10n::MapEditPoints : l10n::MapEditStakes);
            ToolSep(&used);
            if (in.canSwitchSource) {
                ImGui::BeginDisabled(!pen.draft.empty() || st.pendingPen.has_value());
                if (commands::Hit("map game stakes", LocalBar(in.fromSticks ? "Game stakes##source" : "Design file##source",
                             in.fromSticks ? l10n::SourceStakes : l10n::SourceFile, !in.independent, full, &used)) && in.independent)
                    st.events.push_back(MapEvent{MapEvent::SwitchSource});
                Tip(l10n::SourceBackTip,true);
                if (commands::Hit("map design points", LocalBar("S&D points##source", l10n::SourcePoints, in.independent, full, &used)) && !in.independent)
                    st.events.push_back(MapEvent{MapEvent::SwitchSource});
                Tip(l10n::SourceProjectTip,true);
                ImGui::EndDisabled();
            }
            if (in.isMultiplayer) {
                const auto caption = in.sharing.edits ? l10n::CrewEditing :
                    in.sharing.active ? l10n::CrewSharing : l10n::CrewShare;
                const float w = std::min(std::max(menuW,414*k),disp.x-48*k);
                const auto id = std::string(caption.text[0])+"###point_sharing";
                if (BeginToolMenu(id.c_str(),"##point_sharing",in.sharing.active,full,&used,w,false,BarCaption(caption),true)) {
                    MultiplayerMenu(st,in,w);
                    EndToolMenu();
                }
            }
            if (in.canSwitchSource || in.isMultiplayer) ToolSep(&used);
            if (st.edit && in.fromSticks && !in.independent && in.Access().RequestStakes()) {
                PanelNote("Experimental guest edits. An interrupted move can leave a duplicate stake. Check with the host, then reload before editing again.", full, kRed);
                used = 0;
            }
            if (in.independent && in.projectWarning) {
                const auto warning = ProjectWarning(in.projectWarning);
                ImGui::PushFont(warning.font, 0);
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kRed), "%s", warning.text.c_str());
                ImGui::PopFont();
                if (std::string_view(in.projectWarning) == l10n::SourceUnlinked.text[0]) Tip(l10n::FileDraftTip);
                used = 0;
            }
            if (in.independent && in.design && BeginToolMenu("Elements  v###elements", "##elements_list", false, full, &used, menuW)) {
                const float width = std::max(menuW, 320 * k);
                if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
                ImGui::SetNextItemWidth(width);
                ImGui::InputTextWithHint("##findElement", l10n::Display("Search by ID, name, road or pad").get(), st.elementSearch, sizeof st.elementSearch);
                if (ImGui::BeginChild("##elementRows", ImVec2(width, 245 * k))) {
                    size_t base = 0;
                    int row = 0, matches = 0;
                    for (size_t fi = 0; fi < in.design->f.size(); ++fi) {
                        const auto& f = in.design->f[fi];
                        if (f.pts.empty()) continue;
                        const bool baked = BakedPad(in,fi);
                        const size_t first = base;
                        base += f.pts.size();
                        const int page = row++ / pageSize;
                        const std::string title = *nameFor(f.area)
                            ? f.name + (baked ? "   Baked pad" : f.pad ? "   Pad" : "   Road") : f.name;
                        const auto displayTitle = l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& tr) {
                            if (!*nameFor(f.area)) return f.name;
                            return f.name + "   " + tr(baked ? l10n::LegendBaked : f.pad ? l10n::LegendPad : l10n::LegendRoad);
                        });
                        const char* query = st.elementSearch;
                        if (*query && displayTitle.text.find(query) == std::string::npos && std::search(title.begin(), title.end(), query, query + std::strlen(query),
                            [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }) == title.end()) continue;
                        ++matches;
                        ImGui::PushID(f.area);
                        const ImVec2 at = ImGui::GetCursorScreenPos();
                        const float h = ImGui::GetTextLineHeight();
                        const bool pick = commands::Target("element pick", ImGui::Selectable("##element",
                            first <= in.selected && in.selected < base, ImGuiSelectableFlags_NoAutoClosePopups, ImVec2(0, h)));
                        auto* list = ImGui::GetWindowDrawList();
                        char tag;
                        list->AddCircleFilled(ImVec2(at.x + 6*k, at.y + h/2), 5*k, FeatureCol(f,&tag));
                        list->AddText(displayTitle.font, ImGui::GetFontSize(), ImVec2(at.x + 18*k, at.y), mapOff(f.area) ? kMuted : kInk, displayTitle.text.c_str());
                        if (ImGui::IsItemHovered()) {
                            Tip("Right-click for element actions.");
                            if (ImGui::IsMouseReleased(1)) {
                                st.colMenu=f.area; st.menuElement=f.elementId; const auto row=ImGui::GetItemRectMin();
                                float x=ImGui::GetItemRectMax().x+10*k;
                                if (x+280*k>disp.x) x=std::max(0.f,row.x-285*k);
                                st.colMenuAt={x,std::max(0.f,std::min(row.y,disp.y-330*k))};
                                st.openElementMenu=true;
                            }
                        }
                        ImGui::PopID();
                        if (!pick) continue;
                        st.mapHide.Set(f.area, false);
                        st.legendPage = page;
                        st.legendFolded = false;
                        st.addColour = baked ? kAddNone : f.area;
                        if (baked) st.placeStick = false;
                        st.multi.clear();
                        st.RememberView();
                        st.cx = f.pts.front().x; st.cz = f.pts.front().z; st.follow = false;
                        stickEvent(MapEvent::Select, first);
                    }
                    if (!matches) CaptionDim(visibleRows.empty() ? "Draw a road or pad to get started." : "No matching elements.");
                }
                ImGui::EndChild();
                listOpen = true;
                colourMenu();
                // The row popup has closed. Dismiss its parent too, so
                // neither a preview nor a failed fit is hidden underneath.
                if (closeElementsForBake) ImGui::CloseCurrentPopup();
                EndToolMenu();
            }
            const float padsWidth = std::min(menuW,410*k);
            if (BeginToolMenu("Bake  v###pads","##pads",bool(st.gameBake),full,&used,padsWidth)) {
                BakeToolsMenu(st,in,chosen,padsWidth);
                EndToolMenu();
            }
            if (commands::Hit("map profile", LocalBar("Profile##profile", l10n::ProfileButton, st.profileOpen, full, &used))) { st.profileOpen = !st.profileOpen; st.profileDragging = false; }
            if (!st.profileOpen) Tip(in.independent ? l10n::ProfilePointsTip : l10n::ProfileStakesTip);
            if (commands::Hit("layer bank diagram", LocalBar("Bank diagram##se", l10n::LayerBank, st.bankPanel, full, &used))) st.bankPanel = !st.bankPanel;
            Tip(l10n::LayerBankTip);
            ToolSep(&used);
            if (commands::Hit("map check design", LocalBar("Check design##chk", l10n::CheckButton, st.checkOpen, full, &used))) st.checkOpen = !st.checkOpen;
            if (!st.checkOpen) Tip(in.independent ? l10n::CheckPointsTip : l10n::CheckStakesTip);
            if (commands::Hit("map survey", LocalBar("Survey##survey", l10n::QtySurvey, st.surveyOpen, full, &used))) st.surveyOpen = !st.surveyOpen;
            if (!st.surveyOpen) Tip(l10n::QtySurveyTip);
            if (BeginToolMenu("Quantities  v###mqty", "##m_qty", st.unfinished, full, &used, menuW, false, BarCaption(l10n::QtyMenu))) {
                using namespace l10n;
                const float full = menuW; float used = 0;
                auto text = [&](Message message, std::initializer_list<std::string_view> args = {}) {
                    LocalWrappedText(Format(message, ImGui::GetFont(), args));
                };
                if (commands::Hit("quantities unfinished", LocalTool("UNFINISHED", QtyUnfinished, st.unfinished, full, &used))) st.unfinished = !st.unfinished;
                Tip(QtyUnfinishedTip);
                const auto tol = PreviewNumber(readout::Small(st.tolerance * 100), "%.3g");
                if (in.followingHost) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                    text(QtyHostTolerance, {tol, readout::SmallUnit()});
                    ImGui::PopStyleColor();
                    used = 0;
                } else {
                    const auto value = tol + " " + readout::SmallUnit();
                    if (commands::Hit("quantities tolerance", LocalValueTool(QtyTolerance, value.c_str(), "##tol", false, full, &used, readout::standard ? "Tolerance: 19.7 in" : "Tolerance: 50 cm"))) { st.tolerance = NextTolerance(st.tolerance); st.refreshVolumes = true; commands::Keep(); }
                    else if (commands::Hit("quantities previous tolerance", ToolBack())) { st.tolerance = PrevTolerance(st.tolerance); st.refreshVolumes = true; commands::Keep(); }
                    Tip(readout::standard ? QtyInchesTip : QtyMetricTip);
                }
                if (commands::Hit("quantities refresh", LocalTool("Refresh quantities", QtyRefresh, false, full, &used))) st.refreshVolumes = st.refreshExplicit = true;
                if (!in.syncQuantities.empty()) {
                    const auto status = QuantityStatusLine(in.syncQuantities);
                    PanelNote(status.text.c_str(), full, kMuted, status.font);
                }
                if (commands::Hit("quantities report", LocalTool("Earthwork report", QtyReport, false, full, &used))) { openReport = true; ImGui::CloseCurrentPopup(); }
                Tip(QtyReportTip);
                if (const auto widths = RoadWidthNote(in); !widths.text.empty()) LocalWrappedText(widths);
                // #31: Stake quantities per colour and total
                {
                    ImGui::Dummy(ImVec2(1, 2 * k));
                    const auto heading = Resolve(in.independent ? QtyPointCounts : QtyStakeCounts, fBold);
                    { Font f(heading.font, kCaps); ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kMuted), "%s", heading.text); }
                    if (totalSticks == 0) {
                        const auto empty = Resolve(in.independent ? QtyNoPoints : QtyNoStakes, fLabel);
                        PanelNote(empty.text, full, kMuted, empty.font);
                    } else {
                        Font f(fMonoBold, kSmall);
                        const float sw = 10 * k;
                        for (int i : destinations) {
                            if (!grp[i].sticks) continue;
                            const ImVec2 p = ImGui::GetCursorScreenPos();
                            const ImU32 c = SlotColour(in, i);
                            const float cy = p.y + ImGui::GetTextLineHeight() * 0.5f;
                            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, cy - 4.5f * k), ImVec2(p.x + sw, cy + 4.5f * k), c);
                            ImGui::GetWindowDrawList()->AddRect(ImVec2(p.x, cy - 4.5f * k), ImVec2(p.x + sw, cy + 4.5f * k), kInk);
                            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sw + 6 * k);
                            const std::string title = design_names::Title(SlotLabel(in, i).c_str(), nameFor(i));
                            const auto kind = grp[i].pads ? (grp[i].roads ? DestMixed : DestPad) : DestRoad;
                            LocalWrappedText(Compose(fMonoBold, [&](Sentence& t) {
                                return t(QtyGroupCount, {title, t(kind), std::to_string(grp[i].sticks)});
                            }));
                        }
                        text(in.independent ? (totalSticks == 1 ? QtyTotalPoint : QtyTotalPoints)
                                            : (totalSticks == 1 ? QtyTotalStake : QtyTotalStakes), {std::to_string(totalSticks)});
                    }
                }
                if (in.volumesRunning) text(QtyRecomputing);
                if (in.volumesStale) text(QtyStale);
                if (in.volumesReady && in.currentVolumes && in.originalVolumes) {
                    const auto& c = in.currentVolumes->total; const auto& o = in.originalVolumes->total;
                    const auto& unit = in.survey.volUnit;
                    auto amount = [&](double n, const char* fmt = "%.0f") { return PreviewNumber(n * in.survey.volScale, fmt); };
                    auto pct = [](double n) { return PreviewNumber(n, "%.1f"); };
                    text(QtyOriginal, {amount(o.cut), amount(o.fill), unit});
                    text(QtyBalance, {amount(c.cut), amount(c.fill), amount(c.Net(), "%+.0f"), unit});
                    text(QtyCoverage, {pct(o.cells ? 100.0 - o.MissingPercent() : 0.0)});
                    if (!in.volumesStale) {
                        using namespace std::chrono;
                        const auto age = duration_cast<seconds>(steady_clock::now() - in.currentVolumes->completed);
                        text(QtyAge, {std::to_string(age.count())});
                        const auto check = st.groundCheck.Read(in, st.tolerance, ImGui::GetFrameCount(), ImGui::GetTime());
                        if (check.checked) {
                            text(QtyCheck, {std::to_string(check.changed), std::to_string(check.checked)});
                            const size_t missing = in.currentVolumes->probes.size() - check.checked;
                            if (missing) text(QtyCheckMissing, {std::to_string(missing)});
                        } else text(QtyNoCheck);
                    }
                    if (MissingCoverage(o)) text(QtyOriginalMissing, {pct(o.MissingPercent())});
                    text(QtyProgress, {pct(c.Completion()), pct(c.MissingPercent())});
                    VolumeCoverageNotes(in.survey.originalCoverage, in.survey.currentCoverage, in.survey.slopeReach, true, LocalWrappedText);
                    size_t fi, pi;
                    if (!in.volumesStale && in.design && in.design->At(in.selected, &fi, &pi) && fi < in.currentVolumes->f.size() && fi < in.originalVolumes->f.size()) {
                        const auto& fc = in.currentVolumes->f[fi]; const auto& fo = in.originalVolumes->f[fi];
                        text(QtyFeatureOriginal, {fc.name, amount(fo.cut), amount(fo.fill), unit});
                        text(QtyFeatureRemaining, {amount(fc.cut), amount(fc.fill), unit, pct(fc.Completion())});
                        if (MissingCoverage(fc)) text(QtyFeatureMissing, {pct(fc.MissingPercent())});
                    }
                }
                EndToolMenu();
            }
            // Keep existing map shortcuts working with the only tint button in Layers.
            if (hotkeys && commands::Take("map cut fill")) st.tint = !st.tint;
            ToolSep(&used);
            if (BeginToolMenu("Layers  v###mlay", "##m_layers", false, full, &used, menuW, false, BarCaption(l10n::QtyLayers))) {
                const float full = menuW; float used = 0;
                using namespace l10n;
                auto group = [&](Message msg) {
                    const auto caption = Resolve(msg, fBold);
                    ToolGroup(caption.text, full, &used, true, 0, caption.font);
                };
                group(LayerGround);
                if (commands::Hit("layer contours", LocalTool("Contours", LayerContours, st.contours, full, &used))) st.contours = !st.contours; Tip(LayerContoursTip);
                ImGui::BeginDisabled(!in.photo);
                if (commands::Hit("layer satellite", LocalTool("Satellite", LayerSatellite, st.satellite && in.photo, full, &used))) st.satellite = !st.satellite;
                ImGui::EndDisabled();
                Tip(LayerSatelliteTip);
                static constexpr double intervals[] = {0, 0.5, 1, 2, 5};
                st.step = std::clamp(st.step, 0, 4);
                // Keep the requested and drawn intervals in display units, including the original button ID.
                const auto step = PreviewNumber(readout::Length(intervals[st.step]), "%.3g");
                const auto shown = st.egStep > st.egWant + 1e-9 && st.egWant > 0
                    ? step + " > " + PreviewNumber(readout::Length(st.egStep), "%.3g") : step;
                const bool advance = st.step ? commands::Hit("layer interval", LocalValueTool(LayerStep, shown.c_str(), "##step", false, full, &used, "Step 0.5 > 0.5"))
                                             : commands::Hit("layer interval", LocalTool("Step auto##step", LayerAuto, false, full, &used, "Step 0.5 > 0.5"));
                if (advance) st.step = (st.step + 1) % 5;
                else if (commands::Hit("layer previous interval", ToolBack())) st.step = (st.step + 4) % 5;
                Tip(LayerStepTip);
                static constexpr Message detailLabels[] = {LayerLow, LayerNormal, LayerHigh};
                const auto detail = detailLabels[int(st.detail)];
                if (commands::Hit("layer detail", LocalTool(detail.text[0], detail, false, full, &used, "Detail: Normal"))) { st.detail = map_perf::Detail((int(st.detail) + 1) % 3); st.egDirty = st.fgDirty = st.cfDirty = true; }
                else if (commands::Hit("layer previous detail", ToolBack())) { st.detail = map_perf::Detail((int(st.detail) + 2) % 3); st.egDirty = st.fgDirty = st.cfDirty = true; }
                Tip(LayerDetailTip);
                group(LayerDesign);
                if (commands::Hit("layer proposed", LocalTool("Proposed", LayerProposed, st.proposed, full, &used))) st.proposed = !st.proposed; Tip(in.independent ? LayerPointsTip : LayerStakesTip);
                if (commands::Hit("layer lines", LocalTool("Lines##ln", LayerLines, st.lines, full, &used))) st.lines = !st.lines; Tip(LayerLinesTip);
                if (commands::Hit("layer curves", LocalTool("Curves", LayerCurves, st.curves, full, &used))) st.curves = !st.curves; Tip(LayerCurvesTip);
                if (commands::Hit("layer grades", LocalTool("Grades##gr", LayerGrades, st.grades, full, &used))) st.grades = !st.grades;
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
                    const auto tip = Format(LayerGradesTip, fLabel, {PreviewNumber(in.grades.okPct, "%g"), PreviewNumber(in.grades.maxPct, "%g")});
                    TipNow(tip.text.c_str(), false, tip.font);
                }
                group(QtyGroup);
                if (commands::Hit("layer cut fill", LocalTool("Cut / fill", l10n::QtyLayer, st.tint, full, &used))) st.tint = !st.tint; Tip(l10n::QtyLayerTip);
                if (in.original) {                                 // always there with a capture, so nothing after it moves
                    ImGui::BeginDisabled(!st.tint && !st.cfContours);
                    if (commands::Hit("layer reference surface", LocalTool(st.tintOrig ? "vs original##tv" : "vs now##tv", st.tintOrig ? l10n::QtyVsOriginal : l10n::QtyVsNow, false, full, &used, "vs original"))) st.tintOrig = !st.tintOrig;
                    Tip(l10n::QtyCompareTip);
                    ImGui::EndDisabled();
                }
                {
                    static const char* const shades[3] = {"Shade: classic##shade", "Shade: smooth##shade", "Shade: bands##shade"};
                    static constexpr l10n::Message captions[] = {l10n::QtyClassic, l10n::QtySmooth, l10n::QtyBands};
                    st.shade = std::clamp(st.shade, 0, 2);
                    ImGui::BeginDisabled(!st.tint);
                    if (commands::Hit("layer shade", LocalTool(shades[st.shade], captions[st.shade], false, full, &used, "Shade: classic"))) st.shade = (st.shade + 1) % 3;
                    else if (commands::Hit("layer previous shade", ToolBack())) st.shade = (st.shade + 2) % 3;
                    ImGui::EndDisabled();
                    Tip(l10n::QtyShadeTip);
                    char bandLabel[40];
                    st.bandStep = std::clamp(st.bandStep, 0, 2);
                    ImGui::BeginDisabled(!((st.tint && st.shade == ShadeBands) || st.cfContours));
                    snprintf(bandLabel, sizeof bandLabel, "%.3g", readout::Length(kBandSteps[st.bandStep]));
                    if (commands::Hit("layer band", LocalValueTool(l10n::QtyBand, bandLabel, "##band", false, full, &used, readout::standard ? "Band 0.825" : "Band 0.25"))) st.bandStep = (st.bandStep + 1) % 3;
                    else if (commands::Hit("layer previous band", ToolBack())) st.bandStep = (st.bandStep + 2) % 3;
                    ImGui::EndDisabled();
                    Tip(l10n::QtyBandTip);
                    if (commands::Hit("layer cut fill lines", LocalTool("C/F lines##cf", l10n::QtyLines, st.cfContours, full, &used))) { st.cfContours = !st.cfContours; st.cfDirty = true; }
                    Tip(l10n::QtyLinesTip);
                }
                group(LayerVehicleGroup);
                auto listVehicles = [&](bool open) {
                    st.vehiclesOpen = open;
                    if (!open) return;
                    ImGui::CloseCurrentPopup();
                    st.focus = false;
                    if (!VehiclesOf(in).scanned) AskScan(st);
                };
                if (commands::Hit("layer vehicle", LocalTool("Vehicle##veh", LayerVehicle, st.vehicle && !st.sweep, full, &used))) {
                    st.vehicle = !st.vehicle || st.sweep;
                    st.sweep = st.vPinned = false;
                    st.vFree = 0;
                    st.vAngle = std::numeric_limits<double>::quiet_NaN();
                }
                {
                    static constexpr Message names[] = {LayerHaul, LayerDump, LayerLoader, LayerExcavator, LayerPickup, LayerDozer};
                    static_assert(std::size(names) == turn::kPresets);
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
                        const auto tip = Compose(fLabel, [&](Sentence& t) { return t(LayerVehicleTip, {VehicleCaption(t, VehicleOf(in))}); });
                        TipNow(tip.text.c_str(), false, tip.font);
                    }
                    const auto* mod = ScannedVehicle(in);
                    const std::string shown = mod ? rig::ShortName(mod->name, 24) : std::string();
                    const Message name = mod ? Message{{shown.c_str()}} : names[std::max(0, turn::Find(VehicleOf(in).name))];
                    if (LocalValueTool(name, " >", "##vp", false, full, &used, "dump truck >")) listVehicles(true);
                    if (commands::Hit("layer vehicle type", false)) AskVehicle(st, {}, 1);
                    else if (commands::Hit("layer previous vehicle", ToolBack())) AskVehicle(st, {}, -1);
                    Tip(LayerVehicleCycle);
                }
                if (commands::Hit("layer swept path", LocalTool("Swept path##sweep", RigPath, st.vehicle && st.sweep, full, &used))) {
                    if (st.vehicle && st.sweep) st.vehicle = st.sweep = st.vPinned = false;
                    else StartSweep(st);
                }
                Tip("Drive the vehicle chosen under Vehicles along a road within 6 m of the cursor. Blue: the front axle and all the ground "
                    "the bodies pass over. Orange: the rear tyres. Red: past the road edge, or a path the vehicle cannot follow. A drawing only.");
                if (commands::Hit("layer vehicles", LocalTool("Vehicles...##vehlist", RigVehicles, st.vehiclesOpen, full, &used))) listVehicles(!st.vehiclesOpen);
                Tip("Pick the vehicle for the footprint, bend checks and swept path, add a trailer, or rescan your mods.");
                if (st.vehicle && st.sweep) {
                    if (commands::Hit("layer flip route", LocalTool("Flip route##sweepflip", RigFlip, st.flipRoute, full, &used))) {
                        st.flipRoute = !st.flipRoute;
                        st.vAngle = std::numeric_limits<double>::quiet_NaN();
                    }
                    Tip("Drive forward from the other end of the same road. Returns to road following.");
                }
                if (st.vehicle && std::isfinite(st.vAngle)) {
                    if (commands::Hit("layer follow road", LocalTool("Follow road##vfollow", LayerFollow, false, full, &used)))
                        st.vAngle = std::numeric_limits<double>::quiet_NaN();
                    Tip(LayerFollowTip);
                }
                group(LayerOpacity);
                {                                              // 100 / 75 / 50 / 25 %: click for the next, right-click for the one before
                    struct { Message name; const char* id; float* v; Message tip; } rows[] = {
                        {LayerTerrainAlpha, "###opg", &st.terrainOpacity, LayerTerrainTip},
                        {LayerDesignAlpha, "###opd", &st.designOpacity, LayerDesignTip},
                        {LayerLabelAlpha, "###opl", &st.annotationOpacity, LayerLabelTip}};
                    for (auto& r : rows) {
                        const auto value = std::to_string(std::lround(map_perf::Opacity(*r.v) * 100)) + "%";
                        if (commands::Hit(r.v==&st.terrainOpacity ? "layer terrain opacity" : r.v==&st.designOpacity ? "layer design opacity" : "layer label opacity", LocalValueTool(r.name, value.c_str(), r.id, false, full, &used, "Design 100%"))) *r.v = map_perf::NextOpacity(*r.v);
                        else if (commands::Target("layer previous opacity", ToolBack())) *r.v = map_perf::PrevOpacity(*r.v);
                        Tip(r.tip);
                    }
                }
                EndToolMenu();
            }
            if (!st.edit) { st.clearAllArm = false; st.placeStick = false; st.connectFrom = {}; st.all = AllDrag(); }   // EDIT off disarms CLEAR ALL, drops tools
            if (st.edit) {
                used = 0;
                // Place stick tool (Option A): left-click on open ground places a stick of the chosen colour; right-click or Ctrl+D exits.
                if (st.addColour < kAddNone || (st.addColour >= 0 && !grp.contains(st.addColour))) st.addColour = kAddSel;
                const int selArea0 = hasSel ? in.design->f[selFeature].area : -1;
                if (commands::Hit("map place point", BarTool(in.independent ? "Place point##placestk" : "Place stick##placestk", st.placeStick, full, &used))) {
                    st.placeStick = !st.placeStick;
                    if (st.placeStick) {
                        st.moveAll = false; st.all = AllDrag(); st.connectFrom = {};
                        if (st.addColour == kAddNone) st.addColour = kAddSel;
                    }
                }
                Tip(in.independent ? "Place between points to split a road leg. Place beyond an end to extend an open road. Shift+click another group's point to copy its position and height." : "Left-click on open ground to place a stick of the chosen colour. Right-click or Ctrl+D exits Place stick back to Edit. Dirt Town needs game stakes at least 0.5 m (1.64 ft) apart, even in different colours.");
                char lab[64];
                if (st.addColour == kAddNone) snprintf(lab, sizeof lab, "Add to: none  v##add");
                else if (st.addColour < 0) snprintf(lab, sizeof lab, "Add to: as selected  v##add");
                else snprintf(lab, sizeof lab, "Add to: %s  v##add", SlotLabel(in, st.addColour).c_str());
                const bool openList = commands::Hit("map add target", Tool(lab, st.addColour >= 0 && st.placeStick, full, &used, "Add to: as selected  v"));
                if (commands::Hit("map stop placing", ToolBack())) { st.placeStick = false; }
                const ImVec2 r0 = ImGui::GetItemRectMin(), r1 = ImGui::GetItemRectMax();
                Tip(in.independent ? "Choose an existing element to add one point per click. New road and New pad open the Draw tools." : "The colour Place stick adds to. Pick an empty colour to start a new pad or road.");
                if (st.addColour >= 0) {
                    const ImU32 c = SlotColour(in, st.addColour);
                    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(r0.x + 3 * k, r1.y - 5 * k), ImVec2(r1.x - 3 * k, r1.y - 2 * k), c);
                }
                if (openList) ImGui::OpenPopup("##addlist");
                ImGui::SetNextWindowPos(ImVec2(r0.x, r1.y + 2 * k));
                ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(kPaper));
                ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(kInk));
                ImGui::PushStyleColor(ImGuiCol_Header, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.16f)));
                ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.10f)));
                ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.22f)));
                ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, Px(2));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8 * k, 8 * k));
                if (ImGui::BeginPopup("##addlist")) {
                  {                                            // scope: the font must pop before EndPopup
                    Font f(fLabel, kLabel);
                    const float rowW = 300 * k, sw = 18 * k;
                    std::vector<int> choices{kAddNone,kAddSel};
                    choices.insert(choices.end(), destinations.begin(), destinations.end());
                    for (int i : choices) {
                        if (in.independent && i >= 0 && !grp[i].sticks) {
                            // New elements use Draw. Never reuse a previous continuation destination.
                            for (int kind : {1, 2}) {
                                const auto label = l10n::Resolve(kind == 1 ? l10n::DrawRoadNew : l10n::PadNew, fLabel);
                                Font face(label.font, kLabel);
                                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sw + 6 * k);
                                if (commands::Target("map add element", ImGui::Selectable(label.text, false, in.Locked(i) ? ImGuiSelectableFlags_Disabled : 0, ImVec2(rowW, 0)))) {
                                    PenStart(st, kind);
                                    st.pen.colour = -1;
                                }
                                if (kind == 1) Tip(l10n::RoadNewProjectTip);
                                else DrawTip(l10n::PadNewTip, undo);
                            }
                            continue;
                        }
                        char row[96];
                        if (i == kAddNone) snprintf(row, sizeof row, "None  (placement off)##rnone");
                        else if (i < 0) snprintf(row, sizeof row, "As selected%s%s##r", selArea0 >= 0 ? ": " : "", selArea0 >= 0 ? SlotLabel(in, selArea0).c_str() : "");
                        else if (!grp[i].sticks) snprintf(row, sizeof row, "%-7s  empty: new pad or road##r%d", SlotLabel(in, i).c_str(), i);
                        else snprintf(row, sizeof row, in.independent ? "%-7s  %s, %d point%s##r%d" : "%-7s  %s, %d stick%s##r%d", SlotLabel(in, i).c_str(), KindOf(grp[i]), grp[i].sticks, grp[i].sticks == 1 ? "" : "s", i);
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sw + 6 * k);
                        if (commands::Target("map add colour", ImGui::Selectable(row, st.addColour == i, in.Locked(i) ? ImGuiSelectableFlags_Disabled : 0, ImVec2(rowW, 0)))) {
                            st.addColour = i;
                            if (i == kAddNone) st.placeStick = false;
                            else { st.placeStick = true; st.moveAll = false; st.all = AllDrag(); st.connectFrom = {}; }
                        }
                        const ImVec2 q0 = ImGui::GetItemRectMin(), q1 = ImGui::GetItemRectMax();
                        if (i >= 0) {
                            const ImU32 c = SlotColour(in, i);
                            const float cy = std::floor((q0.y + q1.y) * 0.5f);
                            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(q0.x - sw - 4 * k, cy - 6 * k), ImVec2(q0.x - 4 * k, cy + 6 * k), c);
                            ImGui::GetWindowDrawList()->AddRect(ImVec2(q0.x - sw - 4 * k, cy - 6 * k), ImVec2(q0.x - 4 * k, cy + 6 * k), kInk);
                        }
                    }
                  }
                    ImGui::EndPopup();
                }
                ImGui::PopStyleVar(2);
                ImGui::PopStyleColor(5);
                // an empty colour picks whether Place stick starts a pad or a road
                const bool empty = !in.independent && st.addColour >= 0 && !grp[st.addColour].sticks;
                if (empty) {
                    if (commands::Hit("map road or pad", Tool(st.addRoad ? "Starts: road##kind" : "Starts: pad##kind", true, full, &used, "Starts: road"))) st.addRoad = !st.addRoad;
                    Tip("This colour has no sticks: the first placed stick starts a new one of this kind. Click to switch pad / road.");
                }
                ToolSep(&used);
                {
                    auto draw = l10n::Resolve(l10n::DrawMenu, fBold);
                    if (draw.text == l10n::DrawMenu.text[0]) draw = {};
                    if (BeginToolMenu("Draw  v###mdraw", "##m_draw", false, full, &used, menuW, false, draw)) {
                        const float full = menuW; float used = 0;
                        if (commands::Hit("draw new road", LocalTool("New road##pen1", l10n::DrawRoadNew, pen.kind == 1, full, &used))) { PenStart(st, 1); ImGui::CloseCurrentPopup(); }
                        if (in.independent) Tip(l10n::RoadNewProjectTip);
                        else DrawTip(l10n::RoadNewStakesTip, undo);
                        if (commands::Hit("draw new pad", LocalTool("New pad##pen2", l10n::PadNew, pen.kind == 2, full, &used))) { PenStart(st, 2); ImGui::CloseCurrentPopup(); }
                        DrawTip(in.independent ? l10n::PadNewTip : l10n::PadNewStakesTip, undo);
                        EndToolMenu();
                    }
                }
            }
            if (st.edit || (!pen.kind && (ramp::Any(st.ramp) || rampArmed))) {
                if (!st.edit) used = 0;
                const bool can = hasSel && !in.design->f[selFeature].pad && in.design->f[selFeature].area >= 0 &&
                                 in.design->f[selFeature].pts[selPoint].id != 0;
                const stake::Feature* rf = RampRoad(in, st.ramp);
                char fromLab[40], toLab[40];
                const bool hasFrom = st.ramp.from != 0, hasTo = st.ramp.to != 0;
                if (hasFrom) snprintf(fromLab, sizeof fromLab, "From %s###rampf", RampName(rf, st.ramp.from).c_str());
                else snprintf(fromLab, sizeof fromLab, "Ramp from###rampf");
                if (hasTo) snprintf(toLab, sizeof toLab, "To %s###rampt", RampName(rf, st.ramp.to).c_str());
                else snprintf(toLab, sizeof toLab, "Ramp to###rampt");
                char rl[64];
                if (ramp::Any(st.ramp)) snprintf(rl, sizeof rl, "Ramp: %s > %s  v###mramp", hasFrom ? RampName(rf, st.ramp.from).c_str() : "?", hasTo ? RampName(rf, st.ramp.to).c_str() : "?");
                else snprintf(rl, sizeof rl, "Ramp  v###mramp");
                const auto rampTitle = ramp::Any(st.ramp) ? l10n::Format(l10n::PropRampMenu,fBold,
                    {hasFrom ? RampName(rf,st.ramp.from) : "?",hasTo ? RampName(rf,st.ramp.to) : "?"})
                    : l10n::Format(l10n::UiActionsRampV,fBold);
                if (BeginToolMenu(rl, "##m_ramp", ramp::Any(st.ramp), full, &used, menuW,false,{rampTitle.text.c_str(),rampTitle.font})) {
                    const float full = menuW; float used = 0;
                    ImGui::BeginDisabled(!can);
                    auto rampTip = [&](l10n::Message message) {
                        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
                        auto line = l10n::Compose(fLabel, [&](l10n::Sentence& tr) {
                            auto key = rampKey.empty() ? tr(l10n::UiMapApplyRamp) : rampKey;
                            return tr(message, {key, PreviewNumber(readout::Length(3), "%.3g"), readout::Unit()});
                        });
                        TipNow(line.text.c_str(), false, line.font);
                    };
                    const auto fromText = hasFrom ? l10n::Format(l10n::PropRampFrom,fBold,{RampName(rf,st.ramp.from)})
                        : l10n::Format(l10n::UiMapRampFrom,fBold);
                    if (commands::Hit("ramp from", Tool(fromLab, hasFrom, full, &used,"Ramp from",false,false,{fromText.text.c_str(),fromText.font})) && can)
                        ramp::Put(st.ramp, in.design->f[selFeature].area, in.design->f[selFeature].pts[selPoint].id, false);
                    ImGui::EndDisabled();
                    rampTip(l10n::UiRampStart);
                    ImGui::BeginDisabled(!can);
                    const auto toText = hasTo ? l10n::Format(l10n::PropRampTo,fBold,{RampName(rf,st.ramp.to)})
                        : l10n::Format(l10n::UiMapRampTo,fBold);
                    if (commands::Hit("ramp to", Tool(toLab, hasTo, full, &used,"Ramp to",false,false,{toText.text.c_str(),toText.font})) && can)
                        { const int area=in.design->f[selFeature].area; if (!st.ramp.from && in.stretches) { uint32_t id=stretches::NextFrom(*in.stretches,area); if (ramp::Find(in.design->f[selFeature].pts,id)>=0) ramp::Put(st.ramp,area,id,false); } ramp::Put(st.ramp, area, in.design->f[selFeature].pts[selPoint].id, true); }
                    ImGui::EndDisabled();
                    Tip(l10n::UiActionsMarkTheSelectedRoadStickAs);
                    ImGui::BeginDisabled(!canApplyRamp());
                    if (commands::Hit("ramp apply", Tool(rampArmed ? "Sure? apply##rampa" : "Apply ramp##rampa", rampArmed, full, &used, "Sure? apply"))) applyMarks();
                    ImGui::EndDisabled();
                    rampTip(l10n::UiRampApply);
                    ImGui::BeginDisabled(!ramp::Any(st.ramp));
                    if (commands::Hit("ramp clear", Tool("Clear##rampc", false, full, &used))) ramp::Clear(st.ramp);
                    ImGui::EndDisabled();
                    rampTip(l10n::UiRampClear);
                    if (in.stretches && !in.stretches->empty()) {
                        ImGui::Separator();
                        const auto saved = l10n::Format(l10n::PropSavedRamps,fBold,{std::to_string(in.stretches->size())});
                        { Font f(saved.font,kCaps); ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kMuted),"%s",saved.text.c_str()); }
                        for (size_t si = 0; si < in.stretches->size(); si++) {
                            const auto& s = (*in.stretches)[si];
                            char sl[128];
                            const bool hasPct = s.label.find('%') != std::string::npos;
                            if (hasPct) snprintf(sl, sizeof sl, "%s: %s%s##sr%zu", SlotLabel(in, s.area).c_str(), s.label.c_str(), s.edited ? " [edited]" : "", si);
                            else snprintf(sl, sizeof sl, "%s: %s (%+.1f%%)%s##sr%zu",
                                     SlotLabel(in, s.area).c_str(), s.label.empty() ? "ramp" : s.label.c_str(),
                                     s.gradePct, s.edited ? " [edited]" : "", si);
                            const auto row = l10n::Compose(ImGui::GetFont(),[&](l10n::Sentence& tr) {
                                const auto edited = s.edited ? tr(l10n::PropEdited) : "";
                                const auto slot = SlotLabel(in,s.area);
                                if (hasPct) return tr(l10n::PropSavedName,{slot,s.label,edited});
                                return tr(l10n::PropSavedGrade,{slot,s.label.empty() ? tr(l10n::PropRampName) : s.label,
                                    PreviewNumber(s.gradePct,"%+.1f"),edited});
                            });
                            if (commands::Target("ramp saved row", ReadingSelectable(sl,row,false))) {
                                ramp::Clear(st.ramp);
                                ramp::Put(st.ramp, s.area, s.fromId, false);
                                ramp::Put(st.ramp, s.area, s.toId, true);
                                const size_t st0 = stakeOf({s.area, s.fromId});
                                if (st0 != size_t(-1)) {
                                    st.multi.clear();
                                    stickEvent(MapEvent::Select, st0);
                                }
                                if (!s.points.empty()) {
                                    double sx = 0, sz = 0;
                                    for (const auto& sp : s.points) { sx += sp.x; sz += sp.z; }
                                    st.cx = sx / double(s.points.size());
                                    st.cz = sz / double(s.points.size());
                                    st.follow = false;
                                }
                            }
                            Tip("Click to mark this saved ramp's FROM / TO endpoints and zoom to it.");
                        }
                    }
                    EndToolMenu();
                }
            }
            if (st.edit) {
                if (commands::Hit("map move all", BarTool("Move all##mva", st.moveAll, full, &used))) {
                    st.moveAll = !st.moveAll; st.all = AllDrag();
                    if (st.moveAll) { st.placeStick = false; st.connectFrom = {}; }
                }
                undoTip(l10n::HistoryDrag);
                ToolSep(&used);
                ImGui::BeginDisabled(!hasSel);
                if (commands::Hit("map delete", BarTool("Delete", false, full, &used))) wantDelete = true;
                ImGui::EndDisabled();
                Tip(in.independent ? "Delete the selected S&D point. Game stakes stay in place." :
                    ("Remove the selected stick. Press Delete" + ShortcutSuffix(in, "delete stake") + " or right-click a stick and choose Delete.").c_str());
                {
                    const bool hasAnySel = hasSel || in.selected != size_t(-1);
                    const bool canCancel = CanCancelEdit(st, hasAnySel, many);
                    ImGui::BeginDisabled(!canCancel);
                    if (commands::Hit("map cancel edit", BarTool("Cancel##ecancel", false, full, &used))) CancelEdit(st, hasAnySel, many);
                    ImGui::EndDisabled();
                    Tip("Cancel the active edit tool or clear the selection (Ctrl+D).");
                }
                if (BeginToolMenu("More  v###mmore", "##m_more", false, full, &used, menuW)) {
                    const float full = menuW; float used = 0;
                    const bool selIsRoad = hasSel && !in.design->f[selFeature].pad && in.design->f[selFeature].area >= 0 &&
                                           !(in.Locked(in.design->f[selFeature].area));
                    if (selIsRoad && in.independent) {
                        if (commands::Hit("more curve points", Tool("Curve points##sprc", false, full, &used))) {
                            st.events.push_back(MapEvent{MapEvent::PlaceCurveSticks});
                            ImGui::CloseCurrentPopup();
                        }
                        Tip("Create a separate S&D road with a point at every ring.");
                        if (in.design->f[selFeature].closed) {
                            if (commands::Hit("more swap next", Tool("Swap next##sprs", false, full, &used))) st.events.push_back(MapEvent{MapEvent::LoopStickLater});
                            Tip("Swap the selected point with the next point on the loop.");
                        }
                        const char* block=BakePreviewBlock(st,in,in.design->f[selFeature]);
                        ImGui::BeginDisabled(block != nullptr);
                        if (commands::Hit("more bake bank", LocalTool("Bake bank##sprb", l10n::UiMapBakeRoadwayToGamePad, false, full, &used))) {
                            st.events.push_back(WholeGameBake(in, selFeature));
                            ImGui::CloseCurrentPopup();
                        }
                        ImGui::EndDisabled();
                        Tip(block ? block : "Preview this road as a game pad. Nothing is planted until you confirm. Dirt Town needs game stakes at least 0.5 m (1.64 ft) apart, even in different colours.");
                        ForkTools(st,in,selFeature,selPoint,full,used);
                        ImGui::Separator();
                        used = 0;
                    } else if (selIsRoad) {
                        const auto& rft = in.design->f[selFeature];
                        if (commands::Hit("more curve points", Tool("Curve sticks##sprc", false, full, &used, nullptr, false, false, CurveStakeCaption()))) {
                            st.events.push_back(MapEvent{MapEvent::PlaceCurveSticks});
                            ImGui::CloseCurrentPopup();
                        }
                        ValueTip(l10n::PropRingsStake,{KeyHint(in,"place curve sticks")});
                        const auto* block=BakePreviewBlock(st,in,rft);
                        ImGui::BeginDisabled(block != nullptr);
                        if (commands::Hit("more bake bank", Tool("Bake bank##sprb", false, full, &used))) {
                            st.events.push_back(WholeGameBake(in, selFeature));
                            ImGui::CloseCurrentPopup();
                        }
                        ImGui::EndDisabled();
                        if (block) Tip(block);
                        else if (in.Access().RequestStakes()) Tip("Get host agreement. For more than 40 m or 24 stakes, use Auto subdivide.");
                        else ValueTip(l10n::PropBakeHint,{KeyHint(in,"bake bank to pad")});
                        const bool manual = slots::NativeFlag(in.manualPaths, rft.area);
                        ImGui::BeginDisabled(manual);
                        if (commands::Hit("more loop road", Tool(rft.closed ? "Tidy / unloop##sprl" : "Loop road##sprl", rft.closed, full, &used))) st.events.push_back(MapEvent{MapEvent::LoopRoad});
                        if (manual) Tip("Manual path is on. Use Connect to close a manual road.");
                        else ValueTip(l10n::PropLoopStake,{KeyHint(in,"loop road")});
                        if (rft.closed) {
                            if (commands::Hit("more swap next", Tool("Swap next##sprs", false, full, &used))) st.events.push_back(MapEvent{MapEvent::LoopStickLater});
                            ValueTip(l10n::PropSwapStake,{KeyHint(in,"loop stick later")});
                        }
                        ImGui::EndDisabled();
                        ImGui::Separator();
                        used = 0;
                    }
                    const int selArea = st.addColour >= 0 ? st.addColour : hasSel ? in.design->f[selFeature].area : -1;   // the active colour
                    if (st.clearArm >= 0 && (ImGui::GetTime() > st.clearUntil || st.clearArm != selArea)) st.clearArm = -1;
                    {                                              // every stick of the selected colour: press twice
                        static const char* const lab[8] = {"Clear red##clr", "Clear blue##clr", "Clear yellow##clr", "Clear green##clr",
                                                           "Clear black##clr", "Clear purple##clr", "Clear pink##clr", "Clear cyan##clr"};
                        const bool can = selArea >= 0 && grp.contains(selArea) && grp[selArea].sticks > 0, armed = can && st.clearArm == selArea;
                        ImGui::BeginDisabled(!can);
                        const auto clearLabel = in.independent ? (can ? "Clear " + SlotLabel(in,selArea) + "##clr" : "Clear element##clr")
                            : std::string(can ? lab[selArea] : "Clear colour##clr");
                        const bool hit = commands::Hit("more clear colour", Tool(armed ? "Sure? click again##clr" : clearLabel.c_str(), armed, full, &used, "Sure? click again"));
                        ImGui::EndDisabled();
                        undoTip(in.independent ? l10n::UiMapRemoveTheActiveSDElement : l10n::UiActionsRemoveEveryStickOfTheActive);
                        if (can && hit) {
                            if (armed) {
                                MapEvent e{MapEvent::Clear, in.selected}; e.area = selArea;
                                st.events.push_back(e); st.clearArm = -1;
                            } else { st.clearArm = selArea; st.clearUntil = ImGui::GetTime() + 3; commands::Keep(); }
                        }
                    }
                    if (st.clearAllArm && ImGui::GetTime() > st.clearAllUntil) st.clearAllArm = false;
                    {                                              // every stick of every colour: press twice
                        const Extent ex = SticksExtent(in.design);
                        if (!ex.sticks) st.clearAllArm = false;
                        ImGui::BeginDisabled(!ex.sticks);
                        const bool hit = commands::Hit("more clear all", Tool(st.clearAllArm ? "Sure? clear all##clra" : "Clear all##clra", st.clearAllArm, full, &used, "Sure? clear all"));
                        ImGui::EndDisabled();
                        undoTip(in.independent ? l10n::UiMapRemoveAllSDElementsGame : l10n::HistoryClear, !in.independent);
                        if (ex.sticks && hit) {
                            if (st.clearAllArm) { st.events.push_back(MapEvent{MapEvent::ClearAll}); st.clearAllArm = false; }
                            else { st.clearAllArm = true; st.clearAllUntil = ImGui::GetTime() + 3; commands::Keep(); }
                        }
                    }
                    if (cancelPressed) {
                        st.clearArm = -1; st.clearAllArm = false;
                        ImGui::CloseCurrentPopup();
                    }
                    EndToolMenu();
                } else {
                    st.clearArm = -1; st.clearAllArm = false;
                }
            }
            if (pen.kind) {
                const auto group = l10n::Resolve(pen.kind == 1 ? l10n::DrawRoadGroup : l10n::DrawPadGroup, fBold);
                ToolGroup(group.text, full, &used, true, 0, group.font);
                    char lab[96];
                    const bool road = pen.kind == 1;
                    DrawPenColourDropdown(in, pen, grp, destinations, full, &used);
                    if (road) {
                        DrawSnapControls(pen, full, &used);
                    } else {
                        if (commands::Hit("pad freeform", LocalTool(pen.freeform ? "Freeform##pk" : "2 corners##pk",
                                      pen.freeform ? l10n::PadFreeform : l10n::PadCorners, pen.freeform, full, &used, "2 corners"))) { pen.freeform = !pen.freeform; pen.draft.clear(); }
                        Tip(l10n::PadShapeTip);
                        DrawSnapControls(pen, full, &used);
                        static constexpr l10n::Message modes[] = {l10n::PadLevel, l10n::PadSloped, l10n::PadOffset};
                        const auto mode = modes[std::clamp(pen.padMode, 0, 2)];
                        snprintf(lab, sizeof lab, "%s##pm", mode.text[0]);
                        if (commands::Hit("pad height mode", LocalTool(lab, mode, pen.padMode > 0, full, &used, "Height: Sloped"))) pen.padMode = (pen.padMode + 1) % 3;
                        else if (commands::Hit("pad previous height", ToolBack())) pen.padMode = (pen.padMode + 2) % 3;
                        Tip(l10n::PadHeightTip);
                        if (pen.padMode == 1) {
                            DrawPadNumControl(pen, l10n::PadGrade, "%", "gr", &pen.padGrade, 0.5, -100.0, 100.0, false,
                                l10n::PadGradeTip, full, &used);
                            DrawPadNumControl(pen, l10n::PadDirection, "\xC2\xB0", "sd", &pen.padDir, 15.0, 0.0, 360.0, true,
                                l10n::PadDirectionTip, full, &used);
                        } else if (pen.padMode == 2) {
                            DrawPadNumControl(pen, l10n::PadAbove, " m", "ab", &pen.padOffset, in.editStep, -100.0, 100.0, false,
                                l10n::PadAboveTip, full, &used);
                        }
                        if (!pen.freeform) DrawPadRotationControl(pen, full, &used);
                    }
                    if (commands::Hit("draw undo", LocalTool("Undo point##pbk", l10n::DrawUndoPoint, false, full, &used))) pen.reqBack = true;
                    Tip(l10n::DrawUndoPointTip);
                    if (commands::Hit("draw finish", LocalTool("Finish##pfn", l10n::DrawFinish, false, full, &used))) pen.reqFinish = true;
                    Tip(l10n::DrawFinishTip);
                    if (commands::Hit("draw cancel", LocalTool("Cancel##pcn", l10n::DrawCancel, false, full, &used))) { if (pen.draft.empty()) PenExit(st); else { pen.draft.clear(); pen.haveSeen = pen.atClick = false; pen.note.clear(); pen.locks = dtools::Locks(); pen.lockSel = -1; } }
                    Tip(l10n::DrawCancelTip);
                    if (road) {                                    // the common path first, so it stays put when Precision opens
                        // PenStart switches out of Edit. The active road pen owns these shortcuts.
                        // Reveal a bound tool, then let its own guarded widget consume the press.
                        // Pointer-only lock editing must still target a visible lock.
                        const auto action = commands::pending;
                        if (hotkeys && (action == "lock length" || action == "lock grade" ||
                            action == "lock elevation" || action == "lock bearing" || action == "draw level" ||
                            (action == "draw reverse" && pen.draft.size() >= 2) ||
                            ((action == "draw offset left" || action == "draw offset right") && hasSel &&
                             !in.design->f[selFeature].pad && in.design->f[selFeature].area >= 0) ||
                            action == "draw offset distance" || action == "draw previous offset"))
                            st.roadPrecision = true;
                        if (commands::Hit("draw precision", LocalTool("Precision##ppr", l10n::RoadPrecision, st.roadPrecision, full, &used))) st.roadPrecision = !st.roadPrecision;
                        Tip(l10n::RoadPrecisionTip);
                        static constexpr l10n::Message lockName[] = {
                            l10n::RoadLockLength, l10n::RoadLockGrade, l10n::RoadLockHeight, l10n::RoadLockBearing
                        };
                        for (int i = 0; i < 4; i++) {
                            const bool on = i == 0 ? pen.locks.length : i == 1 ? pen.locks.grade : i == 2 ? pen.locks.elev : pen.locks.bearing;
                            if (!on && !st.roadPrecision) continue;           // an active lock stays in view and releasable
                            char v[40];
                            if (!on) snprintf(v, sizeof v, "%s##pl%d", lockName[i].text[0], i);
                            else if (i == 0) snprintf(v, sizeof v, "%.2f %s##pl%d", readout::Length(pen.locks.lengthM), readout::Unit(), i);
                            else if (i == 1) snprintf(v, sizeof v, "%+.8g %%##pl%d", pen.locks.gradePct, i);
                            else if (i == 2) snprintf(v, sizeof v, "H %.2f##pl%d", readout::Length(pen.locks.elevM), i);
                            else snprintf(v, sizeof v, "%.6g deg##pl%d", pen.locks.bearingDeg, i);
                            const char* minW = i == 3 ? "Lock Bearing" : "Lock Length";
                            const bool toggle = on ? commands::Hit(i==0 ? "lock length" : i==1 ? "lock grade" : i==2 ? "lock elevation" : "lock bearing", Tool(v, true, full, &used, minW))
                                                   : commands::Hit(i==0 ? "lock length" : i==1 ? "lock grade" : i==2 ? "lock elevation" : "lock bearing", LocalTool(v, lockName[i], false, full, &used, minW));
                            if (toggle) PenToggleLock(pen, i, ImGui::GetTime());
                            const bool typeValue = commands::Target("draw type lock", ToolBack());
                            Tip(i == 3 ? l10n::RoadBearingTip : l10n::RoadLockTip);
                            ImGui::PushID(i);
                            if (typeValue) {
                                pen.lockInput[0] = 0;
                                if (on && (i == 0 || i == 2))
                                    snprintf(pen.lockInput, sizeof pen.lockInput, "%s", LengthField(i == 0 ? pen.locks.lengthM : pen.locks.elevM).c_str());
                                else if (on) snprintf(pen.lockInput, sizeof pen.lockInput, "%.12g", i == 1 ? pen.locks.gradePct : pen.locks.bearingDeg);
                                ImGui::OpenPopup("Enter lock");
                            }
                            if (ImGui::BeginPopup("Enter lock")) {
                                LocalPopupText(i == 0 ? (readout::standard ? l10n::RoadLengthFt : l10n::RoadLengthM)
                                             : i == 1 ? l10n::RoadGradeInput
                                             : i == 2 ? (readout::standard ? l10n::RoadHeightFt : l10n::RoadHeightM)
                                                      : l10n::RoadBearingInput);
                                if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
                                ImGui::SetNextItemWidth(180 * paper::S());
                                const bool enter = ImGui::InputText("##number", pen.lockInput, sizeof pen.lockInput,
                                    ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
                                if (i != 2 && pen.draft.empty()) LocalPopupText(l10n::RoadFirstPoint);
                                else if (commands::Hit("draw apply lock", LocalPopupButton(l10n::RoadLock)) || enter) {
                                    if (PenEnterLock(pen, i, pen.lockInput)) ImGui::CloseCurrentPopup();
                                    else PenNote(pen, l10n::RoadInvalidLock, ImGui::GetTime());
                                }
                                ImGui::EndPopup();
                            }
                            ImGui::PopID();
                        }
                        const bool adj = pen.lockSel >= 0;
                        if (adj || st.roadPrecision) {
                            const bool keys = adj && !in.typing && !recording && !io.WantTextInput && !io.KeyCtrl && !io.KeyAlt && !io.KeySuper &&
                                ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
                            ImGui::BeginDisabled(!adj);
                            if (commands::Hit("draw decrease", Tool("-##plm", false, full, &used)) ||
                                (keys && (ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract)))) {
                                if (pen.lockSel == 0) pen.locks.lengthM = std::max(0.5, pen.locks.lengthM - 1);
                                else if (pen.lockSel == 1) pen.locks.gradePct -= 0.5;
                                else if (pen.lockSel == 2) pen.locks.elevM -= in.editStep;
                                else if (pen.lockSel == 3) pen.locks.bearingDeg = std::fmod(pen.locks.bearingDeg + 355, 360);
                            }
                            if (commands::Hit("draw increase", Tool("+##plp", false, full, &used)) ||
                                (keys && (ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd)))) {
                                if (pen.lockSel == 0) pen.locks.lengthM += 1;
                                else if (pen.lockSel == 1) pen.locks.gradePct += 0.5;
                                else if (pen.lockSel == 2) pen.locks.elevM += in.editStep;
                                else if (pen.lockSel == 3) pen.locks.bearingDeg = std::fmod(pen.locks.bearingDeg + 5, 360);
                            }
                            ImGui::EndDisabled();
                            Tip(l10n::RoadAdjustTip);
                        }
                        if (st.roadPrecision) {
                            if (commands::Hit("draw level", LocalTool("Level##plv", l10n::RoadLevel, false, full, &used))) pen.reqLevel = true;
                            Tip(l10n::RoadLevelTip);
                            ImGui::BeginDisabled(pen.draft.size() < 2);
                            if (commands::Hit("draw reverse", LocalTool("Reverse##prv", l10n::RoadReverse, false, full, &used))) pen.reqReverse = true;
                            ImGui::EndDisabled();
                            Tip(AutoRoad(pen, in) ? l10n::RoadReverseAutoTip : l10n::RoadReverseTip);
                            const bool selRoad = hasSel && !in.design->f[selFeature].pad && in.design->f[selFeature].area >= 0;
                            ImGui::BeginDisabled(!selRoad);
                            if (commands::Hit("draw offset left", LocalTool("Offset left##pol", l10n::RoadOffsetLeft, false, full, &used))) pen.reqOffset = 1;
                            if (commands::Hit("draw offset right", LocalTool("Offset right##por", l10n::RoadOffsetRight, false, full, &used))) pen.reqOffset = -1;
                            ImGui::EndDisabled();
                            Tip(l10n::RoadOffsetTip);
                            constexpr double maxOffset = 20;
                            const float fieldW = 76 * k, groupW = fieldW + 30 * k, gap = 5 * k;
                            if (used > 0 && used + gap + groupW <= full) {
                                ImGui::SameLine(0, gap);
                                used += gap + groupW;
                            } else {
                                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ToolIndent());
                                used = ToolIndent() + groupW;
                            }
                            if (hotkeys && commands::Take("draw offset distance")) ImGui::SetKeyboardFocusHere();
                            ImGui::SetNextItemWidth(fieldW);
                            const auto current = LengthField(pen.offsetM);
                            char distance[32];
                            snprintf(distance, sizeof distance, "%s", current.c_str());
                            if (ImGui::InputText("##offsetDistance", distance, sizeof distance,
                                    ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_EnterReturnsTrue |
                                    ImGuiInputTextFlags_AutoSelectAll) && current != distance) {
                                double metres;
                                if (ParseRange(MetricLengthInput(distance, maxOffset).c_str(), metres, 0, maxOffset) && metres > 0)
                                    pen.offsetM = metres;
                            }
                            if (commands::Hit("draw previous offset", ToolBack()))
                                pen.offsetM = pen.offsetM <= 3 ? maxOffset : std::max(3.0, pen.offsetM - 1);
                            ValueTip(l10n::RoadDistanceTip, {readout::Unit(), LengthField(maxOffset)});
                            ImGui::SameLine(0, gap);
                            CaptionDim(readout::Unit());
                        }
                    }
                }
            ToolIndent() = 0;
        }

        if (!open || *open) EarthworkReport(st,in,openReport);
        else st.reportOpen = false;

        if (!st.focus && st.settingsOpen) {
            Rule();
            BeginSlip("##settings", std::floor(260 * k));
            if (MapButton("Controls & bindings##settingsControls",ImVec2(0,0),false,kCaps,std::floor(26*k))) {
                OpenControls(st);
            }
            for (const char* group : settings_spec::kGroups) {
                if (focusSetting && !strcmp(group,focusSetting->group)) ImGui::SetNextItemOpen(true);
                const bool expanded = LocalWidget(group, SettingGroup(group),
                    [](const char* label) { return ImGui::CollapsingHeader(label); });
                if (expanded) {
                    const bool host = in.followingHost && settings_spec::HostDesignGroup(group);
                    if (host) {
                        const auto note = l10n::Resolve(in.autoSync ? l10n::SettingAutoHost : l10n::SettingHost, fLabel);
                        PanelNote(note.text, ImGui::GetContentRegionAvail().x, kMuted, note.font);
                    }
                    ImGui::BeginDisabled(host);
                    for (const auto& spec : settings_spec::kSettings) {
                        if (strcmp(spec.group, group) != 0) continue;
                        if (strcmp(spec.name, "road width m") == 0) continue;
                        ImGui::PushID(spec.name);
                        const bool length = !strcmp(spec.unit, "m"), speed = !strcmp(spec.unit, "km/h");
                        const std::string current = settings_spec::CurrentValueString(spec.name, in.settings);
                        const float startX = ImGui::GetCursorPosX();
                        const float width = ImGui::GetContentRegionAvail().x;
                        ImGui::AlignTextToFramePadding();
                        const auto caption = SettingCaption(spec);
                        auto help = [&]() {
                            if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
                            const auto line = SettingHelp(spec, caption, spec.shortcut ? BoundKey(in, spec.shortcut) : "");
                            TipNow(line.text.c_str(), false, line.font);
                        };
                        LocalPopupText(caption.label);
                        help();
                        if (length || speed) {
                            ImGui::SameLine();
                            ImGui::TextDisabled("(%s)", speed ? readout::SpeedUnit() : readout::Unit());
                        }
                        if (spec.experimental) { ImGui::SameLine(); LocalPopupText(l10n::SettingExperimental); }
                        if (length || speed || spec.experimental) help();
                        // Keep the control beside its label unless the map is too narrow.
                        const float column = std::max(startX + 290*k,
                            ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + 12*k);
                        if (column + 180*k <= startX + width) ImGui::SameLine(column);
                        const bool bankDefault = !strcmp(spec.name,"bank angle deg"), bankLimit = !strcmp(spec.name,"bank max deg");
                        const bool percentInput = readout::bankPercent && (bankDefault || bankLimit);
                        auto apply = [&](const char* v) { MapEvent e{MapEvent::Setting}; e.name = spec.name; e.value = v; e.slopePercent = percentInput; st.events.push_back(e); };
                        const settings_spec::Choices ch = settings_spec::ChoicesFor(spec.name);
                        const bool limiter = !strcmp(spec.name, "excavator limiter");
                        const bool radios = !ch.isBool && ch.count > 0 && (ch.count <= 2 || limiter || !strcmp(spec.name, "language"));
                        if (ch.isBool) {
                            bool on = current == "on";
                            if (LocalWidget(on ? "On###b" : "Off###b", on ? l10n::MapOn : l10n::MapOff,
                                            [&](const char* label) { return ImGui::Checkbox(label, &on); }))
                                apply(on ? "on" : "off");
                        } else if (radios) {
                            for (int i = 0; i < ch.count; i++) {
                                if (i) ImGui::SameLine();
                                const bool active = current == ch.items[i];
                                auto radio = [&](const char* label) { return ImGui::RadioButton(label, active); };
                                const bool pressed = !strcmp(spec.name, "bank units")
                                    ? LocalWidget(ch.items[i], i ? l10n::SettingPercent : l10n::SettingDegrees, radio)
                                    : !strcmp(spec.name, "readout units")
                                    ? LocalWidget(ch.items[i], i ? l10n::MapStandard : l10n::MapMetric, radio)
                                    : !strcmp(spec.name, "track target")
                                    ? LocalWidget(ch.items[i], i ? l10n::SettingSelectedOnly : l10n::SettingUnderBlade, radio)
                                    : limiter
                                    ? LocalWidget(ch.items[i], i == 0 ? l10n::SettingOff : i == 1 ? l10n::SettingSoft : l10n::SettingHard, radio)
                                    : radio(ch.items[i]);
                                help();
                                if (pressed && !active) apply(ch.items[i]);
                            }
                        } else if (!strcmp(spec.name, "design vehicle")) {   // the same list as Layers > Vehicles
                            ImGui::SetNextItemWidth(240 * k);
                            const auto preview = VehicleLine(in, ImGui::GetFont());
                            ImGui::PushFont(preview.font, 0);
                            const bool opened = ImGui::BeginCombo("##value", preview.text.c_str(), ImGuiComboFlags_HeightLarge);
                            ImGui::PopFont();
                            if (opened) { VehicleRows(st, in); ImGui::EndCombo(); }
                        } else if (ch.count > 0) {
                            ImGui::SetNextItemWidth(160 * k);
                            const auto preview = SettingChoice(spec.name, current.c_str(), true);
                            ImGui::PushFont(preview.font, 0);
                            if (ImGui::BeginCombo("##value", preview.text.c_str())) {
                                for (int i = 0; i < ch.count; i++) {
                                    const bool sel = current == ch.items[i];
                                    const auto item = SettingChoice(spec.name, ch.items[i]);
                                    const auto label = item.text == ch.items[i] ? item.text : item.text + "###" + ch.items[i];
                                    ImGui::PushFont(item.font, 0);
                                    if (ImGui::Selectable(label.c_str(), sel) && !sel) apply(ch.items[i]);
                                    ImGui::PopFont();
                                    if (sel) ImGui::SetItemDefaultFocus();
                                }
                                ImGui::EndCombo();
                            }
                            ImGui::PopFont();
                        } else {
                            const bool convert = readout::standard && (length || speed);
                            double number;
                            std::string shown = current;
                            if (percentInput)
                                shown = settings_spec::FormatNum(bank::DegToPct(bankDefault ? in.settings.bankAngleDeg : in.settings.bankMaxDeg));
                            if (convert && settings_spec::ParseNumber(current, &number))
                                shown = settings_spec::FormatNum(speed ? readout::Speed(number) : readout::Length(number), 2);
                            char value[128];
                            snprintf(value, sizeof value, "%s", shown.c_str());
                            ImGui::SetNextItemWidth(160 * k);
                            if (&spec == focusSetting) {
                                ImGui::SetScrollHereY(0.5f);
                                ImGui::SetKeyboardFocusHere();
                            }
                            if (ImGui::InputText(percentInput ? "##bankPercent" : convert ? "##standard" : "##value", value, sizeof value, ImGuiInputTextFlags_EnterReturnsTrue))
                                if ((!convert && !bankDefault && !bankLimit) || shown != value) apply(convert ? MetricInput(value, speed).c_str() : value);
                        }
                        if (!radios) help();
                        if (limiter)
                            LocalWrappedText(l10n::Format(l10n::SettingLimiterHint, ImGui::GetFont()));
                        ImGui::PopID();
                    }
                    ImGui::EndDisabled();
                }
            }
            LocalPopupText(l10n::MapEnterNumbers);
            EndSlip();
        }

        // Longitudinal profile: all terrain samples are supplied by the caller.
        st.sectionShown = false;
        if (st.sectionFor != selRef) {                   // another point: the section goes back to following it
            st.sectionFor = selRef;
            st.sectionAt = std::numeric_limits<double>::quiet_NaN();
        }
        if (st.profileGoal.point.Ok()) {                 // the road menu's spot, once its road is the one shown
            if (ImGui::GetTime() > st.profileGoal.until || !st.profileOpen) st.profileGoal = {};
            else if (st.profileGoal.point == selRef && in.profileRoad && in.profileArea == selRef.area &&
                     in.profileFeature == selFeature && !in.profileRoad->samples.empty()) {
                st.sectionAt = roadtools::ChainNear(in.profileRoad->samples, st.profileX, st.profileZ);
                st.sectionOpen = st.sectionReveal = true;
                st.profileGoal = {};
            }
        }
        if (st.focus || !st.profileOpen) st.sectionReveal = false;
        if (!st.focus && st.profileOpen) {
            const bool sections = in.profileSurface && in.profileRoad && !in.profileRoad->samples.empty();
            Rule();
            // Opening the section can add a vertical scrollbar on the next frame.
            // Reserve its width from the start so the legend and the chart under
            // the pointer keep the same layout, even during a stationary hold.
            if (sections) {
                const float width = std::floor(ImGui::GetContentRegionAvail().x) - ImGui::GetStyle().ScrollbarSize;
                ImGui::SetNextWindowContentSize(ImVec2(std::max(1.0f, width), 0));
            }
            const bool bankStrip = sections && st.BankInProfile();
            BeginSlip("##profileSlip", std::floor(sections && (st.sectionOpen || bankStrip)
                ? std::max(280 * k, std::min((st.sectionOpen ? 470 : 330) * k, ImGui::GetContentRegionAvail().y * 0.55f)) : 280 * k));
            if (sections) {
                if (commands::Hit("profile cross-section", MapButton("Cross-section##section", ImVec2(0, 0), st.sectionOpen, kCaps, std::floor(22 * k)))) {
                    st.sectionOpen = !st.sectionOpen;
                    st.sectionReveal = st.sectionOpen;
                }
                Tip(l10n::SectionTip);
                ImGui::SameLine(0, 8 * k);
            }
            if (!sections || !st.sectionOpen) st.sectionReveal = false;
            LocalWrappedText(l10n::Format(l10n::ProfileLegend, ImGui::GetFont()));
            const profile::Road* road = in.profileRoad;
            if (!road || road->samples.empty() || in.profileArea < 0) {
                st.profileDragging = false;
                LocalWrappedText(l10n::Format(in.independent ? l10n::ProfileSelectPoint : l10n::ProfileSelectStake, ImGui::GetFont()));
            } else {
                double lo = road->samples[0].proposed, hi = lo;
                for (const auto& p : road->samples) {
                    lo = std::min(lo, p.proposed); hi = std::max(hi, p.proposed);
                    if (p.hasOriginal) { lo = std::min(lo, p.original); hi = std::max(hi, p.original); }
                    if (p.hasCurrent) { lo = std::min(lo, p.current); hi = std::max(hi, p.current); }
                }
                for (const auto& q : road->sticks) { lo = std::min(lo, q.height); hi = std::max(hi, q.height); }   // a bend's stick can sit off the curved line
                if (st.profileDragging) { lo = std::min(lo, st.profileDragY); hi = std::max(hi, st.profileDragY); }
                double margin = std::max(0.5, (hi-lo)*0.12); lo -= margin; hi += margin;
                const double length = std::max(1.0, road->samples.back().chain);
                ImVec2 origin = ImGui::GetCursorScreenPos();
                float width = std::max(100.0f, ImGui::GetContentRegionAvail().x), height = (bankStrip ? 122 : 190)*k;
                ImGui::InvisibleButton("##profileChart", ImVec2(width, height));
                const bool chartHovered = ImGui::IsItemHovered();
                bool scrubHovered = chartHovered, scrubActive = ImGui::IsItemActive();
                ImVec2 stripMin{}, stripMax{};
                if (bankStrip) {                             // the bank diagram on the same stations
                    ImGui::InvisibleButton("##profileBank", ImVec2(width, 116*k));
                    stripMin = ImGui::GetItemRectMin(); stripMax = ImGui::GetItemRectMax();
                    scrubHovered |= ImGui::IsItemHovered(); scrubActive |= ImGui::IsItemActive();
                }
                ImVec2 a(origin.x+35*k, origin.y+12*k), b(origin.x+width-12*k, origin.y+height-(bankStrip ? 6 : 24)*k);
                st.profileChartMin = a; st.profileChartMax = b;
                auto px = [&](double chain, double y) { return ImVec2(a.x+float(chain/length)*(b.x-a.x), b.y-float((y-lo)/(hi-lo))*(b.y-a.y)); };
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(a,b,IM_COL32(255,252,235,255)); dl->AddRect(a,b,IM_COL32(70,60,45,255));
                if (in.stretches) for (const auto& stretch : *in.stretches) if (stretch.area==in.profileArea) {
                    double x0=-1,x1=-1;
                    if (profile::StretchSpan(*road, stretch.fromId, stretch.toId, &x0, &x1)) {
                        const float left = px(std::min(x0,x1),lo).x, right = px(std::max(x0,x1),lo).x;
                        const ImU32 col = stretch.edited ? IM_COL32(220,130,30,90) : IM_COL32(40,150,70,70);
                        dl->AddRectFilled(ImVec2(left,a.y), ImVec2(right,b.y), col);
                        const auto label = ProfileStretchLabel(stretch.label, stretch.edited);
                        ImGui::PushFont(label.font, 0);
                        dl->AddText(ImVec2(left,a.y+2*k), IM_COL32(70,55,30,255), label.text.c_str());
                        ImGui::PopFont();
                    }
                }
                for (size_t i=1; i<road->samples.size(); ++i) {
                    const auto& u=road->samples[i-1]; const auto& v=road->samples[i];
                    if (u.hasCurrent && v.hasCurrent) {
                        // Split at a crossing so cut and fill do not form a bow-tie.
                        double du=u.current-u.proposed, dv=v.current-v.proposed;
                        auto shade = [&](double t0,double t1, ImU32 col) {
                            auto interp=[&](double x,double y,double t){return x+(y-x)*t;};
                            double c0=interp(u.chain,v.chain,t0), c1=interp(u.chain,v.chain,t1);
                            dl->AddQuadFilled(px(c0,interp(u.current,v.current,t0)),px(c1,interp(u.current,v.current,t1)),px(c1,interp(u.proposed,v.proposed,t1)),px(c0,interp(u.proposed,v.proposed,t0)),col);
                        };
                        ImU32 cut=IM_COL32(185,105,65,75), fill=IM_COL32(65,145,190,75);
                        if (du*dv<0) { double t=du/(du-dv); shade(0,t,du>0?cut:fill); shade(t,1,dv>0?cut:fill); }
                        else shade(0,1,(du+dv)>0?cut:fill);
                        dl->AddLine(px(u.chain,u.current),px(v.chain,v.current),IM_COL32(110,110,110,255),2*k);
                    }
                    if (u.hasOriginal && v.hasOriginal) dl->AddLine(px(u.chain,u.original),px(v.chain,v.original),IM_COL32(145,95,50,255),2*k);
                    dl->AddLine(px(u.chain,u.proposed),px(v.chain,v.proposed),IM_COL32(30,105,210,255),2*k);
                }
                bool onMarker=false;
                for (size_t i=0; i<road->sticks.size(); ++i) {
                    const auto& q=road->sticks[i]; StickRef ref{in.profileArea,q.id};
                    bool selected=selRef == ref; double y=(st.profileDragging && st.profileDragRef == ref)?st.profileDragY:q.height;
                    ImVec2 pos=px(q.chain,y); dl->AddCircleFilled(pos, selected?6*k:4*k, selected?IM_COL32(20,65,160,255):IM_COL32(30,105,210,255));
                    if (i+1<road->sticks.size() && i<road->grades.size()) { char label[32]; snprintf(label,sizeof label,"%+.1f%%",road->grades[i]); ImVec2 mid=px((q.chain+road->sticks[i+1].chain)*0.5,(q.height+road->sticks[i+1].height)*0.5); dl->AddText(ImVec2(mid.x,mid.y-16*k),IM_COL32(40,55,80,255),label); }
                    if (chartHovered && std::hypot(io.MousePos.x-pos.x,io.MousePos.y-pos.y)<=9*k &&
                        !in.Locked(in.profileArea) && (ImGui::IsMouseClicked(0) || (hotkeys && commands::Take("profile pick")))) {
                        size_t index=stakeOf(ref); if (index!=size_t(-1)) { st.multi.clear(); stickEvent(MapEvent::Select,index); st.events.back().refs={ref}; }
                        st.profileDragging=st.edit && ImGui::IsMouseClicked(0); st.profileMoved=false; st.profileDragRef=ref; st.profileStartY=q.height; st.profileDragY=q.height; st.profileMouseY=io.MousePos.y; st.profileScaleY=float((hi-lo)/(b.y-a.y));
                        onMarker=true; st.sectionAt=std::numeric_limits<double>::quiet_NaN();
                        break;
                    }
                }
                st.profileBankMin = st.profileBankMax = {};
                if (bankStrip) {
                    const auto& bs = *in.profileSurface;
                    const align::Alignment* al = nullptr;
                    if (in.aligns) for (const auto& line : *in.aligns) if (line.feature == in.profileFeature) al = &line;
                    const auto name = l10n::Resolve(l10n::LayerBank, fBold);
                    float keyAt = a.x;
                    { Font f(name.font, kCaps);
                      dl->AddText(ImVec2(a.x, stripMin.y), kInk, name.text);
                      keyAt += ImGui::CalcTextSize(name.text).x + 14*k; }
                    st.profileBankMin = {a.x, stripMin.y + 34*k}; st.profileBankMax = {b.x, stripMax.y - 18*k};
                    if (HasBank(bs)) {
                        DrawBankKey(dl, in, al, ImVec2(keyAt, stripMin.y));
                        dl->AddRectFilled(st.profileBankMin, st.profileBankMax, IM_COL32(255,252,235,255));
                        DrawBankPlot(dl, in, bs, st.profileBankMin, st.profileBankMax, road->start);
                    } else {
                        const auto why = l10n::Resolve(l10n::PlotRaise, fMono);
                        Font f(why.font, kSmall);
                        dl->AddText(nullptr, 0, ImVec2(a.x, stripMin.y + 24*k), kMuted, why.text, nullptr, b.x - a.x);
                    }
                }
                // Anywhere else on the chart, or on the bank strip, picks the cross-section's station. It edits nothing, so locks don't matter.
                if (sections && !onMarker && scrubHovered && ImGui::IsMouseClicked(0)) {
                    if (!st.sectionOpen) st.sectionReveal = true;
                    st.sectionOpen = st.sectionDragging = true;
                }
                if (!sections || !scrubActive) st.sectionDragging=false;
                if (st.sectionDragging) st.sectionAt=profile::ChainAt(io.MousePos.x,a.x,b.x,length);
                double sectionChain=0;
                if (sections && st.sectionOpen) {
                    const auto& surface=*in.profileSurface;
                    double chain=st.sectionAt;
                    if (!std::isfinite(chain)) {
                        chain=0;
                        for (const auto& q : road->sticks) if (selRef == StickRef{in.profileArea,q.id}) { chain=q.chain; break; }
                    }
                    chain=std::clamp(chain,0.0,length);  // an edit can shorten the road under a picked station
                    if (road_section::Cut(surface,road->start+chain,in.SurfaceWidth(surface),&st.section,in.profileHeight)) {
                        st.sectionShown=true;
                        sectionChain=surface.closed ? chain : st.section.station-road->start;
                        const float x=px(sectionChain,lo).x;
                        Dashed(dl,ImVec2(x,a.y),ImVec2(x,bankStrip ? st.profileBankMax.y : b.y),kInk,Px(1.5f),6*k,4*k);
                    }
                }
                if (st.profileDragging) {
                    if (!st.edit || st.profileDragRef.area != in.profileArea || (in.Locked(in.profileArea))) st.profileDragging=false;
                    else { float dy=io.MousePos.y-st.profileMouseY; if (std::fabs(dy)>3*k) st.profileMoved=true; st.profileDragY=st.profileStartY-dy*st.profileScaleY;
                        if (ImGui::IsMouseReleased(0)) { if (st.profileMoved) { MapEvent e{MapEvent::SetHeight}; e.refs={st.profileDragRef}; e.y=st.profileDragY; st.events.push_back(e); } st.profileDragging=false; }
                    }
                }
                LocalWrappedText(l10n::Format(l10n::ProfileAxis, ImGui::GetFont(), {
                    PreviewDistance(lo, "%.1f"), PreviewDistance(hi, "%.1f"), PreviewDistance(road->samples.back().chain, "%.1f")}));
                for (const auto& q : road->sticks) if (selRef == StickRef{in.profileArea,q.id}) {
                    ImGui::BeginDisabled(!st.edit || in.Locked(in.profileArea));
                    auto step = [&](double dy) {
                        const bool shared=in.independent && selRef.id>=stake::kCrewIds;
                        MapEvent e{shared ? MapEvent::Heights : MapEvent::SetHeight};
                        e.refs={selRef}; e.y=shared ? dy : q.height+dy; st.events.push_back(e);
                    };
                    if (commands::Hit("profile lower", ImGui::Button("-##profileHeight"))) step(-std::max(0.02,in.editStep)); ImGui::SameLine();
                    if (commands::Hit("profile raise", ImGui::Button("+##profileHeight"))) step(std::max(0.02,in.editStep)); ImGui::SameLine();
                    ImGui::EndDisabled();
                    const auto hint = guestStakes ? l10n::ProfileHost : in.Locked(in.profileArea) ? l10n::ProfileLocked
                                    : st.edit ? l10n::ProfileDrag : l10n::ProfileEdit;
                    LocalWrappedText(l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& t) {
                        return t(l10n::ProfileSelected, {PreviewDistance(q.height), t(hint)});
                    }));
                    break;
                }
                if (st.sectionShown) {
                    const auto& cut=st.section;
                    ImGui::AlignTextToFramePadding();
                    l10n::ShowLine(l10n::SectionAt,{readout::Unit()});
                    ImGui::SameLine(0,6*k);
                    char station[64];
                    snprintf(station,sizeof station,"%s",settings_spec::FormatNum(readout::Length(sectionChain),2).c_str());
                    ImGui::SetNextItemWidth(70*k);
                    if (ImGui::InputText("##sectionAt",station,sizeof station,ImGuiInputTextFlags_CharsDecimal |
                            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
                        double typed;
                        if (settings_spec::ParseNumber(station,&typed)) st.sectionAt=std::clamp(readout::Metres(typed),0.0,length);
                    }
                    Tip(l10n::SectionAtTip);
                    const double step=readout::Metres(1);
                    ImGui::SameLine();
                    if (commands::Hit("profile previous station", ImGui::Button("-##section"))) st.sectionAt=std::clamp(sectionChain-step,0.0,length);
                    ImGui::SameLine();
                    if (commands::Hit("profile next station", ImGui::Button("+##section"))) st.sectionAt=std::clamp(sectionChain+step,0.0,length);
                    const ImVec2 at=ImGui::GetCursorScreenPos();
                    const ImVec2 size(std::floor(std::min(ImGui::GetContentRegionAvail().x,460*k)),std::floor(96*k));
                    ImGui::Dummy(size);
                    DrawSection(dl,cut,at,ImVec2(at.x+size.x,at.y+size.y));
                    // Beside the drawing when there is room. The drawer is short.
                    ImGui::SameLine(0,14*k);
                    const auto fits = [](const l10n::Line& line, float room) {
                        return line.font->CalcTextSizeA(ImGui::GetFontSize(),FLT_MAX,0,line.text.c_str()).x <= room;
                    };
                    const float room = ImGui::GetContentRegionAvail().x;
                    const bool beside = fits(SectionEdge(cut.left,true),room) && fits(SectionEdge(cut.right,false),room);
                    if (!beside) ImGui::NewLine();
                    ImGui::BeginGroup();
                    LocalWrappedText(SectionEdge(cut.left,true));
                    LocalWrappedText(SectionEdge(cut.right,false));
                    LocalWrappedText(l10n::Format(l10n::SectionCentre,ImGui::GetFont(),
                        {PreviewDistance(cut.line.y),PreviewDistance(cut.left.width+cut.right.width)}));
                    ImGui::EndGroup();
                    if (st.sectionReveal && !st.sectionDragging) {
                        ImGui::SetScrollHereY(1);
                        st.sectionReveal = false;
                    }
                }
            }
            EndSlip();
        }

        // ---- the CHECK panel: validation findings (validate.h) by severity; a click selects the sticks they name
        if (!st.focus && st.checkOpen) {
            Rule();
            const validate::Report* rep = in.validation;
            BeginSlip("##checks", std::floor(260 * k));
            if (!rep || rep->findings.empty()) LocalWrappedText(l10n::Format(rep ? l10n::CheckClean : l10n::CheckPending, ImGui::GetFont()));
            else {
                for (validate::Severity sev : {validate::Severity::Error, validate::Severity::Warning, validate::Severity::Advisory}) {
                    const size_t n = rep->Count(sev); if (!n) continue;
                    {
                        Font f(fBold, kSmall);
                        auto heading = sev == validate::Severity::Error ? l10n::CheckError :
                                       sev == validate::Severity::Warning ? l10n::CheckWarning : l10n::CheckAdvisory;
                        LocalWrappedText(l10n::Format(heading, ImGui::GetFont(), {std::to_string(n)}));
                    }
                    for (size_t i = 0; i < rep->findings.size(); i++) {
                        const validate::Finding& f = rep->findings[i];
                        if (f.severity != sev) continue;
                        ImGui::PushID(int(i));
                        const float wrap = ImGui::GetContentRegionAvail().x - 4 * k;
                        const ImVec2 at = ImGui::GetCursorScreenPos();
                        const auto line = l10n::Resolve(f.Display(), ImGui::GetFont());
                        ImGui::PushFont(line.font, 0);
                        const auto wrapped = WrappedText(line.text, wrap);
                        const bool pick = commands::Target("check show finding", ImGui::Selectable("##finding", false, 0, ImVec2(0, ImGui::CalcTextSize(wrapped.c_str()).y)));
                        if (f.hint.text[0]) Tip(f.hint);
                        ImGui::SetCursorScreenPos(at);
                        ImGui::TextUnformatted(wrapped.c_str());
                        ImGui::PopFont();
                        ImGui::PopID();
                        if (!pick || !in.design) continue;
                        auto found = selection::Resolve(*in.design, f.refs);            // those still in the design
                        found.erase(std::remove_if(found.begin(), found.end(), [&](const auto& q) { return (in.Locked(q.ref.area)) != 0; }), found.end());   // not a locked colour's (R2 #18)
                        if (found.empty()) continue;
                        std::vector<StickRef> refs; double sx = 0, sz = 0;
                        for (const auto& q : found) { refs.push_back(q.ref); sx += q.x; sz += q.z; }
                        st.multi = refs.size() >= 2 ? refs : std::vector<StickRef>();   // two or more: a multiple selection
                        st.RememberView();
                        st.cx = sx / double(found.size()); st.cz = sz / double(found.size()); st.follow = false;
                        stickEvent(MapEvent::Select, found.front().stake);
                        if (!st.events.empty()) st.events.back().refs = refs;
                    }
                }
            }
            EndSlip();
        }

        // ---- the SURVEY status slip: secondary site / stakeout / volume info kept off the HUD slip
        if (!st.focus && st.surveyOpen) {
            Rule();
            const float full = ImGui::GetContentRegionAvail().x, cw = CaptionWidth("Close");
            const ImVec2 top = ImGui::GetCursorScreenPos();
            { const auto title = l10n::Resolve(l10n::QtySurveyTitle, fBold);
              Font f(title.font, kCaps); ImGui::TextUnformatted(title.text); }
            const ImVec2 after = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(top.x + full - cw, top.y));
            if (commands::Hit("survey close", CaptionButton("Close##survey", ImVec2(cw, 0), false, kCaps, std::floor(24 * k)))) st.surveyOpen = false;
            ImGui::SetCursorScreenPos(ImVec2(top.x, std::max(after.y, top.y + 26 * k) + 2 * k));
            BeginSlip("##surveySlip", std::floor(260 * k));
            const auto& sv = in.survey;
            auto kv = [&](const char* label, const char* val, ImU32 col = kInk, ImFont* title = fBold, ImFont* value = fMonoBold) {
                { Font f(title, kCaps); ImGui::PushStyleColor(ImGuiCol_Text, kMuted); ImGui::TextUnformatted(l10n::Display(label).get()); ImGui::PopStyleColor(); }
                ImGui::SameLine(std::floor(140 * k));
                { Font f(value, kSmall); ImGui::PushStyleColor(ImGuiCol_Text, col); ImGui::TextUnformatted(l10n::Display(val).get()); ImGui::PopStyleColor(); }
            };
            auto note = [&](const char* s, ImU32 col = kMuted) {
                Font f(fLabel, kSmall);
                ImGui::PushStyleColor(ImGuiCol_Text, col);
                ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 4 * k);
                ImGui::TextUnformatted(l10n::Display(s).get());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            };
            if (!sv.valid) {
                note("Survey status is populated while in a site.");
            } else {
                char buf[160];
                if (sv.followState != 0) {
                    const bool on = sv.followState == 1;
                    const ImU32 fc = on && sv.followHolding ? IM_COL32(40, 120, 50, 255) : IM_COL32(190, 90, 20, 255);
                    if (on) {
                        auto line = l10n::Compose(fMonoBold, [&](l10n::Sentence& tr) {
                            if (sv.followWait > 0) return tr(l10n::UiTrackWait, {PreviewNumber(std::ceil(sv.followWait*10)/10, "%.1f")});
                            const char* mode = sv.followMode ? sv.followMode : sv.followHolding ? "FOLLOWING CURVES" : "SURFACE READY";
                            const auto* msg = l10n::FindCaption(mode);
                            if (!msg) tr.complete = false;
                            return tr(l10n::UiSurveyRoads, {msg ? tr(*msg) : std::string(mode), std::to_string(sv.followRoads),
                                                            tr.index || sv.followRoads == 1 ? "" : "s"});
                        });
                        kv("CURVES", line.text.c_str(), fc, fBold, line.font);
                    } else kv("CURVES", sv.followState == 2 ? "NOT IN EFFECT (needs stakeout from = sticks)" :
                        sv.followState == 3 ? "NOT IN EFFECT (not on this game build; see log)" :
                        "NOT IN EFFECT (no road has a bend yet)", fc);
                }
                if (!sv.worldMode.empty()) kv("WORLD OVERLAY", sv.worldMode.c_str(), sv.worldNoCam ? kRed : kInk);
                if (sv.egCapturing) {
                    auto progress = l10n::Format(l10n::UiSurveyCapture, fMonoBold, {PreviewNumber(sv.egProg * 100, "%.0f")});
                    kv("ORIGINAL GROUND", progress.text.c_str(), kRed, fBold, progress.font);
                } else if (sv.egCover >= 0) {
                    snprintf(buf, sizeof buf, "%.0fx%.0f %s  %.0f%%", readout::Length(sv.egW), readout::Length(sv.egD), readout::Unit(), sv.egCover * 100);
                    if (sv.egDate.empty()) kv("ORIGINAL GROUND", buf);
                    else {
                        const auto line = l10n::Format(l10n::UiSurveyCaptured, fMonoBold, {buf, sv.egDate});
                        kv("ORIGINAL GROUND", line.text.c_str(), kInk, fBold, line.font);
                    }
                } else if (sv.egLoading) kv("ORIGINAL GROUND", "reading...", kMuted);
                else kv("ORIGINAL GROUND", "not captured", kMuted);

                auto bendNote = [&](const l10n::Line& line, ImU32 ink = kMuted) {
                    PanelNote(line.text.c_str(), full, ink, line.font, true);
                };
                if (sv.bend || !sv.bendNote.empty()) {
                    Rule();
                    if (sv.bend) {
                        const ImU32 sc = sv.bendState == align::Ok ? IM_COL32(40, 120, 50, 255) : sv.bendState == align::Reduced ? IM_COL32(190, 110, 20, 255) : kRed;
                        kv("SELECTED BEND", sv.bendA.c_str(), sc);
                        if (!sv.bendB.empty()) {
                            auto curve = sv.bendB == l10n::SlipNoCurve.text[0] ? l10n::Format(l10n::SlipNoCurve, fMonoBold)
                                : l10n::Line{sv.bendB, fMonoBold};
                            kv("T / L", curve.text.c_str(), sc, fBold, curve.font);
                        }
                        if (!sv.bendBank.empty()) {
                            auto bankValue = SlipBankText(sv.bendBank);
                            kv("BANK", bankValue.text.c_str(), IM_COL32(190, 90, 20, 255), fBold, bankValue.font);
                            if (!sv.bendBankNote.empty()) bendNote(SlipBankDetail(sv.bendBankNote));
                            if (!sv.bendBankWarn.empty()) bendNote(SlipBankDetail(sv.bendBankWarn), IM_COL32(190, 90, 20, 255));
                        }
                    }
                    if (!sv.bendNote.empty()) bendNote(BendExplanation(sv.bendNote, fLabel));
                }

                if ((!in.independent && (sv.hasGameDiff || sv.features > 8 || sv.mostInFeature > 256)) || !sv.designErr.empty()) {
                    Rule();
                    if (!in.independent && sv.hasGameDiff) {
                        snprintf(buf, sizeof buf, "%.3f / %.3f", readout::Length(sv.gameHv), readout::Length(sv.modHv));
                        kv("GAME / MOD", buf, IM_COL32(120, 60, 160, 255));
                    }
                    if (!in.independent && (sv.features > 8 || sv.mostInFeature > 256)) {
                        auto limit = l10n::Format(l10n::UiSurveyLimit, fLabel, {std::to_string(sv.features), std::to_string(sv.mostInFeature)});
                        PanelNote(limit.text.c_str(), full, IM_COL32(190, 90, 20, 255), limit.font);
                    }
                    if (!sv.designErr.empty()) note(sv.designErr.c_str(), kRed);
                }

                if (sv.vol) {
                    using namespace l10n;
                    Rule();
                    auto volumeNote = [&](const l10n::Line& line) {
                        PanelNote(line.text.c_str(), ImGui::GetContentRegionAvail().x - 4 * k, kMuted, line.font);
                    };
                    auto row = [&](Message msg, const l10n::Line& line, ImU32 col = kInk) {
                        const auto title = Resolve(msg, fBold);
                        kv(title.text, line.text.c_str(), col, title.font, line.font);
                    };
                    if (!in.syncQuantities.empty()) volumeNote(QuantityStatusLine(in.syncQuantities));
                    const auto& unit = sv.volUnit;
                    const double sc = sv.volScale > 0 ? sv.volScale : 1.0;
                    auto amount = [&](double n) { return PreviewNumber(n * sc, "%.0f"); };
                    auto pair = [&](double cut, double fill) { return Format(QtyPair, fMonoBold, {amount(cut), amount(fill), unit}); };
                    if (sv.vol == 1)
                        row(QtyVolumes, Format(QtyMeasuring, fMonoBold, {PreviewNumber(sv.volProg * 100, "%.0f")}), kRed);
                    row(QtyOriginalCut, {amount(sv.origCut) + " " + unit, fMonoBold}, kRed);
                    row(QtyOriginalFill, {amount(sv.origFill) + " " + unit, fMonoBold}, IM_COL32(40, 80, 160, 255));
                    const double net = sv.origCut - sv.origFill;
                    row(QtyOriginalNet, Compose(fMonoBold, [&](Sentence& t) {
                        const auto value = PreviewNumber(net * sc, "%+.0f");
                        if (std::fabs(net) <= 0.5) return value + " " + unit;
                        return t(QtyNetValue, {value, unit, t(net > 0 ? QtySpare : QtyShort)});
                    }));
                    if (sv.vol == 2) {
                        row(QtyRemaining, pair(sv.remCut, sv.remFill));
                        row(QtyComplete, Format(QtyWithin, fMonoBold, {PreviewNumber(sv.completePct, "%.1f")}));
                    }
                    if (sv.volFeatOn && !sv.volFeat.empty()) {
                        const auto line = pair(sv.fcut, sv.ffill);
                        kv(sv.volFeat.c_str(), line.text.c_str(), kInk, fBold, line.font);
                    }
                    VolumeCoverageNotes(sv.originalCoverage, sv.currentCoverage, sv.slopeReach, true, volumeNote);
                    if (sv.volStale) volumeNote(Format(QtySurveyStale, fLabel));
                }
            }
            EndSlip();
        }

        // ---- the HOW TO SHARE slip: plain steps for sending a design and planting one
        if (!st.focus && st.helpOpen) {
            Rule();
            const float full = ImGui::GetContentRegionAvail().x, cw = BarWidth(l10n::FileClose);
            const ImVec2 top = ImGui::GetCursorScreenPos();
            { Font f(fBold, kCaps); LocalPopupText(l10n::FileHelpTitle); }
            const ImVec2 after = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(top.x + full - cw, top.y));
            if (commands::Hit("help close", SlipButton("Close##help", l10n::FileClose, cw, false, std::floor(24 * k)))) st.helpOpen = false;
            ImGui::SetCursorScreenPos(ImVec2(top.x, std::max(after.y, top.y + 26 * k) + 2 * k));
            BeginSlip("##howto", std::floor(230 * k));
            for (const auto& step : ShareSteps(in)) {
                if (step.style == ShareStep::Space) { ImGui::Dummy(ImVec2(1, 4 * k)); continue; }
                Font f(step.line.font, kSmall);
                if (step.style == ShareStep::Muted) ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
                ImGui::TextUnformatted(WrappedText(step.line.text.c_str(), ImGui::GetContentRegionAvail().x - 4 * k).c_str());
                if (step.style == ShareStep::Muted) ImGui::PopStyleColor();
            }
            EndSlip();
            if (!st.importOpen && !st.keysOpen) Rule();
        }

        // ---- the KEYBINDS & MAP CONTROLS slip: every configurable shortcut and map mouse / keyboard control
        if (!st.focus && st.keysOpen) {
            Rule();
            const float full = ImGui::GetContentRegionAvail().x, cw = CaptionWidth("Close");
            const ImVec2 top = ImGui::GetCursorScreenPos();
            { Font f(fBold, kCaps); ImGui::TextUnformatted(l10n::Display("KEYBINDS & MAP CONTROLS").get()); }
            const ImVec2 after = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(top.x + full - cw, top.y));
            if (commands::Hit("keys close", CaptionButton("Close##keys", ImVec2(cw, 0), false, kCaps, std::floor(24 * k)))) st.keysOpen = false;
            ImGui::SetCursorScreenPos(ImVec2(top.x, std::max(after.y, top.y + 26 * k) + 2 * k));
            if (!st.keyEditor.setting.empty()) {
                BeginSlip("##bindingEditor", std::floor(390 * k));
                DrawBindingEditor(st, in);
                EndSlip();
            } else if (st.controlsOpen) {
                if (MapButton("Key reference##backToKeys",ImVec2(0,0),false,kCaps,std::floor(24*k))) st.controlsOpen = false;
                CaptionNote("Choose a column to assign. For pointer actions, aim at the desired row before pressing.");
                Controls(st,in);
            } else {
                if (MapButton("Controls & bindings##allControls",ImVec2(0,0),false,kCaps,std::floor(24*k))) {
                    OpenControls(st);
                }
                BeginSlip("##keybinds", std::floor(260 * k));
                CaptionNote("Ctrl+click toggles points. Shift+drag a box left to add or right to replace. Ctrl always adds a box. In Properties, +/- shifts points together. Set all gives them one height.");
                if (in.independent) {
                    CaptionNote("Snap an end to a road segment or interior point. Finish and choose T fork or Via in Properties.");
                    CaptionNote("Place a road end on a pad. Select any point on either, then choose Join in Properties.");
                }
                DrawKeyReference(in, &st);
                Rule();
                CaptionNote("Numpad keys need Num Lock on. Use Controls & bindings for additional map and height controls.");
                EndSlip();
            }
            if (!st.importOpen) Rule();
        }

        if (!st.keysOpen) { st.keyEditor = {}; st.controlsOpen = false; }

        if (!st.bakeError.empty() && !st.focus) {
            const auto error = l10n::bake_text::Preview(st.bakeError, fLabel, st.bakeNameBytes);
            PanelNote(error.text.c_str(),ImGui::GetContentRegionAvail().x,kRed,error.font,true);
            if (st.bakeSpacingPairs && st.bakeFault.size()>2)
                l10n::ShowLine(l10n::UiBakeConflicts,{std::to_string(st.bakeFault.size()/2)},true);
            if (!st.bakeFault.empty()) {
                if (commands::Hit("bake show fault", CaptionButton("Show on map##bakeFault",ImVec2(0,0),false))) {
                    st.RememberView();
                    st.fitBake=true;
                }
                ImGui::SameLine();
            }
            if (commands::Hit("bake dismiss fault", CaptionButton("Dismiss##bakeError",ImVec2(0,0),false))) st.ClearBakeFault();
        }
        if (st.gameBake && !st.focus) {
            Rule();
            const auto& copy = *st.gameBake;
            const int colour = copy.guestBake ? copy.guestColour : in.padDestination;
            const bool ready = copy.guestBake ? in.guestBake && in.fromSticks && colour >= 0 && colour < 8 : (copy.nativeBake ? in.Access().EditGameStakes() : in.canSwitchSource)
                && in.fromSticks && colour >= 0 && colour < 8 && (!copy.autoDivide || !copy.parts.empty());
            if (ready && !copy.parts.empty() && colour!=copy.parts.front().colour) {
                ImGui::TextWrapped("%s", l10n::Display("Empty colours changed. Cancel and preview again.").get());
            } else if (ready) {
                if (!copy.parts.empty()) {
                    l10n::ShowLine(l10n::UiBakeParts, {copy.name, std::to_string(copy.pts.size())}, true);
                    std::string order;
                    size_t start=0;
                    for (const auto& part : copy.parts) {
                        if (start) order+="  >  ";
                        order+=std::string(stake::kStickCol[part.colour])+" ("+std::to_string(part.end-start)+")";
                        start=part.end;
                    }
                    ImGui::TextWrapped("%s",order.c_str());
                } else LocalWrappedText(l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& tr) {
                    return tr(l10n::UiBakeOne, {copy.name, stake::kStickCol[colour], std::to_string(copy.pts.size()),
                                               tr(copy.road ? l10n::LegendRoad : l10n::LegendPad)});
                }));
                if (copy.nativeBake && in.design && copy.stake < in.design->f.size() &&
                    in.design->f[copy.stake].area == copy.area) {
                    const auto span = copy.roadSection ? selection::Resolve(*in.design, copy.refs)
                                                       : std::vector<selection::Found>{};
                    const auto widths = span.size() >= 2
                        ? RoadWidthNote(in, copy.stake, span.front().point, span.back().point)
                        : RoadWidthNote(in, copy.stake);
                    if (!widths.text.empty()) LocalWrappedText(widths);
                }
                if (copy.kind==MapEvent::PreviewGameBake && copy.elementId && !copy.nativeBake && copy.roadStagePreview)
                    ImGui::TextUnformatted(l10n::Display(copy.rough?"Rough road • two-edge pads":"Finished road").get());
                if (!copy.replaced.empty()) {
                    std::string old;
                    for (size_t i=0;i<copy.replaced.size();++i)
                        if (!i || copy.replaced[i].colour!=copy.replaced[i-1].colour)
                            old+=(old.empty() ? "" : ", ")+std::string(stake::kStickCol[copy.replaced[i].colour]);
                    l10n::ShowLine(l10n::UiBakeReplaces,{old,std::to_string(copy.replaced.size())},true);
                }
                if (copy.endExtension>0) {
                    l10n::ShowLine(copy.insetEnds ? l10n::UiBakeInset : l10n::UiBakeEnds,{PreviewDistance(copy.endExtension)},true);
                    if (in.independent && copy.canAdjustEnds && commands::Hit("bake adjust ends",
                        CaptionButton(copy.longerEnds ? "Shorter overlap" : "Longer overlap",ImVec2(0,0),false))) {
                        MapEvent e{MapEvent::PreviewGameBake};
                        e.elementId=copy.elementId; e.roadSection=copy.roadSection; e.refs=copy.refs;
                        e.autoDivide=copy.autoDivide;
                        e.longerEnds=!copy.longerEnds;
                        st.events.push_back(std::move(e));
                        st.bakeArmAt=ImGui::GetTime()+.6;
                    }
                }
                if (!copy.warning.empty()) {
                    const auto advice = l10n::bake_text::Preview(copy.warning, fLabel);
                    PanelNote(advice.text.c_str(),ImGui::GetContentRegionAvail().x,kInk,advice.font,true);
                }
                if (!copy.road) PanelNote("Shading estimates game coverage. Check the grade grid after planting before using Hold Grade.",ImGui::GetContentRegionAvail().x);
                if (copy.guestBake || copy.projectPlayer > 0) PanelNote("Get host approval for all listed colours. Keep the map open until baking finishes.",ImGui::GetContentRegionAvail().x);
                PanelNote("Confirm bake plants these stakes in the empty colour. Your design stays unchanged. Then select that colour for Hold Grade.",ImGui::GetContentRegionAvail().x);
                if (!st.edit && !copy.guestBake) PanelNote("You are in View. Switch to Edit, then confirm the bake.",ImGui::GetContentRegionAvail().x);
                else if (in.independent) PanelNote("Confirm to switch to Game stakes and plant.",ImGui::GetContentRegionAvail().x);
                if (!st.edit && !copy.guestBake) {
                    if (commands::Hit("bake switch edit", CaptionButton("Switch to Edit##editGameBake", ImVec2(0,0), false, kCaps, std::floor(24*k)))) {
                        st.pen.returnToEdit = false; PenEnd(st.pen); st.edit = true;
                        st.bakeArmAt = ImGui::GetTime() + .6;   // Confirm takes this spot: a double-click must not plant
                    }
                } else {
                    char confirm[64];
                    snprintf(confirm,sizeof confirm,"Confirm bake##confirmGameBake%d",colour);
                    ImGui::BeginDisabled(ImGui::GetTime() < st.bakeArmAt);
                    if (commands::Target("bake confirm colour", MapButton(confirm, ImVec2(0,0), false, kCaps, std::floor(24*k)))) {
                        MapEvent e{MapEvent::ConfirmGameBake};
                        e.area = colour;
                        e.elementId = copy.elementId;
                        st.events.push_back(e);
                    }
                    ImGui::EndDisabled();
                }
                ImGui::SameLine();
            } else if (colour == -1) ImGui::TextWrapped("%s", l10n::Display("No empty, unlocked game colour. All eight are occupied or locked.").get());
            else ImGui::TextWrapped("%s", l10n::Display(in.independent ? "Checking the game's stake colours..." : "Waiting for live game stakes.").get());
            if (commands::Hit("bake cancel", CaptionButton("Cancel##cancelGameBake", ImVec2(0,0), false, kCaps, std::floor(24*k)))) {
                if (!in.independent && !copy.nativeBake) st.events.push_back(MapEvent{MapEvent::SwitchSource});
                st.gameBake.reset();
                st.fitBake=false;
            }
            Rule();
        }

        if (!st.focus && st.vehiclesOpen) { Rule(); DrawVehiclePanel(st, in); }
        DrawSavedRoadsPanel(st, in);

        // ---- the IMPORT panel: the files in the import (or share) folder, newest first, each with PLANT; the last 7 days unless
        // ALL FILES. Indices (PLANT's stake, importArmed) are into the full list.
        if (!st.focus && st.importOpen) {
            Rule();
            const bool guestProjects = in.independent && in.isMultiplayer && in.syncPlayer > 0;
            const bool privateOnly = guestProjects && st.importRecovery && in.sharing.active;
            const float full = ImGui::GetContentRegionAvail().x;
            const int total = in.imports ? int(in.imports->size()) : 0;
            int recent = 0;
            for (int i = 0; i < total; i++) if (Recent((*in.imports)[i], in.now)) recent++;
            const ImVec2 top = ImGui::GetCursorScreenPos();
            const char* heading = st.importRecovery ? "PROJECT RECOVERY" : st.importFromShare ? "EXPORTED DESIGNS (SHARE FOLDER)" : "DESIGNS IN THE IMPORT FOLDER";
            float titleW = 0;
            { auto c = l10n::Caption(heading, fBold); heading = c.text; Font f(c.font, kCaps); titleW = ImGui::CalcTextSize(heading).x; ImGui::TextUnformatted(heading); }
            const float h = std::floor(24 * k), gapX = 5 * k;
            if (in.independent) {
                if (titleW + CaptionWidth("Recovery") + 16 * k < full) ImGui::SameLine(0, 10 * k);
                if (CaptionButton("Recovery##impsrc2", ImVec2(0, 0), st.importRecovery, kCaps, h) && !st.importRecovery) {
                    st.importRecovery = true; st.importFromShare = false;
                    MapEvent e{MapEvent::ImportScan}; e.area = 2; st.events.push_back(e);
                }
                Tip(guestProjects ? l10n::UiGuestRecoveryHint : l10n::UiRecoveryHint);
                titleW = full;
            }
            const ImVec2 after = ImGui::GetCursorScreenPos();
            const bool showFilter = total > 0 && recent < total;
            char all[48] = ""; if (showFilter) snprintf(all, sizeof all, "All files (%d)##impall", total);
            const float wImp = CaptionWidth("Import folder"), wShr = CaptionWidth("Share folder");
            const auto allCaption = l10n::Format(l10n::UiImportAll, fBold, {std::to_string(total)});
            const float w7 = showFilter ? CaptionWidth("Last 7 days") : 0, wAll = showFilter ? CaptionWidth(all, kCaps, {allCaption.text.c_str(), allCaption.font}) : 0;
            const float wRef = CaptionWidth("Refresh"), wOpen = CaptionWidth("Open folder"), wCls = CaptionWidth("Close");
            const float filterW = showFilter ? (w7 + gapX + wAll + gapX) : 0;
            const float ctrlW = wImp + gapX + wShr + gapX + filterW + wRef + gapX + wOpen + gapX + wCls;
            if (titleW + 12 * k + ctrlW <= full)
                ImGui::SetCursorScreenPos(ImVec2(top.x + full - ctrlW, top.y));
            else
                ImGui::SetCursorScreenPos(ImVec2(top.x, after.y + 2 * k));
            if (commands::Hit("import local", CaptionButton("Import folder##impsrc0", ImVec2(wImp, 0), st.ImportSource() == 0, kCaps, h)) && st.ImportSource() != 0) {
                st.importRecovery = false; st.importFromShare = false; MapEvent e{MapEvent::ImportScan}; e.area = 0; st.events.push_back(e);
            }
            Tip(in.independent ? "List .sdpoints, .dtdesign and .sticks.csv files." : "List .dtdesign and .sticks.csv files in the import folder (designs from other players).");
            ImGui::SameLine(0, gapX);
            if (commands::Hit("import share", CaptionButton("Share folder##impsrc1", ImVec2(wShr, 0), st.importFromShare, kCaps, h)) && !st.importFromShare) {
                st.importRecovery = false; st.importFromShare = true; MapEvent e{MapEvent::ImportScan}; e.area = 1; st.events.push_back(e);
            }
            Tip("List your own exported designs in the share folder.");
            if (showFilter) {
                ImGui::SameLine(0, gapX);
                if (commands::Hit("import recent", CaptionButton("Last 7 days##imp7", ImVec2(w7, 0), !st.importAll, kCaps, h))) st.importAll = false;
                Tip("List only the files saved in the last 7 days.");
                ImGui::SameLine(0, gapX);
                if (commands::Hit("import all", CaptionButton(all, ImVec2(wAll, 0), st.importAll, kCaps, h, {allCaption.text.c_str(), allCaption.font}))) st.importAll = true;
                Tip("List every file in this folder, newest first.");
            }
            ImGui::SameLine(0, gapX);
            if (commands::Hit("import refresh", CaptionButton("Refresh##impref", ImVec2(wRef, 0), false, kCaps, h))) {
                MapEvent e{MapEvent::ImportScan}; e.area = st.ImportSource(); st.events.push_back(e);
            }
            Tip("Rescan this folder for new or updated design files.");
            ImGui::SameLine(0, gapX);
            if (commands::Hit("import folder", CaptionButton("Open folder##impdir", ImVec2(wOpen, 0), false, kCaps, h))) {
                MapEvent e{MapEvent::ImportFolder}; e.area = st.ImportSource(); st.events.push_back(e);
            }
            Tip(st.importRecovery ? "Open the site folder in Explorer." : st.importFromShare ? "Open the share folder in Explorer." : "Open the import folder in Explorer.");
            ImGui::SameLine(0, gapX);
            if (commands::Hit("import close", CaptionButton("Close##impcls", ImVec2(wCls, 0), false, kCaps, h))) st.importOpen = false;
            const ImVec2 afterCtrl = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(top.x, std::max(after.y, afterCtrl.y) + 2 * k));
            if (privateOnly) FileNote(l10n::UiCopyPrivate,full);
            else if (guestProjects && st.importRecovery) FileNote(l10n::UiGuestRecoveryHint,full);
            else if (st.importRecovery) CaptionNote("Review drafts and archived projects for this site. Add imports a copy.");
            else if (in.isMultiplayer && st.importFromShare) FileNote(l10n::CrewFolder,full);
            if (!st.edit) PanelNote("Choose Edit to import, copy or plant points.",full);
            if (in.canConvert) DrawStakeConvert(st, in, full);
            const bool showAll = st.importAll || recent == total;
            if (total == 0) {
                if (guestProjects && st.importRecovery) FileNote(l10n::UiGuestRecoveryNone,full);
                else if (st.importRecovery) CaptionNote("No drafts or archives found for this site.");
                else if (st.importFromShare)
                    l10n::ShowLine(l10n::UiImportEmpty, {ShortcutSuffix(in, "export design")}, true);
                else CaptionNote(in.independent ? "Put a .sdpoints, .dtdesign or .sticks.csv file in the import folder and press Refresh."
                        : "None yet. Put a .dtdesign file in the import folder (OPEN FOLDER opens it; another player finds theirs in their share folder), then press REFRESH.");
            } else if (!showAll && recent == 0) {
                LocalWrappedText(l10n::Compose(fLabel, [&](l10n::Sentence& t) {
                    return t(l10n::UiImportOlder, {std::to_string(total), total == 1 || t.index ? "" : "s"});
                }));
            } else {
                BeginSlip("##imports", std::floor(4.5f * 52 * k));
                const float rw = ImGui::GetContentRegionAvail().x;
                for (int i = 0; i < total; i++) {
                    const ImportItem& it = (*in.imports)[i];
                    if (!showAll && !Recent(it, in.now)) continue;
                    ImGui::PushID(i);
                    const bool armed = in.importArmed == i;
                    const char* lab = in.independent ? (armed ? "Sure? add" : "Add") : (armed ? "Sure? plant" : "Plant");
                    const float bw = CaptionWidth("Sure? plant");
                    const ImVec2 row = ImGui::GetCursorScreenPos();
                    {
                        Font f(fMonoBold, kSmall);
                        if (st.importRecovery) ImGui::TextUnformatted(l10n::Display(it.file.c_str()).get());
                        else ImGui::TextUnformatted(it.file.c_str());
                        if (!it.date.empty()) {
                            ImGui::SameLine(0, 10 * k);
                            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kMuted)); ImGui::TextUnformatted(it.date.c_str()); ImGui::PopStyleColor();
                        }
                        ImGui::SameLine(0, 10 * k);
                        const ImU32 c = it.verdict == 1 ? IM_COL32(40, 120, 50, 255) : it.verdict == 0 ? kMuted : kRed;
                        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(c));
                        if (it.terrainDifference)
                            l10n::ShowLine(it.terrainDifference == 1 ? l10n::UiImportDifferent : l10n::UiImportUnsure,
                                           {PreviewNumber(readout::Length(it.median), "%.1f"), readout::Unit()});
                        else ImGui::TextUnformatted(l10n::Display(it.fit.c_str()).get());
                        ImGui::PopStyleColor();
                    }
                    const auto summary = ImportSummary(it, fLabel);
                    PanelNote(summary.text.c_str(), rw - bw - 12 * k, kMuted, summary.font, true);
                    if (armed && it.previewCount) {
                        auto preview = l10n::Format(in.independent ? l10n::UiImportProjectCount : l10n::UiImportStakeCount,
                            fLabel, {std::to_string(it.previewCount), std::to_string(it.previewOther)});
                        PanelNote(preview.text.c_str(), rw - bw - 12 * k, kInk, preview.font, true);
                    }
                    if (it.padMaxEdge >= 0 && it.padMaxEdge != in.settings.padMaxEdgeM) {
                        char diff[120];
                        l10n::ShowLine(l10n::UiImportPadEdge, {PreviewNumber(readout::Length(in.settings.padMaxEdgeM), "%.4g"),
                            readout::Unit(), PreviewNumber(readout::Length(it.padMaxEdge), "%.4g"), readout::Unit()}, true);
                        if (commands::Hit("import apply all pads", CaptionButton("Apply to all pads", ImVec2(0, 0), false, kCaps, std::floor(26 * k)))) {
                            MapEvent e{MapEvent::Setting};
                            e.name = "pad max edge m";
                            snprintf(diff, sizeof diff, "%.17g", it.padMaxEdge);
                            e.value = diff;
                            st.events.push_back(e);
                        }
                        Tip("Save the file's pad max edge for all pads. Import keeps your setting. Undo does not change settings.");
                    }
                    const ImVec2 below = ImGui::GetCursorScreenPos();
                    ImGui::SetCursorScreenPos(ImVec2(row.x + rw - bw, row.y + 2 * k));
                    ImGui::BeginDisabled(!st.edit || privateOnly || it.verdict < 0);
                    if (commands::Target("import selected file", MapButton(lab, ImVec2(bw, 0), armed, kCaps, std::floor(26 * k)))) { MapEvent e{MapEvent::Import}; e.stake = size_t(i); st.events.push_back(e); }
                    ImGui::EndDisabled();
                    if (!in.independent && it.verdict != 2) {
                        auto line = l10n::Format(l10n::UiImportPlantTip, fLabel, {undo});
                        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) TipNow(line.text.c_str(), false, line.font);
                    } else Tip(in.independent ? "Append as new S&D elements. Click again within 10 seconds to confirm. Undo removes all added points." : "This file was made on other terrain: its sticks will not sit right here. Press twice to plant anyway.");
                    ImGui::SetCursorScreenPos(ImVec2(row.x, std::max(below.y, row.y + 30 * k) + 4 * k));
                    ImGui::Dummy(ImVec2(1, 0));
                    ImGui::PopID();
                }
                EndSlip();
                if (!showAll) {
                    const auto hidden = l10n::Compose(fLabel,[&](l10n::Sentence& tr) {
                        return tr(l10n::PropOlder,{std::to_string(total-recent),tr.index || total-recent == 1 ? "" : "s"});
                    });
                    PanelNote(hidden.text.c_str(),ImGui::GetContentRegionAvail().x,kMuted,hidden.font,true);
                }
            }
            Rule();
        }

        // ---- the canvas and its input
        const float minFoot = std::floor((st.full ? 72.0f : 64.0f) * k) + (st.focus ? 0.0f : st.lastBottomBarH);
        const float foot = st.lastFootH > minFoot ? std::min(st.lastFootH, std::max(minFoot, disp.y * 0.30f)) : minFoot;
        const ImVec2 a = ImGui::GetCursorScreenPos(), avail = ImGui::GetContentRegionAvail();
        const ImVec2 size(std::max(avail.x, 100 * k), std::max(avail.y - foot, 100 * k)), b(a.x + size.x, a.y + size.y);
        st.canvasMin = a; st.canvasMax = b;
        ImGui::BeginDisabled(recording);
        ImGui::InvisibleButton("##canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        const bool hov = !recording && ImGui::IsItemHovered(), active = !recording && ImGui::IsItemActive();
        const bool aim = hotkeys && hov && !active && !io.MouseDown[0] && !io.MouseDown[1] && !io.MouseDown[2];
        const bool addPick = aim && commands::Take("map add selection");
        const bool markPick = aim && commands::Take("map ramp mark");
        const bool primary = aim && commands::Take("map primary");
        const bool secondary = aim && commands::Take("map secondary");
        const bool middle = aim && commands::Take("map middle");
        bool released = primary || secondary || middle || markPick || addPick || (!recording && ImGui::IsItemDeactivated());
        ImGui::EndDisabled();
        const ImVec2 mid(a.x + size.x * 0.5f, a.y + size.y * 0.5f), mouse = io.MousePos;
        const double minPpm = 0.1, maxPpm = 80 * k;

        const Box all = Bounds(in.design, in.roadHalf);
        if (!(st.ppm > 0)) st.ppm = size.x / 80.0;
        const bool firstView = !st.placed;
        if (!st.placed) {                                  // the first sight: the player, else the design
            if (in.have) { st.cx = in.px; st.cz = in.pz; st.follow = true; st.placed = true; }
            else if (all.Ok()) { fit = true; st.placed = true; }
        }
        if (fit && all.Ok()) {
            const double x = (all.x0 + all.x1) * 0.5, z = (all.z0 + all.z1) * 0.5;
            const double scale = std::clamp(0.85 * std::min(size.x / std::max(all.x1 - all.x0, 5.0),
                                                            size.y / std::max(all.z1 - all.z0, 5.0)), minPpm, maxPpm);
            if (!firstView && (st.follow || st.cx != x || st.cz != z || st.ppm != scale)) st.RememberView();
            st.follow = false; st.cx = x; st.cz = z; st.ppm = scale;
        }
        if (std::exchange(st.fitBake,false) && (st.gameBake ? !st.gameBake->pts.empty() : !st.bakeFault.empty())) {
            Box box;
            auto extend = [&](const auto& q) {
                box.x0=std::min(box.x0,q.x); box.x1=std::max(box.x1,q.x);
                box.z0=std::min(box.z0,q.z); box.z1=std::max(box.z1,q.z);
            };
            if (st.gameBake) for (const auto& q : st.gameBake->pts) extend(q);
            else for (const auto& q : st.bakeFault) extend(q);
            st.follow=false;
            st.cx=(box.x0+box.x1)*.5; st.cz=(box.z0+box.z1)*.5;
            st.ppm=.68*std::min(size.x/std::max(8.,box.x1-box.x0),size.y/std::max(8.,box.z1-box.z0));
        }
        if (st.follow && in.have) { st.cx = in.px; st.cz = in.pz; }
        st.ppm = std::clamp(st.ppm, minPpm, maxPpm);
        // ---- bank diagram resize (top-left corner, left edge, top edge; double-click resets to default)
        const float bankLift = st.tint && st.shade != ShadeClassic ? std::floor(56 * k) : 0.0f;
        ImVec2 bankO{}, bankE{};
        bool onBank = false;
        int bankEdge = 0;
        st.bankRect = {};
        const bool bankOnMap = !st.focus && st.bankPanel && !st.BankInProfile();
        if (!bankOnMap) { st.bankMoving = false; st.bankResize = 0; }
        if (bankOnMap) {
            // Default dock leaves a column for Properties. A hand-placed diagram
            // keeps its position across selections, clamped to the current canvas.
            ImVec2 bankAnchor;
            auto layoutBank = [&]() {
                ImVec2 dock = b;
                if (!st.bankFloating && (hasSel || !st.multi.empty()) && size.x >= 440*k &&
                    (size.x >= 600*k || size.y < 165*k + bankLift + (st.bankH > 0 ? std::max(st.bankH,140*k) : 192*k)))
                    dock.x -= 288*k;
                BankPanelBox(a,dock,bankLift,&bankO,&bankE,st.bankW,st.bankH);
                if (st.bankFloating) {
                    const float dx = std::clamp(st.bankOffset.x,std::min(0.f,a.x+10*k-bankO.x),0.f);
                    const float dy = std::clamp(st.bankOffset.y,std::min(0.f,a.y+10*k-bankO.y),0.f);
                    bankO.x += dx; bankE.x += dx;
                    bankO.y += dy; bankE.y += dy;
                }
                bankAnchor = {bankE.x-b.x+10*k,bankE.y-b.y+10*k+bankLift};
                if (st.bankFolded) bankE.y = bankO.y + 29*k;
            };
            if (hotkeys && commands::Take("bank fold")) st.bankFolded = !st.bankFolded;
            if (hotkeys && commands::Take("bank dock")) st.bankFloating = false;
            if (hotkeys && commands::Take("bank reset size")) st.bankW = st.bankH = 0;
            layoutBank();
            onBank = Inside(mouse, bankO, bankE);
            const bool free = hov && !st.drag.on && !st.all.on && !st.box.on && !st.panning && !st.panelDrag;
            const bool fold = free && onBank && mouse.x >= bankE.x-64*k && mouse.y <= bankO.y+27*k;
            bankEdge = free && !fold && !st.bankFolded ? BankPanelEdge(mouse, bankO, bankE) : 0;
            if (st.bankMoving) {
                onBank = true;
                if (!ImGui::IsMouseDown(0) || ImGui::IsMouseClicked(1) || cancelPressed) st.bankMoving = false;
                else if (ImGui::IsMouseDragging(0)) {
                    st.bankFloating = true;
                    st.bankOffset = ImVec2(st.bankStartOffset.x+mouse.x-st.bankStartMouse.x,
                                           st.bankStartOffset.y+mouse.y-st.bankStartMouse.y);
                    layoutBank();
                }
            } else if (st.bankResize) {
                if (!ImGui::IsMouseDown(0) || ImGui::IsMouseClicked(1) || cancelPressed) {
                    st.bankResize = 0;
                } else {
                    if (st.bankResize & 1) st.bankW = std::max(1.0f, st.bankStartW + (st.bankStartMouse.x - mouse.x));
                    if (st.bankResize & 2) st.bankH = std::max(1.0f, st.bankStartH + (st.bankStartMouse.y - mouse.y));
                    layoutBank();
                    if (st.bankResize & 1) st.bankW = bankE.x - bankO.x;
                    if (st.bankResize & 2) st.bankH = bankE.y - bankO.y;
                    onBank = true;
                }
            } else if (bankEdge) {
                if (ImGui::IsMouseDoubleClicked(0)) {
                    st.bankW = st.bankH = 0;
                    layoutBank();
                } else if (ImGui::IsMouseClicked(0)) {
                    st.bankResize = bankEdge;
                    st.bankStartW = bankE.x - bankO.x; st.bankStartH = bankE.y - bankO.y;
                    st.bankStartMouse = mouse;
                    if (st.bankResize & 1) st.bankW = st.bankStartW;
                    if (st.bankResize & 2) st.bankH = st.bankStartH;
                    onBank = true;
                }
            } else if (fold) {
                if (ImGui::IsMouseClicked(0)) { st.bankFolded = !st.bankFolded; layoutBank(); }
            } else if (free && onBank && mouse.y < bankO.y+28*k) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
                if (ImGui::IsMouseDoubleClicked(0)) {
                    st.bankFloating = false;
                    layoutBank();
                } else if (ImGui::IsMouseClicked(0)) {
                    st.bankMoving = true;
                    st.bankStartMouse = mouse;
                    st.bankStartOffset = bankAnchor;
                }
            }
            st.bankRect = {bankO.x,bankO.y,bankE.x,bankE.y};
            const int visEdge = st.bankResize ? st.bankResize : bankEdge;
            if (visEdge == 3) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
            else if (visEdge == 1) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            else if (visEdge == 2) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
            if (bankEdge && !st.bankResize && !st.bankMoving) TipNow("Drag an edge to resize. Double-click to reset the size.");
        } else {
            st.bankResize = 0;
            st.bankMoving = false;
        }
        const auto& bounds = st.legendBounds;
        const auto step = [&](const char* up, const char* down) {
            return !hotkeys ? 0 : commands::Take(up) ? 1 : commands::Take(down) ? -1 : 0;
        };
        const int zoomStep = step("map zoom in","map zoom out");
        const int turnStep = step("vehicle turn right","vehicle turn left");
        const int pageStep = step("map legend next","map legend previous");
        if (pageStep && pages) { st.legendPage = (st.legendPage + (pageStep>0 ? 1 : pages-1)) % pages; st.legend.clear(); }
        if (hotkeys && commands::Take("map legend fold")) st.legendFolded = !st.legendFolded;
        const int dxView = step("map pan east","map pan west"), dzView = step("map pan south","map pan north");
        if (dxView || dzView) {
            st.RememberView(); st.follow = false;
            st.cx += 80*k*dxView/st.ppm; st.cz += 80*k*dzView/st.ppm;
        }
        if (hov && !onBank && pages > 1 && !st.legendFolded && io.MouseWheel != 0 &&
            mouse.x >= bounds.x && mouse.x < bounds.z && mouse.y >= bounds.y && mouse.y < bounds.w) {
            st.legendPage = (st.legendPage + (io.MouseWheel < 0 ? 1 : pages - 1)) % pages;
            st.legend.clear();
        } else if (st.vehicle && (turnStep || (hov && !onBank && !st.bankResize && io.MouseWheel != 0 && io.KeyCtrl))) {   // VEHICLE: Ctrl+wheel turns it, 15 degrees a notch
            const double base = std::isfinite(st.vAngle) ? st.vAngle : st.vShown;
            st.vAngle = std::remainder(base + double(turnStep ? turnStep : io.MouseWheel) * turn::kPi / 12, 2 * turn::kPi);
        } else if (zoomStep || (hov && !onBank && !st.bankResize && io.MouseWheel != 0)) {            // zoom about the cursor
            const ImVec2 anchor = zoomStep && !hov ? mid : mouse;
            const double wx = st.cx + (anchor.x - mid.x) / st.ppm, wz = st.cz + (anchor.y - mid.y) / st.ppm;
            const double scale = std::clamp(st.ppm * std::pow(1.2, double(zoomStep ? zoomStep : io.MouseWheel)), minPpm, maxPpm);
            if (scale != st.ppm || st.follow) {
                if (ImGui::GetTime() - st.lastZoom > 0.35) st.RememberView();
                st.lastZoom = ImGui::GetTime();
            }
            st.ppm = scale;
            st.cx = wx - (anchor.x - mid.x) / st.ppm; st.cz = wz - (anchor.y - mid.y) / st.ppm;
            st.follow = false;
        }
        // View only: a free symbol follows a deliberate left drag. Keep right and middle
        // pan, pinned views, edit tools and manual rotation independent of steering.
        if (!active) st.panning = false;
        const bool steer = active && st.vehicle && !st.edit && !st.vPinned && !std::isfinite(st.vAngle) &&
            !st.ruler.Active() && !st.pen.kind && !st.bankResize && !onBank && !st.panning &&
            io.MouseDown[0] && !io.MouseDown[1] && !io.MouseDown[2] && !io.KeyCtrl && !io.KeyAlt && !io.KeyShift;
        if (!steer) st.vSteering = false;
        else if (ImGui::IsMouseClicked(0)) { st.vSteering = true; st.vSteerFrom = mouse; }
        if (st.vSteering && hov) {
            const float dx = mouse.x - st.vSteerFrom.x, dz = mouse.y - st.vSteerFrom.y;
            if (dx * dx + dz * dz > 16 * k * k) {
                st.vFree = std::atan2(double(dz), double(dx)) - (st.sweep && st.flipRoute ? turn::kPi : 0.);
                st.vSteerFrom = mouse;
            }
        }
        if (active && !st.vSteering && !st.drag.on && !st.all.on && !st.box.on && !st.bankResize && !(onBank && !st.panning) &&
            (ImGui::IsMouseDragging(0, 4 * k) || ImGui::IsMouseDragging(1, 4 * k) || ImGui::IsMouseDragging(2, 4 * k))) {
            if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) {
                if (!st.panning) st.RememberView();
                st.panning = true;
                st.cx -= io.MouseDelta.x / st.ppm; st.cz -= io.MouseDelta.y / st.ppm;
                st.follow = false;
            }
        }
        const Proj P{st.cx, st.cz, st.ppm, mid};
        Box view; view.x0 = P.X(a.x); view.z0 = P.Z(a.y); view.x1 = P.X(b.x); view.z1 = P.Z(b.y);
        const double span = std::max(view.x1 - view.x0, view.z1 - view.z0);

        // ---- caches
        FrameSurfaceHashes hashes(in);
        const map_perf::Key key{in.surfaceSig, hashes.design, st.groundGen,
            uint64_t(st.contours) | (uint64_t(st.proposed) << 1) | (uint64_t(st.tint) << 2) | (uint64_t(st.cfContours) << 3),
            st.cx, st.cz, st.ppm, double(size.x), double(size.y), st.detail};
        if (st.cacheKeyValid && st.cacheKey != key) {
            if (st.cacheKey.detail != key.detail) st.egDirty = st.fgDirty = st.cfDirty = true;
            if (st.cacheKey.surfaceSig != key.surfaceSig || st.cacheKey.designHash != key.designHash || st.cacheKey.groundGen != key.groundGen)
                st.fgDirty = st.cfDirty = true;
            if (st.cacheKey.layers != key.layers) st.egDirty = st.fgDirty = st.cfDirty = true;
        }
        st.cacheKey = key; st.cacheKeyValid = true;
        const bool bigLists = (io.BackendFlags & ImGuiBackendFlags_RendererHasVtxOffset) != 0;   // else 64k vertices
        const bool interacting = map_perf::Settling((hov && io.MouseWheel != 0) || (active && (ImGui::IsMouseDragging(0, 4 * k) || ImGui::IsMouseDragging(1, 4 * k) || ImGui::IsMouseDragging(2, 4 * k))) || st.drag.on || st.all.on, st.settleFrames);
        const double shrunk = std::min(1.0, st.ppm / 0.4);    // zoomed far out the site covers less paper: draw a coarser interval, not a solid patch
        const size_t egCap = size_t(double(bigLists ? map_perf::Cap(40000, st.detail) : 4000) * shrunk * shrunk), fgCap = bigLists ? map_perf::Cap(6000, st.detail) : 2000, cfCap = bigLists ? map_perf::Cap(12000, st.detail) : 2000;
        const int tintCap = bigLists ? 8000 : 2000;
        double started = st.timer.Start();
        UpdateGround(st, in, view, NiceCell(span / (bigLists ? 256 : 128) * map_perf::CellScale(st.detail), 0.5));   // finer ground for 0.5 m contours
        st.timer.End(started, st.timer.ground);
        started = st.timer.Start();
        const bool fineDesign = bigLists && ((st.tint && st.shade != ShadeClassic) || st.cfContours);
        if (!interacting && map_perf::NeedsDesign(st.proposed, st.tint || st.unfinished, st.cfContours)) UpdateDesign(st, hashes, view, span, fineDesign);
        st.timer.End(started, st.timer.design);
        started = st.timer.Start();
        const double stepOf[5] = {AutoInterval(span), 0.5, 1, 2, 5};
        const double want = stepOf[st.step];
        if (!interacting && st.contours && st.groundNext.w) {                             // a grid filling (first view, pan, zoom): show it coming
            if (++st.sincePartial >= 8 || st.egWant != want) {
                st.sincePartial = 0;
                st.groundLines.ready = false;
                st.egStep = TraceCapped(st.groundNext, want, egCap, st.egSegs, true); st.egWant = want;
            }
        } else if (!interacting && st.contours && st.ground.w && (st.egDirty || st.egWant != want)) {
            st.groundLines.ready = false;
            st.egStep = TraceCapped(st.ground, want, egCap, st.egSegs, true); st.egWant = want; st.egDirty = false;
        }
        const double fwant = st.egStep > 0 ? st.egStep : want;
        if (!interacting && st.proposed && st.design.w && (st.fgDirty || st.fgWant != fwant)) { st.fgStep = TraceCapped(st.design, fwant, fgCap, st.fgSegs); st.fgWant = fwant; st.fgDirty = false; }
        const bool cfOrig = st.tintOrig && in.original;
        if (!st.cfContours) {
            if (!st.cfSegs.empty()) { st.cfSegs.clear(); st.cfDirty = true; }
        } else if (!interacting && st.design.w && (cfOrig || st.ground.w)) {
            const double cfWant = kBandSteps[std::clamp(st.bandStep, 0, 2)];
            if (st.cfDirty || st.cfWant != cfWant || st.cfWasOrig != cfOrig) {
                const Grid& d = st.design;
                Grid diff;
                diff.i0 = d.i0; diff.j0 = d.j0; diff.w = d.w; diff.h = d.h; diff.cell = d.cell;
                diff.y.assign(d.Size(), std::numeric_limits<float>::quiet_NaN());
                for (int j = 0; j < d.h; j++) {
                    const double z = d.Z(j);
                    const size_t base = size_t(j) * size_t(d.w);
                    for (int i = 0; i < d.w; i++) {
                        const float wy = d.y[base + size_t(i)];
                        double g = 0;
                        if (std::isfinite(wy) && SampleGround(st, in, cfOrig, d.X(i), z, &g)) diff.y[base + size_t(i)] = float(g - wy);
                    }
                }
                st.cfStep = TraceCapped(diff, cfWant, cfCap, st.cfSegs);
                st.cfWant = cfWant; st.cfWasOrig = cfOrig; st.cfDirty = false;
            }
        }

        st.timer.End(started, st.timer.contours);
        // zoom to a set of sticks (the panel's and the menu's ZOOM): applies from the next frame
        auto zoomTo = [&](const std::vector<StickRef>& refs) {
            double x0 = 1e300, x1 = -1e300, z0 = 1e300, z1 = -1e300; bool any = false;
            const auto index = selection::Index(refs);
            if (in.design) for (auto& ft : in.design->f) for (auto& q : ft.pts)
                if (index.contains({ft.area, q.id})) { any = true; x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); z0 = std::min(z0, q.z); z1 = std::max(z1, q.z); }
            if (!any) return;
            st.RememberView();
            st.cx = (x0 + x1) * 0.5; st.cz = (z0 + z1) * 0.5; st.follow = false;
            st.ppm = std::clamp(0.7 * std::min(size.x / std::max(x1 - x0, 8.0), size.y / std::max(z1 - z0, 8.0)), minPpm, maxPpm);
        };
        // ---- a legend row under the mouse: a click shows / hides that colour in the world overlay
        int legendRow = -1;
        if (hov && !onBank) for (const auto& [i,r] : st.legend) {
            if (!grp.contains(i)) continue;
            if (r.z > r.x && mouse.x >= r.x && mouse.x < r.z && mouse.y >= r.y && mouse.y < r.w) legendRow = i;
        }
        const ImVec4& lh0 = st.legendHead;                // the legend's header: a click folds / opens the list
        const bool onLegendHead = hov && !onBank && lh0.z > lh0.x && mouse.x >= lh0.x && mouse.x < lh0.z && mouse.y >= lh0.y && mouse.y < lh0.w;
        const bool onLegend = legendRow >= 0 || onLegendHead;
        if (onLegendHead) {
            TipNow(st.legendFolded ? "Click: show the colour list again." : "Click: fold the colour list away (the map remembers it).");
            if (released && ImGui::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0] <= 16 * k * k) st.legendFolded = !st.legendFolded;
        }
        if (legendRow >= 0) {
            const bool onBox = mouse.x < st.legendBox;  // the swatch: show / hide; the name: the active colour
            const bool lk = in.Locked(legendRow);
            const auto hint = l10n::Compose(fLabel,[&](l10n::Sentence& tr) {
                const auto slot = SlotLabel(in,legendRow);
                if (onBox) return tr(in.worldHide.Has(legendRow) ? l10n::PlotShow : l10n::PlotHide,{slot,KeyHint(in,"show in world")});
                if (in.independent) return tr(l10n::PlotSelect,{slot});
                return tr(l10n::PlotColour,{slot,tr(lk ? l10n::PlotUnlock : l10n::PlotLock)});
            });
            TipNow(hint.text.c_str(),false,hint.font);
            if (secondary || (aim && commands::Take("legend menu")) || (released && ImGui::IsMouseReleased(1) && io.MouseDragMaxDistanceSqr[1] <= 16 * k * k && !io.MouseDown[0])) {
                st.colMenu=legendRow; st.colMenuAt=mouse; st.menuElement=0;
                if (in.independent && in.design) for (const auto& f : in.design->f)
                    if (f.area==legendRow) st.menuElement=f.elementId;
                st.openElementMenu=true;
            }
            const bool legendZoom = aim && commands::Take("legend zoom");
            const bool legendWorld = aim && commands::Take("legend world");
            const bool legendSelect = aim && commands::Take("legend select");
            if (primary || legendWorld || legendZoom || legendSelect || (released && ImGui::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0] <= 16 * k * k)) {
                if (legendWorld || (onBox && !legendSelect && !legendZoom)) { MapEvent e{MapEvent::World}; e.area = legendRow; st.events.push_back(e); }
                else if ((legendZoom || (!primary && !legendSelect && io.MouseClickedLastCount[0] >= 2)) && in.design) {   // double-click the name: zoom to that colour (the active colour stays)
                    std::vector<StickRef> all;
                    for (auto& ft : in.design->f) if (ft.area == legendRow) for (auto& q : ft.pts) if (q.id) all.push_back({ft.area, q.id});
                    zoomTo(all); st.addColour = legendRow;
                }
                else st.addColour = st.addColour == legendRow ? -1 : legendRow;
            }
        }
        // ---- the sticks under the mouse
        const auto& card = st.cardRect;
        const bool onCard = card.z > card.x && Inside(mouse, ImVec2(card.x, card.y), ImVec2(card.z, card.w));
        int hover = -1;
        const bool continuing=st.edit && in.independent && st.continueRoad.has_value();
        std::vector<StickRef> hits;
        if (hov && !onCard && !onBank && !st.bankResize && in.design && !onLegend && st.pen.kind == 0 && !continuing) {
            float best = 11 * k * 11 * k; int idx = 0;
            for (auto& ft : in.design->f) for (auto& q : ft.pts) {
                const ImVec2 s = P(q.x, q.z);
                const float d2 = (s.x - mouse.x) * (s.x - mouse.x) + (s.y - mouse.y) * (s.y - mouse.y);
                if (in.independent && d2<121*k*k && q.id && !mapOff(ft.area)) hits.push_back({ft.area,q.id});
                if ((d2 < best || (in.independent && hover >= 0 && d2 == best && size_t(idx) == in.selected)) && !mapOff(ft.area)) { best = d2; hover = idx; }   // a colour hidden on the map cannot be picked
                idx++;
            }
        }
        auto& ruler = st.ruler;
        if (ruler.Active() && (st.placeStick || st.moveAll || st.connectFrom.Ok() || st.pen.kind || continuing)) ruler = {};
        const bool measuring = ruler.Active();
        std::optional<stake::P> rulerCursor;
        if (measuring) {
            // Consume the release even when it cancels. A pan still uses the normal drag threshold.
            const bool onMap = hov && !onCard && !onLegend && !onBank && !st.bankResize && ImGui::IsMousePosValid();
            const bool click = released && onMap && (primary || (ImGui::IsMouseReleased(0) && !io.MouseDown[1] && !io.MouseDown[2] &&
                io.MouseDragMaxDistanceSqr[0] <= 16*k*k &&
                (ToolMenuSeen() > ImGui::GetTime() || io.MouseClickedTime[0] > ToolMenuSeen() + 1.5*io.DeltaTime)));
            const bool exit = (released && onMap && (secondary || (ImGui::IsMouseReleased(1) && io.MouseDragMaxDistanceSqr[1] <= 16*k*k))) ||
                (cancelPressed && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && !io.WantTextInput &&
                 !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup));
            if (ruler.designHash != key.designHash || (ruler.road != size_t(-1) && (!in.design ||
                ruler.road >= in.design->f.size() || mapOff(in.design->f[ruler.road].area)))) ruler = Ruler{ruler.mode};
            ruler.designHash = key.designHash;
            if (exit) ruler = {};
            else if (onMap) {
                stake::P p{P.X(mouse.x),P.Z(mouse.y),NAN};
                if (ruler.mode == Ruler::Road) {
                    if (click) {
                        ruler.road = PickRoad(st,in,hover,p.x,p.z);
                        ruler.to = p;
                    }
                } else if (!ruler.to || click) {
                    size_t fi, pi;
                    float y;
                    if (hover >= 0 && in.design && in.design->At(size_t(hover),&fi,&pi)) p = in.design->f[fi].pts[pi];
                    else if (in.ground && in.ground(float(p.x),float(p.z),&y)) p.y = y;
                    rulerCursor = p;
                    if (click) {
                        if (ruler.from && !ruler.to) ruler.to = p;
                        else { ruler.from = p; ruler.to.reset(); }
                    }
                }
            }
            released = false;
            hover = -1;
        }
        if (!measuring && hits.size()>1 && !st.drag.moved && !st.connectFrom.Ok() && !st.placeStick && !st.moveAll)
            TipNow("Several points here. Click to choose one. Drag to move the active point.");
        const stake::P* addSnap = nullptr;
        if (in.independent && in.design && st.edit && st.placeStick && st.addColour != kAddNone && !st.moveAll && !st.drag.on &&
            !st.box.on && !st.connectFrom.Ok() && !st.pen.kind && hov && !onCard && !onBank && !onLegend && !st.bankResize &&
            io.KeyShift && !io.KeyCtrl && !io.KeyAlt) {
            const int area = st.addColour >= 0 ? st.addColour : hasSel ? in.design->f[selFeature].area : -1;
            if (area >= 0) addSnap = NearestPoint(*in.design, area, st.mapHide, P.X(mouse.x), P.Z(mouse.y), st.snapDist);
            if (addSnap) hover = -1;                     // place a copy instead of selecting the source
        }
        bool rCancelled = false;                           // a right-click that cancelled a tool this frame (CAD style): it does nothing else
        {                                                  // NEW ROAD / NEW PAD: the keys and clicks of the drawing tool
            PenIn pin;
            const bool win = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && !recording && !io.WantTextInput;
            const bool onMap = hov && !onCard && !onLegend && !onBank && !st.bankResize && ImGui::IsMousePosValid();
            const bool still = io.MouseDragMaxDistanceSqr[0] <= 16 * k * k;
            pin.cursor = onMap; pin.cx = P.X(mouse.x); pin.cz = P.Z(mouse.y);
            pin.reach = std::clamp(double(14 * k) / st.ppm, 0.5, 25.0); pin.now = ImGui::GetTime();
            pin.click = st.pen.kind && onMap && released && (primary || (ImGui::IsMouseReleased(0) && still)) && !io.MouseDown[1] && !io.MouseDown[2];
            pin.dbl = pin.click && !primary && io.MouseClickedLastCount[0] >= 2;
            pin.rclick = st.pen.kind && onMap && released && (secondary || (ImGui::IsMouseReleased(1) && io.MouseDragMaxDistanceSqr[1] <= 16 * k * k)) && !io.MouseDown[0];
            pin.mclick = st.pen.kind && onMap && released && (middle || (ImGui::IsMouseReleased(2) && io.MouseDragMaxDistanceSqr[2] <= 16 * k * k)) && !io.MouseDown[0] && !io.MouseDown[1];
            pin.tab = st.pen.kind && (win || hov) && (ImGui::IsKeyPressed(ImGuiKey_Tab, false) || commands::Take("map snap cycle"));
            pin.enter = st.pen.kind && win && !in.typing && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) || commands::Take("map finish"));
            pin.esc = st.pen.kind && win && cancelPressed;
            pin.back = st.pen.kind && win && (ImGui::IsKeyPressed(ImGuiKey_Backspace, false) || commands::Take("map undo point"));
            pin.alt = io.KeyAlt; pin.ctrl = io.KeyCtrl; pin.shift = io.KeyShift;
            PenUpdate(st, in, pin);
            if (AutoRoad(pen, in)) {
                pen.finishRoad.Update(*in.design, pen.target, pen.draft);
                if (pen.ok && !pin.click) {
                    const dtools::PlantPoint next{pen.place.x, pen.place.z, pen.place.y};
                    pen.nextRoad.Update(*in.design, pen.target, pen.draft, &next);
                } else pen.nextRoad = {};
            }
            if (pin.rclick && pin.cursor) rCancelled = true;     // it ended the tool: nothing else takes this right-click
        }
        // Ctrl+click and Properties share the transition back to a single selection.
        auto toggleSelection = [&](StickRef ref) {
            if (!ref.Ok() || in.Locked(ref.area)) return;
            if (st.multi.empty() && selRef.Ok()) st.multi.push_back(selRef);
            const bool added = selection::Toggle(st.multi, ref);
            st.delArm = 0;
            if (st.multi.size() < 2) {
                const size_t left = st.multi.empty() ? size_t(-1) : stakeOf(st.multi.front());
                st.multi.clear();
                if (left != size_t(-1)) stickEvent(MapEvent::Select, left);
                else st.events.push_back(MapEvent{MapEvent::Select});
            } else if (added || !selection::Has(st.multi, selRef)) {
                stickEvent(MapEvent::Select, stakeOf(st.multi.back()));
            }
        };
        const bool pointClick=released && hover>=0 && (primary || addPick || markPick || (ImGui::IsMouseReleased(0) &&
            io.MouseDragMaxDistanceSqr[0]<=16*k*k)) && !st.box.on;
        if (pointClick && !addPick && !markPick && hits.size()>1 && !st.connectFrom.Ok() && !st.placeStick && !st.moveAll && !st.all.on &&
            !io.KeyCtrl && !io.KeyShift && !io.KeyAlt && !io.KeySuper && !io.MouseDown[1] && !io.MouseDown[2]) {
            st.overlap=std::move(hits);
            st.overlapAt=mouse;
            ImGui::OpenPopup("##overlap");
        } else if (pointClick) {
            clicked = hover;
            StickRef hr; selection::RefAt(*in.design, size_t(hover), &hr);
            const bool lockedHit = hr.Ok() && (in.Locked(hr.area));
            size_t fi = 0, pi = 0;
            if (markPick || (!primary && !addPick && io.KeyCtrl && io.KeyShift)) { // Ctrl+Shift+click on a road stick: RAMP FROM, then TO
                if (lockedHit) { /* a locked colour: not selected, not marked (R2 #6) */ }
                else {
                stickEvent(MapEvent::Select, size_t(hover));
                if (in.design->At(size_t(hover), &fi, &pi) && !in.design->f[fi].pad) {
                    const int area=in.design->f[fi].area; const uint32_t selected=in.design->f[fi].pts[pi].id;
                    if (ramp::Full(st.ramp)) ramp::Clear(st.ramp);
                    if (!ramp::Any(st.ramp) && in.stretches) { uint32_t id=stretches::NextFrom(*in.stretches,area); if(id!=selected && ramp::Find(in.design->f[fi].pts,id)>=0) ramp::Put(st.ramp,area,id,false); }
                    ramp::Click(st.ramp, area, selected);
                }
                }
            } else if (addPick || (!primary && io.KeyCtrl)) {                       // Ctrl+click: the stick joins the selection, or leaves it
                toggleSelection(hr);
            } else if (!lockedHit) { st.multi.clear(); stickEvent(MapEvent::Select, size_t(hover)); }
        }
        // Place stick mode (Option A): a plain left-click on open ground adds a stick of the chosen colour.
        if (st.edit && st.placeStick && st.pen.kind == 0 && !st.moveAll && !st.connectFrom.Ok() && !st.drag.on && !st.all.on && !st.box.on &&
            st.addColour != kAddNone && released && hov && hover < 0 && !onLegend && (primary || (ImGui::IsMouseReleased(0) &&
            (ToolMenuSeen() > ImGui::GetTime() || io.MouseClickedTime[0] > ToolMenuSeen() + 1.5 * io.DeltaTime) &&
            io.MouseDragMaxDistanceSqr[0] <= 16 * k * k && !io.MouseDown[1] && !io.MouseDown[2] && !io.KeyCtrl && (!io.KeyShift || addSnap) && !io.KeyAlt))) {
            const bool onPanel = onCard || onBank || st.bankResize != 0;
            if (!onPanel) {
                const double x = P.X(mouse.x), z = P.Z(mouse.y);
                float gy = 0; const bool g = in.ground && in.ground(float(x), float(z), &gy);
                MapEvent e{MapEvent::Add, hasSel ? in.selected : size_t(-1), x, z, g ? double(gy) : std::numeric_limits<double>::quiet_NaN()};
                e.area = st.addColour; e.road = st.addRoad;
                if (addSnap) { e.x = addSnap->x; e.z = addSnap->z; e.y = addSnap->y; }
                st.events.push_back(e);
            }
        }
        // a plain left-click on the empty map, outside EDIT: nothing selected (a drag still pans; EDIT keeps its own
        // left-click, MOVE ALL / Place stick)
        if (!continuing && !st.edit && st.pen.kind == 0 && released && hov && hover < 0 && !onLegend && (in.selected != size_t(-1) || !st.multi.empty()) && (primary || (ImGui::IsMouseReleased(0) &&
            (ToolMenuSeen() > ImGui::GetTime() || io.MouseClickedTime[0] > ToolMenuSeen() + 1.5 * io.DeltaTime) &&
            io.MouseDragMaxDistanceSqr[0] <= 16 * k * k && !io.MouseDown[1] && !io.MouseDown[2] && !io.KeyCtrl && !io.KeyShift && !io.KeyAlt))) {
            const bool onPanel = onCard || onBank || st.bankResize != 0;
            if (!onPanel) { st.multi.clear(); st.events.push_back(MapEvent{MapEvent::Select}); }   // stake: size_t(-1)
        }

        // A button can mark both ends of a drag. Reuse live previews, locks,
        // bounds and undo. Losing focus or closing the panel never drops a move.
        const bool dragReady = aim && !onLegend && !onBank && !onCard && !st.bankResize &&
            !measuring && !continuing && !st.pen.kind && !st.placeStick && !st.connectFrom.Ok();
        const bool markAll = dragReady && commands::Take("map drag design");
        const bool markSnap = dragReady && commands::Take("map drag and snap");
        const bool markPoint = markSnap || (dragReady && commands::Take("map drag point"));
        const bool markAdd = dragReady && commands::Take("map box add");
        const bool markBox = markAdd || (dragReady && commands::Take("map box select"));
        auto moved = [&](const auto& drag) {
            return drag.shortcut ? std::hypot(mouse.x-drag.anchor.x,mouse.y-drag.anchor.y)>4*k :
                io.MouseDragMaxDistanceSqr[0] > 16*k*k;
        };
        auto cancelMark = [&](auto& drag) {
            if (drag.shortcut && (!hotkeys || io.AppFocusLost || io.MouseDown[0] || secondary ||
                ImGui::IsMouseClicked(1) || cancelPressed || !ImGui::IsMousePosValid())) drag = {};
        };
        cancelMark(st.drag); cancelMark(st.all); cancelMark(st.box);
        st.cardRect = {};
        // ---- editing: the whole design dragged (MOVE ALL, or Alt+drag on a stick)
        const bool dropAll = st.all.shortcut && markAll;
        if (st.edit && !st.drag.on && !st.all.on && !onLegend && !onBank && !st.bankResize && !st.box.on &&
            in.design && SticksExtent(in.design).sticks && (markAll ||
            ((st.moveAll || (io.KeyAlt && hover >= 0)) && ImGui::IsItemActivated() && ImGui::IsMouseClicked(0)))) {
            st.all = AllDrag(); st.all.shortcut = markAll; st.all.anchor = mouse; st.all.on = true; st.all.x = P.X(mouse.x); st.all.z = P.Z(mouse.y);
        }
        bool escUsed = measuring;
        bool allShow = false, allCut = false;               // the design shown moved, by (allDx, allDz); clamped at the map edge
        double allDx = 0, allDz = 0;
        if (st.all.on) {
            const bool let = st.all.shortcut ? dropAll : ImGui::IsMouseReleased(0);
            const bool esc = cancelPressed;
            if (esc) escUsed = true;
            if (!st.edit || !in.design || ImGui::IsMouseClicked(1) || esc || !ImGui::IsMousePosValid())
                st.all.dead = true;
            if (ImGui::IsMouseClicked(1) && st.moveAll) { st.moveAll = false; rCancelled = true; }   // a right-click ends MOVE ALL too, not just this drag
            if (!st.all.shortcut && !active && !let) st.all = AllDrag();       // the button went up unseen
            else {
                if (!st.all.moved && moved(st.all)) { st.all.moved = true; st.follow = false; }
                if (st.all.moved && !st.all.dead) {
                    allDx = P.X(mouse.x) - st.all.x; allDz = P.Z(mouse.y) - st.all.z;
                    if (in.rect) allCut = ClampOffset(SticksExtent(in.design), in.rx0, in.rz0, in.rx1, in.rz1, &allDx, &allDz);
                    allShow = true;
                }
                if (let) {
                    if (allShow && Inside(mouse, a, b) && std::hypot(allDx, allDz) > 0.005) {
                        MapEvent e{MapEvent::MoveAll, in.selected, allDx, allDz}; st.events.push_back(e);
                    }
                    st.all = AllDrag(); allShow = false;
                }
            }
        }

        // ---- selection: preview and release use the same direction, bounds and filters.
        const bool dropBox = st.box.shortcut && markBox;
        if (!measuring && !continuing && !addSnap && !st.box.on && !st.drag.on && !st.all.on && !onLegend && hover < 0 && in.design && st.pen.kind == 0 &&
            !(st.edit && st.moveAll) && !onCard && !onBank && !st.bankResize && (markBox || (io.KeyShift && !io.KeyAlt && ImGui::IsItemActivated() && ImGui::IsMouseClicked(0)))) {
            st.box = BoxDrag(); st.box.on = true; st.box.shortcut = markBox; st.box.anchor = mouse; st.box.forceAdd = markBox ? markAdd : io.KeyCtrl; st.box.from = mouse;
        }
        ImVec2 boxTo = mouse;
        std::vector<StickRef> pickedInBox;
        if (st.box.on) {
            const bool let = st.box.shortcut ? dropBox : ImGui::IsMouseReleased(0);
            if (st.box.dead) { if (let || !io.MouseDown[0]) st.box = BoxDrag(); }   // cancelled: held until the button goes up
            else if (ImGui::IsMouseClicked(1) || cancelPressed || !ImGui::IsMousePosValid() || !in.design) {
                if (cancelPressed) escUsed = true;
                st.box = BoxDrag();
                if (io.MouseDown[0]) { st.box.on = true; st.box.dead = true; }
            }
            else if (!st.box.shortcut && !active && !let) st.box = BoxDrag();    // the button went up unseen
            else {
                if (!st.box.moved && moved(st.box)) { st.box.moved = true; st.follow = false; }
                boxTo = ImVec2(std::clamp(mouse.x, a.x, b.x), std::clamp(mouse.y, a.y, b.y));
                if (st.box.moved)
                    selection::Pick(*in.design, P.X(st.box.from.x), P.Z(st.box.from.y), P.X(boxTo.x), P.Z(boxTo.y),
                                    &pickedInBox, in.LockedSlots() | st.mapHide);
                if (let) {
                    const bool add = st.box.Adds(boxTo);
                    if (st.box.moved && (!add || !pickedInBox.empty())) {
                        if (add) {
                            st.multi = chosen;
                            auto index = selection::Index(chosen);
                            for (const auto& r : pickedInBox)
                                if (index.insert(r).second) st.multi.push_back(r);
                        } else st.multi = pickedInBox;
                        if (st.multi.size() < 2) st.multi.clear();
                        if (pickedInBox.empty()) st.events.push_back(MapEvent{MapEvent::Select});
                        else stickEvent(MapEvent::Select, stakeOf(pickedInBox.front()));
                    }
                    st.box = BoxDrag();
                }
            }
        }

        // ---- Issue #30: two-click manual stick-to-stick connect
        const bool connecting = st.connectFrom.Ok();
        if (connecting) {
            if (cancelPressed) { st.connectFrom = {}; escUsed = true; }
            else if (hov && hover >= 0 && (primary || ImGui::IsMouseClicked(0))) {
                StickRef to;
                if (in.design && selection::RefAt(*in.design, size_t(hover), &to) && to.Ok() &&
                    (in.independent || to.area == st.connectFrom.area) && to.id != st.connectFrom.id) {
                    MapEvent e{MapEvent::PathConnect}; e.area = to.area; e.refs = {st.connectFrom, to};
                    st.events.push_back(std::move(e));
                    st.connectFrom = {};
                }
            }
        }
        // ---- editing: a stick dragged, a stick added, the selected one deleted
        const bool dropPoint = st.drag.shortcut && markPoint;
        if (st.edit && !connecting && !st.drag.on && !st.all.on && !st.box.on && hover >= 0 &&
            (markPoint || (ImGui::IsItemActivated() && ImGui::IsMouseClicked(0)))) {
            size_t fi = 0, pi = 0;
            if (in.design->At(size_t(hover), &fi, &pi)) {
                const auto& ft = in.design->f[fi]; const stake::P& q = ft.pts[pi];
                st.drag = StickDrag();
                st.drag.on = true; st.drag.shortcut = markPoint; st.drag.anchor = mouse; st.drag.snapOnDrop = markSnap; st.drag.name = ft.name; st.drag.ref = {ft.area, q.id}; st.drag.x = q.x; st.drag.z = q.z;
                st.drag.offX = q.x - P.X(mouse.x); st.drag.offZ = q.z - P.Z(mouse.y);
                st.drag.many = many && selection::Has(st.multi, {ft.area, q.id});      // a stick of the selection: all of it moves
                if (ft.area >= 0 && (in.Locked(ft.area))) st.drag = StickDrag();   // a locked colour does not move
            }
        }
        int held = -1;                                      // the stick shown moving, and where to
        double toX = 0, toZ = 0;
        size_t heldFeature = 0, heldPoint = 0;
        SnapTo snap;
        if (st.drag.on) {
            const int at = FindStick(in.design, st.drag);
            const bool let = st.drag.shortcut ? dropPoint : ImGui::IsMouseReleased(0);
            const bool esc = cancelPressed;
            if (esc) escUsed = true;
            if (at < 0 || !st.edit || ImGui::IsMouseClicked(1) || esc || !ImGui::IsMousePosValid()) st.drag.dead = true;
            if (!st.drag.shortcut && !active && !let) st.drag = StickDrag();     // the button went up unseen
            else {
                if (!st.drag.moved && moved(st.drag)) { st.drag.moved = true; st.follow = false; }
                if (st.drag.moved && !st.drag.dead && in.design->At(size_t(at), &heldFeature, &heldPoint)) {
                    held = at;
                    toX = P.X(mouse.x) + st.drag.offX; toZ = P.Z(mouse.y) + st.drag.offZ;
                    if ((st.drag.shortcut ? st.drag.snapOnDrop : io.KeyShift) && !st.drag.many) {
                        snap = NearestRing(in.aligns, heldFeature, toX, toZ, st.snapDist, in.independent ? st.mapHide : 0);
                        if (in.independent) {
                            const double reach = snap.ring ? std::hypot(toX - snap.ring->p.x, toZ - snap.ring->p.z) : st.snapDist;
                            snap.point = NearestPoint(*in.design, in.design->f[heldFeature].area, st.mapHide, toX, toZ, reach);
                        }
                    }
                    if (snap.point) { toX = snap.point->x; toZ = snap.point->z; }
                    else if (snap.ring) { toX = snap.ring->p.x; toZ = snap.ring->p.z; }
                }
                if (let) {
                    if (held >= 0 && Inside(mouse, a, b) && (std::hypot(toX - st.drag.x, toZ - st.drag.z) > 0.005 || (in.independent && (snap.point || snap.ring)))) {
                        if (st.drag.many) {                // the whole selection by the same offset (rings do not snap a batch)
                            MapEvent e{MapEvent::MoveMany}; e.x = toX - st.drag.x; e.z = toZ - st.drag.z; e.refs = st.multi;
                            st.events.push_back(e);
                        } else
                        st.events.push_back({MapEvent::Move, size_t(held), toX, toZ,
                                             snap.point ? snap.point->y : snap.ring ? snap.ring->p.y : std::numeric_limits<double>::quiet_NaN()});
                    }
                    st.drag = StickDrag(); held = -1;
                }
            }
        }
        if (held >= 0) hover = held;
        if (observing) observing->point = hover;
        // Tool cancellation and vehicle controls take priority over menus and deselection.
        bool rclick = released && hov && !onLegend && (secondary || (ImGui::IsMouseReleased(1) && !io.MouseDown[0] && io.MouseDragMaxDistanceSqr[1] <= 16 * k * k));
        if (aim && st.vehicle && !onLegend && !onCard && !onBank && !st.pen.kind) {
            if (commands::Take("vehicle pin")) {
                st.vPinned = !st.vPinned;
                if (st.vPinned) { st.vx = P.X(mouse.x); st.vz = P.Z(mouse.y); }
            }
            if (commands::Take("vehicle align")) st.vAngle = std::numeric_limits<double>::quiet_NaN();
        }
        if (continuing && (rclick || cancelPressed)) {
            st.continueRoad.reset(); rCancelled=true; escUsed=cancelPressed;
        }
        if (rclick && st.connectFrom.Ok()) { st.connectFrom = {}; rCancelled = true; }
        if (rclick && st.edit && st.moveAll && !st.all.on && !onCard) { st.moveAll = false; rCancelled = true; }   // MOVE ALL: a right-click on the map ends it
        if (rclick && st.edit && st.placeStick && !st.drag.on && !st.all.on && !onCard) { st.placeStick = false; rCancelled = true; }   // PLACE STICK: right-click exits back to Edit
        if (rclick && !rCancelled && st.vehicle && st.sweep && !st.pen.kind &&
            !io.KeyShift && !io.KeyCtrl && !io.KeyAlt && !onCard && !onBank && !st.bankResize) {
            st.vehicle = st.sweep = st.vPinned = false;
            rCancelled = true;
        }
        if (rCancelled) rclick = false;                    // the right-click cancelled a tool: no stick menu, no vehicle pin, no new stick
        // right-click on a stick opens its menu, except where it cancels the VEHICLE (VEHICLE on, EDIT off; Alt+right-click then)
        const bool ctxOpen = rclick && hover >= 0 && !io.KeyShift && !io.KeyCtrl && (!st.vehicle || st.edit || io.KeyAlt) &&
                             !st.drag.on && !st.all.on && !st.box.on && !onCard;
        if (ctxOpen) {
            StickRef cr; selection::RefAt(*in.design, size_t(hover), &cr);
            if (cr.Ok()) {                                 // a locked colour's stick: the menu has Unlock only, and selects nothing (R2 #5)
                st.ctx = cr; st.ctxAt = mouse; ImGui::OpenPopup("##stickctx");
                if (!(in.Locked(cr.area)) && !(many && selection::Has(st.multi, cr))) { st.multi.clear(); stickEvent(MapEvent::Select, size_t(hover)); }   // it selects the stick, as a click does
            }
        }
        if (rclick && st.vehicle && io.KeyCtrl) st.vAngle = std::numeric_limits<double>::quiet_NaN();
        else if (rclick && st.vehicle && !st.edit && !io.KeyShift && !io.KeyAlt && st.pen.kind == 0) {
            if (st.vPinned) st.vPinned = false;
            else st.vehicle = false;
        }
        else if (rclick && st.vehicle && io.KeyShift && !ctxOpen && st.pen.kind == 0) {
            if (st.vPinned) st.vPinned = false;            // a pin keeps the heading it has: along the road unless turned
            else { st.vPinned = true; st.vx = P.X(mouse.x); st.vz = P.Z(mouse.y); }
        }
        else if (rclick && hover < 0 && !onCard && !onBank && !st.bankResize && !(st.vehicle && !st.edit)) {
            const double x = P.X(mouse.x), z = P.Z(mouse.y);
            st.segment.clear();
            if (in.design && !io.KeyShift && !io.KeyCtrl) {
                const double hitR = 14 * k / st.ppm;
                double best = hitR;
                for (size_t fi = 0; fi < in.design->f.size(); fi++) {
                    const auto& f = in.design->f[fi];
                    if (f.pad || f.unlinked || f.area < 0 || (!in.independent && f.area >= 8) || st.mapHide.Has(f.area)) continue;
                    const auto hit = dtools::NearestOnLine(dtools::RoadLine(f), x, z);
                    double effDist = hit.seg >= 0 ? hit.dist : 1e300;
                    dtools::PlantPoint branch{hit.x,hit.z,hit.y};
                    // Also check curved alignment path so right-clicking a curved road opens its segment menu reliably.
                    if (st.curves && in.aligns) {
                        for (const auto& al : *in.aligns) {
                            if (al.feature != fi || al.path.size() < 2) continue;
                            for (size_t pi = 0; pi + 1 < al.path.size(); pi++) {
                                const auto& pa = al.path[pi]; const auto& pb = al.path[pi + 1];
                                const double ex = pb.x - pa.x, ez = pb.z - pa.z, L2 = ex * ex + ez * ez;
                                const double t = L2 > 1e-9 ? std::clamp(((x - pa.x) * ex + (z - pa.z) * ez) / L2, 0.0, 1.0) : 0.0;
                                const double d = std::hypot(x - (pa.x + ex * t), z - (pa.z + ez * t));
                                if (d < effDist) {
                                    effDist = d;
                                    branch = {pa.x+ex*t,pa.z+ez*t,pa.y+(pb.y-pa.y)*t};
                                }
                            }
                        }
                    }
                    if (hit.seg < 0 || effDist >= best) continue;
                    best = effDist;
                    st.segment = {{f.area, f.pts[hit.seg].id}, {f.area, f.pts[(hit.seg+1)%f.pts.size()].id}};
                    const auto &from = f.pts[hit.seg], &to = f.pts[(hit.seg+1)%f.pts.size()];
                    st.segmentAt[0] = {from.x,from.z,from.y}; st.segmentAt[1] = {to.x,to.z,to.y};
                    st.branchT = hit.t;
                    st.branchPoint = branch;
                }
            }
            if (!st.segment.empty()) ImGui::OpenPopup("##roadsegment");
            else if (!io.KeyCtrl && !io.KeyShift && !io.KeyAlt && !io.KeySuper && !io.MouseDown[2] &&
                     (in.selected != size_t(-1) || !st.multi.empty())) {
                st.multi.clear();
                st.events.push_back(MapEvent{MapEvent::Select});
            }
        }
        if (st.edit && hasSel && !st.drag.on && !st.all.on &&
            (wantDelete || (ImGui::IsWindowFocused() && !recording && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Delete, false))))
            stickEvent(MapEvent::Delete, in.selected);

        // keys with the map focused: Ctrl+Z undo, Ctrl+Y / Ctrl+Shift+Z redo, Esc cancels edit tool / drops selection / closes keybinds
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && !recording && !io.WantTextInput) {
            if (st.edit && io.KeyCtrl && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {   // Ctrl+Z: unless the undo edit key is Ctrl+Z (it does it, once)
                if (io.KeyShift) st.events.push_back(MapEvent{MapEvent::Redo});
                else if (!keybind::HasCtrlKey(undoKey,"Z")) st.events.push_back(MapEvent{MapEvent::Undo});
            }
            else if (st.edit && io.KeyCtrl && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_Y, false) &&
                     !keybind::HasCtrlKey(redoKey,"Y")) st.events.push_back(MapEvent{MapEvent::Redo});
            else if (!escUsed && !st.drag.on && !st.all.on && !st.box.on && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
                     cancelPressed) {
                if (st.edit) CancelEdit(st, hasSel || in.selected != size_t(-1), many);
                else if (many) st.multi.clear();
                else if (st.keysOpen) st.keysOpen = false;
            }
        }

        // ---- the sheet's map
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, b, IM_COL32(246, 236, 196, 255));
        dl->PushClipRect(a, b, true);
        const float terrainA = map_perf::Opacity(st.terrainOpacity, st.edit), designA = map_perf::Opacity(st.designOpacity), annA = map_perf::Opacity(st.annotationOpacity);
        g_labelAlpha = annA;                               // until the tool feedback below (see Fade)
        std::vector<ImVec4> taken;                         // where labels already are
        started = st.timer.Start();
        if (st.satellite && in.photo) {
            const bool changed = st.photo.Step(in.photo, st.photo.whole ? std::max(1, st.photoRows / 4) : st.photoRows);
            if (st.photoTexture.Sync(st.photo, changed)) {
                Fade fd(dl, terrainA);
                dl->AddImage(st.photoTexture.tex->GetTexRef(), P(st.photo.x0, st.photo.z0), P(st.photo.x1, st.photo.z1), {0, 0}, {1, 1}, IM_COL32(255, 255, 255, 205));
            }
        }
        const int tintFirst = dl->VtxBuffer.Size;
        if (st.tint && !interacting) DrawTint(dl, st, in, P, a, b, tintCap, bigLists);
        if (st.unfinished && !interacting) {
            const Grid& d = st.design; const double half = d.cell * 0.5;
            if (d.w > 0 && d.h > 0) {
                // only the visible cells, and a stride so the work stays within a budget (as DrawTint): a huge grid is not 270k rects a frame
                const int i0 = int(std::clamp((long long)std::floor(P.X(a.x) / d.cell) - d.i0 - 1, 0LL, (long long)d.w - 1));
                const int i1 = int(std::clamp((long long)std::ceil(P.X(b.x) / d.cell) - d.i0 + 1, 0LL, (long long)d.w - 1));
                const int j0 = int(std::clamp((long long)std::floor(P.Z(a.y) / d.cell) - d.j0 - 1, 0LL, (long long)d.h - 1));
                const int j1 = int(std::clamp((long long)std::ceil(P.Z(b.y) / d.cell) - d.j0 + 1, 0LL, (long long)d.h - 1));
                const long long unfinishedCap = bigLists ? 12000 : 1500;
                int stride = 1;
                while ((long long)((i1 - i0) / stride + 1) * (long long)((j1 - j0) / stride + 1) > unfinishedCap) stride *= 2;
                const double reach = half + (stride - 1) * d.cell;       // a strided cell covers the cells it skips
                for (int j = j0; j <= j1; j += stride) for (int i = i0; i <= i1; i += stride) {
                    const float y = d.y[size_t(j) * d.w + i]; double g;
                    if (!std::isfinite(y) || !SampleGround(st, in, false, d.X(i), d.Z(j), &g)) continue;
                    const vol::Grade grade = vol::Classify(g, y, st.tolerance);
                    if (grade != vol::Grade::Cut && grade != vol::Grade::Fill) continue;
                    ImVec2 lo = P(d.X(i) - half, d.Z(j) - half), hi = P(d.X(i) + reach, d.Z(j) + reach);
                    if (hi.x < a.x || lo.x > b.x || hi.y < a.y || lo.y > b.y) continue;
                    dl->AddRectFilled(lo, hi, grade == vol::Grade::Cut ? IM_COL32(210, 60, 40, 100) : IM_COL32(40, 90, 210, 100));
                }
            }
        }
        FadeSince(dl, tintFirst, designA);                 // the tint and the unfinished cells: design
        st.timer.End(started, st.timer.tint);

        const double gstep = readout::Metres(NiceStep(readout::Length(100 * k / st.ppm)));   // E / N grid
        { Fade fd(dl, annA, true);
        for (double E = std::ceil((view.x0 + in.e0) / gstep) * gstep; E <= view.x1 + in.e0; E += gstep) {
            const float x = std::floor(P(E - in.e0, 0).x);
            dl->AddRectFilled(ImVec2(x, a.y), ImVec2(x + 1, b.y), Col(kInk, 0.16f));
        }
        for (double N = std::ceil((in.n0 - view.z1) / gstep) * gstep; N <= in.n0 - view.z0; N += gstep) {
            const float y = std::floor(P(0, in.n0 - N).y);
            dl->AddRectFilled(ImVec2(a.x, y), ImVec2(b.x, y + 1), Col(kInk, 0.16f));
        }
        }

        // contour numbers keep out of each other's way only: stick names, grades and curve tags are drawn later on
        // their own paper patch over them, so a "2.5" never hides a stick's name (R5 went missing on Valley, 2026-12-14)
        std::vector<ImVec4> ctaken;
        started = st.timer.Start();
        if (st.contours) { Fade fd(dl, terrainA); DrawContours(dl, st.egSegs, P, a, b, IM_COL32(150, 112, 62, 170), IM_COL32(120, 82, 36, 255), 1.0f, Px(2), ctaken, &st.groundLines); }
        if (st.proposed) { Fade fd(dl, designA); DrawContours(dl, st.fgSegs, P, a, b, IM_COL32(150, 30, 120, 210), IM_COL32(120, 10, 100, 255), Px(1), Px(2), ctaken); }
        if (st.cfContours) { Fade fd(dl, designA); DrawCfContours(dl, st.cfSegs, P, a, b, ctaken); }
        st.timer.End(started, st.timer.contours);

        if (st.grades && in.design) {                      // GRADES: each leg in its band's colour under the line, its grade beside it
            Fade fd(dl, designA);
            Font f(fMonoBold, kSmall);
            for (auto& ft : in.design->f) {
                if (mapOff(ft.area)) continue;
                for (auto& lg : stake::Legs(ft)) {
                    const stake::P &u = ft.pts[lg.first], &w = ft.pts[lg.second];
                    double pct = 0;
                    if (!turn::LegGrade(u.x, u.y, u.z, w.x, w.y, w.z, &pct)) continue;
                    const ImVec2 p = P(u.x, u.z), q = P(w.x, w.z);
                    if (Outside(p, q, a, b)) continue;
                    const ImU32 c = BandCol(turn::Classify(pct, in.grades));
                    dl->AddLine(p, q, Col(c, 0.55f), Px(10));
                    if (std::hypot(q.x - p.x, q.y - p.y) < 70 * k) continue;   // too short on screen for its label
                    char t[24]; snprintf(t, sizeof t, "%+.1f%%", pct);
                    Tag(dl, ImVec2((p.x + q.x) * 0.5f + 6 * k, (p.y + q.y) * 0.5f + 4 * k), c, t, taken);
                }
            }
        }
        if (st.lines && in.design) {                       // the design's lines: pads closed, roads as chains
            Fade fd(dl, designA);
            for (auto& ft : in.design->f) {
                if (mapOff(ft.area)) continue;                  // hidden on the map (design manager)
                char tag; const ImU32 col = FeatureCol(ft, &tag);
                const bool dark = col == IM_COL32(40, 40, 40, 255);
                const size_t n = stake::Ring(ft), legs = DesignLegs(ft);   // a pad: its outline; a loop road closes (#2)
                if (stake::Trimmed(ft)) {                       // pad max edge m: the kept triangles' outline, the cut ones dashed
                    std::vector<padtrim::Edge> outl, inner;
                    padtrim::Edges(ft.tri, &outl, &inner);
                    auto seg = [&](const padtrim::Edge& e, ImVec2* p, ImVec2* q) {
                        *p = P(ft.pts[e.first].x, ft.pts[e.first].z); *q = P(ft.pts[e.second].x, ft.pts[e.second].z);
                        return !Outside(*p, *q, a, b);
                    };
                    std::vector<padtrim::Edge> cutE, kept = outl;
                    kept.insert(kept.end(), inner.begin(), inner.end());
                    std::sort(kept.begin(), kept.end());
                    padtrim::Edges(ft.cut, &cutE, &inner);
                    cutE.insert(cutE.end(), inner.begin(), inner.end());
                    for (auto& e : cutE) {
                        if (std::binary_search(kept.begin(), kept.end(), e)) continue;
                        ImVec2 p, q; if (seg(e, &p, &q)) Dashed(dl, p, q, Col(col, 0.35f), Px(1.2f), Px(6), Px(5));
                    }
                    for (int pass = 0; pass < 2; pass++) for (auto& e : outl) {
                        ImVec2 p, q; if (!seg(e, &p, &q)) continue;
                        if (pass) dl->AddLine(p, q, col, Px(2.5f));
                        else dl->AddLine(p, q, dark ? IM_COL32(255, 255, 255, 220) : Col(kInk, 0.8f), Px(4.5f));
                    }
                    for (auto& e : kept) {
                        if (std::binary_search(outl.begin(), outl.end(), e)) continue;
                        ImVec2 p, q; if (seg(e, &p, &q)) dl->AddLine(p, q, Col(col, 0.6f), Px(1.2f));
                    }
                    continue;
                }
                const bool extending = AutoRoad(pen, in) && pen.target.extend && pen.target.area == ft.area && !pen.draft.empty();
                for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < legs; i++) {
                    if (extending && !pen.finishRoad.Linked(i, i+1)) continue;
                    const ImVec2 p = P(ft.pts[i].x, ft.pts[i].z), q = P(ft.pts[(i + 1) % n].x, ft.pts[(i + 1) % n].z);
                    if (Outside(p, q, a, b)) continue;
                    if (pass) dl->AddLine(p, q, col, Px(2.5f));
                    else dl->AddLine(p, q, dark ? IM_COL32(255, 255, 255, 220) : Col(kInk, 0.8f), Px(4.5f));
                }
                if (!ft.pad && !ft.unlinked && !ft.pts.empty() && (ft.tieStartId || ft.tieEndId)) {
                    auto drawTie = [&](uint32_t anchorId, const stake::P& endPt) {
                        if (!anchorId) return;
                        for (const auto& of : in.design->f) {
                            if (of.area != ft.area || of.pad || of.unlinked) continue;
                            for (const auto& aq : of.pts) if (aq.id == anchorId) {
                                const ImVec2 p = P(aq.x, aq.z), q = P(endPt.x, endPt.z);
                                if (!Outside(p, q, a, b)) {
                                    dl->AddLine(p, q, dark ? IM_COL32(255, 255, 255, 220) : Col(kInk, 0.8f), Px(4.5f));
                                    dl->AddLine(p, q, col, Px(2.5f));
                                }
                                if (Inside(p, a, b)) {
                                    const float r = 7 * k;
                                    dl->AddQuad(ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y), kInk, Px(2));
                                }
                                return;
                            }
                        }
                    };
                    drawTie(ft.tieStartId, ft.pts.front());
                    drawTie(ft.tieEndId, ft.pts.back());
                }
                if (stake::HasInteriorPadPoints(ft))
                    for (auto& t : ft.tri) for (int e = 0; e < 3; e++) {
                        const auto &u = ft.pts[t[e]], &w = ft.pts[t[(e + 1) % 3]];
                        const ImVec2 p = P(u.x, u.z), q = P(w.x, w.z);
                        if (!Outside(p, q, a, b)) dl->AddLine(p, q, Col(col, 0.6f), Px(1.2f));
                    }
            }
        }

        vehicle_markers::Visible fleet;
        DrawFleet(dl,in,P,a,b,k,annA,fleet);
        if (st.curves && in.aligns) {                      // alignments: dashed yellow path, numbered rings
            const int annFirst = dl->VtxBuffer.Size; g_labelAlpha = 1;   // annotation, up to the road edges
            const ImU32 yellow = IM_COL32(250, 210, 30, 255);
            const float dash = 7 * k, gap = 5 * k;
            for (auto& al : *in.aligns) {
                if (mapOff(al.area)) continue;
                float along = 0;
                for (size_t i = 0; i + 1 < al.path.size(); i++) {
                    const ImVec2 p = P(al.path[i].x, al.path[i].z), q = P(al.path[i + 1].x, al.path[i + 1].z);
                    const float len = std::hypot(q.x - p.x, q.y - p.y);
                    if (!(len > 0.01f) || !std::isfinite(len)) continue;
                    if (!Outside(p, q, a, b))
                        DashSpans(p, q, dash, gap, std::fmod(along, dash + gap), a, b, [&](ImVec2 u, ImVec2 v) { dl->AddLine(u, v, Col(kInk, 0.9f), Px(4)); dl->AddLine(u, v, yellow, Px(2)); });
                    along = std::fmod(along + len, dash + gap);
                }
            }
            Font f(fMonoBold, 11.5f);
            for (auto& al : *in.aligns) {
                if (mapOff(al.area)) continue;
                ImVec2 last(-1e9f, -1e9f);
                for (auto& r : al.rings) {
                    const ImVec2 s = P(r.p.x, r.p.z);
                    if (!Inside(s, a, b)) continue;
                    if (std::hypot(s.x - last.x, s.y - last.y) < 15 * k) continue;     // zoomed out: thin them
                    last = s;
                    char t[16]; snprintf(t, sizeof t, "%d", r.num);
                    const ImVec2 ts = ImGui::CalcTextSize(t);
                    dl->AddCircleFilled(s, 8 * k, IM_COL32(255, 232, 110, 255));
                    dl->AddCircle(s, 8 * k, kInk, 0, Px(1.3f));
                    dl->AddText(ImVec2(std::floor(s.x - ts.x * 0.5f + 0.5f), std::floor(s.y - ts.y * 0.5f)), kInk, t);
                    if (!r.tag.empty() && st.ppm >= 4) Tag(dl, ImVec2(s.x + 10 * k, s.y + 3 * k), kInk, r.tag.c_str(), taken);
                }
            }
            for (auto& al : *in.aligns)                     // bends that cannot be built as asked
                for (auto& bd : al.bends) {
                    if (mapOff(al.area)) break;
                    if (bd.st != align::Tight && bd.st != align::Sharp && bd.st != align::Reduced) continue;
                    dl->AddCircle(P(bd.pi.x, bd.pi.z), 11 * k, bd.st == align::Reduced ? IM_COL32(220, 130, 20, 255) : kRed, 0, Px(2));
                }
            {                                              // bends tighter than the design vehicle can drive
                const turn::Vehicle& veh = VehicleOf(in);
                for (auto& al : *in.aligns)
                    for (auto& bd : al.bends) {
                        if (mapOff(al.area)) break;
                        if ((bd.st != align::Ok && bd.st != align::Reduced) || !turn::TooTight(veh, bd.R)) continue;
                        const ImVec2 s = P(bd.pi.x, bd.pi.z);
                        if (!Inside(s, a, b)) continue;
                        dl->AddCircle(s, 15 * k, kRed, 0, Px(2.5f));
                        char t[48]; snprintf(t, sizeof t, "R %.1f < %.1f min", readout::Length(bd.R), readout::Length(turn::MinRadius(veh)));
                        Tag(dl, ImVec2(s.x + 14 * k, s.y - 26 * k), kRed, t, taken);
                    }
            }
            FadeSince(dl, annFirst, annA); g_labelAlpha = annA;
            if (in.banks) {                                // every road's edges; on banked curves the critical stations and an arrow to the high side
                Fade fd(dl, designA);
                const ImU32 bk = IM_COL32(170, 70, 20, 255);
                const bool orig = st.tintOrig && in.original;   // cut / fill against the same ground as the tint
                const ImU32 rim = Col(kInk, 0.55f);
                for (size_t ai = 0; ai < in.banks->size() && ai < in.aligns->size(); ai++) {
                    if (mapOff((*in.aligns)[ai].area)) continue;   // hidden on the map (design manager)
                    const bank::Surface& bs = (*in.banks)[ai];
                    ForVisibleBankEdges(bs, in.SurfaceWidth(bs), P, a, b, st.ppm, k,
                        [&](double x, double z, double* g) { return SampleGround(st, in, orig, x, z, g); },
                        [&](const ImVec2& from, const ImVec2& to, double dy, float bankFraction) {
                            dl->AddLine(from, to, rim, Px(3.0f + 0.8f * bankFraction));
                            dl->AddLine(from, to, CutFillCol(dy), Px(1.6f + 0.8f * bankFraction));
                        });
                    for (auto& c : bs.cv) {
                        double lo, hi;
                        if (!bank::Span(bs, c, &lo, &hi)) continue;
                        auto bar = [&](double s0, ImU32 col) {     // the critical stations: a bar across the road
                            if (s0 < lo - 1e-6 || s0 > hi + 1e-6) return;
                            bank::Edge L, R;
                            if (!bank::Edges(bs, s0, bank::WidthAt(bs, s0, in.SurfaceWidth(bs)) * 0.5, &L, &R)) return;
                            const ImVec2 sl = P(L.x, L.z), sr = P(R.x, R.z);
                            if (!Outside(sl, sr, a, b)) dl->AddLine(sl, sr, col, Px(1.6f));
                        };
                        bar(c.sLevelIn, Col(kInk, 0.6f)); bar(c.sLevelOut, Col(kInk, 0.6f));
                        if (c.sFullIn <= c.sFullOut + 1e-9) { bar(c.sFullIn, bk); bar(c.sFullOut, bk); }
                        double x, z, y, tx, tz;
                        if (!bank::At(bs, (c.sPC + c.sPT) * 0.5, &x, &z, &y, &tx, &tz)) continue;
                        const double sx = c.turn > 0 ? tz : -tz, sz = c.turn > 0 ? -tx : tx;   // the outside: the high side
                        const ImVec2 p = P(x, z), q(p.x + float(sx) * 16 * k, p.y + float(sz) * 16 * k);
                        if (!Inside(p, a, b)) continue;
                        dl->AddLine(p, q, bk, Px(2));                                  // an arrow up to the high side
                        const ImVec2 u{float(sx), float(sz)}, w{-u.y, u.x};
                        dl->AddTriangleFilled(ImVec2(q.x + u.x * 6 * k, q.y + u.y * 6 * k), ImVec2(q.x + w.x * 4 * k, q.y + w.y * 4 * k),
                                              ImVec2(q.x - w.x * 4 * k, q.y - w.y * 4 * k), bk);
                        const auto angle = l10n::Format(readout::bankPercent ? l10n::PlotAnglePct : l10n::PlotAngle,ImGui::GetFont(),{PreviewNumber(readout::Slope(c.e * 100.0),"%.1f")});
                        ImGui::PushFont(angle.font,0);
                        Tag(dl, ImVec2(q.x + u.x * 10 * k - 20 * k, q.y + u.y * 10 * k - 7 * k), bk, angle.text.c_str(), taken);
                        ImGui::PopFont();
                    }
                    // Proposed vertical grade-break transitions: teal highlight along the road centreline with end ticks
                    const ImU32 vcol = IM_COL32(15, 145, 155, 235);
                    for (const auto& gb : bs.grades) {
                        const double s0 = std::max(bs.roadStart, gb.station - gb.half);
                        const double s1 = std::min(bs.roadEnd, gb.station + gb.half);
                        if (s1 - s0 < 0.05) continue;
                        const int segs = std::clamp(int(std::ceil((s1 - s0) * st.ppm / (4 * k))), 4, 64);
                        ImVec2 prev{}; bool haveP = false;
                        for (int kseg = 0; kseg <= segs; kseg++) {
                            const double stn = s0 + (s1 - s0) * kseg / segs;
                            double x, z, y, tx, tz;
                            if (!bank::At(bs, stn, &x, &z, &y, &tx, &tz)) continue;
                            const ImVec2 pt = P(x, z);
                            if (haveP && !Outside(prev, pt, a, b)) dl->AddLine(prev, pt, vcol, Px(4));
                            if ((kseg == 0 || kseg == segs) && Inside(pt, a, b)) {
                                const float nx = float(-tz) * 6 * k, nz = float(tx) * 6 * k;
                                dl->AddLine(ImVec2(pt.x - nx, pt.y - nz), ImVec2(pt.x + nx, pt.y + nz), vcol, Px(2));
                            }
                            prev = pt; haveP = true;
                        }
                        if (st.ppm >= 2.0 * k) {
                            double mx, mz, my, mtx, mtz;
                            if (bank::At(bs, gb.station, &mx, &mz, &my, &mtx, &mtz)) {
                                const ImVec2 mp = P(mx, mz);
                                if (Inside(mp, a, b)) {
                                    char vt[32]; snprintf(vt, sizeof vt, "V %.1f%s", readout::Length(2 * gb.half), readout::Unit());
                                    Tag(dl, ImVec2(mp.x + 6 * k, mp.y - 14 * k), vcol, vt, taken);
                                }
                            }
                        }
                    }
                }
            }
        }

        if (st.sectionShown && !mapOff(in.profileArea)) { // where Profile's cross-section is
            const auto &l = st.section.left.edge, &r = st.section.right.edge;
            const ImVec2 p = P(l.x, l.z), q = P(r.x, r.z);
            if (!Outside(p, q, a, b)) {
                dl->AddLine(p, q, kPaper, Px(6));
                dl->AddLine(p, q, IM_COL32(30, 105, 210, 255), Px(3));
                for (const ImVec2& end : {p, q}) dl->AddCircleFilled(end, 4 * k, IM_COL32(30, 105, 210, 255));
            }
        }

        if (in.stretches && in.design) { Fade fd(dl, designA); for (const auto& stretch : *in.stretches) for (const auto& road : in.design->f) if (!road.pad && road.area==stretch.area && !mapOff(road.area)) {
            long i0=ramp::Find(road.pts,stretch.fromId), i1=ramp::Find(road.pts,stretch.toId); if(i0<0 || i1<0) continue;
            size_t lo=size_t(std::min(i0,i1)), hi=size_t(std::max(i0,i1)); ImU32 color=stretch.edited?IM_COL32(225,125,25,255):IM_COL32(35,145,65,255); ImVec2 mid(0,0); int count=0;
            for(size_t i=lo;i<hi;i++) { ImVec2 p0=P(road.pts[i].x,road.pts[i].z), p1=P(road.pts[i+1].x,road.pts[i+1].z); if(Outside(p0,p1,a,b)) continue; if(stretch.edited) Dashed(dl,p0,p1,color,Px(4),9*k,6*k); else dl->AddLine(p0,p1,color,Px(4)); mid.x+=p0.x;mid.y+=p0.y;count++; }
            if (count) {
                mid.x /= count; mid.y /= count;
                const auto label = ProfileStretchLabel(stretch.label, stretch.edited);
                ImGui::PushFont(label.font, 0);
                Tag(dl, mid, color, label.text.c_str(), taken, true);
                ImGui::PopFont();
            }
        } }

        if (const stake::Feature* rf = ramp::Any(st.ramp) ? RampRoad(in, st.ramp) : rvRoad) {   // the ramp range
            Fade fd(dl, designA);
            const ImU32 rc = kRampMark;
            const bool marked = !rvWhole;
            const long i0 = marked ? ramp::Find(rf->pts, st.ramp.from) : long(0), i1 = marked ? ramp::Find(rf->pts, st.ramp.to) : long(rf->pts.size()) - 1;
            const bool both = i0 >= 0 && i1 >= 0;
            const bool applied = both && rv.ok && rv.applied;                   // on the line: solid, with a tick
            const ImU32 band = applied ? IM_COL32(40, 130, 55, 255) : rc;
            ImVec2 mid(0, 0); int midN = 0;
            if (both) {                                    // the stretch it grades: a wide band along the road (dashed until applied)
                const size_t lo = size_t(std::min(i0, i1)), hi = size_t(std::max(i0, i1));
                for (size_t i = lo; i < hi; i++) {
                    const ImVec2 p0 = P(rf->pts[i].x, rf->pts[i].z), p1 = P(rf->pts[i + 1].x, rf->pts[i + 1].z);
                    if (Outside(p0, p1, a, b)) continue;
                    if (applied) dl->AddLine(p0, p1, Col(band, 0.5f), Px(9));
                    else { dl->AddLine(p0, p1, Col(rc, 0.14f), Px(9)); Dashed(dl, p0, p1, Col(rc, 0.9f), Px(5), 9 * k, 6 * k); }
                    mid.x += p0.x; mid.y += p0.y; midN++;
                }
            }
            Font f(fMonoBold, kSmall);
            if (both && rv.ok && !applied) {               // what each stick would do: its change, in red when it is a big one
                for (const auto& c : rv.moves) {
                    const ImVec2 s = P(rf->pts[c.index].x, rf->pts[c.index].z);
                    if (!Inside(s, a, b)) continue;
                    char t[24]; snprintf(t, sizeof t, "%+.2f", readout::Length(c.by));
                    Tag(dl, ImVec2(s.x + 8 * k, s.y + 6 * k), std::fabs(c.by) > ramp::kConfirmMove ? kRed : rc, t, taken, true);
                }
            }
            for (int e = 0; e < 2 && marked; e++) {        // the two ends: a square and FROM / TO
                const long i = e ? i1 : i0;
                if (i < 0) continue;
                const ImVec2 s = P(rf->pts[size_t(i)].x, rf->pts[size_t(i)].z);
                if (!Inside(s, a, b)) continue;
                const float h = 9 * k;
                dl->AddRect(ImVec2(s.x - h, s.y - h), ImVec2(s.x + h, s.y + h), IM_COL32(255, 255, 255, 255), 0, 0, Px(4));
                dl->AddRect(ImVec2(s.x - h, s.y - h), ImVec2(s.x + h, s.y + h), band, 0, 0, Px(2.5f));
                Tag(dl, ImVec2(s.x - 14 * k, s.y + 12 * k), band, l10n::Display(e ? "TO" : "FROM").get(), taken, true);
            }
            if (both && rv.ok && midN) {                   // one line at the middle of the stretch: its state
                mid.x /= float(midN); mid.y /= float(midN);
                const auto line = l10n::Compose(ImGui::GetFont(), [&](l10n::Sentence& tr) {
                    const auto action = rampKey.empty() ? tr(l10n::UiMapApplyRamp) : rampKey;
                    const auto grade = PreviewNumber(rv.markedGrade * 100, "%+.1f");
                    const auto change = PreviewNumber(readout::Length(rv.maxMove));
                    if (applied) return tr(l10n::UiRampApplied, {grade});
                    if (rampArmed) return tr(l10n::UiRampAgain, {change, readout::Unit(), action});
                    if (rampBig) return tr(l10n::UiRampPreview, {grade, change, readout::Unit(), action});
                    return tr(l10n::UiRampMarked, {grade, action});
                });
                ImGui::PushFont(line.font, 0);
                if (applied) CheckMark(dl, ImVec2(mid.x, mid.y - 22 * k), 8 * k, band, Px(3.5f));
                Tag(dl, ImVec2(mid.x - 70 * k, mid.y - (applied ? 12 : 16) * k), band, line.text.c_str(), taken, true);
                ImGui::PopFont();
            }
        }

        if (!st.focus && st.gameBake) {
            const auto& preview=*st.gameBake;
            auto point=[&](size_t i) { const auto& q=preview.pts[i]; return P(q.x,q.z); };
            for (size_t i=0; i<preview.coverage.size(); ++i) {
                const auto& tri=preview.coverage[i];
                const bool extra=i<preview.extraCoverage.size() && preview.extraCoverage[i];
                auto u=point(tri[0]), v=point(tri[1]), w=point(tri[2]);
                dl->AddTriangleFilled(u,v,w,extra ? IM_COL32(247,115,23,115) : IM_COL32(16,150,129,68));
                dl->AddTriangle(u,v,w,extra ? IM_COL32(165,58,8,205) : IM_COL32(13,98,91,155),Px(1));
            }
            size_t part=0;
            for (size_t i=0;i<preview.pts.size();++i) {
                while (part<preview.parts.size() && i==preview.parts[part].end) ++part;
                char tag;
                const auto colour=part<preview.parts.size() ? FeatureCol(kColourNames[preview.parts[part].colour],&tag) : IM_COL32(70,255,211,255);
                // Each colour is its own road. Never draw a link the game will not make.
                const bool starts=!i || (part && part<preview.parts.size() && i==preview.parts[part-1].end);
                if (!starts && preview.road) {
                    dl->AddLine(point(i-1),point(i),kInk,Px(preview.parts.empty() ? 2.f : 5.f));
                    if (!preview.parts.empty()) dl->AddLine(point(i-1),point(i),colour,Px(2.5f));
                }
                dl->AddCircleFilled(point(i),4*k,kInk);
                dl->AddCircleFilled(point(i),2*k,colour);
            }
            for (size_t i:preview.extendedRows) if (i<preview.pts.size())
                dl->AddCircle(point(i),8*k,kInk,20,Px(2));
            size_t start=0;
            for (const auto& pad : preview.parts) {
                const auto p=point(start);
                Tag(dl,ImVec2(p.x+6*k,p.y+6*k),kInk,stake::kStickCol[pad.colour],taken,true);
                start=pad.end;
            }
        }
        if (!st.focus && !st.bakeFault.empty()) {
            for (size_t i=0;i<st.bakeFault.size();++i) {
                const auto& q=st.bakeFault[i];
                ImVec2 p=P(q.x,q.z);
                if (!st.bakeSpacingPairs || i%2) {
                    const auto& prev=st.bakeFault[i ? i-1 : st.bakeFault.size()-1];
                    dl->AddLine(P(prev.x,prev.z),p,kRed,Px(4));
                }
                dl->AddCircle(p,10*k,kRed,20,Px(2));
            }
        }
        // Input above can change multi in this frame. Share its current membership
        // between the two label passes and the drag ghosts.
        const selection::Membership drawnSelection(st.multi);
        if (in.design) {                                   // the sticks, numbered as the game numbers them
            Fade fd(dl, designA);
            Font f(fMonoBold, kSmall);
            for (int pass = 0; pass < 2; pass++) {         // the selected and hovered labels get their room first
                size_t idx = 0;
                for (auto& ft : in.design->f) {
                    if (mapOff(ft.area)) { idx += ft.pts.size(); continue; }   // hidden on the map: idx still counts its sticks
                    char tag; const ImU32 col = FeatureCol(ft, &tag);
                    for (size_t i = 0; i < ft.pts.size(); i++, idx++) {
                        const ImVec2 s = P(ft.pts[i].x, ft.pts[i].z);
                        if (!Inside(s, a, b)) continue;
                        const bool sel = idx == in.selected, hot = int(idx) == hover;
                        const bool inMany = many && drawnSelection.contains({ft.area, ft.pts[i].id});
                        const bool locked = ft.area >= 0 && (in.Locked(ft.area));
                        if (pass == 0) {
                            const float r = (sel || hot || inMany ? 6 : 4.2f) * k;
                            if (stake::InteriorPoint(ft, i)) {
                                PadDiamond(dl, s, r, locked ? Col(col, 0.4f) : col,
                                           col == IM_COL32(40, 40, 40, 255) ? IM_COL32_WHITE : kInk, Px(1.3f));
                            } else if (ft.unlinked) {
                                dl->AddCircleFilled(s, r, kPaper);
                                dl->AddCircle(s, r, locked ? Col(col, 0.4f) : col, 0, Px(2.0f));
                                dl->AddCircle(s, r + 2.5f * k, Col(kInk, 0.55f), 0, Px(1.0f));
                            } else {
                                dl->AddCircleFilled(s, r, locked ? Col(col, 0.4f) : col);
                                dl->AddCircle(s, r, col == IM_COL32(40, 40, 40, 255) ? IM_COL32(255, 255, 255, 255) : kInk, 0, Px(1.3f));
                                const bool capped = !ft.pad && !ft.closed && ((i == 0 && ft.capStart) || (i + 1 == ft.pts.size() && ft.capEnd));
                                if (capped) dl->AddRect(ImVec2(s.x - r - 2 * k, s.y - r - 2 * k), ImVec2(s.x + r + 2 * k, s.y + r + 2 * k), kInk, 0, 0, Px(1.6f));
                            }
                            if (sel) { dl->AddCircle(s, 10 * k, IM_COL32(255, 255, 255, 255), 0, Px(2)); dl->AddCircle(s, 12.5f * k, kRed, 0, Px(2.5f)); }
                            else if (inMany) { dl->AddCircle(s, 10 * k, IM_COL32(255, 255, 255, 255), 0, Px(2)); dl->AddCircle(s, 12.5f * k, kRampMark, 0, Px(2.5f)); }
                        }
                        if ((pass == 0) != (sel || hot || inMany)) continue;
                        char t[24];
                        const size_t num = ft.pts[i].n ? size_t(ft.pts[i].n) : i + 1;
                        if (ft.elementId) snprintf(t, sizeof t, "%s.%zu", ft.Code().c_str(), num);
                        else if (ft.unlinked) snprintf(t, sizeof t, "%cu%zu", tag, num);
                        else if (ft.chain > 0) snprintf(t, sizeof t, "%c%d.%zu", tag, ft.chain + 1, num);
                        else snprintf(t, sizeof t, "%c%zu", tag, num);
                        Tag(dl, ImVec2(s.x + 8 * k, s.y - 17 * k), sel ? kRed : kInk, t, taken, sel || hot || inMany);
                    }
                }
            }
        }

        if (in.design) {                                   // one ROUGH tag for each road in that stage, clear of the point names
            Fade fd(dl, designA);
            const auto word = l10n::Resolve(l10n::RoadRoughTag, fMonoBold);
            Font f(word.font, kSmall);
            const ImVec2 ts = ImGui::CalcTextSize(word.text);
            for (size_t fi = 0; fi < in.design->f.size(); ++fi) {
                const auto& ft = in.design->f[fi];
                if (!ft.rough || ft.pad || ft.unlinked || mapOff(ft.area)) continue;
                const auto* path = &ft.pts;
                if (st.curves && in.aligns) for (const auto& al : *in.aligns)
                    if (al.feature == fi && al.path.size() > 1) path = &al.path;
                bool placed = false;
                for (const auto& q : RoughSpots(*path)) {
                    const ImVec2 s = P(q.x, q.z);
                    for (const ImVec2 at : {ImVec2(s.x - ts.x * 0.5f, s.y + 8 * k), ImVec2(s.x - ts.x * 0.5f, s.y - 8 * k - ts.y),
                                            ImVec2(s.x + 10 * k, s.y - ts.y * 0.5f), ImVec2(s.x - 10 * k - ts.x, s.y - ts.y * 0.5f)}) {
                        if (!Inside(at, a, b) || !Inside(ImVec2(at.x + ts.x, at.y + ts.y), a, b)) continue;
                        if ((placed = Tag(dl, at, kRoughMapInk, word.text, taken))) break;
                    }
                    if (placed) break;
                }
            }
        }

        if (fleet.count && st.ppm >= 0.35 * k) {           // machine names fill the gaps left by survey work, close enough to read
            auto avoid = taken;
            auto keep = [&](double x, double z, float r) {
                const ImVec2 s = P(x, z);
                if (Inside(s, a, b)) avoid.push_back(vehicle_markers::Around(s, r * k, r * k));
            };
            if (in.design) for (auto& ft : in.design->f) if (!mapOff(ft.area)) for (auto& q : ft.pts) keep(q.x, q.z, 8);
            if (st.curves && in.aligns) for (auto& al : *in.aligns) if (!mapOff(al.area)) for (auto& r : al.rings) keep(r.p.x, r.p.z, 9);
            if (in.have) keep(in.px, in.pz, 17);
            vehicle_markers::DrawLabels(fleet, a, b, k, kSmall, avoid, [&](ImVec2 p, const char* s) {
                Tag(dl, p, IM_COL32(19, 79, 93, 255), s, taken, true);
            });
        }
        g_labelAlpha = 1;                                  // from here on: tool feedback and the sheet's furniture, solid
        if (in.have) {                                     // the player and where they look
            const ImVec2 s = P(in.px, in.pz);
            if (in.liveVehicles && in.liveVehicles->seated) DrawSeated(dl,*in.liveVehicles,s,k);
            else if (in.headingOk) {
                const float r = float(in.heading * 3.14159265358979 / 180.0);
                const ImVec2 f(std::sin(r), -std::cos(r)), n(-f.y, f.x);
                const ImVec2 tip(s.x + f.x * 14 * k, s.y + f.y * 14 * k), back(s.x - f.x * 4 * k, s.y - f.y * 4 * k);
                const ImVec2 l(s.x - f.x * 9 * k + n.x * 9 * k, s.y - f.y * 9 * k + n.y * 9 * k), rt(s.x - f.x * 9 * k - n.x * 9 * k, s.y - f.y * 9 * k - n.y * 9 * k);
                dl->AddTriangleFilled(tip, l, back, kRed); dl->AddTriangleFilled(tip, back, rt, kRed);
                const ImVec2 edge[4] = {tip, l, back, rt};
                dl->AddPolyline(edge, 4, IM_COL32(255, 255, 255, 255), ImDrawFlags_Closed, Px(1.5f));
            } else {
                dl->AddCircleFilled(s, 6 * k, kRed); dl->AddCircle(s, 6 * k, IM_COL32(255, 255, 255, 255), 0, Px(1.5f));
            }
        }

        // Reserve the scale bar before placing rig labels. Use this frame's
        // projection even when a selection zoom queues a new view.
        const double scaleLength = readout::Metres(turn::ScaleLength(readout::Length(160 * k / P.ppm)));
        const float scaleX = a.x + 14 * k, scaleY = b.y - 14 * k, scaleWidth = float(scaleLength * P.ppm);
        constexpr float scaleFontSize = 12.0f;
        char scaleText[32];
        snprintf(scaleText, sizeof scaleText, "%g %s", readout::Length(scaleLength), readout::Unit());
        float scaleTextWidth;
        {
            Font f(fMonoBold, scaleFontSize);
            scaleTextWidth = ImGui::CalcTextSize(scaleText).x;
        }
        st.scaleRect = ImVec4(scaleX - 8 * k, scaleY - 20 * k,
                              scaleX + scaleWidth + scaleTextWidth * 0.5f + 10 * k, scaleY + 9 * k);

        RigReadout rigReadout;
        if (st.vehicle) {                                  // VEHICLE: the design vehicle to scale, and the circle it turns round in
            const turn::Vehicle& veh = VehicleOf(in);
            const bool atMouse = !st.vPinned && hov && ImGui::IsMousePosValid() && held < 0 && !allShow;
            double cx = 0, cz = 0; bool show = true;
            if (st.vPinned) { cx = st.vx; cz = st.vz; }
            else if (atMouse) { cx = P.X(mouse.x); cz = P.Z(mouse.y); }
            else if (in.have) { cx = in.px; cz = in.pz; }
            else show = false;
            if (show && st.sweep) DrawRig(dl, P, in, st, {cx, cz}, rigReadout);
            else if (show) {
                double ang = st.vAngle;
                if (!std::isfinite(ang)) {                 // along the nearest road, else (pinned) as it was, else the way you face or last dragged
                    double dx = 0, dz = 0;
                    if (NearestRoadDir(in, cx, cz, std::max(12.0, 30 * k / st.ppm), &dx, &dz)) ang = std::atan2(dz, dx);
                    else if (st.vPinned) ang = st.vShown;
                    else if (!atMouse && in.headingOk) { const double h = in.heading * turn::kPi / 180; ang = std::atan2(-std::cos(h), std::sin(h)); }
                    else ang = st.vFree;
                }
                st.vShown = ang;
                const double fx = std::cos(ang), fz = std::sin(ang), nx = -fz, nz = fx;
                const double hl = veh.length / 2, hw = veh.width / 2, over = std::max(0.0, (veh.length - veh.wheelbase) / 2);
                auto VP = [&](double along, double side) { return P(cx + fx * along + nx * side, cz + fz * along + nz * side); };
                const auto* scanned = ScannedVehicle(in);
                const ImU32 vc = IM_COL32(30, 70, 150, 255);
                // the turn circle: everything the machine sweeps turning round at full lock (dashed)
                const double rs = turn::SweptRadius(veh);
                const ImVec2 c = P(cx, cz);
                const float rp = float(rs * st.ppm);
                if (rp > 3 * k && rp < 20000) {
                    const int segs = std::clamp(int(rp / (4 * k)), 24, 160) & ~1;
                    for (int i = 0; i < segs; i += 2) {
                        const double t0 = 2 * turn::kPi * i / segs, t1 = 2 * turn::kPi * (i + 1) / segs;
                        dl->AddLine(ImVec2(c.x + rp * float(std::cos(t0)), c.y + rp * float(std::sin(t0))),
                                    ImVec2(c.x + rp * float(std::cos(t1)), c.y + rp * float(std::sin(t1))), vc, Px(1.6f));
                    }
                }
                double nose = hl;
                if (scanned) {                             // its own outline, every frame in line
                    double at = 0, front = -1e9, back = 1e9;
                    for (const auto& s : scanned->sec) {
                        front = std::max(front, at + s.Front() - s.pivot); back = std::min(back, at + s.Back() - s.pivot);
                        at += s.next - s.pivot;
                    }
                    // Tracks turn about their own centre. Anything else sits centred, as the presets do.
                    at = scanned->steer == rig::Steer::Tracks ? 0 : -(front + back) / 2;
                    nose = at + front;
                    for (const auto& s : scanned->sec) {
                        std::vector<ImVec2> q;
                        for (auto p : s.hull) q.push_back(VP(at + p.x - s.pivot, p.z));
                        dl->AddConvexPolyFilled(q.data(), int(q.size()), Col(vc, 0.35f));
                        dl->AddPolyline(q.data(), int(q.size()), IM_COL32(255, 255, 255, 220), ImDrawFlags_Closed, Px(3.5f));
                        dl->AddPolyline(q.data(), int(q.size()), vc, ImDrawFlags_Closed, Px(1.8f));
                        for (double x : s.axles) dl->AddLine(VP(at + x - s.pivot, -s.tyre), VP(at + x - s.pivot, s.tyre), vc, Px(1.5f));
                        at += s.next - s.pivot;
                    }
                } else {
                    const ImVec2 q[4] = {VP(-hl, -hw), VP(hl, -hw), VP(hl, hw), VP(-hl, hw)};
                    dl->AddConvexPolyFilled(q, 4, Col(vc, 0.35f));
                    dl->AddPolyline(q, 4, IM_COL32(255, 255, 255, 220), ImDrawFlags_Closed, Px(3.5f));
                    dl->AddPolyline(q, 4, vc, ImDrawFlags_Closed, Px(1.8f));
                }
                if (scanned) {
                } else if (!turn::Pivots(veh)) {           // the axles, and an arrow at the front
                    dl->AddLine(VP(-hl + over, -hw), VP(-hl + over, hw), vc, Px(1.5f));
                    dl->AddLine(VP(hl - over, -hw), VP(hl - over, hw), vc, Px(1.5f));
                } else {                                   // tracks
                    dl->AddLine(VP(-hl, -hw * 0.45), VP(hl, -hw * 0.45), vc, Px(1.2f));
                    dl->AddLine(VP(-hl, hw * 0.45), VP(hl, hw * 0.45), vc, Px(1.2f));
                }
                const ImVec2 tip = VP(nose + std::min(1.5, veh.length * 0.2), 0), l = VP(nose, -hw * 0.6), r = VP(nose, hw * 0.6);
                dl->AddTriangleFilled(tip, r, l, vc);
                const auto description = l10n::Compose(fMonoBold,[&](l10n::Sentence& tr) {
                    const auto name = VehicleCaption(tr,veh);
                    const auto length = PreviewNumber(readout::Length(veh.length),"%.1f");
                    const auto width = PreviewNumber(readout::Length(veh.width),"%.1f");
                    if (turn::Pivots(veh)) return tr(l10n::PlotPivot,{name,length,width,readout::Unit()});
                    return tr(l10n::PlotRadius,{name,length,width,readout::Unit(),PreviewNumber(readout::Length(turn::MinRadius(veh)),"%.1f")});
                });
                const float off = std::max(rp, 20 * k) * 0.7071f;
                // A mod's full name can be long: slide its line back inside the right edge.
                auto label = [&](float y, const l10n::Line& line) {
                    Font f(line.font, kSmall);
                    const float x = c.x + off + 4 * k, wide = ImGui::CalcTextSize(line.text.c_str()).x + 6 * k;
                    const bool clipped = x < b.x && x + wide > b.x;
                    ReadingTag(dl, ImVec2(clipped ? std::max(a.x + 6 * k, b.x - wide) : x, y), vc, line, taken);
                };
                label(c.y + off, description);
                const auto circle = l10n::Compose(fMonoBold,[&](l10n::Sentence& tr) {
                    return tr(l10n::PlotTurn,{PreviewNumber(readout::Length(2 * rs),"%.1f"),readout::Unit(),
                        st.vPinned ? tr(l10n::PlotPinned) : "",std::isfinite(st.vAngle) ? tr(l10n::PlotManual) : ""});
                });
                label(c.y + off + 17 * k, circle);
            }
        }

        if (held >= 0) {                                   // the stick on its way: legs, ghost, snap target, readout
            const auto& ft = in.design->f[heldFeature];
            char tag; const ImU32 col = FeatureCol(ft, &tag);
            const size_t n = stake::Ring(ft), i = heldPoint;
            const ImVec2 from = P(st.drag.x, st.drag.z), to = P(toX, toZ);
            const bool ring = (ft.pad || ft.closed) && n > 2, inside = i >= n;   // a stick inside a pad has no outline legs; a loop road closes
            if (stake::Trimmed(ft)) {                      // a trimmed pad: its legs on the kept outline
                for (auto& lg : stake::Legs(ft))
                    if (size_t(lg.first) == i || size_t(lg.second) == i) {
                        const stake::P& q = ft.pts[size_t(lg.first) == i ? lg.second : lg.first];
                        dl->AddLine(P(q.x, q.z), to, Col(kInk, 0.55f), Px(2));
                    }
            } else {
                if (!inside && (i > 0 || ring)) { const stake::P& q = ft.pts[(i + n - 1) % n]; dl->AddLine(P(q.x, q.z), to, Col(kInk, 0.55f), Px(2)); }
                if (!inside && (i + 1 < n || ring)) { const stake::P& q = ft.pts[(i + 1) % n]; dl->AddLine(to, P(q.x, q.z), Col(kInk, 0.55f), Px(2)); }
            }
            dl->AddLine(from, to, kRed, Px(1.5f));
            dl->AddCircle(from, 8 * k, kRed, 0, Px(1.5f));
            dl->AddCircleFilled(to, 6.5f * k, Col(col, 0.7f));
            dl->AddCircle(to, 6.5f * k, IM_COL32(255, 255, 255, 255), 0, Px(2));
            if (snap.point || snap.ring) {
                dl->AddCircle(to, 13 * k, kRed, 0, Px(2.5f));
                const auto target = snap.point ? l10n::Format(l10n::PlotSnapPoint,fMonoBold,{PreviewNumber(readout::Length(snap.point->y))})
                    : l10n::Format(l10n::PlotSnapRing,fMonoBold,{snap.on->name,std::to_string(snap.ring->num),snap.ring->tag});
                ReadingTag(dl, ImVec2(to.x + 16 * k, to.y - 22 * k), kRed, target, taken);
            }
            if (st.drag.many) {                            // the rest of the selection on its way by the same offset
                const double ox = toX - st.drag.x, oz = toZ - st.drag.z;
                for (auto& fo : in.design->f) for (auto& q : fo.pts) {
                    if (&q == &ft.pts[i] || !drawnSelection.contains({fo.area, q.id})) continue;
                    const ImVec2 g0 = P(q.x, q.z), g1 = P(q.x + ox, q.z + oz);
                    dl->AddLine(g0, g1, Col(kRed, 0.7f), Px(1.3f));
                    dl->AddCircleFilled(g1, 5 * k, Col(FeatureCol(fo, &tag), 0.7f));
                    dl->AddCircle(g1, 5 * k, IM_COL32(255, 255, 255, 255), 0, Px(1.5f));
                }
            }
            const auto moved = l10n::Compose(fMonoBold,[&](l10n::Sentence& tr) {
                return tr(l10n::PlotMoved,{PreviewNumber(readout::Length(toX + in.e0)),PreviewNumber(readout::Length(-toZ + in.n0)),
                    PreviewNumber(readout::Length(std::hypot(toX-st.drag.x,toZ-st.drag.z))),readout::Unit(),
                    st.drag.many ? tr(in.independent ? l10n::PlotPoints : l10n::PlotSticks,{std::to_string(st.multi.size())}) : ""});
            });
            ReadingTag(dl, ImVec2(to.x + 16 * k, to.y + 10 * k), kInk, moved, taken);
        }

        if (allShow) {                                     // the whole design on its way: a ghost of every line and stick
            const ImVec2 from = P(st.all.x, st.all.z), to = P(st.all.x + allDx, st.all.z + allDz);
            for (auto& ft : in.design->f) {
                char tag; const ImU32 col = FeatureCol(ft, &tag);
                for (auto& lg : stake::Legs(ft)) {
                    const auto &u = ft.pts[lg.first], &w = ft.pts[lg.second];
                    const ImVec2 p = P(u.x + allDx, u.z + allDz), q = P(w.x + allDx, w.z + allDz);
                    if (!Outside(p, q, a, b)) dl->AddLine(p, q, Col(col, 0.6f), Px(2.5f));
                }
                for (auto& q : ft.pts) {
                    const ImVec2 sp = P(q.x + allDx, q.z + allDz);
                    if (!Inside(sp, a, b)) continue;
                    dl->AddCircleFilled(sp, 4.5f * k, Col(col, 0.6f));
                    dl->AddCircle(sp, 4.5f * k, IM_COL32(255, 255, 255, 230), 0, Px(1.5f));
                }
            }
            dl->AddLine(from, to, kRed, Px(1.5f));
            dl->AddCircle(from, 8 * k, kRed, 0, Px(1.5f));
            const auto delta = l10n::Compose(fMonoBold,[&](l10n::Sentence& tr) {
                return tr(l10n::PlotDelta,{PreviewNumber(readout::Length(allDx),"%+.2f"),
                    PreviewNumber(readout::Length(-allDz),"%+.2f"),PreviewNumber(readout::Length(std::hypot(allDx,allDz))),
                    readout::Unit(),allCut ? tr(l10n::PlotEdge) : ""});
            });
            ReadingTag(dl, ImVec2(to.x + 16 * k, to.y + 10 * k), allCut ? kRed : kInk, delta, taken);
        }

        {                                                  // grid labels
            Fade fd(dl, annA, true);
            Font f(fMono, 12.0f);
            char t[32];
            const char* const fmt = readout::Length(gstep) < 1 ? "%c %.1f" : "%c %.0f";
            for (double E = std::ceil((view.x0 + in.e0) / gstep) * gstep; E <= view.x1 + in.e0; E += gstep) {
                const float x = std::floor(P(E - in.e0, 0).x);
                snprintf(t, sizeof t, fmt, 'E', readout::Length(E));
                if (x < b.x - 100 * k) dl->AddText(ImVec2(x + 3 * k, a.y + 2 * k), kMuted, t);
            }
            for (double N = std::ceil((in.n0 - view.z1) / gstep) * gstep; N <= in.n0 - view.z0; N += gstep) {
                const float y = std::floor(P(0, in.n0 - N).y);
                snprintf(t, sizeof t, fmt, 'N', readout::Length(N));
                if (y > a.y + 30 * k && y < b.y - 56 * k) dl->AddText(ImVec2(a.x + 4 * k, y - 14 * k), kMuted, t);
            }
        }
        // Keep draft geometry under controls whose backgrounds are submitted
        // to this draw list, including ImGui's child-window decorations.
        ImDrawListSplitter draftLayers;
        // A branch can also start from this popup later in the same frame.
        const bool splitDraft = st.pen.kind != 0 || ImGui::IsPopupOpen("##roadsegment");
        if (splitDraft) { draftLayers.Split(dl, 2); draftLayers.SetCurrentChannel(dl, 1); }
        {                                                  // north arrow
            const ImVec2 c(b.x - 24 * k, a.y + 36 * k);
            dl->AddCircleFilled(c, 18 * k, IM_COL32(246, 236, 196, 235));
            dl->AddCircle(c, 18 * k, kInk, 0, Px(1.3f));
            dl->AddTriangleFilled(ImVec2(c.x, c.y - 15 * k), ImVec2(c.x, c.y + 4 * k), ImVec2(c.x - 7 * k, c.y + 9 * k), kRed);
            dl->AddTriangleFilled(ImVec2(c.x, c.y - 15 * k), ImVec2(c.x + 7 * k, c.y + 9 * k), ImVec2(c.x, c.y + 4 * k), kInk);
            Font f(fBlack, kCaps);
            const ImVec2 ts = ImGui::CalcTextSize("N");
            dl->AddText(ImVec2(std::floor(c.x - ts.x * 0.5f), a.y + 2 * k), kInk, "N");
        }
        {                                                  // legend: each colour, its kind and sticks; click: show / hide in the world
            Font f(fMonoBold, kSmall);
            const float lh = std::floor(18 * k), sw = 11 * k;
            int rows = 0; float w = 0;
            using namespace l10n;
            std::map<int,Line> t;
            auto lineWidth = [](const Line& line) {
                return line.font->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, 0, line.text.c_str()).x;
            };
            auto legendText = [&](ImVec2 pos, ImU32 ink, const Line& line) {
                dl->AddText(line.font, ImGui::GetFontSize(), pos, ink, line.text.c_str());
            };
            const int start = pageSize * st.legendPage;
            const int end = std::min(start + pageSize, int(visibleRows.size()));
            st.legend.clear();
            st.legendBounds = {};
            st.legendLocked = 0;
            for (int row = start; row < end; ++row) {
                const int i = visibleRows[row];
                const bool lk = in.Locked(i);
                const char* nm = nameFor(i);
                const auto& g = grp[i];
                const char* owner = i >= 0 && i < 8 ? in.owners[i] : nullptr;
                const bool manual = slots::NativeFlag(in.manualPaths, i) != 0;
                const auto code = in.independent ? SlotLabel(in,i) : std::string(kColourNames[i & 7]);
                t[i] = Compose(ImGui::GetFont(), [&](Sentence& tr) {
                    std::string role;
                    if (!in.independent && in.fromSticks && i >= 0 && i < 8) {
                        if (in.curveRoles.guideFor[i]) role += "  " + tr(LegendGrading);
                        if (in.curveRoles.targetFor[i]) role += "  " + tr(LegendGuide);
                    }
                    if (!tr.index) return LegendLabel(i,g,in.worldHide.Has(i),lk,owner,nm,mapOff(i),manual,code.c_str()) + role;
                    auto line = design_names::Title(code.c_str(), nm ? nm : "") + " ";
                    line += tr(!g.sticks ? LegendEmpty : g.pads && g.roads ? LegendBoth : g.pads ? LegendPad : LegendRoad);
                    line += "  " + std::to_string(g.sticks);
                    if (manual) line += "  [M]";
                    if (mapOff(i)) line += tr(LegendOffMap);
                    if (in.worldHide.Has(i)) line += tr(LegendOffWorld);
                    if (lk) line += tr(LegendLock);
                    if (owner) line += tr(LegendEdit, {owner});
                    return line + role;
                });
                w = std::max(w, lineWidth(t[i])); rows++;
            }
            st.legendHead = ImVec4(0, 0, 0, 0);
            if (rows && !st.focus) {                       // a header row first: COLOURS, and a click folds the list away
                const auto count = std::to_string(totalSticks);
                auto head = Compose(ImGui::GetFont(), [&](Sentence& tr) {
                    if (pages > 1) return st.legendFolded ? tr(LegendPages, {std::to_string(visibleRows.size())})
                        : tr(LegendPage, {std::to_string(st.legendPage + 1), std::to_string(pages)});
                    if (!st.legendFolded) return tr(in.independent ? LegendElements : LegendColours);
                    return tr(in.independent ? LegendFoldPoints : LegendFoldStakes,
                              {std::to_string(rows), count, tr.index || totalSticks == 1 ? "" : "s"});
                });
                auto totalLine = Compose(ImGui::GetFont(), [&](Sentence& tr) {
                    return tr(in.independent ? LegendPoints : LegendStakes, {count, tr.index || totalSticks == 1 ? "" : "s"});
                });
                const float hw = lineWidth(head), tw = lineWidth(totalLine);
                if (st.legendFolded) w = hw - sw - 6 * k;
                else w = std::max(w, std::max(hw, tw) - sw - 6 * k);
                const int shown = st.legendFolded ? 0 : (rows + 1);   // +1 for Total row (#31)
                const float extraGap = st.legendFolded ? 0.0f : std::floor(4 * k);
                const ImVec2 o(a.x + 8 * k, a.y + 8 * k), e(o.x + sw + 18 * k + w, o.y + (shown + 1) * lh + 10 * k + extraGap);
                dl->AddRectFilled(o, e, IM_COL32(246, 236, 196, 235), 3);
                dl->AddRect(o, e, Col(kInk, 0.6f), 3);
                float y = o.y + 5 * k;
                st.legendBounds = ImVec4(o.x, o.y, e.x, e.y);
                st.legendHead = ImVec4(o.x, o.y, e.x, y + lh);
                if (Inside(mouse, ImVec2(o.x, o.y), ImVec2(e.x, y + lh))) dl->AddRectFilled(ImVec2(o.x + 2 * k, y), ImVec2(e.x - 2 * k, y + lh), Col(kInk, 0.10f));
                legendText(ImVec2(o.x + 6 * k, y + 1 * k), kMuted, head);
                y += lh;
                if (!st.legendFolded) {
                    for (int row = start; row < end; ++row) {
                        const int i = visibleRows[row];
                        const bool off = in.worldHide.Has(i), lk = in.Locked(i);
                        const ImU32 c = SlotColour(in, i);
                        st.legend[i] = ImVec4(o.x, y, e.x, y + lh); st.legendBox = o.x + sw + 9 * k;
                        if (st.addColour == i) dl->AddRect(ImVec2(o.x + 2 * k, y), ImVec2(e.x - 2 * k, y + lh), kInk, 2, 0, Px(1.5f));
                        if (Inside(mouse, ImVec2(o.x, y), ImVec2(e.x, y + lh))) dl->AddRectFilled(ImVec2(o.x + 2 * k, y), ImVec2(e.x - 2 * k, y + lh), Col(kInk, 0.10f));
                        const float cy = y + lh * 0.5f;
                        if (off) dl->AddRect(ImVec2(o.x + 6 * k, cy - 5 * k), ImVec2(o.x + 6 * k + sw, cy + 5 * k), c, 0, 0, Px(2));
                        else {
                            dl->AddRectFilled(ImVec2(o.x + 6 * k, cy - 5 * k), ImVec2(o.x + 6 * k + sw, cy + 5 * k), c);
                            dl->AddRect(ImVec2(o.x + 6 * k, cy - 5 * k), ImVec2(o.x + 6 * k + sw, cy + 5 * k), kInk);
                        }
                        if (lk) {                                  // locked: a small padlock over the swatch's corner
                            st.legendLocked |= 1u << i;
                            const ImVec2 lb(o.x + 6 * k + sw - 3 * k, cy + 1 * k);   // the lock's body, bottom right of the swatch
                            dl->AddRectFilled(ImVec2(lb.x - 1 * k, lb.y - 1 * k), ImVec2(lb.x + 8 * k, lb.y + 7 * k), IM_COL32(246, 236, 196, 255));
                            dl->AddRectFilled(lb, ImVec2(lb.x + 7 * k, lb.y + 6 * k), kInk, 1);
                            dl->PathArcTo(ImVec2(lb.x + 3.5f * k, lb.y), 2.5f * k, 3.14159f, 2 * 3.14159f);
                            dl->PathStroke(kInk, 0, Px(1.5f));
                        }
                        if (mapOff(i)) dl->AddLine(ImVec2(o.x + 4 * k, cy + 6 * k), ImVec2(o.x + 8 * k + sw, cy - 6 * k), kInk, Px(1.5f));   // map off: struck through
                        legendText(ImVec2(o.x + sw + 12 * k, y + 1 * k), off || lk || mapOff(i) ? kMuted : kInk, t[i]);
                        y += lh;
                    }
                    // #31: Total stakes footer row
                    dl->AddLine(ImVec2(o.x + 6 * k, y + 1 * k), ImVec2(e.x - 6 * k, y + 1 * k), Col(kInk, 0.35f), Px(1));
                    y += extraGap;
                    legendText(ImVec2(o.x + 6 * k, y + 1 * k), kInk, totalLine);
                }
            }
        }
        ImGui::SetNextWindowPos(st.overlapAt,ImGuiCond_Appearing);
        if (in.independent && ImGui::BeginPopup("##overlap")) {
            ImGui::TextUnformatted(l10n::Display("Choose a point").get());
            for (const auto& ref : st.overlap) {
                const size_t idx=stakeOf(ref);
                size_t fi=0, pi=0;
                if (!in.design || mapOff(ref.area) || !in.design->At(idx,&fi,&pi)) continue;
                const auto& f=in.design->f[fi];
                const auto& q=f.pts[pi];
                char line[128];
                snprintf(line,sizeof line,"%s point %d   %.2f %s%s%s##%u",f.Code().c_str(),q.n,
                    readout::Length(q.y),readout::Unit(),BakedPad(in,fi) ? "  Baked" : "",
                    in.Locked(f.area) ? "  Locked" : "",q.id);
                if (commands::Target("map overlap pick", ImGui::Selectable(line,idx==in.selected))) {
                    st.multi.clear();
                    stickEvent(MapEvent::Select,idx);
                }
                if (ImGui::IsItemHovered()) dl->AddCircle(P(q.x,q.z),12*k,kRed,0,Px(2));
            }
            ImGui::EndPopup();
        }
        auto continueFrom=[&](const stake::Feature& road,const std::vector<StickRef>& refs,double x,double z) {
            if (!in.continuation || refs.empty()) return;
            const auto plan=in.continuation(road.elementId,refs.front().id,refs.size()==2 ? refs.back().id : 0,x,z);
            if (commands::Hit("point continue", ImGui::MenuItem(l10n::Display("Continue from here", true).get(),nullptr,false,plan.error.empty()))) {
                MapEvent e{MapEvent::ContinueRoad};
                e.area=road.area; e.elementId=road.elementId; e.refs=refs; e.x=x; e.z=z;
                e.pts={{plan.start.x,plan.start.z,plan.start.y}};
                e.road=plan.branch;
                e.warning=plan.moved ? "Control point off the road. Preview uses the nearby curve." : "";
                st.continueRoad=std::move(e);
                st.placeStick=st.moveAll=false;
                st.connectFrom={};
                st.multi.clear();
            }
            if (!plan.error.empty()) ImGui::TextUnformatted(l10n::Display(plan.error.c_str()).get());
        };
        if (continuing && st.continueRoad) {
            auto& e=*st.continueRoad;
            const auto& from=e.pts.front();
            const auto start=P(from.x,from.z);
            dl->AddCircle(start,9*k,kRed,0,Px(2));
            if (!e.warning.empty()) {
                const auto control=P(e.x,e.z);
                Dashed(dl,control,start,kMuted,Px(1.5f),Px(4),Px(3));
                dl->AddCircle(control,5*k,kMuted);
            }
            const double x=P.X(mouse.x), z=P.Z(mouse.y);
            float ground=0;
            if (hov && !onCard && !onBank && !onLegend) {
                const bool height=in.ground && in.ground(float(x),float(z),&ground) && std::isfinite(ground);
                Dashed(dl,start,mouse,kRed,Px(2),Px(7),Px(5));
                Font font(fMonoBold,kSmall);
                const auto prompt = l10n::Compose(fMonoBold,[&](l10n::Sentence& tr) {
                    return tr(e.road ? l10n::PlotBranch : l10n::PlotExtend,{PreviewNumber(readout::Length(from.y)),readout::Unit(),
                        height ? LengthField(ground,"%.2f") : tr(l10n::UiOtherNoGroundHeight)});
                });
                ReadingTag(dl,ImVec2(mouse.x+12*k,mouse.y-28*k),kRed,prompt,taken);
                Tag(dl,ImVec2(mouse.x+12*k,mouse.y+3*k),kRed,
                    l10n::Display(e.warning.empty() ? "Click to place. Right-click cancels." :
                    "Control point is off the road. Click to accept the nearby join and place.").get(),taken,true);
                if (height && released && (primary || (ImGui::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0]<=16*k*k &&
                    !io.KeyCtrl && !io.KeyShift && !io.KeyAlt))) {
                    e.pts.push_back({x,z,ground});
                    st.events.push_back(std::move(e));
                    st.continueRoad.reset();
                }
            }
        }
        // Unified readout + editable Properties palette is drawn in ##selpanel below (st.cardRect mirrors it).
        if (st.connectFrom.Ok() && in.design) {
            const size_t fs = stakeOf(st.connectFrom);
            size_t ffi = 0, fpi = 0;
            if (fs != size_t(-1) && in.design->At(fs, &ffi, &fpi)) {
                const auto& fq = in.design->f[ffi].pts[fpi];
                const ImVec2 from = P(fq.x, fq.z);
                Dashed(dl, from, mouse, kRed, Px(2.0f), Px(7), Px(5));
                dl->AddCircle(from, 9 * k, kRed, 0, Px(2.0f));
                Font f(fMonoBold, kSmall);
                Tag(dl, ImVec2(mouse.x + 12 * k, mouse.y - 18 * k), kRed, l10n::Display(in.independent ? "Click a road point to connect. Right-click cancels." : "Click a same-colour stick to connect. Ctrl+D or right-click cancels.").get(), taken, true);
            } else st.connectFrom = {};
        }
        // ---- the road menu (right-click on a road between two points). It selects and changes nothing until a row is
        // chosen. The leg is looked up again every frame, so a road that changed underneath offers nothing.
        ImGui::PushStyleColor(ImGuiCol_PopupBg, kPaper);
        ImGui::PushStyleColor(ImGuiCol_Border, kInk);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Col(kInk, 0.10f));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, Col(kInk, 0.22f));
        if (ImGui::BeginPopup("##roadsegment")) {
            roadtools::Leg leg;
            if (in.design && st.segment.size() == 2) leg = roadtools::FindLeg(*in.design, st.segment[0], st.segment[1]);
            if (leg && (!roadtools::SamePlace(leg.road->pts[leg.from], st.segmentAt[0]) ||
                        !roadtools::SamePlace(leg.road->pts[leg.to], st.segmentAt[1]))) leg = {};
            auto note = [](const char* text) { ImGui::TextUnformatted(l10n::Display(text).get()); };
            auto row = [](const char* label, bool on = true) {
                return ImGui::MenuItem(l10n::Display(label, true).get(), nullptr, false, on);
            };
            if (!leg) note("Road order changed. Pick the segment again.");
            else {
                const auto& road = *leg.road;
                const bool locked = in.Locked(road.area);
                auto number = [&](size_t i) { return std::to_string(road.pts[i].n ? road.pts[i].n : int(i) + 1); };
                const auto shape = in.roadShape ? in.roadShape(leg.feature) : MapInput::RoadShape{};
                l10n::ShowLine(l10n::PropMenuLeg, {SlotLabel(in, road.area), number(leg.from), number(leg.to),
                    PreviewNumber(readout::Length(RoadChain(road, shape, st.branchPoint.x, st.branchPoint.z)), "%.1f"), readout::Unit()});
                // Select the nearer end, as a click on it would. Properties and Profile follow the selection.
                auto choose = [&] {
                    const StickRef end = st.branchT < 0.5 ? leg.From() : leg.To();
                    st.multi.clear(); st.focus = false;
                    stickEvent(MapEvent::Select, stakeOf(end));
                    return end;
                };
                auto properties = [&](PropTab tab, PropGoal::Field field = PropGoal::None) {
                    st.propGoal = {choose(), tab, field, ImGui::GetTime() + 2, st.segment, st.branchT};
                    st.panelOpen = true;
                };
                if (in.Shared(road)) OwnerNote(in, road, 250 * k);
                else if (locked) {
                    note("Unlock the road first.");
                    if (row("Unlock road", st.edit || localColours)) {
                        MapEvent e{MapEvent::LockColour}; e.elementId = road.elementId; e.area = road.area; st.events.push_back(e);
                    }
                }
                if (row("Edit segment", !locked)) properties(PropTab::Segment);
                if (row("Edit entire road", !locked)) properties(PropTab::Road);
                if (row("Select entire road", st.edit && !locked)) {   // every point, ready to move or edit together
                    std::vector<StickRef> all;
                    for (const auto& q : road.pts) if (q.id) all.push_back({road.area, q.id});
                    choose();
                    if (all.size() >= 2) st.multi = std::move(all);
                    st.addColour = road.area;
                }
                if (row("View profile here", !locked)) {
                    st.profileGoal = {choose(), PropTab::Point, PropGoal::None, ImGui::GetTime() + 2};
                    st.profileX = st.branchPoint.x; st.profileZ = st.branchPoint.z;
                    st.profileOpen = true;
                }
                ImGui::Separator();
                if (!st.edit) ImGui::TextDisabled("%s", l10n::Display(editHint).get());
                ImGui::BeginDisabled(!st.edit || locked);
                dtools::PlantPoint spot{};
                const std::string insert = roadtools::InsertSpot(*in.design, leg, st.branchT, in.minGap, in.independent, spot);
                if (row("Insert point here", insert.empty())) {
                    MapEvent e{MapEvent::PlantMany};       // the same request as Shift+click on a road
                    e.area = road.area; e.road = true; e.pts = {spot}; e.value = "insert";
                    e.name = std::string("Insert ") + SlotLabel(in, road.area) + " road point";
                    st.events.push_back(std::move(e));
                }
                if (!insert.empty()) note(insert.c_str());
                roadtools::Run run;
                std::string split;                         // Game stakes: why Split road is off
                int dest = -1;
                if (in.independent) continueFrom(road, st.segment, st.branchPoint.x, st.branchPoint.z);
                else {
                    const std::string why = roadtools::Plan(*in.design, st.segment, in.locked, 0, run);
                    if (!why.empty()) { if (!locked) note(why.c_str()); split = why; }
                    else {
                        dtools::PlantPoint bp{};
                        const std::string bwhy = roadtools::Branch(*in.design, run, st.branchT, in.minGap, bp);
                        if (commands::Hit("point branch same colour", row("Start same-colour branch here", bwhy.empty()))) {
                            MapEvent e{MapEvent::PathBranchSame}; e.area = road.area; e.refs = st.segment; e.x = bp.x; e.z = bp.z; e.y = bp.y;
                            st.events.push_back(e);
                        }
                        dest = dtools::FirstFreeColour(*in.design, -1, in.locked, &split);
                        if (commands::Hit("point start branch", row("Start branch here", dest >= 0 && bwhy.empty()))) {
                            PenStart(st, 1); st.pen.colour = dest; st.pen.draft.push_back(bp);
                        }
                        if (dest >= 0) l10n::ShowLine(l10n::PropNewRoad, {SlotLabel(in, dest)});
                        if (!bwhy.empty() && bwhy != insert) note(bwhy.c_str());
                    }
                }
                if (row("Set width...")) properties(PropTab::Segment, PropGoal::Width);
                if (in.independent && row("Set crossfall...")) properties(PropTab::Segment, PropGoal::Crossfall);
                ImGui::EndDisabled();
                ImGui::Separator();
                if (row("Save road to shelf...", st.edit && !locked)) {
                    st.savedRoads.open = true; st.savedRoads.showRecent = false;
                    choose();
                }
                {
                    // A preview only. Planting still needs Confirm bake, which checks the road again.
                    const char* block = BakePreviewBlock(st, in, road);
                    if (row("Preview bake...", !block)) st.events.push_back(WholeGameBake(in, leg.feature));
                    if (block) Tip(block);
                    else Tip(l10n::UiExtraPreviewWholeRoad);
                    block = BakePreviewBlock(st, in, road, true);
                    if (row("Preview section bake...", !block)) st.events.push_back(SectionGameBake(in, leg.feature, st.segment));
                    if (block) Tip(block);
                    else Tip(l10n::UiExtraPreviewSection);
                }
                // Rows that cut the road stay together at the end.
                ImGui::Separator();
                ImGui::BeginDisabled(!st.edit || locked);
                if (in.independent) {
                    if (commands::Hit("point break link", row("Break link here"))) {
                        MapEvent e{MapEvent::PathBreak}; e.refs = st.segment; st.events.push_back(e);
                    }
                } else {
                    if (commands::Hit("point break same colour", row("Break link here (same colour)", run.road != nullptr))) {
                        MapEvent e{MapEvent::PathBreak}; e.area = road.area; e.refs = st.segment; st.events.push_back(e);
                    }
                    if (run.road && dest >= 0) split = roadtools::SplitWhy(run, slots::NativeFlag(in.manualPaths, road.area));
                    if (commands::Hit("point split road", row("Split road (move later sticks)", run.road && dest >= 0 && split.empty()))) {
                        MapEvent e{MapEvent::SplitRoad}; e.refs = st.segment; e.area = dest; st.events.push_back(e);
                    }
                    if (run.road && !split.empty()) note(split.c_str());
                }
                ImGui::EndDisabled();
            }
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor(4);
        // ---- the stick menu (right-click on a stick)
        {
            ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(kPaper));
            ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(kInk));
            ImGui::PushStyleColor(ImGuiCol_Header, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.16f)));
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.10f)));
            ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.22f)));
            ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, Px(2));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8 * k, 8 * k));
            // #70: leave the map footer and the game's bottom tool bank clear, even in Focus.
            // Anchor the menu's measured corner on the roomier side of the original click.
            const float edge = 8 * k, gap = 4 * k;
            const float right = std::max(edge, disp.x - edge);
            const float bottom = std::max(edge, std::min(b.y, disp.y - 128 * k));
            const bool openLeft = st.ctxAt.x > (edge + right) * 0.5f;
            const bool openUp = st.ctxAt.y > (edge + bottom) * 0.5f;
            const float x = std::clamp(st.ctxAt.x + (openLeft ? -gap : gap), edge, right);
            const float y = std::clamp(st.ctxAt.y + (openUp ? -gap : gap), edge, bottom);
            ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always, ImVec2(openLeft ? 1.f : 0.f, openUp ? 1.f : 0.f));
            ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0),
                ImVec2(openLeft ? x - edge : right - x, openUp ? y - edge : bottom - y));
            if (ImGui::BeginPopup("##stickctx", ImGuiWindowFlags_HorizontalScrollbar)) {
                {                                          // scope: the font must pop before EndPopup
                    Font f(fLabel, kLabel);
                    size_t cfi = 0, cpi = 0;
                    const size_t cs = stakeOf(st.ctx);
                    if (cs == size_t(-1) || !in.design->At(cs, &cfi, &cpi)) ImGui::CloseCurrentPopup();
                    else {
                        const stake::Feature& cft = in.design->f[cfi]; const stake::P& cq = cft.pts[cpi];
                        const bool inSel = many && selection::Has(st.multi, st.ctx);
                        const std::vector<StickRef> target = inSel ? st.multi : std::vector<StickRef>{st.ctx};
                        const float rowW = 250 * k;
                        const auto header = l10n::Compose(fLabel,[&](l10n::Sentence& tr) {
                            if (inSel) return tr(in.independent ? l10n::PropSelectedPoints : l10n::PropSelectedSticks,{std::to_string(st.multi.size())});
                            return tr(l10n::PropSelectedOne,{SlotLabel(in,cft.area),std::to_string(cq.n ? cq.n : int(cpi)+1),
                                tr(cft.pad ? l10n::LegendPad : l10n::LegendRoad)});
                        });
                        PanelNote(header.text.c_str(),rowW,kMuted,header.font,true);
                        auto item = [&](const char* lab, bool on = true, bool keep = false) {
                            ImGui::BeginDisabled(!on);
                            const bool h = ImGui::Selectable(l10n::Display(lab, true).get(), false, keep ? ImGuiSelectableFlags_NoAutoClosePopups : 0, ImVec2(rowW, 0));
                            ImGui::EndDisabled();
                            return h && on;
                        };
                        char lab[96];
                        const bool locked = in.Locked(cft.area);
                        auto lockRow = [&] {
                            snprintf(lab, sizeof lab, locked ? "Unlock %s##cxL" : "Lock %s (stops edits)##cxL", SlotLabel(in, cft.area).c_str());
                            if (commands::Hit("point lock", item(lab, st.edit || localColours))) { MapEvent e{MapEvent::LockColour}; e.elementId = cft.elementId; e.area = cft.area; st.events.push_back(e); }
                        };
                        if (in.Shared(cft)) OwnerNote(in, cft, rowW);
                        else if (locked) lockRow();
                        else {           // locked: nothing else (no edit, no ramp, no select)
                        const bool road = !cft.pad && cq.id != 0;
                        const bool linkedRoad = road && !cft.unlinked;
                        // These open a panel and change nothing, so they work in View too. The point is already selected.
                        auto properties = [&](PropTab tab) {
                            if (!inSel) st.propGoal = {st.ctx, tab, PropGoal::None, ImGui::GetTime() + 2};
                            st.panelOpen = true; st.focus = false;
                        };
                        if (item("Open Properties##cxProp")) properties(PropTab::Point);
                        if (linkedRoad && !inSel && cft.pts.size() > 1) {
                            if (item("Edit entire road##cxWhole")) properties(PropTab::Road);
                            if (item("View profile here##cxProfile")) {
                                st.profileGoal = {st.ctx, PropTab::Point, PropGoal::None, ImGui::GetTime() + 2};
                                st.profileX = cq.x; st.profileZ = cq.z;
                                st.profileOpen = true; st.focus = false;
                            }
                        }
                        ImGui::Separator();
                        ImGui::BeginDisabled(!st.edit);
                        if (linkedRoad && cft.pts.size() > 1 && commands::Hit("point select road", item("Select entire road##cxRoad"))) {
                            st.multi.clear();
                            for (const auto& q : cft.pts) if (q.id) st.multi.push_back({cft.area, q.id});
                            if (st.multi.size() < 2) st.multi.clear();
                            st.addColour = cft.area;
                            stickEvent(MapEvent::Select, cs);
                        }
                        if (in.independent && road) continueFrom(cft,{st.ctx},cq.x,cq.z);
                        if (in.independent && !inSel && road) {
                            if (commands::Hit("point connect", item(st.edit ? "Connect to point...##cxPC" : "Connect to point (Edit only)##cxPC", st.edit))) {
                                st.connectFrom = st.ctx;
                                st.moveAll = st.placeStick = false;
                            }
                            if (!st.edit) Tip(editHint);
                            if (commands::Hit("point unlink", item("Unlink point##cxPA"))) {
                                MapEvent e{MapEvent::PathAutoSnap}; e.refs = {st.ctx}; st.events.push_back(e);
                            }
                        }
                        if (!inSel && (!in.independent || road)) {
                            if (linkedRoad) {
                                if (commands::Hit("point ramp from", item("Start a ramp from here##cx1")))
                                    ramp::Put(st.ramp, cft.area, cq.id, false);
                                const uint32_t from = st.ramp.area == cft.area && st.ramp.from ? st.ramp.from
                                    : in.stretches ? stretches::NextFrom(*in.stretches, cft.area) : 0;
                                const long fromIndex = ramp::Find(cft.pts, from);
                                if (fromIndex >= 0) {
                                    const bool hasInterior = std::abs(long(cpi) - fromIndex) > 1;
                                    if (commands::Hit("point ramp to", item("End a ramp here##cx2", hasInterior, true))) {
                                        ramp::Put(st.ramp, cft.area, from, false);
                                        ramp::Put(st.ramp, cft.area, cq.id, true);
                                    }
                                    if (!hasInterior) Tip(l10n::UiExtraRampNeedsInterior);
                                }
                            }
                            if (!in.independent && road) {
                                if (commands::Hit("point connect", item(st.edit ? "Connect to stick...##cxPC" : "Connect to stick (Edit only)##cxPC", st.edit))) st.connectFrom = st.ctx;
                                if (!st.edit) Tip(editHint);
                                if (commands::Hit("point auto snap", item(cft.unlinked ? "Re-enable auto-snap##cxPA" : "Disable auto-snap (unlink)##cxPA"))) {
                                    MapEvent e{MapEvent::PathAutoSnap}; e.area = cft.area; e.refs = {st.ctx}; e.road = cft.unlinked;
                                    st.events.push_back(e);
                                }
                                const bool isEnd = !cft.unlinked && !cft.closed && (cpi == 0 || cpi + 1 == cft.pts.size());
                                if (isEnd) {
                                    const bool capped = (cpi == 0 && cft.capStart) || (cpi + 1 == cft.pts.size() && cft.capEnd);
                                    if (commands::Hit("point cap", item(capped ? "Uncap endpoint (allow auto-append)##cxPK" : "Cap endpoint (stop auto-append)##cxPK"))) {
                                        MapEvent e{MapEvent::PathCap}; e.area = cft.area; e.refs = {st.ctx};
                                        st.events.push_back(e);
                                    }
                                    const bool tied = (cpi == 0 && cft.tieStartId) || (cpi + 1 == cft.pts.size() && cft.tieEndId);
                                    if (tied && commands::Hit("point detach junction", item("Detach T-junction##cxPD"))) {
                                        MapEvent e{MapEvent::PathDetachTie}; e.area = cft.area; e.refs = {st.ctx};
                                        st.events.push_back(e);
                                    }
                                }
                            }
                        }
                        if (linkedRoad && rvRoad == &cft && ramp::Full(st.ramp) && canApplyRamp()) {
                            const bool confirm = rampArmed;
                            if (commands::Hit("point ramp apply", MapButton(confirm ? "Apply ramp now##cxRamp" : "Apply ramp##cxRamp",
                                    ImVec2(rowW, 0), true, kCaps, std::floor(26 * k)))) {
                                applyMarks();
                                if (!rampBig || confirm) ImGui::CloseCurrentPopup();
                            }
                        }
                        ImGui::Separator();
                        snprintf(lab, sizeof lab, "Raise %.2g %s##cx3", readout::Length(in.editStep), readout::Unit());
                        if (commands::Hit("point raise", MenuValue(lab, l10n::UiMenuRaise, {PreviewNumber(readout::Length(in.editStep), "%.2g"), readout::Unit()}, item))) { MapEvent e{MapEvent::Heights}; e.y = in.editStep; e.refs = target; st.events.push_back(e); }
                        snprintf(lab, sizeof lab, "Lower %.2g %s##cx4", readout::Length(in.editStep), readout::Unit());
                        if (commands::Hit("point lower", MenuValue(lab, l10n::UiMenuLower, {PreviewNumber(readout::Length(in.editStep), "%.2g"), readout::Unit()}, item))) { MapEvent e{MapEvent::Heights}; e.y = -in.editStep; e.refs = target; st.events.push_back(e); }
                        if (commands::Hit("point ground", item(inSel ? "Snap the selection to the ground##cxG" : "Snap to the ground##cxG", bool(in.ground)))) { MapEvent e; if (GroundEvent(in, target, &e)) st.events.push_back(std::move(e)); }
                        if (inSel) {
                            snprintf(lab, sizeof lab, "Level the selection to %.2f##cx5", readout::Length(cq.y));
                            if (commands::Hit("point level selection", MenuValue(lab, l10n::UiMenuLevel, {PreviewNumber(readout::Length(cq.y))}, item))) { MapEvent e{MapEvent::Level}; e.y = cq.y; e.refs = target; st.events.push_back(e); }
                        }
                        snprintf(lab, sizeof lab, in.independent ? "Level this element to %.2f##cx6" : "Level this colour to %.2f##cx6", readout::Length(cq.y));
                        if (commands::Hit("point level colour", MenuValue(lab, in.independent ? l10n::UiMenuElement : l10n::UiMenuColour, {PreviewNumber(readout::Length(cq.y))}, item))) {
                            MapEvent e{MapEvent::Level}; e.y = cq.y;
                            for (auto& q : cft.pts) if (q.id) e.refs.push_back({cft.area, q.id});
                            st.events.push_back(e);
                        }
                        if (inSel) {                       // several sticks: click twice (the first arms it)
                            const bool armed = st.delArm == int(target.size());
                            snprintf(lab, sizeof lab, armed ? "Sure? delete %zu %s##cx7" : "Delete %zu %s (click twice)##cx7",
                                     target.size(), in.independent ? "points" : "sticks");
                            const auto message = in.independent
                                ? (armed ? l10n::UiMenuConfirmPoints : l10n::UiMenuDeletePoints)
                                : (armed ? l10n::UiMenuConfirmStakes : l10n::UiMenuDeleteStakes);
                            if (commands::Hit("point delete", MenuValue(lab, message, {std::to_string(target.size())}, item, true, true))) {
                                if (armed) { MapEvent e{MapEvent::DeleteMany}; e.refs = target; st.events.push_back(e); st.delArm = 0; ImGui::CloseCurrentPopup(); }
                                else { st.delArm = int(target.size()); st.delUntil = ImGui::GetTime() + 3; }
                            }
                        } else if (commands::Hit("point delete", item(in.independent ? "Delete point##cx7" : "Delete stick##cx7"))) { MapEvent e{MapEvent::DeleteMany}; e.refs = target; st.events.push_back(e); }
                        ImGui::EndDisabled();
                        ImGui::Separator();
                        // Previews only, as in the road menu. A selection bakes the stretch between its outermost points.
                        const bool oneRoad = inSel && linkedRoad && std::all_of(target.begin(), target.end(), [&](const StickRef& ref) {
                            return ref.area == cft.area && std::any_of(cft.pts.begin(), cft.pts.end(), [&](const auto& q) { return q.id == ref.id; });
                        });
                        if (oneRoad || (!inSel && (in.independent || (linkedRoad && cft.pts.size() > 1)))) {
                            const char* block = BakePreviewBlock(st, in, cft, oneRoad);
                            if (item(oneRoad ? "Preview section bake...##cxBake" : "Preview bake...##cxBake", !block))
                                st.events.push_back(oneRoad ? SectionGameBake(in, cfi, target) : WholeGameBake(in, cfi));
                            if (block) Tip(block);
                            else if (oneRoad) Tip(l10n::UiExtraPreviewSection);
                            else if (road) Tip(l10n::UiExtraPreviewWholeRoad);
                        }
                        lockRow();
                        if (commands::Hit("point zoom", item("Zoom to selection##cx8"))) zoomTo(target);
                        if (commands::Hit("point deselect", item("Select none##cx9"))) { st.multi.clear(); st.events.push_back(MapEvent{MapEvent::Select}); }
                        }
                    }
                }
                ImGui::EndPopup();
            }
            if (!listOpen) colourMenu();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(5);
        }

        if (!menuZoom.empty()) zoomTo(menuZoom);

        // ---- Unified movable CAD Properties palette (readout + editable parameters; drag header to move, double-click to re-dock)
        st.panelRect = {};
        if (!st.focus && !chosen.empty() && in.design) {
            const std::vector<selection::Found> found = selection::Resolve(*in.design, chosen);
            const float pw = std::floor(std::min((bankOnMap && !st.bankFloating ? 276 : 310) * k, size.x - 16 * k));
            const float top = a.y + 66 * k;
            const float room = b.y - 12 * k - top;
            if (!found.empty() && room > 70 * k) {
                bool lockedSel = false;
                for (auto& f1 : found) if (in.Locked(f1.ref.area)) lockedSel = true;
                const stake::Feature& pf = in.design->f[found[0].feature];
                const stake::P& pq = pf.pts[found[0].point];
                const bool single = found.size() == 1;
                if (st.delArm && (ImGui::GetTime() > st.delUntil || st.delArm != int(found.size()))) st.delArm = 0;
                const ImVec2 keep = ImGui::GetCursorScreenPos();
                const float defX = b.x - 12 * k - pw;
                const float px = std::clamp(defX + st.panelOffset.x, a.x + 8 * k, std::max(a.x + 8 * k, b.x - pw - 8 * k));
                const float py = std::clamp(top + st.panelOffset.y, a.y + 8 * k, std::max(a.y + 8 * k, b.y - 80 * k));
                float bottom = b.y - 12*k;
                if (bankOnMap && !st.bankFloating && !st.panelOffset.x && !st.panelOffset.y &&
                    bankE.x > px && bankO.y > py + 78*k) bottom = std::min(bottom,bankO.y-8*k);
                const float availH = std::max(70 * k, bottom - py);
                ImGui::SetCursorScreenPos(ImVec2(px, py));
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(IM_COL32(246, 236, 196, 245)));
                ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(kInk));
                ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImGui::ColorConvertU32ToFloat4(Col(kInk, 0.35f)));
                ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, Px(1.5f));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * k, 8 * k));
                ImGui::SetNextWindowSizeConstraints(ImVec2(pw, 0), ImVec2(pw, availH));
                if (ImGui::BeginChild("##selpanel", ImVec2(pw, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoNav)) {
                    const float inner = ImGui::GetContentRegionAvail().x;
                    char accentTag; const ImU32 accentCol = FeatureCol(pf, &accentTag);
                    {                                      // coloured left bar + draggable header
                        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
                        ImGui::GetWindowDrawList()->AddRectFilled(wp, ImVec2(wp.x + 5 * k, wp.y + ws.y), accentCol, 2);
                        const std::string nm = single ? (pf.name + "  #" + std::to_string(pq.n ? pq.n : int(found[0].point) + 1)) : selection::Name(*in.design, found);
                        auto caption = [&](l10n::Sentence& tr) { return single ? nm : l10n::result_text::Selection(tr, nm); };
                        const auto heading = l10n::Compose(fBlack, caption);
                        const float hw = CaptionWidth(st.panelOpen ? "Hide" : "Show");
                        const float hdrW = std::max(40 * k, inner - hw - 8 * k);
                        const ImVec2 h0 = ImGui::GetCursorScreenPos();
                        ImGui::InvisibleButton("##sphdr", ImVec2(hdrW, std::floor(22 * k)));
                        if ((hotkeys && commands::Take("properties dock")) || (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))) { st.panelOffset = {0, 0}; st.panelDrag = false; }
                        else if (ImGui::IsItemActivated() && ImGui::IsMouseClicked(0)) { st.panelDrag = true; st.panelDragMouse = io.MousePos; st.panelDragStart = st.panelOffset; }
                        if (st.panelDrag) {
                            if (ImGui::IsMouseDown(0)) st.panelOffset = ImVec2(st.panelDragStart.x + (io.MousePos.x - st.panelDragMouse.x), st.panelDragStart.y + (io.MousePos.y - st.panelDragMouse.y));
                            else st.panelDrag = false;
                        }
                        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
                            const auto tip = l10n::Compose(fLabel, [&](l10n::Sentence& tr) {
                                auto text = caption(tr);
                                if (!st.edit) text += "\n" + tr(guestStakes ? l10n::MapGuestEdit : l10n::PropEditPrompt);
                                return text + "\n" + tr(l10n::PropDockTip);
                            });
                            TipNow(tip.text.c_str(), false, tip.font);
                        }
                        ImGui::PushClipRect(h0,ImVec2(h0.x+hdrW,h0.y+22*k),true);
                        {
                            Font f(heading.font, kLabel);
                            ImGui::PushStyleColor(ImGuiCol_Text, kInk);
                            ImGui::RenderText(ImVec2(h0.x, h0.y + 2 * k), heading.text.c_str(), nullptr, false);
                            ImGui::PopStyleColor();
                        }
                        ImGui::PopClipRect();
                        ImGui::SameLine(0, 8 * k);
                        if (commands::Hit("properties fold", CaptionButton(st.panelOpen ? "Hide##sph" : "Show##sph", ImVec2(hw, 0), false, kCaps, std::floor(22 * k)))) st.panelOpen = !st.panelOpen;
                        Tip(st.panelOpen ? "Fold the Properties palette away." : "Show the Properties palette.");
                    }
                    if (st.panelOpen) {
                        const float sw = std::floor((inner - 3 * 4 * k) / 4);   // four steppers a row
                        bool first;
                        auto propertyRow = [&](const char* name, const char* value, ImU32 colour,
                                               float fontSize, bool rightAlign, ImFont* valueFace = nullptr) {
                            const float left = ImGui::GetCursorPosX();
                            float nameWidth = 0;
                            {
                                auto caption = l10n::Caption(name, fBold);
                                name = caption.text;
                                Font f(caption.font, kCaps);
                                nameWidth = ImGui::CalcTextSize(name).x;
                                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kMuted), "%s", name);
                            }
                            auto reading = valueFace ? l10n::Label{value, valueFace} : l10n::Caption(value, fMonoBold);
                            value = reading.text;
                            Font f(reading.font, fontSize);
                            const float valueWidth = ImGui::CalcTextSize(value).x;
                            const float gap = 8 * k;
                            if (nameWidth + gap + valueWidth <= inner) {
                                const float offset = rightAlign ? inner - valueWidth : nameWidth + gap;
                                ImGui::SameLine(left + offset);
                            }
                            const auto text = WrappedText(value, inner);
                            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colour), "%s", text.c_str());
                        };
                        auto dimValue = [&](l10n::Message msg, std::initializer_list<std::string_view> args) {
                            auto line = l10n::Format(msg,fLabel,args);
                            PanelNote(line.text.c_str(),inner,kMuted,line.font,true);
                        };
                        auto label = [&](const char* name, const char* value) {
                            propertyRow(name, value, kInk, kMono, false);
                        };
                        auto kvRow = [&](const char* name, const char* value, ImU32 colour = kInk) {
                            propertyRow(name, value, colour, kSmall, true);
                        };
                        // One linked road point has four scopes. Pads, loose points and several points keep one list.
                        const bool tabbed = single && pq.id && pf.area >= 0 && roadtools::LegCount(pf) > 0;
                        const size_t atPoint = found[0].point, inFeature = found[0].feature;
                        MapInput::Bend bi;
                        const bool isBend = single && !pf.pad && in.bend && in.bend(inFeature, atPoint, &bi) && bi.bend;
                        const double roadWidthNow = in.roadDefaultWidth ? in.roadDefaultWidth(pf) : in.roadWidth;
                        roadtools::Leg leg;
                        MapInput::RoadShape shape;
                        std::optional<PropTab> scope;          // shown on the map
                        size_t ownLegs = 0;
                        if (st.propGoal.point.Ok()) {
                            if (tabbed && st.propGoal.point == chosen.front()) {
                                // Wait for the host selection before resolving the picked leg against it.
                                st.propLeg = st.propGoal.leg; st.propLegAt = st.propGoal.fraction;
                                st.propTab = st.propGoal.tab; st.propField = st.propGoal.field; st.propGoal = {};
                            } else if (ImGui::GetTime() > st.propGoal.until) st.propGoal = {};
                        }
                        if (tabbed) {
                            if (hotkeys && st.edit && !lockedSel) {
                                if (const auto tab = PropTabFor(commands::pending)) st.propTab = *tab;
                                if (FoldedPropTool(commands::pending)) st.panelToolsOpen = true;
                            }
                            leg = roadtools::LegAt(*in.design, inFeature, atPoint, st.propLeg);
                            const std::vector<StickRef> shownLeg{leg.From(), leg.To()};
                            if (st.propLeg != shownLeg) { st.propLeg = shownLeg; st.propLegAt = 0.5; }
                            if (in.roadShape) shape = in.roadShape(inFeature);
                            PropMark marks[4];
                            for (size_t i = 0; i < roadtools::LegCount(pf); ++i) {
                                const uint32_t from = pf.pts[i].id, to = pf.pts[(i + 1) % pf.pts.size()].id;
                                const bool own = in.ownWidth && in.ownWidth(pf.area, from, to);
                                ownLegs += own;
                                if (i != atPoint && (i + 1) % pf.pts.size() != atPoint) continue;
                                marks[1].own |= own || stake::LegFall(pf.falls, from, to).mode != stake::FallMode::Automatic;
                                marks[1].warn |= (in.segmentWidth && settings_spec::RoadWidthWarning(in.segmentWidth(pf.area, from, to, roadWidthNow))) ||
                                    (in.banks && std::any_of(in.banks->begin(), in.banks->end(), [&](const auto& s) {
                                        return s.area == pf.area && s.FallSkipped(from, to); }));
                            }
                            marks[0].own = bi.radiusSet;
                            marks[0].warn = bi.requestedR > bi.R + 1e-6;
                            marks[2].own = ownLegs > 0;
                            marks[2].warn = settings_spec::RoadWidthWarning(roadWidthNow) != nullptr ||
                                (in.independent && pf.crown > 0 && !in.settings.roadCurves);
                            marks[3].own = bi.bankSet || bi.manual >= 0 || bi.vertical >= 0;
                            marks[3].warn = bi.smoothingOff;
                            scope = PropTabs(st, inner, marks);
                            // Say what the controls below change before any of them.
                            const auto number = [&](size_t i) { return std::to_string(pf.pts[i].n ? pf.pts[i].n : int(i) + 1); };
                            const double pointChain = RoadChain(pf, shape, pq.x, pq.z);
                            const auto ends = LegChain(leg, shape);
                            const auto affects = l10n::Compose(fBold, [&](l10n::Sentence& tr) {
                                const auto metres = [](double m) { return PreviewNumber(readout::Length(m), "%.1f"); };
                                switch (st.propTab) {
                                case PropTab::Segment: return tr(l10n::PropScopeSegment, {pf.name, number(leg.from), number(leg.to),
                                    metres(ends.first), metres(ends.second), readout::Unit()});
                                case PropTab::Road: return tr(l10n::PropScopeRoad, {pf.name, std::to_string(roadtools::LegCount(pf))});
                                case PropTab::Transitions: return tr(isBend ? l10n::PropScopeBend : l10n::PropScopeBreak, {number(atPoint), pf.name});
                                default: return tr(isBend ? l10n::PropScopePointBend : l10n::PropScopePoint, {number(atPoint), pf.name});
                                }
                            });
                            PanelNote(affects.text.c_str(), inner, kInk, affects.font, true);
                            if (st.propTab == PropTab::Segment) {
                                // Keep both legs reachable above the preview when the map toolbars wrap.
                                // Switching legs only changes the view, even on a locked road.
                                const size_t legs = roadtools::LegCount(pf);
                                if (in.segmentWidth && legs > 1) {
                                    ImGui::PushID(pf.area);
                                    ImGui::PushID(int(pq.id));
                                    bool firstLeg = true;
                                    for (size_t i = 0; i < legs; ++i) {
                                        const size_t next = (i + 1) % pf.pts.size();
                                        if (i != atPoint && next != atPoint) continue;
                                        const auto name = l10n::Format(l10n::PropLegName, fBold, {number(i), number(next)});
                                        const std::string id = name.text + "###leg" + std::to_string(pf.pts[i == atPoint ? next : i].id);
                                        if (!firstLeg) ImGui::SameLine(0, 4 * k);
                                        firstLeg = false;
                                        if (MapButton(id.c_str(), ImVec2(std::floor((inner - 4 * k) / 2), 0), leg.from == i, kCaps, std::floor(22 * k), {name.text.c_str(), name.font})) {
                                            st.propLeg = {{pf.area, pf.pts[i].id}, {pf.area, pf.pts[next].id}};
                                            st.propLegAt = 0.5;
                                        }
                                    }
                                    ImGui::PopID();
                                    ImGui::PopID();
                                }
                                PropSection(in, pf, shape, ends.first + (ends.second - ends.first) * std::clamp(st.propLegAt, 0.0, 1.0), inner);
                            } else if (st.propTab != PropTab::Point) PropSection(in, pf, shape, pointChain, inner);
                        }
                        const bool onPoint = !tabbed || st.propTab == PropTab::Point;
                        const bool onSegment = tabbed && st.propTab == PropTab::Segment;
                        const bool onRoad = tabbed && st.propTab == PropTab::Road;
                        const bool onTransitions = !tabbed || st.propTab == PropTab::Transitions;
                        if (single && onPoint) {
                            char v[96];
                            const CardPlace place = CardPlaceOf(pf, found[0].point);
                            snprintf(v, sizeof v, "%.2f,  %.2f", readout::Length(pq.x + in.e0), readout::Length(-pq.z + in.n0)); kvRow("E / N", v);
                            float gy = 0, oy = 0;
                            if (in.ground && in.ground(float(pq.x), float(pq.z), &gy) && std::isfinite(gy)) {
                                auto reading = l10n::Compose(fMonoBold, [&](l10n::Sentence& tr) {
                                    return PreviewNumber(readout::Length(gy)) + "  " + CutFillText(tr, gy - pq.y);
                                });
                                propertyRow("GROUND", reading.text.c_str(), kInk, kSmall, true, reading.font);
                            }
                            if (in.original && in.original(float(pq.x), float(pq.z), &oy) && std::isfinite(oy)) {
                                auto reading = l10n::Compose(fMonoBold, [&](l10n::Sentence& tr) {
                                    return PreviewNumber(readout::Length(oy)) + "  " + CutFillText(tr, oy - pq.y);
                                });
                                propertyRow("ORIG", reading.text.c_str(), kInk, kSmall, true, reading.font);
                            }
                            auto legRow = [&](const char* l, const stake::P& o) {
                                const double h = std::hypot(o.x - pq.x, o.z - pq.z);
                                if (h < 1e-3) return;
                                const double pct = 100 * (o.y - pq.y) / h;
                                const turn::Band band = turn::Classify(pct, in.grades);
                                auto reading = LegReading(h, pct, band, fMonoBold, " ");
                                propertyRow(l, reading.text.c_str(), band == turn::Works ? kInk : BandCol(band), kSmall, true, reading.font);
                            };
                            if (stake::HasInteriorPadPoints(pf))
                                kvRow("POINT", stake::InteriorPoint(pf, found[0].point) ? "Interior (diamond)" : "Boundary (circle)");
                            const size_t np = pf.pts.size();
                            if (place.prev) legRow("TO PREV", pf.pts[(found[0].point + np - 1) % np]);
                            if (place.next) legRow("TO NEXT", pf.pts[(found[0].point + 1) % np]);
                            if (pf.pad && in.independent && !BakedPad(in, found[0].feature)) {   // #57: drawn outline or hull
                                const bool drawn = pf.drawnOutline;
                                ImGui::BeginDisabled(!st.edit);
                                if (commands::Hit("properties pad outline", MapButton(drawn ? "Outline: as drawn##padOutline" : "Outline: convex hull##padOutline",
                                              ImVec2(inner, 0), drawn, kCaps, std::floor(22 * k)))) {
                                    MapEvent e{MapEvent::PadOutline};
                                    e.area = pf.area; e.elementId = pf.elementId;
                                    st.events.push_back(e);
                                }
                                ImGui::EndDisabled();
                                Tip(drawn ? "The pad follows its outline in the order drawn: notches stay open. Place Point near an edge or outside adds to the outline; further inside it adds a point that lifts or drops the middle. Click for the convex hull."
                                          : "The pad wraps the convex hull of its points (as game stakes do): notches fill in and points inside lift or drop the middle. Click to follow the points in the order drawn.");
                                if (pf.outlineCrossed) {
                                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kRed));
                                    PanelNote("The drawn outline crosses itself: using the convex hull. Move or reorder the points.",inner);
                                    ImGui::PopStyleColor();
                                }
                                if (pf.strayInside) {
                                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kRed));
                                    PanelNote("A point inside the pad is outside or on its drawn outline: using the convex hull. Move it back inside.",inner);
                                    ImGui::PopStyleColor();
                                }
                            }
                            if (pf.pad && pf.padEdgeLimit > 0) {      // pad max edge m: what it does to this pad (#57)
                                if (stake::Trimmed(pf)) {
                                    const size_t kept = pf.tri.size(), all = kept + pf.cut.size();
                                    const auto keptText = l10n::Format(l10n::PropTriangles,fMonoBold,{std::to_string(kept),std::to_string(all)});
                                    propertyRow("KEPT",keptText.text.c_str(),kInk,kSmall,true,keptText.font);
                                    Tip("Pad max edge (Settings > Slopes & Pad trimming) leaves out triangles with a longer edge. The dashed ones are out of the surface, contours and quantities.");
                                    if (2 * kept < all && in.independent && !pf.drawnOutline && !BakedPad(in, found[0].feature))
                                        PanelNote("Most of this pad is trimmed. Outline: as drawn follows the points without long triangles.",inner);
                                } else if (const double least = stake::TrimKeepsAll(pf)) {
                                    const auto why = l10n::Format(l10n::PropNoTrim,fLabel,
                                        {PreviewNumber(readout::Length(pf.padEdgeLimit),"%.4g"),readout::Unit(),PreviewNumber(readout::Length(least),"%.1f"),readout::Unit()});
                                    PanelNote(why.text.c_str(),inner,kRed,why.font,true);
                                    Tip("A trim that would leave no triangle keeps them all. Raise Pad max edge to at least this pad's shortest triangle edge, or set 0 for off.");
                                }
                            }
                            if (!pf.pad && pf.area >= 0) {
                                const auto order = l10n::Compose(fMonoBold,[&](l10n::Sentence& tr) {
                                    return RoadOrderText(tr,pf,place,in.independent,slots::NativeFlag(in.manualPaths,pf.area));
                                });
                                propertyRow(in.independent ? "POINT" : "PATH",order.text.c_str(),kInk,kSmall,true,order.font);
                            }
                            ImGui::Separator();
                            if (in.independent && in.project && !st.pen.kind) {
                                float forkUsed=0;
                                ImGui::BeginDisabled(!st.edit);
                                ForkTools(st,in,found[0].feature,found[0].point,inner,forkUsed,true);
                                ImGui::EndDisabled();
                                PadConnections(st,in,found[0].feature,inner);
                            }
                        }
                        if (!single) {
                            const StickRef remove = DrawSelectedPoints(in, found, P, dl, availH);
                            if (remove.Ok()) toggleSelection(remove);
                        }
                        const bool bakedSel=in.independent && std::any_of(found.begin(),found.end(),
                            [&](const auto& item) { return BakedPad(in,item.feature); });
                        if (bakedSel) PanelNote("Read-only pad. Edit the source road and create a new strip in Bake.",inner);
                        char v[64], b1[32], b2[32];
                        float gy = 0;
                        const bool known = single && in.ground && in.ground(float(pq.x),float(pq.z),&gy) && std::isfinite(gy);
                        const auto reading = single ? l10n::Format(l10n::PropGround,fMonoBold,
                            {PreviewNumber(readout::Length(pq.y)),readout::Unit(),known ? PreviewNumber(readout::Length(gy)) : "--"})
                            : l10n::Format(in.independent ? l10n::PropPoints : l10n::PropStakes,fMonoBold,{std::to_string(found.size())});
                        if (onPoint) propertyRow(single ? "HEIGHT" : "RAISE / LOWER",reading.text.c_str(),kInk,kMono,false,reading.font);
                        if (in.typing) {
                            const std::string hv = HeightEntryValue(in);
                            { Font f(fBold, kCaps); ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kRed), "%s", l10n::Display("SET HEIGHT").get()); }
                            ImGui::SameLine(0, 8 * k);
                            { Font g(fMonoBold, kMono); ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kRed), "%s", hv.c_str()); }
                            PanelNote("Numpad: Enter sets, Num- del, Num* cancels",inner);
                        }
                        first = true;
                        const bool readOnly = !st.edit || lockedSel || bakedSel;
                        ImGui::BeginDisabled(readOnly);
                        // Read-only selections can still open a section to see its values.
                        auto section = [&](const char* id, l10n::Message msg, bool reveal) {
                            ImGui::EndDisabled();
                            if (reveal && hotkeys && !readOnly) ImGui::SetNextItemOpen(true, ImGuiCond_Always);
                            const bool shown = LocalWidget(id, msg, [](const char* label) { return ImGui::CollapsingHeader(label); });
                            ImGui::BeginDisabled(readOnly);
                            return shown;
                        };
                        auto bump = [&](double dy) { MapEvent e{MapEvent::Heights}; e.y = dy; e.refs = chosen; st.events.push_back(e); };
                        if (onPoint) {
                        snprintf(b1, sizeof b1, "-%.2g##hd", readout::Length(std::max(in.editStep, 0.02))); snprintf(b2, sizeof b2, "+%.2g##hu", readout::Length(std::max(in.editStep, 0.02)));
                        if (commands::Hit("properties lower metre", Step(readout::standard ? "-3.28##hd1" : "-1##hd1", sw, &first))) bump(-1);
                        if (commands::Hit("properties lower", Step(b1, sw, &first))) bump(-std::max(in.editStep, 0.02));
                        if (commands::Hit("properties raise", Step(b2, sw, &first))) bump(std::max(in.editStep, 0.02));
                        if (commands::Hit("properties raise metre", Step(readout::standard ? "+3.28##hu1" : "+1##hu1", sw, &first))) bump(1);
                        Tip("Raise or lower by the amount shown. The middle two buttons use the edit step setting. One step to undo.");
                        DrawSelHeightInput(st, in, chosen, pq, inner);
                        }
                        if ((onSegment || onRoad) && in.segmentWidth) {
                            const size_t count = pf.pts.size();
                            const double defaultWidth = roadWidthNow;
                            ImGui::PushID(pf.area);
                            ImGui::PushID(int(pq.id));
                            auto widthControl = [&](const char* title, double width, uint32_t other, int pointNumber = 0) {
                                ImGui::PushID(int(other));
                                const bool uniform = std::isfinite(width);
                                auto setWidth = [&](const char* value,double delta=0) {
                                    MapEvent e{other ? MapEvent::SegmentWidth : MapEvent::WholeRoadWidth};
                                    e.refs = {chosen.front()};
                                    if (other) e.refs.push_back({pf.area, other});
                                    e.value = value;
                                    e.widthStep=delta;
                                    st.events.push_back(std::move(e));
                                };
                                if (title) ImGui::TextUnformatted(l10n::Display(title).get());
                                else l10n::ShowLine(l10n::PropTo,{std::to_string(pointNumber),readout::Unit()});
                                const std::string current = uniform ? settings_spec::FormatNum(readout::Length(width), 2) : "";
                                snprintf(v, sizeof v, "%s", current.c_str());
                                ImGui::SetNextItemWidth(86 * k);
                                if (other && st.propField == PropGoal::Width) {
                                    if (!readOnly) ImGui::SetKeyboardFocusHere();
                                    st.propField = PropGoal::None;
                                }
                                if (ImGui::InputTextWithHint("##width", l10n::Display("Varies").get(), v, sizeof v,
                                        ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
                                    setWidth(MetricLengthInput(v, width).c_str());
                                Tip(other ? "Set this leg's full width. Press Enter to apply. Maximum 25 m (82.02 ft)."
                                          : "Set the width of every leg, including future extensions. Replaces individual widths. Press Enter to apply. Maximum 25 m (82.02 ft).");
                                const double widthStep = readout::WidthStepM();
                                ImGui::SameLine();
                                ImGui::BeginDisabled(!uniform || width <= settings_spec::kMinRoadWidthM);
                                if (commands::Target("properties narrow", ImGui::Button("-##width")))
                                    setWidth(settings_spec::WidthValue(std::max(width - widthStep, settings_spec::kMinRoadWidthM)).c_str(),-widthStep);
                                ImGui::EndDisabled();
                                ImGui::SameLine();
                                ImGui::BeginDisabled(!uniform || width >= settings_spec::kMaxRoadWidthM);
                                if (commands::Target("properties widen", ImGui::Button("+##width")))
                                    setWidth(settings_spec::WidthValue(std::min(width + widthStep, settings_spec::kMaxRoadWidthM)).c_str(),widthStep);
                                ImGui::EndDisabled();
                                if (const char* warning = settings_spec::RoadWidthWarning(width)) {
                                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kRed));
                                    PanelNote(readout::standard ? "Below the recommended minimum of 3.28 ft." : warning,inner);
                                    ImGui::PopStyleColor();
                                }
                                ImGui::PopID();
                            };
                            if (onRoad) {
                            double roadWidth = in.segmentWidth(pf.area, pf.pts[0].id, pf.pts[1].id, defaultWidth);
                            const size_t legs = pf.closed && count > 2 ? count : count - 1;
                            for (size_t i = 1; i < legs; ++i) {
                                if (in.segmentWidth(pf.area, pf.pts[i].id, pf.pts[(i + 1) % count].id, defaultWidth) == roadWidth) continue;
                                roadWidth = NAN;
                                break;
                            }
                            widthControl(readout::standard ? "WHOLE ROAD WIDTH (ft)" : "WHOLE ROAD WIDTH (m)", roadWidth, 0);
                            if (ownLegs) {
                                const auto line = l10n::Format(l10n::PropReplacesOwn, fLabel, {std::to_string(ownLegs)});
                                PanelNote(line.text.c_str(), inner, kRed, line.font, true);
                            }
                            if (in.ownWidth && !in.ownWidth(pf.area, 0, 0) &&
                                std::none_of(pf.pts.begin(), pf.pts.end(), [&](const auto& q) { return in.ownWidth(pf.area, q.id, q.id); }))
                                dimValue(l10n::PropFromSettings, {LengthField(defaultWidth, "%.4g"), readout::Unit()});
                            // A split can leave a single overridden leg. Its displayed
                            // width need not be the width of the next extension.
                            if (!std::isfinite(roadWidth) || roadWidth != defaultWidth) {
                                dimValue(l10n::PropNewLegs,{LengthField(defaultWidth,"%.4g"),readout::Unit()});
                            }
                            if (in.independent) {
                                auto stage=[&](bool rough) {
                                    if (ImGui::RadioButton(l10n::Display(rough?"Rough":"Finished",true).get(),pf.rough==rough) && pf.rough!=rough) {
                                        MapEvent e{MapEvent::RoadStage}; e.refs={chosen.front()}; e.rough=rough;
                                        st.events.push_back(std::move(e));
                                    }
                                    Tip(rough ? l10n::UiRoughHelp : l10n::UiFinishedHelp);
                                };
                                stage(false); ImGui::SameLine(); stage(true);
                                const double crown = readout::Slope(pf.crown);
                                const auto shownCrown = settings_spec::FormatNum(crown, readout::bankPercent ? 5 : 2);
                                snprintf(v, sizeof v, "%s", shownCrown.c_str());
                                ImGui::SetNextItemWidth(54 * k);
                                if (ImGui::InputText(readout::bankPercent ? "##crownPercent" : "##crown", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                        ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
                                    char* end = nullptr;
                                    MapEvent e{MapEvent::RoadCrown};
                                    e.refs = {chosen.front()}; e.slopePercent = readout::bankPercent; e.x = std::strtod(v, &end);
                                    if (end != v && !*end && shownCrown != v) st.events.push_back(std::move(e));
                                }
                                Tip(readout::bankPercent ? l10n::PropsCrownPctTip : l10n::PropsCrownTip);
                                ImGui::SameLine(0, 4 * k);
                                CaptionDim(readout::bankPercent ? "CROWN %" : "CROWN \xC2\xB0");
                                if (pf.crown > 0 && !in.settings.roadCurves) PanelNote("Turn on Road curves in Roads & Curves.",inner);
                                else {
                                    // The two stages share one surface unless some of the road falls both ways.
                                    const bool crowned = pf.crown > 0 || std::any_of(pf.falls.begin(), pf.falls.end(),
                                        [](const auto& leg) { return leg.second.mode == stake::FallMode::Crown && leg.second.pct > 0; });
                                    const auto line = l10n::Resolve(crowned ? l10n::UiStageDiffers : l10n::UiStageSame, fLabel);
                                    PanelNote(line.text, inner, kMuted, line.font, true);
                                }
                            }
                            }
                            auto legWidth = [&](size_t other, bool ahead) {
                                const auto& q = pf.pts[other];
                                if (!q.id) return;
                                widthControl(nullptr, in.segmentWidth(pf.area, pq.id, q.id, defaultWidth), q.id, q.n);
                                if (in.ownWidth && in.ownWidth(pf.area, pq.id, q.id)) {
                                    if (MapButton("Use road width##widthauto", ImVec2(inner, 0), false, kCaps, std::floor(22 * k))) {
                                        MapEvent e{MapEvent::SegmentWidth};
                                        e.refs = {chosen.front(), {pf.area, q.id}}; e.value = "auto";
                                        st.events.push_back(std::move(e));
                                    }
                                    Tip("Remove this segment's own width and sides. It follows the whole road again.");
                                } else if (in.ownWidth) dimValue(l10n::PropFromRoad, {LengthField(defaultWidth, "%.4g"), readout::Unit()});
                                if (!in.segmentSides) return;
                                // Left and right follow the road's own direction, whichever end is selected.
                                const uint32_t from = ahead ? pq.id : q.id, to = ahead ? q.id : pq.id;
                                const auto sides = in.segmentSides(pf.area, from, to, defaultWidth);
                                ImGui::PushID(int(q.id));
                                for (const bool left : {true, false}) {
                                    if (!left) ImGui::SameLine(0, 8 * k);
                                    const double seenLeft = sides.Right(), seenRight = sides.Left(); // see bank::SeenSides
                                    const double side = left ? seenLeft : seenRight;
                                    CaptionDim(left ? "LEFT" : "RIGHT");
                                    ImGui::SameLine(0, 4 * k);
                                    snprintf(v, sizeof v, "%s", settings_spec::FormatNum(readout::Length(side), 2).c_str());
                                    ImGui::SetNextItemWidth(54 * k);
                                    if (ImGui::InputText(left ? "##left" : "##right", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
                                        const std::string metres = MetricLengthInput(v, side);
                                        char* end = nullptr;
                                        const double typed = std::strtod(metres.c_str(), &end);
                                        MapEvent e{MapEvent::SegmentSides};
                                        e.refs = {{pf.area, from}, {pf.area, to}};
                                        e.x = left ? typed : seenLeft; e.z = left ? seenRight : typed;
                                        if (end != metres.c_str() && !*end) st.events.push_back(std::move(e));
                                    }
                                    Tip("Width from the survey line to this edge, looking ahead from the road's first point. The points and the other edge stay put. Press Enter to apply. Both sides together: maximum 25 m (82.02 ft).");
                                }
                                if (in.independent) {
                                    const double taper = stake::LegTaper(pf.tapers, from, to);
                                    CaptionDim("TAPER");
                                    ImGui::SameLine(0, 4 * k);
                                    snprintf(v, sizeof v, "%s", settings_spec::FormatNum(readout::Length(taper), 2).c_str());
                                    ImGui::SetNextItemWidth(72 * k);
                                    if (ImGui::InputText("##taper", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
                                        const std::string metres = MetricLengthInput(v, taper);
                                        char* end = nullptr;
                                        MapEvent e{MapEvent::SegmentTaper};
                                        e.refs = {{pf.area, from}, {pf.area, to}};
                                        e.x = std::strtod(metres.c_str(), &end);
                                        if (end != metres.c_str() && !*end) st.events.push_back(std::move(e));
                                    }
                                    Tip(l10n::UiPropsTaperTip);
                                }
                                if (in.independent) {
                                    using Mode=stake::FallMode;
                                    const auto value=stake::LegFall(pf.falls,from,to);
                                    static constexpr l10n::Message names[]={l10n::UiMapAutomatic,l10n::UiFallCrown,l10n::PropFallLevel,l10n::UiFallLeft,l10n::UiFallRight};
                                    auto setFall=[&](Mode mode,double amount,bool percent) {
                                        MapEvent e{MapEvent::LegCrossfall};
                                        e.refs={{pf.area,from},{pf.area,to}};
                                        e.fallMode=mode; e.x=amount; e.slopePercent=percent;
                                        st.events.push_back(std::move(e));
                                    };
                                    if (st.propField == PropGoal::Crossfall) {
                                        ImGui::SetScrollHereY(0.5f);
                                        st.propField = PropGoal::None;
                                    }
                                    CaptionDim("CROSSFALL");
                                    ImGui::SameLine(0,6*k);
                                    ImGui::SetNextItemWidth(std::max(86*k,ImGui::GetContentRegionAvail().x));
                                    ImFont* const baseFont=ImGui::GetFont();
                                    const auto preview=l10n::Resolve(names[int(value.mode)],baseFont);
                                    ImGui::PushFont(preview.font,0);
                                    if (ImGui::BeginCombo("##crossfall",preview.text)) {
                                        for (int i=0;i<5;++i) {
                                            const bool active=value.mode==Mode(i);
                                            const auto item=l10n::Resolve(names[i],baseFont);
                                            const std::string label=!strcmp(item.text,names[i].text[0]) ? std::string(item.text) : std::string(item.text)+"###"+names[i].text[0];
                                            ImGui::PushFont(item.font,0);
                                            if (ImGui::Selectable(label.c_str(),active) && !active)
                                                setFall(Mode(i),value.pct>0 ? value.pct : pf.crown>0 ? pf.crown : 2.,true);
                                            ImGui::PopFont();
                                            if (active) ImGui::SetItemDefaultFocus();
                                        }
                                        ImGui::EndCombo();
                                    }
                                    ImGui::PopFont();
                                    Tip(l10n::UiFallTip);
                                    if (value.pct>0) {
                                        const auto shown=settings_spec::FormatNum(readout::Slope(value.pct),5);
                                        snprintf(v,sizeof v,"%s",shown.c_str());
                                        ImGui::SetNextItemWidth(88*k);
                                        if (ImGui::InputText(readout::bankPercent ? "##fallPercent" : "##fallDegrees",v,sizeof v,
                                                ImGuiInputTextFlags_CharsDecimal|ImGuiInputTextFlags_EnterReturnsTrue|ImGuiInputTextFlags_AutoSelectAll) && shown!=v) {
                                            char* end=nullptr;
                                            const double amount=std::strtod(v,&end);
                                            setFall(value.mode,end!=v && !*end ? amount : NAN,readout::bankPercent);
                                        }
                                        Tip("Enter a positive crossfall up to 10 degrees (about 17.6327%). Use Level for zero.");
                                        ImGui::SameLine(0,6*k);
                                        CaptionDim(readout::bankPercent ? "FALL %" : "FALL (deg)");
                                    }
                                    if (value.mode!=Mode::Automatic) {
                                        if (MapButton("Automatic crossfall##fallauto",ImVec2(inner,0),false,kCaps,std::floor(22*k))) setFall(Mode::Automatic,0,true);
                                        Tip("Remove this segment's own crossfall. It follows the road crown again.");
                                    } else dimValue(l10n::PropFallFromRoad,{settings_spec::FormatNum(readout::Slope(pf.crown),2),readout::SlopeUnit()});
                                    // The fit skipped this choice, so say so where it is still shown as chosen.
                                    if (in.banks && std::any_of(in.banks->begin(),in.banks->end(),[&](const auto& s) {
                                            return s.area==pf.area && s.FallSkipped(from,to); }))
                                        PanelNote("No room for this crossfall. The bends and their runoff fill the leg.",inner,kRed);
                                }
                                ImGui::PopID();
                            };
                            if (onSegment) {
                                const bool ahead = leg.from == atPoint;
                                legWidth(ahead ? leg.to : leg.from, ahead);
                                // An even grade between the leg's two points, as Apply grade does for a selection.
                                const auto &low = pf.pts[leg.from], &high = pf.pts[leg.to];
                                const double run = std::hypot(high.x - low.x, high.z - low.z);
                                const std::vector<StickRef> ends{leg.From(), leg.To()};
                                roadtools::Run plan;
                                const auto why = roadtools::Plan(*in.design, ends, 0, 0, plan, in.independent);
                                const auto grade = settings_spec::FormatNum(run > 0 ? 100 * (high.y - low.y) / run : 0, 2);
                                snprintf(v, sizeof v, "%s", grade.c_str());
                                ImGui::SetNextItemWidth(86 * k);
                                ImGui::BeginDisabled(!why.empty());
                                if (ImGui::InputText("##legGrade", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                        ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll) && grade != v) {
                                    char* end = nullptr;
                                    MapEvent e{MapEvent::RoadGrade}; e.y = std::strtod(v, &end); e.refs = ends;
                                    if (end != v && !*end && std::isfinite(e.y)) st.events.push_back(std::move(e));
                                }
                                ImGui::EndDisabled();
                                Tip("Keep the lower numbered point's height and move the other one to this grade. Positive rises in road order.");
                                ImGui::SameLine(0, 4 * k);
                                CaptionDim("GRADE % (point to point)");
                                if (!why.empty()) PanelNote(why.c_str(), inner);
                            }
                            ImGui::PopID();
                            ImGui::PopID();
                        }
                        if (single && !pf.pad && in.bend && (onPoint || onTransitions)) {  // a road's bend: radius and bank, as the curve keys
                            if (isBend) {
                                first = true;
                                const float hw2 = std::floor((inner - 4 * k) / 2);
                                MapEvent e;
                                if (onPoint) {
                                ImGui::PushID(chosen.front().area);
                                ImGui::PushID(int(chosen.front().id));
                                // The drawn curve's radius, never a saved request it cannot fit
                                const double radius = bi.R > 0 ? bi.R : bi.requestedR;
                                const bool atCap = bi.capR > 0 && std::max(radius, bi.requestedR) >= bi.capR - 1e-6;
                                snprintf(v, sizeof v, "%s", LengthField(radius).c_str());
                                ImGui::SetNextItemWidth(hw2);
                                if (ImGui::InputText("##bendRadius", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                        ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue)) {
                                    e = MapEvent{MapEvent::Radius}; e.value = MetricLengthInput(v, radius); e.refs = chosen; st.events.push_back(e);
                                }
                                Tip("Type a horizontal radius from 3 to 200 m (9.843 to 656.16 ft) and press Enter. A value over the limit stops at the limit.");
                                ImGui::SameLine(0, 4 * k);
                                CaptionDim(readout::standard ? (bi.radiusSet ? "RADIUS ft" : "RADIUS ft (auto)") : (bi.radiusSet ? "RADIUS m" : "RADIUS m (auto)"));
                                if (bi.requestedR > bi.R + 1e-6) {
                                    dimValue(l10n::PropSaved,{PreviewNumber(readout::Length(bi.R),"%.1f"),readout::Unit(),PreviewNumber(readout::Length(bi.requestedR),"%.1f")});
                                } else if (bi.capR > 0) dimValue(l10n::PropLimit,{PreviewNumber(readout::Length(bi.capR),"%.1f"),readout::Unit()});
                                Tip("The most radius this bend's legs allow with the curves beside it as they are. Steps and typed values stop there.");
                                ImGui::PopID(); ImGui::PopID();
                                const std::string down = RadiusChange(radius, bi.capR, -1, in.independent);
                                const std::string up = atCap ? "" : RadiusChange(radius, bi.capR, 1, in.independent);
                                auto shown = [](const std::string& s) { return s.empty() ? l10n::Label{} : l10n::Label{s.c_str(), paper::fBold, true}; };
                                if (commands::Hit("properties smaller bend", Step("Smaller##rd", hw2, &first, down.empty(), shown(down)))) { e = MapEvent{MapEvent::Radius}; e.x = -1; e.refs = chosen; st.events.push_back(e); }
                                if (commands::Hit("properties bigger bend", Step("Bigger##ru", hw2, &first, up.empty(), shown(up)))) { e = MapEvent{MapEvent::Radius}; e.x = 1; e.refs = chosen; st.events.push_back(e); }
                                Tip(atCap ? "At the most this bend's legs allow. Move a neighbouring stick further away for a bigger curve."
                                          : "Change the radius by the amount shown, up to the bend's limit. Steps can vary with the radius.");
                                if (bi.radiusSet) {
                                    first = true;
                                    if (Step("Auto radius##radauto", inner, &first)) { e = MapEvent{MapEvent::Radius}; e.value = "auto"; e.refs = chosen; st.events.push_back(e); }
                                    Tip("Remove this bend's own radius and use the default again.");
                                }
                                if (in.isMultiplayer) PanelNote("Open Bake to preview a game pad for your crew.",inner);
                                }
                                if (onTransitions) {
                                if (tabbed) ImGui::SetNextItemOpen(true, ImGuiCond_FirstUseEver);
                                if (section("Banking", l10n::SettingBankGroup,
                                        commands::pending == "properties bank up" || commands::pending == "properties bank down" ||
                                        commands::pending == "properties smooth bank")) {
                                    ImGui::PushID(chosen.front().area);
                                    ImGui::PushID(int(chosen.front().id));
                                    const auto shownBank = settings_spec::FormatNum(readout::Slope(bi.bank));
                                    snprintf(v, sizeof v, "%s", shownBank.c_str());
                                    ImGui::SetNextItemWidth(hw2);
                                    if (ImGui::InputText(readout::bankPercent ? "##bendBankPercent" : "##bendBank", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                            ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue) && (!bi.bankSet || shownBank != v)) {
                                        e = MapEvent{MapEvent::SetBank}; e.slopePercent = readout::bankPercent; e.value = v; e.refs = chosen; st.events.push_back(e);
                                    }
                                    Tip(readout::bankPercent ? l10n::PropsBankPctTip : l10n::UiMapEnterABankAngleFrom0);
                                    ImGui::SameLine(0, 4 * k);
                                    CaptionDim(readout::bankPercent ? (bi.bankSet ? "BANK %" : "BANK % (auto)") : (bi.bankSet ? "BANK \xC2\xB0" : "BANK \xC2\xB0 (auto)"));
                                    ImGui::PopID();
                                    ImGui::PopID();
                                    first = true;
                                    if (commands::Hit("properties bank down", Step(readout::bankPercent ? "-0.5\xC2\xB0##bd" : "-0.5##bd", hw2, &first))) { e = MapEvent{MapEvent::Bank}; e.x = -1; e.refs = chosen; st.events.push_back(e); }
                                    if (commands::Hit("properties bank up", Step(readout::bankPercent ? "+0.5\xC2\xB0##bu" : "+0.5##bu", hw2, &first))) { e = MapEvent{MapEvent::Bank}; e.x = 1; e.refs = chosen; st.events.push_back(e); }
                                    Tip(readout::bankPercent ? l10n::PropsBankStepTip : l10n::UiMapAdjustTheBankByHalfA);
                                    if (bi.bankSet) {
                                        first = true;
                                        if (Step("Auto bank##bankauto", inner, &first)) { e = MapEvent{MapEvent::SetBank}; e.value = "auto"; e.refs = chosen; st.events.push_back(e); }
                                        Tip("Remove this bend's own bank and use the automatic or default bank again.");
                                    }
                                    {
                                        const bool smoothOn = in.settings.bankAutoTransition;
                                        if (commands::Hit("properties smooth bank", MapButton(smoothOn ? "Smooth bank entry: ON##btrans" : "Smooth bank entry: OFF##btrans",
                                                          ImVec2(inner, 0), smoothOn, kSmall, std::floor(22 * k)))) {
                                            MapEvent se{MapEvent::Setting}; se.name = "bank auto transition"; se.value = smoothOn ? "off" : "on";
                                            st.events.push_back(se);
                                        }
                                        Tip("Auto-adjust flat road into banked curves: ON smoothly ramps cross-slope from level to full bank over the runoff distance so there is no abrupt jump; OFF starts the bank abruptly at the curve.");
                                        dimValue(l10n::PropRunoff, {LengthField(in.settings.bankRunoffM, "%.4g"), readout::Unit()});
                                    }
                                } else if (bi.bankSet || bi.bank != 0) {
                                    kvRow(readout::bankPercent ? (bi.bankSet ? "BANK %" : "BANK % (auto)") : (bi.bankSet ? "BANK \xC2\xB0" : "BANK \xC2\xB0 (auto)"), settings_spec::FormatNum(readout::Slope(bi.bank)).c_str());
                                }
                                }
                            } else if (!bi.breaks) CaptionDim(in.independent ? "Bend needs a point on each side" : "no bend: needs a stick on each side");
                            if (bi.breaks && onTransitions) {
                                const bool manual = bi.manual >= 0;
                                const bool grades = section("Grade transition", l10n::HistoryStepGradeTransition,
                                    commands::pending == "properties grade up" || commands::pending == "properties grade down" ||
                                    commands::pending == "properties auto grade");
                                if (bi.smoothingOff) CaptionDim("Smoothing off - check settings");
                                if (grades || manual || bi.vertical >= 0) {       // an override stays in view
                                    label("GRADE BREAK", manual ? "(fixed length)" : bi.vertical >= 0 ? "(vertical R)" : "(auto)");
                                    const auto entry = PreviewNumber(readout::Length(bi.length[0]),"%.1f");
                                    if (bi.breaks == 2) dimValue(l10n::PropInOut,{entry,readout::Unit(),PreviewNumber(readout::Length(bi.length[1]),"%.1f"),readout::Unit()});
                                    else dimValue(l10n::PropLength,{entry,readout::Unit()});
                                    ParagraphTip({l10n::PropTransitionHelp1,l10n::PropTransitionHelp2,l10n::PropTransitionHelp3,l10n::PropTransitionHelp4});
                                    if (!grades && manual) {
                                        const auto requested = PreviewNumber(readout::Length(bi.manual),"%.1f");
                                        if (requested != entry || (bi.breaks == 2 && requested != PreviewNumber(readout::Length(bi.length[1]),"%.1f")))
                                            dimValue(l10n::PropRequestedLength,{requested,readout::Unit()});
                                    } else if (!grades)
                                        kvRow(readout::standard ? "Vertical R (ft)" : "Vertical R (m)", LengthField(bi.vertical, "%.4g").c_str());
                                }
                                if (grades) {
                                    ImGui::PushID(chosen.front().area);
                                    ImGui::PushID(int(chosen.front().id));
                                    auto grade = [&](const char* value) {
                                        MapEvent e{value ? MapEvent::SetGrade : MapEvent::AutoGrade};
                                        if (value) e.value = value;
                                        e.refs = chosen; st.events.push_back(e);
                                    };
                                    if (bi.vertical >= 0) snprintf(v, sizeof v, "%s", LengthField(bi.vertical).c_str());
                                    else v[0] = 0;
                                    ImGui::SetNextItemWidth(std::floor((inner - 4 * k) / 2));
                                    if (ImGui::InputText("##gradeRadiusM", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                            ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue)) {
                                        MapEvent e{MapEvent::SetGradeRadius};
                                        e.value = MetricLengthInput(v, bi.vertical >= 0 ? bi.vertical : NAN); e.refs = chosen; st.events.push_back(e);
                                    }
                                    ParagraphTip({l10n::PropRadiusHelp1,l10n::PropRadiusHelp2,l10n::PropRadiusHelp3,l10n::PropRadiusHelp4});
                                    ImGui::SameLine(0, 4 * k);
                                    CaptionDim(readout::standard ? "Vertical R (ft)" : "Vertical R (m)");
                                    const double base = manual ? bi.manual : std::max(bi.length[0], bi.length[1]);
                                    snprintf(v, sizeof v, "%s", LengthField(base, "%.1f").c_str());
                                    ImGui::SetNextItemWidth(sw);
                                    if (ImGui::InputText("##gradeM", v, sizeof v, ImGuiInputTextFlags_CharsDecimal |
                                            ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue)) grade(MetricLengthInput(v, base).c_str());
                                    ParagraphTip({l10n::PropManualHelp1,l10n::PropManualHelp2});
                                    ImGui::PopID(); ImGui::PopID();
                                    first = false;
                                    const double lengthStep = readout::standard ? readout::Metres(1) : 0.5;
                                    if (commands::Hit("properties grade down", Step(readout::standard ? "-1##gd" : "-0.5##gd", sw, &first))) { snprintf(v, sizeof v, "%.6g", std::max(0., base - lengthStep)); grade(v); }
                                    if (commands::Hit("properties grade up", Step(readout::standard ? "+1##gu" : "+0.5##gu", sw, &first))) { snprintf(v, sizeof v, "%.6g", std::min(30., base + lengthStep)); grade(v); }
                                    if (commands::Hit("properties auto grade", Step("Auto##ga", sw, &first))) grade(nullptr);
                                    Tip("Clear this stick's Vertical R / Length override and recalculate from the global Grade radius setting.");
                                }
                            }
                        }
                        if (tabbed && onPoint) DrawSelExtraTools(st, in, inFeature, atPoint, inner);
                        if (!single) {                     // batch nudge: the selection by 0.5 m, in plan
                            label("MOVE", readout::standard ? "1.64 ft" : "0.5 m");
                            first = true;
                            auto nudge = [&](double dx, double dz) { MapEvent e{MapEvent::MoveMany}; e.x = dx; e.z = dz; e.refs = chosen; st.events.push_back(e); };
                            if (commands::Hit("properties west", Step("W##nw", sw, &first))) nudge(-0.5, 0);
                            if (commands::Hit("properties north", Step("N##nn", sw, &first))) nudge(0, -0.5);
                            if (commands::Hit("properties south", Step("S##ns", sw, &first))) nudge(0, 0.5);
                            if (commands::Hit("properties east", Step("E##ne", sw, &first))) nudge(0.5, 0);
                            Tip(in.independent ? "Move every selected point in this direction by the distance shown." : "Move every selected stick west / north / south / east by the distance shown. The game's minimum gap of 0.5 m (1.64 ft) to the other sticks holds: a move that would break it is refused as a whole. In EDIT, dragging one of them moves them all.");
                        }
                        if (!single) {
                            ImGui::Dummy(ImVec2(1, 2 * k));
                            first = true;
                            const float hw3 = std::floor((inner - 4 * k) / 2);
                            if (commands::Hit("properties level first", Step("Level to first##lv", hw3, &first))) {
                                if (const auto* reference = selection::FirstPicked(found, chosen)) {
                                    MapEvent e{MapEvent::Level}; e.y = reference->y; e.refs = chosen; st.events.push_back(e);
                                }
                            }
                            Tip("Match the first point you picked that is still selected. A box or Select all starts in design order.");
                            if (commands::Hit("properties level mean", Step("Level to mean##lm", hw3, &first))) { MapEvent e{MapEvent::Level}; e.y = selection::LevelHeight(found, selection::Level::ToMean); e.refs = chosen; st.events.push_back(e); }
                            Tip("Level the selection to its average height.");
                            if (!pf.pad) {
                                roadtools::Run run;
                                const auto why = roadtools::Plan(*in.design, chosen, in.locked, 0, run, in.independent);
                                if (why.empty()) {
                                    l10n::ShowLine(l10n::PropGrade,{std::to_string(run.first+1),std::to_string(run.first+chosen.size())});
                                    ImGui::SetNextItemWidth(hw3);
                                    ImGui::InputDouble("##roadPct", &st.roadGradePct, 0, 0, "%.3f");
                                    ImGui::SameLine(0, 4*k);
                                    if (commands::Hit("properties apply grade", ImGui::Button(l10n::Display("Apply grade", true).get(), ImVec2(hw3,0)))) {
                                        MapEvent e{MapEvent::RoadGrade}; e.y = st.roadGradePct; e.refs = chosen; st.events.push_back(e);
                                    }
                                    Tip("Keep the lowest numbered point fixed. Positive rises in road order, negative falls.");
                                } else PanelNote(why.c_str(),inner);
                            }
                            first = true;
                            if (commands::Hit("properties ground", Step("To ground##tg", hw3, &first, !in.ground))) { MapEvent e; if (GroundEvent(in, chosen, &e)) st.events.push_back(std::move(e)); }
                            Tip(in.independent ? "Set each selected point to the current ground under it. One step to undo." : "Set every selected stick to the current ground under it, each its own height (as dug now, not the original ground). One step to undo.");
                            const bool armed = st.delArm == int(found.size());
                            char dl2[48]; snprintf(dl2, sizeof dl2, armed ? "Sure? delete %zu##dl" : "Delete %zu##dl", found.size());
                            const auto remove = l10n::Format(armed ? l10n::PropSure : l10n::PropDelete,fBold,{std::to_string(found.size())});
                            if (commands::Hit("properties remove", Step(dl2, hw3, &first,false,{remove.text.c_str(),remove.font}))) {
                                if (armed) { MapEvent e{MapEvent::DeleteMany}; e.refs = chosen; st.events.push_back(e); st.delArm = 0; }
                                else { st.delArm = int(found.size()); st.delUntil = ImGui::GetTime() + 3; }
                            }
                            Tip(in.independent ? "Remove every selected point: click twice within 3 s. One undo step puts them all back." : "Remove every selected stick: click twice within 3 s. One undo step puts them all back.");
                        }
                        if (rv.ok) {
                            ImGui::Dummy(ImVec2(1, 2 * k));
                            const char* st1 = rv.applied ? "applied  (check)" : rampBig ? "marked: big change" : "marked, not applied";
                            label("RAMP", rvWhole ? "whole road" : st1);
                            const auto summary = l10n::Compose(fLabel,[&](l10n::Sentence& tr) {
                                const auto grade = PreviewNumber(rv.markedGrade * 100,"%+.1f");
                                const auto length = PreviewNumber(readout::Length(rv.plan.len),"%.1f");
                                if (rv.applied) return tr(l10n::PropRampCheck,{grade,length,readout::Unit(),
                                    PreviewNumber(readout::Small(rv.maxErr * 100),"%.1f"),readout::SmallUnit()});
                                return tr(rv.moves.size() == 1 ? l10n::PropRampOne : l10n::PropRampMany,
                                    {grade,length,readout::Unit(),std::to_string(rv.moves.size()),PreviewNumber(readout::Length(rv.maxMove)),
                                     readout::Unit(),rampBig ? tr(rampArmed ? l10n::PropRampAgain : l10n::PropRampPlan) : ""});
                            });
                            PanelNote(summary.text.c_str(),inner,kMuted,summary.font,true);
                            first = true;
                            ImGui::BeginDisabled(rv.applied);
                            char al[48]; snprintf(al, sizeof al, rampArmed ? "Sure? apply ramp##ra" : "Apply ramp##ra");
                            if (commands::Hit("properties apply ramp", Step(al, inner, &first))) st.events.push_back(MapEvent{MapEvent::RampApply});
                            ImGui::EndDisabled();
                            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
                                const auto tip = l10n::Compose(fLabel,[&](l10n::Sentence& tr) {
                                    return tr(l10n::PropRampTip,{rampKey.empty() ? tr(l10n::UiMapApplyRamp) : rampKey});
                                });
                                TipNow(tip.text.c_str(),false,tip.font);
                            }
                        }
                        ImGui::EndDisabled();
                        if (tabbed && !scope && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) scope = st.propTab;
                        if (scope) HighlightRoad(dl, P, pf, shape, *scope, atPoint, leg);
                    }
                }
                {
                    const ImVec2 o = ImGui::GetWindowPos(), sz = ImGui::GetWindowSize();
                    st.panelRect = ImVec4(o.x, o.y, o.x + sz.x, o.y + sz.y);
                    if (single) st.cardRect = st.panelRect;
                }
                ImGui::EndChild();
                ImGui::PopStyleVar(2);
                ImGui::PopStyleColor(4);
                ImGui::SetCursorScreenPos(keep);
            }
        }
        // Properties now has the bounds of the child drawn in this frame.
        DrawRigReadout(dl, st, rigReadout, k, taken);
        {                                                  // scale bar
            Font f(fMonoBold, scaleFontSize);
            dl->AddRectFilled(ImVec2(st.scaleRect.x, st.scaleRect.y), ImVec2(st.scaleRect.z, st.scaleRect.w), IM_COL32(246, 236, 196, 235), 3);
            for (int i = 0; i < 4; i++)
                dl->AddRectFilled(ImVec2(scaleX + scaleWidth * i / 4, scaleY),
                                  ImVec2(scaleX + scaleWidth * (i + 1) / 4, scaleY + 5 * k), i % 2 ? IM_COL32(255, 250, 225, 255) : kInk);
            dl->AddRect(ImVec2(scaleX, scaleY), ImVec2(scaleX + scaleWidth, scaleY + 5 * k), kInk);
            dl->AddText(ImVec2(scaleX - 3 * k, scaleY - 16 * k), kInk, "0");
            dl->AddText(ImVec2(scaleX + scaleWidth - scaleTextWidth * 0.5f, scaleY - 16 * k), kInk, scaleText);
        }
        if (st.tint && st.shade != ShadeClassic) DrawRampLegend(dl, st, b);
        if (bankOnMap) DrawBankPanel(dl, in, hasSel, selFeature, bankO, bankE, st.bankFolded, st.bankResize ? st.bankResize : bankEdge);
        if (st.edit && st.placeStick && st.addColour != kAddNone && hov && ImGui::IsMousePosValid()) {  // the crosshair, and where it points
            const float gap = 4 * k, arm = 16 * k;
            const ImVec2 m = addSnap ? P(addSnap->x, addSnap->z) : mouse;
            for (int pass = 0; pass < 2; pass++) {
                const ImU32 c = pass ? kInk : IM_COL32(255, 255, 255, 220);
                const float w = pass ? Px(1.3f) : Px(3.5f);
                dl->AddLine(ImVec2(m.x - arm, m.y), ImVec2(m.x - gap, m.y), c, w);
                dl->AddLine(ImVec2(m.x + gap, m.y), ImVec2(m.x + arm, m.y), c, w);
                dl->AddLine(ImVec2(m.x, m.y - arm), ImVec2(m.x, m.y - gap), c, w);
                dl->AddLine(ImVec2(m.x, m.y + gap), ImVec2(m.x, m.y + arm), c, w);
            }
            if (hover < 0 && held < 0) {
                Font f(fMono, 12.0f);
                char t[64]; snprintf(t, sizeof t, "E %.2f  N %.2f", readout::Length(P.X(m.x) + in.e0), readout::Length(-P.Z(m.y) + in.n0));
                Tag(dl, ImVec2(m.x + 14 * k, m.y + 14 * k), kInk, t, taken, true);
            }
        }
        if (st.ruler.Active()) DrawRuler(dl,st,in,P,a,b,rulerCursor);
        if (st.box.on && st.box.moved && !st.box.dead) {   // the selection box
            const ImVec2 p0(std::min(st.box.from.x, boxTo.x), std::min(st.box.from.y, boxTo.y)), p1(std::max(st.box.from.x, boxTo.x), std::max(st.box.from.y, boxTo.y));
            const bool add = st.box.Adds(boxTo);
            const ImU32 colour = add ? IM_COL32(23, 112, 57, 255) : IM_COL32(29, 72, 167, 255);
            dl->AddRectFilled(p0, p1, Col(colour, 0.15f));
            Dashed(dl, p0, ImVec2(p1.x, p0.y), colour, Px(1.5f), 6 * k, 4 * k); Dashed(dl, ImVec2(p1.x, p0.y), p1, colour, Px(1.5f), 6 * k, 4 * k);
            Dashed(dl, p1, ImVec2(p0.x, p1.y), colour, Px(1.5f), 6 * k, 4 * k); Dashed(dl, ImVec2(p0.x, p1.y), p0, colour, Px(1.5f), 6 * k, 4 * k);
            const auto boxLabel = l10n::Compose(fMonoBold,[&](l10n::Sentence& tr) {
                const auto msg = in.independent ? (add ? l10n::PlotAddPoints : l10n::PlotReplacePoints)
                                                : (add ? l10n::PlotAddStakes : l10n::PlotReplaceStakes);
                return tr(msg,{std::to_string(pickedInBox.size()),tr.index || pickedInBox.size()==1 ? "" : "s"});
            });
            ReadingTag(dl, ImVec2(p0.x + 6 * k, p0.y + 6 * k), colour, boxLabel, taken);
        }
        if (st.pen.kind) {                                 // NEW ROAD / NEW PAD: the drawing, the next point, its snap and readout
            if (splitDraft) draftLayers.SetCurrentChannel(dl, 0);
            const Pen& pen = st.pen;
            const bool road = pen.kind == 1, rect = !road && !pen.freeform;
            const ImU32 col = pen.target.area >= 0 ? SlotColour(in, pen.target.area) : IM_COL32(120, 120, 120, 255);
            const ImU32 bad = IM_COL32(190, 30, 30, 255);
            const float lw = Px(3.0f);
            // Solid links are exactly what Finish would plant. Keep the original
            // draft for Back, Reverse, locks and the game's placement/undo order.
            const bool automatic = AutoRoad(pen, in);
            if (automatic) {
                const auto& path = pen.finishRoad;
                const size_t existing = path.points.size() - pen.draft.size();
                for (size_t i = 1; i < path.order.size(); ++i) {
                    const size_t u = path.order[i-1], v = path.order[i];
                    if (u < existing && v < existing && (u+1 == v || v+1 == u)) continue;
                    const auto &p = path.points[u], &q = path.points[v];
                    dl->AddLine(P(p.x, p.z), P(q.x, q.z), col, lw);
                }
            } else for (size_t i = 0; i + 1 < pen.draft.size(); i++)
                dl->AddLine(P(pen.draft[i].x, pen.draft[i].z), P(pen.draft[i + 1].x, pen.draft[i + 1].z), col, lw);
            if (!road && !rect && pen.draft.size() >= 3)       // a freeform pad closes on its first point
                Dashed(dl, P(pen.draft.back().x, pen.draft.back().z), P(pen.draft[0].x, pen.draft[0].z), col, Px(2.0f), 6 * k, 4 * k);
            for (size_t i = 0; i < pen.draft.size(); i++) {
                const ImVec2 q = P(pen.draft[i].x, pen.draft[i].z);
                dl->AddCircleFilled(q, 4.5f * k, col); dl->AddCircle(q, 4.5f * k, kInk, 12, Px(1.3f));
            }
            dtools::PlantPoint endPt{};
            const dtools::PlantPoint first = pen.draft.empty() ? dtools::PlantPoint{pen.place.x,pen.place.z} : pen.draft.front();
            const bool contEnd = pen.target.extend && (pen.draft.empty() || in.independent) &&
                dtools::RoadEnd(*in.design,pen.target.area,&endPt,in.independent ? &first : nullptr);
            if (contEnd && !pen.draft.empty())
                dl->AddLine(P(endPt.x,endPt.z),P(first.x,first.z),col,lw);
            if (contEnd) { const ImVec2 q = P(endPt.x, endPt.z); dl->AddCircle(q, 8 * k, col, 16, Px(2.5f)); }
            ImVec2 labelTip{};
            ImVec4 preview{};
            struct DraftLine { l10n::Line label; ImU32 ink; };
            std::vector<DraftLine> readout;
            if (AtDraftTip(pen)) {
                labelTip = P(pen.draft.back().x, pen.draft.back().z);
                const bool ready = road ? pen.target.extend || pen.draft.size() >= 2 : pen.draft.size() >= 3;
                readout.push_back({l10n::Format(rect ? l10n::PadOppositeHint :
                    ready ? l10n::DrawReadyHint : l10n::DrawNextHint, fMonoBold), kInk});
            } else if (pen.cursor && pen.picked >= 0) {
                const dtools::SnapCandidate& sc = pen.cands[size_t(pen.picked)];
                const ImU32 mark = pen.ok ? kInk : bad;
                const dtools::PlantPoint* from = !pen.draft.empty() ? &pen.draft.back() : contEnd ? &endPt : nullptr;
                const ImVec2 t = P(pen.place.x, pen.place.z);
                if (rect && !pen.draft.empty()) {                // the rectangle the second click would make
                    std::vector<dtools::PlantPoint> rc = !pen.preview.empty() ? pen.preview : dtools::PadRect(pen.draft[0], {pen.place.x, pen.place.z, pen.place.y}, pen.padAngle);
                    for (size_t i = 0; i < rc.size(); i++) {
                        const dtools::PlantPoint &p0 = rc[i], &p1 = rc[(i + 1) % rc.size()];
                        const ImVec2 corner = P(p0.x, p0.z);
                        if (!i) preview = {corner.x, corner.y, corner.x, corner.y};
                        preview.x = std::min(preview.x, corner.x); preview.z = std::max(preview.z, corner.x);
                        preview.y = std::min(preview.y, corner.y); preview.w = std::max(preview.w, corner.y);
                        Dashed(dl, corner, P(p1.x, p1.z), pen.ok ? col : bad, Px(2.2f), 7 * k, 4 * k);
                        dl->AddCircleFilled(corner, 3.5f * k, pen.ok ? col : bad);
                    }
                } else if (automatic && pen.ok) {
                    const auto& next = pen.nextRoad;
                    for (size_t i = 1; i < next.order.size(); ++i) {
                        const size_t u = next.order[i-1], v = next.order[i];
                        if (pen.finishRoad.Linked(u, v)) continue;
                        const auto &p = next.points[u], &q = next.points[v];
                        Dashed(dl, P(p.x, p.z), P(q.x, q.z), col, Px(2.2f), 7 * k, 4 * k);
                    }
                } else if (from) Dashed(dl, P(from->x, from->z), t, pen.ok ? col : bad, Px(2.2f), 7 * k, 4 * k);
                if (!road && !rect && pen.draft.size() >= 2)     // freeform: the closing side from the cursor
                    Dashed(dl, t, P(pen.draft[0].x, pen.draft[0].z), pen.ok ? col : bad, Px(1.4f), 4 * k, 5 * k);
                for (size_t i = 0; i + 1 < pen.cands.size(); i++) {   // the other candidates: small rings (the plain cursor point has none)
                    if (int(i) == pen.picked) continue;
                    const ImVec2 q = P(pen.cands[i].x, pen.cands[i].z);
                    dl->AddCircle(q, 3.5f * k, pen.cands[i].valid ? kMuted : Col(bad, 0.7f), 10, Px(1.2f));
                }
                if (sc.kind != dtools::SnapKind::Free) {         // the snap badge: a ring and a cross on the target
                    dl->AddCircle(t, 8 * k, mark, 20, Px(2.0f));
                    dl->AddLine(ImVec2(t.x - 5 * k, t.y), ImVec2(t.x + 5 * k, t.y), mark, Px(1.5f));
                    dl->AddLine(ImVec2(t.x, t.y - 5 * k), ImVec2(t.x, t.y + 5 * k), mark, Px(1.5f));
                } else dl->AddCircle(t, 5 * k, mark, 14, Px(1.5f));
                // the readout beside the cursor
                labelTip = t;
                using namespace l10n;
                readout.push_back({SnapPreview(pen, in.independent), mark});
                if (std::isfinite(sc.angleDeg))
                    readout.push_back({Format(SnapAngle, fMonoBold, {PreviewNumber(sc.angleDeg, "%.0f")}), kInk});
                if (!pen.ok) readout.push_back({DrawingReason(pen.why, fMonoBold, true), bad});
                const auto& pl = road ? pen.seen : pen.place;
                if (pl.haveFrom && !rect) {
                    if (automatic && pen.nextRoad.relinked) readout.push_back({Format(PreviewEnd, fMonoBold), kInk});
                    readout.push_back({Compose(fMonoBold, [&](Sentence& tr) {
                        return tr(PreviewLeg, {PreviewDistance(pl.length), road && pen.locks.length ? " " + tr(PreviewLock) : "",
                                               PreviewNumber(pl.bearing, "%03.0f"), road && pen.locks.bearing ? " " + tr(PreviewLock) : ""});
                    }), kInk});
                }
                if (!road) {
                    if (pen.havePadTarget)
                        readout.push_back({Format(PreviewCorner, fMonoBold, {PreviewNumber(readout::Length(pen.padTarget))}), kInk});
                    else readout.push_back({Format(PreviewNoCorner, fMonoBold), kInk});
                    for (auto& summary : PadSummary(pen, rect, in)) readout.push_back({std::move(summary), kInk});
                } else {
                    readout.push_back({Compose(fMonoBold, [&](Sentence& tr) {
                        const auto height = PreviewNumber(readout::Length(pl.y));
                        const auto lock = pen.locks.elev ? " " + tr(PreviewLock) : "";
                        if (!pl.haveFrom) return tr(PreviewHeight, {height, lock});
                        return tr(PreviewGrade, {height, lock, PreviewNumber(pl.grade, "%+.1f"),
                                                 pen.locks.grade ? " " + tr(PreviewLock) : ""});
                    }), kInk});
                }
                if (pl.haveGround && (road || pen.havePadTarget))
                    readout.push_back({GroundPreview(pl.ground, road ? pl.cutFill : pl.ground - pen.padTarget), kInk});
            }
            if (splitDraft) draftLayers.SetCurrentChannel(dl, 1);
            {                                                  // drawing instructions and last refusal
                std::vector<DraftLine> lines;
                auto instruction = [&](l10n::Message msg, ImU32 ink = kInk) {
                    lines.push_back({l10n::Format(msg, fMonoBold), ink});
                };
                lines.push_back({DraftDestination(in, pen), pen.target.area >= 0 ? kInk : bad});
                instruction(road ? l10n::DrawRoadHint : rect ? l10n::PadRectHint : l10n::PadOutlineHint);
                instruction(pen.draft.empty() ? l10n::DrawExitHint : l10n::DrawClearHint);
                if (road && in.independent) instruction(l10n::PreviewJunction);
                if (automatic && (pen.finishRoad.relinked || pen.nextRoad.relinked))
                    instruction(pen.finishRoad.relinked ? l10n::PreviewFinishLinks : l10n::PreviewNewLinks, IM_COL32(165, 64, 12, 255));
                if (pen.target.area < 0 && !pen.colourWhy.empty())
                    lines.push_back({l10n::DrawingReason(pen.colourWhy, fMonoBold), bad});
                if (!road) lines.push_back({PadHeightHint(pen), kInk});
                if (!pen.note.empty() && ImGui::GetTime() < pen.noteUntil) {
                    if (pen.noteMessage.text[0]) instruction(pen.noteMessage, bad);
                    else lines.push_back({l10n::DrawingReason(pen.note, fMonoBold), bad});
                }

                // Start below the legend and keep text left of the movable Properties panel.
                // Wrap each line so neither the panel nor the canvas clips the instructions.
                float x = a.x + 8 * k, right = b.x - 8 * k;
                float y = st.legendBounds.w > st.legendBounds.y ? st.legendBounds.w + 8 * k : a.y + 8 * k;
                if (st.panelRect.z > st.panelRect.x && st.panelRect.w > y) {
                    if (st.panelRect.x > x + 140 * k) right = std::min(right, st.panelRect.x - 8 * k);
                    else x = std::max(x, st.panelRect.z + 8 * k);
                }
                const float width = std::max(40 * k, std::min(700 * k, right - x - 4 * k));
                for (const auto& line : lines) {
                    Font f(line.label.font, kSmall);
                    for (const auto& part : wordwrap::BreakFit(line.label.text, width, [](const std::string& t) { return ImGui::CalcTextSize(t.c_str()).x; })) {
                        Tag(dl, ImVec2(x, y), line.ink, part.c_str(), taken, true);
                        const ImVec4 r = taken.back();
                        if (st.draftHintRect.z <= st.draftHintRect.x) st.draftHintRect = r;
                        else { st.draftHintRect.z = std::max(st.draftHintRect.z, r.z); st.draftHintRect.w = std::max(st.draftHintRect.w, r.w); }
                        y += ImGui::CalcTextSize(part.c_str()).y + 3 * k;
                    }
                }
            }
            if (!readout.empty()) {
                const float inset = 6*k, gap = 3*k;
                float room = b.x - a.x;
                if (st.panelRect.z > st.panelRect.x && st.panelRect.w - st.panelRect.y > 0.5f * (b.y - a.y))
                    room = std::max(st.panelRect.x - a.x, b.x - st.panelRect.z);
                const float width = std::max(40*k, room - 2*inset - 12*k);
                auto measure = [](const std::string& s) { return ImGui::CalcTextSize(s.c_str()).x; };
                ImVec2 block(0, 2*inset - gap);
                for (auto& line : readout) {
                    Font f(line.label.font, kSmall);
                    if (measure(line.label.text) > width) {
                        const auto parts = wordwrap::BreakFit(line.label.text, width, measure);
                        line.label.text.clear();
                        for (const auto& part : parts) {
                            if (!line.label.text.empty()) line.label.text += '\n';
                            line.label.text += part;
                        }
                    }
                    const ImVec2 extent = ImGui::CalcTextSize(line.label.text.c_str());
                    block.x = std::max(block.x, extent.x + 2*inset);
                    block.y += extent.y + gap;
                }
                const ImVec2 p = DraftLabelOrigin(labelTip, block, a, b, st.panelRect, k,
                                                  st.draftHintRect, st.legendBounds, st.scaleRect, preview);
                const ImVec2 end(p.x + block.x, p.y + block.y);
                st.draftReadoutRect = ImVec4(p.x, p.y, end.x, end.y);
                dl->AddRectFilled(p, end, IM_COL32(252, 244, 212, 248), 3*k);
                dl->AddRect(p, end, kMuted, 3*k);
                ImVec2 origin(std::floor(p.x + inset), std::floor(p.y + inset));
                for (const auto& line : readout) {
                    Font f(line.label.font, kSmall);
                    dl->AddText(origin, line.ink, line.label.text.c_str());
                    origin.y += ImGui::CalcTextSize(line.label.text.c_str()).y + gap;
                }
            }
        }
        if (splitDraft) draftLayers.Merge(dl);
        dl->PopClipRect();
        Frame(dl, a, b, Px(2), kInk);

        // ---- dedicated bottom toolbar (#36) + cursor/hint footer (#39)
        const float footStartY = ImGui::GetCursorScreenPos().y;
        if (!st.focus) {
            bool lockedSelFoot = false;
            for (auto& r : chosen) if (r.area >= 0 && (in.Locked(r.area))) lockedSelFoot = true;
            DrawBottomToolbar(st, in, hasSel, selFeature, selPoint, chosen, lockedSelFoot, size.x);
        } else {
            st.lastBottomBarH = 0;
        }
        // ---- under the map: what is at the cursor (or where you are), then the stick / the state of things
        {
            const bool moving = held >= 0;
            const bool at = moving || hov || in.have;
            const double x = moving ? toX : hov ? P.X(mouse.x) : in.px, z = moving ? toZ : hov ? P.Z(mouse.y) : in.pz;
            float gy = 0; const bool g = at && in.ground && in.ground(float(x), float(z), &gy);
            double dy = 0; bool dSlope = false; bool d = false;   // the proposed surface, as the tint and the contours
            if (at && in.design && SyncSurf(st, hashes)) {
                const vol::Ground gr = [&in](float gx, float gz, float* gyy) { return in.ground && in.ground(gx, gz, gyy); };
                vol::Hit hit; d = st.surf.At(x, z, gr, &hit); dy = hit.y; dSlope = hit.slope;
            }
            const ImVec2 p = ImGui::GetCursorScreenPos();
            float tx = p.x;
            auto put = [&](const char* label, const char* value, ImU32 col, ImFont* title = fBold, ImFont* face = fMonoBold) {
                if (*label) { Font f(title, kCaps); dl->AddText(ImVec2(tx, p.y + 2 * k), kMuted, label); tx += ImGui::CalcTextSize(label).x + 5 * k; }
                { Font f(face, kMono); dl->AddText(ImVec2(tx, p.y), col, value); tx += ImGui::CalcTextSize(value).x + 14 * k; }
            };
            if (at) {
                using namespace l10n;
                auto reading = [&](Message msg, double metres, ImU32 colour = kInk, bool valid = true, bool units = false) {
                    const auto label = Resolve(msg, fBold);
                    char v[48];
                    snprintf(v, sizeof v, "%.2f%s%s", readout::Length(metres), units ? " " : "", units ? readout::Unit() : "");
                    put(label.text, valid ? v : "--", colour, label.font);
                };
                reading(moving ? QtyMoveEast : hov ? QtyCursorEast : QtyYouEast, x + in.e0);
                put("N", PreviewNumber(readout::Length(-z + in.n0)).c_str(), kInk);  // compact E/N pair
                reading(QtyGround, gy, kInk, g);
                float oy = 0;
                if (in.original && in.original(float(x), float(z), &oy) && std::isfinite(oy) && std::fabs(oy - (g ? gy : oy)) >= 0.01f)
                    reading(QtyOrig, oy, kMuted);
                if (moving) reading(QtyMoved, std::hypot(toX - st.drag.x, toZ - st.drag.z), kRed, true, true);
                else if (d) {
                    reading(dSlope ? QtySlope : QtyDesign, dy);
                    float ref = gy; bool r = g;                   // cut / fill as the tint: vs now, or vs the original
                    if (st.tint && st.tintOrig && in.original) { float o = 0; r = in.original(float(x), float(z), &o) && std::isfinite(o); ref = o; }
                    if (r) {
                        const double delta = ref - dy;
                        const auto line = CutFillLine(delta);
                        put("", line.text.c_str(), std::fabs(delta) < 0.03 ? IM_COL32(40, 120, 50, 255) : delta > 0 ? kRed : IM_COL32(40, 80, 160, 255), fBold, line.font);
                    }
                }
            }
            {                                              // the status bar's right side: grade at the cursor, snapping, the tool
                char gv[32] = ""; ImU32 gc = kInk; const char* gl = "GRADE";
                double pct = 0;
                if (at && d && st.design.Slope(x, z, &pct)) { snprintf(gv, sizeof gv, "%.1f %%", pct); }
                else if (at && g && st.ground.Slope(x, z, &pct)) { snprintf(gv, sizeof gv, "%.1f %%", pct); gl = "GROUND GRADE"; }
                if (*gv) gc = pct <= in.grades.okPct ? IM_COL32(40, 120, 50, 255) : pct <= in.grades.maxPct ? IM_COL32(170, 110, 0, 255) : kRed;
                std::string sn = StatusSnap(st, io.KeyAlt, io.KeyShift, moving && snap.ring);
                if (in.independent && st.edit && !st.pen.kind && !st.moveAll)
                    sn = snap.point || addSnap ? "point" : snap.ring ? "ring" : st.placeStick ? "Shift: points" : "Shift: points / rings";
                auto status = [&](const char* source, bool mode) {
                    return l10n::Compose(fMonoBold, [&](l10n::Sentence& tr) {
                        std::string value = source;
                        if (!mode && value.starts_with("on, grid ")) {
                            const int grid = std::clamp(st.pen.gridIdx, 0, 4);
                            value = tr(l10n::FootGrid, {PreviewNumber(readout::Length(kGridSteps[grid]), "%.4g"), readout::Unit()});
                        } else if (auto msg = l10n::FindCaption(source)) value = tr(*msg);
                        else tr.complete = false;
                        return mode && in.independent ? tr(l10n::FootMode, {value}) : value;
                    });
                };
                const auto mode = status(in.independent && st.placeStick ? "PLACE POINT" : StatusMode(st), true);
                const auto snapText = status(sn.c_str(), false);
                struct Part { l10n::Label label, value; ImU32 col; } parts[3]; int np = 0;
                if (*gv) parts[np++] = {l10n::Caption(gl, fBold), {gv, fMonoBold}, gc};
                if (!sn.empty()) parts[np++] = {l10n::Caption("SNAP", fBold), {snapText.text.c_str(), snapText.font}, kInk};
                parts[np++] = {{"", fBold}, {mode.text.c_str(), mode.font}, kInk};
                auto width = [&](int from) {
                    float wt = 0;
                    for (int i = from; i < np; i++) {
                        { Font f(parts[i].label.font, kCaps); if (*parts[i].label.text) wt += ImGui::CalcTextSize(parts[i].label.text).x + 5 * k; }
                        { Font f(parts[i].value.font, kMono); wt += ImGui::CalcTextSize(parts[i].value.text).x; }
                        if (i + 1 < np) wt += 14 * k;
                    }
                    return wt;
                };
                int from = 0;                              // a narrow map: the grade goes first, then the snap, then the tool
                while (from < np && tx + width(from) > p.x + size.x) from++;
                if (from < np) tx = p.x + size.x - width(from);   // right-aligned
                for (int i = from; i < np; i++) put(parts[i].label.text, parts[i].value.text, parts[i].col, parts[i].label.font, parts[i].value.font);
                st.statusMode = StatusMode(st); st.statusSnap = sn; st.statusGrade = *gv ? pct : std::numeric_limits<double>::quiet_NaN();
            }
            ImGui::Dummy(ImVec2(size.x, std::floor(19 * k)));

            const auto footer = l10n::Compose(fLabel, [&](l10n::Sentence& tr) -> std::string {
                using namespace l10n;
                auto undoLabel = [&] { return undoKey.empty() ? tr(FootDefaultUndo) : undoKey; };
                auto length = [](double value, const char* fmt = "%.2f") { return PreviewNumber(readout::Length(value), fmt); };
                const char* unit = readout::Unit();
                if (in.typing) return tr(FootType, {HeightTitle(tr, in), HeightEntryValue(in)});
                if (st.ruler.Active() || st.pen.kind)
                    return tr(!st.ruler.Active() ? DraftFooter(st.pen) : st.ruler.mode == Ruler::Road ? MapRulerRoad :
                              st.ruler.to ? MapRulerAgain : st.ruler.from ? MapRulerSecond : MapRulerFirst);
                if (allShow || (st.edit && st.clearAllArm)) {
                    if (allShow && !Inside(mouse, a, b)) return tr(FootOutside);
                    const Extent ex = SticksExtent(in.design);
                    const auto n = std::to_string(ex.sticks), groups = std::to_string(ex.colours);
                    const auto pl = tr.index || ex.sticks == 1 ? "" : "s";
                    const auto gp = tr.index || ex.colours == 1 ? "" : "s";
                    if (!allShow && in.independent) return tr(FootClearProject, {n, pl, groups, gp, undoLabel()});
                    auto count = tr(in.independent ? FootPoints : FootStakes, {n, pl, groups, gp});
                    if (!allShow) return tr(FootClearStakes, {count, undoLabel()});
                    return tr(FootMove, {count, length(allDx, "%+.2f"), length(-allDz, "%+.2f"), unit, allCut ? tr(FootEdge) : ""});
                }
                if (moving) {
                    const auto& ft = in.design->f[heldFeature];
                    const auto& q = ft.pts[heldPoint];
                    auto num = std::to_string(q.n ? size_t(q.n) : heldPoint + 1);
                    if (!Inside(mouse, a, b)) return tr(FootLeave, {ft.name, num});
                    if (snap.point) return tr(FootPoint, {ft.name, num, length(snap.point->y)});
                    if (snap.ring) return tr(FootRing, {ft.name, num, snap.on->name, std::to_string(snap.ring->num), length(snap.ring->p.y)});
                    return tr(in.independent ? FootMovePoint : FootMoveStake, {ft.name, num});
                }
                if (hover >= 0) {
                    size_t fi = 0, pi = 0;
                    if (!in.design->At(size_t(hover), &fi, &pi)) return {};
                    const auto& ft = in.design->f[fi]; const auto& q = ft.pts[pi];
                    float sg = 0;
                    auto cf = in.ground && in.ground(float(q.x), float(q.z), &sg) ? CutFillText(tr, sg - q.y) : "";
                    std::string note;
                    if (in.aligns) for (auto& al : *in.aligns)
                        if (al.feature == fi) for (auto& bd : al.bends)
                            if (bd.id == q.id && bd.n == q.n && !bd.note.empty()) note = "  -  " + BendText(tr, bd.note);
                    return tr(FootHover, {ft.name, std::to_string(q.n ? size_t(q.n) : pi + 1), length(q.y), cf, note,
                                          tr(st.edit ? FootDrag : FootPick)});
                }
                std::string state;
                if (ramp::Any(st.ramp)) {
                    auto rf = RampRoad(in, st.ramp);
                    auto from = RampName(rf, st.ramp.from), to = RampName(rf, st.ramp.to);
                    if (!ramp::Full(st.ramp)) state = st.ramp.from ? tr(FootStart, {from}) : tr(FootEnd, {to});
                    else if (rv.ok && rv.applied) state = tr(FootApplied, {from, to, PreviewNumber(rv.markedGrade * 100, "%+.1f")});
                    else if (rv.ok && rampBig) state = tr(FootBig, {from, to, length(rv.maxMove), unit, tr(rampArmed ? FootConfirm : FootPlan)});
                    else state = tr(FootMarked, {from, to, ShortcutSuffix(in, "grade road")});
                } else if (!in.ground) state = tr(FootMissing);
                else if (st.groundNext.w) state = tr(FootScan, {std::to_string(int(100 - 100 * st.groundNext.left / std::max<size_t>(st.groundNext.Size(), 1)))});
                else if (st.egStep > 0) {
                    if (st.cfContours && st.cfStep > st.cfWant + 1e-9 && st.cfWant > 0)
                        state = tr(FootIntervals, {length(st.egStep, "%.4g"), unit, length(st.cfStep, "%.4g"), unit, length(st.cfWant, "%.4g")});
                    else state = tr(FootContour, {length(st.egStep, "%.4g"), unit});
                }
                if (!state.empty()) state += "  -  ";
                if (st.vehicle && (!st.edit || !st.moveAll)) {
                    auto back = std::isfinite(st.vAngle) ? tr(FootFollow) : "";
                    if (!st.edit && !st.vPinned && !std::isfinite(st.vAngle)) state += tr(RigDrag) + "  -  ";
                    if (st.sweep)
                        return state + tr(RigHint, {VehicleCaption(tr, VehicleOf(in))}) + back;
                    if (st.edit) return state + tr(in.independent ? FootEditPoint : FootEditStake, {tr(st.vPinned ? FootUnpin : FootFix)}) + back;
                    const auto& vehicle = VehicleOf(in);
                    const auto name = VehicleCaption(tr,vehicle);
                    auto l = length(vehicle.length, "%.1f"), w = length(vehicle.width, "%.1f"), circle = length(2 * turn::SweptRadius(vehicle), "%.1f");
                    auto description = turn::Pivots(vehicle) ? tr(FootPivot, {name, l, w, unit, circle, unit})
                        : tr(FootTurn, {name, l, w, unit, length(turn::MinRadius(vehicle), "%.1f"), unit, circle, unit});
                    return state + description + tr(st.vPinned ? FootRelease : FootPin) + back;
                }
                if (!st.edit) return state + tr(FootView);
                if (st.placeStick && !st.moveAll) return state + tr(in.independent ? FootPlacePoint : FootPlaceStake);
                return state + tr(st.moveAll ? FootAll : FootEdit) + tr(FootUndo, {undoLabel()});
            });
            PanelNote(footer.text.c_str(), ImGui::GetContentRegionAvail().x, kMuted, footer.font, true);
            // #39: Measure exact footer height (bottom toolbar + cursor row + wrapped hint) so next frame never clips it
            const float footEndY = ImGui::GetCursorScreenPos().y;
            st.lastFootH = std::max(0.0f, footEndY - footStartY + std::floor((st.full ? 12.0f : 6.0f) * k));
        }
        // The host toast can be obscured by the map. Draw the active notice over
        // the canvas so it can wrap without moving the toolbar or taking input.
        // Menus remain open while their actions are used. Keep both banners clear of
        // the current popup and the movable Properties panel without moving either.
        // The legend moves a banner sideways first. If nothing leaves room above
        // the lower toolbar, stay inside the canvas instead of covering its buttons.
        auto bannerAt = [&](float width, float height, float start) {
            const ImVec4 obstacles[] = {ToolMenuRect(), st.panelRect, st.legendBounds};
            const float left = a.x + 8 * k, right = b.x - 8 * k - width, bottom = b.y - 8 * k - height;
            const float centre = a.x + (size.x - width) * 0.5f;
            ImVec2 best(centre, std::numeric_limits<float>::infinity());
            for (float x : {centre, st.legendBounds.z + 8 * k, st.panelRect.x - 8 * k - width, right, left}) {
                if (x != centre && (x < left || x > right)) continue;
                float y = start;
                for (int pass = 0; pass < 3; ++pass) for (const ImVec4& r : obstacles)
                    if (r.z > r.x && r.w > r.y && x < r.z && x + width > r.x && y < r.w && y + height > r.y)
                        y = r.w + 8 * k;
                if (y <= bottom && y < best.y) best = ImVec2(x, y);
            }
            if (!std::isfinite(best.y)) best.y = std::max(a.y, std::min(start, bottom));
            return ImVec2(std::floor(best.x), std::floor(best.y));
        };
        float noticeBottom = a.y + 12 * k;
        // A recorder status goes under the result it would otherwise replace.
        for (const char* text : {in.notice, in.recorderNotice}) {
            if (!text || !*text) continue;
            const auto caption = PlayerNotice(text, fBold);
            Font f(caption.font, kSmall);
            const float padX = std::floor(14 * k), padY = std::floor(8 * k);
            const float maxBoxW = std::max(160 * k, std::min(size.x - 32 * k, 680 * k));
            const float maxTextW = std::max(80 * k, maxBoxW - 2 * padX);
            const std::string notice = caption.text == text ? NoticeText(text, maxTextW) : WrappedText(caption.text.c_str(), maxTextW);
            // Fall back to ImGui wrapping for a token wider than the entire card.
            ImVec2 ts = ImGui::CalcTextSize(notice.c_str());
            const float wrap = ts.x > std::ceil(maxTextW) ? maxTextW : 0;
            if (wrap) ts = ImGui::CalcTextSize(notice.c_str(), nullptr, false, wrap);
            const float boxW = std::min(maxBoxW, ts.x + 2 * padX);
            const float boxH = ts.y + 2 * padY;
            const auto [bx, by] = bannerAt(boxW, boxH, noticeBottom);
            (text == in.notice ? st.noticeRect : st.recorderRect) = ImVec4(bx, by, bx + boxW, by + boxH);
            ImDrawList* wdl = ImGui::GetWindowDrawList();
            wdl->AddRectFilled(ImVec2(bx + 3 * k, by + 3 * k), ImVec2(bx + boxW + 3 * k, by + boxH + 3 * k), IM_COL32(0, 0, 0, 48));
            wdl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + boxW, by + boxH), IM_COL32(252, 244, 212, 248));
            wdl->AddRect(ImVec2(bx, by), ImVec2(bx + boxW, by + boxH), kInk, 0, 0, Px(2));
            wdl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(bx + padX, by + padY),
                         kInk, notice.c_str(), nullptr, wrap);
            st.noticeDrawn = true;
            noticeBottom = by + boxH + 8 * k;
        }
        // Num5 manual height entry: visible inside map mode (windowed, focus, or full-screen) as well as on the survey slip.
        if (in.typing) {
            const auto title = l10n::Compose(fBlack, [&](l10n::Sentence& tr) { return HeightTitle(tr, in); });
            const std::string val = HeightEntryValue(in);
            const auto instruction = l10n::Resolve(l10n::FootKeys, fLabel);
            const char* hint = instruction.text;
            const float padX = std::floor(14 * k), padY = std::floor(8 * k);
            const float maxBoxW = std::max(180 * k, std::min(size.x - 32 * k, 620 * k));
            const float maxTextW = std::max(80 * k, maxBoxW - 2 * padX);
            ImVec2 tsTitle{}, tsVal{}, tsHint{};
            { Font f(title.font, kLabel); tsTitle = ImGui::CalcTextSize(title.text.c_str()); }
            { Font f(fMonoBold, kLabel); tsVal = ImGui::CalcTextSize(val.c_str()); }
            { Font f(instruction.font, kSmall); tsHint = ImGui::CalcTextSize(hint, nullptr, false, maxTextW); }
            const float topW = tsTitle.x + 18 * k + tsVal.x;
            const float row1H = std::max(tsTitle.y, tsVal.y);
            const float boxW = std::min(maxBoxW, std::max(topW, tsHint.x) + 2 * padX);
            const float boxH = row1H + 4 * k + tsHint.y + 2 * padY;
            const auto [bx, by] = bannerAt(boxW, boxH, noticeBottom);
            ImDrawList* wdl = ImGui::GetWindowDrawList();
            wdl->AddRectFilled(ImVec2(bx + 3 * k, by + 3 * k), ImVec2(bx + boxW + 3 * k, by + boxH + 3 * k), IM_COL32(0, 0, 0, 52));
            wdl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + boxW, by + boxH), IM_COL32(252, 244, 212, 248));
            wdl->AddRect(ImVec2(bx, by), ImVec2(bx + boxW, by + boxH), kRed, 0, 0, Px(2));
            { Font f(title.font, kLabel); wdl->AddText(ImVec2(bx + padX, by + padY), kInk, title.text.c_str()); }
            { Font f(fMonoBold, kLabel); wdl->AddText(ImVec2(bx + boxW - padX - tsVal.x, by + padY), kRed, val.c_str()); }
            { Font f(instruction.font, kSmall); wdl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(bx + padX, by + padY + row1H + 4 * k), kMuted, hint, nullptr, maxTextW); }
            st.typingRect = ImVec4(bx, by, bx + boxW, by + boxH);
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    return clicked;
}

}  // namespace mapview
