/* Ordinary Recomp only. All mesh poses are in scene space. */
#define STD_DETAIL 1
#define STD_GU_LINE 1
#define STD_SPIRIT_BODY 1
#define STD_SHARED_SPIRIT 1
#define STD_VEIL 1
#define STD_AURA 1
#define STD_AZURE 1
#define STD_PRISM 1
#define STD_ORBIT 1
enum { STD_COUNT=245 };
enum { STD_THREAD_FIRST=223, STD_ICE_CORE=STD_COUNT-2, STD_ICE_EDGE=STD_COUNT-1 };
static void *std_res[STD_COUNT];
static unsigned std_cast_tier;
/* Register the v, w and x series plus the seven charge curves. Confirm the complete
   path when registering, and pointer identity on every draw. */
static unsigned std_resource_index(const char *n){
#ifdef STD_ORBIT
    /* The seven former seated flashes now resolve to independent curves. */
    if(n[7]=='l' && n[13]=='h' && n[17]=='6' && n[18]=='8' && n[19]=='0'
       && (unsigned)(n[20]-'1')<7)return 216+(n[20]-'1');
#endif
    if(n[7]!='l'||(n[13]!='v'&&n[13]!='w'&&n[13]!='x')||
       (unsigned)(n[14]-'0')>9||(unsigned)(n[15]-'0')>9)return STD_COUNT;
    return (n[13]=='x'?200:n[13]=='w'?100:0)+10*(n[14]-'0')+(n[15]-'0');
}
static void std_bind(void *r){
    const char *n=(const char *)r+8;
    unsigned id=std_resource_index(n);
    if(id>=STD_COUNT)return;
#ifdef STD_ORBIT
    if(id>=216&&id<STD_THREAD_FIRST){
        char orbit[]="effect/lsstd/haze6801_p";
        orbit[20]=n[20];
        if(world_resource_path(n,orbit))std_res[id]=r;
        return;
    }
#endif
    char path[]="effect/lsstd/v00_p";
    path[13]=n[13];path[14]=n[14];path[15]=n[15];
    if(world_resource_path(n,path))std_res[id]=r;
}
#include "std_iai.inc"
typedef struct {float p[3],yaw,roll,pitch,size,length;} StdPose;
static StdPose std_pose[STD_COUNT];
static struct {
    void *actor;
    unsigned area,binding,serial,tier,rank,age,seq,charge,iai_tier;
    struct {
        float p[3],angle,scale;
        unsigned id,life;
    } hits[4]; /* regular, Harvest Moon, Sakura I and II use distinct pose IDs */
    unsigned petals;
    float tip[17][3],inner[17][3],grip[17][3],sample;
    float paths[10][13][3],anchor[3],last_frame;
    unsigned heading,wire_start,charged,blossom,silk_logged;
    float wrist[3],bloom[3],bloom_yaw,cast[3],coil[12][3];
    unsigned coil_size;
    float coil_frame;
    struct {
        unsigned serial,launched,edges,warning,done,contact;
        unsigned scanned,slots;
        unsigned char connected[128],start[12],span[12];
        float lines[12][17][3];
        float wrist[3],cog[3],center[3],touch[3],touched,clock;
    } moon;
    struct {
        float point[3],yaw;
        unsigned index,tier,life;
    } fracture[2];
    unsigned page,aiki,silk_tier;
#ifdef STD_GU_LINE
#ifdef STD_SPIRIT_BODY
    unsigned aura_started;
#ifdef STD_VEIL
#ifdef STD_AURA
#ifdef STD_AZURE
    struct {unsigned live,pending,next,sacred;float born,p[3];} lock;
#endif
#ifdef STD_ORBIT
    struct {float line[3][33][3];unsigned phase,last,wisp,clock,air,pulse;} orbit;
#endif
    struct {unsigned events,hold,next,tail;float born,anchor[3],fade_start;} aura;
#endif
    unsigned draw_credit;
    struct { unsigned locked,heading; float center[3],line[2][33][3]; } round;
#ifdef STD_ORBIT
    struct { unsigned stroke,yaw; float born,air_start,tip[3],floor; } helm;
#endif
    struct { unsigned active,next; float start; } swap;
#endif
#ifdef STD_SHARED_SPIRIT
    unsigned sound_mask;
#endif
#endif
    unsigned divide_link,line_age,line_depth;float last_tip[3];
#endif
    unsigned count,trail,signal,gauge,paid,pre_spend,spend_action;
#ifdef STD_DETAIL
    struct {
        unsigned tag,drawn,life,span,hue,charged,age;
        float peak,arc[33][3],threads[4][13][3];
    } detail;
#endif
    float reach;
} sv;
static void std_helm_hit(void *a,const float *p,unsigned tier,unsigned index){
    if(a!=sv.actor||byte(a,AREA)!=sv.area||!iai_handle||tier>3||!tier||index>=7)return;
    // At most two slashes coexist, even when hitstop bunches contacts together.
    unsigned slot=index&1;
    sv.fracture[slot]=(__typeof__(sv.fracture[0])){{p[0],p[1],p[2]},
        (short)u16(a,HEADING)*.0000958738f,index,tier,index==6?15:6};
    log_event("std_helm",tier,index,word(a,0x3330),u16(a,MOTION));
}
static void std_hit(void *a,const float *p,unsigned shell){
    if(a!=sv.actor||byte(a,AREA)!=sv.area||!iai_handle)return;
    unsigned slot=shell==W_HARVEST_SHELL?1:shell==W_SAKURA_FIRST_SHELL?2:
                  shell==W_SAKURA_SECOND_SHELL?3:0;
    unsigned tier=shell==RISE_IAI_SHELL?sv.iai_tier:sv.tier;
    __typeof__(sv.hits[0]) *h=sv.hits+slot;
    for(unsigned k=0;k<3;k++)h->p[k]=p[k];
    h->life=slot?4:6;
    h->scale=slot==1?.57f:slot?.47f:1.f;
    h->id=slot?47+slot:4+tier;
    ++sv.seq;
    h->angle=slot>=2?(slot==2?.69f:-.57f):(sv.seq&1)?.86f:-.72f;
    log_event("std_cut",shell,tier,sv.seq,world_hit);
}
static void std_show(void *a,unsigned id,const float *p,float yaw,float pitch,float roll,float size){
    if(id>=STD_COUNT||!std_res[id]||size<=0)return;
    StdPose *q=std_pose+id;
    *q=(StdPose){{p[0],p[1],p[2]},yaw,roll,pitch,size,size};
    stock_body_emit(a,0x5900+id,p,0);
}
#ifdef STD_ORBIT
/* Finite stock model effects. Each cue has one owner on the motion clock,
   including entries reached after a buffered cancel or a short hit stop. */
