/* MonsterQuery owns the resolved GU blade hit and contact point. Delayed
 * shells use the local bone offset, even when another action has started. */
static struct {void *actor,*target;unsigned id,bind;} silk_seen[10];
static unsigned silk_contact_bind;

enum { HARVEST_IAI,HARVEST_SERENE,HARVEST_FORESIGHT,HARVEST_TEMPERED,HARVEST_SACRED };
static const struct {unsigned count[4];float rate[4];unsigned delay[4];} harvest_shells[]={
    [HARVEST_IAI]       = {{1,2,3,4},{.8f,.9f,.95f,1},    {15,28,34,39}},
    [HARVEST_SERENE]    = {{2,2,3,4},{.8f,1,1.15f,1.3f},  {40,46,52,58}},
    [HARVEST_FORESIGHT] = {{1,1,2,2},{.75f,.8f,.85f,.95f},{12,18}},
    [HARVEST_TEMPERED]  = {{1,2,2,3},{.85f,.9f,.95f,1},   {15,23,28}},
    [HARVEST_SACRED]    = {{1,1,2,2},{.8f,.9f,.95f,1},    {12,18}},
};

static unsigned world_harvest_live_rank(void *a)
{
    unsigned rank=word(a,0x3330);
    return rank<=3?rank:0;
}

static void world_silk_follow_capture(void *a,void *target)
{
    if(!a||!target||!world_contact(a))return;
    unsigned kind=0, count=0, parry_bind=0, rank=world.rank<4?world.rank:0;
    float rate=1,delay[7]={0};
    if(world.move==W_SILK){
        silk_contact_bind=bind_generation;
        if(world_hit==W_SAKURA_FIRST||world_hit==W_SAKURA_SECOND){
            kind=world_hit==W_SAKURA_FIRST?W_SAKURA_FIRST_SHELL:W_SAKURA_SECOND_SHELL;
            count=5;
            for(unsigned i=0;i<count;i++)delay[i]=i?85+10*i:90;
        }else if(world_hit==W_KICK_HELM_CONTACT){
            if(world.hit_success||!rank)return;
            world.hit_success=1;kind=W_KICK_HELM_SHELL;count=7;
            /* LongSwordShell000/kabutowari_move, distinct from the player table. */
            static const float helm_power[]={1.f,1.5f,2.5f,4.f};
            rate=helm_power[rank]*mix_sunbreak_colour[rank];
            for(unsigned i=0;i<count;++i)delay[i]=40+4*i;
        }
    }
    if(!kind&&world_harvest_inside(a)){
        int type=-1;
        if(world.move==W_BIG&&(world.counter_success||world_counter_seen))type=HARVEST_IAI;
        if(world.source==W_SERENE_STRIKE)type=HARVEST_SERENE;
        if(world.move==W_FORESIGHT&&world.counter_success)type=HARVEST_FORESIGHT;
        if(world.source==W_TEMPERED&&world.counter_success)type=HARVEST_TEMPERED;
        /* The original Shell020 runtime accepts Sacred's manual ID 69.
         * Its automatic counter uses ID 70 outside the accepted set. */
        if(world.source==W_SACRED_MANUAL)type=HARVEST_SACRED;
        if(type<0)return;
        /* Sacred Sheathe resets Shell020 data on entry. Its manual
         * branch arms the shells on SeeThrough success, which can
         * occur after the shared blade hits. */
        if(type==HARVEST_SACRED&&!world.counter_success&&!world_counter_seen)
            parry_bind=bind_generation;
        unsigned harvest_rank=type==HARVEST_SERENE?rank:world_harvest_live_rank(a);
        /* The original successful Iai pays its color in the blade callback.
         * GU delivers this contact before our next controller tick pays it. */
        if(type==HARVEST_IAI&&!world.world_iai&&!world.rank_paid&&harvest_rank<3)++harvest_rank;
        const typeof(harvest_shells[0]) *preset=harvest_shells+type;
        /* Reserve both possible Sacred contacts until the parry sets the tier. */
        kind=W_HARVEST_SHELL;count=preset->count[parry_bind?3:harvest_rank];rate=preset->rate[harvest_rank];
        for(unsigned i=0;i<count;i++)delay[i]=preset->delay[i];
    }
    if(!kind)return;
    void *data=(void *)(uptr)word(target,0x1428);
    unsigned uid=byte(data,0x1b5);
    if(world_monster(uid)!=target||byte(target,AREA)!=byte(a,AREA))return;
    unsigned ix=0;
    for(;ix<10;++ix){
        if(silk_seen[ix].actor!=a||silk_seen[ix].id!=world_attack_id||silk_seen[ix].bind!=bind_generation)continue;
        if(silk_seen[ix].target==target)return;
    }
    for(ix=0;ix<10;++ix)
        if(silk_seen[ix].actor!=a||silk_seen[ix].id!=world_attack_id||silk_seen[ix].bind!=bind_generation)break;
    if(ix==10)return;
    int bone=world_nearest_bone(target,a);
    const float *m=bone<0?0:world_raw_bone(target,(unsigned)bone);
    if(!m)return;
    silk_seen[ix]=(__typeof__(silk_seen[0])){a,target,world_attack_id,bind_generation};
    if(kind==W_SAKURA_FIRST_SHELL||kind==W_SAKURA_SECOND_SHELL)std_blossom(a,kind);
    unsigned segment=0;
    for(unsigned i=8;i<WORLD_FOLLOW_CAPACITY&&segment<count;i++)if(!world_follow[i].live){
        WFollow *job=world_follow+i;
        *job=(WFollow){.live=1,.target=(uptr)target,.uid=uid,.area=byte(a,AREA),.tier=kind==W_KICK_HELM_SHELL?rank:1,.kind=kind,
              .emitted=segment,.parry_bind=parry_bind,.bone=bone,.remaining=delay[segment]/60.f,
              .age=world_elapsed,.rate=rate};
        for(unsigned k=0;k<3;++k)job->point[k]=real(a,0x3040+4*k)-m[12+k];
        ++segment;
    }
    log_event(parry_bind?"rise_silk_parry_contact":"rise_silk_follow",(uptr)a,kind,segment,uid);
}

