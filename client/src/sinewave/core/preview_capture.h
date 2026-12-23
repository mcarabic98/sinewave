#pragma once
#include "imgui.h"

#include <atomic>

struct IDirect3DDevice9;

namespace preview_capture
{
    struct PanelTarget
    {
        bool visible = false;
        int  x = 0;
        int  y = 0;
        int  w = 0;
        int  h = 0;
    };

    void initialize(IDirect3DDevice9* device);
    void shutdown();
    void invalidate();

    // Called once before drawing the menu; ESP page submits the visible preview
    // viewport rectangle during draw_menu().
    void reset_submission();
    void submit_panel(bool visible, int x, int y, int w, int h);

    // Adds a draw callback that copies the submitted backbuffer region into
    // the preview texture before the menu draws it.
    bool capture(ImDrawList* background);

    ImTextureID texture_id();
    PanelTarget panel_target();
}
