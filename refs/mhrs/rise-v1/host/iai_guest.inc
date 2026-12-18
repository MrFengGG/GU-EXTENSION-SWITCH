#include "iai_snapshot.h"
#include "iai_field_guest.inc"
#include "spirit_frames.h"
extern unsigned forge_iai_scene_sample_v18(const void *);
extern void forge_iai_ribbon_sample_v1(const void *);
static void iai_scene_tick(void *a);

static struct {
    void *actor;
    unsigned area,serial,next;
    float born[IAI_CUT_FLASH_SLOTS];
    IaiCutFlashSnapshot flash[IAI_CUT_FLASH_SLOTS];
} cut_flashes;

static void iai_cut_flash_begin(void *a,unsigned epv,const float *point){
    if(cut_flashes.actor!=a || cut_flashes.area!=byte(a,AREA))
        cut_flashes=(typeof(cut_flashes)){.actor=a,.area=byte(a,AREA),.serial=cut_flashes.serial};
    unsigned i=cut_flashes.next++%IAI_CUT_FLASH_SLOTS;
    cut_flashes.born[i]=world_elapsed;
    cut_flashes.flash[i]=(IaiCutFlashSnapshot){.serial=++cut_flashes.serial,.epv=epv,
        .origin={point[0],point[1],point[2]}};
    log_event("iai_cut_flash",epv,word(point,0),word(point,4),word(point,8));
    iai_scene_tick(a);
}

static void iai_cut_flash_sample(void *a,IaiCutFlashSnapshot *out){
    unsigned active=cut_flashes.actor==a && cut_flashes.area==byte(a,AREA) && (int16_t)u16(a,HP)>0;
    if(!active)cut_flashes.actor=0;
    for(unsigned i=0;i<IAI_CUT_FLASH_SLOTS;++i){
        out[i].serial=0;
        if(!active || !cut_flashes.flash[i].serial)continue;
        float age=(world_elapsed-cut_flashes.born[i])*60.f;
        if(age>=iai_cut_flash_lifetime(cut_flashes.flash[i].epv)){cut_flashes.flash[i].serial=0;continue;}
        out[i]=cut_flashes.flash[i];
        out[i].age=age;
    }
}

static struct {
    void *actor;
    unsigned area,serial,next,sample;
    unsigned close_binding;
    float clock;
    float born[IAI_WEAPON_RIBBON_SLOTS];
    unsigned epv[IAI_WEAPON_RIBBON_SLOTS],event[IAI_WEAPON_RIBBON_SLOTS];
} weapon_ribbon;

static void iai_weapon_ribbon_advance(void *a){
    if(weapon_ribbon.sample==sample_sequence)return;
    weapon_ribbon.sample=sample_sequence;
    float step=real(a,0x1c);
    if(step>0.f && step<30.f)weapon_ribbon.clock+=step;
}

static unsigned iai_weapon_ribbon_begin(void *a,unsigned epv){
    if(!world_rise_effect_bone(a,RISE_FX_BLADE))return 0;
    if(weapon_ribbon.actor!=a || weapon_ribbon.area!=byte(a,AREA))
        weapon_ribbon=(typeof(weapon_ribbon)){.actor=a,.area=byte(a,AREA),.serial=weapon_ribbon.serial};
    iai_weapon_ribbon_advance(a);
    unsigned i=weapon_ribbon.next++%IAI_WEAPON_RIBBON_SLOTS;
    weapon_ribbon.born[i]=weapon_ribbon.clock;
    weapon_ribbon.epv[i]=epv;
    weapon_ribbon.event[i]=++weapon_ribbon.serial;
    if(epv==IAI_SACRED_CLOSE_GLOW)weapon_ribbon.close_binding=bind_generation;
    log_event("iai_weapon_ribbon",epv,weapon_ribbon.serial,rise_fx_raw(a),(u32)real(a,FRAME));
    iai_scene_tick(a);
    return 1;
}

static void iai_sacred_blade_finish(void *a){
    if(weapon_ribbon.actor!=a)return;
    iai_weapon_ribbon_advance(a);
    for(unsigned i=0;i<IAI_WEAPON_RIBBON_SLOTS;++i){
        if(!weapon_ribbon.event[i] || weapon_ribbon.epv[i]!=IAI_SACRED_CLOSE_GLOW)continue;
        float age=weapon_ribbon.clock-weapon_ribbon.born[i];
        log_event("iai_sacred_blade_finish",weapon_ribbon.event[i],u16(a,MOTION),(u32)(real(a,FRAME)*1000.f),(u32)(age*1000.f));
        weapon_ribbon.event[i]=0;
    }
}

