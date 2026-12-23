
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

#pragma once
#include "helpers/draw.h"
#include "helpers/rect.h"
#include "theme/anim.h"
#include "imgui.h"

namespace popup
{
    rect       place(const rect& button, ImVec2 size, float gap = 6.f);
    float      reveal(anim::spring& s, bool open);
    draw::mark begin(ImDrawList* dl, const rect& box, float lift);
    void       end(ImDrawList* dl, draw::mark start, const rect& box, const rect& button, float from_x, float reveal);

    bool any_open();
    void close_all();
    void render_all();
}
