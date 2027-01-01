// Stock dozer with S&D tracking and game Hold Grade both on. Included by contour_control.h
// inside namespace contour. Static read of 8bc760ee0dcf: dev/research/stock_dozer_hold_2026-12-24.md.
// S&D moves the blade on its road. Elsewhere the game's own command passes through, but only
// after its surface was found within reach of the whole blade.

inline std::atomic<float> holdHandover{.15f}; // metres, 0 = Off. settings_spec::Values::holdHandoverCm
// A machine whose hold must not move the blade until the main thread has released it.
inline std::atomic<uintptr_t> blockedHold{0};

struct Levers { float lift, tilt; };
// The step stores both clamped levers here before the hold can replace them.
inline bool RawLevers(uintptr_t m, Levers& out) { return dtg::Rd(m+(dtg::Staging() ? 0x1E08 : 0x1CE8),&out); }

inline bool HoldLayout() {
    if (dtg::Staging()) {
        static const bool known=dtg::Is(0x2F41F3,"c4c17a104c2408") && dtg::Is(0x2F423A,"c4c17a1044240c") &&        // lift and tilt inputs
            dtg::Is(0x2F4256,"c4c17014c2410fb6442444c5f81385081e0000") &&                      // raw levers stored
            dtg::Is(0x2F42A0,"c685ec05000000") && dtg::Is(0x2F4558,"80bdec05000000") &&        // cleared by hand, then applied
            dtg::Is(0x2F4572,"c5fa108df00500004889eac572589d08060000") &&                      // height + offset
            dtg::Is(0x2F4E61,"c52a599504060000c4e229998500060000") &&                          // tilt from both slopes
            dtg::Is(0x10A7BA4,"48c7860006000000000000") &&                                     // level or unheld: slopes are zero
            dtg::Is(0x10A9AD2,"c4c1791016") && dtg::Is(0x10A9AE0,"c4c14b5a5e10") &&                                         // queried at the grading edge
            grade_vehicle::VerifiedToggle();
        return known;
    }
    static const bool known=dtg::g_b==&dtg::kPublic &&
        dtg::Is(0x2D14C3,"c4c17a104c2408") && dtg::Is(0x2D150A,"c4c17a1044240c") &&        // lift and tilt inputs
        dtg::Is(0x2D1526,"c4c17014c2410fb6442440c5f81385e81c0000") &&                      // raw levers stored
        dtg::Is(0x2D1570,"c685ec05000000") && dtg::Is(0x2D1828,"80bdec05000000") &&        // cleared by hand, then applied
        dtg::Is(0x2D1842,"c5fa108df00500004889eac572589d08060000") &&                      // height + offset
        dtg::Is(0x2D2131,"c52a599504060000c4e229998500060000") &&                          // tilt from both slopes
        dtg::Is(0x11BB554,"48c7870006000000000000") &&                                     // level or unheld: slopes are zero
        dtg::Is(0x11BE876,"c5f91013c5c35a5b10") &&                                         // queried at the grading edge
        grade_vehicle::VerifiedToggle();
    return known;
}

inline float Worst(const trial::Errors& e) {
    float worst=e.centre;
    for (float v : {e.plus,e.minus}) if (std::abs(v)>std::abs(worst)) worst=v;
    return worst;
}
// The centre and both tips. A centre on grade can still hide a tip that would dig.
inline bool WithinHandover(const trial::Errors& e) {
    const float reach=holdHandover;
    return reach>0 && std::abs(e.centre)<=reach+1e-4f && std::abs(e.plus)<=reach+1e-4f && std::abs(e.minus)<=reach+1e-4f;
}
// The plane the hold aims for. The game refreshes its height and both slopes at the grading
// edge every tick. Positive errors are above it, as in trial::Sample.
inline bool GameErrors(uintptr_t m, const trial::Edge& e, trial::Errors& out) {
    float y, gx, gz, offset;
    if (!dtg::Rd(m+0x5C0+dtg::g_machShift,&y) || !dtg::Rd(m+0x5D0+dtg::g_machShift,&gx) ||
        !dtg::Rd(m+0x5D4+dtg::g_machShift,&gz) || !dtg::Rd(m+0x5D8+dtg::g_machShift,&offset)) return false;
    const double centre=e.y-y-offset, rise=e.width*.5*(e.dy-e.dx*gx-e.dz*gz);
    out={float(centre+rise),float(centre-rise),float(centre)};
    return std::isfinite(out.plus) && std::isfinite(out.minus) && std::isfinite(out.centre);
}

// S&D has let go. Give the blade to the hold within reach, otherwise stop the hold.
inline void GateHold(Session& s) {
    const auto m=s.run->machine;
    if (!s.sharesHold || s.blade==Blade::Game || blockedHold==m || !Holding(m)) return;
    trial::Edge edge{};
    trial::Errors err{};
    const bool read=trial::Pose(m,&edge) && GameErrors(m,edge,err);
    s.holdGap=read ? Worst(err) : NAN;
    if (read && WithinHandover(err)) { s.blade=Blade::Game; ++s.handovers; }
    else { blockedHold=m; ++s.refusals; }
}

// Hold Grade has the blade and S&D stays armed. Take it back anywhere on the road, after
// the usual steady steps, once the whole blade is within reach of the line S&D would follow.
// Astride a crown that line clears the crown, so the tips stand above their own design.
inline bool Rejoin(Session& s) {
    const auto step=s.tick.load();
    s.observedBladeTick=step;
    s.coverageDeadlineMs=GetTickCount64()+coverageWaitMs; // never expires while the hold works
    trial::Edge edge{};
    if (!trial::Pose(s.run->machine,&edge) || (s.edgeWidth && std::abs(edge.width-s.edgeWidth)>.01f)) {
        s.Cancel(Stop::Pose);
        return false;
    }
    Demand cmd;
    trial::Errors err{};
    trial::CrownLine line;
    const auto here=trial::CentreLocation(*s.run,edge);
    const bool full=Calculate(*s.run,edge,cmd,err,&line);
    const auto off=line.From(err);
    const bool reachable=full && WithinHandover(off);
    s.roadGap=full ? Worst(off) : NAN;
    if (reachable && !s.returning.stable) s.returning.anchor=here;
    if (!s.returning.Fresh(step,reachable ? &here : nullptr,edge.width)) return false;
    s.returning.anchor=here;
    s.coverageDeadlineMs=0;
    s.roadGap=NAN;
    ++s.returns;
    return true;
}

// One step with both on. True returns the S&D command. Otherwise the caller passes the
// game's command through only while Blade::Game, and nothing while Blade::Idle.
inline bool Share(Session& s, Demand& cmd) {
    if (s.blade==Blade::Game && !Rejoin(s)) return false;
    if (Measure(s,cmd)) return true;
    if (s.stopped!=Stop::None) return false;
    s.blade=Blade::Idle;
    // Neither side acts on a single missed step or during a return that is settling.
    const auto step=s.tick.load();
    if (s.returning.stable) s.lost=0;
    else if (s.lostTick!=step) ++s.lost;
    s.lostTick=step;
    if (s.lost>=kReturnTicks) GateHold(s);
    return false;
}

// Main thread. Release a blocked hold through the game's own action. True once, when it is off.
inline bool ReleaseBlockedHold(uintptr_t site, grade_vehicle::ToggleHold toggle) {
    const auto m=blockedHold.load();
    if (!m) return false;
    if (Vehicle(site)!=m) { blockedHold=0; return false; }
    if (Holding(m) && toggle) toggle(site);
    if (Holding(m)) return false; // stays blocked, retried on the next frame
    blockedHold=0;
    return true;
}
