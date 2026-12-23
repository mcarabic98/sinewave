// ================================================================================
// Menu backdrop blur (dual Kawase), adapted from Direct3D 11 to Direct3D 9.
// ================================================================================

#pragma once
#include "imgui.h"

struct IDirect3DDevice9;

namespace blur_renderer
{
    void initialize(IDirect3DDevice9* device);
    void shutdown();

    // Called before the device is reset; releases DEFAULT-pool resources.
    void invalidate();

    void capture(ImDrawList* background);

    void set_strength(int levels);   // 2..5

    ImTextureID texture_id();
    bool available();
}
