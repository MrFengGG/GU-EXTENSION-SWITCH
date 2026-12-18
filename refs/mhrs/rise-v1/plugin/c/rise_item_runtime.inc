#include "rise_ls_locale.h"
static Word ls_item_actor;
unsigned ml_ls_motion_source_slot(Word,unsigned);
#include "std_gait_audio.inc"
static Call ls_native_ground;
static MedicineCall5 ls_native_sheathe_finish;
#include "rise_ls_evade_step_pose.inc"
#include "rise_ls_evade_step_probe.inc"

static bool ls_attack_from_wire_landing(Word actor, enum RollDraw draw, uint16_t heading)
{
    extern unsigned ml_ls_common_landing_draw(Word actor, unsigned spirit, unsigned heading);
    /* The source selects wp_on for a neutral stick at the draw check. */
    if(draw==ROLL_DRAW_READY||!wire_landing_active(actor))return false;
    const unsigned spirit=draw==ROLL_DRAW_AXE;
    /* The slide-run branch enters the spirit draw with its evaluated yaw. */
    if(spirit&&wiredash.landing==WIRE_SLIDE_RUN)heading=FIELD(uint16_t,actor,HEADING);
    return ml_ls_common_landing_draw(actor,spirit,heading);
}

unsigned ml_ls_common_landing_pose(Word actor)
{
    const unsigned slot=current_blade_slot(actor);
    for(unsigned i=0;i<WIRE_SLIDE_RUN;++i)
        if(slot==wire_land_motions[i].slot)return 1;
    return slot>=wire_slide_runs[0][0].slot&&slot<=wire_slide_runs[3][2].slot;
}

unsigned ml_ls_common_landing_turn(Word actor, unsigned motion)
{
    if(!wire_landing_active(actor)||wiredash.landing!=WIRE_LARGE_RUN)return 0;
    const unsigned alias=motion-5000;
    return (alias==0||alias==8||alias==10)&&
        extended_source[alias]==wire_land_motions[WIRE_LARGE_TURN].slot;
}

unsigned ml_ls_common_natural_land(Word actor, float elapsed, unsigned jump)
{
    extern unsigned ml_ls_common_carrier(Word);
    if(!base||!combat_active(actor)||wiredash.actor||(FIELD(uint8_t,actor,DRAWN)&1))return 0;
    const float middle=jump?62.f:60.f,large=jump?100.f:120.f;
    const enum WireTouchdown strength=elapsed>=large?TOUCH_LARGE:
        elapsed>=middle?TOUCH_MIDDLE:TOUCH_LIGHT;
    const bool moving=FIELD(uint16_t,actor,STICK_MAGNITUDE)>=50;
    const enum WireLanding landing=wire_level_landing(strength,moving);
    const struct WireLandMotion *motion=&wire_land_motions[landing];
    const unsigned slot=motion->slot;
    if(!contains_motion_set(actor,&slot,1)||!ml_ls_common_carrier(actor))return 0;

    const uint16_t heading=FIELD(uint16_t,actor,HEADING);
    wiredash=(typeof(wiredash)){.actor=actor,.land_basis=heading,.land_heading=heading,.natural_land=true};
    stop_air_motion(actor);
    if(stage_wire_landing(actor,landing,motion->slot,motion->length,4)){
        forge_log(1,"[rise-ls] natural land %u after %.2f airborne frames",motion->slot,(double)elapsed);
        return 1;
    }
    finish_wire_landing(actor);
    request_action(actor,1,0);
    return 0;
}

unsigned ml_ls_common_natural_binding(Word actor, unsigned motion)
{
    const unsigned alias=motion-5000;
    if(wiredash.actor!=actor||!wiredash.natural_land||(alias!=0&&alias!=8&&alias!=10))return 0;
    const unsigned source=extended_source[alias];
    for(unsigned i=WIRE_LIGHT_WAIT;i<=WIRE_LARGE_RUN;++i)
        if(source==wire_land_motions[i].slot)return 1;
    return 0;
}

unsigned ml_ls_natural_air_command(unsigned pressed,unsigned held,unsigned *attack)
{
    if(ls_sheathed_spirit_pressed(pressed,held)){
        *attack=42;
        return physical_weapon_button()|(held&(PAD_X|PAD_A));
    }
    if(!(pressed&PAD_X))return 0;
    *attack=32;
    return PAD_X;
}

static Word ls_ground(Word actor,Word b,Word c,Word d)
{
    scale_dash_root(actor);
    return ls_native_ground(actor,b,c,d);
}

