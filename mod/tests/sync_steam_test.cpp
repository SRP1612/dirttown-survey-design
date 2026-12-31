// Exercise the actual flat-API binding without loading Steam or sending traffic.
#include <windows.h>
#include <cassert>
#include <cstring>
#include <cstdio>
static HMODULE FakeModule(const wchar_t*);
static FARPROC FakeProc(HMODULE, const char*);
#define GetModuleHandleW FakeModule
#define GetProcAddress FakeProc
#include "../src/sync_steam.h"
#undef GetModuleHandleW
#undef GetProcAddress

using namespace syncsteam::detail;
static uint64_t local = 4, owner = 1;
static uint64_t syncsteam::HostHint() { return owner; }
static std::vector<uint32_t> handles{41,42,43,44,45};
static std::vector<uint32_t> syncsteam::ConnectionHints() { return handles; }
static bool loaded, available;
static int accepted, sent, released;
static uint64_t remote = 1;
static bool replacementClosed = false;
static Message pending{};
static int repeats=0;
static int expected = 0x53444e31;
static Identity SteamId(uint64_t value) {
    Identity result{};
    result.bytes[0] = 16;
    result.bytes[4] = 8;
    std::memcpy(result.bytes+8, &value, 8);
    return result;
}
static uint64_t Id(const Identity* i) {
    uint64_t value;
    std::memcpy(&value,i->bytes+8,8);
    return i->bytes[0] == 16 ? value : 0;
}
static bool Info(void*, uint32_t h, ConnectionInfo* info) {
    if (h == 45 || (h == 46 && replacementClosed)) return false;
    info->remote = SteamId(h == 41 || h == 46 ? remote : h);
    info->state = h == 43 ? 4 : 3;
    info->flags = h == 44 ? 1 : 16;
    return true;
}
static bool Accept(void*, const Identity* id) {
    ++accepted;
    assert(Id(id) == remote || Id(id) == 42);
    return true;
}
static int Send(void*, const Identity* id, const void* p, uint32_t size, int flags, int channel) {
    assert(Id(id) == remote && flags == 40 && channel == expected);
    assert(size == 3 && !std::memcmp(p,"a\0b",3));
    ++sent;
    return 1;
}
static int Receive(void*, int channel, Message** out, int count) {
    assert(channel == expected && count == 1);
    if (!pending.data) return 0;
    *out = &pending;
    return 1;
}
static void Release(Message* m) {
    assert(m == &pending && pending.data);
    if (repeats) --repeats;
    else pending = {};
    ++released;
}
static void* Service() { return &local; }
static uint64_t LocalId(void*) { return local; }
static HMODULE FakeModule(const wchar_t* name) {
    assert(!wcscmp(name,L"steam_api64.dll"));
    return loaded ? reinterpret_cast<HMODULE>(&local) : nullptr;
}
static FARPROC FakeProc(HMODULE, const char* name) {
#define EXPORT_API(symbol, fn) if (!strcmp(name, "SteamAPI_" #symbol)) return reinterpret_cast<FARPROC>(&fn)
    EXPORT_API(SteamUser_v023, Service);
    EXPORT_API(SteamNetworkingMessages_SteamAPI_v002, Service);
    EXPORT_API(SteamNetworkingSockets_SteamAPI_v012, Service);
    EXPORT_API(ISteamUser_GetSteamID, LocalId);
    EXPORT_API(SteamNetworkingIdentity_GetSteamID64, Id);
    EXPORT_API(ISteamNetworkingSockets_GetConnectionInfo, Info);
    EXPORT_API(ISteamNetworkingMessages_AcceptSessionWithUser, Accept);
    EXPORT_API(ISteamNetworkingMessages_SendMessageToUser, Send);
    EXPORT_API(ISteamNetworkingMessages_ReceiveMessagesOnChannel, Receive);
    if (available) { EXPORT_API(SteamNetworkingMessage_t_Release, Release); }
#undef EXPORT_API
    return nullptr;
}
int main() {
    syncsteam::Link link;
    assert(!link.Update(4,0));  // no Steam
    loaded = true;
    assert(!link.Update(4,500)); // incomplete flat API
    available = true;
    assert(!link.Update(0,501)); // host role inconsistent with local account
    assert(link.Update(4,502) && !accepted && link.peers == std::vector<uint64_t>{1});
    const std::string bytes("a\0b",3);
    assert(link.Send(1,bytes) && sent == 1);
    assert(!link.Send(42,bytes) && !link.Send(1,std::string(65537,'x')));
    uint64_t sender = 0;
    std::string data;
    auto queue = [&](uint64_t id, int size = 3) {
        pending = {bytes.data(),size,0,SteamId(id)};
        return link.Receive(sender,data);
    };
    assert(!queue(42) && !queue(1,65537) && !queue(1,-1) && released == 3);
    assert(queue(1) && sender == 1 && data == bytes && released == 4);
    remote = 9; // recycled connection before next membership poll
    assert(!queue(1) && !link.Send(1,bytes) && released == 5);
    assert(!link.Update(4,1100) && link.peers.empty());
    local = owner;
    assert(link.Update(0,1101) && accepted == 2 && sent == 1);
    assert((link.peers == std::vector<uint64_t>{9,42}));
    assert(!queue(43) && !queue(44) && !queue(45) && !queue(99));
    assert(queue(42) && sender == 42 && released == 10);
    // Four discarded messages consume a slot without masquerading as a
    // drained queue or repeating the last authenticated sender's bytes.
    repeats=3;
    assert(queue(99) && sender==0 && data.empty() && released==14);
    assert(!link.Receive(sender,data));
    assert(!link.Update(-1,1102) && !link.Send(9,bytes) && link.peers.empty());
    // The shared points link: a guest reaches every other linked player, on its own channel.
    auto mesh = syncsteam::Link::Mesh();
    local = 4; owner = 1; remote = 9; accepted = 0; expected = 0x53445031;
    assert(mesh.Update(3,2000) && accepted == 2 && (mesh.peers == std::vector<uint64_t>{9,42}));
    assert(mesh.Send(9,bytes) && !mesh.Send(43,bytes) && !mesh.Send(1,bytes));
    pending = {bytes.data(),3,0,SteamId(42)};
    assert(mesh.Receive(sender,data) && sender == 42 && data == bytes);
    assert(mesh.RouteHandle(9)==41 && !mesh.RouteHandle(43));
    handles.push_back(46);
    assert(mesh.Update(3,2500) && mesh.RouteHandle(9)==46 && mesh.RouteHandle(42)==42);
    // The previous handle may still be open when the replacement closes
    // between membership polls. It cannot keep the replacement session alive.
    replacementClosed = true;
    pending = {bytes.data(),3,0,SteamId(9)};
    assert(!mesh.Receive(sender,data) && !mesh.Send(9,bytes));
    pending = {bytes.data(),3,0,SteamId(42)};
    assert(mesh.Receive(sender,data) && sender==42);
    replacementClosed = false;
    handles.erase(handles.begin());
    assert(mesh.Update(3,3000) && mesh.RouteHandle(9)==46);
    mesh.Reset();
    assert(!mesh.RouteHandle(9));
    puts("Steam sync adapter checks passed");
}
