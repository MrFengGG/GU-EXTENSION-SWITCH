#include "moveset.h"
#include "world_style_save.h"
#include "world_style_menu.h"
/* Keep legacy travel banks off. Native voice keys use the equipped hunter. */
enum { RISE_LS_COMMON_AUDIO = 0 };
#if ML_WORLD_COMBAT
#include "world_core.h"
#endif
typedef uint32_t u32;
typedef uintptr_t uptr;
typedef u32 (*NativeCall)(void *,u32,u32,u32);
typedef uptr (__attribute__((pcs("aapcs-vfp"))) *NativeLayer)(void *,u32,u32,u32,float,float,float);
typedef struct {void *address;u32 length;const void *bytes,*original;unsigned char enabled,pad[3];} PublicPatch;
typedef struct {void *target,*detour,*original,*context;void **cell;unsigned char has_context;} PublicHook;
_Static_assert(sizeof(PublicPatch)==20,"Forge ARM32 Patch ABI");
_Static_assert(sizeof(PublicHook)==24,"Forge ARM32 Hook ABI");
extern PublicPatch forge_patch_create(void *,const void *,u32,u32);
extern void forge_patch_enable(PublicPatch *);
extern void forge_patch_disable(PublicPatch *);
extern void forge_patch_destroy(PublicPatch *);
extern PublicHook forge_hook_create(void *,void *,void **);

enum {VT=0x174cf64,STATE=0x2506,ACTION=0x250a,HEADING=0xfec,TARGET=0x14a0,
      FRAME=0x500,MOTION=0x4b4,AREA=0x1054,HP=0x13d6,DRAWN=0x2749,AIR=0x2514};
static uptr main_base;
static NativeCall original_weapon,original_common1,original_common2,original_request,virtual_request;
static NativeLayer original_layer;
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
static PublicPatch patches[12];
#elif ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
static PublicPatch patches[6];
#else
static PublicPatch patches[4];
#endif
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
static NativeCall original_equipment;
#endif
static u32 patch_count,installed,submitting,update_depth,held,sample_sequence,pad_valid;
static u32 bind_generation;static void *bind_actor;
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
static unsigned rise_audio_native_motion;
static unsigned rise_audio_generation;
static float rise_audio_start;
#endif
static MLState controller;
static u32 logs,seen_actor;
static u32 seen_native=0xffffffffu,seen_motion=0xffffffffu;
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
#include "rise_ls_field_motion.inc"
#endif
static uint16_t u16(const void *p,u32 off)
{
    uint16_t value=*(const uint16_t *)((uptr)p+off);
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    if(off==MOTION && ((value>=0x552 && value<=0x564)||value==0x51c||value==0x51d) && *(const u32 *)p==main_base+VT)return ls_field_native(value);
    if(off==MOTION && value>=0x520 && value<=0x52e && *(const u32 *)p==main_base+VT){
        switch(value){
#define RISE_GROUND(source, native, slot) case 0x500+slot: return 0x500+native;
#include "rise_ground_slots.inc"
#undef RISE_GROUND
        case 0x52e: return 0x5ba;
        }
    }
#endif
    return value;
}
static u32 word(const void *p,u32 off){return *(const u32 *)((uptr)p+off);}
static float real(const void *p,u32 off){return *(const float *)((uptr)p+off);}
static void put(void *p,u32 off,u32 v){*(u32 *)((uptr)p+off)=v;}
static unsigned byte(const void *p,u32 off){return *(const unsigned char *)((uptr)p+off);}

static unsigned world_resource_path(const char *a,const char *b)
{
    for(unsigned i=0;i<64;++i){char c=a[i]=='\\'?'/':a[i];if(c!=b[i])return 0;if(!c)return 1;}
    return 0;
}
static void log_event(const char *name,u32 a,u32 x,u32 y,u32 z)
{
    if(logs>=1024)return;
    ++logs;
    char b[160];u32 n=0;const char *prefix="ML_REBUILD: ",*hex="0123456789ABCDEF";
    for(u32 i=0;prefix[i];++i)b[n++]=prefix[i];
    for(u32 i=0;name[i]&&n<100;++i)b[n++]=name[i];
    u32 values[]={a,x,y,z};
    for(u32 j=0;j<4;++j){b[n++]=' ';for(int bit=28;bit>=0;bit-=4)b[n++]=hex[(values[j]>>bit)&15];}
    b[n++]='\n';
    register const char *r0 __asm__("r0")=b;register u32 r1 __asm__("r1")=n;
    __asm__ volatile("svc #0x27":"+r"(r0),"+r"(r1)::"memory","cc");
}
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
#include "world_settings.h"
extern unsigned ml_ls_drawn_walk_ready(u32);
extern unsigned ml_ls_evade_gait_ready(u32);
extern unsigned ml_ls_drawn_evade_gait(u32);
extern unsigned ml_ls_motion_source_slot(u32,unsigned);
extern unsigned ml_ls_evade_step_pose(u32,unsigned,float,float,unsigned);
extern unsigned ml_ls_iai_idle_pose(u32,unsigned,float,float,float);
extern void ml_ls_iai_idle_commit(u32);
extern void ml_ls_evade_step_turn(u32,unsigned,float);
extern void ml_ls_evade_departure_pose(u32,unsigned);
extern unsigned ml_ls_evade_ledge_heading(u32,unsigned *);
extern unsigned ml_ls_sheathe_run(u32);
extern unsigned ml_ls_finish_moving_sheathe(u32,unsigned);
extern void ml_ls_queue_evade_gait(u32,unsigned,float,float);
extern unsigned ml_ls_drawn_motion(u32,unsigned);
extern unsigned ml_ls_sheathed_gait(u32,unsigned);
extern unsigned ml_ls_drawn_attacks_active(u32);
extern unsigned ml_ls_drawn_walk_stopping(u32);
extern unsigned ml_ls_private_motion(u32,unsigned);
static unsigned rise_ls_control_mode, rise_ls_blocked_faces;
static unsigned rise_ls_split_sheathe(unsigned buttons,const void *slot);
static NativeCall original_hunter_input, original_sword_input;
enum { LS_JOY_DASH_R=0x40, LS_JOY_DASH_ZR=0x800, LS_JOY_WEAPON=0x8000,
       LS_JOY_Y=0x10, LS_PAD_R=0x200, LS_PAD_ZR=0x800, LS_PAD_VIRTUAL_WEAPON=1u<<31 };

static unsigned rise_ls_dash_mask(void)
{
    const uptr options=word((void *)main_base,0x1897f78);
    return options&&byte((const void *)options,0x446e)?LS_JOY_DASH_ZR:LS_JOY_DASH_R;
}

unsigned ml_ls_split_option(void)
{
    return world_split_dash_weapon(ml_world_setting_changes());
}

static unsigned rise_ls_physical_dash(void)
{
    return !ml_ls_split_option()&&rise_ls_dash_mask()==LS_JOY_DASH_ZR?LS_PAD_ZR:LS_PAD_R;
}

static unsigned rise_ls_physical_weapon(void)
{
    return ml_ls_split_option()?LS_PAD_ZR:rise_ls_physical_dash();
}

static const void *rise_ls_pad_slot(void)
{
    const uptr pad=word((void *)main_base,0x2126888);
    const unsigned slot=pad?word((void *)pad,0x6b60):9;
    return slot<9?(const void *)(pad+slot*0xb50):0;
}

unsigned ml_ls_item_dash_held(void)
{
    const void *slot=rise_ls_pad_slot();
    return slot&&(word(slot,0x1d0)&rise_ls_physical_dash());
}

unsigned ml_ls_item_weapon_sample(unsigned pressed)
{
    const void *slot=rise_ls_pad_slot();
    return slot&&(word(slot,pressed?0x1e0:0x1d0)&rise_ls_physical_weapon());
}
#endif

static void ml_pad_read(void)
{
    if(!installed)return;
    held=0;pad_valid=0;
    uptr pad=*(uptr *)(main_base+0x2126888);if(!pad||(pad&3))return;
    int index=*(int *)(pad+0x6b60);if(index<0||index>8)return;
    u32 raw=*(u32 *)(pad+(u32)index*0xb50+0x1d0);
    unsigned weapon=raw&0x200u;
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    if(rise_ls_control_mode){
        /* The Rise command tables sample sPad independently of cJoyData. */
        if(rise_ls_control_mode==1 && (raw&LS_PAD_R) &&
           rise_ls_split_sheathe(raw,(const void *)(pad+(u32)index*0xb50)))
            raw|=0x8000;
        raw &= ~rise_ls_blocked_faces;
        weapon=!(rise_ls_blocked_faces&LS_PAD_VIRTUAL_WEAPON)&&ml_ls_item_weapon_sample(0);
        if(weapon||rise_ls_physical_weapon()==LS_PAD_ZR)raw&=~LS_PAD_ZR;
    }
#endif
    held=((raw&0x1000)?ML_X:0)|((raw&0x2000)?ML_A:0)|(weapon?ML_R:0)|
         ((raw&0x4000)?ML_B:0)|((raw&0x8000)?ML_Y:0)|((raw&0x800)?ML_ZR:0);
    pad_valid=1;
}
static unsigned local_guild(void *a)
{
    if(!a||word(a,0)!=main_base+VT||!(word(a,0x13cc)&1))return 0;
    if(!world_style_selected())return 0;
    return ((int (*)(void *))(main_base+0x268818))(a)==0;
}
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
extern void ml_scroll_hint(u32);
enum { SCROLL_FROM_DIRECTION, SCROLL_FROM_IDLE, SCROLL_FROM_SACRED, SCROLL_FROM_ATTACK };
enum { SCROLL_PAD_L=0x100, SCROLL_PAD_X=0x1000, SCROLL_PAD_A=0x2000,
       SCROLL_PAD_FACE=SCROLL_PAD_X|SCROLL_PAD_A,
       SCROLL_PAD_B=0x4000, SCROLL_PAD_Y=0x8000, SCROLL_PAD_MENU=0x9 }; /* Plus, Minus */
typedef struct {
    unsigned face,from,epoch,bind,motion;
    float elapsed;
} ScrollChordWait;
static struct {
    void *actor,*pad_slot;
    unsigned blue,pending,owned,previous,chord_owned,chord_mask,request_from;
    unsigned replay_face,replay_l;
    ScrollChordWait chord;
    unsigned request_epoch,request_motion,request_bind,request_action;
    float request_frame;
} world_scroll;
static unsigned world_scroll_chord_window(void *a);
static struct {void *actor;unsigned slot;} world_dividing;
static struct {void *actor;unsigned area,from,slot,source,preserve_heading,heading,prepaid_gauge;float start,blend;} world_silk_native;
static struct {void *actor;unsigned area,bind,source;} world_thrust_route;
typedef void (__attribute__((pcs("aapcs-vfp"))) *NativeAdvance)(void *,float,float);
static NativeAdvance original_advance;

static void __attribute__((pcs("aapcs-vfp"))) world_dividing_advance(void *a,float speed,float time)
{
    unsigned motion=u16(a,MOTION);
    /* 139dcd4 adds a separate 10.4 / 1.6 unit dash to the original attack.
     * The imported clips supply the entire root path, including zero travel. */
    if(w_imported_dividing_motion(motion)&&
       u16(a,STATE)==16&&u16(a,ACTION)==WORLD_DIVIDING_ACTION&&local_guild(a))return;
    original_advance(a,speed,time);
}

static void *world_scroll_quest_actor(void)
{
    uptr quest=*(uptr *)(main_base+0x1885b58);
    uptr basic=*(uptr *)(main_base+0x188ca48);
    if(!quest||!basic)return 0;
    unsigned index=word((void *)basic,0x30);
    if(index>=4)return 0;
    return (void *)(uptr)word((void *)quest,0x1c+4*index);
}

static void *world_scroll_actor(void)
{
    void *a=world_scroll_quest_actor();
    return local_guild(a)?a:0;
}

#include "world_art_books.inc"

unsigned ml_ls_item_control(void) { return rise_ls_control_mode; }
unsigned ml_ls_item_active(uptr actor)
{
    return actor && (void *)actor == world_scroll_actor() && (int16_t)u16((void *)actor, HP) > 0;
}
static unsigned world_wire_hud(void);
extern void ml_ls_items_tick(uptr base,void *actor,unsigned blue,unsigned wire);
static unsigned world_scroll_menu_open(void)
{
    /* sGUI's quest start-menu group occupies slot 3. Native close leaves
     * its state at -1, including when it was displaying a submenu. */
    uptr manager_ref=word((void *)main_base,0x1838bd8);
    uptr manager=manager_ref?word((void *)manager_ref,0):0;
    void *menu=manager?(void *)(uptr)word((void *)manager,0x154):0;
    return menu&&word(menu,0)==main_base+0x177aeb8&&word(menu,0x48)!=0xffffffffu;
}

#include "rise_ls_split_input.inc"

static void world_scroll_request(void *a,unsigned target,unsigned from)
{
    world_scroll.pending=target==world_scroll.blue+1?0:target;
    world_scroll.request_from=from;
    world_scroll.request_epoch=byte(a,AREA);
    world_scroll.request_motion=u16(a,MOTION);
    world_scroll.request_bind=bind_generation;
    world_scroll.request_action=u16(a,ACTION);
    world_scroll.request_frame=real(a,FRAME);
}

static void world_scroll_filter_buttons(void *map,unsigned mask)
{
    for(unsigned offset=4;offset<=0x10;offset+=4)
        put(map,offset,word(map,offset)&~mask);
}

static void world_scroll_restore_press(void *map,unsigned face,unsigned modifier)
{
    world_scroll_filter_buttons(map,face|modifier);
    put(map,4,word(map,4)|face|modifier);
    put(map,8,word(map,8)|modifier);
    put(map,0xc,word(map,0xc)|face);
}

static void world_scroll_item_buttons(void *map)
{
    /* The item selector uses the unremapped copy and its own repeat word. */
    unsigned mask=world_scroll.chord_mask,face=world_scroll.replay_face,l=world_scroll.replay_l;
    if(mask)world_scroll_filter_buttons(map,mask);
    if(face)world_scroll_restore_press(map,face,l);
    if(mask||face)put(map,0x44,word(map,0x44)&~(mask|face|l));
}

static void world_scroll_consume_faces(void *map,void *slot,unsigned mask)
{
    /* Cover direct sPad readers and the remapped gameplay buttons. */
    for(unsigned offset=0x1d0;offset<=0x1f8;offset+=8)
        put(slot,offset,word(slot,offset)&~(mask&~LS_PAD_VIRTUAL_WEAPON));
    unsigned mapped=0;
    if(mask&SCROLL_PAD_X){mapped|=0x20;held&=~ML_X;}
    if(mask&SCROLL_PAD_A){mapped|=0x100;held&=~ML_A;}
    if(mask&SCROLL_PAD_B){mapped|=0x80;held&=~ML_B;}
    if(mask&0x800u)mapped|=LS_JOY_DASH_ZR;
    if(mask&LS_PAD_VIRTUAL_WEAPON)mapped|=LS_JOY_WEAPON|rise_ls_dash_mask();
    if(mask&(LS_PAD_VIRTUAL_WEAPON|rise_ls_physical_weapon()))held&=~ML_R;
    world_scroll_filter_buttons(map,mapped);
}

static void world_scroll_replay_press(void *map,void *slot,unsigned face,unsigned modifier)
{
    /* A short solo tap may already be physically up. Give all consumers
     * one normal press, preserving the original L modifier on that sample. */
    const unsigned keys=face|modifier;
    put(slot,0x1d0,word(slot,0x1d0)|keys);
    put(slot,0x1d8,(word(slot,0x1d8)&~face)|modifier);
    put(slot,0x1e0,(word(slot,0x1e0)&~modifier)|face);
    put(slot,0x1e8,word(slot,0x1e8)&~keys);
    put(slot,0x1f0,(word(slot,0x1f0)&~modifier)|face);
    put(slot,0x1f8,(word(slot,0x1f8)&~modifier)|face);
    held|=face==SCROLL_PAD_X?ML_X:ML_A;
    world_scroll_restore_press(map,face==SCROLL_PAD_X?0x20:0x100,modifier?0x400:0);
}

static void world_scroll_accept_chord(void *a,unsigned from)
{
    if(from==SCROLL_FROM_IDLE){
        unsigned raw=u16(a,MOTION);
        log_event("rise_pre_swap_gait",(u16(a,STATE)<<16)|u16(a,ACTION),
            (byte(a,0x2505)<<24)|(byte(a,5)<<16)|u16(a,0x1410),
            (raw<<16)|(raw>=0x500?ml_ls_motion_source_slot((u32)(uptr)a,raw):0),
            word(a,0x2798));
    }
    world_scroll_request(a,2-world_scroll.blue,from);
    world_scroll.chord_owned=SCROLL_PAD_FACE;
    log_event("world_scroll_chord",(u32)(uptr)a,world_scroll.pending,from,
              (u32)(world_scroll.request_frame*1000));
}

static unsigned world_scroll_pair_faces(void *a,unsigned raw,unsigned context,unsigned live)
{
    ScrollChordWait *wait=&world_scroll.chord;
    const unsigned faces=raw&SCROLL_PAD_FACE,fresh=faces&~world_scroll.previous;
    if(wait->face){
        const unsigned first=wait->face;
        const unsigned same_owner=live&&wait->epoch==byte(a,AREA);
        const unsigned same_clip=context==SCROLL_FROM_IDLE||(same_owner&&
            wait->bind==bind_generation&&wait->motion==u16(a,MOTION));
        const unsigned can_pair=same_owner&&context==wait->from&&same_clip;
        float delta=same_owner?real(a,0x1c):1;
        wait->elapsed+=delta>0&&delta<60?delta:1;
        /* Reuse this moveset's four-frame chord grace. The Rise action
         * window is checked independently at both presses. */
        const float limit=WORLD_CHORD_GRACE+.01f;
        if(can_pair&&wait->elapsed<=limit&&faces==SCROLL_PAD_FACE&&(fresh&~first)){
            world_scroll_accept_chord(a,context);
            log_event("world_scroll_chord_gap",(u32)(uptr)a,first,
                      (u32)(wait->elapsed*1000),context);
            wait->face=0;
            return 0;
        }
        if(can_pair&&(faces&first)&&wait->elapsed<WORLD_CHORD_GRACE-.01f&&!(raw&SCROLL_PAD_B))return 0;
        wait->face=0;
        /* Never inject an old press across a menu/area change, or make an
         * isolated B into a face chord when the pending key is already up. */
        if(!same_owner){
            world_scroll.chord_owned|=first&faces;
            return 0;
        }
        return (faces&first)||!(raw&SCROLL_PAD_B)?first:0;
    }
    if(!context||!fresh)return 0;
    if(fresh==SCROLL_PAD_FACE){
        world_scroll_accept_chord(a,context);
    }else if(fresh==faces&&!(raw&SCROLL_PAD_B)){
        *wait=(ScrollChordWait){.face=fresh,.from=context,.epoch=byte(a,AREA),
            .bind=bind_generation,.motion=u16(a,MOTION)};
    }
    return 0;
}

#include "rise_ls_chords.inc"

static void world_scroll_poll(void *map,void *slot)
{
    unsigned raw=word(slot,0x1d0);
    if(slot!=world_scroll.pad_slot){
        world_scroll.pad_slot=slot;
        world_scroll.chord_owned=0;
        world_scroll.chord.face=0;
        world_scroll.previous=raw;
    }
    void *a=world_scroll_actor();
    if(a!=world_scroll.actor){
        world_scroll.actor=a;
        world_scroll.blue=world_scroll.pending=world_scroll.owned=0;
        world_scroll.chord_owned|=world_scroll.chord.face&raw;
        world_scroll.chord.face=0;
        world_scroll.previous=raw;
        ml_scroll_hint(0);
    }
    rise_art_update_owner(a);
    if(rise_ls_wire_chords(a,map,slot,raw))return;
    unsigned faces=world_scroll.chord_owned;
    world_scroll.chord_owned&=raw;
    const unsigned left=0x80,right=0x20;
    unsigned dir=raw&(left|right);
    world_scroll.owned&=dir;
    const unsigned listening=(raw&SCROLL_PAD_L)||world_scroll.chord.face;
    const unsigned live=listening&&a&&(int16_t)u16(a,HP)>0&&!world_scroll_menu_open();
    if(live&&(raw&SCROLL_PAD_L)&&(dir==left||dir==right)&&!(world_scroll.previous&dir)){
        unsigned from=world_scroll_chord_window(a);
        world_scroll_request(a,dir==right?2:1,from);
        world_scroll.owned|=dir;
    }
    const unsigned gameplay=live&&!(raw&SCROLL_PAD_MENU);
    unsigned context=0;
    if(gameplay&&(raw&SCROLL_PAD_L)&&!dir&&!(raw&SCROLL_PAD_Y)&&
       (world_scroll.chord.face||(raw&~world_scroll.previous&SCROLL_PAD_FACE)))
        context=world_scroll_chord_window(a);
    unsigned replay=world_scroll_pair_faces(a,raw,context,gameplay);
    unsigned modifier=replay&&(raw&SCROLL_PAD_L)==0?SCROLL_PAD_L:0;
    faces|=world_scroll.chord_owned|world_scroll.chord.face;
    world_scroll.previous=raw;
    world_scroll.chord_mask=faces;
    world_scroll.replay_face=replay;
    world_scroll.replay_l=modifier;
    if(faces)world_scroll_consume_faces(map,slot,faces);
    if(replay)world_scroll_replay_press(map,slot,replay,modifier);
    if(faces||replay)world_scroll_item_buttons((void *)((uptr)map+0x58));

    /* Suppress the captured direction in gameplay until release so it
     * cannot trigger a Hunter Art. The UI keeps its native directions. */
    unsigned mask=((world_scroll.owned&left)?4u:0)|((world_scroll.owned&right)?8u:0);
    static const unsigned fields[]={4,8,0xc,0x10,0x2c,0x30,0x34,0x38};
    if(mask)for(unsigned i=0;i<sizeof(fields)/sizeof(*fields);++i)
        put(map,fields[i],word(map,fields[i])&~mask);
}