void ml_ls_scroll_animation(unsigned page)
{
    scroll_hud_age = page ? 0.f : 11.f;
    scroll_hud_first_frame = page != 0;
}

void ml_ls_items_tick(Word main_text, Word actor, unsigned blue, unsigned wire)
{
    if (!actor && !ls_item_actor) return;
    base = main_text;
    if (!attempted && actor) {
        attempted = true;
        if(morph_weapon_entry(0x2e9720,0xe92d4830,0xed2d8b0a))
            forge_hook_create((void *)(uintptr_t)(base+0x2e9720),(void *)ls_ground,(void **)&ls_native_ground);
        std_gait_audio_install();
        install_field_slope();
        install_field_dive();
        if(morph_weapon_entry(0x2b6e94,0xe92d4010,0xe24dd010))
            ls_native_sheathe_finish=(MedicineCall5)(uintptr_t)(base+0x2b6e94);
        original_roll_bind=(PlayMotion)(uintptr_t)(base+0x2a1d8c);
        install_roll_timer();
        install_rise_running(ls_native_ground!=0);
        if (morph_weapon_entry(0xafe6d4, 0xe92d47f0, 0xed2d8b02))
            sample_field_track = (FieldTrackSample)(uintptr_t)(base + 0xafe6d4);
        install_evade_step_pose();
        install_evade_ledge_probe();
        forge_log(1, "[rise-ls] native items; movement=%u", ls_native_ground != 0);
    }
    if (actor) {
        update_radial_settings();
        update_wirefall_recovery_clock(actor);
    }
    if(evade_step_pose.actor&&(actor!=evade_step_pose.actor||
       (FIELD(uint16_t,actor,MAIN_MOTION)==evade_step_pose.motion&&
        FIELD(float,actor,MAIN_FRAME)>=evade_step_pose.start+evade_step_pose.blend)))
        evade_step_pose.actor=0;
    if(evade_step_departure.actor&&(actor!=evade_step_departure.actor||
       FIELD(uint8_t,actor,ROLL_AREA)!=evade_step_departure.area))
        evade_step_departure.actor=0;
    if(evade_ledge_probe.actor&&(actor!=evade_ledge_probe.actor||
       FIELD(uint16_t,actor,MAIN_MOTION)!=evade_ledge_probe.motion))
        evade_ledge_probe.actor=0;
    ls_item_actor = actor;
    scroll_blue = blue != 0;
    ls_wire_hud = wire;
    float step = actor ? FIELD(float,actor,0x1c) : 0.f;
    update_scroll_hud(actor,step);
    scroll_hud = actor && !scroll_menu_open() && !forge_graphics_isMenuOpen() ? 1 + scroll_blue : 0;
    if (scroll_hud_first_frame) scroll_hud_first_frame = false;
    else if (scroll_hud_age < 11.f) scroll_hud_age += step;
}

void ml_ls_draw_overlay(unsigned visible)
{
    if (!ls_item_actor || !visible || !scroll_hud) return;
    const Viewport *view = igGetMainViewport();
    void *draw = igGetForegroundDrawList_Nil();
    void *font = igGetFont();
    if (view && view->size.y >= 100.f && draw && font) {
        draw_scroll_icon(draw,font,view);
    }
}

void ml_ls_hud_settings(void)
{
    if (ls_item_actor && igCollapsingHeader_TreeNodeFlags(LS_TEXT("太刀崛起风格 HUD","Rise Long Sword HUD"),0) && prepare_radial_editor())
        draw_scroll_hud_editor();
}

unsigned ml_ls_common_start(Word actor,unsigned kind)
{
    if(!combat_active(actor) || kind>3)return 0;
    if(kind==3)return try_wirefall(actor);
    if(wire_landing_wire_window(actor))return queue_wiredash_input(actor,kind);
    return start_wiredash(actor,kind);
}

unsigned ml_ls_common_airborne(Word actor) { return dash_airborne(actor); }

unsigned ml_ls_common_ledge_wirefall(Word actor)
{
    if(!combat_active(actor)||FIELD(uint16_t,actor,ACTION_GROUP)!=4||
       FIELD(uint16_t,actor,ACTION_NO)!=1||FIELD(uint8_t,actor,PHYSICS_MODE)!=2||
       hopper_grounded(actor))return 0;
    return start_wirefall(actor,false,false);
}

