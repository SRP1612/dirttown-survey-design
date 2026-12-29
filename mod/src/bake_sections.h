// #67. Partition a fitted, open roadway without refitting any of its bends.
// The input is one continuous set of station pairs, even when it exceeds a colour.
// DT-0425. The same for copied road points, which the game links by position: split
// where one colour would jump between the legs of a switchback.
#pragma once
#include "bake.h"
#include "design_tools.h"
#include <atomic>
#include <future>
#include <optional>
#include <system_error>
#include <thread>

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
    size_t required = 0; // colours the split needs, when known. Also set on a refusal.
    double extension = 0; // m the ends were continued to clear planted stakes
    bool start = false, end = false;
};
struct Chain {
    std::vector<std::vector<stake::P>> parts;
    std::string error;
    size_t required = 0;
};

constexpr size_t kGameColours = 8;
constexpr size_t kSnapColours = 5; // most a road that fits one colour may be split into

// Empty when the split may go ahead.
inline std::string ColourError(size_t required, size_t limit, size_t available) {
    if (required>limit && limit<kGameColours)
        return "This road needs at least "+std::to_string(required)+" colours. Automatic splits use up to "+
            std::to_string(limit)+". Available: "+std::to_string(available)+". Select a shorter section.";
    if (required>available || required>limit)
        return "Need at least "+std::to_string(required)+" empty, unlocked colours. Available: "+std::to_string(available)+".";
    return {};
}

using Section = std::pair<size_t,size_t>; // begin, end

// Runs check(i) for every i on a few cores and returns when all are done. check must only
// read shared data. Results never depend on which core finishes first.
template<class Check>
void OnCores(size_t count, Check check) {
    std::atomic<size_t> next{0};
    auto work=[&]{ for (size_t i; (i=next++)<count;) check(i); };
    std::vector<std::future<void>> helpers;
    const size_t cores=std::min<size_t>({8,count,std::max(2u,std::thread::hardware_concurrency())-1});
    try { while (helpers.size()+1<cores) helpers.push_back(std::async(std::launch::async,work)); }
    catch (const std::system_error&) {} // no thread to spare: the caller does the rest
    work();
    for (auto& h : helpers) h.get();
}

// Breadth first by colour count, so the first complete split is a smallest one.
// A shorter run of a safe section is not always safe, so every cut is checked.
// fits() gets a batch of sections and returns whether each is safe.
// Returns the section boundaries. `count` is the colours needed, or when the
// budget runs out the fewest not yet ruled out.
template<class CanCut, class Fits, class Spent>
std::vector<size_t> FewestSections(size_t n, CanCut canCut, Fits fits, Spent spent, size_t& count) {
    constexpr size_t batch=64;
    std::vector<size_t> from(n+1,n);   // where the section ending here began
    std::vector<size_t> starts{0};
    std::vector<Section> tries;
    for (count=1; !starts.empty(); ++count) {
        for (size_t at=0; at<starts.size(); at+=batch) {
            if (spent()) return {};
            tries.clear();
            for (size_t i=at; i<std::min(at+batch,starts.size()); ++i) tries.push_back({starts[i],n});
            const auto good=fits(tries);
            for (size_t i=0; i<tries.size(); ++i) {
                if (!good[i]) continue;
                std::vector<size_t> cuts{n};
                for (size_t back=tries[i].first; ; back=from[back]) { cuts.push_back(back); if (!back) break; }
                std::reverse(cuts.begin(),cuts.end());
                return cuts;
            }
        }
        std::vector<size_t> next;
        for (size_t begin : starts) for (size_t end=n-1; end>begin;) {
            tries.clear();
            for (; end>begin && tries.size()<batch; --end)
                if (from[end]==n && canCut(end)) tries.push_back({begin,end});
            if (tries.empty()) continue;
            if (spent()) { ++count; return {}; }   // this count is ruled out
            const auto good=fits(tries);
            for (size_t i=0; i<tries.size(); ++i) {
                if (!good[i]) continue;
                from[tries[i].second]=begin;
                next.push_back(tries[i].second);
            }
        }
        std::sort(next.rbegin(),next.rend());      // prefer the longest sections
        starts=std::move(next);
    }
    count=0;
    return {};
}

