/* The table uses the selected Sunbreak move and its own motion clock.
 * GU's native actions still own hit dispatch, gauge cost and recovery. */
enum {
    RISE_OVERHEAD, RISE_SECOND, RISE_UPPER, RISE_POKE, RISE_INSERT_POKE,
    RISE_FADE, RISE_DIRECTED_FADE, RISE_FIRST, RISE_SPIRIT_II, RISE_BRANCH, RISE_STEP, RISE_FINISH,
    RISE_ROUND, RISE_RECKON, RISE_FORESIGHT, RISE_SHEATHE, RISE_ROLL, RISE_PUT,
    RISE_TEMPERED_UPPER, RISE_TEMPERED_FADE, RISE_TEMPERED_SPIRIT,
    RISE_DRAWN_RUN_OVERHEAD, RISE_DRAWN_RUN_SPIRIT, RISE_EVADE_OVERHEAD, RISE_EVADE_SPIRIT
};
enum { RISE_SPIRIT_UPPER_NODE=202, RISE_JUMP_LAND=204, RISE_FOLLOWUP_THRUST_NODE=208, RISE_DRAWN_RUN_NODE,
       RISE_FRONT_EVADE_NODE, RISE_LEFT_EVADE_NODE, RISE_RIGHT_EVADE_NODE, RISE_BACK_EVADE_NODE,
       RISE_EVADE_WALK_FORWARD_NODE, RISE_EVADE_WALK_BACK_NODE,
       RISE_SMALL_STEP_NODE, RISE_MID_STEP_NODE, RISE_HIGH_STEP_NODE,
       RISE_LEDGE_NODE_FIRST, RISE_LEDGE_NODE_LAST=RISE_LEDGE_NODE_FIRST+4,
       RISE_DRAWN_STOP_NODE=RISE_LAND_MID_FAR+1 };
typedef struct { unsigned char state,keys,dest,start,pre,end,gauge,success; } RiseCommand;
enum { MIX_STAB=RISE_DRAWN_STOP_NODE+1, MIX_LAND, MIX_THRUST };
static const RiseCommand rise_commands[]={
#include "rise_ground_commands.inc"
 {101,ML_R|ML_X,MIX_THRUST,76,22,0,0,0},
 {102,ML_R|ML_X,MIX_THRUST,66,18,0,0,0},
 {103,ML_R|ML_X,MIX_THRUST,76,16,0,0,0},
 {104,ML_R|ML_X,MIX_THRUST,32,18,0,0,0},
 {RISE_FOLLOWUP_THRUST_NODE,ML_R|ML_X,MIX_THRUST,32,18,0,0,0},
 {RISE_DRAWN_RUN_NODE,ML_R|ML_X,MIX_THRUST,0,0,0,0,0},
 {105,ML_R|ML_X,MIX_THRUST,40,20,0,0,0},
 {106,ML_R|ML_X,MIX_THRUST,56,16,0,0,0},
 {107,ML_R|ML_X,MIX_THRUST,48,16,0,0,0},
 {108,ML_R|ML_X,MIX_THRUST,110,24,0,0,0},
 {109,ML_R|ML_X,MIX_THRUST,50,8,0,0,0},
 {110,ML_R|ML_X,MIX_THRUST,48,14,0,0,0},
 {111,ML_R|ML_X,MIX_THRUST,40,16,0,0,0},
 {112,ML_R|ML_X,MIX_THRUST,114,10,0,0,0},
 {113,ML_R|ML_X,MIX_THRUST,72,16,0,0,0},
 {114,ML_R|ML_X,MIX_THRUST,72,16,0,0,0},
 {125,ML_R|ML_X,MIX_THRUST,60,8,0,0,0},
 {147,ML_R|ML_X,MIX_THRUST,88,10,150,0,0},
 {147,ML_R|ML_X,MIX_THRUST,38,20,52,0,0},
 {201,ML_R|ML_X,MIX_THRUST,32,18,0,0,0},
 {RISE_SPIRIT_UPPER_NODE,ML_R|ML_X,MIX_THRUST,40,20,0,0,0},
 {203,ML_R|ML_X,MIX_THRUST,76,8,0,0,0},
 {RISE_JUMP_LAND,ML_R|ML_X,MIX_THRUST,66,8,0,0,0},
 {RISE_FRONT_EVADE_NODE,ML_R|ML_X,MIX_THRUST,32,10,0,0,0},
 {RISE_LEFT_EVADE_NODE,ML_R|ML_X,MIX_THRUST,43,10,0,0,0},
 {RISE_RIGHT_EVADE_NODE,ML_R|ML_X,MIX_THRUST,43,10,0,0,0},
 {RISE_BACK_EVADE_NODE,ML_R|ML_X,MIX_THRUST,60,10,0,0,0},
 {RISE_EVADE_WALK_FORWARD_NODE,ML_R|ML_X,MIX_THRUST,8,8,0,0,0},
 {RISE_EVADE_WALK_BACK_NODE,ML_R|ML_X,MIX_THRUST,8,8,0,0,0},
 {RISE_LAND_LOW,ML_R|ML_X,MIX_THRUST,12,10,0,0,0},
 {RISE_LAND_MID,ML_R|ML_X,MIX_THRUST,16,10,0,0,0},
 {RISE_LAND_RED,ML_R|ML_X,MIX_THRUST,14,10,0,0,0},
 {RISE_LAND_RED_FAR,ML_R|ML_X,MIX_THRUST,14,10,0,0,0},
 {RISE_SMALL_STEP_NODE,ML_R|ML_X,MIX_THRUST,26,18,0,0,0},
 {RISE_MID_STEP_NODE,ML_R|ML_X,MIX_THRUST,50,18,0,0,0},
 {RISE_HIGH_STEP_NODE,ML_R|ML_X,MIX_THRUST,50,18,0,0,0},
#define MIX_LEDGE(kind,open,pre) {RISE_LEDGE_NODE_FIRST+kind-1,ML_R|ML_X,MIX_THRUST,open,pre,0,0,0},
 RISE_LEDGE_WINDOWS(MIX_LEDGE)
#undef MIX_LEDGE
 {RISE_DRAWN_STOP_NODE,ML_R|ML_X,MIX_THRUST,0,0,0,0,0},
 {154,ML_R|ML_X,MIX_THRUST,52,5,0,0,0},
 {155,ML_R|ML_X,MIX_THRUST,70,30,0,0,0},
 {MIX_STAB,ML_R|ML_B,RISE_SHEATHE,38,19,0,0,0},
 {MIX_STAB,ML_B,RISE_ROLL,140,10,0,0,0},
 {MIX_LAND,ML_R|ML_B,RISE_SHEATHE,15,10,0,0,0},
 {MIX_LAND,ML_R|ML_A,RISE_FORESIGHT,15,15,0,0,0},
 {MIX_LAND,ML_B,RISE_ROLL,91,11,0,0,0},
};

