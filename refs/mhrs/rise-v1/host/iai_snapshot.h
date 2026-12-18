#ifndef IAI_SNAPSHOT_H
#define IAI_SNAPSHOT_H

#include <stdint.h>

enum { IAI_EXTENDED=2, IAI_SPIRIT=4, IAI_SACRED=8, IAI_WATER_CUT=16, IAI_TEMPERED_SILK=32, IAI_SHEATHE=64, IAI_FORESIGHT=128,
       IAI_SACRED_CHARGE=256, IAI_SACRED_CHARGE_PERIOD=360, IAI_SACRED_BURST_ANCHORS=3,
       IAI_HARVEST_CAST=512, IAI_HARVEST_FIELD=1024, IAI_HARVEST_PERIMETER=2048,
       IAI_HARVEST_PERIMETER_POINTS=49, IAI_SACRED_SHEATHE_LIGHT=4096,
       IAI_SACRED_SHEATHE_LIFE=52,
       IAI_WEAPON_RIBBON=16384, IAI_WEAPON_RIBBON_SLOTS=3, IAI_WEAPON_RIBBON_LIFE=68,
       IAI_CUT_FLASH=32768, IAI_CUT_FLASH_SLOTS=16, IAI_CUT_FLASH_LIFE=13,
       IAI_SCROLL_LIGHT=65536, IAI_SCROLL_LIGHT_EPV=34500,
       IAI_SCROLL_LIGHT_START=40, IAI_SCROLL_LIGHT_CLOUD=50, IAI_SCROLL_LIGHT_SIGN_END=70,
       IAI_SCROLL_TAIL_FOLLOW=56, IAI_SCROLL_TAIL_RELEASE=62,
       IAI_SCROLL_LIGHT_END=88, IAI_SCROLL_NATIVE_ACTION=253,
       IAI_AIKI_LIGHT=131072, IAI_AIKI_READY_EPV=30359, IAI_AIKI_SUCCESS_EPV=30360,
       IAI_AIKI_SUCCESS_LIGHT_LIFE=6, IAI_AIKI_SUCCESS_OPTICS_LIFE=8, IAI_TEMPERED_ARM_EPV=34030,
       IAI_HARVEST_TOUCH=262144, IAI_HARVEST_TOUCH_EPV=3005, IAI_HARVEST_TOUCH_LIFE=30,
       IAI_SACRED_RELEASE_LIGHT=524288, IAI_SACRED_RELEASE_FIRST=2010, IAI_SACRED_RELEASE_LAST=2012,
       IAI_SACRED_RELEASE_LIFE=16,
       IAI_SACRED_CLOSE_BLADE=1048576, IAI_SACRED_CLOSE_GLOW=2020, IAI_SACRED_CLOSE_FLASH=2021,
       IAI_SACRED_CLOSE_GLOW_KEYS=31, IAI_SACRED_CLOSE_FLASH_LIFE=22,
       IAI_HELM_FLASH=10100, IAI_SAKURA_FLASH=25011,
       IAI_HARVEST_WRIST_FRAMES=96, IAI_HARVEST_HAND_END=110, IAI_HARVEST_WARNING_RADIUS=1450,
       IAI_HARVEST_FIELD_BIRTH=88, IAI_HARVEST_FIELD_FRAMES=7, IAI_HARVEST_CAST_FRAMES=234,
       IAI_WATER_STANCE_END=180,
       IAI_TEMPERED_SILK_EPV=34600, IAI_SHEATHE_FIRST=10200, IAI_SHEATHE_LAST=10201,
       IAI_SPIRIT_SLOTS=8, IAI_SHEATHE_SLOTS=3, IAI_COUNTER_SLOTS=2, IAI_COUNTER_DECISION_FRAME=18,
       IAI_FIELD_SECTORS=128, IAI_FIELD_ROWS=3 };
enum { IAI_SHEATHE_FOLLOW=1, IAI_SHEATHE_DRAIN=2, IAI_SHEATHE_STREAK_DELAY=6 };
enum { IAI_MESH_EMISSION_STOPPED=2 };
static inline int iai_is_spirit_mesh(unsigned epv) {
    return (epv>=10 && epv<=27) || epv==30;
}
static inline int iai_is_sacred_mesh(unsigned epv) {
    return epv>=550 && epv<=553;
}
static inline unsigned iai_aiki_lifetime(unsigned epv) {
    if(epv==IAI_AIKI_READY_EPV)return 28;
    return epv==IAI_AIKI_SUCCESS_EPV?IAI_AIKI_SUCCESS_OPTICS_LIFE:0;
}
static inline unsigned iai_cut_flash_lifetime(unsigned epv) {
    if(epv>=IAI_SACRED_RELEASE_FIRST && epv<=IAI_SACRED_RELEASE_LAST)return IAI_SACRED_RELEASE_LIFE;
    return epv==IAI_HARVEST_TOUCH_EPV?IAI_HARVEST_TOUCH_LIFE:IAI_CUT_FLASH_LIFE;
}
typedef struct {
    float inner,outer,height[IAI_FIELD_SECTORS][IAI_FIELD_ROWS],alpha[3],shift[3];
    uint8_t valid[IAI_FIELD_SECTORS];
    uint32_t passes;
} IaiFieldBand;
typedef struct {
    uint32_t serial,visible;
    float frame,body[16],left[16];
} IaiChargeSnapshot;
enum { IAI_SHARED_CHARGE_TAILS=4, IAI_SHARED_CHARGE_END=125 };

