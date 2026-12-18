#define IAI_STOCK_BODY 1
#define IAI_STOCK_SACRED 1
/* Three EPV 500 layers, rendered by GU's native type-5 particles. */
static void *iai_arc, *iai_handle, *iai_manager;
static unsigned iai_failed, iai_serial, iai_emitted;

typedef struct {
    float point[3];
    unsigned heading;
} IaiPose;

typedef struct {
    unsigned start, life, first_uid, first_model;
    const char *path;
} IaiLayer;

static const IaiLayer iai_layers[]={
    {50,60,0x3d00,0, "effect/rise_ls/f50_e00"},
    {64,12,0x3d40,60,"effect/rise_ls/f64_e00"},
    {69,20,0x3d60,72,"effect/rise_ls/f69_e00"}
};

typedef struct {
    void *resource;
    IaiPose pose;
    unsigned serial, first_uid, first_draw;
} IaiModel;
static IaiModel iai_models[4*92];

typedef struct {
    void *owner;
    unsigned area, serial, tier, frozen, next_age[3];
    float last_frame, last_time;
    IaiPose pose;
} IaiCast;

/* A new counter can start during an older cast's detached tail. */
static IaiCast iai_casts[2];

static void iai_bind_model(void *resource)
{
    const char *name=(const char *)resource+8;
    if(name[13]=='r' && name[14]>='1' && name[14]<='3'){
         unsigned rank=name[14]-'0';
         for(unsigned i=0;i<3;i++){
             char path[]="effect/lsstd/r1f50_00_p";
             path[14]=name[14];path[16]=iai_layers[i].path[16];path[17]=iai_layers[i].path[17];
             if(name[19]<'0'||name[19]>'5'||name[20]<'0'||name[20]>'9')break;
             path[19]=name[19];path[20]=name[20];
             unsigned age=10*(name[19]-'0')+name[20]-'0';
             if(age<iai_layers[i].life && world_resource_path(name,path)){
                 iai_models[rank*92+iai_layers[i].first_model+age].resource=resource;
                 return;
             }
         }
     }
     unsigned end=sizeof("effect/rise_ls/f50_e")-1;
    if (name[end]<'0' || name[end]>'5' || name[end+1]<'0' || name[end+1]>'9') return;
    unsigned age=10*(name[end]-'0')+name[end+1]-'0';
    for (unsigned i=0;i<3;++i) {
        const IaiLayer *layer=iai_layers+i;
        if (age>=layer->life) continue;
        char path[sizeof("effect/rise_ls/f50_e00")];
        for (unsigned j=0;j<sizeof(path);++j) path[j]=layer->path[j];
        path[end]=name[end]; path[end+1]=name[end+1];
        if (world_resource_path(name,path)) {
            iai_models[layer->first_model+age].resource=resource;
            return;
        }
    }
}

static void iai_prepare_model(void *generator,void *resource)
{
    if (!resource) return;
    for (unsigned index=0;index<sizeof(iai_models)/sizeof(iai_models[0]);++index) {
        IaiModel *model=iai_models+index;
        if (model->resource!=resource) continue;
        void *p=(void *)(uptr)word(generator,0xb0);
        if (!p || !model->serial) return;
        float yaw=(short)model->pose.heading*(6.283185307f/65536.f);
        for (unsigned i=0;i<2;++i) {
            unsigned n=i*16;
            for (unsigned k=0;k<3;++k) {
                set_real(p,0x20+n+4*k,model->pose.point[k]);
                set_real(p,0x80+n+4*k,0);
                set_real(p,0xd0+n+4*k,1);
            }
            set_real(p,0x40+4*i,1);
            set_real(p,0x60+n,0);
            set_real(p,0x64+n,yaw);
            set_real(p,0x68+n,0);
        }
        if (model->first_draw) {
            model->first_draw=0;
            log_event("iai_draw_xyz",model->first_uid,word(p,0x20),word(p,0x24),word(p,0x28));
            log_event("iai_draw_pose",model->first_uid,model->serial,word(&yaw,0),word(p,0x64));
        }
        return;
    }
}

static void std_begin(void *actor)
{
    (void)actor;
    std_iai_anchor.live=0;
    ++iai_serial;
    iai_emitted=0;
}

