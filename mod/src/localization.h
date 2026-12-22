#pragma once
#include "messages.h"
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
} // namespace l10n
