/* One pool for both scrolls and every wiredash, wirefall and Silkbind.
 * Rise Style starts every hunter with three resident Wirebugs. */
enum { WORLD_WIRE_COUNT=3 };
static struct {
    void *actor;
    unsigned sample, wirefall_mask;
    float remaining[WORLD_WIRE_COUNT],duration[WORLD_WIRE_COUNT];
} world_wire;

static struct {
    void *actor;
    unsigned area,gauge,cast_serial;
    float center[3],frames;
} world_harvest;

#include "world_harvest_terrain.inc"

static unsigned world_harvest_within(void *a,float radius)
{
    if(world_harvest.actor!=a||world_harvest.frames<=0||world_harvest.area!=byte(a,AREA))return 0;
    float dx=real(a,0x40)-world_harvest.center[0],dz=real(a,0x48)-world_harvest.center[2];
    float planar=dx*dx+dz*dz,y;
    if(planar>radius*radius||!world_harvest_surface(a,real(a,0x40),real(a,0x48),&y))return 0;
    float dy=real(a,0x44)-y;
    /* spacing_move RangeY=-3.5 m. Inner RCOL capsule endpoints are Y=0/1 m. */
    if(dy < -350)return 0;
    if(!(word(a,AIR)&0x400)&&harvest_abs(real(a,0x10f0)-y)>65)return 0;
    float beyond=dy<0?-dy:dy>100?dy-100:0;
    return planar+beyond*beyond<=radius*radius;
}
static unsigned world_harvest_inside(void *a){return world_harvest_within(a,2000.f);}

static void world_harvest_begin(void *a)
{
    ++world_harvest.cast_serial;
    world_harvest.actor=a;world_harvest.area=byte(a,AREA);world_harvest.frames=90*60;
    world_harvest.gauge=word(a,0x2780);
    for(unsigned i=0;i<3;i++)world_harvest.center[i]=real(a,0x40+4*i);
    float floor;
    if(harvest_floor(a,world_harvest.center[0],world_harvest.center[2],real(a,0x10f0),90,&floor))
        world_harvest.center[1]=floor;
    harvest_prepared=0;
    for(unsigned i=0;i<HARVEST_SECTORS;++i)harvest_spokes[i].prepared=0;
    log_event("rise_harvest_cast",(uptr)a,world_harvest.area,5400,2000);
}

#if ML_WORLD_PRESENTATION
static void rise_field_audio_tick(void *actor);
#else
static void rise_field_audio_tick(void *actor){(void)actor;}
#endif

static void world_wire_tick(void *actor,float delta)
{
    if(world_wire.actor!=actor||(int16_t)u16(actor,HP)<=0){
        world_wire=(__typeof__(world_wire)){.actor=actor,.sample=sample_sequence};
        world_harvest.actor=0;
        rise_field_audio_tick(actor);
        return;
    }
    if(world_wire.sample==sample_sequence||!(delta>0 && delta<30))return;
    world_wire.sample=sample_sequence;
    if(world_harvest.actor==actor){
        world_harvest.frames-=delta;
        if(world_harvest.area!=byte(actor,AREA)||world_harvest.frames<=0)world_harvest.actor=0;
        else {
            harvest_prepare(actor);
            if(world_harvest.gauge>word(actor,0x2780)&&world_harvest_inside(actor))
                put(actor,0x2780,world_harvest.gauge);
        }
        world_harvest.gauge=word(actor,0x2780);
    }
    rise_field_audio_tick(actor);
    const unsigned level=gu_native_mod_settings_v1(WORLD_SETTINGS_READ,WORLD_WIREBUG_WHISPERER,0);
    const float ground_rate=level>=3&&byte(actor,0x2505)==0&&!(word(actor,AIR)&0x400)?1.2f:1.f;
    for(unsigned i=0;i<WORLD_WIRE_COUNT;++i){
        const float rate=level>=2&&(world_wire.wirefall_mask&(1u<<i))?1.25f:1.f;
        float left=world_wire.remaining[i]-delta*ground_rate*rate;
        world_wire.remaining[i]=left>0?left:0;
    }
}

static unsigned world_wire_available(void *actor,unsigned count)
{
    if(!count||!actor||actor!=world_wire.actor)return 0;
    unsigned free=0;
    for(unsigned i=0;i<WORLD_WIRE_COUNT;++i)free+=world_wire.remaining[i]<=0;
    return free>=count;
}

static unsigned world_wire_consume(void *actor,unsigned count,float recast,unsigned wirefall)
{
    if(!(recast>0)||!world_wire_available(actor,count))return 0;
    unsigned spent=0;
    for(unsigned i=0;i<WORLD_WIRE_COUNT && count;++i)if(world_wire.remaining[i]<=0){
        /* A two-bug Silkbind starts its second gauge after the first one.
         * Separately spent one-bug actions keep their independent clocks. */
        world_wire.wirefall_mask &= ~(1u<<i);
        world_wire.wirefall_mask |= !!wirefall<<i;
        world_wire.duration[i]=recast;
        world_wire.remaining[i]=recast*++spent;
        --count;
        log_event("rise_wire_spend",(uptr)actor,i,(u32)recast,sample_sequence);
    }
    return 1;
}

static unsigned world_wire_spend(void *actor,unsigned count,float recast)
{
    return world_wire_consume(actor,count,recast,0);
}

static unsigned world_wire_hud(void)
{
    unsigned packed=0;
    for(unsigned i=0;i<WORLD_WIRE_COUNT;++i){
        float ratio=world_wire.remaining[i]>0 ? 1-world_wire.remaining[i]/world_wire.duration[i] : 1;
        packed|=(unsigned)(ratio>0?ratio*255:0)<<(8*i);
    }
    return packed;
}
