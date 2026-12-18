/* Local moving consumables. The native action still owns inventory, buffs,
 * event tables and transitions. Only this actor samples the procedural pose. */
typedef struct {float v[4];} SipQ;
typedef struct {u32 h[16],row[21][9];u32 key[21][126*4];} SipClip;
static SipClip sip_clips[2];
static SipQ sip_arm[21][77],sip_run[21][51];
static struct {
    void *actor; unsigned area,id,kind,part,b,rolling;
    float step,weight,pace,prev,dash;
    unsigned resume;
    unsigned gain,paid,last_hp;
} sip;
static unsigned sip_kind(unsigned i)
{
    switch(i){
    case 9: case 10: case 1716: case 1717: return 1;
    case 11:case 12:case 13:case 14:case 15:case 16:case 17:case 18:
    case 20:case 21:case 23:case 24:case 26:case 30:case 33:case 1729:return 2;
    case 19:case 22:case 27:case 28:case 29:case 54:case 272:case 273:
    case 303:case 304:case 305:case 363:case 1718:case 1724:return 3;
    case 31:case 32:case 1726:return 4;
    default:return 0;
    }
}
static float sip_unit(float t){return t<0?0:t>1?1:t;}
static float sip_curve(float t){t=sip_unit(t);return t*t*(3-2*t);}
static SipQ sip_blend(SipQ a,SipQ b,float t,unsigned rot)
{
    float dot=0;for(int i=0;i<4;i++)dot+=a.v[i]*b.v[i];
    float s=(rot&&dot<0)?-t:t;
    float n=0;
    for(int i=0;i<4;i++){a.v[i]=a.v[i]*(1-t)+b.v[i]*s;n+=a.v[i]*a.v[i];}
    if(rot){float f=1.5f-0.5f*n;f*=1.5f-0.5f*n*f*f;for(int i=0;i<4;i++)a.v[i]*=f;}
    return a;
}
/* Expand just the two local source poses once on entry, never per tick. */
static int sip_decode(const u32 *r,SipQ *out,unsigned count)
{
    unsigned c=r[0]&255,rot=((r[0]>>8)&255)==0;
    unsigned bytes=c==6?8:c==14?6:4;
    if(c!=5 && c!=6 && c!=11 && c!=12 && c!=14)return 0;
    const unsigned char *p=(void *)r[3];const float *lim=(void *)r[8];
    if(!p||!r[2]||r[2]>8192||(c!=6&&!lim))return 0;
    SipQ a={{0}},q={{0}};
    unsigned frame=0,last=0;
    for(unsigned off=0;off+bytes<=r[2];off+=bytes,p+=bytes){
        unsigned delta;
        if(c==6){
            unsigned long long w=*(const unsigned long long *)p;
            for(int j=0;j<4;j++)q.v[j]=((int)(((w>>(42-14*j))&16383u)^8192u)-8192)/4096.f;
            delta=w>>56;
        }else if(c==5){
            for(int j=0;j<3;j++)q.v[j]=lim[j+4]+((int)p[j]-8)*(lim[j]/240.f);
            delta=p[3];
        }else{
            const uint16_t *v=(const uint16_t *)p;
            if(c==14){
                unsigned x[4]={v[0]&2047,((v[0]>>11)<<6)|(v[1]&63),
                               ((v[1]>>6)<<1)|(v[2]&1),(v[2]>>1)&2047};
                for(int j=0;j<4;j++)q.v[j]=lim[j+4]+((int)x[j]-8)*(lim[j]/2032.f);
                delta=v[2]>>12;
            }else{
                unsigned w=*(const u32 *)p;
                for(int j=0;j<4;j++)q.v[j]=lim[j+4];
                q.v[c-11]+=((int)(w&16383)-8)*(lim[c-11]/16368.f);
                q.v[3]+=((int)((w>>14)&16383)-8)*(lim[3]/16368.f);
                delta=w>>28;
            }
        }
        if(!off)out[0]=q;
        else for(unsigned f=last+1;f<=frame&&f<count;f++)out[f]=sip_blend(a,q,(float)(f-last)/(frame-last),rot);
        if(frame>=count-1)return 1;
        if(!delta){for(unsigned f=frame+1;f<count;f++)out[f]=q;return 1;}
        a=q;last=frame;frame+=delta;
    }
    return 0;
}
static SipQ sip_at(SipQ *q,float f,unsigned rot)
{
    unsigned n=(unsigned)f;return sip_blend(q[n],q[n+1],f-n,rot);
}
static SipQ sip_mul(SipQ a,SipQ b)
{
    SipQ q;float w=a.v[3]*b.v[3];
    for(int i=0;i<3;i++){
        int j=(i+1)%3,k=(i+2)%3;
        q.v[i]=a.v[3]*b.v[i]+a.v[i]*b.v[3]+a.v[j]*b.v[k]-a.v[k]*b.v[j];
        w-=a.v[i]*b.v[i];
    }
    q.v[3]=w;return q;
}
/* Hand-keyed upper-body poses from the supplied side-view take. Times are
 * 60 Hz reference ticks, with independent clocks for the GU item events. */
