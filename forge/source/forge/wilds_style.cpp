#include "forge/wilds_style.h"
#include "forge/graphics.h"
#include "forge/hook.h"
#include "forge/log.h"
#include "forge/mem.h"
#include "forge/patch.h"

#include <stddef.h>
#include <stdint.h>

namespace {

using Word = uintptr_t;
using Call = Word (*)(Word, Word, Word, Word);
using Box = unsigned char*;
using ResetFn = Word (*)(Box);
using OneSetFn = Word (*)(Box, unsigned);
using SwapSetsFn = Word (*)(Box, unsigned, unsigned, unsigned);
using WildsHunterInputFn = u32 (*)(void*, u32, u32, u32);
using WildsChatPollFn = void (*)(void*);

// Save-padding tags unique to Wilds Style (non-overlapping with World/Rise 0x574C/0x5753/0x57)
enum {
    EQUIP_BOX = 0x1856FE8,
    PLAYER_MANAGER = 0x1885B58,
    LOCAL_ACTOR = 0x2772C4,
    SETS = 254028,
    SET_SIZE = 136,
    SET_COUNT = 40,
    EQUIPMENT_IDS = 42,
    CURRENT_TAG = 98,
    NATIVE_STYLE = 130,
    SET_TAG = 135,
    WILDS_TAG_GU = 0x5744,      // 'WD': selected, GU controls
    WILDS_TAG_SPLIT = 0x5758,   // 'WX': selected, Wilds ZR/R controls (default)
    WILDS_TAG_GU_OFF = 0x5759,  // 'WY': not selected, remembers GU preference
    WILDS_SET = 0x44,           // 'D' : My Set marker on record[135]
};

enum {
    WILDS_ROW = 6,
    WILDS_NODE = 0x4E,
    GUILD_NODE = 7,
};

struct WildsJoy {
    u32 held;
    u32 previous;
    u32 pressed;
    u32 released;
};

constexpr u32 WILDS_PAD_RUN = 0x200u;
constexpr u32 WILDS_PAD_SPIRIT = 0x800u;
constexpr u32 WILDS_PAD_FACE = 0xF000u;
constexpr u32 WILDS_PAD_UI = 0x109u; // L + Start/Select (excludes ZL=0x400 Focus Mode)
constexpr u32 WILDS_JOY_SHEATHE = 0x10u;
constexpr u32 WILDS_JOY_X = 0x20u;
constexpr u32 WILDS_JOY_RUN = 0x40u;
constexpr u32 WILDS_JOY_A = 0x100u;
constexpr u32 WILDS_JOY_ALT_RUN = 0x800u;
constexpr u32 WILDS_JOY_WEAPON = 0x8000u;

bool s_wildsLoaded = false;
bool s_saveReady = false;
bool s_menuInstalled = false;

// Save hooks
ResetFn s_origReset = nullptr;
OneSetFn s_origRegister = nullptr;
OneSetFn s_origApply = nullptr;
OneSetFn s_origClear = nullptr;
SwapSetsFn s_origSwap = nullptr;

// Menu hooks & state
Word s_boxController = 0;
Word s_previewLabel = 0;
unsigned s_previewSlot = 0;
Call s_origOpen = nullptr;
Call s_origTick = nullptr;
Call s_origDescription = nullptr;
Call s_origLarge = nullptr;
Call s_origSmall = nullptr;
Call s_origPreview = nullptr;
Call s_origLabel = nullptr;

// Control layout hooks & runtime patches
Patch s_padPatchR = {};
Patch s_padPatchZR = {};
bool s_padPatchesActive = false;
WildsHunterInputFn s_origHunterInput = nullptr;
WildsChatPollFn s_origChatPoll = nullptr;
void* s_layoutActor = nullptr;
u32 s_layoutArea = 0;
u32 s_layoutPrevious = 0;
u32 s_layoutSheathing = 0;

inline Word read_word(Word obj, unsigned off)
{
    return *reinterpret_cast<const Word*>(obj + off);
}

inline unsigned char* byte_at(Word obj, unsigned off)
{
    return reinterpret_cast<unsigned char*>(obj + off);
}

inline Word native_call(unsigned offset, Word a, Word b, Word c, Word d)
{
    return reinterpret_cast<Call>(g_mainTextAddr + offset)(a, b, c, d);
}

inline Box current_box(void)
{
    return s_saveReady ? *reinterpret_cast<Box*>(g_mainTextAddr + EQUIP_BOX) : nullptr;
}

inline unsigned char* box_row(Box box, unsigned slot)
{
    return box + SETS + slot * SET_SIZE;
}

unsigned wilds_style_selected(void)
{
    Box box = current_box();
    if (!box) {
        return 0;
    }
    const u16 tag = *reinterpret_cast<const u16*>(box_row(box, 0) + CURRENT_TAG);
    return (tag == WILDS_TAG_GU || tag == WILDS_TAG_SPLIT) ? 1u : 0u;
}

unsigned wilds_split_controls(void)
{
    Box box = current_box();
    if (!box) {
        return 0;
    }
    return (*reinterpret_cast<const u16*>(box_row(box, 0) + CURRENT_TAG) == WILDS_TAG_SPLIT) ? 1u : 0u;
}

void wilds_sync_pad_patches(void)
{
    if (!s_wildsLoaded) {
        return;
    }
    const bool want = wilds_style_selected() && wilds_split_controls();
    if (want == s_padPatchesActive) {
        return;
    }
    if (want) {
        forge_patch_enable(&s_padPatchR);
        forge_patch_enable(&s_padPatchZR);
    } else {
        forge_patch_disable(&s_padPatchR);
        forge_patch_disable(&s_padPatchZR);
    }
    s_padPatchesActive = want;
    forge_log_info("[forge] Wilds FX311 shoulder layout %s", want ? "ENABLED (ZR Spirit / R Sheathe+Sprint)" : "DISABLED (GU controls)");
}

void wilds_toggle_controls(void)
{
    Box box = current_box();
    if (!box || !wilds_style_selected()) {
        return;
    }
    u16* tag = reinterpret_cast<u16*>(box_row(box, 0) + CURRENT_TAG);
    *tag = (*tag == WILDS_TAG_SPLIT) ? WILDS_TAG_GU : WILDS_TAG_SPLIT;
    wilds_sync_pad_patches();
}

void wilds_style_select(unsigned enabled)
{
    Box box = current_box();
    if (!box) {
        return;
    }
    u16* tag = reinterpret_cast<u16*>(box_row(box, 0) + CURRENT_TAG);
    if (*tag == WILDS_TAG_GU || *tag == WILDS_TAG_GU_OFF) {
        *tag = enabled ? WILDS_TAG_GU : WILDS_TAG_GU_OFF;
    } else if (enabled) {
        // Default to Wilds ZR/R split controls when first enabling Wilds Style.
        *tag = WILDS_TAG_SPLIT;
    } else if (*tag == WILDS_TAG_SPLIT) {
        *tag = 0;
    }
    wilds_sync_pad_patches();
}

unsigned wilds_style_set_selected(unsigned slot)
{
    Box box = current_box();
    if (!box || slot >= SET_COUNT) {
        return 0;
    }
    const unsigned char* record = box_row(box, slot);
    return (record[NATIVE_STYLE] == 0 && record[SET_TAG] == WILDS_SET) ? 1u : 0u;
}

void mark_set(unsigned char* record, unsigned wilds)
{
    if (wilds || record[SET_TAG] == WILDS_SET) {
        record[SET_TAG] = wilds ? WILDS_SET : 0;
    }
}

Word save_register_set(Box box, unsigned slot)
{
    const Word result = s_origRegister(box, slot);
    if (result == 1 && box == current_box() && slot < SET_COUNT) {
        unsigned char* record = box_row(box, slot);
        mark_set(record, (record[NATIVE_STYLE] == 0 && wilds_style_selected()) ? 1u : 0u);
    }
    return result;
}

Word save_apply_set(Box box, unsigned slot)
{
    unsigned applies = 0;
    if (box == current_box() && box && slot < SET_COUNT) {
        const u16* ids = reinterpret_cast<const u16*>(box_row(box, slot) + EQUIPMENT_IDS);
        for (unsigned i = 0; i < 7; ++i) {
            if (ids[i] != 0xFFFFu) {
                const Word mgr = read_word(g_mainTextAddr, PLAYER_MANAGER);
                applies = (mgr && reinterpret_cast<Word (*)(Word)>(g_mainTextAddr + LOCAL_ACTOR)(mgr)) ? 1u : 0u;
                break;
            }
        }
    }
    const Word result = s_origApply(box, slot);
    if (applies) {
        wilds_style_select(wilds_style_set_selected(slot));
    }
    return result;
}

Word save_clear_set(Box box, unsigned slot)
{
    const Word result = s_origClear(box, slot);
    if (box == current_box() && box && slot < SET_COUNT) {
        mark_set(box_row(box, slot), 0);
    }
    return result;
}

Word save_swap_sets(Box box, unsigned cat, unsigned left, unsigned right)
{
    const Word result = s_origSwap(box, cat, left, right);
    if (box == current_box() && box && !cat && left < SET_COUNT && right < SET_COUNT) {
        unsigned char* a = box_row(box, left);
        unsigned char* b = box_row(box, right);
        const unsigned left_w = (a[SET_TAG] == WILDS_SET) ? 1u : 0u;
        const unsigned right_w = (b[SET_TAG] == WILDS_SET) ? 1u : 0u;
        mark_set(a, right_w);
        mark_set(b, left_w);
    }
    return result;
}

Word save_reset_box(Box box)
{
    const Word result = s_origReset(box);
    if (box == current_box() && box) {
        *reinterpret_cast<u16*>(box_row(box, 0) + CURRENT_TAG) = 0;
        for (unsigned i = 0; i < SET_COUNT; ++i) {
            mark_set(box_row(box, i), 0);
        }
        wilds_sync_pad_patches();
    }
    return result;
}

// --- Menu UI hooks ---

const char* wilds_name(void)
{
    return "荒野风格";
}

void set_ui_text(Word ui, unsigned node, unsigned part, const char* value)
{
    native_call(0x56EA08, ui, node, part, reinterpret_cast<Word>(value));
}

unsigned is_wilds_choice(Word record)
{
    const Word manager = read_word(g_mainTextAddr, PLAYER_MANAGER);
    return (record && manager
        && native_call(0x275A30, manager, 0, 0, 0) == record
        && *byte_at(record, 1241) == 0
        && wilds_style_selected()) ? 1u : 0u;
}

void label_current(Word menu)
{
    const unsigned wilds = (read_word(menu, 104) == 0 && wilds_style_selected()) ? 1u : 0u;
    native_call(0x56E530, menu, WILDS_NODE, 1, wilds);
    if (wilds) {
        native_call(0x56E530, menu, GUILD_NODE, 1, 0);
        set_ui_text(menu, 0x55, 1, wilds_name());
    }
}

const char* control_description(void)
{
    if (!wilds_style_selected()) {
        return "使用太刀时，启用荒野招式、红刃赤刃斩与集中模式。\n"
               "装备荒野风格后，按 X 可切换操作模式。\n"
               "（选择其他6种风格时完全还原 GU 原版太刀）";
    }
    return wilds_split_controls()
        ? "当前操作：荒野（按 X 切换到 GU）\n"
          "ZR：气刃斩 / 蓄力 / ZR+A 见切 / ZR+B 特纳\n"
          "R：拔刀时收刀，收刀时奔跑  ZL+ZR+Y：集中弱点攻击"
        : "当前操作：GU（按 X 切换到荒野）\n"
          "R 沿用 GU 原有操作，保留全部荒野招式与特效。";
}

Word menu_description(Word down, Word kind, Word row, Word page)
{
    if (!s_menuInstalled || !s_boxController || down != read_word(s_boxController, 8)
        || kind != 0 || row != WILDS_ROW) {
        return s_origDescription(down, kind, row, page);
    }
    const Word result = s_origDescription(down, kind, 0, page);
    set_ui_text(down, 2, 2, "荒野风格  v0.353-FX311");
    set_ui_text(down, 3, 2, control_description());
    return result;
}

void extend_list(Word box, unsigned restore_selection)
{
    const Word menu = read_word(box, 4);
    const Word list = read_word(menu, 88);
    const Word cursor = box + 12;
    const unsigned row = *byte_at(cursor, 13);
    native_call(0x54EDEC, cursor, WILDS_ROW + 1, 1, 0);
    *byte_at(cursor, 13) = (restore_selection && read_word(menu, 104) == 0 && wilds_style_selected())
        ? WILDS_ROW
        : row;
    native_call(0x5C5500, list, WILDS_ROW + 1, 0, 0);
    set_ui_text(menu, WILDS_NODE, 2, wilds_name());
    label_current(menu);
    native_call(0x548E24, box, 0, 0, 0);
}

Word menu_open(Word box, Word menu, Word down, Word flags)
{
    const Word result = s_origOpen(box, menu, down, flags);
    if (s_menuInstalled && menu && down && read_word(box, 128) == 1) {
        s_boxController = box;
        extend_list(box, 1);
    }
    return result;
}

void begin_confirmation(Word box)
{
    *byte_at(box, 120) = 0;
    *reinterpret_cast<Word*>(box + 128) = 2;
    native_call(0x54ECC0, box + 12, 0, 0, 0);
    native_call(0x54ECC0, box + 84, 0, 0, 0);
    native_call(0x54F260, 0, 1, 0, 0);
    native_call(0x54ECC0, box + 12, 1, 0, 0);
    native_call(0x54ECC0, box + 84, 1, 0, 0);
}

Word menu_box_tick(Word box, Word b, Word c, Word d)
{
    if (!s_menuInstalled || box != s_boxController) {
        return s_origTick(box, b, c, d);
    }
    const unsigned state = read_word(box, 128);
    const unsigned row = *byte_at(box, 25);
    const unsigned wilds_row = (row == WILDS_ROW) ? 1u : 0u;
    if (state == 1) {
        const Word pad = read_word(g_mainTextAddr, 0x188C670);
        if (pad && wilds_row && wilds_style_selected() && read_word(read_word(box, 4), 104) == 0
            && (read_word(pad, 27644) & 0x1000u)) {
            wilds_toggle_controls();
            set_ui_text(read_word(box, 8), 3, 2, control_description());
            native_call(0x54F260, 0, 1, 0, 0);
            return 1;
        }
        if (pad && (read_word(pad, 27644) & 0x2000u)
            && (wilds_row || (row == 0 && wilds_style_selected()))) {
            if (wilds_row && wilds_style_selected() && read_word(read_word(box, 4), 104) == 0) {
                *byte_at(box, 25) = 0;
                return s_origTick(box, b, c, d);
            }
            begin_confirmation(box);
            return 1;
        }
    }
    if (state == 3 && wilds_row) {
        *byte_at(box, 25) = 0;
    }
    const Word result = s_origTick(box, b, c, d);
    const unsigned next = read_word(box, 128);
    if (state == 3 && next == 4) {
        wilds_style_select(wilds_row);
    }
    if (next == 1 && next != state) {
        extend_list(box, 0);
    }
    if (next == 5 && next != state) {
        label_current(read_word(box, 4));
    }
    if (!next) {
        s_boxController = 0;
    }
    return result;
}

Word menu_status_large(Word ui, Word record, Word detail, Word d)
{
    const Word result = s_origLarge(ui, record, detail, d);
    if (s_menuInstalled && is_wilds_choice(record)) {
        set_ui_text(ui, 0x5C, 1, wilds_name());
        const Word cursor = read_word(ui, 80);
        if (detail && cursor && *byte_at(cursor, 13) == 0) {
            set_ui_text(ui, 0x14, 1, wilds_name());
            set_ui_text(ui, 0x14, 2, "使用太刀时，启用荒野招式、红刃赤刃斩与集中模式。");
        }
    }
    return result;
}

Word menu_status_small(Word ui, Word b, Word c, Word d)
{
    const Word result = s_origSmall(ui, b, c, d);
    if (s_menuInstalled && is_wilds_choice(read_word(ui, 76))) {
        set_ui_text(ui, 0x69, 2, wilds_name());
    }
    return result;
}

Word menu_preview_bind(Word panel, Word slot, Word c, Word d)
{
    const Word result = s_origPreview(panel, slot, c, d);
    s_previewLabel = native_call(0x65CB3C, panel, 22, 0, 0);
    s_previewSlot = static_cast<unsigned>(slot);
    if (s_menuInstalled && read_word(panel, 840) && wilds_style_set_selected(s_previewSlot)) {
        const Word ui = native_call(0x65CB3C, panel, 21, 0, 0);
        if (ui && read_word(ui, 76) == panel + 3052 && *byte_at(panel + 3052, 1241) == 0) {
            set_ui_text(ui, 2, 3, wilds_name());
        }
    }
    return result;
}

Word menu_preview_paint(Word ui, Word b, Word c, Word d)
{
    const Word result = s_origLabel(ui, b, c, d);
    if (s_menuInstalled && ui == s_previewLabel && read_word(ui, 76) == 0
        && wilds_style_set_selected(s_previewSlot)) {
        set_ui_text(ui, 0, 3, wilds_name());
    }
    return result;
}

// --- Wilds FX311 combat gate & shoulder layout ---

bool wilds_is_local_guild_ls(void* a)
{
    if (!a || !wilds_style_selected()) {
        return false;
    }
    const uintptr_t p = reinterpret_cast<uintptr_t>(a);
    if (*reinterpret_cast<const u32*>(p) != (g_mainTextAddr + 0x174CF64u)) {
        return false;
    }
    if ((*reinterpret_cast<const u32*>(p + 0x13CCu) & 1u) == 0) {
        return false;
    }
    const u32 style = reinterpret_cast<u32 (*)(void*)>(g_mainTextAddr + 0x268818u)(a);
    return style == 0u;
}

// Complete replacement for Wilds FX311 local_supported(void *a) at nro_base + 0x2744C.
u32 wilds_local_supported_detour(void* a)
{
    return wilds_is_local_guild_ls(a) ? 1u : 0u;
}

void* wilds_pad_slot(void)
{
    const uintptr_t pad = *reinterpret_cast<const u32*>(g_mainTextAddr + 0x2126888u);
    if (!pad || (pad & 3u)) {
        return nullptr;
    }
    const u32 index = *reinterpret_cast<const u32*>(pad + 0x6B60u);
    return index < 9u ? reinterpret_cast<void*>(pad + index * 0xB50u) : nullptr;
}

u32 wilds_layout_read_hunter(void* a, u32 b, u32 c, u32 d)
{
    void* slot = wilds_pad_slot();
    const uintptr_t ap = reinterpret_cast<uintptr_t>(a);
    if (!slot || !wilds_split_controls() || !wilds_is_local_guild_ls(a)
        || *reinterpret_cast<const u32*>(ap + 0x13C8u) != 0
        || static_cast<s16>(*reinterpret_cast<const u16*>(ap + 0x13D6u)) <= 0
        || forge_graphics_isMenuVisible()) {
        if (a == s_layoutActor) {
            s_layoutActor = nullptr;
            s_layoutSheathing = 0;
        }
        return s_origHunterInput(a, b, c, d);
    }

    const u32 area = *reinterpret_cast<const u8*>(ap + 0x1054u);
    if (s_layoutActor != a || s_layoutArea != area) {
        s_layoutActor = a;
        s_layoutArea = area;
        s_layoutPrevious = 0;
        s_layoutSheathing = 0;
    }

    const uintptr_t pad = *reinterpret_cast<const u32*>(g_mainTextAddr + 0x2126888u);
    WildsJoy* joy = reinterpret_cast<WildsJoy*>(pad + 0x6B9Cu);
    const WildsJoy raw = *joy;

    const uintptr_t options = *reinterpret_cast<const u32*>(g_mainTextAddr + 0x1897F78u);
    const u32 dash = (options && *reinterpret_cast<const u8*>(options + 0x446Eu)) ? WILDS_JOY_ALT_RUN : WILDS_JOY_RUN;
    const uintptr_t sp = reinterpret_cast<uintptr_t>(slot);
    const u32 held_now = *reinterpret_cast<const u32*>(sp + 0x1D0u);
    const u32 edge = *reinterpret_cast<const u32*>(sp + 0x1E0u);

    const u32 drawn = *reinterpret_cast<const u8*>(ap + 0x2749u) & 1u;
    const u32 stance = *reinterpret_cast<const u8*>(ap + 0x2505u);
    const u32 state = *reinterpret_cast<const u16*>(ap + 0x2506u);
    const u32 action = *reinterpret_cast<const u16*>(ap + 0x250Au);
    const u32 air = *reinterpret_cast<const u32*>(ap + 0x2514u);
    const u32 ui = held_now & WILDS_PAD_UI;
    const u32 shoulders = WILDS_JOY_RUN | WILDS_JOY_ALT_RUN | WILDS_JOY_WEAPON;

    const u32 weapon = !ui && (held_now & WILDS_PAD_SPIRIT) && (drawn || (held_now & 0x3000u))
        ? (dash | WILDS_JOY_WEAPON)
        : 0u;
    const u32 running = !drawn && !ui && (held_now & WILDS_PAD_RUN) ? dash : 0u;

    // Sheathed ZR tap -> synthesize native R+X+A draw Spirit Slash (also feeds Wilds moving draw Spirit I).
    const bool can_draw_spirit = !drawn && !ui && stance == 0u && (air & 0x400u) == 0u
        && !(held_now & WILDS_PAD_FACE)
        && ((state == 1u && action == 0u) || (state == 2u && action <= 2u));
    const u32 draw_spirit = (can_draw_spirit && (edge & WILDS_PAD_SPIRIT))
        ? (dash | WILDS_JOY_WEAPON | WILDS_JOY_X | WILDS_JOY_A)
        : 0u;

    if (!drawn || !(held_now & WILDS_PAD_RUN) || ui || (state == 1u && (action == 2u || action == 3u))) {
        s_layoutSheathing = 0;
    } else if ((edge & WILDS_PAD_RUN) && !(held_now & (WILDS_PAD_SPIRIT | 0x7400u))) {
        s_layoutSheathing = 1;
    }
    const u32 sheathe = (s_layoutSheathing && !(held_now & (WILDS_PAD_SPIRIT | 0x7400u))) ? WILDS_JOY_SHEATHE : 0u;

    const u32 mapped = (raw.held & ~shoulders) | running | weapon | sheathe | draw_spirit;
    u32 previous = (raw.previous & ~shoulders) | s_layoutPrevious;
    if (draw_spirit != 0u) {
        previous &= ~(WILDS_JOY_X | WILDS_JOY_A);
    }
    const u32 managed = shoulders | WILDS_JOY_SHEATHE;
    joy->held = mapped;
    joy->previous = previous;
    joy->pressed = (raw.pressed & ~shoulders) | (running & ~previous)
        | ((edge & WILDS_PAD_SPIRIT) ? weapon : 0u) | sheathe | draw_spirit;
    joy->released = (raw.released & ~managed) | (previous & ~mapped & managed);
    s_layoutPrevious = mapped & managed;

    const u32 result = s_origHunterInput(a, b, c, d);
    *joy = raw;
    return result;
}

void wilds_layout_chat_poll(void* panel)
{
    if (wilds_split_controls() && wilds_style_selected()) {
        const uintptr_t pad = *reinterpret_cast<const u32*>(g_mainTextAddr + 0x188C670u);
        WildsJoy* joy = pad ? reinterpret_cast<WildsJoy*>(pad + 0x6B9Cu) : nullptr;
        if (joy && (joy->pressed & WILDS_PAD_SPIRIT)) {
            const uintptr_t manager = *reinterpret_cast<const u32*>(g_mainTextAddr + 0x1885B58u);
            void* hunter = manager
                ? reinterpret_cast<void* (*)(void*)>(g_mainTextAddr + 0x276278u)(reinterpret_cast<void*>(manager))
                : nullptr;
            if (wilds_is_local_guild_ls(hunter)) {
                joy->pressed &= ~WILDS_PAD_SPIRIT;
                s_origChatPoll(panel);
                joy->pressed |= WILDS_PAD_SPIRIT;
                return;
            }
        }
    }
    s_origChatPoll(panel);
}

bool install_save_hooks(void)
{
    if (s_saveReady) {
        return true;
    }
    const struct {
        unsigned entry;
        u32 first;
        u32 second;
        void* hook;
        void** original;
    } hooks[] = {
        { 0x141B70, 0xE92D4FF0u, 0xE24DD004u, reinterpret_cast<void*>(save_reset_box), reinterpret_cast<void**>(&s_origReset) },
        { 0x146CB8, 0xE92D4FF0u, 0xE24DD014u, reinterpret_cast<void*>(save_register_set), reinterpret_cast<void**>(&s_origRegister) },
        { 0x146560, 0xE92D4FF0u, 0xE24DDF6Fu, reinterpret_cast<void*>(save_apply_set), reinterpret_cast<void**>(&s_origApply) },
        { 0x147250, 0xE92D4070u, 0xE1A05001u, reinterpret_cast<void*>(save_clear_set), reinterpret_cast<void**>(&s_origClear) },
        { 0x1480B4, 0xE92D4BF0u, 0xE24DDE11u, reinterpret_cast<void*>(save_swap_sets), reinterpret_cast<void**>(&s_origSwap) },
    };
    for (const auto& h : hooks) {
        const u32* p = reinterpret_cast<const u32*>(g_mainTextAddr + h.entry);
        if (p[0] != h.first || p[1] != h.second) {
            return false;
        }
    }
    for (const auto& h : hooks) {
        forge_hook_create(reinterpret_cast<void*>(g_mainTextAddr + h.entry), h.hook, h.original);
        if (!*h.original) {
            return false;
        }
    }
    s_saveReady = true;
    return true;
}

bool hook_menu(unsigned offset, Call replacement, Call* original)
{
    forge_hook_create(reinterpret_cast<void*>(g_mainTextAddr + offset),
        reinterpret_cast<void*>(replacement),
        reinterpret_cast<void**>(original));
    return *original != nullptr;
}

bool install_menu_hooks(void)
{
    if (s_menuInstalled) {
        return true;
    }
    s_menuInstalled = hook_menu(0x6394B8, menu_description, &s_origDescription)
        && hook_menu(0x62FB78, menu_status_large, &s_origLarge)
        && hook_menu(0x633450, menu_status_small, &s_origSmall)
        && hook_menu(0x72D3D8, menu_preview_bind, &s_origPreview)
        && hook_menu(0x58A44C, menu_preview_paint, &s_origLabel)
        && hook_menu(0x5490FC, menu_box_tick, &s_origTick)
        && hook_menu(0x548B7C, menu_open, &s_origOpen);
    return s_menuInstalled;
}

} // namespace

