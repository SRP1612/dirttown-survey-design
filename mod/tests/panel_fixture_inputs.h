// Only reviewed_tracking_integration.cpp and playtest_integration.cpp opt in.
#pragma once
#if !defined(SD_PANEL_FIXTURE) || !defined(SD_N1_TEST_INPUTS) || defined(_WINDLL) || defined(SURVEY_STANDALONE)
#error "The synthetic provider belongs to two standalone test programs only"
#endif
#include "public_fixture.h"
#include <atomic>
namespace staging5::fixture {
inline Context observed{};
inline bool scanned=true;
struct SiteRead { int online, player; bool readable=true; };
inline SiteRead siteRead{-1,-1,false};
inline void Site(int online,int slot) { siteRead={online,slot}; }
inline std::atomic<Role> published{Role::Unknown};
// Return both the mock publication and the simulated game fields to the
// enclosing case, including on an early REQUIRE return.
struct ScopedInputs {
    ::fixture::Profile profile;
    Context previous = observed;
    bool scan = scanned;
    SiteRead previousSite=siteRead;
    Role role = published;
    ~ScopedInputs() {
        observed = previous;
        scanned = scan;
        siteRead=previousSite;
        published = role;
    }
};
inline Context Observation() { return observed; }
// Deterministic interruptions in synchronous test calls only.
inline std::function<void()> beforeWorkerRole;
inline Role WorkerRole() {
    if (beforeWorkerRole) beforeWorkerRole();
    return published;
}
inline Session Evidence(uintptr_t address) {
    Session s{};
    s.site=address;
    s.tickSite=dtg::tickSite;
    s.confirmed=observed.Loaded() && observed.site==address;
    s.scanned=scanned;
    if (!ml || ml->version<5 || !ml->Session) return s;
    s.sdkOnline=ml->Session(&s.sdkPlayer);
    s.sdkRead=true;
    // Independent mock site input. Never infer it from Session().
    s.online=siteRead.online; s.player=siteRead.player;
    s.onlineRead=s.playerRead=siteRead.readable;
    return s;
}
inline int Solo(int* p) { if (p) *p=0; return 0; }
inline int Host(int* p) { if (p) *p=0; return 1; }
inline int GuestTwo(int* p) { if (p) *p=2; return 1; }
inline void PublishMockRole() {
    published=dtg::Authority(observed.site);
}
inline void PublishMockRole(int online,int slot) {
    Site(online,slot);
    PublishMockRole();
}
inline void Load(uintptr_t address, uintptr_t object, int online, int slot) {
    Site(online,slot);
    static uint64_t generation=0;
    observed={address,object,++generation,"mock-map","mock-directory/slot.save"};
    dtg::bound=observed;
    dtg::tickSite=address;
    dtg::capabilities.session=true;
    dtg::capabilities.stakeWrite=true;
    dtg::capabilities.share=true;
    PublishMockRole();
}
}
