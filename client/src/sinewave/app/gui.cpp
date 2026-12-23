
// ================================================================================
// TG Project: @imguisource_bot
// Main: @ImGui_Source_FIXNEY - ImGui Source
// Additional: @il2cpp_src - shit src 🧨
// ================================================================================

#include "app/gui.h"
#include "app/arraylist.h"
#include "app/config_service.h"
#include "app/features.h"
#include "core/blur_renderer.h"
#include "core/preview_capture.h"
#include "core/texture.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/icons.h"
#include "helpers/logo.h"
#include "helpers/notice.h"
#include "helpers/popup.h"
#include "helpers/tab_rail.h"
#include "helpers/text_field.h"
#include "helpers/tooltip.h"
#include "helpers/widgets.h"
#include "pages/misc_page.h"
#include "pages/settings_page.h"
#include "pages/visuals_page.h"
#include "render/overlay.hpp"
#include "features/xray.hpp"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/config.h"
#include "theme/layout.h"

#include "imgui_internal.h"

#include <cmath>

namespace
{
    using icon = icons::icon;

    enum class tab { aimbot, esp, movement, visuals, misc, configs, settings };

    constexpr icon        tab_icons[] = { icon::aimbot, icon::esp, icon::movement, icon::visuals, icon::misc, icon::configs };
    constexpr const char* tab_names[] = { "Aimbot", "ESP", "Movement", "Visuals", "Misc", "Configs", "Settings" };
    constexpr const char* window_name = "##menu";

    struct app_state
    {
        tab                      current     = tab::aimbot;
        tab                      previous    = tab::aimbot;
        float                    switched_at = -10.f;
        bool                     open        = true;
        float                    open_t      = 0.f;
        anim::spring             open_scale;
        anim::spring             logo_scale;
        feature_values           features;
        configs_page::state      configs;
        settings_page::state     settings;
        texture                  backdrop;
        ImVec2                   last_home{};
        ImVec2                   drag_offset{};
    } app;

    void set_open_state(bool open)
    {
        app.open = open;
        popup::close_all();
        text_field::unfocus();
        if (open)
        {
            widgets::enter_page(ImVec2(0.f, 26.f));
            app.logo_scale = {};
        }
        // Mirror the state immediately; game hooks run several times per
        // rendered frame and must not see a stale menu flag.
        sinewave::render::Overlay::instance().set_menu_open(open);
    }

    void select_tab(tab t)
    {
        if (t == app.current)
            return;
        widgets::enter_page(ImVec2(0.f, t > app.current ? 36.f : -36.f));
        app.previous    = app.current;
        app.current     = t;
        app.switched_at = anim::now();
        popup::close_all();
        text_field::unfocus();
    }

    void update_menu_key()
    {
        // not while typing
        const ImGuiKey key = app.settings.menu_key;
        if (key != ImGuiKey_None && !widgets::is_listening() && !text_field::is_focused() && ImGui::IsKeyPressed(key, false))
            set_open_state(!app.open);
    }

    void update_look()
    {
        ImU32&      accent = colors::accent_storage();
        const ImU32 want   = app.settings.accent;
        accent = colors::mix(accent, want, 1.f - std::exp(-14.f * ImGui::GetIO().DeltaTime));
        if (colors::close(accent, want))
            accent = want;
        draw::glass_opacity() = anim::approach(draw::glass_opacity(), app.settings.opacity / 100.f, 16.f);
        blur_renderer::set_strength((int)app.settings.blur);
    }

    float button_hover(const char* id, const rect& box, bool active, bool& clicked)
    {
        bool hovered = false;
        clicked = widgets::pressable(id, box, &hovered);
        if (hovered)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        const float hover = anim::bounce(widgets::key(id, "hover"), hovered || active ? 1.f : 0.f, 260.f, 22.f);
        const ImU32 fill  = colors::with_alpha(colors::fill, ImSaturate(hover));
        ImGui::GetWindowDrawList()->AddRectFilled(box.min, box.max, fill, layout::field_radius);
        return hover;
    }

