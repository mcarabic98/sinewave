#include "pages/esp_page.h"

#include "app/gui.h"
#include "core/preview_capture.h"
#include "features/esp.hpp"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/widgets.h"
#include "theme/layout.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <vector>

namespace esp_page
{
    namespace
    {
        using widgets::card_end;

        constexpr float kMinDistance = 5.f;
        constexpr float kMaxDistance = 20000.f;
        constexpr float kUnlimitedZone = 0.06f;
        constexpr float kPreviewWidth = 230.f;
        constexpr float kPreviewHeight = 270.f;

        float distance_to_t(float value)
        {
            if (value < kMinDistance)
                return 0.f;
            const float ratio = std::clamp(value, kMinDistance, kMaxDistance) / kMinDistance;
            const float u = std::log(ratio) / std::log(kMaxDistance / kMinDistance);
            return kUnlimitedZone + (1.f - kUnlimitedZone) * std::clamp(u, 0.f, 1.f);
        }

        float t_to_distance(float t)
        {
            if (t < kUnlimitedZone)
                return 0.f;
            const float u = (t - kUnlimitedZone) / (1.f - kUnlimitedZone);
            const float raw = kMinDistance * std::pow(kMaxDistance / kMinDistance, std::clamp(u, 0.f, 1.f));
            const float step = raw < 100.f ? 1.f : 5.f;
            return std::clamp(std::round(raw / step) * step, kMinDistance, kMaxDistance);
        }

        void distance_row(rect& body, float* value)
        {
            ImDrawList* dl    = ImGui::GetWindowDrawList();
            const rect  row   = body.cut_top(layout::slider_h);
            const rect  words = rect::from_size(row.min + ImVec2(0.f, 6.f), ImVec2(row.width(), 20.f));
            const rect  track = rect::from_size(row.min + ImVec2(0.f, 36.f), ImVec2(row.width(), 4.f));

            bool hovered = false, held = false;
            widgets::pressable("Max distance", rect(ImVec2(row.min.x - 6.f, words.max.y),
                                                     ImVec2(row.max.x + 6.f, row.max.y)), &hovered, &held);
            if (hovered || held)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

            constexpr float ring = 7.f;
            if (held)
            {
                const float t = ImSaturate((ImGui::GetIO().MousePos.x - track.min.x - ring) /
                                           (track.width() - ring * 2.f));
                *value = t_to_distance(t);
            }

            const float hover = hovered || held ? 1.f : 0.f;
            const float fill  = distance_to_t(*value);
            char text[32];
            if (*value < kMinDistance)
                std::snprintf(text, sizeof(text), "No limit");
            else
                std::snprintf(text, sizeof(text), "%.0f m", *value);

            draw::text(dl, fonts::body(), words, widgets::faded(colors::text), "Max distance");
            draw::text(dl, fonts::body(), words, widgets::faded(colors::text), text, 1.f);

            const ImVec2 knob(track.min.x + ring + (track.width() - ring * 2.f) * fill, track.center().y);
            dl->AddRectFilled(track.min, track.max, widgets::faded(colors::track), 2.f);
            const float zone_x = track.min.x + ring + (track.width() - ring * 2.f) * kUnlimitedZone;
            dl->AddRectFilled(ImVec2(zone_x, track.min.y - 1.f), ImVec2(zone_x + 1.f, track.max.y + 1.f),
                              widgets::faded(colors::with_alpha(colors::white, 0.25f)));
            if (fill > 0.001f)
                dl->AddRectFilled(track.min, ImVec2(knob.x, track.max.y), widgets::faded(colors::accent()), 2.f);
            dl->AddCircleFilled(knob, ring + hover, widgets::faded(colors::white), 32);
            dl->AddCircleFilled(knob, ring - 3.f, widgets::faded(colors::ink), 32);
        }

        void styled_text(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 color, const char* text, bool outline)
        {
            const ImVec2 floored = ImFloor(pos);
            if (outline)
            {
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if (dx != 0 || dy != 0)
                            dl->AddText(font, font->LegacySize, floored + ImVec2((float)dx, (float)dy),
                                        IM_COL32(0, 0, 0, 235), text);
            }
            else
            {
                dl->AddText(font, font->LegacySize, floored + ImVec2(1.f, 1.f), IM_COL32(0, 0, 0, 210), text);
            }
            dl->AddText(font, font->LegacySize, floored, color, text);
        }

