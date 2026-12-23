#include "sdk/trace.hpp"

#include "sdk/context.hpp"
#include "sdk/vcall.hpp"

#include <cmath>
#include <cstdint>

namespace sinewave::sdk {

bool TraceFilter::should_hit_entity(void* entity, unsigned int /*mask*/) {
    return entity != nullptr && entity != ignore_entity;
}

int TraceFilter::get_trace_type() const {
    return type;
}

TraceResult trace_ray(const Vector& start, const Vector& end, unsigned int mask,
                      void* ignore_entity, int trace_type) {
    TraceResult result{};
    result.fraction = 1.0f;
    void* engine_trace = Context::instance().interfaces().engine_trace;
    if (engine_trace == nullptr) {
        return result;
    }

    Ray ray{};
    ray.start = start;
    ray.delta = end - start;
    ray.start_offset = {};
    ray.extents = {};
    ray.unk = nullptr;
    ray.is_ray = true;
    ray.is_swept = ray.delta.length_sqr() != 0.0f;

    TraceFilter filter{};
    filter.type = trace_type;
    filter.ignore_entity = ignore_entity;

    using TraceRayFn = void(__fastcall*)(void*, Ray*, uintptr_t, TraceFilter*, TraceResult*);
    vcall<TraceRayFn>(engine_trace, 4, &ray, static_cast<uintptr_t>(mask), &filter, &result);
    if (!std::isfinite(result.fraction)) {
        result.fraction = 0.0f;
    }
    return result;
}

} // namespace sinewave::sdk
