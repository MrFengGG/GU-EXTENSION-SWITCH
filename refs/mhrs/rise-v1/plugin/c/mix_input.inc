/* Sunbreak PlayerInput.updateCmd groups press edges for five 60 Hz ticks.
 * The last tick contributes its edge before delivery. Release never erases
 * an edge. The caller has already normalized the active R / ZR binding. */
void w_keys_tick(WKeys *k,const MLObservation *b)
{
    if(k->actor!=b->actor||k->epoch!=b->epoch){
        *k=(WKeys){.actor=b->actor,.epoch=b->epoch,.held=b->held,.sample=b->sample_sequence};
        return;
    }
    if(k->sample==b->sample_sequence)return;
    k->sample=b->sample_sequence;
    unsigned edge=b->held&~k->held&(ML_X|ML_A|ML_R);
    k->held=b->held;
    k->ready=0;
    if(!k->waiting){
        if(edge){
            k->waiting=edge;
            k->elapsed=0;
            k->opening=!b->eligible&&b->native_action<=5;
            k->gauge=b->gauge;
            k->debit=0;
        }
        return;
    }
    if(k->opening&&(k->waiting&ML_R)&&b->eligible&&b->native_action==16&&
       b->animation_frame<18&&k->gauge==b->gauge+15)k->debit=15;
    k->waiting|=edge;
    if(b->simulation_delta>0&&b->simulation_delta<30)k->elapsed+=b->simulation_delta;
    if(k->elapsed>=4.9999f){
        k->ready=k->waiting;
        k->waiting=0;
    }
}

/* R is an immediate command in neutral, on foot and after evasion. A
 * second edge can upgrade the opening only until this input group closes.
 * No attack has reached a hit window yet. */
static unsigned mix_rx(const WKeys *k,unsigned fresh)
{
    unsigned pair=ML_R|ML_X;
    return (fresh&pair)&&!(k->held&~pair)&&
        (k->held==pair||(k->waiting|k->ready)==pair);
}
