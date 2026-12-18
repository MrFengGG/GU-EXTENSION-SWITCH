/* The two core PEL slots belong to this quest. The audio archive itself
 * remains referenced while the native mixer can play a sound tail. */
static void std_clear_core_effects(void)
{
    void (*drop)(void *,void *)=(void (*)(void *,void *))(main_base+0x326c78);
    int safe=std_can_drop_pel();
    int wire=safe && std_slot_owned(travel_manager,travel_handle,std_wire_pel,std_wire_index);
    int landing=safe && std_slot_owned(world_sfx_manager,world_sfx_handle,std_landing_pel,std_landing_index);
    std_core_active=0;
    travel_fx_clear(0);
    if(wire)drop(travel_manager,travel_handle);
    if(landing)drop(world_sfx_manager,world_sfx_handle);
    travel_handle=travel_manager=std_wire_pel=0;
    world_sfx_handle=world_sfx_manager=std_landing_pel=0;
    world_sfx_failed=world_sfx_ready=travel_failed=0;
    for(unsigned j=0;j<6;j++)travel_efl[j]=0;
    forge_log(1,"[rise-ls] released wire=%u landing=%u",wire,landing);
}