typedef struct {
    float frame;
    float body[4];     /* twist, chest pitch, neck pitch, head pitch */
    float upper[3];    /* upper arm rotation vector, in degrees */
    float elbow;
    float wrist[3];
} SipPose;

static const SipPose drink_keys[] = {
    {  0,{ 15,15,20,  0},{ 15,  7,-55}, -72,{-20, 18, 0}},
    { 10,{ 38,16,24, -2},{ 31,  5,-51},-122,{-44, 36,-4}},
    { 19,{ 36,13,20, -8},{ -7,-19,-24},-119,{-48, 24, 1}},
    { 26,{ 32,12,18,-10},{-22,-26,-23},-101,{-50,  7,14}},
    { 37,{ 32,13,19,-11},{-25,-25,-29}, -92,{-31, 13,12}},
    { 50,{ 32,16,25,-14},{ -8,-23,-42},-119,{-29, 18, 7}},
    { 59,{ 31,16,27,-19},{ -2,-24,-41},-129,{-22, 20, 8}},
    { 68,{ 31,14,16,-27},{-11,-30,-35},-132,{-24, 12,10}},
    { 81,{ 31,15,22,-18},{ -8,-28,-39},-129,{-25, 16,10}},
    { 92,{ 32,14,17,-24},{-13,-30,-34},-132,{-24, 11,11}},
    {103,{ 32,14,11,-30},{-17,-32,-30},-134,{-22,  8,12}},
    {117,{ 32,15,23,-20},{ -7,-28,-36},-130,{-25, 12,10}},
    {132,{ 31,13, 8,-41},{-26,-34,-25},-126,{-14,  1,14}},
    {148,{ 31,12,-2,-49},{-34,-35,-20},-123,{-10, -2,16}},
    {162,{ 31,14, 1,-46},{-30,-35,-23},-124,{-11,  0,16}},
    {178,{ 32,19,25,-34},{-13,-34,-29},-125,{-15,  1,16}},
    {190,{ 32,15,12,-40},{-26,-35,-24},-124,{-10, -2,17}},
    {211,{ 32, 6,-6,-52},{-43,-34,-15},-117,{ -4, -9,22}},
    {233,{ 32, 5,-8,-54},{-45,-33,-12},-116,{ -3,-10,23}},
    {244,{ 32, 5,-8,-55},{-46,-33,-11},-116,{ -3,-10,23}},
    {251,{ 23, 8,-6,-47},{-37,-22, -5},-103,{-10, -5,16}},
    {259,{  9,12, 0,-33},{-25,  8,-12}, -62,{-26,  0,12}},
    {270,{ 10,18,18,-32},{  1, 18,-43}, -54,{-23, 11, 8}},
    {287,{ 12,12,25, -9},{ 15,  6,-54}, -50,{-10,  9, 3}},
    {323,{ 12,11,21,-12},{ 14,  6,-53}, -44,{-10,  7, 1}}
};
static const SipPose bite_keys[] = {
    {  0,{ 18,11,20, -2},{ 12, 12,-59}, -75,{-16, 23,  0}},
    { 11,{ 33,10,17,-10},{ 31, 11,-55},-113,{-29, 46,-10}},
    { 20,{ 23, 7,11,-20},{  5,-11,-26},-105,{-27, 35, -5}},
    { 32,{ 20, 6, 4,-23},{-43,-16,-34}, -80,{-38, 10,  2}},
    { 40,{ 22, 9, 9,-19},{-31,-15,-26}, -89,{-37,  3,  4}},
    { 48,{ 22,12,18,-24},{-20,-19,-29},-116,{-31, -3,  6}},
    { 58,{ 22, 8, 7,-34},{-10,-32,-47},-135,{-42, 12,  3}},
    { 66,{ 22, 7, 2,-33},{-16,-30,-44},-133,{-39, 11,  3}},
    { 73,{ 20, 7, 4,-29},{-31,-13,-34},-112,{-31,  9,  2}},
    { 80,{ 21, 9,13,-21},{-48,  3,-34},-102,{-37,  3,  1}},
    { 91,{ 21,12,24,-23},{-43,  0,-42},-108,{-32,  1,  3}},
    { 97,{ 22,11,15,-25},{-44,  1,-43},-109,{-33,  1,  5}},
    {113,{ 23,14,21,-11},{-36, -3,-43}, -54,{-27,  3, 10}},
    {127,{ 22,13,14,-20},{  3,  7,-58}, -53,{-17,  7,  3}},
    {164,{ 21,12,15,-21},{ 10,  8,-55}, -43,{-13,  6,  2}}
};
static SipQ sip_rotation(float x,float y,float z)
{
    const float half_degree=0.00872664626f;
    x*=half_degree;y*=half_degree;z*=half_degree;
    float q=x*x+y*y+z*z;
    float a=1.f-q/6.f+q*q/120.f-q*q*q/5040.f;
    return (SipQ){{x*a,y*a,z*a,1.f-q*.5f+q*q/24.f-q*q*q/720.f+q*q*q*q/40320.f}};
}
static SipQ sip_target(const SipPose *p,unsigned bone,float tilt)
{
    switch(bone){
    case 1:return sip_rotation(3.f-4.f*tilt,p->body[0],-2.f);
    case 2:return sip_rotation(p->body[1]-6.f*(1.f-sip.dash),3.f*(1.f-tilt),0);
    case 3:return sip_rotation(p->body[2],6.f-4.f*tilt,0);
    case 4:return sip_rotation(p->body[3],2,-4);
    case 5:return sip_rotation(-8.f-12.f*tilt,-6.f-9.f*tilt,2.f+14.f*tilt);
    case 6:return sip_rotation(p->upper[0],p->upper[1],p->upper[2]);
    case 7:return sip_rotation(0,p->elbow,0);
    default:return sip_rotation(p->wrist[0],p->wrist[1],p->wrist[2]);
    }
}
static SipQ sip_wipe(unsigned bone,float phase)
{
    float across=sip_curve((phase-.18f)/.38f);
    float out=sip_curve((phase-.56f)/.34f);
    switch(bone){
    case 9:return sip_rotation(-19.f+11.f*out,18.f-23.f*out,-12.f);
    case 10:return sip_rotation(-9.f+22.f*out,48.f+19.f*across-55.f*out,40.f-28.f*across+6.f*out);
    case 11:return sip_rotation(0,92.f+28.f*across-8.f*out,0);
    default:return sip_rotation(18.f+7.f*across,-9.f,7.f);
    }
}
static float sip_duration(unsigned part)
{
    if(sip.kind==3)return part?68.f:97.f;
    if(sip.kind==4)return part?45.f:46.f;
    if(sip.kind==2)return part?79.f:244.f;
    return part?262.f:61.f;
}
static float sip_rate(unsigned part)
{
    return (part?124.f:76.f)/sip_duration(part);
}
static void sip_pose(unsigned part,unsigned frame,float step,float walk)
{
    SipClip *clip=sip_clips+part;
    unsigned more=frame+1<clip->h[2];
    float t=frame/(float)(clip->h[2]-1);
    unsigned quick=sip.kind>=3;
    float f=(part?sip_duration(0):0.f)+t*sip_duration(part);
    if(sip.kind==4)f*=165.f/91.f;
    const SipPose *keys=quick?bite_keys:drink_keys;
    unsigned count=quick?sizeof(bite_keys)/sizeof(*keys):sizeof(drink_keys)/sizeof(*keys);
    unsigned index=0;
    while(index+2<count && keys[index+1].frame<f)++index;
    const SipPose *first=keys+index,*last=first+1;
    float u=sip_unit((f-first->frame)/(last->frame-first->frame));
    u=.55f*u+.45f*sip_curve(u);
    float end=f-(quick?97.f:244.f);
    float left=sip_curve(f/10.f)*(1.f-sip_curve((end-14.f)/(quick?15.f:22.f)));
    float body=sip_curve(f/12.f)*(1.f-sip_curve((end-42.f)/(quick?25.f:35.f)));
    float wipe=sip_unit((end-(quick?3.f:5.f))/(quick?60.f:54.f));
    float right=sip_curve(wipe/.31f)*(1.f-sip_curve((wipe-.69f)/.31f));
    float tilt=quick?.26f*sip_curve((f-20.f)/30.f):sip_curve((f-49.f)/155.f);
    for(unsigned j=1;j<21;j++){
        u32 *row=clip->row[j];
        unsigned bone=row[0]>>24,rot=((row[0]>>8)&255)==0;
        SipQ gait=sip_at(sip_run[j],step,rot);
        float stride=walk*(.82f+.18f*sip.dash);
        SipQ q=sip_blend(sip_arm[j][0],gait,stride,rot);
        if(bone>=1 && bone<=8){
            SipQ pose=sip_blend(sip_target(first,bone,tilt),sip_target(last,bone,tilt),u,1);
            if(bone==1){
                SipQ hip=sip_at(sip_run[1],step,1);
                hip.v[3]=-hip.v[3];
                pose=sip_blend(pose,sip_mul(hip,sip_mul(sip_arm[1][0],pose)),.8f*stride,1);
            }
            q=sip_blend(q,pose,bone<=4?body:left,1);
        }else if(bone>=9&&bone<=12&&right>0){
            q=sip_blend(q,sip_wipe(bone,wipe),right,1);
        }
        if(rot){
            unsigned long long w=(unsigned long long)more<<56;
            for(int k=0;k<4;k++)w|=(unsigned long long)((int)(q.v[k]*4096.f)&16383)<<(42-14*k);
            clip->key[j][2*frame]=(u32)w;clip->key[j][2*frame+1]=w>>32;
        }else{
            for(int k=0;k<3;k++)set_real(clip->key[j],frame*16+4*k,q.v[k]);
            clip->key[j][4*frame+3]=more;
        }
    }
}
static u32 *sip_bank(void *a,unsigned n)
{
    void *res=(void *)word(a,0xf04+4*n);
    u32 *bank=res?(u32 *)word(res,0x64):0;
    return bank&&bank[0]==0x00544d4c?bank:0;
}
static unsigned sip_active(void *a)
{
    if(a!=sip.actor||byte(a,AREA)!=sip.area||u16(a,STATE)!=1||u16(a,9504)!=sip.id||
       (byte(a,DRAWN)&1)||(word(a,AIR)&0x400)||(int16_t)u16(a,HP)<=0)return 0;
    return u16(a,ACTION)==(sip.part?87:85)&&u16(a,MOTION)==0x530+sip.part;
}
static unsigned sip_transition(void *a)
{
    return sip.actor==a && sip.area==byte(a,AREA)&&u16(a,STATE)==1 &&
        (u16(a,ACTION)==85||u16(a,ACTION)==87)&&u16(a,9504)==sip.id;
}
static void sip_settle(void *a)
{
    unsigned before=sip.last_hp, now=u16(a,HP);
    if(sip.kind==1&&!sip.gain&&before&&now>before+1&&now<=u16(a,HP+2)&&now-before<=150){
        sip.gain=now-before;sip.paid=(sip.gain+5)/6;
        *(uint16_t *)((uptr)a+HP)=before+sip.paid;
        log_event("sip_gain",before,now,sip.paid,u16(a,HP+2));
    }
}
static uptr sip_bind(void *a,unsigned motion,unsigned flags,float blend,float start,float speed)
{
    unsigned part=motion-2006,id=u16(a,9504),kind=sip_kind(id);
    u32 *bank=sip_bank(a,2),*gait=sip_bank(a,0),*weapon=sip_bank(a,5);
    if(part)sip_settle(a);
    sip.actor=0;
    if(!kind || !bank||!gait||u16(bank,6)<8||u16(gait,6)<5)goto stock;
    /* co_0[3] is a one-shot lead-in. Slot 4 closes on the same foot. */
    u32 *h=(u32 *)bank[8+part],*run=(u32 *)gait[6];
    if(!h||!run||h[1]!=21||run[1]!=21||h[2]!=(part?125:77)||run[2]!=51||run[3]!=0)goto stock;
    SipClip *clip=sip_clips+part;
    if(!weapon||u16(weapon,6)<50||(weapon[50+part]&&weapon[50+part]!=(u32)clip->h))goto stock;
    for(unsigned k=0;k<16;k++)clip->h[k]=h[k];
    clip->h[0]=(u32)clip->row;
    for(unsigned j=0;j<21;j++){
        u32 *src=(u32 *)h[0]+j*9,*r=clip->row[j],*walk=(u32 *)run[0]+j*9;
        for(unsigned k=0;k<9;k++)r[k]=src[k];
        if(!j)continue;
        if((src[0]>>8)!=(walk[0]>>8))goto stock;
        if(!part&&(!sip_decode(src,sip_arm[j],77)||!sip_decode(walk,sip_run[j],51)))goto stock;
        unsigned rot=((r[0]>>8)&255)==0;
        r[0]=(r[0]&~255u)|(rot?6:3);r[2]=h[2]*(rot?8:16);r[3]=(u32)clip->key[j];r[8]=0;
    }
    if(!part){
        sip.area=byte(a,AREA);sip.id=id;sip.kind=kind;
        unsigned m=u16(a,MOTION);
        float phase=real(a,FRAME);
        sip.step=m==4&&phase>=0&&phase<50?phase:
                 m==3&&phase>=0&&phase<28?22.f+phase:0;
        sip.resume=0;
        sip.weight=(m==3||m==4||m==FLEE_MOTION)&&u16(a,0x1410)>=50&&u16(a,0x1410)<=128?1.f:0.f;
        void *pad=world_pad_slot();
        sip.dash=pad&&(word(pad,0x1d0)&PAD_RUN)?sip.weight:0.f;
        sip.pace=3.9f*sip.weight+2.f*sip.dash;
        sip.gain=sip.paid=0;
        sip.b=held&ML_B;sip.rolling=0;sip.last_hp=u16(a,HP);
    }
    sip.actor=a;sip.part=part;sip.prev=-1;
    for(unsigned f=0;f<h[2];f++)sip_pose(part,f,sip.step,sip.weight);
    /* GU resolves the motion again during evaluation. Reserve two unused
       weapon slots, leave the common table (including other hunters) intact. */
    weapon[50+part]=(u32)clip->h;
    uptr result=original_layer(a,0,5048+part,flags|0x81u,part?3.f:6.f,start,speed);
    log_event("sip_bind",id,motion,u16(a,MOTION),u16(a,ACTION));
    return result;
stock:
    log_event("sip_stock",id,motion,(u32)bank,(u32)gait);
    return original_layer(a,0,motion,flags,blend,start,speed);
}
static void sip_floor(void *a)
{
    if(!sip_active(a)||sip.prev==real(a,FRAME))return;
    sip.prev=real(a,FRAME);
    float dt=real(a,0x1c);
    if(!(dt>0&&dt<=4))return;
    unsigned yaw=u16(a,HEADING);
    float advance=sip.pace*dt;
    set_real(a,0x40,real(a,0x40)+world_sin(yaw)*advance);
    set_real(a,0x48,real(a,0x48)+world_sin(yaw+16384)*advance);
}
static void sip_tick(void *a,MLObservation *o)
{
    if(sip.part&&o->animation_frame<=2.f)sip_settle(a);
    unsigned b=held&ML_B;
    sip.rolling=b&&!sip.b;sip.b=b;
    void *pad=world_pad_slot();
    float dt=o->simulation_delta;
    if(!(dt>0&&dt<=4))return;
    unsigned move=o->magnitude>=50;
    if(move){
        int turn=(int16_t)(o->input_heading-o->heading),limit=(int)(1500.f*dt);
        unsigned yaw=(o->heading+(turn>limit?limit:turn< -limit?-limit:turn))&65535;
        put(a,HEADING,yaw);put(a,TARGET,yaw);
    }
    float fast=move&&pad&&(word(pad,0x1d0)&PAD_RUN)?1.f:0.f;
    float change=sip_unit(dt*.18f);
    sip.weight+=((float)move-sip.weight)*change;
    sip.dash+=(fast-sip.dash)*change;
    sip.pace=3.9f*sip.weight+2.f*sip.dash;
    /* Reference has one complete running stride per ~50 ticks. Keep
       this clock independent of either item's hand / effect timing. */
    float cadence=.81f*sip.weight+.19f*sip.dash;
    sip.step+=cadence*dt;
    while(sip.step>=50.f)sip.step-=50.f;
    float speed=sip_rate(sip.part);
    set_real(a,0x50c,speed);set_real(a,0x14b0,speed);
    float frame=o->animation_frame;
    if(frame>=0&&frame<125){
        unsigned f0=(unsigned)frame;
        float step=sip.step-(frame-f0)*cadence/speed;
        if(step<0)step+=50.f;
        if(step>=50)step=0;
        for(unsigned f=f0;f<=f0+(unsigned)(speed*dt+2.f)&&f<sip_clips[sip.part].h[2];f++){
            sip_pose(sip.part,f,step,sip.weight);
            step+=cadence/speed;if(step>=50)step-=50;
        }
    }
    if(sip.part&&sip.gain>sip.paid){
        unsigned goal=(unsigned)(sip.gain*sip_unit(.16f+.84f*frame/86.f));
        if(goal>sip.paid){
            unsigned hp=u16(a,HP),max=u16(a,HP+2);
            if(hp<max&&max<=255){
                hp+=goal-sip.paid;*(uint16_t *)((uptr)a+HP)=hp>max?max:hp;
            }
            sip.paid=goal;
        }
    }
}
static u32 sip_update(void *a,u32 b,u32 c,u32 d,NativeCall orig,MLObservation *o)
{
    sip_tick(a,o);
    if(sip.rolling && (o->animation_frame>=5.f*sip_rate(0)||sip.part)){
        unsigned yaw=o->magnitude>=50?o->input_heading:o->heading;
        put(a,HEADING,yaw);put(a,TARGET,yaw);
        ++submitting;virtual_request(a,1,6,12);--submitting;
        if(!sip_active(a)){sip.actor=0;return 0;}
    }
    if(!sip.part&&u16(a,ACTION)==85)sip.last_hp=u16(a,HP);
    if(sip.part&&o->animation_frame>=115.f&&o->magnitude>=50&&sip.weight>.55f)sip.resume=5;
    u32 result=orig(a,b,c,d);
    if(!sip_transition(a)){sip.actor=0;return result;}
    if(u16(a,ACTION)==87&&(!sip.part||o->animation_frame<=2.f))sip_settle(a);
    return result;
}
