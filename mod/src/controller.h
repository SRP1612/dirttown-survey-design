#pragma once
#include <bitset>
#include <charconv>
#include <map>
#include <string>
#include <string_view>

namespace controller {
// DIJOYSTATE2 has 128 buttons and four POV hats. Ignore analogue axes.
using Buttons = std::bitset<128 + 4 * 4>;
inline void SetHat(Buttons& buttons, unsigned hat, unsigned angle) {
    if (hat < 4 && angle < 36000 && angle % 9000 == 0)
        buttons.set(128 + 4 * hat + angle / 9000);
}

struct Button {
    std::string device;   // DirectInput instance GUID, independent of enumeration order
    unsigned index = 0;
    bool operator==(const Button&) const = default;
    std::string Encode() const {
        return device.empty() ? "" : device + "/" + std::to_string(index + 1);
    }
    std::string Label() const {
        if (device.empty()) return "none";
        if (index < 128) return "Button " + std::to_string(index + 1);
        static const char* dirs[] = {"Up","Right","Down","Left"};
        return "Hat " + std::to_string(1 + (index-128)/4) + " " + dirs[index%4];
    }
    static Button Parse(std::string_view token) {
        if (token.size() < 34 || token[32] != '/' ||
            token.substr(0,32).find_first_not_of("0123456789ABCDEF") != token.npos) return {};
        unsigned n = 0;
        const auto end = token.data()+token.size();
        auto r = std::from_chars(token.data()+33,end,n);
        if (r.ec != std::errc{} || r.ptr != end || !n || n > Buttons{}.size()) return {};
        return {std::string(token.substr(0,32)),n-1};
    }
};

struct Bindings {
    std::map<std::string,Button,std::less<>> byAction;
    Button Get(const std::string& action) const {
        auto it = byAction.find(action);
        return it == byAction.end() ? Button{} : it->second;
    }
    std::string Assign(const std::string& action, const std::string& token) {
        if (token.empty()) { byAction.erase(action); return {}; }
        auto button = Button::Parse(token);
        if (button.device.empty()) return "Choose a controller button.";
        for (const auto& [name,b] : byAction)
            if (name != action && button == b) return "Already used by " + name + ". Clear that button first.";
        byAction[action] = button;
        return {};
    }
    std::string Encode() const {
        std::string out;
        for (const auto& [name,b] : byAction) out += name + "=" + b.Encode() + "\n";
        return out;
    }
    template<class Editable>
    void Load(std::string_view text, Editable editable) {
        byAction.clear();
        while (!text.empty()) {
            const auto end = text.find_first_of("\r\n");
            auto line = text.substr(0,end);
            auto split = line.find('=');
            if (split != line.npos) {
                std::string name(line.substr(0,split));
                if (editable(name)) Assign(name,std::string(line.substr(split+1)));
            }
            if (end == text.npos) break;
            text.remove_prefix(end+1);
        }
    }
};

struct State {
    Buttons previous, held, pressed;
    bool ready = false;
    void Sample(Buttons down, bool enabled) {
        // First read after attach/focus, and any buttons used in the editor,
        // must be released before they can start an action (including holds).
        pressed = ready ? down & ~previous : Buttons{};
        previous = down;
        ready = true;
        held = enabled ? (held & down) | pressed : Buttons{};
    }
};
} // namespace controller
