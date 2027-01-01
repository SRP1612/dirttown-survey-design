// The wire carries design operations only. Resolve every target twice, in
// the displayed snapshot and then in the owner's current, unmerged project.
#pragma once
namespace crewpoints {
struct DesignTool {
    using E=mapview::MapEvent;
    using P=crew::PointEdit;
    E::Kind event;
    P::Kind wire;
    size_t minRefs, maxRefs;
};
static constexpr auto designTools=[] {
    using E=mapview::MapEvent;
    using P=crew::PointEdit;
    return std::to_array<DesignTool>({
        {E::WholeRoadWidth,P::WholeRoadWidth,1,1}, {E::SegmentWidth,P::SegmentWidth,2,2},
        {E::SegmentSides,P::SegmentSides,2,2}, {E::SegmentTaper,P::SegmentTaper,2,2},
        {E::RoadCrown,P::RoadCrown,1,1}, {E::LegCrossfall,P::LegCrossfall,2,2},
        {E::RoadStage,P::RoadStage,1,1}, {E::Radius,P::Radius,1,1}, {E::Bank,P::Bank,1,1},
        {E::SetBank,P::SetBank,1,1}, {E::SetGrade,P::SetGrade,1,1},
        {E::SetGradeRadius,P::SetGradeRadius,1,1}, {E::AutoGrade,P::AutoGrade,1,1},
        {E::RoadGrade,P::RoadGrade,2,1024}, {E::RampApply,P::RampApply,2,2},
        {E::MoveMany,P::MoveMany,2,1024}, {E::DeleteMany,P::DeleteMany,2,1024},
        {E::Heights,P::Heights,2,1024}, {E::SetHeight,P::SetHeight,2,1024},
        {E::Level,P::Level,1,1024}, {E::ToGround,P::ToGround,2,1024},
        {E::LoopRoad,P::LoopRoad,1,1}, {E::LoopStickLater,P::LoopStickLater,1,1},
        {E::PathConnect,P::PathConnect,2,2}, {E::PathBreak,P::PathBreak,2,2},
        {E::PathAutoSnap,P::PathAutoSnap,1,1}, {E::JoinFork,P::JoinFork,2,3},
        {E::DetachFork,P::DetachFork,1,1}, {E::JoinPad,P::JoinPad,1,1},
        {E::DetachPad,P::DetachPad,1,1}, {E::PadLength,P::PadLength,1,1},
        {E::NameColour,P::NameColour,0,0}, {E::RecolourElement,P::RecolourElement,0,0},
        {E::PadOutline,P::PadOutline,0,0}, {E::ContinueRoad,P::ContinueRoad,1,2},
        {E::PlantMany,P::PlantMany,0,0}, {E::PlaceCurveSticks,P::PlaceCurveSticks,1,1},
        {E::Clear,P::Clear,0,0}, {E::PlantMany,P::NewElement,0,0}
    });
}();
static bool RelatedTarget(const crew::PointEdit& t) {
    using P=crew::PointEdit;
    return t.kind==P::JoinPad || t.kind==P::DetachPad || t.kind==P::PadLength ||
           (t.kind==P::JoinFork && t.value=="segment");
}
static bool DesignRequest(const mapview::MapEvent& e,int owner,crew::PointEdit& out) {
    using E=mapview::MapEvent;
    const auto tool=std::find_if(designTools.begin(),designTools.end(),[&](auto t){return t.event==e.kind;});
    if (tool==designTools.end() || e.refs.size()<tool->minRefs || e.refs.size()>tool->maxRefs ||
        (e.area>=0 && crew::Owner(e.area)!=owner) || e.pts.size()>1024) return false;
    const int area=e.refs.empty() ? e.area : e.refs.front().area;
    const auto* f=independent::Group(view,area);
    const auto base=uint32_t(owner+1)*crew::kIdSpan;
    auto theirs=[&](uint32_t id){return id>base && id-base<crew::kIdSpan;};
    if (crew::Owner(area)!=owner || (f && !theirs(f->elementId))) return false;
    crew::PointEdit t;
    t.kind=tool->wire; t.area=area%crew::kSlotSpan;
    if (f) t.element=f->elementId-base;
    else {
        const auto* p=PeerOf(area);
        if (e.kind!=E::PlantMany || !p || !Editable(*p) || e.elementId ||
            t.area!=independent::FirstFreeSlot(p->data.project) || e.pts.size()<(e.road ? 2u : 3u)) return false;
        t.kind=crew::PointEdit::NewElement;
        t.element=p->data.project.nextElementId;
    }
    t.x=e.x; t.z=e.z; t.y=std::isnan(e.y) ? 0 : e.y;
    if (e.kind!=E::PlantMany) t.value=e.kind==E::NameColour ? e.name : e.value;
    if (RelatedTarget(t)) {
        if (!theirs(e.elementId)) return false;
        t.related=e.elementId-base;
    } else if (e.elementId && e.elementId!=t.element+base) return false;
    t.mode=uint8_t(e.fallMode);
    t.flags=uint8_t(e.slopePercent | (e.rough<<1) | (e.road<<2));
    if (e.kind==E::ToGround && e.ys.size()!=e.refs.size()) return false;
    for (const auto& r:e.refs) {
        if (crew::Owner(r.area)!=owner || !theirs(r.id) || independent::Index(g_design,r)==kNoStake) return false;
        t.targets.push_back({r.area%crew::kSlotSpan,r.id-base,e.kind==E::ToGround ? e.ys[t.targets.size()] : 0});
    }
    if (e.kind==E::Level && std::isnan(e.y)) {
        const auto* q=independent::Point(view,e.refs.front().id);
        if (!q) return false;
        t.y=q->y;
    } else if ((e.kind==E::Heights || e.kind==E::SetHeight || e.kind==E::RoadGrade) && !std::isfinite(e.y)) return false;
    for (const auto& q:e.pts) t.vertices.push_back({q.x,q.z,q.y});
    if (!t.Valid()) return false;
    out=std::move(t);
    return true;
}
static bool OwnerDesignEvent(const crew::PointEdit& t,mapview::MapEvent& e) {
    using P=crew::PointEdit;
    const auto tool=std::find_if(designTools.begin(),designTools.end(),[&](auto op){return op.wire==t.kind;});
    if (tool==designTools.end() || t.targets.size()<tool->minRefs || t.targets.size()>tool->maxRefs ||
        (!t.targets.empty() && t.targets.front().area!=t.area) || bool(t.related)!=RelatedTarget(t)) return false;
    auto& project=g_editor.project;
    e.kind=tool->event;
    e.rough=(t.flags&2)!=0; e.road=(t.flags&4)!=0;
    e.slopePercent=(t.flags&1)!=0; e.fallMode=stake::FallMode(t.mode);
    if (t.kind==P::NameColour) e.name=t.value;
    else e.value=t.value;
    if (t.related) e.elementId=t.related;
    if (t.kind==P::ContinueRoad ? t.vertices.size()!=2 :
        t.kind==P::NewElement ? (!t.value.empty() || t.vertices.size()<(e.road ? 2u : 3u)) :
        t.kind==P::PlantMany ? t.vertices.empty() : !t.vertices.empty()) return false;
    for (const auto& q:t.vertices) e.pts.push_back({q.x,q.z,q.y});
    std::set<uint32_t> ids;
    std::map<int,size_t> removed;
    for (const auto& r:t.targets) {
        const auto* f=independent::Group(project,r.area);
        if (!f || project.locks.contains(f->elementId) || !ids.insert(r.id).second ||
            independent::Index(g_design,{r.area,r.id})==kNoStake) return false;
        // Deleting an element requires the separate confirmed element action.
        if (t.kind==P::DeleteMany && ++removed[r.area]>=f->pts.size()) return false;
        e.refs.push_back({r.area,r.id});
        if (t.kind==P::ToGround) e.ys.push_back(r.height);
    }
    return true;
}
} // namespace crewpoints
