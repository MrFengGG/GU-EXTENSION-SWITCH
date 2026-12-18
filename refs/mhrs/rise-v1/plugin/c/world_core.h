#pragma once
#include "moveset.h"
#include "world_events.h"
#include "world_inputs.h"
#include "world_controls.h"
#if ML_WORLD_STYLE_ENHANCED
#include "world_settings.h"
#endif

enum { W_NONE,W_FORESIGHT,W_THRUST,W_RISE,W_AIR,W_DOWN,W_LAND,W_SHEATHE,W_SMALL,W_BIG,W_SHEATHE_END,W_GROUND,W_SACRED,W_DRAW_DOUBLE,W_SCROLL_SWAP,W_SILK };
enum { W_KEEP,W_ENTER,W_NATIVE,W_IDLE,W_ROLL,W_ABORT,W_NATIVE_R,W_MOTION,W_PUT_AWAY };
enum { WORLD_BACK_ROLL_SLOT=135, WORLD_BACK_ROLL_MOTION=0x500+WORLD_BACK_ROLL_SLOT };
enum { WORLD_RISE_SHEATHE_SLOT=247, WORLD_RISE_SHEATHE_MOTION=0x500+WORLD_RISE_SHEATHE_SLOT };
#if ML_WORLD_STYLE_ENHANCED
/* PlayerSkill_039: common WeaponOff and the Long Sword-specific Sacred rate.
 * MOT161 switches its child state at the original transition map's F42. */
#define WORLD_RISE_QUICK_SHEATHE_3 1.4f
#define WORLD_SACRED_QUICK_SHEATHE_3 3.0f
enum { WORLD_SACRED_QUICK_FRAME=42 };
enum { WORLD_IAI_SHEATHE_FAST_SLOT=30 };
#endif
enum { WORLD_SHEATHE_CLOSE_FRAME=73 };
enum { WORLD_RECKONING_ACTION=67, WORLD_RECKONING_MOTION=0x5ba };
enum { WORLD_DIVIDING_REQUEST=66, WORLD_DIVIDING_ACTION=85, WORLD_DIVIDING_MOTION=0x5b9 };
enum { WORLD_DIVIDING_STILL_SLOT=216, WORLD_DIVIDING_STEP_SLOT=217, WORLD_DRAW_DOUBLE_SLOT=218 };
enum { WORLD_SERENE_DIVIDING_SLOT=113 };
#if ML_WORLD_STYLE_ENHANCED
enum { WORLD_ROUND_MOTION=0x57f, WORLD_ROUND_SLOT=41, WORLD_ROUND_RECOVERY_ACTION=31 };
static inline unsigned w_round_recovery(unsigned state,unsigned action,unsigned motion)
{
    return state==16&&action==WORLD_ROUND_RECOVERY_ACTION&&
        (motion==WORLD_ROUND_MOTION||motion==0x500+WORLD_ROUND_SLOT);
}
#endif
static inline unsigned w_imported_dividing_motion(unsigned motion)
{
    return motion==0x500+WORLD_DIVIDING_STILL_SLOT||
        motion==0x500+WORLD_DIVIDING_STEP_SLOT||motion==0x500+WORLD_SERENE_DIVIDING_SLOT;
}
static inline unsigned w_dividing_motion(unsigned motion)
{
    return motion==WORLD_DIVIDING_MOTION||w_imported_dividing_motion(motion);
}
static inline unsigned w_dividing_recovery_offset(unsigned motion)
{
    return motion==0x500+WORLD_DIVIDING_STILL_SLOT?12:
        motion==0x500+WORLD_DIVIDING_STEP_SLOT?28:0;
}
enum { W_TEMPERED=630,W_SERENE_WAIT,W_SERENE_STRIKE,W_SAKURA_DRAW,W_SAKURA_CUT,W_SAKURA_END, W_HARVEST,
       W_KICK_DRAW,W_KICK_LEAP,W_KICK_FALL,W_KICK_MISS,W_KICK_HIT,W_KICK_DROP,W_KICK_LAND,
       W_KICK_HELM_RISE,W_KICK_HELM_CUT,W_KICK_HELM_FALL,W_KICK_HELM_LAND,W_KICK_HELM_GLIDE };
enum { W_SERENE_LINK_RISING=650,W_SERENE_LINK_SPIRIT,W_SERENE_LINK_DIVIDING,W_SERENE_LINK_STEP };
enum { WORLD_SERENE_RISING_SLOT=5,WORLD_SERENE_SPIRIT_SLOT=6,
       WORLD_SERENE_STILL_LINK_SLOT=7,WORLD_SERENE_STEP_LINK_SLOT=14 };
