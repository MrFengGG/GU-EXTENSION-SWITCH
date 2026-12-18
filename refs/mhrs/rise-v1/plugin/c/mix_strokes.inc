/* wp03_050 and wp03_004 share cm_elec_900 sequence 3. Keep one set
 * of GU strips. Each cut supplies a world-space centre and half-axis. */
static unsigned mix_ribbon(void *a,const float *center,const float *axis,float age,unsigned opening,unsigned fade)
{
    if(!(age>=0.f))return 0;
    enum { masks=STD_ICE_CORE-STD_THREAD_FIRST };
    unsigned edge=STD_ICE_EDGE;
    if(age>=opening){
        /* Keep the first breaks on time. Once the strands separate, run
         * the remaining masks at 80% speed, without holding the solid core. */
        float phase=(age-opening)/fade;
        if(phase>.2f)phase=.2f+.8f*(phase-.2f);
        if(phase>=1.f)return 0;
        edge=STD_THREAD_FIRST+(unsigned)(phase*masks);
    }
    for(unsigned layer=age>=opening;layer<2;layer++){
        for(unsigned i=0;i<33;i++){
            float v=(i/16.f-1.f)*(layer?1.08f:1.f);
            float *q=sv.round.line[layer][i];
            for(unsigned k=0;k<3;k++)q[k]=center[k]+axis[k]*v;
            if(layer&&world.move==W_BIG)q[1]+=2.f;
        }
        stock_body_emit(a,0x5900+(layer?edge:STD_ICE_CORE),center,0);
    }
    return edge;
}

