/* Every delayed shell resolves EPV 2006/0 at its own contact point. */
static void world_helm_impact(void *a,const float *point)
{
    world_sfx_emit(a,point,0x3fc0);
}

static struct {
    unsigned actor, area, tier, next, heading;
    float point[3], tip[3], start, floor_y;
} world_helm_stroke;

/* Follow the posed steel through the landing, then leave the delayed light at
 * its recorded tip even if the hunter cancels into another move. */
static void world_helm_sample_tip(void *a)
{
    if(world.move!=W_LAND||
       u16(a,MOTION)!=0x500+world.slot)return;
    world_helm_tip(a,world_helm_stroke.tip);
    world_helm_stroke.heading=u16(a,HEADING);
    world_helm_stroke.point[0]=world_helm_stroke.tip[0];
    world_helm_stroke.point[2]=world_helm_stroke.tip[2];
}

static void world_helm_stroke_begin(void *a,float frame)
{
    /* The landing owns the line even when the blade misses or the pose cancels. */
    unsigned heading=u16(a,HEADING);
    world_helm_stroke.actor=(u32)(uptr)a;
    world_helm_stroke.area=byte(a,AREA);
    world_helm_stroke.tier=world_helm_tier;
    world_helm_stroke.next=1;
    world_helm_stroke.floor_y=real(a,0x10f0); /* Native landing floor, fixed before a cancel or knockback. */
    world_helm_stroke.start=world_elapsed+(30.0f-frame)/60.0f;
    world_helm_stroke.point[0]=real(a,0x40)+120*world_sin(heading);
    world_helm_stroke.point[1]=real(a,0x44)+190;
    world_helm_stroke.point[2]=real(a,0x48)+120*world_sin(heading+16384u);
    for(unsigned k=0;k<3;++k)world_helm_stroke.tip[k]=world_helm_stroke.point[k];
    world_helm_stroke.tip[1]=real(a,0x44)+35.f;
    world_helm_stroke.heading=heading;
    world_helm_sample_tip(a);
}

static void world_helm_stroke_tick(void *a)
{
    if(!world_helm_stroke.next)return;
    if(world_helm_stroke.actor!=(u32)(uptr)a||world_helm_stroke.area!=byte(a,AREA)||(int16_t)u16(a,HP)<=0){
        world_helm_stroke.next=0;
        return;
    }
    float age=(world_elapsed-world_helm_stroke.start)*60;
    if(world_helm_stroke.next==1)world_helm_sample_tip(a);
    const float *point=world_helm_stroke.point;
    if(world_helm_stroke.next==1&&age>=0){
        attack_flash_begin(a,2,world_helm_stroke.tip,world_elapsed,world_helm_stroke.heading,world_helm_stroke.floor_y);
        world_helm_stroke.next=2;
    }
    if(world_helm_stroke.next==2&&(world_helm_stroke.tier==1||age>=5)){
        float ground[3]={point[0],point[1]-150.f,point[2]};
        world_sfx_emit(a,ground,0x3f83);
        world_helm_stroke.next=0;
    }
}

/* Both hit and whiff sample the hunter when the delayed stroke starts. */
static void world_iai_slash(void *a)
{
    unsigned rank=world.rank;
    if(world.move!=W_BIG||rank<1||rank>3||!world_sfx_ready||
       (world_sfx_seen&(1u<<5))||world.epoch!=byte(a,AREA)||(int16_t)u16(a,HP)<=0)return;
    world_sfx_seen|=1u<<5;
    world_iai_second_start=real(a,FRAME);
    unsigned front=u16(a,HEADING);
    world_sfx_origin[0]=real(a,0x40)+105.f*world_sin(front);
    world_sfx_origin[1]=real(a,0x44)+88.f;
    world_sfx_origin[2]=real(a,0x48)+105.f*world_sin(front+16384u);
    iai_time=world_elapsed;
    iai_rank=rank;
    iai_pattern=sample_sequence&7u;
    iai_area=world.epoch;
    iai_axis=world.heading+16384u+1092u;
    log_event("world_iai_counter_line",(uptr)a,rank,iai_axis&65535u,(u32)(world_iai_second_start*1000));
    world_audio_iai_line(a,world_sfx_origin);
}
static void world_big_fx_tick(void *a,float frame)
{
    if(world.move!=W_BIG)return;
    float point[3];
    if(world.counter_success&&frame>=12&&!(world_sfx_seen&8)&&world_joint47(a,point)){
        world_sfx_seen|=8;
        world_sfx_emit(a,point,0x3fc2);
    }
    unsigned rank=world.rank;
    if(!rank||rank>3)return;
    if(!world_follow[7].live&&frame>=(rank==2?53.f:55.f))
        world_iai_slash(a);
    if(!(world_sfx_seen&(1u<<10))&&frame>=(world.source==310?10:12)){
        /* The direct white lens lives at the root. Yellow/red dispatch
         * Action4 from joint30, two frames after the root starts. */
        if(rank>1){
            if(frame<(world.source==310?12:14))return;
            void *weapon=(void *)(uptr)word(a,0x23a0);
            const float *bone=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
            if(!bone)return;
            for(unsigned k=0;k<3;++k)point[k]=bone[12+k]+bone[8+k]*178.f;
        }else if(!world_joint47(a,point))return;
        world_sfx_seen|=1u<<10;
        world_sfx_emit(a,point,rank==1?0x3fc5:0x3fc6);
    }
}
