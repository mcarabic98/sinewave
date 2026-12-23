#pragma once

#include <memory>

namespace sinewave::sdk {
struct CUserCmd;
}

namespace sinewave::features {

// Attacks when the crosshair is over a valid target. The settings edited on the
// Aimbot page (target types, delay, automatic hold, melee reach, ignore rules)
// are consumed from gui::features().aimbot.
class Triggerbot {
public:
    static Triggerbot& instance();

    void on_create_move(sdk::CUserCmd* cmd, void* local_player);
    void reset();

private:
    Triggerbot();
    ~Triggerbot();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace sinewave::features
