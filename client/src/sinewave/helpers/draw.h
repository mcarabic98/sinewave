
// ================================================================================
// Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
// ================================================================================

#pragma once
#include "core/texture.h"
#include "helpers/rect.h"
#include "imgui.h"

#include <string>

namespace draw
{
    void shadow(ImDrawList* dl, const rect& r, float rounding, ImU32 color, float spread, ImVec2 offset = {});
    void image_cover(ImDrawList* dl, const texture& tex, const rect& r, ImVec2 focus = { 0.5f, 0.5f });

    void   frosted(ImDrawList* dl, const rect& r, float rounding, float alpha = 1.f, float lift = 0.f);
    float& glass_opacity();

    ImVec2 measure(ImFont* font, const char* text, const char* text_end = nullptr);
    void   text(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 color, const char* text, const char* text_end = nullptr);
    void   text(ImDrawList* dl, ImFont* font, const rect& r, ImU32 color, const char* text, float align_x = 0.f);
    void   text_fit(ImDrawList* dl, ImFont* font, const rect& r, ImU32 color, const char* text);
    float  wordmark(ImDrawList* dl, ImFont* font, const rect& r, float alpha = 1.f);

    std::string hex(ImU32 color);
    void   chevron(ImDrawList* dl, ImVec2 center, float flip, ImU32 color);

    // moves what was drawn since the mark
    struct mark { int vertex, command; };
    mark   begin(ImDrawList* dl);
    void   transform(ImDrawList* dl, mark from, ImVec2 center, float scale, ImVec2 offset, float alpha, bool whole = false);

    rect   cell(const rect& r, int i, int count);
    void   segment_pill(ImDrawList* dl, const rect& pill, const rect& r, const char* const* items, int count, float alpha);
    void   check_box(ImDrawList* dl, ImVec2 center, float on, float hover, float alpha);
}
