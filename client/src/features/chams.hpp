#pragma once

namespace sinewave::features {

// Client-side chams / xray implemented through the client GMod Lua state
// (CreateMaterial + Entity:SetMaterial/SetColor), driven from CreateMove.
class Chams {
public:
    static Chams& instance();
    void on_create_move(void* local_player);
    void reset();
};

} // namespace sinewave::features
