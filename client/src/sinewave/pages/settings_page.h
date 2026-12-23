
// ================================================================================
// Release channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Second channel: t.me/il2cpp_src (shit src 🧨)
// Telegram bot: t.me/imguisource_bot
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "theme/colors.h"
#include "theme/config.h"
#include "imgui.h"

namespace settings_page
{
    struct state
    {
        ImGuiKey menu_key = config::default_menu_key;
        ImU32    accent   = colors::rgb(config::accent);
        float    opacity  = config::opacity;
        float    blur     = 4.f;
    };

    void render(const rect& content, state& s);
}
