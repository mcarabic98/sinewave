#include "features/triggerbot.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "sdk/context.hpp"
#include "sdk/entity.hpp"
#include "sdk/entity_list.hpp"
#include "sdk/gmod_lua.hpp"
#include "sdk/usercmd.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace sinewave::features {
namespace {

constexpr float kDefaultRange = 8192.0f;
constexpr float kDefaultMeleeReach = 75.0f;
constexpr unsigned long long kCandidateRefreshMs = 300;
constexpr unsigned long long kWeaponRefreshMs = 1000;
constexpr float kPi = 3.14159265358979323846f;

struct Candidate {
    int index = 0;
    bool player = false;
};

struct WeaponProfile {
    bool melee = false;
    float reach = kDefaultMeleeReach;
    std::string class_name;
    std::string hold_type;
};

std::string lowercase(std::string value) {
    for (char& c : value) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value;
}

bool contains_any(const std::string& text, std::initializer_list<const char*> needles) {
    for (const char* needle : needles) {
        if (text.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool meaningful_team(int team) {
    // GMod uses 1001 (unassigned) and 1002 (spectator); Source uses 0 for none.
    return team != 0 && team != 1001 && team != 1002;
}

bool is_player_class(const std::string& lower_name) {
    // Live player entities use CGMOD_Player; CPlayerResource and similar
    // bookkeeping entities must not be treated as targets.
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

bool valid_bounds(const sdk::Vector& mins, const sdk::Vector& maxs) {
    if (!std::isfinite(mins.x) || !std::isfinite(mins.y) || !std::isfinite(mins.z) ||
        !std::isfinite(maxs.x) || !std::isfinite(maxs.y) || !std::isfinite(maxs.z)) {
        return false;
    }
    if (maxs.x <= mins.x || maxs.y <= mins.y || maxs.z <= mins.z) {
        return false;
    }
    return maxs.x - mins.x <= 512.0f && maxs.y - mins.y <= 512.0f && maxs.z - mins.z <= 512.0f;
}

bool ray_aabb(const sdk::Vector& origin, const sdk::Vector& direction, const sdk::Vector& mins,
              const sdk::Vector& maxs, float max_distance, float& out_distance) {
    const float o[3] = {origin.x, origin.y, origin.z};
    const float d[3] = {direction.x, direction.y, direction.z};
    const float lo[3] = {mins.x, mins.y, mins.z};
    const float hi[3] = {maxs.x, maxs.y, maxs.z};

    float tmin = 0.0f;
    float tmax = max_distance;
    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(d[axis]) < 1e-6f) {
            if (o[axis] < lo[axis] || o[axis] > hi[axis]) {
                return false;
            }
            continue;
        }
        float t1 = (lo[axis] - o[axis]) / d[axis];
        float t2 = (hi[axis] - o[axis]) / d[axis];
        if (t1 > t2) {
            std::swap(t1, t2);
        }
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) {
            return false;
        }
    }
    out_distance = tmin;
    return true;
}

WeaponProfile analyze_weapon(const std::string& network_class, const std::string& hold_type) {
    WeaponProfile profile;
    profile.class_name = network_class;
    profile.hold_type = hold_type;

    const std::string cls = lowercase(network_class);
    const std::string hold = lowercase(hold_type);

    profile.melee = contains_any(cls, {
        "crowbar", "stunstick", "fist", "knuckle", "knife", "dagger", "bayonet",
        "cleaver", "bat", "club", "baton", "sword", "katana", "machete", "axe",
        "hatchet", "hammer", "wrench", "shovel", "pipe", "spear", "lance",
        "halberd", "glaive", "scythe", "staff", "chainsaw", "melee",
    });
    if (!profile.melee &&
        (hold == "melee" || hold == "melee2" || hold == "fist" || hold == "knife" ||
         hold.find("melee") != std::string::npos)) {
        profile.melee = true;
    }

    if (hold == "fist" || contains_any(cls, {"fist", "knuckle"})) {
        profile.reach = 48.0f;
    } else if (hold == "knife" || contains_any(cls, {"knife", "dagger", "bayonet", "cleaver"})) {
        profile.reach = 65.0f;
    } else if (contains_any(cls, {"spear", "lance", "halberd", "glaive", "scythe", "staff"})) {
        profile.reach = 120.0f;
    } else if (contains_any(cls, {"sword", "katana", "machete", "axe", "hatchet"})) {
        profile.reach = 95.0f;
    } else if (contains_any(cls, {"chainsaw"})) {
        profile.reach = 80.0f;
    } else {
        profile.reach = kDefaultMeleeReach;
    }
    return profile;
}

} // namespace

struct Triggerbot::Impl {
    std::vector<Candidate> candidates;
    unsigned long long candidates_at = 0;
    int last_player_count = -1;
    int last_npc_count = -1;

