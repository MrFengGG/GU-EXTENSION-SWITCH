/* The F40 body/wrist flash is EPV 100. Each emitter keeps its own source
 * inheritance clock; only ribbon endpoints stay fixed after sampling. */
#include "body_iai_keys.h"
enum { IAI_BODY_TRACKS=sizeof(iai_body_tracks)/sizeof(iai_body_tracks[0]), IAI_BODY_SEGMENTS=64 };

typedef struct {
    unsigned born,next,have_head,last_segment;
    float origin[3],last_anchor[3],fixed[3],basis[16];
} IaiBodyEmitter;
typedef struct {
    void *owner;
    unsigned serial,area,origin_logged,shared,binding,motion,ended;
    float start_frame,last_motion,last_frame,last_time;
    IaiBodyEmitter emit[IAI_BODY_TRACKS];
} IaiBodyRun;
typedef struct {
    void *resource,*owner;
    unsigned area;
    float from[3],to[3];
} IaiBodyLine;
static IaiBodyRun iai_body_runs[2];
static IaiBodyLine iai_body_lines[IAI_BODY_SEGMENTS];
static unsigned iai_body_started;
static unsigned iai_body_drawn;

static void iai_body_bind(void *r)
{
    const char *name=(const char *)r+8;
    char path[]="effect/rise_ls/btrail00";
    unsigned n=sizeof(path)-3;
    if (name[n]>='0' && name[n]<='6' && name[n+1]>='0' && name[n+1]<='9') {
        unsigned slot=(name[n]-'0')*10+name[n+1]-'0';
        path[n]=name[n];path[n+1]=name[n+1];
        if (slot<IAI_BODY_SEGMENTS && world_resource_path(name,path)) iai_body_lines[slot].resource=r;
    }
}

static void iai_body_draw(unsigned kind,void *g,void *resource)
{
    if (!resource || !g) return;
    const char *name=(const char *)resource+8;
    if(kind==1){
        static unsigned drawn;
        char path[]="effect/lsstd/spbody00_00";
        unsigned pos=sizeof(path)-6;
        unsigned track=10u*(name[pos]-'0')+name[pos+1]-'0';
        if(track>=IAI_BODY_TRACKS || (drawn&(1u<<track)) || !word(g,0xb0))return;
        for(unsigned j=0;j<5;j++)if(j!=2){
            if((unsigned)(name[pos+j]-'0')>9)return;
            path[pos+j]=name[pos+j];
        }
        if(!world_resource_path(name,path))return;
        drawn|=1u<<track;
        log_event("std_aura_draw",track,iai_body_tracks[track].entry,10*(name[pos+3]-'0')+name[pos+4]-'0',0);
        return;
    }
    if(kind!=2)return;
    {
        unsigned pos=sizeof("effect/rise_ls/btrail00")-3;
        unsigned i=10u*(name[pos]-'0')+name[pos+1]-'0';
        if(i>=IAI_BODY_SEGMENTS)return;
        IaiBodyLine *line=iai_body_lines+i;
        if(line->resource!=resource)return;
        void *particle=(void *)(uptr)word(g,0xb0);
        unsigned off=u16(g,0xd4);
        if (!particle || byte(particle,125)!=2 || off<0x80 || off>0x300 || !line->owner) return;
        for (unsigned s=0;s<2;++s) for (unsigned k=0;k<3;++k) {
            float base=real(particle,0x20+16*s+4*k);
            set_real(particle,off+32*s+4*k,line->from[k]-base);
            set_real(particle,off+32*s+16+4*k,line->to[k]-base);
        }
        unsigned track=8+i/32;
        if (!(iai_body_drawn&(1u<<track))) {
            iai_body_drawn|=1u<<track;
            log_event("iai_body_line_draw",iai_body_tracks[track].entry,track,i%32,(uptr)particle);
        }
        return;
    }
}

static void iai_body_ribbon(IaiBodyRun *run,IaiBodyEmitter *e, unsigned uid,
                            const float point[3],float spacing)
{
    if (!e->have_head) {
        for (unsigned k=0;k<3;++k) e->fixed[k]=point[k];
        e->have_head=1;
        return;
    }
    float dist2=0;
    for (unsigned k=0;k<3;++k) {
        float delta=point[k]-e->fixed[k];dist2+=delta*delta;
    }
    if (dist2<.0001f) return;
    /* Move the head of the active segment up to the source spacing threshold;
       once crossed its endpoints no longer inherit the hunter's movement. */
    if (!e->last_segment) {
        unsigned slot=uid-0x4700;
        if (slot>=IAI_BODY_SEGMENTS) return;
        IaiBodyLine *line=iai_body_lines+slot;
        line->owner=run->owner;line->area=run->area;
        for (unsigned k=0;k<3;++k) {
            line->from[k]=e->fixed[k];line->to[k]=point[k];
        }
        if (!stock_body_emit(run->owner,uid,point,0)) return;
        e->last_segment=slot+1;
    } else {
        IaiBodyLine *line=iai_body_lines+e->last_segment-1;
        for (unsigned k=0;k<3;++k) line->to[k]=point[k];
    }
    if (dist2>=spacing*spacing) {
        for (unsigned k=0;k<3;++k) e->fixed[k]=point[k];
        e->last_segment=0;
    }
}

