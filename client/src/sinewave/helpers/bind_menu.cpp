
// ================================================================================
// Community links:
// - @imguisource_bot
// - @ImGui_Source_FIXNEY (ImGui Source)
// - @il2cpp_src (shit src 🧨)
// ================================================================================

#include "helpers/bind_menu.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/popup.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

namespace
{
    constexpr float width   = 248.f;
    constexpr float pad     = 12.f;
    constexpr float label_h = 24.f;
    constexpr float seg_h   = 30.f;

    constexpr const char* names[] = { "Hold", "Toggle", "Always" };
    constexpr int         count   = IM_ARRAYSIZE(names);

    struct state
    {
        ImGuiID      owner        = 0;
        bool         open         = false;
        int          opened_frame = -1;
        rect         button;
        const char*  label        = "";
        bind_mode*   mode         = nullptr;
        float        picked_at    = 0.f;
        float        hover[count] = {};
        anim::span   pill{};
        anim::spring reveal;
    } menu;

    void draw_modes(ImDrawList* dl, const rect& box)
    {
        const rect   inner   = box.inset(3.f);
        const float  cell    = inner.width() / (float)count;
        const ImVec2 mouse   = ImGui::GetIO().MousePos;
        int          hovered = -1;
        if (menu.open && inner.contains(mouse))
            hovered = ImClamp((int)((mouse.x - inner.min.x) / cell), 0, count - 1);
        if (hovered >= 0)
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                *menu.mode     = (bind_mode)hovered;
                menu.picked_at = anim::now();
            }
        }

        dl->AddRectFilled(box.min, box.max, colors::fill, layout::field_radius);
        for (int i = 0; i < count; ++i)
        {
            menu.hover[i] = anim::approach(menu.hover[i], hovered == i ? 1.f : 0.f, 18.f);
            const ImU32 ink = colors::mix(colors::text_soft, colors::text, menu.hover[i]);
            draw::text(dl, fonts::body(), draw::cell(inner, i, count), ink, names[i], 0.5f);
        }

        const float mode = (float)*menu.mode;
        anim::slide(menu.pill, mode, mode + 1.f);
        const rect pill(inner.min + ImVec2(cell * menu.pill.from, 0.f), ImVec2(inner.min.x + cell * menu.pill.to, inner.max.y));
        draw::segment_pill(dl, pill, inner, names, count, 1.f);
    }
}

namespace bind_menu
{
    void open(ImGuiID owner, const rect& button, const char* label, bind_mode* mode)
    {
        menu              = {};
        menu.owner        = owner;
        menu.open         = true;
        menu.opened_frame = ImGui::GetFrameCount();
        menu.button       = button;
        menu.label        = label;
        menu.mode         = mode;
        menu.pill         = { (float)*mode, (float)*mode + 1.f };
    }

    void close()                    { menu.open = false; }
    bool is_open()                  { return menu.open; }
    bool is_open_for(ImGuiID owner) { return menu.open && menu.owner == owner; }

    void render()
    {
        const float s = popup::reveal(menu.reveal, menu.open);
        if (!menu.mode || (!menu.open && s < 0.01f))
            return;

        ImDrawList*      dl    = ImGui::GetForegroundDrawList();
        const rect       box   = popup::place(menu.button, ImVec2(width, pad * 2.f + label_h + seg_h), 8.f);
        const draw::mark start = popup::begin(dl, box, 0.06f);

        rect       inner = box.inset(pad);
        const rect label = inner.cut_top(label_h).offset(ImVec2(2.f, -2.f));
        draw::text(dl, fonts::caption(), label, colors::text_muted, menu.label);
        draw_modes(dl, inner);

        const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        const bool away    = clicked && !box.contains(ImGui::GetIO().MousePos);
        const bool fresh   = ImGui::GetFrameCount() == menu.opened_frame;
        if (menu.open && !fresh && (away || ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
            menu.open = false;
        if (menu.picked_at > 0.f && anim::now() - menu.picked_at > 0.3f)
            menu.open = false;
        popup::end(dl, start, box, menu.button, menu.button.center().x, s);
    }
}
