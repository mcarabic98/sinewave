#include "app.hpp"

#include "game.hpp"
#include "text.hpp"

#include "core/blur_renderer.h"
#include "core/log.hpp"
#include "core/texture.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/icons.h"
#include "helpers/logo.h"
#include "helpers/notice.h"
#include "helpers/popup.h"
#include "helpers/text_field.h"
#include "helpers/tooltip.h"
#include "helpers/widgets.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/config.h"
#include "theme/layout.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <commdlg.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <future>
#include <string>
#include <vector>

namespace injector::app {
namespace {

constexpr float kHeaderHeight = 66.f;
constexpr float kRailWidth = 52.f;
constexpr float kMargin = 14.f;
constexpr float kGap = 12.f;
constexpr float kHeaderButton = 34.f;
constexpr float kPanelRadius = 12.f;

constexpr int kFileCount = static_cast<int>(sizeof(kSupportedFiles) / sizeof(kSupportedFiles[0]));
constexpr const char* kFileNames[kFileCount] = { "client.dll", "engine.dll", "gmod_win64.exe" };

constexpr ImU32 kOk = IM_COL32(0x86, 0xE0, 0xA8, 255);

enum class Tab : int { Inject = 0, Info = 1 };

enum class Glyph { target, info, refresh, folder, inject, minimize, cancel };

struct LogEntry {
    std::string time;
    std::string text;
    int level = 0; // 0 info, 1 success, 2 error, 3 accent
};

struct Readiness {
    bool ready = false;
    const char* title = "";
    ImU32 tone = 0;
};

struct State {
    HWND hwnd = nullptr;
    IDirect3DDevice9* device = nullptr;

    int tab = static_cast<int>(Tab::Inject);
    float open_t = 0.f;
    anim::spring open_scale;

    GameMonitor monitor;
    DllStatus dll;
    std::string dll_path;
    std::string validated_path;

    std::future<InjectionOutcome> future;
    bool busy = false;
    bool has_outcome = false;
    bool outcome_ok = false;
    std::wstring outcome_message;
    DWORD outcome_pid = 0;
    std::string outcome_module;

    bool browse_requested = false;
    bool pending_inject = false;

    // Launch & Inject flow: wait for the game to start, its modules to load and
    // a short settle period before injecting automatically.
    bool auto_inject = false;
    ULONGLONG auto_started_at = 0;
    ULONGLONG auto_modules_ready_at = 0;

    std::deque<LogEntry> log;

