// Vehicle measurements. These records never grant hydraulic control.
#pragma once
#include "game_build.h"
#include "calibration_dump.h"
#include <algorithm>
#include <iomanip>
#include <set>
#include <numbers>

namespace calibration {
struct Axis {
    string key, label, first="negative", second="positive", unit="deg";
    std::optional<double> low, high;
    // Endpoints follow lever order, even when the joint moves backwards.
    std::array<double,3> value{}; // rest, first end, second end
    unsigned seen=0, manual=0;
    bool estimated=false;
    // A stationary joint can jitter a few hundredths of a degree while
    // another control moves. Compare against the declared span when known.
    double MinTravel() const {
        if (low && high && *high>*low) return (*high-*low)*.05;
        return unit=="deg" ? .1 : .001;
    }
    bool TooLittleTravel() const {
        return seen==7 && std::abs(value[1]-value[2]) < MinTravel();
    }
    bool Ordered() const {
        const auto [rest,a,b]=value;
        return seen==7 && std::abs(a-b)>.0001 && std::max(std::abs(a),std::abs(b))<=10000 &&
               rest>=std::min(a,b)-.1 && rest<=std::max(a,b)+.1;
    }
    bool AtStops() const {
        if ((seen&6)!=6 || !low || !high || *high<=*low) return false;
        auto [lo,hi]=std::minmax(value[1],value[2]);
        const double tolerance=std::max(unit=="m"?.01:.25,(*high-*low)*.03);
        return std::abs(lo-*low)<=tolerance && std::abs(hi-*high)<=tolerance;
    }
    bool Valid() const { return Ordered() && !TooLittleTravel(); }
    // This reference never moves the implement or selects a controller.
    bool EstimateRest() {
        if (!AtStops()) return false;
        const double a=value[1],b=value[2];
        if (!std::isfinite(a) || !std::isfinite(b) || std::max(std::abs(a),std::abs(b))>10000 ||
            std::abs(a-b)<=.0001 || std::abs(a-b)<MinTravel()) return false;
        value[0]=(a+b)*.5;
        manual&=~1u;seen|=1u;estimated=true;
        return true;
    }
    void Clear() {value={};seen=manual=0;estimated=false;}
    void Set(int slot,double v,bool edited) {
        if (!slot) estimated=false;
        value[slot]=v;
        seen|=1u<<slot;
        if (edited) manual|=1u<<slot; else manual&=~(1u<<slot);
        if (estimated) {
            seen&=~1u;
            estimated=false;
            EstimateRest();
        }
    }
};
struct Joint {
    string parent,child,kind,axis,level;
    std::vector<string> vectors, keys;
    string pivot;
};
struct Control {
    string name, label, kind;
    std::map<string,string> bindings;
};
struct Model {
    string id, build, revision, attachment;
    string core; // what moves a reviewed vehicle's edge, whatever else an update changed (vehicle_core.h)
    bool pinned=false, fixedBucket=false;
    bool scoop=false; // the edge rides a body hinged inside the bucket, so S&D may brake but never drive it
    float fixedWidth=0;
    bool fixedBlade=false, verifiedMount=false;
    bool tracked=false; // runs on crawler tracks
    std::set<string> ambiguous;
    std::vector<Axis> axes;
    std::map<string,int> bodies;
    std::map<string,Point> origins;
    std::map<string,Joint> joints;
    std::vector<Control> controls;
    std::map<string,string> leverForJoint;
    std::map<string,Axis> declared;
    string Key() const { return build+"|"+id+"|"+revision+"|"+attachment; }
    Axis* Find(const string& key) {
        for (auto& a:axes) if (a.key==key) return &a;
        return nullptr;
    }
};
inline string Digest(string_view data) {
    uint64_t h=14695981039346656037ull;
    for (unsigned char c:data) h=(h^c)*1099511628211ull;
    return std::to_string(h);
}
inline string ClassId(string id) {
    id=Id(id);
    for (string base:{"excavator","large_loader","dozer","grader","truck"}) {
        if (id.starts_with(base+"_") && id.size()>base.size()+1 &&
            id.find_first_not_of("0123456789",base.size()+1)==id.npos) return base;
    }
    return id;
}
inline std::optional<double> Number(string_view text) {
    double v;
    auto r=std::from_chars(text.data(),text.data()+text.size(),v);
    if (r.ec!=std::errc{} || r.ptr!=text.data()+text.size() || !std::isfinite(v)) return {};
    return v;
}
inline string Vector(string_view text) {
    if (!text.starts_with("[") || !text.ends_with("]")) return {};
    text.remove_prefix(1); text.remove_suffix(1);
    string sig;
    for (;;) {
        auto sep=text.find(',');
        auto n=Number(Trim(text.substr(0,sep)));
        if (!n || (*n!=0 && std::abs(*n)!=1)) return {};
        sig+=*n==0?'0':*n>0?'+':'-';
        if (sep==text.npos) break;
        text.remove_prefix(sep+1);
    }
    return sig;
}
// A body's place in the item. One without an origin sits at zero.
inline std::optional<Point> Origin(string_view text) {
    if (text.empty()) return Point{};
    if (!text.starts_with("[") || !text.ends_with("]")) return {};
    text=text.substr(1,text.size()-2);
    Point out;
    for (int i=0;i<3;i++) {
        const auto sep=text.find(',');
        const auto n=Number(Trim(text.substr(0,sep)));
        if (!n || (sep==text.npos)!=(i==2)) return {};
        out[i]=*n;
        text.remove_prefix(sep==text.npos?text.size():sep+1);
    }
    return out;
}
// Literal format-2 declarations only. Never execute a vehicle script.
using Fields=std::map<string,string>;
inline Fields InlineFields(string_view text) {
    Fields out;
    while (!text.empty()) {
        int level=0; size_t i=0;
        for (;i<text.size();i++) {
            if (text[i]=='[' || text[i]=='{') ++level;
            if (text[i]==']' || text[i]=='}') --level;
            if (!level && text[i]==',') break;
        }
        auto part=text.substr(0,i); auto eq=part.find('=');
        if (eq!=part.npos) out[string(Trim(part.substr(0,eq)))]=Trim(part.substr(eq+1));
        text.remove_prefix(std::min(i+1,text.size()));
    }
    return out;
}
// File metadata is separate from the verified live edge and recorded ranges.
struct CutFace {
    string body,origin,at;
    double width=0,height=0,thickness=0;
};
struct FileData {
    bool gradeServo=false;
    bool hooks=false,seat=false;
    string edgeBody;
    double edgeWidth=0;
    std::map<string,CutFace> faces;
    std::map<string,string> rams;
};
inline Fields Table(string_view raw) {
    if (!raw.starts_with("{") || !raw.ends_with("}")) return {};
    return InlineFields(raw.substr(1,raw.size()-2));
}
inline double Dimension(const string& raw) {
    auto n=Number(raw);
    return n && *n>0 && *n<=100?*n:0;
}
inline void Definition(Model& model,string_view text,FileData* file=nullptr) {
    auto spec=grade_profile::Definition(text);
    auto edge=spec.edge;
    model.pinned=edge=="\"pinned\"";
    if (file) file->gradeServo=spec.servo;
    if (edge.starts_with("{") && edge.ends_with("}")) {
        auto fields=InlineFields(edge.substr(1,edge.size()-2));
        if (file) {
            file->edgeBody=Literal(fields["body"]);
            file->edgeWidth=Dimension(fields["width"]);
        }
        model.scoop=Literal(fields["body"])=="scoop";
        model.fixedBucket=model.scoop || Literal(fields["body"])=="bucket";
        model.fixedBlade=grade_profile::BladeBody(Literal(fields["body"]));
        auto width=Number(fields["width"]);
        if (!spec.servo && SimpleName(spec.step) && spec.step.ends_with(".luau") &&
            SimpleName(spec.hold) && Vector(fields["across"])=="+00" && width && *width>.1 && *width<=12)
            model.fixedWidth=float(*width);
    }
    auto& limits=model.declared;
    std::map<string,Fields> controls;
    std::vector<Fields> rams;
    std::vector<string> controlOrder;
    string section;
    Fields f;
    auto flush=[&] {
        string name(Literal(f["name"]));
        if (section=="[[ram]]") rams.push_back(f);
        if (!SimpleName(name)) return;
        if (file && section=="[[body]]" && f.contains("cut")) {
            auto cut=Table(f["cut"]);
            auto face=Table(cut["face"]);
            file->faces[name]={name,f["origin"],face["at"],Dimension(face["width"]),
                Dimension(face["height"]),Dimension(face["thickness"])};
        }
        if (file && section=="[[ram]]" && SimpleName(Literal(f["joint"])))
            file->rams[name]=Literal(f["joint"]);
        if (section=="[[control]]") {
            if (controls.contains(name)) model.ambiguous.insert(name);
            controls[name]=f; controlOrder.push_back(name+".value");
            Control c{name,string(Literal(f["label"])),string(Literal(f["kind"]))};
            for (auto k:{"key","pad","stick"}) if (f.contains(k)) c.bindings[k]=f[k];
            model.controls.push_back(std::move(c));
        }
        if (section=="[[body]]") {
            if (!model.bodies.emplace(name,int(model.bodies.size())).second) model.ambiguous.insert(name);
            if (auto at=Origin(f["origin"])) model.origins[name]=*at;
        }
        if (section!="[[joint]]") return;
        if (model.joints.contains(name)) model.ambiguous.insert(name);
        auto& j=model.joints[name];
        j.parent=Literal(f["parent"]); j.child=Literal(f["child"]);
        j.kind=Literal(f["kind"]); j.axis=Vector(f["axis"]); j.pivot=f["at"];
        auto limit=[&](const string& k,Fields& fields) {
            auto& a=limits[k]; a.key=k;
            bool slider=j.kind=="slider";
            if (slider) a.unit="m";
            a.low=Number(fields[slider?"min":"min_deg"]);
            a.high=Number(fields[slider?"max":"max_deg"]);
        };
        if (j.kind!="gimbal") { limit(name,f); return; }
        string_view list=f["axes"];
        for (;;) {
            auto start=list.find('{'), end=list.find('}');
            if (end==list.npos || start>=end) break;
            auto sub=InlineFields(list.substr(start+1,end-start-1));
            list.remove_prefix(end+1);
            string key=name+"."+string(Literal(sub["name"]));
            if (sub["set"]=="true" && Vector(sub["axis"])=="+00" && j.keys.empty()) {
                j.level=Literal(sub["reads"]); continue;
            }
            j.keys.push_back(key); j.vectors.push_back(Vector(sub["axis"]));
            limit(key,sub);
        }
    };
    while (!text.empty()) {
        auto line=Line(text); line=Trim(line.substr(0,line.find('#')));
        if (line.starts_with("[")) {
            flush();f.clear();section=line;
            model.tracked|=section=="[[track_pair]]";
            if (file) {
                file->hooks|=section=="[hooks]";
                file->seat|=section=="[[seat]]";
            }
            continue;
        }
        auto eq=line.find('=');
        if (eq==line.npos) continue;
        string key(Trim(line.substr(0,eq)));
        string value(Trim(line.substr(eq+1)));
        if (key=="axes" && value.starts_with("[")) {
            while (!text.empty() && !value.ends_with("]")) {
                auto more=Line(text);value+=Trim(more.substr(0,more.find('#')));
            }
        }
        f[key]=value;
    }
    flush();
    if (model.scoop) {
        const auto mount=model.joints.find("scoop");
        if (mount==model.joints.end() || mount->second.kind!="hinge" || mount->second.parent!="bucket" ||
            mount->second.child!="scoop" || !model.bodies.contains("scoop") || !model.bodies.contains("bucket"))
            model.scoop=model.fixedBucket=false;
    }
    // Match the vehicle's controls card even when hydraulic rams are listed
    // in a different order. Profiles still use the stable joint keys.
    auto position=[&](const Fields& ram) {
        auto it=ram.find("ask");
        if (it==ram.end()) return controlOrder.end();
        return std::find(controlOrder.begin(),controlOrder.end(),Literal(it->second));
    };
    std::stable_sort(rams.begin(),rams.end(),[&](const Fields& a,const Fields& b) {
        return position(a)<position(b);
    });
    for (auto& ram:rams) {
        string key(Literal(ram["joint"])), lever(Literal(ram["ask"]));
        if (!SimpleName(key) || !lever.ends_with(".value")) continue;
        if (model.Find(key)) {model.ambiguous.insert(key);continue;}
        lever.resize(lever.size()-6);
        if (!SimpleName(lever)) continue;
        model.leverForJoint[key]=lever;
        auto& c=controls[lever];
        Axis a=limits[key];a.key=key;a.label=Literal(c["label"]);
        if (a.label.empty()) a.label=lever;
        string_view ends=c["ends"];
        auto comma=ends.find(',');
        if (comma!=ends.npos && ends.starts_with("[") && ends.ends_with("]")) {
            auto lo=Literal(Trim(ends.substr(1,comma-1)));
            auto hi=Literal(Trim(ends.substr(comma+1,ends.size()-comma-2)));
            if (!lo.empty() && !hi.empty()) {a.first=lo;a.second=hi;}
        }
        model.axes.push_back(a);
    }
}
// Only finite implement axes with an unambiguous, literal control and ram.
// Do not infer motion from key names, other machines or raw input channels.
enum class Role { None, Boom, Stick, Curl, Lift, Tilt, Angle, Pitch };
inline string Lower(string s) {
    for (char& c:s) if (c>='A' && c<='Z') c=char(c-'A'+'a');
    return s;
}
// Lever order and joint angle order are independent. Keep the game's labels
// in their original order for both the sweep and manual recordings.
inline bool ReversedLever(const Axis& a) {
    const auto pair=Lower(a.first)+"/"+Lower(a.second);
    return pair=="up/down" || pair=="raise/lower" || pair=="in/out" || pair=="curl/dump" ||
        pair=="left down/right down" || pair=="angle left/angle right" || pair=="top back/top forward";
}
// This linkage and the grade callbacks are verified for one Workshop revision.
inline bool D6XEFamily(const Model& m) {
    return m.id=="cat_d6xe" || m.id.starts_with("cat_d6xe_");
}
inline bool D6XELinkage(const Model& m) {
    if (m.id!="cat_d6xe" || !dtg::ReviewedBuild(m.build) || m.revision!="12-7268123333846727397" ||
        m.pinned || !m.fixedBlade || m.attachment!="none" || !(std::abs(m.fixedWidth-4.18f)<=.01f) ||
        !m.ambiguous.empty() || !m.bodies.contains("hull") || !m.bodies.contains("push_frame") ||
        !m.bodies.contains("blade") || !m.joints.contains("lift") || !m.joints.contains("blade_mount")) return false;
    const auto& lift=m.joints.at("lift");
    const auto& mount=m.joints.at("blade_mount");
    if (lift.parent!="hull" || lift.child!="push_frame" || lift.kind!="hinge" ||
        mount.parent!="push_frame" || mount.child!="blade" || mount.kind!="gimbal" ||
        mount.level!="lift" ||
        std::count(mount.keys.begin(),mount.keys.end(),"blade_mount.tilt")!=1) return false;
    return std::count_if(m.joints.begin(),m.joints.end(),[](const auto& entry) {
        return entry.second.child=="push_frame" || entry.second.child=="blade";
    })==2;
}
inline Role Implement(const Model& m,const Axis& a) {
    if ((m.pinned && !m.verifiedMount) || !m.fixedWidth || !a.low || !a.high || *a.low>=*a.high ||
        *a.low < -180 || *a.high>180 || a.unit!="deg") return Role::None;
    auto it=m.leverForJoint.find(a.key);
    if (it==m.leverForJoint.end()) return Role::None;
    const auto& key=it->second;
    const auto joint=a.key.substr(0,a.key.find('.'));
    if (m.ambiguous.contains(key) || m.ambiguous.contains(joint) || m.ambiguous.contains(a.key) ||
        !m.joints.contains(joint) ||
        std::count_if(m.leverForJoint.begin(),m.leverForJoint.end(),[&](auto& pair){return pair.second==key;})!=1 ||
        std::none_of(m.controls.begin(),m.controls.end(),[&](auto& c){return c.name==key && c.kind=="axis";}))
        return Role::None;
    const auto& j=m.joints.at(joint);
    if (j.kind!="hinge" && j.kind!="gimbal") return Role::None;
    const auto pair=ReversedLever(a)?Lower(a.second)+"/"+Lower(a.first):Lower(a.first)+"/"+Lower(a.second);
    const bool up=pair=="down/up" || pair=="lower/raise";
    if ((m.fixedBucket || m.verifiedMount) && j.kind=="hinge") {
        if (up && (key=="boom" || key=="lift" || key=="boom_lift" || key=="raise_boom" || key=="hoist") && j.child=="boom") return Role::Boom;
        if (pair=="out/in" && (key=="stick" || key=="reach" || key=="crowd" || key=="dipper") && j.child=="stick") return Role::Stick;
        if (pair=="dump/curl" && (key=="curl" || key=="bucket" || key=="tilt" || key=="bucket_curl") && j.child=="bucket") return Role::Curl;
    }
    if (up && key=="blade_lift" && a.key=="lift" && D6XELinkage(m)) return Role::Lift;
    if (m.fixedBlade && (j.child=="blade" || j.child=="moldboard" || j.child=="pushframe")) {
        if (up && (key=="blade_height" || key=="blade_lift" || key=="lift" || key=="raise_blade")) return Role::Lift;
        if (pair=="right down/left down" && (key=="blade_tilt" || key=="slope" || key=="roll")) return Role::Tilt;
        if (pair=="angle right/angle left" && (key=="blade_angle" || key=="yaw")) return Role::Angle;
        if (pair=="top forward/top back" && (key=="blade_pitch" || key=="pitch")) return Role::Pitch;
    }
    return Role::None;
}
inline Role UniqueRole(const Model& m,const Axis& a) {
    auto role=Implement(m,a);
    if (role==Role::None) return role;
    for (const auto& other:m.axes)
        if (other.key!=a.key && Implement(m,other)==role) return Role::None;
    return role;
}
inline bool FullTravel(const Axis& a) {
    return a.Valid() && a.AtStops();
}
// Whether a sweep really reached both ends. Declared limits decide when the vehicle has them. Without any,
// a tool that stopped moving may only have met soil, so both stops must have been seen clear of the ground.
// clear holds bit 1 for the first end and bit 2 for the second.
inline bool ConfirmedTravel(const Axis& a,unsigned clear) {
    if (a.low && a.high) return FullTravel(a);
    return a.Valid() && (clear&6)==6;
}
// Travel of a sliding joint in metres, from where the game puts its two bodies. Scripted machines store no joint
// readings of their own. Anything off the rail or turned on it gives no reading.
inline std::optional<double> Slide(const Model& model,const Joint& j,const Pose& p) {
    if (model.ambiguous.contains(j.parent) || model.ambiguous.contains(j.child) || j.axis.size()!=3 ||
        std::count(j.axis.begin(),j.axis.end(),'0')!=2) return {};
    const auto a=model.bodies.find(j.parent), b=model.bodies.find(j.child);
    const auto from=model.origins.find(j.parent), to=model.origins.find(j.child);
    if (a==model.bodies.end() || b==model.bodies.end() || from==model.origins.end() || to==model.origins.end() ||
        !p.bodies.contains(a->second) || !p.bodies.contains(b->second) ||
        !p.positions.contains(a->second) || !p.positions.contains(b->second)) return {};
    const auto frame=p.bodies.at(a->second);
    if (std::abs(Relative(frame,p.bodies.at(b->second)).w)<.9999) return {};
    const auto& here=p.positions.at(a->second);
    const auto& there=p.positions.at(b->second);
    auto moved=Into(frame,{there[0]-here[0],there[1]-here[1],there[2]-here[2]});
    for (int i=0;i<3;i++) moved[i]-=to->second[i]-from->second[i];
    const auto along=j.axis.find_first_not_of('0');
    for (size_t i=0;i<3;i++) if (i!=along && std::abs(moved[i])>.05) return {};
    return j.axis[along]=='-'?-moved[along]:moved[along];
}
inline void Measure(const Model& model,Pose& p) {
    if (model.bodies.size()!=p.bodies.size()) return;
    constexpr double deg=180/std::numbers::pi;
    for (auto& [name,j]:model.joints) {
        if (j.kind=="slider") {
            if (auto v=Slide(model,j,p)) p.joints.emplace(name,*v);
            continue;
        }
        string parent=j.parent;
        if (!j.level.empty()) {
            auto link=model.joints.find(j.level);
            if (link==model.joints.end() || link->second.child!=parent ||
                link->second.axis!="-00") continue;
            parent=link->second.parent;
        }
        auto a=model.bodies.find(parent), b=model.bodies.find(j.child);
        if (a==model.bodies.end() || b==model.bodies.end() ||
            !p.bodies.count(a->second) || !p.bodies.count(b->second)) continue;
        const auto [x,y,z,w]=Relative(p.bodies.at(a->second),p.bodies.at(b->second));
        if (j.kind=="hinge" || (j.kind=="gimbal" && j.keys.size()==1)) {
            const auto& axis=j.kind=="hinge"?j.axis:j.vectors[0];
            if (axis.size()!=3 || std::count(axis.begin(),axis.end(),'0')!=2) continue;
            auto i=axis.find_first_not_of('0');
            double v=std::array{x,y,z}[i];
            if (x*x+y*y+z*z-v*v>.0001) continue;
            p.joints.emplace(j.kind=="hinge"?name:j.keys[0],
                std::remainder(2*deg*std::atan2(axis[i]=='-'?-v:v,w),360.));
        } else if (j.vectors==std::vector<string>{"0+0","00-","-00"} && std::abs(2*(x*y+z*w))<.99999) {
            p.joints.emplace(j.keys[0],deg*std::atan2(2*(y*w-x*z),1-2*(y*y+z*z)));
            p.joints.emplace(j.keys[1],-deg*std::asin(2*(x*y+z*w)));
            p.joints.emplace(j.keys[2],-deg*std::atan2(2*(x*w-z*y),1-2*(x*x+z*z)));
        }
    }
}

inline void StockAxes(Model& m) {
    if (m.id=="excavator") {
        m.axes={{"boom","Boom","lower","raise"},{"stick","Stick","extend","retract"},
                {"bucket","Bucket curl","dump","curl"},{"thumb","Thumb","open","close"}};
        m.pinned=true;
    } else if (m.id=="dozer") {
        m.axes={{"lift","Blade lift","lower","raise"},{"tilt","Blade tilt","right down","left down"},
                {"angle","Blade angle","right","left"},{"pitch","Blade pitch","back","forward"}};
    } else if (m.id=="large_loader") {
        m.axes={{"lift","Arm","lower","raise"},{"tilt","Bucket curl","dump","curl"}};
        m.pinned=true;
    }
}
inline string Encode(const Model& m) {
    std::ostringstream os;
    const bool estimates=std::any_of(m.axes.begin(),m.axes.end(),[](const Axis& a){return a.estimated && a.Valid();});
    os<<(estimates?"SDCAL2 ":"SDCAL1 ")<<m.Key()<<'\n'<<std::setprecision(12);
    for (auto& a:m.axes) if (a.Valid())
        os<<a.key<<' '<<a.value[0]<<' '<<a.value[1]<<' '<<a.value[2]<<' '<<a.manual<<(a.estimated?" midpoint":"")<<'\n';
    return os.str();
}
inline bool Decode(Model& m,string_view data) {
    auto header=Line(data);
    const bool estimates=header=="SDCAL2 "+m.Key();
    if (!estimates && header!="SDCAL1 "+m.Key()) return false;
    Model copy=m;
    std::set<string> keys;
    while (!data.empty()) {
        std::istringstream row(string{Line(data)});
        string key,extra; double rest,a,b; unsigned manual;
        if (!(row>>key>>rest>>a>>b>>manual) || manual>7 || !keys.insert(key).second) return false;
        auto* axis=copy.Find(key);
        if (!axis) return false;
        axis->value={rest,a,b};axis->seen=7;axis->manual=manual;axis->estimated=false;
        if (row>>extra) {
            if (!estimates || extra!="midpoint" || row>>extra || !m.fixedBlade ||
                (manual&1) || !axis->EstimateRest() || std::abs(rest-axis->value[0])>1e-6) return false;
        }
        // Older profiles accepted sensor noise. Keep the other ranges
        // available and show these readings for correction in Review.
        if (!axis->Ordered()) return false;
    }
    if (keys.empty()) return false;
    m=std::move(copy);
    return true;
}
} // namespace calibration
