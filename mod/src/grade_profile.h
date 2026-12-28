// Read the simple, literal declarations used by Dirt Town format-2 vehicles.
// Discovery runs on explicit engagement, never inside a physics callback.
#pragma once
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace grade_profile {
enum class Boom { None, Lift, Boom };
enum class Mode { Guidance, Elevation, Full, Limit };
// Extra rules for the reviewed graders and scrapers. Every other machine keeps the defaults.
struct Checks {
    bool nearStart=false;   // take the blade only while it is already close to grade
    bool lowestPoint=false; // height only: hold the point of the lip nearest the design
    unsigned stepGap=1;     // most machine ticks between two runs of the step script
    float blocked=0;        // let go when an error above this many metres stops closing
    bool lip=false;         // every reading must be proved to lie on the 627F lip, whatever its name or width
};
struct Profile {
    Mode mode = Mode::Guidance;
    const char* reason = "no matching loaded vehicle";
    float width = 0;
    Boom excavator = Boom::None;
    const char* stick=nullptr;
    const char* curl=nullptr;
    bool leverOnly=false;
    Checks checks{};
};
inline const char* Label(Mode mode) {
    if (mode == Mode::Limit) return "bucket limiter";
    if (mode == Mode::Full) return "lift+tilt";
    if (mode == Mode::Elevation) return "elevation";
    return "guidance";
}
inline std::string_view Trim(std::string_view value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == value.npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}
inline std::string_view Line(std::string_view& text) {
    auto line = text.substr(0, text.find('\n'));
    text.remove_prefix(line.size() + (line.size() < text.size()));
    return Trim(line);
}
inline std::string_view Literal(std::string_view value) {
    if (value.size() < 3 || value.front() != '"' || value.back() != '"') return {};
    return value.substr(1, value.size()-2);
}
inline bool SimpleName(std::string_view name) {
    return !name.empty() && name.size() < 160 && name.front() != '.' &&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") == name.npos;
}
// The game numbers repeat copies: a second "cat24m" on the site is "cat24m_2". This is the item such a name
// may be a copy of, or nothing. "x_797" can also be a real item, so always look the full name up first.
inline std::string_view CopyOf(std::string_view id) {
    const auto cut = id.find_last_not_of("0123456789");
    if (cut == id.npos || !cut || id[cut] != '_' || cut+1 == id.size()) return {};
    const auto number = id.substr(cut+1);
    if (number.size() > 3 || number.front() == '0' || number == "1") return {};
    return id.substr(0,cut);
}
// Whether a live machine name is this item, delivered or numbered.
inline bool Is(std::string_view machine, std::string_view id) {
    if (machine.starts_with("delivered_")) machine.remove_prefix(10);
    return !id.empty() && (machine == id || CopyOf(machine) == id);
}
// The player's own mods as the game last read them, limited to directories immediately below this run's account.
// The game writes one unbroken block of lines per read, and each read replaces the one before it. As a guest it reads
// the host's mods instead: from remote-mods, or from the player's own copy. That set lasts for the session only, so
// the player's own stays.
inline std::vector<std::string> Loaded(std::string_view log, std::string account) {
    std::vector<std::string> dirs, before;
    bool reading = false, host = false;
    for (char& c : account) if (c == '\\') c = '/';
    while (!log.empty()) {
        const auto line = Line(log);
        const bool loaded = line.starts_with("mod: loaded '");
        if (!loaded && !line.starts_with("mod: refused ") && !(line.starts_with("mod: '") && line.ends_with("switched off"))) {
            if (reading && (host || line.starts_with("net: playing with the host's"))) dirs = before;
            reading = host = false;
            if (line.starts_with("main menu: mods read again")) dirs.clear();   // no block follows once the last mod is gone
            continue;
        }
        if (!reading) { reading = true; before = std::move(dirs); dirs.clear(); }
        if (!loaded) continue;
        const auto from = line.find(" from ");
        if (from == line.npos) continue;
        std::string dir(line.substr(from+6));
        for (char& c : dir) if (c == '\\') c = '/';
        if (!dir.starts_with(account)) continue;
        const auto suffix = std::string_view(dir).substr(account.size());
        if (suffix.starts_with("/remote-mods/")) host = true;
        if (!suffix.starts_with("/mods/") && !suffix.starts_with("/workshop-mods/")) continue;
        auto folder=std::string(suffix.substr(suffix.find('/',1)+1));
        for (char& c:folder) if (c==' ') c='_';
        if (SimpleName(folder)) dirs.push_back(dir);
    }
    return host ? before : dirs;
}
inline std::string_view Field(std::string_view line, std::string_view key) {
    const auto eq = line.find('=');
    if (eq == line.npos || Trim(line.substr(0, eq)) != key) return {};
    return Trim(line.substr(eq+1));
}
template<class Visit>
inline void Items(std::string_view manifest, Visit visit) {
    bool item = false;
    std::string_view name, file;
    while (!manifest.empty()) {
        auto line = Line(manifest);
        line = Trim(line.substr(0,line.find('#')));
        if (line.starts_with("[")) {
            if (item && SimpleName(name)) visit(name,file);
            item = line == "[[item]]";
            name = file = {};
        } else if (item) {
            if (auto v = Field(line,"id"); !v.empty()) name = Literal(v);
            if (auto v = Field(line,"file"); !v.empty()) file = Literal(v);
        }
    }
    if (item && SimpleName(name)) visit(name,file);
}
inline std::string_view ItemFile(std::string_view manifest, std::string_view id, unsigned* count=nullptr) {
    std::string_view result;
    unsigned matches=0;
    Items(manifest,[&](auto name,auto file) {
        if (name==id) {++matches;result=file;}
    });
    if (count) *count=matches;
    return matches==1?result:std::string_view{};
}

// Only one fixed grade edge can own the step's hold answers. Pinned tools
// require a stable attachment identity before automatic control is possible.
struct Spec {
    std::string_view step, hold, edge, release;
    bool tilt = false, servo = false;
    bool swing = false, arm = false;
    Boom boom = Boom::None;
    const char* stick=nullptr;
    const char* curl=nullptr;
};
inline Spec Definition(std::string_view text) {
    Spec spec;
    std::string_view section;
    bool seen = false;
    std::string_view control;
    bool downUp=false, outIn=false, dumpCurl=false, axis=false;
    while (!text.empty()) {
        auto line = Line(text);
        line = Trim(line.substr(0,line.find('#')));
        if (line.starts_with("[")) {
            section = line;
            control={}; downUp=outIn=dumpCurl=axis=false;
            if (section == "[[grade_hold]]") {
                if (seen) return {};
                seen = true;
            }
        } else if (section == "[[control]]") {
            if (auto name=Literal(Field(line,"name")); !name.empty()) control=name;
            if (auto kind=Literal(Field(line,"kind")); !kind.empty()) axis=kind=="axis";
            if (auto ends=Field(line,"ends"); !ends.empty()) {
                const auto comma=ends.find(',');
                if (ends.starts_with("[") && ends.ends_with("]") && comma!=ends.npos) {
                    auto first=Literal(Trim(ends.substr(1,comma-1)));
                    auto last=Literal(Trim(ends.substr(comma+1,ends.size()-comma-2)));
                    downUp=first=="down" && last=="up";
                    outIn=first=="out" && last=="in";
                    dumpCurl=first=="dump" && last=="curl";
                }
            }
            spec.swing |= control=="slew" || control=="swing";
            spec.arm |= control=="reach" || control=="stick";
            if (axis && outIn && (control=="reach" || control=="stick"))
                spec.stick=control=="reach" ? "reach" : "stick";
            if (axis && dumpCurl && (control=="tilt" || control=="curl"))
                spec.curl=control=="tilt" ? "tilt" : "curl";
            if (axis && downUp && (control=="lift" || control=="boom"))
                spec.boom=control=="lift" ? Boom::Lift : Boom::Boom;
        } else if (section == "[scripts]") {
            if (auto v = Field(line,"step"); !v.empty()) spec.step = Literal(v);
        } else if (section == "[[grade_hold]]") {
            if (auto v = Field(line,"name"); !v.empty()) spec.hold = Literal(v);
            if (auto v = Field(line,"edge"); !v.empty()) spec.edge = v;
            if (auto v = Field(line,"releases"); !v.empty()) spec.release = Literal(v);
            if (auto v = Field(line,"tilt_lock"); !v.empty()) spec.tilt = v == "true";
            if (!Field(line,"servo").empty()) spec.servo = true;
        }
    }
    return spec;
}
// Some scripts hand the grade handle to a local function and read both errors there, through that function's own
// name for it. Expects the compacted code that Classify builds.
inline bool HelperReads(std::string_view code, const std::string& handle) {
    constexpr std::string_view open = "localfunction";
    for (auto at = code.find(open); at != code.npos; at = code.find(open,at+1)) {
        auto rest = code.substr(at+open.size());
        const auto bracket = rest.find('(');
        const auto end = rest.find_first_of(",)",bracket);
        if (bracket == rest.npos || end == rest.npos) return false;
        const std::string name(rest.substr(0,bracket)), own(rest.substr(bracket+1,end-bracket-1));
        if (!SimpleName(name) || !SimpleName(own)) continue;
        const auto body = rest.substr(end,rest.find("function",end)-end);
        auto passed = [&](const std::string& call) {
            return code.find(call+",") != code.npos || code.find(call+")") != code.npos;
        };
        if (body.find(own+":error()") != body.npos && body.find(own+":cross_error()") != body.npos &&
            (passed(name+"("+handle) || passed("pcall("+name+","+handle))) return true;
    }
    return false;
}
inline Profile Classify(const Spec& spec, std::string_view script) {
    if (spec.servo) return {Mode::Guidance,"built-in servo"};
    if (!spec.edge.starts_with("{") || !spec.edge.ends_with("}") || !SimpleName(spec.hold))
        return {Mode::Guidance,"missing or interchangeable edge"};
    std::string edge;
    for (char c : spec.edge) if (c != ' ' && c != '\t') edge += c;
    const auto pos = edge.find(",width=");
    if (pos == edge.npos) return {Mode::Guidance,"unknown edge width"};
    float width = 0;
    auto parsed = std::from_chars(edge.data()+pos+7, edge.data()+edge.size(), width);
    if (parsed.ec != std::errc{} || !(width > .1f && width <= 12) ||
        parsed.ptr == edge.data()+edge.size() || (*parsed.ptr != ',' && *parsed.ptr != '}'))
        return {Mode::Guidance,"invalid edge width"};
    const bool blade = edge.starts_with("{body=\"blade\",") || edge.starts_with("{body=\"moldboard\",");
    const bool bucket = edge.starts_with("{body=\"bucket\",");
    if (!blade && !bucket) return {Mode::Guidance,"unrecognized grading tool"};
    if (edge.find("across=[1.0,0.0,0.0]") == edge.npos && edge.find("across=[1,0,0]") == edge.npos)
        return {Mode::Guidance,"unknown edge orientation"};

    // Match calls on the grade handle itself. Ignore comments and quoted text
    // so cab strings and disabled examples cannot advertise a controller.
    std::string code;
    std::string handle;
    const std::string bind = "=machine.grade(\"" + std::string(spec.hold) + "\")";
    while (!script.empty()) {
        const auto line = Line(script);
        std::string compact;
        char quote = 0;
        for (size_t i = 0; i < line.size(); ++i) {
            const char c = line[i];
            if (!quote && c == '-' && line.substr(i).starts_with("--")) {
                if (line.substr(i).starts_with("--[")) return {Mode::Guidance,"complex script"};
                break;
            }
            if (!quote && (line.substr(i).starts_with("[[") || line.substr(i).starts_with("[=")))
                return {Mode::Guidance,"complex script"};
            if (quote) {
                compact += c;
                if (c == '\\' && i+1 < line.size()) compact += line[++i];
                else if (c == quote) quote = 0;
                continue;
            }
            if (c == '"' || c == '\'' || c == 96) quote = c;
            if (c != ' ' && c != '\t') {
                compact += c;
                code += c;
            }
        }
        if (quote) return {Mode::Guidance,"multiline script string"};
        code += '\n';
        if (compact.ends_with(bind)) {
            if (!handle.empty()) return {Mode::Guidance,"multiple grade bindings"};
            handle = compact.substr(0,compact.size()-bind.size());
            if (handle.starts_with("local")) handle.erase(0,5);
        }
    }
    // A lever-driven bucket may be eligible for a separate measured test.
    // Keep ordinary tracking in guidance and exclude partial grade scripts.
    if (bucket && !spec.tilt && code.find("machine.grade")==code.npos &&
        code.find("machine.lever(")!=code.npos && code.find("functionstep(")!=code.npos &&
        code.find(":ask(")!=code.npos)
        return {Mode::Guidance,"lever-driven bucket",width,Boom::None,nullptr,nullptr,true};
    auto calls = [&](const char* method) { return code.find(handle + ":" + method + "()") != code.npos; };
    // Name this script style, but give it no control until a machine using it has been checked in the game.
    if (blade && spec.tilt && !spec.release.empty() && SimpleName(handle) && !calls("error") && calls("engaged") &&
        calls("let_go") && calls("locked") && code.find("machine.grade(") == code.rfind("machine.grade(") &&
        code.find("machine.lever(") != code.npos && code.find("functionstep(") != code.npos &&
        code.find(":ask(") != code.npos && HelperReads(code,handle))
        return {Mode::Guidance,"recognized blade script, not tested in the game yet",width};
    if (!SimpleName(handle) || !calls("engaged") || !calls("error") || !calls("let_go") ||
        code.find("machine.grade(") != code.rfind("machine.grade(") ||
        code.find("machine.lever") == code.npos || code.find("functionstep(") == code.npos ||
        code.find(":ask(") == code.npos)
        return {Mode::Guidance,"unrecognized step or override"};
    if (blade && spec.tilt && spec.release == "float" && calls("locked") && calls("cross_error") &&
        code.find("tune.hold_release") != code.npos)
        return {Mode::Full,"scripted blade",width};
    if (!spec.tilt && !calls("cross_error") && !calls("locked") &&
        (bucket || (blade && !spec.release.empty())))
        return {Mode::Elevation,"scripted height",width,bucket && spec.swing && spec.arm ? spec.boom : Boom::None,spec.stick,spec.curl};
    return {Mode::Guidance,"unknown control axes"};
}

template<class Read>
Profile Resolve(std::string_view machine, const std::vector<std::string>& dirs, Read read, bool copy=false) {
    if (machine.starts_with("delivered_")) machine.remove_prefix(10);
    if (machine == "Bulldozer D11") machine = "bulldozer_d11";
    if (!SimpleName(machine)) return {};
    std::string path, directory;
    for (const auto& dir : dirs) {
        const std::string manifest = read(dir + "/mod.toml");
        unsigned count=0;
        const auto file = ItemFile(manifest,machine,&count);
        if (count>1) return {Mode::Guidance,"ambiguous vehicle"};
        if (!count) continue;
        if (!SimpleName(file) || !file.ends_with(".toml")) return {Mode::Guidance,"invalid item file"};
        if (!path.empty() && directory != dir) return {Mode::Guidance,"ambiguous vehicle"};
        directory = dir;
        path = dir + "/" + std::string(file);
    }
    if (path.empty()) {
        const auto item = copy ? std::string_view{} : CopyOf(machine);
        return item.empty() ? Profile{} : Resolve(item,dirs,read,true);
    }
    const std::string definition = read(path);
    const auto spec = Definition(definition);
    if (!SimpleName(spec.step) || !spec.step.ends_with(".luau"))
        return {Mode::Guidance,"no unique step script"};
    return Classify(spec,read(directory + "/" + std::string(spec.step)));
}
} // namespace grade_profile
