/* Stock Recomp draws the outer ribbon using the field terrain and camera.
 * The extended guest supplies the depth-tested material through the host. */
#if !__has_include("iai_snapshot.h")
#include "world_harvest_camera.inc"
#endif
static float harvest_outline_points[HARVEST_SECTORS][8];
static unsigned harvest_outline_color;
static unsigned harvest_sample_outline(void *a)
{
#if __has_include("iai_snapshot.h")
    (void)a;
    return 0;
#else
    float (*points)[8]=harvest_outline_points;
    if(!a || world_harvest.actor!=a || world_harvest.area!=byte(a,AREA) ||
       world_harvest.frames<=0 || (int16_t)u16(a,HP)<=0)return 0;
    float elapsed=5400.f-world_harvest.frames-140.f;
    HarvestCamera cam;
    if(elapsed<=0.f || !harvest_camera(&cam))return 0;
    unsigned visible=0;
    for(unsigned i=0;i<HARVEST_SECTORS;++i){
        const HarvestSpoke *spoke=&harvest_spokes[i];
        points[i][0]=-10000.f;
        float edges[8];
        for(unsigned edge=0;edge<4;++edge){
            float radius=(edge&1u)?2017.68f:1980.f, ground;
            float neighbor;
            if(!harvest_radial_height(a,i,radius,&ground) ||
               !harvest_radial_height(a,(i+1)%HARVEST_SECTORS,radius,&neighbor) ||
               harvest_abs(ground-neighbor)>12.f+radius*.055f)break;
            _Alignas(16) float pos[4]={world_harvest.center[0]+spoke->dx*radius,ground+60.f+((edge==1 || edge==2)?11.2695f:-11.2695f),
                                        world_harvest.center[2]+spoke->dz*radius,0.f};
            SilkPoint v=harvest_project(&cam,pos);
            if(v.x<-.15f || v.x>1.15f || v.y<-.15f || v.y>1.15f || harvest_blocked(a,cam.eye,pos))break;
            edges[2*edge]=v.x; edges[2*edge+1]=v.y;
            if(edge==3){
                for(unsigned j=0;j<8;++j)points[i][j]=edges[j];
                ++visible;
            }
        }
    }
    if(!visible)return 0;
    static unsigned reported;
    if(reported!=world_harvest.cast_serial){
        reported=world_harvest.cast_serial;
        log_event("rise_harvest_outline",(uptr)a,reported,visible,(unsigned)(elapsed+140.f));
    }
    float x=real(a,0x40)-world_harvest.center[0],z=real(a,0x48)-world_harvest.center[2];
    unsigned tint=x*x+z*z>=1450.f*1450.f?0x006064ffu:0x00d79f2bu;
    unsigned alpha=(unsigned)(195.f*(elapsed<12.f?elapsed/12.f:1.f));
    return tint|(alpha<<24);
#endif
}

unsigned ml_harvest_outline(uptr actor,const float (**points)[8])
{
    *points=harvest_outline_points;
    return world_harvest.actor==(void *)actor && world_harvest.frames>0 &&
           world_harvest.area==byte((void *)actor,AREA)?harvest_outline_color:0;
}
