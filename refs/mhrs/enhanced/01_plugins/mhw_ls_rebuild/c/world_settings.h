#pragma once
#include <stdint.h>

enum {
    WORLD_SETTING_IAI_RANK, WORLD_SETTING_RED_DIVIDE, WORLD_SETTING_BLUE_DIVIDE,
    WORLD_SETTING_RED_DRAW, WORLD_SETTING_BLUE_DRAW, WORLD_SETTING_SPIRIT_SWAP,
    WORLD_SETTING_FORESIGHT_SWAP, WORLD_SETTING_RED_SACRED, WORLD_SETTING_BLUE_SACRED,
    WORLD_SETTING_COUNT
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

extern uint32_t ml_world_setting_changes(void);
extern uint32_t gu_native_mod_settings_v1(uint32_t command, uint32_t index, int32_t value);
