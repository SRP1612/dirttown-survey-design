// test_guide.h - Wave 0 guided testing: an optional small paper panel that walks the player through the ramp
// (RR1-RR4), banked-curve and trimmed-pad checks of dev/TESTING.md. Header only.
//
// It never decides pass or fail. A step moves on only on evidence (a verified mod event, a full FROM / TO mark,
// or a physical F8 capture taken with the step's prerequisites met) or when the player presses Skip / Next on the
// map. Each move is journalled as evidence::Event("guide", {test_id, status}) with status observed / next /
// skipped; the session review decides the result.
//
//     // in ML_FRAME, after ml->ImGui(&g) and paper::Begin(g), only while guided mode is on:
//     testguide::Draw(mapOpen, editOn, fromAndToMarked, rampedThisFrame, undoneThisFrame, bankedBendExists,
//                     padTrimActive, f8PressedThisFrame);
//     // on a new load / session, or when guided mode is turned on:
//     testguide::Reset();
//
// `ramped` / `undone` are one-frame flags: Draw clears the one it consumes (sets it false) so a single event can
// never advance two steps. F8 is the player's physical key: the guide only prompts for it, never presses it.
// Define TESTGUIDE_NO_UI to get only the step logic (no ImGui / paper), as mod/tests/test_guide_test.cpp does.
#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>
#include "evidence.h"
#ifndef TESTGUIDE_NO_UI
#include <cmath>
#include "paper.h"
#endif

