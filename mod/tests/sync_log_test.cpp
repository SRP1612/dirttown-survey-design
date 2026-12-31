#include "../src/sync_log.h"
#include <cstdio>
#include <fstream>
#include <string>
#define CHECK(e) do { if (!(e)) { std::printf("sync log failed at %d\n",__LINE__); return 1; } } while (false)

int main(int argc,char** argv) {
    syncsteam::SessionLog s;
    {   // Same map and host across fresh worlds. Only complete, paired joins count.
        syncsteam::SessionLog game;
        std::string log="net: lobby 100 names host 23\r\nnet: joined 23 as player 2 in 0.08 s\n";
        game.Advance(log,1,"dir/run.1.log");
        CHECK(game.guestWorld=="lobby 100");
        game.Line("net: back with the host as player 5 after 1 s");
        CHECK(game.guestWorld=="lobby 100");
        log+="net: the host left at tick 29279, the session is over\nnet: lobby 101 names host 23\nnet: joined 23";
        game.Advance(log,1,"dir/run.1.log");
        CHECK(!game.host && game.guestWorld.empty());
        log+=" as player 1 in 0.30 s\n";
        game.Advance(log,1,"dir/run.1.log");
        CHECK(game.guestWorld=="lobby 101");
        log+="net: lobby 102 names host 44\nnet: joined 23 as player 2 in 1 s\n";
        game.Advance(log,1,"dir/run.1.log");
        const auto unknown = game.guestWorld;
        CHECK(unknown.starts_with("join run.1.log "));
        game.Advance(log+"net: joined 23 as player 1 in 1 s\n",1,"dir/run.1.log");
        CHECK(game.guestWorld!=unknown);
        game.Advance("",2);
        CHECK(!game.host && game.guestWorld.empty());
    }
    // Optional local replay. Only emit slot and counts, never account IDs.
    if (argc>1) {
        std::ifstream in(argv[1],std::ios::binary);
        CHECK(in);
        std::string line;
        while (std::getline(in,line)) s.Line(line);
        std::printf("slot %d, host found %d, eligible handles %zu\n",s.player,int(s.host!=0),s.Eligible().size());
        return s.host && !s.Eligible().empty() ? 0 : 1;
    }
    std::string text="chat: net: hosting on Steam as 1\nnet: Steam connection 4200000000 sends at up to 256 KB/s\r\nnet: joined 23 as player 4 in 2.34 s";
    s.Advance(text,1);
    CHECK(!s.host && s.Eligible().empty());
    text+="\nnet: Steam connection 5 sends at up to 1024 KB/s\n";
    s.Advance(text,1); s.Advance(text,1);
    CHECK(s.host==23 && s.player==4 && s.Eligible().size()==2 && s.handles[0]==4200000000u);
    CHECK(s.guestJoin==1);
    text+="net: back with the host as player 4 after 1.2 s\n";
    s.Advance(text,1); s.Advance(text,1);
    CHECK(s.guestJoin==2 && s.host==23 && s.player==4);
    // The link drops and the game returns in another slot on a new connection.
    text+="net: Steam connection 5 lost to a problem detected here, end reason 4001: x\n"
          "net: Steam connection 9 sends at up to 1024 KB/s\n"
          "net: back with the host as player 2 after 3.1 s and 1 attempt(s), 0 block(s) asked for again\n";
    s.Advance(text,1);
    CHECK(s.host==23 && s.player==2 && s.Eligible().back()==9);
    const auto before=s.guestJoin;
    text+="net: back with the host as player 2 after 1.2 s\n";
    s.Advance(text,1); s.Advance(text,1);
    CHECK(s.host==23 && s.player==2 && s.guestJoin==before+1);
    text+="site 'start' loaded in 580 ms\n";
    s.Advance(text,1);
    CHECK(!s.host && s.Eligible().empty());
    s.Advance("net: hosting on Steam as 42\r\n",2);
    CHECK(s.host==42 && s.player==0);
    const auto hosting=s.hostStart;
    s.Line("net: left the session");
    s.Line("net: hosting on Steam as 42");
    CHECK(s.host==42 && s.hostStart==hosting+1);
    s.Line("steam: lobby 99 created");
    s.Line("site 'start' loaded in 611 ms");
    s.Line("site 'quarry_valley' loaded in 500 ms");
    s.Line("net: Steam connection 5 sends at up to 1024 KB/s");
    s.Line("net: Steam connection 5 closed by the peer");
    s.Line("net: player -1 left");
    s.Line("net: Steam connection 6 sends at up to 1024 KB/s");
    s.Line("net: Steam connection 7 sends at up to 1024 KB/s");
    CHECK(s.Eligible().empty()); // nobody has joined yet
    s.Line("net: player 7 joined, drives nothing");
    CHECK(s.Eligible().size()==2);
    s.Line("net: Steam connection 7 closed by the peer");
    CHECK(s.host==42 && s.player==0 && s.Eligible().size()==1 && s.handles.front()==6);
    // The host closes 6 itself, so no line says so. The next guest must still get through.
    s.Line("net: player 7 left");
    CHECK(s.Eligible().empty());
    s.Line("net: Steam connection 8 sends at up to 1024 KB/s");
    s.Line("net: player 1 joined, drives nothing");
    CHECK(s.Eligible().size()==2 && s.handles.back()==8);
    // A dropped guest returns: no second "joined" line.
    s.Line("net: Steam connection 8 lost to a problem detected here, end reason 4001: x");
    s.Line("net: player 1 left");
    s.Line("net: Steam connection 10 sends at up to 1024 KB/s");
    s.Line("net: player 1's reconnect agreed on 90 of 100 block(s), 0 unhashed or not comparable");
    CHECK(s.Eligible().back()==10);
    // Many refused joins must not use up the room for a real one.
    for (int i=0; i<40; ++i) s.Line("net: Steam connection "+std::to_string(100+i)+" sends at up to 256 KB/s");
    CHECK(s.handles.size()==32 && s.handles.back()==139);
    s.Line("net: left the session, 0.00 s to send what was queued");
    CHECK(!s.host && s.player==-1);
    s.Line("net: hosting on Steam as 43");
    s.Line("steam: left lobby 99");
    CHECK(!s.host && s.player==-1);
    s.Advance("",3);
    CHECK(!s.host && s.player==-1);
    std::puts("Steam connection discovery tests passed");
}
