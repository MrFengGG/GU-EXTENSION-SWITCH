/* Delayed contacts retain a monster-local bone point, not a stale world point.
 * GU's native Sakura shell owns allocation, damage dispatch and destruction.
 * World source timing: first helm0.4s, interval0.05s, seven; big Iai0.5s.
 */
typedef struct {
    unsigned live,target,uid,area,tier,kind,emitted,parry_bind;
    int bone;unsigned local;float point[3],remaining,age,rate;
} WFollow;
enum { WORLD_FOLLOW_CAPACITY=8+48*ML_WORLD_STYLE_ENHANCED };
static WFollow world_follow[WORLD_FOLLOW_CAPACITY];
enum { RISE_IAI_SHELL = 1011 };
#if ML_WORLD_STYLE_ENHANCED
static struct {unsigned target,id,bind;} rise_iai_contacts[10];
static void mix_iai_contact(void *,const float *);
#endif
static unsigned world_helm_tier;
static unsigned world_helm_count;
#if ML_WORLD_STYLE_ENHANCED
static unsigned world_helm_id_used;
#else
static unsigned world_helm_hit_sample;
#endif
static unsigned world_helm_emitted;
#if ML_WORLD_PRESENTATION
#endif
typedef struct {unsigned target;float next;} WPrimaryCooldown;
static WPrimaryCooldown world_primary_cooldown[10];
static float world_elapsed;
static u32 (*world_original_monster_query)(void *,void *,void *);
typedef void (*WMonsterDamage)(void *,void *,void *,void *,void *,void *,void *);
static void (*world_original_monster_damage)(void *,void *,void *,void *,void *,void *,void *,void *);
static unsigned world_owns_weapon_hit(void *attack)
{
    return world_attack_owned&&(uptr)attack==(uptr)world_attack_actor+0x3020&&
        u16(attack,0x34)==world_attack_id;
}
#if ML_WORLD_HELM_TRACE
#define HELM_CAPTURE_REJECT(reason,detail) world_helm_trace_capture_reject(a,helm,reason,detail)
#else
#define HELM_CAPTURE_REJECT(reason,detail) ((void)0)
#endif
#if ML_WORLD_STYLE_ENHANCED
static void *world_thrust_damage_target;
static void (*world_original_damage_event)(void *,unsigned,unsigned,int,int,unsigned);
static void (*world_original_mount_damage)(void *,void *,unsigned,unsigned);
static void *world_original_hp_sum;
static struct {void *target,*work;int damage;float expires;} world_thrust_damage[10];

static void world_queue_thrust_hp(void *target,void *work,int amount)
{
    if(!amount)return;
    unsigned slot=10;
    for(unsigned i=0;i<10;++i){
        if(world_thrust_damage[i].target==target){slot=i;break;}
        if(slot==10&&(!world_thrust_damage[i].target||world_thrust_damage[i].expires<world_elapsed))slot=i;
    }
    if(slot==10)return;
    if(world_thrust_damage[slot].target==target&&world_thrust_damage[slot].work==work&&
       world_thrust_damage[slot].expires>=world_elapsed)
        amount+=world_thrust_damage[slot].damage;
    world_thrust_damage[slot].target=target;
    world_thrust_damage[slot].work=work;
    world_thrust_damage[slot].damage=amount;
    world_thrust_damage[slot].expires=world_elapsed+.5f;
}

static __attribute__((used,noinline)) uint64_t world_thrust_hp_total(void *target,int total)
{
    for(unsigned i=0;i<10;++i){
        if(world_thrust_damage[i].target!=target)continue;
        if(world_thrust_damage[i].expires>=world_elapsed&&
           (uptr)world_thrust_damage[i].work==word(target,0x1428))
            total+=world_thrust_damage[i].damage;
        world_thrust_damage[i].target=0;
        break;
    }
    return ((uint64_t)(uptr)world_original_hp_sum<<32)|(u32)total;
}

static __attribute__((naked)) void world_thrust_hp_sum(void)
{
    /* GU's part loop has finished. r9 is the target and r6 is the HP sum.
     * The helper returns the updated sum in r0 and continuation in r1. */
    __asm__ volatile(
        "push {r0-r3,r12,lr}\n"
        "mov r0,r9\n"
        "mov r1,r6\n"
        "bl world_thrust_hp_total\n"
        "mov r6,r0\n"
        "str r1,[sp,#16]\n"
        "pop {r0-r3,r12,lr}\n"
        "bx r12\n");
}

