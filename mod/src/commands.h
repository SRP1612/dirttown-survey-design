#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <string_view>
#include <utility>

// One physical press, one existing command handler, no replay across frames.
// Drop requests when their panel, selection or permission is unavailable.
namespace commands {
inline std::string_view pending, menu;
// The toolbar menu a shortcut opened just to reach its command.
inline ImGuiID ownedPopup = 0;
inline std::string_view ownedMenu;
inline bool closing = false;
inline void Begin(std::string_view action = {}, std::string_view parent = {}) {
    pending = action;
    menu = parent;
}
inline bool Take(std::string_view action) {
    if (pending != action || action.empty()) return false;
    Begin();
    return true;
}
inline bool Available() {
    // A popup owns input until dismissed. A child of that popup is fine.
    const auto& g = *ImGui::GetCurrentContext();
    return g.OpenPopupStack.Size == g.BeginPopupStack.Size && !g.IO.WantTextInput && !g.IO.AppFocusLost;
}
#ifdef SD_PANEL_FIXTURE
inline void (*observeItem)(std::string_view,const ImRect&)=nullptr;
#endif
inline bool Hit(std::string_view action, bool clicked) {
#ifdef SD_PANEL_FIXTURE
    if (observeItem) observeItem(action,GImGui->LastItemData.Rect);
#endif
    if (pending != action) return clicked;
    if (clicked) { Begin(); return true; }
    if (!Available() || (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled)) return false;
    return Take(action);
}
// Repeated actions have no stable row number. Require an explicit pointer target.
inline bool Target(std::string_view action, bool clicked) {
    if (!clicked && pending == action && !ImGui::IsItemHovered()) closing = false; // leave the menu open to aim
    if (!clicked && (pending != action || !ImGui::IsItemHovered())) return false;
    return Hit(action,clicked);
}
inline bool Open(const char* id, ImGuiID popup) {
    if (menu != id || !Available() || (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled)) return false;
    const bool browse = pending.starts_with("menu ");
    ownedPopup = browse ? 0 : popup;
    ownedMenu = browse ? std::string_view{} : std::string_view(id);
    if (browse) Begin();
    return true;
}
// Call Enter and Leave inside the menu. True from Enter: its own shortcut was pressed again, so close it.
// True from Leave: it was open only for the command that just had its turn.
inline bool Enter(const char* id, ImGuiID popup) {
    const bool again = menu == id && pending.starts_with("menu ") && Available();
    if (again) Begin();
    closing = !again && menu == id && ownedPopup == popup;
    return again;
}
inline void Keep() { closing = false; } // a confirmation or a value the player has to read
inline bool Leave() { return std::exchange(closing,false); }
// Before anything is drawn. Cancel closes whatever menu is open. Any other command only
// replaces a menu that a shortcut left open, never one the player opened.
inline void Dismiss() {
    const auto& g = *ImGui::GetCurrentContext();
    if (pending.empty() || g.OpenPopupStack.Size <= g.BeginPopupStack.Size || g.IO.WantTextInput || g.IO.AppFocusLost) return;
    const bool cancel = pending == "map cancel";
    if (!cancel && (g.OpenPopupStack[g.BeginPopupStack.Size].PopupId != ownedPopup || menu == ownedMenu)) return;
    ImGui::ClosePopupToLevel(g.BeginPopupStack.Size,true);
    ownedPopup = 0;
    if (cancel) Begin();
}
} // namespace commands
