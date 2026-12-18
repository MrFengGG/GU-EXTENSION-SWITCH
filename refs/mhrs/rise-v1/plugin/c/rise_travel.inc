/* Shared movement owns the motion tree and LS owns its native action and insect pool. */
extern unsigned ml_ls_common_start(void *, unsigned);
extern unsigned ml_ls_common_airborne(void *);
extern unsigned ml_ls_common_air_edges(void *,unsigned,unsigned);
extern unsigned ml_ls_common_travel_tick(void *);
extern void ml_ls_common_stop(void *);
extern void ml_ls_common_motion(void *,u32 *,u32 *,float *,float *,float *);
extern u32 ml_ls_common_walk(void *,u32,u32,u32,NativeCall);
#include "rise_common_travel.h"
static struct LsTravelView travel;
extern unsigned ml_ls_common_view(void *,struct LsTravelView *);
#include "rise_travel_feedback.inc"
static unsigned travel_sample;
static void *travel_sample_actor;
static struct {
    void *actor;
    unsigned area,action;
} travel_air_attack;

unsigned ml_ls_common_carrier(void *a)
{
    if (world.move && !(world.source==W_SWAP_SHEATHED))return 0;
    if(world.move){world_commit(a,w_leave(&world));world_cleanup(a,0);}
    ++submitting;
    virtual_request(a,16,235,0);
    --submitting;
    if(u16(a,STATE)!=16 || u16(a,ACTION)!=235)return 0;
    ((void (*)(void *,u32,u32,u32))(main_base+0x282fd8))(a,0,0,0);
    *(unsigned char *)((uptr)a+5)=1;
    return 1;
}
unsigned ml_ls_common_bug(void *a) { return world_wire_available(a,1); }
void ml_ls_common_spend(void *a,unsigned frames,unsigned wirefall)
{
    world_wire_consume(a,1,(float)frames,wirefall);
}

float ml_ls_sacred_evade_scale(void *a)
{
    if(!world_bound || world_bound_actor!=(uptr)a || world.move!=W_SACRED ||
       !w_sacred_is_step(world.source) || u16(a,STATE)!=16 ||
       u16(a,ACTION)!=world_bound_action || u16(a,MOTION)!=0x500+world.slot)return 1.f;
    static const float rates[]={1.f,1.5f,1.75f,2.f};
    return rates[gu_native_mod_settings_v1(WORLD_SETTINGS_READ,WORLD_SACRED_EVADE_EXTENDER,0)&3u];
}
unsigned ml_ls_common_after_swap(void *a)
{
    return world.actor==(uptr)a && world.source==W_SWAP_SHEATHED && real(a,FRAME)>=70.f;
}
unsigned ml_ls_common_swap(void *a)
{
    ++submitting;virtual_request(a,1,0,0);--submitting;
    if(u16(a,STATE)!=1||u16(a,ACTION)!=0)return 0;
    world_scroll_accept_chord(a,SCROLL_FROM_IDLE);
    return world_scroll.pending!=0;
}
static unsigned rise_request_air_draw(void *a,unsigned spirit,unsigned preserve_air)
{
    unsigned action=spirit?42:32;
    if(preserve_air)travel_air_attack=(typeof(travel_air_attack)){a,byte(a,AREA),action};
    ++submitting;virtual_request(a,16,action,0);--submitting;
    const unsigned accepted=u16(a,STATE)==16&&u16(a,ACTION)==action;
    if(preserve_air&&!accepted)travel_air_attack.actor=0;
    return accepted;
}

unsigned ml_ls_common_jump(void *a,unsigned spirit)
{
    return rise_request_air_draw(a,spirit,ml_ls_common_airborne(a));
}

unsigned ml_ls_common_landing_draw(void *a,unsigned spirit,unsigned heading)
{
    if(word(a,AIR)&0x400 || world.move)return 0;
    if(spirit){
        put(a,HEADING,heading);put(a,TARGET,heading);
        ++submitting;virtual_request(a,16,20,0);--submitting;
        return u16(a,STATE)==16&&u16(a,ACTION)==20;
    }
    MLObservation b=observe(a,1);
    b.heading=heading;
    b.magnitude=0;
    return world_sheathe_redraw(a,&b,0,10);
}

static unsigned rise_natural_cast_ready(void *a)
{
#if ML_WORLD_INPUT_VM
    return rise_sheathed_fall_action(u16(a,STATE),u16(a,ACTION))&&byte(a,0x2505)==2&&
        !(byte(a,DRAWN)&1)&&!world.move;
#else
    return 0;
#endif
}

static unsigned rise_travel_start(void *a,unsigned kind,float input_frame)
{
    if(moving_sheathe_wire(a,kind,input_frame))return 1;
    if(kind>=3||!rise_natural_cast_ready(a))return ml_ls_common_start(a,kind);

    rise_sample_natural_mount(a);
    rise_natural_cast_actor=a;
    const unsigned accepted=ml_ls_common_start(a,kind);
    rise_natural_cast_actor=0;
    return accepted;
}
static unsigned rise_travel_airborne(void *a) { return ml_ls_common_airborne(a); }
static unsigned rise_travel_attack_owned(void *a)
{
    if(travel_air_attack.actor!=a)return 0;
    if(travel_air_attack.area!=byte(a,AREA)||u16(a,STATE)!=16||u16(a,ACTION)!=travel_air_attack.action){
        travel_air_attack.actor=0;
        return 0;
    }
    return 1;
}
static unsigned travel_air_input(void *a,unsigned pressed,unsigned held)
{
    const unsigned edges=ml_ls_common_air_edges(a,pressed,held);
#if ML_WORLD_INPUT_VM
    if(!edges)return rise_sheathed_fall_input(a,pressed,held);
#endif
    return edges;
}
static unsigned rise_travel_update(void *a)
{
    static unsigned last;
    rise_travel_attack_owned(a);
    if(travel_sample_actor==a && travel_sample==sample_sequence)return ml_ls_common_travel_tick(0);
    travel_sample_actor=a;travel_sample=sample_sequence;
    travel_load();
    if(ml_ls_common_view(a,&travel)){
        if(travel.slot!=last||travel.phase==TRAVEL_CAST&&real(a,FRAME)<travel_sound_from){
            if(travel.phase==TRAVEL_CAST)++travel_serial;
            travel_sound_from=-1;
        }
        last=travel.slot;
        travel_feedback_tick(a,real(a,FRAME),real(a,0x1c));
    }else{
        last=~0u;
        travel_fx_clear(a);
    }
    unsigned active=ml_ls_common_travel_tick(a);
    if(active)world_wire_tick(a,real(a,0x1c));
    return active;
}
