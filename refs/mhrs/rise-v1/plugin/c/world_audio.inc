/* Private native sound resources. The probe mailbox exists only in an explicit
 * audio development build; it does not infer or substitute source events. */
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
#if ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
#include "std_core_bank.inc"

/* MOT160 EPV expansion and SpacingShell loop. Scope the GU stop to this field. */
static void rise_field_audio_tick(void *actor)
{
    static void *request,*owner,*sound_manager;
    static unsigned serial,phase,channel;
    static _Alignas(16) float point[4];
    void *manager=*(void **)(main_base+0x1896f5c);
    typedef void (*Play)(void *,unsigned,void *,unsigned,void *,const float *,void *);
    Play play=(Play)(main_base+0x4ee980);
    unsigned live=actor && actor==world_harvest.actor && world_harvest.frames>0.f;
    if(owner && (!live || owner!=actor || serial!=world_harvest.cast_serial || manager!=sound_manager)){
        if(phase==2 && manager && manager==sound_manager){
            play(manager,channel,request,2,&owner,point,actor);
            log_event("rise_field_se_stop",(uptr)actor,serial,2,sample_sequence);
        }
        owner=0;
    }
    if(!live || !manager)return;
    if(!request)request=std_sound_request(STD_FIELD,
                                                 "sound/se/forge/rise_harvest/snd_field");
    if(!owner){
        owner=actor; serial=world_harvest.cast_serial; sound_manager=manager; phase=0;
        channel=byte(actor,0x111a)?13:12;
        for(unsigned i=0;i<3;++i)point[i]=world_harvest.center[i];
    }
    float age=5400.f-world_harvest.frames;
    unsigned cast=world.actor==(uptr)actor && world.source==W_HARVEST && u16(actor,MOTION)==0x510;
    if(phase<=1 && age>4.f && !cast){phase=3;return;}
    if(!request)return;
    if(phase==0 && cast && real(actor,FRAME)>=83.f){
        play(manager,channel,request,0,&owner,point,actor); phase=1;
        log_event("rise_field_se_open",(uptr)actor,serial,0,(unsigned)real(actor,FRAME));
    }
    if(phase==1 && cast && real(actor,FRAME)>=120.f){
        play(manager,channel,request,1,&owner,point,actor); phase=2;
        log_event("rise_field_se_loop",(uptr)actor,serial,1,(unsigned)age);
    }
}

#include "rise_longsword_audio.h"
#include "rise_scroll_audio.h"
static void *rise_ls_extra_request;
static void rise_contact_audio_ready(void)
{
    if(!rise_ls_extra_request)rise_ls_extra_request=std_sound_request(STD_EXTRA,"sound/se/forge/rise_ls_extra/snd_extra");
}
#ifdef RISE_SE_TEMPERED_START
static struct {
    void *actor;
    unsigned area, sample, contact_sample;
    float elapsed;
    unsigned pending_ui, pending_end;
} rise_swap_se;

static unsigned rise_extra_play_at_actor(void *a,unsigned request)
{
    rise_contact_audio_ready();
    void *sm=*(void **)(main_base+0x1896f5c);
    if(!sm||!rise_ls_extra_request)return 0;
    float point[4]={real(a,0x40),real(a,0x44)+80,real(a,0x48),0};
    ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
        (sm,byte(a,0x111a)?13:12,rise_ls_extra_request,request,a,point,a);
    return 1;
}

static void rise_extra_play(void *a,unsigned request,u32 event)
{
    if(rise_extra_play_at_actor(a,request))
        log_event("rise_skill_audio",(u32)(uptr)a,event,request,sample_sequence);
}

static void rise_swap_audio_begin(void *a)
{
    rise_swap_se.actor=a;
    rise_swap_se.area=byte(a,AREA);
    rise_swap_se.sample=sample_sequence;
    rise_swap_se.elapsed=0;
    rise_swap_se.pending_end=1;
    rise_swap_se.pending_ui=0;
    rise_extra_play(a,RISE_SE_SWAP_START,826545896u);
}

