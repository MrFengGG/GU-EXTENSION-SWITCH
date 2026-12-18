/* The original w07_000 PEL entries bind their generators to the hunter.
 * Use the resident bank so its model, materials and attachment are native. */
static void gu_spirit_trail(void *a,unsigned id)
{
    void *mgr=*(void **)(main_base+0x188a0d4);
    if(!mgr)return;
    void **resources=*(void ***)((uptr)mgr+96);
    uptr handles=word(mgr,100);
    if(!resources||!handles)return;
    for(unsigned i=0;i<word(mgr,92);++i){
        if(!resources[i]||!world_resource_path((char *)resources[i]+8,"effect/pel/pl/w07_000"))continue;
        unsigned args[56] __attribute__((aligned(16)))={0};
        ((void (*)(void *))(main_base+0x40b10))(args);
        ((unsigned char *)args)[12]=byte(a,AREA);
        args[7]|=2;
        uptr *vt=*(uptr **)a;
        args[52]=((uptr (*)(void *))vt[304/4])(a);
        uptr fx=0;
        if(args[52])fx=((uptr (*)(uptr,unsigned,unsigned,void *,uptr))(main_base+0x40978))
            (handles+8*i,1,id,args,0);
        ((void (*)(void *))(main_base+0x40b50))(args);
        log_event("gu_spirit_trail",u16(a,ACTION),id,(unsigned)(real(a,FRAME)*100),fx!=0);
        return;
    }
}
static void gu_spirit_trail_tick(void *a)
{
    static unsigned previous_source,previous_actor,previous_area,next;
    static float previous_frame;
    static const unsigned char frames[][3]={{47},{33},{15,32,87},{25},{31}};
    static const unsigned char ids[][3]={{3},{5},{7,8,9},{10},{13}};
    unsigned source=world_native_spirit(a);
    if(!source){previous_source=0;return;}
    float frame=real(a,FRAME);
    unsigned row;
    switch(source){
        case 104: row=0; break; /* Spirit I, including the running draw */
        case 106: row=1; break; /* Spirit II */
        case 108: row=2; break; /* Spirit III */
        case 109: row=3; break; /* Roundslash */
        case 110: row=4; break; /* Step slash */
        default: return;
    }
    if(source!=previous_source||previous_actor!=(uptr)a||previous_area!=byte(a,AREA)||frame+.01f<previous_frame){
        next=0;
        /* Skip past strikes when a recovery or abbreviated link is rebound. */
        while(next<3 && ids[row][next] && frame>frames[row][next]+2.f)++next;
    }
    previous_source=source;previous_actor=(uptr)a;previous_area=byte(a,AREA);previous_frame=frame;
    while(next<3 && ids[row][next] && frame>=frames[row][next])gu_spirit_trail(a,ids[row][next++]);
}
