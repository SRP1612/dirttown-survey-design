#pragma once
#include "paper.h"
#include "localization.h"

namespace mapview {
inline float CaptionWidth(const char* id, float size = paper::kCaps, l10n::Label overrideLabel = {}) {
    auto c = overrideLabel.text && (l10n::language || overrideLabel.always) ? overrideLabel : l10n::Caption(id, paper::fBold);
    if (c.text == id) return paper::ButtonW(id, size);
    paper::Font font(c.font, size);
    return std::floor(ImGui::CalcTextSize(c.text).x + 26 * paper::S());
}
inline bool CaptionButton(const char* id, ImVec2 size, bool selected, float px = paper::kCaps, float height = 0, l10n::Label overrideLabel = {}) {
    using namespace paper;
    auto c = overrideLabel.text && (l10n::language || overrideLabel.always) ? overrideLabel : l10n::Caption(id, fBold);
    if (c.text == id) return paper::Button(id, size, selected, px, height);
    Font font(c.font, px);
    auto ts = ImGui::CalcTextSize(c.text);
    ImVec2 box(size.x > 0 ? size.x : ts.x + 26*S(), height > 0 ? height : RowH());
    bool hit = ImGui::InvisibleButton(id, box);
    auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    auto dl = ImGui::GetWindowDrawList();
    bool ink = selected || ImGui::IsItemActive();
    if (ink || ImGui::IsItemHovered()) dl->AddRectFilled(a,b,ink ? kInk : Col(kInk,0.11f));
    if (!ink) Frame(dl,a,b,Px(2),kInk);
    dl->AddText(ImVec2(a.x + floorf((box.x-ts.x)/2),a.y + floorf((box.y-ts.y)/2)),ink ? kPaper : kInk,c.text);
    return hit;
}
inline void CaptionDim(const char* text, ImU32 colour = paper::kMuted) {
    auto c = l10n::Caption(text, paper::fLabel);
    paper::Font font(c.font, paper::kSmall);
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    ImGui::TextUnformatted(c.text);
    ImGui::PopStyleColor();
}
}
