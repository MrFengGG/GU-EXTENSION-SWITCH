/* Included in the guarded native adapter. Private actions never enter GU's
 * stock weapon switch. Native hurt/scene requests retain their destination. */
static WState world;
static unsigned rise_helm_shouted;
#if ML_WORLD_STYLE_ENHANCED
#include "world_wire.inc"
#include "rise_pad.inc"

static float world_sin(unsigned);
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
#if ML_WORLD_STYLE_ENHANCED
#if ML_WORLD_INPUT_VM
    /* GU scales the airborne gain before entering this function. The
     * imported jump slash's hit record already has the source award. */
    if(own&&gain>0&&rise_jump_slash_gauge_hit(a))gain=byte(a,0x3077);
    else
#endif
    /* The enhanced ground HDP carries Sunbreak SpecialPoint directly.
     * GU handles its cap and equipment modifiers in the original function. */
    if(own&&before<100&&!(w_guild_attack(u16(a,ACTION))||u16(a,ACTION)==41))
#else
    if(own&&before<100)
#endif
        gain=world_normal_gauge_gain(gain,&world_normal_gauge_tenths);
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
static unsigned world_entry_defer_heading;
static void *world_idle_actor;static unsigned world_idle_motion,world_idle_epoch;
#if ML_WORLD_STYLE_ENHANCED
static unsigned world_iai_idle_heading=0x10000;
#endif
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
#include "rise_spirit_hud.inc"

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
    if(rise_spirit_owner && polygon!=world_spirit_polygon && word(polygon,0x74)==(uptr)world_spirit_gui &&
       word(polygon,0x78)==(uptr)rise_spirit_owner)return;
    if(polygon!=world_spirit_polygon||word(polygon,0x74)!=(uptr)world_spirit_gui){
        world_original_polygon_draw(polygon,context);
        return;
    }
    extern void ml_scroll_on_hud(unsigned,unsigned);
    if(world_scroll.actor&&(int16_t)u16(world_scroll.actor,HP)>0&&!world_scroll_menu_open())
        ml_scroll_on_hud(world_scroll.blue+1,world_wire_hud());
    if(rise_spirit_owner)return;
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
    if(world_original_polygon_draw)rise_spirit_install();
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
    rise_spirit_snapshot(hud,world_spirit_polygon);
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
static struct {void *actor;unsigned epoch,rate_set,x_held,redraw;float blend;} world_iai_put_away;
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
    *blend=world_iai_put_away.blend;
    log_event("world_iai_put_away",(u32)(uptr)a,330,WORLD_RISE_SHEATHE_SLOT,0);
    return 5000u+WORLD_RISE_SHEATHE_SLOT;
}
static unsigned rise_normal_sheathe(void *a,unsigned motion)
{
    return u16(a,STATE)==1&&u16(a,ACTION)==2&&
        (motion==0x503||motion==0x509||motion==WORLD_RISE_SHEATHE_MOTION);
}
#endif
static void (*world_original_timers)(void *);
static void std_follow_reaction(void *);
static void world_timers(void *a)
{
    unsigned keep_gauge=local_guild(a)&&(int16_t)u16(a,HP)>0;
    float decay=real(a,0x3328);
    /* Keep only the passive gauge countdown away from zero during this
     * native timer update. Its independent spirit/blade timers still tick. */
    if(keep_gauge)set_real(a,0x3328,6000.f);
    world_original_timers(a);
    if(keep_gauge)set_real(a,0x3328,decay);
    if(u16(a,STATE)==64)std_follow_reaction(a);
}
static int world_hit=-1;
static unsigned world_attack_id,world_attack_actor,world_attack_owned,world_contact_seen;
static unsigned world_counter_seen;
#include "world_physics.inc"
typedef float (__attribute__((pcs("aapcs-vfp"))) *AttackScale)(void *);
static AttackScale world_original_attack_scale;
static float rise_helm_physical_rate(void *collider);
static unsigned world_owns_weapon_hit(void *attack);
enum { MIX_THRUST_COL=65 };
static const float mix_sunbreak_colour[]={1.f,1.04f,1.08f,1.12f};
static const float mix_iceborne_colour[]={1.f,1.05f,1.10f,1.20f};
static float mix_helm_entry_rate;
static float __attribute__((pcs("aapcs-vfp"))) world_attack_scale(void *collider)
{
    float scale=world_original_attack_scale(collider);
    if(mix_helm_entry_rate && world_owns_weapon_hit(collider)){
        scale*=mix_helm_entry_rate;
        log_event("helm_entry",world_hit,u16(collider,0x38),word(&mix_helm_entry_rate,0),word(&scale,0));
        return scale;
    }
    float helm_rate=rise_helm_physical_rate(collider);
    if(helm_rate!=1.f){
        scale*=helm_rate;
        log_event("helm_scale",u16(collider,0x34),u16(collider,0x38),word(&helm_rate,0),word(&scale,0));
    }
    if(world.move==W_FORESIGHT&&world_attack_owned&&world.foresight_gauge&&
       (world.counter_success||world_counter_seen)&&
       (uptr)collider==(uptr)world_attack_actor+0x3020&&u16(collider,0x34)==world_attack_id)
        scale*=1.3f; /* Source wp03_param offset1317, native physical scale. */
    return scale;
}
static u32 (*world_original_damage)(void *);
static u32 (*world_original_hp)(void *,int,void *,u32);
static unsigned world_rise_damage_rate,world_impact_armor_depth;

/* LongSword.motfsm2.43: ActStatus tags 60A1358B and 3B6D77F0.
 * DamageReduce is independent: uncharged MOT170 has only light resistance. */
enum RiseResistance { RISE_NORMAL, RISE_LIGHT, RISE_HEAVY };
static enum RiseResistance rise_resistance(unsigned move, unsigned source,
                                          float frame, unsigned success, unsigned charge)
{
    if(!(frame>=0))return RISE_NORMAL;
    switch(move){
    case W_SHEATHE: case W_SMALL: case W_BIG:
        return RISE_LIGHT;
    case W_FORESIGHT:
        /* The success child carries through the F48 transition to 147_end. */
        return success && frame<150 ? RISE_HEAVY : RISE_LIGHT;
    case W_SACRED:
        switch(source){
        case W_SACRED_MANUAL:
            return success && frame>=WORLD_SACRED_PARRY ? RISE_HEAVY : RISE_LIGHT;
        case W_SACRED_AUTO: case W_SACRED_FINISH: case W_SACRED_FINAL:
            return RISE_HEAVY;
        case W_SACRED_RELEASE:
            return charge ? RISE_HEAVY : RISE_LIGHT;
        case W_SACRED_CLOSE: case W_SACRED_CHARGE: case W_SACRED_CHARGE_LOOP:
            return RISE_LIGHT;
        default:
            return w_sacred_is_step(source) ? RISE_LIGHT : RISE_NORMAL;
        }
    default:
        return RISE_NORMAL;
    }
}

