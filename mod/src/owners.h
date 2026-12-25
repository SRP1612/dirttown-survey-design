// owners.h - who may edit each grade stick group in a multiplayer session (pure logic, no game, no Windows).
//
// The host's game decides: a guest's stick edit reaches the host as a request, and the host's mod refuses it when
// the group (colour) is not open to that guest's player number (mpowner.h). The host may always edit everything.
//
// A table is 8 masks, one a group: bit p = player p may edit it (p = 1..31, the session's numbers; 0 is the host
// and is always allowed). kEveryone = no limit. `on` false = nothing is enforced.
//
// File (<output>\sites\<site>\<save>_owners.txt), one line a group, '#' comments, names in any case:
//     enforce = on
//     Red = everyone
//     Blue = 1 3            (players 1 and 3, and the host)
//     Green = host          (the host only)
// A group with no line is open to everyone. Words "player", "players", "and", commas and a "P" before a number are
// allowed ("Blue = players P1, P3").
#pragma once
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace owners {

constexpr uint32_t kEveryone = 0xFFFFFFFFu;
constexpr int kMaxPlayer = 31;
inline const char* const kGroup[8] = {"Red", "Blue", "Yellow", "Green", "Black", "Purple", "Pink", "Cyan"};

struct Table {
    bool on = false;
    uint32_t mask[8] = {kEveryone, kEveryone, kEveryone, kEveryone, kEveryone, kEveryone, kEveryone, kEveryone};
    bool operator==(const Table& o) const {
        if (on != o.on) return false;
        for (int i = 0; i < 8; i++) if (mask[i] != o.mask[i]) return false;
        return true;
    }
    bool operator!=(const Table& o) const { return !(*this == o); }
};

// may player (0 = host, 1.. = guests) edit group area? Anything outside the table's range is let through: the game's
// own checks refuse a bad group, and an unknown player number must not lock a group by accident.
inline bool Allowed(const Table& t, int area, int player) {
    if (!t.on || player <= 0 || area < 0 || area > 7) return true;
    if (t.mask[area] == kEveryone) return true;
    if (player > kMaxPlayer) return false;
    return (t.mask[area] >> player) & 1u;
}
inline bool Allowed(bool on, uint32_t mask, int player) {
    Table t; t.on = on; t.mask[0] = mask;
    return Allowed(t, 0, player);
}

// "everyone", "host only", "host + 1, 3"
inline std::string Describe(uint32_t mask) {
    if (mask == kEveryone) return "everyone";
    std::string s;
    for (int p = 1; p <= kMaxPlayer; p++)
        if ((mask >> p) & 1u) { if (!s.empty()) s += ", "; s += std::to_string(p); }
    return s.empty() ? "host only" : "host + " + s;
}

inline int GroupIndex(const std::string& name) {
    for (int k = 0; k < 8; k++) {
        const char* g = kGroup[k];
        if (name.size() != strlen(g)) continue;
        bool same = true;
        for (size_t i = 0; i < name.size() && same; i++) same = tolower((unsigned char)name[i]) == tolower((unsigned char)g[i]);
        if (same) return k;
    }
    return -1;
}

inline std::string Serialise(const Table& t) {
    std::string s = "# Survey and Design: who may edit each grade stick group in a multiplayer session.\n"
                    "# The host's game decides. Players are the session's numbers (1 = a guest; the host may always edit).\n"
                    "# group = everyone | host | player numbers (Blue = 1 3)\n";
    s += std::string("enforce = ") + (t.on ? "on" : "off") + "\n";
    for (int i = 0; i < 8; i++) {
        s += kGroup[i]; s += " = ";
        if (t.mask[i] == kEveryone) s += "everyone";
        else {
            std::string ps;
            for (int p = 1; p <= kMaxPlayer; p++) if ((t.mask[i] >> p) & 1u) { if (!ps.empty()) ps += ' '; ps += std::to_string(p); }
            s += ps.empty() ? "host" : ps;
        }
        s += '\n';
    }
    return s;
}

namespace detail {
inline std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    return s.substr(a, b - a);
}
inline std::string Lower(std::string s) { for (char& c : s) c = char(tolower((unsigned char)c)); return s; }
}  // namespace detail

// Reads a table; false (with *err naming the first bad line) when a line could not be read. Lines that were read
// still count. A mistake can only narrow access: a group keeps the players that could be read (none = host only), a
// line that names no known group makes every group without a line of its own host only, and an unclear enforce is on.
// Starts from a fresh table (everything open, off).
inline bool Parse(const std::string& text, Table* out, std::string* err = nullptr) {
    using namespace detail;
    Table t;
    bool ok = true, stray = false, enforce = false, listed[8] = {}; int lineNo = 0;
    auto bad = [&](const std::string& why) { if (ok && err) *err = "line " + std::to_string(lineNo) + ": " + why; ok = false; };
    size_t pos = 0;
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) pos = 3;
    while (pos <= text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(pos, e - pos);
        pos = e + 1; lineNo++;
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        line = Trim(line);
        if (line.empty()) { if (e == text.size()) break; continue; }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            bad("no '='");
            const std::string word = Lower(line.substr(0, line.find_first_of(" \t:")));
            if (word == "enforce") t.on = enforce = true;
            else if (const int g = GroupIndex(word); g >= 0) { t.mask[g] = 0; listed[g] = true; }
            else stray = true;
            continue;
        }
        const std::string key = Lower(Trim(line.substr(0, eq))), val = Lower(Trim(line.substr(eq + 1)));
        if (key == "enforce") {
            enforce = true;
            if (val == "on" || val == "yes" || val == "1" || val == "true") t.on = true;
            else if (val == "off" || val == "no" || val == "0" || val == "false") t.on = false;
            else { bad("enforce is on or off"); t.on = true; }
            continue;
        }
        const int g = GroupIndex(key);
        if (g < 0) { stray = true; bad("'" + key + "' is not a group (Red, Blue, Yellow, Green, Black, Purple, Pink, Cyan)"); continue; }
        listed[g] = true;
        uint32_t m = 0; bool every = false, lineOk = true;
        std::string tok;
        auto take = [&]() {
            if (tok.empty()) return;
            if (tok == "everyone" || tok == "all" || tok == "*") every = true;
            else if (tok == "host" || tok == "none" || tok == "player" || tok == "players" || tok == "and" || tok == "+") {}
            else {
                std::string d = tok;
                if (d.size() > 1 && d[0] == 'p') d.erase(0, 1);
                bool digits = !d.empty() && d.size() <= 2;
                for (char c : d) digits = digits && c >= '0' && c <= '9';
                const int p = digits ? atoi(d.c_str()) : -1;
                if (p == 0) {}                                     // 0 is the host: always allowed
                else if (p >= 1 && p <= kMaxPlayer) m |= 1u << p;
                else { bad("'" + tok + "' is not a player number (1 to 31), everyone or host"); lineOk = false; }
            }
            tok.clear();
        };
        for (char c : val) {
            if (c == ' ' || c == '\t' || c == ',' || c == ';') take();
            else tok += c;
        }
        take();
        if (val.empty()) bad("no players after '='");
        t.mask[g] = every && lineOk ? kEveryone : m;
    }
    if (stray) {
        for (int g = 0; g < 8; g++) if (!listed[g]) t.mask[g] = 0;
        if (!enforce) t.on = true;
    }
    *out = t;
    return ok;
}

}  // namespace owners
