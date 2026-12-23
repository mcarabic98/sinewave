
// ================================================================================
// Source provider: @imguisource_bot
// Channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Channel: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "helpers/fonts.h"
#include "data/fonts/embedded_fonts.h"

#include "imgui.h"

namespace
{
    ImFont *body_font, *strong_font, *title_font, *caption_font, *wordmark_font;

    // em -> line height
    constexpr float line_height = 1.275f;

    ImFont* add(const embedded_fonts::font_file& file, float em_size)
    {
        static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0400, 0x04FF, 0x2000, 0x206F, 0x2116, 0x2116, 0 };
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        cfg.OversampleH          = 3;
        cfg.OversampleV          = 2;
        return ImGui::GetIO().Fonts->AddFontFromMemoryTTF((void*)file.data, (int)file.size, em_size * line_height, &cfg, ranges);
    }
}

namespace fonts
{
    void load()
    {
        body_font     = add(embedded_fonts::onest_regular,  13.5f);
        strong_font   = add(embedded_fonts::onest_medium,   13.5f);
        title_font    = add(embedded_fonts::onest_semibold, 14.5f);
        caption_font  = add(embedded_fonts::onest_regular,  12.5f);
        wordmark_font = add(embedded_fonts::onest_semibold, 19.f);
    }

    ImFont* body()     { return body_font; }
    ImFont* strong()   { return strong_font; }
    ImFont* title()    { return title_font; }
    ImFont* caption()  { return caption_font; }
    ImFont* wordmark() { return wordmark_font; }
}
