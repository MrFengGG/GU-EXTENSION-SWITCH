/* World cFinishStepJump copies ActionParam4[0] (runtime 0x9f0):
 * vector +0x10, gravity +0x20, time rate +0x24. cFinishAirAttack
 * applies ActionParam4[1] at source trigger bit4, frame30 (runtime0xa20).
 * File offsets1476..1512 are retained in world_physics_source.json.
 * GU velocities use simulation frames; the native floor solver owns position.
 */
static NativeCall world_original_floor;
static unsigned world_air_owned,world_air_actor,world_air_epoch,world_down_applied;
static unsigned world_silk_step_owned;
static unsigned world_floor_depth,world_saved_mode,world_saved_tag;
static float world_saved_gravity;
static float world_rise_dx,world_rise_dz,world_rise_hold;
static unsigned world_air_sample;
#if ML_WORLD_STYLE_ENHANCED
#include "rise_silk_vertical.h"
static float silk_jump_origin;
static float silk_jump_height(unsigned source,float frame)
{
    const short *curve=source==W_KICK_HIT?rise_silk_y_136:rise_silk_y_133;
    unsigned last=source==W_KICK_HIT?sizeof(rise_silk_y_136)/sizeof(*curve)-1:
        sizeof(rise_silk_y_133)/sizeof(*curve)-1;
    if(frame<=0)return 0;
    if(frame>=last)return curve[last]*.25f;
    unsigned i=(unsigned)frame;
    return (curve[i]+(curve[i+1]-curve[i])*(frame-i))*.25f;
}
#endif
static unsigned world_air_owner(void *a)
{
    return world_air_owned&&world_air_actor==(u32)(uptr)a&&world_air_epoch==byte(a,AREA);
}
static unsigned world_helm_airborne(void *a)
{
    /* Physics stays owned across the three animation binds. */
    unsigned action=u16(a,ACTION);
    return a==(void *)(uptr)world.actor&&world.move>=W_RISE&&world.move<=W_DOWN&&
        world_air_owner(a)&&local_guild(a)&&u16(a,STATE)==16&&
        action>=w_action(W_RISE)&&action<=w_action(W_DOWN)&&real(a,0x44)>real(a,0x10f0)+1;
}
static void world_zero_velocity(void *a)
{
    for(unsigned i=0;i<3;++i){put(a,0x1010+4*i,0);put(a,0x1020+4*i,0);}
}
static float world_sin(unsigned angle)
{
    int n=(int)(angle&65535u);if(n>32768)n-=65536;
    if(n>16384)n=32768-n;else if(n<-16384)n=-32768-n;
    float x=(float)n*(3.14159265358979323846f/32768.0f),t=x*x;
    return x*(1+t*(-1.0f/6+t*(1.0f/120+t*(-1.0f/5040+t*(1.0f/362880-t/39916800)))));
}
static void world_physics_end(void *a)
{
    if(!world_air_owned)return;
    if(world_air_owner(a)){
        unsigned airborne=real(a,0x44)>real(a,0x10f0)+1;
        *(unsigned char *)((uptr)a+0x2505)=airborne?2:world_saved_mode;
        *(unsigned char *)((uptr)a+0x2ed3)=airborne?1:world_saved_tag;
        if(!airborne)world_zero_velocity(a);
        set_real(a,0x1024,airborne&&world_saved_gravity>=0?-.2272727f:world_saved_gravity);
    }
    world_air_owned=world_down_applied=world_silk_step_owned=0;
}
static void world_take_air(void *a)
{
    if(!world_air_owner(a)){
        world_air_owned=1;world_air_actor=(u32)(uptr)a;world_air_epoch=byte(a,AREA);
        world_saved_mode=byte(a,0x2505);world_saved_tag=byte(a,0x2ed3);
        world_saved_gravity=real(a,0x1024);
    }
    *(unsigned char *)((uptr)a+0x2505)=2;
    *(unsigned char *)((uptr)a+0x2ed3)=1;
}
static unsigned world_silk_ground(void)
{
    return ML_WORLD_STYLE_ENHANCED&&world.move==W_SILK&&
        (world.source==W_KICK_DRAW||world.source==W_KICK_MISS||
         world.source==W_KICK_LAND||world.source==W_KICK_HELM_LAND||
         (world.source>=W_SAKURA_DRAW&&world.source<=W_SAKURA_END));
}
static unsigned rise_kick_air_phase(unsigned move, unsigned source)
{
    if(move!=W_SILK)return 0;
    switch(source){
    case W_KICK_LEAP: case W_KICK_FALL:
    case W_KICK_HIT: case W_KICK_DROP:
    case W_KICK_HELM_RISE: case W_KICK_HELM_CUT:
    case W_KICK_HELM_GLIDE: case W_KICK_HELM_FALL:
        return 1;
    default:
        return 0;
    }
}
static void world_physics_begin(void *a,unsigned move,unsigned magnitude)
{
    unsigned kick=ML_WORLD_STYLE_ENHANCED&&rise_kick_air_phase(move,world.source);
    if(!kick&&(move<W_RISE||move>W_DOWN)){
        if(!world_silk_step_owned||!world_silk_ground())world_physics_end(a);
        return;
    }
    world_take_air(a);
    if(kick){
        if(world.source==W_KICK_FALL||world.source==W_KICK_HELM_FALL)return;
        float forward=0,velocity=0,gravity=0;
        switch(world.source){
        case W_KICK_LEAP:forward=20;velocity=25;gravity=-1.1f;break;
        case W_KICK_HIT:case W_KICK_HELM_RISE:
#if ML_WORLD_STYLE_ENHANCED
            silk_jump_origin=real(a,0x44);
#endif
            break;
        case W_KICK_DROP:forward=.01f;velocity=-58;gravity=-.1f;break;
        case W_KICK_HELM_CUT:forward=.175f;velocity=-36;gravity=-.1f;break;
        case W_KICK_HELM_GLIDE:forward=.175f;velocity=-36;gravity=-.1f;break;
        }
        set_real(a,0x1010,world_sin(world.heading)*forward);
        set_real(a,0x1018,world_sin(world.heading+16384)*forward);
        set_real(a,0x1014,velocity);set_real(a,0x1024,gravity);
        return;
    }
    if(move==W_RISE){
        world_zero_velocity(a);
        /* Two live World runs: 16 updates at 0.02, ending at F0.32.
         * This timer begins at GU motion bind, after the hit request. */
        world_rise_hold=16.0f/60.0f;world_air_sample=sample_sequence;
        set_real(a,0x1010,world_rise_dx/60);set_real(a,0x1018,world_rise_dz/60);
    }else if(move==W_AIR){
        set_real(a,0x1014,1050.0f*1.3f/60.0f);
        set_real(a,0x1024,-1250.0f*1.3f*1.3f/3600.0f);
        float forward=magnitude>=50?200.0f*1.3f/60.0f:0;
        set_real(a,0x1010,world_sin(world.heading)*forward);
        set_real(a,0x1018,world_sin(world.heading+16384u)*forward);
        world_down_applied=0;
    }
}
static void world_physics_tick(void *a)
{
    if(!world_air_owner(a)||!world.move||!world_bound||u16(a,MOTION)!=0x500+world.slot||
       world.actor!=(u32)(uptr)a||world.epoch!=byte(a,AREA))return;
    if(world_silk_step_owned&&world_silk_ground()&&
       real(a,0x44)<=real(a,0x10f0)+1&&real(a,0x1014)<=0){
        /* The native floor already selected falling mode when we kept the
         * grounded move. Restore the ground mode on contact. */
        const unsigned sakura=world.source>=W_SAKURA_DRAW&&world.source<=W_SAKURA_END;
        log_event(sakura?"world_sakura_step_touch":"world_kick_step_touch", (u32)(uptr)a, (u32)real(a,FRAME),
            byte(a,0x2505), world_saved_mode);
        world_saved_mode=world_saved_tag=0;
        world_saved_gravity=0.f;
        world_physics_end(a);
        return;
    }
    *(unsigned char *)((uptr)a+0x2505)=2;
    *(unsigned char *)((uptr)a+0x2ed3)=1;
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SILK&&(world.source==W_KICK_HIT||world.source==W_KICK_HELM_RISE)){
        float step=real(a,0x1c);
        if(step>0&&step<30){
            float next=silk_jump_origin+silk_jump_height(world.source,real(a,FRAME)+step);
            set_real(a,0x1014,(next-real(a,0x44))/step);
            set_real(a,0x1024,0);
        }
        return;
    }
