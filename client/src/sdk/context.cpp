#include "sdk/context.hpp"

#include "core/log.hpp"
#include "core/module.hpp"
#include "sdk/entity_list.hpp"
#include "sdk/netvars.hpp"

#include <cstring>

namespace sinewave::sdk {

Context& Context::instance() {
    static Context context;
    return context;
}

bool Context::initialize() {
    interfaces_ = {};
    functions_ = {};

    const bool all_resolved = patterns_.resolve_all();

    auto addr = [this](std::string_view name) -> uintptr_t {
        return patterns_.address(name);
    };

    // Pointer slots (PatternStore already dereferenced them).
    interfaces_.input = reinterpret_cast<void*>(addr("CInput_global"));
    interfaces_.client_mode = reinterpret_cast<void*>(addr("ClientMode_global"));
    interfaces_.globals = reinterpret_cast<CGlobalVars*>(addr("GlobalVars_global"));
    interfaces_.view_render = reinterpret_cast<void*>(addr("ViewRender_global"));
    // EntityList_global points at the CClientEntityList primary object; the
    // IClientEntityList vtable lives in the subobject at +0x80028.
    {
        const uintptr_t primary = addr("EntityList_global");
        interfaces_.entity_list = primary != 0
                                      ? reinterpret_cast<void*>(primary + kClientEntityListInterfaceOffset)
                                      : nullptr;
    }
    interfaces_.prediction = reinterpret_cast<void*>(addr("Prediction_global"));
    interfaces_.game_movement = reinterpret_cast<void*>(addr("GameMovement_global"));
    interfaces_.engine_client = reinterpret_cast<void*>(addr("EngineClient_global"));
    interfaces_.model_render = reinterpret_cast<void*>(addr("ModelRender_global"));
    interfaces_.model_info = reinterpret_cast<void*>(addr("ModelInfo_global"));
    interfaces_.engine_trace = reinterpret_cast<void*>(addr("EngineTrace_global"));
    interfaces_.cvar = reinterpret_cast<void*>(addr("Cvar_global"));
    interfaces_.surface = reinterpret_cast<void*>(addr("Surface_global"));
    interfaces_.panel = reinterpret_cast<void*>(addr("Panel_global"));
    interfaces_.lua_shared = reinterpret_cast<void*>(addr("LuaShared_global"));
    interfaces_.move_helper = reinterpret_cast<void*>(addr("IMoveHelper"));
    interfaces_.client_effect_head = reinterpret_cast<void*>(addr("CClientEffectRegistration_s_pHead"));

    // Static objects / vtables (target address is the object itself).
    interfaces_.client = reinterpret_cast<void*>(addr("CHLClient_instance"));
    interfaces_.client_state = reinterpret_cast<void*>(addr("CClientState"));
    interfaces_.clc_move_vtable = reinterpret_cast<void*>(addr("CLC_Move_vtable"));

    // Addresses of global variables.
    interfaces_.prediction_random_seed_var = reinterpret_cast<void*>(addr("predictionRandomSeed"));
    interfaces_.prediction_player_var = reinterpret_cast<void*>(addr("predictionPlayer"));

    // Function entries.
    functions_.cl_move = reinterpret_cast<void*>(addr("CL_Move"));
    functions_.check_for_sequence_change = reinterpret_cast<void*>(addr("CheckForSequenceChange"));
    functions_.prediction_copy_transfer_data = reinterpret_cast<void*>(addr("PredictionCopy_TransferData"));
    functions_.get_interpolation_time = reinterpret_cast<void*>(addr("GetInterpolationTime"));
    functions_.cl_run_prediction = reinterpret_cast<void*>(addr("CL_RunPrediction"));
    functions_.studio_get_bone_cache = reinterpret_cast<void*>(addr("Studio_GetBoneCache"));
    functions_.isurface_start_drawing = reinterpret_cast<void*>(addr("ISurface_StartDrawing"));
    functions_.isurface_finish_drawing = reinterpret_cast<void*>(addr("ISurface_FinishDrawing"));

    // Sanity check: a resolved interface must at least have a readable vtable pointer.
    const struct {
        const char* name;
        void* pointer;
    } checks[] = {
        {"input", interfaces_.input},
        {"client_mode", interfaces_.client_mode},
        {"globals", interfaces_.globals},
        {"view_render", interfaces_.view_render},
        {"entity_list", interfaces_.entity_list},
        {"prediction", interfaces_.prediction},
        {"game_movement", interfaces_.game_movement},
        {"client", interfaces_.client},
        {"engine_client", interfaces_.engine_client},
        {"model_render", interfaces_.model_render},
        {"model_info", interfaces_.model_info},
        {"engine_trace", interfaces_.engine_trace},
        {"cvar", interfaces_.cvar},
        {"surface", interfaces_.surface},
        {"panel", interfaces_.panel},
        {"lua_shared", interfaces_.lua_shared},
        {"client_state", interfaces_.client_state},
    };
    for (const auto& check : checks) {
        if (check.pointer != nullptr && !is_readable_memory(reinterpret_cast<uintptr_t>(check.pointer), sizeof(void*))) {
            log::warn("interface '{}' at {:#x} is not readable", check.name,
                      reinterpret_cast<uintptr_t>(check.pointer));
        }
    }

    ready_ = true;
    const size_t resolved = patterns_.resolved_count();
    const size_t total = patterns_.total_count();
    if (all_resolved) {
        log::info("sdk ready: {}/{} patterns resolved", resolved, total);
    } else {
        log::warn("sdk ready with gaps: {}/{} patterns resolved", resolved, total);
    }

    NetvarManager::instance().initialize(interfaces_.client);

    return all_resolved;
}

bool Context::refresh_interfaces() {
    bool recovered = false;
    auto refresh = [&](const char* name, void** field) {
        if (*field != nullptr) {
            return;
        }
        if (!patterns_.refresh_slot(name)) {
            return;
        }
        const uintptr_t value = patterns_.address(name);
        if (value == 0) {
            return;
        }
        *field = reinterpret_cast<void*>(value);
        recovered = true;
        log::info("sdk: recovered interface '{}' at {:#x}", name, value);
    };
    refresh("ClientMode_global", &interfaces_.client_mode);
    refresh("ViewRender_global", &interfaces_.view_render);
    refresh("CInput_global", &interfaces_.input);
    refresh("Prediction_global", &interfaces_.prediction);
    refresh("GameMovement_global", &interfaces_.game_movement);
    return recovered;
}

const float* Context::world_to_screen_matrix() const {
    if (interfaces_.engine_client == nullptr) {
        return nullptr;
    }
    auto** vtable = *reinterpret_cast<void***>(interfaces_.engine_client);
    if (vtable == nullptr || vtable[36] == nullptr) {
        return nullptr;
    }
    using WorldToScreenMatrixFn = const float* (__fastcall*)(void*);
    return reinterpret_cast<WorldToScreenMatrixFn>(vtable[36])(interfaces_.engine_client);
}

void Context::shutdown() {
    NetvarManager::instance().shutdown();
    interfaces_ = {};
    functions_ = {};
    patterns_ = core::PatternStore{};
    ready_ = false;
}

} // namespace sinewave::sdk
