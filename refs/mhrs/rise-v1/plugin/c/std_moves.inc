/* Slots on the stock motion clock, including GU aliases left in the
 * transition frames. Tags 10..19 are light trails, 30+ have a wide skirt. */
typedef struct {unsigned short motion;unsigned char open,close,tag;} StdWindow;
static const StdWindow std_windows[]={
    {0x565,21,45,10},{0x566,13,31,11},{0x567,11,31,12},
    {0x569,12,25,13},{0x570,12,25,13},{0x56b,11,29,14},
    {0x580,10,33,15},{0x581,10,33,16},
    {0x568,40,62,21},{0x56a,28,48,22},{0x56c,14,30,23},
    {0x56c,34,50,24},{0x56c,84,103,30},
    {0x582,30,53,25},{0x583,30,53,25},
    {WORLD_RECKONING_MOTION,35,54,31},{WORLD_RECKONING_MOTION,73,97,32},
    {0x596,9,31,17},{0x599,20,42,26},{0x59b,8,21,26},
    {0x59b,26,41,27},{0x59d,8,21,26},{0x59d,26,41,27},{0x59d,54,72,33}
};
static void std_native(void *a,const float *b,unsigned m,unsigned act,float f,unsigned tier){
    if(act==WORLD_DIVIDING_ACTION&&w_dividing_motion(m)){
        f-=w_dividing_recovery_offset(m);
        if(f>=21&&f<38)std_blade(a,b,tier,1.22f,1,34,f);
        return;
    }
    /* Field slots 96/97/98 map to GU 153/155/157. Keep their actual
       contact windows distinct even when a low landing reuses spirit I. */
    unsigned raw=*(const uint16_t *)((uptr)a+MOTION);
    if(raw>=0x560&&raw<=0x562)m=raw==0x560?0x599:raw==0x561?0x59b:0x59d;
    unsigned landing=w_rise_air_landing(act,m);
    if(landing){
        f-=w_rise_air_landing_offset(landing,m);
        if(f>=1&&f<21)std_blade(a,b,tier,1.06f,1,28,f);
        return;
    }
    if(act==30||w_round_recovery(16,act,m))return;
    for(unsigned i=0;i<sizeof(std_windows)/sizeof(*std_windows);i++){
        const StdWindow *r=std_windows+i;
        if(m!=r->motion||f<r->open||f>=r->close)continue;
#ifdef STD_ORBIT
        if(sv.paid&&b&&(r->tag==30||r->tag==32||r->tag==33)&&f<r->open+6)
            std_gu_emit(a,r->tag==32?10:9,b+12,u16(a,HEADING),8);
#endif
        if(r->tag==13)std_blade(a,b,tier,.5f,.94f,0,f);
        else std_blade(a,b,tier,r->tag>=30?1.27f:r->tag==21?.7f:1.f,1,r->tag,f);
        return;
    }
}
static void std_thread(void *a,unsigned ix,const float *start,const float *end,float bow,float f){
    for(unsigned v=0;v<13;v++){
        float t=v/12.f,q=t*(1-t)*4;
        float *p=sv.paths[ix][v];
        for(unsigned k=0;k<3;k++)p[k]=start[k]+(end[k]-start[k])*t;
        p[1]+=q*bow;
        p[0]+=q*4*world_sin((unsigned)(f*1800)+v*4500);
    }
    stock_body_emit(a,0x5924+ix,start,0);
}
#include "std_silk.h"
static void std_blossom(void *a,unsigned kind){
    if(sv.actor!=a||sv.area!=byte(a,AREA))return;
    for(unsigned k=0;k<3;k++)sv.bloom[k]=real(a,0x3040+k*4);
    sv.bloom_yaw=(short)u16(a,HEADING)*.0000958738f;
    sv.blossom=9;
    sv.petals|=1u<<(kind==W_SAKURA_FIRST_SHELL?2:3);
    log_event("std_blossom",kind,sv.area,world_hit,sv.tier);
}
static void std_light_event(unsigned bit,unsigned src,float f,unsigned joint){
    if(!(sv.silk_logged&(1u<<bit))){
        sv.silk_logged|=1u<<bit;
        log_event("std_silk",src,bit,(unsigned)(f*100),joint);
    }
}
static void std_cast_line(void *a,unsigned src,float frame,const float *h,float yaw){
    int sakura=src==W_SAKURA_DRAW;
    float age=frame-(sakura?14:10);
    if(age<0)return;
    if(!sv.wire_start){
        sv.wire_start=1;
        sv.heading=u16(a,HEADING);
        for(unsigned k=0;k<3;k++)sv.cast[k]=real(a,0x40+4*k);
    }
    float t=age/(sakura?12:10);
    if(t>1)t=1;
    float sn=world_sin(sv.heading),cs=world_sin(sv.heading+16384);
    float d=sakura?50+450*t:100+300*t,side=sakura?30*t:0;
    float end[]={sv.cast[0]+sn*d+cs*side,sv.cast[1]+(sakura?80+20*t:100+300*t),sv.cast[2]+cs*d-sn*side};
    std_light_event(0,src,frame,sakura?12:8);
    if(t>=1)std_light_event(1,src,frame,sakura?12:8);
    std_thread(a,0,h,end,7*(1-t),frame);
    // A narrow pulse travels down the taut main thread. The other end stays in world space.
    float head[3],tail[3];
    float q=((unsigned)(age*5)%80)*.0125f;
    for(unsigned k=0;k<3;k++){
        head[k]=h[k]+(end[k]-h[k])*(.24f+.76f*q);
        tail[k]=h[k]+(end[k]-h[k])*(.76f*q);
    }
    std_thread(a,1,tail,head,0,frame);
    std_show(a,73,end,yaw,0,age*.11f,.7f+.18f*world_sin((unsigned)(age*4300)));
    std_show(a,74,h,yaw,0,-age*.16f,.51f);
    if(!sakura){
        // Two fine filaments spiral along the launch line, leaving the wire cyan.
        float p[3];
        for(unsigned k=0;k<3;k++)p[k]=h[k]+(.24f+.76f*q)*(end[k]-h[k]);
        std_show(a,156+sv.tier,p,yaw,.2f,age*.18f,.32f+.09f*sv.tier);
        float start[3],finish[3];
        for(unsigned i=0;i<2;i++){
            unsigned angle=(unsigned)(age*1900)+32768*i;
            for(unsigned k=0;k<3;k++){
                start[k]=h[k]+.18f*(end[k]-h[k]);
                finish[k]=h[k]+.90f*(end[k]-h[k]);
            }
            float shift=world_sin(angle)*19;
            start[0]+=cs*shift;start[2]-=sn*shift;
            finish[0]-=cs*shift*.6f;finish[2]+=sn*shift*.6f;
            std_thread(a,i+2,start,finish,world_sin(angle+16384)*24,frame+i*5);
        }
    }
    if(sakura&&frame>=60)std_show(a,44,h,yaw+frame*.21f,0,0,.38f);
}
static void std_water(void *a,float f){
    if(f>=205)return;
    /* EPV 4020 uses the cast root. The retreat opens space between the
       moving hunter and this fixed web. Never chase the torso or camera. */
    if(!sv.wire_start){
        sv.wire_start=1;
        log_event("std_web",sv.heading,word(sv.anchor,0),word(sv.anchor,4),word(sv.anchor,8));
    }
    for(unsigned i=0;i<9;i++){
        const float *key=silk_schedule[i];
        float age=f-key[0],life=key[1],peak=key[3];
        if(age<0)continue;
        float opacity=age<peak?(age+1)/(peak+1):1;
        if(key[2]){
            float tail=life-key[2];
            if(f>=180)opacity=(180+tail-f)/tail;
        }else if(age>peak)opacity=(life-age)/(life-peak);
        if(opacity<=0)continue;
        unsigned id=opacity>=.82f?58+i:77+i+(opacity<.25f?0:opacity<.54f?9:18);
        std_light_event(i,W_SERENE_WAIT,f,0);
        std_show(a,id,sv.anchor,(short)sv.heading*.0000958738f,0,0,1);
    }
    if(f<26||f>=180)return;
    float sn=world_sin(sv.heading),cs=world_sin(sv.heading+16384);
    for(unsigned j=0;j<3;j++){
        unsigned time=(unsigned)(f-26)+j*15,rail=(time/43)&1;
        float t=(time%43)/42.f;
        const float (*curve)[3]=moon_rails[j][rail];
        if(t<=.07f||t>=.93f)continue;
        /* Follow all 13 samples along the web. No unrelated world-X sway
           and no jump across the endpoints when changing rails. */
        float span=3.f;
        if(t<.2f)span*= (t-.07f)/.13f;
        if(t>.8f)span*= (.93f-t)/.13f;
        float (*point)[3]=sv.paths[j];
        for(unsigned i=0;i<13;i++){
            float u=(j==1?1-t:t)*13+1.5f+span*(i/12.f-.5f);
            unsigned n=(unsigned)u;
            if(n>=16)n=15;
            float v[3];
            for(unsigned k=0;k<3;k++)v[k]=curve[n][k]+(u-n)*(curve[n+1][k]-curve[n][k]);
            point[i][0]=sv.anchor[0]+cs*v[0]+sn*v[2];
            point[i][1]=sv.anchor[1]+v[1];
            point[i][2]=sv.anchor[2]+cs*v[2]-sn*v[0];
        }
        stock_body_emit(a,0x5924+j,point[6],0);
    }
}
static void std_tempered(void *a,const float *root,const float *hand,float f,float yaw,unsigned tier,const float *b){
    int success=world.counter_success||world_counter_seen;
    if(f>=1&&f<58){
        unsigned ix=(unsigned)f-1;
        const float *v=silk_orbit[ix];
        float sn=world_sin(sv.heading),cs=world_sin(sv.heading+16384);
        if(sv.coil_frame!=f||!sv.coil_size){
            if(sv.coil_size<12)sv.coil_size++;
            for(unsigned j=sv.coil_size-1;j;j--)for(unsigned k=0;k<3;k++)sv.coil[j][k]=sv.coil[j-1][k];
            sv.coil_frame=f;
        }
        float *head=sv.coil[0];
        head[0]=root[0]+cs*v[0]+sn*v[2];
        head[1]=root[1]+v[1];
        head[2]=root[2]+cs*v[2]-sn*v[0];
        std_light_event(0,W_TEMPERED,f,0);
        float span=sv.coil_size-1;
        if(f>42)span*=(58-f)/16;
        for(unsigned j=0;j<13;j++){
            float t=span*j/12;
            unsigned first=(unsigned)t,second=first+1<sv.coil_size?first+1:first;
            for(unsigned k=0;k<3;k++)
                sv.paths[0][j][k]=sv.coil[first][k]+(t-first)*(sv.coil[second][k]-sv.coil[first][k]);
        }
        if(span>.2f)stock_body_emit(a,0x5924,head,0);
        std_show(a,73,head,yaw,0,f*.13f,.045f*span);
    }
    if(success&&f>=21&&f<37){
        if(!sv.charged){
            sv.charged=1;
            for(unsigned k=0;k<3;k++)sv.wrist[k]=hand[k];
        }
        std_light_event(1,W_TEMPERED,f,12);
#ifndef STD_AURA
        std_show(a,74,sv.wrist,yaw,0,.2f*f,(37-f)*.098f);
        if(f<33)std_show(a,44,sv.wrist,yaw+.17f*f,0,0,(33-f)*.044f);
#endif
        if(f<29)std_thread(a,1,sv.wrist,hand,13,f);
    }
    if(f>=32&&f<51)std_blade(a,b,tier,1.23f,1,40,f);
    float light=f-(success?45:36);
    if(light>=0&&light<7&&b){
        float tip[3];
        for(unsigned k=0;k<3;k++)tip[k]=b[12+k]+155*b[8+k];
        std_light_event(2,W_TEMPERED,f,12);
        std_thread(a,2,b+12,tip,0,f);
    }
}
static void std_harvest_cast(void *a,float f,const float *left,float yaw){
    if(f>=10&&f<86){
        /* A thin winding starts at the wrist. Let it fold into the first
           outgoing ripple instead of dropping three full rings at once. */
        float gather=f>71?(86-f)/15.f:1.f;
#ifdef STD_ORBIT
        /* The core brightens as the windings contract, then dissolves
           into the expanding ripple as the wrist opens. */
        if(f<38)stock_body_emit(a,0x6a00+(unsigned)((f-10)*.5f),left,0);
        if(f>=74)stock_body_emit(a,0x6a00+(unsigned)(f-74),left,0);
#else
        std_show(a,74,left,yaw,0,.12f*f,.31f+.0035f*f);
#endif
        for(unsigned j=0;j<2;j++){
            float age=f-(16+18*j);
            if(age<=0)continue;
            float u=age<18?age/18.f:1.f;
            float radius=(.72f+.004f*age)*u*u*(3-2*u)*gather;
            if(radius<.04f)continue;
            float phase=age*(j?-.067f:.086f);
            std_show(a,104+j,left,yaw+phase,.44f+j*.30f,phase*.44f,radius);
        }
    }
    if(f>=82&&f<107){
        std_light_event(0,W_HARVEST,f,0);
        if(f>=86&&!sv.moon.launched){
            for(unsigned k=0;k<3;k++)sv.moon.wrist[k]=left[k];
            sv.moon.launched=1;
            std_light_event(1,W_HARVEST,f,8);
        }
        // Four short circular ripples detach from the release, not four rays.
        for(unsigned j=0;j<4;j++){
            float age=f-(82+2*j);
            if(age<0||age>=19)continue;
            float t=age/19,progress=t*(2-t);
            const float *origin=f<86?left:sv.moon.wrist;
            float p[]={origin[0],origin[1]-.52f*age,origin[2]};
            unsigned base=age<7?107:age<13?176:180;
            std_show(a,base+j,p,yaw+.091f*age+j*1.59f,.055f*(j-1.f),0,
                     .07f+(3.48f-.19f*j)*progress);
        }
    }
}
static void std_helm_air(void *a,const float *b,const float *cog,unsigned src,float f,float yaw){
    unsigned tier=sv.silk_tier;
    if(!tier||tier>3)return;
    if(src==W_KICK_HELM_RISE&&f<76){
        if(f>=0&&f<58){
#ifdef STD_ORBIT
            /* Match the pre-spend blade colour. Collapse into the weapon
               just as the independent tip flash takes over. */
            std_helm_orbit(a,cog,b,tier,(unsigned)f,f>42?(f-42)/16.f:0.f);
#else
            float scale=f<8?.45f+f*.08f:f<39?1.09f:(58-f)*.057f;
            std_show(a,152+tier,cog+12,yaw+f*.122f,0,0,scale);
#endif
        }
        if(f>=42&&b){
            float p[3];
            for(unsigned k=0;k<3;k++)p[k]=b[12+k]+b[8+k]*168;
            float t=(f-42)/34;
            std_show(a,156+tier,p,yaw,.2f,t*1.55f,.15f+.59f*t*t);
            if(f>=53)std_blade(a,b,tier,.63f,1,18,f);
        }
        return;
    }
    // Use the same sweep for the automatic and manually directed descents.
    std_blade(a,b,tier,1.35f,1,38,f);
    if(!b)return;
    float p[3];
    for(unsigned k=0;k<3;k++)p[k]=b[12+k]+b[8+k]*152;
    std_show(a,160+tier,p,yaw+f*.05f,0,0,.91f+.091f*tier);
}
/* The old HUD ribbon had no scene depth. Use GU polylines for both
 * the closed contour and the travelling glints. Preflight four intervals
 * per update against the existing terrain. Never join over a gap. */
