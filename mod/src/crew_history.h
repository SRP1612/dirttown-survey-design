// crew_history.h - this player's edits to other players' projects, in the order they
// were made. Holds identities only. The owner decides whether a step can still be
// reversed. No geometry, files or network here. Tests: crew_points_test.cpp.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace crew {
class History {
public:
    // How long an owner may take to answer. Matches the connection's own timeout.
    static constexpr uint64_t kWait = 10000;
    // Steps without an answer may sit outside the undo limit, so they have their own, per connection.
    static constexpr size_t kOpen = 32;
    struct Entry {
        uint64_t connection = 0, operation = 0; // the exact join and the request that made the edit
        uint64_t at = 0;                        // place among this PC's own steps (independent::HistoryStamp)
        uint64_t version = 0;                   // owner revision that first included the latest answer
        uint64_t request = 0, asked = 0;        // unanswered request and its place
        uint64_t since = 0;                     // clock time of the latest request
        bool unsure = false;                    // nothing shows yet that the owner kept this edit
        bool silent = false;                    // an earlier beta, which only reports refusals
        bool over = false;                      // past the undo limit, kept only until its answer
        bool late = false;                      // the wait ended without an answer, which may still come
        bool Edit() const { return request == operation; } // the unanswered request is the edit itself
    };
    enum class Change { None, Edited, EditDeclined, Undone, Redone, Refused, SkippedApplied };
    struct Result { Change change = Change::None; uint64_t operation = 0, at = 0; };
    std::vector<Entry> undo, redo; // newest last

