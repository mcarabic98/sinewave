#pragma once

namespace sinewave::hooks {

// Installs game-function detours resolved from the pattern catalog (CL_Move,
// CheckForSequenceChange, PredictionCopy_TransferData, ...). Feature modules
// that need a detour should add it here so shutdown stays centralized.
void install_game_hooks();
// Retries hook installation for interfaces that were still null at startup
// (e.g. injected while the game was in the main menu). Safe to call per frame.
void ensure_game_hooks();
void remove_game_hooks();

// Current local player pointer resolved from CInput::CreateMove, or nullptr.
void* local_player();

} // namespace sinewave::hooks
