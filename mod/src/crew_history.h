// crew_history.h - this player's accepted edits to other players' projects, in the
// order they were made. Holds identities only. The owner decides whether a step can
// still be reversed. No geometry, files or network here. Tests: crew_points_test.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace crew {
class History {
public:
    struct Entry {
        uint64_t connection = 0, operation = 0; // the exact join and the request that made the edit
        uint64_t at = 0;                        // place among this PC's own steps (independent::HistoryStamp)
        uint64_t version = 0;                   // owner revision that first included the latest answer
        uint64_t request = 0, asked = 0;        // unanswered request and its place
    };
    enum class Change { None, Edited, EditDeclined, Undone, Redone, Refused };
    struct Result { Change change = Change::None; uint64_t operation = 0, at = 0; };
    std::vector<Entry> undo, redo; // newest last

    // answers: the owner confirms edits. Earlier betas only report refusals.
    void Sent(uint64_t connection, uint64_t token, uint64_t at, bool answers) {
        Put(undo,{connection,token,at,0,answers ? token : 0,at});
        lastEdit = std::max(lastEdit,at);
    }
    // A new edit to my own project ends Redo here too. Requests in flight still need their answer.
    void NewEdit(uint64_t at) {
        lastEdit = std::max(lastEdit,at);
        std::erase_if(redo,[](const Entry& e) { return !e.request; });
    }
    void Ask(bool forward, uint64_t token, uint64_t at) {
        auto& e = (forward ? redo : undo).back();
        e.request = token;
        e.asked = at;
    }
    // A closed connection can never answer. Keep its entry, so Undo explains
    // what happened instead of skipping to an older step.
    template<class Live> bool Waiting(Live live) {
        bool waiting = false;
        for (auto* steps : {&undo,&redo}) for (auto& e : *steps) if (e.request) {
            if (live(e.connection)) waiting = true;
            else e.request = 0;
        }
        return waiting;
    }
    Result Settle(uint64_t connection, uint64_t token, bool accepted, uint64_t version) {
        for (bool forward : {false,true}) {
            auto& steps = forward ? redo : undo;
            const auto i = std::find_if(steps.begin(),steps.end(),[&](const Entry& e) {
                return e.connection == connection && (e.request == token || (!forward && e.operation == token));
            });
            if (i == steps.end()) continue;
            auto e = *i;
            if (token == e.operation) {
                if (!accepted) { steps.erase(i); return {Change::EditDeclined,e.operation,e.at}; }
                if (!e.request) return {};
                i->request = 0;
                i->version = version;
                std::erase_if(redo,[&](const Entry& r) { return !r.request && r.at < e.at; });
                return {Change::Edited,e.operation,e.at};
            }
            // Something newer replaced the branch this step was waiting to rejoin.
            const bool replaced = e.asked < lastEdit;
            if (!accepted) {
                i->request = 0;
                if (forward && replaced) steps.erase(i);
                return {Change::Refused,e.operation,e.at};
            }
            steps.erase(i);
            e.at = e.asked;
            e.request = 0;
            e.version = version;
            if (forward) Put(undo,e);
            else if (!replaced) Put(redo,e);
            return {forward ? Change::Redone : Change::Undone,e.operation,e.at};
        }
        return {};
    }
private:
    uint64_t lastEdit = 0;
    static void Put(std::vector<Entry>& steps, Entry e) {
        const auto at = std::upper_bound(steps.begin(),steps.end(),e.at,
            [](uint64_t v, const Entry& x) { return v < x.at; });
        steps.insert(at,e);
    }
};
} // namespace crew
