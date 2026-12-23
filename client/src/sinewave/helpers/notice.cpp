
// ================================================================================
// TG Bot: t.me/imguisource_bot
// Main Channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Reserve Channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "helpers/notice.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "theme/anim.h"
#include "theme/colors.h"

#include <string>

namespace
{
    constexpr float visible_time = 2.6f;

    std::string message;
    float       shown_at = -10.f;
}

namespace notice
{
    void show(const char* text)
    {
        message  = text;
        shown_at = anim::now();
    }

    void draw(ImDrawList* dl, const rect& area)
    {
        const float t = anim::follow("notice", anim::now() - shown_at < visible_time ? 1.f : 0.f, 12.f);
        if (t < 0.01f)
            return;
        const rect line = area.offset(ImVec2((1.f - t) * 10.f, 0.f));
        draw::text(dl, fonts::strong(), line, colors::with_alpha(colors::text, t), message.c_str(), 1.f);
    }
}
