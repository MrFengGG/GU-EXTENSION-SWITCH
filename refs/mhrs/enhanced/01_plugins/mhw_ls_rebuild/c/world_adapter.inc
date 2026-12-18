/* Included in the guarded native adapter. Private actions never enter GU's
 * stock weapon switch. Native hurt/scene requests retain their destination. */
static WState world;
#if ML_WORLD_STYLE_ENHANCED
static unsigned world_settings_active;
static void world_refresh_settings(void *a)
{
    unsigned state=u16(a,STATE),action=u16(a,ACTION);
    if(!world.move&&((state==1&&action==0)||(state==2&&action<=2)))
        world_settings_active=ml_world_setting_changes();
}
#endif
#include "world_gauge_gain.h"
static unsigned world_normal_gauge_tenths;
static NativeCall world_original_gauge_gain;
static u32 world_gauge_gain(void *a,u32 amount,u32 c,u32 d)
{
    int gain=(int)amount;
    unsigned own=local_guild(a)&&world.actor==(u32)(uptr)a&&world.epoch==byte(a,AREA)&&
        (int16_t)u16(a,HP)>0&&!world.move&&world_normal_gauge_action(u16(a,STATE),u16(a,ACTION));
    unsigned before=own?word(a,0x2780):0;
    if(own&&before<100)gain=world_normal_gauge_gain(gain,&world_normal_gauge_tenths);
    u32 result=world_original_gauge_gain(a,(u32)gain,c,d);
    if(own){
        if(word(a,0x2780)>=100)world_normal_gauge_tenths=0;
        if((int)amount>0)log_event("world_normal_gain",(u32)(uptr)a,amount,(u32)gain,(before<<16)|word(a,0x2780));
    }
    return result;
}
static unsigned world_loop_actor,world_loop_epoch,world_loop_action,world_loop_facing;
static void world_loop_heading(void *a)
{
    if(!world_loop_actor)return;
    if(world_loop_actor!=(u32)(uptr)a||world_loop_epoch!=byte(a,AREA)||
       u16(a,STATE)!=16||u16(a,ACTION)!=world_loop_action||(int16_t)u16(a,HP)<=0||world.move){
        world_loop_actor=0;return;
    }
    put(a,HEADING,world_loop_facing);put(a,TARGET,world_loop_facing);
}
#include "world_blend.h"
static float world_entry_blend;
static void *world_idle_actor;static unsigned world_idle_motion,world_idle_epoch;
static float world_entry_start,world_entry_speed=1;
#if ML_WORLD_INPUT_VM && ML_WORLD_INPUT_TRACE
static unsigned world_input_trace_sample,world_input_trace_actor,world_input_trace_flags[5];
static void world_input_trace(void *a,const WObservation *o)
{
    if(world_input_trace_sample==sample_sequence&&world_input_trace_actor==(u32)(uptr)a)return;
    if(world_input_trace_actor!=(u32)(uptr)a){
        world_input_trace_actor=(u32)(uptr)a;
        for(unsigned i=0;i<5;++i)world_input_trace_flags[i]=0;
        log_event("world_input_vm",(u32)(uptr)a,1,0,0);
    }
    world_input_trace_sample=sample_sequence;
    const WCommands *c=&world.controls.commands;
    static const unsigned commands[]={25,32,39,53,60};
    unsigned source=w_source(o->base.motion);
    if((o->state==1||o->state==2)&&o->base.native_action<=5)source=1;
    const WEvent *e=w_event(source,o->base.animation_frame);
    for(unsigned i=0;i<5;++i){
        unsigned id=commands[i],word=id/32,bit=1u<<(id%32);
        unsigned flags=((c->raw[word]&bit)!=0)|(((c->observed[word]&bit)!=0)<<1)|
            (((c->buffered[word]&bit)!=0)<<2)|(((c->executable[word]&bit)!=0)<<3)|
            (((c->raw_executable[word]&bit)!=0)<<4);
        unsigned p=world_command_bits[id];unsigned permission=e?(e->input[(p-1)/32]>>((p-1)%32))&3:0;
        unsigned record=flags|(o->base.held<<8)|(permission<<16);
        if(record==world_input_trace_flags[i])continue;
        world_input_trace_flags[i]=record;
        log_event("world_input_command",(u32)(uptr)a,id|(source<<8),
            record,(u32)(o->base.animation_frame*1000));
    }
}
#endif
/* Preserve a native solo request until its raw key has matured AND source
 * TIML permits execution. The raw-key clock already ran during recovery. */
static struct {unsigned active,actor,epoch,motion,generation,action,flags,button,owner_action,owner_state;} world_r_gate;
#include "world_hits.h"
static unsigned world_bound,world_bound_actor,world_bound_action,world_last_sample;
static float world_regen,world_helm_regen,world_regen_fraction;
static float world_regen_hud_frame;
static void (*world_original_spirit_hud)(void *);

#if ML_WORLD_STYLE_ENHANCED
enum { WORLD_GUI_POLYGON_DRAW = 0xa4e7b4, WORLD_GUI_POLYGON_INVALIDATE = 0x54868c };
static void (*world_original_polygon_draw)(void *,void *);
static void *world_spirit_polygon;
static void *world_spirit_gui;
static unsigned world_spirit_glow;

static void *world_spirit_fill(void *hud,void *gui)
{
    // The native gauge update applies hud+0x60 to this animation child.
    unsigned group=word(hud,0x64),part=word(hud,0x68),split=word(gui,0x298);
    void *list=(void *)(uptr)word(gui,group<split?0xf8:0x294);
    if(!list)return 0;
    void *animation=(void *)(uptr)word(list,(group<split?group:group-split)*4);
    if(!animation)return 0;
    void *children=(void *)(uptr)word(animation,0xd8);
    if(!children)return 0;
    void *polygon=(void *)(uptr)word(children,part*4);
    if(!polygon||word(polygon,0x74)!=(uptr)gui)return 0;
    void *vtable=(void *)(uptr)word(polygon,0);
    return vtable&&word(vtable,0x3c)==main_base+WORLD_GUI_POLYGON_DRAW?polygon:0;
}

static u32 world_blend_spirit_glow(u32 color,unsigned alpha)
{
    static const unsigned warm_white[]={248,235,223};
    u32 blended=color&0xff000000u;
    for(unsigned channel=0;channel<3;++channel){
        unsigned shift=channel*8;
        unsigned base=(color>>shift)&255u;
        blended|=((base*(255u-alpha)+warm_white[channel]*alpha+127u)/255u)<<shift;
    }
    return blended;
}

static void world_polygon_draw(void *polygon,void *context)
{
    if(polygon!=world_spirit_polygon||word(polygon,0x74)!=(uptr)world_spirit_gui){
        world_original_polygon_draw(polygon,context);
        return;
    }
    extern void ml_scroll_on_hud(unsigned);
    if(world_scroll.actor&&(int16_t)u16(world_scroll.actor,HP)>0&&!world_scroll_menu_open())
        ml_scroll_on_hud(world_scroll.blue+1);
    u32 colors[4];
    unsigned alpha=world_spirit_glow;
    if(alpha){
        for(unsigned i=0;i<4;++i){
            colors[i]=word(polygon,0xa4+i*4);
            put(polygon,0xa4+i*4,world_blend_spirit_glow(colors[i],alpha));
        }
    }
    // Refresh the native vertex buffers as the pulse changes and when it ends.
    ((void (*)(void *))(main_base+WORLD_GUI_POLYGON_INVALIDATE))(polygon);
    world_original_polygon_draw(polygon,context);
    if(alpha)for(unsigned i=0;i<4;++i)put(polygon,0xa4+i*4,colors[i]);
}

static void world_install_spirit_draw(void)
{
    const u32 *draw=(const u32 *)(main_base+WORLD_GUI_POLYGON_DRAW);
    const u32 *invalidate=(const u32 *)(main_base+WORLD_GUI_POLYGON_INVALIDATE);
    if(draw[0]!=0xe92d4ff0u||draw[1]!=0xe24dd004u||
       invalidate[0]!=0xe59f2018u||invalidate[1]!=0xe59010c0u){
        log_event("world_spirit_draw_refused",draw[0],draw[1],invalidate[0],0);
        return;
    }
    forge_hook_create((void *)draw,(void *)world_polygon_draw,(void **)&world_original_polygon_draw);
}
#endif

