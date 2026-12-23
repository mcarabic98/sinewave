#include "features/aimbot.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "sdk/context.hpp"
#include "sdk/cvar.hpp"
#include "sdk/engine.hpp"
#include "sdk/entity.hpp"
#include "sdk/entity_list.hpp"
#include "sdk/gmod_lua.hpp"
#include "sdk/trace.hpp"
#include "sdk/usercmd.hpp"

#include <windows.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace sinewave::features {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kMetersPerUnit = 0.0254f;
constexpr unsigned long long kCandidateRefreshMs = 300;
constexpr unsigned long long kWeaponRefreshMs = 750;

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

bool meaningful_team(int team) {
    return team != 0 && team != 1001 && team != 1002;
}

float normalize_angle(float angle) {
    while (angle > 180.f) {
        angle -= 360.f;
    }
    while (angle < -180.f) {
        angle += 360.f;
    }
    return angle;
}

sdk::QAngle normalize_angles(sdk::QAngle angles) {
    angles.pitch = std::clamp(normalize_angle(angles.pitch), -89.f, 89.f);
    angles.yaw = normalize_angle(angles.yaw);
    angles.roll = normalize_angle(angles.roll);
    return angles;
}

// RijiN-style movement rebase: a silent-aim view-angle change must not change
// the world direction the player is moving. Rotate the local move vector by
// the yaw delta and rebuild the movement buttons to match.
void rebase_movement(sdk::CUserCmd* cmd, const sdk::QAngle& original_view) {
    if (cmd == nullptr) {
        return;
    }
    const float delta_deg = normalize_angle(cmd->viewangles.yaw - original_view.yaw);
    if (std::fabs(delta_deg) < 1e-4f) {
        return;
    }
    const float fm = cmd->forwardmove;
    const float sm = cmd->sidemove;
    const float len = std::sqrt(fm * fm + sm * sm);
    if (len < 1e-4f) {
        return;
    }
    const float rad = delta_deg * kPi / 180.f;
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    float nfm = fm * c - sm * s;
    float nsm = fm * s + sm * c;
    const float nlen = std::sqrt(nfm * nfm + nsm * nsm);
    if (nlen > 1e-5f) {
        const float scale = len / nlen;
        nfm *= scale;
        nsm *= scale;
    }
    cmd->forwardmove = std::clamp(nfm, -10000.f, 10000.f);
    cmd->sidemove = std::clamp(nsm, -10000.f, 10000.f);

    cmd->buttons &= ~(sdk::kInForward | sdk::kInBack | sdk::kInMoveLeft | sdk::kInMoveRight);
    if (cmd->forwardmove > 0.f) {
        cmd->buttons |= sdk::kInForward;
    } else if (cmd->forwardmove < 0.f) {
        cmd->buttons |= sdk::kInBack;
    }
    if (cmd->sidemove > 0.f) {
        cmd->buttons |= sdk::kInMoveRight;
    } else if (cmd->sidemove < 0.f) {
        cmd->buttons |= sdk::kInMoveLeft;
    }
}

void angle_basis(const sdk::QAngle& angles, sdk::Vector& forward, sdk::Vector& right, sdk::Vector& up) {
    const float pitch = angles.pitch * kPi / 180.f;
    const float yaw = angles.yaw * kPi / 180.f;
    const float sp = std::sin(pitch);
    const float cp = std::cos(pitch);
    const float sy = std::sin(yaw);
    const float cy = std::cos(yaw);
    forward = sdk::Vector(cp * cy, cp * sy, -sp);
    right = sdk::Vector(sy, -cy, 0.f);
    up = sdk::Vector(sp * cy, sp * sy, cp);
}

