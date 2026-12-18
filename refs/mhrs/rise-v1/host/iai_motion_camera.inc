/* Bank 100 / MOT155, EXTRA_0. Both trigger tracks are motion-scoped.
   Steam and Switch keys are checked by the sample's source audit. */
#include "iai_camera_keys.h"
static struct {
    void *scope, *fov_owner;
    float weight, depth, base_fov, written_fov;
    unsigned applied, logged, generation;
} iai_camera;

static float iai_camera_weight(float frame)
{
    const float *in=iai_camera_keys[0],*out=iai_camera_keys[1];
    if(frame<in[0] || frame>=out[0]+out[1])return 0;
    if(frame>=in[0]+in[1] && frame<out[0])return 1;
    float t=frame<out[0] ? (frame-in[0])/in[1] : (frame-out[0])/out[1];
    float ease=.5f*(1-world_sin(16384u+(unsigned)(32768*t)));
    return frame<out[0] ? ease : 1-ease;
}

static void iai_camera_distance(void *camera)
{
    if(camera!=iai_camera.scope || iai_camera.applied)return;
    /* 0x998 is GU's local camera-depth input to the native quest camera.
       Match the direction used by the existing sacred-sheathe local-Z adapter. */
    float d=real(camera,0x998), offset=-100.f*iai_camera_keys[0][3]*iai_camera.weight;
    iai_camera.depth=d;
    set_real(camera,0x998,d+(d<0 ? offset : -offset));
    iai_camera.applied=1;
}

static void iai_camera_update(void *camera)
{
    /* Native projections and HUD markers both read the resolved camera object. */
    if(camera==iai_camera.fov_owner){
        if(real(camera,0x3c)==iai_camera.written_fov)
            set_real(camera,0x3c,iai_camera.base_fov);
        iai_camera.fov_owner=0;
    }
    void *a=(void *)(uptr)word(camera,0x85c);
    int active=iai_host_enabled && local_guild(a) && world.move==W_BIG &&
               u16(a,ACTION)==248 && u16(a,MOTION)==0x5ef && (short)u16(a,HP)>0;
    float frame=active?real(a,FRAME):0;
    float weight=iai_camera_weight(frame);
    if(!active || iai_camera.generation!=bind_generation)iai_camera.logged=0;
    iai_camera.generation=bind_generation;
    iai_camera.scope=weight>0?camera:0;
    iai_camera.weight=weight;
    iai_camera.applied=0;
    world_sacred_camera_update(camera);
    if(iai_camera.applied)set_real(camera,0x998,iai_camera.depth);
    iai_camera.scope=0;
    float fov=real(camera,0x3c);
    if(weight>0 && fov>1 && fov<160){
        iai_camera.base_fov=fov;
        iai_camera.written_fov=fov+iai_camera_keys[0][2]*weight;
        iai_camera.fov_owner=camera;
        set_real(camera,0x3c,iai_camera.written_fov);
    }
    if(active){
        unsigned stages=(frame>=19?1:0)|(frame>=25?2:0)|(frame>=132?4:0)|(frame>=172?8:0);
        if(stages!=iai_camera.logged){
            iai_camera.logged=stages;
            log_event("iai_motion_camera",(unsigned)frame,(unsigned)(1000*weight),
                      (unsigned)(1000*real(camera,0x3c)),iai_camera.applied);
        }
    }
}

