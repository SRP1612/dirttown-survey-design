#include "../src/stretches.h"
#include <cassert>
struct P { uint32_t id; double x,z,y; }; struct F { int area; bool pad; std::vector<P> pts; }; struct D { std::vector<F> f; };
int main(){ using namespace stretches; std::vector<Stretch> s{{1,1,2,4.2,"Ramp G1-G2 +4.2 %",false,{{1,0,0,1},{2,1,0,2}}}}; auto t=Parse(Serialize(s)); assert(t.size()==1 && t[0].label==s[0].label && NextFrom(t,1)==2 && NextFrom(t,0)==0); D d{{{1,false,{{1,0,0,1},{2,1,0,2}}}}}; assert(!MarkEdited(t,d)); d.f[0].pts[1].y+=0.02; assert(MarkEdited(t,d) && t[0].edited); t[0].edited=false; d.f[0].pts.pop_back(); assert(MarkEdited(t,d)); assert(Parse("bad\n").empty()); }
