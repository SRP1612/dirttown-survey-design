// Controller connections with simulated devices. No hardware, focus or window is used.
#include "../src/controller_input.h"
#include <cassert>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>
using namespace controller;

struct Pad {
    bool plugged = true, foreground = true, drop = false, unreadable = false;
    Buttons down;
    int opened = 0, binds = 0, acquires = 0, releases = 0, live = 0;
};
static std::map<std::string,Pad> pads;
static std::mutex gate;
static std::condition_variable opened;
static bool blocked = false;
static std::atomic<int> searches = 0;
static std::atomic<bool> fail = false;
static std::atomic<std::thread::id> searcher;

struct Fake : Source {
    Pad& pad;
    bool acquired = false;
    explicit Fake(Pad& p) : pad(p) { ++pad.opened; ++pad.live; }
    ~Fake() override { --pad.live; }
    HRESULT Bind(HWND) override { assert(!acquired); ++pad.binds; return S_OK; }
    HRESULT Acquire() override {
        if (!pad.plugged) return DIERR_UNPLUGGED;
        if (!pad.foreground) return DIERR_OTHERAPPHASPRIO;
        ++pad.acquires; acquired = true;
        return S_OK;
    }
    void Release() override { ++pad.releases; acquired = false; }
    HRESULT Read(Buttons* down) override {
        assert(acquired);
        if (pad.drop || pad.unreadable || !pad.plugged) { pad.drop = false; return DIERR_INPUTLOST; }
        *down = pad.down;
        return S_OK;
    }
};
static std::vector<Found> Find(const Known& known) {
    searcher = std::this_thread::get_id();
    std::unique_lock lock(gate);
    opened.wait(lock,[]{ return !blocked; });
    std::vector<Found> found;
    if (!fail) for (auto& [id,p] : pads)
        if (p.plugged && !known.contains(id)) found.push_back({id,L"Stick",std::make_unique<Fake>(p)});
    ++searches;
    if (fail) throw std::runtime_error("search failed");
    return found;
}
static void Block(bool on) { { std::lock_guard lock(gate); blocked = on; } opened.notify_all(); }
template<class T> static void Until(T done) {
    for (int i=0; i<2000 && !done(); ++i) Sleep(1);
    assert(done());
}

