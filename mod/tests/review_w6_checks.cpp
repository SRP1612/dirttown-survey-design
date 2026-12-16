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
    auto guest = [&](bool on) {
        if (on) { api.version = 5; api.Session = [](int* player) { *player = 1; return 1; }; }
        else { api.version = 0; api.Session = nullptr; }
    };

    // W6-1: a guest writes <save>_loops.txt. SaveRadii / SaveBank / SaveStretches / SaveLocks return for a guest
    // (6.6A, R1-4, 6.5); SaveLoops has no Guest() gate, and BuildAlignments (loop::Sync) and DesignSig (a loop
    // colour whose ids are all gone) call it without any edit by the guest.
    {
        ResetRadii();
        g_atSite = "fixture"; g_atSave = "guestslot";
        g_radiiFile = SaveFile("_curve_radii.txt");
        const std::string loops = LoopsFile(g_radiiFile);
        guest(true);
        g_loops.on[0] = true; g_loops.ids[0] = {1, 2, 3};
        SaveLoops();
        CHECK("W6-1 sync: a guest's SaveLoops writes no file", !Exists(loops));
        RemoveFile(loops);
        g_asyncIo = true;                                     // the same through the worker
        SaveLoops();
        g_saveQ.Flush(5000);
        CHECK("W6-1 async: a guest's SaveLoops queues no write", !Exists(loops));
        g_asyncIo = false;
        RemoveFile(loops);
        guest(false);
        ResetRadii();
    }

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