static void world_spirit_hud(void *hud)
{
#if !ML_WORLD_STYLE_ENHANCED
    extern void ml_gauge_glow(unsigned);
    ml_gauge_glow(0);
#endif
    world_original_spirit_hud(hud);
#if ML_WORLD_STYLE_ENHANCED
    world_spirit_glow=0;
    world_spirit_gui=(void *)(uptr)word(hud,0x24);
    world_spirit_polygon=world_original_polygon_draw&&world_spirit_gui?
        world_spirit_fill(hud,world_spirit_gui):0;
    if(!world_spirit_polygon)return;
#endif
    float remaining=world_regen>world_helm_regen?world_regen:world_helm_regen;
    if(remaining<=0)return;
    void *a=(void *)(uptr)world.actor;
    if(!local_guild(a)||byte(a,AREA)!=world.epoch||(int16_t)u16(a,HP)<=0)return;
    /* Sampled warm white peak and envelope in the World training recording. */
    float frame=world_regen_hud_frame;
    float strength=frame<20?0:frame<25?(frame-20)*0.14f:
        frame<35?0.7f+(frame-25)*0.03f:frame<55?(55-frame)*0.05f:0;
    unsigned gauge=word(a,0x2780);
#if ML_WORLD_STYLE_ENHANCED
    if(strength>0&&gauge>0&&gauge<=100)world_spirit_glow=(unsigned)(strength*255);
#else
    if(strength>0&&gauge<=100)ml_gauge_glow((gauge<<8)|(unsigned)(strength*255));
#endif
}
static void set_real(void *a,u32 at,float x){*(float *)((uptr)a+at)=x;}
#if ML_WORLD_STYLE_ENHANCED
static struct {void *actor;unsigned epoch,rate_set;} world_iai_put_away;
static unsigned world_iai_put_away_active(void *a)
{
    return byte(a,AREA)==world_iai_put_away.epoch&&(int16_t)u16(a,HP)>0&&
        u16(a,STATE)==1&&u16(a,ACTION)==2;
}
static u32 world_iai_put_away_layer(void *a,u32 motion,u32 *flags,float *blend)
{
    if(world_iai_put_away.actor!=a||motion==0xffffu)return motion;
    if(motion!=5003u||!world_iai_put_away_active(a)){
        world_iai_put_away.actor=0;
        return motion;
    }
    void *resource=(void *)(uptr)word(a,0xf04+20);
    void *bank=resource?(void *)(uptr)word(resource,0x64):0;
    if(!bank||u16(bank,6)<=WORLD_RISE_SHEATHE_SLOT||
       !word(bank,8+WORLD_RISE_SHEATHE_SLOT*4)){
        world_iai_put_away.actor=0;
        return motion;
    }
    *flags|=0x81u;
    *blend=6;
    log_event("world_iai_put_away",(u32)(uptr)a,330,WORLD_RISE_SHEATHE_SLOT,0);
    return 5000u+WORLD_RISE_SHEATHE_SLOT;
}
static unsigned world_iai_put_away_step(void *a,const MLObservation *b)
{
    if(world_iai_put_away.actor!=a)return 0;
    if(!world_iai_put_away_active(a)){
        world_iai_put_away.actor=0;
        return 0;
    }
    if(b->motion!=WORLD_RISE_SHEATHE_MOTION)return 0;
    /* Native binding can apply GU's equipment skill. The imported close
     * uses the fixed Sunbreak Lv3 rate on this action. */
    if(!world_iai_put_away.rate_set){
        world_iai_put_away.rate_set=1;
        log_event("world_iai_sheathe_rate",b->actor,(u32)(WORLD_RISE_QUICK_SHEATHE_3*1000),0,0);
    }
    /* Rise atk_300 lets directional movement recover from its own F66. */
    if(b->animation_frame<66||b->magnitude<50||(word(a,AIR)&0x400)){
        set_real(a,0x14b0,WORLD_RISE_QUICK_SHEATHE_3);
        set_real(a,0x50c,WORLD_RISE_QUICK_SHEATHE_3);
        return 0;
    }
    world_iai_put_away.actor=0;
    ++submitting;virtual_request(a,1,0,0);--submitting;
    return u16(a,ACTION)!=2||u16(a,STATE)!=1;
}
#endif
static void (*world_original_timers)(void *);
static void world_timers(void *a)
{
    unsigned keep_gauge=local_guild(a)&&(int16_t)u16(a,HP)>0;
    float decay=real(a,0x3328);
    /* Keep only the passive gauge countdown away from zero during this
     * native timer update. Its independent spirit/blade timers still tick. */
    if(keep_gauge)set_real(a,0x3328,6000.f);
    world_original_timers(a);
    if(keep_gauge)set_real(a,0x3328,decay);
}
static int world_hit=-1;
static unsigned world_attack_id,world_attack_actor,world_attack_owned,world_contact_seen;
static unsigned world_counter_seen;
#include "world_physics.inc"
typedef float (__attribute__((pcs("aapcs-vfp"))) *AttackScale)(void *);
static AttackScale world_original_attack_scale;
static float __attribute__((pcs("aapcs-vfp"))) world_attack_scale(void *collider)
{
    float scale=world_original_attack_scale(collider);
    if(world.move==W_FORESIGHT&&world_attack_owned&&world.foresight_gauge&&
       (world.counter_success||world_counter_seen)&&
       (uptr)collider==(uptr)world_attack_actor+0x3020&&u16(collider,0x34)==world_attack_id)
        scale*=1.3f; /* Source wp03_param offset1317, native physical scale. */
    return scale;
}
static u32 (*world_original_damage)(void *);
static u32 (*world_original_hp)(void *,int,void *,u32);
static float world_armor;
static unsigned world_damage_depth;
#if ML_WORLD_STYLE_ENHANCED
static unsigned world_rise_damage_rate,world_impact_armor_depth;
enum { REDIRECTION_WAIT=1,REDIRECTION_BACK };
static struct {
    void *actor;
    unsigned epoch,state,monster_cursor,evade_bind;
} world_redirection;
static unsigned world_redirection_start(void *a)
{
    return world_redirection.actor==a&&world_redirection.epoch==byte(a,AREA)&&
        world.move==W_SCROLL_SWAP&&w_swap_is_start(world.source)&&world_bound&&
        u16(a,STATE)==16&&u16(a,ACTION)==w_action(W_SCROLL_SWAP)&&u16(a,MOTION)==0x500+world.slot;
}
static unsigned world_redirection_window(float frame)
{
    /* The contact is polled on the rendered animation clock. Frame zero
     * establishes the pose, and contact may land anywhere in the last
     * active simulation frame, including its fractional animation time. */
    return frame>=0&&frame<WORLD_REDIRECTION_FRAMES+1;
}
static unsigned world_redirection_tick(void *a)
{
    if(!world_redirection.state)return 0;
    if(world_redirection.actor!=a||world_redirection.epoch!=byte(a,AREA)||(int16_t)u16(a,HP)<=0){
        world_redirection.state=0;
        return 0;
    }
    unsigned start=world_redirection_start(a);
    if(world_redirection.state==REDIRECTION_BACK&&start)return 1;
    if(world_redirection.state==REDIRECTION_WAIT&&start&&world_redirection_window(real(a,FRAME)))return 0;
    if(world_redirection.state==REDIRECTION_WAIT)world_scroll_finish_voice(a,0);
    world_redirection.state=0;
    return 0;
}
static unsigned world_sacred_release_rate(void)
{
    if(world.move!=W_SACRED)return 0;
    if(world.source==W_SACRED_RELEASE)return 30;
    return world.source==W_SACRED_FINISH||world.source==W_SACRED_FINAL?50:0;
}
#endif
static unsigned world_super_depth;
static u32 (*world_original_flinch_resist)(void *);
static u32 world_flinch_resist(void *a)
{
    /* GU 2ee508 asks this predicate only for its native light reactions.
     * Retain its subsequent KO, status and heavy-reaction decisions. */
    if(world_super_depth && a==(void *)(uptr)world.actor)return 1;
    return world_original_flinch_resist(a);
}
#if ML_WORLD_PRESENTATION
static void world_audio_epv(void *,unsigned,const float *);
static void world_audio_blade(void *,const float *);
static void world_audio_tail(void *,float,const float *);
#endif
#if ML_WORLD_HELM_TRACE
#include "world_helm_trace.inc"
#endif
#include "world_detector.inc"
static u32 world_hp(void *a,int damage,void *result,u32 flags)
{
    int original=damage;unsigned before=u16(a,HP);
    /* Native2F0C9C receives a signed HP delta: its callers pass -damage.
     * Keep healing untouched and retain at least one point of real damage. */
    if(world_damage_depth&&a==(void *)(uptr)world.actor&&damage<0){
#if ML_WORLD_STYLE_ENHANCED
        if(world_rise_damage_rate){
            damage=damage*(100-(int)world_rise_damage_rate)/100;
            if(!damage)damage=-1;
        }else
#endif
        damage=damage<-1?damage/2:-1;
    }
    u32 value=world_original_hp(a,damage,result,flags);
    if(a==(void *)(uptr)world.actor&&original<0)
        log_event("world_hp_hit",(u32)(uptr)a,(u32)original,(u32)damage,(before<<16)|u16(a,HP));
    return value;
}
static u32 world_damage(void *a)
{
    if(!local_guild(a)||world.actor!=(u32)(uptr)a||world.epoch!=byte(a,AREA)||
       (int16_t)u16(a,HP)<=0)return world_original_damage(a);
    unsigned packet=byte(a,0x31e0),type=byte(a,0x3216);
    unsigned eligible=packet&&(int16_t)u16(a,0x321c)>=0&&world_counter_type(type);
    if(packet&&world.move)log_event("world_incoming",(u32)(uptr)a,world.source,(u32)real(a,FRAME),type|(eligible<<16));
    unsigned super=0,rise_rate=0,impact_armor=0;
#if ML_WORLD_STYLE_ENHANCED
    unsigned redirection_start=packet&&world_redirection.state&&world_redirection_start(a);
    unsigned redirection_contact=redirection_start&&world_redirection.monster_cursor==byte(a,0x31e8);
    if(redirection_start&&world_redirection.state==REDIRECTION_WAIT&&
       !world_redirection_window(real(a,FRAME))){
        /* A hit just outside the window can leave the swap before its next
         * action tick. Resolve the ordinary voice before native reactions. */
        world_scroll_finish_voice(a,0);
        world_redirection.state=0;
    }
    if(packet&&world_redirection.actor==a)world_redirection.monster_cursor=~0u;
#endif
    if(eligible&&world.move&&world_bound&&u16(a,STATE)==16&&
       u16(a,ACTION)==w_action(world.move)&&u16(a,MOTION)==0x500+world.slot){
        float f=real(a,FRAME);const WEvent *e=w_event(world.source,f);
        /* Original PlMotionCommon::mFlag bit25 feeds player+8948 bit22.
         * Read the animation key at contact so recovery loses armor on time. */
        super=world.move!=W_GROUND&&e&&(e->common&0x02000000u);
        unsigned iai=(world.move==W_SMALL||world.move==W_BIG)&&e&&(e->common&0x04000000u);
        unsigned foresight=world.move==W_FORESIGHT&&world.foresight_gauge&&f>=0&&f<45;
        if(iai||foresight){
            *(unsigned char *)((uptr)a+0x31e0)=0;
        }
#if ML_WORLD_STYLE_ENHANCED
        if(redirection_contact&&world_redirection_window(f)){
            *(unsigned char *)((uptr)a+0x31e0)=0;
            if(world_redirection.state==REDIRECTION_WAIT){
                world_redirection.state=REDIRECTION_BACK;
                world_art_redirection(a);
                world_scroll_finish_voice(a,1);
                ((void (*)(void *,u32,uptr,u32))(main_base+0x282624))(a,9,(uptr)a+0x2550,1);
                log_event("world_scroll_redirection",(u32)(uptr)a,world.source,(u32)(f*1000),type);
            }
            return world_original_damage(a);
        }
        if(world.move==W_SCROLL_SWAP&&w_swap_is_evade(world.source)&&f>=0&&f<WORLD_SWAP_EVADE_FRAMES){
            *(unsigned char *)((uptr)a+0x31e0)=0;
            log_event("world_swap_evade",(u32)(uptr)a,world.source,(u32)(f*1000),type);
            return world_original_damage(a);
        }
        /* MOT125: HyperArmorSetTimer and DamageReduce both run from F0
         * for 20 frames. Keep the native stun and ailment buildup. */
        if(world.move==W_DRAW_DOUBLE&&f>=0&&f<20){
            impact_armor=super=1;
            rise_rate=70;
        }
        if(world.move==W_SACRED){
            if(w_sacred_is_step(world.source)&&f>=0&&
               f<WORLD_SACRED_STEP_EVADE*WORLD_SACRED_STEP_SPEED){
                log_event("world_sacred_evade",(u32)(uptr)a,world.source,(u32)(f*1000),type);
                *(unsigned char *)((uptr)a+0x31e0)=0;
                return world_original_damage(a);
            }
            if(world_sacred_counter_open(a)){
                world_counter_accept(a,type);
                *(unsigned char *)((uptr)a+0x31e0)=0;
                return world_original_damage(a);
            }
            rise_rate=world_sacred_release_rate();
            super=!!rise_rate;
        }
#endif
    }
#if ML_WORLD_STYLE_ENHANCED
    if(eligible&&world_helm_airborne(a)){
        /* Use the native damage packet, but keep the airborne attack on hit. */
        impact_armor=super=1;
        log_event("world_helm_armor", (u32)(uptr)a,world.source,
                  (u32)(real(a,FRAME)*1000),type);
    }
#endif
    unsigned armored=eligible&&(world_armor>0||rise_rate);
    /* Native collision37694c adds attack+56 to the pending signed halfword
     *3226. Damage2f38f8 feeds it to2f42d0 (KO accumulator2898, threshold50).
     * World PLP Hyper_Armor_Stun_Damage_Rate is0. Suppress only this packet;
     * do not clear existing KO buildup, its decay clock, or other statuses. */
    unsigned incoming_stun=u16(a,0x3226),stun_before=word(a,0x2898);
    if((armored||super)&&(!impact_armor||world_armor>0))*(uint16_t *)((uptr)a+0x3226)=0;
    if(super)log_event("world_super_hit",(u32)(uptr)a,world.source,(u32)real(a,FRAME),type);
    world_super_depth+=super;
    world_damage_depth+=armored;
#if ML_WORLD_STYLE_ENHANCED
    unsigned previous_rise_rate=world_rise_damage_rate;
    if(rise_rate)world_rise_damage_rate=rise_rate;
    world_impact_armor_depth+=impact_armor;
#endif
    u32 result=world_original_damage(a);
#if ML_WORLD_STYLE_ENHANCED
    world_impact_armor_depth-=impact_armor;
    world_rise_damage_rate=previous_rise_rate;
#endif
    world_damage_depth-=armored;
    world_super_depth-=super;
    if(eligible&&incoming_stun)
        log_event("world_stun",(u32)(uptr)a,incoming_stun|(armored<<16)|(super<<17),stun_before,word(a,0x2898));
    return result;
}
static void world_close_hit(void *a)
{
    if(world_attack_owned&&world_attack_actor==(u32)(uptr)a&&u16(a,0x3054)==world_attack_id)
        *(unsigned char *)((uptr)a+0x3025)=0;
    world_attack_owned=0;world_hit=-1;world_contact_seen=0;
}
static unsigned world_contact(void *a)
{
    if(!world_attack_owned||world_attack_actor!=(u32)(uptr)a||u16(a,0x3054)!=world_attack_id||
       byte(a,0x30d4)!=1||!word(a,0x30cc))return 0;
    unsigned target=word(a,0x30d0);
    void *manager=(void *)(uptr)*(u32 *)(main_base+0x1851fe0);
    if(!target||!manager)return 0;
    /* Validate ownership through the live registry before following a pointer
     * retained by last frame's collision result. */
    for(unsigned i=0;i<10;++i)if(word(manager,0x1c+4*i)==target)
        return word((void *)(uptr)target,0x1428)!=0&&byte((void *)(uptr)target,AREA)==byte(a,AREA);
    return 0;
}
#if ML_WORLD_PRESENTATION
static void world_helm_impact(void *,const float *);
static void world_sfx_emit(void *,const float *,unsigned);
#if ML_WORLD_STYLE_ENHANCED
static void world_iai_hit_audio(void *,const float *);
#endif
#endif
#include "world_follow.inc"
#include "world_camera.inc"
#if ML_WORLD_STYLE_ENHANCED
static float world_sacred_pause;
static unsigned world_sacred_pause_sample,world_sacred_pause_started;
static void world_sacred_counter_feedback(void *a)
{
    world_sacred_pause=WORLD_SACRED_COUNTER_PAUSE;
    world_sacred_pause_sample=sample_sequence;
    world_sacred_pause_started=0;
    set_real(a,0x50c,0);set_real(a,0x14b0,0);
    world_sacred_camera_begin(a);
    log_event("world_sacred_pause",(u32)(uptr)a,(u32)(real(a,FRAME)*1000),
              sample_sequence,WORLD_SACRED_COUNTER_PAUSE);
}
#endif
#include "world_audio.inc"
#if ML_WORLD_PRESENTATION
#include "world_simple_fx.inc"
#else
#include "world_effects.inc"
#endif
static unsigned world_ready(void *a)
{
    void *r=(void *)(uptr)word(a,0xf04+20);
    void *bank=r?(void *)(uptr)word(r,0x64):0;
    void *h=(void *)(uptr)word(a,0x3198),*s=(void *)(uptr)word(a,0x319c);
    void *hdp=h?(void *)(uptr)word(h,0x64):0,*hts=s?(void *)(uptr)word(s,0x64):0;
    if(!bank||word(bank,0)!=0x00544d4c||u16(bank,6)<=246||!word(bank,8+246*4))return 0;
#if ML_WORLD_STYLE_ENHANCED
    if(u16(bank,6)<=WORLD_SACRED_STEP_LAST_SLOT)return 0;
    for(unsigned slot=WORLD_SACRED_FIRST_SLOT;slot<=WORLD_DRAW_DOUBLE_SLOT;++slot)
        if(!word(bank,8+4*slot))return 0;
    for(unsigned slot=WORLD_SACRED_STEP_FIRST_SLOT;slot<=WORLD_SACRED_STEP_LAST_SLOT;++slot)
        if(!word(bank,8+4*slot))return 0;
    for(unsigned source=W_SACRED_UPPER_FROM_RELEASE;source<=W_SACRED_SPIRIT_TWO_FROM_AUTO;++source)
        if(!word(bank,8+4*w_clip(source)->slot))return 0;
#endif
    return
        hdp&&word(hdp,0)==0x00504448&&word(hdp,8)>=WORLD_HIT_COUNT&&
        hts&&word(hts,0)==0x00535448&&word(hts,8)>=WORLD_SHAPE_COUNT;
}
static const float world_back_roll_rate=1.6f;
static struct { void *actor; unsigned epoch, facing, sample; } world_back_roll_pending;
static void *world_back_roll_actor;
static unsigned world_back_roll_epoch,world_back_roll_action;

