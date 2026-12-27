// Adapted from Dirt Town Mod Loader v4.0.6, Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
#pragma once
// ---- the site
template <class T> T At(std::uintptr_t a) { return *(const T*)a; }
struct SiteOffsets {
    uint32_t machines = staging5::machines, seat = staging5::seat, player = staging5::player,
             walkers = staging5::walkers, online = staging5::online;
};
constexpr SiteOffsets g_site;
constexpr int g_posSlot = staging5::positionSlot;
std::uintptr_t MachineAt(std::uintptr_t s, std::int64_t n) {
    std::uintptr_t b = At<std::uintptr_t>(s + g_site.machines), e = At<std::uintptr_t>(s + g_site.machines + 8);
    if (n < 0 || !b || e > 4096 || (std::uint64_t)n >= e) return 0;
    return At<std::uintptr_t>(b + (std::uint64_t)n * 8);
}
std::uintptr_t ControlledImpl(std::uintptr_t s) { return MachineAt(s, At<int>(s + g_site.seat)); }
std::uintptr_t ApiControlled(std::uintptr_t s) {
    if (!s) return 0;
    __try { return ControlledImpl(s); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
// the local player's figure on foot (its number in the machine list: the player's plus the first figure's)
std::uintptr_t WalkerImpl(std::uintptr_t s) { return MachineAt(s, (std::int64_t)At<std::int32_t>(s + g_site.player) + At<std::int64_t>(s + g_site.walkers)); }
std::uintptr_t ApiWalker(std::uintptr_t s) {
    __try { return WalkerImpl(s); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool MachPos(std::uintptr_t m, double c3[3]) {             // any machine's position (vtable slot PosSlot(): 22, 23 on 5c25, 24 on 4b79, 28 on 3c34)
    alignas(32) double c[4] = {};
    __try { (*(void* (***)(double*, std::uintptr_t))m)[g_posSlot](c, m); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!std::isfinite(c[0]) || !std::isfinite(c[1]) || !std::isfinite(c[2])) return false;
    c3[0] = c[0]; c3[1] = c[1]; c3[2] = c[2];
    return true;
}
int ApiPlayerPos(std::uintptr_t s, double xyz[3]) {
    if (!s || !xyz) return 0;
    // on foot the controlled machine can be the figure itself: its vtable position is not where it stands (0, 0, 0 on
    // 4b79), the game's own centre routine is
    std::uintptr_t m = ApiControlled(s), w = ApiWalker(s);
    if (m && m != w && MachPos(m, xyz)) return 1;
    if (!w) return 0;
    alignas(32) double c[4] = {};
    using Centre = double* (*)(double*, uintptr_t);
    __try { reinterpret_cast<Centre>(g_game + staging5::centre)(c, w); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    if (!std::isfinite(c[0]) || !std::isfinite(c[1]) || !std::isfinite(c[2])) return 0;
    std::copy_n(c, 3, xyz);
    return 1;
}
int MachineNameImpl(std::uintptr_t m, char* out, int n) {
    struct Str { const char* p; std::uint64_t n; };
    auto s = (const Str*)(m + 8);
    if (!s->p || s->n > 200) return 0;
    snprintf(out, (size_t)n, "%.*s", (int)s->n, s->p);
    return (int)s->n;
}
int ApiMachineName(std::uintptr_t m, char* out, int n) {
    if (!m || !out || n <= 0) return 0;
    out[0] = 0;
    __try { return MachineNameImpl(m, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { out[0] = 0; return 0; }
}
