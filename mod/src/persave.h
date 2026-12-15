// persave.h - per-save files (bend radii, group owners): their paths and when to switch (pure logic, no game).
//
// Stick ids are unique only within one save, so files keyed by them live per save:
//     <output>\site_data\<site>\<save>_curve_radii.txt  <save> = the save file's name without .save, slugged
//     <output>\site_data\<site>\unsaved_curve_radii.txt a new game before its first save
// The old per-map file (<output>\site_data\<site>_curve_radii.txt) seeds a save that has none; it is only read.
// The game's log names the site and the save late: "save: loaded ... from <path>" (before the site's line) when a
// save is opened, "save: wrote <path> at ..." on every save, "site 'start' loaded" back on the menu.
#pragma once
#include <cctype>
#include <string>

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
// "C:\...\saves/flower_hill.7.save" -> "flower_hill_7"; "" for no save
inline std::string SaveSlug(const std::string& path) {
    std::string n = path.substr(path.find_last_of("/\\") == std::string::npos ? 0 : path.find_last_of("/\\") + 1);
    if (n.size() > 5) { std::string e = n.substr(n.size() - 5); for (auto& c : e) c = (char)tolower((unsigned char)c); if (e == ".save") n.resize(n.size() - 5); }
    return n.empty() ? std::string() : Slug(n);
}
// the save's file (save "" = not saved yet), and the old per-map one
inline std::string File(const std::string& sites, const std::string& site, const std::string& save, const char* suffix) {
    return sites + "\\" + site + "\\" + (save.empty() ? std::string("unsaved") : save) + suffix;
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
        else if (l.rfind("save: wrote ", 0) == 0 && (k = l.find(".save")) != std::string::npos) ev = {l.substr(12, k + 5 - 12), true};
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
