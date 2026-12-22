#define NOMINMAX
#include "../src/dump_log.h"
#include <cassert>
#include <cstdio>
#include <fstream>

int wmain(int argc, wchar_t** argv) {
    using namespace dump_log;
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