static void world_back_roll_arm(void *a,unsigned facing)
{
    world_back_roll_pending.actor=a;
    world_back_roll_pending.epoch=byte(a,AREA);
    world_back_roll_pending.facing=facing;
    world_back_roll_pending.sample=sample_sequence;
}
static unsigned world_back_roll_bind(void *a,unsigned motion)
{
    unsigned action=u16(a,ACTION);
    if(world_back_roll_pending.actor!=a||u16(a,STATE)!=1||
       !((action==6&&motion==28)||(action==13&&motion==5013)||(action==14&&motion==5012)))
        return 0;
    world_back_roll_pending.actor=0;
    if(world_back_roll_pending.epoch!=byte(a,AREA)||sample_sequence-world_back_roll_pending.sample>2)
        return 0;
    void *resource=(void *)(uptr)word(a,0xf04+20);
    void *bank=resource?(void *)(uptr)word(resource,0x64):0;
    if(!bank||u16(bank,6)<=WORLD_BACK_ROLL_SLOT||!word(bank,8+WORLD_BACK_ROLL_SLOT*4))
        return 0;
    unsigned facing=world_back_roll_pending.facing;
    put(a,HEADING,facing);
    put(a,TARGET,facing);
    world_back_roll_actor=a;
    world_back_roll_epoch=byte(a,AREA);
    world_back_roll_action=action;
    set_real(a,0x14b0,world_back_roll_rate);
    log_event("world_attack_roll",(u32)(uptr)a,facing,motion,WORLD_BACK_ROLL_SLOT);
    return 5000+WORLD_BACK_ROLL_SLOT;
}
static void world_back_roll_end(void *a)
{
    if(world_back_roll_actor!=a)return;
    world_back_roll_actor=0;
    set_real(a,0x14b0,1);
    set_real(a,0x50c,1);
}

static void world_pay(void *a,WDecision d)
{
    if(d.rank_delta)((void (*)(void *,int))(main_base+0x119ed98))(a,d.rank_delta);
    /* A clear spends the gauge and its ordinary full-gauge timer together. */
    if(d.gauge_clear){put(a,0x2780,0);set_real(a,0x3334,0);}
    if(d.gauge_delta){int next=(int)word(a,0x2780)+d.gauge_delta;put(a,0x2780,next<0?0:next>100?100:(unsigned)next);}
    if(d.gauge_fill)((void (*)(void *,int,int))(main_base+0x2a309c))(a,100,-1);
    if(d.regen_seconds)world_regen=(float)d.regen_seconds;
}
static void world_cleanup(void *a)
{
    world_close_hit(a);world_counter_seen=0;world_detector_clear();
#if ML_WORLD_STYLE_ENHANCED
    world_sacred_pause=0;
#endif
    if(world_bound&&world_bound_actor==(u32)(uptr)a){
        set_real(a,0x50c,1);set_real(a,0x14b0,1);
        for(unsigned i=0;i<4;++i)put(a,0x1100+4*i,0);
    }
    world_bound=0;
}
static float world_motion_speed(float frame,const WEvent *e)
{
    float speed=w_float(world.source,W_FLOAT_SPEED,frame);
    if(ML_WORLD_STYLE_ENHANCED&&world.move==W_THRUST)return speed*1.4f;
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SACRED&&w_sacred_is_step(world.source))
        return WORLD_SACRED_STEP_SPEED;
    if(world.move==W_SACRED&&world.source==W_SACRED_MANUAL&&world_sacred_pause>0)
        return 0;
    if(world.move==W_SHEATHE||world.move==W_SHEATHE_END||
       (world.move==W_SACRED&&(world.source==W_SACRED_CLOSE||world.source==W_SACRED_CHARGE)))
        return speed*WORLD_RISE_QUICK_SHEATHE_3;
#endif
    /* Default to World's Quick Sheathe 3 during its flagged start phase:
     * 1 + (1.4 - 1) * wp03_param8b0(0.4). Do not stack GU's skill again. */
    if(world.move==W_SHEATHE&&e&&(e->common2&0x80000u))speed*=1.16f;
    return speed;
}
static void world_hit_tick(void *a,const WEvent *e)
{
    unsigned helm=e->hit==82&&(world.move==W_DOWN||world.move==W_LAND);
    /* Refresh a used ID to bypass GU's once-per-swing ledger. The target
     * query still enforces the source COL82 cooldown of 1.5 simulation frames. */
#if ML_WORLD_STYLE_ENHANCED
    /* Recomp's short steps can leave a fresh collider in its native start
     * delay. Keep its ID live until the collision pass actually dispatches it. */
    if(world_hit==e->hit&&(!helm||!world_helm_id_used))return;
    if(helm)world_helm_id_used=0;
#else
    if(world_hit==e->hit&&(!helm||world_helm_hit_sample==sample_sequence))return;
    if(helm)world_helm_hit_sample=sample_sequence;
#endif
    world_close_hit(a);world_hit=e->hit;
    if(e->hit<0||(helm&&world_helm_count>=7))return;
    const WHit *hit=0;
    for(unsigned i=0;i<sizeof(world_hits)/sizeof(*world_hits);++i)
        if(world_hits[i].source==(unsigned)e->hit){hit=world_hits+i;break;}
    if(!hit)return;
    ((void (*)(void *,u32,u32,u32))(main_base+0x2b7240))(a,0,hit->hit,0);
    world_attack_id=u16(a,0x3054);world_attack_actor=(u32)(uptr)a;world_attack_owned=1;
    put(a,0x30a8,hit->shape);
#if ML_WORLD_STYLE_ENHANCED
    /* Sunbreak IgnoreKijinLv on 170/171/172. GU's attack initializer
     * scales the first MV field by the remaining Spirit colour at 4b7a2c.
     * The second field still holds the raw value from the same HDP row. */
    if(world.move==W_SACRED&&e->hit>=W_SACRED_UNCHARGED_HIT)
        *(uint16_t *)((uptr)a+0x3058)=u16(a,0x30bc);
#endif
#if ML_WORLD_PRESENTATION
    if(world.move==W_BIG&&(!ML_WORLD_STYLE_ENHANCED||world.counter_success||world_counter_seen))
        *(uint16_t *)((uptr)a+0x3072)=0;
#endif
    set_real(a,0x307c,0);set_real(a,0x3080,10000);
    if(world.move==W_THRUST||world.move==W_DOWN||world.move==W_LAND)
        put(a,0x3050,word(a,0x3050)|0x08000000u);
    log_event("world_hit_open",(u32)(uptr)a,e->hit,hit->hit,(u32)real(a,FRAME));
#if ML_WORLD_HELM_TRACE
    if(helm){
        log_event("helm_trace_open",world_attack_id,u16(a,MOTION),(u32)(real(a,FRAME)*1000),sample_sequence);
        log_event("helm_trace_attack",world_attack_id,word(a,0x3024),word(a,0x3050),word(a,0x30a8));
    }
#endif
}
#if ML_WORLD_STYLE_ENHANCED
static void world_sacred_hit_tick(void *a)
{
    /* RCOL 66-71 uses the local clock of each attack motion. */
    float frame=real(a,FRAME);
    int hit=-1;
    switch(world.source){
    case W_SACRED_AUTO:
        if(frame>=4&&frame<18)hit=W_SACRED_AUTO_HIT;
        break;
    case W_SACRED_MANUAL:
        if(frame>=6&&frame<20)hit=W_SACRED_MANUAL_HIT;
        break;
    case W_SACRED_RELEASE:
        if(frame>=6&&frame<20)hit=world.sacred_charge?W_SACRED_FIRST_HIT:W_SACRED_UNCHARGED_HIT;
        break;
    case W_SACRED_FINISH:
    case W_SACRED_FINAL:
        if(frame>=24&&frame<35)hit=W_SACRED_SECOND_HIT;
        else if(world.source==W_SACRED_FINAL&&frame>=52&&frame<62)hit=W_SACRED_THIRD_HIT;
        break;
    }
    if(hit>=0&&hit!=world_hit)
        log_event("world_sacred_hit_frame",(u32)(uptr)a,world.source,hit,(u32)(frame*1000));
    world_hit_tick(a,&(WEvent){.hit=hit});
}
static void world_draw_double_hit_tick(void *a)
{
    float frame=real(a,FRAME);
    /* MOT125's RCOL requests 31 and 32 each stay active for ten frames. */
    int hit=frame>=28&&frame<38?W_DRAW_DOUBLE_FIRST_HIT:
        frame>=48&&frame<58?W_DRAW_DOUBLE_SECOND_HIT:-1;
    world_hit_tick(a,&(WEvent){.hit=hit});
}
static void world_dividing_hit_tick(void *a)
{
    unsigned offset=w_dividing_recovery_offset(u16(a,MOTION));
    if(!offset||u16(a,STATE)!=16||u16(a,ACTION)!=WORLD_DIVIDING_ACTION||(int16_t)u16(a,HP)<=0){
        if(world_hit==W_DIVIDING_HIT)world_close_hit(a);
        return;
    }
    if(!world_ready(a))return;
    /* 315/316 join MOT111 at F22. The native action starts its attack
     * during the windup, so use RCOL 28 on the imported blade path. */
    float frame=real(a,FRAME)-offset;
    if(frame<23||frame>=35){
        if(world_hit==W_DIVIDING_HIT)world_close_hit(a);
        *(unsigned char *)((uptr)a+0x3025)=0;
        return;
    }
    if(world_hit==W_DIVIDING_HIT&&u16(a,0x3054)!=world_attack_id)world_close_hit(a);
    world_hit_tick(a,&(WEvent){.hit=W_DIVIDING_HIT});
}
#endif
static void world_commit(void *a,WDecision d)
{
    unsigned owned_abort=d.kind==W_ABORT && world_bound && world_bound_actor==(u32)(uptr)a &&
        u16(a,STATE)==16 && u16(a,ACTION)==world_bound_action;
    unsigned gauge_before=word(a,0x2780);
    world_pay(a,d);
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SACRED&&(d.rank_delta||d.gauge_delta)){
        log_event("world_sacred_meter",(u32)(uptr)a,world.source,world.sacred_charge,
            (((unsigned (*)(void *))(main_base+0x119ed80))(a)<<16)|word(a,0x2780));
#if ML_WORLD_PRESENTATION
        if((world.source==W_SACRED_CHARGE||world.source==W_SACRED_CHARGE_LOOP||
            w_sacred_is_step(world.source))&&d.rank_delta<0){
            world_rise_charge_flash(a,world.sacred_charge,world.sacred_frame);
            world_sacred_charge_audio(a,world.sacred_charge);
        }
#endif
    }
