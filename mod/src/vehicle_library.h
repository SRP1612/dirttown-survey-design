// Vehicles, trailers and combinations for the swept path. Stock sizes are built in. A scan reads the literal
// format-2 definitions of the mods the game has loaded, never scripts, meshes or save data. Every scan builds a
// new list, so an updated mod replaces its entry and a removed one disappears. Nothing here grants machine control.
#pragma once
#include "swept_path.h"
#include "grade_profile.h"
#include <charconv>
#include <functional>
#include <map>
#include <numeric>
#include <set>

namespace rig {
using std::string;
using std::string_view;

// ------------------------------------------------------------------ the TOML subset definitions use
struct Val {
    enum Type { None, Num, Str, Bool, Arr, Map } type = None;
    double num = 0;
    string str;
    std::vector<Val> items;                              // array items, or a map's values
    std::vector<string> keys;
    const Val& operator[](string_view key) const {
        static const Val none;
        for (size_t i = 0; i < keys.size() && i < items.size(); ++i) if (keys[i] == key) return items[i];
        return none;
    }
    double Number(double fallback) const { return type == Num ? num : fallback; }
    bool Vec3(double (&v)[3]) const {
        if (type != Arr || items.size() != 3) return false;
        for (int i = 0; i < 3; ++i) { if (items[i].type != Num) return false; v[i] = items[i].num; }
        return true;
    }
};
struct Table { string name; Val v; };
struct Reader {
    string_view t;
    size_t i = 0;
    bool bad = false;
    void Space(bool lines) {
        for (; i < t.size(); ++i) {
            if (t[i] == '#') { while (i < t.size() && t[i] != '\n') ++i; --i; continue; }
            if (t[i] != ' ' && t[i] != '\t' && t[i] != '\r' && !(lines && t[i] == '\n')) return;
        }
    }
    bool Take(char c) { if (i < t.size() && t[i] == c) { ++i; return true; } return false; }
    string Quoted() {
        const char q = t[i];
        const string three(3, q);
        string out;
        if (t.substr(i).starts_with(three)) {
            const auto end = t.find(three, i + 3);
            if (end == t.npos) { bad = true; return {}; }
            out = t.substr(i + 3, end - i - 3); i = end + 3;
            return out;
        }
        for (++i; i < t.size() && t[i] != q && t[i] != '\n'; ++i) {
            if (q == '"' && t[i] == '\\' && i + 1 < t.size()) ++i;
            out += t[i];
        }
        if (!Take(q)) bad = true;
        return out;
    }
    string Key() {
        if (i < t.size() && (t[i] == '"' || t[i] == '\'')) return Quoted();
        const size_t from = i;
        while (i < t.size() && (std::isalnum((unsigned char)t[i]) || t[i] == '_' || t[i] == '-' || t[i] == '.')) ++i;
        if (i == from) bad = true;
        return string(t.substr(from, i - from));
    }
    Val Value(int depth = 0) {
        Val v;
        if (bad || depth > 12 || i >= t.size()) { bad = true; return v; }
        if (t[i] == '"' || t[i] == '\'') { v.type = Val::Str; v.str = Quoted(); return v; }
        if (Take('[')) {
            v.type = Val::Arr;
            for (Space(true); !bad && !Take(']'); Space(true)) {
                v.items.push_back(Value(depth + 1)); Space(true);
                if (!Take(',') && !(i < t.size() && t[i] == ']')) bad = true;
            }
            return v;
        }
        if (Take('{')) {
            v.type = Val::Map;
            for (Space(true); !bad && !Take('}'); Space(true)) {
                v.keys.push_back(Key()); Space(true);
                if (!Take('=')) { bad = true; break; }
                Space(true);
                v.items.push_back(Value(depth + 1)); Space(true);
                if (!Take(',') && !(i < t.size() && t[i] == '}')) bad = true;
            }
            return v;
        }
        const size_t from = i;
        while (i < t.size() && !strchr(",]}# \t\r\n", t[i])) ++i;
        string word;
        for (char c : t.substr(from, i - from)) if (c != '_') word += c;
        if (word == "true" || word == "false") { v.type = Val::Bool; v.num = word == "true"; return v; }
        const char* begin = word.data() + (word.starts_with("+") ? 1 : 0);
        const auto r = std::from_chars(begin, word.data() + word.size(), v.num);
        if (word.empty() || r.ec != std::errc{} || r.ptr != word.data() + word.size() || !std::isfinite(v.num)) bad = true;
        else v.type = Val::Num;
        return v;
    }
};
inline bool ReadToml(string_view text, std::vector<Table>& out) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    out.assign(1, {"", {Val::Map}});
    Reader r{text};
    for (r.Space(true); r.i < text.size() && !r.bad; r.Space(true)) {
        if (r.Take('[')) {
            const bool list = r.Take('[');
            r.Space(false);
            out.push_back({r.Key(), {Val::Map}});
            r.Space(false);
            if (!r.Take(']') || (list && !r.Take(']'))) r.bad = true;
        } else {
            string key = r.Key();
            r.Space(false);
            if (r.bad || !r.Take('=')) return false;
            r.Space(false);
            out.back().v.items.push_back(r.Value());
            out.back().v.keys.push_back(std::move(key));
        }
        r.Space(false);
        if (r.i < text.size() && text[r.i] != '\n') r.bad = true;
    }
    return !r.bad;
}