sdk::QAngle vector_angles(const sdk::Vector& dir) {
    sdk::QAngle angles;
    const float horizontal = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    if (horizontal > 1e-5f) {
        angles.yaw = std::atan2(dir.y, dir.x) * 180.f / kPi;
        angles.pitch = std::atan2(-dir.z, horizontal) * 180.f / kPi;
    } else {
        angles.yaw = 0.f;
        angles.pitch = dir.z >= 0.f ? -89.f : 89.f;
    }
    angles.roll = 0.f;
    return angles;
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

bool valid_bounds(const sdk::Vector& mins, const sdk::Vector& maxs) {
    if (!std::isfinite(mins.x) || !std::isfinite(mins.y) || !std::isfinite(mins.z) ||
        !std::isfinite(maxs.x) || !std::isfinite(maxs.y) || !std::isfinite(maxs.z)) {
        return false;
    }
    if (maxs.x <= mins.x || maxs.y <= mins.y || maxs.z <= mins.z) {
        return false;
    }
    return maxs.x - mins.x <= 512.f && maxs.y - mins.y <= 512.f && maxs.z - mins.z <= 512.f;
}

bool visible_between(const sdk::Vector& eye, const sdk::Vector& target, void* target_entity, void* local_player) {
    const sdk::TraceResult tr = sdk::trace_ray(eye, target, sdk::kMaskShot, local_player);
    return tr.fraction >= 0.97f || tr.hit_entity == target_entity;
}

int imgui_key_to_vk(ImGuiKey key) {
    switch (key) {
    case ImGuiKey_MouseLeft:   return VK_LBUTTON;
    case ImGuiKey_MouseRight:  return VK_RBUTTON;
    case ImGuiKey_MouseMiddle: return VK_MBUTTON;
    case ImGuiKey_MouseX1:     return VK_XBUTTON1;
    case ImGuiKey_MouseX2:     return VK_XBUTTON2;
    case ImGuiKey_LeftShift:   return VK_LSHIFT;
    case ImGuiKey_RightShift:  return VK_RSHIFT;
    case ImGuiKey_LeftCtrl:    return VK_LCONTROL;
    case ImGuiKey_RightCtrl:   return VK_RCONTROL;
    case ImGuiKey_LeftAlt:     return VK_LMENU;
    case ImGuiKey_RightAlt:    return VK_RMENU;
    case ImGuiKey_Space:       return VK_SPACE;
    case ImGuiKey_Tab:         return VK_TAB;
    case ImGuiKey_Enter:       return VK_RETURN;
    case ImGuiKey_Escape:      return VK_ESCAPE;
    case ImGuiKey_Backspace:   return VK_BACK;
    case ImGuiKey_Insert:      return VK_INSERT;
    case ImGuiKey_Delete:      return VK_DELETE;
    case ImGuiKey_Home:        return VK_HOME;
    case ImGuiKey_End:         return VK_END;
    case ImGuiKey_PageUp:      return VK_PRIOR;
    case ImGuiKey_PageDown:    return VK_NEXT;
    case ImGuiKey_CapsLock:    return VK_CAPITAL;
    default:
        break;
    }
    if (key >= ImGuiKey_A && key <= ImGuiKey_Z) {
        return 'A' + (key - ImGuiKey_A);
    }
    if (key >= ImGuiKey_0 && key <= ImGuiKey_9) {
        return '0' + (key - ImGuiKey_0);
    }
    if (key >= ImGuiKey_F1 && key <= ImGuiKey_F12) {
        return VK_F1 + (key - ImGuiKey_F1);
    }
    return 0;
}

bool key_down(int vk) {
    return vk != 0 && (GetAsyncKeyState(vk) & 0x8000) != 0;
}

// vstdlib random functions used by the engine for shared random spread.
using RandomSeedFn = void(__cdecl*)(int);
using RandomFloatFn = float(__cdecl*)(float, float);
RandomSeedFn g_random_seed = nullptr;
RandomFloatFn g_random_float = nullptr;
bool g_random_checked = false;

void ensure_random_functions() {
    if (g_random_checked) {
        return;
    }
    g_random_checked = true;
    HMODULE vstdlib = GetModuleHandleW(L"vstdlib.dll");
    if (vstdlib == nullptr) {
        return;
    }
    g_random_seed = reinterpret_cast<RandomSeedFn>(
        reinterpret_cast<void*>(GetProcAddress(vstdlib, "RandomSeed")));
    g_random_float = reinterpret_cast<RandomFloatFn>(
        reinterpret_cast<void*>(GetProcAddress(vstdlib, "RandomFloat")));
}

struct Candidate {
    int index = 0;
    bool player = false;
};

struct HistRecord {
    int tick_count = 0;
    float sim_time = 0.f;
    unsigned long long wall_ms = 0;
    sdk::Vector origin{};
    sdk::Vector velocity{};
    sdk::Vector mins{};
    sdk::Vector maxs{};
    sdk::Vector rotation{};
};

struct Choice {
    bool valid = false;
    bool player = false;
    int index = 0;
    void* entity = nullptr;
    sdk::Vector pos{};
    sdk::Vector velocity{};
    int health = 100;
    float distance_m = 0.f;
    bool has_record = false;
    float record_sim_time = 0.f;
    float simulation_time = 0.f;
    int record_tick_count = 0;
};

struct ProjectileProfile {
    bool active = false;
    float speed = 0.f;
    float gravity = 0.f;
};

ProjectileProfile projectile_profile(const std::string& class_name, const std::string& round) {
    const std::string text = lowercase(class_name + " " + round);
    if (text.find("crossbow") != std::string::npos) {
        return { true, 3500.f, 30.f };
    }
    if (text.find("weapon_rpg") != std::string::npos) {
        return { true, 1500.f, 0.f };
    }
    if (text.find("m9k_rpg7") != std::string::npos || text.find("gdcwa_rpg") != std::string::npos) {
        return { true, 6037.f, 483.f };
    }
    if (text.find("m9k_m202") != std::string::npos) {
        return { true, 6037.f, 483.f };
    }
    if (text.find("m9k_davy") != std::string::npos) {
        return { true, 6037.f, 483.f };
    }
    if (text.find("m9k_m79") != std::string::npos) {
        return { true, 3937.f, 483.f };
    }
    if (text.find("m9k_ex41") != std::string::npos) {
        return { true, 4200.f, 483.f };
    }
    if (text.find("m9k_matador") != std::string::npos) {
        return { true, 13125.f, 483.f };
    }
    if (text.find("m9k_milkor") != std::string::npos) {
        return { true, 3937.f, 152.f };
    }
    if (text.find("harpoon") != std::string::npos) {
        return { true, 2000.f, 600.f };
    }
    return {};
}

std::vector<sdk::Vector> make_hitbox_points(const sdk::Vector& origin, const sdk::Vector& mins,
                                            const sdk::Vector& maxs, const sdk::Vector& rotation,
                                            const aimbot_page::state& s) {
    std::vector<sdk::Vector> points;
    const float az = mins.z;
    const float bz = maxs.z;
    const float range = bz - az;
    const float yaw = rotation.y * kPi / 180.f;
    const float cy = std::cos(yaw);
    const float sy = std::sin(yaw);
    const float half = std::max(maxs.x - mins.x, maxs.y - mins.y) * 0.5f;

    const sdk::Vector up_axis(0.f, 0.f, 1.f);
    auto add = [&](float z_frac) {
        points.push_back(origin + up_axis * (az + range * z_frac));
    };
    if (s.hitboxes[0]) {
        add(0.90f);
    }
    if (s.hitboxes[1]) {
        add(0.62f);
    }
    if (s.hitboxes[2]) {
        const sdk::Vector center = origin + up_axis * (az + range * 0.55f);
        const sdk::Vector side(-sy, cy, 0.f);
        points.push_back(center + side * (half * 0.55f));
        points.push_back(center - side * (half * 0.55f));
    }
    if (s.hitboxes[3]) {
        add(0.25f);
    }
    if (points.empty()) {
        add(0.62f);
    }
    return points;
}

float compute_lerp() {
    const float interp = std::clamp(sdk::cvar_get_float("cl_interp", 0.1f), 0.f, 1.f);
    const float ratio = std::clamp(sdk::cvar_get_float("cl_interp_ratio", 2.f), 1.f, 10.f);
    const float updaterate = std::clamp(sdk::cvar_get_float("cl_updaterate", 66.f), 1.f, 200.f);
    const float lerp = std::min(ratio / updaterate, 1.f);
    return std::max(interp, lerp);
}

sdk::Vector solve_projectile_direction(const sdk::Vector& eye, const sdk::Vector& target_pos,
                                       const sdk::Vector& target_vel, const ProjectileProfile& profile) {
    if (!profile.active || profile.speed <= 1.f) {
        return {};
    }
    const float g = profile.gravity;
    const float v = profile.speed;
    const float v2 = v * v;
    sdk::Vector predicted = target_pos;
    float t = (target_pos - eye).length() / v;
    float theta = 0.f;

    for (int iteration = 0; iteration < 5; ++iteration) {
        predicted = target_pos + target_vel * t;
        const sdk::Vector diff = predicted - eye;
        const float h = std::sqrt(diff.x * diff.x + diff.y * diff.y);
        const float dz = diff.z;
        if (h < 1.f) {
            theta = dz >= 0.f ? (kPi * 0.5f) : (-kPi * 0.5f);
            break;
        }
        if (g <= 0.001f) {
            theta = std::atan2(dz, h);
            t = std::sqrt(h * h + dz * dz) / v;
            continue;
        }
        const float disc = v2 * v2 - g * (g * h * h + 2.f * dz * v2);
        if (disc < 0.f) {
            theta = std::atan2(dz, h);
            t = std::sqrt(h * h + dz * dz) / v;
            continue;
        }
        const float tan_theta = (v2 - std::sqrt(disc)) / (g * h);
        theta = std::atan(tan_theta);
        const float cos_t = std::max(0.1f, std::cos(theta));
        t = h / (v * cos_t);
    }

    const sdk::Vector diff = predicted - eye;
    const float h = std::sqrt(diff.x * diff.x + diff.y * diff.y);
    if (h < 1e-3f) {
        return sdk::Vector(0.f, 0.f, diff.z >= 0.f ? 1.f : -1.f);
    }
    return sdk::Vector(diff.x / h * std::cos(theta), diff.y / h * std::cos(theta), std::sin(theta));
}

} // namespace

