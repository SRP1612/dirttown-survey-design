#pragma once
#include "tool_access.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// Pure first-person targeting and gesture logic. Identity is always (area, id).
namespace fpselect {
enum class EditHint { Reopen, WaitForSlot, FollowHost, Unavailable };

inline EditHint BlockedEditHint(const ToolAccess& access, bool canEdit) {
    if (canEdit) return EditHint::Reopen;
    if (access.multiplayer && access.player < 0) return EditHint::WaitForSlot;
    if (access.followingHost) return EditHint::FollowHost;
    return EditHint::Unavailable;
}

struct Ref { int area; uint32_t id; };
inline bool operator==(Ref a, Ref b) { return a.area == b.area && a.id == b.id; }
struct Vec { double x, y, z; };
struct Point { Ref ref; Vec pos; };
struct Candidate { Ref ref; double angle, distance; };
class TargetScan {
public:
    TargetScan(Vec eye, Vec forward, double cone, Ref current, bool aimMoved)
        : eye_(eye), forward_(forward), cone_(cone), current_(current), aimMoved_(aimMoved),
          length_(std::sqrt(forward.x*forward.x + forward.y*forward.y + forward.z*forward.z)),
          valid_(std::isfinite(length_) && length_ >= 1e-9 && std::isfinite(cone) && cone >= 0) {}

    void Add(const Point& p) {
        if (!valid_ || keep_) return;
        const double x=p.pos.x-eye_.x, y=p.pos.y-eye_.y, z=p.pos.z-eye_.z;
        const double d=std::sqrt(x*x+y*y+z*z);
        if (!std::isfinite(d) || d < 1e-9) return;
        const double dot=(x*forward_.x+y*forward_.y+z*forward_.z)/(d*length_);
        const double a=std::acos(std::clamp(dot, -1.0, 1.0));
        if (!(dot > 0 && a <= cone_)) return;
        if (!aimMoved_ && p.ref == current_) { keep_ = true; return; }
        const Candidate candidate{p.ref, a, d};
        if (!best_ || Before(candidate, *best_)) best_ = candidate;
    }

