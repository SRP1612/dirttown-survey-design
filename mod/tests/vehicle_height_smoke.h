// Called by the offline smoke host after its public image checks.
#pragma once
namespace vehicle_height_smoke {
static trial::Edge pose;
static bool ReadEdge(uintptr_t,trial::Edge* edge) { *edge=pose;return true; }
static int Run() {
    using namespace contour;
    std::vector<uint8_t> site(0x11c00),machine(0x2100),def(0x1200),bodies(0xd00);
    std::array<uintptr_t,90> table{};
    auto put=[](auto& buf,size_t offset,auto value){memcpy(buf.data()+offset,&value,sizeof value);};
    table[dtg::g_b->poseSlot/8]=uintptr_t(ReadEdge);
    put(machine,0,table.data());
    put(machine,0x1d70,def.data());put(machine,0x1d80,bodies.data());
    put(def,dtg::g_b->bodyIndex,12);put(bodies,0xc28,1.f);
    machine[0xca4+dtg::g_machShift]=2;
    pose={100,10.10,200,0,0,0,1,0,4.9f};
    put(bodies,0xc60,100.);put(bodies,0xc68,10.);put(bodies,0xc70,200.);
    auto road=trial::Surface(trial::Alignment(trial::Road(pose,90,10)));
    auto run=std::make_shared<trial::Run>(trial::Run{uintptr_t(site.data()),uintptr_t(machine.data()),road});
    run->project=true;
    contour::Session s(run,Driver::Script,GetTickCount64(),Mode::Elevation,pose.width,Boom::Boom);
    s.directKey="boom";s.edgeBody=12;
    s.direct.response={{.35,.04,.01},{.32,.05,.01}};
    CHECK(vehicle_geometry::Check(run->machine,12,pose));
    CHECK(!vehicle_geometry::Check(run->machine,5,pose));
    auto step=[&] {
        s.Tick();
        return DirectLever(s,"boom",0);
    };
    pose.y=11;
    for (int n=0;n<15;++n) CHECK(step()==0 && s.stopped==Stop::None);
    pose.y=10.10;
    for (unsigned n=1;n<kSettleSteps;++n) CHECK(step()==0);
    const auto lower=step();
    CHECK(lower<0 && lower>=-vehicle_response::testInput && s.HasSample());
    CHECK(DirectLever(s,"boom",0)==lower && s.liftReads==1);
    pose.z=200+road.halfWidth-1;put(bodies,0xc70,pose.z);
    CHECK(step()==0 && s.coverage==Coverage::None && s.stopped==Stop::None);
    pose.z=220;put(bodies,0xc70,220.);
    CHECK(step()==0 && s.coverage==Coverage::None);
    pose.z=200;put(bodies,0xc70,200.);
    pose.y=9.95;
    for (unsigned n=1;n<kSettleSteps;++n) CHECK(step()==0);
    CHECK(step()>0);
    CHECK(DirectLever(s,"stick",.5)==.5 && s.stopped==Stop::Manual);
    contour::Session side(run,Driver::Script,GetTickCount64(),Mode::Elevation,pose.width,Boom::Boom);
    side.directKey="boom";side.edgeBody=12;side.direct.response=s.direct.response;
    pose.z+=2.4;
    CHECK(DirectLever(side,"boom",0)==0 && side.stopped==Stop::Pose);
    puts("PASS tested boom height, capture window, road loss, recovery, manual release and side contact rejection");
    return 0;
}
} // namespace vehicle_height_smoke
