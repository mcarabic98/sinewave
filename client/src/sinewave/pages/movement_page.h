
// ================================================================================
// Package distributed via @imguisource_bot
// Channel ImGui Source: @ImGui_Source_FIXNEY
// Channel shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include "helpers/bind_menu.h"
#include "helpers/rect.h"
#include "imgui.h"

namespace movement_page
{
    struct state
    {
        bool      speed          = false;
        keybind   speed_bind;
        ImGuiKey  speed_key      = ImGuiKey_LeftShift;
        bind_mode speed_key_mode = bind_mode::hold;
        float     speed_value    = 150.f;

        bool      noclip          = false;
        keybind   noclip_bind;
        ImGuiKey  noclip_key      = ImGuiKey_V;
        bind_mode noclip_key_mode = bind_mode::toggle;
        float     noclip_speed    = 12.f;
        float     noclip_vertical = 8.f;

        bool  jump        = false;
        keybind jump_bind;
        bool  bunny_hop   = true;
        int   bhop_mode   = 0;      // 0 = Normal, 1 = Legit
        bool  bhop_disable_noclip  = true;
        bool  bhop_disable_vehicle = true;
        bool  no_fall     = false;
        float jump_height = 100.f;

        bool sprint           = false;
        keybind sprint_bind;
        bool auto_sprint      = true;
        bool infinite_stamina = false;
        bool no_slowdown      = false;

        bool  autostrafe  = false;
        keybind strafe_bind;
        int   strafe_mode = 1; // Legit, Normal, Rage
    };

    void render(const rect& content, state& s);
}
