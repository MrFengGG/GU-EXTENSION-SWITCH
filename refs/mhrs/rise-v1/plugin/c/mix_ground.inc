/* CommandFsm 8 = AtkR1, 51 = AtkR1Delay, 155 = AtkRB.
 * Resolve pad commands first. The existing per-move table alone decides
 * whether to reserve, execute or reject one at the current animation time. */
static unsigned mix_ground_keys(WState *s,unsigned state,unsigned pressed)
{
    WKeys *k=&s->keys;
    unsigned fresh=pressed&~s->consumed;
    unsigned direct=(state>=RISE_DRAWN_RUN_NODE&&state<=RISE_LEDGE_NODE_LAST)||
                    state==RISE_DRAWN_STOP_NODE;
    if(fresh&ML_B){
        unsigned key=k->held&(ML_B|ML_R);
        k->waiting=k->ready=0;
        return key;
    }
    if(fresh&ML_Y)return k->held;
    if(k->held&~(ML_X|ML_A|ML_R))return 0;
    if(direct){
        if(mix_rx(k,fresh)){
            /* A roll can reserve this pair before the delayed input fires.
             * Consume both edges now so X cannot replace it at delivery. */
            k->waiting=k->ready=0;
            return ML_R|ML_X;
        }
        if(fresh&ML_R)return ML_R;
    }
    unsigned keys=k->ready;
    k->ready=0;
    if(direct)keys&=~ML_R;
    else if((keys==ML_A||keys==ML_X)&&(k->held&ML_R))keys|=ML_R;
    return keys;
}