// ------------------------------------------------------------------ one vehicle or trailer
struct Hitch { double at = 0; bool plate = false; };     // plate: a fifth wheel, else a pin for a tow eye
struct Vehicle {
    string id, name, source, note;
    string problem;                                      // set: known but not measurable, with the reason
    bool stock = false, onSite = false;
    Steer steer = Steer::Front;
    double lock = 0;
    std::vector<Section> sec;
    std::vector<Hitch> hitches;                          // on the last section
    std::vector<string> takes;                           // trailer classes its pin accepts, empty = any
    string like;                                         // a trailer that hitches as this class
    bool plate = false;                                  // a trailer with a kingpin
    bool Trailer() const { return steer == Steer::None; }
};
inline void Note(Vehicle& v, const char* text) { if (!v.note.empty()) v.note += " "; v.note += text; }

inline std::vector<Point> Hull(std::vector<Point> p) {
    std::sort(p.begin(), p.end(), [](Point a, Point b) { return a.x < b.x || (a.x == b.x && a.z < b.z); });
    std::vector<Point> h;
    for (int pass = 0; pass < 2; ++pass) {
        const size_t base = h.size();
        for (auto q : p) {
            while (h.size() >= base + 2 && (h.back() - h[h.size()-2]).Cross(q - h.back()) <= 1e-9) h.pop_back();
            h.push_back(q);
        }
        if (!h.empty()) h.pop_back();
        std::reverse(p.begin(), p.end());
    }
    return h;
}
inline std::vector<Point> Rect(double back, double front, double half) {
    return {{back, -half}, {front, -half}, {front, half}, {back, half}};
}

inline const Hitch* Coupling(const Vehicle& tow, const Vehicle& trailer) {
    if (tow.Trailer() || !trailer.Trailer() || !tow.problem.empty() || !trailer.problem.empty()) return nullptr;
    for (const auto& h : tow.hitches) {
        if (h.plate != trailer.plate) continue;
        auto takes = [&](const string& id) { return !id.empty() && std::find(tow.takes.begin(), tow.takes.end(), id) != tow.takes.end(); };
        if (h.plate || tow.takes.empty() || takes(trailer.id) || takes(trailer.like)) return &h;
    }
    return nullptr;
}
// Empty when the pair cannot be coupled.
inline Rig Combine(const Vehicle& tow, const Vehicle* trailer = nullptr) {
    Rig r{tow.sec, tow.sec.size(), tow.steer, tow.lock};
    if (tow.Trailer() || !tow.problem.empty()) return {};
    if (!trailer) return r;
    const auto* h = Coupling(tow, *trailer);
    if (!h || r.sec.empty()) return {};
    r.sec.back().next = h->at;
    r.sec.insert(r.sec.end(), trailer->sec.begin(), trailer->sec.end());
    return r.Ok() ? r : Rig{};
}
// A driven vehicle as the footprint, turning circle and bend checks use it, from the sections the swept path follows.
// name points into v: give the copy its own text if it outlives the library.
inline turn::Vehicle Footprint(const Vehicle& v) {
    turn::Vehicle t;
    const Rig r = Combine(v);
    if (!r.Ok()) return t;
    t.name = v.name.c_str();
    t.length = Length(r); t.width = Width(r); t.steer = v.lock;
    for (const auto& s : v.sec) t.tyre = std::max(t.tyre, s.tyre);
    // Either way round, so the wider side counts.
    auto sweep = [&](const Section& s, double axle, double radius) {
        for (auto p : s.hull) t.swept = std::max(t.swept, std::hypot(p.x - axle, radius + std::fabs(p.z)));
    };
    const auto& front = v.sec[0];
    if (v.steer == Steer::Tracks) {
        t.wheelbase = t.length; t.steer = 0;
        sweep(front, front.pivot, 0);
        return t;
    }
    t.frontOver = std::max(0.0, front.Front() - front.pivot);
    if (v.steer == Steer::Hinge && v.sec.size() > 1) {
        // The hinge can sit right over the front axle, as on a wheel tractor-scraper.
        const double a = std::max(0.0, front.axle - front.next), b = v.sec[1].Span();
        t.articulated = true; t.wheelbase = a + b; t.hinge = a / (a + b);
        sweep(front, front.axle, turn::FrontAxleRadius(t));
        sweep(v.sec[1], v.sec[1].axle, turn::AxleRadius(t));
    } else {
        t.wheelbase = front.Span();
        sweep(front, front.axle, turn::AxleRadius(t));
    }
    return t;
}
// 0 for tracks, which turn on the spot. Measure refuses a wheeled vehicle whose turning limit it cannot work out.
inline double MinRadius(const Vehicle& v) {
    return v.lock <= 0 || v.sec.empty() || v.steer == Steer::Tracks || v.Trailer() ? 0 : turn::MinRadius(Footprint(v));
}
// Mod names can be a sentence. Never cuts through a UTF-8 character.
inline string ShortName(const string& s, size_t most = 34) {
    if (s.size() <= most) return s;
    size_t cut = most - 3;
    while (cut && (s[cut] & 0xC0) == 0x80) --cut;
    return s.substr(0, cut) + "...";
}

