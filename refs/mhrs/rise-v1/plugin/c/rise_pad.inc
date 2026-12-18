/* Sunbreak Switch PadTypes use the same two-band SDK wave format as GU.
 * Motion ticks provide anticipation. Only collision callbacks confirm impact. */
#include "rise_pad_waves.h"
enum RisePadCue { PAD_SWING, PAD_CHARGE, PAD_BLADE, PAD_FOLLOW, PAD_FRAME, PAD_COUNTER };
static float world_elapsed; /* Advanced once per local game tick by world_follow_tick. */
static unsigned rise_pad_slot(void *actor)
{
    unsigned raw=*(const uint16_t *)((uptr)actor+MOTION);
    return ml_ls_motion_source_slot((u32)(uptr)actor,raw);
}

static void rise_pad_play(void *actor,unsigned type,enum RisePadCue cue)
{
    static const uint32_t *const waves[]={
        [7]=rumble_ls_7,[9]=rumble_ls_9,[10]=rumble_ls_10,[13]=rumble_ls_13,
        [14]=rumble_ls_14,[15]=rumble_ls_15,[18]=rumble_ls_18
    };
    static struct { void *owner; unsigned area,sample,priority;float until; } previous;
    if(!local_guild(actor)||(int16_t)u16(actor,HP)<=0)return;
    void *sound=*(void **)(main_base+0x1896f5c);
    void **address=*(void ***)(main_base+0x183cbfc);
    if(!sound||!byte(sound,0x1c20)||!address||!*address)return;

    unsigned priority=cue>=PAD_FRAME||type!=14?3:cue==PAD_SWING?1:2;
    unsigned elapsed=sample_sequence-previous.sample;
    if(actor==previous.owner&&byte(actor,AREA)==previous.area&&
       ((!elapsed&&priority<=previous.priority)||(world_elapsed<previous.until&&priority<previous.priority)))return;
    previous.owner=actor;previous.area=byte(actor,AREA);previous.sample=sample_sequence;
    previous.priority=priority;
    /* One 4-byte sample every 5 ms. The third SDK header word is byte length. */
    previous.until=world_elapsed+waves[type][2]*.00125f;
    float strength=cue==PAD_SWING?.38f:cue==PAD_FOLLOW?.42f:type==14?.7f:1.f;
    const float gain[2]={strength,strength};
    ((NativeCall)(main_base+0xbac628))(*address,0,(uptr)waves[type],(uptr)gain);
    ((NativeCall)(main_base+0xbac764))(*address,0,0,0);
    log_event("rise_pad",(uptr)actor,type,cue,(rise_pad_slot(actor)<<16)|(unsigned)real(actor,FRAME));
}

static void rise_pad_swap(void *actor)
{
    rise_pad_play(actor,14,PAD_SWING);
}

static void shake_contact(void *,void *,int,unsigned);
static void rise_pad_contact(void *actor,void *attack,unsigned kind,int hit)
{
    /* One attack ID can intersect multiple parts or targets. Shell IDs are
     * independent of the hunter's current motion and may arrive after a cancel. */
    static struct {void *actor,*attack;unsigned area,id,sample;} seen[16];
    unsigned area=byte(actor,AREA),id=u16(attack,0x34);
    unsigned index=(((uptr)attack>>4)^id)%16;
    if(seen[index].actor==actor&&seen[index].attack==attack&&seen[index].area==area&&
       seen[index].id==id&&sample_sequence-seen[index].sample<120)return;
    seen[index]=(typeof(seen[0])){actor,attack,area,id,sample_sequence};
    unsigned type=14;
    unsigned slot=rise_pad_slot(actor);
    if(!kind){
        shake_contact(actor,attack,hit,slot);
        /* MOT112: GU copies the unscaled HDP motion value into attack+0x9c.
         * Its F36 and F72 contacts carry 30 and 56 respectively. Collision
         * can run fractionally before the displayed F72. */
        if(slot==41||slot==58||(slot==46&&u16(attack,0x9c)==56))type=7;
        else if(hit==W_SACRED_SECOND_HIT)type=world.source==W_SACRED_FINAL?18:15;
        else if(hit==W_SACRED_THIRD_HIT)type=9;
    }
    rise_pad_play(actor,type,kind?PAD_FOLLOW:PAD_BLADE);
}

