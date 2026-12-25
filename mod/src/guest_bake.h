// Tracks an observed native colour. A matching copy does not identify its author.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace guest_bake {
struct Point {
    float x, z, mark;
    bool operator==(const Point&) const = default;
};

struct Stake {
    uint32_t id;
    Point point;
    float base;
    int32_t steps;
    bool operator==(const Stake&) const = default;
};

enum class Result { Ready, Waiting, Observed, Conflict, Unknown };

struct Progress {
    std::vector<Point> plan;
    std::vector<Stake> confirmed;
    bool initialPad = false;
    bool pending = false;
    uint64_t submitted = 0;

    Result Observe(std::span<const Stake> stakes, bool pad, uint64_t now, uint64_t timeout) {
        if (plan.empty()) return Result::Conflict;
        if (stakes.size() < confirmed.size()) return Result::Conflict;
        for (size_t i = 0; i < confirmed.size(); ++i)
            if (confirmed[i] != stakes[i]) return Result::Conflict;

        const bool awaitingMode = pending && confirmed.size() == plan.size();
        if (pad != initialPad && !awaitingMode) return Result::Conflict;
        if (stakes.size() != confirmed.size()) {
            if (!pending || awaitingMode || stakes.size() != confirmed.size() + 1)
                return Result::Conflict;
            const auto& added = stakes.back();
            if (!added.id || added.point != plan[confirmed.size()] ||
                added.base != added.point.mark || added.steps)
                return Result::Conflict;
            for (const auto& previous : confirmed)
                if (previous.id == added.id) return Result::Conflict;
            // A matching copy counts however late this frame is: the game may have frozen past the wait.
            confirmed.push_back(added);
            pending = false;
            return Result::Waiting;
        }

        if (!pending) return initialPad && confirmed.size() == plan.size() ? Result::Observed : Result::Ready;
        if (awaitingMode && pad) return Result::Observed;
        return now - submitted >= timeout ? Result::Unknown : Result::Waiting;
    }

    void Submitted(uint64_t now) {
        pending = true;
        submitted = now;
    }
};
}  // namespace guest_bake