// ------------------------------------------------------------------ stock machines
// Preset sizes come from turn.h, so the player's own vehicle settings apply here too. Hitch positions and trailers
// are from data.pack, 2026-12-22 (dev/research/lowboy.md).
inline Vehicle FromPreset(const turn::Vehicle& p) {
    static constexpr struct { const char* id; double hitch; } stock[turn::kPresets] = {   // hitch behind the front axle
        {"hauler", -5.995}, {"hooklift", 0}, {"large_loader", -5.601}, {"excavator", 0}, {"truck", -5.0135}, {"dozer", -2.342}};
    Vehicle v;
    const int i = std::max(0, turn::Find(p.name));
    const auto& base = turn::kPreset[i];
    v.id = stock[i].id; v.name = p.name; v.source = "Dirt Town"; v.stock = true;
    v.lock = p.steer;
    const bool resized = p.wheelbase != base.wheelbase || p.length != base.length;
    const double half = p.width / 2, over = turn::FrontOverhang(p), back = over - p.length;
    if (turn::Pivots(p)) {
        v.steer = Steer::Tracks; v.lock = 0;
        // The dozer's length includes the blade ahead of its tracks.
        const double front = i == 5 && !resized ? p.length + stock[i].hitch : p.length / 2;
        v.sec.push_back({Rect(front - p.length, front, half), {}, half});
    } else if (p.articulated) {
        v.steer = Steer::Hinge;
        double a, b; turn::HingeArms(p, &a, &b);
        v.sec.push_back({Rect(-a, over, half), {0}, half, 0, 0, -a});
        v.sec.push_back({Rect(back, -a, half), {-p.wheelbase}, half, -a, -p.wheelbase, 0, p.steer});
    } else v.sec.push_back({Rect(back, over, half), {0, -p.wheelbase}, half, 0, -p.wheelbase});
    if (stock[i].hitch) v.hitches.push_back({resized ? v.sec.back().Back() : stock[i].hitch});
    if (resized) Note(v, "Uses your vehicle size settings. The hitch is assumed at the rear.");
    return v;
}
inline std::vector<Vehicle> Stock() {
    std::vector<Vehicle> out;
    for (const auto& p : turn::kPreset) out.push_back(FromPreset(p));
    struct T { const char *id, *name; double eye, back, half, bar, front, tyre; std::vector<double> axles; const char* note; };
    // eye and body are ahead of (+) or behind (-) the axle origin in the game file. bar: drawbar half width.
    const T trailers[] = {
        {"trailer", "tipping trailer", 4.05, -1.93, 1.09, .08, 2.55, 1.075, {.5, -.5}, ""},
        {"bale_trailer", "bale trailer", 6.60, -3.03, 1.25, .08, 5.10, 1.10, {.5, -.5}, ""},
        {"forward_station", "forward station", 4.20, -1.93, 1.22, .08, 2.70, 1.15, {.5, -.5}, ""},
        {"wheeled_crusher", "wheeled crusher", 5.30, -8.23, 1.49, .25, 2.95, 1.30, {.78, -.78}, "Length includes the raised conveyor."},
        {"screener", "screener", 5.40, -7.95, 1.76, .40, 2.25, 1.76, {-.5}, "Length includes the raised conveyor."}};
    for (const auto& t : trailers) {
        Vehicle v;
        v.id = t.id; v.name = t.name; v.source = "Dirt Town"; v.stock = true; v.steer = Steer::None; v.note = t.note;
        auto body = Rect(t.back, t.front, t.half);
        body.push_back({t.eye, -t.bar}); body.push_back({t.eye, t.bar});
        const double axle = std::accumulate(t.axles.begin(), t.axles.end(), 0.) / t.axles.size();
        v.sec.push_back({Hull(body), t.axles, t.tyre, t.eye, axle, 0, 75});
        out.push_back(std::move(v));
    }
    return out;
}

