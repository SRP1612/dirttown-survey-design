#pragma once
// An unnamed project belongs to one site load, not to every new game on that map.
// A first save can happen after the last in-world frame, even on process exit.
#include "persave.h"
#include <algorithm>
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

// An unscoped legacy draft does not identify an account. A basename
// collision, an inaccessible sibling or a log found only in another
// account is unresolved. Never recover from the other account.
enum class Origin { Local, SiblingOnly, Collision, Unknown };
template<class Attributes=decltype(&GetFileAttributesW)>
inline Origin Locate(const fs::path& logs,const fs::path& log,Attributes attributes=&GetFileAttributesW) {
    if (logs.filename()!=L"log") return Origin::Local; // single-root fixtures
    const auto parent=logs.parent_path();
    const auto accounts=parent.parent_path();
    if (accounts.filename()!=L"Dirt Town") return Origin::Unknown;
    const auto present=[&](const fs::path& file,bool directory=false) {
        const auto attr=attributes(file.c_str());
        if (attr!=INVALID_FILE_ATTRIBUTES) return bool(attr&FILE_ATTRIBUTE_DIRECTORY)==directory ? 1 : -1;
        const auto code=GetLastError();
        return code==ERROR_FILE_NOT_FOUND || code==ERROR_PATH_NOT_FOUND ? 0 : -1;
    };
    std::error_code ec;
    fs::directory_iterator it(accounts,ec),end;
    bool other=false;
    for (;!ec && it!=end;it.increment(ec)) {
        if (it->path()==parent) continue;
        if (!it->is_directory(ec)) { if (ec) return Origin::Unknown; continue; }
        const auto folder=it->path()/L"log";
        const int readable=present(folder,true);
        if (readable<0) return Origin::Unknown;
        if (!readable) continue;
        const int state=present(folder/log);
        if (state<0) return Origin::Unknown;
        other|=state>0;
    }
    if (ec) return Origin::Unknown;
    if (!other) return Origin::Local;
    const int own=present(logs/log);
    return own==0 ? Origin::SiblingOnly : own>0 ? Origin::Collision : Origin::Unknown;
}

