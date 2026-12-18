/* patch_015 #43 LongSword FSM -> patch_012 #16069 LongSword RCOL.
 * In this table the index is the GU HDP row. Start delay 0 on native III
 * hits 2 & 3 is relative to the explicit F34/F88 calls in f_139b1d0.
 * Reckoning uses its own two-entry PMA, similarly relative to F36/F72. */
typedef struct { unsigned char power, spirit, shape; } RiseGroundHit;
static const RiseGroundHit rise_ground_hits[] = {
    [1]={26,26,12}, [2]={14,12,13}, [3]={26,26,12}, [4]={15,12,13},
    [5]={18,12,12}, [6]={20,12,12}, [7]={24,26,12}, [8]={31,0,12},
    [9]={16,10,12}, [10]={33,0,12}, [11]={13,0,12}, [12]={15,0,12},
    [13]={37,0,12}, [21]={18,12,12}, [22]={33,0,12}, [23]={18,15,12},
    [26]={24,26,12}, [27]={24,26,12}, [28]={24,26,12},
    [29]={42,0,12}, [30]={42,0,12},
    [63]={30,0,12}, [64]={56,0,12}, [100]={28,0,12}, [101]={35,0,12},
    [122]={20,20,12}, [123]={35,30,12}, [124]={30,0,12},
};

static void rise_ground_contact(void *a,void *attack,void *hdp,u32 flags)
{
    /* Called by GU after f_4b76cc resolves the weapon's native modifiers.
     * This class's 0x7c4 callback is an empty leaf in GU 1.4.0. A failed
     * attack setup never reaches this callback. Do not change shared HDP. */
    if((uptr)attack!=(uptr)a+0x3020 || !local_guild(a) || u16(a,STATE)!=16)return;
    void *resource=(void *)(uptr)word(a,0x3198);
    void *shapes=(void *)(uptr)word(a,0x319c);
    void *hts=shapes?(void *)(uptr)word(shapes,0x64):0;
    if(!resource || !hts || word(hts,8)<14)return;
    uptr start=word(resource,0x68);
    unsigned offset=(uptr)hdp-start;
    if(offset>=sizeof(rise_ground_hits)/sizeof(RiseGroundHit)*56 || offset%56)return;
    unsigned row=offset/56;
    if(row==6 && u16(a,ACTION)==25 && (u16(a,MOTION)==0x525 || u16(a,MOTION)==0x56b) &&
       world_thrust_route.actor==a && world_thrust_route.source==W_SWAP_UPPER_START &&
       world_thrust_route.area==byte(a,AREA) && bind_actor==a &&
       world_thrust_route.bind==bind_generation)row=5;
    RiseGroundHit hit=rise_ground_hits[row];
    if(!hit.power)return;
    unsigned action=u16(a,ACTION), motion=u16(a,MOTION);
    if(row>=122){
        if(row==124 ? action!=WORLD_DIVIDING_ACTION : world.move!=W_DRAW_DOUBLE)return;
    }else if(row==100 || row==101){
        if(world.move!=W_BIG || action!=w_action(W_BIG))return;
    }else if(row==63 || row==64){
        if(action!=WORLD_RECKONING_ACTION || motion!=WORLD_RECKONING_MOTION)return;
    }else if(world.move || !(w_guild_attack(action)||action==41))return;

    /* Switch PlayerUserDataLongSword #43082: white/yellow/red attack
     * 1.04/1.08/1.12. Start from source MV. GU has already applied its
     * 1.05/1.10/1.20 inside f_4b76cc, with integer truncation. */
    unsigned rank=word(a,0x3330);
    unsigned scaled=hit.power;
    if(world.move==W_BIG && world.world_iai && world.rank<=3){
        /* Rise row 101 is the accepted counter. Colourless Iai has no shell. */
        static const unsigned char normal[]={32,19,31,39},counter[]={100,28,31,39},pct[]={100,105,110,120};
        hit.power=(row==101?counter:normal)[world.rank];
        scaled=hit.power*pct[world.rank]/100;
        log_event("world_iai_blade",world.rank,hit.power,scaled,world.counter_success);
    }else if(rank>=1 && rank<=3)scaled=scaled*(100+4*rank)/100;
    *(uint16_t *)((uptr)attack+0x38)=(uint16_t)scaled;
    *(uint16_t *)((uptr)attack+0x9c)=hit.power;
    *(unsigned char *)((uptr)attack+0x57)=hit.spirit;
    put(attack,0x88,hit.shape);
    if(row==22 || row==23)set_real(attack,0x5c,real(attack,0x5c)+2.f);
    if(row==63 || row==64)set_real(attack,0x60,row==63?12.f:16.f);
    (void)flags;
    log_event("rise_ground_hit",u16(attack,0x34),(action<<16)|row,
              (scaled<<16)|hit.spirit,(u32)real(a,FRAME));
}

static u32 rise_reckoning_weapon(void *a,u32 b,u32 c,u32 d)
{
    /* The native scheduler f_4b7ed8 reads the weapon's PMA table each
     * update. Keep its hit requests, recovery and final-hit colour award.
     * Only this hunter's synchronous native update sees the two new times. */
    if(u16(a,ACTION)!=WORLD_RECKONING_ACTION || u16(a,STATE)!=16 ||
        !local_guild(a) || word(a,0x31a4)!=5)return original_weapon(a,b,c,d);
    u32 *original=(u32 *)(uptr)word(a,0x31a0);
    void *pma=original?(void *)(uptr)original[3]:0;
    u32 *records=pma?(u32 *)(uptr)word(pma,0x6c):0;
    if(!records || word(pma,0x64)!=2 || real(records,4)!=45.f || real(records,16)!=85.f ||
       u16(records,8)!=63 || u16(records,20)!=64)return original_weapon(a,b,c,d);
    u32 table[5], scoped[0x70/4], hits[6];
    for(unsigned i=0;i<5;++i)table[i]=original[i];
    for(unsigned i=0;i<0x70/4;++i)scoped[i]=word(pma,4*i);
    for(unsigned i=0;i<6;++i)hits[i]=records[i];
    set_real(hits,4,36.f);
    set_real(hits,16,72.f);
    scoped[0x6c/4]=(u32)(uptr)hits;
    table[3]=(u32)(uptr)scoped;
    put(a,0x31a0,(u32)(uptr)table);
    u32 result=original_weapon(a,b,c,d);
    if(word(a,0x31a0)==(u32)(uptr)table)put(a,0x31a0,(u32)(uptr)original);
    return result;
}