// ------------------------------------------------------------------ measuring a mod definition
inline Vehicle Measure(string id, string_view text, bool* vehicle) {
    Vehicle v;
    v.id = std::move(id);
    *vehicle = true;
    auto fail = [&](const char* why) { v.problem = why; v.sec.clear(); v.hitches.clear(); return v; };
    std::vector<Table> doc;
    if (!ReadToml(text, doc)) return fail("Its definition could not be read.");
    v.name = doc[0].v["name"].str;
    auto each = [&](string_view name, auto&& fn) { for (const auto& t : doc) if (t.name == name) fn(t.v); };
    auto first = [&](string_view name) -> const Val& {
        static const Val none;
        for (const auto& t : doc) if (t.name == name) return t.v;
        return none;
    };
    std::map<string, int> bodies;
    std::vector<const Val*> body;
    each("body", [&](const Val& b) { bodies.emplace(b["name"].str, int(body.size())); body.push_back(&b); });
    const bool wheels = first("axle").type == Val::Map, tracks = first("track_pair").type == Val::Map;
    if (!wheels && !tracks) { *vehicle = false; return fail("No wheels or tracks."); }   // a bucket, fork or other tool
    if (body.empty()) return fail("No body shapes in its file.");
    auto index = [&](const Val& name) {
        const auto it = bodies.find(name.str);
        return it == bodies.end() ? 0 : it->second;
    };

    // Bodies move as one unless an upright hinge between two sets of wheels lets them turn.
    std::vector<int> parent(body.size());
    std::iota(parent.begin(), parent.end(), 0);
    std::function<int(int)> root = [&](int i) { return parent[i] == i ? i : parent[i] = root(parent[i]); };
    std::set<string> powered, steering;
    auto powers = [&](const Val& a, bool steer) {
        const string joint = a["joint"].str.substr(0, a["joint"].str.find('.'));
        if (joint.empty()) return;
        powered.insert(joint);
        const string all = turn::Lower(a["name"].str + " " + a["ask"].str + " " + joint);
        if (steer || all.find("steer") != all.npos) steering.insert(joint);
    };
    each("steer", [&](const Val& a) { powers(a, true); });
    each("ram", [&](const Val& a) { powers(a, false); });
    struct Turn { int a, b; double z, limit; string name; };
    std::vector<Turn> turns;
    struct Wheel { int body; double z, half, radius; };
    std::vector<Wheel> contact;
    const double tyreW = first("wheels")["width"].Number(0), radius = first("wheels")["radius"].Number(0);
    each("joint", [&](const Val& j) {
        const int a = index(j["parent"]), b = index(j["child"]);
        double at[3]{}, axis[3]{}, limit = 0;
        const bool placed = j["at"].Vec3(at);
        auto swings = [&](const Val& f) {
            if (!f["axis"].Vec3(axis) || std::fabs(axis[1]) < 0.9) return;
            const double lo = f["min_deg"].Number(-180), hi = f["max_deg"].Number(180);
            if (hi - lo > 15) limit = std::min(std::fabs(lo), std::fabs(hi));
        };
        if (j["kind"].str == "hinge") swings(j); else for (const auto& f : j["axes"].items) swings(f);
        if (j["turns"].num && j["axis"].Vec3(axis) && std::fabs(axis[0]) > 0.9 && placed)
            contact.push_back({a, at[2], std::fabs(at[0]) + tyreW / 2, radius});   // a trailer's own free wheel
        if (placed && limit > 0) turns.push_back({a, b, at[2], limit, j["name"].str});
        else parent[root(b)] = root(a);
    });
    std::erase_if(steering, [&](const string& s) { return std::none_of(turns.begin(), turns.end(), [&](const Turn& t) { return t.name == s; }); });
    each("axle", [&](const Val& a) {
        const double width = a["width"].Number(tyreW);
        if (a["z"].type == Val::Num) contact.push_back({index(a["body"]), a["z"].num, (a["track"].Number(0) + width) / 2, radius});
    });
    if (steering.size() > 1) return fail("It has more than one steering joint.");
    for (bool again = true; again;) {
        again = false;
        for (const auto& t : turns) {
            const int a = root(t.a), b = root(t.b);
            if (a == b) continue;
            auto rolls = [&](int g) { return std::any_of(contact.begin(), contact.end(), [&](const Wheel& w) { return root(w.body) == g; }); };
            const bool steers = steering.contains(t.name), held = powered.contains(t.name) && !steers;
            if (held && rolls(a) && rolls(b)) v.note = "Its frame hinge is held straight.";
            if (held || !rolls(a) || !rolls(b)) { parent[b] = a; again = true; }
        }
    }

    // Most files face +z. A trailer may be modelled the other way round, so trust its named ends.
    double eye[3]{}, at[3]{}, ends[2]{};
    const bool hasEye = first("tow_eye")["eye"].Vec3(eye);
    int named[2]{};
    each("recovery", [&](const Val& r) {
        const int e = r["side"].str == "front" ? 0 : r["side"].str == "rear" ? 1 : -1;
        if (e >= 0 && r["at"].Vec3(at)) { ends[e] += at[2]; ++named[e]; }
    });
    double mean = 0;
    for (const auto& w : contact) mean += w.z / contact.size();
    double dir = 1;
    if (hasEye && !contact.empty()) dir = eye[2] < mean ? -1 : 1;
    else if (named[0] && named[1] && ends[0] / named[0] < ends[1] / named[1]) dir = -1;

    std::map<int, std::vector<Point>> shape;
    auto add = [&](int b, double x, double z) { shape[root(b)].push_back({dir * z, -dir * x}); };
    struct Pin { int body, boxes = 0; std::set<int> turned; };
    std::map<int, Pin> pins;                             // round pins are built from boxes turned about one point
    for (size_t b = 0; b < body.size(); ++b) for (const auto& s : (*body[b])["shape"].items) {
        double half[3]{}, rot[3]{}, c[3]{};
        s["at"].Vec3(c); s["rot_deg"].Vec3(rot);
        if (s["box"].Vec3(half)) {
            for (int k = 0; k < 8; ++k) {
                double p[3] = {k & 1 ? half[0] : -half[0], k & 2 ? half[1] : -half[1], k & 4 ? half[2] : -half[2]};
                for (int ax = 0; ax < 3; ++ax) {
                    const double cs = std::cos(rot[ax] * kDeg), sn = std::sin(rot[ax] * kDeg);
                    double &m = p[(ax+1) % 3], &n = p[(ax+2) % 3];
                    const double m0 = m;
                    m = m0 * cs - n * sn; n = m0 * sn + n * cs;
                }
                add(int(b), c[0] + p[0], c[2] + p[2]);
            }
            if (std::fabs(c[0]) < 0.005 && half[0] < 0.3 && half[2] < 0.3) {
                auto& pin = pins[int(std::lround(c[2] * 100))];
                pin.body = int(b); ++pin.boxes; pin.turned.insert(int(std::lround(rot[1])));
            }
        } else if (s["profile"].type == Val::Arr) {
            const double w = s["width"].Number(0) / 2;
            for (const auto& q : s["profile"].items) if (q.items.size() == 2)
                for (double x : {-w, w}) add(int(b), c[0] + x, c[2] + q.items[1].num);
        } else if (s["hopper"].type == Val::Map) {
            const auto& h = s["hopper"];
            for (auto z : {"front_z", "lip_z"}) for (double x : {-1., 1.})
                add(int(b), x * h["rail_half_width"].Number(0), h[z].Number(0));
        }
    }
    for (const auto& w : contact) for (double x : {-1., 1.}) for (double z : {-1., 1.}) add(w.body, x * w.half, w.z + z * w.radius);
    each("recovery", [&](const Val& r) { if (r["at"].Vec3(at)) add(index(r["body"]), at[0], at[2]); });
    if (hasEye) add(0, eye[0], eye[2]);

    if (contact.empty()) {                               // tracked: it steers by turning the whole body
        const auto& t = first("track_pair");
        const double w = std::fabs(t["x"].Number(0)) + t["width"].Number(0) / 2;
        const double run = (t["stations"].Number(1) - 1) * t["spacing"].Number(0) / 2 + t["radius"].Number(0);
        const double z = t["z"].Number(0);
        std::vector<Point> all;
        for (auto& [g, p] : shape) all.insert(all.end(), p.begin(), p.end());
        for (double x : {-w, w}) for (double e : {-run, run}) all.push_back({dir * (z + e), x});
        v.steer = Steer::Tracks;
        v.sec.push_back({Hull(all), {}, w, dir * z, dir * z});
        each("hitch", [&](const Val& h) { if (h["at"].Vec3(at)) v.hitches.push_back({dir * at[2]}); });
        if (v.sec[0].Back() < -8 || v.sec[0].Front() > 8) Note(v, "Length includes the arm as parked.");
    } else {
        // One section per set of wheels, front to back.
        std::map<int, Section> parts;
        std::vector<int> order;
        for (const auto& w : contact) {
            auto& s = parts[root(w.body)];
            s.axles.push_back(dir * w.z); s.tyre = std::max(s.tyre, w.half);
        }
        for (auto& [g, s] : parts) {
            std::sort(s.axles.rbegin(), s.axles.rend());
            s.axles.erase(std::unique(s.axles.begin(), s.axles.end(), [](double a, double b) { return std::fabs(a - b) < 0.05; }), s.axles.end());
            s.axle = std::accumulate(s.axles.begin(), s.axles.end(), 0.) / s.axles.size();
            s.hull = Hull(shape[g]);
            order.push_back(g);
        }
        std::sort(order.begin(), order.end(), [&](int a, int b) { return parts[a].axle > parts[b].axle; });
        auto joint = [&](int a, int b) -> const Turn* {
            for (const auto& t : turns) if ((root(t.a) == a && root(t.b) == b) || (root(t.a) == b && root(t.b) == a)) return &t;
            return nullptr;
        };
        // A bare steering knuckle around the front axle is ordinary front steering. A front half with its own body bends.
        const auto& road = first("road_drive");
        const double lock = road["steer_max_deg"].Number(0);
        const Turn* knuckle = order.size() > 1 ? joint(order[0], order[1]) : nullptr;
        if (knuckle && steering.contains(knuckle->name)) {
            v.lock = knuckle->limit;
            const auto& f = parts[order[0]];
            if (f.axles.size() == 1 && std::fabs(f.axle - dir * knuckle->z) < 0.6 && f.Front() - f.Back() < 2 * radius + 1) {
                auto& s = parts[order[1]];
                auto all = shape[order[1]];
                all.insert(all.end(), shape[order[0]].begin(), shape[order[0]].end());
                s.hull = Hull(all); s.tyre = std::max(s.tyre, f.tyre);
                s.axles.insert(s.axles.begin(), f.axles[0]);
                order.erase(order.begin());
            } else v.steer = Steer::Hinge;
        } else if (lock > 1 && road["steer"].type == Val::Str) v.lock = lock;
        else v.steer = Steer::None;

        if (v.steer == Steer::None) {
            if (hasEye) {
                // The tow eye belongs to the first body. Its axles lead and any other set follows them.
                const auto lead = std::find(order.begin(), order.end(), root(0));
                if (lead == order.end()) return fail("Its file does not say which axles follow the tow eye.");
                std::rotate(order.begin(), lead, lead + 1);
                parts[order[0]].pivot = dir * eye[2];
                parts[order[0]].limit = first("tow_eye")["yaw_max_deg"].Number(0);
                v.like = first("tow_eye")["like"].str;
            } else {
                const Pin* best = nullptr; double z = 0;
                for (const auto& [cm, pin] : pins) {
                    const double a = dir * cm / 100.;
                    if (pin.turned.size() < 3 || a < parts[order[0]].axles[0] + 1 || root(pin.body) != order[0]) continue;
                    if (!best || a > z) { best = &pin; z = a; }
                }
                if (!best) return fail(first("wheel_drive").type == Val::Map || road["throttle"].type == Val::Str
                    ? "Its steering is not described in its file." : "No tow eye or kingpin in its file.");
                v.plate = true;
                parts[order[0]].pivot = z;
                Note(v, "Kingpin position read from its collision shape. Fold warning at 90 degrees.");
            }
        } else if (v.steer == Steer::Front) {
            auto& s = parts[order[0]];
            if (s.axles.size() < 2) return fail("Only one axle in its file.");
            s.pivot = s.axles[0];                        // the leading axle steers, the rest trail as one group
            s.axle = std::accumulate(s.axles.begin() + 1, s.axles.end(), 0.) / (s.axles.size() - 1);
        } else parts[order[0]].pivot = parts[order[0]].axle;
        for (size_t i = 1; i < order.size(); ++i) {
            const auto* t = joint(order[i-1], order[i]);
            if (!t) return fail("Its bodies branch in a way the swept path cannot follow.");
            parts[order[i-1]].next = parts[order[i]].pivot = dir * t->z;
            parts[order[i]].limit = t->limit;
        }
        for (int g : order) v.sec.push_back(parts[g]);
        if (!v.Trailer()) {
            each("hitch", [&](const Val& h) {
                if (!h["at"].Vec3(at) || root(index(h["body"])) != order.back()) return;
                v.hitches.push_back({dir * at[2]});
                v.sec.back().hull = [&] { auto p = v.sec.back().hull; p.push_back({dir * at[2], -dir * at[0]}); return Hull(p); }();
            });
            for (const auto& [name, i] : bodies) {
                const string low = turn::Lower(name);
                if (low.find("fifth") != low.npos && low.find("plate") != low.npos &&
                    (*body[i])["origin"].Vec3(at) && root(i) == order.back()) v.hitches.push_back({dir * at[2], true});
            }
        }
    }
    each("hitch", [&](const Val& h) { for (const auto& t : h["takes"].items) if (!t.str.empty()) v.takes.push_back(t.str); });

    // Refuse numbers that would draw a convincing but wrong outline.
    if (v.sec.empty() || v.sec.size() > kMaxSections / 2) return fail("It has more moving frames than the swept path supports.");
    for (size_t i = 0; i < v.sec.size(); ++i) {
        const auto& s = v.sec[i];
        const double length = s.Front() - s.Back(), width = 2 * s.Half();
        const bool rolls = v.steer == Steer::Tracks || (i == 0 && v.steer == Steer::Hinge);
        if (s.hull.size() < 3 || !(length > 0.5 && length < 60) || !(width > 0.5 && width < 25) || s.tyre < 0.2 ||
            (!rolls && !(s.Span() > 0.5 && s.Span() < 40))) return fail("Its axle or body measurements do not add up.");
    }
    if (v.steer == Steer::Front && v.lock > 80) return fail("Its steering limit does not add up.");
    if (v.steer == Steer::Hinge && v.sec[0].axle - v.sec[0].next < -0.05) return fail("Its frame hinge is ahead of its front axle.");
    if (!v.Trailer() && v.steer != Steer::Tracks && !(MinRadius(v) > 0)) return fail("Its file gives no turning limit.");
    return v;
}

