// owners_test.cpp - the group owners table (owners.h): parse, write, permission check
#include "../src/owners.h"
#include <cstdio>
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("   FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)
int main() {
    using namespace owners;
    {   // a fresh table: off, everyone everywhere
        Table t;
        for (int a = 0; a < 8; a++) for (int p = 0; p < 40; p++) CHECK(Allowed(t, a, p));
        t.mask[1] = 0;                                     // off: still nothing refused
        CHECK(Allowed(t, 1, 3));
    }
    {   // the permission check
        Table t; t.on = true;
        t.mask[1] = (1u << 1) | (1u << 3);                  // Blue: players 1 and 3
        t.mask[3] = 0;                                      // Green: host only
        CHECK(Allowed(t, 1, 0));                            // the host always may
        CHECK(Allowed(t, 1, 1)); CHECK(!Allowed(t, 1, 2)); CHECK(Allowed(t, 1, 3));
        CHECK(Allowed(t, 3, 0)); CHECK(!Allowed(t, 3, 1));
        CHECK(Allowed(t, 0, 7));                            // Red: everyone
        CHECK(Allowed(t, 8, 2)); CHECK(Allowed(t, -1, 2));  // no such group: the game refuses it, not us
        CHECK(Allowed(t, 1, -1));                           // unknown sender: let through
        CHECK(!Allowed(t, 1, 40));                          // past the table: only "everyone" groups
        CHECK(Allowed(t, 0, 40));
        CHECK(Describe(t.mask[1]) == "host + 1, 3");
        CHECK(Describe(0) == "host only");
        CHECK(Describe(kEveryone) == "everyone");
    }
    {   // write, read back
        Table t; t.on = true; t.mask[1] = (1u << 2) | (1u << 31); t.mask[7] = 0;
        const std::string s = Serialise(t);
        Table u; std::string err;
        CHECK(Parse(s, &u, &err));
        CHECK(u == t);
        printf("%s", s.c_str());
    }
    {   // a hand-written file: case, words, commas, P1, comments, CRLF, BOM, no line = everyone
        const std::string f = "\xEF\xBB\xBF# owners\r\nENFORCE = On\r\nblue = players P1, p3 and 5  # the east crew\r\n"
                              "GREEN=host\r\n  pink = everyone\r\n\r\nYellow = host 2\r\n";
        Table t; std::string err;
        CHECK(Parse(f, &t, &err));
        CHECK(t.on);
        CHECK(t.mask[1] == ((1u << 1) | (1u << 3) | (1u << 5)));
        CHECK(t.mask[3] == 0);
        CHECK(t.mask[6] == kEveryone);
        CHECK(t.mask[2] == (1u << 2));
        CHECK(t.mask[0] == kEveryone && t.mask[4] == kEveryone);
    }
    {   // bad lines: reported, the good ones still count, a mistake never opens a group
        Table t; std::string err;
        CHECK(!Parse("enforce = on\nBlue = 1 99\nRed = 2\nOrange = 1\nGreen\n", &t, &err));
        printf("   err: %s\n", err.c_str());
        CHECK(err.find("line 2") == 0);
        CHECK(t.on);
        CHECK(t.mask[0] == (1u << 2));
        CHECK(t.mask[1] == (1u << 1));                       // the player that could be read
        CHECK(t.mask[3] == 0);                               // Green without '='
        CHECK(t.mask[2] == 0 && t.mask[7] == 0);             // Orange could have meant any group with no line
        CHECK(!Parse("enforce = on\nBlue = 1 bob\nRed = everyone bob\n", &t, &err));
        CHECK(Allowed(t, 1, 1) && !Allowed(t, 1, 2) && !Allowed(t, 0, 1));
        CHECK(Allowed(t, 2, 2));                             // every line names its group: the others stay as written
        CHECK(!Parse("Blue = 1\nBlue = bob\n", &t, &err) && t.mask[1] == 0 && !t.on);
        CHECK(!Parse("enforce = on\nBleu = 1\nRed = everyone\n", &t, &err) && t.on);
        CHECK(!Allowed(t, 1, 2) && Allowed(t, 0, 2));
        CHECK(!Parse("enfroce = on\nBlue = 1\n", &t, &err) && t.on && !Allowed(t, 1, 2));
        CHECK(!Parse("enforce = off\nBleu = 1\n", &t, &err) && !t.on);   // off is still the host's choice
        CHECK(!Parse("enforce = maybe\n", &t, &err) && t.on);
        CHECK(!Parse("enforce on\n", &t, &err) && t.on && t.mask[1] == kEveryone);
        CHECK(!Parse("Blue =\n", &t, &err) && t.mask[1] == 0);
        CHECK(!Parse("Blue: 1 3\n", &t, &err) && t.mask[1] == 0 && t.mask[0] == kEveryone);
        CHECK(Parse("", &t, &err) && !t.on);
        CHECK(Parse("Blue = 0\n", &t, &err) && t.mask[1] == 0);   // 0 is the host
        CHECK(Parse("enforce = off\nBlue = all", &t, &err) && !t.on && t.mask[1] == kEveryone);   // no newline at the end
    }
    CHECK(GroupIndex("cyan") == 7 && GroupIndex("CYAN") == 7 && GroupIndex("Cyanx") == -1 && GroupIndex("") == -1);
    printf(g_fail ? "owners_test: %d FAILED\n" : "owners_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
