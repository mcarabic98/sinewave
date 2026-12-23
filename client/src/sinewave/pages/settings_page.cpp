
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

#include "pages/settings_page.h"
#include "helpers/widgets.h"

namespace settings_page
{
    void render(const rect& content, state& s)
    {
        widgets::page p = widgets::begin_page("settings", content);

        rect body = widgets::begin_card("Menu", "Section description", p.left);
        widgets::key_row("Menu key", &s.menu_key, body);
        widgets::end_card(p.left, body);

        body = widgets::begin_card("Look", "Section description", p.right);
        widgets::color_row("Accent color", &s.accent, body, false);
        widgets::slider_row("Glass opacity", &s.opacity, 40.f, 100.f, "%.0f%%", body);
        if (config::runs_in != config::host::external)
            widgets::slider_row("Blur", &s.blur, 2.f, 5.f, "%.0f", body);
        widgets::end_card(p.right, body);

        widgets::end_page(p);
    }
}
