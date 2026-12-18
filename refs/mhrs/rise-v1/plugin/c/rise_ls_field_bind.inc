static struct { void *actor; unsigned area, action; } ls_low_landing;
static struct {
    void *actor;
    unsigned area,roll,landing,sample,held,pending,wirefall,impulse,back_roll;
    float air_time;
} ls_drawn_ledge;
static struct {
    void *actor;
    unsigned area,slot,heading;
} ls_evade_step_facing;

static unsigned rise_ledge_air(void *actor)
{
    if(ls_drawn_ledge.actor!=actor||ls_drawn_ledge.area!=byte(actor,AREA)||
       u16(actor,STATE)!=4||u16(actor,ACTION)!=(ls_drawn_ledge.roll?14:1))return 0;
    unsigned slot=ml_ls_motion_source_slot((u32)(uptr)actor,u16(actor,MOTION));
    return slot>=LS_LEDGE_DROP&&slot<=LS_LEDGE_LOOP?slot:0;
}

static unsigned rise_ledge_wirefall_input(void *actor)
{
    unsigned slot=rise_ledge_air(actor);
    /* Cmd41 enters front_direction only from a drawn step or its fall loop. */
    if(!slot||ls_drawn_ledge.roll||(slot==LS_LEDGE_DROP&&real(actor,FRAME)<20.f))return 0;
    ls_drawn_ledge.wirefall=1;
    return 1;
}

static unsigned rise_ledge_landing(void *actor)
{
    unsigned group=u16(actor,STATE),action=u16(actor,ACTION);
    unsigned carrier=(group==4&&(action==2||action==3))||(group==2&&action==21);
    if(!carrier||ls_drawn_ledge.actor!=actor||ls_drawn_ledge.area!=byte(actor,AREA))return 0;
    unsigned slot=ml_ls_motion_source_slot((u32)(uptr)actor,u16(actor,MOTION));
    return slot>=LS_LEDGE_LAND_SMALL&&slot<=LS_LEDGE_LAND_RUN?ls_drawn_ledge.landing:0;
}

static unsigned rise_ledge_motion(void *actor,unsigned action,unsigned motion)
{
    if(!(byte(actor,DRAWN)&1))return 0;
    unsigned group=u16(actor,STATE);
    if(group==4&&motion==5051&&(action==1||action==14)){
        if(rise_ledge_air(actor))return LS_LEDGE_LOOP;
        ls_drawn_ledge=(typeof(ls_drawn_ledge)){
            .actor=actor,.area=byte(actor,AREA),.roll=action==14,
            .sample=sample_sequence,.held=held,
            .back_roll=action==14&&u16(actor,MOTION)==0x500+RISE_ROLL_BACK_SLOT,
        };
        return action==14?LS_LEDGE_ROLL:LS_LEDGE_DROP;
    }
    /* A GU hard landing can continue into locomotion at 2:21 instead
     * of stationary recovery at 4:2. Carry the same fall into either. */
    unsigned running=group==2&&action==21&&motion==43;
    unsigned standing=group==4&&((action==3&&motion==5052)||(action==2&&motion==19));
    if((!running&&!standing)||ls_drawn_ledge.actor!=actor||
       ls_drawn_ledge.area!=byte(actor,AREA))return 0;
    unsigned old=ml_ls_motion_source_slot((u32)(uptr)actor,u16(actor,MOTION));
    if(old<LS_LEDGE_DROP||old>LS_LEDGE_LOOP)return 0;
    unsigned moving=running||u16(actor,0x1410)>=50;
    float air_time=ls_drawn_ledge.air_time;
    /* Native floor changes action before the post-sweep air tick can
     * count this contact step. Count it once on the outgoing air clock. */
    if(ls_drawn_ledge.sample!=sample_sequence){
        float step=real(actor,0x1c);
        if(step>0&&step<30.f)air_time+=step;
    }
    if(air_time<60.f){
        ls_drawn_ledge.landing=moving?RISE_LEDGE_SMALL_RUN:RISE_LEDGE_SMALL_STILL;
        return LS_LEDGE_LAND_SMALL;
    }
    ls_drawn_ledge.landing=moving?RISE_LEDGE_BIG_RUN:
        ls_drawn_ledge.roll?RISE_LEDGE_BIG_ROLL:RISE_LEDGE_BIG_STILL;
    return moving?LS_LEDGE_LAND_RUN:LS_LEDGE_LAND_BIG;
}
static unsigned rise_step_kind(void *actor)
{
    if(u16(actor,STATE)!=1||!(byte(actor,DRAWN)&1))return 0;
    unsigned action=u16(actor,ACTION);
    unsigned slot=ml_ls_motion_source_slot((u32)(uptr)actor,u16(actor,MOTION));
    if(action==LS_FIELD_STEP_ACTION){
        if(slot==LS_FIELD_STEP_SMALL)return RISE_STEP_SMALL;
        if(slot==LS_FIELD_STEP_MID)return RISE_STEP_MID;
    }
    if(action==LS_FIELD_STEP_HIGH_ACTION){
        if(slot==LS_FIELD_STEP_MID_COMMON)return RISE_STEP_MID;
        if(slot==LS_FIELD_STEP_HIGH)return RISE_STEP_HIGH;
    }
    return RISE_STEP_NONE;
}

