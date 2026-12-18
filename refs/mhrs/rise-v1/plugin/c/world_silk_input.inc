/* Cmd37 (X slot) and Cmd38 (A slot) are separate from scroll swap.
 * Only commit a buffered press while its original GU binding is live. */
static struct {
    void *actor;
    unsigned area,book,move,motion,action,bind,open,end;
} silk_pending;

static unsigned world_silk_slot_ready(uptr bank,unsigned slot,unsigned length)
{
    if(!bank||u16((void *)bank,6)<=slot)return 0;
    const void *header=(const void *)(uptr)word((void *)bank,8+4*slot);
    return header&&word(header,8)==length;
}

static unsigned world_serene_links_ready(void *actor)
{
    uptr resource=word(actor,0xf18);
    uptr bank=resource?word((void *)resource,0x64):0;
    for(unsigned source=W_SERENE_LINK_RISING;source<=W_SERENE_LINK_STEP;++source){
        const WClip *clip=w_clip(source);
        if(!world_silk_slot_ready(bank,clip->slot,clip->length))return 0;
    }
    return world_silk_slot_ready(bank,WORLD_SERENE_DIVIDING_SLOT,147)&&
        world_silk_slot_ready(bank,WORLD_DIVIDING_STEP_SLOT,175);
}

static unsigned world_thrust_links_ready(void *actor)
{
    uptr resource=word(actor,0xf18);
    uptr bank=resource?word((void *)resource,0x64):0;
    for(unsigned source=W_TEMPERED_THRUST_UPPER;source<=W_TEMPERED_THRUST_SPIRIT;++source){
        const WClip *clip=w_clip(source);
        if(!world_silk_slot_ready(bank,clip->slot,clip->length))return 0;
    }
    return 1;
}

static unsigned world_silk_request(void *actor,unsigned blue,unsigned face,float frame)
{
    if(!actor||!local_guild(actor)||world_scroll_menu_open()||!(byte(actor,DRAWN)&1)||
       (word(actor,AIR)&0x400)||(int16_t)u16(actor,HP)<=0||!world_ready(actor))return 0;
    /* Silkbind recovery can offer a scroll swap without offering another cast. */
    if(world.move==W_SILK)return 0;
    unsigned source;
    if(face==ML_X){
        unsigned setting=gu_native_mod_settings_v1(WORLD_SETTINGS_READ,WORLD_RED_SILK_X+!!blue,0);
        source=setting==2?W_KICK_DRAW:setting==1?W_SAKURA_DRAW:W_TEMPERED;
    }else if(face==ML_A)
        source=gu_native_mod_settings_v1(WORLD_SETTINGS_READ,WORLD_RED_SILK_A+!!blue,0)?W_HARVEST:W_SERENE_WAIT;
    else return 0;
    void *resource=(void *)(uptr)word(actor,0xf04+20);
    void *bank=(void *)(uptr)word(resource,0x64);
    void *hdp=(void *)(uptr)word((void *)(uptr)word(actor,0x3198),0x64);
    if(word(hdp,8)<137)return 0;
    for(unsigned id=W_TEMPERED;id<=W_KICK_HELM_GLIDE;++id){
        const WClip *clip=w_clip(id);
        if(!world_silk_slot_ready((uptr)bank,clip->slot,clip->length))return 0;
    }
    unsigned action=u16(actor,ACTION),motion=u16(actor,MOTION);
    ScrollAttackWindow window={0};
    unsigned context=world_scroll_context(actor,frame,&window,1);
    if(context==SCROLL_FROM_SACRED){
        if(!w_sacred_silk_window(&world,face,&window.open,&window.pre))return 0;
    }else if(context!=SCROLL_FROM_IDLE&&context!=SCROLL_FROM_ATTACK)return 0;
    /* atk_111 opens the two Wirebug attacks with a shorter buffer than
     * its swap. The motion offset remains shared. */
    if(action==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion))window.pre=10;
    if(!(frame>=0&&frame<100000)||frame<window.open-window.pre)return 0;
    if(world_wire_available(actor,face==ML_X?1:2)){
        silk_pending.actor=actor;silk_pending.book=blue;silk_pending.move=source;
        silk_pending.area=byte(actor,AREA);silk_pending.action=action;silk_pending.motion=motion;
        silk_pending.bind=bind_generation;silk_pending.open=window.open;
        silk_pending.end=window.end;
    }
    return 1;
}

static unsigned world_silk_start(void *actor,const WObservation *o)
{
    if(!silk_pending.actor)return 0;
    unsigned move=silk_pending.move;
    if(silk_pending.actor!=actor || silk_pending.book!=o->blue_scroll || silk_pending.area!=o->base.epoch ||
       silk_pending.action!=o->base.native_action || silk_pending.motion!=o->base.motion ||
       silk_pending.bind!=bind_generation || !o->drawn || !o->grounded || !o->alive ||
       !o->resources_ready || o->scroll_target || world_scroll_menu_open() ||
       (silk_pending.end&&o->base.animation_frame>=(float)silk_pending.end+1.f) ||
       !world_wire_available(actor,move==W_HARVEST||move==W_SERENE_WAIT?2:1)){
        silk_pending.actor=0;return 0;
    }
    if(o->base.animation_frame<silk_pending.open)return 0;
    silk_pending.actor=0;
    return move;
}
