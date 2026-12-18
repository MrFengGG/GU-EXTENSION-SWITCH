/* Sacred Sheathe body effects use GU billboards and GU polylines in the scene pass. */
#include "body_sacred_data.h"

enum { SB_START, SB_FOLLOW, SB_BIRTH, SB_LOCAL };
enum { SB_LIGHT, SB_CUTOUT, SB_SPECULAR, SB_DISTORT, SB_NECK, SB_STRIP };
enum { SB_TRACK_COUNT=sizeof(sb_tracks)/sizeof(sb_tracks[0]) };

typedef struct {
    unsigned group,binding,next,last_age,stopped,origin_mask,seen;
#ifdef STD_ORBIT
    unsigned outward,inward;
#endif
    float begin,stop;
    float root[16],origin[5][3];
} SacredBodyEvent;

static struct {
    void *actor;
    unsigned area,binding,close_started,next;
    float last_frame;
    SacredBodyEvent event[8];
} sb_state;

/* A strip EFL owns a fixed, compiled source curve. Its local origin is passed
 * as a world point when GU creates the particle. Parallel casts can share it. */
static struct { unsigned short track,age; } sb_geometry[SB_RESOURCES];
static unsigned sb_geometry_ready;
static unsigned sb_draw_seen[8];

static int sb_index(const char *name)
{
    const char prefix[]="effect/rise_ls/sbe";
    unsigned i=0,value=0;
    for(;i<sizeof(prefix)-1;++i){
        char ch=name[i];
        if(ch=='\\')ch='/';
        if(ch!=prefix[i])return -1;
    }
    for(unsigned j=0;j<4;++j){
        unsigned ch=(unsigned char)name[i+j];
        if(ch>='0' && ch<='9')value=16*value+ch-'0';
        else if(ch>='a' && ch<='f')value=16*value+10+ch-'a';
        else return -1;
    }
    return !name[i+4] && value<SB_RESOURCES?(int)value:-1;
}

static unsigned sb_group_index(unsigned);
static unsigned sb_first[8],sb_end[8];
static void sacred_body_bind(void *resource)
{
    (void)resource;
    if(sb_geometry_ready)return;
    for(unsigned i=0;i<SB_TRACK_COUNT;++i){
        const typeof(*sb_tracks) *t=sb_tracks+i;
        unsigned bin=sb_group_index(t->group);
        if(!sb_end[bin])sb_first[bin]=i;
        sb_end[bin]=i+1;
        for(unsigned age=0;age<t->life;++age){
            unsigned uid=sb_keys[t->first+age].uid;
            if(uid<SB_FIRST)continue;
            sb_geometry[uid-SB_FIRST].track=i;
            sb_geometry[uid-SB_FIRST].age=age;
        }
    }
    sb_geometry_ready=1;
}

static unsigned sb_group_index(unsigned group)
{
    switch(group) {
    case 16000:return 0;
    case 2001:return 1;
    case 2002:return 2;
    case 2010:return 3;
    case 2011:return 4;
    case 2012:return 5;
    case 300:return 6;
    default:return 7;
    }
}

static void sacred_body_draw(unsigned kind,void *g,void *resource)
{
    if(!resource || kind==0 || !sb_geometry_ready)return;
    int index=sb_index((const char *)resource+8);
    if(index<0)return;
    unsigned t=sb_geometry[index].track, age=sb_geometry[index].age;
    const typeof(*sb_tracks) *row=sb_tracks+t;
    const typeof(*sb_keys) *key=sb_keys+row->first+age;
    void *p=(void *)(uptr)word(g,0xb0);
    if(!p)return;
    if(kind==2){
        unsigned offset=u16(g,0xd4);
        if(row->style!=SB_STRIP || !key->count || byte(p,125)!=key->count ||
           offset<0x80 || offset>0x300)return;
        for(unsigned s=0;s<2;++s)for(unsigned i=0;i<key->count;++i){
            const float *xyz=sb_keys[row->first+sb_vertices[key->vertices+i]].offset;
            for(unsigned k=0;k<3;++k)
                set_real(p,offset+16*(s*key->count+i)+4*k,xyz[k]);
        }
    }
    unsigned *seen=sb_draw_seen+sb_group_index(row->group);
    if(!(*seen&(1u<<row->style))){
        *seen|=1u<<row->style;
        log_event("sacred_body_draw",row->group,row->style,index+SB_FIRST,kind);
    }
    int added_optics=(row->group==300 && row->style==SB_DISTORT) ||
        (row->group>=2010 && row->group<=2012 && row->style==SB_SPECULAR);
    if(added_optics && age+1==row->life && !(*seen&(1u<<(16+row->style)))){
        *seen|=1u<<(16+row->style);
        log_event("sacred_optics_last_draw",row->group,row->style,age,index+SB_FIRST);
    }
}

