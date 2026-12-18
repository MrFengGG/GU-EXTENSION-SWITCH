/* Reproject the real collision samples onto the tracked GU camera each draw. */
typedef struct { float x0,y0,x1,y1; unsigned ink; } HelmWireLine;
extern void ml_helm_wire(const HelmWireLine *lines,unsigned count);
/* Six complete capsules use up to 6 * 69 line segments. */
static HelmWireLine helm_lines[416];
static unsigned helm_line_count,helm_wire_visible;
static const float helm_cos[16]={1,.9238795f,.7071068f,.3826834f,0,-.3826834f,-.7071068f,-.9238795f,
    -1,-.9238795f,-.7071068f,-.3826834f,0,.3826834f,.7071068f,.9238795f};
static void helm_edge(const float *p,const float *q,unsigned ink)
{
    if(helm_line_count>=sizeof(helm_lines)/sizeof(*helm_lines))return;
    float a[4],b[4],lo=0,hi=1;
    iai_project(p,a);iai_project(q,b);
    for(unsigned plane=0;plane<5;++plane){
        float u=a[3]-2.f,v=b[3]-2.f;
        if(plane){unsigned k=(plane-1)/2;float sign=(plane&1)?1.f:-1.f;
            u=a[3]+sign*a[k];v=b[3]+sign*b[k];}
        if(u<0&&v<0)return;
        if((u<0)!=(v<0)){
            float t=u/(u-v);
            if(u<0&&lo<t)lo=t;
            if(v<0&&hi>t)hi=t;
        }
    }
    if(!(lo<hi))return;
    float x[2],y[2];
    for(unsigned i=0;i<2;i++){
        float t=i?hi:lo,w=a[3]+t*(b[3]-a[3]);
        if(!(w>=1.99f))return;
        x[i]=.5f+.5f*(a[0]+t*(b[0]-a[0]))/w;
        y[i]=.5f-.5f*(a[1]+t*(b[1]-a[1]))/w;
    }
    helm_lines[helm_line_count++]=(HelmWireLine){x[0],y[0],x[1],y[1],ink};
}
static void helm_wire_capsule(const WBladeSegment *b,float radius,unsigned ink,unsigned full)
{
    float n[3],u[3],v[3];
    for(unsigned k=0;k<3;++k)n[k]=b->tip[k]-b->grip[k];
    float len=att_sqrt(path_dot(n,n));
    if(!(len>.01f))return;
    for(unsigned k=0;k<3;++k)n[k]/=len;
    if(n[1]>.85f||n[1]<-.85f){u[0]=0;u[1]=n[2];u[2]=-n[1];}
    else {u[0]=-n[2];u[1]=0;u[2]=n[0];}
    len=att_sqrt(path_dot(u,u));for(unsigned k=0;k<3;++k)u[k]/=len;
    for(unsigned k=0;k<3;++k)v[k]=n[(k+1)%3]*u[(k+2)%3]-n[(k+2)%3]*u[(k+1)%3];
    float rings[2][16][3];
    unsigned stride=full?1:4;
    for(unsigned i=0;i<16;i+=stride){
        float direction[3];
        for(unsigned k=0;k<3;++k){
            direction[k]=helm_cos[i]*u[k]+helm_cos[(i+12)%16]*v[k];
            rings[0][i][k]=b->grip[k]+radius*direction[k];
            rings[1][i][k]=b->tip[k]+radius*direction[k];
        }
        if(i%4)continue;
        helm_edge(rings[0][i],rings[1][i],ink);
        if(full)for(unsigned side=0;side<2;++side){
            const float *center=side?b->tip:b->grip;
            float sign=side?1.f:-1.f,prev[3],next[3];
            for(unsigned k=0;k<3;++k)prev[k]=rings[side][i][k];
            for(unsigned j=1;j<=4;++j){
                for(unsigned k=0;k<3;++k)
                    next[k]=center[k]+radius*(helm_cos[j]*direction[k]+sign*helm_cos[4-j]*n[k]);
                helm_edge(prev,next,ink);
                for(unsigned k=0;k<3;++k)prev[k]=next[k];
            }
        }
    }
    if(full){
        for(unsigned side=0;side<2;++side)for(unsigned i=0;i<16;++i)
            helm_edge(rings[side][i],rings[side][(i+1)%16],ink);
        helm_edge(b->grip,b->tip,4);
    }
}
/* The installed thrust banks contain at most six entries, spheres and capsules. */
typedef struct { WBladeSegment axis; float radius; unsigned type; } WThrustShape;
static struct {
    WThrustShape shapes[6];
    unsigned count,actor,area,attack_id,sample;
} thrust_view,thrust_contact_view;
static unsigned thrust_sample_live;
static float thrust_contact_until;

