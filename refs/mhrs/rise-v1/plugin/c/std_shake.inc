/* Sunbreak Bank100 CameraVibration and PlayerHitAction2._CameraType.
 * One motion pulse plus one impact, in simulation frames. Keep the native
 * aim/orbit and translate both camera points, with a small lateral roll cue. */
typedef struct {float age,life,hz,x,y,roll,rollHz,rollLife;unsigned cubic;} StdPulse;
static struct {
    void *actor;
    unsigned area,bind,slot,played,sample;
    StdPulse clip,hit;
} shake_ls;
static void shake_reset(void *a){
    if(shake_ls.actor!=a||shake_ls.area!=byte(a,AREA))
        shake_ls=(__typeof__(shake_ls)){.actor=a,.area=byte(a,AREA)};
}
static void shake_frame(void *a){
    shake_reset(a);
    unsigned slot=rise_pad_slot(a);
    if(shake_ls.slot!=slot||shake_ls.bind!=rise_audio_generation){
        shake_ls.slot=slot;shake_ls.bind=rise_audio_generation;shake_ls.played=0;
    }
    if(shake_ls.played)return;
    float f=real(a,FRAME);
    unsigned mot,start;
    StdPulse q={.life=20,.hz=10,.rollHz=10,.rollLife=20};
    switch(slot){
    case 41:case 58:mot=109;start=30;q.y=.24f;break;
    case 46:mot=112;start=92;q.y=.08f;q.roll=.04f;break;
    case 28:mot=119;start=0;q.life=q.rollLife=16;q.y=.2f;q.roll=.2f;break;
    case 100:mot=122;start=0;q.life=16;q.y=.2f;break;
    case 23:mot=138;start=0;q.y=.08f;q.roll=.04f;break;
    case 57:mot=140;start=43;q.y=.24f;break;
    case 53:mot=159;start=44;q.x=.1f;q.y=.3f;q.hz=8;q.cubic=1;q.roll=.2f;q.rollHz=6;q.rollLife=40;break;
    case 214:mot=172;start=58;q.y=1.2f;q.hz=8;q.cubic=1;q.roll=.4f;break;
    default:return;
    }
    if(!(f>=start))return;
    shake_ls.played=1;
    if(start&&f>start+8.f)return;
    if(!q.roll)q.rollLife=0;
    shake_ls.clip=q;
    log_event("std_shake_frame",mot,slot,(unsigned)(f*100),sample_sequence);
}
static void shake_contact(void *a,void *attack,int hit,unsigned slot){
    int type=hit>=W_AIR_SPIRIT_HIT_FIRST&&hit<=W_AIR_SPIRIT_HIT_LAST?0:-1;
    switch(hit){
    case 84:case 101:case W_JUMP_SLASH_HIT:
    case W_SACRED_AUTO_HIT:case W_SACRED_UNCHARGED_HIT:case W_SACRED_FIRST_HIT:
    case W_SACRED_SECOND_HIT:case W_SACRED_THIRD_HIT:type=0;break;
    case 86:case W_DIVIDING_HIT:case W_TEMPERED_HIT:case W_SAKURA_FIRST:type=1;break;
    case 87:
        /* One brief stop accent on an accepted Iai blade hit. Keep GU's
         * own contact slowdown and leave all delayed hits shake-free. */
        if(world.move!=W_BIG||!world.counter_success)return;
        shake_reset(a);
        shake_ls.hit=(StdPulse){.life=8,.hz=12,.y=.43f};
        log_event("std_shake_hit",2,slot,hit,sample_sequence);
        return;
    case W_SERENE_HIT:type=2;break;
    case -1:
        switch(slot){
        case 38:case 39:case 44:case 45:case 94:case 96:case 97:case 98:case 28:case 29:case 100:case 289:type=0;break;
        case 40:if(real(a,FRAME)>=65.f)type=1;break;
        case 41:case 58:case 113:case 185:type=1;break;
        case 46:if(u16(attack,0x9c)==56)type=2;break;
        }
        break;
    }
    if(type<0)return;
    shake_reset(a);
    float amp=type==2?.46f:type==1?.27f:.12f;
    if(shake_ls.hit.age<4&&shake_ls.hit.y>amp)return;
    shake_ls.hit=(StdPulse){.life=10+3*type,.hz=10,.y=amp};
    log_event("std_shake_hit",type,slot,hit,sample_sequence);
}
static float shake_wave(float age,float life,float hz,unsigned cubic){
    if(!(life>age))return 0;
    float t=1-age/life;
    return world_sin(16384+(unsigned)(age*hz*(65536.f/60.f)))*(cubic?t*t*t:t);
}
static void shake_camera(void *cam){
    void *a=shake_ls.actor;
    if(!a||word(cam,0x85c)!=(uptr)a)return;
    StdPulse *c=&shake_ls.clip,*h=&shake_ls.hit;
    if(c->age>=c->life&&c->age>=c->rollLife&&h->age>=h->life)return;
    if(!local_guild(a)||byte(a,AREA)!=shake_ls.area||(short)u16(a,HP)<=0||u16(a,STATE)==64){
        shake_ls.actor=0;return;
    }
    float dt=real(a,0x1c);
    if(!(dt>0&&dt<=6))return;
    unsigned setting=gu_native_mod_settings_v1(WORLD_SETTINGS_READ,WORLD_IMPACT_SHAKE,0);
    if(!setting){*c=(StdPulse){0};*h=(StdPulse){0};return;}
    float gain=setting==1?.55f:setting==3?1.35f:1.f;
    float v=shake_wave(c->age,c->life,c->hz,c->cubic);
    float y=c->y*v,b=h->y*shake_wave(h->age,h->life,h->hz,0);
    if(harvest_abs(b)>harvest_abs(y))y=b;
    float x=c->x*v+.24f*c->roll*shake_wave(c->age,c->rollLife,c->rollHz,0);
    x*=gain;y*=gain;
    unsigned yaw=u16(cam,0x9e4);
    // GU magnitudes are tuned for the native view distance. No persistent tilt.
    float delta[3]={14*x*world_sin(yaw+16384),14*y,-14*x*world_sin(yaw)};
    _Alignas(16) float eye[4]={0},next[4]={0},aim[4]={0};
    for(unsigned k=0;k<3;k++){
        eye[k]=real(cam,0x40+4*k);next[k]=eye[k]+delta[k];aim[k]=real(cam,0x60+4*k)+delta[k];
    }
    if((x||y)&&!std_camera_wall(a,eye,next)&&!std_camera_wall(a,aim,next)){
        for(unsigned k=0;k<3;k++){
            set_real(cam,0x40+4*k,next[k]);set_real(cam,0x60+4*k,aim[k]);
        }
        if((!c->age&&c->life)||(!h->age&&h->life))log_event("std_shake_view",shake_ls.slot,word(eye,4),word(next,4),sample_sequence);
    }
    if(shake_ls.sample!=sample_sequence){
        shake_ls.sample=sample_sequence;
        c->age+=dt;h->age+=dt;
    }
}

