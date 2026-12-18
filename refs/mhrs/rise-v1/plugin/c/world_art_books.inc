/* Hide all three slots on the current quest hunter. GU's equipment and My Sets
 * retain their chosen IDs and SP bits for other weapons and styles. The native
 * HUD (84cc34, 84da50) also obtains each row from this ID query. */
typedef unsigned (*ArtQuery)(uintptr_t,unsigned);
static ArtQuery art_native_id,art_native_sp;
static void (*art_native_bind)(void *);
static void (*art_native_gain)(void *,int);
static void *rise_art_actor;
static uintptr_t rise_art_equipment;

static unsigned rise_art_hidden(uintptr_t query)
{
    return rise_art_actor && query==rise_art_equipment+4 && local_guild(rise_art_actor) &&
        word(rise_art_actor,0x13c4)==rise_art_equipment;
}
static unsigned rise_art_id(uintptr_t eq,unsigned slot)
{
    if(rise_art_hidden(eq))return 0;
    unsigned id=art_native_id(eq,slot);
    if(id>=95&&id<=106){
        /* Camp equipment changes can carry the old Long Sword arts into a new
         * live weapon. Validate only the current local quest hunter's record. */
        void *actor=world_scroll_quest_actor();
        uintptr_t equipment=actor?word(actor,0x13c4):0;
        if(equipment&&eq==equipment+4&&byte((void *)equipment,0x4d4)!=7)return 0;
    }
    return id;
}
static unsigned rise_art_sp(uintptr_t eq,unsigned slot)
{
    return rise_art_id(eq,slot)?art_native_sp(eq,slot):0;
}
static void rise_art_bind(void *a)
{
    if(local_guild(a)){
        rise_art_actor=a;
        rise_art_equipment=word(a,0x13c4);
        for(unsigned i=0;i<3;++i){
            ((void (*)(void *,void *,unsigned))(main_base+0x285fd4))(a,0,i);
            ((int16_t *)((uptr)a+0x2758))[i]=0;
            ((int16_t *)((uptr)a+0x275e))[i]=0;
            ((unsigned char *)a)[0x2768+i]=0;
        }
    }else if(a==rise_art_actor){
        rise_art_actor=0;
        rise_art_equipment=0;
    }
    art_native_bind(a);
}
static void rise_art_update_owner(void *a)
{
    if(!a){rise_art_actor=0;rise_art_equipment=0;return;}
    if(a!=rise_art_actor || rise_art_equipment!=word(a,0x13c4))rise_art_bind(a);
}
static void rise_art_gain(void *a,int points)
{
    if(!local_guild(a))art_native_gain(a,points);
}
static unsigned world_art_hooks(void)
{
    const struct {
        unsigned offset, first, second;
        void *detour, **original;
    } hooks[]={
        {0xe79c8,0xe1a02000,0xe3a00000,(void *)rise_art_id,(void **)&art_native_id},
        {0xe7a6c,0xe1a02000,0xe3a00000,(void *)rise_art_sp,(void **)&art_native_sp},
        {0x2878a0,0xe92d4ff0,0xe24dd004,(void *)rise_art_bind,(void **)&art_native_bind},
        {0x2a2720,0xe92d47f0,0xed2d8b04,(void *)rise_art_gain,(void **)&art_native_gain},
    };
    for(unsigned i=0;i<sizeof(hooks)/sizeof(*hooks);++i){
        const u32 *entry=(const u32 *)(main_base+hooks[i].offset);
        if(entry[0]!=hooks[i].first||entry[1]!=hooks[i].second)return 0;
    }
    for(unsigned i=0;i<sizeof(hooks)/sizeof(*hooks);++i){
        forge_hook_create((void *)(main_base+hooks[i].offset),hooks[i].detour,hooks[i].original);
        if(!*hooks[i].original)return 0;
    }
    return 1;
}
