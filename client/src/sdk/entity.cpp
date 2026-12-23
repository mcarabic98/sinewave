#include "sdk/entity.hpp"

#include <cmath>

#include "sdk/netvars.hpp"
#include "sdk/usercmd.hpp"

namespace sinewave::sdk {
namespace {

int cached_offset(const char* table, const char* property) {
    int offset = NetvarManager::instance().offset(table, property);
    if (offset < 0) {
        offset = NetvarManager::instance().offset(property);
    }
    return offset;
}

// C_BaseEntity::m_MoveType (unsigned char). The netvar "movetype" uses a
// custom RecvProxy (client.dll+0x1b9640) that writes the byte to +0x1FC
// instead of relying on the generic prop offset.
constexpr int kMoveTypeOffset = 0x1FC;

} // namespace

int Entity::flags() const {
    static const int offset = cached_offset("DT_BasePlayer", "m_fFlags");
    return read<int>(offset, 0);
}

bool Entity::on_ground() const {
    return (flags() & kFlagOnGround) != 0;
}

bool Entity::on_fire() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_bOnFire");
    if (offset >= 0 && read<bool>(offset, false)) {
        return true;
    }
    return (flags() & kFlagOnFire) != 0;
}

int Entity::health() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_iHealth");
    return read<int>(offset, 0);
}

int Entity::max_health() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_iMaxHealth");
    return read<int>(offset >= 0 ? offset : 0xdc, 0);
}

int Entity::team() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_iTeamNum");
    return read<int>(offset >= 0 ? offset : 0xe4, 0);
}

int Entity::armor() const {
    static const int offset = cached_offset("DT_BasePlayer", "m_ArmorValue");
    return read<int>(offset, 0);
}

Vector Entity::rotation() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_angRotation");
    return read<Vector>(offset, {});
}

unsigned char Entity::take_damage() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_takedamage");
    return read<unsigned char>(offset >= 0 ? offset : 0xd6, 0);
}

unsigned char Entity::life_state() const {
    static const int offset = cached_offset("DT_BasePlayer", "m_lifeState");
    return read<unsigned char>(offset >= 0 ? offset : 0xd7, 0);
}

Vector Entity::origin() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_vecOrigin");
    return read<Vector>(offset >= 0 ? offset : 0x438, {});
}

Vector Entity::render_origin() const {
    // Client-side interpolated/absolute origin (C_BaseEntity interpolation
    // slots at +0x31C/+0x34C; netvar m_vecOrigin at +0x438 is the latest
    // networked origin and leads the rendered model while moving).
    static constexpr int kRenderOriginOffset = 0x31C;
    const Vector interpolated = read<Vector>(kRenderOriginOffset, {});
    if (std::isfinite(interpolated.x) && std::isfinite(interpolated.y) && std::isfinite(interpolated.z) &&
        (std::fabs(interpolated.x) > 0.001f || std::fabs(interpolated.y) > 0.001f ||
         std::fabs(interpolated.z) > 0.001f)) {
        return interpolated;
    }
    return origin();
}

Vector Entity::velocity() const {
    static const int offset = [] {
        int value = NetvarManager::instance().offset("DT_BaseEntity", "m_vecVelocity[0]");
        if (value < 0) {
            value = NetvarManager::instance().offset("m_vecVelocity[0]");
        }
        if (value < 0) {
            value = NetvarManager::instance().offset("DT_BaseEntity", "m_vecVelocity");
        }
        if (value < 0) {
            value = NetvarManager::instance().offset("m_vecVelocity");
        }
        return value;
    }();
    if (offset < 0) {
        return {};
    }
    return read<Vector>(offset, {});
}

Vector Entity::view_offset() const {
    static const int offset = [] {
        int value = NetvarManager::instance().offset("DT_LocalPlayerExclusive", "m_vecViewOffset[0]");
        if (value < 0) {
            value = NetvarManager::instance().offset("m_vecViewOffset[0]");
        }
        return value >= 0 ? value : 0x144;
    }();
    return read<Vector>(offset, Vector(0.0f, 0.0f, 64.0f));
}

Vector Entity::collision_mins() const {
    static const int offset = cached_offset("DT_CollisionProperty", "m_vecMins");
    return read<Vector>(offset >= 0 ? offset : 0x258, {});
}

Vector Entity::collision_maxs() const {
    static const int offset = cached_offset("DT_CollisionProperty", "m_vecMaxs");
    return read<Vector>(offset >= 0 ? offset : 0x264, {});
}

uint32_t Entity::active_weapon_handle() const {
    static const int offset = cached_offset("DT_BaseCombatCharacter", "m_hActiveWeapon");
    return read<uint32_t>(offset >= 0 ? offset : 0x2934, 0);
}

std::string Entity::hold_type() const {
    static const int offset = cached_offset("DT_WeaponSWEP", "m_strHoldType");
    if (pointer_ == nullptr || offset < 0) {
        return {};
    }
    const char* source = static_cast<const char*>(pointer_) + offset;
    std::string value;
    for (int i = 0; i < 32; ++i) {
        const char c = source[i];
        if (c == '\0') {
            break;
        }
        if (c < 0x20 || c > 0x7E) {
            return {};
        }
        value.push_back(c);
    }
    return value;
}

unsigned char Entity::move_type() const {
    return read<unsigned char>(kMoveTypeOffset, kMoveTypeWalk);
}

bool Entity::in_vehicle() const {
    static const int offset = cached_offset("DT_BasePlayer", "m_hVehicle");
    const int handle = read<int>(offset, -1);
    return handle != 0 && handle != -1;
}

int Entity::owner_handle() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_hOwnerEntity");
    return read<int>(offset, 0);
}

int Entity::observer_mode() const {
    static const int offset = cached_offset("DT_BasePlayer", "m_iObserverMode");
    return read<int>(offset, 0);
}

int Entity::observer_target_index() const {
    static const int offset = cached_offset("DT_BasePlayer", "m_hObserverTarget");
    const int handle = read<int>(offset, 0);
    return handle & 0x3FFF;
}

QAngle Entity::punch_angle() const {
    static const int offset = [] {
        int value = NetvarManager::instance().offset("DT_Local", "m_vecPunchAngle");
        if (value < 0) {
            value = NetvarManager::instance().offset("m_vecPunchAngle");
        }
        return value;
    }();
    if (offset < 0) {
        return {};
    }
    return read<QAngle>(offset, {});
}

float Entity::simulation_time() const {
    static const int offset = cached_offset("DT_BaseEntity", "m_flSimulationTime");
    return read<float>(offset, 0.0f);
}

float Entity::next_primary_attack() const {
    static const int offset = [] {
        int value = NetvarManager::instance().offset("m_flNextPrimaryAttack");
        if (value < 0) {
            value = NetvarManager::instance().offset("DT_LocalActiveWeaponData", "m_flNextPrimaryAttack");
        }
        return value;
    }();
    return read<float>(offset, 0.0f);
}

} // namespace sinewave::sdk
