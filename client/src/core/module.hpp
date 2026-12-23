#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sinewave {

struct ModuleInfo {
    std::string name;       // Base name, e.g. "client.dll"
    std::wstring path;      // Full NT path when available
    uintptr_t base = 0;
    size_t size = 0;

    bool contains(uintptr_t address, size_t length = 1) const {
        return base != 0 && address >= base && address + length <= base + size;
    }
};

// Walks the PEB loader list of the current process.
std::vector<ModuleInfo> list_modules();
std::optional<ModuleInfo> find_module(std::string_view name);

// Returns true when [address, address + size) lies in committed, readable memory.
bool is_readable_memory(uintptr_t address, size_t size);

} // namespace sinewave
