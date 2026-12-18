/* Private native sound resources. The probe mailbox exists only in an explicit
 * audio development build; it does not infer or substitute source events. */
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
#include "world_audio_events.h"
#include "world_audio_index.h"
static const WAudioCueRange *world_audio_active_range;
static unsigned world_audio_range_source=~0u;
static void *world_audio_archive,*world_audio_request;
static unsigned world_thrust_charge_played,world_thrust_release_played;
static unsigned world_audio_failed,world_audio_ready,world_audio_native_count;
#if ML_WORLD_AUDIO_PROBE
static volatile unsigned world_audio_probe_command;
#else
static const unsigned world_audio_probe_command;
#endif
static unsigned world_audio_seen[(WORLD_AUDIO_CUE_COUNT+31)/32],world_audio_actor,world_audio_epoch,world_audio_sample;
static float world_audio_clock;
typedef struct {unsigned active,request,actor,epoch;float remaining,point[3];} WAudioJob;
static WAudioJob world_audio_jobs[16];
/* Matches the order of aliases written by stage_v11_iai_miss_audio.py. */
static const unsigned world_audio_iai_rows[]={2,3,4,5,28,29,9};
enum {
    WORLD_IAI_ALIAS_END=WORLD_AUDIO_REQUEST_COUNT+sizeof(world_audio_iai_rows)/sizeof(*world_audio_iai_rows),
    WORLD_IAI_CRITICAL=WORLD_IAI_ALIAS_END, WORLD_IAI_ELEMENT, WORLD_IAI_BANK_END
};
static unsigned world_audio_iai_alias(unsigned request)
{
    if(world_audio_native_count>=WORLD_IAI_ALIAS_END)
        for(unsigned i=0;i<sizeof(world_audio_iai_rows)/sizeof(*world_audio_iai_rows);++i)
            if(world_audio_iai_rows[i]==request)return WORLD_AUDIO_REQUEST_COUNT+i;
    return request;
}
#if WORLD_AUDIO_GROUND
enum { WA_HELM_FALLBACK=0x10000u, WA_HELM_TAIL=25530u };
static unsigned world_helm_wave_played;
#endif
#if WORLD_AUDIO_WEAPON
static unsigned world_audio_last_choice[WORLD_AUDIO_WEAPON_GROUP_COUNT],world_audio_rng;
static u32 (*world_audio_original_position)(void *);
static unsigned world_audio_live_actor,world_audio_live_epoch;
typedef struct {unsigned serial,actor,epoch;} WAudioSpatialVoice;
static WAudioSpatialVoice world_audio_spatial_voices[128];
static unsigned world_audio_weapon_point(void *a,unsigned request,float *point)
{
    if(request>=WORLD_AUDIO_REQUEST_COUNT&&request<WORLD_IAI_ALIAS_END && request<world_audio_native_count)
        request=world_audio_iai_rows[request-WORLD_AUDIO_REQUEST_COUNT];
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
#if ML_WORLD_AUDIO_PROBE
                if(word(voice,16)>=6)log_event("world_audio_follow",actor,word(voice,16),at,serial);
#endif
            }
            void *a=(void *)(uptr)actor;float point[3];
            if(v->epoch==world_audio_live_epoch&&word(a,0)==main_base+VT&&
               byte(a,AREA)==v->epoch&&(int16_t)u16(a,HP)>0&&world_audio_weapon_point(a,word(voice,16),point))
                for(unsigned k=0;k<3;++k)set_real(voice,64+4*k,point[k]);
        }
    }
    return world_audio_original_position(voice);
}
/* Separate voice owners let the second contact overlap the tail of the first. */
static unsigned world_iai_sound_owner[4];
enum { IAI_FIRST_CUT, IAI_FIRST_CRIT, IAI_SECOND_CRIT, IAI_SECOND_ELEMENT };
static void world_iai_queue_sound(void *manager,void *bank,unsigned row,unsigned layer,const float *point)
{
    if(!bank)return;
    float pos[5]={point[0],point[1],point[2],0,0};
    typedef uptr (*QueueHit)(void *,void *,unsigned,uptr,const float *,int,int,int,uptr,uptr,int);
    ((QueueHit)(main_base+0xbf07c4))(manager,bank,row,(uptr)&world_iai_sound_owner[layer],pos,0,1,1,0,0,0);
    log_event("world_iai_impact_sound",layer<IAI_SECOND_CRIT?1:2,row,layer,(u32)(world_elapsed*1000));
}
static void world_audio_iai_contact(void *a,const float *point,unsigned phase)
{
    void *manager=*(void **)(main_base+0x1896f38);
    if(!manager)return;
    unsigned layered=world_audio_ready && world_audio_native_count==WORLD_IAI_BANK_END;
    if(phase==1 || !layered)
        world_iai_queue_sound(manager,(void *)(uptr)word(a,0x128c),118,
                              phase==1?IAI_FIRST_CUT:IAI_SECOND_CRIT,point);
    if(!layered)return;
    world_iai_queue_sound(manager,world_audio_request,WORLD_IAI_CRITICAL,
                          phase==1?IAI_FIRST_CRIT:IAI_SECOND_CRIT,point);
    if(phase==2)world_iai_queue_sound(manager,world_audio_request,WORLD_IAI_ELEMENT,IAI_SECOND_ELEMENT,point);
}
/* Hand the held sheath sound over to a single, centered draw. */
static unsigned iai_draw_owner,iai_draw_actor;
static float iai_draw_start;
static void world_iai_draw_sound(void *a,unsigned row)
{
    if(!world_audio_ready)return;
    void *manager=*(void **)(main_base+0x1896f38);
    if(!manager)return;
    float pos[5]={real(a,0x40),real(a,0x44),real(a,0x48),0,0};
    iai_draw_actor=(uptr)a;
    iai_draw_start=world_audio_clock;
    typedef uptr (*Queue)(void *,void *,unsigned,uptr,const float *,int,int,int,uptr,uptr,int);
    ((Queue)(main_base+0xbf07c4))(manager,world_audio_request,row,(uptr)&iai_draw_owner,pos,0,1,1,0,0,0);
    log_event("world_iai_draw",row,0,0,(u32)(world_audio_clock*1000));
}
static float iai_fade(float t,float start,float duration)
{
    if(t<=start)return 1.f;
    if(t>=start+duration)return 0.f;
    float v=(t-start)/duration;
    return 1.f-v*v*(3.f-2.f*v);
}
static void (*world_original_impact_mix)(void *);
static void world_impact_mix(void *voice)
{
    uptr owner=word(voice,0x14);
    if(world_audio_request && word(voice,12)==(uptr)world_audio_request){
        unsigned row=word(voice,16);
        unsigned draw=owner==(uptr)&iai_draw_owner;
        if(draw || (iai_draw_actor && owner==iai_draw_actor && row>=47 && row<=49)){
            float age=world_audio_clock-iai_draw_start;
            float fade=draw?iai_fade(age,.12f,.12f):iai_fade(age,0,.065f);
            float dry=real(voice,0x78),aux=real(voice,0x8c);
            set_real(voice,0x78,dry*fade);
            set_real(voice,0x8c,draw?0:aux*fade);
            world_original_impact_mix(voice);
            set_real(voice,0x78,dry);
            set_real(voice,0x8c,aux);
            return;
        }
    }
    if(owner<(uptr)world_iai_sound_owner || owner>=(uptr)(world_iai_sound_owner+4) ||
       (owner-(uptr)world_iai_sound_owner)%sizeof(unsigned)){
        world_original_impact_mix(voice);
        return;
    }
    unsigned layer=(owner-(uptr)world_iai_sound_owner)/sizeof(unsigned);
    static unsigned last_serial[4];
    unsigned serial=word(voice,52);
    if(last_serial[layer]!=serial){
        last_serial[layer]=serial;
        log_event("world_iai_layer_mix",layer,word(voice,16),serial,0);
    }
    float dry=real(voice,0x78),aux=real(voice,0x8c);
    if(word(voice,16)==118)set_real(voice,0x78,dry*2.23872f);
    set_real(voice,0x8c,0);
    world_original_impact_mix(voice);
    set_real(voice,0x78,dry);
    set_real(voice,0x8c,aux);
}
static unsigned world_audio_install(void)
{
    if(*(u32 *)(main_base+0xbe28c4)!=0xe92d4ff0u||*(u32 *)(main_base+0xbe28c8)!=0xe28db01cu)return 0;
    if(*(u32 *)(main_base+0xbe260c)!=0xe92d4010u || *(u32 *)(main_base+0xbe2610)!=0xed2d8b10u)return 0;
    forge_hook_create((void *)(main_base+0xbe260c),(void *)world_impact_mix,(void **)&world_original_impact_mix);
    forge_hook_create((void *)(main_base+0xbe28c4),(void *)world_audio_position,(void **)&world_audio_original_position);
    return world_audio_original_position!=0 && world_original_impact_mix!=0;
}
#endif