static const struct LsEvadeStep *rise_evade_step(void *actor,unsigned *direction)
{
    if(u16(actor,STATE)!=1||!(byte(actor,DRAWN)&1))return 0;
    unsigned action=u16(actor,ACTION);
    if(action!=LS_FIELD_STEP_ACTION&&action!=LS_FIELD_STEP_HIGH_ACTION)return 0;
    unsigned slot=ml_ls_motion_source_slot((u32)(uptr)actor,u16(actor,MOTION));
    if(direction)*direction=slot;
    return ls_evade_step_row(slot);
}

static unsigned rise_moving_sheathe_bound(void *actor)
{
    return u16(actor,STATE)==1&&u16(actor,ACTION)==LS_FIELD_SHEATHE_MOVING_ACTION&&
        ml_ls_motion_source_slot((u32)(uptr)actor,u16(actor,MOTION))==LS_FIELD_SHEATHE_MOVING;
}

static unsigned rise_field_motion(void *actor, unsigned motion, float start)
{
    if(!local_guild(actor) || world.move)return motion;
    unsigned group=u16(actor,STATE),action=u16(actor,ACTION), slot=0;
    if(group==2&&action==21){
        slot=rise_ledge_motion(actor,action,motion);
    }else if(group==1 || group==2){
        if(motion==5002&&group==1)slot=LS_FIELD_DRAW;
        else if(motion==5003&&group==1)slot=LS_FIELD_SHEATHE;
        else if(motion==5000+LS_FIELD_SHEATHE_MOVING_NATIVE&&group==1&&action==LS_FIELD_SHEATHE_MOVING_ACTION)
            slot=LS_FIELD_SHEATHE_MOVING;
        else if(motion==5004&&group==2&&(byte(actor,DRAWN)&1))slot=LS_FIELD_WALK;
        else if(motion==5000+LS_FIELD_STEP_NATIVE&&group==1&&action==LS_FIELD_STEP_ACTION&&
                (byte(actor,DRAWN)&1)){
            float rise=real(actor,0x2ec4)-real(actor,0x44);
            slot=rise>=150.f?LS_FIELD_STEP_MID:LS_FIELD_STEP_SMALL;
        }else if(motion==LS_FIELD_STEP_HIGH_NATIVE&&group==1&&action==LS_FIELD_STEP_HIGH_ACTION&&
                 (byte(actor,DRAWN)&1)){
            float rise=real(actor,0x2ec4)-real(actor,0x44);
            if(rise>=150.f)slot=rise>=250.f?LS_FIELD_STEP_HIGH:LS_FIELD_STEP_MID_COMMON;
        }
    }else if(group==4){
        slot=rise_ledge_motion(actor,action,motion);
    }else if(group==16){
        unsigned normal=w_rise_jump_slash(action);
        unsigned spirit=(action>=42&&action<=47)||(action>=72&&action<=81);
        unsigned previous=*(const uint16_t *)((uptr)actor+MOTION);
        if(action==20&&motion==5126)slot=LS_FIELD_SPIRIT_DRAW;
        else if((action==72||action==73) && motion==5154 && previous==0x500+LS_FIELD_SPIRIT_LOW){
            ls_low_landing.actor=actor;
            ls_low_landing.area=byte(actor,AREA);
            ls_low_landing.action=action;
            slot=LS_FIELD_LOW_LAND;
        }else if(motion==5104 && previous==0x500+LS_FIELD_LOW_LAND && start==82.f &&
                 ls_low_landing.actor==actor && ls_low_landing.area==byte(actor,AREA) &&
                 ls_low_landing.action==action){
            slot=LS_FIELD_LOW_FINISH;
            ls_low_landing.actor=0;
        }else if(normal&&(motion==5150||
                 (motion==5000+LS_AIR_DRAW_START_MOTION-0x500&&rise_jump_slash_ready(actor))))
            slot=LS_FIELD_JUMP;
        else if(normal && motion==5101)slot=LS_FIELD_JUMP_LAND;
        else if(spirit && motion==5153)slot=LS_FIELD_SPIRIT_LOW;
        else if(spirit && motion==5155)slot=LS_FIELD_SPIRIT_MID;
        else if(spirit && motion==5157)slot=LS_FIELD_SPIRIT_RED;
        else if((action==76&&motion==5152&&(byte(actor,DRAWN)&1))||
                (action==42&&motion==5000+LS_AIR_SPIRIT_DRAW_START_MOTION-0x500&&
                 rise_travel_attack_owned(actor))){
            unsigned rank=word(actor,0x3330);
            slot=rank==3?LS_FIELD_SPIRIT_RED:rank?LS_FIELD_SPIRIT_MID:LS_FIELD_SPIRIT_LOW;
        }
        else if(spirit && motion==5156)slot=LS_FIELD_MID_LAND;
    }
    if(!slot)return motion;
    void *resource=(void *)(uptr)word(actor,0xf18);
    void *bank=resource?(void *)(uptr)word(resource,0x64):0;
    unsigned from=u16(actor,MOTION)-0x500;
    if(group==1&&from>=RISE_ROLL_LEFT_SLOT&&from<=RISE_ROLL_BACK_SLOT){
        unsigned left=slot==LS_FIELD_STEP_SMALL?LS_EVADE_STEP_SMALL:
            slot==LS_FIELD_STEP_MID?LS_EVADE_STEP_MID:
            slot==LS_FIELD_STEP_MID_COMMON?LS_EVADE_STEP_MID_COMMON:
            slot==LS_FIELD_STEP_HIGH?LS_EVADE_STEP_HIGH:0;
        if(left){
            const struct LsEvadeStep *row=ls_evade_step_row(left);
            unsigned evade_slot=from==RISE_ROLL_BACK_SLOT?row->back:row->left;
            if(from==RISE_ROLL_RIGHT_SLOT&&world_silk_slot_ready((uptr)bank,row->right,row->main_frames+58))
                evade_slot=row->right;
            if(world_silk_slot_ready((uptr)bank,evade_slot,row->main_frames+58)){
                unsigned heading;
                if(ml_ls_evade_ledge_heading((u32)(uptr)actor,&heading)){
                    put(actor,HEADING,heading);
                    put(actor,TARGET,heading);
                    const void *header=(const void *)(uptr)word(bank,8+4*evade_slot);
                    const void *tracks=(const void *)(uptr)word(header,0);
                    /* Older overlays had no compensation track. */
                    if(tracks&&byte(tracks,1)==3)
                        ls_evade_step_facing=(typeof(ls_evade_step_facing)){
                            .actor=actor,.area=byte(actor,AREA),.slot=evade_slot,.heading=heading,
                        };
                    slot=evade_slot;
                }
            }
        }
    }
    if((action==42||action==76)&&slot>=LS_FIELD_SPIRIT_LOW&&slot<=LS_FIELD_SPIRIT_RED){
        const void *hit_resource=(const void *)(uptr)word(actor,0x3198);
        const void *hdp=hit_resource?(const void *)(uptr)word(hit_resource,0x64):0;
        const unsigned last=action==76&&slot==LS_FIELD_SPIRIT_RED?RISE_RED_AIR_HDP_LAST:RISE_AIR_SPIRIT_HDP_LAST;
        if(!hdp||word(hdp,0)!=0x00504448||word(hdp,8)<=last||
           !bank||u16(bank,6)<=LS_FIELD_MID_LAND||
           !word(bank,8+4*LS_FIELD_LOW_LAND)||!word(bank,8+4*LS_FIELD_LOW_FINISH)||
           !word(bank,8+4*LS_FIELD_MID_LAND)||!word(bank,8+4*LS_FIELD_JUMP_LAND))return motion;
    }
    return bank&&u16(bank,6)>slot&&word(bank,8+4*slot)?5000+slot:motion;
}

