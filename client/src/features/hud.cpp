#include "features/hud.hpp"

#include "app/binds.h"
#include "app/gui.h"
#include "features/esp.hpp"
#include "features/minimap.hpp"
#include "pages/esp_page.h"
#include "sdk/context.hpp"
#include "sdk/cvar.hpp"
#include "sdk/engine.hpp"
#include "sdk/entity.hpp"
#include "sdk/entity_list.hpp"
#include "sdk/gmod_lua.hpp"
#include "sdk/usercmd.hpp"

#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "theme/colors.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sinewave::features {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kMetersPerUnit = 0.0254f;
constexpr unsigned long long kCandidateRefreshMs = 400;
constexpr unsigned long long kKillEffectMs = 1100;
constexpr unsigned long long kJumpEffectMs = 700;
constexpr int kCrosshairCount = 4;

struct Candidate {
    int index = 0;
    bool player = false;
};

struct TargetSnapshot {
    bool valid = false;
    int health = 0;
    int max_health = 100;
    int armor = 0;
    float distance_m = 0.f;
    std::string name;
    std::string weapon;
};

struct KillEvent {
    unsigned long long at = 0;
    sdk::Vector pos{};
};

struct Note {
    std::string text;
    ImU32 color = IM_COL32(255, 255, 255, 255);
    unsigned long long at = 0;
};

std::string lowercase(std::string value) {
    for (char& c : value) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value;
}

bool is_player_class(const std::string& lower_name) {
    static constexpr const char* kSuffix = "player";
    constexpr size_t kSuffixLength = 6;
    if (lower_name.size() < kSuffixLength) {
        return false;
    }
    return lower_name.compare(lower_name.size() - kSuffixLength, kSuffixLength, kSuffix) == 0;
}

sdk::Vector angle_forward(const sdk::QAngle& angles) {
    const float pitch = angles.pitch * kPi / 180.0f;
    const float yaw = angles.yaw * kPi / 180.0f;
    const float cp = std::cos(pitch);
    return sdk::Vector(cp * std::cos(yaw), cp * std::sin(yaw), -std::sin(pitch));
}

bool world_to_screen(const float* m, const sdk::Vector& p, float width, float height, ImVec2& out) {
    if (m == nullptr) {
        return false;
    }
    const float clip_x = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    const float clip_y = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
    const float clip_w = m[12] * p.x + m[13] * p.y + m[14] * p.z + m[15];
    if (clip_w <= 0.001f) {
        return false;
    }
    out.x = (clip_x / clip_w * 0.5f + 0.5f) * width;
    out.y = (0.5f - clip_y / clip_w * 0.5f) * height;
    return true;
}

bool ray_aabb(const sdk::Vector& origin, const sdk::Vector& dir, const sdk::Vector& mins,
              const sdk::Vector& maxs, float max_dist, float& out_dist) {
    const float o[3] = {origin.x, origin.y, origin.z};
    const float d[3] = {dir.x, dir.y, dir.z};
    const float lo[3] = {mins.x, mins.y, mins.z};
    const float hi[3] = {maxs.x, maxs.y, maxs.z};
    float tmin = 0.0f;
    float tmax = max_dist;
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-6f) {
            if (o[i] < lo[i] || o[i] > hi[i]) {
                return false;
            }
            continue;
        }
        float t1 = (lo[i] - o[i]) / d[i];
        float t2 = (hi[i] - o[i]) / d[i];
        if (t1 > t2) {
            std::swap(t1, t2);
        }
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) {
            return false;
        }
    }
    out_dist = tmin;
    return true;
}

bool key_down(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

void draw_outlined_text(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 color, const char* text, bool outline) {
    const ImVec2 floored = ImFloor(pos);
    if (outline) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                dl->AddText(font, font->LegacySize, floored + ImVec2((float)dx, (float)dy),
                            IM_COL32(0, 0, 0, 235), text);
            }
        }
    } else {
        dl->AddText(font, font->LegacySize, floored + ImVec2(1.f, 1.f), IM_COL32(0, 0, 0, 200), text);
    }
    dl->AddText(font, font->LegacySize, floored, color, text);
}

const char* const kKeystrokeLabels[] = { "W", "A", "S", "D", "SPACE", "LMB", "RMB" };
constexpr int kKeystrokeVk[] = { 'W', 'A', 'S', 'D', VK_SPACE, VK_LBUTTON, VK_RBUTTON };

} // namespace

struct HudImpl {
    std::mutex info_mutex;
    std::string nick;
    std::string server;
    std::atomic<float> ping_ms{0.0f};
    unsigned long long info_at = 0;
    int local_index = 0;

    std::mutex target_mutex;
    TargetSnapshot target;

    // Visual convar state.
    bool fb_applied = false;
    std::string fb_original;
    bool fb_have_original = false;

