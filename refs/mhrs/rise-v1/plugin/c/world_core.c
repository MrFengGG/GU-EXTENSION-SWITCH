#include "world_core.h"
#include "world_floats.h"
#include "world_roots.h"
#include "world_motion_vm.h"
#include "world_ground_vm.h"

int w_root_heading(unsigned source,float frame)
{
    if(!(frame>=0))return 0;
    for(unsigned i=0;i<sizeof(world_root_tracks)/sizeof(*world_root_tracks);++i){
        const WRootTrack *track=world_root_tracks+i;if(track->source!=source)continue;
        unsigned n=(unsigned)frame;if(n>=track->count)n=track->count-1;
        unsigned next=n+1<track->count?n+1:n;
        float fraction=frame-(float)n;if(fraction>1)fraction=1;
        float value=world_root_angles[track->offset+n];
        value+=(world_root_angles[track->offset+next]-value)*fraction;
        return (int)value;
    }
    return 0;
}

#include "mix_input.inc"

float w_float(unsigned source,unsigned channel,float frame)
{
    for(unsigned i=0;i<sizeof(world_float_tracks)/sizeof(*world_float_tracks);++i){
        const WFloatTrack *track=world_float_tracks+i;
        if(track->source!=source||track->channel!=channel)continue;
        const WFloatKey *keys=world_float_keys+track->offset;unsigned n=0;
        while(n+1<track->count&&keys[n+1].frame<=frame)++n;
        float value=keys[n].value;
        if(n+1<track->count&&keys[n].interpolation==2&&frame>keys[n].frame)
            value+=(keys[n+1].value-value)*(frame-keys[n].frame)/(keys[n+1].frame-keys[n].frame);
        return value;
    }
    return channel==W_FLOAT_SPEED?1:0;
}