    bool settings_button(const rect& box, bool active)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        bool        clicked = false;
        const float t   = button_hover("settings", box, active, clicked);
        const float on  = anim::follow("settings-active", active ? 1.f : 0.f, 14.f);
        const ImU32 ink = colors::mix(colors::mix(colors::text_muted, colors::text, ImSaturate(t)), colors::accent(), on);
        const ImVec2 c  = box.center();
        for (int row = -1; row <= 1; row += 2)
        {
            const float  y = c.y + 3.5f * (float)row;
            const ImVec2 knob(c.x - (float)row * 3.f * (1.f - 2.f * t), y);
            dl->AddRectFilled(ImVec2(c.x - 7.5f, y - 0.8f), ImVec2(c.x + 7.5f, y + 0.8f), ink, 0.8f);
            dl->AddCircleFilled(knob, 2.8f, ink, 20);
        }
        return clicked;
    }

    bool close_button(const rect& box)
    {
        bool        clicked = false;
        const float t   = button_hover("close", box, false, clicked);
        const ImU32 ink = colors::mix(colors::text_muted, colors::text, ImSaturate(t));
        for (int i = 0; i < 2; ++i)
        {
            const float  angle = IM_PI * (0.25f + 0.5f * (float)i + 0.5f * t);
            const ImVec2 arm   = ImVec2(std::cos(angle), std::sin(angle)) * 6.5f;
            ImGui::GetWindowDrawList()->AddLine(box.center() - arm, box.center() + arm, ink, 1.7f);
        }
        return clicked;
    }

    void draw_header(ImDrawList* dl, const rect& header)
    {
        const ImVec2 button(layout::header_button, layout::header_button);
        const rect   close = header.inset(layout::margin, 0.f).align_right(button);
        const rect   gear  = close.offset(ImVec2(-layout::header_button - 6.f, 0.f));

        rect line = header.inset(layout::header_pad, 0.f);
        const float pop = app.logo_scale.update(app.open_t > 0.25f ? 1.f : 0.f, 240.f, 15.f);
        logo::draw(dl, line.cut_left(layout::logo_size, 14.f).center(), colors::accent(), ImMax(pop, 0.f));
        rect words = line.align_left(ImVec2(line.width(), 40.f));
        const float name_w = draw::wordmark(dl, fonts::wordmark(), words.cut_top(22.f));
        const float t = anim::ease_out_cubic((anim::now() - app.switched_at) / 0.35f);
        dl->PushClipRect(words.min, words.max, true);
        auto tab_name = [&](tab which, float y, float alpha)
        {
            const ImU32 ink = colors::with_alpha(colors::text_muted, alpha);
            draw::text(dl, fonts::body(), words.offset(ImVec2(0.f, y)), ink, tab_names[(int)which]);
        };
        if (t < 1.f)
            tab_name(app.previous, -16.f * t, 1.f - t);
        tab_name(app.current, 16.f * (1.f - t), t);
        dl->PopClipRect();
        notice::draw(dl, rect(ImVec2(line.min.x + name_w + 20.f, header.min.y), ImVec2(gear.min.x - 12.f, header.max.y)));

        if (settings_button(gear, app.current == tab::settings))
            select_tab(tab::settings);
        if (close_button(close))
            set_open_state(false);
    }

    void draw_configs(const rect& content)
    {
        const configs_page::action a = configs_page::render(content, app.configs, config_service::names());
        const std::string message = config_service::run(a, app.configs);
        if (!message.empty())
            notice::show(message.c_str());
    }

    void draw_page(const rect& area)
    {
        switch (app.current)
        {
        case tab::aimbot:   aimbot_page::render(area, app.features.aimbot);     break;
        case tab::esp:      esp_page::render(area, app.features.esp);           break;
        case tab::movement: movement_page::render(area, app.features.movement); break;
        case tab::visuals:  visuals_page::render(area, app.features.visuals);   break;
        case tab::misc:     misc_page::render(area, app.features.misc);         break;
        case tab::configs:  draw_configs(area);                                 break;
        case tab::settings: settings_page::render(area, app.settings);          break;
        }
    }

    void draw_menu(const rect& screen)
    {
        // stay centered on resize
        const ImVec2 size = layout::menu_size;
        const ImVec2 home = ImFloor((screen.size() - size) * 0.5f);
        if (const ImGuiWindow* window = ImGui::FindWindowByName(window_name))
            app.drag_offset = window->Pos - app.last_home;
        app.last_home = home;

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoScrollWithMouse;
        if (popup::any_open()) flags |= ImGuiWindowFlags_NoMove;
        if (!app.open)    flags |= ImGuiWindowFlags_NoInputs;
        ImGui::SetNextWindowPos(home + app.drag_offset);
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::Begin(window_name, nullptr, flags);
        ImGui::PopStyleVar(2);

        ImDrawList* dl    = ImGui::GetWindowDrawList();
        const rect  panel = rect::from_size(ImGui::GetWindowPos(), size);
        const ImU32 shade = colors::with_alpha(colors::shadow, 0.6f * app.open_t);
        draw::shadow(ImGui::GetBackgroundDrawList(), panel, layout::menu_radius, shade, 30.f, ImVec2(0.f, 14.f));
        draw::frosted(dl, panel, layout::menu_radius);

        ImGui::BeginDisabled(popup::any_open() || !app.open);
        rect       area   = panel;
        const rect header = area.cut_top(layout::header_h);
        area.cut_bottom(layout::margin);
        area = area.inset(layout::margin, 0.f);
        const rect rail = area.cut_left(layout::rail_w, layout::gap);
        draw_header(dl, header);
        draw_page(area);
        const int selected = app.current == tab::settings ? -1 : (int)app.current;
        const int picked   = tab_rail::draw(rail, tab_icons, IM_ARRAYSIZE(tab_icons), selected);
        if (picked >= 0)
            select_tab((tab)picked);
        ImGui::EndDisabled();

        dl->AddRect(panel.min, panel.max, colors::edge, layout::menu_radius);
        if (app.open_t < 1.f || app.open_scale.value != 1.f)
        {
            const float scale = 0.9f + 0.1f * app.open_scale.value;
            draw::transform(dl, { 0, 0 }, panel.center(), scale, ImVec2(0.f, 0.f), anim::ease_out_cubic(app.open_t), true);
        }
        ImGui::End();
    }
}

