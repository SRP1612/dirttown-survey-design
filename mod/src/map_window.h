#pragma once
// The map window's place on screen, kept between sessions in <output folder>\map_window.txt (map-window-v1):
//   window <x> <y> <w> <h>     screen pixels, the window as last placed by hand (not full screen)
//   full <0|1>                 full screen when the map was last shut
//   legend <0|1>               the colour legend folded away (1) or open (0)
//   satellite <0|1>            Layers > Satellite
//   bank <w> <h>               screen pixels, the superelevation diagram size when resized by hand
// No ImGui and no file I/O in here: the mod reads and writes the file, the map applies Fit() to a different display.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>

namespace map_window {

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool Ok() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(w) && std::isfinite(h) && w > 0 && h > 0; }
    bool operator==(const Rect& o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
    bool operator!=(const Rect& o) const { return !(*this == o); }
};

struct State {
    Rect win;                                            // !Ok(): never placed (the map picks its first place itself)
    bool full = false;
    bool legendFolded = false;
    bool satellite = false;
    float bankW = 0, bankH = 0;                          // > 0: custom superelevation diagram size (0 = default)
    bool operator==(const State& o) const { return win == o.win && full == o.full && legendFolded == o.legendFolded && satellite == o.satellite && bankW == o.bankW && bankH == o.bankH; }
    bool operator!=(const State& o) const { return !(*this == o); }
};

inline std::string Serialize(const State& s) {
    char buf[160];
    std::string out = "map-window-v1\n";
    if (s.win.Ok()) { snprintf(buf, sizeof buf, "window %.0f %.0f %.0f %.0f\n", s.win.x, s.win.y, s.win.w, s.win.h); out += buf; }
    out += s.full ? "full 1\n" : "full 0\n";
    out += s.legendFolded ? "legend 1\n" : "legend 0\n";
    out += s.satellite ? "satellite 1\n" : "satellite 0\n";
    if (std::isfinite(s.bankW) && std::isfinite(s.bankH) && s.bankW > 0 && s.bankH > 0) {
        snprintf(buf, sizeof buf, "bank %.0f %.0f\n", s.bankW, s.bankH); out += buf;
    }
    return out;
}

// unknown lines are skipped; a wrong header or a bad window line leaves those parts at their defaults
inline State Parse(const std::string& text) {
    State s;
    std::istringstream in(text); std::string line;
    if (!std::getline(in, line)) return s;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != "map-window-v1") return s;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream ls(line); std::string key; ls >> key;
        if (key == "window") {
            Rect r; if (ls >> r.x >> r.y >> r.w >> r.h && r.Ok()) s.win = r;
        } else if (key == "full" || key == "legend" || key == "satellite") {
            int v = 0; if (!(ls >> v) || (v != 0 && v != 1)) continue;
            (key == "full" ? s.full : key == "legend" ? s.legendFolded : s.satellite) = v == 1;
        } else if (key == "bank") {
            float w = 0, h = 0;
            if (ls >> w >> h && std::isfinite(w) && std::isfinite(h) && w > 0 && h > 0) { s.bankW = w; s.bankH = h; }
        }
    }
    return s;
}

// a saved place on this display: no bigger than the display, no smaller than the minimum, wholly on screen
// (a window saved on a bigger monitor, or at another resolution, comes back whole and inside)
inline Rect Fit(Rect r, float dw, float dh, float minW, float minH) {
    if (!r.Ok() || !(dw > 0) || !(dh > 0)) return Rect{};
    minW = std::min(minW, dw); minH = std::min(minH, dh);
    r.w = std::clamp(r.w, minW, dw); r.h = std::clamp(r.h, minH, dh);
    r.x = std::clamp(r.x, 0.0f, dw - r.w); r.y = std::clamp(r.y, 0.0f, dh - r.h);
    return r;
}

}  // namespace map_window
