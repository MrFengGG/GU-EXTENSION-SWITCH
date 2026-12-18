/* Native reactions bypass the stance/weapon driver. Share a sample stamp
 * with that driver, never re-run input, gauge or animation during recovery. */
static unsigned std_follow_sample;
static void std_follow_once(void *a,float dt)
{
    if(std_follow_sample==sample_sequence||!(dt>0 && dt<.5f))return;
    std_follow_sample=sample_sequence;
    world_follow_tick(a,dt);
}
static void std_follow_reaction(void *a)
{
    if(world.actor!=(uptr)a||std_follow_sample==sample_sequence)return;
    unsigned i=0;
    while(i<WORLD_FOLLOW_CAPACITY&&!world_follow[i].live)++i;
    if(i==WORLD_FOLLOW_CAPACITY)return;
    if((short)u16(a,HP)<=0||world.epoch!=byte(a,AREA)||!local_guild(a)||!world_ready(a)){
        world_follow_clear();
        return;
    }
    std_follow_once(a,real(a,0x1c)/60.f);
}
