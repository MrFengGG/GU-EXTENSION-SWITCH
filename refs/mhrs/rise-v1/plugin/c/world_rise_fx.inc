/* Sunbreak weapon effect tracks use GU's native particle manager. */
enum { RISE_FX_COG,RISE_FX_NECK,RISE_FX_BLADE,RISE_FX_SHEATH };
static const float *world_rise_effect_bone(void *a,unsigned joint)
{
    if(joint==RISE_FX_COG)return world_bone(a,0);
    if(joint==RISE_FX_NECK)return world_bone(a,3);
    if(joint==5)return world_bone(a,8); /* L_Finger_06 follows the GU left wrist. */
    void *object=(void *)(uptr)word(a,joint==RISE_FX_BLADE?0x23a0:0x23a4);
    if(!object||word(object,0x30)!=(uptr)a)return 0;
    const float *bone=world_bone(object,0);
    /* Some scabbard models are rigid and have no function-0 bone. */
    return bone?bone:(const float *)((uptr)object+0xb0);
}
#include "rise_ls_epv.inc"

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

/* Enabled SetEffect/SetEffectEndKill actions in LongSword.motfsm2.43.
 * The third column is measured on the source motion, including the parent
 * state F0 aura on III, roundslash and dividing slash. */
static const struct {unsigned short mot,epv,frame;} rise_ls_fx_keys[]={
    {330,9001,0},{106,10,46},{106,100,48},
    {107,11,33},{107,100,40},{108,100,0},{108,12,18},{108,13,36},{108,14,88},
    {109,100,0},{109,15,24},{110,100,14},{110,16,38},{111,100,0},{111,17,26},
    {112,18,42},{112,100,60},{112,19,80},{115,9000,0},{117,9000,0},{117,100,0},
    {117,27,22},{119,26,2},{120,100,0},{120,20,12},{120,21,28},{122,22,4},
    {123,100,0},{123,23,12},{123,24,28},{123,25,54},{147,300,0},{155,300,0},
    {160,3010,0},{139,100,60},{159,300,5},{161,300,0},{162,300,0},{173,310,0},{170,553,6},{171,552,24},{172,551,24},{172,550,52}
};
static unsigned rise_fx_motion(unsigned raw)
{
    if((raw>>8)!=5)return 0;
    switch(raw&255){
#define RISE_GROUND(mid,native,slot) case slot:return mid;
#include "rise_ground_slots.inc"
#undef RISE_GROUND
#define RISE_FIELD(name,native,mid,next,slot,frames) case slot:return mid;
#include "rise_ls_field_slots.inc"
#undef RISE_FIELD
    case 46:return 112;
    default:return rise_extra_fx_motion[raw&255];
    }
}
/* Position field particles independently of the hunter's current motion.
 * Unlike the cast, these EPVs live in the stationary SpacingShell. */
