enum { TRAVEL_CAST,TRAVEL_PULL,TRAVEL_FALL,TRAVEL_LAND,TRAVEL_HANG };
enum { TRAVEL_HIGH,TRAVEL_LOW,TRAVEL_AIM,TRAVEL_RECOVER };
enum {
#define TRAVEL_CLIP(name,donor,slot) TRAVEL_##name=slot,
#include "rise_travel_slots.inc"
#undef TRAVEL_CLIP
};
struct LsTravelView {
    unsigned serial,kind,phase,slot,air,wait;
    float age,anchor[3];
};
