
// ================================================================================
// Наш телеграм бот: t.me/imguisource_bot
// Наш канал ImGui Source: t.me/ImGui_Source_FIXNEY
// Второй канал shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "helpers/widgets.h"
#include "helpers/color_picker.h"
#include "helpers/draw.h"
#include "helpers/dropdown.h"
#include "helpers/fonts.h"
#include "helpers/popup.h"
#include "helpers/tooltip.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/config.h"
#include "theme/layout.h"

#include "imgui_internal.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace
{
    ImGuiID            listening_key  = 0;
    int                listening_from = 0;
    rect               last;
    ImDrawListSplitter card_layers;
    draw::mark         card_start{};
    int                rows_first = 0;
    float              rows_on    = 1.f;
    ImGuiID            opened     = 0;   // scroll to it
    float              opened_end = 0.f;

    float  page_entered = 0.f;
    ImVec2 page_from{ 0.f, 26.f };

    float hover_anim(const char* id, bool on)
    {
        return anim::follow(widgets::key(id, "hover"), on ? 1.f : 0.f, 16.f);
    }

    void hand_cursor(bool hovered)
    {
        if (hovered)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    void draw_switch(const rect& area, bool value, float on, float hover, bool held)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const rect  box(ImFloor(area.min), ImFloor(area.min) + area.size());
        const float h    = box.height();
        const float lean = held ? 5.f : 0.f;
        const float left = value ? box.width() - h : 0.f;
        const anim::span knob = anim::glide(widgets::key("enabled", "knob"), left - (value ? lean : 0.f), left + h + (value ? 0.f : lean));

        const ImU32 off = colors::mix(colors::switch_off, colors::ring, hover * 0.5f);
        dl->AddRectFilled(box.min, box.max, widgets::faded(colors::mix(off, colors::accent(), on)), h * 0.5f);
        dl->AddRectFilled(ImVec2(box.min.x + knob.from + 2.f, box.min.y + 2.f), ImVec2(box.min.x + knob.to - 2.f, box.max.y - 2.f),
                          widgets::faded(colors::white), h * 0.5f - 2.f);
    }

    void draw_pulse(const rect& r, float radius, ImGuiID id)
    {
        const float t = anim::since(id, 0.5f);
        if (t >= 1.f)
            return;
        const float grow = anim::ease_out_cubic(t) * 6.f;
        ImGui::GetWindowDrawList()->AddRect(r.min - ImVec2(grow, grow), r.max + ImVec2(grow, grow),
                                            widgets::faded(colors::accent((1.f - t) * 0.7f)), radius + grow, 0, 1.5f);
    }

    rect button_line(rect& body)
    {
        const rect row = body.cut_top(layout::button_h);
        return row.align_left(ImVec2(row.width(), layout::field_h));
    }

    bool field_button(const char* id, const rect& field, bool open)
    {
        bool hovered = false;
        const bool pressed = widgets::pressable(id, field, &hovered);
        hand_cursor(hovered);
        const float hover = hover_anim(id, hovered || open);
        const ImU32 fill  = colors::mix(colors::fill, colors::fill_hot, hover);
        ImGui::GetWindowDrawList()->AddRectFilled(field.min, field.max, widgets::faded(fill), layout::field_radius);
        return pressed;
    }

    void color_dot(const char* label, ImU32* color, bool used, const rect& spot)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImGui::PushID(label);
        const ImGuiID owner = ImGui::GetID("picker");
        bool hovered = false;
        if (widgets::pressable("color", spot.inset(-6.f, 4.f), &hovered))
            color_picker::open(owner, spot.align_center(ImVec2(20.f, 20.f)), color);
        hand_cursor(hovered);
        const float hover = hover_anim("color", hovered || color_picker::is_open_for(owner));
        const float on    = anim::follow(widgets::key("color", "used"), used ? 1.f : 0.45f, 16.f);
        ImGui::PopID();
        dl->AddCircleFilled(spot.center(), 8.f, widgets::faded(colors::with_alpha(color_picker::dot_color(*color), on)), 32);
        dl->AddCircle(spot.center(), 8.f + 2.5f * hover, widgets::faded(colors::with_alpha(colors::white, 0.18f + 0.5f * hover)), 32, 1.2f);
    }

    void listen_for_key(ImGuiID id, ImGuiKey* bound, const rect& row)
    {
        if (ImGui::GetFrameCount() <= listening_from)
            return;
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k)
        {
            const ImGuiKey pressed = (ImGuiKey)k;
            const bool     ignored = pressed == ImGuiKey_MouseLeft || pressed == ImGuiKey_MouseWheelX || pressed == ImGuiKey_MouseWheelY ||
                                     (pressed >= ImGuiKey_ReservedForModCtrl && pressed <= ImGuiKey_ReservedForModSuper);
            if (ignored || !ImGui::IsKeyPressed(pressed, false))
                continue;
            if (pressed == ImGuiKey_Backspace || pressed == ImGuiKey_Delete)
                *bound = ImGuiKey_None;
            else if (pressed != ImGuiKey_Escape)
                *bound = pressed;
            listening_key = 0;
            return;
        }
        if (listening_key == id && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !row.contains(ImGui::GetIO().MousePos))
            listening_key = 0;
    }
}

