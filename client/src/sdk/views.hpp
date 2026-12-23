#pragma once

#include "sdk/math.hpp"

#include <cstddef>

namespace sinewave::sdk {

// CViewSetup layout used by the GMod64 client (CViewRender::RenderView /
// OverrideView). Field order mirrors the engine structure.
struct ViewSetup {
    int x = 0;
    int unscaled_x = 0;
    int y = 0;
    int unscaled_y = 0;
    int width = 0;
    int unscaled_width = 0;
    int height = 0;
    int stereo_eye = 0;
    int unscaled_height = 0;
    bool ortho = false;
    float ortho_left = 0.f;
    float ortho_top = 0.f;
    float ortho_right = 0.f;
    float ortho_bottom = 0.f;
    float fov = 0.f;
    float viewmodel_fov = 0.f;
    Vector origin{};
    QAngle angles{};
    float nearz = 0.f;
    float farz = 0.f;
    float viewmodel_z_near = 0.f;
    float viewmodel_z_far = 0.f;
    bool render_to_subrect_of_larger_screen = false;
    float aspect_ratio = 0.f;
    bool off_center = false;
    float off_center_top = 0.f;
    float off_center_bottom = 0.f;
    float off_center_left = 0.f;
    float off_center_right = 0.f;
    bool do_bloom_and_tone_mapping = false;
    bool cache_full_scene_state = false;
    bool view_to_projection_override = false;
    float view_to_projection[4][4]{};
};

static_assert(offsetof(ViewSetup, fov) == 0x38, "unexpected CViewSetup::fov offset");
static_assert(offsetof(ViewSetup, viewmodel_fov) == 0x3c, "unexpected CViewSetup::viewmodel_fov offset");
static_assert(offsetof(ViewSetup, origin) == 0x40, "unexpected CViewSetup::origin offset");
static_assert(offsetof(ViewSetup, angles) == 0x4c, "unexpected CViewSetup::angles offset");

// RENDERVIEW_* flags (Source 2013).
inline constexpr int kRenderViewDrawViewmodel = 1 << 0;
inline constexpr int kRenderViewDrawHud = 1 << 1;

} // namespace sinewave::sdk
