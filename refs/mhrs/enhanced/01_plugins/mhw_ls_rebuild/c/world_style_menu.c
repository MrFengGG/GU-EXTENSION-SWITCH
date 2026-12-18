#include "world_style_menu.h"
#include "world_style_save.h"
#if ML_WORLD_STYLE_ENHANCED
#include "world_settings.h"
#include "world_art_books.h"
#endif

/* Addresses relative to the retail GU main NSO. All UI calls here have only
 * integer/pointer arguments in r0-r3; there are no float or stack arguments. */
typedef uintptr_t Word;
typedef Word (*Call)(Word, Word, Word, Word);
typedef struct { void *target, *detour, *original, *context; void **cell; unsigned has_context; } Hook;
extern Hook forge_hook_create(void *, void *, void **);

static Word main_base, box_controller, preview_label;
static unsigned preview_slot, installed;
static Call original_open, original_tick, original_description;
static Call original_large, original_small, original_preview, original_label;

enum { WORLD_ROW = 6, WORLD_NODE = 0x4e, GUILD_NODE = 7 };
#if ML_WORLD_STYLE_ENHANCED
enum { MENU_UP=0x10, MENU_RIGHT=0x20, MENU_DOWN=0x40, MENU_LEFT=0x80,
       MENU_X=0x1000, MENU_A=0x2000, MENU_B=0x4000 };
