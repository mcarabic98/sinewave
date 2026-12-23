
// ================================================================================
// TG: @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#pragma once
#include "theme/config.h"
#include "imgui.h"

namespace colors
{
    constexpr ImU32 rgb(unsigned hex, float alpha = 1.f)
    {
        return IM_COL32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, (int)(alpha * 255.f + 0.5f));
    }

    inline ImU32 with_alpha(ImU32 c, float alpha)
    {
        const float a = (float)((c >> IM_COL32_A_SHIFT) & 0xFF) * alpha;
        return (c & ~IM_COL32_A_MASK) | ((ImU32)(a + 0.5f) << IM_COL32_A_SHIFT);
    }

    inline ImU32 mix(ImU32 from, ImU32 to, float t)
    {
        auto ch = [&](int shift)
        {
            const float a = (float)((from >> shift) & 0xFF);
            const float b = (float)((to >> shift) & 0xFF);
            return (ImU32)(a + (b - a) * t + 0.5f) << shift;
        };
        return ch(IM_COL32_R_SHIFT) | ch(IM_COL32_G_SHIFT) | ch(IM_COL32_B_SHIFT) | ch(IM_COL32_A_SHIFT);
    }

    inline bool close(ImU32 a, ImU32 b)
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            const int d = (int)((a >> shift) & 0xFF) - (int)((b >> shift) & 0xFF);
            if (d > 2 || d < -2)
                return false;
        }
        return true;
    }

    inline ImU32& accent_storage()
    {
        static ImU32 value = rgb(config::accent);
        return value;
    }

    inline ImU32 accent(float alpha = 1.f) { return with_alpha(accent_storage(), alpha); }

    inline constexpr ImU32 panel      = rgb(config::panel);
    inline constexpr ImU32 card       = rgb(0x000000, 0.18f);
    inline constexpr ImU32 line       = rgb(0xFFFFFF, 0.07f);
    inline constexpr ImU32 edge       = rgb(0xFFFFFF, 0.11f);
    inline constexpr ImU32 fill       = rgb(0xFFFFFF, 0.08f);
    inline constexpr ImU32 fill_hot   = rgb(0xFFFFFF, 0.13f);
    inline constexpr ImU32 track      = rgb(0xFFFFFF, 0.14f);
    inline constexpr ImU32 switch_off = rgb(0xFFFFFF, 0.18f);
    inline constexpr ImU32 ring       = rgb(0xFFFFFF, 0.30f);
    inline constexpr ImU32 white      = rgb(0xFFFFFF);
    inline constexpr ImU32 ink        = rgb(config::ink);
    inline constexpr ImU32 text       = rgb(config::text);
    inline constexpr ImU32 text_soft  = rgb(config::text_soft);
    inline constexpr ImU32 text_muted = rgb(config::text_muted);
    inline constexpr ImU32 danger     = rgb(config::danger);
    inline constexpr ImU32 bubble     = rgb(0x111114);
    inline constexpr ImU32 shadow     = rgb(0x000000, 0.8f);
}
