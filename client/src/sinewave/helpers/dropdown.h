
// ================================================================================
// Shared via @imguisource_bot
// Follow ImGui Source: https://t.me/ImGui_Source_FIXNEY
// Follow shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "imgui.h"

#include <string>

namespace dropdown
{
    void open(ImGuiID owner, const rect& field, const char* label, const char* const* items, int count, int* index);
    void open_multi(ImGuiID owner, const rect& field, const char* label, const char* const* items, int count, bool* picked);
    void close();

    bool is_open();
    bool is_open_for(ImGuiID owner);
    void render();

    void        draw_field(ImDrawList* dl, const rect& field, const char* label, const char* value, float flip, float alpha);
    std::string summary(const char* const* items, int count, const bool* picked);
}
