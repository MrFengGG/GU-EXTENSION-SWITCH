/* Private native sound resources. The probe mailbox exists only in an explicit
 * audio development build; it does not infer or substitute source events. */
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
#include "world_audio_events.h"
#include "world_audio_index.h"
static const WAudioCueRange *world_audio_active_range;
static unsigned world_audio_range_source=~0u;
static void *world_audio_archive,*world_audio_request;
static unsigned world_audio_failed,world_audio_ready;
#if ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
static void *world_native_audio_request(void **archive,const char *path,const char *request_path)
{
    if(!*archive){
        void *manager=*(void **)(main_base+0x2126a64);if(!manager)return 0;
        uptr *vt=*(uptr **)manager;
        *archive=((void *(*)(void *,void *,const char *,unsigned))vt[0x30/4])
            (manager,(void *)(main_base+0x2124df0),path,1);
        if(!*archive)return 0;
    }
    void *loaded=*archive;
    if((byte(loaded,0x50)&0x51)!=1)return 0;
    unsigned count=word(loaded,0x68);
    void **resources=*(void ***)((uptr)loaded+0x64);
    if(!resources)return 0;
    for(unsigned i=0;i<count;++i){
        void *r=resources[i];
        if(r&&word(r,0)==main_base+0x1794210&&(byte(r,0x50)&0x51)==1&&
           world_resource_path((const char *)r+8,request_path))
            return r;
    }
    return 0;
}

static void *world_iai_hit_archive,*world_iai_hit_request;
static void world_iai_hit_audio_ready(void)
{
    if(world_iai_hit_request)return;
    /* Stock Long Sword mat.arc, request 163 -> swo_hit_iron. */
    world_iai_hit_request=world_native_audio_request(&world_iai_hit_archive,"arc/weapon/w07/snd/mat",
        "sound/se/pl/wp/swo/com/snd_wp_swo_com");
}
static void world_iai_hit_audio(void *a,const float *point)
{
    void *sm=*(void **)(main_base+0x1896f5c);if(!sm||!world_iai_hit_request)return;
    ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
        (sm,byte(a,0x111a)?13:12,world_iai_hit_request,163,a,point,a);
    log_event("world_iai_hit_feedback",(u32)(uptr)a,163,u16(a,0x3072),(u32)real(a,FRAME));
}

typedef struct {float frame;unsigned short first,count;u32 event;} RiseSoundCue;
#include "rise_longsword_audio.h"
#include "rise_scroll_audio.h"
static void *world_rise_audio_archive,*world_rise_audio_request;
static struct {void *owner;u32 epoch,motion,bind,cursor,rng;} world_rise_audio;

/* Sunbreak raises the three one-shots when it spends each spirit level.
 * Tying them to the payment also covers levelling during a step or a hold. */
