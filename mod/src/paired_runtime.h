// Private multiplayer beta. Called on the frame thread, before queued guest requests.
#pragma once
#include "paired_test.h"
namespace paired {
using Event=mapview::MapEvent;
static U UTC() { return evidence::detail::Now()/10000-11644473600000ULL; }
static bool Blank(const independent::Project& p) {
    return p.features.empty() && p.forks.empty() && p.pads.empty() && p.widths.empty() &&
           p.ramps.empty() && p.locks.empty();
}
static bool NoStakes(const guest_edit::Copy& live) {
    for (const auto& group:live.groups) if (!group.points.empty()) return false;
    return true;
}
// Both computers sample the same four endpoints. The other player can
// neither provide the positions nor pick a destination on this computer.
template<class Ground>
static U Layout(const DtMap& map, bool guest,Ground ground,Event& road) {
    if (map.x1-map.x0<60 || map.z1-map.z0<60) return 0;
    road=Event{Event::PlantMany};
    road.area=0; road.road=true;
    // On the stock Flower Hill grid the middle crosses a steep drop.
    // Use the gentler pair of strips and always read this session's heights.
    const bool hill=map.w==512 && map.h==1056 && map.ox==0 && map.oz==-384 && map.cell==.25f;
    const double cx=hill ? 72 : (map.x0+map.x1)*.5;
    const double cz=hill ? -26 : (map.z0+map.z1)*.5;
    std::string key;
    for (int lane=0;lane<2;lane++) for (int end:{-1,1}) {
        double x=cx+12*end, z=cz+(lane?12:-12);
        float y=0;
        if (!ground(float(x),float(z),&y) || !std::isfinite(y) || std::abs(y)>=9999) return 0;
        for (double v:{x,z,double(y)}) key+=std::to_string(std::llround(v*1000))+",";
        if (lane==int(guest)) road.pts.push_back({x,z,std::round(double(y)*1000)/1000});
    }
    return Fingerprint(key);
}
static bool SeedRoad(const independent::Project& p) {
    if (p.features.size()!=1) return false;
    const auto& f=p.features.front();
    if (f.pad || f.closed || f.pts.size()!=2 || p.locks.contains(f.elementId)) return false;
    double length=std::hypot(f.pts[0].x-f.pts[1].x,f.pts[0].z-f.pts[1].z);
    return length>=10 && length<=50;
}
static bool Edit(U phase,double height) {
    if (!g_independent || g_editor.project.features.size()!=1) return false;
    const auto& f=g_editor.project.features.front();
    Event e{Event::Add};
    if (phase==Insert) {
        if (!SeedRoad(g_editor.project)) return false;
        e.area=f.area; e.road=true; e.value="insert";
        e.x=(f.pts[0].x+f.pts[1].x)*.5;
        e.z=(f.pts[0].z+f.pts[1].z)*.5;
        e.y=height;
    } else {
        if (f.pts.size()!=3 || (phase!=Raise && phase!=Restore)) return false;
        e.kind=Event::SetHeight; e.refs={{f.area,f.pts[1].id}};
        e.y=height+(phase==Raise ? .02 : 0.);
    }
    return ProjectEdit(e);
}
static bool MatchesPad(const guest_edit::Colour& group,const Event& plan) {
    if (group.mode || group.points.empty() || group.points.size()!=plan.pts.size()) return false;
    for (const auto& a:plan.pts)
        if (std::none_of(group.points.begin(),group.points.end(),[&](const auto& b) {
            return std::abs(float(a.x)-b.x)<.001 && std::abs(float(a.z)-b.z)<.001 &&
                   dtools::NativeMark(a.y)==b.mark;
        })) return false;
    return true;
}
static bool Separate(const Event& red,const Event& blue,double gap) {
    for (const auto& p:red.pts) for (const auto& q:blue.pts)
        if (std::hypot(p.x-q.x,p.z-q.z)<gap) return false;
    return true;
}
static bool Plan(uint32_t element,Event& plan) {
    Event request{Event::PreviewGameBake};
    request.elementId=element;
    plan=Event{Event::PlantMany};
    return PrepareProjectBake(request,plan) && plan.roadStagePreview && !plan.road && !plan.autoDivide &&
           plan.replaced.empty() && plan.parts.empty() && plan.pts.size()>=3 && plan.pts.size()<=64;
}
// Solo and host use the local editor. Only an actual guest can enqueue requests.
// Never fall back to a different destination.
static bool PlantPad(const Event& plan,int player,bool solo=false) {
    const int colour=player ? 1 : 0;
    guest_edit::Copy live;
    if ((solo ? player!=0 || !SoloSession() : crewpoints::Player()!=player) ||
        !PrepareNativeMutation() || !live.Read() || !live.groups[colour].points.empty() || (solo && !NoStakes(live)) ||
        Locked(colour) || (player && !GuestColourAllowed(colour,player)) || coop::viewing ||
        g_independent || !g_projectLoaded || !g_fromSticks || !g_live || !g_mapOpen) return false;
    {
        guest_edit::Action action;
        if (!action.Begin() || bool(action.context)!=(player>0) || !CanEdit() || !ImportReady()) return false;
        auto copy=plan;
        copy.area=colour;
        copy.name=solo ? "Solo rehearsal pad" : "Paired test pad";
        if (PlantMany(copy)!=PlantManyResult::Applied) {
            if (action.context) action.plan.invalid=true;
            return false;
        }
    }
    return !player || guest_edit::run.has_value();
}
struct Run {
    Pair pair;
    syncsteam::Link channel=syncsteam::Link::PairedTest();
    U host=0, peer=0, since=0, revision=0, next=0, start=0, lastTick=0, hello=0;
    std::string path,save,filename;
    std::ofstream file;
    double height=0;
    Event road,pads[2];
    U layout=0;
    U planId=0, plannedPeer=0;
    bool solo=false, queued=false, settled=false;
    int Player() const { return int(pair.me.slot); }
    U Own() const {
        if (Blank(g_editor.project)) return layout;
        return Fingerprint(crew::Pack({Player(),pair.me.site,ProjectSettings(),stake::g_padMaxEdge,g_editor.project}));
    }
    U Survey() {
        DtMap map{};
        return DtMapRect(g_site,&map) ? Layout(map,Player()!=0,
            [](float x,float z,float* y){return DtGround(g_site,x,z,y);},road) : 0;
    }
    bool Capture(const char* event) {
        const auto& m=pair.me;
        evidence::Object row;
        row.Add("event",event).Add("run",std::to_string(Player()?m.echo:m.token))
           .Add("mode",solo?"solo":"paired").Add("slot",solo ? -1 : Player())
           .Add("beta",SURVEY_COMMIT).Add("game",ml->game_id).Add("loader",ml->loader_version)
           .Add("utc_ms",UTC()).Add("stage",Label(m.phase)).Add("due_ms",m.due).Add("bake",m.bake)
           .Add("own",std::to_string(m.mine)).Add("received",std::to_string(m.seen))
           .Add("peer_sent",std::to_string(pair.other.mine)).Add("peer_received",std::to_string(pair.other.seen))
           .Add("check",std::to_string(m.check)).Add("peer_check",std::to_string(pair.other.check))
           .Add("tracking",bool(g_follow)).Add("guest_pending",guest_edit::run.has_value())
           .Add("unresolved",g_guestBakeUnresolved);
        guest_edit::Copy live;
        const bool readable=g_site && since==g_siteSince && path==g_projectPath && live.Read();
        int total=0;
        if (readable) for (const auto& group:live.groups) total+=int(group.points.size());
        row.Add("game_stakes",readable ? total : -1).Add("layout",std::to_string(layout));
        if (readable) for (int i=0;i<2;i++) {
            const auto& group=live.groups[i];
            std::string sticks;
            for (const auto& p:group.points) {
                for (float x:{p.x,p.z,p.mark}) sticks+=std::to_string(std::llround(x*1000))+",";
                sticks+=std::to_string(p.id)+";";
            }
            row.Add(stake::kStickCol[i],evidence::Object{}.Add("count",group.points.size())
                .Add("mode",group.mode).Add("digest",std::to_string(Fingerprint(sticks)))
                .Add("expected",pads[i].pts.size()).Add("matches",MatchesPad(group,pads[i])));
        }
        file<<row.Json()<<std::endl;
        return file.good();
    }
    bool Allowed() const {
        if (solo) return SoloSession() && !Locked(0) && g_curves && !coop::viewing && !g_guestBakeUnresolved;
        if (Locked(0) || Locked(1) || g_guestBakeUnresolved || coop::viewing || !g_curves) return false;
        if (Player()) return CurrentToolAccess().RequestStakes() && GuestColourAllowed(1,Player());
        return mpown::g_host && !mpown::g_unread && mpown::g_err.empty() && pair.other.slot>0 &&
               owners::Allowed(mpown::g_table,1,int(pair.other.slot));
    }
    U PadDigest() const {
        std::string geometry;
        for (const auto& pad:pads) {
            geometry+="|";
            for (const auto& pt:pad.pts)
                for (double x:{pt.x,pt.z,pt.y}) geometry+=std::to_string(std::llround(x*1000))+",";
        }
        return Fingerprint(geometry);
    }
    bool Prepare(const crewpoints::Peer& p) {
        const crewpoints::Scope shared;
        if (!p.usable || p.data.project.features.size()!=1 || p.data.project.features.front().pts.size()!=3 ||
            p.data.project.features.front().pad || !Allowed()) return false;
        const auto remote=uint32_t(p.data.player+1)*crew::kIdSpan+p.data.project.features.front().elementId;
        if (!Plan(g_editor.project.features.front().elementId,pads[Player()!=0]) ||
            !Plan(remote,pads[Player()==0]) || !Separate(pads[0],pads[1],MinGap())) return false;
        planId=PadDigest();
        plannedPeer=pair.me.seen;
        return true;
    }
    const char* Act() {
        auto& m=pair.me;
        if (!m.check || !Capture("before")) return "Checkpoint unavailable";
        if (UTC()>m.due+1000) return "Capture ran late";
        const auto step=pair.Next();
        if (step==Finish) return "Completed";
        if (step<=Restore) {
            if (step==Seed) {
                if (!Blank(g_editor.project) || Survey()!=layout || !ProjectEdit(road)) return "Site changed or road refused";
                height=(road.pts[0].y+road.pts[1].y)*.5;
            } else {
                if (!Edit(step,height)) return "Point edit refused";
                const auto& points=g_editor.project.features.front().pts;
                if (points.size()!=3 || std::abs(points[1].y-height-(step==Raise?.02:0))>.001)
                    return "Unexpected midpoint height";
            }
            revision=crewpoints::projectRevision;
            m.mine=Own();
        } else if (step==Preview) {
            g_sourceClick=mapview::SourceChoice::Configured;
        } else if (step==Plant) {
            const crewpoints::Scope shared;
            Event checked;
            const auto& pad=pads[Player()!=0];
            if (!Allowed() || !planId || plannedPeer!=m.seen || !Plan(pad.elementId,checked) ||
                !SameBake(checked,pad) || !PlantPad(checked,Player(),solo)) return "Bake refused or partial";
            queued=Player()!=0;
        }
        pair.Advance();
        settled=false;
        return Capture("action") ? nullptr : "Cannot write test log";
    }
    // Local deadlines only. Never create a peer, send packets or claim a remote match.
    const char* Rehearse(U utc) {
        auto& m=pair.me;
        if (!crewpoints::peers.empty() || m.mine!=Own()) return "Road or settings changed";
        if (m.bake && !Allowed()) return "Check Red access and Road curves";
        Area native[8]{};
        guest_edit::Copy live;
        if ((m.phase<Preview ? !ReadLiveAreas(native,reinterpret_cast<uintptr_t>(_AddressOfReturnAddress())+8) : !g_live)
            || !live.Read()) return m.due ? "Lost Game stakes data" : nullptr;
        if (m.phase==Plant) {
            if (!MatchesPad(live.groups[0],pads[0])) return "Red pad differs from preview";
            for (int i=1;i<8;i++) if (!live.groups[i].points.empty()) return "Unexpected stakes";
        } else if (!NoStakes(live)) return "Game stakes present. Start a new site";
        if (m.phase==Preview && !m.due) {
            if (g_editor.project.features.size()!=1 ||
                !Plan(g_editor.project.features.front().elementId,pads[0]))
                return "Cannot prepare Red pad";
            planId=PadDigest();
        }
        if (!m.due) {
            m.check=planId ? planId : m.mine;
            m.due=utc+3000;
            if (!Capture(m.phase==Plant ? "pad verified" : "ready")) return "Cannot write test log";
        }
        return utc>=m.due ? Act() : nullptr;
    }
    const char* Tick(U now) {
        auto& m=pair.me;
        const bool sameSession=solo ? SoloSession() && g_saveSolo && !g_attachedOnline :
            crewpoints::Player()==Player() && host==syncsteam::HostHint();
        if (!solo && !crewpoints::sharing) return "Project sharing stopped";
    if (!sameSession || since!=g_siteSince || save!=g_atSave ||
            path!=g_projectPath || !crewpoints::RoleMatches() || m.site!=crewpoints::SiteDigest() ||
            revision!=crewpoints::projectRevision || g_follow || contour::active.load() || g_trial ||
            !g_fromSticks || (m.phase<Preview && !g_map.edit) ||
            g_clearBusy || g_importBusy || g_guestBake || g_guestBakePreview || g_map.gameBake ||
            g_map.drag.on || g_map.all.on || g_map.pendingPen || !g_map.pen.draft.empty() ||
            g_typing || g_guestBakeUnresolved || (guest_edit::run && !queued) ||
            g_independent!=(m.phase<Preview)) return "Session, source or edit changed";
        if (queued && !guest_edit::run) queued=false;
        if (solo && now-start>60000) return "Solo rehearsal timed out. Check Game stakes data";
        if (now-start>(Player()?300000ull:86400000ull)) return "Arm expired";
        if (now<next && (!m.due || UTC()<m.due)) return nullptr;
        next=now+200;
        const U utc=UTC();
        if (solo) return Rehearse(utc);
        if (pair.heard && (now-lastTick>2000 || now-pair.heard>2500)) return "Connection or frame stalled";
        lastTick=now;
        if (!channel.Update(Player(),now) || channel.host!=host || channel.peers.size()!=1) {
            return peer ? "Direct connection changed" : nullptr;
        }
        const U id=channel.peers.front();
        if ((peer && id!=peer) || (Player() && id!=host)) return "Peer changed";
        const auto it=std::find_if(crewpoints::peers.begin(),crewpoints::peers.end(),
            [&](const auto& p){ return p.id==id && p.live && p.bytes; });
        const auto wire=std::find_if(crewpoints::wire.peers.begin(),crewpoints::wire.peers.end(),
            [&](const auto& p){return p.id==id && p.live;});
        if (wire==crewpoints::wire.peers.end()) return peer ? "Point sharing disconnected" : nullptr;
        const bool received=it!=crewpoints::peers.end();
        if (!received && m.phase>Seed) return "Shared road unavailable";
        peer=id;
        if (m.mine!=Own()) return "Road or settings changed";
        if (received && m.phase<Preview && !it->usable) return "Cannot display peer road";
        if (m.phase==Empty) {
            const bool starting=m.commit && utc+1500>=m.due;
            if (!starting && (wire->design || !crewpoints::peers.empty())) return "Peer project is not empty";
            m.seen=layout;
        } else m.seen=received ? Fingerprint(*it->bytes) : 0;
        for (int i=0;i<16;i++) {
            U from=0;
            std::string bytes;
            if (!channel.Receive(from,bytes)) break;
            Packet packet;
            if (from==id && packet.Decode(bytes) && (!received || int(packet.slot)==it->data.player))
                pair.Read(packet,utc,now);
        }
        if (pair.error) return pair.error;
        if (received && pair.heard && int(pair.other.slot)!=it->data.player) return "Peer slot changed";
        m.check=1;
        if (m.phase<Preview) {
            Area native[8]{};
            guest_edit::Copy live;
            if (!ReadLiveAreas(native,reinterpret_cast<uintptr_t>(_AddressOfReturnAddress())+8) || !live.Read())
                m.check=0;
            else if (!NoStakes(live)) return "Game stakes present. Start a new site";
            if (m.bake && pair.heard && !Allowed()) return "Check Red and Blue access";
        }
        if (m.phase>=Preview) {
            m.check=0;
            if (!Allowed() || (plannedPeer && plannedPeer!=m.seen)) return "Rules or peer road changed";
            guest_edit::Copy live;
            if (g_live && live.Read()) {
                for (int i=2;i<8;i++) if (!live.groups[i].points.empty()) return "Unexpected stakes";
                if (m.phase==Preview) {
                    const bool starting=m.commit && utc+1500>=m.due;
                    if (!live.groups[Player()!=0].points.empty() ||
                        (!starting && (!live.groups[0].points.empty() || !live.groups[1].points.empty())))
                        return "Red or Blue occupied";
                    if (!planId && !Prepare(*it)) return "Cannot prepare two separate pads";
                    m.check=planId;
                } else if (!guest_edit::run && MatchesPad(live.groups[0],pads[0]) && MatchesPad(live.groups[1],pads[1])) {
                    m.check=planId;
                }
            }
        }
        if (pair.Match() && !settled) {
            settled=true;
            if (!Capture("matched")) return "Cannot write test log";
        }
        const bool act=pair.Tick(utc,now);
        if (pair.error) return pair.error;
        m.stamp=utc;
        if (pair.heard || (Player() && now>=hello)) {
            if (!channel.Send(peer,m.Encode())) return "Send failed";
            hello=now+2000;
        }
        return act ? Act() : nullptr;
    }
};
static std::optional<Run> run;
static bool open=false, bake=false;
static std::string status;
static void Stop(const char* why) {
    if (!run) return;
    auto& r=*run;
    status=why;
    if (status=="Completed" && r.solo) status=r.pair.me.bake ? "Solo complete. Red pad verified" : "Solo complete. Road edits only";
    else if (status!="Completed") {
        if (r.queued && guest_edit::run) guest_edit::Stop("Paired test stopped.");
        auto m=r.pair.me; m.stop=1;
        if (!r.solo && r.peer && m.echo) r.channel.Send(r.peer,m.Encode());
        status+=r.solo ? ". Check this save before retrying." : ". Inspect both saves and stakes before retrying.";
    }
    if (!r.Capture(why)) status+=" Log write failed.";
    status+="  evidence/"+r.filename;
    run.reset();
    bake=false;
}
static void Arm(bool solo) {
    if (solo!=SoloSession() || run) return;
    if (!solo && !crewpoints::sharing) { status="Enable project sharing on both PCs first."; return; }
    const int player=solo ? 0 : crewpoints::Player();
    if (player<0 || player>=8 || !crewpoints::RoleMatches() || !g_independent || !crewpoints::SiteDigest() ||
        !g_map.edit || g_map.pen.kind || g_map.placeStick ||
        g_projectPath.empty() || (solo ? !g_saveSolo || g_attachedOnline || g_atSave.empty() : !syncsteam::HostHint()) ||
        !ml->game_id || !*ml->game_id ||
        !g_fromSticks || (bake && !g_curves)) {
        status=solo ? "Wait for a named solo save. Use S&D points > Edit with Road curves on and Grade Sticks stowed." :
            "Use Edit in S&D points. Check multiplayer, named save, stake source and curves."; return;
    }
    if (ReadSite().workshop || !Blank(g_editor.project) || !crewpoints::peers.empty()) {
        status=solo ? "Use Flower Hill > New with an empty project." :
            "Use Host New. Check both PCs for prior projects on this host and site."; return;
    }
    auto& r=run.emplace();
    auto& m=r.pair.me;
    r.solo=solo;
    r.host=solo ? 0 : syncsteam::HostHint(); r.path=g_projectPath; r.save=g_atSave;
    r.revision=crewpoints::projectRevision; r.since=g_siteSince; r.start=GetTickCount64();
    m.build=Fingerprint(std::string(SURVEY_COMMIT)+"|"+ml->game_id);
    m.slot=player; m.site=crewpoints::SiteDigest(); m.bake=bake;
    m.token=evidence::detail::Now(); m.mine=r.layout=r.Survey();
    if (!m.mine) { run.reset(); status="Cannot sample a safe test area here."; return; }
    r.filename=solo ? "solo-"+std::to_string(m.token)+".jsonl" :
        "pair-"+std::to_string(m.token)+(player?"-guest":"-host")+".jsonl";
    const auto dir=OutputRoot()+"\\evidence";
    if (MakeDirsW(W(dir))) r.file.open(W(dir+"\\"+r.filename),std::ios::binary);
    if (!r.file.is_open() || !r.Capture("armed")) { run.reset(); status="Cannot open local test log"; return; }
    status.clear();
}
static void DriverPanel(uintptr_t site) {
    const int player=crewpoints::Player();
    if (player<0 || player>=crew::kPlayers) return;
    ImGui::Separator();
    bool enabled=crewpoints::shareSeats;
    if (ImGui::Checkbox(l10n::Display("Share driver labels this session",true).get(),&enabled))
        crewpoints::SetShareSeats(enabled);
    ImGui::TextWrapped("%s",l10n::Display("Both players must opt in. Shares your player number and machine ID for map labels. No road test needed.").get());
    const auto seat=vehicle_markers::ReadSeat(site,ml,player);
    if (seat.machine.Valid()) {
        const auto sim=seat.simulator>=0 && seat.simulator<crew::kPlayers ? "P"+std::to_string(seat.simulator) : "?";
        ImGui::TextWrapped("P%d   #%u   %s   /   SIM %s",player,seat.machine.index,seat.name,sim.c_str());
    } else ImGui::Text("P%d   %s",player,l10n::Display(seat.walking ? "On foot" : "Seat unknown").get());
}
static void Frame(bool gui,bool escape,uintptr_t site) {
    if (!gui || !site || site!=g_site || !g_mapOpen || escape) {
        Stop("Closed"); open=bake=false; return;
    }
    if (!CapturingBinding() && !ImGuiWantsText() && RadialWindow() && ImGui::GetIO().KeyCtrl &&
        ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_F9,false)) open=!open;
    if (open) {
        const bool solo=SoloSession();
        static bool lastSolo=false;
        if (solo!=lastSolo) { bake=false; status.clear(); lastSolo=solo; }
        ImGui::SetNextWindowSize({ImGui::GetFontSize()*31,0},ImGuiCond_Always);
        if (ImGui::Begin("S&D | Road test",&open,ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking)) {
            ImGui::TextUnformatted(solo ? "SOLO / RED" : crewpoints::Player()==0?"HOST / RED":"GUEST / BLUE");
            ImGui::TextWrapped("%s",solo ?
                "Flower Hill > New. Start with no points or stakes. This edits one 24 m road locally. Changes save automatically." :
                "Flower Hill > Host New. No points or stakes. Stay in Edit. Each PC draws a 24 m road. Changes save automatically.");
            if (!solo) {
                bool share=crewpoints::sharing.has_value();
                ImGui::BeginDisabled(!share && (!g_independent || !crewpoints::ReadyToShare(crewpoints::Player())));
                if (ImGui::Checkbox(l10n::Display("Share my project this session",true).get(),&share)) {
                    crewpoints::SetShareProject(share);
                    status.clear();
                }
                ImGui::EndDisabled();
                ImGui::TextWrapped("%s",l10n::Display("Open S&D points first. Sends all your roads, pads and edits to connected beta players, including later arrivals. Stays on in Game stakes.").get());
            }
            if (run) {
                auto& p=run->pair;
                ImGui::Text("Stage: %s",Label(p.me.phase));
                if (p.me.due) ImGui::Text("Next: %s in %.1f s",Label(p.Next()),double(p.me.due-std::min(p.me.due,UTC()))/1000.);
                ImGui::TextUnformatted(run->solo ? (p.me.due ? "Solo rehearsal" : "Waiting for Game stakes data") :
                    !p.heard?"Waiting for partner":p.me.due?"Countdown":
                    p.me.phase==Empty && p.other.mine!=p.me.mine?"Terrain samples differ":
                    !p.me.check && p.me.phase<Preview?"Waiting for Game stakes data":"Comparing copies");
                if (ImGui::Button("Stop test")) Stop("Stopped locally");
            } else {
                ImGui::Checkbox(solo ? "Bake once (plants real Red stakes)" : "Bake once on BOTH PCs (writes game stakes)",&bake);
                if (ImGui::Button(solo ? "Solo Rehearsal" : "Arm paired test")) Arm(solo);
            }
            if (!status.empty()) ImGui::TextWrapped("%s",status.c_str());
            if (!solo) DriverPanel(site);
        }
        ImGui::End();
    }
    if (!open) { Stop("Closed"); bake=false; }
    if (run) if (const auto* reason=run->Tick(GetTickCount64())) Stop(reason);
}
}
