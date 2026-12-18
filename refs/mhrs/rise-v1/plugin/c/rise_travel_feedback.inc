/* Bank 4 HunterWire feedback. The six EFLs and their GU dependencies come
 * from the Charge Blade generator. Private EFL names keep draw ownership
 * separate when both weapons are installed. */
#if ML_WORLD_PRESENTATION
#include "rise_travel_audio.h"
static void *travel_manager,*travel_handle,*travel_sound,*travel_efl[6];
static const char *const travel_efl_names[]={
    "effect/rise_ls/wirebug","effect/rise_ls/wirebug_hang",
    "effect/rise_ls/wirebug_glow","effect/rise_ls/wirebug_hang_glow",
    "effect/rise_ls/silk_line","effect/rise_ls/silk_line_hang"
};
static struct {
    void *a,*manager;
    unsigned area,mode,joint,serial,drawn;
    float age,start[3],end[3],point[3];
    void *proof[3],*child[3];
} travel_fx;
static unsigned travel_serial;
static float travel_sound_from;
static unsigned travel_failed,travel_draw_disabled;

static void travel_load(void)
{
    if(travel_draw_disabled&&!RISE_LS_COMMON_AUDIO)return;
    void *manager=*(void **)(main_base+0x18509e8);
    if(travel_failed || (travel_manager==manager &&
       std_slot_owned(manager,travel_handle,std_wire_pel,std_wire_index)))return;
    travel_handle=travel_manager=std_wire_pel=0;
    if(!manager||*(void **)(main_base+0x188a0d4)!=manager||word(manager,0)!=main_base+0x1731534)return;
    void **objects=std_core_part(STD_WIRE);
    if(!objects)return;
    unsigned count=14;
    void *pel=0;
    if(!objects)return;
    for(unsigned i=0;i<count;++i){
        void *obj=objects[i];if(!obj)return;
        unsigned child=byte(obj,0x50);
        if(child&0x50){travel_failed=1;return;}
        if(!(child&1))return;
        const char *path=(const char *)obj+8;
        for(unsigned j=0;j<6;++j)if(world_resource_path(path,travel_efl_names[j]))travel_efl[j]=obj;
        if(word(obj,0)==main_base+0x175261c&&world_resource_path(path,"effect/pel/pl/rise_ls_wire"))pel=obj;
        if(RISE_LS_COMMON_AUDIO&&word(obj,0)==main_base+0x1794210&&
           world_resource_path(path,"sound/se/forge/rise_wire/snd_wire"))travel_sound=obj;
    }
    if(travel_draw_disabled){
        if(travel_sound)travel_failed=1; /* Stop polling once audio is available. */
        return;
    }
    if(!pel||(RISE_LS_COMMON_AUDIO&&!travel_sound))return;
    for(unsigned j=0;j<6;++j)if(!travel_efl[j])return;
    travel_handle=std_acquire_pel(manager,pel,&std_wire_index);
    if(!travel_handle){travel_failed=1;return;}
    std_wire_pel=pel;
    travel_manager=manager;
    log_event("rise_travel_bank",0,count,travel_sound?word(travel_sound,0x68):0,0);
}
static unsigned travel_resource_index(unsigned i){return 2*i+(travel_fx.mode==3);}
static void *travel_child(unsigned i)
{
    unsigned index=travel_resource_index(i);
    void *child=travel_fx.child[i],*proof=travel_fx.proof[i];
    if(!child&&proof&&word(proof,0)==main_base+0x1731578&&word(proof,0x1b4)==0x4200+index)
        child=(void *)(uptr)word(proof,0x150);
    if(!child||word(child,0)!=main_base+0x17317dc||word(child,0xf4)!=(uptr)travel_efl[index])return 0;
    travel_fx.child[i]=child;travel_fx.proof[i]=0;
    return child;
}
static void travel_fx_clear(void *a)
{
    if(!travel_fx.mode)return;
    if(a==travel_fx.a&&byte(a,AREA)==travel_fx.area&&travel_fx.manager==*(void **)(main_base+0x18509e8)){
        for(unsigned i=0;i<3;++i){
            void *child=travel_child(i);
            if(child && word(*(void **)child,0x70)==main_base+0x9bd2d4)
                ((void (*)(void *))(main_base+0x9bd2d4))(child);
        }
    }
    travel_fx=(typeof(travel_fx)){0};
}
static void travel_spawn(unsigned i,const float *point)
{
    unsigned char request[0x110] __attribute__((aligned(16)));
    void *a=travel_fx.a;
    ((void (*)(void *))(main_base+0x40b10))(request);
    put(request,8,2);put(request,20,word(request,20)|1);
    for(unsigned k=0;k<3;++k)set_real(request,32+4*k,point[k]);
    put(request,44,0);
    unsigned uid=0x4200+travel_resource_index(i);
    uptr *vt=*(uptr **)a;
    travel_fx.proof[i]=((void *(*)(void *,void *,u32,u32,void *,uptr))vt[0x138/4])
        (a,travel_handle,2,uid,request,word(a,0x3310));
    ((void (*)(void *))(main_base+0x40b50))(request);
}
static void travel_draw(unsigned i,void *g,u32 b,u32 c,u32 d)
{
    static const unsigned renderer[]={0xa956d8,0xa7b580,0xab1bec};
    void (*draw)(void *,u32,u32,u32)=(void *)(main_base+renderer[i]);
    if(!std_core_active){draw(g,b,c,d);return;}
    void *effect=(void *)(uptr)word(g,8);
    void *resource=effect?(void *)(uptr)word(effect,0xf4):0;
    if(resource && std_draw(i,g,effect,resource))return;
    if(!resource || (resource!=travel_efl[2*i] && resource!=travel_efl[2*i+1])){
        draw(g,b,c,d);return;
    }
    if(!travel_fx.mode||travel_fx.manager!=*(void **)(main_base+0x18509e8)||
       effect!=travel_child(i))return;
    void *p=(void *)(uptr)word(g,0xb0);if(!p)return;
    float *point=travel_fx.point;
    if(i==2){
        unsigned off=u16(g,0xd4);
        if(byte(p,125)!=2||off<0x80||off>0x300)return;
        const float *m=world_bone(travel_fx.a,travel_fx.joint);
        if(!m)return;
        for(unsigned s=0;s<2;++s)for(unsigned k=0;k<3;++k){
            float origin=real(p,0x20+16*s+4*k);
            set_real(p,off+32*s+4*k,m[12+k]-origin);
            set_real(p,off+32*s+16+4*k,point[k]-origin);
        }
    }else{
        float yaw=(short)u16(travel_fx.a,HEADING)*(3.14159265f/32768.f);
        float roll=.18f*world_sin((unsigned)(travel_fx.age*5900.f));
        for(unsigned s=0;s<2;++s){
            for(unsigned k=0;k<3;++k){
                set_real(p,0x20+16*s+4*k,point[k]);
                if(i==0){
                    set_real(p,0x80+16*s+4*k,0);
                    set_real(p,0xd0+16*s+4*k,2.f);
                }
            }
            if(i==0){
                set_real(p,0x40+4*s,1.f);
                set_real(p,0x60+16*s,0);set_real(p,0x64+16*s,yaw);set_real(p,0x68+16*s,roll);
            }
        }
    }
    if(!(travel_fx.drawn&(1u<<i))){
        travel_fx.drawn|=1u<<i;
        log_event("rise_travel_draw",(uptr)travel_fx.a,travel_fx.mode,0x4200+travel_resource_index(i),(unsigned)travel_fx.age);
    }
    draw(g,b,c,d);
}
static void travel_model_draw(void *g,u32 b,u32 c,u32 d){travel_draw(0,g,b,c,d);}
static void travel_glow_draw(void *g,u32 b,u32 c,u32 d){travel_draw(1,g,b,c,d);}
static void travel_line_draw(void *g,u32 b,u32 c,u32 d){travel_draw(2,g,b,c,d);}
static unsigned travel_fx_install(void)
{
    /* Virtual draw slots are independent from the CB renderer's inline hooks.
     * Its renderer sees our private resource names and forwards the draw. */
    static const unsigned slot[]={0x1790850,0x17901d0,0x1790cd8};
    static const unsigned original[]={0xa956d8,0xa7b580,0xab1bec};
    static const uptr replacement[]={(uptr)travel_model_draw,(uptr)travel_glow_draw,(uptr)travel_line_draw};
    /* A foreign renderer owns a slot. Leave all three intact and keep audio. */
    for(unsigned i=0;i<3;++i){
        uptr current=*(volatile uptr *)(main_base+slot[i]);
        if(current!=main_base+original[i]){
            travel_draw_disabled=1;
            log_event("standard_wire_draw_skipped",slot[i],current,main_base+original[i],0);
            return 1;
        }
    }
    for(unsigned i=0;i<3;++i){
        uptr *dst=(uptr *)(main_base+slot[i]);
        if(*dst!=main_base+original[i])return 0;
        PublicPatch *p=patches+patch_count++;
        *p=forge_patch_create(dst,replacement+i,4,0);
        if(p->address)forge_patch_enable(p);
        if(!p->enabled||*dst!=replacement[i])return 0;
    }
    return 1;
}
static void travel_audio_tick(void *a,float frame)
{
    float from=travel_sound_from;
    travel_sound_from=frame;
#if defined(RISE_SE_DASH_CAST) && ML_WORLD_STYLE_ENHANCED
    static void *owner;
    static unsigned serial, played;
    if(owner!=a||serial!=travel_serial){
        owner=a;serial=travel_serial;played=0;
    }
    if(frame<from)return;
    /* Wirefall uses slot 72's F6/F28 cues. Keep its distinct F12 rumble. */
    unsigned recovering=travel.kind==TRAVEL_RECOVER;
    if(recovering&&travel.phase==TRAVEL_CAST&&from<12.f&&frame>=12.f)
        rise_pad_play(a,14,PAD_SWING);
    for(unsigned i=0;i<sizeof(rise_travel_cues)/sizeof(*rise_travel_cues);++i){
        const typeof(rise_travel_cues[0]) *cue=rise_travel_cues+i;
        if(cue->voice){
            if(cue->slot==travel.slot&&cue->frame>from&&cue->frame<=frame&&!(played&4u)){
                played|=4u;
                rise_hunter_voice(a,cue->request);
            }
            continue;
        }
        if(cue->slot!=travel.slot||cue->request>1||
           cue->frame<=from||cue->frame>frame||(played&(1u<<cue->request)))continue;
        unsigned request=cue->request?RISE_SE_DASH_PULL:RISE_SE_DASH_CAST;
        if(!recovering&&!cue->request)rise_pad_play(a,14,PAD_SWING);
        if(rise_extra_play_at_actor(a,request)){
            played|=1u<<cue->request;
            log_event("rise_travel_audio",(uptr)a,travel.slot,request,(unsigned)frame);
        }
    }
#else
    void *sm=*(void **)(main_base+0x1896f5c);
    if(!sm || frame<from)return;
    unsigned channel=byte(a,0x111a)?13:12;
    for(unsigned i=0;i<sizeof(rise_travel_cues)/sizeof(*rise_travel_cues);++i){
        const typeof(rise_travel_cues[0]) *cue=rise_travel_cues+i;
        if(cue->slot!=travel.slot||cue->frame<=from||cue->frame>frame)continue;
        if(cue->voice){
            void *voice=(void *)(uptr)word(a,0x1290);
            if(!voice||word(voice,0)!=main_base+0x1794210||(byte(voice,0x50)&0x51)!=1)continue;
            ((void (*)(void *,u32,void *,u32,void *,void *,int))(main_base+0x4eea18))
                (sm,channel,voice,cue->request,a,a,-1);
        }else{
            if(!travel_sound)continue;
            float pos[4]={real(a,0x40),real(a,0x44)+80.f,real(a,0x48),0};
            ((void (*)(void *,u32,void *,u32,void *,float *,void *))(main_base+0x4ee980))
                (sm,channel,travel_sound,cue->request,a,pos,a);
        }
        log_event("rise_travel_audio",(uptr)a,travel.slot,(cue->voice<<16)|cue->request,(unsigned)frame);
    }
#endif
}
static void travel_feedback_tick(void *a,float frame,float step)
{
#if defined(RISE_SE_DASH_CAST) && ML_WORLD_STYLE_ENHANCED
    travel_audio_tick(a,frame);
#else
    if(RISE_LS_COMMON_AUDIO)travel_audio_tick(a,frame);
    else travel_sound_from=frame;
#endif
    if(travel_draw_disabled)return;
    unsigned mode=0;float age=0;
    if(travel.phase==TRAVEL_HANG){mode=3;age=travel.age;}
    else if(travel.kind==TRAVEL_RECOVER){
        if(travel.phase==TRAVEL_CAST&&frame>=12.f){mode=2;age=frame-12.f;}
        else if(travel_fx.mode==2&&travel.slot==TRAVEL_FALL_FLIGHT&&frame<(travel.air?16.f:30.f)){
            mode=2;age=travel_fx.age+step;
        }
    }else if(travel.phase==TRAVEL_CAST){
        static const unsigned start[2][3]={{7,10,10},{5,10,10}};
        unsigned begin=travel.wait&&travel.kind!=TRAVEL_AIM?(travel.kind==TRAVEL_HIGH?13:10):start[travel.air][travel.kind];
        if(frame>=begin){mode=1;age=frame-begin;}
    }else if(travel.phase==TRAVEL_PULL&&travel_fx.mode==1){mode=1;age=travel_fx.age+step;}
    if(travel_fx.a!=a||travel_fx.mode!=mode||travel_fx.serial!=travel_serial||
       travel_fx.manager!=travel_manager)travel_fx_clear(a);
    if(!mode||!travel_handle||travel_manager!=*(void **)(main_base+0x18509e8))return;
    if(!travel_fx.a){
        travel_fx.a=a;travel_fx.manager=travel_manager;travel_fx.area=byte(a,AREA);
        travel_fx.mode=mode;travel_fx.joint=mode==1?8:12;travel_fx.serial=travel_serial;
        const float *m=world_bone(a,travel_fx.joint);
        unsigned h=u16(a,HEADING);
        for(unsigned k=0;k<3;++k){
            travel_fx.start[k]=m?m[12+k]:real(a,0x40+4*k);
            travel_fx.end[k]=travel.anchor[k];
        }
        if(mode>1){
            float forward=mode==2?600:0;
            travel_fx.end[0]=real(a,0x40)+forward*world_sin(h);
            travel_fx.end[1]=real(a,0x44)+(mode==2?250.f:217.245f);
            travel_fx.end[2]=real(a,0x48)+forward*world_sin(h+16384);
        }
    }
    float t=mode==3||age>=10?1:age*.1f;
    travel_fx.age=age;
    for(unsigned i=0;i<3;++i)travel_fx.point[i]=travel_fx.start[i]+t*(travel_fx.end[i]-travel_fx.start[i]);
    for(unsigned i=0;i<3;++i)
        if(!travel_fx.proof[i]&&!travel_fx.child[i]&&(i!=1||t==1))travel_spawn(i,i==2?travel_fx.start:travel_fx.point);
}
#else
static void travel_load(void){}
static void travel_fx_clear(void *a){(void)a;}
static void travel_feedback_tick(void *a,float f,float s){(void)a;(void)f;(void)s;}
static unsigned travel_serial;
static float travel_sound_from;
#endif

