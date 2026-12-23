#include "sdk/gmod_lua.hpp"

#include "core/log.hpp"
#include "sdk/context.hpp"
#include "sdk/vcall.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace sinewave::sdk {

GmodLua& GmodLua::instance() {
    static GmodLua lua;
    return lua;
}

void GmodLua::shutdown() {
    state_ = nullptr;
    get_top_ = nullptr;
    set_top_ = nullptr;
    load_string_ = nullptr;
    pcall_ = nullptr;
    to_lstring_ = nullptr;
    failed_ = false;
    for (CacheEntry& entry : cache_) {
        entry = {};
    }
}

bool GmodLua::ensure_initialized() {
    void* lua_shared = Context::instance().interfaces().lua_shared;
    HMODULE module = GetModuleHandleW(L"lua_shared.dll");
    if (lua_shared == nullptr || module == nullptr) {
        return false;
    }

    if (state_ != nullptr) {
        // The client Lua state can be recreated across map transitions; make
        // sure we never call into a stale lua_State.
        using GetLuaInterfaceFn = void* (__fastcall*)(void*, unsigned char);
        void* iface = vcall<GetLuaInterfaceFn>(lua_shared, 6, static_cast<unsigned char>(0));
        void* current = nullptr;
        if (iface != nullptr) {
            std::memcpy(&current, static_cast<const char*>(iface) + 0x08, sizeof(current));
        }
        if (current == state_) {
            return true;
        }
        state_ = nullptr;
        for (CacheEntry& entry : cache_) {
            entry = {};
        }
    }
    if (failed_) {
        return false;
    }

    if (get_top_ == nullptr) {
        get_top_ = reinterpret_cast<GetTopFn>(reinterpret_cast<void*>(GetProcAddress(module, "lua_gettop")));
        set_top_ = reinterpret_cast<SetTopFn>(reinterpret_cast<void*>(GetProcAddress(module, "lua_settop")));
        load_string_ = reinterpret_cast<LoadStringFn>(
            reinterpret_cast<void*>(GetProcAddress(module, "luaL_loadstring")));
        pcall_ = reinterpret_cast<PCallFn>(reinterpret_cast<void*>(GetProcAddress(module, "lua_pcall")));
        to_lstring_ = reinterpret_cast<ToLStringFn>(
            reinterpret_cast<void*>(GetProcAddress(module, "lua_tolstring")));
        if (get_top_ == nullptr || set_top_ == nullptr || load_string_ == nullptr ||
            pcall_ == nullptr || to_lstring_ == nullptr) {
            failed_ = true;
            log::warn("gmod lua: required Lua C API exports are unavailable");
            return false;
        }
    }

    // ILuaShared::GetLuaInterface(realm) is vtable slot 6; realm 0 is the
    // client Lua state. CLuaInterface stores lua_State* at +0x08.
    using GetLuaInterfaceFn = void* (__fastcall*)(void*, unsigned char);
    void* iface = vcall<GetLuaInterfaceFn>(lua_shared, 6, static_cast<unsigned char>(0));
    if (iface == nullptr) {
        return false; // client Lua interface is not created yet
    }

    void* state = nullptr;
    std::memcpy(&state, static_cast<const char*>(iface) + 0x08, sizeof(state));
    if (state == nullptr) {
        return false;
    }

    const int top = get_top_(state);
    if (top < 0 || top > 100000) {
        failed_ = true;
        log::warn("gmod lua: client Lua state at {:#x} failed sanity check (top={})",
                  reinterpret_cast<uintptr_t>(state), top);
        return false;
    }

    state_ = state;
    log::info("gmod lua: client state ready ({:#x}, top={})", reinterpret_cast<uintptr_t>(state), top);
    return true;
}

