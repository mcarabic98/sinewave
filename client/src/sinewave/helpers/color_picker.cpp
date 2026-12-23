
// ================================================================================
// Origin: @imguisource_bot
// Community:
//  - ImGui Source: @ImGui_Source_FIXNEY
//  - shit src 🧨: @il2cpp_src
// ================================================================================

#include "helpers/color_picker.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/icons.h"
#include "helpers/popup.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    enum class drag { none, square, hue, opacity };

    constexpr float pad       = 10.f;
    constexpr float square_d  = 216.f;
    constexpr float bar_h     = 8.f;
    constexpr float bar_gap   = 9.f;
    constexpr float foot_h    = 28.f;
    constexpr float percent_w = 56.f;
    constexpr float cell      = bar_h * 0.5f;

    struct button
    {
        float hover = 0.f;
        float flash = 0.f;
    };

    struct state
    {
        ImGuiID      owner = 0;
        bool         open  = false;
        int          opened_frame = 0;
        rect         anchor;
        ImU32*       target  = nullptr;
        bool         opacity = true;
        float        h = 0.f, s = 0.f, v = 0.f, a = 1.f;
        float        show_h = 0.f, show_s = 0.f, show_v = 0.f, show_a = 1.f;
        button       copy, paste;
        bool         can_paste = false;
        drag         dragging  = drag::none;
        anim::spring reveal;
    } picker;

    ImU32 hsv(float h, float s, float v, float alpha = 1.f)
    {
        float r, g, b;
        ImGui::ColorConvertHSVtoRGB(ImMin(h, 0.999f), s, v, r, g, b);
        return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, alpha));
    }

    void read_target()
    {
        const ImVec4 c = ImGui::ColorConvertU32ToFloat4(*picker.target);
        float h;
        ImGui::ColorConvertRGBtoHSV(c.x, c.y, c.z, h, picker.s, picker.v);
        if (picker.s > 0.f)
            picker.h = h;   // greys have no hue
        picker.a = c.w;
    }

    void write_target() { *picker.target = hsv(picker.h, picker.s, picker.v, picker.a); }

    bool read_clipboard(ImU32& color)
    {
        const char* text = ImGui::GetClipboardText();
        if (!text)
            return false;
        text += *text == '#';
        if (std::strlen(text) != 6 || std::strspn(text, "0123456789abcdefABCDEF") != 6)
            return false;
        color = colors::rgb((unsigned)std::strtoul(text, nullptr, 16));
        return true;
    }

    void shade(ImDrawList* dl, int first, const rect& r, bool vertical, ImU32 from, ImU32 to)
    {
        for (int i = first; i < dl->VtxBuffer.Size; ++i)
        {
            ImDrawVert& v = dl->VtxBuffer[i];
            const float t = vertical ? (v.pos.y - r.min.y) / r.height() : (v.pos.x - r.min.x) / r.width();
            const float coverage = (float)(v.col >> IM_COL32_A_SHIFT) / 255.f;
            v.col = colors::with_alpha(colors::mix(from, to, ImSaturate(t)), coverage);
        }
    }

    void fill_gradient(ImDrawList* dl, const rect& r, float radius, bool vertical, ImU32 from, ImU32 to)
    {
        const int first = dl->VtxBuffer.Size;
        dl->AddRectFilled(r.min, r.max, IM_COL32_WHITE, radius);
        shade(dl, first, r, vertical, from, to);
    }

    void draw_square(ImDrawList* dl, const rect& r)
    {
        fill_gradient(dl, r, layout::item_radius, false, colors::white, hsv(picker.show_h, 1.f, 1.f));
        fill_gradient(dl, r, layout::item_radius, true, colors::rgb(0x000000, 0.f), colors::rgb(0x000000));

        const ImVec2 c(ImLerp(r.min.x, r.max.x, picker.show_s), ImLerp(r.max.y, r.min.y, picker.show_v));
        const float  size = picker.dragging == drag::square ? 8.f : 6.5f;
        dl->AddCircleFilled(c, size, *picker.target | IM_COL32_A_MASK, 32);
        dl->AddCircle(c, size + 1.f, colors::rgb(0x000000, 0.25f), 32, 1.f);
        dl->AddCircle(c, size, colors::white, 32, 2.f);
    }

    void draw_hue(ImDrawList* dl, const rect& r)
    {
        const float round = bar_h * 0.5f;
        const ImU32 red   = hsv(0.f, 1.f, 1.f);
        dl->AddRectFilled(r.min, ImVec2(r.min.x + round, r.max.y), red, round, ImDrawFlags_RoundCornersLeft);
        dl->AddRectFilled(ImVec2(r.max.x - round, r.min.y), r.max, red, round, ImDrawFlags_RoundCornersRight);
        const float x0 = r.min.x + round, step = (r.width() - round * 2.f) / 6.f;
        for (int i = 0; i < 6; ++i)
        {
            const ImU32 a = hsv((float)i / 6.f, 1.f, 1.f), b = i == 5 ? red : hsv((float)(i + 1) / 6.f, 1.f, 1.f);
            dl->AddRectFilledMultiColor(ImVec2(x0 + step * (float)i, r.min.y), ImVec2(x0 + step * (float)(i + 1), r.max.y), a, b, b, a);
        }
    }

    void draw_opacity(ImDrawList* dl, const rect& r)
    {
        const int columns = (int)(r.width() / cell);
        dl->AddRectFilled(r.min, r.max, colors::rgb(0x55555A), bar_h * 0.5f);
        for (int x = 0; x < columns; ++x)
        {
            const int    y = x & 1;
            const ImVec2 p = r.min + ImVec2((float)x, (float)y) * cell;

            ImDrawFlags corner = ImDrawFlags_RoundCornersNone;
            if (x == 0)
                corner = ImDrawFlags_RoundCornersTopLeft;
            else if (x == columns - 1)
                corner = y ? ImDrawFlags_RoundCornersBottomRight : ImDrawFlags_RoundCornersTopRight;
            dl->AddRectFilled(p, p + ImVec2(cell, cell), colors::rgb(0x9A9AA0), cell, corner);
        }
        const ImU32 full = hsv(picker.show_h, picker.show_s, picker.show_v);
        fill_gradient(dl, r, bar_h * 0.5f, false, colors::with_alpha(full, 0.f), full);
    }

    void draw_handle(ImDrawList* dl, const rect& bar, float t, ImU32 color, bool held)
    {
        const ImVec2 c(ImLerp(bar.min.x + cell, bar.max.x - cell, t), bar.center().y);
        const ImVec2 half(4.5f, held ? 8.5f : 7.5f);
        dl->AddRectFilled(c - half - ImVec2(1.f, 1.f), c + half + ImVec2(1.f, 1.f), colors::rgb(0x000000, 0.25f), 5.f);
        dl->AddRectFilled(c - half, c + half, colors::white, 4.f);
        dl->AddRectFilled(c - half + ImVec2(2.f, 2.f), c + half - ImVec2(2.f, 2.f), color, 2.5f);
    }

    bool foot_button(ImDrawList* dl, const rect& r, icons::icon glyph, button& b, bool enabled)
    {
        const bool over = picker.open && enabled && picker.dragging == drag::none && r.contains(ImGui::GetIO().MousePos);
        const bool clicked = over && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (over)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        b.hover = anim::approach(b.hover, over ? 1.f : 0.f, 18.f);
        b.flash = clicked ? 1.f : anim::approach(b.flash, 0.f, 4.f);
        const ImU32 color = colors::mix(colors::mix(colors::text_soft, colors::white, b.hover), colors::accent(), b.flash);
        icons::draw(dl, glyph, 16, r.center(), colors::with_alpha(color, enabled ? 1.f : 0.4f));
        return clicked;
    }

    void draw_foot(ImDrawList* dl, rect r)
    {
        if (picker.opacity)
        {
            const rect box = r.cut_right(percent_w, 8.f);
            char text[8];
            snprintf(text, sizeof(text), "%d%%", (int)(picker.a * 100.f + 0.5f));
            dl->AddRectFilled(box.min, box.max, colors::fill, layout::item_radius);
            draw::text(dl, fonts::body(), box, colors::text_soft, text, 0.5f);
        }
        dl->AddRectFilled(r.min, r.max, colors::fill, layout::item_radius);

        r.cut_right(4.f);
        const rect paste = r.cut_right(24.f);
        const rect copy  = r.cut_right(24.f, 4.f);
        dl->AddRectFilled(ImVec2(r.max.x, r.min.y + 7.f), ImVec2(r.max.x + 1.f, r.max.y - 7.f), colors::edge);
        draw::text(dl, fonts::body(), r.inset(10.f, 0.f), colors::text_soft, draw::hex(*picker.target).c_str());

        if (foot_button(dl, copy, icons::icon::copy, picker.copy, true))
        {
            ImGui::SetClipboardText(draw::hex(*picker.target).c_str());
            picker.can_paste = true;
        }
        ImU32 color = 0;
        if (foot_button(dl, paste, icons::icon::paste, picker.paste, picker.can_paste) && read_clipboard(color))
        {
            *picker.target = colors::with_alpha(color, picker.a);
            read_target();
        }
    }

    void update_drag(const rect& square, const rect& hue, const rect& opacity)
    {
        const ImVec2 mouse       = ImGui::GetIO().MousePos;
        const bool   over_square = square.contains(mouse);
        const bool   over_hue    = hue.inset(-4.f, -4.f).contains(mouse);
        const bool   over_alpha  = picker.opacity && opacity.inset(-4.f, -4.f).contains(mouse);
        if (over_square || over_hue || over_alpha || picker.dragging != drag::none)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            picker.dragging = over_square ? drag::square : over_hue ? drag::hue : over_alpha ? drag::opacity : drag::none;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
            picker.dragging = drag::none;

        const float along = ImSaturate((mouse.x - hue.min.x - cell) / (hue.width() - cell * 2.f));
        switch (picker.dragging)
        {
        case drag::none: return;
        case drag::square:
            picker.s = ImSaturate((mouse.x - square.min.x) / square.width());
            picker.v = 1.f - ImSaturate((mouse.y - square.min.y) / square.height());
            break;
        case drag::hue:     picker.h = along; break;
        case drag::opacity: picker.a = along; break;
        }
        write_target();
    }

    rect place()
    {
        const float  bars = (bar_gap + bar_h) * (picker.opacity ? 2.f : 1.f);
        const ImVec2 size(square_d + pad * 2.f, square_d + bars + bar_gap + 2.f + foot_h + pad * 2.f);
        return popup::place(picker.anchor, size);
    }
}

