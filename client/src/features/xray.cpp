#include "features/xray.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "sdk/cvar.hpp"
#include "sdk/engine.hpp"

#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace sinewave::features {
namespace {

struct XrayImpl {
    bool was_active = false;
    bool convar_available = true;
    bool convar_logged_missing = false;
    bool saved_original = false;
    std::string original_value = "1";
    bool applied_this_frame = false;
    bool frame_prepared = false;
    bool frame_hidden = false;
    bool next_phase_hidden = false;

    IDirect3DDevice9* device = nullptr;
    LPDIRECT3DTEXTURE9 textures[2] = { nullptr, nullptr };
    LPDIRECT3DSURFACE9 surfaces[2] = { nullptr, nullptr };
    bool slot_hidden[2] = { false, false };
    int width = 0;
    int height = 0;
    D3DFORMAT format = D3DFMT_UNKNOWN;
    int write_slot = 0;
    int current_slot = -1;
    int prev_slot = -1;
    bool have_prev = false;

    bool bypass_screenshot() const {
        return gui::features().misc.screengrab_bypass && sdk::engine_taking_screenshot();
    }

    bool active() const {
        return gui::features().esp.xray && !bypass_screenshot();
    }

    void release_targets() {
        for (int i = 0; i < 2; ++i) {
            if (surfaces[i] != nullptr) {
                surfaces[i]->Release();
                surfaces[i] = nullptr;
            }
            if (textures[i] != nullptr) {
                textures[i]->Release();
                textures[i] = nullptr;
            }
        }
        width = 0;
        height = 0;
        format = D3DFMT_UNKNOWN;
        current_slot = -1;
        prev_slot = -1;
        have_prev = false;
    }

