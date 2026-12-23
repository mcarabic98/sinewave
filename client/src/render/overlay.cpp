#include "render/overlay.hpp"

#include <imgui.h>
#include <imgui_impl_dx9.h>
#include <imgui_impl_win32.h>

#include "app/binds.h"
#include "app/gui.h"
#include "core/hooks.hpp"
#include "core/log.hpp"
#include "hooks/game_hooks.hpp"
#include "features/esp.hpp"
#include "features/feature.hpp"
#include "features/hud.hpp"
#include "features/xray.hpp"
#include "sdk/engine.hpp"

// Declared in imgui_impl_win32.h only inside a disabled block to avoid pulling
// <windows.h> into every translation unit; forward declare it here.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace sinewave::render {

Overlay::EndSceneFn Overlay::end_scene_original_ = nullptr;
Overlay::ResetFn Overlay::reset_original_ = nullptr;
Overlay::SetCursorFn Overlay::set_cursor_original_ = nullptr;
Overlay::SetCursorPosFn Overlay::set_cursor_pos_original_ = nullptr;

Overlay& Overlay::instance() {
    static Overlay overlay;
    return overlay;
}

bool Overlay::initialize() {
    if (hooks_installed_) {
        return true;
    }
    shutting_down_.store(false);

    HMODULE d3d9_module = GetModuleHandleW(L"d3d9.dll");
    if (d3d9_module == nullptr) {
        d3d9_module = LoadLibraryW(L"d3d9.dll");
    }
    if (d3d9_module == nullptr) {
        log::error("overlay: d3d9.dll is not available");
        return false;
    }

    auto create9 = reinterpret_cast<IDirect3D9* (WINAPI*)(UINT)>(GetProcAddress(d3d9_module, "Direct3DCreate9"));
    if (create9 == nullptr) {
        log::error("overlay: Direct3DCreate9 export not found");
        return false;
    }

    const HINSTANCE instance = GetModuleHandleW(nullptr);
    const wchar_t* class_name = L"sinewave_d3d9_dummy";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = instance;
    wc.lpszClassName = class_name;
    if (RegisterClassExW(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        log::error("overlay: RegisterClassEx failed ({})", GetLastError());
        return false;
    }

    HWND dummy_window = CreateWindowExW(0, class_name, L"sinewave", WS_OVERLAPPEDWINDOW,
                                        0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
    if (dummy_window == nullptr) {
        log::error("overlay: CreateWindowEx failed ({})", GetLastError());
        UnregisterClassW(class_name, instance);
        return false;
    }

    IDirect3D9* d3d = create9(D3D_SDK_VERSION);
    if (d3d == nullptr) {
        log::error("overlay: Direct3DCreate9 failed");
        DestroyWindow(dummy_window);
        UnregisterClassW(class_name, instance);
        return false;
    }

    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.BackBufferWidth = 1;
    pp.BackBufferHeight = 1;
    pp.hDeviceWindow = dummy_window;

    IDirect3DDevice9* device = nullptr;
    HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, dummy_window,
                                   D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &device);
    if (FAILED(hr) || device == nullptr) {
        // Some drivers refuse a second software-VP device; try hardware VP.
        hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, dummy_window,
                               D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE,
                               &pp, &device);
    }
    if (FAILED(hr) || device == nullptr) {
        log::error("overlay: CreateDevice failed (hr=0x{:08x})", static_cast<uint32_t>(hr));
        d3d->Release();
        DestroyWindow(dummy_window);
        UnregisterClassW(class_name, instance);
        return false;
    }

    auto** vtable = *reinterpret_cast<void***>(device);
    void* end_scene_target = vtable[kDx9VtEndScene];
    void* reset_target = vtable[kDx9VtReset];

    auto& hooks = core::HookManager::instance();
    end_scene_original_ = hooks.add<EndSceneFn>("Overlay::EndScene", end_scene_target, &Overlay::end_scene_hook);
    reset_original_ = hooks.add<ResetFn>("Overlay::Reset", reset_target, &Overlay::reset_hook);

    if (end_scene_original_ == nullptr || reset_original_ == nullptr) {
        log::error("overlay: failed to install D3D9 hooks");
        if (end_scene_original_ != nullptr) {
            hooks.remove("Overlay::EndScene");
        }
        if (reset_original_ != nullptr) {
            hooks.remove("Overlay::Reset");
        }
        end_scene_original_ = nullptr;
        reset_original_ = nullptr;
        device->Release();
        d3d->Release();
        DestroyWindow(dummy_window);
        UnregisterClassW(class_name, instance);
        return false;
    }

    end_scene_trampoline_ = end_scene_original_;
    reset_trampoline_ = reset_original_;

    // While the menu is open the game must not hide or reshape the real cursor,
    // and its per-frame cursor recentering must not fight the menu cursor.
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        if (void* set_cursor = reinterpret_cast<void*>(GetProcAddress(user32, "SetCursor"))) {
            set_cursor_original_ = hooks.add<SetCursorFn>("Overlay::SetCursor", set_cursor, &Overlay::set_cursor_hook);
            if (set_cursor_original_ == nullptr) {
                log::warn("overlay: failed to hook SetCursor");
            }
        }
        if (void* set_cursor_pos = reinterpret_cast<void*>(GetProcAddress(user32, "SetCursorPos"))) {
            set_cursor_pos_original_ = hooks.add<SetCursorPosFn>("Overlay::SetCursorPos", set_cursor_pos,
                                                                &Overlay::set_cursor_pos_hook);
            if (set_cursor_pos_original_ == nullptr) {
                log::warn("overlay: failed to hook SetCursorPos");
            }
        }
    }

    hooks_installed_ = true;

    device->Release();
    d3d->Release();
    DestroyWindow(dummy_window);
    UnregisterClassW(class_name, instance);

    log::info("overlay: D3D9 EndScene/Reset hooks installed (EndScene={:#x}, Reset={:#x})",
              reinterpret_cast<uintptr_t>(end_scene_target), reinterpret_cast<uintptr_t>(reset_target));
    return true;
}

