// Included after the bake guards. All actions and observations run on the frame thread.
#pragma once
namespace guest_edit {
// Local S&D metadata and history become visible only once a native batch is observed.
struct Local {
    staging5::Context historyOwner = g_historyOwner;
    decltype(g_undo) undo = g_undo, redo = g_redo;
    decltype(g_radius) radius = g_radius, bank = g_bankE, grade = g_gradeM, vertical = g_gradeRadiusM;
    decltype(g_roadWidths) widths = g_roadWidths;
    decltype(g_loops) loops = g_loops;
    decltype(g_roadPaths) paths = g_roadPaths;
    decltype(g_stretches) stretches = g_stretches;
    int area = g_pickArea;
    uint32_t id = g_pickId;
    void Swap() {
        using std::swap;
        swap(g_historyOwner,historyOwner);
        swap(g_undo,undo); swap(g_redo,redo);
        swap(g_radius,radius); swap(g_bankE,bank); swap(g_gradeM,grade); swap(g_gradeRadiusM,vertical);
        swap(g_roadWidths,widths); swap(g_loops,loops); swap(g_roadPaths,paths);
        swap(g_stretches,stretches); swap(g_pickArea,area); swap(g_pickId,id);
        g_stretchesDirty = true;
        g_liveSig = g_projSig = 0;
    }
};
static void FollowMove(const Replacement& change) {
    auto [area,from,to] = change;
    g_undo.Remap(area,from,to); g_redo.Remap(area,from,to);
    loop::Remap(g_loops,area,from,to);
    roadpath::Remap(g_roadPaths,area,from,to);
    RemapRoadWidths(area,from,to);
    const uint64_t prefix = uint64_t(area+1)<<32;
    for (auto* values : {&g_radius,&g_bankE,&g_gradeM,&g_gradeRadiusM}) {
        auto entry = values->extract(prefix|from);
        if (entry) { entry.key() = prefix|to; values->insert(std::move(entry)); }
    }
    for (auto& s : g_stretches) if (s.area == area) {
        if (s.fromId == from) s.fromId = to;
        if (s.toId == from) s.toId = to;
        for (auto& p : s.points) if (p.id == from) p.id = to;
    }
    if (g_pickArea == area && g_pickId == from) g_pickId = to;
    for (auto& r : g_map.multi) if (r.area==area && r.id==from) r.id=to;
    if (g_map.ramp.area == area) {
        if (g_map.ramp.from == from) g_map.ramp.from = to;
        if (g_map.ramp.to == from) g_map.ramp.to = to;
    }
}
struct Context {
    int player;
    uintptr_t areas = g_areas, site = g_site;
    std::string name = g_atSite, save = g_atSave;
    staging5::Context identity = dtg::bound;
    bool Current() const {
        return ToolAccess::kGuestStakeRequests && !coop::viewing && areas == g_areas && site == g_site &&
            gfn::RequestOwner(site,areas,identity,player) &&
            name == g_atSite && save == g_atSave && !g_independent && !g_trial && !g_importBusy &&
            !g_clearBusy && g_live && g_fromSticks && !g_guestBake &&
            !g_guestBakeUnresolved && !g_guestBakePreview && !g_map.gameBake;
    }
    bool Allowed(unsigned mask) const {
        for (int i=0;i<8;++i) if ((mask & (1u<<i)) && !GuestColourAllowed(i,player)) return false;
        return true;
    }
};
struct Run {
    Context context;
    Local after;
    Copy expected;
    std::vector<gfn::StickOp> ops;
    std::vector<Replacement> replacements;
    unsigned mask, watch, observe;
    bool map;
    size_t at = 0;
    bool pending = false;
    uint64_t sent = 0;
    Colour reply;
};
static std::optional<Run> run;
static std::optional<Copy> history;
static unsigned historyMask = 0;
static int owner = -1;
static std::optional<Local> prior;
static staging5::Context ownerContext;
// A brief gap in observation is not a new load. Retain the previous local
// state off-screen only until the very same owner is confirmed or reset.
static std::optional<Local> suspended;
static std::string ownerSite, ownerSave, ownerFile;
static uintptr_t ownerAreas = 0;
static design_names::Names savedNames;
static unsigned savedLocks=0;
// Names and locks have no stake addresses. Never wait for a read that a
// configured source skips, or authorize a stake operation on this evidence.
static bool stakeSession=false;
static int colourSlot=-1;
static bool PrivateValues() { return owner>0 || suspended.has_value(); }
// Renaming a Guest view cannot commit the visitor's local values or
// forget the pre-visit state needed on promotion. Keep pending edits out.
static bool FollowGuestSlot(const dtg::Identity& who,const staging5::Context& old,const std::string& file) {
    if (planning || (run && (!run->pending || run->context.identity!=old || run->context.player!=who.slot ||
        run->context.areas!=g_areas || run->context.site!=g_site || run->context.name!=g_atSite ||
        run->context.save!=g_atSave || owner!=who.slot))) return false;
    if (!PrivateValues()) return !run;
    if (who.role!=staging5::Role::Guest || (owner>0 && who.slot!=owner) || ownerContext!=old ||
        ownerSite!=g_atSite || ownerSave!=g_atSave || ownerFile!=g_radiiFile ||
        (g_areas && ownerAreas!=g_areas)) return false;
    if (run) {
        // Already sent. Only observe the reply under the corroborated
        // same-load name. Step still checks every stake and permission.
        run->context.identity=who.context;
        run->context.save=who.context.save;
        if (run->after.historyOwner==old) run->after.historyOwner=who.context;
    }
    ownerSave=who.context.save; ownerFile=file; ownerContext=who.context;
    for (auto* local:{&prior,&suspended})
        if (*local && (*local)->historyOwner==old) (*local)->historyOwner=who.context;
    return true;
}
static void AdoptLocal(const dtg::Identity& who) {
    ++privateEpoch;
    stakeSession=false; colourSlot=-1;
    savedNames=g_names; savedLocks=g_lockedColours;
    prior.emplace(); owner=who.slot; ownerContext=who.context;
    ownerSite=g_atSite; ownerSave=g_atSave; ownerFile=g_radiiFile;
    ownerAreas=who.context.object+dtg::g_areasOff;
}
static void RestoreLocal(Local& local) {
    local.Swap(); g_names=savedNames; g_lockedColours=savedLocks;
}
static bool PrivateHistory() {
    return planning && !planning->invalid && owner>0 && !coop::viewing &&
        gfn::RequestOwner(g_site,g_areas,ownerContext,owner);
}
// Frame-thread endpoint. Never pass a writable stake pointer to a sender.
static bool RequestEdit(const staging5::Context& identity, int player, const gfn::StickOp& op) {
#if defined(SD_N1_TEST_INPUTS)
    if (!ToolAccess::kGuestStakeRequests || !gfn::RequestShape(op) || coop::viewing ||
        !gfn::RequestOwner(g_site,g_areas,identity,player) || !GuestColourAllowed(op.area,player)) return false;
    return gfn::mockRequest(op);
#else
    return false;
#endif
}
static void Forget() {
    history.reset(); historyMask = 0;
    g_historyOwner={};
    g_undo.Clear(); g_redo.Clear();
}
static void ClearGuestValues() {
    Forget();
    g_names={}; g_lockedColours=0;
    g_radius.clear(); g_bankE.clear(); g_gradeM.clear(); g_gradeRadiusM.clear();
    g_roadWidths.clear(); g_loops={}; g_roadPaths={}; g_stretches.clear();
    g_pickArea=-1; g_pickId=0; g_stretchesDirty=true; g_liveSig=g_projSig=0;
}
static bool SameLocalOwner(const dtg::Identity& now, bool resetting=false) {
    const bool missingAllowed=!g_areas && (resetting || !stakeSession || !g_fromSticks || g_independent);
    return now.role!=staging5::Role::Unknown && now.context==ownerContext &&
        (ownerAreas==g_areas || missingAllowed) && ownerSite==g_atSite && ownerSave==g_atSave && ownerFile==g_radiiFile;
}
static void Reset() {
    if (owner>0 || suspended) {
        const auto now=dtg::Identify(g_site);
        if (SameLocalOwner(now,true) && (prior || suspended)) RestoreLocal(prior ? *prior : *suspended);
        else ClearGuestValues();
        Forget();
    }
    owner = -1;
    prior.reset(); suspended.reset(); colourSlot=-1; stakeSession=false;
    run.reset();
}
// A move plants its replacement before pulling the original. Name the original
// if a stop leaves both on the host, or might once a late reply lands.
static std::string LeftoverStake(const Run& r) {
    const size_t reached = r.at + r.pending;
    for (const auto& [area,from,to] : r.replacements) {
        // Plan::Finish queues the plant, an optional height, then the pull.
        size_t planted = r.ops.size(), pulled = 0;
        for (;pulled<r.ops.size();++pulled) if (r.ops[pulled].area == area) {
            if (r.ops[pulled].kind == gfn::kPlant) planted = pulled;
            if (r.ops[pulled].kind == gfn::kPull && r.ops[pulled].id == from) break;
        }
        if (planted >= reached || pulled < r.at) continue;
        for (const auto& f : g_design.f) if (f.area == area)
            for (size_t i=0;i<f.pts.size();++i) if (f.pts[i].id == from)
                return std::string(" ") + stake::kStickCol[area] + " #" + std::to_string(i+1) + " may be duplicated.";
        return std::string(" A ") + stake::kStickCol[area] + " stake may be duplicated.";
    }
    return {};
}
// Any request that may have reached the host makes this a partial edit. Lock
// guest editing until reload, even if every reply so far was observed.
static void Stop(const char* why) {
    if (!run) return;
    if (run->at || run->pending) {
        g_guestBakeUnresolved = true;
        // The leftover and the instruction must fit in one notice.
        Say("Guest edit stopped (%zu/%zu). %s%s Check with host and reload before editing.",
            run->at,run->ops.size(),why,LeftoverStake(*run).c_str());
        Forget();
    } else Say("Guest edit stopped. %s",why);
    run.reset();
}
// Before save polling or the first host action, detach guest-only geometry
// and history. A new load discards both sets through ResetDesign.
static bool AwaitingSlot() {
    return !g_loadHold && (dtg::logPaused || (g_waitingSlot && g_boundRole==staging5::Role::Guest));
}
static void CheckRole() {
    if (AwaitingSlot() || (owner<=0 && !suspended)) return;
    const auto now=dtg::Identify(g_site);
    const bool same=SameLocalOwner(now);
    const bool unresolved=now.role==staging5::Role::Unknown ||
        (now.context==ownerContext && !same && (!g_areas || g_areas!=ownerAreas));
    const bool keepColours=colourSlot>0 && now.role==staging5::Role::Guest &&
        now.slot==colourSlot && SameLocalOwner(now,true);
    if (!keepColours) colourSlot=-1;
    if (suspended) {
        if (!keepColours) { g_names={}; g_lockedColours=0; }
        if (unresolved) return;
        if (same) {
            const auto names=g_names;
            const auto locks=g_lockedColours;
            RestoreLocal(*suspended);
            if (keepColours) {
                AdoptLocal(now); Forget();
                colourSlot=now.slot; g_names=names; g_lockedColours=locks;
            }
        }
        suspended.reset(); // a distinct confirmed load inherits neither set
    }
    if (owner<=0 || (SameLocalOwner(now) && now.role==staging5::Role::Guest && now.slot==owner)) return;
    Stop("Session changed.");
    if (prior && SameLocalOwner(now)) RestoreLocal(*prior);
    else {
        if (prior && unresolved) suspended=std::move(prior);
        const auto names=g_names;
        const auto locks=g_lockedColours;
        ClearGuestValues();
        if (keepColours) { g_names=names; g_lockedColours=locks; }
    }
    prior.reset();
    owner=-1;
    history.reset(); historyMask=0;
    mapview::LeaveEdit(g_map);
    ResetRadial();
}
// Local-only colour names and locks also start a private session. They
// need no native request or stake edit, and cannot enter a later Host save.
static bool LocalColour() {
    const auto who=dtg::Identify(g_site);
    if (who.role==staging5::Role::Unknown) return false;
    if (suspended) return who.role==staging5::Role::Guest && who.slot==colourSlot && SameLocalOwner(who,true);
    if (who.role!=staging5::Role::Guest) return owner<=0;
    if (owner<=0) { AdoptLocal(who); Forget(); }
    if (who.slot!=owner || who.context!=ownerContext) return false;
    colourSlot=owner;
    return true;
}
static void Step(bool interrupted) {
    if (!interrupted && AwaitingSlot()) {
        if (run && !run->pending) Stop("Save change in progress.");
        return;
    }
    CheckRole();
    if (!run) return;
    auto& r = *run;
    if (interrupted || (r.map && !g_mapOpen) || !r.context.Current() || !r.context.Allowed(r.mask) ||
        (g_lockedColours & r.watch))
        return Stop("Session, tool or permission changed.");
    Copy live;
    if (!live.Read()) return Stop("Stakes unavailable.");
    if (r.at>=r.ops.size()) return Stop("Invalid target.");
    const auto& op = r.ops[r.at];
    if (!gfn::RequestShape(op) || !(r.mask & (1u<<op.area)) ||
        !r.context.Current() || !GuestColourAllowed(op.area,r.context.player)) return Stop("Invalid target.");
    auto now = GetTickCount64();
    if (r.pending) {
        // Look for the copy before the clock: a freeze can outlast the wait with the reply already here.
        if (live.Matches(r.expected,r.observe)) {
            if (now-r.sent >= 8000) Stop("No matching copy in time.");
            return;
        }
        if (!live.Matches(r.expected,r.observe & ~(1u<<op.area)) || !r.reply.Matches(live.groups[op.area]))
            return Stop("Conflicting stake change.");
        r.pending = false;
        r.expected = std::move(live);
        if (++r.at != r.ops.size()) {
            if (r.at % 5 == 0) Say("Guest edit observed %zu of %zu requests. Esc stops the rest.",r.at,r.ops.size());
            return;
        }
        r.after.Swap();
        for (const auto& move : r.replacements) FollowMove(move);
        historyMask |= r.mask;
        history = std::move(r.expected);
        Say("Guest edit observed (%zu requests).",r.at);
        run.reset();
        return;
    }
    if (!live.Matches(r.expected,r.observe)) return Stop("Stakes changed.");
    if (op.kind == gfn::kPlant && !live.Room(op,MinGap())) return Stop("No room to plant.");
    r.reply = live.groups[op.area];
    if (!r.reply.Apply(op)) return Stop("Invalid target.");
    if (!RequestEdit(r.context.identity,r.context.player,op)) return Stop("Game refused request.");
    r.pending = true;
    r.sent = now;
}
// Scope one key, radial action, typed height or map command. Host and solo
// keep the original native editor. Local-only road choices need no network op.
struct Action {
    std::optional<Context> context;
    std::optional<Local> original;
    Plan plan;
    bool Begin() {
        CheckRole();
        if (suspended) return false;
        auto access = CurrentToolAccess();
        if (planning) return true;
        if (access.EditGameStakes()) return true;
        if (!access.RequestStakes()) { Say("Close the shared design and wait for a player slot to edit."); return false; }
        if (run) { Say("Waiting for the previous guest edit. Esc stops remaining requests."); return false; }
        Context next{access.player};
        if (!next.Current() || !plan.before.Read()) {
            Say(g_guestBakeUnresolved ? "Check the last change with the host and reload before editing." :
                "Guest edit needs live Game stakes and no active bake.");
            return false;
        }
        if (owner != access.player) {
            const auto who=dtg::Identify(g_site);
            if (who.role!=staging5::Role::Guest || who.context!=next.identity || who.slot!=access.player) return false;
            AdoptLocal(who);
            Forget();
        } else if (history && !history->Matches(plan.before,historyMask)) Forget();
        stakeSession=true;
        context = std::move(next);
        original.emplace();
        plan.draft = plan.before;
        plan.gap = MinGap();
        planning = &plan;
        return true;
    }
    ~Action() {
        if (!context) return;
        planning = nullptr;
        if (!plan.Finish() || !context->Current() || !context->Allowed(plan.mask)) {
            original->Swap();
            Say("Guest edit cancelled. Check colour permissions, capacity and room for replacement stakes.");
            return;
        }
        if (plan.ops.empty()) {
            if (g_undo.Size()!=original->undo.Size() || g_redo.Size()!=original->redo.Size())
                Say("Guest road settings changed for this session only.");
            return;
        }
        original->Swap();
        run.emplace(Run{*context,std::move(*original),std::move(plan.before),std::move(plan.ops),
            std::move(plan.replacements),plan.mask,plan.watch,plan.mask | historyMask | plan.watch,g_mapOpen});
        Say("Guest edit queued (%zu requests). Esc stops remaining requests.",run->ops.size());
    }
};
} // namespace guest_edit
