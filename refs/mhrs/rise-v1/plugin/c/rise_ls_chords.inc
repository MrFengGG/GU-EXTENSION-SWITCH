/* The gameplay pad is sampled before cJoyData is consumed by the hunter.
 * Delay a single X/A by the existing four-update chord grace, so the second
 * face can commit a scroll swap without first spending a Wirebug. */
enum { LS_PAD_ZL=0x400, LS_JOY_ZL=0x200 };
static unsigned rise_natural_cast_ready(void *actor);
static unsigned rise_travel_start(void *actor,unsigned kind,float input_frame);
static unsigned rise_ledge_wirefall_input(void *actor);
extern void ml_ls_common_buffer_swap(void *actor);
static unsigned rise_travel_airborne(void *actor);
static unsigned rise_travel_attack_owned(void *actor);
static unsigned travel_air_input(void *actor,unsigned pressed,unsigned held);
static unsigned world_silk_request(void *actor,unsigned blue,unsigned face,float frame);
static struct {
    void *actor;
    unsigned area, mode, previous, single, binding, request_drawn;
    unsigned recovery_action, solo_zl;
    float recovery_grace;
    float elapsed,frame;
} rise_chord;

static unsigned rise_ls_wire_chords(void *actor,void *map,void *slot,unsigned raw)
{
    unsigned mode=rise_ls_control_mode;
    unsigned area=actor?byte(actor,AREA):0;
    unsigned ready=mode&&actor&&(int16_t)u16(actor,HP)>0&&!world_scroll_menu_open()&&
        !(raw&SCROLL_PAD_MENU);
    if(mode==1&&ml_ls_item_weapon_sample(0))raw|=LS_PAD_VIRTUAL_WEAPON;
    if(!ready||rise_chord.actor!=actor||rise_chord.area!=area||rise_chord.mode!=mode){
        rise_chord.actor=ready?actor:0;
        rise_chord.area=area;
        rise_chord.mode=mode;
        rise_chord.single=0;
        rise_chord.recovery_grace=0.f;
        rise_chord.solo_zl=0;
        rise_chord.previous=raw;
        rise_ls_blocked_faces=0;
        if(!ready)return 0;
    }
    unsigned faces=raw&SCROLL_PAD_FACE;
    unsigned fresh=faces&~rise_chord.previous;
    unsigned available=faces&~rise_ls_blocked_faces;
    rise_ls_blocked_faces&=raw;
    unsigned wire=(raw&LS_PAD_ZL)!=0;
    unsigned new_buttons=raw&~rise_chord.previous;
    if(!wire && new_buttons)rise_ls_blocked_faces|=travel_air_input(actor,new_buttons,raw);
    const unsigned recover=wire&&(raw&SCROLL_PAD_B)&&(new_buttons&(LS_PAD_ZL|SCROLL_PAD_B));
    unsigned claimed=0;
    if(u16(actor,STATE)==64){
        unsigned action=u16(actor,ACTION);
        if(recover){
            rise_chord.recovery_action=action;
            rise_chord.recovery_grace=7.f;
        }
        if(rise_chord.recovery_grace>0.f &&
           (action==rise_chord.recovery_action ||
            (rise_chord.recovery_action==4 && action==119) ||
            (rise_chord.recovery_action==5 && action==120))){
            rise_ls_blocked_faces|=raw&SCROLL_PAD_B;
            rise_chord.single=0;
            claimed=rise_travel_start(actor,3,real(actor,FRAME));
            if(claimed)rise_chord.recovery_grace=0.f;
            else{
                float step=real(actor,0x1c);
                rise_chord.recovery_grace-=step>0.f&&step<=6.f?step:1.f;
            }
        }else rise_chord.recovery_grace=0.f;
    }else{
        rise_chord.recovery_grace=0.f;
        if(recover&&rise_ledge_wirefall_input(actor))rise_ls_blocked_faces|=SCROLL_PAD_B;
    }
    const unsigned aim_key=mode==1?0x800u|LS_PAD_VIRTUAL_WEAPON:0x800u;
    /* GU can bind Target Camera to ZL. Defer its edge until we know that
       this press was a solo tap, while the mod continues to see raw ZL. */
    const unsigned zl_edge=new_buttons&LS_PAD_ZL;
    if(zl_edge)rise_chord.solo_zl=1;
    if(wire&&(raw&(SCROLL_PAD_FACE|SCROLL_PAD_B|aim_key)))rise_chord.solo_zl=0;
    const unsigned solo_release=!wire&&(rise_chord.previous&LS_PAD_ZL)&&rise_chord.solo_zl;
    if(solo_release)rise_chord.solo_zl=0;
    if(wire&&!claimed&&(new_buttons&aim_key)&&!(byte(actor,DRAWN)&1)){
        rise_ls_blocked_faces|=raw&aim_key;
        claimed=rise_travel_start(actor,2,real(actor,FRAME));
    }
    if(wire&&fresh&&available)
        rise_ls_blocked_faces|=faces;
    if(rise_chord.single){
        float step=real(actor,0x1c);
        rise_chord.elapsed+=step>0&&step<60?step:1;
    }
    if(claimed || u16(actor,STATE)==64){
        rise_chord.single=0;
    }else if(wire&&fresh&&available&&faces!=SCROLL_PAD_FACE&&rise_natural_cast_ready(actor)){
        /* These commands open at F0, and natural fall has no scroll swap. */
        rise_chord.single=0;
        rise_travel_start(actor,faces==SCROLL_PAD_X?0:1,real(actor,FRAME));
    }else if(wire&&fresh&&faces==SCROLL_PAD_FACE&&
       (fresh==SCROLL_PAD_FACE || (rise_chord.single && rise_chord.elapsed<=WORLD_CHORD_GRACE+.01f))){
        unsigned context=world_scroll_chord_window(actor);
        if(context)world_scroll_accept_chord(actor,context);
        else ml_ls_common_buffer_swap(actor);
        rise_chord.single=0;
    }else if(wire&&fresh&&!rise_chord.single&&available&&faces!=SCROLL_PAD_FACE){
        rise_chord.single=fresh;
        rise_chord.binding=bind_generation;
        rise_chord.elapsed=0;
        rise_chord.frame=real(actor,FRAME);
        rise_chord.request_drawn=byte(actor,DRAWN)&1;
    }
    if(rise_chord.single&&(!wire||!(faces&rise_chord.single)||rise_chord.elapsed>=WORLD_CHORD_GRACE-.01f)){
        if(rise_chord.binding==bind_generation&&rise_chord.request_drawn==(byte(actor,DRAWN)&1)&&
           u16(actor,STATE)!=64){
            unsigned face=rise_chord.single==SCROLL_PAD_X?ML_X:ML_A;
            if(byte(actor,DRAWN)&1)world_silk_request(actor,world_scroll.blue,face,rise_chord.frame);
            else rise_travel_start(actor,face==ML_X?0:1,rise_chord.frame);
        }
        rise_chord.single=0;
    }
    rise_chord.previous=raw;
    /* Keep L and the d-pad available to GU's item selector. */
    world_scroll.previous=raw;
    world_scroll.owned=world_scroll.chord_owned=world_scroll.chord.face=0;
    world_scroll.replay_face=world_scroll.replay_l=0;
    world_scroll.chord_mask=(rise_ls_blocked_faces&SCROLL_PAD_X?0x20u:0u)|
        (rise_ls_blocked_faces&SCROLL_PAD_A?0x100u:0u)|(rise_ls_blocked_faces&SCROLL_PAD_B?0x80u:0u)|
        (rise_ls_blocked_faces&0x800u?0x800u:0u);
    if(rise_ls_blocked_faces){
        world_scroll_consume_faces(map,slot,rise_ls_blocked_faces);
        world_scroll_filter_buttons((void *)((uptr)map+0x58),world_scroll.chord_mask);
    }
    if(zl_edge || solo_release){
        void *item=(void *)((uptr)map+0x58);
        for(unsigned offset=4;offset<=0x10;offset+=4){
            unsigned buttons=word(map,offset), items=word(item,offset);
            if(solo_release && (offset==4 || offset==0xc)){
                buttons|=LS_JOY_ZL;
                items|=LS_JOY_ZL;
            }else if(offset==0xc || (solo_release && offset==0x10)){
                buttons&=~LS_JOY_ZL;
                items&=~LS_JOY_ZL;
            }
            put(map,offset,buttons);
            put(item,offset,items);
        }
        const unsigned pressed=word(slot,0x1e0);
        put(slot,0x1e0,solo_release?pressed|LS_PAD_ZL:pressed&~LS_PAD_ZL);
    }
    return 1;
}

