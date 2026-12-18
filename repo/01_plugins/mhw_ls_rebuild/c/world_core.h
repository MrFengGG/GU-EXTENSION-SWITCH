#pragma once
#include "moveset.h"
#include "world_events.h"
#include "world_inputs.h"
#include "world_controls.h"

enum { W_NONE,W_FORESIGHT,W_THRUST,W_RISE,W_AIR,W_DOWN,W_LAND,W_SHEATHE,W_SMALL,W_BIG,W_SHEATHE_END,W_GROUND };
enum { W_KEEP,W_ENTER,W_NATIVE,W_IDLE,W_ROLL,W_ABORT,W_NATIVE_R,W_MOTION,W_RUN };
enum { WORLD_BACK_ROLL_SLOT=135, WORLD_BACK_ROLL_MOTION=0x500+WORLD_BACK_ROLL_SLOT };
enum { W_SLOT_SPIRIT_I=247, W_SLOT_SPIRIT_II, W_SLOT_SPIRIT_III, W_SLOT_ROUND,
       W_SLOT_SPIRIT_STEP, W_SLOT_SPIRIT_STEP_ALT=254 };

/* Native action 25 carries both the ordinary and the spirit-chain upper. */
static inline unsigned w_spirit_upper(unsigned action,unsigned previous)
{
    return action==25 && (previous==18 || previous==19 || previous==23 ||
                          previous==24 || previous==48 || previous==49);
}
static inline unsigned w_spirit_ground_main(unsigned source)
{
    return source==104 || source==106 || source==108 || source==110;
}
static inline unsigned w_spirit_ground_roll(unsigned source,unsigned action,unsigned previous)
{
    return w_spirit_ground_main(source) || source==109 || source==112 ||
           (source==107 && w_spirit_upper(action,previous));
}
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
    unsigned previous_weapon_action,contact_pause;
} WObservation;
typedef struct {
    unsigned kind,move,source,slot,native_action,heading;
    int rank_delta,gauge_delta;
    unsigned gauge_clear,gauge_fill,regen_seconds;
    unsigned motion_contract,manual_helm;
    float start,blend,speed;
} WDecision;
typedef struct {
    unsigned actor,epoch,move,source,slot,heading,rank,previous_held,sample;
    WKeys keys;
    WControls controls;
    unsigned input_motion,gu_chord_wait;
    unsigned air_sheathe_sample,air_sheathe_held;
    float air_sheathe_buffer;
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
/* Only verified native ground carriers. Slots 101/104 are reused on landing. */
static inline unsigned w_ground_resist_source(unsigned action,unsigned motion)
{
    unsigned slot=motion-0x500;
    if(slot==105 && action==4)return 105;
    if((slot==105 || slot==112) && action==22)return 112;
    if(slot==107 && (action==7 || action==25 || action==41))return 107;
    if(slot==123 && action==22)return 118;
    if(slot==126 && (action==20 || action==21))return 113;
    if(slot==101 && (action==0 || action==3))return 101;
    if(slot==102 && action==5)return 102;
    if(slot==103 && action==8)return 103;
    if(slot==128 && action==29)return 127;
    if(slot==129 && action==28)return 128;
    if(((action>=16 && action<=31) || (action>=48 && action<=50)) &&
       ((slot>=W_SLOT_SPIRIT_I && slot<=W_SLOT_SPIRIT_STEP) || slot==W_SLOT_SPIRIT_STEP_ALT))
        return w_guild_source(16,action,motion);
    return 0;
}
static inline unsigned w_ground_resists(unsigned source,float frame)
{
    const WClip *clip=w_clip(source);
    if(!clip || !(frame>=0 && frame<clip->length))return 0;
    const WEvent *key=w_event(source,frame);
    return key && (key->common & 0x02000000u);
}
unsigned w_guild_spirit_opener(unsigned action,unsigned motion,unsigned previous);
unsigned w_private(unsigned state,unsigned action);
void w_reset(WState *s);
WDecision w_step(WState *s,const WObservation *o);
WDecision w_leave(WState *s);
WDecision w_roll_attack(WState *s,const WObservation *o,unsigned previous,unsigned node);
void w_input_finish(WState *s,const WObservation *o,WDecision decision);
unsigned w_rotation(WState *s,const WObservation *o,unsigned *heading);
int w_root_heading(unsigned source,float frame);
