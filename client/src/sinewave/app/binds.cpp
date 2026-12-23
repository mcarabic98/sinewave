#include "app/binds.h"

#include "app/gui.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/widgets.h"
#include "render/overlay.hpp"
#include "theme/colors.h"

#include <string>
#include <vector>

namespace binds
{
    namespace
    {
        struct slot
        {
            const char* name;
            keybind*    bind = nullptr;
            bool*       value = nullptr;
        };

        std::vector<slot>& slots()
        {
            static std::vector<slot> list;
            if (list.empty())
            {
                feature_values& f = gui::features();
                list.reserve(32);
                list.push_back({ "Aimbot", &f.aimbot.enabled_bind, &f.aimbot.enabled });
                list.push_back({ "Triggerbot", &f.aimbot.trigger_bind, &f.aimbot.trigger });
                list.push_back({ "Player ESP", &f.esp.enabled_bind, &f.esp.enabled });
                list.push_back({ "Chams", &f.esp.chams_bind, &f.esp.chams });
                list.push_back({ "Xray", &f.esp.xray_bind, &f.esp.xray });
                list.push_back({ "Speedhack", &f.movement.speed_bind, &f.movement.speed });
                list.push_back({ "Noclip", &f.movement.noclip_bind, &f.movement.noclip });
                list.push_back({ "Jump", &f.movement.jump_bind, &f.movement.jump });
                list.push_back({ "Sprint", &f.movement.sprint_bind, &f.movement.sprint });
                list.push_back({ "Autostrafe", &f.movement.strafe_bind, &f.movement.autostrafe });
                list.push_back({ "Watermark", &f.visuals.watermark_bind, &f.visuals.watermark });
                list.push_back({ "Keystrokes", &f.visuals.keystrokes_bind, &f.visuals.keystrokes });
                list.push_back({ "Crosshair", &f.visuals.crosshair_bind, &f.visuals.crosshair });
                list.push_back({ "FOV", &f.visuals.fov_bind, &f.visuals.fov });
                list.push_back({ "Fullbright", &f.visuals.fullbright_bind, &f.visuals.fullbright });
                list.push_back({ "Jump circle", &f.visuals.jumpcircle_bind, &f.visuals.jumpcircle });
                list.push_back({ "Kill effect", &f.visuals.killeffect_bind, &f.visuals.killeffect });
                list.push_back({ "Target HUD", &f.visuals.targethud_bind, &f.visuals.targethud });
                list.push_back({ "Minimap", &f.visuals.minimap_bind, &f.visuals.minimap });
                list.push_back({ "Thirdperson", &f.misc.thirdperson_bind, &f.misc.thirdperson });
                list.push_back({ "Freecam", &f.misc.freecam_bind, &f.misc.freecam });
                list.push_back({ "Notifications", &f.misc.notifications_bind, &f.misc.notifications });
                list.push_back({ "Screengrab bypass", &f.misc.screengrab_bind, &f.misc.screengrab_bypass });
            }
            return list;
        }
    }

    const char* key_name(ImGuiKey key)
    {
        if (key == ImGuiKey_None)
            return "-";
        return ImGui::GetKeyName(key);
    }

    void tick()
    {
        if (sinewave::render::Overlay::instance().menu_open() || widgets::is_listening())
            return;
        for (slot& s : slots())
        {
            if (s.bind == nullptr || s.bind->key == ImGuiKey_None || s.value == nullptr)
                continue;
            if (s.bind->mode == bind_mode::always)
            {
                *s.value = true;
                continue;
            }
            if (s.bind->mode == bind_mode::hold)
            {
                *s.value = ImGui::IsKeyDown(s.bind->key);
                continue;
            }
            if (ImGui::IsKeyPressed(s.bind->key, false))
                *s.value = !*s.value;
        }
    }

    void render_hud(ImDrawList* dl, const ImVec2& display)
    {
        if (dl == nullptr || !gui::features().misc.bind_list)
            return;
        ImFont* font = fonts::caption();
        if (font == nullptr)
            return;

        std::vector<const slot*> bound;
        for (const slot& s : slots())
        {
            if (s.bind != nullptr && s.bind->key != ImGuiKey_None && s.value != nullptr)
                bound.push_back(&s);
        }
        if (bound.empty())
            return;

        const float row_h = 19.f;
        const float width = 190.f;
        const float height = 8.f + row_h * (float)bound.size() + 6.f;
        const ImVec2 min(14.f, display.y - height - 14.f);
        const ImVec2 max(min.x + width, min.y + height);
        dl->AddRectFilled(min, max, IM_COL32(12, 14, 18, 175), 6.f);
        dl->AddRect(min, max, IM_COL32(255, 255, 255, 26), 6.f);
        dl->AddRectFilled(ImVec2(min.x + 5.f, min.y + 6.f), ImVec2(min.x + 7.f, max.y - 6.f),
                          colors::accent(0.95f), 1.f);

        float y = min.y + 8.f;
        for (const slot* s : bound)
        {
            const bool on = s->value != nullptr && *s->value;
            const char* key = key_name(s->bind->key);
            dl->AddText(font, font->LegacySize, ImVec2(min.x + 14.f, y),
                        on ? colors::accent() : colors::rgb(0xFFFFFF, 0.72f), key);
            const float kw = draw::measure(font, key).x;
            dl->AddText(font, font->LegacySize, ImVec2(min.x + 14.f + kw + 10.f, y),
                        on ? colors::rgb(0xFFFFFF) : colors::rgb(0xFFFFFF, 0.5f), s->name);
            y += row_h;
        }
    }
}
