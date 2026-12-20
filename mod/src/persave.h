// persave.h - per-save files (bend radii, group owners): their paths and when to switch (pure logic, no game).
//
// Stick ids are unique only within one save, so files keyed by them live per save:
//     <output>\site_data\<site>\<save>_curve_radii.txt  <save> = the save file's key
//     <output>\site_data\<site>\~unsaved_curve_radii.txt a new game before its first save
// The old per-map file (<output>\site_data\<site>_curve_radii.txt) seeds a save that has none; it is only read.
// The game's log names the site and the save late: "save: loaded ... from <path>" (before the site's line) when a
// save is opened, "save: wrote <path> at ..." on every save, "site 'start' loaded" back on the menu.
#pragma once
#include <charconv>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace persave {

inline std::string Slug(const std::string& s) {
    std::string o; bool us = false;
    for (char c : s) {
        if (isalnum((unsigned char)c)) { o += (char)tolower((unsigned char)c); us = false; }
        else if (!us && !o.empty()) { o += '_'; us = true; }
    }
    while (!o.empty() && o.back() == '_') o.pop_back();
    return o.empty() ? "site" : o;
}
inline char LowerAscii(char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; }
inline bool SaveExtension(std::string_view path) {
    constexpr std::string_view ext = ".save";
    if (path.size() < ext.size()) return false;
    path.remove_prefix(path.size() - ext.size());
    for (size_t i = 0; i < ext.size(); ++i)
        if (LowerAscii(path[i]) != ext[i]) return false;
    return true;
}
inline bool Digits(std::string_view name) {
    return !name.empty() && name.find_first_not_of("0123456789") == std::string_view::npos;
}
inline bool SaveLetterOrDigit(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}
inline bool SimpleSaveStem(std::string_view name) {
    bool separator = true;
    for (const unsigned char c : name) {
        if (c == '_' && !separator) separator = true;
        else if (SaveLetterOrDigit(c)) separator = false;
        else return false;
    }
    return !separator;
}
inline bool WorkshopStem(std::string_view name, std::string_view prefix) {
    return name.starts_with(prefix) && Digits(name.substr(prefix.size()));
}
// Keep legacy keys for ordinary slots and the game's numbered and Workshop
// save names. Their underscore aliases and other ambiguous names use a
// separate namespace. Case folding follows ordinary Windows ASCII paths.
inline std::string SaveSlug(const std::string& path) {
    const auto boundary = path.find_last_of("/\\");
    std::string name = path.substr(boundary == std::string::npos ? 0 : boundary + 1);
    if (SaveExtension(name)) name.resize(name.size() - 5);
    if (name.empty()) return {};
    for (char& c : name) c = LowerAscii(c);
    constexpr size_t maxKey = 128; // leave room for the companion suffix and its temporary extension
    if (name.size() <= maxKey) {
        const std::string_view view = name;
        const size_t dot = name.rfind('.');
        const auto base = view.substr(0, dot);
        const bool numbered = dot != std::string::npos && Digits(view.substr(dot + 1));
        if (WorkshopStem(base, "workshop-") && (numbered || dot == std::string::npos)) {
            name[8] = '_';
            if (numbered) name[dot] = '_';
            return name;
        }
        if (numbered && SimpleSaveStem(base) && base != "workshop" && !WorkshopStem(base, "workshop_")) {
            name[dot] = '_';
            return name;
        }
        const size_t underscore = name.rfind('_');
        if (SimpleSaveStem(view) && (underscore == std::string::npos || !Digits(view.substr(underscore + 1))))
            return name;
    }
    constexpr char hex[] = "0123456789abcdef";
    std::string key = "~slot~";
    uint64_t hash = 14695981039346656037ull;
    for (const unsigned char c : name) {
        hash ^= c;
        hash *= 1099511628211ull;
        if (SaveLetterOrDigit(c) || c == '_') key += char(c);
        else { key += '%'; key += hex[c >> 4]; key += hex[c & 15]; }
    }
    if (key.size() > maxKey) {
        char digest[16];
        const auto converted = std::to_chars(digest, digest + sizeof digest, hash, 16);
        key.resize(maxKey - 17);
        key += '~';
        key.append(digest, converted.ptr);
    }
    return key;
}
// the save's file (save "" = not saved yet), and the old per-map one
inline std::string File(const std::string& sites, const std::string& site, const std::string& save, const char* suffix) {
    return sites + "\\" + site + "\\" + (save.empty() ? std::string("~unsaved") : save) + suffix;
}
inline std::string Legacy(const std::string& sites, const std::string& site, const char* suffix) { return sites + "\\" + site + suffix; }
// a save with no file of its own starts from the old per-map file; a new game never does (its ids start again)
inline bool Seed(const std::string& save, bool have, bool legacy) { return !save.empty() && !have && legacy; }

inline std::string BankSource(const std::string& own, const std::string& radiiFrom, bool ownBankExists) {
    return ownBankExists ? own : radiiFrom;
}

// the save in play by the log: the last load or write since the menu (path "" = none: a new game, or the menu)
struct Event { std::string path; bool wrote = false; };
// ev: the event before text (the log read so far), so a growing log can be read on from where it was
inline Event LastSave(const std::string& text, Event ev) {
    size_t pos = 0;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos); if (e == std::string::npos) e = text.size();
        const std::string l = text.substr(pos, e - pos); pos = e + 1;
        size_t k;
        if (l.rfind("save: loaded", 0) == 0 && (k = l.find(" from ")) != std::string::npos) ev = {l.substr(k + 6), false};
        else if (l.rfind("save: wrote ", 0) == 0) {
            k = l.rfind(" at tick ");
            if (k != std::string::npos && k > 12 && SaveExtension(std::string_view(l).substr(12, k - 12)))
                ev = {l.substr(12, k - 12), true};
        }
        else if (l.find("site 'start' loaded") != std::string::npos) ev = Event();   // back on the menu
    }
    while (!ev.path.empty() && (ev.path.back() == '\r' || ev.path.back() == ' ')) ev.path.pop_back();
    return ev;
}
inline Event LastSave(const std::string& text) { return LastSave(text, Event()); }

// What to do when the log is read again. site: the log's site key ("site" = not known: the menu, or not yet logged);
// at / atSave: the site and save the files in use belong to (at "" = none yet).
enum Act { kStay, kLoad, kCarry };   // keep the files; read the save's files afresh; write what is held to the new save's
inline Act Next(const std::string& at, const std::string& atSave, const std::string& site, const Event& ev) {
    if (site == "site") return kStay;                       // never resolve to (or write for) the menu / an unknown site
    if (at != site) return kLoad;
    const std::string s = SaveSlug(ev.path);
    if (s == atSave || s.empty()) return kStay;             // within a site a save never goes back to "unsaved"
    return ev.wrote ? kCarry : kLoad;                       // save-as / a new game's first save; another save opened
}

}  // namespace persave
