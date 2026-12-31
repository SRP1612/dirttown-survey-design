#pragma once
#include "controller.h"
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace keybind {

// Shared by the physical key recorder and the mouse picker.
struct Group {
    const char* label;
    std::vector<std::string> keys;
};
inline const Group groups[] = {
    {"Letters", {"A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z"}},
    {"Numbers", {"1","2","3","4","5","6","7","8","9","0"}},
    {"Numpad", {"Num7","Num8","Num9","Num4","Num5","Num6","Num1","Num2","Num3","Num0","Num.","Num+","Num-","Num*","Num/"}},
    {"Function", {"F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12",
                  "F13","F14","F15","F16","F17","F18","F19","F20","F21","F22","F23","F24"}},
    {"Mouse", {"Mouse3","Mouse4","Mouse5"}},
    {"Other", {"Space","Home","End","PgUp","PgDn","Ins","Up","Down","Left","Right","Caps","ScrLk","Pause",
               ";","/","\x60","[","\\","]","'",",",".","-","="}},
};

// KeyName returns display labels. SetSetting needs the loader's INI spelling.
inline std::string IniName(const std::string& key) {
    if (key == "Num+") return "NumpadPlus";
    if (key == "Num-") return "NumpadMinus";
    if (key == "Num*") return "NumpadStar";
    if (key == "Num/") return "NumpadSlash";
    if (key == "Num.") return "NumpadDot";
    if (key.starts_with("Num")) return "Numpad" + key.substr(3);
    if (key == "PgUp") return "PageUp";
    if (key == "PgDn") return "PageDown";
    if (key == "Ins") return "Insert";
    if (key == "Caps") return "CapsLock";
    if (key == "ScrLk") return "ScrollLock";
    return key;
}

struct Choice {
    std::string key;
    bool ctrl = false, alt = false, shift = false;

    std::string Text(bool ini = false) const {
        if (key.empty()) return "none";
        std::string out;
        if (ctrl) out += "Ctrl+";
        if (alt) out += "Alt+";
        if (shift) out += "Shift+";
        return out + (ini ? IniName(key) : key);
    }
    const Group* Category() const {
        for (const auto& group : groups)
            if (std::find(group.keys.begin(),group.keys.end(),key) != group.keys.end()) return &group;
        return nullptr;
    }
};

inline std::string Compact(std::string text) {
    std::erase_if(text, [](unsigned char c) { return std::isspace(c); });
    for (char& c : text) c = char(std::tolower((unsigned char)c));
    return text;
}
inline Choice Parse(const std::string& text) {
    auto rest = Compact(text);
    Choice c;
    while (true) {
        auto end = rest.find('+');
        if (end == std::string::npos || end + 1 == rest.size()) break;
        const auto mod = rest.substr(0,end);
        if (mod == "ctrl" || mod == "control") c.ctrl = true;
        else if (mod == "alt") c.alt = true;
        else if (mod == "shift") c.shift = true;
        else break;
        rest.erase(0,end + 1);
    }
    if (rest.empty() || rest == "none" || rest == "off" || rest == "nothing") return {};
    if (rest == "middlemouse") rest = "mouse3";
    if (rest == "spacebar") rest = "space";
    if (rest == "pgdown") rest = "pgdn";
    if (rest.starts_with("arrow")) rest.erase(0,5);
    if (rest.ends_with("arrow")) rest.resize(rest.size()-5);
    for (const auto& group : groups)
        for (const auto& key : group.keys)
            if (Compact(key) == rest || Compact(IniName(key)) == rest) { c.key = key; return c; }
    c.key = rest; // Legacy binding outside the picker. Never save it as a new key.
    return c;
}

inline std::vector<Choice> Alternatives(std::string text) {
    for (char& c : text) c = std::isspace((unsigned char)c) ? ' ' : char(std::tolower((unsigned char)c));
    std::vector<Choice> out;
    size_t start = 0;
    for (;;) {
        auto end = text.find(" or ",start);
        auto slash = text.find(" / ",start);
        auto next = std::min(end,slash);
        out.push_back(Parse(text.substr(start,next-start)));
        if (next == std::string::npos) return out;
        start = next + (next == end ? 4 : 3);
    }
}

// The loader can also fire a plain shortcut with Shift held.
inline bool Overlap(const Choice& a, const Choice& b) {
    return !a.key.empty() && a.key == b.key && a.ctrl == b.ctrl && a.alt == b.alt;
}
// The loader can display multiple keys and a controller label on one line.
// A map fallback must not replay a history shortcut the loader already owns.
inline bool HasCtrlKey(const std::string& bindings, const char* key) {
    for (const auto& choice : Alternatives(bindings))
        if (choice.ctrl && !choice.alt && !choice.shift && choice.key==key) return true;
    return false;
}
// Old or hand-edited INIs may predate the editor's reservation of Ctrl+Y.
// Keep an unrelated alternative usable. Never rewrite the player's file.
inline bool OwnersOnRedo(const std::string& bindings, bool ctrlY) {
    bool reserved=false, other=false;
    for (const auto& c : Alternatives(bindings)) {
        if (c.key.empty()) continue;
        if (c.ctrl && !c.alt && c.key=="Y") reserved=true;
        else other=true;
    }
    return reserved && (ctrlY || !other);
}
inline std::string Check(const std::string& name, const Choice& c) {
    if (c.key.empty()) return name == "show map" ? "Keep a shortcut to reopen the map and change keys." : "";
    if (!c.Category()) return "Choose a supported key.";
    if (c.shift && (name == "volumes" || name == "show in world"))
        return "Shift is reserved for this action's second function.";
    if (c.shift && c.key.starts_with("Num") && (c.key == "Num." || std::isdigit((unsigned char)c.key.back())))
        return "Shift changes numpad numbers to navigation keys. Choose another combination.";
    if (c.alt && (c.key == "F4" || c.key == "Space")) return "Reserved by Windows.";
    if (!c.ctrl && !c.alt && (c.key == "F1" || c.key == "/" || c.key == "F8"))
        return "Reserved for map help or the game's debug capture.";
    if (c.ctrl && !c.alt && (c.key == "D" || (c.key == "Z" && (name != "undo edit" || c.shift)) ||
                            (c.key == "Y" && (name != "redo edit" || c.shift))))
        return "Reserved for cancel, undo or redo on the map.";
    return {};
}

// One press can begin and end between two map frames.
struct Stroke {
    Choice choice;
    bool pressed = false, cancel = false, held = false;
};

// The host stores keyboard and mouse alternatives together. A column edit
// changes the shortcut the editor shows, the first for that device, and
// preserves every other alternative in host order.
inline std::string ReplaceSlot(const std::string& original, int slot, const Choice& choice) {
    if (!slot) return choice.Text(true);
    std::vector<std::string> keys;
    auto append = [&](const Choice& key) {
        const auto text = key.Text(true);
        if (!key.key.empty() && std::find(keys.begin(),keys.end(),text) == keys.end()) keys.push_back(text);
    };
    bool replaced = false;
    for (const auto& old : Alternatives(original)) {
        const bool shown = !replaced && !old.key.empty() && old.key.starts_with("Mouse") == (slot == 2);
        append(shown ? choice : old);
        replaced |= shown;
    }
    if (!replaced) append(choice);
    std::string out;
    for (const auto& key : keys) out += (out.empty() ? "" : " or ") + key;
    return out.empty() ? "none" : out;
}

struct Editor {
    int slot = 0; // 0 replaces the full shortcut, 1 keyboard, 2 mouse
    enum Input { Ready, Listening, Releasing, Picker };
    Input input = Ready;
    bool Capturing() const { return input == Listening || input == Releasing; }
    std::string setting, original, error;
    bool gamepad = false, clearButton = false;
    controller::Button button;
    Choice draft;
    const Group* group = groups;
    void Select(const Choice& choice) {
        draft = choice;
        if (auto category = choice.Category()) group = category;
        error.clear();
    }
};
} // namespace keybind
