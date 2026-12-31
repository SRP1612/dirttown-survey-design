#include "../src/grade_profile.h"
#include <cassert>
#include <cstdio>
#include <map>

// Simulated logs in the game's own line order. Every name and folder is made up.
static void TestOwnMods() {
    using grade_profile::Loaded;
    using Dirs = std::vector<std::string>;
    const std::string root = "C:/Town/42";
    auto line = [&](const char* id, const char* folder) { return "mod: loaded '" + std::string(id) + "' 1 from " + root + folder + "\n"; };
    const std::string own = line("shared","/workshop-mods/1") + line("mine","/mods/mine");
    const Dirs mine{root+"/workshop-mods/1",root+"/mods/mine"};
    const std::string site = "audio: 2 beds\nsite 'hill' loaded in 1.0 s\n";
    assert(Loaded(own+site,root) == mine);
    // A guest plays with the host's set. The player's own list does not take it on.
    const std::string sent = "net: received the host's mod 'theirs', 5 byte(s), into " + root + "/remote-mods\n";
    const std::string joined = line("shared","/remote-mods/shared-1") + line("theirs","/remote-mods/theirs-2") +
        "net: playing with the host's 2 mod(s), 2 of this game's own 2 off for the session\n";
    assert(Loaded(own+sent+joined+site,root) == mine);
    assert(Loaded(own+sent+line("theirs","/remote-mods/theirs-2"),root) == mine);          // read while it is still written
    // The host's set served from the player's own copies, one of them normally switched off.
    assert(Loaded(own+site+line("shared","/workshop-mods/1")+line("off","/workshop-mods/9")+
        "net: playing with the host's 2 mod(s), 1 of this game's own 2 off for the session\n"+site,root) == mine);
    assert(Loaded(own+site+"net: playing with the host's 0 mod(s), 2 of this game's own 2 off for the session\n",root) == mine);
    // A guest's own seat runs on that set, wherever each mod came from, until the next read.
    const Dirs theirs{root+"/remote-mods/shared-1",root+"/remote-mods/theirs-2"};
    const auto late = own+site+line("shared","/workshop-mods/1")+line("off","/workshop-mods/9")+
        "net: playing with the host's 2 mod(s), 1 of this game's own 2 off for the session\n"+site;
    assert(Loaded(own+sent+joined+site,root,true) == theirs && Loaded(own+sent+joined,root,true) == theirs);
    assert(Loaded(late,root,true) == (Dirs{root+"/workshop-mods/1",root+"/workshop-mods/9"}));
    assert(Loaded(own+site,root,true) == mine);
    assert(Loaded(own+joined+site+own+"mod: removed the session's mods in "+root+"/remote-mods\n",root,true) == mine);
    // Back at the menu, or after a change there, the game reads the player's own again: the last read is the list.
    assert(Loaded(own+joined+site+own+"mod: removed the session's mods in "+root+"/remote-mods\n",root) == mine);
    const std::string again = "main menu: mods read again, a Workshop mod's snapshot changed\naudio: 1 bed\n";
    assert(Loaded(own+again+line("shared","/workshop-mods/1")+"mod: 'mine' switched off\n"+site,root) == Dirs{mine[0]});
    assert(Loaded(own+again+line("shared","/mods/shared")+site,root) == Dirs{root+"/mods/shared"});   // moved, not doubled
    assert(Loaded(own+again+site,root).empty());                                           // the last one removed
    // Other lines of the same read do not split it.
    assert(Loaded(line("shared","/workshop-mods/1")+"mod: refused 'bad': no mod.toml\n"+line("mine","/mods/mine"),root) == mine);
    // The game's order: loaded, inactive, refused. An inactive mod must not make the refused one look like a new read.
    assert(Loaded(own+"mod: inactive old: needs another mod\nmod: refused bad: no mod.toml\n"+site,root) == mine);
    assert(Loaded(own+again+own+"mod: inactive old: needs another mod\nmod: refused bad: no mod.toml\n"+site,root) == mine);
    for (const char* other : {"mod: cannot copy a into b: denied\n","pad: opened a pad\n","audio: 2 beds\n","mod: 'off' switched off\n"}) {
        assert(Loaded(line("shared","/workshop-mods/1")+other+line("mine","/mods/mine")+other+site,root) == mine);
        assert(Loaded(own+other+site+own+site,root) == mine);                              // a second read is not doubled
    }
}

