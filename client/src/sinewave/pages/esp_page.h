#pragma once
#include "helpers/bind_menu.h"
#include "helpers/rect.h"
#include "theme/colors.h"
#include "imgui.h"

namespace esp_page
{
    // Anchor relative to the ESP box: (0,0) top-left, (1,1) bottom-right.
    struct anchor
    {
        float x = 0.5f;
        float y = 0.0f;
    };

    // Reference size of the preview box. Coordinates inside the box scale with
    // the real box; coordinates outside keep a constant pixel spacing so labels
    // never collapse on top of each other when a distant target box is small.
    inline constexpr float kRefBoxWidth = 82.f;
    inline constexpr float kRefBoxHeight = 130.f;

    inline ImU32 health_fraction_color(float frac)
    {
        if (frac >= 0.75f)
            return colors::rgb(0x2ECC71);
        if (frac >= 0.5f)
            return colors::rgb(0xF1C40F);
        if (frac >= 0.25f)
            return colors::rgb(0xE67E22);
        return colors::rgb(0xE74C3C);
    }

    inline ImVec2 anchor_to_screen(const anchor& a, const rect& box)
    {
        float x;
        if (a.x < 0.f)
            x = box.min.x + a.x * kRefBoxWidth;
        else if (a.x > 1.f)
            x = box.max.x + (a.x - 1.f) * kRefBoxWidth;
        else
            x = box.min.x + a.x * box.width();

        float y;
        if (a.y < 0.f)
            y = box.min.y + a.y * kRefBoxHeight;
        else if (a.y > 1.f)
            y = box.max.y + (a.y - 1.f) * kRefBoxHeight;
        else
            y = box.min.y + a.y * box.height();
        return ImVec2(x, y);
    }

    inline anchor anchor_from_screen(ImVec2 p, const rect& box)
    {
        anchor a;
        if (p.x < box.min.x && kRefBoxWidth > 0.001f)
            a.x = (p.x - box.min.x) / kRefBoxWidth;
        else if (p.x > box.max.x && kRefBoxWidth > 0.001f)
            a.x = 1.f + (p.x - box.max.x) / kRefBoxWidth;
        else if (box.width() > 0.001f)
            a.x = (p.x - box.min.x) / box.width();
        else
            a.x = 0.5f;

        if (p.y < box.min.y && kRefBoxHeight > 0.001f)
            a.y = (p.y - box.min.y) / kRefBoxHeight;
        else if (p.y > box.max.y && kRefBoxHeight > 0.001f)
            a.y = 1.f + (p.y - box.max.y) / kRefBoxHeight;
        else if (box.height() > 0.001f)
            a.y = (p.y - box.min.y) / box.height();
        else
            a.y = 0.5f;
        return a;
    }

    struct state
    {
        bool  enabled = false;
        keybind enabled_bind;
        bool  show[2] = { true, true };  // Players, NPCs

        int   box_type = 0;              // 0 = 2D Full, 1 = 2D Corners, 2 = 3D
        bool  box = true;
        ImU32 box_color = colors::rgb(config::accent);
        bool  outline = true;
        ImU32 outline_color = colors::rgb(0x000000);
        bool  filled = false;
        ImU32 filled_color = colors::rgb(config::accent, 0.2f);
        bool  photo_fill = true;
        bool  dormant = true;

        bool  health_bar = true;
        ImU32 health_bar_color = colors::rgb(0x5BE37D);
        bool  health_bar_dynamic = true;
        bool  armor_bar = true;
        ImU32 armor_bar_color = colors::rgb(0x4DA6FF);
        int   bar_ticks_index = 0;       // 0 = off, 1 = 5 ticks, 2 = 10 ticks
        bool  team_check = true;
        bool  thin_box = true;

        bool  entity_esp = false;
        ImU32 entity_color = colors::rgb(0xF6C06A);

        bool  chams = false;
        keybind chams_bind;
        bool  chams_players = true;
        bool  chams_npcs = true;
        bool  chams_entities = false;
        bool  chams_hands = false;
        ImU32 chams_color = colors::rgb(0xFFFFFF);

        bool  xray = false;
        keybind xray_bind;
        float xray_opacity = 35.f;
        ImU32 xray_color = colors::rgb(0x6FE3FF);

        // 0..4 = no distance limit; 5..20000 = max distance in meters.
        float max_distance = 0.f;

        bool  name = true;
        ImU32 name_color = colors::rgb(0xFFFFFF);
        bool  distance = true;
        ImU32 distance_color = colors::rgb(0xB4B8C2);
        bool  weapon = true;
        ImU32 weapon_color = colors::rgb(0x4DA6FF);
        bool  health_text = false;
        ImU32 health_text_color = colors::rgb(0x5BE37D);
        bool  armor_text = false;
        ImU32 armor_text_color = colors::rgb(0x4DA6FF);
        bool  text_outline = true;

        bool  flags = true;
        bool  flag_staff = true;
        bool  flag_god = true;
        bool  flag_demigod = true;
        bool  flag_noclip = true;
        bool  flag_vehicle = true;
        bool  flag_onfire = true;
        bool  flag_frozen = true;

        // Draggable layout anchors (preview page and in-game ESP share these).
        anchor pos_name{ 0.5f, -0.16f };
        anchor pos_weapon{ 0.5f, 1.23f };
        anchor pos_distance{ 0.5f, 1.08f };
        anchor pos_health_text{ 0.5f, 1.38f };
        anchor pos_armor_text{ 0.5f, 1.53f };
        anchor pos_health_bar{ -0.10f, 0.0f };
        anchor pos_armor_bar{ -0.18f, 0.0f };
        anchor pos_flags{ 1.06f, 0.0f };
    };

    void render(const rect& content, state& s);
}
