// Included inside contour after Measure. A lever-driven excavator never
// supplies synthetic grade callbacks or commands the stick, curl or slew.
#pragma once
inline double DirectLever(Session& s,std::string_view key,double value) {
    if (!Available(s)) return value;
    if (!(std::abs(value)<=.025)) {
        s.Cancel(Stop::Manual);
        return value;
    }
    if (key!=s.directKey) return value;
    const auto tick=s.tick.load();
    if (s.measuredTick!=tick) {
        Demand cmd{};
        const bool captured=Measure(s,cmd);
        s.measuredTick=tick;
        if (!captured || s.coverage!=Coverage::Full) {
            s.direct.Reset();
            return value;
        }
        const auto output=s.direct.Demand(GetTickCount64(),s.clearance);
        if (s.direct.fault) {s.Cancel(Stop::Pose);return value;}
        s.boomOutput=float(output);
        s.lastLiftTick=tick;
        ++s.liftReads;
    }
    if (!s.HasSample() || s.lastLiftTick!=tick || !Available(s)) return value;
    return s.directSign*s.direct.output;
}
