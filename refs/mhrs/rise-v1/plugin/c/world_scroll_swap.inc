/* Sunbreak LongSword.motfsm2.43, root/utsusemi_MR. Swap Evade and
 * ordinary dodge use the same physical B edge on distinct action clocks. */
static WDecision w_swap_motion(WState *s,unsigned source,unsigned kind)
{
    s->source=source;s->slot=w_clip(source)->slot;s->bound=0;s->swap_follow=0;
    return (WDecision){.kind=kind,.move=W_SCROLL_SWAP,.source=source,.slot=s->slot,
        .heading=s->heading,.motion_contract=1,.blend=6,.speed=1};
}

static WDecision w_swap_begin(WState *s,const WObservation *o)
{
    unsigned from_foresight=s->move==W_FORESIGHT;
    WDecision earned=w_leave(s);
    s->move=W_SCROLL_SWAP;s->heading=o->base.heading;s->swap_page=o->scroll_target;
    s->consumed|=o->base.held;
    /* The sheathed clip includes the wind-up. Playing the sprint clip first
     * restarts that gesture when the sheathed motion takes over at frame 32. */
    WDecision swap=w_swap_motion(s,o->drawn?W_SWAP_DRAWN:W_SWAP_SHEATHED,W_ENTER);
    if(from_foresight||o->evade_slot||o->evade_gait_slot||o->thrust_followup)swap.blend=10;
    return combine(earned,swap);
}

static unsigned w_swap_direction(unsigned input_heading,unsigned magnitude,unsigned heading)
{
    if(magnitude<50)return W_SWAP_EVADE_FORWARD;
    const int delta=ml_heading_delta(input_heading,heading);
    /* GU heading increases toward the hunter's left. */
    if(delta>=8192&&delta<24576)return W_SWAP_EVADE_LEFT;
    if(delta< -8192&&delta>=-24576)return W_SWAP_EVADE_RIGHT;
    return delta>=24576||delta< -24576?W_SWAP_EVADE_BACK:W_SWAP_EVADE_FORWARD;
}

static unsigned w_swap_execute(unsigned source,unsigned keys)
{
    const unsigned evade=w_swap_is_evade(source);
    if(source==W_SWAP_SHEATHED)
        return keys==ML_B||keys==ML_X||keys==(ML_X|ML_A|ML_R)?WORLD_SWAP_SHEATHED_FOLLOW:0;
    if(keys==ML_B)return evade?WORLD_SWAP_EVADE_FOLLOW:WORLD_SWAP_DRAWN_EVADE;
    if(keys==ML_Y)return 70;
    if(keys==ML_X||keys==ML_A||keys==ML_R)return evade?WORLD_SWAP_EVADE_FOLLOW:WORLD_SWAP_DRAWN_FOLLOW;
    if(!evade&&keys==(ML_X|ML_A))return WORLD_SWAP_DRAWN_FOLLOW;
    return 0;
}

static WDecision w_swap_native(WState *s,unsigned action,unsigned heading)
{
    WDecision d=w_leave(s);
    d.kind=W_NATIVE;d.native_action=action;d.heading=heading;
    return d;
}

static WDecision w_swap_normal_roll(WState *s,const MLObservation *b)
{
    /* Sunbreak's ordinary dodge selector uses the stick from the command
     * that succeeded, even when the button and stick were released early. */
    MLObservation aim=*b;
    aim.input_heading=s->swap_follow_direction;aim.magnitude=s->swap_follow_magnitude;
    const unsigned direction=w_swap_direction(aim.input_heading,aim.magnitude,b->heading);
    WDecision d=world_recovery_roll(s,&aim);
    if(direction==W_SWAP_EVADE_LEFT||direction==W_SWAP_EVADE_RIGHT){
        d.native_action=direction==W_SWAP_EVADE_LEFT?13:14;
        d.heading=b->heading;
    }
    return d;
}

