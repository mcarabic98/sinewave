
// ================================================================================
// @project     ImGui Source
// @bot         t.me/imguisource_bot
// @channel_1   t.me/ImGui_Source_FIXNEY (ImGui Source)
// @channel_2   t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "imgui.h"

#include <cmath>

namespace anim
{
    inline float now() { return (float)ImGui::GetTime(); }
    inline float clamp01(float t) { return t < 0.f ? 0.f : (t > 1.f ? 1.f : t); }

    inline float approach(float value, float target, float speed)
    {
        value += (target - value) * (1.f - std::exp(-speed * ImGui::GetIO().DeltaTime));
        return std::fabs(target - value) < 0.0005f ? target : value;
    }

    inline float follow(ImGuiID id, float target, float speed = 14.f)
    {
        float* value = ImGui::GetStateStorage()->GetFloatRef(id, target);
        return *value = approach(*value, target, speed);
    }

    inline float follow(const char* key, float target, float speed = 14.f)
    {
        return follow(ImGui::GetID(key), target, speed);
    }

    struct spring
    {
        float value    = 0.f;
        float velocity = 0.f;

        float update(float target, float stiffness = 420.f, float damping = 27.f)
        {
            constexpr float slice = 1.f / 480.f;
            const float     frame = ImGui::GetIO().DeltaTime;
            for (float left = frame < 0.05f ? frame : 0.05f; left > 0.f; left -= slice)   // cap dt
            {
                const float dt = left < slice ? left : slice;
                velocity += ((target - value) * stiffness - velocity * damping) * dt;
                value += velocity * dt;
            }
            if (std::fabs(target - value) < 0.001f && std::fabs(velocity) < 0.01f)
            {
                value    = target;
                velocity = 0.f;
            }
            return value;
        }
    };

    inline float bounce(ImGuiID id, float target, float stiffness = 420.f, float damping = 27.f)
    {
        ImGuiStorage* storage = ImGui::GetStateStorage();
        spring s{ storage->GetFloat(id, target), storage->GetFloat(id + 1, 0.f) };
        s.update(target, stiffness, damping);
        storage->SetFloat(id, s.value);
        storage->SetFloat(id + 1, s.velocity);
        return s.value;
    }

    struct span { float from, to; };

    // back edge lags
    inline void slide(span& s, float from, float to, float speed = 1.f)
    {
        const bool forward = from + to > s.from + s.to;
        s.from = approach(s.from, from, (forward ? 13.f : 28.f) * speed);
        s.to   = approach(s.to, to, (forward ? 28.f : 13.f) * speed);
    }

    inline span glide(ImGuiID id, float from, float to)
    {
        ImGuiStorage* storage = ImGui::GetStateStorage();
        span s{ storage->GetFloat(id, from), storage->GetFloat(id + 1, to) };
        slide(s, from, to);
        storage->SetFloat(id, s.from);
        storage->SetFloat(id + 1, s.to);
        return s;
    }

    inline float since(ImGuiID id, float length)
    {
        return clamp01((now() - ImGui::GetStateStorage()->GetFloat(id, -100.f)) / length);
    }

    inline float ease_out_cubic(float t)
    {
        t = 1.f - clamp01(t);
        return 1.f - t * t * t;
    }
}
