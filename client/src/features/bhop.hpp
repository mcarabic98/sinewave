#pragma once

namespace sinewave::sdk {
struct CUserCmd;
}

namespace sinewave::features {

// Auto-jump while Space is held.
//   Normal: jumps on every landing with zero delay.
//   Legit:  waits a couple of grounded ticks after each landing before
//           pressing jump again, giving the hops a less robotic cadence.
// Optional guards skip the module in noclip and/or while riding a vehicle.
class Bhop {
public:
    static Bhop& instance();

    // `local_player` is the C_BasePlayer* the game's ClientMode::CreateMove
    // is operating on (resolved from client.dll's local player pointer).
    void on_create_move(sdk::CUserCmd* cmd, void* local_player);
    void reset();

private:
    Bhop() = default;

    bool was_grounded_ = false;
    int ground_ticks_ = 0;
};

} // namespace sinewave::features