static WDecision w_swap_follow(WState *s,const WObservation *o,unsigned keys)
{
    const MLObservation *b=&o->base;
    if(keys==ML_B){
        if(!(o->stamina>=WORLD_SWAP_EVADE_STAMINA))return (WDecision){0};
        if(w_swap_is_evade(s->source))return w_swap_normal_roll(s,b);
        const unsigned direction=w_swap_direction(s->swap_follow_direction,s->swap_follow_magnitude,s->heading);
        return w_swap_motion(s,direction,W_MOTION);
    }
    if(keys==ML_Y){
        WDecision d=w_leave(s);
        d.kind=W_PUT_AWAY;d.move=W_SCROLL_SWAP;
        return d;
    }
    if(s->source==W_SWAP_SHEATHED){
        const unsigned moving=b->magnitude>=50,heading=moving?b->input_heading:b->heading;
        /* Cmd22 follows the native sheathed Spirit draw. Cmd21 selects the
         * draw attack only with movement, otherwise it readies the blade. */
        if(keys==(ML_X|ML_A|ML_R))return w_swap_native(s,20,heading);
        if(moving&&world_book_double_draw(o->setting_changes,o->blue_scroll))
            return enter(s,o,W_DRAW_DOUBLE,keys);
        WDecision d=w_swap_native(s,moving?3:1,heading);
        if(!moving)d.native_state=1;
        return d;
    }
    const unsigned evade=w_swap_is_evade(s->source);
    if(keys==ML_A&&evade&&s->swap_follow_magnitude<50){
        return w_swap_motion(s,W_SWAP_UPPER_START,W_MOTION);
    }
    if(keys==ML_R&&evade)return w_swap_motion(s,W_SWAP_SPIRIT_START,W_MOTION);
    if(keys==ML_R)return w_swap_native(s,b->gauge>=15?16:17,s->heading);
    if(keys==ML_A)return w_swap_native(s,4,s->heading);
    /* Both drawn scroll-swap nodes bind Cmd4 directly to atk_103. */
    if(keys==(ML_X|ML_A))return w_swap_native(s,8,s->heading);
    return w_swap_native(s,0,s->heading);
}

static WDecision w_swap_step(WState *s,const WObservation *o,unsigned pressed)
{
    const MLObservation *b=&o->base;
    const float frame=b->animation_frame;
    const unsigned source=s->source;
    if(o->scroll_redirection&&w_swap_is_start(source))
        return w_swap_motion(s,W_SWAP_EVADE_BACK,W_MOTION);
    /* MOT351 already swings across the body. Hand off before that swing
     * so native Spirit I supplies the single visible strike and its hit. */
    const float handoff=source==W_SWAP_SPIRIT_START?14:w_clip(source)->length-1;
    const unsigned ending=b->motion_finished||frame>=handoff;
    /* The native follow owns the hit, gauge cost and subsequent commands. */
    if(source==W_SWAP_UPPER_START||source==W_SWAP_SPIRIT_START){
        if(!ending)return (WDecision){0};
        if(source==W_SWAP_UPPER_START){
            WDecision upper=w_swap_native(s,25,s->heading);
            upper.source=W_SWAP_UPPER_START;upper.motion_contract=1;
            upper.slot=37;upper.start=18;upper.blend=8;
            return upper;
        }
        return w_swap_native(s,b->gauge>=15?16:17,s->heading);
    }
    if(o->grounded&&(pressed&~s->consumed)){
        const unsigned keys=b->held&~s->consumed;
        const unsigned open=w_swap_execute(source,keys);
        if(open&&frame>=open-WORLD_SWAP_FOLLOW_BUFFER&&(s->swap_follow!=ML_B||keys==ML_B)){
            s->swap_follow=keys;
            s->swap_follow_direction=b->input_heading;
            s->swap_follow_magnitude=b->magnitude;
        }
    }
    const unsigned keys=s->swap_follow,open=w_swap_execute(source,keys);
    if(o->grounded&&open&&frame>=open){
        s->swap_follow=0;
        s->consumed|=keys;
        return w_swap_follow(s,o,keys);
    }
    const unsigned move_open=source==W_SWAP_DRAWN?76:70;
    if(ending||(o->grounded&&b->magnitude>=50&&frame>=move_open)){
        WDecision d=w_leave(s);
        d.kind=W_IDLE;
        return d;
    }
    return (WDecision){0};
}
