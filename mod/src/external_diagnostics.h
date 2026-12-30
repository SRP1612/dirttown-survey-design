// Private local mailbox. The bridge can echo an issued ID, never supply
// a command, path, key, or free-form text. Only the frame thread polls it.
#pragma once
#include "dump_log.h"
#include "evidence.h"

namespace external_diagnostics {
using std::filesystem::path;
using std::string;
using evidence::Object;

inline uint64_t UtcMs() { return evidence::detail::Now()/10000 - 11644473600000ULL; }

inline bool Directory(const path& dir) {
    const DWORD a = GetFileAttributesW(dir.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
}

inline bool Publish(const path& file, const string& json) {
    path temp = file;
    temp += L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(evidence::detail::Now()) + L".tmp";
    HANDLE h = CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD bytes = 0;
    const bool ok = WriteFile(h,json.data(),DWORD(json.size()),&bytes,nullptr) && bytes == json.size();
    if (CloseHandle(h) && ok && MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(temp.c_str());
    return false;
}

inline string Take(const path& file) {
    // Consume the same regular file we opened, even if its contents are invalid.
    dump_log::Handle h{CreateFileW(file.c_str(),GENERIC_READ|DELETE,0,nullptr,OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    BY_HANDLE_FILE_INFORMATION info{};
    if (h.value == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(h.value,&info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
        info.nNumberOfLinks != 1) return {};
    FILE_DISPOSITION_INFO remove{TRUE};
    if (!SetFileInformationByHandle(h.value,FileDispositionInfo,&remove,sizeof remove)) return {};
    char buf[96];
    DWORD n = 0;
    if (info.nFileSizeHigh || info.nFileSizeLow > sizeof buf ||
        !ReadFile(h.value,buf,sizeof buf,&n,nullptr) || n != info.nFileSizeLow) return {};
    if (n && buf[n-1]=='\n') {
        --n;
        if (n && buf[n-1]=='\r') --n;
    }
    return string(buf,n);
}

struct Mailbox {
    path dir;
    struct Offer { uint64_t tick; string id; };
    std::deque<Offer> offers;
    uint64_t nextPoll=0, nextStatus=0, cooldown=0, serial=0;
    bool published=false;
    string context, pendingResult;
    struct Capture {
        string id, suffix;
        uint64_t deadline=0, sequence=0;
        bool queued=false;
        dump_log::Receipt receipt;
    } active;

    void Finish(const char* outcome) {
        if (active.id.empty()) return;
        Object result;
        result.Add("schema",1).Add("request_id",active.id).Add("utc_ms",UtcMs())
              .Add("journal_queued",active.queued).Add("dump",outcome);
        if (!active.suffix.empty()) result.Add("zip_suffix",active.suffix);
        pendingResult=result.Json();
        active={};
        nextStatus=0;
    }
    void FlushResult() {
        if (!pendingResult.empty() && Publish(dir/L"bookmark.result.json",pendingResult)) pendingResult.clear();
    }
    void Reset() {
        if (dir.empty()) return;
        Finish("cancelled");
        if (Directory(dir)) {
            FlushResult();
            if (published) DeleteFileW((dir/L"status.json").c_str());
        }
        published=false;
        offers.clear();
        context.clear();
        nextPoll=nextStatus=0;
    }
    void Configure(const path& folder) {
        if (dir == folder) return;
        Reset();
        dir=folder;
        pendingResult.clear();
    }
    // Called only for a completed ZIP validated by the game's run-log watcher.
    // Track that specific worker, since independent manual dumps can finish too.
    dump_log::Receipt Completed(const dump_log::Watch& watch, uint64_t now) {
        if (active.id.empty() || active.receipt || !active.sequence || now >= active.deadline ||
            watch.completedSequence != active.sequence || watch.completed.empty()) return {};
        const auto dash=watch.completed.find('-',watch.completed.rfind("/dumps/mark_"));
        if (dash == string::npos) return {};
        active.suffix=watch.completed.substr(dash+1);
        active.deadline=now+15000;
        active.receipt=std::make_shared<std::atomic<int>>(0);
        return active.receipt;
    }
    void Advance(uint64_t now) {
        if (active.id.empty()) return;
        const int attached=active.receipt ? active.receipt->load() : 0;
        if (attached) Finish(attached>0 ? "complete" : "zip_only");
        else if (now >= active.deadline) Finish(active.receipt ? "attachment_unconfirmed" : "unconfirmed");
    }

    // Return a fresh one-use incident ID only while hosting in debug mode.
    // Changing save, role or recorder invalidates all previously issued IDs.
    bool Poll(uint64_t now, const string& identity, bool eligible, Object status) {
        if (dir.empty() || now < nextPoll) return false;
        if (identity != context) {
            if (!context.empty()) Reset();
            context=identity;
        }
        nextPoll=now+500;
        Advance(now);
        if (!Directory(dir) && !CreateDirectoryW(dir.c_str(),nullptr)) return false;
        FlushResult();
        while (!offers.empty() && now-offers.front().tick >= 10000) offers.pop_front();
        const bool ready=eligible && active.id.empty() && pendingResult.empty() && now>=cooldown;
        if (!ready) offers.clear();
        const string request=Take(dir/L"bookmark.request");
        bool accepted=false;
        if (!request.empty()) for (const auto& offer : offers) {
            if (offer.id != request) continue;
            active.id=request;
            active.deadline=now+5000;
            cooldown=now+10000;
            accepted=true;
            nextStatus=0;
            break;
        }
        if (accepted) offers.clear();
        if (now>=nextStatus) {
            status.Add("schema",1).Add("utc_ms",UtcMs());
            string token;
            if (ready && !accepted) {
                token=std::to_string(evidence::detail::Now())+"-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(++serial);
                status.Add("request_id",token);
            } else status.Raw("request_id","null");
            if (Publish(dir/L"status.json",status.Json())) {
                published=true;
                if (!token.empty()) offers.push_back({now,token});
                nextStatus=now+2000;
            }
        }
        return accepted;
    }
};
} // namespace external_diagnostics
