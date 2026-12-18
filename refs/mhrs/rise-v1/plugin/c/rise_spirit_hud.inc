/* Native hud5_l_sword uses one 128x24 frame sprite. Its resource alone
 * contains the extra image. Sharpness and CB retain their draw-code hooks. */
enum { RISE_SPIRIT_IMAGE=0x5491, RISE_SPIRIT_DRAW=0xa4fc9c, RISE_SPIRIT_RECT=0xa4fb58 };
static PublicPatch rise_spirit_vt[3];
static void *rise_spirit_owner,*rise_spirit_image;
static unsigned rise_spirit_gauge,rise_spirit_rank,rise_spirit_timer;

static void rise_spirit_snapshot(void *hud,void *polygon)
{
    rise_spirit_owner=rise_spirit_image=0;
    void *a=(void *)(uptr)world.actor;
    if(!rise_spirit_vt[2].enabled||!polygon||!local_guild(a)||world.epoch!=byte(a,AREA)||(int16_t)u16(a,HP)<=0)return;
    void *owner=(void *)(uptr)word(polygon,0x78);
    if(!owner||!word(owner,0x64))return;
    void *image=((void *(*)(void *,unsigned))(main_base+0xb80fd0))(owner,RISE_SPIRIT_IMAGE);
    if(!image||!word(image,0x28))return;
    rise_spirit_owner=owner;rise_spirit_image=image;
    unsigned gauge=word(a,0x2780),rank=word(hud,0xc0);
    /* GU debits Spirit I at entry. Keep that temporary debit off the
       HUD until the five-tick window closes or the thrust takes over. */
    if(world.keys.opening&&(world.keys.waiting&ML_R)&&u16(a,STATE)==16&&
       u16(a,ACTION)==16&&world.keys.gauge==gauge+15)gauge=world.keys.gauge;
    float current=real(hud,0xa4),maximum=real(hud,0xa8);
    rise_spirit_gauge=gauge<=100?gauge:100;
    rise_spirit_rank=rank<=3?rank:0;
    rise_spirit_timer=!(current>0&&maximum>0)?0:
        current>=maximum?100:(unsigned)(100.f*current/maximum+.5f);
}

static void rise_spirit_cell(void *node,void *context,unsigned cell)
{
    float x=(float)(2+132*(cell%15)),y=(float)(2+28*(cell/15));
    float uv[]={x,y,x+128.f,y+24.f};
    ((void (*)(void *,const float *))(main_base+RISE_SPIRIT_RECT))(node,uv);
    ((void (*)(void *,void *))(main_base+RISE_SPIRIT_DRAW))(node,context);
}

static void rise_spirit_sprite(void *node,void *context)
{
    unsigned id=word(node,0x100),overlay=id==RISE_SPIRIT_IMAGE||id==RISE_SPIRIT_IMAGE+1;
    if(!rise_spirit_owner||word(node,0x74)!=(uptr)world_spirit_gui||word(node,0x78)!=(uptr)rise_spirit_owner){
        ((void (*)(void *,void *))(main_base+RISE_SPIRIT_DRAW))(node,context);
        return;
    }
    if(real(node,0xb4)!=128.f||real(node,0xb8)!=24.f)return;
    static void *last_hud;
    static unsigned last_rank;
    if(last_hud!=rise_spirit_owner || last_rank!=rise_spirit_rank){
        last_hud=rise_spirit_owner;last_rank=rise_spirit_rank;
        log_event("rise_spirit_hud",(uptr)node,rise_spirit_rank,rise_spirit_gauge,rise_spirit_timer);
    }
    if(overlay && (!rise_spirit_gauge || (id==RISE_SPIRIT_IMAGE+1 && !world_spirit_glow)))return;
    unsigned source=word(node,0x104),colors[4];
    float uv[4];
    for(unsigned i=0;i<4;++i){
        uv[i]=real(node,0x10c+4*i);
        colors[i]=word(node,0xa4+4*i);
        put(node,0xa4+4*i,colors[i]|0x00ffffff);
    }
    put(node,0x100,RISE_SPIRIT_IMAGE);put(node,0x104,(uptr)rise_spirit_image);
    if(id==RISE_SPIRIT_IMAGE+1){
        for(unsigned i=0;i<4;++i)
            put(node,0xa4+4*i,(((colors[i]>>24)*world_spirit_glow/255)<<24)|0x00ffffff);
        rise_spirit_cell(node,context,505+rise_spirit_gauge);
    }else if(id==RISE_SPIRIT_IMAGE){
        rise_spirit_cell(node,context,404+rise_spirit_gauge);
    }else{
        rise_spirit_cell(node,context,rise_spirit_rank*101+rise_spirit_timer);
    }
    for(unsigned i=0;i<4;++i)put(node,0xa4+4*i,colors[i]);
    put(node,0x100,id);put(node,0x104,source);
    ((void (*)(void *,const float *))(main_base+RISE_SPIRIT_RECT))(node,uv);
}

static void rise_spirit_uninstall(void)
{
    for(unsigned i=0;i<3;++i)if(rise_spirit_vt[i].address){
        forge_patch_disable(&rise_spirit_vt[i]);forge_patch_destroy(&rise_spirit_vt[i]);
        rise_spirit_vt[i]=(PublicPatch){0};
    }
}
static void rise_spirit_install(void)
{
    /* All three native texture subclasses inherit uGUITexture::draw. */
    static const unsigned slots[]={0x176c21c,0x176c800,0x178fd04};
    uptr detour=(uptr)rise_spirit_sprite;
    for(unsigned i=0;i<3;++i){
        void *slot=(void *)(uptr)(main_base+slots[i]);
        if(word(slot,0)!=main_base+RISE_SPIRIT_DRAW){rise_spirit_uninstall();return;}
        rise_spirit_vt[i]=forge_patch_create(slot,&detour,4,0);
        if(rise_spirit_vt[i].address)forge_patch_enable(&rise_spirit_vt[i]);
        if(!rise_spirit_vt[i].enabled){rise_spirit_uninstall();return;}
    }
}
