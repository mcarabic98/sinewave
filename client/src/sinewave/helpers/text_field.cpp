
// ================================================================================
// TG Bot: t.me/imguisource_bot
// Main Channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Reserve Channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "helpers/text_field.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/widgets.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

#include <cmath>
#include <cstring>
#include <unordered_map>

namespace
{
    struct field
    {
        int   caret    = 0;   // chars, not bytes
        float typed_at = -10.f;
    };

    std::unordered_map<ImGuiID, field> fields;
    ImGuiID     focused = 0;
    const char* wanted  = nullptr;

    int length(const std::string& s) { return ImTextCountCharsFromUtf8(s.c_str(), nullptr); }

    size_t byte_at(const std::string& s, int n)
    {
        const char* p   = s.c_str();
        const char* end = p + s.size();
        for (int i = 0; i < n && p < end; ++i)
        {
            unsigned int c = 0;
            p += ImTextCharFromUtf8(&c, p, end);
        }
        return (size_t)(p - s.c_str());
    }

    void insert(std::string& value, field& f, const char* text, int max_length)
    {
        for (const char* p = text; *p;)
        {
            unsigned int c = 0;
            p += ImTextCharFromUtf8(&c, p, nullptr);
            if (c < 32 || c == 127 || length(value) >= max_length)
                continue;
            char utf8[5] = {};
            ImTextCharToUtf8(utf8, c);
            value.insert(byte_at(value, f.caret), utf8);
            ++f.caret;
            f.typed_at = anim::now();
        }
    }

    bool edit(std::string& value, field& f, int max_length)
    {
        ImGuiIO& io = ImGui::GetIO();
        for (ImWchar c : io.InputQueueCharacters)
        {
            char utf8[5] = {};
            ImTextCharToUtf8(utf8, c);
            insert(value, f, utf8, max_length);
        }

        const bool ctrl = io.KeyCtrl;
        auto pressed = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, true); };
        if (pressed(ImGuiKey_Backspace) && f.caret > 0)
        {
            const int from = ctrl ? 0 : f.caret - 1;
            value.erase(byte_at(value, from), byte_at(value, f.caret) - byte_at(value, from));
            f.caret    = from;
            f.typed_at = anim::now() - 1.f;
        }
        if (pressed(ImGuiKey_Delete) && f.caret < length(value))
            value.erase(byte_at(value, f.caret), byte_at(value, f.caret + 1) - byte_at(value, f.caret));
        if (pressed(ImGuiKey_LeftArrow))  f.caret = ctrl ? 0 : ImMax(0, f.caret - 1);
        if (pressed(ImGuiKey_RightArrow)) f.caret = ctrl ? length(value) : ImMin(length(value), f.caret + 1);
        if (pressed(ImGuiKey_Home))       f.caret = 0;
        if (pressed(ImGuiKey_End))        f.caret = length(value);
        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_V, false))
            if (const char* clip = ImGui::GetClipboardText())
                insert(value, f, clip, max_length);
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            focused = 0;
        return ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    }
}

namespace text_field
{
    bool is_focused() { return focused != 0; }
    void unfocus()    { focused = 0; }
    void focus(const char* id) { wanted = id; }
    bool is_focused(const char* id) { return focused != 0 && focused == ImGui::GetID(id); }

    bool draw(const char* id, std::string& value, const rect& box, const char* placeholder, int max_length)
    {
        ImDrawList*   dl  = ImGui::GetWindowDrawList();
        const ImGuiID gid = ImGui::GetID(id);
        field&        f   = fields[gid];

        ImGui::PushID(id);
        bool hovered = false;
        const bool clicked = widgets::pressable("field", box, &hovered);
        ImGui::PopID();
        if (hovered)
            ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !hovered && focused == gid)
            focused = 0;

        rect        inner = box.inset(14.f, 0.f);
        ImFont*     font  = fonts::body();
        std::string text  = value;
        f.caret = ImClamp(f.caret, 0, length(value));

