#pragma once
#include "localization.h"
#include "stakeout.h"
#include <charconv>
#include <cmath>
#include <string_view>

namespace l10n::drawing_reason {
// The drawing engine also uses these English strings for decisions and diagnostics.
// Only recognize complete known messages at the UI boundary. Keep the original
// spelling of every measurement, unit, colour and element ID.
using View = std::string_view;
enum class Field { Count, Code, Colour, Colours, Distance, Number, PointTag };

inline bool Digits(View value) {
    return !value.empty() && value.find_first_not_of("0123456789") == View::npos;
}

inline bool Valid(Field field, View value) {
    switch (field) {
    case Field::Count: return Digits(value);
    case Field::PointTag: return value.size() >= 2 && Digits(value.substr(1));
    case Field::Code:
        return value.size() >= 3 && (value.front() == 'P' || value.front() == 'R') && Digits(value.substr(1));
    case Field::Colour:
        for (const char* name : stake::kStickCol) if (value == name) return true;
        return false;
    case Field::Colours: {
        bool first = true;
        for (const char* name : stake::kStickCol) {
            if (!first) {
                if (!value.starts_with(", ")) return false;
                value.remove_prefix(2);
            }
            first = false;
            if (!value.starts_with(name)) return false;
            value.remove_prefix(View(name).size());
        }
        return value.empty();
    }
    case Field::Distance:
        if (value.ends_with(" ft")) value.remove_suffix(3);
        else if (value.ends_with(" m")) value.remove_suffix(2);
        else return false;
        [[fallthrough]];
    case Field::Number:
        if (value.empty()) return false;
        double n;
        const auto end = value.data() + value.size();
        const auto parsed = std::from_chars(value.data(), end, n);
        return parsed.ec == std::errc{} && parsed.ptr == end && std::isfinite(n);
    }
    return false;
}

// English reason templates use consecutive {0} ... {2} fields separated by
// literal text. Match the final suffix from the right (a value can contain '.').
inline int MatchFields(View why, View pattern, const Field (&fields)[3], View (&args)[3]) {
    const auto first = pattern.find('{');
    if (first == View::npos || !why.starts_with(pattern.substr(0, first))) return 0;
    pattern.remove_prefix(first);
    why.remove_prefix(first);
    for (int i = 0; i < 3; ++i) {
        if (pattern.size() < 3 || pattern[0] != '{' || pattern[1] != '0' + i || pattern[2] != '}') return 0;
        pattern.remove_prefix(3);
        const auto next = pattern.find('{');
        const auto sep = pattern.substr(0, next);
        const bool last = next == View::npos;
        if (last && !why.ends_with(sep)) return 0;
        const auto end = last ? why.size() - sep.size() : why.find(sep);
        if (end == View::npos || !Valid(fields[i], why.substr(0, end))) return 0;
        args[i] = why.substr(0, end);
        if (last) return i + 1;
        why.remove_prefix(end + sep.size());
        pattern.remove_prefix(next);
    }
    return 0;
}

inline int Match(View why, View pattern, Field field, View (&args)[3]) {
    return MatchFields(why, pattern, {field, field, field}, args);
}

inline std::string Detail(Sentence& t, View why, bool spacingOnly = false) {
    if (why == ReasonDuplicate.text[0]) return t(ReasonDuplicate);
    if (why == ReasonDraftDuplicate.text[0]) return t(ReasonDraftDuplicate);
    View args[3];
    for (const auto& msg : {ReasonExistingGap, ReasonDraftGap})
        if (Match(why, msg.text[0], Field::Distance, args) == 2) return t(msg, {args[0], args[1]});
    if (spacingOnly) { t.complete = false; return {}; }
    static constexpr Message plain[] = {
        ReasonCannot, ReasonNoColour, ReasonEmptyLocked, ReasonUnlock, ReasonOpposite, ReasonCorners,
        ReasonCancel, ReasonLockMove, ReasonNoGround, ReasonInvalidPoint, ReasonRotation,
        ReasonRoadMin, ReasonEmpty, ReasonPointHeight, ReasonInsertEarly, ReasonInsert,
        ReasonOccupied, ReasonInsertGap, ReasonOffsetMin, ReasonOffsetGap, ReasonOffsetLoop, ReasonOffsetRoad,
        ReasonPadMin, ReasonCornerHeight, ReasonCross, ReasonNoArea, ReasonPrevious, ReasonSnap,
        RoadPreviewFirst, RoadStartFirst, RoadSelectFirst, RoadInvalidLock
    };
    for (const auto& msg : plain) if (why == msg.text[0]) return t(msg);
    struct Rule { Message msg; Field field; };
    static constexpr Rule rules[] = {
        {ReasonPreviousGap, Field::Distance},
        {ReasonNoDesign, Field::Count}, {ReasonCapacity, Field::Count}, {ReasonElementUsed, Field::Code},
        {ReasonColourUsed, Field::Colour}, {ReasonColourLocked, Field::Colour}, {ReasonAllUsed, Field::Colours},
        {ReasonPadOccupied, Field::Colour}, {ReasonRoadOnPad, Field::Colour}, {ReasonLoop, Field::Colour},
        {ReasonColourFull, Field::Colour}, {ReasonSelf, Field::Colour}, {ReasonShallow, Field::Number},
        {ReasonTangent, Field::Number}, {ReasonGrade, Field::Number}, {ReasonPadGrade, Field::Number},
        {ReasonPadDirection, Field::Number}, {ReasonPadOffset, Field::Number}
    };
    for (const auto& rule : rules) {
        switch (Match(why, rule.msg.text[0], rule.field, args)) {
        case 1: return t(rule.msg, {args[0]});
        case 2: return t(rule.msg, {args[0], args[1]});
        case 3: return t(rule.msg, {args[0], args[1], args[2]});
        }
    }
    t.complete = false;
    return {};
}
} // namespace l10n::drawing_reason

namespace l10n {
inline Line DrawingReason(std::string_view why, ImFont* preferred, bool refused = false) {
    if (refused && why.empty()) why = ReasonCannot.text[0];
    return Compose(preferred, [&](Sentence& t) {
        std::string body;
        if (!t.index) body = why;
        else if (why.starts_with("Point ") || why.starts_with("Corner ")) {
            // BuildRoad and BuildPad add at most one numbered prefix to a spacing error.
            const bool point = why.starts_with("Point ");
            const auto rest = why.substr(point ? 6 : 7);
            const auto split = rest.find(": ");
            if (split == std::string_view::npos || !drawing_reason::Digits(rest.substr(0, split))) t.complete = false;
            else body = t(point ? ReasonPoint : ReasonCorner,
                          {rest.substr(0, split), drawing_reason::Detail(t, rest.substr(split + 2), true)});
        } else body = drawing_reason::Detail(t, why);
        return refused ? t(ReasonRefused, {body}) : body;
    });
}
} // namespace l10n