int main() {
    const std::string left = "00112233445566778899AABBCCDDEEFF", right = "00112233445566778899AABBCCDDEE00";
    const HWND game = reinterpret_cast<HWND>(1), dialog = reinterpret_cast<HWND>(2);
    auto& stick = pads[left];
    const Buttons none, fire = Buttons{}.set(3);
    {
        Input input(Find);
        auto frame = [&](HWND w = reinterpret_cast<HWND>(1)) { input.Frame(w,false,false); };
        frame();
        assert(!input.Open() && searches==0);  // nothing assigned, so nothing is opened
        assert(input.bindings.Assign("follow curves",Button{left,3}.Encode()).empty());

        // A slow search never holds up the frame thread.
        Block(true);
        for (int i=0; i<50; ++i) frame();
        assert(input.Open() && input.Count()==0 && !input.Active("follow curves"));
        stick.down = fire;  // held while connecting
        Block(false);
        Until([&]{ frame(); return input.Count()==1; });
        assert(searches==1 && searcher.load()!=std::this_thread::get_id());
        assert(!input.Active("follow curves") && !input.Active("follow curves",true));
        stick.down = none; frame();
        stick.down = fire; frame();
        assert(input.Active("follow curves") && input.Active("follow curves",true));
        {   // A file that gives this button to a second action never starts both.
            const auto saved = input.bindings;
            input.bindings.Load(saved.Encode() + "nearest stake=" + Button{left,3}.Encode(),[](const auto&) { return true; });
            assert(input.bindings.For("nearest stake").size()==1);
            assert(input.Active("follow curves") && !input.Active("nearest stake") && !input.Active("nearest stake",true));
            input.bindings.Clear("follow curves",Button{left,3});
            assert(input.Active("nearest stake"));
            input.bindings = saved;
        }
        frame();
        assert(!input.Active("follow curves") && input.Active("follow curves",true));

        // Focus changes keep the device, never search, and require a release first.
        for (int i=0; i<20; ++i) {
            input.Frame(nullptr,false,false);
            assert(!input.Active("follow curves",true) && !input.LostHold() && input.Count()==1);
            frame();
            assert(!input.Active("follow curves") && !input.Active("follow curves",true));
        }
        assert(searches==1 && stick.opened==1 && stick.acquires==21 && stick.releases==20);
        frame(dialog);  // another window of the game
        assert(stick.binds==22 && stick.opened==1 && searches==1);
        frame();

        // Windows can report the new window before the device may be used.
        input.Frame(nullptr,false,false);
        stick.foreground = false; stick.down = none;
        for (int i=0; i<5; ++i) frame();
        assert(input.Count()==1 && searches==1);
        stick.foreground = true; frame();
        stick.down = fire; frame();
        assert(input.Active("follow curves"));

        // A brief drop loses the hold, then resumes on the same connection.
        stick.drop = true; frame();
        assert(input.LostHold() && input.Count()==1 && !input.Active("follow curves",true));
        frame();
        assert(!input.LostHold() && !input.Active("follow curves",true) && stick.opened==1);
        stick.down = none; frame();
        stick.down = fire; frame();
        assert(input.Active("follow curves",true));

        // An unplugged stick is dropped, then found again after it returns.
        stick.plugged = false; frame();
        assert(input.LostHold());
        frame();
        assert(input.Count()==0 && input.Name({left,3})==L"Disconnected" && stick.live==0);
        frame();
        Until([]{ return searches==2; });
        stick.plugged = true; stick.down = none;
        input.Frame(nullptr,false,false);  // returning to the game searches at once
        Until([&]{ frame(); return input.Count()==1; });
        assert(stick.opened==2 && input.Name({left,3})==L"Stick");

        // Connected but unreadable: give up instead of reconnecting every frame.
        stick.unreadable = true; frame(); frame();
        assert(input.Count()==0);
        stick.unreadable = false;
        input.Frame(nullptr,false,false);
        Until([&]{ frame(); return input.Count()==1; });

        // The key editor finds a stick with no assignment and captures its button.
        pads[right];
        Until([&]{ input.Frame(game,true,true); return input.Count()==2; });
        assert(stick.live==1);  // the open one is not opened twice
        input.Frame(game,true,true);
        pads[right].down = fire; input.Frame(game,true,true);
        assert((input.Capture()==Button{right,3}) && input.Down({right,3}));
        assert(!input.Active("follow curves",true));

        // Replacing the right stick leaves the left stick active. Either edge
        // activates one action, even when both devices press in the same frame.
        assert(input.bindings.Assign("follow curves",Button{right,3}.Encode()).empty());
        assert(input.bindings.Assign("follow curves",Button{right,14}.Encode()).empty());
        const auto settings = input.bindings.Encode();
        input.bindings.Load(settings,[](const auto&) { return true; });
        stick.down = none; pads[right].down = none; frame();
        pads[right].down = fire; frame();
        assert(!input.Active("follow curves") && !input.Active("follow curves",true));
        pads[right].down = Buttons{}.set(14); frame();
        assert(input.Active("follow curves") && input.Active("follow curves",true));
        pads[right].down = none; frame();
        stick.down = fire; pads[right].down = Buttons{}.set(14); frame();
        assert(input.Active("follow curves"));
        frame();
        assert(!input.Active("follow curves") && input.Active("follow curves",true));
        pads[right].plugged = false; frame(); frame();
        assert(input.Count()==1 && input.Active("follow curves",true));
        pads[right].plugged = true;
        input.Frame(nullptr,false,false);
        Until([&]{ frame(); return input.Count()==2; });
        assert(!input.Active("follow curves") && !input.Active("follow curves",true));
        pads[right].down = none; frame();
        pads[right].down = Buttons{}.set(14); frame();
        assert(input.Active("follow curves"));

        // Closing during a search discards its late result.
        input.Close();
        assert(!input.Open() && input.Count()==0 && stick.live==0 && pads[right].live==0);
        int before = searches;
        Block(true); frame(); assert(input.Open());
        input.Close(); assert(!input.Open());
        Block(false);
        Until([&]{ return searches==before+1; });
        Until([&]{ std::lock_guard lock(gate); return stick.live==0 && pads[right].live==0; });
        assert(input.Count()==0);

        // A failed search is not fatal and the next one can succeed.
        fail = true; before = searches; frame();
        Until([&]{ return searches==before+1; });
        frame(); assert(input.Count()==0);
        fail = false; input.Close();
        Until([&]{ frame(); return input.Count()==2; });
        input.bindings = {};
        frame();
        assert(!input.Open() && stick.live==0);  // last assignment removed
    }
    // Destroying the input during a search leaves the worker with its own data.
    {
        const int before = searches;
        Block(true);
        {
            Input input(Find);
            input.bindings.Assign("follow curves",Button{left,3}.Encode());
            input.Frame(game,false,false);
        }
        Block(false);
        Until([&]{ return searches==before+1; });
        Until([&]{ return stick.live==0; });
    }
    puts("PASS controller focus changes, background search, reconnection, capture and shutdown");
}