static void iai_weapon_ribbon_sample(void *a,IaiWeaponRibbonSnapshot *out){
    unsigned valid=weapon_ribbon.actor==a && weapon_ribbon.area==byte(a,AREA) && (int16_t)u16(a,HP)>0;
    if(valid)iai_weapon_ribbon_advance(a);
    if(valid && (world.move!=W_SACRED || world.source!=W_SACRED_CLOSE ||
                 weapon_ribbon.close_binding!=bind_generation || u16(a,STATE)!=16))
        iai_sacred_blade_finish(a);
    const float *blade=valid?world_rise_effect_bone(a,RISE_FX_BLADE):0;
    unsigned live=0;
    for(unsigned i=0;i<IAI_WEAPON_RIBBON_SLOTS;++i){
        out[i].serial=0;
        if(!valid || !weapon_ribbon.event[i])continue;
        float age=weapon_ribbon.clock-weapon_ribbon.born[i];
        unsigned life=weapon_ribbon.epv[i]==IAI_SACRED_CLOSE_FLASH?IAI_SACRED_CLOSE_FLASH_LIFE:IAI_WEAPON_RIBBON_LIFE;
        if(age>=life){weapon_ribbon.event[i]=0;continue;}
        live=1;
        if(!blade)continue;
        out[i].serial=weapon_ribbon.event[i];
        out[i].epv=weapon_ribbon.epv[i];
        out[i].age=age;
        for(unsigned k=0;k<16;++k)out[i].blade[k]=blade[k];
    }
    if(!live)weapon_ribbon.actor=0;
}

static void iai_weapon_ribbon_floor_tick(void *a){
    if(weapon_ribbon.actor!=a || weapon_ribbon.sample==sample_sequence || u16(a,STATE)!=64)return;
    IaiWeaponRibbonSnapshot snapshot[IAI_WEAPON_RIBBON_SLOTS]={0};
    iai_weapon_ribbon_sample(a,snapshot);
    forge_iai_ribbon_sample_v1(snapshot);
}

static struct {
    void *actor;
    unsigned area;
    float born;
    IaiSacredChargeSnapshot light;
} sacred_charge_light;
static unsigned sacred_charge_serial;

static struct {
    void *actor;
    unsigned area,binding,motion;
    float born;
    IaiSacredSheatheSnapshot effect;
} sacred_sheathe_light;
static unsigned sacred_sheathe_serial;

static unsigned iai_sacred_sheathe_begin(void *a){
    const float *cog=world_bone(a,0);
    if(!cog)return 0;
    sacred_sheathe_light=(typeof(sacred_sheathe_light)){
        .actor=a,.area=byte(a,AREA),.binding=bind_generation,.motion=u16(a,MOTION),.born=world_elapsed,
        .effect={.serial=++sacred_sheathe_serial,.stop=-1.f}};
    for(unsigned k=0;k<16;++k)sacred_sheathe_light.effect.cog[k]=cog[k];
    log_event("iai_sacred_sheathe_begin",(uptr)a,sacred_sheathe_serial,u16(a,MOTION),(u32)real(a,FRAME));
    return 1;
}

static void iai_sacred_sheathe_end(void *a){
    if(sacred_sheathe_light.actor!=a || sacred_sheathe_light.effect.stop>=0.f)return;
    float stop=(world_elapsed-sacred_sheathe_light.born)*60.f;
    sacred_sheathe_light.effect.stop=stop;
    log_event("iai_sacred_sheathe_end",(uptr)a,sacred_sheathe_light.effect.serial,(u32)(stop*1000.f),(u32)real(a,FRAME));
}

static void iai_sacred_sheathe_sample(void *a,IaiSacredSheatheSnapshot *out){
    out->serial=0;
    if(sacred_sheathe_light.actor!=a || sacred_sheathe_light.area!=byte(a,AREA) || (int16_t)u16(a,HP)<=0){
        sacred_sheathe_light.actor=0;
        return;
    }
    IaiSacredSheatheSnapshot *effect=&sacred_sheathe_light.effect;
    effect->age=(world_elapsed-sacred_sheathe_light.born)*60.f;
    if(effect->stop<0.f){
        if(sacred_sheathe_light.binding!=bind_generation || sacred_sheathe_light.motion!=u16(a,MOTION)){
            iai_sacred_sheathe_end(a);
        }else{
            const float *cog=world_bone(a,0);
            if(cog)for(unsigned k=0;k<16;++k)effect->cog[k]=cog[k];
        }
    }
    if(effect->stop>=0.f && effect->age-effect->stop>=IAI_SACRED_SHEATHE_LIFE){
        sacred_sheathe_light.actor=0;
        return;
    }
    *out=*effect;
}

