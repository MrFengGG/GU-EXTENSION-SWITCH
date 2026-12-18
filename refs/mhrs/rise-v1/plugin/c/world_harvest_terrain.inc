/* GU cAct terrain queries. Use the actor and its current area for every
 * query so a map change can never project a field into another zone. */
enum { HARVEST_SECTORS=128, HARVEST_STEPS=24, HARVEST_STEP=100 };
typedef struct {
    float dx,dz,height[HARVEST_STEPS+1];
    unsigned steps,prepared;
} HarvestSpoke;
static HarvestSpoke harvest_spokes[HARVEST_SECTORS];
static unsigned harvest_prepared;
static float world_sin(unsigned);
static float harvest_abs(float value){return value<0?-value:value;}
static float harvest_sqrt(float n)
{
    float v;
    __asm__("vsqrt.f32 %0,%1":"=t"(v):"t"(n));
    return v;
}
static unsigned harvest_floor(void *actor,float x,float z,float guess,float span,float *y)
{
    typedef float (__attribute__((pcs("aapcs-vfp"))) *Floor)(void *,const float *,const float *,
        unsigned,unsigned char *,unsigned,unsigned,void *);
    _Alignas(16) float lower[4]={x,guess-span,z,0},upper[4]={x,guess+span,z,0};
    unsigned char found=0;
    float ground=((Floor)(main_base+0x49b4c))(actor,lower,upper,world_harvest.area,&found,0,0,0);
    if(!found||!(ground>=lower[1]-.1f&&ground<=upper[1]+.1f))return 0;
    *y=ground;return 1;
}
/* GU uses the same segment test for monster terrain obstruction. Endpoint
 * slop keeps a ring resting on a slope from hiding behind its own triangle. */
static unsigned harvest_blocked(void *actor,const float *from,const float *to)
{
    typedef unsigned (*Ray)(void *,const float *,const float *,unsigned,float *,float *,unsigned,unsigned);
    _Alignas(16) float hit[4]={0},normal[4]={0};
    unsigned found=((Ray)(main_base+0x49d00))(actor,from,to,world_harvest.area,hit,normal,0,16);
    if(found!=1)return 0;
    float dx=hit[0]-to[0],dy=hit[1]-to[1],dz=hit[2]-to[2];
    return dx*dx+dy*dy+dz*dz>36;
}
static void harvest_prepare_spoke(void *actor,unsigned sector)
{
    HarvestSpoke *s=harvest_spokes+sector;
    if(s->prepared)return;
    s->prepared=1;s->steps=0;
    s->dx=world_sin(sector*512);s->dz=world_sin(sector*512+16384);
    s->height[0]=world_harvest.center[1];
    float x=world_harvest.center[0],z=world_harvest.center[2];
    for(unsigned i=1;i<=HARVEST_STEPS;i++){
        _Alignas(16) float from[4]={x,s->height[i-1]+12,z,0};
        x=world_harvest.center[0]+s->dx*(i*HARVEST_STEP);
        z=world_harvest.center[2]+s->dz*(i*HARVEST_STEP);
        if(!harvest_floor(actor,x,z,s->height[i-1],115,&s->height[i]))break;
        _Alignas(16) float to[4]={x,s->height[i]+12,z,0};
        if(harvest_blocked(actor,from,to)||harvest_blocked(actor,to,from))break;
        s->steps=i;
    }
}
static void harvest_prepare(void *actor)
{
    /* The first field ribbon is delayed 90 source frames. Spread the static
     * mesh queries over 32 simulation samples. Gameplay may request a spoke
     * immediately during that interval. */
    for(unsigned n=0;n<4&&harvest_prepared<HARVEST_SECTORS;n++){
        harvest_prepare_spoke(actor,harvest_prepared);
        ++harvest_prepared;
    }
}
static unsigned harvest_radial_height(void *actor,unsigned sector,float radius,float *height)
{
    if(!(radius>=0&&radius<=HARVEST_STEP*HARVEST_STEPS))return 0;
    harvest_prepare_spoke(actor,sector);
    HarvestSpoke *s=harvest_spokes+sector;
    float step=radius/HARVEST_STEP;
    if(step>s->steps)return 0;
    unsigned i=(unsigned)step;
    *height=s->height[i];
    if(i<s->steps)*height+=(s->height[i+1]-*height)*(step-i);
    return 1;
}
static unsigned world_harvest_surface(void *actor,float x,float z,float *y)
{
    if(!actor||world_harvest.actor!=actor||world_harvest.area!=byte(actor,AREA)||world_harvest.frames<=0)return 0;
    float dx=x-world_harvest.center[0],dz=z-world_harvest.center[2];
    float radius=harvest_sqrt(dx*dx+dz*dz);
    if(radius>HARVEST_STEP*HARVEST_STEPS)return 0;
    if(radius<1){*y=world_harvest.center[1];return 1;}
    /* Find the adjacent planar directions by bisection within a quadrant. */
    unsigned lo=dx>=0?(dz>=0?0:32):(dz<0?64:96),hi=lo+32;
    while(hi-lo>1){
        unsigned m=(lo+hi)/2;
        if(dx*world_sin(m*512+16384)-dz*world_sin(m*512)>=0)lo=m;else hi=m;
    }
    float left,right;
    if(!harvest_radial_height(actor,lo,radius,&left)||
       !harvest_radial_height(actor,hi&127,radius,&right))return 0;
    if(harvest_abs(left-right)>radius*.055f+12)return 0;
    return harvest_floor(actor,x,z,(left+right)*.5f,36+radius*.0275f,y);
}