static void world_audio_play(void *a,unsigned request,const float *point)
{
    void *sm=*(void **)(main_base+0x1896f5c);if(!sm||!world_audio_ready)return;
#if ML_SWITCH_FILE_TRACE
    log_event("trace_audio_play_pre",(u32)(uptr)a,request,(u32)(uptr)world_audio_request,byte(a,0x111a));
#endif
    ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
        (sm,byte(a,0x111a)?13:12,world_audio_request,request,a,point,a);
#if ML_SWITCH_FILE_TRACE
    log_event("trace_audio_play_post",(u32)(uptr)a,request,0,0);
#endif
#if ML_WORLD_AUDIO_PROBE
    log_event("world_audio_play",(u32)(uptr)a,request,(u32)(uptr)world_audio_request,(u32)(world_audio_clock*1000000));
#endif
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
static void world_audio_weapon(void *a,const WAudioCue *cue)
{
#if ML_WORLD_AUDIO_PROBE
    log_event("world_weapon_audio_cue",(u32)(uptr)a,cue->request,(u32)(real(a,FRAME)*1000),cue->source);
#endif
    for(unsigned i=0;i<WORLD_AUDIO_WEAPON_GROUP_COUNT;++i){
        const WAudioWeaponGroup *g=world_audio_weapon_groups+i;if(g->source_request!=cue->request)continue;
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
#if ML_WORLD_AUDIO_PROBE
        log_event("world_weapon_audio_choice",(u32)(uptr)a,cue->request,request,i);
#endif
    }
}
#endif
static void world_audio_epv_emit(void *a,unsigned request,const float *origin,unsigned at_iai_line)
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
        if(at_iai_line){
            unsigned counter=world_counter_seen||world.counter_success;
            world_audio_play(a,counter?stem->request:world_audio_iai_alias(stem->request),p);
        }
        else world_audio_schedule(a,stem->request,stem->delay,p);
    }
}
static void world_audio_epv(void *a,unsigned request,const float *origin)
{
    if(request==25604)iai_draw_actor=0; /* New sheath cue starts at full level. */
    if(request==25601 && world.move==W_BIG){
        world_iai_draw_sound(a,0);
        return;
    }
    world_audio_epv_emit(a,request,origin,0);
}
#if ML_WORLD_PRESENTATION
static void world_audio_iai_line(void *a,const float *point)
{
    world_audio_epv_emit(a,world.rank==1?25602:25603,point,1);
}
#endif
#if WORLD_AUDIO_GROUND
static void world_audio_thrust_release(void *a,const float *point)
{
    if(world_thrust_release_played||!world_audio_ready)return;
    world_audio_epv(a,25515,point);
    world_thrust_release_played=1;
}
static void world_audio_blade(void *a,const float *point)
{
    if(world_helm_wave_played||!world_audio_ready)return;
    world_helm_wave_played=1;
    world_audio_play(a,WORLD_AUDIO_HELM_WAVE,point);
}
static void world_audio_helm_land(void *a,float frame,const float *contact)
{
    unsigned heading=u16(a,HEADING);
    float point[3]={real(a,0x40)+120*world_sin(heading),real(a,0x44)+40,
                    real(a,0x48)+120*world_sin(heading+16384u)};
    /* Play the same blade wave at the landed slash if contact did not
     * already play it during the dive. Keep the existing tail delay. */
    if(!world_helm_wave_played){
        if(frame>=30)world_audio_blade(a,point);
        else world_audio_schedule(a,WA_HELM_FALLBACK,(30-frame)/60,point);
    }
    world_audio_schedule(a,WA_HELM_TAIL,1,contact?contact:point);
}
#else
static void world_audio_blade(void *a,const float *point){(void)a;(void)point;}
#endif
#include "world_hunter_voice.inc"
static void world_audio_tick(void *a)
{
    world_hunter_voice_tick(a);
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
        if((n!=WORLD_AUDIO_RESOURCE_COUNT && n!=WORLD_AUDIO_RESOURCE_COUNT+2)||!objects)return;
        for(unsigned i=0;i<n;++i){
            if(!objects[i])return;
            unsigned child=byte(objects[i],0x50);
            if(child&0x50){world_audio_failed=1;log_event("world_audio_failed",(u32)(uptr)a,child,i,0);return;}
            if(!(child&1))return;
            if(*(uptr *)objects[i]==main_base+0x1794210&&world_resource_path((const char *)objects[i]+8,"sound/se/pl/wp/swo/world/snd_world"))
                world_audio_request=objects[i];
        }
        if(!world_audio_request)return;
        world_audio_native_count=word(world_audio_request,0x68);
        if(world_audio_native_count!=WORLD_AUDIO_REQUEST_COUNT&&
           world_audio_native_count!=WORLD_IAI_ALIAS_END &&
           world_audio_native_count!=WORLD_IAI_BANK_END){
            world_audio_failed=1;
            log_event("world_audio_failed",(u32)(uptr)a,world_audio_native_count,0,0);
            return;
        }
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
#if WORLD_AUDIO_GROUND
                if(j->request==WA_HELM_FALLBACK)world_audio_blade(a,j->point);
                else if(j->request==WA_HELM_TAIL)world_audio_epv(a,j->request,j->point);
                else
#endif
                    world_audio_play(a,j->request,j->point);
                j->active=0;
            }
        }
    }