namespace widgets
{
    bool pressable(const char* id, const rect& r, bool* hovered, bool* held)
    {
        const ImGuiID gid = ImGui::GetID(id);
        const ImRect  bb(r.min, r.max);
        bool h = false, d = false, pressed = false;
        if (ImGui::ItemAdd(bb, gid))
            pressed = ImGui::ButtonBehavior(bb, gid, &h, &d);
        if (hovered) *hovered = h;
        if (held)    *held    = d;
        return pressed;
    }

    ImGuiID key(const char* id, const char* what) { return ImHashStr(what, 0, ImGui::GetID(id)); }
    ImU32   faded(ImU32 color)                    { return colors::with_alpha(color, ImGui::GetStyle().Alpha); }

    void enter_page(ImVec2 from)
    {
        page_entered = anim::now();
        page_from    = from;
    }

    page begin_page(const char* id, const rect& content)
    {
        ImGui::PushID(id);
        page p;
        p.id   = ImGui::GetID("page");
        p.view = content;

        ImGuiStorage* storage = ImGui::GetStateStorage();
        const float   extent  = ImMax(0.f, storage->GetFloat(ImHashStr("height", 0, p.id), 0.f) - content.height());
        float*        target  = storage->GetFloatRef(ImHashStr("target", 0, p.id), 0.f);
        if (content.contains(ImGui::GetIO().MousePos) && ImGui::IsWindowHovered() && !popup::any_open())
            *target -= ImGui::GetIO().MouseWheel * 60.f;
        *target = ImClamp(*target, 0.f, extent);
        const float offset = ImFloor(anim::follow(ImHashStr("offset", 0, p.id), *target, 16.f));

        ImGui::PushClipRect(content.min, content.max, true);
        rect body     = content.offset(ImVec2(0.f, -offset));
        p.top         = body.min.y;
        p.left.bottom = p.right.bottom = body.max.y + extent;
        p.left.area   = body.cut_left(ImFloor((body.width() - layout::gap) * 0.5f), layout::gap);
        p.right.area  = body;
        p.right.order = 0.6f;
        return p;
    }

