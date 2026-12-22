#include "../src/sync_log.h"
#include <cstdio>
#include <fstream>
#include <string>
#define CHECK(e) do { if (!(e)) { std::printf("sync log failed at %d\n",__LINE__); return 1; } } while (false)

int main(int argc,char** argv) {
    syncsteam::SessionLog s;
    // Optional local replay. Only emit slot and counts, never account IDs.
    if (argc>1) {
        std::ifstream in(argv[1],std::ios::binary);
        CHECK(in);
        std::string line;
        while (std::getline(in,line)) s.Line(line);
        std::printf("slot %d, host found %d, eligible handles %zu\n",s.player,int(s.host!=0),s.handles.size());
        return s.host && !s.handles.empty() ? 0 : 1;
    }
    std::string text="chat: net: hosting on Steam as 1\nnet: Steam connection 4200000000 sends at up to 256 KB/s\r\nnet: joined 23 as player 4 in 2.34 s";
    s.Advance(text,1);
    CHECK(!s.host && s.handles.empty());
    text+="\nnet: Steam connection 5 sends at up to 1024 KB/s\n";
    s.Advance(text,1); s.Advance(text,1);
    CHECK(s.host==23 && s.player==4 && s.handles.size()==2 && s.handles[0]==4200000000u);
    text+="site 'start' loaded in 580 ms\n";
    s.Advance(text,1);
    CHECK(!s.host && s.handles.empty());
    s.Advance("net: hosting on Steam as 42\r\n",2);
    CHECK(s.host==42 && s.player==0);
    s.Line("steam: lobby 99 created");
    s.Line("site 'start' loaded in 611 ms");
    s.Line("site 'quarry_valley' loaded in 500 ms");
    s.Line("net: Steam connection 5 sends at up to 1024 KB/s");
    s.Line("net: Steam connection 5 closed by the peer");
    s.Line("net: player -1 left");
    s.Line("net: Steam connection 6 sends at up to 1024 KB/s");
    s.Line("net: Steam connection 7 sends at up to 1024 KB/s");
    CHECK(s.handles.empty());
    s.Line("net: player 7 joined, drives nothing");
    CHECK(s.handles.empty());
    s.Line("net: Steam connection 7 closed by the peer");
    CHECK(s.host==42 && s.player==0 && s.handles.size()==1 && s.handles.front()==6);
    s.Line("net: player 7 left");
    CHECK(s.handles.empty());
    s.Line("net: left the session, 0.00 s to send what was queued");
    CHECK(!s.host && s.player==-1);
    s.Line("net: hosting on Steam as 43");
    s.Line("steam: left lobby 99");
    CHECK(!s.host && s.player==-1);
    s.Advance("",3);
    CHECK(!s.host && s.player==-1);
    std::puts("Steam connection discovery tests passed");
}