static void world_damage_event(void *target,unsigned part,unsigned event,int damage,int extra,unsigned type)
{
    if(target!=world_thrust_damage_target)
        world_original_damage_event(target,part,event,damage,extra,type);
}

static void world_mount_damage(void *target,void *part,unsigned damage,unsigned type)
{
    if(target!=world_thrust_damage_target)
        world_original_mount_damage(target,part,damage,type);
}
#endif
static void (*world_original_contact_stop)(void *,void *);
static void world_contact_stop(void *manager,void *attack)
{
#if ML_WORLD_STYLE_ENHANCED
    /* world_burst marks its shell collider at shell+0x13a8. Skip the
     * native stop handler entirely so a detached hit cannot clear a
     * timer already applied to the hunter by a weapon contact. */
    if((word(attack,0x30)&0x08000000u)&&byte(attack,0x10)==2&&
       (uptr)word(attack,0x0c)+0x13a8==(uptr)attack)return;
#endif
    void *a=(void *)(uptr)world_attack_actor;
    if(world.move==W_SMALL&&world_owns_weapon_hit(attack)&&world_bound&&
       world_bound_actor==(u32)(uptr)a&&world.epoch==byte(a,AREA)&&
       u16(a,STATE)==16&&u16(a,ACTION)==w_action(W_SMALL)&&u16(a,MOTION)==0x500+world.slot&&
       byte(attack,0x6e)==0&&(word(attack,0x30)&8)&&word(attack,0x70)==(u32)(uptr)a){
        /* Only the outgoing contact pause is replaced. Two native timer
         * units are the slow timer's lightest positive integer request. */
        set_real(a,0x27ac,0);
        set_real(a,0x27b0,2);
        log_event("world_small_contact_stop",(u32)(uptr)a,byte(attack,6),u16(attack,0x34),word(a,0x27b0));
        return;
    }
    world_original_contact_stop(manager,attack);
}
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_PRESENTATION
static unsigned rise_contact_shell(void *,unsigned *,unsigned *);
#endif
static void world_monster_damage(void *manager,void *attack,void *target,void *point,
                                 void *v1,void *v2,void *part,void *shape)
{
    /* GU171350's native type42 path records the real intersection, hurtpart
     * and target, but skips damage, hitstop, sharpness and gauge callbacks.
     * Use it for World COL82; the delayed shells own the real damage.
     * Change the type after native collision filtering, then restore it before
     * returning to that pass. All other attacks retain their native path. */
#if ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
    void *hunter=(void *)(uptr)world.actor;
    if(hunter && local_guild(hunter)){
        if((uptr)attack==(uptr)hunter+0x3020){
            if(point && world_owns_weapon_hit(attack) && (world.move==W_FORESIGHT||world.move==W_SACRED||world.move==W_SMALL||(world.move==W_SILK&&(world_hit==W_TEMPERED_HIT||world_hit==W_SERENE_HIT))))std_hit(hunter,point,0);
            if(world.move!=W_DOWN&&world.move!=W_LAND)
                rise_pad_contact(hunter,attack,0,world_owns_weapon_hit(attack)?world_hit:-1);
#ifndef RISE_SE_TEMPERED_START
            rise_contact_audio(hunter,point,0,u16(attack,0x34));
#endif
        }
        else{
            unsigned tier_fx=0,index_fx=0;
            unsigned kind=rise_contact_shell(attack,&tier_fx,&index_fx);
            if(kind==W_KICK_HELM_SHELL&&point)std_helm_hit(hunter,point,tier_fx,index_fx);
            if(kind)rise_pad_contact(hunter,attack,kind,-1);
            if(kind>=4)rise_contact_audio(hunter,point,kind,u16(attack,0x34));
            if(kind==1&&point)mix_helm_contact(hunter,point,tier_fx,index_fx);
            if(point&&(kind==RISE_IAI_SHELL||kind==W_SAKURA_FIRST_SHELL||kind==W_SAKURA_SECOND_SHELL||kind==W_HARVEST_SHELL))std_hit(hunter,point,kind);
            if(kind==RISE_IAI_SHELL&&point)
                log_event("rise_iai_impact_fx",u16(attack,0x34),word(point,0),word(point,4),word(point,8));
        }
    }
#endif
#if ML_WORLD_STYLE_ENHANCED
    if(world.move==W_BIG && point && world_owns_weapon_hit(attack))
        mix_iai_contact((void *)(uptr)world_attack_actor,(const float *)point);
#endif
    unsigned contact_only=world.move==W_DOWN||world.move==W_LAND;
#if ML_WORLD_HELM_TRACE
    if(world_helm_trace_is_blade(attack))
        log_event("helm_trace_dispatch",u16(attack,0x34),(u32)(uptr)target,
                  (u32)(uptr)part,byte(attack,0x3a)|(world_owns_weapon_hit(attack)<<8));
#endif
#if ML_WORLD_STYLE_ENHANCED
    if(world_hit==MIX_THRUST_COL && world_owns_weapon_hit(attack)){
        void *work=(void *)(uptr)word(target,0x1428);
        if(work){
            /* The eight ordinary part totals also supply native HP damage.
             * Move only this contact's delta, retaining earlier queued hits. */
            uint16_t *queued=(uint16_t *)((uptr)work+0x488);
            uint16_t before[32];
            for(unsigned i=0;i<32;++i)before[i]=queued[i];

            void *previous_target=world_thrust_damage_target;
            unsigned id=u16(attack,0x34);
            u32 cut=word(attack,0x40)&2u;
            world_thrust_damage_target=target;
            put(attack,0x40,word(attack,0x40)&~2u);
            world_original_monster_damage(manager,attack,target,point,v1,v2,part,shape);
            if(u16(attack,0x34)==id)put(attack,0x40,word(attack,0x40)|cut);
            world_thrust_damage_target=previous_target;

            if((uptr)work==word(target,0x1428)){
                int damage=0;
                for(unsigned i=0;i<8;++i)damage+=(int16_t)(queued[i]-before[i]);
                for(unsigned i=0;i<32;++i)queued[i]=before[i];
                world_queue_thrust_hp(target,work,damage);
                if(damage>0&&world_attack_id==id&&world_owns_weapon_hit(attack)&&byte(target,AREA)==world.epoch)
                    mix_thrust_gain((void *)(uptr)world_attack_actor);
            }
            return;
        }
    }
#endif
    if(!contact_only||!world_owns_weapon_hit(attack)){
        if(world.move==W_SACRED && world.sacred_charge==3 && !world.hit_success &&
           target && point && world_owns_weapon_hit(attack) && world_attack_actor==world.actor &&
           world_hit>=W_SACRED_FIRST_HIT && world_hit<=W_SACRED_THIRD_HIT &&
           local_guild((void *)(uptr)world.actor)){
            void *owner=(void *)(uptr)world.actor;
            unsigned before=word(owner,0x2780);
            world.hit_success=1;
            world_original_gauge_gain(owner,30,0,0);
            log_event("sacred_release_gain",world_hit,world_attack_id,before,word(owner,0x2780));
        }
        world_original_monster_damage(manager,attack,target,point,v1,v2,part,shape);return;
    }
#if ML_WORLD_STYLE_ENHANCED
    world_helm_id_used=1;
#endif
    unsigned type=byte(attack,0x3a);
    *(unsigned char *)((uptr)attack+0x3a)=0x42;
    ((WMonsterDamage)(main_base+0x171350))(manager,attack,target,point,v1,v2,part);
    *(unsigned char *)((uptr)attack+0x3a)=(unsigned char)type;
#if ML_WORLD_HELM_TRACE
    log_event("helm_trace_dispatch_result",u16(attack,0x34),byte(attack,0xb4),
              word(attack,0xb0),word(attack,0xac));
#endif
}
static void (*world_original_shell_position)(void *);
typedef struct {unsigned shell,request,kind,helm_impact,fx_rank,fx_index;float until,point[3],helm_rate;} WShellPosition;
static WShellPosition world_shell_positions[32];
/* 371434 reads this float before multiplying the physical MV, independently
 * of element. Only our active, matching shell may supply a colour bonus. */
