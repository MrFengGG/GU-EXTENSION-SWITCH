/* Sunbreak Long Sword FSM, motions 161–173. Charge time spans the entry,
 * loop and steps. Slash transitions use posed frames through hitstop. */
static WDecision w_sacred_motion(WState *s,unsigned source,float blend)
{
    s->source=source;s->slot=w_clip(source)->slot;s->entry_start=0;s->bound=0;
    s->sacred_follow_keys=0;
    return (WDecision){.kind=W_MOTION,.move=W_SACRED,.source=source,.slot=s->slot,
        .heading=s->heading,.motion_contract=1,.blend=blend,.speed=1};
}

enum { SACRED_SPIRIT_I=1,SACRED_SPIRIT_II,SACRED_SPIRIT_III,SACRED_SPIRIT_FINISH };
typedef struct {
    unsigned open,pre,normal_pre,foresight_pre,spirit_pre,spirit_exit,spirit,gauge,normal_start;
} WSacredRecovery;

/* Local LongSword.motfsm2.43, atk_161_MR. Frame values belong to the
 * outgoing clip. A zero spirit or foresight window means no such edge. */
static const WSacredRecovery *w_sacred_recovery(const WState *s)
{
    static const WSacredRecovery automatic={
        .open=30,.pre=10,.normal_pre=10,.spirit_pre=10,
        .spirit=SACRED_SPIRIT_II,.gauge=15,.normal_start=W_SACRED_UPPER_FROM_AUTO};
    static const WSacredRecovery failed={
        .open=30,.pre=10,.normal_pre=10,.spirit_pre=10,
        .spirit=SACRED_SPIRIT_I,.normal_start=W_SACRED_THRUST_FROM_MANUAL};
    static const WSacredRecovery parry={
        .open=30,.pre=10,.normal_pre=10,.spirit_pre=10,.spirit=SACRED_SPIRIT_FINISH,.gauge=25};
    static const WSacredRecovery empty={
        .open=20,.pre=10,.normal_pre=10,.foresight_pre=10,.normal_start=W_SACRED_UPPER_FROM_RELEASE};
    static const WSacredRecovery first={
        .open=20,.pre=10,.normal_pre=10,.foresight_pre=10,.spirit_pre=10,.spirit_exit=28,
        .spirit=SACRED_SPIRIT_III,.gauge=20,.normal_start=W_SACRED_UPPER_FROM_RELEASE};
    static const WSacredRecovery second={
        .open=50,.pre=20,.normal_pre=20,.foresight_pre=20,.spirit_pre=20,.spirit_exit=80,
        .spirit=SACRED_SPIRIT_III,.gauge=20,.normal_start=W_SACRED_UPPER_FROM_RELEASE};
    static const WSacredRecovery third={
        .open=100,.pre=20,.normal_pre=20,.foresight_pre=10,.spirit_pre=10,
        .spirit=SACRED_SPIRIT_FINISH,.gauge=25};
    switch(s->source){
    case W_SACRED_AUTO:return &automatic;
    case W_SACRED_MANUAL:return s->counter_success?&parry:&failed;
    case W_SACRED_RELEASE:return s->sacred_charge?&first:&empty;
    case W_SACRED_FINISH:return &second;
    case W_SACRED_FINAL:return &third;
    default:return 0;
    }
}

unsigned w_sacred_scroll_stage(const WState *s,float requested_frame,float frame)
{
    if(s->move!=W_SACRED)return 0;
    const WSacredRecovery *r=w_sacred_recovery(s);
    if(!r||requested_frame<r->open-r->pre)return 0;
    return frame>=r->open?2:1;
}

unsigned w_sacred_silk_window(const WState *s,unsigned face,unsigned *open,unsigned *pre)
{
    if(s->move!=W_SACRED||(face!=ML_X&&face!=ML_A)||
       (s->source==W_SACRED_RELEASE&&s->sacred_charge>=2))return 0;
    const WSacredRecovery *r=w_sacred_recovery(s);
    if(!r)return 0;
    *open=r->open;
    *pre=r->pre;
    /* Cmd38 delays the A-slot arts after either counter and MOT171.
     * Cmd37 (X slot) and Cmd196 (scroll swap) have their own windows. */
    if(face==ML_A){
        if(s->source==W_SACRED_AUTO||s->source==W_SACRED_MANUAL){
            *open=40;
            *pre=20;
        }else if(s->source==W_SACRED_FINISH)*open=80;
    }
    return 1;
}

