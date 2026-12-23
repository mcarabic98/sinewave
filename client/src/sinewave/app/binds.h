#pragma once
#include "helpers/bind_menu.h"
#include "helpers/rect.h"
#include "imgui.h"

namespace binds
{
    // Processes per-module hotkeys once per frame (toggle / hold).
    void tick();

    // Renders the on-screen list of modules that currently have a bind.
    void render_hud(ImDrawList* dl, const ImVec2& display);

    const char* key_name(ImGuiKey key);
}
