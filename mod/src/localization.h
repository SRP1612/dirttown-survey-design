#pragma once
#include "sentence.h"
#include "imgui.h"
#include "imgui_internal.h"

namespace l10n {
// Preference only. Resolve faces during drawing, never retain game font pointers across frames.
inline int language = 0;

struct Label {
    const char* text;
    ImFont* font;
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
} // namespace l10n