#endif
#if ML_WORLD_INPUT_VM
    if(d.kind==W_ENTER && d.move==W_GROUND && world.ground_node==1)
        log_event("world_spirit_charge",(u32)(uptr)a,gauge_before,word(a,0x2780),world.spirit_paid);
#endif
    if(d.kind==W_KEEP)return;
    world_idle_actor=0;
    if(d.kind==W_IDLE && world_bound && world_bound_actor==(u32)(uptr)a){
        world_idle_actor=a;world_idle_motion=u16(a,MOTION);world_idle_epoch=byte(a,AREA);
    }
    unsigned loop=d.kind==W_NATIVE&&
        ((d.native_action==25&&(u16(a,MOTION)==0x569||u16(a,MOTION)==0x570))||(d.native_action==4&&u16(a,MOTION)==0x56b));
    world_loop_actor=loop?(u32)(uptr)a:0;
    if(loop){world_loop_epoch=byte(a,AREA);world_loop_action=d.native_action;world_loop_facing=d.heading;}
    world_r_gate.active=0;
    if(d.kind!=W_ENTER||d.move<W_RISE||d.move>W_DOWN)world_physics_end(a);
    if(d.kind==W_ENTER){
#if ML_WORLD_PRESENTATION && WORLD_AUDIO_GROUND
        const float *point=(const float *)((uptr)a+0x40);
        if((d.move==W_FORESIGHT&&world.foresight_gauge)||
           (!ML_WORLD_STYLE_ENHANCED&&d.move==W_THRUST&&world.rank))
            world_audio_epv(a,25505,point);
        if(d.move==W_BIG && world.rank)world_audio_epv(a,25605,point);
        /* Enhanced plays this pair once at source170 F84, with the blade
         * stroke. Entering the jump must not replay the same transient. */
        if(!ML_WORLD_STYLE_ENHANCED&&d.move==W_RISE)world_audio_epv(a,25515,point);
        if(d.move==W_LAND){
            world_helm_landed=world_elapsed;
            if(world_helm_count)world_audio_tail(a,1,world_helm_sound_point);
        }
#endif
#if ML_WORLD_PRESENTATION
        if(d.move==W_BIG)world_iai_contact=0;
#endif
        if(d.move==W_RISE){
            world_helm_tier=world.rank;
            world_helm_count=world_helm_emitted=0;
#if ML_WORLD_STYLE_ENHANCED
            world_helm_id_used=0;
#else
            world_helm_hit_sample=0;
#endif
            for(unsigned i=0;i<7;++i){world_follow[i].live=0;world_follow[i].remaining=0;}
            for(unsigned i=0;i<10;++i)world_primary_cooldown[i].target=0;
            world_rise_dx=real(a,0x3040)-real(a,0x40);
            world_rise_dz=real(a,0x3048)-real(a,0x48);
        }
        if(d.move==W_BIG){world_follow[7]=(WFollow){0};world_camera_begin(a);}
    }
    world_cleanup(a);ml_reset(&controller);
    ++submitting;
    if(d.kind==W_ENTER||d.kind==W_MOTION){
        log_event("world_source_transition",(u32)(uptr)a,w_source(u16(a,MOTION)),d.source,(u32)(real(a,FRAME)*1000));
        world_entry_blend=d.motion_contract?d.blend:world_iai_blend(d.source,w_source(u16(a,MOTION)),real(a,FRAME));
        world_entry_start=d.motion_contract?d.start:0;world_entry_speed=d.motion_contract?d.speed:1;
        put(a,HEADING,d.heading);put(a,TARGET,d.heading);
#if ML_WORLD_STYLE_ENHANCED
        if(d.kind==W_ENTER&&d.move==W_DRAW_DOUBLE&&!(byte(a,DRAWN)&1))
            ((void (*)(void *,unsigned))(main_base+0x2a2560))(a,1);
#endif
        if(d.kind==W_ENTER)virtual_request(a,16,w_action(d.move),0);
        log_event("world_enter",(u32)(uptr)a,d.move,d.source,d.slot);
    }else if(d.kind==W_NATIVE){
        log_event("world_native_follow",(u32)(uptr)a,d.native_action,u16(a,MOTION),(u32)real(a,FRAME));
        unsigned flags=d.native_action>=16?0x8000:0;
        /* Adept's native plcmd 067a submits action 67 with ActParam zero. */
        if(d.native_action==WORLD_RECKONING_ACTION)flags=0;
#if ML_WORLD_STYLE_ENHANCED
        if(d.native_action==WORLD_DIVIDING_REQUEST){
            flags=0;
            world_dividing.actor=a;
            world_dividing.slot=d.dividing_step?WORLD_DIVIDING_STEP_SLOT:WORLD_DIVIDING_STILL_SLOT;
        }
        if(d.native_action==26&&w_spirit_two(u16(a,STATE),u16(a,ACTION),u16(a,MOTION)))flags=0x1000;
#endif
        if((d.native_action==16||d.native_action==17)&&(u16(a,MOTION)==0x569||u16(a,MOTION)==0x56b)){
            /* Preserve the observed native solo-R request's turn flags.
             *2ab670 consumes1000/8000 differently when adjusting heading. */
            flags=0x1000;
            log_event("world_chord_solo",(u32)(uptr)a,d.native_action,flags,0);
        }
        put(a,HEADING,d.heading);put(a,TARGET,d.heading);
        unsigned state=16;
#if ML_WORLD_STYLE_ENHANCED
        if(d.native_state)state=d.native_state;
#endif
        virtual_request(a,state,d.native_action,flags);
        world_loop_heading(a);
    }else if(d.kind==W_NATIVE_R){
        unsigned current=u16(a,ACTION),previous=u16(a,0x250c),gauge=word(a,0x2780),target=0;
        /* Native reference: I=16/17 powered/unpowered. SpiritStab22
         * resumes II24; upper25 from II18/19/23/24 resumes III27. Native
         * II costs15 and III costs20; selected native handlers own spending. */
        if(current==22)target=gauge>=15?24:0;
        else if(current==25&&(previous==18||previous==19||previous==23||previous==24))target=gauge>=20?27:0;
        else target=gauge>=15?16:17;
        log_event("world_chord_solo",(u32)(uptr)a,target,0x1000,gauge);
        if(target)virtual_request(a,16,target,0x1000);
    }else if(d.kind==W_ROLL){
        if(d.slot==WORLD_BACK_ROLL_SLOT)world_back_roll_arm(a,d.heading);
        put(a,HEADING,d.heading);put(a,TARGET,d.heading);
        virtual_request(a,1,d.native_action?d.native_action:6,12);
    }else if(d.kind==W_PUT_AWAY){
        /* Native state owns the weapon flag, sockets and end transition. */
#if ML_WORLD_STYLE_ENHANCED
        if(d.move!=W_SCROLL_SWAP){
            unsigned reckoning=u16(a,ACTION)==WORLD_RECKONING_ACTION;
            world_iai_put_away.actor=a;
            world_iai_put_away.epoch=byte(a,AREA);
            world_iai_put_away.rate_set=0;
            if(reckoning)log_event("world_reckoning_sheathe",(u32)(uptr)a,u16(a,MOTION),(u32)real(a,FRAME),0);
        }
#endif
        virtual_request(a,1,2,0);
    }
    else if(d.kind==W_IDLE)((void (*)(void *,u32,u32,u32,u32,u32,u32))(main_base+0x2b6e94))(a,0,0,0,0,0,0);
    else if(owned_abort)virtual_request(a,1,0,0);
    --submitting;
}
static unsigned world_request(void *a,unsigned state,unsigned action,unsigned flags)
{
    MLObservation raw=observe(a,0);w_keys_tick(&world.keys,&raw);
    if(world.actor!=(u32)(uptr)a||world.epoch!=byte(a,AREA)||(int16_t)u16(a,HP)<=0)return 0;
    if(world_floor_depth&&world_air_owner(a)&&state==64&&action==33)return 1;
    /* GU has already queried the floor at the new X/Z. Let the bound
     * ground moves use the same step-down reach. */
    if(world_floor_depth&&world_step_down_move()&&
       world_bound&&world_bound_actor==(u32)(uptr)a&&
       u16(a,STATE)==16&&u16(a,ACTION)==w_action(world.move)&&u16(a,MOTION)==0x500+world.slot&&
       state==4&&action==1){
        float floor=real(a,0x10f0),drop=real(a,0x44)-floor;
        if(drop>0&&drop<=120){
            set_real(a,0x44,floor);set_real(a,0x1014,0);
            *(unsigned char *)((uptr)a+0x2505)=0;
            log_event("world_step_down",(u32)(uptr)a,(u32)(drop*100),action,(u32)real(a,FRAME));return 1;
        }
    }
    if((int16_t)u16(a,HP)>0&&(state==4||state==8||state==64)){
#if ML_WORLD_STYLE_ENHANCED
        if(world_impact_armor_depth){
            /* Native damage consumes these thresholds when picking KO,
             * sleep, paralysis and other status reactions. Keep them live. */
            if(word(a,0x2898)<50&&!word(a,0x28a4)&&!word(a,0x28ac)&&
               !word(a,0x2940)&&!word(a,0x2924))return 1;
        }else if(world_damage_depth&&world_rise_damage_rate)return 1;
#endif
        if(world_damage_depth&&world_armor>0)return 1;
    }
#if ML_WORLD_INPUT_VM
    unsigned attack=state==16&&w_guild_attack(action);
    /* Native stick+B uses side rolls 13/14 before the combo VM runs. */
    unsigned roll=state==1&&(action==6||action==13||action==14);
#if ML_WORLD_STYLE_ENHANCED
    unsigned spirit_two=!world.move&&!(word(a,AIR)&0x400)&&
        w_spirit_two(u16(a,STATE),u16(a,ACTION),u16(a,MOTION));
    if(spirit_two&&state==16&&action==26&&world_ready(a))return 1;
    if(!world.move&&state==1&&action==2&&(held&ML_Y)&&
       (spirit_two||world.spirit_y_held)&&world_ready(a)){
        world.spirit_y_held=1;
        return 1;
    }
#endif
    if(ML_WORLD_STYLE_ENHANCED&&state==1&&action==2&&held==ML_Y&&u16(a,STATE)==16&&
       (world.move==W_FORESIGHT||(u16(a,ACTION)==WORLD_RECKONING_ACTION&&u16(a,MOTION)==WORLD_RECKONING_MOTION)))
        return 1;
    if(world.move){
        unsigned put_away=ML_WORLD_STYLE_ENHANCED&&(world.move==W_BIG||world.move==W_SCROLL_SWAP)&&state==1&&action==2;
        if((attack||roll||put_away||(state==1&&action==0)) &&
           u16(a,STATE)==16 && u16(a,ACTION)==w_action(world.move))return 1;
        world_physics_end(a);
        world_commit(a,w_leave(&world));world_cleanup(a);
        world.controls=(WControls){0};
        log_event("world_interrupt",(u32)(uptr)a,state,action,0);
        return 0;
    }
    if(world_r_gate.active&&(!attack||action!=world_r_gate.action))world_r_gate.active=0;
    if(!(attack||roll)||!(byte(a,DRAWN)&1)||
       (word(a,AIR)&0x400)||!world_ready(a))return 0;
    unsigned source=w_guild_source(u16(a,STATE),u16(a,ACTION),u16(a,MOTION));
    if(!source)return 0;
    /* GU can offer III before the pad update or replay it after release.
     * The command VM alone dispatches solo R from these ordinary attacks. */
    if(attack&&(action==16||action==17||action==18||action==19||action==26||action==27)&&
       w_guild_spirit_opener(u16(a,ACTION),u16(a,MOTION),u16(a,0x250c)))return 1;
    unsigned partner=held&(ML_X|ML_A|ML_B|ML_Y|ML_ZR);
    const WEvent *event=w_event(source,source==1?0:real(a,FRAME));
    /* GU can offer the draw-upper before the command VM sees this pad
     * sample. The same thrust's X edge owns the native combo upper. */
    if(attack&&action==7&&((source==105&&u16(a,ACTION)==4)||(source==112&&u16(a,ACTION)==22))&&event&&
       ((event->input[WI_X.word]>>WI_X.shift)&3)&&
       ((held&ML_X)||w_command_has(world.controls.commands.buffered,25)||
        w_command_has(world.controls.commands.executable,25)))return 1;
    /* GU may submit a buffered solo after both physical buttons were
     * released, but before the World partner pulse or execute window.
     * Reserve only a chord actually collected on this same primary motion. */
    const WControls *controls=&world.controls;
    if(world_r_gate.active&&world_r_gate.actor==(u32)(uptr)a&&
       world_r_gate.generation==bind_generation&&world_r_gate.motion==u16(a,MOTION)&&
       world_r_gate.owner_action==u16(a,ACTION))return 1;
    if(event&&world.input_motion==u16(a,MOTION)&&!(held&(ML_Y|ML_ZR))){
        static const unsigned ids[]={53,60,24};
        for(unsigned i=0;i<(source==1?1u:3u);++i){
            unsigned id=ids[i];
            WInput input=i==0?WI_THRUST:i==1?WI_FORESIGHT:WI_SHEATHE;
            if(!(i==1?w_foresight_stage(source,event):((event->input[input.word]>>input.shift)&3)))continue;
            if(world.gu_chord_wait==id||w_command_has(controls->commands.buffered,id)||
               w_command_has(controls->commands.executable,id))return 1;
        }
    }
    /* A late native solo can be submitted on the leading physical edge.
     * In an open chord window keep that exact GU packet until the leading
     * button's World confirmation, or until its overlapping chord wins. */
    if(attack&&(u16(a,STATE)==16||source==1)&&event&&world.input_motion==u16(a,MOTION)&&
       (held==ML_R||held==ML_X||held==ML_A)){
        unsigned button=held==ML_R?2:held==ML_A?1:0;
        WInput input=held==ML_A?WI_FORESIGHT:WI_THRUST;
        unsigned open=(held==ML_A?(w_foresight_stage(source,event)&2):((event->input[input.word]>>input.shift)&2))||
            (held==ML_R&&(((event->input[WI_SHEATHE.word]>>WI_SHEATHE.shift)|
                           w_foresight_stage(source,event))&2));
        const WButton *key=controls->buttons+button;
        /* Idle has the global execute bit, not per-command TIML bits. */
        if(source==1)open=held==ML_R||held==ML_X;
        if(open&&!key->held&&(key->waiting||!key->raw)){
            world_r_gate.active=1;world_r_gate.actor=(u32)(uptr)a;world_r_gate.epoch=byte(a,AREA);
            world_r_gate.motion=u16(a,MOTION);world_r_gate.generation=bind_generation;
            world_r_gate.action=action;world_r_gate.flags=flags;world_r_gate.button=button;
            world_r_gate.owner_action=u16(a,ACTION);world_r_gate.owner_state=u16(a,STATE);return 1;
        }
    }
    if(!(held&ML_R))return 0;
    if(source==1)return partner==ML_X;
    WInput input;
    if(partner==ML_X)input=WI_THRUST;
    else if(partner==ML_A)input=WI_FORESIGHT;
    else if(partner==ML_B)input=WI_SHEATHE;
    else return 0;
    return event && (partner==ML_A?w_foresight_stage(source,event):((event->input[input.word]>>input.shift)&3));
#else
    if(world.move){
        if((state==1&&action<=14)||state==2||state==16)return 1;
        world_commit(a,w_leave(&world));world_cleanup(a);
        log_event("world_interrupt",(u32)(uptr)a,state,action,0);
    }
    unsigned source=w_source(u16(a,MOTION));
    const WEvent *event=w_event(source,real(a,FRAME));
    if(!world.move&&u16(a,STATE)==16&&state==16&&action==16&&
       (source==105||source==107)&&held&ML_A&&!(held&(ML_X|ML_B))&&event&&
       ((event->input[WI_FORESIGHT.word]>>WI_FORESIGHT.shift)&3)&&world_ready(a)){
        /* A native buffered R is still a real command if its tap ended
         * before this request. A held A upgrades it to the World chord. */
        world.queued=W_FORESIGHT;world.queued_mask=ML_R|ML_A;world.queued_source=source;
        world.queued_word=WI_FORESIGHT.word;world.queued_shift=WI_FORESIGHT.shift;
        world.queued_heading=u16(a,HEADING);
        return 1;
    }
    /* GU can publish its buffered X request after the raw tap has ended.
     * Its native permission is authoritative for this ordinary GU motion.
     * Redirect draw-upper7 to combo-upper25, preserving the native timing
     * and current facing rather than inserting draw prep116 / a re-aim. */
    if(!world.move&&source==105&&u16(a,STATE)==16&&u16(a,ACTION)==4&&
       state==16&&action==7&&world_ready(a)&&!(word(a,AIR)&0x400)){
        if(held&ML_R)return 1;
        world.queued=0;world.consumed|=ML_X;
        log_event("world_loop_native",(u32)(uptr)a,action,25,(u32)(real(a,FRAME)*1000));
        world_commit(a,(WDecision){.kind=W_NATIVE,.native_action=25,.heading=u16(a,HEADING)});
        return 1;
    }
    if(!world.move&&u16(a,STATE)==16&&state==16&&action>=16&&action<154&&
       source>=101&&source<=110&&source!=104&&source!=106&&source!=108&&
       world_ready(a)&&!(word(a,AIR)&0x400)&&event&&
       ((event->input[WI_R.word]>>WI_R.shift)&3)&&
       (held==ML_R||(world.queued==0x300&&world.queued_source==source)))return 1;
    if(world_r_gate.active&&world_r_gate.actor==(u32)(uptr)a&&world_r_gate.epoch==byte(a,AREA)&&
       world_r_gate.motion==u16(a,MOTION)&&world_r_gate.generation==bind_generation&&
       state==16&&action==world_r_gate.action)return 1;
    if(!world.move&&u16(a,STATE)==16&&source&&event&&world_ready(a)&&
       !(word(a,AIR)&0x400)&&state==16&&action>=16&&action<154&&
       held==ML_R&&((event->input[WI_FORESIGHT.word]>>WI_FORESIGHT.shift)&3)&&
       (!(world.keys.ready&ML_R)||((event->input[WI_R.word]>>WI_R.shift)&3)!=3)){
        if(!world_r_gate.active){
            world_r_gate.active=1;world_r_gate.actor=(u32)(uptr)a;world_r_gate.epoch=byte(a,AREA);
            world_r_gate.motion=u16(a,MOTION);world_r_gate.generation=bind_generation;
            world_r_gate.action=action;world_r_gate.flags=flags;
            log_event("world_chord_wait",(u32)(uptr)a,action,u16(a,MOTION),(u32)real(a,FRAME));
        }
        return 1;
    }
    if(!world.move&&u16(a,STATE)==16&&state==16&&action<154&&
       !(held&(ML_R|ML_B|ML_Y))&&(held&(ML_X|ML_A))!=(ML_X|ML_A)&&
       ((source==105&&(held&ML_X))||(source==107&&(held&ML_A))))return 1;
    /* Native R can submit spirit-I before the common update when gauge>0.
     * Reserve the neutral R+X gesture at that request boundary as well. */
    if((held&(ML_R|ML_X))==(ML_R|ML_X)&&!(held&(ML_A|ML_B))&&
       (byte(a,DRAWN)&1)&&!(word(a,AIR)&0x400)&&world_ready(a)&&
       (u16(a,STATE)==1||u16(a,STATE)==2)&&u16(a,ACTION)<=5&&state==16)return 1;
    /* Reserve only a recognized source combo; native X+A fade stays native. */
    unsigned selection=(held&ML_R)&&((held&(ML_X|ML_A|ML_B))!=0);
    if(selection&&w_source(u16(a,MOTION))&&u16(a,STATE)==16&&
       ((state==16&&action<154)||(state==1&&(action==0||action==6))))return 1;
    return 0;
#endif
}
#if ML_WORLD_INPUT_VM
#if ML_WORLD_STYLE_ENHANCED
enum { GU_ART_SELECTION=0x2754, GU_ART_NO_SLOT=3, GU_ART_INPUT_FIRST=0x40 };
static struct { unsigned bind,actor,epoch,page,slot; } world_scroll_art;

