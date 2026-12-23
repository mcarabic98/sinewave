
// ================================================================================
// Telegram Hub: @imguisource_bot / ImGui Source @ImGui_Source_FIXNEY / shit src 🧨 @il2cpp_src
// ================================================================================

#pragma once
#include "helpers/bind_menu.h"
#include "helpers/rect.h"
#include "imgui.h"

namespace aimbot_page
{
    struct state
    {
        bool      enabled   = false;
        keybind   enabled_bind;
        ImGuiKey  key       = ImGuiKey_MouseRight;
        bind_mode key_mode  = bind_mode::hold;
        float     fov       = 120.f;
        float     smoothing = 8.f;

        bool  trigger             = false;
        keybind trigger_bind;
        bool  trigger_targets[2]  = { true, true };   // Players, NPCs
        float trigger_delay       = 40.f;             // 0..1000 ms
        bool  trigger_hold_auto   = false;            // Hold +attack on automatic weapons
        bool  trigger_smart_melee = true;             // Use reach based on the melee weapon
        bool  trigger_ignore[4]   = { true, true, true, true }; // Teammates, Immortals, Noclip, Admins

        bool  hitboxes[4]  = { true, false, false, false };
        int   priority     = 0;
        float max_distance = 150.f;

        bool visible_check  = true;
        bool team_check     = true;
        bool ignore_knocked = false;
        bool prediction     = true;

        bool  silent_aim    = false;
        bool  norecoil      = true;
        bool  nospread      = true;
        bool  projectile_aim = true;
        bool  humanize      = true;
        float humanize_curve = 1.5f;
        bool  backtrack     = false;
        float backtrack_ms  = 200.f;
    };

    void render(const rect& content, state& s);
}
