// Temporary, parallel working surfaces. Neither the project nor native grade is edited.
#pragma once
#include "stakeless.h"
#include <chrono>

namespace dig {

struct Plan {
    double depth = .5, first = 0;
    int index = 0;
    int Last() const { return std::max(0, int(std::ceil(first / depth - 1e-9))); }
    double OffsetAt(int i) const { return i >= Last() ? 0 : std::max(0., first - std::max(0,i) * depth); }
    double Offset() const { return OffsetAt(index); }
    struct Window { int first, count; };
    Window Preview() const {
        const int total = Last()+1, count = std::min(5,total);
        return {std::clamp(index - count/2, 0, total-count), count};
    }
    void Step(int delta) { index = std::clamp(index + delta, 0, Last()); }
    void Finish() { index = Last(); }
    bool FromOffset(double step, double offset) {
        if (!(step >= .01 && step <= 10000 && offset >= 0 && offset <= 100000)) return false;
        depth = step;
        first = offset;
        index = 0;
        return true;
    }
    bool Start(double step, double maxCut) {
        if (!(maxCut >= 0 && maxCut <= 100000)) return false;
        // Float terrain readings can otherwise add a phantom pass a few microns above grade.
        const double cut = std::round(maxCut * 1000) / 1000;
        return FromOffset(step, std::max(0.,cut-step));
    }
};

// Sample the authored width at each station and the interiors of all linked
// pad triangles. A pad planned on its own has no road to sample. Retain only outline and cross-section lines for the overlay.
struct Scan {
    using Point = bank::Edge;
    struct Line { Point a,b; int area; };
    std::vector<Line> lines;
    double maxCut = 0;
    size_t samples = 0;
    bool done = false, failed = false;
    int failedArea = -1; // the road or pad that could not be measured

    template<class Ground>
    void Advance(const trial::Run& run, Ground ground, int rows = 128) {
        using Clock = std::chrono::steady_clock;
        const auto until = Clock::now() + std::chrono::milliseconds(2);
        auto sample = [&](const Point& p) {
            float y;
            if (!ground(float(p.x),float(p.z),&y) || !std::isfinite(y) || !std::isfinite(p.y)) return false;
            maxCut = std::max(maxCut, y-p.y);
            ++samples;
            return true;
        };
        // On the inside of a tight bend an edge can belong to a narrower stretch beside it. Joined roads
        // leave that spot out of the fitted surface, so it is no part of the target.
        auto covered = [&](const Point& p) {
            auto on = [&](const junction::Road& road) {
                bank::Where w;
                return bank::Locate(road.surface,p.x,p.z,&w) && road.Contains(w,p.x,p.z);
            };
            if (run.fork) return std::any_of(run.fork->roads.begin(),run.fork->roads.end(),[&](const auto* road) { return on(*road); });
            double y;
            return !run.pad || stake::PadTop(run.pad->pad,p.x,p.z,&y) || on(run.pad->road);
        };
        const size_t roads = run.directPad ? 0 : run.fork ? run.fork->roads.size() : 1;
        const stake::Feature* top = run.directPad ? &run.directPad->top : run.pad ? &run.pad->pad : nullptr;
        while (!failed && !done && rows-- > 0) {
            if (part < roads) {
                const auto* link = run.fork ? run.fork->roads[part] : nullptr;
                const auto& road = link ? link->surface : run.road;
                failedArea = road.area;
                const double length = (road.roadEnd > 0 ? road.roadEnd : road.total) - road.roadStart;
                if (!(length > 0 && length <= 1e6)) { failed = true; break; }
                const int n = int(std::ceil(length));
                const double station = road.roadStart + length * row / n;
                const double half = bank::WidthAt(road,station,link ? link->width : 2*road.halfWidth) * .5;
                Point a,b;
                if (!(half > 0 && half <= 100) || !bank::Edges(road,station,half,&a,&b)) { failed = true; break; }
                const int across = 2*int(std::ceil(half));
                Point left = kGap, right = kGap, prev = kGap;
                for (int j=0; j<=across; ++j) {
                    Point p;
                    if (!bank::Across(road,station,half,double(j)/across,&p)) { failed = true; break; }
                    // At a fork or transition the fitted target can differ from the original bank.
                    if ((run.fork || run.pad) && !trial::Target(run,p.x,p.z,&p.y)) {
                        if (covered(p)) { failed = true; break; }
                        prev = kGap;
                        continue;
                    }
                    if (!sample(p)) { failed = true; break; }
                    if (j == 0) left = p;
                    if (j == across) right = p;
                    if (j && (row%4 == 0 || row == n)) Draw(prev,p,road.area);
                    prev = p;
                }
                if (failed) break;
                if (row) {
                    Draw(lastLeft,left,road.area);
                    Draw(lastRight,right,road.area);
                }
                lastLeft = left; lastRight = right;
                if (++row > n) { ++part; row = 0; }
            } else if (top && part-roads < top->tri.size()) {
                const auto& pad = *top;
                const auto& tri = pad.tri[part-roads]; // validated by BuildPad or ShapePad
                failedArea = pad.area;
                auto at = [&](int i) { const auto& p = pad.pts[tri[i]]; return Point{p.x,p.z,p.y}; };
                const auto a = at(0), b = at(1), c = at(2);
                auto distance = [](Point p,Point q) { return std::hypot(p.x-q.x,p.z-q.z); };
                const double span = std::max(distance(a,c),distance(b,c));
                if (!(span > 0 && span <= 10000)) { failed = true; break; }
                const int n = int(std::ceil(span));
                const auto l = Between(a,c,double(row)/n), r = Between(b,c,double(row)/n);
                const int across = std::max(1,int(std::ceil(distance(l,r))));
                for (int j=0; j<=across; ++j)
                    if (!sample(Between(l,r,double(j)/across))) { failed = true; break; }
                if (!row) {
                    lines.push_back({a,b,pad.area}); lines.push_back({b,c,pad.area}); lines.push_back({c,a,pad.area});
                } else if (row%4 == 0 && row != n) lines.push_back({l,r,pad.area});
                if (++row > n) { ++part; row = 0; }
            } else {
                done = samples != 0;
                failed = !done;
            }
            if (Clock::now() >= until) break;
        }
    }
private:
    static constexpr Point kGap{0,0,std::numeric_limits<double>::quiet_NaN()};
    void Draw(const Point& a, const Point& b, int area) {
        if (std::isfinite(a.y) && std::isfinite(b.y)) lines.push_back({a,b,area});
    }
    size_t part = 0;
    int row = 0;
    Point lastLeft{},lastRight{};
    static Point Between(Point a,Point b,double t) {
        return {std::lerp(a.x,b.x,t),std::lerp(a.z,b.z,t),std::lerp(a.y,b.y,t)};
    }
};
} // namespace dig