static void std_gu_emit(void *a,unsigned id,const float *p,unsigned yaw,unsigned bit){
    if(!p||(sv.aura.events&bit))return;
    sv.aura.events|=bit;
    uptr proof=stock_body_emit(a,0x7000+id,p,yaw);
    log_event("std_gu_layers",id,sv.serial,sv.tier,!!proof);
}
#endif
static int std_strip(void *g,unsigned id);
static int std_draw(unsigned i,void *g,void *effect,void *r){
    if(!iai_handle||!sv.actor||iai_manager!=*(void **)(main_base+0x18509e8))return 0;
    const char *name=(const char *)r+8;
    if(name[0]!='e')return 0;
#ifdef STD_ORBIT
    /* A charge pulse must not be left behind when the hunter steps. */
    if(name[7]=='l'&&name[9]=='n'&&
       (world_resource_path(name,"effect/lsnative/bud")||world_resource_path(name,"effect/lsnative/rise")))
        return !sv.orbit.pulse||!sv.aura.hold||!world_bound||world.move!=W_SACRED||
               (world.source!=W_SACRED_CHARGE&&world.source!=W_SACRED_CHARGE_LOOP);
#endif
    if(name[7]=='p'){
        if(name[10]!='w'||name[11]!='0'||name[12]!='7')return 0;
        const char *path=name[18]=='0'?"effect/pl/w07/w07_000":
                         name[18]=='5'?"effect/pl/w07/w07_500":
                         name[18]=='1'?"effect/pl/w07/w07_100":0;
        if(!path||!world_resource_path(name,path))return 0;
        /* The W07 proof instance owns its hunter at +0x30. No global PEL edits. */
        void *parent=(void *)(uptr)word(effect,0x30);
        if(!parent||(parent!=sv.actor && (uptr)parent!=word(sv.actor,0x23a0))||!local_guild(sv.actor))return 0;
        unsigned mask=1u<<(name[18]-'0');
        static unsigned suppressed;
        if(!(suppressed&mask)){
            suppressed|=mask;
            log_event("std_w07_hidden",mask,i,(uptr)sv.actor,u16(sv.actor,MOTION));
        }
        return 1;
    }
    if(name[7]!='l'&&name[7]!='r')return 0;
    unsigned id=std_resource_index(name);
    int registered=id<STD_COUNT&&r==std_res[id];
    if(i==2&&registered){
#ifdef STD_DETAIL
        if(id>=200)return std_strip(g,id);
        if(id>=190&&id<=197)return std_strip(g,id);
#endif
        if(id<58||(id>=128&&id<152))return std_strip(g,id);
        if(id>=123&&id<=126)return std_strip(g,id-83);
    }
    if(!i){
        if(registered){
            void *p=(void *)(uptr)word(g,0xb0);
            StdPose *q=std_pose+id;
            if(!p)return 1;
            if(!q->size)return 1;
            static unsigned seen[(STD_COUNT+31)/32];
            unsigned bit=1u<<(id&31);
            if(!(seen[id>>5]&bit)){seen[id>>5]|=bit;log_event("std_draw",id,(uptr)r,word(&q->size,0),0);}
            for(unsigned j=0;j<2;j++){
                unsigned off=j*16;
                for(unsigned k=0;k<3;k++){
                    set_real(p,0x20+off+4*k,q->p[k]);set_real(p,0x80+off+4*k,0);
                    set_real(p,0xd0+off+4*k,k==2?q->length:q->size);
                }
                set_real(p,0x40+4*j,1);set_real(p,0x60+off,q->pitch);
                set_real(p,0x64+off,q->yaw);set_real(p,0x68+off,q->roll);
            }
            return 0;
        }
        /* effect/rise_ls/f... and effect/lsstd/r... */
        if((name[7]=='r'&&name[15]=='f')||(name[7]=='l'&&name[13]=='r'))iai_prepare_model(g,r);
    }
    /* Route only possible matches. Each handler still verifies the full name or resource. */
    if(name[7]=='r'&&name[15]=='s')sacred_body_draw(i,g,r);
    else if((name[7]=='r'&&name[15]=='b')||(i==1&&name[7]=='l'&&name[13]=='s'))
        iai_body_draw(i,g,r);
    return 0;
}
/* GU type-1 polylines consume world-space samples relative to both
 * particle origins. Every strip is an independent one-frame request. */