// ------------------------------------------------------------------ the list the map shows
struct Library {
    std::vector<Vehicle> all = Stock();
    bool scanned = false;
    int measured = 0, unavailable = 0, tools = 0;
    string notice;                                       // the last scan in one line
    unsigned useSeq = 0;                                 // counts Use current, so the map can show the new choice
    unsigned seq = 0;
    const Vehicle* Find(string_view id) const {
        for (const auto& v : all) if (v.id == id) return &v;
        return nullptr;
    }
};
// ------------------------------------------------------------------ the design vehicle
// One choice, saved as text: a stock preset's name, or "mod:" and the vehicle's ID.
inline bool Drives(const Vehicle& v) { return v.problem.empty() && !v.Trailer(); }
inline bool ModKey(string_view key) { return key.starts_with("mod:"); }
inline string Key(const Vehicle& v) { return v.stock ? v.name : ModKey(v.id) ? v.id : "mod:" + v.id; }
inline const Vehicle* FindKey(const Library& lib, const string& key) {
    const bool mod = ModKey(key);
    const string want = turn::Lower(mod ? key : string(turn::kPreset[std::max(0, turn::Find(key))].name));
    for (const auto& v : lib.all) if (v.stock != mod && turn::Lower(Key(v)) == want) return &v;
    return nullptr;
}
// Why a saved mod vehicle cannot be used now, or empty.
inline string Missing(const Library& lib, const string& key) {
    if (!ModKey(key)) return {};
    const auto* v = FindKey(lib, key);
    if (!v) return key.substr(4) + " is no longer loaded.";
    return Drives(*v) ? string() : !v->problem.empty() ? v->name + " can no longer be measured. " + v->problem
                                                       : v->name + " is a trailer.";
}
// The next (1) or previous (-1) vehicle that drives, in the list's order and round its ends.
inline string Step(const Library& lib, const string& key, int by) {
    std::vector<const Vehicle*> all;
    for (const auto& v : lib.all) if (Drives(v)) all.push_back(&v);
    if (all.empty()) return key;
    const auto at = std::find(all.begin(), all.end(), FindKey(lib, key));
    const int n = int(all.size()), i = at == all.end() ? (by > 0 ? -1 : 0) : int(at - all.begin());
    return Key(*all[size_t(((i + by) % n + n) % n)]);
}
// A placed machine's class: "delivered_x" and "x_2" are both x.
inline const Vehicle* Match(const Library& lib, string name) {
    if (name.starts_with("delivered_")) name.erase(0, 10);
    if (auto* v = lib.Find(name)) return v;
    const auto cut = name.find_last_not_of("0123456789");
    if (cut == name.npos || cut + 1 == name.size() || name[cut] != '_') return nullptr;
    return lib.Find(string_view(name).substr(0, cut));
}
// dirs: the folders of the mods this run loaded, in any order and possibly repeated.
template<class Read>
inline Library Scan(const std::vector<string>& dirs, const std::vector<string>& onSite, Read read) {
    Library lib;
    lib.scanned = true;
    std::set<string> seen;
    std::map<string, int> owners;
    std::vector<Vehicle> found;
    for (const auto& dir : dirs) {
        if (!seen.insert(turn::Lower(dir)).second) continue;
        std::vector<Table> manifest;
        const string text = read(dir + "/mod.toml");
        if (text.empty() || !ReadToml(text, manifest)) continue;
        for (const auto& t : manifest) {
            if (t.name != "item") continue;
            const string id = t.v["id"].str, file = t.v["file"].str;
            if (!grade_profile::SimpleName(id)) continue;
            bool vehicle = true;
            Vehicle v;
            string definition;
            if (grade_profile::SimpleName(file) && file.ends_with(".toml")) definition = read(dir + "/" + file);
            if (definition.empty()) { v.id = id; v.problem = "Its definition is missing or too large to read."; }
            else v = Measure(id, definition, &vehicle);
            if (!vehicle) { ++lib.tools; continue; }
            if (v.name.empty()) v.name = t.v["name"].str;
            if (v.name.empty()) v.name = manifest[0].v["name"].str;
            if (v.name.empty()) v.name = id;
            std::replace(v.name.begin(), v.name.end(), '#', ' ');   // ImGui would hide the rest of the label
            v.source = manifest[0].v["id"].str;
            if (manifest[0].v["version"].type == Val::Num) v.source += " v" + std::to_string((long long)manifest[0].v["version"].num);
            if (owners[id]++) {                          // one row, and no guess about which definition the game used
                for (auto& other : found) if (other.id == id) { other.sec.clear(); other.hitches.clear(); other.problem = "Two loaded mods use this vehicle ID."; }
                continue;
            }
            found.push_back(std::move(v));
        }
    }
    for (auto& v : found) {
        ++(v.problem.empty() ? lib.measured : lib.unavailable);
        if (lib.Find(v.id)) v.id = "mod:" + v.id;         // a default is never replaced
        lib.all.push_back(std::move(v));
    }
    for (const auto& name : onSite) if (auto* v = Match(lib, name)) const_cast<Vehicle*>(v)->onSite = true;
    std::stable_sort(lib.all.begin(), lib.all.end(), [](const Vehicle& a, const Vehicle& b) {
        if (a.onSite != b.onSite) return a.onSite;
        if (a.stock != b.stock) return a.stock;
        return !a.stock && turn::Lower(a.name) < turn::Lower(b.name);
    });
    return lib;
}
} // namespace rig