static void sb_owner(void *a)
{
    unsigned area=byte(a,AREA);
    if(sb_state.actor!=a || sb_state.area!=area){
        sb_state=(typeof(sb_state)){.actor=a,.area=area,.last_frame=-1.f};
        for(unsigned i=0;i<8;++i)sb_draw_seen[i]=0;
    }
}

static void sb_begin(void *a,unsigned group)
{
    const float *joint=world_bone(a,group==310?3:0);
    if(!joint)return;
    SacredBodyEvent *e=sb_state.event+(sb_state.next++%8);
    *e=(SacredBodyEvent){.group=group,.binding=bind_generation,.begin=world_elapsed,.origin_mask=1};
#ifdef STD_ORBIT
    e->outward=group==300 && world.move==W_FORESIGHT;
    e->inward=group==300 && world.move==W_SACRED;
#endif
    for(unsigned k=0;k<16;++k)e->root[k]=joint[k];
    for(unsigned k=0;k<3;++k)e->origin[0][k]=joint[12+k];
    if(group==310)stock_body_emit(a,0x3e51,joint+12,0);
    log_event("sacred_body_event",group,bind_generation,u16(a,MOTION),(unsigned)(real(a,FRAME)*1000));
}

static void *std_first_charge;
static void sacred_body_paid(void *a,unsigned tier)
{
    if(!a || !iai_handle || !tier || tier>3 || (short)u16(a,HP)<=0)return;
    sb_owner(a);
    if(tier==1)return;
    else sb_begin(a,1999+tier);
}