unsigned w_rise_ground_state(unsigned state,unsigned action,unsigned motion,unsigned previous)
{
    if(state!=16)return 0;
    if(w_round_recovery(state,action,motion))return 109;
    if(action==WORLD_RECKONING_ACTION&&motion==WORLD_RECKONING_MOTION)return 112;
    if(action==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion))return 111;
    if(w_rise_jump_slash(action)&&motion==0x565)return RISE_JUMP_LAND;
    unsigned landing=w_rise_air_landing(action,motion);
    if(landing)return landing;
    if(!w_guild_attack(action)&&action!=41)return 0;
    if(action==22&&(motion==0x569||motion==0x570))return 201;
    if(action==25&&motion==0x56b&&(previous==23||previous==48||previous==49))return RISE_SPIRIT_UPPER_NODE;
    switch(motion){
    /* Stock action 3 draws from the scabbard into the separate atk_start node. */
    case 0x565:return action==3?203:101;
    case 0x566:return 102;
    case 0x567:return 103;
    case 0x569:return 104;
    case 0x56b:return 105;
    case 0x568:return 106;
    case 0x56a:return 107;
    case 0x56c:return 108;
    case 0x57f:return 109;
    case 0x580:return 113;
    case 0x581:return 114;
    case 0x582:case 0x583:return 110;
    default:return 0;
    }
}

static unsigned rise_landing_turn(const RiseCommand *r)
{
    if(r->dest==RISE_SHEATHE&&(r->state==RISE_JUMP_LAND||
       (r->state>=RISE_LAND_LOW&&r->state<=RISE_LAND_RED)||r->state==RISE_LAND_RED_FAR))return 180;
    if(r->state==RISE_LAND_LOW){
        if(r->dest==RISE_INSERT_POKE)return 20;
        if(r->dest==RISE_SPIRIT_II)return 30;
    }
    if(r->state==RISE_LAND_MID&&r->dest==RISE_UPPER)return 30;
    if(r->state==RISE_JUMP_LAND){
        if(r->dest==RISE_POKE)return 20;
        if(r->dest==RISE_FIRST)return 40;
    }
    return 0;
}

static WDecision rise_landing_native(WState *s,unsigned action,unsigned slot,unsigned route,unsigned heading)
{
    WDecision attack=w_silk_native(s,action,slot,heading,0,10);
    attack.source=route;
    attack.preserve_heading=1;
    return attack;
}

