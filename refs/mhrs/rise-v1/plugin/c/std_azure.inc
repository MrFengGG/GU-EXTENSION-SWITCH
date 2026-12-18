/* Shared lock flash. Both paths use the same clock. Only a completed
   Sacred close may arm it, never a step, payment, manual or auto counter. */
static void azure_update(void *a,const float *b,const float *cog,float f,int active){
    if(!active||!cog){
        sv.lock.pending=sv.lock.live=0;
        return;
    }
    int sacred=world.move==W_SACRED, special=world.move==W_SHEATHE;
    unsigned src=world.source;
    int charging=sacred&&(src==W_SACRED_CHARGE||src==W_SACRED_CHARGE_LOOP||w_sacred_is_step(src));
    int completed=sv.lock.pending&&charging&&src==W_SACRED_CHARGE;
    sv.lock.pending=sacred&&src==W_SACRED_CLOSE;
    int fast=world.slot==WORLD_IAI_SHEATHE_FAST_SLOT;
    if(special&&b&&f>=(fast?11:45)&&!(sv.aura.events&1)){
        sv.aura.events|=1;
        float point[3];
        for(unsigned j=0;j<3;j++)point[j]=b[12+j]+35*b[8+j];
        if(f<(fast?14:48))aura_emit(a,aura_start[0],1,point);
    }
    int seated=special&&f>=(fast?36:73)&&!(sv.aura.events&2);
    if(seated||completed){
        sv.aura.events|=2;
        sv.lock.live=1;sv.lock.next=0;sv.lock.born=world_elapsed;
        sv.lock.sacred=completed;
        const float *hand=world_bone(a,8);
        for(unsigned k=0;k<3;k++)
            sv.lock.p[k]=b?b[12+k]+15*b[8+k]:hand?hand[12+k]:cog[12+k];
        log_event("std_sheath",world.slot,(unsigned)f,completed?2:fast,src);
    }
    if(!sv.lock.live)return;
    if(sv.lock.sacred?!charging:(!special&&world.move!=W_BIG&&world.move!=W_SMALL)){
        sv.lock.live=0;
        return;
    }
    float time=(world_elapsed-sv.lock.born)*60.f;
    if(time<0||time>=22){sv.lock.live=0;return;}
    unsigned t=(unsigned)(time+.005f);
    if(t>=22||t<sv.lock.next)return;
    sv.lock.next=t+1;
    if(t<14){
        float p[3];
        for(unsigned k=0;k<3;k++)p[k]=special&&b?b[12+k]+15*b[8+k]:sv.lock.p[k];
        stock_body_emit(a,0x6a00+t,p,0);
    }
    stock_body_emit(a,0x6a20+t,sv.lock.p,0);
    if(t==5)log_event("std_azure",sv.lock.sacred,world.slot,t,src);
}
