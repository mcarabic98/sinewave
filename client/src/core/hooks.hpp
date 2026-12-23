#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace sinewave::core {

struct HookEntry {
    std::string name;
    void* target = nullptr;
    void* detour = nullptr;
    void* original = nullptr;
    bool enabled = false;
};

// Thin wrapper around MinHook with named hooks and deterministic teardown.
class HookManager {
public:
    static HookManager& instance();

    bool initialize();
    void shutdown();

    // Creates and enables the detour. Returns the trampoline (call it to invoke
    // the original function), or nullptr on failure.
    template <typename Fn>
    Fn add(std::string_view name, void* target, Fn detour) {
        void* original = nullptr;
        if (!add_impl(name, target, reinterpret_cast<void*>(detour), &original)) {
            return nullptr;
        }
        return reinterpret_cast<Fn>(original);
    }

    bool remove(std::string_view name);
    bool enable(std::string_view name);
    bool disable(std::string_view name);
    void* original(std::string_view name) const;
    const std::vector<std::unique_ptr<HookEntry>>& hooks() const { return hooks_; }
    bool initialized() const { return initialized_; }

private:
    bool add_impl(std::string_view name, void* target, void* detour, void** original);

    mutable std::mutex mutex_;
    std::vector<std::unique_ptr<HookEntry>> hooks_;
    bool initialized_ = false;
};

} // namespace sinewave::core
