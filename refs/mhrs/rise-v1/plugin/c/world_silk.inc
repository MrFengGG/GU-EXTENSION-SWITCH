/* LongSword.motfsm2.43: atk_126 (Serene Pose) and WireXReplaceE_MR
 * (Tempered Spirit Blade). Read the counter result from the incoming GU hit. */
static unsigned w_tempered_combo(const WObservation *o)
{
    unsigned state=w_rise_air_landing_family(w_rise_command_state(o));
    switch(state){
    case 106:case RISE_LAND_LOW:return 1; /* atk_106 / atk_119 */
    case 107:case 110:case RISE_LAND_MID:case RISE_LAND_RED:case RISE_LAND_RED_FAR:return 2; /* Spirit III follow-up */
    case 108:case 111:return 3; /* atk_108 / atk_111 */
    default:return 0;
    }
}

static WDecision w_silk_begin(WState *s,const WObservation *o,unsigned source)
{
    unsigned chaining=s->move==W_SILK;
    unsigned from_foresight=s->move==W_FORESIGHT;
    unsigned from_sacred=s->move==W_SACRED;
    unsigned from_swap=s->move==W_SCROLL_SWAP;
    WDecision d=w_leave(s);
    s->move=W_SILK;s->source=source;s->slot=w_clip(source)->slot;
    s->queued_mask=s->rise_chord_first=0;s->rise_chord_time=0;
    s->turn_duration=0;
    s->rank=o->rank;s->counter_success=s->hit_success=s->rank_paid=s->follow_ready=0;
    s->tempered_combo=source==W_TEMPERED?w_tempered_combo(o):0;
    s->tempered_pause=0;
    s->kick_helm_directed=0;
    s->heading=o->base.magnitude>=50?o->base.input_heading:o->base.heading;
    d.kind=chaining?W_MOTION:W_ENTER;d.move=W_SILK;d.source=source;d.slot=s->slot;d.heading=s->heading;
    d.motion_contract=1;d.speed=1;
    d.blend=from_foresight||from_sacred||from_swap||o->evade_slot||o->evade_gait_slot||o->base.motion==0x500+w_clip(W_TEMPERED)->slot||
        o->base.motion==0x500+w_clip(W_HARVEST)->slot?10:4;
    return d;
}

static WDecision w_silk_next(WState *s,unsigned source)
{
    unsigned previous=s->source;
    s->source=source;s->slot=w_clip(source)->slot;s->bound=0;
    if(source==W_KICK_MISS||source==W_KICK_LAND||source==W_KICK_HELM_LAND){
        s->queued_mask=0;
        s->rise_chord_first=0;
        s->rise_chord_time=0;
    }
    WDecision d={.kind=W_MOTION,.move=W_SILK,.source=source,.slot=s->slot,
        .heading=s->heading,.motion_contract=1,.speed=1};
    /* A missed kick can touch down before the leap pose finishes. Keep the
     * wrist continuous while the hunter blends into the landing slash. */
    if(source==W_KICK_MISS)d.blend=10;
    /* Keep the wrist continuous when the toe hit branches at MOT136 F30. */
    if(source==W_KICK_HIT||source==W_KICK_HELM_RISE)d.blend=8;
    if(source==W_KICK_LAND)d.blend=2;
    if(source==W_KICK_HELM_LAND){
        s->kick_helm_directed=previous==W_KICK_HELM_CUT||previous==W_KICK_HELM_FALL;
        d.blend=previous==W_KICK_HELM_GLIDE?10:2;
    }
    return d;
}

