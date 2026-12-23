// ================================================================================
// Menu backdrop blur (dual Kawase), adapted from Direct3D 11 to Direct3D 9.
// ================================================================================

#include "core/blur_renderer.h"
#include "core/log.hpp"

#include <windows.h>
#include <d3d9.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cstring>
#include <vector>

namespace
{
    constexpr int kMaxLevels = 5;
    constexpr int kMinLevels = 2;

    const char* shader_source = R"(
sampler2D source : register(s0);
float2 half_texel : register(c0);

struct vs_out
{
    float4 pos : POSITION;
    float2 uv  : TEXCOORD0;
};

vs_out vs_main(float4 pos : POSITION, float2 uv : TEXCOORD0)
{
    vs_out o;
    o.pos = pos;
    o.uv  = uv;
    return o;
}

float4 ps_down(float2 uv : TEXCOORD0) : COLOR0
{
    float4 sum = tex2D(source, uv) * 4.0;
    sum += tex2D(source, uv - half_texel);
    sum += tex2D(source, uv + half_texel);
    sum += tex2D(source, uv + float2(half_texel.x, -half_texel.y));
    sum += tex2D(source, uv + float2(-half_texel.x, half_texel.y));
    return float4(sum.rgb / 8.0, 1.0);
}

float4 ps_up(float2 uv : TEXCOORD0) : COLOR0
{
    float4 sum = tex2D(source, uv + float2(-half_texel.x * 2.0, 0.0));
    sum += tex2D(source, uv + float2(-half_texel.x, half_texel.y)) * 2.0;
    sum += tex2D(source, uv + float2(0.0, half_texel.y * 2.0));
    sum += tex2D(source, uv + float2(half_texel.x, half_texel.y)) * 2.0;
    sum += tex2D(source, uv + float2(half_texel.x * 2.0, 0.0));
    sum += tex2D(source, uv + float2(half_texel.x, -half_texel.y)) * 2.0;
    sum += tex2D(source, uv + float2(0.0, -half_texel.y * 2.0));
    sum += tex2D(source, uv + float2(-half_texel.x, -half_texel.y)) * 2.0;
    return float4(sum.rgb / 12.0, 1.0);
}
)";

    struct target
    {
        LPDIRECT3DTEXTURE9 tex     = nullptr;
        LPDIRECT3DSURFACE9 surface = nullptr;
        UINT               width   = 0;
        UINT               height  = 0;
    };

    struct view_vertex
    {
        float x, y, z, w;
        float u, v;
    };

    const D3DVERTEXELEMENT9 vertex_declaration[] = {
        { 0, 0,  D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END()
    };

    using D3DCompileFn = HRESULT (WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*,
                                           LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);

    HMODULE compiler_module = nullptr;
    D3DCompileFn compile_fn = nullptr;

    IDirect3DDevice9*         device   = nullptr;
    IDirect3DVertexShader9*   vs       = nullptr;
    IDirect3DPixelShader9*    ps_down  = nullptr;
    IDirect3DPixelShader9*    ps_up    = nullptr;
    IDirect3DVertexBuffer9*   vbuf     = nullptr;
    IDirect3DVertexDeclaration9* decl   = nullptr;
    bool                      pipeline_ready = false;
    bool                      pipeline_failed = false;
    bool                      targets_failed = false;
    bool                      capture_logged = false;
    bool                      capture_failed_logged = false;

    target scene;
    target levels[kMaxLevels];
    int    active_levels = 0;
    D3DFORMAT format     = D3DFMT_UNKNOWN;
    int    strength      = 4;
    UINT      last_width   = 0;
    UINT      last_height  = 0;
    D3DFORMAT last_format  = D3DFMT_UNKNOWN;

    // Textures retired during a frame stay alive until the next frame callback,
    // because the current frame's draw list may still reference them.
    std::vector<IUnknown*> retired;

    template <class T>
    void release(T*& p)
    {
        if (p != nullptr)
        {
            p->Release();
            p = nullptr;
        }
    }

    void release_retired()
    {
        for (IUnknown* p : retired)
            if (p != nullptr)
                p->Release();
        retired.clear();
    }

    void retire(target& t)
    {
        if (t.tex != nullptr)
            retired.push_back(t.tex);
        if (t.surface != nullptr)
            retired.push_back(t.surface);
        t = {};
    }

    void retire_targets()
    {
        retire(scene);
        for (target& t : levels)
            retire(t);
        active_levels = 0;
        format        = D3DFMT_UNKNOWN;
    }

    void release_targets_now()
    {
        release(scene.surface);
        release(scene.tex);
        scene = {};
        for (target& t : levels)
        {
            release(t.surface);
            release(t.tex);
            t = {};
        }
        active_levels = 0;
        format        = D3DFMT_UNKNOWN;
    }

    bool compile_shader(const char* entry, const char* profile, ID3DBlob** blob)
    {
        if (compile_fn == nullptr)
            return false;
        ID3DBlob* errors = nullptr;
        const HRESULT hr = compile_fn(shader_source, std::strlen(shader_source), "sinewave_blur", nullptr, nullptr,
                                      entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, blob, &errors);
        if (FAILED(hr))
        {
            const char* message = errors != nullptr ? static_cast<const char*>(errors->GetBufferPointer()) : "unknown error";
            sinewave::log::warn("blur shader '{}': {}", entry, message);
            release(errors);
            return false;
        }
        release(errors);
        return blob != nullptr && *blob != nullptr;
    }

    void release_pipeline()
    {
        release(vs);
        release(ps_down);
        release(ps_up);
        release(vbuf);
        release(decl);
        pipeline_ready = false;
    }

    bool create_pipeline()
    {
        if (device == nullptr)
            return false;

        if (compile_fn == nullptr)
        {
            compiler_module = LoadLibraryW(L"d3dcompiler_47.dll");
            if (compiler_module != nullptr)
                compile_fn = reinterpret_cast<D3DCompileFn>(GetProcAddress(compiler_module, "D3DCompile"));
        }
        if (compile_fn == nullptr)
        {
            sinewave::log::warn("blur: d3dcompiler_47!D3DCompile is unavailable");
            pipeline_failed = true;
            return false;
        }

        ID3DBlob* vs_blob   = nullptr;
        ID3DBlob* down_blob = nullptr;
        ID3DBlob* up_blob   = nullptr;
        bool ok = compile_shader("vs_main", "vs_3_0", &vs_blob) &&
                  compile_shader("ps_down", "ps_3_0", &down_blob) &&
                  compile_shader("ps_up", "ps_3_0", &up_blob);

        if (ok)
        {
            ok = SUCCEEDED(device->CreateVertexShader(static_cast<const DWORD*>(vs_blob->GetBufferPointer()), &vs)) && vs != nullptr &&
                 SUCCEEDED(device->CreatePixelShader(static_cast<const DWORD*>(down_blob->GetBufferPointer()), &ps_down)) && ps_down != nullptr &&
                 SUCCEEDED(device->CreatePixelShader(static_cast<const DWORD*>(up_blob->GetBufferPointer()), &ps_up)) && ps_up != nullptr;
        }
        release(vs_blob);
        release(down_blob);
        release(up_blob);

        if (ok)
        {
            ok = SUCCEEDED(device->CreateVertexBuffer(4 * sizeof(view_vertex), D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, 0,
                                                      D3DPOOL_DEFAULT, &vbuf, nullptr)) && vbuf != nullptr;
        }
        if (ok)
        {
            view_vertex* v = nullptr;
            if (SUCCEEDED(vbuf->Lock(0, 0, reinterpret_cast<void**>(&v), D3DLOCK_DISCARD)) && v != nullptr)
            {
                // Bottom-left, bottom-right, top-left, top-right (triangle strip).
                v[0] = { -1.f, -1.f, 0.f, 1.f, 0.f, 1.f };
                v[1] = {  1.f, -1.f, 0.f, 1.f, 1.f, 1.f };
                v[2] = { -1.f,  1.f, 0.f, 1.f, 0.f, 0.f };
                v[3] = {  1.f,  1.f, 0.f, 1.f, 1.f, 0.f };
                vbuf->Unlock();
            }
            else
            {
                ok = false;
            }
        }
        if (ok)
            ok = SUCCEEDED(device->CreateVertexDeclaration(vertex_declaration, &decl)) && decl != nullptr;

        if (!ok)
        {
            release_pipeline();
            pipeline_failed = true;
            sinewave::log::warn("blur: pipeline creation failed (shader or vertex buffer); using solid glass fallback");
            return false;
        }

        pipeline_ready  = true;
        pipeline_failed = false;
        return true;
    }

    bool ensure_pipeline()
    {
        if (pipeline_ready)
            return true;
        if (pipeline_failed)
            return false;
        return create_pipeline();
    }

    bool create_target(target& t, UINT width, UINT height, D3DFORMAT fmt)
    {
        if (FAILED(device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, fmt, D3DPOOL_DEFAULT,
                                         &t.tex, nullptr)) || t.tex == nullptr)
            return false;
        if (FAILED(t.tex->GetSurfaceLevel(0, &t.surface)) || t.surface == nullptr)
        {
            release(t.tex);
            return false;
        }
        t.width  = width;
        t.height = height;
        return true;
    }

    bool ensure_targets(UINT width, UINT height, D3DFORMAT wanted_format)
    {
        const int wanted = std::clamp(strength, kMinLevels, kMaxLevels);
        if (targets_failed)
            return false;
        if (scene.width == width && scene.height == height && format == wanted_format && active_levels == wanted)
            return true;

        retire_targets();
        format        = wanted_format;
        active_levels = wanted;

        bool ok = create_target(scene, width, height, wanted_format);
        UINT w = width, h = height;
        for (int i = 0; i < wanted && ok; ++i)
        {
            w = std::max(1u, w / 2);
            h = std::max(1u, h / 2);
            // Blur levels always carry an alpha channel (the down/up shaders
            // write alpha 1.0), even when the game backbuffer is X8R8G8B8.
            // Otherwise the UI samples alpha 0 and the frosted layer is invisible.
            ok = create_target(levels[i], w, h, D3DFMT_A8R8G8B8);
        }
        if (!ok)
        {
            retire_targets();
            targets_failed = true;
            sinewave::log::warn("blur: failed to create {}x{} targets; using solid glass fallback", width, height);
            return false;
        }
        capture_logged = false;
        capture_failed_logged = false;
        sinewave::log::info("blur: targets {}x{} backbuffer_fmt={} levels={}", width, height,
                            static_cast<int>(wanted_format), active_levels);
        return true;
    }

    void pass(IDirect3DPixelShader9* pixel_shader, const target& from, const target& to)
    {
        const float half[4] = { 0.5f / (float)from.width, 0.5f / (float)from.height, 0.f, 0.f };
        device->SetPixelShaderConstantF(0, half, 1);

        D3DVIEWPORT9 vp{};
        vp.X      = 0;
        vp.Y      = 0;
        vp.Width  = to.width;
        vp.Height = to.height;
        vp.MinZ   = 0.f;
        vp.MaxZ   = 1.f;
        device->SetViewport(&vp);
        device->SetRenderTarget(0, to.surface);
        device->SetPixelShader(pixel_shader);
        device->SetTexture(0, from.tex);
        device->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
    }

    void on_draw(const ImDrawList*, const ImDrawCmd*)
    {
        if (device == nullptr)
            return;

        release_retired();

        IDirect3DSurface9* backbuffer = nullptr;
        if (FAILED(device->GetRenderTarget(0, &backbuffer)) || backbuffer == nullptr)
            return;

        D3DSURFACE_DESC desc{};
        if (FAILED(backbuffer->GetDesc(&desc)) || desc.Width == 0 || desc.Height == 0)
        {
            release(backbuffer);
            return;
        }
        last_width = desc.Width;
        last_height = desc.Height;
        last_format = desc.Format;

        if (!ensure_pipeline() || !ensure_targets(desc.Width, desc.Height, desc.Format))
        {
            release(backbuffer);
            return;
        }

        const HRESULT stretch = device->StretchRect(backbuffer, nullptr, scene.surface, nullptr, D3DTEXF_NONE);
        if (FAILED(stretch))
        {
            if (!capture_failed_logged)
            {
                capture_failed_logged = true;
                sinewave::log::warn("blur: StretchRect failed (hr=0x{:08x}, fmt={}, {}x{})",
                                    static_cast<uint32_t>(stretch), static_cast<int>(desc.Format),
                                    desc.Width, desc.Height);
            }
            release(backbuffer);
            return;
        }
        if (!capture_logged)
        {
            capture_logged = true;
            sinewave::log::info("blur: capturing backbuffer {}x{} fmt={}", desc.Width, desc.Height,
                                static_cast<int>(desc.Format));
        }

        // Save the state that ImGui's reset callback does not restore for us.
        IDirect3DVertexBuffer9* old_vb = nullptr;
        UINT old_offset = 0, old_stride = 0;
        device->GetStreamSource(0, &old_vb, &old_offset, &old_stride);
        IDirect3DIndexBuffer9* old_ib = nullptr;
        device->GetIndices(&old_ib);
        DWORD old_fvf = 0;
        device->GetFVF(&old_fvf);
        IDirect3DVertexDeclaration9* old_decl = nullptr;
        device->GetVertexDeclaration(&old_decl);
        D3DVIEWPORT9 old_vp{};
        device->GetViewport(&old_vp);
        DWORD old_color_write = 0;
        device->GetRenderState(D3DRS_COLORWRITEENABLE, &old_color_write);
        DWORD old_srgb_write = 0;
        device->GetRenderState(D3DRS_SRGBWRITEENABLE, &old_srgb_write);
        DWORD old_srgb_texture = 0;
        device->GetSamplerState(0, D3DSAMP_SRGBTEXTURE, &old_srgb_texture);

        device->SetRenderState(D3DRS_ZENABLE, FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_LIGHTING, FALSE);
        device->SetRenderState(D3DRS_CLIPPING, FALSE);
        // The game may leave alpha writes disabled; the blur shaders write
        // alpha 1.0 and the UI needs it for the frosted layer.
        device->SetRenderState(D3DRS_COLORWRITEENABLE,
                               D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                               D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
        device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);

        device->SetVertexShader(vs);
        device->SetPixelShader(ps_down);
        device->SetVertexDeclaration(decl);
        device->SetStreamSource(0, vbuf, 0, sizeof(view_vertex));

        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

        pass(ps_down, scene, levels[0]);
        for (int i = 1; i < active_levels; ++i)
            pass(ps_down, levels[i - 1], levels[i]);
        for (int i = active_levels - 1; i > 0; --i)
            pass(ps_up, levels[i], levels[i - 1]);

        // Restore the state ImGui expects for the remaining draw commands.
        device->SetRenderTarget(0, backbuffer);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, old_color_write);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, old_srgb_write);
        device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, old_srgb_texture);
        device->SetViewport(&old_vp);
        device->SetTexture(0, nullptr);
        device->SetPixelShader(nullptr);
        device->SetVertexShader(nullptr);
        device->SetStreamSource(0, old_vb, old_offset, old_stride);
        device->SetIndices(old_ib);
        if (old_decl != nullptr)
        {
            device->SetVertexDeclaration(old_decl);
            old_decl->Release();
        }
        else
        {
            device->SetVertexDeclaration(nullptr);
            device->SetFVF(old_fvf);
        }
        release(old_vb);
        release(old_ib);
        release(backbuffer);
    }
}

