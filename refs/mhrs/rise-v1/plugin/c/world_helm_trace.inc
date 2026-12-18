/* Read-only Helm Breaker telemetry for the opt-in enhanced build. */
static struct {u32 actor,area,target;} world_helm_trace_thrust;

static unsigned world_helm_trace_is_blade(const void *attack)
{
    return world.actor&&(uptr)attack==(uptr)world.actor+0x3020&&
        (world.move==W_DOWN||world.move==W_LAND);
}

static void world_helm_trace_pose(const char *name,u32 key,const void *object)
{
    log_event(name,key,word(object,0x40),word(object,0x44),word(object,0x48));
}

/* Native 36abac has collected world-space shapes before the 17260c hook. */
static void world_helm_trace_shapes(void *manager)
{
    if(world_hit!=82||!world.actor||!world_bound||
       (world.move!=W_DOWN&&world.move!=W_LAND))return;
    void *a=(void *)(uptr)world.actor;
    void *blade=(void *)((uptr)a+0x3020);
    static u32 last_sample,last_id;
    const u32 id=u16(blade,0x34);
    if(last_sample==sample_sequence&&last_id==id)return;
    last_sample=sample_sequence;last_id=id;

    const void *active=(const void *)(uptr)word(manager,0x2020);
    for(unsigned i=0;active&&active!=blade&&i<4096;++i)
        active=(const void *)(uptr)word(active,0x2c);
    const u32 linked=active==blade,first=word(blade,0x1c);
    const void *resource=(const void *)(uptr)word(blade,0x84);
    log_event("helm_trace_shapes",id,linked,first,(u32)(uptr)resource);
    log_event("helm_trace_live",id,byte(blade,5)|(byte(blade,8)<<8),word(blade,0x5c),word(blade,0x60));
    world_helm_trace_pose("helm_trace_hunter",id,a);

    if(world_helm_trace_thrust.actor==world.actor&&world_helm_trace_thrust.area==world.epoch){
        const void *registry=(const void *)(uptr)word((void *)main_base,0x1851fe0);
        for(unsigned i=0;registry&&i<10;++i){
            u32 candidate=word(registry,0x1c+4*i);
            if(!candidate||candidate!=world_helm_trace_thrust.target)continue;
            const void *target=(const void *)(uptr)candidate;
            const void *work=(const void *)(uptr)word(target,0x1428);
            if(work&&byte(target,AREA)==world.epoch)
                world_helm_trace_pose("helm_trace_thrust_target",id,work);
            break;
        }
    }
    if(!linked||!resource)return;
    const void *group=((const void *(*)(const void *,unsigned))(*(uptr *const *)resource)[0x44/4])
        (resource,word(blade,0x88));
    const u32 count=group?word(group,4):0;
    log_event("helm_trace_shape_group",id,word(blade,0x88),count,first);
    if(first>=64||count>64-first)return;
    /* COL82 fits in this limit. Cap the dump if an unexpected group is loaded. */
    for(unsigned j=0;j<count&&j<8;++j){
        const void *shape=(const void *)((uptr)manager+0x2030+32*(first+j));
        const u32 type=byte(shape,0),key=id|(j<<16);
        log_event("helm_trace_shape",key,type,word(shape,4),first+j);
        log_event("helm_trace_shape_a",key,word(shape,8),word(shape,12),word(shape,16));
        if(type==2||type==3)
            log_event("helm_trace_shape_b",key,word(shape,20),word(shape,24),word(shape,28));
    }
}

static void world_helm_trace_capture_reject(void *a,unsigned helm,u32 reason,u32 detail)
{
    if(helm)log_event("helm_trace_capture_reject",u16(a,0x3054),reason,detail,word(a,0x30d0));
}