/* The native queue carries its owner key separately from the position actor.
 * Give scroll voices a private key so only these instances receive the boost. */
static unsigned char world_scroll_voice_owner;
static void (*original_scroll_voice_mix)(void *);
static void set_real(void *,u32,float);

/* Keep the nominal Valor send. Trim only windows with a large peak in the
 * current hunter voice's native DSP wave, ahead of the next mixer update. */
enum { VALOR_DSP_BLOCK=16, VALOR_DSP_SAMPLES=14*VALOR_DSP_BLOCK, VALOR_PEAK_HISTORY=16 };
typedef struct {
    const void *wave;
    u32 serial,next;
    int h1,h2;
    unsigned short peaks[VALOR_PEAK_HISTORY];
    float applied;
} ValorVoicePeak;
static ValorVoicePeak world_valor_peaks[128];
static void (*original_scroll_voice_update)(void *);

static unsigned world_valor_voice(const void *voice)
{
    return word(voice,20)==(u32)(uptr)&world_scroll_voice_owner&&word(voice,16)==20;
}

static float world_valor_peak_gain(void *voice,void *manager,ValorVoicePeak *cache)
{
    const void *wave=(const void *)(uptr)word(voice,0xa4c);
    if(!wave||word(wave,0)!=main_base+0x17944a0||word(wave,0x68)!=1||word(wave,0x70)!=0)
        return 1;
    const unsigned rate=word(wave,0x74),samples=word(wave,0x84),size=word(wave,0x90);
    const unsigned char *dsp=(const unsigned char *)(uptr)word(wave,0xa4);
    if(!dsp||rate<16000||rate>48000||!samples||samples>rate*3||
       size<((samples+13)/14)*8||word(wave,0xa8)<0x80+size)return 1;

    const u32 serial=word(voice,52);
    if(cache->serial!=serial||cache->wave!=wave){
        *cache=(ValorVoicePeak){.wave=wave,.serial=serial,.h1=(int16_t)u16(dsp,0x42),
            .h2=(int16_t)u16(dsp,0x44),.applied=1};
    }
    const int elapsed=(int)(word(manager,0x31f9c)-word(voice,0xd4)-word(voice,0xdc));
    const float pitch=real(voice,176);
    if(elapsed<0||elapsed>3000||!(pitch>.5f&&pitch<2.f))return 1;
    const float samples_per_ms=rate*.001f*pitch;
    const unsigned begin=(unsigned)((elapsed>4?elapsed-4:0)*samples_per_ms);
    if(begin>=samples)return 1;
    unsigned end=(unsigned)((elapsed+14)*samples_per_ms);
    if(end>=samples)end=samples-1;
    const unsigned first=begin/VALOR_DSP_SAMPLES,last=end/VALOR_DSP_SAMPLES;
    const int16_t *coefficients=(const int16_t *)dsp;
    while(cache->next<=last){
        const unsigned block=cache->next++;
        unsigned peak=0;
        for(unsigned n=0;n<VALOR_DSP_BLOCK;++n){
            const unsigned frame=block*VALOR_DSP_BLOCK+n;
            if(frame*14>=samples)break;
            const unsigned char *data=dsp+0x80+frame*8;
            const unsigned predictor=data[0]>>4;
            if(predictor>=8)return 1;
            const int step=1<<(data[0]&15);
            for(unsigned j=0;j<14&&frame*14+j<samples;++j){
                int nibble=(data[1+j/2]>>(j&1?0:4))&15;
                if(nibble>=8)nibble-=16;
                int sample=(nibble*step*2048+1024+
                    coefficients[2*predictor]*cache->h1+coefficients[2*predictor+1]*cache->h2)>>11;
                if(sample>32767)sample=32767;
                if(sample< -32768)sample= -32768;
                cache->h2=cache->h1; cache->h1=sample;
                const unsigned level=(unsigned)(sample<0?-sample:sample);
                if(level>peak)peak=level;
            }
        }
        cache->peaks[block%VALOR_PEAK_HISTORY]=(unsigned short)peak;
    }
    unsigned peak=0;
    for(unsigned block=first;block<=last;++block){
        const unsigned level=cache->peaks[block%VALOR_PEAK_HISTORY];
        if(level>peak)peak=level;
    }
    const float ceiling=19500.f;
    return peak>ceiling?ceiling/peak:1.f;
}

static ValorVoicePeak *world_valor_peak_slot(void *voice,void *manager)
{
    const uptr first=(uptr)manager+64,at=(uptr)voice;
    if(!manager||at<first||(at-first)%2784!=0||(at-first)/2784>=128)return 0;
    return world_valor_peaks+(at-first)/2784;
}

#include "std_mix.inc"
static void world_scroll_voice_mix(void *voice)
{
    const unsigned request=word(voice,16);
    if(word(voice,20)!=(u32)(uptr)&world_scroll_voice_owner||(request!=3&&request!=20)){
        original_scroll_voice_mix(voice);
        return;
    }
    const float gain=request==20?4.46683592f:3.54813389f; /* +13 / +11 dB */
    const float dry=real(voice,120),aux=real(voice,140);
    set_real(voice,120,dry*gain);
    set_real(voice,140,aux*gain);
    const unsigned recalc=byte(voice,0xf5);
    original_scroll_voice_mix(voice);
    set_real(voice,120,dry);
    set_real(voice,140,aux);
    if(request!=20||!recalc)return;
    void *manager=*(void **)(main_base+0x2126d8c);
    ValorVoicePeak *cache=world_valor_peak_slot(voice,manager);
    if(!cache)return;
    const float gain_limit=world_valor_peak_gain(voice,manager,cache);
    cache->applied=gain_limit;
    if(gain_limit<1)
        for(unsigned i=0;i<8;++i)set_real(voice,436+4*i,real(voice,436+4*i)*gain_limit);
}

static void world_scroll_voice_update(void *voice)
{
    if(world_valor_voice(voice)&&word(voice,4)==1&&(byte(voice,0xe0)&1)){
        void *manager=*(void **)(main_base+0x2126d8c);
        ValorVoicePeak *cache=world_valor_peak_slot(voice,manager);
        void *backend=(void *)(uptr)word(voice,0xa50);
        if(cache&&backend&&word(backend,0)==main_base+0x1796474&&word(backend,4)==(u32)(uptr)voice){
            const float gain_limit=world_valor_peak_gain(voice,manager,cache);
            if(gain_limit!=cache->applied){
                *(unsigned char *)((uptr)voice+0xf5)=1;
                world_scroll_voice_mix(voice);
                ((void (*)(void *))(main_base+0xc0217c))(backend);
            }
        }
    }
    original_scroll_voice_update(voice);
}

static void world_scroll_voice_install(void)
{
    if(word((void *)main_base,0xbe260c)!=0xe92d4010u||
       word((void *)main_base,0xbe2610)!=0xed2d8b10u)return;
    forge_hook_create((void *)(main_base+0xbe260c),(void *)world_scroll_voice_mix,
                      (void **)&original_scroll_voice_mix);
    if(!original_scroll_voice_mix||word((void *)main_base,0xbe6450)!=0xe92d4830u||
       word((void *)main_base,0xbe6454)!=0xe1a04000u)return;
    forge_hook_create((void *)(main_base+0xbe6450),(void *)world_scroll_voice_update,
                      (void **)&original_scroll_voice_update);
}

/* Use the equipped hunter's ordinary exertion (3) or Valor power-up (20). */
static void world_scroll_finish_voice(void *a,unsigned valor)
{
    if(!a||a!=world_scroll.actor)return;
    void *request=(void *)(uptr)word(a,0x1290);
    void *manager=(void *)(uptr)word((void *)main_base,0x1896f5c);
    if(!request||!manager||word(request,0)!=main_base+0x1794210)return;
    unsigned voice=valor?20:3;
    typedef void (*ActorSound)(void *,unsigned,void *,unsigned,void *,void *,int);
    void *owner=original_scroll_voice_mix?(void *)&world_scroll_voice_owner:a;
    ((ActorSound)(main_base+0x4eea18))(manager,byte(a,0x111a)?13:12,request,voice,owner,a,-1);
    log_event(valor?"world_scroll_valor_voice":"world_scroll_voice",
              (u32)(uptr)a,voice,(u32)(uptr)request,world_scroll.blue+1);
}

#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
static void rise_pad_swap(void *);
#endif
static unsigned world_scroll_apply(void *a,unsigned target)
{
    if(world_scroll.actor!=a||!target||world_scroll.pending!=target)return 0;
    world_scroll.pending=0;
    world_scroll.blue=target-1;
    ml_scroll_hint(target);
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    rise_pad_swap(a);
#endif
    log_event("world_scroll",(u32)(uptr)a,target,u16(a,STATE),u16(a,ACTION));
    return 1;
}
#endif

void ml_pad_refresh(void *object)
{
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    uptr pad_address=word((void *)main_base,0x2126888);
    if(pad_address && (uptr)object==pad_address+0x6b98)
    {
        void *actor=world_scroll_actor();
        const unsigned mode=actor?(ml_ls_split_option()?1:2):0;
        if(mode&&mode!=rise_ls_control_mode)
            log_event("rise_ls_native_controls",(u32)(uptr)actor,mode,0,0);
        rise_ls_control_mode=mode;
        ml_ls_items_tick(main_base,actor&&(int16_t)u16(actor,HP)>0?actor:0,world_scroll.blue,world_wire_hud());
    }
#endif
    ++sample_sequence;ml_pad_read();
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    if(!pad_valid)return;
    uptr pad=*(uptr *)(main_base+0x2126888);
    if((uptr)object==pad+0x6b98){
        unsigned index=word((void *)pad,0x6b60);
        world_scroll_poll(object,(void *)(pad+index*0xb50));
    }else if((uptr)object==pad+0x6bf0&&(world_scroll.chord_mask||world_scroll.replay_face))
        world_scroll_item_buttons(object);
#else
    (void)object;
#endif
}
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
#include "attachment_data.h"
#if ML_WORLD_STYLE_ENHANCED
#include "rise_sheathe330.h"
#include "rise_sacred_attachment.h"
#include "rise_ground_attachment.h"
#include "std_silk_hands.h"
#include "rise_scroll_attachment.h"
#include "rise_swap_attachment.h"
enum { RISE_FAST_IAI_INSERT = 19, RISE_FAST_IAI_SEATED = 24 };
enum { RISE_DRAW_DOUBLE_OPEN=8, RISE_SAKURA_TAKE_LEFT=6, RISE_SAKURA_TAKE_RIGHT=8,
       RISE_SAKURA_RIGHT_READY=12, RISE_SAKURA_SHEATH=126, RISE_SAKURA_SEATED=132 };

static unsigned rise_sakura_motion(unsigned motion)
{
    return motion>=0x500+w_clip(W_SAKURA_DRAW)->slot&&motion<=0x500+w_clip(W_SAKURA_END)->slot;
}
static const MLAttachmentClip *rise_ground_attachment(void *actor)
{
    unsigned motion=*(const uint16_t *)((uptr)actor+MOTION);
    unsigned slot=motion-0x500u;
    if(slot==0||slot==8||slot==10){
        slot=ml_ls_motion_source_slot((u32)(uptr)actor,motion);
        if(!ls_ledge_slot(slot)&&slot!=WORLD_SACRED_DIVIDING_LINK_SLOT)return 0;
    }else if(motion<0x51c||motion>0x5f6||slot==LS_FIELD_DRAW||slot==LS_FIELD_SHEATHE)return 0;
    for(unsigned i=0;i<sizeof(rise_ground_hands)/sizeof(*rise_ground_hands);++i)
        if(slot==rise_ground_hands[i].slot)return rise_ground_hands+i;
    return 0;
}
static unsigned rise_carry_closed(void *a,unsigned raw)
{
    if(raw==0x500+w_clip(W_SWAP_SHEATHED)->slot)return 1;
    if((raw>>8)!=5||(byte(a,DRAWN)&1))return 0;
    if(ml_ls_sheathed_gait((u32)(uptr)a,raw))return 1;
    if(raw==0x500+w_clip(W_SAKURA_END)->slot)return real(a,FRAME)>=RISE_SAKURA_SHEATH;
    if(raw>=0x500+w_clip(W_SWAP_SHEATHED)->slot&&raw<=0x500+WORLD_SWAP_LAST_SLOT)return 1;
    unsigned slot=ml_ls_motion_source_slot((u32)(uptr)a,raw);
    return slot==432||slot==430||slot==431||(slot>=295&&slot<=342);
}

static const MLAttachmentClip *rise_silk_attachment(void *a)
{
    /* GU changes the action one update before replacing the old animation. */
    unsigned slot=*(const uint16_t *)((uptr)a+MOTION)-0x500u;
    if(slot==w_clip(W_SAKURA_END)->slot&&real(a,FRAME)>=RISE_SAKURA_SHEATH)return 0;
    for(unsigned i=0;i<sizeof(rise_silk_hands)/sizeof(*rise_silk_hands);++i)
        if(rise_silk_hands[i].slot==slot)return rise_silk_hands+i;
    return 0;
}
static const MLAttachmentClip *rise_gait_attachment(void *a,unsigned motion)
{
    if(!(byte(a,DRAWN)&1)||!ml_ls_drawn_motion((u32)(uptr)a,motion))return 0;
    unsigned slot=ml_ls_motion_source_slot((u32)(uptr)a,motion);
    for(unsigned i=0;i<sizeof(rise_gait_hands)/sizeof(*rise_gait_hands);++i)
        if(rise_gait_hands[i].slot==slot)return rise_gait_hands+i;
    return 0;
}
static const MLAttachmentClip *rise_link_attachment(unsigned slot)
{
    for(unsigned i=0;i<sizeof(rise_link_hands)/sizeof(*rise_link_hands);++i)
        if(slot==rise_link_hands[i].slot)return rise_link_hands+i;
    return 0;
}
static const MLAttachmentClip *sacred_attachment(void *a,u32 motion)
{
    for(unsigned i=0;i<sizeof(rise_sacred_clips)/sizeof(*rise_sacred_clips);++i)
        if(motion==0x500+rise_sacred_clips[i].slot)return rise_sacred_clips+i;
    return 0;
}
static const MLAttachmentClip *draw_double_attachment(void *a,u32 motion)
{
    /* Dividing Slash starts with the sword drawn. Keep GU's weapon placement
     * and equipment layers for the native Spirit Blade action. */
    if(motion!=0x500+WORLD_DRAW_DOUBLE_SLOT||u16(a,STATE)!=16||
       u16(a,ACTION)!=w_action(W_DRAW_DOUBLE))return 0;
    return &rise_draw_double_clip;
}
static const MLAttachmentClip *swap_attachment(void *a,u32 motion)
{
    if(motion==0x500+w_clip(W_SWAP_SHEATHED)->slot||!(byte(a,DRAWN)&1))return 0;
    for(unsigned i=0;i<sizeof(rise_swap_clips)/sizeof(*rise_swap_clips);++i)
        if(motion==0x500+rise_swap_clips[i].slot)return rise_swap_clips+i;
    return 0;
}
#endif
static NativeCall original_placement,original_equipment_motion;
/* Native3078b8 only rewrites the local pose when its placement-table pointer
 * changes, and writes nothing when that pointer is null. Preserve its input
 * state across our temporary source attachment, including the cache pointer.
 * Otherwise source312 frame34 reparents the last hand offset onto the back. */
static struct {u32 object,owner,active,pose[12],previous,joint,kind,cache;} attachment_native[2];
#if ML_WORLD_STYLE_ENHANCED
/* A toe hit can interrupt any leap frame. Keep the evaluated outgoing grip
 * in wrist-local space, so turning in the air cannot leave the blade behind. */
