// stakeout.h - a design for the survey_design mod: read it, step through its stakes, and give the design elevation
// (and so cut / fill) anywhere on it.
//
// Design files, the same ones dt_sticks.py reads:
//   LandXML (.xml) from Civil 3D's Export to LandXML: feature lines as <PlanFeature name="GreenPad"> with <Line> /
//     <Curve> (Start, End, Center; rot="cw") or <PntList3D>, coordinates "northing easting elevation";
//   PNEZD (.csv/.txt, no header): point,northing,easting,elevation,description - the description names the feature.
// A feature is a pad when its name says "pad" (or it closes on itself), else a road (a centreline chain).
// Game coordinates inside: x = easting - E0, z = -(northing - N0).
//
// Design surface (how the game builds it is not confirmed yet, see dev/ROADMAP.md):
//   pad:  the game's sticks: the convex hull of the sticks is the outline, and a Delaunay triangulation of all of
//         them (a stick inside lifts or drops the middle: a pyramid) is the top (ShapePad, dev/research/stick_functions.md).
//         A design file's ring: a fan of triangles from its first corner; outside, no pad.
//   road: the nearest point on the chain within roadHalf metres, its elevation interpolated along the chain.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include "delaunay.h"
#include "outline.h"
#include "padtrim.h"
#include "loop.h"
#include "roadpath.h"

