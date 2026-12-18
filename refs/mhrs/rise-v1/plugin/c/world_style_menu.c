#include "rise_ls_locale.h"
#include "world_style_menu.h"
#include "world_style_save.h"
#if ML_WORLD_STYLE_ENHANCED
#include "world_settings.h"
#endif

/* Addresses relative to the retail GU main NSO. All UI calls here have only
 * integer/pointer arguments in r0-r3; there are no float or stack arguments. */
typedef uintptr_t Word;
typedef Word (*Call)(Word, Word, Word, Word);
typedef struct { void *target, *detour, *original, *context; void **cell; unsigned has_context; } Hook;
extern Hook forge_hook_create(void *, void *, void **);

static Word main_base, box_controller, preview_label;

extern Word forge_mem_getMainTextAddr(void);
unsigned ml_ls_use_english(void)
{
    /* GU 1.4.0: f_20ab58 copies the saved text locale into sGUI+0x24.
     * The relocated GOT entry points to the sGUI singleton cell. */
    Word base = main_base ? main_base : forge_mem_getMainTextAddr();
    Word cell = base ? *(const Word *)(base + 0x1838eb8u) : 0;
    Word gui = cell ? *(const Word *)cell : 0;
    unsigned language = gui ? *(const volatile unsigned *)(gui + 0x24u) : 1;
    return language != 7 && language != 8;
}
static unsigned preview_slot, installed;
static Call original_open, original_tick, original_description;
static Call original_large, original_small, original_preview, original_label;

enum { GUILD_NODE = 7 };
static unsigned rise_row=6;
#define WORLD_ROW rise_row
#define WORLD_NODE (0x4e + rise_row - 6)
#if ML_WORLD_STYLE_ENHANCED
enum { MENU_UP=0x10, MENU_DOWN=0x40, MENU_L=0x100, MENU_R=0x200,
       MENU_X=0x1000, MENU_A=0x2000, MENU_B=0x4000 };
