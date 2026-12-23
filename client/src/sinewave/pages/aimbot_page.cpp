
// ================================================================================
// Бот с сурсами: @imguisource_bot
// Основной канал (ImGui Source): @ImGui_Source_FIXNEY
// Дополнительный канал (shit src 🧨): @il2cpp_src
// ================================================================================

#include "pages/aimbot_page.h"
#include "helpers/widgets.h"

namespace aimbot_page
{
    namespace
    {
        using widgets::card_end;

        const char* hitbox_items[]   = { "Head", "Chest", "Arms", "Legs" };
        const char* priority_items[] = { "Crosshair", "Distance", "Health" };
        const char* trigger_target_items[] = { "Players", "NPCs" };
        const char* trigger_ignore_items[] = { "Teammates", "Immortals", "Noclip", "Admins" };

        void draw_aimbot(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Aimbot", "Section description", c, &s.enabled);
            widgets::key_row("Toggle bind", &s.enabled_bind.key, body, &s.enabled_bind.mode);
            widgets::key_row("Aim key", &s.key, body, &s.key_mode);
            widgets::slider_row("FOV size", &s.fov, 10.f, 500.f, "%.0f px", body, 5.f);
            widgets::slider_row("Smoothing", &s.smoothing, 1.f, 30.f, "%.0f", body);
            widgets::check_row("No recoil", &s.norecoil, body);
            widgets::check_row("No spread", &s.nospread, body);
            widgets::check_row("Silent aim", &s.silent_aim, body);
            widgets::check_row("Projectile lead", &s.projectile_aim, body);
            widgets::check_row("Humanize (curves)", &s.humanize, body);
            widgets::slider_row("Curve strength", &s.humanize_curve, 0.f, 5.f, "%.1f", body, 0.1f);
            widgets::check_row("Backtrack", &s.backtrack, body);
            widgets::slider_row("Backtrack window", &s.backtrack_ms, 20.f, 200.f, "%.0f ms", body, 5.f);
            widgets::end_card(c, body);
        }

        void draw_triggerbot(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Triggerbot", "Automatic attack on crosshair targets", c, &s.trigger);
            widgets::key_row("Toggle bind", &s.trigger_bind.key, body, &s.trigger_bind.mode);
            widgets::multi_row("Attack targets", s.trigger_targets, trigger_target_items,
                               IM_ARRAYSIZE(trigger_target_items), body);
            widgets::slider_row("Delay", &s.trigger_delay, 0.f, 1000.f, "%.0f ms", body, 10.f);
            widgets::check_row("Hold on automatic weapons", &s.trigger_hold_auto, body);
            widgets::check_row("Smart melee range", &s.trigger_smart_melee, body);
            widgets::multi_row("Do not attack", s.trigger_ignore, trigger_ignore_items,
                               IM_ARRAYSIZE(trigger_ignore_items), body);
            widgets::end_card(c, body, card_end::fill);
        }

        void draw_target(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Target", "Section description", c);
            widgets::multi_row("Hitboxes", s.hitboxes, hitbox_items, IM_ARRAYSIZE(hitbox_items), body);
            widgets::combo_row("Priority", &s.priority, priority_items, IM_ARRAYSIZE(priority_items), body);
            widgets::slider_row("Max distance", &s.max_distance, 10.f, 300.f, "%.0f m", body, 5.f);
            widgets::end_card(c, body);
        }

        void draw_checks(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Checks", "Section description", c);
            widgets::check_row("Visible check", &s.visible_check, body);
            widgets::check_row("Team check", &s.team_check, body);
            widgets::check_row("Ignore knocked", &s.ignore_knocked, body);
            widgets::check_row("Prediction", &s.prediction, body);
            widgets::end_card(c, body, card_end::fill);
        }
    }

    void render(const rect& content, state& s)
    {
        widgets::page p = widgets::begin_page("aimbot", content);
        draw_triggerbot(p.left, s);
        draw_aimbot(p.left, s);
        draw_target(p.right, s);
        draw_checks(p.right, s);
        widgets::end_page(p);
    }
}
