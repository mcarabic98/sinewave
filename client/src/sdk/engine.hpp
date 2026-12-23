#pragma once

#include <string>

namespace sinewave::sdk {

struct PlayerInfo {
    char name[128]{};
    int user_id = 0;
    char guid[33]{};
    unsigned int friends_id = 0;
    char friends_name[128]{};
    bool fake_player = false;
    bool is_hltv = false;
    unsigned int custom_files[4]{};
    unsigned char files_downloaded = 0;
};

// Thin wrappers around IVEngineClient (GMod64 vtable layout).
bool engine_in_game();
bool engine_taking_screenshot();
void engine_client_cmd(const char* command);
int engine_local_player_index();
int engine_max_clients();
bool engine_get_player_info(int index, PlayerInfo& out);
std::string engine_level_name();
float engine_ping_ms();
void engine_get_screen_size(int& width, int& height);

} // namespace sinewave::sdk
