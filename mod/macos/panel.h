#pragma once
#include "field.h"
#include "canvas.h"
#include "../src/readout.h"
#include "imgui.h"

namespace macsurvey {
struct Panel {
    Canvas canvas{};
    bool open = false;
    double typedMetres = 0;
    std::string directory;
    void init() {
        if (const char* home = std::getenv("HOME"); home && *home == '/')
            directory = std::string(home) + "/Library/Application Support/SurveyMac";
    }
    static bool button(const char* text, bool enabled = true) {
        ImGui::BeginDisabled(!enabled);
        const bool hit = ImGui::Button(text);
        ImGui::EndDisabled();
        return hit;
    }
    void files(Field& f) {
        using namespace ImGui;
        SeparatorText("LOCAL PROJECT");
        if (f.pending == Request::None) {
            SetNextItemWidth(GetFontSize() * 6);
            SliderInt("##slot", &f.slot, 1, 9, "Slot %d", ImGuiSliderFlags_AlwaysClamp);
            SameLine();
            if (button("Save", f.project.count || f.project.hasDesign))
                f.request(Request::Save, directory.c_str());
            SameLine();
            if (Button("Load")) f.request(Request::Load, directory.c_str());
            SameLine();
            if (Button("New")) f.request(Request::New, directory.c_str());
        } else {
            if (f.pending == Request::Save) TextWrapped("Replace slot %d? Its previous copy becomes the backup.", f.slot);
            else if (f.pending == Request::Load) TextWrapped("Load slot %d for this site? Unsaved edits will be lost.", f.slot);
            else TextWrapped("Start empty? Unsaved edits will be lost.");
            if (Button("Confirm")) {
                const auto request = f.pending;
                if (f.request(request, directory.c_str(), true) && request != Request::Save) {
                    canvas = {};
                    typedMetres = f.project.design;
                }
            }
            SameLine();
            if (Button("Cancel")) f.pending = Request::None;
        }
        if (f.dirty) TextColored({1,.77f,.38f,1}, "Unsaved edits");
    }

    void shots(Field& f, Point player, bool terrain, double east, double north) {
        using namespace ImGui;
        using readout::Length;
        const auto& p = f.project;
        SeparatorText("FIELD POINTS");
        if (button("Record here", terrain && !p.closed)) f.record(player);
        SameLine();
        if (button("Remove", f.selected >= 0)) f.remove();
        SameLine();
        if (button("Undo", f.canUndo)) f.undo();
        if (p.count && BeginTable("shots", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_SizingStretchProp, {0, GetTextLineHeightWithSpacing() * 6})) {
            TableSetupScrollFreeze(0,1);
            TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, GetFontSize()*2.9f);
            for (const char* col : {"East","North","Elev"}) TableSetupColumn(col, ImGuiTableColumnFlags_WidthStretch);
            TableHeadersRow();
            for (int i = 0; i < p.count; ++i) {
                TableNextRow();
                TableSetColumnIndex(0);
                char name[12]; snprintf(name, sizeof name, "P%d", i+1);
                if (Selectable(name, f.selected == i, ImGuiSelectableFlags_SpanAllColumns)) f.selected = i;
                const auto& a = p.points[i];
                TableSetColumnIndex(1); Text("%.2f", Length(east+a.x));
                TableSetColumnIndex(2); Text("%.2f", Length(north-a.z));
                TableSetColumnIndex(3); Text("%.3f", Length(a.ground));
            }
            EndTable();
        }
        if (!p.count) TextWrapped("Walk to each corner, then record it once.");
        if (button(p.closed ? "Reopen line" : "Close boundary", p.count >= 3)) f.boundary();
        SameLine();
        Text("%.2f %s", Length(length(p)), readout::Unit());
        if (p.closed) Text("Area %.2f %s   %s", readout::Area(area(p)), readout::AreaUnit(),
                           inside(p, player.x, player.z) ? "Inside" : "Outside");
        if (p.count) {
            SeparatorText("STAKEOUT");
            if (button("Point", f.selected >= 0)) f.stake = Stake::Point;
            SameLine();
            if (button("Nearest line", p.count >= 2)) f.stake = Stake::Line;
            SameLine();
            if (Button("Off")) f.stake = Stake::Off;
            const auto g = f.guide(player);
            if (g.segment >= 0) {
                Text("%s%d   %.2f %s", f.stake == Stake::Line ? "Leg " : "P", g.segment+1,
                     Length(g.distance), readout::Unit());
                Text("East %+.2f   North %+.2f", Length(g.east), Length(g.north));
            }
        }
    }

