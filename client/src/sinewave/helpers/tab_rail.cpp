
// ================================================================================
// Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
// ================================================================================

#include "helpers/tab_rail.h"
#include "helpers/widgets.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

namespace tab_rail
{
    int draw(const rect& rail, const icons::icon* tabs, int count, int current)
    {
        ImDrawList* dl      = ImGui::GetWindowDrawList();
        const rect  inner   = rail.inset(layout::rail_pad);
        const float step    = layout::rail_tile + layout::rail_gap;
        int         clicked = -1;
        auto row = [&](int i)
        {
            return rect::from_size(inner.min + ImVec2(0.f, step * (float)i), ImVec2(inner.width(), layout::rail_tile));
        };

        dl->AddRectFilled(rail.min, rail.max, colors::card, layout::card_radius);
        for (int i = 0; i < count; ++i)
        {
            const rect r = row(i);
            ImGui::PushID(i);
            bool hovered = false;
            if (widgets::pressable("tab", r, &hovered))
                clicked = i;
            if (hovered)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            const float hover = anim::follow(widgets::key("tab", "hover"), hovered && i != current ? 1.f : 0.f, 16.f);
            ImGui::PopID();
            dl->AddRectFilled(r.min, r.max, colors::with_alpha(colors::fill, hover), layout::item_radius);
            icons::draw(dl, tabs[i], 18, r.center(), colors::mix(colors::text_muted, colors::text, hover));
        }

        ImGuiStorage* storage = ImGui::GetStateStorage();
        if (current >= 0)
            storage->SetInt(ImGui::GetID("last"), current);
        const float      top  = step * (float)storage->GetInt(ImGui::GetID("last"));
        const anim::span y    = anim::glide(ImGui::GetID("pill"), top, top + layout::rail_tile);
        const float      on   = ImSaturate(anim::bounce(ImGui::GetID("pill-on"), current >= 0 ? 1.f : 0.f));
        const float      thin = (1.f - on) * inner.width() * 0.5f;
        const rect       pill(ImVec2(inner.min.x + thin, inner.min.y + y.from), ImVec2(inner.max.x - thin, inner.min.y + y.to));
        dl->AddRectFilled(pill.min, pill.max, colors::accent(on), layout::item_radius);
        dl->PushClipRect(pill.min, pill.max, true);
        for (int i = 0; i < count; ++i)
            icons::draw(dl, tabs[i], 18, row(i).center(), colors::with_alpha(colors::ink, on));
        dl->PopClipRect();
        return clicked;
    }
}
