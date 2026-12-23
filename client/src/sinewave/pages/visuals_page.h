#pragma once
#include "helpers/bind_menu.h"
#include "helpers/rect.h"
#include "theme/colors.h"
#include "theme/config.h"
#include "imgui.h"

namespace visuals_page
{
    struct state
    {
        bool watermark = false;
        keybind watermark_bind;
        bool wm_fps    = true;
        bool wm_ping   = true;
        bool wm_server = true;
        bool wm_nick   = true;
        bool wm_time   = true;

        bool  keystrokes = false;
        keybind keystrokes_bind;
        bool  ks_mouse   = true;
        float ks_scale   = 1.f;

        bool  crosshair          = false;
        keybind crosshair_bind;
        int   crosshair_style    = 0; // Cross, Dot, Circle, Cross + dot
        float crosshair_size     = 10.f;
        float crosshair_gap      = 4.f;
        float crosshair_thickness = 1.5f;
        bool  crosshair_outline  = true;
        ImU32 crosshair_color    = colors::rgb(0xFFFFFF);
        bool  hide_default_crosshair = false;

        bool  fov              = false;
        keybind fov_bind;
        float fov_value        = 90.f;
        bool  viewmodel_fov    = false;
        float viewmodel_fov_value = 68.f;

        bool  fullbright = false;
        keybind fullbright_bind;

        bool  jumpcircle       = false;
        keybind jumpcircle_bind;
        ImU32 jumpcircle_color = colors::rgb(config::accent);

        bool  killeffect  = false;
        keybind killeffect_bind;
        bool  targethud   = false;
        keybind targethud_bind;
        bool  thud_armor  = true;
        bool  thud_dist   = true;

        bool  minimap          = false;
        keybind minimap_bind;
        float minimap_size     = 190.f;
        float minimap_range    = 2400.f;
        bool  minimap_rotate   = false;
        bool  minimap_geometry = true;
        bool  minimap_entities = true;
    };

    void render(const rect& content, state& s);
}
