// saved_roads_ui.h - Paper-styled Saved roads panel and inline restore confirmation
// UI for Survey and Design (DT-0433 / DT-0435).
//
// Included by mapview.h at global scope, after MapState / MapInput /
// paper helpers (BeginSlip, EndSlip, CaptionButton, CaptionWidth, PanelNote,
// Rule, Tip) are defined. Uses zero new kKeySpecs entries so action_bindings.py
// and mod.toml stay unchanged.
#pragma once
#include "saved_roads.h"
#include <cstdio>
#include <ctime>
#include <functional>
#include <string>
#include <vector>

namespace mapview {

using saved_roads::SavedRoadRow;
using saved_roads::SavedRoadPreview;
using saved_roads::SavedRoadsInput;
using saved_roads::SavedRoadsUiState;

inline std::string SavedRoadDateText(int64_t unixSec) {
    if (unixSec <= 0) return {};
    std::time_t tt = static_cast<std::time_t>(unixSec);
    std::tm tm{};
#ifdef _WIN32
    if (localtime_s(&tm, &tt) != 0) return {};
#else
    if (!localtime_r(&tt, &tm)) return {};
#endif
    char buf[32];
    snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min);
    return buf;
}

inline std::string SavedRoadSpecsText(const SavedRoadRow& row) {
    char buf[160];
    snprintf(buf, sizeof buf, "%zu pts  %.1f %s", row.points, readout::Length(row.lengthM), readout::Unit());
    std::string out = buf;
    if (row.closed) out += "  loop";
    if (row.crownPct > 0) {
        snprintf(buf, sizeof buf, readout::bankPercent ? "  crown %.1f%%" : "  crown %.1f deg",
                 readout::bankPercent ? row.crownPct : bank::PctToDeg(row.crownPct));
        out += buf;
    }
    if (row.maxBankPct > 0) {
        snprintf(buf, sizeof buf, readout::bankPercent ? "  bank %.1f%%" : "  bank %.1f deg",
                 readout::bankPercent ? row.maxBankPct : bank::PctToDeg(row.maxBankPct));
        out += buf;
    }
    if (row.hasCustomWidths) out += "  widths";
    if (row.hasLegFalls) out += "  crossfall";
    if (row.hadJunctions) out += "  detached";
    return out;
}

