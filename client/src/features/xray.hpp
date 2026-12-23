#pragma once

#include "imgui.h"

struct IDirect3DDevice9;

namespace sinewave::features {

// Wall xray: renders the world opaque on one frame and with r_drawopaqueworld=0
// on the next, captures both full-screen frames and composites the opaque world
// over the see-through frame at the configured wall opacity. Static map brushes
// cannot be made translucent individually, so this frame-level compositing is
// what produces actual semi-transparent walls.
class Xray {
public:
    static Xray& instance();

    // Called once per rendered view, before the scene is drawn (OverrideView /
    // RenderView hook). Toggles r_drawopaqueworld for the frame about to render.
    void on_render_view();

    // Called at the start of the overlay frame to capture the backbuffer that
    // the game just produced.
    void prepare_frame(IDirect3DDevice9* device);

    // Adds the two full-screen layer images to the ImGui background list before
    // the menu/ESP/HUD are drawn.
    void draw_background(ImDrawList* dl, const ImVec2& display);

    void on_create_move();
    void reset();
    void on_device_lost();
    void shutdown();
};

} // namespace sinewave::features