unsigned ml_ls_common_travel_tick(Word actor)
{
    if(!actor)return wiredash.actor!=0;
    if(actor!=wiredash.actor)return 0;
    if(!dash_bound(actor)){finish_wire_landing(actor);return 0;}
    update_wiredash(actor);
    return 1;
}

void ml_ls_common_stop(Word actor)
{
    if(ls_wire_edge_actor==actor){ls_wire_edges=0;ls_wire_edge_actor=0;}
    if(wiredash.actor==actor)finish_wire_landing(actor);
    if(wire_recovery_clock.actor==actor)stop_wirefall_recovery_clock(actor);
}

/* Latch the selected source gait before GU requests its normal drawn-run
 * layer. Replace that bind in place so the native loop clock never plays first. */
static struct {
    Word actor,from;
    unsigned area,slot;
    float start,blend;
} evade_gait_entry;

void ml_ls_evade_step_turn(Word actor,unsigned heading,float frame)
{
    apply_root_turn(actor,find_root_turn(5462),(uint16_t)heading,frame);
}

void ml_ls_queue_evade_gait(Word actor,unsigned slot,float start,float blend)
{
    evade_gait_entry.actor=actor;
    evade_gait_entry.from=FIELD(uint16_t,actor,MAIN_MOTION);
    evade_gait_entry.area=FIELD(uint8_t,actor,0x1054);
    evade_gait_entry.slot=slot;
    evade_gait_entry.start=start;
    evade_gait_entry.blend=blend;
}

static void ls_bind_evade_gait(Word actor,Word *motion,Word *flags,float *blend,float *start,float *rate)
{
    if(evade_gait_entry.actor!=actor||*motion==0xffffu)return;
    evade_gait_entry.actor=0;
    if((*motion!=5004u&&*motion!=5000+LS_DRAWN_RUN_LOOP)||!is_action(actor,2,0)||
       FIELD(uint16_t,actor,MAIN_MOTION)!=evade_gait_entry.from||
       FIELD(uint8_t,actor,0x1054)!=evade_gait_entry.area)return;
    unsigned source=evade_gait_entry.slot;
    if(!contains_motion_set(actor,&source,1))return;
    enum DrawnGait gait=source==RISE_EVADE_WALK_FORWARD_SLOT?DRAWN_EVADE_FORWARD:
        source==RISE_EVADE_WALK_BACK_SLOT?DRAWN_EVADE_BACK:DRAWN_WALK_LOOP;
    unsigned slot=private_motion_slot(actor,source);
    *motion=5000+slot;
    *flags|=0x81;
    *start=evade_gait_entry.start;
    *blend=evade_gait_entry.blend-2;
    *rate=1.f;
    FIELD(float, actor, WALK_MOTION_RATE_SCALE)=1.f;
    drawn_walk.actor=actor;
    drawn_walk.sword=true;
    drawn_walk.gait=gait;
    drawn_walk.slot=slot;
    drawn_walk.entry_actor=0;
    drawn_walk.origin=FIELD(uint16_t,actor,HEADING);
    drawn_walk.entry_yaw=0;
    drawn_walk.turn=find_root_turn(source);
    drawn_walk.carry_step=false;
}

void ml_ls_common_motion(Word actor,Word *motion,Word *flags,float *blend,float *start,float *rate)
{
    const unsigned last=434;
    if(!base || !contains_motion_set(actor,&last,1))return;
    bind_field_dive(actor,motion,flags,blend,start,rate);
    bind_field_gait(actor,motion,flags,blend,start,rate);
    ls_bind_evade_gait(actor,motion,flags,blend,start,rate);
    if(is_action(actor,1,6) && *motion==28 && !(FIELD(uint8_t,actor,DRAWN)&1)){
        *motion=5000+private_motion_slot(actor,432);
        if(*blend>0)*flags|=0x81;
    }
}

static bool ls_drawn_clips_ready(Word actor,const unsigned *slots,const unsigned *frames,unsigned count)
{
    if(!contains_motion_set(actor,slots,count))return false;
    Word bank=FIELD(Word,FIELD(Word,actor,0xf18),0x64);
    for(unsigned i=0;i<count;++i){
        Word header=FIELD(Word,bank,8+4*slots[i]);
        if(FIELD(Word,header,8)!=frames[i])return false;
    }
    return true;
}

unsigned ml_ls_drawn_walk_ready(Word actor)
{
    static const unsigned slots[]={LS_DRAWN_RUN_FORWARD,LS_DRAWN_RUN_LEFT,LS_DRAWN_RUN_RIGHT,LS_DRAWN_RUN_STOP,LS_DRAWN_RUN_LOOP};
    static const unsigned frames[]={61,71,71,58,51};
    return ls_drawn_clips_ready(actor,slots,frames,sizeof(slots)/sizeof(*slots));
}