void Overlay::shutdown() {
    shutting_down_.store(true);
    features::Xray::instance().shutdown();
    features::Esp::instance().shutdown();
    restore_cursor();
    if (imgui_ready_) {
        if (window_ != nullptr && wndproc_original_ != nullptr) {
            SetWindowLongPtrW(window_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(wndproc_original_));
            wndproc_original_ = nullptr;
        }
        gui::shutdown();
        ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        imgui_ready_ = false;
    }

    if (hooks_installed_) {
        auto& hooks = core::HookManager::instance();
        hooks.remove("Overlay::EndScene");
        hooks.remove("Overlay::Reset");
        hooks.remove("Overlay::SetCursor");
        hooks.remove("Overlay::SetCursorPos");
        hooks_installed_ = false;
        end_scene_original_ = nullptr;
        reset_original_ = nullptr;
        set_cursor_original_ = nullptr;
        set_cursor_pos_original_ = nullptr;
        end_scene_trampoline_ = nullptr;
        reset_trampoline_ = nullptr;
    }

    window_ = nullptr;
    menu_open_.store(false, std::memory_order_release);
    log::info("overlay: shut down");
}

bool Overlay::init_imgui(IDirect3DDevice9* device) {
    if (imgui_ready_) {
        return true;
    }
    if (device == nullptr) {
        return false;
    }

    D3DDEVICE_CREATION_PARAMETERS params{};
    if (FAILED(device->GetCreationParameters(&params)) || params.hFocusWindow == nullptr) {
        log::error("overlay: could not obtain the game window");
        return false;
    }
    window_ = params.hFocusWindow;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    // The overlay controls the cursor shape itself while the menu is open
    // (arrow / hand / text) and lets the game own it otherwise. Keeping ImGui
    // from calling SetCursor() avoids competing cursor updates.
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    io.MouseDrawCursor = false;

    if (!ImGui_ImplWin32_Init(window_)) {
        log::error("overlay: ImGui Win32 backend init failed");
        ImGui::DestroyContext();
        window_ = nullptr;
        return false;
    }
    if (!ImGui_ImplDX9_Init(device)) {
        log::error("overlay: ImGui DX9 backend init failed");
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        window_ = nullptr;
        return false;
    }

    // Sinewave menu: loads its fonts/icons/logo and sets up the DX9 backdrop blur.
    gui::initialize(device);

    SetLastError(0);
    wndproc_original_ = reinterpret_cast<WndProcFn>(
        SetWindowLongPtrW(window_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&Overlay::wndproc_hook)));
    if (wndproc_original_ == nullptr && GetLastError() != 0) {
        log::warn("overlay: SetWindowLongPtr(GWLP_WNDPROC) failed ({})", GetLastError());
    }

    imgui_ready_ = true;
    menu_open_.store(false, std::memory_order_release);
    sync_menu_state();
    log::info("overlay: ImGui + sinewave menu initialized (hwnd={:#x})", reinterpret_cast<uintptr_t>(window_));
    return true;
}