#if WORLD_AUDIO_WEAPON
    static unsigned native_actor,native_area,last_source,next_cue;
    static float last_frame;
    unsigned spirit=world_native_spirit(a);
    unsigned draw_lead=u16(a,STATE)==16 && !world.move && (u16(a,ACTION)==20||u16(a,ACTION)==21)&&u16(a,MOTION)==0x57e;
    unsigned source=run_sheath_active(a)?9:draw_lead?113:spirit?spirit:world_native_basic_source(a);
    if(source && (int16_t)u16(a,HP)>0 && u16(a,STATE)!=0){
        float frame=equipment_frame(a);
        const WAudioCueRange *range=world_audio_cue_range(source);
        if(!range)return;
        if(native_actor!=(uptr)a || native_area!=byte(a,AREA) ||
           last_source!=source || frame+.01f<last_frame){
            next_cue=0;
            /* A combo can enter at F8/F10. The roundslash also rebinds
             * during recovery at F128, after its activation has passed. */
            if(!spirit || frame>=24.f){
                while(next_cue<range->count && world_audio_cues[world_audio_cue_indices[range->first+next_cue]].frame<frame-1.f)++next_cue;
            }else if(frame<24.f){
                float origin[3]={real(a,0x40),real(a,0x44),real(a,0x48)};
                world_audio_epv(a,25505,origin);
            }
        }
        native_actor=(uptr)a;native_area=byte(a,AREA);last_source=source;last_frame=frame;
        while(next_cue<range->count){
            const WAudioCue *cue=world_audio_cues+world_audio_cue_indices[range->first+next_cue];
            if(cue->frame>frame)break;
            ++next_cue;
            if(!cue->work)world_audio_weapon(a,cue);
        }
        return;
    }
    last_source=0;
