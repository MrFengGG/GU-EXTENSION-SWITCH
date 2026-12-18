/* Sunbreak EPV accents in the existing private rise_ls_extra bank.
 * WEM 385928947 is also used on the final Sacred hit, 81482754 on charge I.
 * The normal WEL swings run independently in world_rise_audio_until. */
static void std_paid_sound(void *a,unsigned motion,unsigned act,float f){
    if(!sv.paid||u16(a,STATE)!=16)return;
    unsigned raw=*(const uint16_t *)((uptr)a+MOTION);
    if(raw>=0x560&&raw<=0x562)motion=0x599+2*(raw-0x560);
    unsigned key[3]={0};
    if(act==WORLD_DIVIDING_ACTION&&w_dividing_motion(motion)){
        f-=w_dividing_recovery_offset(motion);
        key[0]=26;
    }else if(w_rise_air_landing(act,motion)){
        f-=w_rise_air_landing_offset(w_rise_air_landing(act,motion),motion);
        key[0]=2;
    }else switch(motion){
        case 0x568:key[0]=46;break;
        case 0x56a:key[0]=33;break;
        case 0x56c:key[0]=18;key[1]=36;key[2]=88;break;
        case 0x57f:case 0x529:key[0]=24;break;
        case 0x582:case 0x583:key[0]=38;break;
        case WORLD_RECKONING_MOTION:key[0]=42;key[1]=80;break;
        case 0x599:key[0]=27;break;
        case 0x59b:key[0]=12;key[1]=28;break;
        case 0x59d:key[0]=12;key[1]=28;key[2]=54;break;
        default:return;
    }
    for(unsigned i=0;i<3&&key[i];++i){
        if(f<key[i]||(sv.sound_mask&(1u<<i)))continue;
        sv.sound_mask|=1u<<i;
        if(f-key[i]<=4)rise_extra_play(a,RISE_SE_SACRED_FINAL,1959393212u);
    }
}

static void std_counter_body(void *a,float f,float start){
    if(sv.aura_started||f<start||f>=start+32||!iai_handle)return;
    sv.aura_started=1;
#ifdef STD_ORBIT
    IaiBodyRun *run=iai_body_begin(a,f,3);
#else
    IaiBodyRun *run=iai_body_begin(a,f,2);
#endif
    iai_body_step(run,a,1,f);
    log_event("std_counter_body",world.source,sv.serial,(unsigned)f,0);
}