static float std_length(float x,float y,float z){
    float sum=x*x+y*y+z*z,d;
    __asm__("vsqrt.f32 %0, %1":"=t"(d):"t"(sum));
    return d;
}
static void std_path(float dst[][3],float src[][3],unsigned n,unsigned curved){
    float accumulated[17]={0};
    for(unsigned i=1;i<sv.count;i++){
        float *p=src[i],*q=src[i-1];
        float step=std_length(p[0]-q[0],p[1]-q[1],p[2]-q[2]);
        accumulated[i]=accumulated[i-1]+(step>2?step:2);
    }
    unsigned i=0;
    for(unsigned j=0;j<n;j++){
        float at=accumulated[sv.count-1]*j/(n-1);
        while(i+2<sv.count&&at>accumulated[i+1])i++;
        float t=(at-accumulated[i])/(accumulated[i+1]-accumulated[i]);
        const float *a=i?src[i-1]:src[i],*b=src[i];
        const float *c=i+1<sv.count?src[i+1]:b,*d=i+2<sv.count?src[i+2]:c;
        float arm[3];
        for(unsigned k=0;k<3;k++){
            if(curved){
                /* Clamped cubic B-spline rounds off abrupt changes in the
                   hunter's velocity. Keep both ends pinned to the blade. */
                float u=1-t;
                float x=i?a[k]:2*b[k]-c[k],y=i+2<sv.count?d[k]:2*c[k]-b[k];
                dst[j][k]=(x*u*u*u+b[k]*(4-6*t*t+3*t*t*t)+c[k]*(4-6*u*u+3*u*u*u)+y*t*t*t)/6;
                float origin=sv.grip[i][k]+t*(sv.grip[i+1][k]-sv.grip[i][k]);
                arm[k]=dst[j][k]-origin;
            }else{
                float m=(c[k]-a[k])*.5f,r=(d[k]-b[k])*.5f,l=c[k]-b[k];
                dst[j][k]=b[k]+t*(m+t*(3*l-2*m-r+t*(m+r-2*l)));
            }
        }
        /* Keep the interpolated point on the blade's sphere around the
           moving grip. Otherwise fast sweeps cut straight across the arc. */
        if(curved){
            float len=std_length(arm[0],arm[1],arm[2]);
            float radius=(src==sv.tip?181.f:143.f);
            if(len>24&&len<310)for(unsigned k=0;k<3;k++)
                dst[j][k]+=arm[k]*(radius/len-1)*.72f;
        }
    }
}
/* Separate GU emitters keep their own origins and widths. Reuse only the
 * sampled tip spline for the identical pose, never a live particle. */
