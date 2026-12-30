// Other machines on the site map and the minimap: one symbol, one naming rule
// and one label placement for both. Draw list only, so nothing here can take a click.
#pragma once
#include "paper.h"
#include "localization.h"
#include "vehicle_markers.h"

namespace vehicle_markers {
inline constexpr float kHalfW = 9, kHalfH = 11;          // the symbol with its halo, in paper units

inline bool Hits(const ImVec4& a, const ImVec4& b) { return a.x < b.z && a.z > b.x && a.y < b.w && a.w > b.y; }
inline ImVec4 Around(ImVec2 p, float w, float h) { return {p.x-w,p.y-h,p.x+w,p.y+h}; }

// Stock machines claim a crowded spot first, then mod machines, then unnamed ones. A machine beside the player keeps
// its symbol under theirs. A mod's own bucket or blade has no telling name, so while seated those stay hidden there.
template<class Project>
inline void Gather(const Snapshot& frame, Project at, ImVec2 a, ImVec2 b, const ImVec2* player, float scale, Visible& out) {
    for (int rank = 0; rank < 3; ++rank) for (const auto& m : frame.others) {
        if (rank != (m.kind < Kind::Named ? 0 : m.kind == Kind::Named ? 1 : 2)) continue;
        const ImVec2 p = at(m.x,m.z);
        if (!(p.x >= a.x && p.x <= b.x && p.y >= a.y && p.y <= b.y)) continue;
        if (player && frame.seated && m.kind >= Kind::Named && std::abs(p.x-player->x) < 14*scale && std::abs(p.y-player->y) < 14*scale) continue;
        out.Add(p.x,p.y,scale,&m);
    }
}

// A cab seen from above with a light windscreen. Always upright: it marks a
// place, not a heading or a clearance.
inline void DrawSymbol(ImDrawList* dl, ImVec2 p, float scale, ImU32 colour, float opacity = 1) {
    const auto halo = paper::Col(IM_COL32(255,255,255,245),opacity);
    const auto ink = paper::Col(colour,opacity);
    auto at = [&](float x, float y) { return ImVec2(p.x+x*scale,p.y+y*scale); };
    dl->AddRectFilled(at(-kHalfW,-kHalfH),at(kHalfW,kHalfH),halo,3*scale);
    dl->AddRectFilled(at(-7,-9),at(7,9),ink,2*scale);
    dl->AddRectFilled(at(-5,-6),at(5,-2),halo);
    dl->AddRectFilled(at(-5,3),at(5,4.5f),halo);
}
inline void DrawSymbols(ImDrawList* dl, const Visible& v, float scale, float opacity = 1) {
    for (int i = 0; i < v.count; ++i)
        DrawSymbol(dl,{float(v.marks[i].x),float(v.marks[i].y)},scale,IM_COL32(19,79,93,255),opacity);
}

inline l10n::Line Name(const Visible::Mark& mark, ImFont* preferred) {
    using namespace l10n;
    static constexpr Message names[] = {LayerHaul, LayerDump, LayerLoader, LayerExcavator, LayerPickup, LayerDozer,
        FleetGrader, FleetCompactor, FleetBike, FleetTrailer, FleetStation, FleetCrusher, FleetScreener, FleetFeeder};
    static_assert(std::size(names) == size_t(Kind::Named));
    return Compose(preferred,[&](Sentence& tr) {
        const auto& m = *mark.machine;
        std::string text = m.kind < Kind::Named ? tr(names[int(m.kind)]) : m.kind == Kind::Named ? std::string(m.name) : tr(FleetMachine);
        if (mark.more) return tr(FleetMore,{text,std::to_string(mark.more)});
        return m.driver < 0 ? text : "P"+std::to_string(m.driver)+"  "+text;
    });
}

// Beside the symbol, else below, else above. A label with no free spot is left
// out and its symbol stays. avoid already holds everything that must stay readable.
template<class Text>
inline void DrawLabels(const Visible& v, ImVec2 a, ImVec2 b, float scale, float size, std::vector<ImVec4>& avoid, Text text) {
    const size_t fixed = avoid.size();
    for (int i = 0; i < v.count; ++i)
        avoid.push_back(Around({float(v.marks[i].x),float(v.marks[i].y)},kHalfW*scale,kHalfH*scale));
    for (int i = 0; i < v.count; ++i) {
        const auto& mark = v.marks[i];
        const auto line = Name(mark,paper::fMonoBold);
        paper::Font font(line.font,size);
        const ImVec2 ts = ImGui::CalcTextSize(line.text.c_str());
        const float x = float(mark.x), y = float(mark.y), dx = kHalfW*scale+4, dy = kHalfH*scale+3;
        for (const ImVec2 p : {ImVec2(x+dx,y-ts.y/2), ImVec2(x-dx-ts.x,y-ts.y/2), ImVec2(x-ts.x/2,y+dy), ImVec2(x-ts.x/2,y-dy-ts.y)}) {
            const ImVec4 r(p.x-3,p.y-2,p.x+ts.x+3,p.y+ts.y+2);
            if (r.x < a.x || r.y < a.y || r.z > b.x || r.w > b.y ||
                std::any_of(avoid.begin(),avoid.end(),[&](const ImVec4& o) { return Hits(r,o); })) continue;
            avoid.push_back(r);
            text(p,line.text.c_str());
            break;
        }
    }
    avoid.erase(avoid.begin()+fixed,avoid.end());
}
} // namespace vehicle_markers
