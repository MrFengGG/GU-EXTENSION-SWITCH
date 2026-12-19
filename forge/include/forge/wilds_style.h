#pragma once

#include "forge/types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Attach standalone "荒野风格" (7th hunting style) + optional ZR-Spirit / R-Sheathe+Sprint
// controls when Wilds v0.353-FX311 NRO is loaded. No-op for World, Rise, or other plugins.
void forge_wildsStyle_attachIfMatched(size_t data_size, void* on_load_sym);

// Keep ml_pad_read patches synced with the currently loaded save / My Set / X-toggle state.
void forge_wildsStyle_onUpdate(void);

// Returns true if Wilds v0.353-FX311 is the active loaded plugin.
bool forge_wildsStyle_isLoaded(void);

// Returns true if the player currently has "荒野风格" selected (underlying Guild style).
bool forge_wildsStyle_isSelected(void);

#ifdef __cplusplus
}
#endif