const WClip *w_clip(unsigned source)
{
#if ML_WORLD_STYLE_ENHANCED
    /* Slots follow the original MOT order: 161, 162, 163, 164, 170–173. */
    static const WClip sacred[]={
        {W_SACRED_CLOSE,WORLD_SACRED_FIRST_SLOT,168,0,0},
        {W_SACRED_CHARGE,WORLD_SACRED_FIRST_SLOT+2,230,0,0},
        {W_SACRED_AUTO,WORLD_SACRED_FIRST_SLOT+7,91,0,0},
        {W_SACRED_MANUAL,WORLD_SACRED_FIRST_SLOT+1,75,0,0},
        {W_SACRED_RELEASE,WORLD_SACRED_FIRST_SLOT+4,75,0,0},
        {W_SACRED_FINISH,WORLD_SACRED_FIRST_SLOT+5,93,0,0},
        {W_SACRED_FINAL,WORLD_SACRED_FIRST_SLOT+6,151,0,0},
        {W_SACRED_CHARGE_LOOP,WORLD_SACRED_FIRST_SLOT+3,0,0,0}
    };
    if(source>=W_SACRED_CLOSE&&source<=W_SACRED_CHARGE_LOOP)return sacred+(source-W_SACRED_CLOSE);
    static const WClip sacred_steps[]={
        {W_SACRED_STEP_FORWARD,WORLD_SACRED_STEP_FIRST_SLOT,49,0,0},
        {W_SACRED_STEP_LEFT,WORLD_SACRED_STEP_FIRST_SLOT+1,45,0,0},
        {W_SACRED_STEP_RIGHT,WORLD_SACRED_STEP_FIRST_SLOT+2,45,0,0},
        {W_SACRED_STEP_BACK,WORLD_SACRED_STEP_FIRST_SLOT+3,53,0,0}
    };
    if(w_sacred_is_step(source))return sacred_steps+(source-W_SACRED_STEP_FORWARD);
    static const WClip sacred_followups[]={
        {W_SACRED_UPPER_FROM_RELEASE,WORLD_SACRED_UPPER_RELEASE_SLOT,21,0,0},
        {W_SACRED_THRUST_FROM_MANUAL,WORLD_SACRED_THRUST_MANUAL_SLOT,17,0,0},
        {W_SACRED_UPPER_FROM_AUTO,WORLD_SACRED_UPPER_AUTO_SLOT,20,0,0},
        {W_SACRED_SPIRIT_TWO_FROM_AUTO,WORLD_SACRED_SPIRIT_TWO_SLOT,20,0,0},
        {W_SACRED_DIVIDING_LINK,WORLD_SACRED_DIVIDING_LINK_SLOT,13,0,0}
    };
    if(source>=W_SACRED_UPPER_FROM_RELEASE&&source<=W_SACRED_DIVIDING_LINK)
        return sacred_followups+(source-W_SACRED_UPPER_FROM_RELEASE);
    static const WClip draw_double={W_SOURCE_DRAW_DOUBLE,WORLD_DRAW_DOUBLE_SLOT,137,0,0};
    if(source==W_SOURCE_DRAW_DOUBLE)return &draw_double;
    static const WClip silk[]={{W_TEMPERED,53,146,0,0},{W_SERENE_WAIT,54,254,0,0},{W_SERENE_STRIKE,55,111,0,0},
        {W_SAKURA_DRAW,56,78,0,0},{W_SAKURA_CUT,57,58,0,0},{W_SAKURA_END,58,159,0,0},{W_HARVEST,16,167,0,0},
        {W_KICK_DRAW,17,36,0,0},{W_KICK_LEAP,18,82,0,0},{W_KICK_FALL,19,2,0,0},{W_KICK_MISS,20,123,0,0},
        {W_KICK_HIT,21,125,0,0},{W_KICK_DROP,22,2,0,0},{W_KICK_LAND,23,89,0,0},
        {W_KICK_HELM_RISE,24,156,0,0},{W_KICK_HELM_CUT,25,75,0,0},{W_KICK_HELM_FALL,26,41,0,0},
        {W_KICK_HELM_LAND,27,108,0,0},{W_KICK_HELM_GLIDE,31,43,0,0}};
    if(source>=W_TEMPERED&&source<=W_KICK_HELM_GLIDE)return silk+(source-W_TEMPERED);
    static const WClip serene_links[]={
        {W_SERENE_LINK_RISING,WORLD_SERENE_RISING_SLOT,36,0,0},
        {W_SERENE_LINK_SPIRIT,WORLD_SERENE_SPIRIT_SLOT,36,0,0},
        {W_SERENE_LINK_DIVIDING,WORLD_SERENE_STILL_LINK_SLOT,44,0,0},
        {W_SERENE_LINK_STEP,WORLD_SERENE_STEP_LINK_SLOT,41,0,0},
    };
    if(source>=W_SERENE_LINK_RISING&&source<=W_SERENE_LINK_STEP)
        return serene_links+(source-W_SERENE_LINK_RISING);
    static const WClip tempered_thrust_links[]={
        {W_TEMPERED_THRUST_UPPER,WORLD_TEMPERED_UPPER_SLOT,23,0,0},
        {W_TEMPERED_THRUST_FADE,WORLD_TEMPERED_FADE_SLOT,19,0,0},
        {W_TEMPERED_THRUST_SPIRIT,WORLD_TEMPERED_SPIRIT_SLOT,23,0,0},
    };
    if(source>=W_TEMPERED_THRUST_UPPER&&source<=W_TEMPERED_THRUST_SPIRIT)
        return tempered_thrust_links+(source-W_TEMPERED_THRUST_UPPER);
    static const WClip drawn_links[]={{W_DRAWN_RUN_ATTACK,260,49,0,0},{W_DRAWN_RUN_SPIRIT,261,45,0,0}};
    if(source==W_DRAWN_RUN_ATTACK||source==W_DRAWN_RUN_SPIRIT)return drawn_links+(source-W_DRAWN_RUN_ATTACK);
    static const WClip fade_link={W_FADE_LINK,WORLD_FADE_LINK_SLOT,23,0,0};
    if(source==W_FADE_LINK)return &fade_link;
    static const WClip spirit_two_fade={W_SPIRIT_TWO_FADE,WORLD_SPIRIT_TWO_FADE_SLOT,11,0,0};
    if(source==W_SPIRIT_TWO_FADE)return &spirit_two_fade;
    static const WClip spirit_upper_links[]={
        {W_SPIRIT_UPPER_FADE,WORLD_SPIRIT_UPPER_FADE_SLOT,21,0,0},
        {W_SPIRIT_UPPER_THIRD,WORLD_SPIRIT_UPPER_THIRD_SLOT,21,0,0},
        {W_SPIRIT_UPPER_SECOND,WORLD_SPIRIT_UPPER_SECOND_SLOT,29,0,0},
        {W_SPIRIT_UPPER_DIVIDING,WORLD_SPIRIT_UPPER_DIVIDING_SLOT,20,0,0},
        {W_SPIRIT_UPPER_DIVIDING_STEP,WORLD_SPIRIT_UPPER_DIVIDING_SLOT,20,0,0},
    };
    if(source>=W_SPIRIT_UPPER_FADE&&source<=W_SPIRIT_UPPER_DIVIDING_STEP)
        return spirit_upper_links+(source-W_SPIRIT_UPPER_FADE);
    static const WClip draw_double_links[]={
        {W_DRAW_DOUBLE_SPIRIT_LINK,WORLD_DRAW_DOUBLE_SPIRIT_SLOT,42,0,0},
        {W_DRAW_DOUBLE_THRUST_LINK,WORLD_DRAW_DOUBLE_THRUST_SLOT,21,0,0},
    };
    if(source>=W_DRAW_DOUBLE_SPIRIT_LINK&&source<=W_DRAW_DOUBLE_THRUST_LINK)
        return draw_double_links+(source-W_DRAW_DOUBLE_SPIRIT_LINK);
    static const WClip spirit_one_thrust={W_SPIRIT_ONE_THRUST_LINK,WORLD_SPIRIT_ONE_THRUST_SLOT,15,0,0};
    if(source==W_SPIRIT_ONE_THRUST_LINK)return &spirit_one_thrust;
    static const WClip upper_first={W_UPPER_FIRST,WORLD_UPPER_FIRST_SLOT,29,0,0};
    static const WClip upper_fade={W_UPPER_FADE,WORLD_SPIRIT_UPPER_FADE_SLOT,21,0,0};
    static const WClip overhead_fade={W_OVERHEAD_FADE,WORLD_OVERHEAD_FADE_SLOT,25,0,0};
    if(source==W_UPPER_FIRST)return &upper_first;
    if(source==W_UPPER_FADE)return &upper_fade;
    if(source==W_OVERHEAD_FADE)return &overhead_fade;
    static const WClip evade_links[]={
        {W_EVADE_OVERHEAD,WORLD_EVADE_OVERHEAD_SLOT,30,0,0},
        {W_EVADE_SPIRIT,WORLD_EVADE_SPIRIT_SLOT,50,0,0},
    };
    if(source>=W_EVADE_OVERHEAD&&source<=W_EVADE_SPIRIT)return evade_links+(source-W_EVADE_OVERHEAD);
    static const WClip iai_follow[]={
        {W_DIVIDING_LINK_STILL,WORLD_DIVIDING_LINK_SLOT,17,0,0},
        {W_DIVIDING_LINK_STEP,WORLD_DIVIDING_LINK_SLOT,17,0,0},
        {W_IAI_REDRAW,WORLD_IAI_REDRAW_SLOT,33,0,0}
    };
    if(source>=W_DIVIDING_LINK_STILL&&source<=W_IAI_REDRAW)
        return iai_follow+(source-W_DIVIDING_LINK_STILL);
    static const WClip swap[]={
        {W_SWAP_DRAWN,WORLD_SWAP_FIRST_SLOT,97,0,0},
        {W_SWAP_SHEATHED,WORLD_SWAP_FIRST_SLOT+1,129,0,0},
        {W_SWAP_SPRINT,WORLD_SWAP_FIRST_SLOT+2,33,0,0},
        {W_SWAP_EVADE_FORWARD,WORLD_SWAP_FIRST_SLOT+3,106,0,0},
        {W_SWAP_EVADE_RIGHT,WORLD_SWAP_FIRST_SLOT+4,107,0,0},
        {W_SWAP_EVADE_BACK,WORLD_SWAP_FIRST_SLOT+5,110,0,0},
        {W_SWAP_EVADE_LEFT,WORLD_SWAP_FIRST_SLOT+6,107,0,0},
        {W_SWAP_UPPER_START,WORLD_SWAP_FIRST_SLOT+7,18,0,0},
        {W_SWAP_SPIRIT_START,WORLD_SWAP_FIRST_SLOT+8,42,0,0},
    };
    if(source>=W_SWAP_DRAWN&&source<=W_SWAP_SPIRIT_START)return swap+(source-W_SWAP_DRAWN);
#endif
    for(unsigned i=0;i<sizeof(world_clips)/sizeof(*world_clips);++i)
        if(world_clips[i].source==source)return world_clips+i;
    return 0;
}
const WEvent *w_event(unsigned source,float frame)
{
    /* World landing TIMLs 149/154. On 149 the sheath remains available
     * after F130, when the Foresight window has already closed. */
    if(source==149||source==154){
        static const WEvent landing[]={
            {.input={1u<<14,0,(1u<<22)|(1u<<8)}}, {.input={3u<<14,0,(3u<<22)|(3u<<8)}}, {.input={3u<<14}}
        };
        unsigned spirit=source==154;
        if(!(frame>=(spirit?5:60)&&frame<(spirit?60:151)))return 0;
        if(!spirit&&frame>=130)return landing+2;
        return landing+(frame>=(spirit?10:70));
    }
    const WClip *c=w_clip(source);if(!c||!c->count||!(frame>=0))return 0;
    const WEvent *e=world_events+c->offset;unsigned i=1;
    while(i<c->count&&e[i].frame<=frame)++i;
    return e+i-1;
}
unsigned w_source(unsigned motion)
{
    if((motion>>8)!=5)return 0;
    unsigned n=motion-0x500;
#if ML_WORLD_STYLE_ENHANCED
    if(n>=WORLD_SWAP_FIRST_SLOT&&n<=WORLD_SWAP_LAST_SLOT)
        return W_SWAP_DRAWN+n-WORLD_SWAP_FIRST_SLOT;
#endif
    for(unsigned i=0;i<sizeof(world_clips)/sizeof(*world_clips);++i)
        if(world_clips[i].slot&&world_clips[i].slot==n)return world_clips[i].source;
    if(n>=101&&n<=108)return n;
    if(n==127)return 109;
    if(n==128)return 127;
    if(n==129)return 128;
    if(n==130||n==131)return 110;
    return 0;
}
/* Stock Guild weapon commands. Hunter Arts and airborne actions have their
 * own dispatch and can share a pose with a ground attack during transitions. */