namespace testguide {

// What moves a step on by itself.
enum class Needs { Capture, Marked, Ramped, Undone };

struct Step {
    const char* id;       // TESTING.md item
    const char* title;    // short caps heading
    const char* action;   // what to do
    const char* look;     // what to look at (visual checks), or nullptr
    bool map;             // needs the map open
    bool mapClosed;       // needs the world view (map closed)
    bool edit;            // needs EDIT on
    bool marked;          // needs FROM and TO marked
    bool banked;          // needs a banked bend
    bool trim;            // needs `pad max edge m` trimming a pad
    Needs needs;
};

inline constexpr Step kSteps[] = {
    {"RR1", "RAMP MENU", "Open the map (Ctrl+M) with a road of 6+ sticks at different heights. Open the Ramp v menu (after Draw v).",
     "Ramp v menu after Draw v: Ramp from, Ramp to, Clear; greyed with a pad stick or nothing selected. "
     "Press F8 when it is on screen.",
     true, false, false, false, false, false, Needs::Capture},
    {"RR2", "MARK FROM / TO", "Select G2, press Ramp from. Select G5, press Ramp to.",
     "Buttons read From G2 / To G5, orange squares FROM / TO, an orange band G2-G5, the RAMP line under the map.",
     true, false, false, false, false, false, Needs::Marked},
    {"RR3", "GRADE THE RANGE", "With FROM and TO marked, press Num/ (grade road).",
     "Only the sticks between change, on an even slope; FROM, TO and the other sticks keep their heights.",
     false, false, false, true, false, false, Needs::Ramped},
    {"RR4", "UNDO THE RAMP", "Press Ctrl+Z once.",
     "Every stick of that ramp is back (one undo step).",
     false, false, false, false, false, false, Needs::Undone},
    {"BC4", "BANKED EDGES: MAP", "Bank a bend (Ctrl+Num9), open the map with Curves on.",
     "Banked road edges in cut / fill colours on an ink rim, matching the world ribbon; grey where the ground is "
     "not read yet. Press F8 with the bend in view.",
     true, false, false, false, true, false, Needs::Capture},
    {"BC1", "BANKED RIBBON: WORLD", "Close the map, Ctrl+O, look at the banked bend.",
     "Ribbon red above / blue below / green within 3 cm, darker with depth, no grey / orange. Press F8 with the "
     "ribbon in view.",
     false, true, false, false, true, false, Needs::Capture},
    {"PM2", "TRIMMED PAD: MAP", "Set pad max edge m = 20 so a pad is trimmed; open the map.",
     "The outline follows the row instead of the long chord; left-out triangles as faint dashes; the left-out "
     "stick's card says so. Press F8 with the pad in view.",
     true, false, false, false, false, true, Needs::Capture},
    {"PM3", "TRIMMED PAD: WORLD", "Close the map; G grid and Hold grade on the trimmed pad's colour.",
     "In the old bay the grid / hold read the nearest row edge's level, not the chord's slope. Press F8 standing in "
     "the bay.",
     false, true, false, false, false, true, Needs::Capture},
};
inline constexpr size_t kCount = sizeof(kSteps) / sizeof(kSteps[0]);

enum class Status { Pending, Observed, Next, Skipped };
inline const char* Name(Status s) {
    switch (s) {
        case Status::Observed: return "observed";
        case Status::Next: return "next";
        case Status::Skipped: return "skipped";
        default: return "pending";
    }
}

struct Inputs {
    bool mapOpen = false, edit = false, marked = false, ramped = false, undone = false, banked = false, trim = false,
         captured = false;
};
struct Emit { const char* id; Status status; };

struct Guide {
    size_t at = 0;
    Status status[kCount] = {};
    bool Done() const { return at >= kCount; }
    const Step* Current() const { return Done() ? nullptr : &kSteps[at]; }
};

// The prerequisites the current step still lacks, as short text ("" when all are met).
inline std::string Missing(const Step& s, const Inputs& in) {
    std::string m;
    auto add = [&](const char* t) { if (!m.empty()) m += "; "; m += t; };
    if (s.map && !in.mapOpen) add("open the map (Ctrl+M)");
    if (s.mapClosed && in.mapOpen) add("close the map");
    if (s.edit && !in.edit) add("turn EDIT on");
    if (s.marked && !in.marked) add("mark FROM and TO");
    if (s.banked && !in.banked) add(s.map ? "show Curves and bank a bend" : "show the world overlay and bank a bend");
    if (s.trim && !in.trim) add("set pad max edge m = 20 on a pad with long edges");
    return m;
}

// One frame of step logic. Consumes in.ramped / in.undone when they advance a step. Returns the journal row to
// write, if any (id == nullptr: none). `button`: 0 none, 1 Next, 2 Skip (only honoured with the map open).
inline Emit Update(Guide& g, Inputs& in, int button = 0) {
    const Step* s = g.Current();
    if (!s) return {nullptr, Status::Pending};
    Status out = Status::Pending;
    if (button && in.mapOpen) out = button == 2 ? Status::Skipped : Status::Next;
    else if (Missing(*s, in).empty()) {
        switch (s->needs) {
            case Needs::Capture: if (in.captured) out = Status::Observed; break;
            case Needs::Marked: if (in.marked) out = Status::Observed; break;
            case Needs::Ramped: if (in.ramped) { in.ramped = false; out = Status::Observed; } break;
            case Needs::Undone: if (in.undone) { in.undone = false; out = Status::Observed; } break;
        }
    }
    if (out == Status::Pending) return {nullptr, out};
    g.status[g.at++] = out;
    return {s->id, out};
}

namespace detail {
inline Guide& State() { static Guide g; return g; }
inline void Journal(const Emit& e) {
    if (e.id && evidence::Enabled())
        evidence::Event("guide", evidence::Object{}.Add("test_id", e.id).Add("status", Name(e.status)));
}
}  // namespace detail

inline void Reset() { detail::State() = Guide{}; }

// The panel's own word wrap: ImGui 1.92.9's wrap broke "open the map" as "open t / he map" in game (2026-12-14),
// and Dim() lines did not wrap at all (the red "First:" line ran off the sheet). Lines break at spaces only; a word
// wider than the line goes on a line of its own. measure(text) = its width in the font it is drawn with.
template <class Measure> std::vector<std::string> BreakLines(const std::string& text, float width, Measure measure) {
    std::vector<std::string> out;
    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ') i++;
        size_t j = i;
        while (j < text.size() && text[j] != ' ') j++;
        if (j == i) break;
        const std::string word = text.substr(i, j - i);
        const std::string tryLine = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(tryLine) > width) { out.push_back(line); line = word; }
        else line = tryLine;
        i = j;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// Slip variant: split an oversized word only when necessary, keeping numbers intact.
template <class Measure> std::vector<std::string> BreakFit(const std::string& text, float width, Measure measure) {
    std::vector<std::string> out;
    for (const auto& line : BreakLines(text, width, measure)) {
        bool number = false;
        for (char c : line) if (c >= '0' && c <= '9') number = true;
        if (number || measure(line) <= width) { out.push_back(line); continue; }
        size_t start = 0;
        while (start < line.size()) {
            size_t end = start, fit = start;
            while (end < line.size()) {
                ++end;
                while (end < line.size() && (static_cast<unsigned char>(line[end]) & 0xc0) == 0x80) ++end;
                if (measure(line.substr(start, end - start)) > width && fit > start) break;
                fit = end;
            }
            out.push_back(line.substr(start, fit - start)); start = fit;
        }
    }
    return out;
}

#ifndef TESTGUIDE_NO_UI
namespace detail {
// one paragraph in a face, size and colour, wrapped to the sheet's width by BreakLines
inline void Para(const char* text, ImFont* face, float size, ImU32 col) {
    paper::Font f(face, size);
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    for (const auto& l : BreakLines(text, w, [](const std::string& t) { return ImGui::CalcTextSize(t.c_str()).x; }))
        ImGui::TextUnformatted(l.c_str());
    ImGui::PopStyleColor();
}
}  // namespace detail

inline void Draw(bool mapOpen, bool edit, bool marked, bool& ramped, bool& undone, bool banked, bool trim,
                 bool captured) {
    using namespace paper;
    Guide& g = detail::State();
    Inputs in{mapOpen, edit, marked, ramped, undone, banked, trim, captured};
    const float k = S();
    int button = 0;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 24 * k, 120 * k), ImGuiCond_FirstUseEver, ImVec2(1, 0));
    ImGui::SetNextWindowSize(ImVec2(std::floor(340 * k), 0), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 12 * k));
    const ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground |
                                ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("##survey_design_test_guide", nullptr, fl)) {
        Sheet();
        KeepOnScreen();
        { Font f(fBold, kCaps); ImGui::TextUnformatted("GUIDED TEST"); }
        // progress: x of n, and a bar with one tick per step
        {
            size_t seen = 0, passedOver = 0;
            for (size_t i = 0; i < g.at; i++) (g.status[i] == Status::Observed ? seen : passedOver)++;
            char t[96];
            snprintf(t, sizeof t, "Step %zu of %zu  -  %zu observed, %zu skipped / next", g.Done() ? kCount : g.at + 1,
                     kCount, seen, passedOver);
            Dim(t, kInk);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x, h = std::floor(7 * k), cell = w / float(kCount);
            for (size_t i = 0; i < kCount; i++) {
                const ImVec2 a(std::floor(p.x + cell * i) + 1, p.y), b(std::floor(p.x + cell * (i + 1)) - 1, p.y + h);
                if (i < g.at) dl->AddRectFilled(a, b, g.status[i] == Status::Observed ? kInk : Col(kInk, 0.3f));
                else Frame(dl, a, b, Px(1.0f), i == g.at ? kInk : Col(kInk, 0.4f));
            }
            ImGui::Dummy(ImVec2(w, h + 3 * k));
        }
        Rule();
        if (const Step* s = g.Current()) {
            char t[64];
            snprintf(t, sizeof t, "%s  %s", s->id, s->title);
            { Font f(fBold, kLabel); ImGui::TextUnformatted(t); }
            using detail::Para;
            Para(s->action, fLabel, kSmall, kMuted);
            if (s->look) Para((std::string("Look: ") + s->look).c_str(), fLabel, kSmall, kMuted);
            const std::string miss = Missing(*s, in);
            if (!miss.empty()) Para(("First: " + miss + ".").c_str(), fLabel, kSmall, kRed);
            else switch (s->needs) {
                case Needs::Capture: Para("Ready: press F8 (the key) to capture; that moves on.", fLabel, kSmall, kInk); break;
                case Needs::Marked: Para("Waiting for FROM and TO to be marked.", fLabel, kSmall, kInk); break;
                case Needs::Ramped: Para("Waiting for the ramp (Num/). F8 if anything looks wrong.", fLabel, kSmall, kInk); break;
                case Needs::Undone: Para("Waiting for the undo (Ctrl+Z). F8 if anything looks wrong.", fLabel, kSmall, kInk); break;
            }
            Rule();
            if (mapOpen) {
                const float bw = std::floor((ImGui::GetContentRegionAvail().x - 6 * k) * 0.5f);
                if (Button("Skip##tg", ImVec2(bw, 0), false)) button = 2;
                ImGui::SameLine(0, 6 * k);
                if (Button("Next##tg", ImVec2(bw, 0), false)) button = 1;
                detail::Para("Skip: not tried. Next: checked by eye, no evidence.", fLabel, kSmall, kMuted);
            } else detail::Para("Skip / Next: open the map (Ctrl+M) for the mouse.", fLabel, kSmall, kMuted);
        } else {
            detail::Para("All guided steps done. Nothing here is a pass: say \"review my testing session\" for the results.", fLabel, kSmall, kInk);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();

    detail::Journal(Update(g, in, button));
    ramped = in.ramped;  // cleared only if this step consumed it
    undone = in.undone;
}
#endif

}  // namespace testguide
