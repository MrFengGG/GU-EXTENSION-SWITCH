#pragma once
#include "moveset.h"
#include "world_events.h"
#include "world_inputs.h"
#include "world_controls.h"
#if ML_WORLD_STYLE_ENHANCED
#include "world_settings.h"
#endif

enum { W_NONE,W_FORESIGHT,W_THRUST,W_RISE,W_AIR,W_DOWN,W_LAND,W_SHEATHE,W_SMALL,W_BIG,W_SHEATHE_END,W_GROUND,W_SACRED,W_DRAW_DOUBLE,W_SCROLL_SWAP };
enum { W_KEEP,W_ENTER,W_NATIVE,W_IDLE,W_ROLL,W_ABORT,W_NATIVE_R,W_MOTION,W_PUT_AWAY };
enum { WORLD_BACK_ROLL_SLOT=135, WORLD_BACK_ROLL_MOTION=0x500+WORLD_BACK_ROLL_SLOT };
enum { WORLD_RISE_SHEATHE_SLOT=247, WORLD_RISE_SHEATHE_MOTION=0x500+WORLD_RISE_SHEATHE_SLOT };
#if ML_WORLD_STYLE_ENHANCED
/* Switch PlayerUserDataSkillParameter, _EquipSkill_065_Lv3. */
#define WORLD_RISE_QUICK_SHEATHE_3 2.0f
#endif
enum { WORLD_SHEATHE_CLOSE_FRAME=73 };
enum { WORLD_RECKONING_ACTION=67, WORLD_RECKONING_MOTION=0x5ba };
enum { WORLD_DIVIDING_REQUEST=66, WORLD_DIVIDING_ACTION=85, WORLD_DIVIDING_MOTION=0x5b9 };
enum { WORLD_DIVIDING_STILL_SLOT=216, WORLD_DIVIDING_STEP_SLOT=217, WORLD_DRAW_DOUBLE_SLOT=218 };
static inline unsigned w_dividing_motion(unsigned motion)
{
    return motion==WORLD_DIVIDING_MOTION||motion==0x500+WORLD_DIVIDING_STILL_SLOT||
        motion==0x500+WORLD_DIVIDING_STEP_SLOT;
}
static inline unsigned w_dividing_recovery_offset(unsigned motion)
{
    return motion==0x500+WORLD_DIVIDING_STILL_SLOT?12:
        motion==0x500+WORLD_DIVIDING_STEP_SLOT?28:0;
}
enum { WORLD_CHORD_GRACE=4 };
enum { W_SACRED_CLOSE=600,W_SACRED_CHARGE,W_SACRED_AUTO,W_SACRED_MANUAL,
       W_SACRED_RELEASE,W_SACRED_FINISH,W_SACRED_FINAL,W_SACRED_CHARGE_LOOP };
enum { WORLD_SACRED_FIRST_SLOT=208,WORLD_SACRED_SLOT_COUNT=8 };
enum { W_SACRED_AUTO_HIT=1100,W_SACRED_MANUAL_HIT,W_SACRED_UNCHARGED_HIT,
       W_SACRED_FIRST_HIT,W_SACRED_SECOND_HIT,W_SACRED_THIRD_HIT,W_DRAW_DOUBLE_FIRST_HIT,W_DRAW_DOUBLE_SECOND_HIT,
       W_DIVIDING_HIT };
enum { W_SOURCE_DRAW_DOUBLE=608 };
enum { WORLD_SACRED_SHEATHE=168,WORLD_SACRED_MANUAL_BUFFER=7,WORLD_SACRED_MANUAL_OPEN=32,
       WORLD_SACRED_PARRY=25,WORLD_SACRED_YELLOW_FRAME=150,WORLD_SACRED_WHITE_FRAME=252 };
#if ML_WORLD_STYLE_ENHANCED
enum { W_SACRED_STEP_FORWARD=609,W_SACRED_STEP_LEFT,W_SACRED_STEP_RIGHT,W_SACRED_STEP_BACK };
enum { WORLD_SACRED_STEP_FIRST_SLOT=248,WORLD_SACRED_STEP_LAST_SLOT=251 };
enum { W_SACRED_UPPER_FROM_RELEASE=613,W_SACRED_THRUST_FROM_MANUAL,
       W_SACRED_UPPER_FROM_AUTO,W_SACRED_SPIRIT_TWO_FROM_AUTO };
enum { WORLD_SACRED_UPPER_RELEASE_SLOT=219,WORLD_SACRED_THRUST_MANUAL_SLOT=220,
       WORLD_SACRED_UPPER_AUTO_SLOT=222,WORLD_SACRED_SPIRIT_TWO_SLOT=223 };
enum { WORLD_SACRED_STEP_EVADE=10,WORLD_SACRED_STEP_BUFFER=10,WORLD_SACRED_STEP_CHAIN=30,
       WORLD_SACRED_STEP_RELEASE_BUFFER=25,WORLD_SACRED_STEP_RELEASE=35,
       WORLD_SACRED_CHARGE_STEP_BUFFER=60,WORLD_SACRED_CHARGE_STEP=80,
       WORLD_SACRED_COUNTER_PAUSE=3 };
#define WORLD_SACRED_STEP_SPEED 1.35f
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

typedef struct {
    unsigned actor,epoch,sample,held,waiting,ready;
    float remaining[3];
} WKeys;
void w_keys_tick(WKeys *keys,const MLObservation *o);
typedef struct {
    MLObservation base;
    unsigned state,drawn,alive,grounded,rank,contact,counter,resources_ready;
    unsigned previous_weapon_action;
#if ML_WORLD_STYLE_ENHANCED
    unsigned unhinged_spirit,blue_scroll,scroll_target,setting_changes,scroll_redirection;
    float stamina;
#endif
} WObservation;
typedef struct {
    unsigned kind,move,source,slot,native_action,heading;
#if ML_WORLD_STYLE_ENHANCED
    unsigned native_state;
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
    unsigned iai_counter_hit,foresight_round_buffered;
    float foresight_reckoning_frame;
    float sacred_frame;
    unsigned sacred_charge,sacred_release,sacred_step_queued;
    unsigned sacred_follow_keys,sacred_follow_direction,sacred_follow_magnitude;
    float sacred_follow_ready;
    unsigned swap_page,swap_follow,swap_follow_direction,swap_follow_magnitude;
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
unsigned w_guild_source(unsigned state,unsigned action,unsigned motion);
unsigned w_guild_spirit_opener(unsigned action,unsigned motion,unsigned previous);
unsigned w_private(unsigned state,unsigned action);
void w_reset(WState *s);
WDecision w_step(WState *s,const WObservation *o);
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
WDecision w_art_sheathe(WState *s,const WObservation *o);
WDecision w_draw_double(WState *s,const WObservation *o);
#endif
#if ML_WORLD_STYLE_ENHANCED
unsigned w_sacred_scroll_stage(const WState *s,float requested_frame,float frame);
static inline unsigned w_spirit_two(unsigned state,unsigned action,unsigned motion)
{
    return state==16&&motion==0x56a&&(action==18||action==19||action==23||action==24);
}
#endif
WDecision w_leave(WState *s);
void w_input_finish(WState *s,const WObservation *o,WDecision decision);
unsigned w_rotation(WState *s,const WObservation *o,unsigned *heading);
int w_root_heading(unsigned source,float frame);
