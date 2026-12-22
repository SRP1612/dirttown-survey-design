// #67. Partition a fitted, open roadway without refitting any of its bends.
// The input is one continuous set of station pairs, even when it exceeds a colour.
#pragma once
#include "bake.h"
#include "design_tools.h"

namespace bake_sections {
struct Part {
    int colour;
    size_t end; // exclusive cumulative stake count, in road order
    bool operator==(const Part&) const = default;
};
struct Pad {
    std::vector<bake::Pt> points;
    bake::Tin tin;
};
struct Plan {
    std::vector<Pad> pads;
    std::string error;
    std::vector<gap::Pt> conflict;
};

// A native pad may fill extra ground outside a bend. Inside the road, require
// both halves of every span, including the two short spans at each join.
inline bool Covered(const Pad& pad) {
    std::vector<int> halves(pad.points.size()/2-1);
    for (const auto& tri : pad.tin.tri) {
        const auto [lo,hi]=std::minmax({pad.points[tri[0]].pair,pad.points[tri[1]].pair,pad.points[tri[2]].pair});
        if (hi==lo+1) ++halves[lo];
    }
    return std::all_of(halves.begin(),halves.end(),[](int n){return n==2;});
}

inline Plan Divide(const bank::Surface& surface, double width, std::vector<bake::Pt> pairs,
                   double gapM, std::vector<gap::Pt> occupied, size_t colours) {
    constexpr size_t cap = dtools::kMaxSticks/2;
    const size_t n=pairs.size()/2;
    if (surface.closed || n<2 || pairs.size()%2 || !(gapM>0)) return {{},"Choose an open road with two complete edge pairs."};
    // Each cut adds one pair to each neighbouring pad.
    const size_t minimum=std::max<size_t>(1,(n-2 + cap-3)/(cap-2));
    if (minimum>colours || colours>8)
        return {{},"Need at least "+std::to_string(minimum)+" empty, unlocked colours. Available: "+std::to_string(colours)+"."};
    int hit=-1;
    auto reserve = [&](bake::Pt& p) {
        p.x=float(p.x); p.z=float(p.z);
        if (!dtools::NativePointInRange(p.x,p.z,p.y)) return false;
        hit=gap::TooClose(occupied,gapM,p.x,p.z);
        if (hit>=0) return false;
        occupied.push_back({p.x,p.z});
        return true;
    };
    for (size_t i=0;i<pairs.size();++i) {
        auto& p=pairs[i];
        if (reserve(p)) continue;
        if (hit<0) return {{},"Edge pair #"+std::to_string(i/2+1)+" is outside game limits."};
        return {{},"Edge pair #"+std::to_string(i/2+1)+" and the marked stake",{{p.x,p.z},occupied[hit]}};
    }

    // Never duplicate the two end stakes. Insert staggered cross-sections on
    // the same two edge chords, far enough apart for the game's global gap.
    using Join = std::array<bake::Pt,4>;
    auto join = [&](size_t cut, Join& seam) {
        const size_t i=2*cut;
        double len=1e30;
        for (size_t side=0;side<2;++side) {
            const auto &a=pairs[i-2+side], &b=pairs[i+side];
            len=std::min(len,std::hypot(b.x-a.x,b.z-a.z));
        }
        if (len < 3*(gapM+gap::kMargin)) return false;
        for (size_t j=0;j<4;++j) {
            const auto &a=pairs[i-2+j%2], &b=pairs[i+j%2];
            const double t=.5+(j<2 ? .5 : -.5)*(gapM+gap::kMargin)/len;
            seam[j]={std::lerp(a.x,b.x,t),std::lerp(a.z,b.z,t),std::lerp(a.y,b.y,t),0,a.left};
            if (!reserve(seam[j])) return false;
        }
        return true;
    };

    Plan plan;
    int budget=128; // bound triangulations on the frame thread, including failed alternatives
    std::string reason="No room for overlapping end stakes.";
    size_t farthest=0;
    auto search = [&](auto&& self, size_t begin, size_t left, const Join* previous) -> bool {
        const size_t first=previous ? 1 : 0;
        if (n-begin+first+2*(left-1)>left*cap) return false;
        const size_t maxEnd=left==1 ? n : std::min(n-(left-1),begin+cap-first-1);
        for (size_t end=maxEnd; end>begin && budget>0; --end) {
            if (left==1 && end!=n) break;
            if (left>1 && n-end+1+2*(left-2)>(left-1)*cap) break;
            const auto before=occupied.size();
            Join seam{};
            if (end<n && !join(end,seam)) { occupied.resize(before); continue; }
            Pad pad;
            auto& p=pad.points;
            if (previous) p.insert(p.end(),previous->begin()+2,previous->end());
            p.insert(p.end(),pairs.begin()+2*begin,pairs.begin()+2*end);
            if (end<n) p.insert(p.end(),seam.begin(),seam.begin()+2);
            for (size_t i=0;i<p.size();++i) { p[i].pair=int(i/2); p[i].y=dtools::NativeMark(p[i].y); }
            --budget;
            pad.tin=bake::PadTin(p);
            const auto check=bake::Verify(surface,p,pad.tin,width,.02,surface.roadStart,
                                          surface.roadEnd>0 ? surface.roadEnd : surface.total);
            if (check.ok && Covered(pad)) {
                plan.pads.push_back(std::move(pad));
                if (end==n || self(self,end,left-1,&seam)) return true;
                plan.pads.pop_back();
            } else if (begin>=farthest) {
                farthest=begin;
                reason=check.ok ? "Incomplete game coverage." : check.why;
            }
            occupied.resize(before);
        }
        return false;
    };
    for (size_t count=minimum;count<=colours && count<=n && budget>0;++count)
        if (search(search,0,count,nullptr)) return plan;
    return {{},"No complete fit using "+std::to_string(colours)+" colour(s). "+
        (budget ? reason : "Preview search limit reached.")+" Try a shorter section."};
}
} // namespace bake_sections