enum { W_TEMPERED_THRUST_UPPER=654,W_TEMPERED_THRUST_FADE,W_TEMPERED_THRUST_SPIRIT };
enum { W_DRAWN_RUN_ATTACK=657,W_DRAWN_RUN_SPIRIT };
enum { W_FADE_LINK=659,WORLD_FADE_LINK_SLOT=262 };
enum { W_DIVIDING_LINK_STILL=660,W_DIVIDING_LINK_STEP,W_IAI_REDRAW };
enum { WORLD_DIVIDING_LINK_SLOT=263,WORLD_IAI_REDRAW_SLOT=264 };
enum { W_SPIRIT_TWO_FADE=663,WORLD_SPIRIT_TWO_FADE_SLOT=265 };
enum { W_SPIRIT_UPPER_FADE=664,W_SPIRIT_UPPER_THIRD,W_SPIRIT_UPPER_SECOND,
       W_SPIRIT_UPPER_DIVIDING,W_SPIRIT_UPPER_DIVIDING_STEP };
enum { WORLD_SPIRIT_UPPER_FADE_SLOT=266,WORLD_SPIRIT_UPPER_THIRD_SLOT,
       WORLD_SPIRIT_UPPER_SECOND_SLOT,WORLD_SPIRIT_UPPER_DIVIDING_SLOT };
enum { W_DRAW_DOUBLE_SPIRIT_LINK=669,W_DRAW_DOUBLE_THRUST_LINK };
enum { WORLD_DRAW_DOUBLE_SPIRIT_SLOT=270,WORLD_DRAW_DOUBLE_THRUST_SLOT };
enum { W_ROUTE_THRUST_COMBO=671,W_ROUTE_UPPER_COMBO };
enum { W_SPIRIT_ONE_THRUST_LINK=673,WORLD_SPIRIT_ONE_THRUST_SLOT=272 };
#include "rise_evade_gait.h"
enum { W_EVADE_OVERHEAD=674,W_EVADE_SPIRIT,W_ROUTE_COMMON_ROLL,W_ROUTE_EVADE_GAIT,W_ROUTE_EVADE_GAIT_ROLL };
enum { RISE_STEP_NONE,RISE_STEP_SMALL,RISE_STEP_MID,RISE_STEP_HIGH };
enum { RISE_LEDGE_SMALL_STILL=1,RISE_LEDGE_SMALL_RUN,RISE_LEDGE_BIG_STILL,RISE_LEDGE_BIG_ROLL,RISE_LEDGE_BIG_RUN };
/* Bank 100 MOT77–79 share their attack, evade, Wirebug and swap windows. */
#define RISE_LEDGE_WINDOWS(APPLY) \
    APPLY(RISE_LEDGE_SMALL_STILL,14,14) \
    APPLY(RISE_LEDGE_SMALL_RUN,8,8) \
    APPLY(RISE_LEDGE_BIG_STILL,20,20) \
    APPLY(RISE_LEDGE_BIG_ROLL,26,20) \
    APPLY(RISE_LEDGE_BIG_RUN,30,20)

enum { WORLD_EVADE_OVERHEAD_SLOT=273,WORLD_EVADE_SPIRIT_SLOT=274 };
enum { W_UPPER_FIRST=679,W_UPPER_FADE,W_OVERHEAD_FADE };
enum { WORLD_UPPER_FIRST_SLOT=288,WORLD_OVERHEAD_FADE_SLOT=291 };
enum { RISE_LAND_LOW=205,RISE_LAND_MID,RISE_LAND_RED,
       RISE_LAND_RED_FAR=224,RISE_LAND_LOW_FAR,RISE_LAND_MID_FAR };