bool GmodLua::query_player(int entity_index) {
    if (state_ == nullptr || entity_index <= 0 || entity_index >= kCacheSize) {
        return false;
    }

    char code[640];
    std::snprintf(code, sizeof(code),
                  "local p=Entity(%d) "
                  "if not IsValid(p) then return '0|invalid' end "
                  "local a=false "
                  "if p.IsAdmin then local ok,v=pcall(p.IsAdmin,p) if ok and v then a=true end end "
                  "local g='user' "
                  "if p.GetUserGroup then local ok,v=pcall(p.GetUserGroup,p) if ok and v then g=tostring(v) end end "
                  "return (a and '1|' or '0|')..g",
                  entity_index);

    const int top = get_top_(state_);
    if (load_string_(state_, code) != 0) {
        set_top_(state_, top);
        return false;
    }
    if (pcall_(state_, 0, 1, 0) != 0) {
        set_top_(state_, top);
        return false;
    }

    size_t length = 0;
    const char* result = to_lstring_(state_, -1, &length);
    bool ok = false;
    bool admin = false;
    std::string group;
    if (result != nullptr && length >= 3 && (result[0] == '0' || result[0] == '1') && result[1] == '|') {
        admin = result[0] == '1';
        group.assign(result + 2, length - 2);
        ok = true;
    }
    set_top_(state_, top);

    if (ok) {
        CacheEntry& entry = cache_[entity_index];
        entry.checked_ms = GetTickCount64();
        entry.admin = admin;
        entry.group = std::move(group);
    }
    return ok;
}

bool GmodLua::is_admin(int entity_index) {
    return user_group(entity_index).empty() ? false : cache_[entity_index].admin;
}

std::string GmodLua::user_group(int entity_index) {
    if (entity_index <= 0 || entity_index >= kCacheSize) {
        return {};
    }
    CacheEntry& entry = cache_[entity_index];
    const unsigned long long now = GetTickCount64();
    if (entry.checked_ms == 0 || now - entry.checked_ms >= 2000) {
        if (!ensure_initialized() || !query_player(entity_index)) {
            return {};
        }
    }
    return entry.group;
}

bool GmodLua::query_esp_info(int entity_index) {
    if (state_ == nullptr || entity_index <= 0 || entity_index >= kCacheSize) {
        return false;
    }

    char code[2600];
    std::snprintf(code, sizeof(code),
                  "local e=Entity(%d) "
                  "if not IsValid(e) then return '0\\31\\31\\31\\31\\31\\31' end "
                  "local d='0' "
                  "if e.IsDormant then local ok,v=pcall(e.IsDormant,e) if ok and v then d='1' end end "
                  "local isp=false "
                  "if e.IsPlayer then local ok,v=pcall(e.IsPlayer,e) if ok and v then isp=true end end "
                  "local n='' "
                  "if isp then "
                  "if e.GetName then local ok,v=pcall(e.GetName,e) if ok and v then n=tostring(v) end end "
                  "if n=='' and e.Nick then local ok,v=pcall(e.Nick,e) if ok and v then n=tostring(v) end end "
                  "else "
                  "if e.GetName then local ok,v=pcall(e.GetName,e) if ok and v then n=tostring(v) end end "
                  "if n=='' and e.GetClass then local ok,v=pcall(e.GetClass,e) if ok and v then n=tostring(v) end end "
                  "end "
                  "local a='0' "
                  "if isp and e.Armor then local ok,v=pcall(e.Armor,e) if ok and v then a=tostring(math.floor(tonumber(v) or 0)) end end "
                  "local g='' "
                  "if isp and e.GetUserGroup then local ok,v=pcall(e.GetUserGroup,e) if ok and v then g=tostring(v) end end "
                  "local gdm='0' "
                  "if isp and e.HasGodMode then local ok,v=pcall(e.HasGodMode,e) if ok and v then gdm='1' end end "
                  "local fl='0' "
                  "if e.GetFlags then local ok,v=pcall(e.GetFlags,e) if ok and v then fl=tostring(math.floor(tonumber(v) or 0)) end end "
                  "local w='' "
                  "if e.GetActiveWeapon then "
                  "local ok,weapon=pcall(e.GetActiveWeapon,e) "
                  "if ok and IsValid(weapon) then "
                  "if weapon.GetPrintName then local ok2,v=pcall(weapon.GetPrintName,weapon) if ok2 and v then w=tostring(v) end end "
                  "if w~='' and w:sub(1,1)=='#' then "
                  "local phrase='' "
                  "if language and language.GetPhrase then "
                  "local ok3,v3=pcall(language.GetPhrase,w) if ok3 and v3 then phrase=tostring(v3) end "
                  "if phrase=='' or phrase==w then local ok4,v4=pcall(language.GetPhrase,w:sub(2)) if ok4 and v4 then phrase=tostring(v4) end end "
                  "end "
                  "if phrase~='' and phrase~=w and phrase~='#'..w then w=phrase else w='' end "
                  "end "
                  "if w=='' and weapon.GetClass then local ok2,v=pcall(weapon.GetClass,weapon) if ok2 and v then w=tostring(v) end end "
                  "end end "
                  "return d..'\\31'..n..'\\31'..w..'\\31'..a..'\\31'..g..'\\31'..gdm..'\\31'..fl",
                  entity_index);

    const int top = get_top_(state_);
    if (load_string_(state_, code) != 0) {
        set_top_(state_, top);
        return false;
    }
    if (pcall_(state_, 0, 1, 0) != 0) {
        set_top_(state_, top);
        return false;
    }

    size_t length = 0;
    const char* result = to_lstring_(state_, -1, &length);
    bool ok = false;
    EspInfo info;
    if (result != nullptr && length > 0) {
        const std::string_view raw(result, length);
        std::string_view parts[7];
        size_t start = 0;
        bool complete = true;
        for (int i = 0; i < 6; ++i) {
            const size_t separator = raw.find('\x1f', start);
            if (separator == std::string_view::npos) {
                complete = false;
                break;
            }
            parts[i] = raw.substr(start, separator - start);
            start = separator + 1;
        }
        if (complete) {
            parts[6] = raw.substr(start);
            info.dormant = !parts[0].empty() && parts[0][0] == '1';
            info.name.assign(parts[1]);
            info.weapon.assign(parts[2]);
            const std::string armor_text(parts[3]);
            info.armor = std::atoi(armor_text.c_str());
            info.group.assign(parts[4]);
            info.god_mode = !parts[5].empty() && parts[5][0] == '1';
            const std::string flags_text(parts[6]);
            info.flags = static_cast<unsigned int>(std::strtoul(flags_text.c_str(), nullptr, 10));
            info.valid = true;
            ok = true;
        }
    }
    set_top_(state_, top);

    if (ok) {
        CacheEntry& entry = cache_[entity_index];
        entry.esp_checked_ms = GetTickCount64();
        entry.esp_ok = true;
        entry.esp = std::move(info);
    }
    return ok;
}

