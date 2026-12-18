/* A Helm path owns only observations made during this hunter's descent.
 * Native damage shells and the player's motion/input controller remain the callers. */
typedef struct { float grip[3],tip[3]; } WBladeSegment;
#define HELM_PATH_RADIUS 65.f
#define HELM_UNDER_BLADE_OFFSET 30.f
/* Axial distances and radii of the five auxiliary shapes in the thrust bank.
 * The blade matrix supplies the moving grip and axes for the descending cut. */
static const struct {float z,radius;} helm_lobes[]={
    {118,77},{153,77},{69,65},{282,65},{154,65}
};
typedef struct {WBladeSegment blade;float centers[5][3];} WHelmGroup;
typedef struct { WFollow job; unsigned part; } WPathContact;
static struct {
    unsigned actor,area,sample,previous_move,manual,done,count,landed;
    float landing_time;
    WHelmGroup last_group;
    WPathContact contacts[7];
} world_path;

static void world_path_begin(void *a)
{
    world_path.actor=(u32)(uptr)a;
    world_path.area=byte(a,AREA);
    world_path.sample=sample_sequence-1;
    world_path.previous_move=world_path.manual=world_path.done=0;
    world_path.count=world_path.landed=0;
}
static void world_path_manual_cut(void)
{
    world_path.manual=1;
    world_path.count=0;
    /* A sweep crossing the cut boundary belongs to neither complete interval. */
    world_path.previous_move=0;
}
static void world_path_remember(WPathContact contact)
{
    unsigned n=world_path.count;
    if(!world_path.manual || !n){
        world_path.contacts[0]=contact;
        world_path.count=1;
        return;
    }
    WPathContact *last=&world_path.contacts[n-1];
    if(last->part==contact.part && last->job.target==contact.job.target){
        *last=contact;
        return;
    }
    /* Keep the early route and the final part when a swing crosses more than seven. */
    if(n<7)world_path.count++;
    else n=6;
    world_path.contacts[n]=contact;
}
static void world_path_finish(void *a)
{
    world_path.done=1;
    unsigned n=world_path.count;
    log_event("helm_path_finish",(u32)(uptr)a,world_path.manual,n,world_helm_tier);
    if(!n)return;
#if ML_WORLD_PRESENTATION
    WFollow *first=&world_path.contacts[0].job;
    void *target=world_monster(first->uid);
    if((u32)(uptr)target==first->target && byte(target,AREA)==first->area){
        const float *m=world_bone(target,first->bone);
        if(m){
            for(unsigned k=0;k<3;k++)
                world_helm_sound_point[k]=m[12+k]+m[k]*first->point[0]+m[4+k]*first->point[1]+m[8+k]*first->point[2];
            world_audio_blade(a,world_helm_sound_point);
        }
    }
#endif
    float delay=.4f-(world_elapsed-world_path.landing_time);
    if(delay<0)delay=0;
    world_helm_count=7;
    for(unsigned i=0;i<7;++i){
        WPathContact *contact=&world_path.contacts[(i*n)/7];
        WFollow job=contact->job;
        job.live=1;job.kind=1;job.tier=world_helm_tier;job.emitted=i;
        job.remaining=delay+.05f*i;job.age=world_elapsed;
        world_follow[i]=job;
        log_event("helm_path_part",job.target,i,contact->part,(u32)job.bone);
    }
}
static float path_unit(float x){return x<0?0:x>1?1:x;}
static float path_dot(const float *a,const float *b)
{ return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }

