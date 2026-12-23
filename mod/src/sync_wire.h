#pragma once
// Reliable ordered messages on a dedicated channel. Link verifies the Steam
// sender and room membership. The challenge identifies this particular join,
// even if the same player leaves and rejoins before the host notices.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace syncwire {
class Wire {
    using Bytes = std::shared_ptr<const std::string>;
    enum Stream : unsigned { Rules, Design, Survey, Count };
    static constexpr uint32_t limit[Count] = {8192, 512*1024, 65*1024*1024};
    static constexpr uint32_t chunk = 16*1024, window = 16*chunk;
    static constexpr uint64_t timeout = 8000, pulse = 1000;
    enum Kind : uint8_t { Hello = 1, Ack, State, Data };

    // Fixed-width little-endian fields on Dirt Town's x64 target. No raw struct
    // copies (padding) or variable-length allocations from a claimed length.
    template<class T> static void put(std::string& b, T value) {
        b.append(reinterpret_cast<const char*>(&value), sizeof(T));
    }
    template<class T> static bool take(std::string_view& b, T& value) {
        if (b.size() < sizeof(T)) return false;
        std::memcpy(&value, b.data(), sizeof(T));
        b.remove_prefix(sizeof(T));
        return true;
    }
    static uint64_t serial() {
        static std::atomic<uint64_t> next{uint64_t(std::chrono::steady_clock::now().time_since_epoch().count())};
        return ++next;
    }
    struct Item {
        uint64_t version = 0;
        uint32_t size = 0;
        bool operator==(const Item&) const = default;
    };
    using List = std::array<Item, Count>;
    static std::string packet(Kind type, uint64_t join, uint64_t generation, const List& items) {
        std::string b("SDA1");
        put(b, uint8_t(type));
        put(b, join);
        if (type != Hello) {
            put(b, generation);
            for (auto item : items) { put(b, item.version); put(b, item.size); }
        }
        return b;
    }

    struct Cursor {
        uint32_t sent = 0, ack = 0;
        uint64_t progress = 0;
    };
    struct Peer {
        uint64_t id, join, heard, nextState = 0;
        bool ready = false;
        std::array<Cursor, Count> cursor{};
    };
    std::vector<Peer> guests;
    List items{};
    std::array<Bytes, Count> content;
    uint64_t room = 0, owner = 0, local = 0, lastTick = 0;
    uint32_t credit = 8*chunk;
    size_t turn = 0;

    // Guest side. Partial bytes never escape until the whole item is present.
    uint64_t nonce = 0, heard = 0, nextAck = 0;
    bool catchingUp = false;
    List have{};
    std::array<std::shared_ptr<std::string>, Count> partial;
    void clear(unsigned i) {
        partial[i].reset();
        have[i] = {items[i].version,0};
        if (i == Rules) { rules.clear(); rulesRevision = items[i].version; }
        if (i == Design) { design.reset(); revision = items[i].version; }
        if (i == Survey) { survey.reset(); surveyRevision = items[i].version; }
    }
    void rejoin() {
        epoch = 0; nonce = serial(); items = {}; nextAck = 0;
        for (unsigned i=0; i<Count; ++i) clear(i);
        connected = false;
    }
    void publish(unsigned i, Bytes data) {
        if (data && (data->empty() || data->size() > limit[i])) data.reset();
        if (content[i] == data) return;
        // The survey cache key is its immutable shared pointer. Never scan a
        // large grid on each frame merely to decide whether it changed.
        if (i != Survey && content[i] && data && *content[i] == *data) return;
        content[i] = std::move(data);
        items[i] = {items[i].version+1, content[i] ? uint32_t(content[i]->size()) : 0};
        for (Peer& p : guests) { p.cursor[i] = {}; p.nextState = 0; }
    }

