#pragma once

#include "sdk/math.hpp"

#include <cstdint>
#include <cstring>
#include <string>

namespace sinewave::sdk {

// Thin typed wrapper around a C_BaseEntity/C_BasePlayer pointer.
class Entity {
public:
    explicit Entity(void* pointer = nullptr) : pointer_(pointer) {}

    bool valid() const { return pointer_ != nullptr; }
    explicit operator bool() const { return valid(); }
    void* raw() const { return pointer_; }

    template <typename T>
    T read(int offset, T fallback = T{}) const {
        if (pointer_ == nullptr || offset < 0) {
            return fallback;
        }
        T value{};
        std::memcpy(&value, static_cast<const unsigned char*>(pointer_) + offset, sizeof(T));
        return value;
    }

    int flags() const;
    bool on_ground() const;
    bool on_fire() const;
    int health() const;
    int max_health() const;
    int team() const;
    int armor() const;
    Vector rotation() const;
    unsigned char take_damage() const;
    unsigned char life_state() const;
    Vector origin() const;
    Vector render_origin() const;
    Vector velocity() const;
    Vector view_offset() const;
    Vector collision_mins() const;
    Vector collision_maxs() const;
    uint32_t active_weapon_handle() const;
    std::string hold_type() const;
    unsigned char move_type() const;
    bool in_vehicle() const;
    int owner_handle() const;
    int observer_mode() const;
    int observer_target_index() const;
    QAngle punch_angle() const;
    float simulation_time() const;
    float next_primary_attack() const;

private:
    void* pointer_ = nullptr;
};

} // namespace sinewave::sdk
