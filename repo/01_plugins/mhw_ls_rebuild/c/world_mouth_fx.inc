/* GU's effect spawn stores a world position. Keep the attachment in sheath
 * space and rebuild the quad relative to that spawn on every particle update. */
typedef struct {
    void *actor, *sheath;
    unsigned area, motion, traced;
    float start, local[3], origin[3];
} WMouthFlash;
static WMouthFlash world_mouth[2];
static void *world_mouth_resources[2];

static const float *world_sheath_pose(void *a, void **object)
{
    void *sheath=(void *)(uptr)word(a,0x23a4);
    if(!sheath || word(sheath,0x30)!=(u32)(uptr)a)return 0;
    *object=sheath;
    return (const float *)((uptr)sheath+0xb0);
}

static void world_mouth_begin(void *a,unsigned uid,float frame,const float *point)
{
    unsigned index=uid==0x3fd0;
    WMouthFlash *flash=world_mouth+index;
    *flash=(WMouthFlash){.actor=a,.area=byte(a,AREA),.motion=u16(a,MOTION),.start=frame};
    const float *m=world_sheath_pose(a,&flash->sheath);
    if(!m || !world_inverse(m,point,flash->local))flash->sheath=0;
    for(unsigned k=0;k<3;++k)flash->origin[k]=point[k];
    world_sfx_emit(a,point,uid);
}

static unsigned world_mouth_update(void *g,void *resource)
{
    unsigned blue=resource==world_mouth_resources[1];
    if(!blue && resource!=world_mouth_resources[0])return 0;
    WMouthFlash *flash=world_mouth+blue;
    void *a=(void *)(uptr)world_bound_actor;
    float center[3]={0},width=0,height=0;
    if(a && world_bound && flash->actor==a && flash->area==byte(a,AREA) &&
       flash->motion==u16(a,MOTION) && (int16_t)u16(a,HP)>0){
        float age=real(a,FRAME)-flash->start;
        float point[3];
        void *object=0;
        const float *m=world_sheath_pose(a,&object);
        unsigned have_point=0;
        if(m && object==flash->sheath){
            for(unsigned k=0;k<3;++k)
                point[k]=m[12+k]+m[k]*flash->local[0]+m[k+4]*flash->local[1]+m[k+8]*flash->local[2];
            have_point=1;
        }else have_point=world_joint47(a,point);
        if(have_point && age>=0){
            world_mouth_extent(blue,age,&width,&height);
            for(unsigned k=0;k<3;++k)center[k]=point[k]-flash->origin[k];
            if(!flash->traced && age>=2 && width>0){
                flash->traced=1;
                log_event("world_scabbard_follow",(u32)(uptr)a,blue,(u32)(age*100),(u32)((center[0]*center[0]+center[1]*center[1]+center[2]*center[2])*10));
            }
        }
    }
    /* Camera yaw is target-to-eye, positive pitch lowers the eye. Texture is
     * symmetric around its center, so both horizontal signs are equivalent. */
    unsigned yaw=world_mouth_yaw, pitch=world_mouth_pitch;
    float sy=world_sin(yaw),cy=world_sin(yaw+16384);
    float sp=world_sin(pitch),cp=world_sin(pitch+16384);
    float right[3]={cy,0,-sy}, up[3]={sy*sp,cp,cy*sp};
    for(void *p=(void *)(uptr)word(g,176);p;p=(void *)(uptr)word(p,4)){
        if(byte(p,125)!=2)continue;
        float *vertices=(float *)((uptr)p+u16(g,212));
        for(unsigned i=0;i<4;++i){
            float x=(i&1)?width:-width,y=(i&2)?height:-height;
            for(unsigned k=0;k<3;++k)vertices[4*i+k]=center[k]+x*right[k]+y*up[k];
        }
    }
    return 1;
}
