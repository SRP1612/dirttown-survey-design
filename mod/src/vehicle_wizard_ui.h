#pragma once
namespace vehicle_wizard {
static void AxisHint(const Axis& a) {
    if (a.label=="Blade angle") ImGui::TextWrapped("Angle swings one end forward.");
    else if (a.label=="Blade tilt") ImGui::TextWrapped("Tilt raises one corner.");
    else ImGui::TextWrapped("Move only this control.");
}
static void EditAxis() {
    auto& m=ui.model;
    Axis& a=m.axes[ui.index];
    ImGui::PushID(int(ui.index));
    ImGui::TextWrapped("Axis %d of %d    %s",int(ui.index+1),int(m.axes.size()),a.label.c_str());
    ImGui::ProgressBar(float(ui.index+1)/float(m.axes.size()),ImVec2(-1,4*paper::S()),"");
    if (a.low && a.high) ImGui::TextWrapped("Declared range    %.2f to %.2f %s",*a.low,*a.high,a.unit.c_str());
    ImGui::TextWrapped("Park clear. Record rest before moving the tool.");
    AxisHint(a);
    if (ImGui::Button("Record three positions")) Start(0,true);
    ImGui::Spacing();
    const char* labels[]={"Rest",a.first.c_str(),a.second.c_str()};
    for (int i=0;i<3;i++) {
        ImGui::PushID(i);
        const bool seen=a.seen&(1<<i);
        ImGui::TextWrapped("%d. %s (%s)    %s",i+1,labels[i],a.unit.c_str(),!seen?"unset":a.manual&(1<<i)?"entered":"F8");
        ImGui::SetNextItemWidth(std::min(135*paper::S(),ImGui::GetContentRegionAvail().x*.42f));
        if (ImGui::InputDouble("##value",&a.value[i],0,0,"%.3f")) {
            a.Set(i,a.value[i],true);ui.source="Draft";
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(i>0 && !(a.seen&1));
        if (ImGui::Button(seen?"Retake":"Record")) Start(i);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Zero")) {a.Set(i,0,true);ui.source="Draft";}
        ImGui::PopID();
    }
    if (a.Valid()) {
        auto [lo,hi]=std::minmax(a.value[1],a.value[2]);
        ImGui::TextWrapped("Measured    %.2f to %.2f %s    %s",lo,hi,a.unit.c_str(),a.value[1]>a.value[2]?"Reversed":"Normal");
        if ((a.low && lo<*a.low-.25) || (a.high && hi>*a.high+.25))
            ImGui::TextWrapped("Outside declared travel. Verify the control and endpoints.");
    } else if (a.TooLittleTravel()) ImGui::TextWrapped("No clear movement. Retake both ends.");
    else if (a.seen==7) ImGui::TextWrapped("Use two different ends with the rest position between them.");
    ImGui::Separator();
    const bool last=ui.index+1==m.axes.size();
    const bool valid=a.Valid();
    if (ui.index) {
        if (ImGui::Button("Previous")) {--ui.index;ui.notice.clear();}
        ImGui::SameLine();
    }
    if (ImGui::Button(valid?(last?"Review ranges":"Next axis"):"Skip axis")) {
        if (ui.index+1<m.axes.size()) ++ui.index;else ui.review=true;
        ui.notice.clear();
    }
    if (!valid || !last) {
        ImGui::SameLine();
        if (ImGui::Button("Review")) {ui.review=true;ui.notice.clear();}
    }
    ImGui::PopID();
}
static void Review() {
    auto& m=ui.model;
    int valid=0;
    ImGui::TextWrapped("Only complete ranges are saved. Tracking stays unchanged.");
    for (size_t i=0;i<m.axes.size();++i) {
        auto& a=m.axes[i];
        ImGui::PushID(int(i));
        if (ImGui::SmallButton("Edit")) {ui.index=i;ui.review=false;ui.notice.clear();}
        ImGui::SameLine();
        if (a.Valid()) {
            ++valid;
            ImGui::TextWrapped("%s   %.2f to %.2f %s",a.label.c_str(),std::min(a.value[1],a.value[2]),
                        std::max(a.value[1],a.value[2]),a.unit.c_str());
        } else ImGui::TextWrapped("%s   %s",a.label.c_str(),a.TooLittleTravel()?"Retake both ends - no clear movement":"skipped");
        ImGui::PopID();
    }
    ImGui::Separator();
    ImGui::BeginDisabled(!valid);
    if (ImGui::Button("Save local profile")) Save();
    ImGui::EndDisabled();
}
static void Frame(bool gui,bool escape) {
    if (!gui || !g_machine || !contour::Supported() || !SoloSession()) {
        if (ui.machine) ui={};
        return;
    }
    if (g_machine!=ui.machine || (ui.retryAt && GetTickCount64()>=ui.retryAt)) Enter();
    bool key=ShortcutPressed("calibrate vehicle") && !ImGuiWantsText();
    if (escape || g_mapOpen || mpown::PanelOpen() || g_follow || contour::Holding(g_machine)) {
        if (key) Say("Close other panels and turn off both grade controls before calibration.");
        if (ui.open) ui.Close();
        return;
    }
    if (key) {
        if (!ui.eligible) {Say("%s",ui.notice.empty()?"No supported tool or measurable grading axes in this seat.":ui.notice.c_str());return;}
        if (ui.slot>=0) {ui.slot=-1;ui.notice="Recording paused.";return;}
        if (ui.open) {ui.Close();return;}
        ui.open=true;ui.review=!ui.source.empty() && ui.source!="Draft";ui.promptUntil=0;
    }
    bool prompt=!inspector::panel.machine && !ui.open && ui.eligible && GetTickCount64()<ui.promptUntil;
    if (!prompt && !ui.open) return;
    if (ui.open) {
        const auto now=GetTickCount64();
        if (key || now>=ui.nextMountCheck) {
            CheckMount();
            ui.nextMountCheck=now+250;
        }
        Poll();
    }
    const bool compact=prompt || ui.slot>=0;
    const auto& io=ImGui::GetIO();
    const float k=paper::S();
    ImGui::SetNextWindowPos(compact?ImVec2(io.DisplaySize.x-18*k,io.DisplaySize.y*.46f):ImVec2(io.DisplaySize.x*.5f,io.DisplaySize.y*.45f),
                            ImGuiCond_Always,compact?ImVec2(1,.5f):ImVec2(.5f,.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0,0),ImVec2(io.DisplaySize.x*.97f,io.DisplaySize.y*.87f));
    ImGui::SetNextWindowSize(ImVec2((compact?380:525)*k,0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(17*k,14*k));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,6*k);
    ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(33,38,36,248));
    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(251,245,218,255));
    ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(55,86,79,255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(72,111,99,255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,IM_COL32(42,66,59,255));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,IM_COL32(52,59,57,255));
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram,IM_COL32(246,196,91,255));
    auto flags=ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|
               ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoResize;
    if (compact) flags|=ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("##sd_vehicle_calibration",nullptr,flags)) {
        auto& m=ui.model;
        ImGui::TextColored(ImVec4(1,.81f,.38f,1),"S&D   /   TOOL CALIBRATION");
        ImGui::TextWrapped("%s    %s",m.id.c_str(),ui.source.c_str());
        if (prompt) {
            ImGui::TextWrapped("Optional tool measurements    %s",ui.binding);
        } else if (ui.slot>=0) {
            if (ui.slot==3) ImGui::TextWrapped("Press F8 to export a dump for joint readings.");
            else {
                const auto& a=m.axes[ui.index];
                ImGui::TextWrapped("%s    %d / 3",a.label.c_str(),ui.slot+1);
                if (ui.slot==0) {
                    ImGui::TextWrapped("Keep the tool still at rest.");
                    ImGui::TextWrapped("Press F8 before moving it.");
                } else {
                    AxisHint(a);
                    ImGui::TextWrapped("Full travel    %s",(ui.slot==1?a.first:a.second).c_str());
                    ImGui::TextWrapped("Hold still, then press F8.");
                }
                ImGui::TextWrapped("Wait for the next prompt.");
            }
            ImGui::TextWrapped("%s to return to the panel.",ui.binding);
        } else {
            ImGui::Separator();
            ImGui::TextWrapped("Tracking    %s",ui.guidance?"Guidance only":ui.capability.c_str());
            if (ui.automatic && !ui.guidance)
                ImGui::TextWrapped("Tracking supported. Calibration is optional.");
            else ImGui::TextWrapped("Recording travel cannot enable automatic tracking.");
            if (m.fixedBucket) ImGui::TextWrapped("Fixed bucket    No attachment check needed.");
            if (m.pinned) {
                ImGui::TextWrapped("Attachment    %s",m.attachment.empty()?"Unconfirmed":m.attachment.c_str());
                if (ImGui::Button("Check mount")) CheckMount();
            }
            const bool verified=!m.attachment.empty() && (!m.pinned || ui.tool);
            if (verified && m.axes.empty() && !m.fixedBucket && !ui.automatic) {
                if (ImGui::Button("Read joint list from F8 dump")) Start(3);
            }
            if (verified && !m.axes.empty()) {
                ImGui::TextWrapped("F8 exports a game dump for measurements.\nYou can also enter values manually.");
                if (ui.review) Review();else EditAxis();
            }
            ImGui::Separator();
            if (ImGui::Button(ui.guidance?"Restore standard controls":"Guidance only this seat")) {
                ui.guidance=!ui.guidance; ui.Close();
                Say(ui.guidance?"S&D guidance only until you leave this seat.":"Standard tracking options restored.");
            }
            ImGui::SameLine();
            if (ImGui::Button("Close")) ui.Close();
        }
        if (!ui.notice.empty()) ImGui::TextWrapped("%s",ui.notice.c_str());
    }
    ImGui::End();
    ImGui::PopStyleColor(7);
    ImGui::PopStyleVar(2);
}
} // namespace vehicle_wizard