static uptr stock_body_emit(void *actor,unsigned uid,const float *point,unsigned heading)
{
    unsigned char request[0x110] __attribute__((aligned(16)));
    ((void (*)(void *))(main_base+0x40b10))(request);
    put(request,8,2);
    put(request,20,word(request,20)|3);
    for (unsigned k=0;k<3;++k) set_real(request,32+4*k,point[k]);
    put(request,44,0);
    set_real(request,48,0);
    set_real(request,52,heading*(360.f/65536.f));
    set_real(request,56,uid==0x700a?-90.f:0.f);
    uptr *vt=*(uptr **)actor;
    uptr effect=((uptr (*)(void *,void *,u32,u32,void *,uptr))vt[0x138/4])
        (actor,iai_handle,2,uid,request,word(actor,0x3310));
    ((void (*)(void *))(main_base+0x40b50))(request);
    return effect;
}

#ifdef IAI_STOCK_BODY
#include "body_iai.inc"
#endif
#ifdef IAI_STOCK_SACRED
#include "body_sacred.inc"
#endif

#include "std_quest_bank.inc"
static uptr iai_emit(void *actor,unsigned uid,const IaiPose *pose,float frame,unsigned serial,unsigned first)
{
    uptr effect=stock_body_emit(actor,uid,pose->point,pose->heading);
    if(first)log_event("rise_iai_arc",uid,(unsigned)(frame*1000),effect,serial);
    return effect;
}

static int iai_sample(void *actor,unsigned joint,IaiPose *pose)
{
    const float *bone=world_bone(actor,joint);
    if (!bone) return 0;
    for (unsigned i=0;i<3;++i) pose->point[i]=bone[12+i];
    pose->heading=u16(actor,HEADING);
    return 1;
}

static void iai_step_cast(IaiCast *cast,void *actor,unsigned area,int big,float motion)
{
    if (!cast->owner) return;
    if (cast->owner!=actor || cast->area!=area || (short)u16(actor,HP)<=0) {
        cast->owner=0;
        return;
    }
    float frame;
    if (big && cast->serial==iai_serial) {
        frame=motion;
        if (!cast->frozen) {
            if (!iai_sample(actor,0,&cast->pose)) return;
            std_iai_center(actor,cast->pose.point);
            if (frame>=57) {
                cast->frozen=1;
                log_event("iai_freeze_xyz",cast->serial,word(cast->pose.point,0),word(cast->pose.point,4),word(cast->pose.point,8));
                log_event("iai_freeze_pose",cast->serial,(unsigned)(frame*1000),cast->pose.heading,area);
            }
        }
        cast->last_time=world_elapsed;
        cast->last_frame=frame;
    } else {
        if (!cast->frozen) { cast->owner=0; return; }
        frame=cast->last_frame+60.f*(world_elapsed-cast->last_time);
    }
    if (frame>=110.f) { cast->owner=0; return; }
    for (unsigned i=0;i<3;++i) {
        const IaiLayer *layer=iai_layers+i;
        if (frame<layer->start || frame>=layer->start+layer->life || (i && !cast->frozen)) continue;
        unsigned age=(unsigned)(frame-layer->start);
        if (age<cast->next_age[i]) continue;
        unsigned first=!cast->next_age[i];
        IaiModel *model=iai_models+cast->tier*92+layer->first_model+age;
        model->pose=cast->pose;
        model->serial=cast->serial;
        model->first_uid=layer->first_uid;
        model->first_draw=first;
        iai_emit(actor,layer->first_uid+age+(cast->tier?0x2000+cast->tier*256:0),&model->pose,frame,cast->serial,first);
        cast->next_age[i]=age+1;
    }
}

static void std_iai_tick(void *actor)
{
    if (!iai_bank_ready()) return;
#ifdef IAI_STOCK_BODY
    iai_body_tick(actor);
#endif
#ifdef IAI_STOCK_SACRED
    sacred_body_tick(actor);
#endif
    unsigned area=byte(actor,AREA);
    int big=world_bound && world.move==W_BIG && !world.world_iai && world.actor==(uptr)actor &&
        world.epoch==area && (short)u16(actor,HP)>0 && u16(actor,STATE)==16 &&
        u16(actor,ACTION)==w_action(W_BIG) && u16(actor,MOTION)==0x500+world.slot &&
        (world.counter_success || world_counter_seen);
    float frame=real(actor,FRAME);
    if (big && frame>=50 && frame<57 && !(iai_emitted&2)) {
        IaiCast *cast=&iai_casts[0];
        if (cast->owner && (!iai_casts[1].owner || iai_casts[1].serial<cast->serial))
            cast=&iai_casts[1];
        *cast=(IaiCast){.owner=actor,.area=area,.serial=iai_serial,.tier=std_cast_tier};
        iai_emitted|=2;
    }
    for (unsigned i=0;i<2;++i) iai_step_cast(iai_casts+i,actor,area,big,frame);
}
