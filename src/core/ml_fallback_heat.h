#ifndef EXOLAB_FRAME_FALLBACK_HEAT_H
#define EXOLAB_FRAME_FALLBACK_HEAT_H

/* Used only while a frame has no shared runtime snapshot. Return 1 when
   heating reaches capacity so the frame can drop out of its sprint gait. */
static int ml_fallback_heat_tick(float *heat, float *idle, int heating, float dt,
                                 float gain, float capacity, float delay, float cooling) {
    if (heating) {
        *idle = 0.f;
        *heat += gain * dt;
        if (*heat >= capacity) {
            *heat = capacity;
            return 1;
        }
    } else {
        *idle += dt;
        if (*idle >= delay) {
            *heat -= cooling * dt;
            if (*heat < 0.f) *heat = 0.f;
        }
    }
    return 0;
}

#endif
