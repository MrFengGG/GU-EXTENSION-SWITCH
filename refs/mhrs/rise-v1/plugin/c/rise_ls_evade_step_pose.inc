enum {
    EVADE_STEP_JOINTS=19,
    EVADE_STEP_RECORDS=0x494,
    EVADE_STEP_RECORD_SIZE=0xa0,
    EVADE_STEP_RECORD_DEPTH=0xc,
    EVADE_STEP_RECORD_WORLD=0x10,
    EVADE_STEP_RECORD_ROTATION=0x60,
    EVADE_STEP_RECORD_POSITION=0x80,
};

extern unsigned ml_ls_pose_relative(const float *,const float *,float *);
static FieldTrackSample native_step_track;
struct EvadeStepPose {
    float hips[16];
    struct FieldTrackValue local[EVADE_STEP_JOINTS][2];
};
static struct {
    Word actor;
    unsigned area,motion;
    struct EvadeStepPose pose;
} evade_step_departure;
static struct {
    Word actor, bank;
    unsigned area, motion, group, action, iai_idle;
    float start, blend;
    float yaw_sin, yaw_cos;
    struct EvadeStepPose pose;
} evade_step_pose;

static bool sample_evade_step_pose(Word actor,struct EvadeStepPose *snapshot)
{
    Word records=FIELD(Word,actor,EVADE_STEP_RECORDS);
    if(!records||FIELD(Word,actor,FIELD_SKELETON_JOINTS)!=EVADE_STEP_JOINTS)return false;
    const float *parents[EVADE_STEP_JOINTS]={(const float *)(uintptr_t)(actor+0xb0)};
    unsigned previous_depth=0;
    /* A second bind in this update may already have replaced the local
     * channels. The world matrices still hold the pose presented by GU. */
    for(unsigned joint=0;joint<EVADE_STEP_JOINTS;++joint){
        Word record=records+joint*EVADE_STEP_RECORD_SIZE;
        unsigned depth=FIELD(Word,record,EVADE_STEP_RECORD_DEPTH);
        if(depth>=EVADE_STEP_JOINTS-1||depth>previous_depth+1||(!joint&&depth))return false;
        const float *world=(const float *)(uintptr_t)(record+EVADE_STEP_RECORD_WORLD);
        float pose[7];
        if(!ml_ls_pose_relative(parents[depth],world,pose))return false;
        for(unsigned axis=0;axis<4;++axis){
            snapshot->local[joint][0].axes[axis]=pose[axis+3];
            snapshot->local[joint][1].axes[axis]=axis<3?pose[axis]:1.f;
        }
        parents[depth+1]=world;
        previous_depth=depth;
    }
    for(unsigned i=0;i<16;++i)
        snapshot->hips[i]=FIELD(float,records,EVADE_STEP_RECORD_WORLD+i*4);
    for(unsigned i=0;i<3;++i)snapshot->hips[12+i]-=FIELD(float,actor,0xe0+4*i);
    return true;
}

void ml_ls_evade_departure_pose(Word actor,unsigned motion)
{
    if(!native_step_track)return;
    evade_step_departure.actor=0;
    if(!sample_evade_step_pose(actor,&evade_step_departure.pose))return;
    evade_step_departure.actor=actor;
    evade_step_departure.area=FIELD(uint8_t,actor,ROLL_AREA);
    evade_step_departure.motion=motion;
}

unsigned ml_ls_evade_step_pose(Word actor,unsigned motion,float start,float blend,unsigned use_roll_pose)
{
    if(!native_step_track)return 0;
    evade_step_pose.actor=0;
    if(use_roll_pose&&evade_step_departure.actor==actor&&
       evade_step_departure.area==FIELD(uint8_t,actor,ROLL_AREA)&&
       evade_step_departure.motion==FIELD(uint16_t,actor,MAIN_MOTION)){
        evade_step_pose.pose=evade_step_departure.pose;
        evade_step_departure.actor=0;
    }else if(!sample_evade_step_pose(actor,&evade_step_pose.pose))return 0;
    evade_step_pose.bank=field_actor_bank(actor);
    evade_step_pose.area=FIELD(uint8_t,actor,ROLL_AREA);
    evade_step_pose.motion=motion;
    evade_step_pose.group=FIELD(uint16_t,actor,ACTION_GROUP);
    evade_step_pose.action=FIELD(uint16_t,actor,ACTION_NO);
    evade_step_pose.start=start;
    evade_step_pose.blend=blend;
    evade_step_pose.iai_idle=0;
    evade_step_pose.actor=actor;
    return 1;
}

unsigned ml_ls_iai_idle_pose(Word actor,unsigned motion,float start,float yaw_sin,float yaw_cos)
{
    if(!ml_ls_evade_step_pose(actor,motion,start,8.f,1))return 0;
    /* The motion sampler can run before GU publishes its new quaternion. */
    evade_step_pose.iai_idle=1;
    evade_step_pose.yaw_sin=yaw_sin;
    evade_step_pose.yaw_cos=yaw_cos;
    return 1;
}

