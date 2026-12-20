// Adapted from Dirt Town Mod Loader v4.0.6, Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
#pragma once
// ---- HookCall (API version 2): a mod's own hook on one call or jmp of the game. The loader writes it, so it can
// check the bytes, keep off the code it changed itself and chain two mods on the same call.
struct Span { std::uint8_t* at; std::size_t len; };
std::vector<Span> g_loaderWrites;                        // the loader's own changes (kit.cpp, kit_board.cpp, loader.cpp)
struct Hooked { std::uint32_t site, original; std::uint8_t* now; int mods; };   // now: where the call goes now
std::vector<Hooked> g_hooked;
std::mutex g_hookLock;
std::uint8_t* g_stubs = nullptr;                          // 64 KB near the game: 16-byte jumps to the mods' functions
std::size_t g_stubUsed = 0;
constexpr std::size_t kStubArea = 0x10000;

std::uint32_t ImageSize() {
    auto nt = (IMAGE_NT_HEADERS*)(g_game + ((IMAGE_DOS_HEADER*)g_game)->e_lfanew);
    return nt->OptionalHeader.SizeOfImage;
}
bool InCode(std::uint32_t rva, std::uint32_t len) {
    auto nt = (IMAGE_NT_HEADERS*)(g_game + ((IMAGE_DOS_HEADER*)g_game)->e_lfanew);
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++)
        if ((sec->Characteristics & IMAGE_SCN_MEM_EXECUTE) && rva >= sec->VirtualAddress &&
            (std::uint64_t)rva + len <= (std::uint64_t)sec->VirtualAddress + sec->Misc.VirtualSize) return true;
    return false;
}
bool Near(const std::uint8_t* a, const std::uint8_t* b) { std::int64_t d = a - b; return d > -0x7FF00000LL && d < 0x7FF00000LL; }
std::uint8_t* NewStub(void* fn, size_t prefix = 0) {
    if (!g_stubs) {                                       // above the image first, then below it, in 64 KB steps
        std::uintptr_t lo = (std::uintptr_t)g_game, hi = lo + ImageSize();
        for (std::uintptr_t d = 0; d < 0x70000000 && !g_stubs; d += kStubArea) {
            std::uintptr_t up = ((hi + 0xFFFF) & ~(std::uintptr_t)0xFFFF) + d;
            g_stubs = (std::uint8_t*)VirtualAlloc((void*)up, kStubArea, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (!g_stubs && lo > d + kStubArea)
                g_stubs = (std::uint8_t*)VirtualAlloc((void*)((lo & ~(std::uintptr_t)0xFFFF) - kStubArea - d), kStubArea,
                                                      MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        }
        if (!g_stubs) return nullptr;
    }
    const size_t bytes = (prefix + 16 + 15) & ~size_t(15);
    if (g_stubUsed + bytes > kStubArea) return nullptr;
    std::uint8_t* s = g_stubs + g_stubUsed + prefix;
    s[0] = 0xFF; s[1] = 0x25; *(std::uint32_t*)(s + 2) = 0; *(void**)(s + 6) = fn;   // jmp [rip+0]; dq fn
    s[14] = s[15] = 0xCC;
    FlushInstructionCache(GetCurrentProcess(), s, 16);
    g_stubUsed += bytes;
    return s - prefix;
}
// the rel32 of the call at `at` -> `rel`, while the game runs: one locked 8- or 16-byte write when the four bytes
// sit inside one, else with the game's other threads held for the moment of the write
bool WriteRel(std::uint8_t* at, std::int32_t rel, const char*& how) {
    std::uintptr_t a = (std::uintptr_t)at + 1, q8 = a & ~(std::uintptr_t)7, q16 = a & ~(std::uintptr_t)15;
    std::uint8_t* from = (std::uint8_t*)(q16 < (std::uintptr_t)at ? q16 : (std::uintptr_t)at);
    DWORD old;
    if (!VirtualProtect(from, 32, PAGE_EXECUTE_READWRITE, &old)) return false;
    if (a + 4 <= q8 + 8) {
        volatile LONG64* p = (volatile LONG64*)q8;
        for (;;) {
            LONG64 o = *p, n = o;
            std::memcpy((std::uint8_t*)&n + (a - q8), &rel, 4);
            if (InterlockedCompareExchange64(p, n, o) == o) break;
        }
        how = "locked 8-byte write";
    } else if (a + 4 <= q16 + 16) {
        alignas(16) LONG64 cmp[2];
        for (;;) {
            cmp[0] = ((volatile LONG64*)q16)[0]; cmp[1] = ((volatile LONG64*)q16)[1];
            alignas(16) LONG64 n[2] = { cmp[0], cmp[1] };
            std::memcpy((std::uint8_t*)n + (a - q16), &rel, 4);
            if (InterlockedCompareExchange128((volatile LONG64*)q16, n[1], n[0], cmp)) break;
        }
        how = "locked 16-byte write";
    } else {
        std::vector<DWORD> ids;                           // gathered before any thread is held (no allocation after)
        DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId();
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) { VirtualProtect(from, 32, old, &old); return false; }
        {
            THREADENTRY32 te{}; te.dwSize = sizeof te;
            for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te))
                if (te.th32OwnerProcessID == pid && te.th32ThreadID != me) ids.push_back(te.th32ThreadID);
            CloseHandle(snap);
        }
        std::vector<HANDLE> held;
        held.reserve(ids.size());
        for (DWORD id : ids)
            if (HANDLE h = OpenThread(THREAD_SUSPEND_RESUME, FALSE, id)) {
                if (SuspendThread(h) != (DWORD)-1) held.push_back(h); else CloseHandle(h);
            }
        std::memcpy((void*)a, &rel, 4);                  // a held thread stands at an instruction's start, never inside
        for (HANDLE h : held) { ResumeThread(h); CloseHandle(h); }
        how = "write with the other threads held";
    }
    VirtualProtect(from, 32, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
    return true;
}
int ApiHookCall(const char* mod, std::uint32_t site, std::uint32_t expect, void* fn, void** orig) {
    const char* m = mod ? mod : "?";
    if (!fn || !orig) { Log("%s: HookCall at +0x%X: no function or no place for the original", m, site); return 0; }
    std::lock_guard<std::mutex> lk(g_hookLock);
    std::uint32_t size = ImageSize();
    if (!InCode(site, 5) || expect >= size) {
        Log("%s: HookCall at +0x%X -> +0x%X: not in the game's code (dirttown.exe is 0x%X bytes)", m, site, expect, size);
        return 0;
    }
    std::uint8_t* at = g_game + site;
    for (auto& w : g_loaderWrites)
        if (at < w.at + w.len && w.at < at + 5) {
            Log("%s: HookCall at +0x%X: the loader changed that code itself (an event or a machine feature): not hooked. "
                "Use the loader's event for it, or ask for one", m, site);
            return 0;
        }
    Hooked* h = nullptr;
    for (auto& x : g_hooked) if (x.site == site) h = &x;
    if (at[0] != 0xE8 && at[0] != 0xE9) {
        Log("%s: HookCall at +0x%X: no 5-byte call or jmp there (%02X %02X %02X %02X %02X): another build of the game?",
            m, site, at[0], at[1], at[2], at[3], at[4]);
        return 0;
    }
    std::uint8_t* cur = at + 5 + *(const std::int32_t*)(at + 1);
    if (h ? h->original != expect || cur != h->now : cur != g_game + expect) {
        Log("%s: HookCall at +0x%X: it calls +0x%llX, not +0x%X: another build of the game? Not hooked", m, site,
            (unsigned long long)((h ? g_game + h->original : cur) - g_game), expect);
        return 0;
    }
    std::uint8_t* stub = NewStub(fn);
    if (!stub || !Near(stub, at + 5)) { Log("%s: HookCall at +0x%X: no room for the jump near the game", m, site); return 0; }
    *orig = h ? (void*)h->now : (void*)(g_game + expect);
    const char* how = "";
    if (!WriteRel(at, (std::int32_t)(stub - (at + 5)), how)) {
        Log("%s: HookCall at +0x%X: the game's code could not be written", m, site);
        return 0;
    }
    if (h) { h->now = stub; h->mods++; }
    else g_hooked.push_back({ site, expect, stub, 1 });
    int n = h ? h->mods : 1;
    Log("%s: hooked the %s at dirttown.exe+0x%X (to +0x%X)%s, %s", m, at[0] == 0xE8 ? "call" : "jmp", site, expect,
        n > 1 ? ", after the mods that hooked it before" : "", how);
    return 1;
}