    GamePhase prev_phase = GamePhase::NotFound;
    DWORD prev_pid = 0;
    std::wstring prev_version_sig;
    bool prev_initialized = false;
};

State s;

// ---------------------------------------------------------------------------
// Layout / small helpers
// ---------------------------------------------------------------------------

rect panel_rect(ImVec2 display) {
    const ImVec2 size(kPanelWidth, kPanelHeight);
    const ImVec2 pos(ImFloor((display - size) * 0.5f));
    return rect::from_size(pos, size);
}

struct HeaderButtons {
    rect minimize;
    rect close;
};

HeaderButtons header_buttons(const rect& header) {
    const rect line = header.inset(kMargin, 0.f);
    const rect close = line.align_right(ImVec2(kHeaderButton, kHeaderButton));
    const rect minimize = close.offset(ImVec2(-kHeaderButton - 6.f, 0.f));
    return { minimize, close };
}

std::string format_size(unsigned long long bytes) {
    char buffer[32] = {};
    if (bytes >= 1024ull * 1024ull) {
        std::snprintf(buffer, sizeof(buffer), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes >= 1024ull) {
        std::snprintf(buffer, sizeof(buffer), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%llu B", bytes);
    }
    return buffer;
}

void add_log(int level, std::string text) {
    SYSTEMTIME time{};
    GetLocalTime(&time);
    char stamp[16] = {};
    std::snprintf(stamp, sizeof(stamp), "%02u:%02u:%02u", time.wHour, time.wMinute, time.wSecond);

    LogEntry entry;
    entry.time = stamp;
    entry.text = std::move(text);
    entry.level = level;
    s.log.push_front(std::move(entry));
    while (s.log.size() > 50) {
        s.log.pop_back();
    }

    const std::string& text_ref = s.log.front().text;
    if (level == 2) {
        sinewave::log::error("{}", text_ref);
    } else {
        sinewave::log::info("{}", text_ref);
    }
}

void draw_background(ImDrawList* bg, const rect& screen) {
    bg->AddRectFilledMultiColor(screen.min, screen.max,
                                colors::rgb(0x0B0C10), colors::rgb(0x0E0F14),
                                colors::rgb(0x090A0D), colors::rgb(0x0B0C10));

    auto glow = [&](ImVec2 center, float radius, ImU32 color) {
        for (int i = 0; i < 18; ++i) {
            const float t = static_cast<float>(i) / 17.f;
            const float r = radius * (1.f - 0.86f * t);
            const float alpha = 0.030f * (1.f - t) + 0.004f;
            bg->AddCircleFilled(center, r, colors::with_alpha(color, alpha), 48);
        }
    };
    glow(ImVec2(screen.width() * 0.12f, 18.f), 280.f, colors::rgb(config::accent));
    glow(ImVec2(screen.width() * 0.92f, screen.height() * 0.94f), 250.f, colors::rgb(0x5C6DFF));
}

void draw_glyph(ImDrawList* dl, Glyph glyph, ImVec2 center, float half, ImU32 color) {
    const ImVec2 c = ImFloor(center) + ImVec2(0.5f, 0.5f);
    switch (glyph) {
    case Glyph::target: {
        dl->AddCircle(c, half * 0.58f, color, 24, 1.4f);
        dl->AddCircleFilled(c, half * 0.16f, color, 12);
        for (int i = 0; i < 4; ++i) {
            const float angle = IM_PI * 0.5f * static_cast<float>(i);
            const ImVec2 dir(std::cos(angle), std::sin(angle));
            dl->AddLine(c + dir * half * 0.82f, c + dir * half * 1.12f, color, 1.5f);
        }
        break;
    }
    case Glyph::info: {
        dl->AddCircle(c, half * 0.84f, color, 24, 1.4f);
        dl->AddCircleFilled(c + ImVec2(0.f, -half * 0.42f), half * 0.12f, color, 10);
        dl->AddLine(c + ImVec2(0.f, -half * 0.12f), c + ImVec2(0.f, half * 0.46f), color, 1.7f);
        break;
    }
    case Glyph::refresh: {
        const float radius = half * 0.72f;
        const float start = -IM_PI * 0.35f;
        const float end = IM_PI * 1.15f;
        dl->PathArcTo(c, radius, start, end, 20);
        dl->PathStroke(color, 0, 1.5f);
        const ImVec2 tip(c.x + std::cos(end) * radius, c.y + std::sin(end) * radius);
        const ImVec2 tangent(-std::sin(end), std::cos(end));
        const ImVec2 normal(std::cos(end), std::sin(end));
        dl->AddLine(tip, tip - tangent * half * 0.38f + normal * half * 0.30f, color, 1.5f);
        dl->AddLine(tip, tip - tangent * half * 0.38f - normal * half * 0.30f, color, 1.5f);
        break;
    }
    case Glyph::folder: {
        dl->PathLineTo(c + ImVec2(-half * 0.85f, -half * 0.55f));
        dl->PathLineTo(c + ImVec2(-half * 0.20f, -half * 0.55f));
        dl->PathLineTo(c + ImVec2(half * 0.02f, -half * 0.30f));
        dl->PathLineTo(c + ImVec2(half * 0.85f, -half * 0.30f));
        dl->PathLineTo(c + ImVec2(half * 0.85f, half * 0.65f));
        dl->PathLineTo(c + ImVec2(-half * 0.85f, half * 0.65f));
        dl->PathStroke(color, ImDrawFlags_Closed, 1.5f);
        break;
    }
    case Glyph::inject: {
        dl->AddLine(c + ImVec2(0.f, -half * 0.85f), c + ImVec2(0.f, half * 0.15f), color, 1.8f);
        dl->AddLine(c + ImVec2(-half * 0.42f, -half * 0.20f), c + ImVec2(0.f, half * 0.18f), color, 1.8f);
        dl->AddLine(c + ImVec2(half * 0.42f, -half * 0.20f), c + ImVec2(0.f, half * 0.18f), color, 1.8f);
        dl->AddLine(c + ImVec2(-half * 0.65f, half * 0.58f), c + ImVec2(half * 0.65f, half * 0.58f), color, 1.8f);
        break;
    }
    case Glyph::minimize:
        dl->AddLine(c + ImVec2(-half, 0.f), c + ImVec2(half, 0.f), color, 1.7f);
        break;
    case Glyph::cancel:
        dl->AddLine(c + ImVec2(-half * 0.65f, -half * 0.65f),
                    c + ImVec2(half * 0.65f, half * 0.65f), color, 1.7f);
        dl->AddLine(c + ImVec2(half * 0.65f, -half * 0.65f),
                    c + ImVec2(-half * 0.65f, half * 0.65f), color, 1.7f);
        break;
    }
}

void draw_status_dot(ImDrawList* dl, ImVec2 center, ImU32 color) {
    dl->AddCircleFilled(center, 7.f, colors::with_alpha(color, 0.16f), 24);
    dl->AddCircleFilled(center, 3.2f, color, 20);
}

void draw_status_block(ImDrawList* dl, const rect& row, ImU32 color, const char* title,
                       const char* subtitle) {
    draw_status_dot(dl, ImVec2(row.min.x + 7.f, row.min.y + 17.f), color);
    const rect title_rect(ImVec2(row.min.x + 23.f, row.min.y), ImVec2(row.max.x, row.min.y + 22.f));
    const rect subtitle_rect(ImVec2(row.min.x + 23.f, row.min.y + 22.f), ImVec2(row.max.x, row.min.y + 42.f));
    draw::text_fit(dl, fonts::strong(), title_rect, colors::text, title);
    draw::text_fit(dl, fonts::caption(), subtitle_rect, colors::text_muted, subtitle);
}

void draw_chip(ImDrawList* dl, const rect& box, const char* label, ImU32 color) {
    dl->AddRectFilled(box.min, box.max, colors::with_alpha(color, 0.14f), layout::item_radius);
    draw::text(dl, fonts::caption(), box, color, label, 0.5f);
}

void draw_pulse(ImDrawList* dl, const rect& r, float radius, ImGuiID id) {
    const float t = anim::since(id, 0.5f);
    if (t >= 1.f) {
        return;
    }
    const float grow = anim::ease_out_cubic(t) * 6.f;
    dl->AddRect(r.min - ImVec2(grow, grow), r.max + ImVec2(grow, grow),
                widgets::faded(colors::accent((1.f - t) * 0.7f)), radius + grow, 0, 1.5f);
}

void draw_icon_label(ImDrawList* dl, ImFont* font, const rect& area, Glyph glyph,
                     const char* label, ImU32 ink, float glyph_half = 8.f) {
    const float text_width = draw::measure(font, label).x;
    const float gap = 8.f;
    const float total = glyph_half * 2.f + gap + text_width;
    const float start_x = ImFloor(area.center().x - total * 0.5f);
    draw_glyph(dl, glyph, ImVec2(start_x + glyph_half, area.center().y), glyph_half, ink);
    const rect text_rect(ImVec2(start_x + glyph_half * 2.f + gap, area.min.y),
                         ImVec2(area.max.x, area.max.y));
    draw::text(dl, font, text_rect, ink, label);
}

bool soft_button(const char* id, const rect& r, const char* label, Glyph glyph) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool hovered = false;
    bool held = false;
    const bool clicked = widgets::pressable(id, r, &hovered, &held);
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    if (clicked) {
        ImGui::GetStateStorage()->SetFloat(widgets::key(id, "clicked-at"), anim::now());
    }

    const float hover = anim::follow(widgets::key(id, "hover"), hovered ? 1.f : 0.f, 16.f);
    const float press = anim::bounce(widgets::key(id, "press"), held ? 1.f : 0.f, 520.f, 22.f);
    const draw::mark start = draw::begin(dl);

    dl->AddRectFilled(r.min, r.max,
                      widgets::faded(colors::mix(colors::fill, colors::fill_hot, hover)),
                      layout::field_radius);
    const ImU32 ink = widgets::faded(colors::mix(colors::text_soft, colors::text, hover));
    draw_icon_label(dl, fonts::body(), r, glyph, label, ink, 7.f);

    if (press != 0.f) {
        draw::transform(dl, start, r.center(), 1.f - 0.04f * press, ImVec2(0.f, 0.f), 1.f);
    }
    draw_pulse(dl, r, layout::field_radius, widgets::key(id, "clicked-at"));
    return clicked;
}

bool accent_button(const char* id, const rect& r, const char* label, Glyph glyph, bool enabled) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool hovered = false;
    bool held = false;
    const bool clicked = widgets::pressable(id, r, &hovered, &held);
    if (hovered && enabled) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    if (clicked && enabled) {
        ImGui::GetStateStorage()->SetFloat(widgets::key(id, "clicked-at"), anim::now());
    }

    const float hover = anim::follow(widgets::key(id, "hover"), hovered && enabled ? 1.f : 0.f, 16.f);
    const float press = enabled
                            ? anim::bounce(widgets::key(id, "press"), held ? 1.f : 0.f, 520.f, 22.f)
                            : 0.f;
    const draw::mark start = draw::begin(dl);

    const ImU32 fill = enabled ? colors::mix(colors::accent(), colors::white, hover * 0.16f)
                               : colors::fill;
    dl->AddRectFilled(r.min, r.max, widgets::faded(fill), layout::field_radius);
    if (enabled && hover > 0.01f) {
        dl->AddRect(r.min, r.max, colors::with_alpha(colors::white, 0.22f * hover),
                    layout::field_radius, 0, 1.f);
    }
    const ImU32 ink = enabled ? widgets::faded(colors::ink) : widgets::faded(colors::text_muted);
    draw_icon_label(dl, fonts::strong(), r, glyph, label, ink, 8.f);

    if (press != 0.f) {
        draw::transform(dl, start, r.center(), 1.f - 0.04f * press, ImVec2(0.f, 0.f), 1.f);
    }
    if (enabled) {
        draw_pulse(dl, r, layout::field_radius, widgets::key(id, "clicked-at"));
    }
    return clicked && enabled;
}

// ---------------------------------------------------------------------------
// Logo / header / rail
// ---------------------------------------------------------------------------

void switch_tab(int next) {
    if (next == s.tab || next < 0 || next > 1) {
        return;
    }
    widgets::enter_page(ImVec2(0.f, next > s.tab ? 26.f : -26.f));
    popup::close_all();
    text_field::unfocus();
    s.tab = next;
}

bool header_close_button(ImDrawList* dl, const rect& box) {
    bool hovered = false;
    const bool clicked = widgets::pressable("header-close", box, &hovered);
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    const float hover = anim::follow(widgets::key("header-close", "hover"), hovered ? 1.f : 0.f, 16.f);
    dl->AddRectFilled(box.min, box.max, colors::with_alpha(colors::fill, hover), layout::field_radius);
    const ImU32 ink = colors::mix(colors::text_muted, colors::text, ImSaturate(hover));
    for (int i = 0; i < 2; ++i) {
        const float angle = IM_PI * (0.25f + 0.5f * static_cast<float>(i) + 0.5f * hover);
        const ImVec2 arm = ImVec2(std::cos(angle), std::sin(angle)) * 6.5f;
        dl->AddLine(box.center() - arm, box.center() + arm, ink, 1.7f);
    }
    return clicked;
}

void draw_header(ImDrawList* dl, const rect& header) {
    const HeaderButtons buttons = header_buttons(header);
    rect line = header.inset(kMargin, 0.f);

    const rect logo_box = line.cut_left(layout::logo_size, 14.f);
    const float pop = anim::bounce(ImGui::GetID("logo-pop"), 1.f, 340.f, 18.f);
    logo::draw(dl, logo_box.center(), colors::accent(), ImMax(pop, 0.f));

    const float words_x = line.min.x;
    rect words = line.align_left(ImVec2(line.width(), 40.f));
    const float name_width = draw::wordmark(dl, fonts::wordmark(), words.cut_top(22.f));
    draw::text(dl, fonts::body(), words.offset(ImVec2(0.f, 2.f)), colors::text_muted, "Injector");

    notice::draw(dl, rect(ImVec2(words_x + name_width + 20.f, header.min.y),
                          ImVec2(buttons.minimize.min.x - 12.f, header.max.y)));

    {
        bool hovered = false;
        const bool clicked = widgets::pressable("header-minimize", buttons.minimize, &hovered);
        if (hovered) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        const float hover = anim::follow(widgets::key("header-minimize", "hover"),
                                         hovered ? 1.f : 0.f, 16.f);
        dl->AddRectFilled(buttons.minimize.min, buttons.minimize.max,
                          colors::with_alpha(colors::fill, hover), layout::field_radius);
        const ImU32 ink = colors::mix(colors::text_muted, colors::text, ImSaturate(hover));
        draw_glyph(dl, Glyph::minimize, buttons.minimize.center(), 6.5f, ink);
        if (clicked) {
            ShowWindow(s.hwnd, SW_MINIMIZE);
        }
    }

    if (header_close_button(dl, buttons.close)) {
        PostMessageW(s.hwnd, WM_CLOSE, 0, 0);
    }
}

int draw_rail(ImDrawList* dl, const rect& rail, int current) {
    ImGui::PushID("injector-rail");
    const rect inner = rail.inset(layout::rail_pad);
    const float step = layout::rail_tile + layout::rail_gap;
    auto row = [&](int index) {
        return rect::from_size(inner.min + ImVec2(0.f, step * static_cast<float>(index)),
                               ImVec2(inner.width(), layout::rail_tile));
    };

    dl->AddRectFilled(rail.min, rail.max, colors::card, layout::card_radius);

    static const Glyph glyphs[] = { Glyph::target, Glyph::info };
    int clicked = -1;
    for (int i = 0; i < 2; ++i) {
        const rect r = row(i);
        ImGui::PushID(i);
        bool hovered = false;
        if (widgets::pressable("tab", r, &hovered)) {
            clicked = i;
        }
        if (hovered) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        const float hover = anim::follow(widgets::key("tab", "hover"),
                                         hovered && i != current ? 1.f : 0.f, 16.f);
        ImGui::PopID();

        dl->AddRectFilled(r.min, r.max, colors::with_alpha(colors::fill, hover), layout::item_radius);
        draw_glyph(dl, glyphs[i], r.center(), 8.f,
                   colors::mix(colors::text_muted, colors::text, ImSaturate(hover)));
    }

    ImGuiStorage* storage = ImGui::GetStateStorage();
    if (current >= 0) {
        storage->SetInt(ImGui::GetID("last"), current);
    }
    const float top = step * static_cast<float>(storage->GetInt(ImGui::GetID("last")));
    const anim::span y = anim::glide(ImGui::GetID("pill"), top, top + layout::rail_tile);
    const float on = ImSaturate(anim::bounce(ImGui::GetID("pill-on"), current >= 0 ? 1.f : 0.f));
    const float thin = (1.f - on) * inner.width() * 0.5f;
    const rect pill(ImVec2(inner.min.x + thin, inner.min.y + y.from),
                    ImVec2(inner.max.x - thin, inner.min.y + y.to));
    dl->AddRectFilled(pill.min, pill.max, colors::accent(on), layout::item_radius);
    dl->PushClipRect(pill.min, pill.max, true);
    for (int i = 0; i < 2; ++i) {
        draw_glyph(dl, glyphs[i], row(i).center(), 8.f, colors::with_alpha(colors::ink, on));
    }
    dl->PopClipRect();

    ImGui::PopID();
    return clicked;
}

// ---------------------------------------------------------------------------
// Cards
// ---------------------------------------------------------------------------

bool can_inject_now() {
    const GameStatus& g = s.monitor.status();
    return !s.busy && g.phase == GamePhase::Running && g.architecture_known && g.architecture_ok &&
           g.version_known && g.version_ok && g.game_modules_loaded && !g.module_loaded && s.dll.valid;
}

Readiness current_readiness() {
    const GameStatus& g = s.monitor.status();
    if (s.busy) {
        return { false, "Injecting...", colors::accent() };
    }
    if (s.auto_inject) {
        if (g.phase == GamePhase::Running && g.game_modules_loaded) {
            return { false, "Waiting for the main menu...", colors::accent() };
        }
        if (g.phase == GamePhase::Running) {
            return { false, "Waiting for the game to load...", colors::accent() };
        }
        return { false, "Launching Garry's Mod...", colors::accent() };
    }
    switch (g.phase) {
    case GamePhase::NotFound:
        if (!s.dll.valid) {
            return { false, s.dll_path.empty() ? "Select a DLL to inject" : "Selected DLL is not valid",
                     colors::text_muted };
        }
        return { false, "Ready to launch Garry's Mod", kOk };
    case GamePhase::WrongExecutable:
        return { false, "Wrong executable (start x64)", colors::danger };
    case GamePhase::AccessDenied:
        return { false, "Access denied - run as admin", colors::danger };
    case GamePhase::Running:
        break;
    }
    if (!g.architecture_known) {
        return { false, "Unsupported process", colors::danger };
    }
    if (!g.architecture_ok) {
        return { false, "64-bit game required", colors::danger };
    }
    if (!g.version_known) {
        return { false, "Checking game version...", colors::accent() };
    }
    if (!g.version_ok) {
        return { false, "Game version mismatch", colors::danger };
    }
    if (!g.game_modules_loaded) {
        return { false, "Waiting for the game to load...", colors::accent() };
    }
    if (g.module_loaded) {
        return { false, "Already injected - press INSERT", kOk };
    }
    if (!s.dll.valid) {
        return { false, "Select a valid 64-bit DLL", colors::text_muted };
    }
    return { true, "Ready to inject", kOk };
}

void begin_inject() {
    if (!can_inject_now()) {
        return;
    }
    const GameStatus& g = s.monitor.status();
    const DWORD pid = g.pid;
    const std::wstring path = s.dll.path;
    const std::wstring module = s.dll.module_name;

    s.busy = true;
    s.has_outcome = false;
    s.outcome_ok = false;
    s.outcome_message.clear();
    s.outcome_pid = pid;
    s.outcome_module = wide_to_utf8(module);

    s.future = std::async(std::launch::async, [pid, path, module]() {
        return inject_dll(pid, path, module);
    });
    add_log(3, "Injecting into PID " + std::to_string(pid) + "...");
    notice::show("Injecting...");
}

void cancel_auto_inject() {
    if (!s.auto_inject) {
        return;
    }
    s.auto_inject = false;
    s.auto_modules_ready_at = 0;
    add_log(0, "Auto-inject cancelled.");
    notice::show("Cancelled");
}

void begin_launch_and_inject() {
    if (s.busy || s.auto_inject) {
        return;
    }
    const GameStatus& g = s.monitor.status();
    if (g.phase == GamePhase::Running) {
        begin_inject();
        return;
    }
    if (g.phase != GamePhase::NotFound || !s.dll.valid) {
        return;
    }

    LaunchResult launch = launch_game();
    if (!launch.success) {
        s.has_outcome = true;
        s.outcome_ok = false;
        s.outcome_message = launch.message;
        add_log(2, "Launch failed: " + wide_to_utf8(launch.message));
        notice::show("Launch failed");
        return;
    }

    s.auto_inject = true;
    s.auto_started_at = GetTickCount64();
    s.auto_modules_ready_at = 0;
    s.has_outcome = false;
    s.outcome_ok = false;
    s.outcome_message.clear();
    add_log(3, "Launching Garry's Mod...");
    notice::show("Launching...");
    s.monitor.refresh(false);
}

void draw_game_card(widgets::column& column, bool& refresh_clicked) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const GameStatus& g = s.monitor.status();
    rect body = widgets::begin_card("Garry's Mod", "Target process", column);