/* Keep the native cursor within the seven existing style rows. */
enum { VISIBLE_SETTINGS = WORLD_ROW + 1, BOX_SETTING_COUNT = WORLD_SETTING_COUNT + 2 };
static const unsigned settings_nodes[VISIBLE_SETTINGS]={7,8,9,0xa,0x46,0x47,0x4e};
static const char *const settings_rows[WORLD_SETTING_COUNT][2]={
    {"大居合升刃　关","大居合升刃　开"},
    {"红书连段　大回旋","红书连段　无双"},
    {"蓝书连段　大回旋","蓝书连段　无双"},
    {"红书拔刀　普通","红书拔刀　二连"},
    {"蓝书拔刀　普通","蓝书拔刀　二连"},
    {"气刃Ⅱ后　R本书","气刃Ⅱ后　Y本书"},
    {"见切成功后　R大回旋","见切成功后　Y大回旋"},
    {"红书纳刀　特殊纳刀","红书纳刀　神威居合"},
    {"蓝书纳刀　特殊纳刀","蓝书纳刀　神威居合"}
};
static const char *const settings_help[WORLD_SETTING_COUNT][2]={
    {"大居合保持当前刃色。","大居合反击成功并命中怪物时升刃。"},
    {"红书接气刃斩Ⅲ和大回旋。","红书接一文字斩和无双气刃斩。"},
    {"蓝书接气刃斩Ⅲ和大回旋。","蓝书接一文字斩和无双气刃斩。"},
    {"红书移动中按 X 使用普通拔刀斩。","红书移动中按 X 使用拔刀二连斩。"},
    {"蓝书移动中按 X 使用普通拔刀斩。","蓝书移动中按 X 使用拔刀二连斩。"},
    {"气刃斩Ⅱ后，R 走本书，Y 走另一条。","气刃斩Ⅱ后，Y 走本书，R 走另一条。"},
    {"看破成功并回身命中后，R 接大回旋，Y 接无双。","看破成功并回身命中后，Y 接大回旋，R 接无双。"},
    {"红书同时按 R 和 B 接特殊纳刀。","红书同时按 R 和 B 接神威居合。"},
    {"蓝书同时按 R 和 B 接特殊纳刀。","蓝书同时按 R 和 B 接神威居合。"}
};
enum { SETTINGS_PAGE=1, BOOKS_PAGE=2 };
static const char *const art_book_names[]={"红书狩技","蓝书狩技"};
static unsigned editing_settings, first_setting, art_picker, art_return_page;
#endif
static Word word(Word obj, unsigned off) { return *(Word *)(obj + off); }
static unsigned char *byte_at(Word obj, unsigned off) { return (unsigned char *)(obj + off); }
static Word native(unsigned offset, Word a, Word b, Word c, Word d)
{
    return ((Call)(main_base + offset))(a, b, c, d);
}
static const char *world_name(void)
{
    return "世界风格";
}
static void set_text(Word ui, unsigned node, unsigned part, const char *value)
{
    native(0x56ea08, ui, node, part, (Word)value);
}
static unsigned is_world_choice(Word record)
{
    Word manager = word(main_base, 0x1885b58);
    return record && manager && native(0x275a30, manager, 0, 0, 0) == record
        && *byte_at(record, 1241) == 0 && world_style_selected();
}
static void label_current(Word menu)
{
    unsigned world = word(menu, 104) == 0 && world_style_selected();
    native(0x56e530, menu, WORLD_NODE, 1, world);
    if (world) {
        native(0x56e530, menu, GUILD_NODE, 1, 0);
        set_text(menu, 0x55, 1, world_name());
    }
}
static Word description(Word down, Word kind, Word row, Word page)
{
    if (!installed || !box_controller || down != word(box_controller, 8) ||
        kind != 0)
        return original_description(down, kind, row, page);
#if ML_WORLD_STYLE_ENHANCED
    if (editing_settings && row < (editing_settings==BOOKS_PAGE?2:VISIBLE_SETTINGS)) {
        row += editing_settings==BOOKS_PAGE?WORLD_SETTING_COUNT:first_setting;
        Word result = original_description(down, kind, 0, page);
        if(row>=WORLD_SETTING_COUNT){
            set_text(down,2,2,art_book_names[row-WORLD_SETTING_COUNT]);
            set_text(down,3,2,"按 A 打开狩技装备。每书两个狩技槽，可分别设置 SP。");
            return result;
        }
        unsigned value = gu_native_mod_settings_v1(WORLD_SETTINGS_READ, row, 0);
        set_text(down, 2, 2, "世界风格设置　左右调整　B 返回");
        set_text(down, 3, 2, settings_help[row][value]);
        return result;
    }
#endif
    if (row != WORLD_ROW)
        return original_description(down, kind, row, page);
    /* Refresh the panel's native visibility and page state using a valid row.
     * The original has six-element description tables for this list. */
    Word result = original_description(down, kind, 0, page);
    set_text(down, 2, 2, world_name());
#if ML_WORLD_STYLE_ENHANCED
    set_text(down, 3, 2, "使用太刀时可从攻击派生纳刀与居合。按 X 打开设置。");
#else
    set_text(down, 3, 2, "使用太刀时，可从攻击派生特殊纳刀与居合。");
#endif
    return result;
}
static void extend_list(Word box, unsigned restore_selection)
{
    Word menu = word(box, 4), list = word(menu, 88);
    Word cursor = box + 12;
    unsigned row = *byte_at(cursor, 13);
    native(0x54edec, cursor, WORLD_ROW + 1, 1, 0);
    *byte_at(cursor, 13) = restore_selection && word(menu, 104) == 0 && world_style_selected()
        ? WORLD_ROW : row;
    native(0x5c5500, list, WORLD_ROW + 1, 0, 0);
    set_text(menu, WORLD_NODE, 2, world_name());
    label_current(menu);
    native(0x548e24, box, 0, 0, 0);
}
static Word open_menu(Word box, Word menu, Word down, Word flags)
{
    Word result = original_open(box, menu, down, flags);
    if (installed && menu && down && word(box, 128) == 1) {
        box_controller = box;
#if ML_WORLD_STYLE_ENHANCED
        editing_settings = art_picker = 0;
        world_art_menu_end();
#endif
        extend_list(box, 1);
    }
    return result;
}
static void begin_confirmation(Word box)
{
    *byte_at(box, 120) = 0;
    *(Word *)(box + 128) = 2;
    native(0x54ecc0, box + 12, 0, 0, 0);
    native(0x54ecc0, box + 84, 0, 0, 0);
    native(0x54f260, 0, 1, 0, 0);
    native(0x54ecc0, box + 12, 1, 0, 0);
    native(0x54ecc0, box + 84, 1, 0, 0);
}
#if ML_WORLD_STYLE_ENHANCED
/* The equipment box refreshes its bottom help separately, after box_tick.
 * Fill its native message cache first so its next tick keeps our text. */
