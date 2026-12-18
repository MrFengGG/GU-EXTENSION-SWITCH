/* Two Guild-sized sets. Only the local quest actor's art queries are redirected.
 * Equipment records and My Sets always retain the native Hunter Arts. */
#include "world_art_books.h"

enum { ART_SLOTS=2, ART_SP=0x100, ART_CONFIGURED=0x40000 };
typedef struct { unsigned slot[ART_SLOTS]; } ArtBook;
typedef struct {
    void *actor;
    uintptr_t equipment;
    ArtBook books[2];
    unsigned active;
    int reserve[2];
    unsigned char last_sp[2][2];
    struct { void *widget; unsigned choice; } hud[4];
} ArtSession;
static ArtSession art_session;

extern unsigned ml_world_art_book(unsigned character,unsigned book);
extern _Bool ml_world_art_save(unsigned character,unsigned book,unsigned value);
typedef unsigned (*ArtQuery)(uintptr_t,unsigned);
static ArtQuery art_native_id,art_native_sp;
static void (*art_native_bind)(void *);
static void (*art_native_gain)(void *,int);

static uintptr_t art_service(unsigned got)
{
    uintptr_t cell=word((void *)main_base,got);
    return cell?word((void *)cell,0):0;
}
static unsigned art_character(void)
{
    uintptr_t manager=word((void *)main_base,0x188c76c);
    return manager?word((void *)manager,64):3;
}
static unsigned art_id_allowed(unsigned id)
{
    if(!id)return 1;
    if(id>10&&(id<95||id>106))return 0;
    uintptr_t unlock=art_service(0x1838d88);
    return unlock && ((ArtQuery)(main_base+0x524040))(unlock,id);
}
static uintptr_t art_data(unsigned id)
{
    uintptr_t table=art_service(0x1838bc8);
    return table&&id?((ArtQuery)(main_base+0x4cf2d0))(table,id):0;
}
static unsigned art_family(unsigned id)
{
    return id<11?id:11+(id-11)/3;
}
static unsigned art_encode(ArtBook b)
{
    return ART_CONFIGURED|(b.slot[0]&255)|((b.slot[1]&255)<<8)|
        ((b.slot[0]&ART_SP)<<8)|((b.slot[1]&ART_SP)<<9);
}
static ArtBook art_load(unsigned character,unsigned book,uintptr_t eq)
{
    unsigned saved=ml_world_art_book(character,book);
    ArtBook b={{0,0}};
    unsigned sp_used=0;
    for(unsigned i=0;i<ART_SLOTS;++i){
        unsigned id=0,sp=0;
        if(saved>=ART_CONFIGURED&&saved<2*ART_CONFIGURED){
            id=(saved>>(8*i))&255;
            sp=(saved>>(16+i))&1;
        }else if(eq&&byte((void *)eq,0x4d4)==7&&byte((void *)eq,1241)==0){
            id=u16((void *)eq,576+2*i);
            sp=(u16((void *)eq,582)>>i)&1;
        }
        if(!id||!art_id_allowed(id)||(i&&art_family(id)==art_family(b.slot[0]&255)))continue;
        b.slot[i]=id|((sp&&!sp_used)?ART_SP:0);
        sp_used|=sp;
    }
    return b;
}
/* Native picker states 5..9 edit a private book. GU may move an existing
 * art, its SP bit and its slot in a single tick; persist that as one edit. */
static struct {
    uintptr_t query;
    unsigned character,book;
    ArtBook working,saved;
} art_editor;
typedef void (*ArtWrite)(uintptr_t,unsigned,unsigned);
static ArtWrite art_native_set_id,art_native_set_sp;

