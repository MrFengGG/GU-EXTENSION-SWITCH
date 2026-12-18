/* Translate the two physical shoulders only while GU reads the local
 * hunter's cJoyData. Town, the menu view and other weapons keep their input. */
typedef struct {
    u32 held, previous, pressed, released;
} RiseHunterJoy;

static struct {
    void *actor;
    unsigned area, split, previous, sheathe;
} rise_ls_input;
static void *rise_ls_input_owner;

extern _Bool forge_graphics_isMenuOpen(void);

static unsigned rise_ls_can_sheathe(void *actor,unsigned buttons)
{
    return (byte(actor,DRAWN)&1) && (buttons&LS_PAD_R) &&
        !(buttons&(SCROLL_PAD_L|0x400u|SCROLL_PAD_MENU)) &&
        !(u16(actor,STATE)==1&&(u16(actor,ACTION)==2||u16(actor,ACTION)==3));
}

static unsigned rise_ls_split_sheathe(unsigned buttons,const void *slot)
{
    if(buttons&(LS_PAD_ZR|SCROLL_PAD_FACE|SCROLL_PAD_B))return 0;
    void *a=world_scroll_actor();
    if(!a||!rise_ls_can_sheathe(a,buttons)||word(a,0x13c8)||(int16_t)u16(a,HP)<=0||
       world_scroll_menu_open()||forge_graphics_isMenuOpen())return 0;
    /* Polling can precede hunter input. A dash held through draw has no edge. */
    return (word(slot,0x1e0)&LS_PAD_R) ||
        (rise_ls_input.actor==a && rise_ls_input.area==byte(a,AREA) &&
         rise_ls_input.split && rise_ls_input.sheathe);
}

static u32 rise_ls_hunter_input(void *actor,u32 b,u32 c,u32 d)
{
    const uptr pad=word((void *)main_base,0x2126888);
    const void *slot=rise_ls_pad_slot();
    if(!installed||!pad||!slot||!local_guild(actor)||
       word(actor,0x13c8)||(int16_t)u16(actor,HP)<=0||
       world_scroll_menu_open()||forge_graphics_isMenuOpen()){
        if(actor==rise_ls_input.actor)rise_ls_input.actor=0;
        return original_hunter_input(actor,b,c,d);
    }

    RiseHunterJoy *joy=(RiseHunterJoy *)(pad+0x6b9c);
    const RiseHunterJoy raw=*joy;
    const unsigned buttons=word(slot,0x1d0), presses=word(slot,0x1e0);
    const unsigned drawn=byte(actor,DRAWN)&1, area=byte(actor,AREA);
    const unsigned split=ml_ls_split_option();
    const unsigned dash=rise_ls_dash_mask();
    const unsigned physical_dash=rise_ls_physical_dash(), physical_weapon=rise_ls_physical_weapon();
    /* Accept either reader's mask at the game boundary. Which physical
     * shoulder carries the weapon action is decided entirely here. */
    const unsigned weapon=dash|LS_JOY_WEAPON;
    const unsigned shoulders=LS_JOY_DASH_R|LS_JOY_DASH_ZR|LS_JOY_WEAPON;
    const unsigned menu_buttons=SCROLL_PAD_L|0x400u|SCROLL_PAD_MENU;
    const unsigned weapon_allowed=!(buttons&menu_buttons)&&
        !(rise_ls_blocked_faces&(LS_PAD_ZR|LS_PAD_VIRTUAL_WEAPON));

    if(actor!=rise_ls_input.actor||area!=rise_ls_input.area||split!=rise_ls_input.split){
        rise_ls_input.actor=actor;
        rise_ls_input.area=area;
        rise_ls_input.split=split;
        rise_ls_input.previous=0;
        rise_ls_input.sheathe=0;
    }

    if(!split||!rise_ls_can_sheathe(actor,buttons))
        rise_ls_input.sheathe=0;
    else if((presses&physical_dash)&&!(buttons&physical_weapon))
        rise_ls_input.sheathe=1;

    const unsigned sheathe=rise_ls_input.sheathe&&
        !(buttons&(physical_weapon|SCROLL_PAD_FACE|SCROLL_PAD_B));
    const unsigned weapon_held=(drawn||!split)&&weapon_allowed&&(buttons&physical_weapon);
    unsigned mapped=raw.held&~shoulders;
    if(!drawn&&(buttons&physical_dash))mapped|=dash;
    if(weapon_held)mapped|=weapon;
    if(sheathe)mapped|=LS_JOY_Y;

    const unsigned managed=shoulders|LS_JOY_Y;
    const unsigned previous=(raw.previous&~shoulders)|rise_ls_input.previous;
    joy->held=mapped;
    joy->previous=previous;
    joy->pressed=(raw.pressed&~shoulders)|
        (!drawn?(mapped&dash&~previous):0)|
        (weapon_held&&(presses&physical_weapon)?weapon:0)|
        (sheathe?LS_JOY_Y:0);
    joy->released=(raw.released&~managed)|(previous&~mapped&managed);
    rise_ls_input.previous=mapped&managed;

    rise_ls_input_owner=actor;
    const u32 result=original_hunter_input(actor,b,c,d);
    rise_ls_input_owner=0;
    *joy=raw;
    return result;
}

static u32 rise_ls_sword_input(void *actor,u32 b,u32 c,u32 d)
{
    if(rise_ls_input_owner&&actor==rise_ls_input_owner&&(byte(actor,DRAWN)&1)){
        const uptr options=word((void *)main_base,0x1897f78);
        const void *slot=rise_ls_pad_slot();
        const unsigned native_l3=options&&byte((void *)options,0x43fb)==1&&
            slot&&(word(slot,0x1d0)&2u);
        if(!(u16(actor,0x13f4)&LS_JOY_Y)&&!native_l3){
            /* The host translator can add a sheathe intent independently
             * after native button conversion. This style keeps the intents
             * from its mapped Y and GU's own sheathe controls. */
            put(actor,0x1414,word(actor,0x1414)&~((1u<<13)|(1u<<14)));
            put(actor,0x141c,word(actor,0x141c)&~(1u<<(0x5c-0x40)));
            put(actor,0x2500,word(actor,0x2500)&~0x20000u);
        }
    }
    return original_sword_input(actor,b,c,d);
}

static unsigned rise_ls_install_input(void)
{
    const u32 *entry=(const u32 *)(main_base+0x2a79cc);
    volatile uptr *mapper=(volatile uptr *)(main_base+VT+0x22c);
    const unsigned native=entry[0]==0xe92d4ff0u&&entry[1]==0xe24dd014u;
    const unsigned chained=entry[0]==0xe51ff004u&&entry[1]&&!(entry[1]&3)&&
        entry[2]==0xe1a04000u&&entry[3]==0xe59f05f0u;
    if((!native&&!chained)||*mapper!=main_base+0x1199114u)return 0;
    forge_hook_create((void *)entry,(void *)rise_ls_hunter_input,(void **)&original_hunter_input);
    if(!original_hunter_input)return 0;

    original_sword_input=(NativeCall)*mapper;
    const uptr detour=(uptr)rise_ls_sword_input;
    PublicPatch *patch=patches+patch_count++;
    *patch=forge_patch_create((void *)mapper,&detour,4,0);
    if(patch->address)forge_patch_enable(patch);
    return patch->enabled&&*mapper==detour;
}