inline std::string ReadClaim(HANDLE file,size_t offset,bool& failed,bool& damaged,bool* locked=nullptr) {
    LARGE_INTEGER size{},pos{};
    pos.QuadPart=static_cast<LONGLONG>(offset);
    failed=true;
    if (!GetFileSizeEx(file,&size)) return {};
    if (pos.QuadPart<0 || size.QuadPart<=pos.QuadPart) { damaged=true; return {}; }
    if (!SetFilePointerEx(file,pos,nullptr,FILE_BEGIN)) return {};
    bool first=true;
    std::string line;
    char block[8192];
    while (pos.QuadPart<size.QuadPart) {
        const DWORD count=static_cast<DWORD>((std::min)(size.QuadPart-pos.QuadPart,LONGLONG(sizeof block)));
        DWORD got=0;
        if (!ReadFile(file,block,count,&got,nullptr)) {
            if (locked) *locked=GetLastError()==ERROR_LOCK_VIOLATION;
            return {};
        }
        if (got!=count) return {};
        pos.QuadPart+=got;
        for (DWORD i=0;i<got;++i) {
            if (block[i]!='\n') {
                if (line.size()>=1024u*1024) { damaged=true; return {}; }
                line+=block[i]; continue;
            }
            if (first) {
                if (!SiteLoad(line) || line.find("site 'start'")!=std::string::npos) { damaged=true; return {}; }
                first=false;
            } else if (SiteLoad(line) || line=="main menu" || line=="main menu\r" || line.starts_with("save: loaded")) {
                failed=false; return {};
            } else if (line.starts_with("save: wrote ")) {
                const auto event=persave::LastSave(line);
                const auto name=persave::SaveSlug(event.path);
                damaged=failed=!event.wrote || name.empty();
                return failed ? std::string{} : name;
            }
            line.clear();
        }
    }
    LARGE_INTEGER end{};
    if (!GetFileSizeEx(file,&end) || end.QuadPart!=size.QuadPart) return {};
    // An incomplete ordinary message cannot turn into a first save by
    // appending bytes. A possible save prefix needs explicit resolution.
    constexpr std::string_view prefix="save: wrote ";
    damaged=failed=first || (!line.empty() && (prefix.starts_with(line) || line.starts_with(prefix)));
    return {};
}
// Identify a pair by its load, regardless of which member was enumerated.
#if defined(SD_N1_TEST_INPUTS)
inline fs::path fixtureAbsent;
inline unsigned fixtureClaimReads=0;
#endif
inline std::string Claim(const fs::path& draft, const fs::path& logs, bool* unreadable=nullptr,bool* missing=nullptr,
                         bool* sibling=nullptr,bool* damaged=nullptr,bool* collision=nullptr,bool* locked=nullptr) {
    if (draft.empty() || logs.empty() ||
        (draft.extension() != L".sdpoints" && draft.extension() != L".source")) return {};
    const auto stem = draft.stem();
    const auto log = stem.stem();
    if (!log.native().starts_with(L"run.") || log.extension() != L".log") return {};
    const auto suffix = stem.extension().string();
    if (suffix.size() < 2) return {};
    size_t offset = 0;
    const auto end = suffix.data() + suffix.size();
    const auto parsed = std::from_chars(suffix.data() + 1, end, offset);
    if (parsed.ec != std::errc{} || parsed.ptr != end) return {};
    const auto origin=Locate(logs,log);
    if (origin!=Origin::Local) {
        if (unreadable) *unreadable=true;
        if (sibling) *sibling=origin==Origin::SiblingOnly;
        if (collision) *collision=origin==Origin::Collision;
        return {};
    }
    const auto path=logs/log;
#if defined(SD_N1_TEST_INPUTS)
    ++fixtureClaimReads;
    if (path==fixtureAbsent) {
        if (unreadable) *unreadable=true;
        if (missing) *missing=true;
        return {};
    }
#endif
    const auto handle=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                  nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if (handle==INVALID_HANDLE_VALUE) {
        const DWORD code=GetLastError();
        if (unreadable) *unreadable=true;
        if (locked) *locked=code==ERROR_SHARING_VIOLATION || code==ERROR_LOCK_VIOLATION;
        if (missing) *missing=code==ERROR_FILE_NOT_FOUND || code==ERROR_PATH_NOT_FOUND;
        return {};
    }
    struct Reader { HANDLE h; ~Reader() { CloseHandle(h); } } reader{handle};
    bool failed=false;
    bool corrupt=false;
    const auto name=ReadClaim(handle,offset,failed,corrupt,locked);
    if (damaged) *damaged=corrupt;
    if (failed && unreadable) *unreadable=true;
    return name;
}

enum class Recovery { None, Linked, Occupied, Ambiguous, Waiting, Partial, Unreadable };
struct Receipt {
    fs::path target,source;
    std::string project,preference;
};
struct Scan {
    fs::path candidate,unreadable;
    // Report only the files actually enumerated. A pair may have just
    // one member. Keep missing and sibling-only evidence distinct.
    std::vector<fs::path> matches,missingFiles,siblingFiles;
    std::vector<fs::path> incomplete,collisions,locks,failures;
    bool ambiguous=false, uncertain=false, sibling=false, damaged=false, collision=false, locked=false;
};
inline bool Bytes(const fs::path& file,std::string& data) {
    std::ifstream in(file,std::ios::binary);
    data.clear();
    char block[8192];
    while (in) {
        in.read(block,sizeof block);
        data.append(block,static_cast<size_t>(in.gcount()));
        if (data.size()>64u*1024*1024) return false;
    }
    return in.eof() && !in.bad() && !data.empty();
}
inline bool ScanFolder(const fs::path& folder,const fs::path& logs,const std::string& save,Scan& scan) {
    std::error_code ec;
    const auto pending=folder/L"pending";
    if (!fs::exists(pending,ec)) return !ec;
    fs::directory_iterator it(pending,ec),end;
    for (; !ec && it!=end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) {
            if (ec) return false;
            continue;
        }
        bool unreadable=false,missing=false,sibling=false,damaged=false,collision=false,locked=false;
        const auto name=Claim(it->path(),logs,&unreadable,&missing,&sibling,&damaged,&collision,&locked);
        if (unreadable) {
            if (missing) scan.missingFiles.push_back(it->path().filename());
            if (sibling) scan.siblingFiles.push_back(it->path().filename());
            const bool uncertain=!missing && !sibling;
            if (uncertain) {
                auto& group=locked ? scan.locks : collision ? scan.collisions : damaged ? scan.incomplete : scan.failures;
                group.push_back(it->path().filename());
            }
            // Never let a damaged or duplicate record hide a temporary access failure.
            if (!scan.uncertain || (uncertain && (locked || (!scan.locked && !damaged && !collision)))) {
                scan.unreadable=it->path();
                scan.damaged=damaged;
                scan.collision=collision;
                scan.locked=locked;
                scan.sibling=sibling;
            }
            scan.uncertain|=uncertain;
        }
        if (name!=save) continue;
        scan.matches.push_back(it->path().filename());
        const auto path=fs::path(it->path()).replace_extension(L".sdpoints");
        if (!scan.candidate.empty() && path!=scan.candidate) scan.ambiguous=true;
        scan.candidate=path;
    }
    return !ec;
}

