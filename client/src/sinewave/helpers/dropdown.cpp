
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#include "helpers/dropdown.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/unfold.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

#include <vector>

namespace
{
    constexpr float pad         = 6.f;
    constexpr float item_pad    = 12.f;
    constexpr float settle_time = 0.16f;

    struct state
    {
        ImGuiID            owner = 0;
        bool               open  = false;
        rect               field;
        const char*        label  = "";
        const char* const* items  = nullptr;
        int                count  = 0;
        int*               index  = nullptr;
        bool*              picked = nullptr;
        std::vector<anim::spring> on;
        std::vector<float> hover;
        anim::spring       reveal;
        anim::span         pill{};
        float              close_at = 0.f;
    } list;

    void start(ImGuiID owner, const rect& field, const char* label, const char* const* items, int count)
    {
        list       = {};
        list.owner = owner;
        list.open  = true;
        list.field = field;
        list.label = label;
        list.items = items;
        list.count = count;
        list.on.assign(count, {});
        list.hover.assign(count, 0.f);
    }

    void update(const rect& body, int hovered)
    {
        if (list.close_at > 0.f)
        {
            if (anim::now() >= list.close_at)
                list.open = false;
            return;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            list.open = false;
        if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            return;
        if (hovered >= 0 && list.picked)
            list.picked[hovered] = !list.picked[hovered];
        else if (hovered >= 0)
        {
            *list.index   = hovered;
            list.close_at = anim::now() + settle_time;   // let the pill land
        }
        else if (!body.contains(ImGui::GetIO().MousePos))
            list.open = false;
    }
}

namespace dropdown
{
    void open(ImGuiID owner, const rect& field, const char* label, const char* const* items, int count, int* index)
    {
        start(owner, field, label, items, count);
        list.index = index;
        list.pill  = { (float)*index, (float)*index + 1.f };
    }

    void open_multi(ImGuiID owner, const rect& field, const char* label, const char* const* items, int count, bool* picked)
    {
        start(owner, field, label, items, count);
        list.picked = picked;
        for (int i = 0; i < count; ++i)
            list.on[i].value = picked[i] ? 1.f : 0.f;
    }

    void close()                    { list.open = false; }
    bool is_open()                  { return list.open; }
    bool is_open_for(ImGuiID owner) { return list.open && list.owner == owner; }

    void draw_field(ImDrawList* dl, const rect& field, const char* label, const char* value, float flip, float alpha)
    {
        rect line = field.inset(layout::field_pad, 0.f);
        draw::chevron(dl, line.cut_right(9.f, 8.f).center(), flip, colors::with_alpha(colors::text_muted, alpha));
        draw::text(dl, fonts::body(), line, colors::with_alpha(colors::text_muted, alpha), label);
        line.min.x += draw::measure(fonts::body(), label).x + 12.f;
        const ImU32 ink = colors::with_alpha(colors::text, alpha);
        if (draw::measure(fonts::body(), value).x <= line.width())
            draw::text(dl, fonts::body(), line, ink, value, 1.f);
        else
            draw::text_fit(dl, fonts::body(), line, ink, value);
    }

    std::string summary(const char* const* items, int count, const bool* picked)
    {
        std::string text;
        int         n = 0;
        for (int i = 0; i < count; ++i)
            if (picked[i])
                text += (n++ ? ", " : "") + std::string(items[i]);
        if (n == 0)     return "None";
        if (n == count) return "All";
        return n > 2 ? std::to_string(n) + " selected" : text;
    }

    void render()
    {
        const float reveal = list.reveal.update(list.open ? 1.f : 0.f, 300.f, list.open ? 25.f : 38.f);
        if (!list.items || (!list.open && reveal < 0.01f))
            return;

        ImDrawList*         dl    = ImGui::GetForegroundDrawList();
        const float         row_h = layout::dropdown_item_h;
        const unfold::panel p     = unfold::begin(dl, list.field, row_h * (float)list.count + pad * 2.f, reveal);
        const rect          inner = p.body.inset(pad);
        const ImVec2        mouse = ImGui::GetIO().MousePos;

        int hovered = -1;
        if (list.open && inner.contains(mouse))
            hovered = ImClamp((int)((mouse.y - inner.min.y) / row_h), 0, list.count - 1);
        if (hovered >= 0)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (list.open)
            update(p.body, hovered);

        const std::string value = list.picked ? summary(list.items, list.count, list.picked) : list.items[*list.index];
        draw_field(dl, list.field, list.label, value.c_str(), ImSaturate(reveal), ImSaturate(reveal * 5.f));

        const ImVec2 size(inner.width(), row_h);
        rect         pill;
        if (list.index)
        {
            const float target = (float)*list.index;
            anim::slide(list.pill, target, target + 1.f, 1.2f);
            pill = rect(inner.min + ImVec2(0.f, list.pill.from * row_h), ImVec2(inner.max.x, inner.min.y + list.pill.to * row_h));
        }
        for (int i = 0; i < list.count; ++i)
        {
            rect row = rect::from_size(inner.min + ImVec2(0.f, row_h * (float)i), size);
            const float t     = ImSaturate(reveal * (1.f + 0.14f * (float)list.count) - 0.14f * (float)(i + 1));
            const float alpha = p.alpha * t;
            list.hover[i] = anim::approach(list.hover[i], hovered == i ? 1.f : 0.f, 18.f);
            dl->AddRectFilled(row.min, row.max, colors::with_alpha(colors::fill, list.hover[i] * p.alpha), layout::item_radius);
            row = row.inset(item_pad, 0.f).offset(ImVec2(4.f * list.hover[i], (1.f - t) * -10.f));

            float lit = list.hover[i];
            if (list.picked)
            {
                const float on = list.on[i].update(list.picked[i] ? 1.f : 0.f, 560.f, 24.f);
                lit            = ImMax(lit, ImSaturate(on));
                draw::check_box(dl, row.cut_left(layout::check_size, 10.f).center(), on, list.hover[i], alpha);
            }
            draw::text(dl, fonts::body(), row, colors::with_alpha(colors::mix(colors::text_soft, colors::text, lit), alpha), list.items[i]);
        }

        if (list.index)
        {
            dl->AddRectFilled(pill.min, pill.max, colors::with_alpha(colors::white, p.alpha), layout::item_radius);
            dl->PushClipRect(pill.min, pill.max, true);
            for (int i = 0; i < list.count; ++i)
                draw::text(dl, fonts::body(), rect::from_size(inner.min + ImVec2(0.f, row_h * (float)i), size).inset(item_pad, 0.f),
                           colors::with_alpha(colors::ink, p.alpha), list.items[i]);
            dl->PopClipRect();
        }
        unfold::end(dl);
    }
}