static float rise_helm_physical_rate(void *collider)
{
    if(!collider || word(collider,0xc)+0x13a8!=(uptr)collider)return 1.f;
    for(unsigned i=0;i<32;++i){
        const WShellPosition *p=world_shell_positions+i;
        if((p->kind==1||p->kind==W_KICK_HELM_SHELL) && p->shell && p->shell+0x13a8==(uptr)collider &&
           p->until>=world_elapsed && p->request==word((void *)(uptr)p->shell,0x136c))
            return p->helm_rate;
    }
    return 1.f;
}
#if ML_WORLD_STYLE_ENHANCED && ML_WORLD_PRESENTATION
static unsigned rise_contact_shell(void *attack,unsigned *tier,unsigned *index)
{
    for(unsigned i=0;i<32;++i){
        WShellPosition *p=world_shell_positions+i;
        if(p->shell && p->shell+0x13a8==(uptr)attack && p->until>=world_elapsed &&
           p->request==word((void *)(uptr)p->shell,0x136c)){*tier=p->fx_rank;*index=p->fx_index;return p->kind;}
    }
    return 0;
}
#endif
static void world_shell_position(void *shell)
{
    for(unsigned i=0;i<32;++i){
        WShellPosition *p=world_shell_positions+i;
        if(p->shell==(u32)(uptr)shell&&p->request==word(shell,0x136c)&&world_elapsed<=p->until){
            for(unsigned k=0;k<3;++k)set_real(shell,0x40+4*k,p->point[k]);
            return;
        }
    }
    world_original_shell_position(shell);
}
static void *world_monster(unsigned uid)
{
    void *manager=(void *)(uptr)*(u32 *)(main_base+0x1851fe0);
    return manager?((void *(*)(void *,u32))(main_base+0x5ceb4))(manager,uid):0;
}
static const float *world_bone(void *a,int bone)
{
    if(!a)return 0;
    uptr *vt=*(uptr **)a;
    return ((const float *(*)(void *,int))vt[(bone<0?0x54:0xd0)/4])(a,bone);
}
static const float *world_raw_bone(void *a,unsigned bone)
{
    unsigned count=word(a,0x490);uptr records=word(a,0x494);
    /* Native53aad8 resolves function IDs through498 into160-byte records494;
     * the posed matrix begins at record10.490 is the allocated record count. */
    return records&&count<=256&&bone<count?(const float *)(records+160*bone+0x10):0;
}
/* Source equipment helper47 is a child of left-hand function12, rather
 * than the hand origin itself. Samples use the same source local
 * coordinates as the real weapon attachment controller. */
