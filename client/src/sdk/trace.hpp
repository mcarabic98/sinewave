#pragma once

#include "sdk/math.hpp"

namespace sinewave::sdk {

// GMod64 Source-2013 raytrace ABI.
struct Ray {
    Vector start;
    float start_z = 0.f;
    Vector delta;
    float delta_z = 0.f;
    Vector start_offset;
    float start_offset_z = 0.f;
    Vector extents;
    float extens_z = 0.f;
    const void* unk = nullptr;
    bool is_ray = false;
    bool is_swept = false;
};

struct TracePlane {
    Vector normal;
    float dist = 0.f;
    unsigned char type = 0;
    unsigned char sign_bits = 0;
    unsigned char pad[2]{};
};

struct TraceSurface {
    const char* name = nullptr;
    short props = 0;
    unsigned short flags = 0;
};

struct TraceResult {
    Vector start;
    Vector end;
    TracePlane plane;
    float fraction = 1.f;
    int contents = 0;
    unsigned short disp_flags = 0;
    bool solid = false;
    bool started_solid = false;
    float fraction_left_solid = 0.f;
    TraceSurface surface;
    int hit_group = 0;
    short physics_bone = 0;
    void* hit_entity = nullptr;
    int hitbox = 0;
};

// Trace filter compatible with GMod64's ITraceFilter vtable. GMod's filter
// carries an extra virtual slot after GetTraceType; the vtable must match or
// the engine reads past the end of our class.
class TraceFilter {
public:
    virtual bool should_hit_entity(void* entity, unsigned int mask);
    virtual int get_trace_type() const;
    virtual void unknown() {}

    int type = 0;
    unsigned int custom = 0;
    void* ignore_entity = nullptr;
};

inline constexpr unsigned int kMaskShot = 0x46004003u;
inline constexpr unsigned int kMaskVisible = 0x60A0u;
inline constexpr unsigned int kMaskPlayersolid = 0x201400Bu;

TraceResult trace_ray(const Vector& start, const Vector& end, unsigned int mask,
                      void* ignore_entity = nullptr, int trace_type = 0);

} // namespace sinewave::sdk
