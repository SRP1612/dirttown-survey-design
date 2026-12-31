#pragma once
#include "storage.h"
#include "contours.h"
#include "exchange.h"

namespace macsurvey {
enum class Request { None, Save, Load, New, Import, Export };
enum class Stake { Off, Point, Line };

struct Field {
    Project project{}, previous{};
    Estimate estimate{};
    Contours contours{};
    bool scanning = false;
    unsigned revision = 0;
    int selected = -1, slot = 1;
    bool dirty = false, canUndo = false, detached = false, running = false;
    Request pending = Request::None;
    Stake stake = Stake::Off;
    char status[128] = "Record points in order around the site.";

    bool say(const char* message, bool success = true) {
        snprintf(status, sizeof status, "%s", message);
        return success;
    }
    void cancelEstimate() { running = false; estimate = {}; }
    void clearContours() { scanning = false; contours = {}; }
    bool scan(Point player) {
        if (detached || running) return say("Finish the volume estimate first.",false);
        clearContours();
        scanning = contours.begin(project,player);
        return say(scanning ? "Scanning terrain..." : "Survey extent too large for contours.",scanning);
    }
    void leave() {
        cancelEstimate();
        clearContours();
        ++revision;
        stake = Stake::Off;
        pending = Request::None;
        detached = project.count || project.hasDesign || canUndo;
        if (detached) say("Check this is the same site before resuming.");
    }
    void edit() {
        ++revision;
        cancelEstimate();
        previous = project;
        dirty = canUndo = true;
        pending = Request::None;
    }
    bool record(Point p) {
        if (detached) return say("Open the map to check the site first.", false);
        if (project.closed) return say("Reopen the boundary to add a point.", false);
        if (project.count == maxPoints) return say("Point limit reached (128).", false);
        for (int i = 0; i < project.count; ++i) {
            const auto& a = project.points[i];
            if (std::hypot(a.x - p.x, a.z - p.z) < .01)
                return say("Already recorded here. Close the shape on the map.", false);
        }
        edit();
        selected = project.count++;
        project.points[selected] = p;
        snprintf(status, sizeof status, "P%d recorded", selected + 1);
        return true;
    }
    bool amend(const Point& point) {
        if (detached || selected < 0 || selected >= project.count) return false;
        for (int i=0; i<project.count; ++i) {
            const auto& a = project.points[i];
            if (i != selected && std::hypot(a.x-point.x,a.z-point.z) < .01)
                return say("Another point is within 1 cm.",false);
        }
        Project next = project;
        next.points[selected] = point;
        if (!storage::valid(next)) return say("Check the name, coordinates and boundary crossings.",false);
        edit();
        project = next;
        return say("Point updated.");
    }
    bool align(double width) {
        if (detached || project.count<2 || project.closed || project.hasDesign ||
            !std::isfinite(width) || width < .01 || width > 25)
            return say("Use an open line and a width from 0.01 to 25 m.",false);
        edit();
        project.road = true;
        project.roadWidth = width;
        return say("Road follows the point elevations.");
    }
    void clearDesign() {
        if (detached || (!project.road && !project.hasDesign)) return;
        edit();
        project.road = project.hasDesign = false;
        project.design = project.eastGrade = project.northGrade = project.roadWidth = 0;
        say("Design removed. Points kept.");
    }
    bool boundary() {
        if (detached || project.road) return false;
        if (!project.closed && !validBoundary(project))
            return say("Need 3+ points and a non-crossing outline.", false);
        edit();
        project.closed = !project.closed;
        return say(project.closed ? "Boundary closed." : "Boundary open.");
    }
    void remove() {
        if (detached || selected < 0 || selected >= project.count) return;
        edit();
        for (int i = selected; i + 1 < project.count; ++i) project.points[i] = project.points[i+1];
        --project.count;
        if (!project.count) project.eastGrade = project.northGrade = 0;
        if (project.count<2) { project.road = false; project.roadWidth = 0; }
        selected = std::min(selected, project.count - 1);
        project.closed = false;
        stake = Stake::Off;
        say("Point removed. Check the new line order.");
    }
    bool level(double h, double east=0, double north=0) {
        if (detached || project.road || !std::isfinite(h) || std::abs(h) > 1e6 ||
            !std::isfinite(east) || !std::isfinite(north) || std::abs(east)>100 ||
            std::abs(north)>100 || (!project.count && (east || north)))
            return say("Check level and grades (-100 to +100%). A slope needs P1.", false);
        edit();
        project.hasDesign = true;
        project.design = h;
        project.eastGrade = east;
        project.northGrade = north;
        return say("Design set. Recalculate after terrain changes.");
    }
    bool drain(double h, double fall) {
        if (selected<=0 || selected>=project.count || !(fall>0 && fall<=100))
            return say("Select a drain beyond P1 and enter a positive fall up to 100%.",false);
        const auto& a = project.points[0];
        const auto& b = project.points[selected];
        const double run = geometry_detail::span(a,b);
        if (run<.01) return say("Drain too close to P1.",false);
        return level(h, -fall*(b.x-a.x)/run, fall*(b.z-a.z)/run);
    }
    void undo() {
        if (!canUndo || detached) return;
        ++revision;
        project = previous;
        canUndo = false;
        pending = Request::None;
        cancelEstimate();
        dirty = true;
        selected = project.count - 1;
        stake = Stake::Off;
        say("Undid the last edit.");
    }
    bool calculate() {
        if (scanning) return say("Finish the contour scan first.",false);
        if (detached || !project.closed || !project.hasDesign)
            return say("Close a boundary and set the design level.", false);
        running = estimate.begin(project);
        return say(running ? "Sampling terrain..." : "Cannot triangulate boundary.", running);
    }
    template<class Sample> void sample(Sample callback) {
        if (scanning) {
            contours.step(callback,24);
            scanning = !contours.done;
            if (!scanning) say(contours.missing ? "Terrain missing in parts of the scan." : "Contour snapshot complete.");
            return;
        }
        if (!running) return;
        estimate.step(project, callback, 24);
        if (!estimate.done) return;
        running = false;
        say(estimate.missing ? "Missing terrain. No estimate available." :
                               "Snapshot complete. Recalculate if terrain changes.");
    }
    Guidance guide(Point p) const {
        if (detached || stake == Stake::Off) return {};
        if (stake == Stake::Line) return nearest(project, p);
        if (selected < 0 || selected >= project.count) return {};
        const auto& a = project.points[selected];
        return {a.x-p.x, p.z-a.z, std::hypot(a.x-p.x,p.z-a.z), selected};
    }