unsigned w_guild_attack(unsigned action)
{
    return action<=14 || (action>=16 && action<=30) || (action>=48 && action<=50);
}
unsigned w_guild_spirit_opener(unsigned action,unsigned motion,unsigned previous)
{
    /* Native upper 25 after ordinary thrust is the same pose as the
     * insertion after Spirit II. Only the former restarts at Spirit I. */
    return (action==4&&motion==0x569) ||
        (motion==0x56b&&(action==7||action==41||(action==25&&(previous==4||previous==22))));
}
unsigned w_guild_source(unsigned state,unsigned action,unsigned motion)
{
    if((state==1||state==2)&&action<=5)return 1;
    if(state!=16)return 0;
#if ML_WORLD_STYLE_ENHANCED
    if(action==76&&(motion==0x59a||motion==0x59c))return 154;
    if(action==76&&motion==0x565)return 149;
#endif
    if(action>=72&&action<=75&&(motion==0x59a||motion==0x59c||motion==0x568))return 154;
    if(w_rise_jump_slash(action)&&motion==0x565)return 149;
    if(((action>=42&&action<=47)||(action>=76&&action<=81))&&motion==0x568)return 154;
    if(action==41&&motion==0x56b)return 107;
    if(!w_guild_attack(action))return 0;
    unsigned slot=motion-0x500;
    if(action>=48){
        if((action==48||action==49)&&(slot==130||slot==131))return 110;
        return action==50&&slot==108?108:0;
    }
    if(action==22&&(slot==105||slot==112))return 112;
    if(slot>=101&&slot<=108)return slot;
    
    if(slot>=127&&slot<=131)return w_source(motion);
    return 0;
}
unsigned w_foresight_stage(unsigned source,const WEvent *e)
{
    if(!e||source==306||source==109||source==170)return 0;
    return (e->input[2]>>22)&3;
}
unsigned w_action(unsigned move){return move?239u+move:0;}
unsigned w_private(unsigned state,unsigned action)
{
    return state==16&&action>=240&&action<=250+4*ML_WORLD_STYLE_ENHANCED;
}
void w_reset(WState *s){*s=(WState){0};}
static unsigned source_for(unsigned move,unsigned rank)
{
    static const unsigned ids[]={0,140,170,171,172,173,174,306,307,308,312,0,W_SACRED_CLOSE,W_SOURCE_DRAW_DOUBLE};
    return move==W_BIG?308+(rank>3?0:rank):ids[move];
}
static unsigned chord(unsigned held)
{
    if(!(held&ML_R))return 0;
    if(held&ML_B)return W_SHEATHE;
    if(held&ML_A)return W_FORESIGHT;
    if(!ML_WORLD_STYLE_ENHANCED&&(held&ML_X))return W_THRUST;
    return 0;
}
static unsigned input_stage(const WEvent *e,WInput input)
{
    return e?(e->input[input.word]>>input.shift)&3:0;
}
static WInput move_input(unsigned move)
{
    return move==W_SHEATHE?WI_SHEATHE:move==W_FORESIGHT?WI_FORESIGHT:WI_THRUST;
}
static unsigned input_window_ahead(unsigned source,float frame,WInput input)
{
    const WClip *c=w_clip(source);if(!c)return 0;
    for(unsigned i=0;i<c->count;++i){
        const WEvent *e=world_events+c->offset+i;
        if(e->frame>=frame&&input_stage(e,input))return 1;
    }
    return 0;
}
static unsigned offer(WState *s,const WEvent *e,unsigned source,unsigned choice,
                      unsigned mask,WInput input,unsigned heading)
{
    if(!input_stage(e,input)&&
       (s->move||!e||!input_window_ahead(source,e->frame,input)))return 0;
    if(s->queued!=choice)s->solo_age=0;
    s->queued=choice;s->queued_mask=mask;s->queued_source=source;
    s->queued_word=input.word;s->queued_shift=input.shift;s->queued_heading=heading;
    return 1;
}
/* Raw gesture collection precedes the motion permission consumer in World
 *1232101/1232194. Keep an early R tap through the upcoming TIML window;
 * closed/end intervals and action changes still discard it. */
static unsigned r_window_ahead(unsigned source,float frame)
{
    return input_window_ahead(source,frame,WI_R);
}
/* Source118e405 consumes TIML trigger11.118b790 applies the selected W03
 * threshold/limit;1f755c0 mode2 resolves to2174bc0: t*(2-t), not linear.
 * Keep this separate from command entry: Iai triggers at10/12, FS at45. */
