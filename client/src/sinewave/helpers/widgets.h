
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include "helpers/bind_menu.h"
#include "helpers/draw.h"
#include "helpers/icons.h"
#include "helpers/rect.h"
#include "imgui.h"

namespace widgets
{
    bool    pressable(const char* id, const rect& r, bool* hovered = nullptr, bool* held = nullptr);
    ImGuiID key(const char* id, const char* what);
    ImU32   faded(ImU32 color);

    struct column
    {
        rect  area;
        float end    = 0.f;
        float bottom = 0.f;
        float order  = 0.f;
    };

    struct page
    {
        ImGuiID id = 0;
        rect    view;
        float   top = 0.f;
        column  left, right;
    };

    void enter_page(ImVec2 from);
    page begin_page(const char* id, const rect& content);
    void end_page(const page& p);
    void build_up(draw::mark from, const rect& r, float order);

    enum class card_end { tight, fill };
    rect begin_card(const char* title, const char* description, column& c, bool* enabled = nullptr);
    void end_card(column& c, const rect& body, card_end end = card_end::tight);

    void check_row(const char* label, bool* value, rect& body, ImU32* color = nullptr);
    void slider_row(const char* label, float* value, float min, float max, const char* format, rect& body, float step = 1.f);
    void segment_row(const char* label, int* index, const char* const* items, int count, rect& body);
    void combo_row(const char* label, int* index, const char* const* items, int count, rect& body);
    void multi_row(const char* label, bool* picked, const char* const* items, int count, rect& body);
    void key_row(const char* label, ImGuiKey* bound, rect& body, bind_mode* mode = nullptr);
    void color_row(const char* label, ImU32* color, rect& body, bool opacity = true);

    bool button(const char* label, const rect& r);
    bool icon_button(const char* id, const rect& r, icons::icon glyph, int size, bool filled = false);
    bool dots_button(const char* id, const rect& r, bool open);
    void switch_button(const char* label, bool* value, const rect& pill);

    void hint(const char* text);   // for the last button

    bool        is_listening();
    const char* key_name(ImGuiKey key);
}