unsigned world_art_menu_begin(unsigned book)
{
    uintptr_t mgr=word((void *)main_base,0x1885b58);
    uintptr_t eq=mgr?((uintptr_t (*)(uintptr_t))(main_base+0x275a30))(mgr):0;
    unsigned character=art_character();
    void *actor=mgr?((void *(*)(uintptr_t))(main_base+0x2772c4))(mgr):0;
    if(book>=2||!eq||!actor||eq!=word(actor,0x13c4)||character>=3||byte((void *)eq,0x4d4)!=7||
       byte((void *)eq,1241)!=0||!world_style_selected())return 0;
    art_editor.query=eq+4;
    art_editor.character=character;
    art_editor.book=book;
    art_editor.working=art_editor.saved=art_load(character,book,eq);
    return 1;
}
void world_art_menu_end(void)
{
    art_editor.query=0;
}
unsigned world_art_menu_flush(void)
{
    if(!art_editor.query)return 0;
    unsigned value=art_encode(art_editor.working);
    if(value==art_encode(art_editor.saved))return 1;
    if(art_editor.character==art_character()&&ml_world_art_save(art_editor.character,art_editor.book,value)){
        art_editor.saved=art_editor.working;
        return 1;
    }
    art_editor.working=art_editor.saved;
    return 0;
}
static void art_set_id(uintptr_t eq,unsigned slot,unsigned id)
{
    if(!art_editor.query||art_editor.query!=eq){art_native_set_id(eq,slot,id);return;}
    if(slot<ART_SLOTS)art_editor.working.slot[slot]=(art_editor.working.slot[slot]&ART_SP)|(id&255);
}
static void art_set_sp(uintptr_t eq,unsigned slot,unsigned sp)
{
    if(!art_editor.query||art_editor.query!=eq){art_native_set_sp(eq,slot,sp);return;}
    if(slot<ART_SLOTS)art_editor.working.slot[slot]=(art_editor.working.slot[slot]&255)|(sp?ART_SP:0);
}
static unsigned art_id(uintptr_t eq,unsigned slot)
{
    if(art_editor.query&&eq==art_editor.query)return slot<ART_SLOTS?(art_editor.working.slot[slot]&255):0;
    if(art_session.actor&&eq==art_session.equipment+4&&slot<ART_SLOTS)
        return art_session.books[art_session.active].slot[slot]&255;
    return art_native_id(eq,slot);
}
static unsigned art_sp(uintptr_t eq,unsigned slot)
{
    if(art_editor.query&&eq==art_editor.query)return slot<ART_SLOTS?(!!(art_editor.working.slot[slot]&ART_SP)):0;
    if(art_session.actor&&eq==art_session.equipment+4&&slot<ART_SLOTS)
        return !!(art_session.books[art_session.active].slot[slot]&ART_SP);
    return art_native_sp(eq,slot);
}
static int art_cap(unsigned choice)
{
    uintptr_t data=art_data(choice&255);
    return data?u16((void *)data,(choice&ART_SP)?0x1a:8):0;
}
static int16_t *art_gauges(void *actor)
{
    return (int16_t *)((uintptr_t)actor+0x2758);
}
static void art_bind_page(void *a)
{
    /* 4878a0 skips empty slots. Release any previous resource in those slots. */
    for(unsigned i=0;i<ART_SLOTS;++i){
        if(art_session.books[art_session.active].slot[i])continue;
        ((void (*)(void *,void *,unsigned))(main_base+0x285fd4))(a,0,i);
        art_gauges(a)[3+i]=0;
    }
    art_native_bind(a);
}
static unsigned world_art_ready(void *a)
{
    uintptr_t eq=word(a,0x13c4);
    if(!eq||art_character()>=3)return 0;
    uintptr_t mgr=word((void *)main_base,0x1885b58);
    /* Arena loaner gear has its own native record. */
    return mgr&&eq==mgr+0x7c&&byte((void *)eq,0x4d4)==7;
}
static void world_art_start(void *a)
{
    uintptr_t eq=word(a,0x13c4);
    art_session=(ArtSession){.actor=a,.equipment=eq};
    for(unsigned i=0;i<2;++i)art_session.books[i]=art_load(art_character(),i,eq);
    art_bind_page(a);
    for(unsigned i=0;i<ART_SLOTS;++i){
        int16_t *g=art_gauges(a);
        if(g[i]>g[3+i])g[i]=g[3+i];
    }
}
static void world_art_init(void *a)
{
    if(installed&&local_guild(a)&&world_art_ready(a)){
        if(a!=art_session.actor)world_art_start(a);
        else art_bind_page(a);
    }else art_native_bind(a);
}
static void world_art_swap(void *a,unsigned blue)
{
    if(art_session.actor!=a||blue==art_session.active)return;
    int16_t *g=art_gauges(a);
    unsigned char *sp=(unsigned char *)a+0x2768;
    int previous[2]={g[0],g[1]};
    for(unsigned i=0;i<ART_SLOTS;++i)art_session.last_sp[art_session.active][i]=sp[i];
    art_session.active=blue;
    art_bind_page(a);
    for(unsigned i=0;i<ART_SLOTS;++i){
        g[i]=art_session.reserve[i];
        art_session.reserve[i]=previous[i];
        sp[i]=art_session.last_sp[blue][i];
    }
    log_event("world_art_page",(u32)(uptr)a,blue,art_encode(art_session.books[blue]),
              ((unsigned)(uint16_t)g[0]<<16)|(uint16_t)g[1]);
}
/* One Sunbreak level-two refresh is worth half of a full cooldown.
 * Apply it to the capacity of each equipped GU art, including SP. */
