#pragma once

namespace sinewave::sdk {
struct CUserCmd;
struct ViewSetup;
}

namespace sinewave::features {

// Camera/view modules: thirdperson, freecam, FOV changer and visual recoil
// removal. Applied from the CViewRender::RenderView hook.
class Camera {
public:
    static Camera& instance();

    void on_create_move(sdk::CUserCmd* cmd, void* local_player);
    void apply_view(sdk::ViewSetup* view, int* what_to_draw);
    void reset();
};

} // namespace sinewave::features