    const bool running = g.phase == GamePhase::Running;
    const bool arch_ok = running && g.architecture_known && g.architecture_ok;

    const char* title = "Not running";
    std::string subtitle = "Launch Garry's Mod x64 to begin";
    ImU32 tone = colors::text_muted;
    switch (g.phase) {
    case GamePhase::NotFound:
        break;
    case GamePhase::WrongExecutable:
        title = "Wrong executable";
        subtitle = "32-bit gmod.exe is running";
        tone = colors::danger;
        break;
    case GamePhase::AccessDenied:
        title = "Access denied";
        subtitle = "Cannot inspect the game process";
        tone = colors::danger;
        break;
    case GamePhase::Running:
        if (!g.architecture_known) {
            title = "Unsupported process";
            subtitle = "Cannot determine process architecture";
            tone = colors::danger;
        } else if (!g.architecture_ok) {
            title = "Unsupported process";
            subtitle = "64-bit gmod_win64.exe is required";
            tone = colors::danger;
        } else {
            title = "Running";
            subtitle = "PID " + std::to_string(g.pid) + "  \xC2\xB7  gmod_win64.exe";
            tone = kOk;
        }
        break;
    }

    const rect status_row = body.cut_top(46.f);
    draw_status_block(dl, status_row, tone, title, subtitle.c_str());