    bool hide_xhair_applied = false;
    std::string xhair_original;
    bool xhair_have_original = false;

    // Jump effect.
    bool was_grounded = false;
    bool jump_valid = false;
    unsigned long long jump_at = 0;
    sdk::Vector jump_pos{};

    // Target / kill scanning.
    std::vector<Candidate> candidates;
    unsigned long long candidates_at = 0;
    std::unordered_map<int, int> last_health;
    std::vector<KillEvent> kill_events;

    // Drag offsets for movable HUD widgets.
    ImVec2 watermark_offset{};
    ImVec2 keystrokes_offset{};
    bool watermark_dragging = false;
    bool keystrokes_dragging = false;
    ImVec2 drag_mouse{};
    ImVec2 drag_start{};

    // Notifications / spectators / damage tracking.
    std::mutex note_mutex;
    std::vector<Note> notes;
    std::vector<std::string> spectators;
    std::unordered_set<int> spectator_ids;
    unsigned long long spectator_at = 0;
    bool last_screenshot = false;
    int last_local_health = -1;
    unsigned char last_local_life = 0;
    unsigned long long last_attack_ms = 0;

    void add_note(std::string text, ImU32 color) {
        const misc_page::state& misc = gui::features().misc;
        if (!misc.notifications) {
            return;
        }
        const unsigned long long now = GetTickCount64();
        std::lock_guard<std::mutex> lock(note_mutex);
        if (notes.size() >= 16) {
            notes.erase(notes.begin());
        }
        notes.push_back({ std::move(text), color, now });
    }

    void update_local_notifications(const sdk::Entity& local, const sdk::CUserCmd* cmd) {
        const misc_page::state& misc = gui::features().misc;
        if (cmd != nullptr && (cmd->buttons & sdk::kInAttack) != 0) {
            last_attack_ms = GetTickCount64();
        }
        if (!misc.notifications) {
            last_local_health = local.health();
            last_local_life = local.life_state();
            return;
        }
        if (misc.notify_damage) {
            const int health = local.health();
            if (last_local_health >= 0 && health < last_local_health) {
                const int delta = last_local_health - health;
                if (delta > 0 && delta < 5000) {
                    add_note("Damage taken: -" + std::to_string(delta), colors::danger);
                }
            }
            last_local_health = health;
        }
        if (misc.notify_kills) {
            const unsigned char life = local.life_state();
            if (last_local_life == 0 && life != 0) {
                add_note("You died", colors::danger);
            }
            last_local_life = life;
        }
    }

    void update_spectators(sdk::ClientEntityList& list, int self_index) {
        const unsigned long long now = GetTickCount64();
        if (now - spectator_at < 400) {
            return;
        }
        spectator_at = now;
        const misc_page::state& misc = gui::features().misc;
        if (!misc.notifications || !misc.notify_spectators || self_index <= 0) {
            return;
        }
        std::vector<std::string> current;
        std::unordered_set<int> current_ids;
        for (const Candidate& c : candidates) {
            if (!c.player || c.index == self_index) {
                continue;
            }
            void* ptr = list.get_client_entity(c.index);
            if (ptr == nullptr) {
                continue;
            }
            const sdk::Entity entity(ptr);
            const int mode = entity.observer_mode();
            if ((mode == 4 || mode == 5) && entity.observer_target_index() == self_index) {
                const sdk::GmodLua::EspInfo info = sdk::GmodLua::instance().esp_info(c.index);
                const std::string name = !info.name.empty() ? info.name : ("player " + std::to_string(c.index));
                current.push_back(name);
                current_ids.insert(c.index);
                if (!spectator_ids.contains(c.index)) {
                    add_note("Spectated by " + name, colors::rgb(0xFFB86B));
                }
            }
        }
        spectator_ids = current_ids;
        std::lock_guard<std::mutex> lock(note_mutex);
        spectators = std::move(current);
    }

    void set_cvar_checked(const char* name, const char* value) {
        // ConVar::SetValue bypasses FCVAR_CHEAT/FCVAR_ARCHIVE command filtering.
        if (!sdk::cvar_set_string(name, value)) {
            const std::string command = std::string(name) + " " + value;
            sdk::engine_client_cmd(command.c_str());
        }
    }

    void apply_convars(const visuals_page::state& v) {
        // Fullbright.
        if (v.fullbright != fb_applied) {
            if (v.fullbright) {
                if (!fb_have_original) {
                    fb_have_original = sdk::cvar_get_string("mat_fullbright", fb_original);
                }
                set_cvar_checked("mat_fullbright", "1");
            } else {
                set_cvar_checked("mat_fullbright", fb_have_original ? fb_original.c_str() : "0");
            }
            fb_applied = v.fullbright;
        }

        // Default crosshair visibility.
        const bool want_hide = v.crosshair && v.hide_default_crosshair;
        if (want_hide != hide_xhair_applied) {
            if (want_hide) {
                if (!xhair_have_original) {
                    xhair_have_original = sdk::cvar_get_string("crosshair", xhair_original);
                }
                set_cvar_checked("crosshair", "0");
            } else {
                set_cvar_checked("crosshair", xhair_have_original ? xhair_original.c_str() : "1");
            }
            hide_xhair_applied = want_hide;
        }
    }