static void remember_thrust_contact(void *a)
{
    if(thrust_view.count && thrust_view.actor==(u32)(uptr)a && thrust_view.area==byte(a,AREA) &&
       thrust_view.attack_id==world_attack_id && sample_sequence-thrust_view.sample<=8){
        thrust_contact_view=thrust_view;
        thrust_contact_until=world_elapsed+.5f;
    }
}

static void sample_thrust_view(void *manager,void *a)
{
    unsigned was_visible=thrust_sample_live;
    thrust_sample_live=0;
    void *attack=(char *)a+0x3020;
    if(!world_bound || !world_owns_weapon_hit(attack) || byte(attack,7)!=byte(a,AREA) ||
       !(byte(attack,8)&1) || !((unsigned (*)(void *))(main_base+0x169328))(attack))return;
    void *resource=(void *)(uptr)word(attack,0x84);
    void *group=resource?((void *(*)(void *,unsigned))(*(uptr **)resource)[0x44/4])
                         (resource,word(attack,0x88)):0;
    if(!group)return;
    unsigned count=word(group,4),first=word(attack,0x1c);
    void *entries=(void *)(uptr)word(group,8);
    if(!entries || count>6 || first>=64 || count>64-first)return;
    thrust_view.count=0;
    for(unsigned j=0;j<count;++j){
        if(!word(entries,4*j))continue;
        const void *record=(const char *)manager+0x2030+32*(first+j);
        unsigned type=byte(record,0);
        float radius=real(record,4);
        if((type!=1 && type!=2) || !(radius>0 && radius<10000))continue;
        WThrustShape *s=&thrust_view.shapes[thrust_view.count++];
        s->type=type;s->radius=radius;
        for(unsigned k=0;k<3;++k){
            s->axis.grip[k]=real(record,8+4*k);
            s->axis.tip[k]=type==2?real(record,20+4*k):s->axis.grip[k];
        }
        if(!was_visible || thrust_view.attack_id!=world_attack_id)
            log_event("thrust_view_shape",world_hit,j,type,(unsigned)(radius*100));
    }
    thrust_view.actor=(u32)(uptr)a;thrust_view.area=byte(a,AREA);
    thrust_view.attack_id=world_attack_id;thrust_view.sample=sample_sequence;
    thrust_sample_live=thrust_view.count!=0;
}
static void thrust_wire_sphere(const float *center,float radius,unsigned ink)
{
    for(unsigned axis=0;axis<3;++axis){
        unsigned x=(axis+1)%3,y=(axis+2)%3;
        float p[3]={center[0],center[1],center[2]},q[3]={center[0],center[1],center[2]};
        p[x]+=radius;
        for(unsigned i=1;i<=16;++i){
            q[x]=center[x]+radius*helm_cos[i%16];
            q[y]=center[y]+radius*helm_cos[(i+12)%16];
            helm_edge(p,q,ink);
            p[x]=q[x];p[y]=q[y];
        }
    }
}
static void draw_helm_view(void *a)
{
    helm_line_count=0;
    unsigned live=thrust_sample_live && world.move==W_THRUST && world_bound && thrust_view.actor==(u32)(uptr)a &&
       thrust_view.area==byte(a,AREA) && world_attack_owned && thrust_view.attack_id==world_attack_id &&
       sample_sequence-thrust_view.sample<=2;
    unsigned held=thrust_contact_view.actor==(u32)(uptr)a && thrust_contact_view.area==byte(a,AREA) &&
        world_elapsed<thrust_contact_until && (world.move==W_THRUST||world.move==W_RISE||world.move==W_AIR);
    if(live || held){
        const WThrustShape *shapes=live?thrust_view.shapes:thrust_contact_view.shapes;
        unsigned count=live?thrust_view.count:thrust_contact_view.count,ink=live?0:5;
        for(unsigned i=0;i<count;++i){
            const WThrustShape *s=&shapes[i];
            float axis[3];
            for(unsigned k=0;k<3;++k)axis[k]=s->axis.tip[k]-s->axis.grip[k];
            if(s->type==1 || path_dot(axis,axis)<=.0001f)thrust_wire_sphere(s->axis.grip,s->radius,ink);
            else helm_wire_capsule(&s->axis,s->radius,ink,1);
        }
    }
    if(helm_view.count && helm_view.actor==(u32)(uptr)a && helm_view.area==byte(a,AREA) &&
       sample_sequence-helm_view.sample<=2 && world.move>=W_AIR && world.move<=W_LAND && !world_path.done){
        for(unsigned i=0;i<helm_view.count;++i){
            unsigned full=i+1==helm_view.count,hit=(helm_view.hits>>i)&1;
            helm_wire_capsule(&helm_view.blades[i],HELM_PATH_RADIUS,(full?0:2)+hit,full);
            if(full)for(unsigned n=0;n<5;++n)
                thrust_wire_sphere(helm_view.latest.centers[n],helm_lobes[n].radius,hit);
        }
    }
    if(helm_line_count || helm_wire_visible)ml_helm_wire(helm_lines,helm_line_count);
    helm_wire_visible=helm_line_count;
}
