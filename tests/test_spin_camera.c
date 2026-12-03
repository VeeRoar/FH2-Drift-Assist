#include "spin_camera.h"
#include <stdio.h>
#include <stdlib.h>

static const float pi = 3.14159265f;

static void check(int success, const char *message) {
    if (!success) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(1);
    }
}

/* Drive the actual per-frame filter using absolute world headings. Use the
 * unmodified view glued to the nose as a worst case for the default camera. */
static void rolling_spin(int fps, int direction, int laps, int pause_speed, float origin) {
    SpinCameraState camera = {0};
    const float dt = 1.0f / fps;
    float previous = origin, position = 0, max_position = 0, native_arc = 0, last_raw = origin;
    int held = 0, held_at_half = 0, last_result = 0;
    const int lap_frames = fps * 2;
    for (int frame = -fps; frame <= lap_frames * laps + fps * 3; ++frame) {
        const int end = lap_frames * laps;
        int index = frame < 0 ? 0 : frame > end ? end : frame;
        float progress = (float)index / lap_frames;
        float phase = fmodf(progress, 1.0f);
        float path = origin + 0.09f * sinf(2 * pi * progress);
        float body = spin_camera_wrap(origin + direction * progress * 2 * pi);
        float view, speed = pause_speed && phase >= 0.4f && phase <= 0.58f ? 1.0f : 18.0f;
        float velocity_heading = speed < 2 ? path + (frame % 2 ? 2.8f : -2.8f) : path;
        last_result = spin_camera_step(&camera, dt, body, spin_camera_wrap(velocity_heading),
                                       speed, body, &view);
        if (last_result) ++held;
        if (frame > 0 && frame < end && phase > 0.47f && phase < 0.53f && last_result) ++held_at_half;
        float change = spin_camera_wrap(view - previous);
        check(fabsf(change) < 4.0f*dt + 0.0005f, "jump in rolling spin or handover");
        position += change;
        if (fabsf(position) > max_position) max_position = fabsf(position);
        native_arc += fabsf(spin_camera_wrap(body - last_raw));
        last_raw = body;
        previous = view;
    }
    check(held > fps && held_at_half > 0, "never held across spin");
    check(max_position < 1.50f, "view followed the chassis around");
    check(native_arc > 6.2f * laps, "baseline fixture did not turn");
    check(!last_result && fabsf(spin_camera_wrap(previous-origin)) < 0.0005f, "did not return to chase");
    printf("%3d Hz, %+d lap(s), low-speed interruption %d: peak excursion %.1f deg\n",
           fps, direction*laps, pause_speed, max_position * 180 / pi);
}

static void ordinary_driving(void) {
    const float dt = 1.0f / 60;
    for (int scenario = 0; scenario < 6; ++scenario) {
        SpinCameraState camera = {0};
        for (int i = 0; i < 600; ++i) {
            float t = i * dt, speed = 20;
            float travel = 0, slip = 0, view;
            if (scenario == 0) { travel = 3.0f*t; slip = 0.1f; } /* sweeping turn */
            if (scenario == 1) { travel = 0.4f*t; slip = 1.40f * sinf(0.65f*t); } /* steady deep drift */
            if (scenario == 2) { slip = 0.85f * sinf(7*t); } /* quick left/right transitions */
            if (scenario == 3) { slip = 6*t; speed = 1.4f; } /* manoeuvring */
            if (scenario == 4) { slip = pi - 0.03f*sinf(t); } /* already reversing */
            if (scenario == 5) { travel = i < 90 ? 0 : -2.3f; slip = -travel; } /* velocity flips, body stays put */
            float body = spin_camera_wrap(travel + slip), normal = spin_camera_wrap(body+0.27f);
            check(!spin_camera_step(&camera, dt, body, spin_camera_wrap(travel), speed, normal, &view),
                  "ordinary driving incorrectly triggered spin hold");
            check(view == normal, "ordinary chase changed");
        }
    }
    puts("Ordinary driving, including bends, sustained drifts, quick transitions, parking and reverse: PASS");
}

