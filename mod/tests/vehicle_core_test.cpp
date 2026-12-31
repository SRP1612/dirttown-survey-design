// What an update may change without losing a review, and which tier each installed vehicle gets.
// vehicle_core_test.exe [pack folder...] prints one line per vehicle. It reads files and writes nothing.
#undef NDEBUG
#define NOMINMAX
#include "../src/vehicle_presets.h"
#include "../src/vehicle_catalog.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
using std::string;

static const string kScript=R"(-- a grader
local lift = machine.ram("lift_ram")
local horn = machine.ram("horn")
local hold = machine.grade("survey")
local GAIN, DEAD = 8, 0.003

local function clamp(x)
    return math.max(-1, math.min(1, x))
end
local function honk()
    horn:ask(1, 1)
end
local function grade(manual)
    local step = 0
    if math.abs(manual) > tune.release then hold:let_go() end
    if hold:engaged() then lift:ask(clamp(GAIN * hold:error()), 1) end
end
function step(dt)
    honk()
    grade(machine.lever("lift"))
end
)";
static const string kDefinition=R"(name = "Grader v1"
[scripts]
step = "a.luau"
[tune]
release = { value = 0.1 }
horn_s = { value = 1 }
[[control]]
name = "lift"
label = "Lift"   # shown in the menu
kind = "axis"
ends = ["Down", "Up"]
key = "I / K"
[[control]]
name = "horn"
kind = "press"
[[joint]]
name = "height"
kind = "slider"
parent = "frame"
child = "blade"
axis = [0, 1, 0]
[[ram]]
name = "lift_ram"
joint = "height"
rate = 0.3
[[grade_hold]]
name = "survey"
edge = { body = "blade", across = [1, 0, 0], width = 4 }
)";
static string Swap(string s,const string& a,const string& b) {
    const auto at=s.find(a);
    assert(at!=s.npos);
    return s.replace(at,a.size(),b);
}
static string Print(const string& d,const string& s) { return vehicle_core::Fingerprint(d,s,"grade","frame/height:slider/blade","lift"); }
static void Fingerprints() {
    const auto good=Print(kDefinition,kScript);
    assert(!good.empty());
    auto script=[&](const char* a,const char* b) { return Print(kDefinition,Swap(kScript,a,b)); };
    auto file=[&](const char* a,const char* b) { return Print(Swap(kDefinition,a,b),kScript); };
    // Nothing here touches the blade.
    string windows;
    for (char c:kScript) {if (c=='\n') windows+='\r';windows+=c;}
    assert(Print(kDefinition,windows)==good);
    assert(script("-- a grader","-- a better grader")==good && script("horn:ask(1, 1)","horn:ask(0.5, 1)")==good);
    assert(script("    honk()\n","    honk()\n    honk()\n")==good && script("local horn = machine.ram(\"horn\")\n","")==good);
    assert(file("Grader v1","Grader v2")==good && file("\"I / K\"","\"Up / Down\"")==good && file("label = \"Lift\"","label = \"Blade\"")==good);
    assert(file("horn_s = { value = 1 }","horn_s = { value = 2 }")==good && file("kind = \"press\"","kind = \"hold\"")==good);
    // Everything here does, directly or through what it calls.
    for (auto [a,b]:{std::pair{"GAIN * hold","-GAIN * hold"},{"math.max(-1","math.max(-2"},{"8, 0.003","9, 0.003"},{"\"lift_ram\"","\"tilt_ram\""},
                     {"> tune.release","> 0.5"},{"grade(machine.lever(\"lift\"))","grade(0)"},{"machine.grade(\"survey\")","machine.grade(\"other\")"}}) {
        const auto changed=script(a,b);
        assert(!changed.empty() && changed!=good);
    }
    for (auto [a,b]:{std::pair{"value = 0.1","value = 0.4"},{"axis = [0, 1, 0]","axis = [0, -1, 0]"},{"rate = 0.3","rate = 0.9"},
                     {"[\"Down\", \"Up\"]","[\"Up\", \"Down\"]"},{"width = 4","width = 5"}}) {
        const auto changed=file(a,b);
        assert(!changed.empty() && changed!=good);
    }
    // No answer beats a wrong one.
    assert(script("local function grade(","local function other(").empty() && script("-- a grader","--[[ a grader ]]").empty());
    assert(script("local function honk()","local function clamp()").empty() && script("8, 0.003","{\n").empty());
    assert(file("[[grade_hold]]","[[grade_pad]]").empty() && Print("","").empty());
}
static void Matching() {
    using namespace vehicle_presets;
    for (const auto& g:grades) {
        assert(g.roots.empty()==g.core.empty());
        calibration::Model m;
        m.id=g.id;m.build="8bc760ee0dcf";m.revision="999-1";m.attachment="none";m.fixedWidth=g.width;
        assert(!MatchGrade(m,g.width).grade && MatchGrade(m,g.width).refusal);
        m.core="1";
        assert(!MatchGrade(m,g.width).grade);
        if (g.core.empty()) continue;
        m.core=g.core;                                       // still needs its joints
        assert(!MatchGrade(m,g.width).grade && string(MatchGrade(m,g.width).refusal).find("linkage")!=string::npos);
    }
}
static string Load(const string& path) {
    std::ifstream in(path,std::ios::binary);
    std::stringstream s;
    s<<in.rdbuf();
    return s.str();
}
int main(int argc,char** argv) {
    Fingerprints();
    Matching();
    for (int i=1;i<argc;++i) {
        const std::vector<string> dirs{argv[i]};
        const auto found=vehicle_catalog::Scan("8bc760ee0dcf",dirs,Load);
        for (const auto& [id,draft]:found.items) {
            auto m=draft->model;
            m.attachment="none";
            m.core=vehicle_presets::Core(dirs,id,Load);
            const auto p=grade_profile::Resolve(id,dirs,Load);
            const auto match=vehicle_presets::MatchGrade(m,m.fixedWidth);
            if (!p.nativeHold && !p.leverOnly && p.mode==grade_profile::Mode::Guidance && !match.refusal && !match.grade) continue;
            const char* tier=match.grade?(match.updated?"reviewed controls, newer files":"reviewed files"):
                p.mode!=grade_profile::Mode::Guidance && !vehicle_presets::ReviewedPack(id)?grade_profile::Label(p.mode):
                p.nativeHold?"game Hold Grade":p.leverOnly?"lever braking":"GUIDANCE ONLY";
            printf("%-34s %-28s %-31s %s%s%s\n",id.c_str(),m.revision.c_str(),tier,match.refusal?match.refusal:p.reason,m.core.empty()?"":" core ",m.core.c_str());
        }
    }
    puts("PASS reviewed blade controls survive unrelated updates and nothing else");
}
