
// ================================================================================
// Бот с сурсами: @imguisource_bot
// Основной канал (ImGui Source): @ImGui_Source_FIXNEY
// Дополнительный канал (shit src 🧨): @il2cpp_src
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "imgui.h"

enum class bind_mode { hold, toggle, always };

// Shared per-module hotkey descriptor. Each module owns its bind and renders it
// inside its own card; binds::tick() processes the same descriptors.
struct keybind
{
    ImGuiKey  key  = ImGuiKey_None;
    bind_mode mode = bind_mode::toggle;
};

namespace bind_menu
{
    void open(ImGuiID owner, const rect& button, const char* label, bind_mode* mode);
    void close();

    bool is_open();
    bool is_open_for(ImGuiID owner);
    void render();
}
