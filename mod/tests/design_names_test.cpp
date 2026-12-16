// design_names_test.cpp - the design manager's colour names: clean, file format, the per-save sync decision
#include "../src/design_names.h"
#include <cstdio>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

int main() {
    using namespace design_names;
    // DM-unit: Clean
    CHECK(Clean("  North   haul ") == "North haul");
    CHECK(Clean("a\nb\tc\r") == "a b c");
    CHECK(Clean("\n\n") == "");
    CHECK(Clean(std::string(40, 'x')).size() == kMaxBytes);
    {   // a 2-byte character across the cut is dropped whole
        std::string s(31, 'x'); s += "\xC3\xA9"; s += "yy";    // 31 + e-acute (2 bytes) + 2
        const std::string c = Clean(s);
        CHECK(c == std::string(31, 'x'));
    }
    CHECK(Clean("ab \xE2\x80\x94 cd") == "ab \xE2\x80\x94 cd");   // UTF-8 kept
    // file round trip
    Names n; n[0] = "North haul"; n[3] = "Shop pad"; n[7] = "  ";
    const std::string t = Serialize(n);
    CHECK(t == "names-v1\n0 North haul\n3 Shop pad\n");
    const Names p = Parse(t);
    CHECK(p[0] == "North haul" && p[3] == "Shop pad" && p[7].empty() && p[1].empty());
    CHECK(Parse("names-v1\r\n2 Ramp\r\n8 no\n-1 no\n5x\n9\n4 \n1 a b\n")[2] == "Ramp");
    {
        const Names q = Parse("names-v1\r\n2 Ramp\r\n8 no\n-1 no\n5x\n4 \n1 a b\n");
        CHECK(q[1] == "a b" && q[4].empty() && q[5].empty() && !q[8 - 1].size());
    }
    CHECK(!Any(Parse("names-v2\n0 x\n")) && !Any(Parse("")));
    CHECK(Any(p));
    // Title
    CHECK(Title("Red", "") == "Red" && Title("Red", "North") == "Red \"North\"");
    // the sync decision
    CHECK(Next("", "", "", "", false) == kStay);              // menu, nothing known
    CHECK(Next("flower", "s1", "", "", false) == kClear);     // a new site, not named yet
    CHECK(Next("", "", "flower", "", false) == kHeld);        // the site named late: names set meanwhile kept
    CHECK(Next("flower", "s1", "hill", "s1", false) == kLoad);
    CHECK(Next("flower", "s1", "flower", "s1", true) == kStay);
    CHECK(Next("flower", "", "flower", "s1", true) == kCarry); // a new game's first save
    CHECK(Next("flower", "s1", "flower", "s2", true) == kCarry); // Save As
    CHECK(Next("flower", "s1", "flower", "s2", false) == kLoad); // another save opened
    std::printf("design names: %d checks, %d failed\n", checks, fails);
    if (!fails) std::puts("design names: all passed");
    return fails ? 1 : 0;
}