    void refresh_info() {
        const unsigned long long now = GetTickCount64();
        if (now - info_at < 750) {
            return;
        }
        info_at = now;

        const int idx = sdk::engine_local_player_index();
        if (idx > 0) {
            local_index = idx;
        }
        ping_ms.store(sdk::engine_ping_ms(), std::memory_order_relaxed);

        std::string new_nick;
        std::string new_server;
        if (local_index > 0) {
            const sdk::GmodLua::HudInfo lua = sdk::GmodLua::instance().hud_info(local_index);
            if (lua.valid) {
                new_nick = lua.nick;
                new_server = lua.server;
            }
            if (new_nick.empty()) {
                sdk::PlayerInfo info{};
                if (sdk::engine_get_player_info(local_index, info)) {
                    new_nick = info.name;
                }
            }
        }
        std::lock_guard<std::mutex> lock(info_mutex);
        if (!new_nick.empty()) {
            nick = new_nick;
        }
        if (!new_server.empty()) {
            server = new_server;
        }
    }

    void refresh_candidates(sdk::ClientEntityList& list) {
        const unsigned long long now = GetTickCount64();
        if (now - candidates_at < kCandidateRefreshMs) {
            return;
        }
        candidates_at = now;
        candidates.clear();
        const int highest = list.highest_entity_index();
        const int limit = std::min(highest, sdk::kMaxEntityIndex);
        for (int i = 1; i <= limit; ++i) {
            const char* raw = list.network_class_name(i);
            if (raw == nullptr) {
                continue;
            }
            const std::string cls = lowercase(raw);
            if (is_player_class(cls)) {
                candidates.push_back({i, true});
            } else if (cls.find("npc") != std::string::npos || cls.find("nextbot") != std::string::npos) {
                candidates.push_back({i, false});
            }
        }
    }

    void update_target_and_kills(sdk::ClientEntityList& list, const sdk::Entity& local,
                                 const sdk::CUserCmd* cmd, const visuals_page::state& v) {
        refresh_candidates(list);
        const unsigned long long now = GetTickCount64();

        // Track entity health changes for the kill effect and damage-dealt notes.
        for (const Candidate& c : candidates) {
            void* ptr = list.get_client_entity(c.index);
            if (ptr == nullptr) {
                continue;
            }
            const int health = sdk::Entity(ptr).health();
            auto it = last_health.find(c.index);
            if (it != last_health.end() && it->second > 0 && health < it->second) {
                const int delta = it->second - health;
                if (delta > 0 && delta < 5000 && now - last_attack_ms < 1500 &&
                    gui::features().misc.notifications && gui::features().misc.notify_damage) {
                    const sdk::GmodLua::EspInfo info = sdk::GmodLua::instance().esp_info(c.index);
                    const std::string name = !info.name.empty() ? info.name : ("entity " + std::to_string(c.index));
                    add_note("Dealt " + std::to_string(delta) + " to " + name, colors::rgb(0x7CE38B));
                }
                if (health <= 0) {
                    KillEvent ev;
                    ev.at = now;
                    ev.pos = sdk::Entity(ptr).render_origin();
                    if (kill_events.size() >= 16) {
                        kill_events.erase(kill_events.begin());
                    }
                    kill_events.push_back(ev);
                    if (now - last_attack_ms < 1200 && gui::features().misc.notify_kills) {
                        const sdk::GmodLua::EspInfo info = sdk::GmodLua::instance().esp_info(c.index);
                        const std::string name = !info.name.empty() ? info.name : ("entity " + std::to_string(c.index));
                        add_note("Killed " + name, colors::accent());
                    }
                }
            }
            last_health[c.index] = health;
        }
        while (!kill_events.empty() && now - kill_events.front().at > kKillEffectMs) {
            kill_events.erase(kill_events.begin());
        }

        if (!v.targethud) {
            std::lock_guard<std::mutex> lock(target_mutex);
            target = {};
            return;
        }

        TargetSnapshot best;
        if (cmd != nullptr) {
            const sdk::Vector eye = local.origin() + local.view_offset();
            const sdk::Vector forward = angle_forward(cmd->viewangles);
            const int local_team = local.team();
            float best_dist = 8192.0f;
            for (const Candidate& c : candidates) {
                void* ptr = list.get_client_entity(c.index);
                if (ptr == nullptr || ptr == local.raw()) {
                    continue;
                }
                const sdk::Entity entity(ptr);
                if (entity.life_state() != 0 || entity.health() <= 0) {
                    continue;
                }
                const sdk::GmodLua::EspInfo info = sdk::GmodLua::instance().esp_info(c.index);
                if (info.valid && info.dormant) {
                    continue;
                }
                if (local_team != 0 && local_team != 1001 && local_team != 1002 && entity.team() == local_team) {
                    continue;
                }
                sdk::Vector mins = entity.collision_mins();
                sdk::Vector maxs = entity.collision_maxs();
                if (!std::isfinite(mins.x) || !std::isfinite(maxs.x) ||
                    maxs.x <= mins.x || maxs.y <= mins.y || maxs.z <= mins.z ||
                    maxs.x - mins.x > 512.f || maxs.y - mins.y > 512.f || maxs.z - mins.z > 512.f) {
                    mins = sdk::Vector(-16.f, -16.f, 0.f);
                    maxs = sdk::Vector(16.f, 16.f, 72.f);
                }
                const sdk::Vector origin = entity.render_origin();
                // Ray-vs-AABB test relative to the entity origin.
                float hit = 0.0f;
                if (!ray_aabb(eye - origin, forward, mins, maxs, best_dist, hit)) {
                    continue;
                }
                if (hit >= best_dist) {
                    continue;
                }
                best_dist = hit;
                best.valid = true;
                best.health = entity.health();
                best.max_health = entity.max_health() > 0 ? entity.max_health() : 100;
                best.armor = info.valid ? info.armor : entity.armor();
                best.name = !info.name.empty() ? info.name : std::string("entity");
                best.weapon = info.weapon;
                const sdk::Vector center = origin + sdk::Vector(0.f, 0.f, (mins.z + maxs.z) * 0.5f);
                best.distance_m = (center - eye).length() * kMetersPerUnit;
            }
        }
        std::lock_guard<std::mutex> lock(target_mutex);
        target = std::move(best);
    }

