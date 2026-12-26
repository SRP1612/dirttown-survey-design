#define NOMINMAX
#include "../src/dump_log.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <thread>

int wmain(int argc, wchar_t** argv) {
    using namespace dump_log;
    {
        DumpWriteLock writer(0);
        assert(writer.held);
        std::thread contender([] { assert(!DumpWriteLock(0).held); });
        contender.join();
    }
    assert(DumpWriteLock(0).held);
    const string root="C:\\game\\123";
    const string run=root+"\\log\\run.20261221-170100.42.log";
    const string mark=root+"/dumps/mark_123-20261221-170110_t987";
    const string start="mark tick 987 -> "+mark+"\r";
    const string done="debug dump done in 1.2 s -> "+mark+".zip\r";
    Watch watch;
    watch.Line(run,done,42,5);
    assert(watch.completed.empty());
    watch.Line(run,start,99,20);
    assert(watch.pending.empty());
    watch.Line(run,start+"../x",42,30);
    assert(watch.pending.empty());
    watch.Line(run,start,42,40);
    assert(watch.pending==mark+".zip");
    watch.Line(run,"toast: "+done,42,41);
    watch.Line(run,done+"x",42,42);
    assert(watch.completed.empty());
    watch.Line(run,done,42,43);
    assert(watch.completed==mark+".zip" && watch.pending.empty());
    // Local builds log out/home with forward slashes, even on Windows.
    const string local="C:\\game/out/home/123";
    const auto localRun=local+run.substr(root.size());
    watch={};
    watch.Line(localRun,start,42,0);
    assert(watch.pending.empty());
    watch.Line(localRun,"mark tick 987 -> "+local+mark.substr(root.size()),42,1);
    assert(watch.pending==local+mark.substr(root.size())+".zip");
    namespace fs=std::filesystem;
    const auto game=fs::temp_directory_path()/("sd-log-"+std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(game)) return 4;
    const auto logs=game/L"out/home/123/log";
    fs::create_directories(logs);
    const auto log=logs/L"run.42.log";
    std::ofstream(log).put('\n');
    assert(LocalRun(log.wstring(),game)==log.wstring());
    std::ofstream(game/L"steam_appid.txt").put('1');
    assert(LocalRun(log.wstring(),game)==game.wstring()+L"/out/home/123\\log\\run.42.log");
    const auto other=game/L"other/123/log/run.42.log";
    fs::create_directories(other.parent_path());
    fs::create_hard_link(log,other);
    assert(LocalRun(other.wstring(),game)==other.wstring());
    fs::remove_all(game);
    watch={};
    watch.Line(run,start,42,0);
    watch.Line(run,done,42,61000);
    assert(watch.completed.empty());
    for (string bad: {string(),string(25,'x'),string(500,'\0')}) {
        const auto before=bad;
        assert(!Insert(bad,"test") && bad==before);
    }
    if (argc==2) { // Optional test against a disposable ZIP supplied by the Python fixture.
        const path file=argv[1];
        if (!Attach(file,"S&D F8 excerpt\n")) return 2;
        if (Attach(file,"duplicate")) return 3;
    }
    puts("PASS F8 dump matching, expiry and invalid archives");
}
