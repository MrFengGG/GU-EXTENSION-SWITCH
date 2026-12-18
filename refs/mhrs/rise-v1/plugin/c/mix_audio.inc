/* World EPV and WEL. Paired speakers must be submitted on the same update.
 * Each request has its own native group. The two 25515/25530 stems are shared. */
enum { MIX_IAI_LONG=8,MIX_IAI_HIT=16 };
static struct {
    void *owner;
    unsigned area,played,helm_ring,helm_impact,line_yaw;
    float line_center[3],line_axis[3];
    unsigned hit_yaw,hit_mask;
    float hit_time,hit[3],arm[3],reach,sweep_offset;
} mix_se;
static void mix_vector_log(const char *name,unsigned key,const float p[3])
{
    u32 v[3];
    __builtin_memcpy(v,p,sizeof v);
    log_event(name,key,v[0],v[1],v[2]);
}

static void mix_iai_axis(const float *target);
static unsigned mix_iai_strip(unsigned id,void *particle,float path[][3]);
static void mix_sound(void *a,unsigned cue,const float *p)
{
    unsigned first,voices=1;
    switch(cue){
    case 25505:first=0;voices=2;break;  /* thrust charge */
    case 25525:first=2;break;
    case 25515:first=3;voices=2;break;
    case 5670:first=5;break;
    case 5623:first=world.move==W_BIG?6:24;break;
    case 5616:first=world.move==W_BIG?7:25;break;
    case 5605:first=8;break;
    case 5790:first=9;break;
    case 25605:first=10;voices=2;break; /* Iai charge */
    case 25510:first=12;voices=2;break; /* accepted counter */
    case 25601:first=14;voices=2;break;
    case 25602:first=16;voices=2;break;
    case 25603:first=18;voices=2;break;
    case 5655:first=20;break;
    case 5620:first=21;break;
    case 5621:first=22;break;
    case 5660:first=23;break;
    case 25530:first=26;voices=2;break; /* first delayed impact */
    case 5640:first=28;break;
    case 5645:first=29;break;
    case 5635:first=30;break;
    case 5622:first=31;break;
    default:return;
    }
    void *sm=*(void **)(main_base+0x1896f5c);
    void *bank=std_sound_request(STD_WORLD,"sound/se/forge/rise_world/snd_world");
    if(!sm||!bank)return;
    unsigned yaw=u16(a,HEADING);
    float sn=world_sin(yaw),cs=world_sin(yaw+16384);
    for(unsigned i=0;i<voices;i++){
        float side=voices==1?0.f:(i?1.f:-1.f)*(cue==25603?500.f:cue==25601?200.f:300.f);
        float front=voices==2&&cue!=25601?200.f:0.f;
        float point[4]={p[0]+cs*side+sn*front,p[1],p[2]-sn*side+cs*front,0};
        ((void (*)(void *,u32,void *,u32,void *,const float *,void *))(main_base+0x4ee980))
            (sm,byte(a,0x111a)?13:12,bank,first+i,a,point,a);
    }
    log_event("world_mix_cue",cue,world.source,(unsigned)(real(a,FRAME)*100),voices);
}
static void mix_once(void *a,unsigned bit,unsigned cue,const float *p)
{
    if(mix_se.played&bit)return;
    mix_se.played|=bit;
    mix_sound(a,cue,p);
}
static void world_audio_begin(void *a)
{
    mix_se.owner=a;mix_se.area=byte(a,AREA);mix_se.played=mix_se.hit_mask=0;
    if(world.move==W_RISE)mix_se.helm_ring=mix_se.helm_impact=0;
    if(world.rank&&(world.move==W_THRUST||world.move==W_BIG))
        mix_sound(a,world.move==W_THRUST?25505:25605,(const float *)((uptr)a+0x40));
}
/* The reference puts the precursor and sound in the same update at
 * 0.698-0.744 s after entry, even when a contact slows the drawn blade. */