#if ML_WORLD_FX_PROBE || ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
static unsigned world_joint47(void *a,float *out)
{
    unsigned motion=u16(a,MOTION);float frame=real(a,FRAME);
    const MLAttachmentClip *clip=0;
    for(unsigned i=0;i<sizeof(ml_attachment_clips)/sizeof(*clip);++i)
        if(motion==0x500+ml_attachment_clips[i].slot){clip=ml_attachment_clips+i;break;}
    if(!clip||!(frame>=0&&frame<10000))return 0;
    unsigned n=(unsigned)frame;if(n>=clip->frames)n=clip->frames-1;
    unsigned next=n+1<clip->frames?n+1:n;float f=frame-(float)n;if(f>1)f=1;
    const float *x=ml_attachment_samples[clip->offset+n]+7,*y=ml_attachment_samples[clip->offset+next]+7;
    const float *m=world_bone(a,12);if(!m)return 0;
    float p[3];for(unsigned k=0;k<3;++k)p[k]=x[k]+(y[k]-x[k])*f;
    for(unsigned k=0;k<3;++k)out[k]=m[12+k]+m[k]*p[0]+m[4+k]*p[1]+m[8+k]*p[2];
    return 1;
}
#endif
static int world_nearest_bone(void *target,const void *a)
{
    float nearest=1.0e30f;int bone=-1;
    unsigned count=word(target,0x490);if(count>256)return -1;
    for(unsigned i=0;i<count;++i){
        const float *m=world_raw_bone(target,i);if(!m)break;
        float d=0;for(unsigned k=0;k<3;++k){float v=m[12+k]-real(a,0x40+4*k);d+=v*v;}
        if(d<nearest){nearest=d;bone=(int)i;}
    }
    return bone;
}
static unsigned world_inverse(const float *m,const float *p,float *out)
{
    float x=p[0]-m[12],y=p[1]-m[13],z=p[2]-m[14];
    float a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],i=m[10];
    float det=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if(!(det>0.000001f||det<-.000001f))return 0;
    out[0]=((e*i-f*h)*x+(c*h-b*i)*y+(b*f-c*e)*z)/det;
    out[1]=((f*g-d*i)*x+(a*i-c*g)*y+(c*d-a*f)*z)/det;
    out[2]=((d*h-e*g)*x+(b*g-a*h)*y+(a*e-b*d)*z)/det;
    for(unsigned j=0;j<3;++j)if(!(out[j]>-1000000&&out[j]<1000000))return 0;
    return 1;
}
#include "std_iai_contact.inc"
static void world_follow_clear(void)
{
    for(unsigned i=0;i<WORLD_FOLLOW_CAPACITY;++i){world_follow[i].live=0;world_follow[i].remaining=0;}
#if ML_WORLD_PRESENTATION
    for(unsigned i=0;i<32;++i)world_shell_positions[i].helm_impact=0;
#endif
#if ML_WORLD_STYLE_ENHANCED
    for(unsigned i=0;i<10;++i)rise_iai_contacts[i].target=0;
#endif
    std_iai_anchor.live=0;
    world_helm_tier=0;
    world_helm_count=world_helm_emitted=0;
    for(unsigned i=0;i<10;++i)world_primary_cooldown[i].target=0;
}
#if ML_WORLD_STYLE_ENHANCED
#include "world_silk_follow.inc"
#endif
static void world_follow_capture(void *a)
{
    unsigned helm=world.move==W_DOWN||world.move==W_LAND;
    if((helm&&world_helm_count>=7)||(!helm&&world.move!=W_BIG)||!world_contact(a)){
        HELM_CAPTURE_REJECT(1,byte(a,0x30d4)|(world_helm_count<<8));
        return;
    }
#if ML_WORLD_STYLE_ENHANCED
    /* Sunbreak's successful Iai checks the outgoing hit work for AddLv.
     * This callback owns the current blade contact, even before w_step. */
    if(!helm&&(world.counter_success||world_counter_seen))world.iai_counter_hit=1;
#endif
    /* A no-color Iai still records the hit target for its camera, although
     * it has no delayed damage shell. */
    unsigned tier=helm?world_helm_tier:world.rank;
    if((helm&&!tier)||tier>3){HELM_CAPTURE_REJECT(2,tier);return;}
    void *target=(void *)(uptr)word(a,0x30d0);void *part=(void *)(uptr)word(a,0x30cc);
    void *data=(void *)(uptr)word(target,0x1428);unsigned uid=byte(data,0x1b5);
    if(world_monster(uid)!=target||byte(target,AREA)!=world.epoch){
        HELM_CAPTURE_REJECT(3,uid|(byte(target,AREA)<<8));
        return;
    }
    int bone=(int16_t)u16(part,0);if(bone==255)bone=-1;
    if(helm||world.counter_success||world_counter_seen){
        int other=(int16_t)u16(part,2);if(other==255)other=-1;
        const float *m1=world_bone(target,bone),*m2=world_bone(target,other);
        if(m1&&m2){
            float d1=0,d2=0;
            for(unsigned k=0;k<3;++k){float p=real(a,0x3040+4*k),x=m1[12+k]-p,y=m2[12+k]-p;d1+=x*x;d2+=y*y;}
            if(d2<d1)bone=other;
        }
    }
    const float *hit=(const float *)((uptr)a+0x3040);
    WFollow record={.live=1,.target=(uptr)target,.uid=uid,.area=world.epoch,.tier=tier,
                    .age=world_elapsed,.bone=bone};
    if(!helm&&world.world_iai){
        int nearest=world_nearest_bone(target,a);
        const float *raw=nearest<0?0:world_raw_bone(target,(unsigned)nearest);
        if(raw){
            record.bone=nearest;
            record.kind=world.counter_success||world_counter_seen?3:2;
            for(unsigned k=0;k<3;++k)record.point[k]=hit[k]-raw[12+k];
        }
    }
    if(!record.kind){
        const float *m=world_bone(target,bone);
        if(!m||!world_inverse(m,hit,record.point)){HELM_CAPTURE_REJECT(5,(u32)bone);return;}
        record.kind=helm?1:RISE_IAI_SHELL;
        record.local=1;
    }
    if(!helm){
        if(!std_iai_anchor.live||world.world_iai)std_iai_anchor=record;
        if(world.world_iai){
            if(!tier)return;
            record.kind=world.counter_success||world_counter_seen?3:2;
            record.remaining=.5f;
            world_follow[7]=record;
            log_event("world_follow_capture",(uptr)a,record.kind,tier,uid);
            return;
        }
        if(!world.counter_success&&!world_counter_seen)return;
        unsigned id=u16(a,0x3054), entry=10;
        for(unsigned i=0;i<10;++i){
            if(rise_iai_contacts[i].target==(uptr)target && rise_iai_contacts[i].id==id &&
               rise_iai_contacts[i].bind==bind_generation)return;
            if(entry==10 && (!rise_iai_contacts[i].target || rise_iai_contacts[i].bind!=bind_generation ||
                             rise_iai_contacts[i].id!=id))entry=i;
        }
        if(entry<10){
            rise_iai_contacts[entry].target=(uptr)target;
            rise_iai_contacts[entry].id=id;
            rise_iai_contacts[entry].bind=bind_generation;
            unsigned segment=0;
            for(unsigned i=8;i<WORLD_FOLLOW_CAPACITY&&segment<3;++i){
                if(world_follow[i].live)continue;
                record.emitted=segment;
                record.remaining=(70+4*segment)/60.f;
                record.rate=1.f;
                world_follow[i]=record;
                ++segment;
            }
            log_event("rise_iai_mark",id,uid,segment,(u32)real(a,FRAME));
        }
        return;
    }
    WFollow *job=world_follow+world_helm_count;
    if(job->remaining>0){HELM_CAPTURE_REJECT(6,world_helm_count);return;}
    record.rate=mix_iceborne_colour[tier];
    record.emitted=world_helm_count;
    record.remaining=world_helm_count?world_follow[world_helm_count-1].remaining+.05f:.4f;
    *job=record;
    if(helm){
        ++world_helm_count;
        for(unsigned i=0;i<10;++i)if(!world_primary_cooldown[i].target||world_primary_cooldown[i].target==(u32)(uptr)target){
            world_primary_cooldown[i]=(WPrimaryCooldown){(u32)(uptr)target,world_elapsed+1.5f/60};break;
        }
        log_event("world_helm_primary",(u32)(uptr)a,world_helm_count,(u32)(uptr)target,(u32)real(a,FRAME));
        log_event("world_helm_clock",(u32)(uptr)a,world_helm_count,(u32)(world_elapsed*1000),(u32)real(a,FRAME));
    }
    log_event("world_follow_capture",(u32)(uptr)a,job->kind,tier,uid);
}
static u32 world_monster_query(void *manager,void *attack,void *target)
{
    unsigned own=world_owns_weapon_hit(attack);
    unsigned helm=own&&(world.move==W_DOWN||world.move==W_LAND);
#if ML_WORLD_HELM_TRACE
    const unsigned trace=world_helm_trace_is_blade(attack);
    if(trace)
        log_event("helm_trace_query",u16(attack,0x34),(u32)(uptr)target,
                  world_attack_id|(own<<16),byte(attack,0xb4));
#endif
    if(helm){
        if(world_helm_count>=7)return 0;
        for(unsigned i=0;i<10;++i)if(world_primary_cooldown[i].target==(u32)(uptr)target&&world_elapsed<world_primary_cooldown[i].next){
#if ML_WORLD_HELM_TRACE
            log_event("helm_trace_query_cooldown",u16(attack,0x34),(u32)(uptr)target,world_helm_count,0);
#endif
            return 0;
        }
    }
    u32 result=std_iai_query(manager,attack,target,own);
#if ML_WORLD_HELM_TRACE
    if(trace){
        log_event("helm_trace_query_result",u16(attack,0x34),result,byte(attack,0xb4),word(attack,0xb0));
        log_event("helm_trace_query_part",u16(attack,0x34),word(attack,0xac),world_attack_id,world_helm_count);
    }
#endif
    /* Query returns once per actual target, unlike polling the last-contact
     * field next update. The native pass owns every intersection and callback. */
#if ML_WORLD_STYLE_ENHANCED
    if(own&&byte(attack,0xb4)==1&&word(attack,0xb0)==(u32)(uptr)target)
        world_silk_follow_capture((void *)(uptr)world.actor,target);
#endif
    if((helm||world.move==W_BIG)&&own&&byte(attack,0xb4)==1&&
       word(attack,0xb0)==(u32)(uptr)target)
        world_follow_capture((void *)(uptr)world.actor);
    return result;
}
static unsigned world_burst(void *a,WFollow *job,const float *point)
{
    /* GU can deliver another blade contact after a tail fallback has already
     * emitted on a long frame. Remaining<=0 is not an unused slot: retain
     * a per-Helm ordinal ledger so that contact cannot emit the same segment
     * again. Reset only for a new Helm or ownership teardown. */
    if(job->kind==1&&(world_helm_emitted&(1u<<job->emitted))){
        log_event("world_helm_duplicate_suppressed",(u32)(uptr)a,job->emitted,world_helm_count,world_helm_emitted);
        return 0;
    }
    /*2122234 and21255f5 select the last shell for ordinal6, for genuine
     * and fallback contacts alike. Its source COL part multiplier is3.0,
     * versus0.9 for earlier shells; physical/elemental values stay equal. */
    unsigned source=(job->kind==1?(job->emitted==6?1020:1000):1010)+job->tier,hit=0,shape=0;
    if(job->kind>=4)source=job->kind;
    for(unsigned i=0;i<sizeof(world_hits)/sizeof(*world_hits);++i)
        if(world_hits[i].source==source){hit=world_hits[i].hit;shape=world_hits[i].shape;break;}
    if(job->kind==W_KICK_HELM_SHELL&&job->tier>=2){
        void *table=(void *)(uptr)word((void *)(uptr)word(a,0x3198),0x64);
        unsigned tier_row=135+job->tier;
        if(table&&word(table,8)>tier_row)hit=tier_row;
    }
    /* Row 110 is repurposed for Rise's 17-MV slash. Use the intact
     * World yellow shell as the template for the white follow-up. */
    if(job->kind==2||job->kind==3){
        if(job->tier==1)hit=111;
    }
    if(job->kind==RISE_IAI_SHELL)shape=10; /* RCOL group 0: one origin-centred sphere, radius 1m. */
    if(!hit)return 0;
    void *manager=(void *)(uptr)*(u32 *)(main_base+0x1892550);if(!manager)return 0;
    unsigned char *r=((void *(*)(u32,u32))(main_base+0x474204))(0x30,0x10);if(!r)return 0;
    for(unsigned i=0;i<0x30;++i)r[i]=0;
    put(r,0,main_base+0x1760e2c);put(r,4,45);put(r,12,(u32)(uptr)a);
    for(unsigned i=0;i<3;++i)set_real(r,16+4*i,point[i]);
    *(uint16_t *)(r+32)=job->uid;*(uint16_t *)(r+34)=255;
    void *shell=((void *(*)(void *,void *,u32))(main_base+0x48c4f0))(manager,r,0);
    if(!shell)return 0;
    if(job->kind==1)world_helm_emitted|=1u<<job->emitted;
    /* World21253a6 starts regeneration with the first emitted shell, rather
     * than the earlier zero-damage blade contact. */
    if(job->kind==1&&job->emitted==0)world_helm_regen=job->tier==3?15:10;
    /* World resolves the delayed contact point at emission. Sakura normally
     * follows its target bone every frame (474674), so intercept that updater
     * only for these owned shells and retain the emitted World position. */
    for(unsigned i=0;i<32;++i)if(!world_shell_positions[i].shell||world_shell_positions[i].until<world_elapsed){
        world_shell_positions[i]=(WShellPosition){.shell=(u32)(uptr)shell,.request=word(shell,0x136c),.kind=job->kind,.fx_rank=job->tier,.fx_index=job->emitted,
            .helm_impact=job->kind==1?1:(job->kind==2||job->kind==3)?2:0,
            .helm_rate=job->rate,.until=world_elapsed+.6f,.point={point[0],point[1],point[2]}};break;
    }
    /* Native674404 uses byte7 as started and byte6 as burst count. 255
     * suppresses the Sakura repeat branch; each World job owns one contact.
     * 1378 is elapsed age, not remaining life: advancing it kills the shell. */
    *(unsigned char *)((uptr)shell+6)=255;*(unsigned char *)((uptr)shell+7)=1;
    void *collider=(void *)((uptr)shell+0x13a8);
    ((void (*)(void *,void *,void *,u32,u32,u32))(main_base+0x2b7520))(a,shell,collider,1,hit,0);
    put(collider,0x88,shape);
    /* The unused World Iai shells have no native mark. Sunbreak IaiSuccess
     * already carries the same slash hit mark as its blade and no shell EPV.
     * Keep GU's hit-table mark on each successful contact, at its intersection. */
#if ML_WORLD_PRESENTATION
    if(job->kind==2||job->kind==3)*(uint16_t *)((uptr)collider+0x52)=0;
#endif
    /* Both source delayed shell SHLPs live for0.5s. A3-frame shortcut could
     * expire before the collision pass on a slow frame; native attack IDs
     * already prevent repeat damage to the same target. */
    float active=30.f;
    if(job->kind==2||job->kind==3){
        static const uint16_t normal[]={0,55,72,86},counter[]={0,80,84,86};
        unsigned power=(job->kind==3?counter:normal)[job->tier];
        *(uint16_t *)((uptr)collider+0x38)=power;
        *(uint16_t *)((uptr)collider+0x9c)=power;
        log_event("world_iai_follow",job->tier,power,job->kind,hit);
    }
#if ML_WORLD_STYLE_ENHANCED
    if(job->kind==1||job->kind==W_KICK_HELM_SHELL){
        /* Thrust follow-ups only. Keep the pre-spend Iceborne colour rate. */
        static const uint16_t power[]={0,11,18,28};
        uint16_t mv=job->kind==1?power[job->tier]:7;
        *(uint16_t *)((uptr)collider+0x38)=mv;
        *(uint16_t *)((uptr)collider+0x9c)=mv;
        log_event("helm_physical",job->tier,job->emitted,mv,word(&job->rate,0));
    }
    if(job->kind==RISE_IAI_SHELL){
        unsigned rank=word(a,0x3330);
        unsigned power=17*(100+(rank<=3?4*rank:0))/100;
        *(uint16_t *)((uptr)collider+0x38)=(uint16_t)power;
        active=job->emitted==2?2.f:4.f;
    }
#endif
    set_real(collider,0x5c,0);set_real(collider,0x60,active);
    put(collider,0x30,word(collider,0x30)|0x08000000u);
    if(job->kind>=4 && job->kind!=W_KICK_HELM_SHELL)set_real(collider,0x98,real(collider,0x98)*job->rate);
    if(job->kind==3)set_real(collider,0x98,real(collider,0x98)*1.3f);
    typedef float (__attribute__((pcs("aapcs-vfp"))) *ShellFloat)(void *,u32);
    float lifetime=((ShellFloat)(main_base+0x4a2ed0))(shell,0);
    set_real(shell,0x1378,lifetime>active?lifetime-active:0);
    log_event("world_burst",(u32)(uptr)a,source,job->emitted,(u32)(uptr)shell);
#if ML_WORLD_PRESENTATION && ML_WORLD_STYLE_ENHANCED
    if(job->kind==RISE_IAI_SHELL)
        log_event("rise_iai_hit_mark",u16(collider,0x34),byte(collider,0x52),job->uid,job->emitted);
#endif
    return 1;
}
static void world_follow_tick(void *a,float dt)
{
    world_elapsed+=dt;
    for(unsigned i=0;i<WORLD_FOLLOW_CAPACITY;++i){
        WFollow *job=world_follow+i;if(!job->live)continue;
        /* Source2125860 retains a pending Iai shell only in action0x66.
         * An already emitted shell owns its lifetime independently. */
        if((job->kind==2||job->kind==3)&&(world.move!=W_BIG||u16(a,STATE)!=16||u16(a,ACTION)!=w_action(W_BIG))){job->live=0;continue;}
        void *target=world_monster(job->uid);
        if(job->area!=byte(a,AREA)||(u32)(uptr)target!=job->target||
           byte(target,AREA)!=job->area||world_elapsed-job->age>3){job->live=0;continue;}
#if ML_WORLD_STYLE_ENHANCED
        if(job->parry_bind){
            if(job->parry_bind!=bind_generation||world.move!=W_SACRED||world.source!=W_SACRED_MANUAL){
                job->live=0;
                continue;
            }
            if(!world.counter_success&&!world_counter_seen)continue;
            const unsigned rank=world_harvest_live_rank(a);
            const unsigned count=harvest_shells[HARVEST_SACRED].count[rank];
            if(job->emitted>=count||!world_harvest_inside(a)){job->live=0;continue;}
            job->rate=harvest_shells[HARVEST_SACRED].rate[rank];
            job->parry_bind=0;
            if(!job->emitted)log_event("rise_silk_parry_release",(uptr)a,job->kind,(rank<<16)|count,job->uid);
        }
#endif
        if(!(job->remaining>0)){job->live=0;continue;}
        job->remaining-=dt;
        if(job->remaining<=0){
            unsigned rotate=job->local;
            const float *m=rotate?world_bone(target,job->bone):world_raw_bone(target,(unsigned)job->bone);
            if(!m){job->live=0;continue;}
            float point[3];for(unsigned k=0;k<3;++k)
                point[k]=rotate?m[k]*job->point[0]+m[4+k]*job->point[1]+m[8+k]*job->point[2]+m[12+k]:m[12+k]+job->point[k];
            /* Source2125425..563c fills unrecorded tail slots only when the
             * last genuine contact emits. All missing slots share0.05s;
             * existing real contacts retain their own bone/point/due time. */
            if(job->kind==1&&i+1==world_helm_count&&world_helm_count<7){
                for(unsigned j=world_helm_count;j<7;++j)if(!world_follow[j].live){
                    world_follow[j]=*job;world_follow[j].emitted=j;world_follow[j].remaining=.05f;
                }
                /* Slots 0..6 are reserved for Helm Breaker. Start newly
                 * filled slots on the next tick and still process Iai at 7. */
                i=6;
            }
            /* Sunbreak IaiSuccess uses the same RCOL 3 at every colour,
             * including an uncoloured start. World still requires a level. */
            if(job->tier || job->kind==RISE_IAI_SHELL){
#if ML_WORLD_HELM_TRACE
                if(!world_burst(a,job,point)&&job->kind==1)
                    log_event("helm_trace_burst_reject",(u32)(uptr)a,job->emitted,job->tier,job->uid);
#else
                world_burst(a,job,point);
#endif
            }
            job->live=0;
        }
    }
}
