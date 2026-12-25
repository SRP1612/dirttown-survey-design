// Read only the seated machine from a completed local Dirt Town F8 snapshot.
// No ZIP paths are extracted. Sizes, CRC and seat identity must all agree.
#pragma once
#include "../vendor/calibration_inflate.h"
#include "grade_profile.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
#include <array>
#include <optional>

namespace calibration {
namespace fs=std::filesystem;
using std::string;
using std::string_view;
using grade_profile::Line;
using grade_profile::SimpleName;
using grade_profile::Trim;
using grade_profile::Literal;
using grade_profile::Field;

inline string StateFile(const fs::path& path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto length=in.tellg();
    if (length<22 || length>128*1024*1024) return {};
    // Game-generated archives have no ZIP comment.
    auto read=[&](size_t at,size_t n) {
        string bytes(n,'\0');
        if (!in.seekg(at) || !in.read(bytes.data(),n)) return string{};
        return bytes;
    };
    auto u=[](const string& s,size_t i,int n=2) {
        uint32_t v=0;
        for (int j=0;j<n;j++) v|=uint32_t(uint8_t(s[i+j]))<<(8*j);
        return v;
    };
    const auto end=read(size_t(length)-22,22);
    if (end.empty() || u(end,0,4)!=0x06054b50 || u(end,10)>512 || u(end,12,4)>262144) return {};
    auto dir=read(u(end,16,4),u(end,12,4));
    for (size_t p=0;p+46<=dir.size();) {
        if (u(dir,p,4)!=0x02014b50) return {};
        size_t next=p+46+u(dir,p+28)+u(dir,p+30)+u(dir,p+32);
        if (next>dir.size()) return {};
        if (dir.compare(p+46,u(dir,p+28),"state.txt")!=0) {p=next;continue;}
        const size_t at=u(dir,p+42,4), size=u(dir,p+20,4), raw=u(dir,p+24,4);
        if (!raw || raw>8*1024*1024 || !size || size>8*1024*1024 || u(dir,p+10)!=8) return {};
        auto header=read(at,30);
        if (header.empty() || u(header,0,4)!=0x04034b50) return {};
        auto data=read(at+30+u(header,26)+u(header,28),size);
        if (data.empty()) return {};
        calibration_zip::Inflate decoder{reinterpret_cast<const uint8_t*>(data.data()),size};
        decoder.limit=raw;
        if (!decoder.Run() || decoder.bad || decoder.out.size()!=raw) return {};
        uint32_t crc=~0u;
        for (unsigned char c:decoder.out) {
            crc^=c;
            for(int i=0;i<8;i++) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
        }
        if (~crc!=u(dir,p+16,4)) return {};
        return std::move(decoder.out);
    }
    return {};
}

struct Quat { double x,y,z,w; };
inline Quat Relative(Quat a,Quat b) {
    return {a.w*b.x-a.x*b.w-a.y*b.z+a.z*b.y, a.w*b.y+a.x*b.z-a.y*b.w-a.z*b.x,
            a.w*b.z-a.x*b.y+a.y*b.x-a.z*b.w, a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z};
}
using Point = std::array<double,3>;
// World offset seen from inside a body.
inline Point Into(Quat q,Point v) {
    const Point u{-q.x,-q.y,-q.z};
    auto cross=[](const Point& a,const Point& b) {
        return Point{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    };
    const auto t=cross(u,v), s=cross(u,t);
    for (int i=0;i<3;i++) v[i]+=2*(q.w*t[i]+s[i]);
    return v;
}
struct Pose {
    string attachment;
    std::map<int,Quat> bodies;
    std::map<int,Point> positions;
    std::map<string,double> joints, inputs;
    int seat=-1, toolSeat=-1;
    std::optional<double> speed, yaw;
};
inline string Id(string name) {
    if (name.starts_with("delivered_")) name.erase(0,10);
    return name;
}
inline bool ParseSeat(string_view text,const string& machine,Pose& out) {
    bool match=false, seated=false, found=false;
    Pose cur;
    auto finish=[&] {
        if (!match || !seated) return true;
        if (found || cur.attachment.empty()) return false;
        out=cur; found=true; return true;
    };
    while (!text.empty()) {
        auto l=Line(text);
        if (l.starts_with("[")) {
            if (!finish()) return false;
            match=seated=false;
            if (!l.starts_with("[machine ") || !l.ends_with("]")) continue;
            auto space=l.find(' ',9);
            if (space==l.npos) continue;
            match=Id(string(l.substr(space+1,l.size()-space-2)))==Id(machine);
            cur={};
            auto idx=std::from_chars(l.data()+9,l.data()+space,cur.seat);
            if (idx.ec!=std::errc{} || idx.ptr!=l.data()+space) cur.seat=-1;
        } else if (match) {
            if (l=="seated 1") seated=true;
            if (l=="carries -") cur.attachment="none";
            else if (l.starts_with("carries ")) {
                std::istringstream s(string{l.substr(8)});
                int index; string name;
                if (s>>index>>name && SimpleName(name)) {cur.attachment=Id(name);cur.toolSeat=index;}
            } else if (l.starts_with("input ")) {
                // The game mixes scalar fields with vectors such as "walk x y".
                // Keep scalar samples and resume parsing after each vector.
                std::istringstream row(string{l.substr(6)});
                string key, token;
                int components=0;
                double first=0;
                auto finishField=[&] {
                    if (components==1 && SimpleName(key)) cur.inputs[key]=first;
                };
                while (row>>token) {
                    double v=0;
                    auto n=std::from_chars(token.data(),token.data()+token.size(),v);
                    if (n.ec==std::errc{} && n.ptr==token.data()+token.size()) {
                        if (!std::isfinite(v)) components=2;
                        else if (++components==1) first=v;
                    } else {
                        finishField(); key=token; components=0;
                    }
                }
                finishField();
            } else if (l.starts_with("speed ") || l.starts_with("yaw ")) {
                std::istringstream row(string{l.substr(l.find(' ')+1)});
                double v;
                if (row>>v && std::isfinite(v)) (l.starts_with("yaw ")?cur.yaw:cur.speed)=v;
            } else if (l.starts_with("joints ")) {
                std::istringstream s(string{l.substr(7)});
                string key; double value;
                while (s>>key>>value) if (SimpleName(key) && std::isfinite(value)) cur.joints[key]=value;
            } else if (l.starts_with("body ")) {
                auto r=l.find(" rotation ");
                if (r==l.npos) continue;
                std::istringstream s(string{l.substr(r+10)});
                int index; Quat q;
                if (std::from_chars(l.data()+5,l.data()+l.size(),index).ec!=std::errc{} ||
                    !(s>>q.x>>q.y>>q.z>>q.w)) return false;
                double n=std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
                if (!(n>.99 && n<1.01)) return false;
                cur.bodies[index]={q.x/n,q.y/n,q.z/n,q.w/n};
                if (auto at=l.find(" position ");at<r) {
                    std::istringstream place(string{l.substr(at+10,r-at-10)});
                    Point v;
                    if (place>>v[0]>>v[1]>>v[2]) cur.positions[index]=v;
                }
            }
        }
    }
    return finish() && found;
}
} // namespace calibration
