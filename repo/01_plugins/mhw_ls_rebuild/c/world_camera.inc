/* Source Iai trigger31 requests an absolute camera turn twice (20/37).
 * World camera150/340 telemetry proves positive pitch raises its eye, while
 * GU camera9d8 lowers it; target pitch therefore maps to -3degrees here.
 * GU yaw describes look->eye rather than eye->look, hence the half turn.
 * Source nearest-main-bone selection currently uses GU posed bones: a rig
 * adaptation, pending per-monster semantic main-bone mapping.
 */
#if ML_WORLD_PRESENTATION
/* Keep only matrices from the camera that tracks this local actor. */
static float mouth_view[16],mouth_proj[16];
static unsigned mouth_camera_actor,mouth_camera_sample;
static unsigned helm_flash_active(void *a);
static void attack_flash_tick(void *a,unsigned camera_phase);
static void mouth_camera_pose(void *camera,void *a)
{
    unsigned helm=helm_flash_active(a);
    if(!helm && (!world_bound || (uptr)a!=world_bound_actor))return;
    ((void (*)(void *,float *))(main_base+0x1c380))(camera,mouth_view);
    ((void (*)(void *,float *))(main_base+0x1c3a0))(camera,mouth_proj);
    mouth_camera_actor=(uptr)a;
    mouth_camera_sample=sample_sequence;
    if(helm)attack_flash_tick(a,1);
}

#endif
static void (*world_original_camera)(void *);
static unsigned world_camera_actor,world_camera_epoch,world_camera_seen;
static unsigned world_camera_sample,world_camera_active,world_camera_object;
static unsigned world_camera_origin[2];
static int world_camera_delta[2];
static float world_camera_age,world_camera_duration;
static unsigned world_camera_gentle;

static unsigned world_direction(float x,float z)
{
    float ax=x<0?-x:x,az=z<0?-z:z;
    unsigned lo=0,hi=16384;
    while(hi-lo>1){
        unsigned mid=(lo+hi)/2;
        if(world_sin(mid)*az<world_sin(mid+16384)*ax)lo=mid;else hi=mid;
    }
    unsigned n=(lo+hi)/2;
    if(z<0)n=32768-n;
    return (x<0?65536-n:n)&65535;
}
static void world_camera_begin(void *a)
{
    world_camera_actor=(u32)(uptr)a;world_camera_epoch=byte(a,AREA);
    world_camera_seen=world_camera_active=world_camera_gentle=0;
}
static unsigned world_camera_target(void *a,unsigned *yaw)
{
    WFollow *job=world_follow+7;
    if(!job->target||job->area!=byte(a,AREA))return 0;
    void *target=world_monster(job->uid);
    if((u32)(uptr)target!=job->target||byte(target,AREA)!=job->area)return 0;
    const float *hit=job->bone<0?0:world_raw_bone(target,(unsigned)job->bone);
    if(!hit)return 0;
    int bone=world_nearest_bone(target,a);
    const float *near=bone<0?0:world_raw_bone(target,(unsigned)bone);
    float v[3],distance=0;
    for(unsigned k=0;k<3;++k){
        float p=near?near[12+k]:real(target,0x40+4*k);
        v[k]=(p+hit[12+k]+job->point[k])*.5f-real(a,0x40+4*k);
        distance+=v[k]*v[k];
    }
    if(!(distance>2500)||!(v[0]*v[0]+v[2]*v[2]>.000001f))return 0;
    unsigned direction=world_direction(v[0],v[2]);
    if(!ml_heading_delta(direction,word(a,HEADING)))return 0;
    *yaw=(direction+32768)&65535;return 1;
}
/* The finishing pass runs after both native camera animation layers and
 * before GU builds the final view. Keep the native orbit and wall tests. */