namespace stake {

// fopen for a UTF-8 path (the mod's settings and folders are UTF-8; plain fopen reads the ANSI code page on Windows)
inline FILE* Open(const std::string& u8, const char* mode) {
#ifdef _WIN32
    std::wstring w; w.reserve(u8.size());
    for (size_t i = 0; i < u8.size();) {
        unsigned char c = (unsigned char)u8[i];
        unsigned cp, n;
        if (c < 0x80) { cp = c; n = 1; } else if ((c >> 5) == 6) { cp = c & 31; n = 2; } else if ((c >> 4) == 14) { cp = c & 15; n = 3; }
        else if ((c >> 3) == 30) { cp = c & 7; n = 4; } else return nullptr;
        if (i + n > u8.size()) return nullptr;
        for (unsigned k = 1; k < n; k++) { unsigned char d = (unsigned char)u8[i + k]; if ((d >> 6) != 2) return nullptr; cp = (cp << 6) | (d & 63); }
        if (cp >= 0x10000) { cp -= 0x10000; w += wchar_t(0xD800 + (cp >> 10)); w += wchar_t(0xDC00 + (cp & 0x3FF)); }
        else w += wchar_t(cp);
        i += n;
    }
    std::wstring m(mode, mode + strlen(mode));
    return _wfopen(w.c_str(), m.c_str());
#else
    return fopen(u8.c_str(), mode);
#endif
}

struct P { double x, z, y; int n = 0; uint32_t id = 0; double r = 0; double b = -1; int idx = -1; double grade = -1, gradeRadius = -1, projectedHalf = 0, projectedShift = 0; }; // n: the stick's number as shown (a road: 1..m along the road in link order; a pad: placing order), 0 = none; idx: its index in the game's (or the save's / share file's) area list, -1 = none: the one to edit the game's stick by, never n; r: a share file's bend radius, 0 = the default; b: its bend bank in %, -1 = not set (auto / the default)
// area: the game's colour 0-7 (live / save sticks). A shaped pad (ShapePad): pts = the hull ring (ring of them) then the
// sticks inside it, and tri = the triangles over all of them (indices into pts).
// A direction is always relative to increasing station. Store the physical
// plane against a stable point pair so reconnecting a reversed road is safe.
enum class FallMode { Automatic, Crown, Level, Left, Right };
struct Fall {
    FallMode mode = FallMode::Automatic;
    double pct = 0;
    bool operator==(const Fall&) const = default;
    Fall Reversed() const {
        return {mode==FallMode::Left ? FallMode::Right : mode==FallMode::Right ? FallMode::Left : mode,pct};
    }
};
using LegFalls = std::map<std::pair<uint32_t,uint32_t>,Fall>;
inline Fall LegFall(const LegFalls& falls,uint32_t from,uint32_t to) {
    auto it=falls.find(std::minmax(from,to));
    return it==falls.end() ? Fall{} : from<to ? it->second : it->second.Reversed();
}
inline void SetFall(LegFalls& falls,uint32_t from,uint32_t to,Fall fall) {
    if (fall.mode==FallMode::Automatic) falls.erase(std::minmax(from,to));
    else falls[std::minmax(from,to)]=from<to ? fall : fall.Reversed();
}
// How far into a road leg its width takes over from the neighbour's, m (bank.h FitTapers). Positive runs from the leg's
// start along increasing station, negative back from its end. Stored against the point pair like a crossfall, so the
// taper stays on the same ground when a road is reversed. No entry: the usual 2 m ease at each side of the point.
using LegTapers = std::map<std::pair<uint32_t,uint32_t>,double>;
inline constexpr double kMaxTaper = 1000;
inline bool ValidTaper(double m) { return std::isfinite(m) && std::fabs(m) <= kMaxTaper; }
inline double LegTaper(const LegTapers& tapers,uint32_t from,uint32_t to) {
    const auto it=tapers.find(std::minmax(from,to));
    return it==tapers.end() ? 0 : from<to ? it->second : -it->second;
}
inline void SetTaper(LegTapers& tapers,uint32_t from,uint32_t to,double metres) {
    if (metres==0) tapers.erase(std::minmax(from,to));
    else tapers[std::minmax(from,to)]=from<to ? metres : -metres;
}

inline constexpr uint32_t kCrewIds = 1u << 27;   // another player's shared elements start here (crew_points.h)

struct Feature {
    std::string name; bool pad = false; std::vector<P> pts; int area = -1;
    bool closed = false;                                  // a road the mod links as a loop (loop.h): last stick back to the first
    int chain = 0;                                        // 0-based chain index within area (roadpath.h); -1 = unlinked sticks
    uint32_t tieStartId = 0, tieEndId = 0;                // optional anchor stick id on another chain in the same colour
    bool capStart = false, capEnd = false;                // capped endpoint: auto-append skips it
    bool unlinked = false;                                // auto-snap disabled sticks (no legs drawn or graded)
    size_t ring = 0;                                      // 0: every point is on the outline. An S&D drawn pad (#57)
                                                          // keeps its outline count here: pts[ring..] are inside points
    std::vector<std::array<int, 3>> tri;
    std::vector<std::array<int, 3>> cut;                  // a pad's triangles `pad max edge m` left out (tri = the rest)
    double padEdgeLimit = 0;
    bool shapedPad = false; // ShapePad owns the surface, including an empty or fully trimmed mesh.
    bool drawnOutline = false;   // an S&D pad (#57): its points in order are the outline, concave allowed (outline.h)
    bool outlineCrossed = false; // ShapePad: the drawn outline crosses itself, so the hull was used instead
    bool strayInside = false;    // ShapePad: a drawn pad's inside point is outside or on its outline, so the hull was used
    padtrim::Surface trimmedTop;
    uint32_t elementId = 0; // Project identity. Zero on native stakes and legacy file designs.
    int displayColour = -1; // S&D palette index, or the original slot-based default.
    double crown = 0; // an S&D road's fall from the survey line to each edge, percent (bank.h LanesAt)
    LegFalls falls;
    LegTapers tapers; // an S&D road's own width transition lengths
    bool rough=false; // working stage, never a change to point heights
    std::string Code() const {
        if (!elementId) return {};
        char text[32];
        // Another player's shared element (crew_points.h) carries its owner's number above its own.
        const uint32_t owner = elementId / kCrewIds, own = elementId % kCrewIds;
        char who[12] = "";
        if (owner == 1) snprintf(who, sizeof who, "Host:");
        else if (owner) snprintf(who, sizeof who, "P%u:", owner - 1);
        snprintf(text, sizeof text, "%s%c%02u", who, pad ? 'P' : 'R', own);
        return text;
    }
};
// the points on a feature's outline (a pad's ring, a road's chain): pts[0 .. Ring)
inline size_t Ring(const Feature& f) { return f.ring && f.ring <= f.pts.size() ? f.ring : f.pts.size(); }

// the height of a triangle at (x, z), if (x, z) is in it
inline bool InTri(const P& a, const P& b, const P& c, double x, double z, double* y) {
    double den = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
    if (std::fabs(den) < 1e-9) return false;
    double l1 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / den;
    double l2 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / den, l3 = 1 - l1 - l2;
    if (l1 < -1e-6 || l2 < -1e-6 || l3 < -1e-6) return false;
    *y = l1 * a.y + l2 * b.y + l3 * c.y;
    return true;
}
// Distinguish an intentionally omitted triangle from ground outside the pad.
inline bool OnTrimmedFace(const Feature& f, double x, double z) {
    double height;
    for (const auto& t : f.cut)
        if (InTri(f.pts[t[0]],f.pts[t[1]],f.pts[t[2]],x,z,&height)) return true;
    return false;
}
// a pad's top at (x, z): its triangles, or a fan over its ring
inline bool PadTop(const Feature& ft, double x, double z, double* y, double* gx=nullptr, double* gz=nullptr) {
    if (!ft.trimmedTop.Empty()) return padtrim::InsideHeight(ft.trimmedTop, x, z, y, gx, gz);
    auto face = [&](const P& a, const P& b, const P& c) {
        if (!InTri(a,b,c,x,z,y)) return false;
        if (gx || gz) {
            const double det = (b.x-a.x)*(c.z-a.z)-(c.x-a.x)*(b.z-a.z);
            if (gx) *gx = ((b.y-a.y)*(c.z-a.z)-(c.y-a.y)*(b.z-a.z))/det;
            if (gz) *gz = ((c.y-a.y)*(b.x-a.x)-(b.y-a.y)*(c.x-a.x))/det;
        }
        return true;
    };
    if (!ft.tri.empty()) {
        for (auto& t : ft.tri) if (face(ft.pts[t[0]], ft.pts[t[1]], ft.pts[t[2]])) return true;
        return false;
    }
    if (ft.shapedPad) return false;
    const size_t n = Ring(ft);
    for (size_t i = 1; i + 1 < n; i++) if (face(ft.pts[0], ft.pts[i], ft.pts[i + 1])) return true;
    return false;
}

// The game's pad from its sticks: the convex hull as the outline (counter-clockwise in x, z, as the old angle sort),
// the sticks inside after it, and the Delaunay triangulation of all of them (tin::Delaunay, delaunay.h, the one path
// bake::PadTin uses too; a pad holds <= 256 sticks).
inline void ShapePad(Feature& ft) {
    const size_t drawnRing = ft.ring;                     // a drawn pad's outline count (0 = every point)
    ft.shapedPad = true;
    ft.ring = 0; ft.tri.clear(); ft.cut.clear();
    ft.trimmedTop = {};
    ft.outlineCrossed = ft.strayInside = false;
    const size_t n = ft.pts.size();
    if (n < 3) return;
    if (ft.drawnOutline) {                                // #57: the points as drawn are the outline, then the ones inside
        const size_t m = drawnRing >= 3 && drawnRing < n ? drawnRing : n;
        std::vector<double> X(n), Z(n);
        for (size_t i = 0; i < n; i++) { X[i] = ft.pts[i].x; Z[i] = ft.pts[i].z; }
        auto tri = outline::TriangulateInside(X, Z, m);
        if (!tri.empty()) { ft.ring = m; ft.tri = std::move(tri); return; }
        // the game's hull, said on the map: a crossing outline, or an inside point that left it
        if (m < n && !outline::Triangulate(std::vector<double>(X.begin(), X.begin() + std::ptrdiff_t(m)),
                                           std::vector<double>(Z.begin(), Z.begin() + std::ptrdiff_t(m))).empty())
            ft.strayInside = true;
        else ft.outlineCrossed = true;
    }
    std::vector<size_t> o(n);
    for (size_t i = 0; i < n; i++) o[i] = i;
    std::sort(o.begin(), o.end(), [&](size_t a, size_t b) { return ft.pts[a].x != ft.pts[b].x ? ft.pts[a].x < ft.pts[b].x : ft.pts[a].z < ft.pts[b].z; });
    auto cross = [&](size_t o_, size_t a, size_t b) {
        const P &O = ft.pts[o_], &A = ft.pts[a], &B = ft.pts[b];
        return (A.x - O.x) * (B.z - O.z) - (A.z - O.z) * (B.x - O.x);
    };
    std::vector<size_t> h(2 * n);                         // Andrew's monotone chain
    size_t k = 0;
    for (size_t i = 0; i < n; i++) { while (k >= 2 && cross(h[k - 2], h[k - 1], o[i]) <= 1e-9) k--; h[k++] = o[i]; }
    for (size_t i = n - 1, t = k + 1; i-- > 0;) { while (k >= t && cross(h[k - 2], h[k - 1], o[i]) <= 1e-9) k--; h[k++] = o[i]; }
    h.resize(k > 1 ? k - 1 : k);
    if (h.size() < 3) return;                             // all in a line: leave it as it was
    std::vector<double> X(n), Z(n);
    for (size_t i = 0; i < n; i++) { X[i] = ft.pts[i].x; Z[i] = ft.pts[i].z; }
    auto result = tin::Postprocess(tin::Delaunay(X, Z), X, Z);
    std::vector<bool> on(n, false);
    std::vector<size_t> order;
    std::vector<P> pts;
    for (size_t i : h) { on[i] = true; pts.push_back(ft.pts[i]); order.push_back(i); }
    for (size_t i = 0; i < n; i++) if (!on[i]) { pts.push_back(ft.pts[i]); order.push_back(i); }
    ft.pts.swap(pts); ft.ring = h.size();

    if (!result.oneLoop) return;
    std::vector<int> remap(n);
    for (size_t i = 0; i < n; i++) remap[order[i]] = int(i);
    ft.tri = std::move(result.tri);
    for (auto& t : ft.tri) for (int& i : t) i = remap[i];
}
struct Design {
    std::vector<Feature> f;
    std::string file, error;
    size_t Stakes() const { size_t n = 0; for (auto& x : f) n += x.pts.size(); return n; }
    bool At(size_t i, size_t* fi, size_t* pi) const {
        for (size_t k = 0; k < f.size(); k++) { if (i < f[k].pts.size()) { *fi = k; *pi = i; return true; } i -= f[k].pts.size(); }
        return false;
    }
};

inline std::string Lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

inline void Finish(Feature& ft, Design& d) {
    std::vector<P> c;
    for (auto& q : ft.pts) if (c.empty() || std::hypot(q.x - c.back().x, q.z - c.back().z) > 0.01) c.push_back(q);
    bool closed = c.size() > 2 && std::hypot(c.front().x - c.back().x, c.front().z - c.back().z) < 0.01;
    if (closed) c.pop_back();
    std::string n = Lower(ft.name);
    ft.pad = n.find("pad") != std::string::npos ? true : n.find("road") != std::string::npos ? false : closed;
    ft.pts = c;
    if (!ft.pts.empty()) d.f.push_back(ft);
}

inline bool Nez(const std::string& t, double e0, double n0, P* p) {
    double n, e, z; int k = sscanf(t.c_str(), "%lf %lf %lf", &n, &e, &z);
    if (k < 3 || !std::isfinite(n) || !std::isfinite(e) || !std::isfinite(z)) return false;
    *p = {e - e0, -(n - n0), z};
    return true;
}
// the text of <tag> or <tag attr="..."> between from and to
inline std::string Inner(const std::string& s, size_t from, size_t to, const char* tag) {
    std::string open = std::string("<") + tag, close = std::string("</") + tag + ">";
    size_t a = from;
    for (;;) {
        a = s.find(open, a); if (a == std::string::npos || a >= to) return "";
        char nc = a + open.size() < s.size() ? s[a + open.size()] : 0;
        if (nc == '>' || nc == ' ' || nc == '\t' || nc == '\r' || nc == '\n') break;
        a += open.size();
    }
    size_t gt = s.find('>', a); if (gt == std::string::npos || gt >= to || s[gt - 1] == '/') return "";
    a = gt + 1; size_t b = s.find(close, a); if (b == std::string::npos || b > to) return "";
    return s.substr(a, b - a);
}
inline std::string Attr(const std::string& s, size_t from, size_t to, const char* name) {
    std::string k = std::string(name) + "=\"";
    size_t a = s.find(k, from); if (a == std::string::npos || a >= to) return "";
    a += k.size(); size_t b = s.find('"', a); return b == std::string::npos ? "" : s.substr(a, b - a);
}

inline void ReadLandXml(const std::string& s, double e0, double n0, Design& d) {
    size_t pos = 0;
    while ((pos = s.find("<PlanFeature", pos)) != std::string::npos) {
        char nc = pos + 12 < s.size() ? s[pos + 12] : 0;   // not <PlanFeatures (the wrapper)
        if (nc != ' ' && nc != '>' && nc != '\t' && nc != '\r' && nc != '\n') { pos += 12; continue; }
        size_t tagEnd = s.find('>', pos);
        if (tagEnd == std::string::npos) break;
        if (s[tagEnd - 1] == '/') { pos = tagEnd + 1; continue; }   // <PlanFeature .../>: empty
        size_t end = s.find("</PlanFeature>", tagEnd);
        if (end == std::string::npos) break;
        Feature ft; ft.name = Attr(s, pos, tagEnd, "name");
        size_t i = tagEnd;
        while (i < end) {
            size_t l = s.find("<Line", i), c = s.find("<Curve", i), pl = s.find("<PntList3D", i);
            size_t nx = std::min({l, c, pl});
            if (nx == std::string::npos || nx >= end) break;
            if (nx == pl) {
                size_t b = s.find("</PntList3D>", pl), gt = s.find('>', pl);
                if (b == std::string::npos || b > end || gt == std::string::npos || gt > b) break;   // truncated file
                std::vector<double> v; const char* t = s.c_str() + gt + 1; char* e2;
                while (t < s.c_str() + b) { double x = strtod(t, &e2); if (e2 == t) break; v.push_back(x); t = e2; }
                for (size_t k = 0; k + 2 < v.size(); k += 3)
                    if (std::isfinite(v[k]) && std::isfinite(v[k + 1]) && std::isfinite(v[k + 2])) ft.pts.push_back({v[k + 1] - e0, -(v[k] - n0), v[k + 2]});
                i = b + 1; continue;
            }
            bool curve = nx == c;
            size_t close = s.find(curve ? "</Curve>" : "</Line>", nx); if (close == std::string::npos) break;
            P a, b, ctr;
            if (Nez(Inner(s, nx, close, "Start"), e0, n0, &a) && Nez(Inner(s, nx, close, "End"), e0, n0, &b)) {
                ft.pts.push_back(a);
                std::string cs = Inner(s, nx, close, "Center");
                if (curve && !cs.empty()) {
                    double cn = 0, ce = 0;
                    if (sscanf(cs.c_str(), "%lf %lf", &cn, &ce) != 2 || !std::isfinite(cn) || !std::isfinite(ce)) cs.clear();
                    ctr = {ce - e0, -(cn - n0), 0};
                }
                if (curve && !cs.empty()) {
                    // angles in plan (E, N): east = +x, north = -z
                    double r = std::hypot(a.x - ctr.x, a.z - ctr.z);
                    double t0 = std::atan2(-(a.z - ctr.z), a.x - ctr.x), t1 = std::atan2(-(b.z - ctr.z), b.x - ctr.x);
                    bool cw = Lower(Attr(s, nx, s.find('>', nx), "rot")) == "cw";
                    double dt = std::fmod(t1 - t0 + 4 * 3.14159265358979, 2 * 3.14159265358979);   // ccw sweep
                    if (cw) dt -= 2 * 3.14159265358979;
                    int k = std::max(1, int(std::min(std::fabs(dt) * r / 5, 1024.0)));   // a bogus huge radius cannot run away
                    for (int j = 1; j < k; j++) {
                        double f = double(j) / k, t = t0 + dt * f;
                        ft.pts.push_back({ctr.x + r * std::cos(t), ctr.z - r * std::sin(t), a.y + (b.y - a.y) * f});
                    }
                }
                ft.pts.push_back(b);
            }
            i = close + 1;
        }
        Finish(ft, d);
        pos = end + 1;
    }
}

inline void ReadPnezd(const std::string& s, double e0, double n0, Design& d) {
    struct Row { double p; P q; std::string desc; };
    std::vector<Row> rows;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t e = s.find('\n', pos); if (e == std::string::npos) e = s.size();
        std::string l = s.substr(pos, e - pos); pos = e + 1;
        if (l.size() >= 3 && (uint8_t)l[0] == 0xEF && (uint8_t)l[1] == 0xBB && (uint8_t)l[2] == 0xBF) l.erase(0, 3);   // UTF-8 BOM
        double p, n, ea, z; char desc[128] = "";
        if (sscanf(l.c_str(), " %lf , %lf , %lf , %lf , %127[^\r\n]", &p, &n, &ea, &z, desc) >= 4 &&
            std::isfinite(p) && std::isfinite(n) && std::isfinite(ea) && std::isfinite(z)) {
            std::string d2 = desc;
            while (!d2.empty() && (d2.back() == ' ' || d2.back() == '\t')) d2.pop_back();
            size_t f0 = d2.find_first_not_of(" \t"); d2 = f0 == std::string::npos ? "" : d2.substr(f0);
            rows.push_back({p, {ea - e0, -(n - n0), z}, d2});
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.p < b.p; });
    for (auto& r : rows) {
        Feature* ft = nullptr;
        for (auto& x : d.f) if (x.name == r.desc) ft = &x;
        if (!ft) { d.f.push_back({r.desc, false, {}}); ft = &d.f.back(); }
        ft->pts.push_back(r.q);
    }
    std::vector<Feature> all; all.swap(d.f);
    for (auto& ft : all) Finish(ft, d);
}