/* LongSword.motfsm2.43: atk_132, atk_138, atk_135 and atk_135_rel. */
static unsigned w_silk_recovery_open(const WState *s,unsigned keys,unsigned *pre)
{
    if(s->source==W_SAKURA_END){
        if(keys!=(ML_R|ML_B))return 0;
        *pre=10;
        return 50;
    }
    if(s->source==W_TEMPERED||s->source==W_HARVEST){
        if((keys==ML_X&&s->source==W_HARVEST)||keys==ML_A||keys==ML_B||keys==ML_R||keys==(ML_X|ML_A)||
           keys==(ML_R|ML_A)||(keys==(ML_R|ML_B)&&s->source==W_HARVEST)){
            *pre=10;
            return w_silk_recovery_frame(s->source,s->counter_success);
        }
        return 0;
    }
    /* atk_127 uses a longer buffer for either form of sheathe. */
    if(s->source==W_SERENE_STRIKE){
        if(keys==(ML_R|ML_B)){
            *pre=14;
            return 44;
        }
        if(keys==ML_B||keys==ML_X||keys==ML_A||keys==ML_R||keys==(ML_R|ML_A)){
            *pre=8;
            return 44;
        }
        return 0;
    }
    unsigned plunge=s->source==W_KICK_LAND,helm=s->source==W_KICK_HELM_LAND;
    switch(keys){
    case ML_R|ML_B:
        *pre=plunge?8:10;
        return plunge?46:helm?40:50;
    case ML_R|ML_A:
        *pre=10;
        return plunge||helm?40:50;
    case ML_B:
        *pre=plunge||s->kick_helm_directed?8:0;
        return plunge?46:s->kick_helm_directed?44:50;
    case ML_X:
    case ML_A:
        *pre=plunge?20:10;
        return plunge?(keys==ML_X?46:82):helm?40:50;
    default:
        return 0;
    }
}

static unsigned w_silk_minimum_gauge(unsigned source)
{
    return source==W_SERENE_STRIKE?20:source==W_HARVEST?10:0;
}

static void w_silk_buffer_recovery(WState *s,const WObservation *o,unsigned pressed)
{
    const MLObservation *b=&o->base;
    w_rise_chord_tick(s,b);
    if(!pressed||!o->grounded)return;
    unsigned keys=b->held, pair=keys|s->rise_chord_first, pair_pre=0;
    if(pair!=keys&&(pair==(ML_R|ML_A)||pair==(ML_R|ML_B)||pair==(ML_X|ML_A))&&
       w_silk_recovery_open(s,pair,&pair_pre))keys=pair;
    s->rise_chord_first=0;
    if(keys==ML_R||keys==ML_A||keys==ML_B||keys==ML_X){
        static const unsigned chords[]={ML_R|ML_A,ML_R|ML_B,ML_X|ML_A};
        for(unsigned i=0;i<sizeof(chords)/sizeof(*chords);++i){
            if(!(chords[i]&keys))continue;
            unsigned pre=0,open=w_silk_recovery_open(s,chords[i],&pre);
            if(open&&b->animation_frame+WORLD_CHORD_GRACE>=open-pre){
                s->rise_chord_first=keys;
                s->rise_chord_time=WORLD_CHORD_GRACE;
                break;
            }
        }
    }
    unsigned pre=0,open=w_silk_recovery_open(s,keys,&pre);
    if(open&&b->animation_frame>=open-pre&&
       (keys!=ML_R||b->gauge>=w_silk_minimum_gauge(s->source))){
        s->queued_mask=keys;
        s->silk_follow_heading=b->input_heading;
        s->silk_follow_magnitude=b->magnitude;
    }
}

static WDecision w_silk_native(WState *s,unsigned action,unsigned slot,unsigned heading,float start,float blend)
{
    WDecision d=w_swap_native(s,action,heading);
    d.motion_contract=1;d.slot=slot;d.start=start;d.blend=blend;
    return d;
}

static WDecision w_combo_thrust(WState *s,unsigned heading,float start,float blend)
{
    WDecision d=w_silk_native(s,4,36,heading,start,blend);
    d.source=W_ROUTE_THRUST_COMBO;
    return d;
}

static WDecision w_thrust_link_body(WState *s,unsigned source,unsigned heading,float blend)
{
    if(source==W_TEMPERED_THRUST_UPPER){
        WDecision d=w_silk_native(s,25,37,heading,20,blend);
        d.source=source;
        return d;
    }
    if(source==W_TEMPERED_THRUST_FADE)return w_silk_native(s,8,35,heading,20,blend);
    return w_silk_native(s,23,39,heading,24,blend);
}

