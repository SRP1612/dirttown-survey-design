// datadir_test.cpp - where the mod keeps its files (datadir.h): the data root, and what an older install moves
#include "../src/datadir.h"
#include <cstdio>
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("   FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)
int main() {
    using namespace datadir;
    {   // the data root: <game>\mod_configs\<mod>
        CHECK(Root("C:\\Games\\Dirt Town\\dirttown.exe", "survey_design") == "C:\\Games\\Dirt Town\\mod_configs\\survey_design");
        CHECK(Root("D:/Steam/Dirt Town/dirttown.exe", "survey_design") == "D:/Steam/Dirt Town\\mod_configs\\survey_design");
        CHECK(Root("dirttown.exe", "survey_design").empty());
        CHECK(Root("", "survey_design").empty());
        CHECK(Root("C:\\g\\dirttown.exe", "").empty());
        CHECK(Parent("C:\\a\\b") == "C:\\a" && Parent("b").empty());
    }
    {   // the output folder setting
        CHECK(Trim("  \"C:\\My Files\\\" ") == "C:\\My Files\\");
        CHECK(Trim(" ").empty() && Trim("").empty());
        CHECK(Same("C:\\Games\\X\\", "c:/games/x") && !Same("C:\\a", "C:\\b"));
    }
    {   // an older install's mod folder: four folders, sites\ becomes site_data\ (never sites\: the loader installs those as maps)
        const auto m = FromOld("G\\mods\\survey_design", "G\\mod_configs\\survey_design");
        CHECK(m.size() == 4);
        CHECK(m.size() > 0 && m[0].from == "G\\mods\\survey_design\\sites" && m[0].to == "G\\mod_configs\\survey_design\\site_data");
        CHECK(m.size() > 3 && m[3].from == "G\\mods\\survey_design\\civil3d" && m[3].to == "G\\mod_configs\\survey_design\\civil3d");
        for (const auto& x : m) CHECK(x.to.find("\\sites") == std::string::npos);
    }
    {   // the player's own output folder: only sites\ is renamed in place
        const auto m = FromOld("D:\\Survey", "d:/survey/");
        CHECK(m.size() == 1 && m[0].from == "D:\\Survey\\sites" && m[0].to == "d:/survey/\\site_data");
    }
    {   // nothing known: nothing moves
        CHECK(FromOld("", "G\\mod_configs\\survey_design").empty());
        CHECK(FromOld("G\\mods\\survey_design", "").empty());
    }
    printf(g_fail ? "datadir: %d FAILED\n" : "datadir: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
