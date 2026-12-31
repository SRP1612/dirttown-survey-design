#include "../src/fpselect.h"
#include "../src/tool_access.h"
#include <cstdio>
#include <tuple>
using namespace fpselect;

static Ref Scan(const std::vector<Point>& points, Vec eye, Vec aim, double cone, Ref current, bool moved, bool open = false) {
    TargetScan scan(eye, aim, cone, current, moved);
    if (!open) for (const auto& p : points) scan.Add(p);
    return scan.Pick(open);
}

// Reference for the former full sort and current-target lookup.
static Ref Sorted(const std::vector<Point>& points, Vec eye, Vec aim, double cone, Ref current,
                  bool moved, size_t& comparisons) {
    const double length = std::sqrt(aim.x*aim.x + aim.y*aim.y + aim.z*aim.z);
    if (!std::isfinite(length) || length < 1e-9 || !std::isfinite(cone) || cone < 0) return {-1, 0};
    std::vector<Candidate> candidates;
    for (const auto& p : points) {
        const double x = p.pos.x-eye.x, y = p.pos.y-eye.y, z = p.pos.z-eye.z;
        const double distance = std::sqrt(x*x + y*y + z*z);
        if (!std::isfinite(distance) || distance < 1e-9) continue;
        const double dot = (x*aim.x + y*aim.y + z*aim.z) / (distance * length);
        const double angle = std::acos(std::clamp(dot, -1., 1.));
        if (dot > 0 && angle <= cone) candidates.push_back({p.ref, angle, distance});
    }
    std::sort(candidates.begin(), candidates.end(), [&](const auto& a, const auto& b) {
        ++comparisons;
        return std::tie(a.angle, a.distance, a.ref.area, a.ref.id) < std::tie(b.angle, b.distance, b.ref.area, b.ref.id);
    });
    if (!moved) for (const auto& candidate : candidates) if (candidate.ref == current) return current;
    return candidates.empty() ? Ref{-1, 0} : candidates.front().ref;
}

