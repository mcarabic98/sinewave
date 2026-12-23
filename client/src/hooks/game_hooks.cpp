#include "hooks/game_hooks.hpp"

#include "core/hooks.hpp"
#include "core/log.hpp"
#include "core/module.hpp"
#include "features/aimbot.hpp"
#include "features/bhop.hpp"
#include "features/camera.hpp"
#include "features/chams.hpp"
#include "features/esp.hpp"
#include "features/hud.hpp"
#include "features/minimap.hpp"
#include "features/security.hpp"
#include "features/strafe.hpp"
#include "features/triggerbot.hpp"
#include "features/xray.hpp"
#include "sdk/views.hpp"
#include "render/overlay.hpp"
#include "sdk/context.hpp"
#include "sdk/usercmd.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

namespace sinewave::hooks {
namespace {

// ClientModeShared::CreateMove(float flInputSampleTime, CUserCmd* cmd)
// verified in client.dll: CInput::CreateMove calls vtable + 0xA8, and the
// ClientModeGModNormal slot (client.dll+0x2154B0) receives:
//   rcx = this (ClientModeShared*), xmm1 = frametime, r8 = CUserCmd*.
using CreateMoveFn = bool (__fastcall*)(void* client_mode, float frametime, sdk::CUserCmd* cmd);
using GetViewAnglesFn = void (__fastcall*)(void* engine_client, sdk::QAngle* angles);
using SetViewAnglesFn = void (__fastcall*)(void* engine_client, const sdk::QAngle* angles);
using RenderViewFn = void (__fastcall*)(void* view_render, sdk::ViewSetup* view, int flags, int what_to_draw);
using OverrideViewFn = void (__fastcall*)(void* view_render, sdk::ViewSetup* view);
CreateMoveFn g_create_move_original = nullptr;
GetViewAnglesFn g_get_view_angles = nullptr;
SetViewAnglesFn g_set_view_angles_original = nullptr;
RenderViewFn g_render_view_original = nullptr;
OverrideViewFn g_override_view_original = nullptr;
void** g_local_player_slot = nullptr;
sdk::QAngle g_last_view_angles{};
bool g_have_last_view_angles = false;
bool g_was_menu_open = false;

void __fastcall render_view_hook(void* view_render, sdk::ViewSetup* view, int flags, int what_to_draw) {
    features::Xray::instance().on_render_view();
    features::Camera::instance().apply_view(view, &what_to_draw);
    if (g_render_view_original != nullptr) {
        g_render_view_original(view_render, view, flags, what_to_draw);
    }
}

void __fastcall override_view_hook(void* view_render, sdk::ViewSetup* view) {
    // The engine's OverrideView recalculates FOV/origin for the player; apply
    // our FOV/thirdperson/freecam changes after it so they are not overwritten.
    if (g_override_view_original != nullptr) {
        g_override_view_original(view_render, view);
    }
    features::Xray::instance().on_render_view();
    features::Camera::instance().apply_view(view, nullptr);
}

constexpr size_t kCreateMoveVtableSlot = 0xA8 / sizeof(void*);
constexpr size_t kGetViewAnglesVtableSlot = 0x98 / sizeof(void*);
constexpr size_t kSetViewAnglesVtableSlot = 0xA0 / sizeof(void*);

void read_engine_view_angles(sdk::QAngle& out) {
    void* engine_client = sdk::Context::instance().interfaces().engine_client;
    if (engine_client != nullptr && g_get_view_angles != nullptr) {
        out = {};
        g_get_view_angles(engine_client, &out);
    }
}

// The engine still receives mouse deltas through its own input path even
// while our WndProc swallows the window messages. CInput::CreateMove calls
// SetViewAngles(cmd->viewangles) right after ClientMode::CreateMove, so
// dropping that call freezes the camera while the menu is open.
void __fastcall set_view_angles_hook(void* engine_client, const sdk::QAngle* angles) {
    if (render::Overlay::instance().menu_open()) {
        return;
    }
    sdk::QAngle camera_angles{};
    if (angles != nullptr && features::Aimbot::instance().silent_view_override(camera_angles)) {
        // Silent aim wrote the shot angles into the usercmd; keep the engine's
        // real camera on the pre-aim angles instead of snapping to the target.
        static bool logged_override = false;
        if (!logged_override) {
            logged_override = true;
            log::info("silent aim: SetViewAngles override active (target angles kept on camera)");
        }
        g_last_view_angles = camera_angles;
        g_have_last_view_angles = true;
        if (g_set_view_angles_original != nullptr) {
            g_set_view_angles_original(engine_client, &camera_angles);
        }
        return;
    }
    if (angles != nullptr) {
        g_last_view_angles = *angles;
        g_have_last_view_angles = true;
    }
    if (g_set_view_angles_original != nullptr) {
        g_set_view_angles_original(engine_client, angles);
    }
}

// ClientModeGModNormal::CreateMove starts by calling a tiny getter:
//   mov rax, [rip + g_pLocalPlayer]; ret
// followed by a tail call to C_BasePlayer::CreateMove on that pointer.
// Follow the call and decode the global slot from the getter instruction.
void* resolve_local_player_slot(void* create_move_target) {
    if (create_move_target == nullptr) {
        return nullptr;
    }
    const auto* code = static_cast<const unsigned char*>(create_move_target);
    for (size_t i = 0; i + 5 <= 0x40; ++i) {
        if (code[i] != 0xE8) {
            continue;
        }
        int32_t relative = 0;
        std::memcpy(&relative, code + i + 1, sizeof(relative));
        const uintptr_t callee_address = reinterpret_cast<uintptr_t>(create_move_target) + i + 5 +
                                         static_cast<intptr_t>(relative);
        if (!is_readable_memory(callee_address, 8)) {
            continue;
        }
        const auto* callee = reinterpret_cast<const unsigned char*>(callee_address);
        if (callee[0] == 0x48 && callee[1] == 0x8B && callee[2] == 0x05 && callee[7] == 0xC3) {
            int32_t displacement = 0;
            std::memcpy(&displacement, callee + 3, sizeof(displacement));
            const uintptr_t variable = callee_address + 7 + static_cast<intptr_t>(displacement);
            if (is_readable_memory(variable, sizeof(void*))) {
                return reinterpret_cast<void*>(variable);
            }
        }
    }
    return nullptr;
}

bool __fastcall create_move_hook(void* client_mode, float frametime, sdk::CUserCmd* cmd) {
    if (cmd == nullptr) {
        return g_create_move_original != nullptr ? g_create_move_original(client_mode, frametime, cmd) : true;
    }

    if (render::Overlay::instance().menu_open()) {
        // Modal menu: freeze the view angles and discard movement/buttons so
        // neither the camera nor the player reacts while the menu is in use.
        features::Triggerbot::instance().reset();
        features::Aimbot::instance().reset();
        features::Camera::instance().on_create_move(cmd, g_local_player_slot != nullptr ? *g_local_player_slot : nullptr);
        features::Xray::instance().on_create_move();
        features::Chams::instance().on_create_move(g_local_player_slot != nullptr ? *g_local_player_slot : nullptr);
        features::AntiScreengrab::instance().on_create_move();
        features::Hud::instance().update(nullptr, nullptr);
        features::Esp::instance().update_preview_panel();
        sdk::QAngle frozen = cmd->viewangles;
        if (g_have_last_view_angles) {
            frozen = g_last_view_angles;
        } else {
            read_engine_view_angles(frozen);
        }

        cmd->viewangles = frozen;
        cmd->forwardmove = 0.0f;
        cmd->sidemove = 0.0f;
        cmd->upmove = 0.0f;
        cmd->buttons = 0;

        const bool result = g_create_move_original != nullptr
                                ? g_create_move_original(client_mode, frametime, cmd)
                                : true;

        cmd->viewangles = frozen;
        cmd->forwardmove = 0.0f;
        cmd->sidemove = 0.0f;
        cmd->upmove = 0.0f;
        cmd->buttons = 0;
        g_was_menu_open = true;
        return result;
    }

    if (g_was_menu_open) {
        // First tick after closing the menu: discard any mouse delta the engine
        // accumulated around the menu interaction and start from the frozen view.
        g_was_menu_open = false;
        if (g_have_last_view_angles) {
            cmd->viewangles = g_last_view_angles;
        }
    }

    void* local_player = g_local_player_slot != nullptr ? *g_local_player_slot : nullptr;
    features::Camera::instance().on_create_move(cmd, local_player);
    features::Xray::instance().on_create_move();
    features::Chams::instance().on_create_move(local_player);
    features::AntiScreengrab::instance().on_create_move();
    features::Minimap::instance().on_create_move(local_player, cmd);
    features::Strafe::instance().on_create_move(cmd, local_player);
    features::Bhop::instance().on_create_move(cmd, local_player);
    features::Triggerbot::instance().on_create_move(cmd, local_player);
    features::Aimbot::instance().on_create_move(cmd, local_player);
    features::Hud::instance().update(local_player, cmd);
    features::Esp::instance().update(local_player);
    features::Esp::instance().update_preview_panel();
    if (g_create_move_original != nullptr) {
        return g_create_move_original(client_mode, frametime, cmd);
    }
    return true;
}

} // namespace

void* local_player() {
    return g_local_player_slot != nullptr ? *g_local_player_slot : nullptr;
}

namespace {

void* g_tried_create_move_target = nullptr;
void* g_tried_view_angles_target = nullptr;
void* g_tried_view_target = nullptr;
bool g_create_move_hooked = false;
bool g_view_angles_hooked = false;
bool g_view_hooked = false;

void try_install_create_move() {
    if (g_create_move_hooked) {
        return;
    }
    auto& context = sdk::Context::instance();
    void* client_mode = context.interfaces().client_mode;
    if (client_mode == nullptr) {
        return;
    }
    auto** vtable = *reinterpret_cast<void***>(client_mode);
    if (vtable == nullptr || vtable[kCreateMoveVtableSlot] == nullptr) {
        return;
    }
    void* create_move_target = vtable[kCreateMoveVtableSlot];
    if (create_move_target == g_tried_create_move_target) {
        return;
    }
    g_tried_create_move_target = create_move_target;
    g_local_player_slot = static_cast<void**>(resolve_local_player_slot(create_move_target));
    if (g_local_player_slot != nullptr) {
        log::info("game hooks: local player slot at {:#x}", reinterpret_cast<uintptr_t>(g_local_player_slot));
    } else {
        log::warn("game hooks: could not resolve the local player slot from CreateMove");
    }
    g_create_move_original = core::HookManager::instance().add<CreateMoveFn>(
        "Game::CreateMove", create_move_target, &create_move_hook);
    if (g_create_move_original == nullptr) {
        log::error("game hooks: failed to hook ClientMode::CreateMove");
    } else {
        g_create_move_hooked = true;
        log::info("game hooks: ClientMode::CreateMove hooked (slot +0xa8)");
    }
}

void try_install_view_angles() {
    if (g_view_angles_hooked) {
        return;
    }
    auto& context = sdk::Context::instance();
    void* engine_client = context.interfaces().engine_client;
    if (engine_client == nullptr) {
        return;
    }
    auto** engine_vtable = *reinterpret_cast<void***>(engine_client);
    if (engine_vtable == nullptr || engine_vtable[kGetViewAnglesVtableSlot] == nullptr ||
        engine_vtable[kSetViewAnglesVtableSlot] == nullptr) {
        return;
    }
    void* target = engine_vtable[kSetViewAnglesVtableSlot];
    if (target == g_tried_view_angles_target) {
        return;
    }
    g_tried_view_angles_target = target;
    g_get_view_angles = reinterpret_cast<GetViewAnglesFn>(engine_vtable[kGetViewAnglesVtableSlot]);
    g_set_view_angles_original = core::HookManager::instance().add<SetViewAnglesFn>(
        "Engine::SetViewAngles", target, &set_view_angles_hook);
    if (g_set_view_angles_original == nullptr) {
        log::warn("game hooks: failed to hook EngineClient::SetViewAngles");
    } else {
        g_view_angles_hooked = true;
        log::info("game hooks: EngineClient::SetViewAngles hooked (slot +0xa0)");
    }
}

void try_install_view() {
    if (g_view_hooked) {
        return;
    }
    auto& context = sdk::Context::instance();
    void* target = nullptr;
    bool is_render_view = false;
    if (void* render_view = reinterpret_cast<void*>(context.patterns().address("CViewRender_RenderView"))) {
        target = render_view;
        is_render_view = true;
    } else if (void* override_view = reinterpret_cast<void*>(context.patterns().address("CViewRender_OverrideView"))) {
        target = override_view;
        is_render_view = false;
    }
    if (target == nullptr || target == g_tried_view_target) {
        return;
    }
    g_tried_view_target = target;
    if (is_render_view) {
        g_render_view_original = core::HookManager::instance().add<RenderViewFn>(
            "Game::RenderView", target, &render_view_hook);
        if (g_render_view_original != nullptr) {
            g_view_hooked = true;
        }
    } else {
        g_override_view_original = core::HookManager::instance().add<OverrideViewFn>(
            "Game::OverrideView", target, &override_view_hook);
        if (g_override_view_original != nullptr) {
            g_view_hooked = true;
        }
    }
    if (!g_view_hooked) {
        log::warn("game hooks: failed to hook CViewRender view function");
    }
}

} // namespace

void install_game_hooks() {
    sdk::Context::instance().refresh_interfaces();
    try_install_create_move();
    try_install_view();
    try_install_view_angles();
}

void ensure_game_hooks() {
    if (g_create_move_hooked && g_view_angles_hooked && g_view_hooked) {
        return;
    }
    static unsigned long long last_attempt = 0;
    const unsigned long long now = GetTickCount64();
    if (now - last_attempt < 500) {
        return;
    }
    last_attempt = now;
    if (sdk::Context::instance().refresh_interfaces()) {
        log::info("game hooks: interface slot became available, retrying hooks");
    }
    try_install_view();
    try_install_view_angles();
    try_install_create_move();
}

void remove_game_hooks() {
    auto& hooks = core::HookManager::instance();
    hooks.remove("Game::CreateMove");
    hooks.remove("Engine::SetViewAngles");
    hooks.remove("Game::RenderView");
    hooks.remove("Game::OverrideView");
    g_create_move_original = nullptr;
    g_get_view_angles = nullptr;
    g_set_view_angles_original = nullptr;
    g_render_view_original = nullptr;
    g_override_view_original = nullptr;
    g_local_player_slot = nullptr;
    g_tried_create_move_target = nullptr;
    g_tried_view_angles_target = nullptr;
    g_tried_view_target = nullptr;
    g_create_move_hooked = false;
    g_view_angles_hooked = false;
    g_view_hooked = false;
    g_have_last_view_angles = false;
    g_last_view_angles = {};
    g_was_menu_open = false;
    features::Camera::instance().reset();
    features::Chams::instance().reset();
    features::Xray::instance().reset();
}

} // namespace sinewave::hooks
