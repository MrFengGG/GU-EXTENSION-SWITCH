/* Sunbreak LongSword.motfsm2.43 sends EPV 17 and 550–553 from the motion
 * clock. Each effect plays on both misses and contacts, including hitstop. */
static struct {
    void *actor;
    unsigned generation,motion,area,seen;
} world_rise_fx_clock;

/* Bind the MT Framework feedback to the original EPV attachment points.
 * The native generators supply their own appearance and lifetime. */
enum { RISE_FX_COG,RISE_FX_NECK,RISE_FX_BLADE,RISE_FX_SHEATH };
typedef struct {
    uptr effect;
    unsigned uid,joint,reported;
    unsigned oriented;
} RiseFxLink;
static RiseFxLink world_rise_links[4];
static unsigned world_rise_evade_off_binding;
static NativeCall world_original_rise_effect_tick;
static const float *world_rise_effect_bone(void *a,unsigned joint)
{
    if(joint==RISE_FX_COG)return world_bone(a,0);
    if(joint==RISE_FX_NECK)return world_bone(a,3);
    void *object=(void *)(uptr)word(a,joint==RISE_FX_BLADE?0x23a0:0x23a4);
    if(!object||word(object,0x30)!=(uptr)a)return 0;
    const float *bone=world_bone(object,0);
    /* Some scabbard models are rigid and have no function-0 bone. */
    return bone?bone:(const float *)((uptr)object+0xb0);
}
static void world_rise_fx_mount(void *a,unsigned index,unsigned joint,unsigned uid,unsigned oriented)
{
    const float *m=world_rise_effect_bone(a,joint);
    if(!m)return;
    uptr effect=world_sfx_oriented(a,m+12,uid,oriented?m:0);
    if(!effect)return;
    world_rise_links[index]=(RiseFxLink){.effect=effect,.uid=uid,.joint=joint,.oriented=oriented};
}
static u32 world_rise_effect_tick(void *effect,u32 b,u32 c,u32 d)
{
    void *a=world_rise_fx_clock.actor;
    if(a&&world_bound&&world_bound_actor==(uptr)a&&bind_generation==world_rise_fx_clock.generation&&
       byte(a,AREA)==world_rise_fx_clock.area&&u16(a,MOTION)==world_rise_fx_clock.motion){
        for(unsigned i=0;i<4;++i){
            RiseFxLink *link=world_rise_links+i;
            if(link->effect!=(uptr)effect||link->uid!=word(effect,0x1b4))continue;
            const float *m=world_rise_effect_bone(a,link->joint);
            if(!m)break;
            for(unsigned k=0;k<3;++k)set_real(effect,0x90+4*k,m[12+k]);
            if(link->oriented){
                float sq=m[8]*m[8]+m[10]*m[10],horizontal;
                __asm__("vsqrt.f32 %0, %1":"=t"(horizontal):"t"(sq));
                set_real(effect,0xa4,((int)world_direction(m[8],m[10])-16384)*(360.0f/65536));
                set_real(effect,0xa8,(float)(short)world_direction(m[9],horizontal)*(360.0f/65536));
            }
            u32 result=world_original_rise_effect_tick(effect,b,c,d);
            /* Native generators consume the child effect's absolute position. The
             * root's placement above is also used by children created this tick. */
            unsigned count=word(effect,0x15c),children=byte(effect,0x158)?0x154:0x150;
            if(count>16)return result;
            for(unsigned child=0;child<count;++child){
                void *node=(void *)(uptr)word(effect,children+4*child);
                if(!node)continue;
                for(unsigned k=0;k<3;++k)set_real(node,0x40+4*k,m[12+k]);
                if(!link->reported){
                    link->reported=1;
                    log_event("world_rise_effect_mount",(u32)(uptr)a,link->joint,world_rise_fx_clock.motion,i);
                }
            }
            return result;
        }
    }
    return world_original_rise_effect_tick(effect,b,c,d);
}
static void world_rise_evade_fx(void *a)
{
    /* Both EPV9000 children are set at F0 of MOT615–618, including the
     * automatic MOT618 reached through Redirection. Use separate objects. */
    world_rise_fx_mount(a,0,RISE_FX_BLADE,0x3fc6,1);
    world_rise_fx_mount(a,1,RISE_FX_BLADE,0x3d03,0);
    world_rise_fx_mount(a,2,RISE_FX_SHEATH,0x3f6a,0);
    world_rise_fx_mount(a,3,RISE_FX_SHEATH,0x3fc5,0);
    log_event("world_swap_equipment_fx",(u32)(uptr)a,9000,u16(a,MOTION),(u32)(real(a,FRAME)*1000));
}

