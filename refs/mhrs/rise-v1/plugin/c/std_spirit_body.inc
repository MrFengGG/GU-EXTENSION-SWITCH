/* LongSword.motfsm2: the paid attack owns one 150/100 event, not one
   per contact. The body and L wrist tracks use the EPV 100 keys already
   present in the ordinary bank. The gameplay code owns all meter changes. */
static void std_spirit_body(void *a,unsigned motion,unsigned act,float f){
    if(!sv.paid||sv.aura_started||u16(a,STATE)!=16||!iai_handle)return;
    unsigned raw=*(const uint16_t *)((uptr)a+MOTION);
    float start=0;
    if(raw>=0x560&&raw<=0x562)motion=raw==0x560?0x599:raw==0x561?0x59b:0x59d;
    if(w_rise_air_landing(act,motion))return;
    if(act==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion)){
        start=w_dividing_recovery_offset(motion);
    }else switch(motion){
        case 0x568: start=48;break;
        case 0x56a: start=40;break;
        case 0x56c: case 0x57f: case 0x529: break;
        case 0x582: case 0x583:start=14;break;
        case WORLD_RECKONING_MOTION:start=60;break;
        case 0x599: case 0x59b: case 0x59d:break;
        default:return;
    }
    if(f<start)return;
    sv.aura_started=1;
#if defined(STD_SHARED_SPIRIT) && !defined(STD_VEIL)
    rise_extra_play(a,RISE_SE_COUNTER_GLOW,1668345424u);
#endif
    /* A direct branch may enter beyond F0. Age zero is the first eligible
       sample, without seeking past the initial burst. */
    IaiBodyRun *run=iai_body_begin(a,f,2);
    log_event("std_spirit_body",motion,(unsigned)(f*100),act,sv.tier);
    iai_body_step(run,a,1,f);
}
