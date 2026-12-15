#include "../src/map_perf.h"
#include <cassert>
#include <cstdio>
int main() {
 using namespace map_perf;
 assert(CellScale(Detail::Low) > CellScale(Detail::Normal));
 assert(CellScale(Detail::High) < CellScale(Detail::Normal));
 assert(Budget(100, Detail::Low) < Budget(100, Detail::High));
 assert(Cap(100, Detail::Low) < Cap(100, Detail::High));
 assert(Opacity(1, true) == 0.5f);
 int frames = 0; assert(Settling(true, frames)); assert(Settling(false, frames)); assert(Settling(false, frames)); assert(!Settling(false, frames));
 Key a, b; assert(a == b); b.groundGen++; assert(a != b);
 for (int mode = 0; mode < 4; ++mode) {
   bool proposed = (mode & 1) != 0, tint = (mode & 2) != 0;
   assert(NeedsDesign(proposed, tint, false) == (mode != 0));
   std::printf("mode proposed=%d tint=%d: design=%d contour=%d\n", proposed, tint, NeedsDesign(proposed,tint,false), proposed);
 }
 puts("map_perf: ok");
}
