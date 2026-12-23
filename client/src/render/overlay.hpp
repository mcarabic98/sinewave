#pragma once

#include <windows.h>
#include <d3d9.h>

#include <atomic>

namespace sinewave::render {

// IDirect3DDevice9 vtable slots used by the overlay.
inline constexpr size_t kDx9VtReset = 16;
inline constexpr size_t kDx9VtEndScene = 42;

class Overlay {
public:
    static Overlay& instance();

    // Creates a temporary D3D9 device, hooks EndScene/Reset through its vtable
    // and leaves the hooks active for the game's device.
    bool initialize();
    void shutdown();

    bool menu_open() const { return menu_open_.load(std::memory_order_acquire); }
    void set_menu_open(bool open);
    void toggle_menu() { set_menu_open(!menu_open_); }

    bool imgui_ready() const { return imgui_ready_; }
    HWND window() const { return window_; }

private:
    using EndSceneFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*);
    using ResetFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
    using WndProcFn = LRESULT (CALLBACK*)(HWND, UINT, WPARAM, LPARAM);
    using SetCursorFn = HCURSOR (WINAPI*)(HCURSOR);
    using SetCursorPosFn = BOOL (WINAPI*)(int, int);

    static HRESULT STDMETHODCALLTYPE end_scene_hook(IDirect3DDevice9* device);
    static HRESULT STDMETHODCALLTYPE reset_hook(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* params);
    static LRESULT CALLBACK wndproc_hook(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    static HCURSOR WINAPI set_cursor_hook(HCURSOR cursor);
    static BOOL WINAPI set_cursor_pos_hook(int x, int y);

    bool init_imgui(IDirect3DDevice9* device);
    void render_frame(IDirect3DDevice9* device);
    void sync_menu_state();
    void update_menu_cursor();
    void apply_menu_cursor();
    void restore_cursor();

    static EndSceneFn end_scene_original_;
    static ResetFn reset_original_;
    static SetCursorFn set_cursor_original_;
    static SetCursorPosFn set_cursor_pos_original_;

    EndSceneFn end_scene_trampoline_ = nullptr;
    ResetFn reset_trampoline_ = nullptr;
    WndProcFn wndproc_original_ = nullptr;

    HWND window_ = nullptr;
    std::atomic<bool> shutting_down_{false};
    bool hooks_installed_ = false;
    bool imgui_ready_ = false;
    // The menu starts open; keeping this true until the first ImGui frame also
    // freezes look/movement during injection before the overlay is ready.
    std::atomic<bool> menu_open_{true};

    // The menu uses the real OS cursor so movement is smooth even at low FPS.
    // While it is open the game's cursor recentering calls are suppressed; the
    // cursor itself is not confined and may leave the game window.
    LPCWSTR menu_cursor_ = IDC_ARROW;

    // Restored on menu close so Source's mouse-look does not see the cursor
    // displacement from moving it while the menu was open.
    POINT cursor_before_menu_{};
    bool has_cursor_before_menu_ = false;
    bool cursor_hidden_before_menu_ = false;
};

} // namespace sinewave::render