// "GreenPadInner" (the mod's export): the sticks inside GreenPad; join them and shape the pad as the game does
inline void JoinInner(Design& d) {
    for (size_t i = 0; i < d.f.size();) {
        const std::string& nm = d.f[i].name;
        size_t to = d.f.size();
        if (nm.size() > 5 && nm.compare(nm.size() - 5, 5, "Inner") == 0)
            for (size_t j = 0; j < d.f.size(); j++) if (j != i && d.f[j].pad && d.f[j].name == nm.substr(0, nm.size() - 5)) to = j;
        if (to == d.f.size()) { i++; continue; }
        Feature& pad = d.f[to];
        pad.pts.insert(pad.pts.end(), d.f[i].pts.begin(), d.f[i].pts.end());
        ShapePad(pad);
        d.f.erase(d.f.begin() + i);
    }
}

// Grade sticks straight from a save (DIGSAVE 39, game 0.2.0), as dt_sticks.py finds them: 8 area blocks
// {u8 mode 1 road / 0 pad, u32 next_id, u32 count, count x (f32 x, z, mark, base, i32 steps, u32 id)}, colours
// Red..Cyan in that order, the section followed by a u32 and then "DIGOVRLY". Pads come in placing order, so
// their corners are sorted around their middle to make a ring.
struct Stick { float x, z, mark, base; int32_t steps; uint32_t id; };   // 24 bytes, in the save and in memory
static_assert(sizeof(Stick) == 24, "stick record");
inline const char* const kStickCol[8] = {"Red", "Blue", "Yellow", "Green", "Black", "Purple", "Pink", "Cyan"};
inline bool StickOk(const Stick& s, uint32_t next) {
    return std::isfinite(s.x) && std::isfinite(s.z) && std::isfinite(s.mark) && std::fabs(s.x) < 1e5 && std::fabs(s.z) < 1e5 &&
           std::fabs(s.base + s.steps * 0.02f - s.mark) < 0.005f && s.id < next;
}
// one colour's sticks as a feature: a pad's numbered in the game's order (G1 = the first placed), its corners then
// sorted around its middle to make a ring; a road's numbered along the road (RoadOrder)
// The order the game links a road's sticks in (static RE of 5c25, dev/research/stick_functions.md section 2): not the
// order they were placed. Sorted by (x, z); start with the two sticks farthest apart; then again and again take the
// stick farthest from the path (by its nearest path stick) and insert it where it adds the least length (ties: the
// earliest place, the front first); finally run from smaller x to larger x.
// keep: stop and return nothing once the links leave the order given (either way round). Insertion never swaps
// sticks already on the path, so the first one out of order settles it.
inline std::vector<size_t> GameRoadOrder(const std::vector<P>& pts, bool keep = false) {
    const size_t n = pts.size();
    std::vector<size_t> perm(n);
    for (size_t i = 0; i < n; i++) perm[i] = i;
    std::sort(perm.begin(), perm.end(), [&](size_t a, size_t b) { return pts[a].x != pts[b].x ? pts[a].x < pts[b].x : pts[a].z < pts[b].z; });
    if (n < 3) return perm;
    auto d = [&](size_t a, size_t b) { return std::hypot(pts[perm[a]].x - pts[perm[b]].x, pts[perm[a]].z - pts[perm[b]].z); };
    size_t bi = 0, bj = 1; double best = -1;
    for (size_t i = 0; i < n; i++) for (size_t j = i + 1; j < n; j++) { double v = d(i, j); if (v > best) { best = v; bi = i; bj = j; } }
    std::vector<size_t> path = {bi, bj};
    std::vector<bool> in(n, false); in[bi] = in[bj] = true;
    // The preview also runs while the pointer moves. Only the newest insertion
    // can reduce a remaining point's nearest distance. Keep the original tie order.
    std::vector<double> nearest(n);
    for (size_t k = 0; k < n; k++) nearest[k] = d(k, bi);
    size_t newest = bj;
    for (size_t step = 2; step < n; step++) {
        size_t p = n; double farD = -1;
        for (size_t k = 0; k < n; k++) {
            if (in[k]) continue;
            nearest[k] = std::min(nearest[k], d(k, newest));
            if (nearest[k] > farD) { farD = nearest[k]; p = k; }
        }
        double cost = d(p, path.front()); size_t at = 0;                 // in front
        for (size_t k = 1; k < path.size(); k++) {
            double c = d(p, path[k - 1]) + d(p, path[k]) - d(path[k - 1], path[k]);
            if (c < cost) { cost = c; at = k; }
        }
        if (d(p, path.back()) < cost) at = path.size();                  // at the end
        if (keep) {
            const bool up = perm[path.front()] < perm[path.back()];
            if ((at > 0 && (perm[path[at - 1]] < perm[p]) != up) || (at < path.size() && (perm[p] < perm[path[at]]) != up)) return {};
        }
        path.insert(path.begin() + at, p); in[p] = true; newest = p;
    }
    if (pts[perm[path.front()]].x > pts[perm[path.back()]].x) std::reverse(path.begin(), path.end());
    for (auto& k : path) k = perm[k];
    return path;
}