static inline unsigned w_rise_air_landing_family(unsigned landing)
{
    return landing==RISE_LAND_LOW_FAR?RISE_LAND_LOW:
        landing==RISE_LAND_MID_FAR?RISE_LAND_MID:landing;
}
static inline unsigned w_rise_air_landing(unsigned action,unsigned motion)
{
    if(!((action>=42&&action<=47)||(action>=72&&action<=81)))return 0;
    if(motion==0x59a||motion==0x568)return RISE_LAND_LOW;
    if(motion==0x59c)return action==76?RISE_LAND_RED:RISE_LAND_MID;
    if(action==76&&motion==0x565)return RISE_LAND_RED_FAR;
    return motion==0x566?RISE_LAND_RED:0;
}
static inline unsigned w_rise_air_landing_offset(unsigned landing,unsigned motion)
{
    if(landing==RISE_LAND_RED_FAR)return 56;
    if(landing==RISE_LAND_MID_FAR)return 14;
    if(landing==RISE_LAND_LOW_FAR)return motion==0x568?59:9;
    return landing==RISE_LAND_LOW&&motion==0x568?50:0;
}
static inline unsigned w_rise_air_landing_open(unsigned landing)
{
    if(landing==RISE_LAND_RED_FAR)return 22;
    landing=w_rise_air_landing_family(landing);
    return landing==RISE_LAND_LOW?12:landing==RISE_LAND_MID?16:14;
}
enum { WORLD_TEMPERED_UPPER_SLOT=11,WORLD_TEMPERED_FADE_SLOT=15,WORLD_TEMPERED_SPIRIT_SLOT=254 };
enum { WORLD_TEMPERED_PARRY_END=20 };
static inline unsigned w_silk_recovery_frame(unsigned source,unsigned counter)
{
    if(source==W_SERENE_WAIT)return 225;
    if(source==W_SERENE_STRIKE)return 44;
    if(source==W_TEMPERED)return counter?65:80;
    if(source==W_HARVEST)return 145;
    if(source==W_SAKURA_END||source==W_KICK_MISS)return 50;
    if(source==W_KICK_LAND||source==W_KICK_HELM_LAND)return 46;
    return 9999;
}
enum { WORLD_CHORD_GRACE=4 };
enum { W_SACRED_CLOSE=600,W_SACRED_CHARGE,W_SACRED_AUTO,W_SACRED_MANUAL,
       W_SACRED_RELEASE,W_SACRED_FINISH,W_SACRED_FINAL,W_SACRED_CHARGE_LOOP };
enum { WORLD_SACRED_FIRST_SLOT=208,WORLD_SACRED_SLOT_COUNT=8 };
enum { W_SACRED_AUTO_HIT=1100,W_SACRED_MANUAL_HIT,W_SACRED_UNCHARGED_HIT,
       W_SACRED_FIRST_HIT,W_SACRED_SECOND_HIT,W_SACRED_THIRD_HIT,W_DRAW_DOUBLE_FIRST_HIT,W_DRAW_DOUBLE_SECOND_HIT,
       W_DIVIDING_HIT, W_TEMPERED_HIT, W_SERENE_HIT, W_SAKURA_FIRST,W_SAKURA_SECOND,
       W_KICK_TOE,W_KICK_MISS_HIT,W_KICK_DROP_HIT,W_SAKURA_FIRST_SHELL,W_SAKURA_SECOND_SHELL,
       W_HARVEST_SHELL,W_KICK_HELM_SHELL,W_KICK_HELM_CONTACT,W_KICK_DROP_SECOND,W_KICK_DROP_THIRD };
enum { W_AIR_SPIRIT_HIT_FIRST=1123,W_AIR_SPIRIT_HIT_LAST=W_AIR_SPIRIT_HIT_FIRST+13,
       W_JUMP_SLASH_HIT,RISE_JUMP_SLASH_HDP_ROW=154 };
static inline unsigned w_rise_jump_slash(unsigned action)
{
    return (action>=32&&action<=34)||(action>=63&&action<=65)||(action>=69&&action<=71);
}
enum { RISE_AIR_SPIRIT_HDP_FIRST=140,RISE_RED_AIR_HDP_LAST=147,RISE_AIR_SPIRIT_HDP_LAST=153 };
enum { W_SOURCE_DRAW_DOUBLE=608 };
enum { WORLD_SACRED_SHEATHE=168,WORLD_SACRED_MANUAL_BUFFER=7,WORLD_SACRED_MANUAL_OPEN=32,
       WORLD_SACRED_PARRY=25,WORLD_SACRED_YELLOW_FRAME=150,WORLD_SACRED_WHITE_FRAME=252 };
#if ML_WORLD_STYLE_ENHANCED
enum { W_SACRED_STEP_FORWARD=609,W_SACRED_STEP_LEFT,W_SACRED_STEP_RIGHT,W_SACRED_STEP_BACK };
enum { WORLD_SACRED_STEP_FIRST_SLOT=248,WORLD_SACRED_STEP_LAST_SLOT=251 };
enum { W_SACRED_UPPER_FROM_RELEASE=613,W_SACRED_THRUST_FROM_MANUAL,
       W_SACRED_UPPER_FROM_AUTO,W_SACRED_SPIRIT_TWO_FROM_AUTO,W_SACRED_DIVIDING_LINK };
enum { WORLD_SACRED_UPPER_RELEASE_SLOT=219,WORLD_SACRED_THRUST_MANUAL_SLOT=220,
       WORLD_SACRED_UPPER_AUTO_SLOT=222,WORLD_SACRED_SPIRIT_TWO_SLOT=223,
       WORLD_SACRED_DIVIDING_LINK_SLOT=290 };