        void shadow_text(ImDrawList* dl, ImFont* font, ImVec2 center, ImU32 color, const char* text, bool outline)
        {
            const ImVec2 size = draw::measure(font, text);
            styled_text(dl, font, ImFloor(center - size * 0.5f), color, text, outline);
        }

        int bar_tick_count(const state& s) { return s.bar_ticks_index == 1 ? 5 : s.bar_ticks_index == 2 ? 10 : 0; }

        struct flag_line
        {
            const char* label;
            ImU32       color;
        };

        std::vector<flag_line> sample_flags(const state& s)
        {
            std::vector<flag_line> lines;
            if (!s.flags)
                return lines;
            if (s.flag_staff)
                lines.push_back({ "STAFF", colors::rgb(0xFF6220) });
            if (s.flag_demigod)
                lines.push_back({ "DEMI-GOD", colors::rgb(0x96FFB4) });
            if (s.flag_god)
                lines.push_back({ "GOD MODE", colors::rgb(0xFFFF9B) });
            if (s.flag_noclip)
                lines.push_back({ "NOCLIP", colors::rgb(0xFF5C5C) });
            if (s.flag_vehicle)
                lines.push_back({ "IN VEHICLE", colors::rgb(0xFF5C5C) });
            if (s.flag_onfire)
                lines.push_back({ "ON FIRE", colors::rgb(0xF28C33) });
            if (s.flag_frozen)
                lines.push_back({ "FROZEN", colors::rgb(0x0069FF) });
            return lines;
        }

        void draw_preview_box(ImDrawList* dl, const rect& box, const state& s)
        {
            auto line = [&](ImVec2 a, ImVec2 b) {
                if (s.outline)
                    dl->AddLine(a, b, s.outline_color, 3.2f);
                dl->AddLine(a, b, s.box_color, 1.5f);
            };

            if (s.box_type == 2)
            {
                const rect back = box.offset(ImVec2(15.f, -11.f));
                line(box.min, back.min);
                line(ImVec2(box.max.x, box.min.y), ImVec2(back.max.x, back.min.y));
                line(ImVec2(box.min.x, box.max.y), ImVec2(back.min.x, back.max.y));
                line(box.max, back.max);

                auto outline_rect = [&](const rect& r, float thickness, ImU32 color) {
                    dl->AddLine(r.min, ImVec2(r.max.x, r.min.y), color, thickness);
                    dl->AddLine(ImVec2(r.max.x, r.min.y), r.max, color, thickness);
                    dl->AddLine(r.max, ImVec2(r.min.x, r.max.y), color, thickness);
                    dl->AddLine(ImVec2(r.min.x, r.max.y), r.min, color, thickness);
                };
                if (s.outline)
                {
                    outline_rect(box, 3.2f, s.outline_color);
                    outline_rect(back, 3.2f, s.outline_color);
                }
                outline_rect(box, 1.5f, s.box_color);
                outline_rect(back, 1.5f, colors::with_alpha(s.box_color, 0.7f));
                return;
            }

            if (s.box_type == 1)
            {
                const float len = std::clamp(std::min(box.width(), box.height()) * 0.22f, 6.f, 20.f);
                auto corner = [&](ImVec2 p, float sx, float sy) {
                    line(p, ImVec2(p.x + sx * len, p.y));
                    line(p, ImVec2(p.x, p.y + sy * len));
                };
                corner(box.min, 1.f, 1.f);
                corner(ImVec2(box.max.x, box.min.y), -1.f, 1.f);
                corner(ImVec2(box.min.x, box.max.y), 1.f, -1.f);
                corner(box.max, -1.f, -1.f);
                return;
            }

            if (!s.box)
                return;
            if (s.outline)
                dl->AddRect(box.min, box.max, s.outline_color, 0.f, 0, 3.5f);
            dl->AddRect(box.min, box.max, s.box_color, 0.f, 0, 1.5f);
        }

        struct preview_item
        {
            int     id = 0;
            rect    bounds{};
            anchor* anchor = nullptr;
            int     kind = 0; // 0 = centered text, 1 = bar, 2 = left-top flags block
            ImVec2  item_size{};
            bool    hovered = false;
            bool    active = false;
        };

