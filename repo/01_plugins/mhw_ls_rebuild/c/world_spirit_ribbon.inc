/* The luminous RIBBONBLADE layer of wp03_000. GU polygon generators
 * draw sections of the swept blade with the baked source UV patterns. */
typedef struct {float edge[2][3];} SpiritEdge;
typedef struct {void *resource;SpiritEdge ends[2];float since,span;unsigned actor,area;} SpiritStrip;
static SpiritStrip spirit_strips[8];
static SpiritEdge spirit_last;
static unsigned spirit_head,spirit_cast,spirit_owner,spirit_epoch,spirit_serial;
static float spirit_last_frame,spirit_travel;

static void spirit_ribbon_tick(void *a)
{
    unsigned source=world_native_spirit(a);
    float frame=real(a,FRAME);
    const WEvent *e=source?w_event(source,frame):0;
    if(!e || e->hit<0){spirit_cast=0;return;}
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *bone=weapon && word(weapon,0x30)==(uptr)a ? world_bone(weapon,0):0;
    if(!bone){spirit_cast=0;return;}
    unsigned area=byte(a,AREA);
    unsigned fresh=source!=spirit_cast || spirit_owner!=(uptr)a || spirit_epoch!=area || frame<spirit_last_frame;
    if(!fresh && frame<spirit_last_frame+1.5f)return;
    SpiritEdge next;
    const float *tip=world_helm_model_tip(weapon);
    for(unsigned k=0;k<3;++k){
        float center=bone[12+k]+tip[0]*bone[k]+tip[1]*bone[4+k]+(tip[2]-25.f)*bone[8+k];
        next.edge[0][k]=center-25.f*bone[8+k];
        next.edge[1][k]=center+25.f*bone[8+k];
    }
    if(!fresh){
        float squared=0;
        for(unsigned k=0;k<3;++k){float v=next.edge[1][k]-spirit_last.edge[1][k];squared+=v*v;}
        float distance;
        __asm__("vsqrt.f32 %0, %1":"=t"(distance):"t"(squared));
        if(distance>1 && distance<600){
            unsigned index=spirit_head++%8;
            SpiritStrip *s=spirit_strips+index;
            s->since=world_elapsed;s->actor=(uptr)a;s->area=area;
            spirit_travel+=distance;s->span=spirit_travel;
            float anchor[3];
            for(unsigned k=0;k<3;++k)anchor[k]=real(a,0x40+4*k);
            for(unsigned j=0;j<2;++j)for(unsigned k=0;k<3;++k){
                s->ends[0].edge[j][k]=spirit_last.edge[j][k]-anchor[k];
                s->ends[1].edge[j][k]=next.edge[j][k]-anchor[k];
            }
            world_sfx_emit(a,anchor,0x3e60+index);
        }
    }
    spirit_last=next;spirit_last_frame=frame;spirit_cast=source;spirit_owner=(uptr)a;spirit_epoch=area;
}
static unsigned spirit_ribbon_poly(void *g,void *resource)
{
    for(unsigned i=0;i<8;++i){
        SpiritStrip *s=spirit_strips+i;
        if(resource!=s->resource || !resource)continue;
        float age=(world_elapsed-s->since)*60.f;
        float fade=1.f-age/10.f;
        if(!s->actor || s->actor!=world.actor || s->area!=world.epoch ||
           age<0 || fade<0 || spirit_travel-s->span>600.f)fade=0;
        for(void *p=(void *)(uptr)word(g,176);p;p=(void *)(uptr)word(p,4)){
            if(byte(p,125)!=2)continue;
            float *v=(float *)((uptr)p+u16(g,212));
            float width=word(p,20)>12?0:fade;
            for(unsigned end=0;end<2;++end)for(unsigned side=0;side<2;++side)for(unsigned k=0;k<3;++k){
                const SpiritEdge *edge=s->ends+end;
                float middle=.5f*(edge->edge[0][k]+edge->edge[1][k]);
                v[(end*2+side)*4+k]=middle+(edge->edge[side][k]-middle)*width;
            }
            if(width>0 && !(spirit_serial&(1u<<i))){
                spirit_serial|=1u<<i;log_event("world_spirit_ribbon",i,word(p,20),(unsigned)(width*100),0);
            }
        }
        return 1;
    }
    return 0;
}
