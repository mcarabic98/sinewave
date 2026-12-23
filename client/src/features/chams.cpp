#include "features/chams.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "sdk/context.hpp"
#include "sdk/engine.hpp"
#include "sdk/entity.hpp"
#include "sdk/entity_list.hpp"
#include "sdk/gmod_lua.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace sinewave::features {
namespace {

std::string lowercase(std::string value) {
    for (char& c : value) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value;
}

bool is_player_class(const std::string& lower_name) {
    static constexpr const char* kSuffix = "player";
    constexpr size_t kSuffixLength = 6;
    if (lower_name.size() < kSuffixLength) {
        return false;
    }
    return lower_name.compare(lower_name.size() - kSuffixLength, kSuffixLength, kSuffix) == 0;
}

void color_components(ImU32 color, int& r, int& g, int& b) {
    r = (color >> IM_COL32_R_SHIFT) & 0xFF;
    g = (color >> IM_COL32_G_SHIFT) & 0xFF;
    b = (color >> IM_COL32_B_SHIFT) & 0xFF;
}

// Chams are drawn as an overlay after the normal opaque pass. The original
// models are never hidden, so their animation, bone setup and camera tracking
// stay untouched. The viewmodel is overlaid separately in PostDrawViewModel so
// it gets the real material override instead of only a color modulation.
const char* kChamsHookLua =
    "if not _G.__sw_chams_hook then "
    "_G.__sw_chams_hook=true "
    "_G.__sw_chams_on=false "
    "_G.__sw_chams_hands=false "
    "_G.__sw_chams_ids=_G.__sw_chams_ids or {} "
    "local mat=nil "
    "local function getmat() "
    "if not mat then "
    "mat=CreateMaterial('sinewave_chams','VertexLitGeneric',{['$basetexture']='vgui/white',['$model']=1,['$vertexcolor']=1,['$vertexalpha']=1,['$nocull']=1,['$ignorez']=0,['$nolod']=1}) "
    "end "
    "return mat "
    "end "
    "getmat() "
    "hook.Add('PostDrawOpaqueRenderables','sinewave_chams',function() "
    "if not _G.__sw_chams_on then return end "
    "local ids=_G.__sw_chams_ids or {} "
    "local m=getmat() "
    "if not m then return end "
    "for idx,info in pairs(ids) do "
    "local e=Entity(idx) "
    "if IsValid(e) then "
    "render.MaterialOverride(m) "
    "render.SetColorModulation(info.r,info.g,info.b) "
    "render.SetBlend(1) "
    "pcall(e.DrawModel,e) "
    "end "
    "end "
    "render.MaterialOverride(nil) "
    "render.SetColorModulation(1,1,1) "
    "render.SetBlend(1) "
    "end) "
    "hook.Add('PreDrawViewModel','sinewave_chams_vm_pre',function(vm,ply,weapon,flags) "
    "if not _G.__sw_chams_hands or _G.__sw_hide_vm then return end "
    "local info=_G.__sw_chams_hand_info "
    "if not info then return end "
    "local m=getmat() "
    "if not m then return end "
    "render.MaterialOverride(m) "
    "render.SetColorModulation(info.r,info.g,info.b) "
    "render.SetBlend(1) "
    "end) "
    "hook.Add('PostDrawViewModel','sinewave_chams_vm_post',function(vm,ply,weapon,flags) "
    "render.MaterialOverride(nil) "
    "render.SetColorModulation(1,1,1) "
    "render.SetBlend(1) "
    "end) "
    "hook.Add('PreDrawPlayerHands','sinewave_chams_hands_pre',function(hands,vm,ply) "
    "if not _G.__sw_chams_hands or _G.__sw_hide_vm then return end "
    "local info=_G.__sw_chams_hand_info "
    "if not info then return end "
    "local m=getmat() "
    "if not m then return end "
    "render.MaterialOverride(m) "
    "render.SetColorModulation(info.r,info.g,info.b) "
    "render.SetBlend(1) "
    "end) "
    "hook.Add('PostDrawPlayerHands','sinewave_chams_hands_post',function(hands,vm,ply) "
    "render.MaterialOverride(nil) "
    "render.SetColorModulation(1,1,1) "
    "render.SetBlend(1) "
    "end) "
    "end";

struct ChamsImpl {
    bool hook_installed = false;
    bool was_enabled = false;
    bool logged_failure = false;
    std::string last_script;
    std::string hands_state;