enum { WORLD_SACRED_STEP_EVADE=10,WORLD_SACRED_STEP_BUFFER=10,WORLD_SACRED_STEP_CHAIN=30,
       WORLD_SACRED_STEP_RELEASE_BUFFER=25,WORLD_SACRED_STEP_RELEASE=35,
       WORLD_SACRED_CHARGE_STEP_BUFFER=60,WORLD_SACRED_CHARGE_STEP=80,
       WORLD_SACRED_COUNTER_PAUSE=3 };
#define WORLD_SACRED_STEP_SPEED 1.0f
static inline unsigned w_sacred_is_step(unsigned source)
{
    return source>=W_SACRED_STEP_FORWARD&&source<=W_SACRED_STEP_BACK;
}
enum { W_SWAP_DRAWN=620,W_SWAP_SHEATHED,W_SWAP_SPRINT,
       W_SWAP_EVADE_FORWARD,W_SWAP_EVADE_RIGHT,W_SWAP_EVADE_BACK,W_SWAP_EVADE_LEFT,
       W_SWAP_UPPER_START,W_SWAP_SPIRIT_START };
enum { WORLD_SWAP_FIRST_SLOT=83,WORLD_SWAP_LAST_SLOT=91,WORLD_SWAP_EVADE_FRAMES=28,
       WORLD_REDIRECTION_FRAMES=16 };
enum { WORLD_SWAP_DRAWN_FOLLOW=60,WORLD_SWAP_SHEATHED_FOLLOW=70,
       WORLD_SWAP_EVADE_FOLLOW=66,WORLD_SWAP_DRAWN_EVADE=55,WORLD_SWAP_FOLLOW_BUFFER=20 };
static inline unsigned w_swap_is_start(unsigned source)
{
    return source>=W_SWAP_DRAWN&&source<=W_SWAP_SPRINT;
}
/* Sunbreak consumes 700 for a Sacred step and 750 for Swap Evade.
 * The latter shares GU's stock 150-unit roll cost. */
enum { WORLD_SACRED_STEP_STAMINA=140,WORLD_SWAP_EVADE_STAMINA=150 };
static inline unsigned w_swap_is_evade(unsigned source)
{
    return source>=W_SWAP_EVADE_FORWARD&&source<=W_SWAP_EVADE_LEFT;
}
#endif

static inline unsigned world_attack_back(const MLObservation *o)
{
    unsigned angle=(o->input_heading-o->heading)&65535;
    return o->magnitude>=50&&angle>24576&&angle<40960;
}