    void control(uint64_t id, uint64_t join, uint64_t generation, const List& offsets, uint64_t now) {
        auto p = std::find_if(guests.begin(), guests.end(), [id](const Peer& g){ return g.id == id; });
        if (!generation || p == guests.end()) {
            if (p == guests.end()) {
                if (guests.size() < 7) guests.push_back({id,join,now});
            } else if (p->join != join) *p = Peer{id,join,now};
            else { p->heard = now; p->nextState = 0; }
            return;
        }
        if (p == guests.end() || p->join != join || generation != epoch) return;
        for (unsigned i=0; i<Count; ++i) {
            if (offsets[i].version > items[i].version ||
                (offsets[i].version == items[i].version && offsets[i].size > p->cursor[i].sent)) return;
        }
        p->heard = now;
        p->ready = true;
        for (unsigned i=0; i<Count; ++i) {
            Cursor& c = p->cursor[i];
            if (offsets[i].version == items[i].version && offsets[i].size > c.ack) {
                c.ack = offsets[i].size;
                c.progress = now;
            }
        }
    }
    void receive(uint64_t generation, const List& news, unsigned stream, uint32_t offset,
                 std::string_view bytes, uint64_t now) {
        if (epoch && epoch != generation) { rejoin(); return; }
        for (unsigned i=0; i<Count; ++i) {
            if (news[i].version < items[i].version ||
                (news[i].version == items[i].version && news[i] != items[i])) return;
        }
        if (stream != Count) {
            const uint32_t expected = news[stream] == items[stream] ? have[stream].size : 0;
            if (offset != expected || offset >= news[stream].size ||
                bytes.size() != (std::min)(chunk,news[stream].size-offset)) return;
        }
        if (!epoch) nextAck = 0;
        epoch = generation;
        connected = true;
        heard = now;
        for (unsigned i=0; i<Count; ++i) if (items[i] != news[i]) {
            items[i] = news[i];
            clear(i);
            nextAck = 0;
        }
        if (stream == Count) return;
        auto& buffer = partial[stream];
        if (!buffer) {
            buffer = std::make_shared<std::string>();
            buffer->reserve(items[stream].size);
        }
        buffer->append(bytes);
        have[stream].size = uint32_t(buffer->size());
        if (buffer->size() == items[stream].size) {
            if (stream == Rules) rules = std::move(*buffer);
            if (stream == Design) design = buffer;
            if (stream == Survey) survey = buffer;
            buffer.reset();
            nextAck = 0;
        } else nextAck = (std::min)(nextAck,now+50);
    }
    void read(uint64_t id, std::string_view b, uint64_t now) {
        if (!b.starts_with("SDA1")) return;
        b.remove_prefix(4);
        uint8_t kind;
        uint64_t join, generation;
        if (!take(b,kind) || !take(b,join) || !join) return;
        if (kind == Hello) {
            if (local == owner && b.empty()) control(id,join,0,{},now);
            return;
        }
        if (!take(b,generation) || !generation) return;
        List info{};
        for (unsigned i=0; i<Count; ++i) {
            if (!take(b,info[i].version) || !take(b,info[i].size) || info[i].size > limit[i]) return;
        }
        if (local == owner) {
            if (kind == Ack && b.empty()) control(id,join,generation,info,now);
        } else if (id == owner && join == nonce) {
            if (kind == State && b.empty()) receive(generation,info,Count,0,{},now);
            uint8_t stream;
            uint32_t offset;
            if (kind == Data && take(b,stream) && stream < Count && take(b,offset))
                receive(generation,info,stream,offset,b,now);
        }
    }
    template<class Link> void send(Link& link, uint64_t now) {
        connected = false;
        for (Peer& p : guests) {
            connected |= p.ready;
            if (now >= p.nextState && link.Send(p.id,packet(State,p.join,epoch,items)))
                p.nextState = now+pulse;
        }
        // Host-wide token bucket (2 MiB/s, 128 KiB burst). Rotate senders
        // across frames, prioritizing small changes over bulk survey traffic.
        credit = (std::min)(8*chunk,credit + uint32_t((std::min)(now-lastTick,uint64_t(100)) * 2097));
        for (unsigned i=0; i<Count; ++i) {
            size_t missed = 0;
            while (missed < guests.size()) {
                Peer& p = guests[turn % guests.size()];
                ++turn;
                ++missed;
                if (!p.ready) continue;
                Cursor& c = p.cursor[i];
                if (c.sent > c.ack && now-c.progress >= 3000) c.sent = c.ack;
                if (c.sent == items[i].size || c.sent-c.ack >= window) continue;
                const auto n = (std::min)(items[i].size-c.sent,chunk);
                if (credit < n) { --turn; return; }
                auto msg = packet(Data,p.join,epoch,items);
                put(msg,uint8_t(i)); put(msg,c.sent);
                msg.append(*content[i],c.sent,n);
                if (!link.Send(p.id,msg)) continue;
                if (c.sent == c.ack) c.progress = now;
                c.sent += n;
                credit -= n;
                missed = 0;
            }
        }
    }

public:
    Bytes design, survey;
    std::string rules, status;
    bool connected = false;
    uint64_t epoch = 0, revision = 0, surveyRevision = 0, rulesRevision = 0;