// Joins are placed as if each were the only one. True when two that a plan uses
// at the given cuts are closer than the game allows.
template<class Joins>
bool JoinsClash(const Joins& joins, const std::vector<size_t>& cuts, double gapM) {
    std::vector<gap::Pt> used;
    for (size_t cut : cuts) {
        if (cut>=joins.size() || !joins[cut]) continue;
        const size_t before=used.size();
        for (const auto& p : *joins[cut]) {
            const int hit=gap::TooClose(used,gapM,p.x,p.z);
            if (hit>=0 && size_t(hit)<before) return true;
            used.push_back({p.x,p.z});
        }
    }
    return false;
}

// Consecutive runs of road points that the game links in the given order.
// Points keep their places. Each cut adds two stakes in the middle of a straight
// leg, one per colour, overlapping by the game's gap so the leg stays covered.
// apart: keep every possible join clear of the others, after a plan's own joins clashed.
inline Chain DivideChain(const std::vector<stake::P>& points, double gapM,
                         std::vector<gap::Pt> occupied, size_t colours, bool apart=false) {
    const size_t n=points.size();
    if (n<2 || !(gapM>0)) return {{},"Select at least two consecutive road points."};
    using Join=std::array<stake::P,2>; // end of the earlier colour, start of the later one
    std::vector<std::optional<Join>> joins(n); // joins[i]: cut between points i-1 and i
    const auto stakes=occupied;
    for (const auto& p : points) occupied.push_back({p.x,p.z});
    const double half=.5*(gapM+gap::kMargin);
    for (size_t i=1;i<n;++i) {
        const auto &a=points[i-1], &b=points[i];
        const double len=std::hypot(b.x-a.x,b.z-a.z);
        if (len<6*half) continue;
        // Another leg or a stake may cross the middle. Try either side of it.
        for (double middle : {.5,.35,.65,.2,.8}) {
            if (std::min(middle,1-middle)*len<3*half) continue;
            Join join;
            bool clear=true;
            for (size_t side=0;side<2;++side) {
                const double t=middle+(side ? -half : half)/len;
                auto& p=join[side];
                p.x=float(std::lerp(a.x,b.x,t)); p.z=float(std::lerp(a.z,b.z,t));
                p.y=dtools::NativeMark(std::lerp(a.y,b.y,t));
                clear=clear && dtools::NativePointInRange(p.x,p.z,p.y) && gap::TooClose(occupied,gapM,p.x,p.z)<0;
            }
            if (!clear || std::hypot(join[0].x-join[1].x,join[0].z-join[1].z)<gapM) continue;
            if (apart) for (const auto& p : join) occupied.push_back({p.x,p.z});
            joins[i]=join;
            break;
        }
    }
    auto part=[&](size_t begin, size_t end) {
        std::vector<stake::P> p;
        if (begin) p.push_back((*joins[begin])[1]);
        p.insert(p.end(),points.begin()+begin,points.begin()+end);
        if (end<n) p.push_back((*joins[end])[0]);
        return p;
    };
    double budget=6e8; // stake pairs compared on the frame thread, about a second at worst
    auto fits=[&](const std::vector<Section>& tries) {
        std::vector<char> good(tries.size());
        for (const auto& [begin,end] : tries) budget-=double((end-begin+2)*(end-begin+2));
        OnCores(tries.size(),[&](size_t i) {
            const auto [begin,end]=tries[i];
            const auto p=part(begin,end);
            good[i]=p.size()<=dtools::kMaxSticks && !JoinsClash(joins,{begin,end},gapM) && stake::GameKeepsOrder(p);
        });
        return good;
    };
    Chain out;
    const auto cuts=FewestSections(n,[&](size_t i){return joins[i].has_value();},fits,[&]{return budget<=0;},out.required);
    if (!apart && JoinsClash(joins,cuts,gapM)) return DivideChain(points,gapM,stakes,colours,true);
    out.error=ColourError(out.required,kSnapColours,colours);
    if (!out.error.empty()) return out;
    if (!out.required) out.error="No room to split these road points. Lengthen the short legs or choose a shorter span.";
    else if (cuts.empty()) out.error="Preview search limit reached. Try a shorter section.";
    for (size_t i=1;i<cuts.size();++i) out.parts.push_back(part(cuts[i-1],cuts[i]));
    return out;
}

