#pragma once
// ramps-v1: header "ramps-v1", then one line per stretch: area from to grade edited
// quoted-label count followed by count groups of id x z height. Numbers use full precision.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>
#include "bendkeys.h"
namespace stretches {
struct Point { uint32_t id; double x, z, y; };
struct Stretch { int area; uint32_t fromId, toId; double gradePct; std::string label; bool edited = false; std::vector<Point> points; };
inline std::string Serialize(const std::vector<Stretch>& ss) {
 std::ostringstream o; o << "ramps-v1\n" << std::setprecision(17);
 for (const auto& s:ss) { o << s.area << ' ' << s.fromId << ' ' << s.toId << ' ' << s.gradePct << ' ' << s.edited << ' ' << std::quoted(s.label) << ' ' << s.points.size(); for (const auto& p:s.points) o << ' ' << p.id << ' ' << p.x << ' ' << p.z << ' ' << p.y; o << '\n'; } return o.str();
}
inline std::vector<Stretch> Parse(const std::string& text) {
 std::istringstream in(text); std::string line; std::vector<Stretch> out; if (!std::getline(in,line) || line != "ramps-v1") return out;
 while (std::getline(in,line)) { std::istringstream l(line); Stretch s{}; size_t n=0; if (!(l >> s.area >> s.fromId >> s.toId >> s.gradePct >> s.edited >> std::quoted(s.label) >> n) || s.area<0 || s.area>7 || !s.fromId || !s.toId || !std::isfinite(s.gradePct) || n<2 || n>100000) continue; bool ok=true; for(size_t i=0;i<n;i++){ Point p{}; if (!(l >> p.id >> p.x >> p.z >> p.y) || !p.id || !std::isfinite(p.x) || !std::isfinite(p.z) || !std::isfinite(p.y)) {ok=false;break;} s.points.push_back(p); } if(ok && s.points.front().id==s.fromId && s.points.back().id==s.toId) out.push_back(s); } return out;
}
template<class Design> bool MarkEdited(std::vector<Stretch>& ss,const Design& d) { bool changed=false; for(auto& s:ss) { if(s.edited) continue; const auto* road = static_cast<const typename std::remove_reference<decltype(d.f[0])>::type*>(nullptr); for(const auto& f:d.f) if(f.area==s.area && !f.pad) { bool hasAll=true; for(const auto& p:s.points) if(std::find_if(f.pts.begin(),f.pts.end(),[&](const auto& q){return q.id==p.id;})==f.pts.end()){hasAll=false;break;} if(hasAll){road=&f;break;} } bool bad=!road; if(road) for(const auto& p:s.points) { auto it=std::find_if(road->pts.begin(),road->pts.end(),[&](const auto& q){return q.id==p.id;}); if(it==road->pts.end() || std::hypot(it->x-p.x,it->z-p.z)>0.0101 || std::fabs(it->y-p.y)>0.0101){bad=true;break;} } if(bad){s.edited=true;changed=true;} } return changed; }
// the end of the newest ramp of this colour that still stands (an edited one is stale: it would start a new ramp from a moved stick)
inline uint32_t NextFrom(const std::vector<Stretch>& ss,int area) { for(auto i=ss.rbegin();i!=ss.rend();++i) if(i->area==area && !i->edited) return i->toId; return 0; }
// the same ramp already recorded: same colour, same sticks in order, heights within 1 cm, and not edited since
inline bool Same(const Stretch& a,const Stretch& b) { if(a.area!=b.area || a.edited || b.edited || a.fromId!=b.fromId || a.toId!=b.toId || a.points.size()!=b.points.size()) return false; for(size_t i=0;i<a.points.size();i++) if(a.points[i].id!=b.points[i].id || std::fabs(a.points[i].y-b.points[i].y)>0.01) return false; return true; }
// true when two stretches of the same colour overlap (share an interior stick, or 2+ sticks); meeting only at a single endpoint is a valid chained ramp
inline bool Overlaps(const Stretch& o,const Stretch& s) {
 if(o.area!=s.area) return false;
 size_t shared=0;
 for(size_t i=0;i<o.points.size();i++) {
  const bool oEnd = (i==0 || i+1==o.points.size());
  for(size_t j=0;j<s.points.size();j++) {
   if(o.points[i].id!=s.points[j].id) continue;
   const bool sEnd = (j==0 || j+1==s.points.size());
   if(!oEnd || !sEnd) return true;
   if(++shared>=2) return true;
  }
 }
 return false;
}
// record a ramp just applied: the same colour's stretches that overlap its interior are replaced (out of date now),
// adjacent chained ramps sharing only a boundary endpoint are kept, and an identical one already there is kept as it is.
inline bool Replace(std::vector<Stretch>& ss, Stretch s) {
 for(const auto& o:ss) if(Same(o,s)) return false;
 ss.erase(std::remove_if(ss.begin(),ss.end(),[&](const Stretch& o){ return Overlaps(o,s); }),ss.end());
 ss.push_back(std::move(s)); return true;
}
inline size_t Prune(std::vector<Stretch>& ss,const bendkeys::Colour (&c)[8],bendkeys::Mode mode) { size_t before=ss.size(); ss.erase(std::remove_if(ss.begin(),ss.end(),[&](const Stretch& s){ if(s.area<0 || s.area>7 || !c[s.area].known) return false; const auto& col=c[s.area]; for(const auto& p:s.points) if((col.next && p.id>=col.next) || (mode==bendkeys::kAbsent && std::find(col.ids.begin(),col.ids.end(),p.id)==col.ids.end())) return true; return false; }),ss.end()); return before-ss.size(); }
}
