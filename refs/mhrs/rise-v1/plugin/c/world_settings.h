#pragma once
#include <stdint.h>

enum {
    WORLD_SETTING_IAI_RANK, WORLD_SETTING_RED_DIVIDE, WORLD_SETTING_BLUE_DIVIDE,
    WORLD_SETTING_RED_DRAW, WORLD_SETTING_BLUE_DRAW, WORLD_SETTING_SPIRIT_SWAP,
    WORLD_SETTING_FORESIGHT_SWAP, WORLD_SETTING_RED_SACRED, WORLD_SETTING_BLUE_SACRED,
};
/* Visible equipment-box rows; the combat change mask keeps its historical bits. */
enum { WORLD_RED_SILK_X=6, WORLD_BLUE_SILK_X, WORLD_RED_SILK_A, WORLD_BLUE_SILK_A,
    WORLD_SACRED_QUICK_SHEATHE_LEVEL, WORLD_SPECIAL_QUICK_SHEATHE_LEVEL,
    WORLD_SPLIT_DASH_WEAPON, WORLD_SACRED_EVADE_EXTENDER, WORLD_WIREBUG_WHISPERER, WORLD_IAI_MODE, WORLD_IMPACT_SHAKE, WORLD_BODY_LIGHT, WORLD_SETTING_COUNT
};
enum { WORLD_SETTINGS_COUNT=0, WORLD_SETTINGS_READ=2, WORLD_SETTINGS_WRITE=3 };

/* Zero retains the original red/blue presets for observations without settings. */
static inline unsigned world_setting_changed(unsigned changes, unsigned index)
{
    return (changes >> index) & 1;
}

static inline unsigned world_book_divides(unsigned changes, unsigned blue)
{
    return (!blue) ^ world_setting_changed(changes, WORLD_SETTING_RED_DIVIDE + blue);
}

static inline unsigned world_book_double_draw(unsigned changes, unsigned blue)
{
    return blue ^ world_setting_changed(changes, WORLD_SETTING_RED_DRAW + blue);
}

static inline unsigned world_book_sacred(unsigned changes, unsigned blue)
{
    return blue ^ world_setting_changed(changes, WORLD_SETTING_RED_SACRED + blue);
}

/* The change mask retains Lv3 for both moves when no settings are observed. */
static inline unsigned world_sacred_quick_level(unsigned changes)
{
    return 3 ^ ((changes >> 17) & 3);
}

static inline unsigned world_special_quick_level(unsigned changes)
{
    return 3 ^ ((changes >> 19) & 3);
}

static inline unsigned world_split_dash_weapon(unsigned changes)
{
    return (changes >> 21) & 1;
}

static inline float world_quick_rate(unsigned level)
{
    static const float rates[]={1.f,1.1f,1.2f,1.4f};
    return rates[level];
}

static inline float world_sacred_close_rate(unsigned level)
{
    static const float rates[]={1.f,1.5f,2.25f,3.f};
    return rates[level];
}

extern uint32_t ml_world_setting_changes(void);
extern uint32_t gu_native_mod_settings_v1(uint32_t command, uint32_t index, int32_t value);