struct AimbotImpl {
    std::vector<Candidate> candidates;
    unsigned long long candidates_at = 0;
    int last_players = -1;
    int last_npcs = -1;

    uint32_t weapon_handle = 0;
    unsigned long long weapon_at = 0;
    sdk::GmodLua::WeaponInfo weapon;

    bool key_prev_down = false;
    bool key_toggled = false;

    // Curve smoothing state.
    int smooth_target = -1;
    unsigned long long smooth_start = 0;
    float smooth_duration = 80.f;
    sdk::QAngle smooth_from{};
    float smooth_side = 1.f;

    // Backtrack history per entity index.
    std::unordered_map<int, std::deque<HistRecord>> history;

    // Silent aim output for the current tick.
    bool silent_frame = false;
    sdk::QAngle silent_camera{};

    int last_target = 0;
    bool logged_seed = false;
    bool logged_silent = false;

    void reset_smooth() {
        smooth_target = -1;
        smooth_start = 0;
    }

    void reset() {
        reset_smooth();
        silent_frame = false;
        candidates_at = 0;
        weapon_handle = 0;
        history.clear();
        last_target = 0;
    }

    bool key_active(const aimbot_page::state& s, bool& toggled) {
        const int vk = imgui_key_to_vk(s.key);
        const bool down = key_down(vk);
        const bool rising = down && !key_prev_down;
        key_prev_down = down;
        if (s.key_mode == bind_mode::always) {
            return true;
        }
        if (s.key_mode == bind_mode::toggle) {
            if (rising) {
                toggled = !toggled;
            }
            return toggled;
        }
        return down;
    }

