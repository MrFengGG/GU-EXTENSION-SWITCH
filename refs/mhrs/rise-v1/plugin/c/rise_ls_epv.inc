/* EPV150 attachments run on their source clip clock. GU's effect update owns
 * the lifetime of the native generator and supplies its live instance pointer. */
enum { LS_FX_SLOTS=48 };
typedef struct {
    void *actor;
    unsigned raw,area,binding,row,pose_valid,hidden;
    float start,point[3],angles[3];
    unsigned detached;
    float last_elapsed,last_sample_time;
    uptr effect;
} RiseFxJob;
static RiseFxJob rise_fx_jobs[LS_FX_SLOTS];
static NativeCall world_original_rise_effect_tick;
static unsigned world_rise_evade_off_binding;
static struct {void *actor; unsigned raw,area,binding,success; float last;} rise_fx_clock;
static struct {void *actor; unsigned area,powered;} rise_step_fx;

static unsigned rise_fx_raw(void *a){return *(uint16_t *)((uptr)a+MOTION);}
static void rise_fx_pose(RiseFxJob *j)
{
    const typeof(rise_ls_emitters[0]) *e=rise_ls_emitters+j->row;
    if(e->joint==4){
        unsigned heading=u16(j->actor,HEADING);
        float sn=world_sin(heading),cs=world_sin(heading+16384u);
        j->point[0]=real(j->actor,0x40)+cs*e->offset[0]+sn*e->offset[2];
        j->point[1]=real(j->actor,0x44)+e->offset[1];
        j->point[2]=real(j->actor,0x48)-sn*e->offset[0]+cs*e->offset[2];
        for(unsigned k=0;k<3;++k)j->angles[k]=e->rotation[k];
        j->angles[1]+=(float)heading*(360.f/65536);
        j->pose_valid=1;
        return;
    }
    const float *m=world_rise_effect_bone(j->actor,e->joint);
    if(!m)return;
    for(unsigned k=0;k<3;++k){
        j->point[k]=m[12+k]+m[k]*e->offset[0]+m[4+k]*e->offset[1]+m[8+k]*e->offset[2];
        j->angles[k]=e->rotation[k];
    }
    if(e->joint==RISE_FX_BLADE||e->joint==RISE_FX_SHEATH){
        float span=m[8]*m[8]+m[10]*m[10],horizontal;
        __asm__("vsqrt.f32 %0, %1":"=t"(horizontal):"t"(span));
        unsigned azimuth=world_direction(m[8],m[10]);
        j->angles[1]+=((int)azimuth-16384)*(360.f/65536);
        j->angles[2]+=(short)world_direction(m[9],horizontal)*(360.f/65536);
    }else j->angles[1]+=(float)u16(j->actor,HEADING)*(360.f/65536);
    j->pose_valid=1;
}
static void rise_fx_emit(RiseFxJob *j)
{
    const typeof(rise_ls_emitters[0]) *e=rise_ls_emitters+j->row;
    unsigned uid=e->uid;
    j->effect=world_sfx_place(j->actor,j->point,uid,0,j->angles);
    if(j->effect&&e->epv==500)
        log_event("rise_iai_slash_fx",uid,word(j->point,0),word(j->point,4),word(j->point,8));
    if(!j->effect)j->actor=0;
}
static void rise_ls_epv_at(void *a,unsigned epv,float start)
{
    if(!world_sfx_ready)return;
    unsigned raw=rise_fx_raw(a),area=byte(a,AREA);
    for(unsigned row=0;row<sizeof(rise_ls_emitters)/sizeof(*rise_ls_emitters);++row){
        if(rise_ls_emitters[row].epv!=epv)continue;
        for(unsigned i=0;i<LS_FX_SLOTS;++i){
            RiseFxJob *j=rise_fx_jobs+i;
            if(j->actor)continue;
            *j=(RiseFxJob){.actor=a,.raw=raw,.area=area,.binding=bind_generation,.row=row,.start=start};
            rise_fx_pose(j);
            const typeof(rise_ls_emitters[0]) *e=rise_ls_emitters+row;
            float elapsed=real(a,FRAME)-start;
            if(j->pose_valid&&elapsed>=e->delay&&elapsed<=e->delay+e->life)rise_fx_emit(j);
            break;
        }
    }
    log_event("rise_ls_epv",(u32)(uptr)a,epv,raw,(u32)real(a,FRAME));
}
static void rise_ls_epv_end(void *a,unsigned epv)
{
    for(unsigned i=0;i<LS_FX_SLOTS;++i){
        RiseFxJob *j=rise_fx_jobs+i;
        if(j->actor!=a||rise_ls_emitters[j->row].epv!=epv)continue;
        if(j->effect)j->hidden=1;
        else j->actor=0;
    }
}
static void rise_fx_step(void *a)
{
    float frame=real(a,FRAME);
    for(unsigned i=0;i<LS_FX_SLOTS;++i){
        RiseFxJob *j=rise_fx_jobs+i;
        if(!j->actor)continue;
        const typeof(rise_ls_emitters[0]) *e=rise_ls_emitters+j->row;
        float elapsed=frame-j->start;
        unsigned same_clip=j->raw==rise_fx_raw(a)&&j->binding==bind_generation&&
                           elapsed>=j->last_elapsed;
        if(j->actor!=a||j->area!=byte(a,AREA)||(!same_clip&&!j->detached)){
            j->actor=0;
            continue;
        }
        if(same_clip){
            j->last_elapsed=elapsed;
            j->last_sample_time=world_elapsed;
        }else elapsed=j->last_elapsed+60.f*(world_elapsed-j->last_sample_time);
        if(elapsed>e->delay+e->life){
            j->actor=0;
            continue;
        }
        /* EPV150/500 unparents its whole emitter group at F57.
         * Its F64 and F69 layers keep that world anchor, even after a cancel. */
        if(e->epv==500&&!j->detached){
            rise_fx_pose(j);
            j->detached=j->pose_valid&&elapsed>=e->detach;
        }else if(!j->detached&&(!j->pose_valid||e->detach<0||elapsed<=e->detach))rise_fx_pose(j);
        if(!j->effect&&j->pose_valid&&elapsed>=e->delay)rise_fx_emit(j);
    }
}
static u32 world_rise_effect_tick(void *effect,u32 b,u32 c,u32 d)
{
    unsigned uid=word(effect,0x1b4);
    if(uid<0x4100||uid>0x41ff)return world_original_rise_effect_tick(effect,b,c,d);
    for(unsigned i=0;i<LS_FX_SLOTS;++i){
        RiseFxJob *j=rise_fx_jobs+i;
        if(!j->actor||j->effect!=(uptr)effect||rise_ls_emitters[j->row].uid!=uid)continue;
        if(j->hidden)j->point[1]=-100000.f;
        for(unsigned k=0;k<3;++k){
            set_real(effect,0x90+4*k,j->point[k]);
            set_real(effect,0xa0+4*k,j->angles[k]);
        }
        u32 result=world_original_rise_effect_tick(effect,b,c,d);
        unsigned count=word(effect,0x15c),children=byte(effect,0x158)?0x154:0x150;
        if(count<=16)for(unsigned n=0;n<count;++n){
            void *node=(void *)(uptr)word(effect,children+4*n);
            if(node)for(unsigned k=0;k<3;++k)set_real(node,0x40+4*k,j->point[k]);
        }
        return result;
    }
    return world_original_rise_effect_tick(effect,b,c,d);
}

