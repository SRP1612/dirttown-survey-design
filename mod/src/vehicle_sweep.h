// Included on the frame thread, before the calibration panel.
#pragma once
namespace vehicle_wizard {
static bool Offered(const Model& m,const Axis& a,contour::Driver d) {
    if (d==contour::Driver::Dozer)
        return m.id=="dozer" && m.revision=="stock" && (a.key=="lift" || a.key=="tilt");
    if (d!=contour::Driver::Script) return false;
    if (D6XEFamily(m)) return vehicle_presets::D6XESweepRole(m,a)!=Role::None;
    const auto role=UniqueRole(m,a);
    return role!=Role::None && !vehicle_presets::ManualOnly(m,role);
}
static string LeverName(const Model& m,const Axis& a) {
    auto it=m.leverForJoint.find(a.key);
    return it==m.leverForJoint.end()?a.key:it->second;
}
static void AbortSweep(const char* reason) {
    const bool running=ui.sweep.Running();
    ReportInputStop(reason);
    ui.StopSweep();
    if (running && (g_follow || contour::active.load())) StopContour();
    ml->Log(MOD,"Calibration stopped after %u samples: %s",ui.samples.count,reason);
    ui.notice=reason;
}
static uint32_t SweepTarget() {
    if (!g_independent || !g_contourEnabled || ui.guidance || !ui.width ||
        ui.source=="Draft" || (!ui.automatic && !ui.model.fixedBucket)) return 0;
    if (!SelectedTrackingTarget().error.empty()) return 0;
    if (!ui.automatic && std::none_of(ui.model.axes.begin(),ui.model.axes.end(),
        [](const auto& a){
            if (UniqueRole(ui.model,a)!=Role::Boom || ReversedLever(a)) return false;
            const auto& key=ui.model.leverForJoint.at(a.key);
            return key=="lift" || key=="boom";
        })) return 0;
    return TrackingElement();
}
static void ApplyTracking(bool limiter) {
    if (!Save()) return;
    ui.limiter=limiter;
    ToggleFollow(false);
}
static void StartSweep(uint32_t target=0,bool response=false) {
    auto& b=ui.sweep;
    const auto& m=ui.model;
    if (b.Running()) return;
    b={};
    if (recorder::debug.Enabled() && D6XELinkage(m)) b.debugRun=GetTickCount64();
    b.target=target;b.revision=g_geomRev;b.offset=g_pass.Ready()?g_pass.plan.Offset():0;
    b.driver=contour::Detect(g_machine);
    ui.response={};
    ui.height=false;
    for (size_t i=0;i<m.axes.size();++i)
        if (Offered(m,m.axes[i],b.driver)) b.axes.push_back(i);
    if (b.axes.empty() || b.axes.size()>12 || !g_haveSeatTick || g_trackingPause.blocked || !CurrentSetup() ||
        !SoloSession() || !g_machine || ui.machine!=g_machine || g_follow || contour::active.load() ||
        !dtg::Rd(g_site+dtg::g_b->seat,&b.seat) || b.seat<0 || dtg::MachineAt(g_site,b.seat)!=g_machine ||
        !ml->PlayerPos || !ml->PlayerPos(g_site,b.origin) || !trial::Pose(g_machine,&b.anchor) ||
        (m.fixedWidth && std::abs(b.anchor.width-m.fixedWidth)>.01f) ||
        contour::Install(ml,MOD,g_machine,contour::Mode::Full,true)!=b.driver)
        return AbortSweep("Cannot verify the seat, edge or control driver. Use manual recording.");
    if (D6XEFamily(m) && (response || ui.mode!=grade_profile::Mode::Full || ui.guidance ||
        b.axes.size()!=2 || !contour::D6XEControlLayout()))
        return AbortSweep("Cannot verify D6XE lift, tilt and manual input. Use manual recording.");
    if (response) {
        auto axis=vehicle_presets::BoomAxis(m,ui.width);
        if (!axis || b.driver!=contour::Driver::Script || !ui.leverOnly || ui.guidance ||
            !vehicle_geometry::Check(g_machine,m.bodies.at("bucket"),b.anchor))
            return AbortSweep("Cannot confirm a centred bucket and one boom control.");
        b.since=GetTickCount64();
        b.phase=Sweep::Response;
        b.test.Begin(b.since,b.anchor.y);
        auto p=std::make_shared<contour::Probe>(g_site,g_machine,b.driver,LeverName(m,*axis),b.since);
        p->strength=vehicle_response::testInput;
        p->fixedTool=true;
        contour::probe.store(std::move(p));
        ui.notice.clear();
        return;
    }
    if (m.fixedBlade && !m.pinned && m.id=="jk_k11_giant" && vehicle_presets::Find(m,b.anchor.width))
        b.blade.Begin(g_machine,b.anchor);
    b.draft=m.axes;
    ui.samples={};ui.results.clear();
    b.phase=Sweep::Settle; b.since=b.stable=GetTickCount64();
    if (D6XEFamily(m)) {
        b.inputGuard=std::make_shared<contour::Probe>(g_site,g_machine,b.driver,"",b.since,contour::D6XEControl);
        b.inputGuard->fixedTool=true;
        contour::probe.store(b.inputGuard);
        D6XEDebugEvent("start",b.since);
    }
    ui.notice.clear();
}
// A stop in the air is the end of the ram. One against soil proves nothing about the travel.
static bool ClearOfGround(const trial::Edge& e) {
    return vehicle_geometry::ClearOfGround(e,[](float x,float z,float* y){return DtGround(g_site,x,z,y);});
}
static void BeginMove(uint64_t now,const trial::Edge& edge) {
    auto& b=ui.sweep;
    const auto& a=b.draft[b.axes[b.current]];
    b.phase=Sweep::Move;b.anchor=edge;b.stable=b.since=now;b.end={};
    if (auto p=b.inputGuard) {
        const auto role=vehicle_presets::D6XESweepRole(ui.model,a);
        if (role==Role::None) return AbortSweep("The verified D6XE actuator is unavailable.");
        p->direction=0;
        p->read=0;
        p->refreshed=now;
        p->blade=role==Role::Lift?1:2;
        return;
    }
    auto p=std::make_shared<contour::Probe>(g_site,g_machine,b.driver,LeverName(ui.model,a),now);
    p->mount=ui.tool;
    p->fixedTool=b.driver==contour::Driver::Script && !ui.model.pinned;
    if (b.driver==contour::Driver::Script && ui.model.fixedBlade && ui.mode==grade_profile::Mode::Full) {
        const auto role=Implement(ui.model,a);
        p->blade=role==Role::Lift?1:role==Role::Tilt?2:0;
    }
    // Require a neutral read through the real step before applying a command.
    contour::probe.store(std::move(p));
}
// A sweep starts wherever the blade happens to sit. Keep a rest the player
// recorded or typed. Otherwise use the midpoint of two confirmed stops.
static void SetSweepRest(Axis& a,const Axis& saved) {
    if (a.seen!=7) return;
    const bool typed=saved.manual&1;
    if (typed || ((saved.seen&1) && !saved.estimated && a.AtStops())) {
        auto kept=a;
        kept.Set(0,saved.value[0],typed);
        if (kept.Valid()) {a=kept;return;}
    }
    a.EstimateRest();
}
static void CompleteSweep() {
    auto& b=ui.sweep;
    if (b.inputGuard && !b.inputGuard->Finish())
        return AbortSweep("Stopped. D6XE input changed or became unavailable.");
    const bool requested=b.target!=0;
    const bool sameTarget=requested && b.target==SweepTarget() && b.revision==g_geomRev &&
        b.offset==(g_pass.Ready()?g_pass.plan.Offset():0);
    unsigned accepted=0;
    for (auto i:b.axes) {
        auto& a=b.draft[i];
        if (ui.model.fixedBlade) SetSweepRest(a,ui.model.axes[i]);
        if (ConfirmedTravel(a,b.clear[a.key])) {
            ui.model.axes[i]=a;++accepted;
            ui.results[a.key]=a.low && a.high?"Matched declared limits":"Measured travel";
        } else if (!a.seen) ui.results[a.key]="No rest reading";
        else if (a.seen!=7) ui.results[a.key]="No live lever response";
        else ui.results[a.key]=a.low && a.high?"Limits not reached":"Stopped at or near the ground. Limit not confirmed";
    }
    const bool complete=accepted==b.axes.size() && accepted>0;
    D6XEDebugEvent("complete",GetTickCount64());
    // Ranges that reached both stops go to Review. Only the player saves a partial run.
    if (accepted) ui.source="Draft";
    ui.review=true;
    ui.notice=std::to_string(accepted)+" of "+std::to_string(b.axes.size())+
        " ranges measured. Other ranges unchanged. Check the tool before tracking.";
    ui.StopSweep();
    evidence::Event("vehicle_calibration",Snapshot());
    if (requested) {
        const bool brake=!ui.automatic && Limiter(ui.model).mode==grade_profile::Mode::Limit;
        if (sameTarget && complete && (ui.automatic || brake)) ApplyTracking(brake);
        else ui.notice+=" Tracking stayed off. Review the ranges and selected surface.";
    }
    if (!complete || (requested && !sameTarget))
        ml->Log(MOD,"Calibration stopped: %s",ui.notice.c_str());
}
static void SweepSample(Pose pose,string_view state,uint64_t now,const trial::Edge& edge) {
    auto& b=ui.sweep;
    const auto& m=ui.model;
    const string axis=b.position?b.draft[b.axes[b.current]].key:"";
    const bool mount=m.pinned ? m.verifiedMount && ui.tool && pose.toolSeat>=0 &&
        dtg::MachineAt(g_site,pose.toolSeat)==ui.tool : pose.toolSeat<0;
    if (!pose.speed || !(std::abs(*pose.speed)<.1) || !mount ||
        !ui.samples.Accept(m,b.seat,m.pinned?ui.toolName:"none",pose,state,axis,b.position))
        return AbortSweep("Dump skipped. Check the seat, mount and speed.");
    Measure(m,pose);
    if (!b.position) {
        for (auto i:b.axes) {
            auto& a=b.draft[i];
            a.Clear();
            if (auto it=pose.joints.find(a.key);it!=pose.joints.end()) a.Set(0,it->second,false);
        }
        if (b.inputGuard && std::any_of(b.axes.begin(),b.axes.end(),[&](size_t i){return !b.draft[i].seen;}))
            return AbortSweep("D6XE lift or tilt rest reading unavailable.");
        b.position=1;
    } else {
        auto& a=b.draft[b.axes[b.current]];
        auto it=pose.joints.find(a.key);
        if (it==pose.joints.end()) return AbortSweep("Joint reading lost. Check the tool.");
        a.Set(b.position,it->second,false);
        if (b.end.proven) b.clear[a.key]|=1u<<b.position;
        else b.clear[a.key]&=~(1u<<b.position);
        if (++b.position>2) {++b.current;b.position=1;}
    }
    while (b.current<b.axes.size() && !b.draft[b.axes[b.current]].seen) ++b.current;
    if (b.current==b.axes.size()) return CompleteSweep();
    BeginMove(now,edge);
}
static void SweepFrame(uint64_t now) {
    auto& b=ui.sweep;
    if (!b.Running()) return;
    if (b.target && (SweepTarget()!=b.target || b.revision!=g_geomRev ||
        b.offset!=(g_pass.Ready()?g_pass.plan.Offset():0)))
        return AbortSweep("Target or pass changed. Start calibration again.");
    HWND window=RadialWindow();
    int seat=-1;
    double pos[3]{};
    trial::Edge edge{};
    uintptr_t mounted=0;
    if (!window || GetFocus()!=window) return AbortSweep("Stopped. The game lost focus.");
    if (g_trackingPause.blocked || g_typing || ImGuiWantsText() || CapturingBinding() || g_machinePicker)
        return AbortSweep("Stopped. Resume play and close other controls.");
    if (!g_haveSeatTick || g_follow || contour::active.load() || contour::Holding(g_machine))
        return AbortSweep("Stopped. Simulation ticks or tracking state changed.");
    if (ui.machine!=g_machine || contour::Vehicle(g_site)!=g_machine ||
        !dtg::Rd(g_site+dtg::g_b->seat,&seat) || seat!=b.seat)
        return AbortSweep("Stopped. The original seat could not be verified.");
    if (!grade_vehicle::MountLayout() || !grade_vehicle::Mounted(g_site,g_machine,mounted) || mounted!=ui.tool ||
        (ui.model.pinned && (!mounted || !ui.model.verifiedMount)))
        return AbortSweep("Stopped. The mounted tool changed or could not be verified.");
    if (!ml->PlayerPos || !ml->PlayerPos(g_site,pos) ||
        !(std::hypot(pos[0]-b.origin[0],pos[2]-b.origin[2])<.2))
        return AbortSweep("Stopped. The vehicle moved or its position was lost.");
    trial::Edge raw{};
    if (!trial::Pose(g_machine,&edge,&raw)) {
        if (!trial::Valid(raw)) return AbortSweep("Stopped. The cutting edge reading was lost.");
        if (!b.blade.Recover(g_machine,raw)) {
            trial::blade_midpoint::Frame f{};
            uintptr_t bodies=0;
            if (b.blade.bodies && trial::blade_midpoint::FixedBladeBodies(g_machine,bodies) &&
                bodies==b.blade.bodies && trial::blade_midpoint::ReadBody(bodies,2,f)) {
                const trial::blade_midpoint::Vec v{raw.x-f.origin.x,raw.y-f.origin.y,raw.z-f.origin.z};
                ml->Log(MOD,"Sweep blade local contact %.5f %.5f %.5f",
                    v.Dot(f.across),v.Dot(f.up)-b.blade.up,v.Dot(f.forward)-b.blade.forward);
            }
            ml->Log(MOD,"Rejected sweep contact %.5f %.5f %.5f axis %.5f %.5f %.5f reference %d %.5f %.5f",
                raw.x,raw.y,raw.z,raw.dx,raw.dy,raw.dz,int(b.blade.bodies!=0),b.blade.up,b.blade.forward);
            return AbortSweep("Stopped. Cannot confirm the blade midpoint. Level the blade and retry.");
        }
        if (!b.usedPlate) ml->Log(MOD,"Sweep verified K11 side plate against the starting edge");
        b.usedPlate=true;
        edge=raw;
    }
    if (std::abs(edge.width-b.anchor.width)>.01f)
        return AbortSweep("Stopped. The cutting width changed.");
    if (now>b.since+(b.phase==Sweep::Move?30000:15000))
        return AbortSweep("Stopped. Timed out waiting for movement or a dump.");
    if (auto p=b.inputGuard) {
        if (!p->Safe(now)) return AbortSweep("Stopped. D6XE input changed or became unavailable.");
        const auto read=p->selectorRead.load();
        const bool stale=!read || now>read+250;
        const bool moving=b.phase==Sweep::Move;
        const auto acquireUntil=b.since+650;
        // Actuator selection can follow a capture just before the selector
        // lease expires. Wait for the next simulation sample with direction
        // zero, within the existing 400 ms observation period plus one lease.
        if ((moving && stale && (p->direction || now>acquireUntil)) ||
            (!read && !moving && now>b.since+250)) {
            p->Cancel("range read expired","range");
            return AbortSweep("Stopped. D6XE range input was unavailable.");
        }
        p->refreshed=now;
        // Do not progress a passive capture after a stall until a new
        // sample confirms the original selector and the manual channels.
        if (stale) return;
        if (moving && !p->direction && now>acquireUntil) {
            p->Cancel("actuator acquisition expired",LeverName(ui.model,b.draft[b.axes[b.current]]));
            return AbortSweep("Stopped. D6XE actuator acquisition timed out.");
        }
    }
    if (b.phase==Sweep::Response) {
        auto p=contour::probe.load();
        const auto* axis=vehicle_presets::BoomAxis(ui.model,ui.width);
        if (!p || p->cancelled || !axis || now>p->refreshed.load()+150 ||
            (now>b.since+300 && (!p->read || now>p->read.load()+150)) ||
            !vehicle_geometry::Check(g_machine,ui.model.bodies.at("bucket"),edge) ||
            std::hypot(edge.dx-b.anchor.dx,edge.dy-b.anchor.dy,edge.dz-b.anchor.dz)>.025 ||
            std::hypot(edge.x-b.anchor.x,edge.z-b.anchor.z)>.45)
            return AbortSweep("Response test stopped. Check controls, bucket centre and clearance.");
        b.test.Sample(now,edge.y);
        p->refreshed=now;
        p->direction=b.test.Direction()*(ReversedLever(*axis)?-1:1);
        if (b.test.phase==vehicle_response::Test::Failed)
            return AbortSweep("Response not confirmed. Check for obstruction, wrong direction or delayed stopping.");
        if (b.test.phase==vehicle_response::Test::Done) {
            contour::StopProbe();
            if (!CurrentSetup()) return AbortSweep("Setup changed during the test.");
            ui.response=b.test.result;
            ui.StopSweep();
            ui.notice="Response measured. Tracking stays off until you start it.";
            evidence::Event("vehicle_calibration",Snapshot());
        }
        return;
    }
    // From the stop until the reading is taken, the tool must neither settle nor meet the ground.
    if (b.phase!=Sweep::Move && b.end.proven) b.end.Watch(edge,ClearOfGround(edge));
    if (b.phase==Sweep::Capture) {
        if (g_dump.completed.empty() || g_dump.marked<b.since) return;
        if (!b.Still(edge,now)) return AbortSweep("Tool moved during capture. Check the site and retry.");
        auto state=StateFile(fs::path(W(g_dump.completed)));
        Pose pose;
        if (!ParseSeat(state,ui.name,pose)) return AbortSweep("Could not verify the completed dump.");
        return SweepSample(std::move(pose),state,GetTickCount64(),edge);
    }
    if (b.phase==Sweep::Move) {
        auto p=contour::probe.load();
        if (!p || p->cancelled || now>p->refreshed.load()+250)
            return AbortSweep("Stopped. Manual input or interrupted game updates.");
        p->refreshed=now;
        if (now<b.since+400) {b.stable=now;b.anchor=edge;return;}
        if (!p->read || now>p->read.load()+250) {
            if (b.inputGuard && !p->direction && now<=b.since+650) return;
            // Some step scripts use the direct ram instead of machine.lever.
            if (b.inputGuard || p->direction || p->read) {
                const auto actuator=b.inputGuard?LeverName(ui.model,b.draft[b.axes[b.current]]):p->key;
                p->Cancel("actuator read expired",actuator);
                return AbortSweep("Control stopped responding.");
            }
            contour::StopProbe();
            ++b.current;b.position=1;
            while (b.current<b.axes.size() && !b.draft[b.axes[b.current]].seen) ++b.current;
            if (b.current==b.axes.size()) return CompleteSweep();
            return BeginMove(now,edge);
        }
        const auto& axis=b.draft[b.axes[b.current]];
        const int direction=(b.position==1?-1:1)*(p->blade && ReversedLever(axis)?-1:1);
        if (b.inputGuard && !p->direction) {
            const auto commandNow=GetTickCount64();
            if (!p->Safe(commandNow)) return AbortSweep("Stopped. D6XE input changed or became unavailable.");
            const auto selector=p->selectorRead.load(), actuator=p->read.load();
            if (!selector || commandNow>selector+250 || !actuator || commandNow>actuator+250) return;
            if (!p->Command(direction)) return AbortSweep("Stopped. D6XE input changed or became unavailable.");
            if (b.debugRun && !b.debugCommand && b.current==0 && b.position==1 && p->blade==1) {
                b.debugCommand=commandNow;
                b.debugBaseline=edge.y;
                D6XEDebugEvent("command",commandNow,&edge);
            }
        } else if (!b.inputGuard) p->direction=direction;
        // The UI shows Moving during acquisition. Report actual downward
        // displacement only after commanding lift and while input is still valid.
        const bool watchLift=b.debugCommand && !b.debugMotion && b.current==0 && b.position==1 &&
            p->blade==1 && p->direction && !p->cancelled;
        if (watchLift && b.debugBaseline-edge.y>.004) {
            b.debugMotion=true;
            D6XEDebugEvent("first_motion",now,&edge);
        }
        const bool settled=b.Still(edge,now);
        if (watchLift && !b.debugMotion && !b.target && !p->cancelled) {
            if (settled) D6XEDebugEvent("settling_without_motion",now,&edge);
            else if (!b.debugActive && now>=b.debugCommand+250) {
                b.debugActive=true;
                D6XEDebugEvent("command_active",now,&edge);
            }
        }
        if (!settled) return;
        b.end.Begin(edge,ClearOfGround(edge));
        if (b.inputGuard) {
            p->direction=0;
            p->blade=0;
        } else contour::StopProbe();
        b.phase=Sweep::Settle;b.since=b.stable=now;b.anchor=edge;
        return;
    }
    if (!b.Still(edge,now) || !g_dump.pending.empty() || !g_dump.completed.empty() ||
        g_f8Key.held || now<g_f8Key.next || recorder::debug.dump.sent) return;
    for (int vk:{VK_MENU,VK_CONTROL,VK_SHIFT,VK_LWIN,VK_RWIN,VK_F8})
        if (GetAsyncKeyState(vk)&0x8000) return;
    if (ImGui::GetIO().KeyMods || !PostGameF8(window)) return AbortSweep("Could not request a game dump.");
    b.phase=Sweep::Capture;b.since=now;
}
} // namespace vehicle_wizard
