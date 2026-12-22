#pragma once
#include "messages.h"
#include <initializer_list>
#include <string>
#include <string_view>

namespace l10n {
// Only numbered slots from the checked catalog are interpreted. An argument
// (including a player name containing braces or percent signs) is always data.
struct Sentence {
    int index;
    bool complete = true;

    std::string operator()(Message msg, std::initializer_list<std::string_view> args = {}) {
        const char* pattern = msg.text[index];
        if (!pattern) { complete = false; return {}; }
        if (!args.size()) return pattern;
        std::string out;
        for (const char* p = pattern; *p; ++p) {
            if (*p != '{') { out += *p; continue; }
            const auto n = static_cast<size_t>(p[1] - '0');
            if (n >= args.size() || p[2] != '}') { complete = false; return {}; }
            out += args.begin()[n];
            p += 2;
        }
        return out;
    }
};

} // namespace l10n
