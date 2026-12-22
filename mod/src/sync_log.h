#pragma once
#include <algorithm>
#include <bit>
#include <charconv>
#include <cstdint>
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
    int player = -1;
    uint32_t joined = 0;
    std::vector<uint32_t> handles, pending;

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
    void Clear() { host=joined=0; player=-1; handles.clear(); pending.clear(); }
    void Promote() {
        // A mod download and a real join may overlap. Wait for the extra
        // socket to close instead of guessing which peer just joined.
        if (player!=0 || pending.empty() || handles.size()+pending.size()>size_t(std::popcount(joined))) return;
        handles.insert(handles.end(),pending.begin(),pending.end());
        pending.clear();
    }
    void Line(View l) {
        if (l.ends_with('\r')) l.remove_suffix(1);
        // Hosting can begin *before* the loading screen named 'start'.
        // That screen is also used when returning to the menu. A host may
        // stay online across it. Use the network teardown as the boundary.
        if (l.starts_with("net: left the session") || l.starts_with("steam: left lobby ") ||
            (player>0 && l.starts_with("site 'start' loaded in "))) { Clear(); return; }
        if (!Eat(l,"net: ")) return;
        uint64_t id=0;
        uint32_t h=0;
        int p=0;
        if (Eat(l,"hosting on Steam as ")) {
            Clear();
            if (Number(l,id) && l.empty()) { host=id; player=0; }
        } else if (Eat(l,"joined ")) {
            if (Number(l,id) && Eat(l," as player ") && Number(l,p) && p>0 && p<32 && Eat(l," in ")) {
                host=id; player=p;
                handles.swap(pending); pending.clear();
            }
        } else if (Eat(l,"Steam connection ") && Number(l,h) && h) {
            if (Eat(l," sends at up to ")) {
                auto& dest=player>0 ? handles : pending;
                if (std::find(handles.begin(),handles.end(),h)==handles.end() &&
                    std::find(pending.begin(),pending.end(),h)==pending.end() && dest.size()<32)
                    dest.push_back(h);
            } else if (l.starts_with(" closed") || l.starts_with(" lost") || l.starts_with(" failed")) {
                std::erase(handles,h);
                if (std::erase(pending,h)) Promote();
            }
        } else if (player==0 && Eat(l,"player ") && Number(l,p) && p>0 && p<32) {
            if (l.starts_with(" joined,")) {
                joined |= 1u<<p;
                Promote();
            } else if (l==" left") {
                joined &= ~(1u<<p);
                if (!joined) handles.clear();
            }
        }
    }
    void Advance(View text,unsigned gen) {
        if (generation!=gen || text.size()<offset) { Clear(); generation=gen; offset=0; }
        for (;;) {
            const auto end=text.find('\n',offset);
            if (end==View::npos) return;
            Line(text.substr(offset,end-offset)); offset=end+1;
        }
    }
};
}