// True when the game's road links visit the points in the order given, either way round.
inline bool GameKeepsOrder(const std::vector<P>& pts) {
    return pts.size() < 3 || !GameRoadOrder(pts, true).empty();
}

// a road's points into the game's link order, numbered 1..m along it (R1 = the start): the number, "N of M", start /
// end and TO PREV / TO NEXT all agree. idx stays the place in the game's list, the one edits go by.
inline void RoadOrder(Feature& ft) {
    std::vector<P> o; for (size_t k : GameRoadOrder(ft.pts)) o.push_back(ft.pts[k]);
    for (size_t k = 0; k < o.size(); k++) o[k].n = int(k + 1);
    ft.pts.swap(o);
}

// `pad max edge m` (padtrim.h): 0 = the game's whole pad. Set by the mod from the ini; applies to live sticks, save pads
// and ordinary S&D pads. Explicit baked strips keep their own mesh.
inline double g_padMaxEdge = 0;
inline std::vector<padtrim::V> PadVerts(const Feature& ft) {
    std::vector<padtrim::V> v; v.reserve(ft.pts.size());
    for (auto& q : ft.pts) v.push_back({q.x, q.z, q.y});
    return v;
}
// leave out a pad's triangles with an edge longer than maxEdge (kept in ft.cut); none kept: all stay
// A pad that follows its drawn outline (#57) is never trimmed: the outline is already the shape, and its triangles
// are as long as its legs.
inline bool FollowsOutline(const Feature& ft) { return ft.pad && ft.drawnOutline && !ft.outlineCrossed && !ft.strayInside; }
inline void TrimPad(Feature& ft, double maxEdge) {
    ft.padEdgeLimit = FollowsOutline(ft) ? 0 : maxEdge;
    ft.trimmedTop = {};
    ft.cut.clear();
    if (!ft.pad || ft.padEdgeLimit <= 0 || ft.tri.empty()) return;
    std::vector<std::array<int, 3>> keep, cut;
    padtrim::Split(PadVerts(ft), ft.tri, maxEdge, &keep, &cut);
    ft.tri.swap(keep); ft.cut.swap(cut);
    if (!ft.cut.empty()) ft.trimmedTop = padtrim::Make(PadVerts(ft), ft.tri);
}
// pad max edge m is on but shorter than every triangle, so padtrim keeps the whole pad (#57): the smallest limit that
// would trim anything (the shortest triangle's longest edge). 0 otherwise.
inline double TrimKeepsAll(const Feature& ft) {
    if (!ft.pad || ft.padEdgeLimit <= 0 || ft.tri.empty() || !ft.cut.empty()) return 0;
    const auto v = PadVerts(ft);
    double least = 1e300;
    for (auto& t : ft.tri) least = std::min(least, padtrim::MaxEdge(v, t));
    return least > ft.padEdgeLimit + 1e-9 ? least : 0;
}
inline bool InteriorPoint(const Feature& ft, size_t i) { return ft.pad && i >= Ring(ft) && i < ft.pts.size(); }
inline bool HasInteriorPadPoints(const Feature& ft) { return ft.pad && Ring(ft) < ft.pts.size(); }
inline bool Trimmed(const Feature& ft) { return ft.pad && !ft.cut.empty(); }
// a pad's outline as (i, j) legs: the hull ring, or a trimmed pad's kept triangles' outline; a road: its chain
inline std::vector<padtrim::Edge> Legs(const Feature& ft) {
    std::vector<padtrim::Edge> e;
    if (ft.unlinked) return e;
    if (Trimmed(ft)) { padtrim::Edges(ft.tri, &e, nullptr); return e; }
    const size_t n = ft.ring && ft.ring <= ft.pts.size() ? ft.ring : ft.pts.size(), legs = (ft.pad || ft.closed) && n > 2 ? n : (n ? n - 1 : 0);
    for (size_t i = 0; i < legs; i++) e.push_back({int(i), int((i + 1) % n)});
    return e;
}
// where a pad stick sits: 0 inside, 1 on the outline, 2 left out by pad max edge m (in no kept triangle)
inline int PadPlace(const Feature& ft, size_t i) {
    if (Trimmed(ft)) {
        bool used = false;
        for (auto& t : ft.tri) for (int k : t) if (size_t(k) == i) used = true;
        if (!used) return 2;
        for (auto& e : Legs(ft)) if (size_t(e.first) == i || size_t(e.second) == i) return 1;
        return 0;
    }
    return i < (ft.ring && ft.ring <= ft.pts.size() ? ft.ring : ft.pts.size()) ? 1 : 0;
}