static void world_art_redirection(void *a)
{
    int16_t *g=art_gauges(a);
    typedef unsigned (*Check)(void *,unsigned);
    Check blocked=(Check)word((void *)word(a,0),0x198);
    uintptr_t eq=word(a,0x13c4);
    if(!eq)return;
    for(unsigned i=0;i<ART_SLOTS;++i){
        unsigned id=art_id(eq+4,i);
        int cap=g[ART_SLOTS+1+i],total=g[i]+cap/2;
        if(id&&cap>0&&!blocked(a,id))g[i]=total<cap?total:cap;
    }
    if(art_session.actor!=a)return;
    const ArtBook *inactive=&art_session.books[1-art_session.active];
    for(unsigned i=0;i<ART_SLOTS;++i){
        unsigned choice=inactive->slot[i];
        if(!choice||blocked(a,choice&255))continue;
        int cap=art_cap(choice),total=art_session.reserve[i]+cap/2;
        art_session.reserve[i]=total<cap?total:cap;
    }
}
static void world_art_gain(void *a,int points)
{
    art_native_gain(a,points);
    if(art_session.actor!=a||!points)return;
    /* 4a2720 applies buffs before its per-slot loop. Keep the uncapped gain
     * for the inactive slots even when both active slots are already full. */
    uintptr_t vt=word(a,0);
    typedef unsigned (*Flag)(void *,unsigned,unsigned,unsigned);
    Flag flag=(Flag)word((void *)vt,0x1b0);
    typedef float (__attribute__((pcs("aapcs-vfp"))) *Param)(void *,unsigned);
    Param param=(Param)(main_base+0x282828);
    if(((unsigned (*)(void *))(main_base+0x27bcd0))(a)!=1)return;
    float gain=(float)points;
    if(flag(a,0,0x1000000,0))gain*=param(a,43);
    if(flag(a,0,0,0x20000000))gain*=param(a,103);
    typedef unsigned (*Check)(void *,unsigned);
    Check skill=(Check)(main_base+0x2864c4);
    if(skill(a,200)||skill(a,301))gain*=1.15f;
    Check blocked=(Check)word((void *)vt,0x198);
    for(unsigned i=0;i<ART_SLOTS;++i){
        unsigned choice=art_session.books[1-art_session.active].slot[i];
        if(!choice||blocked(a,choice&255))continue;
        int cap=art_cap(choice),v=art_session.reserve[i]+(int)gain;
        art_session.reserve[i]=v<0?0:v>cap?cap:v;
    }
}
/* GU packs occupied slots first and anchors the bottom row at HUD creation.
 * Keep that ordering when a book has a different selection of empty slots. */
