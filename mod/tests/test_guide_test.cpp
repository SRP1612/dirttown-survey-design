// The guided-test step logic without ImGui: advances only on evidence or Skip / Next with the map open.
#define TESTGUIDE_NO_UI
#include "../src/test_guide.h"
#include <cassert>
#include <cstring>

using namespace testguide;

static bool Is(const Emit& e, const char* id, Status s) { return e.id && std::strcmp(e.id, id) == 0 && e.status == s; }
static bool None(const Emit& e) { return e.id == nullptr; }

int main() {
    Guide g;
    Inputs in;
    // RR1 (capture, map needed): F8 with the map closed does nothing; Skip / Next ignored with the map closed
    in.captured = true;
    assert(None(Update(g, in)) && g.at == 0);
    assert(None(Update(g, in, 1)) && g.at == 0);
    in.mapOpen = true; in.captured = false;
    assert(None(Update(g, in)) && g.at == 0);
    in.captured = true;
    assert(Is(Update(g, in), "RR1", Status::Observed) && g.at == 1);
    in.captured = false;
    // RR2: a full FROM / TO mark moves on
    assert(None(Update(g, in)));
    in.marked = true;
    assert(Is(Update(g, in), "RR2", Status::Observed));
    // RR3: F8 alone does nothing; the ramp flag is consumed
    in.captured = true;
    assert(None(Update(g, in)));
    in.captured = false; in.ramped = true; in.undone = true;
    assert(Is(Update(g, in), "RR3", Status::Observed) && !in.ramped && in.undone);
    // RR4: the undo flag, consumed
    assert(Is(Update(g, in), "RR4", Status::Observed) && !in.undone);
    // BC4: needs a banked bend; F8 without one does nothing
    in.captured = true;
    assert(None(Update(g, in)));
    assert(Missing(kSteps[g.at], in).find("bank") != std::string::npos);
    in.banked = true;
    assert(Is(Update(g, in), "BC4", Status::Observed));
    // BC1: world view, so F8 with the map open does nothing; Skip works with the map open
    assert(None(Update(g, in)));
    assert(Is(Update(g, in, 2), "BC1", Status::Skipped));
    // PM2: Next with the map open
    assert(Is(Update(g, in, 1), "PM2", Status::Next));
    // PM3: needs trim and the map closed
    in.mapOpen = false;
    assert(None(Update(g, in)));
    in.trim = true;
    assert(Is(Update(g, in), "PM3", Status::Observed));
    assert(g.Done() && g.at == kCount);
    assert(None(Update(g, in, 1)));
    assert(g.status[0] == Status::Observed && g.status[5] == Status::Skipped && g.status[6] == Status::Next);
    // Reset
    Reset();
    assert(detail::State().at == 0);
    assert(std::strcmp(Name(Status::Skipped), "skipped") == 0 && std::strcmp(Name(Status::Next), "next") == 0 &&
           std::strcmp(Name(Status::Observed), "observed") == 0);
    std::puts("test_guide_test: ok");
    return 0;
}