#if ML_WORLD_STYLE_ENHANCED
enum { RISE_ROLL_FRONT_SLOT=47, RISE_ROLL_LEFT_SLOT, RISE_ROLL_RIGHT_SLOT, RISE_ROLL_BACK_SLOT };
static inline unsigned w_rise_roll_slot(const MLObservation *b)
{
    int delta=ml_heading_delta(b->input_heading,b->heading);
    if(b->magnitude<50)return RISE_ROLL_FRONT_SLOT;
    if(delta>24576||delta< -24576)return RISE_ROLL_BACK_SLOT;
    if(delta>=8192)return RISE_ROLL_LEFT_SLOT;
    if(delta<=-8192)return RISE_ROLL_RIGHT_SLOT;
    return RISE_ROLL_FRONT_SLOT;
}
#endif
typedef struct {
    unsigned actor,epoch,sample,held,waiting,ready;
    unsigned opening,gauge,debit;
    float elapsed;
} WKeys;
void w_keys_tick(WKeys *keys,const MLObservation *o);
typedef struct {
    MLObservation base;
    unsigned state,drawn,alive,grounded,rank,contact,counter,resources_ready;
    unsigned previous_weapon_action;
#if ML_WORLD_STYLE_ENHANCED
    unsigned unhinged_spirit,blue_scroll,scroll_target,setting_changes,scroll_redirection;
    float stamina;
    unsigned silk_start,serene_links_ready,thrust_followup,upper_followup,thrust_links_ready,drawn_walk_ready,drawn_attacks,drawn_walk_stopping;
    unsigned fade_link_ready,dividing_link_ready,spirit_two_fade_ready,spirit_upper_links_ready,draw_double_links_ready;
    unsigned overhead_fade_ready;
    unsigned upper_first_ready,sacred_dividing_link_ready;
    unsigned spirit_one_thrust_ready,evade_attacks,evade_slot,evade_gait_ready,evade_gait_slot,drawn_step,drawn_ledge_land;
    unsigned air_spirit_landing;
#endif
} WObservation;
typedef struct {
    unsigned kind,move,source,slot,native_action,heading;
#if ML_WORLD_STYLE_ENHANCED
    unsigned native_state,turn_heading,preserve_heading,prepaid_gauge;
#endif
    int rank_delta,gauge_delta;
    unsigned gauge_clear,gauge_fill,regen_seconds;
    unsigned motion_contract,dividing_step;
    float start,blend,speed;
} WDecision;
typedef struct {
    unsigned actor,epoch,move,source,slot,heading,rank,previous_held,sample;
    WKeys keys;
    WControls controls;
    unsigned input_motion,gu_chord_wait;
    unsigned iai_armed_partners,iai_blocked_solo,put_away_buffered;
    unsigned reckoning_buffered,reckoning_follow;
    unsigned air_sheathe_sample,air_sheathe_held;
    float air_sheathe_buffer;
    float reckoning_r_frame;
    unsigned bound,consumed,queued,queued_mask,queued_source,foresight_gauge;
    unsigned queued_word,queued_shift,queued_heading;
    unsigned counter_success,hit_success,rank_paid,follow_ready;
    unsigned helm_cost_pending;
    unsigned ground_node,main_source,spirit_paid;
    float entry_start;
    unsigned turn_seen,turn_sample,turn_origin;
    int turn_delta;
    float turn_age,turn_duration,turn_fraction;
    float queue_until,hold_seconds,last_frame,helm_cost_seconds,solo_age;
#if ML_WORLD_STYLE_ENHANCED
    unsigned world_iai,iai_counter_hit,foresight_round_buffered;
    unsigned rise_window_bind,rise_window_motion,rise_pending,rise_fade_action;
    unsigned rise_chord_first,rise_chord_sample;
    float rise_chord_time;
    float foresight_reckoning_frame;
    float sacred_frame;
    unsigned sacred_charge,sacred_release,sacred_step_queued,sheathe_level;
    unsigned sacred_follow_keys,sacred_follow_direction,sacred_follow_magnitude;
    float sacred_follow_ready;
    unsigned swap_page,swap_follow,swap_follow_direction,swap_follow_magnitude;
    unsigned kick_helm_directed;
    unsigned silk_follow_heading,silk_follow_magnitude,tempered_combo;
    float tempered_pause;
    unsigned spirit_branch_button,spirit_branch_generation,spirit_y_held;
    float spirit_branch_frame;
    unsigned spirit_branch_heading,spirit_branch_step,dividing_sheathe_buffered;
#endif
} WState;
const WClip *w_clip(unsigned source);
const WEvent *w_event(unsigned source,float frame);
enum {W_FLOAT_SPEED,W_FLOAT_TURN,W_FLOAT_CAMERA};
float w_float(unsigned source,unsigned channel,float frame);
unsigned w_source(unsigned motion);
unsigned w_foresight_stage(unsigned source,const WEvent *event);
unsigned w_action(unsigned move);
unsigned w_guild_attack(unsigned action);
#if ML_WORLD_STYLE_ENHANCED
unsigned w_rise_ground_state(unsigned state,unsigned action,unsigned motion,unsigned previous);
static inline unsigned w_rise_command_state(const WObservation *o)
{
    return o->air_spirit_landing?o->air_spirit_landing:
        w_rise_ground_state(o->state,o->base.native_action,o->base.motion,o->previous_weapon_action);
}
#endif
unsigned w_guild_source(unsigned state,unsigned action,unsigned motion);
unsigned w_guild_spirit_opener(unsigned action,unsigned motion,unsigned previous);
unsigned w_private(unsigned state,unsigned action);
void w_reset(WState *s);
WDecision w_step(WState *s,const WObservation *o);
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
WDecision w_draw_double(WState *s,const WObservation *o);
#endif
#if ML_WORLD_STYLE_ENHANCED
WDecision w_iai_redraw(WState *s,const WObservation *o);
unsigned w_sacred_scroll_stage(const WState *s,float requested_frame,float frame);
unsigned w_sacred_silk_window(const WState *s,unsigned face,unsigned *open,unsigned *pre);
static inline unsigned w_spirit_two(unsigned state,unsigned action,unsigned motion)
{
    return state==16&&motion==0x56a&&(action==18||action==19||action==23||action==24);
}
#endif
WDecision w_leave(WState *s);
void w_input_finish(WState *s,const WObservation *o,WDecision decision);
unsigned w_rotation(WState *s,const WObservation *o,unsigned *heading);
int w_root_heading(unsigned source,float frame);