bool GmodLua::query_hud_info(int player_index) {
    if (state_ == nullptr || player_index < 0) {
        return false;
    }

    char code[900];
    std::snprintf(code, sizeof(code),
                  "local p=Entity(%d) "
                  "local n='' "
                  "if IsValid(p) and p.Nick then local ok,v=pcall(p.Nick,p) if ok and v then n=tostring(v) end end "
                  "local s='' "
                  "if GetHostName then local ok,v=pcall(GetHostName) if ok and v then s=tostring(v) end end "
                  "return n..'\\31'..s",
                  player_index);

    const int top = get_top_(state_);
    if (load_string_(state_, code) != 0) {
        set_top_(state_, top);
        return false;
    }
    if (pcall_(state_, 0, 1, 0) != 0) {
        set_top_(state_, top);
        return false;
    }

    size_t length = 0;
    const char* result = to_lstring_(state_, -1, &length);
    HudInfo info;
    bool ok = false;
    if (result != nullptr && length > 0) {
        const std::string_view raw(result, length);
        const size_t separator = raw.find('\x1f');
        if (separator != std::string_view::npos) {
            info.nick.assign(raw.substr(0, separator));
            info.server.assign(raw.substr(separator + 1));
            info.valid = true;
            ok = true;
        }
    }
    set_top_(state_, top);

    if (ok && player_index > 0 && player_index < kCacheSize) {
        CacheEntry& entry = cache_[player_index];
        entry.hud_checked_ms = GetTickCount64();
        entry.hud_ok = true;
        entry.hud = std::move(info);
    }
    return ok;
}

GmodLua::HudInfo GmodLua::hud_info(int player_index) {
    if (player_index <= 0 || player_index >= kCacheSize) {
        return {};
    }
    CacheEntry& entry = cache_[player_index];
    const unsigned long long now = GetTickCount64();
    if (!entry.hud_ok || entry.hud_checked_ms == 0 || now - entry.hud_checked_ms >= 3000) {
        if (!ensure_initialized() || !query_hud_info(player_index)) {
            return entry.hud_ok ? entry.hud : HudInfo{};
        }
    }
    return entry.hud;
}

GmodLua::EspInfo GmodLua::esp_info(int entity_index) {
    if (entity_index <= 0 || entity_index >= kCacheSize) {
        return {};
    }
    CacheEntry& entry = cache_[entity_index];
    const unsigned long long now = GetTickCount64();
    if (!entry.esp_ok || entry.esp_checked_ms == 0 || now - entry.esp_checked_ms >= 500) {
        if (!ensure_initialized() || !query_esp_info(entity_index)) {
            return entry.esp_ok ? entry.esp : EspInfo{};
        }
    }
    return entry.esp;
}