    // A guest silent for `timeout` must rejoin, so its backlog is limited to
    // what queues during a shorter hitch. Read that in one tick. The host has
    // several senders and keeps the smaller limit.
    static constexpr int hostBatch = 32, guestBatch = 256;

    // A full receive batch may end on a complete but superseded revision.
    // Keep acknowledging bytes, but wait for a short batch before showing it.
    bool GuestReady() const { return connected && !catchingUp; }
    void Reset() { *this = Wire{}; }
    void PublishRules(const std::string& permissions) {
        if (permissions.empty() || permissions.size() > limit[Rules]) publish(Rules,{});
        else if (!content[Rules] || permissions != *content[Rules])
            publish(Rules,std::make_shared<const std::string>(permissions));
        rulesRevision = items[Rules].version;
    }
    void Publish(Bytes designBytes, Bytes grid, const std::string& permissions) {
        publish(Design,std::move(designBytes));
        publish(Survey,std::move(grid));
        PublishRules(permissions);
        revision = items[Design].version;
        surveyRevision = items[Survey].version;
    }
    template<class Link> void Tick(Link& link, uint64_t now) {
        if (local && (room != link.lobby || local != link.self || owner != link.host)) Reset();
        if (!link.self || !link.host) { Reset(); return; }
        if (!local) {
            local = link.self; owner = link.host; room = link.lobby;
            if (local == owner) epoch = serial();
            else rejoin();
        }
        auto present = [&](uint64_t id) {
            return id && id != local && std::find(link.peers.begin(),link.peers.end(),id) != link.peers.end();
        };
        if (local == owner)
            std::erase_if(guests,[&](const Peer& p){ return !present(p.id) || now-p.heard >= timeout; });
        else if (connected && (!present(owner) || now-heard >= timeout)) rejoin();
        uint64_t id = 0;
        std::string message;
        const int batch = local == owner ? hostBatch : guestBatch;
        int received = 0;
        for (; received<batch && link.Receive(id,message); ++received)
            if (present(id)) read(id,message,now);
        if (local == owner) {
            send(link,now);
            if (!connected) status = "Waiting for guests";
            else {
                const auto count=std::count_if(guests.begin(),guests.end(),[](const Peer& p){ return p.ready; });
                status="Connected guests: "+std::to_string(count);
            }
        } else {
            catchingUp = received == batch;
            if (present(owner) && now >= nextAck && link.Send(owner,packet(epoch ? Ack : Hello,nonce,epoch,have)))
                nextAck = now+pulse;
            status = !connected ? "Waiting for host" :
                catchingUp || have[Design] != items[Design] ? "Receiving design" :
                have[Survey] != items[Survey] && items[Survey].size ?
                    "Receiving survey "+std::to_string(100ull*have[Survey].size/items[Survey].size)+"%" : "Connected";
        }
        lastTick = now;
    }
};
} // namespace syncwire
