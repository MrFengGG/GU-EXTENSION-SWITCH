#include "moveset.h"
#include "world_style_save.h"
#include "world_style_menu.h"
#if ML_WORLD_COMBAT
#include "world_core.h"
#endif
typedef uint32_t u32;
typedef uintptr_t uptr;
typedef u32 (*NativeCall)(void *,u32,u32,u32);
typedef uptr (__attribute__((pcs("aapcs-vfp"))) *NativeLayer)(void *,u32,u32,u32,float,float,float);
typedef struct {void *address;u32 length;const void *bytes,*original;unsigned char enabled,pad[3];} PublicPatch;
typedef struct {void *target,*detour,*original,*context;void **cell;unsigned char has_context;} PublicHook;
_Static_assert(sizeof(PublicPatch)==20,"Forge ARM32 Patch ABI");
_Static_assert(sizeof(PublicHook)==24,"Forge ARM32 Hook ABI");
extern PublicPatch forge_patch_create(void *,const void *,u32,u32);
extern void forge_patch_enable(PublicPatch *);
extern void forge_patch_disable(PublicPatch *);
extern void forge_patch_destroy(PublicPatch *);
extern PublicHook forge_hook_create(void *,void *,void **);

enum {VT=0x174cf64,STATE=0x2506,ACTION=0x250a,HEADING=0xfec,TARGET=0x14a0,
      FRAME=0x500,MOTION=0x4b4,AREA=0x1054,HP=0x13d6,DRAWN=0x2749,AIR=0x2514};
static uptr main_base;
static NativeCall original_weapon,original_common1,original_common2,original_request,virtual_request;
static NativeLayer original_layer;
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
static PublicPatch patches[7];
static NativeCall original_equipment;
#else
static PublicPatch patches[4];
#endif
static u32 patch_count,installed,submitting,update_depth,held,sample_sequence,pad_valid;
static u32 bind_generation;static void *bind_actor;
static MLState controller;
static u32 logs,seen_actor;
static u32 seen_native=0xffffffffu,seen_motion=0xffffffffu;
static uint16_t u16(const void *p,u32 off){return *(const uint16_t *)((uptr)p+off);}
static u32 word(const void *p,u32 off){return *(const u32 *)((uptr)p+off);}
static float real(const void *p,u32 off){return *(const float *)((uptr)p+off);}
static void put(void *p,u32 off,u32 v){*(u32 *)((uptr)p+off)=v;}
static unsigned byte(const void *p,u32 off){return *(const unsigned char *)((uptr)p+off);}

static unsigned world_resource_path(const char *a,const char *b)
{
    for(unsigned i=0;i<64;++i){char c=a[i]=='\\'?'/':a[i];if(c!=b[i])return 0;if(!c)return 1;}
    return 0;
}
#if ML_SWITCH_FILE_TRACE
extern void forge_log(int level, const char *fmt, ...);
#endif
static void log_event(const char *name,u32 a,u32 x,u32 y,u32 z)
{
    if(logs>=12000)return;
    ++logs;
    char b[160];u32 n=0;const char *prefix="ML_REBUILD: ",*hex="0123456789ABCDEF";
    for(u32 i=0;prefix[i];++i)b[n++]=prefix[i];
    for(u32 i=0;name[i]&&n<100;++i)b[n++]=name[i];
    u32 values[]={a,x,y,z};
    for(u32 j=0;j<4;++j){b[n++]=' ';for(int bit=28;bit>=0;bit-=4)b[n++]=hex[(values[j]>>bit)&15];}
#if ML_SWITCH_FILE_TRACE
    b[n]=0;
    forge_log(1, "%s", b);
#endif
    b[n++]='\n';
    register const char *r0 __asm__("r0")=b;register u32 r1 __asm__("r1")=n;
    __asm__ volatile("svc #0x27":"+r"(r0),"+r"(r1)::"memory","cc");
}
static void ml_pad_read(void)
{
    if(!installed)return;
    held=0;pad_valid=0;
    uptr pad=*(uptr *)(main_base+0x2126888);if(!pad||(pad&3))return;
    int index=*(int *)(pad+0x6b60);if(index<0||index>8)return;
    u32 raw=*(u32 *)(pad+(u32)index*0xb50+0x1d0);
#if ML_WORLD_COMBAT
    if(world_split_controls()){
        unsigned spirit=(raw&0x800) && !(raw&0x509);
        raw=(raw&~0xa00u)|(spirit?0x200:0);
    }
#endif
    held=((raw&0x1000)?ML_X:0)|((raw&0x2000)?ML_A:0)|((raw&0x200)?ML_R:0)|
         ((raw&0x4000)?ML_B:0)|((raw&0x8000)?ML_Y:0)|((raw&0x800)?ML_ZR:0);
    pad_valid=1;
}
void ml_pad_refresh(void){++sample_sequence;ml_pad_read();}
static unsigned local_guild(void *a)
{
    if(!a||word(a,0)!=main_base+VT||!(word(a,0x13cc)&1))return 0;
    if(!world_style_selected())return 0;
    return ((int (*)(void *))(main_base+0x268818))(a)==0;
}
#if ML_WORLD_COMBAT
#include "world_control_layout.inc"
#endif
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
#include "attachment_data.h"
static NativeCall original_placement,original_equipment_motion;
/* Native3078b8 only rewrites the local pose when its placement-table pointer
 * changes, and writes nothing when that pointer is null. Preserve its input
 * state across our temporary source attachment, including the cache pointer.
 * Otherwise source312 frame34 reparents the last hand offset onto the back. */
static struct {u32 object,owner,active,pose[12],previous,joint,kind,cache;} attachment_native[2];
/* The native Y action keeps slot 3 for GU state and event dispatch.
 * Its body pose uses Iceborne clip 3; resolve the same source for both
 * equipment controllers, including the blade-closing track at F40. */
