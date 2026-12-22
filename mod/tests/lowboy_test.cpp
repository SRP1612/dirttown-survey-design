#include "../src/lowboy.h"
#include <cstdio>

static int fails;
#define CHECK(test) do { if (!(test)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #test); } } while (0)
using namespace lowboy;

int main() {
    CHECK(std::fabs(length - 24.29) < 1e-6);
    CHECK(Simulate({}, false).samples.empty());
    std::vector<stake::P> path{{0,0}, {0,0}, {1000,0}};
    Hit h;
    Nearest(h, {500,7}, path, false, 6);
    CHECK(!h.road);
    Nearest(h, {500,2}, path, false, 6);
    for (bool flip : {false, true}) {
        auto t = Simulate(h, flip);
        auto p = t.samples[t.here].pose;
        CHECK(t.samples.size() <= 1055 && t.offset < 1e-8);
        CHECK(std::fabs(p.front.x - 500) < 1e-8 && std::fabs(p.front.z) < 1e-8);
        CHECK(std::fabs(p.Group().x - (500 + (flip ? 1 : -1) * (wheelbase - fifth + draw))) < 1e-6);
        CHECK(std::fabs(p.Angle()) < 1e-8);
    }
    // A steady circle has three concentric axle paths. Compare the numerical
    // solution with the closed form and cross the seam in either direction.
    for (double r : {20., 35.}) {
        path.clear();
        for (int i = 0; i < 800; ++i) {
            const Point q = Unit(2 * turn::kPi * i / 800) * r;
            path.push_back({q.x, q.z});
        }
        path.push_back(path.front());
        h = {};
        Nearest(h, {r,0}, path, true, 6);
        for (bool flip : {false,true}) {
            const auto t = Simulate(h, flip);
            const auto p = t.samples[t.here].pose;
            const double theory = std::sqrt(r*r - wheelbase*wheelbase + fifth*fifth - draw*draw);
            printf("R %.0f flip %d: axle offset %.3f m, analytic %.3f m, angle %.2f deg\n",
                   r, int(flip), t.offset, r-theory, p.Angle()*180/turn::kPi);
            CHECK(std::fabs(p.Group().Len() - theory) < 0.05);
            CHECK(std::fabs(t.offset - (r-theory)) < 0.05);
            CHECK((flip ? -1 : 1)*p.Angle() > 0.3);
            CHECK(!t.samples[t.here].overLock && !t.samples[t.here].folded);
            CHECK((p.front - h.at).Len() < 1e-6);
            CHECK(std::fabs((p.Group() - p.Pin()).Len() - draw) < 1e-8);
        }
    }
    path = {{0,0}, {20,0}, {20,15}, {60,15}};
    h = {};
    Nearest(h, {20,14}, path, false, 6);
    const auto t = Simulate(h, false);
    CHECK(t.samples[t.here].pose.Angle() > 0.1);
    CHECK(t.samples.back().pose.Angle() < 0); // changes sign through the second bend
    CHECK(std::any_of(t.samples.begin(), t.samples.end(), [](const Sample& s){ return s.overLock; }));
    CHECK(t.offset > 0.5);
    h = {};
    Nearest(h, {0,0}, path, false, 6);
    CHECK(Simulate(h, false).here == 0);
    CHECK(Simulate(h, true).here > 0);
    printf("Lowboy: %d failed\n", fails);
    return fails != 0;
}
