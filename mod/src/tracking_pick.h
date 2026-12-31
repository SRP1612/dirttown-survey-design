// tracking_pick.h - what Ctrl+T tracks. The selected road or pad wins while the cutting edge is on it.
// Otherwise the one road or pad under the whole edge. Included by survey_design.cpp.

static bool g_trackUnderBlade = settings_spec::TrackUnderBlade(settings_spec::Values{}.trackTarget);
static slots::Mask HiddenElements();

struct TrackingPick {
    enum class State { None, Found, Overlap };
    State state = State::None;
    size_t feature = SIZE_MAX;
    bool selected = false;   // the selection already was the answer
    std::string names;       // the surfaces that overlap
    int slope=0;             // +cut, -fill
};
static road_slope::Settings SlopeSettings() { return {g_cutSlope,g_fillSlope,g_slopeReach}; }
static const eg::Grid* SlopeGround() {
    if (const auto* grid=coop::SharedGround()) return grid;
    return !g_egLoading && !g_egOn && g_eg.Result().Valid() ? &g_eg.Result() : nullptr;
}
static bool SlopeUnder(const trial::Run& run,const trial::Edge& e,int& side,int& direction) {
    const auto* grid=SlopeGround();
    trial::Errors errors;
    return grid && !g_pass.source && trial::SlopeBlade(run,*grid,SlopeSettings(),e,side,direction,errors);
}
static std::string TrackingName(size_t feature) {
    const auto& f = g_design.f[feature];
    return g_independent && !crew::Foreign(f.elementId) ? f.Code() : f.name;   // P4:R01 for a shared one
}
static size_t SelectedFeature() {
    size_t feature, point;
    return g_design.At(g_stake,&feature,&point) ? feature : SIZE_MAX;
}
template<class Links> static auto LinkOf(const Links& links, size_t feature) {
    return feature < links.size() ? links[feature] : nullptr;
}
static bool CentreOver(const TrackingTarget& t, double x, double z) {
    double y;
    if (!t.road) return stake::PadTop(g_design.f[t.feature],x,z,&y);
    if (const auto pad=LinkOf(g_proj.pads,t.feature)) return pad->Height(x,z,&y);
    if (const auto fork=LinkOf(g_proj.forks,t.feature)) return fork->Height(x,z,&y);
    bank::Where w;
    return bank::Locate(*t.road,x,z,&w) && junction::Road::ContainsAt(*t.road,ElementWidth(t.road->area),w,x,z,0);
}
// Snapshot both directions once at arming. Only a unique, level-matched continuation at
// an open end qualifies. Separate crossings and explicit junction fits keep their own rules.
static void ConnectTrackingRoads(trial::Run& run, double halfBlade) {
    if (run.slope.grid || run.directPad || run.pad || run.fork || run.road.closed || g_pass.source ||
        run.road.feature>=g_design.f.size() || g_design.f[run.road.feature].pts.size()<2) return;
    const auto hidden=HiddenElements();
    auto chain=std::make_shared<trial::RoadChain>();
    chain->parts.push_back({run.road,0,1});
    chain->parts.back().element=g_design.f[run.road.feature].elementId;
    for (const bool forward : {true,false}) {
        size_t index=0;
        for (;;) {
            const auto& part=chain->parts[index];
            const auto& road=part.road;
            const bool end=forward==(part.direction>0);
            const auto& pts=g_design.f[road.feature].pts;
            const auto& joint=end ? pts.back() : pts.front();
            const bank::Surface* next=nullptr;
            bool reverse=false;
            for (const auto& candidate : g_bank) {
                const auto fi=candidate.feature;
                if (fi==road.feature || fi>=g_design.f.size() || g_design.f[fi].pts.size()<2 ||
                    candidate.closed || candidate.total<=0 || hidden.Has(g_design.f[fi].area) ||
                    LinkOf(g_proj.pads,fi) || LinkOf(g_proj.forks,fi) || g_joinErrors.count(fi)) continue;
                const auto& other=g_design.f[fi].pts;
                const auto matches=[&](const stake::P& p) {
                    return std::hypot(p.x-joint.x,p.z-joint.z)<=selection::stackGap;
                };
                const bool front=matches(other.front()), back=matches(other.back());
                if (!front && !back) continue;
                if (next || (front && back)) { next=nullptr; break; }
                next=&candidate; reverse=back;
            }
            if (!next || std::any_of(chain->parts.begin(),chain->parts.end(),[&](const auto& p) {
                return p.road.feature==next->feature;
            })) break;
            const double a=end ? road.total : 0, b=reverse ? next->total : 0;
            double ax,az,ay,tx,tz,bx,bz,by,ux,uz;
            const double sign=end==reverse ? -1 : 1;
            if (!bank::At(road,a,&ax,&az,&ay,&tx,&tz) || !bank::At(*next,b,&bx,&bz,&by,&ux,&uz) ||
                std::hypot(ax-bx,az-bz)>selection::stackGap || sign*(tx*ux+tz*uz)<=0) break;
            auto continuous=[&](double off) {
                return std::abs(ay+bank::Rise(road,a,off)-by-bank::Rise(*next,b,sign*off))<=.05;
            };
            if (!continuous(0) || !continuous(halfBlade) || !continuous(-halfBlade)) break;
            const double direction=part.direction*sign;
            chain->parts.push_back({*next,part.origin+a*part.direction-b*direction,direction,index,reverse});
            index=chain->parts.size()-1;
            chain->parts.back().road.halfWidth=ElementWidth(next->area)/2;   // its owner's width
            chain->parts.back().element=g_design.f[next->feature].elementId;
        }
    }
    if (chain->parts.size()>1) run.chain=std::move(chain);
}
static size_t ElementFeature(uint32_t element) {
    for (size_t i=0; element && i<g_design.f.size(); ++i) if (g_design.f[i].elementId==element) return i;
    return SIZE_MAX;
}
// Any player can edit any road in the chain. Tracking holds a snapshot, so every road must still match it.
static bool SameTrackingChain(const trial::Run& run) {
    return std::all_of(run.chain->parts.begin(),run.chain->parts.end(),[&](const auto& part) {
        const auto fi=ElementFeature(part.element);
        if (fi==SIZE_MAX || g_joinErrors.count(fi)) return false;
        const auto* road=ProjectRoad(fi);
        return road && SameRoad(ProjectRun(*road),trial::Run{run.site,run.machine,part.road});
    });
}
// Several surfaces can lie under one blade. Linked ones are a single design there, so choose within them.
// Anything else stays the player's choice: the blade moves as soon as tracking starts.
static TrackingPick PickTrackingTarget(const trial::Edge& e, bool teeth=false) {
    struct Under { size_t feature; bool pad, own; double distance; trial::Errors errors; };
    TrackingPick pick;
    bool overTop=false;
    auto covers = [&](size_t i, Under& u) {
        const auto t=TargetFor(i);
        if (!t.error.empty() || !CentreOver(t,e.x,e.z)) return false;
        overTop=true;
        auto run=t.Snapshot();
        if (t.road && !teeth) run.tipAllowance=contour::BladeTipAllowance(e.width);
        if (!trial::Sample(run,e,0,&u.errors)) return false;
        u.feature=i; u.pad=!t.road; u.own=true; u.distance=0;
        bank::Where w;
        if (t.road && bank::Locate(*t.road,e.x,e.z,&w)) {
            u.own=junction::Road::ContainsAt(*t.road,ElementWidth(t.road->area),w,e.x,e.z,0);
            u.distance=w.d;
        }
        return true;
    };
    if (!trial::Valid(e)) return pick;
    Under u;
    const size_t selected=SelectedFeature();
    if (selected!=SIZE_MAX && covers(selected,u)) return {TrackingPick::State::Found,selected,true,{}};
    const auto hidden=HiddenElements();
    std::vector<Under> under;
    for (size_t i=0; i<g_design.f.size(); ++i) {
        const auto& f=g_design.f[i];
        if (i==selected || (f.area>=0 && hidden.Has(f.area)) || !covers(i,u)) continue;
        // Roads in one junction network share a surface. Keep the one the blade is on.
        const auto fork=u.pad ? nullptr : LinkOf(g_proj.forks,i);
        const auto same=std::find_if(under.begin(),under.end(),[&](const Under& o) {
            return fork && !o.pad && LinkOf(g_proj.forks,o.feature)==fork;
        });
        if (same==under.end()) under.push_back(u);
        else if (u.own!=same->own ? u.own : u.distance<same->distance) *same=u;
    }
    const auto pad=std::find_if(under.begin(),under.end(),[](const Under& o) { return o.pad; });
    if (under.size()>1 && pad!=under.end()) {
        const Under base=*pad;
        const auto id=g_design.f[base.feature].elementId;
        const bool joined=id && std::all_of(under.begin(),under.end(),[&](const Under& o) {
            if (o.feature==base.feature) return true;
            const auto link=o.pad ? nullptr : LinkOf(g_proj.pads,o.feature);
            constexpr float same=.05f;
            return link && link->pad.elementId==id && std::abs(o.errors.centre-base.errors.centre)<=same &&
                std::abs(o.errors.plus-base.errors.plus)<=same && std::abs(o.errors.minus-base.errors.minus)<=same;
        });
        // One joined road includes the pad and its approach. With several, no approach is the obvious one.
        if (joined) {
            if (under.size()==2) under={under[0].pad ? under[1] : under[0]};
            else under={base};
        }
    }
    if (under.size()==1) return {TrackingPick::State::Found,under[0].feature,false,{}};
    // A slope never steals a top, even when that top refuses a blade tip.
    if (under.empty() && !overTop && !g_pass.source && SlopeSettings().Enabled() && SlopeGround()) {
        for (size_t i=0;i<g_design.f.size();++i) {
            const auto& f=g_design.f[i];
            if (f.pad || (i!=selected && f.area>=0 && hidden.Has(f.area))) continue;
            const auto t=TargetFor(i);
            bank::Where w;
            if (!t.error.empty() || !t.road || !bank::Locate(*t.road,e.x,e.z,&w) ||
                !junction::Road::ContainsAt(*t.road,g_roadWidth,w,e.x,e.z,g_slopeReach)) continue;
            int side=0,direction=0;
            if (!SlopeUnder(t.Snapshot(),e,side,direction)) continue;
            if (i==selected) return {TrackingPick::State::Found,i,true,{},direction};
            pick.slope=direction;
            under.push_back({i,false,false,0,{}});
        }
        if (under.size()==1) return {TrackingPick::State::Found,under.front().feature,false,{},pick.slope};
    }
    if (under.empty()) return pick;
    pick.state=TrackingPick::State::Overlap;
    for (size_t i=0; i<under.size() && i<3; ++i) pick.names+=(i ? " / " : "")+TrackingName(under[i].feature);
    if (under.size()>3) pick.names+=" ...";
    return pick;
}
// For the refusal: the closest surface that could be tracked. 0 metres means only an end hangs outside.
static size_t NearestTrackingTarget(const trial::Edge& e, double* distance) {
    size_t best=SIZE_MAX;
    *distance=INFINITY;
    const auto hidden=HiddenElements();
    for (size_t i=0; i<g_design.f.size(); ++i) {
        const auto& f=g_design.f[i];
        if (f.area>=0 && hidden.Has(f.area)) continue;
        const auto t=TargetFor(i);
        if (!t.error.empty()) continue;
        double d=0;
        if (!CentreOver(t,e.x,e.z)) {
            const auto run=t.Snapshot();
            if (t.road) d=trial::OutsideRoad(run,e).centre;
            else {
                d=INFINITY;
                for (const auto& [a,b] : run.directPad->boundary) {
                    const auto& p=f.pts[a];
                    const double dx=f.pts[b].x-p.x, dz=f.pts[b].z-p.z, len=dx*dx+dz*dz;
                    const double at=len>0 ? std::clamp(((e.x-p.x)*dx+(e.z-p.z)*dz)/len,0.,1.) : 0;
                    d=std::min(d,std::hypot(e.x-p.x-at*dx,e.z-p.z-at*dz));
                }
            }
            if (!(d>0)) continue;    // not measurable
        }
        if (d<*distance) { *distance=d; best=i; }
    }
    return best;
}
static bool SayNearestTarget(const trial::Edge& e, size_t except=SIZE_MAX) {
    double d;
    const auto closest=NearestTrackingTarget(e,&d);
    if (closest==SIZE_MAX || closest==except) return false;
    if (d>0) Say("No road or pad is under the blade. The nearest is %s, %.1f %s away.",
                 TrackingName(closest).c_str(),readout::Length(d),readout::Unit());
    else Say("Part of the blade is outside %s. Move the whole blade onto it.",TrackingName(closest).c_str());
    return true;
}
// Select the picked surface, at its point nearest the blade, so the map, slip and target checks agree.
static void SelectTrackingTarget(size_t feature, const trial::Edge& e) {
    size_t start=0;
    for (size_t i=0; i<feature; ++i) start+=g_design.f[i].pts.size();
    double best=INFINITY;
    const auto& pts=g_design.f[feature].pts;
    for (size_t i=0; i<pts.size(); ++i)
        if (const double d=std::hypot(pts[i].x-e.x,pts[i].z-e.z); d<best) { best=d; g_stake=start+i; }
}
// Called on the frame thread after CheckSeat validates the player's selection.
static void SyncTrackingRoad() {
    if (auto s=contour::active.load(); s && s->run->chain && s->HasSample()) {
        const auto armed=s->chainFeature.load();
        size_t feature=SIZE_MAX;
        for (const auto& part : s->run->chain->parts) if (part.road.feature==armed) feature=ElementFeature(part.element);
        trial::Edge e{};
        if (feature<g_design.f.size() && feature!=SelectedFeature() && trial::Pose(g_machine,&e)) {
            SelectTrackingTarget(feature,e);
            g_trackingElement=TrackingElement();
        }
    }
}
// What Ctrl+T would track now, for the slip. Measuring every surface each frame is wasted work.
struct TrackingPreview { TrackingPick pick; std::string name; bool edge=false; };
static const TrackingPreview& PreviewTrackingTarget() {
    static TrackingPreview view;
    static std::tuple<uint64_t,size_t,uint64_t,uintptr_t,bool,bool> last{UINT64_MAX,0,0,0,false,false};
    const std::tuple<uint64_t,size_t,uint64_t,uintptr_t,bool,bool> now{
        GetTickCount64()/200,g_stake,uint64_t(g_geomRev),g_machine,g_trackUnderBlade,g_independent};
    if (now==last) return view;
    last=now;
    view={};
    trial::Edge e{};
    view.edge=contour::Supported() && contour::Detect(g_machine)!=contour::Driver::None && vehicle_wizard::SeatEdge(e);
    if (!view.edge) return view;
    const auto selected=SelectedTrackingTarget();
    const bool usable=selected.error.empty();
    if (g_trackUnderBlade) {
        view.pick=PickTrackingTarget(e,vehicle_wizard::ui.machine==g_machine && vehicle_wizard::ui.estimatedTeeth);
        // An excavator can arm before its bucket reaches the design, on the selection.
        if (view.pick.state==TrackingPick::State::None && usable && calibration::ClassId(TrackingMachine())=="excavator")
            view.pick={TrackingPick::State::Found,selected.feature,true,{}};
    } else if (usable) {
        view.pick={TrackingPick::State::Found,selected.feature,true,{}};
        int side=0,direction=0;
        if (selected.road && !CentreOver(selected,e.x,e.z) && SlopeUnder(selected.Snapshot(),e,side,direction))
            view.pick.slope=direction;
    }
    if (view.pick.state==TrackingPick::State::Found) view.name=g_design.f[view.pick.feature].name;
    return view;
}
