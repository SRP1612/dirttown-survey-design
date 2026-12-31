#pragma once
#include "project.h"
#include "../src/readout.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace macsurvey {
// Terrain snapshots own numeric samples only. Never retain a site or issue
// terrain queries from the renderer. A cell needs all four measured corners.
struct Contours {
    static constexpr int side = 33, total = side * side;
    int samples = 0, missing = 0;
    bool done = false;
    double low = 0, high = 0;

    bool begin(const Project& project, Point player) {
        *this = {};
        if (project.count < 0 || project.count > maxPoints) return false;
        const auto& first = project.count ? project.points[0] : player;
        double x0 = first.x, x1 = first.x, z0 = first.z, z1 = first.z;
        for (int i = 0; i < project.count; ++i) {
            const auto& p = project.points[i];
            if (!std::isfinite(p.x) || !std::isfinite(p.z)) return false;
            x0 = std::min(x0,p.x); x1 = std::max(x1,p.x);
            z0 = std::min(z0,p.z); z1 = std::max(z1,p.z);
        }
        if (x1 - x0 > 500 || z1 - z0 > 500) return false;
        const double w = project.count ? std::max(10., 1.2*(x1-x0)) : 32.;
        const double h = project.count ? std::max(10., 1.2*(z1-z0)) : 32.;
        west = (x0 + x1 - w) * .5;
        north = (z0 + z1 - h) * .5;
        if (!(west >= -1e6 && west+w <= 1e6 && north >= -1e6 && north+h <= 1e6)) return false;
        dx = w/(side-1);
        dz = h/(side-1);
        return true;
    }
    double progress() const { return double(samples) / total; }
    bool hasData() const { return done && missing < total; }

    template<class Sample> void step(Sample sample, int budget) {
        if (done || dx == 0) return;
        while (budget > 0 && samples < total) {
            --budget;
            const int i = samples++;
            auto& v = heights[i];
            if (!sample(west + dx*(i%side), north + dz*(i/side), v) ||
                !std::isfinite(v) || std::abs(v) > 1e6) {
                ++missing;
                v = NAN;
                continue;
            }
            if (i == missing) low = high = v;
            low = std::min(low,v);
            high = std::max(high,v);
            if (i%side && std::isfinite(heights[i-1])) variation += std::abs(v-heights[i-1]);
            if (i>=side && std::isfinite(heights[i-side])) variation += std::abs(v-heights[i-side]);
        }
        done = samples == total;
    }

    // Each grid edge contributes at most one plus its rise divided by the
    // interval. A segment consumes two crossings, each edge borders <=2 cells.
    // Cap output at 2*32*33 + 1088 segments even for an alternating cliff.
    double effectiveInterval(double requestedM) const {
        double stepM = std::isfinite(requestedM) && requestedM >= .01 ? requestedM : .5;
        while (stepM < std::max((high-low)/48, variation/1088)) stepM *= 2;
        return stepM;
    }

    // Marching squares, with a consistent half-open convention for exact
    // grid heights and a bilinear centre test for opposite high corners.
    template<class Emit> void segments(double requestedM, Emit emit) const {
        if (!hasData() || high == low) return;
        const double spacing = effectiveInterval(requestedM);
        cells([&](const Point* p) {
            double a = p[0].ground, b = a;
            for (int j = 1; j < 4; ++j) {
                a = std::min(a, p[j].ground);
                b = std::max(b, p[j].ground);
            }
            const int last = int(std::floor(b / spacing));
            for (int k = int(std::floor(a / spacing))+1; k <= last; ++k) {
                const double level = k * spacing;
                Point cuts[4];
                int n = 0;
                for (int j = 0; j < 4; ++j) {
                    const auto& u = p[j];
                    const auto& v = p[(j+1)%4];
                    if ((u.ground < level) == (v.ground < level)) continue;
                    const double t = (level-u.ground)/(v.ground-u.ground);
                    cuts[n++] = {u.x + (v.x-u.x)*t, u.z + (v.z-u.z)*t, level};
                }
                if (n == 4) {
                    const double mid = .25*(p[0].ground+p[1].ground+p[2].ground+p[3].ground);
                    if ((mid < level) != (p[0].ground < level)) std::swap(cuts[1],cuts[3]);
                }
                for (int j = 0; j+1 < n; j += 2)
                    if (cuts[j].x != cuts[j+1].x || cuts[j].z != cuts[j+1].z)
                        emit(cuts[j],cuts[j+1], k%5 == 0);
            }
        });
    }