static struct { void *owner; unsigned area; float pose[8]; } toe_grip;
#endif
static unsigned attachment_pose(void *a,u32 role,float *out,u32 *joint,u32 *closed)
{
    u32 motion=u16(a,MOTION);float frame=real(a,FRAME);
    if((motion>>8)!=5||!(frame>=0&&frame<10000))return 0;
    u32 n=(u32)frame,selected;
    const float *x,*y;
#if ML_WORLD_STYLE_ENHANCED
    const MLAttachmentClip *sacred=sacred_attachment(a,motion);
    const MLAttachmentClip *scroll=draw_double_attachment(a,motion);
    const MLAttachmentClip *swap=swap_attachment(a,motion);
    /* The draw attack and drawn swap clips use paired hand tracks for the
     * blade. Let GU place the separate scabbard on the back. */
    if((scroll||swap)&&role==10)return 0;
    const MLAttachmentClip *ground=rise_ground_attachment(a);
    const MLAttachmentClip *silk=rise_silk_attachment(a);
    /* u16(MOTION) exposes the GU-compatible carrier for basic attacks.
     * The equipment table and imported body use the actual animation slot. */
    unsigned body_motion=*(const uint16_t *)((uptr)a+MOTION);
    const MLAttachmentClip *link=rise_link_attachment(ml_ls_motion_source_slot((u32)(uptr)a,body_motion));
    const MLAttachmentClip *grip=silk?silk:link?link:rise_gait_attachment(a,motion);
    if(grip){
        if(role!=9)return 0;
        selected=(grip==link || (silk && std_left_grip(grip->slot)))?1:2;*closed=0;
        if(silk&&rise_sakura_motion(motion)){
            const unsigned cut=grip->slot==w_clip(W_SAKURA_CUT)->slot;
            const unsigned draw=grip->slot==w_clip(W_SAKURA_DRAW)->slot;
            if((draw&&frame>=RISE_SAKURA_TAKE_LEFT)||(cut&&frame<RISE_SAKURA_TAKE_RIGHT)){
                for(unsigned i=0;i<sizeof(rise_sakura_left_hands)/sizeof(*rise_sakura_left_hands);++i)
                    if(grip->slot==rise_sakura_left_hands[i].slot){
                        grip=rise_sakura_left_hands+i;
                        selected=1;
                        break;
                    }
                /* The left track releases its grip after the first cut starts. */
                if(cut&&frame>4.f)frame=4.f;
            }else if(cut&&frame<RISE_SAKURA_RIGHT_READY)frame=RISE_SAKURA_RIGHT_READY;
            n=(u32)frame;
        }
        if(n>=grip->frames)n=grip->frames-1;
        x=rise_silk_grip[grip->offset+n];
        y=rise_silk_grip[grip->offset+(n+1<grip->frames?n+1:n)];
    }else if(ground){
        if(n>=ground->frames)n=ground->frames-1;
        unsigned next=n+1<ground->frames?n+1:n;
        unsigned mount=0;
        selected=2;*closed=0;
        if(ground->slot==30){
            /* The right hand carries the blade up to the mouth of the sheath. */
            if(role==10||frame>=RISE_FAST_IAI_INSERT){
                mount=1;selected=1;*closed=1;
            }
        }else if(ground->slot<224||ls_ledge_slot(ground->slot)||ground->slot==WORLD_SACRED_DIVIDING_LINK_SLOT){
            if(role==10)return 0;
            /* Bank 100 MOT109 holds the main sword on the left until F70.
             * The same left socket is constant through the Spirit III blend. */
            if((ground->slot==WORLD_ROUND_SLOT&&frame<70.f) ||
               ground->slot==WORLD_SACRED_DIVIDING_LINK_SLOT ||
               ground->slot==LS_FIELD_JUMP || ground->slot==LS_FIELD_SPIRIT_LOW ||
               ground->slot==LS_FIELD_SPIRIT_RED || ground->slot==LS_FIELD_MID_LAND){
                mount=1;selected=1;
            }
        }else{
            /* The four Iai ranks share MOT155. The original private slots
             * also supply the GU mesh open/close and wrist release flags. */
            const MLAttachmentClip *legacy=0;
            for(unsigned i=0;i<sizeof(ml_attachment_clips)/sizeof(*legacy);++i)
                if(ml_attachment_clips[i].slot==ground->slot){legacy=ml_attachment_clips+i;break;}
            if(!legacy||n>=legacy->frames)return 0;
            *closed=ml_attachment_weapon_motion[legacy->offset+n]==0;
            unsigned part=ground->slot==246&&*closed?1:role-9;
            selected=ml_attachment_selection[legacy->offset+n][part];
            if(!selected)return 0;
            mount=selected==1?1:0;
        }
        x=rise_ground_hand_pose[ground->offset+n]+mount*7;
        y=rise_ground_hand_pose[ground->offset+next]+mount*7;
    }else if(swap){
        if(n>=swap->frames)n=swap->frames-1;
        u32 next=n+1<swap->frames?n+1:n;
        *closed=0;selected=2;
        x=rise_swap_pose[swap->offset+n];
        y=rise_swap_pose[swap->offset+next];
    }else if(sacred||scroll){
        const MLAttachmentClip *clip=sacred?sacred:scroll;
        const float (*poses)[14]=sacred?rise_sacred_pose:rise_scroll_pose;
        const unsigned char *closed_flags=sacred?rise_sacred_closed:rise_scroll_closed;
        if(n>=clip->frames)n=clip->frames-1;
        u32 next=n+1<clip->frames?n+1:n;
        *closed=closed_flags[clip->offset+n]&&(!scroll||frame<RISE_DRAW_DOUBLE_OPEN);
        unsigned mount=role-9;
        if(sacred){
            /* MOT161 moves a separate scabbard in the left hand. After the
             * blade seats, both parts use its socket in that hand. On drawn
             * swings the two hand tracks describe the same sword; leave the
             * scabbard to GU's own back placement. */
            if(*closed || (role==9 && motion==0x500+WORLD_SACRED_FIRST_SLOT+6))mount=1; /* MOT172 */
            else if(role==10&&motion!=0x500+WORLD_SACRED_FIRST_SLOT)return 0;
            /* The scabbard changes placement at MOT161 F10. Hold the
             * outgoing key until rise_blend_mount takes the new pose. */
            if(role==10&&motion==0x500+WORLD_SACRED_FIRST_SLOT&&next==10)next=n;
        }
        selected=mount==0?2:1;
        x=poses[clip->offset+n]+7*mount;
        y=poses[clip->offset+next]+7*mount;
    }else if(motion==WORLD_RISE_SHEATHE_MOTION){
        u32 count=sizeof(rise_sheathe330_pose)/sizeof(rise_sheathe330_pose[0]);
        if(n>=count)n=count-1;
        x=rise_sheathe330_pose[n][role-9];y=rise_sheathe330_pose[n+1<count?n+1:n][role-9];
        *closed=1;selected=2;
    }else
#endif
    {
        const MLAttachmentClip *clip=0;
        for(u32 i=0;i<sizeof(ml_attachment_clips)/sizeof(*clip);++i)
            if(ml_attachment_clips[i].slot==motion-0x500){clip=&ml_attachment_clips[i];break;}
        if(!clip)return 0;
        if(n>=clip->frames)n=clip->frames-1;
        *closed=ml_attachment_weapon_motion[clip->offset+n]==0;
        /* Timeout starts with the blade already seated. Follow the sheath's
         * authored mount across the body blend so the two wrists cannot
         * pull the closed assembly apart. The native back blend follows. */
        if(ML_WORLD_STYLE_ENHANCED&&motion==0x5f6&&*closed)role=10;
        selected=ml_attachment_selection[clip->offset+n][role-9];
        if(!selected)return 0;
        u32 next=n+1<clip->frames?n+1:n;
        x=ml_attachment_samples[clip->offset+n]+(selected-1)*7;
        y=ml_attachment_samples[clip->offset+next]+(selected-1)*7;
    }
    float frac=frame-(float)n;if(frac>1)frac=1;
    for(u32 i=0;i<3;++i)out[i]=x[i]+(y[i]-x[i])*frac;
    out[3]=0;float dot=0;
    for(u32 i=3;i<7;++i)dot+=x[i]*y[i];
    float sign=dot<0?-1:1,len2=0,len;
    for(u32 i=3;i<7;++i){out[i+1]=x[i]+(sign*y[i]-x[i])*frac;len2+=out[i+1]*out[i+1];}
    __asm__("vsqrt.f32 %0, %1":"=t"(len):"t"(len2));
    if(!(len>0.00001f))return 0;
    for(u32 i=4;i<8;++i)out[i]/=len;
#if ML_WORLD_STYLE_ENHANCED
    if(role==9&&silk){
        if(silk->slot==w_clip(W_KICK_LEAP)->slot||silk->slot==w_clip(W_KICK_FALL)->slot){
            toe_grip.owner=a;toe_grip.area=byte(a,AREA);
            for(unsigned i=0;i<8;++i)toe_grip.pose[i]=out[i];
        }else if(silk->slot==w_clip(W_KICK_HIT)->slot&&frame<8&&
                 toe_grip.owner==a&&toe_grip.area==byte(a,AREA)){
            float weight=frame/8.f;weight=weight*weight*(3.f-2.f*weight);
            float orient=0,mag=0;
            for(unsigned i=4;i<8;++i)orient+=toe_grip.pose[i]*out[i];
            for(unsigned i=0;i<3;++i)out[i]=toe_grip.pose[i]+weight*(out[i]-toe_grip.pose[i]);
            for(unsigned i=4;i<8;++i){
                float to=orient<0?-out[i]:out[i];
                out[i]=toe_grip.pose[i]+weight*(to-toe_grip.pose[i]);mag+=out[i]*out[i];
            }
            __asm__("vsqrt.f32 %0, %1":"=t"(len):"t"(mag));
            for(unsigned i=4;i<8;++i)out[i]/=len;
        }else toe_grip.owner=0;
    }
#endif
    out[8]=out[9]=out[10]=1;out[11]=0;*joint=selected==1?8:12;
    return 1;
}
/* During 312 the authored hand selector disappears at frame 34. Preserve
 * the evaluated equipment transform when crossing to the native back joint.
 * Work in the new joint's local space so turning cannot leave the sword behind. */
static struct {void *object,*owner;u32 epoch;float pose[7],last;} holster[2];
static float att_sqrt(float v){float x;__asm__("vsqrt.f32 %0, %1":"=t"(x):"t"(v));return x;}
/* The scabbard retains the weapon model's actual back placement while
 * drawn. The private timeout has no GU placement-table row of its own. */
static struct {void *owner;unsigned epoch,model;float pose[12];} back_rest;
#if ML_WORLD_STYLE_ENHANCED
static struct {
    void *actor, *model;
    unsigned area;
    float scale[3];
} rise_folded_scale[2];

static unsigned rise_folded_gait_scale(void *actor, void *model, unsigned part,
                                      unsigned motion, unsigned joint, float *scale)
{
    if((byte(actor,DRAWN)&1)||joint!=2)return 0;
    const unsigned area=byte(actor,AREA);
    typeof(rise_folded_scale[0]) *rest=rise_folded_scale+part;
    if((motion>>8)!=5&&word(model,0x13d4)==2){
        rest->actor=actor;
        rest->model=model;
        rest->area=area;
        for(unsigned i=0;i<3;++i)rest->scale[i]=real(model,0x60+4*i);
        return 0;
    }
    if(rest->actor!=actor||rest->model!=model||rest->area!=area||
       !ml_ls_sheathed_gait((u32)(uptr)actor,motion))return 0;
    for(unsigned i=0;i<3;++i)scale[i]=rest->scale[i];
    return 1;
}
#endif
#if ML_WORLD_STYLE_ENHANCED
enum {
    LS_AIR_SPIRIT_DRAW_START_MOTION=0x5e8,
    LS_AIR_DRAW_START_MOTION=0x5e9,
    LS_NATIVE_AIR_SPIRIT_LAND_MOTION=0x568,
};

static unsigned rise_air_draw_start(unsigned motion)
{
    return motion==LS_AIR_DRAW_START_MOTION||motion==LS_AIR_SPIRIT_DRAW_START_MOTION||
        motion==0x500+LS_FIELD_JUMP;
}

static unsigned rise_air_draw_landing(unsigned from,unsigned to)
{
    return ((from==LS_AIR_DRAW_START_MOTION||from==0x500+LS_FIELD_JUMP)&&to==0x500+LS_FIELD_JUMP_LAND)||
        (from==LS_AIR_SPIRIT_DRAW_START_MOTION&&to==LS_NATIVE_AIR_SPIRIT_LAND_MOTION);
}

static unsigned rise_air_spirit_field_motion(unsigned motion)
{
    return motion>=0x500+LS_FIELD_SPIRIT_LOW&&motion<=0x500+LS_FIELD_SPIRIT_RED;
}

static struct {
    void *object,*owner;
    unsigned area,motion,source_slot,joint,authored,blending,private_field,world_anchor,continuous_rotation;
    float started,last,duration,pose[7];
    float root[3],matrix[16],relative_rotation[4],evaluated_root[3];
} rise_equipment_handoff[2];

static struct {
    void *owner,*object[2];
    unsigned area,source_motion,target_motion,world_anchor;
    float source_frame,start,duration,root[3],matrix[2][16];
} rise_mount_handoff;

static struct {
    void *actor,*object[2];
    unsigned area;
    float root[2][3],matrix[2][16];
} rise_natural_mount;

static void *rise_natural_cast_actor;

static void rise_sample_natural_mount(void *a)
{
    rise_natural_mount.actor=a;
    rise_natural_mount.area=byte(a,AREA);
    for(unsigned part=0;part<2;++part){
        void *object=(void *)(uptr)word(a,0x23a0+4*part);
        rise_natural_mount.object[part]=0;
        if(!object||word(object,0x30)!=(u32)(uptr)a)continue;
        rise_natural_mount.object[part]=object;
        const typeof(rise_equipment_handoff[0]) *last=rise_equipment_handoff+part;
        const unsigned evaluated=last->owner==a&&last->object==object&&
            last->area==rise_natural_mount.area&&last->motion==u16(a,MOTION);
        for(unsigned i=0;i<3;++i)
            rise_natural_mount.root[part][i]=evaluated?last->evaluated_root[i]:real(a,0x40+4*i);
        for(unsigned i=0;i<16;++i)rise_natural_mount.matrix[part][i]=real(object,0xb0+4*i);
    }
}

static void rise_capture_mount_at_root(void *a,unsigned target_motion,unsigned world_anchor,
                                      float start,float duration,unsigned root_advanced)
{
    rise_mount_handoff.owner=a;
    rise_mount_handoff.area=byte(a,AREA);
    rise_mount_handoff.source_motion=*(const uint16_t *)((uptr)a+MOTION);
    rise_mount_handoff.source_frame=real(a,FRAME);
    rise_mount_handoff.target_motion=target_motion;
    rise_mount_handoff.world_anchor=world_anchor;
    rise_mount_handoff.start=start;
    rise_mount_handoff.duration=duration;
    for(unsigned i=0;i<3;++i)rise_mount_handoff.root[i]=real(a,0x40+4*i);
    for(unsigned part=0;part<2;++part){
        void *object=(void *)(uptr)word(a,0x23a0+4*part);
        rise_mount_handoff.object[part]=0;
        if(object&&word(object,0x30)==(u32)(uptr)a){
            rise_mount_handoff.object[part]=object;
            for(unsigned i=0;i<16;++i)rise_mount_handoff.matrix[part][i]=real(object,0xb0+4*i);
            const typeof(rise_equipment_handoff[0]) *last=rise_equipment_handoff+part;
            const unsigned travel_air=u16(a,STATE)==16&&
                ((u16(a,ACTION)==42&&rise_air_spirit_field_motion(target_motion))||
                 (w_rise_jump_slash(u16(a,ACTION))&&target_motion==0x500+LS_FIELD_JUMP));
            if((root_advanced||travel_air||rise_air_draw_landing(rise_mount_handoff.source_motion,target_motion))&&
               last->owner==a&&last->object==object&&last->area==rise_mount_handoff.area&&
               last->motion==rise_mount_handoff.source_motion){
                /* The root may already have advanced during the handoff
                 * while the model still holds its preceding placement. */
                for(unsigned i=0;i<3;++i)
                    rise_mount_handoff.matrix[part][12+i]+=rise_mount_handoff.root[i]-last->evaluated_root[i];
            }
        }
    }
}

static void rise_capture_mount(void *a,unsigned target_motion,unsigned world_anchor,float start,float duration)
{
    rise_capture_mount_at_root(a,target_motion,world_anchor,start,duration,0);
}

static void rise_capture_natural_mount(void *a,unsigned motion,float start,float blend)
{
    rise_capture_mount(a,motion,1,start,blend);
    if(rise_natural_mount.actor!=a||rise_natural_mount.area!=byte(a,AREA))return;
    for(unsigned part=0;part<2;++part){
        if(!rise_mount_handoff.object[part]||rise_mount_handoff.object[part]!=rise_natural_mount.object[part])
            continue;
        for(unsigned i=0;i<16;++i)rise_mount_handoff.matrix[part][i]=rise_natural_mount.matrix[part][i];
        for(unsigned i=0;i<3;++i)
            rise_mount_handoff.matrix[part][12+i]+=rise_mount_handoff.root[i]-rise_natural_mount.root[part][i];
    }
    rise_natural_mount.actor=0;
}

/* MOT155 has a separate slot for the red-gauge variant. */
static unsigned rise_iai_spirit_motion(unsigned motion)
{
    return (motion>=0x5ef&&motion<=0x5f2)||motion==0x5f5;
}

static unsigned rise_iai_scabbard_motion(unsigned motion)
{
    return motion==0x51e||motion==0x5e6||motion==0x5ee||
        (motion>=0x5ef&&motion<=0x5f1)||(motion>=0x5f5&&motion<=0x5f7);
}

/* Capture the old world matrix in the incoming parent's coordinates. */
unsigned ml_ls_pose_relative(const float *parent,const float *old,float *pose)
{
    float rot[9];
    for(unsigned i=0;i<3;++i){
        const float *axis=parent+4*i;
        float n=axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2];
        if(!(n>.01f&&n<100.f))return 0;
        pose[i]=0;
        for(unsigned k=0;k<3;++k)pose[i]+=axis[k]*(old[12+k]-parent[12+k])/n;
        for(unsigned j=0;j<3;++j){
            const float *old_axis=old+4*j;
            float length=att_sqrt(old_axis[0]*old_axis[0]+old_axis[1]*old_axis[1]+old_axis[2]*old_axis[2]);
            if(!(length>.01f&&length<10.f))return 0;
            rot[i*3+j]=(axis[0]*old_axis[0]+axis[1]*old_axis[1]+axis[2]*old_axis[2])/(att_sqrt(n)*length);
        }
    }
    float *q=pose+3,diag=rot[0]+rot[4]+rot[8];
    if(diag>0){
        float t=2*att_sqrt(1+diag);
        q[3]=t*.25f;q[0]=(rot[7]-rot[5])/t;q[1]=(rot[2]-rot[6])/t;q[2]=(rot[3]-rot[1])/t;
    }else{
        unsigned i=rot[0]>rot[4]?0:1;
        if(rot[8]>rot[i*3+i])i=2;
        unsigned j=(i+1)%3,k=(i+2)%3;
        float t=2*att_sqrt(1+rot[i*3+i]-rot[j*3+j]-rot[k*3+k]);
        if(!(t>.01f))return 0;
        q[i]=t*.25f;q[j]=(rot[i*3+j]+rot[j*3+i])/t;
        q[k]=(rot[i*3+k]+rot[k*3+i])/t;q[3]=(rot[k*3+j]-rot[j*3+k])/t;
    }
    return 1;
}

static unsigned rise_mount_local(void *a,unsigned joint,const float *old,float *pose)
{
    const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,joint);
    return parent&&ml_ls_pose_relative(parent,old,pose);
}

static float rise_mount_rotation_sign(const float *from,const float *to,float *previous)
{
    /* Compare relative rotations in the outgoing pose's reference frame.
     * The parent and quaternion signs can both change between evaluations. */
    float relative[4]={
        from[3]*to[0]-from[0]*to[3]-from[1]*to[2]+from[2]*to[1],
        from[3]*to[1]+from[0]*to[2]-from[1]*to[3]-from[2]*to[0],
        from[3]*to[2]-from[0]*to[1]+from[1]*to[0]-from[2]*to[3],
        from[3]*to[3]+from[0]*to[0]+from[1]*to[1]+from[2]*to[2],
    };
    float dot=0;
    for(unsigned i=0;i<4;++i)dot+=previous[i]*relative[i];
    float sign=dot<0?-1.f:1.f;
    for(unsigned i=0;i<4;++i)previous[i]=sign*relative[i];
    return sign;
}

static float world_sin(unsigned angle);
static void rise_mount_rotation_weights(const float *relative,float t,float *from,float *to)
{
    float length2=0;
    for(unsigned i=0;i<4;++i)length2+=relative[i]*relative[i];
    if(length2<.001f)return;
    float cosine=relative[3]/att_sqrt(length2);
    unsigned lo=0,hi=32768;
    while(hi-lo>1){
        unsigned middle=(lo+hi)/2;
        if(world_sin(middle+16384)>cosine)lo=middle;
        else hi=middle;
    }
    if(hi<64||hi>32704)return;
    float scale=1.f/world_sin(hi);
    *from=world_sin((unsigned)((1-t)*hi+.5f))*scale;
    *to=world_sin((unsigned)(t*hi+.5f))*scale;
}

static unsigned rise_sacred_mount_motion(unsigned motion)
{
    return (motion>=0x500+WORLD_SACRED_FIRST_SLOT&&motion<=0x500+WORLD_SACRED_FIRST_SLOT+7)||
        (motion>=0x500+WORLD_SACRED_STEP_FIRST_SLOT&&motion<=0x500+WORLD_SACRED_STEP_LAST_SLOT)||
        motion==0x500+WORLD_SACRED_UPPER_RELEASE_SLOT||
        motion==0x500+WORLD_SACRED_THRUST_MANUAL_SLOT||
        motion==0x500+WORLD_SACRED_UPPER_AUTO_SLOT||motion==0x500+WORLD_SACRED_SPIRIT_TWO_SLOT;
}

static unsigned rise_field_air_mount(unsigned from,unsigned to)
{
    if(from!=to&&(to==0x500+LS_FIELD_JUMP||to==0x500+LS_FIELD_SPIRIT_LOW||
                  to==0x500+LS_FIELD_SPIRIT_MID||to==0x500+LS_FIELD_SPIRIT_RED))return 1;
    /* GU 16:76 uses its low air/floor pair, including a F44 floor start. */
    return (from==0x598&&to==0x568)||
        (from==0x500+LS_FIELD_JUMP&&to==0x500+LS_FIELD_JUMP_LAND)||
        (from==0x500+LS_FIELD_SPIRIT_LOW&&to==0x500+LS_FIELD_LOW_LAND)||
        ((from==0x500+LS_FIELD_SPIRIT_MID||from==0x500+LS_FIELD_SPIRIT_RED)&&
         to==0x500+LS_FIELD_MID_LAND);
}

static unsigned rise_kick_landing_motion(unsigned motion)
{
    return motion==0x500+w_clip(W_KICK_MISS)->slot||
        motion==0x500+w_clip(W_KICK_LAND)->slot||
        motion==0x500+w_clip(W_KICK_HELM_LAND)->slot;
}

static unsigned rise_stand_to_drawn_idle(unsigned from,unsigned to)
{
    return (from==0x107||from==0x10c||from==0x110||from==0x11a||from==0x11d||from==0x11f)&&to==0x520;
}

static unsigned rise_travel_mount_handoff(void *a,unsigned raw_from,unsigned raw_to)
{
    unsigned from=ml_ls_motion_source_slot((u32)(uptr)a,raw_from);
    unsigned to=ml_ls_motion_source_slot((u32)(uptr)a,raw_to);
    if(to==306&&((from>=301&&from<=305)||(from>=319&&from<=323)))return 10;
    if(to==308&&(from==306||from==307))return 10;
    if((from==308||from==325)&&((to>=314&&to<=318)||to==326||to==327))return 6;
    if((from==309||(from>=328&&from<=330))&&to>=331&&to<=342)return 6;
    if((from==315||from==327||(from>=331&&from<=342))&&
       to==432&&u16(a,STATE)==1&&u16(a,ACTION)==6)return 10;
    /* The shared travel bank uses slots 311–313 for wirefall and
     * 314–318 for its possible ground recoveries. */
    if(to>=311&&to<=313)return to!=from?6:0;
    if(raw_to==1)return from>=311&&from<=318?6:0;
    if(from<311||from>313)return 0;
    if(to>=314&&to<=318)return 6;
    unsigned action=u16(a,ACTION);
    return raw_to!=raw_from&&u16(a,STATE)==16&&(action==32||action==42)?6:0;
}

