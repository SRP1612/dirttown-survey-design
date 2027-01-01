#include "../src/settings_spec.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
int main() {
    using namespace settings_spec;
    Values v;
    assert(!strcmp(kGroups[0],"Tracking & Bucket Limiter"));
    for (const auto& spec : kSettings) {
        int matches = 0;
        for (const auto* group : kGroups) if (!strcmp(group,spec.group)) ++matches;
        assert(matches == 1);
    }
    for (auto key : {"excavator limiter","blades follow curves","off plane tolerance m"})
        assert(FindSpec(key) && !strcmp(FindSpec(key)->group,kGroups[0]));
    assert(ChoicesFor("minimap lines").isBool && CurrentValueString("minimap lines", v)=="on");
    assert(!ChoicesFor("experimental guest bake").isBool);
    assert(ValidateSetting("minimap lines","False").normalizedValue=="off");
    assert(!ValidateSetting("minimap lines","roads").ok);
    assert(v.excavatorLimiter=="hard" && ChoicesFor("excavator limiter").count==3);
    assert(ValidateSetting("excavator limiter","Soft").normalizedValue=="soft");
    assert(ValidateSetting("excavator limiter","OFF").normalizedValue=="off");
    assert(!ValidateSetting("excavator limiter","0.5").ok);
    assert(v.trackTarget=="under blade" && !ChoicesFor("track target").isBool && ValidateSetting("track target","Selected").normalizedValue=="selected");
    assert(!ValidateSetting("track target","nearest").ok && TrackUnderBlade("") && TrackUnderBlade("under blade") && !TrackUnderBlade(" Selected "));
    assert(SlipFooter("", "") == "Map: unbound   Keys: unbound");
    bool trackingHint = false;
    for (const auto& spec : kSettings) {
        if (strcmp(spec.name, "blades follow curves") != 0) continue;
        trackingHint = spec.shortcut && !strcmp(spec.shortcut, "follow curves") && !strstr(spec.help, "Ctrl+T");
    }
    assert(trackingHint);
    KeyBindings keys;
    keys.keyMap.clear();
    keys.keyRamp = "none";
    const auto tip = OnboardingTip(MapMode::View, keys);
    assert(tip.find("Apply ramp") != std::string::npos && tip.find("Ctrl+M") == std::string::npos);
    assert(SlipFooter("Ctrl+M", "Num.") == "Map: Ctrl+M   Keys: Num.");
    for (const auto& spec : kSettings) { auto r = ValidateSetting(spec.name, CurrentValueString(spec.name, v), v); assert(r.ok && !r.clamped); }
    assert(ValidateSetting("undo steps", "0").normalizedValue == "1");
    assert(ValidateSetting("undo steps", "501").normalizedValue == "500");
    assert(ValidateSetting("undo steps", "150").normalizedValue == "150");
    assert(!ValidateSetting("unknown", "1").ok);
    assert(!ValidateSetting("edit step", "nan").ok);
    assert(ValidateSetting("edit step", "100").normalizedValue == "5");
    assert(ValidateSetting("curve radius", "999").normalizedValue == "999");
    assert(ValidateSetting("slope reach m", "200").clamped);
    assert(ValidateSetting("pad max edge m", "1").normalizedValue == "2");
    assert(ValidateSetting("coverage wait s", "20").normalizedValue == "20");
    assert(ValidateSetting("coverage wait s", "0").normalizedValue == "5"); // never unlimited or instant
    assert(ValidateSetting("coverage wait s", "600").normalizedValue == "60");
    assert(ValidateSetting("off plane tolerance m", "0.15").normalizedValue == "0.15");
    assert(ValidateSetting("off plane tolerance m", "0.001").normalizedValue == "0.02");
    assert(ValidateSetting("off plane tolerance m", "5").normalizedValue == "2");
    // Off or 5 to 50 cm. Separate from the off-plane tolerance, with no unlimited choice.
    assert(!strcmp(FindSpec("hold grade handover cm")->group,kGroups[0]) && v.holdHandoverCm == 15);
    assert(CurrentValueString("hold grade handover cm", v) == "15" && ChoicesFor("hold grade handover cm").count == 11);
    for (auto off : {"off", " OFF ", "0"}) assert(ValidateSetting("hold grade handover cm", off).normalizedValue == "off" && HandoverCm(off) == 0);
    assert(ValidateSetting("hold grade handover cm", "3").normalizedValue == "5");
    assert(ValidateSetting("hold grade handover cm", "-10").normalizedValue == "5");
    assert(ValidateSetting("hold grade handover cm", "500").normalizedValue == "50");
    assert(!ValidateSetting("hold grade handover cm", "always").ok);
    assert(HandoverCm("30") == 30 && HandoverCm("17") == 17 && HandoverCm("") == 15 && HandoverCm("always") == 15);
    assert(LoaderCaptureCm("") == 60.96 && LoaderCaptureCm("invalid") == 60.96);
    assert(LoaderCaptureCm("3") == 5 && LoaderCaptureCm("17") == 15 && LoaderCaptureCm("30") == 30);
    assert(LoaderCaptureCm("61") == 60.96 && LoaderCaptureCm("91") == 91.44 && LoaderCaptureCm("150") == 91.44);
    const auto heights = ChoicesFor("loader capture cm");
    assert(CurrentValueString("loader capture cm", v) == "60.96" && heights.count == 8);
    for (int i=0; i<heights.count; ++i) {
        Values saved = v;
        saved.loaderCaptureCm = LoaderCaptureCm(heights.items[i]);
        assert(CurrentValueString("loader capture cm", saved) == heights.items[i]);
    }
    v.holdHandoverCm = 0; assert(CurrentValueString("hold grade handover cm", v) == "off"); v.holdHandoverCm = 15;
    assert(ValidateSetting("grade max percent", "5", v).normalizedValue == "15");
    {
        const auto wide = ValidateSetting("road width m", "60.25");
        assert(wide.ok && wide.clamped && wide.normalizedValue == "25");
        assert(wide.message.find("limited to 25 m") != std::string::npos);
        const auto narrow = ValidateSetting("road width m", "0.5");
        assert(narrow.ok && !narrow.clamped && narrow.normalizedValue == "0.5");
        assert(narrow.message.find("Below the recommended minimum") != std::string::npos);
        assert(ValidateSetting("road width m", "25").message.empty());
        assert(ValidateSetting("road width m", "1").message.empty());
        assert(!ValidateSetting("road width m", "0").ok);
        assert(!ValidateSetting("road width m", "nan").ok);
        assert(ValidateSetting("road width m", "1e50").normalizedValue == "25");
    }
    assert(NeedsNumLockWarning(false, {"Ctrl+Numpad4"}));
    assert(!NeedsNumLockWarning(true, {"Numpad9"}));
    assert(!NeedsNumLockWarning(false, {"Ctrl+M"}));
    // 6.6A: the Num Lock warning checks every binding whose mod.toml default is a numpad key (the loop keys were missing)
    {
        FILE* f = fopen("../mod.toml", "rb"); assert(f);
        std::string t; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) t.append(b, n); fclose(f);
        int numpad = 0; std::string name;
        for (size_t at = 0, end; at < t.size(); at = end + 1) {
            end = t.find('\n', at); if (end == std::string::npos) end = t.size();
            std::string line = t.substr(at, end - at); if (!line.empty() && line.back() == '\r') line.pop_back();
            auto value = [&](const char* key) -> std::string {
                const std::string k = std::string(key) + " = \"";
                return line.rfind(k, 0) == 0 && line.size() > k.size() ? line.substr(k.size(), line.size() - k.size() - 1) : std::string("\x01");
            };
            if (value("name") != "\x01") name = value("name");
            const std::string d = value("default");
            if (d == "\x01" || !NeedsNumLockWarning(d)) continue;
            numpad++;
            bool listed = false; for (const char* k : kNumLockBindings) listed |= name == k;
            if (!listed) printf("Num Lock warning misses \"%s\" (%s)\n", name.c_str(), d.c_str());
            assert(listed);
        }
        assert(numpad == int(sizeof kNumLockBindings / sizeof *kNumLockBindings));
    assert(t.find("experimental guest bake") == std::string::npos);
        // 6.6A: the bake / curve sticks help names the colour they really use (locked empty colours are skipped)
        assert(t.find("first colour with no sticks") == std::string::npos);
        assert(t.find("first unlocked colour with no sticks") != std::string::npos);
    }
    // Fixed-choice settings show as toggles / dropdowns; every choice must validate to itself.
    for (const auto& m : kSettings) {
        const Choices ch = ChoicesFor(m.name);
        for (int i = 0; i < ch.count; i++) { auto r = ValidateSetting(m.name, ch.items[i]); assert(r.ok && r.normalizedValue == ch.items[i]); }
    }
    const auto languages = ChoicesFor("language");
    assert(languages.count == l10n::count && v.language == "en");
    assert(LanguageIndex("en") == 0 && LanguageIndex("zh-CN") == 1);
    const int de = LanguageIndex("de");
    assert(de > 1 && de < languages.count && !strcmp(languages.items[de], "de"));
    assert(ValidateSetting("language", " DE ").normalizedValue == "de");
    assert(!strcmp(FindSpec("language")->help, l10n::MapLanguageTip.text[0]));
    assert(ValidateSetting("language", " FR ").normalizedValue == "fr");
    assert(ValidateSetting("language", " ZH-cn ").normalizedValue == "zh-CN");
    assert(!ValidateSetting("language", "unknown").ok);
    assert(v.bankUnits=="degrees" && ChoicesFor("bank units").count==2);
    assert(ValidateSetting("bank units"," Percent ").normalizedValue=="percent");
    assert(!ValidateSetting("bank units","grads").ok);
    assert(ChoicesFor("readout units").count == 2 && v.readoutUnits == "metric" && v.volumeUnits == "auto");
    assert(ValidateSetting("readout units", " Standard ").normalizedValue == "standard");
    assert(!ValidateSetting("readout units", "unknown").ok);
    assert(ChoicesFor("volume units").count == 3 && ChoicesFor("road curves").isBool && ChoicesFor("edit step").count == 0);
    for (auto name : {"bank angle deg", "bank max deg"}) {
        assert(ValidateSetting(name, "45").ok && !ValidateSetting(name, "45").clamped);
        assert(ValidateSetting(name, "12.75").normalizedValue == "12.75");
        assert(ValidateSetting(name, "100").normalizedValue == "45");
        assert(ValidateSetting(name, "-1").normalizedValue == "0");
    }
    assert(SlipMapDetailsText() == "More details on the S&D map");
    puts("settings_spec: all checks passed");
}
