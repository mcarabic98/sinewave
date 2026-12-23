#pragma once

namespace sinewave::sdk {
struct CUserCmd;
}

namespace sinewave::features {

// Automatic air strafing. Modes: Legit (sidemove only), Normal, Rage.
class Strafe {
public:
    static Strafe& instance();
    void on_create_move(sdk::CUserCmd* cmd, void* local_player);
};

} // namespace sinewave::features