enum { RUN_SHEATH_BODY=42 };
static void *run_sheath_owner;
static unsigned run_sheath_area;
enum { FLEE_ACTION=13, FLEE_MOTION=38 };
static unsigned sheath_use_action(unsigned state,unsigned action)
{
    /* Native barrel, trap and drink actions accepted during a moving sheath. */
    return state==1 && (action==75 || action==76 || action==79 || action==85 || action==88);
}
static unsigned run_sheath_active(void *a)
{
    return run_sheath_owner==a && byte(a,AREA)==run_sheath_area &&
        !(byte(a,DRAWN)&1) && ((u16(a,STATE)==1 && u16(a,ACTION)==3) ||
        (u16(a,STATE)==2 && (u16(a,ACTION)==1 || u16(a,ACTION)==2 || u16(a,ACTION)==FLEE_ACTION)));
}
static float equipment_frame(void *a)
{
    return real(a,FRAME);
}
static unsigned attachment_motion(void *a)
{
    unsigned motion=u16(a,MOTION);
    if(run_sheath_active(a))return 0x509;
    if(motion==0x503&&u16(a,STATE)==1&&u16(a,ACTION)==2)return 0x500+134;
    if(motion==0x509&&(u16(a,STATE)!=1||u16(a,ACTION)!=3))return 0xffff;
    return motion;
}
enum { IAI_SHEATHE=0x5e6, IAI_TIMEOUT=0x5f6, IAI_INSERT=73, IAI_SEATED=80, IAI_DRAW_END=8 };
static unsigned iai_draw_motion(unsigned motion)
{
    return (motion>=0x5ee && motion<=0x5f1) || motion==0x5f5;
}
static void blend_socket(void *a,u32 from_joint,const float *from,u32 joint,float *out,float t);
static unsigned sample_mount(const MLAttachmentClip *clip,u32 n,u32 selected,float frame,float *out,u32 *joint)
{
    u32 next=n+1<clip->frames?n+1:n;
    const float *x=ml_attachment_samples[clip->offset+n]+(selected-1)*7;
    const float *y=ml_attachment_samples[clip->offset+next]+(selected-1)*7;
    float frac=frame-(float)n;if(frac>1)frac=1;
    for(u32 i=0;i<3;++i)out[i]=x[i]+(y[i]-x[i])*frac;
    out[3]=0;float dot=0;
    for(u32 i=3;i<7;++i)dot+=x[i]*y[i];
    float sign=dot<0?-1:1,len2=0,len;
    for(u32 i=3;i<7;++i){out[i+1]=x[i]+(sign*y[i]-x[i])*frac;len2+=out[i+1]*out[i+1];}
    __asm__("vsqrt.f32 %0, %1":"=t"(len):"t"(len2));
    if(!(len>0.00001f))return 0;
    for(u32 i=4;i<8;++i)out[i]/=len;
    out[8]=out[9]=out[10]=1;out[11]=0;*joint=selected==1?8:12;
    return 1;
}
static unsigned attachment_pose(void *a,u32 role,float *out,u32 *joint,u32 *closed)
{
    u32 motion=attachment_motion(a);float frame=equipment_frame(a);
    if(role==9 && run_sheath_active(a) && frame>=36.f)return 0;
    if((motion>>8)!=5||!(frame>=0&&frame<10000))return 0;
    const MLAttachmentClip *clip=0;
    for(u32 i=0;i<sizeof(ml_attachment_clips)/sizeof(*clip);++i)
        if(ml_attachment_clips[i].slot==motion-0x500){clip=&ml_attachment_clips[i];break;}
    if(!clip)return 0;
    u32 n=(u32)frame;if(n>=clip->frames)n=clip->frames-1;
    *closed=ml_attachment_weapon_motion[clip->offset+n]==0;
    unsigned blade=role==9;
    if(blade && ((motion==IAI_SHEATHE && frame>=IAI_INSERT) || motion==IAI_TIMEOUT))
        role=10; /* The folded blade uses the exact sheath socket and local track. */
    u32 selected=ml_attachment_selection[clip->offset+n][role-9];
    if(!selected)return 0;
    if(!sample_mount(clip,n,selected,frame,out,joint))return 0;
    /* Evaluate both moving sockets on the same body frame. This also works
     * when the animation starts late or skips the first transfer frame. */
    if(blade && ((motion==IAI_SHEATHE && frame>=IAI_INSERT && frame<IAI_SEATED) ||
                 (iai_draw_motion(motion) && frame<IAI_DRAW_END))){
        u32 other=selected==1?2:1,from_joint;
        float from[12];
        if(sample_mount(clip,n,other,frame,from,&from_joint)){
            float t=motion==IAI_SHEATHE?(frame-IAI_INSERT)/(IAI_SEATED-IAI_INSERT):frame/IAI_DRAW_END;
            blend_socket(a,from_joint,from,*joint,out,t);
        }
    }
    return 1;
}
/* During 312 the authored hand selector disappears at frame 34. Preserve
 * the evaluated equipment transform when crossing to the native back joint.
 * Work in the new joint's local space so turning cannot leave the sword behind. */
static struct {void *object,*owner;u32 epoch;float pose[7],last;} holster[2];
static float att_sqrt(float v){float x;__asm__("vsqrt.f32 %0, %1":"=t"(x):"t"(v));return x;}
/* Express the last drawn transform in the destination joint's space. */
static unsigned relative_mount(void *a,const float *m,u32 joint,float *v)
{
    const float *p=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,joint);
    if(!p || !m)return 0;
    float rot[9];
    for(unsigned i=0;i<3;++i){
        float x=p[i*4],y=p[i*4+1],z=p[i*4+2],nn=x*x+y*y+z*z;
        if(!(nn>.01f&&nn<100))return 0;
        v[i]=(x*(m[12]-p[12])+y*(m[13]-p[13])+z*(m[14]-p[14]))/nn;
        for(unsigned j=0;j<3;++j){
            const float *axis=m+4*j;
            float n=axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2];
            if(!(n>.000001f))return 0;
            rot[i*3+j]=(x*axis[0]+y*axis[1]+z*axis[2])/att_sqrt(nn*n);
        }
    }
    float *q=v+3,diag=rot[0]+rot[4]+rot[8];
    if(diag>0){float t=2*att_sqrt(1+diag);q[3]=t*.25f;q[0]=(rot[7]-rot[5])/t;q[1]=(rot[2]-rot[6])/t;q[2]=(rot[3]-rot[1])/t;}
    else {unsigned i=rot[0]>rot[4]?0:1;if(rot[8]>rot[i*3+i])i=2;unsigned j=(i+1)%3,k=(i+2)%3;
        float t=2*att_sqrt(1+rot[3*i+i]-rot[3*j+j]-rot[3*k+k]);if(!(t>.01f))return 0;
        q[i]=t*.25f;q[j]=(rot[3*i+j]+rot[3*j+i])/t;q[k]=(rot[3*i+k]+rot[3*k+i])/t;q[3]=(rot[3*k+j]-rot[3*j+k])/t;}
    return 1;
}