    if (running && arch_ok) {
        const float chip_width = draw::measure(fonts::caption(), "x64").x + 18.f;
        const rect chip(ImVec2(status_row.max.x - chip_width, status_row.min.y + 3.f),
                        ImVec2(status_row.max.x, status_row.min.y + 25.f));
        draw_chip(dl, chip, "x64", kOk);
    }

    const rect path_row = body.cut_top(22.f);
    if (running && !g.exe_path.empty()) {
        draw::text_fit(dl, fonts::caption(), path_row, colors::text_muted,
                       wide_to_utf8(g.exe_path).c_str());
    } else if (g.phase == GamePhase::WrongExecutable) {
        draw::text_fit(dl, fonts::caption(), path_row, colors::text_muted,
                       "Start the x64 branch from Steam.");
    }

    body.min.y += 8.f;
    const rect refresh_row = body.cut_top(36.f);
    if (soft_button("refresh-status", refresh_row, "Refresh status", Glyph::refresh)) {
        refresh_clicked = true;
    }
    widgets::end_card(column, body);
}

void draw_version_card(widgets::column& column) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const GameStatus& g = s.monitor.status();
    const std::string version_description = std::string("Supported build ") + kSupportedBuildAscii;
    rect body = widgets::begin_card("Version", version_description.c_str(), column);

