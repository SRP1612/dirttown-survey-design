// The guided-test step logic without ImGui: advances only on evidence or Skip / Next with the map open.
#define TESTGUIDE_NO_UI
#include "../src/test_guide.h"
#include <cassert>
#include <cstring>

using namespace testguide;

static bool Is(const Emit& e, const char* id, Status s) { return e.id && std::strcmp(e.id, id) == 0 && e.status == s; }
static bool None(const Emit& e) { return e.id == nullptr; }

int main() {
    const auto custom = [](const char* name) -> std::string { return std::string(name) + "-custom"; };
    const auto off = [](const char*) -> std::string { return {}; };
    for (const Step& step : kSteps) {
        assert(Action(step, custom).find("Ctrl+") == std::string::npos);
        if (step.setting) {
            assert(Action(step, custom).find(custom(step.setting)) != std::string::npos);
            assert(Action(step, off).find("unbound") != std::string::npos);
        }
    }
    assert(Action(kSteps[2], custom).find("grade road-custom") != std::string::npos);
    assert(Action(kSteps[3], custom).find("undo edit-custom") != std::string::npos);
    Guide g;
    Inputs in;
    // RR1 (capture, map needed): F8 with the map closed does nothing; Skip / Next ignored with the map closed
    in.captured = true;
    assert(None(Update(g, in)) && g.at == 0);
    assert(None(Update(g, in, 1)) && g.at == 0);
    in.mapOpen = true; in.captured = false;
    assert(None(Update(g, in)) && g.at == 0);
    in.captured = true;
    assert(Is(Update(g, in), "RR1", Status::Observed) && g.at == 1);
    in.captured = false;
    // RR2: a full FROM / TO mark moves on
    assert(None(Update(g, in)));
    in.marked = true;
    assert(Is(Update(g, in), "RR2", Status::Observed));
    // RR3: F8 alone does nothing; the ramp flag is consumed
    in.captured = true;
    assert(None(Update(g, in)));
    in.captured = false; in.ramped = true; in.undone = true;
    assert(Is(Update(g, in), "RR3", Status::Observed) && !in.ramped && in.undone);
    // RR4: the undo flag, consumed
    assert(Is(Update(g, in), "RR4", Status::Observed) && !in.undone);
    // BC4: needs a banked bend; F8 without one does nothing
    in.captured = true;
    assert(None(Update(g, in)));
    assert(Missing(kSteps[g.at], in).find("bank") != std::string::npos);
    in.banked = true;
    assert(Is(Update(g, in), "BC4", Status::Observed));
    // BC1: world view, so F8 with the map open does nothing; Skip works with the map open
    assert(None(Update(g, in)));
    assert(Is(Update(g, in, 2), "BC1", Status::Skipped));
    // PM2: Next with the map open
    assert(Is(Update(g, in, 1), "PM2", Status::Next));
    // PM3: needs trim and the map closed
    in.mapOpen = false;
    assert(None(Update(g, in)));
    in.trim = true;
    assert(Is(Update(g, in), "PM3", Status::Observed));
    assert(g.Done() && g.at == kCount);
    assert(None(Update(g, in, 1)));
    assert(g.status[0] == Status::Observed && g.status[5] == Status::Skipped && g.status[6] == Status::Next);
    // Reset
    Reset();
    assert(detail::State().at == 0);
    assert(std::strcmp(Name(Status::Skipped), "skipped") == 0 && std::strcmp(Name(Status::Next), "next") == 0 &&
           std::strcmp(Name(Status::Observed), "observed") == 0);
    // BreakLines: spaces only, never inside a word (in game "open the map" broke as "open t / he map")
    {
        auto chars = [](const std::string& t) { return float(t.size()); };   // 1 unit a character
        const auto l = BreakLines("Set pad max edge m = 20 so a pad is trimmed; open the map.", 50, chars);
        assert(l.size() == 2 && l[0] == "Set pad max edge m = 20 so a pad is trimmed; open" && l[1] == "the map.");
        for (const auto& line : l) assert(line.size() <= 50 && line.front() != ' ' && line.back() != ' ');
        const auto w = BreakLines("a verylongwordthatdoesnotfit b", 10, chars);   // too wide: its own line, unbroken
        assert(w.size() == 3 && w[0] == "a" && w[1] == "verylongwordthatdoesnotfit" && w[2] == "b");
        assert(BreakLines("", 10, chars).empty() && BreakLines("   ", 10, chars).empty());
        assert(BreakLines("  two  spaces ", 40, chars).size() == 1 && BreakLines("  two  spaces ", 40, chars)[0] == "two spaces");
    }
    {
        auto chars = [](const std::string& t) { return float(t.size()); };
        const auto lines = BreakFit("N -173.320 longword", 4, chars);
        assert(lines.size() == 4 && lines[0] == "N" && lines[1] == "-173.320" && lines[2] == "long" && lines[3] == "word");
        const std::string han = "\xe5\xa1\xab"; // U+586B
        const auto mixed = BreakFit(han + han + "-0.25m" + han, 6, chars);
        assert(mixed.size() == 3 && mixed[0] == han + han && mixed[1] == "-0.25m" && mixed[2] == han);
        // A full first line must leave room for the comma on the next, with its preceding character.
        const std::string comma = "\xef\xbc\x8c", stop = "\xe3\x80\x82";
        const std::string angle = "360\xc2\xb0";
        const auto rotation = BreakFit(han + angle + comma + han, 8, chars);
        assert(rotation.size() == 3 && rotation[1] == angle + comma);
        const auto punct = BreakFit(han + han + comma + han + stop, 6, chars);
        assert(punct.size() == 3 && punct[0] == han && punct[1] == han + comma && punct[2] == han + stop);
        const std::string key = "\xe6\x8c\x89 Enter \xe9\x94\xae"; // press the Enter key
        const auto tip = BreakFit(han + han + comma + han + key + han + stop, 20, chars);
        assert(tip.size() == 2 && tip[0] == han + han + comma + han && tip[1] == key + han + stop);
        const auto narrow = BreakFit(han + " Ctrl+D " + han + stop, 1, chars);
        assert(narrow.size() == 3 && narrow[0] == han && narrow[1] == "Ctrl+D" && narrow[2] == han + stop);
        const std::string open = "\xef\xbc\x88", close = "\xef\xbc\x89";
        const auto closing = BreakFit(han + han + "226" + close + stop, 9, chars);
        assert((closing == std::vector<std::string>{han + han, "226" + close + stop}));
        const auto opening = BreakFit(han + open + han + "-0.25m" + close + stop, 6, chars);
        assert((opening == std::vector<std::string>{han, open + han, "-0.25m" + close + stop}));
        const auto keyGroup = BreakFit(han + open + key + close + stop, 24, chars);
        assert((keyGroup == std::vector<std::string>{han, open + key + close + stop}));
        const auto words = BreakFit("game's straight lines", 12, chars);
        assert(words.size() == 3 && words[0] == "game's" && words[1] == "straight" && words[2] == "lines");
    }
    // DT-0003: "yd" and its superscript three landed on separate lines of the Chinese slip.
    {
        auto glyphs = [](const std::string& t) {
            size_t n = 0;
            for (unsigned char c : t) n += (c & 0xc0) != 0x80;
            return float(n);
        };
        const auto plain = [](std::string t) { std::erase(t, ' '); return t; };
        const std::string cut = "\xe6\x8c\x96\xe6\x96\xb9", fill = "\xe5\xa1\xab\xe6\x96\xb9";
        const std::string stop = "\xe3\x80\x82", open = "\xef\xbc\x88", close = "\xef\xbc\x89";
        int split = 0;
        for (const std::string unit : {"m\xc2\xb3", "yd\xc2\xb3", "m\xc2\xb2", "ft\xc2\xb2", "t/m\xc2\xb3"}) {
            const std::string value = "5978.1 " + unit;
            for (const std::string& text : {
                    cut + " 12345.6 / " + fill + " " + value, fill + value + stop, cut + open + value + close + stop,
                    cut + open + unit + close, "cut 12345.6 / fill " + value, value + " short", value, unit,
                    open + value + close, open + unit + close}) {   // the last two: full-width text without Han
                for (int width = 1; width <= 48; ++width) {
                    std::string joined;
                    bool whole = false, together = false;
                    for (const auto& line : BreakFit(text, float(width), glyphs)) {
                        joined += line;
                        whole |= line.find(unit) != std::string::npos;
                        together |= line.find(value) != std::string::npos;
                    }
                    assert(plain(joined) == plain(text));   // only spaces at the breaks may go
                    // The value stays with its unit once both, and any punctuation around them, fit on a line.
                    const bool fits = text.find(value) != std::string::npos && width >= glyphs(open + value + close + stop);
                    if (!whole || (fits && !together)) {
                        if (++split <= 12) std::fprintf(stderr, "split at width %d: %s\n", width, text.c_str());
                    }
                }
            }
        }
        if (split) std::fprintf(stderr, "%d wraps split a unit\n", split);
        assert(split == 0);
        // Too narrow for both: break at the space, so the pair never makes a line wider than its longest part.
        const std::string yards = "yd\xc2\xb3";
        assert((BreakFit(fill + " 5978.1 " + yards, 9, glyphs) == std::vector<std::string>{fill + " 5978.1", yards}));
        assert((BreakFit(fill + " 5978.1 " + yards, 10, glyphs) == std::vector<std::string>{fill, "5978.1 " + yards}));
        assert((BreakFit("fill 5978.1 " + yards, 9, glyphs) == std::vector<std::string>{"fill", "5978.1", yards}));
        assert((BreakFit("fill 5978.1 " + yards, 11, glyphs) == std::vector<std::string>{"fill", "5978.1 " + yards}));
        // Closing punctuation counts towards the fit.
        assert((BreakFit(fill + "5978.1 " + yards + stop, 10, glyphs) == std::vector<std::string>{fill + "5978.1", yards + stop}));
    }
    std::puts("test_guide_test: ok");
    return 0;
}