static unsigned rise_silk_recovery_motion(unsigned motion)
{
    switch(motion){
    case 0x500+WORLD_SERENE_RISING_SLOT:
    case 0x500+WORLD_SERENE_SPIRIT_SLOT:
    case 0x500+WORLD_SERENE_STILL_LINK_SLOT:
    case 0x500+WORLD_SERENE_STEP_LINK_SLOT:
    case 0x500+WORLD_SERENE_DIVIDING_SLOT:
    case 0x500+WORLD_TEMPERED_UPPER_SLOT:
    case 0x500+WORLD_TEMPERED_FADE_SLOT:
    case 0x500+WORLD_TEMPERED_SPIRIT_SLOT:
        return 1;
    default:
        return rise_kick_landing_motion(motion)||motion==0x500+w_clip(W_SERENE_STRIKE)->slot||
            motion==0x500+w_clip(W_TEMPERED)->slot||motion==0x500+w_clip(W_HARVEST)->slot||
            (motion>=0x500+w_clip(W_SAKURA_DRAW)->slot&&motion<=0x500+w_clip(W_SAKURA_END)->slot);
    }
}

static unsigned rise_combo_link_motion(void *a,unsigned motion)
{
    if(motion!=0x500&&motion!=0x508&&motion!=0x50a)return 0;
    uptr resource=word(a,0xf18);
    const void *bank=resource?(const void *)(uptr)word((void *)resource,0x64):0;
    if(!bank||u16(bank,6)<=motion-0x500)return 0;
    unsigned bound=word(bank,8+4*(motion-0x500));
    if(!bound)return 0;
    unsigned count=u16(bank,6);
    if(WORLD_UPPER_FIRST_SLOT<count&&bound==word(bank,8+4*WORLD_UPPER_FIRST_SLOT))return 1;
    if(WORLD_OVERHEAD_FADE_SLOT<count&&bound==word(bank,8+4*WORLD_OVERHEAD_FADE_SLOT))return 1;
    for(unsigned slot=WORLD_FADE_LINK_SLOT;slot<=WORLD_EVADE_SPIRIT_SLOT&&slot<count;++slot)
        if(bound==word(bank,8+4*slot))return 1;
    return 0;
}