inline void DrawSavedRoadsPanel(MapState& st, const MapInput& in) {
    using namespace paper;
    auto& ui = st.savedRoads;
    if (st.focus || !ui.open) return;

    const SavedRoadsInput empty{};
    const SavedRoadsInput& data = in.savedRoads ? *in.savedRoads : empty;
    const double now = ImGui::GetTime();
    if (ui.preview.active && ui.preview.confirmUntil > 0 && now > ui.preview.confirmUntil) {
        ui.CancelPreview();
    }
    if (ui.removeArmId && now > ui.removeArmUntil) {
        ui.removeArmId = 0;
    }
    // Preserve a custom shelf name until the player types a replacement.
    const auto& target = data.update;
    const auto& defaultName = target.id ? target.previousName : data.selectedRoadDefaultName;
    if (defaultName != ui.lastDefaultName || target != ui.lastTarget) {
        ui.lastDefaultName = defaultName;
        ui.lastTarget = target;
        ui.update = {};
        snprintf(ui.saveName,sizeof ui.saveName,"%s",defaultName.c_str());
    }
    if (!st.edit || !data.canSave || ui.showRecent || now >= ui.update.until) ui.update = {};

    Rule();
    const float k = S();
    const float full = ImGui::GetContentRegionAvail().x;
    const float h = std::floor(24 * k), gapX = 5 * k;
    auto beside = [&](float need) {
        if (ImGui::GetItemRectMax().x + gapX + need <= ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x) ImGui::SameLine(0,gapX);
    };


    {
        auto c = l10n::Caption("SAVED ROADS", fBold);
        Font f(c.font, kCaps);
        ImGui::TextUnformatted(c.text);
    }


    char recBtn[48];
    snprintf(recBtn, sizeof recBtn, "Recently cleared (%zu)##srrec", data.recent.size());
    const auto recCaption = data.loadError.empty()
        ? l10n::Format(l10n::UiSavedRoadsRecentCount, fBold, {std::to_string(data.recent.size())})
        : l10n::Format(l10n::ShelfRecentTab, fBold, {});
    const float wSaved = CaptionWidth("Saved");
    const float wRec = CaptionWidth(recBtn, kCaps, {recCaption.text.c_str(), recCaption.font});
    const float wCls = CaptionWidth("Close");

    if (CaptionButton("Saved##srsaved", ImVec2(wSaved, 0), !ui.showRecent, kCaps, h)) {
        ui.showRecent = false;
        ui.CancelPreview();
    }
    Tip("Show roads you explicitly saved for this site.");
    beside(wRec);
    if (CaptionButton(recBtn, ImVec2(wRec, 0), ui.showRecent, kCaps, h, {recCaption.text.c_str(), recCaption.font})) {
        ui.showRecent = true;
        ui.CancelPreview();
    }
    Tip("Show roads recently cleared through S&D on this site.");
    beside(wCls);
    if (CaptionButton("Close##srcls", ImVec2(wCls, 0), false, kCaps, h)) {
        ui.open = false;
        ui.CancelPreview();
    }



    if (!data.siteKnown) {
        PanelNote("Waiting for Dirt Town to identify this site before saving or restoring roads.", full);
        return;
    }
    auto recoveryNote = [&](const l10n::Message& message, ImU32 colour = kInk) {
        const auto line = l10n::Format(message, fLabel, {});
        PanelNote(line.text.c_str(), full, colour, line.font, true);
    };
    if (ui.showRecent && data.recovery.clearAllIncomplete)
        recoveryNote(l10n::ShelfRecentIncomplete);
    if (ui.showRecent && data.recovery.problem == saved_roads::RecoveryProblem::ShelfUnreadable)
        recoveryNote(l10n::ShelfRecentReadFailed, kRed);
    if (!data.loadError.empty()) {
        recoveryNote(l10n::ShelfReadFailed, kRed);
        return;
    }
    if (ui.showRecent) {
        const auto& recovery = data.recovery;
        if (recovery.problem == saved_roads::RecoveryProblem::StakesUnreadable)
            recoveryNote(l10n::ShelfRecentVerifyFailed, kRed);
        else if (recovery.problem == saved_roads::RecoveryProblem::WriteFailed)
            recoveryNote(l10n::ShelfRecentWriteFailed, kRed);
        else if ((recovery.eligible || recovery.clearAllIncomplete) &&
                 recovery.problem == saved_roads::RecoveryProblem::None) {
            const auto line = l10n::Format(l10n::ShelfRecentKept, fLabel,
                {std::to_string(recovery.kept), std::to_string(recovery.eligible)});
            PanelNote(line.text.c_str(), full, kInk, line.font, true);
        }
    }
    if (!st.edit) {
        PanelNote("View mode: Find works now. Switch to Edit to save or restore a road.", full);
    }

    // ---- Save selected road bar (finished design snapshot, non-destructive)
    if (!ui.showRecent) {
        const float nameW = std::clamp(full * 0.42f, 140 * k, 260 * k);
        ImGui::BeginDisabled(!st.edit || !data.canSave);
        ImGui::SetNextItemWidth(nameW);
        ImGui::InputTextWithHint("##srName", l10n::Display("Road name").get(),
                                 ui.saveName, sizeof ui.saveName);
        beside(CaptionWidth("Save road"));
        if (CaptionButton("Save road##srSaveNew", ImVec2(0, 0), false, kCaps, h)) {
            MapEvent e{MapEvent::SaveRoad};
            e.name = design_names::Clean(ui.saveName);
            e.savedRoadId = 0; // 0 = new saved entry (never silently overwrites)
            st.events.push_back(std::move(e));
        }
        Tip("Save the selected road's finished geometry, banking, crown, crossfall and widths to this site's shelf.");
        if (target.id) {
            const auto desired = design_names::Clean(ui.saveName);
            if (ui.update.name != desired) ui.update = {};
            const bool armed = ui.update.Armed(target,desired,now);
            const auto label = l10n::Format(l10n::ShelfUpdateTarget,fLabel,{target.previousName});
            PanelNote(label.text.c_str(),full,kInk,label.font,true);
            ImGui::BeginDisabled(desired.empty());
            if (CaptionButton(armed ? "Confirm update##srUpdate" : "Update saved##srUpdate",
                              ImVec2(0,0),armed,kCaps,h) && ui.update.Click(target,desired,now)) {
                MapEvent e{MapEvent::SaveRoad};
                e.name = desired;
                e.savedRoadId = target.id;
                st.events.push_back(std::move(e));
            }
            ImGui::EndDisabled();
            Tip("Update the linked saved road with the current live road's finished geometry.");
        }
        ImGui::EndDisabled();
        if (!data.canSave && st.edit) {
            PanelNote("Select a road (at least 2 points) to save it to this site's shelf.", full);
        }
    } else {
        const auto line = l10n::Format(l10n::ShelfRecentLimit, fLabel, {std::to_string(saved_roads::kMaxRecent)});
        PanelNote(line.text.c_str(), full, kInk, line.font, true);
        recoveryNote(l10n::ShelfRecentClearTool);
    }

    // ---- Game stakes empty-colour picker (never lists occupied colours as replaceable)
    if (!in.independent && st.edit) {
        const auto pickLabel = l10n::Resolve(l10n::UiSavedRoadsDestColour, fLabel);
        { Font f(pickLabel.font, kSmall); ImGui::TextUnformatted(pickLabel.text); }
        beside(CaptionWidth("Auto empty"));
        const bool autoOn = ui.restoreColour < 0;
        if (CaptionButton("Auto empty##srColAuto", ImVec2(0, 0), autoOn, kCaps, h)) {
            ui.restoreColour = -1;
            ui.CancelPreview();
        }
        Tip("Pick the preferred or first empty, unlocked colour automatically.");
        bool anyFree = false;
        for (int c = 0; c < 8; ++c) {
            const unsigned bit = 1u << c;
            const bool freeCol = !(data.occupiedMask & bit) && !(data.lockedMask & bit) && (data.allowedMask & bit);
            if (!freeCol) continue;
            anyFree = true;
            char colBtn[40];
            snprintf(colBtn, sizeof colBtn, "%s##srCol%d", kColourNames[c], c);
            beside(CaptionWidth(colBtn));
            if (CaptionButton(colBtn, ImVec2(0, 0), ui.restoreColour == c, kCaps, h)) {
                ui.restoreColour = c;
                ui.CancelPreview();
            }
        }
        if (!anyFree) {
            PanelNote("No empty unlocked game colour is free. Clear or unlock a colour to restore into Game stakes.", full, kRed);
        }
    }

    if (!data.notice.empty()) {
        PanelNote(data.notice.c_str(), full, kInk, fLabel, true);
    }

    // ---- Entry list
    const auto& list = ui.showRecent ? data.recent : data.saved;
    if (list.empty()) {
        PanelNote(ui.showRecent ? "No recently cleared roads recorded for this site."
                                : "No saved roads on this site yet. Select a road in Edit mode and choose Save road.",
                  full);
        return;
    }

    BeginSlip("##savedRoadsList", std::floor(4.8f * 56 * k));
    const float rw = ImGui::GetContentRegionAvail().x;
    for (size_t i = 0; i < list.size(); ++i) {
        const auto& row = list[i];
        ImGui::PushID(static_cast<int>(i));
        const bool previewing = ui.preview.active && ui.preview.entryId == row.id && ui.preview.fromRecent == row.recent;
        const bool wrongSite = row.live.status == saved_roads::LiveStatus::WrongSite;
        const bool isExact = row.live.status == saved_roads::LiveStatus::Exact;
        const bool isModified = row.live.status == saved_roads::LiveStatus::Modified;

        // Line 1: Name, date, and live status badge
        {
            Font f(fMonoBold, kSmall);
            ImGui::TextWrapped("%s", row.name.c_str());
            const std::string dt = SavedRoadDateText(row.savedAt);
            if (!dt.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kMuted));
                ImGui::TextUnformatted(dt.c_str());
                ImGui::PopStyleColor();
            }
            ImU32 badgeCol = kMuted;
            l10n::Line badge{"", fMonoBold};
            if (wrongSite) {
                badgeCol = kRed;
                auto c = l10n::Caption("Other site", fMonoBold);
                badge = {c.text, c.font};
            } else if (isExact) {
                badgeCol = IM_COL32(40, 120, 50, 255);
                badge = l10n::Format(l10n::UiSavedRoadLiveBadge, fMonoBold, {row.live.label});
            } else if (isModified) {
                badgeCol = IM_COL32(170, 105, 15, 255);
                badge = l10n::Format(l10n::UiSavedRoadChangedBadge, fMonoBold, {row.live.label});
            } else {
                auto c = l10n::Caption(row.recent ? "Cleared" : "Not in project", fMonoBold);
                badge = {c.text, c.font};
            }
            Font bf(badge.font, kSmall);
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(badgeCol));
            ImGui::TextUnformatted(badge.text.c_str());
            ImGui::PopStyleColor();
        }

        // Line 2: Compact geometry summary + optional inactive-source hint
        const std::string specs = SavedRoadSpecsText(row);
        PanelNote(specs.c_str(), rw, kMuted, fLabel, true);
        if (row.recent) {
            const auto origin = row.originSave.empty()
                ? l10n::Format(l10n::ShelfRecentSourceUnknown, fLabel, {})
                : l10n::Format(l10n::ShelfRecentSource, fLabel, {row.originSave});
            PanelNote(origin.text.c_str(), rw, kMuted, origin.font, true);
        }
        if (!row.otherSourceHint.empty()) {
            PanelNote(row.otherSourceHint.c_str(), rw, kMuted, fLabel, true);
        }

        // Line 3: Actions (Find if live; Preview/Confirm Restore if missing or explicit copy)
        if (isExact || isModified) {
            if (CaptionButton("Find##srFind", ImVec2(0, 0), false, kCaps, h)) {
                MapEvent e{MapEvent::FindSavedRoad};
                e.savedRoadId = row.id;
                e.area = row.live.area;
                e.elementId = row.live.elementId;
                st.events.push_back(std::move(e));
            }
            Tip("Unhide, select and zoom to this live road without creating a duplicate.");
            beside(CaptionWidth("Confirm restore"));
        }

        if (!isExact && !wrongSite) {
            ImGui::BeginDisabled(!st.edit || !data.canRestore);
            const char* restoreLabel = previewing && ui.preview.ok
                ? "Confirm restore##srConfirm"
                : (isModified ? "Restore copy##srPrev" : "Restore##srPrev");
            if (CaptionButton(restoreLabel, ImVec2(0, 0), previewing && ui.preview.ok, kCaps, h)) {
                if (previewing && ui.preview.ok) {
                    MapEvent e{MapEvent::RestoreSavedRoad};
                    e.savedRoadId = row.id;
                    e.area = ui.preview.destinationColour;
                    e.savedRoadRecent = row.recent;
                    e.nativeBake = !in.independent;
                    e.savedRoadCopy = isModified; // allowDuplicate = true when restoring alongside modified live road
                    st.events.push_back(std::move(e));
                } else {
                    MapEvent e{MapEvent::PreviewSavedRoad};
                    e.savedRoadId = row.id;
                    e.area = in.independent ? -1 : ui.restoreColour;
                    e.savedRoadRecent = row.recent;
                    e.nativeBake = !in.independent;
                    e.savedRoadCopy = isModified;
                    st.events.push_back(std::move(e));
                }
            }
            ImGui::EndDisabled();
            Tip(in.independent
                    ? "Preview restoring this single road into a new free S&D slot (one Undo removes it)."
                    : "Preview restoring this single road into an empty, unlocked Game stakes colour (existing colours stay untouched).");
            if (previewing) {
                beside(CaptionWidth("Cancel"));
                if (CaptionButton("Cancel##srCancelPrev", ImVec2(0, 0), false, kCaps, h)) {
                    ui.CancelPreview();
                }
            }
            beside(CaptionWidth("Confirm restore"));
        }

        if (row.recent) {
            ImGui::BeginDisabled(!st.edit || !data.canRestore);
            if (CaptionButton("Save##srPromote", ImVec2(0, 0), false, kCaps, h)) {
                MapEvent e{MapEvent::SaveRoad};
                e.savedRoadId = row.id;
                e.savedRoadRecent = true; // promote from Recently cleared to Saved
                st.events.push_back(std::move(e));
            }
            ImGui::EndDisabled();
            Tip("Move this cleared road to the permanent Saved roads list.");
            beside(CaptionWidth("Confirm restore"));
        }

        ImGui::BeginDisabled(!st.edit || !data.canRestore);
        // Two-click delete guard
        const bool armDel = ui.removeArmId == row.id && ui.removeArmRecent == row.recent && now <= ui.removeArmUntil;
        if (CaptionButton(armDel ? "Sure? remove##srDel" : "Remove##srDel", ImVec2(0, 0), armDel, kCaps, h)) {
            if (armDel) {
                MapEvent e{MapEvent::DeleteSavedRoad};
                e.savedRoadId = row.id;
                e.savedRoadRecent = row.recent;
                st.events.push_back(std::move(e));
                ui.removeArmId = 0;
                if (previewing) ui.CancelPreview();
            } else {
                ui.removeArmId = row.id;
                ui.removeArmRecent = row.recent;
                ui.removeArmUntil = now + 4.0;
            }
        }
        ImGui::EndDisabled();
        Tip("Remove this entry from the site shelf. Live roads in your project are not affected.");

        // Inline restore preview & lossy conversion notes
        if (previewing) {
            if (!ui.preview.ok && !ui.preview.error.empty()) {
                PanelNote(ui.preview.error.c_str(), rw, kRed, fLabel, true);
            } else if (ui.preview.ok) {
                PanelNote(ui.preview.summary.c_str(), rw, kInk, fLabel, true);
                if (row.recent && row.source == saved_roads::SourceKind::Project) {
                    const auto stage = l10n::Format(ui.preview.toProject ? l10n::ShelfRecentFinished
                                                                        : l10n::ShelfRecentFinishedStakes, fLabel, {});
                    PanelNote(stage.text.c_str(), rw, kMuted, stage.font, true);
                }
                for (const auto& note : ui.preview.notes) {
                    const std::string line = "- " + note;
                    PanelNote(line.c_str(), rw, kMuted, fLabel, true);
                }
            }
        }

        if (i + 1 < list.size()) Rule();
        ImGui::PopID();
    }
    EndSlip();
}

} // namespace mapview