static WDecision w_sacred_native(WState *s,unsigned action,unsigned heading)
{
    WDecision d=w_leave(s);
    d.kind=W_NATIVE;d.native_action=action;d.heading=heading;
    return d;
}

static unsigned w_rise_aim(const MLObservation *b,unsigned degrees)
{
    int turn=b->magnitude>=50?ml_heading_delta(b->input_heading,b->heading):0;
    const int limit=(int)(65536*degrees/360);
    if(turn>limit)turn=limit;
    if(turn< -limit)turn= -limit;
    return (b->heading+turn)&65535u;
}

static WDecision w_sacred_native_pose(WState *s,unsigned action,unsigned slot,
                                      unsigned heading,float start,float blend)
{
    WDecision d=w_sacred_native(s,action,heading);
    d.motion_contract=1;d.slot=slot;d.start=start;d.blend=blend;d.preserve_heading=1;
    return d;
}

static WDecision w_sacred_follow(WState *s,const WObservation *o,unsigned pressed)
{
    const WSacredRecovery *r=w_sacred_recovery(s);
    if(!r||!o->grounded)return (WDecision){0};
    const MLObservation *b=&o->base;
    const float pose=b->animation_frame;
    unsigned physical=b->held;
    if(pressed&~s->consumed&(ML_X|ML_A|ML_R|ML_B|ML_Y|ML_ZR)){
        unsigned pre=0;
        switch(physical){
        case ML_R:pre=r->spirit_pre;break;
        case ML_R|ML_A:pre=r->foresight_pre;break;
        case ML_X:pre=r->normal_pre;break;
        case ML_A:
            if(r->normal_start==W_SACRED_THRUST_FROM_MANUAL)pre=r->normal_pre;
            break;
        case ML_B:case ML_X|ML_A:pre=r->pre;break;
        }
        /* An overlapping chord owns its keys even outside its own window.
         * In particular a failed R+A may not spend spirit through solo R. */
        s->sacred_follow_keys=0;
        if(pre&&pose>=r->open-pre){
            unsigned solo=!(physical&(physical-1));
            s->sacred_follow_keys=physical;
            s->sacred_follow_direction=b->input_heading;
            s->sacred_follow_magnitude=b->magnitude;
            s->sacred_follow_ready=s->sacred_frame+(solo&&pose>=r->open?WORLD_CHORD_GRACE:0);
        }
    }
    unsigned keys=s->sacred_follow_keys;
    unsigned ending=b->motion_finished||pose>=w_clip(s->source)->length-1;
    const unsigned exit=keys==ML_R&&r->spirit_exit?r->spirit_exit:r->open;
    if(!keys||pose<exit||(!ending&&s->sacred_frame<s->sacred_follow_ready))return (WDecision){0};
    s->sacred_follow_keys=0;
    s->consumed|=keys;
    unsigned heading=b->heading;
    if(keys==ML_R){
        if(b->gauge<r->gauge)return (WDecision){0};
        switch(r->spirit){
        case SACRED_SPIRIT_I:
            return w_sacred_native_pose(s,b->gauge>=15?16:17,38,w_rise_aim(b,40),12,10);
        case SACRED_SPIRIT_II:{
            s->heading=w_rise_aim(b,40);
            WDecision d=w_sacred_motion(s,W_SACRED_SPIRIT_TWO_FROM_AUTO,10);
            d.gauge_delta=-15;
            return d;
        }
        case SACRED_SPIRIT_III:{
            unsigned dividing=world_book_divides(o->setting_changes,o->blue_scroll);
            /* Branch_B1 tests the book and Branch_L tests the stick when
             * the fixed F28/F80 exit is taken, after command acceptance. */
            unsigned step=dividing&&b->magnitude>=50;
            unsigned aim=w_rise_aim(b,30);
            if(dividing&&o->sacred_dividing_link_ready){
                s->sacred_follow_magnitude=b->magnitude;
                s->heading=aim;
                WDecision d=w_sacred_motion(s,W_SACRED_DIVIDING_LINK,2);
                d.gauge_delta=-20;
                return d;
            }
            WDecision d=w_sacred_native(s,dividing?WORLD_DIVIDING_REQUEST:26,aim);
            d.dividing_step=step;
            if(dividing)d.gauge_delta=-20;
            else{
                d.motion_contract=1;d.slot=40;d.start=6;d.blend=4;d.preserve_heading=1;
            }
            return d;
        }
        case SACRED_SPIRIT_FINISH:{
            unsigned divides=world_book_divides(o->setting_changes,o->blue_scroll);
            /* Both successful manual counter and MOT172 reach Branch_B1.
             * The final Roundslash edge limits the turn to 30 degrees.
             * The Reckoning edge inherits the manual counter's 40 degrees. */
            unsigned aim=!divides?w_rise_aim(b,30):
                s->source==W_SACRED_MANUAL?w_rise_aim(b,40):heading;
            /* GU's finish action debits 25 and awards colour on contact. */
            return w_sacred_native_pose(s,divides?WORLD_RECKONING_ACTION:30,divides?46:41,
                                       aim,0,divides?10:4);
        }
        }
    }
    if(keys==(ML_R|ML_A))return enter(s,o,W_FORESIGHT,keys);
    if(keys==(ML_X|ML_A)){
        /* Cmd4, Cmd97 and Cmd98 share the window. Preserve the direction
         * of the accepted command when the stick is released before it opens. */
        unsigned action=w_rise_fade_action(heading,s->sacred_follow_direction,s->sacred_follow_magnitude);
        return w_sacred_native_pose(s,action,w_rise_fade_slot(action),heading,0,10);
    }
    if(keys==ML_B){
        MLObservation aim=*b;
        aim.input_heading=s->sacred_follow_direction;aim.magnitude=s->sacred_follow_magnitude;
        return world_recovery_roll(s,&aim);
    }
    if(r->normal_start==W_SACRED_THRUST_FROM_MANUAL&&keys==ML_X)
        return w_sacred_native_pose(s,5,34,heading,12,10);
    if(r->normal_start==W_SACRED_UPPER_FROM_AUTO){
        if(pose>90)return (WDecision){0};
        unsigned late=pose>50;
        s->heading=late?heading:w_rise_aim(b,20);
        WDecision d=w_sacred_motion(s,W_SACRED_UPPER_FROM_AUTO,late?6:4);
        d.start=s->entry_start=late?10:0;
        return d;
    }
    if(r->normal_start)return w_sacred_motion(s,r->normal_start,10);
    return w_sacred_native_pose(s,25,37,w_rise_aim(b,20),0,10);
}

