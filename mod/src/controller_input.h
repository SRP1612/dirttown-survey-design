#pragma once
#include "controller.h"
#include <windows.h>
#include <wrl/client.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include <atomic>
#include <exception>
#include <memory>
#include <set>
#include <utility>
#include <vector>
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")

namespace controller {
using Microsoft::WRL::ComPtr;

inline Buttons ReadButtons(const DIJOYSTATE2& data) {
    Buttons buttons;
    for (unsigned i=0; i<128; ++i) buttons[i] = (data.rgbButtons[i] & 0x80) != 0;
    for (unsigned i=0; i<4; ++i) SetHat(buttons,i,data.rgdwPOV[i]);
    return buttons;
}

// One opened controller. These calls never search for devices, so they
// are cheap enough for the frame thread.
struct Source {
    virtual ~Source() = default;
    virtual HRESULT Bind(HWND window) = 0;  // once per focused window, before Acquire
    virtual HRESULT Acquire() = 0;
    virtual void Release() = 0;
    virtual HRESULT Read(Buttons* down) = 0;
};
struct Found {
    std::string id;
    std::wstring name;
    std::unique_ptr<Source> source;
    std::string oldId = {};  // instance GUID, which older settings used
};
using Known = std::set<std::string>;
// Opens every attached controller that is not already known. Runs on a worker.
using Search = std::vector<Found> (*)(const Known& known);

// No exclusive ownership, input injection or changes to the game's device
// registrations or keyboard configuration.
class DirectSource : public Source {
    ComPtr<IDirectInput8W> api;
    ComPtr<IDirectInputDevice8W> device;
public:
    DirectSource(ComPtr<IDirectInput8W> a, ComPtr<IDirectInputDevice8W> d) : api(std::move(a)), device(std::move(d)) {}
    HRESULT Bind(HWND window) override { return device->SetCooperativeLevel(window,DISCL_FOREGROUND | DISCL_NONEXCLUSIVE); }
    HRESULT Acquire() override { return device->Acquire(); }
    void Release() override { device->Unacquire(); }
    HRESULT Read(Buttons* down) override {
        DIJOYSTATE2 data{};
        HRESULT result = device->Poll();
        if (SUCCEEDED(result)) result = device->GetDeviceState(sizeof data,&data);
        if (SUCCEEDED(result)) *down = ReadButtons(data);
        return result;
    }
};
// The address identifies this DLL, which must stay loaded while a worker runs.
inline HMODULE Module(DWORD flags) {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | flags,reinterpret_cast<LPCWSTR>(&Module),&module);
    return module;
}
inline std::vector<Found> DirectSearch(const Known& known) {
    struct Context { const Known& known; ComPtr<IDirectInput8W> api; std::vector<Found> found; } context{known};
    const HMODULE module = Module(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT);
    if (!module || FAILED(DirectInput8Create(module,DIRECTINPUT_VERSION,IID_IDirectInput8W,
            reinterpret_cast<void**>(context.api.GetAddressOf()),nullptr))) return {};
    context.api->EnumDevices(DI8DEVCLASS_GAMECTRL,[](const DIDEVICEINSTANCEW* info, void* data) -> BOOL {
        auto& self = *static_cast<Context*>(data);
        const auto bytes = reinterpret_cast<const unsigned char*>(&info->guidInstance);
        constexpr char digits[] = "0123456789ABCDEF";
        std::string id;
        for (size_t i=0; i<sizeof(GUID); ++i) {
            id += digits[bytes[i] >> 4];
            id += digits[bytes[i] & 15];
        }
        ComPtr<IDirectInputDevice8W> device;
        if (FAILED(self.api->CreateDevice(info->guidInstance,&device,nullptr))) return DIENUM_CONTINUE;
        DIPROPGUIDANDPATH path{};
        path.diph = {sizeof path,sizeof path.diph,0,DIPH_DEVICE};
        std::string oldId;
        if (SUCCEEDED(device->GetProperty(DIPROP_GUIDANDPATH,&path.diph)) && path.wszPath[0])
            oldId = std::exchange(id,PathId(path.wszPath));
        if (!self.known.contains(id) && SUCCEEDED(device->SetDataFormat(&c_dfDIJoystick2)))
            self.found.push_back({id,info->tszInstanceName,std::make_unique<DirectSource>(self.api,std::move(device)),oldId});
        return DIENUM_CONTINUE;
    },&context,DIEDFL_ATTACHEDONLY);
    return std::move(context.found);
}

