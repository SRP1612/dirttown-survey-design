#include "../src/map_window.h"
#include <cstdio>
static int g_fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); g_fails++; } } while (0)
int main() {
    using map_window::Rect; using map_window::State;
    State s; s.win = {120, 80, 1000, 700}; s.full = true; s.legendFolded = true; s.satellite = true; s.bankW = 720; s.bankH = 310;
    CHECK(map_window::Parse(map_window::Serialize(s)) == s);
    State none;                                          // never placed: no window or bank line, defaults back
    CHECK(map_window::Serialize(none).find("\nwindow ") == std::string::npos);
    CHECK(map_window::Serialize(none).find("\nbank ") == std::string::npos);
    CHECK(map_window::Parse(map_window::Serialize(none)) == none);
    // CRLF, unknown keys, bad values skipped
    State p = map_window::Parse("map-window-v1\r\nwindow 10 20 800 600\r\nzoom 3\nfull 2\nlegend 1\nbank 640 280\n");
    CHECK(p.win == (Rect{10, 20, 800, 600}) && !p.full && p.legendFolded && p.bankW == 640 && p.bankH == 280);
    CHECK(!p.satellite);                                 // a file from before Satellite: off
    CHECK(map_window::Parse("map-window-v1\nsatellite 1\n").satellite && !map_window::Parse("map-window-v1\nsatellite 1\n").legendFolded);
    CHECK(!map_window::Parse("map-window-v1\nsatellite 5\n").satellite);
    CHECK(map_window::Parse("map-window-v1\nbank 0 200\n").bankW == 0);
    CHECK(map_window::Parse("map-window-v1\nbank nan 200\n").bankW == 0);
    CHECK(!map_window::Parse("map-window-v1\nwindow 10 20 0 600\n").win.Ok());       // zero width
    CHECK(!map_window::Parse("map-window-v1\nwindow 10 20 nan 600\n").win.Ok());
    CHECK(!map_window::Parse("map-window-v1\nwindow 10 20 800\n").win.Ok());         // short line
    CHECK(map_window::Parse("map-window-v2\nfull 1\n") == State{});                  // another version: ignored
    CHECK(map_window::Parse("") == State{});
    // Fit: on a smaller display the window shrinks and moves inside
    Rect f = map_window::Fit({2000, 1200, 1500, 1000}, 1280, 720, 520, 440);
    CHECK(f == (Rect{0, 0, 1280, 720}));
    f = map_window::Fit({1000, 600, 800, 500}, 1920, 1080, 520, 440);
    CHECK(f == (Rect{1000, 580, 800, 500}));                                          // pushed up to fit
    f = map_window::Fit({-50, -10, 300, 200}, 1920, 1080, 520, 440);
    CHECK(f == (Rect{0, 0, 520, 440}));                                               // grown to the minimum, on screen
    f = map_window::Fit({10, 10, 800, 600}, 400, 300, 520, 440);
    CHECK(f == (Rect{0, 0, 400, 300}));                                               // minimum bigger than the display
    CHECK(!map_window::Fit(Rect{}, 1920, 1080, 520, 440).Ok());
    printf("map_window: %s\n", g_fails ? "FAILED" : "all passed");
    return g_fails ? 1 : 0;
}