    const char* title = "Not checked";
    std::string subtitle = "Waiting for Garry's Mod";
    ImU32 tone = colors::text_muted;

    if (g.phase == GamePhase::Running) {
        if (!g.architecture_known) {
            title = "Check unavailable";
            subtitle = "Cannot determine process architecture";
            tone = colors::danger;
        } else if (!g.architecture_ok) {
            title = "Unsupported version";
            subtitle = "64-bit gmod_win64.exe is required";
            tone = colors::danger;
        } else if (!g.version_known) {
            title = "Checking...";
            subtitle = "Fingerprinting game files";
            tone = colors::accent();
        } else if (g.version_ok) {
            title = "Supported version";
            subtitle = "Game build matches client patterns";
            tone = kOk;
        } else {
            title = "Unsupported version";
            std::string mismatch;
            for (const FileCheck& file : g.files) {
                if (!file.found || !file.matches) {
                    if (!mismatch.empty()) {
                        mismatch += ", ";
                    }
                    mismatch += wide_to_utf8(file.label);
                }
            }
            subtitle = mismatch.empty() ? "Game files do not match" : "Mismatch: " + mismatch;
            tone = colors::danger;
        }
    } else if (g.phase == GamePhase::AccessDenied) {
        title = "Check unavailable";
        subtitle = "Run the injector as administrator";
        tone = colors::danger;
    }

    const rect status_row = body.cut_top(46.f);
    draw_status_block(dl, status_row, tone, title, subtitle.c_str());

    for (int i = 0; i < kFileCount; ++i) {
        const rect row = body.cut_top(24.f);
        draw::text(dl, fonts::body(), row, colors::text_soft, kFileNames[i]);

        const char* state = "WAITING";
        ImU32 color = colors::text_muted;
        const FileCheck* file = i < static_cast<int>(g.files.size()) ? &g.files[static_cast<size_t>(i)] : nullptr;
        if (g.phase == GamePhase::Running && g.architecture_known && g.architecture_ok && g.version_known) {
            if (file != nullptr && file->found && file->matches) {
                state = "OK";
                color = kOk;
            } else if (file != nullptr && !file->found) {
                state = "MISSING";
                color = colors::danger;
            } else {
                state = "MISMATCH";
                color = colors::danger;
            }
        }
        draw::text(dl, fonts::caption(), row, color, state, 1.f);
    }
    widgets::end_card(column, body);
}

void draw_dll_card(widgets::column& column) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    rect body = widgets::begin_card("DLL", "Library to inject", column);

    const rect field = body.cut_top(38.f);
    if (text_field::draw("dll-path", s.dll_path, field, "Path to sinewave.dll", 260)) {
        s.pending_inject = true;
    }
    if (!text_field::is_focused() && ImGui::IsWindowHovered() &&
        field.contains(ImGui::GetIO().MousePos) && !s.dll_path.empty()) {
        tooltip::show(field, s.dll_path.c_str());
    }

    body.min.y += 6.f;
    const rect browse_row = body.cut_top(36.f);
    if (soft_button("browse-dll", browse_row, "Browse files", Glyph::folder)) {
        s.browse_requested = true;
    }

    body.min.y += 8.f;
    const rect status_row = body.cut_top(46.f);

    const char* title = "DLL not selected";
    std::string subtitle;
    ImU32 tone = colors::text_muted;
    if (!s.dll_path.empty()) {
        if (s.dll.valid) {
            title = "Valid 64-bit DLL";
            tone = kOk;
            subtitle = wide_to_utf8(s.dll.module_name);
            if (s.dll.size > 0) {
                subtitle += "  \xC2\xB7  " + format_size(s.dll.size);
            }
        } else if (s.dll.exists) {
            title = "Invalid DLL";
            tone = colors::danger;
            subtitle = s.dll.error;
        } else {
            title = "DLL not found";
            tone = colors::danger;
            subtitle = s.dll.error.empty() ? "File not found." : s.dll.error;
        }
    }
    draw_status_block(dl, status_row, tone, title, subtitle.c_str());
    widgets::end_card(column, body);
}