// loopIds (may be null): the colour is a loop road (loop.h); its sticks go in that order (new ones slotted in), closed
// the points a feature exports: its LandXML line (a pad's outline or a loop road closed back to its first stick) and
// every stick once for the csv files (outline / chain, then a pad's inner sticks). #13: a loop's closing point is not
// a stick, so it is not in `every`
inline void ExportPoints(const Feature& ft, std::vector<P>* line, std::vector<P>* every) {
    const size_t rn = Ring(ft);
    line->assign(ft.pts.begin(), ft.pts.begin() + rn);
    every->assign(ft.pts.begin(), ft.pts.end());
    if ((ft.pad || ft.closed) && line->size() > 2) line->push_back(line->front());
}

inline void AddArea(Design& d, int colour, bool pad, const Stick* s, size_t n, const std::vector<uint32_t>* loopIds = nullptr,
                    const roadpath::ColourPath* roadPath = nullptr) {
    if (!n) return;
    if (!pad && roadPath && roadPath->manual) {
        std::vector<roadpath::Pt> rp; rp.reserve(n);
        for (size_t i = 0; i < n; i++) rp.push_back({s[i].x, s[i].z, s[i].id});
        const roadpath::Resolved res = roadpath::Resolve(rp, *roadPath);
        const bool multi = res.chains.size() > 1;
        for (size_t ci = 0; ci < res.chains.size(); ci++) {
            const auto& rc = res.chains[ci];
            Feature ft;
            ft.name = std::string(kStickCol[colour & 7]) + " road" + (multi ? " #" + std::to_string(ci + 1) : "");
            ft.pad = false; ft.area = colour & 7; ft.chain = int(ci);
            ft.closed = rc.closed && rc.indices.size() >= 3;
            ft.tieStartId = rc.tieStartId; ft.tieEndId = rc.tieEndId;
            ft.capStart = rc.capStart; ft.capEnd = rc.capEnd;
            ft.pts.reserve(rc.indices.size());
            for (size_t k = 0; k < rc.indices.size(); k++) {
                const size_t idx = rc.indices[k];
                P q{s[idx].x, s[idx].z, s[idx].mark};
                q.n = int(k + 1); q.idx = int(idx); q.id = s[idx].id;
                ft.pts.push_back(q);
            }
            d.f.push_back(std::move(ft));
        }
        if (!res.unlinked.empty()) {
            Feature ft;
            ft.name = std::string(kStickCol[colour & 7]) + " unlinked";
            ft.pad = false; ft.area = colour & 7; ft.chain = -1; ft.unlinked = true;
            ft.pts.reserve(res.unlinked.size());
            for (size_t k = 0; k < res.unlinked.size(); k++) {
                const size_t idx = res.unlinked[k];
                P q{s[idx].x, s[idx].z, s[idx].mark};
                q.n = int(k + 1); q.idx = int(idx); q.id = s[idx].id;
                ft.pts.push_back(q);
            }
            d.f.push_back(std::move(ft));
        }
        return;
    }
    Feature ft; ft.name = std::string(kStickCol[colour & 7]) + (pad ? " pad" : " road"); ft.pad = pad; ft.area = colour & 7;
    for (size_t i = 0; i < n; i++) { P q{s[i].x, s[i].z, s[i].mark}; q.n = int(i + 1); q.idx = int(i); q.id = s[i].id; ft.pts.push_back(q); }
    if (!pad && loopIds && ft.pts.size() >= 3) {              // a loop: the mod's order, numbered round it
        std::vector<loop::Pt> lp; for (auto& q : ft.pts) lp.push_back({q.x, q.z, q.id});
        std::vector<P> o; for (size_t k : loop::Order(lp, *loopIds)) o.push_back(ft.pts[k]);
        for (size_t k = 0; k < o.size(); k++) o[k].n = int(k + 1);
        ft.pts.swap(o); ft.closed = true;
    } else if (!pad && ft.pts.size() > 1) RoadOrder(ft);      // a road: in the game's link order, numbered along it (idx keeps the game's index)
    if (pad) { ShapePad(ft); TrimPad(ft, g_padMaxEdge); }     // the hull as its outline, the sticks inside as peaks; long triangles out
    d.f.push_back(ft);
}

// ShapePad reorders the hull. Match by the original slot (P::idx) and its x, z: the triangulation depends only on
// where the sticks are (tin::Delaunay inserts them sorted by x, z, as the game does), so a pad whose sticks have not
// moved keeps its shape and only the heights and IDs are refreshed.
inline void AddLiveArea(Design& next, const Design& previous, int colour, bool pad,
                        const Stick* sticks, size_t count, const std::vector<uint32_t>* loopIds = nullptr,
                        const roadpath::ColourPath* roadPath = nullptr) {
    if (!count) return;
    if (pad && previous.file == "the game (live)") {
        for (const Feature& old : previous.f) {
            if (old.area != colour || !old.shapedPad || old.padEdgeLimit != g_padMaxEdge || old.pts.size() != count) continue;
            const bool same = std::all_of(old.pts.begin(), old.pts.end(), [&](const P& point) {
                return size_t(point.idx) < count && point.x == sticks[point.idx].x && point.z == sticks[point.idx].z;
            });
            if (!same) break;
            next.f.push_back(old);
            for (P& point : next.f.back().pts) {
                point.y = sticks[point.idx].mark;
                point.id = sticks[point.idx].id;
            }
            return;
        }
    }
    AddArea(next, colour, pad, sticks, count, loopIds, roadPath);
}

inline Design LoadSticks(const std::string& path) {
    Design d; d.file = path;
    FILE* f = Open(path, "rb");
    if (!f) { d.error = "cannot open the save"; return d; }
    std::vector<uint8_t> b; uint8_t buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + n);
    fclose(f);
    auto u32 = [&](size_t o) { uint32_t v; memcpy(&v, &b[o], 4); return v; };
    for (size_t start = 20; start + 72 < b.size(); start++) {
        if (b[start] > 1) continue;
        size_t o = start; bool ok = true; Design t;
        for (int a = 0; a < 8 && ok; a++) {
            if (o + 9 > b.size()) { ok = false; break; }
            uint8_t mode = b[o]; uint32_t next = u32(o + 1), cnt = u32(o + 5);
            if (mode > 1 || cnt > 4096 || next > 1000000 || next < 1 || o + 9 + size_t(cnt) * 24 > b.size()) { ok = false; break; }
            o += 9;
            std::vector<Stick> st(cnt);
            if (cnt) memcpy(st.data(), &b[o], size_t(cnt) * 24);
            for (auto& x : st) if (!StickOk(x, next)) { ok = false; break; }
            o += size_t(cnt) * 24;
            if (ok) AddArea(t, a, mode == 0, st.data(), st.size());
        }
        if (!ok || o + 12 > b.size() || memcmp(&b[o + 4], "DIGOVRLY", 8) != 0) continue;
        d.f = std::move(t.f);
        if (d.f.empty()) d.error = "no grade sticks in this save";
        return d;
    }
    d.error = "no stick section found in the save";
    return d;
}