    void refresh_candidates(sdk::ClientEntityList& list) {
        candidates.clear();
        const int highest = list.highest_entity_index();
        const int limit = std::min(highest, sdk::kMaxEntityIndex);
        int players = 0;
        int npcs = 0;
        for (int i = 1; i <= limit; ++i) {
            const char* raw = list.network_class_name(i);
            if (raw == nullptr) {
                continue;
            }
            const std::string cls = lowercase(raw);
            if (is_player_class(cls)) {
                candidates.push_back({ i, true });
                ++players;
            } else if (cls.find("npc") != std::string::npos || cls.find("nextbot") != std::string::npos) {
                candidates.push_back({ i, false });
                ++npcs;
            }
        }
        if (players != last_players || npcs != last_npcs) {
            last_players = players;
            last_npcs = npcs;
            log::debug("aimbot: candidates players={} npcs={} (highest={})", players, npcs, highest);
        }
    }

    void refresh_weapon(sdk::ClientEntityList& list, const sdk::Entity& local, unsigned long long now) {
        const uint32_t handle = local.active_weapon_handle();
        if (handle == weapon_handle && now - weapon_at < kWeaponRefreshMs) {
            return;
        }
        weapon_handle = handle;
        weapon_at = now;
        const int local_index = sdk::engine_local_player_index() > 0 ? sdk::engine_local_player_index() : 1;
        weapon = sdk::GmodLua::instance().active_weapon_info(local_index);
        if (weapon.class_name.empty() && handle != 0) {
            const int wi = static_cast<int>(handle & 0x3FFFu);
            const char* raw = list.network_class_name(wi);
            if (raw != nullptr) {
                weapon.class_name = raw;
            }
        }
    }