static unsigned rise_blend_mount(void *a,void *object,unsigned part,unsigned joint,
                                 unsigned authored,const float *old,const float *old_local,float *out)
{
    /* The native-compatible accessor aliases private field slots to GU
     * actions. Equipment handoffs must follow the actual animation slot. */
    unsigned area=byte(a,AREA),motion=*(const uint16_t *)((uptr)a+MOTION);
    float frame=real(a,FRAME);
    typeof(rise_equipment_handoff[0]) *h=rise_equipment_handoff+part;
    unsigned same=h->object==object&&h->owner==a&&h->area==area;
    unsigned source=ml_ls_motion_source_slot((u32)(uptr)a,motion);
    unsigned field=ls_step_slot(source)||ls_ledge_slot(source)||
        source==LS_FIELD_SHEATHE_MOVING||source==LS_FIELD_SPIRIT_DRAW||source==WORLD_SACRED_DIVIDING_LINK_SLOT;
    /* Native drawing or turning can place either model before this
     * callback runs. Blend from the mount captured before the request. */
    const unsigned captured=motion==rise_mount_handoff.target_motion&&frame>=0&&frame<rise_mount_handoff.start+10&&
        rise_mount_handoff.owner==a&&rise_mount_handoff.area==area&&
        rise_mount_handoff.object[part]==object;
    if(captured){
        old=rise_mount_handoff.matrix[part];
        rise_mount_handoff.object[part]=0;
    }else if(rise_mount_handoff.owner==a&&motion!=rise_mount_handoff.source_motion)
        rise_mount_handoff.object[part]=0;
    /* The wrist already interpolates toward the MOT161 F10 placement
     * during the preceding fractional frame. Capture before that interval. */
    const unsigned sacred_grab=part&&motion==0x500+WORLD_SACRED_FIRST_SLOT&&
        h->motion==motion&&h->last<9.f&&frame>=9.f;
    const unsigned continuing_air_draw=(rise_air_draw_start(motion)||
        (u16(a,ACTION)==42&&rise_air_spirit_field_motion(motion)))&&motion==h->motion&&
        frame>=h->last&&h->blending&&h->world_anchor;
    if((!same&&!captured)||joint>=255)h->blending=0;
    else if(captured||(!continuing_air_draw&&
            (motion!=h->motion||source!=h->source_slot||frame<h->last||authored!=h->authored||joint!=h->joint||sacred_grab))){
        const unsigned changed=motion!=h->motion||authored!=h->authored||joint!=h->joint;
        const unsigned sacred=changed&&(rise_sacred_mount_motion(h->motion)||rise_sacred_mount_motion(motion));
        const unsigned field_air=rise_field_air_mount(h->motion,motion);
        const unsigned field_air_exit=motion!=h->motion&&
            !(h->motion==0x500+LS_FIELD_LOW_LAND&&motion==0x500+LS_FIELD_LOW_FINISH)&&
            (h->motion==0x500+LS_FIELD_JUMP_LAND||h->motion==0x500+LS_FIELD_LOW_LAND||h->motion==0x500+LS_FIELD_LOW_FINISH||
             h->motion==0x500+LS_FIELD_MID_LAND);
        const unsigned serene_wait=0x500+w_clip(W_SERENE_WAIT)->slot;
        const unsigned silk=motion!=h->motion&&
            (rise_silk_recovery_motion(h->motion)||rise_silk_recovery_motion(motion)||
             motion==serene_wait||h->motion==serene_wait);
        const unsigned kick_handoff=motion!=h->motion&&
            (motion==0x500+w_clip(W_KICK_DRAW)->slot||
             motion==0x500+w_clip(W_KICK_HIT)->slot||
             motion==0x500+w_clip(W_KICK_HELM_RISE)->slot);
        const unsigned swap_idle=motion==1u&&h->motion==0x500+w_clip(W_SWAP_SHEATHED)->slot;
        /* The native stand-up ends with the blade at its recovery mount. */
        const unsigned stand_idle=rise_stand_to_drawn_idle(h->motion,motion);
        const unsigned roll=motion>=0x500+RISE_ROLL_FRONT_SLOT&&motion<=0x500+RISE_ROLL_BACK_SLOT;
        const unsigned previous_source=w_source(h->motion);
        const unsigned spirit_three=h->motion==0x528||w_dividing_motion(h->motion);
        const unsigned attack_roll=roll&&(h->motion==0x524||previous_source==140||spirit_three||
            h->motion==0x500+WORLD_IAI_SHEATHE_FAST_SLOT||previous_source==306||
            h->motion==0x52e||
            (previous_source>=307&&previous_source<=311));
        const unsigned foresight_exit=h->motion==0x500+w_clip(140)->slot&&
            (motion==0x521||motion==0x523||motion==0x524||motion==0x529||motion==0x52e||
             motion==0x500+w_clip(W_SWAP_DRAWN)->slot||motion==0x500+w_clip(W_SERENE_WAIT)->slot);
        const unsigned counter_attack=
            (previous_source==307&&(motion==0x522||motion==0x524||motion==0x527))||
            (previous_source>=308&&previous_source<=311&&(motion==0x521||motion==0x528));
        const unsigned spirit_follow=spirit_three&&
            (motion==0x523||motion==0x529||motion==0x52e||motion==0x5e0);
        const unsigned spirit_iii=h->motion==0x527&&motion==0x528;
        const unsigned spirit_upper=motion==0x525&&
            (h->motion==0x527||h->motion==0x52c||h->motion==0x52d);
        const unsigned round_walk=h->motion==0x500+WORLD_ROUND_SLOT&&motion!=h->motion&&u16(a,STATE)==2;
        const unsigned gait_exit=motion==1&&ml_ls_sheathed_gait((u32)(uptr)a,h->motion);
        const unsigned combo_link=motion!=h->motion&&
            (rise_combo_link_motion(a,motion)||rise_combo_link_motion(a,h->motion)||
             (h->motion==WORLD_RISE_SHEATHE_MOTION&&motion==0x500+WORLD_DRAW_DOUBLE_SLOT));
        const unsigned evade_attack=h->motion>=0x500+RISE_ROLL_FRONT_SLOT&&
            h->motion<=0x500+RISE_ROLL_BACK_SLOT&&
            (motion==0x523||motion==0x524||motion==0x525||motion==0x500+w_clip(W_SWAP_DRAWN)->slot);
        const unsigned front_reroll=motion==0x500+RISE_ROLL_FRONT_SLOT&&motion==h->motion&&frame<h->last;
        const unsigned draw_double_exit=h->motion==0x500+WORLD_DRAW_DOUBLE_SLOT&&motion!=h->motion;
        const unsigned drawn_walk=motion!=h->motion&&
            (ml_ls_drawn_motion((u32)(uptr)a,h->motion)||ml_ls_drawn_motion((u32)(uptr)a,motion));
        const unsigned field_exit=motion!=h->motion&&(h->private_field||field);
        /* The same GU alias can bind another source during a chain. The
         * outgoing slot was sampled before that alias was rebound. */
        const unsigned link_grip=rise_link_attachment(source)||rise_link_attachment(h->source_slot);
        const unsigned wrist_grip=!part&&h->authored&&authored&&joint==h->joint&&
            ((link_grip&&(joint==8||joint==12))||(joint==12&&
             (motion==0x51e||(motion==0x520&&h->motion>=0x521&&h->motion<=0x52e)||drawn_walk||
              rise_sakura_motion(motion))));
        const unsigned sakura_transfer=!part&&rise_sakura_motion(motion)&&joint!=h->joint;
        const unsigned fast_iai_insert=!part&&motion==0x51e&&h->motion==motion&&h->joint==12&&joint==8;
        /* Finish the blade transition before the first Sacred counter hit
         * window (F4 automatic, F6 manual). Native collisions still own it. */
        unsigned transfer=part ?
            (rise_iai_scabbard_motion(h->motion)||rise_iai_scabbard_motion(motion)) :
            ((motion!=h->motion&&(motion==0x51e||motion==0x5f7))||
             (motion==0x5f6&&h->joint==8&&joint==2));
        h->continuous_rotation=sacred_grab||(captured&&rise_mount_handoff.duration>0);
        h->duration=fast_iai_insert?RISE_FAST_IAI_SEATED-frame:
            sakura_transfer&&motion==h->motion&&joint==12?RISE_SAKURA_RIGHT_READY-RISE_SAKURA_TAKE_RIGHT:
            sacred_grab?10.f:captured&&rise_mount_handoff.duration>0?rise_mount_handoff.duration:
            sacred&&!part?4.f:6.f;
        if(h->continuous_rotation){
            h->relative_rotation[0]=h->relative_rotation[1]=h->relative_rotation[2]=0;
            /* The early plunge pose turns through a half turn when
             * side-rolling. The late recovery pose takes the short arc. */
            float source_frame=rise_mount_handoff.source_frame;
            unsigned early_side_roll=(motion==0x500+RISE_ROLL_LEFT_SLOT&&source_frame<52.f)||
                (motion==0x500+RISE_ROLL_RIGHT_SLOT&&source_frame<50.f);
            unsigned turn_from_plunge=captured&&!part&&rise_mount_handoff.source_motion==0x517&&
                (motion==0x525||early_side_roll);
            h->relative_rotation[3]=turn_from_plunge?-1.f:1.f;
        }
        h->blending=(transfer||sacred||field_air||field_air_exit||silk||kick_handoff||sacred_grab||swap_idle||
                     stand_idle||attack_roll||foresight_exit||counter_attack||spirit_follow||spirit_iii||spirit_upper||round_walk||gait_exit||
                      combo_link||link_grip||evade_attack||front_reroll||draw_double_exit||drawn_walk||field_exit||captured||sakura_transfer||
                      (fast_iai_insert&&h->duration>0.f))&&
            rise_mount_local(a,joint,old,h->pose);
        if(wrist_grip){
            for(unsigned i=0;i<3;++i)h->pose[i]=old_local[i];
            for(unsigned i=0;i<4;++i)h->pose[3+i]=old_local[4+i];
            h->blending=1;
        }
        /* MOT307 joins MOT105 F20 at its authored pose with zero blend.
         * Its outgoing hand and the ordinary attack use different GU joints. */
        if(!part&&h->source_slot==WORLD_TEMPERED_UPPER_SLOT&&motion==0x525)
            h->blending=0;
        /* A scabbard already on the back follows the spine through these exits. */
        const unsigned sakura_end=0x500+w_clip(W_SAKURA_END)->slot;
        if(part&&joint==2&&h->joint==2&&
           ((rise_iai_spirit_motion(h->motion)&&(motion==0x520||motion==0x501))||
            motion==sakura_end||h->motion==sakura_end||link_grip))h->blending=0;
        h->started=frame;
        const unsigned taking_sheath=part&&h->joint==2&&joint==8&&
            (motion==0x51e||motion==0x5e6);
        /* The blended landing wrist carries the blade. The scabbard
         * retains the captured mount through the contact update. */
        const unsigned jump_landing=h->motion==0x500+LS_FIELD_JUMP&&
            motion==0x500+LS_FIELD_JUMP_LAND;
        const unsigned spirit_landing=rise_air_spirit_field_motion(h->motion)&&
            (motion==0x500+LS_FIELD_LOW_LAND||motion==0x500+LS_FIELD_MID_LAND||
             motion==0x500+LS_FIELD_JUMP_LAND)&&u16(a,ACTION)==42;
        if((jump_landing||spirit_landing)&&!part&&joint==12&&h->joint==joint){
            /* Only finish the remaining part of a short draw on touchdown.
             * Once gripped the wrist owns the blade, including its turn. */
            if(h->last>=5.f||!rise_travel_attack_owned(a))h->blending=0;
            else h->duration=5.f-h->last;
        }
        const unsigned round_entry=!part&&motion==0x500+WORLD_ROUND_SLOT&&joint==8;
        h->world_anchor=!wrist_grip&&!(link_grip&&!part)&&!round_entry&&
            (sacred_grab||taking_sheath||(captured&&rise_mount_handoff.world_anchor));
        if(h->world_anchor){
            for(unsigned i=0;i<16;++i)h->matrix[i]=old[i];
            for(unsigned i=0;i<3;++i)
                h->root[i]=captured?rise_mount_handoff.root[i]:real(a,0x40+4*i);
        }
    }
    h->private_field=field;
    h->object=object;h->owner=a;h->area=area;h->motion=motion;
    h->joint=joint;h->authored=authored;h->last=frame;h->source_slot=source;
    for(unsigned i=0;i<3;++i)h->evaluated_root[i]=real(a,0x40+4*i);
    if(!h->blending)return authored;
    /* The drawn blade stays in the same hand for the entire kick. The
     * hunter's wrist already includes the body blend. A second world-space
     * handoff leaves the blade behind on the rebound and landing. */
    const unsigned swap_evade_draw=rise_mount_handoff.owner==a&&rise_mount_handoff.area==area&&
        rise_mount_handoff.target_motion==motion&&
        rise_mount_handoff.source_motion==0x500+w_clip(W_SWAP_SHEATHED)->slot&&
        motion>=0x556&&motion<=0x559;
    if(!part&&authored&&joint==12&&
        ((rise_silk_attachment(a)&&!rise_sakura_motion(motion))||
         (swap_attachment(a,motion)&&!swap_evade_draw)||motion==0x524)){
        h->blending=0;
        return 1;
    }
    float t=(frame-h->started)/h->duration;
    if(t>=1){h->blending=0;return authored;}
    if(h->world_anchor){
        /* During the first evaluated frame the newly bound body can move
         * the joint twice. Rebase the outgoing pose onto the live joint
         * during the blend, following only the hunter's root translation. */
        float outgoing[16],local[7];
        for(unsigned i=0;i<16;++i)outgoing[i]=h->matrix[i];
        for(unsigned i=0;i<3;++i)outgoing[12+i]+=real(a,0x40+4*i)-h->root[i];
        if(rise_mount_local(a,joint,outgoing,local))
            for(unsigned i=0;i<7;++i)h->pose[i]=local[i];
    }
    t=t*t*(3-2*t);
    for(unsigned i=0;i<3;++i)out[i]=h->pose[i]+t*(out[i]-h->pose[i]);
    float sign,n=0,from_weight=1-t,to_weight=t;
    if(h->continuous_rotation){
        sign=rise_mount_rotation_sign(h->pose+3,out+4,h->relative_rotation);
        rise_mount_rotation_weights(h->relative_rotation,t,&from_weight,&to_weight);
    }else{
        float dot=0;
        for(unsigned i=0;i<4;++i)dot+=h->pose[i+3]*out[i+4];
        sign=dot<0?-1.f:1.f;
    }
    for(unsigned i=0;i<4;++i){
        out[i+4]=h->pose[i+3]*from_weight+sign*to_weight*out[i+4];
        n+=out[i+4]*out[i+4];
    }
    if(n>.001f){
        n=att_sqrt(n);
        for(unsigned i=0;i<4;++i)out[i+4]/=n;
    }
    return 1;
}
#endif
static unsigned holster_pose(void *a,void *o,unsigned ix,unsigned prior,float *out,u32 *joint,u32 *closed)
{
    float f=real(a,FRAME);
    if(u16(a,MOTION)!=0x5f6||!(f>=34&&f<90)){holster[ix].object=0;return 0;}
    *joint=word(o,0x13cc);*closed=1;
    if(*joint>=255)return 0;
    if(!holster[ix].object && prior && f<38){
        const float *p=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,*joint);
        const float *m=(const float *)((uptr)o+0xb0);
        if(!p)return 0;
        float rot[9],*v=holster[ix].pose;
        for(unsigned i=0;i<3;++i){
            float x=p[i*4],y=p[i*4+1],z=p[i*4+2],nn=x*x+y*y+z*z;
            if(!(nn>.01f&&nn<100))return 0;
            v[i]=(x*(m[12]-p[12])+y*(m[13]-p[13])+z*(m[14]-p[14]))/nn;
            for(unsigned j=0;j<3;++j)rot[i*3+j]=(x*m[j*4]+y*m[j*4+1]+z*m[j*4+2])/nn;
        }
        float *q=v+3,diag=rot[0]+rot[4]+rot[8];
        if(diag>0){float t=2*att_sqrt(1+diag);q[3]=t*.25f;q[0]=(rot[7]-rot[5])/t;q[1]=(rot[2]-rot[6])/t;q[2]=(rot[3]-rot[1])/t;}
        else {unsigned i=rot[0]>rot[4]?0:1;if(rot[8]>rot[i*3+i])i=2;unsigned j=(i+1)%3,k=(i+2)%3;
            float t=2*att_sqrt(1+rot[3*i+i]-rot[3*j+j]-rot[3*k+k]);if(!(t>.01f))return 0;
            q[i]=t*.25f;q[j]=(rot[3*i+j]+rot[3*j+i])/t;q[k]=(rot[3*i+k]+rot[3*k+i])/t;q[3]=(rot[3*k+j]-rot[3*j+k])/t;}
        holster[ix].object=o;holster[ix].owner=a;holster[ix].epoch=byte(a,AREA);holster[ix].last=f;
    }
    if(holster[ix].object!=o||holster[ix].owner!=a||holster[ix].epoch!=byte(a,AREA)||holster[ix].last>f)return 0;
    holster[ix].last=f;
    float t=(f-34)/34;if(t>1)t=1;t=t*t*(3-2*t);float *v=holster[ix].pose;
    unsigned rest=back_rest.owner==a&&back_rest.epoch==byte(a,AREA)&&back_rest.model==word(a,0x23a4);
    for(unsigned i=0;i<12;++i)out[i]=rest?back_rest.pose[i]:real(o,0x40+i*4);
    for(unsigned i=0;i<3;++i)out[i]=v[i]+t*(out[i]-v[i]);
    float dot=0,n=0;for(unsigned i=0;i<4;++i)dot+=v[3+i]*out[4+i];
    for(unsigned i=0;i<4;++i){out[4+i]=v[3+i]*(1-t)+(dot<0?-t:t)*out[4+i];n+=out[4+i]*out[4+i];}
    if(!(n>.001f))return 0;n=att_sqrt(n);for(unsigned i=0;i<4;++i)out[4+i]/=n;
    return 1;
}
static u32 preview_placement(void *object,u32 owner,u32 role,u32 flags)
{
#if ML_WORLD_STYLE_ENHANCED
    /* Some GU weapon models register their folded sheath with placement
     * role 25. The native gait fallback may still replace its local scale. */
    const unsigned folded_sheath=role==25&&owner>=0x08000000u&&local_guild((void *)(uptr)owner)&&
        word((void *)(uptr)owner,0x23a4)==(u32)(uptr)object;
#else
    const unsigned folded_sheath=0;
#endif
#if ML_WORLD_STYLE_ENHANCED
    float prior_mount[16],prior_local[12];
    if(role==9)for(unsigned i=0;i<12;++i)prior_local[i]=real(object,0x40+4*i);
    if(role==9||role==10)
        for(unsigned i=0;i<16;++i)prior_mount[i]=real(object,0xb0+4*i);
#endif
    unsigned ix=role==10||folded_sheath?1:0;
    unsigned prior=attachment_native[ix].active&&attachment_native[ix].object==(u32)(uptr)object&&attachment_native[ix].owner==owner;
    if((role==9||role==10||folded_sheath)&&attachment_native[ix].active){
        if(attachment_native[ix].object==(u32)(uptr)object&&attachment_native[ix].owner==owner){
            for(unsigned i=0;i<12;++i)put(object,0x40+4*i,attachment_native[ix].pose[i]);
            put(object,0x13c8,attachment_native[ix].previous);
            put(object,0x13cc,attachment_native[ix].joint);
            put(object,0x13d4,attachment_native[ix].kind);
            put(object,0x1408,attachment_native[ix].cache);
        }
        attachment_native[ix].active=0;
    }
    u32 result=original_placement(object,owner,role,flags);
    void *a=(void *)(uptr)owner;float pose[12];u32 joint,closed;
    unsigned kind;
#if ML_WORLD_STYLE_ENHANCED
    if(folded_sheath){
        joint=word(object,0x13cc);
        if(!rise_folded_gait_scale(a,object,1,u16(a,MOTION),joint,pose+8))return result;
        for(unsigned i=0;i<8;++i)pose[i]=real(object,0x40+4*i);
        pose[11]=real(object,0x6c);
        kind=word(object,0x13d4);
        goto apply_pose;
    }
#endif
    if((role!=9&&role!=10)||!local_guild(a))return result;
#if ML_WORLD_STYLE_ENHANCED
    const unsigned body_slot=u16(a,MOTION)-0x500;
    const unsigned action=u16(a,ACTION);
    if(role==9&&((u16(a,STATE)==1&&(action==6||action==13||action==14)&&
       body_slot>=RISE_ROLL_LEFT_SLOT&&body_slot<=RISE_ROLL_BACK_SLOT)||
       (u16(a,STATE)==16&&(action==w_action(W_BIG)||action==w_action(W_SHEATHE)||
        (body_slot==46&&action==67)||
        (action==w_action(W_SCROLL_SWAP)&&(body_slot==w_clip(W_SWAP_SPIRIT_START)->slot||
         body_slot==w_clip(W_SWAP_UPPER_START)->slot))))))
        ml_ls_evade_departure_pose(owner,0x500+body_slot);
#endif
    if(role==10&&word(object,0x13cc)==2&&word(object,0x13d4)==2&&word(object,0x1408)&&
#if ML_WORLD_STYLE_ENHANCED
       !sacred_attachment(a,u16(a,MOTION))&&!draw_double_attachment(a,u16(a,MOTION))&&
#endif
       (u16(a,MOTION)>>8!=5||u16(a,MOTION)<0x5e0)){
        back_rest.owner=a;back_rest.epoch=byte(a,AREA);back_rest.model=(u32)(uptr)object;
        for(unsigned i=0;i<12;++i)back_rest.pose[i]=real(object,0x40+4*i);
    }
#if ML_WORLD_STYLE_ENHANCED
    static struct {void *owner,*model;unsigned area,motion;float initial[3];} iai_scale;
    const unsigned raw_motion=u16(a,MOTION);
    const unsigned sakura_end=raw_motion==0x500+w_clip(W_SAKURA_END)->slot;
    const unsigned draw_double=draw_double_attachment(a,raw_motion)!=0;
    const unsigned swap_draw_scale=(raw_motion==0x500+WORLD_DRAW_DOUBLE_SLOT||
        (raw_motion>=0x556&&raw_motion<=0x559))&&
        rise_mount_handoff.owner==a&&rise_mount_handoff.area==byte(a,AREA)&&
        rise_mount_handoff.target_motion==raw_motion&&
        rise_mount_handoff.source_motion==0x500+w_clip(W_SWAP_SHEATHED)->slot;
    const unsigned iai_entry=sakura_end||draw_double||swap_draw_scale||raw_motion==0x51e||raw_motion==0x5e6||
        (raw_motion>=0x5ee&&raw_motion<=0x5f2);
    if(role==9){
        if(!iai_entry)iai_scale.owner=0;
        else if(iai_scale.owner!=a||iai_scale.model!=object||iai_scale.area!=byte(a,AREA)||
                iai_scale.motion!=raw_motion){
            iai_scale.owner=a;iai_scale.model=object;iai_scale.area=byte(a,AREA);iai_scale.motion=raw_motion;
            for(unsigned i=0;i<3;++i)iai_scale.initial[i]=prior_local[8+i];
        }
    }
#endif
    unsigned authored=attachment_pose(a,role,pose,&joint,&closed);
    if(authored)holster[ix].object=0;
    else authored=holster_pose(a,object,ix,prior,pose,&joint,&closed);
    kind=authored?(role==10||closed?2:1):word(object,0x13d4);
#if ML_WORLD_STYLE_ENHANCED
    {
        if(!authored){
            joint=word(object,0x13cc);closed=0;
            for(unsigned i=0;i<12;++i)pose[i]=real(object,0x40+4*i);
        }
        const unsigned rest=back_rest.owner==a&&back_rest.epoch==byte(a,AREA)&&
            back_rest.model==(u32)(uptr)object;
        if(role==10&&authored&&
           (rise_iai_scabbard_motion(u16(a,MOTION))||rise_sacred_mount_motion(u16(a,MOTION))))
            for(unsigned i=8;i<=10;++i)pose[i]=rest?back_rest.pose[i]:real(object,0x40+4*i);
        /* The final Iai stow can reach the native back joint after F38.
         * Seat the weapon as a pair even when holster_pose missed its sample. */
        const unsigned iai_stowed=raw_motion==0x5f6&&!(byte(a,DRAWN)&1)&&
            real(a,FRAME)>=34.f&&joint==2;
        unsigned carry=iai_stowed||rise_carry_closed(a,raw_motion);
        unsigned carried=role==9&&carry;
        /* Blade placement runs first. Blend the folded pair to the model's
         * native back rest once, then give the sheath this frame's blade pose. */
        void *sheath=(void *)(uptr)word(a,0x23a4);
        const unsigned paired=carry&&sheath&&back_rest.owner==a&&
            back_rest.epoch==byte(a,AREA)&&back_rest.model==(u32)(uptr)sheath&&
            word(sheath,0x13cc)==2;
        if(paired&&carried){
            for(unsigned i=0;i<12;++i)pose[i]=back_rest.pose[i];
            joint=2;kind=2;
        }
        unsigned apply=rise_blend_mount(a,object,ix,joint,authored,prior_mount,prior_local,pose);
        if(paired&&role==10&&!sakura_end){
            void *blade=(void *)(uptr)word(a,0x23a0);
            if(blade&&word(blade,0x30)==owner&&word(blade,0x13cc)==2){
                for(unsigned i=0;i<12;++i)pose[i]=real(blade,0x40+4*i);
                joint=2;kind=2;apply=1;
            }
        }
        float folded_scale[3];
        const unsigned preserve_scale=rise_folded_gait_scale(a,object,ix,raw_motion,joint,folded_scale);
        if(!apply&&!carried&&!preserve_scale)return result;
        if(!paired&&role==9&&(carried||closed)){
            if(sheath&&word(sheath,0x30)==owner){
                for(unsigned i=8;i<=10;++i)pose[i]=real(sheath,0x40+4*i);
                if(carried&&word(sheath,0x13cc)==2){
                    for(unsigned i=0;i<8;++i)pose[i]=real(sheath,0x40+4*i);
                    joint=2;kind=2;
                }
            }else if(!apply&&!preserve_scale)return result;
        }
        if(role==9&&iai_entry&&(authored||(sakura_end&&carried))){
            float t=(real(a,FRAME)-(sakura_end?RISE_SAKURA_SHEATH:0.f))/
                (draw_double?RISE_DRAW_DOUBLE_OPEN:6.f);
            if(t>=0&&t<1){
                t=t*t*(3.f-2.f*t);
                for(unsigned i=0;i<3;++i){
                    float target=draw_double?1.f:pose[8+i];
                    pose[8+i]=iai_scale.initial[i]+t*(target-iai_scale.initial[i]);
                }
            }
        }
        if(preserve_scale)for(unsigned i=0;i<3;++i)pose[8+i]=folded_scale[i];
    }
#else
    if(!authored)return result;
#endif
#if ML_WORLD_STYLE_ENHANCED
apply_pose:
#endif
    attachment_native[ix].object=(u32)(uptr)object;attachment_native[ix].owner=owner;
    for(unsigned i=0;i<12;++i)attachment_native[ix].pose[i]=word(object,0x40+4*i);
    attachment_native[ix].previous=word(object,0x13c8);
    attachment_native[ix].joint=word(object,0x13cc);
    attachment_native[ix].kind=word(object,0x13d4);
    attachment_native[ix].cache=word(object,0x1408);attachment_native[ix].active=1;
    for(u32 i=0;i<12;++i)*(float *)((uptr)object+0x40+4*i)=pose[i];
    put(object,0x13c8,word(object,0x13cc));put(object,0x13cc,joint);
    put(object,0x13d4,kind);put(object,0x1408,0);
    ((void (*)(void *,void *,u32))(*(uptr **)object)[0x48/4])(object,a,joint);
    /* The outer native update still owns weapon animation, visibility,
     * matrix evaluation and its base update. Never run those twice. */
    return result;
}
#if ML_WORLD_STYLE_ENHANCED
#include "rise_blade_model.inc"
#endif
static u32 preview_equipment_motion(void *object,u32 owner,u32 c,u32 d)
{
    void *a=(void *)(uptr)owner;
    if(word(object,0x13d0)==9&&local_guild(a)){
        float frame=real(a,FRAME);
#if ML_WORLD_STYLE_ENHANCED
        if(rise_blade_model(a,object,frame))return 0;
#else
        unsigned motion=u16(a,MOTION);
        if((motion>>8)==5&&frame>=0&&frame<10000)
        for(unsigned i=0;i<sizeof(ml_attachment_clips)/sizeof(*ml_attachment_clips);++i){
            const MLAttachmentClip *clip=ml_attachment_clips+i;
            if(clip->slot!=motion-0x500)continue;
            unsigned n=(unsigned)frame;if(n>=clip->frames)n=clip->frames-1;
            int source=ml_attachment_weapon_motion[clip->offset+n];
            if(source<0||source>3)break;
            unsigned target=source<2?(unsigned)source:220u+(unsigned)source-2u;
            if(!((u32 (*)(void *,u32))(main_base+0x953b10))(object,target))break;
            /* Native fallback keeps a second layer101 (drawn pose). Leaving
             * it active overrides our blade scale even when layer0 advances.
             * Match native308d10's missing-secondary handling for private clips;
             * ordinary body motion will restore its own secondary layer. */
            if(u16(object,0x5f4)!=0xffffu)
                ((NativeLayer)(main_base+0x954640))(object,1,0xffffu,0,0,0,1);
            unsigned body=5000u+clip->slot;
            if(source>=2||u16(object,MOTION)!=target||word(object,0x13c4)!=body){
                float age=source<2?0:(float)ml_attachment_weapon_age[clip->offset+n]+frame-(float)n;
                if(age>10)age=10;
                if(u16(object,MOTION)!=target||word(object,0x13c4)!=body)
                    ((NativeLayer)(main_base+0x954640))(object,0,target,0,0,age,1);
                /* Native308bf4 synchronizes a weapon by writing requested
                 * frame4fc and setting4bc bit4, retaining normal rate1.
                 * Source306[73,80) and307..311[0,8) have body/weapon rate1. */
                if(source>=2){
                    *(float *)((uptr)object+0x4fc)=age;
                    put(object,0x4bc,word(object,0x4bc)|0x10u);
                }
            }
            put(object,0x13c4,body);
            return 0;
        }
#endif
    }
    return original_equipment_motion(object,owner,c,d);
}
#endif
static u32 preview_equipment(void *object,u32 b,u32 c,u32 d)
{
    void *a=(void *)(uptr)word(object,0x30);u32 role=word(object,0x13d0);
    if((role!=9&&role!=10)||!local_guild(a))return original_equipment(object,b,c,d);
    u32 result=original_equipment(object,b,c,d);
#if ML_WORLD_COMBAT
    return result; /* Combat builds do not need per-bone preview telemetry. */
#else
    static void *objects[2];static u32 motions[2],bins[2];
    u32 ix=role-9,motion=u16(a,MOTION);float frame=real(a,FRAME);
    if((motion>>8)!=5||!(frame>=0&&frame<10000))return result;
    if(motion==0x501&&frame>=1)return result;
    u32 bin=(u32)frame/32;
    if(objects[ix]==object&&motions[ix]==motion&&bins[ix]==bin)return result;
    objects[ix]=object;motions[ix]=motion;bins[ix]=bin;
    log_event("equip_state",(u32)(uptr)object,role,motion,word(object,0x13cc));
    log_event("equip_clock",(u32)(uptr)object,word(a,FRAME),word(object,0x13d4),(u32)(uptr)a);
    log_event("equip_motion",(u32)(uptr)object,word(object,0x4b4),word(object,0x500),word(object,0x110));
    for(u32 i=0;i<4;++i)
        log_event("equip_pose",(u32)(uptr)object,word(object,0x40+i*12),word(object,0x44+i*12),word(object,0x48+i*12));
    if(motion==0x5e6&&bin==3){
        const void *parent=((const void *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,word(object,0x13cc));
        if(parent)for(u32 i=0;i<4;++i)
            log_event("equip_parent",(u32)(uptr)object,word(parent,i*16),word(parent,i*16+4),word(parent,i*16+8));
        log_event("equip_actor",(u32)(uptr)object,word(a,0x40),word(a,0x44),word(a,0x48));
    }
    return result;
#endif
}
#endif
static MLObservation observe(void *a,unsigned direction)
{
    MLObservation o={0};o.actor=(u32)(uptr)a;
    o.epoch=byte(a,AREA);o.sample_sequence=sample_sequence;
    o.bind_generation=a==bind_actor?bind_generation:0;
    o.native_action=u16(a,ACTION);o.motion=u16(a,MOTION);o.phase=byte(a,5);
    o.held=held;o.gauge=word(a,0x2780);o.heading=u16(a,HEADING);o.input_heading=o.heading;
    o.animation_frame=real(a,FRAME);o.simulation_delta=real(a,0x1c);
    /* Native thrust f_139a5fc calls f_b50bcc(actor+0x4b0): byte6 bit2. */
    o.motion_finished=(byte(a,0x4b6)>>2)&1;
    o.magnitude=(unsigned)(int)(int16_t)u16(a,0x1410);
    if(o.magnitude>128)o.magnitude=0;
    o.eligible=pad_valid&&u16(a,STATE)==16&&(byte(a,DRAWN)&1)&&
        (int16_t)u16(a,HP)>0&&!(word(a,AIR)&0x400);
    if(direction&&o.magnitude>=50){
        u32 target=word(a,TARGET);
        ((void (*)(void *))(main_base+0x27f678))(a);
        o.input_heading=u16(a,TARGET);put(a,TARGET,target);
    }
    return o;
}
#if ML_WORLD_COMBAT
#if ML_WORLD_STYLE_ENHANCED
static unsigned rise_step_kind(void *actor);
static const struct LsEvadeStep *rise_evade_step(void *actor,unsigned *direction);
static unsigned rise_moving_sheathe_bound(void *actor);
static unsigned rise_ledge_air(void *actor);
static unsigned rise_ledge_landing(void *actor);
static void rise_ledge_update(void *actor);
static void rise_air_spirit_contact(void *actor);
static unsigned rise_air_spirit_prepare_floor(void *actor);
static void rise_air_spirit_carry_shapes(void);
static unsigned rise_jump_slash_ready(void *actor);
#if ML_WORLD_INPUT_VM
static unsigned rise_air_spirit_bound(void *actor);
static unsigned rise_air_spirit_landing(void *actor);
static unsigned rise_jump_slash_airborne(void *actor);
static void rise_jump_slash_contact(void *actor);
static void rise_jump_slash_carry_shapes(void);
static void rise_jump_slash_hit_step(void *actor);
static unsigned rise_jump_slash_gauge_hit(void *actor);
static struct {void *actor;unsigned area,bind;float strike_at;} rise_jump_slash_landing;
#else
static unsigned rise_air_spirit_landing(void *actor){(void)actor;return 0;}
#endif
typedef unsigned (__attribute__((pcs("aapcs-vfp"))) *JumpLandCheck)(void *,void *,float);
static JumpLandCheck rise_original_jump_land_check;
static unsigned __attribute__((pcs("aapcs-vfp"))) rise_jump_land_check(void *a,void *point,float height);
static unsigned rise_jump_slash_ready(void *actor)
{
    if(!rise_original_jump_land_check)return 0;
    const void *resource=(const void *)(uptr)word(actor,0x3198);
    const void *hdp=resource?(const void *)(uptr)word(resource,0x64):0;
    const void *motion=(const void *)(uptr)word(actor,0xf18);
    const void *bank=motion?(const void *)(uptr)word(motion,0x64):0;
    return hdp&&word(hdp,0)==0x00504448&&word(hdp,8)>RISE_JUMP_SLASH_HDP_ROW&&
        bank&&u16(bank,6)>LS_FIELD_JUMP_LAND&&word(bank,8+4*LS_FIELD_JUMP)&&word(bank,8+4*LS_FIELD_JUMP_LAND);
}
#endif
#include "world_adapter.inc"
#if ML_WORLD_STYLE_ENHANCED
#include "rise_travel.inc"
#include "std_core_exit.inc"
#endif
#if ML_WORLD_INPUT_VM
static u32 world_spirit_request(void *a,u32 state,u32 action,u32 flags)
{
    unsigned current=u16(a,ACTION);
    unsigned fade_third=ML_WORLD_STYLE_ENHANCED&&action==50&&(current==48||current==49);
    unsigned spirit=action==16||action==17||action==18||action==19||
        action==23||action==24||action==26||action==27||action==30||fade_third;
    if(state!=16||u16(a,STATE)!=16||current==action||!spirit||!(flags&0x9000)||
       !(w_private(16,current)||w_guild_source(16,current,u16(a,MOTION))))
        return original_request(a,state,action,flags);

    MLObservation aim=observe(a,1);
#if ML_WORLD_STYLE_ENHANCED
    /* Native offers that skip directly to III use their own input windows.
     * Keep those windows, including the added upper-slash insertion. */
    if(world_book_divides(world_settings_active,world_scroll.blue)&&
       (action==26||action==27||fade_third)&&!w_spirit_two(16,current,aim.motion)&&
       aim.eligible&&world_ready(a)&&(held==ML_R||!held)){
        world_dividing.actor=a;
        world_dividing.slot=aim.magnitude>=50?WORLD_DIVIDING_STEP_SLOT:WORLD_DIVIDING_STILL_SLOT;
        if(aim.magnitude>=50){
            put(a,HEADING,aim.input_heading);
            put(a,TARGET,aim.input_heading);
        }
        u32 result=original_request(a,16,WORLD_DIVIDING_REQUEST,0);
        log_event("world_scroll_native_iii",aim.actor,current,action,world_dividing.slot);
        return result;
    }
#endif
    u32 result=original_request(a,state,action,flags);
    if(aim.eligible&&aim.magnitude>=50&&u16(a,STATE)==state&&u16(a,ACTION)==action){
        // Extend the aim on entry. The native actor still turns toward the target.
        const int max_turn=8192; // 45 degrees on the native 16-bit heading circle.
        int delta=ml_heading_delta(aim.input_heading,aim.heading);
        if(delta>max_turn)delta=max_turn;
        if(delta< -max_turn)delta= -max_turn;
        put(a,TARGET,(aim.heading+delta)&65535u);
        log_event("world_spirit_aim",aim.actor,action,aim.heading,(aim.heading+delta)&65535u);
    }
    return result;
}
#endif
#endif
static u32 request_hook(void *a,u32 state,u32 action,u32 flags)
{
    if(!local_guild(a))return original_request(a,state,action,flags);
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    extern unsigned ml_ls_common_field_request(void *,u32,u32,u32,NativeCall,u32 *);
    u32 field_result;
    if(!submitting && ml_ls_common_field_request(a,state,action,flags,original_request,&field_result))return field_result;
    if(state==0x4000 || (state==16 && ((action>=51&&action<=62)||action==90||action==91)))return 0;
#endif
    if(submitting){
#if ML_WORLD_COMBAT && ML_WORLD_INPUT_VM
        return world_spirit_request(a,state,action,flags);
#else
        return original_request(a,state,action,flags);
#endif
    }
    /* Requests can precede the post-poll hook. Refresh bits without adding
     * another simulation sample or advancing any buffered-key timer. */
    ml_pad_read();
#if ML_WORLD_COMBAT
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
    unsigned current_state=u16(a,STATE);
    world_refresh_settings(a);
    /* GU has already accepted draw-X when walk, run or dash requests 16:3.
     * The gait can defer that request until after a short tap is released. */
    unsigned moving_draw=current_state==2&&u16(a,ACTION)<=2;
    if(world_book_double_draw(world_settings_active,world_scroll.blue)&&
       state==16&&action==3&&(moving_draw||held==ML_X)&&!world.move&&
       world.actor==(u32)(uptr)a&&world.epoch==byte(a,AREA)&&
       (current_state==1||current_state==2)&&!(byte(a,DRAWN)&1)&&
       (int16_t)u16(a,HP)>0&&!(word(a,AIR)&0x400)&&world_ready(a)){
        WObservation o={.base=observe(a,1),.state=current_state,.blue_scroll=world_scroll.blue,
                        .setting_changes=world_settings_active};
        o.rank=((unsigned (*)(void *))(main_base+0x119ed80))(a);
        WDecision d=w_draw_double(&world,&o);
        world_commit(a,d);w_input_finish(&world,&o,d);
        world_bind_pending(a,o.base.magnitude);
        return 0;
    }
#endif
    if(world_request(a,state,action,flags))return 0;
#if ML_WORLD_STYLE_ENHANCED
    extern void ml_ls_common_roll_request(void *,u32,u32);
    ml_ls_common_roll_request(a,state,action);
#endif
    if(state==1&&(action==6||action==13||action==14)&&(held&ML_B)&&!(held&ML_R)){
        MLObservation roll=observe(a,1);
#if ML_WORLD_STYLE_ENHANCED
        if((byte(a,DRAWN)&1)&&!(word(a,AIR)&0x400)&&local_guild(a)){
            unsigned slot=w_rise_roll_slot(&roll);
            unsigned facing=slot==RISE_ROLL_FRONT_SLOT&&roll.magnitude>=50?roll.input_heading:roll.heading;
            world_back_roll_arm(a,facing,facing,slot,0,0);
        }
#else
        if(roll.eligible&&world_attack_back(&roll))world_back_roll_arm(a,roll.heading,roll.heading,WORLD_BACK_ROLL_SLOT,0,0);
#endif
    }
#if ML_WORLD_INPUT_VM
    return world_spirit_request(a,state,action,flags);
#endif
#endif
    MLObservation o=observe(a,0);
    if(o.eligible&&o.native_action==4&&o.motion==0x569&&state==16&&
       ((action>=8&&action<=14)||action==28||action==29))
        log_event("native_fade_offer",o.actor,action,(u32)o.animation_frame,word(a,0x2514));
    if(ml_should_filter(&controller,&o,state,action))return 0;
    /* No decisions, input consumption or delayed native requests here. */
    ml_reset(&controller);
    return original_request(a,state,action,flags);
}
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
/* GU resolves the pose again while evaluating the skeleton. Keep the private
 * motion ID on the native actor and translate it when checking combo windows. */
#include "rise_ls_field_bind.inc"
static unsigned rise_ground_motion(void *actor, unsigned motion)
{
    unsigned slot;
    switch(motion){
#define RISE_GROUND(source, native, private_slot) case 5000u + native: slot=private_slot; break;
#include "rise_ground_slots.inc"
#undef RISE_GROUND
    case 5186: slot=46; break;
    default: return motion;
    }
    if(!local_guild(actor))return motion;
    unsigned state=u16(actor,STATE), action=u16(actor,ACTION);
    if(motion!=5001u && (state!=16 ||
       !(w_guild_attack(action)||action==41||action==67||w_round_recovery(state,action,0x500+motion-5000))))
        return motion;
    void *resource=(void *)(uptr)word(actor,0xf18);
    void *bank=resource?(void *)(uptr)word(resource,0x64):0;
    if(!bank || u16(bank,6)<=slot || !word(bank,8+4*slot))return motion;
    return 5000u+slot;
}
#endif
static uptr __attribute__((pcs("aapcs-vfp"))) layer_hook(void *a,u32 layer,u32 motion,u32 flags,float blend,float start,float speed)
{
    unsigned round_continuation=0;
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    unsigned mark_thrust_source=0;
#endif
#if ML_WORLD_COMBAT
    if(layer==0&&motion!=0xffffu&&motion!=5000u+WORLD_BACK_ROLL_SLOT)
        world_back_roll_end(a);
    if(layer==0&&local_guild(a)){
        unsigned roll=world_back_roll_bind(a,motion);
        if(roll){
            motion=roll;
#if ML_WORLD_STYLE_ENHANCED
            unsigned previous=*(const uint16_t *)((uptr)a+MOTION);
            if(world_back_roll_pending.blend>2){
                flags|=0x81u;
                blend=world_back_roll_pending.blend-2;
            }else if(previous==0x524||rise_silk_recovery_motion(previous)||ml_ls_drawn_motion((u32)(uptr)a,previous)){
                flags|=0x81u;
                blend=8;
            }
#endif
        }
    }
#endif
#if ML_ANIMATION_PREVIEW
    /* Disposable visual experiment only. Never enabled in the normal build.
     * The native thrust handler is used as a playback host, not a combat
     * implementation. Only use with the matching event-free preview ARC. */
    static u32 preview_index;
    static const u32 preview_slots[]={224,225,226,227,228,229,230,238,239,240,241,242,243,244,245};
    if(layer==0&&motion!=0xffffu&&local_guild(a)){
        log_event("preview_layer_input",(u32)(uptr)a,motion,u16(a,ACTION),flags);
        if(motion==5105u&&u16(a,ACTION)==4){
            u32 slot=preview_slots[preview_index%15];
            void *resource=(void *)(uptr)word(a,0xf04+5*4);
            u32 bank=resource?word(resource,0x64):0;
            if(bank&&word((void *)(uptr)bank,0)==0x00544d4c&&
               u16((void *)(uptr)bank,6)>slot&&word((void *)(uptr)bank,8+4*slot)){
                motion=5000u+slot;++preview_index;blend=0;
                log_event("preview_bind",(u32)(uptr)a,slot,preview_index,motion);
            }
        }
    }
#endif
#if ML_WORLD_COMBAT
    if(!layer && world_idle_actor==a && motion!=0xffffu){
        world_idle_actor=0;
        if(world_idle_epoch==byte(a,AREA)&&u16(a,MOTION)==world_idle_motion){
            log_event("world_idle_bind",(u32)(uptr)a,motion,flags,(u32)blend);
            if(motion==5001u && blend<8){flags|=0x81u;blend=8;}
#if ML_WORLD_STYLE_ENHANCED
            if(motion==5001u&&rise_silk_recovery_motion(world_idle_motion))blend=10;
            if(motion==1u&&(world_idle_motion==0x500+w_clip(W_SAKURA_END)->slot||
                            world_idle_motion==0x500+w_clip(W_SWAP_SHEATHED)->slot)){
                flags|=0x81u;
                blend=10;
            }
#endif
        }
    }
#if ML_WORLD_STYLE_ENHANCED
    if(!layer){
        unsigned current=u16(a,MOTION);
        unsigned rise_attack=(current>=0x500+WORLD_SACRED_FIRST_SLOT&&current<=0x500+WORLD_DRAW_DOUBLE_SLOT)||
            (current>=0x500+WORLD_SACRED_STEP_FIRST_SLOT&&current<=0x500+WORLD_SACRED_STEP_LAST_SLOT)||
            (current>=0x500+WORLD_SWAP_FIRST_SLOT&&current<=0x500+WORLD_SWAP_LAST_SLOT);
        if((motion==5001u||motion==1u)&&(rise_attack||current==WORLD_RISE_SHEATHE_MOTION)&&local_guild(a)){
            /* Finish the pose blend at its current world position. GU's
             * default idle bind keeps applying the outgoing root track. */
            flags|=0x81u;
            if(blend<8)blend=8;
            log_event("world_rise_idle",(u32)(uptr)a,current,motion,(u32)real(a,FRAME));
        }
        motion=world_iai_put_away_layer(a,motion,&flags,&blend);
        if(world_dividing.actor==a&&motion!=0xffffu){
            if(motion==5000u+WORLD_DIVIDING_MOTION-0x500&&local_guild(a)){
                unsigned slot=world_dividing.slot;
                void *resource=(void *)(uptr)word(a,0xf04+5*4);
                uptr bank=resource?word(resource,0x64):0;
                if(bank&&u16((void *)bank,6)>slot&&word((void *)bank,8+4*slot))
                    motion=5000u+slot;
            }
            world_dividing.actor=0;
        }
    }
#endif
#endif
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    if(!layer){
        const unsigned from=*(const uint16_t *)((uptr)a+MOTION);
        const unsigned raw_round=from==0x500+WORLD_ROUND_SLOT;
        if((motion==5003||motion==5009||motion==5000+WORLD_RISE_SHEATHE_SLOT)&&local_guild(a)&&
           rise_normal_sheathe(a,0x500+motion-5000))speed=WORLD_RISE_QUICK_SHEATHE_3;
        if(local_guild(a))ml_ls_common_motion(a,&motion,&flags,&blend,&start,&speed);
        motion=rise_ground_motion(a,rise_field_motion(a,motion,start));
        if(rise_air_spirit_field_motion(0x500+motion-5000)&&
           from!=0x500+motion-5000&&local_guild(a)&&
           (u16(a,ACTION)==76||(u16(a,ACTION)==42&&rise_travel_attack_owned(a)))){
            flags=(flags|0x81u)&~4u; /* Use the LMT falling loop point. */
            blend=8.f;
            unsigned travel_spirit=u16(a,ACTION)==42;
            rise_capture_mount(a,0x500+motion-5000,1,start,travel_spirit?5.f:10.f);
            if(travel_spirit){
                /* Preserve the last evaluated flight pose through the handoff. */
                if(ml_ls_evade_step_pose((u32)(uptr)a,0x500+motion-5000,start,10.f,0))blend=0;
                *(unsigned char *)((uptr)a+0x2505)=2;
                *(unsigned char *)((uptr)a+0x2ed3)=1;
            }
        }
        if(motion==1011&&from!=0x10b&&u16(a,STATE)==64&&u16(a,ACTION)==12&&
           (byte(a,DRAWN)&1)&&local_guild(a)){
            /* The drawn blade moves from the hand to the back during
             * this reaction. Let the mounts follow the outgoing pose. */
            rise_capture_mount(a,0x10b,1,start,8.f);
        }
        if(motion==1018&&from!=0x112&&u16(a,STATE)==64&&u16(a,ACTION)==17&&
           (byte(a,DRAWN)&1)&&local_guild(a)){
            /* Wind changes the model basis at the same time it displaces the root. */
            rise_capture_mount_at_root(a,0x112,1,start,8.f,1);
            ml_ls_evade_step_pose((u32)(uptr)a,0x112,start,8.f,0);
        }
        if(motion>=1008&&motion<=1028&&u16(a,STATE)==64&&(byte(a,DRAWN)&1)&&local_guild(a)){
            const unsigned action=u16(a,ACTION);
            const unsigned heavy=action==5&&((motion==1008&&from>=0x500)||(motion==1009&&from==0x108));
            const unsigned stand=action==120&&motion==1016&&from==0x109;
            const unsigned fall=action==25&&motion==1028&&from==0x105;
            /* Keep the evaluated weapon mounts while GU advances the reaction. */
            if(heavy||stand||fall)rise_capture_mount(a,0x100+motion-1000,1,start,8.f);
        }
        if(motion==1026&&from==0x112&&u16(a,STATE)==64&&u16(a,ACTION)==17&&
           (byte(a,DRAWN)&1)&&local_guild(a)){
            const uptr resource=word(a,0xf18);
            const uptr bank=resource?word((const void *)resource,0x64):0;
            if(world_silk_slot_ready(bank,LS_WIND_RECOVERY,LS_WIND_RECOVERY_FRAMES)){
                unsigned alias=ml_ls_private_motion((u32)(uptr)a,LS_WIND_RECOVERY);
                motion=5000+alias;
                start=15.f;
                flags|=0x81u;
                blend=18.f;
                rise_capture_mount_at_root(a,0x500+alias,1,start,20.f,1);
                if(ml_ls_evade_step_pose((u32)(uptr)a,0x500+alias,start,20.f,0))blend=0;
            }
        }
        if(motion==5032&&local_guild(a)){
            if(ml_ls_motion_source_slot((u32)(uptr)a,from)==LS_WIND_RECOVERY){
                flags|=0x81u;
                blend=8.f;
                rise_capture_mount_at_root(a,0x520,1,start,10.f,1);
                if(ml_ls_evade_step_pose((u32)(uptr)a,0x520,start,10.f,0))blend=0;
            }else if(rise_stand_to_drawn_idle(from,0x520)){
                /* The idle bind can replace the stand-up mounts before
                 * the equipment update has sampled the old pose. */
                rise_capture_mount(a,0x520,1,start,(from==0x10c||from==0x110)?8.f:6.f);
            }
        }
        if(local_guild(a)&&ls_evade_step_row(ml_ls_motion_source_slot((u32)(uptr)a,from))){
            const unsigned target=(motion==5032||motion==5000+LS_FIELD_WALK||motion==5008||motion==5010||motion==5000)?
                0x500+motion-5000:0;
            if(target){
                float fade=motion==5032?10.f:blend+2.f;
                rise_capture_mount_at_root(a,target,1,start,fade,1);
                /* Preserve the evaluated stance through the final turning
                 * update, then give the captured pose the only blend. */
                if(ml_ls_evade_step_pose((u32)(uptr)a,target,start,fade,0))blend=0;
            }
        }
        if(raw_round&&motion==5000+WORLD_ROUND_SLOT&&bind_actor==a&&
           w_round_recovery(u16(a,STATE),u16(a,ACTION),WORLD_ROUND_MOTION)&&start>=real(a,FRAME))
            round_continuation=1; /* Same source clock, including existing event cursors. */
        if(raw_round&&motion!=0xffffu&&u16(a,STATE)==2&&u16(a,ACTION)<=1&&local_guild(a)){
            flags|=0x81u;
            blend=28;
        }
        if((motion==5036||motion==5037)&&local_guild(a)&&
           rise_kick_landing_motion(*(const uint16_t *)((uptr)a+MOTION))){
            /* Kick recovery enters MOT104/105 at F0 with a ten-frame
             * body blend, independent of the older GU combo start. */
            flags|=0x81u;
            blend=8;
            start=0;
            rise_capture_mount(a,0x500+motion-5000,1,start,10.f);
        }
        if(world_silk_native.actor==a&&motion!=0xffffu){
            if(world_silk_native.area==byte(a,AREA)&&world_silk_native.from==u16(a,MOTION)&&
               motion==5000+world_silk_native.slot&&local_guild(a)){
                if(world_silk_native.preserve_heading){
                    put(a,HEADING,world_silk_native.heading);
                    put(a,TARGET,world_silk_native.heading);
                }
                flags|=0x81u;
                blend=world_silk_native.blend>2?world_silk_native.blend-2:world_silk_native.blend;
                start=world_silk_native.start;
                mark_thrust_source=world_silk_native.source;
                log_event("rise_silk_native",(u32)(uptr)a,motion,(u32)start,u16(a,ACTION));
            }
            world_silk_native.actor=0;
        }
        if((motion==5033||motion==5115)&&u16(a,STATE)==16&&local_guild(a)){
            unsigned previous=*(const uint16_t *)((uptr)a+MOTION);
            unsigned action=u16(a,ACTION);
            /* Keep the sheathed mounts through the moving draw startup. */
            if(motion==5115&&action==3&&start==0.f&&ml_ls_sheathed_gait((u32)(uptr)a,previous))
                rise_capture_mount(a,0x573,1,start,0);
            /* Native idle and moving draw join the overhead slash after F0. */
            if(motion==5033&&((previous==0x520&&action==0&&start==10.f)||
               (previous==0x573&&action==3&&start==48.f)))
                rise_capture_mount(a,0x521,1,start,0);
        }
    }
#endif
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    if(!layer){
        extern unsigned ml_ls_common_landing_pose(u32 actor);
        extern unsigned ml_ls_common_landing_turn(u32 actor,unsigned motion);
        extern unsigned ml_ls_common_natural_binding(u32 actor,unsigned motion);
        const unsigned spirit=motion==5000+LS_FIELD_SPIRIT_DRAW;
        const unsigned ready=motion==5000+LS_FIELD_DRAW&&u16(a,STATE)==1&&u16(a,ACTION)==1;
        const unsigned from_landing=(spirit||ready)&&ml_ls_common_landing_pose((u32)(uptr)a);
        if(spirit)motion=5000+ml_ls_private_motion((u32)(uptr)a,LS_FIELD_SPIRIT_DRAW);
        if(from_landing&&local_guild(a)){
            flags|=0x81u;
            blend=8.f;
            rise_capture_mount(a,0x500+motion-5000,1,start,10.f);
        }
        /* The source snaps the body into its turn. Keep the sheathed mounts
         * continuous across GU's separate equipment update. */
        if(local_guild(a)&&ml_ls_common_landing_turn((u32)(uptr)a,motion))
            rise_capture_mount(a,0x500+motion-5000,1,start,6.f);
        if(local_guild(a)&&ml_ls_common_natural_binding((u32)(uptr)a,motion))
            rise_capture_natural_mount(a,0x500+motion-5000,start,4.f);
        const unsigned action=u16(a,ACTION);
        if(motion==15&&u16(a,STATE)==4&&(action==0||action==1||action==14)&&
           !(byte(a,DRAWN)&1)&&u16(a,MOTION)!=15&&local_guild(a))
            rise_capture_mount_at_root(a,15,1,start,6.f,1);
    }
    if(!layer&&ls_ledge_slot(motion-5000))start=0.f;
    if(!layer&&(ls_step_slot(motion-5000)||ls_ledge_slot(motion-5000)||motion==5000+LS_FIELD_SHEATHE_MOVING)){
        /* Private field clips above 255 need a bank-5 alias. */
        unsigned departure=motion==5000+LS_LEDGE_DROP||motion==5000+LS_LEDGE_ROLL;
        unsigned evade_step=ls_evade_step_row(motion-5000)!=0;
        motion=5000+ml_ls_private_motion((u32)(uptr)a,motion-5000);
        if(departure)rise_capture_mount(a,0x500+motion-5000,1,start,0);
        flags|=0x81u;
        blend=8;
        if(evade_step){
            rise_capture_mount_at_root(a,0x500+motion-5000,1,start,10.f,1);
            /* Only the captured pose should feed the crossfade. GU would
             * otherwise blend it under the newly leveled body basis. */
            if(ml_ls_evade_step_pose((u32)(uptr)a,0x500+motion-5000,start,10.f,1))blend=0;
        }
    }
    if(!layer&&(motion==1||(motion>=5000&&motion<5256))&&local_guild(a)){
        unsigned from=*(const uint16_t *)((uptr)a+MOTION);
        unsigned to=motion>=5000?0x500+motion-5000:motion;
#if ML_WORLD_INPUT_VM
        if(from!=to&&to==0x500+LS_FIELD_JUMP&&rise_jump_slash_ready(a)){
            flags=(flags|0x81u)&~4u;
            blend=8.f;
            if(u16(a,ACTION)==32&&rise_travel_attack_owned(a)&&
               ml_ls_evade_step_pose((u32)(uptr)a,to,start,10.f,0))blend=0;
        }
#endif
        /* Start and finish Iai Spirit Slash from the last evaluated hunter
         * pose, including its pelvis basis when the player aimed the draw. */
        const unsigned from_iai=rise_iai_spirit_motion(from);
        const unsigned to_iai=rise_iai_spirit_motion(to);
        const unsigned swap_attack=(from==0x500+w_clip(W_SWAP_SPIRIT_START)->slot||
            from==0x500+w_clip(W_SWAP_UPPER_START)->slot)&&u16(a,STATE)==16;
        if(swap_attack && to==0x525)
            rise_capture_mount_at_root(a,to,1,start,8.f,1);
        if(from_iai&&(to==0x520||to==0x501)){
            const unsigned heading=world_iai_idle_heading<0x10000?world_iai_idle_heading:u16(a,HEADING);
            flags=(flags|0x81u)&~4u;
            blend=ml_ls_iai_idle_pose((u32)(uptr)a,to,start,
                world_sin(heading),world_sin(heading+16384))?0.f:6.f;
            rise_capture_mount(a,to,1,start,8.f);
        }else if(from!=to&&(to_iai||((from==0x524||from==0x52e)&&to==0x51e)||swap_attack)){
            flags=(flags|0x81u)&~4u;
            blend=6.f;
            if(ml_ls_evade_step_pose((u32)(uptr)a,to,start,8.f,1))blend=0;
        }
        const unsigned swap_draw=from==0x500+w_clip(W_SWAP_SHEATHED)->slot&&
            (to==0x500+LS_FIELD_DRAW||(u16(a,STATE)==16&&u16(a,ACTION)==20&&to!=from));
        const unsigned swap_fade=from==0x500+w_clip(W_SWAP_DRAWN)->slot&&
            (to==0x523||to==0x52a||to==0x52b);
        const unsigned evade_attack=from>=0x500+w_clip(W_SWAP_EVADE_FORWARD)->slot&&
            from<=0x500+w_clip(W_SWAP_EVADE_LEFT)->slot&&u16(a,STATE)==16&&
            (to==0x521||to==0x524);
        if(swap_draw||swap_fade||evade_attack){
            rise_capture_mount_at_root(a,to,1,start,8.f,1);
            flags=(flags|0x81u)&~4u;
            blend=ml_ls_evade_step_pose((u32)(uptr)a,to,start,8.f,0)?0.f:6.f;
        }
        const unsigned travel_draw=from!=to&&rise_air_draw_start(to)&&rise_travel_attack_owned(a);
        /* GU's sheathed spirit startup sets ground physics before binding
         * its clip. Travel enters this same startup with an airborne root. */
        if(travel_draw&&to==LS_AIR_SPIRIT_DRAW_START_MOTION){
            *(unsigned char *)((uptr)a+0x2505)=2;
            *(unsigned char *)((uptr)a+0x2ed3)=1;
        }
        /* Normal and spirit air draws can each land during the native
         * sheathed attack. Preserve the evaluated equipment on contact. */
        const unsigned spirit_land_exit=from==LS_NATIVE_AIR_SPIRIT_LAND_MOTION&&to!=from;
        const unsigned field_spirit=from!=to&&u16(a,ACTION)==42&&rise_air_spirit_field_motion(to)&&
            rise_travel_attack_owned(a);
        const unsigned ready_idle=from==0x500+LS_FIELD_DRAW&&to==0x520;
        unsigned slot=ml_ls_motion_source_slot((u32)(uptr)a,to);
        const unsigned natural_cast=rise_natural_cast_actor==a&&slot>=298&&slot<=300;
        unsigned travel_mount=rise_travel_mount_handoff(a,from,to);
        if(travel_mount==10){
            /* Keep the source's shorter fade for hover timeout. */
            struct LsTravelView view;
            if(ml_ls_common_view(a,&view)&&view.phase==TRAVEL_HANG&&view.age>=600.f)
                travel_mount=6;
            flags|=0x81u;
            blend=(float)travel_mount-2.f;
        }
        if(natural_cast)rise_capture_natural_mount(a,to,start,10.f);
        else if(!field_spirit&&(travel_draw||spirit_land_exit||ready_idle||rise_air_draw_landing(from,to)||
           (from!=to&&to==0x500+LS_FIELD_JUMP&&rise_jump_slash_ready(a))||travel_mount))
            rise_capture_mount(a,to,1,start,travel_draw?5.f:travel_mount?travel_mount:6.f);
    }
#endif
    uptr result=original_layer(a,layer,motion,flags,blend,start,speed);
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    extern void ml_ls_common_roll_bound(void *,u32);
    if(!layer && local_guild(a))ml_ls_common_roll_bound(a,motion);
#endif
    if(layer==0&&motion!=0xffffu&&!round_continuation&&local_guild(a)){
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
        rise_audio_native_motion=motion;rise_audio_start=start;
        ++rise_audio_generation;
#endif
        if(bind_actor!=a){bind_actor=a;bind_generation=0;}
        ++bind_generation;
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
        if(mark_thrust_source){
            world_thrust_route.actor=a;
            world_thrust_route.area=byte(a,AREA);
            world_thrust_route.bind=bind_generation;
            world_thrust_route.source=mark_thrust_source;
        }else world_thrust_route.actor=0;
#endif
    }
    return result;
}
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
static void rise_ledge_tick(void *actor,const MLObservation *o)
{
    unsigned slot=rise_ledge_air(actor);
    if(!slot)return;
    unsigned open=slot==LS_LEDGE_DROP?14:slot==LS_LEDGE_ROLL?10:0;
    unsigned pre=open?open-5:0;
    if(!ls_drawn_ledge.impulse&&slot!=LS_LEDGE_LOOP&&byte(actor,0x2505)==2){
        unsigned jump=slot==LS_LEDGE_ROLL,heading=o->heading;
        if(jump&&ls_drawn_ledge.back_roll)heading=(heading+32768u)&65535u;
        float forward=jump?5.f:4.f;
        /* PlayerFsm2AccelSet on MOT74/75, metres to GU units.
         * The native scene sweep still controls contact and position. */
        set_real(actor,0x1010,world_sin(heading)*forward);
        set_real(actor,0x1014,jump?10.52f:-10.22f);
        set_real(actor,0x1018,world_sin(heading+16384)*forward);
        set_real(actor,0x1024,jump?-.578f:-.227f);
        ls_drawn_ledge.impulse=1;
    }
    if(ls_drawn_ledge.sample!=o->sample_sequence){
        ls_drawn_ledge.sample=o->sample_sequence;
        if(o->simulation_delta>0&&o->simulation_delta<30.f)ls_drawn_ledge.air_time+=o->simulation_delta;
        unsigned fresh=o->held&~ls_drawn_ledge.held;
        ls_drawn_ledge.held=o->held;
        if(o->animation_frame>=pre&&(fresh&(ML_X|ML_R)))
            ls_drawn_ledge.pending=(fresh&ML_R)?ML_R:ML_X;
    }
    if(real(actor,0x44)<=real(actor,0x10f0)+1.f&&real(actor,0x1014)<=0)return;
    if(ls_drawn_ledge.pending&&o->animation_frame>=open){
        unsigned spirit=ls_drawn_ledge.pending==ML_R;
        ls_drawn_ledge.pending=0;
        ml_ls_common_jump(actor,spirit);
        if(u16(actor,STATE)!=4)return;
    }
    if(ls_drawn_ledge.wirefall&&(slot==LS_LEDGE_LOOP||o->animation_frame>=30.f)){
        extern unsigned ml_ls_common_ledge_wirefall(void *);
        ls_drawn_ledge.wirefall=0;
        if(ml_ls_common_ledge_wirefall(actor))return;
    }
    if(slot!=LS_LEDGE_LOOP&&o->motion_finished)
        layer_hook(actor,0,5000+LS_LEDGE_LOOP,0,0,0,1);
}

/* Native state 4 bypasses the common stance and weapon update hooks.
 * Its floor pass runs every simulation step, for ground recovery too. */
static void rise_ledge_update(void *actor)
{
    unsigned air=rise_ledge_air(actor);
    if(update_depth||(!air&&!rise_ledge_landing(actor)))return;
    ++update_depth;
    MLObservation o=observe(actor,1);
    if(air)rise_ledge_tick(actor,&o);
    else world_update(actor,&o);
    --update_depth;
}

static struct {
    void *actor;
    unsigned area,bind;
    float frame;
} rise_air_contact;

typedef struct {
    unsigned air,near_slot,far_slot,near_state,far_state;
    float near_limit,far_start,far_blend,impulse_gravity;
} RiseAirSpirit;
enum { RISE_AIR_SPIRIT_LOW,RISE_AIR_SPIRIT_MID,RISE_AIR_SPIRIT_RED };
static const RiseAirSpirit rise_air_spirit_profiles[]={
    {LS_FIELD_SPIRIT_LOW,LS_FIELD_LOW_LAND,LS_FIELD_LOW_LAND,RISE_LAND_LOW,RISE_LAND_LOW_FAR,22,9,10,0},
    {LS_FIELD_SPIRIT_MID,LS_FIELD_MID_LAND,LS_FIELD_MID_LAND,RISE_LAND_MID,RISE_LAND_MID_FAR,12,14,4,-.58f},
    {LS_FIELD_SPIRIT_RED,LS_FIELD_MID_LAND,LS_FIELD_JUMP_LAND,RISE_LAND_RED,RISE_LAND_RED_FAR,12,56,0,-.5f},
};
static struct {
    void *actor;
    unsigned area,bind,action,kind,paid,landing,pending_fall,pending_impulse;
    int carry_hit;
    float carry_end;
} rise_air_spirit_attack;

static unsigned rise_air_spirit_bound(void *actor)
{
    return rise_air_spirit_attack.actor==actor&&rise_air_spirit_attack.area==byte(actor,AREA)&&
        rise_air_spirit_attack.bind==bind_generation&&u16(actor,STATE)==16&&
        u16(actor,ACTION)==rise_air_spirit_attack.action;
}

static unsigned rise_air_spirit_landing(void *actor)
{
    return rise_air_spirit_bound(actor)?rise_air_spirit_attack.landing:0;
}

static unsigned rise_air_owns_hit(void *actor,int hit)
{
    return world_hit==hit&&world_attack_owned&&world_attack_actor==(u32)(uptr)actor&&
        world_attack_id==u16(actor,0x3054);
}

static unsigned rise_jump_slash_gauge_hit(void *actor)
{
    return w_rise_jump_slash(u16(actor,ACTION))&&rise_air_owns_hit(actor,W_JUMP_SLASH_HIT);
}

static unsigned rise_jump_slash_airborne(void *actor)
{
    return u16(actor,STATE)==16&&w_rise_jump_slash(u16(actor,ACTION))&&
        *(const uint16_t *)((uptr)actor+MOTION)==0x500+LS_FIELD_JUMP&&
        local_guild(actor)&&rise_jump_slash_ready(actor);
}

static void rise_keep_air_loop(void *actor)
{
    unsigned char *status=(unsigned char *)((uptr)actor+0x4b6);
    if(!(*status&4)||byte(actor,0x2505)!=2||real(actor,0x508)<=0.f)return;
    unsigned motion=*(const uint16_t *)((uptr)actor+MOTION);
    if((rise_air_spirit_field_motion(motion)&&rise_air_spirit_bound(actor))||rise_jump_slash_airborne(actor)){
        /* GU reports each cycle boundary as completion. The floor solver
         * owns the end of these airborne actions. */
        *status&=~4u;
    }
}

static unsigned __attribute__((pcs("aapcs-vfp"))) rise_jump_land_check(void *a,void *point,float height)
{
    /* This action commits in the scene floor pass. Other callers still
     * use the native projection and landing rules. */
    if(rise_jump_slash_airborne(a))return 0;
    return rise_original_jump_land_check(a,point,height);
}

static void rise_jump_slash_contact(void *actor)
{
    if(!rise_jump_slash_airborne(actor)||byte(actor,5)!=1||
       real(actor,0x1014)>0.f||real(actor,0x44)>real(actor,0x10f0)+.05f)return;
    /* Start recovery from the scene solver's resolved ground position. */
    const float airborne=real(actor,FRAME);
#if ML_WORLD_PRESENTATION
    rise_travel_swing_contact(actor);
#endif
    typedef void (*PhysicsMode)(void *,unsigned);
    void *vtable=(void *)(uptr)word(actor,0);
    ((PhysicsMode)(uptr)word(vtable,0x300))(actor,0);
    *(unsigned char *)((uptr)actor+0x2ed3)=0;
    *(unsigned char *)((uptr)actor+5)=2;
    world_zero_velocity(actor);
    /* Keep the last presented airborne pose while the landing event clock
     * starts at F56. In particular, the wrist can still be above the head. */
    const unsigned pose=ml_ls_evade_step_pose((u32)(uptr)actor,0x500+LS_FIELD_JUMP_LAND,56.f,8.f,0);
    layer_hook(actor,0,5000+LS_FIELD_JUMP_LAND,0x81u,pose?0.f:6.f,56.f,1.f);
    rise_jump_slash_landing=(typeof(rise_jump_slash_landing)){.actor=actor,.area=byte(actor,AREA),
        .bind=bind_generation,.strike_at=airborne<10.f?66.f-airborne:56.f};
    rise_jump_slash_hit_step(actor);
    log_event("rise_jump_slash_land",(u32)(uptr)actor,(u32)(airborne*1000.f),56,word(actor,0x44));
}

static unsigned rise_jump_slash_hit_open(void *actor)
{
    const float frame=real(actor,FRAME);
    if(rise_jump_slash_airborne(actor))return frame>=10.f;
    return rise_jump_slash_landing.actor==actor&&rise_jump_slash_landing.area==byte(actor,AREA)&&
        rise_jump_slash_landing.bind==bind_generation&&u16(actor,STATE)==16&&w_rise_jump_slash(u16(actor,ACTION))&&
        *(const uint16_t *)((uptr)actor+MOTION)==0x500+LS_FIELD_JUMP_LAND&&frame>=rise_jump_slash_landing.strike_at&&frame<66.f;
}

static void rise_jump_slash_keep_hit(void *actor)
{
    /* GU clears the active bit during the floor rebind. Restore it before
     * 36abac builds the sword capsules, retaining the same hit ledger. */
    if(real(actor,0x307c)>0.f)set_real(actor,0x307c,0.f);
    if(real(actor,0x3080)<=0.f)set_real(actor,0x3080,10000.f);
    *(unsigned char *)((uptr)actor+0x3025)=1;
}

static void rise_jump_slash_carry_shapes(void)
{
    if(world_hit!=W_JUMP_SLASH_HIT)return;
    void *actor=world_scroll_actor();
    if(actor&&rise_air_owns_hit(actor,W_JUMP_SLASH_HIT)&&rise_jump_slash_hit_open(actor))
        rise_jump_slash_keep_hit(actor);
    else world_close_hit(actor);
}

static void rise_jump_slash_hit_step(void *actor)
{
    if(rise_jump_slash_hit_open(actor)){
        if(!rise_air_owns_hit(actor,W_JUMP_SLASH_HIT)){
            if(world_hit==W_JUMP_SLASH_HIT)world_close_hit(actor);
            world_hit_tick(actor,&(WEvent){.hit=W_JUMP_SLASH_HIT});
        }
    }else if(world_hit==W_JUMP_SLASH_HIT&&world_attack_actor==(u32)(uptr)actor)world_close_hit(actor);
}

static void rise_air_spirit_carry_shapes(void)
{
    void *actor=rise_air_spirit_attack.actor;
    if(!actor||!rise_air_spirit_attack.carry_end||!rise_air_spirit_bound(actor)||!local_guild(actor)||
       !rise_air_owns_hit(actor,rise_air_spirit_attack.carry_hit))return;
    /* Refresh after the animation update and before the collision manager
     * reads the owned packet. Keep the original collision ledger. */
    if(real(actor,FRAME)<rise_air_spirit_attack.carry_end)*(unsigned char *)((uptr)actor+0x3025)=1;
    else{
        world_close_hit(actor);
        rise_air_spirit_attack.carry_end=0.f;
    }
}

static unsigned rise_air_spirit_prepare_floor(void *actor)
{
    if(!rise_air_spirit_bound(actor)||!local_guild(actor))return 0;
    const RiseAirSpirit *p=rise_air_spirit_profiles+rise_air_spirit_attack.kind;
    if(*(const uint16_t *)((uptr)actor+MOTION)!=0x500+p->air)return 0;
    const float gap=real(actor,0x44)-real(actor,0x10f0);
    if(rise_air_spirit_attack.pending_fall){
        rise_air_spirit_attack.pending_fall=0;
        /* GU action 76 initializes ground mode. Start the native short
         * drop at the same point in the step where the floor would start it. */
        if(byte(actor,0x2505)==0&&gap>30.f){
            const float vx=real(actor,0x1010),vy=real(actor,0x1014),vz=real(actor,0x1018);
            const float gravity=real(actor,0x1024);
            typedef void (*PhysicsMode)(void *,unsigned);
            void *vt=(void *)(uptr)word(actor,0);
            ((PhysicsMode)(uptr)word(vt,0x300))(actor,2);
            ((void (*)(void *))(main_base+0x2a01d8))(actor);
            /* All three source clips begin with the existing acceleration. */
            set_real(actor,0x1010,vx);set_real(actor,0x1014,vy);set_real(actor,0x1018,vz);
            set_real(actor,0x1024,gravity);
            log_event("rise_air_spirit_native_fall",(u32)(uptr)actor,word(actor,0x44),
                      word(actor,0x10f0),word(actor,0x1014));
        }
    }
    if(rise_air_spirit_attack.pending_impulse&&byte(actor,0x2505)==2&&gap>1.f&&real(actor,FRAME)>=10.f){
        /* MOT120 and MOT123 set different gravity values at F10. */
        const unsigned heading=u16(actor,HEADING);
        set_real(actor,0x1010,5.f*world_sin(heading));
        set_real(actor,0x1014,12.f);
        set_real(actor,0x1018,5.f*world_sin(heading+16384));
        set_real(actor,0x1024,p->impulse_gravity);
        rise_air_spirit_attack.pending_impulse=0;
        log_event("rise_air_spirit_impulse",(u32)(uptr)actor,(u32)(real(actor,FRAME)*1000.f),
                  word(actor,0x44),word(actor,0x10f0));
    }
    /* The short-drop tag selects a generic high-fall reaction in f_4e846c.
     * Keep the imported pose while the native floor still resolves contact. */
    return byte(actor,0x2505)==2;
}

static void rise_air_spirit_contact(void *actor)
{
    if(!rise_air_spirit_bound(actor)||
       *(const uint16_t *)((uptr)actor+MOTION)!=0x500+rise_air_spirit_profiles[rise_air_spirit_attack.kind].air||
       byte(actor,0x2505)!=0||real(actor,0x1014)>0.f||
       real(actor,0x44)>real(actor,0x10f0)+.05f||!local_guild(actor))return;
    if(rise_air_contact.actor==actor&&rise_air_contact.area==byte(actor,AREA)&&
       rise_air_contact.bind==bind_generation)return;
    rise_air_contact.actor=actor;
    rise_air_contact.area=byte(actor,AREA);
    rise_air_contact.bind=bind_generation;
    rise_air_contact.frame=real(actor,FRAME);
}

static void rise_air_spirit_recover(void *actor)
{
    if(!rise_air_spirit_bound(actor))return;
    const unsigned from=*(const uint16_t *)((uptr)actor+MOTION);
    if(rise_air_spirit_attack.landing&&rise_air_spirit_attack.kind==RISE_AIR_SPIRIT_LOW&&
       from==0x500+LS_FIELD_LOW_LAND&&(byte(actor,0x4b6)&4||real(actor,FRAME)>=32.f)){
        /* Use GU's completion flag before its action handler exits the
         * short clip. Both carriers sample MOT119 F32 at the seam. */
        const float frame=real(actor,FRAME);
        const unsigned tail_start=82, tail_offset=tail_start-32;
        const unsigned old_bind=bind_generation, old_motion=u16(actor,MOTION), area=byte(actor,AREA);
        const unsigned action=u16(actor,ACTION);
        layer_hook(actor,0,5000+LS_FIELD_LOW_FINISH,0,0.f,tail_start,1.f);
        rise_air_spirit_attack.bind=bind_generation;
        if(*(const uint16_t *)((uptr)actor+MOTION)==0x500+LS_FIELD_LOW_FINISH){
            /* Only the carrier changed. Keep pending inputs and their
             * original simulation-frame countdown for MOT119. */
            const unsigned motion=u16(actor,MOTION);
            if(world.actor==(u32)(uptr)actor&&world.epoch==area&&
               world.rise_window_bind==old_bind&&world.rise_window_motion==old_motion){
                world.rise_window_bind=bind_generation;
                world.rise_window_motion=motion;
            }
            if(rise_chord.single&&rise_chord.actor==actor&&rise_chord.area==area&&rise_chord.binding==old_bind){
                rise_chord.binding=bind_generation;
                rise_chord.frame+=tail_offset;
            }
            if(silk_pending.actor==actor&&silk_pending.area==area&&silk_pending.bind==old_bind&&
               silk_pending.motion==old_motion&&silk_pending.action==action){
                silk_pending.bind=bind_generation;
                silk_pending.motion=motion;
                silk_pending.open+=tail_offset;
                if(silk_pending.end)silk_pending.end+=tail_offset;
            }
            if(world_scroll.actor==actor){
                if(world_scroll.pending&&world_scroll.request_epoch==area&&world_scroll.request_bind==old_bind&&
                   world_scroll.request_motion==old_motion&&world_scroll.request_action==action){
                    world_scroll.request_bind=bind_generation;
                    world_scroll.request_motion=motion;
                    world_scroll.request_frame+=tail_offset;
                }
                ScrollChordWait *chord=&world_scroll.chord;
                if(chord->face&&chord->epoch==area&&chord->bind==old_bind&&chord->motion==old_motion){
                    chord->bind=bind_generation;
                    chord->motion=motion;
                }
            }
        }
        log_event("rise_air_spirit_tail",(u32)(uptr)actor,(u32)(frame*1000.f),LS_FIELD_LOW_FINISH,tail_start);
        return;
    }
    if(rise_air_contact.actor!=actor)return;
    const float contact=rise_air_contact.frame;
    const unsigned valid=rise_air_contact.area==byte(actor,AREA)&&
        rise_air_contact.bind==bind_generation;
    rise_air_contact.actor=0;
    const RiseAirSpirit *p=rise_air_spirit_profiles+rise_air_spirit_attack.kind;
    if(!valid||from!=0x500+p->air||byte(actor,5)!=1)return;
#if ML_WORLD_PRESENTATION
    rise_travel_swing_contact(actor);
#endif
    const unsigned near=contact<=p->near_limit;
    const unsigned slot=near?p->near_slot:p->far_slot;
    const float start=near?0.f:p->far_start;
    const float blend=near?2.f:p->far_blend;
    const unsigned low=rise_air_spirit_attack.kind==RISE_AIR_SPIRIT_LOW;
    if(!near&&rise_air_spirit_attack.kind!=RISE_AIR_SPIRIT_MID){
        const unsigned paid=rise_air_spirit_attack.paid;
        const int hit=W_AIR_SPIRIT_HIT_FIRST+(low?(paid?8:10):(paid?2:6));
        if(rise_air_owns_hit(actor,hit)){
            rise_air_spirit_attack.carry_hit=hit;
            rise_air_spirit_attack.carry_end=low?11.f:60.f;
        }
    }
    /* GU's airborne Spirit action advances to stage 2 on its own
     * landing. Start that recovery on the native floor contact. */
    *(unsigned char *)((uptr)actor+5)=2;
    world_zero_velocity(actor);
    rise_capture_mount(actor,0x500+slot,1,start,6.f);
    const unsigned pose=ml_ls_evade_step_pose((u32)(uptr)actor,0x500+slot,start,8.f,0);
    layer_hook(actor,0,5000+slot,(pose||blend)?0x81u:0,
        pose?0.f:(blend>2.f?blend-2.f:blend?1.f:0.f),start,1.f);
    if(rise_air_spirit_attack.carry_end&&rise_air_owns_hit(actor,rise_air_spirit_attack.carry_hit))
        *(unsigned char *)((uptr)actor+0x3025)=1;
    rise_air_spirit_attack.bind=bind_generation;
    rise_air_spirit_attack.landing=near?p->near_state:p->far_state;
    log_event("rise_air_spirit_land",(u32)(uptr)actor,slot,(u32)(contact*1000.f),(u32)start);
}

static void rise_air_spirit_hit_step(void *actor)
{
    if(rise_air_spirit_attack.actor!=actor)return;
    const unsigned active=rise_air_spirit_bound(actor);
    const unsigned kind=rise_air_spirit_attack.kind,paid=rise_air_spirit_attack.paid;
    const unsigned motion=*(const uint16_t *)((uptr)actor+MOTION);
    const float frame=real(actor,FRAME);
    int offset=-1;
    if(active&&motion==0x500+rise_air_spirit_profiles[kind].air){
        if(kind==RISE_AIR_SPIRIT_LOW){
            if(frame>=22.f)offset=paid?8:10;
        }else if(frame>=8.f&&frame<18.f)offset=paid?0:kind==RISE_AIR_SPIRIT_MID?12:4;
        else if(frame>=26.f&&frame<38.f)offset=paid?1:kind==RISE_AIR_SPIRIT_MID?13:5;
        else if(kind==RISE_AIR_SPIRIT_RED&&frame>=54.f)offset=paid?2:6;
    }else if(active&&rise_air_spirit_attack.landing){
        if(rise_air_spirit_attack.carry_end>frame&&rise_air_owns_hit(actor,rise_air_spirit_attack.carry_hit)){
            *(unsigned char *)((uptr)actor+0x3025)=1;
            return;
        }
        if(rise_air_spirit_attack.landing==rise_air_spirit_profiles[kind].near_state&&frame<10.f)
            offset=kind==RISE_AIR_SPIRIT_LOW?(paid?9:11):(paid?3:7);
    }else rise_air_spirit_attack.actor=0;

    const unsigned owned=world_hit>=W_AIR_SPIRIT_HIT_FIRST&&world_hit<=W_AIR_SPIRIT_HIT_LAST;
    if(offset<0){
        if(owned)world_close_hit(actor);
        return;
    }
    const int hit=W_AIR_SPIRIT_HIT_FIRST+offset;
    if(world_hit==hit&&u16(actor,0x3054)!=world_attack_id)world_close_hit(actor);
    if(world_hit==hit)return;
    world_hit_tick(actor,&(WEvent){.hit=hit});
    if(world_attack_owned){
        unsigned damage=u16(actor,0x30bc),rank=word(actor,0x3330);
        if(rank<=3)damage=damage*(100+4*rank)/100;
        *(uint16_t *)((uptr)actor+0x3058)=(uint16_t)damage;
    }
}
#endif
#include "std_roll_follow.inc"
static u32 update(void *a,u32 b,u32 c,u32 d,NativeCall original)
{
    if(update_depth)return original(a,b,c,d);
    if(!local_guild(a)){
        if(controller.actor==(u32)(uptr)a)ml_reset(&controller);
#if ML_WORLD_COMBAT
#if ML_WORLD_STYLE_ENHANCED
        ml_ls_common_stop(a);if(travel_fx.a==a)travel_fx_clear(a);if(sv.actor==a){sv.actor=0;__atomic_store_n(&std_mix_owner,0,__ATOMIC_RELAXED);}
        if(world_iai_put_away.actor==a)world_iai_put_away.actor=0;
#endif
        if(world.actor==(u32)(uptr)a){
            world_physics_end(a);world_cleanup(a,0);world_follow_clear();
            world_normal_gauge_tenths=0;
            world_regen=world_helm_regen=world_regen_fraction=0;w_reset(&world);
        }
#endif
        return original(a,b,c,d);
    }
    ++update_depth;
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
    rise_air_spirit_recover(a);
    rise_keep_air_loop(a);
#endif
    MLObservation o=observe(a,1);
    /* Check before command dispatch, independently of the cached animation alias.
       Only a released stick on a grounded, sheathed locomotion loop qualifies. */
    static struct {unsigned actor,area,bind;float age;} neutral;
    if(u16(a,STATE)!=2 || (o.native_action>2 && o.native_action!=9) ||
       !pad_valid || u16(a,0x1410)>=50 || (byte(a,DRAWN)&1) || byte(a,0x2505) ||
       (word(a,AIR)&0x400) || world.move || (int16_t)u16(a,HP)<=0 ||
       world_scroll_menu_open() || forge_graphics_isMenuOpen()){
        neutral.age=0;
    }else{
        if(neutral.actor!=o.actor || neutral.area!=o.epoch || neutral.bind!=o.bind_generation)
            neutral=(typeof(neutral)){o.actor,o.epoch,o.bind_generation,0};
        if(o.simulation_delta>0.f && o.simulation_delta<=6.f)neutral.age+=o.simulation_delta;
        if(neutral.age>=30.f){
            neutral.age=0;
            unsigned source=ml_ls_motion_source_slot(o.actor,o.motion);
            if(source==315 || source==364 || source==365 || source==366 || source==395){
                log_event("rise_neutral_exit",o.native_action,source,o.phase,word(a,0x2798));
                virtual_request(a,1,0,0);
                --update_depth;
                return 0;
            }
        }
    }
    if(seen_actor!=(u32)(uptr)a){seen_actor=(u32)(uptr)a;
        seen_native=seen_motion=0xffffffffu;
        log_event("local_actor",o.actor,o.native_action,o.motion,o.epoch);}
    if(o.eligible&&(o.native_action!=seen_native||o.motion!=seen_motion)){
        seen_native=o.native_action;seen_motion=o.motion;
        log_event("native_state",o.actor,o.native_action,o.motion,o.bind_generation);
    }
#if ML_WORLD_COMBAT
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
    rise_step_lift(a,&o);
    rise_evade_step_turn(a,&o);
    if(rise_evade_step_exit(a,&o)){--update_depth;return 0;}
    if(rise_travel_update(a)){--update_depth;return 0;}
    /* Split WeaponR can draw directly, including while Dash stays held.
     * In combined mode GU retains its ordinary R+X+A entry. */
    if(rise_ls_control_mode==1&&!(byte(a,DRAWN)&1)&&byte(a,0x2505)==0&&
       ((u16(a,STATE)==1&&o.native_action==0)||(u16(a,STATE)==2&&o.native_action<=2))&&
       !(o.held&(ML_X|ML_A|ML_B|ML_Y))&&ml_ls_item_weapon_sample(1)&&
       !(word((void *)word((void *)main_base,0x2126888),0x6b9c)&0x600u)&&
       !world_scroll_menu_open()&&ml_ls_common_landing_draw(a,1,o.heading)){
        --update_depth;
        return 0;
    }
#endif
    if(world_update(a,&o)){--update_depth;return 0;}
#if ML_WORLD_INPUT_VM
    /* The source input VM owns ground requests. Keep unowned native
     * actions updating without also running the legacy GU queue layer. */
#if ML_WORLD_STYLE_ENHANCED
    --update_depth;
    u32 result=original(a,b,c,d);
    if(original==original_common1 && o.native_action==6)std_roll_follow(a,&o);
    world_dividing_hit_tick(a);
    rise_air_spirit_hit_step(a);
    rise_jump_slash_hit_step(a);
    return result;
#else
    --update_depth;return original(a,b,c,d);
#endif
#endif
#endif
    MLCommand command=ml_step(&controller,&o);
    if(command.kind==ML_COMMIT){
        log_event("commit",o.actor,command.semantic,command.native_action,command.transaction);
        log_event("direction_snapshot",o.actor,command.heading,command.input_heading,command.magnitude);
        log_event("source_clock",o.actor,o.motion,(u32)o.animation_frame,o.bind_generation);
        put(a,HEADING,command.heading);put(a,TARGET,command.heading);
        ++submitting;virtual_request(a,16,command.native_action,command.native_action>=16?0x8000u:0);--submitting;
    }else if(command.kind==ML_BIND_TIMEOUT)log_event("bind_timeout_released",o.actor,o.native_action,o.motion,o.bind_generation);
    unsigned pending_fade=controller.actor==(u32)(uptr)a&&
        ((controller.queued>=ML_FADE_BACK&&controller.queued<=ML_FADE_RIGHT)||
         (controller.phase==ML_WAIT_BIND&&controller.target>=ML_FADE_BACK&&controller.target<=ML_FADE_RIGHT));
    u32 anchor=command.kind==ML_COMMIT?command.heading:controller.queued_heading;
    if(pending_fade){put(a,HEADING,anchor);put(a,TARGET,anchor);}
    u32 value=original(a,b,c,d);
#if ML_WORLD_COMBAT
    world_loop_heading(a);
#endif
    if(pending_fade&&local_guild(a)&&u16(a,STATE)==16&&
       (u16(a,ACTION)==4||u16(a,ACTION)==8||u16(a,ACTION)==28||u16(a,ACTION)==29)){
        log_event("pending_heading",(u32)(uptr)a,anchor,u16(a,HEADING),u16(a,ACTION));
        put(a,HEADING,anchor);put(a,TARGET,anchor);
    }
    if(local_guild(a)){
        unsigned before=controller.phase;MLObservation after=observe(a,0);
        ml_observe(&controller,&after);
        if(before==ML_WAIT_BIND&&controller.phase==ML_PLAYING)
            log_event("binding_ack",after.actor,controller.current,after.motion,after.bind_generation);
    }
    --update_depth;return value;
}
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
#include "rise_ground_hits.inc"
static u32 rise_weapon_native(void *a,u32 b,u32 c,u32 d)
{
    const unsigned action=u16(a,ACTION);
#if ML_WORLD_INPUT_VM
    if(u16(a,STATE)==16&&byte(a,5)==0&&
       (action==76||(action==42&&rise_travel_attack_owned(a)))){
        const unsigned wire=action==42;
        const unsigned gauge=word(a,0x2780);
        const unsigned airborne=byte(a,0x2505)==2;
        const float vx=real(a,0x1010),vy=real(a,0x1014),vz=real(a,0x1018),gravity=real(a,0x1024);
        u32 result=rise_reckoning_weapon(a,b,c,d);
        const unsigned slot=*(const uint16_t *)((uptr)a+MOTION)-0x500;
        if(byte(a,5)==1&&slot>=LS_FIELD_SPIRIT_LOW&&slot<=LS_FIELD_SPIRIT_RED){
            const unsigned kind=slot-LS_FIELD_SPIRIT_LOW;
            rise_air_spirit_attack=(typeof(rise_air_spirit_attack)){.actor=a,.area=byte(a,AREA),.bind=bind_generation,
                .action=action,.kind=kind,.paid=gauge>=15,.pending_fall=airborne&&!wire,
                .pending_impulse=airborne&&kind!=RISE_AIR_SPIRIT_LOW};
            if(wire){
                /* The wire continuations keep their incoming acceleration
                 * until the source motion starts its own impulse. */
                set_real(a,0x1010,vx);set_real(a,0x1014,vy);set_real(a,0x1018,vz);
                set_real(a,0x1024,gravity);
            }
            if(gauge>0&&gauge<15&&word(a,0x2780)==0){
                /* GU's initialization clamps a partial debit to zero. */
                put(a,0x2780,gauge);
            }
        }
        return result;
    }
#endif
    if(world_silk_native.actor!=a||world_silk_native.area!=byte(a,AREA)||
       world_silk_native.from!=u16(a,MOTION)||!world_silk_native.prepaid_gauge||
       u16(a,STATE)!=16||(action!=16&&action!=23&&action!=26))
        return rise_reckoning_weapon(a,b,c,d);

    /* A source edge already paid for this attack. Give the native
     * initialization update the pre-debit value and discard its debit. */
    unsigned gauge=word(a,0x2780);
    unsigned credit=gauge+world_silk_native.prepaid_gauge;
    put(a,0x2780,credit>100?100:credit);
    u32 result=original_weapon(a,b,c,d);
    put(a,0x2780,gauge);
    return result;
}
static u32 weapon(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,rise_weapon_native);}
#else
static u32 weapon(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_weapon);}
#endif
static u32 common1(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common1);}
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
static u32 common2_gait(void *a,u32 b,u32 c,u32 d)
{
    if(local_guild(a))return ml_ls_common_walk(a,b,c,d,original_common2);
    return original_common2(a,b,c,d);
}
static u32 common2(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,common2_gait);}
#else
static u32 common2(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common2);}
#endif
static void restore(void)
{
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    rise_spirit_uninstall();
#endif
    for(u32 i=patch_count;i>0;--i){forge_patch_disable(&patches[i-1]);forge_patch_destroy(&patches[i-1]);}
    patch_count=0;
}
u32 ml_install(u32 base)
{
    if(installed)return 1;
    main_base=base;if(!base||(base&0xfff))return 0;
    volatile uptr *vt=(volatile uptr *)(main_base+VT);
    const u32 offsets[]={0x324,0x318,0x31c,0xc4,0x2f8};
    const u32 expected[]={0x11998b0,0x2cbfcc,0x2e5810,0x2a1d8c,0x119f7a0};
    for(u32 i=0;i<5;++i)if(vt[offsets[i]/4]!=main_base+expected[i]){
        log_event("foreign_vtable_refused",0,offsets[i],vt[offsets[i]/4],main_base+expected[i]);return 0;}
    if(!rise_shared_entry(main_base,0x2ab670) && (*(u32 *)(main_base+0x2ab670)!=0xe92d47f0u||*(u32 *)(main_base+0x2ab674)!=0xe24dd018u))return 0;
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
    if(!rise_shared_entry(main_base,0x3078b8) && (*(u32 *)(main_base+0x3078b8)!=0xe92d4bf0u||*(u32 *)(main_base+0x3078bc)!=0xe28db018u))return 0;
    if(!rise_shared_entry(main_base,0x308b3c) && (*(u32 *)(main_base+0x308b3c)!=0xe92d47f0u||*(u32 *)(main_base+0x308b40)!=0xed2d8b02u))return 0;
#endif
    /* Check known combat conflicts before any patch or non-reversible hook. */
#if ML_WORLD_COMBAT
    if(!world_preflight())return 0;
#if ML_WORLD_STYLE_ENHANCED
    if(word((void *)main_base,0x280310)!=0xe92d4010u||
       word((void *)main_base,0x280314)!=0xed2d8b10u){log_event("advance_entry_refused",0x280310,0,0,0);return 0;}
#endif
#endif
    original_weapon=(NativeCall)vt[0x324/4];original_common1=(NativeCall)vt[0x318/4];
    original_common2=(NativeCall)vt[0x31c/4];original_layer=(NativeLayer)vt[0xc4/4];virtual_request=(NativeCall)vt[0x2f8/4];
    uptr detours[]={(uptr)weapon,(uptr)common1,(uptr)common2,(uptr)layer_hook};
    for(u32 i=0;i<4;++i){
        patches[i]=forge_patch_create((void *)(vt+offsets[i]/4),&detours[i],4,0);patch_count=i+1;
        if(patches[i].address)forge_patch_enable(&patches[i]);
        if(!patches[i].enabled||vt[offsets[i]/4]!=detours[i]){restore();return 0;}
    }
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
    volatile uptr *equipment_vt=(volatile uptr *)(main_base+0x1752088);
    if(equipment_vt[0x28/4]!=main_base+0x3077f0){restore();return 0;}
    original_equipment=(NativeCall)equipment_vt[0x28/4];
    uptr equipment_detour=(uptr)preview_equipment;
    patches[4]=forge_patch_create((void *)(equipment_vt+0x28/4),&equipment_detour,4,0);patch_count=5;
    if(patches[4].address)forge_patch_enable(&patches[4]);
    if(!patches[4].enabled){restore();return 0;}
#endif
#if ML_WORLD_COMBAT && ML_WORLD_PRESENTATION && !ML_WORLD_STYLE_ENHANCED
    volatile uptr *poly=(volatile uptr *)(main_base+0x1790c84+96);
    if(*poly!=main_base+0xab7f2c){restore();return 0;}
    world_original_poly=(int (*)(void *))*poly;
    uptr poly_update=(uptr)world_poly_update;
    patches[5]=forge_patch_create((void *)poly,&poly_update,4,0);patch_count=6;
    if(patches[5].address)forge_patch_enable(&patches[5]);
    if(!patches[5].enabled){restore();return 0;}
#elif ML_WORLD_COMBAT && ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
    if(!travel_fx_install()){restore();return 0;}
#endif
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    volatile uptr *ground_hit_slot=vt+0x7c4/4;
    if(*ground_hit_slot!=main_base+0x119e934){restore();return 0;}
    uptr ground_hit_detour=(uptr)rise_ground_contact;
    PublicPatch *ground_hit_patch=patches+patch_count++;
    *ground_hit_patch=forge_patch_create((void *)ground_hit_slot,&ground_hit_detour,4,0);
    if(ground_hit_patch->address)forge_patch_enable(ground_hit_patch);
    if(!ground_hit_patch->enabled || *ground_hit_slot!=ground_hit_detour){restore();return 0;}
#endif
    forge_hook_create((void *)(main_base+0x2ab670),(void *)request_hook,(void **)&original_request);
    if(!original_request){restore();return 0;}
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
    forge_hook_create((void *)(main_base+0x3078b8),(void *)preview_placement,(void **)&original_placement);
    if(!original_placement){restore();return 0;}
    forge_hook_create((void *)(main_base+0x308b3c),(void *)preview_equipment_motion,(void **)&original_equipment_motion);
    if(!original_equipment_motion){restore();return 0;}
#endif
#if ML_WORLD_COMBAT
    if(!world_install()){restore();log_event("world_combat_guard_refused",0,0,0,0);return 0;}
#if ML_WORLD_STYLE_ENHANCED
    forge_hook_create((void *)(main_base+0x280310),(void *)world_dividing_advance,(void **)&original_advance);
    if(!original_advance){restore();return 0;}
#endif
#endif
    if(!world_style_save_install(base)||!world_style_menu_install(base)){
        restore();log_event("world_style_install_failed",0,0,0,0);return 0;
    }
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    if(!world_art_hooks()){restore();return 0;}
    if(!rise_ls_install_input()){restore();return 0;}
    if(RISE_LS_COMMON_AUDIO)world_scroll_voice_install();else std_mix_install();
#endif
    installed=1;log_event("clean_backend_installed",0,4,0x2ab670,8);
#if ML_WORLD_HELM_TRACE
    log_event("helm_trace_ready",1,0,0,0);
#endif
    return 1;
}

/* Freestanding C helpers; no allocator and no resource ownership. */
void *memset(void *p,int v,unsigned n){unsigned char *d=p;for(unsigned i=0;i<n;++i)d[i]=(unsigned char)v;return p;}
void *memcpy(void *p,const void *q,unsigned n){unsigned char *d=p;const unsigned char *s=q;for(unsigned i=0;i<n;++i)d[i]=s[i];return p;}