        const std::vector<anchor>& anchor_presets(int id)
        {
            static const std::vector<anchor> name_presets = {
                { 0.5f, -0.16f }, { 0.5f, 0.05f }, { 0.5f, 1.08f }, { 1.06f, 0.0f },
            };
            static const std::vector<anchor> weapon_presets = {
                { 0.5f, 1.23f }, { 0.5f, 1.08f }, { 0.5f, 1.38f }, { 0.5f, 0.05f }, { 0.5f, -0.16f },
            };
            static const std::vector<anchor> distance_presets = {
                { 0.5f, 1.08f }, { 0.5f, 1.23f }, { 0.5f, 1.38f }, { 0.5f, 1.53f }, { 0.5f, -0.16f },
            };
            static const std::vector<anchor> health_text_presets = {
                { 0.5f, 1.38f }, { 0.5f, 1.53f }, { 0.5f, 1.08f }, { 0.5f, 0.05f }, { 0.5f, -0.16f },
            };
            static const std::vector<anchor> armor_text_presets = {
                { 0.5f, 1.53f }, { 0.5f, 1.38f }, { 0.5f, 1.23f }, { 0.5f, 1.08f }, { 0.5f, 0.05f },
            };
            static const std::vector<anchor> health_bar_presets = {
                { -0.10f, 0.0f }, { 0.02f, 0.0f }, { 0.98f, 0.0f }, { 1.04f, 0.0f }, { 1.12f, 0.0f },
            };
            static const std::vector<anchor> armor_bar_presets = {
                { -0.18f, 0.0f }, { -0.10f, 0.0f }, { 0.02f, 0.0f }, { 0.98f, 0.0f }, { 1.04f, 0.0f },
            };
            static const std::vector<anchor> flags_presets = {
                { 1.06f, 0.0f }, { 1.06f, 0.5f }, { -0.06f, 0.0f },
            };
            switch (id)
            {
            case 0: return name_presets;
            case 1: return weapon_presets;
            case 2: return distance_presets;
            case 3: return health_text_presets;
            case 4: return armor_text_presets;
            case 5: return health_bar_presets;
            case 6: return armor_bar_presets;
            default: return flags_presets;
            }
        }

        void draw_preview_background(ImDrawList* dl, const rect& view)
        {
            dl->AddRectFilledMultiColor(view.min, view.max,
                                        colors::rgb(0x10141C), colors::rgb(0x151B25),
                                        colors::rgb(0x0D1117), colors::rgb(0x121821));
            dl->PushClipRect(view.min, view.max, true);
            constexpr float step = 24.f;
            for (float x = view.min.x + step; x < view.max.x; x += step)
                dl->AddLine(ImVec2(x, view.min.y), ImVec2(x, view.max.y), IM_COL32(255, 255, 255, 8), 1.f);
            for (float y = view.min.y + step; y < view.max.y; y += step)
                dl->AddLine(ImVec2(view.min.x, y), ImVec2(view.max.x, y), IM_COL32(255, 255, 255, 8), 1.f);
            dl->AddRectFilledMultiColor(ImVec2(view.min.x, view.max.y - 70.f), view.max,
                                        IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0),
                                        colors::accent(0.10f), colors::accent(0.10f));
            dl->PopClipRect();
        }

