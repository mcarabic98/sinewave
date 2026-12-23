#include "pages/misc_page.h"
#include "app/arraylist.h"
#include "helpers/widgets.h"

namespace misc_page
{
    namespace
    {
        using widgets::card_end;

        void draw_camera(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Thirdperson", "Detached third-person camera", c, &s.thirdperson);
            widgets::key_row("Toggle bind", &s.thirdperson_bind.key, body, &s.thirdperson_bind.mode);
            widgets::slider_row("Distance", &s.thirdperson_distance, 40.f, 300.f, "%.0f", body, 5.f);
            widgets::check_row("Camera collision", &s.thirdperson_collision, body);
            widgets::end_card(c, body);
        }

        void draw_freecam(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Freecam", "Fly the camera away from the player", c, &s.freecam);
            widgets::key_row("Toggle bind", &s.freecam_bind.key, body, &s.freecam_bind.mode);
            widgets::slider_row("Speed", &s.freecam_speed, 2.f, 60.f, "%.0f m/s", body);
            widgets::end_card(c, body);
        }

        void draw_notifications(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Notifications", "On-screen event alerts", c, &s.notifications);
            widgets::key_row("Toggle bind", &s.notifications_bind.key, body, &s.notifications_bind.mode);
            widgets::check_row("Spectators", &s.notify_spectators, body);
            widgets::check_row("Damage dealt / taken", &s.notify_damage, body);
            widgets::check_row("Kills / deaths", &s.notify_kills, body);
            widgets::end_card(c, body);
        }

        void draw_security(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Misc", "Client utilities", c);
            widgets::check_row("Screengrab bypass", &s.screengrab_bypass, body);
            widgets::key_row("Screengrab bind", &s.screengrab_bind.key, body, &s.screengrab_bind.mode);
            widgets::check_row("Bind list HUD", &s.bind_list, body);
            widgets::end_card(c, body);
        }

        void draw_arraylist(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Array list", "Active module list (top-right, draggable)", c, &s.arraylist);
            widgets::check_row("Show details", &s.arraylist_details, body);
            widgets::slider_row("Scale", &s.arraylist_scale, 0.75f, 1.5f, "%.2fx", body, 0.05f);
            widgets::slider_row("Opacity", &s.arraylist_opacity, 25.f, 100.f, "%.0f%%", body, 5.f);
            rect row = body.cut_top(28.f);
            if (widgets::button("Reset position", row.align_left(ImVec2(160.f, 24.f))))
                arraylist::reset_position();
            widgets::end_card(c, body, card_end::fill);
        }
    }

    void render(const rect& content, state& s)
    {
        widgets::page p = widgets::begin_page("misc", content);
        draw_camera(p.left, s);
        draw_freecam(p.left, s);
        draw_security(p.left, s);
        draw_notifications(p.right, s);
        draw_arraylist(p.right, s);
        widgets::end_page(p);
    }
}
