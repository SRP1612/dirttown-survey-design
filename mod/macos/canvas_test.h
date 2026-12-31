#pragma once
#include "canvas.h"
#include <cassert>

namespace macsurvey {
inline void canvasTests() {
    Project p{};
    const Point player{900000., -750000., 30.};
    const ImVec2 centre(291, 196), size(400, 360);
    Canvas view;
    view.fit(p, player, size, 16);
    const ImVec2 at = view.screen(player, centre);
    assert(at.x == centre.x && at.y == centre.y);
    assert(view.hit(p, centre, centre, 10) == -1);
    p.points[0] = {player.x, player.z - 12, player.ground};
    p.points[1] = {player.x + 20, player.z, player.ground};
    p.count = 2;
    view.fit(p, player, size, 16);
    const ImVec2 here = view.screen(player, centre);
    const ImVec2 north = view.screen(p.points[0], centre);
    const ImVec2 east = view.screen(p.points[1], centre);
    assert(north.y < here.y && north.x == here.x);
    assert(east.x > here.x && east.y == here.y);
    assert(std::abs((east.x - here.x) / (here.y - north.y) - 20. / 12) < 1e-5);
    assert(east.x < centre.x + size.x / 2 && north.y > centre.y - size.y / 2);
    assert(view.hit(p, north, centre, 10) == 0);
    assert(view.hit(p, {east.x + 4, east.y - 2}, centre, 10) == 1);
    assert(view.hit(p, here, centre, 10) == -1);
    const double initial = view.scale;
    view.zoom(east, centre, 2);
    assert(view.manual && view.scale > initial);
    const ImVec2 anchored = view.screen(p.points[1], centre);
    assert(std::hypot(east.x - anchored.x, east.y - anchored.y) < .001);
    view.zoom(east, centre, -2);
    assert(std::abs(view.scale - initial) < 1e-9);
    view.zoom(east, centre, 1000);
    assert(view.scale == 5000.);
    view.zoom(east, centre, -1000);
    assert(view.scale > 0 && std::isfinite(view.x) && std::isfinite(view.z));
    view.fit(p, player, size, 16);
    assert(!view.manual && initial == view.scale);
    assert(canvas_detail::stepSize(7.5) == 5.);
    assert(canvas_detail::stepSize(.27) == .2);
}
} // namespace macsurvey