static WDecision w_thrust_link(WState *s,const WObservation *o,unsigned source,float blend)
{
    if(!o->thrust_links_ready)return w_thrust_link_body(s,source,o->base.heading,blend);
    WDecision d=w_silk_begin(s,o,source);
    d.heading=s->heading=o->base.heading;
    d.blend=blend;
    return d;
}

static WDecision w_spirit_upper_link(WState *s,const WObservation *o,unsigned source,float blend)
{
    WDecision d=w_silk_begin(s,o,source);
    if(source!=W_SPIRIT_UPPER_DIVIDING_STEP)d.heading=s->heading=o->base.heading;
    d.blend=blend;
    return d;
}

/* The source's links have no hit windows. Once the link finishes, GU's
 * weapon action owns damage, movement resolution, and regular cancels. */
static WDecision w_serene_native_link(WState *s)
{
    const unsigned source=s->source;
    unsigned action=source==W_SERENE_LINK_RISING?25:source==W_SERENE_LINK_SPIRIT?26:WORLD_DIVIDING_REQUEST;
    unsigned slot=source==W_SERENE_LINK_RISING?37:source==W_SERENE_LINK_SPIRIT?40:
        source==W_SERENE_LINK_DIVIDING?WORLD_SERENE_DIVIDING_SLOT:WORLD_DIVIDING_STEP_SLOT;
    float start=source==W_SERENE_LINK_RISING?18:source==W_SERENE_LINK_SPIRIT?15:
        source==W_SERENE_LINK_DIVIDING?19:29;
    WDecision attack=w_silk_native(s,action,slot,s->heading,start,0);
    if(source==W_SERENE_LINK_SPIRIT)attack.prepaid_gauge=20;
    attack.preserve_heading=source==W_SERENE_LINK_RISING||source==W_SERENE_LINK_SPIRIT;
    return attack;
}

static WDecision w_serene_link(WState *s,const WObservation *o,unsigned keys)
{
    unsigned source=W_SERENE_LINK_RISING;
    const MLObservation aim={.heading=o->base.heading,.input_heading=s->silk_follow_heading,
        .magnitude=s->silk_follow_magnitude};
    if(keys==ML_R){
        if(!world_book_divides(o->setting_changes,o->blue_scroll))source=W_SERENE_LINK_SPIRIT;
        else source=aim.magnitude>=50?W_SERENE_LINK_STEP:W_SERENE_LINK_DIVIDING;
    }
    s->heading=source==W_SERENE_LINK_DIVIDING?aim.heading:w_rise_aim(&aim,keys==ML_R?45:30);
    WDecision d=w_silk_next(s,source);
    d.blend=10;
    /* atk_127 pays before Branch_B1 picks Spirit III or either Dividing Slash entry. */
    if(keys==ML_R)d.gauge_delta=-20;
    return d;
}