#endif
    if(world.move==W_RISE){
        if(world_air_sample!=sample_sequence){
            world_air_sample=sample_sequence;float dt=real(a,0x1c)/60;
            if(dt>0&&dt<.5f)world_rise_hold-=dt;
        }
        float speed=world_rise_hold>0.00001f?.02f:1;
        set_real(a,0x50c,speed);set_real(a,0x14b0,speed);
    }
    if(world.move!=W_DOWN||real(a,FRAME)<30)return;
    unsigned initial=!world_down_applied;
    if(initial||(real(a,0x44)>real(a,0x10f0)+1&&real(a,0x1024)>=0)){
        /* Zeroed gravity can strand this private action above the native floor.
         * Restore only the owned airborne dive, retaining existing fall speed. */
        if(initial){put(a,0x1010,0);put(a,0x1018,0);world_down_applied=1;}
        if(initial||real(a,0x1014)>=0)set_real(a,0x1014,-3000.0f*1.5f/60.0f);
        set_real(a,0x1024,-1200.0f*1.5f*1.5f/3600.0f);
        log_event(initial?"world_dive":"world_dive_resume",(u32)(uptr)a,(u32)real(a,FRAME),word(a,0x44),word(a,0x10f0));
    }
}
static unsigned world_step_down_move(void)
{
    return world.move==W_FORESIGHT||world.move==W_SHEATHE||
        (ML_WORLD_STYLE_ENHANCED&&world.move==W_BIG)||world_silk_ground();
}
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
static unsigned rise_drawn_ledge_walk(void *a)
{
    return local_guild(a)&&!world.move&&u16(a,STATE)==2&&u16(a,ACTION)==0&&
        !byte(a,0x2505)&&u16(a,0x1410)>=50&&(int16_t)u16(a,HP)>0&&
        ml_ls_drawn_motion((u32)(uptr)a,*(const uint16_t *)((uptr)a+MOTION));
}
static void rise_drawn_ledge_depart(void *a,float outgoing_y)
{
    /* A short source stride can sample a steep face in increments below
     * GU's 30-unit drop. Test the measured grade at the native walk's
     * roughly 8-unit stride, then let GU handle the fall and contact. */
    float drop=outgoing_y-real(a,0x44);
    float dx=real(a,0x40)-real(a,0x1000),dz=real(a,0x48)-real(a,0x1008);
    float stride_sq=dx*dx+dz*dz;
    const float native_stride=8.f,native_drop=30.f;
    if(!(drop>0&&stride_sq>=1.f&&drop*drop*native_stride*native_stride>
         stride_sq*native_drop*native_drop))return;
    typedef void (*PhysicsMode)(void *,unsigned);
    void *vtable=(void *)(uptr)word(a,0);
    PhysicsMode set_mode=(PhysicsMode)(uptr)word(vtable,0x300);
    float ground_y=real(a,0x44);
    set_real(a,0x44,outgoing_y);
    set_mode(a,2);
    virtual_request(a,4,1,0);
    if(u16(a,STATE)!=4||u16(a,ACTION)!=1){
        set_mode(a,0);
        set_real(a,0x44,ground_y);
    }
}
#endif
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
static struct {
    void *actor;
    unsigned area,sample,jump,attack;
    float elapsed;
} natural_fall;

