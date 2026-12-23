#include "core/preview_capture.h"

#include "core/log.hpp"

#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <cmath>

namespace
{
    constexpr UINT kPreviewWidth = 230;
    constexpr UINT kPreviewHeight = 270;

    IDirect3DDevice9*       device = nullptr;
    LPDIRECT3DTEXTURE9      preview_tex = nullptr;
    LPDIRECT3DSURFACE9      preview_surface = nullptr;
    bool                    failed_logged = false;

    std::atomic<bool>       submitted_visible{false};
    std::atomic<bool>       capture_this_frame{false};
    std::atomic<int>        submitted_x{0};
    std::atomic<int>        submitted_y{0};
    std::atomic<int>        submitted_w{0};
    std::atomic<int>        submitted_h{0};

    void release_target()
    {
        if (preview_surface != nullptr)
        {
            preview_surface->Release();
            preview_surface = nullptr;
        }
        if (preview_tex != nullptr)
        {
            preview_tex->Release();
            preview_tex = nullptr;
        }
    }

    bool ensure_target()
    {
        if (preview_tex != nullptr && preview_surface != nullptr)
            return true;
        if (device == nullptr)
            return false;

        release_target();
        if (FAILED(device->CreateTexture(kPreviewWidth, kPreviewHeight, 1, D3DUSAGE_RENDERTARGET,
                                         D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &preview_tex, nullptr)) ||
            preview_tex == nullptr)
        {
            if (!failed_logged)
            {
                failed_logged = true;
                sinewave::log::warn("preview capture: CreateTexture failed");
            }
            release_target();
            return false;
        }
        if (FAILED(preview_tex->GetSurfaceLevel(0, &preview_surface)) || preview_surface == nullptr)
        {
            release_target();
            return false;
        }
        return true;
    }

    void on_capture(const ImDrawList*, const ImDrawCmd*)
    {
        if (device == nullptr || !ensure_target())
            return;

        const int x = submitted_x.load(std::memory_order_relaxed);
        const int y = submitted_y.load(std::memory_order_relaxed);
        const int w = submitted_w.load(std::memory_order_relaxed);
        const int h = submitted_h.load(std::memory_order_relaxed);
        if (w <= 0 || h <= 0)
            return;

        IDirect3DSurface9* backbuffer = nullptr;
        if (FAILED(device->GetRenderTarget(0, &backbuffer)) || backbuffer == nullptr)
            return;

        D3DSURFACE_DESC desc{};
        if (FAILED(backbuffer->GetDesc(&desc)))
        {
            backbuffer->Release();
            return;
        }

        // Submitted coordinates are in ImGui display space; map them to actual
        // backbuffer pixels (DPI / fullscreen scaling can differ).
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        float scale_x = 1.0f;
        float scale_y = 1.0f;
        if (display.x > 1.f && display.y > 1.f) {
            scale_x = static_cast<float>(desc.Width) / display.x;
            scale_y = static_cast<float>(desc.Height) / display.y;
        }
        const int px = static_cast<int>(std::lround(x * scale_x));
        const int py = static_cast<int>(std::lround(y * scale_y));
        const int pw = static_cast<int>(std::lround(w * scale_x));
        const int ph = static_cast<int>(std::lround(h * scale_y));

        RECT src{};
        src.left = std::clamp(px, 0, static_cast<int>(desc.Width));
        src.top = std::clamp(py, 0, static_cast<int>(desc.Height));
        src.right = std::clamp(px + pw, 0, static_cast<int>(desc.Width));
        src.bottom = std::clamp(py + ph, 0, static_cast<int>(desc.Height));
        if (src.right <= src.left || src.bottom <= src.top)
        {
            backbuffer->Release();
            return;
        }

        const HRESULT hr = device->StretchRect(backbuffer, &src, preview_surface, nullptr, D3DTEXF_LINEAR);
        if (FAILED(hr) && !failed_logged)
        {
            failed_logged = true;
            sinewave::log::warn("preview capture: StretchRect failed (hr=0x{:08x})", static_cast<uint32_t>(hr));
        }
        backbuffer->Release();
    }
}

namespace preview_capture
{
    void initialize(IDirect3DDevice9* d)
    {
        if (device != d)
        {
            release_target();
            device = d;
            failed_logged = false;
        }
    }

    void shutdown()
    {
        release_target();
        device = nullptr;
        failed_logged = false;
    }

    void invalidate()
    {
        release_target();
        failed_logged = false;
    }

    void reset_submission()
    {
        capture_this_frame.store(false, std::memory_order_relaxed);
    }

    void submit_panel(bool visible, int x, int y, int w, int h)
    {
        submitted_x.store(x, std::memory_order_relaxed);
        submitted_y.store(y, std::memory_order_relaxed);
        submitted_w.store(w, std::memory_order_relaxed);
        submitted_h.store(h, std::memory_order_relaxed);
        submitted_visible.store(visible, std::memory_order_relaxed);
        if (visible)
            capture_this_frame.store(true, std::memory_order_relaxed);
    }

    bool capture(ImDrawList* background)
    {
        if (background == nullptr || device == nullptr)
            return false;
        if (!capture_this_frame.load(std::memory_order_relaxed) ||
            !submitted_visible.load(std::memory_order_relaxed))
            return false;
        background->AddCallback(on_capture, nullptr);
        return true;
    }

    ImTextureID texture_id()
    {
        if (!ensure_target())
            return (ImTextureID)0;
        return (ImTextureID)(intptr_t)preview_tex;
    }

    PanelTarget panel_target()
    {
        PanelTarget target;
        target.visible = submitted_visible.load(std::memory_order_relaxed);
        target.x = submitted_x.load(std::memory_order_relaxed);
        target.y = submitted_y.load(std::memory_order_relaxed);
        target.w = submitted_w.load(std::memory_order_relaxed);
        target.h = submitted_h.load(std::memory_order_relaxed);
        return target;
    }
}
