
// ================================================================================
// Telegram bot: t.me/imguisource_bot
// Telegram channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Telegram channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "pages/movement_page.h"
#include "helpers/widgets.h"

namespace movement_page
{
    namespace
    {
        using widgets::card_end;

        void draw_speedhack(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Speedhack", "Section description", c, &s.speed);
            widgets::key_row("Toggle bind", &s.speed_bind.key, body, &s.speed_bind.mode);
            widgets::key_row("Key", &s.speed_key, body, &s.speed_key_mode);
            widgets::slider_row("Speed", &s.speed_value, 100.f, 500.f, "%.0f%%", body, 10.f);
            widgets::end_card(c, body);
        }

        void draw_noclip(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Noclip", "Section description", c, &s.noclip);
            widgets::key_row("Toggle bind", &s.noclip_bind.key, body, &s.noclip_bind.mode);
            widgets::key_row("Key", &s.noclip_key, body, &s.noclip_key_mode);
            widgets::slider_row("Speed", &s.noclip_speed, 2.f, 60.f, "%.0f m/s", body);
            widgets::slider_row("Vertical speed", &s.noclip_vertical, 2.f, 60.f, "%.0f m/s", body);
            widgets::end_card(c, body, card_end::fill);
        }

        void draw_jump(widgets::column& c, state& s)
        {
            static const char* mode_items[] = { "Normal", "Legit" };
            rect body = widgets::begin_card("Jump", "Auto jump while holding Space", c, &s.jump);
            widgets::key_row("Toggle bind", &s.jump_bind.key, body, &s.jump_bind.mode);
            widgets::check_row("Bunny hop", &s.bunny_hop, body);
            widgets::segment_row("Mode", &s.bhop_mode, mode_items, IM_ARRAYSIZE(mode_items), body);
            widgets::check_row("Disable in noclip", &s.bhop_disable_noclip, body);
            widgets::check_row("Disable in vehicle", &s.bhop_disable_vehicle, body);
            widgets::check_row("No fall damage", &s.no_fall, body);
            widgets::slider_row("Jump height", &s.jump_height, 100.f, 500.f, "%.0f%%", body, 10.f);
            widgets::end_card(c, body);
        }

        void draw_sprint(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Sprint", "Section description", c, &s.sprint);
            widgets::key_row("Toggle bind", &s.sprint_bind.key, body, &s.sprint_bind.mode);
            widgets::check_row("Auto sprint", &s.auto_sprint, body);
            widgets::check_row("Infinite stamina", &s.infinite_stamina, body);
            widgets::check_row("No slowdown", &s.no_slowdown, body);
            widgets::end_card(c, body, card_end::fill);
        }

        void draw_autostrafe(widgets::column& c, state& s)
        {
            static const char* mode_items[] = { "Legit", "Normal", "Rage" };
            rect body = widgets::begin_card("Autostrafe", "Source air acceleration assistant", c, &s.autostrafe);
            widgets::key_row("Toggle bind", &s.strafe_bind.key, body, &s.strafe_bind.mode);
            widgets::segment_row("Mode", &s.strafe_mode, mode_items, IM_ARRAYSIZE(mode_items), body);
            widgets::end_card(c, body);
        }
    }

    void render(const rect& content, state& s)
    {
        widgets::page p = widgets::begin_page("movement", content);
        draw_speedhack(p.left, s);
        draw_noclip(p.left, s);
        draw_autostrafe(p.left, s);
        draw_jump(p.right, s);
        draw_sprint(p.right, s);
        widgets::end_page(p);
    }
}