namespace color_picker
{
    void open(ImGuiID owner, const rect& anchor, ImU32* target, bool opacity)
    {
        picker         = {};
        picker.owner   = owner;
        picker.open    = true;
        picker.anchor  = anchor;
        picker.target  = target;
        picker.opacity = opacity;
        picker.opened_frame = ImGui::GetFrameCount();
        read_target();
        picker.show_h = picker.h;
        picker.show_s = picker.s;
        picker.show_v = picker.v;
        picker.show_a = picker.a;
        ImU32 ignored;
        picker.can_paste = read_clipboard(ignored);
    }

    void close()                    { picker.open = false; picker.dragging = drag::none; }
    bool is_open()                  { return picker.open; }
    bool is_open_for(ImGuiID owner) { return picker.open && picker.owner == owner; }

    ImU32 dot_color(ImU32 color)
    {
        const float a = (float)(color >> IM_COL32_A_SHIFT) / 255.f;
        return colors::with_alpha(color | IM_COL32_A_MASK, 0.4f + 0.6f * a);
    }

    void draw_field(ImDrawList* dl, const rect& field, const char* label, ImU32 color, float alpha)
    {
        rect line = field.inset(layout::field_pad, 0.f);
        draw::text(dl, fonts::body(), line, colors::with_alpha(colors::text_muted, alpha), label);
        dl->AddCircleFilled(line.cut_right(16.f, 9.f).center(), 8.f, colors::with_alpha(dot_color(color), alpha), 32);
        draw::text(dl, fonts::body(), line, colors::with_alpha(colors::text, alpha), draw::hex(color).c_str(), 1.f);
    }