static void rise_step_lift(void *actor,const MLObservation *o)
{
    static void *owner;
    static unsigned generation;
    unsigned kind=rise_step_kind(actor);
    const struct LsEvadeStep *evade=rise_evade_step(actor,0);
    if(!kind&&!evade){if(owner==actor)owner=0;return;}
    if((kind==RISE_STEP_SMALL&&!evade)||(owner==actor&&generation==o->bind_generation)||
       o->animation_frame>1.f)return;
    /* f_4ded84 has resolved the ledge and armed the native lift.
     * Extend only the lift interval and its velocity to the source clock. */
    float start=real(actor,0x2734),end=real(actor,0x2738);
    float velocity=real(actor,0x1014);
    if(!(start>=0.f&&end>start&&end<=24.f&&velocity>0.f&&velocity<=120.f))return;
    float duration=evade?evade->lift_frames:kind==RISE_STEP_HIGH?42.f:18.f;
    set_real(actor,0x2734,0.f);
    set_real(actor,0x2738,duration);
    set_real(actor,0x1014,velocity*(end-start)/duration);
    owner=actor;
    generation=o->bind_generation;
}

static void rise_evade_step_turn(void *actor,const MLObservation *o)
{
    if(ls_evade_step_facing.actor!=actor)return;
    unsigned slot;
    const struct LsEvadeStep *row=rise_evade_step(actor,&slot);
    if(!row||slot!=ls_evade_step_facing.slot||byte(actor,AREA)!=ls_evade_step_facing.area){
        ls_evade_step_facing.actor=0;
        return;
    }
    float frame=o->animation_frame-row->main_frames;
    if(slot==row->back){
        ml_ls_evade_step_turn((u32)(uptr)actor,ls_evade_step_facing.heading,frame);
        return;
    }
    if(frame<16.f)return;
    /* Angle types 5/6 set a quarter-turn target at MOT463 F16.
     * Keep the .2 radian step and its root compensation on the same clock. */
    const float units_per_radian=10430.37835f;
    float turn=(frame-16.f)*.2f*units_per_radian;
    if(turn>16384.f)turn=16384.f;
    int steer=(int)(turn+.5f);
    if(slot==row->left)steer=-steer;
    unsigned heading=(ls_evade_step_facing.heading+steer)&65535u;
    put(actor,HEADING,heading);
    put(actor,TARGET,heading);
}

static unsigned rise_evade_step_exit(void *actor,const MLObservation *o)
{
    unsigned slot;
    const struct LsEvadeStep *row=rise_evade_step(actor,&slot);
    if(!row||o->magnitude<50||real(actor,0x44)>real(actor,0x10f0)+1.f)return 0;
    unsigned back=slot==row->back;
    if(o->animation_frame<row->main_frames+(back?30.f:20.f)||
       !ml_ls_evade_gait_ready((u32)(uptr)actor))return 0;

    ml_ls_queue_evade_gait((u32)(uptr)actor,RISE_EVADE_WALK_FORWARD_SLOT,back?16.f:0.f,back?10.f:8.f);
    ++submitting;
    virtual_request(actor,2,0,0);
    --submitting;
    return u16(actor,STATE)==2&&u16(actor,ACTION)==0;
}
