extern void ml_iai_line(const float *, unsigned);
static unsigned iai_axis,iai_rank,iai_area,iai_pattern;
static float iai_time;
static void iai_project(const float p[3],float q[4])
{
    float v[4];
    for(unsigned i=0;i<4;i++)v[i]=p[0]*mouth_view[i]+p[1]*mouth_view[4+i]+p[2]*mouth_view[8+i]+mouth_view[12+i];
    for(unsigned i=0;i<4;i++)q[i]=v[0]*mouth_proj[i]+v[1]*mouth_proj[4+i]+v[2]*mouth_proj[8+i]+v[3]*mouth_proj[12+i];
}
static int project_stroke(float endpoints[2][4],float args[12])
{
    /* Clip in homogeneous coordinates, retaining the original material coordinates.
       The wide margin lets a halo reach the viewport even when its axis is outside. */
    float lo=0.f,hi=1.f;
    float *a0=endpoints[0],*a1=endpoints[1];
    for(unsigned plane=0;plane<5;++plane){
        float v0,v1;
        if(!plane){v0=a0[3]-2.f;v1=a1[3]-2.f;}
        else{
            unsigned k=(plane-1)/2;
            float sign=(plane&1)?1.f:-1.f;
            v0=1.5f*a0[3]+sign*a0[k];v1=1.5f*a1[3]+sign*a1[k];
        }
        if(v0<0 && v1<0){return 0;}
        if((v0<0)!=(v1<0)){
            float t=v0/(v0-v1);
            if(v0<0 && t>lo)lo=t;
            if(v1<0 && t<hi)hi=t;
        }
    }
    if(hi<=lo){return 0;}
    for(unsigned i=0;i<2;i++){
        float t=i?hi:lo,depth=a0[3]+t*(a1[3]-a0[3]);
        args[3*i]=.5f+.5f*(a0[0]+t*(a1[0]-a0[0]))/depth;
        args[3*i+1]=.5f-.5f*(a0[1]+t*(a1[1]-a0[1]))/depth;
        args[3*i+2]=depth;
    }
    args[6]=lo;args[7]=hi;args[8]=mouth_proj[5]*.5f;
    return 1;
}
static void iai_draw_line(void *a)
{
    if(!iai_rank)return;
    float age=(world_elapsed-iai_time)*60.f;
    if(age<0||age>=67||iai_area!=byte(a,AREA)||world.actor!=(uptr)a||(int16_t)u16(a,HP)<=0){
        iai_rank=0;ml_iai_line(0,0);return;
    }
    if(mouth_camera_actor!=(uptr)a||sample_sequence-mouth_camera_sample>8)return;
    float grow=.32f+.68f*(age<2.f?age/2.f:1.f);
    
    float endpoints[2][4],dx=world_sin(iai_axis),dz=world_sin(iai_axis+16384);
    const float length_scale=1.15f;
    float reach=grow*length_scale;
    float extent[2]={reach*1040.f,-reach*(770.f+iai_rank*140.f)};
    for(unsigned side=0;side<2;side++){
        float along=extent[side];
        float p[3]={world_sfx_origin[0]+dx*along,world_sfx_origin[1]-.04f*along,world_sfx_origin[2]+dz*along};
        iai_project(p,endpoints[side]);
    }
    float args[12];
    if(!project_stroke(endpoints,args)){ml_iai_line(0,0);return;}
    args[9]=age;
    args[10]=extent[0]/(extent[0]-extent[1]);args[11]=(98.f*length_scale)/(extent[0]-extent[1]);
    ml_iai_line(args,iai_rank|(iai_pattern<<2));
}
