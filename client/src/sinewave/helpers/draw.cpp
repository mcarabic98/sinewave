
// ================================================================================
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// Telegram Bot: t.me/imguisource_bot
// ImGui Source: t.me/ImGui_Source_FIXNEY
// shit src 🧨: t.me/il2cpp_src
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// ================================================================================

#include "helpers/draw.h"
#include "core/blur_renderer.h"
#include "helpers/fonts.h"
#include "theme/colors.h"
#include "theme/config.h"
#include "theme/layout.h"

#include "imgui_internal.h"

#include <cstdio>
#include <unordered_map>

namespace
{
    // center by caps, not the line
    float cap_center(ImFont* font)
    {
        static std::unordered_map<ImFont*, float> cache;
        if (const auto it = cache.find(font); it != cache.end())
            return it->second;
        ImFontBaked* baked = font->GetFontBaked(font->LegacySize);
        const ImFontGlyph* glyph = baked ? baked->FindGlyphNoFallback('H') : nullptr;
        return cache[font] = glyph ? (glyph->Y0 + glyph->Y1) * 0.5f : font->LegacySize * 0.5f;
    }
}

namespace draw
{
    void shadow(ImDrawList* dl, const rect& r, float rounding, ImU32 color, float spread, ImVec2 offset)
    {
        constexpr int layers = 18;
        for (int i = layers; i >= 1; --i)
        {
            const float  t = (float)i / (float)layers;
            const ImVec2 grow(spread * t, spread * t);
            dl->AddRectFilled(r.min - grow + offset, r.max + grow + offset,
                              colors::with_alpha(color, (1.f - t) * (1.f - t) * 0.16f), rounding + spread * t);
        }
    }

    void image_cover(ImDrawList* dl, const texture& tex, const rect& r, ImVec2 focus)
    {
        if (!tex)
            return;
        const float box_aspect   = r.width() / r.height();
        const float image_aspect = (float)tex.width / (float)tex.height;
        ImVec2 visible(1.f, 1.f);
        if (image_aspect > box_aspect) visible.x = box_aspect / image_aspect;
        else                           visible.y = image_aspect / box_aspect;
        const ImVec2 uv0 = (ImVec2(1.f, 1.f) - visible) * focus;
        dl->AddImage(tex.id, r.min, r.max, uv0, uv0 + visible);
    }

    float& glass_opacity()
    {
        static float value = config::opacity / 100.f;
        return value;
    }

    void frosted(ImDrawList* dl, const rect& r, float rounding, float alpha, float lift)
    {
        const ImU32       base    = colors::mix(colors::panel, colors::white, lift);
        const ImTextureID blurred = blur_renderer::texture_id();
        if (!blurred)
        {
            dl->AddRectFilled(r.min, r.max, colors::with_alpha(base, alpha * ImMax(glass_opacity(), lift > 0.f ? 0.97f : 0.f)), rounding);
            return;
        }
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        // Draw the opaque blurred scene first so the anti-aliased rounded edge
        // blends blurred pixels instead of the raw unblurred backbuffer, then
        // tint over it. The tint darkens highlights slightly to avoid the bright
        // "glow" artifact at low blur strengths.
        const ImU32 tint = colors::mix(colors::white, base, 0.12f);
        dl->AddImageRounded(blurred, r.min, r.max, r.min / screen, r.max / screen,
                            colors::with_alpha(tint, alpha), rounding);
        dl->AddRectFilled(r.min, r.max,
                          colors::with_alpha(base, alpha * ImMax(glass_opacity(), lift > 0.f ? 0.97f : 0.f)),
                          rounding);
    }

    ImVec2 measure(ImFont* font, const char* text, const char* text_end)
    {
        return font->CalcTextSizeA(font->LegacySize, FLT_MAX, 0.f, text, text_end);
    }

    void text(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 color, const char* text, const char* text_end)
    {
        dl->AddText(font, font->LegacySize, ImFloor(pos + ImVec2(0.5f, 0.5f)), color, text, text_end);
    }

    void text(ImDrawList* dl, ImFont* font, const rect& r, ImU32 color, const char* label, float align_x)
    {
        const float width = measure(font, label).x;
        text(dl, font, ImVec2(r.min.x + (r.width() - width) * align_x, r.center().y - cap_center(font)), color, label);
    }

    void text_fit(ImDrawList* dl, ImFont* font, const rect& r, ImU32 color, const char* label)
    {
        if (measure(font, label).x <= r.width())
        {
            text(dl, font, r, color, label);
            return;
        }
        const float dots = measure(font, "...").x;
        const char* fits = label;
        for (const char* p = label; *p;)
        {
            unsigned int c = 0;
            p += ImTextCharFromUtf8(&c, p, nullptr);
            if (measure(font, label, p).x + dots > r.width())
                break;
            fits = p;
        }
        text(dl, font, r, color, (std::string(label, fits) + "...").c_str());
    }

