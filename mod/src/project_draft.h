#pragma once
// An unnamed project belongs to one site load, not to every new game on that map.
// A first save can happen after the last in-world frame, even on process exit.
#include "persave.h"
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <vector>
#include <windows.h>

namespace project_draft {
namespace fs = std::filesystem;
inline constexpr char SourceSuffix[] = "_design_source.txt";

// Only an explicit, recognizable choice opts a save into the separate project.
// Older games may already have both native stakes and a preview project.
inline bool WantsPoints(const fs::path& file) {
    std::ifstream in(file);
    std::string first, extra;
    return in >> first && first == "points" && !(in >> extra);
}

// The byte offset points to the site's load line in the original binary log.
inline fs::path Path(const fs::path& folder, const fs::path& log, size_t offset) {
    if (log.empty()) return {};
    return folder / L"pending" / (log.filename().wstring() + L"." + std::to_wstring(offset) + L".sdpoints");
}

inline bool SiteLoad(const std::string& line) {
    return line.find("site '") != std::string::npos && line.find("' loaded in") != std::string::npos;
}
// A new site or load ends the old save's authority, even before the menu's
// site line arrives. Ignore a final line still being written by the game.
inline bool Collect(std::istream& in, std::vector<std::string>& writes, bool firstOnly = false) {
    std::string line;
    while (std::getline(in, line) && !in.eof()) {
        if (SiteLoad(line) || line == "main menu" || line == "main menu\r" || line.starts_with("save: loaded")) return false;
        if (line.starts_with("save: wrote ")) {
            const auto event = persave::LastSave(line);
            const auto save = persave::SaveSlug(event.path);
            if (!event.wrote || save.empty()) {
                if (firstOnly) return false; // cannot safely identify this draft's first write
                continue;
            }
            writes.push_back(save);
            if (firstOnly) break;
        }
    }
    return true;
}
inline std::string FirstSave(std::istream& in, size_t offset) {
    in.seekg(offset);
    std::string line;
    if (!std::getline(in, line) || !SiteLoad(line) || line.find("site 'start'") != std::string::npos) return {};
    std::vector<std::string> writes;
    Collect(in, writes, true);
    return writes.empty() ? std::string() : writes.front();
}

// FollowSave has its own cursor. Other log readers may already have seen the
// writes. Start at the last complete line on load, never replay its history.
struct WriteCursor {
    unsigned generation = 0;
    size_t next = 0;
    std::string tail;
    WriteCursor() = default;
    WriteCursor(const std::string& text, unsigned gen, size_t end) : generation(gen), next(end) {
        const size_t start = end > 128 ? end - 128 : 0;
        tail.assign(text, start, end - start);
    }
    std::vector<std::string> Advance(const std::string& text, const WriteCursor& through) {
        std::vector<std::string> writes;
        if (!next) return writes;
        if (generation != through.generation || next > through.next ||
            text.compare(next - tail.size(), tail.size(), tail) != 0) { next = 0; return writes; }
        if (next == through.next) return writes;
        std::istringstream added(text.substr(next, through.next - next));
        if (Collect(added, writes)) *this = through;
        else next = 0;
        return writes;
    }
    // At teardown the log pump may be behind the game. Validate the bytes
    // preceding the cursor on disk before trusting any newly appended lines.
    std::vector<std::string> Finish(std::istream& in) const {
        std::vector<std::string> writes;
        if (!next) return writes;
        in.seekg(next - tail.size());
        std::string check(tail.size(), '\0');
        if (in.read(check.data(), check.size()) && check == tail) Collect(in, writes);
        return writes;
    }
};

// A save name can be recycled. Only the first write of a new site after an
// explicit deletion in this profile can retire its predecessor. The run and
// site-load offset are also the identity used for unnamed drafts.
struct SlotHistory {
    bool deleted = false;
    fs::path first;
};
inline SlotHistory History(const fs::path& logs, const std::string& save) {
    std::error_code ec;
    std::vector<fs::path> files;
    for (fs::directory_iterator it(logs, ec), end; !ec && it != end; it.increment(ec)) {
        const auto name = it->path().filename();
        if (name.native().starts_with(L"run.") && name.extension() == L".log")
            files.push_back(it->path());
    }
    if (ec) return {};
    std::sort(files.rbegin(), files.rend());
    // Bound synchronous I/O even if a profile has years of logs. Missing
    // evidence keeps the normal occupied-slot protection.
    size_t budget = 8 * 1024 * 1024;
    std::string firstPath;
    fs::path first;
    for (const auto& file : files) {
        const auto bytes = fs::file_size(file, ec);
        if (ec || bytes > budget) return {};
        budget -= bytes;
        std::ifstream in(file, std::ios::binary);
        if (!in) return {};
        std::string line, removed, candidate;
        fs::path origin;
        size_t offset = 0, load = 0;
        bool loaded = false, fresh = false, found = false;
        while (std::getline(in, line) && !in.eof()) {
            const auto here = offset;
            offset += line.size() + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line == "main menu" || line.starts_with("site 'start' loaded in")) {
                loaded = fresh = false;
            } else if (SiteLoad(line)) {
                load = here;
                fresh = !loaded;
                loaded = false;
            } else if (line.starts_with("save: deleted ")) {
                const auto path = line.substr(14);
                if (persave::SaveExtension(path) && persave::SaveSlug(path) == save) {
                    removed = path;
                    found = false;
                    fresh = false;
                }
            } else if (line.starts_with("save: wrote ") || line.starts_with("save: loaded")) {
                const auto event = persave::LastSave(line);
                if (!found && persave::SaveSlug(event.path) == save) {
                    found = true;
                    candidate = event.path;
                    origin = fresh && event.wrote ? Path({}, file, load).stem() : fs::path{};
                }
                fresh = false;
                loaded = !event.wrote;
            }
        }
        if (in.bad()) return {};
        if (found) { firstPath = candidate; first = origin; }
        if (!removed.empty())
            return {true, removed == firstPath ? first : fs::path{}};
    }
    return {};
}

