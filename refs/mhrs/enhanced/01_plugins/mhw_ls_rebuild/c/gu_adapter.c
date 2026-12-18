#include "moveset.h"
#include "world_style_save.h"
#include "world_style_menu.h"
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
static PublicPatch patches[8];
#if ML_WORLD_INPUT_VM
static NativeCall original_common_art;
#endif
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
static MLState controller;
static u32 logs,seen_actor;
static u32 seen_native=0xffffffffu,seen_motion=0xffffffffu;
static uint16_t u16(const void *p,u32 off){return *(const uint16_t *)((uptr)p+off);}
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
    if(logs>=12000)return;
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
static void ml_pad_read(void)
{
    if(!installed)return;
    held=0;pad_valid=0;
    uptr pad=*(uptr *)(main_base+0x2126888);if(!pad||(pad&3))return;
    int index=*(int *)(pad+0x6b60);if(index<0||index>8)return;
    u32 raw=*(u32 *)(pad+(u32)index*0xb50+0x1d0);
    held=((raw&0x1000)?ML_X:0)|((raw&0x2000)?ML_A:0)|((raw&0x200)?ML_R:0)|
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
typedef void (__attribute__((pcs("aapcs-vfp"))) *NativeAdvance)(void *,float,float);
static NativeAdvance original_advance;

static void __attribute__((pcs("aapcs-vfp"))) world_dividing_advance(void *a,float speed,float time)
{
    unsigned motion=u16(a,MOTION);
    /* 139dcd4 adds a separate 10.4 / 1.6 unit dash to the original attack.
     * The imported clips supply the entire root path, including zero travel. */
    if((motion==0x500+WORLD_DIVIDING_STILL_SLOT||motion==0x500+WORLD_DIVIDING_STEP_SLOT)&&
       u16(a,STATE)==16&&u16(a,ACTION)==WORLD_DIVIDING_ACTION&&local_guild(a))return;
    original_advance(a,speed,time);
}

static void *world_scroll_actor(void)
{
    uptr quest=*(uptr *)(main_base+0x1885b58);
    uptr basic=*(uptr *)(main_base+0x188ca48);
    if(!quest||!basic)return 0;
    unsigned index=word((void *)basic,0x30);
    if(index>=4)return 0;
    void *a=(void *)(uptr)word((void *)quest,0x1c+4*index);
    return local_guild(a)?a:0;
}

#include "world_art_books.inc"

static unsigned world_scroll_menu_open(void)
{
    /* sGUI's quest start-menu group occupies slot 3. Native close leaves
     * its state at -1, including when it was displaying a submenu. */
    uptr manager_ref=word((void *)main_base,0x1838bd8);
    uptr manager=manager_ref?word((void *)manager_ref,0):0;
    void *menu=manager?(void *)(uptr)word((void *)manager,0x154):0;
    return menu&&word(menu,0)==main_base+0x177aeb8&&word(menu,0x48)!=0xffffffffu;
}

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
        put(slot,offset,word(slot,offset)&~mask);
    unsigned mapped=0;
    if(mask&SCROLL_PAD_X){mapped|=0x20;held&=~ML_X;}
    if(mask&SCROLL_PAD_A){mapped|=0x100;held&=~ML_A;}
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
        if(a!=art_session.actor)art_session=(ArtSession){0};
        world_scroll.actor=a;
        world_scroll.blue=world_scroll.pending=world_scroll.owned=0;
        world_scroll.chord_owned|=world_scroll.chord.face&raw;
        world_scroll.chord.face=0;
        world_scroll.previous=raw;
        ml_scroll_hint(0);
    }
    if(a&&!art_session.actor&&world_art_ready(a))world_art_start(a);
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

static unsigned world_scroll_apply(void *a,unsigned target)
{
    if(world_scroll.actor!=a||!target||world_scroll.pending!=target)return 0;
    world_scroll.pending=0;
    world_scroll.blue=target-1;
    world_art_swap(a,target-1);
    ml_scroll_hint(target);
    log_event("world_scroll",(u32)(uptr)a,target,u16(a,STATE),u16(a,ACTION));
    return 1;
}
#endif