static unsigned iai_start_sacred_charge(void *a,unsigned tier)
{
    const float *blade=world_rise_effect_bone(a,RISE_FX_BLADE);
    const float *body=world_bone(a,0);
    if(tier<1 || tier>3 || !blade || !body)return 0;
    sacred_charge_light=(typeof(sacred_charge_light)){
        .actor=a,.area=byte(a,AREA),.born=world_elapsed,
        .light={.serial=++sacred_charge_serial,.tier=tier,.origins=1,.stop=-1.f}};
    IaiSacredChargeSnapshot *light=&sacred_charge_light.light;
    for(unsigned i=0;i<16;++i)light->blade[i]=blade[i];
    for(unsigned i=0;i<3;++i)light->world[0][i]=light->body[i]=body[12+i];
    log_event("iai_sacred_charge_emit",(uptr)a,1999+tier,u16(a,MOTION),(u32)real(a,FRAME));
    return 1;
}

static void iai_sacred_charge_sample(void *a,IaiSacredChargeSnapshot *out)
{
    if(sacred_charge_light.actor!=a || sacred_charge_light.area!=byte(a,AREA) || (int16_t)u16(a,HP)<=0){
        sacred_charge_light.actor=0;
        return;
    }
    IaiSacredChargeSnapshot *light=&sacred_charge_light.light;
    light->age=(world_elapsed-sacred_charge_light.born)*60.f;
    unsigned charging=world.actor==(uptr)a && world.move==W_SACRED &&
        (world.source==W_SACRED_CHARGE || world.source==W_SACRED_CHARGE_LOOP || w_sacred_is_step(world.source));
    const float *blade=charging && light->stop<0.f?world_rise_effect_bone(a,RISE_FX_BLADE):0;
    if(blade){
        for(unsigned i=0;i<16;++i)light->blade[i]=blade[i];
    }else if(light->stop<0.f){
        light->stop=light->age;
        log_event("iai_sacred_charge_stop",(uptr)a,light->tier,u16(a,MOTION),(u32)light->stop);
    }
    if(light->stop>=0.f && light->age-light->stop>=sacred_charge_tail && light->age>=sacred_charge_burst){
        sacred_charge_light.actor=0;
        return;
    }
    const float *body=world_bone(a,0);
    if(body){
        for(unsigned i=0;i<3;++i)light->body[i]=body[12+i];
        for(unsigned origin=1;origin<IAI_SACRED_BURST_ANCHORS;++origin){
            if(light->age+.005f<2.f*origin || light->origins&(1u<<origin))continue;
            for(unsigned i=0;i<3;++i)light->world[origin][i]=light->body[i];
            light->origins|=1u<<origin;
        }
    }
    *out=*light;
}
static struct {
    void *actor;
    unsigned area,binding,raw,retain_mist,iai_guard;
    float catch_born,flash_born;
    IaiCounterSnapshot snapshot;
} counter_lights[IAI_COUNTER_SLOTS];
static unsigned counter_serial;

static unsigned iai_counter_begin(void *a,unsigned epv,float frame)
{
    const float *joint=world_bone(a,epv==300?0:3);
    if(!joint)return 0;
    unsigned area=byte(a,AREA);
    unsigned slot=0;
    for(unsigned i=0;i<IAI_COUNTER_SLOTS;++i){
        if(counter_lights[i].actor!=a || counter_lights[i].area!=area)
            counter_lights[i]=(typeof(*counter_lights)){.actor=a,.area=area};
        if(epv==300 && counter_lights[slot].snapshot.catch_serial &&
           (!counter_lights[i].snapshot.catch_serial ||
            counter_lights[i].catch_born<counter_lights[slot].catch_born))slot=i;
    }
    typeof(*counter_lights) *light=counter_lights+slot;
    IaiCounterSnapshot *visibility=&light->snapshot;
    if(epv==300){
        light->raw=u16(a,MOTION);
        light->binding=bind_generation;
        light->retain_mist=world.move!=W_FORESIGHT;
        light->iai_guard=world.move==W_BIG;
        light->catch_born=world_elapsed;
        visibility->catch_serial=++counter_serial;
        visibility->mist_visible=0;
        for(unsigned k=0;k<3;++k)visibility->origin[k]=joint[12+k];
    }else{
        light->flash_born=world_elapsed;
        visibility->flash_serial=++counter_serial;
        for(unsigned k=0;k<3;++k)visibility->flash[k]=joint[12+k];
    }
    log_event(world.move==W_FORESIGHT?"iai_foresight_emit":"iai_counter_emit",
              (uptr)a,epv,u16(a,MOTION),(unsigned)frame);
    iai_scene_tick(a);
    return 1;
}

