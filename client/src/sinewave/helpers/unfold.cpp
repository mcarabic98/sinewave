
// ================================================================================
// Бот с сурсами: @imguisource_bot
// Основной канал (ImGui Source): @ImGui_Source_FIXNEY
// Дополнительный канал (shit src 🧨): @il2cpp_src
// ================================================================================

#include "helpers/unfold.h"
#include "helpers/draw.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

namespace unfold
{
    panel begin(ImDrawList* dl, const rect& field, float body_height, float reveal)
    {
        const float t      = ImMax(reveal, 0.f);
        const float solid  = ImSaturate(t * 5.f);
        const float radius = layout::field_radius;
        const float grown  = ImFloor(body_height * t);
        const bool  upward = field.max.y + body_height > ImGui::GetIO().DisplaySize.y - 8.f;

        panel p;
        p.box = field;
        if (upward) p.box.min.y -= grown;
        else        p.box.max.y += grown;
        p.body  = rect::from_size(ImVec2(field.min.x, upward ? field.min.y - body_height : field.max.y), ImVec2(field.width(), body_height));
        p.alpha = ImSaturate((t - 0.15f) / 0.6f);

        draw::shadow(dl, p.box, radius, colors::with_alpha(colors::shadow, 0.7f * ImSaturate(t)), 22.f, ImVec2(0.f, 10.f));
        draw::frosted(dl, p.box, radius, solid, 0.09f);
        dl->AddRect(p.box.min, p.box.max, colors::with_alpha(colors::edge, solid), radius);
        dl->PushClipRect(p.box.min, p.box.max, true);
        return p;
    }

    void end(ImDrawList* dl) { dl->PopClipRect(); }
}
