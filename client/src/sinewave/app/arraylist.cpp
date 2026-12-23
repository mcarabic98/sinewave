#include "app/arraylist.h"

#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/widgets.h"
#include "theme/colors.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace arraylist
{
    namespace
    {
        struct entry
        {
            std::string name;
            std::string detail;
            float       width = 0.f;
            float       detail_w = 0.f;
        };

        ImVec2 g_offset{ 0.f, 0.f };
        bool   g_dragging = false;
        ImVec2 g_drag_mouse{};
        ImVec2 g_drag_offset{};

        template <size_t N>
        const char* pick(const char* const (&items)[N], int index)
        {
            return items[std::clamp(index, 0, (int)N - 1)];
        }

        void add(std::vector<entry>& items, const char* name, std::string detail = {})
        {
            items.push_back({ name, std::move(detail) });
        }

        void build(const feature_values& f, std::vector<entry>& items)
        {
            items.clear();
            const bool details = f.misc.arraylist_details;

            auto push = [&](const char* name, std::string detail = {}) {
                add(items, name, details ? std::move(detail) : std::string{});
            };

            const aimbot_page::state& aim = f.aimbot;
            if (aim.enabled)
            {
                char detail[96];
                const char* key = widgets::key_name(aim.key);
                if (key != nullptr && *key)
                    std::snprintf(detail, sizeof(detail), "%s · %.0f px", key, aim.fov);
                else
                    std::snprintf(detail, sizeof(detail), "%.0f px", aim.fov);
                push("Aimbot", detail);
            }

            if (aim.trigger)
            {
                const bool players = aim.trigger_targets[0];
                const bool npcs    = aim.trigger_targets[1];
                const char* targets = players && npcs ? "Players + NPCs"
                                    : players         ? "Players"
                                    : npcs            ? "NPCs"
                                                      : "No targets";
                char detail[128];
                std::snprintf(detail, sizeof(detail), "%s · %.0f ms%s", targets, aim.trigger_delay,
                              aim.trigger_hold_auto ? " · hold" : "");
                push("Triggerbot", detail);
            }

            const movement_page::state& mv = f.movement;
            if (mv.jump && mv.bunny_hop)
                push("Bhop", mv.bhop_mode == 1 ? "Legit" : "Normal");
            if (mv.speed)
            {
                char detail[32];
                std::snprintf(detail, sizeof(detail), "%.0f%%", mv.speed_value);
                push("Speedhack", detail);
            }
            if (mv.noclip)
            {
                char detail[32];
                std::snprintf(detail, sizeof(detail), "%.0f m/s", mv.noclip_speed);
                push("Noclip", detail);
            }
            if (mv.sprint)
                push("Sprint", mv.auto_sprint ? "Auto" : "On");
            if (mv.autostrafe)
            {
                static const char* const modes[] = { "Legit", "Normal", "Rage" };
                push("Autostrafe", pick(modes, mv.strafe_mode));
            }

            const esp_page::state& esp = f.esp;
            if (esp.enabled)
            {
                static const char* const box_types[] = { "Full", "Corners", "3D" };
                std::string detail = esp.box ? pick(box_types, esp.box_type) : "Labels";
                if (esp.photo_fill)
                    detail += " · photo";
                push("Player ESP", std::move(detail));
            }
            if (esp.enabled && (esp.name || esp.weapon || esp.distance || esp.health_text || esp.armor_text))
            {
                static const char* const parts[] = { "Name", "Weapon", "Distance", "Health", "Armor" };
                const bool picked[] = { esp.name, esp.weapon, esp.distance, esp.health_text, esp.armor_text };
                std::string detail;
                for (int i = 0; i < 5; ++i)
                {
                    if (!picked[i])
                        continue;
                    if (!detail.empty())
                        detail += " · ";
                    detail += parts[i];
                }
                push("Text", std::move(detail));
            }
            if (esp.chams)
                push("Chams", esp.chams_hands ? "Hands" : (esp.chams_players ? "Players" : "World"));
            if (esp.xray)
            {
                char detail[32];
                std::snprintf(detail, sizeof(detail), "%.0f%%", esp.xray_opacity);
                push("Xray", detail);
            }

            const visuals_page::state& vis = f.visuals;
            if (vis.watermark)
                push("Watermark", "Info");
            if (vis.keystrokes)
                push("Keystrokes", vis.ks_mouse ? "WASD + mouse" : "WASD");
            if (vis.crosshair)
            {
                static const char* const styles[] = { "Cross", "Dot", "Circle", "Cross + dot" };
                push("Crosshair", pick(styles, vis.crosshair_style));
            }
            if (vis.fov)
            {
                char detail[32];
                std::snprintf(detail, sizeof(detail), "%.0f", vis.fov_value);
                push("FOV", detail);
            }
            if (vis.fullbright)
                push("Fullbright", "On");
            if (vis.jumpcircle)
                push("Jump circle", "On");
            if (vis.killeffect)
                push("Kill effect", "On");
            if (vis.targethud)
                push("Target HUD", "On");
            if (vis.minimap)
                push("Minimap", "On");

            const misc_page::state& misc = f.misc;
            if (misc.thirdperson)
                push("Thirdperson", "On");
            if (misc.freecam)
                push("Freecam", "On");
            if (misc.screengrab_bypass)
                push("Screengrab bypass", "On");
        }

        constexpr float kMargin    = 14.f;
        constexpr float kRowH      = 23.f;
        constexpr float kGap       = 4.f;
        constexpr float kPadLeft   = 12.f;
        constexpr float kPadRight  = 10.f;
        constexpr float kInfoGap   = 10.f;

        ImVec2 measure_scaled(ImFont* font, const char* text, float scale)
        {
            return font->CalcTextSizeA(font->LegacySize * scale, FLT_MAX, 0.f, text);
        }

        void measure_items(std::vector<entry>& items, ImFont* name_font, ImFont* detail_font, float scale)
        {
            for (entry& item : items)
            {
                const float name_w = measure_scaled(name_font, item.name.c_str(), scale).x;
                item.detail_w = item.detail.empty() ? 0.f : measure_scaled(detail_font, item.detail.c_str(), scale).x;
                item.width = kPadLeft + name_w + (item.detail_w > 0.f ? kInfoGap * scale + item.detail_w : 0.f) + kPadRight;
            }
        }
    }

    bool has_items(const feature_values& features)
    {
        if (!features.misc.arraylist)
            return false;
        std::vector<entry> items;
        items.reserve(32);
        build(features, items);
        return !items.empty();
    }

    void reset_position()
    {
        g_offset = { 0.f, 0.f };
        g_dragging = false;
    }

    void render(ImDrawList* dl, const ImVec2& screen_size, const feature_values& features, bool interactive)
    {
        if (dl == nullptr || !features.misc.arraylist)
            return;

        std::vector<entry> items;
        items.reserve(32);
        build(features, items);
        if (items.empty())
            return;

        ImFont* name_font   = fonts::strong();
        ImFont* detail_font = fonts::caption();
        if (name_font == nullptr || detail_font == nullptr)
            return;

        const float scale = std::clamp(features.misc.arraylist_scale, 0.75f, 1.5f);
        const float opacity = std::clamp(features.misc.arraylist_opacity / 100.f, 0.25f, 1.f);
        const float row_h = kRowH * scale;
        const float gap = kGap * scale;
        const float pad_left = kPadLeft * scale;
        const float pad_right = kPadRight * scale;
        measure_items(items, name_font, detail_font, scale);

        float max_width = 0.f;
        for (const entry& item : items)
            max_width = std::max(max_width, item.width);
        const float base_right = screen_size.x - kMargin;
        const float base_left  = base_right - max_width;
        const float total_h    = (float)items.size() * row_h + (float)(items.size() - 1) * gap;

        const ImGuiIO& io = ImGui::GetIO();
        const rect bounds(ImVec2(base_left + g_offset.x, kMargin + g_offset.y),
                          ImVec2(base_right + g_offset.x, kMargin + g_offset.y + total_h));

        if (interactive)
        {
            bool blocked = false;
            if (ImGuiWindow* menu = ImGui::FindWindowByName("##menu"))
                blocked = menu->Rect().Contains(io.MousePos);
            const bool hovered = !blocked && bounds.contains(io.MousePos);
            if (hovered)
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);

            if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !g_dragging)
            {
                g_dragging    = true;
                g_drag_mouse  = io.MousePos;
                g_drag_offset = g_offset;
            }
            if (g_dragging)
            {
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                {
                    ImVec2 next = g_drag_offset + (io.MousePos - g_drag_mouse);
                    const float min_x = 4.f - base_left;
                    const float max_x = screen_size.x - 4.f - base_right;
                    const float min_y = 4.f - kMargin;
                    const float max_y = screen_size.y - 4.f - kMargin - total_h;
                    next.x = std::clamp(next.x, std::min(min_x, max_x), std::max(min_x, max_x));
                    next.y = std::clamp(next.y, std::min(min_y, max_y), std::max(min_y, max_y));
                    g_offset = next;
                }
                else
                {
                    g_dragging = false;
                }
            }
        }
        else
        {
            g_dragging = false;
        }

        const float right = base_right + g_offset.x;
        float y = kMargin + g_offset.y;
        const float name_size = name_font->LegacySize * scale;
        const float detail_size = detail_font->LegacySize * scale;
        const float name_h = name_font->CalcTextSizeA(name_size, FLT_MAX, 0.f, "Ag").y;
        const float detail_h = detail_font->CalcTextSizeA(detail_size, FLT_MAX, 0.f, "Ag").y;
        for (const entry& item : items)
        {
            const ImVec2 min(right - item.width, y);
            const ImVec2 max(right, y + row_h);
            const rect row(min, max);

            draw::frosted(dl, row, 6.f * scale, opacity, 0.25f);
            dl->AddRect(row.min, row.max, colors::with_alpha(colors::white, 0.08f * opacity), 6.f * scale, 0, 1.f);
            dl->AddRectFilled(ImVec2(row.min.x + 5.f * scale, row.min.y + 5.f * scale),
                              ImVec2(row.min.x + 7.5f * scale, row.max.y - 5.f * scale),
                              colors::accent(0.95f * opacity), 1.2f);

            dl->AddText(name_font, name_size,
                        ImFloor(ImVec2(row.min.x + pad_left, row.min.y + (row_h - name_h) * 0.5f)),
                        colors::with_alpha(colors::text, opacity), item.name.c_str());

            if (item.detail_w > 0.f)
            {
                dl->AddText(detail_font, detail_size,
                            ImFloor(ImVec2(row.max.x - pad_right - item.detail_w,
                                           row.min.y + (row_h - detail_h) * 0.5f)),
                            colors::accent(0.92f * opacity), item.detail.c_str());
            }

            y += row_h + gap;
        }
    }
}
