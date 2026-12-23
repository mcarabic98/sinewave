
// ================================================================================
// Telegram: @imguisource_bot | Join ImGui Source (t.me/ImGui_Source_FIXNEY) & shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "imgui.h"

namespace row_menu
{
    void open(ImGuiID owner, const rect& button, const char* const* items, int count);
    void close();

    bool is_open();
    bool is_open_for(ImGuiID owner);
    int  take(ImGuiID owner);
    void render();
}
