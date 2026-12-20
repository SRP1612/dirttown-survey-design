// Adapted from Dirt Town Mod Loader v4.0.6, Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
#pragma once
namespace standalone {
using namespace paper;
float Scale() {
    float h = ImGui::GetIO().DisplaySize.y; if (h <= 0) h = 1080.0f;
    float s = h < 800 ? 0.8f : h < 1300 ? 1.0f : h < 1700 ? 1.25f : h < 2000 ? 1.5f : 2.0f;
    return s;
}

void Style(ImGuiStyle& s, float k) {
    auto r = [k](float v) { return float(int(v * k + 0.5f)); };
    s.WindowRounding = s.ChildRounding = s.FrameRounding = s.GrabRounding = s.PopupRounding = s.ScrollbarRounding = 0;
    s.WindowBorderSize = s.ChildBorderSize = 0; s.PopupBorderSize = 1;
    s.WindowPadding = ImVec2(r(26), r(20)); s.FramePadding = ImVec2(r(9), r(6.5f));
    s.ItemSpacing = ImVec2(r(8), r(6)); s.ItemInnerSpacing = ImVec2(r(8), r(5));
    s.ScrollbarSize = r(9); s.GrabMinSize = r(12); s.WindowMinSize = ImVec2(8, 8);   // the slips are small; the sheets set their size
    s.Alpha = 1.0f;
    const ImVec4 ink = ImGui::ColorConvertU32ToFloat4(kInk), none(0, 0, 0, 0);
    auto inkA = [&](float a) { return ImVec4(ink.x, ink.y, ink.z, a); };
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = ink; c[ImGuiCol_TextDisabled] = ImGui::ColorConvertU32ToFloat4(kMuted);
    c[ImGuiCol_WindowBg] = none; c[ImGuiCol_ChildBg] = none; c[ImGuiCol_Border] = ink;
    c[ImGuiCol_PopupBg] = ImGui::ColorConvertU32ToFloat4(kPaperTop);
    c[ImGuiCol_ScrollbarBg] = inkA(0.05f); c[ImGuiCol_ScrollbarGrab] = inkA(0.30f);
    c[ImGuiCol_ScrollbarGrabHovered] = inkA(0.45f); c[ImGuiCol_ScrollbarGrabActive] = inkA(0.60f);
    c[ImGuiCol_NavCursor] = none;
}

}