static void settings_prompt(Word box,const char *text)
{
    Word gui=word(word(main_base,0x1838bd8),0);
    Word screen=gui?native(0x55d2b4,gui,0,0,0):0;
    Word help=screen?native(0x65cb3c,screen,4,0,0):0;
    if(!help)return;
    *(unsigned short *)(help+0x5a)=0;
    native(0x54a7b0,box,0,0,0);
    if(text){
        Call draw=(Call)word(word(help,0),0x64);
        draw(help,(Word)text,0,0);
    }
}
static void paint_settings(Word box)
{
    Word menu = word(box, 4);
    unsigned count=editing_settings==BOOKS_PAGE?2:VISIBLE_SETTINGS;
    if(editing_settings==BOOKS_PAGE){
        unsigned book=*byte_at(box,25);
        if(world_art_menu_begin(book)){
            Word actor=native(0x2772c4,word(main_base,0x1885b58),0,0,0);
            native(0x638d34,menu,actor,0,0);
            world_art_menu_end();
        }
    }
    for (unsigned i = 0; i < count; ++i) {
        unsigned row=(editing_settings==BOOKS_PAGE?WORLD_SETTING_COUNT:first_setting)+i;
        const char *label;
        if(row>=WORLD_SETTING_COUNT)label=art_book_names[row-WORLD_SETTING_COUNT];
        else label=settings_rows[row][gu_native_mod_settings_v1(WORLD_SETTINGS_READ,row,0)];
        native(0x56e530, menu, settings_nodes[i], 1, 0);
        set_text(menu, settings_nodes[i], 2, label);
    }
    native(0x548e24, box, 0, 0, 0);
}
static void show_settings(Word box,unsigned page,unsigned selected)
{
    unsigned count=page==BOOKS_PAGE?2:VISIBLE_SETTINGS;
    editing_settings=page;
    first_setting=selected<count?0:selected+1-count;
    native(0x54edec,box+12,count,1,0);
    *byte_at(box,25)=selected-first_setting;
    Word menu=word(box,4);
    native(0x5c5500,word(menu,88),count,0,0);
    set_text(menu,5,3,page==BOOKS_PAGE?"选择狩技书页":"世界风格设置");
    paint_settings(box);
    settings_prompt(box,page==BOOKS_PAGE?"请选择书页。":"请选择世界风格设置。");
}
static void open_art_picker(Word box,unsigned book)
{
    if(!world_art_menu_begin(book)){
        native(0x54f260,0,3,0,0);
        set_text(word(box,8),3,2,"请先装备太刀和世界风格，再设置两书狩技。");
        return;
    }
    art_picker=book+1;
    art_return_page=editing_settings;
    editing_settings=0;
    *byte_at(box,25)=0;
    native(0x549e24,box,0,0,0);
    native(0x548f94,box,5,0,0);
    native(0x54edec,box+12,2,1,0);
    set_text(word(box,4),5,3,art_book_names[book]);
    set_text(word(box,4),0x55,1,art_book_names[book]);
    native(0x54f260,0,1,0,0);
}
static void update_settings(Word box, Word pad)
{
    unsigned pressed = word(pad,27644);
    if (pressed & MENU_B) {
        Word menu = word(box, 4);
        editing_settings = 0;
        /* Restore the six localized style names via the message table
         * used by native 638d34 for the currently equipped style. */
        Word messages = word(word(main_base, 0x1838bd4), 0);
        for (unsigned i=0; i<WORLD_ROW; ++i) {
            Word message = word(main_base, 0x16398f0 + i*4);
            native(0x56e808, menu, settings_nodes[i], 2,
                native(0x55bc4c, messages, 1, message, 0));
        }
        native(0x56ea08,menu,5,3,native(0x55bc7c,messages,0x23,3,0));
        native(0x638c20, menu, word(menu,100), word(menu,104), 0);
        *byte_at(box, 25) = WORLD_ROW;
        extend_list(box, 0);
        settings_prompt(box,0);
        native(0x54f260, 0, 2, 0, 0);
        return;
    }
    unsigned row = (editing_settings==BOOKS_PAGE?WORLD_SETTING_COUNT:first_setting) + *byte_at(box,25);
    if (row >= BOX_SETTING_COUNT)
        return;
    if (pressed & (MENU_LEFT|MENU_RIGHT|MENU_A)) {
        if(row>=WORLD_SETTING_COUNT){
            if(pressed&MENU_A)open_art_picker(box,row-WORLD_SETTING_COUNT);
            return;
        }
        unsigned old = gu_native_mod_settings_v1(WORLD_SETTINGS_READ, row, 0);
        unsigned value = (pressed&MENU_A) ? !old : (pressed&MENU_RIGHT)!=0;
        if (value != old) {
            unsigned saved = gu_native_mod_settings_v1(WORLD_SETTINGS_WRITE, row, value);
            native(0x54f260, 0, saved?6:3, 0, 0);
            paint_settings(box);
            if (!saved) set_text(word(box,8),3,2,"设置保存失败，请重试。");
        }
        return;
    }
    unsigned move = pressed&(MENU_UP|MENU_DOWN);
    if (move) {
        if(editing_settings==BOOKS_PAGE){
            *byte_at(box,25)=1-*byte_at(box,25);
            paint_settings(box);
            return;
        }
        row = (row + ((move & MENU_DOWN) ? 1 : BOX_SETTING_COUNT-1)) % BOX_SETTING_COUNT;
        unsigned old_first = first_setting;
        if (row < first_setting)
            first_setting = row;
        else if (row >= first_setting + VISIBLE_SETTINGS)
            first_setting = row + 1 - VISIBLE_SETTINGS;
        *byte_at(box,25) = row - first_setting;
        if (first_setting != old_first)
            paint_settings(box);
        else
            native(0x548e24, box, 0, 0, 0);
    }
}
#endif
static Word box_tick(Word box, Word b, Word c, Word d)
{
    if (!installed || box != box_controller)
        return original_tick(box, b, c, d);
    unsigned state = word(box, 128), row = *byte_at(box, 25);
    unsigned world_row = row == WORLD_ROW;
    if (state == 1) {
        Word pad = word(main_base, 0x188c670);
#if ML_WORLD_STYLE_ENHANCED
        if (editing_settings) {
            if (pad) update_settings(box, pad);
            return 1;
        }
        if (pad && world_row && (word(pad,27644)&(MENU_A|MENU_X))==MENU_X &&
            gu_native_mod_settings_v1(WORLD_SETTINGS_COUNT,0,0)==WORLD_SETTING_COUNT) {
            show_settings(box,SETTINGS_PAGE,0);
            native(0x54f260,0,1,0,0);
            return 1;
        }
#endif
        if ((word(pad, 27644) & 0x2000) &&
            (world_row || (row == 0 && world_style_selected()))) {
            if (world_row && world_style_selected() && word(word(box, 4), 104) == 0) {
#if ML_WORLD_STYLE_ENHANCED
                if(word(word(box,4),100)==7){
                    show_settings(box,BOOKS_PAGE,0);
                    native(0x54f260,0,1,0,0);
                    return 1;
                }
#endif
                *byte_at(box, 25) = 0;
                return original_tick(box, b, c, d);
            }
            begin_confirmation(box);
            return 1;
        }
    }
    /* Only the cursor uses 6. GU's apply path indexes a six-row table and
     * passes the result to the equipment, arts and actor dispatch routines. */
    if (state == 3 && world_row)
        *byte_at(box, 25) = 0;
    Word result = original_tick(box, b, c, d);
    unsigned next = word(box, 128);
#if ML_WORLD_STYLE_ENHANCED
    if(art_picker){
        unsigned saved=world_art_menu_flush();
        if(next==1||!next){
            unsigned book=art_picker-1;
            art_picker=0;
            world_art_menu_end();
            if(next==1){
                show_settings(box,art_return_page,art_return_page==BOOKS_PAGE?book:WORLD_SETTING_COUNT+book);
                return result;
            }
        }else{
            if(next==5||next==7){
                if(next!=state){
                    unsigned slot=*byte_at(box,25);
                    native(0x54edec,box+12,2,1,0);
                    *byte_at(box,25)=slot<2?slot:0;
                }
            }
            set_text(word(box,4),0x55,1,art_book_names[art_picker-1]);
            if(!saved){
                native(0x548f94,box,5,0,0);
                set_text(word(box,8),3,2,"狩技设置保存失败。");
            }
            return result;
        }
    }
    if(state==4&&next==5&&world_style_selected()&&word(word(box,4),100)==7){
        native(0x548f94,box,1,0,0);
        show_settings(box,BOOKS_PAGE,0);
        return result;
    }
#endif
    if (state == 3 && next == 4)
        world_style_select(world_row);
    if (next == 1 && next != state)
        extend_list(box, 0);
    if (next == 5 && next != state)
        label_current(word(box, 4));
    if (!next)
        box_controller = 0;
    return result;
}
static Word status_large(Word ui, Word record, Word detail, Word d)
{
    Word result = original_large(ui, record, detail, d);
    if (installed && is_world_choice(record)) {
        set_text(ui, 0x5c, 1, world_name());
        Word cursor = word(ui, 80);
        if (detail && cursor && *byte_at(cursor, 13) == 0) {
            set_text(ui, 0x14, 1, world_name());
            set_text(ui, 0x14, 2, "使用太刀时，可从攻击派生特殊纳刀与居合。");
        }
    }
    return result;
}
static Word status_small(Word ui, Word b, Word c, Word d)
{
    Word result = original_small(ui, b, c, d);
    if (installed && is_world_choice(word(ui, 76)))
        set_text(ui, 0x69, 2, world_name());
    return result;
}
static Word preview_bind(Word panel, Word slot, Word c, Word d)
{
    Word result = original_preview(panel, slot, c, d);
    preview_label = native(0x65cb3c, panel, 22, 0, 0);
    preview_slot = slot;
    /* My Set's expanded panel uses a formatted text line on child 21. */
    if (installed && word(panel, 840) && world_style_set_selected(slot)) {
        Word ui = native(0x65cb3c, panel, 21, 0, 0);
        if (ui && word(ui, 76) == panel + 3052 && *byte_at(panel + 3052, 1241) == 0)
            set_text(ui, 2, 3, world_name());
    }
    return result;
}
static Word preview_paint(Word ui, Word b, Word c, Word d)
{
    Word result = original_label(ui, b, c, d);
    if (installed && ui == preview_label && word(ui, 76) == 0 && world_style_set_selected(preview_slot))
        set_text(ui, 0, 3, world_name());
    return result;
}
static unsigned hook(unsigned offset, Call replacement, Call *original)
{
    forge_hook_create((void *)(main_base + offset), (void *)replacement, (void **)original);
    return *original != 0;
}
unsigned world_style_menu_install(uintptr_t base)
{
    if (installed) return 1;
    main_base = base;
    installed = hook(0x6394b8, description, &original_description)
        && hook(0x62fb78, status_large, &original_large)
        && hook(0x633450, status_small, &original_small)
        && hook(0x72d3d8, preview_bind, &original_preview)
        && hook(0x58a44c, preview_paint, &original_label)
        && hook(0x5490fc, box_tick, &original_tick)
        && hook(0x548b7c, open_menu, &original_open);
    return installed;
}