static struct {
    unsigned count,n,curved;
    float points[33][3],grip[3],tip[3];
} std_sweep;
static const float (*std_tip_curve(unsigned n,unsigned curved))[3]{
    if(std_sweep.count==sv.count && std_sweep.n==n && std_sweep.curved==curved){
        unsigned k=0;
        while(k<3 && std_sweep.tip[k]==sv.tip[0][k] && std_sweep.grip[k]==sv.grip[0][k])k++;
        if(k==3)return std_sweep.points;
    }
    std_path(std_sweep.points,sv.tip,n,curved);
    std_sweep.count=sv.count;std_sweep.n=n;std_sweep.curved=curved;
    for(unsigned k=0;k<3;k++){
        std_sweep.tip[k]=sv.tip[0][k];std_sweep.grip[k]=sv.grip[0][k];
    }
    return std_sweep.points;
}
static int std_strip(void *g,unsigned id){
    unsigned kind=id/4,n=id>=128?17:id>=54?33:kind==2?3:(kind==7||kind==8)?33:kind>=6?13:9,off=u16(g,0xd4);
    void *particle=(void *)(uptr)word(g,0xb0);
#ifdef STD_DETAIL
    if(id>=190)n=id<194||id>=200?33:13;
#endif
    if(!particle||off<0x80||off>0x300||byte(particle,125)!=n)return 1;
    const float *b=0;
    if(id<36||(id>=54&&id<58)||(id>=200&&id<208)){
        void *w=(void *)(uptr)word(sv.actor,0x23a0);
        if(!w||word(w,0x30)!=(uptr)sv.actor)return 1;
        b=world_bone(w,0);
        if(!b)return 1;
        if(sv.count&&sv.trail)for(unsigned k=0;k<3;k++){
            sv.tip[0][k]=b[12+k]+181*b[8+k];
            sv.inner[0][k]=b[12+k]+143*b[8+k];
            sv.grip[0][k]=b[12+k];
        }
    }
    float path[33][3];
    const float (*samples)[3]=path;
#ifdef STD_DETAIL
#ifdef STD_GU_LINE
#ifdef STD_VEIL
#ifdef STD_ORBIT
    if(id>=STD_THREAD_FIRST){
        if(mix_iai_strip(id,particle,path))samples=path;
        else samples=sv.round.line[id!=STD_ICE_CORE];
    }else if(id>=216){
        if(!sv.aura.hold&&!sv.orbit.air)return 1;
        samples=sv.orbit.line[id>=220?2:id==219];
    }else
#endif
    if(id>=208){
        unsigned layer=(id-208)/4;
        samples=sv.round.line[layer];
    }else
#endif
    if(id>=200){
        unsigned count=sv.count;
        if(count<2||!sv.paid)return 1;
        samples=std_tip_curve(33,1);
    }else
#endif
    if(id>=190){
        if(id<194){
            if(!sv.detail.life||!sv.detail.span)return 1;
            unsigned end=32*sv.detail.life/sv.detail.span;
            for(unsigned j=0;j<n;j++){
                float v=j*end/32.f;
                unsigned i=(unsigned)v,h=i<32?i+1:i;
                for(unsigned k=0;k<3;k++)
                    path[j][k]=sv.detail.arc[i][k]+(v-i)*(sv.detail.arc[h][k]-sv.detail.arc[i][k]);
            }
        }else samples=sv.detail.threads[id-194];
    }else
#endif
    if(id>=128){
        unsigned slot=(id-128)%12;
        if(slot>=sv.moon.slots)return 1;
        samples=sv.moon.lines[slot];
    }else if((id>=36&&id<44)||(id>=52&&id<54)){
        samples=sv.paths[id>=52?id-44:id-36];
    }else if(kind==2){
        float reach=sv.signal&&id==8+sv.rank?(9-sv.signal)*.125f:sv.reach;
        for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)
            path[j][k]=b[12+k]+(14+84*j*reach)*b[8+k];
    }else{
        if(sv.count<2||!sv.trail)return 1;
        if(kind==5||(kind==6&&sv.trail>=3&&sv.trail<=5))
            std_path(path,sv.inner,n,kind>=7);
        else samples=std_tip_curve(n,kind>=7);
    }
    for(unsigned j=0;j<2;j++)for(unsigned v=0;v<n;v++)for(unsigned k=0;k<3;k++){
        float origin=real(particle,0x20+j*16+k*4);
        set_real(particle,off+(j*n+v)*16+k*4,samples[v][k]-origin);
    }
    static unsigned seen[(STD_COUNT+31)/32];
    unsigned bit=1u<<(id&31);
    if(!(seen[id>>5]&bit)){
        seen[id>>5]|=bit;log_event(id>=STD_THREAD_FIRST?"std_ice_ribbon":"std_strip",id,n,off,u16(sv.actor,MOTION));
    }
    return 0;
}
static unsigned std_spirit_tag(unsigned tag){
    return tag==1||(tag>=21&&tag<=28)||(tag>=30&&tag<=34);
}
static void std_blade(void *a,const float *b,unsigned tier,float size,float reach,unsigned tag,float f){
    if(!b)return;
    unsigned spirit=std_spirit_tag(tag);
    if(spirit&&!sv.paid)return;
#ifdef STD_DETAIL
#ifdef STD_SPIRIT_BODY
    if(spirit)sv.detail.life=0;
    else
#endif
    if(spirit||tag==39||tag==40||tag==5||tag==35)sv.detail.drawn=tag;
#endif
    if(!tag||sv.trail!=tag||f<sv.sample||f>sv.sample+4){
        sv.count=0;sv.trail=tag;
        if(tag)log_event("std_trail",tag,tier,(unsigned)(f*100),u16(a,MOTION));
    }
    if(tag&&(!sv.count||sv.sample!=f)){
        std_sweep.count=0;
        unsigned depth=tag==1?17:spirit?9:tag>=3&&tag<=5?tag+4:tag>=10&&tag<20?3:tag>=30?7:5;
#ifdef STD_GU_LINE
        if(spirit)depth=tag==1?16:10;
#endif
        if(sv.count<depth)sv.count++;
        for(unsigned j=sv.count-1;j;j--)
            for(unsigned k=0;k<3;k++){
                sv.tip[j][k]=sv.tip[j-1][k];sv.inner[j][k]=sv.inner[j-1][k];sv.grip[j][k]=sv.grip[j-1][k];
            }
        sv.sample=f;
    }
    sv.reach=reach;
    if(!spirit&&(tag<10||tag>=20)&&size>.32f&&(!sv.signal||sv.rank!=tier))stock_body_emit(a,0x5908+tier,b+12,0);
    if(sv.count){
        for(unsigned k=0;k<3;k++){
            sv.tip[0][k]=b[12+k]+181*b[8+k];sv.inner[0][k]=b[12+k]+143*b[8+k];sv.grip[0][k]=b[12+k];
        }
    }
    if(size<=0)return;
    if(spirit){
#ifdef STD_GU_LINE
        /* Drop the oldest samples as the tip decelerates. Only one GU
           stripe is drawn, including the tapered part after the cut. */
        if(sv.count>1){
            const float *v=sv.tip[0],*p=sv.count==2?sv.tip[1]:sv.last_tip;
            float speed=std_length(v[0]-p[0],v[1]-p[1],v[2]-p[2]);
            for(unsigned k=0;k<3;k++)sv.last_tip[k]=v[k];
            if(sv.count==2)sv.line_depth=sv.line_age=0;
            if(speed>17){
                sv.line_age=0;sv.line_depth=sv.count;
            }else if(sv.line_depth)sv.line_age++;
            if(sv.line_depth&&sv.line_age<(tag==1?13:8)){
                unsigned phase=sv.line_age*3/(tag==1?13:8);
                stock_body_emit(a,0x5900+(phase==0?54:phase==1?200:204)+tier,b+12,0);
            }
        }
#else
        if(sv.count>1)stock_body_emit(a,0x5936+tier,b+12,0);
#endif
        return;
    }
    if(sv.count>1&&tag>=10&&tag<20){
        stock_body_emit(a,0x5918+tier,b+12,0);
    }else if(sv.count>1&&((tag>=3&&tag<=5)||tag>=30)){
        if(size>.33f)stock_body_emit(a,0x591c+tier,b+12,0);
        if(size>.5f)stock_body_emit(a,0x5920+tier,b+12,0);
        if(size>1.1f)stock_body_emit(a,(tag<=5?0x5918:0x5914)+tier,b+12,0);
    }else if(sv.count>1){
        stock_body_emit(a,0x5900+tier,b+12,0);
        if(size>.73f)stock_body_emit(a,0x5910+tier,b+12,0);
        if(size>1.1f)stock_body_emit(a,0x5914+tier,b+12,0);
    }

}
#ifdef STD_VEIL
#include "std_veil.inc"
#ifdef STD_AURA
#include "std_aura.inc"
#endif
#endif
#include "std_moves.inc"
#ifdef STD_SHARED_SPIRIT
#include "std_shared_spirit.inc"
#endif
#ifdef STD_DETAIL
#include "std_details.inc"
#endif
#ifdef STD_SPIRIT_BODY
#include "std_spirit_body.inc"
#endif
void ml_std_after_update(void){
    if(!iai_arc && !std_media && !iai_failed && !sv.actor && !std_core_active){
        /* The input layer sees the selected hunter during the loading
           screen. Queue dependencies on the game thread, before the first
           playable movement update. Do nothing on the title or in town. */
        if(rise_ls_control_mode && std_quest_stage()==2 && world_scroll_actor() && std_can_release()){
            std_core_part(STD_ATTACK);
            std_bank_part(&std_media,&std_media_cursor,"arc/forge/rise_ls_vfx_data",STD_MEDIA_COUNT,0);
        }
        return;
    }
    unsigned stage=std_quest_stage();
    if(stage==2 || stage==1)return;
    /* The return countdown and its live hunter may still use the effects. */
    if(stage!=0 && world_scroll_quest_actor())return;
    sv.actor=0;
    __atomic_store_n(&std_dry_owner,0,__ATOMIC_RELAXED);
    __atomic_store_n(&std_mix_owner,0,__ATOMIC_RELAXED);
    std_release_bank(stage);
}
#include "mix_strokes.inc"
static void std_tick(void *a){
#ifdef STD_ORBIT
    sv.orbit.air=0;
#endif
    std_sweep.count=0;
    if(!a||!local_guild(a)||(short)u16(a,HP)<=0){sv.actor=0;__atomic_store_n(&std_mix_owner,0,__ATOMIC_RELAXED);return;}
    u32 sound_owner=rise_ls_extra_request?(u32)(uptr)a:0;
    __atomic_store_n(&std_mix_owner,sound_owner,__ATOMIC_RELAXED);
    __atomic_store_n(&std_dry_owner,u16(a,STATE)==16&&u16(a,ACTION)==21?sound_owner:0,__ATOMIC_RELAXED);
    unsigned rank=word(a,0x3330),area=byte(a,AREA),motion=u16(a,MOTION);
    if(rank>3)return;
    if(sv.actor!=a||sv.area!=area){
        iai_casts[0].owner=iai_casts[1].owner=0;
        iai_body_runs[0].owner=iai_body_runs[1].owner=0;
        sb_state.actor=0;
        sv=(__typeof__(sv)){.actor=a,.area=area,.rank=rank,.tier=rank,.gauge=word(a,0x2780)};
    }
    if(world_bound && world.move==W_BIG && motion==0x500+world.slot && real(a,FRAME)<18)
        std_cast_tier=rank;
#if defined(STD_SHARED_SPIRIT) && !defined(STD_AZURE)
    if(std_first_charge){
        void *owner=std_first_charge;
        std_first_charge=0;
        if(owner==a&&world_bound&&world.actor==(uptr)a&&world.move==W_SACRED&&
           world.sacred_charge==1&&u16(a,STATE)==16&&u16(a,MOTION)==0x500+world.slot)
            stock_iai_body_start(a);
    }
#endif
    std_iai_tick(a);
    float f=real(a,FRAME);
    int visual_ready=iai_handle && iai_manager==*(void **)(main_base+0x18509e8);
    float yaw=0;
    const float *b=0,*cog=0;
    if(visual_ready){
        yaw=(short)u16(a,HEADING)*.0000958738f;
        void *w=(void *)(uptr)word(a,0x23a0);
        b=w&&word(w,0x30)==(uptr)a?world_bone(w,0):0;
        cog=world_bone(a,0);
        if(rank>sv.rank&&u16(a,STATE)==16){sv.age=8;log_event("std_rank",sv.rank,rank,motion,0);}
        sv.rank=rank;
        sv.signal=0;
        if(sv.age){
            if(rank&&b){
                sv.signal=sv.age;
                sv.reach=0;
                stock_body_emit(a,0x5908+rank,b+12,0);
            }
            sv.age--;
        }
        if(sv.blossom){
            std_show(a,76,sv.bloom,sv.bloom_yaw,0,.045f,.45f+.075f*sv.blossom);
            sv.blossom--;
        }
        for(unsigned slot=0;slot<2;slot++){
            __typeof__(sv.fracture[0]) *hit=&sv.fracture[slot];
            if(!hit->life)continue;
            unsigned last=hit->index==6;
            float decay=hit->life/(last?15.f:6.f);
            float size=(last?1.15f:.75f+.033f*hit->index)*(.4f+.6f*decay);
            std_show(a,(last?172:164+slot*4)+hit->tier,hit->point,
                hit->yaw+.42f*hit->index,0,last?0:(slot?-.17f:.17f),size);
            --hit->life;
        }
        for(unsigned slot=0;slot<4;slot++){
            __typeof__(sv.hits[0]) *h=sv.hits+slot;
            if(!h->life)continue;
#ifdef STD_ORBIT
            if(slot>=2&&(sv.petals&(1u<<slot))){
                sv.petals&=~(1u<<slot);
                std_gu_emit(a,13,h->p,u16(a,HEADING)+(slot==2?4096:-4096),0);
            }
#endif
            std_show(a,h->id,h->p,yaw,0,h->angle,h->scale*(.4f+.12f*h->life));
            h->life--;
        }
    }
    /* Weapon sound timing follows the native action even if the large
       effect archives are still pending or could not be loaded. */
    int active=world_bound&&world.actor==(uptr)a&&world.epoch==area&&motion==0x500+world.slot;
    /* GU can debit on the action switch one update before the motion.
       Ignore gradual drain, unrelated gauge clears and the dry opener. */
    unsigned gauge=word(a,0x2780),act=u16(a,ACTION);
    unsigned spent=sv.gauge>=gauge+5;
#ifdef STD_VEIL
    /* The field draw debits at entry. Action 20 spans both MOT301 and
       Spirit I, which can start at F43. Never carry this through a cancel. */
    if(active||act!=20||u16(a,STATE)!=16)sv.draw_credit=0;
    else if(spent&&f<10&&!sv.draw_credit){
        sv.draw_credit=1;
        rise_extra_play(a,RISE_SE_COUNTER_GLOW,1668345424u);
    }
#endif
    /* Let native Spirit I start on press. Hold only its debit cue until
       an overlapping X can no longer convert the opening into a thrust. */
    unsigned checking=act==16&&world.keys.opening&&
        ((world.keys.waiting&ML_R)||world.keys.ready==(ML_R|ML_X));
    if(sv.pre_spend&&!checking)sv.pre_spend--;
    if(spent&&!active&&act!=17){
        sv.pre_spend=3;sv.spend_action=act;
    }
    sv.gauge=gauge;
#ifdef STD_GU_LINE
    /* A confirmed dividing link is itself a valid non-debiting branch:
       the counter can skip Spirit II and an uppercut replaces its motion.
       Carry only through this transition, never through neutral or a roll. */
    int divide=act==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion);
    int link=act==254&&world_bound&&world.actor==(uptr)a&&world.epoch==area&&
        (world.source==W_DIVIDING_LINK_STILL||world.source==W_DIVIDING_LINK_STEP||
         world.source==W_SPIRIT_UPPER_DIVIDING||world.source==W_SPIRIT_UPPER_DIVIDING_STEP);
    if(u16(a,STATE)!=16)sv.divide_link=0;
    else if(sv.serial!=motion||f+.1f<sv.last_frame){
        int paid_prev=sv.paid&&(sv.serial==0x56a||sv.serial==0x582||sv.serial==0x583||
            (sv.serial>=0x560&&sv.serial<=0x562)||sv.serial==0x599||sv.serial==0x59b||sv.serial==0x59d);
        sv.divide_link=link||(divide&&(paid_prev||sv.divide_link));
    }else if(!link&&act!=WORLD_DIVIDING_ACTION&&act!=254)sv.divide_link=0;
