#pragma once
#include "field.h"
#include "canvas.h"
#include "../src/readout.h"
#include "imgui.h"

namespace macsurvey {
struct Panel {
    Canvas canvas{};
    bool open = false;
    int page = 0, editing = -1;
    unsigned seen = ~0u;
    double typedMetres = 0, riseEast = 0, riseNorth = 0, fall = 2, widthM = 6, interval = .5;
    bool heat = true, showTerrain = true;
    Point draft{};
    char feature[128]{};
    static void distanceBox(const char* title, double& metres) {
        double value = readout::Length(metres);
        ImGui::SetNextItemWidth(ImGui::GetFontSize()*10);
        if (ImGui::InputDouble(title,&value,0,0,"%.3f")) metres = readout::Metres(value);
    }
    void sync(const Field& f) {
        const auto& p = f.project;
        if (seen != f.revision) {
            editing = -1;
            seen = f.revision;
            typedMetres = p.hasDesign ? p.design : p.count ? p.points[0].ground : 0.;
            riseEast = p.eastGrade;
            riseNorth = p.northGrade;
            widthM = p.road ? p.roadWidth : 6.;
            std::memcpy(feature,p.featureName,sizeof feature);
        }
        if (editing != f.selected) {
            editing = f.selected;
            if (editing>=0 && editing<p.count) draft = p.points[editing];
        }
    }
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
            if (Button("Import .sdpoints")) f.request(Request::Import,directory.c_str());
            SameLine();
            if (button("Export",f.project.count && !f.detached)) f.request(Request::Export,directory.c_str());
            SameLine();
            if (button("Undo",f.canUndo && !f.detached)) f.undo();
        } else {
            if (f.pending == Request::Save) TextWrapped("Replace slot %d? Its previous copy becomes the backup.", f.slot);
            else if (f.pending == Request::Load) TextWrapped("Load slot %d for this site? Unsaved edits will be lost.", f.slot);
            else if (f.pending == Request::Import)
                TextWrapped("Replace unsaved work with survey-%d.sdpoints? Check that the site matches.",f.slot);
            else if (f.pending == Request::Export)
                TextWrapped("Create survey-%d.sdpoints? Point labels stay local. A designed pad uses design elevations.",f.slot);
            else TextWrapped("Start empty? Unsaved edits will be lost.");
            if (Button("Confirm")) {
                const auto request = f.pending;
                if (f.request(request, directory.c_str(), true) && request != Request::Save && request != Request::Export) {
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
        if (button(p.closed ? "Reopen line" : "Close boundary", p.count >= 3 && !p.road)) f.boundary();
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

    void editor(Field& f, Point player, bool terrain, double east, double north) {
        using namespace ImGui;
        SeparatorText("FEATURE NAME");
        SetNextItemWidth(GetFontSize()*13);
        InputText("##feature",feature,sizeof feature);
        SameLine();
        if (button("Rename", f.project.count>0 && strcmp(feature,f.project.featureName)!=0)) {
            f.edit();
            std::memcpy(f.project.featureName,feature,sizeof feature);
            f.say("Feature renamed.");
        }
        if (editing<0) { TextWrapped("Select a point in the list or on the map."); return; }
        SeparatorText("EDIT POINT");
        Text("P%d   /   %s",editing+1,readout::Unit());
        SetNextItemWidth(GetFontSize()*13);
        InputText("Name",draft.name,sizeof draft.name);
        double e = draft.x+east, n = north-draft.z;
        distanceBox("East",e);
        if (IsItemEdited()) draft.x = e-east;
        distanceBox("North",n);
        if (IsItemEdited()) draft.z = north-n;
        distanceBox("Elevation",draft.ground);
        if (button("Use my position",terrain)) {
            draft.x = player.x; draft.z = player.z; draft.ground = player.ground;
        }
        if (Button("Apply point")) f.amend(draft);
        SameLine();
        if (Button("Reset")) draft = f.project.points[editing];
        TextWrapped("Apply before changing selection. Point names stay in the Mac slot.");
    }

    void earthwork(Field& f, Point player, bool terrain, bool target, double targetM) {
        using namespace ImGui;
        const auto& p = f.project;
        SeparatorText("DESIGN PLANE");
        if (p.road) { TextWrapped("Remove the road on the Road tab first."); return; }
        if (button("Ground here", terrain)) {
            typedMetres = player.ground;
            riseEast = riseNorth = 0;
            f.level(typedMetres);
        }
        SameLine();
        if (button("Use target", target)) {
            typedMetres = targetM;
            riseEast = riseNorth = 0;
            f.level(typedMetres);
        }
        distanceBox("P1 elevation",typedMetres);
        if (Button("Set level")) f.level(typedMetres);
        PushItemWidth(GetFontSize()*9);
        InputDouble("East rise %",&riseEast,0,0,"%.3f");
        InputDouble("North rise %",&riseNorth,0,0,"%.3f");
        if (button("Apply slopes",p.count>0)) f.level(typedMetres,riseEast,riseNorth);
        InputDouble("Fall %",&fall,0,0,"%.3f");
        PopItemWidth();
        if (button("Drain toward selected",f.selected>0)) f.drain(typedMetres,fall);
        if (f.selected<=0) TextWrapped("Select a point beyond P1 for drainage.");
        if (!p.hasDesign) return;
        SeparatorText("APPLIED");
        Text("P1 %.3f %s  E %+.2f%%  N %+.2f%%",readout::Length(p.design),readout::Unit(),p.eastGrade,p.northGrade);
        if (Button("Remove plane")) { f.clearDesign(); return; }
        if (!p.closed) { TextDisabled("Close a boundary first."); return; }
        if (terrain && inside(p,player.x,player.z)) {
            const double h = designAt(p,player.x,player.z);
            Text("Here %.3f   %s %.3f %s", readout::Length(h),player.ground>=h?"CUT":"FILL",
                 readout::Length(std::abs(player.ground-h)), readout::Unit());
        }
        if (f.running) {
            ProgressBar(float(f.estimate.progress()), {-1,0});
            if (Button("Cancel estimate")) { f.cancelEstimate(); f.say("Estimate cancelled."); }
        } else if (button("Estimate cut / fill", terrain && !f.scanning)) f.calculate();
        const auto& e = f.estimate;
        if (e.done && !e.missing) {
            const double scale = readout::standard ? readout::cubicYardsPerCubicMetre : 1.;
            const char* unit = readout::standard ? "yd3" : "m3";
            TextColored({1,.67f,.42f,1}, "CUT    %.2f %s", e.cut * scale, unit);
            TextColored({.34f,.87f,.94f,1}, "FILL   %.2f %s", e.fill * scale, unit);
            TextDisabled("Snapshot / %d samples", e.samples);
        }
    }

    void elevations(Field& f, Point player, bool terrain) {
        using namespace ImGui;
        const auto& c = f.contours;
        SeparatorText("TERRAIN SNAPSHOT");
        TextWrapped("33 x 33 readings around the survey, or 32 m around you with no points.");
        if (f.scanning) {
            ProgressBar(float(c.progress()),{-1,0});
            if (Button("Cancel scan")) { f.clearContours(); f.say("Scan cancelled."); }
            return;
        }
        if (button("Scan terrain",terrain && !f.running)) {
            if (f.scan(player)) showTerrain = true;
        }
        if (!c.done) return;
        SameLine();
        if (Button("Clear scan")) { f.clearContours(); f.say("Scan cleared."); return; }
        if (!c.hasData()) { TextWrapped("No valid heights. Check the loader log."); return; }
        Checkbox("Contours",&showTerrain);
        SameLine();
        Checkbox("Shading",&heat);
        SetNextItemWidth(GetFontSize()*10);
        float display = float(readout::Length(interval));
        if (SliderFloat("Interval",&display,float(readout::Length(.05)),float(readout::Length(5.)),
                        "%.2f",ImGuiSliderFlags_AlwaysClamp)) interval = readout::Metres(display);
        Text("Actual interval %.2f %s",readout::Length(c.effectiveInterval(interval)),readout::Unit());
        TextColored({.45f,.79f,1,1},"Low    %.2f %s",readout::Length(c.low),readout::Unit());
        TextColored({1,.78f,.41f,1},"High   %.2f %s",readout::Length(c.high),readout::Unit());
        Text("Missing %d / %d",c.missing,c.total);
        TextWrapped("Steep areas may use a wider interval. Rescan after moving points or changing terrain.");
    }
    void roads(Field& f, Point player, bool terrain) {
        using namespace ImGui;
        using readout::Length;
        const auto& p = f.project;
        SeparatorText("ROAD ALIGNMENT");
        if (p.closed || p.hasDesign || p.count<2) {
            TextWrapped("Use two or more points. Remove any plane on Pad and reopen the boundary on Points first.");
            return;
        }
        distanceBox("Full width",widthM);
        if (Button(p.road ? "Apply width" : "Create road")) f.align(widthM);
        if (!p.road) return;
        SameLine();
        if (Button("Remove road")) { f.clearDesign(); return; }
        Text("Width %.2f   Length %.2f %s", Length(p.roadWidth),Length(length(p)),readout::Unit());
        if (f.selected>=0) Text("P%d station %.2f %s",f.selected+1,Length(stationAt(p,f.selected)),readout::Unit());
        const auto r = roadReading(p,player);
        if (r.segment<0) return;
        SeparatorText("AT YOUR POSITION");
        Text("Leg %d   Grade %+.2f%%",r.segment+1,r.grade);
        Text("Station %.2f   Offset %+.2f",Length(r.station),Length(r.offset));
        Text("Centre elevation %.3f %s",Length(r.elevation),readout::Unit());
        if (!r.within) TextDisabled("Outside road");
        else if (terrain) Text("%s %.3f %s",player.ground>=r.elevation ? "CUT" : "FILL",
                               Length(std::abs(player.ground-r.elevation)),readout::Unit());
        TextWrapped("Station starts at P1. Positive offsets are right. Edit point elevations to change grades.");
    }
    void draw(Field& f, Point player, bool terrain, double east, double north, bool target, double targetM) {
        using namespace ImGui;
        const auto size = GetIO().DisplaySize;
        const float em = GetFontSize();
        SetNextWindowSize({std::min(78*em,size.x*.94f),std::min(49*em,size.y*.88f)}, ImGuiCond_Appearing);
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
            const bool wide = avail.x > 52*em;
            const float col = std::min(avail.x*.54f, 29*em);
            const float width = wide ? avail.x - col - GetStyle().ItemSpacing.x : avail.x;
            const float height = std::max(9*em, wide ? avail.y : avail.y*.47f);
            if (BeginChild("plan", {width,height})) {
                if (!f.detached) {
                    const ImVec2 space = GetContentRegionAvail();
                    const auto g = f.guide(player);
                    const Point destination{player.x+g.east, player.z-g.north, 0};
                    const int hit = drawCanvas(canvas,p,player,f.selected,
                        {std::max(1.f,space.x),std::max(1.f,space.y-GetTextLineHeightWithSpacing()*1.5f)},
                        g.segment >= 0 ? &destination : nullptr,showTerrain ? &f.contours : nullptr,interval,heat);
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
                    sync(f);
                    Separator();
                    const char* headings[] = {"Points","Edit","Pad","Terrain","Road"};
                    const float rightEdge = GetCursorScreenPos().x + GetContentRegionAvail().x;
                    for (int i=0;i<5;++i) {
                        if (i && GetItemRectMax().x + GetStyle().ItemSpacing.x +
                            CalcTextSize(headings[i]).x + GetStyle().FramePadding.x*2 < rightEdge)
                            SameLine();
                        const bool active = i==page;
                        if (active) PushStyleColor(ImGuiCol_Button,IM_COL32(28,123,131,255));
                        if (Button(headings[i])) page=i;
                        if (active) PopStyleColor();
                    }
                    if (page==0) shots(f,player,terrain,east,north);
                    else if (page==1) editor(f,player,terrain,east,north);
                    else if (page==2) earthwork(f,player,terrain,target,targetM);
                    else if (page==3) elevations(f,player,terrain);
                    else roads(f,player,terrain);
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
