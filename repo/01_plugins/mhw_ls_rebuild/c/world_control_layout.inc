/* Only the local weapon interpreter sees the translated joy packet. */
enum {
    PAD_RUN=0x200, PAD_SPIRIT=0x800, PAD_FACE=0xf000, PAD_UI=0x509,
    JOY_RUN=0x40, JOY_ALT_RUN=0x800, JOY_WEAPON=0x8000, JOY_SHEATHE=0x10
};
typedef struct {u32 held,previous,pressed,released;} WorldJoy;
extern _Bool forge_graphics_isMenuVisible(void);
static NativeCall native_hunter_input,native_sword_input;
static void *layout_actor,*layout_reader;
static unsigned layout_area,layout_previous,layout_sheathing,layout_draw;
static void *world_pad_slot(void)
{
    void *pad=(void *)word((void *)main_base,0x2126888);
    if(!pad)return 0;
    unsigned index=word(pad,0x6b60);
    return index<9?(void *)((uptr)pad+index*0xb50):0;
}
static u32 layout_read_sword(void *a,u32 b,u32 c,u32 d)
{
    if(layout_reader==a && (byte(a,DRAWN)&1) && !(u16(a,0x13f4)&JOY_SHEATHE)){
        void *options=(void *)word((void *)main_base,0x1897f78);
        void *slot=world_pad_slot();
        if(!(options && byte(options,0x43fb)==1 && slot && (word(slot,0x1d0)&2))){
            put(a,0x1414,word(a,0x1414)&~0x6000u);
            put(a,0x141c,word(a,0x141c)&~(1u<<28));
            put(a,0x2500,word(a,0x2500)&~0x20000u);
        }
    }
    return native_sword_input(a,b,c,d);
}
static unsigned ordinary_sheath(void *a)
{
    return (u16(a,STATE)==1 && u16(a,ACTION)==3) || u16(a,MOTION)==0x52a;
}
static void *item_input_actor;
static unsigned item_input_area,item_wait_release;
static u32 layout_read_hunter(void *a,u32 b,u32 c,u32 d)
{
    void *slot=world_pad_slot();
    if(!installed || !slot || !local_guild(a) ||
       word(a,0x13c8) || (int16_t)u16(a,HP)<=0 || forge_graphics_isMenuVisible()){
        if(a==item_input_actor){item_input_actor=0;item_wait_release=0;}
        if(a==layout_actor){layout_actor=0;layout_draw=0;}
        return native_hunter_input(a,b,c,d);
    }
    unsigned area=byte(a,AREA);
    if(layout_actor!=a || layout_area!=area){
        layout_actor=a;layout_area=area;layout_previous=0;layout_sheathing=0;
    }
    void *pad=(void *)word((void *)main_base,0x2126888);
    WorldJoy *joy=(WorldJoy *)((uptr)pad+0x6b9c);
    WorldJoy raw=*joy;
    if(item_input_actor!=a || item_input_area!=area){
        item_input_actor=a;item_input_area=area;item_wait_release=0;
    }
    unsigned busy=ordinary_sheath(a);
    unsigned y_down=(raw.held&JOY_SHEATHE)!=0;
    if(!y_down)item_wait_release=0;
    else if(busy)item_wait_release=1;
    unsigned drop_y=busy || item_wait_release;
    if(!world_split_controls()){
        layout_actor=0;layout_draw=0;
        if(!drop_y)return native_hunter_input(a,b,c,d);
        joy->held&=~JOY_SHEATHE;joy->previous&=~JOY_SHEATHE;
        joy->pressed&=~JOY_SHEATHE;joy->released&=~JOY_SHEATHE;
        u32 result=native_hunter_input(a,b,c,d);
        *joy=raw;
        return result;
    }
    void *options=(void *)word((void *)main_base,0x1897f78);
    unsigned dash=options && byte(options,0x446e)?JOY_ALT_RUN:JOY_RUN;
    unsigned held_now=word(slot,0x1d0),edge=word(slot,0x1e0);
    unsigned drawn=byte(a,DRAWN)&1, ui=held_now&PAD_UI;
    unsigned shoulders=JOY_RUN|JOY_ALT_RUN|JOY_WEAPON;
    unsigned weapon=drawn && !ui && (held_now&PAD_SPIRIT)?dash|JOY_WEAPON:0;
    unsigned running=!drawn && (held_now&PAD_RUN)?dash:0;
    if(!drawn || !(held_now&PAD_RUN) || ui ||
       (u16(a,STATE)==1 && (u16(a,ACTION)==2 || u16(a,ACTION)==3)))layout_sheathing=0;
    else if((edge&PAD_RUN) && !(held_now&PAD_SPIRIT))layout_sheathing=1;
    unsigned sheathe=layout_sheathing && !(held_now&(PAD_SPIRIT|0x7000))?JOY_SHEATHE:0;
    layout_draw=!drawn && !ui && !(held_now&PAD_FACE) && (edge&PAD_SPIRIT);
    unsigned mapped=(raw.held&~shoulders)|running|weapon|sheathe;
    unsigned previous=(raw.previous&~shoulders)|layout_previous;
    joy->held=mapped;
    joy->previous=previous;
    joy->pressed=(raw.pressed&~shoulders)|(running&~previous)|
                 ((edge&PAD_SPIRIT)?weapon:0)|sheathe;
    unsigned managed=shoulders|JOY_SHEATHE;
    joy->released=(raw.released&~managed)|(previous&~mapped&managed);
    if(drop_y){
        joy->held&=~JOY_SHEATHE;joy->previous&=~JOY_SHEATHE;
        joy->pressed&=~JOY_SHEATHE;joy->released&=~JOY_SHEATHE;
    }
    layout_previous=mapped&managed;
    layout_reader=a;
    u32 result=native_hunter_input(a,b,c,d);
    layout_reader=0;
    *joy=raw;
    return result;
}
/* uUIQuestStartMenu polls the native chat shortcut outside the hunter input
 * interpreter. Only the opening poll sees this filtered edge. The chat panel's
 * menu command, the hub and the weapon interpreter all keep their own inputs. */
