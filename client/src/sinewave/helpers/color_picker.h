
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "imgui.h"

namespace color_picker
{
    void open(ImGuiID owner, const rect& anchor, ImU32* target, bool opacity = true);
    void close();

    bool is_open();
    bool is_open_for(ImGuiID owner);
    void render();

    ImU32 dot_color(ImU32 color);
    void draw_field(ImDrawList* dl, const rect& field, const char* label, ImU32 color, float alpha);
}
