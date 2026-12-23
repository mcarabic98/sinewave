#pragma once
#include "app/features.h"
#include "imgui.h"

namespace arraylist
{
    bool has_items(const feature_values& features);

    // Draws the active-feature list (top-right by default, draggable while the
    // menu is open using the same glass/blur settings as the menu).
    void render(ImDrawList* dl, const ImVec2& screen_size, const feature_values& features, bool interactive);

    // Resets the dragged list position to the top-right corner.
    void reset_position();
}
