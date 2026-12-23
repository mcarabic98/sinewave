
// ================================================================================
// Скачано через бота @imguisource_bot
// Каналы проекта:
// -> ImGui Source: t.me/ImGui_Source_FIXNEY
// -> shit src 🧨: t.me/il2cpp_src
// ================================================================================

#pragma once
#include "helpers/rect.h"
#include "imgui.h"

#include <string>
#include <vector>

namespace configs_page
{
    enum class action { none, create, open_folder, load, save, duplicate, remove };

    struct state
    {
        int  target    = 0;
        int  loaded    = 0;
        int  renaming  = -1;
        int  renamed   = -1;
        bool auto_save = false;

        std::string new_name;
    };

    action render(const rect& content, state& s, const std::vector<std::string>& names);
}