// ------------------------------------------------------------------ share files (.dtdesign)
// A design one player exports (Ctrl+E) and another imports onto the same site: the game's sticks in game coordinates,
// plain UTF-8 text so it can be posted anywhere:
//   # Survey and Design design v1
//   site Red Hill
//   exported 2026-12-13 14:02
//   mod 0.5.0
//   # colour,mode,x,z,y[,ground[,radius]] (game coordinates: x east, z south, y height)
//   green,pad,10.0000,-20.0000,5.2400
//   black,road,40.0000,-20.0000,6.1000,,25
// The plain .sticks.csv of the export (colour,mode,x,z,elev,radius,bank with a header row) reads the same way; its
// header names the columns. radius: a road bend's chosen radius in metres, empty for the default. A file with a radius
// is written as v2, so a mod from before radii says "update the mod" instead of refusing the row. bank: a bend's bank
// in % the player set (0 = set level), empty when not set (auto from the design speed, or the default); a file with
// a bank is v3 (an 8th column, which a v2 reader would refuse as a bad row).
// g: the ground under the stick when it was exported (the original ground where captured), NaN if unknown; with
// the map's terrain grid (cells, origin, cell size) it lets an import tell the same terrain from another map
struct ShareStick { int colour = 0; bool road = false; double x = 0, z = 0, y = 0, g = std::numeric_limits<double>::quiet_NaN(), r = 0, b = -1, grade = -1, gradeRadius = -1; };   // r: bend radius, 0 = the default; b: bend bank %, -1 = not set
struct ShareMap { long long w = 0, h = 0, ox = 0, oz = 0; double cell = 0; bool Known() const { return w > 0 && h > 0 && cell > 0; } };
struct ShareChain { int colour = 0; bool closed = false; int tieStart = -1, tieEnd = -1; bool capStart = false, capEnd = false; std::vector<int> idx; };
struct Share { int version = 0; std::string site, exported, mod, source, sourceHash; ShareMap map; std::vector<ShareStick> sticks; double padMaxEdge = -1; bool loop[8] = {}; bool manualPath[8] = {}; std::vector<ShareChain> chains; std::vector<int> unlinked[8]; };   // source: the map file (sites-relative), sourceHash: its FNV-1a 64; loop: closed road colours (sticks are in loop order); manualPath/chains/unlinked: roadpath.h topology (0-based per-colour stick indices)
inline const int kShareVersion = 3;                  // v2: the radius column; v3: the bank column