static void *world_sacred_sound_archive,*world_sacred_sound_request;
static void world_sacred_charge_audio(void *a,unsigned level)
{
    if(level<1||level>3||!world_sacred_sound_request)return;
    void *sm=*(void **)(main_base+0x1896f5c);
    if(!sm)return;
    float point[4]={real(a,0x40),real(a,0x44)+80,real(a,0x48),0};
    ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
        (sm,byte(a,0x111a)?13:12,world_sacred_sound_request,level-1,a,point,a);
    log_event("world_sacred_charge_audio",(u32)(uptr)a,level,level-1,(u32)world.sacred_frame);
}
static void world_rise_audio_tick(void *a)
{
    if(!world_sacred_sound_request)
        world_sacred_sound_request=world_native_audio_request(&world_sacred_sound_archive,
            "arc/forge/rise_sacred_charge","sound/se/forge/rise_charge/snd_charge");
    if(!world_rise_audio_request){
        world_rise_audio_request=world_native_audio_request(&world_rise_audio_archive,
            "arc/forge/rise_longsword","sound/se/forge/rise_ls/snd_rise_ls");
        if(!world_rise_audio_request)return;
    }
    enum { STEP_CUE=WORLD_DRAW_DOUBLE_SLOT-WORLD_SACRED_FIRST_SLOT+1,
           SHEATHE_CUE=STEP_CUE+WORLD_SACRED_STEP_LAST_SLOT-WORLD_SACRED_STEP_FIRST_SLOT+1 };
    unsigned motion=u16(a,MOTION),slot=motion-0x500-WORLD_SACRED_FIRST_SLOT;
    unsigned action=u16(a,ACTION);
    const RiseSoundCue *cues=rise_sound_cues;
    const unsigned short *offsets=rise_sound_offsets;
    if(world_iai_put_away.actor==a&&motion==WORLD_RISE_SHEATHE_MOTION&&world_iai_put_away_active(a)){
        slot=SHEATHE_CUE;
    }else if(motion>=0x500+WORLD_SACRED_STEP_FIRST_SLOT&&motion<=0x500+WORLD_SACRED_STEP_LAST_SLOT&&
             u16(a,STATE)==16&&action==w_action(W_SACRED)){
        slot=STEP_CUE+motion-0x500-WORLD_SACRED_STEP_FIRST_SLOT;
    }else if(world.move==W_SACRED&&world.source>=W_SACRED_UPPER_FROM_RELEASE&&
             world.source<=W_SACRED_SPIRIT_TWO_FROM_AUTO&&motion==0x500+world.slot&&
             u16(a,STATE)==16&&action==w_action(W_SACRED)){
        slot=SHEATHE_CUE+1+world.source-W_SACRED_UPPER_FROM_RELEASE;
    }else if(world.move==W_SCROLL_SWAP&&world.source>=W_SWAP_DRAWN&&world.source<=W_SWAP_SPRINT&&
             motion==0x500+world.slot&&u16(a,STATE)==16&&action==w_action(W_SCROLL_SWAP)){
        slot=world.source-W_SWAP_DRAWN;
        cues=rise_scroll_sound_cues;
        offsets=rise_scroll_sound_offsets;
    }else if(world.move==W_SCROLL_SWAP&&w_swap_is_evade(world.source)&&
             motion==0x500+world.slot&&u16(a,STATE)==16&&action==w_action(W_SCROLL_SWAP)){
        slot=world.source-W_SWAP_EVADE_FORWARD;
        cues=rise_scroll_evade_sound_cues;
        offsets=rise_scroll_evade_sound_offsets;
    }else if(world.move==W_SCROLL_SWAP&&world.source>=W_SWAP_UPPER_START&&
             world.source<=W_SWAP_SPIRIT_START&&motion==0x500+world.slot&&
             u16(a,STATE)==16&&action==w_action(W_SCROLL_SWAP)){
        slot=world.source-W_SWAP_UPPER_START;
        cues=rise_scroll_follow_sound_cues;
        offsets=rise_scroll_follow_sound_offsets;
    }else if(u16(a,STATE)!=16||slot>=STEP_CUE||
       action!=(slot<WORLD_SACRED_SLOT_COUNT?w_action(W_SACRED):
                motion==0x500+WORLD_DRAW_DOUBLE_SLOT?w_action(W_DRAW_DOUBLE):WORLD_DIVIDING_ACTION)){
        world_rise_audio.owner=0;
        return;
    }
    void *sm=*(void **)(main_base+0x1896f5c);if(!sm)return;
    unsigned epoch=byte(a,AREA);
    if(world_rise_audio.owner!=a||world_rise_audio.epoch!=epoch||
       world_rise_audio.motion!=motion||world_rise_audio.bind!=bind_generation){
        world_rise_audio.owner=a;world_rise_audio.epoch=epoch;world_rise_audio.motion=motion;
        world_rise_audio.bind=bind_generation;world_rise_audio.cursor=offsets[slot];
    }
    float frame=real(a,FRAME);
    unsigned end=offsets[slot+1];
    while(world_rise_audio.cursor<end){
        const RiseSoundCue *cue=cues+world_rise_audio.cursor;
        if(!(frame>=cue->frame))break;
        ++world_rise_audio.cursor;
        unsigned r=world_rise_audio.rng;
        if(!r)r=sample_sequence^0x9e3779b9u;
        r^=r<<13;r^=r>>17;r^=r<<5;
        world_rise_audio.rng=r;
        unsigned request=cue->first+r%cue->count;
        float point[4]={real(a,0x40),real(a,0x44)+80,real(a,0x48),0};
        ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
            (sm,byte(a,0x111a)?13:12,world_rise_audio_request,request,a,point,a);
        log_event("world_rise_audio",(u32)(uptr)a,cue->event,request,(motion<<16)|(unsigned)frame);
    }
}
#endif
#if ML_WORLD_AUDIO_PROBE
static volatile unsigned world_audio_probe_command;
#else
static const unsigned world_audio_probe_command;
#endif
static unsigned world_audio_seen[(WORLD_AUDIO_CUE_COUNT+31)/32],world_audio_actor,world_audio_epoch,world_audio_sample;
static float world_audio_clock;
typedef struct {unsigned active,request,actor,epoch;float remaining,point[3];} WAudioJob;
static WAudioJob world_audio_jobs[16];
#if WORLD_AUDIO_WEAPON
static unsigned world_audio_last_choice[WORLD_AUDIO_WEAPON_GROUP_COUNT],world_audio_rng;
static u32 (*world_audio_original_position)(void *);
static unsigned world_audio_live_actor,world_audio_live_epoch;
typedef struct {unsigned serial,actor,epoch;} WAudioSpatialVoice;
static WAudioSpatialVoice world_audio_spatial_voices[128];
static unsigned world_audio_weapon_point(void *a,unsigned request,float *point)
{
    if(request<6||request>=WORLD_AUDIO_CONDITIONAL_FIRST)return 0;
#if WORLD_AUDIO_GROUND
    if(request==WORLD_AUDIO_HELM_WAVE)return 0;
#endif
    void *weapon=(void *)(uptr)word(a,0x23a0);
    if(!weapon||word(weapon,0x30)!=(u32)(uptr)a||word(weapon,0x13d0)!=9)return 0;
    uptr map=word(weapon,0x498);if(!map)return 0;
    const float *m=world_raw_bone(weapon,*(const unsigned char *)map);
    if(!m)return 0;
    const float *offset=world_audio_weapon_points[request];
    for(unsigned k=0;k<3;++k)point[k]=m[12+k]+m[k]*offset[0]+m[4+k]*offset[1]+m[8+k]*offset[2];
    return 1;
}
static u32 world_audio_position(void *voice)
{
    /* This native callback runs immediately before distance/panning is
     * evaluated. Only our private requests are changed; the normal mixer,
     * attenuation and voice lifecycle still belong to GU. */
    if(world_audio_ready&&word(voice,12)==(u32)(uptr)world_audio_request&&word(voice,172)==1&&
       word(voice,20)==world_audio_live_actor&&world_audio_live_actor){
        void *manager=*(void **)(main_base+0x2126d8c);
        uptr first=(uptr)manager+64,at=(uptr)voice;
        if(manager&&at>=first&&(at-first)%2784==0&&(at-first)/2784<128){
            WAudioSpatialVoice *v=world_audio_spatial_voices+(at-first)/2784;
            unsigned serial=word(voice,52),actor=world_audio_live_actor;
            if(v->serial!=serial||v->actor!=actor){
                *v=(WAudioSpatialVoice){serial,actor,world_audio_live_epoch};
                if(word(voice,16)>=6)log_event("world_audio_follow",actor,word(voice,16),at,serial);
            }
            void *a=(void *)(uptr)actor;float point[3];
            if(v->epoch==world_audio_live_epoch&&word(a,0)==main_base+VT&&
               byte(a,AREA)==v->epoch&&(int16_t)u16(a,HP)>0&&world_audio_weapon_point(a,word(voice,16),point))
                for(unsigned k=0;k<3;++k)set_real(voice,64+4*k,point[k]);
        }
    }
    return world_audio_original_position(voice);
}
static unsigned world_audio_install(void)
{
    if(*(u32 *)(main_base+0xbe28c4)!=0xe92d4ff0u||*(u32 *)(main_base+0xbe28c8)!=0xe28db01cu)return 0;
    forge_hook_create((void *)(main_base+0xbe28c4),(void *)world_audio_position,(void **)&world_audio_original_position);
    return world_audio_original_position!=0;
}
#endif

