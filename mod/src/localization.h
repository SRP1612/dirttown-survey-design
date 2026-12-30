#pragma once
#include "sentence.h"
#include <algorithm>
#include <iterator>
#include "imgui.h"
#include "imgui_internal.h"

namespace l10n {
// Preference only. Resolve faces during drawing, never retain game font pointers across frames.
inline int language = 0;

struct Label {
    const char* text;
    ImFont* font;
    bool always = false;   // a button's override is live text, such as an amount: English draws it too, not the id
};

inline bool Supports(ImFont* font, const char* text) {
    if (!font) return false;
    while (*text) {
        if (*text == '\n') { ++text; continue; } // multiline labels share a face, line breaks are layout
        unsigned int cp;
        const int bytes = ImTextCharFromUtf8(&cp, text, nullptr);
        if (bytes <= 0 || cp > IM_UNICODE_CODEPOINT_MAX || !font->IsGlyphInFont((ImWchar)cp)) return false;
        text += bytes;
    }
    return true;
}

// Use one face for measurement and drawing. Read the host's atlas without changing its sources.
inline Label Resolve(Message msg, ImFont* preferred, const char* suffix = "") {
    const char* text = msg.text[language];
    if (language && text && ImGui::GetCurrentContext()) {
        // A translated prefix can share a line with units or a compass bearing.
        auto covers = [&](ImFont* face) { return Supports(face, text) && Supports(face, suffix); };
        if (covers(preferred)) return {text, preferred};
        for (ImFont* face : ImGui::GetIO().Fonts->Fonts)
            if (face != preferred && covers(face)) return {text, face};
    }
    return {msg.text[0], preferred};
}
// Exact UI captions only. Keep the original string (including hidden IDs)
// for interaction, dispatch and evidence. Never run player names through this.
inline const Message* FindCaption(const char* id) {
    if (id) {
        std::string_view key(id);
        key = key.substr(0, key.find("##"));
        const auto end = std::end(captions);
        auto it = std::lower_bound(std::begin(captions), end, key,
            [](Message m, std::string_view s) { return m.text[0] < s; });
        if (it != end && key == it->text[0]) return it;
    }
    return nullptr;
}
inline Label Caption(const char* id, ImFont* preferred) {
    if (language) {
        if (const auto* msg = FindCaption(id)) {
            auto label = Resolve(*msg, preferred);
            if (label.text != msg->text[0]) return label;
        }
    }
    return {id, preferred};
}
// Scoped to one ImGui call. Only widgets append the original hash input.
class Display {
    Label label;
    std::string widget;
    bool pushed;
public:
    explicit Display(const char* text, bool id = false)
        : label(Caption(text, ImGui::GetFont())), pushed(label.text != text) {
        if (!pushed) return;
        if (id) widget = std::string(label.text) + "###" + text;
        ImGui::PushFont(label.font, 0);
    }
    Display(const Display&) = delete;
    ~Display() { if (pushed) ImGui::PopFont(); }
    const char* get() const { return widget.empty() ? label.text : widget.c_str(); }
};
// A formatted line owns its text. Its font belongs to this frame only.
struct Line {
    std::string text;
    ImFont* font;
};

// Build a whole sentence in one language, then select a face that covers
// everything, including inserted labels, signs, numbers and units.
template<class Build>
inline Line Compose(ImFont* preferred, Build build) {
    if (language && ImGui::GetCurrentContext()) {
        Sentence translated{language};
        auto text = build(translated);
        if (translated.complete) {
            if (Supports(preferred, text.c_str())) return {std::move(text), preferred};
            for (ImFont* face : ImGui::GetIO().Fonts->Fonts)
                if (face != preferred && Supports(face, text.c_str())) return {std::move(text), face};
        }
    }
    Sentence english{0};
    return {build(english), preferred};
}

inline Line Format(Message msg, ImFont* preferred, std::initializer_list<std::string_view> args = {}) {
    return Compose(preferred, [&](Sentence& t) { return t(msg, args); });
}
inline void ShowLine(Message message, std::initializer_list<std::string_view> args, bool wrap = false) {
    auto line = Format(message, ImGui::GetFont(), args);
    ImGui::PushFont(line.font, 0);
    if (wrap) ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(line.text.c_str());
    if (wrap) ImGui::PopTextWrapPos();
    ImGui::PopFont();
}
} // namespace l10n
