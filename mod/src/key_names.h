// Adapted from Dirt Town Mod Loader v4.0.6, Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
#pragma once
#include <windows.h>
#include <string>

namespace keybind {
// Match the virtual keys used by both hosts, including OEM and numpad keys.
struct KeyName { const char* name; unsigned short vk; const char* chip; };
inline constexpr KeyName kNames[] = {
    { "pageup", VK_PRIOR, "PgUp" }, { "pgup", VK_PRIOR, "PgUp" }, { "pagedown", VK_NEXT, "PgDn" }, { "pgdn", VK_NEXT, "PgDn" },
    { "pgdown", VK_NEXT, "PgDn" }, { "home", VK_HOME, "Home" }, { "end", VK_END, "End" }, { "insert", VK_INSERT, "Ins" },
    { "ins", VK_INSERT, "Ins" }, { "delete", VK_DELETE, "Del" }, { "del", VK_DELETE, "Del" }, { "up", VK_UP, "Up" },
    { "down", VK_DOWN, "Down" }, { "left", VK_LEFT, "Left" }, { "right", VK_RIGHT, "Right" }, { "space", VK_SPACE, "Space" },
    { "spacebar", VK_SPACE, "Space" }, { "tab", VK_TAB, "Tab" }, { "enter", VK_RETURN, "Enter" }, { "return", VK_RETURN, "Enter" },
    { "backspace", VK_BACK, "Bksp" }, { "capslock", VK_CAPITAL, "Caps" }, { "pause", VK_PAUSE, "Pause" },
    { "scrolllock", VK_SCROLL, "ScrLk" }, { "mouse3", VK_MBUTTON, "Mouse3" }, { "middlemouse", VK_MBUTTON, "Mouse3" },
    { "mouse4", VK_XBUTTON1, "Mouse4" }, { "mouse5", VK_XBUTTON2, "Mouse5" },
    { "numpadplus", VK_ADD, "Num+" }, { "numpadminus", VK_SUBTRACT, "Num-" }, { "numpadstar", VK_MULTIPLY, "Num*" },
    { "numpadslash", VK_DIVIDE, "Num/" }, { "numpaddot", VK_DECIMAL, "Num." },
    { ";", VK_OEM_1, ";" }, { "/", VK_OEM_2, "/" }, { "`", VK_OEM_3, "`" }, { "[", VK_OEM_4, "[" }, { "\\", VK_OEM_5, "\\" },
    { "]", VK_OEM_6, "]" }, { "'", VK_OEM_7, "'" }, { ",", VK_OEM_COMMA, "," }, { ".", VK_OEM_PERIOD, "." },
    { "-", VK_OEM_MINUS, "-" }, { "=", VK_OEM_PLUS, "=" },
};

inline std::string Chip(unsigned vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "Num" + std::to_string(vk - VK_NUMPAD0);
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, char(vk));
    for (const auto& k : kNames) if (k.vk == vk) return k.chip;
    return {};
}
} // namespace keybind
