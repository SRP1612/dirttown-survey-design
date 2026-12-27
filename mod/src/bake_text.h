#pragma once
#include "localization.h"
#include "notice_fields.h"

// Confirmation compares the original preview byte for byte. Translate only
// the rendered copy, keeping point lists, element names and units verbatim.
namespace l10n::bake_text {
using notice_fields::View;
using notice_fields::Rule;
using notice_fields::Fields;

inline std::string Detail(Sentence& tr, View raw, int depth = 0) {
    if (!tr.index) return std::string(raw);
    if (depth > 5) { tr.complete = false; return std::string(raw); }
    const std::string key(raw);
    if (auto msg = FindCaption(key.c_str()); msg && raw == msg->text[0]) return tr(*msg);
    for (auto msg : {BakeAdvice,BakeLog}) {
        View suffix(msg.text[0]);
        if (raw.size() > suffix.size() && raw.ends_with(suffix))
            return Detail(tr,raw.substr(0,raw.size()-suffix.size()),depth+1) + tr(msg);
    }
    for (auto msg : {BakeExtra, BakeTrim, BakeReordered, BakeStraight, BakePointsRough, BakePointsLevel, BakeInterior, BakeOwn}) {
        View tail(msg.text[0]);
        if (raw == tail) return tr(msg);
        if (raw.size() > tail.size() && raw.ends_with(tail) && raw[raw.size()-tail.size()-1] == ' ')
            return Detail(tr,raw.substr(0,raw.size()-tail.size()-1),depth+1) + " " + tr(msg);
    }
    if (auto split = raw.find(" Pad max edge ("); split != View::npos && split)
        return Detail(tr,raw.substr(0,split),depth+1) + " " + Detail(tr,raw.substr(split+1),depth+1);
    for (auto msg : {BakeTry, BakeNear, BakeNearby}) {
        View pattern(msg.text[0]);
        auto split = raw.rfind(pattern.substr(0,pattern.find('{')));
        if (split != View::npos && split)
            return Detail(tr,raw.substr(0,split),depth+1) + Detail(tr,raw.substr(split),depth+1);
    }
    // d = count, u = measurement, f = decimal, l = point list, s = literal data.
    static constexpr Rule rules[] = {
        {BakeTight,"fuf"}, {BakePadCount,"d"}, {BakeFitCount,"d"}, {BakeColours,"dd"}, {BakeColourCap,"ddd"}, {BakeOut,"d"},
        {BakeTooFew,"ds"}, {BakeLeft,"dd"}, {BakeRight,"dd"}, {BakeGenerated,"dd"},
        {BakePadPair,"dd"}, {BakeSelection,"dd"}, {BakeOther,"ds"}, {BakeSpacing,"suu"},
        {BakeBankRate,"ddud"}, {BakeNearby,"d"}, {BakeNear,"d"}, {BakeTry,"ddd"}, {BakeKept,"udd"},
        {BakeOrange,"fu"}, {BakeSelected,"l"}, {BakePlan,"d"}, {BakeLocked,"s"},
        {BakeSampled,"sd"}, {BakeCapacity,"sd"}, {BakeOutside,"sd"}, {BakeShared,"sds"},
        {BakeNoPoints,"s"}, {BakePath,"s"}, {BakeJoins,"s"}, {BakeTransitions,"s"}, {BakeRoadLevel,"s"}, {BakeRoadRough,"s"},
        {BakeBlocked,"sduu"}, {BakeHeight,"sdsu"}, {BakeGap,"sdusu"},
        {BakeAcross,"d"}, {BakeWide,"d"}, {BakeHigh,"duu"}, {BakeNeed,"dd"}
    };
    for (auto rule : rules) {
        View args[5]{};
        if (!Fields(raw,rule,args)) continue;
        std::string nested;
        if (rule.msg.text[0] == BakeSpacing.text[0] || rule.msg.text[0] == BakeTooFew.text[0]) {
            const int i = rule.msg.text[0] == BakeSpacing.text[0] ? 0 : 1;
            nested = Detail(tr,args[i],depth+1);
            args[i] = nested;
        }
        if (args[3] == BakeOwn.text[0]) { nested = tr(BakeOwn); args[3] = nested; }
        return tr(rule.msg,{args[0],args[1],args[2],args[3],args[4]});
    }
    tr.complete = false;
    return key;
}

inline Line Notice(View raw, ImFont* face) {
    return Compose(face,[&](Sentence& tr) {
        if (!tr.index) return std::string(raw);
        View a[3]{};
        if (Fields(raw,{BakeShort,"s"},a)) return tr(BakeShort,{a[0]});
        if (Fields(raw,{BakeHinted,"ss"},a)) return tr(BakeHinted,{a[0],Detail(tr,a[1])});
        if (Fields(raw,{BakePlanting,"dds"},a)) return tr(BakePlanting,{a[0],a[1],Detail(tr,a[2])});
        for (auto msg : {BakeRefusal,BakeHud})
            if (Fields(raw,{msg,"ss"},a)) return tr(msg,{a[0],Detail(tr,a[1])});
        tr.complete = false;
        return std::string(raw);
    });
}

inline Line Preview(View raw, ImFont* face, size_t prefix = 0) {
    return Compose(face,[&](Sentence& tr) {
        if (!tr.index || prefix > raw.size()) return std::string(raw);
        std::string out(raw.substr(0,prefix));
        auto rest = raw.substr(prefix);
        for (;;) {
            auto end = rest.find("\n- ");
            out += Detail(tr,rest.substr(0,end));
            if (end == View::npos) return out;
            out += "\n- ";
            rest.remove_prefix(end+3);
        }
    });
}
} // namespace l10n::bake_text