    void earthwork(Field& f, Point player, bool terrain, bool target, double targetM) {
        using namespace ImGui;
        const auto& p = f.project;
        SeparatorText("LEVEL DESIGN");
        if (button("Ground here", terrain)) {
            typedMetres = player.ground;
            f.level(typedMetres);
        }
        SameLine();
        if (button("Use target", target)) {
            typedMetres = targetM;
            f.level(typedMetres);
        }
        double typed = readout::Length(typedMetres);
        SetNextItemWidth(GetFontSize()*9);
        if (InputDouble(readout::Unit(), &typed, 0, 0, "%.3f")) typedMetres = readout::Metres(typed);
        SameLine();
        if (Button("Set level")) f.level(typedMetres);
        if (!p.hasDesign) return;
        Text("Level %.3f %s", readout::Length(p.design), readout::Unit());
        if (!p.closed) { TextDisabled("Close a boundary first."); return; }
        if (f.running) {
            ProgressBar(float(f.estimate.progress()), {-1,0});
            if (Button("Cancel estimate")) { f.cancelEstimate(); f.say("Estimate cancelled."); }
        } else if (button("Estimate cut / fill", terrain)) f.calculate();
        const auto& e = f.estimate;
        if (e.done && !e.missing) {
            const double scale = readout::standard ? readout::cubicYardsPerCubicMetre : 1.;
            const char* unit = readout::standard ? "yd3" : "m3";
            TextColored({1,.67f,.42f,1}, "CUT    %.2f %s", e.cut * scale, unit);
            TextColored({.34f,.87f,.94f,1}, "FILL   %.2f %s", e.fill * scale, unit);
            TextDisabled("Snapshot / %d samples", e.samples);
        }
    }

    void draw(Field& f, Point player, bool terrain, double east, double north, bool target, double targetM) {
        using namespace ImGui;
        const auto size = GetIO().DisplaySize;
        const float em = GetFontSize();
        SetNextWindowSize({std::min(70*em,size.x*.94f),std::min(47*em,size.y*.88f)}, ImGuiCond_Appearing);
        SetNextWindowPos({size.x*.5f,size.y*.46f}, ImGuiCond_Appearing, {.5f,.5f});
        SetNextWindowSizeConstraints({std::min(size.x*.8f, 24*em),std::min(size.y*.8f, 20*em)}, size);
        PushStyleColor(ImGuiCol_WindowBg, IM_COL32(16,31,42,252));
        PushStyleColor(ImGuiCol_Text, IM_COL32(235,245,244,255));
        PushStyleColor(ImGuiCol_TextDisabled, IM_COL32(159,187,195,255));
        PushStyleColor(ImGuiCol_Button, IM_COL32(27,91,103,255));
        PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(29,128,137,255));
        PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(18,110,122,255));
        PushStyleColor(ImGuiCol_FrameBg, IM_COL32(36,58,73,255));
        PushStyleColor(ImGuiCol_TitleBgActive, IM_COL32(18,67,81,255));
        PushStyleColor(ImGuiCol_TitleBg, IM_COL32(19,48,59,255));
        PushStyleColor(ImGuiCol_Header, IM_COL32(32,93,108,255));
        PushStyleColor(ImGuiCol_TableHeaderBg, IM_COL32(27,57,68,255));
        PushStyleVar(ImGuiStyleVar_FrameRounding, 4.f);
        PushStyleVar(ImGuiStyleVar_WindowPadding, {em*.8f,em*.7f});
        if (Begin("S&D  /  Survey map###survey_mac_field", &open, ImGuiWindowFlags_NoSavedSettings |
                  ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking)) {
            const auto& p = f.project;
            if (Button("Fit")) canvas = {};
            SameLine();
            if (Button(readout::standard ? "Use metres" : "Use feet")) readout::standard = !readout::standard;
            SameLine();
            Text("%d / %d points", p.count, maxPoints);
            if (GetContentRegionAvail().x > 49 * em) SameLine(24*em);
            char elev[32] = "unavailable";
            if (terrain) snprintf(elev,sizeof elev,"%.3f", readout::Length(player.ground));
            TextWrapped("E %.2f    N %.2f    Elev %s %s", readout::Length(east+player.x),
                        readout::Length(north-player.z), elev, readout::Unit());
            TextWrapped("%s", f.status);
            const ImVec2 avail = GetContentRegionAvail();
            const bool wide = avail.x > 43*em;
            const float col = std::min(avail.x*.51f, 24*em);
            const float width = wide ? avail.x - col - GetStyle().ItemSpacing.x : avail.x;
            const float height = std::max(9*em, wide ? avail.y : avail.y*.47f);
            if (BeginChild("plan", {width,height})) {
                if (!f.detached) {
                    const ImVec2 space = GetContentRegionAvail();
                    const auto g = f.guide(player);
                    const Point destination{player.x+g.east, player.z-g.north, 0};
                    const int hit = drawCanvas(canvas,p,player,f.selected,
                        {std::max(1.f,space.x),std::max(1.f,space.y-GetTextLineHeightWithSpacing()*1.5f)},
                        g.segment >= 0 ? &destination : nullptr);
                    if (hit >= 0 && hit < p.count) f.selected = hit;
                    TextDisabled("Drag to pan   /   Scroll to zoom   /   Click a point");
                } else TextWrapped("Previous survey held. Resume only on the same site, or save and start a new one.");
            }
            EndChild();
            if (wide) SameLine();
            if (BeginChild("tools", {0,0}, ImGuiChildFlags_None, ImGuiWindowFlags_AlwaysVerticalScrollbar)) {
                files(f);
                BeginDisabled(f.pending != Request::None);
                if (f.detached) {
                    if (Button("Resume on this site")) { f.detached = false; canvas = {}; f.say("Survey resumed."); }
                } else {
                    shots(f, player, terrain, east, north);
                    earthwork(f, player, terrain, target, targetM);
                }
                EndDisabled();
            }
            EndChild();
        }
        End();
        PopStyleVar(2);
        PopStyleColor(11);
        if (!open) f.pending = Request::None;
    }
};
}