static float mix_second_time(void)
{
    return (world.rank==2?42.f:43.f)/60.f;
}
static void world_audio_tick(void *a)
{
    rise_contact_audio_ready();
    if(!world_bound||mix_se.owner!=a||mix_se.area!=byte(a,AREA)||world.actor!=(uptr)a||
       u16(a,STATE)!=16||u16(a,ACTION)!=w_action(world.move)||u16(a,MOTION)!=0x500+world.slot)return;
    float f=real(a,FRAME);
    const float *point=(const float *)((uptr)a+0x40);
    if(world.move>=W_THRUST&&world.move<=W_LAND){
        /* w03_00 170..174. Use the active motion clock so an early
         * descent drops the remaining airborne and whiff-recovery keys. */
        static const struct { unsigned short frame,cue; } keys[]={
            {2,5655},{2,5670},{10,25525},{24,5621},{35,5640},{36,5645},
            {71,5623},{75,5616},{84,25515},{107,5635},{109,5622},{114,5660},{189,5645},{219,5645},
            {1,5655},{4,5620},{7,5623},
            {2,5655},{2,5621},{4,5645},{43,5660},{93,5645},
            {1,5655},{8,5623},{21,5605},{22,5640},{34,5640},{55,5645},
            {1,5605},{9,5640},{89,5645},{103,5620},{134,5640},{143,5645}
        };
        static const unsigned char start[]={0,14,17,22,28,34};
        unsigned move=world.move-W_THRUST;
        for(unsigned i=start[move];i<start[move+1]&&f>=keys[i].frame;i++){
            if(!world.rank&&keys[i].cue>=25500)continue;
            mix_once(a,1u<<(i-start[move]),keys[i].cue,point);
        }
        /* EventLoop 5790 is a finite sample. Carry it through the 173/174
         * handoff. A short descent can reach the landing before frame 21. */
        if(!mix_se.helm_ring&&((world.move==W_DOWN&&f>=21)||world.move==W_LAND)){
            mix_se.helm_ring=1;
            mix_sound(a,5790,point);
            log_event("world_helm_ring",world.source,(unsigned)(f*100),world.rank,0);
        }
    }else if(world.move==W_BIG){
        if(!world.rank&&f>=10)mix_once(a,1,25601,point);
        if(f>=16)mix_once(a,2,5623,point);
        if(f>=19)mix_once(a,4,5616,point);
        if(world.rank&&world.rank<=3&&mix_iai.seconds>=mix_second_time()&&!(mix_se.played&MIX_IAI_LONG)){
            float p[3];
            unsigned tracked=mix_follow_point(a,&std_iai_anchor,p);
            const float *origin=tracked?p:point;
            if(world.world_iai){
                /* EPV 1012/5..7 -> wp03_004 parents 2..4. Joint 0 supplies
                 * the release position. The delayed damage has its own target. */
                static const unsigned char lift[]={0,15,7,5};
                const float *root=world_bone(a,0);
                for(unsigned k=0;k<3;k++)mix_se.line_center[k]=root?root[12+k]:point[k];
                mix_se.line_center[1]+=(root?0.f:55.f)+lift[world.rank];
                mix_se.line_yaw=(world.heading+16384u)&65535u;
                mix_iai_axis(tracked?p:0);
                origin=mix_se.line_center;
                mix_vector_log("world_iai_streak",mix_se.line_yaw,origin);
            }else if(std_iai_anchor.live&&!tracked)return;
            mix_once(a,MIX_IAI_LONG,world.rank==1?25602:25603,origin);
            log_event("world_mix_line",world.rank,world.world_iai,tracked,(unsigned)(f*100));
        }
    }
}
/* The native damage callback routes only the hunter's direct blade.
 * Snapshot the contact in scene space, once, even across hitstop. */
static void mix_iai_contact(void *a,const float *p)
{
    if(!world_bound||!world.world_iai||mix_se.owner!=a||mix_se.area!=byte(a,AREA)||
       (mix_se.played&(MIX_IAI_HIT|MIX_IAI_LONG)))return;
    mix_se.played|=MIX_IAI_HIT;
    mix_se.hit_time=mix_iai.seconds;
    mix_se.hit_yaw=(mix_view_yaw+16384u)&65535u;
    for(unsigned k=0;k<3;k++)mix_se.hit[k]=p[k];
    mix_vector_log("world_iai_flash",mix_se.hit_yaw,p);
}
static void mix_helm_contact(void *a,const float *point,unsigned tier,unsigned index)
{
    if(mix_se.owner==a&&mix_se.area==byte(a,AREA)&&!mix_se.helm_impact){
        mix_se.helm_impact=1;
        mix_sound(a,25530,point);
    }
    std_helm_hit(a,point,tier,index);
}