static unsigned world_scroll_art_slot(void *a)
{
    /* Same logical inputs as GU predicate 19, including the combined third
     * art input. Use the actor's native mapping for controller and touch. */
    typedef u32 (*ReadInput)(void *,u32);
    ReadInput read=(ReadInput)(uptr)word((void *)(uptr)word(a,0),0x2e8);
    for(unsigned slot=0;slot<GU_ART_NO_SLOT;++slot){
        unsigned input=read(a,GU_ART_INPUT_FIRST+slot);
        if(slot==2?input==1:input!=0)return slot;
    }
    return GU_ART_NO_SLOT;
}
#endif

static unsigned world_try_hunter_art(void *a,const WObservation *o)
{
#if ML_WORLD_STYLE_ENHANCED
    const MLObservation *base=&o->base;
    unsigned replay=GU_ART_NO_SLOT;
    if(world.move!=W_SCROLL_SWAP||!world_bound||!o->alive||!o->grounded||!o->resources_ready||
       world_scroll_art.bind!=bind_generation||world_scroll_art.actor!=base->actor||
       world_scroll_art.epoch!=base->epoch||world_scroll_art.page!=o->blue_scroll)
        world_scroll_art.slot=GU_ART_NO_SLOT;
#endif
    if(!world_bound||!o->alive||!o->grounded||
       o->base.native_action!=w_action(world.move)||o->base.motion!=0x500+world.slot||
       !w_private(o->state,o->base.native_action)||word(a,0x24a8))return 0;

    unsigned recovery=0;
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SCROLL_SWAP){
        /* Match the existing attack follow-up windows. The back-evade slot
         * also serves manual dodges, so require the successful counter bind. */
        const unsigned source=world.source;
        unsigned open=source==W_SWAP_DRAWN?WORLD_SWAP_DRAWN_FOLLOW:
            source==W_SWAP_SHEATHED?WORLD_SWAP_SHEATHED_FOLLOW:0;
        if(source==W_SWAP_EVADE_BACK&&world_redirection.actor==a&&
           world_redirection.epoch==o->base.epoch&&world_redirection.evade_bind==bind_generation)
            open=WORLD_SWAP_EVADE_FOLLOW;
        if(!open||o->scroll_redirection||!o->resources_ready)return 0;
        const float frame=base->animation_frame;
        const unsigned evade=source==W_SWAP_DRAWN?WORLD_SWAP_DRAWN_EVADE:open;
        const unsigned fresh_b=world.sample!=base->sample_sequence&&
            !(world.previous_held&ML_B)&&(base->held&~world.consumed)==ML_B;
        /* The existing B buffer owns recovery as soon as an affordable
         * Dodge/Swap Evade has been requested inside its own window. */
        if(o->stamina>=WORLD_SWAP_EVADE_STAMINA&&
           (world.swap_follow==ML_B||(fresh_b&&frame>=evade-WORLD_SWAP_FOLLOW_BUFFER))){
            world_scroll_art.slot=GU_ART_NO_SLOT;
            return 0;
        }
        if(frame<open){
            if(frame>=open-WORLD_SWAP_FOLLOW_BUFFER){
                const unsigned slot=world_scroll_art_slot(a);
                if(slot<GU_ART_NO_SLOT){
                    world_scroll_art.bind=bind_generation;
                    world_scroll_art.actor=base->actor;
                    world_scroll_art.epoch=base->epoch;
                    world_scroll_art.page=o->blue_scroll;
                    world_scroll_art.slot=slot;
                }
            }
            return 0;
        }
        replay=world_scroll_art.slot;
        world_scroll_art.slot=GU_ART_NO_SLOT;
        recovery=1;
    }else
#endif
    {
        const WEvent *e=w_event(world.source,o->base.animation_frame);
        if(!e||e->hit>=0)return 0;
        unsigned roll=(e->input[WI_ROLL.word]>>WI_ROLL.shift)&3;
        unsigned spirit=(e->input[WI_R.word]>>WI_R.shift)&3;
        recovery=world.move==W_GROUND?roll==3:
            world.move==W_FORESIGHT?(roll||spirit==3):
            (world.move==W_THRUST||world.move==W_LAND||world.move==W_SMALL||world.move==W_BIG)&&roll;
    }
    if(!recovery)return 0;

    /* Supply the ordinary GU Hunter Art command to its own evaluator during
     * private recovery. 0x8010/0xf1, predicate 19, is the shared stock entry.
     * The evaluator resolves the equipped slot and handles its native costs. */
    u32 command[31]={0};
    command[25]=0x00f18010u;command[26]=0x00130000u;
    u32 row[]={0,1,(u32)(uptr)command,0,0,0};
    u32 entry=(u32)(uptr)row;
    u32 table[]={0,0,1,0,0,(u32)(uptr)&entry};
    unsigned char *latched=(unsigned char *)((uptr)a+0x24b0);
    unsigned saved=*latched,source=world.source;
#if ML_WORLD_STYLE_ENHANCED
    const unsigned selection=word(a,GU_ART_SELECTION);
    /* The native predicate rechecks this slot against the equipped art and
     * its live charge. The ordinary action path still owns the deduction. */
    if(replay<GU_ART_NO_SLOT)put(a,GU_ART_SELECTION,replay);
