/* The long movement clips borrow LMT slots 0/8/10. Their MSS entries are
 * empty or absent. Select the GU cue sheet only while the sound sequencer
 * binds a clip. Do not change the actor's motion, timing or bank contents. */
typedef Word (__attribute__((pcs("aapcs-vfp"))) *StdSoundBind)(Word, Word, float);
static StdSoundBind std_original_sound_bind;

static unsigned std_gait_sheet(Word actor, Word motion)
{
    if (!actor || actor != ls_item_actor || FIELD(uint16_t,actor,ACTION_GROUP) != 2)
        return 0;
    unsigned raw = FIELD(uint16_t,actor,MAIN_MOTION);
    if (raw < 0x500 || raw >= 0x600 || motion != 5000 + raw - 0x500 ||
        !combat_active(actor)) return 0;
    unsigned source = ml_ls_motion_source_slot(actor,raw);
    if (FIELD(uint8_t,actor,DRAWN) & 1) {
        if (!is_action(actor,2,0)) return 0;
        if (source == LS_DRAWN_RUN_LOOP ||
            (source >= LS_DRAWN_RUN_FORWARD && source <= LS_DRAWN_RUN_STOP)) return 5004;
        return 0;
    }
    if (!field_gait_bound(actor) || field_gait.source != source) return 0;
    if (source == FIELD_TIRED_LOOP) return 39;
    if (source == FIELD_RUN_LOOP || field_dash_loop(source)) return 4;
    if (source == FIELD_WALK_LOOP || field_braking(source)) return 3002;
    if (source >= FIELD_RUN_STOP && source <= FIELD_WALK_STOP_RIGHT) return 30;
    unsigned family = field_start_family(source);
    return family < 2 ? 3 : family < 4 ? 3002 : 0;
}

static Word __attribute__((pcs("aapcs-vfp"))) std_sound_bind(Word ctx, Word layer, float start)
{
    if (layer || FIELD(Word,ctx,0x30) != 1)
        return std_original_sound_bind(ctx,layer,start);
    Word motion = FIELD(Word,ctx,0x10);
    unsigned sheet = std_gait_sheet(FIELD(Word,ctx,0x164),motion);
    if (!sheet || !FIELD(Word,ctx,0x150))
        return std_original_sound_bind(ctx,layer,start);
    /* Subsequent frames compare the original carrier ID and advance the
     * resolved, clip-relative cursors. GU owns surface, voice and RNG. */
    FIELD(Word,ctx,0x10) = sheet;
    FIELD(Word,ctx,0x30) = sheet >= 5000;
    Word result = std_original_sound_bind(ctx,layer,start);
    FIELD(Word,ctx,0x10) = motion;
    FIELD(Word,ctx,0x30) = 1;
    return result;
}

static void std_gait_audio_install(void)
{
    if (FIELD(Word,base,0x4d64a8) == 0xe92d47f0 && FIELD(Word,base,0x4d64ac) == 0xed2d8b02)
        forge_hook_create((void *)(uintptr_t)(base+0x4d64a8),(void *)std_sound_bind,
                          (void **)&std_original_sound_bind);
    forge_log(1,"[rise-ls] native gait audio=%u",std_original_sound_bind != 0);
}
