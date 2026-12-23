#pragma once

#include <string>

namespace sinewave::sdk {

// Queries the client-side GMod Lua state for per-player admin status.
// GMod exposes player rank through the replicated "UserGroup" NWString and
// Player:IsAdmin(); both are only reachable through the Lua API.
class GmodLua {
public:
    static GmodLua& instance();

    void shutdown();

    struct WeaponInfo {
        std::string class_name;
        std::string hold_type;
        std::string round;
        float spread = 0.f;
        float iron_accuracy = 0.f;
        float kick_up = 0.f;
        float kick_down = 0.f;
        float kick_horizontal = 0.f;
        float rpm = 0.f;
        int num_shots = 0;
    };

    struct EspInfo {
        bool valid = false;
        bool dormant = false;
        bool god_mode = false;
        unsigned int flags = 0;
        std::string name;
        std::string weapon;
        std::string group;
        int armor = 0;
    };

    struct HudInfo {
        bool valid = false;
        std::string nick;
        std::string server;
    };

    bool is_admin(int entity_index);
    std::string user_group(int entity_index);
    WeaponInfo active_weapon_info(int player_index);
    EspInfo esp_info(int entity_index);
    HudInfo hud_info(int player_index);
    // Runs a clientside Lua chunk on the game main thread (no return value).
    bool exec(const std::string& code);

private:
    GmodLua() = default;

    struct CacheEntry {
        unsigned long long checked_ms = 0;
        bool admin = false;
        std::string group;

        unsigned long long esp_checked_ms = 0;
        bool esp_ok = false;
        EspInfo esp;

        unsigned long long hud_checked_ms = 0;
        bool hud_ok = false;
        HudInfo hud;
    };

    bool ensure_initialized();
    bool query_player(int entity_index);
    bool query_esp_info(int entity_index);
    bool query_hud_info(int player_index);

    using GetTopFn = int(__cdecl*)(void*);
    using SetTopFn = void(__cdecl*)(void*, int);
    using LoadStringFn = int(__cdecl*)(void*, const char*);
    using PCallFn = int(__cdecl*)(void*, int, int, int);
    using ToLStringFn = const char*(__cdecl*)(void*, int, size_t*);

    static constexpr int kCacheSize = 4096;

    void* state_ = nullptr;
    GetTopFn get_top_ = nullptr;
    SetTopFn set_top_ = nullptr;
    LoadStringFn load_string_ = nullptr;
    PCallFn pcall_ = nullptr;
    ToLStringFn to_lstring_ = nullptr;

    bool failed_ = false;
    CacheEntry cache_[kCacheSize];
};

} // namespace sinewave::sdk