#endif
    if(sv.binding!=bind_generation||sv.serial!=motion||f+.1f<sv.last_frame){
#ifdef STD_DETAIL
        sv.detail.tag=motion<<8;
        sv.detail.life=0;
        sv.detail.peak=0;
#endif
#ifdef STD_SPIRIT_BODY
        sv.aura_started=0;
#ifdef STD_VEIL
        sv.round.locked=0;
#ifdef STD_ORBIT
        if(active&&world.move==W_THRUST)sv.helm.stroke=0;
        if(active&&world.move==W_RISE)sv.wire_start=0;
#endif
#ifdef STD_AURA
        sv.aura.events=0;
        if(!sv.aura.hold)sv.aura.next=0;
#endif
#endif
#ifdef STD_SHARED_SPIRIT
        sv.sound_mask=0;
#endif
#endif
        int release_web=active&&world.move==W_SILK&&world.source==W_SERENE_STRIKE&&
                        sv.serial==0x536&&sv.wire_start&&sv.binding+1u==bind_generation;
        sv.paid=0;
        sv.trail=0;sv.count=0;sv.binding=bind_generation;sv.serial=motion;sv.tier=rank;
        if(active&&world.move==W_BIG)sv.iai_tier=rank;
        if(active&&world.move==W_SILK){
            if(world.source==W_KICK_LEAP||world.source==W_KICK_HIT)sv.silk_tier=rank;
            if(world.source==W_KICK_HELM_RISE&&world.rank>0&&world.rank<=3)sv.silk_tier=world.rank;
            if(!release_web){
                sv.heading=u16(a,HEADING);
                for(unsigned k=0;k<3;k++)sv.anchor[k]=real(a,0x40+4*k);
            }
            sv.wire_start=sv.charged=sv.coil_size=sv.silk_logged=0;
        }
    }