static void recovery_and_reset(void) {
    for (int stop = 0; stop <= 1; ++stop) {
        SpinCameraState camera = {0};
        float last = 0, out = 0;
        int held = 0, active = 0;
        for (int i = 0; i < 600; ++i) {
            float body = i < 60 ? (float)i / 60.0f * pi : pi;
            float speed = stop && i >= 60 ? 0 : 16;
            active = spin_camera_step(&camera, 1/60.0f, body, 0, speed, body, &out);
            held |= active;
            check(fabsf(spin_camera_wrap(out-last)) < 0.058f, "aborted spin snapped");
            last = out;
        }
        check(held && !active && fabsf(spin_camera_wrap(last - pi)) < 0.001f, "stuck in reverse/at rest");
    }
    SpinCameraState camera = {0};
    float out;
    for (int i = 0; i < 40; ++i)
        spin_camera_step(&camera, 1/60.0f, i*0.05f, 0, 20, i*0.05f, &out);
    check(camera.holding, "reset scenario must first engage");
    spin_camera_reset(&camera);
    check(!spin_camera_step(&camera, 1/60.0f, 2.3f, 0, 20, 1.9f, &out) && out == 1.9f,
          "manual camera cut retained hold");
    check(!spin_camera_step(&camera, 0.5f, 0, 0, 20, 0.3f, &out) && !camera.initialized,
          "pause retained old state");
    check(!spin_camera_step(&camera, 1/60.f, NAN, 0, 20, 0.1f, &out) && out == 0.1f, "invalid sample");
    puts("Aborted 180, stop, manual cut, long pause and invalid data: PASS");
}

static void rolling_exit(int fps, int direction, int turning_exit) {
    SpinCameraState s = {0};
    float dt = 1.0f / fps;
    float exit_begin = -1, halfway = -1, finish = -1, last = 0, last_rate = 0, out;
    int end = 2 * fps;
    for (int i = -fps; i <= 7 * fps; ++i) {
        float elapsed = (i - end) * dt;
        float travel = turning_exit ? fmaxf(0, elapsed) * 0.70f * direction : 0;
        /* Continue into a 24-degree slide after one turn. A straight aligned
         * exit can mask even an immediate release because both aims coincide. */
        float slip = fminf(fmaxf(0, i * dt / 2), 1) * (2*pi + 24*pi/180) * direction;
        float native = spin_camera_wrap(travel + slip + 3.0f);
        int was_holding = s.holding, was_recovering = s.recovering;
        int active = spin_camera_step(&s, dt, native, spin_camera_wrap(travel + 3.0f),
                                      18, native, &out);
        if (i == end) last = out;
        if (i > end) {
            float rate = spin_camera_wrap(out - last) / dt;
            check(fabsf(rate) < 3.0f + 0.001f/dt, "jump during corner exit");
            if (was_recovering && exit_begin >= 0) {
                if (elapsed - exit_begin < 1.1f * dt)
                    check(fabsf(rate - last_rate) < 0.20f, "camera paused at start of handover");
                if (!turning_exit)
                    check(direction * rate > -0.002f, "camera recoiled on a steady exit");
                if (!active)
                    check(fabsf(rate - last_rate) < 0.03f, "camera snapped on final native frame");
            }
            if (was_holding && !s.holding) exit_begin = elapsed;
            if (halfway < 0 && fabsf(spin_camera_wrap(native - out)) <= 12*pi/180) halfway = elapsed;
            if (finish < 0 && !active) finish = elapsed;
            last = out;
            last_rate = rate;
        }
    }
    printf("%3d Hz, %s exit, direction %+d: handover %.3fs, half gap %.3fs, completely native %.3fs\n",
           fps, turning_exit ? "turning" : "straight", direction, exit_begin, halfway, finish);
    check(exit_begin >= 0.50f && exit_begin < 0.90f, "no settled exit hold");
    check(halfway > exit_begin + 0.15f && halfway < 1.6f, "not a gradual handover");
    check(finish > halfway && finish < 3.6f, "handover did not finish on moving target");
}

static void held_path_wrap(void) {
    SpinCameraState s = {0};
    for (int i=1; i<=240; ++i) {
        float heading = spin_camera_wrap(i * 1.1f / 60);
        float motion = spin_camera_advance_path(&s, heading, 18, 1.f/60);
        check(motion >= -0.00001f, "camera reversed at the opposite travel heading");
    }
}

int main(void) {
    const int rates[] = {30, 60, 120, 144};
    for (unsigned int i = 0; i < sizeof(rates)/sizeof(rates[0]); ++i) {
        rolling_spin(rates[i],  1, 1, 0,  3.00f);
        rolling_spin(rates[i], -1, 1, 1, -3.00f);
        rolling_spin(rates[i],  1, 2, 0,  0.15f);
        for (int direction = -1; direction <= 1; direction += 2) {
            rolling_exit(rates[i], direction, 0);
            rolling_exit(rates[i], direction, 1);
        }
    }
    ordinary_driving();
    recovery_and_reset();
    held_path_wrap();
    return 0;
}
