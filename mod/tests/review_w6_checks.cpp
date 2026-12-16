// Failing tests for dev/REVIEW_W6.md (the Wave 6 cross-provider review). Each CHECK names its finding (W6-n).
// Built and run by review_w6_checks.bat, NOT by run_tests.bat: these fail on main until the fix branches land; a fix
// branch moves its check into playtest_integration.cpp (or the unit test of the file it fixes) once it passes.
// Same rig as playtest_integration.cpp: the mod's real source, no game, an isolated output folder (argv[1]).
#include "../src/survey_design.cpp"

static void IgnoreLog(const char*, const char*, ...) {}
static int g_fails = 0;
#define CHECK(id, expr) do { if (!(expr)) { printf("FAIL %s (line %d): %s\n", id, __LINE__, #expr); g_fails++; } else printf("ok   %s\n", id); } while (0)

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) { printf("usage: review_w6_checks <empty folder>\n"); return 2; }
    MLApi api{};
    api.Log = IgnoreLog;
    api.Toast = [](const char*) {};
    api.KeyName = [](const char*, const char*, char*, int) { return 0; };
    static std::string fixtureRoot = U8(argv[1]);
    api.Setting = [](const char*, const char* key, char* out, int n) {
        if (strcmp(key, "output folder") != 0) return 0;
        snprintf(out, n, "%s", fixtureRoot.c_str()); return 1;
    };
    ml = &api;

    // W6-2: a colour locked before the log names the site (g_atSite empty: SaveLocks writes nothing, the toast says
    // "kept per save") is silently unlocked when the site is named: LoadRadii keeps the radii, banks, ramps and loops
    // set meanwhile ("held"), but LoadLocks / the new-game branch overwrite g_lockedColours.
    {
        ResetRadii();                                         // a new site, its name not in the log yet
        mapview::MapEvent e; e.kind = mapview::MapEvent::LockColour; e.area = 2;
        MapEdit(e);
        CHECK("W6-2 setup: the colour is locked", Locked(2));
        LoadRadii("fixture", "lockslot");                     // the log names the site and the save (no _locks.txt yet)
        CHECK("W6-2 load: a lock set before the site was named survives LoadRadii", Locked(2));
        CHECK("W6-2 save: and is written to the save's _locks.txt", Exists(SaveFile("_locks.txt")));
        ResetRadii();
        MapEdit(e);                                           // the same on a new game (no save yet)
        LoadRadii("fixture", "");
        CHECK("W6-2 new game: a lock set before the site was named survives LoadRadii", Locked(2));
        ResetRadii();
    }

    printf(g_fails ? "review_w6_checks: %d check(s) FAILED (expected until the fixes land)\n" : "review_w6_checks: all passed\n", g_fails);
    return g_fails ? 1 : 0;
}
