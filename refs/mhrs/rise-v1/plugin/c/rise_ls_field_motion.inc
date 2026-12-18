enum {
    LS_FIELD_STEP_SMALL=277, LS_FIELD_STEP_NATIVE=61, LS_FIELD_STEP_ACTION=137,
    LS_FIELD_SHEATHE_MOVING=278, LS_FIELD_SHEATHE_MOVING_NATIVE=9, LS_FIELD_SHEATHE_MOVING_ACTION=3,
    LS_FIELD_STEP_MID=279, LS_FIELD_STEP_HIGH=280, LS_FIELD_STEP_MID_COMMON=281, LS_FIELD_STEP_HIGH_ACTION=138,
    LS_FIELD_STEP_HIGH_NATIVE=121,
    LS_LEDGE_DROP=282, LS_LEDGE_ROLL, LS_LEDGE_LOOP, LS_LEDGE_LAND_SMALL, LS_LEDGE_LAND_BIG, LS_LEDGE_LAND_RUN,
    LS_FIELD_SPIRIT_DRAW=289,
    LS_WIND_RECOVERY=355, LS_WIND_RECOVERY_FRAMES=71,
#define RISE_FIELD(kind,native,source,follow,slot,frames) LS_FIELD_##kind=slot,
#include "rise_ls_field_slots.inc"
#undef RISE_FIELD
};
enum {
#define RISE_EVADE_STEP(kind,motion,frames,rise,carrier,native_rise,left,right,back) LS_EVADE_STEP_##kind=left,
#include "rise_ls_evade_steps.inc"
#undef RISE_EVADE_STEP
};

static const struct LsEvadeStep {
    unsigned left,right,back,main_frames,lift_frames;
} ls_evade_steps[]={
#define RISE_EVADE_STEP(kind,motion,frames,rise,carrier,native_rise,left,right,back) {left,right,back,frames,rise},
#include "rise_ls_evade_steps.inc"
#undef RISE_EVADE_STEP
};

static const struct LsEvadeStep *ls_evade_step_row(unsigned slot)
{
    for(unsigned i=0;i<sizeof(ls_evade_steps)/sizeof(*ls_evade_steps);++i)
        if(slot==ls_evade_steps[i].left||slot==ls_evade_steps[i].right||
           slot==ls_evade_steps[i].back)return &ls_evade_steps[i];
    return 0;
}

static unsigned ls_step_slot(unsigned slot)
{
    return slot==LS_FIELD_STEP_SMALL||(slot>=LS_FIELD_STEP_MID&&slot<=LS_FIELD_STEP_MID_COMMON)||
        ls_evade_step_row(slot)!=0;
}
static unsigned ls_ledge_slot(unsigned slot)
{
    return slot>=LS_LEDGE_DROP&&slot<=LS_LEDGE_LAND_RUN;
}
static unsigned ls_field_native(unsigned motion)
{
    switch(motion) {
#define RISE_FIELD(kind,native,source,follow,slot,frames) case 0x500+slot: return 0x500+native;
#include "rise_ls_field_slots.inc"
#undef RISE_FIELD
    default: return motion;
    }
}

