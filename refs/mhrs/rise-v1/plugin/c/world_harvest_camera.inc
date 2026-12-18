typedef struct {float x,y;} SilkPoint;
typedef struct {float eye[4],dir[3],up[3],right[3],xf,yf;} HarvestCamera;
static unsigned harvest_camera(HarvestCamera *v)
{
    void *mgr=(void *)(uptr)word((void *)main_base,0x184d750);
    void *cam=mgr?(void *)(uptr)word(mgr,0x54):0;
    if(!cam)return 0;
    float aspect=real(cam,0x38),fov=real(cam,0x3c),len=0;
    if(!(fov>1&&fov<170&&aspect>.1f))return 0;
    unsigned angle=(unsigned)(fov*65536.f/720.f);
    v->yf=.5f*world_sin(16384+angle)/world_sin(angle);v->xf=v->yf/aspect;
    for(unsigned k=0;k<3;++k){
        v->eye[k]=real(cam,0x40+4*k);v->dir[k]=real(cam,0x60+4*k)-v->eye[k];
        v->up[k]=real(cam,0x50+4*k);len+=v->dir[k]*v->dir[k];
    }
    v->eye[3]=0;
    if(!(len>1))return 0;
    len=harvest_sqrt(len);
    for(unsigned k=0;k<3;++k)v->dir[k]/=len;
    for(unsigned k=0;k<3;++k)v->right[k]=v->dir[(k+1)%3]*v->up[(k+2)%3]-v->dir[(k+2)%3]*v->up[(k+1)%3];
    return 1;
}
static SilkPoint harvest_project(const HarvestCamera *v,const float *p)
{
    float z=0,x=0,y=0;
    for(unsigned k=0;k<3;++k){
        float d=p[k]-v->eye[k];z+=d*v->dir[k];x+=d*v->right[k];y+=d*v->up[k];
    }
    if(z<=2)return (SilkPoint){-10000,-10000};
    return (SilkPoint){.5f+x*v->xf/z,.5f-y*v->yf/z};
}
