#include "../src/settings_spec.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace settings_spec;
    Values v;
    for (const auto& spec : kSettings) { auto r = ValidateSetting(spec.name, CurrentValueString(spec.name, v), v); assert(r.ok && !r.clamped); }
    assert(!ValidateSetting("unknown", "1").ok);
    assert(!ValidateSetting("edit step", "nan").ok);
    assert(ValidateSetting("edit step", "100").normalizedValue == "5");
    assert(ValidateSetting("curve radius", "999").normalizedValue == "999");
    assert(ValidateSetting("slope reach m", "200").clamped);
    assert(ValidateSetting("pad max edge m", "1").normalizedValue == "2");
    assert(ValidateSetting("grade max percent", "5", v).normalizedValue == "10");
    assert(NeedsNumLockWarning(false, {"Ctrl+Numpad4"}));
    assert(!NeedsNumLockWarning(true, {"Numpad9"}));
    assert(!NeedsNumLockWarning(false, {"Ctrl+M"}));
    puts("settings_spec: all checks passed");
}
