#pragma once

#include "sdk/vcall.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace sinewave::sdk {

// CClientEntityList inherits CBaseEntityList (primary vtable at +0) and
// IClientEntityList (secondary subobject at +0x80028). The EntityList_global
// slot points at the primary object, so callers get the interface pointer after
// adding this RTTI-verified base offset (2026-12-14 build).
inline constexpr std::size_t kClientEntityListInterfaceOffset = 0x80028;
inline constexpr std::size_t kClientClassNetworkNameOffset = 0x10;
inline constexpr int kMaxEntityIndex = 0x1FFF;

// IClientEntityList subset with the stable Source 2013 vtable slots.
class ClientEntityList {
public:
    static constexpr std::size_t kVtGetClientNetworkable = 0;
    static constexpr std::size_t kVtGetClientEntity = 3;
    static constexpr std::size_t kVtGetClientEntityFromHandle = 4;
    static constexpr std::size_t kVtNumberOfEntities = 5;
    static constexpr std::size_t kVtGetHighestEntityIndex = 6;

    explicit ClientEntityList(void* pointer) : pointer_(pointer) {}

    bool valid() const { return pointer_ != nullptr; }
    void* raw() const { return pointer_; }

    void* get_client_networkable(int index) const {
        if (pointer_ == nullptr || index < 0 || index > kMaxEntityIndex) {
            return nullptr;
        }
        using Fn = void* (__fastcall*)(void*, int);
        return vcall<Fn>(pointer_, kVtGetClientNetworkable, index);
    }

    void* get_client_entity(int index) const {
        if (pointer_ == nullptr || index < 0 || index > kMaxEntityIndex) {
            return nullptr;
        }
        using Fn = void* (__fastcall*)(void*, int);
        return vcall<Fn>(pointer_, kVtGetClientEntity, index);
    }

    // IClientNetworkable::GetClientClass() returns a ClientClass whose network
    // name pointer lives at +0x10 (verified live: "CGMOD_Player", "CWeaponPhysGun").
    const char* network_class_name(int index) const {
        void* networkable = get_client_networkable(index);
        if (networkable == nullptr) {
            return nullptr;
        }
        using GetClientClassFn = void* (__fastcall*)(void*);
        void* client_class = vcall<GetClientClassFn>(networkable, 2);
        if (client_class == nullptr) {
            return nullptr;
        }
        const char* name = nullptr;
        std::memcpy(&name, static_cast<const char*>(client_class) + kClientClassNetworkNameOffset,
                    sizeof(name));
        return name;
    }

    // Handles encode the entity index in the low 14 bits; serial validation is
    // unnecessary for the live active-weapon/owner handles we resolve here.
    void* get_client_entity_from_handle(uint32_t handle) const {
        if (handle == 0 || handle == 0xFFFFFFFFu) {
            return nullptr;
        }
        const int index = static_cast<int>(handle & 0x3FFFu);
        if (index <= 0 || index > kMaxEntityIndex) {
            return nullptr;
        }
        return get_client_entity(index);
    }

    int number_of_entities(bool include_non_networkable) const {
        if (pointer_ == nullptr) {
            return 0;
        }
        using Fn = int (__fastcall*)(void*, bool);
        return vcall<Fn>(pointer_, kVtNumberOfEntities, include_non_networkable);
    }

    int highest_entity_index() const {
        if (pointer_ == nullptr) {
            return -1;
        }
        using Fn = int (__fastcall*)(void*);
        return vcall<Fn>(pointer_, kVtGetHighestEntityIndex);
    }

private:
    void* pointer_ = nullptr;
};

template <typename Fn>
void for_each_entity(void* entity_list, Fn&& callback) {
    ClientEntityList list(entity_list);
    if (!list.valid()) {
        return;
    }
    const int highest = list.highest_entity_index();
    for (int index = 1; index <= highest; ++index) {
        if (void* entity = list.get_client_entity(index); entity != nullptr) {
            callback(index, entity);
        }
    }
}

} // namespace sinewave::sdk