static WDecision rise_follow(WState *s,const WObservation *o,const RiseCommand *r)
{
    const MLObservation *b=&o->base;
    unsigned divides=world_book_divides(o->setting_changes,o->blue_scroll);
    unsigned foresight=r->state==147;
    if(foresight){
        const MLObservation aim={.heading=b->heading,.input_heading=s->silk_follow_heading,
            .magnitude=s->silk_follow_magnitude};
        if(r->dest==RISE_FINISH||r->dest==RISE_POKE||r->dest==RISE_OVERHEAD){
            const unsigned finish=r->dest==RISE_FINISH,poke=r->dest==RISE_POKE;
            unsigned action=finish?(divides?WORLD_RECKONING_ACTION:30):poke?4:0;
            unsigned slot=finish?(divides?46:41):poke?36:33;
            unsigned turn=finish?(divides?30:45):s->counter_success?0:20;
            WDecision attack=w_silk_native(s,action,slot,w_rise_aim(&aim,turn),finish?0:10,10);
            attack.preserve_heading=1;
            return attack;
        }
        if(r->dest==RISE_SHEATHE){
            unsigned heading=w_rise_aim(&aim,180);
            WDecision sheathe=enter(s,o,W_SHEATHE,r->keys);
            sheathe.heading=s->heading=heading;
            sheathe.blend=10;
            return sheathe;
        }
    }
    unsigned spirit_one=r->state==106;
    unsigned spirit_landing=(r->state>=RISE_LAND_LOW&&r->state<=RISE_LAND_RED)||r->state==RISE_LAND_RED_FAR;
    unsigned jump_landing=r->state==RISE_JUMP_LAND;
    unsigned turn=rise_landing_turn(r);
    const MLObservation landing_aim={.heading=b->heading,.input_heading=s->silk_follow_heading,
        .magnitude=s->silk_follow_magnitude};
    unsigned heading=w_rise_aim(&landing_aim,turn);
    unsigned evade_walk=r->state==RISE_EVADE_WALK_FORWARD_NODE||r->state==RISE_EVADE_WALK_BACK_NODE;
    unsigned climbing=r->state>=RISE_SMALL_STEP_NODE&&r->state<=RISE_HIGH_STEP_NODE;
    unsigned ledge=r->state>=RISE_LEDGE_NODE_FIRST&&r->state<=RISE_LEDGE_NODE_LAST;
    unsigned climb_attack_blend=r->state==RISE_HIGH_STEP_NODE?10:20;
    unsigned action=0, step=0;
    if(r->dest==RISE_DIRECTED_FADE||r->dest==RISE_TEMPERED_FADE){
        const unsigned evade=r->state>=RISE_LEFT_EVADE_NODE&&r->state<=RISE_BACK_EVADE_NODE;
        unsigned fade_action=s->rise_fade_action;
        /* Cmd97/98 go directly to MOT113/114. The transition clips below
         * belong to Cmd4 and only lead to the neutral MOT103. */
        if(fade_action!=8||r->state==147||evade){
            float start=r->state==147?10:0;
            float blend=r->state==RISE_BACK_EVADE_NODE?20:10;
            WDecision fade=w_silk_native(s,fade_action,w_rise_fade_slot(fade_action),b->heading,start,blend);
            fade.preserve_heading=1;
            return fade;
        }
    }
    switch(r->dest){
    case MIX_THRUST:return enter(s,o,W_THRUST,r->keys);
    case RISE_FORESIGHT:case RISE_SHEATHE:{
        WDecision d=enter(s,o,r->dest==RISE_FORESIGHT?W_FORESIGHT:W_SHEATHE,r->keys);
        if(r->dest==RISE_SHEATHE&&turn)d.heading=s->heading=heading;
        else if(d.move==W_SACRED && b->magnitude<50 && s->silk_follow_magnitude>=50)
            d.heading=s->heading=s->silk_follow_heading;
        if(r->state==RISE_FOLLOWUP_THRUST_NODE)d.blend=r->dest==RISE_FORESIGHT?20:10;
        if(r->state==RISE_SPIRIT_UPPER_NODE)d.blend=r->dest==RISE_FORESIGHT?20:10;
        if(r->state==108||r->state==111||r->state==125||r->state==155||spirit_one||
           spirit_landing||jump_landing)d.blend=10;
        if(r->state==109)d.blend=20;
        if(r->state==112)d.blend=16;
        return d;
    }
    case RISE_ROLL:{
        MLObservation aim=*b;
        aim.input_heading=s->silk_follow_heading;
        aim.magnitude=s->silk_follow_magnitude;
        if(r->state==RISE_DRAWN_RUN_NODE)aim.magnitude=0;
        WDecision roll=world_recovery_roll(s,&aim);
        if(r->state==RISE_DRAWN_RUN_NODE||r->state==RISE_DRAWN_STOP_NODE){
            roll.slot=RISE_ROLL_FRONT_SLOT;
            roll.heading=aim.magnitude>=50?aim.input_heading:b->heading;
            roll.blend=10;
        }
        if(r->state==RISE_FRONT_EVADE_NODE||climbing||ledge||evade_walk){
            roll.slot=RISE_ROLL_FRONT_SLOT;
            roll.heading=aim.magnitude>=50?aim.input_heading:b->heading;
            if(evade_walk && roll.heading!=b->heading){
                roll.source=W_ROUTE_EVADE_GAIT_ROLL;
                roll.turn_heading=roll.heading;
                roll.heading=b->heading;
            }
            roll.blend=r->state==RISE_MID_STEP_NODE?20:10;
        }
        if(r->state==112||r->state==147||r->state==154||r->state==155)roll.blend=20;
        if(r->state==108||r->state==111||r->state==125||r->state==RISE_SPIRIT_UPPER_NODE||
           r->state==RISE_FOLLOWUP_THRUST_NODE||
           spirit_one||spirit_landing||jump_landing)roll.blend=10;
        return roll;
    }
    case RISE_DRAWN_RUN_OVERHEAD:case RISE_DRAWN_RUN_SPIRIT:{
        WDecision d=w_silk_begin(s,o,r->dest==RISE_DRAWN_RUN_OVERHEAD?W_DRAWN_RUN_ATTACK:W_DRAWN_RUN_SPIRIT);
        d.blend=evade_walk?10:20;
        if(climbing)d.start=10;
        if(evade_walk && d.heading!=b->heading){
            s->turn_origin=b->heading;
            s->turn_delta=ml_heading_delta(d.heading,b->heading);
            s->turn_duration=d.blend;
            d.heading=b->heading;
        }
        return d;
    }
    case RISE_EVADE_OVERHEAD:case RISE_EVADE_SPIRIT:{
        unsigned spirit=r->dest==RISE_EVADE_SPIRIT;
        unsigned front=r->state==RISE_FRONT_EVADE_NODE;
        WDecision d=w_silk_begin(s,o,spirit?W_EVADE_SPIRIT:W_EVADE_OVERHEAD);
        d.heading=s->heading=b->heading;
        d.start=front?0:spirit?10:5;
        d.blend=front||r->state==RISE_BACK_EVADE_NODE?10:0;
        return d;
    }
    case RISE_TEMPERED_UPPER:return w_thrust_link(s,o,W_TEMPERED_THRUST_UPPER,20);
    case RISE_TEMPERED_FADE:return w_thrust_link(s,o,W_TEMPERED_THRUST_FADE,20);
    case RISE_TEMPERED_SPIRIT:return w_thrust_link(s,o,W_TEMPERED_THRUST_SPIRIT,20);
    case RISE_PUT:{
        WDecision d=w_leave(s);
        d.kind=W_PUT_AWAY;
        if(evade_walk)d.native_action=3;
        if(r->state==155)d.blend=20;
        if(r->state==112||spirit_landing||jump_landing||evade_walk||
           (r->state>=RISE_FRONT_EVADE_NODE&&r->state<=RISE_BACK_EVADE_NODE))
            d.blend=10;
        return d;
    }
    case RISE_UPPER:
        if(r->state==RISE_FRONT_EVADE_NODE)return w_silk_native(s,25,37,b->heading,8,8);
        if(r->state==RISE_LEFT_EVADE_NODE||r->state==RISE_RIGHT_EVADE_NODE||r->state==RISE_BACK_EVADE_NODE)
            return w_silk_native(s,25,37,b->heading,0,10);
        if(r->state==104&&o->thrust_links_ready)return w_thrust_link(s,o,W_TEMPERED_THRUST_UPPER,10);
        if(r->state==RISE_LAND_MID)return rise_landing_native(s,25,37,W_ROUTE_UPPER_COMBO,heading);
        if(spirit_landing){
            WDecision d=w_silk_native(s,25,37,b->heading,0,10);
            d.source=W_ROUTE_UPPER_COMBO;
            return d;
        }
        if(r->state==107||r->state==110)return w_silk_native(s,25,37,b->heading,0,r->state==107?10:20);
        action=25;break;
    case RISE_SECOND:
        if(jump_landing)return w_silk_native(s,5,34,b->heading,0,10);
        if(r->state==154)return w_silk_native(s,5,34,b->heading,10,10);
        if(r->state==RISE_SPIRIT_UPPER_NODE&&o->spirit_upper_links_ready)
            return w_spirit_upper_link(s,o,W_SPIRIT_UPPER_SECOND,20);
        if(r->state==105&&o->spirit_upper_links_ready)
            return w_spirit_upper_link(s,o,W_SPIRIT_UPPER_SECOND,10);
        action=5;break;
    case RISE_POKE:
        if(r->state==RISE_BACK_EVADE_NODE)return w_silk_native(s,4,36,b->heading,0,20);
        if(climbing)return w_silk_native(s,4,36,b->heading,0,climb_attack_blend);
        if(r->state==125&&o->draw_double_links_ready){
            WDecision link=w_silk_begin(s,o,W_DRAW_DOUBLE_THRUST_LINK);
            link.heading=s->heading=b->heading;
            link.blend=6;
            return link;
        }
        if(jump_landing)return rise_landing_native(s,4,36,0,heading);
        if(r->state==RISE_DRAWN_RUN_NODE||r->state==RISE_DRAWN_STOP_NODE||evade_walk||ledge)
            return w_silk_native(s,4,36,b->heading,0,10);
        if(r->state==154)return w_silk_native(s,4,36,b->heading,10,10);
        action=4;break;
    case RISE_INSERT_POKE:
        if(r->state==RISE_LAND_LOW)return rise_landing_native(s,4,36,W_ROUTE_THRUST_COMBO,heading);
        if(spirit_one&&o->spirit_one_thrust_ready){
            WDecision link=w_silk_begin(s,o,W_SPIRIT_ONE_THRUST_LINK);
            link.heading=s->heading=b->heading;
            link.blend=20;
            return link;
        }
        action=22;break;
    case RISE_DIRECTED_FADE:case RISE_FADE:{
        if((r->state==101||r->state==203)&&o->overhead_fade_ready)
            return w_spirit_upper_link(s,o,W_OVERHEAD_FADE,r->state==203?20:10);
        if(r->state==104&&o->thrust_links_ready)return w_thrust_link(s,o,W_TEMPERED_THRUST_FADE,10);
        if(r->state==RISE_DRAWN_RUN_NODE||r->state==RISE_DRAWN_STOP_NODE||evade_walk||ledge)
            return w_silk_native(s,8,35,b->heading,0,10);
        if(r->state==108||r->state==125||spirit_landing||jump_landing)
            return w_silk_native(s,8,35,b->heading,0,10);
        if(r->state==RISE_SPIRIT_UPPER_NODE&&o->spirit_upper_links_ready)
            return w_spirit_upper_link(s,o,W_SPIRIT_UPPER_FADE,20);
        if(r->state==105&&o->spirit_upper_links_ready)
            return w_spirit_upper_link(s,o,W_UPPER_FADE,10);
        unsigned spirit_two=r->state==107&&o->spirit_two_fade_ready;
        if(spirit_two||((spirit_one||r->state==111||r->state==154)&&o->fade_link_ready)){
            WDecision link=w_silk_begin(s,o,spirit_two?W_SPIRIT_TWO_FADE:W_FADE_LINK);
            link.heading=s->heading=b->heading;
            link.blend=spirit_two?10:20;
            return link;
        }
        action=8;break;
    }
    case RISE_FIRST:
        if(r->state==105&&o->upper_first_ready)return w_spirit_upper_link(s,o,W_UPPER_FIRST,10);
        action=b->gauge>=15?16:17;
        if(jump_landing)return rise_landing_native(s,action,38,0,heading);
        if(ledge||r->state==RISE_DRAWN_STOP_NODE)return w_silk_native(s,action,38,b->heading,0,10);
        break;
    case RISE_SPIRIT_II:
        if(r->state==154)return w_silk_native(s,23,39,b->heading,10,10);
        if(r->state==RISE_LAND_LOW)return rise_landing_native(s,23,39,0,heading);
        if(spirit_one)return w_silk_native(s,23,39,b->heading,0,10);
        if(r->state==125&&o->draw_double_links_ready){
            WDecision link=w_silk_begin(s,o,W_DRAW_DOUBLE_SPIRIT_LINK);
            link.heading=s->heading=b->heading;
            link.start=4;link.blend=10;
            return link;
        }
        action=23;break;
    case RISE_BRANCH:
        action=divides?WORLD_DIVIDING_REQUEST:26;
        step=divides&&b->magnitude>=50;
        if(r->state==RISE_SPIRIT_UPPER_NODE&&o->spirit_upper_links_ready)
            return w_spirit_upper_link(s,o,!divides?W_SPIRIT_UPPER_THIRD:
                step?W_SPIRIT_UPPER_DIVIDING_STEP:W_SPIRIT_UPPER_DIVIDING,20);
        if(divides&&o->dividing_link_ready&&(r->state==107||r->state==155||spirit_landing)){
            WDecision link=w_silk_begin(s,o,step?W_DIVIDING_LINK_STEP:W_DIVIDING_LINK_STILL);
            link.blend=10;
            return link;
        }
        if(!divides&&(r->state==107||r->state==155||spirit_landing))
            return w_silk_native(s,26,40,b->heading,0,10);
        break;
    case RISE_STEP: action=48;break;
    case RISE_ROUND:
        return w_silk_native(s,30,41,b->heading,0,10);
    case RISE_RECKON: {
        WDecision finish=w_silk_native(s,WORLD_RECKONING_ACTION,46,w_rise_aim(&landing_aim,30),0,10);
        finish.preserve_heading=1;
        return finish;
    }
    case RISE_OVERHEAD:
        if(ledge||r->state==RISE_DRAWN_STOP_NODE)return w_silk_native(s,0,33,b->heading,0,10);
        if(climbing)return w_silk_native(s,0,33,b->heading,16,climb_attack_blend);
        if(evade_walk)return w_silk_native(s,0,33,b->heading,r->end?0:10,10);
        if(r->state==155)return w_silk_native(s,0,33,b->heading,0,20);
        action=0;break;
    }
    WDecision d=w_leave(s);
    d.kind=W_NATIVE;d.native_action=action;d.dividing_step=step;
    d.heading=step?b->input_heading:b->heading;
    return d;
}