static unsigned rise_sacred_reduction(unsigned source, float frame)
{
    if(!(frame>=0 && frame<999))return 0;
    if(source==W_SACRED_RELEASE)return 30;
    return source==W_SACRED_FINISH || source==W_SACRED_FINAL ? 50 : 0;
}
static unsigned world_super_depth;
static u32 (*world_original_flinch_resist)(void *);
static u32 world_flinch_resist(void *a)
{
    /* GU 2ee508 asks this predicate only for its native light reactions.
     * Retain its subsequent KO, status and heavy-reaction decisions. */
    if(world_super_depth && a==(void *)(uptr)world.actor)return 1;
    /* GU refreshes its timed attack resistance on the rising slash.
     * Ignore that timer only for the thrust -> link -> uppercut route.
     * Let the native predicate evaluate buffs and all other resistance. */
    if(a==(void *)(uptr)world.actor&&world.epoch==byte(a,AREA)&&
       u16(a,STATE)==16&&local_guild(a)&&real(a,0x2830)>0&&
       ((world.move==W_SILK&&world.source==W_TEMPERED_THRUST_UPPER)||
        (!world.move&&u16(a,ACTION)==25&&u16(a,MOTION)==0x56b&&
         world_thrust_route.actor==a&&world_thrust_route.area==byte(a,AREA)&&
         world_thrust_route.bind==bind_generation&&world_thrust_route.source==W_TEMPERED_THRUST_UPPER))){
        unsigned saved=word(a,0x2830);
        put(a,0x2830,0);
        u32 result=world_original_flinch_resist(a);
        put(a,0x2830,saved);
        return result;
    }
    return world_original_flinch_resist(a);
}
#if ML_WORLD_PRESENTATION
static void mix_sound(void *,unsigned,const float *);
static void mix_helm_contact(void *,const float *,unsigned,unsigned);
#if ML_WORLD_STYLE_ENHANCED
typedef struct {float frame;unsigned short first,count;u32 event;} RiseSoundCue;
#include "rise_ground_audio.h"
#ifdef RISE_SE_TEMPERED_START
static void rise_swap_audio_contact(void *);
static void rise_extra_play(void *,unsigned,u32);
#endif
#endif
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
    if(world_rise_damage_rate && a==(void *)(uptr)world.actor && damage<0){
        damage=damage*(100-(int)world_rise_damage_rate)/100;
        if(!damage)damage=-1;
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
    if(eligible&&world.move&&world_bound&&u16(a,STATE)==16&&
       u16(a,ACTION)==w_action(world.move)&&u16(a,MOTION)==0x500+world.slot){
        float f=real(a,FRAME);
#if ML_WORLD_STYLE_ENHANCED
        /* Use the same window for body contacts and damage packets.
         * World motion flags also cover parts of sheathing and recovery. */
        if(rise_longsword_parry(a)){
            world_counter_accept(a,type);
            *(unsigned char *)((uptr)a+0x31e0)=0;
            return world_original_damage(a);
        }
        unsigned success=world_counter_seen || world.counter_success;
        enum RiseResistance resistance=rise_resistance(world.move,world.source,f,success,world.sacred_charge);
        super=resistance!=RISE_NORMAL;
        impact_armor=resistance==RISE_HEAVY;
        /* Keep existing animation resistance on unrelated legacy carriers. */
        if(world.move>=W_THRUST && world.move<=W_LAND){
            const WEvent *event=w_event(world.source,f);
            super=event && (event->common&0x02000000u);
        }
        if(rise_kick_air_phase(world.move,world.source) && world_air_owner(a) &&
           byte(a,0x2505)==2 && real(a,0x44)>real(a,0x10f0)+.05f){
            impact_armor=super=1;
            rise_rate=30;
        }
        if(world.move==W_SILK && f>=0 && ((world.source==W_TEMPERED&&f<WORLD_TEMPERED_PARRY_END)||
           (world.source==W_SERENE_WAIT&&f<180))){
            if(!world_counter_seen){
                world_counter_seen=1;
                if(world.source==W_TEMPERED){
                    rise_pad_play(a,13,PAD_COUNTER);
                    rise_hunter_voice(a,2); /* Valor Spirit I GP, 5131 F36 -> F38 */
                }
                log_event("rise_silk_counter",(uptr)a,world.source,(u32)f,type);
#ifdef RISE_SE_PARRY_CONFIRM
                if(world.source==W_TEMPERED)rise_extra_play(a,RISE_SE_PARRY_CONFIRM,443736745u);
#endif
                ((void (*)(void *,u32,uptr,u32))(main_base+0x282624))(a,9,(uptr)a+0x2550,1);
            }
            *(unsigned char *)((uptr)a+0x31e0)=0;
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
            rise_rate=rise_sacred_reduction(world.source,f);
        }
#endif
    }
#if ML_WORLD_STYLE_ENHANCED
    /* Only native ground thrusts resist light reactions. The rising slash
     * uses motion 0x56b, even when entered from the same loop. */
    if(eligible&&!world.move&&u16(a,STATE)==16){
        unsigned action=u16(a,ACTION),motion=u16(a,MOTION);
        if((action==4&&motion==0x569)||(action==22&&(motion==0x569||motion==0x570)))
            super=1;
    }
    if(eligible&&world_helm_airborne(a)){
        /* Use the native damage packet, but keep the airborne attack on hit. */
        impact_armor=super=1;
        log_event("world_helm_armor", (u32)(uptr)a,world.source,
                  (u32)(real(a,FRAME)*1000),type);
    }
#endif
    /* Light resistance and hyper armor both retain native stun buildup. */
    unsigned incoming_stun=u16(a,0x3226),stun_before=word(a,0x2898);
    if(super && !impact_armor && world.move>=W_THRUST && world.move<=W_LAND)
        *(uint16_t *)((uptr)a+0x3226)=0;
    if(super)log_event("world_super_hit",(u32)(uptr)a,world.source,(u32)real(a,FRAME),type);
    world_super_depth+=super;
#if ML_WORLD_STYLE_ENHANCED
    unsigned previous_rise_rate=world_rise_damage_rate;
    world_rise_damage_rate=rise_rate;
    world_impact_armor_depth+=impact_armor;
#endif
    unsigned hp_before=u16(a,HP);
    u32 result=world_original_damage(a);
    if(packet&&u16(a,HP)<hp_before&&(int16_t)u16(a,HP)>0){
        unsigned action=u16(a,ACTION);
        rise_hunter_voice(a,(u16(a,STATE)==64&&action>=20)||hp_before-u16(a,HP)>=20?6:5);
    }
#if ML_WORLD_STYLE_ENHANCED
    world_impact_armor_depth-=impact_armor;
    world_rise_damage_rate=previous_rise_rate;
#endif
    world_super_depth-=super;
    if(eligible&&incoming_stun)
        log_event("world_stun",(u32)(uptr)a,incoming_stun|(impact_armor<<16)|(super<<17),stun_before,word(a,0x2898));
    return result;
}
/* The contact latch belongs to the open attack ID. A native interrupt
 * can close it before the next poll, so settle a confirmed hit in dispatch. */
