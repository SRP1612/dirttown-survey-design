#include "../src/map_perf.h"
#include "../src/contours.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
int main() {
 using namespace map_perf;
 assert(CellScale(Detail::Low) > CellScale(Detail::Normal));
 assert(CellScale(Detail::High) < CellScale(Detail::Normal));
 assert(Budget(100, Detail::Low) < Budget(100, Detail::High));
 assert(Cap(100, Detail::Low) < Cap(100, Detail::High));
 assert(Opacity(1, true) == .5f && Opacity(-1) == 0 && Opacity(2) == 1);
 int frames = 0; assert(Settling(true, frames)); assert(Settling(false, frames)); assert(Settling(false, frames)); assert(!Settling(false, frames));
 Key a, b; assert(a == b); b.groundGen++; assert(a != b);
 // Same 128x128 synthetic site for every mode. Simulated pan, zoom and drag
 // produce interaction frames; sampling and tracing resume after settling.
 for (int mode = 0; mode < 4; ++mode) {
   const bool proposed = (mode & 1) != 0, tint = (mode & 2) != 0;
   size_t samples = 0, segments = 0, traces = 0, interactionSamples = 0;
   std::vector<float> grid; int settle = 0; bool dirty = true;
   const auto start = std::chrono::steady_clock::now();
   for (int frame = 0; frame < 12; ++frame) {
     bool active = frame == 1 || frame == 3 || frame == 5; // pan, zoom, drag
     if (active) dirty = true;
     const bool interacting = Settling(active, settle);
     if (!interacting && dirty && NeedsDesign(proposed, tint, false)) {
       grid.resize(128*128);
       for (int z=0; z<128; ++z) for (int x=0; x<128; ++x) {
         grid[z*128+x] = float(3 * std::sin(x*.04) + 2 * std::cos(z*.05)); ++samples; if (interacting) ++interactionSamples;
       }
       if (proposed) { segments += contour::Trace(grid.data(),128,128,0,0,1,.5).size(); ++traces; }
       dirty = false;
     }
   }
   double ms = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
   assert(interactionSamples == 0);
   assert((samples > 0) == (mode != 0));
   assert((traces > 0) == proposed);
   assert(samples == (mode ? 2u*128*128 : 0u));
   std::printf("benchmark proposed=%d tint=%d: %.3f ms samples=%zu segments=%zu traces=%zu interaction_samples=%zu\n", proposed,tint,ms,samples,segments,traces,interactionSamples);
 }
 puts("map_perf: ok");
}