static float mix_iai_half(void){return world.rank==1?720.f:900.f;}
static float mix_dot(const float *a,const float *b)
{
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

/* Clamp the crossing inside both ends of the long cut. Project normal to
 * the hunter's lateral axis, so the extension stays close to horizontal.
 * A moving part can pull away from the initial cut. Limit how far along
 * the axis we slide from its nearest point to avoid two parallel streaks. */
static void mix_iai_cross(void)
{
    const float *d=mix_se.line_axis;
    float lat[3]={world_sin(mix_se.line_yaw),0,world_sin(mix_se.line_yaw+16384)};
    float v[3],n[3],joint[3],side=mix_dot(d,lat);
    for(unsigned k=0;k<3;k++){
        v[k]=mix_se.hit[k]-mix_se.line_center[k];
        n[k]=d[k]-lat[k]*side;
    }
    float along=mix_dot(d,v),den=mix_dot(n,n);
    float t=den>.0001f?mix_dot(n,v)/den:along;
    float *arm=mix_se.arm;
    for(unsigned k=0;k<3;k++)arm[k]=v[k]-along*d[k];
    float slide=1.25f*std_length(arm[0],arm[1],arm[2]);
    if(t>along+slide)t=along+slide;
    if(t<along-slide)t=along-slide;
    float end=.70f*mix_iai_half();
    if(t>end)t=end;
    if(t < -end)t=-end;
    /* Keep the root on the same straight cut, reserving more of its
     * length beyond the intersection. Distinguish coincident emitters. */
    mix_se.sweep_offset=mix_dot(v,v)<16.f?8.f:.2f*t;
    for(unsigned k=0;k<3;k++){
        joint[k]=mix_se.line_center[k]+t*d[k];
        arm[k]=joint[k]-mix_se.hit[k];
    }
    float len=std_length(arm[0],arm[1],arm[2]);
    if(len>1.f&&len<960.f){
        for(unsigned k=0;k<3;k++)arm[k]/=len;
        mix_se.reach=len>45.f?len+225.f:270.f;
    }else{
        /* A hit already on the cut needs no extension. */
        if(side>.9f){lat[0]=d[2];lat[2]=-d[0];}
        for(unsigned k=0;k<3;k++)arm[k]=lat[k];
        mix_se.reach=270.f;
    }
    if(arm[0]*world_sin(mix_se.hit_yaw)+arm[2]*world_sin(mix_se.hit_yaw+16384)<0)
        mix_se.hit_yaw^=32768;
    mix_vector_log("world_iai_cross",world.rank,joint);
}

/* GU draws strips after both requests have been submitted. The two lines
 * can use exactly the same fading texture, but their origins are distinct. */
static unsigned mix_iai_strip(unsigned id,void *particle,float path[][3])
{
    if(id!=mix_se.hit_mask||world.move!=W_BIG)return 0;
    float v[3];
    for(unsigned k=0;k<3;k++)v[k]=real(particle,0x20+4*k)-mix_se.hit[k];
    if(mix_dot(v,v)>1.f)return 0;
    float age=(mix_iai.seconds-mix_second_time())*60.f;
    float t=age<4.f?(age+1.f)*.2f:1.f;
    t=t*t*(3.f-2.f*t);
    float axis[3]={world_sin(mix_se.hit_yaw),0,world_sin(mix_se.hit_yaw+16384)};
    for(unsigned k=0;k<3;k++)axis[k]+=(mix_se.arm[k]-axis[k])*t;
    float inv=1.f/std_length(axis[0],axis[1],axis[2]);
    float width=540.f+(mix_se.reach-270.f)*t;
    for(unsigned i=0;i<33;i++){
        float s=(width*(i/32.f)-270.f)*inv;
        for(unsigned k=0;k<3;k++)path[i][k]=mix_se.hit[k]+s*axis[k];
        path[i][1]+=2.f;
    }
    return 1;
}

/* Local +X is the hunter's left in GU. The first hit supplies a moving
 * part until release, then the whole cut stays in scene space. The two
 * lateral sectors in the reference span about 40 degrees to either side.
 * Ease out the sign change for hits directly in the middle of the dash. */
static void mix_iai_axis(const float *target)
{
    float *axis=mix_se.line_axis;
    axis[0]=world_sin(mix_se.line_yaw);axis[1]=0;axis[2]=world_sin(mix_se.line_yaw+16384);
    unsigned aimed=0;
    if(target){
        float v[3];
        for(unsigned k=0;k<3;k++)v[k]=target[k]-mix_se.line_center[k];
        float d=std_length(v[0],v[1],v[2]);
        float side=axis[0]*v[0]+axis[2]*v[2];
        if(d>12.f&&d<1800.f&&(side>.01f||side<-.01f)){
            float width=side<0.f?-side:side;
            for(unsigned k=0;k<3;k++)v[k]-=axis[k]*side;
            float offset=std_length(v[0],v[1],v[2]);
            float limit=.84f*(width<45.f?width/45.f:1.f);
            float factor=offset>width*limit?limit/offset:1.f/width;
            if(side<0.f)factor=-factor;
            for(unsigned k=0;k<3;k++)axis[k]+=factor*v[k];
            float inv=1.f/std_length(axis[0],axis[1],axis[2]);
            for(unsigned k=0;k<3;k++)axis[k]*=inv;
            mix_vector_log("world_iai_target",std_iai_anchor.uid,target);
            aimed=1;
        }
    }
    mix_vector_log("world_iai_axis",aimed,axis);
    if(mix_se.played&MIX_IAI_HIT)mix_iai_cross();
}

/* A landing can supply a missed first sample but never restarts a cut. */
static void mix_helm_line(void *a,const float *b,float f)
{
    unsigned down=world.move==W_DOWN||world.move==W_LAND;
    if(sv.helm.stroke!=1+down){
        if(!b)return;
        if(world.move==W_THRUST&&f<84)return;
        if(world.move==W_DOWN&&(f<29||b[9]>.55f))return;
        if((world.move==W_RISE&&f>4)||(world.move==W_LAND&&f>15))return;
        /* std_blade samples the last joint at 181. On the dive the visible
         * glow extends past that sample. Match its footprint, not its pitch. */
        for(unsigned k=0;k<3;k++){
            float reach=down&&k!=1?225.f:181.f;
            sv.helm.tip[k]=b[12+k]+reach*b[8+k];
        }
        sv.helm.yaw=world.heading;
        sv.helm.floor=real(a,0x10f0);
        sv.helm.born=world_elapsed;
        sv.helm.stroke=1+down;
        mix_vector_log("world_helm_tip",(world.source<<16)|(unsigned)(f*100),sv.helm.tip);
    }
    float age=(world_elapsed-sv.helm.born)*60.f;
    const float *tip=sv.helm.tip;
    if(down){
        /* Manual and automatic dives enter the cut at different heights.
         * Grow from the tip to the ground and straight up in world Y. */
        float bottom=sv.helm.floor-24.f,top=bottom+704.f;
        if(top<tip[1]+80.f)top=tip[1]+80.f;
        /* The first visible sample spans the tip's next update. Otherwise
         * it floats above the fast downward part of both launch variants. */
        float lo=tip[1]-170.f-115.f*age;
        if(lo<bottom||age>=5)lo=bottom;
        float hi=age<5?tip[1]+(top-tip[1])*(.12f+.176f*age):top;
        float mid[3]={tip[0],(hi+lo)*.5f,tip[2]},axis[3]={0,(lo-hi)*.5f,0};
        mix_ribbon(a,mid,axis,age,10,30);
    }else{
        float x=world_sin(sv.helm.yaw),z=world_sin(sv.helm.yaw+16384);
        float reach=age<5?70.f+86.f*age:500.f;
        float offset=.5f*reach-35.f;
        float mid[3]={tip[0]+x*offset,tip[1],tip[2]+z*offset};
        float axis[3]={x*reach*.5f,0,z*reach*.5f};
        mix_ribbon(a,mid,axis,age,7,18);
    }
}

static void mix_strokes(void *a,const float *b,const float *cog,float f)
{
    if(!cog||world.rank>3)return;
    unsigned tier=world.rank,yaw=world.heading;
    float p[3]={cog[12],cog[13],cog[14]};
    /* Keep a single clock across rise, hang and the start of the dive. */
    if((world.move==W_RISE&&f>=1)||world.move==W_AIR||(world.move==W_DOWN&&f<16)){
        if(!sv.wire_start)sv.helm.air_start=world_elapsed;
        unsigned age=(unsigned)((world_elapsed-sv.helm.air_start)*60.f+.005f);
        std_helm_orbit(a,cog,b,world_helm_tier,age,world.move==W_DOWN?f/16.f:0.f);
    }
    switch(world.move){
    case W_THRUST:
        if(b&&f>=10&&f<99){
            float strength=f<74?.20f+.004f*f:1.10f;
            std_blade(a,b,tier,strength,1,0,f);
            if(f>=74&&f<96){
                for(unsigned k=0;k<3;k++)p[k]=b[12+k]+150*b[8+k];
                std_show(a,156+tier,p,yaw*.0000958738f,0,0,.51f);
            }
        }
        mix_helm_line(a,b,f);
        break;
    case W_RISE:
        mix_helm_line(a,b,f);
        if(b&&f<23)std_blade(a,b,tier,.85f,1,0,f);
        break;
    case W_AIR:
        if(b)std_blade(a,b,tier,.42f+.009f*f,1,0,f);
        break;
    case W_DOWN:
    case W_LAND:
        if(world.move==W_DOWN&&b&&f>=8)std_blade(a,b,tier,1.05f,1,0,f);
        mix_helm_line(a,b,f);
        break;
    case W_BIG:{
        float first=(world.source==308||world.source==310)?10:12;
        unsigned success=world.counter_success||world_counter_seen;
        float confirm=(mix_iai.seconds-mix_iai.accepted)*60.f;
        if(success&&confirm>=0&&confirm<7){
            const float *grip=b?b+12:p;
            std_show(a,157,grip,yaw*.0000958738f,.16f,.12f,.68f-.09f*confirm);
        }
        if(f<first)return;
        if(b&&f<32)std_blade(a,b,tier,success?1.22f:1.01f,1,0,f);
        float age=(mix_iai.seconds-mix_second_time())*60.f;
        unsigned released=tier&&(mix_se.played&MIX_IAI_LONG)&&age>=0;
        if((mix_se.played&MIX_IAI_HIT)&&!released){
            float hit=(mix_iai.seconds-mix_se.hit_time)*60.f;
            float reach=(hit<3.f?.28f+hit*.24f:1.f)*(tier?250.f:225.f);
            float axis[3]={world_sin(mix_se.hit_yaw)*reach,0,world_sin(mix_se.hit_yaw+16384)*reach};
            /* Only a coloured blade has a second cut to wait for. */
            mix_ribbon(a,mix_se.hit,axis,tier&&hit>4.f?4.f:hit,4,12);
        }
        if(!released)return;
        const float *center=mix_se.line_center;
        /* Advance from hunter-right to hunter-left, independent of view. */
        float half=mix_iai_half();
        float offset=(mix_se.played&MIX_IAI_HIT)?mix_se.sweep_offset:0.f;
        float extent=age<5.f?(1.f+age)/6.f:1.f;
        float mid[3],axis[3];
        for(unsigned k=0;k<3;k++){
            mid[k]=center[k]+mix_se.line_axis[k]*(offset-(1.f-extent)*half);
            axis[k]=mix_se.line_axis[k]*(half*extent);
        }
        unsigned edge=mix_ribbon(a,mid,axis,age,11,30);
        if(edge&&(mix_se.played&MIX_IAI_HIT)){
            mix_se.hit_mask=edge==STD_ICE_EDGE?STD_THREAD_FIRST:edge;
            stock_body_emit(a,0x5900+mix_se.hit_mask,mix_se.hit,0);
        }
        if(age<8)std_show(a,157,center,mix_se.line_yaw*.0000958738f,0,0,(8-age)*(success?.14f:.09f));
        break;
    }
    }
}