    bool weapon_can_fire(sdk::ClientEntityList& list, uint32_t handle) {
        // No active weapon (empty hands/tool) means there is no shot to
        // silently redirect. RijiN also skips melee/harmless weapons.
        if (handle == 0) {
            return false;
        }
        const int index = static_cast<int>(handle & 0x3FFFu);
        void* ptr = list.get_client_entity(index);
        if (ptr == nullptr) {
            return true;
        }
        const sdk::Entity weapon_entity(ptr);
        const float next = weapon_entity.next_primary_attack();
        if (next <= 0.0f) {
            return true;
        }
        const sdk::CGlobalVars* globals = sdk::Context::instance().interfaces().globals;
        if (globals == nullptr) {
            return true;
        }
        return globals->curtime + 0.001f >= next;
    }

    void update_history(sdk::ClientEntityList& list, sdk::CUserCmd* cmd,
                        unsigned long long now, const aimbot_page::state& s) {
        const unsigned long long window = static_cast<unsigned long long>(std::max(20.f, s.backtrack_ms));
        for (const Candidate& c : candidates) {
            if (!c.player) {
                continue;
            }
            void* ptr = list.get_client_entity(c.index);
            if (ptr == nullptr) {
                continue;
            }
            const sdk::Entity entity(ptr);
            if (entity.health() <= 0 || entity.life_state() != 0) {
                continue;
            }
            HistRecord record;
            record.tick_count = cmd != nullptr ? cmd->tick_count : 0;
            record.sim_time = entity.simulation_time();
            record.wall_ms = now;
            record.origin = entity.render_origin();
            record.velocity = entity.velocity();
            record.mins = entity.collision_mins();
            record.maxs = entity.collision_maxs();
            record.rotation = entity.rotation();

            std::deque<HistRecord>& q = history[c.index];
            const bool changed = q.empty() ||
                                 q.back().tick_count != record.tick_count ||
                                 (q.back().origin - record.origin).length_sqr() > 0.01f;
            if (changed) {
                q.push_back(record);
            }
            while (!q.empty() && now - q.front().wall_ms > window) {
                q.pop_front();
            }
            while (q.size() > 32) {
                q.pop_front();
            }
        }
    }

    void apply_smooth(sdk::CUserCmd* cmd, int target_index, const sdk::QAngle& desired,
                      const aimbot_page::state& s, unsigned long long now) {
        if (s.smoothing <= 1.01f) {
            cmd->viewangles = desired;
            reset_smooth();
            return;
        }
        if (smooth_target != target_index) {
            smooth_target = target_index;
            smooth_start = now;
            smooth_from = cmd->viewangles;
            smooth_duration = std::clamp(s.smoothing * 12.f, 20.f, 300.f);
            const float dyaw = normalize_angle(desired.yaw - smooth_from.yaw);
            smooth_side = dyaw >= 0.f ? 1.f : -1.f;
        }
        const float t = std::clamp(static_cast<float>(now - smooth_start) / smooth_duration, 0.f, 1.f);
        const float eased = 1.f - std::pow(1.f - t, 3.f);
        sdk::QAngle angle = smooth_from;
        angle.pitch += (desired.pitch - smooth_from.pitch) * eased;
        angle.yaw += normalize_angle(desired.yaw - smooth_from.yaw) * eased;
        angle.roll += normalize_angle(desired.roll - smooth_from.roll) * eased;
        if (s.humanize && t < 1.f) {
            const float bend = std::sin(t * kPi) * s.humanize_curve * smooth_side;
            angle.yaw += bend;
            angle.pitch += bend * 0.35f;
        }
        cmd->viewangles = normalize_angles(angle);
    }

