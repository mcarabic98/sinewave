#pragma once

#include "sdk/math.hpp"

#include <cstddef>

namespace sinewave::sdk {

// CUserCmd layout verified against CInput::CreateMove in client.dll (x64):
//   +0x00 command_number, +0x04 tick_count, +0x08 viewangles,
//   +0x14 forwardmove, +0x18 sidemove, +0x1c upmove, +0x20 buttons.
struct CUserCmd {
    int command_number = 0;
    int tick_count = 0;
    QAngle viewangles{};
    float forwardmove = 0.0f;
    float sidemove = 0.0f;
    float upmove = 0.0f;
    int buttons = 0;
    unsigned char impulse = 0;
    unsigned char pad0[3]{};
    int weapon_select = 0;
    int weapon_subtype = 0;
    int random_seed = 0;
    short mouse_x = 0;
    short mouse_y = 0;
    bool predicted = false;
};

static_assert(offsetof(CUserCmd, buttons) == 0x20);
static_assert(offsetof(CUserCmd, impulse) == 0x24);
static_assert(offsetof(CUserCmd, weapon_select) == 0x28);
static_assert(offsetof(CUserCmd, random_seed) == 0x30);
static_assert(offsetof(CUserCmd, mouse_x) == 0x34);
static_assert(offsetof(CUserCmd, predicted) == 0x38);

// Source in_buttons.h values.
inline constexpr int kInAttack = 1 << 0;
inline constexpr int kInJump = 1 << 1;
inline constexpr int kInForward = 1 << 3;
inline constexpr int kInBack = 1 << 4;
inline constexpr int kInMoveLeft = 1 << 9;
inline constexpr int kInMoveRight = 1 << 10;
inline constexpr int kInAttack2 = 1 << 11;

// Entity flags. Garry's Mod 64-bit shifts the upper flags relative to the
// classic Source SDK values (verified live through Lua: FL_FROZEN=64,
// FL_GODMODE=32768, FL_ONFIRE=268435456).
inline constexpr int kFlagOnGround = 1 << 0;
inline constexpr int kFlagFrozen = 1 << 6;
inline constexpr int kFlagAtControls = 1 << 7;
inline constexpr int kFlagGodMode = 1 << 15;
inline constexpr int kFlagOnFire = 1 << 28;

// Source MoveType_t values.
inline constexpr unsigned char kMoveTypeWalk = 2;
inline constexpr unsigned char kMoveTypeNoclip = 8;

} // namespace sinewave::sdk
