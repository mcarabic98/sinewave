
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

#pragma once
#include "imgui.h"

namespace config
{
    // in the game, or your own overlay window
    enum class host { preview, internal, external };
    inline constexpr host runs_in = host::internal;

    inline constexpr const char*    name             = "sinewave";
    inline constexpr int            name_accent_from = 4;
    inline constexpr const wchar_t* window_title     = L"Sinewave";

    inline constexpr unsigned accent     = 0xF6C06A;

    inline constexpr unsigned panel      = 0x16181C;
    inline constexpr unsigned text       = 0xFFFFFF;
    inline constexpr unsigned text_soft  = 0xC3C5C9;
    inline constexpr unsigned text_muted = 0xA9ACB2;
    inline constexpr unsigned ink        = 0x1B1C20;
    inline constexpr unsigned danger     = 0xFF8A7A;

    inline constexpr float    opacity          = runs_in == host::external ? 92.f : 72.f;   // no blur there
    inline constexpr ImVec2   menu_size        = { 640.f, 546.f };
    inline constexpr ImGuiKey default_menu_key = ImGuiKey_Insert;
}
