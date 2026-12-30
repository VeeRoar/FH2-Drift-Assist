/* Shared FH2 / FM6 candidate. Only measures positive traction at the
   contact patches. It never assigns a permanent drive type to a car.
   Fx is the games' raw longitudinal tire solver output, NOT engine torque. */
#ifndef FRONT_DRIVE_STUDY_H
#define FRONT_DRIVE_STUDY_H
#include <math.h>
typedef struct { float sr[4],sa[4],fx[4],mix; int valid; } DriveFrame;
typedef struct {
    float elapsed,start,front_time,rear_time,quiet,trim,shift;
    int active; /* observed pulling axles: front bit 1, rear bit 2 */
} DriveState;
static inline float fd_smooth(float x,float lo,float hi){
    float t=fmaxf(0,fminf(1,(x-lo)/(hi-lo)));
    return t*t*(3-2*t);
}
static inline float fd_shift(DriveState *s,const DriveFrame *f,float dt,float forward,
                             float beta,float yaw,float growth,float flow,float stick){
    if(!f->valid || !(dt>0 && dt<=.08f && f->mix>=0 && f->mix<=1 && forward>0 &&
       forward<180 && fabsf(beta)<90 && fabsf(yaw)<6 && fabsf(growth)<300 &&
       fabsf(flow)<90 && fabsf(stick)<=1)){
        *s=(DriveState){0};return 0;
    }
    for(int j=0;j<4;j++){
        if(!(fabsf(f->sr[j])<=100 && fabsf(f->sa[j])<=100 && fabsf(f->fx[j])<1000)){
            *s=(DriveState){0};return 0;
        }
    }
    /* During clean acceleration, distinguish genuine pull from a
       free-rolling front wheel briefly spinning up on a crest. */
    float fs=fminf(f->sr[0],f->sr[1]),rs=fminf(f->sr[2],f->sr[3]);
    float ff=fminf(f->fx[0],f->fx[1]),rf=fminf(f->fx[2],f->fx[3]);
    float front=fmaxf(0,f->fx[0])+fmaxf(0,f->fx[1]);
    float rear=fmaxf(0,f->fx[2])+fmaxf(0,f->fx[3]);
    float share=front/fmaxf(1,front+rear);
    int fp=fs>.055f && ff>2 && front>8 && share>.065f;
    int rp=rs>.055f && rf>2 && rear>8;
    int straight=forward>=3.5f && fabsf(beta)<3.0f && fabsf(yaw)<.32f &&
                 fabsf(stick)<.45f && fabsf(f->sa[0])<.9f && fabsf(f->sa[1])<.9f;
    if(straight && (fp || rp)){
        if(s->elapsed==0)s->start=forward;
        s->elapsed+=dt;
        s->front_time=fp?s->front_time+dt:0;
        s->rear_time=rp?s->rear_time+dt:0;
        if(s->elapsed>=.15f){
            float gain=forward-s->start;
            if(gain>.15f && gain<3.5f){
                int axes=(s->front_time>=.11f?1:0)|(s->rear_time>=.11f?2:0);
                if(axes){s->active=axes;s->quiet=0;}
            }
            s->elapsed=s->front_time=s->rear_time=0;
        }
    }else s->elapsed=s->front_time=s->rear_time=0;
    /* Per-body state is reset by the rack owner on rebind. Keep recognized
       front participation while actively pulling. Recheck after coasting. */
    if((s->active&1) && fp)s->quiet=0;
    else if((s->quiet+=dt)>10.f)s->active=0;
    s->shift=0;
    if(!(s->active&1) || f->mix<=.60f || forward<=6 || beta*flow<=0){
        s->trim=0;return 0;
    }
    /* Same response for front-only and both-axle pull. We use the observed
       share continuously, even if the centre diff changes within a slide. */
    float a=fmaxf(0,f->sr[0]),b=fmaxf(0,f->sr[1]);
    float sr=fminf(.5f*(a+b),fminf(a,b)+.12f);
    float rear_lat=fminf(fabsf(f->sa[2]),fabsf(f->sa[3]));
    float powered=fd_smooth(ff,1,5)*fd_smooth(fs,.06f,.22f)*fd_smooth(share,.04f,.75f)
                 *fd_smooth(front,6,27)*fd_smooth(sr,.14f,1.10f);
    /* Rear braking, including a locked rear axle, should not increase trim
       simply because rear propulsive force disappeared. */
    float rear_free=fd_smooth(rs,-.85f,-.18f)*fd_smooth(rf,-12,-2);
    float desired=.15f*powered*rear_free;
    s->trim+=(desired-s->trim)*-expm1f(-dt/(desired>s->trim?.065f:.045f));
    if(s->trim<.00001f)s->trim=0;
    float confidence=fd_smooth(f->mix,.60f,1)*fd_smooth(fabsf(beta),5,12)*
                     fd_smooth(rear_lat,.62f,1.05f)*fd_smooth(forward,6,10)*
                     (1-fd_smooth(fabsf(beta),58,78));
    /* No lingering steering across centre, no reduction when the driver
       asks for full catch, or during rapidly growing rotation. */
    confidence*=(1-fd_smooth(growth,12,42))*fd_smooth(growth,-48,-10)
                *(1-fd_smooth(fabsf(stick),.55f,.93f))
                *(1-fd_smooth(copysignf(1,beta)*yaw,.12f,.55f));
    if(confidence<=0){s->trim=0;return 0;}
    s->shift=-copysignf(fminf(3,fabsf(flow)*s->trim)*confidence,flow);
    return s->shift;
}
#endif