static void rise_harvest_field_fx(void *a)
{
    static struct { unsigned serial,inside; int ribbon,spark; } clock;
    if(a!=world_harvest.actor||byte(a,AREA)!=world_harvest.area||!world_sfx_ready)return;
    float age=5400-world_harvest.frames;
    if(age<120)return;
    unsigned inside=world_harvest_inside(a);
    if(clock.serial!=world_harvest.cast_serial){
        clock.serial=world_harvest.cast_serial;clock.inside=inside;
        clock.ribbon=-1;clock.spark=-1;
    }
    unsigned touch=inside!=clock.inside&&world_harvest_within(a,2100.f);
    clock.inside=inside;
    /* A stepped GU generator holds each luminous speck for its source
     * lifetime. Spread the motes around the reachable circumference. */
    int spark=(int)((age-120)/3),ribbon=age>=140?(int)((age-140)/20):-1;
    unsigned emit_spark=spark!=clock.spark,emit_ribbon=ribbon!=clock.ribbon;
    if(!touch&&!emit_spark&&!emit_ribbon)return;
    clock.spark=spark;clock.ribbon=ribbon;
    for(unsigned i=0;i<sizeof(rise_ls_emitters)/sizeof(*rise_ls_emitters);++i){
        const typeof(rise_ls_emitters[0]) *e=rise_ls_emitters+i;
        float point[4]={0};
        if(e->epv==3005&&touch){
            for(unsigned k=0;k<3;k++)point[k]=real(a,0x40+k*4)+e->offset[k];
        }else if(e->epv==3001&&(e->delay==120?emit_spark:emit_ribbon)){
            unsigned phase=e->delay==120?(unsigned)spark*25033u:(unsigned)ribbon*7282u;
            /* Source emitter spans 12..13 m around the radius-12.75 mesh.
             * Carry its radial and vertical variance over to the 20 m field. */
            unsigned seed=phase*1664525u+1013904223u;
            float radius=e->delay==120?(1200.f+(seed&255)*(100.f/255))*(2000.f/1275):2000.f;
            point[0]=world_harvest.center[0]+radius*world_sin(phase);
            point[2]=world_harvest.center[2]+radius*world_sin(phase+16384);
            if(!world_harvest_surface(a,point[0],point[2],point+1))continue;
            point[1]+=e->offset[1];
            if(e->delay==120)point[1]+=((int)((seed>>8)&255)-128)*(50.f/128);
        }else continue;
        world_sfx_place(a,point,e->uid,0,e->rotation);
    }
}
static void world_rise_fx_tick(void *a)
{
    unsigned raw=rise_fx_raw(a),area=byte(a,AREA),motion=u16(a,MOTION);
    float frame=real(a,FRAME);
    if(!local_guild(a)||(int16_t)u16(a,HP)<=0){rise_fx_clock.actor=0;return;}
    rise_harvest_field_fx(a);
    unsigned fresh=rise_fx_clock.actor!=a||rise_fx_clock.raw!=raw||rise_fx_clock.area!=area||
                   frame+.01f<rise_fx_clock.last||rise_fx_clock.binding!=bind_generation;
    float last=fresh?-1.f:rise_fx_clock.last;
    if(fresh)rise_fx_clock.success=0;
    rise_fx_clock.actor=a;rise_fx_clock.raw=raw;rise_fx_clock.area=area;
    rise_fx_clock.binding=bind_generation;rise_fx_clock.last=frame;
    rise_fx_step(a);
    unsigned mid=rise_fx_motion(raw),offset=0;
    if(raw==WORLD_RISE_SHEATHE_MOTION&&world_iai_put_away.actor==a&&world_iai_put_away_active(a))mid=330;
    if((raw&255)==29&&mid==119)return;
    if(u16(a,STATE)==16&&u16(a,ACTION)==WORLD_DIVIDING_ACTION){
        offset=w_dividing_recovery_offset(motion);
        if(offset)mid=111;
    }
    if(world_bound&&world.actor==(uptr)a&&world.epoch==area&&motion==0x500+world.slot){
        switch(world.move){
        case W_SILK:
            if(world.source==W_HARVEST)mid=160;
            if(world.source==W_TEMPERED)mid=159;
            if(world.source==W_SAKURA_DRAW)mid=139;
            if(world.source==W_SAKURA_END){
                /* Only Sakura's MOT109 ending owns this sheath puff. */
                mid=109;
                if(last<95&&frame>=95)rise_ls_epv_at(a,9001,95);
            }
            break;
        case W_BIG:mid=155;break;
        case W_FORESIGHT:mid=147;break;
        case W_SCROLL_SWAP:
            if(last<0&&w_swap_is_evade(world.source)&&world_rise_evade_off_binding==bind_generation)
                rise_ls_epv_at(a,9000,0);
            break;
        case W_SACRED:
            switch(world.source){
            case W_SACRED_CLOSE:mid=word(a,0x3330)?161:0;break;
            case W_SACRED_AUTO:mid=173;break;
            case W_SACRED_MANUAL:mid=162;break;
            case W_SACRED_RELEASE:mid=170;break;
            case W_SACRED_FINISH:mid=171;break;
            case W_SACRED_FINAL:mid=172;break;
            }
            break;
        }
    }
    for(unsigned i=0;i<sizeof(rise_motion_fx_keys)/sizeof(*rise_motion_fx_keys);++i){
        const typeof(rise_motion_fx_keys[0]) *key=rise_motion_fx_keys+i;
        if(key->mot!=mid)continue;
        float start=offset+key->start,end=offset+key->end;
        if(last<start&&frame>=start&&frame<end)rise_ls_epv_at(a,key->epv,start);
        if(last<end&&frame>=end)rise_ls_epv_end(a,key->epv);
    }
    unsigned success=world_bound&&world.actor==(uptr)a&&world.epoch==area&&
                     motion==0x500+world.slot&&(world.counter_success||world_counter_seen);
    /* MOT147 accepts the evasion earlier, but its successful return slash
     * enters atk_147_end at F48. That node, not the evasion, owns 150/310. */
    if(mid==147&&success&&last<48&&frame>=48)rise_ls_epv_at(a,310,48);
    if(mid==159){
        unsigned cut=success?45:36;
        if(last<cut&&frame>=cut)rise_ls_epv_at(a,30,cut);
    }
    if(mid==155){
        /* The contact latches during the catch. The success/failed states
         * are chosen when that state exits at F18, on the same MOT155 clock. */
        if(last<18&&frame>=18){
            rise_ls_epv_end(a,300);
            rise_fx_clock.success=success;
            if(success)rise_ls_epv_at(a,310,18);
        }
        if(rise_fx_clock.success){
            if(last<40&&frame>=40)rise_ls_epv_at(a,100,40);
            if(last<50&&frame>=50)rise_ls_epv_at(a,500,50);
        }
    }
    for(unsigned i=0;i<sizeof(rise_ls_fx_keys)/sizeof(*rise_ls_fx_keys);++i){
        if(rise_ls_fx_keys[i].mot!=mid)continue;
        unsigned epv=rise_ls_fx_keys[i].epv;
        float at=(float)(offset+rise_ls_fx_keys[i].frame);
        /* MOT106 shares a clip with the insufficient-gauge Spirit I.
         * Only the funded native action 16 enters the source o branch. */
        if(mid==106&&u16(a,ACTION)!=16)continue;
        if(mid==110&&(rise_step_fx.actor!=a||rise_step_fx.area!=area||!rise_step_fx.powered))continue;
        if(last>=at||frame<at||(epv==300&&((mid==155&&frame>=18)||(mid==147&&!world.foresight_gauge))))continue;
        if(epv>=550&&epv<=553)world_rise_trail(a,0x3fe6-(epv-550),epv,frame,0);
        else rise_ls_epv_at(a,epv,at);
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
