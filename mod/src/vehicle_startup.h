// Included after the I/O worker. Only the frame thread accesses the game,
// settings, log cursor and wizard. The worker owns its input and output.
#pragma once
#include "vehicle_archives.h"
namespace vehicle_startup {
using namespace vehicle_catalog;
static saveio::Queue jobs;
struct Result {
    std::shared_ptr<const Index> index;
    size_t candidates=0;
    unsigned skipped=0;
};
static std::atomic<std::shared_ptr<const Result>> ready;

static bool Publish(const string& path,const string& json,string* error) {
    // Never deserialize a writable cache as machine state. Avoid touching an
    // unchanged catalog on restart, even if the file is larger than a manifest.
    std::ifstream in(W(path),std::ios::binary|std::ios::ate);
    if (in && in.tellg()==std::streamoff(json.size())) {
        string prior(json.size(),'\0');
        if (in.seekg(0) && in.read(prior.data(),prior.size()) && prior==json) return true;
    }
    in.close();
    saveio::Job write;
    write.path=path;write.data=json;
    return ExecIo(write,error);
}

static void Frame(uintptr_t site) {
    if (!dtg::g_b) return;
    static uintptr_t lastSite=0;
    static ULONGLONG next=0;
    static unsigned generation=0;
    static size_t cursor=0;
    static std::set<string> loaded;
    static bool dirty=true,observed=false;
    const auto now=GetTickCount64();
    if (lastSite!=site) {lastSite=site;dirty=true;next=0;}
    if (now<next) return;
    next=now+1000;
    if (jobs.Busy()) return;
    for (const auto& fail:jobs.TakeFailures())
        ml->Log(MOD,"Vehicle discovery: %s",fail.error.c_str());
    if (auto done=ready.exchange(nullptr)) {
        vehicle_wizard::catalog=done->index;
        ml->Log(MOD,"Vehicle discovery: %zu loaded drafts, %zu unresolved, %u skipped inputs, %zu offline candidates, %u skipped ZIP inputs",
            done->index->items.size(),done->index->unresolved.size(),done->index->skipped,
            done->candidates,done->skipped);
    }
    // The menu can precede the first load records. Consume complete lines
    // incrementally, including delayed Workshop loads in the current process.
    bool current=false;
    WithLogText([&](const string& text,unsigned gen) {
        const auto at=g_logTextFile.rfind("\\log\\run.");
        if (at==string::npos || !g_logTextFile.ends_with("."+std::to_string(GetCurrentProcessId())+".log")) return;
        current=true;
        if (gen!=generation || cursor>text.size()) {
            generation=gen;cursor=0;loaded.clear();observed=false;dirty=true;
        }
        const auto account=g_logTextFile.substr(0,at);
        size_t end;
        while ((end=text.find('\n',cursor))!=string::npos) {
            const string_view line(text.data()+cursor,end-cursor);
            cursor=end+1;
            if (line.starts_with("mod: loaded '")) {
                for (const auto& dir:grade_profile::Loaded(line,account)) {
                    if (loaded.insert(dir).second) dirty=true;
                    observed=true;
                }
            }
            if (line.starts_with("site '") && line.find("' loaded in")!=line.npos) observed=dirty=true;
        }
    });
    if (!current || !observed || !dirty) return;
    dirty=false;
    const string root=OutputRoot()+"\\vehicle_profiles\\";
    const string zip=datadir::Trim(SettingStr("vehicle zip folder"));
    const string build=dtg::g_b->id;
    saveio::Job task;
    task.kind=saveio::Kind::Task;
    task.path=root+"detected.json";
    task.run=[root,zip,build,dirs=std::vector<string>(loaded.begin(),loaded.end()),
              previous=vehicle_wizard::catalog](string* error) {
        auto result=std::make_shared<Result>();
        result->index=std::make_shared<Index>(Scan(build,dirs,vehicle_wizard::Read,previous.get()));
        const bool saved=Publish(root+"detected.json",result->index->Json(),error);
        bool offline=true;
        if (!zip.empty()) {
            const auto candidates=vehicle_archives::Candidates(build,fs::path(W(zip)));
            result->candidates=candidates.items.size();
            result->skipped=candidates.skipped;
            offline=Publish(root+"candidates.json",candidates.Json(true),error);
        }
        ready.store(result);
        return saved && offline;
    };
    if (jobs.Push(std::move(task))) StartIoWorker(jobs);
}
} // namespace vehicle_startup
