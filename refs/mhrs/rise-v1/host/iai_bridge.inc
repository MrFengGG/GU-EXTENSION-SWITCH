#include <stddef.h>
#include <stdatomic.h>
#include "iai_snapshot.h"
static atomic_flag iai_lock = ATOMIC_FLAG_INIT;
static IaiSnapshot iai_state;
static uint64_t iai_last_ns;
static uint64_t iai_ribbon_last_ns;
static struct {
    uint64_t present;
    float frame;
    bool active, detached;
} iai_stopped;
static struct {
    uint64_t present;
    uint32_t binding;
    float anchor[16], stopped, frame, end;
} iai_water_tail;
static struct {
    uint64_t present;
    uint32_t serial;
    float stopped, age;
} iai_tempered_tails[IAI_SPIRIT_SLOTS];
typedef struct {
    uint64_t present;
    uint32_t serial;
    float age,stop;
} IaiMeshTail;
static IaiMeshTail iai_mesh_tails[IAI_SPIRIT_SLOTS];
static uint16_t iai_mesh_motion,iai_mesh_state;
static uint16_t iai_blade_motion,iai_blade_state;
static uint64_t iai_sacred_sheathe_present;
static uint16_t iai_sacred_sheathe_motion,iai_sacred_sheathe_state;
static struct {
    uint64_t present;
    IaiChargeSnapshot snapshot;
} iai_charge_tails[IAI_SHARED_CHARGE_TAILS];
static uint16_t iai_charge_motion,iai_charge_state;
unsigned iai_tempered_silk_fade_frames(void);
unsigned iai_mesh_lifetime(unsigned epv);
float iai_sacred_sheathe_end_age(float stop);
float iai_water_end_age(float stop);
static float iai_simulation_step(void) {
    uint32_t system=LD32(0x2326764u);
    return system ? LDF(system+0x68) : 0.f;
}
static uint32_t iai_owner(void) {
    uint32_t gc=LD32(0x1a8ca48u),players=LD32(0x1a85b58u);
    uint32_t slot=gc?LD32(gc+0x30):4;
    return players && slot<4 ? LD32(players+0x1c+4*slot) : 0;
}
static void iai_stop_spirit_mesh(IaiSpiritSnapshot *effect,IaiMeshTail *tail) {
    effect->detached=IAI_MESH_EMISSION_STOPPED;
    if(tail->stop>=0.f)return;
    tail->stop=fmaxf(tail->age,effect->age);
    LOG("[spirit] EPV %u interrupted age %.2f origin %.2f %.2f %.2f\n",
        effect->epv,tail->stop,effect->position[0],effect->position[1],effect->position[2]);
}
static void iai_stop_sacred_sheathe(IaiSacredSheatheSnapshot *light,float stop) {
    light->stop=stop;
    LOG("[sacred sheathe] interrupted age %.2f Cog %.2f %.2f %.2f\n",
        light->stop,light->cog[12],light->cog[13],light->cog[14]);
}
static void iai_stop_shared_charge(void) {
    IaiChargeSnapshot *charge=&iai_state.shared_charge;
    if(!charge->visible)return;
    unsigned slot=0;
    for(unsigned i=0;i<IAI_SHARED_CHARGE_TAILS;++i){
        const IaiChargeSnapshot *candidate=&iai_charge_tails[i].snapshot;
        if(!candidate->serial){
            slot=i;
            break;
        }
        if(candidate->frame>iai_charge_tails[slot].snapshot.frame)slot=i;
    }
    iai_charge_tails[slot].present=g_present_count;
    iai_charge_tails[slot].snapshot=*charge;
    iai_charge_tails[slot].snapshot.visible=2;
    charge->visible=0;
    LOG("[iai] shared charge stopped age %.2f\n",charge->frame-40.f);
}
bool iai_scene_snapshot(void *snapshot,bool retain_blades) {
    enum { player_area=0x1054 };
    while(atomic_flag_test_and_set_explicit(&iai_lock,memory_order_acquire)) {}
    uint32_t owner=iai_state.owner;
    if(iai_state.shared_charge.visible && owner && kernel_mapped(owner+0x4b4,2) &&
       kernel_mapped(owner+0x2506,2) &&
       (LD16(owner+0x4b4)!=iai_charge_motion || LD16(owner+0x2506)!=iai_charge_state)){
        /* Native reactions can suspend snapshots from the weapon update. */
        iai_stop_shared_charge();
    }
    IaiSnapshot *out=snapshot;
    *out=iai_state;
    if((out->sakura_binding || out->helm_binding) && owner && iai_owner()==owner &&
       kernel_mapped(owner+0x4b4,2) && kernel_mapped(owner+0x2506,2) &&
       (LD16(owner+0x4b4)!=iai_blade_motion || LD16(owner+0x2506)!=iai_blade_state)){
        /* The reaction can take over before the weapon update gets to submit
           a packet. Keep the existing world strip, but stop sampling the pose. */
        out->sakura_binding=out->helm_binding=0;
        out->clock=fmaxf(0.f,iai_simulation_step());
    }
    IaiSacredSheatheSnapshot *light=&out->sacred_sheathe_light;
    if(light->serial && owner && iai_owner()==owner && kernel_mapped(owner+0x4b4,2) &&
       kernel_mapped(owner+0x2506,2)){
        IaiSacredSheatheSnapshot *current=&iai_state.sacred_sheathe_light;
        uint64_t present=g_present_count;
        if(current->stop<0.f && (LD16(owner+0x4b4)!=iai_sacred_sheathe_motion ||
                                LD16(owner+0x2506)!=iai_sacred_sheathe_state))
            iai_stop_sacred_sheathe(current,current->age);
        if(current->stop>=0.f){
            const float end=iai_sacred_sheathe_end_age(current->stop);
            float before=current->age;
            if(present>iai_sacred_sheathe_present && before<end)
                current->age+=(float)(present-iai_sacred_sheathe_present)*fmaxf(0.f,iai_simulation_step());
            if(before<end && current->age>=end)
                LOG("[sacred sheathe] finished age %.2f\n",current->age);
            if(current->age>=end)light->serial=0;
        }
        iai_sacred_sheathe_present=present;
        if(light->serial)*light=*current;
    }
    bool shared_tail=false;
    for(unsigned i=0;i<IAI_SHARED_CHARGE_TAILS;++i){
        IaiChargeSnapshot *charge=&iai_charge_tails[i].snapshot;
        if(!charge->serial)continue;
        uint64_t present=g_present_count;
        if(present>iai_charge_tails[i].present)
            charge->frame+=(float)(present-iai_charge_tails[i].present)*fmaxf(0.f,iai_simulation_step());
        iai_charge_tails[i].present=present;
        if(charge->frame>=IAI_SHARED_CHARGE_END){
            LOG("[iai] shared charge finished age %.2f\n",charge->frame-40.f);
            charge->serial=0;
        }else{
            out->shared_charge_tails[i]=*charge;
            shared_tail=true;
        }
    }
    out->water_stop=-1.f;
    uint64_t now=plat_now_ns(),elapsed=now-iai_last_ns;
    bool ribbon_tail=false;
    if(now-iai_ribbon_last_ns<250000000){
        for(unsigned i=0;i<IAI_WEAPON_RIBBON_SLOTS;++i)
            ribbon_tail|=out->weapon_ribbons[i].serial!=0;
    }
    bool iai_tail=false;
    if(iai_stopped.active){
        uint64_t present=g_present_count;
        out->clock=fmaxf(0.f,iai_simulation_step());
        if(present>iai_stopped.present)
            iai_stopped.frame+=(float)(present-iai_stopped.present)*out->clock;
        iai_stopped.present=present;
        if(out->visible==2u)iai_stopped.frame=fmaxf(iai_stopped.frame,out->frame);
        iai_tail=iai_stopped.frame<110.f;
        out->frame=iai_stopped.frame;
        out->visible=iai_tail && iai_stopped.detached ? 2u : 0u;
    }
    if(iai_water_tail.binding){
        uint64_t present=g_present_count;
        if(present>iai_water_tail.present)
            iai_water_tail.frame+=(float)(present-iai_water_tail.present)*fmaxf(0.f,iai_simulation_step());
        iai_water_tail.present=present;
        if(iai_water_tail.frame>=iai_water_tail.end)iai_water_tail.binding=0;
        else{
            out->water_binding=iai_water_tail.binding;
            out->water_frame=iai_water_tail.frame;
            out->water_stop=iai_water_tail.stopped;
            memcpy(out->water_anchor,iai_water_tail.anchor,sizeof out->water_anchor);
        }
    }
    bool tempered_tail=false;
    bool mesh_tail=false;
    bool native_pose=owner && iai_owner()==owner && kernel_mapped(owner+0x4b4,2) &&
        kernel_mapped(owner+0x2506,2);
    bool native_mesh_end=native_pose &&
        (LD16(owner+0x4b4)!=iai_mesh_motion || (LD16(owner+0x2506)==64 && iai_mesh_state!=64));
    bool native_scroll_end=native_pose && kernel_mapped(owner+0x250a,2) &&
        (LD16(owner+0x2506)!=16 || LD16(owner+0x250a)!=IAI_SCROLL_NATIVE_ACTION);
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
        IaiSpiritSnapshot *effect=out->spirit+i;
        out->sacred_stop[i]=-1.f;
        bool spirit=iai_is_spirit_mesh(effect->epv);
        bool sacred=iai_is_sacred_mesh(effect->epv);
        bool scroll=effect->epv==IAI_SCROLL_LIGHT_EPV;
        unsigned aiki_life=iai_aiki_lifetime(effect->epv);
        if(spirit || sacred || scroll || aiki_life){
            IaiMeshTail *tail=iai_mesh_tails+i;
            if(tail->serial!=effect->serial)continue;
            if(spirit && native_mesh_end)iai_stop_spirit_mesh(effect,tail);
            if(scroll && !effect->detached && native_scroll_end && tail->stop<0.f){
                tail->stop=effect->age;
                LOG("[scroll light] stopped age %.2f\n",tail->stop);
            }
            if(scroll && tail->stop>=0.f){
                if(tail->stop<IAI_SCROLL_LIGHT_START){
                    effect->epv=0;
                    continue;
                }
                effect->detached=(unsigned)tail->stop+1;
            }
            if(!effect->detached)continue;
            float life=scroll?(tail->stop<=IAI_SCROLL_LIGHT_CLOUD?IAI_SCROLL_LIGHT_SIGN_END:IAI_SCROLL_LIGHT_END):
                (float)(aiki_life?aiki_life:iai_mesh_lifetime(effect->epv));
            float before=tail->age;
            uint64_t present=g_present_count;
            if(present>tail->present)
                tail->age+=(float)(present-tail->present)*fmaxf(0.f,iai_simulation_step());
            tail->present=present;
            if(tail->age>=life){
                if(before<life)LOG("[%s] EPV %u finished age %.2f\n",
                    scroll?"scroll light":aiki_life?"aiki":sacred?"sacred":"spirit",effect->epv,tail->age);
                effect->epv=0;
            }else{
                effect->age=tail->age;
                if(sacred)out->sacred_stop[i]=tail->stop;
                mesh_tail=true;
            }
            continue;
        }
        typeof(iai_tempered_tails[0]) *tail=iai_tempered_tails+i;
        if(effect->epv!=IAI_TEMPERED_SILK_EPV || !effect->detached || !tail->serial)continue;
        uint64_t present=g_present_count;
        if(present>tail->present)
            tail->age+=(float)(present-tail->present)*fmaxf(0.f,iai_simulation_step());
        tail->present=present;
        tail->age=fmaxf(tail->age,effect->age);
        if(tail->age-tail->stopped>=iai_tempered_silk_fade_frames())effect->epv=0;
        else{
            effect->age=tail->age;
            out->tempered_stop[i]=tail->stopped;
            tempered_tail=true;
        }
    }
    atomic_flag_clear_explicit(&iai_lock,memory_order_release);
    if(!out->owner || iai_owner()!=out->owner ||
       !kernel_mapped(out->owner+player_area,1) || LD8(out->owner+player_area)!=out->area)return false;
    bool visible=elapsed<250000000;
    /* Hit reactions temporarily leave the weapon's usual update hook.
       Effects that already stopped emitting can finish from their last pose. */
    if(out->harvest_cast.serial && out->harvest_cast.stop>=0.f){
        float age=out->harvest_cast.age+(float)elapsed*(60.f/1000000000.f);
        float finish=out->harvest_cast.stop<=IAI_HARVEST_FIELD_BIRTH?IAI_HARVEST_HAND_END:IAI_HARVEST_CAST_FRAMES;
        if(age>=finish){
            out->harvest_cast.serial=0;
        }else out->harvest_cast.age=age;
    }
    if(!visible){
        bool harvest_tail=out->harvest_cast.serial && out->harvest_cast.stop>=0.f;
        bool sacred_tail=light->serial && light->stop>=0.f;
        bool water_tail=out->water_binding && out->water_stop>=0.f;
        if(!harvest_tail && !sacred_tail && !iai_tail && !water_tail && !tempered_tail &&
           !mesh_tail && !ribbon_tail && !shared_tail && !retain_blades)return false;
        IaiSnapshot tail={.area=out->area,.owner=out->owner,.generation=out->generation};
        if(retain_blades)tail.clock=fmaxf(0.f,iai_simulation_step());
        if(shared_tail)memcpy(tail.shared_charge_tails,out->shared_charge_tails,sizeof tail.shared_charge_tails);
        if(ribbon_tail){
            memcpy(tail.weapon_ribbons,out->weapon_ribbons,sizeof tail.weapon_ribbons);
            memcpy(tail.sacred_blade_birth,out->sacred_blade_birth,sizeof tail.sacred_blade_birth);
        }
        if(iai_tail){
            tail.visible=out->visible;
            tail.frame=out->frame;
            tail.clock=out->clock;
            memcpy(tail.slash,out->slash,sizeof tail.slash);
        }
        if(harvest_tail){
            tail.harvest_cast=out->harvest_cast;
            for(unsigned i=0;i<3;++i)tail.field_center[i]=out->field_center[i];
        }
        if(sacred_tail)tail.sacred_sheathe_light=*light;
        if(water_tail){
            tail.water_binding=out->water_binding;
            tail.water_frame=out->water_frame;
            tail.water_stop=out->water_stop;
            memcpy(tail.water_anchor,out->water_anchor,sizeof tail.water_anchor);
        }
        if(tempered_tail || mesh_tail){
            for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
                unsigned epv=out->spirit[i].epv;
                if(!out->spirit[i].detached ||
                   (epv!=IAI_TEMPERED_SILK_EPV && epv!=IAI_SCROLL_LIGHT_EPV &&
                    !iai_is_sacred_mesh(epv) && !iai_is_spirit_mesh(epv) && !iai_aiki_lifetime(epv)))continue;
                tail.spirit[i]=out->spirit[i];
                if(epv==IAI_SCROLL_LIGHT_EPV)tail.scroll_tails[i]=out->scroll_tails[i];
                tail.tempered_stop[i]=out->tempered_stop[i];
                tail.sacred_stop[i]=out->sacred_stop[i];
            }
        }
        *out=tail;
    }
    return true;
}
bool iai_spirit_available(void);
bool iai_sacred_available(void);
bool iai_water_cut_available(void);
bool iai_tempered_silk_available(void);
bool iai_sheathe_available(void);
bool iai_foresight_available(void);
bool iai_sacred_charge_available(void);
bool iai_harvest_cast_available(void);
bool iai_harvest_field_available(void);
bool iai_harvest_perimeter_available(void);
bool iai_sacred_sheathe_available(void);
bool iai_sacred_release_available(void);
bool iai_sacred_close_blade_available(void);
bool iai_weapon_ribbon_available(void);
bool iai_cut_flash_available(void);
static unsigned iai_submit_sample(uint32_t ptr,unsigned version) {
    size_t guest_size=version==5?offsetof(IaiSnapshot,sheathe):
        version==6?offsetof(IaiSnapshot,counters):
        version==7?offsetof(IaiSnapshot,counters)+sizeof(IaiCounterSnapshot):
        version==8?offsetof(IaiSnapshot,sacred_charge):
        version==9?offsetof(IaiSnapshot,harvest_cast):
        version==10?offsetof(IaiSnapshot,harvest_cast)+offsetof(IaiHarvestCastSnapshot,cog_count):
        version==11?offsetof(IaiSnapshot,harvest_perimeter):
        version==12?offsetof(IaiSnapshot,sacred_sheathe_light):
        version==13?offsetof(IaiSnapshot,field_warning):
        version==14?offsetof(IaiSnapshot,weapon_ribbons):
        version==15?offsetof(IaiSnapshot,cut_flashes):
        version==16?offsetof(IaiSnapshot,scroll_tails):offsetof(IaiSnapshot,owner);
    const char *flag=getenv("MHGU_IAI_SCENE");
    if(!flag || strcmp(flag,"1") || !kernel_mapped(ptr,guest_size))return 0;
    IaiSnapshot sample={0};
    /* Guest and host share the private packet layout. Host-only values use the
       same local-player and simulation-step sources as runtime/hle/camtrace.c. */
    memcpy(&sample,G2H(ptr),guest_size);
    if(version<18)sample.field_warning=0;
    sample.owner=iai_owner();
    sample.clock=iai_simulation_step();
    while(atomic_flag_test_and_set_explicit(&iai_lock,memory_order_acquire)) {}
    bool same_player=sample.owner==iai_state.owner && sample.area==iai_state.area;
    for(unsigned i=0;i<IAI_WEAPON_RIBBON_SLOTS;++i){
        const IaiWeaponRibbonSnapshot *event=sample.weapon_ribbons+i;
        if(!event->serial || event->epv!=IAI_SACRED_CLOSE_FLASH)continue;
        if(same_player && iai_state.weapon_ribbons[i].serial==event->serial){
            memcpy(sample.sacred_blade_birth[i],iai_state.sacred_blade_birth[i],sizeof sample.sacred_blade_birth[i]);
        }else for(unsigned k=0;k<3;++k)
            sample.sacred_blade_birth[i][k]=event->blade[12+k]+20.f*event->blade[8+k];
    }
    if(!same_player)memset(iai_charge_tails,0,sizeof iai_charge_tails);
    else if(!sample.shared_charge.visible || sample.shared_charge.serial!=iai_state.shared_charge.serial)
        iai_stop_shared_charge();
    if(sample.shared_charge.visible && sample.owner){
        for(unsigned i=0;i<IAI_SHARED_CHARGE_TAILS;++i)
            if(iai_charge_tails[i].snapshot.serial==sample.shared_charge.serial)sample.shared_charge.visible=0;
        iai_charge_motion=LD16(sample.owner+0x4b4);
        iai_charge_state=LD16(sample.owner+0x2506);
    }
    if(!same_player || sample.generation!=iai_state.generation || (sample.visible&1u))iai_stopped.active=false;
    else if(iai_state.visible&1u){
        /* Knockdown can suspend weapon snapshots until recovery. Keep the
           stopped scene on the host clock instead of replaying it on return. */
        iai_stopped.active=true;
        iai_stopped.detached=sample.visible==2u;
        iai_stopped.present=g_present_count;
        iai_stopped.frame=iai_stopped.detached?sample.frame:iai_state.frame;
    }
    if(!same_player || sample.water_binding)iai_water_tail.binding=0;
    else if(iai_state.water_binding){
        /* 4020 unparents at birth. Finish its existing particles when MOT126 ends. */
        iai_water_tail.stopped=iai_water_tail.frame=iai_state.water_frame;
        iai_water_tail.end=iai_water_end_age(iai_water_tail.stopped);
        iai_water_tail.binding=iai_water_tail.end>iai_water_tail.stopped?iai_state.water_binding:0;
        iai_water_tail.present=g_present_count;
        memcpy(iai_water_tail.anchor,iai_state.water_anchor,sizeof iai_water_tail.anchor);
    }
    if(sample.owner && kernel_mapped(sample.owner+0x4b4,2) && kernel_mapped(sample.owner+0x2506,2)){
        iai_mesh_motion=LD16(sample.owner+0x4b4);
        iai_mesh_state=LD16(sample.owner+0x2506);
        if(sample.sakura_binding || sample.helm_binding){
            iai_blade_motion=iai_mesh_motion;
            iai_blade_state=iai_mesh_state;
        }
        IaiSacredSheatheSnapshot *light=&sample.sacred_sheathe_light;
        const IaiSacredSheatheSnapshot *last=&iai_state.sacred_sheathe_light;
        if(light->serial){
            if(same_player && light->serial==last->serial){
                if(last->stop>=0.f){
                    light->stop=last->stop;
                    light->age=fmaxf(light->age,last->age);
                    memcpy(light->cog,last->cog,sizeof light->cog);
                }else if(light->stop>=0.f)iai_stop_sacred_sheathe(light,light->stop);
            }else{
                iai_sacred_sheathe_motion=iai_mesh_motion;
                iai_sacred_sheathe_state=iai_mesh_state;
            }
            iai_sacred_sheathe_present=g_present_count;
        }
    }
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
        IaiSpiritSnapshot *effect=sample.spirit+i;
        IaiMeshTail *mesh=iai_mesh_tails+i;
        bool sacred=iai_is_sacred_mesh(effect->epv) && effect->detached;
        bool spirit=iai_is_spirit_mesh(effect->epv);
        bool scroll=effect->epv==IAI_SCROLL_LIGHT_EPV;
        bool aiki=iai_aiki_lifetime(effect->epv)!=0;
        if(!same_player || (!sacred && !spirit && !scroll && !aiki))mesh->serial=0;
        if(sacred || spirit || scroll || aiki){
            if(mesh->serial!=effect->serial){
                *mesh=(IaiMeshTail){.serial=effect->serial,.age=effect->age,.stop=-1.f};
                if(sacred){
                    LOG("[sacred] EPV %u detached age %.2f origin %.2f %.2f %.2f\n",
                        effect->epv,effect->age,effect->position[0],effect->position[1],effect->position[2]);
                }
            }
            mesh->present=g_present_count;
            mesh->age=fmaxf(mesh->age,effect->age);
            if(scroll){
                if(mesh->stop>=0.f){
                    const IaiSpiritSnapshot *last=iai_state.spirit+i;
                    memcpy(effect->position,last->position,sizeof effect->position);
                    sample.scroll_tails[i]=iai_state.scroll_tails[i];
                    effect->detached=(unsigned)mesh->stop+1;
                }else if(effect->detached){
                    mesh->stop=(float)effect->detached-1.f;
                    LOG("[scroll light] stopped age %.2f\n",mesh->stop);
                }
            }else if(spirit && mesh->stop>=0.f){
                /* Keep a host-observed interruption even if a later packet
                   still reports the old motion. */
                const IaiSpiritSnapshot *last=iai_state.spirit+i;
                memcpy(effect->position,last->position,sizeof effect->position);
                effect->sin_yaw=last->sin_yaw;
                effect->cos_yaw=last->cos_yaw;
                effect->detached=IAI_MESH_EMISSION_STOPPED;
            }else if(effect->detached==IAI_MESH_EMISSION_STOPPED){
                if(spirit)iai_stop_spirit_mesh(effect,mesh);
                else if(mesh->stop<0.f){
                    mesh->stop=effect->age;
                    LOG("[sacred] EPV %u emission stopped age %.2f\n",effect->epv,mesh->stop);
                }
            }
        }
        typeof(iai_tempered_tails[0]) *tail=iai_tempered_tails+i;
        if(!same_player || effect->epv!=IAI_TEMPERED_SILK_EPV || !effect->detached)
            tail->serial=0;
        if(effect->epv==IAI_TEMPERED_SILK_EPV && effect->detached && tail->serial!=effect->serial){
            tail->serial=effect->serial;
            tail->present=g_present_count;
            tail->stopped=tail->age=effect->age;
        }
    }
    iai_state=sample;
    iai_last_ns=plat_now_ns();
    iai_ribbon_last_ns=iai_last_ns;
    atomic_flag_clear_explicit(&iai_lock,memory_order_release);
    const char *extended=getenv("MHGU_IAI_EXTENDED");
    unsigned features=1;
    if(version>=16 && iai_cut_flash_available() && !getenv("MHGU_IAI_NATIVE_CUT_FLASHES"))
        features|=IAI_CUT_FLASH;
    if(extended && !strcmp(extended,"1")){
        features|=IAI_EXTENDED;
        if(iai_spirit_available())features|=IAI_SPIRIT;
        if(iai_sacred_available())features|=IAI_SACRED;
        if(iai_water_cut_available())features|=IAI_WATER_CUT;
        if(iai_tempered_silk_available())features|=IAI_TEMPERED_SILK;
        if(version>=6 && iai_sheathe_available())features|=IAI_SHEATHE;
        if(version>=7 && iai_foresight_available())features|=IAI_FORESIGHT;
        if(version>=9 && iai_sacred_charge_available())features|=IAI_SACRED_CHARGE;
        if(version>=10 && iai_harvest_cast_available())features|=IAI_HARVEST_CAST;
        if(version>=11 && iai_harvest_field_available())features|=IAI_HARVEST_FIELD;
        if(version>=12 && iai_harvest_perimeter_available())features|=IAI_HARVEST_PERIMETER;
        if(version>=13 && iai_sacred_sheathe_available())features|=IAI_SACRED_SHEATHE_LIGHT;
        if(version>=15 && iai_weapon_ribbon_available() && !getenv("MHGU_IAI_NATIVE_WEAPON_RIBBON"))
            features|=IAI_WEAPON_RIBBON;
        if(version>=17)features|=IAI_SCROLL_LIGHT|IAI_AIKI_LIGHT;
        if(version>=18 && iai_harvest_field_available())features|=IAI_HARVEST_TOUCH;
        if(version>=18 && iai_sacred_release_available())features|=IAI_SACRED_RELEASE_LIGHT;
        if(version>=18 && iai_sacred_close_blade_available())features|=IAI_SACRED_CLOSE_BLADE;
    }
    return features;
}
/* HLE_FUNC builds its registration names from __LINE__ in forge.c. */
#line 2000 "iai_bridge.inc"
HLE_FUNC("forge_iai_ribbon_sample_v1", f_iai_ribbon_sample_v1) {
    uint32_t ptr=ARG(0),owner=iai_owner();
    if(owner && kernel_mapped(owner+0x1054,1) && kernel_mapped(ptr,sizeof iai_state.weapon_ribbons)){
        while(atomic_flag_test_and_set_explicit(&iai_lock,memory_order_acquire)) {}
        if(iai_state.owner==owner && iai_state.area==LD8(owner+0x1054)){
            memcpy(iai_state.weapon_ribbons,G2H(ptr),sizeof iai_state.weapon_ribbons);
            iai_ribbon_last_ns=plat_now_ns();
        }
        atomic_flag_clear_explicit(&iai_lock,memory_order_release);
    }
    RET(0);
}
HLE_FUNC("forge_iai_scene_sample_v5", f_iai_scene_sample) {
    RET(iai_submit_sample(ARG(0),5));
}
HLE_FUNC("forge_iai_scene_sample_v6", f_iai_scene_sample_v6) {
    RET(iai_submit_sample(ARG(0),6));
}
HLE_FUNC("forge_iai_scene_sample_v7", f_iai_scene_sample_v7) {
    RET(iai_submit_sample(ARG(0),7));
}
HLE_FUNC("forge_iai_scene_sample_v8", f_iai_scene_sample_v8) {
    RET(iai_submit_sample(ARG(0),8));
}
HLE_FUNC("forge_iai_scene_sample_v9", f_iai_scene_sample_v9) {
    RET(iai_submit_sample(ARG(0),9));
}
HLE_FUNC("forge_iai_scene_sample_v10", f_iai_scene_sample_v10) {
    RET(iai_submit_sample(ARG(0),10));
}
HLE_FUNC("forge_iai_scene_sample_v11", f_iai_scene_sample_v11) {
    RET(iai_submit_sample(ARG(0),11));
}
HLE_FUNC("forge_iai_scene_sample_v12", f_iai_scene_sample_v12) {
    RET(iai_submit_sample(ARG(0),12));
}
HLE_FUNC("forge_iai_scene_sample_v13", f_iai_scene_sample_v13) {
    RET(iai_submit_sample(ARG(0),13));
}
HLE_FUNC("forge_iai_scene_sample_v14", f_iai_scene_sample_v14) {
    RET(iai_submit_sample(ARG(0),14));
}
HLE_FUNC("forge_iai_scene_sample_v15", f_iai_scene_sample_v15) {
    RET(iai_submit_sample(ARG(0),15));
}
HLE_FUNC("forge_iai_scene_sample_v16", f_iai_scene_sample_v16) {
    RET(iai_submit_sample(ARG(0),16));
}
HLE_FUNC("forge_iai_scene_sample_v17", f_iai_scene_sample_v17) {
    RET(iai_submit_sample(ARG(0),17));
}
HLE_FUNC("forge_iai_scene_sample_v18", f_iai_scene_sample_v18) {
    RET(iai_submit_sample(ARG(0),18));
}
