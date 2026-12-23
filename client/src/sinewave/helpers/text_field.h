
// ================================================================================
// +------------------------------------------------+
// | TG Bot: @imguisource_bot                       |
// | ImGui Source: @ImGui_Source_FIXNEY                        |
// | shit src 🧨: @il2cpp_src                        |
// +------------------------------------------------+
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "imgui.h"

#include <string>

namespace text_field
{
    bool draw(const char* id, std::string& value, const rect& box, const char* placeholder, int max_length = 22);

    bool is_focused();
    void unfocus();
    void focus(const char* id);
    bool is_focused(const char* id);
}
