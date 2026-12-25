#pragma once
#include "vehicle_sweep.h"
namespace vehicle_wizard {
static void EdgePreview() {
    trial::Edge e{};
    if (!trial::Pose(g_machine,&e) || std::abs(e.width-ui.width)>.01f) {
        ImGui::TextWrapped("Edge changed or unreadable. Recheck the tool.");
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
    if (body>=0 && !vehicle_geometry::Check(g_machine,body,e)) {
        ImGui::TextWrapped("Cannot confirm the tool midpoint. Level the tool and check again.");
        return;
    }
    if (!ui.leverOnly || ui.guidance || !vehicle_presets::BoomAxis(m,ui.width)) return;
    ImGui::TextWrapped("Experimental boom test moves up and down. Park clear with the bucket in mid-air. Esc stops motion.");
    if (ImGui::Button("Test boom response")) StartSweep(0,true);
    if (!ui.response.Valid()) return;
    auto show=[](const char* label,const vehicle_response::Leg& leg) {
        ImGui::TextWrapped("%s    %.2f m/s    Delay %.0f ms    Coast %.0f mm",label,leg.speed,leg.delay*1000,leg.coast*1000);
    };
    show("Raise",ui.response.up);show("Lower",ui.response.down);
    if (!g_independent || !g_curves || !g_contourEnabled || !ProjectRoad() || ui.source=="Draft") {
        ImGui::TextWrapped("Finish any edits and select an S&D road before starting.");
    } else {
        ImGui::TextWrapped("Position both tips over the road near grade. This start controls only the boom. Manual input releases it.");
        if (!ImGui::Button("Start tested boom height control")) return;
        if (!CurrentSetup()) {ui.notice="Check the vehicle and attachment again.";return;}
        ui.Close();ui.limiter=false;ui.height=true;
        ToggleFollow();
        ui.height=false;
    }
}
static void BladeOptions() {
    if (ui.blade.phase==blade_check::Test::Done)
        ImGui::TextWrapped("Last check    Down %.3f m    Up %.3f m    Slope %.1f / %.1f deg",
            ui.blade.lowered,ui.blade.raised,ui.blade.firstLean,ui.blade.secondLean);
    if (!ui.configure) {
        if (ImGui::Button("Check blade response...")) ui.configure=true;
        return;
    }
    ImGui::TextWrapped("Experimental. Park on flat, clear ground with the brake set, the ripper up and float off.\n"
                       "The blade can move as soon as you start.\n"
                       "It rises to its stop, drops 10 cm, tilts 3 degrees each way, then levels and rises.\n"
                       "It does not measure full travel. Nothing is saved.\n"
                       "Esc or %s stops the check.",ui.binding);
    trial::Edge e{};
    const double clear=trial::Pose(g_machine,&e)?BladeClearance(e):NAN;
    const bool ready=clear>=blade_check::startClear;
    if (std::isfinite(clear)) ImGui::TextWrapped("Lowest point    %.2f m above ground",clear);
    if (!ready) ImGui::TextWrapped("Raise the blade at least %.2f m clear first.",blade_check::startClear);
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button("Start blade check")) StartBladeCheck();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Back")) ui.configure=false;
}
static void SweepOptions() {
    const auto& m=ui.model;
    const auto d=contour::Detect(g_machine);
    unsigned count=0;
    for (const auto& a:m.axes) if (Offered(m,a,d)) ++count;
    if (!count && BladeAxes().lift) return BladeOptions();
    if (!count) {
        ImGui::TextWrapped("No automatic sweep for this tool. Use manual recording.");
        return;
    }
    if (!ui.configure) {
        if (ImGui::Button("Automatic calibration...")) ui.configure=true;
        return;
    }
    ImGui::TextWrapped("Park clear on a test site.\n"
                       "The tool can move as soon as you start.\n"
                       "Ground contact can lift or tip the vehicle.\n"
                       "The tool can dig or hit objects.\n"
                       "The tool will not return to rest.\n"
                       "Esc or %s stops the sweep.",ui.binding);
    ImGui::TextWrapped("Up to %u local F8 dumps. Defaults and saved overrides may differ from active bindings.",1+2*count);
    for (const auto& a:m.axes) {
        const auto key=LeverName(m,a);
        if (!Offered(m,a,d)) {ImGui::TextDisabled("%s   manual only",key.c_str());continue;}
        ImGui::TextWrapped("%s   %s / %s",key.c_str(),a.first.c_str(),a.second.c_str());
        auto show=[](const Control& c,const char* source) {
            for (auto& [device,value]:c.bindings)
                ImGui::TextWrapped("  %s %s   %s",source,device.c_str(),inspector::Binding(value).c_str());
        };
        for (const auto& c:m.controls) if (c.name==key) show(c,"Default");
        if (ui.bindings.contains(key)) show(ui.bindings.at(key),"Override");
    }
    if (ImGui::Button("Move to all extents + record")) StartSweep();
    ImGui::SameLine();
    if (ImGui::Button("Back")) ui.configure=false;
    if (const auto target=SweepTarget(); target && ui.configure && !ui.sweep.Running()) {
        ImGui::TextWrapped("After a full sweep, save the profile and start %s on %s immediately. This updates any saved ranges.",
            ui.automatic?grade_profile::Label(ui.mode):"bucket braking",g_design.f[ProjectRoad()->feature].Code().c_str());
        if (ImGui::Button("Sweep, save and track")) StartSweep(target);
    }
}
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
    if (ui.detected && a.low && a.high && *a.high>*a.low && !(a.seen&1))
        ImGui::TextDisabled("Estimated midpoint from files    %.3f %s",*a.low*.5+*a.high*.5,a.unit.c_str());
    if (m.fixedBlade && a.low && a.high) {
        ImGui::TextWrapped("Park clear. Estimate rest from both limits, or record a known rest first.");
        if (ImGui::Button("Record both ends")) {
            a.Clear();ui.source="Draft";ui.restAxis.clear();ui.restJoints.clear();
            Start(1,true);
        }
    } else ImGui::TextWrapped("Park clear. Record rest before moving the tool.");
    AxisHint(a);
    if (ImGui::Button("Record three positions")) Start(0,true);
    ImGui::Spacing();
    const char* labels[]={"Rest",a.first.c_str(),a.second.c_str()};
    for (int i=0;i<3;i++) {
        ImGui::PushID(i);
        const bool seen=a.seen&(1<<i);
        ImGui::TextWrapped("%d. %s (%s)    %s",i+1,labels[i],a.unit.c_str(),!seen?"unset":(!i && a.estimated)?"estimated midpoint":a.manual&(1<<i)?"entered":"F8");
        ImGui::SetNextItemWidth(std::min(135*paper::S(),ImGui::GetContentRegionAvail().x*.42f));
        if (ImGui::InputDouble("##value",&a.value[i],0,0,"%.3f")) {
            a.Set(i,a.value[i],true);ui.source="Draft";
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(i>0 && !(a.seen&1) && !m.fixedBlade);
        if (ImGui::Button(seen?"Retake":"Record")) Start(i);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Zero")) {a.Set(i,0,true);ui.source="Draft";}
        ImGui::PopID();
    }
    if (m.fixedBlade && !a.estimated && (a.seen&6)==6 && ImGui::Button("Use midpoint for rest")) {
        if (a.EstimateRest()) {ui.source="Draft";ui.restAxis.clear();ui.notice.clear();}
        else ui.notice="Check both limits or record a known rest.";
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
    ImGui::TextWrapped("Only complete ranges are saved. Check direction before applying.");
    for (size_t i=0;i<m.axes.size();++i) {
        auto& a=m.axes[i];
        ImGui::PushID(int(i));
        if (ImGui::SmallButton("Edit")) {ui.index=i;ui.review=false;ui.notice.clear();}
        ImGui::SameLine();
        if (a.Valid()) {
            ++valid;
            ImGui::TextWrapped("%s   %s %.2f / %s %.2f %s%s",a.label.c_str(),a.first.c_str(),a.value[1],
                        a.second.c_str(),a.value[2],a.unit.c_str(),a.value[1]>a.value[2]?" (reversed)":"");
        } else {
            const char* reason=a.TooLittleTravel()?"Retake both ends - no clear movement":
                vehicle_presets::ManualOnly(m,UniqueRole(m,a))?"manual only":"skipped";
            ImGui::TextWrapped("%s   %s",a.label.c_str(),reason);
        }
        if (a.estimated) ImGui::TextDisabled("Estimated rest    %.3f %s (midpoint)",a.value[0],a.unit.c_str());
        if (ui.results.contains(a.key)) ImGui::TextDisabled("Last sweep: %s",ui.results.at(a.key).c_str());
        ImGui::PopID();
    }
    ImGui::Separator();
    const bool option=ui.width && !ui.automatic && !ui.guidance && Limiter(m).mode==grade_profile::Mode::Limit;
    if (option) ImGui::TextWrapped("Apply for this seat: bucket braking only. Dig manually.");
    ImGui::BeginDisabled(!valid);
    if (ImGui::Button("Save local profile")) Save();
    if (ui.open && (ui.automatic || option) && !ui.guidance) {
        ImGui::SameLine();
        if (ImGui::Button("Apply and start tracking")) ApplyTracking(option);
    }
    ImGui::EndDisabled();
}
static void Frame(bool gui,bool escape) {
    // Report before Close, Enter or a seat reset can discard the notice.
    const bool available=gui && g_machine && contour::Supported() && SoloSession();
    if (ui.sweep.Running()) {
        const char* reason=nullptr;
        if (!available || g_machine!=ui.machine) reason="Calibration stopped. Seat or solo session unavailable.";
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
    ImGui::SetNextWindowSize(ImVec2((compact?380:525)*k,0));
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
               ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoResize;
    if (compact) flags|=ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("##sd_vehicle_calibration",nullptr,flags)) {
        auto& m=ui.model;
        ImGui::TextColored(ImVec4(1,.81f,.38f,1),"S&D   /   TOOL CALIBRATION");
        ImGui::TextWrapped("%s    %s",m.id.c_str(),ui.source.c_str());
        if (!ui.notice.empty()) ImGui::TextWrapped("%s",ui.notice.c_str());
        if (prompt) {
            ImGui::TextWrapped("%s    %s",ui.binding,m.revision=="stock" || !ui.width?"Optional tool measurements":"Add vehicle to contour tracking");
        } else if (ui.sweep.phase==Sweep::Response) {
            const int sign=ui.sweep.test.Direction();
            ImGui::TextWrapped("Testing boom    %s",sign>0?"Raising":sign<0?"Lowering":"Checking stop");
            ImGui::TextWrapped("Esc or %s to stop.",ui.binding);
        } else if (ui.sweep.phase==Sweep::Blade) {
            static const char* steps[]={"Checking it is still","Raising to the stop","Lowering 10 cm","First slope",
                                        "Second slope","Levelling","Raising"};
            const int step=std::clamp(int(ui.sweep.check.phase),0,6);
            ImGui::TextWrapped("Blade check    %d / 7   %s",step+1,steps[step]);
            ImGui::TextWrapped("Esc or %s to stop.",ui.binding);
        } else if (ui.sweep.Running()) {
            const auto& b=ui.sweep;
            const auto& a=b.draft[b.axes[b.current]];
            if (!b.position) ImGui::TextWrapped(m.fixedBlade?"Recording start. Both limits set the rest unless you recorded one.":"Recording rest for all axes.");
            else ImGui::TextWrapped("%u / %u   %s   %s",unsigned(b.current+1),unsigned(b.axes.size()),
                a.label.c_str(),(b.position==1?a.first:a.second).c_str());
            const char* phase=b.phase==Sweep::Move?"Moving":b.phase==Sweep::Settle?"Settling":"Waiting for F8";
            const unsigned samples=ui.samples.count;
            ImGui::TextWrapped(samples==1?"%s   /   %u sample":"%s   /   %u samples",phase,samples);
            ImGui::TextWrapped("Esc or %s to stop.",ui.binding);
        } else if (ui.slot>=0) {
            if (ui.slot==3) ImGui::TextWrapped("Press F8 to export a dump for joint readings.");
            else {
                const auto& a=m.axes[ui.index];
                if (ui.sequence && !(a.seen&1) && ui.slot>0)
                    ImGui::TextWrapped("%s    %d / 2",a.label.c_str(),ui.slot);
                else ImGui::TextWrapped("%s    %d / 3",a.label.c_str(),ui.slot+1);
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
            if (ui.detected) {
                ImGui::TextDisabled("From files    %zu joints    %zu controls",m.joints.size(),m.controls.size());
                if (const auto* tool=ui.CuttingTool(); tool && tool->Width()>0)
                    ImGui::TextWrapped("Declared width    %.3f m",tool->Width());
            }
            ImGui::TextWrapped("Standard tracking    %s",vehicle_registration::Support(ui.width>0,ui.mode,ui.guidance,ui.limiter));
            if (ui.width && !ui.automatic && !ui.guidance && !ui.limiter)
                ImGui::TextWrapped("Standard grade control unavailable (%s).",ui.reason.c_str());
            if (m.fixedBucket) ImGui::TextWrapped("Fixed bucket    No attachment check needed.");
            if (m.pinned) {
                ImGui::TextWrapped("Attachment    %s",m.attachment.empty()?"Unconfirmed":m.attachment.c_str());
                if (ImGui::Button("Check mount")) CheckMount();
            }
            const bool verified=!m.attachment.empty() && (!m.pinned || ui.tool);
            if (verified && m.revision!="stock" && ui.width && !ui.configure) {
                ImGui::TextWrapped("Edge %.2f m    Revision %s",ui.width,m.revision.c_str());
                const auto keyName=CurrentKey("follow curves");
                if (!keyName.empty()) ImGui::TextWrapped("Select an S&D road and press %s with this panel closed.",keyName.c_str());
                if (ui.source.empty() && vehicle_registration::Matches(m,ui.width)) {
                    ImGui::TextWrapped("Save this setup locally without moving the tool. Tracking stays off.");
                    if (ImGui::Button("Add vehicle")) Save();
                }
            }
            if (ui.open && verified && ui.width && !ui.configure) EdgePreview();
            if (ui.open && verified && m.axes.empty()) {
                if (ImGui::Button("Read joint list from F8 dump")) Start(3);
            }
            if (ui.open && verified && !m.axes.empty() && !ui.sweep.Running()) {
                SweepOptions();
                if (!ui.configure) {
                    ImGui::TextWrapped("F8 exports a game dump. You can also enter values manually.");
                    if (ui.review) Review();else EditAxis();
                }
            }
            ImGui::Separator();
            if (ImGui::Button(ui.guidance?"Restore standard controls":"Guidance only this seat")) {
                ui.guidance=!ui.guidance; ui.Close();
                Say(ui.guidance?"S&D guidance only until you leave this seat.":"Standard tracking options restored.");
            }
            ImGui::SameLine();
            if (ImGui::Button("Close")) ui.Close();
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(8);
    ImGui::PopStyleVar(2);
}
} // namespace vehicle_wizard