        void draw_preview(widgets::column& c, state& s, const rect& visible_area)
        {
            rect body = widgets::begin_card("ESP Preview", "Drag labels and bars; snaps to presets", c);

            const rect area = body.cut_top(kPreviewHeight);
            const rect view = area.align_center(ImVec2(kPreviewWidth, kPreviewHeight));
            ImDrawList* dl = ImGui::GetWindowDrawList();

            // The live VGUI model panel is positioned from the game thread, so
            // while the menu/preview is moving it would trail the card by a tick.
            // Hide the panel during motion and show the last captured frame in
            // the card instead; it then moves with ImGui at full frame rate.
            static rect last_view{};
            static bool have_last_view = false;
            const bool moving = have_last_view &&
                (std::fabs(view.min.x - last_view.min.x) > 0.25f ||
                 std::fabs(view.min.y - last_view.min.y) > 0.25f ||
                 std::fabs(view.max.x - last_view.max.x) > 0.25f ||
                 std::fabs(view.max.y - last_view.max.y) > 0.25f);
            last_view = view;
            have_last_view = true;

            const bool fully_visible = gui::is_open() &&
                view.min.x >= visible_area.min.x - 1.f && view.max.x <= visible_area.max.x + 1.f &&
                view.min.y >= visible_area.min.y - 1.f && view.max.y <= visible_area.max.y + 1.f;
            if (!fully_visible)
            {
                // Do not leave the VGUI model panel floating over the game when
                // the preview is scrolled out of the page or the menu is closing.
                draw_preview_background(dl, view);
                widgets::end_card(c, body);
                return;
            }

            if (!moving)
            {
                preview_capture::submit_panel(true, static_cast<int>(view.min.x), static_cast<int>(view.min.y),
                                              static_cast<int>(kPreviewWidth), static_cast<int>(kPreviewHeight));
            }

            dl->PushClipRect(view.min, view.max, true);

            draw_preview_background(dl, view);
            const ImTextureID live = sinewave::features::Esp::instance().preview_ready()
                                         ? preview_capture::texture_id()
                                         : (ImTextureID)0;
            if (live)
                dl->AddImage(live, view.min, view.max);

            constexpr float box_w = 82.f;
            constexpr float box_h = 130.f;
            const rect box(ImVec2(view.center().x - box_w * 0.5f, view.min.y + 45.f),
                           ImVec2(view.center().x + box_w * 0.5f, view.min.y + 45.f + box_h));

            draw_preview_box(dl, box, s);

            auto anchor_point = [&](const anchor& a) {
                return anchor_to_screen(a, box);
            };

            ImFont* font = fonts::caption();
            constexpr float bar_w = 4.f;

            struct preview_text_info
            {
                int          id;
                bool         enabled;
                const char*  text;
                ImU32        color;
                anchor*      pos;
            };
            preview_text_info texts[5] = {
                { 0, s.name, "male_07", s.name_color, &s.pos_name },
                { 1, s.weapon, "SMG", s.weapon_color, &s.pos_weapon },
                { 2, s.distance, "12 m", s.distance_color, &s.pos_distance },
                { 3, s.health_text, "HP 100", s.health_text_color, &s.pos_health_text },
                { 4, s.armor_text, "AP 50", s.armor_text_color, &s.pos_armor_text },
            };

            std::vector<preview_item> items;
            items.reserve(9);
            for (int i = 0; i < 5; ++i)
            {
                const preview_text_info& t = texts[i];
                if (!t.enabled || font == nullptr)
                    continue;
                const ImVec2 size = draw::measure(font, t.text);
                const ImVec2 center = anchor_point(*t.pos);
                rect bounds(center - size * 0.5f - ImVec2(3.f, 2.f), center + size * 0.5f + ImVec2(3.f, 2.f));
                items.push_back({ t.id, bounds, t.pos, 0, size, false, false });
            }

            auto add_bar_item = [&](int id, bool enabled, anchor* pos) {
                if (!enabled)
                    return;
                const ImVec2 p = anchor_point(*pos);
                rect bounds(ImVec2(p.x - 3.f, p.y), ImVec2(p.x + bar_w + 4.f, p.y + box.height()));
                items.push_back({ id, bounds, pos, 1, ImVec2(bar_w, box.height()), false, false });
            };
            add_bar_item(5, s.health_bar, &s.pos_health_bar);
            add_bar_item(6, s.armor_bar, &s.pos_armor_bar);

            const std::vector<flag_line> preview_flags = sample_flags(s);
            const float flag_line_h = font != nullptr ? draw::measure(font, "Ag").y + 1.f : 0.f;
            ImVec2 flags_size{};
            if (font != nullptr && !preview_flags.empty())
            {
                for (const flag_line& line : preview_flags)
                    flags_size.x = std::max(flags_size.x, draw::measure(font, line.label).x);
                flags_size.y = flag_line_h * (float)preview_flags.size();
                const ImVec2 p = anchor_point(s.pos_flags);
                rect bounds(ImVec2(p.x - 3.f, p.y - 2.f), ImVec2(p.x + flags_size.x + 3.f, p.y + flags_size.y + 2.f));
                items.push_back({ 7, bounds, &s.pos_flags, 2, flags_size, false, false });
            }

            static int active_id = -1;
            const ImGuiIO& io = ImGui::GetIO();
            const bool mouse_down = ImGui::IsMouseDown(ImGuiMouseButton_Left);
            if (!mouse_down)
                active_id = -1;

            for (preview_item& item : items)
            {
                char id[32];
                std::snprintf(id, sizeof(id), "drag_%d", item.id);
                bool hovered = false, held = false;
                widgets::pressable(id, item.bounds, &hovered, &held);
                if (held)
                {
                    if (active_id == -1)
                        active_id = item.id;
                }
                if (active_id == item.id && mouse_down)
                {
                    const std::vector<anchor>& presets = anchor_presets(item.id);
                    const anchor* nearest = nullptr;
                    float best_d2 = FLT_MAX;
                    for (const anchor& preset : presets)
                    {
                        const ImVec2 sp = anchor_point(preset);
                        const float dx = sp.x - io.MousePos.x;
                        const float dy = sp.y - io.MousePos.y;
                        const float d2 = dx * dx + dy * dy;
                        if (d2 < best_d2)
                        {
                            best_d2 = d2;
                            nearest = &preset;
                        }
                    }
                    if (nearest != nullptr)
                        *item.anchor = *nearest;
                    hovered = true;
                }
                item.hovered = hovered;
                item.active = active_id == item.id;
                if (hovered || item.active)
                    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);

                // Refresh the hit rectangle after the anchor moved.
                if (item.kind == 1)
                {
                    const ImVec2 p = anchor_point(*item.anchor);
                    item.bounds = rect(ImVec2(p.x - 3.f, p.y), ImVec2(p.x + bar_w + 4.f, p.y + box.height()));
                }
                else if (item.kind == 2)
                {
                    const ImVec2 p = anchor_point(*item.anchor);
                    item.bounds = rect(ImVec2(p.x - 3.f, p.y - 2.f),
                                       ImVec2(p.x + item.item_size.x + 3.f, p.y + item.item_size.y + 2.f));
                }
                else
                {
                    const ImVec2 center = anchor_point(*item.anchor);
                    item.bounds = rect(center - item.item_size * 0.5f - ImVec2(3.f, 2.f),
                                       center + item.item_size * 0.5f + ImVec2(3.f, 2.f));
                }
            }