static void iai_counter_step(void *a,IaiCounterSnapshot *out)
{
    for(unsigned i=0;i<IAI_COUNTER_SLOTS;++i){
        typeof(*counter_lights) *light=counter_lights+i;
        if(light->actor!=a || light->area!=byte(a,AREA) || (int16_t)u16(a,HP)<=0){
            light->actor=0;
            out[i]=(IaiCounterSnapshot){0};
            continue;
        }
        IaiCounterSnapshot *effect=&light->snapshot;
        effect->catch_age=(world_elapsed-light->catch_born)*60.f;
        effect->flash_age=(world_elapsed-light->flash_born)*60.f;
        unsigned casting=light->binding==bind_generation && light->raw==u16(a,MOTION);
        float frame=real(a,FRAME);
        if(effect->catch_serial && light->iai_guard &&
           (!casting || world.move!=W_BIG || frame>=IAI_COUNTER_DECISION_FRAME)){
            log_event("iai_guard_end",(uptr)a,effect->catch_serial,(u32)frame,(u32)casting);
            effect->catch_serial=0;
        }
        if(effect->catch_age+.005f>=foresight_catch_frames)effect->catch_serial=0;
        if(effect->flash_age+.005f>=foresight_flash_frames)effect->flash_serial=0;
        if(effect->catch_serial && !effect->mist_visible && effect->catch_age+.005f>=foresight_mist_delay &&
           (casting || light->retain_mist)){
            const float *cog=world_bone(a,0);
            if(cog){
                for(unsigned k=0;k<3;++k)effect->mist[k]=cog[12+k];
                effect->mist_visible=1;
            }
        }
        out[i]=*effect;
    }
}

static struct {
    void *actor;
    unsigned raw,binding,area;
    float born,last_frame;
    IaiSheatheSnapshot snapshot;
} sheathe_jobs[IAI_SHEATHE_SLOTS];
static unsigned sheathe_serial;

static unsigned iai_sheathe_begin(void *a,unsigned epv,float start)
{
    const float *blade=world_rise_effect_bone(a,RISE_FX_BLADE);
    if(!blade)return 0;
    for(unsigned i=0;i<IAI_SHEATHE_SLOTS;++i){
        typeof(*sheathe_jobs) *job=sheathe_jobs+i;
        if(job->actor)continue;
        *job=(typeof(*job)){.actor=a,.raw=u16(a,MOTION),.binding=bind_generation,.area=byte(a,AREA),
                           .born=world_elapsed,.last_frame=real(a,FRAME),
                           .snapshot={.epv=epv,.serial=++sheathe_serial,.follow=IAI_SHEATHE_FOLLOW,.frame=(unsigned)start}};
        for(unsigned k=0;k<16;++k)job->snapshot.origin[k]=blade[k];
        log_event("iai_sheathe_light",(uptr)a,epv,job->raw,(unsigned)start);
        iai_scene_tick(a);
        return 1;
    }
    return 0;
}

static void iai_sheathe_end(void *a,unsigned epv)
{
    bool changed=false;
    for(unsigned i=0;i<IAI_SHEATHE_SLOTS;++i){
        typeof(*sheathe_jobs) *job=sheathe_jobs+i;
        if(job->actor==a && job->snapshot.epv==epv && job->snapshot.follow==IAI_SHEATHE_FOLLOW){
            /* A scheduled end lets the two streaks born at age 6 finish their fade. */
            float age=(world_elapsed-job->born)*60.f;
            job->snapshot.follow=epv==IAI_SHEATHE_LAST && age+.005f>=IAI_SHEATHE_STREAK_DELAY?IAI_SHEATHE_DRAIN:0;
            changed=true;
        }
    }
    if(changed)iai_scene_tick(a);
}

