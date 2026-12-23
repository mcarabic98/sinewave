#pragma once

namespace sinewave::sdk {
struct CUserCmd;
}

namespace sinewave::features {

// Client-side visual HUD modules: watermark, keystrokes, custom crosshair,
// jump circle, kill effect, target HUD and visual convar control (FOV,
// fullbright, hiding the default crosshair).
class Hud {
public:
    static Hud& instance();

    // Runs on the game main thread from CreateMove.
    void update(void* local_player, sdk::CUserCmd* cmd);

    // Runs inside the ImGui frame from the D3D9 overlay.
    void render();

    void shutdown();
};

} // namespace sinewave::features