            // Bars.
            const int ticks = bar_tick_count(s);
            auto draw_bar = [&](bool enabled, const anchor& pos, float frac, ImU32 color, bool hover) {
                if (!enabled)
                    return;
                const ImVec2 p = anchor_point(pos);
                const ImVec2 min(p.x, p.y);
                const ImVec2 max(p.x + bar_w, p.y + box.height());
                dl->AddRectFilled(min, max, IM_COL32(0, 0, 0, 165));
                const float fill_h = (max.y - min.y - 2.f) * frac;
                if (fill_h > 0.f)
                    dl->AddRectFilled(ImVec2(min.x + 1.f, max.y - 1.f - fill_h),
                                      ImVec2(max.x - 1.f, max.y - 1.f), color);
                if (ticks > 1)
                {
                    for (int i = 1; i < ticks; ++i)
                    {
                        const float ty = min.y + (max.y - min.y) * (float)i / (float)ticks;
                        dl->AddLine(ImVec2(min.x, ty), ImVec2(max.x, ty), IM_COL32(0, 0, 0, 220), 1.f);
                    }
                }
                dl->AddRect(min, max, hover ? colors::accent(0.9f) : IM_COL32(255, 255, 255, 70),
                            0.f, 0, hover ? 1.6f : 1.f);
            };
            const bool hover_bar5 = std::any_of(items.begin(), items.end(),
                                                [](const preview_item& i) { return i.id == 5 && i.hovered; });
            const bool hover_bar6 = std::any_of(items.begin(), items.end(),
                                                [](const preview_item& i) { return i.id == 6 && i.hovered; });
            const ImU32 hp_color = s.health_bar_dynamic ? health_fraction_color(0.82f) : s.health_bar_color;
            draw_bar(s.health_bar, s.pos_health_bar, 0.82f, hp_color, hover_bar5);
            draw_bar(s.armor_bar, s.pos_armor_bar, 0.56f, s.armor_bar_color, hover_bar6);

