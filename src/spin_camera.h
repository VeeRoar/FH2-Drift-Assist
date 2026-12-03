#ifndef DRIFT_SPIN_CAMERA_H
#define DRIFT_SPIN_CAMERA_H

#include <math.h>

/* All headings use one world-space convention, in radians. The caller owns
 * one state per chase view and resets it on a cut, manual look or vehicle swap. */
typedef struct {
    int initialized, armed, holding, recovering;
    float last_slip, relative_rate, last_body, body_rate, last_view;
    float entry_travel, previous_travel, travel_turn, path_view;
    float settled_time, aligned_time, slow_time;
    float recovery_time, previous_normal;
} SpinCameraState;

static inline void spin_camera_reset(SpinCameraState *s) {
    *s = (SpinCameraState){0};
}

static inline float spin_camera_wrap(float angle) {
    return remainderf(angle, 6.2831853071795864769f);
}

static inline float spin_camera_bound(float value, float limit) {
    return fminf(limit, fmaxf(-limit, value));
}

static inline float spin_camera_toward(float from, float to, float step) {
    return spin_camera_wrap(from + spin_camera_bound(spin_camera_wrap(to - from), step));
}

static inline float spin_camera_advance_path(SpinCameraState *s, float heading, float speed, float dt) {
    if (speed < 2.0f) return 0.0f;
    /* Accumulate signed turns before applying the limit. Wrapping the total
     * instead flips the target between its two limits at the opposite heading. */
    s->travel_turn += spin_camera_wrap(heading - s->previous_travel);
    s->previous_travel = heading;
    const float target = s->entry_travel + spin_camera_bound(s->travel_turn, 0.87f);
    const float error = spin_camera_wrap(target - s->path_view);
    /* Retain the original in-spin alignment derived from Second_Rear_Vector. */
    const float step = fminf(1.40f * dt, fabsf(error) * -expm1f(-4.0f * dt));
    const float motion = spin_camera_bound(error, step);
    s->path_view = spin_camera_wrap(s->path_view + motion);
    return motion;
}

static inline int spin_camera_step(SpinCameraState *s, float dt, float body_heading,
        float travel_heading, float planar_speed, float normal_heading, float *heading_out) {
    *heading_out = normal_heading;
    if (!isfinite(dt) || dt <= 0 || dt > 0.25f || !isfinite(body_heading) ||
        !isfinite(travel_heading) || !isfinite(planar_speed) || planar_speed < 0 ||
        !isfinite(normal_heading)) {
        spin_camera_reset(s);
        return 0;
    }

    const float slip = spin_camera_wrap(body_heading - travel_heading);
    if (!s->initialized) {
        s->initialized = 1;
        s->armed = planar_speed >= 4.0f && fabsf(slip) < 0.95f;
        s->last_view = normal_heading;
        s->last_slip = slip;
        s->last_body = body_heading;
        return 0;
    }

    const float rate = spin_camera_wrap(slip - s->last_slip) / dt;
    s->last_slip = slip;
    const float filter = -expm1f(-dt / 0.07f);
    s->relative_rate += (rate - s->relative_rate) * filter;
    const float yaw_rate = spin_camera_wrap(body_heading - s->last_body) / dt;
    s->last_body = body_heading;
    s->body_rate += (yaw_rate - s->body_rate) * filter;
    if (planar_speed < 2.0f)
        s->armed = 0;
    else if (planar_speed >= 4.0f && fabsf(slip) < 0.95f)
        s->armed = 1;

    /* A normal corner can have a high world yaw rate. Require the nose to
     * rotate away from the direction of motion, inside the forward hemisphere. */
    if (!s->holding && s->armed && planar_speed >= 4.0f &&
        fabsf(slip) >= 1.20f && fabsf(slip) < 2.75f &&
        fabsf(s->relative_rate) > 1.65f && slip * s->relative_rate > 0.0f &&
        fabsf(s->body_rate) > 1.20f && slip * s->body_rate > 0.0f) {
        s->holding = 1;
        s->recovering = 0;
        s->entry_travel = s->previous_travel = travel_heading;
        s->travel_turn = 0.0f;
        s->path_view = s->last_view;
        s->settled_time = s->aligned_time = s->slow_time = 0.0f;
    }

    if (s->holding) {
        /* Wheel speed and forward speed can fall to zero halfway through a
         * spin. Hold the previous view until ground velocity is useful again. */
        spin_camera_advance_path(s, travel_heading, planar_speed, dt);
        s->last_view = s->path_view;
        s->slow_time = planar_speed < 2.0f ? s->slow_time + dt : 0.0f;
        /* Count the aligned exit separately. Time spent stationary at a wider
         * slip angle must not immediately hand the camera back at the boundary. */
        const int quiet = fabsf(s->relative_rate) < 0.85f;
        s->settled_time = quiet ? s->settled_time + dt : 0.0f;
        s->aligned_time = quiet && fabsf(slip) < 0.60f ? s->aligned_time + dt : 0.0f;
        if (s->aligned_time >= 0.55f || s->settled_time >= 0.95f || s->slow_time >= 0.65f) {
            s->holding = 0;
            s->recovering = 1;
            s->recovery_time = 0.0f;
            s->previous_normal = normal_heading;
            s->armed = planar_speed >= 4.0f && fabsf(slip) < 0.95f;
        }
        *heading_out = s->last_view;
        return 1;
    }

    if (s->recovering) {
        /* Blend in the normal camera's motion, then close the remaining world
         * angle on the shortest arc. Tracking its motion separately means the
         * handover also finishes when the driver is turning into the next bend. */
        s->recovery_time += dt;
        const float t = fminf(s->recovery_time / 0.40f, 1.0f);
        const float follow = t * t * (3.0f - 2.0f * t);
        const float motion = spin_camera_wrap(normal_heading - s->previous_normal);
        s->previous_normal = normal_heading;
        /* Carry the outgoing camera's velocity across the first recovery frame.
         * A stationary intermediate heading produces a visible hitch on a bend. */
        const float path_motion = spin_camera_advance_path(s, travel_heading, planar_speed, dt);
        const float predicted = spin_camera_wrap(s->last_view + (1.0f-follow)*path_motion + follow*motion);
        const float distance = spin_camera_wrap(normal_heading - predicted);
        /* Both tagged CarX First_Rear/Second_Rear presets store m_alignSpeed=3.
         * Finish at a low angular speed instead of snapping by a fixed angle. */
        const float step = fminf(1.70f * follow * dt,
                                 fmaxf(0.025f * follow * dt,
                                       fabsf(distance) * -expm1f(-3.0f * follow * dt)));
        if (t < 1.0f || fabsf(distance) > step) {
            s->last_view = spin_camera_toward(predicted, normal_heading, step);
            *heading_out = s->last_view;
            return 1;
        }
        s->recovering = 0;
    }
    s->last_view = normal_heading;
    return 0;
}
#endif
