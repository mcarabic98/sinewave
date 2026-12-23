
// ================================================================================
// Bot: @imguisource_bot | TG: @ImGui_Source_FIXNEY & @il2cpp_src
// ================================================================================

#pragma once
#include "theme/config.h"
#include "imgui.h"

namespace layout
{
    inline constexpr ImVec2 menu_size   = config::menu_size;
    inline constexpr float  menu_radius = 12.f;
    inline constexpr float  margin      = 14.f;

    inline constexpr float header_h      = 66.f;
    inline constexpr float header_pad    = 20.f;
    inline constexpr float logo_size     = 30.f;
    inline constexpr float header_button = 34.f;

    inline constexpr float rail_w    = 52.f;
    inline constexpr float rail_pad  = 5.f;
    inline constexpr float rail_tile = 42.f;
    inline constexpr float rail_gap  = 6.f;

    inline constexpr float gap             = 12.f;
    inline constexpr float card_radius     = 9.f;
    inline constexpr float card_pad        = 14.f;
    inline constexpr float card_head_h     = 60.f;
    inline constexpr float card_pad_top    = 10.f;
    inline constexpr float card_pad_bottom = 14.f;

    inline constexpr float check_h         = 36.f;
    inline constexpr float value_h         = 40.f;
    inline constexpr float slider_h        = 51.f;
    inline constexpr float segment_label_h = 30.f;
    inline constexpr float field_h         = 36.f;
    inline constexpr float field_pad       = 14.f;
    inline constexpr float field_radius    = 8.f;
    inline constexpr float item_radius     = 6.f;
    inline constexpr float button_h        = 44.f;
    inline constexpr float config_row_h    = 54.f;
    inline constexpr float config_gap      = 8.f;
    inline constexpr float toolbar_gap     = 8.f;
    inline constexpr float row_button      = 30.f;

    inline constexpr float  check_size  = 18.f;
    inline constexpr ImVec2 switch_size = { 34.f, 20.f };
    inline constexpr float  chip_h      = 24.f;

    inline constexpr float dropdown_item_h = 32.f;
}
