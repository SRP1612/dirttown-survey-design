// Included only by the development build, after design_sync_runtime.h.
// Observe the same frame as S&D without assigning a multiplayer role, changing
// the active design, applying permissions or touching the Steam transport.
#pragma once
#include "crew_lab.h"
#include "crew_lab_ui.h"

namespace crewlab {
struct Mirror {
    Lab lab;
    Vanilla vanilla;
    Controls controls;
    Host host;
    std::string site, save, ownersFile;
    design_sync::Layout layout;
    coop::Stamp published;
    coop::Bytes design, survey;
    uint64_t raw = 0, revision = 0, rejectedGeometry = 0;
    bool observed = false;

    void ReadSavedRules() {
        // The normal Group owners loader may create a directory or seed a
        // legacy file. Read only the selected save, once, with no migration.
        if (site.empty() || site == "site") return;
        ownersFile = SaveFile("_owners.txt");
        if (save.empty() || !Exists(ownersFile)) return;
        std::string text;
        owners::Table table;
        if (mpown::ReadText(ownersFile, &text) && text.size() < 65536 && owners::Parse(text, &table)) {
            host.rules = table;
            host.rulesSource = "Saved rules";
        } else host.rulesSource = "Unreadable rules, lab defaults";
    }

    void Withdraw(const char* reason) {
        design.reset();
        survey.reset();
        host.design = {};
        host.status = reason;
    }

    void Publish() {
        const bool live = std::exchange(observed, false);
        if (!live || !g_live || !g_fromSticks || ZeroTrial() || g_independent ||
            site.empty() || site == "site" || !layout.signature || !g_projSig ||
            g_pruneAt || g_importBusy || g_clearBusy) {
            rejectedGeometry = 0;
            Withdraw("Waiting for live Game stakes");
            return;
        }
        const auto stamp = coop::Inputs(layout.signature);
        if (stamp == published && (rejectedGeometry == g_projSig ||
                                  (design && host.design.geometry == g_projSig))) return;
        auto snap = coop::Current(layout);
        snap.site = design_sync::Digest(site);
        snap.code = "00000000"; // Local only. Never exported as a real session.
        snap.revision = revision + 1;
        // Bound synchronous hashing and copying. Keep an unchanged grid cached
        // through road edits, just as the automatic multiplayer publisher does.
        const bool large = stamp.hasSurvey && g_eg.Result().y.size() > 256 * 1024;
        if (large || !stamp.hasSurvey || stamp.groundRev != published.groundRev)
            survey.reset();
        if (survey) snap.ground = host.design.ground;
        else if (stamp.hasSurvey && !large) {
            snap.ground = design_sync::GroundId(g_eg.Result());
            if (snap.ground) {
                auto bytes = design_sync::Attachment(snap, &g_eg.Result());
                if (bytes.empty() || bytes.size() > 2 * 1024 * 1024) snap.ground = 0;
                else survey = std::make_shared<const std::string>(std::move(bytes));
            }
        }
        auto bytes = design_sync::Encode(snap);
        design_sync::Snapshot check;
        if (!design_sync::Decode(bytes, check) || !check.view.Matches(layout)) {
            published = stamp;
            rejectedGeometry = g_projSig;
            Withdraw("Unsupported design");
            return;
        }
        design = std::make_shared<const std::string>(std::move(bytes));
        published = stamp;
        rejectedGeometry = 0;
        revision = snap.revision;
        host.design = DescribeDesign(snap);
        host.status = survey ? "Design + original survey" :
            large ? "Design only (survey exceeds 262,144 cells)" : "Design only (no usable survey)";
    }
};
static Mirror mirror;

static void Observe(const std::vector<stake::Stick> (&groups)[8], unsigned roads, uint64_t hash) {
    if (mirror.raw != hash || !mirror.layout.signature) {
        mirror.raw = hash;
        mirror.layout = design_sync::Identify(groups, roads);
    }
    mirror.observed = true;
}

static void Close() {
    if (!open) return;
    open = false;
    mirror = {};
}

static void Advance(bool gui, bool toggle, uint64_t now) {
    if (!open && !toggle) return;
    if (!gui || !SoloSession() || coop::Active() || coop::viewing ||
        (open && (toggle || mirror.site != g_atSite || mirror.save != g_atSave))) {
        Close();
        return;
    }
    if (!open) {
        open = true;
        mirror.site = g_atSite;
        mirror.save = g_atSave;
        mirror.ReadSavedRules();
    }
    mirror.Publish();
    auto& v = mirror.vanilla;
    if (v.active) {
        if (v.copyRoad) {
            v.copyRoad = false;
            size_t i = 0;
            while (i < g_bank.size() && g_bank[i].el.empty()) ++i;
            if (mirror.design && i < g_bank.size() && i < g_align.size()) {
                unsigned occupied = g_lockedColours;
                for (int a = 0; a < 8; ++a)
                    if (!mirror.layout.ids[a].empty()) occupied |= 1u << a;
                v.Load(g_bank[i], g_roadWidth, "Frozen copy / " + g_align[i].name, occupied);
            } else
                v.message = "No road copied. Enable Road curves on a live Game stakes road.";
        }
        v.Tick(now);
    }
    if (!mirror.ownersFile.empty() && mpown::g_open && mpown::g_site == g_site &&
        !mpown::g_online && mpown::g_file == mirror.ownersFile && mpown::g_err.empty()) {
        mirror.host.rules = mpown::g_table;
        mirror.host.rulesSource = "Group owners";
    }
    const auto& controls = mirror.controls;
    mirror.lab.Tick(now, controls, mirror.design, mirror.survey,
                    controls.overrideRules ? controls.rules : mirror.host.rules);
}

static void Frame(bool gui, bool toggle, uint64_t now) {
    if (!gui || toggle) Advance(gui, toggle, now);
    if (!open) return;
    bool visible = true;
    Draw(visible, mirror.controls, mirror.host, mirror.lab.guests, mirror.vanilla);
    if (!visible) Close();
}
}
