#pragma once
#include "keybind.h"
#include "key_names.h"
#include <commctrl.h>
#include <bitset>
#pragma comment(lib, "comctl32.lib")

namespace keybind {
// Only the focused game window, on its UI thread. Keep the key out of both
// the game's window procedure and shared ImGui input. Direct polling by
// other code is independent of window messages.
class BindingCapture {
    HWND window = nullptr;
    ULONGLONG refreshed = 0;
    std::bitset<256> down;
    unsigned pending = 0;
    bool ctrl = false, alt = false, shift = false;

    bool Consume(UINT msg, WPARAM w, LPARAM l) {
        unsigned vk = unsigned(w);
        bool up = false;
        switch (msg) {
        case WM_CHAR: case WM_SYSCHAR: case WM_DEADCHAR: case WM_SYSDEADCHAR:
            return true;
        case WM_KEYUP: case WM_SYSKEYUP: up = true; [[fallthrough]];
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            if (vk >= down.size() || vk == VK_LWIN || vk == VK_RWIN) return false;
            // Only decide on the first down. Alt can change between press,
            // repeat and release, but we must still pair the same two events.
            if (!up) {
                if (l & (1L << 30)) return down[vk];
                if ((l & (1L << 29)) && (vk == VK_TAB || vk == VK_F4 || vk == VK_SPACE)) return false;
            }
            break;
        case WM_MBUTTONUP: up = true; [[fallthrough]];
        case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: vk = VK_MBUTTON; break;
        case WM_XBUTTONUP: up = true; [[fallthrough]];
        case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK:
            vk = GET_XBUTTON_WPARAM(w) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
            break;
        default: return false;
        }
        if (up) {
            const bool ours = down[vk];
            down.reset(vk);
            return ours;
        }
        down.set(vk);
        if (vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT) return true;
        if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) return true;
        if (!pending || vk == VK_ESCAPE) {
            pending = vk;
            ctrl = down[VK_CONTROL] || (GetKeyState(VK_CONTROL) & 0x8000);
            alt = down[VK_MENU] || (GetKeyState(VK_MENU) & 0x8000);
            shift = down[VK_SHIFT] || (GetKeyState(VK_SHIFT) & 0x8000);
        }
        return true;
    }
    static LRESULT CALLBACK Route(HWND hwnd, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR data) {
        auto& capture = *reinterpret_cast<BindingCapture*>(data);
        // Fail open if the host stops calling the mod while the editor is open.
        if (msg == WM_NCDESTROY || msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !w) ||
            GetTickCount64() - capture.refreshed > 2000) {
            capture.Stop();
        } else if (capture.Consume(msg, w, l)) {
            return msg == WM_XBUTTONDOWN || msg == WM_XBUTTONUP || msg == WM_XBUTTONDBLCLK ? TRUE : 0;
        }
        return DefSubclassProc(hwnd, msg, w, l);
    }
public:
    BindingCapture() = default;
    BindingCapture(const BindingCapture&) = delete;
    BindingCapture& operator=(const BindingCapture&) = delete;
    bool Active() const { return window != nullptr; }
    bool Start(HWND hwnd) {
        if (!hwnd || GetWindowThreadProcessId(hwnd, nullptr) != GetCurrentThreadId()) return false;
        refreshed = GetTickCount64();
        if (window) return window == hwnd;
        if (!SetWindowSubclass(hwnd, Route, UINT_PTR(this), DWORD_PTR(this))) return false;
        window = hwnd;
        return true;
    }
    void Stop() {
        if (window) RemoveWindowSubclass(window, Route, UINT_PTR(this));
        window = nullptr;
        down.reset();
        pending = 0;
    }
    Stroke Read() {
        Stroke stroke;
        // A modifier can already be held when the player clicks Record.
        // Its up still belongs to the game, but wait for it before resuming.
        stroke.held = down.any() || ((GetKeyState(VK_CONTROL) | GetKeyState(VK_MENU) | GetKeyState(VK_SHIFT)) & 0x8000);
        stroke.cancel = pending == VK_ESCAPE;
        stroke.pressed = pending && !stroke.cancel;
        if (stroke.pressed) stroke.choice = {Chip(pending), ctrl, alt, shift};
        pending = 0;
        return stroke;
    }
};
} // namespace keybind