void Overlay::render_frame(IDirect3DDevice9* device) {
    if (shutting_down_.load()) {
        return;
    }
    if (!imgui_ready_ && !init_imgui(device)) {
        return;
    }

    // Capture the game frame that was just rendered (xray two-layer composite).
    features::Xray::instance().prepare_frame(device);

    ImGuiIO& io = ImGui::GetIO();
    // Use the real hardware cursor for the menu: it moves independently of the
    // game's frame rate, unlike an overlay-rendered software cursor.
    io.MouseDrawCursor = false;
    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    if (menu_open_ && window_ != nullptr && window_ == GetForegroundWindow()) {
        // The cursor is free to leave the game window. The Win32 backend only
        // receives WM_MOUSEMOVE while the cursor is over the window, so sample
        // the global cursor position every frame and feed it to ImGui.
        POINT cursor{};
        if (GetCursorPos(&cursor) && ScreenToClient(window_, &cursor)) {
            io.AddMousePosEvent(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
        }
    }
    ImGui::NewFrame();

    // Features may draw using ImGui here; on_frame runs inside the frame.
    hooks::ensure_game_hooks();
    const bool hide_for_shot = gui::features().misc.screengrab_bypass && sdk::engine_taking_screenshot();
    if (!hide_for_shot) {
        binds::tick();
        features::FeatureManager::instance().tick();
        // Queue the menu first so the blur/preview capture callbacks run before
        // ESP/HUD primitives; otherwise overlay geometry gets baked into the glass.
        gui::render();
        features::Esp::instance().render();
        features::Hud::instance().render();
    }
    sync_menu_state();

    if (menu_open_) {
        update_menu_cursor();
    }

    ImGui::Render();
    // Source can leave sRGB framebuffer writes enabled while rendering the 3D
    // scene. ImGui colors are authored in sRGB space, so drawing the menu with
    // sRGB write enabled washes the whole overlay out. Disable it for the
    // overlay draw and restore the game's state afterwards.
    DWORD game_srgb_write = 0;
    DWORD game_srgb_texture = 0;
    device->GetRenderState(D3DRS_SRGBWRITEENABLE, &game_srgb_write);
    device->GetSamplerState(0, D3DSAMP_SRGBTEXTURE, &game_srgb_texture);
    if (game_srgb_write != 0) {
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    }
    if (game_srgb_texture != 0) {
        device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
    }
    ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
    if (game_srgb_write != 0) {
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, game_srgb_write);
    }
    if (game_srgb_texture != 0) {
        device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, game_srgb_texture);
    }

    if (menu_open_) {
        apply_menu_cursor();
    }
}

HRESULT STDMETHODCALLTYPE Overlay::end_scene_hook(IDirect3DDevice9* device) {
    if (device != nullptr) {
        Overlay::instance().render_frame(device);
    }
    return end_scene_original_ != nullptr ? end_scene_original_(device) : S_OK;
}

HCURSOR WINAPI Overlay::set_cursor_hook(HCURSOR cursor) {
    Overlay& self = Overlay::instance();
    if (self.menu_open_) {
        // The game likes to reset the cursor to its own shape; keep the shape
        // ImGui asked for (arrow / hand / text) while the menu is usable.
        HCURSOR desired = LoadCursorW(nullptr, self.menu_cursor_ != nullptr ? self.menu_cursor_ : IDC_ARROW);
        return self.set_cursor_original_ != nullptr ? self.set_cursor_original_(desired) : desired;
    }
    return self.set_cursor_original_ != nullptr ? self.set_cursor_original_(cursor) : nullptr;
}

BOOL WINAPI Overlay::set_cursor_pos_hook(int x, int y) {
    Overlay& self = Overlay::instance();
    if (self.menu_open_) {
        // Source recenters the OS cursor every frame during mouse look; that
        // would pull the menu cursor back to the middle, so drop those warps.
        return TRUE;
    }
    return self.set_cursor_pos_original_ != nullptr ? self.set_cursor_pos_original_(x, y) : FALSE;
}

HRESULT STDMETHODCALLTYPE Overlay::reset_hook(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* params) {
    if (Overlay::instance().imgui_ready_) {
        features::Xray::instance().on_device_lost();
        gui::on_device_lost();
        ImGui_ImplDX9_InvalidateDeviceObjects();
    }
    const HRESULT result = reset_original_ != nullptr ? reset_original_(device, params) : D3D_OK;
    if (SUCCEEDED(result) && Overlay::instance().imgui_ready_) {
        ImGui_ImplDX9_CreateDeviceObjects();
        gui::on_device_reset();
        features::Esp::instance().on_device_reset();
    }
    return result;
}

void Overlay::update_menu_cursor() {
    LPCWSTR id = IDC_ARROW;
    switch (ImGui::GetMouseCursor()) {
    case ImGuiMouseCursor_TextInput:  id = IDC_IBEAM; break;
    case ImGuiMouseCursor_Hand:       id = IDC_HAND; break;
    case ImGuiMouseCursor_ResizeAll:  id = IDC_SIZEALL; break;
    case ImGuiMouseCursor_ResizeEW:   id = IDC_SIZEWE; break;
    case ImGuiMouseCursor_ResizeNS:   id = IDC_SIZENS; break;
    case ImGuiMouseCursor_ResizeNESW: id = IDC_SIZENESW; break;
    case ImGuiMouseCursor_ResizeNWSE: id = IDC_SIZENWSE; break;
    case ImGuiMouseCursor_NotAllowed: id = IDC_NO; break;
    default:                          id = IDC_ARROW; break;
    }
    menu_cursor_ = id;
    apply_menu_cursor();
}

