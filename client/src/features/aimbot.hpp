#pragma once

namespace sinewave::sdk {
struct CUserCmd;
struct QAngle;
}

namespace sinewave::features {

// Raytrace aimbot with curve smoothing, projectile lead, silent aim, recoil
// compensation, spread compensation and basic backtracking.
class Aimbot {
public:
    static Aimbot& instance();

    void on_create_move(sdk::CUserCmd* cmd, void* local_player);

    // Called from the EngineClient::SetViewAngles hook: when silent aim fired on
    // this tick, the camera keeps the user's real angles while the server gets
    // the aim angles from CUserCmd.
    bool silent_view_override(sdk::QAngle& out) const;

    int current_target() const;
    void reset();

private:
    Aimbot();
    ~Aimbot();

    struct Impl;
    void* impl_ = nullptr;
};

} // namespace sinewave::features