    void apply_nospread(sdk::CUserCmd* cmd) {
        const std::string cls = lowercase(weapon.class_name);
        if (cls.empty()) {
            return;
        }
        if (!weapon.round.empty()) {
            return;
        }
        if (cls.find("crossbow") != std::string::npos || cls.find("rpg") != std::string::npos ||
            cls.find("frag") != std::string::npos || cls.find("grenade") != std::string::npos ||
            cls.find("harpoon") != std::string::npos) {
            return;
        }
        float cone = 0.f;
        if (cls.rfind("m9k_", 0) == 0) {
            cone = ((cmd->buttons & sdk::kInAttack2) != 0 && weapon.iron_accuracy > 0.f)
                       ? weapon.iron_accuracy
                       : weapon.spread;
        } else if (cls.find("weapon_ar2") != std::string::npos) {
            cone = 0.02618f;
        } else if (cls.find("weapon_smg1") != std::string::npos) {
            cone = 0.04362f;
        } else if (cls.find("weapon_shotgun") != std::string::npos) {
            cone = 0.08716f;
        } else if (cls.find("weapon_pistol") != std::string::npos) {
            cone = 0.04362f;
        } else if (cls.find("weapon_357") != std::string::npos) {
            cone = 0.f;
        }
        if (cone <= 1e-5f) {
            return;
        }
        ensure_random_functions();
        if (g_random_seed == nullptr || g_random_float == nullptr) {
            return;
        }
        int seed = cmd->random_seed;
        if (seed == 0) {
            seed = (cmd->command_number * 1103515245 + 12345) & 0xFF;
            cmd->random_seed = seed;
        }
        if (!logged_seed) {
            logged_seed = true;
            log::info("aimbot: nospread seed={} cmd={} cone={:.5f}", seed, cmd->command_number, cone);
        }
        g_random_seed(seed & 0xFF);
        const float sx = g_random_float(-0.5f, 0.5f) + g_random_float(-0.5f, 0.5f);
        const float sy = g_random_float(-0.5f, 0.5f) + g_random_float(-0.5f, 0.5f);

        sdk::Vector forward{}, right{}, up{};
        angle_basis(cmd->viewangles, forward, right, up);
        sdk::Vector dir = forward - right * (sx * cone) - up * (sy * cone);
        if (dir.length_sqr() < 1e-6f) {
            return;
        }
        dir = dir * (1.f / dir.length());
        cmd->viewangles = normalize_angles(vector_angles(dir));
    }

