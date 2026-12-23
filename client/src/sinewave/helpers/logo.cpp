
// ================================================================================
// +------------------------------------------------+
// | TG Bot: @imguisource_bot                       |
// | ImGui Source: @ImGui_Source_FIXNEY                        |
// | shit src 🧨: @il2cpp_src                        |
// +------------------------------------------------+
// ================================================================================

#include "helpers/logo.h"
#include "core/texture.h"
#include "data/logo/logo_30.h"

#include "imgui_internal.h"

namespace
{
    texture mark;
}

namespace logo
{
    void load()
    {
        mark = textures::load_from_memory(logo_30_png, sizeof(logo_30_png));
    }

    void draw(ImDrawList* dl, ImVec2 center, ImU32 color, float scale)
    {
        const ImVec2 area = ImVec2((float)mark.width, (float)mark.height) * scale;
        const ImVec2 min  = scale == 1.f ? ImFloor(center - area * 0.5f + ImVec2(0.5f, 0.5f)) : center - area * 0.5f;
        dl->AddImage(mark.id, min, min + area, ImVec2(0.f, 0.f), ImVec2(1.f, 1.f), color);
    }
}
