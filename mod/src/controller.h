#pragma once
#include <bitset>
#include <charconv>
#include <map>
#include <set>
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
    using DeviceBindings = std::map<std::string,Button,std::less<>>;
    std::map<std::string,DeviceBindings,std::less<>> byAction;

    const DeviceBindings& For(std::string_view action) const {
        static const DeviceBindings empty;
        const auto it = byAction.find(action);
        return it == byAction.end() ? empty : it->second;
    }
    Button Get(std::string_view action, std::string_view device) const {
        const auto& buttons = For(action);
        const auto it = buttons.find(device);
        return it == buttons.end() ? Button{} : it->second;
    }
    // Stick numbers follow GUID order, independently of attach order.
    int Stick(const std::string& device) const {
        std::set<std::string_view> devices;
        for (const auto& [name,buttons] : byAction)
            for (const auto& [id,button] : buttons) devices.insert(id);
        const auto it = devices.find(device);
        return devices.size() < 2 || it == devices.end() ? 0 : 1 + int(std::distance(devices.begin(),it));
    }
    std::string Label(const Button& b) const {
        const int stick = Stick(b.device);
        return (stick ? "Stick " + std::to_string(stick) + " " : "") + b.Label();
    }
    std::string_view Conflict(std::string_view action, const Button& button) const {
        for (const auto& [name,buttons] : byAction) {
            if (name == action) continue;
            const auto it = buttons.find(button.device);
            if (it != buttons.end() && it->second == button) return name;
        }
        return {};
    }
    std::string Assign(const std::string& action, std::string_view token) {
        auto button = Button::Parse(token);
        if (button.device.empty()) return "Choose a controller button.";
        if (const auto other = Conflict(action,button); !other.empty())
            return "Already used by " + std::string(other) + ". Clear that button first.";
        byAction[action].insert_or_assign(button.device,button);
        return {};
    }
    // Match the original button too, so a delayed Clear can't remove its replacement.
    bool Clear(std::string_view action, const Button& button) {
        if (button.device.empty() || Get(action,button.device) != button) return false;
        const auto it = byAction.find(action);
        it->second.erase(button.device);
        if (it->second.empty()) byAction.erase(it);
        return true;
    }
    std::string Encode() const {
        std::string out;
        for (const auto& [name,buttons] : byAction)
            for (const auto& [id,button] : buttons) out += name + "=" + button.Encode() + "\n";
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
                if (editable(name)) {
                    const auto token = line.substr(split+1);
                    if (token.empty()) byAction.erase(name); // legacy explicit unbind
                    // Keep a button that a hand-edited file gives to two actions, so the map can show it.
                    else if (auto button = Button::Parse(token); !button.device.empty())
                        byAction[name].insert_or_assign(button.device,button);
                }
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