/* Rise follow-ups specify an execute frame and a PreFrame (buffer length).
 * EndFrame zero has no explicit cutoff. */
static unsigned rise_follow_stage(float frame,unsigned start,unsigned pre,unsigned end)
{
    if(end&&frame>end)return 0;
    return frame>=start?3:frame>=start-pre?1:0;
}

static unsigned rise_follow_start(const RiseCommand *r,unsigned fade_action)
{
    /* atk_102 opens Cmd4 before the lateral Cmd97/98. */
    if(r->state==RISE_LAND_RED_FAR&&r->dest==RISE_DIRECTED_FADE&&fade_action!=8)return 22;
    return r->start;
}

static unsigned rise_walk_input_pending(const WState *s,const MLObservation *b)
{
    if(!s->rise_pending||b->sample_sequence-s->rise_chord_sample>1)return 0;
    unsigned previous=rise_commands[s->rise_pending-1].state;
    return previous==RISE_DRAWN_RUN_NODE||previous==RISE_DRAWN_STOP_NODE;
}

#include "mix_ground.inc"
static WDecision rise_ground_step(WState *s,const WObservation *o,unsigned state,unsigned pressed)
{
    const MLObservation *b=&o->base;
    float frame=b->animation_frame;
    unsigned climbing=state>=RISE_SMALL_STEP_NODE&&state<=RISE_HIGH_STEP_NODE;
    unsigned ledge=state>=RISE_LEDGE_NODE_FIRST&&state<=RISE_LEDGE_NODE_LAST;
    /* The large step enters MOT72 F18 after MOT73 F42. */
    if(state==RISE_HIGH_STEP_NODE)frame-=24.f;
    frame-=w_rise_air_landing_offset(state,b->motion);
    state=w_rise_air_landing_family(state);
    if(state==111)frame-=w_dividing_recovery_offset(b->motion);
    if(s->rise_window_bind!=b->bind_generation||s->rise_window_motion!=b->motion){
        s->rise_window_bind=b->bind_generation;
        s->rise_window_motion=b->motion;
        /* Starting, looping and stopping may rebind while X/A is still
         * waiting for its other button. Keep the originally accepted edge. */
        if((state!=RISE_DRAWN_RUN_NODE&&state!=RISE_DRAWN_STOP_NODE)||!rise_walk_input_pending(s,b)){
            s->rise_pending=0;
            s->rise_chord_first=0;
            s->rise_chord_time=0;
        }
    }
    s->rise_chord_sample=b->sample_sequence;
    unsigned keys=mix_ground_keys(s,state,pressed);
    if(keys){
        const unsigned fade_action=w_rise_fade_action(b->heading,b->input_heading,b->magnitude);
        for(unsigned i=0;i<sizeof(rise_commands)/sizeof(*rise_commands);++i){
            const RiseCommand *r=rise_commands+i;
            if(r->state!=state||r->keys!=keys||b->gauge<r->gauge)continue;
            if(r->success&&!s->counter_success)continue;
            if(state==RISE_BACK_EVADE_NODE&&keys==ML_A){
                /* esc_back2: Cmd142 (AtkNeutralA) opens at F60. At F70
                 * the preceding Cmd1 (AtkA) edge also executes. */
                if(r->dest==RISE_UPPER&&b->magnitude>=50)continue;
                if(r->dest==RISE_POKE&&b->magnitude<50&&frame<r->start)continue;
            }
            if(rise_follow_stage(frame,rise_follow_start(r,fade_action),r->pre,r->end)){
                s->rise_pending=i+1;
                if(r->dest==RISE_ROLL||r->dest==RISE_SHEATHE||r->dest==RISE_RECKON||state==147||rise_landing_turn(r)){
                    s->silk_follow_heading=b->input_heading;
                    s->silk_follow_magnitude=b->magnitude;
                }
                if(r->dest==RISE_DIRECTED_FADE||r->dest==RISE_TEMPERED_FADE)
                    s->rise_fade_action=fade_action;
                break;
            }
        }
    }
    if(s->rise_pending){
        const RiseCommand *r=rise_commands+s->rise_pending-1;
        unsigned stage=rise_follow_stage(frame,rise_follow_start(r,s->rise_fade_action),r->pre,r->end);
        if(stage==3 && (!climbing||o->grounded) &&
           b->gauge>=r->gauge){
            s->rise_pending=0;
            return rise_follow(s,o,r);
        }
        if(!stage)s->rise_pending=0;
        else if(!s->move&&b->gauge>=r->gauge)return (WDecision){0};
    }
    unsigned climb_exit=state==RISE_SMALL_STEP_NODE?32:state==RISE_MID_STEP_NODE?52:54;
    if(climbing&&o->grounded&&b->magnitude>=50&&frame>=climb_exit){
        WDecision d=w_swap_native(s,0,b->heading);
        d.native_state=2;
        d.source=W_ROUTE_EVADE_GAIT;
        d.slot=RISE_DRAWN_RUN_LOOP_SLOT;
        d.start=state==RISE_HIGH_STEP_NODE?8:6;
        d.blend=16;
        return d;
    }
    if(ledge){
        unsigned kind=state-RISE_LEDGE_NODE_FIRST;
        unsigned end=kind<RISE_LEDGE_BIG_STILL-1?30:46;
        if(b->motion_finished||frame>=end){
            if(b->magnitude>=50){
                WDecision d=w_swap_native(s,0,b->heading);
                d.native_state=2;
                d.source=W_ROUTE_EVADE_GAIT;
                d.slot=RISE_DRAWN_RUN_LOOP_SLOT;
                d.start=kind==RISE_LEDGE_SMALL_RUN-1?26:0;
                d.blend=kind==RISE_LEDGE_SMALL_RUN-1?5:10;
                return d;
            }
            WDecision d=w_leave(s);
            d.kind=W_IDLE;
            return d;
        }
    }
    if(o->evade_gait_ready&&b->magnitude>=50){
        unsigned front=state==RISE_FRONT_EVADE_NODE,back=state==RISE_BACK_EVADE_NODE;
        unsigned bridge=front&&frame>=32.f&&frame<=46.f;
        unsigned open=front?50:back?84:40;
        if(bridge||frame>=open){
            WDecision d=w_swap_native(s,0,b->heading);
            d.native_state=2;
            d.source=W_ROUTE_EVADE_GAIT;
            d.slot=RISE_DRAWN_RUN_LOOP_SLOT;
            d.start=front?0:back?48:44;
            d.blend=front?20:back?16:18;
            if(bridge){
                int turn=ml_heading_delta(b->input_heading,b->heading);
                unsigned reverse=turn>=24576||turn<=-24576;
                d.slot=reverse?RISE_EVADE_WALK_BACK_SLOT:RISE_EVADE_WALK_FORWARD_SLOT;
                d.blend=reverse?10:16;
            }
            return d;
        }
    }
    /* The weapon-off phase of MOT109 can cancel into run_start. */
    if(state==109&&w_round_recovery(o->state,b->native_action,b->motion)&&
       b->magnitude>=50&&!s->rise_chord_first){
        WDecision d=w_swap_native(s,b->magnitude>=110?1:0,b->heading);
        d.native_state=2;
        return d;
    }
    if(o->drawn_walk_ready&&b->magnitude>=50){
        /* GU can publish the requested attack ID a tick before its motion.
         * The outgoing poke/fade clock must not cancel that new attack. */
        unsigned start=state==104&&b->native_action==4?110:
            state==103&&b->native_action==8?88:
            (state==113||state==114)&&(b->native_action==28||b->native_action==29)?86:0;
        if(start&&frame>=start){
            WDecision d=w_swap_native(s,0,b->heading);
            d.native_state=2;
            return d;
        }
    }
    if(s->move&&(b->motion_finished||frame>=w_clip(s->source)->length-1)){
        WDecision d=w_leave(s);d.kind=W_IDLE;return d;
    }
    return (WDecision){0};
}