    void on_create_move(sdk::CUserCmd* cmd, void* local_player) {
        silent_frame = false;
        const aimbot_page::state& s = gui::features().aimbot;
        if (cmd == nullptr || local_player == nullptr || !s.enabled) {
            reset_smooth();
            if (!s.enabled) {
                key_toggled = false;
            }
            return;
        }
        bool key_toggle = key_toggled;
        const bool active = key_active(s, key_toggle);
        key_toggled = key_toggle;
        if (!active) {
            reset_smooth();
            last_target = 0;
            return;
        }

        const sdk::Entity local(local_player);
        if (local.health() <= 0 || local.life_state() != 0) {
            reset_smooth();
            last_target = 0;
            return;
        }
        sdk::ClientEntityList list(sdk::Context::instance().interfaces().entity_list);
        if (!list.valid()) {
            return;
        }

        const unsigned long long now = GetTickCount64();
        if (now - candidates_at >= kCandidateRefreshMs) {
            candidates_at = now;
            refresh_candidates(list);
        }
        refresh_weapon(list, local, now);
        if (s.backtrack) {
            update_history(list, cmd, now, s);
        }

        const sdk::Vector eye = local.origin() + local.view_offset();
        const int local_team = local.team();
        int screen_w = 0;
        int screen_h = 0;
        sdk::engine_get_screen_size(screen_w, screen_h);
        if (screen_w <= 0 || screen_h <= 0) {
            screen_w = 1920;
            screen_h = 1080;
        }
        const float* matrix = sdk::Context::instance().world_to_screen_matrix();
        const ImVec2 center(screen_w * 0.5f, screen_h * 0.5f);

        Choice best;
        float best_score = FLT_MAX;

        auto evaluate_point = [&](const Candidate& c, void* ptr, const sdk::Vector& point,
                                  const sdk::Vector& velocity, int health, float distance_m,
                                  bool has_record, float sim_time, int rec_tick) {
            ImVec2 screen{};
            if (!world_to_screen(matrix, point, static_cast<float>(screen_w), static_cast<float>(screen_h), screen)) {
                return;
            }
            const float dx = screen.x - center.x;
            const float dy = screen.y - center.y;
            const float pixel_dist = std::sqrt(dx * dx + dy * dy);
            if (pixel_dist > s.fov) {
                return;
            }
            if (s.visible_check && !visible_between(eye, point, ptr, local_player)) {
                return;
            }
            if (distance_m > s.max_distance) {
                return;
            }
            float score = 0.f;
            if (s.priority == 1) {
                score = distance_m;
            } else if (s.priority == 2) {
                score = static_cast<float>(health);
            } else {
                score = pixel_dist;
            }
            if (score < best_score) {
                best_score = score;
                best.valid = true;
                best.player = c.player;
                best.index = c.index;
                best.entity = ptr;
                best.pos = point;
                best.velocity = velocity;
                best.health = health;
                best.distance_m = distance_m;
                best.has_record = has_record;
                best.record_sim_time = sim_time;
                best.simulation_time = sim_time;
                best.record_tick_count = rec_tick;
            }
        };

        for (const Candidate& c : candidates) {
            void* ptr = list.get_client_entity(c.index);
            if (ptr == nullptr || ptr == local_player) {
                continue;
            }
            const sdk::Entity entity(ptr);
            if (entity.health() <= 0) {
                continue;
            }
            if (entity.life_state() != 0) {
                continue;
            }
            if (s.team_check && meaningful_team(local_team) && entity.team() == local_team) {
                continue;
            }
            const sdk::Vector velocity = entity.velocity();

            auto evaluate_state = [&](const sdk::Vector& origin, const sdk::Vector& mins,
                                      const sdk::Vector& maxs, const sdk::Vector& rotation,
                                      const sdk::Vector& vel, bool has_record, float sim_time,
                                      int rec_tick) {
                const sdk::Vector center3d = origin + sdk::Vector(0.f, 0.f, (mins.z + maxs.z) * 0.5f);
                const float distance_m = (center3d - eye).length() * kMetersPerUnit;
                if (distance_m > s.max_distance) {
                    return;
                }
                const std::vector<sdk::Vector> points = make_hitbox_points(origin, mins, maxs, rotation, s);
                for (const sdk::Vector& point : points) {
                    evaluate_point(c, ptr, point, vel, entity.health(), distance_m, has_record, sim_time, rec_tick);
                }
            };

            if (s.backtrack) {
                auto it = history.find(c.index);
                if (it != history.end() && !it->second.empty()) {
                    const auto& q = it->second;
                    int checked = 0;
                    for (auto rit = q.rbegin(); rit != q.rend() && checked < 8; ++rit, ++checked) {
                        evaluate_state(rit->origin, rit->mins, rit->maxs, rit->rotation,
                                       rit->velocity, true, rit->sim_time, rit->tick_count);
                    }
                    continue;
                }
            }
            evaluate_state(entity.render_origin(), entity.collision_mins(), entity.collision_maxs(),
                           entity.rotation(), velocity, false, entity.simulation_time(), 0);
        }

        if (!best.valid) {
            reset_smooth();
            last_target = 0;
            return;
        }
        last_target = best.index;

        sdk::QAngle desired{};
        const ProjectileProfile profile = projectile_profile(weapon.class_name, weapon.round);
        if (s.projectile_aim && profile.active) {
            const sdk::Vector dir = solve_projectile_direction(eye, best.pos, best.velocity, profile);
            if (dir.length_sqr() > 1e-6f) {
                desired = vector_angles(dir);
            } else {
                desired = vector_angles(best.pos - eye);
            }
        } else {
            sdk::Vector aim_pos = best.pos;
            if (s.prediction) {
                const sdk::CGlobalVars* globals = sdk::Context::instance().interfaces().globals;
                const float tick = globals != nullptr ? static_cast<float>(globals->interval_per_tick) : 0.015f;
                const float lead_time = std::clamp(0.02f + tick * 2.f, 0.02f, 0.08f);
                aim_pos += best.velocity * lead_time;
            }
            desired = vector_angles(aim_pos - eye);
        }
        desired = normalize_angles(desired);

        const bool firing = (cmd->buttons & sdk::kInAttack) != 0;
        const bool can_fire = weapon_can_fire(list, weapon_handle);
        const bool will_fire = firing && can_fire;
        if (s.silent_aim && firing && !logged_silent) {
            logged_silent = true;
            const sdk::CGlobalVars* gv = sdk::Context::instance().interfaces().globals;
            log::info("aimbot: silent firing handle={:#x} can_fire={} weapon='{}' curtime={:.3f} next={:.3f}",
                      weapon_handle, can_fire, weapon.class_name,
                      gv ? gv->curtime : -1.f,
                      weapon_handle != 0 ? sdk::Entity(list.get_client_entity(static_cast<int>(weapon_handle & 0x3FFFu))).next_primary_attack() : -1.f);
        }
        bool apply_recoil_or_spread = false;
        sdk::QAngle silent_pre_aim{};

        if (s.silent_aim) {
            // RijiN clientside silent aim: leave the camera/usercmd viewangles
            // untouched on every non-firing tick. Only the tick that actually
            // fires gets the aimed angles, so the server sees the shot at the
            // target while the player's view never moves.
            if (will_fire) {
                silent_pre_aim = cmd->viewangles;
                silent_frame = true;
                silent_camera = silent_pre_aim;
                cmd->viewangles = desired;
                apply_recoil_or_spread = true;
                reset_smooth();
            }
        } else {
            apply_smooth(cmd, best.index, desired, s, now);
            apply_recoil_or_spread = will_fire;
        }

        if (will_fire && best.player) {
            const sdk::CGlobalVars* globals = sdk::Context::instance().interfaces().globals;
            const float interval = globals != nullptr ? globals->interval_per_tick : 0.015f;
            if (interval > 1e-5f) {
                // Lag-compensate player targets like RijiN: simulate the tick
                // at the target's simulation time plus interpolation.
                const float time = best.simulation_time > 0.f ? best.simulation_time : best.record_sim_time;
                if (time > 0.f) {
                    cmd->tick_count = static_cast<int>(0.5f + (time + compute_lerp()) / interval);
                } else if (best.has_record && best.record_tick_count > 0) {
                    cmd->tick_count = best.record_tick_count;
                }
            }
        }

        if (apply_recoil_or_spread && can_fire) {
            if (s.norecoil) {
                const sdk::QAngle punch = local.punch_angle();
                cmd->viewangles.pitch -= punch.pitch;
                cmd->viewangles.yaw -= punch.yaw;
            }
            if (s.nospread) {
                apply_nospread(cmd);
            }
            cmd->viewangles = normalize_angles(cmd->viewangles);
        }
        if (s.silent_aim && will_fire) {
            // Rebase after nospread/norecoil so the movement direction matches
            // the final aimed usercmd angles.
            rebase_movement(cmd, silent_pre_aim);
        }
    }
};

AimbotImpl& aimbot_impl() {
    static AimbotImpl impl;
    return impl;
}

Aimbot::Aimbot() : impl_(&aimbot_impl()) {}
Aimbot::~Aimbot() = default;

Aimbot& Aimbot::instance() {
    static Aimbot aimbot;
    return aimbot;
}

void Aimbot::on_create_move(sdk::CUserCmd* cmd, void* local_player) {
    aimbot_impl().on_create_move(cmd, local_player);
}

bool Aimbot::silent_view_override(sdk::QAngle& out) const {
    const AimbotImpl& impl = aimbot_impl();
    if (!impl.silent_frame) {
        return false;
    }
    out = impl.silent_camera;
    return true;
}

int Aimbot::current_target() const {
    return aimbot_impl().last_target;
}

void Aimbot::reset() {
    aimbot_impl().reset();
}

} // namespace sinewave::features