/* Closest point on the hurt volume's axis to the posed blade segment. */
static float path_axis_point(const WBladeSegment *blade,const float *shape,unsigned type,float *out)
{
    float u[3],v[3],w[3];
    for(unsigned k=0;k<3;k++){
        u[k]=blade->tip[k]-blade->grip[k];
        v[k]=type==1?0:shape[4+k]-shape[k];w[k]=blade->grip[k]-shape[k];
    }
    float aa=path_dot(u,u),bb=path_dot(u,v),cc=path_dot(v,v);
    float dd=path_dot(u,w),ee=path_dot(v,w),den=aa*cc-bb*bb;
    float s=den>.001f?path_unit((bb*ee-cc*dd)/den):0;
    float t=cc>.001f?path_unit((bb*s+ee)/cc):0;
    s=aa>.001f?path_unit((bb*t-dd)/aa):0;
    for(unsigned k=0;k<3;k++){out[k]=shape[k]+t*v[k];w[k]+=s*u[k]-t*v[k];}
    return path_dot(w,w);
}
/* GU's monster query 16c0c0 reads the 44-byte hurtpart and its corresponding
 * transformed 32-byte shape. The same native intersection routines handle
 * spheres, capsules and the third shape type as in the counter detector. */
static void world_path_target(void *mgr,void *target,const WHelmGroup *group,
                              float *best,WPathContact *hit)
{
    void *status=(void *)(uptr)word(target,0x1428);
    if(!status||!word(target,0x17b0)||byte(target,AREA)!=world_path.area)return;
    unsigned first=word(status,0x500);
    if(first>=256 || ((unsigned(*)(void *))(main_base+0x7e11c))(target))return;
    unsigned uid=byte(status,0x1b5);
    if(world_monster(uid)!=target)return;
    const unsigned char *parts=((const unsigned char *(*)(void *))(main_base+0x710b0))(target);
    if(!parts)return;
    float capsule[12] __attribute__((aligned(16)))={0};
    uptr *vt=*(uptr **)target;
    for(unsigned j=0;j<256-first;++j){
        const unsigned char *part=parts+44*j;
        if(u16(part,0)==65535)break;
        unsigned flags=u16(part,10);
        if(flags&0x152)continue;
        if((flags&0x8000)&&!((unsigned(*)(void *))(main_base+0xc03b8))(target))continue;
        if(((unsigned(*)(void *,unsigned))vt[0x370/4])(target,u16(part,12)))continue;
        const void *record=(const void *)((uptr)mgr+0x1c+32*(first+j));
        unsigned type=byte(record,0);float radius=real(record,4);
        if(type<1||type>3||!(radius>0&&radius<10000))continue;
        float shape[12] __attribute__((aligned(16)))={0};
        float crossing[4] __attribute__((aligned(16)))={0},point[3];
        for(unsigned k=0;k<3;k++){
            shape[k]=real(record,8+4*k);
            if(type!=1)shape[4+k]=real(record,20+4*k);
        }
        shape[type==1?3:8]=radius;
        float distance=path_axis_point(&group->blade,shape,type,point);
        if(!(distance<*best))continue;
        unsigned fn=type==1?0x168198:type==2?0x167b5c:0x1683dc;
        unsigned touches=0;
        for(unsigned n=0;n<6&&!touches;++n){
            const float *start=n?group->centers[n-1]:group->blade.grip;
            const float *end=n?start:group->blade.tip;
            float r=n?helm_lobes[n-1].radius:HELM_PATH_RADIUS;
            /* A zero-length GU capsule is a sphere, as in the live thrust bank. */
            WBladeSegment axis;
            for(unsigned k=0;k<3;++k){
                capsule[k]=axis.grip[k]=start[k];capsule[k+4]=axis.tip[k]=end[k];
            }
            float local_point[3];
            float gap=path_axis_point(&axis,shape,type,local_point);
            if(type!=3 && gap>(radius+r)*(radius+r))continue;
            capsule[8]=r;
            touches=((unsigned(*)(const void *,const void *,void *))(main_base+fn))(shape,capsule,crossing);
            if(touches)for(unsigned k=0;k<3;++k)point[k]=local_point[k];
        }
        if(!touches)continue;
        int bone=(short)u16(part,0),end=(short)u16(part,2);
        if(bone==255)bone=-1;
        if(end==255)end=-1;
        const float *matrix=world_bone(target,bone),*other=world_bone(target,end);
        if(other){
            float from[3],to[3];
            for(unsigned k=0;k<3;k++){from[k]=matrix?matrix[12+k]-point[k]:1e10f;to[k]=other[12+k]-point[k];}
            if(path_dot(to,to)<path_dot(from,from)){bone=end;matrix=other;}
        }
        WPathContact contact={.job={.target=(u32)(uptr)target,.uid=uid,.area=world_path.area,.bone=bone},.part=j};
        if(!matrix||!world_inverse(matrix,point,contact.job.point))continue;
        *best=distance;*hit=contact;
    }
}
static void world_helm_path_tick(void *mgr,void *a)
{
    if(!world_helm_tier||world_path.done||world_path.sample==sample_sequence||
       world_path.actor!=(u32)(uptr)a||world_path.area!=byte(a,AREA)||
       u16(a,STATE)!=16||u16(a,ACTION)!=w_action(world.move)||u16(a,MOTION)!=0x500+world.slot)return;
    unsigned continuous=world_path.previous_move==world.move;
    world_path.sample=sample_sequence;
    world_path.previous_move=0;
    float frame=real(a,FRAME);
    if(world.move==W_LAND){
        if(!world_path.landed){world_path.landed=1;world_path.landing_time=world_elapsed;}
        if(frame>=15){world_path_finish(a);return;}
    }
    if(world.move!=W_DOWN && world.move!=W_LAND)return;
    const WEvent *event=w_event(world.source,frame);
    if(!event || event->hit!=82)return;
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *m=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
    if(!m)return;
    const float *axis=m+8;
    float axis_sq=path_dot(axis,axis);
    if(!(axis_sq>.0001f))return;
    /* Project gravity across the blade so the bias cannot extend the tip.
     * It reaches 30 units when level and goes to zero through vertical. */
    float parallel=axis[1]/axis_sq;
    WHelmGroup now;
    for(unsigned k=0;k<3;k++){
        float offset=HELM_UNDER_BLADE_OFFSET*(axis[k]*parallel-(k==1?1.f:0.f));
        float origin=m[12+k]+offset;
        now.blade.grip[k]=origin+2*m[k]+10*axis[k];now.blade.tip[k]=origin+282*axis[k];
        for(unsigned n=0;n<5;++n)now.centers[n][k]=origin+helm_lobes[n].z*axis[k];
    }
    void *monsters=(void *)(uptr)*(u32 *)(main_base+0x1851fe0);
    if(!monsters)return;
    /* On the first active sample, test only the pose inside the event window. */
    WHelmGroup old=continuous?world_path.last_group:now;
    if(!continuous)log_event("helm_path_window",(u32)(uptr)a,world.source,(u32)(frame*1000),world_path.manual);
    world_path.last_group=now;
    world_path.previous_move=world.move;
    float travel=0;
    for(unsigned k=0;k<3;k++){
        float g=now.blade.grip[k]-old.blade.grip[k],t=now.blade.tip[k]-old.blade.tip[k];
        if(g<0)g=-g;
        if(t<0)t=-t;
        if(g>travel)travel=g;
        if(t>travel)travel=t;
    }
    if(!(travel>=0&&travel<2000))return;
    unsigned steps=1+(unsigned)(travel/32);
    if(steps>16)steps=16;
    for(unsigned step=1;step<=steps;step++){
        WHelmGroup group;float t=(float)step/steps;
        for(unsigned k=0;k<3;k++){
            group.blade.grip[k]=old.blade.grip[k]+t*(now.blade.grip[k]-old.blade.grip[k]);
            group.blade.tip[k]=old.blade.tip[k]+t*(now.blade.tip[k]-old.blade.tip[k]);
            for(unsigned n=0;n<5;++n)
                group.centers[n][k]=old.centers[n][k]+t*(now.centers[n][k]-old.centers[n][k]);
        }
        WPathContact hit={0};float best=1e30f;
        for(unsigned i=0;i<10;i++){
            void *target=(void *)(uptr)word(monsters,0x1c+4*i);
            if(target)world_path_target(mgr,target,&group,&best,&hit);
        }
        if(hit.job.target)world_path_remember(hit);
    }
}