// A native pad may fill extra ground outside a bend. Inside the road, require
// both halves of every span, including the two short spans at each join.
// A crowned road has two halves in each lane, and none across the crown.
inline bool Covered(const Pad& pad) {
    bake::SpanCoverage covered(pad.points);
    for (const auto& tri : pad.tin.tri) {
        const auto &a=pad.points[tri[0]], &b=pad.points[tri[1]], &c=pad.points[tri[2]];
        const auto [lo,hi]=std::minmax({a.pair,b.pair,c.pair});
        if (hi==lo+1 && !covered.Add(lo,a,b,c)) return false;
    }
    return covered.Complete();
}

// Continue a road end that lands on planted stakes along its own edges, up to about
// 1 m, until it clears them. The grade carries on, so the road itself keeps its shape.
inline double ClearEnd(std::vector<bake::Pt>& pairs, size_t rows, bool last, double gapM,
                       const std::vector<gap::Pt>& occupied) {
    const size_t from=last ? pairs.size()-rows : 0, next=last ? from-rows : rows;
    auto blocked=[&](const bake::Pt& p) { return gap::TooClose(occupied,gapM,float(p.x),float(p.z))>=0; };
    if (std::none_of(pairs.begin()+from,pairs.begin()+from+rows,blocked)) return 0;
    for (int step=1;step<=8;++step) {
        const double distance=step*.25*gapM+gap::kMargin;
        if (distance>1.05) break;
        std::vector<bake::Pt> row(pairs.begin()+from,pairs.begin()+from+rows);
        bool clear=true;
        for (size_t i=0;i<rows && clear;++i) {
            const auto &a=pairs[from+i], &b=pairs[next+i];
            const double len=std::hypot(a.x-b.x,a.z-b.z), t=distance/len;
            if (len<gapM) return 0;
            row[i].x=a.x+(a.x-b.x)*t; row[i].z=a.z+(a.z-b.z)*t; row[i].y=a.y+(a.y-b.y)*t;
            clear=!blocked(row[i]);
        }
        if (!clear) continue;
        std::copy(row.begin(),row.end(),pairs.begin()+from);
        return distance;
    }
    return 0;
}

