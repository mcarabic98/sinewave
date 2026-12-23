
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "imgui.h"

namespace unfold
{
    struct panel
    {
        rect  box;
        rect  body;
        float alpha = 0.f;
    };

    panel begin(ImDrawList* dl, const rect& field, float body_height, float reveal);
    void  end(ImDrawList* dl);
}