    uint32_t weapon_handle = 0;
    WeaponProfile weapon;
    unsigned long long weapon_at = 0;

    bool target_active = false;
    bool holding_attack = false;
    bool tap_release_pending = false;
    unsigned long long target_since = 0;
    unsigned long long next_attack = 0;
    unsigned long long last_attack = 0;

    int logged_target = 0;
    void* local_index_ptr = nullptr;
    int local_index = 1;

    void clear_engagement() {
        if (target_active) {
            log::debug("triggerbot: release target={}", logged_target);
        }
        target_active = false;
        holding_attack = false;
        tap_release_pending = false;
        target_since = 0;
        next_attack = 0;
        last_attack = 0;
        logged_target = 0;
    }

    void refresh_candidates(sdk::ClientEntityList& list) {
        candidates.clear();
        const int highest = list.highest_entity_index();
        const int limit = std::min(highest, sdk::kMaxEntityIndex);
        int players = 0;
        int npcs = 0;
        for (int index = 1; index <= limit; ++index) {
            const char* raw_name = list.network_class_name(index);
            if (raw_name == nullptr) {
                continue;
            }
            const std::string cls = lowercase(raw_name);
            if (is_player_class(cls)) {
                candidates.push_back({index, true});
                ++players;
                continue;
            }
            if (cls.find("npc") != std::string::npos || cls.find("nextbot") != std::string::npos) {
                candidates.push_back({index, false});
                ++npcs;
            }
        }
        if (players != last_player_count || npcs != last_npc_count) {
            last_player_count = players;
            last_npc_count = npcs;
            log::debug("triggerbot: candidates players={} npcs={} (highest={})", players, npcs, highest);
        }
    }

    void refresh_weapon(sdk::ClientEntityList& list, uint32_t handle, int local_player_index) {
        const WeaponProfile previous = weapon;
        weapon_handle = handle;
        weapon_at = GetTickCount64();
        weapon = {};
        const int index = static_cast<int>(handle & 0x3FFFu);
        void* weapon_ptr = index > 0 ? list.get_client_entity(index) : nullptr;
        if (weapon_ptr == nullptr) {
            weapon.reach = kDefaultMeleeReach;
        } else {
            const char* raw_class = list.network_class_name(index);
            const std::string network_class = raw_class != nullptr ? raw_class : "";
            const sdk::GmodLua::WeaponInfo lua_info =
                sdk::GmodLua::instance().active_weapon_info(local_player_index);
            const std::string class_name =
                lua_info.class_name.empty() ? network_class : lua_info.class_name;
            std::string hold_type = lua_info.hold_type;
            if (hold_type.empty()) {
                hold_type = sdk::Entity(weapon_ptr).hold_type();
            }
            weapon = analyze_weapon(class_name, hold_type);
        }
        if (weapon.class_name != previous.class_name || weapon.hold_type != previous.hold_type ||
            weapon.melee != previous.melee || weapon.reach != previous.reach) {
            log::debug("triggerbot: weapon '{}' hold='{}' melee={} reach={:.0f}",
                       weapon.class_name, weapon.hold_type, weapon.melee, weapon.reach);
        }
    }

    bool find_target(sdk::ClientEntityList& list, void* local_ptr, const sdk::Vector& eye,
                     const sdk::Vector& forward, float max_range, const aimbot_page::state& settings,
                     int local_team, bool& out_player, int& out_index) const {
        float best_distance = max_range;
        int best_index = 0;
        bool best_player = false;

        for (const Candidate& candidate : candidates) {
            if (candidate.player && !settings.trigger_targets[0]) {
                continue;
            }
            if (!candidate.player && !settings.trigger_targets[1]) {
                continue;
            }
            void* entity_ptr = list.get_client_entity(candidate.index);
            if (entity_ptr == nullptr || entity_ptr == local_ptr) {
                continue;
            }

            const sdk::Entity entity(entity_ptr);
            if (entity.health() <= 0) {
                continue;
            }
            if (candidate.player && entity.life_state() != 0) {
                continue;
            }
            if (settings.trigger_ignore[1] && entity.take_damage() <= 1) {
                continue;
            }
            if (settings.trigger_ignore[0] && meaningful_team(local_team) &&
                entity.team() == local_team) {
                continue;
            }
            if (settings.trigger_ignore[2] && entity.move_type() == sdk::kMoveTypeNoclip) {
                continue;
            }

            const sdk::Vector origin = entity.origin();
            sdk::Vector mins = entity.collision_mins();
            sdk::Vector maxs = entity.collision_maxs();
            if (!valid_bounds(mins, maxs)) {
                mins = sdk::Vector(-16.0f, -16.0f, 0.0f);
                maxs = sdk::Vector(16.0f, 16.0f, 72.0f);
            }

            const sdk::Vector box_min = origin + mins;
            const sdk::Vector box_max = origin + maxs;
            float distance = 0.0f;
            if (!ray_aabb(eye, forward, box_min, box_max, best_distance, distance)) {
                continue;
            }
            if (distance >= best_distance) {
                continue;
            }
            if (settings.trigger_ignore[3] && candidate.player &&
                sdk::GmodLua::instance().is_admin(candidate.index)) {
                continue;
            }

            best_distance = distance;
            best_index = candidate.index;
            best_player = candidate.player;
        }

        if (best_index == 0) {
            return false;
        }
        out_index = best_index;
        out_player = best_player;
        return true;
    }

