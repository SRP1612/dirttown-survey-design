#pragma once
// An unnamed project belongs to one site load, not to every new game on that map.
// A first save can happen after the last in-world frame, even on process exit.
#include "persave.h"
#include <charconv>
#include <filesystem>
#include <fstream>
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

// Do not replace a project, even if another writer created it after the lookup.
inline bool Finish(const fs::path& draft, const fs::path& logs, const std::string& expected = {}) {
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
    fs::directory_iterator it(folder / L"pending", ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec) && Finish(it->path(), logs, save)) return true;
    }
    return false;
}
} // namespace project_draft
