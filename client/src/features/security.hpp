#pragma once

namespace sinewave::features {

// Screengrab bypass: wraps GMod Lua render.Capture so chams/xray materials are
// hidden while the server takes a Lua screenshot (e.g. the gts command).
class AntiScreengrab {
public:
    static AntiScreengrab& instance();
    void on_create_move();
    void reset();
};

} // namespace sinewave::features