static void iai_sheathe_step(void *a,IaiSnapshot *sample,float frame)
{
    for(unsigned i=0;i<IAI_SHEATHE_SLOTS;++i){
        typeof(*sheathe_jobs) *job=sheathe_jobs+i;
        IaiSheatheSnapshot *effect=&job->snapshot;
        sample->sheathe[i].epv=0;
        if(!job->actor)continue;
        float age=(world_elapsed-job->born)*60.f;
        if(job->actor!=a || job->area!=byte(a,AREA) || (int16_t)u16(a,HP)<=0 ||
           age+.005f>=sheathe_frames[effect->epv-IAI_SHEATHE_FIRST]){
            job->actor=0;
            continue;
        }
        bool same=job->raw==u16(a,MOTION) && job->binding==bind_generation && frame+.01f>=job->last_frame;
        if(effect->follow && !same)effect->follow=0;
        if(effect->follow){
            const float *blade=world_rise_effect_bone(a,RISE_FX_BLADE);
            if(blade)for(unsigned k=0;k<16;++k)sample->sheathe_pose[k]=blade[k];
            else effect->follow=0;
        }
        effect->age=age;
        job->last_frame=frame;
        sample->sheathe[i]=*effect;
    }
}

typedef struct {
    void *actor;
    unsigned raw,binding,area;
    float born,last_frame,stop_age;
    IaiSpiritSnapshot snapshot;
    IaiScrollTailSnapshot scroll_tail;
} IaiSpiritJob;
static IaiSpiritJob spirit_jobs[IAI_SPIRIT_SLOTS];
static unsigned spirit_serial;

static unsigned iai_slash_lifetime(unsigned epv)
{
    if(epv<sizeof spirit_frames)return spirit_frames[epv];
    if(epv>=550 && epv<=553)return sacred_frames[epv-550];
    if(epv==14000)return water_cut_frames;
    if(epv==IAI_TEMPERED_SILK_EPV)return tempered_silk_frames;
    if(epv==IAI_SCROLL_LIGHT_EPV)return IAI_SCROLL_LIGHT_END;
    return iai_aiki_lifetime(epv);
}

static unsigned iai_slash_anchor(void *a,unsigned epv,float *position)
{
    if(epv==14000){
        for(unsigned k=0;k<3;++k)position[k]=real(a,0x40+4*k);
        return 1;
    }
    const float *cog=world_bone(a,0);
    if(!cog)return 0;
    for(unsigned k=0;k<3;++k)position[k]=cog[12+k];
    if(epv==IAI_SCROLL_LIGHT_EPV)position[1]+=10.f;
    return 1;
}

static unsigned iai_schedule_spirit(void *a,unsigned epv)
{
    if(!iai_slash_lifetime(epv))return 0;
    float position[3];
    if(!iai_slash_anchor(a,epv,position))return 0;
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
        IaiSpiritJob *job=spirit_jobs+i;
        if(job->actor)continue;
        unsigned yaw=u16(a,HEADING);
        *job=(IaiSpiritJob){.actor=a,.raw=u16(a,MOTION),.binding=bind_generation,.area=byte(a,AREA),
                           .born=world_elapsed,.last_frame=real(a,FRAME),
                           .snapshot={.epv=epv,.serial=++spirit_serial,.detached=iai_aiki_lifetime(epv)!=0,
                                      .sin_yaw=world_sin(yaw),.cos_yaw=world_sin(yaw+16384u),
                                      .position={position[0],position[1],position[2]}}};
        log_event("iai_spirit_emit",(u32)(uptr)a,epv,job->raw,(u32)real(a,FRAME));
        if(epv==551)
            log_event("iai_sacred_second_anchor",job->snapshot.serial,word(position,0),word(position,4),word(position,8));
        /* EPVs are dispatched after the regular snapshot in the same action tick. */
        iai_scene_tick(a);
        return 1;
    }
    return 0;
}

static void iai_scroll_tail_step(IaiSpiritJob *job,const float *position,float age)
{
    IaiScrollTailSnapshot *tail=&job->scroll_tail;
    const IaiSpiritSnapshot *effect=&job->snapshot;
    if(age+.005f<IAI_SCROLL_LIGHT_CLOUD)return;
    if(!tail->serial){
        tail->serial=effect->serial;
        for(unsigned k=0;k<3;++k)tail->anchor[k]=position[k];
        log_event("iai_scroll_tail_birth",effect->serial,word(tail->anchor,0),word(tail->anchor,4),word(tail->anchor,8));
    }else if(age>effect->age && effect->age+.005f<IAI_SCROLL_TAIL_RELEASE){
        /* Fit the source sweep's loss of inheritance over cloud frames 6–12. */
        float t=.5f*(age+effect->age);
        float inherit=(IAI_SCROLL_TAIL_RELEASE-t)/(IAI_SCROLL_TAIL_RELEASE-IAI_SCROLL_TAIL_FOLLOW);
        if(inherit<0.f)inherit=0.f;
        if(inherit>1.f)inherit=1.f;
        for(unsigned k=0;k<3;++k)tail->anchor[k]+=(position[k]-effect->position[k])*inherit;
        if(age+.005f>=IAI_SCROLL_TAIL_RELEASE)
            log_event("iai_scroll_tail_release",effect->serial,word(tail->anchor,0),word(tail->anchor,4),word(tail->anchor,8));
    }
}

