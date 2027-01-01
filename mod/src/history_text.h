#pragma once
#include "result_text.h"

// Undo entries retain their original keys for history, persistence and logs.
// Resolve known labels and their generated fields only when drawing.
namespace l10n::history_text {
using notice_fields::View;
using notice_fields::Rule;
using notice_fields::Fields;

inline const Message* Fixed(View step) {
    static constexpr Message steps[] = {
        HistoryStepUnlockElement, HistoryStepLockElement, HistoryStepElementLock,
        HistoryStepRenameElement, HistoryStepChangeElementColour, HistoryStepContinueRoad,
        HistoryStepPadOutline, HistoryStepMovePoint, HistoryStepMovePoints,
        HistoryStepMoveAllElements, HistoryStepClearElement, HistoryStepClearProject,
        HistoryStepInsertPoint, HistoryStepAddPoint, HistoryStepDrawRoad,
        HistoryStepDrawPad, HistoryStepDeletePoint, HistoryStepDeletePoints,
        HistoryStepToRoadSurface, HistoryStepSetHeight, HistoryStepOffsetHeights,
        HistoryStepLevelPoints, HistoryStepSetToGround, HistoryStepGradeRoad,
        HistoryStepApplyRamp, HistoryStepBendRadius, HistoryStepRoadBank,
        HistoryStepAutomaticGrade, HistoryStepGradeTransition, HistoryStepVerticalRadius,
        HistoryStepToggleRoadLoop, HistoryStepSwapLoopPoints, HistoryStepCurvePoints,
        HistoryStepBakeRoadSections,
        HistoryStepBakeRoadToPad, HistoryStepBreakRoadLink, HistoryStepConnectPoints,
        HistoryStepUnlinkPoint, HistoryStepSegmentWidth, HistoryStepRoadWidth,
        HistoryStepJoinRoads, HistoryStepDetachFork, HistoryStepJoinPad,
        HistoryStepDetachPad, HistoryStepPadTransitionLength, HistoryStepImportDesign,
        HistoryStepEditProject, HistoryStepMoveAll, HistoryStepClearAll,
        HistoryStepBakeBank, HistoryStepRecoverSplit, HistoryStepSplitRoad,
        HistoryStepStartSameColourBranch, HistoryStepWholeRoadWidth, HistoryStepRoadwayWidth,
        HistoryStepGradeSelection, HistoryStepSwapLoopSticks, HistoryStepOpenLoop,
        HistoryStepTidyLoop, HistoryStepCloseLoop, HistoryStepEnableManualRoadPathing,
        HistoryStepResetToGameAutoPathing, HistoryStepConnectRoadSticks, HistoryStepReEnableStickAutoSnap,
        HistoryStepDisableStickAutoSnap, HistoryStepCapRoadEndpoint, HistoryStepUncapRoadEndpoint,
        HistoryStepDetachTJunction, HistoryStepCurveRadius, HistoryStepAutomaticBank,
        HistoryStepBank, HistoryStepAutomaticGradeBreak, HistoryStepGradeBreak,
        HistoryStepRoadCrown, HistoryStepLegCrossfall, HistoryStepRoadStage, HistoryStepWidthTaper,
        HistoryStepRestoreSavedRoad, HistoryStepSharedEdit, HistoryStepCopySharedElement,
    };
    for (const auto& msg : steps) if (step == msg.text[0]) return &msg;
    return nullptr;
}

inline std::string Label(Sentence& tr, View step) {
    if (!tr.index) return std::string(step);
    if (auto msg = Fixed(step)) return tr(*msg);
    if (step == HistoryThis.text[0]) return tr(HistoryThis);
    View args[2]{};
    for (auto msg : {HistoryNewRoad,HistoryNewPad,HistoryExtendRoad,HistoryExtendPad})
        if (Fields(step,{msg,"sd"},args)) return tr(msg,{args[0],args[1]});
    for (auto verb : {HistoryMoved, HistoryAdded, HistoryRemoved, HistoryCurve,
                                    HistoryRamp, HistoryHeight, HistoryEdited}) {
        const std::string prefix = std::string(verb.text[0]) + " ";
        if (!step.starts_with(prefix)) continue;
        auto rest = step.substr(prefix.size());
        auto end = rest.find(' ');
        if (!end || end == std::string_view::npos || rest.find_first_not_of("0123456789") != end) continue;
        auto count = rest.substr(0,end);
        rest.remove_prefix(end);
        const std::string_view noun = count == "1" ? " stick" : " sticks";
        if (!rest.starts_with(noun)) continue;
        rest.remove_prefix(noun.size());
        if (!rest.empty() && !(rest.starts_with(" (") && rest.ends_with(")"))) continue;
        std::string colours(rest);
        if (rest.size() == 12 && rest.ends_with(" colours)") && rest[2] >= '4' && rest[2] <= '8')
            colours = tr(HistoryColours,{rest.substr(2,1)});
        return tr(HistoryStakes,{tr(verb),count,colours});
    }
    for (auto msg : {HistoryLevel,HistoryRaise,HistoryLower,HistoryGround,HistoryDelete,
                     HistoryElevation,HistoryClearGroup,HistoryRampName})
        if (Fields(step,{msg,"s"},args)) return tr(msg,{result_text::Selection(tr,args[0])});
    return std::string(step);
}

inline std::string Action(Sentence& tr, View name) {
    if (auto msg = result_text::Action(name)) return tr(*msg);
    if (auto msg = Fixed(name)) return tr(*msg);
    for (auto msg : {HistoryMoved,HistoryAdded,HistoryCurve,HistoryRamp})
        if (name == msg.text[0]) return tr(msg);
    const std::string key(name);
    if (auto msg = FindCaption(key.c_str()); msg && name == msg->text[0]) return tr(*msg);
    tr.complete = false;
    return key;
}

inline std::string Description(Sentence& tr, View text) {
    if (text == HistoryInserted.text[0]) return tr(HistoryInserted);
    View args[2]{};
    static constexpr Rule rules[] = {
        {HistoryLeft,"us"}, {HistoryRight,"us"}, {HistoryRoadTotal,"du"}, {HistoryRoadSize,"du"}
    };
    for (auto rule : rules)
        if (Fields(text,rule,args)) return tr(rule.msg,{args[0],args[1]});
    if (Fields(text,{HistoryPadArea,"su"},args)) {
        for (auto msg : {HistoryFlat,HistorySlope,HistoryOffset})
            if (args[0] == msg.text[0]) return tr(HistoryPadArea,{tr(msg),args[1]});
    }
    tr.complete = false;
    return std::string(text);
}

inline std::string Conflict(Sentence& tr, View text) {
    const View more(HistoryMore.text[0]);
    const bool many = text.ends_with(more);
    if (many) text.remove_suffix(more.size());
    View a[5]{};
    for (auto rule : {Rule{HistoryNear,"sffus"},Rule{HistoryAt,"sff"}})
        if (Fields(text,rule,a)) return tr(rule.msg,{a[0],a[1],a[2],a[3],a[4]}) + (many ? tr(HistoryMore) : "");
    tr.complete = false;
    return std::string(text);
}

inline bool Notice(View raw, ImFont* face, Line& line) {
    static constexpr Rule rules[] = {
        {HistoryEditMove,"sdd"}, {HistoryRampApplied,"spfffd"},
        {HistoryMoveDelta,"sfuu"}, {HistoryMissing,"ss"}, {HistoryPartial,"sddss"},
        {HistoryRefused,"ss"}, {HistoryUnknownId,"ss"}, {HistoryPlant,"sdsss"}, {HistoryPlantPlain,"sdss"}
    };
    for (auto rule : rules) {
        View a[6]{};
        if (!Fields(raw,rule,a)) continue;
        line = Compose(face,[&](Sentence& tr) {
            if (!tr.index) return std::string(raw);
            const auto msg = rule.msg;
            const View pattern(msg.text[0]);
            if (pattern == HistoryRampApplied.text[0]) return tr(msg,{a[0],a[1],a[2],a[3],a[4],a[5]});
            if (pattern == HistoryEditMove.text[0]) return tr(msg,{Label(tr,a[0]),a[1],a[2]});
            if (pattern == HistoryMoveDelta.text[0]) return tr(msg,{Label(tr,a[0]),a[1],a[2],a[3]});
            if (pattern == HistoryMissing.text[0]) return tr(msg,{Action(tr,a[0]),Label(tr,a[1])});
            if (pattern == HistoryPartial.text[0])
                return tr(msg,{Action(tr,a[0]),a[1],a[2],Conflict(tr,a[3]),Action(tr,a[4])});
            if (pattern == HistoryPlantPlain.text[0])
                return tr(msg,{Label(tr,a[0]),a[1],Action(tr,a[2]),a[3]});
            if (pattern == HistoryPlant.text[0]) {
                if (!a[2].starts_with(", ")) { tr.complete = false; return std::string(raw); }
                return tr(msg,{Label(tr,a[0]),a[1],", "+Description(tr,a[2].substr(2)),Action(tr,a[3]),a[4]});
            }
            return tr(msg,{Action(tr,a[0]),a[1]});
        });
        return true;
    }
    return false;
}
} // namespace l10n::history_text