// Move only exact companion names. A numbered neighbour and the site-wide
// road shelf belong to other scopes. A completed directory is a receipt:
// recovery must never archive the new design on a later replay.
inline constexpr const char* companions[] = {"_points.sdpoints", SourceSuffix, "_curve_radii.txt",
    "_curve_bank.txt", "_loops.txt", "_road_paths.txt", "_names.txt", "_owners.txt", "_locks.txt", "_ramps.txt"};
inline bool Retire(const fs::path& folder, const std::string& save, const fs::path& identity) {
    const auto archive = folder / "retired" / identity;
    std::error_code ec;
    if (fs::is_directory(archive, ec)) return true;
    const auto staging = folder / "retired" / (identity.native() + L".tmp");
    if (!fs::create_directories(staging, ec)) return false;
    std::vector<fs::path> moved;
    auto rollback = [&] {
        for (const auto& name : moved)
            MoveFileW((staging / name).c_str(), (folder / name).c_str());
        RemoveDirectoryW(staging.c_str());
        return false;
    };
    for (const char* suffix : companions) {
        const fs::path name(save + suffix);
        const auto src = folder / name;
        const auto attr = GetFileAttributesW(src.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND) continue;
        if ((attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            !MoveFileW(src.c_str(), (staging / name).c_str())) return rollback();
        moved.push_back(name);
    }
    return MoveFileW(staging.c_str(), archive.c_str()) || rollback();
}

// The prefix groups one host's worlds. Older names used only this prefix
// and identify no world, so those files are kept but never opened automatically.
// The names do not reveal the host's account or lobby.
inline std::string GuestFile(uint64_t host, const std::string& world) {
    if (!host || world.empty()) return {};
    const auto hash = [](const std::string& text) {
        uint64_t h = 14695981039346656037ull;
        for (const char c : text) h = (h ^ (unsigned char)c) * 1099511628211ull;
        char hex[17];
        snprintf(hex, sizeof hex, "%016llx", (unsigned long long)h);
        return std::string(hex);
    };
    const auto key = "S&D guest " + std::to_string(host);
    return hash(key) + "_" + hash(key + " " + world) + "_points.sdpoints";
}
// Same site and host, either another world or a legacy file without a world suffix.
inline bool EarlierGuestFile(const fs::path& current, const fs::path& candidate) {
    if (current.empty() || candidate == current || candidate.parent_path() != current.parent_path()) return false;
    const auto prefix = current.filename().native().substr(0, 16) + L"_";
    const auto name = candidate.filename().native();
    if (!name.starts_with(prefix)) return false;
    const auto tail = name.substr(prefix.size());
    return tail == L"points.sdpoints" ||
        (tail.find_first_not_of(L"0123456789abcdef") == 16 && tail.substr(16) == L"_points.sdpoints");
}
inline bool OtherGuestFiles(const fs::path& file) {
    std::error_code ec;
    for (fs::directory_iterator it(file.parent_path(), ec), end; !ec && it != end; it.increment(ec)) {
        if (EarlierGuestFile(file,it->path())) return true;
    }
    return false;
}

// Do not replace a project, even if another writer created it after the lookup.
inline bool Finish(const fs::path& draft, const fs::path& logs, const std::string& expected = {},
                   std::optional<SlotHistory>* cached = nullptr) {
    if (draft.empty() || logs.empty() ||
        (draft.extension() != L".sdpoints" && draft.extension() != L".source")) return false;
    const auto stem = draft.stem();
    const auto log = stem.stem();
    if (!log.native().starts_with(L"run.") || log.extension() != L".log") return false;
    const auto suffix = stem.extension().string();
    if (suffix.size() < 2) return false;
    size_t offset = 0;
    const auto end = suffix.data() + suffix.size();
    const auto parsed = std::from_chars(suffix.data() + 1, end, offset);
    if (parsed.ec != std::errc{} || parsed.ptr != end) return false;
    std::ifstream in(logs / log, std::ios::binary);
    const auto save = FirstSave(in, offset);
    if (save.empty() || (!expected.empty() && save != expected)) return false;
    const auto folder = draft.parent_path().parent_path();
    const auto target = folder / (save + "_points.sdpoints");
    const auto choice = folder / (save + SourceSuffix);
    const auto project = fs::path(draft).replace_extension(L".sdpoints");
    const auto source = fs::path(draft).replace_extension(L".source");
    std::error_code ec;
    std::optional<SlotHistory> local;
    auto& entry = cached ? *cached : local;
    if (!entry) entry = History(logs, save);
    const auto& history = *entry;
    if (history.deleted) {
        if (history.first != stem) return false; // stale draft from a deleted game
        // A later edit to the named file may already belong to the new
        // game. Leave both copies for an explicit recovery in that case.
        const auto stamp = fs::last_write_time(fs::exists(project, ec) ? project : source, ec);
        if (ec) return false;
        for (const auto& path : {target, choice}) {
            if (fs::exists(path, ec) && fs::last_write_time(path, ec) >= stamp) return false;
            if (ec) return false;
        }
        if (!Retire(folder, save, stem)) return false;
    }
    if (fs::exists(choice, ec) || ec) return false;
    if (fs::exists(project, ec)) {
        if (!MoveFileW(project.c_str(), target.c_str())) return false;
        // Old drafts have no preference. Never overwrite an existing choice.
        MoveFileW(source.c_str(), choice.c_str());
        return true;
    }
    // A player may choose points before placing anything.
    if (ec || fs::exists(target, ec) || ec) return false;
    return MoveFileW(source.c_str(), choice.c_str()) != 0;
}

// No menu frame is guaranteed. Retry only for a named save in this same site.
inline bool Recover(const fs::path& folder, const fs::path& logs, const std::string& save) {
    if (save.empty() || logs.empty()) return false;
    std::error_code ec;
    std::optional<SlotHistory> cached;
    fs::directory_iterator it(folder / L"pending", ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec) && Finish(it->path(), logs, save, &cached)) return true;
    }
    return false;
}
} // namespace project_draft
