// Workshop packs change often, mostly in sounds, prices, parking or paint. A reviewed grader or scraper keeps
// its review across an update when the part that moves its edge is the same: the script functions that answer
// Hold Grade with everything they call, the grade_hold row, the joints and rams that carry the edge and the
// levers that make it let go. This reads that part and nothing else. Anything it cannot read gives no answer.
#pragma once
#include "calibration.h"

namespace vehicle_core {
using calibration::string;
using std::string_view;

inline bool Word(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c=='_'; }
// Whether a whole name appears in the text, not just part of a longer one.
inline bool Mentions(string_view text,string_view name) {
    if (name.empty()) return false;
    for (auto at=text.find(name);at!=text.npos;at=text.find(name,at+1))
        if ((!at || !Word(text[at-1])) && (at+name.size()==text.size() || !Word(text[at+name.size()]))) return true;
    return false;
}
// One line without its comment, line ending or repeated spaces. Quoted text stays as written.
inline string Plain(string_view line,char comment) {
    string out;
    char quote=0;
    for (size_t i=0;i<line.size();++i) {
        const char c=line[i];
        if (quote) {
            out+=c;
            if (c=='\\' && i+1<line.size()) out+=line[++i];
            else if (c==quote) quote=0;
            continue;
        }
        if (comment=='#'?c=='#':c=='-' && line.substr(i).starts_with("--")) break;
        if (c=='"' || c=='\'' || c=='`') quote=c;
        if (c==' ' || c=='\t' || c=='\r') {
            if (!out.empty() && out.back()!=' ') out+=' ';
        } else out+=c;
    }
    while (!out.empty() && out.back()==' ') out.pop_back();
    return out;
}
inline string_view Next(string_view& text) {
    const auto line=text.substr(0,text.find('\n'));
    text.remove_prefix(std::min(text.size(),line.size()+1));
    return line;
}
struct Script {
    std::map<string,string> functions;                       // top level only, by name
    std::vector<std::pair<std::vector<string>,string>> locals; // names set by one top-level line
    bool readable=true;
};
// Expects ordinary formatting: a top-level function starts in the first column and so does its "end".
inline Script Read(string_view text) {
    Script s;
    string name,body;
    while (!text.empty()) {
        const auto raw=Next(text);
        const auto line=Plain(raw,'-');
        if (raw.find("--[")!=raw.npos || line.find("[[")!=line.npos || line.find("[=")!=line.npos) {s.readable=false;return s;}
        if (line.empty()) continue;
        const bool left=raw.front()!=' ' && raw.front()!='\t';
        if (!name.empty()) {
            body+=line+"\n";
            if (left && (line=="end" || line.starts_with("end "))) {
                if (!s.functions.emplace(name,body).second) {s.readable=false;return s;}
                name.clear();
            }
            continue;
        }
        if (!left) continue;                                 // the rest of a table, never mentioned by itself
        string_view rest=line;
        const bool local=rest.starts_with("local ");
        if (local) rest.remove_prefix(6);
        if (rest.starts_with("function ")) {
            rest.remove_prefix(9);
            const auto end=std::find_if_not(rest.begin(),rest.end(),Word);
            name.assign(rest.begin(),end);
            body=line+"\n";
            if (name.empty()) {s.readable=false;return s;}
            if (line.ends_with(" end")) {
                if (!s.functions.emplace(name,body).second) {s.readable=false;return s;}
                name.clear();
            }
        } else if (local) {
            std::vector<string> names;
            auto left_=rest.substr(0,rest.find('='));
            while (!left_.empty()) {
                const auto first=std::find_if(left_.begin(),left_.end(),Word);
                const auto last=std::find_if_not(first,left_.end(),Word);
                if (first==last) break;
                names.emplace_back(first,last);
                left_.remove_prefix(std::min(left_.size(),size_t(last-left_.begin())));
                left_.remove_prefix(std::min(left_.size(),left_.find(',')==left_.npos?left_.size():left_.find(',')));
            }
            s.locals.push_back({std::move(names),line});
        }
    }
    if (!name.empty()) s.readable=false;
    return s;
}
// The text a review depends on. roots: the functions that move the edge. chain: "body/joint:kind/body/...".
inline string Text(string_view definition,string_view script,string_view roots,string_view chain,string_view levers) {
    const auto s=Read(script);
    if (!s.readable) return {};
    std::set<string> used;
    std::vector<string> todo;
    for (auto rest=roots;!rest.empty();) {
        const auto cut=rest.find(' ');
        todo.emplace_back(rest.substr(0,cut));
        rest.remove_prefix(cut==rest.npos?rest.size():cut+1);
    }
    const auto wanted=todo;
    // The game calls step and start. A script that uses the word elsewhere means a variable of its own.
    while (!todo.empty()) {
        const auto name=todo.back();
        todo.pop_back();
        const auto it=s.functions.find(name);
        if (it==s.functions.end()) return {};
        if (!used.insert(name).second) continue;
        for (const auto& [other,body]:s.functions)
            if (!used.contains(other) && other!="step" && other!="start" && Mentions(it->second,other)) todo.push_back(other);
    }
    string out;
    for (const auto& name:used) out+=s.functions.at(name);
    // How the main step calls them. The rest of it may change.
    if (const auto step=s.functions.find("step");step!=s.functions.end() && !used.contains("step")) {
        for (string_view rest=step->second;!rest.empty();) {
            const auto line=Next(rest);
            if (std::any_of(wanted.begin(),wanted.end(),[&](const auto& n){return Mentions(line,n);})) {
                out+=line;
                out+='\n';
            }
        }
    }
    const string code=out;
    for (const auto& [names,line]:s.locals) {
        if (std::none_of(names.begin(),names.end(),[&](const auto& n){return Mentions(code,n);})) continue;
        // A value that runs over several lines cannot be compared from its first one.
        if (std::count(line.begin(),line.end(),'{')!=std::count(line.begin(),line.end(),'}') ||
            std::count(line.begin(),line.end(),'(')!=std::count(line.begin(),line.end(),')')) return {};
        out+=line+"\n";
    }
    auto listed=[](string_view list,string_view name,char gap) {
        while (!list.empty()) {
            const auto part=list.substr(0,list.find(gap));
            if (part.substr(0,part.find(':'))==name) return true;
            list.remove_prefix(std::min(list.size(),part.size()+1));
        }
        return false;
    };
    // Rows of the definition. Labels and default keys are the player's business, not the edge's.
    string section,row;
    bool keep=false,held=false;
    auto flush=[&] {
        if (keep) out+=row;
        held|=section=="[[grade_hold]]";
        row.clear();
        keep=section=="[[grade_hold]]";
    };
    while (!definition.empty()) {
        const auto line=Plain(Next(definition),'#');
        if (line.empty()) continue;
        if (line.front()=='[' && line.back()==']' && line.find('=')==line.npos) {
            flush();
            section=line;
            keep=section=="[[grade_hold]]";
            row=line+"\n";
            continue;
        }
        const auto eq=line.find('=');
        const auto key=grade_profile::Trim(string_view(line).substr(0,eq));
        const auto value=eq==line.npos?string_view{}:grade_profile::Literal(grade_profile::Trim(string_view(line).substr(eq+1)));
        if (section=="[tune]") {
            if (Mentions(code,"tune."+string(key))) out+=line+"\n";
            continue;
        }
        if (section=="[[control]]") {
            keep|=key=="name" && listed(levers,value,' ');
            if (key!="name" && key!="kind" && key!="ends") continue;
        } else if (section=="[[joint]]") keep|=key=="name" && listed(chain,value,'/');
        else if (section=="[[ram]]") keep|=key=="joint" && listed(chain,value,'/');
        row+=line+"\n";
    }
    flush();
    return held?out:string{};
}
inline string Fingerprint(string_view definition,string_view script,string_view roots,string_view chain,string_view levers) {
    const auto text=Text(definition,script,roots,chain,levers);
    return text.empty()?string{}:calibration::Digest(text);
}
} // namespace vehicle_core
