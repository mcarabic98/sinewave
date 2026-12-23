#pragma once

#include "app/features.h"
#include "pages/configs_page.h"
#include "pages/settings_page.h"

struct IDirect3DDevice9;

namespace gui
{
    const wchar_t* title();

    // Called after ImGui Win32/DX9 backends are initialized.
    void initialize(IDirect3DDevice9* device);
    void shutdown();
    void on_device_lost();
    void on_device_reset();
    void render();

    // Menu open state. The client overlay mirrors this to manage cursor/clip.
    bool is_open();
    void set_open(bool open);
    void toggle_open();

    // Exposed so feature modules can consume the values edited by the menu.
    feature_values&     features();
    settings_page::state& settings();
    configs_page::state&  configs();
}