    bool exec_lua(const std::string& script) {
        if (script.empty()) {
            return true;
        }
        if (!sdk::GmodLua::instance().exec(script)) {
            if (!logged_failure) {
                logged_failure = true;
                log::warn("chams: lua script failed");
            }
            return false;
        }
        return true;
    }

    bool ensure_hook() {
        if (hook_installed) {
            return true;
        }
        if (!exec_lua(kChamsHookLua)) {
            return false;
        }
        hook_installed = true;
        return true;
    }

    void apply_hands(const std::string& key, ImU32 color) {
        if (hands_state == key) {
            return;
        }
        int r = 255, g = 255, b = 255;
        color_components(color, r, g, b);
        char code[384];
        std::snprintf(code, sizeof(code),
            "_G.__sw_chams_hands=true "
            "_G.__sw_chams_hand_info={r=%.4f,g=%.4f,b=%.4f}",
            r / 255.f, g / 255.f, b / 255.f);
        if (exec_lua(code)) {
            hands_state = key;
        }
    }

    void restore_hands() {
        if (hands_state.empty()) {
            return;
        }
        exec_lua("_G.__sw_chams_hands=false _G.__sw_chams_hand_info=nil");
        hands_state.clear();
    }

    void disable() {
        if (was_enabled) {
            exec_lua("_G.__sw_chams_on=false _G.__sw_chams_ids={}");
        }
        restore_hands();
        was_enabled = false;
        last_script.clear();
    }

    void on_create_move(void* local_player) {
        (void)local_player;
        const esp_page::state& s = gui::features().esp;
        const bool bypass_shot = gui::features().misc.screengrab_bypass && sdk::engine_taking_screenshot();
        const bool any = s.chams && !bypass_shot;
        if (!any) {
            disable();
            return;
        }
        if (!ensure_hook()) {
            return;
        }

        sdk::ClientEntityList list(sdk::Context::instance().interfaces().entity_list);
        if (!list.valid()) {
            return;
        }
        const int local_index = sdk::engine_local_player_index();
        const int highest = list.highest_entity_index();
        const int limit = std::min(highest, sdk::kMaxEntityIndex);

        std::string script;
        script.reserve(4096);
        script += "_G.__sw_chams_on=true _G.__sw_chams_ids={";
        int count = 0;
        for (int i = 1; i <= limit && count < 96; ++i) {
            if (i == local_index) {
                continue;
            }
            const char* raw = list.network_class_name(i);
            if (raw == nullptr) {
                continue;
            }
            const std::string cls = lowercase(raw);
            if (cls.find("world") != std::string::npos || cls.find("resource") != std::string::npos ||
                cls == "cbaseentity" || cls.find("viewmodel") != std::string::npos) {
                continue;
            }
            void* ptr = list.get_client_entity(i);
            if (ptr == nullptr) {
                continue;
            }
            int kind = 2;
            if (is_player_class(cls)) {
                kind = 0;
            } else if (cls.find("npc") != std::string::npos || cls.find("nextbot") != std::string::npos) {
                kind = 1;
            } else {
                const sdk::Entity entity(ptr);
                const int owner = entity.owner_handle();
                if (owner != 0 && owner != -1) {
                    continue;
                }
                if (!s.chams_entities) {
                    continue;
                }
            }

            const bool selected =
                (kind == 0 && s.chams_players) ||
                (kind == 1 && s.chams_npcs) ||
                (kind == 2 && s.chams_entities);
            if (!s.chams || !selected) {
                continue;
            }
            int r = 255, g = 255, b = 255;
            color_components(s.chams_color, r, g, b);
            char entry[128];
            std::snprintf(entry, sizeof(entry),
                          "[%d]={r=%.4f,g=%.4f,b=%.4f},",
                          i, r / 255.f, g / 255.f, b / 255.f);
            script += entry;
            ++count;
        }
        script += "}";

        if (script != last_script) {
            if (exec_lua(script)) {
                last_script = script;
            }
        }
        was_enabled = true;

        if (s.chams && s.chams_hands) {
            char key[32];
            std::snprintf(key, sizeof(key), "%u", static_cast<unsigned>(s.chams_color));
            apply_hands(key, s.chams_color);
        } else {
            restore_hands();
        }
    }

    void reset() {
        disable();
    }
};

ChamsImpl& chams_impl() {
    static ChamsImpl impl;
    return impl;
}

} // namespace

Chams& Chams::instance() {
    static Chams chams;
    return chams;
}

void Chams::on_create_move(void* local_player) {
    chams_impl().on_create_move(local_player);
}

void Chams::reset() {
    chams_impl().reset();
}

} // namespace sinewave::features
