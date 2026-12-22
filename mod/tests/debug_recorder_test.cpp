#define NOMINMAX
#include "../src/debug_recorder.h"
#include <cassert>

int main() {
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("sd_debug_" + std::to_string(evidence::detail::Now()));
    recorder::Recorder r;
    assert(!r.Due(0) && !r.Mark(0,"debug_bookmark","player"));
    evidence::Configure(true,dir.wstring(),"test","test","id","rev");
    r.budget = 1024 * 1024;
    for (unsigned i=0; i<=32000; i+=100) r.Record(i,evidence::Object{}.Add("tick",i));
    assert(r.history.size() == 151 && r.history.front().tick == 2000);
    assert(r.Mark(32000,"debug_bookmark","player"));
    r.Record(32200,{});
    r.Record(32400,{});
    r.Record(38000,{});
    r.Record(38200,{});
    r.Deviation(38300,true);
    r.Deviation(38400,true);
    r.ResetContext();
    assert(r.history.empty() && r.through == 0 && r.Due(38500));
    assert(r.Mark(38500,"debug_bookmark","new save"));
    r.budget = 1;
    assert(!r.Mark(39000,"debug_bookmark","too late"));
    assert(!r.Write("debug_sample",{}));
    evidence::Event("ordinary");
    assert(evidence::Flush() && !evidence::Dropped());
    evidence::Configure(false,{}, {}, {}, {}, {});
    for (const auto& entry : fs::directory_iterator(dir)) {
        assert(entry.path().extension() == ".jsonl");
        std::ifstream file(entry.path());
        int samples=0, alerts=0, limits=0, marks=0, events=0;
        for (std::string line; std::getline(file,line);) {
            if (line.find("debug_sample") != std::string::npos) ++samples;
            if (line.find("debug_alert") != std::string::npos) ++alerts;
            if (line.find("debug_limit") != std::string::npos) ++limits;
            if (line.find("debug_bookmark") != std::string::npos) {
                ++marks;
                if (marks==1) assert(line.find("\"history\":[{\"tick\":2000,") != std::string::npos);
                else assert(line.find("\"history\":[]") != std::string::npos);
            }
            if (line.find("ordinary") != std::string::npos) ++events;
        }
        assert(samples == 36 && alerts == 1 && limits == 1 && marks == 2 && events == 1);
    }
    fs::remove_all(dir);
    puts("PASS 30s ring, sample cadence, marker follow-up, reset, alert and budget");
}