static void iai_spirit_step(void *a,IaiSnapshot *out,float frame)
{
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
        IaiSpiritJob *job=spirit_jobs+i;
        IaiSpiritSnapshot *effect=&job->snapshot;
        out->spirit[i].epv=0;
        if(!job->actor)continue;
        float age=(world_elapsed-job->born)*60.f;
        unsigned same=job->raw==u16(a,MOTION) && job->binding==bind_generation && frame+.01f>=job->last_frame;
        bool silk=effect->epv==IAI_TEMPERED_SILK_EPV;
        bool sacred=iai_is_sacred_mesh(effect->epv);
        bool spirit=iai_is_spirit_mesh(effect->epv);
        bool scroll=effect->epv==IAI_SCROLL_LIGHT_EPV;
        if(job->actor!=a || job->area!=byte(a,AREA) || (int16_t)u16(a,HP)<=0 ||
           (!silk && !sacred && !spirit && !scroll && !same && !effect->detached)){
            job->actor=0;
            continue;
        }
        if(scroll && !effect->detached && (world.move!=W_SCROLL_SWAP || u16(a,STATE)!=16 ||
                                            u16(a,ACTION)!=w_action(W_SCROLL_SWAP))){
            if(age<IAI_SCROLL_LIGHT_START){
                job->actor=0;
                continue;
            }
            /* Record the first stopped frame so the host can finish only the layers already born. */
            effect->detached=(unsigned)age+1;
        }
        if((spirit && !same) || (sacred && (!same || world.move!=W_SACRED)))
            effect->detached=IAI_MESH_EMISSION_STOPPED;
        if(silk && !effect->detached && (!same || frame>=100.f ||
           world.move!=W_SILK || world.source!=W_TEMPERED)){
            effect->detached=1;
            job->stop_age=age;
        }
        if(age>=iai_slash_lifetime(effect->epv) ||
           (silk && effect->detached && age-job->stop_age>=tempered_silk_fade)){
            job->actor=0;
            continue;
        }
        unsigned world_space=effect->epv<sizeof spirit_world_space && spirit_world_space[effect->epv];
        if(!effect->detached && !world_space){
            float position[3];
            if(!iai_slash_anchor(a,effect->epv,position))continue;
            if(scroll)iai_scroll_tail_step(job,position,age);
            effect->position[0]=position[0];
            /* 551 RelationPos Y=2 uses the Cog height sampled at emission. */
            if(effect->epv!=551)effect->position[1]=position[1];
            effect->position[2]=position[2];
            unsigned yaw=u16(a,HEADING);
            effect->sin_yaw=world_sin(yaw);
            effect->cos_yaw=world_sin(yaw+16384u);
        }
        if(!silk && !scroll && !effect->detached && age+.005f>=7.f)effect->detached=1;
        effect->age=age;
        job->last_frame=frame;
        out->spirit[i]=*effect;
        if(scroll)out->scroll_tails[i]=job->scroll_tail;
    }
}

static struct {
    void *actor;
    unsigned serial,binding,area,motion;
    float start,last_frame;
} shared_charge;

static void iai_schedule_charge(void *a,float start)
{
    shared_charge.actor=a;
    shared_charge.binding=bind_generation;
    shared_charge.area=byte(a,AREA);
    shared_charge.motion=u16(a,MOTION);
    shared_charge.start=start;
    shared_charge.last_frame=real(a,FRAME);
    ++shared_charge.serial;
    log_event("iai_shared_charge",(uptr)a,shared_charge.motion,(unsigned)start,shared_charge.serial);
}