static WDecision w_silk_ground_follow(WState *s,const WObservation *o,unsigned keys)
{
    const MLObservation *b=&o->base;
    const unsigned tempered=s->source==W_TEMPERED, heading=b->heading;
    const MLObservation aim={.heading=heading,.input_heading=s->silk_follow_heading,
        .magnitude=s->silk_follow_magnitude};
    const unsigned directed=aim.magnitude>=50;
    if(keys==ML_X&&!tempered)return w_silk_native(s,5,34,heading,25,20);
    if(keys==ML_X||keys==ML_A){
        if(tempered&&s->tempered_combo==2){
            WDecision upper=w_silk_native(s,25,37,heading,0,10);
            upper.source=W_ROUTE_UPPER_COMBO;
            upper.preserve_heading=1;
            return upper;
        }
        const unsigned counter=tempered&&s->counter_success;
        const unsigned target=w_rise_aim(&aim,tempered?(counter?40:20):45);
        WDecision thrust=tempered?w_combo_thrust(s,target,0,counter?10:20):w_silk_native(s,4,36,target,0,10);
        thrust.preserve_heading=directed;
        return thrust;
    }
    if(keys==(ML_X|ML_A)){
        const unsigned action=w_rise_fade_action(heading,aim.input_heading,aim.magnitude);
        WDecision fade=w_silk_native(s,action,w_rise_fade_slot(action),heading,0,10);
        fade.preserve_heading=action!=8;
        return fade;
    }
    const unsigned gauge=b->gauge;
    if(gauge<w_silk_minimum_gauge(s->source))return (WDecision){0};
    unsigned action=16;
    if(tempered){
        static const unsigned minimum[]={0,15,20,25};
        const unsigned combo=s->tempered_combo;
        if(gauge<minimum[combo])return (WDecision){0};
        const unsigned divides=world_book_divides(o->setting_changes,o->blue_scroll);
        if(combo==3){
            WDecision finish=w_silk_native(s,divides?WORLD_RECKONING_ACTION:30,
                divides?46:41,w_rise_aim(&aim,45),0,10);
            finish.preserve_heading=directed;
            return finish;
        }
        if(combo==2){
            const unsigned slot=!divides?40:directed?WORLD_DIVIDING_STEP_SLOT:WORLD_DIVIDING_STILL_SLOT;
            WDecision third=w_silk_native(s,divides?WORLD_DIVIDING_REQUEST:26,slot,
                divides?w_rise_aim(&aim,30):heading,0,10);
            third.preserve_heading=1;
            /* The MOT159 selector spends twenty before choosing the book.
             * GU's Dividing Slash carrier has no native gauge debit. */
            if(divides)third.gauge_delta=-20;
            return third;
        }
        action=combo==1?23:17;
    }
    WDecision spirit=w_silk_native(s,action,action==23?39:38,w_rise_aim(&aim,40),0,10);
    spirit.preserve_heading=directed;
    if(!tempered){
        /* MOT160 pays ten at the edge into Spirit Blade I. */
        spirit.gauge_delta=-10;
        spirit.prepaid_gauge=10;
    }
    return spirit;
}

