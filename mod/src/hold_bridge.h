// Machines whose own Hold Grade already moves the bucket, blade or bowl: the stock wheel loaders, mods that
// declare a grade servo and mods whose script follows grade:error(). Works for host and guest, because the
// game only lets a player switch hold on in the machine their own PC simulates. S&D turns that hold on and answers the
// one height question the game asks for it each tick, so the machine follows the S&D surface instead of its
// stakes. S&D sends no lever, ram or script value here. Included by contour_control.h inside namespace contour.
// Static read of 8bc760ee0dcf:
//   11BB566  a machine that holds and is not level reads its edge, then calls D2B4C0 at 11BE8AC
//   D2B4C0   (site, colour, x, z, &height, &slope x, &slope z). No answer: the game releases the hold itself
//   A colour above 7 never has an answer, so a hold S&D leaves behind ends on the next tick.

using HoldQuery = bool (*)(uintptr_t,int,float,float,float*,float*,float*);
inline HoldQuery holdQuery=nullptr;

struct HoldFields {
    static constexpr uint32_t on=0x5BC, height=0x5C0, level=0x5C4, keptLevel=0x5C5, colour=0x5C8,
        slopeX=0x5D0, slopeZ=0x5D4, offset=0x5D8;
};
template<class T> inline bool SetHold(uintptr_t m,uint32_t at,T v) {
    __try { *reinterpret_cast<T*>(m+at+dtg::g_machShift)=v; return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline bool BridgeLayout() {
    if (dtg::Staging()) {
        static const bool known=trial::Supported() && grade_vehicle::MountLayout() &&
            grade_vehicle::VerifiedToggle() &&
            dtg::Is(0x10A7BB7,"80beec05000000") && dtg::Is(0x10A7BC0,"80bef405000000") &&      // held and not level
            dtg::Is(0x10A9AD7,"8b96f8050000") && dtg::Is(0x10A9B15,"84c00f85cce0ffff") &&      // colour in, answer out
            dtg::Is(0x10A9B1D,"c686ec05000000") && dtg::Is(0xC48A94,"31c083fa07775c") &&       // no answer: released
            dtg::Is(0xC4969A,"c7830806000000000000") && dtg::Is(0xC49716,"668993f4050000");    // level hold clears the offset
        return known;
    }
    static const bool known=dtg::g_b==&dtg::kPublic && trial::Supported() && grade_vehicle::MountLayout() &&
        grade_vehicle::VerifiedToggle() &&
        dtg::Is(0x11BB566,"80bfec05000000") && dtg::Is(0x11BB56F,"80bff405000000") &&      // held and not level
        dtg::Is(0x11BE882,"8b97f8050000") && dtg::Is(0x11BE8B7,"84c00f85d9ccffff") &&      // colour in, answer out
        dtg::Is(0x11BE8BF,"c687ec05000000") && dtg::Is(0xD2B4C4,"31c083fa07775b") &&       // no answer: released
        dtg::Is(0xD2C0AA,"c7830806000000000000") && dtg::Is(0xD2C126,"668993f4050000");    // level hold clears the offset
    return known;
}
// The stock wheel loaders. Every modded machine runs through Driver::Script and declares its own hold.
inline bool StockLoader(std::string_view name) {
    if (name.starts_with("delivered_")) name.remove_prefix(10);
    if (const auto item=grade_profile::CopyOf(name); !item.empty()) name=item;
    return name=="large_loader" || name=="medium_loader";
}

// The height that puts the lowest point of the edge on the design. Every reader of the hold adds the player's
// offset to it. S&D ignores that offset on every machine, so take it off first.
inline bool Answer(const Session& s,float& height,float& gx,float& gz) {
    const auto m=s.run->machine;
    trial::Edge e{};
    trial::Errors err{};
    double y=0,dx=0,dz=0;
    float offset=0;
    if (!trial::Pose(m,&e) || !trial::Sample(*s.run,e,0,&err) || !trial::Gradient(*s.run,e.x,e.z,&y,&dx,&dz) ||
        !dtg::Rd(m+HoldFields::offset+dtg::g_machShift,&offset)) return false;
    height=float(e.y-Clearance(*s.run,e,err)-offset);
    gx=float(dx); gz=float(dz);
    return std::isfinite(height) && std::isfinite(gx) && std::isfinite(gz);
}
// Asked by the game for every machine that holds a grade. Only the one S&D engaged gets its answer.
inline bool Query(uintptr_t site,int colour,float x,float z,float* height,float* gx,float* gz) {
    auto s=active.load();
    if (s && s->driver==Driver::Native && s->hold.owned &&
        uintptr_t(height)==s->run->machine+HoldFields::height+dtg::g_machShift) {
        float y=0,a=0,b=0;
        if (s->stopped==Stop::None && Answer(*s,y,a,b)) { *height=y; *gx=a; *gz=b; return true; }
        s->hold.lostSurface=true;
        return false;
    }
    return holdQuery(site,colour,x,z,height,gx,gz);
}

// Main thread. Turn off a hold that S&D turned on. The player's own hold is never touched.
inline void ReleaseHold(Session& s,grade_vehicle::ToggleHold toggle) {
    if (!s.hold.owned) return;
    s.hold.CheckLimit(false);
    s.hold.owned=false;
    const auto m=s.run->machine;
    if (toggle && Vehicle(s.run->site)==m && Holding(m)) toggle(s.run->site);
}
// The game checks the seat, the driver and the tool. With no stakes nearby it starts a level hold, so point it
// back at a surface before the next tick reads it.
inline bool EngageHold(Session& s,grade_vehicle::ToggleHold toggle) {
    const auto site=s.run->site,m=s.run->machine;
    float y=0,gx=0,gz=0,offset=0;
    if (!toggle || Vehicle(site)!=m || Holding(m) || !dtg::Rd(m+HoldFields::offset+dtg::g_machShift,&offset) ||
        !Answer(s,y,gx,gz)) return false;
    if (toggle(site)!=0 || !Holding(m)) return false;
    s.hold.owned=true;
    s.hold.lostSurface=false;
    s.hold.engagedAt=s.tick.load();
    ++s.hold.engaged;
    if (SetHold<float>(m,HoldFields::height,y) && SetHold<float>(m,HoldFields::slopeX,gx) &&
        SetHold<float>(m,HoldFields::slopeZ,gz) && SetHold<float>(m,HoldFields::offset,offset) &&
        SetHold<int>(m,HoldFields::colour,-1) && SetHold<uint8_t>(m,HoldFields::keptLevel,0) &&
        SetHold<uint8_t>(m,HoldFields::level,0)) return true;
    ReleaseHold(s,toggle);
    s.Cancel(Stop::Refused);
    return false;
}

// One step per simulation tick, on the main thread. The hold starts only from a bucket resting near grade.
// It ends when the operator uses a lever the machine releases on, leaves the design or gets out of range.
inline constexpr unsigned kHeldLeverTicks=5, kHoldRetryTicks=25, kHoldRetries=5;
inline void StepHold(Session& s,grade_vehicle::ToggleHold toggle) {
    auto& h=s.hold;
    const auto tick=s.tick.load();
    const auto m=s.run->machine;
    const bool holding=Holding(m);
    if (!holding || !h.owned) h.CheckLimit(false);
    if (s.stopped!=Stop::None) return;
    if (h.owned && !holding) {
        h.owned=false;
        s.Wait(Bucket::Manual);
        // Let go at once: a lever was still held. Let go later: the operator is taking the bucket away.
        const bool leverHeld=tick-h.engagedAt<=kHeldLeverTicks && ++h.retries<kHoldRetries;
        if (leverHeld) h.retryAt=tick+kHoldRetryTicks;
        else if (!h.lostSurface) h.leaveFirst=true;
    }
    if (!Available(s)) return;                              // also stops when the player turns on the game's own hold
    if (h.owned && tick-h.engagedAt>kHeldLeverTicks) h.retries=0;
    if (ReadBucket(s)!=Coverage::Full) {                    // waits by itself, or has stopped
        h.leaveFirst=false;
        ReleaseHold(s,toggle);
        return;
    }
    const double gap=s.clearance;
    const bool outside=gap>h.captureM || gap<-kBreakawayM;
    if (outside) { h.leaveFirst=false; h.retries=0; }
    if (!h.owned) {
        const auto& e=s.sampledEdge;
        // Judge height against the design, so a loader may drive along a grade while it settles.
        const bool still=s.settled && h.sampledAt+1==tick && std::abs(gap-h.gap)<.003 &&
            std::hypot(e.x-s.previous.x,e.z-s.previous.z)<.15;
        s.previous=e; h.gap=gap; h.sampledAt=tick;
        s.settled=h.leaveFirst || outside ? 0 : still ? s.settled+1 : 1;
        const bool ready=s.settled>=kSettleSteps && tick>=h.retryAt;
        if (!ready || !EngageHold(s,toggle)) {
            if (ready && ++h.refused>=3) s.Cancel(Stop::Refused);
            if (ready) h.retryAt=tick+kHoldRetryTicks;
            s.Wait(h.leaveFirst ? Bucket::Manual : Bucket::Ready);
            return;
        }
        h.refused=0; s.settled=0;
    } else if (gap>std::max(kBreakawayM,h.captureM) || gap<-kBreakawayM) {
        // A loader can start higher than 30 cm. Allow its approach, but release on a high return.
        ReleaseHold(s,toggle);
        s.Wait(Bucket::Ready);
        return;
    }
    const auto now=GetTickCount64();
    h.CheckLimit(gap>.03 && h.loaderLift.Read(m));
    s.bucket=Bucket::Tracking;
    s.lift=float(-gap); s.tilt=0;
    if (std::abs(gap)<=tolerance.load()) s.offSince=0;
    else if (!s.offSince) s.offSince=now;
    s.last=now; ++s.updates;
}
inline Driver InstallHold(const MLApi* api,const char* mod) {
    if (!api || api->version<5 || !api->HookCall || !BridgeLayout()) return Driver::None;
    if (!trial::Supported()) return Driver::None;
    if (holdQuery) return Driver::Native;
    if (!api->HookCall(mod,dtg::g_b->holdSite,dtg::g_b->holdTarget,(void*)Query,(void**)&holdQuery) || !holdQuery) {
        holdQuery=nullptr;
        return Driver::None;
    }
    uint32_t displacement=0;
    if (!trial::ReadHoldDisplacement(displacement)) return Driver::None;
    trial::holdDisplacement.store(displacement);
    return Driver::Native;
}
