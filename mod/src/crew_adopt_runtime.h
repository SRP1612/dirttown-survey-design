// crew_adopt_runtime.h - the host's "Copy to my project" for one element a guest shares. The guest's project is only read.
#pragma once
#include "crew_adopt.h"
namespace crewpoints {

// What the host was shown when they opened the prompt. Confirming anything else is refused.
struct Adoption {
    uint64_t peer, connection, permission;
    crew::Wire::Bytes source;
    uint32_t element;
    int area;
    std::string path; // the host's project
};
static std::optional<Adoption> adoption;

static bool CanAdopt() {
    return g_independent && g_projectLoaded && Player()==0 && !SoloSession() && RoleMatches() && siteNow && siteNow==SiteDigest();
}
// nullptr when the host may ask to copy this element. Locks never reach this PC, so this cannot report them.
static const char* AdoptBlock(int area) {
    const auto* p = PeerOf(area);
    if (!CanAdopt() || !p || p->data.player<=0) return l10n::UiCrewAdoptStale.text[0];
    return Editable(*p) ? nullptr : l10n::UiCrewAdoptGrant.text[0];
}
static void EndAdoption() { adoption.reset(); g_map.adoptElement=0; }

// The same connection, consent and received snapshot as in the prompt, still on the same host project.
static const Peer* AdoptionSource(const Adoption& a) {
    if (!CanAdopt() || a.path!=g_projectPath) return nullptr;
    const auto* p = PeerOf(a.area);
    if (!p || p->data.player<=0 || p->id!=a.peer || p->connection!=a.connection || p->bytes!=a.source) return nullptr;
    const auto* w = EditPeer(*p);
    return w && w->Permission()==a.permission ? p : nullptr;
}
static bool CopyShared(const Peer& p, uint32_t element, independent::Project& out) {
    using crew::Adopt;
    const int slot = independent::FirstFreeSlot(g_editor.project);
    const auto r = slot<0 || slot>=crew::kSlotSpan ? Adopt::Invalid :
        crew::CopyElement(p.data,element%crew::kIdSpan,slot,ProjectSettings(),stake::g_padMaxEdge,out);
    if (r==Adopt::Ok) return true;
    const auto& why = r==Adopt::Locked ? l10n::UiCrewAdoptLocked : r==Adopt::Joined ? l10n::UiCrewAdoptJoined :
        r==Adopt::Settings ? l10n::UiCrewAdoptSettings : r==Adopt::PadLimit ? l10n::UiCrewAdoptPadLimit :
        r==Adopt::Gone ? l10n::UiCrewAdoptStale : l10n::UiCrewAdoptFailed;
    Say("%s",why.text[0]);
    return false;
}
static void PreviewAdoption(const mapview::MapEvent& e) {
    EndAdoption();
    if (const char* why = AdoptBlock(e.area)) { Say("%s",why); return; }
    const auto* p = PeerOf(e.area);
    const auto* f = independent::Group(view,e.area);
    if (!f || f->elementId!=e.elementId || int(e.elementId/crew::kIdSpan)!=p->data.player+1) {
        Say("%s",l10n::UiCrewAdoptStale.text[0]);
        return;
    }
    independent::Project one;
    if (!CopyShared(*p,e.elementId,one)) return;
    const auto* w = EditPeer(*p);
    adoption = Adoption{p->id,p->connection,w->Permission(),p->bytes,e.elementId,e.area,g_projectPath};
    g_map.adoptElement = e.elementId;
}
// Once per map frame, so a withdrawn prompt leaves the menu before it can be confirmed.
static void CheckAdoption() {
    if (!adoption) { g_map.adoptElement=0; return; }
    if (!g_map.adoptElement) { adoption.reset(); return; } // cancelled, or the menu was closed
    if (AdoptionSource(*adoption)) return;
    EndAdoption();
    Say("%s",l10n::UiCrewAdoptStale.text[0]);
}
static bool ConfirmAdoption(const mapview::MapEvent& e) {
    const auto plan = std::exchange(adoption,std::nullopt);
    g_map.adoptElement = 0;
    const bool ready = plan && plan->element==e.elementId && plan->area==e.area && AdoptionSource(*plan);
    if (ready && !PrepareProjectMutation()) return false; // says why
    const auto* p = ready ? AdoptionSource(*plan) : nullptr;
    if (!p) { Say("%s",l10n::UiCrewAdoptStale.text[0]); return false; }
    independent::Project one;
    if (!CopyShared(*p,plan->element,one)) return false;
    mapview::MapEvent add{mapview::MapEvent::AdoptElement}; // names no shared element, so it can only change my project
    add.value = independent::Encode(one);
    if (!ProjectEdit(add)) return false;
    Say("%s",l10n::UiCrewAdoptDone.text[0]);
    return true;
}
} // namespace crewpoints