int main() {
    int failures = 0, count = 0;
    auto check = [&](bool ok, const char* name) { ++count; if (!ok) ++failures; std::printf("%s %s\n", ok ? "ok" : "FAIL", name); };
    std::vector<Point> p = {{{1,2},{0,0,10}}, {{2,2},{0,0,5}}, {{3,3},{1,0,10}}, {{4,4},{0,0,-1}}};
    const Vec eye{0,0,0}, ahead{0,0,1};
    const Ref none{-1,0};
    check(Scan(p, eye, ahead, .2, none, true) == Ref{2,2}, "cone and distance tie");
    check(Scan(p, eye, {}, .2, none, true) == none, "zero direction");
    {
        const std::vector<Point> equal = {{{2,1},{0,0,10}}, {{1,3},{0,0,10}}, {{1,2},{0,0,10}},
            {{0,1},{1,0,10}}, {{0,2},{0,0,-1}}, {{0,3},{NAN,0,1}}, {{0,4},{0,0,0}}};
        check(Scan(equal, eye, ahead, .2, none, true) == Ref{1,2}, "angle, area and id break distance ties");
        bool parity = true;
        size_t comparisons = 0;
        for (const Vec aim : {ahead, Vec{.006,-.003,1}, Vec{.1,0,2}, Vec{0,0,-1}, Vec{}, Vec{NAN,0,1}})
            for (double cone : {0., .12, .2, 2., double(NAN), -.2})
                for (bool moved : {false, true})
                    for (Ref current : {none, Ref{1,3}, Ref{2,1}, Ref{0,1}})
                        parity &= Scan(equal, eye, aim, cone, current, moved) == Sorted(equal, eye, aim, cone, current, moved, comparisons);
        check(parity, "linear choice matches the sorted reference with moved, retained and invalid aim");

        std::vector<Point> dense;
        for (uint32_t i = 0; i < 1024; ++i) dense.push_back({{1,i+1}, {0,0,1.+(i*37)%1024}});
        comparisons = 0;
        const Ref want = Sorted(dense, eye, ahead, .12, none, true, comparisons);
        const size_t linearBound = dense.size() - 1;
        std::printf("dense cone ranking: %zu sort comparisons, at most %zu linear comparisons\n", comparisons, linearBound);
        check(Scan(dense, eye, ahead, .12, none, true) == want && comparisons > linearBound, "dense cone keeps best id with less ranking work");
    }
    {   // R2 #14: sway keeps the current target; a real turn or a lost target resets it.
        Vec anchor = ahead;
        Ref t{1,2};
        bool held = true;
        for (int i = 0; i < 20; ++i) {
            Vec sway{0.003*((i%3)-1), 0.002*((i%2)?1:-1), 1};
            t = Scan(p, eye, sway, .2, t, AimMoved(anchor, sway));
            held = held && t == Ref{1,2};
        }
        check(held, "sway keeps the current target");
        const Vec turn{-.05,0,1};
        check(Scan(p, eye, turn, .2, t, AimMoved(anchor, turn)) == Ref{2,2}, "a real turn resets to the nearest");
        check(Scan(p, eye, ahead, .2, {9,9}, false) == Ref{2,2} && Scan({}, eye, ahead, .2, {1,2}, false) == none, "lost target resets");
    }
    check(Enabled(false, false, true, false, true), "mouse capture does not cancel open radial");
    check(!Enabled(false, false, true, false, false), "mouse capture blocks opening");
    check(Scan({}, eye, {}, .2, {1,2}, true, true) == Ref{1,2}, "open radial freezes target");
    {
        for (const bool overlay : {false, true}) {
            PostGround ground;
            int reads = 0;
            float terrain = 0;
            auto read = [&](uintptr_t site, float x, float, float* y) {
                ++reads;
                if (x < 0) return false;
                *y = x == 0 ? terrain + float(site - 1) : 0;
                return true;
            };
            auto frame = [&](uint64_t now, Ref current) {
                TargetScan scan({0,.35,0}, ahead, .12, current, false);
                for (size_t i = 0; i < 2; ++i) {
                    const float x = float(i);
                    const float y = ground.At(1, now, i, x, 10, read);
                    scan.Add({{1,uint32_t(i+1)}, {x, VisibleHeight(0,y), 10}});
                }
                if (overlay) for (size_t i = 0; i < 2; ++i) ground.At(1, now, i, float(i), 10, read);
                return scan.Pick();
            };
            check(frame(0, none) == Ref{1,1} && reads == 2, "fresh post heights shared by targeting and rendering");
            terrain = 3;
            check(frame(249, {1,1}) == Ref{1,1} && reads == 2, "target holds on fresh terrain samples");
            check(frame(250, {1,1}) == Ref{1,2} && reads == 4, "raised terrain changes the target at refresh");
            std::printf("terrain reads over three frames with overlay %s: %d\n", overlay ? "on" : "off", reads);
            check(ground.At(1, 251, 0, 1, 10, read) == 0 && reads == 5, "moved or reordered point refreshes immediately");
            check(ground.At(2, 252, 0, 0, 10, read) == 4 && reads == 6, "different site refreshes immediately");
            ground.Clear();
            terrain = 4;
            check(ground.At(2, 252, 0, 0, 10, read) == 5 && reads == 7, "reset at same site address clears terrain");
            check(std::isnan(ground.At(2, 253, 0, -1, 10, read)) &&
                VisibleHeight(7, ground.At(2, 254, 0, -1, 10, read)) == 7 && reads == 8, "missing ground uses design height and retries at expiry");
            check(std::isnan(ground.At(2, 503, 0, -1, 10, read)) && reads == 9, "missing ground is retried after one interval");
        }
    }
    check(Sector(0,0) == -1 && Sector(28,0) == -1, "centre cancels");
    for (int i=0; i<sectorCount; ++i) {
        double a = i*sectorAngle-quarterTurn;
        check(Sector(105*std::cos(a),105*std::sin(a)) == i, "label hits its own action");
    }
    for (int i=0; i<8; ++i) {
        double a = i*(4*quarterTurn/8)-quarterTurn;
        check(Sector(105*std::cos(a),105*std::sin(a),8) == i, "8-colour picker sector hits its colour");
    }
    check(EditAction(0,false)==1 && EditAction(0,true)==2, "height up and down");
    check(EditAction(1,false)==3 && EditAction(1,true)==9, "radius up and down");
    check(EditAction(2,false)==4 && EditAction(2,true)==10, "bank up and down");
    check(EditAction(3,false)==11 && EditAction(3,true)==12, "grade break up and down");
    check(!Adjustable(4) && EditAction(4,false)==13 && EditAction(4,true)==13, "place point one-shot");
    check(!Adjustable(5) && EditAction(5,false)==5 && EditAction(5,true)==5, "move here one-shot");
    check(!Adjustable(6) && EditAction(6,false)==27 && EditAction(6,true)==27, "to ground one-shot");
    check(!Adjustable(7) && EditAction(7,false)==8 && EditAction(7,true)==8, "delete one-shot");
    check(EditAction(selectSector,false)==0 && EditAction(-1,true)==0, "selection and cancel never edit");
    check(BeltLine("tick 99264 belt sticks\r",false) && BeltLine("tick 99301 sticks in hand: area 1",true)
        && !BeltLine("tick 99650 belt none",true) && !BeltLine("tick 99873 belt dynamite",true), "native tool ownership follows belt, not group");
    check(sectorCount == 8, "eight equal action wedges");
    Hold h;
    check(h.Update(true,0,0.25)==Gesture::None && h.Update(false,0.2,0.25)==Gesture::Tap, "tap");
    check(h.Update(true,1,0.25)==Gesture::None && h.Update(true,1.25,0.25)==Gesture::Open && h.Update(false,1.3,0.25,true,4)==Gesture::Pick, "hold and place");
    check(h.Update(true,2,0.25)==Gesture::None && h.Update(false,2.3,0.25)==Gesture::Cancel, "late release without menu does not tap");
    check(h.Update(true,3,0.25)==Gesture::None && h.Update(true,3.1,0.25,false)==Gesture::Cancel && h.Update(false,3.2,0.25)==Gesture::None, "input conflict cancels gesture");
    auto openMenu = [&]() { h.Update(true,4,0.25); return h.Update(true,4.3,0.25)==Gesture::Open; };
    check(openMenu() && h.Hit(0,0,1,false)==selectSector &&
          h.Update(false,4.4,.25,true,selectSector)==Gesture::Pick, "release in hub selects");
    check(openMenu() && h.Hit(-100,-100,1,false)==7 && h.Hit(0,0,1,false)==-1 &&
          h.Update(false,4.4,.25,true,-1)==Gesture::Cancel, "return from delete cancels");
    check(openMenu() && h.Hit(0,0,1,true)==-1 && h.Hit(55,0,1.5,false)==selectSector &&
          h.Hit(70,0,1.5,false)==2 && h.Update(false,4.4,.25,true,2)==Gesture::Cancel, "picker and scaled hub");
    check(openMenu(), "open for repeated edits");
    for (int sector : {0,1,2,3}) {
        check(h.Update(true,4.4,0.25,true,sector,2)==Gesture::Step && h.TakeSteps()==2, "each upward notch increases");
        check(h.Update(true,4.5,0.25,true,sector,-1)==Gesture::Step && h.TakeSteps()==-1, "downward notch decreases");
        check(h.Update(true,4.6,0.25,true,sector)==Gesture::None, "hover does not repeat");
    }
    check(h.Update(false,5,0.25,true,7)==Gesture::Cancel, "release after scrolling cannot delete");
    for (int sector : {-1,4,5,6,7,selectSector}) {
        check(openMenu() && h.Update(false,4.4,0.25,true,sector)==(sector<0 ? Gesture::Cancel : Gesture::Pick), "one-shot action on release");
    }
    check(openMenu() && h.Update(false,4.4,0.25,true,0)==Gesture::Cancel, "release alone does not adjust");
    check(openMenu() && h.Update(true,4.4,0.25,true,7,1)==Gesture::None &&
          h.Update(false,4.5,0.25,true,7)==Gesture::Cancel, "scrolling over Delete is safe");
    check(openMenu() && h.Update(true,4.4,0.25,true,0,0.5)==Gesture::None &&
          h.Update(true,4.5,0.25,true,1,0.5)==Gesture::None &&
          h.Update(true,4.6,0.25,true,1,0.5)==Gesture::Step && h.TakeSteps()==1 &&
          h.Update(false,4.7,0.25,true,4)==Gesture::Cancel, "fractional scrolling belongs to its wedge");
    check(openMenu() && h.Update(false,4.4,0.25,true,7,1)==Gesture::Cancel, "wheel and release in the same frame cannot delete");
    check(openMenu() && h.Update(true,4.4,0.25,false)==Gesture::Cancel &&
          h.Update(true,5,0.25,true,7)==Gesture::None && h.Update(false,5.1,0.25,true,7)==Gesture::None,
          "interrupted hold waits for release");
    // #56: the road tools page, turned by scrolling in the hub within the same hold
    check(EditAction(roadWidthSector,false,roadPage)==30 && EditAction(roadWidthSector,true,roadPage)==31 &&
          Adjustable(roadWidthSector,roadPage), "road width scrolls up and down");
    check(EditAction(legWidthSector,false,roadPage)==32 && EditAction(legWidthSector,true,roadPage)==33, "leg width scrolls up and down");
    check(EditAction(leftLaneSector,false,roadPage)==34 && EditAction(leftLaneSector,true,roadPage)==35, "left lane scrolls up and down");
    check(EditAction(rightLaneSector,false,roadPage)==36 && EditAction(rightLaneSector,true,roadPage)==37, "right lane scrolls up and down");
    check(EditAction(legGradeSector,false,roadPage)==38 && EditAction(legGradeSector,true,roadPage)==39, "leg grade scrolls up and down");
    check(EditAction(crossfallSector,false,roadPage)==40 && EditAction(crossfallSector,true,roadPage)==41, "crossfall scrolls up and down");
    for (int sector : {roadWidthSector,legGradeSector,rightLaneSector,legWidthSector,crossfallSector,leftLaneSector}) {
        check(Adjustable(sector,roadPage), "shape tools scroll");
        check(openMenu() && h.Update(true,4.4,.25,true,selectSector,1)==Gesture::Page &&
              h.Update(false,4.5,.25,true,sector)==Gesture::Cancel, "release alone does not change the road's shape");
    }
    check(EditAction(levelSector,true,roadPage)==6 && !Adjustable(levelSector,roadPage), "level is one-shot");
    check(Sector(-105,0)==leftLaneSector && Sector(105,0)==rightLaneSector, "each lane sits on its own side");
    check(roadTools==sectorCount && EditAction(selectSector,false,roadPage)==0, "the hub never edits on the road page");
    check(openMenu() && h.page==0 && h.Update(true,4.4,0.25,true,selectSector,1)==Gesture::Page && h.page==roadPage,
          "hub scroll turns to road tools");
    check(h.Update(true,4.5,0.25,true,levelSector)==Gesture::None &&
          h.Update(false,4.6,0.25,true,levelSector)==Gesture::Pick && h.page==roadPage, "release on level applies once");
    check(openMenu() && h.page==0, "every hold opens on the first page");
    check(h.Update(true,4.4,0.25,true,-1,-1)==Gesture::Page && h.page==roadPage &&
          h.Update(true,4.45,0.25,true,-1,0.5)==Gesture::None && h.page==roadPage, "half a notch does not turn");
    check(h.Update(true,4.5,0.25,true,roadWidthSector,1)==Gesture::Step && h.TakeSteps()==1, "width step on its page");
    check(h.Update(false,4.6,0.25,true,roadWidthSector)==Gesture::Cancel, "release after a width step does not apply again");
    check(openMenu() && h.Update(true,4.4,0.25,true,selectSector,1)==Gesture::Page &&
          h.Hit(0,0,1,false)==-1 && h.Update(false,4.5,0.25,true,-1)==Gesture::Cancel, "release in the hub after a page turn cancels");
    check(EditAction(roadBakeSector,true,roadPage)==24 && !Adjustable(roadBakeSector,roadPage), "bake road is one-shot");
    check(openMenu() && h.Update(true,4.4,0.25,true,selectSector,1)==Gesture::Page &&
          h.Update(true,4.5,0.25,true,legWidthSector,-2)==Gesture::Step && h.TakeSteps()==-2 &&
          h.Update(false,4.6,0.25,true,levelSector)==Gesture::Cancel, "scrolling leg width then releasing over Level cannot level");
    check(openMenu() && h.Update(true,4.4,0.25,true,-1,1)==Gesture::Page && h.Update(true,4.45,0.25,true,-1,1)==Gesture::Page &&
          h.page==0 && h.Update(false,4.5,0.25,true,7)==Gesture::Pick, "turning back restores the first page");
    const ToolAccess guest{true,2,false};
    const ToolAccess followingGuest{true,2,true};
    const ToolAccess joiningGuest{true,-1,true};
    check(!followingGuest.EditPoints(false) &&
          BlockedEditHint(followingGuest, false) == EditHint::FollowHost,
          "an assigned guest viewing host Game stakes gets the host-view hint");
    check(BlockedEditHint(joiningGuest, false) == EditHint::WaitForSlot,
          "the slot hint takes precedence while joining");
    check(followingGuest.EditPoints(true) &&
          BlockedEditHint(followingGuest, true) == EditHint::Reopen,
          "switching to S&D points restores edits after reopening the wheel");
    check(guest.EditPoints(false)==ToolAccess::kGuestStakeRequests && !guest.EditGameStakes() &&
          guest.StartTracking(), "guests request edits and track with their own machine, without host writes");
    for (ToolAccess access : {ToolAccess{true, 2, true}, ToolAccess{true, -1, false}, ToolAccess{true, 0, true}}) {
        const bool edit = access.EditPoints(false);
        check(!edit && access.StartTracking()==(access.player>=0), "guest, joining and snapshot views are read-only. Joining cannot track");
        auto openView = [&]() {
            h.Update(true, 6, .25, true, -1, 0, edit);
            return h.Update(true, 6.3, .25, true, -1, 0, edit)==Gesture::Open && !h.editsAllowed;
        };
        check(openView() && h.Update(false,6.4,.25,true,selectSector,0,edit)==Gesture::Pick, "guest hub selects");
        for (int page : {0,roadPage}) for (int i=0; i<sectorCount; ++i) {
            check(openView(), "guest can inspect the wheel");
            if (page) check(h.Update(true,6.4,.25,true,selectSector,1,edit)==Gesture::Page, "guest can turn pages");
            check(h.Update(true,6.5,.25,true,i,2,edit)==Gesture::None && !h.TakeSteps(), "guest scroll does not edit");
            check(h.Update(false,6.6,.25,true,i,0,edit)==Gesture::Cancel, "guest release after scroll");
            check(openView(), "guest reopens");
            if (page) h.Update(true,6.4,.25,true,selectSector,1,edit);
            check(h.Update(false,6.5,.25,true,i,0,edit)==Gesture::Cancel, "guest release cannot edit");
        }
    }
    check(openMenu() && h.Update(true,4.4,.25,true,0,1,false)==Gesture::None &&
          h.Update(false,4.5,.25,true,7,0,true)==Gesture::Cancel, "permission loss blocks an active hold");
    check(openMenu() && h.Update(true,4.4,.25,true,7,0,false)==Gesture::None &&
          h.Update(false,4.5,.25,true,7,0,true)==Gesture::Cancel, "regaining access cannot turn a disabled release into Delete");
    check(h.Update(true,5,.25,true,-1,0,false)==Gesture::None &&
          h.Update(false,5.1,.25,true,-1,0,false)==Gesture::Tap, "guest tap selects");
    check(openMenu() && h.Update(false,4.4,.25,true,placeSector,0,false)==Gesture::Cancel, "role change on Place release");
    check(openMenu() && h.editsAllowed && h.Update(false,4.4,.25,true,placeSector)==Gesture::Pick, "fresh host hold restores edits");
    std::printf("fpselect: %d checks, %d failed\n", count, failures);
    return failures ? 1 : 0;
}