#endif
    *latched=0;put(a,0x24a8,(u32)(uptr)table);
    ((u32 (*)(void *))(main_base+0x2e9d54))(a);
    if(word(a,0x24a8)==(u32)(uptr)table){
        put(a,0x24a8,0);*latched=saved;
    }
    if(u16(a,STATE)==16&&u16(a,ACTION)==o->base.native_action){
#if ML_WORLD_STYLE_ENHANCED
        if(replay<GU_ART_NO_SLOT)put(a,GU_ART_SELECTION,selection);
#endif
        return 0;
    }
    log_event("world_hunter_art",o->base.actor,source,(u32)(o->base.animation_frame*1000),
        (u16(a,STATE)<<16)|u16(a,ACTION));
    return 1;
}
#endif
#if ML_WORLD_STYLE_ENHANCED
static void world_evade_spend(void *a,float cost)
{
    /* Native roll subtraction applies the hunter's stamina skills and buffs. */
    typedef void (__attribute__((pcs("aapcs-vfp"))) *Stamina)(void *,float);
    float before=real(a,0x13e0);
    ((Stamina)(main_base+0x2a5ce4))(a,-cost);
    log_event("world_evade_stamina",(u32)(uptr)a,world.source,
              (u32)(before*1000),(u32)(real(a,0x13e0)*1000));
}
#endif
static unsigned world_bind_pending(void *a,unsigned magnitude)
{
    if(!world.move||world_bound||u16(a,ACTION)!=w_action(world.move))return 0;
    ((void (*)(void *,u32,u32,u32))(main_base+0x282fd8))(a,0,0,0);
    *(unsigned char *)((uptr)a+5)=1;
    /* GU53a1dc adds two frames to positive blends and otherwise sets
     * internal10000 (root motion during interpolation). Flag80 avoids
     * that stock root mode; flag1 lets native280c1c advance the action
     * clock while poses blend (default GU freezes it until blend ends).
     * Keep the source duration, frame0 and unmodified event clock. */
    float speed=world_entry_speed;
    if(ML_WORLD_STYLE_ENHANCED&&(world.move==W_SHEATHE||world.move==W_SHEATHE_END||world.move==W_SACRED))
        speed=world_motion_speed(world_entry_start,w_event(world.source,world_entry_start));
    original_layer(a,0,5000+world.slot,world_entry_blend>0?0x81:0,
                   world_entry_blend>2?world_entry_blend-2:0,world_entry_start,speed);
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SACRED||world.move==W_SCROLL_SWAP){
        /* The original-layer call bypasses layer(), including its generation
         * update. A repeated step still starts a fresh clip and cue cursor. */
        if(bind_actor!=a){bind_actor=a;bind_generation=0;}
        ++bind_generation;
    }
#endif
    log_event("world_blend",(u32)(uptr)a,world.source,(u32)world_entry_blend,(u32)real(a,0x4f4));
    /* Stock common action1:2 uses vtable46c / 2a2560(a,0) to sheath.
     * Keep its packed flags intact while playing source cIaigiriWpOff312. */
    if(world.move==W_SHEATHE_END)
        ((void (*)(void *,unsigned))(main_base+0x2a2560))(a,0);
    world_physics_begin(a,world.move,magnitude);
    world_bound=1;world_bound_action=w_action(world.move);world_bound_actor=(u32)(uptr)a;
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SCROLL_SWAP&&u16(a,MOTION)==0x500+world.slot){
        if(world_scroll_apply(a,world.swap_page)){
            world_redirection.actor=a;
            world_redirection.epoch=byte(a,AREA);
            world_redirection.state=REDIRECTION_WAIT;
            world_redirection.monster_cursor=~0u;
        }
        world.swap_page=0;
        if(w_swap_is_evade(world.source)){
            /* The four Sunbreak evade nodes enter weapon-on status even
             * when reached from the sheathed swap. */
            unsigned was_sheathed=!(byte(a,DRAWN)&1);
#if ML_WORLD_PRESENTATION
            /* EPV9000 uses SetEffectSpecial(OldState=WeaponOff). */
            world_rise_evade_off_binding=was_sheathed?bind_generation:0;
#endif
            if(was_sheathed)
                ((void (*)(void *,unsigned))(main_base+0x2a2560))(a,1);
            if(world.source==W_SWAP_EVADE_BACK&&world_redirection.state==REDIRECTION_BACK){
                world_redirection.state=0;
                world_redirection.evade_bind=bind_generation;
            }else
                world_evade_spend(a,WORLD_SWAP_EVADE_STAMINA);
        }
    }else if(world.move==W_SACRED&&w_sacred_is_step(world.source)&&u16(a,MOTION)==0x500+world.slot)
        world_evade_spend(a,WORLD_SACRED_STEP_STAMINA);
#endif
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
    world_audio_begin(a);
#endif
#if ML_WORLD_PRESENTATION && WORLD_AUDIO_GROUND && ML_WORLD_STYLE_ENHANCED
    if(world.move==W_THRUST&&world.rank)
        world_audio_epv(a,25505,(const float *)((uptr)a+0x40));
#endif
    world_fx_begin(a);
    world_detector_begin(a);
    log_event("world_bound",(u32)(uptr)a,world.move,u16(a,MOTION),word(a,0x1c));
    if(world.move==W_GROUND)log_event("world_ground_phase",(u32)(uptr)a,world.source,
        world.ground_node,(u32)(real(a,FRAME)*1000));
    return 1;
}
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
enum {WORLD_ART_BUFFER=30,WORLD_ART_HANDOFF=6};
typedef struct {
    u32 actor,epoch,family,sample,held,state,action;
    float buffer,handoff;
    float frame;
    struct {u32 action,flags,back,heading;float wait;} native_b;
} WorldArtSheathe;
static WorldArtSheathe world_art_sheathe;

static unsigned world_art_family(unsigned state,const MLObservation *o)
{
    unsigned action=o->native_action,bank=o->motion>>8;
    if(state==16&&action==WORLD_RECKONING_ACTION&&o->motion==WORLD_RECKONING_MOTION)return action;
    if(state==0x4000&&bank==6&&action>=1&&action<=16)return 0x100+action;
    if(state!=16||bank!=7)return 0;
    /* These native arts change action number before their final recovery. */
    if((action>=51&&action<=54)||action==62)return 62;
    if(action>=58&&action<=61)return 61;
    if((action>=55&&action<=57)||action==90||action==91)return action;
    return 0;
}

static void world_art_input_reset(const MLObservation *o)
{
    world_art_sheathe=(WorldArtSheathe){.actor=o->actor,.epoch=o->epoch,
        .sample=o->sample_sequence,.held=pad_valid?o->held:0};
}

static unsigned world_art_handoff(void *a)
{
    unsigned state=u16(a,STATE),action=u16(a,ACTION);
    /* A held stick can bind ordinary movement as soon as the art exits. */
    return (state==1&&action==0)||(state==2&&action<=5);
}

static void world_art_sheathe_input(void *a,const MLObservation *o)
{
    WorldArtSheathe *s=&world_art_sheathe;
    if(s->actor!=o->actor||s->epoch!=o->epoch)*s=(WorldArtSheathe){.actor=o->actor,.epoch=o->epoch};
    if(!pad_valid||(int16_t)u16(a,HP)<=0||(word(a,AIR)&0x400)||world.move){
        world_art_input_reset(o);return;
    }
    unsigned fresh=s->sample!=o->sample_sequence;
    float dt=o->simulation_delta;
    if(!(dt>0&&dt<30))dt=1;
    if(fresh){
        s->sample=o->sample_sequence;
        s->buffer-=dt;s->handoff-=dt;s->native_b.wait-=dt;
    }
    unsigned state=u16(a,STATE),family=world_art_family(state,o),previous=s->held;
    if(family){
        if(family!=s->family){s->buffer=0;s->native_b.action=0;}
        s->family=family;s->state=state;s->action=o->native_action;
        s->frame=o->animation_frame;s->handoff=WORLD_ART_HANDOFF;
    }else if(!s->family||!(s->handoff>0||s->native_b.action)||!world_art_handoff(a)){
        world_art_input_reset(o);return;
    }
    s->held=o->held;
    if(o->held==(ML_R|ML_B)&&(previous!=(ML_R|ML_B)||s->buffer>0)){
        s->buffer=WORLD_ART_BUFFER;s->native_b.action=0;
    }else if((o->held&~(ML_R|ML_B))||(o->held==ML_B&&!(previous&ML_B)))s->buffer=0;
}

static unsigned world_art_in_recovery(void *a,const MLObservation *o)
{
    const unsigned action=o->native_action,motion=o->motion,phase=o->phase;
    const float frame=o->animation_frame;
    if(u16(a,STATE)==0x4000){
        switch(action){
        /* SP evasion has its own phase before the final recovery. */
        case 1:case 13:return phase==1&&motion==0x60c&&frame>=68;
        case 2:case 14:return phase==2&&(motion==0x60f||(motion>=0x611&&motion<=0x613))&&frame>=25;
        /* The buff handlers advance the phase when their effect is applied. */
        case 3:case 4:case 6:case 10:return phase==2&&motion==0x601;
        case 7:return phase==2&&motion==0x608;
        case 8:case 9:return phase==2&&motion==0x607;
        /* Hunter's Oasis spawns its persistent object in the follow-up. */
        case 11:case 12:case 15:case 16:return phase==1&&motion==0x60b&&word(a,0x3300);
        default:return 0;
        }
    }
    if(u16(a,STATE)!=16)return 0;
    switch(action){
    case WORLD_RECKONING_ACTION:return motion==WORLD_RECKONING_MOTION&&frame>=114;
    /* All three Sakura levels share this last clip. Finish through GU's
     * cleanup after the slash, while the sword is still drawn. The native
     * sheathe key is F136 and a spawned follow-up shell owns its own hits. */
    case 62:return phase==1&&motion==0x703&&frame>=60;
    case 55:case 56:case 57:return phase==2&&motion==0x738&&frame>=6;
    case 58:case 59:case 60:{
        if(phase!=1||motion!=0x765)return 0;
        typedef float (__attribute__((pcs("aapcs-vfp"))) *ArtParam)(void *,u32);
        float guard_end=((ArtParam)(main_base+0x282870))(a,10);
        return guard_end>0&&frame>=guard_end+1;
    }
    case 61:return phase==1&&motion==0x766&&frame>=87;
    case 90:return phase==1&&motion==0x797&&frame>=191;
    default:return 0;
    }
}

static unsigned world_art_reserve_b(void *a,unsigned state,unsigned action,unsigned flags)
{
    unsigned crouch=action==23&&!(byte(a,DRAWN)&1);
    if(state!=1||!(action==6||action==13||action==14||crouch))return 0;
    MLObservation o=observe(a,0);
    world_art_sheathe_input(a,&o);
    WorldArtSheathe *s=&world_art_sheathe;
    if(!s->family||!world_ready(a))return 0;
    if(s->buffer>0||s->native_b.action)return 1;
    if(o.held!=ML_B)return 0;
    /* Keep the native dodge or sheathed crouch until R can join B. */
    s->native_b.action=action;s->native_b.flags=flags;s->native_b.wait=WORLD_CHORD_GRACE;
    MLObservation aim=observe(a,1);
    s->native_b.back=!crouch&&aim.eligible&&world_attack_back(&aim);
    s->native_b.heading=aim.heading;
    log_event("world_art_b_wait",o.actor,action,flags,(u32)(s->frame*1000));
    return 1;
}

static unsigned world_art_sheathe_complete(void *a)
{
    WorldArtSheathe *s=&world_art_sheathe;
    /* Finish GU's cleanup before binding Special Sheathe. */
    if(!(s->buffer>0)||s->actor!=(u32)(uptr)a||s->epoch!=byte(a,AREA)||
       !world_art_handoff(a)||!world_ready(a)||world.move)return 0;
    u32 state=s->state,action=s->action,frame=(u32)(s->frame*1000);
    s->family=0;s->buffer=0;s->native_b.action=0;
    if(!(byte(a,DRAWN)&1))
        ((void (*)(void *,unsigned))(main_base+0x2a2560))(a,1);
    WObservation o={.base=observe(a,1),.state=u16(a,STATE),.drawn=1,.alive=1,.grounded=1,.resources_ready=1};
    o.rank=((unsigned (*)(void *))(main_base+0x119ed80))(a);
    o.blue_scroll=world_scroll.blue;
    o.setting_changes=world_settings_active;
    WDecision d=w_art_sheathe(&world,&o);
    world_commit(a,d);w_input_finish(&world,&o,d);
    world_bind_pending(a,o.base.magnitude);
    log_event("world_art_sheathe",o.base.actor,state,action,frame);
    return 1;
}

