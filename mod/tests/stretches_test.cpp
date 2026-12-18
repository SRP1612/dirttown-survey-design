#include "../src/stretches.h"
#include <cassert>
struct P { uint32_t id; double x,z,y; }; struct F { int area; bool pad; std::vector<P> pts; }; struct D { std::vector<F> f; };
int main(){ using namespace stretches; std::vector<Stretch> s{{1,1,2,4.2,"Ramp G1-G2 +4.2 %",false,{{1,0,0,1},{2,1,0,2}}}}; auto t=Parse(Serialize(s)); assert(t.size()==1 && t[0].label==s[0].label && NextFrom(t,1)==2 && NextFrom(t,0)==0); D d{{{1,false,{{1,0,0,1},{2,1,0,2}}}}}; assert(!MarkEdited(t,d)); d.f[0].pts[1].y+=0.02; assert(MarkEdited(t,d) && t[0].edited); t[0].edited=false; d.f[0].pts.pop_back(); assert(MarkEdited(t,d)); assert(Parse("bad\n").empty());
 // NextFrom ignores an edited stretch (falls back to the one before it)
 { std::vector<Stretch> v{{1,1,2,4,"a",false,{{1,0,0,1},{2,1,0,2}}},{1,2,3,4,"b",true,{{2,1,0,2},{3,2,0,3}}}}; assert(NextFrom(v,1)==2); v[0].edited=true; assert(NextFrom(v,1)==0); }
 // Replace: overlapping same-colour stretches go, other colours stay, an identical one is not doubled
 { std::vector<Stretch> v{{1,1,3,4,"old",false,{{1,0,0,1},{2,1,0,2},{3,2,0,3}}},{2,1,2,4,"other",false,{{1,0,0,1},{2,1,0,2}}}};
   assert(Replace(v,Stretch{1,2,4,5,"new",false,{{2,1,0,2},{3,2,0,3.5},{4,3,0,4}}}) && v.size()==2 && v[0].area==2 && v[1].label=="new");
   assert(!Replace(v,Stretch{1,2,4,5,"again",false,{{2,1,0,2.004},{3,2,0,3.5},{4,3,0,4}}}) && v.size()==2 && v[1].label=="new");   // within 1 cm: kept
   assert(Replace(v,Stretch{1,2,4,5,"moved",false,{{2,1,0,2},{3,2,0,3.6},{4,3,0,4}}}) && v.size()==2 && v[1].label=="moved");        // 10 cm off: replaced, not appended
   assert(Replace(v,Stretch{1,5,6,1,"apart",false,{{5,0,0,1},{6,1,0,2}}}) && v.size()==3);   // no shared stick: appended
   v[2].edited=true; assert(Replace(v,Stretch{1,5,6,1,"redo",false,{{5,0,0,1},{6,1,0,2}}}) && v.size()==3 && v[2].label=="redo"); }
 // Chained adjacent ramps (#32): meeting at a shared endpoint keeps both; overlapping an interior replaces affected ones
 { std::vector<Stretch> v;
   assert(Replace(v,Stretch{1,1,3,4,"r1",false,{{1,0,0,1},{2,1,0,2},{3,2,0,3}}}) && v.size()==1);
   assert(Replace(v,Stretch{1,3,5,8,"r2",false,{{3,2,0,3},{4,3,0,5},{5,4,0,7}}}) && v.size()==2 && v[0].label=="r1" && v[1].label=="r2");
   assert(NextFrom(v,1)==5);
   // re-applying r1 replaces only r1, keeping r2
   assert(Replace(v,Stretch{1,1,3,5,"r1b",false,{{1,0,0,1},{2,1,0,2.5},{3,2,0,3}}}) && v.size()==2 && v[0].label=="r2" && v[1].label=="r1b");
   // an overlapping ramp across the boundary (2..4) replaces both r1b and r2
   assert(Replace(v,Stretch{1,2,4,6,"mid",false,{{2,1,0,2.5},{3,2,0,3.75},{4,3,0,5}}}) && v.size()==1 && v[0].label=="mid"); } }
