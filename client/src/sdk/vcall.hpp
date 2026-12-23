#pragma once

#include <cstddef>
#include <utility>

namespace sinewave::sdk {

// Virtual call helper. On x64 Windows every calling convention is the same
// register-based convention, so `Fn` simply takes the object pointer first.
// Example:
//   using GetLocalPlayerFn = int (__fastcall*)(void* self);
//   int local = vcall<GetLocalPlayerFn>(engine_client, 7);
template <typename Fn, typename... Args>
decltype(auto) vcall(const void* object, std::size_t index, Args&&... args) {
    auto** vtable = *reinterpret_cast<void***>(const_cast<void*>(object));
    auto fn = reinterpret_cast<Fn>(vtable[index]);
    return fn(const_cast<void*>(object), std::forward<Args>(args)...);
}

inline void* vtable_of(const void* object) {
    if (object == nullptr) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(object);
}

} // namespace sinewave::sdk
