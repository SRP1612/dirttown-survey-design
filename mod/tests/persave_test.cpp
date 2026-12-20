// persave_test.cpp - per-save files (persave.h): paths, the log's save, when to switch
#include "../src/persave.h"
#include <cstdio>
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("   FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)
int main() {
    using namespace persave;
    {   // names and paths
        CHECK(SaveSlug("C:\\Users\\x\\Dirt Town\\1/saves/flower_hill.7.save") == "flower_hill_7");
        CHECK(SaveSlug("D:/a/workshop-3853318507.save") == "workshop_3853318507");
        CHECK(SaveSlug("D:/a/workshop-3853318507.12.SAVE") == "workshop_3853318507_12");
        CHECK(SaveSlug("D:/a/workshop_3853318507.12.save") != SaveSlug("D:/a/workshop-3853318507.12.save"));
        CHECK(SaveSlug("D:/a/Valley_Yard.SAVE") == "valley_yard");
        CHECK(SaveSlug("D:/a/flower_hill_7.save") != SaveSlug("D:/a/flower_hill.7.save"));
        CHECK(SaveSlug("D:/a/workshop.123.save") != SaveSlug("D:/a/workshop-123.save"));
        CHECK(SaveSlug("D:/a/My Valley.SAVE") != SaveSlug("D:/a/My-Valley.save"));
        CHECK(SaveSlug("D:/a/My-Valley.save") != SaveSlug("D:/a/My_Valley.save"));
        CHECK(SaveSlug("D:/a/\xC3\x89.save") != SaveSlug("D:/a/\xC3\x96.save"));
        CHECK(SaveSlug("D:/a/My Valley.SAVE") == SaveSlug("D:/a/my valley.save"));
        const std::string longStem(220, 'x');
        const std::string longKey = SaveSlug("D:/a/" + longStem + ".save");
        CHECK(longKey.size() <= 128 && longKey != SaveSlug("D:/a/" + longStem + "-.save"));
        CHECK(SaveSlug("") == "");
        CHECK(SaveSlug("D:/a/unsaved.save") == "unsaved");
        CHECK(File("S", "flower_hill", "flower_hill_7", "_curve_radii.txt") == "S\\flower_hill\\flower_hill_7_curve_radii.txt");
        CHECK(File("S", "flower_hill", "", "_owners.txt") != File("S", "flower_hill", "unsaved", "_owners.txt"));
        CHECK(File("S", "flower_hill", "", "_owners.txt") !=
              File("S", "flower_hill", SaveSlug("D:/a/~unsaved.save"), "_owners.txt"));
        CHECK(Legacy("S", "flower_hill", "_curve_radii.txt") == "S\\flower_hill_curve_radii.txt");
        CHECK(Seed("a", false, true)); CHECK(!Seed("a", true, true)); CHECK(!Seed("a", false, false));
        CHECK(BankSource("save", "legacy", true) == "save"); // save bank wins even when radii seed from legacy
        CHECK(BankSource("save", "legacy", false) == "legacy");
        CHECK(BankSource("save", "", false).empty());
        CHECK(!Seed("", false, true));                       // a new game: its ids start again
    }
    {   // the log's save
        const char* menu = "site 'start' loaded in 5 ms\n";
        const char* load = "save: loaded at tick 1, 15 of 15 record(s), from C:\\x/saves/flower_hill.7.save\r\nsite 'Flower Hill' loaded in 9 ms\n";
        const char* wrote = "save: wrote C:\\x/saves/flower_hill.8.save at tick 5, 15 machine(s)\n";
        Event e = LastSave(std::string(menu) + load);
        CHECK(e.path == "C:\\x/saves/flower_hill.7.save" && !e.wrote);
        e = LastSave(std::string(menu) + load + wrote);
        CHECK(e.path == "C:\\x/saves/flower_hill.8.save" && e.wrote);
        e = LastSave("save: wrote C:\\folder.save/saves/upper.save at tick draft.SAVE at tick 9, 1 machine(s)\r\n");
        CHECK(e.path == "C:\\folder.save/saves/upper.save at tick draft.SAVE" && e.wrote);
        CHECK(LastSave("save: wrote C:/folder.save/saves/stem.bin at tick 9\n").path.empty());
        CHECK(LastSave(std::string(load) + wrote + menu).path.empty());
        CHECK(LastSave("site 'Flower Hill' loaded in 9 ms\n").path.empty());
        // read on in pieces (the mod reads only what the game appended): the same as reading it whole
        const std::string all = std::string(menu) + load + wrote + "tick 9 stick 3\n" + menu + load + "tick 12\n";
        for (size_t cut1 = 0; cut1 <= all.size(); cut1++) {
            if (cut1 && all[cut1 - 1] != '\n') continue;            // pieces end at a line's end
            for (size_t cut2 = cut1; cut2 <= all.size(); cut2++) {
                if (cut2 && all[cut2 - 1] != '\n') continue;
                Event p = LastSave(all.substr(0, cut1), Event());
                p = LastSave(all.substr(cut1, cut2 - cut1), p);
                p = LastSave(all.substr(cut2), p);
                const Event whole = LastSave(all);
                CHECK(p.path == whole.path && p.wrote == whole.wrote);
            }
        }
    }
    {   // when to switch
        Event none, b7{"x/flower_hill.7.save", false}, w8{"x/flower_hill.8.save", true}, w7{"x/flower_hill.7.save", true};
        CHECK(Next("", "", "site", b7) == kStay);            // the menu / site not logged yet: nothing resolved
        CHECK(Next("flower_hill", "flower_hill_7", "site", w8) == kStay);   // never carry into the menu
        CHECK(Next("", "", "flower_hill", b7) == kLoad);
        CHECK(Next("flower_hill", "flower_hill_7", "valley", b7) == kLoad); // the log named the real site late
        CHECK(Next("flower_hill", "flower_hill_7", "flower_hill", w7) == kStay);
        CHECK(Next("flower_hill", "flower_hill_7", "flower_hill", w8) == kCarry);   // save-as
        CHECK(Next("flower_hill", "", "flower_hill", w8) == kCarry);               // a new game's first save
        CHECK(Next("flower_hill", "flower_hill_7", "flower_hill", none) == kStay);
        CHECK(Next("flower_hill", "flower_hill_7", "flower_hill", Event{"x/flower_hill.8.save", false}) == kLoad);
    }
    if (g_fail) { printf("persave: %d failure(s)\n", g_fail); return 1; }
    printf("persave: all passed\n");
    return 0;
}
