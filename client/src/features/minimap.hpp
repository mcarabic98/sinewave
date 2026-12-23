#pragma once

namespace sinewave::sdk {
struct CUserCmd;
}

namespace sinewave::features {

// Top-down minimap with nearby entities and map geometry parsed from the
// current BSP file.
class Minimap {
public:
    static Minimap& instance();
    void on_create_move(void* local_player, sdk::CUserCmd* cmd);
    void render();
    void shutdown();
};

} // namespace sinewave::features
