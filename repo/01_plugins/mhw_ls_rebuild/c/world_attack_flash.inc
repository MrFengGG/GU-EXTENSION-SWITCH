/* Both strokes keep their world-space cast geometry for the duration of the light. */
extern void ml_attack_flash(const float *,unsigned);
static struct {
    uptr actor;
    unsigned area,kind;
    float start,origin[3],dx,dz,lower_span;
} attack_flash;

#include "world_blade_tips.h"
static unsigned helm_tip_resource;
static const float fallback_tip[3]={18.f,0.f,233.f};
static const float *helm_local_tip=fallback_tip;

static const float *world_helm_model_tip(void *weapon)
{
    unsigned resource=word(weapon,0xf0);
    if(resource==helm_tip_resource)return helm_local_tip;
    helm_tip_resource=resource;
    helm_local_tip=fallback_tip;
    if(!resource)return helm_local_tip;
    const unsigned char *name=(const unsigned char *)(uptr)(resource+8);
    unsigned key=2166136261u;
    for(unsigned i=0;i<64&&name[i];++i)key=(key^name[i])*16777619u;
    for(unsigned i=0;i<sizeof(world_blade_tips)/sizeof(world_blade_tips[0]);++i){
        if(world_blade_tips[i].key==key){
            helm_local_tip=world_blade_tips[i].tip;break;
        }
    }
    log_event("helm_visual_tip",resource,key,helm_local_tip!=fallback_tip,(unsigned)(helm_local_tip[2]*100));
    return helm_local_tip;
}

/* Transform the model tip by the posed weapon bone, including its height. */
static void world_helm_tip(void *a,float point[3])
{
    void *w=(void *)(uptr)word(a,0x23a0);
    const float *m=w && word(w,0x30)==(uptr)a?world_bone(w,0):0;
    if(!m)return;
    const float *tip=world_helm_model_tip(w);
    for(unsigned k=0;k<3;++k)point[k]=m[12+k]+tip[0]*m[k]+tip[1]*m[4+k]+tip[2]*m[8+k];
}

static unsigned helm_flash_active(void *a)
{
    return attack_flash.kind==2 && attack_flash.actor==(uptr)a;
}

static void attack_flash_tick(void *a,unsigned camera_phase)
{
    unsigned kind=attack_flash.kind;
    if(!kind)return;
    float age=(world_elapsed-attack_flash.start)*60.f;
    if(attack_flash.actor!=(uptr)a||attack_flash.area!=byte(a,AREA)||
       (int16_t)u16(a,HP)<=0||age<0||age>=(kind==1?24.f:65.f)){
        attack_flash.kind=0;ml_attack_flash(0,0);return;
    }
    if(kind==2 && !camera_phase)return;
    if(mouth_camera_actor!=(uptr)a||sample_sequence-mouth_camera_sample>8){
        ml_attack_flash(0,0);return;
    }
    float span[2],ends[2][4],args[14]={0};
    if(kind==1){
        float grow=age<2.f?age*.5f:1.f;
        span[0]=-35.f-115.f*grow; span[1]=240.f+190.f*grow;
    }else{
        // A fixed axis keeps the moving head independent of the stationary trail.
        // Both material coordinates are computed before near-plane clipping.
        span[0]=attack_flash.lower_span;span[1]=960.f;
        if(span[0]>=span[1]){ml_attack_flash(0,0);return;}
        float length=span[1]-span[0];
        float front=342.f-108.f*age;
        args[10]=(front-span[0])/length;
        args[11]=108.f/length;
    }
    for(unsigned i=0;i<2;++i){
        float *o=attack_flash.origin;
        float p[3]={o[0]+attack_flash.dx*span[i],o[1]+(kind==2?span[i]:span[i]*.035f),o[2]+attack_flash.dz*span[i]};
        iai_project(p,ends[i]);
    }
    if(!project_stroke(ends,args)){ml_attack_flash(0,0);return;}
    args[9]=age;
    ml_attack_flash(args,kind);
}
static void attack_flash_begin(void *a,unsigned kind,const float *p,float start,unsigned heading,float floor_y)
{
    attack_flash.kind=kind;attack_flash.actor=(uptr)a;attack_flash.area=byte(a,AREA);
    attack_flash.start=start;
    attack_flash.lower_span=floor_y-100.f-p[1];
    /* The upper wake trails the tip slightly in the plane of the cut. */
    float slope=kind==1?1.f:-.05241f;
    attack_flash.dx=slope*world_sin(heading);
    attack_flash.dz=slope*world_sin(heading+16384u);
    for(unsigned i=0;i<3;++i)attack_flash.origin[i]=p[i];
    log_event("world_attack_flash",(uptr)a,kind,(u32)(real(a,FRAME)*1000),byte(a,AREA));
    attack_flash_tick(a,0);
}