/* The special frame rows are authored PadType events. The remaining rows
 * add one light tap at a slash, cast, step or sheath cue. No locomotion or
 * hold loop is a cue. Attack links without their own swing use their successor. */
typedef struct {unsigned char frame,type;} RisePadMotion;
static const RisePadMotion rise_pad_motion[]={
    [30]={36,10},[230]={72,10},[55]={0,15},
    [33]={48,14},[34]={44,14},[35]={21,14},[36]={15,14},[37]={11,14},
    [38]={24,14},[39]={20,14},[40]={11,14},[41]={20,14},[42]={18,14},
    [43]={18,14},[44]={16,14},[45]={16,14},[46]={31,14},
    [113]={23,14},[185]={23,14},[216]={35,14},[217]={51,14},[218]={27,14},
    [82]={25,14},[92]={30,14},[289]={15,14},
    [94]={6,14},[96]={17,14},[28]={1,14},[29]={1,14},[97]={7,14},
    [98]={6,14},[99]={44,14},[100]={2,14},
    [224]={11,14},[246]={20,14},[238]={29,14},
    [239]={23,14},[240]={23,14},[241]={23,14},[245]={23,14},
    [208]={41,14},[209]={12,14},[212]={10,14},[213]={20,14},
    [214]={23,14},[215]={6,14},[248]={11,14},[249]={11,14},
    [250]={11,14},[251]={11,14},[247]={37,14},[278]={16,14},
    [16]={15,14},[17]={4,14},[18]={12,14},[20]={8,14},[21]={14,14},
    [23]={0,14},[24]={14,14},[25]={0,14},[27]={12,14},
    [53]={2,14},[54]={14,14},[56]={2,14},[57]={7,14},[58]={20,14},
    [47]={1,14},[48]={1,14},[49]={1,14},[50]={1,14},
    [86]={23,14},[87]={23,14},
    [88]={23,14},[89]={23,14}
};
/* Native requests follow the equipped hunter. The motion clock, not
 * collision count, owns exertions. Hit reactions interrupt ordinary effort. */
static void rise_hunter_voice(void *a,unsigned id)
{
    void *bank=(void *)(uptr)word(a,0x1290);
    void *manager=(void *)(uptr)word((void *)main_base,0x1896f5c);
    if(!manager||!bank||word(bank,0)!=main_base+0x1794210||(byte(bank,0x50)&0x51)!=1)return;
    ((void (*)(void *,unsigned,void *,unsigned,void *,void *,int))(main_base+0x4eea18))
        (manager,byte(a,0x111a)?13:12,bank,id,a,a,-1);
    log_event("rise_hunter_voice",(uptr)a,id,u16(a,MOTION),(unsigned)real(a,FRAME));
}

#include "std_hunter_voice.inc"

static void rise_pad_motion_tick(void *actor)
{
    static struct {void *owner;unsigned area,slot,bind,played;float previous;} track;
    unsigned slot=rise_pad_slot(actor),area=byte(actor,AREA);
    if(track.owner!=actor||track.area!=area||track.slot!=slot||track.bind!=rise_audio_generation){
        track=(typeof(track)){actor,area,slot,rise_audio_generation,0,-1.f};
        if(slot<sizeof(rise_pad_motion)/sizeof(*rise_pad_motion)){
            unsigned raw=*(const uint16_t *)((uptr)actor+MOTION);
            if(rise_audio_native_motion==5000u+raw-0x500u){
                if(rise_audio_start>rise_pad_motion[slot].frame)track.played=1;
                track.previous=rise_audio_start-.01f;
            }
        }
    }
    float now=real(actor,FRAME);
    if(now>track.previous){
        hunter_motion_voice(actor,slot,track.previous,now);
        track.previous=now;
    }
    if(track.played||slot>=sizeof(rise_pad_motion)/sizeof(*rise_pad_motion))return;
    RisePadMotion key=rise_pad_motion[slot];
    if(!key.type||!(real(actor,FRAME)>=key.frame))return;
    track.played=1;
    rise_pad_play(actor,key.type,key.type==14?PAD_SWING:PAD_FRAME);
}