        if (wanted && std::strcmp(wanted, id) == 0)
        {
            wanted     = nullptr;
            focused    = gid;
            f.caret    = length(value);
            f.typed_at = anim::now() - 1.f;
        }
        if (clicked)
        {
            focused = gid;
            const float mx = ImGui::GetIO().MousePos.x - inner.min.x;
            int best = length(value);
            for (int i = 0; i <= length(value); ++i)
                if (draw::measure(font, text.c_str(), text.c_str() + byte_at(text, i)).x >= mx - 3.f)
                {
                    best = i;
                    break;
                }
            f.caret    = best;
            f.typed_at = anim::now() - 1.f;
        }

        bool submitted = false;
        if (focused == gid && ImGui::GetStyle().Alpha > 0.9f)
        {
            submitted = edit(value, f, max_length);
            text      = value;
        }

        const bool  has_focus = focused == gid;
        const float fo = anim::follow(widgets::key(id, "focus"), has_focus ? 1.f : 0.f, 16.f);
        const float ho = anim::follow(widgets::key(id, "hover"), hovered ? 1.f : 0.f, 16.f);
        const ImU32 fill = colors::mix(colors::fill, colors::fill_hot, ImMax(fo, ho * 0.5f));
        dl->AddRectFilled(box.min, box.max, widgets::faded(fill), layout::field_radius);

        const float caret_x = draw::measure(font, text.c_str(), text.c_str() + byte_at(text, f.caret)).x;
        float* scroll = ImGui::GetStateStorage()->GetFloatRef(widgets::key(id, "scroll"), 0.f);
        *scroll = ImMax(0.f, ImClamp(*scroll, caret_x - inner.width() + 4.f, caret_x));

        ImGui::PushClipRect(inner.min, inner.max, true);
        const float empty = anim::follow(widgets::key(id, "empty"), value.empty() ? 1.f : 0.f, 18.f);
        if (empty > 0.01f)
        {
            const ImU32 ink = widgets::faded(colors::with_alpha(colors::text_muted, empty));
            draw::text(dl, font, inner.offset(ImVec2(6.f * (1.f - empty), 0.f)), ink, placeholder);
        }

        const float  since  = anim::now() - f.typed_at;
        const int    newest = f.caret - 1;
        const float  text_x = inner.min.x - *scroll;
        const rect   line(ImVec2(text_x, inner.min.y), ImVec2(text_x + 4000.f, inner.max.y));
        if (since >= 0.16f || newest < 0)
            draw::text(dl, font, line, widgets::faded(colors::text), text.c_str());
        else
        {
            const size_t a = byte_at(text, newest), b = byte_at(text, newest + 1);
            const float  t = anim::ease_out_cubic(since / 0.16f);
            const float  x = draw::measure(font, text.c_str(), text.c_str() + a).x;
            const float  w = draw::measure(font, text.c_str() + a, text.c_str() + b).x;
            const ImU32  ink   = widgets::faded(colors::text);
            const ImU32  fresh = widgets::faded(colors::with_alpha(colors::text, t));
            draw::text(dl, font, line, ink, text.substr(0, a).c_str());
            draw::text(dl, font, line.offset(ImVec2(x, 3.f * (1.f - t))), fresh, text.substr(a, b - a).c_str());
            draw::text(dl, font, line.offset(ImVec2(x + w, 0.f)), ink, text.c_str() + b);
        }

        const float cx = anim::follow(widgets::key(id, "caret"), caret_x, 26.f);
        if (fo > 0.01f)
        {
            const float idle  = ImMax(0.f, since - 0.5f);
            const float pulse = idle > 0.f ? 0.55f + 0.45f * std::cos(idle * 5.f) : 1.f;
            const float x     = ImFloor(text_x + cx);
            const float cy    = inner.center().y;
            dl->AddRectFilled(ImVec2(x, cy - 8.f), ImVec2(x + 2.f, cy + 8.f), widgets::faded(colors::accent(fo * pulse)), 1.f);
        }
        ImGui::PopClipRect();
        return submitted && has_focus;
    }
}
