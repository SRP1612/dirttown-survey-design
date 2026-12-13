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
// Design surface (how the game builds it is not confirmed yet, see PLAN.md):
//   pad:  inside the ring, a fan of triangles from its first corner (exact for a plane, and for any convex ring
//         whose corners are coplanar); outside, no pad.
//   road: the nearest point on the chain within roadHalf metres, its elevation interpolated along the chain.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace stake {

struct P { double x, z, y; int n = 0; uint32_t id = 0; };            // n: the stick's number in the game (placing order), 0 = none
struct Feature { std::string name; bool pad = false; std::vector<P> pts; int area = -1; };   // area: the game's colour 0-7 (live / save sticks)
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

inline Design Load(const std::string& path, double e0, double n0) {
    Design d; d.file = path;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { d.error = "cannot open the design file"; return d; }
    std::string s; char buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    fclose(f);
    if (s.find("<LandXML") != std::string::npos || s.find("<PlanFeature") != std::string::npos) ReadLandXml(s, e0, n0, d);
    else ReadPnezd(s, e0, n0, d);
    if (d.f.empty()) d.error = "no feature lines or points in the design file";
    return d;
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
// one colour's sticks as a feature: numbered in the game's order (G1 = the first placed), a pad's corners then
// sorted around its middle to make a ring
// The order the game links a road's sticks in (static RE of 5c25, research/stick_functions.md section 2): not the
// order they were placed. Sorted by (x, z); start with the two sticks farthest apart; then again and again take the
// stick farthest from the path (by its nearest path stick) and insert it where it adds the least length (ties: the
// earliest place, the front first); finally run from smaller x to larger x.
inline std::vector<size_t> GameRoadOrder(const std::vector<P>& pts) {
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
    for (size_t step = 2; step < n; step++) {
        size_t p = n; double farD = -1;
        for (size_t k = 0; k < n; k++) {
            if (in[k]) continue;
            double nearest = 1e300; for (size_t q : path) nearest = std::min(nearest, d(k, q));
            if (nearest > farD) { farD = nearest; p = k; }
        }
        double cost = d(p, path.front()); size_t at = 0;                 // in front
        for (size_t k = 1; k < path.size(); k++) {
            double c = d(p, path[k - 1]) + d(p, path[k]) - d(path[k - 1], path[k]);
            if (c < cost) { cost = c; at = k; }
        }
        if (d(p, path.back()) < cost) at = path.size();                  // at the end
        path.insert(path.begin() + at, p); in[p] = true;
    }
    if (pts[perm[path.front()]].x > pts[perm[path.back()]].x) std::reverse(path.begin(), path.end());
    for (auto& k : path) k = perm[k];
    return path;
}

inline void AddArea(Design& d, int colour, bool pad, const Stick* s, size_t n) {
    if (!n) return;
    Feature ft; ft.name = std::string(kStickCol[colour & 7]) + (pad ? " pad" : " road"); ft.pad = pad; ft.area = colour & 7;
    for (size_t i = 0; i < n; i++) { P q{s[i].x, s[i].z, s[i].mark}; q.n = int(i + 1); q.id = s[i].id; ft.pts.push_back(q); }
    if (!pad && ft.pts.size() > 1) {                          // a road: in the game's link order (n keeps the stick number)
        std::vector<P> o; for (size_t k : GameRoadOrder(ft.pts)) o.push_back(ft.pts[k]);
        ft.pts.swap(o);
    }
    if (pad && ft.pts.size() > 2) {
        double cx = 0, cz = 0; for (auto& q : ft.pts) { cx += q.x; cz += q.z; } cx /= ft.pts.size(); cz /= ft.pts.size();
        std::sort(ft.pts.begin(), ft.pts.end(), [&](const P& a, const P& b2) { return std::atan2(a.z - cz, a.x - cx) < std::atan2(b2.z - cz, b2.x - cx); });
    }
    d.f.push_back(ft);
}

inline Design LoadSticks(const std::string& path) {
    Design d; d.file = path;
    FILE* f = fopen(path.c_str(), "rb");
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

// the design elevation at (x, z): pads first (inside the ring), then the nearest road within roadHalf
inline bool Elevation(const Design& d, double x, double z, double roadHalf, double* y, std::string* on) {
    for (auto& ft : d.f) {
        if (!ft.pad || ft.pts.size() < 3) continue;
        const P& a = ft.pts[0];
        for (size_t i = 1; i + 1 < ft.pts.size(); i++) {
            const P &b = ft.pts[i], &c = ft.pts[i + 1];
            double den = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
            if (std::fabs(den) < 1e-9) continue;
            double l1 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / den;
            double l2 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / den, l3 = 1 - l1 - l2;
            if (l1 >= -1e-6 && l2 >= -1e-6 && l3 >= -1e-6) { *y = l1 * a.y + l2 * b.y + l3 * c.y; *on = ft.name; return true; }
        }
    }
    double best = roadHalf; bool got = false;
    for (auto& ft : d.f) {
        if (ft.pad) continue;
        for (size_t i = 0; i + 1 < ft.pts.size(); i++) {
            const P &a = ft.pts[i], &b = ft.pts[i + 1];
            double vx = b.x - a.x, vz = b.z - a.z, L = vx * vx + vz * vz;
            double t = L > 0 ? std::clamp(((x - a.x) * vx + (z - a.z) * vz) / L, 0.0, 1.0) : 0;
            double dist = std::hypot(x - (a.x + vx * t), z - (a.z + vz * t));
            if (dist <= best) { best = dist; *y = a.y + (b.y - a.y) * t; *on = ft.name; got = true; }
        }
    }
    return got;
}

}  // namespace stake
