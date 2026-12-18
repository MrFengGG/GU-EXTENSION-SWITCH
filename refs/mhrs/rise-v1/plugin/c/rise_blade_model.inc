/* Drawn GU and folded GU are model-specific poses 1 and 0. Only Switch
 * motions with an independent blade track sample a private model clip. */
static unsigned rise_blade_model(void *actor,void *model,float frame)
{
    unsigned packed=*(const uint16_t *)((uptr)actor+MOTION);
    if(packed<0x500||packed>=0x600||!(frame>=0&&frame<10000))return 0;
    unsigned body=packed-0x500,target=0,frames=0;
    if(rise_carry_closed(actor,packed)&&
        (body!=w_clip(W_SAKURA_END)->slot||frame>=RISE_SAKURA_SEATED))target=0;
    else switch(body){
#define RISE_BLADE(slot,bank,mid,weapon,count) case slot: target=weapon; frames=count; break;
#include "rise_blade_slots.inc"
#undef RISE_BLADE
    default:{
        /* MOT151 has no independent blade curve. Its first iai command opens
         * at F76; the following wait and put-away carry the closed blade. */
        if(body==230)target=frame<76.f;
        else if(body==246)target=0;
        else if(body==238||body==239||body==240||body==241||body==245)target=1;
        else{
            const MLAttachmentClip *sacred=sacred_attachment(actor,packed);
            if(sacred){
                unsigned n=(unsigned)frame;
                if(n>=sacred->frames)n=sacred->frames-1;
                target=!rise_sacred_closed[sacred->offset+n];
            }else if(w_private(u16(actor,STATE),u16(actor,ACTION)))
                target=(byte(actor,DRAWN)&1)!=0;
            else return 0;
        }
    }}
    typedef u32 (*HasMotion)(void *,u32);
    HasMotion has=(HasMotion)(main_base+0x953b10);
    if(!has(model,target))return 0;
    NativeLayer bind=(NativeLayer)(main_base+0x954640);
    if(u16(model,0x5f4)!=0xffff)bind(model,1,0xffff,0,0,0,1);
    float age=frames?frame:0;
    if(body==30){
        /* Slide the blade only while it transfers to the sheath socket. */
        age=frame<=RISE_FAST_IAI_INSERT?0.f:frame>=RISE_FAST_IAI_SEATED?RISE_FAST_IAI_SEATED:
            (frame-RISE_FAST_IAI_INSERT)*RISE_FAST_IAI_SEATED/(RISE_FAST_IAI_SEATED-RISE_FAST_IAI_INSERT);
    }
    if(frames && age>(float)(frames-1))age=(float)(frames-1);
    if(u16(model,MOTION)!=target || word(model,0x13c4)!=5000+body)
        bind(model,0,target,0,0,age,1);
    if(frames){
        *(float *)((uptr)model+0x4fc)=age;
        put(model,0x4bc,word(model,0x4bc)|0x10u);
    }
    put(model,0x13c4,5000+body);
    return 1;
}