static void iai_shared_charge_sample(void *a,IaiChargeSnapshot *sample,float frame)
{
    sample->serial=shared_charge.serial;
    sample->visible=0;
    float age=frame-shared_charge.start;
    if(shared_charge.actor!=a || shared_charge.area!=byte(a,AREA) ||
       shared_charge.binding!=bind_generation || shared_charge.motion!=u16(a,MOTION) ||
       frame+.01f<shared_charge.last_frame || age<0.f || age>=85.f){
        shared_charge.actor=0;
        return;
    }
    shared_charge.last_frame=frame;
    const float *body=world_bone(a,0),*left=world_bone(a,8);
    if(!body)return;
    for(unsigned i=0;i<16;++i){
        sample->body[i]=body[i];
        sample->left[i]=left?left[i]:body[i];
    }
    sample->frame=40.f+age;
    sample->visible=1;
}

static void iai_wire_sample(void *a,IaiSnapshot *sample,unsigned source,float frame)
{
    static unsigned binding;
    static float from[3],to[3];
    bool sakura=source==W_SAKURA_DRAW;
    if(!sakura && source!=W_KICK_DRAW)return;
    float start=sakura?14.f:10.f, duration=sakura?12.f:10.f;
    if(frame<start)return;
    const float *hand=world_bone(a,sakura?12:8);
    if(!hand)return;
    if(binding!=bind_generation){
        binding=bind_generation;
        unsigned yaw=u16(a,HEADING);
        float sn=world_sin(yaw),cs=world_sin(yaw+16384u);
        /* MOT139/MOT128 HunterWireCreate, Cog-relative meters converted to GU. */
        float x=real(a,0x40),y=real(a,0x44),z=real(a,0x48);
        from[0]=x+(sakura?50.f:100.f)*sn;
        from[1]=y+(sakura?80.f:100.f);
        from[2]=z+(sakura?50.f:100.f)*cs;
        to[0]=x+(sakura?500.f:400.f)*sn+(sakura?30.f:0.f)*cs;
        to[1]=y+(sakura?100.f:400.f);
        to[2]=z+(sakura?500.f:400.f)*cs-(sakura?30.f:0.f)*sn;
    }
    float travel=(frame-start)/duration;
    if(travel>1.f)travel=1.f;
    for(unsigned k=0;k<3;++k){
        sample->wire[0][k]=hand[12+k];
        sample->wire[1][k]=from[k]+(to[k]-from[k])*travel;
    }
    sample->wire_alpha=.80f;
}

static void iai_water_sample(void *a,IaiSnapshot *sample,float frame)
{
    static unsigned binding;
    if(frame<0 || frame>=IAI_WATER_STANCE_END)return;
    if(binding!=bind_generation){
        binding=bind_generation;
        unsigned yaw=u16(a,HEADING);
        float sn=world_sin(yaw),cs=world_sin(yaw+16384u);
        /* Provider 100/4020 initializes on root and unparents at F0. */
        float *m=sample->water_anchor;
        for(unsigned i=0;i<16;++i)m[i]=0;
        m[0]=cs; m[2]=-sn; m[5]=1; m[8]=sn; m[10]=cs; m[15]=1;
        for(unsigned i=0;i<3;++i)m[12+i]=real(a,0x40+4*i);
    }
    sample->water_binding=binding;
    sample->water_frame=frame;
}