/* GU can level the hunter's model basis at the climb before evaluating the
 * new clip. Retarget the visible pelvis into that basis at each sample. */
static void evade_step_anchored_hips(Word actor,struct FieldTrackValue *value,unsigned rotation)
{
    float x=FIELD(float,actor,0x50),y=FIELD(float,actor,0x54);
    float z=FIELD(float,actor,0x58),w=FIELD(float,actor,0x5c);
    float model[16]={
        1.f-2.f*(y*y+z*z),2.f*(x*y+z*w),2.f*(x*z-y*w),0.f,
        2.f*(x*y-z*w),1.f-2.f*(x*x+z*z),2.f*(y*z+x*w),0.f,
        2.f*(x*z+y*w),2.f*(y*z-x*w),1.f-2.f*(x*x+y*y),0.f,
        0.f,0.f,0.f,1.f,
    };
    if(evade_step_pose.iai_idle){
        float sn=evade_step_pose.yaw_sin,cs=evade_step_pose.yaw_cos;
        model[0]=model[10]=cs;
        model[2]=-sn;model[8]=sn;
        model[1]=model[4]=model[6]=model[9]=0.f;
        model[5]=1.f;
    }
    float local[7];
    if(ml_ls_pose_relative(model,evade_step_pose.pose.hips,local)){
        unsigned axes=rotation?4:3;
        for(unsigned axis=0;axis<axes;++axis)value->axes[axis]=local[axis+(rotation?3:0)];
    }
}

void ml_ls_iai_idle_commit(Word actor)
{
    if(evade_step_pose.actor!=actor||!evade_step_pose.iai_idle||
       FIELD(uint16_t,actor,MAIN_MOTION)!=evade_step_pose.motion)return;
    Word hips=FIELD(Word,actor,EVADE_STEP_RECORDS);
    if(!hips)return;
    /* The heading update can compose a matrix before it samples idle tracks. */
    struct FieldTrackValue rotation=evade_step_pose.pose.local[0][0];
    struct FieldTrackValue position=evade_step_pose.pose.local[0][1];
    evade_step_anchored_hips(actor,&rotation,1);
    evade_step_anchored_hips(actor,&position,0);
    for(unsigned axis=0;axis<4;++axis){
        FIELD(float,hips,EVADE_STEP_RECORD_ROTATION+4*axis)=rotation.axes[axis];
        FIELD(float,hips,EVADE_STEP_RECORD_POSITION+4*axis)=position.axes[axis];
    }
}

static struct FieldTrackValue __attribute__((pcs("aapcs-vfp"))) ls_step_track(
    struct FieldTrackCursor *cursor,float frame)
{
    struct FieldTrackValue pose=native_step_track(cursor,frame);
    Word actor=evade_step_pose.actor;
    if(!actor)return pose;
    Word cache=FIELD(Word,actor,FIELD_SKELETON_CACHE);
    Word offset=(Word)(uintptr_t)cursor-cache;
    if(!cache||offset>=EVADE_STEP_JOINTS*FIELD_JOINT_CACHE_SIZE)return pose;
    unsigned usage=offset%FIELD_JOINT_CACHE_SIZE;
    if(usage!=0&&usage!=0x10)return pose;
    if(FIELD(uint16_t,actor,MAIN_MOTION)!=evade_step_pose.motion||
       FIELD(uint16_t,actor,ACTION_GROUP)!=evade_step_pose.group||
       FIELD(uint16_t,actor,ACTION_NO)!=evade_step_pose.action||
       FIELD(uint8_t,actor,ROLL_AREA)!=evade_step_pose.area||
       field_actor_bank(actor)!=evade_step_pose.bank){
        evade_step_pose.actor=0;
        return pose;
    }

    float age=frame-evade_step_pose.start;
    /* Retire a completed handoff. Re-entering the same idle or wrapping
     * its clip must sample GU's live pose, never the old landing pose. */
    if(age>=evade_step_pose.blend){
        evade_step_pose.actor=0;
        return pose;
    }
    float weight=age>0.f?age/evade_step_pose.blend:0.f;
    weight=weight*weight*(3.f-2.f*weight);
    unsigned rotation=usage==0;
    unsigned joint=offset/FIELD_JOINT_CACHE_SIZE;
    struct FieldTrackValue previous=evade_step_pose.pose.local[joint][!rotation];
    if(!joint)evade_step_anchored_hips(actor,&previous,rotation);
    return field_blend_track(previous,pose,weight,rotation,false);
}

static void install_evade_step_pose(void)
{
    /* Use the shared track sampler, leaving the Shield Axe's two skeleton
     * entry hooks available when both mods are loaded. */
    if(morph_weapon_entry(0xafe6d4,0xe92d47f0,0xed2d8b02))
        forge_hook_create((void *)(uintptr_t)(base+0xafe6d4),(void *)ls_step_track,(void **)&native_step_track);
}
