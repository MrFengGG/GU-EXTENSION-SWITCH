/* The small sound, insect and landing resources have one native owner.
 * Keep that reference while the mixer can still have outstanding voices.
 * The large quest-only effect bank is managed separately in quest_bank.inc. */
enum { STD_FIELD, STD_ATTACK, STD_EXTRA, STD_LANDING, STD_WIRE, STD_CHARGE, STD_WORLD };
static const unsigned char std_core_offsets[]={0,4,21,52,56,70,75,103};
static void *std_core;
static unsigned std_core_ready, std_core_failed, std_core_active;
static void *std_wire_pel,*std_landing_pel;
static unsigned std_wire_index,std_landing_index;
static void std_clear_core_effects(void);
extern void forge_log(int,const char *,...);

/* Each group keeps the original dependency order and ends in its own
 * SRQR or PEL. A missing particle must not disable unrelated sounds. */
static void **std_core_part(unsigned part)
{
    std_core_active=1;
    unsigned bit=1u<<part;
    if(std_core_failed&bit)return 0;
    if(!std_core){
        void *rm=*(void **)(main_base+0x2126a64);
        if(!rm)return 0;
        uptr *vt=*(uptr **)rm;
        std_core=((void *(*)(void *,void *,const char *,unsigned))vt[0x30/4])
            (rm,(void *)(main_base+0x2124df0),"arc/forge/rise_ls_core",2);
        if(!std_core)return 0;
        forge_log(1,"[rise-ls] queued core");
    }
    unsigned first=std_core_offsets[part],end=std_core_offsets[part+1];
    unsigned flags=byte(std_core,0x50);
    if(flags&0x50)goto failed;
    if(!(flags&1))return 0;
    void **children=*(void ***)((uptr)std_core+0x64);
    if(word(std_core,0x68)!=std_core_offsets[STD_WORLD+1]||!children)goto failed;
    if(std_core_ready&bit)return children+first;
    for(unsigned i=first;i<end;i++){
        if(!children[i])return 0;
        flags=byte(children[i],0x50);
        if(flags&0x50)goto failed;
        if(!(flags&1))return 0;
    }
    std_core_ready|=bit;
    return children+first;
failed:
    forge_log(3,"[rise-ls] invalid core group=%u flags=%u count=%u",part,flags,word(std_core,0x68));
    std_core_failed|=bit;
    return 0;
}

static void *std_sound_request(unsigned part,const char *path)
{
    void **children=std_core_part(part);
    if(!children)return 0;
    void *r=children[std_core_offsets[part+1]-std_core_offsets[part]-1];
    if(word(r,0)==main_base+0x1794210&&world_resource_path((const char *)r+8,path))return r;
    std_core_failed|=1u<<part;
    forge_log(3,"[rise-ls] wrong sound request group=%u",part);
    return 0;
}

static int std_can_drop_pel(void)
{
    return word((void *)main_base,0x326c78)==0xe92d4070u &&
           word((void *)main_base,0x326c7c)==0xe1a05001u;
}

static int std_slot_owned(void *manager,void *handle,void *pel,unsigned index)
{
    if(!handle || !pel || !manager || manager!=*(void **)(main_base+0x188a0d4) ||
       manager!=*(void **)(main_base+0x18509e8) || word(manager,0)!=main_base+0x1731534 ||
       index>=word(manager,0x5c))return 0;
    void **table=*(void ***)((uptr)manager+0x60);
    uptr handles=word(manager,0x64), refs=word(manager,0x68);
    return table && handles && refs && table[index]==pel &&
           (uptr)handle==handles+index*8 && word(handle,4)==index &&
           ((u32 *)refs)[index]!=0;
}

/* Never publish a stale or out-of-range slot. A manager can be rebuilt at
 * the same address. Check the native table before reading the handle. */
static void *std_acquire_pel(void *manager,void *pel,unsigned *index)
{
    if(!std_can_drop_pel())return 0;
    void *handle=((void *(*)(void *,void *))(main_base+0x3268d8))(manager,pel);
    if(!handle)return 0;
    unsigned offset=(uptr)handle-word(manager,0x64);
    if((offset&7) || !std_slot_owned(manager,handle,pel,offset/8))return 0;
    *index=offset/8;
    return handle;
}
