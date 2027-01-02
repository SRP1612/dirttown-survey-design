#pragma once
#include "localization.h"
#include "notice_fields.h"

namespace l10n::result_text {
using notice_fields::View;
using notice_fields::Rule;
using notice_fields::Fields;

inline std::string Reader(Sentence& tr, View raw) {
    if (!tr.index) return std::string(raw);
    View line[5]{};
    const bool numbered = Fields(raw,{FileParseLine,"ds"},line);
    const auto reason = numbered ? line[1] : raw;
    std::string detail;
    const std::string key(reason);
    if (auto msg = FindCaption(key.c_str()); msg && reason == msg->text[0])
        detail = tr(*msg);
    else {
        static constexpr Rule rules[] = {
            {FileParseNew,"d"}, {FileParseLoop,"s"}, {FileParseColour,"s"},
            {FileParseNumber,"s"}, {FileParseBoth,"s"}, {FileParsePad,"s"}, {FileParseKey,"s"}
        };
        for (auto rule : rules) {
            View args[5]{};
            if (Fields(reason,rule,args)) { detail = tr(rule.msg,{args[0]}); break; }
        }
    }
    if (detail.empty()) { tr.complete = false; return std::string(raw); }
    return numbered ? tr(FileParseLine,{line[0],detail}) : detail;
}

inline Line Import(View raw, ImFont* face) {
    return Compose(face,[&](Sentence& tr) {
        if (!tr.index) return std::string(raw);
        View detail = raw.substr(View("Import: ").size());
        const auto split = detail.find(": ");
        if (split != View::npos && !detail.starts_with("line ")) {
            const auto error = Reader(tr,detail.substr(split+2));
            return tr(FileParseImport,{tr(FileParseNamed,{detail.substr(0,split),error})});
        }
        return tr(FileParseImport,{Reader(tr,detail)});
    });
}
inline std::string Terrain(Sentence& tr, View fit) {
    std::string extra;
    const View ties(FileAgainTies.text[0]);
    if (fit.ends_with(ties)) {
        extra = tr(FileAgainTies);
        fit.remove_suffix(ties.size());
    }
    if (auto version = fit.find(" (made on "); version != View::npos && fit.ends_with(')')) {
        auto source = fit.substr(version+2,fit.size()-version-3);
        View args[2]{};
        if (source == FileAgainVersion.text[0]) extra = tr(FileAgainVersion);
        else if (Fields(source,{FileAgainMap,"s"},args)) extra = tr(FileAgainMap,{args[0]});
        else tr.complete = false;
        extra = " (" + extra + ")";
        fit = fit.substr(0,version);
    }
    for (auto msg : {FileAgainCheck,UiImportSameTerrain,UiCoopCanTTellAnOlderFile})
        if (fit == msg.text[0]) return tr(msg) + extra;
    if (fit == "MADE ON ANOTHER MAP (other size)") return tr(UiCoopMadeOnAnotherMapOtherSize) + extra;
    if (fit == "MADE ON ANOTHER MAP (sticks off this map)") return tr(UiCoopMadeOnAnotherMapSticksOff) + extra;
    View args[2]{};
    for (auto msg : {FileAgainDiff,FileAgainUnsure})
        if (Fields(fit,{msg,"u"},args)) return tr(msg,{args[0]}) + extra;
    tr.complete = false;
    return {};
}

inline Line ConfirmImport(View raw, ImFont* face) {
    return Compose(face,[&](Sentence& tr) {
        if (!tr.index) return std::string(raw);
        auto key = [&](View k) {
            if (k == "ADD") return tr(FileAgainButton);
            if (k == "PLANT") return tr(FileAgainStake);
            if (k == "Import") return tr(FileImport);
            return std::string(k);
        };
        View a[4]{};
        // Fit text can itself contain a sentence about manual ties.
        if (Fields(raw,{FileAgainAdd,"rsdd"},a))
            return tr(FileAgainAdd,{Terrain(tr,a[0]),key(a[1]),a[2],a[3]});
        // The optional replacement and trim notices precede the terrain summary.
        const auto pos = raw.find(" sticks",raw.find(" again within 10 s to plant "));
        if (pos == View::npos) { tr.complete = false; return std::string(raw); }
        const auto after = pos + View(" sticks").size();
        const bool anyway = raw.substr(after).starts_with(" anyway");
        const auto start = after + (anyway ? View(" anyway").size() : 0);
        const auto end = anyway ? raw.size() : raw.find(" (",start);
        if (end == View::npos) { tr.complete = false; return std::string(raw); }
        auto detail = raw.substr(start,end-start);
        std::string suffix;
        if (auto trim = detail.find(". Pad trim "); trim != View::npos) {
            if (!Fields(detail.substr(trim),{FileAgainTrim,"uu"},a)) tr.complete = false;
            suffix = tr(FileAgainTrim,{a[0],a[1]});
            detail = detail.substr(0,trim);
        }
        if (!detail.empty()) {
            if (detail == ", replacing 1 colour") a[0] = "1";
            else if (!Fields(detail,{FileAgainReplace,"d"},a)) tr.complete = false;
            suffix = tr(FileAgainReplace,{a[0]}) + suffix;
        }
        const std::string base = std::string(raw.substr(0,start)) + std::string(raw.substr(end));
        if (anyway && Fields(base,{FileAnyway,"rsd"},a))
            return tr(FileAnyway,{Terrain(tr,a[0]),key(a[1]),a[2]}) + suffix;
        if (!anyway && Fields(base,{FileAgainPlant,"sds"},a))
            return tr(FileAgainPlant,{key(a[0]),a[1],Terrain(tr,a[2])}) + suffix;
        tr.complete = false;
        return std::string(raw);
    });
}

// Translate only known action slots. Names, paths and bindings stay literal.
inline const Message* Action(View value) {
    if (value == "Undo" || value == "undo" || value == "Undone") return &HistoryUndo;
    if (value == "Redo" || value == "redo" || value == "Redone") return &HistoryRedo;
    if (value == "Import") return &ResultImport;
    if (value == "Bake") return &ResultBake;
    if (value == "road") return &LegendRoad;
    if (value == "pad") return &LegendPad;
    return nullptr;
}

inline std::string Selection(Sentence& tr, View name) {
    View args[2]{};
    for (auto msg : {HistorySelected,HistorySelectedPoints}) {
        if (!Fields(name,{msg,"ds"},args)) continue;
        View count[1]{};
        if (Fields(args[1],{HistoryGroupTotal,"d"},count))
            return tr(msg,{args[0],tr(HistoryGroupTotal,{count[0]})});
        return tr(msg,{args[0],args[1]});
    }
    return std::string(name);
}

inline bool Translate(View raw, ImFont* face, Line& out) {
    static constexpr Rule rules[] = {
        {ResultRemove,"sd"},
        {ResultRemoveUndo,"sd"},
        {ResultDefaultPctSetting,"f"},
        {ResultMaxPctSetting,"f"},
        {ResultFlatAuto,"p"},
        {ResultFlatAutoPct,"p"},
        {ResultFlatDefault,"p"},
        {ResultFlatDefaultPct,"p"},
        {ResultSwap,"pp"},
        {ResultCross,"pps"},
        {ResultTidy,"sdus"},
        {ResultTidyAlready,"sdus"},
        {ResultCrossed,"sddu"},
        {ResultOrdered,"sdu"},
        {ResultSnapSurface,"sdsu"},
        {ResultSnapCentre,"sdsu"},
        {ResultMovePoint,"puff"},
        {ResultSnapRing,"pussf"},
        {ResultChangedMap,"ss"},
        {ResultChangedUnknown,"s"},
        {ResultRetakeDate,"ss"},
        {ResultRetakeNow,"s"},
        {ResultGradeOne,"fdd"},
        {ResultGradeMany,"fdd"},
        {ResultReject,"sd"},
        {ResultRolledBack,"sd"},
        {ResultSnapOn,"s"},
        {ResultSnapOff,"s"},
        {ResultCap,"s"},
        {ResultUncap,"s"},
        {ResultSession,"s"},
        {ResultVehicle,"s"},
        {ResultHidden,"s"},
        {ResultShown,"s"},
        {ResultGuestLock,"s"},
        {ResultHostLock,"s"},
        {ResultUnlocked,"s"},
        {ResultMoveNamed,"sduff"},
        {ResultSnapLeftEnd,"pusf"},
        {ResultSnapLeft,"pusf"},
        {ResultSnapRightEnd,"pusf"},
        {ResultSnapRight,"pusf"},
        {ResultWholeLimited,"u"},
        {ResultWholeLimitedNarrow,"u"},
        {ResultWholeSet,"u"},
        {ResultWholeSetNarrow,"u"},
        {ResultSegmentLimited,"u"},
        {ResultSegmentLimitedNarrow,"u"},
        {ResultSegmentSet,"u"},
        {ResultSegmentSetNarrow,"u"},
        {ResultSegmentSides,"uu"},
        {UiNoticeCrewShared,"s"}, {UiNoticeCrewShares,"s"}, {UiNoticeCrewOwner,"s"},
        {ResultGuestName,"ss"}, {ResultLaterName,"ss"}, {ResultRenamed,"ss"},
        {ResultMoveGap,"puffus"},
        {ResultRolledMore,"sdds"}, {ResultRolledNone,"sdds"},
        {ResultWidthLimit,"u"}, {ResultWidthBelow,"u"},
        {ResultOne,"a"}, {ResultMany,"ad"},
        {ResultPoints,"s"},
        {ResultCollision,"usu"},
        {ResultMinimum,"u"},
        {ResultAdded,"sfff"},
        {ResultDeleted,"sd"},
        {ResultOffMap,"d"},
        {ResultMoved,"ddfuu"},
        {ResultStopped,"d"},
        {ResultRefused,"ddd"},
        {ResultCleared,"dd"},
        {ResultKept,"d"},
        {ResultRings,"d"},
        {ResultCurveMode,"s"},
        {ResultCurveSingle,"sd"},
        {ResultSkipped,"dssd"},
        {ResultPlaced,"dss"},
        {ResultSave,"ss"},
        {ResultUntouched,"s"},
        {ResultShare,"s"},
        {ResultSingle,"sd"},
        {ResultExport,"dds"},
        {ResultCopied,"sd"},
        {ResultMigrated,"s"},
        {ResultUndoKey,"s"},
        {ResultOpenFailed,"s"},
        {ResultOpened,"s"},
        {ResultIncomplete,"d"},
        {ResultBaked,"dd"}, {ResultReplaced,"ddd"},
        {ResultCopiedRoads,"dd"},
        {ResultPartial,"sdd"},
        {ResultVerify,"sd"},
        {ResultGuest,"dss"},
        {ResultFrom,"dss"},
        {ResultVerifyWait,"dd"},
        {ResultRoadsWait,"dd"},
        {ResultOmitted,"sdsd"},
        {ResultBaking,"sds"},
        {ResultImported,"d"},
        {ResultNearest,"pfu"},
        {ResultCreated,"sd"},
        {ResultJoined,"ssuf"},
        {ResultFork,"uf"},
        {ResultRamp,"ppu"},
        {ResultLoop,"s"},
        {ResultGrade,"su"},
        {ResultGraded,"sfffd"},
        {ResultMaxRadius,"pu"},
        {ResultSameRadius,"pu"},
        {ResultLimit,"pu"},
        {ResultRadius,"pu"},
        {ResultDefault,"pf"},
        {ResultDefaultPct,"pf"},
        {ResultBank,"pfuuuf"},
        {ResultBankPct,"pfuuuf"},
        {ResultAuto,"p"},
        {ResultMaximum,"pu"},
        {ResultTransition,"pu"},
        {ResultSharp,"p"},
        {ResultPad,"s"},
        {ResultClose,"ss"},
        {ResultOrdinary,"s"},
        {ResultNeed,"s"},
        {ResultBreak,"u"},
        {ResultConfirm,"u"},
        {ResultNoRing,"u"},
        {ResultNoEdge,"u"},
        {ResultSurface,"psu"},
        {ResultCentre,"psuf"},
        {ResultGround,"p"},
        {ResultRing,"u"},
        {ResultEdge,"uu"},
        {ResultLevel,"sfd"},
        {ResultSurvey,"s"},
        {ResultWorkshop,"s"},
        {ResultRetake,"fus"},
        {ResultFirst,"fu"},
        {ResultCapture,"fuus"},
        {ResultSaved,"fuf"},
        {ResultFailed,"s"},
        {ResultBlade,"u"},
        {ResultTemporary,"uss"},
        {ResultSummary,"sdd"},
        {ResultLive,"d"},
        {ResultWhole,"u"},
        {ResultPasses,"sdu"},
        {ResultPassStep,"sddu"},
        {ResultPassGrade,"sdd"},
        {ResultPassUnmeasured,"s"},
        {ResultLocked,"d"},
        {ResultOutside,"sd"},
        {ResultGap,"sduu"},
        {ResultInterrupted,"sdd"},
        {ResultSplit,"ddss"},
        {ResultEditLocked,"d"},
        {ResultSet,"sfd"},
        {ResultOffset,"sud"},
        {ResultNoGround,"sdd"},
        {ResultToGround,"sd"},
        {ResultUnlock,"s"},
        {ResultEmpty,"s"},
        {ResultFull,"ssd"},
        {ResultMissing,"sd"},
        {ResultInvalid,"sds"},
        {ResultCopy,"dd"},
        {ResultDeleteLocked,"d"},
        {ResultDelete,"sd"},
        {ResultPreset,"s"},
        {ResultSetting,"s"},
        {ResultManual,"s"},
        {ResultReset,"s"},
        {ResultDetached,"s"},
        {ResultBranch,"s"},
        {ResultName,"s"},
        {ResultEnterBreak,"u"},
        {ResultEnterRadius,"fu"},
        {ResultPosition,"s"},
        {ResultElevation,"s"},
        {ResultFeet,"s"},
        {ResultWidth,"u"},
        {ResultLeg,"u"},
        {ResultMachine,"ds"},
        {ResultAutoBank,"pfuf"},
        {ResultAutoBankPct,"pfuf"},
        {ResultUnavailable,"a"},
        {ResultChanged,"as"},
        {ResultBlocked,"au"},
        {ResultPaused,"as"},
        {ResultSome,"add"},
        {ResultProgress,"add"},
        {ResultNeeds,"a"},
        {ResultNothing,"ad"},
        {ResultKind,"saa"},
        {ResultStarted,"sa"},
    };
    for (const auto& rule : rules) {
        const char first = rule.msg.text[0][0];
        if (first != '{' && !raw.starts_with(first)) continue;
        View args[6]{};
        if (!Fields(raw,rule,args)) continue;
        out = Compose(face,[&](Sentence& tr) {
            if (!tr.index) return std::string(raw);
            std::string labels[6];
            const View pattern(rule.msg.text[0]);
            if (pattern == ResultSet.text[0] || pattern == ResultOffset.text[0] ||
                pattern == ResultToGround.text[0] || pattern == ResultNoGround.text[0] ||
                pattern == ResultDelete.text[0]) {
                labels[0] = Selection(tr,args[0]);
                args[0] = labels[0];
            }
            for (size_t i = 0; i < rule.fields.size(); ++i) {
                if (rule.fields[i] != 'a') continue;
                const auto* label = Action(args[i]);
                if (!label) { tr.complete = false; return std::string(raw); }
                labels[i] = tr(*label);
                args[i] = labels[i];
            }
            return tr(rule.msg,{args[0],args[1],args[2],args[3],args[4],args[5]});
        });
        return true;
    }
    return false;
}
} // namespace l10n::result_text
