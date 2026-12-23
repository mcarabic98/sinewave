
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#include "core/asset_path.h"

#include <windows.h>

std::string asset_path(const char* relative)
{
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);

    std::string dir(exe);
    dir.resize(dir.find_last_of("\\/") + 1);
    return dir + "assets/" + relative;
}
