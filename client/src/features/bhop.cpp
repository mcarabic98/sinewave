#include "features/bhop.hpp"

#include "app/gui.h"
#include "sdk/entity.hpp"
#include "sdk/usercmd.hpp"

namespace sinewave::features {
namespace {

// Number of grounded ticks "Legit" mode waits after landing before it presses
// jump again. Two ticks at 66 Hz is roughly 30 ms - enough to look human while
// preserving most of the hop speed.
constexpr int kLegitLandingTicks = 2;

} // namespace

Bhop& Bhop::instance() {
    static Bhop bhop;
    return bhop;
}

void Bhop::reset() {
    was_grounded_ = false;
    ground_ticks_ = 0;
}

void Bhop::on_create_move(sdk::CUserCmd* cmd, void* local_player) {
    if (cmd == nullptr || local_player == nullptr) {
        reset();
        return;
    }

    const movement_page::state& movement = gui::features().movement;
    if (!movement.jump || !movement.bunny_hop) {
        reset();
        return;
    }

    const sdk::Entity local(local_player);

    if (movement.bhop_disable_noclip && local.move_type() == sdk::kMoveTypeNoclip) {
        reset();
        return;
    }
    if (movement.bhop_disable_vehicle && local.in_vehicle()) {
        reset();
        return;
    }

    // Space is not held: leave the command untouched.
    if ((cmd->buttons & sdk::kInJump) == 0) {
        reset();
        return;
    }

    if (!local.on_ground()) {
        // Release jump in the air so the engine sees a fresh press on landing.
        cmd->buttons &= ~sdk::kInJump;
        was_grounded_ = false;
        ground_ticks_ = 0;
        return;
    }

    if (!was_grounded_) {
        was_grounded_ = true;
        ground_ticks_ = 0;
    } else if (ground_ticks_ < 1000) {
        ++ground_ticks_;
    }

    // Legit mode waits a couple of ticks after touchdown before hopping.
    if (movement.bhop_mode == 1 && ground_ticks_ < kLegitLandingTicks) {
        cmd->buttons &= ~sdk::kInJump;
        return;
    }

    cmd->buttons |= sdk::kInJump;
}

} // namespace sinewave::features
