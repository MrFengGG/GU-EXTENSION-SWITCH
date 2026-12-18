/* The game routes native meter payment through the common LS bank.
   Filter only that local owner's request. No style checks on mixer thread. */
static void (*std_mix_original)(void *);
static u32 std_mix_owner,std_dry_owner;

/* Action 21 retains GU's dry field draw. Restrict its four weapon
   cues to the matching actor and numbered blade bank, never impacts,
   steps or voices. Hold the match until the voice slot is recycled. */
static int std_dry_sound(void *voice,u32 owner,uptr bank){
    static struct {uptr voice,bank;u32 generation;} muted[16];
    static unsigned next, used;
    unsigned generation=word(voice,52);
    /* A voice may continue past the end of the action. Keep that decision
       until its slot is recycled. Other actions need no bank name lookup. */
    for(unsigned i=0;i<used;++i)
        if(muted[i].voice==(uptr)voice&&muted[i].bank==bank&&muted[i].generation==generation)return 1;
    if(__atomic_load_n(&std_dry_owner,__ATOMIC_RELAXED)!=owner)return 0;
    const char *path=(const char *)bank+8;
    const char prefix[]="sound/se/pl/wp/swo/";
    for(unsigned i=0;i<sizeof(prefix)-1;i++)
        if((path[i]=='\\'?'/':path[i])!=prefix[i])return 0;
    char pattern[]="sound/se/pl/wp/swo/000/snd_wp_swo000";
    for(unsigned i=0;i<3;i++){
        char digit=path[sizeof(prefix)-1+i];
        if(digit<'0'||digit>'9')return 0;
        pattern[sizeof(prefix)-1+i]=pattern[sizeof(pattern)-4+i]=digit;
    }
    if(!world_resource_path(path,pattern))return 0;
    muted[next++%16]=(typeof(*muted)){(uptr)voice,bank,generation};
    if(used<16)++used;
    return 1;
}
static void std_mix(void *voice){
    unsigned id=word(voice,16);
    if(id==67||id==1||id==4||id==5||id==7){
        u32 owner=__atomic_load_n(&std_mix_owner,__ATOMIC_RELAXED);
        if(!owner||word(voice,20)!=owner){std_mix_original(voice);return;}
        uptr bank=word(voice,12);
        if(bank&&
           (id==67?world_resource_path((const char *)bank+8,"sound/se/pl/wp/swo/com/snd_wp_swo_com"):
                   std_dry_sound(voice,owner,bank))){
            float dry=real(voice,120),aux=real(voice,140);
            set_real(voice,120,0);set_real(voice,140,0);
            std_mix_original(voice);
            set_real(voice,120,dry);set_real(voice,140,aux);
            for(unsigned i=0;i<8;i++)set_real(voice,436+i*4,0);
            return;
        }
    }
    std_mix_original(voice);
}
static void std_mix_install(void){
    if(word((void *)main_base,0xbe260c)==0xe92d4010u&&
       word((void *)main_base,0xbe2610)==0xed2d8b10u)
        forge_hook_create((void *)(main_base+0xbe260c),(void *)std_mix,(void **)&std_mix_original);
    log_event("std_spirit_mix",!!std_mix_original,0,0,0);
}