static WDecision world_command_step(WState *s,const WObservation *o,unsigned source,
                                    const WEvent *event,unsigned pressed)
{
    const MLObservation *b=&o->base;
    const float frame=b->animation_frame;
    unsigned fresh=pressed&~s->consumed;
    if(s->move==W_THRUST&&s->hit_success&&o->rank)return enter(s,o,W_RISE,0);
    if(s->move==W_RISE){
        if(b->motion_finished||frame>=w_clip(source)->length-2)return enter(s,o,W_AIR,0);
        return (WDecision){0};
    }
    if(s->move==W_AIR||s->move==W_DOWN){
        if(o->grounded&&frame>0)return enter(s,o,W_LAND,0);
        if(s->move==W_AIR){
            unsigned stage=input_stage(event,WI_A);
            if(stage&&(fresh&(ML_X|ML_A|ML_R)))s->queued=W_DOWN;
            if(stage==3&&s->queued==W_DOWN)return enter(s,o,W_DOWN,ML_R|ML_X|ML_A);
            if(frame>=60||b->motion_finished)return enter(s,o,W_DOWN,0);
        }
        return (WDecision){0};
    }
    if(!s->move&&o->grounded&&!o->drawn_step&&!o->drawn_ledge_land&&mix_rx(&s->keys,fresh)){
        if((o->state==1||o->state==2)&&b->native_action<=5)
            return enter(s,o,W_THRUST,ML_R|ML_X);
        /* GU's stationary Spirit I starts at F8. Payment belongs to the
         * actual starter only. No credit on a dry or cost-free opener. */
        if(o->state==16&&s->keys.opening&&(s->keys.ready|s->keys.waiting)==(ML_R|ML_X)&&frame<18&&
           ((b->native_action==0&&b->motion==0x565)||
            ((b->native_action==16||b->native_action==17)&&b->motion==0x568))){
            WDecision d=enter(s,o,W_THRUST,ML_R|ML_X);
            if(b->native_action==16)d.gauge_delta=s->keys.debit;
            return d;
        }
    }
    if(o->drawn_step&&!s->move)
        return rise_ground_step(s,o,RISE_SMALL_STEP_NODE+o->drawn_step-1,pressed);
    if(o->drawn_ledge_land&&!s->move)
        return rise_ground_step(s,o,RISE_LEDGE_NODE_FIRST+o->drawn_ledge_land-1,pressed);
    if(o->grounded){
        unsigned state=0;
        switch(s->move){
        case W_NONE:
            state=o->evade_attacks?RISE_FRONT_EVADE_NODE+(b->motion-0x500-RISE_ROLL_FRONT_SLOT):
                o->evade_gait_slot==RISE_EVADE_WALK_FORWARD_SLOT?RISE_EVADE_WALK_FORWARD_NODE:
                o->evade_gait_slot==RISE_EVADE_WALK_BACK_SLOT?RISE_EVADE_WALK_BACK_NODE:
                o->drawn_attacks?RISE_DRAWN_RUN_NODE:
                o->drawn_walk_stopping?RISE_DRAWN_STOP_NODE:o->thrust_followup?RISE_FOLLOWUP_THRUST_NODE:
                o->upper_followup?RISE_SPIRIT_UPPER_NODE:
                w_rise_command_state(o);
            break;
        case W_THRUST:state=MIX_STAB;break;
        case W_LAND:state=MIX_LAND;break;
        case W_DRAW_DOUBLE:state=125;break;
        case W_FORESIGHT:state=147;break;
        case W_SMALL:state=154;break;
        case W_BIG:state=155;break;
        case W_SHEATHE:{
            unsigned fast=s->slot==WORLD_IAI_SHEATHE_FAST_SLOT;
            unsigned x_frame=fast?41:76, r_frame=fast?38:76, hold=fast?63:129;
            float frame=b->animation_frame;
            if((pressed&~s->consumed)&&b->held==ML_R&&frame>=r_frame-4)s->queued=W_BIG;
            if((pressed&~s->consumed)&&b->held==ML_X&&frame>=x_frame-6)s->queued=W_SMALL;
            if((pressed&ML_B)&&b->held==ML_B&&frame>=hold){
                /* atk_152 goes straight to esc_front_cmn, with a 10-frame blend. */
                WDecision roll=world_recovery_roll(s,b);
                roll.slot=RISE_ROLL_FRONT_SLOT;
                roll.source=W_ROUTE_COMMON_ROLL;
                roll.heading=b->magnitude>=50?b->input_heading:b->heading;
                roll.blend=10;
                return roll;
            }
            if(s->queued==W_BIG&&frame>=r_frame)return enter(s,o,W_BIG,ML_R);
            if(s->queued==W_SMALL&&frame>=x_frame)return enter(s,o,W_SMALL,ML_X);
            if(frame>=hold+142||b->motion_finished)return enter(s,o,W_SHEATHE_END,0);
            return (WDecision){0};
        }
        }
        /* The final step can return to idle before the four-tick X/A
         * discriminator expires. Only finish a tap accepted during the step. */
        if(!state&&!s->move&&o->state==1&&b->native_action==0&&rise_walk_input_pending(s,b))
            state=RISE_DRAWN_STOP_NODE;
        if(state)return rise_ground_step(s,o,state,pressed);
    }
    if(s->move==W_SHEATHE_END&&(b->motion_finished||b->animation_frame>=w_clip(s->source)->length-1)){
        WDecision d=w_leave(s);d.kind=W_IDLE;return d;
    }
    return (WDecision){0};
}
