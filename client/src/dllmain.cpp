#include <windows.h>

#include <atomic>
#include <cstdio>

#include "core/config.hpp"
#include "core/hooks.hpp"
#include "core/log.hpp"
#include "features/feature.hpp"
#include "features/registry.hpp"
#include "hooks/game_hooks.hpp"
#include "render/overlay.hpp"
#include "sdk/context.hpp"

#ifndef SINEWAVE_VERSION
#define SINEWAVE_VERSION "0.1.0"
#endif

namespace sinewave {
namespace {

std::atomic<bool> g_initialized{false};
HANDLE g_init_thread = nullptr;

void initialize() {
    log::initialize();
    log::info("================================================");
    log::info("sinewave client v{} starting (built {} {})", SINEWAVE_VERSION, __DATE__, __TIME__);

    const bool config_ok = core::Config::instance().load();
    log::info("config load: {}", config_ok ? "ok" : "failed (defaults)");

    if (!core::HookManager::instance().initialize()) {
        log::error("hook manager initialization failed; detours will be unavailable");
    }

    const bool sdk_ok = sdk::Context::instance().initialize();
    log::info("sdk initialization: {}", sdk_ok ? "complete" : "partial");

    features::register_builtin_features();
    features::FeatureManager::instance().load();
    hooks::install_game_hooks();

    if (!render::Overlay::instance().initialize()) {
        log::error("overlay initialization failed; menu will not be available");
    }

    g_initialized.store(true);
    log::info("sinewave client initialized");
}

void shutdown() {
    if (!g_initialized.exchange(false)) {
        return;
    }
    log::info("sinewave client shutting down");
    hooks::remove_game_hooks();
    render::Overlay::instance().shutdown();
    features::FeatureManager::instance().save();
    sdk::Context::instance().shutdown();
    core::HookManager::instance().shutdown();
    log::info("sinewave client stopped");
    log::shutdown();
}

DWORD WINAPI init_thread_proc(LPVOID) {
    initialize();
    return 0;
}

} // namespace
} // namespace sinewave

// Optional clean teardown entry point for injectors. Call from a thread other
// than the game's render thread, then FreeLibrary the module.
extern "C" __declspec(dllexport) void __stdcall SinewaveShutdown() {
    sinewave::shutdown();
}

extern "C" __declspec(dllexport) const char* __stdcall SinewaveVersion() {
    return SINEWAVE_VERSION;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(module);
        sinewave::g_init_thread = CreateThread(nullptr, 0, &sinewave::init_thread_proc, nullptr, 0, nullptr);
        if (sinewave::g_init_thread == nullptr) {
            // Nothing has been initialized yet, so there is nothing to undo.
            return FALSE;
        }
        break;
    case DLL_PROCESS_DETACH:
        // If reserved != nullptr the process is exiting and the loader lock is
        // held; doing teardown here is unsafe. Graceful unload is expected to
        // call SinewaveShutdown() before unloading the module.
        (void)reserved;
        break;
    default:
        break;
    }
    return TRUE;
}