static void std_rim_point(unsigned i,float elapsed,float *p){
    const HarvestSpoke *s=harvest_spokes+(i&127);
    float settle=elapsed<200?(200-elapsed)/60.f:0;
    unsigned angle=i*512;
    p[0]=world_harvest.center[0]+2000*s->dx;
    float lift=0;
    if(sv.moon.scanned==128&&sv.moon.connected[(i-1)&127]&&sv.moon.connected[i&127]){
        float prev=harvest_spokes[(i-1)&127].height[20],next=harvest_spokes[(i+1)&127].height[20];
        lift=(prev+next-2*s->height[20])*.22f;
        lift=lift>10?10:lift< -10?-10:lift;
    }
    p[1]=s->height[20]+lift+88+42*settle*settle+
        13*world_sin(angle*3+(unsigned)(elapsed*417))+
        5*world_sin(angle*5-(unsigned)(elapsed*262));
    p[2]=world_harvest.center[2]+2000*s->dz;
}
static void std_rim_prepare(void *a){
    if(harvest_prepared!=128||sv.moon.scanned==128)return;
    for(unsigned j=0;j<4;j++){
        unsigned i=sv.moon.scanned++,next=(i+1)&127;
        const HarvestSpoke *s=harvest_spokes+i,*t=harvest_spokes+next;
        if(!s->prepared||!t->prepared||s->steps<20||t->steps<20||
           harvest_abs(s->height[20]-t->height[20])>110)continue;
        _Alignas(16) float p[4]={0},q[4]={0};
        std_rim_point(i,200,p);std_rim_point(next,200,q);
        float y;
        if(!harvest_floor(a,(p[0]+q[0])*.5f,(p[2]+q[2])*.5f,
                          (s->height[20]+t->height[20])*.5f,52,&y))continue;
        if(harvest_blocked(a,p,q)||harvest_blocked(a,q,p))continue;
        sv.moon.connected[i]=1;
    }
    if(sv.moon.scanned!=128)return;
    unsigned first=0;
    while(first<128&&sv.moon.connected[first])first++;
    unsigned total=0;
    for(unsigned k=0;k<128;){
        unsigned start=(first+1+k)&127,span=0;
        while(k+span<128&&span<16&&sv.moon.connected[(start+span)&127])span++;
        if(!span){k++;continue;}
        k+=span;total+=span;
        unsigned slot=sv.moon.slots;
        if(slot<12)sv.moon.slots++;
        else{
            slot=0;
            for(unsigned j=1;j<12;j++)if(sv.moon.span[j]<sv.moon.span[slot])slot=j;
            if(sv.moon.span[slot]>=span)continue;
        }
        sv.moon.start[slot]=start;sv.moon.span[slot]=span;
    }
    log_event("std_rim",sv.moon.serial,total,sv.moon.slots,128);
}
/* A single clock and ground sample for the contour and moving threads.
 * Cache only connected points actually requested during this emission. */
