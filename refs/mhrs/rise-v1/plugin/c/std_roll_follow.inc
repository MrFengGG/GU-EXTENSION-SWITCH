/* Capture new B/X presses during the 12 frames before the movement exit.
 * GU has already had a chance to consume the command or interrupt this roll. */
extern unsigned ml_ls_roll_ready(u32);
extern void ml_ls_roll_walk(u32);
static void std_roll_follow(void *a,const MLObservation *o)
{
    static struct {void *actor;unsigned area,bind,held,pending;} roll;
    if(!pad_valid || world.move || u16(a,STATE)!=1 || u16(a,ACTION)!=6 ||
       bind_generation!=o->bind_generation || !ml_ls_roll_ready(o->actor)){
        roll.actor=0;
        return;
    }
    if(roll.actor!=a || roll.area!=o->epoch || roll.bind!=o->bind_generation)
        roll=(typeof(roll)){a,o->epoch,o->bind_generation,o->held,0};
    unsigned face=o->held&(ML_X|ML_A|ML_B|ML_Y);
    unsigned pressed=face&~roll.held;
    roll.held=face;
    if(face && face!=ML_B && face!=ML_X)roll.pending=0;
    else if(pressed && o->animation_frame>=40.f)roll.pending=face;
    if(o->animation_frame<52.f)return;
    unsigned button=roll.pending;
    roll.pending=0;
    if(button==ML_B && real(a,0x13e0)>=150.f){
        if(o->magnitude>=50){
            put(a,HEADING,o->input_heading);
            put(a,TARGET,o->input_heading);
        }
        virtual_request(a,1,6,12);
    }else if(button==ML_X){
        if(!world_sheathe_redraw(a,o,0,10))virtual_request(a,16,3,0);
    }else if(!face)ml_ls_roll_walk(o->actor);
}
