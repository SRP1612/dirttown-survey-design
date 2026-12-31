#pragma once

#include "project.h"
#include "road.h"
#include "contours.h"
#include "../src/readout.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace macsurvey {

// Retain double precision until the point is relative to the view centre.
// Game +Z is south, so screen Y already increases in the right direction.
struct Canvas {
    double x = 0, z = 0, scale = 1;
    bool manual = false, panned = false;

    void fit(const Project& project, Point player, ImVec2 size, float em) {
        double west = player.x, east = west, north = player.z, south = north;
        for (int i = 0; i < project.count; ++i) {
            const Point p = project.points[i];
            west = std::min(west, p.x);
            east = std::max(east, p.x);
            north = std::min(north, p.z);
            south = std::max(south, p.z);
        }
        x = (west + east) / 2;
        z = (north + south) / 2;
        const double margin = std::min(3.3f * em, .22f * std::min(size.x, size.y));
        scale = std::min((size.x - 2 * margin) / std::max(10., east - west),
                         (size.y - 2 * margin) / std::max(10., south - north));
        manual = false;
    }

    ImVec2 screen(Point p, ImVec2 centre) const {
        return {float(centre.x + (p.x - x) * scale), float(centre.y + (p.z - z) * scale)};
    }

    void zoom(ImVec2 mouse, ImVec2 centre, float wheel) {
        const double next = std::clamp(scale * std::exp2(wheel * .32), .00001, 5000.);
        x += (mouse.x - centre.x) * (1 / scale - 1 / next);
        z += (mouse.y - centre.y) * (1 / scale - 1 / next);
        scale = next;
        manual = true;
    }

    int hit(const Project& project, ImVec2 mouse, ImVec2 centre, float radius) const {
        int best = -1;
        float closest = radius * radius;
        for (int i = 0; i < project.count; ++i) {
            const ImVec2 p = screen(project.points[i], centre);
            const float dx = p.x - mouse.x, dy = p.y - mouse.y;
            const float squared = dx * dx + dy * dy;
            if (squared <= closest) { best = i; closest = squared; }
        }
        return best;
    }
};

namespace canvas_detail {
constexpr ImU32 ink = IM_COL32(10, 28, 39, 255), white = IM_COL32(244, 251, 255, 255);
constexpr ImU32 aqua = IM_COL32(92, 226, 208, 255), amber = IM_COL32(255, 197, 85, 255);
constexpr ImU32 cut = IM_COL32(255, 129, 101, 255), fill = IM_COL32(113, 178, 255, 255);

inline double stepSize(double units) {
    const double base = std::pow(10., std::floor(std::log10(units)));
    return base * (units < 2 * base ? 1 : units < 5 * base ? 2 : 5);
}

// Limit dash generation to visible pixels even when both endpoints are off screen.
inline void guide(ImDrawList* draw, ImVec2 a, ImVec2 b, ImVec2 lo, ImVec2 hi, float em) {
    const double dx = double(b.x) - a.x, dy = double(b.y) - a.y;
    double start = 0, end = 1;
    auto clip = [&](double at, double delta, double low, double high) {
        if (!delta) return at >= low && at <= high;
        double u = (low - at) / delta, v = (high - at) / delta;
        if (v < u) std::swap(u, v);
        start = std::max(start, u);
        end = std::min(end, v);
        return start < end;
    };
    if (!clip(a.x, dx, lo.x, hi.x) || !clip(a.y, dy, lo.y, hi.y)) return;
    const double dist = std::hypot(dx, dy);
    if (dist < 1) return;
    auto point = [&](double t) { return ImVec2(float(a.x + dx * t), float(a.y + dy * t)); };
    const double step = .86 * em / dist;
    for (double t = start; t < end; t += step)
        draw->AddLine(point(t), point(std::min(end, t + step * .54)), amber, .14f * em);
}
} // namespace canvas_detail

