// All stamps and points are simulated. No game process, files or executable input.
#define NOMINMAX
#include "../src/staging5_stakes.h"
#include "../src/persave.h"
#include <limits>

using namespace staging5::stakes;
static int checks, failures;
#define CHECK(expr) do { ++checks; if (!(expr)) { ++failures; printf("FAIL %d %s\n", __LINE__, #expr); } } while (0)

static Snapshot Data(const Stamp& stamp, unsigned colour = 0) {
    Snapshot s;
    for (unsigned i = 0; i < s.size(); ++i) s[i] = {stamp, i, 1, 1, 0, {}};
    s[colour] = {stamp, colour, 1, 3, 2, {{1, 2, 4, 4, 0, 1}, {5, 2, 4.02f, 4, 1, 2}}};
    return s;
}

int main() {
    CHECK(staging5::Refusal(staging5::id, staging5::fileSize) != nullptr);
    Stamp a{staging5::id, 11, "hill", "one/slot.save", 1, 1};
    Stamp b{staging5::id, 11, "quarry", "two/slot.save", 2, 2}; // same address, same slot name
    Reader r;
    auto first = Data(a);
    auto one = r.Read(a, first, a);
    first[0].points[0].x = 90;
    CHECK(one && (*one)[0].points[0].x == 1);
    CHECK(!r.Read(a, first, a)); // replay
    auto second = Data(b, 7);
    auto two = r.Read(b, second, b);
    CHECK(two && (*two)[0].points.empty() && (*two)[7].count == 2);
    if (two) {
        stake::Design d;
        for (const auto& area : *two)
            stake::AddArea(d, area.colour, area.mode == 0, area.points.data(), area.count);
        CHECK(d.f.size() == 1 && d.f[0].area == 7 && d.Stakes() == 2 && d.f[0].pts[1].id == 2);
    }
    a.sample = 3;
    CHECK(!r.Read(a, Data(a), a)); // old load, newer observation
    b.sample = 4;
    auto mixed = Data(b, 7);
    mixed[0] = first[0];
    CHECK(!r.Read(b, mixed, b));
    CHECK(!r.Read(b, Data(b), b)); // failed sample consumed
    b.sample++;
    CHECK(!r.Read(b, second, b)); // same site and save, older sample
    b.sample++;
    CHECK(!r.Read(b, {}, b));
    b.sample++;
    CHECK(r.Read(b, Data(b), b).has_value());
    Stamp c = b;
    c.save = persave::LastSave("save: loaded game from three/slot.save\n").path;
    CHECK(c.save != b.save && persave::SaveSlug(c.save) == persave::SaveSlug(b.save));
    c.sample++;
    CHECK(!r.Read(c, Data(c), c)); // save changed without a load boundary
    c.load++;
    c.sample++;
    auto cross = Data(c);
    cross[7].origin.save = b.save; // even an empty group must belong to this save
    CHECK(!r.Read(c, cross, c));
    c.sample++;
    CHECK(r.Read(c, Data(c), c).has_value());
    c.sample++;
    auto reload = c;
    ++reload.load;
    CHECK(!r.Read(c, Data(c), reload)); // changed during copy
    c.sample++;
    CHECK(!r.Read(c, Data(c), c));
    reload.sample = c.sample + 1;
    CHECK(r.Read(reload, Data(reload), reload).has_value());
    auto menu = reload;
    menu.site = 0;
    CHECK(!r.Read(menu, {}, menu));
    ++reload.sample;
    CHECK(!r.Read(reload, Data(reload), reload));

    auto rejectStamp = [&](Stamp stamp) { CHECK(!Reader{}.Read(stamp, Data(stamp), stamp)); };
    for (const char* id : {"", "8bc760ee0dcf", "b9b1e6c63227", "d92831bb5c11-extra"}) {
        auto wrong = b; wrong.game = id; rejectStamp(wrong);
    }
    for (const char* name : {"", "start", "site"}) {
        auto wrong = b; wrong.map = name; rejectStamp(wrong);
    }
    for (const char* save : {"", "~unsaved"}) {
        auto wrong = b; wrong.save = save; rejectStamp(wrong);
    }
    auto bad = b; bad.load = 0; rejectStamp(bad);
    bad = b; bad.sample = 0; rejectStamp(bad);
    auto s = Data(b);
    CHECK(!Reader{}.Read(b, std::span(s).first(7), b));
    std::array<Area, 9> extra{};
    std::copy(s.begin(), s.end(), extra.begin());
    CHECK(!Reader{}.Read(b, extra, b));
    auto reject = [&](auto change) {
        auto copy = s;
        change(copy[0]);
        CHECK(!Reader{}.Read(b, copy, b));
    };
    reject([](Area& x) { x.origin.site++; });
    reject([](Area& x) { x.origin.map = "hill"; });
    reject([](Area& x) { x.origin.load--; });
    reject([](Area& x) { x.origin.game.clear(); });
    reject([](Area& x) { x.colour = 1; });
    reject([](Area& x) { x.colour = 8; });
    reject([](Area& x) { x.mode = 2; });
    reject([](Area& x) { x.next = 0; });
    reject([](Area& x) { x.next = 1000001; });
    reject([](Area& x) { x.count = UINT32_MAX; });
    reject([](Area& x) { x.points.pop_back(); });
    reject([](Area& x) { x.points[0].id = 0; });
    reject([](Area& x) { x.points[0].id = 2; });
    reject([](Area& x) { x.points[0].id = x.next; });
    reject([](Area& x) { x.points[0].x = 100000; });
    reject([](Area& x) { x.points[0].z = -100000; });
    reject([](Area& x) { x.points[0].mark = std::numeric_limits<float>::infinity(); });
    reject([](Area& x) { x.points[0].base = std::numeric_limits<float>::quiet_NaN(); });
    reject([](Area& x) { x.points[0].steps = 1; });
    s[0] = {b, 0, 0, 1, 0, {}};
    CHECK(Reader{}.Read(b, s, b).has_value()); // eight explicit empty groups
    s[0].next = 1000000;
    for (unsigned i = 1; i <= 4096; ++i) s[0].points.push_back({float(i), -1, 3, 3, 0, i});
    s[0].count = 4096;
    s[1] = Data(b, 1)[1]; // IDs are local to the colour
    CHECK(Reader{}.Read(b, s, b).has_value());
    s[0].points.push_back({4097, -1, 3, 3, 0, 4097});
    ++s[0].count;
    CHECK(!Reader{}.Read(b, s, b));
    printf("staging5 simulated survey: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