unsigned w_rotation(WState *s,const WObservation *o,unsigned *heading)
{
    const MLObservation *b=&o->base;
    if(!s->move||b->motion!=0x500+s->slot||s->turn_sample==b->sample_sequence)return 0;
    s->turn_sample=b->sample_sequence;
#if ML_WORLD_STYLE_ENHANCED
    if(s->move!=W_BIG&&(s->move<W_THRUST||s->move>W_LAND)){
    float frame=b->animation_frame;
    if(s->move==W_SILK&&s->source==W_KICK_HELM_RISE){
        /* MOT133 uses AngleSpeed SlowM while lining up the downstroke.
         * Carry the latest aim into the automatic or commanded cut. */
        if(o->grounded||frame>=76.f||b->magnitude<50)return 0;
        float step=b->simulation_delta;
        if(!(step>0.f&&step<=6.f))return 0;
        const int max_delta=(int)(626.f*step); /* 0.06 rad per 60 Hz tick. */
        int delta=ml_heading_delta(b->input_heading,b->heading);
        if(delta>max_delta)delta=max_delta;
        if(delta<-max_delta)delta=-max_delta;
        *heading=s->heading=(b->heading+delta)&65535u;
        return delta!=0;
    }
    if(s->move==W_FORESIGHT){
        /* MOT147 changes its aim on the return cut. The empty-gauge
         * branch leaves at F46 and uses a shorter blend. */
        unsigned start=s->foresight_gauge?48:46;
        if(!s->turn_seen&&frame>=start){
            s->turn_seen=1;
            int delta=b->magnitude>=50?ml_heading_delta(b->input_heading,b->heading):0;
            if(delta>16384)delta=16384;
            if(delta<-16384)delta=-16384;
            if(delta){
                s->turn_origin=b->heading;
                s->turn_delta=delta;
                s->turn_age=frame;
                s->turn_duration=s->foresight_gauge?10.f:5.f;
            }
        }
        frame-=s->turn_age;
    }else if(s->move!=W_SHEATHE&&s->move!=W_SACRED&&
             (s->move!=W_SILK||s->source!=W_DRAWN_RUN_SPIRIT))return 0;
    if(!(s->turn_duration>0))return 0;
    /* Reach the new aim over the source entry blend. */
    float t=frame/s->turn_duration;
    if(!(t>=0))return 0;
    if(t>=1){t=1;s->turn_duration=0;}
    *heading=(s->turn_origin+(int)((float)s->turn_delta*t*t*(3.f-2.f*t)))&65535u;
    return 1;
    }
#endif
    float dt=b->simulation_delta/60.0f;
    if(!(dt>0&&dt<.5f))return 0;
    unsigned minimum=0,maximum=0,clamp=0;float duration=0;
    if(s->move==W_THRUST){minimum=5461;maximum=8192;duration=.2f;}
    else if(s->move==W_FORESIGHT){minimum=8192;maximum=10923;duration=.08f;}
    else if(s->move==W_DOWN){minimum=8192;maximum=65536;duration=.2f;}
    else if(s->move==W_SMALL||s->move==W_BIG){minimum=3641;maximum=10923;clamp=1;duration=.02f;}
    const WEvent *e=w_event(s->source,b->animation_frame);
    if(duration&&!s->turn_seen&&e&&(e->trigger&2048u)){
        s->turn_seen=1;
        int delta=ml_heading_delta(b->input_heading,b->heading);
        unsigned magnitude=(unsigned)(delta<0?-delta:delta);
        if(b->magnitude>=50&&magnitude>=minimum){
            if(maximum<65536){
                if(!clamp||magnitude>maximum)delta=delta<0?-(int)maximum:(int)maximum;
            }
            s->turn_origin=b->heading;s->turn_delta=delta;
            s->turn_duration=duration;s->turn_age=0;
        }
    }
    if(!(s->turn_duration>0)){
        /* Common update1f6be8f reads TIML+7c only with stick input and no
         * triggered rotation in progress.1f780b0 ->1c03630 converts the
         * degrees/second * simulation seconds cap to radians. */
        float turn=w_float(s->source,W_FLOAT_TURN,b->animation_frame);
        if(!e||turn<=0||b->magnitude<50){s->turn_fraction=0;return 0;}
        unsigned target=b->input_heading;
        if(e->common&128u)target=(target+32768u)&65535u;
        int delta=ml_heading_delta(target,b->heading);
        float cap=turn*dt*(65536.0f/360.0f)+s->turn_fraction;
        int amount=(int)cap;s->turn_fraction=cap-(float)amount;
        if(delta>amount)delta=amount;
        else if(delta< -amount)delta= -amount;
        else s->turn_fraction=0;
        *heading=(b->heading+delta)&65535u;s->heading=*heading;return delta!=0;
    }
    s->turn_age+=dt;float t=s->turn_age/s->turn_duration;if(t>1)t=1;
    *heading=(s->turn_origin+(int)((float)s->turn_delta*t*(2-t)))&65535u;
    s->heading=*heading;if(t>=1)s->turn_duration=0;
    return 1;
}
WDecision w_leave(WState *s)
{
    WDecision d={0};
    if(s->move==W_GROUND&&s->ground_node==5&&s->hit_success&&!s->rank_paid){
        d.rank_delta=1;d.gauge_clear=1;
    }
    /* Native cIaigiriH::exit settles a missed counter even when interrupted
     * before its frame-37 trigger. A successful counter does not spend a tier. */
    if(s->move==W_BIG&&!s->rank_paid){
        if(s->world_iai){if(!s->counter_success&&s->rank)d.rank_delta=-1;}
        /* A native interrupt can exit after the hit callback, before w_step. */
        else if(s->iai_counter_hit&&s->rank<3)d.rank_delta=1;
    }
    if(s->helm_cost_pending&&s->rank)d.rank_delta-=1;
    s->helm_cost_pending=0;
    s->iai_armed_partners=s->iai_blocked_solo=s->put_away_buffered=s->reckoning_buffered=0;
#if ML_WORLD_STYLE_ENHANCED
    s->world_iai=s->iai_counter_hit=0;s->foresight_round_buffered=0;
    s->sacred_follow_keys=s->swap_page=s->swap_follow=0;
#endif
    s->move=s->bound=s->queued=0;s->source=s->slot=0;s->ground_node=s->main_source=0;return d;
}
static WDecision enter(WState *s,const WObservation *o,unsigned move,unsigned mask)
{
#if ML_WORLD_STYLE_ENHANCED
    if(move==W_SHEATHE&&world_book_sacred(o->setting_changes,o->blue_scroll))move=W_SACRED;
    if(move==W_SACRED){
        s->sacred_frame=0;s->sacred_charge=0;s->sacred_release=0;s->sacred_step_queued=0;
    }
#endif
    /* Source down::exit bypasses settlement only for land (action0x5c).
     * Land starts weapon23a8=0.5; leaving that sequence settles immediately. */
    unsigned transfer=move==W_LAND&&((s->move==W_DOWN&&s->helm_cost_pending)||(s->move==W_AIR&&o->rank));
    if(transfer)s->helm_cost_pending=0;
    unsigned previous=s->source;
    WDecision d=w_leave(s);d.kind=W_ENTER;d.move=move;
    s->world_iai=move==W_BIG ? ((o->setting_changes>>26)&1) : 0;
    s->move=move;s->rank=o->rank;s->source=source_for(move,o->rank);
    s->slot=w_clip(s->source)->slot;s->bound=0;s->last_frame=0;
#if ML_WORLD_STYLE_ENHANCED
    if(move==W_SHEATHE){
        s->sheathe_level=world_special_quick_level(o->setting_changes);
        /* Lv3 uses its dedicated Bank 100 MOT156 opener. */
        if(s->sheathe_level==3)s->slot=WORLD_IAI_SHEATHE_FAST_SLOT;
    }else if(move==W_SACRED){
        s->sheathe_level=world_sacred_quick_level(o->setting_changes);
    }
#endif
    s->counter_success=s->hit_success=s->rank_paid=s->follow_ready=0;
    s->hold_seconds=0;s->consumed|=mask;s->queued=0;
    s->ground_node=s->main_source=0;s->entry_start=0;
    s->turn_seen=0;s->turn_sample=0;s->turn_duration=s->turn_fraction=0;
    s->heading=o->base.heading;
    if(o->base.magnitude>=50&&move!=W_SMALL&&move!=W_BIG&&move!=W_THRUST&&
       move!=W_DOWN&&move!=W_RISE&&move!=W_LAND&&move!=W_AIR)
        s->heading=o->base.input_heading;
    if(o->base.magnitude>=50 && (move==W_AIR || (ML_WORLD_STYLE_ENHANCED && move==W_SMALL))){
        /* Sunbreak atk_151/152/156 -> atk_155: StateInitOption type 4
         * samples the stick at entry and limits yaw to 60 degrees per side.
         * Small Iai shares this entry rule in the Rise port.
         * World jump entry independently uses the same cap (W03+9e0). */
        int delta=ml_heading_delta(o->base.input_heading,s->heading);
        if(delta>10923)delta=10923;else if(delta< -10923)delta= -10923;
        s->heading=(s->heading+delta)&65535u;
    }
    d.source=s->source;d.slot=s->slot;d.heading=s->heading;
#if ML_WORLD_STYLE_ENHANCED
    if(move==W_SACRED||move==W_DRAW_DOUBLE||move==W_BIG||move==W_SMALL||move==W_FORESIGHT||move==W_SHEATHE||move==W_SHEATHE_END){
        d.motion_contract=1;d.speed=1;d.blend=6;
    }
#endif
    if(move>=W_RISE&&move<=W_LAND){
        const WMotionLink *link=w_motion_link(d.source,previous,W_BANK_W03_00,o->base.animation_frame);
        if(link){d.motion_contract=1;d.start=s->entry_start=link->start;d.blend=link->blend;d.speed=link->speed;}
    }
    if(move==W_FORESIGHT){
        s->foresight_gauge=o->base.gauge>=(ML_WORLD_STYLE_ENHANCED?1u:10u);
#if ML_WORLD_STYLE_ENHANCED
        d.gauge_clear=!o->unhinged_spirit;
#else
        d.gauge_clear=1;
#endif
    }
    if(move==W_DOWN&&o->rank)s->helm_cost_pending=1;
    if(transfer){s->helm_cost_pending=1;s->helm_cost_seconds=.5f;}
    return d;
}
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
WDecision w_draw_double(WState *s,const WObservation *o)
{
    WDecision d=enter(s,o,W_DRAW_DOUBLE,ML_X);
    d.motion_contract=1;d.speed=1;
    /* run_continue requests 4 frames. The walk and dash entries use 10. */
    d.blend=o->state==2&&o->base.native_action==1?4:10;
    if(o->state==2)d.heading=s->heading=o->base.heading;
    return d;
}
#endif
static WDecision combine(WDecision earned,WDecision next)
{
    next.rank_delta+=earned.rank_delta;
    next.gauge_clear|=earned.gauge_clear;next.gauge_fill|=earned.gauge_fill;
    if(earned.regen_seconds>next.regen_seconds)next.regen_seconds=earned.regen_seconds;
    return next;
}
#if ML_WORLD_INPUT_VM || ML_WORLD_STYLE_ENHANCED
static WDecision world_recovery_roll(WState *s,const MLObservation *b)
{
    WDecision d=w_leave(s);d.kind=W_ROLL;
    if(ML_WORLD_STYLE_ENHANCED){
#if ML_WORLD_STYLE_ENHANCED
        d.slot=w_rise_roll_slot(b);
        d.heading=d.slot==RISE_ROLL_FRONT_SLOT&&b->magnitude>=50?b->input_heading:b->heading;
#endif
    }else if(world_attack_back(b)){
        d.slot=WORLD_BACK_ROLL_SLOT;
        d.heading=b->heading;
    }else d.heading=b->magnitude>=50?b->input_heading:b->heading;
    return d;
}
#endif
#if ML_WORLD_STYLE_ENHANCED
static unsigned w_rise_fade_action(unsigned heading,unsigned direction,unsigned magnitude)
{
    if(magnitude<50)return 8;
    int angle=ml_heading_delta(direction,heading);
    if(angle>=8192&&angle<=24576)return 28;
    if(angle<=-8192&&angle>=-24576)return 29;
    return 8;
}

