/* Private standard effects only. The game owns all IO jobs, resource
 * references and live particle instances. Never free a resource directly. */
#include "std_media_count.h"
extern void forge_log(int,const char *,...);
static void *std_media, *std_pel;
static unsigned std_media_cursor, std_effect_cursor, std_pel_index;

static unsigned std_quest_stage(void)
{
    void *q=*(void **)(main_base+0x188ad90);
    return q && word(q,0)==main_base+0x1753b30 ? byte(q,0x50) : ~0u;
}

static int std_owns_pel(void *manager)
{
    return manager==iai_manager && std_slot_owned(manager,iai_handle,std_pel,std_pel_index);
}

static int std_can_release(void)
{
    return std_can_drop_pel() &&
           word((void *)main_base,0x887660)==0xe1a01000u &&
           word((void *)main_base,0x887664)==0xe59f0010u;
}

#include "std_body_light.inc"
static void std_release_bank(unsigned stage)
{
    void *manager=*(void **)(main_base+0x18509e8);
    void *handle=std_owns_pel(manager)?iai_handle:0;
    void *effects=iai_arc, *media=std_media;
    if(std_core_active)std_clear_core_effects();
    if(!effects && !media){iai_failed=0;return;}
    if(!std_can_release() || !*(void **)(main_base+0x2126a64))return;
    /* Let a pending native read finish before dropping our reference. */
    if((effects && !(byte(effects,0x50)&0x51)) ||
       (media && !(byte(media,0x50)&0x51)))return;
    std_body_gain(effects,1);
    iai_handle=iai_manager=std_pel=iai_arc=std_media=0;
    std_effect_cursor=std_media_cursor=std_pel_index=iai_failed=0;
    iai_casts[0].owner=iai_casts[1].owner=0;
    for(unsigned i=0;i<sizeof(iai_models)/sizeof(iai_models[0]);i++)
        iai_models[i]=(IaiModel){0};
    iai_body_runs[0].owner=iai_body_runs[1].owner=0;
    sb_state.actor=0;
    for(unsigned i=0;i<STD_COUNT;i++)std_res[i]=0;
    for(unsigned i=0;i<IAI_BODY_SEGMENTS;i++){
        iai_body_lines[i].resource=0;
        iai_body_lines[i].owner=0;
    }
    if(handle)((void (*)(void *,void *))(main_base+0x326c78))(manager,handle);
    void (*release)(void *)=(void (*)(void *))(main_base+0x887660);
    if(effects)release(effects);
    if(media)release(media);
    forge_log(1,"[rise-ls] quest effects released stage=%u pel=%u effects=%u media=%u",
              stage,!!handle,!!effects,!!media);
}

static void std_bind_effect(void *r)
{
    const char *name=(const char *)r+8;
    if(word(r,0)==main_base+0x175261c &&
       world_resource_path(name,"effect/pel/pl/rise_ls_vfx_std")){
        std_pel=r;
        return;
    }
    if(word(r,0)!=main_base+0x1793aa4)return;
    if(name[7]=='l' && (name[13]=='v'||name[13]=='w'||name[13]=='x'||name[13]=='h'))std_bind(r);
    else if(name[7]=='r' && name[15]=='b')iai_body_bind(r);
    else if((name[7]=='r' && name[15]=='f') || (name[7]=='l' && name[13]=='r'))iai_bind_model(r);

}

static int std_bank_part(void **slot,unsigned *cursor,const char *path,unsigned expected,unsigned bind)
{
    if(!*slot){
        void *rm=*(void **)(main_base+0x2126a64);
        if(!rm)return 0;
        uptr *vt=*(uptr **)rm;
        *slot=((void *(*)(void *,void *,const char *,unsigned))vt[0x30/4])
            (rm,(void *)(main_base+0x2124df0),path,2);
        if(!*slot)return 0;
        forge_log(1,"[rise-ls] queued effect bank part=%u",bind);
    }
    void *arc=*slot;
    unsigned flags=byte(arc,0x50);
    if(flags&0x50){iai_failed=1;log_event("iai_stock_arc_failed",flags,bind,0,0);return 0;}
    if(!(flags&1))return 0;
    unsigned count=word(arc,0x68);
    void **children=*(void ***)((uptr)arc+0x64);
    if(count!=expected || !children){
        iai_failed=1;log_event("iai_stock_bank_mismatch",count,expected,bind,0);return 0;
    }
    while(*cursor<count){
        void *r=children[*cursor];
        if(!r)return 0;
        unsigned state=byte(r,0x50);
        if(state&0x50){iai_failed=1;log_event("iai_stock_child_failed",*cursor,state,bind,0);return 0;}
        if(!(state&1))return 0;
        if(bind)std_bind_effect(r);
        ++*cursor;
    }
    return 1;
}

static int iai_bank_ready(void)
{
    void *manager=*(void **)(main_base+0x18509e8);
    if(std_owns_pel(manager))return 1;
    iai_manager=iai_handle=0;
    if(iai_failed || !manager || manager!=*(void **)(main_base+0x188a0d4) ||
       word(manager,0)!=main_base+0x1731534)return 0;
    unsigned stage=std_quest_stage();
    if(stage!=1 && stage!=2)return 0;
    if(!std_can_release()){iai_failed=1;log_event("std_release_guard",0,0,0,0);return 0;}
    if(!std_bank_part(&std_media,&std_media_cursor,"arc/forge/rise_ls_vfx_data",STD_MEDIA_COUNT,0) ||
       !std_bank_part(&iai_arc,&std_effect_cursor,"arc/forge/rise_ls_vfx_std",STD_EFFECT_COUNT,1))return 0;
    if(!std_pel){iai_failed=1;log_event("iai_missing_pel",0,0,0,0);return 0;}
    for(unsigned i=0;i<STD_COUNT;i++){
        if(!std_res[i]){iai_failed=1;log_event("std_missing_pose",i,0,0,0);return 0;}
    }
    for(unsigned i=0;i<sizeof(iai_models)/sizeof(iai_models[0]);i++){
        if(!iai_models[i].resource){iai_failed=1;log_event("rise_iai_missing",i,0,0,0);return 0;}
    }
    std_body_gain(iai_arc,0);
    sacred_body_bind(std_pel);
    iai_handle=std_acquire_pel(manager,std_pel,&std_pel_index);
    if(!iai_handle)return 0;
    iai_manager=manager;
    log_event("std_serene_web",std_media_cursor,std_effect_cursor,0,0);
    log_event("iai_stock_ready",std_media_cursor+std_effect_cursor,std_pel_index,0,0);
    return 1;
}