#ifdef STD_GU_LINE
#ifdef STD_VEIL
    if(sv.draw_credit==1&&motion==0x568){
        sv.draw_credit=2;sv.paid=1;sv.pre_spend=0;
        log_event("std_draw_paid",motion,act,sv.tier,gauge);
    }
#endif
    if(divide&&sv.divide_link&&!sv.paid){
        sv.paid=1;sv.divide_link=0;
        log_event("std_divide_paid",motion,act,sv.tier,gauge);
    }
#endif
    /* Moving and evade links bind paid Spirit I at F44/F48. Keep the
       same-action debit requirement and never grant dry action 17. */
    int late_first=act==16&&motion==0x568&&u16(a,STATE)==16&&f<62;
    if(!active&&!checking&&sv.pre_spend&&act==sv.spend_action&&(f<=24||late_first)&&
       (motion==0x568||motion==0x56a||motion==0x56c||motion==0x582||motion==0x583||
        motion==0x57f||motion==0x529||motion==WORLD_RECKONING_MOTION||
        (act==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion))||
        (motion>=0x560&&motion<=0x562)||motion==0x599||motion==0x59b||motion==0x59d||
        w_rise_air_landing(act,motion))){
#ifdef STD_VEIL
        if(!sv.draw_credit)rise_extra_play(a,RISE_SE_COUNTER_GLOW,1668345424u);
#endif
        sv.paid=1;sv.pre_spend=0;
        log_event("std_spend",motion,act,sv.tier,gauge);
    }