unsigned ml_ls_evade_gait_ready(Word actor)
{
    static const unsigned slots[]={RISE_EVADE_WALK_FORWARD_SLOT,RISE_EVADE_WALK_BACK_SLOT};
    static const unsigned frames[]={64,58};
    return ml_ls_drawn_walk_ready(actor)&&ls_drawn_clips_ready(actor,slots,frames,sizeof(slots)/sizeof(*slots));
}

unsigned ml_ls_drawn_evade_gait(Word actor)
{
    if(!has_drawn_walk(actor))return 0;
    if(drawn_walk.gait==DRAWN_EVADE_FORWARD)return RISE_EVADE_WALK_FORWARD_SLOT;
    if(drawn_walk.gait==DRAWN_EVADE_BACK)return RISE_EVADE_WALK_BACK_SLOT;
    return 0;
}

unsigned ml_ls_drawn_attacks_active(Word actor)
{
    static const unsigned slots[]={LS_DRAWN_RUN_ATTACK,LS_DRAWN_RUN_SPIRIT};
    static const unsigned frames[]={49,45};
    return has_drawn_walk(actor)&&drawn_walk.gait!=DRAWN_WALK_STOP&&
        ls_drawn_clips_ready(actor,slots,frames,sizeof(slots)/sizeof(*slots));
}

unsigned ml_ls_drawn_walk_stopping(Word actor)
{
    return has_drawn_walk(actor)&&drawn_walk.gait==DRAWN_WALK_STOP;
}

unsigned ml_ls_private_motion(Word actor,unsigned slot)
{
    return private_motion_slot(actor,slot);
}

Word ml_ls_common_walk(Word actor,Word b,Word c,Word d,Call native)
{
    original_movement=native;
    if(!base || !combat_active(actor))return native(actor,b,c,d);
    if((FIELD(uint8_t,actor,DRAWN)&1)&&!ml_ls_drawn_walk_ready(actor))return native(actor,b,c,d);
    return update_ground_movement(actor,b,c,d);
}

unsigned ml_ls_motion_source_slot(Word actor,unsigned raw_motion)
{
    unsigned slot=raw_motion-0x500u,source=slot;
    if(slot==0||slot==8||slot==10){
        source=extended_source[slot];
        if(!source||!contains_motion_set(actor,&source,1))return 0;
        Word bank=FIELD(Word,FIELD(Word,actor,0xf18),0x64);
        if(FIELD(Word,bank,8+4*slot)!=FIELD(Word,bank,8+4*source))return 0;
    }
    return source;
}

unsigned ml_ls_drawn_motion(Word actor,unsigned raw_motion)
{
    unsigned source=ml_ls_motion_source_slot(actor,raw_motion);
    return source==LS_DRAWN_RUN_LOOP||(source>=LS_DRAWN_RUN_FORWARD&&source<=LS_DRAWN_RUN_SPIRIT)||
        source==RISE_EVADE_WALK_FORWARD_SLOT||source==RISE_EVADE_WALK_BACK_SLOT;
}

unsigned ml_ls_sheathed_gait(Word actor,unsigned raw_motion)
{
    unsigned source=ml_ls_motion_source_slot(actor,raw_motion);
    return (source>=FIELD_RUN_START&&source<FIELD_DIRECTION_END)||
        (source>=FIELD_SLOPE_UP_SLOT&&source<=FIELD_ESCAPE_LOOP);
}

unsigned ml_ls_sheathe_run(Word actor)
{
    if(field_sprint_held()&&FIELD(float,actor,ROLL_STAMINA)>0)return FIELD_DASH_ACTION;
    return FIELD_RUN_ACTION;
}

unsigned ml_ls_roll_ready(Word actor)
{
    return !(FIELD(uint8_t,actor,DRAWN)&1) && !FIELD(uint8_t,actor,PHYSICS_MODE) &&
        ml_ls_motion_source_slot(actor,FIELD(uint16_t,actor,MAIN_MOTION))==432 &&
        combat_active(actor) && !weapon_commands_suppressed(actor) &&
        !scroll_menu_open() && !forge_graphics_isMenuOpen();
}