static void mix_thrust_gain(void *a)
{
    if(world_contact_seen||world.move!=W_THRUST||world_hit!=MIX_THRUST_COL||
       !a||(uptr)a!=world.actor||byte(a,AREA)!=world.epoch||(short)u16(a,HP)<=0)return;
    world_contact_seen=1;
    unsigned before=word(a,0x2780);
    if(before<100)world_original_gauge_gain(a,10,~0u,0);
    log_event("mix_thrust_gain",world_attack_id,before,word(a,0x2780),world.rank);
}
static void world_close_hit(void *a)
{
    if(world_attack_owned&&world_attack_actor==(u32)(uptr)a&&u16(a,0x3054)==world_attack_id)
        *(unsigned char *)((uptr)a+0x3025)=0;
    world_attack_owned=0;world_hit=-1;world_contact_seen=0;mix_helm_entry_rate=0;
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
#if !ML_WORLD_STYLE_ENHANCED
static void world_sfx_emit(void *,const float *,unsigned);
#else
static void rise_contact_audio(void *,const float *,unsigned,unsigned);
#endif
#endif
static void std_blossom(void *,unsigned);
static void std_hit(void *,const float *,unsigned);
static void std_helm_hit(void *,const float *,unsigned,unsigned);
#include "world_follow.inc"
#include "world_camera.inc"
#if ML_WORLD_STYLE_ENHANCED
static float world_sacred_pause;
#ifdef RISE_SE_COUNTER_GLOW
static float world_sacred_glow_frame;
#endif
static unsigned world_sacred_pause_sample,world_sacred_pause_started;
static void world_sacred_counter_feedback(void *a)
{
#ifdef RISE_SE_COUNTER_GLOW
    world_sacred_glow_frame=real(a,FRAME)+28.f;
#elif defined(RISE_SE_PARRY_CONFIRM)
    rise_extra_play(a,RISE_SE_PARRY_CONFIRM,443736745u);
#endif
    world_sacred_pause=WORLD_SACRED_COUNTER_PAUSE;
    world_sacred_pause_sample=sample_sequence;
    world_sacred_pause_started=0;
    set_real(a,0x50c,0);set_real(a,0x14b0,0);
    world_sacred_camera_begin(a);
    log_event("world_sacred_pause",(u32)(uptr)a,(u32)(real(a,FRAME)*1000),
              sample_sequence,WORLD_SACRED_COUNTER_PAUSE);
}
#endif
#if ML_WORLD_STYLE_ENHANCED
static unsigned rise_sacred_dust_emitted;
static void rise_sacred_step_dust(void *a)
{
    /* Bank 100 MOT165..168, VFXRangeTrack 0-20. Use GU's common floor puff. */
    if(rise_sacred_dust_emitted||!world_bound||world.actor!=(uptr)a||world.epoch!=byte(a,AREA)||
       world.move!=W_SACRED||!w_sacred_is_step(world.source)||u16(a,MOTION)!=0x500+world.slot||
       u16(a,STATE)!=16||(int16_t)u16(a,HP)<=0||(word(a,AIR)&0x400))return;
    const float start=world.source==W_SACRED_STEP_FORWARD?10.f:12.f;
    const float frame=real(a,FRAME);
    if(frame<start)return;
    void *pel=(void *)(uptr)word(a,0x1358);
    if(!pel)return;
    rise_sacred_dust_emitted=1;
    unsigned char request[0x110] __attribute__((aligned(16)));
    ((void (*)(void *))(main_base+0x40b10))(request);
    put(request,8,2);put(request,20,word(request,20)|1);
    set_real(request,32,real(a,0x40));
    set_real(request,36,real(a,0x10f0));
    set_real(request,40,real(a,0x48));put(request,44,0);
    uptr *vt=*(uptr **)a;
    uptr effect=((uptr (*)(void *,void *,u32,u32,void *,uptr))vt[0x138/4])
        (a,pel,1,205,request,0);
    ((void (*)(void *))(main_base+0x40b50))(request);
    log_event("rise_sacred_step_dust",(uptr)a,world.slot,(u32)(1000*frame),effect!=0);
}
#endif
#include "world_audio.inc"
#if ML_WORLD_PRESENTATION
#include "world_simple_fx.inc"
#include "std_effects.inc"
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
    if(u16(bank,6)<=WORLD_SACRED_STEP_LAST_SLOT||!word(bank,8+4*30))return 0;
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
static const float world_back_roll_rate=ML_WORLD_STYLE_ENHANCED?1.0f:1.6f;
static struct { void *actor; unsigned epoch, facing, target, sample, slot, common; float blend; } world_back_roll_pending;
static void *world_back_roll_actor;
static unsigned world_back_roll_epoch,world_back_roll_action,world_roll_slot,world_roll_common;
#if ML_WORLD_STYLE_ENHANCED
static unsigned world_roll_origin,world_roll_target;
#endif

static void world_back_roll_arm(void *a,unsigned facing,unsigned target,unsigned slot,float blend,unsigned common)
{
#if ML_WORLD_STYLE_ENHANCED
    if(!common&&slot>=RISE_ROLL_LEFT_SLOT&&slot<=RISE_ROLL_BACK_SLOT)
        ml_ls_evade_departure_pose((u32)(uptr)a,0x500+slot);
#endif
    world_back_roll_pending.actor=a;
    world_back_roll_pending.slot=slot;
    world_back_roll_pending.epoch=byte(a,AREA);
    world_back_roll_pending.facing=facing;
    world_back_roll_pending.target=target;
    world_back_roll_pending.sample=sample_sequence;
    world_back_roll_pending.blend=blend;
    world_back_roll_pending.common=common;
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
    unsigned slot=world_back_roll_pending.slot;
    if(!bank||u16(bank,6)<=slot||!word(bank,8+slot*4))
        return 0;
    unsigned facing=world_back_roll_pending.facing;
    put(a,HEADING,facing);
    put(a,TARGET,facing);
    world_back_roll_actor=a;
    world_back_roll_epoch=byte(a,AREA);
    world_back_roll_action=action;world_roll_slot=slot;
    world_roll_common=world_back_roll_pending.common;
#if ML_WORLD_STYLE_ENHANCED
    world_roll_origin=facing;
    world_roll_target=world_back_roll_pending.target;
#endif
    set_real(a,0x14b0,world_back_roll_rate);
    log_event("world_attack_roll",(u32)(uptr)a,facing,motion,slot);
    return 5000+slot;
}
static void world_back_roll_end(void *a)
{
    if(world_back_roll_actor!=a)return;
    world_back_roll_actor=0;
    set_real(a,0x14b0,1);
    set_real(a,0x50c,1);
}

#if ML_WORLD_STYLE_ENHANCED
static unsigned world_silk_slot_ready(uptr bank,unsigned slot,unsigned length);
static unsigned world_drawn_evade_slot(void *a)
{
    if(world_back_roll_actor!=a||world_back_roll_epoch!=byte(a,AREA)||world_roll_common||
       u16(a,STATE)!=1||u16(a,ACTION)!=world_back_roll_action||
       u16(a,MOTION)!=0x500+world_roll_slot||!(byte(a,DRAWN)&1)||(word(a,AIR)&0x400))return 0;
    return world_roll_slot;
}

static unsigned world_evade_links_ready(void *a)
{
    uptr resource=word(a,0xf18);
    uptr bank=resource?word((void *)resource,0x64):0;
    const WClip *x=w_clip(W_EVADE_OVERHEAD),*r=w_clip(W_EVADE_SPIRIT);
    return world_silk_slot_ready(bank,x->slot,x->length)&&world_silk_slot_ready(bank,r->slot,r->length);
}
#endif

static void world_pay(void *a,WDecision d)
{
    if(d.rank_delta)((void (*)(void *,int))(main_base+0x119ed98))(a,d.rank_delta);
    /* A clear spends the gauge and its ordinary full-gauge timer together. */
    if(d.gauge_clear){put(a,0x2780,0);set_real(a,0x3334,0);}
    if(d.gauge_delta){int next=(int)word(a,0x2780)+d.gauge_delta;put(a,0x2780,next<0?0:next>100?100:(unsigned)next);}
    if(d.gauge_fill)((void (*)(void *,int,int))(main_base+0x2a309c))(a,100,-1);
    if(d.regen_seconds)world_regen=(float)d.regen_seconds;
}
static void world_cleanup(void *a,unsigned keep_hit)
{
    if(!keep_hit)world_close_hit(a);
    world_counter_seen=0;world_detector_clear();
#if ML_WORLD_STYLE_ENHANCED
    world_sacred_pause=0;
#endif
    if(world_bound&&world_bound_actor==(u32)(uptr)a){
        set_real(a,0x50c,1);set_real(a,0x14b0,1);
        for(unsigned i=0;i<4;++i)put(a,0x1100+4*i,0);
    }
    world_bound=0;
}
static float world_motion_speed(void *a,float frame,const WEvent *e)
{
    float speed=w_float(world.source,W_FLOAT_SPEED,frame);
    if(ML_WORLD_STYLE_ENHANCED&&world.move==W_THRUST)return speed*1.4f;
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SMALL||world.move==W_FORESIGHT)return 1.0f;
    if(world.move==W_SHEATHE){
        /* The MOT151 A node applies generic Quick Sheathe until the F77 B
         * node starts. MOT156 is already authored at the Lv3 cadence. */
        if(world.slot!=WORLD_IAI_SHEATHE_FAST_SLOT&&frame<77.f)
            return world_quick_rate(world.sheathe_level);
        float hold=world.slot==WORLD_IAI_SHEATHE_FAST_SLOT?63.f:129.f;
        /* rise_ground_driver exits at hold + 142. Stretch only the wait to 4.5 s. */
        return frame>=hold?142.f/(4.5f*60.f):1.f;
    }
    if(world.move==W_SHEATHE_END)return 1.0f;
    if(world.move==W_SILK&&world.source==W_TEMPERED){
        if(world.tempered_pause>0)return 0;
        return world.rank_paid?1.3f:1.f;
    }
    if(world.move==W_SACRED&&w_sacred_is_step(world.source))
        return WORLD_SACRED_STEP_SPEED;
    if(world.move==W_SACRED&&world.source==W_SACRED_MANUAL&&world_sacred_pause>0)
        return 0;
    if(world.move==W_SACRED&&world.source==W_SACRED_CLOSE)
        return frame>=WORLD_SACRED_QUICK_FRAME
            ?world_sacred_close_rate(world.sheathe_level):1.0f;
    if(world.move==W_SACRED&&world.source==W_SACRED_CHARGE)
        return world_quick_rate(world.sheathe_level);
#endif
    /* Default to World's Quick Sheathe 3 during its flagged start phase:
     * 1 + (1.4 - 1) * wp03_param8b0(0.4). Do not stack GU's skill again. */
    if(world.move==W_SHEATHE&&e&&(e->common2&0x80000u))speed*=1.16f;
    return speed;
}
#if ML_WORLD_STYLE_ENHANCED
enum { RISE_COMBO_THRUST_HIT_ROW=139, RISE_THRUST_SHAPE=13 };
static void (*world_original_attack_begin)(void *,u32,u32,u32);
static unsigned rise_combo_thrust_bound(void *a)
{
    return *(const uint16_t *)((uptr)a+MOTION)==0x524&&world_thrust_route.actor==a&&
        world_thrust_route.area==byte(a,AREA)&&world_thrust_route.bind==bind_generation&&
        bind_actor==a&&world_thrust_route.source==W_ROUTE_THRUST_COMBO;
}
static void rise_attack_begin(void *a,u32 mode,u32 hit,u32 flags)
{
#if ML_WORLD_INPUT_VM
    if(hit==14&&rise_jump_slash_airborne(a))return;
#endif
    unsigned combo=0;
    if(hit==2&&u16(a,STATE)==16&&u16(a,ACTION)==4&&
       (rise_combo_thrust_bound(a)||
        (world_silk_native.actor==a&&world_silk_native.area==byte(a,AREA)&&
         world_silk_native.source==W_ROUTE_THRUST_COMBO&&world_silk_native.from==u16(a,MOTION)))){
        const void *resource=(const void *)(uptr)word(a,0x3198);
        const void *data=resource?(const void *)(uptr)word(resource,0x64):0;
        const void *shape_resource=(const void *)(uptr)word(a,0x319c);
        const void *shapes=shape_resource?(const void *)(uptr)word(shape_resource,0x64):0;
        combo=data&&word(data,0)==0x00504448&&word(data,8)>RISE_COMBO_THRUST_HIT_ROW&&
            shapes&&word(shapes,0)==0x00535448&&word(shapes,8)>RISE_THRUST_SHAPE;
        if(combo)hit=RISE_COMBO_THRUST_HIT_ROW;
    }
    world_original_attack_begin(a,mode,hit,flags);
    if(combo){
        /* The native selector assigns the thrust capsules only to its own row numbers. */
        put(a,0x30a8,RISE_THRUST_SHAPE);
        log_event("rise_combo_thrust_attack",(u32)(uptr)a,hit,(u32)(real(a,FRAME)*1000),bind_generation);
    }
}
#endif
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
    /* Carry native Critical Draw through Sacred release. Only the opening
     * HDP row has the signed marker for Punishing Draw / Sheath Control. */
    unsigned draw=(world.move==W_SMALL && e->hit==84) ||
        (world.move==W_BIG && (e->hit==86 || e->hit==87)) ||
        (world.move==W_SACRED && e->hit>=W_SACRED_UNCHARGED_HIT && e->hit<=W_SACRED_THIRD_HIT);
    uint8_t *weapon=(uint8_t *)((uptr)a+DRAWN);
    unsigned mark=draw && !(*weapon&8);
    if(mark)*weapon|=8;
    ((void (*)(void *,u32,u32,u32))(main_base+0x2b7240))(a,0,hit->hit,0);
    if(mark)*weapon&=~8u;
    if(draw || world.move==W_SACRED)log_event("rise_iai_draw_chain",e->hit,u16(a,0x30b0),byte(a,0x3076),byte(a,0x3079));
    world_attack_id=u16(a,0x3054);world_attack_actor=(u32)(uptr)a;world_attack_owned=1;
    put(a,0x30a8,hit->shape);
    /* Sunbreak RCOL 36 and Iceborne COL 65, before either route spends colour. */
    if(e->hit==W_KICK_TOE || e->hit==MIX_THRUST_COL){
        unsigned rank=word(a,0x3330);
        if(rank>3)rank=0;
        mix_helm_entry_rate=e->hit==W_KICK_TOE?mix_sunbreak_colour[rank]:mix_iceborne_colour[rank];
        *(uint16_t *)((uptr)a+0x3058)=u16(a,0x30bc);
    }
#if ML_WORLD_STYLE_ENHANCED
    /* Both the continuous F76 cut and the directed cut open this contact.
     * Ground continuation and the seven delayed shells share one shout. */
    if((helm||e->hit==W_KICK_HELM_CONTACT)&&!rise_helm_shouted){
        rise_helm_shouted=1;
        rise_hunter_voice(a,20);
    }
    /* Sunbreak IgnoreKijinLv on 170/171/172. GU's attack initializer
     * scales the first MV field by the remaining Spirit colour at 4b7a2c.
     * The second field still holds the raw value from the same HDP row. */
    if(world.move==W_SACRED&&e->hit>=W_SACRED_UNCHARGED_HIT)
        *(uint16_t *)((uptr)a+0x3058)=u16(a,0x30bc);
    if(world.move==W_SILK && world.source==W_SERENE_STRIKE && e->hit==W_SERENE_HIT){
        /* world.rank is captured before the spirit level drops. Keep GU's common modifiers. */
        unsigned rank=world.rank;
        unsigned rate=rank==3?5:rank==2?3:rank==1?2:1;
        *(uint16_t *)((uptr)a+0x3058)=(uint16_t)(u16(a,0x3058)*rate);
    }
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
static unsigned world_kick_helm_carries_contact(unsigned source)
{
    return source==W_KICK_HELM_GLIDE||source==W_KICK_HELM_FALL||source==W_KICK_HELM_LAND;
}

static unsigned world_kick_helm_owns_contact(void *a)
{
    return world_hit==W_KICK_HELM_CONTACT&&world_attack_owned&&
        world_attack_actor==(u32)(uptr)a&&u16(a,0x3054)==world_attack_id;
}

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
    if(!w_imported_dividing_motion(u16(a,MOTION))||u16(a,STATE)!=16||
       u16(a,ACTION)!=WORLD_DIVIDING_ACTION||(int16_t)u16(a,HP)<=0){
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
            rise_pad_play(a,14,PAD_CHARGE);
            world_sacred_charge_audio(a,world.sacred_charge);
            sacred_body_paid(a,world.sacred_charge);
        }
#endif
    }
#endif
#if ML_WORLD_INPUT_VM
    if(d.kind==W_ENTER && d.move==W_GROUND && world.ground_node==1)
        log_event("world_spirit_charge",(u32)(uptr)a,gauge_before,word(a,0x2780),world.spirit_paid);
#endif
    if(d.kind==W_KEEP)return;
    unsigned defer_heading=0;
