#pragma once
#include "fpselect.h"
#include "stakeout.h"
#include "localization.h"

namespace radial {
constexpr ImU32 gold = IM_COL32(255, 212, 74, 255), ink = IM_COL32(17, 22, 28, 250);
constexpr ImU32 muted = IM_COL32(151, 163, 174, 255), aqua = IM_COL32(91, 236, 227, 255);

inline constexpr const char* labels[fpselect::sectorCount] = {
    "Height","Radius","Bank","Grade\nbreak","Place","Move","To\nground","Delete"
};
// #56: the road tools page (fpselect::roadPage)
inline constexpr const char* roadLabels[fpselect::sectorCount] = {
    "Road\nwidth","Leg\ngrade","Right\nlane","Leg\nwidth","Cross\nfall","Level","Left\nlane","Bake\nroad"
};
struct Wheel {
    ImDrawList* dl;
    ImVec2 c;
    float k;
    static float Scale(ImVec2 screen, float font) {
        return std::max(.1f,std::min({std::max(1.f, font / 18.f), screen.x / 520.f, screen.y / 780.f}));
    }
    ImVec2 At(float x, float y) const { return {c.x + x*k, c.y + y*k}; }
    void Text(ImVec2 p, const char* label, ImU32 colour, float width, float size = 18, ImFont* fixed = nullptr) const {
        std::string single;
        if (l10n::language && strchr(label, '\n')) {
            single = label;
            std::replace(single.begin(), single.end(), '\n', ' ');
        }
        const char* key = single.empty() ? label : single.c_str();
        auto caption = fixed ? l10n::Label{key, fixed} : l10n::Caption(key, ImGui::GetFont());
        if (caption.text != key) label = caption.text;
        auto font = caption.font;
        float px = size*k;
        auto s = font->CalcTextSizeA(px, FLT_MAX, 0, label);
        if (s.x > width*k) {
            px *= width*k/s.x;
            s = font->CalcTextSizeA(px, FLT_MAX, 0, label);
        }
        dl->AddText(font, px, {p.x-s.x*.5f, p.y-s.y*.5f}, colour, label);
    }
    void Target(ImVec2 p, bool aimed, bool selected) const {
        if (aimed) {
            dl->AddCircle(p, 16*k, ink, 36, 7*k);
            dl->AddCircle(p, 16*k, gold, 36, 3*k);
            dl->AddCircleFilled(p, 4*k, ink);
            dl->AddCircleFilled(p, 2*k, IM_COL32_WHITE);
        }
        if (selected) {
            // Corners outside the aim ring remain visible when the two coincide.
            for (int x : {-1,1}) for (int y : {-1,1}) {
                ImVec2 ticks[] = {{p.x+x*12*k,p.y+y*23*k},{p.x+x*23*k,p.y+y*23*k},{p.x+x*23*k,p.y+y*12*k}};
                dl->AddPolyline(ticks,3,ink,7*k);
                dl->AddPolyline(ticks,3,aqua,3*k);
            }
        }
    }
    void Wedge(int i, const char* label, bool active, bool available, ImU32 dot = 0, bool literal = false, bool removes = true) const {
        const double angle = i*fpselect::sectorAngle-fpselect::quarterTurn;
        const double half = fpselect::sectorAngle*.5;
        const auto polar = [&](double a, float r) { return At(float(r*std::cos(a)),float(r*std::sin(a))); };
        // A sector with a round outside and a straight inner chord. The hub covers the chord.
        const ImU32 fill = !available ? IM_COL32(30,35,42,232) :
            !active ? ink : i == 7 && !dot && removes ? IM_COL32(255,131,109,255) : gold;
        dl->PathArcTo(c, 178*k, float(angle-half+.007), float(angle+half-.007), 18);
        dl->PathLineTo(polar(angle+half-.007, 45));
        dl->PathLineTo(polar(angle-half+.007, 45));
        dl->PathFillConvex(fill);
        auto p = polar(angle, 117);
        if (dot) {
            dl->AddCircleFilled({p.x,p.y-13*k},6*k,dot);
            dl->AddCircle({p.x,p.y-13*k},6*k,IM_COL32_WHITE);
            p.y += 8*k;
        }
        Text(p,label,!available ? muted : active ? ink : IM_COL32_WHITE,76,18,literal ? ImGui::GetFont() : nullptr);
    }
    void Hub(const char* label, bool active) const {
        dl->AddCircleFilled(c,46*k,ink,48);
        dl->AddCircle(c,44*k,active ? gold : muted,48,2*k);
        Text(c,label,active ? gold : IM_COL32_WHITE,72);
    }
    void Hint(const l10n::Line& line, const l10n::Line& value) const {
        dl->AddRectFilled(At(-246,188),At(246,250),ink,6*k);
        Text(At(0,206),value.text.c_str(),gold,470,22,value.font);
        Text(At(0,232),line.text.c_str(),IM_COL32_WHITE,470,17,line.font);
    }
    void Hint(const char* label, const l10n::Line& value) const {
        auto caption = l10n::Caption(label, ImGui::GetFont());
        Hint(l10n::Line{caption.text, caption.font}, value);
    }
    void Hint(const l10n::Line& line, const char* value = nullptr) const {
        dl->AddRectFilled(At(-246,188),At(246,value ? 250.f : 224.f),ink,6*k);
        if (value) Text(At(0,206),value,gold,470,22);
        Text(At(0,value ? 232.f : 206.f),line.text.c_str(),IM_COL32_WHITE,470,17,line.font);
    }
    void Hint(const char* label, const char* value = nullptr) const {
        dl->AddRectFilled(At(-246,188),At(246,value ? 250.f : 224.f),ink,6*k);
        if (value) Text(At(0,206),value,gold,470,22);
        Text(At(0,value ? 232.f : 206.f),label,IM_COL32_WHITE,470,17);
    }
};

// Plan of the selected chain. Recompute automatic native links only when
// coordinates change. Closed loops, authored paths and S&D keep their order.
struct MovePlan {
    std::vector<stake::P> after;
    size_t point = 0;
    bool automatic = false;
    void Update(const stake::Feature& f, size_t index, double x, double z, bool spatial) {
        if (automatic == spatial && point == index && after.size() == f.pts.size() &&
            after[index].x == x && after[index].z == z &&
            std::equal(after.begin(), after.end(), f.pts.begin(), [&](const auto& a, const auto& b) {
                return a.id == b.id && (a.id == f.pts[index].id || (a.x == b.x && a.z == b.z));
            })) return;
        automatic = spatial;
        point = index;
        after = f.pts;
        after[index].x = x;
        after[index].z = z;
        if (automatic) order = stake::GameRoadOrder(after);
        else order.clear();
    }
    std::vector<size_t> order;
    void Draw(const Wheel& w, const stake::Feature& f) const {
        const auto& old = f.pts[point];
        double left = old.x, right = old.x, top = old.z, bottom = old.z;
        for (const auto& q : after) {
            left = std::min(left,q.x); right = std::max(right,q.x);
            top = std::min(top,q.z); bottom = std::max(bottom,q.z);
        }
        const double scale = std::min(300/std::max(.01,right-left),96/std::max(.01,bottom-top));
        auto pos = [&](const stake::P& p) {
            return w.At(float((p.x-(left+right)*.5)*scale),float(292+(p.z-(top+bottom)*.5)*scale));
        };
        w.dl->AddRectFilled(w.At(-166,230),w.At(166,378),ink,6*w.k);
        if (!f.pad && !f.unlinked) {
            auto links = [&](const auto& list, bool next) {
                auto at = [&](size_t i) { return pos(list[next && automatic ? order[i] : i]); };
                for (size_t i=1; i<list.size() + size_t(f.closed); ++i)
                    w.dl->AddLine(at(i-1),at(i%list.size()),next ? gold : muted,(next ? 2.5f : 4.f)*w.k);
            };
            links(f.pts,false);
            links(after,true);
        }
        for (auto& p : after) w.dl->AddCircleFilled(pos(p),3*w.k,IM_COL32_WHITE);
        w.dl->AddCircle(pos(old),6*w.k,muted,20,2*w.k);
        w.dl->AddCircleFilled(pos(after[point]),6*w.k,gold);
        w.Text(w.At(-72,361),"Before",muted,130,15);
        w.Text(w.At(72,361),"After",gold,130,15);
    }
};
} // namespace radial
