/* FH2 1.0.0.64. The three follow cameras share this native orbit calculation.
   The game consumes its spring heading twice, for the eye and for the target.
   Override it for this calculation only, leaving collision and spring history
   to the game and to any Extra Options camera tuning. */
#include "spin_camera.h"

typedef struct {
    void *camera, *body;
    ULONGLONG stamp;
    SpinCameraState state;
} ChaseSpinView;

typedef struct {
    unsigned char *camera;
    ChaseSpinView *view;
    float dt, native_heading;
    int restored_heading_needed, sampled;
    unsigned char cut;
} ChaseSpinFrame;

static _Thread_local ChaseSpinView spin_views[3];
static _Thread_local ChaseSpinFrame *spin_frame;
static volatile LONG spin_announced;

static void chase_spin_heading(FH2Context *ctx, void *user) {
    (void)user;
    ChaseSpinFrame *frame = spin_frame;
    if (!frame || frame->sampled || frame->camera != (void *)(uintptr_t)ctx->rbx) return;
    frame->sampled = 1;
    unsigned char *camera = frame->camera;
    ChaseSpinView *view = frame->view;
    int enabled;
    AcquireSRWLockShared(&lock);
    enabled = camera_enabled && stabilize_spins;
    ReleaseSRWLockShared(&lock);
    unsigned char *target = ptr(camera+8);
    for (int depth=0; depth<3 && target && vt(target,0x2e79540); ++depth) target=ptr(target+8);
    unsigned char *body = target && (vt(target,0x2c5ce28) || vt(target,0x2e6b348))
                           ? ptr(target+0x4be8) : NULL;
    unsigned char *manager=ptr(base+0x365d7c8), *controller=ptr(manager?manager+0xab28:NULL);
    /* These are the native orbit controller's look-around and look-back flags.
       Its residual angle is also respected while the player releases the look. */
    unsigned char orbit=0, rear=0;
    float manual=0, requested_look=0, heading=0, axis[3], velocity[3];
    if (!enabled || frame->cut || !body || (!vt(body,0x2eb4bb8) && !vt(body,0x2eb5e18)) ||
        !controller || !gameplay(controller) || !readmem(camera+0x208,&orbit,1) ||
        !readmem(camera+0x218,&rear,1) || !readmem(camera+0x20c,&manual,sizeof(manual)) ||
        !readmem(camera+0x224,&requested_look,sizeof(requested_look)) ||
        rear || !isfinite(manual) || !isfinite(requested_look) || fabsf(manual)>0.035f ||
        (orbit && fabsf(requested_look)>0.035f) ||
        !readmem(camera+0x1c0,&heading,sizeof(heading)) ||
        !readmem(body-0x360,axis,sizeof(axis)) || !readmem(body-0x350,velocity,sizeof(velocity)) ||
        !isfinite(axis[0]) || !isfinite(axis[2]) || hypotf(axis[0],axis[2])<0.5f) {
        spin_camera_reset(&view->state);
        return;
    }
    ULONGLONG now=GetTickCount64();
    if (camera!=view->camera || body!=view->body || now-view->stamp>250)
        spin_camera_reset(&view->state);
    view->camera=camera;
    view->body=body;
    view->stamp=now;
    /* The native yaw spring uses atan2(-axis.z,-axis.x) on this title. */
    float output=heading;
    if (spin_camera_step(&view->state,frame->dt,atan2f(-axis[2],-axis[0]),
                         atan2f(-velocity[2],-velocity[0]),hypotf(velocity[0],velocity[2]),
                         heading,&output)) {
        frame->native_heading=heading;
        frame->restored_heading_needed=1;
        memcpy(camera+0x1c0,&output,sizeof(output));
        if (api->log && !InterlockedCompareExchange(&spin_announced,1,0))
            api->log(mod,"360 chase stabilization engaged during a moving spin.");
    }
}

static void chase_native_orbit(void *camera,float dt,unsigned char cut,int index) {
    ChaseSpinFrame frame={.camera=camera,.view=&spin_views[index],.dt=dt,.cut=cut};
    ChaseSpinFrame *outer=spin_frame;
    spin_frame=&frame;
    original_chase[index](camera,dt,cut);
    spin_frame=outer;
    if (frame.restored_heading_needed)
        memcpy(frame.camera+0x1c0,&frame.native_heading,sizeof(frame.native_heading));
    if (!frame.sampled) spin_camera_reset(&frame.view->state);
}

static void setup_spin_camera(void) {
    /* Both the stock heading spring and the optional Extra Options one return
       before this verified instruction. Manual orbit is composed afterwards. */
    static const unsigned char orbit_begin[]={
        0x4c,0x8d,0x44,0x24,0x38,0x48,0x8d,0x54,0x24,0x3c,
        0xc5,0xfa,0x10,0x83,0xf8,0x01,0x00,0x00,
        0xc5,0xfa,0x58,0x8b,0xc0,0x01,0x00,0x00
    };
    unsigned char actual[sizeof(orbit_begin)];
    FH2Hook *hook=NULL;
    if (readmem(base+0x103c8f7,actual,sizeof(actual)) && !memcmp(actual,orbit_begin,sizeof(actual)))
        hook=api->hook_instruction(mod,"Chase camera spin stabilization",base+0x103c8f7,chase_spin_heading,NULL);
    api->log(mod,hook && api->enable_hooks(mod,hook) ? "360 chase stabilization ready." :
             "360 chase stabilization unavailable on this build.");
}