static unsigned equipment_local_pose(void *a,void *object,u32 joint,float *v)
{
    return relative_mount(a,(const float *)((uptr)object+0xb0),joint,v);
}
static void blend_socket(void *a,u32 from_joint,const float *from,u32 joint,float *out,float t)
{
    const float *m=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,from_joint);
    if(!m)return;
    float src[16];
    for(unsigned i=0;i<16;++i)src[i]=m[i];
    for(unsigned k=0;k<3;++k)
        src[12+k]+=m[k]*from[0]+m[4+k]*from[1]+m[8+k]*from[2];
    float relative[7];
    if(!relative_mount(a,src,joint,relative))return;
    /* Rotate the authored socket by the change of parent basis. */
    const float *r=relative+3,*s=from+4;
    float q[4];
    for(unsigned i=0;i<3;++i){
        unsigned j=(i+1)%3,k=(i+2)%3;
        q[i]=r[3]*s[i]+s[3]*r[i]+r[j]*s[k]-r[k]*s[j];
    }
    q[3]=r[3]*s[3]-r[0]*s[0]-r[1]*s[1]-r[2]*s[2];
    t=t*t*(3.f-2.f*t);
    for(unsigned i=0;i<3;++i)out[i]=relative[i]+t*(out[i]-relative[i]);
    float dot=0,length=0;
    for(unsigned i=0;i<4;++i)dot+=q[i]*out[4+i];
    for(unsigned i=0;i<4;++i){
        out[4+i]=(1.f-t)*(dot<0.f?-q[i]:q[i])+t*out[4+i];
        length+=out[4+i]*out[4+i];
    }
    if(length>.00001f){
        length=att_sqrt(length);
        for(unsigned i=0;i<4;++i)out[4+i]/=length;
    }
}

#if ML_WORLD_COMBAT
static struct {
    void *owner,*object;
    unsigned area,motion,active;
    float start,last,from[7];
} iai_attachment_links[2];
/* GU can skip placement for the resting scabbard until it moves again. */
static void *iai_round_sheathe_owner;
static unsigned iai_round_sheathe_roles;

static void iai_attachment_blend(void *a,void *object,unsigned ix,float *pose,u32 joint)
{
    unsigned motion=u16(a,MOTION),area=byte(a,AREA);
    float frame=real(a,FRAME);
    typeof(*iai_attachment_links) *link=iai_attachment_links+ix;
    unsigned next=w_source(motion);
    unsigned round_sheathe=next==306 && pose && iai_round_sheathe_owner==a &&
        (iai_round_sheathe_roles&(1u<<ix));
    if(round_sheathe || link->owner!=a || link->object!=object || link->area!=area || link->motion!=motion){
        unsigned previous=w_source(link->motion);
        unsigned same=link->owner==a && link->object==object && link->area==area;
        unsigned iai_follow=((previous>=307 && previous<=311) ||
            previous==358 || previous==359 || previous==363 || previous==367) && next &&
            (byte(a,DRAWN)&1) && u16(a,STATE)==16;
        link->active=pose && (round_sheathe || (same && iai_follow)) && joint<255 &&
            equipment_local_pose(a,object,joint,link->from);
        if(round_sheathe)iai_round_sheathe_roles&=~(1u<<ix);
        link->owner=a;link->object=object;link->area=area;link->motion=motion;
        link->start=frame;link->last=frame;
    }
    if(!link->active||!pose)return;
    float t=(frame-link->start)/10.f;
    if(!(t>=0.f && t<1.f) || frame<link->last){link->active=0;return;}
    link->last=frame;
    t=t*t*(3.f-2.f*t);
    for(unsigned i=0;i<3;++i)pose[i]=link->from[i]+t*(pose[i]-link->from[i]);
    float dot=0,norm=0;
    for(unsigned i=0;i<4;++i)dot+=link->from[3+i]*pose[4+i];
    for(unsigned i=0;i<4;++i){
        pose[4+i]=link->from[3+i]*(1.f-t)+(dot<0.f?-t:t)*pose[4+i];
        norm+=pose[4+i]*pose[4+i];
    }
    float length=att_sqrt(norm);
    if(length>.001f)for(unsigned i=4;i<8;++i)pose[i]/=length;
}
#endif

/* The scabbard retains the weapon model's actual back placement while
 * drawn. The private timeout has no GU placement-table row of its own. */