static void iai_scene_tick(void *a) {
    static IaiSnapshot sample;
    static void *owner;
    static struct { void *actor; unsigned area,binding; float born,anchor[3]; } tempered;
    static unsigned generation,area,latched,detached,helm_generation;
    static float last_frame,clock_at_detach;
    unsigned current_area=byte(a,AREA);
    float frame=real(a,FRAME);
    int big=world.move==W_BIG && u16(a,ACTION)==248;
    if(owner!=a || current_area!=area || (big && (generation!=bind_generation || frame<last_frame))){
        detached=latched=0;
        owner=a;
        area=current_area;
        generation=bind_generation;
    }
    if(big && frame>=18 && frame<110 && (world.counter_success||world_counter_seen))latched=1;
    if(big && latched){
        const float *m=world_bone(a,0),*neck=world_bone(a,3);
        const float *left=world_bone(a,8);
        if(m && neck){
            for(unsigned i=0;i<16;i++){
                sample.left[i]=left?left[i]:m[i];
                sample.body[i]=m[i]; sample.neck[i]=neck[i];
            }
            if(!detached){
                /* The GU Cog's local axes differ from the source emitter.
                   Use the same actor-facing basis as the revision 9 body EPVs. */
                unsigned yaw=u16(a,HEADING);
                float sn=world_sin(yaw),cs=world_sin(yaw+16384u);
                for(unsigned i=0;i<16;i++)sample.slash[i]=0;
                sample.slash[0]=cs; sample.slash[2]=-sn; sample.slash[5]=1;
                sample.slash[8]=sn; sample.slash[10]=cs; sample.slash[15]=1;
                for(unsigned i=12;i<=14;i++)sample.slash[i]=m[i];
                if(frame>=57){
                    detached=1;
                    log_event("iai_scene_detach",(unsigned)frame,word(sample.slash,48),word(sample.slash,52),word(sample.slash,56));
                }
            }
        }
    }
    sample.visible=big && latched;
    sample.frame=frame;
    if(detached){
        if(big)clock_at_detach=world_elapsed-frame/60.f;
        else sample.frame=(world_elapsed-clock_at_detach)*60.f;
        sample.visible=sample.frame<110 ? (big ? 1u : 2u) : 0u;
        if(!sample.visible)detached=latched=0;
    }else if(!big)latched=0;
    sample.sakura_binding=sample.helm_binding=sample.helm_phase=0;
    sample.water_binding=0;
    sample.tempered_binding=0;
    sample.wire_alpha=0;
    if(tempered.actor && (tempered.actor!=a || tempered.area!=current_area || (int16_t)u16(a,HP)<=0))
        tempered.actor=0;
    if(world_bound && world.actor==(uptr)a && world.epoch==current_area && world.move==W_SILK &&
       u16(a,STATE)==16 && u16(a,ACTION)==w_action(W_SILK) &&
       u16(a,MOTION)==0x500+world.slot){
        unsigned source=world.source;
        if(iai_host_enabled&IAI_EXTENDED){
            iai_wire_sample(a,&sample,source,frame);
            if(source==W_SERENE_WAIT)iai_water_sample(a,&sample,frame);
            if(source==W_TEMPERED && frame>=21.f && frame<37.f &&
               (world.counter_success||world_counter_seen) &&
               (tempered.actor!=a || tempered.area!=current_area || tempered.binding!=bind_generation)){
                /* R_Arm_03 samples the wrist at birth. The visible 4030 particles are world-space. */
                const float *wrist=world_bone(a,12);
                if(wrist){
                    tempered.actor=a;tempered.area=current_area;tempered.binding=bind_generation;
                    tempered.born=world_elapsed;
                    for(unsigned i=0;i<3;++i)tempered.anchor[i]=wrist[12+i];
                }
            }
        }
        if(source==W_KICK_HELM_RISE)helm_generation=bind_generation;
        bool sakura=source==W_SAKURA_CUT;
        /* Reuse the actual descent attack window. Keep the same trail
           through MOT133's directed, fall and landing transitions. */
        bool helm=(source==W_KICK_HELM_RISE && frame>=76.f) ||
            source==W_KICK_HELM_CUT || source==W_KICK_HELM_FALL;
        if(sakura || helm){
            void *weapon=(void *)(uptr)word(a,0x23a0);
            const float *blade=weapon && word(weapon,0x30)==(uptr)a ? world_bone(weapon,0) : 0;
            if(blade){
                for(unsigned i=0;i<16;i++)sample.blade[i]=blade[i];
                sample.sakura_binding=sakura?bind_generation:0;
                sample.helm_binding=helm?helm_generation:0;
                sample.helm_phase=helm?source:0;
                sample.blade_frame=frame;
            }
        }
    }
    float tempered_age=(world_elapsed-tempered.born)*60.f;
    if(tempered.actor==a && tempered_age>=0.f && tempered_age<16.f){
        sample.tempered_binding=tempered.binding;
        sample.tempered_age=tempered_age;
        for(unsigned i=0;i<3;++i)sample.tempered_anchor[i]=tempered.anchor[i];
    }
    iai_spirit_step(a,&sample,frame);
    iai_sheathe_step(a,&sample,frame);
    iai_counter_step(a,sample.counters);
    iai_sacred_charge_sample(a,&sample.sacred_charge);
    iai_shared_charge_sample(a,&sample.shared_charge,frame);
    iai_field_sample(a,&sample);
    iai_weapon_ribbon_sample(a,sample.weapon_ribbons);
    iai_cut_flash_sample(a,sample.cut_flashes);
    iai_sacred_sheathe_sample(a,&sample.sacred_sheathe_light);
    iai_harvest_cast_sample(a,&sample.harvest_cast);
    sample.generation=generation; sample.area=area; last_frame=big?frame:0;
    iai_host_enabled=forge_iai_scene_sample_v18(&sample);
}
