
// ================================================================================
// Source published by: @imguisource_bot
// Follow: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Backup: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "pages/configs_page.h"

#include <string>
#include <vector>

// demo list, nothing is saved
namespace config_service
{
    const std::vector<std::string>& names();

    std::string run(configs_page::action a, configs_page::state& page);
}
