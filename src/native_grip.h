#ifndef DRIFT_NATIVE_GRIP_H
#define DRIFT_NATIVE_GRIP_H
#include <math.h>

/* State belongs to one live player rack. No engine addresses, frame counters
   or input-device assumptions in this part of the steering controller. */
typedef struct {
    float phase, beta, rate, quiet, since_slide, uneven;
    int tracking, confirmed, pending, deep, transfer;
} NativeGripState;

static inline void native_grip_reset(NativeGripState *s) {
    *s = (NativeGripState){0};
}
static inline float native_grip_unit(float x) {
    return fmaxf(0.f, fminf(x, 1.f));
}
static inline float native_grip_weight(float x) {
    return x*x*(3.f-2.f*x);
}

/* Seconds, chassis m/s, rad/s, metres, and absolute normalized lateral
   slip at each rear tire (-1 if unavailable). Do not substitute combined
   slip or wheel speed: a straight-line burnout is not a drift. */
static inline float native_grip_step_contacts(NativeGripState *s, float dt,
        float forward, float lateral, float yaw, float wheelbase, int supported,
        float rear_left, float rear_right, float stick, int contacts) {
    if (!isfinite(dt) || dt<=0.f || dt>.1f || !isfinite(forward) ||
        !isfinite(lateral) || fabsf(forward)>180.f || fabsf(lateral)>180.f ||
        !isfinite(yaw) || !isfinite(wheelbase) || wheelbase<=0.f) {
        native_grip_reset(s);
        return 0.f;
    }
    /* Never start or end a slide just because we lost the road. */
    if (!supported || contacts<2) {
        s->tracking=0;
        s->pending=0;
        s->uneven=0.f;
        return native_grip_weight(s->phase);
    }
    float speed=hypotf(forward,lateral);
    int moving=forward>0.f && speed>(s->confirmed?2.7f:3.5f);
    /* A lightly loaded axle can still show low tire slip just after
       contact returns. Only allow this evidence for a short time. */
    s->uneven=forward<8.f?0.f:contacts<4?.18f:fmaxf(0.f,s->uneven-dt);
    float beta=atan2f(lateral,fmaxf(forward,.1f))*57.2957795f;
    /* Ignore jumps at startup, liftoff, reversing and resume. A signed
       derivative keeps its direction as the body goes through centre. */
    if (s->tracking && moving && fabsf(beta-s->beta)<20.f) {
        float slope=fmaxf(-180.f,fminf(180.f,(beta-s->beta)/dt));
        s->rate+=(slope-s->rate)*-expm1f(-dt/.026f);
    } else s->rate=0.f;
    s->tracking=moving;
    s->beta=beta;
    /* Remove the lateral movement of the body centre caused by steering
       around a planted rear axle. Match the front rack's yaw convention. */
    float flow=atan2f(lateral-.5f*wheelbase*yaw,fmaxf(forward,.1f))*57.2957795f;
    float rear=fabsf(flow), body=fabsf(beta);
    int tires=isfinite(rear_left) && isfinite(rear_right) && rear_left>=0.f && rear_right>=0.f;
    float peak=tires?fminf(.5f*(rear_left+rear_right),fminf(rear_left,rear_right)+.06f):0.f;
    /* A tire's peak is evidence of breakaway, not an authority dial.
       Sticky tires can still be below peak when the car is already sideways.
       Check actual body motion and countersteer for these earlier catches. */
    float growth=beta<0.f?-s->rate:s->rate;
    int aligned=beta*flow>0.f;
    int catching=isfinite(stick) && fabsf(stick)>.18f && stick*beta>0.f &&
                 beta*yaw<0.f && fabsf(yaw)>.10f;
    /* Lead the breakaway by less than a tenth of a second. An ordinary
       correction at the wheel does not qualify on its own. */
    float projected=body+fminf(2.4f,growth*(catching?.085f:.075f));
    int early=aligned && body>=4.2f && rear>=5.f && (!tires || peak>=.53f) &&
              beta*yaw<0.f && growth>=(catching?10.f:17.f) && projected>=6.55f;
    int sideways=aligned && body>=6.6f && rear>=6.6f &&
                 (!tires || peak>=.85f || (peak>=.65f && (catching || growth>5.f)));
    int rough_slide=s->uneven>0.f && growth>=-6.f && tires && fminf(rear_left,rear_right)>=.40f &&
                    aligned && body>=6.6f && rear>=7.2f && beta*yaw<0.f && fabsf(yaw)>.12f;
    int slipping=tires ? (peak>=1.f && rear>=2.5f) : rear>=7.1f;
    int start=moving && (speed>=6.f ? slipping || early || sideways || rough_slide :
                         slipping && aligned && body>=5.f);
    if (start) {
        /* One anomalous sample may start the ramp but cannot latch it. */
        if (s->pending) s->confirmed=1;
        if (s->confirmed && (body>=8.f || peak>=1.20f || rear>=9.5f)) s->deep=1;
        s->quiet=s->since_slide=0.f;
        s->transfer=0;
    } else if (s->confirmed) {
        s->since_slide+=dt;
        /* Stay on the drift rack through a flick. Rear tire slip can
           briefly vanish during a fast 0.3-0.4 s change of direction.
           A quiet grip turn or a parked car cannot sustain this hold. */
        int rotating=fabsf(yaw)>.52f && fabsf(s->rate)>14.f;
        int still_sliding=aligned && body>5.f && rear>4.f &&
                          ((body>6.f && fabsf(s->rate)>8.f) || growth>14.f) &&
                          (!tires || peak>.5f);
        /* A driver may feed in steering before the chassis starts to
           rotate the other way. Bridge this pause only on an established
           slide. Beyond the pause require continued motion across centre
           in the same direction, even if the stick has been released. */
        int loading=s->deep && s->since_slide>=.08f && s->since_slide<=.34f &&
                    forward>=8.f && aligned &&
                    fabsf(s->rate)<14.f && fabsf(yaw)<.45f &&
                    body>=5.4f && rear>=4.2f && tires && peak>=.45f &&
                    isfinite(stick) && stick*beta>0.f && fabsf(stick)>.30f && beta*yaw>0.f;
        if(loading)s->transfer=beta>0.f?1:-1;
        int crossing=s->transfer && s->since_slide<=.66f && forward>=8.f &&
                     yaw*s->transfer>.45f && s->rate*s->transfer < -14.f;
        if (loading || crossing ||
            (s->deep && s->since_slide<=.46f && (rotating || still_sliding))) s->quiet=0.f;
        else s->quiet+=dt;
        if (!moving || s->quiet>(s->deep?.09f:.055f))
            s->confirmed=s->deep=s->transfer=0;
    }
    s->pending=start;
    /* Two complete endpoints. No sustained mix on shallow slides. Keep
       at least two intermediate samples at low update rates. */
    float change=(start || s->confirmed) ? fminf(dt/.05f,.45f) : -fminf(dt/.15f,.45f);
    s->phase=native_grip_unit(s->phase+change);
    return native_grip_weight(s->phase);
}

static inline float native_grip_step_control(NativeGripState *s, float dt,
        float forward, float lateral, float yaw, float wheelbase, int supported,
        float rear_left, float rear_right, float stick) {
    return native_grip_step_contacts(s,dt,forward,lateral,yaw,wheelbase,supported,
                                     rear_left,rear_right,stick,supported?4:0);
}

static inline float native_grip_step_tires(NativeGripState *s,float dt,float forward,
        float lateral,float yaw,float wheelbase,int supported,float rear_left,float rear_right) {
    return native_grip_step_control(s,dt,forward,lateral,yaw,wheelbase,supported,rear_left,rear_right,0.f);
}

static inline float native_grip_step(NativeGripState *s, float dt, float forward,
        float lateral, float yaw, float wheelbase, int supported) {
    return native_grip_step_tires(s,dt,forward,lateral,yaw,wheelbase,supported,-1.f,-1.f);
}
#endif
