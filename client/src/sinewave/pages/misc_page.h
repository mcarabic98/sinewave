#pragma once
#include "helpers/bind_menu.h"
#include "helpers/rect.h"
#include "imgui.h"

namespace misc_page
{
    struct state
    {
        bool  thirdperson          = false;
        keybind thirdperson_bind;
        float thirdperson_distance = 110.f;
        bool  thirdperson_collision = true;

        bool  freecam       = false;
        keybind freecam_bind;
        float freecam_speed = 12.f;

        bool  notifications       = false;
        keybind notifications_bind;
        bool  notify_spectators   = true;
        bool  notify_damage       = true;
        bool  notify_kills        = true;

        bool  screengrab_bypass = false;
        keybind screengrab_bind;
        bool  bind_list         = false;

        bool  arraylist         = true;
        bool  arraylist_details = true;
        float arraylist_scale   = 1.f;
        float arraylist_opacity = 100.f;
    };

    void render(const rect& content, state& s);
}
