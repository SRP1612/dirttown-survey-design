#pragma once
#include "dig_pass.h"
#include "paper.h"
#include "readout.h"

constexpr ImU32 passTeal = IM_COL32(13,84,84,255);

// A short last step can be smaller than one display hundredth.
static std::string PassNumber(double value, bool sign = true) {
    if (value == 0) return "0.00";
    char text[32];
    snprintf(text,sizeof text,value < .005 ? (sign ? "%+.2g" : "%.2g") : (sign ? "%+.2f" : "%.2f"),value);
    return text;
}

// The popup already gives the exact current and next targets with units.
static void DrawPassPreview(const dig::Plan& plan, float width) {
    using namespace paper;
    const auto [first,count] = plan.Preview();
    const float k = S(), cell = width/count, drop = 8*k;
    if (cell < 12*k) return;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float height = 28*k + (count-1)*drop;
    ImGui::Dummy({width,height});
    if (!ImGui::IsItemVisible()) return;

    auto* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p,{p.x+width,p.y+height},true);
    float y = p.y+20*k;
    for (int i=0; i<count; ++i) {
        const int at = first+i;
        const bool current = at==plan.index, next = at==plan.index+1;
        const double value = readout::Length(plan.OffsetAt(at));
        const float left = p.x+i*cell, mid = left+cell*.5f;
        if (i) {
            // Preserve a visible riser even for a very short last cut.
            const float dy = value > 0 ? drop : drop*std::clamp(float(plan.OffsetAt(at-1)/plan.depth),.35f,1.f);
            dl->AddLine({left,y},{left,y+dy},kMuted,Px(1));
            y += dy;
        }
        dl->AddLine({left,y},{left+cell,y},current ? passTeal : next ? kInk : kMuted,Px(current ? 3.f : next ? 2.f : 1.f));
        if (current) dl->AddTriangleFilled({mid-5*k,y},{mid+5*k,y},{mid,y+6*k},passTeal);

        const auto text = value > 0 ? PassNumber(value) : std::string("0 ") + readout::Unit();
        Font font(fMonoBold,current ? kMono : kSmall);
        const float full = ImGui::CalcTextSize(text.c_str()).x, scale = std::min(1.f,(cell-6*k)/full);
        const float size = ImGui::GetFontSize()*scale, half = full*scale*.5f;
        if (size < 8*k) continue; // Keep the staircase when digits would be illegible.
        if (current) dl->AddRectFilled({mid-half-2*k,y-19*k},{mid+half+2*k,y},passTeal);
        dl->AddText(ImGui::GetFont(),size,{mid-half,y-(19*k+size)*.5f},current ? kPaper : next ? kInk : kMuted,text.c_str());
    }
    dl->PopClipRect();
}