static void (*world_original_camera_prepare)(void *);
static void (*world_original_camera_finish)(void *);
static struct {
    void *camera,*actor;
    unsigned area, tracking, round, tail, sample, air_sample;
    float last_offset, written, native, air_fraction;
    unsigned applied;
} world_lens;
/* Damp only the hunter's horizontal travel on the landing -> Iai route.
 * Orbit, vertical tracking and lens tracks retain the native solver values. */
static struct {
    unsigned active, sample, applied;
    float anchor[2], shift[2], raw[4], displayed[4];
} landing_follow;
static const unsigned follow_coords[4]={0x40,0x48,0x60,0x68};
static void world_landing_follow(void *camera,void *a,unsigned source)
{
    unsigned landing=world.move==W_LAND && u16(a,STATE)==16 && u16(a,ACTION)==w_action(W_LAND);
    if(!landing_follow.active && !landing)return;
    float x=real(a,0x40),z=real(a,0x48);
    if(!landing_follow.active){
        landing_follow.anchor[0]=x;landing_follow.anchor[1]=z;
        landing_follow.shift[0]=landing_follow.shift[1]=0;
        landing_follow.active=1;
    }
    unsigned chain=landing || source==306 || source==307 || source==363 || source==104;
    if(landing_follow.sample!=sample_sequence){
        landing_follow.sample=sample_sequence;
        float dt=real(a,0x1c);
        if(!(dt>0.f && dt<15.f))return;
        float pos[2]={x,z};
        for(unsigned k=0;k<2;++k){
            float delta=landing_follow.anchor[k]-pos[k];
            if(delta>180.f || delta< -180.f){landing_follow.active=0;return;}
            float shift=(chain?delta:landing_follow.shift[k])/(1.f+dt/7.f);
            if(shift>65.f)shift=65.f;
            if(shift< -65.f)shift=-65.f;
            landing_follow.anchor[k]=pos[k]+shift;landing_follow.shift[k]=shift;
        }
        if(!chain && landing_follow.shift[0]*landing_follow.shift[0]+landing_follow.shift[1]*landing_follow.shift[1]<.04f){
            landing_follow.active=0;return;
        }
    }
    /* Leave a shortened, obstructed camera in its native solved position. */
    float dx=real(camera,0x40)-real(camera,0x60),dy=real(camera,0x44)-real(camera,0x64);
    float dz=real(camera,0x48)-real(camera,0x68);
    if(dx*dx+dy*dy+dz*dz<400.f*400.f){landing_follow.active=0;return;}
    for(unsigned k=0;k<4;++k){
        landing_follow.raw[k]=real(camera,follow_coords[k]);
        landing_follow.displayed[k]=landing_follow.raw[k]+landing_follow.shift[k&1];
        set_real(camera,follow_coords[k],landing_follow.displayed[k]);
    }
    landing_follow.applied=1;
}
static void world_lens_restore(void *camera)
{
    if(world_lens.camera==camera && landing_follow.applied){
        for(unsigned k=0;k<4;++k)
            if(real(camera,follow_coords[k])==landing_follow.displayed[k])
                set_real(camera,follow_coords[k],landing_follow.raw[k]);
        landing_follow.applied=0;
    }
    if(world_lens.camera==camera && world_lens.applied){
        if(real(camera,0x3c)==world_lens.written)
            set_real(camera,0x3c,world_lens.native);
        world_lens.applied=0;
    }
}
static void world_camera_prepare(void *camera)
{
    /* Undo the previous display sample before GU integrates its new lens. */
    world_lens_restore(camera);
    world_original_camera_prepare(camera);
}
static void world_camera_finish(void *camera)
{
    /* Only the regular local tracking solver arms this pass. */
    void *a=(void *)(uptr)word(camera,0x85c);
    if(world_lens.camera==camera && world_lens.tracking){
        world_lens.tracking=0;
        unsigned state=a?u16(a,STATE):0;
        if(a==world_lens.actor && local_guild(a) && byte(a,AREA)==world_lens.area &&
           (int16_t)u16(a,HP)>0 && (state==1 || state==2 || state==16)){
            float raw=real(camera,0x3c),offset=raw-50.f;
            unsigned source=state==16?w_source(u16(a,MOTION)):0;
            if(world.move==W_GROUND && state==16 && u16(a,ACTION)==w_action(W_GROUND))
                source=world.source;
            world_landing_follow(camera,a,source);
            if(source==109){
                /* Retain one roundslash accent. The stock track sweeps
                 * over 21 degrees; the training reference is much quieter. */
                offset*=.30f;
                world_lens.round=1;world_lens.tail=0;
            }else{
                if(world_lens.round){
                    world_lens.tail=source==306 || source==307 || source==363 || source==104 ||
                        (state==16 && u16(a,ACTION)==w_action(W_SHEATHE));
                    world_lens.round=0;
                }
                if(world_lens.tail){
                    /* GU reuses the outgoing roundslash lens with the clock of
                     * each new helper and attack clip. Keep the release across
                     * the combo and hand it back at a neutral tracking lens. */
                    unsigned action=u16(a,ACTION);
                    unsigned combat=state==16 && (w_guild_attack(action) || w_private(state,action));
                    if(state==16 && !combat)world_lens.tail=0;
                    else {
                        float target=combat?0.f:raw-50.f;
                        offset=world_lens.last_offset;
                        if(world_lens.sample!=sample_sequence){
                            float dt=real(a,0x1c);
                            if(dt>0 && dt<15)offset=target+(offset-target)/(1.f+dt*.14f);
                            if(offset-target>-.015f && offset-target<.015f)offset=target;
                        }
                        if(!combat && offset==target)
                            world_lens.tail=0;
                    }
                }
            }
            world_lens.sample=sample_sequence;
            world_lens.last_offset=offset;
            if(raw>28.f && raw<85.f){
                /* Keep the native field of view underneath the action accents.
                 * The host's user-selected projection multiplier still applies. */
                world_lens.native=raw;world_lens.written=50.f+offset+3.f*world_lens.air_fraction;
                set_real(camera,0x3c,world_lens.written);world_lens.applied=1;
            }
        }else {world_lens.round=world_lens.tail=landing_follow.active=0;}
    }
    world_original_camera_finish(camera);
#if ML_WORLD_PRESENTATION
    if(a && local_guild(a))mouth_camera_pose(camera,a);
#endif
}
static void world_camera(void *camera)
{
    void *a=(void *)(uptr)word(camera,0x85c);
    if(local_guild(a)){
        if(world_lens.camera!=camera || world_lens.actor!=a || world_lens.area!=byte(a,AREA)){
            landing_follow.active=landing_follow.applied=0;
            world_lens.round=world_lens.tail=0;world_lens.applied=0;world_lens.air_fraction=0;
        }
        world_lens.camera=camera;world_lens.actor=a;world_lens.area=byte(a,AREA);
        world_lens.tracking=1;
    }
    unsigned valid=local_guild(a)&&world_camera_actor==(u32)(uptr)a&&
        world_camera_epoch==byte(a,AREA)&&(int16_t)u16(a,HP)>0;
    if(!valid)world_camera_active=0;
    else {
        if(world_camera_object!=(u32)(uptr)camera){
            world_camera_object=(u32)(uptr)camera;world_camera_active=0;
            log_event("world_camera_owner",(u32)(uptr)a,(u32)(uptr)camera,word(camera,0x9e0),word(camera,0x9e4));
        }
        unsigned fresh=world_camera_sample!=sample_sequence;float step=0;
        if(fresh){
            world_camera_sample=sample_sequence;
            float dt=real(a,0x1c)/60;
            if(dt>0&&dt<.5f){
                step=dt;
                if(world.move==W_BIG&&u16(a,STATE)==16&&u16(a,ACTION)==w_action(W_BIG)&&
                   u16(a,MOTION)==0x500+world.slot){
                    float frame=real(a,FRAME);
                    for(unsigned i=0;i<2;++i)if(!(world_camera_seen&(1u<<i))&&frame>=(i?37:20)){
                        world_camera_seen|=1u<<i;
                        unsigned yaw;
                        if(!(world_lens.tail && world_camera_gentle) && world_camera_target(a,&yaw)){
                            world_camera_origin[0]=word(camera,0x9e0)&65535;
                            world_camera_origin[1]=word(camera,0x9e4)&65535;
                            world_camera_delta[0]=ml_heading_delta((65536-546),world_camera_origin[0]);
                            world_camera_delta[1]=ml_heading_delta(yaw,world_camera_origin[1]);
                            /* Source TIML float keys0:.7 and37:.4, linear.
                             * Sample at the consumed frame, not at nominal20. */
                            world_camera_duration=w_float(world.source,W_FLOAT_CAMERA,frame);
                            world_camera_gentle=world_lens.tail;
                            if(world_camera_gentle){
                                /* A nearby target can pass behind the hunter
                                 * during Iai. Keep the follow-through in view. */
                                const int bounds[2]={1092,4551}; /* 6 and 25 degrees */
                                for(unsigned k=0;k<2;++k){
                                    if(world_camera_delta[k]>bounds[k])world_camera_delta[k]=bounds[k];
                                    if(world_camera_delta[k]< -bounds[k])world_camera_delta[k]=-bounds[k];
                                }
                                if(world_camera_duration<.65f)world_camera_duration=.65f;
                            }
                            world_camera_age=0;world_camera_active=1;
                            log_event("world_camera_request",(u32)(uptr)a,i,yaw,(u32)(world_camera_duration*1000000));
                        }
                    }
                }
            }
        }
        if(world_camera_gentle && world.move!=W_BIG)world_camera_active=0;
        if(world_camera_active){
            float t=world_camera_age/world_camera_duration;if(t>1)t=1;
            float q=1-t;q*=q;float ease=world_camera_gentle?t*t*(3.f-2.f*t):1-q*q;
            for(unsigned k=0;k<2;++k){
                unsigned angle=(world_camera_origin[k]+(int)(world_camera_delta[k]*ease))&65535;
                put(camera,0x9e8+4*k,angle);put(camera,0x9e0+4*k,angle);put(camera,0x9d8+4*k,angle);
            }
            if(t>=1){world_camera_active=0;log_event("world_camera_done",(u32)(uptr)a,word(camera,0x9e0),word(camera,0x9e4),0);}
            /* Original samples the current clock, then advances it. The
             * read-only training trace agrees with a one-frame clock lag. */
            world_camera_age+=step;
        }
    }
    /* Keep GU's floor/obstruction constraints and eye-position calculation. */
    world_original_camera(camera);
    if(world_lens.tracking && world_lens.camera==camera && world_lens.actor==a){
        /* A rising helm breaker increasingly frames the ground in the World
         * reference. Preserve the requested orbit, including right-stick input.
         * 09d8 is the solved pitch for this tick, 09e0 is the player's pitch. */
        if(world_lens.air_sample!=sample_sequence){
            world_lens.air_sample=sample_sequence;
            float target=0.f,dt=real(a,0x1c);
            if(world_air_owner(a) && world.move>=W_RISE && world.move<=W_DOWN){
                target=(real(a,0x44)-real(a,0x10f0))/460.f;
                if(!(target>0.f))target=0.f;
                if(target>1.f)target=1.f;
                target=target*target*(3.f-2.f*target);
            }
            if(dt>0.f && dt<15.f)
                world_lens.air_fraction+=(target-world_lens.air_fraction)*(dt/(5.f+dt));
            if(world_lens.air_fraction<.001f)world_lens.air_fraction=0;
        }
        int pitch=(int16_t)u16(camera,0x9d8);
        int downward=(int)(1820.f*world_lens.air_fraction);
        if(pitch>-11832 && downward>0){
            pitch-=downward;
            if(pitch < -11832)pitch=-11832;
            put(camera,0x9d8,(unsigned)pitch&65535);
        }
    }
}
