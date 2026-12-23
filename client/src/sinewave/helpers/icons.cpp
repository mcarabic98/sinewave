
// ================================================================================
// Telegram: @imguisource_bot | Join ImGui Source (t.me/ImGui_Source_FIXNEY) & shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#include "helpers/icons.h"
#include "core/texture.h"

#include "data/icons/aimbot_18.h"
#include "data/icons/configs_18.h"
#include "data/icons/copy_16.h"
#include "data/icons/esp_18.h"
#include "data/icons/load_16.h"
#include "data/icons/movement_18.h"
#include "data/icons/paste_16.h"
#include "data/icons/save_16.h"

#include "imgui_internal.h"

namespace
{
    struct embedded
    {
        icons::icon          which;
        int                  size;
        const unsigned char* data;
        size_t               bytes;
        texture              tex;
    };

#define ICON(name, size, png) { icons::icon::name, size, png, sizeof(png) }
    embedded table[] = {
        ICON(aimbot, 18, aimbot_18_png),
        ICON(configs, 18, configs_18_png),
        ICON(esp, 18, esp_18_png),
        ICON(load, 16, load_16_png),
        ICON(movement, 18, movement_18_png),
        ICON(save, 16, save_16_png),
        ICON(copy, 16, copy_16_png),
        ICON(paste, 16, paste_16_png),
    };
#undef ICON
}

namespace icons
{
    void load()
    {
        for (embedded& e : table)
            e.tex = textures::load_from_memory(e.data, e.bytes);
    }

    void draw(ImDrawList* dl, icon which, int size, ImVec2 center, ImU32 color)
    {
        // Procedural icons for the extra categories (no extra embedded assets).
        if (which == icon::visuals)
        {
            const float r = (float)size * 0.42f;
            const ImVec2 l(center.x - r, center.y);
            const ImVec2 rr(center.x + r, center.y);
            for (int i = 0; i < 2; ++i)
            {
                const float sign = i == 0 ? -1.f : 1.f;
                dl->AddBezierQuadratic(l, ImVec2(center.x, center.y + sign * r * 0.95f), rr, color, 1.7f);
            }
            dl->AddCircleFilled(center, r * 0.36f, color, 12);
            dl->AddCircleFilled(center, r * 0.17f, IM_COL32(0, 0, 0, 0), 12);
            return;
        }
        if (which == icon::misc)
        {
            const float r = (float)size * 0.42f;
            for (int i = -1; i <= 1; ++i)
            {
                const float y = center.y + (float)i * r * 0.65f;
                const float x = center.x + (float)i * r * 0.32f;
                dl->AddLine(ImVec2(center.x - r, y), ImVec2(center.x + r, y), color, 1.7f);
                dl->AddCircleFilled(ImVec2(x, y), 2.3f, color, 10);
            }
            return;
        }
        for (const embedded& e : table)
            if (e.which == which && e.size == size)
            {
                // whole px or it blurs
                const ImVec2 min = ImFloor(center - ImVec2((float)size, (float)size) * 0.5f + ImVec2(0.5f, 0.5f));
                dl->AddImage(e.tex.id, min, min + ImVec2((float)size, (float)size), ImVec2(0.f, 0.f), ImVec2(1.f, 1.f), color);
                return;
            }
        IM_ASSERT(!"this icon is not embedded at that size");
    }
}