void Overlay::apply_menu_cursor() {
    HCURSOR cursor = LoadCursorW(nullptr, menu_cursor_ != nullptr ? menu_cursor_ : IDC_ARROW);
    if (set_cursor_original_ != nullptr) {
        set_cursor_original_(cursor);
    } else {
        SetCursor(cursor);
    }
}

void Overlay::restore_cursor() {
    HCURSOR arrow = LoadCursorW(nullptr, IDC_ARROW);
    if (set_cursor_original_ != nullptr) {
        set_cursor_original_(arrow);
    } else {
        SetCursor(arrow);
    }
}

void Overlay::sync_menu_state() {
    const bool open = gui::is_open();
    if (menu_open_.load(std::memory_order_acquire) == open) {
        return;
    }
    menu_open_.store(open, std::memory_order_release);

    if (menu_open_) {
        CURSORINFO info{};
        info.cbSize = sizeof(info);
        cursor_hidden_before_menu_ = GetCursorInfo(&info) && (info.flags & CURSOR_SHOWING) == 0;
        has_cursor_before_menu_ = GetCursorPos(&cursor_before_menu_) != 0;
        menu_cursor_ = IDC_ARROW;
        apply_menu_cursor();
    } else {
        {
            // On the first tick after closing the menu Source compares the OS
            // cursor with the centre of its captured window. Leaving it at the
            // last menu click position (or restoring a stale position saved
            // before the map/game captured the mouse) produces a one-frame
            // camera snap. Re-centre the cursor in the client area instead.
            POINT restore{};
            bool have_restore = false;
            if (window_ != nullptr) {
                RECT rc{};
                if (GetClientRect(window_, &rc)) {
                    restore.x = (rc.right - rc.left) / 2;
                    restore.y = (rc.bottom - rc.top) / 2;
                    ClientToScreen(window_, &restore);
                    have_restore = true;
                }
            }
            if (have_restore) {
                if (set_cursor_pos_original_ != nullptr) {
                    set_cursor_pos_original_(restore.x, restore.y);
                } else {
                    SetCursorPos(restore.x, restore.y);
                }
            }
        }
        has_cursor_before_menu_ = false;
        cursor_hidden_before_menu_ = false;
        restore_cursor();
    }
    log::info("menu {}", menu_open_ ? "opened" : "closed");
}

void Overlay::set_menu_open(bool open) {
    if (gui::is_open() != open) {
        gui::set_open(open);
    }
    sync_menu_state();
}

LRESULT CALLBACK Overlay::wndproc_hook(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    Overlay& self = Overlay::instance();

    if (self.menu_open_ && self.imgui_ready_) {
        if (message == WM_INPUT) {
            // Let DefWindowProc clean up the raw input handle, but keep the
            // game from receiving the event while the menu is open.
            DefWindowProcW(hwnd, message, wparam, lparam);
            return 0;
        }

        switch (message) {
        case WM_SETCURSOR:
            // Keep the cursor shape selected by ImGui; never let the game's
            // WndProc hide or reshape the menu cursor.
            self.apply_menu_cursor();
            return TRUE;
        case WM_MOUSEMOVE:
        case WM_NCMOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_MBUTTONDBLCLK:
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_XBUTTONDBLCLK:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        {
            // The cursor may be outside the window or have been moved without
            // a WM_MOUSEMOVE reaching us yet; feed the current cursor position
            // before the button event so clicks land on the hovered control.
            POINT cursor{};
            if (GetCursorPos(&cursor) && ScreenToClient(hwnd, &cursor)) {
                ImGui::GetIO().AddMousePosEvent(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
            }
            // The real cursor drives ImGui; the game does not see the input.
            ImGui_ImplWin32_WndProcHandler(hwnd, message, wparam, lparam);
            return 0;
        }
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_CHAR:
            ImGui_ImplWin32_WndProcHandler(hwnd, message, wparam, lparam);
            return 0;
        default:
            break;
        }
    }

    LRESULT handled = 0;
    if (self.imgui_ready_) {
        // Feed ImGui input while the menu is closed so its hotkey
        // (ImGuiKey_Insert by default) keeps working. The game still gets the
        // message below.
        handled = ImGui_ImplWin32_WndProcHandler(hwnd, message, wparam, lparam);
    }
    if (handled != 0) {
        return 0;
    }

    if (self.wndproc_original_ != nullptr) {
        return CallWindowProcW(self.wndproc_original_, hwnd, message, wparam, lparam);
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

} // namespace sinewave::render