static unsigned w_rise_fade_slot(unsigned action)
{
    return action==29?42:action==28?43:35;
}

static void w_rise_chord_tick(WState *s,const MLObservation *b)
{
    if(s->rise_chord_sample==b->sample_sequence)return;
    s->rise_chord_sample=b->sample_sequence;
    if(b->simulation_delta>0&&b->simulation_delta<30)s->rise_chord_time-=b->simulation_delta;
    /* A native 60 Hz unit step can read back as 1.000003. */
    if(s->rise_chord_time<-.0001f)s->rise_chord_first=0;
}

#include "world_sacred.inc"
#include "world_scroll_swap.inc"
#include "world_silk.inc"

WDecision w_iai_redraw(WState *s,const WObservation *o)
{
    WDecision d=world_book_double_draw(o->setting_changes,o->blue_scroll)?
        enter(s,o,W_DRAW_DOUBLE,ML_X):w_silk_begin(s,o,W_IAI_REDRAW);
    d.start=8;
    d.blend=4;
    s->consumed|=ML_X;
    return d;
}
#endif
static WDecision ground_motion(WState *s,unsigned source,unsigned previous,float frame,unsigned kind)
{
    const WClip *clip=w_clip(source);
    WDecision d={.kind=kind,.move=s->move,.source=source,.heading=s->heading,
                 .motion_contract=1,.speed=1};
    if(!clip){d.kind=W_ABORT;return d;}
    const WMotionLink *link=w_motion_link(source,previous,W_BANK_W03_00,frame);
    if(link){d.start=link->start;d.blend=link->blend;d.speed=link->speed;}
    s->source=source;s->slot=d.slot=clip->slot;s->bound=0;s->entry_start=d.start;
    if(s->queued)s->queued_source=source;
    return d;
}
/* Preserve the helper's LinkMotion as a real preparation phase. The FSM
 * helper's unconditional edge installs that phase on the destination action;
 * it is not a request to skip straight to the destination's main clip. */
