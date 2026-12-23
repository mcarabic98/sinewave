// ================================================================================
// Menu framework texture storage, adapted to the client's Direct3D 9 overlay.
// ================================================================================

#include "core/texture.h"
#include "core/asset_path.h"
#include "core/log.hpp"

#include "stb_image.h"

#include <windows.h>
#include <d3d9.h>

#include <cstring>
#include <vector>

namespace
{
    IDirect3DDevice9* device = nullptr;
    std::vector<LPDIRECT3DTEXTURE9> loaded;

    texture upload_rgba(const unsigned char* pixels, int width, int height)
    {
        if (device == nullptr || pixels == nullptr || width <= 0 || height <= 0)
            return {};

        // Dynamic default-pool textures work on both Direct3D 9 and 9Ex
        // (managed resources are rejected on 9Ex devices).
        LPDIRECT3DTEXTURE9 tex = nullptr;
        const HRESULT create_result = device->CreateTexture((UINT)width, (UINT)height, 1, D3DUSAGE_DYNAMIC,
                                                            D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex, nullptr);
        if (FAILED(create_result) || tex == nullptr)
        {
            sinewave::log::warn("menu texture: CreateTexture({}x{}) failed (hr=0x{:08x})", width, height,
                                static_cast<uint32_t>(create_result));
            return {};
        }

        D3DLOCKED_RECT locked{};
        if (FAILED(tex->LockRect(0, &locked, nullptr, D3DLOCK_DISCARD)))
        {
            tex->Release();
            return {};
        }

        for (int y = 0; y < height; ++y)
        {
            const unsigned char* src = pixels + (size_t)y * (size_t)width * 4u;
            unsigned char* dst = static_cast<unsigned char*>(locked.pBits) + (size_t)y * (size_t)locked.Pitch;
            for (int x = 0; x < width; ++x)
            {
                // stb_image gives RGBA; D3DFMT_A8R8G8B8 is BGRA in memory.
                dst[x * 4 + 0] = src[x * 4 + 2];
                dst[x * 4 + 1] = src[x * 4 + 1];
                dst[x * 4 + 2] = src[x * 4 + 0];
                dst[x * 4 + 3] = src[x * 4 + 3];
            }
        }
        tex->UnlockRect(0);

        loaded.push_back(tex);
        return { (ImTextureID)(intptr_t)tex, width, height };
    }
}

namespace textures
{
    void initialize(IDirect3DDevice9* d)
    {
        device = d;
    }

    void release_all()
    {
        for (LPDIRECT3DTEXTURE9 tex : loaded)
            if (tex != nullptr)
                tex->Release();
        loaded.clear();
    }

    texture load(const char* asset)
    {
        int width = 0, height = 0;
        unsigned char* pixels = stbi_load(asset_path(asset).c_str(), &width, &height, nullptr, 4);
        if (!pixels)
            return {};
        const texture result = upload_rgba(pixels, width, height);
        stbi_image_free(pixels);
        return result;
    }

    texture load_from_memory(const unsigned char* data, size_t size)
    {
        if (data == nullptr || size == 0)
            return {};
        int width = 0, height = 0;
        unsigned char* pixels = stbi_load_from_memory(data, (int)size, &width, &height, nullptr, 4);
        if (!pixels)
            return {};
        const texture result = upload_rgba(pixels, width, height);
        stbi_image_free(pixels);
        return result;
    }

    void release(texture& tex)
    {
        if (!tex)
            return;
        LPDIRECT3DTEXTURE9 raw = (LPDIRECT3DTEXTURE9)(intptr_t)tex.id;
        for (auto it = loaded.begin(); it != loaded.end(); ++it)
        {
            if (*it == raw)
            {
                loaded.erase(it);
                break;
            }
        }
        raw->Release();
        tex = {};
    }
}
