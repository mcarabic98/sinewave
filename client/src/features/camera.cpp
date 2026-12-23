#include "features/camera.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "helpers/draw.h"
#include "sdk/engine.hpp"
#include "sdk/entity.hpp"
#include "sdk/gmod_lua.hpp"
#include "sdk/trace.hpp"
#include "sdk/usercmd.hpp"
#include "sdk/views.hpp"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace sinewave::features {
namespace {

constexpr float kPi = 3.14159265358979323846f;

const char* kCameraHookLua =
    "if not _G.__sw_camera_hook then "
    "_G.__sw_camera_hook=true "
    "_G.__sw_draw_local=false "
    "_G.__sw_hide_vm=false "
    "hook.Add('ShouldDrawLocalPlayer','sinewave_camera',function(ply) "
    "if _G.__sw_draw_local then return true end "
    "end) "
    "hook.Add('PreDrawViewModel','sinewave_camera_hide',function(vm,weapon,ply) "
    "if _G.__sw_hide_vm then return true end "
    "end) "
    "end";

void angle_vectors(const sdk::QAngle& angles, sdk::Vector& forward, sdk::Vector& right) {
    const float pitch = angles.pitch * kPi / 180.f;
    const float yaw = angles.yaw * kPi / 180.f;
    const float cp = std::cos(pitch);
    const float sp = std::sin(pitch);
    const float cy = std::cos(yaw);
    const float sy = std::sin(yaw);
    forward = sdk::Vector(cp * cy, cp * sy, -sp);
    right = sdk::Vector(sy, -cy, 0.f);
}

bool key_held(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

} // namespace

struct CameraImpl {
    void* local_player = nullptr;
    bool freecam_was_active = false;
    sdk::Vector freecam_pos{};
    std::chrono::steady_clock::time_point last_view{};
    bool have_last_view = false;

    bool lua_hook_ready = false;
    int lua_state = -1; // -1 unknown, 0 off, 1 draw local, 2 hide viewmodel

    void sync_lua(bool active) {
        if (!lua_hook_ready) {
            if (!sdk::GmodLua::instance().exec(kCameraHookLua)) {
                return;
            }
            lua_hook_ready = true;
        }
        const int wanted = active ? 1 : 0;
        if (wanted == lua_state) {
            return;
        }
        const char* script = active
            ? "_G.__sw_draw_local=true _G.__sw_hide_vm=true"
            : "_G.__sw_draw_local=false _G.__sw_hide_vm=false";
        if (sdk::GmodLua::instance().exec(script)) {
            lua_state = wanted;
        }
    }

    void on_create_move(sdk::CUserCmd* cmd, void* player) {
        local_player = player;
        const misc_page::state& misc = gui::features().misc;
        const bool camera_active = misc.freecam || misc.thirdperson;
        sync_lua(camera_active);
        if (cmd == nullptr) {
            return;
        }
        if (!misc.freecam) {
            return;
        }
        // Freeze the player while the camera flies; mouse look stays live so
        // the camera can be steered with the view angles.
        cmd->forwardmove = 0.f;
        cmd->sidemove = 0.f;
        cmd->upmove = 0.f;
        cmd->buttons = 0;
    }

    void apply_view(sdk::ViewSetup* view, int* what_to_draw) {
        if (view == nullptr || gui::is_open()) {
            return;
        }
        if (gui::features().misc.screengrab_bypass && sdk::engine_taking_screenshot()) {
            return;
        }
        const visuals_page::state& vis = gui::features().visuals;
        const misc_page::state& misc = gui::features().misc;

        static bool logged_view = false;
        if (!logged_view && view->origin.length_sqr() > 1.f) {
            logged_view = true;
            log::info("camera: ViewSetup fov={:.1f} vm={:.1f} origin=({:.1f},{:.1f},{:.1f}) angles=({:.1f},{:.1f},{:.1f})",
                      view->fov, view->viewmodel_fov, view->origin.x, view->origin.y, view->origin.z,
                      view->angles.pitch, view->angles.yaw, view->angles.roll);
        }

        // FOV changer (world and viewmodel separately). This hook runs after
        // the original OverrideView so the game cannot overwrite the values.
        if (vis.fov) {
            view->fov = std::clamp(vis.fov_value, 60.f, 140.f);
        }
        if (vis.viewmodel_fov) {
            view->viewmodel_fov = std::clamp(vis.viewmodel_fov_value, 40.f, 120.f);
        }

        const sdk::Entity local(local_player);
        const bool alive = local_player != nullptr && local.health() > 0 && local.life_state() == 0;

        // Freecam overrides the camera while active.
        if (misc.freecam && alive) {
            if (!freecam_was_active) {
                freecam_pos = view->origin;
                freecam_was_active = true;
                have_last_view = false;
            }
            const auto now = std::chrono::steady_clock::now();
            float dt = 0.016f;
            if (have_last_view) {
                dt = std::chrono::duration<float>(now - last_view).count();
                dt = std::clamp(dt, 0.001f, 0.1f);
            }
            last_view = now;
            have_last_view = true;

            sdk::Vector fwd{}, right{};
            angle_vectors(view->angles, fwd, right);

            float speed = std::clamp(misc.freecam_speed, 2.f, 60.f) * 32.f;
            if (key_held(VK_SHIFT)) {
                speed *= 2.f;
            }
            sdk::Vector move{};
            if (key_held('W')) move += fwd;
            if (key_held('S')) move -= fwd;
            if (key_held('D')) move += right;
            if (key_held('A')) move -= right;
            if (key_held(VK_SPACE)) move.z += 1.f;
            if (key_held(VK_CONTROL)) move.z -= 1.f;
            if (move.length_sqr() > 0.0001f) {
                move = move * (1.f / move.length());
                freecam_pos += move * (speed * dt);
            }

            view->origin = freecam_pos;
            if (what_to_draw != nullptr) {
                *what_to_draw &= ~sdk::kRenderViewDrawViewmodel;
                *what_to_draw &= ~sdk::kRenderViewDrawHud;
            }
            return;
        }
        freecam_was_active = false;
        have_last_view = false;

        if (misc.thirdperson && alive && !local.in_vehicle()) {
            sdk::Vector fwd{}, right{};
            angle_vectors(view->angles, fwd, right);
            const float distance = std::clamp(misc.thirdperson_distance, 30.f, 300.f);
            sdk::Vector target = view->origin + fwd * -distance;
            if (misc.thirdperson_collision) {
                const sdk::TraceResult tr = sdk::trace_ray(view->origin, target, sdk::kMaskPlayersolid, local_player);
                if (tr.fraction < 1.0f) {
                    target = view->origin + (target - view->origin) * std::max(0.05f, tr.fraction - 0.04f);
                }
            }
            view->origin = target;
            if (what_to_draw != nullptr) {
                *what_to_draw &= ~sdk::kRenderViewDrawViewmodel;
            }
        }
    }

    void reset() {
        local_player = nullptr;
        freecam_was_active = false;
        have_last_view = false;
        sync_lua(false);
    }
};

CameraImpl& camera_impl() {
    static CameraImpl impl;
    return impl;
}

Camera& Camera::instance() {
    static Camera camera;
    return camera;
}

void Camera::on_create_move(sdk::CUserCmd* cmd, void* local_player) {
    camera_impl().on_create_move(cmd, local_player);
}

void Camera::apply_view(sdk::ViewSetup* view, int* what_to_draw) {
    camera_impl().apply_view(view, what_to_draw);
}

void Camera::reset() {
    camera_impl().reset();
}

} // namespace sinewave::features
