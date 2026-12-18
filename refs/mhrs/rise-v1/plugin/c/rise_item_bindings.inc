#include "rise_common_travel.h"
/* The inventory and hunter skeleton are shared. Use the Long Sword's own
 * sheathe, draw, evade and item carrier, never the Charge Blade vtable. */
static Word ls_item_action(Word actor, Word group, Word action, Word flags)
{
    Call submit = (Call)(uintptr_t)FIELD(Word, FIELD(Word, actor, 0), 0x2f8);
    if (group == 16 && action == 235) {
        extern unsigned ml_ls_common_carrier(Word);
        return ml_ls_common_carrier(actor);
    }
    return submit(actor, group, action, flags);
}

static bool ls_attack_from_wire_landing(Word actor, enum RollDraw draw, uint16_t heading);

static bool ls_draw_from_item(Word actor, enum RollDraw draw, uint16_t heading)
{
    if (ls_attack_from_wire_landing(actor, draw, heading)) return true;
    face_heading(actor, heading);
    if (draw == ROLL_DRAW_READY) {
        ls_item_action(actor, 1, 1, 0);
        return is_action(actor, 1, 1);
    }
    unsigned action = draw == ROLL_DRAW_AXE ? 21 : 3;
    ls_item_action(actor, 16, action, 0);
    return is_action(actor, 16, action);
}

static bool ls_item_idle(Word actor)
{
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    return (group==1 && action<=5 && action!=2 && action!=3) ||
        (group==2 && (action<=2 || field_gait_bound(actor)));
}

static void ls_item_roll(Word actor, uint16_t heading)
{
    face_heading(actor, heading);
    ls_item_action(actor, 1, 6, 0);
}

#define original_action ls_item_action
#define request_action(actor, group, action) ls_item_action(actor, group, action, 0)
#define request_rise_roll ls_item_roll
#define begin_ground_draw ls_draw_from_item
#define blade_sheathe_request(action) ((action) == 2 || (action) == 3)
#define blade_sheathe_action(actor) (2u + (FIELD(uint16_t, actor, STICK_MAGNITUDE) >= 50))
#define scroll_idle ls_item_idle

extern unsigned ml_ls_common_bug(Word);
extern void ml_ls_common_spend(Word, unsigned, unsigned);
extern unsigned ml_ls_common_swap(Word);
extern unsigned ml_ls_common_after_swap(Word);
extern unsigned ml_ls_common_jump(Word,unsigned);
#define SCROLL_ACTION 235
#define start_air_follow(actor, action, axe) ml_ls_common_jump(actor, (action) != AIR_SWORD_SLASH)
#define start_scroll(actor) ml_ls_common_swap(actor)
#define CHARGE_BLADE_VTABLE 0x174cf64

static Word ls_wire_edge_actor;
static unsigned ls_wire_edges,ls_wire_held;