    void render()
    {
        const float reveal = popup::reveal(picker.reveal, picker.open);
        if (!picker.target || (!picker.open && reveal < 0.01f))
            return;

        ImDrawList*      dl    = ImGui::GetForegroundDrawList();
        const rect       box   = place();
        const draw::mark start = popup::begin(dl, box, 0.02f);

        rect       body    = box.inset(pad);
        const rect square  = body.cut_top(square_d, bar_gap);
        const rect hue     = body.cut_top(bar_h, bar_gap);
        const rect opacity = picker.opacity ? body.cut_top(bar_h, bar_gap) : rect();
        const bool fresh   = ImGui::GetFrameCount() == picker.opened_frame;
        if (picker.open && !fresh)
            update_drag(square, hue, opacity);

        picker.show_h = anim::approach(picker.show_h, picker.h, 34.f);
        picker.show_s = anim::approach(picker.show_s, picker.s, 34.f);
        picker.show_v = anim::approach(picker.show_v, picker.v, 34.f);
        picker.show_a = anim::approach(picker.show_a, picker.a, 34.f);

        draw_square(dl, square);
        draw_hue(dl, hue);
        draw_handle(dl, hue, picker.show_h, hsv(picker.show_h, 1.f, 1.f), picker.dragging == drag::hue);
        if (picker.opacity)
        {
            draw_opacity(dl, opacity);
            draw_handle(dl, opacity, picker.show_a, hsv(picker.show_h, picker.show_s, picker.show_v), picker.dragging == drag::opacity);
        }
        draw_foot(dl, body.cut_bottom(foot_h));

        const bool clicked_away = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !box.contains(ImGui::GetIO().MousePos);
        if (picker.open && !fresh && (clicked_away || ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
            close();

        popup::end(dl, start, box, picker.anchor, picker.anchor.max.x - 8.f, reveal);
    }
}
