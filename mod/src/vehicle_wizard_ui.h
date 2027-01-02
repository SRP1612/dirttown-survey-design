#pragma once
#include "vehicle_sweep.h"
namespace vehicle_wizard {
// Measure each explicit instruction separately with the active face. ImGui's
// own wrap pass can split a word again even on a pre-wrapped line.
static void Instruction(const char* format, ...) IM_FMTARGS(1);
static void Instruction(const char* format, ...) {
    va_list args;
    va_start(args,format);
    const char *begin,*end;
    ImFormatStringToTempBufferV(&begin,&end,format,args);
    va_end(args);
    const string text(begin,end);
    const float width=ImGui::GetContentRegionAvail().x;
    string wrapped;
    for (size_t start=0;;) {
        const auto next=text.find('\n',start);
        if (start) wrapped+='\n';
        const auto line=text.substr(start,next-start);
        // Keep the spacing of short readouts and the compact sweep prompt.
        wrapped+=ImGui::CalcTextSize(line.c_str()).x<=width ? line : mapview::WrappedText(line.c_str(),width);
        if (next==string::npos) break;
        start=next+1;
    }
    ImGui::TextUnformatted(wrapped.c_str());
}
static void EdgePreview() {
    trial::Edge e{};
    if (!SeatEdge(e) || std::abs(e.width-ui.width)>.01f) {
        Instruction("Edge changed or unreadable. Recheck the tool.");
        return;
    }
    const auto line=vehicle_geometry::Points(e);
    const float right=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
    const float spacing=ImGui::GetStyle().ItemSpacing.x;
    ImGui::TextUnformatted("Edge height (m)");
    auto reading=[&](const char* format,double height) {
        // A label and its reading move to the next row together.
        char text[384];
        std::snprintf(text,sizeof text,format,height);
        if (ImGui::GetItemRectMax().x+spacing+ImGui::CalcTextSize(text).x<=right)
            ImGui::SameLine();
        ImGui::TextUnformatted(text);
    };
    reading("Tip %.3f",line.minus.y);
    reading("Centre %.3f",line.centre.y);
    reading("Tip %.3f",line.plus.y);
    const auto& m=ui.model;
    if (contour::Detect(g_machine)!=contour::Driver::Script) return;
    const int body=vehicle_presets::CuttingBody(m);
    if (body>=0 && !vehicle_geometry::Check(g_machine,body,e,vehicle_presets::NeedsLip(m))) {
        Instruction("Cannot confirm the tool midpoint. Level the tool and check again.");
        return;
    }
    if (!ui.leverOnly || ui.guidance || !vehicle_presets::BoomAxis(m,ui.width)) return;
    Instruction("Experimental boom test moves up and down. Park clear with the bucket in mid-air. Esc stops motion.");
    if (commands::Hit("calibration test boom", ImGui::Button("Test boom response"))) StartSweep(0,true);
    if (!ui.response.Valid()) return;
    auto show=[](const char* label,const vehicle_response::Leg& leg) {
        Instruction("%s    %.2f m/s    Delay %.0f ms    Coast %.0f mm",label,leg.speed,leg.delay*1000,leg.coast*1000);
    };
    show("Raise",ui.response.up);show("Lower",ui.response.down);
    if (!g_independent || !g_contourEnabled || !SelectedTrackingTarget().error.empty() || ui.source=="Draft") {
        Instruction("Finish any edits and select an S&D road or pad before starting.");
    } else {
        Instruction("Position both tips over the design near grade. This start controls only the boom. Manual input releases it.");
        if (!commands::Hit("calibration start boom", ImGui::Button("Start tested boom height control"))) return;
        if (!CurrentSetup()) {ui.notice="Check the vehicle and attachment again.";return;}
        ui.Close();ui.limiter=false;ui.height=true;
        ToggleFollow(false);
        ui.height=false;
    }
}
static bool ManualSweepAxis(const Model& m,const Axis& a) {
    return D6XEFamily(m) ? vehicle_presets::D6XESweepRole(m,a)==Role::None :
        vehicle_presets::ManualOnly(m,UniqueRole(m,a));
}
static string SweepBinding(string_view raw) {
    raw=Trim(raw);
    if (!raw.starts_with("[") || !raw.ends_with("]")) return inspector::Binding(raw);
    auto entries=Trim(raw.substr(1,raw.size()-2));
    string label;
    while (!entries.empty()) {
        const char quote=entries.front();
        if (quote!='"' && quote!='\'') return inspector::Binding(raw);
        auto end=entries.find(quote,1);
        while (end!=entries.npos && quote=='"' && entries[end-1]=='\\')
            end=entries.find(quote,end+1);
        if (end==entries.npos) return inspector::Binding(raw);
        if (!label.empty()) label+=", ";
        label+=inspector::Binding(entries.substr(0,end+1));
        entries=Trim(entries.substr(end+1));
        if (entries.empty()) break;
        if (!entries.starts_with(",")) return inspector::Binding(raw);
        entries=Trim(entries.substr(1));
    }
    return label.empty()?inspector::Binding({}):label;
}
static void SweepOptions() {
    const auto& m=ui.model;
    const auto d=contour::Detect(g_machine);
    unsigned count=0;
    for (const auto& a:m.axes) if (Offered(m,a,d)) ++count;
    if (!count) {
        Instruction("No automatic sweep for this tool. Use manual recording.");
        return;
    }
    if (!ui.configure) {
        if (commands::Hit("calibration automatic", ImGui::Button("Automatic calibration..."))) ui.configure=true;
        return;
    }
    Instruction("Park clear on a test site.\n"
                       "The tool can move as soon as you start.\n"
                       "Ground contact can lift or tip the vehicle.\n"
                       "The tool can dig or hit objects.\n"
                       "Travel stopped by soil is not saved as a limit.\n"
                       "The tool will not return to rest.\n"
                       "Esc or %s stops the sweep.",ui.binding);
    Instruction("Up to %u local F8 dumps. Defaults and saved overrides may differ from active bindings.",1+2*count);
    for (const auto& a:m.axes) {
        const auto key=LeverName(m,a);
        if (!Offered(m,a,d)) {ImGui::TextDisabled("%s   manual only",key.c_str());continue;}
        Instruction("%s   %s / %s",key.c_str(),a.first.c_str(),a.second.c_str());
        auto show=[](const Control& c,const char* source) {
            for (auto& [device,value]:c.bindings)
                Instruction("  %s %s   %s",source,device.c_str(),SweepBinding(value).c_str());
        };
        for (const auto& c:m.controls) if (c.name==key) show(c,"Default");
        if (ui.bindings.contains(key)) show(ui.bindings.at(key),"Override");
    }
    if (commands::Hit("calibration record extents", ImGui::Button("Move to all extents + record"))) StartSweep();
    ImGui::SameLine();
    if (commands::Hit("calibration back", ImGui::Button("Back"))) ui.configure=false;
    if (const auto target=SweepTarget(); target && ui.configure && !ui.sweep.Running()) {
        Instruction("After a full sweep, save the profile and start %s on %s immediately. This updates any saved ranges.",
            ui.automatic?grade_profile::Label(ui.mode):"bucket braking",g_design.f[SelectedTrackingTarget().feature].Code().c_str());
        if (commands::Hit("calibration sweep and track", ImGui::Button("Sweep, save and track"))) StartSweep(target);
    }
}
static void AxisHint(const Axis& a) {
    if (a.label=="Blade angle") Instruction("Angle swings one end forward.");
    else if (a.label=="Blade tilt") Instruction("Tilt raises one corner.");
    else Instruction("Move only this control.");
}
static void EditAxis() {
    auto& m=ui.model;
    Axis& a=m.axes[ui.index];
    ImGui::PushID(int(ui.index));
    Instruction("Axis %d of %d    %s",int(ui.index+1),int(m.axes.size()),a.label.c_str());
    ImGui::ProgressBar(float(ui.index+1)/float(m.axes.size()),ImVec2(-1,4*paper::S()),"");
    if (a.low && a.high) Instruction("Declared range    %.2f to %.2f %s",*a.low,*a.high,a.unit.c_str());
    if (ui.detected && a.low && a.high && *a.high>*a.low && !(a.seen&1))
        ImGui::TextDisabled("Estimated midpoint from files    %.3f %s",*a.low*.5+*a.high*.5,a.unit.c_str());
    if (m.fixedBlade && a.low && a.high) {
        Instruction("Park clear. Estimate rest from both limits, or record a known rest first.");
        if (commands::Hit("calibration record ends", ImGui::Button("Record both ends"))) {
            a.Clear();ui.source="Draft";ui.restAxis.clear();ui.restJoints.clear();
            Start(1,true);
        }
    } else Instruction("Park clear. Record rest before moving the tool.");
    AxisHint(a);
    if (commands::Hit("calibration record positions", ImGui::Button("Record three positions"))) Start(0,true);
    ImGui::Spacing();
    const char* labels[]={"Rest",a.first.c_str(),a.second.c_str()};
    for (int i=0;i<3;i++) {
        ImGui::PushID(i);
        const bool seen=a.seen&(1<<i);
        Instruction("%d. %s (%s)    %s",i+1,labels[i],a.unit.c_str(),!seen?"unset":(!i && a.estimated)?"estimated midpoint":a.manual&(1<<i)?"entered":"F8");
        ImGui::SetNextItemWidth(std::min(135*paper::S(),ImGui::GetContentRegionAvail().x*.42f));
        if (ImGui::InputDouble("##value",&a.value[i],0,0,"%.3f")) {
            a.Set(i,a.value[i],true);ui.source="Draft";
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(i>0 && !(a.seen&1) && !m.fixedBlade);
        if (commands::Target("calibration record row", ImGui::Button(seen?"Retake":"Record"))) Start(i);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (commands::Target("calibration zero row", ImGui::Button("Zero"))) {a.Set(i,0,true);ui.source="Draft";}
        ImGui::PopID();
    }
    if (m.fixedBlade && !a.estimated && (a.seen&6)==6 && commands::Hit("calibration midpoint", ImGui::Button("Use midpoint for rest"))) {
        if (a.EstimateRest()) {ui.source="Draft";ui.restAxis.clear();ui.notice.clear();}
        else ui.notice="Check both limits or record a known rest.";
    }
    if (a.Valid()) {
        auto [lo,hi]=std::minmax(a.value[1],a.value[2]);
        Instruction("Measured    %.2f to %.2f %s    %s",lo,hi,a.unit.c_str(),a.value[1]>a.value[2]?"Reversed":"Normal");
        if ((a.low && lo<*a.low-.25) || (a.high && hi>*a.high+.25))
            Instruction("Outside declared travel. Verify the control and endpoints.");
    } else if (a.TooLittleTravel()) Instruction("No clear movement. Retake both ends.");
    else if (a.seen==7) Instruction("Use two different ends with the rest position between them.");
    ImGui::PopID();
}
static void AxisNavigation() {
    auto& m=ui.model;
    ImGui::PushID(int(ui.index));
    const bool last=ui.index+1==m.axes.size();
    const bool valid=m.axes[ui.index].Valid();
    if (ui.index) {
        if (commands::Hit("calibration previous", ImGui::Button("Previous"))) {--ui.index;ui.notice.clear();}
        ImGui::SameLine();
    }
    if (commands::Hit("calibration next", ImGui::Button(valid?(last?"Review ranges":"Next axis"):"Skip axis"))) {
        if (ui.index+1<m.axes.size()) ++ui.index;else ui.review=true;
        ui.notice.clear();
    }
    if (!valid || !last) {
        ImGui::SameLine();
        if (commands::Hit("calibration review", ImGui::Button("Review"))) {ui.review=true;ui.notice.clear();}
    }
    ImGui::PopID();
}
static void Review() {
    auto& m=ui.model;
    int valid=0;
    Instruction("Only complete ranges are saved. Check direction before applying.");
    for (size_t i=0;i<m.axes.size();++i) {
        auto& a=m.axes[i];
        ImGui::PushID(int(i));
        if (commands::Target("calibration edit axis", ImGui::SmallButton("Edit"))) {ui.index=i;ui.review=false;ui.notice.clear();}
        ImGui::SameLine();
        if (a.Valid()) {
            ++valid;
            Instruction("%s   %s %.2f / %s %.2f %s%s",a.label.c_str(),a.first.c_str(),a.value[1],
                        a.second.c_str(),a.value[2],a.unit.c_str(),a.value[1]>a.value[2]?" (reversed)":"");
        } else {
            const char* reason=a.TooLittleTravel()?"Retake both ends - no clear movement":
                ManualSweepAxis(m,a)?"manual only":"skipped";
            Instruction("%s   %s",a.label.c_str(),reason);
        }
        if (a.Valid() && ManualSweepAxis(m,a)) ImGui::TextDisabled("manual only");
        if (a.estimated) ImGui::TextDisabled("Estimated rest    %.3f %s (midpoint)",a.value[0],a.unit.c_str());
        if (ui.results.contains(a.key)) ImGui::TextDisabled("Last sweep: %s",ui.results.at(a.key).c_str());
        ImGui::PopID();
    }
    ImGui::Separator();
    const bool option=ui.width && !ui.automatic && !ui.guidance && Limiter(m).mode==grade_profile::Mode::Limit;
    if (option) Instruction("Apply for this seat: bucket braking only. Dig manually.");
    ImGui::BeginDisabled(!valid);
    if (commands::Hit("calibration save", ImGui::Button("Save local profile"))) Save();
    if (ui.open && (ui.automatic || option) && !ui.guidance) {
        ImGui::SameLine();
        if (commands::Hit("calibration apply and track", ImGui::Button("Apply and start tracking"))) ApplyTracking(option);
    }
    ImGui::EndDisabled();
}
static void Frame(bool gui,bool escape) {
    // Report before Close, Enter or a seat reset can discard the notice.
    // Tracking needs the profile in any session. Measuring and sweeps stay solo.
    const bool solo=SoloSession(), available=gui && g_machine && contour::Supported() && SeatSession();
    if (ui.sweep.Running()) {
        const char* reason=nullptr;
        if (!available || !solo || g_machine!=ui.machine) reason="Calibration stopped. Seat or solo session unavailable.";
        else if (escape) reason="Calibration cancelled. Existing ranges unchanged.";
        else if (g_mapOpen || mpown::PanelOpen()) reason="Calibration stopped. Another panel opened.";
        else if (g_follow || contour::active.load()) reason="Calibration stopped. S&D tracking interrupted the sweep.";
        else if (contour::Holding(g_machine)) reason="Calibration stopped. Game Hold Grade is on.";
        if (reason) {
            AbortSweep(reason);
            Say("%s",reason);
            ui.Close(); // an unsaved draft never stays active behind a closed panel
            return;
        }
    }
    if (!available) {
        contour::StopProbe();
        if (ui.machine) ui={};
        return;
    }
    if (g_machine!=ui.machine || (!ui.sweep.Running() && ui.retryAt && GetTickCount64()>=ui.retryAt)) Enter();
    bool key=ShortcutPressed("calibrate vehicle") && !ImGuiWantsText();
    if (!solo) {
        if (key) Say("Calibrate vehicles in solo play. Saved profiles still work here.");
        if (ui.open) ui.Close();
        ui.promptUntil=0;
        if (ui.eligible && ui.model.pinned && (ui.model.revision!="stock" || ui.model.id=="excavator") &&
            GetTickCount64()>=ui.nextMountCheck) {
            CheckMount();
            ui.nextMountCheck=GetTickCount64()+500;
        }
        return;
    }
    if (escape || g_mapOpen || mpown::PanelOpen() || g_follow || contour::Holding(g_machine)) {
        if (key) Say("Close other panels and turn off both grade controls before calibration.");
        if (ui.open) ui.Close();
        return;
    }
    if (key) {
        if (!ui.eligible) {Say("%s",ui.notice.empty()?"No supported tool or measurable grading axes in this seat.":ui.notice.c_str());return;}
        if (ui.sweep.Running()) return AbortSweep("Stopped. Existing ranges unchanged.");
        if (ui.slot>=0) {ui.slot=-1;ui.notice="Recording paused.";return;}
        if (ui.open) {ui.Close();return;}
        RefreshBindings();
        ui.open=true;ui.review=vehicle_registration::Measured(ui.model);ui.promptUntil=0;
    }
    bool prompt=!inspector::panel.machine && !ui.open && ui.eligible && GetTickCount64()<ui.promptUntil;
    // Keep the current tool's draft in sync even with the panel closed.
    if (!ui.open && ui.eligible && ui.model.pinned &&
        (ui.model.revision!="stock" || ui.model.id=="excavator") &&
        GetTickCount64()>=ui.nextMountCheck) {
        CheckMount();
        ui.nextMountCheck=GetTickCount64()+500;
    }
    // A readable blade or a newly verified tool can become automatic during the hint.
    if (prompt && !NeedsPrompt()) {ui.promptUntil=0;prompt=false;}
    if (!prompt && !ui.open) return;
    if (ui.open) {
        const auto now=GetTickCount64();
        // SweepFrame verifies the mount every frame. CheckMount would
        // clear measurements and stop silently before it could report a swap.
        if (!ui.sweep.Running() && (key || now>=ui.nextMountCheck)) {
            if (CheckMount()) RefreshBlade();
            ui.nextMountCheck=now+250;
        }
        if (ui.sweep.Running()) SweepFrame(now); else Poll();
        if (!ui.open) return;
    }
    const bool compact=prompt || ui.slot>=0 || ui.sweep.Running();
    const auto& io=ImGui::GetIO();
    const float k=paper::S();
    ImGui::SetNextWindowPos(compact?ImVec2(io.DisplaySize.x-18*k,io.DisplaySize.y*.46f):ImVec2(io.DisplaySize.x*.5f,io.DisplaySize.y*.45f),
                            ImGuiCond_Always,compact?ImVec2(1,.5f):ImVec2(.5f,.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0,0),ImVec2(io.DisplaySize.x*.97f,io.DisplaySize.y*.87f));
    ImGui::SetNextWindowSize(ImVec2((compact?380:525)*k, compact?0:std::min(800*k,io.DisplaySize.y*.87f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(17*k,14*k));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,6*k);
    ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(33,38,36,248));
    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(251,245,218,255));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled,IM_COL32(180,170,140,255));
    ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(55,86,79,255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(72,111,99,255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,IM_COL32(42,66,59,255));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,IM_COL32(52,59,57,255));
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram,IM_COL32(246,196,91,255));
    auto flags=ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|
               ImGuiWindowFlags_NoResize;
    if (compact) flags|=ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("##sd_vehicle_calibration",nullptr,flags)) {
        auto& m=ui.model;
        ImGui::TextColored(ImVec4(1,.81f,.38f,1),"S&D   /   TOOL CALIBRATION");
        Instruction("%s    %s",m.id.c_str(),ui.source.c_str());
        if (!ui.notice.empty()) Instruction("%s",ui.notice.c_str());
        if (prompt) {
            Instruction("%s    %s",ui.binding,m.revision=="stock" || !ui.width?"Optional tool measurements":"Add vehicle to contour tracking");
        } else if (ui.sweep.phase==Sweep::Response) {
            const int sign=ui.sweep.test.Direction();
            Instruction("Testing boom    %s",sign>0?"Raising":sign<0?"Lowering":"Checking stop");
            Instruction("Esc or %s to stop.",ui.binding);
        } else if (ui.sweep.Running()) {
            const auto& b=ui.sweep;
            const auto& a=b.draft[b.axes[b.current]];
            if (!b.position) Instruction(m.fixedBlade?"Recording start. Both limits set the rest unless you recorded one.":"Recording rest for all axes.");
            else Instruction("%u / %u   %s   %s",unsigned(b.current+1),unsigned(b.axes.size()),
                a.label.c_str(),(b.position==1?a.first:a.second).c_str());
            const char* phase=b.phase==Sweep::Move?"Moving":b.phase==Sweep::Settle?"Settling":"Waiting for F8";
            const unsigned samples=ui.samples.count;
            Instruction(samples==1?"%s   /   %u sample":"%s   /   %u samples",phase,samples);
            Instruction("Esc or %s to stop.",ui.binding);
        } else if (ui.slot>=0) {
            if (ui.slot==3) Instruction("Press F8 to export a dump for joint readings.");
            else {
                const auto& a=m.axes[ui.index];
                if (ui.sequence && !(a.seen&1) && ui.slot>0)
                    Instruction("%s    %d / 2",a.label.c_str(),ui.slot);
                else Instruction("%s    %d / 3",a.label.c_str(),ui.slot+1);
                if (ui.slot==0) {
                    Instruction("Keep the tool still at rest.");
                    Instruction("Press F8 before moving it.");
                } else {
                    AxisHint(a);
                    Instruction("Full travel    %s",(ui.slot==1?a.first:a.second).c_str());
                    Instruction("Hold still, then press F8.");
                }
                Instruction("Wait for the next prompt.");
            }
            Instruction("%s to return to the panel.",ui.binding);
        } else {
            // Reserve the action row while long axis or sweep details scroll.
            const auto showAxisNavigation=[&] {
                return ui.open && !ui.configure && !ui.review && ui.slot<0 && !m.axes.empty() &&
                    !m.attachment.empty() && (!m.pinned || ui.tool);
            };
            const bool reserveNavigation=showAxisNavigation();
            const float rows=reserveNavigation?2.f:1.f;
            const float footerHeight=rows*ImGui::GetFrameHeightWithSpacing()+ImGui::GetStyle().ItemSpacing.y+
                ImGui::GetStyle().SeparatorSize;
            ImGui::BeginChild("##calibration_details",ImVec2(0,-footerHeight),false);
            ImGui::Separator();
            if (ui.detected) {
                ImGui::TextDisabled("From files    %zu joints    %zu controls",m.joints.size(),m.controls.size());
                if (const auto* tool=ui.CuttingTool(); tool && tool->Width()>0)
                    Instruction("Declared width    %.3f m",tool->Width());
            }
            Instruction("Standard tracking    %s",Support());
            if (WorkInProgress()) l10n::ShowLine(l10n::VehicleWip,{},true);
            if (ui.sharedInput) {
                const auto& clash=*ui.sharedInput;
                l10n::ShowLine(l10n::GradeBindingConflict,{clash.input,clash.drive,clash.release},true);
            }
            if (ui.keyClash) l10n::ShowLine(l10n::KeyClash,{ui.keyClash->shortcut,ui.keyClash->control},true);
            if (ServoCarrier() && !ui.bridge) l10n::ShowLine(l10n::ServoBucketGuide,{},true);
            if (ui.estimatedTeeth) l10n::ShowLine(ui.guidance ? l10n::EstimatedBucketGuide : l10n::EstimatedBucketLimit,{},true);
            else if (ui.width && !ui.automatic && !ui.guidance && !ui.limiter && !ui.bridge)
                Instruction("Standard grade control unavailable (%s).",ui.reason.c_str());
            if (m.fixedBucket) Instruction("Fixed bucket    No attachment check needed.");
            if (m.pinned) {
                Instruction("Attachment    %s",m.attachment.empty()?"Unconfirmed":m.attachment.c_str());
                if (commands::Hit("calibration check mount", ImGui::Button("Check mount"))) CheckMount();
            }
            const bool verified=!m.attachment.empty() && (!m.pinned || ui.tool);
            if (verified && m.revision!="stock" && ui.width && !ui.configure) {
                Instruction("Edge %.2f m    Revision %s",ui.width,m.revision.c_str());
                const auto keyName=CurrentKey("follow curves");
                if (!keyName.empty()) Instruction("Select an S&D road or pad and press %s with this panel closed.",keyName.c_str());
                if (!ui.estimatedTeeth && ui.source.empty() && vehicle_registration::Matches(m,ui.width)) {
                    Instruction("Save this setup locally without moving the tool. Tracking stays off.");
                    if (commands::Hit("calibration add vehicle", ImGui::Button("Add vehicle"))) Save();
                }
            }
            if (ui.open && verified && ui.width && !ui.configure) EdgePreview();
            if (ui.open && verified && m.axes.empty()) {
                if (commands::Hit("calibration read joints", ImGui::Button("Read joint list from F8 dump"))) Start(3);
            }
            if (ui.open && verified && !m.axes.empty() && !ui.sweep.Running()) {
                SweepOptions();
                if (!ui.configure) {
                    Instruction("F8 exports a game dump. You can also enter values manually.");
                    if (ui.review) Review();else EditAxis();
                }
            }
            ImGui::EndChild();
            ImGui::Separator();
            if (reserveNavigation && showAxisNavigation()) AxisNavigation();
            if (commands::Hit("calibration guidance", ImGui::Button(ui.guidance?"Restore standard controls":"Guidance only this seat"))) {
                ui.guidance=!ui.guidance; ui.Close();
                Say(ui.guidance?"S&D guidance only until you leave this seat.":"Standard tracking options restored.");
            }
            ImGui::SameLine();
            if (commands::Hit("calibration close", ImGui::Button("Close"))) ui.Close();
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(8);
    ImGui::PopStyleVar(2);
}
} // namespace vehicle_wizard