#endif
    if(!world_bound||!world.move||world_audio_actor!=(u32)(uptr)a||world_audio_epoch!=byte(a,AREA)||
       (int16_t)u16(a,HP)<=0||u16(a,MOTION)!=0x500+world.slot)return;
#if WORLD_AUDIO_GROUND
    /* Iai links 357/364/367 carry the thrust wind-up. Their main clip
     * resumes at frame 50/30/66, after the ordinary frame-10 charge. */
    if(world.move==W_THRUST && world.rank && !world_thrust_charge_played && real(a,FRAME)>=10){
        world_audio_epv(a,25525,(const float *)((uptr)a+0x40));
        world_thrust_charge_played=1;
    }
#endif
    if(world_audio_range_source!=world.source){world_audio_range_source=world.source;world_audio_active_range=world_audio_cue_range(world.source);}
    if(!world_audio_active_range)return;
    for(unsigned n=0;n<world_audio_active_range->count;++n){
        unsigned i=world_audio_cue_indices[world_audio_active_range->first+n];
        const WAudioCue *cue=world_audio_cues+i;
        unsigned mask=1u<<(i%32),bucket=i/32;
        if((world_audio_seen[bucket]&mask)||real(a,FRAME)<cue->frame)continue;
        world_audio_seen[bucket]|=mask;
        if(cue->frame<world_entry_start)continue;
#if WORLD_AUDIO_GROUND
        if(world.move==W_THRUST && cue->request==25525)continue;
        if(world.move==W_THRUST && cue->request==25515){
            if(world.rank)world_audio_thrust_release(a,(const float *)((uptr)a+0x40));
            continue;
        }
#endif
#if ML_WORLD_PRESENTATION
        if(world.move==W_BIG&&(cue->request==25602||cue->request==25603))continue;
#endif
        if((cue->work==2007&&!world.foresight_gauge)||((cue->request==25525||cue->work==2005)&&!world.rank))continue;
#if WORLD_AUDIO_WEAPON
        if(!cue->work){world_audio_weapon(a,cue);continue;}
#endif
        float origin[3];for(unsigned k=0;k<3;++k)origin[k]=real(a,0x40+4*k);
        /* Source work3014 uses helper47 composed with its parent function12.
         * Other Iai work records use the effect's anchored actor position. */
        if(cue->work==3014)world_joint47(a,origin);
        world_audio_epv(a,cue->request,origin);
    }
}
#endif
