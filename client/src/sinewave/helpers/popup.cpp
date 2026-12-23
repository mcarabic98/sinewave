
// ================================================================================
// Сурс взят из бота @imguisource_bot
// Подпишись на ImGui Source: t.me/ImGui_Source_FIXNEY
// Подпишись на shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "helpers/popup.h"
#include "helpers/bind_menu.h"
#include "helpers/color_picker.h"
#include "helpers/dropdown.h"
#include "helpers/row_menu.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

namespace popup
{
    rect place(const rect& button, ImVec2 size, float gap)
    {
        const ImVec2 limit = ImGui::GetIO().DisplaySize - ImVec2(8.f, 8.f);
        float        y     = button.max.y + gap;
        if (y + size.y > limit.y)
            y = button.min.y - gap - size.y;   // flip up
        y = ImClamp(y, 8.f, ImMax(8.f, limit.y - size.y));
        return rect::from_size(ImFloor(ImVec2(ImMax(8.f, button.max.x - size.x), y)), size);
    }

    float reveal(anim::spring& s, bool open) { return s.update(open ? 1.f : 0.f, 340.f, open ? 25.f : 38.f); }

    draw::mark begin(ImDrawList* dl, const rect& box, float lift)
    {
        const draw::mark start = draw::begin(dl);
        draw::shadow(dl, box, layout::card_radius, colors::with_alpha(colors::shadow, 0.7f), 22.f, ImVec2(0.f, 10.f));
        draw::frosted(dl, box, layout::card_radius, 1.f, lift);
        dl->AddRect(box.min, box.max, colors::edge, layout::card_radius);
        return start;
    }

    void end(ImDrawList* dl, draw::mark start, const rect& box, const rect& button, float from_x, float reveal)
    {
        const bool   above = box.min.y < button.min.y;
        const ImVec2 corner(from_x, above ? box.max.y : box.min.y);
        const ImVec2 slide(0.f, (above ? 6.f : -6.f) * (1.f - ImMin(reveal, 1.f)));
        draw::transform(dl, start, corner, 0.92f + 0.08f * reveal, slide, ImSaturate(reveal * 1.6f), true);
    }

    bool any_open()
    {
        return dropdown::is_open() || row_menu::is_open() || bind_menu::is_open() || color_picker::is_open();
    }

    void close_all()
    {
        dropdown::close();
        row_menu::close();
        bind_menu::close();
        color_picker::close();
    }

    void render_all()
    {
        dropdown::render();
        row_menu::render();
        color_picker::render();
        bind_menu::render();
    }
}