    bool ensure_targets(IDirect3DDevice9* d) {
        if (d == nullptr) {
            return false;
        }
        device = d;
        IDirect3DSurface9* backbuffer = nullptr;
        if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer)) || backbuffer == nullptr) {
            return false;
        }
        D3DSURFACE_DESC desc{};
        const HRESULT desc_hr = backbuffer->GetDesc(&desc);
        backbuffer->Release();
        if (FAILED(desc_hr)) {
            return false;
        }
        if (textures[0] != nullptr && textures[1] != nullptr && width == static_cast<int>(desc.Width) &&
            height == static_cast<int>(desc.Height) && format == desc.Format) {
            return true;
        }
        release_targets();
        for (int i = 0; i < 2; ++i) {
            if (FAILED(d->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, desc.Format,
                                        D3DPOOL_DEFAULT, &textures[i], nullptr)) ||
                textures[i] == nullptr) {
                log::warn("xray: failed to create capture texture");
                release_targets();
                return false;
            }
            if (FAILED(textures[i]->GetSurfaceLevel(0, &surfaces[i])) || surfaces[i] == nullptr) {
                log::warn("xray: failed to get capture surface");
                release_targets();
                return false;
            }
        }
        width = static_cast<int>(desc.Width);
        height = static_cast<int>(desc.Height);
        format = desc.Format;
        return true;
    }

    bool capture_backbuffer(IDirect3DDevice9* d, int slot) {
        if (!ensure_targets(d) || slot < 0 || slot > 1 || surfaces[slot] == nullptr) {
            return false;
        }
        IDirect3DSurface9* backbuffer = nullptr;
        if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer)) || backbuffer == nullptr) {
            return false;
        }
        // Same-size resolve/copy; D3DTEXF_NONE is required for multisampled
        // backbuffers.
        HRESULT hr = d->StretchRect(backbuffer, nullptr, surfaces[slot], nullptr, D3DTEXF_NONE);
        if (FAILED(hr)) {
            hr = d->StretchRect(backbuffer, nullptr, surfaces[slot], nullptr, D3DTEXF_LINEAR);
        }
        backbuffer->Release();
        if (FAILED(hr)) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                log::warn("xray: StretchRect capture failed (hr=0x{:08x})", static_cast<uint32_t>(hr));
            }
            return false;
        }
        return true;
    }

    void restore_world() {
        if (saved_original) {
            sdk::cvar_set_string("r_drawopaqueworld", original_value.c_str());
            saved_original = false;
        }
    }

    void deactivate() {
        restore_world();
        was_active = false;
        applied_this_frame = false;
        frame_prepared = false;
        have_prev = false;
        current_slot = -1;
        prev_slot = -1;
    }

    void on_render_view() {
        if (!active()) {
            if (was_active) {
                deactivate();
            }
            return;
        }
        if (!convar_available) {
            return;
        }
        if (!was_active) {
            std::string value;
            if (!sdk::cvar_get_string("r_drawopaqueworld", value)) {
                convar_available = false;
                if (!convar_logged_missing) {
                    convar_logged_missing = true;
                    log::warn("xray: r_drawopaqueworld convar not found; wall transparency disabled");
                }
                return;
            }
            original_value = value;
            saved_original = true;
            was_active = true;
            next_phase_hidden = false; // first rendered frame stays opaque, then alternate
            applied_this_frame = false;
            frame_prepared = false;
            frame_hidden = false;
            write_slot = 0;
            current_slot = -1;
            prev_slot = -1;
            have_prev = false;
        }
        if (!applied_this_frame) {
            frame_hidden = next_phase_hidden;
            apply_phase(frame_hidden);
            applied_this_frame = true;
            frame_prepared = true;
            next_phase_hidden = !frame_hidden;
        }
    }

    void apply_phase(bool hidden) {
        sdk::cvar_set_string("r_drawopaqueworld", hidden ? "0" : "1");
    }

    void prepare_frame(IDirect3DDevice9* d) {
        if (d == nullptr) {
            return;
        }
        device = d;
        if (!active()) {
            if (was_active) {
                deactivate();
            }
            return;
        }
        if (!was_active || !frame_prepared) {
            return;
        }
        frame_prepared = false;
        applied_this_frame = false;

        const int slot = write_slot;
        if (!capture_backbuffer(d, slot)) {
            return;
        }
        slot_hidden[slot] = frame_hidden;
        prev_slot = current_slot;
        current_slot = slot;
        have_prev = prev_slot >= 0;
        write_slot ^= 1;
    }

    void draw_background(ImDrawList* dl, const ImVec2& display) {
        if (dl == nullptr || !active() || !was_active || !have_prev || current_slot < 0 || prev_slot < 0) {
            return;
        }
        if (textures[current_slot] == nullptr || textures[prev_slot] == nullptr) {
            return;
        }
        const bool cur_hidden = slot_hidden[current_slot];
        const bool prev_hidden = slot_hidden[prev_slot];
        if (cur_hidden == prev_hidden) {
            // Both textures show the same world pass; compositing them would
            // just darken the image.
            return;
        }
        const int hidden_slot = cur_hidden ? current_slot : prev_slot;
        const int opaque_slot = cur_hidden ? prev_slot : current_slot;
        const LPDIRECT3DTEXTURE9 hidden_tex = textures[hidden_slot];
        const LPDIRECT3DTEXTURE9 opaque_tex = textures[opaque_slot];
        if (hidden_tex == nullptr || opaque_tex == nullptr) {
            return;
        }
        const float opacity = std::clamp(gui::features().esp.xray_opacity, 5.f, 100.f) / 100.f;
        const int alpha = static_cast<int>(std::lround(opacity * 255.f));
        const ImVec2 max = ImGui::GetIO().DisplaySize;
        (void)display;
        dl->AddImage(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(hidden_tex)),
                     ImVec2(0.f, 0.f), max, ImVec2(0.f, 0.f), ImVec2(1.f, 1.f),
                     IM_COL32(255, 255, 255, 255));
        dl->AddImage(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(opaque_tex)),
                     ImVec2(0.f, 0.f), max, ImVec2(0.f, 0.f), ImVec2(1.f, 1.f),
                     IM_COL32(255, 255, 255, alpha));
    }

    void on_create_move() {
        // Actual convar toggling happens per rendered view. Nothing to push from
        // the command tick, but restore the world if the module was turned off
        // while paused.
        if (!active() && was_active) {
            deactivate();
        }
    }

    void reset() {
        deactivate();
    }

    void on_device_lost() {
        release_targets();
        device = nullptr;
    }

    void shutdown() {
        deactivate();
        on_device_lost();
    }
};

XrayImpl& impl() {
    static XrayImpl value;
    return value;
}

} // namespace

Xray& Xray::instance() {
    static Xray instance;
    return instance;
}

void Xray::on_render_view() {
    impl().on_render_view();
}

void Xray::prepare_frame(IDirect3DDevice9* device) {
    impl().prepare_frame(device);
}

void Xray::draw_background(ImDrawList* dl, const ImVec2& display) {
    impl().draw_background(dl, display);
}

void Xray::on_create_move() {
    impl().on_create_move();
}

void Xray::reset() {
    impl().reset();
}

void Xray::on_device_lost() {
    impl().on_device_lost();
}

void Xray::shutdown() {
    impl().shutdown();
}

} // namespace sinewave::features