typedef struct { unsigned valid[4]; float point[128][3]; } StdRimFrame;
static inline const float *std_rim_cached(StdRimFrame *frame,unsigned sector,float elapsed){
    unsigned i=sector&127, bit=1u<<(i&31);
    if(!(frame->valid[i>>5]&bit)){
        std_rim_point(i,elapsed,frame->point[i]);
        frame->valid[i>>5]|=bit;
    }
    return frame->point[i];
}
static void std_rim_emit(void *a,float elapsed,unsigned warning){
    static StdRimFrame cache;
    for(unsigned k=0;k<4;k++)cache.valid[k]=0;
    for(unsigned j=0;j<sv.moon.slots;j++){
        unsigned begin=sv.moon.start[j],span=sv.moon.span[j];
        float (*line)[3]=sv.moon.lines[j];
        for(unsigned v=0;v<=16;v++){
            unsigned u=span*v,whole=u>>4,sector=begin+whole;
            const float *p=std_rim_cached(&cache,sector,elapsed);
            if(!(u&15)){
                for(unsigned k=0;k<3;k++)line[v][k]=p[k];
            }else{
                const float *q=std_rim_cached(&cache,sector+1,elapsed);
                for(unsigned k=0;k<3;k++)line[v][k]=p[k]+(q[k]-p[k])*(u&15)/16.f;
            }
        }
        stock_body_emit(a,0x5980+(warning?12:0)+j,line[8],0);
    }
    // Glints follow the exact same validated intervals as the contour.
    for(unsigned j=0;j<4;j++){
        float age=elapsed-140;
        float head=(age<48?age*2.133333f:102.4f+(age-48)*.26f)+j*32;
        unsigned phase=(unsigned)head;
        float mix=head-phase;
        unsigned v=0;
        for(;v<13;v++){
            unsigned sector=(phase-v)&127;
            if(!sv.moon.connected[sector])break;
            float *p=sv.paths[4+j][v];
            const float *from=std_rim_cached(&cache,sector,elapsed);
            const float *next=std_rim_cached(&cache,sector+1,elapsed);
            for(unsigned k=0;k<3;k++)p[k]=from[k]+(next[k]-from[k])*mix;
            // A light, drifting strand peels away and rejoins at the tips.
            p[1]+=world_sin(v*2730)*(14+10*world_sin(v*3900+(unsigned)(elapsed*420)+j*16384));
        }
        if(v==13)stock_body_emit(a,0x5900+(warning?123:40)+j,sv.paths[4+j][6],0);
    }
}