enum { BOOK_CLOSED, BOOK_PAGE, BOOK_COMMON, BOOK_PICKER };
enum { BOOK_HINTS_SETTING=WORLD_SETTING_COUNT };
extern unsigned rise_ls_button_hints(void);
extern unsigned rise_ls_set_button_hints(unsigned visible);
static const unsigned settings_nodes[]={7,8,9,0xa,0x46,0x47};
static const char *const book_names_zh[]={"红书替换技","蓝书替换技"};
static const char *const book_names_en[]={"Red Scroll","Blue Scroll"};
#define book_names (*(ml_ls_use_english() ? &book_names_en : &book_names_zh))
struct BookRow {
    const char *title, *help;
    unsigned first_setting, count;
    const char *choices[4];
};
static const struct BookRow book_rows_zh[]={
    {"拔刀攻击","移动中按 X 拔刀攻击。",2,2,{"踏步斩","拔刀二连斩"}},
    {"气刃连段","气刃斩连段后半段的收招。",0,2,{"气刃大回旋斩连段","气刃无双斩连段"}},
    {"纳刀攻击","攻击后按气刃键＋B 纳刀。",4,2,{"特殊纳刀连段","神威居合"}},
    {"铁虫丝技 ZL+X","持刀时按 ZL+X 发动。",WORLD_RED_SILK_X,3,{"刚气刃斩","樱花铁虫气刃斩","飞翔踢"}},
    {"铁虫丝技 ZL+A","持刀时按 ZL+A 发动。",WORLD_RED_SILK_A,2,{"水月架势","圆月"}},
    {"太刀共用设置","设置纳刀速度、翔虫使、回避距离及操作。",0,0,{0}},
};
static const struct BookRow book_rows_en[]={
    {"Draw Attack","Press X while moving to draw and attack.",2,2,{"Step Slash","Drawn Double Slash"}},
    {"Spirit Combo","Choose the finisher for your Spirit Blade combo.",0,2,{"Spirit Roundslash Combo","Spirit Reckoning Combo"}},
    {"Sheathe Combo","After attacking, press Spirit + B to sheathe.",4,2,{"Special Sheathe Combo","Sacred Sheathe Combo"}},
    {"Silkbind ZL+X","Press ZL + X with your weapon drawn.",WORLD_RED_SILK_X,3,{"Tempered Spirit Blade","Silkbind Sakura Slash","Soaring Kick"}},
    {"Silkbind ZL+A","Press ZL + A with your weapon drawn.",WORLD_RED_SILK_A,2,{"Serene Pose","Harvest Moon"}},
    {"Long Sword Settings","Set sheathing, Wirebugs, evasion and controls.",0,0,{0}},
};
#define book_rows (*(ml_ls_use_english() ? &book_rows_en : &book_rows_zh))
static const struct BookRow common_rows_zh[]={
    {"特殊纳刀速度","朱苍两书共用。选用《曙光》相应纳刀术等级的入鞘动作。",WORLD_SPECIAL_QUICK_SHEATHE_LEVEL,4,
        {"无纳刀术","纳刀术 Lv1","纳刀术 Lv2","纳刀术 Lv3"}},
    {"神威居合纳刀速度","朱苍两书共用。影响神威居合的入鞘和蓄力起手。",WORLD_SACRED_QUICK_SHEATHE_LEVEL,4,
        {"无纳刀术","纳刀术 Lv1","纳刀术 Lv2","纳刀术 Lv3"}},
    {"显示按键提示","在任务内显示底部按键及虫技提示。",BOOK_HINTS_SETTING,2,
        {"关闭","开启"}},
    {"冲刺与气刃键","原生共用肩键。分离时 R 冲刺和收刀，ZR 气刃。",WORLD_SPLIT_DASH_WEAPON,2,
        {"原生模式","分离模式"}},
    {"神威蓄力回避距离","只改变神威蓄力中四向垫步的位移。",WORLD_SACRED_EVADE_EXTENDER,4,
        {"无回避距离","回避距离 Lv1","回避距离 Lv2","回避距离 Lv3"}},
    {"翔虫使","Lv2 加快受身冷却，Lv3 另加快地面恢复。三只翔虫常驻，Lv1 无临时虫可延长。",WORLD_WIREBUG_WHISPERER,4,
        {"无翔虫使","翔虫使 Lv1","翔虫使 Lv2","翔虫使 Lv3"}},
    {"大居合机制","世界模式按起手刃色计算伤害。反击成功保刃，失败或空挥降一刃。",WORLD_IAI_MODE,2,{"崛起","世界"}},
    {"命中震屏","调整太刀招式和命中的震屏强度。",WORLD_IMPACT_SHAKE,4,{"关闭","弱","标准","强"}},
    {"身体特效亮度","调整气焰、聚气和身体弧光。",WORLD_BODY_LIGHT,4,{"低","适中","标准","强"}},
};
static const struct BookRow common_rows_en[]={
    {"Special Sheathe Speed","Quick Sheathe level for Special Sheathe.\nApplies to both scrolls.",WORLD_SPECIAL_QUICK_SHEATHE_LEVEL,4,
        {"No Quick Sheathe","Quick Sheathe Lv1","Quick Sheathe Lv2","Quick Sheathe Lv3"}},
    {"Sacred Sheathe Speed","Adjusts Sacred Sheathe entry and charge startup.\nApplies to both scrolls.",WORLD_SACRED_QUICK_SHEATHE_LEVEL,4,
        {"No Quick Sheathe","Quick Sheathe Lv1","Quick Sheathe Lv2","Quick Sheathe Lv3"}},
    {"Button Hints","Show button and Silkbind hints during quests.",BOOK_HINTS_SETTING,2,
        {"Off","On"}},
    {"Dash and Spirit","Native: one shoulder button for both.\nSplit: R dashes or sheathes. ZR uses Spirit.",WORLD_SPLIT_DASH_WEAPON,2,
        {"Native","Split"}},
    {"Sacred Sheathe Evade","Sets step distance while charging Sacred Sheathe.\nApplies in all four directions.",WORLD_SACRED_EVADE_EXTENDER,4,
        {"No Evade Extender","Evade Extender Lv1","Evade Extender Lv2","Evade Extender Lv3"}},
    {"Wirebug Whisperer","Lv2: faster Wirefall recovery.\nLv3: also faster ground recovery.\nAll three Wirebugs are permanent.",WORLD_WIREBUG_WHISPERER,4,
        {"No Wirebug Whisperer","Wirebug Whisperer Lv1","Wirebug Whisperer Lv2","Wirebug Whisperer Lv3"}},
    {"Iai Spirit Slash","World uses the starting spirit level.\nKeep it on a counter. Lose one on failure.",WORLD_IAI_MODE,2,{"Rise","World"}},
    {"Impact Shake","Long Sword action and hit shake.",WORLD_IMPACT_SHAKE,4,{"Off","Light","Normal","Strong"}},
    {"Body FX Brightness","Adjust aura and charge brightness.",WORLD_BODY_LIGHT,4,{"Low","Medium","Normal","Strong"}},
};
#define common_rows (*(ml_ls_use_english() ? &common_rows_en : &common_rows_zh))
enum { BOOK_ROW_COUNT=sizeof(book_rows)/sizeof(book_rows[0]) };
enum { COMMON_ROW_COUNT=sizeof(common_rows)/sizeof(common_rows[0]), BOOK_COMMON_ROW=BOOK_ROW_COUNT-1 };
enum { COMMON_SPLIT=4, NODE_CAP=sizeof(settings_nodes)/sizeof(settings_nodes[0]) };
_Static_assert(COMMON_SPLIT<=NODE_CAP && COMMON_ROW_COUNT-COMMON_SPLIT<=NODE_CAP && BOOK_ROW_COUNT<=NODE_CAP,"Equipment box overflow");
static unsigned common_offset;
static unsigned editing_settings, edit_book, pick_row, picker_parent, detail_pages_visible;
static unsigned art_panel_hidden, art_window_visible, art_list_visible;
static const struct BookRow *settings_row(unsigned view,unsigned row)
{
    return view==BOOK_COMMON?common_rows+common_offset+row:book_rows+row;
}
static unsigned settings_count(unsigned view)
{
    return view==BOOK_COMMON?(common_offset?COMMON_ROW_COUNT-COMMON_SPLIT:COMMON_SPLIT):BOOK_ROW_COUNT;
}
static unsigned settings_choice(const struct BookRow *setting,unsigned page)
{
    unsigned index=setting->first_setting;
    if(index==BOOK_HINTS_SETTING)return rise_ls_button_hints()!=0;
    unsigned value=gu_native_mod_settings_v1(WORLD_SETTINGS_READ,index+page,0);
    return value<setting->count?value:0;
}
static unsigned selected_choice(unsigned view,unsigned row)
{
    return settings_choice(settings_row(view,row),view==BOOK_COMMON?0:edit_book);
}