static void rise_swap_audio_contact(void *a)
{
    static unsigned last=RISE_SE_AIKI_WIRE_COUNT;
    unsigned count=RISE_SE_AIKI_WIRE_COUNT;
    unsigned choice=(sample_sequence^bind_generation)%(last<count?count-1:count);
    if(last<count&&choice>=last)++choice;
    last=choice;
    rise_extra_play(a,RISE_SE_AIKI_CONTACT,867282596u);
    rise_extra_play(a,RISE_SE_AIKI_WIRE+choice,1992402952u);
    rise_swap_se.contact_sample=sample_sequence;
    rise_swap_se.pending_ui=1;
}

static void rise_swap_audio_tick(void *a,const MLObservation *b)
{
    if(rise_swap_se.actor!=a)return;
    if(rise_swap_se.area!=byte(a,AREA)||(int16_t)u16(a,HP)<=0||
       world.move!=W_SCROLL_SWAP||u16(a,STATE)!=16||u16(a,ACTION)!=w_action(W_SCROLL_SWAP)){
        rise_swap_se.actor=0;
        return;
    }
    if(rise_swap_se.pending_ui&&sample_sequence!=rise_swap_se.contact_sample){
        rise_swap_se.pending_ui=0;
        rise_extra_play(a,RISE_SE_AIKI_UI,2458617415u);
    }
    if(rise_swap_se.pending_end&&rise_swap_se.sample!=sample_sequence){
        rise_swap_se.sample=sample_sequence;
        if(b->simulation_delta>0.f&&b->simulation_delta<30.f)
            rise_swap_se.elapsed+=b->simulation_delta;
        if(rise_swap_se.elapsed>=39.f){
            rise_swap_se.pending_end=0;
            rise_extra_play(a,RISE_SE_SWAP_END,1546253860u);
        }
    }
}

static void rise_weapon_branch_audio(void *a)
{
    static void *owner;
    static unsigned generation, area, played;
    if(owner!=a||generation!=bind_generation||area!=byte(a,AREA)){
        owner=a;generation=bind_generation;area=byte(a,AREA);played=0;
    }
    if(!world_bound||world.actor!=(uptr)a||u16(a,STATE)!=16||
       u16(a,ACTION)!=w_action(world.move)||u16(a,MOTION)!=0x500+world.slot)return;
    float frame=real(a,FRAME);
    unsigned accepted=world.counter_success||world_counter_seen;
    if(played)return;
#ifdef RISE_SE_IAI_ARC
    if(accepted&&world.move==W_SACRED&&world.source==W_SACRED_MANUAL&&frame>=world_sacred_glow_frame){
        played=1;
#ifdef RISE_SE_SACRED_GLOW
        rise_extra_play(a,RISE_SE_SACRED_GLOW,1668345424u);
#else
        rise_extra_play(a,RISE_SE_COUNTER_GLOW,1668345424u);
#endif
        return;
    }
#endif
    if(world.move==W_SACRED&&world.source==W_SACRED_FINAL&&frame>=51.f){
        played=1;
        rise_extra_play(a,RISE_SE_SACRED_FINAL,1959393212u);
    }else if(world.move==W_SILK&&world.source==W_SERENE_STRIKE&&frame>=29.f){
        /* The matched source cue trails Water Moon's F18 slash by eleven frames. */
        played=1;
        rise_extra_play(a,RISE_SE_SERENE_RETURN,3080150098u);
    }
}
#endif
static void rise_contact_audio(void *a,const float *point,unsigned kind,unsigned id)
{
    void *sm=*(void **)(main_base+0x1896f5c);
    if(!rise_ls_extra_request||!sm)return;
    /* Each Wwise random container has three equal weights and avoids its
     * immediately previous choice. The two event containers are independent. */
    static unsigned rng,last[2];
    if(!rng)rng=sample_sequence^id^0x9e3779b9u;
    rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
    unsigned shell=kind!=0;
    unsigned previous=last[shell],choice=1+rng%(previous?2:3);
    if(previous&&choice>=previous)++choice;
    last[shell]=choice;
    unsigned first=shell?5:1;
#ifdef RISE_SE_SAKURA_FOLLOW
    if(kind==W_SAKURA_FIRST_SHELL||kind==W_SAKURA_SECOND_SHELL)
        first=RISE_SE_SAKURA_FOLLOW;
#endif
    unsigned variant=first+choice;
    void (*play)(void *,u32,void *,u32,void *,const float *,void *)=(void *)(main_base+0x4ee980);
    unsigned bus=byte(a,0x111a)?13:12;
    play(sm,bus,rise_ls_extra_request,first,a,point,a);
    play(sm,bus,rise_ls_extra_request,variant,a,point,a);
    log_event("rise_contact_audio",id,shell?475960747u:177326726u,first,variant);
}
static void *world_rise_audio_request;
static struct {void *owner;u32 epoch,motion,bind,cursor,rng;} world_rise_audio;

