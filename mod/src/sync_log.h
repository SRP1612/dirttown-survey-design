#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Dirt Town enters the Steam lobby only to look up the server. Its run log
// supplies connection handles, not authority to send. Check them against the
// live Steam sockets and require a protocol handshake before sharing data.
namespace syncsteam {
struct SessionLog {
    using View = std::string_view;
    unsigned generation = 0;
    size_t offset = 0;
    uint64_t host = 0;
    uint64_t hostStart = 0; // restarting a lobby can reuse the same host and save
    uint64_t guestJoin = 0; // increments even when a reconnect reuses both host and player number
    uint64_t pendingLobby = 0, lobbyHost = 0;
    std::string guestWorld; // scoped to the confirmed join, never just the host and map
    int player = -1;
    uint32_t joined = 0;
    std::vector<uint32_t> handles; // every connection opened, newest last. Many are already closed.

    static bool Eat(View& line, View prefix) {
        if (!line.starts_with(prefix)) return false;
        line.remove_prefix(prefix.size());
        return true;
    }
    template<class T> static bool Number(View& line,T& n) {
        if (line.empty()) return false;
        const auto r=std::from_chars(line.data(),line.data()+line.size(),n);
        if (r.ec!=std::errc()) return false;
        line.remove_prefix(size_t(r.ptr-line.data()));
        return true;
    }
    void Clear() {
        host=joined=0; player=-1; handles.clear();
        pendingLobby=lobbyHost=0;
        guestWorld.clear();
    }
    // The log only names a connection the other side closed or Steam lost. One
    // this game closes (a kick, a replaced link, a refused join) leaves no line,
    // so never count handles against players: one leftover would shut out every
    // later guest. Steam drops the dead ones, and a peer still gets nothing until
    // its S&D says hello, which it only does once its own game has joined.
    std::vector<uint32_t> Eligible() const {
        return player>0 || (player==0 && joined) ? handles : std::vector<uint32_t>{};
    }
    void Line(View l, View log={}) {
        if (l.ends_with('\r')) l.remove_suffix(1);
        // Hosting can begin *before* the loading screen named 'start'.
        // That screen is also used when returning to the menu. A host may
        // stay online across it. Use the network teardown as the boundary.
        if (l.starts_with("steam: entering lobby ")) pendingLobby=lobbyHost=0;
        if (l.starts_with("net: left the session") || l.starts_with("net: the host left at tick ") ||
            l.starts_with("steam: left lobby ") ||
            (player>0 && l.starts_with("site 'start' loaded in "))) { Clear(); return; }
        if (!Eat(l,"net: ")) return;
        uint64_t id=0;
        uint32_t h=0;
        int p=0;
        if (Eat(l,"lobby ")) {
            pendingLobby=lobbyHost=0;
            uint64_t owner=0;
            if (Number(l,id) && id && Eat(l," names host ") && Number(l,owner) && owner && l.empty()) {
                pendingLobby=id;
                lobbyHost=owner;
            }
        } else if (Eat(l,"hosting on Steam as ")) {
            Clear();
            if (Number(l,id) && l.empty()) { host=id; player=0; ++hostStart; }
        } else if (Eat(l,"joined ")) {
            if (Number(l,id) && Eat(l," as player ") && Number(l,p) && p>0 && p<32 && Eat(l," in ")) {
                host=id; player=p; ++guestJoin;
                // Rejoining a lobby recovers this guest's file, even in a new
                // slot. An unidentified lobby belongs to this log entry alone.
                guestWorld.clear();
                if (pendingLobby && id==lobbyHost) guestWorld="lobby "+std::to_string(pendingLobby);
                else if (!log.empty())
                    guestWorld="join "+std::string(log.substr(log.find_last_of("/\\")+1))+" "+std::to_string(offset);
            }
            pendingLobby=lobbyHost=0;
        } else if (player>0 && Eat(l,"back with the host as player ")) {
            if (Number(l,p) && p>0 && p<32) { player=p; ++guestJoin; }
        } else if (Eat(l,"Steam connection ") && Number(l,h) && h) {
            if (Eat(l," sends at up to ")) {
                std::erase(handles,h);
                if (handles.size()>=32) handles.erase(handles.begin()); // the oldest, never the new guest
                handles.push_back(h);
            } else if (l.starts_with(" closed") || l.starts_with(" lost") || l.starts_with(" failed")) {
                std::erase(handles,h);
            }
        } else if (player==0 && Eat(l,"player ") && Number(l,p) && p>0 && p<32) {
            // A guest that lost its link comes back without another "joined" line.
            if (l.starts_with(" joined,") || l.starts_with("'s reconnect agreed on ")) joined |= 1u<<p;
            else if (l==" left") joined &= ~(1u<<p);
        }
    }
    void Advance(View text,unsigned gen,View log={}) {
        if (generation!=gen || text.size()<offset) { Clear(); generation=gen; offset=0; }
        for (;;) {
            const auto end=text.find('\n',offset);
            if (end==View::npos) return;
            Line(text.substr(offset,end-offset),log); offset=end+1;
        }
    }
};
}
