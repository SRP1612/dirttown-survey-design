// crew_point_edits.h - shared map gestures become requests. Only the author's
// editor can write an S&D project, using its usual validation, persistence and Undo.
#pragma once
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
    if (e.refs.size() > 1 || owner < 0 || owner >= crew::kPlayers) return false;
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

static bool RequestPointEdit(int owner, const mapview::MapEvent& e) {
    const auto p = std::find_if(peers.begin(),peers.end(),[&](const auto& r){ return r.data.player==owner; });
    const auto name = Name(owner);
    if (!g_independent || !RoleMatches() || p==peers.end() || !Editable(*p)) {
        Say("%s owns this. Ask them to allow point edits in Multiplayer.",name.c_str());
        return false;
    }
    crew::PointEdit change;
    if (!PointRequest(e,owner,change)) {
        Say("Shared editing supports one point at a time. Add, move, change height or delete.");
        return false;
    }
    if (!wire.RequestEdit(link,p->id,p->bytes,change)) {
        Say("Could not send the edit. Check the connection and select the point again.");
        return false;
    }
    DebugAction("debug_point_request",e);
    PointEditSent(owner);
    return true;
}

static bool Shareable(const independent::Project& after) {
    crew::Shared check;
    return crew::Unpack(crew::Pack({Player(),siteNow,ProjectSettings(),stake::g_padMaxEdge,after}),check);
}

static bool ApplyPointEdit(int player, const crew::PointEdit& t) {
    using E = mapview::MapEvent;
    using P = crew::PointEdit;
    if (!t.Valid() || !sharing || !wire.AllowsEdits() || !ReadyToShare(player) ||
        !g_independent || !g_projectLoaded || g_follow || g_typing || g_importBusy || g_clearBusy ||
        g_map.gameBake || g_map.pen.kind || g_map.pendingPen || g_map.drag.on || g_map.all.on ||
        g_map.profileDragging || g_map.box.on || !g_site) return false;
    const auto revision = projectRevision;
    if (!PrepareProjectMutation() || projectRevision!=revision || !ReadyToShare(player) ||
        !sharing || sharing->path!=g_projectPath) return false;
    const auto* f = independent::Group(g_editor.project,t.area);
    if (!f || f->elementId!=t.element || f->shapedPad || g_editor.project.locks.contains(t.element)) return false;
    // No arbitrary MapEvent deserialization, creation of whole elements, or
    // deleting the last point. The owner's ID allocator handles insertion.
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
    default: return false;
    }
    const auto selected = independent::At(g_design,g_stake);
    const auto page = g_map.legendPage;
    const int last = g_lastProjectArea;
    if (!ProjectEdit(e,true)) return false;
    g_stake=independent::Index(g_design,selected);
    g_map.legendPage=page;
    g_lastProjectArea=last;
    DebugAction("debug_point_accepted",e);
    Say("Shared point edit saved. Use Undo in S&D points to reverse it.");
    return true;
}

static void ProcessPointEdits(int player) {
    for (auto& p : wire.peers) if (p.Rejected())
        Say("Point edit declined. Check the latest project, locks and sharing.");
    uint64_t from;
    crew::PointEdit change;
    if (!wire.TakeEdit(from,change)) return;
    if (ApplyPointEdit(player,change)) Publish(player);
    else wire.DeclineEdit(link,from);
}
} // namespace crewpoints
