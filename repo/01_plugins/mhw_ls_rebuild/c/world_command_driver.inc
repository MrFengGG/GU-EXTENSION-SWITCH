/* Source-owned input kernel. Legacy manual queues below w_step's VM branch
 * remain available only for historical development-build comparisons. */
typedef struct {WState *s;const WObservation *o;uint64_t known,values;} WGroundQuery;
static unsigned world_property(WGroundQuery *q,unsigned property)
{
    uint64_t bit=(uint64_t)1<<property;
    if(q->known&bit)return (q->values&bit)!=0;
    q->known|=bit;unsigned value=0;WState *s=q->s;const WObservation *o=q->o;
    static const unsigned commands[]={39,53,60,25,46,51,52,32};
    if(property<8)value=w_controls_query(&s->controls,commands[property],1,0);
    else switch(property){
    case 8:value=o->base.motion_finished;break;
    case 9:value=1;break; /* contact is validated by the native monster registry */
    case 10:value=o->rank>=1;break;
    case 11:value=w_controls_query(&s->controls,24,1,0);break;
    case 12:value=s->hit_success;break;
    case 13:value=o->grounded;break;
    case 14:value=1;break; /* source Finish gauge threshold is0; colour is separate */
    case 15:value=o->base.gauge>=25;break;
    case 16:value=o->base.gauge>=15;break;
    case 17:value=o->base.gauge>=20;break;
    case 18:value=s->counter_success&&s->hit_success;break;
    }
    if(value)q->values|=bit;
    return value;
}
static int world_query_node(WGroundQuery *q,unsigned node)
{
    const WGroundNode *n=w_ground_node(node);if(!n)return -1;
    for(unsigned i=0;i<n->count;++i){
        const WGroundEdge *edge=world_ground_edges+n->offset+i;
        unsigned stack[32],top=0;
        for(unsigned j=0;j<edge->count;++j){
            WGroundTerm term=world_ground_terms[edge->offset+j];
            if(term.op<=1){if(top>=32)return -1;stack[top++]=term.op?world_property(q,term.value):term.value;}
            else{
                if(term.value>top)return -1;
                unsigned result=term.op==2;
                for(unsigned k=0;k<term.value;++k){unsigned v=stack[--top];if(term.op==2)result&=v;else result|=v;}
                stack[top++]=result;
            }
        }
        if(top==1&&stack[0])return (int)edge->target;
    }
    return -1;
}
static void world_input_permission(unsigned source,const WEvent *event,uint32_t *permission)
{
    for(unsigned i=0;i<8;++i)permission[i]=event&&i<7?event->input[i]:0;
    permission[2]=(permission[2]&~(3u<<22))|(w_foresight_stage(source,event)<<22);
}
/* In the guild animations these four follow-ups visibly dwell after the
 * swing. Advance only the requested attack's buffered -> executable bit.
 * Keep all chord, dodge and special-sheathe permissions on their own clock. */
static void allow_buffered_link(uint32_t *permission,const WEvent *ahead,WInput input)
{
    unsigned mask=3u<<input.shift;
    if((permission[input.word]&mask)==(1u<<input.shift) && (ahead->input[input.word]&mask)==mask)
        permission[input.word]|=2u<<input.shift;
}
static void guild_link_permission(const WObservation *o,unsigned source,uint32_t *permission)
{
    unsigned action=o->base.native_action;
    WInput input;
    float lead;
    if(source==107 && action==25 && o->previous_weapon_action==4){
        input=WI_A;lead=5.f;
    }else if(source==102 && action==5){
        input=WI_A;lead=6.f;
    }else if((source==103||source==127||source==128) && o->base.gauge>=20){
        input=WI_R;lead=8.f;
    
    }else return;
    const WEvent *ahead=w_event(source,o->base.animation_frame+lead);
    if(!ahead)return;
    allow_buffered_link(permission,ahead,input);
    if(source==107)allow_buffered_link(permission,ahead,WI_X);
}
static unsigned world_source_node(unsigned source)
{
    switch(source){
    case 1:return 0;case 101:return 11;case 102:return 10;case 103:return 7;
    case 104:return 1;case 105:return 4;case 106:return 12;case 107:return 3;
    case 108:return 2;case 109:return 5;case 110:return 6;case 112:return 23;
    case 127:return 9;case 128:return 8;case 140:return 28;case 170:return 45;
    case 174:return 57;case 307:return 64;
    case 308:case 309:case 310:case 311:return 65;
    default:return 0xffff;
    }
}
/* Plain ground attacks use their World graph edges, including LinkMotion.
 * Spirit-chain insertions keep the native action context for gauge spending. */
