// validate_test.cpp - the design check (validate.h). Build: see run_tests.bat
#include <cstdio>
#include "../src/validate.h"

static int g_checks = 0, g_fails = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static stake::Feature Road(int area, std::vector<stake::P> pts, bool pad = false) {
    stake::Feature f; f.name = pad ? "pad" : "road"; f.pad = pad; f.area = area; f.pts = pts; return f;
}
static stake::P P(double x, double z, double y, int n, uint32_t id) { stake::P p{x, z, y}; p.n = n; p.id = id; return p; }
static validate::Input In(const stake::Design& d) { validate::Input i; i.design = &d; return i; }
static size_t NCode(const validate::Report& r, const char* c) { size_t n = 0; for (auto& f : r.findings) n += f.code == c; return n; }
static const validate::Finding* Find(const validate::Report& r, const char* c) { for (auto& f : r.findings) if (f.code == c) return &f; return nullptr; }

int main() {
    using validate::Severity;
    int zh = 0;
    for (int i = 1; i < l10n::count; ++i) if (std::string(l10n::codes[i]) == "zh-CN") zh = i;
    CHECK(zh > 0);
    auto chinese = [&](const validate::Finding* f) -> std::string {
        if (!f) return {};
        auto line = f->Display();
        CHECK(f->message == line.text[0] && line.text[zh] && f->hint.text[zh]);
        return line.text[zh] ? line.text[zh] : "";
    };
    {   // a clean road: nothing
        stake::Design d; d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(10, 0, 10.5, 2, 2), P(20, 0, 11, 3, 3)}));
        auto r = validate::Check(In(d)); CHECK(r.findings.empty());
    }
    {   // spacing: 0.3 m is an error, with both sticks; 0.5 m exactly is fine; across colours too
        stake::Design d;
        d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(10, 0, 10, 2, 2)}));
        d.f.push_back(Road(1, {P(10.3, 0, 10, 1, 7), P(30, 0, 10, 2, 8)}));
        d.f.push_back(Road(2, {P(0.5, 20, 10, 1, 9), P(0.0, 20, 10, 2, 10)}));
        auto r = validate::Check(In(d));
        CHECK(NCode(r, "gap") == 1);
        const auto* g = Find(r, "gap");
        CHECK(g && g->severity == Severity::Error && g->refs.size() == 2);
        CHECK(g && ((g->refs[0].area == 0 && g->refs[0].id == 2) || (g->refs[1].area == 0 && g->refs[1].id == 2)));
    }
    {   // capacity
        stake::Design d; stake::Feature f = Road(3, {});
        for (int i = 0; i < 256; i++) f.pts.push_back(P(i * 1.0, 0, 10, i + 1, 1000 + i));
        d.f.push_back(f);
        auto r = validate::Check(In(d));
        CHECK(NCode(r, "capacity-full") == 1 && NCode(r, "capacity") == 0);
        f.pts.push_back(P(300, 0, 10, 257, 2000)); d.f[0] = f;
        r = validate::Check(In(d));
        CHECK(NCode(r, "capacity") == 1 && Find(r, "capacity")->severity == Severity::Error);
        d.f.push_back(Road(4, {P(0, 0, 10, 1, 4), P(1, 0, 10, 2, 5)}));
        auto project = In(d);
        project.settings.independent = true;
        r = validate::Check(project);
        CHECK(!NCode(r, "capacity") && !NCode(r, "gap"));
        stake::Design e; for (int a = 0; a < 8; a++) e.f.push_back(Road(a, {P(0, a * 10, 10, 1, 50u + a), P(10, a * 10, 10, 2, 60u + a)}));
        r = validate::Check(In(e)); CHECK(NCode(r, "colours-full") == 1);
        stake::Design bad; bad.f.push_back(Road(9, {P(0, 0, 0, 1, 1), P(5, 0, 0, 2, 2)}));
        r = validate::Check(In(bad)); CHECK(NCode(r, "colour-range") == 1);
    }
    {   // Project slots have no native colour limit. Geometry warnings still target the correct points.
        stake::Design many;
        for (int a = 0; a < 66; ++a) {
            auto f = Road(a, {P(0, 10 * a, 10, 1, 2u * a + 1), P(10, 10 * a, a == 65 ? 20 : 10, 2, 2u * a + 2)});
            f.elementId = uint32_t(a + 1);
            many.f.push_back(f);
        }
        auto in = In(many); in.settings.independent = true;
        const auto report = validate::Check(in);
        CHECK(!NCode(report, "colour-range") && !NCode(report, "colours-full"));
        const auto* issue = Find(report, "grade-max");
        CHECK(issue && issue->refs.size() == 2 && issue->refs[0].area == 65 && issue->refs[0].id == 131);
        CHECK(issue && issue->message.find("R66.1") != std::string::npos);
    }
    {   // grades: 12 % between ok 10 and max 15 = advisory, 20 % = warning
        stake::Design d; d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(10, 0, 11.2, 2, 2), P(20, 0, 13.2, 3, 3)}));
        auto in = In(d); in.settings.gradeOkPct = 10; in.settings.gradeMaxPct = 15;
        auto r = validate::Check(in);
        CHECK(NCode(r, "grade-ok") == 1 && NCode(r, "grade-max") == 1);
        CHECK(r.findings[0].severity == Severity::Warning && r.findings[0].refs.size() == 2 && r.findings[0].refs[0].id == 2);   // sorted: warning first
        CHECK(r.Count(Severity::Advisory) == 1);
    }
    {   // bank over the advisory limit (10 %): an advisory naming the road and stick; at or under it, level, or unset = none
        stake::Design d; d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(10, 0, 10, 2, 2), P(10, 10, 10, 3, 3), P(10, 20, 10, 4, 4)}));
        auto in = In(d);
        in.bendBank = [](size_t, size_t p) { return p == 1 ? 20.0 : p == 2 ? 10.0 : 0.0; };
        auto r = validate::Check(in);
        CHECK(NCode(r, "bank-high") == 1);
        const auto* f = Find(r, "bank-high");
        CHECK(f && f->severity == Severity::Advisory && f->refs.size() == 1 && f->refs[0].id == 2);
        CHECK(f && f->message.find("Red stick 2") != std::string::npos && f->message.find("Red road") != std::string::npos);
        CHECK(f && f->message.find("11.3\xC2\xB0") != std::string::npos && f->message.find("5.7\xC2\xB0") != std::string::npos);
        in.settings.bankAdvisoryPct = 0; CHECK(NCode(validate::Check(in), "bank-high") == 0);   // switched off
        in.settings.bankAdvisoryPct = 25; CHECK(NCode(validate::Check(in), "bank-high") == 0);  // under a raised limit
        in.bendBank = nullptr; in.settings.bankAdvisoryPct = validate::kBankAdvisory; CHECK(validate::Check(in).findings.empty());
    }
    {   // bend radius vs vehicle minimum: advisory, labelled unverified; not for straight points
        stake::Design d; d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(10, 0, 10, 2, 2), P(10, 10, 10, 3, 3), P(10, 20, 10, 4, 4)}));
        auto in = In(d); in.settings.vehicleMinRadius = 9; in.settings.vehicleName = "haul truck";
        in.bendRadius = [](size_t, size_t p) { return p == 1 ? 5.0 : p == 2 ? 12.0 : 0.0; };
        auto r = validate::Check(in);
        CHECK(NCode(r, "bend-radius") == 1);
        const auto* f = Find(r, "bend-radius");
        CHECK(f && f->severity == Severity::Advisory && f->refs.size() == 1 && f->refs[0].id == 2);
        CHECK(f && f->message.find("not verified in game") != std::string::npos);
        CHECK(chinese(f).find(l10n::LayerHaul.text[zh]) != std::string::npos);
        CHECK(chinese(f).find("5.0 m") != std::string::npos && chinese(f).find("9.0 m") != std::string::npos);
        in.settings.vehicleMinRadius = 0; CHECK(validate::Check(in).findings.empty());   // tracks turn on the spot
    }
    {   // a too-tight / too-sharp bend supplies its fitting radius (align.h fitR) and is reported too: well under the minimum
        stake::Design d; d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(1, 0, 10, 2, 2), P(1, 1, 10, 3, 3), P(10, 1, 10, 4, 4)}));
        auto in = In(d); in.settings.vehicleMinRadius = 9;
        in.bendRadius = [](size_t, size_t p) { return p == 1 ? 0.4 : p == 2 ? 0.1 : 0.0; };   // tight, then sharp
        auto r = validate::Check(in);
        CHECK(NCode(r, "bend-radius") == 2);
    }
    {   // connections: join at the same height ok; wrong height; near miss; far away
        auto base = [](double endY, double endZ) {
            stake::Design d;
            d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(40, 0, 10, 2, 2)}));
            d.f.push_back(Road(1, {P(20, endZ, endY, 1, 11), P(20, 30, 10, 2, 12)}));
            return d;
        };
        auto d = base(10, 0.7); CHECK(validate::Check(In(d)).findings.empty());
        d = base(11, 0.7); auto r = validate::Check(In(d));
        CHECK(NCode(r, "join-height") == 1 && Find(r, "join-height")->refs[0].id == 11);
        l10n::Sentence t{zh};
        const auto point = t(l10n::CheckStickNumber, {"Blue", "1"});
        CHECK(chinese(Find(r, "join-height")) == t(l10n::CheckAbove, {point, "Red", "1.00 m"}));
        readout::standard = true;
        d = base(9, 0.7); r = validate::Check(In(d));
        readout::standard = false;
        CHECK(chinese(Find(r, "join-height")) == t(l10n::CheckBelow, {point, "Red", "3.28 ft"}));
        CHECK(Find(r, "join-height")->message == "Blue stick 1 meets the Red road 3.28 ft below it (heights do not match).");
        d = base(10, 2.0); r = validate::Check(In(d)); CHECK(NCode(r, "join-near-miss") == 1);
        d = base(10, 8.0); r = validate::Check(In(d)); CHECK(r.findings.empty());
    }
    {   // short roads and small pads
        stake::Design d;
        d.f.push_back(Road(0, {P(0, 0, 10, 1, 1), P(1, 0, 10, 2, 2)}));
        d.f.push_back(Road(1, {P(0, 20, 10, 1, 3)}));
        d.f.push_back(Road(2, {P(0, 40, 10, 1, 4), P(5, 40, 10, 2, 5)}, true));
        d.f.push_back(Road(3, {P(0, 60, 10, 1, 6), P(5, 60, 10, 2, 7), P(5, 65, 10, 3, 8)}, true));
        auto r = validate::Check(In(d));
        CHECK(NCode(r, "road-short") == 2 && NCode(r, "pad-small") == 1);
        CHECK(Find(r, "pad-small")->refs.size() == 2);
        d.f[2].name = "Pit {1} 50%";
        r = validate::Check(In(d));
        d.f.clear();
        CHECK(chinese(Find(r, "pad-small")).find("Pit {1} 50%") != std::string::npos);
    }
    {   // many findings: capped per code, with one summary; ids of 0 give no ref
        stake::Design d; stake::Feature f = Road(0, {});
        for (int i = 0; i < 100; i++) f.pts.push_back(P(i * 0.1, 0, 10, i + 1, 0));
        d.f.push_back(f);
        auto r = validate::Check(In(d));
        CHECK(NCode(r, "gap") == validate::kPerCodeCap && NCode(r, "gap-more") == 1);
        CHECK(Find(r, "gap")->refs.empty());
        CHECK(chinese(Find(r, "gap-more")).find("gap") != std::string::npos);
        CHECK(chinese(Find(r, "gap")).find("0.50 m") != std::string::npos);
    }
    CHECK(validate::Check(validate::Input()).findings.empty());
    printf("validate: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
