#include "core/hooks.hpp"

#include <windows.h>

#include <MinHook.h>

#include "core/log.hpp"

namespace sinewave::core {

HookManager& HookManager::instance() {
    static HookManager manager;
    return manager;
}

bool HookManager::initialize() {
    std::lock_guard lock(mutex_);
    if (initialized_) {
        return true;
    }
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) {
        log::error("MinHook initialize failed: {} ({})", MH_StatusToString(status), static_cast<int>(status));
        return false;
    }
    initialized_ = true;
    log::info("MinHook initialized");
    return true;
}

void HookManager::shutdown() {
    std::lock_guard lock(mutex_);
    if (!initialized_) {
        return;
    }
    MH_DisableHook(MH_ALL_HOOKS);
    for (const auto& hook : hooks_) {
        MH_RemoveHook(hook->target);
    }
    hooks_.clear();
    MH_Uninitialize();
    initialized_ = false;
    log::info("MinHook shut down");
}

bool HookManager::add_impl(std::string_view name, void* target, void* detour, void** original) {
    if (target == nullptr || detour == nullptr || original == nullptr) {
        log::error("hook '{}': invalid argument", name);
        return false;
    }

    std::lock_guard lock(mutex_);
    if (!initialized_) {
        log::error("hook '{}': hook manager is not initialized", name);
        return false;
    }

    MH_STATUS status = MH_CreateHook(target, detour, original);
    if (status != MH_OK) {
        log::error("hook '{}': MH_CreateHook({:#x}, {:#x}) failed: {} ({})",
                   name, reinterpret_cast<uintptr_t>(target), reinterpret_cast<uintptr_t>(detour),
                   MH_StatusToString(status), static_cast<int>(status));
        return false;
    }
    status = MH_EnableHook(target);
    if (status != MH_OK) {
        log::error("hook '{}': MH_EnableHook failed: {} ({})",
                   name, MH_StatusToString(status), static_cast<int>(status));
        MH_RemoveHook(target);
        return false;
    }

    auto entry = std::make_unique<HookEntry>();
    entry->name = std::string(name);
    entry->target = target;
    entry->detour = detour;
    entry->original = *original;
    entry->enabled = true;
    hooks_.push_back(std::move(entry));

    log::info("hooked '{}': {:#x} -> {:#x} (trampoline {:#x})", name,
              reinterpret_cast<uintptr_t>(target), reinterpret_cast<uintptr_t>(detour),
              reinterpret_cast<uintptr_t>(*original));
    return true;
}

bool HookManager::remove(std::string_view name) {
    std::lock_guard lock(mutex_);
    for (auto it = hooks_.begin(); it != hooks_.end(); ++it) {
        if (it->get()->name == name) {
            MH_DisableHook(it->get()->target);
            MH_RemoveHook(it->get()->target);
            hooks_.erase(it);
            return true;
        }
    }
    return false;
}

bool HookManager::enable(std::string_view name) {
    std::lock_guard lock(mutex_);
    for (auto it = hooks_.begin(); it != hooks_.end(); ++it) {
        if (it->get()->name == name) {
            if (!it->get()->enabled) {
                const MH_STATUS status = MH_EnableHook(it->get()->target);
                if (status != MH_OK) {
                    log::error("hook '{}': enable failed: {}", name, MH_StatusToString(status));
                    return false;
                }
                it->get()->enabled = true;
            }
            return true;
        }
    }
    return false;
}

bool HookManager::disable(std::string_view name) {
    std::lock_guard lock(mutex_);
    for (auto it = hooks_.begin(); it != hooks_.end(); ++it) {
        if (it->get()->name == name) {
            if (it->get()->enabled) {
                const MH_STATUS status = MH_DisableHook(it->get()->target);
                if (status != MH_OK) {
                    log::error("hook '{}': disable failed: {}", name, MH_StatusToString(status));
                    return false;
                }
                it->get()->enabled = false;
            }
            return true;
        }
    }
    return false;
}

void* HookManager::original(std::string_view name) const {
    std::lock_guard lock(mutex_);
    for (const auto& hook : hooks_) {
        if (hook->name == name) {
            return hook->original;
        }
    }
    return nullptr;
}

} // namespace sinewave::core
