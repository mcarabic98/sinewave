
// ================================================================================
// /// ========================================= ///
// /// Bot: @imguisource_bot
// /// ImGui Source: @ImGui_Source_FIXNEY
// /// shit src 🧨: @il2cpp_src
// /// ========================================= ///
// ================================================================================

#include "helpers/row_menu.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/popup.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

namespace
{
    constexpr float width     = 148.f;
    constexpr float pad       = 6.f;
    constexpr int   max_items = 6;

    struct state
    {
        ImGuiID            owner        = 0;
        bool               open         = false;
        int                opened_frame = -1;
        rect               button;
        const char* const* items  = nullptr;
        int                count  = 0;
        int                picked = -1;
        bool               asked  = false;
        float              hover[max_items] = {};
        anim::spring       reveal;
    } menu;

    void click(const rect& box, int hovered)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            menu.open = false;
        if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            return;
        // delete asks twice
        if (hovered == menu.count - 1 && !menu.asked)
        {
            menu.asked = true;
            return;
        }
        if (hovered >= 0)
            menu.picked = hovered;
        if (hovered >= 0 || !box.contains(ImGui::GetIO().MousePos))
            menu.open = false;
    }
}

namespace row_menu
{
    void open(ImGuiID owner, const rect& button, const char* const* items, int count)
    {
        IM_ASSERT(count <= max_items);
        menu              = {};
        menu.owner        = owner;
        menu.open         = true;
        menu.opened_frame = ImGui::GetFrameCount();
        menu.button       = button;
        menu.items        = items;
        menu.count        = count;
    }

    void close()                    { menu.open = false; }
    bool is_open()                  { return menu.open; }
    bool is_open_for(ImGuiID owner) { return menu.open && menu.owner == owner; }

    int take(ImGuiID owner)
    {
        if (menu.owner != owner)
            return -1;
        const int picked = menu.picked;
        menu.picked = -1;
        return picked;
    }

    void render()
    {
        const float s = popup::reveal(menu.reveal, menu.open);
        if (!menu.items || (!menu.open && s < 0.01f))
            return;

        ImDrawList*      dl    = ImGui::GetForegroundDrawList();
        const ImVec2     size(width, layout::dropdown_item_h * (float)menu.count + pad * 2.f);
        const rect       box   = popup::place(menu.button, size);
        const draw::mark start = popup::begin(dl, box, 0.09f);

        rect         inner   = box.inset(pad);
        const ImVec2 mouse   = ImGui::GetIO().MousePos;
        int          hovered = -1;
        if (menu.open && inner.contains(mouse))
            hovered = ImMin((int)((mouse.y - inner.min.y) / layout::dropdown_item_h), menu.count - 1);
        if (hovered >= 0)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        for (int i = 0; i < menu.count; ++i)
        {
            const rect  row  = inner.cut_top(layout::dropdown_item_h);
            const bool  last = i == menu.count - 1;
            const float h    = menu.hover[i] = anim::approach(menu.hover[i], hovered == i ? 1.f : 0.f, 18.f);
            dl->AddRectFilled(row.min, row.max, colors::with_alpha(colors::fill, h), layout::item_radius);
            const ImU32 ink  = last ? colors::danger : colors::mix(colors::text_soft, colors::text, h);
            const char* text = last && menu.asked ? "Sure?" : menu.items[i];
            draw::text(dl, fonts::body(), row.inset(10.f, 0.f).offset(ImVec2(3.f * h, 0.f)), ink, text);
        }
        if (menu.open && ImGui::GetFrameCount() != menu.opened_frame)
            click(box, hovered);
        popup::end(dl, start, box, menu.button, menu.button.center().x, s);
    }
}
