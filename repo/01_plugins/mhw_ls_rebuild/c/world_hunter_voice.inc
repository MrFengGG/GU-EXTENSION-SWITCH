/* GU pl_wp07 MSS opcode 357. Grade 0 uses the character bank's ordinary
 * effort requests (03/04), grade 1 uses 04, grade 2 uses the heavy 05.
 * Timings follow the matching swing in the replacement clip. GU clips with
 * their own sound scripts are left to the original player. */
enum { VO_LIGHT, VO_ACCENT, VO_HEAVY, VO_POKE };
typedef struct { unsigned char frame,grade; } WHunterCue;
typedef struct { unsigned source,count; WHunterCue cue[3]; } WHunterLine;
static const WHunterLine hunter_lines[]={
    {101,1,{{50,VO_LIGHT}}}, {102,1,{{50,VO_LIGHT}}},
    {103,1,{{26,VO_LIGHT}}}, {104,1,{{46,VO_LIGHT}}},
    {105,1,{{20,VO_POKE}}},  {106,1,{{28,VO_LIGHT}}},
    {107,1,{{20,VO_LIGHT}}}, {108,3,{{14,VO_LIGHT},{32,VO_LIGHT},{86,VO_ACCENT}}},
    {109,1,{{24,VO_HEAVY}}}, {110,1,{{30,VO_HEAVY}}},
    {112,1,{{20,VO_POKE}}},  {127,1,{{26,VO_LIGHT}}},
    {128,1,{{26,VO_LIGHT}}}, {140,1,{{8,VO_LIGHT}}},
    {174,1,{{1,VO_LIGHT}}},  {307,1,{{5,VO_LIGHT}}},
    {308,1,{{12,VO_HEAVY}}}
};

static void world_hunter_voice_tick(void *a)
{
    static uptr actor;
    static unsigned epoch,motion,source_key,next;
    static float last_frame;
    static const WHunterLine *line;
    unsigned mo=u16(a,MOTION),source=0;
    float start=0.f;
    if(u16(a,STATE)==16 && (int16_t)u16(a,HP)>0){
        if(world_bound && world.move && world_bound_actor==(uptr)a &&
           mo==0x500+world.slot && u16(a,ACTION)==w_action(world.move)){
            source=world.source;
            start=world_entry_start;
        }else if(mo>=0x500+W_SLOT_SPIRIT_I && mo<=0x500+W_SLOT_SPIRIT_STEP)
            source=world_native_spirit(a);
        else if(mo==0x500+W_SLOT_SPIRIT_STEP_ALT)
            source=world_native_spirit(a);
    }
    if(!source){source_key=0;return;}
    if(source>=309 && source<=311)source=308;
    float frame=real(a,FRAME);
    if(actor!=(uptr)a || epoch!=byte(a,AREA) || motion!=mo || source_key!=source || frame+.01f<last_frame){
        actor=(uptr)a;epoch=byte(a,AREA);motion=mo;source_key=source;
        line=0;next=0;
        for(unsigned i=0;i<sizeof(hunter_lines)/sizeof(*hunter_lines);++i)
            if(hunter_lines[i].source==source){line=hunter_lines+i;break;}
        /* Late combo entries can start inside a swing or in its recovery.
         * Don't replay earlier cuts. Allow the current cut's startup blend. */
        float entry=start>frame?start:frame;
        while(source!=174 && line && next<line->count && line->cue[next].frame+4.f<entry)++next;
    }
    last_frame=frame;
    while(line && next<line->count && frame>=line->cue[next].frame){
        unsigned grade=line->cue[next++].grade;
        void *bank=(void *)(uptr)word(a,0x1290);
        void *mgr=*(void **)(main_base+0x1896f5c);
        if(!mgr||!bank||word(bank,0)!=main_base+0x1794210||(byte(bank,0x50)&0x51)!=1)continue;
        unsigned request=grade;
        if(grade==VO_LIGHT){
            static unsigned seed=0x6259b31u;
            seed=seed*1664525u+1013904223u;
            request=seed>>31;
        }
        ((void (*)(void *,unsigned,void *,unsigned,void *,void *,int))(main_base+0x4eea18))
            (mgr,byte(a,0x111a)?13:12,bank,request,a,a,-1);
        log_event("world_hunter_voice",source,mo,request,(unsigned)frame);
    }
}
