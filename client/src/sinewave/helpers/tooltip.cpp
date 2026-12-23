
// ================================================================================
// @project     ImGui Source
// @bot         t.me/imguisource_bot
// @channel_1   t.me/ImGui_Source_FIXNEY (ImGui Source)
// @channel_2   t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "helpers/tooltip.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

namespace
{
    constexpr float delay  = 0.4f;
    constexpr float height = 28.f;
    constexpr float arrow  = 5.f;

    struct state
    {
        std::string  text;
        rect         target;
        ImVec2       tip;
        bool         asked     = false;
        bool         dismissed = false;
        float        since     = 0.f;
        anim::spring reveal;
    } now;

    bool same(const rect& a, const rect& b)
    {
        return a.min.x == b.min.x && a.min.y == b.min.y && a.max.x == b.max.x && a.max.y == b.max.y;
    }
}

namespace tooltip
{
    void show(const rect& target, const char* text)
    {
        if (!same(now.target, target))
        {
            const bool was_up = now.reveal.value > 0.5f;
            now.target    = target;
            now.dismissed = false;
            now.since     = was_up ? -delay : anim::now();
            now.reveal    = {};
            now.tip       = ImFloor(ImVec2(target.center().x, target.min.y - 2.f));
        }
        now.text  = text;
        now.asked = true;
    }

    void render()
    {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.MouseDown[0] || io.MouseDown[1] || io.MouseWheel != 0.f)
            now.dismissed = true;
        const bool  up = now.asked && !now.dismissed && anim::now() - now.since >= delay;
        const float s  = now.reveal.update(up ? 1.f : 0.f, 420.f, up ? 28.f : 42.f);
        if (!now.asked && s < 0.01f)
            now.target = {};
        now.asked = false;
        if (s < 0.01f)
            return;

        const float w     = ImFloor(draw::measure(fonts::caption(), now.text.c_str()).x) + 22.f;
        const bool  below = now.tip.y - arrow - height < 8.f;
        ImVec2      at    = now.tip;
        if (below)
            at.y = now.target.max.y + 2.f;

        const float x   = ImClamp(ImFloor(at.x - w * 0.5f), 8.f, ImMax(8.f, io.DisplaySize.x - w - 8.f));
        const float y   = below ? at.y + arrow : at.y - arrow - height;
        const rect  box = rect::from_size(ImVec2(x, y), ImVec2(w, height));

        ImDrawList*      dl    = ImGui::GetForegroundDrawList();
        const draw::mark start = draw::begin(dl);
        draw::shadow(dl, box, layout::item_radius, colors::with_alpha(colors::shadow, 0.45f), 12.f, ImVec2(0.f, 4.f));
        dl->AddRectFilled(box.min, box.max, colors::bubble, layout::item_radius);
        const float edge = below ? box.min.y : box.max.y;
        dl->AddTriangleFilled(at, ImVec2(at.x - arrow, edge), ImVec2(at.x + arrow, edge), colors::bubble);
        draw::text(dl, fonts::caption(), box, colors::text, now.text.c_str(), 0.5f);
        draw::transform(dl, start, at, 0.9f + 0.1f * s, ImVec2(0.f, 0.f), ImSaturate(s * 1.4f), true);
    }
}