int main() {
    using namespace grade_profile;
    TestOwnMods();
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
    // The game numbers repeat copies of a machine. An item whose own name ends in a number comes first.
    const auto named=[&](const char* name){ return Resolve(name,dirs,[&](auto path){ return files.at(path); }); };
    assert(named("delivered_new_machine_2").mode==Mode::Full && named("new_machine_14").width==7.4f);
    for (auto name:{"new_machine_","new_machine_0","new_machine_1","new_machine_02","new_machine_1234","new_machine_2_3","new_machine_b2"})
        assert(named(name).mode==Mode::Guidance && !named(name).width);
    assert(CopyOf("cat24m_2")=="cat24m" && CopyOf("cat24m").empty() && CopyOf("_2").empty() && CopyOf("").empty());
    assert(Is("delivered_cat24m_2","cat24m") && Is("cat24m","cat24m") && Is("cat_797","cat_797") && !Is("cat24m_centennial","cat24m") && !Is("",""));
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
    // Buckets that follow the game's own Hold Grade: an engine servo or a script that reads the height error.
    assert(resolve().nativeHold && resolve().slews);                        // pinned tool, script reads error()
    const auto hold = [&](const char* edge,const char* extra,const char* control) {
        files[root+"machine.toml"] = "[scripts]\nstep = \"tool.luau\"\n[[control]]\nname = \"" + std::string(control) +
            "\"\n[[grade_hold]]\nname = \"hold\"\nedge = " + edge + "\n" + extra + "\n";
        return resolve();
    };
    const auto kept = files[root+"tool.luau"];
    files[root+"tool.luau"] = "function step(dt) end";
    auto p = hold("\"pinned\"","servo = { drives = \"lift\" }","lift");
    assert(p.mode==Mode::Guidance && p.nativeHold && !p.slews);             // a servo loader
    assert(hold("\"pinned\"","servo = { drives = \"lift\", swing = \"turn\" }","lift").slews);
    assert(hold("\"pinned\"","servo = { drives = \"lift\" }","dipper").slews);
    assert(!hold("\"pinned\"","","lift").nativeHold);                       // nothing reads the hold
    {   // a blade steers over the surface whatever its levers are called
        const auto blade = hold("{ body = \"blade\", across = [1,0,0], width = 3 }","servo = { drives = \"lift\" }","swing");
        assert(blade.mode==Mode::Guidance && blade.nativeHold && !blade.slews);
    }
    files[root+"tool.luau"] = "local h = machine.grade(\"hold\")\nfunction step(dt) up:ask(h:error()) end";
    for (auto edge:{"\"pinned\"","{ body = \"jaw\", across = [1, 0, 0], width = 2.96 }","{ body = \"cutting_blade\", across = [1, 0, 0], width = 4.54 }"})
        assert(hold(edge,"","lift").mode==Mode::Guidance && hold(edge,"","lift").nativeHold);
    for (auto edge:{"{ body = \"bowl\", across = [1, 0, 0], width = 3 }","{ body=\"moldboard\", across = [1, 0, 0], width = 3 }"})
        assert(hold(edge,"","reach").nativeHold && !hold(edge,"","reach").slews);
    for (auto edge:{"\"other\"","{ body = \"\", across = [1, 0, 0], width = 3 }"}) assert(!hold(edge,"","lift").nativeHold);
    files[root+"tool.luau"] = "local h = machine.grade(\"hold\")\nfunction step(dt) up:ask(0) end -- h:error()";
    assert(!hold("\"pinned\"","","lift").nativeHold);
    // A shovel without any grade control still declares which way its levers go.
    files[root+"tool.luau"] = "function step(dt)\nfor _, r in rows do r.ram:ask(machine.lever(r.lever)) end\nend";
    for (auto body:{"bucket","scoop"}) {
        files[root+"machine.toml"] = std::string("[scripts]\nstep = \"tool.luau\"\n"
            "[[control]]\nname = \"boom\"\nkind = \"axis\"\nends = [\"lower\", \"raise\"]\n"
            "[[control]]\nname = \"stick\"\nkind = \"axis\"\nends = [\"out\", \"in\"]\n"
            "[[control]]\nname = \"bucket\"\nkind = \"axis\"\nends = [\"dump\", \"curl\"]\n"
            "[[grade_hold]]\nname = \"hold\"\nedge = { body = \"") + body + "\", across = [1.0, 0.0, 0.0], width = 5.2 }\n";
        p = resolve();
        assert(p.mode==Mode::Guidance && p.leverOnly && !p.nativeHold && p.excavator==Boom::Boom && p.width==5.2f);
        assert(std::string_view(p.stick)=="stick" && std::string_view(p.curl)=="bucket");
    }
    files[root+"tool.luau"] = kept;
    files[root+"mod.toml"] = "[[item]]\nid=\"new_machine\"\nfile=\"../other.toml\"";
    assert(resolve().mode==Mode::Guidance);
    // The Cat 24M reads its errors in a helper and names its float differently. It is named, never controlled.
    files[root+"mod.toml"] = "[[item]]\nid=\"new_machine\"\nfile=\"machine.toml\"";
    std::string grader = spec;
    grader.replace(grader.find("\"float\""),7,"\"blade_float\"");
    files[root+"machine.toml"] = grader;
    const std::string helper = R"(
        local hold = machine.grade("hold")
        local function readEdge(g, bank)
            local h = g:error()
            local b = 0
            if bank then b = g:cross_error() end
            return h, b
        end
        local function update(manual)
            if not hold:engaged() then return end
            if math.abs(manual) > 0.12 then hold:let_go() end
            local ok, h, b = pcall(readEdge, hold, hold:locked())
            lift:ask(h) bank:ask(b)
        end
        function step(dt)
            update(machine.lever("blade_height"))
        end
    )";
    const std::string known = "recognized blade script, not tested in the game yet";
    files[root+"tool.luau"] = helper;
    assert(resolve().mode==Mode::Guidance && resolve().reason==known && resolve().width==7.4f);
    files[root+"machine.toml"] = spec;                          // the same script with the usual float: still guidance
    assert(resolve().mode==Mode::Guidance && resolve().reason==known);
    auto without = [&](std::string_view old,std::string_view with) {
        auto text=helper;
        text.replace(text.find(old),old.size(),with);
        files[root+"tool.luau"]=text;
        return resolve().mode==Mode::Guidance && resolve().reason!=known;
    };
    assert(without("pcall(readEdge, hold,","pcall(readEdge, other,"));   // the helper reads something else
    assert(without("g:error()","g:height()") && without("g:cross_error()","g:roll()"));
    assert(without("hold:let_go()","hold:stay()") && without("hold:locked()","true"));
    assert(without("local h = g:error()","-- g:error()"));
    // Other names for the same calls. Full control needs a declared toggle, which S&D then watches itself.
    files[root+"machine.toml"] = spec;
    files[root+"tool.luau"] = script;
    assert(resolve().mode==Mode::Full && resolve().release.empty());        // the script handles float itself
    std::string plain = script;
    plain.replace(plain.find("tune.hold_release"),17,"0.1");
    files[root+"tool.luau"] = plain;
    assert(resolve().mode==Mode::Guidance);                                 // no float toggle declared
    const auto control = [](const char* name,const char* kind) {
        return "\n[[control]]\nname = \"" + std::string(name) + "\"\nkind = \"" + kind + "\"\n";
    };
    files[root+"machine.toml"] = spec + control("float","toggle");
    assert(resolve().mode==Mode::Full && resolve().release=="float");
    files[root+"machine.toml"] = control("float","toggle") + spec;          // the order in the file does not matter
    assert(resolve().mode==Mode::Full && resolve().release=="float");
    files[root+"machine.toml"] = grader + control("blade_float","toggle");
    assert(resolve().mode==Mode::Full && resolve().release=="blade_float");
    for (const auto& other : {control("blade_float","press"),control("blade_float","axis"),control("float","toggle")}) {
        files[root+"machine.toml"] = grader + other;
        assert(resolve().mode==Mode::Guidance && resolve().release.empty());
    }
    for (const char* call : {"hold:let_go()","hold:locked()","hold:cross_error()","hold:error()","hold:engaged()"}) {
        std::string missing = plain;
        missing.replace(missing.find(call),std::string_view(call).size(),"0");
        files[root+"machine.toml"] = spec + control("float","toggle");
        files[root+"tool.luau"] = missing;
        assert(resolve().mode==Mode::Guidance);
    }
    // A blade body with a French name is still a blade. An unknown name is not.
    files[root+"tool.luau"] = script;
    for (const char* body : {"lame","lamelle","ripper"}) {
        std::string named = spec;
        named.replace(named.find("\"blade\""),7,"\"" + std::string(body) + "\"");
        files[root+"machine.toml"] = named;
        assert((resolve().mode==Mode::Full)==(std::string_view(body)=="lame"));
    }
    puts("PASS loaded item resolution, grade modes, missing release, servo and attachment fallback");
}
