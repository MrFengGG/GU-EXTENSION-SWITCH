#include "world_harvest_camera.inc"
enum { HARVEST_ROWS=8 };
typedef struct {
    SilkPoint points[HARVEST_SECTORS][HARVEST_ROWS+1];
    unsigned passes,alpha[3],u_offset[3];
} HarvestBand;
static HarvestBand harvest_bands[3];
static SilkPoint world_silk_points[2];
static unsigned world_silk_draw_mask;
static void harvest_band_points(void *a,const HarvestCamera *cam,HarvestBand *band,
                                float inner,float outer,float elevation)
{
    for(unsigned i=0;i<HARVEST_SECTORS;++i){
        HarvestSpoke *s=harvest_spokes+i;
        _Alignas(16) float world_points[HARVEST_ROWS+1][4];
        for(unsigned j=0;j<=HARVEST_ROWS;++j){
            float radius=inner+(outer-inner)*(j/(float)HARVEST_ROWS),floor;
            SilkPoint *p=&band->points[i][j];
            *p=(SilkPoint){-10000,-10000};
            if(!harvest_radial_height(a,i,radius,&floor))continue;
            float neighbor;
            if(harvest_radial_height(a,(i+1)&127,radius,&neighbor)&&harvest_abs(neighbor-floor)>12+radius*.055f)continue;
            float *pos=world_points[j];
            pos[0]=world_harvest.center[0]+s->dx*radius;pos[1]=floor+elevation;
            pos[2]=world_harvest.center[2]+s->dz*radius;pos[3]=0;
            *p=harvest_project(cam,pos);
            if(p->x<-.15f||p->x>1.15f||p->y<-.15f||p->y>1.15f)*p=(SilkPoint){-10000,-10000};
        }
        /* Sample sight at the two margins and middle of wide ribbons.
         * The narrow outer band occupies less than 38 GU in total. */
        unsigned stride=outer-inner>100?4:8;
        for(unsigned j=0;j<=8;j+=stride){
            if(band->points[i][j].x<-9999)continue;
            if(harvest_blocked(a,cam->eye,world_points[j]))
                band->points[i][j]=(SilkPoint){-10000,-10000};
        }
        for(unsigned j=0;j<8;j+=stride)
            if(band->points[i][j].x<-9999||band->points[i][j+stride].x<-9999)
                for(unsigned n=j+1;n<j+stride;++n)band->points[i][n]=(SilkPoint){-10000,-10000};
    }
}
static float harvest_shrink(float frames)
{
    if(frames<=0)return 1;
    unsigned n=(unsigned)frames;float factor=.96f,v=1-.04f*(frames-n);
    while(n){if(n&1)v*=factor;factor*=factor;n>>=1;}
    return v;
}
static void harvest_view(void *a,const HarvestCamera *cam)
{
    float age=5400-world_harvest.frames;
    HarvestBand *in=harvest_bands,*out=harvest_bands+1;
    float t=age-102;
    /* EPV3000/3001, original ring radial UV and source emitter clocks. */
    if(t>=0&&t<120){
        float scale=harvest_shrink(t-60);
        in->passes=1;in->alpha[0]=(unsigned)(255*(t<60?t/60:(120-t)/60));in->u_offset[0]=0;
        harvest_band_points(a,cam,in,1644.14f*scale,2353.56f*scale,100);
    }
    t=age-126;
    if(t>=0&&t<130){
        HarvestBand *cast=harvest_bands+2;
        float alpha=t<10?t/10:t<70?1:(130-t)/60;
        cast->passes=1;cast->alpha[0]=(unsigned)(255*alpha);cast->u_offset[0]=0;
        harvest_band_points(a,cam,cast,1533.333f*.82207f,1533.333f*1.17678f,133.333f);
    }
    t=age-140;
    if(t>=0){
        unsigned cycle=(unsigned)(t/50);
        for(unsigned i=0;i<=cycle&&i<3;i++){
            float elapsed=t-(cycle-i)*50;
            if(elapsed>=122)continue;
            float alpha=elapsed<12?elapsed/12:elapsed<22?1:(122-elapsed)/100;
            unsigned n=out->passes++;
            out->alpha[n]=(unsigned)(255*alpha);
            out->u_offset[n]=(unsigned)(elapsed*(.2f/360.f)*128+.5f)&127;
        }
        harvest_band_points(a,cam,out,1980,2017.68f,60);
    }
}
static void world_silk_project(void *a)
{
    world_silk_draw_mask=0;
    for(unsigned layer=0;layer<3;++layer)harvest_bands[layer].passes=0;
    if(!a)return;
    unsigned ring=world_harvest.actor==a&&world_harvest.frames>0&&world_harvest.area==byte(a,AREA);
    unsigned cast=world.move==W_SILK&&(world.source==W_SAKURA_DRAW||world.source==W_KICK_DRAW);
    if(!ring&&!cast)return;
    _Alignas(16) HarvestCamera cam;
    if(!harvest_camera(&cam))return;
    if(ring)harvest_view(a,&cam);
    if(!cast)return;
    unsigned sakura=world.source==W_SAKURA_DRAW;
    float trigger=sakura?14:10,frame=real(a,FRAME);
    if(frame<trigger)return;
    for(unsigned i=0;i<2;++i){
        float ratio=i?(frame-trigger)/(sakura?12.f:10.f):0;
        if(ratio>1)ratio=1;
        float forward=sakura?50+450*ratio:100+300*ratio;
        float pos[3]={real(a,0x40)+world_sin(world.heading)*forward,
            real(a,0x44)+(sakura?80+20*ratio:100+300*ratio),
            real(a,0x48)+world_sin(world.heading+16384)*forward};
        world_silk_points[i]=harvest_project(&cam,pos);
    }
    world_silk_draw_mask=2;
}
unsigned ml_silk_geometry(SilkPoint *out)
{
    if(world_silk_draw_mask){out[0]=world_silk_points[0];out[1]=world_silk_points[1];}
    return world_silk_draw_mask;
}
const HarvestBand *ml_harvest_geometry(unsigned layer)
{
    if(layer>2||!harvest_bands[layer].passes)return 0;
    return harvest_bands+layer;
}