static unsigned rise_request_air_draw(void *a,unsigned spirit,unsigned preserve_air);

static unsigned rise_sheathed_fall_action(unsigned state,unsigned action)
{
    return state==4&&(action==0||action==1||action==14);
}

static void rise_begin_sheathed_fall(void *a,unsigned area,unsigned action)
{
    if(natural_fall.actor!=a||natural_fall.area!=area){
        natural_fall=(typeof(natural_fall)){
            .actor=a,.area=area,.sample=sample_sequence,.jump=action!=1,
        };
    }
}

static unsigned rise_sheathed_fall_input(void *a,unsigned pressed,unsigned held)
{
    const unsigned action=u16(a,ACTION);
    if(!rise_sheathed_fall_action(u16(a,STATE),action)||byte(a,0x2505)!=2||
       (byte(a,DRAWN)&1)||world.move)return 0;
    extern unsigned ml_ls_natural_air_command(unsigned,unsigned,unsigned *);
    unsigned attack=0;
    const unsigned consume=ml_ls_natural_air_command(pressed,held,&attack);
    if(consume){
        rise_begin_sheathed_fall(a,byte(a,AREA),action);
        natural_fall.attack=attack;
    }
    return consume;
}

static void rise_sheathed_fall_tick(void *a,unsigned after_floor)
{
    const unsigned state=u16(a,STATE),action=u16(a,ACTION);
    const unsigned fall=rise_sheathed_fall_action(state,action);
    if(update_depth||(!fall&&natural_fall.actor!=a))return;
    const unsigned area=byte(a,AREA);
    if(!local_guild(a)||(byte(a,DRAWN)&1)||world.move){
        if(natural_fall.actor==a)natural_fall.actor=0;
        return;
    }
    const unsigned mode=byte(a,0x2505);
    if(fall&&mode==2){
        rise_begin_sheathed_fall(a,area,action);
        if(!after_floor)rise_sample_natural_mount(a);
        if(natural_fall.sample!=sample_sequence){
            const float step=real(a,0x1c);
            natural_fall.sample=sample_sequence;
            if(step>0.f&&step<30.f)natural_fall.elapsed+=step;
        }
        if(!after_floor&&natural_fall.attack){
            const unsigned attack=natural_fall.attack;
            natural_fall.attack=0;
            /* The jump start opens at F6 with no pre-buffer. A walk
             * departure and the rest of the fall accept the new press. */
            if((!natural_fall.jump||natural_fall.elapsed>=6.f)&&
               !(word(a,AIR)&0x400)){
                const MLObservation input=observe(a,1);
                const u32 heading=word(a,HEADING),target=word(a,TARGET);
                put(a,HEADING,input.input_heading);
                put(a,TARGET,input.input_heading);
                ++update_depth;
                const unsigned accepted=rise_request_air_draw(a,attack==42,1);
                --update_depth;
                if(accepted){
                    log_event("rise_natural_air",(u32)(uptr)a,attack,(u32)(natural_fall.elapsed*1000.f),action);
                    natural_fall.actor=0;
                }
                else{put(a,HEADING,heading);put(a,TARGET,target);}
            }
        }
        return;
    }
    if(!after_floor||natural_fall.actor!=a)return;
    natural_fall.actor=0;
    const unsigned landing=fall||(state==4&&(action==2||action==3))||
        (state==2&&(action==21||action==23));
    const float height=real(a,0x44)-real(a,0x10f0);
    if(natural_fall.area!=area||mode!=0||!landing||height<-.5f||height>.5f)return;
    float elapsed=natural_fall.elapsed;
    const float step=real(a,0x1c);
    if(natural_fall.sample!=sample_sequence&&step>0.f&&step<30.f)elapsed+=step;
    extern unsigned ml_ls_common_natural_land(void *,float,unsigned);
    ++update_depth;
    ml_ls_common_natural_land(a,elapsed,natural_fall.jump);
    --update_depth;
}
#endif