namespace gui
{
    const wchar_t* title() { return config::window_title; }

    void initialize(IDirect3DDevice9* device)
    {
        textures::initialize(device);
        blur_renderer::initialize(device);
        preview_capture::initialize(device);
        fonts::load();
        icons::load();
        logo::load();
        if (config::runs_in == config::host::preview)
            app.backdrop = textures::load("images/backdrop.jpg");

        ImGuiStyle& style = ImGui::GetStyle();
        style.DisabledAlpha          = 1.f;
        style.AntiAliasedLinesUseTex = false;
    }

    bool is_open() { return app.open; }

    void set_open(bool open)
    {
        if (app.open != open)
            set_open_state(open);
    }

    void toggle_open() { set_open(!app.open); }

    feature_values& features() { return app.features; }
    settings_page::state& settings() { return app.settings; }
    configs_page::state& configs() { return app.configs; }

    void shutdown()
    {
        preview_capture::shutdown();
        blur_renderer::shutdown();
        textures::release_all();
    }

    void on_device_lost()
    {
        preview_capture::invalidate();
        blur_renderer::invalidate();
        textures::release_all();
    }

    void on_device_reset()
    {
        icons::load();
        logo::load();
        if (config::runs_in == config::host::preview)
            app.backdrop = textures::load("images/backdrop.jpg");
    }

    void render()
    {
        const rect screen = rect::from_size(ImVec2(0.f, 0.f), ImGui::GetIO().DisplaySize);
        update_menu_key();
        update_look();
        app.open_t = anim::approach(app.open_t, app.open ? 1.f : 0.f, app.open ? 11.f : 18.f);
        app.open_scale.update(app.open ? 1.f : 0.f, 260.f, app.open ? 21.f : 34.f);

        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        // Xray composites the world layers before the blur capture and menu so
        // the glass samples the transparent-wall scene too.
        sinewave::features::Xray::instance().draw_background(bg, ImGui::GetIO().DisplaySize);
        preview_capture::reset_submission();
        if (!app.open)
            preview_capture::submit_panel(false, 0, 0, 0, 0);
        if (config::runs_in == config::host::preview)
            draw::image_cover(bg, app.backdrop, screen);
        const bool array_visible = arraylist::has_items(app.features);
        if (config::runs_in != config::host::external && (app.open_t > 0.f || array_visible))
            blur_renderer::capture(bg);
        if (app.open_t > 0.f)
            draw_menu(screen);
        if (!preview_capture::capture(bg))
            preview_capture::submit_panel(false, 0, 0, 0, 0);
        arraylist::render(bg, screen.size(), app.features, app.open);
        popup::render_all();
        tooltip::render();
    }

}