#if ML_WORLD_STYLE_ENHANCED
    const unsigned from=*(const uint16_t *)((uptr)a+MOTION);
    const unsigned air_landing=from==0x500+LS_FIELD_JUMP_LAND||from==0x500+LS_FIELD_LOW_LAND||
        from==0x500+LS_FIELD_LOW_FINISH||from==0x500+LS_FIELD_MID_LAND;
    if(d.kind==W_ENTER&&d.move==W_DRAW_DOUBLE){
        const unsigned from_travel=u16(a,STATE)==16&&u16(a,ACTION)==235;
        rise_capture_mount(a,0x500+WORLD_DRAW_DOUBLE_SLOT,from_travel,0,from_travel?d.blend:0);
    }
    if(d.kind==W_NATIVE&&d.motion_contract&&d.preserve_heading){
        unsigned lateral_fade=(d.native_action==28||d.native_action==29)&&!rise_sacred_mount_motion(from);
        unsigned tempered_spirit=from==0x500+w_clip(W_TEMPERED)->slot&&
            (d.native_action==26||d.native_action==WORLD_DIVIDING_REQUEST||
             d.native_action==30||d.native_action==WORLD_RECKONING_ACTION);
        unsigned foresight_follow=from==0x500+w_clip(140)->slot;
        /* These attacks can turn the blade substantially on entry.
         * Let the mounts blend over the same interval as the hunter. */
        rise_capture_mount(a,0x500+d.slot,1,d.start,
            (lateral_fade||tempered_spirit||foresight_follow||air_landing)?d.blend:0);
    }
    /* The body settles onto the landing pose during the first blend
     * frames. The equipment handoff follows the root through that change. */
    if(d.kind==W_MOTION&&d.move==W_SILK&&rise_kick_landing_motion(0x500+d.slot))
        rise_capture_mount(a,0x500+d.slot,1,0,0);
    if(d.kind==W_MOTION&&d.move==W_SILK&&world_silk_step_owned&&d.source==W_SAKURA_END)
        rise_capture_mount(a,0x500+d.slot,1,d.start,0);
    /* Move the outgoing mounts with native contact push during the counter bind. */
    if(d.kind==W_MOTION&&d.move==W_SILK&&d.source==W_SERENE_STRIKE)
        rise_capture_mount(a,0x500+d.slot,1,d.start,0);
    if(d.kind==W_MOTION&&d.move==W_SCROLL_SWAP&&w_swap_is_evade(d.source))
        rise_capture_mount(a,0x500+d.slot,1,0,d.blend);
    const unsigned from_serene_strike=from==0x500+w_clip(W_SERENE_STRIKE)->slot;
    if(d.kind==W_ENTER&&d.move==W_SCROLL_SWAP&&
       (from==0x500+w_clip(W_SERENE_WAIT)->slot||from_serene_strike))
        rise_capture_mount(a,0x500+d.slot,1,d.start,d.blend);
    /* Capture before the new heading affects the outgoing mount poses. */
    const unsigned ground_sheathe_entry=from==0x52e||from==0x524||
        (from==0x527&&d.move==W_SHEATHE);
    const unsigned iai_sheathe=rise_iai_spirit_motion(from)&&u16(a,ACTION)==w_action(W_BIG);
    defer_heading=d.kind==W_ENTER&&(air_landing||ground_sheathe_entry||iai_sheathe)&&(d.move==W_SHEATHE||d.move==W_SACRED);
    if(d.kind==W_ENTER&&(d.move==W_SHEATHE||d.move==W_SACRED)&&
       (air_landing||iai_sheathe||from==0x500+w_clip(140)->slot))
        rise_capture_mount(a,0x500+d.slot,1,d.start,d.blend);
    if(defer_heading&&ground_sheathe_entry){
        defer_heading=2;
        rise_capture_mount_at_root(a,0x500+d.slot,1,d.start,8.f,1);
    }
    if(d.kind==W_PUT_AWAY&&air_landing&&!d.native_action)
        rise_capture_mount(a,WORLD_RISE_SHEATHE_MOTION,1,0,d.blend);
    /* Roll exits into Silkbinds and scroll swap blend the hunter for ten frames. */
    if(d.kind==W_ENTER&&d.blend&&(d.move==W_SILK||d.move==W_SCROLL_SWAP)&&
       from>=0x500+RISE_ROLL_FRONT_SLOT&&from<=0x500+RISE_ROLL_BACK_SLOT)
        rise_capture_mount(a,0x500+d.slot,1,d.start,d.blend);
    if(d.kind==W_NATIVE&&d.motion_contract&&d.native_action==25&&d.slot==37&&
       from>=0x500+RISE_ROLL_FRONT_SLOT&&from<=0x500+RISE_ROLL_RIGHT_SLOT)
        rise_capture_mount(a,0x525,1,d.start,d.blend);
    const unsigned followup_thrust=rise_combo_thrust_bound(a);
    if(d.kind==W_ENTER&&d.move==W_SCROLL_SWAP&&followup_thrust)
        rise_capture_mount(a,0x500+d.slot,1,0,d.blend);
    /* Keep the outgoing mounts through the same blend as the hunter.
     * A side roll can cross a half-turn during this transition. */
    if(d.kind==W_ROLL&&d.slot>=RISE_ROLL_FRONT_SLOT&&d.slot<=RISE_ROLL_BACK_SLOT){
        const unsigned harvest=from==0x500+w_clip(W_HARVEST)->slot;
        if(harvest||rise_iai_spirit_motion(from)||from_serene_strike||followup_thrust||
           rise_kick_landing_motion(from)||from==LS_NATIVE_AIR_SPIRIT_LAND_MOTION)
            rise_capture_mount(a,0x500+d.slot,1,0,harvest?10.f:d.blend);
    }
#endif
#if ML_WORLD_STYLE_ENHANCED
    if(d.kind==W_IDLE&&u16(a,STATE)==16&&
       u16(a,ACTION)==w_action(W_BIG)&&rise_iai_spirit_motion(from)){
        unsigned frame=(unsigned)real(a,FRAME);
        unsigned facing=u16(a,HEADING);
        world_iai_idle_heading=facing;
        log_event("rise_iai_exit_facing",(u32)(uptr)a,from,frame,facing);
    }
#endif
    world_idle_actor=0;
    if(d.kind==W_IDLE && world_bound && world_bound_actor==(u32)(uptr)a){
        world_idle_actor=a;world_idle_motion=u16(a,MOTION);world_idle_epoch=byte(a,AREA);
    }
    unsigned loop=d.kind==W_NATIVE&&
        ((d.native_action==25&&(u16(a,MOTION)==0x569||u16(a,MOTION)==0x570))||(d.native_action==4&&u16(a,MOTION)==0x56b));
    world_loop_actor=loop?(u32)(uptr)a:0;
    if(loop){world_loop_epoch=byte(a,AREA);world_loop_action=d.native_action;world_loop_facing=d.heading;}
    world_r_gate.active=0;
    const unsigned keep_silk_step=world_silk_step_owned&&d.kind==W_MOTION&&d.move==W_SILK;
    if(!keep_silk_step&&(d.kind!=W_ENTER||d.move<W_RISE||d.move>W_DOWN))world_physics_end(a);
    if(d.kind==W_ENTER){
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
    unsigned keep_hit=0;
#if ML_WORLD_STYLE_ENHANCED
    /* MOT134/158 have no hit initialization. Both MOT135 landing nodes
     * delete work 2 at F20. Keep the air blade's target ledger intact. */
    keep_hit=d.kind==W_MOTION&&d.move==W_SILK&&world_kick_helm_carries_contact(d.source)&&
        world_kick_helm_owns_contact(a);
#endif
    world_cleanup(a,keep_hit);ml_reset(&controller);
#if ML_WORLD_STYLE_ENHANCED
    if(d.kind!=W_MOTION || d.move!=W_SACRED || d.source!=W_SACRED_AUTO)
        sacred_contact.actor=0;
#endif
    ++submitting;
    if(d.kind==W_ENTER||d.kind==W_MOTION){
        log_event("world_source_transition",(u32)(uptr)a,w_source(u16(a,MOTION)),d.source,(u32)(real(a,FRAME)*1000));
        world_entry_blend=d.motion_contract?d.blend:world_iai_blend(d.source,w_source(u16(a,MOTION)),real(a,FRAME));
        world_entry_start=d.motion_contract?d.start:0;world_entry_speed=d.motion_contract?d.speed:1;
        world_entry_defer_heading=defer_heading;
        if(!defer_heading){put(a,HEADING,d.heading);put(a,TARGET,d.heading);}
#if ML_WORLD_STYLE_ENHANCED
        const unsigned sheathe_follow=(d.move==W_SHEATHE||d.move==W_SACRED)&&
            ((u16(a,STATE)==16&&u16(a,ACTION)==w_action(W_SILK)&&u16(a,MOTION)==0x500+w_clip(W_SAKURA_END)->slot)||
             w_round_recovery(u16(a,STATE),u16(a,ACTION),u16(a,MOTION)));
        if(d.kind==W_ENTER&&(d.move==W_DRAW_DOUBLE||d.source==W_IAI_REDRAW||sheathe_follow)&&!(byte(a,DRAWN)&1))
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
        /* A source edge with authored aim applies it at the incoming
         * bind. Suppress GU's pre-bind turn while the old pose is live. */
        if(d.preserve_heading)flags=0;
        if(d.native_action==WORLD_DIVIDING_REQUEST){
            flags=0;
            world_dividing.actor=a;
            world_dividing.slot=d.dividing_step?WORLD_DIVIDING_STEP_SLOT:WORLD_DIVIDING_STILL_SLOT;
        }
        if(d.source==W_ROUTE_EVADE_GAIT){
            ml_ls_queue_evade_gait((u32)(uptr)a,d.slot,d.start,d.blend);
        }else if(d.motion_contract){
            world_silk_native.actor=a;
            world_silk_native.area=byte(a,AREA);
            world_silk_native.from=u16(a,MOTION);
            world_silk_native.slot=d.slot;
            world_silk_native.start=d.start;
            world_silk_native.blend=d.blend;
            world_silk_native.source=d.source;
            world_silk_native.preserve_heading=d.preserve_heading;
            world_silk_native.heading=d.heading;
            world_silk_native.prepaid_gauge=d.prepaid_gauge;
            if(d.native_action==WORLD_DIVIDING_REQUEST)world_dividing.slot=d.slot;
        }
        if(d.native_action==26&&w_spirit_two(u16(a,STATE),u16(a,ACTION),u16(a,MOTION)))flags=0x1000;
#endif
        if((d.native_action==16||d.native_action==17)&&(u16(a,MOTION)==0x569||u16(a,MOTION)==0x56b)){
            /* Preserve the observed native solo-R request's turn flags.
             *2ab670 consumes1000/8000 differently when adjusting heading. */
            flags=0x1000;
            log_event("world_chord_solo",(u32)(uptr)a,d.native_action,flags,0);
        }
#if ML_WORLD_STYLE_ENHANCED
        if(!d.preserve_heading)
#endif
        {put(a,HEADING,d.heading);put(a,TARGET,d.heading);}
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
        unsigned common=0,target=d.heading;
#if ML_WORLD_STYLE_ENHANCED
        common=d.source==W_ROUTE_COMMON_ROLL;
        if(d.source==W_ROUTE_EVADE_GAIT_ROLL)target=d.turn_heading;
#endif
        if(d.slot)world_back_roll_arm(a,d.heading,target,d.slot,d.blend,common);
        put(a,HEADING,d.heading);put(a,TARGET,d.heading);
        virtual_request(a,1,d.native_action?d.native_action:6,12);
    }else if(d.kind==W_PUT_AWAY){
        /* Native state owns the weapon flag, sockets and end transition. */
#if ML_WORLD_STYLE_ENHANCED
        if(d.move!=W_SCROLL_SWAP&&!d.native_action){
            unsigned reckoning=u16(a,ACTION)==WORLD_RECKONING_ACTION;
            world_iai_put_away.actor=a;
            world_iai_put_away.epoch=byte(a,AREA);
            world_iai_put_away.rate_set=world_iai_put_away.x_held=world_iai_put_away.redraw=0;
            world_iai_put_away.blend=d.blend>2?d.blend-2:6;
            if(reckoning)log_event("world_reckoning_sheathe",(u32)(uptr)a,u16(a,MOTION),(u32)real(a,FRAME),0);
        }
#endif
        virtual_request(a,1,d.native_action?d.native_action:2,0);
    }
    else if(d.kind==W_IDLE){
        ((void (*)(void *,u32,u32,u32,u32,u32,u32))(main_base+0x2b6e94))(a,0,0,0,0,0,0);
#if ML_WORLD_STYLE_ENHANCED
        if(world_iai_idle_heading<0x10000){
            ml_ls_iai_idle_commit((u32)(uptr)a);
            put(a,HEADING,world_iai_idle_heading);put(a,TARGET,world_iai_idle_heading);
            world_iai_idle_heading=0x10000;
        }
#endif
    }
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
            if(world_silk_ground()){
                /* Let native gravity reach the lower tread while the move
                 * retains its cast/recovery clock and its queued command. */
                if(!world_air_owner(a)){
                    world_take_air(a);
                    world_silk_step_owned=1;
                    set_real(a,0x1014,-4);
                    set_real(a,0x1024,-3);
                    const unsigned sakura=world.source>=W_SAKURA_DRAW&&world.source<=W_SAKURA_END;
                    log_event(sakura?"world_sakura_step":"world_kick_step",
                        (u32)(uptr)a,(u32)(drop*100),world.source,(u32)real(a,FRAME));
                }
                return 1;
            }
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
        }