void draw_inject_card(widgets::column& column, const Readiness& readiness) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const GameStatus& g = s.monitor.status();
    rect body = widgets::begin_card("Inject", "Attach to Garry's Mod", column);

    const rect summary = body.cut_top(26.f);
    draw_status_dot(dl, ImVec2(summary.min.x + 7.f, summary.center().y), readiness.tone);
    const rect summary_text(ImVec2(summary.min.x + 23.f, summary.min.y),
                            ImVec2(summary.max.x, summary.max.y));
    draw::text_fit(dl, fonts::body(), summary_text, colors::text_soft, readiness.title);

    body.min.y += 6.f;
    const rect button_row = body.cut_top(44.f);
    if (s.busy) {
        accent_button("inject-action", button_row, "Injecting...", Glyph::inject, false);
    } else if (s.auto_inject) {
        if (soft_button("cancel-auto", button_row, "Cancel auto-inject", Glyph::cancel)) {
            cancel_auto_inject();
        }
    } else if (g.phase == GamePhase::NotFound) {
        if (accent_button("launch-inject", button_row, "Launch & Inject", Glyph::inject, s.dll.valid)) {
            begin_launch_and_inject();
        }
    } else {
        if (accent_button("inject-action", button_row, "Inject DLL", Glyph::inject, readiness.ready)) {
            begin_inject();
        }
    }

    body.min.y += 10.f;
    const rect result_row = body.cut_top(44.f);
    const rect first(ImVec2(result_row.min.x, result_row.min.y),
                     ImVec2(result_row.max.x, result_row.min.y + 22.f));
    const rect second(ImVec2(result_row.min.x, first.max.y),
                      ImVec2(result_row.max.x, result_row.max.y));
    if (s.busy) {
        draw::text_fit(dl, fonts::caption(), result_row, colors::text_muted,
                       "Waiting for LoadLibraryW...");
    } else if (s.auto_inject) {
        draw::text_fit(dl, fonts::caption(), first, colors::text_soft,
                       g.phase == GamePhase::NotFound ? "Starting Garry's Mod via Steam..."
                                                      : "Waiting for the game to load...");
        draw::text_fit(dl, fonts::caption(), second, colors::text_muted,
                       "Injection will start automatically.");
    } else if (s.has_outcome) {
        const ImU32 color = s.outcome_ok ? kOk : colors::danger;
        const std::string message = wide_to_utf8(s.outcome_message);
        draw::text_fit(dl, fonts::caption(), first, color, message.c_str());
        draw::text_fit(dl, fonts::caption(), second, colors::text_muted,
                       s.outcome_ok ? "Press INSERT in-game to open the menu."
                                    : "Check the activity log for details.");
    } else if (g.phase == GamePhase::NotFound) {
        draw::text_fit(dl, fonts::caption(), first, colors::text_muted,
                       "Launches Garry's Mod x64 and injects");
        draw::text_fit(dl, fonts::caption(), second, colors::text_muted,
                       "automatically once it is ready.");
    } else {
        draw::text_fit(dl, fonts::caption(), result_row, colors::text_muted,
                       "The menu opens with INSERT in-game.");
    }
    widgets::end_card(column, body);
}

void draw_inject_page(const rect& content) {
    widgets::page page = widgets::begin_page("inject-page", content);
    bool refresh_clicked = false;
    const Readiness readiness = current_readiness();

    draw_game_card(page.left, refresh_clicked);
    draw_version_card(page.left);
    draw_dll_card(page.right);
    draw_inject_card(page.right, readiness);

    if (refresh_clicked) {
        s.monitor.refresh(true);
    }
    widgets::end_page(page);
}

void draw_info_page(const rect& content) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    widgets::page page = widgets::begin_page("info-page", content);
    const GameStatus& g = s.monitor.status();

    {
        rect body = widgets::begin_card("Supported build", "Garry's Mod x64 reference", page.left);
        const rect status_row = body.cut_top(46.f);
        const bool version_ok = g.phase == GamePhase::Running && g.version_ok;
        draw_status_block(dl, status_row, version_ok ? kOk : colors::accent(),
                          kSupportedBuildAscii, version_ok ? "Running build is supported"
                                                           : "Pattern catalog build");

        for (int i = 0; i < kFileCount; ++i) {
            const SupportedFile& spec = kSupportedFiles[i];
            const rect head = body.cut_top(22.f);
            draw::text(dl, fonts::body(), head, colors::text, kFileNames[i]);

            const char* state = "WAITING";
            ImU32 color = colors::text_muted;
            const FileCheck* file = i < static_cast<int>(g.files.size()) ? &g.files[static_cast<size_t>(i)] : nullptr;
            if (g.phase == GamePhase::Running && g.architecture_ok && g.version_known) {
                if (file != nullptr && file->found && file->matches) {
                    state = "OK";
                    color = kOk;
                } else if (file != nullptr && !file->found) {
                    state = "MISSING";
                    color = colors::danger;
                } else {
                    state = "MISMATCH";
                    color = colors::danger;
                }
            }
            draw::text(dl, fonts::caption(), head, color, state, 1.f);

            const std::string expected = spec.expected_sha256;
            const rect line_one = body.cut_top(18.f);
            const rect line_two = body.cut_top(18.f);
            draw::text(dl, fonts::caption(), line_one, colors::text_muted, expected.substr(0, 32).c_str());
            draw::text(dl, fonts::caption(), line_two, colors::text_muted, expected.substr(32).c_str());
            body.min.y += 8.f;
        }
        widgets::end_card(page.left, body);
    }

    struct Step {
        const char* title;
        const char* detail;
    };
    static const Step steps[] = {
        { "1", "Launch Garry's Mod x64." },
        { "2", "Wait for the main menu." },
        { "3", "Pick sinewave.dll and Inject." },
        { "4", "Press INSERT in-game." },
    };

    {
        rect body = widgets::begin_card("How to use", "Quick start", page.right);
        for (const Step& step : steps) {
            const rect row = body.cut_top(30.f);
            const ImVec2 center(row.min.x + 12.f, row.center().y);
            dl->AddCircleFilled(center, 11.f, colors::with_alpha(colors::accent(), 0.16f), 24);
            draw::text(dl, fonts::caption(), ImVec2(center.x - 2.f, center.y - 8.f), colors::accent(), step.title);
            const rect text_rect(ImVec2(row.min.x + 32.f, row.min.y), ImVec2(row.max.x, row.max.y));
            draw::text_fit(dl, fonts::body(), text_rect, colors::text_soft, step.detail);
        }
        body.min.y += 6.f;
        const rect note_one = body.cut_top(20.f);
        const rect note_two = body.cut_top(20.f);
        const rect note_three = body.cut_top(20.f);
        draw::text_fit(dl, fonts::caption(), note_one, colors::text_muted,
                       "Only the supported build is accepted.");
        draw::text_fit(dl, fonts::caption(), note_two, colors::text_muted,
                       "Start the x64 branch from Steam.");
        draw::text_fit(dl, fonts::caption(), note_three, colors::text_muted,
                       "32-bit gmod.exe is ignored.");
        widgets::end_card(page.right, body);
    }

    {
        rect body = widgets::begin_card("Activity", "Latest events", page.right);
        int shown = 0;
        for (const LogEntry& entry : s.log) {
            if (shown >= 4) {
                break;
            }
            const rect row = body.cut_top(22.f);
            draw::text(dl, fonts::caption(), row, colors::text_muted, entry.time.c_str());
            ImU32 color = colors::text_soft;
            if (entry.level == 1) color = kOk;
            else if (entry.level == 2) color = colors::danger;
            else if (entry.level == 3) color = colors::accent();
            const rect text_rect(ImVec2(row.min.x + 54.f, row.min.y), ImVec2(row.max.x, row.max.y));
            draw::text_fit(dl, fonts::caption(), text_rect, color, entry.text.c_str());
            ++shown;
        }
        if (shown == 0) {
            const rect row = body.cut_top(22.f);
            draw::text(dl, fonts::caption(), row, colors::text_muted, "No activity yet.");
        }
        widgets::end_card(page.right, body);
    }

    widgets::end_page(page);
}