static WDecision world_route(WState *s,const WObservation *o,unsigned edge)
{
    const WGroundNode *n=w_ground_node(edge);
    if(!n)return (WDecision){0};
    int dest=n->kind==2?w_ground_select(edge,0):(int)edge;
    if(dest==28||dest==45||dest==61||(s->move==W_SMALL&&edge==82))
        return ground_enter(s,o,edge,0);
    unsigned plain=dest==3 || dest==4 || (dest>=7 && dest<=11) || dest==38;
    unsigned from_source=s->move?s->source:w_guild_source(o->state,o->base.native_action,o->base.motion);
    /* The guild spirit slashes also expose the original buffered attack graph.
     * Use its ordered directional/neutral fade links before GU can commit
     * one from its own cancel frame. Keep the native spirit spend handlers. */
    if(!s->move && from_source==107 && w_spirit_upper(o->base.native_action,o->previous_weapon_action)){
        if(dest==2 || dest==1)
            return (WDecision){.kind=W_NATIVE,.native_action=dest==2?27u:(o->base.gauge>=15?16u:17u),.heading=o->base.heading};
    }
    if(!s->move && from_source==112){
        if(dest==12)return (WDecision){.kind=W_NATIVE,.native_action=24,.heading=o->base.heading};
        if(dest>=7 && dest<=9)return ground_enter_from(s,o,edge,0,112);
    }
    if(!s->move && w_spirit_ground_main(from_source)){
        unsigned next=0;
        if(dest==12)next=23;
        else if(dest==2)next=26;
        else if(dest==5)next=30;
        else if(dest==23)next=22;
        else if(dest==38)next=25;
        if(next)return (WDecision){.kind=W_NATIVE,.native_action=next,.heading=o->base.heading};
        if(plain)return ground_enter_from(s,o,edge,0,from_source);
    }
    if(plain && (s->move || from_source==1 || from_source==101 || from_source==102 ||
                 ((dest==7||dest==8||dest==9)&&from_source==110) ||
                 from_source==103 || from_source==105 || from_source==107 || from_source==127 || from_source==128))
        return ground_enter_from(s,o,edge,0,from_source);
    if(!s->move){
        /* The two ordinary combo edges use GU's thrust and combo upper.
         * Spirit insertions share these poses but have different actions. */
        unsigned from=o->base.native_action, motion=o->base.motion;
        unsigned source=w_guild_source(o->state,from,motion);
        unsigned follow=0;
        if(source==102 && from==5 && dest==4 && w_controls_query(&s->controls,32,1,0))follow=4;
        if((source==103||source==127||source==128) && dest==6 && o->base.gauge>=20)follow=48;
        if(source==110 && (from==48||from==49) && dest==2 && o->base.gauge>=20)follow=50;
        if(follow)return (WDecision){.kind=W_NATIVE,.native_action=follow,.heading=o->base.heading};
        if(edge==1&&w_guild_spirit_opener(from,motion,o->previous_weapon_action))
            return (WDecision){.kind=W_NATIVE,.native_action=o->base.gauge>=15?16:17,.heading=o->base.heading};
        unsigned upper=(from==4&&motion==0x569&&edge==31)||(from==22&&(motion==0x569||motion==0x570)&&edge==3);
        unsigned thrust=(from==25||from==41)&&motion==0x56b&&edge==4;
        if((from==7||from==25||from==41)&&motion==0x56b&&edge==39)
            return (WDecision){.kind=W_NATIVE,.native_action=5,.heading=o->base.heading};
        if(upper||thrust)
            return (WDecision){.kind=W_NATIVE,.native_action=upper?25:4,.heading=o->base.heading};
        return (WDecision){0};
    }

    unsigned action;
    switch(dest){
    case 1:action=o->base.gauge>=15?16:17;break;
    case 2:action=26;break;
    case 3:case 38:action=25;break;
    case 4:action=4;break;
    case 5:action=30;break;
    case 6:action=48;break;
    case 7:action=8;break;
    /* Measured against camera-centered walking: GU 28 travels left, 29 right. */
    case 8:action=28;break;
    case 9:action=29;break;
    case 10:action=5;break;
    case 11:action=0;break;
    case 12:action=23;break;
    case 23:action=22;break;
    default:return (WDecision){0};
    }
    WDecision d=w_leave(s);d.kind=W_NATIVE;d.native_action=action;d.heading=o->base.heading;
    return d;
}
/* Preserve a two-button tap across GU's native request hook and the
 * partner's delayed confirmation. Both physical buttons must overlap on
 * the same stock attack in a valid source window. */
