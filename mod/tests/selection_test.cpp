// selection_test.cpp - the map's multiple selection and batch edits (selection.h): toggling, box pick, pruning,
// resolving refs to sticks, the batch move plan and the labels
#include "../src/selection.h"
#include <cstdio>
static int g_fail = 0;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("   FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); g_fail++; } } while (0)
using namespace selection;

static stake::Design Make() {
    stake::Design d;
    stake::Feature red; red.name = "Red road"; red.area = 0;
    red.pts = {{0, 0, 10, 1, 11, 0, -1, 0}, {1, 0, 11, 2, 12, 0, -1, 1}, {2, 0, 12, 3, 13, 0, -1, 2}, {3, 0, 12, 4, 14, 0, -1, 3}};
    stake::Feature blue; blue.name = "Blue pad"; blue.area = 1; blue.pad = true;
    blue.pts = {{10, 10, 5, 1, 11, 0, -1, 0}, {11, 10, 5, 2, 12, 0, -1, 1}};   // the same ids as red's: ids are per colour
    stake::Feature file; file.name = "from a file"; file.area = -1;          // not a game stick
    file.pts = {{0.5, 0, 9, 1, 0, 0, -1, -1}};
    d.f = {red, blue, file};
    return d;
}

static void CheckLargeSelection(size_t count) {
    stake::Design d;
    const int areas[] = {0, 7, 64, 1000000};
    std::vector<StickRef> designOrder;
    for (int area : areas) {
        auto& ft = d.f.emplace_back();
        ft.area = area;
        if (area >= 8) ft.elementId = uint32_t(area + 1);
        for (uint32_t id = 1; id <= count / 4; ++id) {
            ft.pts.push_back({double(id), 0, double(area), int(id), id, 0, -1, int(id - 1)});
            designOrder.push_back({area, id});
        }
    }
    std::vector<StickRef> picked(designOrder.rbegin(), designOrder.rend());
    const Membership index(picked);
    size_t comparisons = 0, lookups = 0;
    // Two label passes with the entire selection visible. Count API lookups
    // separately from linear identity comparisons (hash bucket costs vary).
    for (int pass = 0; pass < 2; ++pass) for (const auto& ref : designOrder) {
        const auto linear = std::find_if(picked.begin(), picked.end(), [&](const StickRef& candidate) {
            ++comparisons;
            return candidate == ref;
        });
        ++lookups;
        CHECK(linear != picked.end() && index.contains(ref));
    }
    CHECK(comparisons == count * (count + 1) && lookups == 2 * count);
    printf("selection %zu: %zu linear comparisons, %zu indexed lookups + %zu inserts\n",
           count, comparisons, lookups, picked.size());

    const auto reverseOrder = picked;
    picked.insert(picked.begin(), {{64, UINT32_MAX}, {2, 1}});
    const auto found = Resolve(d, picked);
    CHECK(found.size() == count);
    for (size_t i = 0; i < found.size(); ++i) {
        CHECK(found[i].ref == designOrder[i] && found[i].stake == i);
        CHECK(found[i].idx == int(designOrder[i].id - 1));
    }
    CHECK(!found.empty() && FirstPicked(found, picked) == &found.back());
    CHECK(Prune(picked, d) == 2 && picked == reverseOrder);

    slots::Mask locked; locked.Set(7); locked.Set(64);
    std::vector<StickRef> box = {{1000000, 1}};
    CHECK(Pick(d, 0, -1, double(count), 1, &box, locked) == count / 2 - 1);
    std::vector<StickRef> expected = {{1000000, 1}};
    for (const auto& ref : designOrder)
        if (!locked.Has(ref.area) && ref != expected.front()) expected.push_back(ref);
    CHECK(box == expected);
}

int main() {
    const stake::Design d = Make();
    const std::vector<StickRef> empty;
    CHECK(!Membership(empty).contains({0,0}));
    for (size_t n : {2u, 4u, 5u}) {
        std::vector<StickRef> refs{{0,11}, {1,11}, {1,12}, {0,13}, {0,14}};
        refs.resize(n);
        {
            const Membership membership(refs);
            for (int area : {0,1,42}) for (uint32_t id = 11; id <= 15; ++id)
                CHECK(membership.contains({area,id}) == Has(refs, {area,id}));
        }
        refs.front() = {4,11};
        CHECK(Prune(refs,d) == 1 && refs.size() == n - 1 && refs.front() == StickRef{1,11});
    }
    {   // refs: (area, id) is the identity, the same id in another colour is another stick
        StickRef a{0, 11}, b{1, 11}, none;
        CHECK(a.Ok() && b.Ok() && !none.Ok() && !(a == b) && a == StickRef{0, 11} && a != b);
        CHECK(!StickRef{0, 0}.Ok() && !StickRef{-1, 1}.Ok() && StickRef{8, 1}.Ok());
        std::vector<StickRef> v;
        CHECK(Toggle(v, a) && v.size() == 1);
        CHECK(Toggle(v, b) && v.size() == 2);
        CHECK(!Toggle(v, a) && v.size() == 1 && v[0] == b);             // out again
        CHECK(!Toggle(v, none) && v.size() == 1);
        Add(v, b); Add(v, a); CHECK(v.size() == 2);
    }
    {   // Coincident points in sparse project slots remain individually selectable.
        stake::Design many;
        for (int area : {0, 8, 32, 64, 1000000}) {
            auto& f = many.f.emplace_back();
            f.area = area; f.elementId = uint32_t(area + 1);
            f.pts = {{0, 0, 1, 1, f.elementId}};
        }
        StickRef ref;
        CHECK(RefAt(many, 3, &ref) && ref == StickRef{64, 65});
        slots::Mask hidden; hidden.Set(64);
        std::vector<StickRef> picked;
        CHECK(Pick(many, -1, -1, 1, 1, &picked, hidden | 1u) == 3);
        const auto found = Resolve(many, picked);
        const auto mask = Colours(found);
        CHECK(mask.Has(8) && mask.Has(32) && mask.Has(1000000) && !mask.Has(0) && !mask.Has(64));
        CHECK(Name(many, found) == "3 points (R09, R33, R1000001)");
        many.f.back().elementId = 0; // an out-of-range native colour remains invalid
        CHECK(!RefAt(many, 4, &ref) && Prune(picked, many) == 1);
    }
    {   // box pick: game sticks only, corners either way round, locked colours skipped
        std::vector<StickRef> v;
        CHECK(Pick(d, -0.5, -1, 2.5, 1, &v) == 3 && v.size() == 3);     // red 11, 12, 13 (the file stick has no id)
        CHECK(Has(v, {0, 11}) && Has(v, {0, 13}) && !Has(v, {0, 14}));
        v.clear(); CHECK(Pick(d, 2.5, 1, -0.5, -1, &v) == 3);           // corners swapped
        CHECK(Pick(d, -1, -1, 20, 20, &v) == 3 && v.size() == 6);       // adds only the new ones: red 14, blue 11, 12
        v.clear(); CHECK(Pick(d, -1, -1, 20, 20, &v, 1u << 1) == 4 && !Has(v, {1, 11}));   // blue locked
        v.clear(); CHECK(Pick(d, 100, 100, 101, 101, &v) == 0 && v.empty());
    }
    {   // resolve: Design order, with the game's index; refs that are gone drop out; prune
        std::vector<StickRef> v = {{1, 12}, {0, 12}, {0, 99}, {3, 5}};
        const auto f = Resolve(d, v);
        CHECK(f.size() == 2 && f[0].ref == StickRef{0, 12} && f[0].stake == 1 && f[0].idx == 1 && f[1].ref == StickRef{1, 12} && f[1].stake == 5);
        CHECK(Colours(f) == 3u);
        CHECK(Prune(v, d) == 2 && v.size() == 2 && v[0] == StickRef{1, 12} && v[1] == StickRef{0, 12});
        CHECK(Prune(v, d) == 0);
        StickRef r; CHECK(RefAt(d, 4, &r) && r == StickRef{1, 11}); CHECK(!RefAt(d, 6, &r)); CHECK(!RefAt(d, 99, &r));
    }
    {   // the batch move plan: refused when a stick would land within the gap of a stick outside the batch
        const auto f = Resolve(d, {{0, 11}, {0, 12}, {0, 13}});
        std::vector<gap::Pt> others = {{3, 0}, {10, 10}};               // red 14 and blue 11 stay
        auto p = PlanMove(f, 0, 5, others, 0.5);                         // 5 m north: clear
        CHECK(p.ok && p.order.size() == 3);
        p = PlanMove(f, 1, 0, others, 0.5);                              // red 13 would land on (3, 0): on red 14
        CHECK(!p.ok && p.bad == 2 && p.nearest == 0 && p.dist < 0.5);
        p = PlanMove(f, 0.8, 0, others, 0.5);                            // 13 -> (2.8, 0): 0.2 m from (3, 0)
        CHECK(!p.ok && p.bad == 2);
        p = PlanMove(f, 0.2, 0, {{2.1, 0.7}}, 0.5);                      // nobody within the gap
        CHECK(p.ok);
        // the batch's own sticks do not count: a 1 m shift east puts 11 where 12 was, which is fine (12 moves too)
        p = PlanMove(f, 1, 0, {{10, 10}}, 0.5);
        CHECK(p.ok && p.order[0] == 2 && p.order[1] == 1 && p.order[2] == 0);   // leading (east-most) first
        p = PlanMove(f, -1, 0, {{10, 10}}, 0.5);
        CHECK(p.ok && p.order[0] == 0 && p.order[2] == 2);                        // moving west: the west-most first
        p = PlanMove(f, 0, 3, {}, 0.5);
        CHECK(p.ok && p.order.size() == 3);                              // moving north: ties keep the batch order
        CHECK(PlanMove({}, 1, 1, others, 0.5).ok);
    }
    {   // the order never lets a stick land next to one that has not moved yet
        std::vector<Found> line;
        for (int i = 0; i < 6; i++) line.push_back({{0, uint32_t(i + 1)}, 0, size_t(i), size_t(i), i, 0.6 * i, 0.0, 10});
        const double dx = 0.3, dz = 0.2;
        const auto p = PlanMove(line, dx, dz, {}, 0.5);
        CHECK(p.ok);
        std::vector<gap::Pt> now; for (auto& s : line) now.push_back({s.x, s.z});
        bool clean = true;
        for (size_t k = 0; k < p.order.size(); k++) {
            const size_t m = p.order[k];
            std::vector<gap::Pt> others;
            for (size_t j = 0; j < now.size(); j++) if (j != m) others.push_back(now[j]);
            if (gap::TooClose(others, 0.5, now[m].x + dx, now[m].z + dz) >= 0) clean = false;
            now[m] = {now[m].x + dx, now[m].z + dz};
        }
        CHECK(clean);                                                    // one by one, as the game's pokes happen
    }
    {   // levelling and the names
        const auto f = Resolve(d, {{0, 12}, {0, 11}, {1, 11}});
        CHECK(f.size() == 3 && LevelHeight(f) == 10 && LevelHeight(f, Level::ToFirst) == 10);   // Design order: red 11 first
        CHECK(std::fabs(LevelHeight(f, Level::ToMean) - (10 + 11 + 5) / 3.0) < 1e-9);
        CHECK(LevelHeight({}) == 0);
        CHECK(Name(d, f) == "3 sticks (Red, Blue)");
        CHECK(Name(d, Resolve(d, {{0, 13}})) == "Red 3");
        CHECK(Name(d, {}) == "nothing selected");
        auto project = d;
        for (auto& ft : project.f) { ft.elementId = 11 + ft.area; ft.pad = ft.area == 1; }
        CHECK(Name(project, f) == "3 points (R11, P12)");
        CHECK(Name(project, Resolve(project, {{0, 13}})) == "R11.3");
    }
    {   // Explicit selection order determines the reference, not Resolve's design order.
        std::vector<StickRef> selected;
        CHECK(Toggle(selected, {1, 11}) && Toggle(selected, {0, 12}) && Toggle(selected, {0, 11}));
        auto found = Resolve(d, selected);
        CHECK(found.size() == 3 && found.front().ref == StickRef{0, 11});
        auto first = FirstPicked(found, selected);
        CHECK(first && first->ref == StickRef{1, 11} && first->y == 5); // same ID in another colour is distinct
        CHECK(!Toggle(selected, {1, 11})); // removing the first makes the next pick the reference
        found = Resolve(d, selected);
        first = FirstPicked(found, selected);
        CHECK(first && first->ref == StickRef{0, 12} && first->y == 11);
        CHECK(Toggle(selected, {1, 11})); // re-adding it appends, it does not regain priority
        found = Resolve(d, selected);
        first = FirstPicked(found, selected);
        CHECK(first && first->ref == StickRef{0, 12});
    }
    {   // Stale and filtered references cannot supply the height; prune preserves survivor order.
        std::vector<StickRef> selected = {{7, 123}, {1, 12}, {0, 13}, {0, 11}};
        auto found = Resolve(d, selected);
        auto first = FirstPicked(found, selected);
        CHECK(first && first->ref == StickRef{1, 12} && first->y == 5);
        found.erase(std::remove_if(found.begin(), found.end(), [](const Found& f) { return f.ref.area == 1; }), found.end());
        first = FirstPicked(found, selected); // simulated hidden/locked filter
        CHECK(first && first->ref == StickRef{0, 13} && first->y == 12);
        CHECK(Prune(selected, d) == 1 && selected.front() == StickRef{1, 12});
        auto changed = d;
        std::swap(changed.f[0], changed.f[1]); // design refresh reordered features
        changed.f[0].pts[1].y = 6;             // re-resolve the selected identity's current height
        found = Resolve(changed, selected);
        first = FirstPicked(found, selected);
        CHECK(first && first->ref == StickRef{1, 12} && first->y == 6);
        std::swap(changed.f[0], changed.f[1]);
        changed.f[1].pts.clear(); // deleted after picking
        CHECK(Prune(selected, changed) == 1 && selected.front() == StickRef{0, 13});
        found = Resolve(changed, selected);
        first = FirstPicked(found, selected);
        CHECK(first && first->ref == StickRef{0, 13} && first->y == 12);
        CHECK(FirstPicked(found, {{7, 123}}) == nullptr && FirstPicked({}, selected) == nullptr);
    }
    {   // Box picking has deterministic design order; mixed picks keep their existing reference.
        std::vector<StickRef> box;
        CHECK(Pick(d, -1, -1, 20, 20, &box, 1u << 1) == 4); // hidden/locked blue excluded
        auto found = Resolve(d, box);
        auto first = FirstPicked(found, box);
        CHECK(first && first->ref == StickRef{0, 11} && first->y == 10);
        std::vector<StickRef> mixed = {{1, 12}};
        for (const auto& ref : box) Add(mixed, ref);
        found = Resolve(d, mixed);
        first = FirstPicked(found, mixed);
        CHECK(first && first->ref == StickRef{1, 12} && first->y == 5);
        CHECK(found.front().ref == StickRef{0, 11}); // other callers still get design order
        auto project = d;
        project.f[1].area = 32; project.f[1].elementId = 33;
        found = Resolve(project, {{32, 12}, {0, 11}});
        first = FirstPicked(found, {{32, 12}, {0, 11}});
        CHECK(first && first->ref == StickRef{32, 12} && first->y == 5);
    }
    {   // Nearest: a repeat press walks the points stacked at the nearest place, skipping hidden slots.
        const size_t none = size_t(-1);
        auto s = d;                                       // red 0..3, blue 4..5, file (area -1) 6
        s.f[1].pts[0].x = 3; s.f[1].pts[0].z = 0;         // blue's first point on red's last, at another height
        s.f[2].pts[0].x = 3.02; s.f[2].pts[0].z = 0;      // and one a hair away
        s.f.push_back({"GreenRoad", false, {{3.02, 0, 5, 1, 30}}, 3}); // green point at index 7 (x=3.02, z=0, y=5)
        CHECK(Nearest(s, 2.9, 0, none) == 3);
        CHECK(Nearest(s, 2.9, 0, 3) == 4);
        CHECK(Nearest(s, 2.9, 0, 4) == 6);
        CHECK(Nearest(s, 2.9, 0, 6) == 7);
        CHECK(Nearest(s, 2.9, 0, 7) == 3);
        slots::Mask hideBlue; hideBlue.Set(1);
        CHECK(Nearest(s, 2.9, 0, 3, hideBlue) == 6);      // skips hidden blue slot
        CHECK(Nearest(s, 3.5, 0, 7) == 3);                // whichever of the stack is closest, the cycle holds
        CHECK(Nearest(s, 2.9, 0, 0) == 3);                // selected elsewhere: the nearest first
        CHECK(Nearest(s, 0.1, 0, 4) == 0);                // driven away from the stack
        CHECK(Nearest(s, 0.1, 0, 0) == 0);                // a lone point stays selected
        CHECK(Nearest(s, 2.9, 0, 99) == 3);               // a stale index
        CHECK(Nearest(stake::Design{}, 0, 0, none) == none);
    }
    CheckLargeSelection(256);
    CheckLargeSelection(2048);
    printf(g_fail ? "selection_test: %d FAILED\n" : "selection_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