// ends: a blocked road end may continue past the stakes in its way.
inline Plan Divide(const bank::Surface& surface, double width, std::vector<bake::Pt> pairs,
                   double gapM, std::vector<gap::Pt> occupied, size_t colours, bool apart=false, bool ends=false) {
    const size_t rows=bake::Rows(pairs), cap=dtools::kMaxSticks/rows;
    const size_t n=pairs.size()/rows;
    if (surface.closed || n<2 || pairs.size()%rows || rows!=(surface.Ridge() ? 3u : 2u) || !(gapM>0)) return {{},"Choose an open road with two complete edge pairs."};
    // Never accept a flattened retry or a partial station.
    for (size_t i=0;i<pairs.size();++i)
        if (pairs[i].mid!=(i%rows==2) || (i%rows && i%rows!=2 && pairs[i].left==pairs[i-1].left))
            return {{},"Choose an open road with two complete edge pairs."};
    // Each cut adds a station to each neighbouring pad.
    const size_t minimum=std::max<size_t>(1,(n-2 + cap-3)/(cap-2));
    // A road within one colour is only split where the game would join its legs.
    const size_t limit=n<=cap ? kSnapColours : kGameColours;
    if ((n>cap && minimum>colours) || colours>kGameColours)
        return {{},ColourError(std::max(minimum,colours+1),kGameColours,colours),{},minimum};
    const auto source=pairs;
    const auto stakes=occupied;
    Plan plan;
    if (ends) {
        const double first=ClearEnd(pairs,rows,false,gapM,stakes), last=ClearEnd(pairs,rows,true,gapM,stakes);
        plan.start=first>0; plan.end=last>0;
        plan.extension=std::max(first,last);
    }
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
        if (hit<0) return {{},"Edge pair #"+std::to_string(i/rows+1)+" is outside game limits."};
        return {{},"Edge pair #"+std::to_string(i/rows+1)+" and the marked stake",{{p.x,p.z},occupied[hit]}};
    }

    // Never duplicate the two end stakes. Insert staggered cross-sections on
    // the same two edge chords, far enough apart for the game's global gap.
    using Join = std::vector<bake::Pt>;
    std::vector<std::optional<Join>> joins(n);
    for (size_t cut=1;cut<n;++cut) {
        const size_t i=rows*cut, before=occupied.size();
        double len=1e30;
        for (size_t side=0;side<rows;++side) {
            const auto &a=pairs[i-rows+side], &b=pairs[i+side];
            len=std::min(len,std::hypot(b.x-a.x,b.z-a.z));
        }
        if (len < 3*(gapM+gap::kMargin)) continue;
        Join seam(2*rows);
        bool clear=true;
        for (size_t j=0;j<2*rows && clear;++j) {
            const auto &a=pairs[i-rows+j%rows], &b=pairs[i+j%rows];
            const double t=.5+(j<rows ? .5 : -.5)*(gapM+gap::kMargin)/len;
            seam[j]={std::lerp(a.x,b.x,t),std::lerp(a.z,b.z,t),std::lerp(a.y,b.y,t),0,a.left,a.mid};
            clear=reserve(seam[j]);
        }
        if (clear) joins[cut]=seam;
        if (!clear || !apart) occupied.resize(before);
    }

    // Bound the triangulations on the frame thread, including failed alternatives.
    // The first covers a long road's usual split. The second counts station pairs.
    int budget=128;
    double work=60000;
    std::string reason="No room for overlapping end stakes.";
    size_t farthest=0;
    auto stations = [&](size_t begin, size_t end) { return end-begin+(begin>0)+(end<n); };
    // Only reads what is above, so several cores can try sections at once.
    auto attempt = [&](size_t begin, size_t end, std::string& why) -> std::optional<Pad> {
        if (stations(begin,end)>cap || JoinsClash(joins,{begin,end},gapM)) return {};
        Pad pad;
        auto& p=pad.points;
        if (begin) p.insert(p.end(),joins[begin]->begin()+rows,joins[begin]->end());
        p.insert(p.end(),pairs.begin()+rows*begin,pairs.begin()+rows*end);
        if (end<n) p.insert(p.end(),joins[end]->begin(),joins[end]->begin()+rows);
        if (p.size()<2*rows) return {};
        for (size_t i=0;i<p.size();++i) { p[i].pair=int(i/rows); p[i].y=dtools::NativeMark(p[i].y); }
        pad.tin=bake::PadTin(p);
        // Comparing the pad with the design is by far the slowest step. Most refused
        // cuts already show in the triangles alone.
        why="The game would join legs that run too close.";
        if (pad.tin.oneLoop && Covered(pad)) {
            // The design stops at its own ends. Judge the triangles there, not past them.
            auto design=p;
            for (size_t i=0;i<rows;++i) {
                if (plan.start && !begin) { design[i]=source[i]; design[i].pair=p[i].pair; design[i].y=dtools::NativeMark(source[i].y); }
                const size_t q=p.size()-rows+i, s=source.size()-rows+i;
                if (plan.end && end==n) { design[q]=source[s]; design[q].pair=p[q].pair; design[q].y=dtools::NativeMark(source[s].y); }
            }
            const auto check=bake::Verify(surface,design,pad.tin,width,.02,surface.roadStart,
                                          surface.roadEnd>0 ? surface.roadEnd : surface.total,nullptr,.06);
            if (check.ok) return pad;
            why=check.why;
        }
        return {};
    };
    auto note = [&](size_t begin, std::string& why) {
        if (!why.empty() && begin>=farthest) { farthest=begin; reason=std::move(why); }
    };
    auto fit = [&](size_t begin, size_t end) {
        if (stations(begin,end)<=cap) --budget;
        std::string why;
        auto pad=attempt(begin,end,why);
        if (!pad) note(begin,why);
        return pad;
    };
    auto fits = [&](const std::vector<Section>& tries) {
        std::vector<char> good(tries.size());
        std::vector<std::string> why(tries.size());
        for (const auto& [begin,end] : tries) if (stations(begin,end)<=cap) work-=double(stations(begin,end));
        OnCores(tries.size(),[&](size_t i) { good[i]=attempt(tries[i].first,tries[i].second,why[i]).has_value(); });
        for (size_t i=0;i<tries.size();++i) if (!good[i]) note(tries[i].first,why[i]);
        return good;
    };
    auto search = [&](auto&& self, size_t begin, size_t left) -> bool {
        const size_t first=begin ? 1 : 0;
        if (n-begin+first+2*(left-1)>left*cap) return false;
        const size_t maxEnd=left==1 ? n : std::min(n-(left-1),begin+cap-first-1);
        for (size_t end=maxEnd; end>begin && budget>0; --end) {
            if (left==1 && end!=n) break;
            if (left>1 && n-end+1+2*(left-2)>(left-1)*cap) break;
            if (end<n && !joins[end]) continue;
            auto pad=fit(begin,end);
            if (!pad) continue;
            plan.pads.push_back(std::move(*pad));
            if (end==n || self(self,end,left-1)) return true;
            plan.pads.pop_back();
        }
        return false;
    };
    if (n>cap) for (size_t count=minimum;count<=colours && count<=n && budget>0;++count)
        if (search(search,0,count)) {
            std::vector<size_t> used{0};
            for (const auto& pad : plan.pads) used.push_back(used.back()+pad.points.size()/rows-(used.back()>0)-(&pad!=&plan.pads.back()));
            if (!apart && JoinsClash(joins,used,gapM)) return Divide(surface,width,source,gapM,stakes,colours,true,ends);
            plan.required=count;
            return plan;
        }
    // Legs that run close together can need many cuts tried.
    const auto cuts=FewestSections(n,[&](size_t i){return joins[i].has_value();},
        fits,[&]{return work<=0;},plan.required);
    if (!apart && JoinsClash(joins,cuts,gapM)) return Divide(surface,width,source,gapM,stakes,colours,true,ends);
    plan.error=ColourError(plan.required,limit,colours);
    if (!plan.error.empty()) return plan;
    if (cuts.empty()) {
        plan.error="No complete fit using "+std::to_string(std::min(colours,limit))+" colour(s). "+
            (plan.required ? "Preview search limit reached." : reason)+" Try a shorter section.";
        plan.required=0;
    }
    for (size_t i=1;i<cuts.size();++i) plan.pads.push_back(*fit(cuts[i-1],cuts[i]));
    return plan;
}