/* Sunbreak raises the three one-shots when it spends each spirit level.
 * Tying them to the payment also covers levelling during a step or a hold. */
static void *world_sacred_sound_request;
static void world_sacred_charge_audio(void *a,unsigned level)
{
    if(level<1||level>3||!world_sacred_sound_request)return;
    void *sm=*(void **)(main_base+0x1896f5c);
    if(!sm)return;
    float point[4]={real(a,0x40),real(a,0x44)+80,real(a,0x48),0};
    ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
        (sm,byte(a,0x111a)?13:12,world_sacred_sound_request,level-1,a,point,a);
    log_event("world_sacred_charge_audio",(u32)(uptr)a,level,level-1,(u32)world.sacred_frame);
}
static void world_rise_audio_until(void *a,float frame)
{
#ifdef RISE_SE_TEMPERED_START
    if(world.actor==(uptr)a&&world_bound&&u16(a,MOTION)==0x500+world.slot&&
       (world.move==W_BIG||(world.move>=W_THRUST&&world.move<=W_LAND)))return;
    rise_weapon_branch_audio(a);
#endif
    if(!world_sacred_sound_request)
        world_sacred_sound_request=std_sound_request(STD_CHARGE,"sound/se/forge/rise_charge/snd_charge");
    if(!world_rise_audio_request){
        world_rise_audio_request=std_sound_request(STD_ATTACK,"sound/se/forge/rise_ls/snd_rise_ls");
        if(!world_rise_audio_request && !(std_core_failed&(1u<<STD_ATTACK)))return;
    }
    enum { STEP_CUE=WORLD_DRAW_DOUBLE_SLOT-WORLD_SACRED_FIRST_SLOT+1,
           SHEATHE_CUE=STEP_CUE+WORLD_SACRED_STEP_LAST_SLOT-WORLD_SACRED_STEP_FIRST_SLOT+1 };
    unsigned motion=u16(a,MOTION),slot=motion-0x500-WORLD_SACRED_FIRST_SLOT;
    unsigned raw=*(const uint16_t *)((uptr)a+MOTION);
    unsigned action=u16(a,ACTION);
    const RiseSoundCue *cues=rise_sound_cues;
    const unsigned short *offsets=rise_sound_offsets;
    unsigned ground_slot=raw-0x500u;
#ifdef RISE_SE_TEMPERED_START
    /* Private weapon clips above 255 are bound through recycled low slots.
     * Resolve the live bank entry before choosing its authored sound track. */
    ground_slot=ml_ls_motion_source_slot((u32)(uptr)a,raw);
#endif
    unsigned index=ground_slot<sizeof(rise_ground_sound_index)?rise_ground_sound_index[ground_slot]:0;
    if(index){
        slot=index-1;cues=rise_ground_sound_cues;offsets=rise_ground_sound_offsets;
    }else if(world_iai_put_away.actor==a&&motion==WORLD_RISE_SHEATHE_MOTION&&world_iai_put_away_active(a)){
        slot=SHEATHE_CUE;
    }else if(motion>=0x500+WORLD_SACRED_STEP_FIRST_SLOT&&motion<=0x500+WORLD_SACRED_STEP_LAST_SLOT&&
             u16(a,STATE)==16&&action==w_action(W_SACRED)){
        slot=STEP_CUE+motion-0x500-WORLD_SACRED_STEP_FIRST_SLOT;
    }else if(world.move==W_SACRED&&world.source>=W_SACRED_UPPER_FROM_RELEASE&&
             world.source<=W_SACRED_SPIRIT_TWO_FROM_AUTO&&motion==0x500+world.slot&&
             u16(a,STATE)==16&&action==w_action(W_SACRED)){
        slot=SHEATHE_CUE+1+world.source-W_SACRED_UPPER_FROM_RELEASE;
    }else if(world.move==W_SCROLL_SWAP&&world.source>=W_SWAP_DRAWN&&world.source<=W_SWAP_SPRINT&&
             motion==0x500+world.slot&&u16(a,STATE)==16&&action==w_action(W_SCROLL_SWAP)){
        slot=world.source-W_SWAP_DRAWN;
        cues=rise_scroll_sound_cues;
        offsets=rise_scroll_sound_offsets;
    }else if(world.move==W_SCROLL_SWAP&&w_swap_is_evade(world.source)&&
             motion==0x500+world.slot&&u16(a,STATE)==16&&action==w_action(W_SCROLL_SWAP)){
        slot=world.source-W_SWAP_EVADE_FORWARD;
        cues=rise_scroll_evade_sound_cues;
        offsets=rise_scroll_evade_sound_offsets;
    }else if(world.move==W_SCROLL_SWAP&&world.source>=W_SWAP_UPPER_START&&
             world.source<=W_SWAP_SPIRIT_START&&motion==0x500+world.slot&&
             u16(a,STATE)==16&&action==w_action(W_SCROLL_SWAP)){
        slot=world.source-W_SWAP_UPPER_START;
        cues=rise_scroll_follow_sound_cues;
        offsets=rise_scroll_follow_sound_offsets;
    }else if(u16(a,STATE)!=16||slot>=STEP_CUE||
       action!=(slot<WORLD_SACRED_SLOT_COUNT?w_action(W_SACRED):
                motion==0x500+WORLD_DRAW_DOUBLE_SLOT?w_action(W_DRAW_DOUBLE):WORLD_DIVIDING_ACTION)){
        world_rise_audio.owner=0;
        return;
    }
    void *sm=*(void **)(main_base+0x1896f5c);if(!sm)return;
    unsigned epoch=byte(a,AREA);
#ifdef RISE_SE_TEMPERED_START
    unsigned audio_bind=rise_audio_generation;
#else
    unsigned audio_bind=bind_generation;
#endif
    if(world_rise_audio.owner!=a||world_rise_audio.epoch!=epoch||
       world_rise_audio.motion!=motion||world_rise_audio.bind!=audio_bind){
        world_rise_audio.owner=a;world_rise_audio.epoch=epoch;world_rise_audio.motion=motion;
        world_rise_audio.bind=audio_bind;world_rise_audio.cursor=offsets[slot];
        if(index&&bind_actor==a&&rise_audio_native_motion==5000u+raw-0x500u){
            while(world_rise_audio.cursor<offsets[slot+1]&&
                  cues[world_rise_audio.cursor].frame<rise_audio_start)++world_rise_audio.cursor;
        }
    }
    unsigned end=offsets[slot+1];
    while(world_rise_audio.cursor<end){
        const RiseSoundCue *cue=cues+world_rise_audio.cursor;
        /* The travel Spirit route enters the already-drawn field clip.
         * Use the normal jump's unsheathe cue at its first key, never the
         * removed W18/W19 movement variants or an already-drawn jump. */
        static const RiseSoundCue air_draw={1.f,2,1,2673006335u};
        if(index&&cue->first==18&&action==42&&rise_air_spirit_field_motion(raw)&&
           rise_travel_attack_owned(a))cue=&air_draw;
        if(!(frame>=cue->frame))break;
        ++world_rise_audio.cursor;
        unsigned r=world_rise_audio.rng;
        if(!r)r=sample_sequence^0x9e3779b9u;
        r^=r<<13;r^=r>>17;r^=r<<5;
        world_rise_audio.rng=r;
        void *bank=world_rise_audio_request;
        static unsigned last_prop_request[3];
        unsigned prop=cue->event==210270112u ? 1 : cue->event==230348079u ? 2 :
                      cue->event==3777612407u ? 3 : 0;
        if(cue->event==2213442339u || prop
#ifdef RISE_SE_TEMPERED_START
           || cue->event==3230830443u || cue->event==1581932623u
#endif
        ){
            rise_contact_audio_ready();
            bank=rise_ls_extra_request;
        }
        /* Don't let a missing EXTRA cue pin the cursor ahead of working
           ATTACK cues. Retry a pending request only near its own key. */
        if(!bank){
            if((std_core_failed&(1u<<STD_EXTRA)) || frame>=cue->frame+2.f ||
               !world_rise_audio_request)continue;
            --world_rise_audio.cursor;
            break;
        }
        unsigned request=cue->first+r%cue->count;
        if(prop){
            unsigned *last=&last_prop_request[prop-1];
            if(*last>=cue->first && *last<cue->first+cue->count){
                request=cue->first+r%(cue->count-1);
                if(request>=*last)++request;
            }
            *last=request;
        }
        /* Keep WEL swings on Spirit branches. The debit owns its one EPV cue. */
        if(rise_ls_extra_request&&u16(a,STATE)==16 &&
           (motion==0x568||motion==0x56a||motion==0x56c||motion==0x57f||motion==0x529||
            motion==0x582||motion==0x583||motion==WORLD_RECKONING_MOTION||
            (raw>=0x560&&raw<=0x562)||motion==0x599||motion==0x59b||motion==0x59d||
            action==20||action==21||action==WORLD_DIVIDING_ACTION||
            (action==254&&(world.source==W_DIVIDING_LINK_STILL||world.source==W_DIVIDING_LINK_STEP||
                           world.source==W_SPIRIT_UPPER_DIVIDING||world.source==W_SPIRIT_UPPER_DIVIDING_STEP))||
            w_rise_air_landing(action,motion)) &&
           (bank!=world_rise_audio_request||!((request>=10&&request<=13)||
            request==23||request==27||request==28)))continue;
        unsigned playback_request=request;
        if(world.source==W_HARVEST && world.move==W_SILK && motion==0x510 && prop){
            /* Harvest-specific aliases retain the shared silk sounds on other moves. */
            if(request>=9 && request<=13)playback_request=40+request-9;
            else if(request>=37 && request<=39)playback_request=45+request-37;
        }
#ifdef RISE_COMPACT_WEAPON_AUDIO
        if(bank==world_rise_audio_request){
            if(request>=sizeof(rise_weapon_request_map)||rise_weapon_request_map[request]<0)continue;
            playback_request=(unsigned)rise_weapon_request_map[request];
        }
#endif
        float point[4]={real(a,0x40),real(a,0x44)+80,real(a,0x48),0};
        ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
            (sm,byte(a,0x111a)?13:12,bank,playback_request,a,point,a);
        log_event("world_rise_audio",(u32)(uptr)a,cue->event,request,(motion<<16)|(unsigned)frame);
    }
}
static void world_rise_audio_tick(void *a)
{
    world_rise_audio_until(a,real(a,FRAME));
}

/* Contact can replace the airborne track before its first swing. Finish
 * only through that key on the outgoing cursor, never on interruption. */
static void rise_travel_swing_contact(void *a)
{
    if(!rise_travel_attack_owned(a))return;
    unsigned raw=*(const uint16_t *)((uptr)a+MOTION);
    float swing=raw==0x500+LS_FIELD_JUMP?6.f:
        raw==0x500+LS_FIELD_SPIRIT_LOW?9.f:raw==0x500+LS_FIELD_SPIRIT_MID?7.f:
        raw==0x500+LS_FIELD_SPIRIT_RED?6.f:0.f;
    if(swing>0.f)world_rise_audio_until(a,swing);
}
#endif
#include "mix_audio.inc"
#endif