#endif
    }
#if ML_WORLD_INPUT_VM
    unsigned attack=state==16&&w_guild_attack(action);
    /* Native stick+B uses side rolls 13/14 before the combo VM runs. */
    unsigned roll=state==1&&(action==6||action==13||action==14);
#if ML_WORLD_STYLE_ENHANCED
    if(!world.move&&attack&&(byte(a,DRAWN)&1)&&!(word(a,AIR)&0x400)&&
       (u16(a,STATE)==1||u16(a,STATE)==2)&&u16(a,ACTION)<=5&&world_ready(a)&&
       held==(ML_R|ML_X))return 1;
    if(!world.move && (rise_step_kind(a)||rise_evade_step(a,0)) &&
       (state==16 || roll || (state==1&&(action==2||action==3))))return 1;
    if(!world.move&&rise_ledge_air(a)&&state==16)return 1;
    if(!world.move&&rise_ledge_landing(a)&&
       (state==16||roll||(state==1&&action==0)||(state==2&&action==0)))return 1;
    /* Once a Rise move is bound its source command table owns its next
     * attack or evade. GU can otherwise submit its shorter combo early. */
    /* GU also offers action 41 (Rising Slash) out of its native evade.
     * The owning Rise clock dispatches attacks, sheathing and the front reroll. */
    if(!world.move&&((state==16&&(attack||action==41))||roll||(state==1&&action==2))&&
       world_drawn_evade_slot(a)&&world_evade_links_ready(a))return 1;
    if(!world.move && world_ready(a) && !(word(a,AIR)&0x400) &&
       w_rise_ground_state(u16(a,STATE),u16(a,ACTION),u16(a,MOTION),u16(a,0x250c))){
        if(attack||roll||(state==16&&(action==WORLD_DIVIDING_REQUEST||action==WORLD_RECKONING_ACTION)))return 1;
        if(state==1&&action==2&&held==ML_Y&&u16(a,ACTION)==WORLD_RECKONING_ACTION)return 1;
        return 0;
    }
    if(!world.move&&state==2&&action==0&&world_drawn_evade_slot(a)&&
       world_evade_links_ready(a)&&ml_ls_evade_gait_ready((u32)(uptr)a))return 1;
    if(!world.move&&state==1&&(action==2||action==3)&&ml_ls_drawn_evade_gait((u32)(uptr)a))return 1;
    if(!world.move&&(attack||roll)&&(ml_ls_drawn_attacks_active((u32)(uptr)a)||
       ml_ls_drawn_walk_stopping((u32)(uptr)a)))return 1;
