#include "world_core.h"

enum {
#define RISE_EVADE_STEP(kind,motion,frames,rise,carrier,native_rise,left,right,back) LS_PROBE_STEP_##kind=back,
#include "rise_ls_evade_steps.inc"
#undef RISE_EVADE_STEP
};

typedef float (__attribute__((pcs("aapcs-vfp"))) *EvadeLedgeProbe)(Word,uint8_t *,unsigned);
static EvadeLedgeProbe native_evade_ledge_probe;
static struct {
    Word actor;
    unsigned area,motion,heading;
    float frame;
} evade_ledge_probe;

static float __attribute__((pcs("aapcs-vfp"))) ls_evade_ledge_probe(
    Word actor,uint8_t *found,unsigned mode)
{
    if(mode||actor!=ls_item_actor||FIELD(uint16_t,actor,ACTION_GROUP)!=1||
       !(FIELD(uint8_t,actor,DRAWN)&1)||!roll_action(FIELD(uint16_t,actor,ACTION_NO)))
        return native_evade_ledge_probe(actor,found,mode);

    unsigned motion=FIELD(uint16_t,actor,MAIN_MOTION);
    unsigned slot=motion-0x500;
    if(slot<RISE_ROLL_LEFT_SLOT||slot>RISE_ROLL_BACK_SLOT)
        return native_evade_ledge_probe(actor,found,mode);
    Word bank=field_actor_bank(actor);
    if(!bank||FIELD(uint16_t,bank,6)<=LS_PROBE_STEP_HIGH||!FIELD(Word,bank,8+4*LS_PROBE_STEP_HIGH))
        return native_evade_ledge_probe(actor,found,mode);

    /* Angle types 8, 7, 0 in Switch MOTFSM. The rear immediate target
     * uses AngleCtrl's 179.5 degree reversal. */
    const int turns[]={16384,-16384,32677};
    unsigned previous=FIELD(uint32_t,actor,HEADING);
    unsigned heading=(previous+turns[slot-RISE_ROLL_LEFT_SLOT])&65535u;
    /* The native query caches the last hit without checking its direction.
     * Query the roll lane afresh and keep the visible roll facing intact. */
    FIELD(uint32_t,actor,HEADING)=heading;
    float height=native_evade_ledge_probe(actor,found,1);
    FIELD(uint32_t,actor,HEADING)=previous;
    evade_ledge_probe.actor=*found?actor:0;
    evade_ledge_probe.area=FIELD(uint8_t,actor,ROLL_AREA);
    evade_ledge_probe.motion=motion;
    evade_ledge_probe.heading=heading;
    evade_ledge_probe.frame=FIELD(float,actor,MAIN_FRAME);
    return height;
}

unsigned ml_ls_evade_ledge_heading(Word actor,unsigned *heading)
{
    if(evade_ledge_probe.actor!=actor||FIELD(uint8_t,actor,ROLL_AREA)!=evade_ledge_probe.area||
       FIELD(uint16_t,actor,MAIN_MOTION)!=evade_ledge_probe.motion||
       FIELD(float,actor,MAIN_FRAME)!=evade_ledge_probe.frame)return 0;
    *heading=evade_ledge_probe.heading;
    evade_ledge_probe.actor=0;
    return 1;
}

static void install_evade_ledge_probe(void)
{
    if(morph_weapon_entry(0x2a81dc,0xe92d48f0,0xe28db010))
        forge_hook_create((void *)(uintptr_t)(base+0x2a81dc),(void *)ls_evade_ledge_probe,
            (void **)&native_evade_ledge_probe);
}