static WDecision w_silk_step(WState *s,const WObservation *o,unsigned new_sample,unsigned pressed)
{
    const MLObservation *b=&o->base;
    WDecision d={0};
    unsigned done=b->motion_finished||b->animation_frame>=w_clip(s->source)->length-1;
    switch(s->source){
    case W_DIVIDING_LINK_STILL:case W_DIVIDING_LINK_STEP:
        if(done)return w_silk_native(s,WORLD_DIVIDING_REQUEST,
            s->source==W_DIVIDING_LINK_STEP?WORLD_DIVIDING_STEP_SLOT:WORLD_DIVIDING_STILL_SLOT,s->heading,16,0);
        return d;
    case W_IAI_REDRAW:
        /* atk_302 has no attack row and joins atk_101 at F48. */
        if(done)return w_silk_native(s,0,33,s->heading,48,0);
        return d;
    case W_FADE_LINK:case W_SPIRIT_TWO_FADE:
        /* atk_305 and atk_310 have no attack row of their own. */
        if(done)return w_silk_native(s,8,35,s->heading,s->source==W_SPIRIT_TWO_FADE?12:16,0);
        return d;
    case W_UPPER_FIRST:
        if(done)return w_silk_native(s,b->gauge>=15?16:17,38,s->heading,30,0);
        return d;
    case W_UPPER_FADE:
        if(done)return w_silk_native(s,8,35,s->heading,18,4);
        return d;
    case W_OVERHEAD_FADE:
        if(done)return w_silk_native(s,8,35,s->heading,18,0);
        return d;
    case W_SPIRIT_UPPER_FADE:
        if(done)return w_silk_native(s,8,35,s->heading,20,0);
        return d;
    case W_SPIRIT_UPPER_THIRD:
        if(done)return w_silk_native(s,26,40,s->heading,10,0);
        return d;
    case W_SPIRIT_UPPER_SECOND:
        if(done)return w_silk_native(s,5,34,s->heading,24,0);
        return d;
    case W_SPIRIT_UPPER_DIVIDING:case W_SPIRIT_UPPER_DIVIDING_STEP:
        /* MOT328 joins MOT315/316 at F19. Their remaining poses are
         * already followed by MOT111 F22 in the two native bank slots. */
        if(done)return w_silk_native(s,WORLD_DIVIDING_REQUEST,
            s->source==W_SPIRIT_UPPER_DIVIDING_STEP?WORLD_DIVIDING_STEP_SLOT:WORLD_DIVIDING_STILL_SLOT,
            s->heading,19,0);
        return d;
    case W_DRAW_DOUBLE_SPIRIT_LINK:
        if(done)return w_silk_native(s,23,39,s->heading,32,0);
        return d;
    case W_DRAW_DOUBLE_THRUST_LINK:
        if(done)return w_silk_native(s,4,36,s->heading,18,0);
        return d;
    case W_SPIRIT_ONE_THRUST_LINK:
        if(done)return w_combo_thrust(s,s->heading,16,0);
        return d;
    case W_EVADE_OVERHEAD:
        if(done)return w_silk_native(s,0,33,s->heading,48,0);
        return d;
    case W_EVADE_SPIRIT:
        if(done)return w_silk_native(s,b->gauge>=15?16:17,38,s->heading,48,0);
        return d;
    case W_DRAWN_RUN_ATTACK:
        if(done)return w_silk_native(s,0,33,s->heading,48,10);
        return d;
    case W_DRAWN_RUN_SPIRIT:
        if(done)return w_silk_native(s,b->gauge>=15?16:17,38,s->heading,44,0);
        return d;
    case W_TEMPERED_THRUST_UPPER:case W_TEMPERED_THRUST_FADE:case W_TEMPERED_THRUST_SPIRIT:
        if(done)return w_thrust_link_body(s,s->source,s->heading,0);
        return d;
    case W_SERENE_LINK_RISING:case W_SERENE_LINK_SPIRIT:
    case W_SERENE_LINK_DIVIDING:case W_SERENE_LINK_STEP:
        if(done)return w_serene_native_link(s);
        return d;
    case W_SAKURA_DRAW:
        if(done)return w_silk_next(s,W_SAKURA_CUT);
        return d;
    case W_SAKURA_CUT:
        if(o->contact&&!s->rank_paid){s->rank_paid=1;d.rank_delta=o->rank<3;}
        if(done){
            /* atk_140 ends directly at the sheathing section of atk_109_1. */
            WDecision end=w_silk_next(s,W_SAKURA_END);
            end.start=55;
            return combine(d,end);
        }
        return d;
    case W_SAKURA_END:
        if(o->scroll_target&&o->grounded){
            d=w_swap_begin(s,o);d.blend=10;
            return d;
        }
        w_silk_buffer_recovery(s,o,pressed);
        if(b->animation_frame>=50&&o->grounded&&s->queued_mask==(ML_R|ML_B)){
            /* Both atk_109_1 sheathe exits accept a full stick turn. */
            const unsigned heading=s->silk_follow_magnitude>=50?s->silk_follow_heading:b->heading;
            s->queued_mask=0;
            d=enter(s,o,W_SHEATHE,ML_R|ML_B);d.blend=10;
            d.heading=s->heading=heading;
            return d;
        }
        if(done){d=w_leave(s);d.kind=W_IDLE;}
        return d;
    case W_KICK_DRAW:if(done)return w_silk_next(s,W_KICK_LEAP);break;
    case W_KICK_LEAP:case W_KICK_FALL:
        if((pressed&ML_R)&&o->rank){s->queued_mask=ML_R;s->queue_until=b->animation_frame+60;}
        if(s->queued_mask&&b->animation_frame>s->queue_until)s->queued_mask=0;
        if(o->contact)return w_silk_next(s,W_KICK_HIT);
        if(o->grounded&&(s->source==W_KICK_FALL||b->animation_frame>2))return w_silk_next(s,W_KICK_MISS);
        if(done&&s->source==W_KICK_LEAP){
            d=w_silk_next(s,W_KICK_FALL);d.blend=10;
            return d;
        }
        return d;
    case W_KICK_HIT:
        /* Only the first MOT136 node can branch into the Helm Breaker. */
        if(b->animation_frame<=30&&((pressed&ML_R)||(!b->animation_frame&&(b->held&ML_R))))
            s->queued_mask=ML_R;
        if(b->animation_frame>=30){
            const unsigned helm=s->queued_mask==ML_R&&o->rank;
            s->queued_mask=0;
            if(helm){s->rank=o->rank;return w_silk_next(s,W_KICK_HELM_RISE);}
        }
        if(b->animation_frame>=68)s->follow_ready=1;
        if(o->grounded&&b->animation_frame>=30)return w_silk_next(s,W_KICK_LAND);
        if(o->contact&&b->animation_frame>=68&&!s->hit_success){s->hit_success=1;d.regen_seconds=15;}
        /* atk_136 exits into MOT137 at F120 while still airborne. */
        if(b->animation_frame>=120)return combine(d,w_silk_next(s,W_KICK_DROP));
        break;
    case W_KICK_LAND:
        if(s->follow_ready&&o->contact&&b->animation_frame<20&&!s->hit_success){
            s->hit_success=1;d.regen_seconds=15;
        }
        break;
    case W_KICK_DROP:
        s->follow_ready=1;
        if(o->contact&&!s->hit_success){s->hit_success=1;d.regen_seconds=15;}
        if(o->grounded)return combine(d,w_silk_next(s,W_KICK_LAND));
        return d;
    case W_KICK_HELM_RISE:
        if((pressed&ML_X)&&b->animation_frame>=48&&b->animation_frame<=75)s->queued_mask=ML_X;
        if((pressed&ML_R)&&b->animation_frame>=52)s->queued_mask=ML_R;
        if(o->grounded&&b->animation_frame>=30)d=w_silk_next(s,W_KICK_HELM_LAND);
        else if((s->queued_mask==ML_R&&b->animation_frame>=72)||
                (s->queued_mask==ML_X&&b->animation_frame>=68)){
            d=w_silk_next(s,W_KICK_HELM_CUT);
            d.start=16;
        }else if(done)d=w_silk_next(s,W_KICK_HELM_GLIDE);
        /* The unsteered MOT133 opens the strong contact at F76 by itself. */
        if(!s->rank_paid&&(d.kind==W_MOTION||b->animation_frame>=76)){
            s->rank_paid=1;d.rank_delta=o->rank?-1:0;
        }
        if(d.kind==W_MOTION)s->queued_mask=0;
        if(d.source==W_KICK_HELM_GLIDE||d.source==W_KICK_HELM_CUT)d.blend=10;
        return d;
    case W_KICK_HELM_GLIDE:
        if(o->grounded)d=w_silk_next(s,W_KICK_HELM_LAND);
        else if(pressed&(ML_X|ML_R)){
            d=w_silk_next(s,W_KICK_HELM_CUT);
            d.start=16;
        }
        if(d.source==W_KICK_HELM_CUT)d.blend=10;
        return d;
    case W_KICK_HELM_CUT:case W_KICK_HELM_FALL:
        if(o->grounded)return w_silk_next(s,W_KICK_HELM_LAND);
        if(done&&s->source==W_KICK_HELM_CUT){
            d=w_silk_next(s,W_KICK_HELM_FALL);d.blend=10;
            return d;
        }
        return d;
    }
    if(new_sample&&s->tempered_pause>0&&b->simulation_delta>0&&b->simulation_delta<30)
        s->tempered_pause-=b->simulation_delta;
    if(o->counter&&!s->counter_success){
        s->counter_success=1;
        if(s->source==W_TEMPERED){
            s->tempered_pause=3;
        }else if(s->source==W_SERENE_WAIT){
            s->queued_mask=s->rise_chord_first=0;
            s->rise_chord_time=0;
            s->rank=o->rank; /* Shell020 snapshots Water Moon's level before CalcLv(-1). */
            d=w_silk_next(s,W_SERENE_STRIKE);
            d.rank_delta=o->rank?-1:0;
            return d;
        }
    }
    if(s->source==W_TEMPERED&&s->counter_success&&!s->rank_paid&&
       s->tempered_pause<=0&&b->animation_frame>=WORLD_TEMPERED_PARRY_END){
        s->rank_paid=1;
        d.rank_delta=o->rank<3;d.gauge_delta=45;
    }
    const unsigned kick_landing=s->source==W_KICK_MISS||s->source==W_KICK_LAND||s->source==W_KICK_HELM_LAND;
    const unsigned ground_follow=s->source==W_TEMPERED||s->source==W_HARVEST;
    const unsigned serene_recovery=s->source==W_SERENE_STRIKE;
    const unsigned timed_recovery=kick_landing||serene_recovery||ground_follow;
    if(o->scroll_target&&o->grounded){
        const unsigned use_source_blend=timed_recovery||s->source==W_SERENE_WAIT;
        WDecision swap=w_swap_begin(s,o);
        if(use_source_blend)swap.blend=10;
        return combine(d,swap);
    }
    unsigned open=w_silk_recovery_frame(s->source,s->counter_success);
    if(timed_recovery){
        w_silk_buffer_recovery(s,o,pressed);
        if(s->rise_chord_time<=0)s->rise_chord_first=0;
        unsigned pre;
        open=w_silk_recovery_open(s,s->queued_mask,&pre);
    }else if(s->source!=W_SERENE_WAIT&&pressed){
        unsigned keys=b->held;
        if(b->animation_frame>=open-10&&
           (keys==ML_X||keys==ML_A||keys==ML_B||keys==ML_R||keys==(ML_R|ML_A)))s->queued_mask=keys;
    }
    /* At the end of a kick landing there is no next sample in which to
     * resolve a valid single button into a chord. Use the buffered move. */
    const unsigned wait_for_chord=s->rise_chord_first==s->queued_mask&&!(kick_landing&&done);
    if(b->animation_frame>=open&&s->queued_mask&&
       (!timed_recovery||(open&&o->grounded&&!wait_for_chord))){
        unsigned keys=s->queued_mask;s->queued_mask=0;
        if(keys==ML_B&&o->stamina>=WORLD_SWAP_EVADE_STAMINA){
            MLObservation aim=*b;
            if(timed_recovery){aim.input_heading=s->silk_follow_heading;aim.magnitude=s->silk_follow_magnitude;}
            WDecision roll=world_recovery_roll(s,&aim);
            if(kick_landing||serene_recovery)roll.blend=10;
            return combine(d,roll);
        }
        if(keys==(ML_R|ML_A)||keys==(ML_R|ML_B)){
            /* Kick landing Cmd155 uses the accepted stick direction.
             * Cmd5 keeps the facing of the landing motion. */
            unsigned heading=b->heading;
            if(kick_landing&&keys==(ML_R|ML_B)&&s->silk_follow_magnitude>=50)
                heading=s->silk_follow_heading;
            WDecision follow=enter(s,o,keys==(ML_R|ML_A)?W_FORESIGHT:W_SHEATHE,keys);
            if(kick_landing)follow.heading=s->heading=heading;
            if(timed_recovery)follow.blend=10;
            return combine(d,follow);
        }
        if(ground_follow&&(keys==ML_X||keys==ML_A||keys==ML_R||keys==(ML_X|ML_A)))
            return combine(d,w_silk_ground_follow(s,o,keys));
        /* atk_132 and both atk_135 nodes send X and A to atk_104.
         * Only atk_138 sends X to atk_105 (the rising slash). */
        if(kick_landing&&(keys==ML_X||keys==ML_A)){
            unsigned rising=s->source==W_KICK_LAND&&keys==ML_X;
            const MLObservation aim={.heading=b->heading,.input_heading=s->silk_follow_heading,
                .magnitude=s->silk_follow_magnitude};
            WDecision attack=w_silk_native(s,rising?25:4,rising?37:36,w_rise_aim(&aim,20),0,10);
            attack.preserve_heading=1;
            return combine(d,attack);
        }
        if(s->source==W_SERENE_STRIKE&&o->serene_links_ready&&
           (keys==ML_X||keys==ML_A||(keys==ML_R&&b->gauge>=20)))
            return combine(d,w_serene_link(s,o,keys));
        if(keys==ML_R&&(s->source!=W_SERENE_STRIKE||b->gauge>=20))
            return combine(d,w_swap_native(s,b->gauge>=15?16:17,s->heading));
        if(keys==ML_X||keys==ML_A)return combine(d,w_swap_native(s,keys==ML_X?5:4,s->heading));
    }
    if(done){
        WDecision end=w_leave(s);end.kind=W_IDLE;return combine(d,end);
    }
    return d;
}