static NativeCall art_native_hud,art_native_group;
static struct {
    uintptr_t layout,child[3];
    int count;
} art_group;
static u32 art_hud_group(void *ui,u32 b,u32 c,u32 d)
{
    u32 result=art_native_group(ui,b,c,d);
    art_group.layout=word(ui,0x24);
    art_group.count=0;
    for(unsigned i=0;i<3;++i){
        uintptr_t child=word(ui,0x4c+4*i);
        art_group.child[i]=child;
        if(child&&!byte((void *)child,0xe5))++art_group.count;
    }
    return result;
}
static u32 art_hud(void *ui,u32 b,u32 c,u32 d)
{
    if(!art_session.actor)return art_native_hud(ui,b,c,d);
    unsigned slot=word(ui,0x88),rank=0;
    while(rank<3&&art_group.child[rank]!=(uintptr_t)ui)++rank;
    if(slot>=3)return art_native_hud(ui,b,c,d);
    const ArtBook *book=&art_session.books[art_session.active];
    unsigned choices[3]={book->slot[0],book->slot[1],art_native_id(art_session.equipment+4,2)};
    unsigned ordered[3],count=0;
    for(unsigned i=0;i<3;++i)if(choices[i])ordered[count++]=i;
    unsigned next=count;
    for(unsigned i=0;i<3;++i)if(!choices[i])ordered[next++]=i;
    unsigned desired=slot;
    if(rank<3){
        desired=ordered[rank];
        if(art_group.count!=(int)count&&art_group.layout){
            typedef float (__attribute__((pcs("aapcs-vfp"))) *GetY)(uintptr_t,unsigned);
            typedef void (__attribute__((pcs("aapcs-vfp"))) *SetY)(uintptr_t,unsigned,float);
            float y=((GetY)(main_base+0x545af8))(art_group.layout,0x41);
            ((SetY)(main_base+0x545ac0))(art_group.layout,0x41,y+50*(art_group.count-(int)count));
            art_group.count=(int)count;
        }
    }else if(!choices[slot]&&count){
        desired=ordered[0];
    }
    unsigned choice=choices[desired];
    if(art_session.hud[rank].widget!=ui||art_session.hud[rank].choice!=choice||slot!=desired){
        uintptr_t manager=art_service(0x1838bd8);
        if(manager){
            unsigned char *selection=(unsigned char *)manager+0x1fd;
            unsigned char previous=*selection;
            unsigned was_empty=byte(ui,0xe5);
            ((void (*)(void *,unsigned))(main_base+0x64cc34))(ui,desired);
            /* Native button glyphs are cached by control scheme, even if the row changes slots. */
            if(slot!=desired)((unsigned char *)ui)[0xd4]=0xff;
            if(was_empty&&choice)
                ((NativeCall)(main_base+0x56e528))(ui,word(ui,0xc0),1,0);
            if(rank<3||slot==desired)*selection=previous;
        }
        art_session.hud[rank].widget=ui;
        art_session.hud[rank].choice=choice;
    }
    return art_native_hud(ui,b,c,d);
}
static unsigned world_art_hooks(void)
{
    const struct {
        unsigned offset, first, second;
        void *detour, **original;
    } hooks[]={
        {0xe79b4,0xe3510002,0x90800081,(void *)art_set_id,(void **)&art_native_set_id},
        {0xe7a20,0xe3510002,0x812fff1e,(void *)art_set_sp,(void **)&art_native_set_sp},
        {0xe79c8,0xe1a02000,0xe3a00000,(void *)art_id,(void **)&art_native_id},
        {0xe7a6c,0xe1a02000,0xe3a00000,(void *)art_sp,(void **)&art_native_sp},
        {0x2878a0,0xe92d4ff0,0xe24dd004,(void *)world_art_init,(void **)&art_native_bind},
        {0x2a2720,0xe92d47f0,0xed2d8b04,(void *)world_art_gain,(void **)&art_native_gain},
        {0x64da50,0xe92d4ff0,0xe24dd09c,(void *)art_hud_group,(void **)&art_native_group},
        {0x64cfc0,0xe92d47f0,0xe24dd028,(void *)art_hud,(void **)&art_native_hud},
    };
    for(unsigned i=0;i<sizeof(hooks)/sizeof(*hooks);++i){
        const u32 *entry=(const u32 *)(main_base+hooks[i].offset);
        if(entry[0]!=hooks[i].first||entry[1]!=hooks[i].second)return 0;
    }
    for(unsigned i=0;i<sizeof(hooks)/sizeof(*hooks);++i){
        forge_hook_create((void *)(main_base+hooks[i].offset),hooks[i].detour,hooks[i].original);
        if(!*hooks[i].original)return 0;
    }
    return 1;
}