inline int ColourIndex(const std::string& name) {
    const std::string l = Lower(name);
    for (int k = 0; k < 8; k++) if (l == Lower(kStickCol[k])) return k;
    return -1;
}
inline std::string ShareText(const Share& s) {
    bool radii = false, banks = false; for (auto& k : s.sticks) { radii |= k.r > 0; banks |= k.b >= 0; }
    std::string o = "# Survey and Design design v" + std::string(banks ? "3" : radii ? "2" : "1") + "\n";
    if (!s.site.empty()) o += "site " + s.site + "\n";
    if (!s.exported.empty()) o += "exported " + s.exported + "\n";
    if (!s.mod.empty()) o += "mod " + s.mod + "\n";
    char b[160];
    if (s.map.Known()) { snprintf(b, sizeof b, "map %lld %lld %lld %lld %g\n", s.map.w, s.map.h, s.map.ox, s.map.oz, s.map.cell); o += b; }
    if (s.padMaxEdge >= 0) { snprintf(b, sizeof b, "pad_max_edge_m %.17g\n", s.padMaxEdge); o += b; }
    if (!s.source.empty()) o += "source " + (s.sourceHash.empty() ? std::string("-") : s.sourceHash) + " " + s.source + "\n";
    for (int a = 0; a < 8; a++) if (s.loop[a]) o += "loop " + Lower(kStickCol[a]) + "\n";
    for (int a = 0; a < 8; a++) if (s.manualPath[a]) o += "road_path " + Lower(kStickCol[a]) + "\n";
    for (const auto& ch : s.chains) {
        if (ch.colour < 0 || ch.colour > 7 || ch.idx.empty()) continue;
        o += "road_chain " + Lower(kStickCol[ch.colour]) + " " + std::to_string(ch.closed ? 1 : 0) + " " +
             std::to_string(ch.tieStart) + " " + std::to_string(ch.tieEnd) + " " +
             std::to_string(ch.capStart ? 1 : 0) + " " + std::to_string(ch.capEnd ? 1 : 0);
        for (int ix : ch.idx) o += " " + std::to_string(ix);
        o += "\n";
    }
    for (int a = 0; a < 8; a++) if (!s.unlinked[a].empty()) {
        o += "road_unlinked " + Lower(kStickCol[a]);
        for (int ix : s.unlinked[a]) o += " " + std::to_string(ix);
        o += "\n";
    }
    o += "# colour,mode,x,z,y[,ground[,radius[,bank]]] (game coordinates: x east, z south, y height; ground under the stick; bend radius; bend bank %)\n";
    for (auto& k : s.sticks) {
        snprintf(b, sizeof b, "%s,%s,%.4f,%.4f,%.4f", Lower(kStickCol[k.colour & 7]).c_str(), k.road ? "road" : "pad", k.x, k.z, k.y); o += b;
        const bool bk = k.b >= 0;
        if (std::isfinite(k.g) || k.r > 0 || bk) { if (std::isfinite(k.g)) { snprintf(b, sizeof b, ",%.3f", k.g); o += b; } else o += ","; }
        if (k.r > 0 || bk) { if (k.r > 0) { snprintf(b, sizeof b, ",%g", k.r); o += b; } else o += ","; }
        if (bk) { snprintf(b, sizeof b, ",%.17g", k.b); o += b; }
        // Optional key/value lines keep the v1-v3 CSV rows readable by older mods.
        if (k.road && (k.grade >= 0 || k.gradeRadius >= 0)) {
            snprintf(b, sizeof b, "\n%s %.17g", k.grade >= 0 ? "grade_length_m" : "grade_radius_m",
                     k.grade >= 0 ? k.grade : k.gradeRadius);
            o += b;
        }
        o += "\n";
    }
    return o;
}
// false with *err ("line 7: ...") on anything it cannot trust; nothing half-read is returned
inline bool ReadShare(const std::string& text, Share* out, std::string* err) {
    Share s; int mode[8] = {-1, -1, -1, -1, -1, -1, -1, -1}, gi = 5, ri = 6, bi = 7;   // the ground / radius / bank columns (a header names them)
    auto trim = [](std::string v) {
        size_t a = v.find_first_not_of(" \t\r"), b = v.find_last_not_of(" \t\r");
        return a == std::string::npos ? std::string() : v.substr(a, b - a + 1);
    };
    auto fail = [&](int line, const std::string& why) { if (err) *err = "line " + std::to_string(line) + ": " + why; return false; };
    size_t pos = 0; int line = 0;
    if (text.size() >= 3 && (uint8_t)text[0] == 0xEF && (uint8_t)text[1] == 0xBB && (uint8_t)text[2] == 0xBF) pos = 3;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos); if (e == std::string::npos) e = text.size();
        std::string l = trim(text.substr(pos, e - pos)); pos = e + 1; line++;
        if (l.empty()) continue;
        if (l[0] == '#') {
            int v = 0;
            if (sscanf(l.c_str(), "# Survey and Design design v%d", &v) == 1) {
                if (v > kShareVersion) return fail(line, "made by a newer version of the mod (design v" + std::to_string(v) + "); update the mod");
                s.version = v;
            }
            continue;
        }
        if (l.find(',') == std::string::npos) {               // "key value"; unknown keys are skipped (newer files)
            size_t sp = l.find_first_of(" \t");
            std::string k = Lower(l.substr(0, sp)), v = sp == std::string::npos ? "" : trim(l.substr(sp));
            if (k == "site") s.site = v; else if (k == "exported") s.exported = v; else if (k == "mod") s.mod = v;
            else if (k == "source") {                         // "source <hash or -> <map file>"
                const size_t q = v.find(' ');
                if (q != std::string::npos) { s.sourceHash = v.substr(0, q) == "-" ? "" : v.substr(0, q); s.source = trim(v.substr(q + 1)); }
            }
            else if (k == "pad_max_edge_m" || k == "grade_length_m" || k == "grade_radius_m") {
                char* end = nullptr;
                const double n = strtod(v.c_str(), &end);
                if (end == v.c_str() || *end || !std::isfinite(n) || n < 0) return fail(line, "invalid " + k);
                if (k == "pad_max_edge_m") {
                    if (s.padMaxEdge >= 0 || (n != 0 && n < 2) || n > 1000) return fail(line, "invalid or duplicate pad trim");
                    s.padMaxEdge = n;
                } else {
                    const bool length = k == "grade_length_m";
                    if (s.sticks.empty() || !s.sticks.back().road || n > (length ? 30 : 200))
                        return fail(line, "invalid road grade override");
                    auto& point = s.sticks.back();
                    if (point.grade >= 0 || point.gradeRadius >= 0) return fail(line, "duplicate grade override");
                    (length ? point.grade : point.gradeRadius) = n;
                }
            }
            else if (k == "map") {
                ShareMap m;
                if (sscanf(v.c_str(), "%lld %lld %lld %lld %lf", &m.w, &m.h, &m.ox, &m.oz, &m.cell) == 5 && m.Known() && m.w < 1000000 && m.h < 1000000) s.map = m;
            }
            else if (k == "loop") {
                const int c = ColourIndex(v);
                if (c < 0) return fail(line, "unknown loop colour \"" + v + "\"");
                s.loop[c] = true;
            }
            else if (k == "road_path") {
                const int c = ColourIndex(v);
                if (c >= 0) s.manualPath[c] = true;
            }
            else if (k == "road_chain") {
                std::istringstream ls(v);
                std::string col; int cl = 0, ts = -1, te = -1, cs = 0, ce = 0;
                if (ls >> col >> cl >> ts >> te >> cs >> ce) {
                    const int c = ColourIndex(col);
                    if (c >= 0) {
                        ShareChain ch; ch.colour = c; ch.closed = cl != 0; ch.tieStart = ts; ch.tieEnd = te;
                        ch.capStart = cs != 0; ch.capEnd = ce != 0;
                        int ix = 0; while (ls >> ix) if (ix >= 0) ch.idx.push_back(ix);
                        if (!ch.idx.empty()) { s.manualPath[c] = true; s.chains.push_back(std::move(ch)); }
                    }
                }
            }
            else if (k == "road_unlinked") {
                std::istringstream ls(v);
                std::string col;
                if (ls >> col) {
                    const int c = ColourIndex(col);
                    if (c >= 0) {
                        s.manualPath[c] = true;
                        int ix = 0; while (ls >> ix) if (ix >= 0) s.unlinked[c].push_back(ix);
                    }
                }
            }
            continue;
        }
        std::vector<std::string> f;
        for (size_t a = 0;;) { size_t c = l.find(',', a); f.push_back(trim(l.substr(a, c == std::string::npos ? std::string::npos : c - a))); if (c == std::string::npos) break; a = c + 1; }
        const std::string f0 = Lower(f[0]);
        if (f0 == "colour" || f0 == "color") {                // the .sticks.csv header
            gi = ri = bi = -1;
            for (size_t c = 5; c < f.size(); c++) { const std::string h = Lower(f[c]); if (h == "ground") gi = int(c); else if (h == "radius") ri = int(c); else if (h == "bank") bi = int(c); }
            continue;
        }
        if (f.size() < 5 || f.size() > 8) return fail(line, "expected colour,mode,x,z,y");
        ShareStick k;
        if ((k.colour = ColourIndex(f[0])) < 0) return fail(line, "unknown colour \"" + f[0] + "\"");
        const std::string m = Lower(f[1]);
        if (m != "pad" && m != "road") return fail(line, "mode must be pad or road");
        k.road = m == "road";
        double v[3];
        for (int i = 0; i < 3; i++) {
            const char* t = f[2 + i].c_str(); char* end = nullptr;
            v[i] = strtod(t, &end);
            if (!*t || end == t || *end || !std::isfinite(v[i])) return fail(line, "\"" + f[2 + i] + "\" is not a number");
        }
        k.x = v[0]; k.z = v[1]; k.y = v[2];
        auto opt = [&](int c, double lo, double hi) {         // an optional number: NaN when missing or odd
            if (c < 0 || size_t(c) >= f.size() || f[c].empty()) return std::numeric_limits<double>::quiet_NaN();
            const char* t = f[c].c_str(); char* end = nullptr; const double v = strtod(t, &end);
            return end != t && !*end && std::isfinite(v) && v > lo && v < hi ? v : std::numeric_limits<double>::quiet_NaN();
        };
        k.g = opt(gi, -1e4, 1e4);                             // the ground under it
        if (const double r = opt(ri, 0, 1e4); std::isfinite(r)) k.r = r;   // a bend's radius
        if (const double e = opt(bi, -1e-9, 100 + 1e-9); std::isfinite(e)) k.b = std::clamp(e, 0.0, 100.0);   // bank (%), 0 = level, 100 = 45 deg
        if (std::fabs(k.x) >= 1e5 || std::fabs(k.z) >= 1e5 || std::fabs(k.y) >= 1e4) return fail(line, "a stick far off the map");
        if (mode[k.colour] >= 0 && mode[k.colour] != int(k.road)) return fail(line, std::string(kStickCol[k.colour]) + " is both a pad and a road");
        mode[k.colour] = int(k.road);
        if (s.sticks.size() >= 8 * 4096) return fail(line, "too many sticks");
        s.sticks.push_back(k);
    }
    if (s.sticks.empty()) { if (err) *err = "no sticks in the file"; return false; }
    for (int a = 0; a < 8; a++) {
        if (!s.loop[a]) continue;
        if (mode[a] == 0) { if (err) *err = std::string(kStickCol[a]) + " is marked as a loop but is a pad"; return false; }
        if (mode[a] != 1) s.loop[a] = false;
    }
    *out = std::move(s);
    return true;
}

