#pragma once
#include "controller.h"
#include <windows.h>
#include <wrl/client.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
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

// Only accessed on the frame thread. No exclusive ownership, input injection
// or changes to the game's device registrations or keyboard configuration.
class Input {
    struct Device {
        ComPtr<IDirectInputDevice8W> handle;
        std::wstring name;
        State state;
    };
    std::map<std::string,Device> devices;
    ComPtr<IDirectInput8W> api;
    HWND window = nullptr;
    ULONGLONG nextScan = 0;
    bool editing = false, lostHold = false;
    static BOOL CALLBACK Attach(const DIDEVICEINSTANCEW* info, void* context) {
        auto& self = *static_cast<Input*>(context);
        const auto bytes = reinterpret_cast<const unsigned char*>(&info->guidInstance);
        constexpr char digits[] = "0123456789ABCDEF";
        std::string id;
        for (size_t i=0; i<sizeof(GUID); ++i) {
            id += digits[bytes[i] >> 4];
            id += digits[bytes[i] & 15];
        }
        if (self.devices.contains(id)) return DIENUM_CONTINUE;
        ComPtr<IDirectInputDevice8W> handle;
        if (SUCCEEDED(self.api->CreateDevice(info->guidInstance,&handle,nullptr)) &&
            SUCCEEDED(handle->SetDataFormat(&c_dfDIJoystick2)) &&
            SUCCEEDED(handle->SetCooperativeLevel(self.window,DISCL_FOREGROUND | DISCL_NONEXCLUSIVE)) &&
            SUCCEEDED(handle->Acquire()))
            self.devices.emplace(id,Device{std::move(handle),info->tszInstanceName});
        return DIENUM_CONTINUE;
    }
    bool Missing() const {
        for (const auto& [name,b] : bindings.byAction)
            if (!devices.contains(b.device)) return true;
        return false;
    }
public:
    Bindings bindings;
    void Close() {
        for (auto& [id,d] : devices) d.handle->Unacquire();
        devices.clear();
        api.Reset();
        window = nullptr;
        nextScan = 0;
    }
    void Frame(HWND focused, bool editorOpen, bool listen) {
        editing = editorOpen;
        lostHold = false;
        if (!focused || (!listen && bindings.byAction.empty())) { Close(); return; }
        if (window != focused) { Close(); window = focused; }
        const auto now = GetTickCount64();
        if (now >= nextScan && (listen || Missing())) {
            nextScan = now + (listen ? 1500 : 5000);
            if (!api) {
                HMODULE module = nullptr;
                if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                        reinterpret_cast<LPCWSTR>(&Attach),&module) ||
                    FAILED(DirectInput8Create(module,DIRECTINPUT_VERSION,IID_IDirectInput8W,
                        reinterpret_cast<void**>(api.GetAddressOf()),nullptr))) return;
            }
            api->EnumDevices(DI8DEVCLASS_GAMECTRL,Attach,this,DIEDFL_ATTACHEDONLY);
        }
        for (auto it=devices.begin(); it!=devices.end();) {
            auto& d = it->second;
            DIJOYSTATE2 data{};
            if (FAILED(d.handle->Poll()) || FAILED(d.handle->GetDeviceState(sizeof data,&data))) {
                lostHold |= d.state.held.any();
                d.handle->Unacquire();
                it = devices.erase(it);
                continue;
            }
            d.state.Sample(ReadButtons(data),!editing);
            ++it;
        }
    }
    bool LostHold() const { return lostHold; }
    bool Open() const { return window != nullptr; }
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
        auto binding = bindings.byAction.find(action);
        if (binding == bindings.byAction.end()) return false;
        const auto& b = binding->second;
        auto it = devices.find(b.device);
        if (it == devices.end()) return false;
        const auto& state = it->second.state;
        return (held ? state.held : state.pressed)[b.index];
    }
};
} // namespace controller