static void world_audio_play(void *a,unsigned request,const float *point)
{
    void *sm=*(void **)(main_base+0x1896f5c);if(!sm||!world_audio_ready)return;
    ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
        (sm,byte(a,0x111a)?13:12,world_audio_request,request,a,point,a);
    log_event("world_audio_play",(u32)(uptr)a,request,(u32)(uptr)world_audio_request,(u32)(world_audio_clock*1000000));
}
static void world_audio_begin(void *a)
{
    for(unsigned i=0;i<sizeof(world_audio_seen)/sizeof(*world_audio_seen);++i)world_audio_seen[i]=0;
    world_audio_actor=(u32)(uptr)a;world_audio_epoch=byte(a,AREA);
}
static void world_audio_schedule(void *a,unsigned request,float delay,const float *point)
{
    if(delay<=0){world_audio_play(a,request,point);return;}
    for(unsigned i=0;i<16;++i)if(!world_audio_jobs[i].active){
        world_audio_jobs[i]=(WAudioJob){1,request,(u32)(uptr)a,byte(a,AREA),delay,{point[0],point[1],point[2]}};
        return;
    }
    log_event("world_audio_queue_full",(u32)(uptr)a,request,0,0);
}
#if WORLD_AUDIO_WEAPON
static void world_audio_weapon(void *a,unsigned source_request)
{
    log_event("world_weapon_audio_cue",(u32)(uptr)a,source_request,(u32)(real(a,FRAME)*1000),world.source);
    for(unsigned i=0;i<WORLD_AUDIO_WEAPON_GROUP_COUNT;++i){
        const WAudioWeaponGroup *g=world_audio_weapon_groups+i;if(g->source_request!=source_request)continue;
        if(!world_audio_rng)world_audio_rng=(u32)(uptr)a^sample_sequence^0x9e3779b9u;
        unsigned r=world_audio_rng;r^=r<<13;r^=r>>17;r^=r<<5;world_audio_rng=r;
        unsigned last=world_audio_last_choice[i],count=g->count;
        unsigned choice=r%(last&&count>1?count-1:count);
        if(last&&count>1&&choice>=last-1)++choice;
        world_audio_last_choice[i]=choice+1;
        unsigned request=world_audio_weapon_choices[g->offset+choice];
        float point[3]={real(a,0x40),real(a,0x44),real(a,0x48)};
        world_audio_weapon_point(a,request,point);
        world_audio_schedule(a,request,g->delay,point);
        log_event("world_weapon_audio_choice",(u32)(uptr)a,source_request,request,i);
    }
}
#endif
static void world_audio_epv(void *a,unsigned request,const float *origin)
{
    if(!world_audio_ready)return;
    unsigned yaw=word(a,HEADING);
    void *camera=(void *)(uptr)world_camera_object;
    if(camera&&word(camera,0x85c)==(u32)(uptr)a){
        float x=origin[0]-real(camera,0x40),z=origin[2]-real(camera,0x48);
        if(x*x+z*z>.00001f)yaw=world_direction(x,z);
    }
    float sn=world_sin(yaw),co=world_sin(yaw+16384);
    log_event("world_audio_cue",(u32)(uptr)a,request,(u32)(real(a,FRAME)*1000),(u32)(world_audio_clock*1000000));
    for(unsigned n=0;n<sizeof(world_audio_stems)/sizeof(*world_audio_stems);++n){
        const WAudioStem *stem=world_audio_stems+n;if(stem->source_request!=request)continue;
        float p[3]={origin[0]+co*stem->x+sn*stem->z,origin[1]+stem->y,origin[2]-sn*stem->x+co*stem->z};
        world_audio_schedule(a,stem->request,stem->delay,p);
    }
}
#if WORLD_AUDIO_GROUND
static void world_audio_blade(void *a,const float *point)
{
    world_audio_play(a,WORLD_AUDIO_HELM_WAVE,point);
}
static void world_audio_tail(void *a,float delay,const float *point)
{
    /* Preserve EPV spatial offsets at submission, including the two voices. */
    for(unsigned i=0;i<sizeof(world_audio_jobs)/sizeof(*world_audio_jobs);++i)if(!world_audio_jobs[i].active){
        world_audio_jobs[i]=(WAudioJob){1,25530,(u32)(uptr)a,byte(a,AREA),delay,{point[0],point[1],point[2]}};return;
    }
    log_event("world_audio_queue_full",(u32)(uptr)a,25530,0,0);
}
#else
static void world_audio_blade(void *a,const float *point){(void)a;(void)point;}
static void world_audio_tail(void *a,float d,const float *p){(void)a;(void)d;(void)p;}
#endif
static void world_audio_tick(void *a)
{
#if ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
    world_iai_hit_audio_ready();
#endif
    if(world_audio_failed)return;
#if WORLD_AUDIO_WEAPON
    world_audio_live_actor=(u32)(uptr)a;world_audio_live_epoch=byte(a,AREA);
#endif
    if(!world_audio_archive){
        void *manager=*(void **)(main_base+0x2126a64);if(!manager)return;
        uptr *vt=*(uptr **)manager;
        world_audio_archive=((void *(*)(void *,void *,const char *,unsigned))vt[0x30/4])
            (manager,(void *)(main_base+0x2124df0),"arc/forge/world_audio",1);
        if(!world_audio_archive){world_audio_failed=1;return;}
        log_event("world_audio_queued",(u32)(uptr)a,(u32)(uptr)world_audio_archive,(u32)(uptr)&world_audio_probe_command,0);
    }
    if(!world_audio_ready){
        unsigned flags=byte(world_audio_archive,0x50);
        if(flags&0x50){world_audio_failed=1;log_event("world_audio_failed",(u32)(uptr)a,flags,0,0);return;}
        if(!(flags&1))return;
        unsigned n=word(world_audio_archive,0x68);void **objects=*(void ***)((uptr)world_audio_archive+0x64);
        if(n!=WORLD_AUDIO_RESOURCE_COUNT||!objects)return;
        for(unsigned i=0;i<n;++i){
            if(!objects[i])return;
            unsigned child=byte(objects[i],0x50);
            if(child&0x50){world_audio_failed=1;log_event("world_audio_failed",(u32)(uptr)a,child,i,0);return;}
            if(!(child&1))return;
            if(*(uptr *)objects[i]==main_base+0x1794210&&world_resource_path((const char *)objects[i]+8,"sound/se/pl/wp/swo/world/snd_world"))
                world_audio_request=objects[i];
        }
        if(!world_audio_request)return;
        world_audio_ready=1;
        log_event("world_audio_ready",(u32)(uptr)a,(u32)(uptr)world_audio_request,word(world_audio_request,0x68),0);
    }
    unsigned cmd=world_audio_probe_command;
#if ML_WORLD_AUDIO_PROBE
    world_audio_probe_command=0;
#endif
    if(cmd>=1&&cmd<=WORLD_AUDIO_REQUEST_COUNT)world_audio_play(a,cmd-1,(const float *)((uptr)a+0x40));
    if(world_audio_sample!=sample_sequence){
        world_audio_sample=sample_sequence;float dt=real(a,0x1c)/60.0f;
        if(dt>0&&dt<.5f)world_audio_clock+=dt;
        for(unsigned i=0;i<16;++i){
            WAudioJob *j=world_audio_jobs+i;if(!j->active)continue;
            if(j->actor!=(u32)(uptr)a||j->epoch!=byte(a,AREA)||(int16_t)u16(a,HP)<=0){j->active=0;continue;}
            if(dt>0&&dt<.5f)j->remaining-=dt;
            /* A relative countdown avoids a growing clock's float ULP
             * rounding a source0.4s delay up by a whole simulation frame. */
            if(j->remaining<=.000001f){
                if(j->request==25530)world_audio_epv(a,j->request,j->point);else world_audio_play(a,j->request,j->point);
                j->active=0;
            }
        }
    }
    if((world.move==W_GROUND && world.source!=363)||!world_bound||!world.move||world_audio_actor!=(u32)(uptr)a||world_audio_epoch!=byte(a,AREA)||
       (int16_t)u16(a,HP)<=0||u16(a,MOTION)!=0x500+world.slot)return;
    if(world_audio_range_source!=world.source){world_audio_range_source=world.source;world_audio_active_range=world_audio_cue_range(world.source);}
    if(!world_audio_active_range)return;
    for(unsigned n=0;n<world_audio_active_range->count;++n){
        unsigned i=world_audio_cue_indices[world_audio_active_range->first+n];
        const WAudioCue *cue=world_audio_cues+i;
        unsigned mask=1u<<(i%32),bucket=i/32;
        float frame=cue->frame;
        if(ML_WORLD_STYLE_ENHANCED&&world.move==W_SHEATHE&&cue->work==3000)
            frame=WORLD_SHEATHE_CLOSE_FRAME;
        if((world_audio_seen[bucket]&mask)||real(a,FRAME)<frame)continue;
        world_audio_seen[bucket]|=mask;
        if(frame<world_entry_start)continue;
        if((cue->work==2007&&!world.foresight_gauge)||((cue->request==25525||cue->work==2005)&&!world.rank))continue;
#if WORLD_AUDIO_WEAPON
        if(!cue->work){world_audio_weapon(a,cue->request);continue;}
#endif
        float origin[3];for(unsigned k=0;k<3;++k)origin[k]=real(a,0x40+4*k);
        /* Source work3014 uses helper47 composed with its parent function12.
         * Other Iai work records use the effect's anchored actor position. */
        if(cue->work==3014)world_joint47(a,origin);
        world_audio_epv(a,cue->request,origin);
    }
}
#endif