static u32 world_art_update(void *a,const MLObservation *o,u32 b,u32 c,u32 d,NativeCall original)
{
    unsigned finish=world_art_sheathe.buffer>0&&!o->motion_finished&&
        world_art_in_recovery(a,o)&&world_ready(a);
    unsigned char *motion_flags=(unsigned char *)((uptr)a+0x4b6);
    /* Run the native end branch on the current recovery frame. This also
     * settles end-bound effects, including Absolute Readiness sharpness. */
    if(finish)*motion_flags|=4;
    u32 result=original(a,b,c,d);
    if(finish&&bind_generation==o->bind_generation&&u16(a,MOTION)==o->motion)
        *motion_flags&=~4u;
    if(world_art_sheathe.family){
        MLObservation after=observe(a,0);
        world_art_sheathe_input(a,&after);
        WorldArtSheathe *s=&world_art_sheathe;
        if(!world_art_sheathe_complete(a)&&s->native_b.action&&s->native_b.wait<=0){
            u32 action=s->native_b.action,flags=s->native_b.flags;
            if(s->native_b.back)world_back_roll_arm(a,s->native_b.heading);
            world_art_input_reset(&after);
            original_request(a,1,action,flags);
            log_event("world_art_b_release",after.actor,action,flags,(u32)(after.animation_frame*1000));
        }
    }
    return result;
}
#endif
#if ML_WORLD_STYLE_ENHANCED
typedef struct {unsigned open,pre;} ScrollAttackWindow;

static ScrollAttackWindow world_scroll_ground_window(unsigned source,unsigned action)
{
    /* Switch patch_015 #43, LongSword Cmd196. GU shares the frame clock of
     * these source clips. The GU and Rise IDs for thrust/upper/spirit differ. */
    switch(source){
    case 101:return (ScrollAttackWindow){76,action==3?4:16}; /* Rise 101 */
    case 102:return (ScrollAttackWindow){66,10};            /* Rise 102 */
    case 103:return (ScrollAttackWindow){76,8};             /* Rise 103 */
    case 105:case 112:return (ScrollAttackWindow){34,10};   /* Rise 104/104_1 */
    case 107:return (ScrollAttackWindow){40,12};            /* Rise 105 */
    case 104:return (ScrollAttackWindow){56,10};            /* Rise 106 */
    case 106:return (ScrollAttackWindow){48,10};            /* Rise 107 */
    case 108:return (ScrollAttackWindow){110,16};           /* Rise 108 */
    case 110:return (ScrollAttackWindow){48,4};             /* Rise 110 */
    case 127:case 128:return (ScrollAttackWindow){72,8};    /* Rise 113/114 */
    case 149:return (ScrollAttackWindow){66,8};             /* Rise jump slash landing */
    default:return (ScrollAttackWindow){0};
    }
}

static unsigned world_scroll_context(void *a,ScrollAttackWindow *attack)
{
    unsigned state=u16(a,STATE),action=u16(a,ACTION),motion=u16(a,MOTION);
    if(world.move){
        if(!world_bound||world.actor!=(u32)(uptr)a||world.epoch!=byte(a,AREA)||
           state!=16||action!=w_action(world.move)||motion!=0x500+world.slot)return 0;
        if(world.move==W_SACRED)return SCROLL_FROM_SACRED;
        switch(world.move){
        case W_FORESIGHT:
            if(world.source==140)*attack=(ScrollAttackWindow){38,20}; /* Rise 147 middle cancel */
            break;
        case W_SMALL:
            if(world.source==307)*attack=(ScrollAttackWindow){52,5}; /* Rise 154 */
            break;
        case W_BIG:
            if(world.source>=308&&world.source<=311)*attack=(ScrollAttackWindow){76,10}; /* Rise 155 */
            break;
        case W_DRAW_DOUBLE:*attack=(ScrollAttackWindow){60,5};break; /* Rise 125 */
        case W_GROUND:*attack=world_scroll_ground_window(world.source,action);break;
        }
    }else if((state==1||state==2)&&action<=5){
        return SCROLL_FROM_IDLE;
    }else if(byte(a,DRAWN)&1){
        if(state==16){
            if(action==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion))
                *attack=(ScrollAttackWindow){40+w_dividing_recovery_offset(motion),16};
            else if(action>=72&&action<=75&&(motion==0x59a||motion==0x59c))
                /* GU's ground recovery after the air hit. Rise uses 119 or 122. */
                *attack=(ScrollAttackWindow){motion==0x59a?12:16,10};
            else *attack=world_scroll_ground_window(w_guild_source(state,action,motion),action);
        }else if(state==1){
            if(action==6&&motion==28)*attack=(ScrollAttackWindow){32,10};
            if(action==6&&motion==WORLD_BACK_ROLL_MOTION)*attack=(ScrollAttackWindow){60,10};
            if((action==13||action==14)&&(motion==0x50c||motion==0x50d))
                *attack=(ScrollAttackWindow){43,10};
        }
    }
    return attack->open?SCROLL_FROM_ATTACK:0;
}

static unsigned world_scroll_stage(unsigned context,ScrollAttackWindow attack,float request,float now)
{
    if(context==SCROLL_FROM_SACRED)return w_sacred_scroll_stage(&world,request,now);
    if(context==SCROLL_FROM_IDLE)return 2;
    if(context!=SCROLL_FROM_ATTACK||request<attack.open-attack.pre)return 0;
    return now>=attack.open?2:1;
}

static unsigned world_scroll_swap_ready(void *a)
{
    /* Preserve the rest of the enhanced moveset if an older ARC is installed. */
    void *resource=(void *)(uptr)word(a,0xf04+20);
    void *bank=(void *)(uptr)word(resource,0x64);
    for(unsigned source=W_SWAP_DRAWN;source<=W_SWAP_SPIRIT_START;++source){
        const WClip *clip=w_clip(source);
        const void *header=(const void *)(uptr)word(bank,8+4*clip->slot);
        if(!header||word(header,8)!=clip->length)return 0;
    }
    return 1;
}

static unsigned world_scroll_chord_window(void *a)
{
    ScrollAttackWindow attack={0};
    const unsigned context=world_scroll_context(a,&attack);
    const float frame=real(a,FRAME);
    if(!context||!(frame>=0&&frame<100000)||(word(a,AIR)&0x400)||world_iai_put_away.actor==a)return 0;
    if(!world_scroll_stage(context,attack,frame,frame))return 0;
    return world_ready(a)&&world_scroll_swap_ready(a)?context:0;
}