// A share file as a design file (the "design file" setting): one feature per colour, named "Green road" so an export
// gives it its colour back; roads in the game's link order, as an import would plant them; each bend's radius in P::r
inline Design ShareDesign(const Share& s) {
    Design d;
    for (int a = 0; a < 8; a++) {
        std::vector<P> all; bool isPad = false;
        for (auto& k : s.sticks) if (k.colour == a) { P q{k.x, k.z, k.y}; q.n = int(all.size() + 1); q.idx = int(all.size()); q.id = uint32_t(all.size() + 1); q.r = k.r; q.b = k.b; q.grade = k.grade; q.gradeRadius = k.gradeRadius; all.push_back(q); isPad = !k.road; }
        if (all.empty()) continue;
        if (!isPad && s.manualPath[a]) {
            std::vector<bool> used(all.size(), false);
            std::vector<ShareChain> chs;
            for (const auto& ch : s.chains) if (ch.colour == a) chs.push_back(ch);
            const bool multi = chs.size() > 1;
            int ci = 0;
            for (const auto& ch : chs) {
                Feature ft; ft.area = -1; ft.pad = false; ft.chain = ci;
                ft.name = std::string(kStickCol[a]) + " road" + (multi ? " #" + std::to_string(ci + 1) : "");
                ft.closed = ch.closed; ft.capStart = ch.capStart; ft.capEnd = ch.capEnd;
                ft.tieStartId = ch.tieStart >= 0 && size_t(ch.tieStart) < all.size() ? all[size_t(ch.tieStart)].id : 0;
                ft.tieEndId = ch.tieEnd >= 0 && size_t(ch.tieEnd) < all.size() ? all[size_t(ch.tieEnd)].id : 0;
                for (int ix : ch.idx) if (ix >= 0 && size_t(ix) < all.size() && !used[size_t(ix)]) {
                    P q = all[size_t(ix)]; q.n = int(ft.pts.size() + 1); ft.pts.push_back(q); used[size_t(ix)] = true;
                }
                if (ft.pts.size() < 3) ft.closed = false;
                if (!ft.pts.empty()) { d.f.push_back(std::move(ft)); ci++; }
            }
            if (!s.unlinked[a].empty()) {
                Feature ft; ft.area = -1; ft.pad = false; ft.chain = -1; ft.unlinked = true;
                ft.name = std::string(kStickCol[a]) + " unlinked";
                for (int ix : s.unlinked[a]) if (ix >= 0 && size_t(ix) < all.size() && !used[size_t(ix)]) {
                    P q = all[size_t(ix)]; q.n = int(ft.pts.size() + 1); ft.pts.push_back(q); used[size_t(ix)] = true;
                }
                if (!ft.pts.empty()) d.f.push_back(std::move(ft));
            }
            continue;
        }
        Feature ft; ft.area = -1; ft.pad = isPad; ft.pts = std::move(all);
        ft.name = std::string(kStickCol[a]) + (ft.pad ? " pad" : " road");
        if (!ft.pad && s.loop[a] && ft.pts.size() >= 3) ft.closed = true;
        else if (!ft.pad && ft.pts.size() > 1) RoadOrder(ft);
        if (ft.pad) { ShapePad(ft); TrimPad(ft, g_padMaxEdge); } // preview uses the player's local setting
        d.f.push_back(ft);
    }
    return d;
}
inline Design Load(const std::string& path, double e0, double n0) {
    Design d; d.file = path;
    FILE* f = Open(path, "rb");
    if (!f) { d.error = "cannot open the design file"; return d; }
    std::string s; char buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    fclose(f);
    Share sh; std::string err;
    if (s.find("<LandXML") != std::string::npos || s.find("<PlanFeature") != std::string::npos) ReadLandXml(s, e0, n0, d);
    else if (ReadShare(s, &sh, &err)) { Design t = ShareDesign(sh); d.f = std::move(t.f); }   // .dtdesign / .sticks.csv: game coordinates
    else if (s.find("Survey and Design design") != std::string::npos || Lower(s.substr(0, 16)).find("colour,") != std::string::npos) { d.error = err; return d; }
    else ReadPnezd(s, e0, n0, d);
    JoinInner(d);
    if (d.f.empty()) d.error = "no feature lines or points in the design file";
    return d;
}

// Is a share file's terrain the map you are on? Compares the map grid (when both are known) and the ground under up to
// 256 of its sticks with the ground here (ground(x, z, &y): false off the map). Names are not used: custom maps can
// share a name, and the same map can be loaded under another. kSame: the grid matches (or is unknown) and the ground
// agrees (median within 0.5 m); kOther: another grid, most sticks off this map, or the ground differs (median over
// 1.5 m); kUnsure: too little to go on (an old file without ground heights), or in between (a lot dug since).
struct Fit { enum { kUnsure, kSame, kOther } verdict = kUnsure; bool mapKnown = false, mapSame = false; int compared = 0, outside = 0; double median = std::numeric_limits<double>::quiet_NaN(); };
template <class G> Fit TerrainFit(const Share& s, const ShareMap& here, G&& ground) {
    Fit f;
    f.mapKnown = s.map.Known() && here.Known();
    f.mapSame = f.mapKnown && s.map.w == here.w && s.map.h == here.h && s.map.ox == here.ox && s.map.oz == here.oz && std::fabs(s.map.cell - here.cell) < 1e-6;
    std::vector<double> d;
    const size_t n = s.sticks.size(), step = n > 256 ? n / 256 + 1 : 1;
    int tried = 0;
    for (size_t i = 0; i < n; i += step) {
        tried++;
        double y = 0;
        if (!ground(s.sticks[i].x, s.sticks[i].z, &y) || !std::isfinite(y)) { f.outside++; continue; }
        if (std::isfinite(s.sticks[i].g)) d.push_back(std::fabs(y - s.sticks[i].g));
    }
    f.compared = int(d.size());
    if (!d.empty()) { std::nth_element(d.begin(), d.begin() + d.size() / 2, d.end()); f.median = d[d.size() / 2]; }
    if (f.mapKnown && !f.mapSame) f.verdict = Fit::kOther;
    else if (tried && f.outside * 2 > tried) f.verdict = Fit::kOther;
    else if (f.compared >= 3) f.verdict = f.median <= 0.5 ? Fit::kSame : f.median > 1.5 ? Fit::kOther : Fit::kUnsure;
    else if (f.mapSame) f.verdict = Fit::kSame;
    return f;
}

// From the centreline to the road's edge on the side of (x, z). Only sampled
// S&D centrelines carry a local half width, and its shift to the left of a to b.
// Native marks and the authored project points continue to use the caller's fallback.
inline double RoadHalf(const P& a, const P& b, double t, double fallback, double x, double z) {
    if (!(a.projectedHalf > 0 && b.projectedHalf > 0)) return fallback;
    const double half = a.projectedHalf + t*(b.projectedHalf-a.projectedHalf);
    const double shift = a.projectedShift + t*(b.projectedShift-a.projectedShift);
    const bool right = (z-a.z)*(b.x-a.x) - (x-a.x)*(b.z-a.z) < 0;
    return right ? half - shift : half + shift;
}

// the design elevation at (x, z): pads first (inside the ring), then the nearest road within roadHalf
inline bool Elevation(const Design& d, double x, double z, double roadHalf, double* y, std::string* on) {
    for (auto& ft : d.f) {
        if (!ft.pad || ft.pts.size() < 3) continue;
        if (PadTop(ft, x, z, y)) { *on = ft.name; return true; }
    }
    double best = roadHalf; bool got = false;
    for (auto& ft : d.f) {
        if (ft.pad || ft.unlinked) continue;
        const size_t legs = ft.closed && ft.pts.size() > 2 ? ft.pts.size() : ft.pts.size() - (ft.pts.empty() ? 0 : 1);
        for (size_t i = 0; i < legs; i++) {
            const P &a = ft.pts[i], &b = ft.pts[(i + 1) % ft.pts.size()];
            double vx = b.x - a.x, vz = b.z - a.z, L = vx * vx + vz * vz;
            double t = L > 0 ? std::clamp(((x - a.x) * vx + (z - a.z) * vz) / L, 0.0, 1.0) : 0;
            double dist = std::hypot(x - (a.x + vx * t), z - (a.z + vz * t));
            if ((!got || dist <= best) && dist <= RoadHalf(a,b,t,roadHalf,x,z)) { best = dist; *y = a.y + (b.y - a.y) * t; *on = ft.name; got = true; }
        }
    }
    return got;
}

}  // namespace stake
