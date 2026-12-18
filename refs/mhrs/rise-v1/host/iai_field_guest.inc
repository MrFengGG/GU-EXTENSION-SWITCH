#define IAI_PERIMETER_GUEST
#include "harvest_perimeter_keys.h"
#undef IAI_PERIMETER_GUEST

static void iai_field_band(void *a,IaiFieldBand *band,float inner,float outer,float elevation)
{
    band->inner=inner; band->outer=outer;
    for(unsigned i=0;i<IAI_FIELD_SECTORS;++i){
        unsigned valid=0;
        for(unsigned j=0;j<IAI_FIELD_ROWS;++j){
            float radius=inner+(outer-inner)*(j/(float)(IAI_FIELD_ROWS-1));
            float ground,neighbor;
            if(!harvest_radial_height(a,i,radius,&ground))continue;
            unsigned next=(i+1)%IAI_FIELD_SECTORS;
            if(!harvest_radial_height(a,next,radius,&neighbor) ||
               harvest_abs(neighbor-ground)>12.f+radius*.055f)continue;
            band->height[i][j]=ground+elevation;
            valid|=1u<<j;
        }
        band->valid[i]=valid;
    }
}

static void iai_harvest_perimeter_sample(void *a,IaiSnapshot *sample,float age)
{
    const unsigned life=harvest_perimeter_appear+harvest_perimeter_hold+harvest_perimeter_fade;
    age-=harvest_perimeter_birth;
    if(!(iai_host_enabled&IAI_HARVEST_PERIMETER) || age<=0.f || age>=life)return;
    _Static_assert(harvest_perimeter_appear+harvest_perimeter_hold+harvest_perimeter_fade+1
                   <=IAI_HARVEST_PERIMETER_POINTS,"Ribbon timeline exceeds packet");
    IaiHarvestPerimeterSnapshot *r=&sample->harvest_perimeter;
    const float radius=harvest_perimeter_geometry[0],elev=harvest_perimeter_geometry[1];
    const float turn=harvest_perimeter_geometry[2];
    unsigned whole=(unsigned)age;
    r->count=whole+1+(age>whole+.005f);
    r->age=age;
    for(unsigned i=0;i<r->count;++i){
        float time=i+1==r->count?age:(float)i;
        unsigned yaw=(unsigned)(time*turn+.5f)&65535u;
        unsigned sector=yaw/512;
        float ground,next;
        float *pos=r->points[i];
        pos[0]=sample->field_center[0]+radius*world_sin(yaw);
        pos[1]=sample->field_center[1]+elev;
        pos[2]=sample->field_center[2]+radius*world_sin(yaw+16384u);
        if(!harvest_radial_height(a,sector,radius,&ground) ||
           !harvest_radial_height(a,(sector+1)%IAI_FIELD_SECTORS,radius,&next) ||
           harvest_abs(next-ground)>12.f+radius*.055f)continue;
        pos[1]=ground+(next-ground)*((yaw%512)/512.f)+elev;
        r->valid[i/32]|=1u<<(i%32);
    }
}

