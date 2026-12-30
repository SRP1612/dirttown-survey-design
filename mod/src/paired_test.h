// Two local operators arm the same fixed script. No network coordinates, edit
// commands or permissions. The host proposes a UTC deadline for each barrier.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace paired {
using U = uint64_t;
inline U Fingerprint(std::string_view bytes) {
    U h=14695981039346656037ull;
    for (unsigned char c:bytes) h=(h^c)*1099511628211ull;
    return h ? h : 1;
}
enum Stage : U { Empty, Seed, Insert, Raise, Restore, Preview, Plant, Finish };
inline const char* Label(U phase) {
    constexpr const char* names[]{"Empty site","Draw roads","Insert midpoint","Raise 2 cm","Restore height","Check pads","Bake","Finish"};
    return phase<=Finish ? names[phase] : "Invalid";
}
struct Packet {
    U build=0, site=0, slot=0, bake=0, token=0, echo=0, stamp=0;
    U phase=0, mine=0, seen=0, check=0, due=0, commit=0, stop=0;
    std::string Encode() const {
        static_assert(sizeof(Packet)==14*sizeof(U));
        return "SDT1"+std::string(reinterpret_cast<const char*>(this),sizeof *this);
    }
    bool Decode(std::string_view data) {
        if (data.size()!=4+sizeof *this || !data.starts_with("SDT1")) return false;
        std::memcpy(this,data.data()+4,sizeof *this);
        return slot<8 && bake<=1 && token && phase<=Finish && commit<=1 && stop<=1;
    }
};
inline U Distance(U a,U b) { return a>b ? a-b : b-a; }
struct Pair {
    Packet me, other;
    U heard=0, began=0;
    const char* error=nullptr;
    U Next() const { return (!me.bake && me.phase==Restore) ? Finish : me.phase+1; }
    bool Match() const {
        return me.echo && other.echo==me.token && other.token==me.echo &&
            me.phase==other.phase && me.mine && me.mine==other.seen &&
            me.seen && me.seen==other.mine && me.check && me.check==other.check;
    }
    // Ignore packets from an earlier arm, even on the same connection. The
    // guest initiates. The host binds only after its fresh nonce is echoed.
    void Read(const Packet& p,U utc,U now) {
        if (p.build!=me.build || p.site!=me.site || (!p.slot)==(!me.slot) ||
            (p.echo && p.echo!=me.token) || (me.echo && me.echo!=p.token && p.echo!=me.token)) return;
        if (p.stop) {
            if (me.echo==p.token && p.echo==me.token) error="Peer stopped";
            return;
        }
        if (!p.echo && p.stamp<utc && utc-p.stamp>5000) return; // stale guest hello
        if (Distance(p.stamp,utc)>1500) { error="Check both PC clocks and latency"; return; }
        if (p.bake!=me.bake) { error="Baking choices differ"; return; }
        if (me.echo && (me.echo!=p.token || p.slot!=other.slot)) { error="Peer restarted or changed slot"; return; }
        if (!me.echo && me.slot && p.echo!=me.token) return;
        if (heard && p.stamp<other.stamp) return;
        me.echo=p.token;
        other=p;
        heard=now;
        if (!began) began=now;
    }
    bool Tick(U utc,U now) {
        if (error || !heard) return false;
        if (now-heard>2500 || now-began>120000) { error="Peer or checkpoint timed out"; return false; }
        if (!me.due && Match()) {
            if (!me.slot) me.due=utc+4000;
            else if (other.due) {
                if (other.due<utc+1500 || other.due>utc+5500) { error="Late or invalid countdown"; return false; }
                me.due=other.due;
            }
        }
        if (!me.due) return false;
        // The other PC may have drawn the next point before its control
        // message arrives. Compare the new bytes at the next barrier. Bake
        // preparation and planting always require the exact agreed road.
        const bool advanced=other.phase==Next() && me.commit && utc+1500>=me.due;
        const bool earlyPoints=me.phase<Restore && me.commit && other.commit && other.due==me.due &&
            other.phase==me.phase && me.check && me.check==other.check && utc+1500>=me.due;
        if (!Match() && !advanced && !earlyPoints) { error="Design or bake changed during countdown"; return false; }
        if (Match() && me.due==other.due && (!me.slot || other.commit)) me.commit=1;
        if (utc<me.due) return false;
        if (utc-me.due>1000 || !me.commit || (!advanced && (!other.commit || me.due!=other.due)) ||
            now-heard>1200) { error="Missed paired start"; return false; }
        return true;
    }
    void Advance() {
        me.phase=Next();
        me.commit=me.due=me.check=0;
    }
};
}