// ---------------------------------------------------------------------------
// State transitions
// ---------------------------------------------------------------------------

std::wstring version_signature(const GameStatus& g) {
    if (g.phase != GamePhase::Running) {
        return L"n/a";
    }
    if (!g.architecture_known) {
        return L"arch-unknown";
    }
    if (!g.architecture_ok) {
        return L"arch-bad";
    }
    if (!g.version_known) {
        return L"checking";
    }
    if (g.version_ok) {
        return L"ok";
    }
    std::wstring signature = L"mismatch:";
    for (const FileCheck& file : g.files) {
        if (!file.found || !file.matches) {
            if (signature.size() > 9) {
                signature += L",";
            }
            signature += file.label;
        }
    }
    return signature;
}

void record_transitions() {
    const GameStatus& g = s.monitor.status();
    const bool first = !s.prev_initialized;

    if (first || g.phase != s.prev_phase || g.pid != s.prev_pid) {
        switch (g.phase) {
        case GamePhase::NotFound:
            add_log(0, "Garry's Mod is not running.");
            break;
        case GamePhase::WrongExecutable:
            add_log(2, "32-bit gmod.exe detected; start the x64 branch.");
            break;
        case GamePhase::AccessDenied:
            add_log(2, "Cannot inspect the game process: " + wide_to_utf8(g.error));
            break;
        case GamePhase::Running:
            add_log(1, "Game detected (PID " + std::to_string(g.pid) + ").");
            break;
        }
    }

    const std::wstring signature = version_signature(g);
    if (signature != s.prev_version_sig) {
        if (signature == L"ok") {
            add_log(1, "Game build " + std::string(kSupportedBuildAscii) + " verified.");
        } else if (signature == L"arch-unknown") {
            add_log(2, "Could not determine the game architecture.");
        } else if (signature == L"arch-bad") {
            add_log(2, "Unsupported game architecture; 64-bit required.");
        } else if (signature.rfind(L"mismatch:", 0) == 0) {
            add_log(2, "Game version mismatch: " + wide_to_utf8(signature.substr(9)) + ".");
        }
        s.prev_version_sig = signature;
    }

    s.prev_phase = g.phase;
    s.prev_pid = g.pid;
    s.prev_initialized = true;
}

void validate_current_dll(bool announce) {
    const bool was_valid = s.dll.valid;
    const std::wstring was_path = s.dll.path;

    s.validated_path = s.dll_path;
    DllStatus next = validate_dll(utf8_to_wide(s.dll_path));
    const bool now_valid = next.valid;
    const std::wstring now_path = next.path;
    s.dll = std::move(next);

    if (s.dll.valid) {
        s.monitor.set_tracked_module(s.dll.module_name);
    } else {
        s.monitor.set_tracked_module({});
    }

    if (announce || now_valid != was_valid || (now_valid && now_path != was_path)) {
        if (now_valid) {
            add_log(1, "DLL ready: " + wide_to_utf8(s.dll.module_name));
        } else if (announce || was_valid) {
            add_log(2, "DLL check failed: " + s.dll.error);
        }
    }
}

void open_dll_dialog() {
    wchar_t file[4096] = {};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = s.hwnd;
    dialog.lpstrFilter = L"DLL files (*.dll)\0*.dll\0All files (*.*)\0*.*\0";
    dialog.lpstrFile = file;
    dialog.nMaxFile = static_cast<DWORD>(sizeof(file) / sizeof(file[0]));
    dialog.lpstrTitle = L"Select DLL to inject";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;

    if (GetOpenFileNameW(&dialog)) {
        s.dll_path = wide_to_utf8(file);
        text_field::unfocus();
        validate_current_dll(true);
    }
}

void poll_injection() {
    if (!s.busy || !s.future.valid()) {
        return;
    }
    if (s.future.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
        return;
    }

    InjectionOutcome outcome = s.future.get();
    s.busy = false;
    s.has_outcome = true;
    s.outcome_ok = outcome.success;
    s.outcome_message = outcome.message;

    if (outcome.success) {
        add_log(1, "Injected into PID " + std::to_string(s.outcome_pid) + ".");
        notice::show("Injected");
        s.monitor.refresh(false);
    } else {
        add_log(2, "Injection failed: " + wide_to_utf8(outcome.message));
        notice::show("Injection failed");
    }
}

void draw_menu(const rect& screen) {
    const rect panel = panel_rect(screen.size());
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::SetNextWindowPos(panel.min);
    ImGui::SetNextWindowSize(panel.size());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##injector", nullptr, flags);
    ImGui::PopStyleVar(2);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    draw::frosted(dl, panel, kPanelRadius);

    rect area = panel;
    const rect header = area.cut_top(kHeaderHeight);
    area.cut_bottom(kMargin);
    area = area.inset(kMargin, 0.f);
    const rect rail = area.cut_left(kRailWidth, kGap);
    const rect content = area;

    draw_header(dl, header);
    if (s.tab == static_cast<int>(Tab::Inject)) {
        draw_inject_page(content);
    } else {
        draw_info_page(content);
    }
    const int picked = draw_rail(dl, rail, s.tab);
    if (picked >= 0 && picked != s.tab) {
        switch_tab(picked);
    }

    dl->AddRect(panel.min + ImVec2(0.5f, 0.5f), panel.max - ImVec2(0.5f, 0.5f),
                colors::edge, kPanelRadius);

    if (s.open_t < 1.f || s.open_scale.value != 1.f) {
        const float scale = 0.92f + 0.08f * ImMax(s.open_scale.value, 0.f);
        draw::transform(dl, { 0, 0 }, panel.center(), scale, ImVec2(0.f, 0.f),
                        anim::ease_out_cubic(s.open_t), true);
    }
    ImGui::End();
}

} // namespace

