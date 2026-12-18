/* GU pl_wp07 MSS 0x165. Private motions do not run their original sound
 * tracks. Keep the hunter's equipped voice and the original eighths of
 * silence, without consuming the game's RNG for an audio-only decision. */
static void hunter_ordinary(void *a,unsigned id)
{
    static struct {void *owner;unsigned area,id;float time;} last;
    unsigned area=byte(a,AREA);
    if(last.owner==a&&last.area==area){
        float gap=world_elapsed-last.time;
        /* A thrust/uppercut loop can repeat the same fixed grunt every 1.5s.
         * Leave a gap instead of substituting a voice from another move. */
        if(gap<.30f||(last.id==id&&gap<1.8f))return;
    }
    last=(typeof(last)){a,area,id,world_elapsed};
    rise_hunter_voice(a,id);
}

static void hunter_effort(void *a,unsigned first,unsigned second)
{
    static uint32_t seed;
    if(!seed)seed=sample_sequence^(unsigned)(uptr)a;
    seed=1664525u*seed+1013904223u;
    unsigned roll=seed>>29;
    if(roll<first+second)hunter_ordinary(a,roll>=first);
}

/* Advance once per binding, including frames after the rumble cue. Skipping
 * an attack's opening on a recovery link must not replay its voice. */
static void hunter_motion_voice(void *a,unsigned slot,float before,float now)
{
    if((int16_t)u16(a,HP)<=0)return;
#define CROSSED(f) (before<(f)&&now>=(f))
    switch(slot){
    case 33: case 99: if(CROSSED(50))hunter_effort(a,3,2);break; /* 5101 */
    case 34: if(CROSSED(50))hunter_effort(a,3,0);break;         /* 5102 */
    case 35: case 42: case 43: if(CROSSED(26))hunter_effort(a,2,2);break;
    case 36: if(CROSSED(20))hunter_ordinary(a,3);break;       /* 5105 */
    case 37: if(CROSSED(20))hunter_effort(a,1,4);break;
    case 38: if(CROSSED(46))hunter_effort(a,2,2);break;       /* Spirit I */
    case 39: if(CROSSED(28))hunter_effort(a,2,1);break;
    case 40:
        if(CROSSED(18))hunter_ordinary(a,0);
        if(CROSSED(40))hunter_effort(a,2,0);
        if(CROSSED(90))rise_hunter_voice(a,1);
        break;
    case 41: if(CROSSED(24))rise_hunter_voice(a,2);break;
    case 44: case 45: if(CROSSED(38))rise_hunter_voice(a,2);break;
    /* 5185 (Dividing Slash) is silent. Only 5186 calls out. */
    case 46: if(CROSSED(16))rise_hunter_voice(a,2);break;
    case 47: case 48: case 49: case 50:
        if(CROSSED(8))hunter_effort(a,3,1); /* pl_cmn 28 */
        break;
    case 94: if(CROSSED(10))hunter_effort(a,2,2);break;
    case 96: if(CROSSED(20))hunter_effort(a,2,2);break;
    case 97: if(CROSSED(20))rise_hunter_voice(a,2);break;
    /* Harvest Moon uses Unhinged Spirit. Critical Juncture has a separate
     * stance and counter. Both Sakura cuts share one clip, 28 frames apart. */
    case 16: if(CROSSED(46))rise_hunter_voice(a,1);break;
    case 54: if(CROSSED(36))rise_hunter_voice(a,3);break;
    case 55: if(CROSSED(13))rise_hunter_voice(a,2);break;
    case 57:
        if(CROSSED(17))rise_hunter_voice(a,0);
        if(CROSSED(45))rise_hunter_voice(a,2);
        break;
    /* One Valor call on the last charged cut. No charge-loop or step cue. */
    case 212: if(world.sacred_charge==1&&CROSSED(6))rise_hunter_voice(a,20);break;
    case 213: if(CROSSED(24))rise_hunter_voice(a,20);break;
    case 214: if(CROSSED(52))rise_hunter_voice(a,20);break;
    }
#undef CROSSED
}