template<class Current>
Recovery RecoverChecked(const fs::path& folder, const fs::path& logs, const std::string& save, Current current,
                        Receipt* receipt=nullptr,Scan* detail=nullptr) {
    if (save.empty() || logs.empty() || !current()) return Recovery::Waiting;
    Scan scan;
    if (!ScanFolder(folder,logs,save,scan)) return Recovery::Waiting;
    if (detail) *detail=scan;
    if (!scan.unreadable.empty()) return Recovery::Unreadable;
    if (scan.ambiguous) return Recovery::Ambiguous;
    const auto& candidate=scan.candidate;
    if (candidate.empty()) return receipt && !receipt->target.empty() ? Recovery::Partial : Recovery::None;
    std::error_code ec;
    const auto source=fs::path(candidate).replace_extension(L".source");
    const auto target=folder/(save+"_points.sdpoints"),choice=folder/(save+SourceSuffix);
    const bool points=fs::exists(candidate,ec);
    if (ec) return Recovery::Waiting;
    const bool preference=fs::exists(source,ec);
    if (ec || (!points && !preference)) return Recovery::Waiting;
    const bool hasTarget=fs::exists(target,ec);
    if (ec) return Recovery::Waiting;
    const bool hasChoice=fs::exists(choice,ec);
    if (ec) return Recovery::Waiting;
    if (receipt && !receipt->target.empty()) {
        // This in-memory proof is discarded on every load. A legacy project
        // with the same name does not prove an interrupted two-file transfer.
        std::string data;
        if (receipt->target!=target || receipt->source!=source || !hasTarget || hasChoice ||
            points || !preference || !Bytes(target,data) || data!=receipt->project ||
            !Bytes(source,data) || data!=receipt->preference) return Recovery::Partial;
        if (!current()) return Recovery::Waiting;
        Scan fresh;
        if (!ScanFolder(folder,logs,save,fresh) || !fresh.unreadable.empty() || fresh.ambiguous ||
            fresh.candidate!=candidate || !Bytes(target,data) || data!=receipt->project ||
            !Bytes(source,data) || data!=receipt->preference || !current() ||
            !MoveFileW(source.c_str(),choice.c_str())) return Recovery::Waiting;
        *receipt={};
        return Recovery::Linked;
    }
    if (hasTarget || hasChoice)
        return hasTarget && hasChoice ? Recovery::Occupied : Recovery::Partial;
    Receipt proof;
    if (receipt && points && preference) {
        proof.target=target; proof.source=source;
        if (!Bytes(candidate,proof.project) || !Bytes(source,proof.preference)) return Recovery::Waiting;
    }
    if (points && (Claim(candidate,logs)!=save || !current() || !MoveFileW(candidate.c_str(),target.c_str())))
        return Recovery::Waiting;
    if (receipt && points && preference) *receipt=std::move(proof);
    if (preference && (Claim(source,logs)!=save || !current() || !MoveFileW(source.c_str(),choice.c_str())))
        return points ? Recovery::Partial : Recovery::Waiting;
    if (receipt) *receipt={};
    return Recovery::Linked;
}

} // namespace project_draft