    float wordmark(ImDrawList* dl, ImFont* font, const rect& r, float alpha)
    {
        const char*  split = config::name + config::name_accent_from;
        const float  white = measure(font, config::name, split).x;
        const ImVec2 pos   = ImFloor(ImVec2(r.min.x, r.center().y - cap_center(font)) + ImVec2(0.5f, 0.5f));
        dl->AddText(font, font->LegacySize, pos, colors::with_alpha(colors::text, alpha), config::name, split);
        dl->AddText(font, font->LegacySize, pos + ImVec2(white, 0.f), colors::accent(alpha), split);
        return white + measure(font, split).x;
    }

    std::string hex(ImU32 color)
    {
        char text[16];
        snprintf(text, sizeof(text), "#%02X%02X%02X", (color >> IM_COL32_R_SHIFT) & 0xFF, (color >> IM_COL32_G_SHIFT) & 0xFF,
                 (color >> IM_COL32_B_SHIFT) & 0xFF);
        return text;
    }

    void chevron(ImDrawList* dl, ImVec2 c, float flip, ImU32 color)
    {
        c = ImFloor(c) + ImVec2(0.5f, 0.5f);
        const float dy = 2.f * (1.f - 2.f * flip);
        dl->PathLineTo(c + ImVec2(-4.f, -dy));
        dl->PathLineTo(c + ImVec2(0.f, dy));
        dl->PathLineTo(c + ImVec2(4.f, -dy));
        dl->PathStroke(color, 0, 1.4f);
    }

    mark begin(ImDrawList* dl) { return { dl->VtxBuffer.Size, ImMax(dl->CmdBuffer.Size - 1, 0) }; }

    void transform(ImDrawList* dl, mark from, ImVec2 center, float scale, ImVec2 offset, float alpha, bool whole)
    {
        auto moved = [&](ImVec2 p) { return center + (p - center) * scale + offset; };
        for (int i = from.vertex; i < dl->VtxBuffer.Size; ++i)
        {
            ImDrawVert& v = dl->VtxBuffer[i];
            v.pos = moved(v.pos);
            v.col = colors::with_alpha(v.col, alpha);
        }

        const ImVec4 fixed = dl->_ClipRectStack.Size ? dl->_ClipRectStack.back() : ImVec4();
        for (int i = from.command; i < dl->CmdBuffer.Size; ++i)
        {
            ImVec4& r = dl->CmdBuffer[i].ClipRect;
            if (!whole && r.x == fixed.x && r.y == fixed.y && r.z == fixed.z && r.w == fixed.w)
                continue;
            const ImVec2 a = moved(ImVec2(r.x, r.y)), b = moved(ImVec2(r.z, r.w));
            r = ImVec4(a.x, a.y, b.x, b.y);
        }
    }

    rect cell(const rect& r, int i, int count)
    {
        const float w = r.width() / (float)count;
        return rect::from_size(r.min + ImVec2(ImFloor(w * (float)i), 0.f), ImVec2(ImFloor(w), r.height()));
    }

    void segment_pill(ImDrawList* dl, const rect& pill, const rect& r, const char* const* items, int count, float alpha)
    {
        dl->AddRectFilled(pill.min, pill.max, colors::with_alpha(colors::white, alpha), layout::item_radius);
        dl->PushClipRect(pill.min, pill.max, true);
        for (int i = 0; i < count; ++i)
            text(dl, fonts::body(), cell(r, i, count), colors::with_alpha(colors::ink, alpha), items[i], 0.5f);
        dl->PopClipRect();
    }

    void check_box(ImDrawList* dl, ImVec2 center, float pop, float hover, float alpha)
    {
        constexpr float half = 9.f, round = 5.f;
        const float     on   = ImSaturate(pop);
        const ImVec2    c    = ImFloor(center);
        const ImVec2    edge(half - 0.25f, half - 0.25f);
        const ImU32     ring = colors::mix(colors::ring, colors::white, hover * 0.5f);
        dl->AddRect(c - edge, c + edge, colors::with_alpha(ring, alpha * (1.f - on)), round, 0, 1.5f);
        if (on < 0.02f)
            return;
        const float size = half * (0.3f + 0.7f * pop);
        dl->AddRectFilled(c - ImVec2(size, size), c + ImVec2(size, size), colors::with_alpha(colors::white, alpha * on), round);

        const ImVec2 p0 = c + ImVec2(-3.8f, 0.3f), p1 = c + ImVec2(-1.1f, 2.9f), p2 = c + ImVec2(3.9f, -2.7f);
        const float  first = ImSaturate(on / 0.4f), second = ImSaturate((on - 0.4f) / 0.6f);
        dl->PathLineTo(p0);
        dl->PathLineTo(ImLerp(p0, p1, first));
        if (second > 0.02f)
            dl->PathLineTo(ImLerp(p1, p2, second));
        dl->PathStroke(colors::with_alpha(colors::ink, alpha), 0, 1.9f);
    }
}