#endif
    if(world.move){
        unsigned put_away=ML_WORLD_STYLE_ENHANCED&&state==1&&action==2;
        if((attack||roll||put_away||(state==1&&action==0)) &&
           u16(a,STATE)==16 && u16(a,ACTION)==w_action(world.move))return 1;
        world_physics_end(a);
        world_commit(a,w_leave(&world));world_cleanup(a,0);
        world.controls=(WControls){0};
        log_event("world_interrupt",(u32)(uptr)a,state,action,0);
        return 0;
    }
    if(ML_WORLD_STYLE_ENHANCED)return 0;
    if(world_r_gate.active&&(!attack||action!=world_r_gate.action))world_r_gate.active=0;
    if(!(attack||roll)||!(byte(a,DRAWN)&1)||
       (word(a,AIR)&0x400)||!world_ready(a))return 0;
    unsigned source=w_guild_source(u16(a,STATE),u16(a,ACTION),u16(a,MOTION));
    if(!source||(ML_WORLD_STYLE_ENHANCED&&source==1))return 0;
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
        for(unsigned i=ML_WORLD_STYLE_ENHANCED?1u:0u;i<(source==1?1u:3u);++i){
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
    if(partner==ML_X&&!ML_WORLD_STYLE_ENHANCED)input=WI_THRUST;
    else if(partner==ML_A)input=WI_FORESIGHT;
    else if(partner==ML_B)input=WI_SHEATHE;
    else return 0;
    return event && (partner==ML_A?w_foresight_stage(source,event):((event->input[input.word]>>input.shift)&3));
#else
    if(world.move){
        if((state==1&&action<=14)||state==2||state==16)return 1;
        world_commit(a,w_leave(&world));world_cleanup(a,0);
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
#if ML_WORLD_INPUT_VM && !ML_WORLD_STYLE_ENHANCED

static unsigned world_try_hunter_art(void *a,const WObservation *o)
{
    if(!world_bound||!o->alive||!o->grounded||
       o->base.native_action!=w_action(world.move)||o->base.motion!=0x500+world.slot||
       !w_private(o->state,o->base.native_action)||word(a,0x24a8))return 0;

    unsigned recovery=0;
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
    *latched=0;put(a,0x24a8,(u32)(uptr)table);
    ((u32 (*)(void *))(main_base+0x2e9d54))(a);
    if(word(a,0x24a8)==(u32)(uptr)table){
        put(a,0x24a8,0);*latched=saved;
    }
    if(u16(a,STATE)==16&&u16(a,ACTION)==o->base.native_action){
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
        speed=world_motion_speed(a,world_entry_start,w_event(world.source,world_entry_start));
#if ML_WORLD_STYLE_ENHANCED
    if(world.slot>=256)world.slot=ml_ls_private_motion((u32)(uptr)a,world.slot);
    if(world.source==W_TEMPERED_THRUST_UPPER)
        rise_capture_mount(a,0x500+world.slot,1,world_entry_start,world_entry_blend);
    /* Private moves bypass layer_hook, including its landing handoff. */
    if(*(const uint16_t *)((uptr)a+MOTION)==LS_NATIVE_AIR_SPIRIT_LAND_MOTION)
        rise_capture_mount(a,0x500+world.slot,1,world_entry_start,6.f);
#endif
    float blend=world_entry_blend>2?world_entry_blend-2:0;
    /* A two-frame source blend would become an immediate cut after
     * subtracting GU's padding. Use its shortest nonzero blend instead. */
    if(world_entry_blend>0&&blend==0)blend=1;
    if(world_entry_defer_heading){
        /* The new action can be registered one update before its layer.
         * Turn on the layer bind so the old landing pose stays in place. */
#if ML_WORLD_STYLE_ENHANCED
        if(world_entry_defer_heading==2){
            world.turn_origin=u16(a,HEADING);
            world.turn_delta=ml_heading_delta(world.heading,world.turn_origin);
            world.turn_duration=world.turn_delta?14.f:0.f;
            if(ml_ls_evade_step_pose((u32)(uptr)a,0x500+world.slot,world_entry_start,8.f,1))blend=0;
        }else {
            put(a,HEADING,world.heading);put(a,TARGET,world.heading);
            if(rise_iai_spirit_motion(u16(a,MOTION))){
                if(ml_ls_iai_idle_pose((u32)(uptr)a,0x500+world.slot,world_entry_start,
                    world_sin(world.heading),world_sin(world.heading+16384)))blend=0;
            }else if(ml_ls_evade_step_pose((u32)(uptr)a,0x500+world.slot,world_entry_start,8.f,0))blend=0;
        }
#else
        put(a,HEADING,world.heading);put(a,TARGET,world.heading);
#endif
        world_entry_defer_heading=0;
    }
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SCROLL_SWAP&&w_swap_is_evade(world.source)&&
       u16(a,MOTION)==0x500+w_clip(W_SWAP_SHEATHED)->slot&&
       ml_ls_evade_step_pose((u32)(uptr)a,0x500+world.slot,world_entry_start,8.f,0))blend=0;
    if(world.move==W_SACRED&&world.source==W_SACRED_MANUAL&&
       u16(a,MOTION)==0x500+WORLD_SACRED_FIRST_SLOT&&
       ml_ls_evade_step_pose((u32)(uptr)a,0x500+world.slot,world_entry_start,6.f,0))blend=0;
#endif
    original_layer(a,0,5000+world.slot,world_entry_blend>0?0x81:0,blend,world_entry_start,speed);
#ifdef RISE_SE_TEMPERED_START
    rise_audio_native_motion=5000+world.slot;rise_audio_start=world_entry_start;
    ++rise_audio_generation;
#endif
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SILK&&world_kick_helm_carries_contact(world.source)&&
       world_kick_helm_owns_contact(a)&&(byte(a,0x3051)&1)){
        /* Rebind work 2 to the new motion token. GU would otherwise expire
         * it at the next collision update, before the source F20 deletion. */
        u32 motion=((u32 (*)(void *))(main_base+0x53a058))(a);
        ((void (*)(void *,u32,u32,u32,u32))(main_base+0x1696c4))(
            (void *)((uptr)a+0x3020),motion,0,0,0);
    }
    if(world.move==W_SACRED||world.move==W_SCROLL_SWAP||world.move==W_SILK){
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
    /* Check Challenge Sheath once on entry, as GU does on action 1:2. */
    if((world.move==W_SHEATHE || (world.move==W_SACRED && world.source==W_SACRED_CLOSE)) &&
       u16(a,STATE)==16 && u16(a,MOTION)==0x500+world.slot)
        ((void (*)(void *))(main_base+0x2ac990))(a);
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SCROLL_SWAP&&u16(a,MOTION)==0x500+world.slot){
#ifdef RISE_SE_TEMPERED_START
        if(world.swap_page&&w_swap_is_start(world.source))rise_swap_audio_begin(a);
#endif
        unsigned automatic=world_redirection_actor==a && world.source==W_SWAP_EVADE_BACK;
        if(sv.actor==a){sv.page=world.swap_page;sv.aiki=automatic?15:0;}
        world_redirection_actor=0;
        if(world_scroll_apply(a,world.swap_page))rise_hunter_voice(a,3);
        world.swap_page=0;
        if(w_swap_is_evade(world.source)){
            /* The four Sunbreak evade nodes enter weapon-on status even
             * when reached from the sheathed swap. */
            unsigned was_sheathed=!(byte(a,DRAWN)&1);
            if(was_sheathed)
                ((void (*)(void *,unsigned))(main_base+0x2a2560))(a,1);
            if(!automatic)world_evade_spend(a,WORLD_SWAP_EVADE_STAMINA);
        }
    }else if(world.move==W_SILK&&u16(a,MOTION)==0x500+world.slot){
        if(world.source==W_TEMPERED)world_wire_spend(a,1,360);
        if(world.source==W_SERENE_WAIT)world_wire_spend(a,2,600);
        if(world.source==W_SAKURA_DRAW)world_wire_spend(a,1,2200);
        if(world.source==W_SAKURA_END)((void (*)(void *,unsigned))(main_base+0x2a2560))(a,0);
        if(world.source==W_KICK_DRAW)world_wire_spend(a,1,1920);
        if(world.source==W_HARVEST&&world_wire_spend(a,2,600))world_harvest_begin(a);
    }else if(world.move==W_SACRED&&w_sacred_is_step(world.source)&&u16(a,MOTION)==0x500+world.slot)
        world_evade_spend(a,WORLD_SACRED_STEP_STAMINA);
#endif
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
    if(world.move==W_RISE||(world.move==W_SILK&&world.source==W_KICK_HELM_RISE))rise_helm_shouted=0;
    world_audio_begin(a);
#endif
#if ML_WORLD_STYLE_ENHANCED
    rise_sacred_dust_emitted=0;
#endif
    world_fx_begin(a);std_begin(a);
    world_detector_begin(a);
    log_event("world_bound",(u32)(uptr)a,world.move,u16(a,MOTION),word(a,0x1c));
    if(world.move==W_GROUND)log_event("world_ground_phase",(u32)(uptr)a,world.source,
        world.ground_node,(u32)(real(a,FRAME)*1000));
    return 1;
}
#if ML_WORLD_STYLE_ENHANCED
typedef struct {unsigned open,pre,end;} ScrollAttackWindow;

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

static unsigned world_scroll_context(void *a,float request,ScrollAttackWindow *attack,unsigned silk)
{
    unsigned state=u16(a,STATE),action=u16(a,ACTION),motion=u16(a,MOTION);
    if(world.move){
        if(!world_bound||world.actor!=(u32)(uptr)a||world.epoch!=byte(a,AREA)||
           state!=16||action!=w_action(world.move)||motion!=0x500+world.slot)return 0;
        if(world.move==W_SACRED)return SCROLL_FROM_SACRED;
        switch(world.move){
        case W_SCROLL_SWAP:
            if(silk){
                if(world.source==W_SWAP_DRAWN)*attack=(ScrollAttackWindow){70,WORLD_SWAP_FOLLOW_BUFFER};
                else if(w_swap_is_evade(world.source))*attack=(ScrollAttackWindow){WORLD_SWAP_EVADE_FOLLOW,WORLD_SWAP_FOLLOW_BUFFER};
            }
            break;
        case W_FORESIGHT:
            /* Cmd196 and the equipped Wirebug commands. The return cut
             * has its own buffer after the middle cancel expires. */
            if(world.source==140){
                if(request>=78)*attack=(ScrollAttackWindow){88,10};
                else if(request<53)*attack=(ScrollAttackWindow){38,20,52};
            }
            break;
        case W_SMALL:
            if(world.source==307)*attack=(ScrollAttackWindow){52,5}; /* Rise 154 */
            break;
        case W_BIG:
            if(world.source>=308&&world.source<=311)*attack=(ScrollAttackWindow){76,10}; /* Rise 155 */
            break;
        case W_SILK:
            if(world.source==W_KICK_HELM_LAND)
                *attack=(ScrollAttackWindow){world.kick_helm_directed?44:50,10};
            else *attack=(ScrollAttackWindow){w_silk_recovery_frame(world.source,world.counter_success),
                world.source==W_SERENE_WAIT?20:10};
            break;
        case W_DRAW_DOUBLE:*attack=(ScrollAttackWindow){60,5};break; /* Rise 125 */
        case W_GROUND:*attack=world_scroll_ground_window(world.source,action);break;
        }
    }else if((state==1||state==2)&&action<=5){
        if(ml_ls_drawn_evade_gait((u32)(uptr)a)){
            *attack=(ScrollAttackWindow){15,15,0};
            return SCROLL_FROM_ATTACK;
        }
        return SCROLL_FROM_IDLE;
    }else if(byte(a,DRAWN)&1){
        if((state==4&&(action==2||action==3))||(state==2&&action==21)){
            static const ScrollAttackWindow ledge_windows[]={
#define LEDGE_WINDOW(kind,open,pre) [kind]={open,pre,0},
                RISE_LEDGE_WINDOWS(LEDGE_WINDOW)
#undef LEDGE_WINDOW
            };
            *attack=ledge_windows[rise_ledge_landing(a)];
        }else if(state==16){
            unsigned landing=rise_air_spirit_landing(a);
            if(!landing)landing=w_rise_air_landing(action,motion);
            if(action==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion))
                *attack=(ScrollAttackWindow){40+w_dividing_recovery_offset(motion),16};
            else if(landing)
                *attack=(ScrollAttackWindow){w_rise_air_landing_open(landing)+w_rise_air_landing_offset(landing,motion),10};
            else *attack=world_scroll_ground_window(w_guild_source(state,action,motion),action);
        }else if(state==1){
            /* Cmd37, Cmd38 and Cmd196 share the drawn roll's source window.
             * These clips can use action 6 for all four directions in GU. */
            unsigned evade=world_drawn_evade_slot(a);
            if(evade)
                *attack=(ScrollAttackWindow){evade==RISE_ROLL_FRONT_SLOT?32:
                    evade==RISE_ROLL_BACK_SLOT?60:43,10,0};
            else if(action==6&&motion==28)*attack=(ScrollAttackWindow){32,10,0};
            else if(action==6&&motion==WORLD_BACK_ROLL_MOTION)*attack=(ScrollAttackWindow){60,10,0};
            else if((action==13||action==14)&&(motion==0x50c||motion==0x50d))
                *attack=(ScrollAttackWindow){43,10,0};
        }
    }
    return attack->open?SCROLL_FROM_ATTACK:0;
}

#include "world_silk_input.inc"