const char *ml_ls_book_label(unsigned page,unsigned row)
{
    return row<BOOK_COMMON_ROW?book_rows[row].choices[settings_choice(&book_rows[row],page)]:"";
}
#endif
static Word word(Word obj, unsigned off) { return *(Word *)(obj + off); }
static unsigned char *byte_at(Word obj, unsigned off) { return (unsigned char *)(obj + off); }
static Word native(unsigned offset, Word a, Word b, Word c, Word d)
{
    return ((Call)(main_base + offset))(a, b, c, d);
}
static const char *world_name(void)
{
#if ML_WORLD_STYLE_ENHANCED
    return LS_TEXT("崛起风格","Rise Style");
#else
    return LS_TEXT("世界风格","World Style");
#endif
}
static void set_text(Word ui, unsigned node, unsigned part, const char *value)
{
    native(0x56ea08, ui, node, part, (Word)value);
}
static unsigned is_world_choice(Word record)
{
    Word manager = word(main_base, 0x1885b58);
    return record && manager && native(0x275a30, manager, 0, 0, 0) == record
#if ML_WORLD_STYLE_ENHANCED
        && *byte_at(record,0x4d4)==7
#endif
        && *byte_at(record, 1241) == 0 && world_style_selected();
}
static void label_current(Word menu)
{
    unsigned world = word(menu, 104) == 0 && world_style_selected();
    native(0x56e530, menu, WORLD_NODE, 1, world);
    if (world) {
        if(rise_row==7)native(0x56e530,menu,0x4e,1,0);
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
    if (editing_settings) {
        Word result = original_description(down,kind,0,page);
        native(0x56e528,down,6,0,0);
        unsigned parent=editing_settings==BOOK_PICKER?picker_parent:editing_settings;
        unsigned group=editing_settings==BOOK_PICKER?pick_row:row;
        if(group<settings_count(parent)){
            const struct BookRow *skill=settings_row(parent,group);
            unsigned value=editing_settings==BOOK_PICKER?row:selected_choice(parent,group);
            set_text(down,2,2,value<skill->count?skill->choices[value]:skill->title);
            set_text(down,3,2,skill->help);
        }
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
    set_text(down,3,2,world_style_selected()?LS_TEXT("按 A 设置替换技。","Press A to choose Switch Skills."):
        LS_TEXT("装备崛起风格后可设置朱之书和苍之书的替换技。","Equip Rise Style to edit both scrolls."));
#else
    set_text(down, 3, 2, LS_TEXT("使用太刀时，可从攻击派生特殊纳刀与居合。","Chain Long Sword attacks into Special Sheathe and Iai slashes."));
#endif
    return result;
}
static void extend_list(Word box, unsigned restore_selection)
{
    Word menu = word(box, 4), list = word(menu, 88);
    Word cursor = box + 12;
    unsigned row = *byte_at(cursor, 13);
    native(0x54edec, cursor, WORLD_ROW + 1, 1, 0);
    if(rise_row==7)native(0x54ee34,cursor,8,3,0);
    *byte_at(cursor, 13) = restore_selection && word(menu, 104) == 0 && world_style_selected()
        ? WORLD_ROW : row;
    native(0x5c5500, list, WORLD_ROW + 1, 0, 0);
    set_text(menu, WORLD_NODE, 2, world_name());
    label_current(menu);
    if(rise_row!=7 || *byte_at(cursor,13)!=6)
        native(0x548e24, box, 0, 0, 0);
}
#if ML_WORLD_STYLE_ENHANCED
void ml_ls_restore_style_rows(Word box) { extend_list(box,0); }
static void art_panel(Word menu,unsigned hide)
{
    if(hide && !art_panel_hidden){
        art_window_visible=native(0x545600,word(menu,0x24),12,0,0);
        art_list_visible=native(0x545600,word(menu,0x24),13,0,0);
        art_panel_hidden=1;
    }
    if(art_panel_hidden){
        native(0x56e528,menu,12,hide?0:art_window_visible,0);
        native(0x56e528,menu,13,hide?0:art_list_visible,0);
        if(!hide)art_panel_hidden=0;
    }
}
#endif
static Word open_menu(Word box, Word menu, Word down, Word flags)
{
    Word result = original_open(box, menu, down, flags);
#if ML_WORLD_STYLE_ENHANCED
    Word manager=word(main_base,0x1885b58);
    Word eq=manager?native(0x275a30,manager,0,0,0):0;
    box_controller=0;
    art_panel_hidden=0;
    if(!eq||*byte_at(eq,0x4d4)!=7)return result;
#endif
    if (installed && menu && down && word(box, 128) == 1) {
        /* SDK configures its rows inside original_open. Preserve its seventh
         * row and never expand the single-row registered weapon screen. */
        unsigned total=*(uint16_t *)(box+32);
        if(total==1 || total>7 || word(menu,100)!=7)return result;
        rise_row=total==7?7:6;
        box_controller = box;
#if ML_WORLD_STYLE_ENHANCED
        editing_settings = BOOK_CLOSED;
        edit_book = pick_row = 0;
#endif
        extend_list(box, 1);
#if ML_WORLD_STYLE_ENHANCED
        art_panel(menu,rise_row==7 || *byte_at(box,25)==WORLD_ROW);
#endif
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
    Word root=word(main_base,0x1838bd8);
    Word gui=root?word(root,0):0;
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
/* The shield-axe menu adds child 3 to the shared style_name scene.
 * Keep the native detail box usable if another village archive wins priority. */
static unsigned has_value_column(Word menu)
{
    Word layout=word(menu,0x24);
    Word rows=layout?word(layout,0xf8):0;
    Word row=rows?word(rows,4*settings_nodes[0]):0;
    Word root=row?word(row,0xdc):0;
    Word scene=root?word(root,0x9c):0;
    return scene && *(const uint16_t *)(scene+4)==4;
}
static void clear_values(Word menu)
{
    if((editing_settings==BOOK_PAGE || editing_settings==BOOK_COMMON) && has_value_column(menu))
        for(unsigned i=0;i<BOOK_ROW_COUNT;++i)native(0x56e530,menu,settings_nodes[i],3,0);
}
#define LS_LEVELS {"Off","Lv 1","Lv 2","Lv 3"}
static const struct BookSummary {
    const char *title;
    const char *choices[4];
} book_summary_en[] = {
    {"Draw Attack", {"Step Slash","Double Slash"}},
    {"Spirit Combo", {"Roundslash","Reckoning"}},
    {"Sheathe Combo", {"Special","Sacred"}},
    {"Silkbind ZL+X", {"Tempered Blade","Sakura Slash","Soaring Kick"}},
    {"Silkbind ZL+A", {"Serene Pose","Harvest Moon"}},
    {"Shared Settings", {0}},
}, common_summary_en[] = {
    {"Special Sheathe Speed", LS_LEVELS},
    {"Sacred Sheathe Speed", LS_LEVELS},
    {"Button Hints", {"Off","On"}},
    {"Dash / Spirit", {"Native","Split"}},
    {"Sacred Step Range", LS_LEVELS},
    {"Wirebug Whisperer", LS_LEVELS},
    {"Iai Spirit Slash", {"Rise","World"}},
    {"Impact Shake", {"Off","Light","Normal","Strong"}},
    {"Body FX Brightness", {"Low","Medium","Normal","Strong"}},
};
#undef LS_LEVELS
_Static_assert(sizeof(book_summary_en)/sizeof(*book_summary_en)==BOOK_ROW_COUNT,
               "English scroll overview must match the normal scroll rows");
_Static_assert(sizeof(common_summary_en)/sizeof(*common_summary_en)==COMMON_ROW_COUNT,
               "English settings overview must match the normal settings rows");
static void show_settings_page(Word box,unsigned view,unsigned selected)
{
    Word menu=word(box,4),down=word(box,8);
    if(editing_settings==BOOK_CLOSED)
        detail_pages_visible=native(0x545600,word(down,0x24),6,0,0);
    if(view!=editing_settings)clear_values(menu);
    editing_settings=view;
    art_panel(menu,1);
    native(0x56e528,down,6,0,0);
    const struct BookRow *picker=view==BOOK_PICKER?settings_row(picker_parent,pick_row):0;
    unsigned count=picker?picker->count:settings_count(view);
    unsigned values=!picker && has_value_column(menu);
    unsigned marked=picker?selected_choice(picker_parent,pick_row):BOOK_ROW_COUNT;
    native(0x54edec,box+12,count,1,0);
    *byte_at(box,25)=selected;
    native(0x5c5500,word(menu,88),count,0,0);
    const unsigned english=ml_ls_use_english();
    const struct BookSummary *summary=0;
    if(english && !picker)
        summary=view==BOOK_COMMON?common_summary_en+common_offset:book_summary_en;
    const char *heading=view==BOOK_COMMON || (picker && picker_parent==BOOK_COMMON)
        ?(common_offset?LS_TEXT("太刀共用设置 2/2","Long Sword Settings 2/2"):LS_TEXT("太刀共用设置 1/2","Long Sword Settings 1/2")):book_names[edit_book];
    set_text(menu,5,3,english && picker?picker->title:heading);
    for(unsigned i=0;i<count;++i){
        const struct BookRow *setting=picker?picker:settings_row(view,i);
        native(0x56e530,menu,settings_nodes[i],1,i==marked);
        set_text(menu,settings_nodes[i],2,picker?picker->choices[i]:(summary?summary[i].title:setting->title));
        if(values){
            native(0x56e530,menu,settings_nodes[i],3,setting->count!=0);
            if(setting->count){
                unsigned choice=selected_choice(view,i);
                set_text(menu,settings_nodes[i],3,summary?summary[i].choices[choice]:setting->choices[choice]);
            }
        }
    }
    native(0x548e24,box,0,0,0);
    settings_prompt(box,view==BOOK_PAGE?LS_TEXT("L/R 切换书页  X 共用设置  A 选择  B 返回","L/R Scroll   X Setup   A Edit   B Back"):
        view==BOOK_COMMON?LS_TEXT("L/R 翻页  A 选择  B 返回","L/R Page   A Select   B Back"):LS_TEXT("A 确定  B 返回","A Confirm   B Back"));
}
static void close_settings(Word box)
{
    Word menu=word(box,4);
    clear_values(menu);
    editing_settings=BOOK_CLOSED;
    native(0x56e528,word(box,8),6,detail_pages_visible,0);
    Word owner=word(main_base,0x1838bd4);
    Word messages=owner?word(owner,0):0;
    if(messages){
        for(unsigned i=0;i<6;++i){
            Word message=word(main_base,0x16398f0+i*4);
            native(0x56e808,menu,settings_nodes[i],2,native(0x55bc4c,messages,1,message,0));
        }
    }
    set_text(menu,5,3,LS_TEXT("选择风格","Select Style"));
    native(0x638c20,menu,word(menu,100),word(menu,104),0);
    *byte_at(box,25)=WORLD_ROW;
    extend_list(box,0);
    settings_prompt(box,0);
}
static void update_settings(Word box, Word pad)
{
    unsigned pressed=word(pad,27644),row=*byte_at(box,25);
    if(pressed&MENU_B){
        if(editing_settings==BOOK_PICKER)show_settings_page(box,picker_parent,pick_row);
        else if(editing_settings==BOOK_COMMON)show_settings_page(box,BOOK_PAGE,BOOK_COMMON_ROW);
        else close_settings(box);
        native(0x54f260,0,2,0,0);
    }else if(editing_settings==BOOK_PAGE && (pressed&(MENU_L|MENU_R))){
        edit_book^=1;
        show_settings_page(box,BOOK_PAGE,row);
        native(0x54f260,0,0,0,0);
    }else if(editing_settings==BOOK_PAGE && ((pressed&MENU_X) || ((pressed&MENU_A)&&row==BOOK_COMMON_ROW))){
        common_offset=0;
        show_settings_page(box,BOOK_COMMON,0);
        native(0x54f260,0,1,0,0);
    }else if(editing_settings==BOOK_COMMON && (pressed&(MENU_L|MENU_R))){
        common_offset=common_offset?0:COMMON_SPLIT;
        clear_values(word(box,4));
        show_settings_page(box,BOOK_COMMON,0);
        native(0x54f260,0,1,0,0);
    }else if(pressed&(MENU_UP|MENU_DOWN)){
        native(0x54ee98,box+12,pressed&(MENU_UP|MENU_DOWN),0,0);
        native(0x548e24,box,0,0,0);
    }else if(pressed&MENU_A){
        if(editing_settings!=BOOK_PICKER && row<settings_count(editing_settings)){
            picker_parent=editing_settings;
            pick_row=row;
            show_settings_page(box,BOOK_PICKER,selected_choice(picker_parent,row));
            native(0x54f260,0,1,0,0);
        }else if(editing_settings==BOOK_PICKER){
            const struct BookRow *setting=settings_row(picker_parent,pick_row);
            if(row<setting->count){
                unsigned index=setting->first_setting+(picker_parent==BOOK_COMMON?0:edit_book);
                unsigned saved=index==BOOK_HINTS_SETTING?rise_ls_set_button_hints(row):
                    gu_native_mod_settings_v1(WORLD_SETTINGS_WRITE,index,row);
                native(0x54f260,0,saved?6:3,0,0);
                if(saved)show_settings_page(box,picker_parent,pick_row);
                else set_text(word(box,8),3,2,LS_TEXT("设置保存失败，请重试。","Could not save settings. Please try again."));
            }
        }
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
        if (pad && world_row && world_style_selected() && word(word(box,4),104)==0 &&
            (word(pad,27644)&(MENU_A|MENU_X)) &&
            gu_native_mod_settings_v1(WORLD_SETTINGS_COUNT,0,0)==WORLD_SETTING_COUNT) {
            show_settings_page(box,BOOK_PAGE,0);
            native(0x54f260,0,1,0,0);
            return 1;
        }
#endif
        if (pad && (word(pad, 27644) & 0x2000) &&
            (world_row || (row == 0 && world_style_selected()))) {
            if (world_row && world_style_selected() && word(word(box, 4), 104) == 0) {
                *byte_at(box, 25) = 0;
                return original_tick(box, b, c, d);
            }
            begin_confirmation(box);
            return 1;
        }
    }
    /* Only the cursor uses the extra row. GU's apply path indexes a six-row table and
     * passes the result to the equipment, arts and actor dispatch routines. */
    if (state == 3 && world_row)
        *byte_at(box, 25) = 0;
    Word result = original_tick(box, b, c, d);
    unsigned next = word(box, 128);
#if ML_WORLD_STYLE_ENHANCED
    if(state==4&&next==5&&world_style_selected()&&word(word(box,4),100)==7){
        native(0x548f94,box,1,0,0);
        show_settings_page(box,BOOK_PAGE,0);
        return result;
    }
#endif
#if ML_WORLD_STYLE_ENHANCED
    /* Eight rows reach the Arts preview. Restore it for the Arts screen. */
    if(next==1)art_panel(word(box,4),rise_row==7 || *byte_at(box,25)==WORLD_ROW);
    else if(next==5 && state!=5 && rise_row==7)art_panel(word(box,4),0);
#endif
    if (state == 3 && next == 4)
        world_style_select(world_row);
    if ((state==2 || state==1) && next==5)
        world_style_select(0);
    if (state==1 && next==1 && rise_row==7 && !world_row && *byte_at(box,25)==7)
        native(0x548e24,box,0,0,0);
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
            set_text(ui, 0x14, 2, LS_TEXT("使用太刀时，可从攻击派生特殊纳刀与居合。","Chain Long Sword attacks into Special Sheathe and Iai slashes."));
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
        if (ui && word(ui, 76) == panel + 3052 && *byte_at(panel + 3052, 1241) == 0
#if ML_WORLD_STYLE_ENHANCED
            && *byte_at(panel+3052,0x4d4)==7
#endif
        )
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