    void tick(sdk::CUserCmd* cmd, void* local_player) {
        const aimbot_page::state& settings = gui::features().aimbot;
        if (!settings.trigger || cmd == nullptr || local_player == nullptr) {
            clear_engagement();
            return;
        }

        const sdk::Entity local(local_player);
        if (local.health() <= 0 || local.life_state() != 0) {
            clear_engagement();
            return;
        }

        sdk::ClientEntityList list(sdk::Context::instance().interfaces().entity_list);
        if (!list.valid()) {
            clear_engagement();
            return;
        }

        const unsigned long long now = GetTickCount64();
        if (now - candidates_at >= kCandidateRefreshMs) {
            candidates_at = now;
            refresh_candidates(list);
        }

        const uint32_t handle = local.active_weapon_handle();
        if (handle == 0 || handle == 0xFFFFFFFFu) {
            clear_engagement();
            return;
        }
        if (local_index_ptr != local_player) {
            local_index_ptr = local_player;
            local_index = 1;
            const int limit = std::min(list.highest_entity_index(), sdk::kMaxEntityIndex);
            for (int i = 1; i <= limit; ++i) {
                if (list.get_client_entity(i) == local_player) {
                    local_index = i;
                    break;
                }
            }
        }
        if (handle != weapon_handle || now - weapon_at >= kWeaponRefreshMs) {
            refresh_weapon(list, handle, local_index);
        }

        float max_range = kDefaultRange;
        if (weapon.melee && settings.trigger_smart_melee) {
            max_range = weapon.reach;
        }

        const sdk::Vector eye = local.origin() + local.view_offset();
        const sdk::Vector forward = angle_forward(cmd->viewangles);
        const int local_team = local.team();

        bool target_player = false;
        int target_index = 0;
        const bool has_target = find_target(list, local_player, eye, forward, max_range, settings,
                                            local_team, target_player, target_index);

        if (target_index != logged_target) {
            if (logged_target != 0) {
                log::debug("triggerbot: release target={}", logged_target);
            }
            logged_target = target_index;
            if (target_index != 0) {
                log::debug("triggerbot: target index={} player={} range={:.0f}", target_index,
                           target_player ? 1 : 0, max_range);
            }
        }

        const unsigned long long delay =
            static_cast<unsigned long long>(std::clamp(settings.trigger_delay, 0.0f, 1000.0f));

        bool want_attack = false;
        if (!has_target) {
            if (holding_attack) {
                last_attack = now;
            }
            target_active = false;
            holding_attack = false;
            tap_release_pending = false;
        } else {
            if (!target_active) {
                target_active = true;
                target_since = now;
                holding_attack = false;
                tap_release_pending = false;
                next_attack = std::max(target_since, last_attack) + delay;
            }

            if (settings.trigger_hold_auto) {
                if (holding_attack) {
                    want_attack = true;
                } else if (now >= next_attack) {
                    holding_attack = true;
                    last_attack = now;
                    want_attack = true;
                }
            } else {
                if (tap_release_pending) {
                    tap_release_pending = false;
                } else if (now >= next_attack) {
                    want_attack = true;
                    tap_release_pending = true;
                    last_attack = now;
                    next_attack = now + delay;
                }
            }
        }

        if (want_attack) {
            cmd->buttons |= sdk::kInAttack;
        }
    }
};

Triggerbot::Triggerbot() : impl_(std::make_unique<Impl>()) {}
Triggerbot::~Triggerbot() = default;

Triggerbot& Triggerbot::instance() {
    static Triggerbot triggerbot;
    return triggerbot;
}

void Triggerbot::on_create_move(sdk::CUserCmd* cmd, void* local_player) {
    if (impl_ != nullptr) {
        impl_->tick(cmd, local_player);
    }
}

void Triggerbot::reset() {
    if (impl_ != nullptr) {
        impl_->clear_engagement();
    }
}

} // namespace sinewave::features
