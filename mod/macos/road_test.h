#pragma once
#include "road.h"
#include <cassert>

namespace macsurvey {
inline void roadTests() {
    const auto close = [](double a, double b) { return std::abs(a-b) < 1e-8; };
    Project p{};
    p.road = true;
    p.roadWidth = 6;
    assert(roadReading(p,{}).segment == -1);
    p.count = 3;
    p.points[0] = {0,0,31};
    p.points[1] = {20,0,32};
    p.points[2] = {20,-10,30};
    assert(stationAt(p,0) == 0 && stationAt(p,1) == 20 && stationAt(p,2) == 30);

    // Heading east then north. Station is horizontal distance in metres.
    auto r = roadReading(p,{10,3,999});
    assert(r.within && r.segment == 0 && r.station == 10 && r.offset == 3);
    assert(r.grade == 5 && r.elevation == 31.5);
    r = roadReading(p,{10,-3.1,0});
    assert(!r.within && r.offset < -3 && r.station == 10);
    r = roadReading(p,{22,-5,0});
    assert(r.within && r.segment == 1 && r.station == 25 && r.offset == 2);
    assert(r.grade == -20 && r.elevation == 31);

    // The outside mitre reaches (23,3). Both projections stop at P2.
    r = roadReading(p,{23,1,0});
    assert(r.within && r.segment == 1 && r.station == 20 && r.offset == 3);
    assert(roadReading(p,{23,3,0}).within && !roadReading(p,{23.1,3,0}).within);
    assert(roadReading(p,{17,-3,0}).within && !roadReading(p,{16.9,-3.1,0}).within);
    r = roadReading(p,{-1,0,0});
    assert(!r.within && r.station == 0 && r.elevation == 31);
    r = roadReading(p,{20,-11,0});
    assert(!r.within && r.station == 30 && r.elevation == 30);
    p.closed = true;
    assert(roadReading(p,{}).segment == -1);
    p.closed = false;
    p.road = false;
    assert(roadReading(p,{}).segment == -1);
    p.road = true;

    p.points[2] = {20,1,30};
    assert(road_detail::join(p,1) == 0); // short leg
    p.points[2] = {0,.0001,30};
    assert(road_detail::join(p,1) == 0); // hairpin
    p.count = 2;
    p.points[0] = {800000,-900000,100};
    p.points[1] = {800003,-899996,99.5};
    r = roadReading(p,{800000.7,-899997.4,0});
    assert(r.within && close(r.station,2.5) && close(r.offset,1) && close(r.grade,-10));
    assert(close(r.elevation,99.75));
    p.points[1] = p.points[0];
    assert(roadReading(p,{}).segment == -1);

    const bool before = readout::standard;
    readout::standard = false;
    assert(road_detail::tickStep(100,10) == 5);
    assert(road_detail::tickStep(1e7,5000) >= 1e7/256);
    readout::standard = true;
    assert(close(readout::Length(road_detail::tickStep(100,10)),20));
    readout::standard = before;
}
} // namespace macsurvey
