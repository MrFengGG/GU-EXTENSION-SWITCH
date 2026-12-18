#include "aura_keys.h"
static void aura_emit(void *a,const unsigned short *keys,unsigned n,const float *p){
    for(unsigned i=0;i<n;i++)if(keys[i])stock_body_emit(a,keys[i],p,0);
}
#ifdef STD_AZURE
#include "std_azure.inc"
#endif
#ifdef STD_ORBIT
/* Orbit in world space so the far arc passes behind the armour.
 * The charge clock survives stance changes, including the stepping clips. */
static void std_orbit(void *a,const float *cog,const float *blade,unsigned level,unsigned age,
                      const unsigned short (*keys)[1],float squeeze){
    if(sv.orbit.air ? !sv.wire_start : !age && level==1){
        sv.orbit.phase=u16(a,HEADING);
        sv.orbit.wisp=sv.orbit.phase+17800;
        sv.orbit.clock=0;
        sv.orbit.last=age;
        if(sv.orbit.air){
            sv.wire_start=1;
            log_event("std_air_orbit",level,age,world.source,0);
        }
    }
    unsigned dt=age>sv.orbit.last?age-sv.orbit.last:0;
    unsigned step=level==1?662:level==2?938:1224;
    sv.orbit.phase+=step*dt;
    sv.orbit.wisp+=(step+246)*dt;
    sv.orbit.clock+=dt;
    sv.orbit.last=age;
    float center[3];
    for(unsigned k=0;k<3;k++){
        float target=blade?blade[12+k]+15*blade[8+k]:cog[12+k];
        center[k]=cog[12+k]+squeeze*(target-cog[12+k]);
    }
    float scale=1.f-.88f*squeeze;
    if(sv.orbit.air && age<9)scale*=.46f+.06f*age;
    for(unsigned j=0;j<3;j++){
        if(j==1&&level!=3)continue;
        float (*line)[3]=sv.orbit.line[j];
        unsigned head=j==2?sv.orbit.wisp:j==1?32768-sv.orbit.phase:sv.orbit.phase;
        int spacing=j==2?-638:j==1?1030:-(1090+(int)level*105);
        float lift=j==2?39.f:j==1?29.f:-10.f;
        for(unsigned i=0;i<33;i++){
            unsigned angle=head+spacing*(int)i;
            float sn=world_sin(angle),cs=world_sin(angle+16384);
            float radius=(j==2?102.f:j==1?83.f:95.f)+level*5.f-.65f*i;
            float ripple=world_sin(3*angle+sv.orbit.clock*465);
            line[i][0]=center[0]+scale*radius*sn;
            line[i][1]=center[1]+scale*(lift+(j==1?-29.f:26.f)*sn+cs*13.f+19.f-i*1.24f+6*ripple);
            line[i][2]=center[2]+scale*radius*cs;
        }
        stock_body_emit(a,j==2?0x6804+level:j==1?0x6804:0x6800+level,line[16],0);
    }
    if(squeeze>0)return;
    /* Two different cycles share the same twenty masks. The airborne
     * version uses only the original outer flame and curves. */
    unsigned clock=sv.orbit.clock;
    float mist[]={cog[12],cog[13]+19,cog[14]};
    stock_body_emit(a,keys[32+(clock/2)%20][0],mist,0);
    if(sv.orbit.air)return;
    unsigned rise=(clock/4)%10;
    if(rise>5)rise=10-rise;
    float sn=world_sin(sv.orbit.wisp),cs=world_sin(sv.orbit.wisp+16384);
    float core[]={cog[12]+5*sn,cog[13]+3+4*cs,cog[14]+5*cs};
    float glint[]={mist[0]-8*sn,mist[1]+6*sn,mist[2]-8*cs};
    stock_body_emit(a,keys[11-rise][0],glint,0);
    stock_body_emit(a,keys[12+(clock/3)%20][0],core,0);
    if(blade){
        float p[3];
        for(unsigned k=0;k<3;k++)p[k]=blade[12+k]+15*blade[8+k];
        stock_body_emit(a,keys[rise][0],p,0);
    }
}
/* Both Helm Breakers use the same airborne rings and outer flame. */
static void std_helm_orbit(void *a,const float *cog,const float *b,unsigned tier,unsigned age,float squeeze){
    if(!cog||!tier||tier>3)return;
    sv.orbit.air=1;
    const unsigned short (*keys)[1]=tier==1?aura_hold1:tier==2?aura_hold2:aura_hold3;
    std_orbit(a,cog,b,tier,age,keys,squeeze);
}
#endif
static void aura_update(void *a,const float *b,const float *cog,float f,int active){
#ifdef STD_AZURE
    azure_update(a,b,cog,f,active);
#else
    if(sv.aura.tail){
        if(!active||!cog||(world.move!=W_BIG&&world.move!=W_SMALL&&world.move!=W_SHEATHE))sv.aura.tail=0;
        else if(world.move!=W_SHEATHE){
            unsigned t=(unsigned)((world_elapsed-sv.aura.fade_start)*60.f+.005f);
            if(t>=22)sv.aura.tail=0;
            else if(t>=sv.aura.tail){
                aura_emit(a,aura_fade[t],1,sv.aura.anchor);
                sv.aura.tail=t+1;
            }
        }
    }
#endif
    if(!active||!cog){sv.aura.hold=0;return;}
    unsigned src=world.source;
    int charging=world.move==W_SACRED&&(src==W_SACRED_CHARGE||
        src==W_SACRED_CHARGE_LOOP||w_sacred_is_step(src));
    unsigned level=charging?world.sacred_charge:0;
#ifdef STD_ORBIT
    if(world.move==W_SACRED && src==W_SACRED_RELEASE && f>=0 && f<6 && sv.aura.hold){
        unsigned tick=(unsigned)f;
        if(sv.aura.tail<=tick){
            sv.aura.tail=tick+1;
            std_orbit(a,cog,b,sv.aura.hold,sv.orbit.last+1,0,(tick+1)/6.f);
        }
        return;
    }
    sv.aura.tail=0;
#endif
    if(level!=sv.aura.hold){
        sv.aura.hold=level;sv.aura.born=world_elapsed;sv.aura.next=0;
    }
    if(level&&level<=3){
        float time=(world_elapsed-sv.aura.born)*60.f;
        if(time<0)return;
        unsigned age=(unsigned)(time+.005f);
        if(age<sv.aura.next)return;
#ifdef STD_ORBIT
        /* Keep the loop on the moving torso. Only rank changes get a short accent. */
        if(w_sacred_is_step(src))sv.orbit.pulse=0;
        else if(!sv.aura.next){
            float p[3];
            for(unsigned k=0;k<3;k++)p[k]=cog[12+k]+(b?.27f*(b[12+k]-cog[12+k]):0);
            p[1]-=17;
            sv.orbit.pulse=1;
            std_gu_emit(a,level,p,u16(a,HEADING),0);
        }
#endif
        sv.aura.next=age+1;
        const unsigned short (*keys)[1]=level==1?aura_hold1:level==2?aura_hold2:aura_hold3;
#ifdef STD_ORBIT
        std_orbit(a,cog,b,level,age,keys,0.f);
        unsigned tick=12+(sv.orbit.clock/3)%20;
#else
        unsigned tick=age%30;
        aura_emit(a,keys[tick],1,cog+12);
        if(age>=30&&tick<22)aura_emit(a,keys[tick+30],1,cog+12);
#endif
        if(age<=60&&age%30==0)log_event("std_hold",level,age,keys[tick][0],src);
        return;
    }
#ifndef STD_AZURE
    if(world.move==W_SHEATHE&&b){
        int fast=world.slot==WORLD_IAI_SHEATHE_FAST_SLOT;
        if(f>=(fast?11:45)&&!(sv.aura.events&1)){
            sv.aura.events|=1;
            float p[3];
            for(unsigned j=0;j<3;j++)p[j]=b[12+j]+35*b[8+j];
            if(f<(fast?14:48))aura_emit(a,aura_start[0],1,p);
        }
        if(f<(fast?36:73))return;
        float p[3];
        for(unsigned j=0;j<3;j++)p[j]=b[12+j]+15*b[8+j];
        if(!(sv.aura.events&2)){
            sv.aura.events|=2;sv.aura.fade_start=sv.aura.born=world_elapsed;sv.aura.next=0;
            for(unsigned j=0;j<3;j++)sv.aura.anchor[j]=p[j];
            log_event("std_sheath",world.slot,(unsigned)f,fast,0);
        }
        unsigned t=(unsigned)((world_elapsed-sv.aura.born)*60.f+.005f);
        if(t>=22||t<sv.aura.next)return;
        sv.aura.tail=sv.aura.next=t+1;
        if(t<18)aura_emit(a,aura_blade[t],5,p);
        aura_emit(a,aura_fade[t],1,sv.aura.anchor);
    }else
#endif
    if(world.move==W_SILK&&src==W_TEMPERED){
        if(f>=21&&f<37&&sv.charged){
            unsigned t=(unsigned)(f-21);
            if(t>=sv.aura.next){
                sv.aura.next=t+1;
                aura_emit(a,aura_guard[t],3,sv.wrist);
                if(!t)log_event("std_guard_light",src,t,sv.charged,0);
            }
        }
#ifdef STD_ORBIT
        /* Keep the confirmation flash and the travelling bug separate. */
        if(f>=1&&f<31){
            unsigned age=(unsigned)f-1;
            float p[3]={cog[12],cog[13]+16,cog[14]};
            const float *hand=world_bone(a,12);
            if(hand)for(unsigned k=0;k<3;k++)p[k]+=.24f*(hand[12+k]-p[k]);
            stock_body_emit(a,0x6808+age*20/30,p,0);
            if(!sv.aura_started){
                sv.aura_started=1;
                log_event("std_tempered",world.source,age,sv.tier,0);
            }
        }
#else
        if(f>=1&&f<9&&!sv.aura_started){
            sv.aura_started=1;sb_begin(a,300);
        }
#endif
    }else if(world.move==W_FORESIGHT&&world.foresight_gauge&&f>=8&&f<46){
        unsigned t=(unsigned)f;
        if(t>=sv.aura.next){
            sv.aura.next=t+1;
            aura_emit(a,aura_mist[t],1,cog+12);
        }
    }
}