// `sparse` uses the fewest stakes, so its long spans can reach across to the next
// leg wherever they are cut. dense() samples the same road more closely. Use it only
// when it needs fewer colours. A road that fits one colour keeps the automatic limit.
template<class Dense>
Plan DivideFewest(const bank::Surface& surface, double width, std::vector<bake::Pt> sparse, Dense dense,
                  double gapM, std::vector<gap::Pt> occupied, size_t colours, bool ends=false) {
    const bool single=sparse.size()<=dtools::kMaxSticks;
    auto plan=Divide(surface,width,std::move(sparse),gapM,occupied,colours,false,ends);
    if (plan.pads.size()==1 || !plan.conflict.empty() || (!single && !plan.pads.empty())) return plan;
    auto retry=dense();
    if (retry.empty() || retry.size()>kGameColours*dtools::kMaxSticks) return plan;
    auto other=Divide(surface,width,std::move(retry),gapM,std::move(occupied),colours,false,ends);
    if (!other.required || (plan.required && other.required>=plan.required) ||
        (!plan.pads.empty() && other.pads.empty())) return plan;
    if (single && other.required>kSnapColours) {
        other.pads.clear();
        other.error=ColourError(other.required,kSnapColours,colours);
    }
    return other;
}
} // namespace bake_sections
