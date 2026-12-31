#pragma once
#include "storage.h"

namespace macsurvey {
enum class Request { None, Save, Load, New };
enum class Stake { Off, Point, Line };

struct Field {
    Project project{}, previous{};
    Estimate estimate{};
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
    void leave() {
        cancelEstimate();
        stake = Stake::Off;
        pending = Request::None;
        detached = project.count || project.hasDesign || canUndo;
        if (detached) say("Check this is the same site before resuming.");
    }
    void edit() {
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
    bool boundary() {
        if (detached) return false;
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
        selected = std::min(selected, project.count - 1);
        project.closed = false;
        stake = Stake::Off;
        say("Point removed. Check the new line order.");
    }
    bool level(double h) {
        if (detached || !std::isfinite(h) || std::abs(h) > 1e6)
            return say("Invalid level or inactive site.", false);
        edit();
        project.hasDesign = true;
        project.design = h;
        return say("Level set. Recalculate after terrain changes.");
    }
    void undo() {
        if (!canUndo || detached) return;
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
        if (detached || !project.closed || !project.hasDesign)
            return say("Close a boundary and set the design level.", false);
        running = estimate.begin(project);
        return say(running ? "Sampling terrain..." : "Cannot triangulate boundary.", running);
    }
    template<class Sample> void sample(Sample callback) {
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
        Project next{};
        if (action == Request::Load && !loadProject(dir, slot, next, status, sizeof status)) return false;
        project = next;
        dirty = detached = canUndo = false;
        selected = project.count - 1;
        stake = Stake::Off;
        cancelEstimate();
        return say(action == Request::Load ? "Loaded. Verify points match this site." : "New project.");
    }
};
}
