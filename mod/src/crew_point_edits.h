// crew_point_edits.h - shared map gestures become requests. Only the author's
// editor can write an S&D project, using its usual validation, persistence and Undo.
#pragma once
#include "crew_design_edits.h"
namespace crewpoints {

static int waitingForProject = -1;
static void PointEditSent(int owner) {
    // Only the map banner can be dismissed when the project arrives. The
    // host controls the lifetime of its toast, so report just the send there.
    waitingForProject = g_mapOpen ? owner : -1;
    Say("%s", g_mapOpen ? l10n::UiCrewSent.text[0] : l10n::UiCrewSentShort.text[0]);
}

static void CancelPointWheel(int player);
static void CancelPointGesture(int player, const independent::Project* replacement) {
    // This owner's snapshot was replaced or retired. Neither event proves
    // acceptance, and a newer notice (especially a rejection) must survive.
    if (waitingForProject == player) {
        waitingForProject = -1;
        AcquireSRWLockExclusive(&g_lk);
        if (!strcmp(g_hud.msg, l10n::UiCrewSent.text[0])) g_hud.msgUntil = 0;
        ReleaseSRWLockExclusive(&g_lk);
    }
    if (!g_independent) return;
    CancelPointWheel(player);
    auto theirs = [player](int area) { return crew::Owner(area) == player; };
    if (theirs(g_map.drag.ref.area)) g_map.drag = {};
    if (theirs(g_map.profileDragRef.area)) g_map.profileDragging = false;
    if (theirs(g_typeArea)) g_typing = false;
    if (g_map.continueRoad && theirs(g_map.continueRoad->area)) g_map.continueRoad.reset();
    if (theirs(g_map.pen.colour)) {
        // A drafted new road must never turn into an extension of a newly
        // occupied slot, or be redirected to a player who reused the seat.
        const int slot=g_map.pen.colour%crew::kSlotSpan;
        const auto* old=independent::Group(view,g_map.pen.colour);
        const bool same=replacement && (old ? std::any_of(replacement->features.begin(),replacement->features.end(),
            [&](const auto& f){return f.area==slot && f.elementId==old->elementId%crew::kIdSpan;}) :
            slot==independent::FirstFreeSlot(*replacement));
        if (!same) g_map.pen.colour=mapview::Pen::chooseAgain;
    }
    if (theirs(g_map.addColour)) {
        // Keep Place point armed across ordinary updates to the same element.
        const auto* old = independent::Group(view,g_map.addColour);
        if (old && replacement && std::any_of(replacement->features.begin(),replacement->features.end(),
            [&](const auto& f) { return f.area==g_map.addColour%crew::kSlotSpan &&
                f.elementId==old->elementId%crew::kIdSpan && !f.shapedPad; })) return;
        g_map.addColour = mapview::kAddSel;
        g_map.placeStick = false;
    }
}

// Map drags and Delete use display indices, Properties uses point IDs, and
// Place point can use either an explicit destination or the selected element.
static bool PointRequest(const mapview::MapEvent& e, int owner, crew::PointEdit& out) {
    using E = mapview::MapEvent;
    using P = crew::PointEdit;
    if (owner < 0 || owner >= crew::kPlayers) return false;
    if (e.refs.size()>1 || (e.kind!=E::Move && e.kind!=E::MoveMany && e.kind!=E::Delete &&
        e.kind!=E::DeleteMany && e.kind!=E::Heights && e.kind!=E::SetHeight && e.kind!=E::ToGround &&
        e.kind!=E::Add && !(e.kind==E::PlantMany && e.value=="insert")))
        return DesignRequest(e,owner,out);
    const auto at = independent::At(g_design,e.stake);
    const auto ref = e.refs.empty() ? at : e.refs.front();
    // Shift-click and "Insert point here" finish a single-point drawing.
    const bool insert = e.kind==E::PlantMany && e.value=="insert" && e.road && e.pts.size()==1;
    const bool add = e.kind == E::Add || insert;
    const int area = add && e.area >= 0 ? e.area : ref.area;
    if (crew::Owner(area) != owner || (!add && e.area >= 0 && e.area != area)) return false;
    const auto offset = uint32_t(owner+1)*crew::kIdSpan;
    const auto* f = independent::Group(view,area);
    if (!f || f->shapedPad || f->elementId/crew::kIdSpan != unsigned(owner+1) ||
        (e.elementId && e.elementId != f->elementId)) return false;
    P t;
    t.area = area % crew::kSlotSpan;
    t.element = f->elementId-offset;
    if (insert) {
        if (f->pad) return false;
        const auto& q=e.pts.front();
        t.kind=P::Insert; t.x=q.x; t.z=q.z; t.y=q.y;
    } else if (add) {
        t.kind = e.value == "insert" ? P::Insert : P::Add;
        t.x=e.x; t.z=e.z; t.y=e.y;
    } else {
        if (!ref.Ok() || (at.Ok() && at != ref) || ref.id/crew::kIdSpan != unsigned(owner+1)) return false;
        const auto i = std::find_if(f->pts.begin(),f->pts.end(),[&](const auto& q) { return q.id==ref.id; });
        if (i == f->pts.end()) return false;
        t.point = ref.id-offset;
        switch (e.kind) {
        case E::Move:
            t.kind=P::Move; t.x=e.x; t.z=e.z; t.y=std::isnan(e.y) ? i->y : e.y; break;
        case E::MoveMany:
            t.kind=P::Move; t.x=i->x+e.x; t.z=i->z+e.z; t.y=i->y; break;
        case E::Delete: case E::DeleteMany: t.kind=P::Delete; break;
        case E::Heights: t.kind=P::Height; t.y=i->y+e.y; break;
        case E::SetHeight: t.kind=P::Height; t.y=e.y; break;
        case E::ToGround:
            if (e.ys.size()!=1) return false;
            t.kind=P::Height; t.y=e.ys.front(); break;
        default: return false;
        }
    }
    if (!t.Valid()) return false;
    out=t;
    return true;
}

// One Undo order for this PC: my own project's steps and my edits to other
// players' projects. Only the owner can reverse the latter, so those go out as
// requests. Nothing here falls back to an older step without saying so first.
enum class NextStep { None, Mine, Shared, Theirs, Unanswered };
static NextStep NextHistory(bool redo, const crew::History::Entry** late = nullptr) {
    const auto& own = redo ? g_editor.redo : g_editor.undo;
    const auto& sent = redo ? shared.redo : shared.undo;
    // Someone else's edit to my project never makes my own older step look newest.
    uint64_t at = 0;
    if (redo) { if (!own.empty() && !own.back().withdrawn) at = own.back().at; }
    else for (auto i = own.rbegin(); i != own.rend(); ++i) if (!i->origin.operation) { at = i->at; break; }
    const bool theirs = !sent.empty() && sent.back().at > at;
    if (const auto* e = shared.Unanswered(redo,theirs ? sent.back().at : at)) {
        if (late) *late = e;
        return NextStep::Unanswered;
    }
    if (theirs) return NextStep::Shared;
    if (own.empty()) return NextStep::None;
    return redo && own.back().withdrawn ? NextStep::Theirs : NextStep::Mine;
}
static const char* HistoryLabel(bool redo) {
    switch (NextHistory(redo)) {
    case NextStep::Shared: case NextStep::Unanswered: return l10n::HistoryStepSharedEdit.text[0];
    case NextStep::Mine: return (redo ? g_editor.redo : g_editor.undo).back().label;
    default: return nullptr;
    }
}
// The undo limit covers both kinds together. Run it for steps that count, never for
// a request just sent or refused.
static void TrimShared() {
    crew::History::Trim(shared.undo,g_editor.undo,g_undo.Cap());
    crew::History::Trim(shared.redo,g_editor.redo,g_undo.Cap());
}
static void RememberSent(const crew::Wire::Peer& peer, uint64_t token, uint64_t at, uint64_t now) {
    shared.Sent(peer.Connection(),token,at,peer.History(),now);
}
// My own new step, whichever command made it.
static void RememberOwn() {
    shared.NewEdit(g_editor.undo.back().at);
    TrimShared();
}
// A step that cannot be reversed would block everything older. Offer to skip it
// with a second, separate press. The first moment ignores a repeated key.
struct SkipOffer {
    uint64_t operation = 0, from = 0, until = 0;
    bool redo = false;
    const char* why = nullptr;
};
static SkipOffer skip;
static void RefuseShared(uint64_t operation, bool redo, const char* why, uint64_t now) {
    skip = {operation,now+600,now+10000,redo,why};
    Say("%s",why);
}
static crew::Wire::Peer* LivePeer(uint64_t connection) {
    for (auto& w : wire.peers) if (w.live && w.Connection() == connection) return &w;
    return nullptr;
}
// The owner's latest project or permission is still arriving.
static bool Behind(const crew::Wire::Peer& w, uint64_t version) { return w.Updating() || w.Version() < version; }
// A press that found that project behind. It gets the same fixed wait as a request.
struct UpdateWait { uint64_t connection = 0, operation = 0, version = 0, since = 0; };
static UpdateWait updateWait;
static void CheckUpdateWait() {
    if (!updateWait.operation) return;
    const auto* w = LivePeer(updateWait.connection);
    if (w && Behind(*w,updateWait.version)) return;
    // It caught up, so the next press must reverse the step instead of skipping it.
    if (skip.operation == updateWait.operation) skip = {};
    updateWait = {};
}
// End waits that ran out. Trim only when an earlier beta's edit starts to count.
static bool ExpireShared(uint64_t now) {
    const auto expired = shared.Expire([](uint64_t c) { return LivePeer(c) != nullptr; },now);
    if (expired.kept) TrimShared();
    return expired.late;
}
// True when the press is dealt with and my own project's history must not run.
template<class Link> static bool SharedHistory(Link& channel, bool redo, uint64_t now = GetTickCount64()) {
    ExpireShared(now);
    CheckUpdateWait();
    bool waiting = shared.Waiting();
    for (const auto& w : wire.peers) waiting |= w.live && w.steps.Pending();
    auto wait = [] { Say("%s",l10n::UiCrewHistoryWait.text[0]); return true; };
    if (waiting) return wait();
    const crew::History::Entry* late = nullptr;
    switch (NextHistory(redo,&late)) {
    case NextStep::Theirs: Say("%s",l10n::UiCrewHistoryTheirs.text[0]); return true;
    case NextStep::Shared: case NextStep::Unanswered: break;
    default: return false;
    }
    auto& steps = redo ? shared.redo : shared.undo;
    const auto step = late ? *late : steps.back();
    auto refuse = [&](const l10n::Message& why) { RefuseShared(step.operation,redo,why.text[0],now); return true; };
    if (skip.operation == step.operation && skip.redo == redo && now < skip.until) {
        if (now < skip.from) { Say("%s",skip.why); return true; }
        skip = {};
        if (late) shared.Skip(step.operation);
        else steps.pop_back();
        Say("%s",late || step.unsure ? l10n::UiCrewHistorySkippedUnknown.text[0] : l10n::UiCrewHistorySkipped.text[0]);
        return true;
    }
    // Never ask again for a step whose outcome is unknown.
    if (late) return refuse(l10n::UiCrewHistoryNoAnswer);
    auto* w = LivePeer(step.connection);
    if (!w) return refuse(l10n::UiCrewHistoryLost);
    if (!w->History()) return refuse(l10n::UiCrewHistoryOld);
    if (Behind(*w,step.version)) {
        // One wait per owner, so skipping a step does not start another for the one below it.
        updateWait = {step.connection,step.operation,step.version,
                      updateWait.connection == step.connection ? updateWait.since : now};
        if (now < updateWait.since || now-updateWait.since < crew::History::kWait) return wait();
        return refuse(l10n::UiCrewHistoryBehind);
    }
    const auto p = std::find_if(peers.begin(),peers.end(),[&](const auto& x) { return x.connection == step.connection; });
    if (!g_independent || !RoleMatches() || p == peers.end() || EditPeer(*p) != w) return refuse(l10n::UiCrewHistoryLost);
    crew::PointEdit ask;
    ask.kind = redo ? crew::PointEdit::Redo : crew::PointEdit::Undo;
    ask.operation = step.operation;
    uint64_t token = 0;
    if (!wire.RequestEdit(channel,p->id,p->bytes,ask,&token)) {
        Say("%s",l10n::UiCrewSendFailed.text[0]);
        return true;
    }
    shared.Ask(redo,token,independent::HistoryStamp(),now);
    DebugAction("debug_point_request",mapview::MapEvent{redo ? mapview::MapEvent::Redo : mapview::MapEvent::Undo});
    PointEditSent(p->data.player);
    return true;
}
static void SettleShared(uint64_t now) {
    using Change = crew::History::Change;
    for (auto& w : wire.peers) for (const auto& a : w.TakeResults()) {
        const bool redo = std::any_of(shared.redo.begin(),shared.redo.end(),[&](const auto& e) { return e.request == a.token; });
        const auto r = shared.Settle(w.Connection(),a.token,a.reply == crew::Wire::Reply::Accepted,a.version);
        // An answer changes what this step is. Never skip it on an offer made before that.
        if (r.change != Change::None && skip.operation == r.operation) skip = {};
        switch (r.change) {
        case Change::Edited: {
            // My Redo ends here, as after any new edit. Snapshots below the newest
            // dropped one go too. Another player's newer withdrawn step stays theirs.
            auto& own = g_editor.redo;
            auto last = own.end();
            for (auto i = own.begin(); i != own.end(); ++i) if (!i->withdrawn && i->at < r.at) last = i;
            if (last != own.end()) own.erase(own.begin(),last+1);
            break;
        }
        case Change::EditDeclined: Say("%s",l10n::UiCrewDeclined.text[0]); break;
        case Change::Undone: Say("%s",l10n::UiCrewHistoryUndone.text[0]); break;
        case Change::Redone: Say("%s",l10n::UiCrewHistoryRedone.text[0]); break;
        case Change::Refused:
            // Offer a skip only when the next press would reach this step.
            if (const auto& steps = redo ? shared.redo : shared.undo; NextHistory(redo) != NextStep::Shared ||
                steps.back().operation != r.operation) { Say("%s",l10n::UiCrewDeclined.text[0]); break; }
            RefuseShared(r.operation,redo,a.reply == crew::Wire::Reply::NotLatest ?
                l10n::UiCrewHistoryChanged.text[0] : l10n::UiCrewHistoryDeclined.text[0],now);
            break;
        // The player already moved on. Report it and leave their history alone.
        case Change::SkippedApplied: Say("%s",l10n::UiCrewHistoryLate.text[0]); break;
        default: break;
        }
        if (r.change == Change::Edited || r.change == Change::Undone || r.change == Change::Redone) TrimShared();
    }
    // Answers that arrived in time come first.
    if (ExpireShared(now)) Say("%s",l10n::UiCrewHistoryTimeout.text[0]);
    CheckUpdateWait();
}

template<class Link> static bool RequestPointEdit(Link& channel, int owner, const mapview::MapEvent& e,
                                                  uint64_t now = GetTickCount64()) {
    const auto p = std::find_if(peers.begin(),peers.end(),[&](const auto& r){ return r.data.player==owner; });
    const auto name = Name(owner);
    auto* peer = p==peers.end() ? nullptr : EditPeer(*p);
    if (!g_independent || !RoleMatches() || !peer) {
        Say("%s owns this. Ask them to allow editing in Multiplayer.",name.c_str());
        return false;
    }
    crew::PointEdit change;
    if (!PointRequest(e,owner,change)) {
        Say("Choose unlocked elements from one shared project. Locks and project management stay with the owner.");
        return false;
    }
    if (shared.Full(peer->Connection())) {
        Say("%s",l10n::UiCrewHistoryFull.text[0]);
        return false;
    }
    auto stepped = [&] {
        if (peer->steps.Pending() && !peer->steps.order) peer->steps.order = independent::HistoryStamp();
        return true;
    };
    if (e.kind==mapview::MapEvent::Heights && change.kind==crew::PointEdit::Height) {
        if (peer->StepHeight(change,e.y,now)) return stepped();
        Say("%s",l10n::UiCrewDeclined.text[0]);
        return false;
    }
    if (e.widthStep) {
        if (peer->StepWidth(change,e.widthStep,e.leftLane,now)) return stepped();
        Say("%s",l10n::UiCrewDeclined.text[0]);
        return false;
    }
    // A typed height, ground snap or deletion of this point supersedes its
    // unsent steps. Don't race an unrelated edit against the same revision.
    if (peer->steps.Pending()) {
        if (!peer->steps.SamePoint(change) || (change.kind!=peer->steps.target.kind && change.kind!=crew::PointEdit::Delete)) {
            Say("%s",l10n::UiCrewDeclined.text[0]);
            return false;
        }
        peer->steps = {};
    }
    uint64_t token = 0;
    if (!wire.RequestEdit(channel,p->id,p->bytes,change,&token)) {
        Say("Could not send the edit. Check the connection and select the point again.");
        return false;
    }
    RememberSent(*peer,token,independent::HistoryStamp(),now);
    DebugAction("debug_point_request",e);
    PointEditSent(owner);
    return true;
}

template<class Link> static void FlushEditSteps(Link& channel, uint64_t now) {
    for (auto& w : wire.peers) if (w.steps.Pending()) {
        const auto p = std::find_if(peers.begin(),peers.end(),[&](const auto& r){ return r.id==w.id; });
        if (!g_independent || g_follow || !RoleMatches() || p==peers.end() || EditPeer(*p)!=&w ||
            w.steps.Expired(now)) {
            w.CancelSteps();
            continue;
        }
        if (!w.steps.Due(now)) continue;
        const auto steps = std::exchange(w.steps,{});
        uint64_t token = 0;
        if (!wire.RequestEdit(channel,p->id,p->bytes,steps.target,&token)) {
            Say("%s",l10n::UiCrewSendFailed.text[0]);
            continue;
        }
        RememberSent(w,token,steps.order ? steps.order : independent::HistoryStamp(),now);
        const int owner = p->data.player;
        using E=mapview::MapEvent;
        using P=crew::PointEdit;
        const auto& t=steps.target;
        E e{t.kind==P::Height ? E::Heights : t.kind==P::WholeRoadWidth ? E::WholeRoadWidth :
            t.kind==P::SegmentWidth ? E::SegmentWidth : E::SegmentSides};
        const int area=(owner+1)*crew::kSlotSpan+t.area;
        const auto offset=uint32_t(owner+1)*crew::kIdSpan;
        if (t.point) { e.refs={{area,offset+t.point}}; e.y=steps.delta; }
        else {
            for (const auto& r:t.targets) e.refs.push_back({area,offset+r.id});
            e.x=t.x; e.z=t.z; e.value=t.value;
        }
        DebugAction("debug_point_request",e);
        PointEditSent(owner);
    }
}

static bool Shareable(const independent::Project& after) {
    crew::Shared check;
    return crew::Unpack(crew::Pack({Player(),siteNow,ProjectSettings(),stake::g_padMaxEdge,after}),check);
}

static bool ReadyForPeer(int player) {
    if (!sharing || !wire.AllowsEdits() || !ReadyToShare(player) || !g_independent || !g_projectLoaded || g_follow || g_typing || g_importBusy || g_clearBusy ||
        g_map.gameBake || g_map.pen.kind || g_map.pendingPen || g_map.drag.on || g_map.all.on ||
        g_map.profileDragging || g_map.box.on || !g_site) return false;
    const auto revision = projectRevision;
    return PrepareProjectMutation() && projectRevision==revision && ReadyToShare(player) &&
           sharing && sharing->path==g_projectPath;
}
// Commit through the ordinary editor and leave this player's own view alone.
static bool CommitForPeer(const mapview::MapEvent& e) {
    const auto selected = independent::At(g_design,g_stake);
    const auto page = g_map.legendPage;
    const int last = g_lastProjectArea;
    if (!ProjectEdit(e,true)) return false;
    g_stake=independent::Index(g_design,selected);
    g_map.legendPage=page;
    g_lastProjectArea=last;
    DebugAction("debug_point_accepted",e);
    return true;
}
static bool ApplyPointEdit(int player, const crew::PointEdit& t, independent::Origin from = {}) {
    using E = mapview::MapEvent;
    using P = crew::PointEdit;
    if (!t.Valid() || t.History() || !ReadyForPeer(player)) return false;
    const auto* f = independent::Group(g_editor.project,t.area);
    if (t.kind==P::NewElement) {
        if (f || t.element!=g_editor.project.nextElementId || t.area!=independent::FirstFreeSlot(g_editor.project)) return false;
    } else if (!f || f->elementId!=t.element || g_editor.project.locks.contains(t.element) ||
        (f->shapedPad && t.kind<=P::Delete)) return false;
    E e;
    e.area=t.area;
    e.elementId=t.element;
    e.x=t.x; e.z=t.z; e.y=t.y;
    if (t.point) {
        e.refs={{t.area,t.point}};
        e.stake=independent::Index(g_design,e.refs.front());
        if (e.stake==kNoStake) return false;
    }
    switch (t.kind) {
    case P::Add: case P::Insert:
        e.kind=E::Add; e.road=!f->pad;
        if (t.kind==P::Insert) e.value="insert";
        break;
    case P::Height: e.kind=E::SetHeight; break;
    case P::Move: e.kind=E::Move; break;
    case P::Delete:
        if (f->pts.size()<=1) return false;
        e.kind=E::Delete;
        break;
    default: if (!OwnerDesignEvent(t,e)) return false; break;
    }
    if (!CommitForPeer(e)) return false;
    g_editor.undo.back().origin=from;
    Say("Shared edit saved. Use Undo in S&D points to reverse it.");
    return true;
}
// Another player asks to reverse or restore their own edit. The wire has already
// matched their connection, grant and this exact revision. Require the edit to be
// the newest step here too, so a snapshot can never carry anyone else's work with it.
static crew::Wire::Reply ApplyPointHistory(int player, const crew::PointEdit& t, uint64_t connection) {
    using Reply = crew::Wire::Reply;
    if (!t.Valid() || !t.History() || !connection || !ReadyForPeer(player)) return Reply::Declined;
    const bool redo = t.kind==crew::PointEdit::Redo;
    const auto& steps = redo ? g_editor.redo : g_editor.undo;
    if (steps.empty() || steps.back().origin != independent::Origin{connection,t.operation} ||
        (redo && !steps.back().withdrawn)) return Reply::NotLatest; // an owner's own Undo stands
    if (steps.back().locks != g_editor.project.locks ||
        !independent::LocksPreserved(g_editor.project,steps.back())) return Reply::Declined;
    if (!CommitForPeer(mapview::MapEvent{redo ? mapview::MapEvent::Redo : mapview::MapEvent::Undo})) return Reply::Declined;
    if (!redo) g_editor.redo.back().withdrawn=true;
    Say("%s",l10n::UiCrewHistoryPeer.text[0]);
    return Reply::Accepted;
}

static void ProcessPointEdits(int player, uint64_t now) {
    for (auto& p : wire.peers) if (p.Rejected())
        Say("Edit declined. Check the latest project, locks and sharing.");
    SettleShared(now);
    uint64_t from;
    crew::PointEdit change;
    if (!wire.TakeEdit(from,change)) return;
    const auto [connection,operation] = wire.Taken(from);
    using Reply = crew::Wire::Reply;
    const auto reply = change.History() ? ApplyPointHistory(player,change,connection) :
        ApplyPointEdit(player,change,{connection,operation}) ? Reply::Accepted : Reply::Declined;
    if (reply == Reply::Accepted) Publish(player);
    wire.AnswerEdit(link,from,reply);
}
} // namespace crewpoints