    template<class View>
    void draw(ImDrawList* list, const View& view, ImVec2 centre, double intervalM, bool heat) const {
        if (!list || !hasData()) return;
        const ImVec2 lo = list->GetClipRectMin(), hi = list->GetClipRectMax();
        auto color = [&](double v) {
            const double t = high == low ? .5 : (v-low)/(high-low);
            return IM_COL32(int(24+223*t), int(117+74*t), int(206-125*t), 86);
        };
        if (heat) cells([&](const Point* p) {
            auto a = view.screen(p[0],centre), b = view.screen(p[2],centre);
            if (b.x < lo.x || b.y < lo.y || a.x > hi.x || a.y > hi.y) return;
            list->AddRectFilledMultiColor(a,b,color(p[0].ground),color(p[1].ground),
                                          color(p[2].ground),color(p[3].ground));
        });
        const float em = ImGui::GetFontSize();
        ImVec2 labels[6];
        double values[6];
        int count = 0;
        segments(intervalM,[&](Point a, Point b, bool major) {
            auto p = view.screen(a,centre), q = view.screen(b,centre);
            if (std::max(p.x,q.x) < lo.x || std::min(p.x,q.x) > hi.x ||
                std::max(p.y,q.y) < lo.y || std::min(p.y,q.y) > hi.y) return;
            list->AddLine(p,q,major ? IM_COL32(251,227,167,210) : IM_COL32(234,218,177,125),
                          major ? 1.6f : 1.f);
            if (!major || count == 6) return;
            const ImVec2 at{(p.x+q.x)*.5f,(p.y+q.y)*.5f};
            if (at.x < lo.x+5*em || at.x > hi.x-5*em || at.y < lo.y+3*em || at.y > hi.y-3*em) return;
            for (int i=0; i<count; ++i)
                if (values[i] == a.ground || (std::abs(at.x-labels[i].x) < 10*em &&
                    std::abs(at.y-labels[i].y) < 4*em)) return;
            values[count] = a.ground;
            labels[count++] = at;
        });
        for (int i=0; i<count; ++i) {
            char label[40];
            std::snprintf(label,sizeof label,"%.2f %s",readout::Length(values[i]),readout::Unit());
            const auto size = ImGui::CalcTextSize(label);
            const ImVec2 at{labels[i].x-size.x*.5f,labels[i].y-size.y*.5f};
            list->AddRectFilled({at.x-2,at.y-1},{at.x+size.x+2,at.y+size.y+1},IM_COL32(14,31,36,215));
            list->AddText(at,IM_COL32(250,231,182,255),label);
        }
    }

private:
    double heights[total]{}, west=0, north=0, dx=0, dz=0, variation=0;
    template<class Visit> void cells(Visit visit) const {
        for (int row=0; row<side-1; ++row) for (int col=0; col<side-1; ++col) {
            const int i = row*side+col;
            const double a = heights[i], b = heights[i+1], c = heights[i+side+1], d = heights[i+side];
            if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) || !std::isfinite(d)) continue;
            const double x = west + col*dx, z = north + row*dz;
            const Point p[] = {{x,z,a},{x+dx,z,b},{x+dx,z+dz,c},{x,z+dz,d}};
            visit(p);
        }
    }
};
} // namespace macsurvey