static unsigned world_scroll_target(void *a,const WObservation *o)
{
    if(world_scroll.actor!=a||!world_scroll.pending)return 0;
    const MLObservation *b=&o->base;
    if(!o->alive||world_scroll_menu_open()||world_scroll.request_epoch!=b->epoch){
        world_scroll.pending=0;
        return 0;
    }
    ScrollAttackWindow attack={0};
    const unsigned context=world_scroll_context(a,&attack);
    const unsigned same_motion=world_scroll.request_motion==b->motion&&
        world_scroll.request_bind==b->bind_generation&&world_scroll.request_action==b->native_action;
    /* An attack's buffered cancel belongs to its own motion, including a
     * D-pad request accepted in that window. */
    if(world_scroll.request_from&&(world_scroll.request_from!=context||
       (context!=SCROLL_FROM_IDLE&&!same_motion)||!o->grounded||!o->resources_ready)){
        world_scroll.pending=0;
        return 0;
    }
    if(!context||!o->grounded||!o->resources_ready)return 0;
    if(context!=SCROLL_FROM_IDLE&&!same_motion)return 0;
    unsigned stage=world_scroll_stage(context,attack,world_scroll.request_frame,b->animation_frame);
    if(!stage)world_scroll.pending=0;
    if(stage!=2)return 0;
    return world_scroll_swap_ready(a)?world_scroll.pending:0;
}
#endif
static unsigned world_update(void *a,const MLObservation *b)
{
#if ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
    world_rise_audio_tick(a);
#endif
#if ML_WORLD_STYLE_ENHANCED
    if(world_iai_put_away_step(a,b))return 1;
#endif
    if(world_back_roll_actor==a){
        if(u16(a,STATE)==1&&b->native_action==world_back_roll_action&&b->motion==WORLD_BACK_ROLL_MOTION&&
           world_back_roll_epoch==byte(a,AREA)){
            set_real(a,0x14b0,world_back_roll_rate);
            set_real(a,0x50c,world_back_roll_rate);
        }else world_back_roll_end(a);
    }
    world_loop_heading(a);
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
    world_audio_tick(a);
#endif
    world_fx_tick(a);
    WObservation o={.base=*b,.state=u16(a,STATE),.previous_weapon_action=u16(a,0x250c),.drawn=byte(a,DRAWN)&1,
        .alive=(int16_t)u16(a,HP)>0,.grounded=!(word(a,AIR)&0x400),
        .rank=((unsigned (*)(void *))(main_base+0x119ed80))(a),.resources_ready=world_ready(a)};
#if ML_WORLD_STYLE_ENHANCED
    unsigned sacred_owner=world.move==W_SACRED;
    world_refresh_settings(a);
    /* The stock buff query for Hunter Art IDs 98–100 and spirit subtraction
     * both test this remaining duration. The ordinary full gauge uses 0x3334. */
    o.blue_scroll=world_scroll.blue;
    o.setting_changes=world_settings_active;
    o.unhinged_spirit=real(a,0x3338)>0.0f;
    o.stamina=real(a,0x13e0);
#endif
    o.contact=world_contact(a);o.counter=world_counter_seen;
    /* These aerial actions use floor contact in place of the AIR ground bit. */
    unsigned aerial_spirit=o.state==16&&
        (b->motion==0x598||(b->native_action>=72&&b->native_action<=75&&
                           b->motion>=0x599&&b->motion<=0x59c));
    if(world_air_owner(a)||aerial_spirit)
        o.grounded=real(a,0x44)<=real(a,0x10f0)+1&&real(a,0x1014)<=0;
    if(o.contact&&!world_contact_seen){world_contact_seen=1;
#if ML_WORLD_HELM_TRACE
        if(world.move==W_THRUST){
            world_helm_trace_thrust.actor=(u32)(uptr)a;
            world_helm_trace_thrust.area=byte(a,AREA);
            world_helm_trace_thrust.target=word(a,0x30d0);
            log_event("helm_trace_thrust",world_helm_trace_thrust.actor,world_helm_trace_thrust.target,
                      u16(a,0x3054),world_helm_trace_thrust.area);
        }
#endif
        log_event("world_contact",(u32)(uptr)a,world.source,word(a,0x30d0),word(a,0x30cc));}
    if(world.actor!=(u32)(uptr)a||world.epoch!=o.base.epoch){
        world_normal_gauge_tenths=0;
        world_physics_end(a);world_cleanup(a);world_regen=world_helm_regen=world_regen_fraction=world_armor=0;
        world_follow_clear();
    }
    if(world_last_sample!=sample_sequence){
        world_last_sample=sample_sequence;float dt=o.base.simulation_delta/60.0f;
        if(dt>0&&dt<.5f){
#if ML_WORLD_STYLE_ENHANCED
            if(world_sacred_pause>0&&world_sacred_pause_sample!=sample_sequence){
                /* Collision runs after GU has queued the next pose. Count
                 * from the first actor tick with that pose already held. */
                if(world_sacred_pause_started){
                    world_sacred_pause-=o.base.simulation_delta;
                    if(world_sacred_pause<=0)
                        log_event("world_sacred_resume",(u32)(uptr)a,(u32)(real(a,FRAME)*1000),sample_sequence,0);
                }
                world_sacred_pause_started=1;
            }
#endif
            world_detector_tick(a,dt);
            if(o.alive&&o.resources_ready)world_follow_tick(a,dt);
            if(world_armor>0)world_armor-=dt;
            if(world_regen>0||world_helm_regen>0){
                /* World capture: consecutive gauge pulses are 61 simulation frames apart. */
                world_regen_hud_frame+=o.base.simulation_delta;
                if(world_regen_hud_frame>=61.0f)world_regen_hud_frame-=61.0f;
                float used=0;
                if(world_regen>0){float t=world_regen<dt?world_regen:dt;world_regen-=t;used+=t;}
                if(world_helm_regen>0){float t=world_helm_regen<dt?world_helm_regen:dt;world_helm_regen-=t;used+=t;}
                /* Source2123a72..2123b50 adds dt / rate15 to a0..1 gauge.
                 * Helm and Iai have independent timers and add together. */
                world_regen_fraction+=used*(100.0f/15.0f);
                unsigned points=(unsigned)world_regen_fraction;
                if(points){world_regen_fraction-=(float)points;
                    unsigned gauge=word(a,0x2780),next=gauge+points;
                    put(a,0x2780,next>100?100:next);
                    if(next>=100)world_regen_fraction=0;
                    if(gauge<100&&next>=100){
                        typedef void (__attribute__((pcs("aapcs-vfp"))) *FullGauge)(void *,float);
                        ((FullGauge)(main_base+0x119ee7c))(a,1800.0f);
                    }}
            }else world_regen_hud_frame=0;
        }
        if(!o.alive||!o.resources_ready){world_normal_gauge_tenths=0;world_regen=world_helm_regen=world_armor=0;world_follow_clear();}
    }
    if(world_bind_pending(a,o.base.magnitude))o.base=observe(a,1);
#if ML_WORLD_STYLE_ENHANCED
    o.scroll_target=world_scroll_target(a,&o);
    o.scroll_redirection=world_redirection_tick(a);
#endif
    unsigned heading;
    if(w_rotation(&world,&o,&heading)){
        put(a,HEADING,heading);put(a,TARGET,heading);o.base.heading=heading;
    }
    if(world.move==W_BIG&&world_bound&&u16(a,MOTION)==0x500+world.slot){
        /* World's animated root turns the actor, not just the skeleton's
         * extraction space. Keep the entry aim separate from that half turn.
         * Native GU pose and floor/collision evaluation remain authoritative. */
        unsigned facing=(world.heading+w_root_heading(world.source,real(a,FRAME)))&65535u;
        put(a,HEADING,facing);put(a,TARGET,facing);o.base.heading=facing;
    }
#if ML_WORLD_INPUT_VM
    if(world_try_hunter_art(a,&o))return 1;
#endif
    unsigned previous_source=w_source(o.base.motion);
    unsigned iais_waiting=0;
#if ML_WORLD_INPUT_VM
    if(previous_source==306){
        const WCommands *commands=&world.controls.commands;
        iais_waiting=(w_command_has(commands->buffered,25)||w_command_has(commands->executable,25))|
            ((w_command_has(commands->buffered,39)||w_command_has(commands->executable,39))<<1);
    }
#endif
    WDecision d=w_step(&world,&o);
#if ML_WORLD_INPUT_VM && ML_WORLD_INPUT_TRACE
    world_input_trace(a,&o);
#endif
    world_commit(a,d);w_input_finish(&world,&o,d);
    unsigned private_handoff=0;
#if ML_WORLD_STYLE_ENHANCED
    private_handoff=(sacred_owner||d.move==W_SCROLL_SWAP)&&(d.kind==W_ENTER||d.kind==W_MOTION);
#endif
    if(d.kind==W_ENTER||private_handoff){
        unsigned sheathe=(d.move==W_SHEATHE||d.move==W_SACRED)&&
            (previous_source==105||(ML_WORLD_STYLE_ENHANCED&&previous_source>=308&&previous_source<=311));
        unsigned iai=(d.move==W_SMALL&&(iais_waiting&1))||(d.move==W_BIG&&(iais_waiting&2));
        iai|=ML_WORLD_STYLE_ENHANCED&&previous_source==306&&(d.move==W_SMALL||d.move==W_BIG);
        unsigned dive=previous_source==172&&d.move==W_DOWN&&o.base.animation_frame<60;
        if((sheathe||iai||dive||private_handoff)&&world_bind_pending(a,o.base.magnitude)){
            log_event("world_input_bind",o.base.actor,previous_source,
                      (u32)(o.base.animation_frame*1000),(u32)(real(a,FRAME)*1000));
            o.base=observe(a,1);
            if(sheathe&&w_rotation(&world,&o,&heading)){
                put(a,HEADING,heading);put(a,TARGET,heading);
            }
        }
    }
    if(world_r_gate.active){
        unsigned valid=world_r_gate.actor==(u32)(uptr)a&&world_r_gate.epoch==byte(a,AREA)&&
            o.alive&&o.drawn&&o.grounded&&o.resources_ready&&!world.move&&
            u16(a,MOTION)==world_r_gate.motion&&bind_generation==world_r_gate.generation;
#if ML_WORLD_INPUT_VM
        if(!valid||u16(a,STATE)!=world_r_gate.owner_state||u16(a,ACTION)!=world_r_gate.owner_action)world_r_gate.active=0;
        else if(!world.controls.buttons[world_r_gate.button].waiting&&!world.gu_chord_wait){
            unsigned action=world_r_gate.action,flags=world_r_gate.flags;world_r_gate.active=0;
            ++submitting;virtual_request(a,16,action,flags);--submitting;
            return 1;
        }
#else
        if(!valid||u16(a,STATE)!=16||(held&(ML_A|ML_X|ML_B|ML_Y))||world.queued){
            world_r_gate.active=0;
        }else{
            const WEvent *solo=w_event(w_source(u16(a,MOTION)),real(a,FRAME));
            unsigned stage=solo?(solo->input[WI_R.word]>>WI_R.shift)&3:0;
            if(!stage)world_r_gate.active=0;
            else if((world.keys.ready&ML_R)&&stage==3){
                unsigned action=world_r_gate.action,flags=world_r_gate.flags;world_r_gate.active=0;
                ++submitting;virtual_request(a,16,action,flags);--submitting;
                log_event("world_chord_solo",(u32)(uptr)a,action,flags,0);
                return 1;
            }
        }
 #endif
    }
    if(world.move&&world_bound&&u16(a,MOTION)==0x500+world.slot){
        float frame=real(a,FRAME);
        const WEvent *e=w_event(world.source,frame);
        /* Imported Sacred clips don't have World TIML events, but the
         * native action update still resets its layer rate each tick. */
        if(e||(ML_WORLD_STYLE_ENHANCED&&(world.move==W_SACRED||world.move==W_SCROLL_SWAP))){
            float speed=world_motion_speed(frame,e);
            set_real(a,0x50c,speed);set_real(a,0x14b0,speed);
        }
        if(e)world_hit_tick(a,e);
#if ML_WORLD_STYLE_ENHANCED
        if(world.move==W_SACRED)world_sacred_hit_tick(a);
        if(world.move==W_DRAW_DOUBLE)world_draw_double_hit_tick(a);
#endif
        world_physics_tick(a);
        if(world.move==W_SHEATHE&&real(a,FRAME)>=w_clip(world.source)->length-1){
            set_real(a,0x50c,0);set_real(a,0x14b0,0);
        }
    }
    return world.move||d.kind==W_ENTER||d.kind==W_NATIVE||d.kind==W_NATIVE_R||d.kind==W_ROLL||
        d.kind==W_IDLE||d.kind==W_PUT_AWAY;
}
#include "world_damage_compat.h"
static unsigned world_install(void)
{
#if ML_WORLD_FX_PROBE
    if(!world_fx_install())return 0;
#endif
#if (ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION) && WORLD_AUDIO_WEAPON
    if(!world_audio_install())return 0;
#endif
    const u32 entries[][3]={
#if ML_WORLD_INPUT_VM
        {0x2e9d54,0xe92d4ff0u,0xe28db01cu},
#endif
        {0x2a309c,0xe92d4070u,0xe1a04000u},
        {0x64b414,0xe92d48f0u,0xe1a04000u},
        {0x23d80,0xe92d4070u,0xed2d8b02u},
        {0x2ee508,0xe92d4ff0u,0xe28db01cu},
        {0x2f0c9c,0xe92d47f0u,0xe1a07002u},
        {0x2f4ee0,0xe92d4070u,0xe1a04000u},
        {0x169548,0xe92d4830u,0xe1a04000u},
        {0x119eef0,0xe92d4830u,0xe1a04000u},
        {0x16db68,0xe92d4830u,0xed2d8b02u},
        {0x16bb38,0xe92d4ff0u,0xe28db01cu},
        {0x16c0c0,0xe92d4ff0u,0xe28db01cu},
        {0x171350,0xe92d4ff0u,0xe24dd004u},
#if ML_WORLD_STYLE_ENHANCED
        {0x2a5ce4,0xe92d4830u,0xed2d8b06u},
        {0x24e54,0xe92d4ff0u,0xe24dd004u},
        {0x98ae4,0xe3050d66u,0xe19100f0u},
        {0x9d8b4,0xe92d4ff0u,0xe24dd004u},
        {0x9dbf8,0xe92d48f0u,0xe1a06000u},
#endif
        {0x474674,0xe92d4830u,0xe1a04000u},
        {0x17260c,0xe92d4ff0u,0xe24dd0e4u},
        {0x2e846c,0xe92d4df0u,0xe28db018u}
    };
    for(unsigned i=0;i<sizeof(entries)/sizeof(*entries);++i){
        const u32 *entry=(const u32 *)(main_base+entries[i][0]);
        const u32 *detour=entry[0]==0xe51ff004u&&entry[1]&&!(entry[1]&3)?(const u32 *)(uptr)entry[1]:0;
        unsigned valid=entries[i][0]==0x2ee508?world_player_damage_entry_matches(entry,detour):
            entries[i][0]==0x2e846c?world_floor_entry_matches(entry,detour):
            entry[0]==entries[i][1]&&entry[1]==entries[i][2];
        if(!valid){
            log_event("world_entry_refused",entries[i][0],entry[0],entry[1],entries[i][1]);
            return 0;
        }
    }
    const u32 *monster_entry=(const u32 *)(main_base+0x170968);
    const u32 *monster_detour=monster_entry[0]==0xe51ff004u&&monster_entry[1]&&!(monster_entry[1]&3)?(const u32 *)(uptr)monster_entry[1]:0;
    if(!world_damage_entry_matches(monster_entry,monster_detour)){
        log_event("world_entry_refused",0x170968,monster_entry[0],monster_entry[1],0xe92d41f0u);return 0;
    }
#if ML_WORLD_STYLE_ENHANCED
    forge_hook_create((void *)(main_base+0x24e54),(void *)world_sacred_camera_update,
        (void **)&world_original_sacred_camera_update);
    if(!world_original_sacred_camera_update)return 0;
    forge_hook_create((void *)(main_base+0x98ae4),(void *)world_thrust_hp_sum,&world_original_hp_sum);
    if(!world_original_hp_sum)return 0;
    forge_hook_create((void *)(main_base+0x9d8b4),(void *)world_damage_event,(void **)&world_original_damage_event);
    forge_hook_create((void *)(main_base+0x9dbf8),(void *)world_mount_damage,(void **)&world_original_mount_damage);
    if(!world_original_damage_event||!world_original_mount_damage)return 0;
#endif
    forge_hook_create((void *)(main_base+0x2a309c),(void *)world_gauge_gain,(void **)&world_original_gauge_gain);
    forge_hook_create((void *)(main_base+0x2ee508),(void *)world_damage,(void **)&world_original_damage);
    forge_hook_create((void *)(main_base+0x2f4ee0),(void *)world_flinch_resist,(void **)&world_original_flinch_resist);
    forge_hook_create((void *)(main_base+0x2f0c9c),(void *)world_hp,(void **)&world_original_hp);
    forge_hook_create((void *)(main_base+0x2e846c),(void *)world_floor,(void **)&world_original_floor);
    forge_hook_create((void *)(main_base+0x169548),(void *)world_attack_scale,(void **)&world_original_attack_scale);
    forge_hook_create((void *)(main_base+0x64b414),(void *)world_spirit_hud,(void **)&world_original_spirit_hud);
#if ML_WORLD_STYLE_ENHANCED
    world_install_spirit_draw();
#endif
    forge_hook_create((void *)(main_base+0x119eef0),(void *)world_timers,(void **)&world_original_timers);
    forge_hook_create((void *)(main_base+0x16db68),(void *)world_contact_stop,(void **)&world_original_contact_stop);
    forge_hook_create((void *)(main_base+0x16bb38),(void *)world_player_query,(void **)&world_original_player_query);
    forge_hook_create((void *)(main_base+0x16c0c0),(void *)world_monster_query,(void **)&world_original_monster_query);
    forge_hook_create((void *)(main_base+0x170968),(void *)world_monster_damage,(void **)&world_original_monster_damage);
    forge_hook_create((void *)(main_base+0x474674),(void *)world_shell_position,(void **)&world_original_shell_position);
    forge_hook_create((void *)(main_base+0x17260c),(void *)world_attack_shapes,(void **)&world_original_attack_shapes);
    forge_hook_create((void *)(main_base+0x23d80),(void *)world_camera,(void **)&world_original_camera);
    return world_original_gauge_gain&&world_original_spirit_hud&&world_original_flinch_resist&&world_original_damage&&world_original_hp&&world_original_floor&&world_original_attack_scale&&world_original_timers&&world_original_contact_stop&&world_original_player_query&&world_original_monster_query&&world_original_monster_damage&&world_original_shell_position&&world_original_attack_shapes&&world_original_camera;
}