static void world_rise_trail(void *a,unsigned uid,unsigned epv,float frame,unsigned dividing)
{
    const float *pelvis=world_bone(a,0);
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *blade=weapon&&word(weapon,0x30)==(uptr)a?world_bone(weapon,0):0;
    unsigned heading=u16(a,HEADING);
    float sn=world_sin(heading),cs=world_sin(heading+16384u);
    float point[3]={real(a,0x40),real(a,0x44)+90,real(a,0x48)};
    if(pelvis)for(unsigned k=0;k<3;++k)point[k]=pelvis[12+k];
    if(blade){
        float distance=dividing?100.0f:60.0f;
        /* GU uses a different Cog pose. Anchor to the corresponding blade
         * strip so the projected mesh stays with the swing on both starts. */
        for(unsigned k=0;k<3;++k)point[k]=blade[12+k]+distance*blade[8+k];
    }else if(dividing){
        /* EPV 17's Cog offset, converted to GU units in the actor basis. */
        point[0]+=180*sn-80*cs;
        point[1]+=30;
        point[2]+=180*cs+80*sn;
    }
    world_sfx_oriented(a,point,uid,blade);
    log_event("world_rise_fx",(u32)(uptr)a,epv,u16(a,MOTION),(u32)(frame*1000));
}

static void world_rise_fx_tick(void *a)
{
    unsigned motion=u16(a,MOTION),offset=w_dividing_recovery_offset(motion),area=byte(a,AREA);
    if(u16(a,STATE)!=16||(int16_t)u16(a,HP)<=0)return;
    unsigned evade=world.move==W_SCROLL_SWAP&&w_swap_is_evade(world.source)&&
        world_rise_evade_off_binding==bind_generation;
    if(offset){
        if(u16(a,ACTION)!=WORLD_DIVIDING_ACTION)return;
    }else if(!world_bound||world.actor!=(uptr)a||world.epoch!=area||
             (world.move!=W_SACRED&&!evade)||motion!=0x500+world.slot||
             u16(a,ACTION)!=world_bound_action)return;
    if(world_rise_fx_clock.actor!=a||world_rise_fx_clock.generation!=bind_generation||
       world_rise_fx_clock.motion!=motion||world_rise_fx_clock.area!=area){
        world_rise_fx_clock.actor=a;
        world_rise_fx_clock.generation=bind_generation;
        world_rise_fx_clock.motion=motion;
        world_rise_fx_clock.area=area;
        world_rise_fx_clock.seen=0;
        for(unsigned i=0;i<4;++i)world_rise_links[i].effect=0;
    }
    float frame=real(a,FRAME);
    if(!(world_rise_fx_clock.seen&1)){
        if(evade&&frame>=0)
            world_rise_evade_fx(a);
        else if(!offset&&frame>=0&&
           (world.source==W_SACRED_AUTO||world.source==W_SACRED_MANUAL||
            (world.source==W_SACRED_CLOSE&&word(a,0x3330)))){
            /* Authored 受付 (300) is at Cog, 発動 (310) at Neck_00. */
            unsigned automatic=world.source==W_SACRED_AUTO;
            unsigned joint=automatic?RISE_FX_NECK:RISE_FX_COG;
            world_rise_fx_mount(a,0,joint,automatic?0x3fe0:0x3f60,0);
            world_rise_fx_mount(a,1,joint,automatic?0x3fc5:0x3d04,0);
            world_rise_fx_mount(a,2,joint,0x3d03,0);
            log_event("world_sacred_counter_fx",(u32)(uptr)a,automatic?310:300,motion,(u32)(frame*1000));
        }else if(offset&&frame>=26+offset)
            world_rise_trail(a,0x3fe7,17,frame,1);
        else if(!offset&&world.source==W_SACRED_RELEASE&&frame>=6)
            world_rise_trail(a,0x3fe3,553,frame,0);
        else if(!offset&&world.source==W_SACRED_FINISH&&frame>=24)
            world_rise_trail(a,0x3fe4,552,frame,0);
        else if(!offset&&world.source==W_SACRED_FINAL&&frame>=24)
            world_rise_trail(a,0x3fe5,551,frame,0);
        else return;
        world_rise_fx_clock.seen|=1;
    }
    if(!offset&&world.source==W_SACRED_FINAL&&frame>=52&&!(world_rise_fx_clock.seen&2)){
        world_rise_fx_clock.seen|=2;
        world_rise_trail(a,0x3fe6,550,frame,0);
    }
}

static void world_rise_charge_flash(void *a,unsigned tier,float frame)
{
    if(!tier||tier>3)return;
    void *sheath=(void *)(uptr)word(a,0x23a4);
    const float *joint=sheath&&word(sheath,0x30)==(uptr)a?world_bone(sheath,0):0;
    float point[3]={real(a,0x40),real(a,0x44)+90,real(a,0x48)};
    if(joint)for(unsigned k=0;k<3;++k)point[k]=joint[12+k];
    world_sfx_emit(a,point,0x3fdf+tier);
    log_event("world_rise_charge",(u32)(uptr)a,1999+tier,world.source,(u32)(frame*1000));
}
