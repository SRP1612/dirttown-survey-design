#include "../src/fpselect.h"
#include "../src/tool_access.h"
#include <cstdio>
using namespace fpselect;
int main() {
    int failures = 0, count = 0;
    auto check = [&](bool ok, const char* name) { ++count; if (!ok) ++failures; std::printf("%s %s\n", ok ? "ok" : "FAIL", name); };
    std::vector<Point> p = {{{1,2},{0,0,10}}, {{2,2},{0,0,5}}, {{3,3},{1,0,10}}, {{4,4},{0,0,-1}}};
    auto c = Targets(p,{0,0,0},{0,0,1},0.2);
    check(c.size()==3 && c[0].ref == Ref{2,2} && c[1].ref == Ref{1,2}, "cone and distance tie");
    check(Targets(p,{0,0,0},{0,0,0},0.2).empty(), "zero direction");
    {   // R2 #14: sway keeps the current target; a real turn or a lost target resets it.
        Vec anchor{0,0,1};
        Ref t{1,2};
        bool held = true;
        for (int i = 0; i < 20; ++i) {
            Vec sway{0.003*((i%3)-1), 0.002*((i%2)?1:-1), 1};
            t = Keep(c, t, AimMoved(anchor, sway));
            held = held && t == Ref{1,2};
        }
        check(held, "sway keeps the current target");
        check(Keep(c, t, AimMoved(anchor, {0.05,0,1})) == Ref{2,2}, "a real turn resets to the nearest");
        check(Keep(c, Ref{9,9}, false) == Ref{2,2} && Keep({}, Ref{1,2}, false) == Ref{-1,0}, "lost target resets");
    }
    check(Enabled(false, false, true, false, true), "mouse capture does not cancel open radial");
    check(!Enabled(false, false, true, false, false), "mouse capture blocks opening");
    check(Target(c, Ref{1,2}, true, true) == Ref{1,2}, "open radial freezes target");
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
    check(EditAction(roadCentreSector,false,roadPage)==29 && !Adjustable(roadCentreSector,roadPage), "road centre one-shot");
    check(EditAction(roadEdgeSector,false,roadPage)==22 && !Adjustable(roadEdgeSector,roadPage), "road edge one-shot");
    check(EditAction(legWidthSector,false,roadPage)==32 && EditAction(legWidthSector,true,roadPage)==33 &&
          Adjustable(legWidthSector,roadPage), "leg width scrolls up and down");
    check(EditAction(roadSurfaceSector,true,roadPage)==28 && EditAction(curveRingSector,true,roadPage)==21 &&
          EditAction(levelSector,true,roadPage)==6, "to road, curve ring and level are one-shot");
    for (int sector : {roadSurfaceSector,curveRingSector,levelSector})
        check(!Adjustable(sector,roadPage), "release tools do not scroll");
    for (int sector=roadTools; sector<sectorCount; ++sector)
        check(EditAction(sector,false,roadPage)==0 && !Adjustable(sector,roadPage), "empty road wedges do nothing");
    check(openMenu() && h.page==0 && h.Update(true,4.4,0.25,true,selectSector,1)==Gesture::Page && h.page==roadPage,
          "hub scroll turns to road tools");
    check(h.Update(true,4.5,0.25,true,roadCentreSector)==Gesture::None &&
          h.Update(false,4.6,0.25,true,roadCentreSector)==Gesture::Pick && h.page==roadPage, "release on road centre applies once");
    check(openMenu() && h.page==0, "every hold opens on the first page");
    check(h.Update(true,4.4,0.25,true,-1,-1)==Gesture::Page && h.page==roadPage &&
          h.Update(true,4.45,0.25,true,-1,0.5)==Gesture::None && h.page==roadPage, "half a notch does not turn");
    check(h.Update(true,4.5,0.25,true,roadWidthSector,1)==Gesture::Step && h.TakeSteps()==1, "width step on its page");
    check(h.Update(false,4.6,0.25,true,roadWidthSector)==Gesture::Cancel, "release after a width step does not apply again");
    check(openMenu() && h.Update(true,4.4,0.25,true,selectSector,1)==Gesture::Page &&
          h.Hit(0,0,1,false)==-1 && h.Update(false,4.5,0.25,true,-1)==Gesture::Cancel, "release in the hub after a page turn cancels");
    check(openMenu() && h.Update(true,4.4,0.25,true,selectSector,1)==Gesture::Page &&
          h.Update(false,4.5,0.25,true,roadTools)==Gesture::Cancel, "an empty road wedge cancels");
    check(openMenu() && h.Update(true,4.4,0.25,true,selectSector,1)==Gesture::Page &&
          h.Update(true,4.5,0.25,true,legWidthSector,-2)==Gesture::Step && h.TakeSteps()==-2 &&
          h.Update(false,4.6,0.25,true,levelSector)==Gesture::Cancel, "scrolling leg width then releasing over Level cannot level");
    check(openMenu() && h.Update(true,4.4,0.25,true,-1,1)==Gesture::Page && h.Update(true,4.45,0.25,true,-1,1)==Gesture::Page &&
          h.page==0 && h.Update(false,4.5,0.25,true,7)==Gesture::Pick, "turning back restores the first page");
    const ToolAccess guest{true,2,false};
    check(guest.EditPoints(false)==ToolAccess::kGuestStakeRequests && !guest.EditGameStakes() &&
          !guest.StartTracking(), "guest requests are independent of host writes and tracking");
    for (ToolAccess access : {ToolAccess{true, 2, true}, ToolAccess{true, -1, false}, ToolAccess{true, 0, true}}) {
        const bool edit = access.EditPoints(false);
        check(!edit && !access.StartTracking(), "guest, joining and snapshot views are read-only");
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
