/* Sunbreak Spirit Roundslash, EPV 15. Follow the first seven frames,
   then leave the two cuts behind as the hunter completes the turn. */
#include "veil_keys.h"
static void std_roundslash(void *a,const float *cog,float f){
    if(!sv.paid||!cog||f<24||f>=59)return;
    if(!sv.round.locked){
        for(unsigned j=0;j<3;j++)sv.round.center[j]=cog[12+j];
        sv.round.heading=u16(a,HEADING);
        if(f>=31)sv.round.locked=1;
    }
    for(unsigned layer=0;layer<2;layer++){
        float t=f-24-4*layer;
        if(t<0||t>=35-4*layer)continue;
        float head=(t+1)/(layer?15.f:18.f);
        float tail=(t-(layer?13.f:16.f))/(layer?18.f:19.f);
        if(head>1)head=1;
        if(tail<0)tail=0;
        for(unsigned i=0;i<33;i++){
            float v=head+(tail-head)*(i/32.f);
            unsigned angle=sv.round.heading+11600+layer*5900-(unsigned)(v*(layer?51600:61700));
            float sn=world_sin(angle),cs=world_sin(angle+16384);
            float radius=layer?154.f+13*cs:206.f+11*sn;
            float *p=sv.round.line[layer][i];
            p[0]=sv.round.center[0]+radius*sn;
            p[1]=sv.round.center[1]+(layer?164.f+34*sn-29*cs:42.f-30*sn+17*cs);
            p[2]=sv.round.center[2]+radius*cs;
        }
        stock_body_emit(a,0x5900+208+4*layer+sv.tier,sv.round.center,0);
    }
}

/* EPV 100/4500. Keep the release running across the scroll handoff.
   Use the scene clock so holds never emit duplicate cards. */
static void std_swap_veil(void *a,const float *cog,float f,int active){
    int swapping=active&&world.move==W_SCROLL_SWAP;
    if(swapping&&(w_swap_is_start(world.source)||world.source==W_SWAP_UPPER_START||
                 world.source==W_SWAP_SPIRIT_START)&&!sv.aura_started&&f>=40&&f<70){
        sv.aura_started=1;
#ifdef STD_PRISM
        /* Binding a swap evade clears the target page. Latch the colour until the tail fades. */
        sv.swap.active=sv.page==2?2:1;
#else
        sv.swap.active=1;
#endif
        sv.swap.start=world_elapsed-(f-40)/60.f;
        sv.swap.next=0;
    }
    if(!sv.swap.active)return;
    float time=(world_elapsed-sv.swap.start)*60.f;
    if(!cog||time<0||time>=48||(!swapping&&u16(a,STATE)!=1)){
        sv.swap.active=0;
        return;
    }
    unsigned tick=(unsigned)(time+.005f);
    if(tick<sv.swap.next||tick>=48)return;
    sv.swap.next=tick+1;
    float pos[]={cog[12],cog[13]+10,cog[14]};
    for(unsigned i=0;i<4;i++){
        unsigned uid=veil_layers[tick][i];
        if(uid)stock_body_emit(a,uid,pos,0);
    }
#ifdef STD_PRISM
    /* Blue scroll gets sapphire, red scroll gets violet. Shared cyan core. */
    if(tick<22){
        unsigned accent=(sv.swap.active==2?0x6b00:0x6b20)+tick;
        stock_body_emit(a,accent,pos,0);
        if(tick==6||tick==20)log_event("std_prism",sv.swap.active,accent,sv.page,world.source);
    }
#endif
    if(tick==10)log_event("std_swap_veil",sv.page,veil_layers[tick][0],veil_layers[tick][1],tick);
}