static struct {void *owner;unsigned epoch,model;float pose[12];} back_rest;
static unsigned holster_pose(void *a,void *o,unsigned ix,unsigned prior,float *out,u32 *joint,u32 *closed)
{
    float f=real(a,FRAME);
    unsigned running=ix==0 && run_sheath_active(a);
    float begin=running?36.f:34.f;
    if((!running && u16(a,MOTION)!=0x5f6)||!(f>=begin&&f<90)){holster[ix].object=0;return 0;}
    *joint=running || (u16(a,MOTION)==IAI_TIMEOUT && back_rest.owner==a &&
        back_rest.epoch==byte(a,AREA) && back_rest.model==(uptr)o)?2u:word(o,0x13cc);
    *closed=1;
    if(*joint>=255)return 0;
    if(!holster[ix].object && prior && f<begin+5){
        if(!equipment_local_pose(a,o,*joint,holster[ix].pose))return 0;
        holster[ix].object=o;holster[ix].owner=a;holster[ix].epoch=byte(a,AREA);holster[ix].last=f;
    }
    if(holster[ix].object!=o||holster[ix].owner!=a||holster[ix].epoch!=byte(a,AREA)||holster[ix].last>f)return 0;
    holster[ix].last=f;
    float t=(f-begin)/(running?14.f:34.f);if(t>1)t=1;t=t*t*(3-2*t);float *v=holster[ix].pose;
    unsigned rest=back_rest.owner==a&&back_rest.epoch==byte(a,AREA)&&back_rest.model==word(a,0x23a4);
    for(unsigned i=0;i<12;++i)out[i]=rest?back_rest.pose[i]:real(o,0x40+i*4);
    for(unsigned i=0;i<3;++i)out[i]=v[i]+t*(out[i]-v[i]);
    float dot=0,n=0;for(unsigned i=0;i<4;++i)dot+=v[3+i]*out[4+i];
    for(unsigned i=0;i<4;++i){out[4+i]=v[3+i]*(1-t)+(dot<0?-t:t)*out[4+i];n+=out[4+i]*out[4+i];}
    if(!(n>.001f))return 0;n=att_sqrt(n);for(unsigned i=0;i<4;++i)out[4+i]/=n;
    return 1;
}
static u32 preview_placement(void *object,u32 owner,u32 role,u32 flags)
{
    unsigned ix=role==10?1:0;
    unsigned prior=attachment_native[ix].active&&attachment_native[ix].object==(u32)(uptr)object&&attachment_native[ix].owner==owner;
    if((role==9||role==10)&&attachment_native[ix].active){
        if(attachment_native[ix].object==(u32)(uptr)object&&attachment_native[ix].owner==owner){
            for(unsigned i=0;i<12;++i)put(object,0x40+4*i,attachment_native[ix].pose[i]);
            put(object,0x13c8,attachment_native[ix].previous);
            put(object,0x13cc,attachment_native[ix].joint);
            put(object,0x13d4,attachment_native[ix].kind);
            put(object,0x1408,attachment_native[ix].cache);
        }
        attachment_native[ix].active=0;
    }
    u32 result=original_placement(object,owner,role,flags);
    void *a=(void *)(uptr)owner;float pose[12];u32 joint,closed;
    if((role!=9&&role!=10)||!local_guild(a))return result;
    if(role==10&&word(object,0x13cc)==2&&word(object,0x13d4)==2&&word(object,0x1408)&&
       (u16(a,MOTION)>>8!=5||u16(a,MOTION)<0x5e0)){
        back_rest.owner=a;back_rest.epoch=byte(a,AREA);back_rest.model=(u32)(uptr)object;
        for(unsigned i=0;i<12;++i)back_rest.pose[i]=real(object,0x40+4*i);
    }
    unsigned motion=u16(a,MOTION);
    /* During timeout both objects solve from the same evaluated sheath pose,
     * into the native back socket of the equipped sheath. */
    void *sheath=(void *)(uptr)word(a,0x23a4);
    unsigned paired=motion==IAI_TIMEOUT && sheath && word(sheath,0x30)==owner &&
        back_rest.owner==a && back_rest.epoch==byte(a,AREA) && back_rest.model==(uptr)sheath;
    unsigned holster_ix=paired?1:ix;
    if(attachment_pose(a,role,pose,&joint,&closed))holster[holster_ix].object=0;
    else if(!holster_pose(a,paired?sheath:object,holster_ix,prior,pose,&joint,&closed)){
        if(paired && real(a,FRAME)>=34.f){
            for(unsigned k=0;k<12;++k)pose[k]=back_rest.pose[k];
            joint=2;closed=1;
        }else {
#if ML_WORLD_COMBAT
        iai_attachment_blend(a,object,ix,0,0);
#endif
            return result;
        }
    }
    if(motion==IAI_SHEATHE || motion==IAI_TIMEOUT || iai_draw_motion(motion)){
        unsigned rest=sheath && back_rest.owner==a && back_rest.epoch==byte(a,AREA) &&
            back_rest.model==(uptr)sheath;
        float weight=0.f,frame=real(a,FRAME);
        if(role==10 || motion==IAI_TIMEOUT)weight=1.f;
        else if(motion==IAI_SHEATHE)weight=(frame-IAI_INSERT)/(IAI_SEATED-IAI_INSERT);
        else weight=1.f-frame/IAI_DRAW_END;
        if(weight<0.f)weight=0.f;
        if(weight>1.f)weight=1.f;
        for(unsigned k=8;k<=10;++k){
            float native=real(object,0x40+4*k);
            float seated=rest?back_rest.pose[k]:sheath?real(sheath,0x40+4*k):native;
            pose[k]=native+(seated-native)*weight;
        }
    }
#if ML_WORLD_COMBAT
    iai_attachment_blend(a,object,ix,pose,joint);
#endif
    attachment_native[ix].object=(u32)(uptr)object;attachment_native[ix].owner=owner;
    for(unsigned i=0;i<12;++i)attachment_native[ix].pose[i]=word(object,0x40+4*i);
    attachment_native[ix].previous=word(object,0x13c8);
    attachment_native[ix].joint=word(object,0x13cc);
    attachment_native[ix].kind=word(object,0x13d4);
    attachment_native[ix].cache=word(object,0x1408);attachment_native[ix].active=1;
    for(u32 i=0;i<12;++i)*(float *)((uptr)object+0x40+4*i)=pose[i];
    put(object,0x13c8,word(object,0x13cc));put(object,0x13cc,joint);
    put(object,0x13d4,role==10||closed?2:1);put(object,0x1408,0);
    ((void (*)(void *,void *,u32))(*(uptr **)object)[0x48/4])(object,a,joint);
    /* The outer native update still owns weapon animation, visibility,
     * matrix evaluation and its base update. Never run those twice. */
    return result;
}
static u32 preview_equipment_motion(void *object,u32 owner,u32 c,u32 d)
{
    void *a=(void *)(uptr)owner;
    if(word(object,0x13d0)==9&&local_guild(a)){
        unsigned motion=attachment_motion(a);float frame=equipment_frame(a);
        if((motion>>8)==5&&frame>=0&&frame<10000)
        for(unsigned i=0;i<sizeof(ml_attachment_clips)/sizeof(*ml_attachment_clips);++i){
            const MLAttachmentClip *clip=ml_attachment_clips+i;
            if(clip->slot!=motion-0x500)continue;
            unsigned n=(unsigned)frame;if(n>=clip->frames)n=clip->frames-1;
            int source=ml_attachment_weapon_motion[clip->offset+n];
            if(source<0||source>3)break;
            unsigned target=source<2?(unsigned)source:220u+(unsigned)source-2u;
            if(!((u32 (*)(void *,u32))(main_base+0x953b10))(object,target))break;
            /* Native fallback keeps a second layer101 (drawn pose). Leaving
             * it active overrides our blade scale even when layer0 advances.
             * Match native308d10's missing-secondary handling for private clips;
             * ordinary body motion will restore its own secondary layer. */
            if(u16(object,0x5f4)!=0xffffu)
                ((NativeLayer)(main_base+0x954640))(object,1,0xffffu,0,0,0,1);
            unsigned body=5000u+clip->slot;
            if(source>=2||u16(object,MOTION)!=target||word(object,0x13c4)!=body){
                float age=source<2?0:(float)ml_attachment_weapon_age[clip->offset+n]+frame-(float)n;
                if(age>10)age=10;
                if(u16(object,MOTION)!=target||word(object,0x13c4)!=body)
                    ((NativeLayer)(main_base+0x954640))(object,0,target,0,0,age,1);
                /* Native308bf4 synchronizes a weapon by writing requested
                 * frame4fc and setting4bc bit4, retaining normal rate1.
                 * Source306[73,80) and307..311[0,8) have body/weapon rate1. */
                if(source>=2){
                    *(float *)((uptr)object+0x4fc)=age;
                    put(object,0x4bc,word(object,0x4bc)|0x10u);
                }
            }
            put(object,0x13c4,body);
            return 0;
        }
    }
    return original_equipment_motion(object,owner,c,d);
}
#endif
static u32 preview_equipment(void *object,u32 b,u32 c,u32 d)
{
    void *a=(void *)(uptr)word(object,0x30);u32 role=word(object,0x13d0);
    if((role!=9&&role!=10)||!local_guild(a))return original_equipment(object,b,c,d);
    u32 result=original_equipment(object,b,c,d);
#if ML_WORLD_COMBAT
    return result; /* Combat builds do not need per-bone preview telemetry. */
#else
    static void *objects[2];static u32 motions[2],bins[2];
    u32 ix=role-9,motion=u16(a,MOTION);float frame=real(a,FRAME);
    if((motion>>8)!=5||!(frame>=0&&frame<10000))return result;
    if(motion==0x501&&frame>=1)return result;
    u32 bin=(u32)frame/32;
    if(objects[ix]==object&&motions[ix]==motion&&bins[ix]==bin)return result;
    objects[ix]=object;motions[ix]=motion;bins[ix]=bin;
    log_event("equip_state",(u32)(uptr)object,role,motion,word(object,0x13cc));
    log_event("equip_clock",(u32)(uptr)object,word(a,FRAME),word(object,0x13d4),(u32)(uptr)a);
    log_event("equip_motion",(u32)(uptr)object,word(object,0x4b4),word(object,0x500),word(object,0x110));
    for(u32 i=0;i<4;++i)
        log_event("equip_pose",(u32)(uptr)object,word(object,0x40+i*12),word(object,0x44+i*12),word(object,0x48+i*12));
    if(motion==0x5e6&&bin==3){
        const void *parent=((const void *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,word(object,0x13cc));
        if(parent)for(u32 i=0;i<4;++i)
            log_event("equip_parent",(u32)(uptr)object,word(parent,i*16),word(parent,i*16+4),word(parent,i*16+8));
        log_event("equip_actor",(u32)(uptr)object,word(a,0x40),word(a,0x44),word(a,0x48));
    }
    return result;
#endif
}
#endif
static MLObservation observe(void *a,unsigned direction)
{
    MLObservation o={0};o.actor=(u32)(uptr)a;
    o.epoch=byte(a,AREA);o.sample_sequence=sample_sequence;
    o.bind_generation=a==bind_actor?bind_generation:0;
    o.native_action=u16(a,ACTION);o.motion=u16(a,MOTION);o.phase=byte(a,5);
    o.held=held;o.gauge=word(a,0x2780);o.heading=u16(a,HEADING);o.input_heading=o.heading;
    o.animation_frame=real(a,FRAME);o.simulation_delta=real(a,0x1c);
    /* Native thrust f_139a5fc calls f_b50bcc(actor+0x4b0): byte6 bit2. */
    o.motion_finished=(byte(a,0x4b6)>>2)&1;
    o.magnitude=(unsigned)(int)(int16_t)u16(a,0x1410);
    if(o.magnitude>128)o.magnitude=0;
    o.eligible=pad_valid&&u16(a,STATE)==16&&(byte(a,DRAWN)&1)&&
        (int16_t)u16(a,HP)>0&&!(word(a,AIR)&0x400);
    if(direction&&o.magnitude>=50){
        u32 target=word(a,TARGET);
        ((void (*)(void *))(main_base+0x27f678))(a);
        o.input_heading=u16(a,TARGET);put(a,TARGET,target);
    }
    return o;
}
#if ML_WORLD_COMBAT
static void *world_idle_pose_owner;
static uptr world_native_layer(void *,u32,u32,float,float,float);
#include "world_adapter.inc"
#if ML_WORLD_INPUT_VM
static u32 world_spirit_request(void *a,u32 state,u32 action,u32 flags)
{
    unsigned current=u16(a,ACTION);
    unsigned spirit=action==16||action==17||action==18||action==19||
        action==23||action==24||action==26||action==27||action==30;
    if(state!=16||u16(a,STATE)!=16||current==action||!spirit||!(flags&0x9000)||
       !(w_private(16,current)||w_guild_source(16,current,u16(a,MOTION))))
        return original_request(a,state,action,flags);

    unsigned facing=u16(a,HEADING);
    u32 result=original_request(a,state,action,flags);
    if(u16(a,STATE)==state && u16(a,ACTION)==action){
        /* Neutralize the stock command's aim. The bound clip applies its
         * World turn once, followed by any continuous recovery steering. */
        put(a,HEADING,facing);put(a,TARGET,facing);
    }
    return result;
}
#endif
#endif
static u32 request_hook(void *a,u32 state,u32 action,u32 flags)
{
    if(!local_guild(a))return original_request(a,state,action,flags);
    if(submitting){
#if ML_WORLD_COMBAT && ML_WORLD_INPUT_VM
        return world_spirit_request(a,state,action,flags);
#else
        return original_request(a,state,action,flags);
#endif
    }
    /* Requests can precede the post-poll hook. Refresh bits without adding
     * another simulation sample or advancing any buffered-key timer. */
    ml_pad_read();
#if ML_WORLD_COMBAT
    if(sheath_use_action(state,action) && ordinary_sheath(a))return 0;
    if(world_request(a,state,action,flags))return 0;
    if(state==1&&(action==6||action==13||action==14)&&u16(a,STATE)==16&&
       (held&ML_B)&&!(held&ML_R)){
        MLObservation roll=observe(a,1);
        if(roll.eligible&&world_attack_back(&roll))world_back_roll_arm(a,roll.heading);
    }
#if ML_WORLD_INPUT_VM
    return world_spirit_request(a,state,action,flags);
#endif
#endif
    MLObservation o=observe(a,0);
    if(o.eligible&&o.native_action==4&&o.motion==0x569&&state==16&&
       ((action>=8&&action<=14)||action==28||action==29))
        log_event("native_fade_offer",o.actor,action,(u32)o.animation_frame,word(a,0x2514));
    if(ml_should_filter(&controller,&o,state,action))return 0;
    /* No decisions, input consumption or delayed native requests here. */
    ml_reset(&controller);
    return original_request(a,state,action,flags);
}
#if ML_WORLD_COMBAT
static unsigned world_guild_pose_slot(void *a,unsigned native)
{
    unsigned state=u16(a,STATE),action=u16(a,ACTION);
    if(state==1){
        if(!action && native==1)return 208;
        if(action==1 && native==2)return 209;
        if(action==2 && native==3)return 210;
        if(action==3 && native==9)return 40;
    }
    if(state==2 && native==4)return 211;
    if(state!=16 || w_private(state,action))return 0;
    unsigned landing=w_guild_source(state,action,0x500+native);
    if(landing==149 && native==101)return 38;
    if(landing==154 && native==104)return 37;
    if(action==22 && native==105)return 217;
    if(action==20||action==21){if(native==126)return 215;}
    if((action>=32&&action<=47)||(action>=63&&action<=81)){
        switch(native){
        case 150:return 219; case 151:return 36; case 152:return 35;
        case 153:return 220; case 155:return 222; case 156:return 223;
        }
    }
    if(!w_guild_attack(action) && action!=3 && action!=41)return 0;
    switch(native){
    case 101:return 213; case 102:return 30; case 103:return 31;
    case 105:return 34; case 107:return 218; case 114:return 214;
    case 115:return 212; case 116:return 20; case 117:return 21;
    case 118:return 22; case 119:return 23; case 120:return 24;
    case 121:return 25; case 122:return 26; case 123:return 216;
    case 124:return 27; case 125:return 29;
    case 128:return 32; case 129:return 33;
    default:return 0;
    }
}
static uptr world_native_layer(void *a,u32 motion,u32 flags,float blend,float start,float speed)
{
    unsigned native=motion-5000;
    unsigned slot=world_guild_pose_slot(a,native);
    void *res=slot?(void *)(uptr)word(a,0xf04+20):0;
    void *bank=res?(void *)(uptr)word(res,0x64):0;
    if(!bank || word(bank,0)!=0x00544d4c || u16(bank,6)<=slot || !word(bank,8+4*slot))
        return original_layer(a,0,motion,flags,blend,start,speed);
    unsigned offset=8+4*native,saved_pose=word(bank,offset);
    put(bank,offset,word(bank,8+4*slot));
    uptr result=original_layer(a,0,motion,flags,blend,start,speed);
    put(bank,offset,saved_pose);
    if(slot==208)world_idle_pose_owner=a;
    log_event("world_native_pose",u16(a,ACTION),native,slot,(u32)start);
    return result;
}
static unsigned world_spirit_pose(void *a,unsigned motion)
{
    unsigned action=u16(a,ACTION),slot;
    /* Roundslash switches to the sheathed recovery at F128. Its native
     * handler rebinds the same clip after clearing the drawn flag. */
    unsigned round_recovery=action==31 && motion==5127 && u16(a,MOTION)==0x500+W_SLOT_ROUND;
    if(u16(a,STATE)!=16 || (!(byte(a,DRAWN)&1) && !round_recovery) || (word(a,AIR)&0x400) ||
       !((action>=16&&action<=31)||(action>=48&&action<=50)))return motion;
    switch(motion){
    case 5104:slot=W_SLOT_SPIRIT_I;break;
    case 5106:slot=W_SLOT_SPIRIT_II;break;
    case 5108:slot=W_SLOT_SPIRIT_III;break;
    case 5127:slot=W_SLOT_ROUND;break;
    case 5130:slot=W_SLOT_SPIRIT_STEP;break;
    case 5131:slot=W_SLOT_SPIRIT_STEP_ALT;break;
    default:return motion;
    }
    void *resource=(void *)(uptr)word(a,0xf04+5*4);
    void *bank=resource?(void *)(uptr)word(resource,0x64):0;
    if(!bank || word(bank,0)!=0x00544d4c || u16(bank,6)<=slot || !word(bank,8+slot*4))return motion;
    log_event("world_spirit_pose",action,motion,slot,u16(a,MOTION));
    return 5000+slot;
}
#include "world_crouch.inc"
#include "world_drink.inc"
#endif
static uptr __attribute__((pcs("aapcs-vfp"))) layer_hook(void *a,u32 layer,u32 motion,u32 flags,float blend,float start,float speed)
{
#if ML_WORLD_COMBAT
    if(layer==0&&motion!=0xffffu&&motion!=5000u+WORLD_BACK_ROLL_SLOT)
        world_back_roll_end(a);
    if(!layer && local_guild(a) && motion==5009 && u16(a,STATE)==1 && u16(a,ACTION)==3 &&
       u16(a,0x1410)>=50 && u16(a,0x1410)<=128 && !(word(a,AIR)&0x400)){
        void *resource=(void *)(uptr)word(a,0xf04+20);
        void *bank=resource?(void *)(uptr)word(resource,0x64):0;
        if(bank && u16(bank,6)>RUN_SHEATH_BODY && word(bank,8+4*RUN_SHEATH_BODY)){
            run_sheath_owner=a;run_sheath_area=byte(a,AREA);
            motion=5000+RUN_SHEATH_BODY;start=0.f;blend=6.f;flags|=0x81u;
        }
    }else if(!layer && run_sheath_active(a) && u16(a,STATE)==2 &&
             (motion==3||motion==4||motion==FLEE_MOTION) && u16(a,MOTION)==0x500+RUN_SHEATH_BODY){
        return 1;
    }
    if(!layer && u16(a,MOTION)==0x500+RUN_SHEATH_BODY && local_guild(a) &&
       sheath_use_action(u16(a,STATE),u16(a,ACTION))){
        flags|=0x81u;
        if(blend<8.f)blend=8.f;
    }
    if(!layer && sip.resume && local_guild(a) && sip.area==byte(a,AREA) &&
       !(byte(a,DRAWN)&1) && !(word(a,AIR)&0x400) && u16(a,0x1410)>=50){
        /* A completed item goes through one idle bind on the way to running. */
        if(motion==1 && u16(a,MOTION)==0x531){
            flags|=0x81u;blend=9.f;
        }else if((motion==3||motion==4) && u16(a,STATE)==2 &&
                 (u16(a,ACTION)==1||u16(a,ACTION)==2) &&
                 (u16(a,MOTION)==1||u16(a,MOTION)==0x531)){
            motion=4;flags|=0x81u;start=sip.step;blend=7.f;sip.resume=0;
        }else if(motion!=0xffffu)sip.resume=0;
    }
    /* Carry the common roll's low exit pose into locomotion. GU owns
     * the start frame, root travel and movement commands throughout. */
    if(!layer && (motion==3 || motion==4) && u16(a,MOTION)==28 &&
       u16(a,STATE)==2 && (u16(a,ACTION)==1 || u16(a,ACTION)==2) &&
       !(byte(a,DRAWN)&1) && !(word(a,AIR)&0x400) && local_guild(a)){
        flags|=0x81u;
        if(blend<8.f)blend=8.f;
    }
    if(layer==0&&local_guild(a)){
        unsigned roll=world_back_roll_bind(a,motion);
        if(!roll)roll=world_drawn_roll_bind(a,motion);
        motion=roll?roll:world_spirit_pose(a,motion);
        unsigned previous=u16(a,MOTION);
        /* Guild insertion 123 carries World clip 118; its own successor is
         * World 112, whose MBD entry begins at 14. */
        if(u16(a,STATE)==16 && u16(a,ACTION)==22 && previous==0x57b && motion==5105)
            start=14.f;
        if(motion==5000+W_SLOT_SPIRIT_III && previous==0x577 && u16(a,ACTION)==27)
            start=9.f;
        if(motion==5000+W_SLOT_SPIRIT_II && previous==0x57c && u16(a,ACTION)==24)
            start=23.f;
        if(motion==5000+W_SLOT_SPIRIT_I && start==8.f){
            unsigned source=w_source(previous);
            /* Direct upper-to-I has no intermediary clip in the FSM.
             * The native spirit insertion and ordinary upper use separate slots. */
            if(source==101 || source==102 || source==105 || source==107 || previous==0x56b)start=0.f;
        }
    }
#endif
#if ML_ANIMATION_PREVIEW
    /* Disposable visual experiment only. Never enabled in the normal build.
     * The native thrust handler is used as a playback host, not a combat
     * implementation. Only use with the matching event-free preview ARC. */
    static u32 preview_index;
    static const u32 preview_slots[]={224,225,226,227,228,229,230,238,239,240,241,242,243,244,245};
    if(layer==0&&motion!=0xffffu&&local_guild(a)){
        log_event("preview_layer_input",(u32)(uptr)a,motion,u16(a,ACTION),flags);
        if(motion==5105u&&u16(a,ACTION)==4){
            u32 slot=preview_slots[preview_index%15];
            void *resource=(void *)(uptr)word(a,0xf04+5*4);
            u32 bank=resource?word(resource,0x64):0;
            if(bank&&word((void *)(uptr)bank,0)==0x00544d4c&&
               u16((void *)(uptr)bank,6)>slot&&word((void *)(uptr)bank,8+4*slot)){
                motion=5000u+slot;++preview_index;blend=0;
                log_event("preview_bind",(u32)(uptr)a,slot,preview_index,motion);
            }
        }
    }
#endif
#if ML_WORLD_COMBAT
    if(!layer && world_run_actor==a && motion!=0xffffu){
        world_run_actor=0;
        if(world_run_epoch==byte(a,AREA) && world_run_generation==bind_generation &&
           u16(a,STATE)==2 && u16(a,ACTION)==0 && motion==5004u){
            /* Keep the outgoing roll pose while the native running cycle advances.
             * The native layer adds two frames to a positive blend argument. */
            log_event("world_run_blend",motion,flags,(unsigned)(blend*100),u16(a,MOTION));
            flags|=0x81u;
            if(blend<10.f)blend=10.f;
        }
    }
    if(!layer && world_idle_actor==a && motion!=0xffffu){
        world_idle_actor=0;
        if(world_idle_epoch==byte(a,AREA)&&u16(a,MOTION)==world_idle_motion){
            log_event("world_idle_bind",(u32)(uptr)a,motion,flags,(u32)blend);
            if(motion==5001u && blend<8){flags|=0x81u;blend=8;}
        }
    }
#endif
#if ML_WORLD_COMBAT
    if(!layer && local_guild(a) && motion>=5000 && motion<5256){
        unsigned native=motion-5000;
        if(native==W_SLOT_SPIRIT_STEP||native==W_SLOT_SPIRIT_STEP_ALT){
            unsigned prev=w_source(u16(a,MOTION));
            if(prev==103||prev==127||prev==128){
                flags|=0x81u;blend=18.f;
            }
        }
    }
    if(!layer && motion!=0xffffu && local_guild(a)){
        unsigned next=motion>=5000 && motion<5256 ? 0x500u+motion-5000u : 0;
        world_fade_bind(a,w_guild_source(u16(a,STATE),u16(a,ACTION),next),next);
    }
    if(!layer && (motion==2006 || motion==2007) && local_guild(a) &&
       !(byte(a,DRAWN)&1) && u16(a,STATE)==1 &&
       ((motion==2006&&u16(a,ACTION)==85) ||
        (motion==2007&&a==sip.actor&&!sip.part&&sip.id==u16(a,9504)&&sip.area==byte(a,AREA))))
        return sip_bind(a,motion,flags,blend,start,speed);
    uptr result=layer==0 && local_guild(a) && motion>=5000 && motion<5256
        ? world_native_layer(a,motion,flags,blend,start,speed)
        : layer==0 && ((motion>=7 && motion<=10)||motion==37)
            ? world_crouch_layer(a,motion,flags,blend,start,speed)
            : original_layer(a,layer,motion,flags,blend,start,speed);
#else
    uptr result=original_layer(a,layer,motion,flags,blend,start,speed);
#endif
    if(layer==0&&motion!=0xffffu&&local_guild(a)){
        if(bind_actor!=a){bind_actor=a;bind_generation=0;}
        ++bind_generation;
    }
    return result;
}
static u32 update(void *a,u32 b,u32 c,u32 d,NativeCall original)
{
    if(update_depth)return original(a,b,c,d);
    if(!local_guild(a)){
        if(sip.actor==a)sip.actor=0;
        if(controller.actor==(u32)(uptr)a)ml_reset(&controller);
#if ML_WORLD_COMBAT
        if(world.actor==(u32)(uptr)a){
            world_physics_end(a);world_cleanup(a);world_follow_clear();
            world_normal_gauge_tenths=0;
            world_regen=world_helm_regen=world_regen_fraction=world_armor=0;w_reset(&world);
        }
#endif
        return original(a,b,c,d);
    }
    ++update_depth;
    MLObservation o=observe(a,1);
    if(sip.resume)--sip.resume;
    if(a==sip.actor&&!sip.part&&u16(a,ACTION)==87&&sip_transition(a))sip_settle(a);
    if(seen_actor!=(u32)(uptr)a){seen_actor=(u32)(uptr)a;
        seen_native=seen_motion=0xffffffffu;
        log_event("local_actor",o.actor,o.native_action,o.motion,o.epoch);}
    if(o.eligible&&(o.native_action!=seen_native||o.motion!=seen_motion)){
        seen_native=o.native_action;seen_motion=o.motion;
        log_event("native_state",o.actor,o.native_action,o.motion,o.bind_generation);
    }
#if ML_WORLD_COMBAT
    if(layout_actor==a && layout_draw && world_split_controls()){
        layout_draw=0;
        if(!(byte(a,DRAWN)&1) && byte(a,0x2505)==0 && !(word(a,AIR)&0x400) &&
           !world.move && ((u16(a,STATE)==1 && !o.native_action) ||
                          (u16(a,STATE)==2 && o.native_action<=2))){
            ++submitting;virtual_request(a,16,20,0);--submitting;
            if(u16(a,STATE)==16 && u16(a,ACTION)==20){--update_depth;return 0;}
        }
    }
    if(world_update(a,&o)){--update_depth;return 0;}
    if(sip_active(a)){
        u32 value=sip_update(a,b,c,d,original,&o);
        --update_depth;return value;
    }else if(a==sip.actor && !sip_transition(a))sip.actor=0;
#if ML_WORLD_INPUT_VM
    /* The source input VM owns ground requests. Keep unowned native
     * actions updating without also running the legacy GU queue layer. */
    --update_depth;return original(a,b,c,d);
#endif
#endif
    MLCommand command=ml_step(&controller,&o);
    if(command.kind==ML_COMMIT){
        log_event("commit",o.actor,command.semantic,command.native_action,command.transaction);
        log_event("direction_snapshot",o.actor,command.heading,command.input_heading,command.magnitude);
        log_event("source_clock",o.actor,o.motion,(u32)o.animation_frame,o.bind_generation);
        put(a,HEADING,command.heading);put(a,TARGET,command.heading);
        ++submitting;virtual_request(a,16,command.native_action,command.native_action>=16?0x8000u:0);--submitting;
    }else if(command.kind==ML_BIND_TIMEOUT)log_event("bind_timeout_released",o.actor,o.native_action,o.motion,o.bind_generation);
    unsigned pending_fade=controller.actor==(u32)(uptr)a&&
        ((controller.queued>=ML_FADE_BACK&&controller.queued<=ML_FADE_RIGHT)||
         (controller.phase==ML_WAIT_BIND&&controller.target>=ML_FADE_BACK&&controller.target<=ML_FADE_RIGHT));
    u32 anchor=command.kind==ML_COMMIT?command.heading:controller.queued_heading;
    if(pending_fade){put(a,HEADING,anchor);put(a,TARGET,anchor);}
    u32 value=original(a,b,c,d);
#if ML_WORLD_COMBAT
    world_loop_heading(a);
#endif
    if(pending_fade&&local_guild(a)&&u16(a,STATE)==16&&
       (u16(a,ACTION)==4||u16(a,ACTION)==8||u16(a,ACTION)==28||u16(a,ACTION)==29)){
        log_event("pending_heading",(u32)(uptr)a,anchor,u16(a,HEADING),u16(a,ACTION));
        put(a,HEADING,anchor);put(a,TARGET,anchor);
    }
    if(local_guild(a)){
        unsigned before=controller.phase;MLObservation after=observe(a,0);
        ml_observe(&controller,&after);
        if(before==ML_WAIT_BIND&&controller.phase==ML_PLAYING)
            log_event("binding_ack",after.actor,controller.current,after.motion,after.bind_generation);
    }
    --update_depth;return value;
}
static u32 weapon(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_weapon);}
static u32 common1(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common1);}
static u32 common2(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common2);}
static void restore(void)
{
    for(u32 i=patch_count;i>0;--i){forge_patch_disable(&patches[i-1]);forge_patch_destroy(&patches[i-1]);}
    patch_count=0;
}
u32 ml_install(u32 base)
{
    if(installed)return 1;
    main_base=base;if(!base||(base&0xfff))return 0;
    volatile uptr *vt=(volatile uptr *)(main_base+VT);
    const u32 offsets[]={0x324,0x318,0x31c,0xc4,0x2f8};
    const u32 expected[]={0x11998b0,0x2cbfcc,0x2e5810,0x2a1d8c,0x119f7a0};
    for(u32 i=0;i<5;++i)if(vt[offsets[i]/4]!=main_base+expected[i]){
        log_event("foreign_vtable_refused",0,offsets[i],vt[offsets[i]/4],main_base+expected[i]);return 0;}
    if(*(u32 *)(main_base+0x2ab670)!=0xe92d47f0u||*(u32 *)(main_base+0x2ab674)!=0xe24dd018u)return 0;
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
    if(*(u32 *)(main_base+0x3078b8)!=0xe92d4bf0u||*(u32 *)(main_base+0x3078bc)!=0xe28db018u)return 0;
    if(*(u32 *)(main_base+0x308b3c)!=0xe92d47f0u||*(u32 *)(main_base+0x308b40)!=0xed2d8b02u)return 0;
#endif
    original_weapon=(NativeCall)vt[0x324/4];original_common1=(NativeCall)vt[0x318/4];
    original_common2=(NativeCall)vt[0x31c/4];original_layer=(NativeLayer)vt[0xc4/4];virtual_request=(NativeCall)vt[0x2f8/4];
    uptr detours[]={(uptr)weapon,(uptr)common1,(uptr)common2,(uptr)layer_hook};
    for(u32 i=0;i<4;++i){
        patches[i]=forge_patch_create((void *)(vt+offsets[i]/4),&detours[i],4,0);patch_count=i+1;
        if(patches[i].address)forge_patch_enable(&patches[i]);
        if(!patches[i].enabled||vt[offsets[i]/4]!=detours[i]){restore();return 0;}
    }
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
    volatile uptr *equipment_vt=(volatile uptr *)(main_base+0x1752088);
    if(equipment_vt[0x28/4]!=main_base+0x3077f0){restore();return 0;}
    original_equipment=(NativeCall)equipment_vt[0x28/4];
    uptr equipment_detour=(uptr)preview_equipment;
    patches[4]=forge_patch_create((void *)(equipment_vt+0x28/4),&equipment_detour,4,0);patch_count=5;
    if(patches[4].address)forge_patch_enable(&patches[4]);
    if(!patches[4].enabled){restore();return 0;}
#endif
#if ML_WORLD_COMBAT && ML_WORLD_PRESENTATION
    volatile uptr *poly=(volatile uptr *)(main_base+0x1790c84+96);
    if(*poly!=main_base+0xab7f2c){restore();return 0;}
    world_original_poly=(int (*)(void *))*poly;
    uptr poly_update=(uptr)world_poly_update;
    patches[5]=forge_patch_create((void *)poly,&poly_update,4,0);patch_count=6;
    if(patches[5].address)forge_patch_enable(&patches[5]);
    if(!patches[5].enabled){restore();return 0;}
#endif
    forge_hook_create((void *)(main_base+0x2ab670),(void *)request_hook,(void **)&original_request);
    if(!original_request){restore();return 0;}
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
    forge_hook_create((void *)(main_base+0x3078b8),(void *)preview_placement,(void **)&original_placement);
    if(!original_placement){restore();return 0;}
    forge_hook_create((void *)(main_base+0x308b3c),(void *)preview_equipment_motion,(void **)&original_equipment_motion);
    if(!original_equipment_motion){restore();return 0;}
#endif
#if ML_WORLD_COMBAT
    if(!install_layout()){restore();log_event("layout_guard_refused",0,0,0,0);return 0;}
    if(!world_install()){restore();log_event("world_combat_guard_refused",0,0,0,0);return 0;}
#endif
    if(!world_style_save_install(base)||!world_style_menu_install(base)){
        restore();log_event("world_style_install_failed",0,0,0,0);return 0;
    }
    installed=1;log_event("clean_backend_installed",0,4,0x2ab670,8);return 1;
}

/* Freestanding C helpers; no allocator and no resource ownership. */
void *memset(void *p,int v,unsigned n){unsigned char *d=p;for(unsigned i=0;i<n;++i)d[i]=(unsigned char)v;return p;}
void *memcpy(void *p,const void *q,unsigned n){unsigned char *d=p;const unsigned char *s=q;for(unsigned i=0;i<n;++i)d[i]=s[i];return p;}
