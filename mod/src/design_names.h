// design_names.h - the design manager's colour names (pure logic, no game, no files).
//
// A name is a label the player gives one of the game's 8 stick colours ("North haul"); the colour assignments never
// change. Names are kept per save next to the locks: <output>\site_data\<site>\<save>_names.txt
//     names-v1
//     0 North haul
//     3 Shop pad
// The main thread follows the save the other per-save files follow (g_atSite / g_atSave); Next says what to do when
// they change. A guest never reads or writes the file.
#pragma once
#include <array>
#include <sstream>
#include <string>

namespace design_names {

using Names = std::array<std::string, 8>;
inline constexpr size_t kMaxBytes = 32;

// a typed name made safe for one line of the file and the map: control characters (newlines, tabs) become spaces,
// runs of spaces one, trimmed, at most kMaxBytes bytes cut on a UTF-8 character boundary
inline std::string Clean(const std::string& s) {
    std::string o;
    for (char ch : s) {
        const unsigned char c = (unsigned char)ch;
        const bool space = c < 32 || c == 127 || c == ' ';
        if (space) { if (!o.empty() && o.back() != ' ') o += ' '; }
        else o += ch;
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    if (o.size() > kMaxBytes) {
        size_t n = kMaxBytes;
        while (n > 0 && ((unsigned char)o[n] & 0xC0) == 0x80) n--;   // o[n] starts the first character left out
        o.resize(n);
        while (!o.empty() && o.back() == ' ') o.pop_back();
    }
    return o;
}

inline std::string Serialize(const Names& n) {
    std::string out = "names-v1\n";
    for (int i = 0; i < 8; i++) { const std::string c = Clean(n[i]); if (!c.empty()) out += std::to_string(i) + " " + c + "\n"; }
    return out;
}
inline Names Parse(const std::string& text) {
    Names n;
    std::istringstream in(text); std::string line;
    if (!std::getline(in, line)) return n;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != "names-v1") return n;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() < 3 || line[0] < '0' || line[0] > '7' || line[1] != ' ') continue;
        n[line[0] - '0'] = Clean(line.substr(2));
    }
    return n;
}
inline bool Any(const Names& n) { for (auto& s : n) if (!s.empty()) return true; return false; }

// What to do when the site / save the per-save files belong to (at, atSave; at "" = not known) is no longer the one
// the names were read for (was, wasSave; was "" = not known yet). wrote: the log's last event wrote atSave (a Save As,
// or a new game's first save).
enum Act { kStay, kLoad, kHeld, kCarry, kClear };
// kLoad: read atSave's file (the names held go); kHeld: read it and keep the names set before the site was known on
// top (then write); kCarry: keep the names and write them to atSave's file; kClear: back on the menu / a new site not
// named yet: none
inline Act Next(const std::string& was, const std::string& wasSave, const std::string& at, const std::string& atSave, bool wrote) {
    if (at.empty()) return was.empty() ? kStay : kClear;
    if (was.empty()) return kHeld;
    if (was != at) return kLoad;
    if (wasSave == atSave) return kStay;
    return wrote ? kCarry : kLoad;
}

// "Red" or "Red "North haul"": the colour, then its name when it has one
inline std::string Title(const char* colour, const std::string& name) {
    return name.empty() ? std::string(colour) : std::string(colour) + " \"" + name + "\"";
}

}  // namespace design_names
