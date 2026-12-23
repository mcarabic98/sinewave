#include "pages/visuals_page.h"
#include "helpers/widgets.h"

namespace visuals_page
{
    namespace
    {
        using widgets::card_end;

        void draw_watermark(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Watermark", "FPS, ping, server, nick and time", c, &s.watermark);
            widgets::key_row("Toggle bind", &s.watermark_bind.key, body, &s.watermark_bind.mode);
            widgets::check_row("FPS", &s.wm_fps, body);
            widgets::check_row("Ping", &s.wm_ping, body);
            widgets::check_row("Server", &s.wm_server, body);
            widgets::check_row("Nickname", &s.wm_nick, body);
            widgets::check_row("Time", &s.wm_time, body);
            widgets::end_card(c, body);
        }

        void draw_crosshair(widgets::column& c, state& s)
        {
            static const char* style_items[] = { "Cross", "Dot", "Circle", "Cross + dot" };
            rect body = widgets::begin_card("Crosshair", "Custom crosshair drawn by the client", c, &s.crosshair);
            widgets::key_row("Toggle bind", &s.crosshair_bind.key, body, &s.crosshair_bind.mode);
            widgets::segment_row("Style", &s.crosshair_style, style_items, IM_ARRAYSIZE(style_items), body);
            widgets::slider_row("Size", &s.crosshair_size, 2.f, 30.f, "%.0f px", body);
            widgets::slider_row("Gap", &s.crosshair_gap, 0.f, 20.f, "%.0f px", body);
            widgets::slider_row("Thickness", &s.crosshair_thickness, 1.f, 5.f, "%.1f px", body, 0.5f);
            widgets::check_row("Outline", &s.crosshair_outline, body);
            widgets::color_row("Color", &s.crosshair_color, body, false);
            widgets::check_row("Hide game crosshair", &s.hide_default_crosshair, body);
            widgets::end_card(c, body);
        }

        void draw_keystrokes(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Keystrokes", "Display WASD, Space and mouse buttons", c, &s.keystrokes);
            widgets::key_row("Toggle bind", &s.keystrokes_bind.key, body, &s.keystrokes_bind.mode);
            widgets::slider_row("Scale", &s.ks_scale, 0.7f, 1.6f, "%.2fx", body, 0.05f);
            widgets::check_row("Mouse buttons", &s.ks_mouse, body);
            widgets::end_card(c, body);
        }

        void draw_fov(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("FOV", "View and viewmodel field of view", c, &s.fov);
            widgets::key_row("Toggle bind", &s.fov_bind.key, body, &s.fov_bind.mode);
            widgets::slider_row("World FOV", &s.fov_value, 60.f, 140.f, "%.0f", body);
            widgets::check_row("Viewmodel FOV", &s.viewmodel_fov, body);
            widgets::slider_row("Model FOV", &s.viewmodel_fov_value, 40.f, 120.f, "%.0f", body);
            widgets::end_card(c, body);
        }

        void draw_effects(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Effects", "Visual feedback and target info", c);
            widgets::check_row("Jump circle", &s.jumpcircle, body, &s.jumpcircle_color);
            widgets::key_row("Jump circle bind", &s.jumpcircle_bind.key, body, &s.jumpcircle_bind.mode);
            widgets::check_row("Kill effect", &s.killeffect, body);
            widgets::key_row("Kill effect bind", &s.killeffect_bind.key, body, &s.killeffect_bind.mode);
            widgets::check_row("Target HUD", &s.targethud, body);
            widgets::key_row("Target HUD bind", &s.targethud_bind.key, body, &s.targethud_bind.mode);
            widgets::check_row("Target armor", &s.thud_armor, body);
            widgets::check_row("Target distance", &s.thud_dist, body);
            widgets::end_card(c, body, card_end::fill);
        }

        void draw_misc_visual(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("World", "Scene lighting", c);
            widgets::check_row("Fullbright", &s.fullbright, body);
            widgets::key_row("Fullbright bind", &s.fullbright_bind.key, body, &s.fullbright_bind.mode);
            widgets::end_card(c, body, card_end::fill);
        }

        void draw_minimap(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Minimap", "Entities and map geometry", c, &s.minimap);
            widgets::key_row("Toggle bind", &s.minimap_bind.key, body, &s.minimap_bind.mode);
            widgets::slider_row("Size", &s.minimap_size, 120.f, 280.f, "%.0f px", body, 5.f);
            widgets::slider_row("Range", &s.minimap_range, 800.f, 5000.f, "%.0f", body, 50.f);
            widgets::check_row("Rotate with view", &s.minimap_rotate, body);
            widgets::check_row("Map geometry", &s.minimap_geometry, body);
            widgets::check_row("Entities", &s.minimap_entities, body);
            widgets::end_card(c, body);
        }
    }

    void render(const rect& content, state& s)
    {
        widgets::page p = widgets::begin_page("visuals", content);
        draw_watermark(p.left, s);
        draw_crosshair(p.left, s);
        draw_keystrokes(p.right, s);
        draw_fov(p.right, s);
        draw_effects(p.right, s);
        draw_minimap(p.right, s);
        draw_misc_visual(p.left, s);
        widgets::end_page(p);
    }
}