typedef struct {
    uint32_t epv,serial,detached;
    float age,sin_yaw,cos_yaw,position[3];
} IaiSpiritSnapshot;

typedef struct {
    uint32_t serial;
    float anchor[3];
} IaiScrollTailSnapshot;

typedef struct {
    uint32_t epv,serial,follow,frame;
    float age,origin[16];
} IaiSheatheSnapshot;

typedef struct {
    uint32_t catch_serial,flash_serial,mist_visible;
    float catch_age,flash_age;
    float origin[3],mist[3],flash[3];
} IaiCounterSnapshot;

typedef struct {
    uint32_t serial,tier,origins;
    float age,stop,blade[16],body[3],world[IAI_SACRED_BURST_ANCHORS][3];
} IaiSacredChargeSnapshot;

typedef struct {
    uint32_t serial,wrist_count;
    float age,stop,sin_yaw,cos_yaw;
    float wrist[IAI_HARVEST_WRIST_FRAMES][3];
    uint32_t cog_count;
    float cog[IAI_HARVEST_FIELD_FRAMES][3];
} IaiHarvestCastSnapshot;

typedef struct {
    float age;
    uint32_t count,valid[2];
    float points[IAI_HARVEST_PERIMETER_POINTS][3];
} IaiHarvestPerimeterSnapshot;

typedef struct {
    uint32_t serial;
    float age,stop,cog[16];
} IaiSacredSheatheSnapshot;

typedef struct {
    uint32_t serial,epv;
    float age,blade[16];
} IaiWeaponRibbonSnapshot;

typedef struct {
    uint32_t serial,epv;
    float age,origin[3];
} IaiCutFlashSnapshot;

typedef struct {
    uint32_t generation,area;
    float frame;
    uint32_t visible;
    float slash[16],body[16],neck[16],left[16];
    uint32_t sakura_binding,helm_binding,helm_phase;
    float blade_frame,blade[16];
    float wire[2][3],wire_alpha;
    uint32_t water_binding;
    float water_frame,water_anchor[16];
    uint32_t tempered_binding;
    float tempered_age,tempered_anchor[3];
    IaiSpiritSnapshot spirit[IAI_SPIRIT_SLOTS];
    IaiChargeSnapshot shared_charge;
    uint32_t field_serial;
    float field_center[3];
    IaiFieldBand field[3];
    IaiSheatheSnapshot sheathe[IAI_SHEATHE_SLOTS];
    float sheathe_pose[16];
    IaiCounterSnapshot counters[IAI_COUNTER_SLOTS];
    IaiSacredChargeSnapshot sacred_charge;
    IaiHarvestCastSnapshot harvest_cast;
    IaiHarvestPerimeterSnapshot harvest_perimeter;
    IaiSacredSheatheSnapshot sacred_sheathe_light;
    uint32_t field_warning;
    uint32_t retired_hit_marks[16*6-1]; /* Keep the v14+ packet offsets. */
    IaiWeaponRibbonSnapshot weapon_ribbons[IAI_WEAPON_RIBBON_SLOTS];
    IaiCutFlashSnapshot cut_flashes[IAI_CUT_FLASH_SLOTS];
    IaiScrollTailSnapshot scroll_tails[IAI_SPIRIT_SLOTS];
    uint32_t retired_hit_response[8][4]; /* Keep the v17 packet size. */
    uint32_t owner;
    float clock;
    float water_stop; /* Host only. Negative while 4020 is still emitting. */
    float tempered_stop[IAI_SPIRIT_SLOTS];
    float sacred_stop[IAI_SPIRIT_SLOTS]; /* Host only. Negative while emission can continue. */
    float sacred_blade_birth[IAI_WEAPON_RIBBON_SLOTS][3]; /* Host only. World origin of the loose 2021 glow. */
    IaiChargeSnapshot shared_charge_tails[IAI_SHARED_CHARGE_TAILS]; /* Host only. */
} IaiSnapshot;

#endif