static WDecision w_sacred_step(WState *s,const WObservation *o,unsigned new_sample,unsigned pressed)
{
    const MLObservation *b=&o->base;
    if(new_sample&&b->simulation_delta>0&&b->simulation_delta<30)
        s->sacred_frame+=b->simulation_delta;
    const float frame=s->sacred_frame;
    float pose=b->animation_frame;
    const unsigned releasing=!(b->held&ML_R)||s->sacred_release;
    WDecision d={0};
    switch(s->source){
    case W_SACRED_CLOSE:
        if(o->counter){
            s->sacred_frame=0;
            d=w_sacred_motion(s,W_SACRED_AUTO,6);
            d.rank_delta=-1;d.gauge_delta=15;
            return d;
        }
        /* Release can buffer from F7 and becomes executable on F32. */
        if(releasing&&pose>=WORLD_SACRED_MANUAL_BUFFER){
            if(!s->sacred_release)s->sacred_follow_direction=s->heading;
            if(b->magnitude>=50)s->sacred_follow_direction=b->input_heading;
            s->sacred_release=1;
        }
        if(s->sacred_release&&pose>=WORLD_SACRED_MANUAL_OPEN){
            s->sacred_frame=0;s->sacred_release=0;
            s->heading=s->sacred_follow_direction;
            return w_sacred_motion(s,W_SACRED_MANUAL,6);
        }
        if(b->motion_finished||b->animation_frame>=w_clip(s->source)->length-1){
            s->sacred_frame=0;
            s->sacred_charge=!!o->rank;
            d=w_sacred_motion(s,W_SACRED_CHARGE,10);
            d.rank_delta=-(int)s->sacred_charge;
            return d;
        }
        return d;
    case W_SACRED_CHARGE:
    case W_SACRED_CHARGE_LOOP:
    case W_SACRED_STEP_FORWARD:
    case W_SACRED_STEP_LEFT:
    case W_SACRED_STEP_RIGHT:
    case W_SACRED_STEP_BACK: {
        unsigned stepping=w_sacred_is_step(s->source);
        unsigned step_buffer=stepping?WORLD_SACRED_STEP_BUFFER:
            s->source==W_SACRED_CHARGE?WORLD_SACRED_CHARGE_STEP_BUFFER:0;
        unsigned step_open=stepping?WORLD_SACRED_STEP_CHAIN:
            s->source==W_SACRED_CHARGE?WORLD_SACRED_CHARGE_STEP:0;
        if(o->rank&&!releasing&&s->sacred_charge<3&&
           frame>=(o->rank>=2?WORLD_SACRED_YELLOW_FRAME:WORLD_SACRED_WHITE_FRAME)){
            ++s->sacred_charge;
            d.rank_delta=-1;
        }
        if(releasing){
            s->sacred_step_queued=0;
            /* Preserve the stick at release through the step lockout.
             * A later deliberate aim wins, neutral does not erase it. */
            if(!s->sacred_release)s->sacred_follow_direction=s->heading;
            if(b->magnitude>=50)s->sacred_follow_direction=b->input_heading;
            s->sacred_release=1;
            if(stepping&&pose<WORLD_SACRED_STEP_RELEASE_BUFFER)return d;
            if(stepping&&pose<WORLD_SACRED_STEP_RELEASE)return d;
            s->sacred_frame=0;
            s->heading=s->sacred_follow_direction;
            return w_sacred_motion(s,W_SACRED_RELEASE,10);
        }
        if((pressed&ML_B)&&b->held==(ML_R|ML_B)&&b->magnitude>=50&&o->grounded&&pose>=step_buffer){
            static const unsigned direction[]={W_SACRED_STEP_FORWARD,W_SACRED_STEP_RIGHT,
                                               W_SACRED_STEP_BACK,W_SACRED_STEP_LEFT};
            unsigned sector=((b->input_heading-s->heading+8192)&65535)>>14;
            s->sacred_step_queued=direction[sector];
        }
        if(o->grounded&&s->sacred_step_queued&&pose>=step_open){
            unsigned next=s->sacred_step_queued;s->sacred_step_queued=0;
            if(o->stamina>=WORLD_SACRED_STEP_STAMINA)return combine(d,w_sacred_motion(s,next,10));
        }
        if(s->source!=W_SACRED_CHARGE_LOOP&&(b->motion_finished||pose>=w_clip(s->source)->length-1))
            return combine(d,w_sacred_motion(s,W_SACRED_CHARGE_LOOP,10));
        return d;
    }
    case W_SACRED_MANUAL:
        if(o->counter&&!s->counter_success){
            s->counter_success=1;
            d.gauge_delta=75;
        }
        break;
    case W_SACRED_RELEASE:
        /* The source cuts directly from MOT170 F14 into MOT171 or MOT172 F0. */
        if(s->sacred_charge>=2&&b->animation_frame>=14)
            return w_sacred_motion(s,s->sacred_charge==3?W_SACRED_FINAL:W_SACRED_FINISH,0);
        /* MOT170 before the automatic continuation has no user exits in
         * the usable section. A buffered input must belong to 171/172. */
        if(s->sacred_charge>=2)return d;
        break;
    case W_SACRED_DIVIDING_LINK:
        if(b->motion_finished||pose>=w_clip(s->source)->length-1){
            unsigned step=s->sacred_follow_magnitude>=50;
            WDecision d=w_sacred_native(s,WORLD_DIVIDING_REQUEST,s->heading);
            d.dividing_step=step;d.motion_contract=1;
            d.slot=step?WORLD_DIVIDING_STEP_SLOT:WORLD_DIVIDING_STILL_SLOT;
            d.start=16;d.blend=0;
            return d;
        }
        return d;
    case W_SACRED_SPIRIT_TWO_FROM_AUTO:
        if(b->motion_finished||pose>=w_clip(s->source)->length-1){
            WDecision next=w_sacred_native_pose(s,23,39,s->heading,30,0);
            next.prepaid_gauge=15;
            return next;
        }
        return d;
    case W_SACRED_THRUST_FROM_MANUAL:
    case W_SACRED_UPPER_FROM_AUTO:
        if(b->motion_finished||pose>=w_clip(s->source)->length-1){
            if(s->source==W_SACRED_THRUST_FROM_MANUAL)
                return w_sacred_native_pose(s,4,36,s->heading,13,0);
            return w_sacred_native_pose(s,25,37,s->heading,18,0);
        }
        return d;
    case W_SACRED_UPPER_FROM_RELEASE:
        if(b->motion_finished||pose>=w_clip(s->source)->length-1)
            return w_sacred_native_pose(s,25,37,s->heading,20,0);
        return d;
    }
    WDecision follow=w_sacred_follow(s,o,pressed);
    if(follow.kind!=W_KEEP){
        follow.gauge_delta+=d.gauge_delta;
        return combine(d,follow);
    }
    if(!b->motion_finished&&b->animation_frame<w_clip(s->source)->length-1)return d;
    d=combine(d,w_leave(s));
    d.kind=W_IDLE;
    return d;
}
