#pragma once
static int TestCrewRehost() {
    // Online host, same account and open save throughout. Keep live Steam
    // unavailable so a plain transport disconnect can be distinguished from
    // a change of session (which must also revoke seat consent and previews).
    crewpoints::Reset();
    syncsteam::hintPlayer = 0;
    syncsteam::hints.Line("net: hosting on Steam as 1");
    crewpoints::siteNow = crewpoints::SiteDigest();
    crewpoints::nextHints = 2000;
    crewpoints::Poll(1000);
    crewpoints::SetShareSeats(true);
    g_map.gameBake.emplace(mapview::MapEvent::PlantMany);
    crewpoints::Poll(1016);
    REQUIRE(crewpoints::shareSeats && g_map.gameBake);
    syncsteam::hints.Line("net: hosting on Steam as 1");
    crewpoints::Poll(1032);
    REQUIRE(!crewpoints::shareSeats && !g_map.gameBake);
    crewpoints::Reset();
    syncsteam::hints = {};
    syncsteam::hintPlayer = -1;
    return 0;
}

// S&D points in a session, against the real source switch, project files and geometry: a host, a guest whose host has
// no S&D, roads shared by other players, and what happens when they change or the session ends.
template <class Load>
static int TestCrewPoints(Load& load, bool& online, int& player) {
    using Choice = mapview::SourceChoice;
    const auto read = [](const std::string& path) {
        std::ifstream stream(W(path), std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    const auto road = [](independent::Project& p, double z, double y) {
        auto& f = p.Create(independent::FirstFreeSlot(p.features), false);
        for (double x : {0., 60., 120.}) f.pts.push_back({x, z + (x == 60 ? 25 : 0), y, 0, p.nextId++});
        return f.elementId;
    };
    const auto choose = [](Choice c) { g_sourceClick = c; ProjectKey(0); };
    // What crew::Wire hands over once another player's design has arrived whole.
    const auto receive = [](uint64_t id, int who, const independent::Project& p, double width = 9) {
        crew::Shared s;
        s.player = who; s.site = crewpoints::SiteDigest(); s.settings = ProjectSettings(); s.settings.width = width; s.project = p;
        auto& peers = crewpoints::wire.peers;
        auto old = std::find_if(peers.begin(),peers.end(),[&](const auto& w){ return w.id == id; });
        auto& w = old == peers.end() ? peers.emplace_back() : *old;
        w.id = id; w.live = true;
        w.design = std::make_shared<const std::string>(crew::Pack(s));
        crewpoints::Receive(crewpoints::Player());
    };
    const auto width = [](uint32_t element) {
        for (const auto& b : g_bank) if (g_design.f[b.feature].elementId == element) return bank::SidesAt(b, 5, ElementWidth(b.area)).total;
        return 0.;
    };
    const double oldWidth = g_roadWidth;
    const bool oldCurves = g_curves;
    g_curves = true; g_roadWidth = 6;

    // The host's points stay with the save, solo or hosting.
    online = false; player = 0;
    load("crew_points");
    choose(Choice::Points);
    REQUIRE(g_independent && !crewpoints::projectGuest);
    independent::Project mine;
    std::string error;
    road(mine, 0, 10);
    REQUIRE(StoreProject(mine, error));
    g_editor.project = mine;
    const auto saved = g_projectPath;
    online = true; player = 0;
    ProjectKey(0);
    REQUIRE(g_independent && g_projectPath == saved && PrepareProjectMutation());
    load("crew_points");
    REQUIRE(g_saveSolo && g_attachedOnline && g_independent && independent::Encode(g_editor.project) == independent::Encode(mine));
    REQUIRE(NativeSlotReady() && !strcmp(g_lastNativeSlotCheck, "multiplayer"));   // host stake edits keep their old check
    mapview::MapEvent raise{mapview::MapEvent::SetHeight};
    raise.refs = {{0, 1}}; raise.y = 12;
    REQUIRE(ProjectEdit(raise) && g_editor.project.features[0].pts[0].y == 12 && read(saved) == g_projectBytes);
    auto hostBytes = read(saved);
    REQUIRE(TestCrewRehost() == 0 && read(saved) == hostBytes);
    {   // Drive the actual sender and a second wire with an existing host project.
        TestPeerLink server{1,1,1,{5}}, client{5,1,1,{1}};
        server.other=&client; client.other=&server;
        crew::Wire remote;
        syncsteam::hintPlayer=syncsteam::hints.player=0;
        syncsteam::hints.host=crewpoints::hostNow=crewpoints::link.host=crewpoints::link.self=1;
        crewpoints::siteNow=crewpoints::SiteDigest();
        uint64_t now=1, later=0; // later moves only the history clock forward
        auto exchange=[&] {
            for (int i=0;i<90;++i,now+=16) {
                crewpoints::Publish(0);
                crewpoints::wire.Tick(server,now);
                crewpoints::ProcessPointEdits(0,GetTickCount64()+later);
                remote.Tick(client,now,nullptr,nullptr,4);
            }
            return remote.peers.front().design;
        };
        REQUIRE(!exchange() && remote.peers.front().live);
        crewpoints::SetShareSeats(true);
        choose(Choice::Configured);
        crewpoints::SetShareProject(true);
        REQUIRE(!crewpoints::sharing && !exchange());
        choose(Choice::Points);
        REQUIRE(!exchange());
        auto toggle=[](const char* name,bool enabled) {
            mapview::MapEvent e{mapview::MapEvent::DesignSync};
            if (!strcmp(name,"points_edit"))
                for (const auto& p:crewpoints::SharingStatus().editors) e.editConnections.push_back(p.connection);
            e.name=name; e.area=enabled; MapEdit(e);
        };
        g_mapWantOwners=false;
        MapEdit(mapview::MapEvent{mapview::MapEvent::GroupOwners});
        REQUIRE(g_mapWantOwners && read(saved)==hostBytes);
        g_mapWantOwners=false;
        toggle("drivers",false);
        REQUIRE(!crewpoints::SharingStatus().drivers && !crewpoints::sharing);
        toggle("drivers",true);
        REQUIRE(crewpoints::SharingStatus().drivers && !crewpoints::sharing);
        // The host may have a named game save while the displayed project
        // is unlinked. Never attach it to an occupied save just to allow sharing.
        g_projectPath.clear();
        toggle("points_share",true);
        std::string log;
        LogCoopStakes(log);
        REQUIRE(!crewpoints::sharing && crewpoints::SharingStatus().needsSave && !exchange());
        REQUIRE(log.find("project=Unlinked draft ready_to_share=0")!=std::string::npos);
        g_projectPath=saved;
        toggle("points_edit",true);
        REQUIRE(!crewpoints::wire.AllowsEdits());
        toggle("points_share",true);
        auto bytes=exchange();
        crew::Shared copy;
        REQUIRE(bytes && crew::Unpack(*bytes,copy) && independent::Encode(copy.project)==hostBytes);
        // No Steam or game. A synthetic grid supplies the real site-bound check.
        std::vector<unsigned char> grid(dtg::g_gridOff+dtg::g_gridShift+0x100);
        const auto oldSite=std::exchange(g_site,uintptr_t(grid.data()));
        const auto oldGrid=std::exchange(dtg::g_grid,true);
        auto field=[&](size_t offset,auto v) { memcpy(grid.data()+dtg::g_gridOff+dtg::g_gridShift+offset,&v,sizeof v); };
        field(0x9C,512u); field(0xA0,512u); field(0xAC,1.f);
        using Change=crew::PointEdit;
        const auto depth=g_editor.undo.size();
        Change req{Change::Height,0,1,2,0,0,18};
        REQUIRE(!remote.RequestEdit(client,1,bytes,req));
        toggle("points_edit",true);
        REQUIRE(exchange()==bytes && remote.peers.front().Editable() && crewpoints::SharingStatus().edits);
        // A second player shares the same shape back. Use real map commands
        // and the frame flush, then apply that one wire request in the owner's editor.
        copy.player=4;
        remote.Publish(std::make_shared<const std::string>(crew::Pack(copy)));
        remote.AllowEdits(true);
        exchange();
        crewpoints::Receive(0);
        auto& sender=crewpoints::wire.peers.front();
        REQUIRE(sender.Editable() && g_design.f.size()==2);
        mapview::MapEvent lower{mapview::MapEvent::Heights};
        lower.refs={{g_design.f[1].area,g_design.f[1].pts[1].id}};
        lower.y=-.08;
        for (int i=0;i<5;++i) REQUIRE(!ProjectEdit(lower));
        const auto at=sender.steps.last;
        REQUIRE(at && read(saved)==hostBytes && g_editor.undo.size()==depth);
        crewpoints::FlushEditSteps(server,at+119);
        exchange();
        uint64_t from=0;
        Change combined;
        REQUIRE(!remote.TakeEdit(from,combined));
        crewpoints::FlushEditSteps(server,at+120);
        crewpoints::FlushEditSteps(server,at+140);
        exchange();
        REQUIRE(remote.TakeEdit(from,combined) && from==1 && combined.point==2 &&
                std::abs(combined.y-9.60)<1e-9 && !remote.TakeEdit(from,combined));
        // This fixture applies the request below. Answer it, or Undo here would rightly wait.
        remote.DeclineEdit(client,from);
        exchange();
        REQUIRE(!sender.steps.delta && read(saved)==hostBytes && g_editor.undo.size()==depth);
        REQUIRE(crewpoints::ApplyPointEdit(0,combined) && g_editor.undo.size()==depth+1);
        REQUIRE(std::abs(g_editor.project.features[0].pts[1].y-9.60)<1e-9 && read(saved)==g_projectBytes);
        REQUIRE(ProjectEdit(mapview::MapEvent{mapview::MapEvent::Undo}) && read(saved)==hostBytes);
        REQUIRE(!ProjectEdit(lower) && sender.steps.delta);
        crewpoints::FlushEditSteps(server,sender.steps.last+1500);
        exchange();
        REQUIRE(!sender.steps.delta && !remote.TakeEdit(from,combined));
        // The remote copy has the same stable IDs as our original road.
        // Translate its displayed IDs and exercise the real wire, host editor,
        // saved project, republished surface and Undo on this side.
        using E=mapview::MapEvent;
        const auto& shown=g_design.f[1];
        const mapview::StickRef a{shown.area,shown.pts[0].id}, b{shown.area,shown.pts[1].id};
        auto design=[&](const E& e) {
            Change edit;
            if (!crewpoints::PointRequest(e,4,edit) || !remote.RequestEdit(client,1,bytes,edit)) return false;
            const auto old=bytes;
            bytes=exchange();
            return bytes && bytes!=old && crew::Unpack(*bytes,copy) && read(saved)==independent::Encode(copy.project);
        };
        E width{E::WholeRoadWidth}; width.refs={a}; width.value="12";
        E nudge=width; nudge.value="6.25"; nudge.widthStep=.25;
        for (int i=0;i<4;++i) REQUIRE(!ProjectEdit(nudge));
        REQUIRE(sender.steps.Pending());
        crewpoints::FlushEditSteps(server,sender.steps.last+125);
        exchange();
        REQUIRE(remote.TakeEdit(from,combined) && combined.kind==Change::WholeRoadWidth &&
                combined.value==settings_spec::WidthValue(7) && !sender.steps.Pending());
        remote.DeclineEdit(client,from);
        exchange();
        const auto step=readout::WidthStepM();
        LaneWidthStep(1,0,1,true);
        LaneWidthStep(1,0,1,true);
        LaneWidthStep(1,0,1,false);
        REQUIRE(sender.steps.Pending());
        crewpoints::FlushEditSteps(server,sender.steps.last+125);
        exchange();
        REQUIRE(remote.TakeEdit(from,combined) && combined.kind==Change::SegmentSides &&
                std::abs(combined.x-(3+2*step))<1e-8 && std::abs(combined.z-(3+step))<1e-8);
        remote.DeclineEdit(client,from);
        exchange();
        REQUIRE(design(width));
        REQUIRE(bank::LegWidth(copy.project.widths,0,0,0,6)==12 && DefaultWidth(g_design.f[0])==12);
        width.kind=E::SegmentWidth; width.refs={a,b}; width.value="8";
        REQUIRE(design(width) && bank::LegWidth(copy.project.widths,0,1,2,6)==8);
        width.kind=E::SegmentSides; width.value.clear(); width.x=2; width.z=5;
        REQUIRE(design(width) && bank::LegSides(copy.project.widths,0,1,2,6)==bank::SeenSides(2,5));
        width.kind=E::SegmentTaper; width.x=4;
        REQUIRE(design(width) && stake::LegTaper(copy.project.features[0].tapers,1,2)==4);
        E crown{E::RoadCrown}; crown.refs={a}; crown.x=2.5; crown.slopePercent=true;
        REQUIRE(design(crown) && copy.project.features[0].crown==2.5);
        E fall{E::LegCrossfall}; fall.refs={a,b}; fall.x=3; fall.slopePercent=true; fall.fallMode=stake::FallMode::Left;
        REQUIRE(design(fall) && !copy.project.features[0].falls.empty());
        E height{E::Heights}; height.refs={a,b}; height.y=.5;
        REQUIRE(design(height) && copy.project.features[0].pts[0].y==12.5 && copy.project.features[0].pts[1].y==10.5);
        E stage{E::RoadStage}; stage.refs={a}; stage.rough=true;
        REQUIRE(design(stage) && copy.project.features[0].rough);
        E rename{E::NameColour}; rename.area=a.area; rename.elementId=5*crew::kIdSpan+1; rename.name="Crew ramp";
        REQUIRE(design(rename) && copy.project.features.front().name=="Crew ramp");
        REQUIRE(g_editor.undo.size()==depth+9);
        Change bad;
        REQUIRE(crewpoints::PointRequest(width,4,bad));
        bad.targets[1].id=3; // a nonadjacent pair
        REQUIRE(!crewpoints::ApplyPointEdit(0,bad));
        width.refs={a,{0,2}};
        REQUIRE(!crewpoints::PointRequest(width,4,bad));
        rename.kind=E::LockColour;
        REQUIRE(!crewpoints::PointRequest(rename,4,bad));
        rename.kind=E::ClearAll;
        REQUIRE(!crewpoints::PointRequest(rename,4,bad));
        REQUIRE(crewpoints::PointRequest(crown,4,bad));
        bad.x=900;
        REQUIRE(!crewpoints::ApplyPointEdit(0,bad));
        g_editor.project.locks.insert(1);
        bad.x=2;
        REQUIRE(!crewpoints::ApplyPointEdit(0,bad));
        g_editor.project.locks.clear();
        REQUIRE(g_editor.undo.size()==depth+9 && read(saved)==independent::Encode(copy.project));
        for (int i=0;i<9;++i) REQUIRE(ProjectEdit(E{E::Undo}));
        REQUIRE(g_editor.undo.size()==depth && read(saved)==hostBytes);
        puts("PASS shared road, leg, lane widths, taper, crown, crossfall, multi-height, stage, rename and owner Undo");
        // Start an explicit drawing in P4's free slot, then exercise the same
        // request on the owner's matching original. Replaying it must fail.
        bytes=exchange();
        E draw{E::PlantMany};
        draw.area=5*crew::kSlotSpan+1; draw.road=true;
        draw.pts={{10.,50.,10.},{40.,60.,10.}};
        REQUIRE(crewpoints::SharingStatus().newSlots.contains(draw.area));
        Change create;
        REQUIRE(crewpoints::PointRequest(draw,4,create) && create.kind==Change::NewElement);
        auto restored=g_editor.project;
        REQUIRE(design(draw) && copy.project.features.size()==2 && copy.project.features.back().pts.size()==2);
        REQUIRE(!crewpoints::ApplyPointEdit(0,create));
        g_map.pen.kind=1; g_map.pen.colour=draw.area; g_map.pen.draft=draw.pts;
        crewpoints::CancelPointGesture(4,&copy.project);
        REQUIRE(g_map.pen.colour==mapview::Pen::chooseAgain && g_map.pen.draft.size()==2);
        g_map.pen={};
        REQUIRE(ProjectEdit(E{E::Undo}));
        restored.nextElementId++; restored.nextId+=2;
        hostBytes=independent::Encode(restored);
        REQUIRE(read(saved)==hostBytes && !crewpoints::ApplyPointEdit(0,create));
        puts("PASS approved new drawing, owner Undo, occupied slot and stale drawing refusal");
        remote.Publish({});
        bytes=exchange();
        crewpoints::Receive(0);
        REQUIRE(g_design.f.size()==1 && g_editor.undo.size()==depth && read(saved)==hostBytes);
        puts("PASS five rapid shared height steps, one owner write and Undo, delayed frame expires");
        g_stake=0;
        REQUIRE(remote.RequestEdit(client,1,bytes,req));
        const auto changed=exchange();
        REQUIRE(changed && changed!=bytes && crew::Unpack(*changed,copy));
        REQUIRE(copy.project.features.front().pts[1].y==18 && read(saved)==independent::Encode(copy.project));
        REQUIRE(g_editor.undo.size()==depth+1 && g_stake==0);
        REQUIRE(ProjectEdit(mapview::MapEvent{mapview::MapEvent::Undo}) && read(saved)==hostBytes);
        bytes=exchange();
        REQUIRE(bytes && crew::Unpack(*bytes,copy) && independent::Encode(copy.project)==hostBytes);
        g_editor.project.locks.insert(1);
        REQUIRE(!crewpoints::ApplyPointEdit(0,req));
        g_editor.project.locks.clear();
        REQUIRE(!crewpoints::ApplyPointEdit(0,{Change::Delete,0,1,99}));
        REQUIRE(!crewpoints::ApplyPointEdit(0,{Change::Add,0,1,0,600,60,9}));
        REQUIRE(!crewpoints::ApplyPointEdit(0,{Change::Move,0,77,1,4,5,7}));
        REQUIRE(read(saved)==hostBytes && g_editor.undo.size()==depth);
        auto expected = g_editor.project;
        const auto firstNew = expected.nextId;
        auto submit = [&](Change command) {
            if (!remote.RequestEdit(client,1,bytes,command)) return false;
            const auto previous = bytes;
            bytes = exchange();
            return bytes && bytes!=previous && crew::Unpack(*bytes,copy) &&
                   read(saved)==independent::Encode(copy.project);
        };
        REQUIRE(submit({Change::Add,0,1,0,180,20,11}));
        const auto& points = copy.project.features.front().pts;
        REQUIRE(points.size()==4 && points.back().id==firstNew);
        REQUIRE(submit({Change::Move,0,1,firstNew,170,21,13}));
        REQUIRE(copy.project.features.front().pts.back().x==170 && copy.project.features.front().pts.back().y==13);
        REQUIRE(submit({Change::Insert,0,1,0,30,12.5,10}));
        REQUIRE(copy.project.features.front().pts.size()==5 && copy.project.features.front().pts[1].id==firstNew+1);
        REQUIRE(submit({Change::Delete,0,1,firstNew}));
        REQUIRE(copy.project.features.front().pts.size()==4 && copy.project.features.front().pts.back().id==3);
        for (int i=0;i<4;++i) REQUIRE(ProjectEdit(mapview::MapEvent{mapview::MapEvent::Undo}));
        expected.nextId+=2; // Undo restores geometry but never reuses allocated point IDs.
        hostBytes=independent::Encode(expected);
        bytes=exchange();
        REQUIRE(bytes && crew::Unpack(*bytes,copy) && independent::Encode(copy.project)==hostBytes);
        REQUIRE(read(saved)==hostBytes && g_editor.undo.size()==depth);
        puts("PASS remote add, move, insert and delete republished from owner file and undone with stable IDs");
        // Owner half. Another player may reverse only their own newest edit here.
        {
            using Reply=crew::Wire::Reply;
            uint64_t token=0;
            auto send=[&](Change c) {
                auto& them=remote.peers.front();
                them.TakeResults();
                if (!remote.RequestEdit(client,1,bytes,c,&token)) return Reply{};
                bytes=exchange();
                const auto got=remote.peers.front().TakeResults();
                return got.size()==1 && got[0].token==token ? got[0].reply : Reply{};
            };
            auto step=[](bool redo,uint64_t operation) {
                Change c; c.kind=redo ? Change::Redo : Change::Undo; c.operation=operation; return c;
            };
            auto points=[&] { return g_editor.project.features.front().pts.size(); };
            const E undo{E::Undo}, redo{E::Redo};
            const auto count=points();
            REQUIRE(send({Change::Add,0,1,0,180,20,11})==Reply::Accepted && points()==count+1);
            const auto op=token;
            const auto added=read(saved);
            REQUIRE(g_editor.undo.back().origin.operation==op && g_editor.undo.size()==depth+1);
            REQUIRE(send(step(false,op+1))==Reply::NotLatest && read(saved)==added); // not their request
            REQUIRE(crewpoints::ApplyPointHistory(0,step(false,op),crewpoints::wire.peers.front().Connection()+1)==Reply::NotLatest);
            g_typing=true;
            REQUIRE(send(step(false,op))==Reply::Declined && read(saved)==added);
            g_typing=false;
            g_editor.project.locks.insert(1);
            REQUIRE(send(step(false,op))==Reply::Declined && g_editor.undo.size()==depth+1);
            g_editor.project.locks.clear();
            bytes=exchange();
            REQUIRE(send(step(false,op))==Reply::Accepted && points()==count && g_editor.undo.size()==depth);
            REQUIRE(read(saved)==independent::Encode(g_editor.project) && crew::Unpack(*bytes,copy) &&
                    copy.project.features.front().pts.size()==count);
            // Their withdrawn edit is not the owner's to restore.
            const auto undone=read(saved);
            REQUIRE(!crewpoints::HistoryLabel(true) && !ProjectEdit(redo) && read(saved)==undone &&
                    !strcmp(g_hud.msg,l10n::UiCrewHistoryTheirs.text[0]));
            REQUIRE(send(step(true,op))==Reply::Accepted && read(saved)==added);
            REQUIRE(send(step(true,op))==Reply::NotLatest && read(saved)==added);
            // Owner work on top stops Undo. Once the owner reverses it, the edit is newest again.
            raise.refs={{0,1}}; raise.y=14;
            REQUIRE(ProjectEdit(raise));
            const auto owners=read(saved);
            bytes=exchange();
            REQUIRE(send(step(false,op))==Reply::NotLatest && read(saved)==owners);
            REQUIRE(ProjectEdit(undo) && read(saved)==added);
            bytes=exchange();
            REQUIRE(send(step(false,op))==Reply::Accepted && send(step(true,op))==Reply::Accepted && read(saved)==added);
            // The owner may still reverse it, and that decision stands.
            REQUIRE(ProjectEdit(undo) && !strcmp(g_hud.msg,l10n::UiCrewHistoryOwner.text[0]) && points()==count);
            bytes=exchange();
            REQUIRE(send(step(true,op))==Reply::NotLatest && points()==count);
            REQUIRE(ProjectEdit(redo) && read(saved)==added);
            bytes=exchange();
            // The same player after a reconnect is a different author.
            remote.Disconnect();
            exchange();
            REQUIRE(remote.peers.front().live && !remote.peers.front().Editable());
            crewpoints::wire.AllowEdits(true);
            bytes=exchange();
            REQUIRE(remote.peers.front().Editable() && send(step(false,op))==Reply::NotLatest && read(saved)==added);
            REQUIRE(ProjectEdit(undo) && g_editor.undo.size()==depth);
            g_editor.redo.clear();
            hostBytes=read(saved);
            bytes=exchange();
            puts("PASS owner reverses a peer's own newest edit only, with owner work, locks, replay and reconnect refused");
        }
        // Sender half. This PC moves its own point, then adds one to player 4's road.
        {
            using Reply=crew::Wire::Reply;
            const E undo{E::Undo}, redo{E::Redo};
            const auto start=crewpoints::shared.undo.size()+crewpoints::shared.redo.size();
            REQUIRE(!start && g_editor.undo.size()==depth);
            auto theirs=copy;
            auto publish=[&] { remote.Publish(std::make_shared<const std::string>(crew::Pack(theirs))); };
            auto settle=[&] { exchange(); crewpoints::Receive(0); };
            auto join=[&] { publish(); settle(); remote.AllowEdits(true); settle(); };
            theirs.player=4;
            join();
            E add{E::Add}; add.area=5*crew::kSlotSpan; add.road=true; add.x=200; add.z=30; add.y=12;
            auto ask=[&] { return crewpoints::RequestPointEdit(server,4,add,GetTickCount64()+later); };
            Change got;
            auto take=[&] { exchange(); return remote.TakeEdit(from,got); };
            // The owner's project really changes before each acceptance.
            auto answer=[&](Reply reply) {
                if (reply==Reply::Accepted) {
                    auto& pts=theirs.project.features.front().pts;
                    if (got.kind==Change::Undo) pts.pop_back();
                    else pts.push_back({200.+10*pts.size(),30,12,0,got.kind==Change::Redo ? theirs.project.nextId-1 : theirs.project.nextId++});
                    publish();
                }
                remote.AnswerEdit(client,1,reply);
                settle();
            };
            auto says=[](const l10n::Message& m) { return !strcmp(g_hud.msg,m.text[0]); };
            auto press=[&](bool forward) { return crewpoints::SharedHistory(server,forward,GetTickCount64()+later); };
            E move{E::Move,0,4,5}; move.y=12;
            const auto before=read(saved);
            REQUIRE(ProjectEdit(move));
            const auto moved=read(saved);
            REQUIRE(moved!=before && ask() && crewpoints::shared.undo.size()==1);
            // Waiting. The reported bug reversed the older local move here.
            REQUIRE(!ProjectEdit(undo) && says(l10n::UiCrewHistoryWait) && read(saved)==moved);
            REQUIRE(take() && got.kind==Change::Add);
            answer(Reply::Accepted);
            const auto op=crewpoints::shared.undo.back().operation;
            REQUIRE(!strcmp(crewpoints::HistoryLabel(false),"Shared edit") && !crewpoints::HistoryLabel(true));
            REQUIRE(press(false) && take() && got.kind==Change::Undo && got.operation==op);
            REQUIRE(read(saved)==moved && press(false) && says(l10n::UiCrewHistoryWait) && press(true));
            answer(Reply::Accepted);
            REQUIRE(says(l10n::UiCrewHistoryUndone) && read(saved)==moved && crewpoints::shared.undo.empty());
            REQUIRE(!press(false) && ProjectEdit(undo) && read(saved)==before);
            // Redo runs in the opposite order.
            REQUIRE(!press(true) && ProjectEdit(redo) && read(saved)==moved);
            REQUIRE(press(true) && take() && got.kind==Change::Redo && got.operation==op);
            answer(Reply::Accepted);
            REQUIRE(says(l10n::UiCrewHistoryRedone) && crewpoints::shared.undo.size()==1 && read(saved)==moved);
            puts("PASS local move then shared add, undone and redone in order with an in-flight wait");

            // The owner changed something since. Explain, keep the local move, and skip only on request.
            REQUIRE(press(false) && take());
            answer(Reply::NotLatest);
            REQUIRE(says(l10n::UiCrewHistoryChanged) && read(saved)==moved && crewpoints::shared.undo.size()==1);
            REQUIRE(!ProjectEdit(undo) && says(l10n::UiCrewHistoryChanged) && read(saved)==moved); // repeated key
            crewpoints::skip.from=0;
            REQUIRE(!ProjectEdit(undo) && says(l10n::UiCrewHistorySkipped) && read(saved)==moved &&
                    crewpoints::shared.undo.empty());
            REQUIRE(ProjectEdit(undo) && read(saved)==before);
            // A refused edit leaves no step and keeps Redo. An accepted one replaces Redo.
            REQUIRE(ask() && take());
            answer(Reply::Declined);
            REQUIRE(crewpoints::shared.undo.empty() && g_editor.redo.size()==1);
            REQUIRE(ask() && take());
            answer(Reply::Accepted);
            REQUIRE(g_editor.redo.empty() && crewpoints::shared.undo.size()==1);
            // Withdrawn permission, then a fresh grant on the same connection.
            remote.AllowEdits(false);
            settle();
            REQUIRE(press(false) && says(l10n::UiCrewHistoryLost) && !take() && read(saved)==before);
            remote.AllowEdits(true);
            settle();
            crewpoints::skip.until=0;
            REQUIRE(press(false) && take() && got.kind==Change::Undo);
            answer(Reply::Declined);
            REQUIRE(says(l10n::UiCrewHistoryDeclined) && crewpoints::shared.undo.size()==1);
            crewpoints::skip={};
            // Their newer edit to my project must not hide my own newest step.
            bytes=exchange();
            REQUIRE(remote.RequestEdit(client,1,bytes,{Change::Height,0,1,2,0,0,19}));
            settle();
            REQUIRE(g_editor.undo.back().origin.operation && g_editor.undo.size()==depth+1);
            REQUIRE(crewpoints::NextHistory(false)==crewpoints::NextStep::Shared);
            REQUIRE(press(false) && take() && got.kind==Change::Undo);
            answer(Reply::Accepted);
            const auto peers=read(saved);
            REQUIRE(says(l10n::UiCrewHistoryUndone) && g_editor.undo.size()==depth+1);
            REQUIRE(!press(false) && ProjectEdit(undo) && says(l10n::UiCrewHistoryOwner) && read(saved)!=peers);
            g_editor.redo.clear();
            crewpoints::shared={};
            {   // The owner's PC stays connected and never answers. Simulated clock.
                constexpr auto wait=crew::History::kWait;
                const auto start=read(saved);
                REQUIRE(ProjectEdit(move));
                const auto mine=read(saved);
                REQUIRE(ask() && press(false) && says(l10n::UiCrewHistoryWait));
                const auto slow=crewpoints::shared.undo.back().operation;
                later=wait+1000;
                settle();
                REQUIRE(says(l10n::UiCrewHistoryTimeout) && crewpoints::shared.undo.size()==1 && read(saved)==mine);
                for (int i=0;i<2;++i) REQUIRE(press(false) && says(l10n::UiCrewHistoryNoAnswer)); // a repeated key cannot skip
                REQUIRE(!strcmp(crewpoints::HistoryLabel(false),"Shared edit") && read(saved)==mine);
                // Nothing was sent again. The answer then arrives between the offer and the second press.
                Change extra;
                REQUIRE(take() && got.kind==Change::Add && !remote.TakeEdit(from,extra));
                answer(Reply::Accepted);
                later+=1000;
                REQUIRE(press(false) && take() && got.kind==Change::Undo && got.operation==slow);
                // That Undo goes unanswered too. Neither direction may pass it in silence.
                later+=wait+1000;
                settle();
                REQUIRE(says(l10n::UiCrewHistoryTimeout) && press(true) && says(l10n::UiCrewHistoryNoAnswer));
                later+=1000;
                REQUIRE(press(false) && says(l10n::UiCrewHistoryNoAnswer) && crewpoints::shared.undo.size()==1);
                later+=1000;
                REQUIRE(press(false) && says(l10n::UiCrewHistorySkippedUnknown) && crewpoints::shared.undo.empty() && read(saved)==mine);
                answer(Reply::Accepted);
                REQUIRE(says(l10n::UiCrewHistoryLate) && crewpoints::shared.undo.empty() && crewpoints::shared.redo.empty() &&
                        read(saved)==mine);
                REQUIRE(!press(false) && ProjectEdit(undo) && read(saved)==start);
                g_editor.redo.clear();
                // An accepted edit whose project never finishes arriving, then one that does.
                for (bool arrives : {false,true}) {
                    crewpoints::updateWait={};
                    REQUIRE(ask() && take());
                    answer(Reply::Accepted);
                    auto& step=crewpoints::shared.undo.back();
                    const auto version=std::exchange(step.version,UINT64_MAX);
                    REQUIRE(press(false) && says(l10n::UiCrewHistoryWait));
                    later+=wait+1;
                    settle();
                    REQUIRE(press(false) && says(l10n::UiCrewHistoryBehind) && crewpoints::shared.undo.size()==1);
                    if (arrives) crewpoints::updateWait.version=step.version=version;
                    settle();
                    later+=1000;
                    REQUIRE(press(false) && read(saved)==start);
                    if (!arrives) { REQUIRE(says(l10n::UiCrewHistorySkipped) && crewpoints::shared.undo.empty() && !take()); continue; }
                    REQUIRE(take() && got.kind==Change::Undo);
                    answer(Reply::Accepted);
                    REQUIRE(says(l10n::UiCrewHistoryUndone) && crewpoints::shared.undo.empty());
                }
                // Redo is in flight when we edit locally. Its timeout must never
                // send a second request, even though the local edit ended Redo.
                REQUIRE(press(true) && take() && got.kind==Change::Redo);
                REQUIRE(ProjectEdit(move));
                later+=wait+1;
                settle();
                REQUIRE(press(true) && says(l10n::UiCrewHistoryNoAnswer));
                REQUIRE(!take() && read(saved)==mine);
                answer(Reply::Accepted);
                REQUIRE(says(l10n::UiCrewHistoryRedone) && crewpoints::shared.redo.empty());
                REQUIRE(!press(false) && ProjectEdit(undo) && read(saved)==start);
                g_editor.redo.clear();
                crewpoints::shared={};
                // Undo limit 1. A refused shared edit must not cost the local step. An accepted one replaces it.
                const auto kept=g_editor.undo;
                const auto cap=g_undo.Cap();
                SetHistoryLimit(1);
                REQUIRE(ProjectEdit(move) && ask() && g_editor.undo.size()==1 && take());
                answer(Reply::Declined);
                REQUIRE(says(l10n::UiCrewDeclined) && crewpoints::shared.undo.empty() && g_editor.undo.size()==1);
                REQUIRE(!press(false) && ProjectEdit(undo) && read(saved)==start);
                REQUIRE(ProjectEdit(redo) && ask() && take() && g_editor.undo.size()==1);
                answer(Reply::Accepted);
                REQUIRE(g_editor.undo.empty() && crewpoints::shared.undo.size()==1);
                // A newer local step crosses the Undo of that edit. The refusal drops only the old step.
                E back{E::Move,0,0,0}; back.y=12;
                REQUIRE(press(false) && take() && got.kind==Change::Undo && ProjectEdit(back));
                REQUIRE(g_editor.undo.size()==1 && crewpoints::shared.undo.size()==1);
                answer(Reply::Declined);
                REQUIRE(says(l10n::UiCrewDeclined) && g_editor.undo.size()==1 && crewpoints::shared.undo.empty());
                REQUIRE(crewpoints::NextHistory(false)==crewpoints::NextStep::Mine && read(saved)==start);
                SetHistoryLimit(double(cap));
                g_editor.undo=kept;
                g_editor.redo.clear();
                crewpoints::shared={}; crewpoints::skip={}; crewpoints::updateWait={};
                later=0;
                puts("PASS shared history limit, bounded waits, late answers and skips without retries or passed steps");
            }
            // Combined height steps keep the place of their first step.
            REQUIRE(ProjectEdit(move));
            const auto kept=read(saved);
            E nudgeUp{E::Heights}; nudgeUp.refs={{5*crew::kSlotSpan,5*crew::kIdSpan+1}}; nudgeUp.y=.08;
            REQUIRE(!ProjectEdit(nudgeUp) && !ProjectEdit(undo) && says(l10n::UiCrewHistoryWait) && read(saved)==kept);
            crewpoints::FlushEditSteps(server,crewpoints::wire.peers.front().steps.last+125);
            REQUIRE(crewpoints::shared.undo.size()==1 && take() && got.kind==Change::Height);
            remote.AnswerEdit(client,1,Reply::Accepted);
            settle();
            // A reconnect ends that author. The older local step stays put until the skip.
            remote.Disconnect();
            settle();
            join();
            REQUIRE(!ProjectEdit(undo) && says(l10n::UiCrewHistoryLost) && read(saved)==kept);
            crewpoints::skip.from=0;
            REQUIRE(!ProjectEdit(undo) && says(l10n::UiCrewHistorySkipped) && read(saved)==kept);
            // An earlier beta never confirms and cannot reverse. Say so, without waiting forever.
            remote.Disconnect();
            auto earlier=[&] {
                for (int i=0;i<90;++i,now+=16) {
                    std::erase_if(server.inbox,[](const auto& m) { return m.size()>4 && m[4]>=9; });
                    crewpoints::wire.Tick(server,now);
                    crewpoints::ProcessPointEdits(0,GetTickCount64()+later);
                    remote.Tick(client,now,nullptr,nullptr,4);
                }
                crewpoints::Receive(0);
            };
            earlier();
            remote.AllowEdits(true);
            earlier();
            REQUIRE(ask());
            earlier();
            REQUIRE(remote.TakeEdit(from,got));
            remote.AnswerEdit(client,1,Reply::Accepted);
            earlier();
            REQUIRE(!ProjectEdit(undo) && says(l10n::UiCrewHistoryOld) && read(saved)==kept);
            crewpoints::skip={};
            crewpoints::shared={};
            REQUIRE(ProjectEdit(undo) && g_editor.undo.size()==depth);
            g_editor.redo.clear();
            remote.Publish({});
            crewpoints::wire.AllowEdits(true);
            bytes=exchange();
            crewpoints::Receive(0);
            hostBytes=read(saved);
            REQUIRE(g_design.f.size()==1);
            puts("PASS shared Undo refusals, skip, withdrawn grant, reconnect, earlier beta and crossed edits keep local history");
        }
        g_site=oldSite; dtg::g_grid=oldGrid;
        choose(Choice::Configured);
        REQUIRE(exchange()==bytes && !remote.peers.front().Editable() && !crewpoints::wire.AllowsEdits());
        puts("PASS shared edit consent, owner save and Undo, bounds, locks, stale targets and permission withdrawal");
        crewpoints::SetShareProject(false);
        REQUIRE(!exchange() && crewpoints::shareSeats && read(saved)==hostBytes);
        choose(Choice::Points);
        crewpoints::SetShareProject(true);
        REQUIRE(exchange());
        syncsteam::hints.Line("net: hosting on Steam as 1");
        REQUIRE(!exchange() && !crewpoints::sharing);
        crewpoints::SetShareProject(true);
        REQUIRE(exchange());
        g_projectPath+=".other";
        REQUIRE(!exchange() && !crewpoints::sharing);
        g_projectPath=saved;
        crewpoints::SetShareProject(true);
        REQUIRE(exchange());
        crewpoints::Disconnect();
        REQUIRE(!exchange() && !crewpoints::sharing && read(saved)==hostBytes);
        crewpoints::Reset();
        syncsteam::hints={}; syncsteam::hintPlayer=-1;
        puts("PASS project sharing private by default, explicit publish, withdrawal, rehost, path and disconnect");
    }

    {   // The host keeps an independent copy of one element player 2 shares. Real wire, menu events, editor and save file.
        using E=mapview::MapEvent;
        TestPeerLink server{1,1,1,{5}}, client{5,1,1,{1}};
        server.other=&client; client.other=&server;
        crew::Wire guest;
        syncsteam::hintPlayer=syncsteam::hints.player=0;
        syncsteam::hints.host=crewpoints::hostNow=crewpoints::link.host=crewpoints::link.self=1;
        crewpoints::siteNow=crewpoints::SiteDigest();
        std::vector<unsigned char> grid(dtg::g_gridOff+dtg::g_gridShift+0x100);
        const auto oldSite=std::exchange(g_site,uintptr_t(grid.data()));
        const auto oldGrid=std::exchange(dtg::g_grid,true);
        auto field=[&](size_t offset,auto v) { memcpy(grid.data()+dtg::g_gridOff+dtg::g_gridShift+offset,&v,sizeof v); };
        field(0x9C,512u); field(0xA0,512u); field(0xAC,1.f);
        const bool wasOpen=std::exchange(g_mapOpen,true), wasEdit=std::exchange(g_map.edit,true);
        independent::Project theirs;
        const auto first=road(theirs,100,20);
        theirs.features[0].crown=2; theirs.features[0].name="Haul";
        bank::SetLegWidth(theirs.widths,0,1,2,bank::Sides(3,8));
        auto& yard=theirs.Create(1,true);
        for (auto [x,z] : {std::pair{0.,200.},{30.,200.},{30.,230.},{0.,230.}}) yard.pts.push_back({x,z,15,0,theirs.nextId++});
        const auto pad=yard.elementId;
        auto& spur=theirs.Create(2,false);
        spur.pts={{0,300,10,0,theirs.nextId},{40,300,10,0,theirs.nextId+1},{80,300,10,0,theirs.nextId+2}};
        const auto through=spur.pts[1].id;
        theirs.nextId+=3;
        const auto joined=spur.elementId;
        auto& branch=theirs.Create(3,false);
        branch.pts={{40,300,10,0,theirs.nextId},{40,345,8,0,theirs.nextId+1}};
        theirs.forks.push_back({through,theirs.nextId});
        theirs.nextId+=2;
        auto publish=[&] {
            crew::Shared s{2,crewpoints::SiteDigest(),ProjectSettings(),stake::g_padMaxEdge,theirs};
            s.settings.width=9;
            auto text=crew::Pack(s);
            REQUIRE(!text.empty());
            guest.Publish(std::make_shared<const std::string>(std::move(text)));
            return 0;
        };
        uint64_t now=1;
        auto exchange=[&] {
            for (int i=0;i<90;++i,now+=16) {
                crewpoints::wire.Tick(server,now,nullptr,nullptr,0);
                guest.Tick(client,now,nullptr,nullptr,2);
            }
            crewpoints::Receive(0);
        };
        const auto slot=[&](uint32_t element) {
            for (const auto& f:g_design.f) if (f.elementId==3*crew::kIdSpan+element) return f.area;
            return -1;
        };
        const auto send=[&](E::Kind kind,uint32_t element) {
            E e{kind}; e.elementId=3*crew::kIdSpan+element;
            e.area=3*crew::kSlotSpan;
            for (const auto& f:theirs.features) if (f.elementId==element) e.area+=f.area;
            Say("-");
            MapEdit(e);
        };
        const auto said=[](const l10n::Message& m) { return !strcmp(g_hud.msg,m.text[0]); };
        const auto depth=g_editor.undo.size();
        const auto untouched=[&] {
            return read(saved)==hostBytes && independent::Encode(g_editor.project)==hostBytes && g_editor.undo.size()==depth;
        };
        REQUIRE(publish()==0);
        exchange();
        REQUIRE(slot(first)>=0 && slot(pad)>=0 && slot(joined)>=0 && crewpoints::CanAdopt());
        // Shared is not permission. The guest allows edits first.
        send(E::PreviewAdoptElement,first);
        REQUIRE(said(l10n::UiCrewAdoptGrant) && !crewpoints::adoption && !g_map.adoptElement);
        send(E::AdoptElement,first);
        REQUIRE(said(l10n::UiCrewAdoptStale) && untouched());
        guest.AllowEdits(true);
        exchange();
        REQUIRE(!crewpoints::AdoptBlock(slot(first)));
        const auto ask=[&](uint32_t element) {
            send(E::PreviewAdoptElement,element);
            crewpoints::CheckAdoption();
            return crewpoints::adoption && g_map.adoptElement==3*crew::kIdSpan+element;
        };
        const auto refused=[&](uint32_t element) {
            send(E::AdoptElement,element);
            return said(l10n::UiCrewAdoptStale) && !crewpoints::adoption && !g_map.adoptElement && untouched();
        };
        // The prompt alone changes nothing. Cancel, a closed map, View and a different element all end it.
        REQUIRE(ask(first) && untouched());
        g_map.adoptElement=0;
        crewpoints::CheckAdoption();
        REQUIRE(!crewpoints::adoption && refused(first));
        REQUIRE(ask(first) && refused(pad));
        REQUIRE(ask(first));
        g_mapOpen=false;
        send(E::AdoptElement,first);
        g_mapOpen=true;
        REQUIRE(!crewpoints::adoption && untouched());
        REQUIRE(ask(first));
        g_map.edit=false;
        send(E::AdoptElement,first);
        g_map.edit=true;
        REQUIRE(untouched());
        // A fitted junction would be lost.
        REQUIRE(!ask(joined) && said(l10n::UiCrewAdoptJoined) && untouched());
        // The owner edits, revokes, renews consent, or withdraws before Confirm.
        REQUIRE(ask(first));
        theirs.features[0].pts[1].y+=1;
        REQUIRE(publish()==0);
        exchange();
        REQUIRE(refused(first));
        REQUIRE(ask(first));
        guest.AllowEdits(false); exchange();
        REQUIRE(crewpoints::AdoptBlock(slot(first)) && refused(first));
        guest.AllowEdits(true); exchange();
        REQUIRE(ask(first));
        guest.AllowEdits(false); exchange();
        guest.AllowEdits(true); exchange();
        REQUIRE(refused(first));
        REQUIRE(ask(first));
        guest.Publish({}); exchange();
        crewpoints::CheckAdoption();
        REQUIRE(said(l10n::UiCrewAdoptStale) && !g_map.adoptElement && slot(first)<0 && refused(first));
        REQUIRE(publish()==0);
        exchange();
        // Only the host is offered this, and only for the project they were shown.
        REQUIRE(ask(first));
        player=2;
        REQUIRE(!crewpoints::CanAdopt() && refused(first));
        player=0;
        REQUIRE(ask(first));
        g_projectPath+=".other";
        REQUIRE(refused(first));
        g_projectPath=saved;
        // A save that cannot be written leaves the project and history alone.
        REQUIRE(ask(first));
        { std::ofstream out(W(saved),std::ios::binary); out << hostBytes << "X"; }
        send(E::AdoptElement,first);
        REQUIRE(!said(l10n::UiCrewAdoptDone) && read(saved)==hostBytes+"X" && g_editor.undo.size()==depth &&
                independent::Encode(g_editor.project)==hostBytes);
        { std::ofstream out(W(saved),std::ios::binary); out << hostBytes; }

        // Confirmed: one save, one history step, my next IDs, the guest's geometry and 9 m default.
        const auto source=crewpoints::peers.front().bytes;
        const auto sourceText=*source;
        const auto nextElement=g_editor.project.nextElementId, nextPoint=g_editor.project.nextId;
        // A copy is a new local edit. Keep a previous shared Redo through preview
        // and cancellation, then discard it only after the host's copy is saved.
        REQUIRE(crewpoints::shared.redo.empty());
        crewpoints::shared.redo.push_back({crewpoints::peers.front().connection,1,independent::HistoryStamp()});
        REQUIRE(ask(first) && crewpoints::NextHistory(true)==crewpoints::NextStep::Shared);
        crewpoints::EndAdoption();
        REQUIRE(untouched() && crewpoints::shared.redo.size()==1);
        REQUIRE(ask(first));
        send(E::AdoptElement,first);
        REQUIRE(said(l10n::UiCrewAdoptDone) && !crewpoints::adoption && g_editor.undo.size()==depth+1);
        REQUIRE(crewpoints::shared.redo.empty() && crewpoints::NextHistory(false)==crewpoints::NextStep::Mine);
        REQUIRE(read(saved)==independent::Encode(g_editor.project) && g_editor.project.features.size()==2);
        {
            const auto& mineNow=g_editor.project;
            const auto &f=mineNow.features.back(), &from=theirs.features[0];
            REQUIRE(f.elementId==nextElement && f.pts.front().id==nextPoint && !crew::Foreign(f.elementId) && f.area<crew::kSlotSpan);
            REQUIRE(f.name=="Haul" && f.crown==2 && f.pts.size()==from.pts.size());
            for (size_t i=0;i<f.pts.size();++i)
                REQUIRE(f.pts[i].x==from.pts[i].x && f.pts[i].z==from.pts[i].z && f.pts[i].y==from.pts[i].y);
            REQUIRE(bank::LegSides(mineNow.widths,f.area,f.pts[0].id,f.pts[1].id,0)==bank::Sides(3,8));
            REQUIRE(independent::At(g_design,g_stake).id==nextPoint);
            RefreshGeometry();
            const bank::Surface *copy=nullptr, *original=nullptr;
            for (const auto& b:g_bank) {
                if (g_design.f[b.feature].elementId==nextElement) copy=&b;
                if (g_design.f[b.feature].elementId==3*crew::kIdSpan+first) original=&b;
            }
            REQUIRE(copy && original && crew::SameFit(*copy,*original) && bank::SidesAt(*copy,copy->total,0).total==9);
        }
        // Nothing went to the guest. Their shared bytes and permission are as before.
        exchange();
        uint64_t from=0;
        crew::PointEdit request;
        REQUIRE(!guest.TakeEdit(from,request) && crewpoints::peers.front().bytes==source && *source==sourceText);
        send(E::AdoptElement,first);
        REQUIRE(said(l10n::UiCrewAdoptStale) && g_editor.undo.size()==depth+1);
        const auto kept=read(saved);
        REQUIRE(ProjectEdit(E{E::Undo}) && g_editor.project.features.size()==1 && g_editor.undo.size()==depth);
        {   // Everything is back except the ID counters, which never rewind.
            auto back=g_editor.project;
            back.nextElementId=nextElement; back.nextId=nextPoint;
            REQUIRE(independent::Encode(back)==hostBytes && read(saved)==independent::Encode(g_editor.project));
        }
        REQUIRE(ProjectEdit(E{E::Redo}) && read(saved)==kept);
        // A pad follows the same path.
        REQUIRE(ask(pad));
        send(E::AdoptElement,pad);
        REQUIRE(said(l10n::UiCrewAdoptDone) && g_editor.project.features.size()==3 && g_editor.project.features.back().pad);
        REQUIRE(ProjectEdit(E{E::Undo}) && g_editor.project.features.size()==2);
        // The guest leaves. My copy stays, in view and in the save after a reload.
        crewpoints::Disconnect();
        REQUIRE(slot(first)<0 && g_design.f.size()==2 && g_editor.project.features.size()==2);
        hostBytes=read(saved);
        g_site=oldSite; dtg::g_grid=oldGrid;
        g_mapOpen=wasOpen; g_map.edit=wasEdit;
        crewpoints::Reset();
        syncsteam::hints={}; syncsteam::hintPlayer=-1;
        load("crew_points");
        REQUIRE(g_independent && g_projectPath==saved && read(saved)==hostBytes && independent::Encode(g_editor.project)==hostBytes);
        REQUIRE(g_editor.project.features.size()==2 && g_editor.project.features[1].name=="Haul");
        puts("PASS host copies one shared element with consent, fresh IDs, Undo, reload and guest disconnect, and refuses stale prompts");
    }

    // Player 2 joins a host. Their points go in a file of their own, never with a save.
    player = 2;
    load("crew_points");
    REQUIRE(!g_independent && !g_projectLoaded && !g_saveSolo);
    choose(Choice::Points);
    REQUIRE(!g_independent);                                    // the host is not identified yet
    FixtureJoin(2);
    choose(Choice::Points);
    REQUIRE(g_independent && crewpoints::projectGuest && g_editor.project.features.empty());
    REQUIRE(g_projectPath.find("\\guest\\") != std::string::npos && g_projectPath.find("76561190000000001") == std::string::npos);
    mapview::MapEvent add{mapview::MapEvent::Add};
    add.area = 0; add.road = true; add.x = 5; add.z = -60; add.y = 8;
    REQUIRE(ProjectEdit(add) && g_editor.project.features.size() == 1);
    const auto guestFile = g_projectPath, guestBytes = read(guestFile);
    REQUIRE(guestBytes == g_projectBytes && read(saved) == hostBytes);

    // Player 4 shares a road and a pad. The host has no S&D and sends nothing.
    crewpoints::siteNow = crewpoints::SiteDigest();
    independent::Project four;
    const auto theirs = road(four, 200, 20);
    auto& pad = four.Create(1, true);
    for (auto [x, z] : {std::pair{0., 300.}, {30., 300.}, {30., 330.}, {0., 330.}}) pad.pts.push_back({x, z, 15, 0, four.nextId++});
    receive(400, 4, four);
    const uint32_t shared = 5 * crew::kIdSpan + theirs;
    REQUIRE(crewpoints::merged && g_design.f.size() == 3 && g_design.f[1].elementId == shared);
    {   // The map sends indices for drag/delete, stable references for heights, slots for Place.
        using E=mapview::MapEvent;
        const auto& f=g_design.f[1];
        crew::PointEdit t;
        E gesture{E::Move,1,2,199};
        REQUIRE(crewpoints::EditOwner(gesture)==4 && crewpoints::PointRequest(gesture,4,t));
        REQUIRE(t.kind==crew::PointEdit::Move && t.element==theirs && t.point==1 && t.y==20);
        gesture.kind=E::Delete;
        REQUIRE(crewpoints::PointRequest(gesture,4,t) && t.kind==crew::PointEdit::Delete);
        E raisePeer{E::Heights}; raisePeer.refs={{f.area,f.pts[1].id}}; raisePeer.y=.5;
        REQUIRE(crewpoints::PointRequest(raisePeer,4,t) && t.point==2 && t.y==20.5);
        E history{E::Undo}; history.refs=raisePeer.refs;
        REQUIRE(crewpoints::EditOwner(history)==-1);
        history.kind=E::Redo;
        REQUIRE(crewpoints::EditOwner(history)==-1);
        raisePeer.refs.push_back({0,1});
        REQUIRE(!crewpoints::PointRequest(raisePeer,4,t));
        E place{E::Add,1,31,205,11};
        REQUIRE(crewpoints::EditOwner(place)==4 && crewpoints::PointRequest(place,4,t) && !t.point);
        place.area=f.area; place.stake=0; place.value="insert";
        REQUIRE(crewpoints::PointRequest(place,4,t) && t.kind==crew::PointEdit::Insert);
        REQUIRE(!crewpoints::PointRequest(place,0,t));
        E insert{E::PlantMany}; insert.area=f.area; insert.road=true;
        insert.value="insert"; insert.pts={{42,207,13}};
        REQUIRE(crewpoints::PointRequest(insert,4,t) && t.kind==crew::PointEdit::Insert &&
                t.x==42 && t.z==207 && t.y==13);
        insert.pts.push_back({51,209,15});
        REQUIRE(!crewpoints::PointRequest(insert,4,t));
        E offset{E::MoveMany}; offset.refs={{f.area,f.pts[0].id}}; offset.x=2; offset.z=3;
        REQUIRE(crewpoints::PointRequest(offset,4,t) && t.kind==crew::PointEdit::Move &&
                t.point==1 && t.x==2 && t.z==203 && t.y==20);
        REQUIRE(!ProjectEdit(gesture) && read(guestFile)==guestBytes); // permission is off
    }
    REQUIRE(g_design.f[1].Code() == "P4:R01" && g_design.f[2].Code() == "P4:P02" && g_editor.project.features.size() == 1);
    RefreshGeometry();
    REQUIRE(std::abs(width(shared) - 9) < 1e-6);                // the owner's 9 m default, not my 6 m
    // The other player's pad is a separate read-only target. Only its own geometry matters.
    g_stake = independent::Index(g_design, {g_design.f[2].area, g_design.f[2].pts[0].id});
    RefreshGeometry();
    REQUIRE(SelectedTrackingTarget().error.empty() && !SelectedTrackingTarget().road);
    const auto sharedPad = SelectedTrackingTarget().Snapshot();
    REQUIRE(sharedPad.directPad && sharedPad.directPad->top.pts.front().y == 15 && SameStakeSurface(sharedPad));
    raise.refs = {{g_design.f[2].area, g_design.f[2].pts[0].id}};
    REQUIRE(!ProjectEdit(raise) && read(guestFile) == guestBytes);
    four.features[0].pts[0].y += 1;
    g_map.addColour=g_design.f[1].area;
    g_map.placeStick=true;
    g_fpTarget={g_design.f[1].area,g_design.f[1].pts.front().id};
    g_fpHold.down=true;
    receive(400, 4, four);
    REQUIRE(g_map.placeStick && g_map.addColour==g_design.f[1].area && !g_fpHold.down && g_fpHold.dismissed);
    g_map.placeStick=false;
    g_map.addColour=mapview::kAddSel;
    RefreshGeometry();
    REQUIRE(SameStakeSurface(sharedPad));
    four.features[1].pts[0].y += 1;
    receive(400, 4, four);
    RefreshGeometry();
    REQUIRE(!SameStakeSurface(sharedPad));
    // Selecting the road is enough to track it. Editing it is refused and writes nothing.
    g_stake = independent::Index(g_design, {g_design.f[1].area, g_design.f[1].pts[1].id});
    RefreshGeometry();
    REQUIRE(SelectedTrackingTarget().error.empty() && SelectedTrackingTarget().road && TrackingElement() == shared);
    REQUIRE(SelectedTrackingTarget().Snapshot().road.halfWidth == 4.5);
    // Ctrl+T finds it under the blade by its owner's 9 m width, 4 m off the centreline, and names the owner.
    {
        trial::Edge under{};
        under.x = 12.31; under.z = 209.46; under.y = 21; under.dx = .923f; under.dz = .385f; under.width = 2;
        const auto keep = g_stake;
        g_stake = kNoStake;
        const auto pick = PickTrackingTarget(under);
        REQUIRE(pick.state == TrackingPick::State::Found && pick.feature == 1 && !pick.selected);
        REQUIRE(TrackingName(1).starts_with("P4:R01") && TrackingName(0) == g_design.f[0].Code());
        SelectTrackingTarget(pick.feature, under);
        REQUIRE(TrackingElement() == shared);
        g_stake = keep;
    }
    raise.refs = {{g_design.f[1].area, g_design.f[1].pts[1].id}};
    REQUIRE(!ProjectEdit(raise) && read(guestFile) == guestBytes);
    mapview::MapEvent gone{mapview::MapEvent::Clear};
    gone.area = -1; gone.elementId = shared;
    REQUIRE(!ProjectEdit(gone) && read(guestFile) == guestBytes);
    // My own edits keep their road in view and never copy it into my file. Undo leaves it selected.
    add.x = 45;
    REQUIRE(ProjectEdit(add) && g_editor.project.features[0].pts.size() == 2 && TrackingElement() == 1);
    for (const auto& f : g_design.f) if (f.elementId == shared) g_stake = independent::Index(g_design, {f.area, f.pts[1].id});
    REQUIRE(ProjectEdit(mapview::MapEvent{mapview::MapEvent::Undo}) && TrackingElement() == shared);
    REQUIRE(read(guestFile).find("P4") == std::string::npos && g_design.f.size() == g_editor.project.features.size() + 2);

    // Tracking: only a change to the tracked road matters, whoever makes one and wherever it lands in the list.
    RefreshGeometry();
    auto run = SelectedTrackingTarget().Snapshot();
    g_trackingElement = TrackingElement();
    auto source = SurfaceSource(run.Area());
    independent::Project three;
    road(three, 500, 30);
    receive(300, 3, three);
    RefreshGeometry();
    REQUIRE(g_design.f[TrackedFeature(run)].elementId == shared && TrackedFeature(run) == run.Feature() + 1);
    REQUIRE(TrackingElement() == shared && SurfaceSource(run.Area()) == source && SameStakeSurface(run));
    // Host toasts outlive a quick reply. Only the map should describe a pending update.
    const bool wasOpen = std::exchange(g_mapOpen, false);
    crewpoints::PointEditSent(4);
    REQUIRE(!strcmp(g_hud.msg, "Edit sent."));
    g_mapOpen = true;
    // A request still waits through unchanged frames and updates from a different owner.
    crewpoints::PointEditSent(4);
    crewpoints::Receive(crewpoints::Player());
    receive(300, 3, three);
    REQUIRE(g_hud.msgUntil > GetTickCount64() && !strcmp(g_hud.msg, l10n::UiCrewSent.text[0]));
    const auto other = SurfaceSource(4 * crew::kSlotSpan);
    road(four, 700, 5);
    receive(400, 4, four);
    REQUIRE(!g_hud.msgUntil);
    RefreshGeometry();
    REQUIRE(SurfaceSource(run.Area()) != source && SameStakeSurface(run) && SurfaceSource(4 * crew::kSlotSpan) == other);
    // Peer widths and tapers follow remapped point IDs. A changed target requires a new tracking selection.
    bank::SetLegWidth(four.widths,0,2,3,12);
    crewpoints::PointEditSent(4);
    Say("Edit declined. Check the latest project, locks and sharing.");
    receive(400, 4, four);
    REQUIRE(g_hud.msgUntil > GetTickCount64() && strstr(g_hud.msg, "declined"));
    g_mapOpen = wasOpen;
    RefreshGeometry();
    REQUIRE(!SameStakeSurface(run));
    run = SelectedTrackingTarget().Snapshot();
    stake::SetTaper(four.features[0].tapers,2,3,12.192);
    receive(400, 4, four);
    RefreshGeometry();
    REQUIRE(!SameStakeSurface(run) && TrackingElement() == shared);
    run = SelectedTrackingTarget().Snapshot();
    const auto& shown = g_design.f[TrackedFeature(run)];
    REQUIRE(stake::LegTaper(shown.tapers,shown.pts[1].id,shown.pts[2].id) == 12.192);
    mapview::MapEvent editTaper{mapview::MapEvent::SegmentTaper};
    editTaper.refs = {{shown.area,shown.pts[1].id},{shown.area,shown.pts[2].id}};
    editTaper.x = 2;
    // The intervening local Add/Undo retains the new ID high-water mark.
    const auto beforeTaper = read(guestFile);
    REQUIRE(beforeTaper == independent::Encode(g_editor.project) && g_editor.project.nextId == 3);
    REQUIRE(crewpoints::EditOwner(editTaper) == 4);
    REQUIRE(!ProjectEdit(editTaper));
    REQUIRE(read(guestFile) == beforeTaper && read(saved) == hostBytes);
    REQUIRE(stake::LegTaper(shown.tapers,shown.pts[1].id,shown.pts[2].id) == 12.192);
    four.features[0].pts[1].y = 21;
    receive(400, 4, four);
    RefreshGeometry();
    REQUIRE(!SameStakeSurface(run));

    // Two players' roads meet end to end. Tracking spans them at each owner's width and stops if either road changes.
    {
        const auto single = [](independent::Project& p, std::initializer_list<stake::P> pts) {
            auto& f = p.Create(independent::FirstFreeSlot(p.features), false);
            for (auto q : pts) { q.id = p.nextId++; f.pts.push_back(q); }
        };
        independent::Project left, right;
        single(left, {{0, 1600, 10}, {60, 1600, 10}});
        single(right, {{120, 1600, 10}, {60, 1600, 10}});
        receive(600, 6, left);
        receive(500, 5, right, 12);
        RefreshGeometry();
        const auto first = ElementFeature(7 * crew::kIdSpan + 1), second = ElementFeature(6 * crew::kIdSpan + 1);
        REQUIRE(first != SIZE_MAX && second != SIZE_MAX);
        const auto span = [&] {
            auto joined = ProjectRun(*ProjectRoad(first));
            ConnectTrackingRoads(joined, 2);
            return joined;
        };
        const auto joined = span();
        REQUIRE(joined.chain && joined.chain->parts.size() == 2 && SameTrackingChain(joined));
        const auto& other = joined.chain->parts[1];
        REQUIRE(joined.chain->parts[0].road.halfWidth == 4.5 && other.road.halfWidth == 6);
        REQUIRE(other.road.feature == second && other.element == g_design.f[second].elementId);
        // A player listed earlier adds a road. Both roads move in the list and stay tracked.
        road(three, 1800, 5);
        receive(300, 3, three);
        RefreshGeometry();
        REQUIRE(ElementFeature(other.element) == second + 1 && SameTrackingChain(joined));
        right.features[0].pts[0].y += 1;
        receive(500, 5, right, 12);
        RefreshGeometry();
        REQUIRE(!SameTrackingChain(joined));
        right.features[0].pts[0].y -= 1;
        receive(500, 5, right, 14);
        RefreshGeometry();
        REQUIRE(!SameTrackingChain(joined));
        std::erase_if(crewpoints::wire.peers, [](const auto& p) { return p.id == 500; });
        crewpoints::Receive(crewpoints::Player());
        RefreshGeometry();
        REQUIRE(ElementFeature(other.element) == SIZE_MAX && !SameTrackingChain(joined));
    }

    // A road joined to a pad, and one joined to another road, follow the same rule. So does a dig plan on either.
    for (bool fork : {false, true}) {
        independent::Project six;
        const auto add = [&](std::initializer_list<stake::P> pts, bool isPad) -> stake::Feature& {
            auto& f = six.Create(independent::FirstFreeSlot(six.features), isPad);
            for (auto p : pts) { p.id = six.nextId++; f.pts.push_back(p); }
            return f;
        };
        if (fork) {
            add({{-40, 1000, 10}, {0, 1000, 10}, {40, 1000, 10}}, false);
            add({{0, 1000, 10}, {0, 1045, 6}}, false);
            six.forks.push_back({2, 4});
        } else {
            add({{0, 1000, 10}, {60, 1000, 10}}, false);
            add({{60, 990, 10}, {80, 990, 10}, {80, 1010, 10}, {60, 1010, 10}}, true);
            six.pads.push_back({2, 2});
        }
        receive(600, 6, six);
        RefreshGeometry();
        const uint32_t joined = 7 * crew::kIdSpan + 1;
        const auto pick = [&] { for (const auto& f : g_design.f) if (f.elementId == joined) g_stake = independent::Index(g_design, {f.area, f.pts[0].id}); };
        pick();
        REQUIRE(SelectedTrackingTarget().error.empty() && SelectedTrackingTarget().road);
        const auto tied = SelectedTrackingTarget().Snapshot();
        REQUIRE((fork ? bool(tied.fork) : bool(tied.pad)) && SameStakeSurface(tied));
        g_pass = {};
        g_pass.source = std::make_shared<trial::Run>(tied);
        g_pass.element = joined; g_pass.revision = g_geomRev; g_pass.scan.done = true;
        REQUIRE(g_pass.Ready() && g_pass.plan.FromOffset(.5, 1));
        // Its owner adds an unrelated road, and a player listed earlier adds one too.
        road(six, 1200, 5);
        receive(600, 6, six);
        road(three, 1400, 5);
        receive(300, 3, three);
        RefreshGeometry(); pick();
        REQUIRE(!g_pass.Current());
        KeepPassPlan();
        REQUIRE(g_pass.Ready() && g_pass.plan.Offset() == 1 && g_pass.source->road.feature != tied.road.feature);
        REQUIRE(g_pass.Matches(SelectedTrackingTarget().feature) && g_design.f[g_pass.source->road.feature].elementId == joined);
        REQUIRE(SelectedTrackingTarget().error.empty() && SameStakeSurface(tied));
        // The far side of the join moves: the plan and the tracked surface are both out of date.
        for (auto& p : six.features[1].pts) if (!fork || p.id == 5) p.y -= .5;
        receive(600, 6, six);
        RefreshGeometry(); pick();
        KeepPassPlan();
        REQUIRE(!g_pass.Current());
        g_pass = {};
        REQUIRE(!SameStakeSurface(tied));
        std::erase_if(crewpoints::wire.peers, [](const auto& p) { return p.id == 600; });
        crewpoints::Receive(crewpoints::Player());
        RefreshGeometry();
        for (const auto& f : g_design.f) if (f.elementId == shared) g_stake = independent::Index(g_design, {f.area, f.pts[1].id});
    }

    // Wrong map, my own number, someone posing as the host, and damaged bytes are all left out.
    const auto before = g_design.f.size();
    receive(500, 0, three); receive(501, 2, three);
    REQUIRE(g_design.f.size() == before);
    crewpoints::wire.peers.push_back({});
    crewpoints::wire.peers.back().id = 502;
    crewpoints::wire.peers.back().design = std::make_shared<const std::string>("SDCREW 1 5 nonsense");
    crewpoints::Receive(2);
    REQUIRE(g_design.f.size() == before);

    // Baking someone's road: checked again after the switch to Game stakes, with its owner's settings.
    {
        const auto area = g_design.f[TrackedFeature(run)].area;
        REQUIRE(crewpoints::PeerOf(area) && ElementSettings(area).width == 9);
        const bool from = g_fromSticks; g_fromSticks = true;
        choose(Choice::Configured);
        REQUIRE(!g_independent && !crewpoints::merged && !crewpoints::PeerOf(area));
        {
            const crewpoints::Scope scope;
            REQUIRE(crewpoints::merged && ElementSettings(area).width == 9 && ShownProject().features.size() > g_editor.project.features.size());
        }
        REQUIRE(!crewpoints::merged);
        g_fromSticks = from;
    }
    // Even identical geometry cannot transfer an active selection or preview to a replacement player.
    choose(Choice::Points);
    REQUIRE(g_independent && crewpoints::merged);
    const auto fi4 = ElementFeature(shared);
    REQUIRE(fi4 != SIZE_MAX);
    auto ref4 = independent::At(g_design,independent::Index(g_design,{g_design.f[fi4].area,g_design.f[fi4].pts.front().id}));
    g_stake = independent::Index(g_design,ref4);
    g_map.multi = {ref4};
    g_map.gameBake.emplace(mapview::MapEvent::PlantMany);
    g_map.gameBake->elementId = shared;
    for (auto& p : crewpoints::wire.peers) if (p.id==400) p.live=false;
    receive(401,4,four);
    REQUIRE(ElementFeature(shared)!=SIZE_MAX && g_stake==kNoStake && g_map.multi.empty() && !g_map.gameBake);
    receive(402,4,four);
    REQUIRE(ElementFeature(shared)==SIZE_MAX); // two live accounts claiming one slot
    receive(402,5,four);
    REQUIRE(ElementFeature(shared)!=SIZE_MAX && ElementFeature(6*crew::kIdSpan+theirs)!=SIZE_MAX);
    g_mapOpen = true;
    crewpoints::PointEditSent(4);
    crewpoints::Disconnect();
    g_mapOpen = wasOpen;
    REQUIRE(!g_hud.msgUntil);
    puts("PASS point edit banner follows its owner, preserves a decline and clears on disconnect");
    REQUIRE(!crewpoints::merged && ElementFeature(shared)==SIZE_MAX && read(saved)==hostBytes);
    receive(400,4,four);
    // Losing the number leaves the view, and it returns with the number.
    REQUIRE(g_independent && crewpoints::merged);
    player = -1;
    ProjectKey(0);
    REQUIRE(!g_independent && g_restorePoints && !PrepareProjectMutation());
    player = 2;
    ProjectKey(0);
    REQUIRE(g_independent && crewpoints::projectGuest);
    // Leaving the session never turns a guest's file into the save's project.
    online = false;
    ProjectKey(0);
    REQUIRE(!g_independent);
    crewpoints::Poll(1000);
    REQUIRE(crewpoints::peers.empty());
    const auto kept = read(guestFile);
    load("crew_points");
    REQUIRE(!crewpoints::projectGuest && g_projectPath == saved && read(saved) == hostBytes && read(guestFile) == kept);
    // Back with the same host: the guest's points are still there. Another host starts empty.
    online = true; player = 5;
    load("crew_points");
    FixtureJoin(5);
    choose(Choice::Points);
    REQUIRE(g_independent && g_projectPath == guestFile && independent::Encode(g_editor.project) == kept);
    REQUIRE(crewpoints::RoleMatches());
    crewpoints::siteNow = crewpoints::SiteDigest();
    crewpoints::hostNow = syncsteam::hints.host;
    receive(400, 4, four);
    REQUIRE(!crewpoints::peers.empty());
    crewpoints::guestSession.emplace();
    crewpoints::SetShareSeats(true);
    g_map.gameBake.emplace(mapview::MapEvent::PlantMany);
    ++syncsteam::hints.guestJoin;
    crewpoints::nextHints = 2000;
    crewpoints::Poll(1000);
    REQUIRE(!g_map.gameBake && crewpoints::peers.empty() && crewpoints::RoleMatches());
    REQUIRE(!crewpoints::shareSeats && crewpoints::drivers==driver_seats::Roster{});
    receive(400, 4, four);
    FixtureJoin(5,78,76561190000000002ull);
    REQUIRE(!PrepareProjectMutation() && !crewpoints::RoleMatches());
    crewpoints::nextHints = 2000;
    crewpoints::Poll(1000);
    REQUIRE(crewpoints::peers.empty() && crewpoints::wire.peers.empty() && !crewpoints::RoleMatches());
    ProjectKey(0);
    REQUIRE(!g_independent);
    choose(Choice::Points);
    REQUIRE(g_independent && g_projectPath != guestFile && g_editor.project.features.empty() && read(guestFile) == kept);
    // New guest project, real point editor and persistence. No actual session.
    mapview::MapEvent red,blue;
    const DtMap site{512,512,0,0,.25f,0,0,128,128};
    auto ground=[](float,float,float* y){*y=30;return true;};
    const auto layout=paired::Layout(site,false,ground,red);
    REQUIRE(layout && paired::Layout(site,true,ground,blue)==layout);
    REQUIRE(red.pts[0].x==52 && red.pts[0].z==52 && blue.pts[1].x==76 && blue.pts[1].z==76);
    const DtMap hill{512,1056,0,-384,.25f,0,-96,128,168};
    auto slope=[](float x,float z,float* y) {
        *y=z<-20 ? (x<72?8.064f:8.265f) : (x<72?7.098f:6.743f);
        return true;
    };
    const auto hillKey=paired::Layout(hill,false,slope,red);
    REQUIRE(hillKey && hillKey!=layout && paired::Layout(hill,true,slope,blue)==hillKey);
    REQUIRE(red.pts[0].x==60 && red.pts[0].z==-38 && blue.pts[1].x==84 && blue.pts[1].z==-14);
    REQUIRE(paired::Separate(red,blue,20) && paired::Blank(g_editor.project));
    REQUIRE(ProjectEdit(blue) && !paired::Blank(g_editor.project));
    REQUIRE(paired::SeedRoad(g_editor.project));
    const double mid=(blue.pts[0].y+blue.pts[1].y)*.5;
    REQUIRE(paired::Edit(paired::Insert,mid) && !paired::Edit(paired::Insert,mid));
    REQUIRE(paired::Edit(paired::Raise,mid) && std::abs(g_editor.project.features[0].pts[1].y-mid-.02)<1e-6);
    REQUIRE(paired::Edit(paired::Restore,mid) && std::abs(g_editor.project.features[0].pts[1].y-mid)<1e-6);
    REQUIRE(read(guestFile)==kept && read(saved)==hostBytes);
    // Bake a fresh host road through the ordinary editor into simulated game buffers.
    choose(Choice::Configured);
    online=false; player=0; load("paired_empty"); choose(Choice::Points);
    online=true;
    REQUIRE(ProjectEdit(red) && paired::Edit(paired::Insert,(red.pts[0].y+red.pts[1].y)*.5));
    choose(Choice::Configured);
    REQUIRE(!g_independent && g_projectLoaded);
    {
        Area groups[kGameAreas]{};
        stake::Stick pool[8][64]{};
        for (int i=0;i<8;i++) groups[i]={1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+64)};
        splitAreas=groups; g_areas=uintptr_t(groups); gfn::g_edit=FixtureSplitEdit;
        *reinterpret_cast<float*>(g_areas+0x448)=.5f;
        *reinterpret_cast<float*>(g_areas+0x42c)=.02f;
        const bool wasOpen=g_mapOpen, wasSticks=g_fromSticks;
        g_live=g_fromSticks=g_mapOpen=true;
        guest_edit::Copy live;
        REQUIRE(live.Read() && paired::NoStakes(live));
        mapview::MapEvent plan;
        REQUIRE(paired::Plan(g_editor.project.features[0].elementId,plan));
        REQUIRE(paired::PlantPad(plan,0) && live.Read() && !paired::NoStakes(live));
        // Sloped design heights fall between the game's 2 cm planting steps.
        REQUIRE(std::any_of(plan.pts.begin(),plan.pts.end(),[](auto p){return std::abs(p.y-dtools::NativeMark(p.y))>.001;}));
        REQUIRE(paired::MatchesPad(live.groups[0],plan));
        REQUIRE(!paired::PlantPad(plan,0));
        live.groups[0].points[0].mark+=.02f;
        REQUIRE(!paired::MatchesPad(live.groups[0],plan));
        g_live=false; g_mapOpen=wasOpen; g_fromSticks=wasSticks;
        g_areas=0; splitAreas=nullptr; gfn::g_edit=nullptr;
        puts("PASS paired test from blank site, host pad, occupied colour and changed height");
    }
    choose(Choice::Configured);
    syncsteam::hints = {}; syncsteam::hintPlayer = -1;
    online = false; player = 0;
    // Drive the same Arm/Tick/Stop path as the solo button. Only the game
    // grid, clock deadlines and native stake storage are synthetic.
    {
        const auto oldSite=g_site;
        const auto oldGround=dtg::g_ground;
        const bool oldGrid=dtg::g_grid, wasSticks=g_fromSticks;
        const auto oldApi=ml;
        MLApi local=*ml;
        local.game_id="fixture";
        local.loader_version="fixture";
        ml=&local;
        std::vector<unsigned char> terrain(dtg::g_gridOff+dtg::g_gridShift+0x200);
        g_site=uintptr_t(terrain.data());
        auto grid=g_site+dtg::g_gridOff+dtg::g_gridShift;
        *reinterpret_cast<uint32_t*>(grid+0x9c)=512;
        *reinterpret_cast<uint32_t*>(grid+0xa0)=1056;
        *reinterpret_cast<int32_t*>(grid+0xc0)=-384;
        *reinterpret_cast<float*>(grid+0xac)=.25f;
        dtg::g_ground=[](uintptr_t,float x,float){return x<72?8.064f:8.265f;};
        dtg::g_grid=true;
        Area groups[kGameAreas]{};
        stake::Stick pool[8][64]{};
        auto start=[&](const char* name) {
            load(name);
            choose(Choice::Points);
            g_fromSticks=g_mapOpen=g_map.edit=true;
            for (int i=0;i<8;i++) groups[i]={1,1,uintptr_t(pool[i]),uintptr_t(pool[i]),uintptr_t(pool[i]+64)};
            splitAreas=groups; g_areas=uintptr_t(groups); gfn::g_edit=FixtureSplitEdit;
            *reinterpret_cast<float*>(g_areas+0x448)=.5f;
            *reinterpret_cast<float*>(g_areas+0x42c)=.02f;
        };
        auto finish=[&](const char* reason) {
            const auto path=OutputRoot()+"\\evidence\\"+paired::run->filename;
            paired::Stop(reason);
            const auto log=read(path);
            std::filesystem::remove(W(path)); // keep the recorder fixture independent
            return log;
        };
        start("solo_cancel");
        paired::Arm(false);
        REQUIRE(!paired::run);
        online=true;
        paired::Arm(true);
        REQUIRE(!paired::run);
        online=false;
        {
            auto previous=ImGui::GetCurrentContext();
            auto ctx=ImGui::CreateContext();
            ImGui::SetCurrentContext(ctx);
            ImGui::GetIO().IniFilename=nullptr;
            ImGui::GetIO().DisplaySize={1280,720};
            ImGui::GetIO().BackendFlags|=ImGuiBackendFlags_RendererHasTextures;
            paired::open=true;
            auto render=[&](ImGuiID activate=0) {
                if (activate) ImGui::ActivateItemByID(activate);
                ImGui::NewFrame();
                ImGui::LogToBuffer();
                paired::Frame(true,false,g_site);
                std::string text=GImGui->LogBuffer.c_str();
                ImGui::LogFinish();
                ImGui::Render();
                return text;
            };
            render();
            auto text=render();
            auto panel=ImGui::FindWindowByName("S&D | Road test");
            auto shows=[&](const char* label){return text.find(label)!=std::string::npos;};
            REQUIRE(panel && shows("SOLO / RED") && shows("Solo Rehearsal") && !shows("Arm paired test"));
            render(panel->GetID("Solo Rehearsal"));
            if (!paired::run) printf("solo arm: %s\n",paired::status.c_str());
            REQUIRE(paired::run && !paired::run->pair.me.bake && paired::run->pair.me.due);
            const auto path=OutputRoot()+"\\evidence\\"+paired::run->filename;
            REQUIRE(render().find("Stop test")!=std::string::npos);
            render(panel->GetID("Stop test"));
            REQUIRE(!paired::run && read(path).find("Stopped locally")!=std::string::npos);
            std::filesystem::remove(W(path));
            online=true;
            text=render();
            REQUIRE(shows("HOST / RED") && shows("Arm paired test") && !shows("Solo Rehearsal"));
            REQUIRE(shows("Share my project this session") && !crewpoints::sharing);
            render(panel->GetID("Arm paired test"));
            REQUIRE(!paired::run && !crewpoints::sharing);
            syncsteam::hintPlayer=syncsteam::hints.player=0;
            syncsteam::hints.host=crewpoints::hostNow=crewpoints::link.host=crewpoints::link.self=1;
            crewpoints::siteNow=crewpoints::SiteDigest();
            render(panel->GetID("Share my project this session"));
            REQUIRE(crewpoints::sharing && !paired::run && !paired::bake && !crewpoints::shareSeats);
            render(panel->GetID("Share my project this session"));
            REQUIRE(!crewpoints::sharing);
            crewpoints::Reset();
            syncsteam::hints={}; syncsteam::hintPlayer=-1;
            REQUIRE(shows("Share driver labels this session") && !crewpoints::shareSeats);
            render(panel->GetID("Share driver labels this session"));
            REQUIRE(crewpoints::shareSeats && !paired::run && !paired::bake);
            render(panel->GetID("Share driver labels this session"));
            REQUIRE(!crewpoints::shareSeats && !paired::run && !paired::bake);
            online=false;
            paired::open=false;
            ImGui::DestroyContext(ctx);
            ImGui::SetCurrentContext(previous);
        }
        REQUIRE(paired::Blank(g_editor.project));
        paired::Arm(true);
        REQUIRE(paired::run);
        online=true;
        REQUIRE(paired::run->Tick(GetTickCount64()));
        online=false;
        finish("Session changed");
        REQUIRE(paired::Blank(g_editor.project));
        paired::bake=true;
        paired::Arm(true);
        REQUIRE(paired::run);
        g_lockedColours|=1;
        REQUIRE(paired::run->Tick(GetTickCount64()));
        g_lockedColours&=~1u;
        finish("Locked");
        REQUIRE(paired::Blank(g_editor.project) && !paired::bake);
        paired::Arm(true);
        REQUIRE(paired::run);
        pool[4][0]={20,20,5,5,0,1};
        groups[4].next=2; groups[4].e+=sizeof(stake::Stick);
        auto occupied=paired::run->Tick(GetTickCount64());
        REQUIRE(occupied && strstr(occupied,"stakes present") && paired::Blank(g_editor.project));
        finish(occupied);
        REQUIRE(groups[4].e==groups[4].b+sizeof(stake::Stick));
        for (bool bake:{false,true}) {
            start(bake?"solo_bake":"solo_road");
            paired::bake=bake;
            paired::Arm(true);
            REQUIRE(paired::run && paired::run->solo && paired::run->filename.starts_with("solo-"));
            auto& r=*paired::run;
            auto now=r.start;
            const char* reason=nullptr;
            for (int i=0;i<9 && !reason;i++) {
                if (g_sourceClick!=Choice::None) {
                    ProjectKey(0);
                    REQUIRE(!g_independent && LiveSticks(&g_design,&g_liveSig));
                    g_live=true;
                }
                reason=r.Tick(now+=250);
                if (reason) break;
                REQUIRE(r.pair.me.due && !r.peer && !r.pair.heard);
                r.pair.me.due=paired::UTC();
                reason=r.Tick(now+=250);
                if (r.pair.me.phase==paired::Raise || r.pair.me.phase==paired::Restore)
                    REQUIRE(std::abs(g_editor.project.features[0].pts[1].y-r.height-
                        (r.pair.me.phase==paired::Raise?.02:0))<1e-6);
            }
            if (reason && strcmp(reason,"Completed")) printf("solo %s: %s\n",paired::Label(r.pair.me.phase),reason);
            REQUIRE(reason && !strcmp(reason,"Completed"));
            REQUIRE(g_editor.project.features.size()==1 && g_editor.project.features[0].pts.size()==3);
            REQUIRE(read(g_projectPath)==g_projectBytes);
            guest_edit::Copy live;
            REQUIRE(live.Read() && paired::NoStakes(live)!=bake);
            if (bake) REQUIRE(paired::MatchesPad(live.groups[0],r.pads[0]) && live.groups[1].points.empty());
            auto log=finish(reason);
            REQUIRE(log.find("\"mode\":\"solo\"")!=std::string::npos && log.find("Completed")!=std::string::npos);
            REQUIRE((log.find("pad verified")!=std::string::npos)==bake);
            REQUIRE(!paired::bake && !guest_edit::run);
            choose(Choice::Points);
            g_map.edit=true;
            paired::Arm(true);
            REQUIRE(!paired::run);  // never reuse existing project
        }
        g_site=oldSite; dtg::g_ground=oldGround; dtg::g_grid=oldGrid; ml=oldApi;
        g_live=false; g_mapOpen=false; g_fromSticks=wasSticks;
        g_areas=0; splitAreas=nullptr; gfn::g_edit=nullptr;
        paired::status.clear();
        puts("PASS solo rehearsal, local log, cancellation, session switch, locks, saved road and optional verified Red pad");
    }
    load("crew_points");
    choose(Choice::Configured);
    g_curves = oldCurves; g_roadWidth = oldWidth;
    puts("PASS S&D points in a session: host and guest files, shared roads, owner widths, tracking identity, refusals and leaving");
    return 0;
}