void ml_ls_roll_walk(Word actor)
{
    unsigned stick=FIELD(uint16_t,actor,STICK_MAGNITUDE);
    if(stick<FIELD_STICK_MIN)return;
    unsigned action=stick>=FIELD_STICK_RUN?ml_ls_sheathe_run(actor):FIELD_WALK_ACTION;
    request_action(actor,2,action);
}

unsigned ml_ls_finish_moving_sheathe(Word actor,unsigned action)
{
    if(!ls_native_sheathe_finish)return 0;
    /* f_4cdb38 uses this finish for action 1:3, including its reset of
     * the command table and the weapon-off state. */
    ls_native_sheathe_finish(actor,0,4,0,0);
    if(is_action(actor,1,0)&&action){
        float start=action==FIELD_DASH_ACTION?26.f:action==FIELD_RUN_ACTION?48.f:0.f;
        unsigned blend=action==FIELD_DASH_ACTION?20:action==FIELD_RUN_ACTION?16:10;
        enter_field_gait(actor,action,start,blend);
    }
    return !is_action(actor,1,3);
}

unsigned ml_ls_common_view(Word actor,struct LsTravelView *v)
{
    if(!dash_bound(actor)||wiredash.natural_land)return 0;
    v->phase=wiredash.phase==DASH_CAST || wiredash.phase==DASH_WIREFALL_CAST ? TRAVEL_CAST :
        wiredash.phase==DASH_PULL ? TRAVEL_PULL : wiredash.phase==DASH_HANG ? TRAVEL_HANG :
        wiredash.phase==DASH_LAND ? TRAVEL_LAND : TRAVEL_FALL;
    v->kind=wiredash.phase==DASH_WIREFALL_CAST || wiredash.phase==DASH_WIREFALL_FLIGHT ||
        wiredash.phase==DASH_WIREFALL_LOOP ? TRAVEL_RECOVER : (unsigned)wiredash.kind;
    v->air=v->kind==TRAVEL_RECOVER ? !wiredash.ground_wirefall : wiredash.airborne;
    v->wait=wiredash.wait_cast; v->age=wiredash.age; v->slot=current_blade_slot(actor);
    switch(v->slot){
#define TRAVEL_CLIP(name,donor,alias) case donor:v->slot=alias;break;
#include "rise_travel_slots.inc"
#undef TRAVEL_CLIP
    }
    for(unsigned i=0;i<3;++i)v->anchor[i]=wiredash.anchor[i];
    return 1;
}

unsigned ml_ls_common_air_edges(Word actor,unsigned pressed,unsigned held)
{
    if(!dash_airborne(actor))return 0;
    unsigned edges=pressed&(PAD_A|PAD_X|PAD_B|physical_weapon_button());
    ls_wire_edge_actor=actor;
    ls_wire_edges|=edges;
    ls_wire_held=held;
    return edges;
}

unsigned ml_ls_common_refund(float *remaining,const float *duration,unsigned count)
{
    return refund_redirection_bug(remaining,duration,count);
}
unsigned ml_ls_common_evade_contact(Word actor)
{
    return hunter_contact_can_evade(actor,FIELD(uint8_t,actor,0x3216));
}

unsigned ml_ls_common_field_request(Word actor,Word group,Word action,Word param,Call submit,Word *result)
{
    return base && !(FIELD(uint8_t,actor,DRAWN)&1) &&
        scoped_field_request(actor,group,action,param,submit,result);
}

void ml_ls_common_roll_request(Word actor,Word group,Word action)
{
    if(group==1 && roll_action(action) && combat_active(actor)){
        roll_pending_actor=actor;
        roll_pending_timer=-1.f;
    }
}

void ml_ls_common_roll_bound(Word actor,Word motion)
{
    if(roll_pending_actor!=actor)return;
    roll_pending_actor=0;
    if(FIELD(uint16_t,actor,ACTION_GROUP)!=1 || !roll_action(FIELD(uint16_t,actor,ACTION_NO)) ||
            motion<5000 || motion>=5256 || FIELD(uint16_t,actor,MAIN_MOTION)!=0x500+motion-5000)return;
    roll_slot=motion-5000; roll_actor=actor;
    if(roll_pending_timer>=0.f)FIELD(float,actor,ROLL_INVULNERABILITY)=roll_pending_timer;
}

void ml_ls_common_buffer_swap(Word actor)
{
    if(!wire_landing_active(actor))return;
    const struct WireLandMotion *motion=&wire_land_motions[wiredash.landing];
    if(FIELD(float,actor,MAIN_FRAME)>=(float)motion->wire-motion->swap_pre)wiredash.pending_swap=true;
}