static void iai_field_sample(void *a,IaiSnapshot *sample)
{
    for(unsigned i=0;i<3;++i)sample->field[i].passes=0;
    sample->field_warning=0;
    sample->harvest_perimeter.count=0;
    sample->harvest_perimeter.valid[0]=sample->harvest_perimeter.valid[1]=0;
    if(!(iai_host_enabled&IAI_EXTENDED) || world_harvest.actor!=a ||
       world_harvest.area!=byte(a,AREA) || world_harvest.frames<=0)return;
    sample->field_serial=world_harvest.cast_serial;
    for(unsigned i=0;i<3;++i)sample->field_center[i]=world_harvest.center[i];
    float age=5400.f-world_harvest.frames,t=age-102.f;
    iai_harvest_perimeter_sample(a,sample,age);
    IaiFieldBand *inner=sample->field,*outer=inner+1,*cast=outer+1;
    if(t>=0 && t<120){
        float scale=1.f;
        if(t>60)for(unsigned n=(unsigned)(t-60);n;n--)scale*=.96f;
        inner->passes=1; inner->alpha[0]=(t<60?t:120-t)/60.f; inner->shift[0]=0;
        iai_field_band(a,inner,1644.14f*scale,2353.56f*scale,100.f);
    }
    t=age-126.f;
    if(t>=0 && t<130){
        cast->passes=1; cast->alpha[0]=t<10?t/10.f:t<70?1.f:(130-t)/60.f; cast->shift[0]=0;
        iai_field_band(a,cast,1260.51f,1804.40f,133.33f);
    }
    t=age-140.f;
    if(t>=0){
        enum { FADE_FIRST=31, FADE_LAST=50 };
        float touch_age=harvest_touch.actor==a && harvest_touch.serial==sample->field_serial &&
                        harvest_touch.emitted ? age-harvest_touch.begin : -1.f;
        /* The red line outlives both SpacingShell010 collision objects. */
        if(touch_age>=FADE_LAST)return;
        float tail_alpha=1.f;
        if(touch_age>=FADE_FIRST){
            float phase=(touch_age-FADE_FIRST)/(FADE_LAST-FADE_FIRST);
            tail_alpha=1.f-phase*phase*(3.f-2.f*phase);
        }
        /* SpacingShell switches to red at Range - WarningRange (20 - 5.5 m). */
        float dx=real(a,0x40)-sample->field_center[0],dz=real(a,0x48)-sample->field_center[2];
        sample->field_warning=touch_age>=0.f ||
            dx*dx+dz*dz>IAI_HARVEST_WARNING_RADIUS*IAI_HARVEST_WARNING_RADIUS;
        unsigned cycle=(unsigned)(t/50.f);
        for(unsigned i=0;i<=cycle && i<3;i++){
            float elapsed=t-(cycle-i)*50.f;
            if(elapsed>=122.f)continue;
            unsigned j=outer->passes++;
            outer->alpha[j]=tail_alpha*(elapsed<12?elapsed/12.f:elapsed<22?1.f:(122.f-elapsed)/100.f);
            outer->shift[j]=elapsed*(.2f/360.f);
        }
        iai_field_band(a,outer,1980.f,2017.68f,60.f);
    }
}

static void iai_harvest_cast_sample(void *a,IaiHarvestCastSnapshot *out)
{
    static IaiHarvestCastSnapshot cast;
    static void *owner;
    static unsigned area;
    if(!(iai_host_enabled&IAI_HARVEST_CAST) || world_harvest.actor!=a ||
       world_harvest.area!=byte(a,AREA) || world_harvest.frames<=0){
        owner=0;
        out->serial=0;
        return;
    }
    float age=5400.f-world_harvest.frames;
    if(age>=IAI_HARVEST_CAST_FRAMES){
        out->serial=0;
        return;
    }
    if(owner!=a || area!=world_harvest.area || cast.serial!=world_harvest.cast_serial){
        unsigned yaw=u16(a,HEADING);
        cast=(IaiHarvestCastSnapshot){.serial=world_harvest.cast_serial,.stop=-1.f,
                                      .sin_yaw=world_sin(yaw),.cos_yaw=world_sin(yaw+16384u)};
        owner=a;
        area=world_harvest.area;
    }
    unsigned casting=world.actor==(uptr)a && world.move==W_SILK && world.source==W_HARVEST &&
                     u16(a,MOTION)==0x500+world.slot;
    if(!casting && cast.stop<0.f){
        cast.stop=age;
        log_event("iai_harvest_cast_stop",(uptr)a,cast.serial,(u32)age,u16(a,MOTION));
    }
    const float *wrist=casting?world_bone(a,8):0;
    unsigned frame=(unsigned)(age+.005f);
    if(wrist && frame<IAI_HARVEST_WRIST_FRAMES && cast.wrist_count<=frame){
        for(unsigned f=cast.wrist_count;f<=frame;++f){
            float span=(float)(frame+1-cast.wrist_count);
            float phase=(f+1-cast.wrist_count)/span;
            for(unsigned i=0;i<3;++i){
                float from=cast.wrist_count?cast.wrist[cast.wrist_count-1][i]:wrist[12+i];
                cast.wrist[f][i]=from+(wrist[12+i]-from)*phase;
            }
        }
        cast.wrist_count=frame+1;
    }
    if(casting && frame>=IAI_HARVEST_FIELD_BIRTH &&
       frame<IAI_HARVEST_FIELD_BIRTH+IAI_HARVEST_FIELD_FRAMES){
        const float *cog=world_bone(a,0);
        unsigned slot=frame-IAI_HARVEST_FIELD_BIRTH;
        if(cog && cast.cog_count<=slot){
            for(unsigned f=cast.cog_count;f<=slot;++f){
                float fraction=(f+1-cast.cog_count)/(float)(slot+1-cast.cog_count);
                for(unsigned i=0;i<3;++i){
                    float from=cast.cog_count?cast.cog[cast.cog_count-1][i]:cog[12+i];
                    cast.cog[f][i]=from+(cog[12+i]-from)*fraction;
                }
            }
            cast.cog_count=slot+1;
        }
    }
    cast.age=age;
    *out=cast;
}
