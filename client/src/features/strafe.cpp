#include "features/strafe.hpp"

#include "app/gui.h"
#include "sdk/entity.hpp"
#include "sdk/usercmd.hpp"

#include <algorithm>
#include <cmath>

namespace sinewave::features {
namespace {

constexpr float kPi = 3.14159265358979323846f;
// Source air acceleration caps wishspeed at 30 u/s; the ideal velocity/view
// angle offset is asin(30 / speed).
constexpr float kAirWishSpeed = 30.f;

float normalize_angle(float angle) {
    while (angle > 180.f) {
        angle -= 360.f;
    }
    while (angle < -180.f) {
        angle += 360.f;
    }
    return angle;
}

} // namespace

Strafe& Strafe::instance() {
    static Strafe strafe;
    return strafe;
}

void Strafe::on_create_move(sdk::CUserCmd* cmd, void* local_player) {
    if (cmd == nullptr || local_player == nullptr) {
        return;
    }
    const movement_page::state& movement = gui::features().movement;
    const misc_page::state& misc = gui::features().misc;
    if (!movement.autostrafe || misc.freecam) {
        return;
    }
    const sdk::Entity local(local_player);
    if (local.health() <= 0 || local.life_state() != 0) {
        return;
    }
    if (local.on_ground() || local.in_vehicle() || local.move_type() != sdk::kMoveTypeWalk) {
        return;
    }
    const sdk::Vector velocity = local.velocity();
    const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
    if (speed <= kAirWishSpeed + 0.5f || !std::isfinite(speed)) {
        return;
    }

    const float vel_yaw = std::atan2(velocity.y, velocity.x) * 180.f / kPi;
    const float view_yaw = cmd->viewangles.yaw;
    const float delta = normalize_angle(vel_yaw - view_yaw);

    // -1 = A / left, +1 = D / right. Legit and Normal require an actual strafe
    // key so standing still in the air never starts moving on its own. Rage
    // chooses the direction automatically when no key is held.
    const float input_side = cmd->sidemove;
    int dir = 0;
    if (input_side > 1.f) {
        dir = 1;
    } else if (input_side < -1.f) {
        dir = -1;
    } else if (movement.strafe_mode == 2) {
        dir = delta >= 0.f ? -1 : 1;
    } else {
        return;
    }

    const float ideal = std::clamp(std::asin(std::clamp(kAirWishSpeed / speed, 0.f, 1.f)) * 180.f / kPi,
                                   0.f, 80.f);
    // Pressing A (left) needs velocity slightly to the right of the view and
    // vice versa; align the view so velocity sits at the ideal offset.
    const float target_delta = dir < 0 ? ideal : -ideal;
    const float desired_yaw = normalize_angle(vel_yaw - target_delta);
    const float diff = normalize_angle(desired_yaw - view_yaw);

    float max_step = 3.f;
    if (movement.strafe_mode == 0) {
        max_step = 1.5f; // Legit: gentle view correction only.
    } else if (movement.strafe_mode == 1) {
        max_step = 6.f;  // Normal: quick alignment, user still strafes manually.
    } else {
        max_step = 18.f; // Rage: automatic strafe and fast alignment.
    }
    cmd->viewangles.yaw = normalize_angle(view_yaw + std::clamp(diff, -max_step, max_step));

    if (movement.strafe_mode == 2) {
        cmd->sidemove = dir < 0 ? -450.f : 450.f;
    }
    // Keep forwardmove and the user's strafe input untouched in Legit/Normal.
}

} // namespace sinewave::features
