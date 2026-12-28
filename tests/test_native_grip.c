#include "native_grip.h"
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(c) do{ if(!(c)) { fprintf(stderr,"FAILED at line %d: %s\n",__LINE__,#c); exit(1); } }while(0)

static float sample(NativeGripState *s, float dt, float f, float l, float yaw,
                    int supported, float a, float b){
    float old=native_grip_weight(s->phase);
    float w=native_grip_step_tires(s,dt,f,l,yaw,2.76f,supported,a,b);
    REQUIRE(isfinite(w) && w>=0 && w<=1);
    REQUIRE(w-old<=1.5f*fminf(dt/.05f,.45f)+.00001f);
    REQUIRE(old-w<=1.5f*fminf(dt/.15f,.45f)+.00001f);
    return w;
}

static void simulate(int hz,int dir){
    float dt=1.f/hz, w=0.f;
    NativeGripState s={0};
    for(int i=0;i<hz;i++){
        REQUIRE(sample(&s,dt,0,0,0,1,4,4)==0);
        REQUIRE(sample(&s,dt,-10,3*dir,.4f*dir,1,2,2)==0);
        REQUIRE(sample(&s,dt,2,1*dir,.5f*dir,1,3,3)==0);
        REQUIRE(sample(&s,dt,30,0,0,1,3,3)==0);
        REQUIRE(sample(&s,dt,18,1.15f*dir,-.48f*dir,1,.999f,.999f)==0);
        REQUIRE(sample(&s,dt,18,1.15f*dir,-.48f*dir,1,.6f,4)==0);
        REQUIRE(sample(&s,dt,18,8.f*dir,-.48f*dir,0,2,2)==0);
        REQUIRE(native_grip_step(&s,dt,5,1.38f*dir,1.f*dir,2.76f,1)==0);
        REQUIRE(native_grip_step(&s,dt,21,1.4f*dir,-.4f*dir,2.76f,1)==0);
    }
    float half=-1,full=-1,back=-1;
    for(int i=0;i<hz/2;i++){
        float x=sample(&s,dt,22,9*dir,-.6f*dir,1,1.7f,1.5f);
        REQUIRE(x>=w && x>0);
        if(i==0) REQUIRE(x<1);
        if(half<0 && x>=.5f) half=(i+1)*dt;
        if(full<0 && x==1) full=(i+1)*dt;
        w=x;
    }
    REQUIRE(w==1 && half<=fmaxf(.026f+dt,2.f*dt) && full<=fmaxf(.051f+dt,3.f*dt));
    for(int i=0;i<hz/2;i++)
        REQUIRE(sample(&s,dt,22,0,0,0,-1,-1)==1);
    for(int i=0;i<(int)(.083f*hz);i++)
        REQUIRE(sample(&s,dt,22,0,0,1,.35f,.31f)==1);
    for(int i=0;i<hz/3;i++)
        REQUIRE(sample(&s,dt,22,-9*dir,.6f*dir,1,1.8f,1.8f)==1);
    for(int i=0;i<hz;i++){
        float x=sample(&s,dt,24,.25f*dir,.1f*dir,1,.05f,.1f);
        REQUIRE(x<=w);
        if(x==0 && back<0) back=(i+1)*dt;
        w=x;
    }
    REQUIRE(w==0 && back>0 && back<.330f);
    for(int i=0;i<hz/2;i++) w=sample(&s,dt,20,1.6f*dir,-.4f*dir,1,1.12f,1.12f);
    REQUIRE(w==1);
    REQUIRE(sample(&s,dt,20,0,0,0,-1,-1)==w);
    native_grip_reset(&s);
    REQUIRE(sample(&s,dt,21,0,0,1,0,0)==0);
    for (int i=0;i<hz/3;i++) w=native_grip_step(&s,dt,20,6*dir,-.5f*dir,2.5f,1);
    REQUIRE(w==1);
    REQUIRE(native_grip_step(&s,.2f,20,6*dir,-.5f*dir,2.5f,1)==0);
    REQUIRE(native_grip_step(&s,dt,NAN,6,0,2.5f,1)==0);
    REQUIRE(native_grip_step(&s,dt,20,6,INFINITY,2.5f,1)==0);
    REQUIRE(native_grip_step(&s,dt,20,6,0,NAN,1)==0);
    REQUIRE(native_grip_step(&s,dt,20,6,0,0,1)==0);
    if(dir==1)printf("%3d Hz strong slide, 50%% / 100%% / clean return = %.0f / %.0f / %.0f ms\n",
                     hz,half*1000,full*1000,back*1000);
}

static void catch_and_link(int hz,int dir){
    NativeGripState s={0};
    float dt=1.f/hz, w=0;
    /* The tires are still loaded in ordinary cornering. A slow, steady
       steer, or a lone unloaded wheel, must not flip steering modes. */
    for(int i=0;i<hz*2;i++){
        float lat=fminf(i*dt,1.f)*2.8f*dir;
        REQUIRE(native_grip_step_control(&s,dt,32,lat,-.38f*dir,2.94f,1,.88f,.96f,-dir)==0);
    }
    for(int i=0;i<hz;i++){
        REQUIRE(native_grip_step_control(&s,dt,32,2.8f*dir,-.38f*dir,2.94f,1,.42f,3.f,dir)==0);
    }
    /* This instantaneous angle and near-peak slip were wrongly considered
       planted in the old fixture. A sustained shallow slide needs full lock. */
    native_grip_reset(&s);
    for(int i=0;i<hz/3;i++) w=sample(&s,dt,18,2.6f*dir,-.48f*dir,1,.999f,.999f);
    REQUIRE(w==1.f);
    native_grip_reset(&s);
    for(int i=0;i<hz/2;i++){
        float beta=fminf(4.f+i*dt*16.f,9.f);
        float peak=fminf(.96f,(beta+.7f)/9.2f);
        w=native_grip_step_control(&s,dt,32,32*tanf(beta*.01745329252f)*dir,
                                   -.22f*dir,2.94f,1,peak-.02f,peak+.02f,.91f*dir);
        if(beta>=7.5f) REQUIRE(w==1.f);
    }
    /* A real transition can spend >350 ms below the rear tire peak.
       Swing through zero with a small yaw rate first, then a fast flick. */
    for(int i=0;i*dt<.50f;i++){
        float t=i*dt;
        float beta=9.f-36.f*t;
        float peak=fminf(1.4f,fabsf(beta-2.9f)/9.f);
        w=native_grip_step_control(&s,dt,28,28*tanf(beta*.01745329252f)*dir,
                                   .98f*dir,2.94f,1,peak,peak,(t<.24f?1.f:-1.f)*dir);
        REQUIRE(w==1.f);
    }
    for(int i=0;i<hz;i++) w=sample(&s,dt,30,-1.f*dir,.26f*dir,1,.45f,.42f);
    REQUIRE(w==0);
    /* A slow parking turn can have large instantaneous yaw. */
    for(int i=0;i<hz;i++) REQUIRE(sample(&s,dt,4,.13f*dir,-.5f*dir,1,1.15f,1.20f)==0);
    for(int i=0;i<hz/2;i++) w=sample(&s,dt,4,1.2f*dir,-.5f*dir,1,1.15f,1.20f);
    REQUIRE(w==1);
}
static float step_angle(NativeGripState *s,float dt,int dir,float beta,float yaw,float stick,
                        float lo,float hi,int count){
    float speed=28.f;
    float lat=speed*tanf(dir*beta*.01745329252f);
    return native_grip_step_contacts(s,dt,speed,lat,dir*yaw,2.94f,count>=2,
                                     dir>0?lo:hi,dir>0?hi:lo,dir*stick,count);
}

static void rough_entry(int hz,int dir){
    NativeGripState s={0};
    float dt=1.f/hz, w=0;
    /* Same body movement on a flat road must still respect the rear pair. */
    for(int i=0;i<hz;i++)
        REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.45f,.48f,4)==0);
    /* Wheel lift alone, a single noisy tire, wrong rotation, or a stationary
       turn cannot enter via the new rough-surface path. */
    for(int i=0;i<hz;i++){
        REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.22f,2.4f,3)==0);
        REQUIRE(step_angle(&s,dt,dir,7.5f,.42f,-.5f,.45f,.48f,3)==0);
        REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.45f,.48f,0)==0);
        REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.45f,.48f,4)==0);
    }
    REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.2f,.2f,3)==0);
    for(int i=0;i<hz/4;i++)REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.2f,.2f,4)==0);
    REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.45f,.48f,4)==0);
    REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.35f,.38f,3)==0);
    for(int i=0;i*dt<.12f;i++){
        float next=step_angle(&s,dt,dir,7.5f,-.42f,-.5f,.45f,.48f,4);
        REQUIRE(next>=w);w=next;
    }
    REQUIRE(w==1.f);
    for(int i=0;i<hz/2;i++) REQUIRE(step_angle(&s,dt,dir,7.5f,-.42f,-.5f,-1,-1,0)==1.f);
    for(int i=0;i<hz;i++)w=step_angle(&s,dt,dir,1.f,0,0,.12f,.15f,4);
    REQUIRE(w==0.f);
}
static void slow_link(int hz,int dir){
    float dt=1.f/hz;
    for(int drive=0;drive<3;drive++){
        NativeGripState s={0};
        float w=0;
        for(int i=0;i<hz/3;i++)w=step_angle(&s,dt,dir,12.f,.4f,.1f,1.2f,1.3f,4);
        REQUIRE(w==1.f);
        for(int i=0;i*dt<1.f;i++){
            float t=i*dt;
            float beta=fmaxf(5.9f,9.f-28.f*t);
            float stick=drive?.56f:0.f;
            float yaw=.14f, slip=.60f;
            if(drive==1 && t>=.285f){
                beta=fmaxf(-12.f,5.9f-36.f*(t-.285f));
                yaw=.68f;
                stick=t<.40f?.70f:-.7f;
                slip=fabsf(beta-2.f)*.102f;
            }
            w=step_angle(&s,dt,dir,beta,yaw,stick,slip,slip+.01f,4);
            if(drive==1)REQUIRE(w==1.f);
            if(drive==0 && t>.5f)REQUIRE(w==0.f);
            if(drive==2 && t>.7f)REQUIRE(w==0.f);
        }
    }
}
int main(void){
    const int rates[]={30,60,90,120,144,240};
    for(unsigned j=0;j<sizeof rates/sizeof *rates;j++){
        simulate(rates[j],1);
        simulate(rates[j],-1);
        catch_and_link(rates[j],1);
        catch_and_link(rates[j],-1);
        for(int dir=-1;dir<=1;dir+=2){
            slow_link(rates[j],dir);
            rough_entry(rates[j],dir);
        }
    }
    NativeGripState s={0}, r={0};
    for(int i=0;i<50000;i++){
        float dt=.003f+(rand()%320)*.0001f;
        float l=(rand()%80-40)*.2f,y=(rand()%200-100)*.01f;
        float a=(rand()%200)*.01f,b=(rand()%200)*.01f;
        int ground=(i%7)!=0;
        float x=sample(&s,dt,17,l,y,ground,a,b);
        float z=sample(&r,dt,17,-l,-y,ground,b,a);
        REQUIRE(x==z);
    }
    puts("Passed: grip, parking, reverse, wheelspin, kerbs, slow transfer, flat/uneven entry, quiet exit, airborne, stale/invalid state, 50000 asymmetric frame pairs.");
    return 0;
}