static unsigned world_scroll_stage(unsigned context,ScrollAttackWindow attack,float request,float now)
{
    if(context==SCROLL_FROM_SACRED)return w_sacred_scroll_stage(&world,request,now);
    if(context==SCROLL_FROM_IDLE)return 2;
    if(context!=SCROLL_FROM_ATTACK||request<attack.open-attack.pre||
       (attack.end&&now>=(float)attack.end+1.f))return 0;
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
    const float frame=real(a,FRAME);
    const unsigned context=world_scroll_context(a,frame,&attack,0);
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
    const unsigned context=world_scroll_context(a,world_scroll.request_frame,&attack,0);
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

static unsigned world_sheathe_redraw(void *a,const MLObservation *b,float start,float blend)
{
    uptr resource=word(a,0xf18);
    uptr bank=resource?word((void *)resource,0x64):0;
    const WClip *clip=w_clip(W_IAI_REDRAW);
    world_refresh_settings(a);
    if(!world_ready(a)||(!world_book_double_draw(world_settings_active,world_scroll.blue)&&
                        !world_silk_slot_ready(bank,clip->slot,clip->length)))return 0;
    WObservation o={.base=*b,.state=1,.blue_scroll=world_scroll.blue,.setting_changes=world_settings_active};
    o.rank=((unsigned (*)(void *))(main_base+0x119ed80))(a);
    WDecision d=w_iai_redraw(&world,&o);
    d.start=start;
    d.blend=blend;
    if(b->native_action==235&&d.source==W_IAI_REDRAW)rise_capture_mount(a,0x500+d.slot,1,start,blend);
    if(world_iai_put_away.actor==a)world_iai_put_away.actor=0;
    world_commit(a,d);
    w_input_finish(&world,&o,d);
    world_bind_pending(a,b->magnitude);
    return 1;
}

static unsigned world_iai_put_away_step(void *a,const MLObservation *b)
{
    if(world_iai_put_away.actor!=a)return 0;
    if(!world_iai_put_away_active(a)){
        world_iai_put_away.actor=0;
        return 0;
    }
    if(b->motion!=WORLD_RISE_SHEATHE_MOTION)return 0;
    const float rate=WORLD_RISE_QUICK_SHEATHE_3;
    if(!world_iai_put_away.rate_set){
        world_iai_put_away.rate_set=1;
        log_event("world_iai_sheathe_rate",b->actor,(u32)(rate*1000),0,0);
    }
    float frame=b->animation_frame;
    unsigned x=b->held&ML_X;
    unsigned grounded=!(word(a,AIR)&0x400);
    /* atk_300: Cmd21 F50/F60 through F64, then atk_start at F8. */
    if(grounded&&b->held==ML_X&&!world_iai_put_away.x_held&&frame>=50&&frame<65)
        world_iai_put_away.redraw=1;
    world_iai_put_away.x_held=x;
    if(frame>=65||!grounded)world_iai_put_away.redraw=0;
    if(world_iai_put_away.redraw&&frame>=60&&world_sheathe_redraw(a,b,8,4))return 1;
    /* The directional exit belongs to the sheathing clock. */
    if(frame<66||b->magnitude<50||!grounded){
        set_real(a,0x14b0,rate);
        set_real(a,0x50c,rate);
        return 0;
    }
    world_iai_put_away.actor=0;
    ++submitting;virtual_request(a,1,0,0);--submitting;
    return u16(a,ACTION)!=2||u16(a,STATE)!=1;
}

static struct {
    void *actor;
    unsigned generation,sample,held,pending,wire;
} moving_sheathe_input;

static void moving_sheathe_track(void *a,unsigned generation,unsigned sample,unsigned buttons)
{
    if(moving_sheathe_input.actor==a&&moving_sheathe_input.generation==generation)return;
    moving_sheathe_input.actor=a;
    moving_sheathe_input.generation=generation;
    moving_sheathe_input.sample=sample;
    moving_sheathe_input.held=buttons;
    moving_sheathe_input.pending=moving_sheathe_input.wire=0;
}

static unsigned moving_sheathe_wire(void *a,unsigned kind,float frame)
{
    if(kind>2||!rise_moving_sheathe_bound(a))return 0;
    moving_sheathe_track(a,bind_generation,sample_sequence,held);
    if(frame>=60.f)moving_sheathe_input.wire=kind+1;
    return 1;
}

static unsigned world_moving_sheathe_step(void *a,const MLObservation *b)
{
    if(!rise_moving_sheathe_bound(a)||word(a,AIR)&0x400){
        if(moving_sheathe_input.actor==a)moving_sheathe_input.actor=0;
        return 0;
    }
    const float frame=b->animation_frame;
    moving_sheathe_track(a,b->bind_generation,b->sample_sequence,b->held);
    if(moving_sheathe_input.sample!=b->sample_sequence){
        unsigned fresh=b->held&~moving_sheathe_input.held;
        moving_sheathe_input.sample=b->sample_sequence;
        moving_sheathe_input.held=b->held;
        if(frame>=60.f&&((b->held==ML_X&&(fresh&ML_X))||(b->held==ML_B&&(fresh&ML_B))))
            moving_sheathe_input.pending=b->held;
    }
    if(frame<60.f)return 0;
    unsigned move=b->magnitude>=50,button=moving_sheathe_input.pending,wire=moving_sheathe_input.wire;
    if(!move&&frame<64.f)return 0;
    /* A wire face can still be resolving the shared four-frame chord
     * window. Keep the source binding alive until that input is decided. */
    if(!move&&!wire&&button!=ML_B&&rise_chord.actor==a&&rise_chord.single&&
       rise_chord.binding==b->bind_generation&&rise_chord.frame>=60.f)return 0;
    /* Dash and run edges precede the F64 action edges in wp_off_move.
     * A neutral exit goes through the already imported CommonTree run stop. */
    unsigned action=move?ml_ls_sheathe_run((u32)(uptr)a):(button||wire)?0:3;
    ++submitting;
    unsigned exited=ml_ls_finish_moving_sheathe((u32)(uptr)a,action);
    --submitting;
    if(!exited)return 0;
    moving_sheathe_input.actor=0;
    if(!move&&button==ML_B)virtual_request(a,1,6,12);
    else if(!move&&wire)rise_travel_start(a,wire-1,frame);
    else if(!move&&button==ML_X&&!world_sheathe_redraw(a,b,0,10))virtual_request(a,16,3,0);
    return 1;
}
#endif
#include "std_follow_clock.inc"
static unsigned world_update(void *a,const MLObservation *b)
{
#if ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
    rise_pad_motion_tick(a);
    shake_frame(a);
    world_rise_audio_tick(a);
#ifdef RISE_SE_TEMPERED_START
    rise_swap_audio_tick(a,b);
#endif
#endif
#if ML_WORLD_STYLE_ENHANCED
    if(rise_normal_sheathe(a,b->motion)){
        set_real(a,0x50c,WORLD_RISE_QUICK_SHEATHE_3);
        set_real(a,0x14b0,WORLD_RISE_QUICK_SHEATHE_3);
    }
    if(world_iai_put_away_step(a,b))return 1;
    if(world_moving_sheathe_step(a,b))return 1;
#endif
    if(world_back_roll_actor==a){
        if(u16(a,STATE)==1&&b->native_action==world_back_roll_action&&b->motion==0x500+world_roll_slot&&
           world_back_roll_epoch==byte(a,AREA)){
            set_real(a,0x14b0,world_back_roll_rate);
            set_real(a,0x50c,world_back_roll_rate);
#if ML_WORLD_STYLE_ENHANCED
            if(world_roll_origin!=world_roll_target&&b->animation_frame>=0.f){
                float t=b->animation_frame/10.f;
                if(t>1.f)t=1.f;
                int delta=ml_heading_delta(world_roll_target,world_roll_origin);
                unsigned heading=(world_roll_origin+(int)(delta*t*t*(3.f-2.f*t)))&65535u;
                put(a,HEADING,heading);put(a,TARGET,heading);
                if(t==1.f)world_roll_origin=world_roll_target;
            }
#endif
        }else world_back_roll_end(a);
    }
    world_loop_heading(a);
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
    world_audio_tick(a);
#endif
#if ML_WORLD_STYLE_ENHANCED
    rise_sacred_step_dust(a);
#endif
    world_fx_tick(a);std_tick(a);
    WObservation o={.base=*b,.state=u16(a,STATE),.previous_weapon_action=u16(a,0x250c),.drawn=byte(a,DRAWN)&1,
        .alive=(int16_t)u16(a,HP)>0,.grounded=!(word(a,AIR)&0x400),
        .rank=((unsigned (*)(void *))(main_base+0x119ed80))(a),.resources_ready=world_ready(a)};
#if ML_WORLD_STYLE_ENHANCED
    world_wire_tick(a,b->simulation_delta);

    o.air_spirit_landing=rise_air_spirit_landing(a);
    if(world_back_roll_actor==a)o.base.heading=u16(a,HEADING);
    o.scroll_redirection=world_redirection_actor==a && world_redirection_generation==bind_generation &&
        world.move==W_SCROLL_SWAP && w_swap_is_start(world.source);
    unsigned sacred_owner=world.move==W_SACRED;
    if(sacred_owner&&(world.source==W_SACRED_RELEASE||world.source==W_SACRED_FINISH)){
        uptr resource=word(a,0xf18);
        uptr bank=resource?word((void *)resource,0x64):0;
        const WClip *link=w_clip(W_SACRED_DIVIDING_LINK);
        o.sacred_dividing_link_ready=world_silk_slot_ready(bank,link->slot,link->length);
    }
    world_refresh_settings(a);
    /* The stock buff query for Hunter Art IDs 98–100 and spirit subtraction
     * both test this remaining duration. The ordinary full gauge uses 0x3334. */
    o.blue_scroll=world_scroll.blue;
    o.setting_changes=world_settings_active;
    o.unhinged_spirit=0;
    o.stamina=real(a,0x13e0);
#endif
    o.contact=world_contact(a);o.counter=world_counter_seen;
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SILK&&silk_contact_bind&&silk_contact_bind==bind_generation)o.contact=1;
#endif
    /* These aerial actions use floor contact in place of the AIR ground bit. */
    unsigned aerial_spirit=o.state==16&&
        (b->motion==0x598||(b->native_action>=72&&b->native_action<=75&&
                           b->motion>=0x599&&b->motion<=0x59c));
#if ML_WORLD_STYLE_ENHANCED
    aerial_spirit|=o.air_spirit_landing!=0;
#endif
    if(world_air_owner(a)||aerial_spirit)
        o.grounded=real(a,0x44)<=real(a,0x10f0)+1&&real(a,0x1014)<=0;
    if(o.contact&&!world_contact_seen){
        if(world_hit==MIX_THRUST_COL&&o.alive){
            mix_thrust_gain(a);
            o.base.gauge=word(a,0x2780);
        }
        world_contact_seen=1;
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
        world_physics_end(a);world_cleanup(a,0);world_regen=world_helm_regen=world_regen_fraction=0;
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
            if(o.alive&&o.resources_ready)std_follow_once(a,dt);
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
        if(!o.alive||!o.resources_ready){world_normal_gauge_tenths=0;world_regen=world_helm_regen=0;world_follow_clear();}
    }
    if(world_bind_pending(a,o.base.magnitude))o.base=observe(a,1);
#if ML_WORLD_STYLE_ENHANCED
    o.evade_slot=world_drawn_evade_slot(a);
    o.evade_attacks=o.evade_slot&&world_evade_links_ready(a);
    o.evade_gait_ready=o.evade_attacks&&ml_ls_evade_gait_ready((u32)(uptr)a);
    o.evade_gait_slot=ml_ls_drawn_evade_gait((u32)(uptr)a);
    o.drawn_step=rise_step_kind(a);
    o.drawn_ledge_land=rise_ledge_landing(a);
    if(o.drawn_step>=RISE_STEP_MID)
        o.grounded=real(a,0x44)<=real(a,0x10f0)+1.f;
    o.scroll_target=world_scroll_target(a,&o);
    o.silk_start=world_silk_start(a,&o);
    o.serene_links_ready=world.source==W_SERENE_STRIKE&&world_serene_links_ready(a);
    unsigned spirit_one=o.state==16&&o.base.motion==0x568&&
        (o.base.native_action==16||o.base.native_action==17);
    if(world.move==W_SMALL||w_dividing_motion(o.base.motion)||spirit_one){
        uptr resource=word(a,0xf18);
        uptr bank=resource?word((void *)resource,0x64):0;
        const WClip *link=w_clip(W_FADE_LINK);
        o.fade_link_ready=world_silk_slot_ready(bank,link->slot,link->length);
        if(spirit_one){
            const WClip *thrust=w_clip(W_SPIRIT_ONE_THRUST_LINK);
            o.spirit_one_thrust_ready=world_silk_slot_ready(bank,thrust->slot,thrust->length);
        }
    }
    if(world_thrust_route.actor==a&&world_thrust_route.area==byte(a,AREA)&&
       world_thrust_route.bind==bind_generation&&bind_actor==a&&o.state==16){
        if(world_thrust_route.source==W_ROUTE_THRUST_COMBO&&o.base.native_action==4&&o.base.motion==0x569)
            o.thrust_followup=1;
        if(world_thrust_route.source==W_ROUTE_UPPER_COMBO&&o.base.native_action==25&&o.base.motion==0x56b)
            o.upper_followup=1;
        if(world_thrust_route.source==W_TEMPERED_THRUST_UPPER&&o.base.native_action==25&&o.base.motion==0x56b)
            o.previous_weapon_action=4; /* MOT307's out-edge reaches the ordinary rising-slash node. */
    }
    o.thrust_links_ready=o.state==16&&o.base.native_action==4&&o.base.motion==0x569&&world_thrust_links_ready(a);
    if(o.state==16&&o.base.motion==0x565){
        uptr resource=word(a,0xf18);
        uptr bank=resource?word((void *)resource,0x64):0;
        const WClip *fade=w_clip(W_OVERHEAD_FADE);
        o.overhead_fade_ready=world_silk_slot_ready(bank,fade->slot,fade->length);
    }
    if(world.move==W_DRAW_DOUBLE){
        uptr resource=word(a,0xf18);
        uptr bank=resource?word((void *)resource,0x64):0;
        const WClip *spirit=w_clip(W_DRAW_DOUBLE_SPIRIT_LINK),*thrust=w_clip(W_DRAW_DOUBLE_THRUST_LINK);
        o.draw_double_links_ready=world_silk_slot_ready(bank,spirit->slot,spirit->length)&&
            world_silk_slot_ready(bank,thrust->slot,thrust->length);
    }
    if(o.state==16&&o.base.motion==0x56b){
        uptr resource=word(a,0xf18);
        uptr bank=resource?word((void *)resource,0x64):0;
        const WClip *first=w_clip(W_UPPER_FIRST);
        o.upper_first_ready=world_silk_slot_ready(bank,first->slot,first->length);
        o.spirit_upper_links_ready=1;
        for(unsigned source=W_SPIRIT_UPPER_FADE;source<=W_SPIRIT_UPPER_DIVIDING;++source){
            const WClip *clip=w_clip(source);
            if(!world_silk_slot_ready(bank,clip->slot,clip->length)){
                o.spirit_upper_links_ready=0;
                break;
            }
        }
    }
    if(o.state==16&&(world.move==W_BIG||o.base.motion==0x56a||
       w_rise_air_landing(o.base.native_action,o.base.motion)>=RISE_LAND_MID)){
        uptr resource=word(a,0xf18);
        uptr bank=resource?word((void *)resource,0x64):0;
        const WClip *link=w_clip(W_DIVIDING_LINK_STILL);
        o.dividing_link_ready=world_silk_slot_ready(bank,link->slot,link->length);
        if(o.base.motion==0x56a){
            const WClip *fade=w_clip(W_SPIRIT_TWO_FADE);
            o.spirit_two_fade_ready=world_silk_slot_ready(bank,fade->slot,fade->length);
        }
    }
    o.drawn_walk_ready=o.state==16&&ml_ls_drawn_walk_ready((u32)(uptr)a);
    o.drawn_attacks=o.state==2&&o.drawn&&ml_ls_drawn_attacks_active((u32)(uptr)a);
    o.drawn_walk_stopping=o.state==2&&o.drawn&&ml_ls_drawn_walk_stopping((u32)(uptr)a);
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
#if ML_WORLD_INPUT_VM && !ML_WORLD_STYLE_ENHANCED
    if(world_try_hunter_art(a,&o))return 1;
#endif
    unsigned previous_source=w_source(o.base.motion);
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_SHEATHE)previous_source=306;
#endif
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
    private_handoff=(sacred_owner||rise_silk_recovery_motion(o.base.motion)||
        d.move==W_SILK||d.move==W_SCROLL_SWAP)&&(d.kind==W_ENTER||d.kind==W_MOTION);