    // Loading and starting fresh require an explicit confirmation. Never
    // overwrite the in-memory project until the candidate is fully validated.
    bool request(Request action, const char* dir, bool confirm = false) {
        if (action == Request::None || (confirm && action != pending)) return false;
        pending = Request::None;
        if (action != Request::New && (!dir || !*dir)) return say("No project folder available.", false);
        if (!confirm && (action != Request::Save || slotExists(dir, slot))) {
            pending = action;
            return false;
        }
        if (action == Request::Save) {
            if (!saveProject(dir, slot, project, status, sizeof status)) return false;
            dirty = false;
            snprintf(status, sizeof status, "Saved slot %d.", slot);
            return true;
        }
        if (action == Request::Export)
            return exportWindows(dir,slot,project,status,sizeof status);
        Project next{};
        if (action == Request::Load && !loadProject(dir, slot, next, status, sizeof status)) return false;
        if (action == Request::Import && !importWindows(dir,slot,next,status,sizeof status)) return false;
        ++revision;
        clearContours();
        project = next;
        detached = canUndo = false;
        dirty = action == Request::Import;
        selected = project.count - 1;
        stake = Stake::Off;
        cancelEstimate();
        if (action == Request::Import) return true;
        return say(action == Request::Load ? "Loaded. Verify points match this site." : "New project.");
    }
};
}
