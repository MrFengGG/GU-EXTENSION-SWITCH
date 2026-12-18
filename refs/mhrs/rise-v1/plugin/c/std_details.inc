/* Optional standard detail layer, from the user's 60 Hz training clips.
   Private request slots 184..199. All emitters live for one presentation tick. */
static float detail_pulse(float age,float peak,float end){
    if(age<0||age>=end)return 0;
    return age<peak?(.5f+age)/(peak+.5f):(end-age)/(end-peak);
}
static void detail_sparks(void *a,const float *center,unsigned tone,float yaw,float f,float power){
    if(center&&power>.08f&&tone<=5)
        std_show(a,184+tone,center,yaw+.065f*f,0,.08f*world_sin((unsigned)(f*960)),power);
}
static void detail_wire(void *a,unsigned slot,float points[][3]){
    for(unsigned j=0;j<13;j++)for(unsigned k=0;k<3;k++)
        sv.detail.threads[slot][j][k]=points[j][k];
    stock_body_emit(a,0x5900+194+slot,points[0],0);
}
static void detail_wires(void *a,float f,unsigned source){
    float line[13][3];
    if(source==W_TEMPERED&&f>=5&&f<58&&sv.coil_size>1){
        /* A fine chase filament winds behind the original insect. */
        float gain=detail_pulse(f-5,23,55);
        for(unsigned j=0;j<13;j++){
            unsigned angle=j*3600+(unsigned)(f*1350);
            float lift=gain*(3+j*.95f);
            for(unsigned k=0;k<3;k++)
                line[j][k]=sv.paths[0][j][k]+lift*world_sin(angle+21845*k);
        }
        detail_wire(a,0,line);
        if(f>=31&&f<55)detail_sparks(a,sv.coil[0],5,0,f,.56f*detail_pulse(f-31,6,24));
    }
    /* Release individual segments of the original web into the strike plane.
       Stagger the strands so the blade stays readable through the centre. */
    if(source!=W_SERENE_STRIKE||f>=58)return;
    float sn=world_sin(sv.heading),cs=world_sin(sv.heading+16384);
    for(unsigned ix=0;ix<4;ix++){
        float age=f-ix*3;
        if(age<0||age>=46)continue;
        float t=age/46,fade=1-t;
        const float (*rail)[3]=moon_rails[ix%3][ix/2];
        for(unsigned j=0;j<13;j++){
            float u=(ix&1?12-j:j)/12.f;
            float step=1+6*t+8*u*fade;
            unsigned i=(unsigned)step;
            float v[3];
            for(unsigned k=0;k<3;k++)v[k]=rail[i][k]+(step-i)*(rail[i+1][k]-rail[i][k]);
            float x=v[0]+(ix&1?1:-1)*t*(140+60*u);
            float y=v[1]+(ix<2?75:-46)*t+24*u*(1-u);
            float z=v[2]+t*90;
            line[j][0]=sv.anchor[0]+cs*x+sn*z;
            line[j][1]=sv.anchor[1]+y;
            line[j][2]=sv.anchor[2]+cs*z-sn*x;
        }
        detail_wire(a,ix,line);
        if(ix==0&&age<38)detail_sparks(a,line[6],5,0,f,.61f*detail_pulse(age,12,38));
    }
}
static void detail_echo(void *a,float f,float yaw,const float *center){
    __typeof__(sv.detail) *d=&sv.detail;
    unsigned tag=d->drawn;
    if(tag){
        if((d->tag&255)!=tag){
            d->tag=(sv.serial<<8)|tag;
            d->life=0;d->peak=0;d->age=0;
        }
        ++d->age;
        if(std_spirit_tag(tag)){
            float t=detail_pulse(d->age,7,34);
            detail_sparks(a,center,3,yaw,f,.48f+.6f*t);
#ifdef STD_GU_LINE
            d->span=tag==1?16:tag==32?13:9;
            d->life=d->span;
            return;
#endif
        }
        /* Retain the longest valid arc. Capturing the last recovery sample
           instead leaves a short hook that tracks the wrist after the cut. */
        if(sv.count<3)return;
        float length=0;
        for(unsigned j=1;j<sv.count;j++){
            const float *v=sv.tip[j],*u=sv.tip[j-1];
            length+=std_length(v[0]-u[0],v[1]-u[1],v[2]-u[2]);
        }
        if(length>94&&length<1200&&length>d->peak){
            d->peak=length;
            d->hue=tag==40||tag==39?1:sv.tier;
            d->span=tag==1?16:tag==40?17:tag==5||tag==32?13:9;
            const float (*arc)[3]=std_tip_curve(33,1);
            for(unsigned j=0;j<33;j++)for(unsigned k=0;k<3;k++)d->arc[j][k]=arc[j][k];
            d->life=d->span;
        }else if(d->life&&length<.48f*d->peak&&d->hue<4){
            /* Bring the held trace in under the thinning end of the sweep. */
            stock_body_emit(a,0x5900+190+d->hue,d->arc[0],0);
        }
    }else if(d->life){
        unsigned prev=d->tag&255;
        if(std_spirit_tag(prev)&&!sv.paid){d->life=0;return;}
        if(d->life==d->span)log_event("std_afterglow",prev,d->hue,d->span,(unsigned)f);
        if(std_spirit_tag(prev))detail_sparks(a,center,3,yaw,f,.51f*d->life/d->span);
        --d->life;
#ifdef STD_GU_LINE
        if(std_spirit_tag(prev))return;
#endif
        if(d->life&&d->hue<4)stock_body_emit(a,0x5900+190+d->hue,d->arc[0],0);
    }
}
static void std_details(void *a,const float *b,const float *cog,float f,float yaw,int active){
    if(!cog||(!active&&u16(a,STATE)!=16)){sv.detail.life=0;return;}
    const float *chest=world_bone(a,3);
    const float *center=chest?chest+12:cog+12;
    detail_echo(a,f,yaw,center);
    if(!active)return;
    const float *guard=b?b+12:center;
    unsigned src=world.source;
    if(world.move==W_SILK){
        if(src==W_TEMPERED){
#ifndef STD_AURA
            detail_sparks(a,center,4,yaw,f,1.15f*detail_pulse(f,7,31));
            if(world.counter_success||world_counter_seen)
#ifdef STD_SHARED_SPIRIT
                std_counter_body(a,f,34);
#else
                detail_sparks(a,center,3,yaw,f,detail_pulse(f-34,6,32));
#endif
#endif
        }else if(src==W_SERENE_STRIKE)
#ifdef STD_SHARED_SPIRIT
                std_counter_body(a,f,18);
#else
                detail_sparks(a,center,3,yaw,f,1.05f*detail_pulse(f-18,6,34));
#endif
        else return;
        detail_wires(a,f,src);
    }else if(world.move==W_FORESIGHT&&world.foresight_gauge){
#ifdef STD_VEIL
        if(!sv.aura_started&&f<8){sv.aura_started=1;sb_begin(a,300);}
#else
        detail_sparks(a,center,4,yaw,f,1.16f*detail_pulse(f,5,37));
#endif
    }else if(world.move==W_SHEATHE){
#ifndef STD_AURA
        float t=f-(world.slot==WORLD_IAI_SHEATHE_FAST_SLOT?29:65);
        if(t>=0&&t<11)std_show(a,198,guard,yaw,0,.06f,1.15f*detail_pulse(t,3,11));
#endif
    }else if(world.move==W_SACRED){
        if(src==W_SACRED_CLOSE){
            sv.detail.charged=0;
#ifndef STD_VEIL
            detail_sparks(a,center,4,yaw,f,detail_pulse(f,9,49));
#endif
        }else if(src==W_SACRED_AUTO||src==W_SACRED_MANUAL){
            detail_sparks(a,center,4,yaw,f,.89f*detail_pulse(f,3,20));
            if(src==W_SACRED_AUTO||world.counter_success||world_counter_seen)
#ifdef STD_SHARED_SPIRIT
                std_counter_body(a,f,12);
#else
                detail_sparks(a,center,3,yaw,f,.95f*detail_pulse(f-12,6,29));
#endif
        }else if(src==W_SACRED_CHARGE||src==W_SACRED_CHARGE_LOOP||w_sacred_is_step(src)){
            unsigned level=world.sacred_charge;
            if(level&&level<=3){
                if(level!=sv.detail.charged){sv.detail.charged=level;sv.detail.age=0;}
                float pulse=detail_pulse(sv.detail.age,5,21);
                if(sv.detail.age<22)sv.detail.age++;
#ifndef STD_SHARED_SPIRIT
                detail_sparks(a,guard,level,yaw,f,.48f+.41f*pulse);
#endif
                if(pulse>.05f)std_show(a,level==3?199:198,guard,yaw,0,.2f,pulse*.72f);
            }
        }else sv.detail.charged=0;
    }
}