static WDecision ground_enter(WState *s,const WObservation *o,unsigned node,unsigned mask)
{
    unsigned previous=s->move?s->source:w_source(o->base.motion),prep=0,main=0;
    if(!previous&&(o->state==1||o->state==2)&&o->base.native_action<=5)previous=1;
    const WGroundNode *n=w_ground_node(node);
    if(!n)return (WDecision){.kind=W_ABORT};
    if(n->kind==2){
        /* World311 sets LinkMotionPhase1 even when a missed counter costs red. */
        prep=node==76&&previous==311?(unsigned)n->phase1:n->value;
        int target=w_ground_select(node,0);if(target<0)return (WDecision){.kind=W_ABORT};
        node=(unsigned)target;n=w_ground_node(node);
    }
    unsigned special=node==28?W_FORESIGHT:node==45?W_THRUST:node==61?W_SHEATHE:
        node==64?W_SMALL:node==65?W_BIG:0;
    if(special){
        WDecision d=enter(s,o,special,mask);
        if(prep&&d.move!=W_SACRED&&(!ML_WORLD_STYLE_ENHANCED||special==W_THRUST)){
            s->main_source=s->source;
            WDecision phase=ground_motion(s,prep,previous,o->base.animation_frame,W_ENTER);
            return combine(d,phase);
        }
        return d;
    }
    switch(node){
    case 1:
        main=104;
        if(!prep&&(previous==1||previous==104))prep=132;
        if(!prep&&previous==107)prep=126;
        break;
    case 2:main=108;break;case 3:main=107;if(!prep)prep=119;break;
    case 4:main=105;break;case 5:main=109;break;case 6:main=110;break;
    case 7:main=103;break;case 8:main=128;break;case 9:main=127;break;
    case 10:main=102;break;case 11:main=101;break;case 12:main=106;break;
    case 23:main=112;break;case 38:main=107;break;
    default:return (WDecision){.kind=W_ABORT};
    }
    WDecision earned=w_leave(s);s->move=W_GROUND;s->ground_node=node;s->rank=o->rank;
    s->heading=o->base.heading;s->consumed|=mask;
    s->turn_seen=0;s->turn_sample=0;s->turn_duration=s->turn_fraction=0;
    s->counter_success=s->hit_success=s->rank_paid=0;
    s->main_source=prep?main:0;
    WDecision d=ground_motion(s,prep?prep:main,previous,o->base.animation_frame,W_ENTER);
    unsigned cost=node==1||node==12?15:node==2||node==6?20:node==5?25:0;
    s->spirit_paid=cost && o->base.gauge>=cost;
    if(s->spirit_paid){
        /* Spirit-I accepts an empty bar; later source edges test their cost
         * before entry. Spending belongs to action init, not phase changes. */
        d.gauge_delta=-(int)cost;
    }
    return combine(earned,d);
}
#if ML_WORLD_INPUT_VM
#if ML_WORLD_STYLE_ENHANCED
#include "rise_ground_driver.inc"
#else
#include "world_command_driver.inc"
#endif
#endif
void w_input_finish(WState *s,const WObservation *o,WDecision d)
{
#if ML_WORLD_INPUT_VM && !ML_WORLD_STYLE_ENHANCED
    const WEvent *event=0;unsigned source=0;float frame=o->base.animation_frame;
    if(d.kind==W_ENTER||d.kind==W_MOTION){
        w_controls_bind(&s->controls);s->input_motion=0x500+d.slot;
        source=d.source;frame=d.motion_contract?d.start:0;event=w_event(source,frame);
    }else if(d.kind==W_IDLE||d.kind==W_ROLL||d.kind==W_ABORT||d.kind==W_PUT_AWAY){
        w_controls_bind(&s->controls);s->input_motion=0;
        if(d.kind==W_ABORT)s->controls.force_clear=1;
        if(d.kind==W_IDLE)event=w_event(1,0);
    }else{
        source=s->move?s->source:w_guild_source(o->state,o->base.native_action,o->base.motion);
        event=w_event(source,o->base.animation_frame);
    }
    uint32_t permission[8];world_input_permission(s,source,event,frame,permission);
    w_controls_finish(&s->controls,permission);
#else
    (void)s;(void)o;(void)d;
#endif
}
WDecision w_step(WState *s,const WObservation *o)
{
    WDecision d={0};const MLObservation *b=&o->base;
    if(s->actor!=b->actor||s->epoch!=b->epoch){
        /* An area load can replace the native action without submitting a
         * request through our action hook. Settle this hunter's exit before
         * discarding its old epoch. Never bill a newly allocated hunter for
         * the previous actor's pending move. Held transition keys stay spent. */
        if(s->actor==b->actor&&s->actor)d=w_leave(s);
        w_reset(s);s->actor=b->actor;s->epoch=b->epoch;
        s->previous_held=s->consumed=b->held;w_keys_tick(&s->keys,b);return d;
    }
    unsigned sheathed_move=s->move==W_SHEATHE_END;
#if ML_WORLD_STYLE_ENHANCED
    sheathed_move|=s->move==W_SCROLL_SWAP||o->scroll_target||(s->move==W_SILK&&s->source==W_SAKURA_END)||
        w_round_recovery(o->state,b->native_action,b->motion);
#endif
    if(!o->alive||(!o->drawn&&!sheathed_move)||!o->resources_ready){
        if(!s->move){s->controls=(WControls){0};return d;}
        d=combine(d,w_leave(s));d.kind=W_ABORT;return d;
    }
    w_keys_tick(&s->keys,b);
    if(s->move&&!w_private(o->state,b->native_action)){d=combine(d,w_leave(s));d.kind=W_ABORT;return d;}
    unsigned new_sample=s->sample!=b->sample_sequence;
#if ML_WORLD_INPUT_VM || ML_WORLD_STYLE_ENHANCED
    unsigned pressed=new_sample?b->held&~s->previous_held:0;
#endif
    if(new_sample){s->previous_held=b->held;s->sample=b->sample_sequence;s->consumed&=b->held;}
    unsigned held=b->held&~s->consumed;
    unsigned source=s->move?s->source:w_source(b->motion);
    float frame=b->animation_frame;
    if(!(frame>=0&&frame<100000)){if(!s->move)return d;d=combine(d,w_leave(s));d.kind=W_ABORT;return d;}
    #if ML_WORLD_STYLE_ENHANCED
    if(o->silk_start&&s->move!=W_SILK)return combine(d,w_silk_begin(s,o,o->silk_start));
    #endif
    if(s->move){
        if(b->native_action!=w_action(s->move)){d=combine(d,w_leave(s));d.kind=W_ABORT;return d;}
        if(b->motion!=0x500+s->slot)return d; /* Never execute against outgoing clock. */
        s->bound=1;
#if ML_WORLD_STYLE_ENHANCED
        if(s->move==W_SILK){
            if(o->grounded&&mix_rx(&s->keys,pressed&~s->consumed)&&
               (s->keys.ready|s->keys.waiting)==(ML_R|ML_X)&&
               (s->source==W_DRAWN_RUN_SPIRIT||s->source==W_EVADE_SPIRIT||
                s->source==W_DRAWN_RUN_ATTACK||s->source==W_EVADE_OVERHEAD))
                return combine(d,enter(s,o,W_THRUST,ML_R|ML_X));
            return combine(d,w_silk_step(s,o,new_sample,pressed));
        }
        if(s->move==W_SCROLL_SWAP)return combine(d,w_swap_step(s,o,pressed));
        if(s->move==W_SACRED){
            if(o->scroll_target)return combine(d,w_swap_begin(s,o));
            return combine(d,w_sacred_step(s,o,new_sample,pressed));
        }
#endif
        if(o->counter)s->counter_success=1;
#if ML_WORLD_STYLE_ENHANCED
        if(!s->world_iai&&s->move==W_BIG&&s->iai_counter_hit&&!s->rank_paid){
            s->rank_paid=1;
            if(o->rank<3)d.rank_delta=1;
        }
#endif
        if(o->contact&&!s->hit_success){
            s->hit_success=1;
            if(s->move==W_SMALL){
                /* Sunbreak MOT154 sets power-up type 0. UserDataLongSword
                 * stores its duration as 600 action ticks at 60 Hz. */
                d.regen_seconds=ML_WORLD_STYLE_ENHANCED?10:(s->counter_success?30:15);
            }
            if(s->move==W_FORESIGHT&&s->counter_success)d.gauge_fill=1;
        }
        if(s->world_iai&&s->move==W_BIG&&frame>=37&&!s->rank_paid){
            s->rank_paid=1;if(!s->counter_success&&s->rank)d.rank_delta=-1;
        }
        if(s->move==W_LAND&&s->helm_cost_pending&&new_sample&&
           b->simulation_delta>0&&b->simulation_delta<30){
            s->helm_cost_seconds-=b->simulation_delta/60.0f;
            if(s->helm_cost_seconds<=0){s->helm_cost_pending=0;if(s->rank)d.rank_delta=-1;}
        }
    }
    const WEvent *e=w_event(source,frame);
    if(s->move==W_GROUND&&s->ground_node==5&&s->hit_success&&!s->rank_paid&&e&&(e->trigger&0x40000000u)){
        s->rank_paid=1;d.rank_delta+=1;d.gauge_clear=1;
    }
#if ML_WORLD_STYLE_ENHANCED
    if(o->scroll_target)return combine(d,w_swap_begin(s,o));
#endif
#if ML_WORLD_INPUT_VM
    return combine(d,world_command_step(s,o,source,e,pressed));
#endif
    if(s->move==W_GROUND&&s->main_source&&
       (b->motion_finished||frame>=w_clip(source)->length-1)){
        unsigned main=s->main_source;s->main_source=0;
        return combine(d,ground_motion(s,main,source,frame,W_MOTION));
    }
    if(new_sample&&b->simulation_delta>0&&b->simulation_delta<30)
        s->solo_age+=b->simulation_delta/60.0f;
    unsigned selected=chord(b->held),mask=selected==W_SHEATHE?ML_R|ML_B:selected==W_FORESIGHT?ML_R|ML_A:ML_R|ML_X;
    /* A held modifier may join a newly pressed partner. Consume the whole
     * chord on entry, but do not require both keys to be released together. */
    if(!(held&mask))selected=0;
    if(!s->move&&(o->state==1||o->state==2)&&b->native_action<=5&&o->grounded&&selected==W_THRUST)
        return combine(d,enter(s,o,W_THRUST,mask));
    if(!s->move&&o->state!=16){s->queued=0;return d;}
    if(s->queued&&s->queued_source!=source)s->queued=0;
    if(s->move==W_SHEATHE){
        /* Native start -> loop changes action at phase1 without rebinding306. */
        if(new_sample&&e&&e->phase==1&&b->simulation_delta>0&&b->simulation_delta<30)
            s->hold_seconds+=b->simulation_delta/60.0f;
        unsigned choice=(held&ML_R)?W_BIG:(held&ML_X)?W_SMALL:0;
        if(choice)offer(s,e,source,choice,choice==W_BIG?ML_R:ML_X,
                        choice==W_BIG?WI_R:WI_X,b->heading);
        unsigned stage=e?(e->input[s->queued_word]>>s->queued_shift)&3:0;
        if(s->queued&&stage==3)return combine(d,enter(s,o,s->queued,s->queued_mask));
        if(s->hold_seconds>=3.5f)return combine(d,enter(s,o,W_SHEATHE_END,0));
        return d;
    }
    if(s->move==W_THRUST&&s->hit_success&&o->rank>=1)return combine(d,enter(s,o,W_RISE,0));
    if(s->move==W_RISE){if(b->motion_finished||frame>=w_clip(source)->length-1)return combine(d,enter(s,o,W_AIR,0));return d;}
    if(s->move==W_AIR){
        if(o->grounded&&frame>0)return combine(d,enter(s,o,W_LAND,0));
        unsigned stage=e?(e->input[0]>>30)&3:0;
        if((held&(ML_X|ML_A|ML_R))&&stage){s->queued=W_DOWN;s->queued_source=source;}
        /* The source air-attack execute interval opens at42. Complete the
         * successful Helm automatically there, retaining the earlier turn
         * interval and optional buffered attack without requiring a key. */
        if(stage==3)return combine(d,enter(s,o,W_DOWN,s->queued==W_DOWN?ML_X|ML_A|ML_R:0));
        if(b->motion_finished||frame>=w_clip(source)->length-1)
            return combine(d,enter(s,o,W_DOWN,0));
        return d;
    }
    if(s->move==W_DOWN){if(o->grounded&&frame>0)return combine(d,enter(s,o,W_LAND,0));return d;}
    if(o->grounded&&selected&&e){
        if(source==109&&selected!=W_SHEATHE)selected=0;
        if(source==174&&selected!=W_SHEATHE&&selected!=W_FORESIGHT)selected=0;
        if(source==140&&selected==W_FORESIGHT)selected=0;
        if(source>=308&&source<=311&&selected!=W_THRUST)selected=0;
        if(selected)offer(s,e,source,selected,mask,move_input(selected),b->heading);
    }
    /* A source-owned buffered gesture survives release until its execute stage;
     * a motion change or interrupt discards it. No invented 12-frame timeout. */
    if(s->move&&!selected&&!chord(b->held)&&e){
        unsigned follow=(source==140||source==307);
        if((held&ML_B)&&!(held&ML_R))
            offer(s,e,source,0x200,ML_B,WI_ROLL,b->magnitude>=50?b->input_heading:b->heading);
        else if((held&(ML_X|ML_A))==(ML_X|ML_A)&&(follow||source==170)){
            unsigned fade=ml_choose_fade(b->heading,b->input_heading,b->magnitude);
            WInput input=fade==ML_FADE_LEFT?WI_FADE_LEFT:fade==ML_FADE_RIGHT?WI_FADE_RIGHT:WI_FADE;
            unsigned choice=source==307?0x400+(fade==ML_FADE_LEFT?81:fade==ML_FADE_RIGHT?80:79):
                0x100+ml_move(fade)->native_action;
            if(!offer(s,e,source,choice,ML_X|ML_A,input,b->heading))
                offer(s,e,source,source==307?0x44f:0x100+ml_move(ML_FADE_BACK)->native_action,ML_X|ML_A,WI_FADE,b->heading);
        }else if(follow&&(held&ML_R)&&
                 ((source==140&&s->counter_success&&s->hit_success)||source==307))
            /* 307 -> 363 -> 104 at42, observed in World421810. */
            offer(s,e,source,source==140?0x11e:0x452,ML_R,WI_R,b->heading);
        else if(follow&&(held&ML_X))
            offer(s,e,source,source==307?0x44d:0x100,ML_X,WI_X,b->heading);
        else if(follow&&(held&ML_A))
            offer(s,e,source,source==307?0x44e:0x104,ML_A,WI_A,b->heading);
    }
    if(s->move==W_GROUND&&!selected&&!(held&(ML_B|ML_Y))){
        /* The generated graph owns Spirit context through face-button
         * insertions. Node23 resumes II; node38 resumes III. */
        uint64_t properties=0;
        if(o->base.gauge>=15)properties|=(uint64_t)1<<16;
        if(o->base.gauge>=20)properties|=(uint64_t)1<<17;
        if(o->base.gauge>=25)properties|=(uint64_t)1<<15;
        if(o->rank)properties|=(uint64_t)1<<10;
        WInput input=WI_R;unsigned input_mask=0;
        if(held==ML_R){properties|=1;input=WI_R;input_mask=ML_R;}
        else if(held==ML_X){properties|=(uint64_t)1<<3;input=WI_X;input_mask=ML_X;}
        else if(held==ML_A){properties|=(uint64_t)1<<7;input=WI_A;input_mask=ML_A;}
        else if((held&(ML_X|ML_A))==(ML_X|ML_A)){
            unsigned fade=ml_choose_fade(b->heading,b->input_heading,b->magnitude);
            unsigned bit=fade==ML_FADE_LEFT?5:fade==ML_FADE_RIGHT?6:4;
            properties|=(uint64_t)1<<bit;
            input=fade==ML_FADE_LEFT?WI_FADE_LEFT:fade==ML_FADE_RIGHT?WI_FADE_RIGHT:WI_FADE;
            input_mask=ML_X|ML_A;
        }
        int next=w_ground_select(s->ground_node,properties);
        if(next>=0&&input_mask)offer(s,e,source,0x400+(unsigned)next,input_mask,input,b->heading);
    }
    /* World thrust <-> rising slash loop. Native GU's rising slash lacks
     * the circle return. Use the source permission intervals for both ends;
     * leave X+A to native fade and let a late R supersede a queued solo key. */
    unsigned loop=!s->move&&((source==105&&b->native_action==4)||
                            (source==107&&(b->native_action==25||b->native_action==7)));
    /* Source FSM nodes3/4 both link R to action1001 (Spirit-I). GU can
     * discard an early R before it ever submits a native request, so own
     * this buffer at the raw-input stage just like the alternating links.
     * A later chord replaces it through offer(); a released tap survives. */
    unsigned native_attack=!s->move&&source>=101&&source<=110&&b->native_action<154;
    unsigned basic_r=native_attack&&source!=104&&source!=106&&source!=108;
    if(basic_r&&o->grounded&&!selected&&held==ML_R&&
       (input_stage(e,WI_R)||r_window_ahead(source,frame))){
        s->queued=0x300;s->queued_mask=ML_R;s->queued_source=source;
        s->queued_word=WI_R.word;s->queued_shift=WI_R.shift;s->queued_heading=b->heading;
    }
    /* World FSM Spirit-I -> KijinStab, Spirit-II -> KijinUpper accepts
     * either face button. GU22 is SpiritStab; native25's previous-action
     * context retains Spirit-II -> upper -> Spirit-III through the adapter. */
    if(native_attack&&!selected&&!(held&(ML_R|ML_B|ML_Y))&&
       (held&(ML_X|ML_A))!=(ML_X|ML_A)&&(source==104||source==106)){
        if(held&ML_X)offer(s,e,source,0x100+(source==104?22:25),ML_X,WI_X,b->heading);
        else if(held&ML_A)offer(s,e,source,0x100+(source==104?22:25),ML_A,WI_A,b->heading);
    }
    if(loop&&!selected&&!(held&(ML_R|ML_B|ML_Y))&&
       (held&(ML_X|ML_A))!=(ML_X|ML_A)){
        /* GU action7 is the draw-upper: prep116 then107 at frame20.
         * Native combo upper25 binds107 directly, preserving its attack row. */
        if(source==105&&(held&ML_X))offer(s,e,source,0x119,ML_X,WI_X,b->heading);
        if(source==107&&(held&ML_A))offer(s,e,source,0x104,ML_A,WI_A,b->heading);
    }
    if(loop&&(held&(ML_X|ML_A))==(ML_X|ML_A)&&s->queued>=0x100)s->queued=0;
    if(s->queued&&e){
        unsigned stage=(e->input[s->queued_word]>>s->queued_shift)&3;
        if(!stage){
            WInput input={s->queued_word,s->queued_shift};
            if(s->move||!input_window_ahead(source,frame,input))s->queued=0;
        }
        else if(stage==3&&((s->queued==0x300)?(s->keys.ready&ML_R):
                         (!loop||s->queued<0x100||(s->keys.ready&s->queued_mask)))){
            if(s->queued<0x100)return combine(d,enter(s,o,s->queued,s->queued_mask));
            if(s->queued>=0x400)return combine(d,ground_enter(s,o,s->queued-0x400,s->queued_mask));
            unsigned choice=s->queued,mask=s->queued_mask,heading=s->queued_heading;
            if(loop&&(choice==0x119||choice==0x104))heading=b->heading;
            d=combine(d,w_leave(s));s->consumed|=mask;d.heading=heading;
            d.kind=choice==0x300?W_NATIVE_R:choice==0x200?W_ROLL:W_NATIVE;d.native_action=choice-0x100;
            return d;
        }
    }
    if(s->move&&(b->motion_finished||frame>=w_clip(source)->length-1)){d=combine(d,w_leave(s));d.kind=W_IDLE;}
    return d;
}
