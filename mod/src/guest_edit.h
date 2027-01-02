// Included after the live Area reader. The editor plans against private vectors.
// Only the frame pump may submit a guest operation, after comparing live copies.
#pragma once
namespace guest_edit {
struct Colour {
    uint32_t mode = 1, next = 1;
    std::vector<stake::Stick> points;
    Area View() {
        auto b = reinterpret_cast<uintptr_t>(points.data());
        auto e = b + points.size()*sizeof(stake::Stick);
        return {mode, next, b, e, e};
    }
    bool Matches(const Colour& other) const {
        if (mode != other.mode || next != other.next || points.size() != other.points.size()) return false;
        for (size_t i=0; i<points.size(); ++i) {
            const auto& a = points[i];
            const auto& b = other.points[i];
            // Native height steps can use a fused multiply-add.
            if (a.id != b.id || a.x != b.x || a.z != b.z || a.base != b.base ||
                a.steps != b.steps || std::abs(a.mark-b.mark) > .0005f) return false;
        }
        return true;
    }
    bool Apply(const gfn::StickOp& op) {
        if (op.kind == gfn::kMode) { mode = op.road; return true; }
        if (op.kind == gfn::kPlant) {
            stake::Stick p{op.x, op.z, op.y, op.y, 0, next};
            if (points.size() >= dtools::kMaxSticks || next >= 1000000 || !stake::StickOk(p,next+1) ||
                std::abs(op.y) >= 10000) return false;
            points.push_back(p);
            ++next;
            return true;
        }
        for (auto i=points.begin(); i!=points.end(); ++i) if (i->id == op.id) {
            if (op.kind == gfn::kPull) { points.erase(i); return true; }
            if (op.kind != gfn::kSteps || op.steps < -100000 || op.steps > 100000) return false;
            i->steps = op.steps;
            i->mark = std::fma(float(op.steps), .02f, i->base);
            return stake::StickOk(*i,next) && std::abs(i->mark) < 10000;
        }
        return false;
    }
};
struct Copy {
    Colour groups[8];
    bool Read() {
        Area a[8]{};
        if (!g_areas || !AreasAt(g_areas,a,true)) return false;
        for (int i=0;i<8;++i) {
            auto& c = groups[i];
            c.mode = a[i].mode;
            c.next = a[i].next;
            c.points.resize((a[i].e-a[i].b)/sizeof(stake::Stick));
            if (!c.points.empty() && !CopySticks(a[i],c.points.data())) return false;
            std::vector<uint32_t> ids;
            ids.reserve(c.points.size());
            for (auto& p : c.points) {
                if (!p.id || !stake::StickOk(p,c.next)) return false;
                ids.push_back(p.id);
            }
            std::sort(ids.begin(),ids.end());
            if (std::adjacent_find(ids.begin(),ids.end())!=ids.end()) return false;
        }
        return true;
    }
    bool Matches(const Copy& other, unsigned mask) const {
        for (int i=0;i<8;++i) if ((mask & (1u<<i)) && !groups[i].Matches(other.groups[i])) return false;
        return true;
    }
    bool Room(const gfn::StickOp& op, double gap) const {
        for (auto& c : groups) for (auto& p : c.points)
            if (std::hypot(double(p.x)-op.x,double(p.z)-op.z) < gap) return false;
        return true;
    }
};
struct Replacement { int area; uint32_t from, to; };
struct Plan {
    mapview::CurvePlacement curve;
    Copy before, draft;
    std::vector<gfn::StickOp> ops;
    std::vector<Replacement> replacements;
    unsigned mask = 0, watch = 0;
    bool invalid = false;
    double gap = 0;
    bool Edit(const gfn::StickOp& op) {
        if (invalid || op.area >= 8) return false;
        auto& c = draft.groups[op.area];
        if (op.kind == gfn::kMode && c.mode == op.road) return true;
        if ((op.kind == gfn::kPlant && !draft.Room(op,gap)) || !c.Apply(op)) {
            invalid = true; // never send the prefix or a simulated rollback
            return false;
        }
        ops.push_back(op);
        mask |= 1u<<op.area;
        return true;
    }
    // Keep addresses stable for multi-select, grade and Undo. Convert pokes
    // into native operations only after the existing editor releases its pointers.
    bool Write(int area, stake::Stick* ptr, const stake::Stick& value) {
        if (area >= 0 && area < 8) for (auto& p : draft.groups[area].points) if (&p == ptr) {
            auto id = p.id;
            p = value;
            p.id = id;
            return true;
        }
        invalid = true;
        return false;
    }
    bool Finish() {
        if (invalid) return false;
        Copy simulation = before;
        for (const auto& op : ops) if (!simulation.groups[op.area].Apply(op)) return false;
        for (int i=0;i<8;++i) {
            auto& c = simulation.groups[i];
            auto append = [&](gfn::StickOp op) {
                op.area = uint8_t(i);
                if (!c.Apply(op)) return false;
                ops.push_back(op);
                mask |= 1u<<i;
                return true;
            };
            for (const auto& target : draft.groups[i].points) {
                auto it = std::find_if(c.points.begin(),c.points.end(),[&](auto& p){return p.id==target.id;});
                if (it == c.points.end()) return false;
                const auto old = *it;
                const bool move = old.x!=target.x || old.z!=target.z;
                if (!move && old.steps == target.steps && old.mark == target.mark) continue;
                uint32_t id = old.id;
                if (move) {
                    // No native move command. Never pull first to make room.
                    gfn::StickOp plant;
                    plant.kind = gfn::kPlant;
                    plant.x = target.x; plant.z = target.z; plant.y = target.base;
                    id = c.next;
                    if (!simulation.Room(plant,gap) || !append(plant)) return false;
                    replacements.push_back({i,old.id,id});
                }
                const float base = move ? target.base : old.base;
                const double n = base == target.base ? double(target.steps) :
                    std::round((double(target.mark)-base)/.02);
                if (!std::isfinite(n) || std::abs(n)>100000) return false;
                if (int(n) != (move ? 0 : old.steps)) {
                    gfn::StickOp height;
                    height.kind = gfn::kSteps; height.id = id; height.steps = int32_t(n);
                    if (!append(height)) return false;
                }
                if (move) {
                    gfn::StickOp pull;
                    pull.kind = gfn::kPull; pull.id = old.id;
                    if (!append(pull)) return false;
                }
            }
        }
        return true;
    }
};
static Plan* planning = nullptr;
} // namespace guest_edit

static bool EditAreas(uintptr_t p, Area* out, bool allowEmpty = false) {
    if (!guest_edit::planning) return AreasAt(p,out,allowEmpty);
    if (!p || p != g_areas) return false;
    bool any = false;
    for (int i=0;i<8;++i) {
        out[i] = guest_edit::planning->draft.groups[i].View();
        any |= out[i].b != out[i].e;
    }
    return any || allowEmpty;
}
static bool EditArea(int i, Area& a) {
    if (i<0 || i>=8) return false;
    if (guest_edit::planning) { a = guest_edit::planning->draft.groups[i].View(); return true; }
    if (dtg::g_b == &dtg::kStaging && !gfn::Sane(g_areas)) return false;
    return dtg::Rd(g_areas+size_t(i)*sizeof(Area), &a) && AreaRules(a);
}
static bool EditOperation(const gfn::StickOp& op) {
    return guest_edit::planning ? guest_edit::planning->Edit(op) : gfn::Edit(g_areas,op);
}
static void RebuildEditedArea(int area) {
    if (!guest_edit::planning) gfn::Rebuild(g_areas,area);
}
