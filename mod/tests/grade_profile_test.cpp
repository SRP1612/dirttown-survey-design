#include "../src/grade_profile.h"
#include <cassert>
#include <cstdio>
#include <map>

int main() {
    using namespace grade_profile;
    auto dirs = Loaded("mod: loaded 'pack' 3 from C:\\Town\\42/workshop-mods\\17\r\n"
                       "mod: loaded 'other' 2 from C:/Town/42/mods/../elsewhere\n"
                       "mod: loaded 'wrong' 2 from C:/Town/43/mods/other\n","C:\\Town\\42");
    assert(dirs.size()==1 && dirs.front()=="C:/Town/42/workshop-mods/17");
    const std::string root = dirs.front()+"/";
    std::map<std::string,std::string> files;
    files[root+"mod.toml"] = R"(
        [[item]]
        id = "forks"
        file = "forks.toml"
        [[item]]
        id = "new_machine"
        file = "machine.toml"
    )";
    const std::string spec = R"(
        [scripts]
        step = "tool.luau"
        [[grade_hold]]
        name = "hold"
        edge = { body = "blade", across = [1,0,0], width = 7.4 }
        tilt_lock = true
        releases = "float"
    )";
    files[root+"machine.toml"] = spec;
    const std::string script = R"(
        local hold = machine.grade("hold")
        function step(dt)
            if machine.lever("lift") > tune.hold_release then hold:let_go() end
            if hold:engaged() then
                lift:ask(hold:error())
                if hold:locked() then tilt:ask(hold:cross_error()) end
            end
        end
    )";
    files[root+"tool.luau"] = script;
    auto resolve = [&] {
        return Resolve("delivered_new_machine",dirs,[&](auto path){ return files.at(path); });
    };
    assert(resolve().mode==Mode::Full && resolve().width==7.4f);
    files[root+"tool.luau"] = script.substr(0,script.find("hold:let_go()")) +
        "-- hold:let_go()\n" + script.substr(script.find("if hold:engaged()"));
    assert(resolve().mode==Mode::Guidance);
    files[root+"tool.luau"] = script;
    files[root+"machine.toml"] = spec + "\nservo = { drives = \"ram\" }\n";
    assert(resolve().mode==Mode::Guidance);
    files[root+"machine.toml"] = spec + "\n[[grade_hold]]\n";
    assert(resolve().mode==Mode::Guidance);
    files[root+"machine.toml"] = R"(
        [scripts]
        step = "tool.luau"
        [[grade_hold]]
        name = "grade"
        edge = { body = "bucket", across = [1,0,0], width = 2.15 }
    )";
    files[root+"tool.luau"] = R"(
        local h = machine.grade("grade")
        function step(dt)
        if machine.lever("boom") > 0 then h:let_go() end
        if h:engaged() then boom:ask(h:error()) end
        end
    )";
    assert(resolve().mode==Mode::Elevation && resolve().excavator==Boom::None);
    const auto bucket=files[root+"machine.toml"];
    files[root+"machine.toml"]=R"(
        [[control]]
        name="swing"
        [[control]]
        name="stick"
        kind="axis"
        ends=["out","in"]
        [[control]]
        name="tilt"
        kind="axis"
        ends=["dump","curl"]
        [[control]]
        name="boom"
        kind="axis"
        ends=["up", "down"]
    )"+bucket;
    assert(resolve().excavator==Boom::None);
    auto& def=files[root+"machine.toml"];
    def.replace(def.rfind("ends="),def.find('\n',def.rfind("ends="))-def.rfind("ends="),
                R"(ends=["down", "up"])");
    assert(resolve().excavator==Boom::Boom);
    assert(std::string_view(resolve().stick)=="stick" && std::string_view(resolve().curl)=="tilt");
    files[root+"machine.toml"] += "\nedge = \"pinned\"\n";
    assert(resolve().mode==Mode::Guidance);
    files[root+"mod.toml"] = "[[item]]\nid=\"new_machine\"\nfile=\"../other.toml\"";
    assert(resolve().mode==Mode::Guidance);
    puts("PASS loaded item resolution, grade modes, missing release, servo and attachment fallback");
}
