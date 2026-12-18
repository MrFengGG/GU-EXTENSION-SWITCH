/* Only the ordinary plugin's private EFL children. On load GU strips the
 * 48-byte file header. The unit starts at +224 and its light scalar at +32.
 * Apply absolute values once, then restore the authored values before release. */
static unsigned std_light_changed;
static int std_light_prefix(const char *name,const char *prefix){
    while(*prefix)if(*name++!=*prefix++)return 0;
    return 1;
}
static void std_body_gain(void *arc,unsigned restore){
    if(!arc || (restore&&!std_light_changed) || (!restore&&std_light_changed))return;
    unsigned level=restore?2:gu_native_mod_settings_v1(WORLD_SETTINGS_READ,WORLD_BODY_LIGHT,0);
    if(!restore&&level==2)return;
    float gain=level==0?.40f:level==1?.70f:level==3?1.35f:1.f;
    unsigned count=word(arc,0x68),changed=0;
    void **children=*(void ***)((uptr)arc+0x64);
    if(count!=STD_EFFECT_COUNT||!children)return;
    for(unsigned i=0;i<count;i++){
        void *r=children[i];
        if(!r||word(r,0)!=main_base+0x1793aa4||word(r,0x5c)!=0x6d5ae854)continue;
        unsigned char *data=(unsigned char *)(uptr)word(r,0x68);
        unsigned size=word(r,0x6c);
        const char *name=(const char *)r+8;
        /* Native model primitives retain their own animation. The generated
           slices contain one or two distinct type-5 units, all authored at 1.55. */
        if(data&&size>=112&&std_light_prefix(name,"effect/lsnative/")){
            unsigned n=world_resource_path(name,"effect/lsnative/rise")||
                       world_resource_path(name,"effect/lsnative/edge")?2:1;
            for(unsigned j=0;j<n;j++){
                unsigned record=word(data,16*j+4),off=record>>8;
                if((record&255)!=5||off>size-36||off<16*n||(off&3))continue;
                set_real(data,off+32,1.55f*gain);
                ++changed;
            }
            continue;
        }
        if(!data||(size!=1120&&size!=1008)||word(data,0)!=0x2000)continue;
        unsigned strip=word(data,4)==0xe001;
        if(!strip&&word(data,4)!=0xe000)continue;
        if(size!=(strip?1120:1008))continue;
        const char *tex=(const char *)data+336;
        int haze=std_light_prefix(name,"effect/lsstd/haze");
        if(strip){
            if(!std_light_prefix(tex,"effect/lsstd/aura_streak"))continue;
        }else{
            if(!haze&&!std_light_prefix(name,"effect/lsstd/spbody")&&!std_light_prefix(name,"effect/rise_ls/sbe"))continue;
            if(!std_light_prefix(tex,"effect/lsstd/vapor")&&!std_light_prefix(tex,"effect/lsstd/prism")&&
               !std_light_prefix(tex,"effect/lsstd/azure"))continue;
        }
        float base=strip?2.75f:1.f;
        set_real(data,256,base*gain);
        ++changed;
    }
    std_light_changed=restore?0:changed;
    log_event("std_body_gain",level,changed,restore,word(&gain,0));
}