    void update(void* local_player, sdk::CUserCmd* cmd) {
        const visuals_page::state& v = gui::features().visuals;
        apply_convars(v);
        refresh_info();

        const bool screenshot = sdk::engine_taking_screenshot();
        if (screenshot && !last_screenshot) {
            add_note("Screenshot attempt detected", colors::rgb(0xFF6B6B));
        }
        last_screenshot = screenshot;

        if (local_player == nullptr) {
            was_grounded = false;
            return;
        }

        const sdk::Entity local(local_player);
        update_local_notifications(local, cmd);

        // Jump detection for the jump circle.
        if (v.jumpcircle) {
            const bool grounded = local.on_ground();
            if (was_grounded && !grounded && cmd != nullptr && (cmd->buttons & sdk::kInJump) != 0) {
                jump_valid = true;
                jump_at = GetTickCount64();
                jump_pos = local.origin();
            }
            was_grounded = grounded;
        } else {
            was_grounded = false;
            jump_valid = false;
        }
    }

    void update_entities(void* local_player, sdk::CUserCmd* cmd) {
        if (local_player == nullptr) {
            return;
        }
        const visuals_page::state& v = gui::features().visuals;
        const misc_page::state& misc = gui::features().misc;
        const bool want_spectators = misc.notifications && misc.notify_spectators;
        const bool want_damage = misc.notifications && misc.notify_damage;
        if (!v.targethud && !v.killeffect && !want_spectators && !want_damage) {
            return;
        }
        sdk::ClientEntityList list(sdk::Context::instance().interfaces().entity_list);
        if (!list.valid()) {
            return;
        }
        refresh_candidates(list);
        if (want_spectators) {
            update_spectators(list, sdk::engine_local_player_index());
        }
        if (!v.targethud && !v.killeffect && !want_damage) {
            return;
        }
        const sdk::Entity local(local_player);
        if (local.health() <= 0 || local.life_state() != 0) {
            return;
        }
        update_target_and_kills(list, local, cmd, v);
    }

    // ---------- rendering ----------