extern "C" void forge_wildsStyle_attachIfMatched(size_t data_size, void* on_load_sym)
{
    if (data_size != 0x140E000u || !on_load_sym) {
        return;
    }
    const uintptr_t on_load = reinterpret_cast<uintptr_t>(on_load_sym);
    if (on_load < 0xDCC8u) {
        return;
    }
    const uintptr_t nro_base = on_load - 0xDCC8u;

    // Exact opcode verification against Wilds v0.353-FX311 NRO
    const u32* ins_r = reinterpret_cast<const u32*>(nro_base + 0x30E70u);
    const u32* ins_zr = reinterpret_cast<const u32*>(nro_base + 0x30E88u);
    const u32* ins_sup = reinterpret_cast<const u32*>(nro_base + 0x2744Cu);
    if (*ins_r != 0xE1A0E3A2u || *ins_zr != 0xE1A0C322u
        || ins_sup[0] != 0xE2503000u || ins_sup[1] != 0x0A000009u) {
        return;
    }

    const u32* hunter_code = reinterpret_cast<const u32*>(g_mainTextAddr + 0x2A79CCu);
    const u32* chat_code = reinterpret_cast<const u32*>(g_mainTextAddr + 0x678894u);
    if (hunter_code[0] != 0xE92D4FF0u || hunter_code[1] != 0xE24DD014u) {
        return;
    }
    if (chat_code[0] != 0xE92D4070u || chat_code[1] != 0xE1A04000u
        || *reinterpret_cast<const u32*>(g_mainTextAddr + 0x678990u) != 0xEBFF9C1Bu) {
        return;
    }

    if (!install_save_hooks() || !install_menu_hooks()) {
        forge_log_error("[forge] Failed to install Wilds Style menu/save hooks");
        return;
    }

    // Redirect local_supported(void *a) to our standalone style gate (no JIT slot needed).
    forge_hook_create(
        reinterpret_cast<void*>(nro_base + 0x2744Cu),
        reinterpret_cast<void*>(wilds_local_supported_detour),
        nullptr);

    // Prepare runtime-toggleable shoulder patches (start disabled until save/style sync enables them).
    const u32 new_r = 0xE1A0E4A2u;  // lsr lr, r2, #9 (physical ZR -> ML_R)
    const u32 new_zr = 0xE1A0C222u; // lsr ip, r2, #4 (physical R  -> ML_ZR)
    s_padPatchR = forge_patch_create(static_cast<u32>(nro_base + 0x30E70u), &new_r, 4, false);
    s_padPatchZR = forge_patch_create(static_cast<u32>(nro_base + 0x30E88u), &new_zr, 4, false);
    s_padPatchesActive = false;

    forge_hook_create(const_cast<u32*>(hunter_code), reinterpret_cast<void*>(wilds_layout_read_hunter),
        reinterpret_cast<void**>(&s_origHunterInput));
    forge_hook_create(const_cast<u32*>(chat_code), reinterpret_cast<void*>(wilds_layout_chat_poll),
        reinterpret_cast<void**>(&s_origChatPoll));

    s_wildsLoaded = true;
    extern void forge_crash_registerPluginBase(uintptr_t base, size_t size);
    forge_crash_registerPluginBase(nro_base, data_size);
    wilds_sync_pad_patches();
    forge_log_info("[forge] Standalone Wilds Style (7th style) + toggleable ZR/R layout installed");
}

extern "C" void forge_wildsStyle_onUpdate(void)
{
    if (s_wildsLoaded) {
        wilds_sync_pad_patches();
    }
}

extern "C" bool forge_wildsStyle_isLoaded(void)
{
    return s_wildsLoaded;
}

extern "C" bool forge_wildsStyle_isSelected(void)
{
    return s_wildsLoaded && wilds_style_selected() != 0;
}
