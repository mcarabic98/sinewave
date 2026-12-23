// ================================================================================
// Menu framework texture storage, adapted to the client's Direct3D 9 overlay.
// ================================================================================

#pragma once
#include "imgui.h"

#include <cstddef>

struct IDirect3DDevice9;

struct texture
{
    ImTextureID id     = 0;
    int         width  = 0;
    int         height = 0;

    explicit operator bool() const { return id != 0; }
};

namespace textures
{
    void initialize(IDirect3DDevice9* device);
    void release_all();

    texture load(const char* asset);
    texture load_from_memory(const unsigned char* data, size_t size);
    void release(texture& tex);
}