// Only accessed on the frame thread. Searching for controllers takes about 80 ms
// or more, so a worker does it. Opened controllers are kept while the game is in the background.
class Input {
    struct Device {
        std::unique_ptr<Source> source;
        std::wstring name;
        State state;
        bool bound = false, acquired = false;
    };
    struct Scan {
        Search search;
        Known known;
        std::vector<Found> found;
        std::atomic<bool> done = false;  // publishes `found`
    };
    std::map<std::string,Device> devices;
    std::shared_ptr<Scan> scan;
    Search search;
    HWND window = nullptr;
    ULONGLONG nextScan = 0;
    bool editing = false, lostHold = false, renamed = false;
    bool Missing() const {
        for (const auto& [name,buttons] : bindings.byAction)
            for (const auto& [id,button] : buttons)
                if (!devices.contains(id)) return true;
        return false;
    }
    static void CALLBACK Work(PTP_CALLBACK_INSTANCE instance, void* context) {
        // Keep the DLL mapped through the return instruction, including across a hot reload.
        FreeLibraryWhenCallbackReturns(instance,Module(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT));
        CallbackMayRunLong(instance);
        const std::unique_ptr<std::shared_ptr<Scan>> job(static_cast<std::shared_ptr<Scan>*>(context));
        auto& s = **job;
        try { s.found = s.search(s.known); } catch (const std::exception&) { s.found.clear(); }
        s.done.store(true,std::memory_order_release);
    }
    void StartScan() {
        auto next = std::make_shared<Scan>();
        next->search = search;
        for (const auto& [id,d] : devices) next->known.insert(id);
        auto job = std::make_unique<std::shared_ptr<Scan>>(next);
        const HMODULE module = Module(0);  // released by Work
        if (!module) return;
        if (!TrySubmitThreadpoolCallback(Work,job.get(),nullptr)) { FreeLibrary(module); return; }
        job.release();
        scan = std::move(next);
    }
    void FinishScan() {
        if (!scan || !scan->done.load(std::memory_order_acquire)) return;
        for (auto& f : scan->found) {
            if (!f.oldId.empty() && bindings.Rename(f.oldId,f.id)) renamed = true;
            devices.try_emplace(std::move(f.id),Device{std::move(f.source),std::move(f.name)});
        }
        scan.reset();
    }
    // Buttons held across a focus change must be released before they count again.
    void Suspend() {
        for (auto& [id,d] : devices) {
            if (d.acquired) d.source->Release();
            d.state = {};
            d.bound = d.acquired = false;
        }
        window = nullptr;
    }
public:
    Bindings bindings;
    explicit Input(Search find = DirectSearch) : search(find) {}
    void Close() {
        Suspend();
        devices.clear();
        scan.reset();  // a running worker frees its own result
        nextScan = 0;
    }
    void Frame(HWND focused, bool editorOpen, bool listen) {
        editing = editorOpen;
        lostHold = false;
        if (!listen && bindings.byAction.empty()) { Close(); return; }
        if (!focused) { Suspend(); return; }
        if (window != focused) { Suspend(); window = focused; nextScan = 0; }
        FinishScan();
        const auto now = GetTickCount64();
        if (!scan && now >= nextScan && (listen || Missing())) {
            nextScan = now + (listen ? 1500 : 5000);
            StartScan();
        }
        for (auto it=devices.begin(); it!=devices.end();) {
            auto& d = it->second;
            const bool fresh = !d.acquired;
            HRESULT result = S_OK;
            if (!d.bound) { result = d.source->Bind(window); d.bound = SUCCEEDED(result); }
            if (SUCCEEDED(result) && fresh) {
                result = d.source->Acquire();
                // Windows has not finished handing over the focus. Try again next frame.
                if (result == DIERR_OTHERAPPHASPRIO) { ++it; continue; }
                d.acquired = SUCCEEDED(result);
            }
            Buttons down;
            if (SUCCEEDED(result)) result = d.source->Read(&down);
            if (SUCCEEDED(result)) {
                d.state.Sample(down,!editing);
                ++it;
                continue;
            }
            lostHold |= d.state.held.any();
            if (d.acquired) d.source->Release();
            d.state = {};
            d.acquired = false;
            // A dropped connection gets one attempt to resume. An unplugged one is searched for again.
            if (fresh) it = devices.erase(it); else ++it;
        }
    }
    bool LostHold() const { return lostHold; }
    // True once after older device IDs were replaced, so the caller can save the bindings.
    bool TakeRenamed() { return std::exchange(renamed,false); }
    bool Open() const { return window || scan || !devices.empty(); }
    size_t Count() const { return devices.size(); }
    std::wstring Name(const Button& b) const {
        auto it = devices.find(b.device);
        return it == devices.end() ? L"Disconnected" : it->second.name;
    }
    Button Capture() const {
        for (const auto& [id,d] : devices)
            if (d.state.pressed.any())
                for (unsigned i=0; i<d.state.pressed.size(); ++i)
                    if (d.state.pressed[i]) return {id,i};
        return {};
    }
    bool Down(const Button& b) const {
        auto it = devices.find(b.device);
        return it != devices.end() && it->second.state.previous[b.index];
    }
    bool Active(const char* action, bool held = false) const {
        if (editing || devices.empty()) return false;
        for (const auto& [id,button] : bindings.For(action)) {
            const auto it = devices.find(id);
            if (it == devices.end()) continue;
            // One press never starts two actions. The first by name keeps a button that a file gives to both.
            if (const auto other = bindings.Conflict(action,button); !other.empty() && other < std::string_view(action)) continue;
            const auto& state = it->second.state;
            if ((held ? state.held : state.pressed)[button.index]) return true;
        }
        return false;
    }
};
} // namespace controller
