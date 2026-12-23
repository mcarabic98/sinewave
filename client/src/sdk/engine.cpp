#include "sdk/engine.hpp"

#include "sdk/context.hpp"
#include "sdk/vcall.hpp"

#include <algorithm>
#include <cstring>

namespace sinewave::sdk {
namespace {

void* engine() {
    return Context::instance().interfaces().engine_client;
}

} // namespace

bool engine_in_game() {
    void* e = engine();
    if (e == nullptr) {
        return false;
    }
    using Fn = bool(__fastcall*)(void*);
    return vcall<Fn>(e, 26);
}

bool engine_taking_screenshot() {
    void* e = engine();
    if (e == nullptr) {
        return false;
    }
    using Fn = bool(__fastcall*)(void*);
    return vcall<Fn>(e, 85);
}

void engine_client_cmd(const char* command) {
    void* e = engine();
    if (e == nullptr || command == nullptr) {
        return;
    }
    using Fn = void(__fastcall*)(void*, const char*);
    vcall<Fn>(e, 106, command);
}

int engine_local_player_index() {
    void* e = engine();
    if (e == nullptr) {
        return 0;
    }
    using Fn = int(__fastcall*)(void*);
    return vcall<Fn>(e, 12);
}

int engine_max_clients() {
    void* e = engine();
    if (e == nullptr) {
        return 0;
    }
    using Fn = int(__fastcall*)(void*);
    return vcall<Fn>(e, 21);
}

bool engine_get_player_info(int index, PlayerInfo& out) {
    void* e = engine();
    if (e == nullptr || index <= 0) {
        return false;
    }
    out = {};
    using Fn = bool(__fastcall*)(void*, int, PlayerInfo*);
    return vcall<Fn>(e, 8, index, &out);
}

std::string engine_level_name() {
    void* e = engine();
    if (e == nullptr) {
        return {};
    }
    using Fn = const char*(__fastcall*)(void*);
    const char* name = vcall<Fn>(e, 51);
    return name != nullptr ? std::string(name) : std::string{};
}

float engine_ping_ms() {
    void* e = engine();
    if (e == nullptr) {
        return 0.0f;
    }
    using GetNetChannelFn = void*(__fastcall*)(void*);
    void* net = vcall<GetNetChannelFn>(e, 72);
    if (net == nullptr) {
        return 0.0f;
    }
    // INetChannel::GetAvgLatency(flow); flow 1 is the incoming direction.
    using AvgLatencyFn = float(__fastcall*)(void*, int);
    float seconds = 0.0f;
    if (vcall<AvgLatencyFn>(net, 9, 1) > 0.0f) {
        // GetLatency is not always updated; prefer average latency below.
    }
    seconds = vcall<AvgLatencyFn>(net, 10, 1);
    if (seconds <= 0.0f || seconds > 5.0f) {
        seconds = vcall<AvgLatencyFn>(net, 9, 1);
    }
    if (seconds <= 0.0f || seconds > 5.0f) {
        return 0.0f;
    }
    return std::clamp(seconds * 1000.0f, 0.0f, 1000.0f);
}

void engine_get_screen_size(int& width, int& height) {
    width = 0;
    height = 0;
    void* e = engine();
    if (e == nullptr) {
        return;
    }
    using Fn = void(__fastcall*)(void*, int*, int*);
    vcall<Fn>(e, 5, &width, &height);
}

} // namespace sinewave::sdk
