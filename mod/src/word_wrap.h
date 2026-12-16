#pragma once
#include <string>
#include <vector>

namespace wordwrap {
// The panel's own word wrap: ImGui 1.92.9's wrap broke "open the map" as "open t / he map" in game (2026-12-14),
// and Dim() lines did not wrap at all (the red "First:" line ran off the sheet). Lines break at spaces only; a word
// wider than the line goes on a line of its own. measure(text) = its width in the font it is drawn with.
template <class Measure> std::vector<std::string> BreakLines(const std::string& text, float width, Measure measure) {
    std::vector<std::string> out;
    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ') i++;
        size_t j = i;
        while (j < text.size() && text[j] != ' ') j++;
        if (j == i) break;
        const std::string word = text.substr(i, j - i);
        const std::string tryLine = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(tryLine) > width) { out.push_back(line); line = word; }
        else line = tryLine;
        i = j;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// Slip variant: split an oversized word only when necessary, keeping numbers intact.
template <class Measure> std::vector<std::string> BreakFit(const std::string& text, float width, Measure measure) {
    std::vector<std::string> out;
    for (const auto& line : BreakLines(text, width, measure)) {
        bool number = false;
        for (char c : line) if (c >= '0' && c <= '9') number = true;
        if (number || measure(line) <= width) { out.push_back(line); continue; }
        size_t start = 0;
        while (start < line.size()) {
            size_t end = start, fit = start;
            while (end < line.size()) {
                ++end;
                while (end < line.size() && (static_cast<unsigned char>(line[end]) & 0xc0) == 0x80) ++end;
                if (measure(line.substr(start, end - start)) > width && fit > start) break;
                fit = end;
            }
            out.push_back(line.substr(start, fit - start)); start = fit;
        }
    }
    return out;
}

} // namespace wordwrap