static void (*native_chat_poll)(void *);
static void layout_chat_poll(void *panel)
{
    void *pad=(void *)word((void *)main_base,0x188c670);
    WorldJoy *joy=pad?(WorldJoy *)((uptr)pad+0x6b9c):0;
    if(installed && joy && (joy->pressed&PAD_SPIRIT) && world_split_controls()){
        void *manager=(void *)word((void *)main_base,0x1885b58);
        void *hunter=manager?((void *(*)(void *))(main_base+0x276278))(manager):0;
        if(local_guild(hunter)){
            joy->pressed&=~PAD_SPIRIT;
            native_chat_poll(panel);
            joy->pressed|=PAD_SPIRIT;
            return;
        }
    }
    native_chat_poll(panel);
}
static unsigned install_chat_poll(void)
{
    const u32 *code=(const u32 *)(main_base+0x678894);
    if(code[0]!=0xe92d4070u || code[1]!=0xe1a04000u ||
       *(const u32 *)(main_base+0x678990)!=0xebff9c1bu)return 0;
    forge_hook_create((void *)code,(void *)layout_chat_poll,(void **)&native_chat_poll);
    return native_chat_poll!=0;
}
static unsigned install_layout(void)
{
    const u32 *code=(const u32 *)(main_base+0x2a79cc);
    volatile uptr *mapper=(volatile uptr *)(main_base+VT+0x22c);
    unsigned stock=code[0]==0xe92d4ff0 && code[1]==0xe24dd014;
    unsigned chained=code[0]==0xe51ff004 && code[1] && !(code[1]&3) &&
                     code[2]==0xe1a04000 && code[3]==0xe59f05f0;
    if(!(stock||chained) || *mapper!=main_base+0x1199114u)return 0;
    forge_hook_create((void *)code,(void *)layout_read_hunter,(void **)&native_hunter_input);
    if(!native_hunter_input)return 0;
    native_sword_input=(NativeCall)*mapper;
    uptr replacement=(uptr)layout_read_sword;
    PublicPatch *entry=patches+patch_count++;
    *entry=forge_patch_create((void *)mapper,&replacement,4,0);
    if(entry->address)forge_patch_enable(entry);
    return entry->enabled && *mapper==replacement && install_chat_poll();
}