#ifdef STD_DETAIL
    sv.detail.drawn=0;
#endif
#ifdef STD_SPIRIT_BODY
#if defined(STD_SHARED_SPIRIT) && (!defined(STD_VEIL) || defined(STD_AURA))
    if(!active)std_paid_sound(a,motion,act,f);
#endif
    if(visual_ready&&!active){
#ifdef STD_ORBIT
        unsigned started=sv.aura_started;
#endif
        std_spirit_body(a,motion,act,f);
#ifdef STD_ORBIT
        if(!started&&sv.aura_started&&cog){
            float p[3];
            for(unsigned j=0;j<3;j++)p[j]=cog[12+j]+(b?.22f*(b[12+j]-cog[12+j]):0);
            std_gu_emit(a,motion==0x568?4:5,p,u16(a,HEADING),4);
        }
#endif
    }
#endif
    sv.last_frame=f;
    if(!visual_ready){sv.rank=rank;return;}
    unsigned tier=sv.tier;
    std_field(a,active&&world.move==W_SILK&&world.source==W_HARVEST,cog);
    if(sv.aiki&&cog){std_show(a,44,cog+12,yaw+sv.aiki*.27f,0,0,.62f+sv.aiki*.045f);sv.aiki--;}
    if(!active&&u16(a,STATE)==16)std_native(a,b,motion,u16(a,ACTION),f,tier);
    if((motion==0x57f||motion==0x529)&&u16(a,ACTION)==30&&f>=17&&f<52){
#ifdef STD_ORBIT
        if(cog&&sv.paid&&f>=22&&f<30)std_gu_emit(a,rank==3?8:7,cog+12,u16(a,HEADING),8);
#endif
        std_blade(a,b,tier,1.08f,1,1,f);
        if(f>=39&&sv.paid&&sv.count>2){
            unsigned remaining=2+(unsigned)((52-f)*1.12f);
            if(sv.count>remaining)sv.count=remaining;
            if(f<40)log_event("std_round_tail",sv.count,sv.tier,rank,(unsigned)(f*100));
        }
    }
