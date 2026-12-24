// Survey slip inset. North is -Z, as on the editable map.
#pragma once
#include "minimap.h"
#include "mapview.h"

namespace minimap {

inline void Draw(ImDrawList* dl, float height, Position at, Scale scale, bool feet, const stake::Design* design,
                 const std::vector<align::Alignment>& roads, const slots::Mask& hidden, bool curves,
                 const vehicle_markers::Snapshot* live = nullptr) {
    using namespace paper;
    const float k = S(), w = ImGui::GetContentRegionAvail().x, h = height * k;
    if (w < 90*k || h < 48*k) return;
    const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h), mid(a.x + w/2, a.y + h/2);
    ImGui::Dummy({w, h});
    if (!ImGui::IsItemVisible()) return;
    Font font(fMonoBold, kSmall);
    dl->PushClipRect(a, b, true);
    constexpr ImU32 sheet = IM_COL32(251, 241, 201, 255);
    dl->AddRectFilled(a, b, sheet);
    if (!at.Valid()) {
        const char* msg = "No position";
        dl->AddText({mid.x - ImGui::CalcTextSize(msg).x/2, mid.y - ImGui::GetFontSize()/2}, kMuted, msg);
        Frame(dl, a, b, Px(1), kRule);
        dl->PopClipRect();
        return;
    }

    // The grid stays fixed in the world so movement remains visible with the design off.
    const mapview::Proj project{at.x, at.z, double(w) / scale.widthM, mid};
    const double step = scale.GridMetres(feet);
    const float pitch = float(step * project.ppm);
    auto first = [&](double centre, float half) {
        return float(std::fmod(half - std::fmod(centre, step) * project.ppm + pitch, pitch));
    };
    const ImU32 grid = Col(kRule, 0.38f);
    for (float x = first(at.x, w/2); x < w; x += pitch)
        dl->AddLine({a.x + x, a.y}, {a.x + x, b.y}, grid);
    for (float y = first(at.z, h/2); y < h; y += pitch)
        dl->AddLine({a.x, a.y + y}, {b.x, a.y + y}, grid);

    bool truncated = false;
    if (design) {
        const stake::Feature* last = nullptr;
        ImU32 colour = 0;
        int remaining = 1800; // two antialiased strokes per edge, leave room for the rest of the HUD
        Lines(*design, roads, hidden, curves, [&](const stake::Feature& f, const stake::P& p, const stake::P& q) {
            auto u = project(p.x, p.z), v = project(q.x, q.z);
            if (!std::isfinite(v.x - u.x) || !std::isfinite(v.y - u.y) || !mapview::ClipEdge(u, v, a, b)) return true;
            if (!remaining) { truncated = true; return false; }
            if (last != &f) {
                char tag;
                colour = mapview::FeatureCol(f, &tag);
                last = &f;
            }
            dl->AddLine(u, v, kInk, Px(3.5f));
            dl->AddLine(u, v, colour, Px(2));
            --remaining;
            return true;
        });
    }

    vehicle_markers::Visible fleet;
    const float mark = 0.78f * k;
    if (live) {
        vehicle_markers::Gather(*live, project, a, b, &mid, mark, fleet);
        vehicle_markers::DrawSymbols(dl, fleet, mark);
    }

    // The dot deliberately has no direction until a heading is available.
    if (at.headingOk && std::isfinite(at.heading)) {
        const double r = at.heading * align::kPi / 180;
        const float dx = float(std::sin(r)) * k, dy = float(-std::cos(r)) * k;
        auto point = [&](float ahead, float side) {
            return ImVec2(mid.x + ahead*dx - side*dy, mid.y + ahead*dy + side*dx);
        };
        const ImVec2 arrow[] = {point(12,0), point(-7,7), point(-3,0), point(-7,-7)};
        dl->AddTriangleFilled(arrow[0], arrow[1], arrow[2], kRed);
        dl->AddTriangleFilled(arrow[0], arrow[2], arrow[3], kRed);
        dl->AddPolyline(arrow, 4, sheet, Px(1.5f), ImDrawFlags_Closed);
    } else {
        dl->AddCircleFilled(mid, 5*k, kRed);
        dl->AddCircle(mid, 5*k, sheet, 0, Px(1.5f));
    }

    const float x = b.x - 12*k, y = a.y + 5*k;
    dl->AddRectFilled({x - 9*k, y - 2*k}, {x + 9*k, y + 25*k}, sheet);
    dl->AddTriangleFilled({x, y}, {x + 5*k, y + 9*k}, {x - 5*k, y + 9*k}, kRed);
    dl->AddText({x - ImGui::CalcTextSize("N").x/2, y + 9*k}, kInk, "N");
    char label[16];
    snprintf(label, sizeof label, "%d %s", feet ? scale.gridFt : scale.gridM, feet ? "ft" : "m");
    const float left = a.x + 7*k, base = b.y - 8*k;
    dl->AddRectFilled({left - 4*k, base - 14*k}, {left + pitch + 8*k + ImGui::CalcTextSize(label).x, base + 5*k}, sheet);
    dl->AddLine({left, base}, {left + pitch, base}, kInk, Px(2));
    for (float end : {left, left + pitch}) dl->AddLine({end, base}, {end, base - 6*k}, kInk, Px(2));
    dl->AddText({left + pitch + 5*k, base - 11*k}, kInk, label);
    if (!design || truncated) {
        const char* note = truncated ? "Partial design" : "Lines off";
        dl->AddRectFilled(a, {a.x + 12*k + ImGui::CalcTextSize(note).x, a.y + 21*k}, sheet);
        dl->AddText({a.x + 6*k, a.y + 4*k}, kMuted, note);
    }
    if (fleet.count && scale.widthM <= 400) {             // farther out only the symbols fit
        std::vector<ImVec4> avoid{vehicle_markers::Around(mid, 13*k, 13*k), {x - 9*k, a.y, b.x, y + 25*k},
            {a.x, base - 14*k, left + pitch + 8*k + ImGui::CalcTextSize(label).x, b.y}};
        if (!design || truncated) avoid.push_back({a.x, a.y, a.x + 110*k, a.y + 21*k});
        // Outlined text instead of a patch, so the design's lines still show through.
        vehicle_markers::DrawLabels(fleet, a, b, mark, 12, avoid, [&](ImVec2 p, const char* s) {
            p = {std::floor(p.x), std::floor(p.y)};
            const float o = Px(1);
            for (const ImVec2 d : {ImVec2(-o,0), ImVec2(o,0), ImVec2(0,-o), ImVec2(0,o), ImVec2(-o,-o), ImVec2(o,o), ImVec2(-o,o), ImVec2(o,-o)})
                dl->AddText({p.x + d.x, p.y + d.y}, sheet, s);
            dl->AddText(p, IM_COL32(19, 79, 93, 255), s);
        });
    }
    Frame(dl, a, b, Px(1), kRule);
    dl->PopClipRect();
}

} // namespace minimap
