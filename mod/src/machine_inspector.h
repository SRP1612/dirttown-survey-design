// Observation only. A sampled interval never grants control or changes a profile.
#pragma once
#include "calibration.h"
#include "evidence.h"

namespace inspector {
using namespace calibration;
using evidence::Object;
using Controls = std::map<string, Control>;

inline string Binding(string_view raw) {
    raw=Trim(raw);
    if (raw.size()>=2 && (raw.front()=='"' || raw.front()=='\'') && raw.back()==raw.front())
        raw=raw.substr(1,raw.size()-2);
    return raw.empty() ? "Unbound" : string(raw);
}

// Only show fields from this machine's exact section. A blank override is
// different from a missing one. Keep device defaults and overrides separate.
inline Controls Overrides(string_view text,const string& id,bool mod) {
    Controls result;
    const string prefix=(mod?"[mod.":"[")+id+".";
    string key;
    while (!text.empty()) {
        auto line=Line(text);
        if (line.starts_with("[")) {
            key.clear();
            if (line.starts_with(prefix) && line.ends_with("]")) {
                auto part=line.substr(prefix.size(),line.size()-prefix.size()-1);
                if (SimpleName(part) && part.find('.')==part.npos) key=part;
            }
        } else if (!key.empty()) {
            for (auto k:{"key","key_alt","pad","pad_alt","stick","stick_alt"}) {
                auto v=Field(line,k);
                if (v.empty()) continue;
                auto& c=result[key]; c.name=key; c.bindings[k]=Binding(v);
            }
        }
    }
    return result;
}

struct Reading {
    double last=0, low=0, high=0;
    unsigned count=0, sample=0;
    void Add(double v,unsigned seq) {
        last=v;
        low=count?std::min(low,v):v;
        high=count?std::max(high,v):v;
        ++count; sample=seq;
    }
};
// Collect only this seat and its confirmed attachment. Body indices are
// local to each machine. Coordinates and rotations are in game world space.
inline Object BodyPoses(string_view text,const Pose& pose) {
    Object result;
    enum { Other, Vehicle, Tool } section=Other;
    std::map<int,Object> vehicle, tool;
    bool carrier=false;
    while (!text.empty()) {
        auto line=Line(text);
        if (line.starts_with("[")) {
            section=Other;
            if (!line.starts_with("[machine ") || !line.ends_with("]")) continue;
            std::istringstream row(string{line.substr(9,line.size()-10)});
            int index; string id;
            if (!(row>>index>>id) || index<0) continue;
            if (index==pose.seat) section=Vehicle;
            else if (index==pose.toolSeat && Id(id)==pose.attachment) section=Tool;
        } else if (section==Tool && line.starts_with("carrier ")) {
            std::istringstream row(string{line.substr(8)});
            int index;
            carrier=(row>>index) && index==pose.seat;
        } else if (section!=Other && line.starts_with("body ")) {
            auto pos=line.find(" position ");
            if (pos==line.npos || pos<=5) continue;
            std::istringstream row(string{line.substr(pos+10)});
            int index;
            string tag;
            double x,y,z;
            Quat q;
            if (std::from_chars(line.data()+5,line.data()+pos,index).ec!=std::errc{} || index<0 ||
                !(row>>x>>y>>z>>tag>>q.x>>q.y>>q.z>>q.w) || tag!="rotation" ||
                !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) continue;
            double n=std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
            if (!(n>.99 && n<1.01)) continue;
            auto& body=(section==Vehicle?vehicle:tool)[index];
            body=Object{}.Add("x",x).Add("y",y).Add("z",z).Add("qx",q.x/n)
                         .Add("qy",q.y/n).Add("qz",q.z/n).Add("qw",q.w/n);
        }
    }
    for (const auto& [i,body]:vehicle) result.Add("machine."+std::to_string(i),body);
    if (carrier) for (const auto& [i,body]:tool) result.Add("tool."+std::to_string(i),body);
    return result;
}
struct Observations {
    static constexpr unsigned MaxSamples=128;
    string poses;
    unsigned count=0;
    std::map<string,Reading> joints, inputs;
    std::optional<double> speed,yaw;
    bool Accept(const Model& m,int seat,const string& attachment,Pose pose,string_view state={},
                string_view axis={},int position=-1) {
        if (count>=MaxSamples || seat<0 || pose.seat!=seat || attachment.empty() || pose.attachment!=attachment) return false;
        Measure(m,pose);
        ++count;
        speed=pose.speed; yaw=pose.yaw;
        Object snapshot, values, channels;
        if (position>=0) snapshot.Add("sweep_axis",axis).Add("sweep_position",position);
        for (const auto& [k,v]:pose.joints) if (std::isfinite(v)) {
            joints[k].Add(v,count); values.Add(k,v);
        }
        for (const auto& [k,v]:pose.inputs) if (std::isfinite(v)) {
            inputs[k].Add(v,count); channels.Add(k,v);
        }
        snapshot.Add("joints",values).Add("inputs",channels).Add("bodies",BodyPoses(state,pose));
        if (speed) snapshot.Add("speed",*speed);
        if (yaw) snapshot.Add("yaw",*yaw);
        if (!poses.empty()) poses+=',';
        poses+=snapshot.Json();
        return true;
    }
};
inline std::map<string,Axis> Axes(const Model& m,const Observations& data) {
    auto axes=m.declared;
    for (const auto& a:m.axes) axes[a.key]=a;
    for (const auto& [key,reading]:data.joints)
        if (!axes.contains(key)) axes[key]={key,key,"","","raw"};
    return axes;
}
inline Object Samples(const Reading& r,unsigned seq) {
    Object row;
    row.Add("count",r.count).Add("observed_min",r.low).Add("observed_max",r.high);
    if (r.sample==seq) row.Add("last",r.last);
    return row;
}
inline Object Bindings(const Control& c) {
    Object values;
    for (const auto& [device,value]:c.bindings) values.Add(device,Binding(value));
    return values;
}
inline Object Report(const Model& m,const string& attachment,const Controls& overrides,const Observations& data) {
    Object out, axes, inputs, controls, saved;
    out.Add("schema","sd.machine.v1").Add("game_build",m.build).Add("machine",m.id)
       .Add("revision",m.revision).Add("attachment",attachment).Add("samples",data.count);
    for (const auto& [key,a]:Axes(m,data)) {
        Object item;
        item.Add("unit",a.unit).Add("label",a.label);
        if (auto it=m.leverForJoint.find(key);it!=m.leverForJoint.end()) item.Add("control",it->second);
        if (a.low) item.Add("declared_min",*a.low);
        if (a.high) item.Add("declared_max",*a.high);
        if (auto it=data.joints.find(key);it!=data.joints.end()) item.Add("readings",Samples(it->second,data.count));
        axes.Add(key,item);
    }
    for (const auto& c:m.controls)
        controls.Add(c.name,Object{}.Add("label",c.label).Add("kind",c.kind).Add("defaults",Bindings(c)));
    for (const auto& [key,c]:overrides) saved.Add(key,Bindings(c));
    for (const auto& [key,r]:data.inputs) inputs.Add(key,Samples(r,data.count));
    if (data.speed) out.Add("f8_speed",*data.speed);
    if (data.yaw) out.Add("f8_yaw",*data.yaw);
    out.Raw("poses","["+data.poses+"]");
    return out.Add("axes",axes).Add("controls",controls).Add("overrides",saved).Add("inputs",inputs);
}
} // namespace inspector
