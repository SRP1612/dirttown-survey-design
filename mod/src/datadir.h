// datadir.h - where the mod keeps its files (pure logic, no game; tests\datadir_test.cpp).
//
// From 0.8.1 the files live in <game>\mod_configs\survey_design\ (next to survey_design.ini), not in the mod's own
// folder, for two reasons found in the Mod Loader 4.0.1 source (src\mod_dirs.cpp, src\loader.cpp):
//   - a mod can be installed as a zip in mods\; the loader unpacks it to mods\.unpacked\<zip>\ and deletes or
//     replaces that copy when the zip goes or changes, so files kept beside the DLL would go with every update;
//   - the loader treats every sites\<name>\ folder inside a mod as a map to install, and copied our per-save files
//     (sites\<site>\<save>_curve_radii.txt ...) into the player's %APPDATA%\Dirt Town\<account>\sites\<site>\.
// So the per-site folder is site_data\, never sites\, and an older install's folders are moved across once.
#pragma once
#include <string>
#include <vector>

namespace datadir {

inline const char* const kSites = "site_data";               // <root>\site_data\: original ground, per-save files

inline std::string Parent(const std::string& p) {
    const size_t k = p.find_last_of("\\/");
    return k == std::string::npos ? std::string() : p.substr(0, k);
}
// <game>\mod_configs\<mod>, from the game's exe path ("" when it has no folder)
inline std::string Root(const std::string& exePath, const std::string& mod) {
    const std::string game = Parent(exePath);
    return game.empty() || mod.empty() ? std::string() : game + "\\mod_configs\\" + mod;
}
// the `output folder` setting with spaces and quotes taken off ("" = not set)
inline std::string Trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '"')) s.pop_back();
    while (!s.empty() && (s.front() == ' ' || s.front() == '"')) s.erase(0, 1);
    return s;
}
inline std::string Lower(std::string s) {
    for (auto& c : s) { if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); else if (c == '/') c = '\\'; }
    while (!s.empty() && s.back() == '\\') s.pop_back();
    return s;
}
inline bool Same(const std::string& a, const std::string& b) { return Lower(a) == Lower(b); }

// Files written to sites\ by the pre-0.8.1 mod. Custom output roots can
// also contain a different application's sites\ or Dirt Town maps.
inline bool LegacySiteFile(const std::string& name) {
    const auto file = Lower(name);
    return file == "moved_from_documents.txt" || file.ends_with("_curve_radii.txt") ||
           file.ends_with("_curve_bank.txt") || file.ends_with("_owners.txt") ||
           file.ends_with("_original_ground.dteg") || file.ends_with("_original_ground.dteg.bak") ||
           file.ends_with("_original_ground.source.txt");
}

struct Move { std::string from, to; };
// What to move from where the files used to be (the mod's folder, or an `output folder` of the player's own) to
// root: the old sites\ becomes site_data\. Nothing when there is no old folder, or it is root itself.
inline std::vector<Move> FromOld(const std::string& old, const std::string& root) {
    std::vector<Move> m;
    if (old.empty() || root.empty()) return m;
    m.push_back({old + "\\sites", root + "\\" + kSites});
    if (Same(old, root)) return m;                           // the player's own folder: only sites\ is renamed
    for (const char* d : {"share", "import", "civil3d"}) m.push_back({old + "\\" + d, root + "\\" + d});
    return m;
}

}  // namespace datadir