    // answers: the owner confirms edits. Earlier betas only report refusals.
    // Until then the edit ends no Redo and displaces no other step.
    void Sent(uint64_t connection, uint64_t token, uint64_t at, bool answers, uint64_t now) {
        Put(undo,{connection,token,at,0,answers ? token : 0,at,now,true,!answers});
    }
    // Send nothing more to an owner who leaves this many steps open. Silence must not fill memory.
    bool Full(uint64_t connection) const {
        size_t open = 0;
        for (const auto* steps : {&undo,&redo}) for (const auto& e : *steps)
            open += e.connection == connection && e.request;
        return open >= kOpen;
    }
    // A new edit to my own project ends Redo here too. Requests in flight still need their answer.
    void NewEdit(uint64_t at) {
        lastEdit = std::max(lastEdit,at);
        std::erase_if(redo,[](const Entry& e) { return !e.request; });
    }
    void Ask(bool forward, uint64_t token, uint64_t at, uint64_t now) {
        auto& e = (forward ? redo : undo).back();
        e.request = token;
        e.asked = at;
        e.since = now;
        e.late = false;
    }
    // Ends waits. A closed connection can never answer. A live one gets a fixed time, after
    // which its step stays put, marked late, and a reply can still settle it. Nothing is sent
    // again.
    struct Expired { bool late = false, kept = false; }; // what just changed
    template<class Live> Expired Expire(Live live, uint64_t now) {
        Expired expired;
        for (auto* steps : {&undo,&redo}) for (auto& e : *steps) {
            const bool over = now >= e.since && now-e.since >= kWait;
            if (e.silent && e.unsure && over) { e.unsure = false; expired.kept = true; } // no refusal came
            if (!e.request) continue;
            if (!live(e.connection)) { e.request = 0; e.late = false; }
            else if (over && !e.late) e.late = expired.late = true;
        }
        std::erase_if(skipped,[&](const Entry& e) { return !live(e.connection); });
        for (auto* steps : {&undo,&redo}) std::erase_if(*steps,[](const Entry& e) { return e.over && !e.request; });
        // Edits a closed connection never confirmed take no room either. Keep only the newest.
        const auto lost = [](const Entry& e) { return e.unsure && !e.silent && !e.request; };
        for (auto n = size_t(std::count_if(undo.begin(),undo.end(),lost)); n > kOpen; --n)
            undo.erase(std::find_if(undo.begin(),undo.end(),lost));
        return expired;
    }
    bool Waiting() const {
        for (const auto* steps : {&undo,&redo}) for (const auto& e : *steps) if (e.request && !e.late) return true;
        return false;
    }
    // The newest late step that may belong before the next one in this direction. Passing it
    // would reverse or restore an older step without saying so. next is that step's place, 0 if none.
    const Entry* Unanswered(bool forward, uint64_t next) const {
        const Entry* found = nullptr;
        uint64_t newest = 0;
        for (const auto* steps : {&undo,&redo}) for (const auto& e : *steps) if (e.late) {
            const auto place = e.Edit() ? e.at : e.asked;
            // An edit can only end Redo, and a newer edit already ended this step's own branch.
            if (forward && (e.Edit() ? !next : place < lastEdit)) continue;
            if (place >= next && place >= newest) { found = &e; newest = place; }
        }
        return found;
    }
    // The player gave up on a late step. Remember its request only to report a later answer.
    void Skip(uint64_t operation) {
        for (auto* steps : {&undo,&redo}) {
            const auto i = std::find_if(steps->begin(),steps->end(),[&](const Entry& e) { return e.late && e.operation == operation; });
            if (i == steps->end()) continue;
            if (skipped.size() >= kOpen) skipped.erase(skipped.begin());
            skipped.push_back(*i);
            steps->erase(i);
            return;
        }
    }
    Result Settle(uint64_t connection, uint64_t token, bool accepted, uint64_t version) {
        if (const auto i = std::find_if(skipped.begin(),skipped.end(),[&](const Entry& e) {
                return e.connection == connection && e.request == token; }); i != skipped.end()) {
            const Result r{accepted ? Change::SkippedApplied : Change::None,i->operation,i->at};
            skipped.erase(i);
            return r;
        }
        for (bool forward : {false,true}) {
            auto& steps = forward ? redo : undo;
            const auto i = std::find_if(steps.begin(),steps.end(),[&](const Entry& e) {
                return e.connection == connection && (e.request == token || (!forward && e.operation == token));
            });
            if (i == steps.end()) continue;
            auto e = *i;
            if (token == e.operation) {
                // A repeated answer about the edit says nothing about a later Undo of it.
                if (e.request ? !e.Edit() : !e.silent) return {};
                if (!accepted) { steps.erase(i); return {Change::EditDeclined,e.operation,e.at}; }
                if (!e.request) return {};
                i->request = 0;
                i->late = i->unsure = false;
                i->version = version;
                // Only now does it end Redo, for steps undone before it was made.
                lastEdit = std::max(lastEdit,e.at);
                std::erase_if(redo,[&](const Entry& r) { return !r.request && r.at < e.at; });
                return {Change::Edited,e.operation,e.at};
            }
            // Something newer replaced the branch this step was waiting to rejoin.
            const bool replaced = e.asked < lastEdit;
            if (!accepted) {
                i->request = 0;
                i->late = false;
                if (e.over || (forward && replaced)) steps.erase(i);
                return {Change::Refused,e.operation,e.at};
            }
            steps.erase(i);
            e.at = e.asked;
            e.request = 0;
            e.late = e.unsure = e.over = false;
            e.version = version;
            if (forward) Put(undo,e);
            else if (!replaced) Put(redo,e);
            return {forward ? Change::Redone : Change::Undone,e.operation,e.at};
        }
        return {};
    }
    // One limit covers my own steps and these, oldest first. An edit the owner has not
    // confirmed takes no room, so its refusal cannot cost an older step. A confirmed step
    // in flight takes room but stays until its answer, which then drops it if it was over.
    template<class Own> static void Trim(std::vector<Entry>& sent, Own& own, size_t cap) {
        size_t count = own.size()+size_t(std::count_if(sent.begin(),sent.end(),[](const Entry& e) { return !e.unsure; }));
        for (auto& e : sent) e.over = false;
        for (size_t i = 0; count > cap;) {
            if (!own.empty() && (i == sent.size() || own.front().at < sent[i].at)) own.erase(own.begin());
            else if (i == sent.size()) break;
            else {
                const auto e = sent[i];
                if (e.request || (e.silent && e.unsure)) sent[i++].over = !e.unsure; // its answer is still due
                else sent.erase(sent.begin()+std::ptrdiff_t(i));
                if (e.unsure) continue;
            }
            --count;
        }
    }
private:
    uint64_t lastEdit = 0;
    std::vector<Entry> skipped;
    static void Put(std::vector<Entry>& steps, Entry e) {
        const auto at = std::upper_bound(steps.begin(),steps.end(),e.at,
            [](uint64_t v, const Entry& x) { return v < x.at; });
        steps.insert(at,e);
    }
};
} // namespace crew