#endif
    if(d.kind==W_ENTER||private_handoff){
        unsigned sheathe=(d.move==W_SHEATHE||d.move==W_SACRED)&&
            (previous_source==105||(ML_WORLD_STYLE_ENHANCED&&
             ((d.move==W_SHEATHE&&previous_source==140)||(previous_source>=308&&previous_source<=311))));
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
        /* Imported Rise clips don't all have World TIML events, but the
         * native action update still resets its layer rate each tick. */
        if(e||(ML_WORLD_STYLE_ENHANCED&&(world.move==W_SHEATHE||world.move==W_SACRED||
                                        world.move==W_SCROLL_SWAP||world.move==W_SILK))){
            float speed=world_motion_speed(a,frame,e);
            set_real(a,0x50c,speed);set_real(a,0x14b0,speed);
        }
#if ML_WORLD_STYLE_ENHANCED
        /* MOT154 has two independent blade requests. MOT147 uses the same
         * blade on either result, then the successful contact pays the gauge. */
        if(world.move==W_BIG){
            std_iai_path(a,frame);
            int hit=e && e->hit>=0 ? (world.counter_success||world_counter_seen ? 87 : 86) : -1;
            world_hit_tick(a,&(WEvent){.hit=hit});
        }else if(world.move==W_SMALL || world.move==W_FORESIGHT){
            int hit=world.move==W_SMALL
                ? (frame>=10 && frame<20 ? 84 : frame>=30 && frame<40 ? 101 : -1)
                : (frame>=68 && frame<82 ? 63 : -1);
            world_hit_tick(a,&(WEvent){.hit=hit});
        }else
#endif
        if(e)world_hit_tick(a,e);
#if ML_WORLD_STYLE_ENHANCED
        if(world.move==W_SACRED)world_sacred_hit_tick(a);
        if(world.move==W_DRAW_DOUBLE)world_draw_double_hit_tick(a);
        if(world.move==W_SILK){
            int hit=-1;
            if(world.source==W_TEMPERED && frame>=34 && frame<46)hit=W_TEMPERED_HIT;
            if(world.source==W_SERENE_STRIKE && frame>=2 && frame<32)hit=W_SERENE_HIT;
            if(world.source==W_SAKURA_CUT)hit=frame<20?W_SAKURA_FIRST:frame>=28?W_SAKURA_SECOND:-1;
            if(world.source==W_KICK_LEAP||world.source==W_KICK_FALL)hit=W_KICK_TOE;
            if(world.source==W_KICK_MISS&&frame>=6&&frame<20)hit=W_KICK_MISS_HIT;
            if(world.source==W_KICK_HIT&&frame>=68)hit=frame<74?W_KICK_DROP_HIT:frame<80?W_KICK_DROP_SECOND:W_KICK_DROP_THIRD;
            if(world.source==W_KICK_DROP||(world.source==W_KICK_LAND&&frame<20&&world.follow_ready))hit=W_KICK_DROP_THIRD;
            if((world.source==W_KICK_HELM_RISE&&frame>=76)||world.source==W_KICK_HELM_CUT||
               (world_kick_helm_carries_contact(world.source)&&world_kick_helm_owns_contact(a)&&
                (world.source!=W_KICK_HELM_LAND||frame<20))||
               (world.source==W_KICK_HELM_LAND&&frame<20&&!world.hit_success))hit=W_KICK_HELM_CONTACT;
            world_hit_tick(a,&(WEvent){.hit=hit});
        }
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
static unsigned world_preflight(void)
{
    const u32 entries[][3]={
#if ML_WORLD_INPUT_VM
        {0x2e9d54,0xe92d4ff0u,0xe28db01cu},
#endif
        {0x2ac990,0xe92d4010u,0xe1a04000u},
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
            (entry[0]==entries[i][1]&&entry[1]==entries[i][2]) || rise_shared_entry(main_base,entries[i][0]);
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
    return 1;
}
static unsigned world_install(void)
{
#if ML_WORLD_FX_PROBE
    if(!world_fx_install())return 0;
#endif
#if (ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION) && WORLD_AUDIO_WEAPON
    if(!world_audio_install())return 0;
#endif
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
    forge_hook_create((void *)(main_base+0x2b7240),(void *)rise_attack_begin,(void **)&world_original_attack_begin);
    world_install_spirit_draw();
#if ML_WORLD_INPUT_VM
    const u32 *jump_check=(const u32 *)(main_base+0x2a84d8);
    const u32 *attack_shape_ready=(const u32 *)(main_base+0x169328);
    if(jump_check[0]==0xe92d4070u&&jump_check[1]==0xed2d8b02u&&
       attack_shape_ready[0]==0xe5d01005u&&attack_shape_ready[1]==0xe3510000u){
        forge_hook_create((void *)attack_shape_ready,(void *)world_attack_shape_ready,(void **)&world_original_attack_shape_ready);
        if(world_original_attack_shape_ready)
            forge_hook_create((void *)jump_check,(void *)rise_jump_land_check,(void **)&rise_original_jump_land_check);
    }
#endif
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