static void world_guild_chords(WState *s,unsigned held,const uint32_t *permission)
{
    WControls *c=&s->controls;
    static const unsigned ids[]={53,60,24},partners[]={ML_X,ML_A,ML_B},buttons[]={0,1,3};
    for(unsigned i=0;i<3;++i){
        unsigned id=ids[i],mask=ML_R|partners[i];
        unsigned stage=w_command_stage(permission,id);
        if(!stage||(held&~mask)){
            if(s->gu_chord_wait==id)s->gu_chord_wait=0;
            continue;
        }
        if(held==mask&&(w_command_has(c->commands.raw,id)||w_command_has(c->commands.observed,id)))
            s->gu_chord_wait=id;
        if(s->gu_chord_wait!=id)continue;
        if(c->buttons[buttons[i]].pressed){
            w_command_collect(&c->commands,id,stage,0,0,0,0);
            w_command_promote(&c->commands,id);
        }
        if(!c->buttons[buttons[i]].waiting)s->gu_chord_wait=0;
    }
}
static WDecision world_command_step(WState *s,const WObservation *o,unsigned source,const WEvent *event)
{
    const MLObservation *b=&o->base;
    unsigned idle=!s->move&&(o->state==1||o->state==2)&&b->native_action<=5&&o->grounded;
    unsigned air_spirit=!s->move&&o->state==16&&
        ((((b->native_action>=42&&b->native_action<=47)||(b->native_action>=76&&b->native_action<=81))&&
          (b->motion==0x598||b->motion==0x568))||
         (b->native_action>=72&&b->native_action<=75&&
          ((b->motion>=0x599&&b->motion<=0x59c)||b->motion==0x568)));
    if(s->air_sheathe_sample!=b->sample_sequence){
        s->air_sheathe_sample=b->sample_sequence;
        if(!air_spirit)s->air_sheathe_buffer=0;
        else{
            if(b->simulation_delta>0&&b->simulation_delta<30)
                s->air_sheathe_buffer-=b->simulation_delta/60;
            if(!o->grounded&&b->held==(ML_R|ML_B)&&s->air_sheathe_held!=(ML_R|ML_B))
                s->air_sheathe_buffer=.35f;
        }
        s->air_sheathe_held=b->held;
    }
    if(!s->move){
        source=w_guild_source(o->state,b->native_action,b->motion);
        if(!source||!o->grounded){s->controls=(WControls){0};s->gu_chord_wait=0;return (WDecision){0};}
        if(air_spirit&&(b->motion==0x568||b->motion==0x59a||b->motion==0x59c)&&b->animation_frame>=10&&b->animation_frame<60&&
           s->air_sheathe_buffer>0&&!(b->held&(ML_X|ML_A|ML_Y|ML_ZR))){
            s->air_sheathe_buffer=0;
            return enter(s,o,W_SHEATHE,ML_R|ML_B);
        }
        event=w_event(source,idle?0:b->animation_frame);
    }
    uint32_t permission[8];world_input_permission(source,event,permission);
    if(!s->move && o->state==16)guild_link_permission(o,source,permission);
    const float direction[4]={(float)b->input_heading,0,0,0};
    int delta=ml_heading_delta(b->input_heading,b->heading);
    /* Recorded GU input: positive quarter-turn is the hunter's left.
     * Original World motion128 is left,127 is right; legacy preview labels
     * had these reversed and must not define this command binding. */
    unsigned facing=delta>=8192&&delta<=24576?3:
        delta<=-8192&&delta>=-24576?1:delta>24576||delta< -24576?2:0;
    if(s->input_motion!=b->motion){w_controls_bind(&s->controls);s->input_motion=b->motion;s->gu_chord_wait=0;}
    /* A short R+B tap can end before the two Foresight cancel windows.
     * Latch only a fresh chord; the source timeline still decides entry. */
    unsigned sheath_edge=b->held==(ML_R|ML_B)&&
        !(s->controls.buttons[2].raw&&s->controls.buttons[3].raw);
    w_controls_tick(&s->controls,b->actor,b->epoch,b->sample_sequence,b->held,
        b->simulation_delta/60,permission,direction,b->magnitude>=50,facing,facing);
    if(!s->move)world_guild_chords(s,b->held,permission);
    else s->gu_chord_wait=0;
    float frame=b->animation_frame;
    if(s->main_source&&(b->motion_finished||frame>=w_clip(source)->length-1)){
        unsigned main=s->main_source;s->main_source=0;
        return ground_motion(s,main,source,frame,W_MOTION);
    }
    if(s->move==W_SHEATHE){
        if(event&&event->phase==1&&b->simulation_delta>0&&b->simulation_delta<30)
            s->hold_seconds+=b->simulation_delta/60;
        if(w_controls_query(&s->controls,39,1,0))return enter(s,o,W_BIG,ML_R);
        if(w_controls_query(&s->controls,25,1,0))return enter(s,o,W_SMALL,ML_X);
        if(s->hold_seconds>=3.5f)return enter(s,o,W_SHEATHE_END,0);
        return (WDecision){0};
    }
    if(s->move==W_THRUST&&s->hit_success&&o->rank>=1){
        if(o->contact_pause)return (WDecision){0};
        return enter(s,o,W_RISE,0);
    }
    if(s->move==W_RISE){
        /* The last displayed pose in the two original jump starts is F45.32.
         * GU binds the successor on the next engine update. */
        if(b->motion_finished||frame>=w_clip(source)->length-2)return enter(s,o,W_AIR,0);
        return (WDecision){0};
    }
    if(s->move==W_AIR){
        if(o->grounded&&frame>0)return enter(s,o,W_LAND,0);
        WGroundQuery air={.s=s,.o=o};
        int next=world_query_node(&air,56);
        if(next==58){
            WDecision cut=enter(s,o,W_DOWN,ML_R|ML_X|ML_A);
            cut.manual_helm=1;
            return cut;
        }
        /* The GU air pose has no slash collider; finish the released-input
         * route with an actual downward swing after the manual input window. */
        if(frame>=60)return enter(s,o,W_DOWN,0);
        return (WDecision){0};
    }
    if(s->move==W_DOWN){if(o->grounded&&frame>0)return enter(s,o,W_LAND,0);return (WDecision){0};}
    if(s->move==W_SHEATHE_END){
        if(b->motion_finished||frame>=w_clip(source)->length-1){WDecision d=w_leave(s);d.kind=W_IDLE;return d;}
        return (WDecision){0};
    }
    if(!s->move&&(source==149||source==154)){
        if(w_controls_query(&s->controls,24,1,0))return enter(s,o,W_SHEATHE,ML_R|ML_B);
        if(w_controls_query(&s->controls,60,1,0))
            return enter(s,o,W_FORESIGHT,ML_R|ML_A);
        if(w_controls_query(&s->controls,53,1,0))return enter(s,o,W_THRUST,ML_R|ML_X);
        return (WDecision){0};
    }
    unsigned node=s->move==W_GROUND?s->ground_node:world_source_node(source);
    if(!s->move && source==107 && w_spirit_upper(b->native_action,o->previous_weapon_action))
        node=38;
    if(node==0xffff||!o->grounded)return (WDecision){0};
    if(s->move==W_FORESIGHT){
        if(sheath_edge&&frame>=13&&frame<90){
            s->queued=W_SHEATHE;s->queue_until=frame<47?47:160;
        }
        if(s->queued==W_SHEATHE){
            if(frame>=s->queue_until||(b->held&(ML_X|ML_A|ML_Y|ML_ZR)))s->queued=0;
            else if(input_stage(event,WI_SHEATHE)==3)return ground_enter(s,o,61,ML_R|ML_B);
        }
    }
    WGroundQuery query={.s=s,.o=o};
    /* Shared weapon-ground special-sheathe transition, before local links.
     * Its own TIML command permission still owns both buffering and entry. */
    if(node!=0&&node!=64&&node!=65&&world_property(&query,11))
        return ground_enter(s,o,61,ML_R|ML_B);
    int next=world_query_node(&query,node);
    if(next>=0){
        WDecision d=world_route(s,o,(unsigned)next);
        if(d.kind!=W_KEEP)return d;
    }
    unsigned spirit_roll=!s->move && o->state==16 &&
        w_spirit_ground_roll(source,b->native_action,o->previous_weapon_action);
    if((s->move||spirit_roll)&&event&&((event->input[0]>>8)&3)==3&&
       w_controls_query(&s->controls,17,0,0)){
        unsigned side_roll=spirit_roll||s->move==W_GROUND||s->move==W_LAND||
            s->move==W_THRUST||s->move==W_FORESIGHT||s->move==W_BIG;
        WDecision d=w_leave(s);d.kind=W_ROLL;
        if(o->drawn && world_attack_back(b)){
            d.slot=WORLD_BACK_ROLL_SLOT;
            d.heading=b->heading;
        }else if(o->drawn && side_roll && b->magnitude>=50 && (facing==1 || facing==3)){
            d.native_action=facing==3?14:13;
            d.heading=b->heading;
        }else d.heading=b->magnitude>=50?b->input_heading:b->heading;
        return d;
    }
    if(s->move&&(b->motion_finished||frame>=w_clip(source)->length-1)){
        WDecision d=w_leave(s);d.kind=W_IDLE;return d;
    }
    return (WDecision){0};
}