void initialize(HWND window, IDirect3DDevice9* device) {
    s.hwnd = window;
    s.device = device;

    textures::initialize(device);
    blur_renderer::initialize(device);
    blur_renderer::set_strength(4);
    fonts::load();
    icons::load();
    logo::load();

    s.open_t = 0.f;
    s.open_scale = {};
    s.tab = static_cast<int>(Tab::Inject);
    s.auto_inject = false;
    s.auto_started_at = 0;
    s.auto_modules_ready_at = 0;
    widgets::enter_page(ImVec2(0.f, 26.f));

    s.dll_path = wide_to_utf8(default_dll_path());
    s.validated_path.clear();
    s.prev_initialized = false;
    validate_current_dll(true);
    s.monitor.tick(false);
    record_transitions();
    add_log(0, "Injector ready (" + std::string(kSupportedBuildAscii) + ").");
}

void shutdown() {
    if (s.busy && s.future.valid()) {
        s.future.wait();
    }
    blur_renderer::shutdown();
    textures::release_all();
    s.device = nullptr;
    s.hwnd = nullptr;
}

void on_device_lost() {
    blur_renderer::invalidate();
    textures::release_all();
}

void on_device_reset() {
    icons::load();
    logo::load();
}

void process_auto_inject() {
    if (!s.auto_inject) {
        return;
    }
    const GameStatus& g = s.monitor.status();
    const ULONGLONG now = GetTickCount64();

    if (g.phase == GamePhase::Running && g.architecture_known && g.architecture_ok &&
        g.version_known && !g.version_ok) {
        s.auto_inject = false;
        s.auto_modules_ready_at = 0;
        s.has_outcome = true;
        s.outcome_ok = false;
        s.outcome_message = L"Auto-inject stopped: unsupported game version.";
        add_log(2, "Auto-inject stopped: game version mismatch.");
        notice::show("Version mismatch");
        return;
    }
    if (g.phase == GamePhase::Running && g.module_loaded) {
        s.auto_inject = false;
        s.auto_modules_ready_at = 0;
        s.has_outcome = true;
        s.outcome_ok = true;
        s.outcome_message = L"sinewave.dll is already loaded in the game.";
        add_log(1, "sinewave.dll is already loaded.");
        notice::show("Already loaded");
        return;
    }
    if (g.phase == GamePhase::Running && g.game_modules_loaded) {
        if (s.auto_modules_ready_at == 0) {
            s.auto_modules_ready_at = now;
        }
        if (now - s.auto_modules_ready_at >= 4000 && can_inject_now()) {
            s.auto_inject = false;
            begin_inject();
            return;
        }
    } else {
        s.auto_modules_ready_at = 0;
    }
    if (s.auto_inject && now - s.auto_started_at >= 120000) {
        s.auto_inject = false;
        s.auto_modules_ready_at = 0;
        s.has_outcome = true;
        s.outcome_ok = false;
        s.outcome_message = L"Timed out waiting for Garry's Mod to start.";
        add_log(2, "Auto-inject timed out waiting for the game.");
        notice::show("Launch timed out");
    }
}

void update() {
    if (s.dll_path != s.validated_path) {
        validate_current_dll(false);
    }
    s.monitor.tick(false);
    record_transitions();
    poll_injection();
    process_auto_inject();

    if (s.browse_requested) {
        s.browse_requested = false;
        open_dll_dialog();
    }
    if (s.pending_inject) {
        s.pending_inject = false;
        if (can_inject_now()) {
            begin_inject();
        }
    }
}

void render() {
    const rect screen = rect::from_size(ImVec2(0.f, 0.f), ImGui::GetIO().DisplaySize);
    s.open_t = anim::approach(s.open_t, 1.f, 9.f);
    s.open_scale.update(1.f, 260.f, 21.f);

    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    draw_background(bg, screen);
    blur_renderer::capture(bg);
    draw_menu(screen);

    popup::render_all();
    tooltip::render();
}

bool is_header_drag_point(int client_x, int client_y) {
    if (s.hwnd == nullptr) {
        return false;
    }
    RECT client{};
    if (!GetClientRect(s.hwnd, &client)) {
        return false;
    }
    const float width = static_cast<float>(client.right - client.left);
    const float height = static_cast<float>(client.bottom - client.top);
    const float panel_x = std::floor((width - kPanelWidth) * 0.5f);
    const float panel_y = std::floor((height - kPanelHeight) * 0.5f);

    const float x = static_cast<float>(client_x);
    const float y = static_cast<float>(client_y);
    if (x < panel_x || x >= panel_x + kPanelWidth || y < panel_y || y >= panel_y + kHeaderHeight) {
        return false;
    }

    const float right = panel_x + kPanelWidth - kMargin;
    const float close_x0 = right - kHeaderButton;
    const float close_x1 = right;
    const float minimize_x0 = close_x0 - 6.f - kHeaderButton;
    const float minimize_x1 = close_x0 - 6.f;
    const float button_y0 = panel_y + std::floor((kHeaderHeight - kHeaderButton) * 0.5f);
    const float button_y1 = button_y0 + kHeaderButton;
    if (y >= button_y0 - 2.f && y < button_y1 + 2.f) {
        if ((x >= close_x0 - 2.f && x < close_x1 + 2.f) ||
            (x >= minimize_x0 - 2.f && x < minimize_x1 + 2.f)) {
            return false;
        }
    }
    return true;
}

void on_drop_files(const std::vector<std::wstring>& paths) {
    if (paths.empty()) {
        return;
    }
    const std::wstring* chosen = &paths.front();
    for (const std::wstring& path : paths) {
        if (lower_ext(path) == L".dll") {
            chosen = &path;
            break;
        }
    }
    s.dll_path = wide_to_utf8(*chosen);
    text_field::unfocus();
    validate_current_dll(true);
}

} // namespace injector::app