void ml_pad_refresh(void *object)
{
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
#include "rise_scroll_attachment.h"
#include "rise_swap_attachment.h"
static const MLAttachmentClip *sacred_attachment(void *a,u32 motion)
{
    if(u16(a,STATE)!=16||u16(a,ACTION)!=w_action(W_SACRED))return 0;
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
    if(u16(a,STATE)!=16||u16(a,ACTION)!=w_action(W_SCROLL_SWAP)||!(byte(a,DRAWN)&1))return 0;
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
    if(swap){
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
        *closed=closed_flags[clip->offset+n];
        unsigned mount=role-9;
        if(sacred){
            /* MOT161 moves a separate scabbard in the left hand. After the
             * blade seats, both parts use its socket in that hand. On drawn
             * swings the two hand tracks describe the same sword; leave the
             * scabbard to GU's own back placement. */
            if(*closed)mount=1;
            else if(role==10&&motion!=0x500+WORLD_SACRED_FIRST_SLOT)return 0;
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
    unsigned ix=role==10?1:0;
    unsigned prior=attachment_native[ix].active&&attachment_native[ix].object==(u32)(uptr)object&&attachment_native[ix].owner==owner;
    if((role==9||role==10)&&attachment_native[ix].active){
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
    if((role!=9&&role!=10)||!local_guild(a))return result;
    if(role==10&&word(object,0x13cc)==2&&word(object,0x13d4)==2&&word(object,0x1408)&&
#if ML_WORLD_STYLE_ENHANCED
       !sacred_attachment(a,u16(a,MOTION))&&!draw_double_attachment(a,u16(a,MOTION))&&
#endif
       (u16(a,MOTION)>>8!=5||u16(a,MOTION)<0x5e0)){
        back_rest.owner=a;back_rest.epoch=byte(a,AREA);back_rest.model=(u32)(uptr)object;
        for(unsigned i=0;i<12;++i)back_rest.pose[i]=real(object,0x40+4*i);
    }
    if(attachment_pose(a,role,pose,&joint,&closed))holster[ix].object=0;
    else if(!holster_pose(a,object,ix,prior,pose,&joint,&closed))return result;
#if ML_WORLD_STYLE_ENHANCED
    if(role==10&&u16(a,MOTION)==WORLD_RISE_SHEATHE_MOTION){
        /* MOT330 supplies the wrist transform. Keep the equipped GU
         * scabbard's own scale through the transfer and back to idle. */
        const unsigned rest=back_rest.owner==a&&back_rest.epoch==byte(a,AREA)&&
            back_rest.model==(u32)(uptr)object;
        for(unsigned i=8;i<=10;++i)pose[i]=rest?back_rest.pose[i]:real(object,0x40+4*i);
    }
#endif
    attachment_native[ix].object=(u32)(uptr)object;attachment_native[ix].owner=owner;
    for(unsigned i=0;i<12;++i)attachment_native[ix].pose[i]=word(object,0x40+4*i);
    attachment_native[ix].previous=word(object,0x13c8);
    attachment_native[ix].joint=word(object,0x13cc);
    attachment_native[ix].kind=word(object,0x13d4);
    attachment_native[ix].cache=word(object,0x1408);attachment_native[ix].active=1;
    for(u32 i=0;i<12;++i)*(float *)((uptr)object+0x40+4*i)=pose[i];
    put(object,0x13c8,word(object,0x13cc));put(object,0x13cc,joint);
    put(object,0x13d4,role==10||closed?2:1);put(object,0x1408,0);
    ((void (*)(void *,void *,u32))(*(uptr **)object)[0x48/4])(object,a,joint);
    /* The outer native update still owns weapon animation, visibility,
     * matrix evaluation and its base update. Never run those twice. */
    return result;
}
static u32 preview_equipment_motion(void *object,u32 owner,u32 c,u32 d)
{
    void *a=(void *)(uptr)owner;
    if(word(object,0x13d0)==9&&local_guild(a)){
        unsigned motion=u16(a,MOTION);float frame=real(a,FRAME);
#if ML_WORLD_STYLE_ENHANCED
        const MLAttachmentClip *sacred=sacred_attachment(a,motion);
        const MLAttachmentClip *scroll=draw_double_attachment(a,motion);
        if(motion==WORLD_RISE_SHEATHE_MOTION||sacred||scroll){
            unsigned target=0;
            if(sacred||scroll){
                const MLAttachmentClip *clip=sacred?sacred:scroll;
                const unsigned char *closed=sacred?rise_sacred_closed:rise_scroll_closed;
                unsigned n=frame>=0?(unsigned)frame:0;
                if(n>=clip->frames)n=clip->frames-1;
                target=!closed[clip->offset+n];
            }
            if(((u32 (*)(void *,u32))(main_base+0x953b10))(object,target)){
                if(u16(object,0x5f4)!=0xffffu)
                    ((NativeLayer)(main_base+0x954640))(object,1,0xffffu,0,0,0,1);
                if(u16(object,MOTION)!=target)
                    ((NativeLayer)(main_base+0x954640))(object,0,target,0,0,0,1);
                put(object,0x13c4,5000u+motion-0x500);
                return 0;
            }
        }
#endif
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
#include "world_adapter.inc"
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
    /* Native draw-X is action 3 in both movement states. R may still be
     * held by the sprint that already owns state 2 / action 2. */
    unsigned sprint_draw=current_state==2&&u16(a,ACTION)==2&&held==(ML_R|ML_X);
    if(world_book_double_draw(world_settings_active,world_scroll.blue)&&
       state==16&&action==3&&(held==ML_X||sprint_draw)&&!world.move&&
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
    if(world_art_reserve_b(a,state,action,flags))return 0;
#endif
    if(world_request(a,state,action,flags))return 0;
    if(state==1&&(action==6||action==13||action==14)&&u16(a,STATE)==16&&
       (held&ML_B)&&!(held&ML_R)){
        MLObservation roll=observe(a,1);
        if(roll.eligible&&world_attack_back(&roll))world_back_roll_arm(a,roll.heading);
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
static uptr __attribute__((pcs("aapcs-vfp"))) layer_hook(void *a,u32 layer,u32 motion,u32 flags,float blend,float start,float speed)
{
#if ML_WORLD_COMBAT
    if(layer==0&&motion!=0xffffu&&motion!=5000u+WORLD_BACK_ROLL_SLOT)
        world_back_roll_end(a);
    if(layer==0&&local_guild(a)){
        unsigned roll=world_back_roll_bind(a,motion);
        if(roll)motion=roll;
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
    uptr result=original_layer(a,layer,motion,flags,blend,start,speed);
    if(layer==0&&motion!=0xffffu&&local_guild(a)){
        if(bind_actor!=a){bind_actor=a;bind_generation=0;}
        ++bind_generation;
    }
    return result;
}
static u32 update(void *a,u32 b,u32 c,u32 d,NativeCall original)
{
    if(update_depth)return original(a,b,c,d);
    if(!local_guild(a)){
        if(controller.actor==(u32)(uptr)a)ml_reset(&controller);
#if ML_WORLD_COMBAT
#if ML_WORLD_STYLE_ENHANCED
        if(world_iai_put_away.actor==a)world_iai_put_away.actor=0;
#if ML_WORLD_INPUT_VM
        if(world_art_sheathe.actor==(u32)(uptr)a)world_art_sheathe=(WorldArtSheathe){0};
#endif
#endif
        if(world.actor==(u32)(uptr)a){
            world_physics_end(a);world_cleanup(a);world_follow_clear();
            world_normal_gauge_tenths=0;
            world_regen=world_helm_regen=world_regen_fraction=world_armor=0;w_reset(&world);
        }
#endif
        return original(a,b,c,d);
    }
    ++update_depth;
    MLObservation o=observe(a,1);
    if(seen_actor!=(u32)(uptr)a){seen_actor=(u32)(uptr)a;
        seen_native=seen_motion=0xffffffffu;
        log_event("local_actor",o.actor,o.native_action,o.motion,o.epoch);}
    if(o.eligible&&(o.native_action!=seen_native||o.motion!=seen_motion)){
        seen_native=o.native_action;seen_motion=o.motion;
        log_event("native_state",o.actor,o.native_action,o.motion,o.bind_generation);
    }
#if ML_WORLD_COMBAT
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
    world_art_sheathe_input(a,&o);
    if(world_art_sheathe_complete(a)){--update_depth;return 0;}
#endif
    if(world_update(a,&o)){--update_depth;return 0;}
#if ML_WORLD_INPUT_VM
    /* The source input VM owns ground requests. Keep unowned native
     * actions updating without also running the legacy GU queue layer. */
#if ML_WORLD_STYLE_ENHANCED
    --update_depth;
    u32 result=world_art_update(a,&o,b,c,d,original);
    world_dividing_hit_tick(a);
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
static u32 weapon(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_weapon);}
static u32 common1(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common1);}
static u32 common2(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common2);}
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
static u32 common_art(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common_art);}
#endif
static void restore(void)
{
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
    if(*(u32 *)(main_base+0x2ab670)!=0xe92d47f0u||*(u32 *)(main_base+0x2ab674)!=0xe24dd018u)return 0;
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
    if(*(u32 *)(main_base+0x3078b8)!=0xe92d4bf0u||*(u32 *)(main_base+0x3078bc)!=0xe28db018u)return 0;
    if(*(u32 *)(main_base+0x308b3c)!=0xe92d47f0u||*(u32 *)(main_base+0x308b40)!=0xed2d8b02u)return 0;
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
#if ML_WORLD_COMBAT && ML_WORLD_PRESENTATION
    volatile uptr *poly=(volatile uptr *)(main_base+0x1790c84+96);
    if(*poly!=main_base+0xab7f2c){restore();return 0;}
    world_original_poly=(int (*)(void *))*poly;
    uptr poly_update=(uptr)world_poly_update;
    patches[5]=forge_patch_create((void *)poly,&poly_update,4,0);patch_count=6;
    if(patches[5].address)forge_patch_enable(&patches[5]);
    if(!patches[5].enabled){restore();return 0;}
#if ML_WORLD_STYLE_ENHANCED
    volatile uptr *effect_update=(volatile uptr *)(main_base+0x1731578+0x24);
    if(*effect_update!=main_base+0x43224){restore();return 0;}
    world_original_rise_effect_tick=(NativeCall)*effect_update;
    uptr effect_detour=(uptr)world_rise_effect_tick;
    PublicPatch *effect_patch=patches+patch_count++;
    *effect_patch=forge_patch_create((void *)effect_update,&effect_detour,4,0);
    if(effect_patch->address)forge_patch_enable(effect_patch);
    if(!effect_patch->enabled||*effect_update!=effect_detour){restore();return 0;}
#endif
#endif
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED && ML_WORLD_INPUT_VM
    /* Native f_482da8 dispatches the shared Hunter Art state 0x4000 here. */
    volatile uptr *art_slot=vt+0x348/4;
    if(*art_slot!=main_base+0x2e3528){restore();return 0;}
    original_common_art=(NativeCall)*art_slot;
    uptr art_detour=(uptr)common_art;
    PublicPatch *art_patch=patches+patch_count++;
    *art_patch=forge_patch_create((void *)art_slot,&art_detour,4,0);
    if(art_patch->address)forge_patch_enable(art_patch);
    if(!art_patch->enabled||*art_slot!=art_detour){restore();return 0;}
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
    if(word((void *)main_base,0x280310)!=0xe92d4010u||
       word((void *)main_base,0x280314)!=0xed2d8b10u){restore();return 0;}
    forge_hook_create((void *)(main_base+0x280310),(void *)world_dividing_advance,(void **)&original_advance);
    if(!original_advance){restore();return 0;}
#endif
#endif
    if(!world_style_save_install(base)||!world_style_menu_install(base)){
        restore();log_event("world_style_install_failed",0,0,0,0);return 0;
    }
#if ML_WORLD_COMBAT && ML_WORLD_STYLE_ENHANCED
    if(!world_art_hooks()){restore();return 0;}
    world_scroll_voice_install();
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