static void sb_step(void *a,SacredBodyEvent *e,int close,float frame)
{
    if(!e->group)return;
    float time=(world_elapsed-e->begin)*60.f;
    if(time<0){e->group=0;return;}
    const float *cog=world_bone(a,0);
#ifdef STD_ORBIT
    /* The seated flash and orbit own all charge and step clips. */
    if(e->group==16000 && !close){e->group=0;return;}
#endif
    if(e->group==16000 && !e->stopped){
        if(!close || bind_generation!=e->binding || frame>=140.f){
            e->stop=time;
            e->stopped=1;
        }else if(cog){
            for(unsigned i=0;i<16;++i)e->root[i]=cog[i];
        }
    }
    unsigned tick=(unsigned)(time+.005f);
    if(e->next && e->last_age==tick)return;
    e->next=1;e->last_age=tick;
    if(e->group==16000 ? e->stopped && time>=e->stop+52.f : tick>=50){
        e->group=0;
        return;
    }
    unsigned bin=sb_group_index(e->group);
    for(unsigned i=sb_first[bin];i<sb_end[bin];++i){
        const typeof(*sb_tracks) *t=sb_tracks+i;
        if(t->group!=e->group || tick<t->delay)continue;
        unsigned birth=t->delay;
        if(e->group==16000){
            /* Variants repeat every four pulses. Let the last live pulse finish. */
            birth+=120*((tick-birth)/120);
            if(e->stopped && (float)birth>=e->stop)continue;
        }
        unsigned age=tick-birth;
        if(age>=t->life)continue;
#ifdef STD_ORBIT
        if(e->group==300 && t->style==SB_DISTORT)continue;
        if(e->group==16000 && (t->style!=SB_SPECULAR || age>=30))continue;
        if((e->group==2001||e->group==2002)&&t->anchor==SB_BIRTH&&age>=14)continue;
#endif
        const typeof(*sb_keys) *key=sb_keys+t->first+age;
        unsigned bucket=t->delay/2;
        const float *anchor=e->origin[0];
        if(t->anchor==SB_BIRTH){
            if(bucket>=5 || !cog)continue;
            if(!(e->origin_mask&(1u<<bucket))){
                for(unsigned k=0;k<3;++k)e->origin[bucket][k]=cog[12+k];
                e->origin_mask|=1u<<bucket;
            }
            anchor=e->origin[bucket];
        }else if(t->anchor==SB_FOLLOW){
            if(!cog)continue;
            anchor=cog+12;
        }else if(t->anchor==SB_LOCAL)anchor=e->root+12;
        if(!key->uid)continue;
        float p[3];
        for(unsigned k=0;k<3;++k){
            float delta=key->offset[k];
            if(t->anchor==SB_LOCAL)delta=e->root[k]*key->offset[0]+e->root[4+k]*key->offset[1]+e->root[8+k]*key->offset[2];
            p[k]=anchor[k]+(t->style==SB_STRIP?0.f:delta);
        }
#ifdef STD_ORBIT
        if(e->group==300 && t->style==SB_LIGHT && cog){
            float u=(age+1.f)/t->life;
            unsigned cell=age*20/t->life;
            if(e->outward){
                /* Foresight leaves a little of its vapor behind the moving
                 * core. Limit the displacement on a fast backwards step. */
                for(unsigned k=0;k<3;k++){
                    float drift=(e->origin[0][k]-cog[12+k])*.28f;
                    p[k]=cog[12+k]+(drift>62?62:drift< -62?-62:drift);
                }
                p[1]+=16.f;
                stock_body_emit(a,0x6808+cell,p,0);
                continue;
            }
            const float *hand=world_bone(a,8);
            for(unsigned k=0;k<3;k++)p[k]=cog[12+k]+(hand?u*(hand[12+k]-cog[12+k]):0);
            if(e->inward)stock_body_emit(a,0x681c+cell,p,0);
        }
#endif
        uptr proof=stock_body_emit(a,key->uid,p,0);
        if(proof && !(e->seen&(1u<<t->style))){
            e->seen|=1u<<t->style;
            log_event("sacred_body_emit",e->group,t->style,key->uid,age);
            log_event("sacred_body_origin",e->group,word(p,0),word(p,4),word(p,8));
        }
    }
}

static void sacred_body_tick(void *a)
{
    if(!a)return;
    if((short)u16(a,HP)<=0){sb_state.actor=0;return;}
    sb_owner(a);
    int active=world_bound && world.actor==(uptr)a && world.epoch==byte(a,AREA) &&
        world.move==W_SACRED && u16(a,STATE)==16 && u16(a,MOTION)==0x500+world.slot;
    int close=active && world.source==W_SACRED_CLOSE && word(a,0x3330);
    float frame=real(a,FRAME);
    if(active){
        int fresh=sb_state.binding!=bind_generation || frame+.01f<sb_state.last_frame || sb_state.last_frame<0.f;
        if(fresh){
            sb_state.binding=bind_generation;
            sb_state.close_started=0;
            if(close || world.source==W_SACRED_MANUAL)sb_begin(a,300);
            else if(world.source==W_SACRED_AUTO)sb_begin(a,310);
            else if(world.source==W_SACRED_RELEASE && world.sacred_charge<=3)
                sb_begin(a,2010+(world.sacred_charge>1?world.sacred_charge-1:0));
        }
        if(close && !sb_state.close_started && frame>=30.f && frame<140.f){
            sb_begin(a,16000);
            sb_state.close_started=1;
        }
    }
    sb_state.last_frame=active?frame:-1.f;
    for(unsigned i=0;i<8;++i)sb_step(a,sb_state.event+i,close,frame);
}