bool GmodLua::exec(const std::string& code) {
    if (!ensure_initialized() || state_ == nullptr) {
        return false;
    }
    const int top = get_top_(state_);
    if (load_string_(state_, code.c_str()) != 0) {
        set_top_(state_, top);
        return false;
    }
    if (pcall_(state_, 0, 0, 0) != 0) {
        size_t length = 0;
        const char* error = to_lstring_(state_, -1, &length);
        if (error != nullptr && length > 0) {
            log::debug("gmod lua exec error: {}", std::string(error, length));
        }
        set_top_(state_, top);
        return false;
    }
    set_top_(state_, top);
    return true;
}

GmodLua::WeaponInfo GmodLua::active_weapon_info(int player_index) {
    WeaponInfo info;
    if (player_index <= 0 || player_index >= kCacheSize) {
        return info;
    }
    if (!ensure_initialized()) {
        return info;
    }

    char code[1800];
    std::snprintf(code, sizeof(code),
                  "local p=Entity(%d) "
                  "if not IsValid(p) then return '' end "
                  "local w=nil "
                  "if p.GetActiveWeapon then local ok,v=pcall(p.GetActiveWeapon,p) if ok then w=v end end "
                  "if not IsValid(w) then return '' end "
                  "local c,h='','' "
                  "if w.GetClass then local ok,v=pcall(w.GetClass,w) if ok and v then c=tostring(v) end end "
                  "if w.GetHoldType then local ok,v=pcall(w.GetHoldType,w) if ok and v then h=tostring(v) end end "
                  "local round,spread,iron,ku,kd,kh,rpm,ns='','0','0','0','0','0','0','0' "
                  "local t=nil "
                  "if w.GetTable then local ok,v=pcall(w.GetTable,w) if ok then t=v end end "
                  "if type(t)=='table' and type(t.Primary)=='table' then "
                  "round=tostring(t.Primary.Round or '') "
                  "spread=tostring(t.Primary.Spread or 0) "
                  "iron=tostring(t.Primary.IronAccuracy or 0) "
                  "ku=tostring(t.Primary.KickUp or 0) "
                  "kd=tostring(t.Primary.KickDown or 0) "
                  "kh=tostring(t.Primary.KickHorizontal or 0) "
                  "rpm=tostring(t.Primary.RPM or 0) "
                  "ns=tostring(t.Primary.NumShots or 0) "
                  "end "
                  "return c..'|'..h..'|'..round..'|'..spread..'|'..iron..'|'..ku..'|'..kd..'|'..kh..'|'..rpm..'|'..ns",
                  player_index);

    const int top = get_top_(state_);
    if (load_string_(state_, code) != 0) {
        set_top_(state_, top);
        return info;
    }
    if (pcall_(state_, 0, 1, 0) != 0) {
        set_top_(state_, top);
        return info;
    }

    size_t length = 0;
    const char* result = to_lstring_(state_, -1, &length);
    if (result != nullptr && length > 0) {
        const std::string_view raw(result, length);
        std::vector<std::string_view> fields;
        size_t start = 0;
        while (fields.size() < 10) {
            const size_t separator = raw.find('|', start);
            if (separator == std::string_view::npos) {
                fields.push_back(raw.substr(start));
                break;
            }
            fields.push_back(raw.substr(start, separator - start));
            start = separator + 1;
        }
        auto numeric = [&](size_t index) -> float {
            if (index >= fields.size()) {
                return 0.0f;
            }
            const std::string text(fields[index]);
            return std::strtof(text.c_str(), nullptr);
        };
        if (!fields.empty()) {
            info.class_name.assign(fields[0]);
        }
        if (fields.size() > 1) {
            info.hold_type.assign(fields[1]);
        }
        if (fields.size() > 2) {
            info.round.assign(fields[2]);
        }
        info.spread = numeric(3);
        info.iron_accuracy = numeric(4);
        info.kick_up = numeric(5);
        info.kick_down = numeric(6);
        info.kick_horizontal = numeric(7);
        info.rpm = numeric(8);
        if (fields.size() > 9) {
            const std::string shots(fields[9]);
            info.num_shots = std::atoi(shots.c_str());
        }
    }
    set_top_(state_, top);
    return info;
}

} // namespace sinewave::sdk