            // Texts.
            if (font != nullptr)
            {
                for (const preview_text_info& t : texts)
                {
                    if (!t.enabled)
                        continue;
                    const ImVec2 center = anchor_point(*t.pos);
                    shadow_text(dl, font, center, t.color, t.text, s.text_outline);
                }

                // Status flags stack.
                if (!preview_flags.empty())
                {
                    const ImVec2 p = anchor_point(s.pos_flags);
                    float y = p.y;
                    for (const flag_line& line : preview_flags)
                    {
                        styled_text(dl, font, ImVec2(p.x, y), line.color, line.label, s.text_outline);
                        y += flag_line_h;
                    }
                }
            }

            // Drag highlight / bounds around hovered text elements.
            for (const preview_item& item : items)
            {
                if ((item.kind == 0 || item.kind == 2) && (item.hovered || item.active))
                    dl->AddRect(item.bounds.min, item.bounds.max, colors::accent(0.55f), 3.f, 0, 1.2f);
            }

            // Small hint in the corner.
            if (font != nullptr)
            {
                const char* hint = "drag";
                const ImVec2 size = draw::measure(font, hint);
                dl->AddText(font, font->LegacySize,
                            ImFloor(ImVec2(view.max.x - size.x - 6.f, view.max.y - size.y - 4.f)),
                            colors::rgb(0xFFFFFF, 0.35f), hint);
            }

