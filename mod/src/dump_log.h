// Append a small, selected S&D log to a newly completed Dirt Town F8 ZIP.
// No decompression, extraction, or writes to the game's original file.
#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace dump_log {
using std::string;
using std::string_view;
using std::filesystem::path;

// A local game can expose out/home through an APPDATA junction. Keep the
// game's spelling for pack and dump matching only for the very same account
// and run file. Never take a replacement directory from the log text.
inline std::wstring LocalRun(const std::wstring& run, const path& game) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (run.empty() || game.empty() || !fs::is_regular_file(game / L"steam_appid.txt",ec)) return run;
    const path file(run);
    const auto account=file.parent_path().parent_path();
    const auto id=account.filename().wstring();
    if (id.empty() || id.find_first_not_of(L"0123456789")!=id.npos) return run;
    const auto local=game.wstring()+L"/out/home/"+id;
    const auto candidate=local+L"\\log\\"+file.filename().wstring();
    return fs::equivalent(account,local,ec) && fs::equivalent(file,candidate,ec) ? candidate : run;
}

// The incremental run-log reader calls this only for new, complete lines.
// Derive the directory from the active process's log, never a path in a message.
struct Watch {
    string pending, completed;
    ULONGLONG marked = 0;
    uint64_t sequence = 0, completedSequence = 0;
    void Line(string_view run, string_view line, DWORD pid, ULONGLONG now) {
        const bool begin = line.starts_with("mark tick ");
        if (!begin && !line.starts_with("debug dump done in ")) return;
        if (begin) pending.clear();
        if (line.ends_with('\r')) line.remove_suffix(1);
        const auto dir = run.rfind("\\log\\run.");
        if (dir == run.npos || !run.ends_with("." + std::to_string(pid) + ".log")) return;
        const auto account = run.substr(0,dir);
        const auto id = account.substr(account.find_last_of("\\/") + 1);
        if (id.empty() || id.find_first_not_of("0123456789") != id.npos) return;
        const auto arrow = line.find(" -> ");
        if (arrow == line.npos) return;
        const auto target = line.substr(arrow + 4);
        const string prefix = string(account) + "/dumps/mark_" + string(id) + "-";
        if (!target.starts_with(prefix)) return;
        if (begin) {
            const auto tail = target.substr(prefix.size());
            const auto tick = line.substr(10, arrow - 10);
            if (tick.empty() || tick.find_first_not_of("0123456789") != tick.npos ||
                tail.size() != 17 + tick.size() || tail[8] != '-' || tail.substr(15,2) != "_t" ||
                tail.substr(17) != tick || tail.substr(0,8).find_first_not_of("0123456789") != tail.npos ||
                tail.substr(9,6).find_first_not_of("0123456789") != tail.npos) return;
            pending = string(target) + ".zip";
            marked = now;
            ++sequence;
        } else if (pending == target && now - marked < 60000) {
            completed = pending;
            completedSequence = sequence;
            pending.clear();
        }
    }
};

