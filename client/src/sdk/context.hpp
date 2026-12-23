#pragma once

#include "core/pattern.hpp"
#include "sdk/math.hpp"

#include <cstddef>
#include <cstdint>

namespace sinewave::sdk {

// CGlobalVars layout for GMod64 / Source 2013 (same layout RijiN uses):
// all timing values are 32-bit floats.
//   0x00 real_time, 0x04 frame_count, 0x08 absolute_frame_time,
//   0x0C curtime, 0x10 frame_time, 0x14 max_clients, 0x18 tick_count,
//   0x1C interval_per_tick, 0x20 interpolation_amount.
struct CGlobalVars {
    float real_time = 0.f;
    int frame_count = 0;
    float absolute_frame_time = 0.f;
    float curtime = 0.f;
    float frame_time = 0.f;
    int max_clients = 0;
    int tick_count = 0;
    float interval_per_tick = 0.f;
    float interpolation_amount = 0.f;
    int sim_ticks_this_frame = 0;
};

static_assert(offsetof(CGlobalVars, curtime) == 0x0C);
static_assert(offsetof(CGlobalVars, interval_per_tick) == 0x1C);

// Interfaces resolved from the scanner pattern catalog. The concrete vtable
// layouts are intentionally left to the feature modules that consume them.
struct Interfaces {
    void* input = nullptr;               // CInput* (CHLInput instance)
    void* client_mode = nullptr;         // ClientModeShared* (ClientModeGModNormal)
    CGlobalVars* globals = nullptr;      // CGlobalVars*
    void* view_render = nullptr;         // CViewRender*
    void* entity_list = nullptr;         // IClientEntityList*
    void* prediction = nullptr;          // CPrediction* (CGMODPrediction)
    void* game_movement = nullptr;       // IGameMovement* (CHL2GameMovement)
    void* client = nullptr;              // CHLClient* static object
    void* engine_client = nullptr;       // IEngineClient*
    void* model_render = nullptr;        // IVModelRender*
    void* model_info = nullptr;          // IVModelInfo*
    void* engine_trace = nullptr;        // IEngineTrace*
    void* cvar = nullptr;                // ICvar*
    void* surface = nullptr;             // ISurface* (CMatSystemSurface)
    void* panel = nullptr;               // IPanel* (vgui::VPanelWrapper)
    void* lua_shared = nullptr;          // ILuaShared*
    void* move_helper = nullptr;         // IMoveHelper*
    void* client_state = nullptr;        // CClientState* (static object in engine.dll)
    void* client_effect_head = nullptr;  // CClientEffectRegistration* (s_pHead value)

    // Addresses of global variables (not their values).
    void* prediction_random_seed_var = nullptr;
    void* prediction_player_var = nullptr;

    void* clc_move_vtable = nullptr;     // CLC_Move vtable address
};

// Code addresses resolved from the scanner pattern catalog.
struct Functions {
    void* cl_move = nullptr;                       // void __fastcall(float, bool)
    void* check_for_sequence_change = nullptr;     // void*(void*, void*, int, bool, bool)
    void* prediction_copy_transfer_data = nullptr; // function entry
    void* get_interpolation_time = nullptr;        // function entry
    void* cl_run_prediction = nullptr;             // function entry
    void* studio_get_bone_cache = nullptr;         // function entry
    void* isurface_start_drawing = nullptr;        // ISurface::StartDrawing
    void* isurface_finish_drawing = nullptr;       // ISurface::FinishDrawing
};

class Context {
public:
    static Context& instance();

    // Scans the modules, resolves all patterns and populates the interface table.
    bool initialize();
    void shutdown();

    // Re-dereferences pointer-slot interfaces that were null during startup
    // (e.g. ClientMode while the game was still in the main menu).
    bool refresh_interfaces();

    bool ready() const { return ready_; }

    const core::PatternStore& patterns() const { return patterns_; }
    const Interfaces& interfaces() const { return interfaces_; }
    const Functions& functions() const { return functions_; }

    // IVEngineClient::WorldToScreenMatrix() (vtable slot 36) returns a pointer
    // to the engine's current 4x4 row-major world-to-clip matrix.
    const float* world_to_screen_matrix() const;

private:
    core::PatternStore patterns_;
    Interfaces interfaces_{};
    Functions functions_{};
    bool ready_ = false;
};

} // namespace sinewave::sdk