namespace blur_renderer
{
    void initialize(IDirect3DDevice9* d)
    {
        if (device != d)
        {
            shutdown();
            device = d;
        }
    }

    void shutdown()
    {
        release_retired();
        release_targets_now();
        release_pipeline();
        device          = nullptr;
        pipeline_failed = false;
        targets_failed  = false;
        capture_logged  = false;
        capture_failed_logged = false;
        if (compiler_module != nullptr)
        {
            FreeLibrary(compiler_module);
            compiler_module = nullptr;
            compile_fn      = nullptr;
        }
    }

    void invalidate()
    {
        release_retired();
        release_targets_now();
        release_pipeline();
        last_width = 0;
        last_height = 0;
        last_format = D3DFMT_UNKNOWN;
        pipeline_failed = false;
        targets_failed  = false;
        capture_logged  = false;
        capture_failed_logged = false;
    }

    void capture(ImDrawList* background)
    {
        if (background == nullptr)
            return;
        background->AddCallback(on_draw, nullptr);
        background->AddCallback(ImGui::GetPlatformIO().DrawCallback_ResetRenderState, nullptr);
    }

    void set_strength(int levels_count)
    {
        const int wanted = std::clamp(levels_count, kMinLevels, kMaxLevels);
        if (wanted == strength)
            return;
        strength = wanted;
        // Rebuild targets immediately so texture_id() this frame points at the
        // target that the draw callback will fill for the new strength.
        if (last_width > 0 && last_height > 0 && device != nullptr)
            ensure_targets(last_width, last_height, last_format);
    }

    ImTextureID texture_id()
    {
        if (active_levels <= 0 || levels[0].tex == nullptr)
            return (ImTextureID)0;
        return (ImTextureID)(intptr_t)levels[0].tex;
    }

    bool available()
    {
        return pipeline_ready && active_levels > 0;
    }
}
