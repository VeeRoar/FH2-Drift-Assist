/* Street-inspired rack adjustment. Units: beta/flow/target in degrees,
   growth in deg/s and body yaw in rad/s. All tuning below is local.
   This has no history: on release, reversal or loss of ground the old
   side cannot feed the following command. The normal rack still owns
   angle, both manual ranges, driver slew settings and physical stops. */
#ifndef STREET_OVERLAY_H
#define STREET_OVERLAY_H
#include "front_drive.h"
typedef struct {float extra,boost;} StreetCorrection;
static inline StreetCorrection street_catch(
        const DriveFrame *f,const DriveState *pull,float dt,float speed,
        float beta,float yaw,float growth,float flow,float demand,
        float blend,float window,float driver){
    StreetCorrection result={0};
    if(!f->valid || !(f->mix>.6f && f->mix<=1 && dt>0 && dt<=.08f &&
       speed>6 && speed<180 && fabsf(beta)<85 && fabsf(yaw)<6 &&
       fabsf(growth)<300 && fabsf(flow)<90 && fabsf(driver)<=1 &&
       beta*flow>0 && beta*yaw<0 && blend>0 && window>0))return result;
    for(int j=0;j<4;j++)if(!(fabsf(f->sr[j])<=100 && fabsf(f->sa[j])<=100 &&
                            fabsf(f->fx[j])<1000))return result;
    float side=copysignf(1,beta);
    float hand=side*driver;
    /* Never fight a deliberate transition, even before yaw changes sign.
       Yield to the existing front-traction window when it is working. */
    float g=blend*fd_smooth(f->mix,.60f,1)*fd_smooth(speed,6,11)*
            fd_smooth(fabsf(beta),7,22)*(1-fd_smooth(fabsf(beta),65,84))*
            fd_smooth(growth,-22,0)*(1-fd_smooth(-hand,0,.24f))*
            (1-fd_smooth(fabsf(pull->shift),0,.35f));
    if(!(g>0))return result;
    float spin=fd_smooth(fabsf(yaw),.22f,1.9f);
    float rising=fd_smooth(growth,1,37);
    /* Retain a fraction of the *difference* between the two calibrated
       full-stick tails. Never multiply the existing assist by their ratio.
       The extra window available beyond 30 degrees is also bounded. */
    float hold=(.070f-.025f)*fminf(fabsf(flow),40)*fd_smooth(hand,0,1);
    float range=fminf(10,.1f*fabsf(flow))-fminf(3,.1f*fabsf(flow));
    float aid=(.38f+.55f*rising)*spin+.52f*hold+.30f*range;
    float cap=fminf(2.4f,.25f*window);
    /* No extra target on the wrong side of the driver's request, or new
       drag towards centre. Keep the original rate on an unwinding rack. */
    result.extra=side*g*fd_smooth(side*demand,0,6)*(.35f+.65f*spin)*fminf(cap,aid);
    result.boost=g*spin*(.065f+.055f*rising);
    return result;
}
#endif
