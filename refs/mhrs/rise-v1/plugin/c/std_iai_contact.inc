/* Scoped to GU's live, transformed shapes for one monster query only.
 * Do not touch resource tables, counter acceptance, attack IDs or hit times. */
static WFollow std_iai_anchor;
static int mix_follow_point(void *actor,const WFollow *q,float p[3])
{
    if(!q->live||q->area!=byte(actor,AREA)||world_elapsed-q->age>1.8f)return 0;
    void *target=world_monster(q->uid);
    if(!target||(uptr)target!=q->target||byte(target,AREA)!=q->area)return 0;
    const float *m=q->local?world_bone(target,q->bone):world_raw_bone(target,(unsigned)q->bone);
    if(!m)return 0;
    float length=0;
    for(unsigned k=0;k<3;++k){
        p[k]=m[12+k]+(q->local?m[k]*q->point[0]+m[4+k]*q->point[1]+m[8+k]*q->point[2]:q->point[k]);
        float v=p[k]-real(actor,0x40+4*k);
        length+=v*v;
    }
    return length<1800.f*1800.f;
}
/* Sample only position during the dash. No collision before the stock F18.
 * Extend the near end of the active blade over the last bit of travel. */
static struct {void *a;unsigned bind,area;float x,z;} iai_path;
static void std_iai_path(void *a,float f){
    if(f>=10&&f<14)iai_path=(__typeof__(iai_path)){a,bind_generation,byte(a,AREA),real(a,0x40),real(a,0x48)};
}
static u32 std_iai_query(void *manager,void *attack,void *target,unsigned own){
    if(manager!=std_shape_manager||!world.actor)return world_original_monster_query(manager,attack,target);
    unsigned blade=own&&world.move==W_BIG&&(world.counter_success||world_counter_seen);
    unsigned tier=0,index=0;
    unsigned chase=!own&&(word(attack,0x30)&0x08000000u)&&byte(attack,0x10)==2&&rise_contact_shell(attack,&tier,&index)==RISE_IAI_SHELL;
    if(!blade&&!chase)return world_original_monster_query(manager,attack,target);
    void *res=(void *)(uptr)word(attack,0x84);
    void *group=res?((void *(*)(void *,unsigned))(*(uptr **)res)[0x44/4])(res,word(attack,0x88)):0;
    unsigned n=group?word(group,4):0,first=word(attack,0x1c);
    if(!n||n>8||first>=64||n>64-first)return world_original_monster_query(manager,attack,target);
    float old[8],back[2]={0},saved[8][2];
    unsigned endpoint[8]={0};
    void *a=(void *)(uptr)world.actor;
    if(blade&&iai_path.a==a&&iai_path.bind==bind_generation&&iai_path.area==byte(a,AREA)){
        float f=real(a,FRAME),x=iai_path.x-real(a,0x40),z=iai_path.z-real(a,0x48);
        float length2=x*x+z*z;
        if(f>=17&&f<24&&length2>1&&length2<360*360){
            float gain=(24-f)/5;
            if(gain>1)gain=1;
            while(length2*gain*gain>150*150)gain*=.9f;
            back[0]=x*gain;back[1]=z*gain;
        }
    }
    unsigned changed=0;
    for(unsigned j=0;j<n;j++){
        void *r=(void *)((uptr)manager+0x2030+32*(first+j));
        float radius=real(r,4);
        if(byte(r,0)<1||byte(r,0)>3||!(radius>0&&radius<=250))continue;
        old[j]=radius;
        if((back[0]||back[1])&&(byte(r,0)!=1||(n>1&&!j))){
            unsigned off=8;
            if(byte(r,0)!=1&&(real(r,20)-real(r,8))*back[0]+(real(r,28)-real(r,16))*back[1]>0)off=20;
            endpoint[j]=off;
            for(unsigned k=0;k<2;k++){
                saved[j][k]=real(r,off+8*k);
                set_real(r,off+8*k,saved[j][k]+back[k]);
            }
        }
        changed|=1u<<j;
        set_real(r,4,radius+(blade?26.f:16.f));
    }
    u32 result=world_original_monster_query(manager,attack,target);
    for(unsigned j=0;j<n;j++)if(changed&(1u<<j)){
        unsigned base=0x2030+32*(first+j);
        set_real(manager,base+4,old[j]);
        if(endpoint[j])for(unsigned k=0;k<2;k++)set_real(manager,base+endpoint[j]+8*k,saved[j][k]);
    }
    if(changed&&byte(attack,0xb4)==1&&word(attack,0xb0)==(uptr)target)
        log_event("std_iai_query",blade,index,changed,u16(attack,0x34));
    return result;
}
static void std_iai_center(void *actor,float *p){
    WFollow *q=&std_iai_anchor;
    if(!q->live||q->area!=byte(actor,AREA)||world_elapsed-q->age>1.2f)return;
    void *target=world_monster(q->uid);
    if(!target||(uptr)target!=q->target||byte(target,AREA)!=q->area)return;
    const float *m=world_bone(target,q->bone);
    if(!m)return;
    float d[3],dist=0;
    for(unsigned k=0;k<3;k++){
        d[k]=m[k]*q->point[0]+m[4+k]*q->point[1]+m[8+k]*q->point[2]+m[12+k]-p[k];
        dist+=d[k]*d[k];
    }
    if(!(dist<1800.f*1800.f))return;
    // Keep a little of the forward dash in the sweep, then detach at F57.
    p[0]+=.90f*d[0];p[2]+=.90f*d[2];p[1]+=.74f*d[1];
}