    void end_page(const page& p)
    {
        ImGui::PopClipRect();
        ImGuiStorage* storage = ImGui::GetStateStorage();
        const float   offset  = storage->GetFloat(ImHashStr("offset", 0, p.id), 0.f);
        const float   height  = ImMax(p.left.end, p.right.end) - p.top;
        storage->SetFloat(ImHashStr("height", 0, p.id), height);
        if (opened_end > p.view.max.y)
            storage->SetFloat(ImHashStr("target", 0, p.id), offset + opened_end - p.view.max.y);
        opened_end = 0.f;

        if (height > p.view.height())
        {
            const float thumb  = ImMax(40.f, p.view.height() * p.view.height() / height);
            const float y      = p.view.min.y + (p.view.height() - thumb) * ImSaturate(offset / (height - p.view.height()));
            const float x      = p.view.max.x + 5.f;
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, y), ImVec2(x + 3.f, y + thumb), faded(colors::ring), 1.5f);
        }
        ImGui::PopID();
    }

    void build_up(draw::mark from, const rect& r, float order)
    {
        const float t = anim::ease_out_cubic((anim::now() - page_entered - order * 0.06f) / 0.45f);
        if (t < 1.f)
            draw::transform(ImGui::GetWindowDrawList(), from, ImVec2(r.center().x, r.min.y), 0.96f + 0.04f * t, page_from * (1.f - t), t);
    }

    rect begin_card(const char* title, const char* description, column& c, bool* enabled)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImGui::PushID(title);
        card_start = draw::begin(dl);
        card_layers.Split(dl, 2);   // card goes under its rows
        card_layers.SetCurrentChannel(dl, 1);

        rect       area = c.area;
        const rect head = area.cut_top(layout::card_head_h);
        rect       line = head.inset(layout::card_pad, 0.f);
        float      on   = 1.f;
        if (enabled)
        {
            const rect box = line.cut_right(layout::switch_size.x, 8.f).align_center(layout::switch_size);
            bool hovered = false, held = false;
            if (pressable("enabled", head, &hovered, &held))
            {
                *enabled = !*enabled;
                opened   = *enabled ? ImGui::GetID("rows") : 0;
            }
            hand_cursor(hovered);
            on = anim::follow(key("enabled", "on"), *enabled ? 1.f : 0.f, 16.f);
            draw_switch(box, *enabled, on, hover_anim("enabled", hovered), held);
        }
        rect words = line.align_left(ImVec2(line.width(), 34.f));
        draw::text(dl, fonts::title(), words.cut_top(18.f), faded(colors::text), title);
        draw::text_fit(dl, fonts::caption(), words, faded(colors::text_muted), description);

        rows_on = anim::follow("rows", !enabled || *enabled ? 1.f : 0.f, 13.f);
        dl->AddRectFilled(ImVec2(head.min.x, head.max.y - 1.f), head.max, faded(colors::with_alpha(colors::line, rows_on)));
        ImGui::BeginDisabled(enabled && !*enabled);
        const float full = ImGui::GetStateStorage()->GetFloat(ImGui::GetID("rows-height"), 0.f);
        const float end  = rows_on < 1.f ? head.max.y + ImFloor(full * rows_on) : FLT_MAX;
        ImGui::PushClipRect(ImVec2(head.min.x, head.max.y), ImVec2(head.max.x, end), true);
        rows_first = dl->VtxBuffer.Size;

        rect body = area.inset(layout::card_pad, 0.f);
        body.min.y += layout::card_pad_top;
        return body;
    }

    void end_card(column& c, const rect& body, card_end end)
    {
        ImGui::PopClipRect();
        ImGui::EndDisabled();

        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (rows_on < 1.f)
            for (int i = rows_first; i < dl->VtxBuffer.Size; ++i)
                dl->VtxBuffer[i].col = colors::with_alpha(dl->VtxBuffer[i].col, rows_on);

        const float top  = c.area.min.y + layout::card_head_h;
        const float full = body.min.y + layout::card_pad_bottom - top;
        ImGui::GetStateStorage()->SetFloat(ImGui::GetID("rows-height"), full);
        c.end = top + ImFloor(full * rows_on);
        if (opened && opened == ImGui::GetID("rows"))
        {
            opened_end = c.end;
            if (rows_on >= 1.f)
                opened = 0;
        }

        // small gaps only
        const float rest   = ImMax(0.f, c.bottom - c.end);
        const float bottom = end == card_end::fill ? c.end + ImFloor(rest * ImSaturate((56.f - rest) / 24.f) * rows_on) : c.end;
        card_layers.SetCurrentChannel(dl, 0);
        dl->AddRectFilled(c.area.min, ImVec2(c.area.max.x, bottom), faded(colors::card), layout::card_radius);
        card_layers.Merge(dl);
        build_up(card_start, c.area, c.order);
        c.order += 1.f;
        c.area.min.y = bottom + layout::gap;
        ImGui::PopID();
    }

    void check_row(const char* label, bool* value, rect& body, ImU32* color)
    {
        ImDrawList* dl  = ImGui::GetWindowDrawList();
        rect        row = body.cut_top(layout::check_h);
        if (color)
            color_dot(label, color, *value, row.cut_right(16.f, 10.f));
        bool hovered = false;
        if (pressable(label, row, &hovered))
            *value = !*value;
        hand_cursor(hovered);
        const float hover = hover_anim(label, hovered);
        const float on    = anim::follow(key(label, "on"), *value ? 1.f : 0.f, 18.f);
        const float pop   = anim::bounce(key(label, "pop"), *value ? 1.f : 0.f, 560.f, 24.f);

        draw::check_box(dl, ImVec2(row.min.x + layout::check_size * 0.5f, row.center().y), pop, hover, ImGui::GetStyle().Alpha);
        row.min.x += layout::check_size + 10.f + 3.f * hover;
        draw::text_fit(dl, fonts::body(), row, faded(colors::mix(colors::text_soft, colors::text, ImMax(on, hover))), label);
    }

    void slider_row(const char* label, float* value, float min, float max, const char* format, rect& body, float step)
    {
        ImDrawList* dl    = ImGui::GetWindowDrawList();
        const rect  row   = body.cut_top(layout::slider_h);
        const rect  words = rect::from_size(row.min + ImVec2(0.f, 6.f), ImVec2(row.width(), 20.f));
        const rect  track = rect::from_size(row.min + ImVec2(0.f, 36.f), ImVec2(row.width(), 4.f));

        bool hovered = false, held = false;
        pressable(label, rect(ImVec2(row.min.x - 6.f, words.max.y), ImVec2(row.max.x + 6.f, row.max.y)), &hovered, &held);
        hand_cursor(hovered || held);

        constexpr float ring = 7.f;
        if (held)
        {
            const float t   = ImSaturate((ImGui::GetIO().MousePos.x - track.min.x - ring) / (track.width() - ring * 2.f));
            const float raw = min + (max - min) * t;
            *value = ImClamp(std::round(raw / step) * step, min, max);
        }
        const float hover = hover_anim(label, hovered || held);
        const float fill  = anim::follow(key(label, "fill"), ImSaturate((*value - min) / (max - min)), 22.f);
        const float shown = anim::follow(key(label, "shown"), *value, 20.f);

        char text[32];
        snprintf(text, sizeof(text), format, shown);
        draw::text(dl, fonts::body(), words, faded(colors::text), label);
        draw::text(dl, fonts::body(), words, faded(colors::text), text, 1.f);

        const ImVec2 knob(track.min.x + ring + (track.width() - ring * 2.f) * fill, track.center().y);
        dl->AddRectFilled(track.min, track.max, faded(colors::track), 2.f);
        if (fill > 0.001f)
            dl->AddRectFilled(track.min, ImVec2(knob.x, track.max.y), faded(colors::accent()), 2.f);
        const float grab = anim::bounce(key(label, "grab"), held ? 1.f : 0.f, 480.f, 22.f);
        dl->AddCircleFilled(knob, ring + ImMax(grab, 0.f) * 8.f, faded(colors::accent(0.28f * ImSaturate(grab))), 32);
        dl->AddCircleFilled(knob, ring + hover + grab, faded(colors::white), 32);
        dl->AddCircleFilled(knob, ring - 3.f + grab * 1.5f, faded(colors::mix(colors::ink, colors::accent(), ImSaturate(grab))), 32);
    }

    void segment_row(const char* label, int* index, const char* const* items, int count, rect& body)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        draw::text(dl, fonts::body(), body.cut_top(layout::segment_label_h), faded(colors::text), label);
        const rect  box   = body.cut_top(layout::field_h);
        const rect  inner = box.inset(3.f);
        const float cell  = inner.width() / (float)count;
        dl->AddRectFilled(box.min, box.max, faded(colors::fill), layout::field_radius);

        const anim::span x    = anim::glide(key(label, "pill"), cell * (float)*index, cell * (float)(*index + 1));
        const rect       pill(ImVec2(inner.min.x + x.from, inner.min.y), ImVec2(inner.min.x + x.to, inner.max.y));

        ImGui::PushID(label);
        for (int i = 0; i < count; ++i)
        {
            ImGui::PushID(i);
            const rect part = draw::cell(inner, i, count);
            bool hovered = false;
            if (pressable("part", part, &hovered))
                *index = i;
            hand_cursor(hovered);
            const float hover = hover_anim("part", hovered);
            ImGui::PopID();

            draw::text(dl, fonts::body(), part, faded(colors::mix(colors::text_soft, colors::text, hover)), items[i], 0.5f);
        }
        ImGui::PopID();

        draw::segment_pill(dl, pill, inner, items, count, ImGui::GetStyle().Alpha);
    }

    void combo_row(const char* label, int* index, const char* const* items, int count, rect& body)
    {
        const rect    field = button_line(body);
        const ImGuiID owner = key(label, "list");
        if (field_button(label, field, dropdown::is_open_for(owner)))
            dropdown::open(owner, field, label, items, count, index);
        dropdown::draw_field(ImGui::GetWindowDrawList(), field, label, items[ImClamp(*index, 0, count - 1)], 0.f, ImGui::GetStyle().Alpha);
    }

    void multi_row(const char* label, bool* picked, const char* const* items, int count, rect& body)
    {
        const rect    field = button_line(body);
        const ImGuiID owner = key(label, "list");
        if (field_button(label, field, dropdown::is_open_for(owner)))
            dropdown::open_multi(owner, field, label, items, count, picked);
        const std::string value = dropdown::summary(items, count, picked);
        dropdown::draw_field(ImGui::GetWindowDrawList(), field, label, value.c_str(), 0.f, ImGui::GetStyle().Alpha);
    }

    void key_row(const char* label, ImGuiKey* bound, rect& body, bind_mode* mode)
    {
        ImDrawList*   dl        = ImGui::GetWindowDrawList();
        ImGuiStorage* storage   = ImGui::GetStateStorage();
        const rect    row       = body.cut_top(layout::value_h);
        const ImGuiID id        = key(label, "listen");
        const bool    listening = listening_key == id;
        const char*   name      = listening ? "Press a key" : key_name(*bound);
        const float   w         = ImFloor(anim::follow(key(label, "width"), ImMax(44.f, draw::measure(fonts::body(), name).x + 22.f), 20.f));
        const rect    chip      = row.align_right(ImVec2(w, layout::chip_h));

        bool hovered = false;
        if (pressable(label, row, &hovered) && !listening)
        {
            listening_key  = id;
            listening_from = ImGui::GetFrameCount();
        }
        hand_cursor(hovered);
        if (mode && hovered && !listening && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
            bind_menu::open(key(label, "modes"), chip, label, mode);
        if (listening)
        {
            listen_for_key(id, bound, row);
            if (!listening_key)
                storage->SetFloat(key(label, "bound-at"), anim::now());
        }

        const float hover = hover_anim(label, hovered || listening);
        ImU32       ink   = *bound == ImGuiKey_None ? colors::text_muted : colors::text;
        if (listening)
            ink = colors::accent(0.65f + 0.35f * std::sin(anim::now() * 6.f));
        draw::text(dl, fonts::body(), row, faded(colors::text), label);
        if (mode)
        {
            float* seen = storage->GetFloatRef(key(label, "mode-seen"), (float)*mode);
            if (*seen != (float)*mode)
            {
                *seen = (float)*mode;
                storage->SetFloat(key(label, "bound-at"), anim::now());
            }
        }
        dl->AddRectFilled(chip.min, chip.max, faded(colors::mix(colors::fill, colors::fill_hot, hover)), layout::item_radius);
        draw_pulse(chip, layout::item_radius, key(label, "bound-at"));
        const float fits = ImSaturate((w + 4.f - draw::measure(fonts::body(), name).x) / 16.f);
        draw::text(dl, fonts::body(), chip, faded(colors::with_alpha(ink, fits)), name, 0.5f);
    }

    void color_row(const char* label, ImU32* color, rect& body, bool opacity)
    {
        const rect    field = button_line(body);
        const ImGuiID owner = key(label, "picker");
        if (field_button(label, field, color_picker::is_open_for(owner)))
            color_picker::open(owner, field, color, opacity);
        color_picker::draw_field(ImGui::GetWindowDrawList(), field, label, *color, ImGui::GetStyle().Alpha);
    }

    bool button(const char* label, const rect& r)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        bool hovered = false, held = false;
        const bool clicked = pressable(label, r, &hovered, &held);
        hand_cursor(hovered);
        if (clicked)
            ImGui::GetStateStorage()->SetFloat(key(label, "clicked-at"), anim::now());
        const float      hover = hover_anim(label, hovered);
        const float      press = anim::bounce(key(label, "press"), held ? 1.f : 0.f, 520.f, 22.f);
        const draw::mark start = draw::begin(dl);
        dl->AddRectFilled(r.min, r.max, faded(colors::mix(colors::fill, colors::fill_hot, hover)), layout::field_radius);
        draw::text(dl, fonts::strong(), r, faded(colors::text), label, 0.5f);
        if (press != 0.f)
            draw::transform(dl, start, r.center(), 1.f - 0.04f * press, ImVec2(0.f, 0.f), 1.f);
        draw_pulse(r, layout::field_radius, key(label, "clicked-at"));
        return clicked;
    }

    bool icon_button(const char* id, const rect& r, icons::icon glyph, int size, bool filled)
    {
        last = r;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        bool hovered = false, held = false;
        const bool clicked = pressable(id, r, &hovered, &held);
        hand_cursor(hovered);
        if (clicked)
            ImGui::GetStateStorage()->SetFloat(key(id, "clicked-at"), anim::now());
        const float      hover = hover_anim(id, hovered);
        const float      press = anim::bounce(key(id, "press"), held ? 1.f : 0.f, 520.f, 22.f);
        const draw::mark start = draw::begin(dl);
        const ImU32      back  = filled ? colors::mix(colors::fill, colors::fill_hot, hover) : colors::with_alpha(colors::fill, hover);
        dl->AddRectFilled(r.min, r.max, faded(back), layout::field_radius);
        icons::draw(dl, glyph, size, r.center(), faded(colors::mix(colors::text_soft, colors::text, hover)));
        if (press != 0.f)
            draw::transform(dl, start, r.center(), 1.f - 0.08f * press, ImVec2(0.f, 0.f), 1.f);
        draw_pulse(r, layout::field_radius, key(id, "clicked-at"));
        return clicked;
    }

    bool dots_button(const char* id, const rect& r, bool open)
    {
        last = r;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        bool hovered = false;
        const bool clicked = pressable(id, r, &hovered);
        hand_cursor(hovered);
        const float hover = hover_anim(id, hovered || open);
        dl->AddRectFilled(r.min, r.max, faded(colors::with_alpha(colors::fill, hover)), layout::field_radius);
        const ImU32 ink = faded(colors::mix(colors::text_soft, colors::text, hover));
        for (int i = -1; i <= 1; ++i)
            dl->AddCircleFilled(r.center() + ImVec2((5.f + hover) * (float)i, 0.f), 1.8f, ink, 16);
        return clicked;
    }

    void switch_button(const char* label, bool* value, const rect& pill)
    {
        last = pill;
        ImGui::PushID(label);
        bool hovered = false, held = false;
        if (pressable("enabled", pill, &hovered, &held))
            *value = !*value;
        hand_cursor(hovered);
        const float hover = hover_anim("enabled", hovered);
        const float on    = anim::follow(key("enabled", "on"), *value ? 1.f : 0.f, 16.f);
        ImDrawList* dl    = ImGui::GetWindowDrawList();
        dl->AddRectFilled(pill.min, pill.max, faded(colors::mix(colors::fill, colors::fill_hot, hover)), layout::field_radius);
        rect line = pill.inset(12.f, 0.f);
        draw_switch(line.cut_right(layout::switch_size.x, 8.f).align_center(layout::switch_size), *value, on, hover, held);
        draw::text(dl, fonts::body(), line, faded(colors::mix(colors::text_soft, colors::text, ImMax(on, hover))), label);
        ImGui::PopID();
    }

    void hint(const char* text)
    {
        const ImGuiContext& g     = *ImGui::GetCurrentContext();
        const ImVec2        mouse = g.IO.MousePos;
        if ((g.CurrentItemFlags & ImGuiItemFlags_Disabled) || listening_key)
            return;
        if (last.contains(mouse) && g.CurrentWindow->ClipRect.Contains(mouse) && ImGui::IsWindowHovered())
            tooltip::show(last, text);
    }

    bool is_listening() { return listening_key != 0; }

    const char* key_name(ImGuiKey k)
    {
        switch (k)
        {
        case ImGuiKey_None:        return "None";
        case ImGuiKey_MouseRight:  return "Mouse 2";
        case ImGuiKey_MouseMiddle: return "Mouse 3";
        case ImGuiKey_MouseX1:     return "Mouse 4";
        case ImGuiKey_MouseX2:     return "Mouse 5";
        case ImGuiKey_LeftShift:   return "Shift";
        case ImGuiKey_RightShift:  return "Right Shift";
        case ImGuiKey_LeftCtrl:    return "Ctrl";
        case ImGuiKey_RightCtrl:   return "Right Ctrl";
        case ImGuiKey_LeftAlt:     return "Alt";
        case ImGuiKey_RightAlt:    return "Right Alt";
        case ImGuiKey_CapsLock:    return "Caps Lock";
        default:                   return ImGui::GetKeyName(k);
        }
    }
}
