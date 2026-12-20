// Adapted from Dirt Town Mod Loader v4.0.6, Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
#pragma once
// ---- keys and settings
std::map<std::string, bool> g_keyWas;                    // "mod|name" -> down at the last KeyPressed
std::mutex g_keyLock;
bool OurWindow() { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }

void ApiLog(const char* mod, const char* fmt, ...) {
    char b[1024];
    va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    Log("%s: %s", mod ? mod : "?", b);
}
int ApiKeyHeld(const char* mod, const char* name) { return OurWindow() && cfg::Held(cfg::Key(mod, name)) ? 1 : 0; }
int ApiKeyPressed(const char* mod, const char* name) {
    bool down = OurWindow() && cfg::Held(cfg::Key(mod, name));
    std::lock_guard<std::mutex> lk(g_keyLock);
    bool& was = g_keyWas[std::string(mod) + "|" + name];
    bool p = down && !was;
    was = down;
    return p ? 1 : 0;
}
int Copy(const std::string& s, char* out, int n) {
    if (!out || n <= 0) return (int)s.size();
    snprintf(out, (size_t)n, "%s", s.c_str());
    return (int)s.size();
}
int ApiKeyName(const char* mod, const char* name, char* out, int n) { return Copy(cfg::Name(cfg::Key(mod, name)), out, n); }
int ApiSetting(const char* mod, const char* name, char* out, int n) { return Copy(cfg::Get(mod, name), out, n); }
int ApiSetSetting(const char* mod, const char* name, const char* value) { return cfg::Set(mod, name, value ? value : "") ? 1 : 0; }