static u32 world_floor(void *a,u32 b,u32 c,u32 d)
{
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
    rise_sheathed_fall_tick(a,0);
#endif
#if ML_WORLD_STYLE_ENHANCED
    if(rise_travel_airborne(a)||(u16(a,ACTION)==42&&byte(a,0x2505)==2&&rise_travel_attack_owned(a)
#if ML_WORLD_INPUT_VM
       &&!rise_air_spirit_bound(a)
#endif
       )){
        unsigned char *jump=(unsigned char *)((uptr)a+0x2ed3);
        unsigned char saved=*jump;*jump=0;
        u32 result=world_original_floor(a,b,c,d);
        *jump=saved;
        return result;
    }
#endif
    unsigned owned=local_guild(a)&&world.actor==(u32)(uptr)a&&world.move&&
        world.epoch==byte(a,AREA)&&(world_air_owner(a)||world_step_down_move());
    if(!owned){
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
        unsigned drawn_walk=rise_drawn_ledge_walk(a);
        float outgoing_y=drawn_walk?real(a,0x44):0.f;
        unsigned attack_airborne=rise_air_spirit_prepare_floor(a)||
            (rise_jump_slash_airborne(a)&&byte(a,0x2505)==2);
        unsigned char *jump=(unsigned char *)((uptr)a+0x2ed3);
        unsigned char saved_jump=*jump;
        if(attack_airborne)*jump=0;
#endif
        u32 result=world_original_floor(a,b,c,d);
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
        if(attack_airborne&&byte(a,0x2505)==2)*jump=saved_jump;
        rise_air_spirit_contact(a);
        rise_jump_slash_contact(a);
        rise_sheathed_fall_tick(a,1);
        if(drawn_walk&&rise_drawn_ledge_walk(a))rise_drawn_ledge_depart(a,outgoing_y);
        unsigned state=u16(a,STATE);
        if((state==4||(state==2&&u16(a,ACTION)==21))&&local_guild(a))rise_ledge_update(a);
#endif
        return result;
    }
    world_physics_tick(a);++world_floor_depth;
    u32 result=world_original_floor(a,b,c,d);
    --world_floor_depth;return result;
}
