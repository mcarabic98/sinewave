
// ================================================================================
// Бот с сурсами: @imguisource_bot
// Основной канал (ImGui Source): @ImGui_Source_FIXNEY
// Дополнительный канал (shit src 🧨): @il2cpp_src
// ================================================================================

#pragma once
#include "imgui.h"

namespace icons
{
    enum class icon
    {
        aimbot, esp, movement, configs, visuals, misc, load, save, copy, paste
    };

    void load();
    void draw(ImDrawList* dl, icon which, int size, ImVec2 center, ImU32 color);
}