static void std_field(void *a,int casting,const float *cog){
    if(world_harvest.actor!=a||world_harvest.area!=sv.area||world_harvest.frames<=0)return;
    float elapsed=5400-world_harvest.frames;
    if(sv.moon.serial!=world_harvest.cast_serial){
        sv.moon=(__typeof__(sv.moon)){.serial=world_harvest.cast_serial};
    }
    std_rim_prepare(a);
    if(!casting&&elapsed<88)sv.moon.done=1;
    // The action can finish while an emitted field wave is still travelling.
    if(elapsed>=88&&elapsed<234&&!sv.moon.done&&cog){
        unsigned age=(unsigned)(elapsed-88);
        if(!sv.moon.edges){
            if(!casting)return;
            for(unsigned k=0;k<3;k++){
                sv.moon.cog[k]=cog[12+k];
                sv.moon.center[k]=world_harvest.center[k];
            }
            sv.moon.edges=1;
            log_event("std_moon",1,age,(unsigned)(elapsed*100),sv.moon.serial);
        }
        if(age<=6)for(unsigned k=0;k<3;k++)
            sv.moon.center[k]=world_harvest.center[k]+.8f*(cog[12+k]-sv.moon.cog[k]);
        for(unsigned i=0;i<4;i++){
            const float *key=moon_field[i][age];
            float point[]={sv.moon.center[0],sv.moon.center[1]+key[2],sv.moon.center[2]};
            unsigned id=111+i+(key[3]<.15f?0:key[3]<.36f?4:8);
            if(key[3]>.014f)std_show(a,id,point,key[1],0,0,key[0]);
        }
    }
    if(elapsed<140||harvest_prepared<HARVEST_SECTORS)return;
    float dx=real(a,0x40)-world_harvest.center[0],dz=real(a,0x48)-world_harvest.center[2];
    float r2=dx*dx+dz*dz;
    unsigned warning=r2>1450.f*1450.f;
    if(warning&&!sv.moon.warning)log_event("std_moon",2,(unsigned)elapsed,sv.moon.serial,0);
    sv.moon.warning=warning;
    if(!sv.moon.contact&&r2>=1750.f*1750.f&&r2<2100.f*2100.f&&world_harvest_inside(a)){
        sv.moon.contact=1;sv.moon.touched=elapsed;
        for(unsigned k=0;k<3;k++)sv.moon.touch[k]=real(a,0x40+4*k);
        log_event("std_moon",3,(unsigned)elapsed,sv.moon.serial,0);
    }
    if(sv.moon.contact){
        float age=elapsed-sv.moon.touched;
        if(age<41){
            if(sv.moon.contact==1&&age>=11){
                sv.moon.contact=2;log_event("std_moon",4,(unsigned)elapsed,sv.moon.serial,0);
            }
            float t=age>=11?age-11:age;
            float point[]={sv.moon.touch[0],sv.moon.touch[1]+55+t*3,sv.moon.touch[2]};
            std_show(a,127,point,0,0,t*.033f,t<8?1.12f:(30-t)*.037f);
        }
    }
    std_rim_emit(a,elapsed,warning);
}
static void std_special(void *a,const float *b,const float *cog,float f,unsigned tier,float yaw){
    unsigned src=world.source;
    if(world.move==W_SMALL){
        if(f>=9&&f<24)std_blade(a,b,tier,.84f,1,20,f);
        if(f>=29&&f<43)std_blade(a,b,tier,1.1f,1,29,f);
#ifndef STD_AURA
    }else if(world.move==W_SHEATHE&&f>=11&&f<20){
        std_blade(a,b,1,.55f,.32f,0,f);
#endif
    }else if(world.move==W_DRAW_DOUBLE){
        if(f>=26&&f<42)std_blade(a,b,tier,.6f,1,10,f);
        if(f>=46&&f<62)std_blade(a,b,tier,.9f,1,11,f);
    }else if(world.move==W_SACRED){
        if((src==W_SACRED_MANUAL&&f>=6&&f<22)||(src==W_SACRED_AUTO&&f>=4&&f<20))
            std_blade(a,b,tier,1.26f,1,35,f);
        if(src==W_SACRED_RELEASE&&!world.sacred_charge&&f>=6&&f<21)
            std_blade(a,b,tier,.88f,1,20,f);
    }else if(world.move==W_SCROLL_SWAP&&cog){
#ifndef STD_VEIL
        if((w_swap_is_start(src)||src==W_SWAP_UPPER_START||src==W_SWAP_SPIRIT_START)&&f>=9&&f<33)
            std_show(a,sv.page==2?46:47,cog+12,yaw+f*.26f,0,0,.7f+.018f*(f-9));
#endif
    }else if(world.move==W_SILK&&cog){
        int right=src==W_SAKURA_DRAW||src==W_TEMPERED;
        const float *hand=world_bone(a,right?12:8);
        const float *h=hand?hand+12:cog+12;
        if(src==W_SAKURA_CUT){
            if(f<20||(f>=28&&f<49))std_blade(a,b,tier,1.22f,1,f<20?36:37,f);
#ifdef STD_ORBIT
            if(f>=2&&f<15)std_gu_emit(a,11,cog+12,u16(a,HEADING),64);
            if(f>=30&&f<44)std_gu_emit(a,12,cog+12,u16(a,HEADING),128);
#else
            if(f<18)std_show(a,45,cog+12,yaw+f*.17f,0,0,.68f);
#endif
        }else if(src==W_KICK_DRAW||src==W_SAKURA_DRAW)
            std_cast_line(a,src,f,h,yaw);
        else if(src==W_KICK_MISS&&f>=6&&f<21)std_blade(a,b,tier,.7f,1,17,f);
        else if((src==W_KICK_HIT&&f>=66)||src==W_KICK_DROP)std_blade(a,b,tier,.9f,1,19,f);
        else if(src==W_KICK_HELM_RISE||src==W_KICK_HELM_CUT||src==W_KICK_HELM_FALL)
            std_helm_air(a,b,cog,src,f,yaw);
        else if(src==W_SERENE_WAIT)std_water(a,f);
        else if(src==W_SERENE_STRIKE&&f>=2&&f<32){
            if(f>=18&&f<24){
                float root[]={real(a,0x40),real(a,0x44),real(a,0x48)};
                std_light_event(0,src,f,0);
#ifdef STD_ORBIT
                std_gu_emit(a,14,cog+12,u16(a,HEADING),64);
#endif
                std_show(a,67+(unsigned)(f-18),root,yaw,0,0,1);
            }
            std_blade(a,b,tier,1.48f,1,39,f);
        }else if(src==W_TEMPERED)std_tempered(a,cog+12,h,f,yaw,tier,b);
        else if(src==W_HARVEST)std_harvest_cast(a,f,h,yaw);
    }
}