// Dirt Town uses single-disk ZIP32, no archive comment. Preserve all original
// offsets, including data descriptors, by inserting one stored entry immediately
// before the central directory. Reject other layouts and repeat attachments.
inline bool Insert(string& zip, string_view log,bool machine=false) {
    const string_view name = machine?"survey_design.machine.json":"survey_design.log";
    if (zip.size() < 22 || zip.size() > 128*1024*1024 || log.empty() ||
        log.size() > (machine?1024*1024:65536)) return false;
    auto get = [&](size_t pos, int bytes=2) {
        uint32_t value = 0;
        for (int i=0; i<bytes; ++i) value |= uint32_t(uint8_t(zip[pos+i])) << (8*i);
        return value;
    };
    const size_t end = zip.size()-22, count = get(end+10), start = get(end+16,4);
    if (get(end,4)!=0x06054b50 || get(end+4,4) || get(end+20) || get(end+8)!=count ||
        count>=512 || start > end || end-start != get(end+12,4) || end-start>262144) return false;
    bool state=false, gameLog=false;
    size_t pos=start;
    for (size_t i=0; i<count; ++i) {
        if (pos+46>end || get(pos,4)!=0x02014b50 || get(pos+34)) return false;
        const size_t len=get(pos+28), next=pos+46+len+get(pos+30)+get(pos+32), at=get(pos+42,4);
        if (next>end || at+30>start || get(at,4)!=0x04034b50 || get(at+26)!=len ||
            at+30+len+get(at+28)+get(pos+20,4)>start) return false;
        string_view member(zip.data()+pos+46,len);
        if (member==name || member!=string_view(zip.data()+at+30,len)) return false;
        state |= member=="state.txt";
        gameLog |= member=="log.txt";
        pos=next;
    }
    if (pos!=end || !state || !gameLog) return false;
    uint32_t crc=~0u;
    for (unsigned char c:log) {
        crc^=c;
        for (int i=0;i<8;i++) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    auto put=[](string& s, size_t n, int bytes=2) {
        for (int i=0;i<bytes;i++) s.push_back(char((n>>(8*i))&255));
    };
    string fields;
    put(fields,20); put(fields,0); put(fields,0);
    fields.append(zip,start+12,4); // DOS timestamp from the first game member
    put(fields,uint32_t(~crc),4); put(fields,log.size(),4); put(fields,log.size(),4);
    put(fields,name.size()); put(fields,0);
    string tail;
    put(tail,0x04034b50,4);
    tail+=fields; tail+=name; tail+=log;
    const size_t offset=tail.size();
    tail.append(zip,start,end-start);
    put(tail,0x02014b50,4); put(tail,20);
    tail+=fields; tail.append(10,'\0'); put(tail,start,4); tail+=name;
    const size_t directorySize=tail.size()-offset;
    put(tail,0x06054b50,4); put(tail,0,4);
    put(tail,count+1); put(tail,count+1);
    put(tail,directorySize,4); put(tail,start+offset,4); put(tail,0);
    zip.replace(start,zip.size()-start,tail);
    return true;
}

// Both plugins run in the same process. Serialize the full read/replace
// transaction, including the gap between closing handles and publishing.
// Only background writers wait. Keep this name in sync across the plugins.
struct DumpWriteLock {
    HANDLE handle = nullptr;
    bool held = false;
    explicit DumpWriteLock(DWORD timeout) {
        const auto name = L"Local\\DirtTown.DumpWrite." + std::to_wstring(GetCurrentProcessId());
        handle = CreateMutexW(nullptr, FALSE, name.c_str());
        if (handle) {
            const DWORD result = WaitForSingleObject(handle, timeout);
            held = result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
        }
    }
    DumpWriteLock(const DumpWriteLock&) = delete;
    DumpWriteLock& operator=(const DumpWriteLock&) = delete;
    ~DumpWriteLock() {
        if (held) ReleaseMutex(handle);
        if (handle) CloseHandle(handle);
    }
};

struct Handle {
    HANDLE value;
    ~Handle() { if (value!=INVALID_HANDLE_VALUE) CloseHandle(value); }
};
inline bool Attach(const path& file, string_view log,string_view machine={}) {
    DumpWriteLock lock(5000);
    if (!lock.held) return false;
    Handle in{CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                          OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    BY_HANDLE_FILE_INFORMATION info{};
    if (in.value==INVALID_HANDLE_VALUE || !GetFileInformationByHandle(in.value,&info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
        info.nNumberOfLinks!=1 || info.nFileSizeHigh || info.nFileSizeLow>128*1024*1024) return false;
    string bytes(info.nFileSizeLow,'\0');
    DWORD n=0;
    if (!ReadFile(in.value,bytes.data(),DWORD(bytes.size()),&n,nullptr) || n!=bytes.size() ||
        !Insert(bytes,log)) return false;
    if (!machine.empty() && !Insert(bytes,machine,true)) return false;
    path temp=file;
    temp+=L".sd.tmp";
    HANDLE out=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (out==INVALID_HANDLE_VALUE) return false;
    const bool written=WriteFile(out,bytes.data(),DWORD(bytes.size()),&n,nullptr) &&
                       n==bytes.size() && FlushFileBuffers(out);
    const bool closed=CloseHandle(out)!=0;
    CloseHandle(in.value);
    in.value=INVALID_HANDLE_VALUE;
    if (written && closed && MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(temp.c_str());
    return false;
}

using Receipt = std::shared_ptr<std::atomic<int>>;
struct Job { path file; string log,machine; Receipt receipt; HMODULE self=nullptr; };
inline std::atomic<int> result{0};
inline void CALLBACK Write(PTP_CALLBACK_INSTANCE instance, void* context) {
    std::unique_ptr<Job> job(static_cast<Job*>(context));
    FreeLibraryWhenCallbackReturns(instance,job->self);
    int outcome = -1;
    try { if (Attach(job->file,job->log,job->machine)) outcome=1; }
    catch (...) {}
    if (job->receipt) *job->receipt=outcome;
    result=outcome;
}
inline void Submit(path file, string log,string machine={},Receipt receipt={}) {
    auto job=std::make_unique<Job>(Job{std::move(file),std::move(log),std::move(machine),receipt});
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&Write),&job->self)
        && TrySubmitThreadpoolCallback(Write,job.get(),nullptr)) {
        job.release();
    } else {
        if (job->self) FreeLibrary(job->self);
        if (receipt) *receipt=-1;
        result=-1;
    }
}
} // namespace dump_log