static void iai_body_step(IaiBodyRun *run,void *actor,int running,float frame)
{
    if (!run->owner) return;
    if (run->owner!=actor || run->area!=byte(actor,AREA) || (short)u16(actor,HP)<=0) {
        for(unsigned i=0;i<IAI_BODY_SEGMENTS;++i)
            if(iai_body_lines[i].owner==run->owner) iai_body_lines[i].owner=0;
        run->owner=0;return;
    }
    if (run->shared)
        running=run->binding==bind_generation && run->motion==u16(actor,MOTION) &&
                frame+.01f>=run->last_motion;
    else
        running=running && run->serial==iai_serial;
    if (running && !run->ended) {
        run->last_motion=frame;
        frame=40.f+frame-run->start_frame;
        run->last_time=world_elapsed;run->last_frame=frame;
    } else {
        running=0; run->ended=1;
        frame=run->last_frame+(world_elapsed-run->last_time)*60.f;
    }
    if (frame>=125) { run->owner=0;return; }
    for (unsigned t=0;t<IAI_BODY_TRACKS;++t) {
        const typeof(iai_body_tracks[0]) *track=iai_body_tracks+t;
        float elapsed=frame-40-track->delay;
        if (elapsed<0 || elapsed>=track->life) continue;
        unsigned age=(unsigned)elapsed;
#ifdef STD_ORBIT
        if(run->shared==2){
            /* Two 32-frame arcs (last four keys clear), then a delayed
             * plume using the spare part of track 3. No extra wrist trails. */
            if(t>=5||(t==4&&age>=14)||(t==2&&age>=21))continue;
            if(t==3){
                if(age>=42)continue;
                age+=21;
            }
        }else if(track->entry!=4&&age>=(track->entry==1?24u:track->entry==3?14u:track->entry==5?22u:21u))continue;
#endif
        IaiBodyEmitter *e=run->emit+t;
        if (age<e->next || (!running && (!e->born || track->entry==4))) continue;
        const float *bone=running?world_bone(actor,track->entry==5?8:0):e->basis;
        if (!bone) continue;
        if (running) for (unsigned k=0;k<16;++k) e->basis[k]=bone[k];
        const typeof(iai_body_keys[0]) *key=iai_body_keys+track->first+age;
        if (!e->born) {
            for (unsigned k=0;k<3;++k) e->origin[k]=e->last_anchor[k]=bone[12+k];
            e->born=1;
        }
        float point[3];
        for (unsigned k=0;k<3;++k) {
            e->origin[k]+=key->inherit*(bone[12+k]-e->last_anchor[k]);
            e->last_anchor[k]=bone[12+k];
            float offset=key->offset[k];
            if (key->rotate) offset=key->offset[0]*bone[k]+key->offset[1]*bone[4+k]+key->offset[2]*bone[8+k];
            point[k]=e->origin[k]+offset;
        }
        point[1]+=key->y;
#ifdef STD_ORBIT
        /* Keep the pulse centred on the torso, including the last live
         * basis during a branch. Its radius grows in the emitter keys. */
        if(track->entry==1||t==2||(run->shared==2&&t==3)){
            for(unsigned k=0;k<3;k++)point[k]=bone[12+k];
            point[1]+=18.f;
            if(t==0&&!age)stock_body_emit(actor,0x6830,point,0);
        }
#endif
        if (track->entry==4) iai_body_ribbon(run,e,key->uid,point,key->spacing);
        else if (key->uid) {
            stock_body_emit(actor,0x6200+key->uid-0x4300,point,0);
        }
        e->next=age+1;
    }
}

static IaiBodyRun *iai_body_begin(void *actor,float start,int shared)
{
    IaiBodyRun *run=iai_body_runs;
    if (run->owner && (!iai_body_runs[1].owner || iai_body_runs[1].last_time<run->last_time)) ++run;
    *run=(IaiBodyRun){.owner=actor,.area=byte(actor,AREA),.serial=iai_serial,
        .shared=shared,.binding=bind_generation,.motion=u16(actor,MOTION),
        .start_frame=start,.last_frame=40,.last_time=world_elapsed};
    if(shared!=2)iai_body_drawn=0;
    return run;
}

static void stock_iai_body_start(void *actor)
{
    if (!iai_handle || !actor || (short)u16(actor,HP)<=0) return;
    /* MOT163's funded entry schedules the shared EPV at source frame zero. */
    IaiBodyRun *run=iai_body_begin(actor,real(actor,FRAME),1);
    log_event("iai_shared_body_start",(uptr)actor,run->motion,(unsigned)(real(actor,FRAME)*1000),run->serial);
    iai_body_step(run,actor,1,real(actor,FRAME));
}

static void iai_body_tick(void *actor)
{
    unsigned area=byte(actor,AREA);
    int big=world_bound && world.move==W_BIG && !world.world_iai && world.actor==(uptr)actor && world.epoch==area &&
            (short)u16(actor,HP)>0 && u16(actor,STATE)==16 && u16(actor,ACTION)==w_action(W_BIG) &&
            u16(actor,MOTION)==0x500+world.slot && (world.counter_success || world_counter_seen);
    float frame=real(actor,FRAME);
    if (big && frame>=40 && frame<50 && iai_body_started!=iai_serial) {
        iai_body_begin(actor,40.f,0);
        iai_body_started=iai_serial;
    }
    for(unsigned i=0;i<2;++i) iai_body_step(iai_body_runs+i,actor,big,frame);
}