inline int drawCanvas(Canvas& view, const Project& project, Point player, int selected, ImVec2 size,
                      const Point* stake = nullptr, const Contours* contours = nullptr,
                      double interval = .5, bool heat = true) {
    using namespace canvas_detail;
    if (size.x <= 0 || size.y <= 0) return -1;
    const bool pressed = ImGui::InvisibleButton("##survey-map", size);
    const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
    const ImVec2 centre((lo.x + hi.x) / 2, (lo.y + hi.y) / 2);
    const float em = ImGui::GetFontSize();
    const bool hovered = ImGui::IsItemHovered();
    const auto& io = ImGui::GetIO();
    if (!view.manual) view.fit(project, player, size, em);
    if (ImGui::IsItemActivated()) view.panned = false;
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        view.x -= io.MouseDelta.x / view.scale;
        view.z -= io.MouseDelta.y / view.scale;
        view.manual = view.panned = true;
    }
    if (ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY) && hovered && io.MouseWheel != 0)
        view.zoom(io.MousePos, centre, io.MouseWheel);
    const int hot = hovered ? view.hit(project, io.MousePos, centre, .8f * em) : -1;
    if (hovered && hot < 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        view.fit(project, player, size, em);
    if (ImGui::IsItemActive() && view.panned) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    else if (hot >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const int clicked = pressed && !view.panned ? hot : -1;
    if (clicked >= 0) selected = clicked;

    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(lo, hi, true);
    draw->AddRectFilled(lo, hi, ink);
    // Snap the grid to actual world coordinates. One major square equals the scale bar.
    const double units = stepSize(readout::Length(std::min(6.f * em, size.x * .32f) / view.scale));
    const double metres = readout::Metres(units), pitch = metres * view.scale;
    auto grid = [&](double world, float offset, float extent, bool vertical) {
        double p = std::remainder(double(offset) - std::remainder(world, metres) * view.scale, pitch);
        if (p > 0) p -= pitch;
        for (; p <= extent; p += pitch) {
            for (int j = 0; j < 4; ++j) {
                const float d = float(p + pitch * j / 4);
                const ImU32 color = j ? IM_COL32(21, 46, 57, 255) : IM_COL32(34, 68, 81, 255);
                if (vertical) draw->AddLine({lo.x + d, lo.y}, {lo.x + d, hi.y}, color);
                else draw->AddLine({lo.x, lo.y + d}, {hi.x, lo.y + d}, color);
            }
        }
    };
    grid(view.x, size.x / 2, size.x, true);
    grid(view.z, size.y / 2, size.y, false);
    if (contours) contours->draw(draw,view,centre,interval,heat);
    if (project.road) drawRoad(draw,view,centre,project);

    const ImVec2 here = view.screen(player, centre);
    ImVec2 pt[maxPoints];
    for (int i = 0; i < project.count; ++i) pt[i] = view.screen(project.points[i], centre);
    if (project.closed && project.count >= 3) {
        // ImGui needs clockwise winding for the anti-aliased fill fringe.
        double twice = 0;
        for (int i = 0, j = project.count - 1; i < project.count; j = i++)
            twice += double(pt[j].x) * pt[i].y - double(pt[j].y) * pt[i].x;
        if (twice < 0) std::reverse(pt, pt + project.count);
        draw->AddConcavePolyFilled(pt, project.count, IM_COL32(57, 214, 191, 41));
        if (twice < 0) std::reverse(pt, pt + project.count);
    }
    if (project.count > 1)
        draw->AddPolyline(pt, project.count, aqua, .13f * em, project.closed ? ImDrawFlags_Closed : 0);
    if (stake) guide(draw, here, view.screen(*stake, centre), lo, hi, em);

    // Place selected and hovered labels first. Leave cluttered IDs for the point list.
    ImVec4 occupied[2 * maxPoints + 4];
    int used = 0;
    auto reserve = [&](ImVec2 p, float r) { occupied[used++] = {p.x-r, p.y-r, p.x+r, p.y+r}; };
    reserve(here, .63f * em);
    occupied[used++] = {hi.x - 2.6f * em, lo.y, hi.x, lo.y + 3.5f * em};
    occupied[used++] = {lo.x, hi.y - 2.25f * em, hi.x, hi.y};
    for (int i = 0; i < project.count; ++i) {
        const ImVec2 p = pt[i];
        if (p.x < lo.x - em || p.x > hi.x + em || p.y < lo.y - em || p.y > hi.y + em) continue;
        const Point& a = project.points[i];
        const double delta = a.ground - designAt(project,a.x,a.z);
        const ImU32 color = !project.hasDesign ? aqua : delta > .03 ? cut : delta < -.03 ? fill : aqua;
        draw->AddCircleFilled(p, .37f * em, ink);
        draw->AddCircleFilled(p, .24f * em, color);
        reserve(p, .43f * em);
    }
    auto label = [&](int i) {
        if (i < 0 || i >= project.count) return;
        const ImVec2 p = pt[i];
        if (p.x < lo.x || p.x > hi.x || p.y < lo.y || p.y > hi.y) return;
        const bool chosen = i == selected;
        if (chosen || i == hot) draw->AddCircle(p, .56f * em, chosen ? amber : white, 0, em * .12f);
        char id[84];
        const char* name = project.points[i].name;
        std::snprintf(id, sizeof id, "P%d%s%s", i + 1,*name ? " " : "",name);
        const float w = ImGui::CalcTextSize(id).x + .46f * em, h = em * 1.16f;
        for (int k = 0; k < 4; ++k) {
            const float x = p.x + (k & 1 ? -w - .7f * em : .7f * em);
            const float y = p.y + (k & 2 ? .12f * em : -h - .12f * em);
            if (x < lo.x || x + w > hi.x || y < lo.y || y + h > hi.y) continue;
            bool overlap = false;
            for (int j = 0; j < used; ++j) {
                const ImVec4 box = occupied[j];
                if (box.x < x+w && box.z > x && box.y < y+h && box.w > y) { overlap = true; break; }
            }
            if (overlap) continue;
            occupied[used++] = {x, y, x+w, y+h};
            draw->AddRectFilled({x, y}, {x+w, y+h}, chosen ? amber : ink, em * .2f);
            draw->AddText({x + .23f * em, y + .08f * em}, chosen ? ink : white, id);
            break;
        }
    };
    label(selected);
    if (hot != selected) label(hot);
    for (int i = 0; i < project.count; ++i) if (i != hot && i != selected) label(i);

    draw->AddCircleFilled(here, .42f * em, ink);
    draw->AddCircle(here, .38f * em, white, 0, .12f * em);
    draw->AddCircleFilled(here, .17f * em, white);
    const float nx = hi.x - 1.35f * em, ny = lo.y + 1.6f * em;
    draw->AddText({nx - ImGui::CalcTextSize("N").x * .5f, lo.y + .35f * em}, white, "N");
    draw->AddTriangleFilled({nx, ny}, {nx + .48f * em, ny + 1.28f * em}, {nx, ny + em}, aqua);
    draw->AddTriangleFilled({nx, ny}, {nx, ny + em}, {nx - .48f * em, ny + 1.28f * em}, white);
    const float left = lo.x + .85f * em, right = left + float(pitch), base = hi.y - .71f * em;
    draw->AddLine({left, base}, {right, base}, white, 2);
    for (float x : {left, right}) draw->AddLine({x, base}, {x, base - .45f * em}, white, 2);
    char caption[36];
    std::snprintf(caption, sizeof caption, "%.6g %s", units, readout::Unit());
    draw->AddText({right + .45f * em, base - .74f * em}, white, caption);
    if (project.hasDesign && size.x > 19 * em) {
        float x = hi.x - .85f * em;
        auto key = [&](const char* text, ImU32 color) {
            x -= ImGui::CalcTextSize(text).x;
            draw->AddText({x, base - .74f * em}, color, text);
            x -= .9f * em;
        };
        key("FILL", fill);
        key("CUT", cut);
    }
    draw->AddRect(lo, hi, IM_COL32(54, 97, 111, 255));
    draw->PopClipRect();
    return clicked;
}
} // namespace macsurvey