    Ref Pick(bool open = false) const {
        if (open || keep_) return current_;
        return best_ ? best_->ref : Ref{-1, 0};
    }

private:
    static bool Before(const Candidate& a, const Candidate& b) {
        if (a.angle != b.angle) return a.angle < b.angle;
        if (a.distance != b.distance) return a.distance < b.distance;
        if (a.ref.area != b.ref.area) return a.ref.area < b.ref.area;
        return a.ref.id < b.ref.id;
    }
    Vec eye_, forward_;
    double cone_;
    Ref current_;
    bool aimMoved_;
    double length_;
    bool valid_, keep_ = false;
    std::optional<Candidate> best_;
};
// Camera sway moves the aim a few thousandths each frame. Measure against the aim
// when the target was last chosen (the anchor), so sway never undoes the current pick
// but a real turn (about 2 degrees) does.
inline bool AimMoved(Vec anchor, Vec now, double threshold = 0.04) {
    return std::fabs(now.x-anchor.x) + std::fabs(now.y-anchor.y) + std::fabs(now.z-anchor.z) > threshold;
}
inline bool Enabled(bool map, bool panel, bool mouse, bool typing, bool open) {
    return !map && !panel && (!mouse || open) && !typing;
}

// Posts and the first-person ring sample the same position, regardless of
// overlay visibility. A flat slot can change position on an edit or reorder.
class PostGround {
public:
    template<class Read>
    float At(uintptr_t site, uint64_t now, size_t index, float x, float z, Read read) {
        if (site_ != site) { Clear(); site_ = site; }
        if (!std::isfinite(x) || !std::isfinite(z)) return NAN;
        if (index >= entries_.size()) entries_.resize(index + 1);
        auto& entry = entries_[index];
        if (entry.valid && entry.x == x && entry.z == z && now >= entry.at && now - entry.at < 250) return entry.y;
        float y = NAN;
        if (!read(site, x, z, &y) || !std::isfinite(y)) y = NAN;
        entry = {x, z, y, now, true};
        return y;
    }
    void Clear() { entries_.clear(); }

private:
    struct Entry { float x, z, y; uint64_t at; bool valid; };
    uintptr_t site_ = 0;
    std::vector<Entry> entries_;
};

inline double VisibleHeight(double design, float ground) {
    return std::isfinite(ground) ? std::max(design, double(ground) + 0.35) : design;
}
constexpr int placeSector = 4;
constexpr int selectSector = 8;
constexpr int sectorCount = 8;
constexpr int moveSector = 5;
constexpr double centreRadius = 44;
inline bool BeltLine(std::string_view line, bool sticks) {
    if (!line.starts_with("tick ")) return sticks;
    const size_t k = line.find(' ', 5);
    if (k == line.npos || !line.substr(k).starts_with(" belt ")) return sticks;
    line.remove_prefix(k + 6);
    return line == "sticks" || line == "sticks\r";
}
constexpr double quarterTurn = 1.5707963267948966;
constexpr double sectorAngle = 4 * quarterTurn / sectorCount;
inline int Sector(double dx, double dy, int count = sectorCount, double radius = centreRadius) {
    if (count <= 0 || !std::isfinite(dx) || !std::isfinite(dy) || dx*dx + dy*dy <= radius*radius) return -1;
    const double ang = 4 * quarterTurn / count;
    double a = std::atan2(dy, dx) + quarterTurn + ang / 2;
    if (a < 0) a += 4 * quarterTurn;
    return int(a / ang) % count;
}
// #56: a second page of road tools in the same hold. Scrolling with the cursor in the hub turns the page; it never
// edits. Page 1: Road width, Leg grade, Right lane, Leg width, Crossfall and Left lane (scroll); Level and Bake road
// (release). The lanes sit on their own side of the wheel. Bake road only opens the map preview.
constexpr int pageCount = 2, roadPage = 1;
constexpr int roadWidthSector = 0, legGradeSector = 1, rightLaneSector = 2, legWidthSector = 3,
              crossfallSector = 4, levelSector = 5, leftLaneSector = 6, roadBakeSector = 7, roadTools = 8;
inline bool Adjustable(int sector, int page = 0) {
    return page == roadPage ? sector >= 0 && sector < roadTools && sector != levelSector && sector != roadBakeSector
                            : sector >= 0 && sector < 4;
}
// EditKeys action numbers: Height (1/2), Radius (3/9), Bank (4/10), Grade break (11/12),
// Place point (13), Move here (5), To ground (27), Delete (8). Road tools: road width (30/31),
// leg width (32/33), left lane (34/35), right lane (36/37), leg grade (38/39), crossfall (40/41),
// level the element (6), preview a bake (24). 0: no action.
inline int EditAction(int sector, bool decrease, int page = 0) {
    if (sector < 0 || sector >= selectSector) return 0;
    if (page == roadPage) {
        constexpr int road[] = {30,38,36,32,40,6,34,24};
        if (sector >= roadTools) return 0;
        return road[sector] + (decrease && Adjustable(sector, page));
    }
    constexpr int up[] = {1,3,4,11,13,5,27,8};
    constexpr int down[] = {2,9,10,12};
    return decrease && Adjustable(sector) ? down[sector] : up[sector];
}
enum class Gesture { None, Tap, Open, Step, Pick, Cancel, Page };
struct Hold {
    bool down = false, open = false, scrolled = false, dismissed = false, leftCentre = false;
    int Hit(double x, double y, double scale, bool picker) {
        const int wedge = Sector(x,y,sectorCount,centreRadius*scale);
        if (wedge >= 0) leftCentre = true;
        if (wedge < 0 && !picker && !leftCentre && std::isfinite(x) && std::isfinite(y)) return selectSector;
        return wedge;
    }
    double started = 0;
    int wheelSector = -1;
    double wheelRemainder = 0;
    int page = 0;                                   // every hold opens on the first page
    double pageRemainder = 0;
    bool editsAllowed = true;
    Gesture Update(bool held, double now, double threshold, bool enabled = true, int sector = -1, double wheel = 0,
                   bool canEdit = true) {
        if (dismissed) { dismissed = held; return Gesture::None; }
        if (!enabled || !std::isfinite(now)) {
            const bool was = down; down = open = false;
            dismissed = held;
            return was ? Gesture::Cancel : Gesture::None;
        }
        threshold = std::isfinite(threshold) ? std::max(0.0, threshold) : 0.25;
        if (held && !down) {
            editsAllowed = canEdit;
            down = true; open = scrolled = leftCentre = false; started = now;
            wheelSector = -1; wheelRemainder = 0; page = 0; pageRemainder = 0;
        }
        // Permission lost during a hold stays lost until the next press.
        editsAllowed = editsAllowed && canEdit;
        if (down && held && !open && now - started >= threshold) { open = true; return Gesture::Open; }
        if (open) {
            if (sector != wheelSector) { wheelSector = sector; wheelRemainder = 0; pageRemainder = 0; }
            const bool hub = sector < 0 || sector == selectSector;
            if (held && hub && std::isfinite(wheel) && wheel != 0) {   // a page turn: not an edit, release still free
                pageRemainder += wheel;
                if (std::abs(pageRemainder) >= 1) {
                    pageRemainder = 0;
                    page = (page + 1) % pageCount;
                    leftCentre = true;                       // the hub then cancels, as after any other look round
                    return Gesture::Page;
                }
            } else if (std::isfinite(wheel) && wheel != 0) {
                scrolled = true;
                if (held && editsAllowed && Adjustable(sector, page)) {
                    wheelRemainder += wheel;
                    if (std::abs(wheelRemainder) >= 1) return Gesture::Step;
                }
            }
        }
        if (down && !held) {
            const bool wasOpen = open; down = open = false;
            if (wasOpen) return !scrolled && sector >= 0 && !Adjustable(sector, page) &&
                                (sector == selectSector || (editsAllowed && EditAction(sector, false, page))) ? Gesture::Pick : Gesture::Cancel;
            return now - started < threshold ? Gesture::Tap : Gesture::Cancel;
        }
        return Gesture::None;
    }
    int TakeSteps() {
        const int steps = static_cast<int>(wheelRemainder);
        wheelRemainder -= steps;
        return steps;
    }
};
}