    void draw_watermark(ImDrawList* dl, const ImVec2& display, const visuals_page::state& v) {
        if (!v.watermark) {
            return;
        }
        ImFont* font = fonts::caption();
        if (font == nullptr) {
            return;
        }

        std::string nick_copy;
        std::string server_copy;
        {
            std::lock_guard<std::mutex> lock(info_mutex);
            nick_copy = nick;
            server_copy = server;
        }
        if (server_copy.size() > 28) {
            server_copy.resize(27);
            server_copy += "...";
        }
        if (nick_copy.size() > 20) {
            nick_copy.resize(19);
            nick_copy += "...";
        }

        SYSTEMTIME st{};
        GetLocalTime(&st);
        const float fps = ImGui::GetIO().Framerate;
        const float ping = ping_ms.load(std::memory_order_relaxed);

        char parts[8][96];
        int count = 0;
        parts[count++][0] = '\0';
        std::snprintf(parts[0], sizeof(parts[0]), "sinewave");
        if (v.wm_fps) {
            std::snprintf(parts[count++], sizeof(parts[0]), "fps %d", (int)std::lround(fps));
        }
        if (v.wm_ping) {
            std::snprintf(parts[count++], sizeof(parts[0]), "%d ms", (int)std::lround(ping));
        }
        if (v.wm_server && !server_copy.empty()) {
            std::snprintf(parts[count++], sizeof(parts[0]), "%s", server_copy.c_str());
        }
        if (v.wm_nick && !nick_copy.empty()) {
            std::snprintf(parts[count++], sizeof(parts[0]), "%s", nick_copy.c_str());
        }
        if (v.wm_time) {
            std::snprintf(parts[count++], sizeof(parts[0]), "%02d:%02d", st.wHour, st.wMinute);
        }

        const float pad_x = 10.f;
        const float height = 26.f;
        const float gap = 12.f;
        float width = pad_x * 2.f + 8.f;
        for (int i = 0; i < count; ++i) {
            width += draw::measure(font, parts[i]).x;
            if (i + 1 < count) {
                width += gap;
            }
        }

        const ImVec2 base(14.f, 14.f);
        ImVec2 origin = base + watermark_offset;
        if (!gui::is_open()) {
            watermark_dragging = false;
        } else if (ImGui::GetIO().MousePos.x >= origin.x && ImGui::GetIO().MousePos.x <= origin.x + width &&
                   ImGui::GetIO().MousePos.y >= origin.y && ImGui::GetIO().MousePos.y <= origin.y + height) {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                watermark_dragging = true;
                drag_mouse = ImGui::GetIO().MousePos;
                drag_start = watermark_offset;
            }
        }
        if (watermark_dragging) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                watermark_offset = drag_start + (ImGui::GetIO().MousePos - drag_mouse);
                watermark_offset.x = std::clamp(watermark_offset.x, 4.f - base.x, display.x - width - 4.f - base.x);
                watermark_offset.y = std::clamp(watermark_offset.y, 4.f - base.y, display.y - height - 4.f - base.y);
            } else {
                watermark_dragging = false;
            }
        }
        origin = base + watermark_offset;

        dl->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), IM_COL32(12, 14, 18, 185), 6.f);
        dl->AddRect(origin, ImVec2(origin.x + width, origin.y + height), IM_COL32(255, 255, 255, 26), 6.f);
        dl->AddRectFilled(ImVec2(origin.x + 5.f, origin.y + 6.f), ImVec2(origin.x + 7.f, origin.y + height - 6.f),
                          colors::accent(0.95f), 1.f);

        float x = origin.x + pad_x + 6.f;
        const float text_y = origin.y + (height - draw::measure(font, "Ag").y) * 0.5f;
        for (int i = 0; i < count; ++i) {
            if (i > 0) {
                dl->AddCircleFilled(ImVec2(x - gap * 0.5f, origin.y + height * 0.5f), 1.5f,
                                    colors::with_alpha(colors::accent(), 0.75f), 8);
            }
            const ImU32 color = i == 0 ? colors::accent() : colors::rgb(0xFFFFFF, 0.88f);
            dl->AddText(font, font->LegacySize, ImVec2(x, text_y), color, parts[i]);
            x += draw::measure(font, parts[i]).x + gap;
        }
    }

    void draw_keystrokes(ImDrawList* dl, const ImVec2& display, const visuals_page::state& v) {
        if (!v.keystrokes) {
            return;
        }
        ImFont* font = fonts::body();
        if (font == nullptr) {
            return;
        }
        const float scale = std::clamp(v.ks_scale, 0.7f, 1.6f);
        const float box = 31.f * scale;
        const float gap = 5.f * scale;
        const float space_w = box * 3.f + gap * 2.f;
        const float total_w = space_w;
        const float total_h = box * 3.f + gap * 2.f + (v.ks_mouse ? box + gap : 0.f);

        const ImVec2 base(display.x - total_w - 18.f, display.y - total_h - 18.f);
        ImVec2 origin = base + keystrokes_offset;
        if (!gui::is_open()) {
            keystrokes_dragging = false;
        } else if (ImGui::GetIO().MousePos.x >= origin.x && ImGui::GetIO().MousePos.x <= origin.x + total_w &&
                   ImGui::GetIO().MousePos.y >= origin.y && ImGui::GetIO().MousePos.y <= origin.y + total_h) {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                keystrokes_dragging = true;
                drag_mouse = ImGui::GetIO().MousePos;
                drag_start = keystrokes_offset;
            }
        }
        if (keystrokes_dragging) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                keystrokes_offset = drag_start + (ImGui::GetIO().MousePos - drag_mouse);
                keystrokes_offset.x = std::clamp(keystrokes_offset.x, 4.f - base.x, display.x - total_w - 4.f - base.x);
                keystrokes_offset.y = std::clamp(keystrokes_offset.y, 4.f - base.y, display.y - total_h - 4.f - base.y);
            } else {
                keystrokes_dragging = false;
            }
        }
        origin = base + keystrokes_offset;

        auto key_box = [&](ImVec2 pos, ImVec2 size, int vk, const char* label) {
            const bool active = key_down(vk);
            const ImU32 bg = active ? colors::accent(0.92f) : IM_COL32(12, 14, 18, 165);
            const ImU32 fg = active ? colors::rgb(0x1B1C20) : colors::rgb(0xFFFFFF, 0.9f);
            dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), bg, 4.f);
            dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y),
                        active ? colors::accent() : IM_COL32(255, 255, 255, 36), 4.f);
            const ImVec2 ts = draw::measure(font, label);
            dl->AddText(font, font->LegacySize,
                        ImVec2(pos.x + (size.x - ts.x) * 0.5f, pos.y + (size.y - ts.y) * 0.5f), fg, label);
        };

        // W centred above A S D.
        key_box(ImVec2(origin.x + box + gap, origin.y), ImVec2(box, box), 'W', "W");
        const float row2 = origin.y + box + gap;
        key_box(ImVec2(origin.x, row2), ImVec2(box, box), 'A', "A");
        key_box(ImVec2(origin.x + box + gap, row2), ImVec2(box, box), 'S', "S");
        key_box(ImVec2(origin.x + (box + gap) * 2.f, row2), ImVec2(box, box), 'D', "D");
        const float row3 = row2 + box + gap;
        key_box(ImVec2(origin.x, row3), ImVec2(space_w, box), VK_SPACE, "SPACE");
        if (v.ks_mouse) {
            const float row4 = row3 + box + gap;
            const float half = (space_w - gap) * 0.5f;
            key_box(ImVec2(origin.x, row4), ImVec2(half, box), VK_LBUTTON, "LMB");
            key_box(ImVec2(origin.x + half + gap, row4), ImVec2(half, box), VK_RBUTTON, "RMB");
        }
    }

    void draw_crosshair(ImDrawList* dl, const ImVec2& display, const visuals_page::state& v) {
        if (!v.crosshair) {
            return;
        }
        const ImVec2 c = ImFloor(display * 0.5f);
        const float size = std::clamp(v.crosshair_size, 2.f, 30.f);
        const float gap = std::clamp(v.crosshair_gap, 0.f, 20.f);
        const float th = std::clamp(v.crosshair_thickness, 1.f, 5.f);
        const ImU32 color = v.crosshair_color;
        const ImU32 outline = IM_COL32(0, 0, 0, 210);

        auto line = [&](ImVec2 a, ImVec2 b) {
            if (v.crosshair_outline) {
                dl->AddLine(a, b, outline, th + 2.f);
            }
            dl->AddLine(a, b, color, th);
        };

        if (v.crosshair_style == 0 || v.crosshair_style == 3) {
            line(ImVec2(c.x - gap - size, c.y), ImVec2(c.x - gap, c.y));
            line(ImVec2(c.x + gap, c.y), ImVec2(c.x + gap + size, c.y));
            line(ImVec2(c.x, c.y - gap - size), ImVec2(c.x, c.y - gap));
            line(ImVec2(c.x, c.y + gap), ImVec2(c.x, c.y + gap + size));
        }
        if (v.crosshair_style == 2) {
            if (v.crosshair_outline) {
                dl->AddCircle(c, size, outline, 48, th + 2.f);
            }
            dl->AddCircle(c, size, color, 48, th);
        }
        if (v.crosshair_style == 1 || v.crosshair_style == 3) {
            const float r = std::max(1.f, th * 0.5f);
            if (v.crosshair_outline) {
                dl->AddCircleFilled(c, r + 1.f, outline, 12);
            }
            dl->AddCircleFilled(c, r, color, 12);
        }
    }

    void draw_jumpcircle(ImDrawList* dl, const ImVec2& display, const visuals_page::state& v) {
        if (!v.jumpcircle || !jump_valid) {
            return;
        }
        const unsigned long long now = GetTickCount64();
        if (now < jump_at || now - jump_at >= kJumpEffectMs) {
            jump_valid = false;
            return;
        }
        const float t = static_cast<float>(now - jump_at) / static_cast<float>(kJumpEffectMs);
        const float alpha = 1.f - t;
        const float* matrix = sdk::Context::instance().world_to_screen_matrix();
        ImVec2 center;
        float radius = 26.f;
        if (matrix != nullptr && world_to_screen(matrix, jump_pos, display.x, display.y, center)) {
            ImVec2 edge;
            if (world_to_screen(matrix, jump_pos + sdk::Vector(32.f, 0.f, 0.f), display.x, display.y, edge)) {
                radius = std::max(10.f, std::fabs(edge.x - center.x));
            }
        } else {
            center = ImVec2(display.x * 0.5f, display.y * 0.72f);
        }
        const ImU32 col = colors::with_alpha(v.jumpcircle_color, 0.85f * alpha);
        for (int i = 0; i < 2; ++i) {
            const float r = radius * (0.55f + 0.65f * t + (float)i * 0.28f);
            dl->AddCircle(center, r, colors::with_alpha(col, alpha * (i == 0 ? 1.f : 0.45f)), 40, 2.f);
        }
    }

    void draw_killeffects(ImDrawList* dl, const ImVec2& display, const visuals_page::state& v) {
        if (!v.killeffect || kill_events.empty()) {
            return;
        }
        const float* matrix = sdk::Context::instance().world_to_screen_matrix();
        const unsigned long long now = GetTickCount64();
        for (const KillEvent& ev : kill_events) {
            if (now < ev.at || now - ev.at >= kKillEffectMs) {
                continue;
            }
            const float t = static_cast<float>(now - ev.at) / static_cast<float>(kKillEffectMs);
            ImVec2 pos(display.x * 0.5f, display.y * 0.5f);
            if (matrix != nullptr) {
                const bool ok = world_to_screen(matrix, ev.pos + sdk::Vector(0.f, 0.f, 36.f), display.x, display.y, pos);
                if (!ok) {
                    continue;
                }
            }
            const float alpha = 1.f - t;
            const float r = 12.f + 42.f * t;
            const ImU32 col = colors::with_alpha(colors::accent(), alpha);
            dl->AddCircle(pos, r, col, 32, 2.5f);
            dl->AddCircle(pos, r * 0.62f, colors::with_alpha(col, alpha * 0.7f), 32, 1.5f);
            ImFont* font = fonts::strong();
            if (font != nullptr) {
                const char* text = "KILL";
                const ImVec2 ts = draw::measure(font, text);
                draw_outlined_text(dl, font, ImFloor(ImVec2(pos.x - ts.x * 0.5f, pos.y - r - ts.y - 6.f)),
                                   colors::with_alpha(colors::rgb(0xFFFFFF), alpha), text, true);
            }
        }
    }

    void draw_targethud(ImDrawList* dl, const ImVec2& display, const visuals_page::state& v) {
        if (!v.targethud) {
            return;
        }
        TargetSnapshot snap;
        {
            std::lock_guard<std::mutex> lock(target_mutex);
            snap = target;
        }
        if (!snap.valid) {
            return;
        }
        ImFont* font = fonts::body();
        ImFont* small = fonts::caption();
        if (font == nullptr || small == nullptr) {
            return;
        }
        const float width = 210.f;
        const float height = 70.f;
        const ImVec2 pos(display.x * 0.5f + 120.f, display.y * 0.5f - 35.f);
        dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), IM_COL32(12, 14, 18, 190), 8.f);
        dl->AddRect(pos, ImVec2(pos.x + width, pos.y + height), colors::with_alpha(colors::accent(), 0.55f), 8.f, 0, 1.f);

        draw_outlined_text(dl, font, ImVec2(pos.x + 10.f, pos.y + 7.f), colors::rgb(0xFFFFFF), snap.name.c_str(), false);
        char info[64];
        if (v.thud_dist) {
            std::snprintf(info, sizeof(info), "%.0f m", snap.distance_m);
            const ImVec2 ts = draw::measure(small, info);
            dl->AddText(small, small->LegacySize, ImVec2(pos.x + width - ts.x - 10.f, pos.y + 10.f),
                        colors::text_muted, info);
        }

        const float max_hp = snap.max_health > 0 ? (float)snap.max_health : 100.f;
        const float hp_frac = std::clamp((float)snap.health / max_hp, 0.f, 1.f);
        const ImU32 hp_col = esp_page::health_fraction_color(hp_frac);
        const float bar_x = pos.x + 10.f;
        const float bar_w = width - 20.f;
        const float bar_y = pos.y + 34.f;
        dl->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + bar_w, bar_y + 7.f), IM_COL32(0, 0, 0, 160), 2.f);
        dl->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + bar_w * hp_frac, bar_y + 7.f), hp_col, 2.f);
        char hp_text[32];
        std::snprintf(hp_text, sizeof(hp_text), "%d HP", snap.health);
        dl->AddText(small, small->LegacySize, ImVec2(bar_x, bar_y + 10.f), colors::rgb(0xFFFFFF), hp_text);

        if (v.thud_armor && snap.armor > 0) {
            const float ap_frac = std::clamp((float)snap.armor / 100.f, 0.f, 1.f);
            const float ap_y = bar_y + 26.f;
            dl->AddRectFilled(ImVec2(bar_x, ap_y), ImVec2(bar_x + bar_w, ap_y + 5.f), IM_COL32(0, 0, 0, 160), 2.f);
            dl->AddRectFilled(ImVec2(bar_x, ap_y), ImVec2(bar_x + bar_w * ap_frac, ap_y + 5.f),
                              colors::rgb(0x4DA6FF), 2.f);
            char ap_text[32];
            std::snprintf(ap_text, sizeof(ap_text), "%d AP", snap.armor);
            const ImVec2 ts = draw::measure(small, ap_text);
            dl->AddText(small, small->LegacySize, ImVec2(pos.x + width - ts.x - 10.f, bar_y + 10.f),
                        colors::rgb(0x4DA6FF), ap_text);
        }
        if (!snap.weapon.empty()) {
            dl->AddText(small, small->LegacySize, ImVec2(bar_x, pos.y + height - 14.f),
                        colors::text_muted, snap.weapon.c_str());
        }
    }

    void draw_centered_pill(ImDrawList* dl, ImFont* font, const ImVec2& display, float y,
                            const std::string& text, ImU32 color, float alpha) {
        if (text.empty() || alpha <= 0.01f) {
            return;
        }
        const ImVec2 size = draw::measure(font, text.c_str());
        const float w = size.x + 20.f;
        const float h = 24.f;
        const ImVec2 min(display.x * 0.5f - w * 0.5f, y);
        const ImVec2 max(min.x + w, min.y + h);
        dl->AddRectFilled(min, max, IM_COL32(12, 14, 18, (int)(170.f * alpha)), 6.f);
        dl->AddRect(min, max, colors::with_alpha(color, 0.35f * alpha), 6.f);
        dl->AddText(font, font->LegacySize, ImVec2(min.x + 10.f, min.y + (h - size.y) * 0.5f),
                    colors::with_alpha(color, alpha), text.c_str());
    }

    void draw_notifications(ImDrawList* dl, const ImVec2& display) {
        const misc_page::state& misc = gui::features().misc;
        if (!misc.notifications) {
            return;
        }
        ImFont* font = fonts::body();
        if (font == nullptr) {
            return;
        }
        const unsigned long long now = GetTickCount64();
        std::vector<Note> copy;
        std::vector<std::string> specs;
        {
            std::lock_guard<std::mutex> lock(note_mutex);
            while (!notes.empty() && now - notes.front().at > 4500) {
                notes.erase(notes.begin());
            }
            copy = notes;
            specs = spectators;
        }

        float y = 78.f;
        if (!specs.empty()) {
            std::string text = "SPECTATED BY: ";
            for (size_t i = 0; i < specs.size(); ++i) {
                if (i > 0) text += ", ";
                text += specs[i];
            }
            draw_centered_pill(dl, font, display, y, text, colors::rgb(0xFFB86B), 1.f);
            y += 28.f;
        }

        const size_t first = copy.size() > 5 ? copy.size() - 5 : 0;
        for (size_t i = first; i < copy.size(); ++i) {
            const Note& note = copy[i];
            const unsigned long long age = now >= note.at ? now - note.at : 0;
            const float alpha = age > 3500 ? std::max(0.f, 1.f - (float)(age - 3500) / 1000.f) : 1.f;
            draw_centered_pill(dl, font, display, y, note.text, note.color, alpha);
            y += 28.f;
        }
    }

    void render() {
        const visuals_page::state& v = gui::features().visuals;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        if (dl == nullptr || display.x <= 1.f || display.y <= 1.f) {
            return;
        }
        draw_jumpcircle(dl, display, v);
        draw_killeffects(dl, display, v);
        draw_targethud(dl, display, v);
        draw_keystrokes(dl, display, v);
        draw_crosshair(dl, display, v);
        draw_watermark(dl, display, v);
        Minimap::instance().render();
        binds::render_hud(dl, display);
        draw_notifications(dl, display);
    }
};

HudImpl& hud_impl() {
    static HudImpl impl;
    return impl;
}

Hud& Hud::instance() {
    static Hud hud;
    return hud;
}

void Hud::update(void* local_player, sdk::CUserCmd* cmd) {
    HudImpl& impl = hud_impl();
    impl.update(local_player, cmd);
    if (local_player != nullptr) {
        impl.update_entities(local_player, cmd);
    }
}

void Hud::render() {
    hud_impl().render();
}

void Hud::shutdown() {
}

} // namespace sinewave::features