            dl->PopClipRect();
            if (s.outline)
                dl->AddRect(view.min, view.max, colors::with_alpha(s.outline_color, 0.35f), 4.f, 0, 1.f);
            else
                dl->AddRect(view.min, view.max, colors::with_alpha(colors::white, 0.08f), 4.f, 0, 1.f);
            widgets::end_card(c, body);
        }

        void draw_player_esp(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Player ESP", "Boxes, bars and labels", c, &s.enabled);
            widgets::key_row("Toggle bind", &s.enabled_bind.key, body, &s.enabled_bind.mode);
            static const char* show_items[] = { "Players", "NPCs" };
            widgets::multi_row("Show", s.show, show_items, IM_ARRAYSIZE(show_items), body);
            static const char* box_items[] = { "2D Full", "2D Corners", "3D" };
            widgets::combo_row("Box mode", &s.box_type, box_items, IM_ARRAYSIZE(box_items), body);
            widgets::check_row("Box", &s.box, body, &s.box_color);
            widgets::check_row("Outline", &s.outline, body, &s.outline_color);
            widgets::check_row("Filled box", &s.filled, body, &s.filled_color);
            widgets::check_row("Photo fill", &s.photo_fill, body);
            widgets::check_row("Dormant players", &s.dormant, body);
            widgets::check_row("Thin box", &s.thin_box, body);
            widgets::check_row("Entity ESP", &s.entity_esp, body, &s.entity_color);
            widgets::end_card(c, body);
        }

        void draw_entity_classes(widgets::column& c, state& s)
        {
            if (!s.enabled || !s.entity_esp)
                return;
            rect body = widgets::begin_card("Entity classes", "Scanned classes; new ones appear automatically", c);
            std::vector<sinewave::features::Esp::EntityClassInfo> classes =
                sinewave::features::Esp::instance().entity_classes();
            if (classes.empty())
            {
                draw::text(ImGui::GetWindowDrawList(), fonts::caption(), body.cut_top(24.f),
                           widgets::faded(colors::text_muted), "No entities scanned yet");
                widgets::end_card(c, body);
                return;
            }
            std::sort(classes.begin(), classes.end(),
                      [](const auto& a, const auto& b) { return a.name < b.name; });
            const int limit = std::min((int)classes.size(), 48);
            for (int i = 0; i < limit; ++i)
            {
                const bool before = classes[i].enabled;
                widgets::check_row(classes[i].name.c_str(), &classes[i].enabled, body);
                if (classes[i].enabled != before)
                {
                    sinewave::features::Esp::instance().set_entity_class_enabled(
                        classes[i].name, classes[i].enabled);
                }
            }
            widgets::end_card(c, body, card_end::fill);
        }

        void draw_bars(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Bars", "Separate health and armor bars", c);
            widgets::check_row("Health bar", &s.health_bar, body, &s.health_bar_color);
            widgets::check_row("HP color by value", &s.health_bar_dynamic, body);
            widgets::check_row("Armor bar", &s.armor_bar, body, &s.armor_bar_color);
            static const char* tick_items[] = { "Off", "5", "10" };
            widgets::segment_row("Bar ticks", &s.bar_ticks_index, tick_items, IM_ARRAYSIZE(tick_items), body);
            widgets::check_row("Team check", &s.team_check, body);
            widgets::end_card(c, body);
        }

        void draw_text(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Text", "Labels around the box", c);
            widgets::check_row("Name", &s.name, body, &s.name_color);
            widgets::check_row("Distance", &s.distance, body, &s.distance_color);
            widgets::check_row("Weapon", &s.weapon, body, &s.weapon_color);
            widgets::check_row("Health", &s.health_text, body, &s.health_text_color);
            widgets::check_row("Armor", &s.armor_text, body, &s.armor_text_color);
            widgets::check_row("Text outline", &s.text_outline, body);
            widgets::end_card(c, body);
        }

        void draw_chams(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Chams", "Material override for models", c, &s.chams);
            widgets::key_row("Toggle bind", &s.chams_bind.key, body, &s.chams_bind.mode);
            widgets::color_row("Color", &s.chams_color, body, false);
            widgets::check_row("Players", &s.chams_players, body);
            widgets::check_row("NPCs", &s.chams_npcs, body);
            widgets::check_row("Entities", &s.chams_entities, body);
            widgets::check_row("Own hands", &s.chams_hands, body);
            widgets::end_card(c, body);

            body = widgets::begin_card("Xray", "Semi-transparent world walls", c, &s.xray);
            widgets::key_row("Toggle bind", &s.xray_bind.key, body, &s.xray_bind.mode);
            widgets::slider_row("Wall opacity", &s.xray_opacity, 5.f, 100.f, "%.0f%%", body, 5.f);
            widgets::color_row("Color", &s.xray_color, body, false);
            widgets::end_card(c, body);
        }

        void draw_flags(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Flags", "Status tags to the right of the box", c, &s.flags);
            widgets::check_row("Staff", &s.flag_staff, body);
            widgets::check_row("God mode", &s.flag_god, body);
            widgets::check_row("Demi-god", &s.flag_demigod, body);
            widgets::check_row("No-clip", &s.flag_noclip, body);
            widgets::check_row("In vehicle", &s.flag_vehicle, body);
            widgets::check_row("On fire", &s.flag_onfire, body);
            widgets::check_row("Frozen", &s.flag_frozen, body);
            widgets::end_card(c, body);
        }

        void draw_range_photos(widgets::column& c, state& s)
        {
            rect body = widgets::begin_card("Range & Photos", "Distance limit and custom photos", c);
            distance_row(body, &s.max_distance);

            char info[64];
            const size_t count = sinewave::features::Esp::instance().photo_count();
            std::snprintf(info, sizeof(info), "%zu photo%s loaded", count, count == 1 ? "" : "s");
            draw::text(ImGui::GetWindowDrawList(), fonts::caption(), body.cut_top(24.f),
                       widgets::faded(colors::text_muted), info);

            rect buttons = body.cut_top(layout::button_h);
            const float w = (buttons.width() - layout::gap) * 0.5f;
            if (widgets::button("Open folder", buttons.align_left(ImVec2(w, layout::field_h))))
                sinewave::features::Esp::instance().open_photo_folder();
            if (widgets::button("Reload", buttons.align_right(ImVec2(w, layout::field_h))))
                sinewave::features::Esp::instance().reload_photos();
            widgets::end_card(c, body, card_end::fill);
        }
    }

    void render(const rect& content, state& s)
    {
        widgets::page p = widgets::begin_page("esp", content);
        draw_preview(p.left, s, p.view);
        draw_player_esp(p.left, s);
        draw_entity_classes(p.left, s);
        draw_bars(p.left, s);
        draw_flags(p.left, s);
        draw_text(p.right, s);
        draw_range_photos(p.right, s);
        draw_chams(p.right, s);
        widgets::end_page(p);
    }
}