#ifdef STD_VEIL
    if(!active&&(motion==0x57f||motion==0x529)&&act==30)std_roundslash(a,cog,f);
    std_swap_veil(a,cog,f,active);
#endif
    if(active){
        std_special(a,b,cog,f,tier,yaw);
        if((world.move==W_BIG&&world.world_iai)||(world.move>=W_THRUST&&world.move<=W_LAND))
            mix_strokes(a,b,cog,f);
    }
#ifdef STD_AURA
    aura_update(a,b,cog,f,active);
#endif
#ifdef STD_DETAIL
    if(!active){std_details(a,b,cog,f,yaw,0);return;}
#else
    if(!active)return;
#endif
    if(world.move==W_FORESIGHT){
        if(world.foresight_gauge&&f<15)std_blade(a,b,1,.47f,1,0,f);
        if((world_counter_seen||world.counter_success)&&f>=48&&f<68)
            std_blade(a,b,tier,.36f+(f-48)*.035f,1,0,f);
        if(f>=68&&f<83)std_blade(a,b,tier,f<78?1.23f:(83-f)*.24f,1,2,f);
    }else if(world.move==W_BIG&&!world.world_iai){
        if(f>=18&&f<27)std_blade(a,b,tier,1.15f,1,0,f);
        if(f>=40&&f<50&&(world.counter_success||world_counter_seen)){
            const float *chest=world_bone(a,3);
            if(chest)std_show(a,12+tier,chest+12,yaw+f*.28f,0,0,(50-f)*.064f);
            if(f>=45)std_blade(a,b,tier,.7f,1,0,f);
        }
    }else if(world.move==W_SACRED){
        unsigned src=world.source,level=world.sacred_charge;
        if(src==W_SACRED_CLOSE&&f>=8&&f<15)std_blade(a,b,1,.64f,.28f,0,f);
        if((src==W_SACRED_CHARGE||src==W_SACRED_CHARGE_LOOP||w_sacred_is_step(src))&&level&&level<=3&&cog){
#ifndef STD_VEIL
            sv.charge++;
            std_show(a,12+level,cog+12,yaw+(sv.charge%120)*.104719755f,0,0,.85f+.08f*level);
#endif
        }
        unsigned stage=0;float age=0;
        if(src==W_SACRED_RELEASE&&level){stage=1;age=f-6;}
        if(src==W_SACRED_FINISH||src==W_SACRED_FINAL){stage=2;age=f-24;}
        if(src==W_SACRED_FINAL&&f>=52){stage=3;age=f-52;}
        if(src==W_SACRED_FINAL&&f>=49&&f<52){stage=3;age=f-52;}
        if(stage&&age>=-3&&age<0)std_blade(a,b,stage,0,1,2+stage,f);
        if(stage&&age>=0&&age<19){
            if(age<1)log_event("std_arc",stage,level,motion,(unsigned)(f*100));

#ifdef STD_ORBIT
            if(stage==3&&age<5&&cog){
                float p[]={cog[12],cog[13]+26,cog[14]};
                std_gu_emit(a,10,p,u16(a,HEADING),32);
            }
#endif
            sv.tier=stage;
            float k=(.68f+.32f*stage)*(age<11?1:(19-age)*.125f);
            std_blade(a,b,stage,k,1,2+stage,f);
        }
    }
#ifdef STD_DETAIL
    std_details(a,b,cog,f,yaw,1);
#endif
}
