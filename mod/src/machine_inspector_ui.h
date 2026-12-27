// Included after the survey host's seat, calibration and input helpers.
#pragma once
namespace inspector {
static void ColumnHeaders() {
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    for (int col = 0; col < ImGui::TableGetColumnCount(); ++col) {
        ImGui::TableSetColumnIndex(col);
        const char* name = ImGui::TableGetColumnName(col);
        auto caption = !strcmp(name, "Pad") ? l10n::Resolve(l10n::InspectorGamepad, ImGui::GetFont())
                                            : l10n::Caption(name, ImGui::GetFont());
        ImGui::PushFont(caption.font, 0);
        ImGui::TableHeader(caption.text);
        ImGui::PopFont();
    }
}
static bool Mount(uintptr_t site,uintptr_t& tool,string& name) {
    if (!grade_vehicle::MountLayout() || !grade_vehicle::Mounted(site,g_machine,tool)) return false;
    char id[224]{};
    if (tool && (!ml->MachineName || !ml->MachineName(tool,id,sizeof id) || !SimpleName(id))) return false;
    name=tool?Id(id):"none";
    return true;
}
static void Poll(const Model& model) {
    auto& p=panel;
    const auto now=GetTickCount64();
    if (now<p.poll) return;
    p.poll=now+500;
    auto file=vehicle_wizard::Latest();
    if (file.empty() || file==p.lastZip) return;
    p.lastZip=file;
    const auto path=fs::path(W(vehicle_wizard::ui.account))/L"dumps"/W(file);
    if (p.data.count>=Observations::MaxSamples) {
        p.notice="Sample limit reached. Export and reset to continue.";
        return;
    }
    const auto state=StateFile(path);
    Pose pose;
    if (!ParseSeat(state,vehicle_wizard::ui.name,pose) ||
        !p.data.Accept(model,p.seat,p.attachment,std::move(pose),state)) {
        p.notice="F8 skipped. Check the seat and attachment, then try again.";
        return;
    }
    p.notice="F8 recorded. Observed travel may be less than full travel.";
}
static void Readings(const Reading* r) {
    ImGui::TableNextColumn();
    if (r && r->sample==panel.data.count) ImGui::Text("%.3f",r->last);
    else ImGui::TextDisabled("--");
    ImGui::TableNextColumn();
    if (r) ImGui::Text("%.3f .. %.3f",r->low,r->high);
    else ImGui::TextDisabled("--");
}
static void BindingCells(const Control& c,bool saved) {
    for (auto key:{"key","pad","stick"}) {
        ImGui::TableNextColumn();
        auto v=c.bindings.find(key);
        if (v!=c.bindings.end()) ImGui::TextWrapped("%s",Binding(v->second).c_str());
        else ImGui::TextDisabled("--");
        if (saved) {
            auto alt=c.bindings.find(string(key)+"_alt");
            if (alt!=c.bindings.end()) ImGui::TextWrapped("Alt %s",alt->second.c_str());
        }
    }
}
static void ControlsTable(const Model& m) {
    ImGui::TextWrapped("%s", l10n::Display("File defaults and saved overrides. Dashes mean unknown. Check active bindings in Dirt Town.").get());
    if (m.controls.empty() && panel.overrides.empty()) {
        ImGui::TextDisabled("%s", l10n::Display("No matching control declarations or overrides.").get());
        return;
    }
    if (!ImGui::BeginTable("controls",4,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerV)) return;
    for (auto h:{"Control","Keyboard","Pad","Stick"}) ImGui::TableSetupColumn(h);
    ColumnHeaders();
    for (const auto& c:m.controls) {
        ImGui::TableNextColumn(); ImGui::TextWrapped("%s",c.name.c_str());
        ImGui::TextDisabled("%s",c.kind.c_str());
        BindingCells(c,false);
    }
    for (const auto& [key,c]:panel.overrides) {
        ImGui::TableNextColumn(); ImGui::TextWrapped("%s",key.c_str());
        ImGui::TextColored(ImVec4(1,.81f,.38f,1),"%s",l10n::Display("Override").get());
        BindingCells(c,true);
    }
    ImGui::EndTable();
}
static void AxisTable(const Model& model) {
    const auto axes=Axes(model,panel.data);
    ImGui::TextWrapped("%s", l10n::Display("F8 samples show observed positions. They do not establish mechanical limits.").get());
    if (axes.empty()) { ImGui::TextDisabled("%s", l10n::Display("No joint readings yet.").get()); return; }
    if (!ImGui::BeginTable("axes",4,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerV)) return;
    for (auto h:{"Joint / control","Declared","Last F8","Observed"}) ImGui::TableSetupColumn(h);
    ColumnHeaders();
    for (const auto& [key,a]:axes) {
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s (%s)",key.c_str(),a.unit.c_str());
        auto it=model.leverForJoint.find(key);
        if (it!=model.leverForJoint.end()) ImGui::TextDisabled("%s",it->second.c_str());
        else if (!a.label.empty() && a.label!=key) ImGui::TextDisabled("%s",a.label.c_str());
        ImGui::TableNextColumn();
        if (a.low && a.high) ImGui::Text("%.2f .. %.2f",*a.low,*a.high);
        else ImGui::TextDisabled("--");
        auto r=panel.data.joints.find(key);
        Readings(r==panel.data.joints.end()?nullptr:&r->second);
    }
    ImGui::EndTable();
}
static void InputTable() {
    ImGui::TextWrapped("%s", l10n::Display("Raw scalar input channels can include unused controls. Move one control and press F8 to compare.").get());
    if (panel.data.inputs.empty() || !ImGui::BeginTable("input",3,ImGuiTableFlags_RowBg)) return;
    for (auto h:{"Input","Last F8","Observed"}) ImGui::TableSetupColumn(h);
    ColumnHeaders();
    for (const auto& [key,r]:panel.data.inputs) {
        ImGui::TableNextColumn(); ImGui::TextUnformatted(key.c_str());
        Readings(&r);
    }
    ImGui::EndTable();
}
static void Save(const Model& model) {
    auto& p=panel;
    Object record=Report(model,p.attachment,p.overrides,p.data);
    if (vehicle_wizard::MountMatches()) vehicle_wizard::AddDetected(record);
    Object live;
    CaptureEdge(live);
    record.Add("vehicle_name",vehicle_wizard::ui.name).Add("live_at_export",live);
    const string root=OutputRoot();
    if (root.empty()) {p.notice="No output folder.";return;}
    const string dir=root+"\\machine_inspections";
    MakeDir(root); MakeDir(dir);
    const auto name=Digest(model.Key()+"|"+p.attachment)+"-"+std::to_string(evidence::detail::Now())+".json";
    p.notice=mpown::WriteText(dir+"\\"+name,record.Json()) ?
        "Saved machine_inspections\\"+name : "Could not save inspection.";
}
// Keep the action row in the same place before and after the first sample.
static void SampleReadout() {
    const auto& data=panel.data;
    if (data.speed && data.yaw) l10n::ShowLine(l10n::UiReadoutSpeed, {mapview::PreviewNumber(*data.speed, "%.2f"), mapview::PreviewNumber(*data.yaw, "%.1f")});
    else ImGui::Dummy(ImVec2(0,ImGui::GetTextLineHeight()));
}
static void Draw(const Model& model) {
    auto& p=panel;
    const bool compact=p.compact;
    const auto& io=ImGui::GetIO();
    const float k=paper::S();
    ImGui::SetNextWindowPos(compact?ImVec2(io.DisplaySize.x-14*k,io.DisplaySize.y*.43f):
        ImVec2(io.DisplaySize.x*.5f,io.DisplaySize.y*.47f),ImGuiCond_Always,compact?ImVec2(1,.5f):ImVec2(.5f,.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(io.DisplaySize.x*.96f,(compact?355:715)*k),
        compact?0:std::min(515*k,io.DisplaySize.y*.86f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16*k,14*k));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(30,38,37,248));
    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(251,245,218,255));
    ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(50,87,78,255));
    auto flags=ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize;
    if (compact) flags|=ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_AlwaysAutoResize;
    bool close=false;
    if (ImGui::Begin("##sd_machine_inspector",nullptr,flags)) {
        ImGui::TextColored(ImVec4(1,.81f,.38f,1),"%s",l10n::Display("S&D  /  MACHINE INSPECTOR").get());
        l10n::ShowLine(l10n::UiReadoutSamples, {model.id.c_str(), p.attachment.c_str(), std::to_string(p.data.count)}, true);
        trial::Edge edge{};
        if (contour::Detect(g_machine)!=contour::Driver::None && trial::Pose(g_machine,&edge)) {
            l10n::ShowLine(l10n::UiReadoutEdge, {mapview::PreviewNumber(edge.width, "%.2f"), mapview::PreviewNumber(edge.y, "%.3f"), mapview::PreviewNumber(edge.width*edge.dy, "%+.3f")}, true);
            if (!compact) l10n::ShowLine(l10n::UiReadoutCentre, {mapview::PreviewNumber(edge.x, "%.3f"), mapview::PreviewNumber(edge.y, "%.3f"), mapview::PreviewNumber(edge.z, "%.3f")}, true);
        } else ImGui::TextDisabled("%s", l10n::Display("No live cutting edge").get());
        if (compact) l10n::ShowLine(l10n::UiReadoutReview, {p.binding.c_str()}, true);
        else {
            SampleReadout();
            if (commands::Hit("inspector observe", ImGui::Button(l10n::Display("Observe", true).get()))) p.compact=true;
            ImGui::SameLine();
            if (commands::Hit("inspector reset", ImGui::Button(l10n::Display("Reset samples", true).get()))) {p.data={};p.lastZip=vehicle_wizard::Latest(true);p.notice.clear();}
            ImGui::SameLine();
            if (commands::Hit("inspector export", ImGui::Button(l10n::Display("Export JSON", true).get()))) Save(model);
            ImGui::SameLine();
            close=commands::Hit("inspector close", ImGui::Button(l10n::Display("Close", true).get()));
        }
        ImGui::TextWrapped("%s", l10n::Display(p.notice.empty() ? "F8 creates a game dump and adds one sample." : p.notice.c_str()).get());
        if (!compact && ImGui::BeginTabBar("inspection")) {
            auto tab = [&](const char* label, const char* command, const char* child, auto&& draw) {
                if (!ImGui::BeginTabItem(l10n::Display(label, true).get(), nullptr,
                        commands::Available() && commands::Take(command) ? ImGuiTabItemFlags_SetSelected : 0)) return;
                if (ImGui::BeginChild(child, ImVec2(0, 0), ImGuiChildFlags_None)) draw();
                ImGui::EndChild();
                ImGui::EndTabItem();
            };
            tab("Joints", "inspector joints", "##inspector_joints", [&] { AxisTable(model); });
            tab("Controls", "inspector controls", "##inspector_controls", [&] { ControlsTable(model); });
            tab("Inputs", "inspector inputs", "##inspector_inputs", [&] { InputTable(); });
            ImGui::EndTabBar();
        }
    }
    ImGui::End(); ImGui::PopStyleColor(3); ImGui::PopStyleVar();
    if (close) panel={};
}
static void Frame(uintptr_t site,bool gui,bool escape) {
    const bool key=ShortcutPressed("machine inspector");
    auto& p=panel;
    if (!key && !p.machine) return;
    auto& wizard=vehicle_wizard::ui;
    if (!gui || escape || g_mapOpen || g_machinePicker || wizard.open || g_typing ||
        ImGuiWantsText() || mpown::PanelOpen() || !RadialWindow()) {p={};return;}
    if (!g_machine || !SoloSession() || !contour::Supported() || wizard.machine!=g_machine ||
        wizard.account.empty() || wizard.model.id.empty() || wizard.model.revision.empty()) {
        p={};
        if (key) Say("Machine Inspector needs a solo seat, game log and vehicle identity.");
        return;
    }
    if (p.machine && p.machine!=g_machine) {p={};return;}
    if (key && p.machine && !p.compact) {p={};return;}
    // Recheck the mount before each poll or review, without walking the
    // site's entire attachment list on every frame of compact observation.
    if (p.machine && p.compact && !key && GetTickCount64()<p.poll) {
        Draw(wizard.model); return;
    }
    int seat=-1;
    uintptr_t tool=0;
    string attachment;
    if (!dtg::Rd(site+dtg::g_b->seat,&seat) || dtg::MachineAt(site,seat)!=g_machine ||
        !Mount(site,tool,attachment)) {
        p={}; Say("Machine Inspector could not verify the seat or attachment."); return;
    }
    const auto& model=wizard.model;
    if (!p.machine) {
        p.machine=g_machine; p.seat=seat; p.tool=tool; p.attachment=attachment;
        p.binding=KeyOr("machine inspector","inspector button");
        p.lastZip=vehicle_wizard::Latest(true);
        p.overrides=Overrides(vehicle_wizard::Read(wizard.account+"/player/bindings.toml"),model.id,model.revision!="stock");
        wizard.promptUntil=0;
    } else if (seat!=p.seat || tool!=p.tool || attachment!=p.attachment) {
        p={}; Say("Attachment or seat changed. Reopen Machine Inspector."); return;
    } else if (key) p.compact=false;
    Poll(model);
    Draw(model);
}
} // namespace inspector
