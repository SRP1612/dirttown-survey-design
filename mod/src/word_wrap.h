#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace wordwrap {
// Bytes of a leading degree sign or superscript two or three, which stay with the text before them.
inline size_t MarkLength(std::string_view text) {
    return text.starts_with("\xc2\xb0") || text.starts_with("\xc2\xb2") || text.starts_with("\xc2\xb3") ? 2 : 0;
}
// Bytes of a leading unit such as yd and its superscript three (or t/m and its three), else 0.
inline size_t UnitLength(std::string_view text) {
    size_t n = 0;
    while (n < text.size() && ((text[n] >= 'a' && text[n] <= 'z') || (text[n] >= 'A' && text[n] <= 'Z') || text[n] == '/')) ++n;
    const auto mark = text.substr(n);
    return n && (mark.starts_with("\xc2\xb2") || mark.starts_with("\xc2\xb3")) ? n + 2 : 0;
}
// Bytes of " yd" and its superscript directly after a number, else 0.
inline size_t ValueUnitLength(std::string_view number, std::string_view rest) {
    if (number.empty() || number.back() < '0' || number.back() > '9' || !rest.starts_with(' ')) return 0;
    const size_t unit = UnitLength(rest.substr(1));
    return unit ? unit + 1 : 0;
}

// The panel's own word wrap: ImGui 1.92.9's wrap broke "open the map" as "open t / he map" in game (2026-12-14),
// and Dim() lines did not wrap at all (the red "First:" line ran off the sheet). Lines break at spaces only; a word
// wider than the line goes on a line of its own. A number keeps its squared or cubed unit when both fit.
// measure(text) = its width in the font it is drawn with.
template <class Measure> std::vector<std::string> BreakLines(const std::string& text, float width, Measure measure) {
    std::vector<std::string> out;
    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ') i++;
        size_t j = i;
        while (j < text.size() && text[j] != ' ') j++;
        if (j == i) break;
        if (ValueUnitLength(std::string_view(text).substr(i, j - i), std::string_view(text).substr(j))) {
            size_t end = j + 1;
            while (end < text.size() && text[end] != ' ') end++;
            if (measure(text.substr(i, end - i)) <= width) j = end;
        }
        const std::string word = text.substr(i, j - i);
        const std::string tryLine = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(tryLine) > width) { out.push_back(line); line = word; }
        else line = tryLine;
        i = j;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// Chinese can break between characters. Include spaces and Latin words in
// the same fit pass so a long unspaced prefix doesn't force an extra line.
template <class Measure> std::vector<std::string> BreakChinese(std::string_view text, float width, Measure measure) {
    std::vector<std::string> out;
    std::string line;
    while (!text.empty()) {
        bool space = text.front() == ' ';
        while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
        if (text.empty()) break;
        // Keep an opening parenthesis with the next token, even before an ASCII number or key.
        constexpr std::string_view opening = "\xef\xbc\x88";
        auto content = text;
        while (content.starts_with(opening)) {
            const auto next = content.find_first_not_of(' ', opening.size());
            if (next == std::string_view::npos) break;
            content.remove_prefix(next);
        }
        const size_t prefix = text.size() - content.size();
        size_t n = 1;
        if (static_cast<unsigned char>(content.front()) < 0x80) {
            // ASCII keys, signed numbers and units are indivisible.
            while (n < content.size() && content[n] != ' ' && static_cast<unsigned char>(content[n]) < 0x80) ++n;
            n += MarkLength(content.substr(n)); // keep the degree sign or superscript with its number or unit
        } else {
            while (n < content.size() && (content[n] & 0xc0) == 0x80) ++n;
            // Keep "press <key>" together when it can fit on a fresh line.
            if (content.starts_with("\xe6\x8c\x89 ")) { // U+6309
                size_t end = n + 1;
                while (end < content.size() && content[end] != ' ' && static_cast<unsigned char>(content[end]) < 0x80) ++end;
                if (content.substr(end).starts_with(" \xe9\x94\xae") && measure(std::string(text.substr(0, prefix + end + 4))) <= width)
                    n = end + 4; // space and U+952E
            }
        }
        // Keep closing punctuation, including full-width ), with the preceding token.
        const auto close = [&](size_t end) {
            constexpr std::string_view closing = "\xef\xbc\x8c\xe3\x80\x82\xe3\x80\x81\xef\xbc\x9f\xef\xbc\x81\xef\xbc\x89";
            while (end + 3 <= text.size() && closing.find(text.substr(end, 3)) != std::string_view::npos) end += 3;
            return end;
        };
        const size_t unit = ValueUnitLength(content.substr(0, n), content.substr(n));
        n = close(prefix + n);
        // Keep a number with its squared or cubed unit when both can fit on a fresh line.
        if (unit) {
            const size_t end = close(n + unit);
            if (measure(std::string(text.substr(0, end))) <= width) n = end;
        }
        const std::string token(text.substr(0, n));
        const std::string next = line + (space && !line.empty() ? " " : "") + token;
        if (!line.empty() && measure(next) > width) { out.push_back(line); line = token; }
        else line = next;
        text.remove_prefix(n);
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// Slip variant: split an oversized word only when necessary, keeping numbers intact.
template <class Measure> std::vector<std::string> BreakFit(const std::string& text, float width, Measure measure) {
    // UTF-8 lead bytes for common Han characters (U+4E00..U+9FFF).
    if (text.find_first_of("\xe4\xe5\xe6\xe7\xe8\xe9") != std::string::npos)
        return BreakChinese(text, width, measure);
    std::vector<std::string> out;
    for (const auto& line : BreakLines(text, width, measure)) {
        if (measure(line) <= width) { out.push_back(line); continue; }
        // A number inside an unspaced Chinese sentence should protect just the
        // numeric token, not the whole line. Keep the old rule for Latin text.
        bool number = false, wide = false;
        for (unsigned char c : line) {
            if (c >= '0' && c <= '9') number = true;
            if (c >= 0xe0) wide = true;
        }
        if (number && !wide) { out.push_back(line); continue; }
        size_t start = 0;
        while (start < line.size()) {
            size_t end = start, fit = start;
            while (end < line.size()) {
                if (wide && static_cast<unsigned char>(line[end]) < 0x80) {
                    // Keep embedded ASCII such as -0.25m and Ctrl+D together.
                    do { ++end; } while (end < line.size() && static_cast<unsigned char>(line[end]) < 0x80);
                } else if (const size_t unit = UnitLength(std::string_view(line).substr(end))) {
                    end += unit;
                } else {
                    ++end;
                    while (end < line.size() && (static_cast<unsigned char>(line[end]) & 0xc0) == 0x80) ++end;
                }
                end += MarkLength(std::string_view(line).substr(end));
                if (measure(line.substr(start, end - start)) > width && fit > start) break;
                fit = end;
            }
            out.push_back(line.substr(start, fit - start)); start = fit;
        }
    }
    return out;
}

} // namespace wordwrap
