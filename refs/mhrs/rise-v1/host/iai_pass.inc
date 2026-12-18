/* Included in the Recomp Vulkan executor. All Vulkan objects below belong to its device. */
#include "../../camera_jitter.h"
#include "../../iai_snapshot.h"
#include "../../harvest_perimeter_keys.h"
#include "shaders.h"
#include <stdatomic.h>

typedef struct { uint32_t magic, vertices, indices, width, height, stride; } IaiAssetHeader;
typedef struct { IaiAssetHeader asset; VkDeviceSize vertex,face,tex; } IaiMesh;
static IaiAssetHeader iai_asset;
static IaiMesh water_mesh,spirit_mesh,sacred_mesh,water_cut_mesh;
static IaiMesh spirit_halo_mesh;
static bool spirit_halo_ready;
static bool water_width_vectors;
static IaiMesh harvest_precast_mesh,harvest_wrist_mesh,harvest_field_wave,harvest_field_swirl;
static VkBuffer iai_buffer;
static VmaAllocation iai_allocation;
static VkPipelineLayout iai_layout;
static VkDescriptorSetLayout iai_set_layout;
static VkFramebuffer iai_scene_fb;
static TexBackend *iai_scene_color;
static TexBackend iai_scene_copy;
static VkPipelineLayout iai_refraction_layout;
static VkDescriptorSetLayout iai_refraction_set_layout;
static VkShaderModule iai_refraction_fs;
static VkDeviceSize iai_face_offset, iai_tex_offset;
static size_t iai_field_offset;
static size_t tempered_tex_offset;
static uint32_t tempered_size[2];
static size_t sheathe_tex_offset;
static uint32_t sheathe_size[2];
static size_t foresight_tex_offset;
static uint32_t foresight_size[2];
static size_t scroll_light_tex_offset;
static uint32_t scroll_light_size[2];
static bool scroll_light_ready;
static size_t sacred_release_tex_offset;
static uint32_t sacred_release_size[2];
static atomic_bool sacred_release_ready;
static size_t sacred_close_tex_offset;
static uint32_t sacred_close_size[2];
static atomic_bool sacred_close_blade_ready;
static size_t aiki_success_tex_offset;
static uint32_t aiki_success_size[2];
static bool aiki_success_ready;
static size_t sacred_charge_tex_offset;
static uint32_t sacred_charge_size[2];
static size_t harvest_cast_tex_offset;
static uint32_t harvest_cast_size[2];
static size_t harvest_perimeter_tex_offset;
static uint32_t harvest_perimeter_size[2];
static size_t harvest_touch_tex_offset;
static uint32_t harvest_touch_size[2];
static bool harvest_touch_ready;
static atomic_bool harvest_perimeter_ready,sacred_sheathe_ready;
static atomic_bool weapon_ribbon_ready;
static size_t weapon_ribbon_offset;
static uint32_t weapon_ribbon_size[2];
static atomic_bool cut_flash_ready;
static size_t cut_flash_offset;
static uint32_t cut_flash_size[2];
static size_t sacred_sheathe_tex_offset;
static uint32_t sacred_sheathe_size[2];
static float sacred_sheathe_specular_power;
static size_t tempered_silk_tex_offset;
static struct {
    struct { uint32_t magic,width,height,delay,appear,hold,fade; float key[24]; } asset;
    float position[128][3];
} tempered_silk;
static VkShaderModule iai_vs, iai_fs;
static struct { VkRenderPass pass; VkPipeline pipeline; unsigned mode; } iai_pipelines[16];
static unsigned iai_pipeline_count;
static bool iai_tried;
typedef struct {
    uint32_t group,delay,life,kind,entry;
    float *keys;
    float emissive,depth_fade[4],inherit,release;
} IaiLayer;
enum { IAI_TIMELINE=0x33544149, WATER_TIMELINE=0x31544157, DEPTH_TIMELINE=0x31434153, SHEATHE_TIMELINE=0x31545349,
       SACRED_CHARGE_TIMELINE=0x31524353, HARVEST_CAST_TIMELINE=0x31434d48, SACRED_SHEATHE_TIMELINE=0x31505353,
       WEAPON_RIBBON_TIMELINE=0x31545257, CUT_FLASH_TIMELINE=0x314c4653, HARVEST_TOUCH_TIMELINE=0x31435448,
       HARVEST_WRIST_OPTICS_TIMELINE=0x314f4d48, SCROLL_LIGHT_TIMELINE=0x314c4353,
       SACRED_RELEASE_TIMELINE=0x314c5253, SACRED_CLOSE_TIMELINE=0x324c4353, AIKI_LIGHT_TIMELINE=0x314c4b41 };
enum { SACRED_BLADE_QUAD=1, SACRED_BLADE_RIBBON, SACRED_WORLD_QUAD, SACRED_WORLD_RIBBON,
       SACRED_BODY_QUAD, SACRED_BLADE_REFRACTION };
enum { HARVEST_ROOT_QUAD=1, HARVEST_WRIST_QUAD, HARVEST_PRECAST_MESH, HARVEST_WRIST_MESH,
       HARVEST_FIELD_WAVE, HARVEST_FIELD_SWIRL };
static IaiLayer iai_layers[64];
static IaiLayer water_layers[9];
static IaiLayer tempered_layers[3];
static IaiLayer spirit_layers[19];
static IaiLayer sacred_layers[6];
static unsigned sacred_life[4];
static IaiLayer water_cut_layer;
static IaiLayer sheathe_layers[7];
enum { FORESIGHT_STRANDS=8, FORESIGHT_BASE_LAYERS=1+FORESIGHT_STRANDS,
       FORESIGHT_SPECULAR_LAYERS=FORESIGHT_BASE_LAYERS+2,
       FORESIGHT_HARVEST_LAYERS=FORESIGHT_SPECULAR_LAYERS+1,
       FORESIGHT_TRANSITION_LAYERS=FORESIGHT_HARVEST_LAYERS+2,
       FORESIGHT_SCROLL_LAYERS=FORESIGHT_TRANSITION_LAYERS+1,
       FORESIGHT_TOTAL_LAYERS=FORESIGHT_SCROLL_LAYERS+1 };
static IaiLayer foresight_layers[FORESIGHT_TOTAL_LAYERS];
static bool foresight_specular_ready,harvest_refraction_ready,transition_optics_ready,scroll_optics_ready;
static bool weapon_optics_ready;
static IaiLayer sacred_charge_layers[192];
static IaiLayer sacred_sheathe_layers[4];
static IaiLayer weapon_ribbon_layers[29];
static IaiLayer cut_flash_layers[2];
static IaiLayer harvest_touch_layers[2];
static IaiLayer harvest_cast_layers[64];
static IaiLayer harvest_wrist_optics_layers[11];
static IaiLayer scroll_light_layers[4];
static IaiLayer sacred_release_layers[9];
static IaiLayer sacred_close_layers[7];
static IaiLayer aiki_success_layers[2];
static unsigned harvest_wrist_optics_count;
static const IaiLayer *spirit_by_epv[31];
static atomic_bool water_ready,spirit_ready,sacred_ready,water_cut_ready,tempered_silk_ready,sheathe_ready,foresight_ready;
static unsigned iai_count,water_count,tempered_count,sacred_charge_count;
static atomic_bool sacred_charge_ready;
static unsigned harvest_cast_count;
static atomic_bool harvest_cast_ready,harvest_field_ready;
bool iai_spirit_available(void) { return atomic_load(&spirit_ready); }
bool iai_sacred_available(void) { return atomic_load(&sacred_ready); }
unsigned iai_mesh_lifetime(unsigned epv) {
    if(iai_is_sacred_mesh(epv) && iai_sacred_available())return sacred_life[epv-550];
    if(iai_is_spirit_mesh(epv) && iai_spirit_available()){
        const IaiLayer *layer=spirit_by_epv[epv];
        if(layer)return layer->delay+layer->life;
    }
    return 0;
}
bool iai_water_cut_available(void) { return atomic_load(&water_cut_ready); }
float iai_water_end_age(float stop) {
    float end=stop;
    if(!atomic_load(&water_ready))return end;
    for(unsigned i=0;i<water_count;++i){
        const IaiLayer *layer=&water_layers[i];
        if(layer->delay>stop)continue;
        float held=layer->kind?fmaxf(0.f,stop-layer->delay-layer->kind):0.f;
        end=fmaxf(end,layer->delay+layer->life+held);
    }
    return end;
}
bool iai_tempered_silk_available(void) { return atomic_load(&tempered_silk_ready); }
unsigned iai_tempered_silk_fade_frames(void) {
    return iai_tempered_silk_available()?tempered_silk.asset.fade:0;
}
bool iai_sheathe_available(void) { return atomic_load(&sheathe_ready); }
bool iai_foresight_available(void) { return atomic_load(&foresight_ready); }
bool iai_sacred_charge_available(void) { return atomic_load(&sacred_charge_ready); }
bool iai_harvest_cast_available(void) { return atomic_load(&harvest_cast_ready); }
bool iai_harvest_field_available(void) { return atomic_load(&harvest_field_ready); }
bool iai_harvest_perimeter_available(void) { return atomic_load(&harvest_perimeter_ready); }
bool iai_sacred_sheathe_available(void) { return atomic_load(&sacred_sheathe_ready); }
bool iai_sacred_release_available(void) { return atomic_load(&sacred_release_ready); }
bool iai_sacred_close_blade_available(void) { return atomic_load(&sacred_close_blade_ready); }
bool iai_weapon_ribbon_available(void) { return atomic_load(&weapon_ribbon_ready); }
bool iai_cut_flash_available(void) { return atomic_load(&cut_flash_ready); }
static unsigned iai_read_layers(const char *name,IaiLayer *layers,unsigned capacity,uint32_t format) {
    FILE *f=fopen(name,"rb");
    if(!f)return 0;
    uint32_t h[2];
    bool ok=fread(h,sizeof h,1,f)==1 && h[0]==format && h[1]>0 && h[1]<=capacity;
    if(ok && format==SACRED_SHEATHE_TIMELINE)
        ok=h[1]==capacity && fread(&sacred_sheathe_specular_power,sizeof(float),1,f)==1 &&
           sacred_sheathe_specular_power>0.f && sacred_sheathe_specular_power<=32.f;
    for(unsigned i=0;ok && i<h[1];i++){
        IaiLayer *l=&layers[i];
        ok=fread(l,16,1,f)==1;
        if(!ok)break;
        l->entry=l->kind>>8;
        l->kind&=255;
        bool valid_entry=format==SHEATHE_TIMELINE?
            (l->entry<=7 && l->kind>0 && l->group>=IAI_SHEATHE_FIRST && l->group<=IAI_SHEATHE_LAST):
            (l->entry<=5 && (l->group==100)==(l->entry!=0));
        if(format==SACRED_CHARGE_TIMELINE){
            bool blade=l->kind<=SACRED_BLADE_RIBBON || l->kind==SACRED_BLADE_REFRACTION;
            valid_entry=l->group>=2000 && l->group<=2002 && l->entry<64 &&
                l->kind>=SACRED_BLADE_QUAD && l->kind<=SACRED_BLADE_REFRACTION &&
                (blade?l->delay<IAI_SACRED_CHARGE_PERIOD:l->delay<=4 && !(l->delay&1u)) &&
                (l->kind!=SACRED_BLADE_REFRACTION || l->entry==3);
        }else if(format==HARVEST_CAST_TIMELINE){
            valid_entry=l->group==3010 && l->entry<=23 &&
                l->kind>=HARVEST_ROOT_QUAD && l->kind<=HARVEST_FIELD_SWIRL && l->delay<IAI_HARVEST_WRIST_FRAMES;
            if(l->kind>=HARVEST_FIELD_WAVE)valid_entry=valid_entry && l->delay==IAI_HARVEST_FIELD_BIRTH;
        }else if(format==SACRED_SHEATHE_TIMELINE){
            valid_entry=l->group==16000 && l->kind==2 && l->life==IAI_SACRED_SHEATHE_LIFE &&
                        l->delay==8+30*i;
        }else if(format==WEAPON_RIBBON_TIMELINE){
            valid_entry=l->group==9000 && l->kind==1 && l->entry>0 && l->entry<=9 &&
                l->delay+l->life<=IAI_WEAPON_RIBBON_LIFE && l->delay<IAI_WEAPON_RIBBON_LIFE;
        }else if(format==CUT_FLASH_TIMELINE){
            valid_entry=l->group==(i?IAI_SAKURA_FLASH:IAI_HELM_FLASH) && !l->entry &&
                         l->kind==2 && l->delay==0 && l->life==IAI_CUT_FLASH_LIFE;
        }else if(format==HARVEST_TOUCH_TIMELINE){
            valid_entry=l->group==IAI_HARVEST_TOUCH_EPV && l->entry==(i?6:4) && !l->delay &&
                         l->kind==2 && l->life==(i?IAI_HARVEST_TOUCH_LIFE:8);
        }else if(format==HARVEST_WRIST_OPTICS_TIMELINE){
            valid_entry=l->group==3010 && !l->entry &&
                (i<10?(l->kind==2 && l->delay==8*(i+1) && l->life==24):
                      (l->kind==4 && l->delay==86 && l->life==6));
        }else if(format==SCROLL_LIGHT_TIMELINE){
            static const unsigned entries[]={6,3,5,7}, births[]={40,48,50,50}, lives[]={30,16,6,38};
            valid_entry=i<4 && l->group==IAI_SCROLL_LIGHT_EPV && l->entry==entries[i] &&
                l->delay==births[i] && l->life==lives[i] && l->kind==1;
        }else if(format==SACRED_RELEASE_TIMELINE){
            valid_entry=l->group==IAI_SACRED_RELEASE_FIRST+i/3 && l->entry==i%3 && l->delay==0 &&
                l->kind==(i%3==1?2u:1u) && l->life==(i%3==2?IAI_SACRED_RELEASE_LIFE:6u);
        }else if(format==SACRED_CLOSE_TIMELINE){
            static const unsigned entries[]={3,1,7,6,8,5,4}, starts[]={0,4,4,4,0,0,0};
            static const unsigned lives[]={IAI_SACRED_CLOSE_GLOW_KEYS,16,6,6,6,IAI_SACRED_CLOSE_FLASH_LIFE,7};
            valid_entry=i<7 && l->group==(i?IAI_SACRED_CLOSE_FLASH:IAI_SACRED_CLOSE_GLOW) &&
                l->entry==entries[i] && l->delay==starts[i] && l->life==lives[i] && l->kind==(i==2 || i==3?2u:1u);
        }else if(format==AIKI_LIGHT_TIMELINE){
            valid_entry=l->group==IAI_AIKI_SUCCESS_EPV && l->entry==i+1 && l->kind==1 && !l->delay &&
                l->life==IAI_AIKI_SUCCESS_LIGHT_LIFE;
        }else if(format==DEPTH_TIMELINE && l->kind==4){
            valid_entry=l->group==IAI_SCROLL_LIGHT_EPV && l->entry==3 && l->delay==49 && l->life==10;
        }else if(format==WATER_TIMELINE){
            valid_entry=!l->entry && l->group>=4021 && l->group<=4023 &&
                        (!l->kind || (l->group==4021 && l->kind<l->life));
        }else if(format==DEPTH_TIMELINE && l->kind==3){
            valid_entry=(!l->delay && ((!l->entry &&
                (((l->group==300 || l->group==310) && l->life==8) ||
                 (l->group==IAI_HARVEST_TOUCH_EPV && l->life==12))) ||
                (l->group==IAI_TEMPERED_ARM_EPV && l->entry==6 && l->life==8) ||
                (l->group==IAI_AIKI_SUCCESS_EPV && l->entry==3 && l->life==IAI_AIKI_SUCCESS_OPTICS_LIFE))) ||
                (l->group==9000 && l->entry==2 && l->delay==4 && l->life==8);
        }else valid_entry=valid_entry && l->kind<=2;
        ok=valid_entry && l->life>0 && l->life<=240;
        if(!ok)break;
        if(format==WATER_TIMELINE && fread(&l->emissive,sizeof l->emissive,1,f)!=1){ok=false;break;}
        if((format==DEPTH_TIMELINE || format==SACRED_CHARGE_TIMELINE || format==HARVEST_CAST_TIMELINE ||
            format==SACRED_SHEATHE_TIMELINE || format==WEAPON_RIBBON_TIMELINE ||
            format==HARVEST_TOUCH_TIMELINE || format==HARVEST_WRIST_OPTICS_TIMELINE ||
            format==SCROLL_LIGHT_TIMELINE || format==SACRED_RELEASE_TIMELINE || format==SACRED_CLOSE_TIMELINE ||
            format==AIKI_LIGHT_TIMELINE) &&
           fread(l->depth_fade,sizeof l->depth_fade,1,f)!=1){ok=false;break;}
        if(format==HARVEST_CAST_TIMELINE){
            float controls[2];
            ok=fread(controls,sizeof controls,1,f)==1 && controls[0]>=0.f && controls[0]<=1.f &&
                controls[1]>=0.f && controls[1]<=12.f;
            if(!ok)break;
            l->inherit=controls[0]; l->release=controls[1];
        }
        size_t key_size=format==HARVEST_CAST_TIMELINE?100:96;
        l->keys=malloc(key_size*l->life);
        ok=l->keys && fread(l->keys,key_size,l->life,f)==l->life;
    }
    ok=ok && fgetc(f)==EOF;
    fclose(f);
    if(!ok)for(unsigned i=0;i<capacity;++i){free(layers[i].keys);layers[i].keys=NULL;}
    return ok?h[1]:0;
}

static VkShaderModule iai_shader(const char *file, int stage) {
    FILE *f = fopen(file,"rb");
    if (!f) return VK_NULL_HANDLE;
    long size = fseek(f,0,SEEK_END)==0?ftell(f):-1;
    char *source = size>0 && fseek(f,0,SEEK_SET)==0?malloc((size_t)size+1):NULL;
    bool valid = source && fread(source,1,(size_t)size,f)==(size_t)size && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!valid){
        LOG("[iai] cannot read shader %s\n",file);
        free(source);
        return VK_NULL_HANDLE;
    }
    source[size] = 0;
    size_t words = 0;
    uint32_t *code = vk_glsl_to_spirv(source,stage,file,&words);
    free(source);
    if (!code) return VK_NULL_HANDLE;
    VkShaderModule m = vk_module(code,words);
    free(code);
    return m;
}
static bool iai_read_mesh_header(FILE *f,IaiAssetHeader *h){
    return fread(h,sizeof *h,1,f)==1 && h->magic==0x31494149 &&
        h->vertices && h->vertices<=65536 && h->indices && h->indices<=1048576 &&
        h->indices%3==0 && h->stride==36 && h->width && h->height && h->width<=4096 && h->height<=4096;
}
static FILE *iai_open_mesh(const char *path,IaiMesh *mesh,size_t *buffer_size){
    FILE *f=fopen(path,"rb");
    if(!f)return NULL;
    if(!iai_read_mesh_header(f,&mesh->asset)){fclose(f);return NULL;}
    mesh->vertex=*buffer_size;
    mesh->face=mesh->vertex+mesh->asset.vertices*36u;
    mesh->tex=(mesh->face+mesh->asset.indices*2u+3)&~(VkDeviceSize)3;
    *buffer_size=mesh->tex+(size_t)mesh->asset.width*mesh->asset.height*4;
    return f;
}
static bool iai_read_mesh(FILE *file,const IaiMesh *mesh,char *mapped){
    size_t geometry=mesh->asset.vertices*36u+mesh->asset.indices*2u;
    size_t pixels=(size_t)mesh->asset.width*mesh->asset.height*4;
    bool valid=fread(mapped+mesh->vertex,1,geometry,file)==geometry &&
               fread(mapped+mesh->tex,1,pixels,file)==pixels && fgetc(file)==EOF;
    fclose(file);
    return valid;
}
static bool iai_prepare_water_width(char *mapped){
    float (*vertices)[9]=(void *)(mapped+water_mesh.vertex);
    const uint16_t *faces=(const void *)(mapped+water_mesh.face);
    unsigned count=water_mesh.asset.vertices;
    uint32_t *opposite=malloc(count*sizeof *opposite);
    if(!opposite)return false;
    for(unsigned i=0;i<count;++i)opposite[i]=UINT32_MAX;
    bool valid=true;
    for(unsigned i=0;valid && i<water_mesh.asset.indices;i+=3){
        for(unsigned j=0;j<3;++j){
            unsigned a=faces[i+j],b=faces[i+(j+1)%3];
            if(a>=count || b>=count){valid=false;break;}
            if(vertices[a][4]!=vertices[b][4] || fabsf(vertices[a][3]-vertices[b][3])!=1.f)continue;
            if((opposite[a]!=UINT32_MAX && opposite[a]!=b) ||
               (opposite[b]!=UINT32_MAX && opposite[b]!=a)){valid=false;break;}
            opposite[a]=b; opposite[b]=a;
        }
    }
    for(unsigned i=0;valid && i<count;++i)
        valid=opposite[i]!=UINT32_MAX && fabsf(vertices[i][3])==.5f &&
            vertices[i][5]==1.f && vertices[i][6]==1.f && vertices[i][7]==1.f;
    // Only this mesh's constant white RGB is used for the half-width vectors.
    if(valid)
        for(unsigned i=0;i<count;++i)
            for(unsigned j=0;j<3;++j)
                vertices[i][5+j]=(vertices[i][j]-vertices[opposite[i]][j])*.5f;
    free(opposite);
    return valid;
}

static FILE *iai_open_atlas(const char *path,uint32_t dims[2],size_t *offset,size_t *pixels,size_t *buffer_size){
    FILE *f=fopen(path,"rb");
    if(!f)return NULL;
    if(fread(dims,2*sizeof *dims,1,f)!=1 || !dims[0] || dims[0]>4096 || !dims[1] || dims[1]>4096){
        fclose(f);
        return NULL;
    }
    *offset=*buffer_size;
    *pixels=(size_t)dims[0]*dims[1]*4;
    *buffer_size+=*pixels;
    return f;
}

static bool iai_read_atlas(FILE *f,char *mapped,size_t offset,size_t pixels){
    if(!f)return false;
    bool valid=fread(mapped+offset,1,pixels,f)==pixels && fgetc(f)==EOF;
    fclose(f);
    return valid;
}

static bool iai_load(void) {
    if (iai_tried) return iai_layout != VK_NULL_HANDLE;
    iai_tried = true;
    iai_count=iai_read_layers("iai_scene/iai.timeline",iai_layers,64,IAI_TIMELINE);
    if(!iai_count)return false;
    FILE *f = fopen("iai_scene/iai.meshbin","rb");
    if (!f) return false;
    IaiAssetHeader h;
    if(!iai_read_mesh_header(f,&h)){fclose(f);return false;}
    iai_face_offset = h.vertices*36u;
    size_t tex_source = iai_face_offset+h.indices*2u;
    /* Storage descriptor starts at offset zero, so the device's offset alignment is satisfied. */
    iai_tex_offset = (tex_source+3)&~(size_t)3;
    size_t size = iai_tex_offset+(size_t)h.width*h.height*4;
    uint8_t field[3*128*8*4];
    FILE *ff=fopen("iai_scene/harvest.rgba","rb");
    if(ff){
        if(fread(field,1,sizeof field,ff)==sizeof field && fgetc(ff)==EOF)iai_field_offset=size;
        fclose(ff);
    }
    size_t buffer_size=size+(iai_field_offset?sizeof field:0);
    FILE *wf=iai_open_mesh("iai_scene/water.meshbin",&water_mesh,&buffer_size);
    FILE *sf=iai_open_mesh("iai_scene/spirit.meshbin",&spirit_mesh,&buffer_size);
    const char *halo_option=getenv("MHGU_IAI_SPIRIT_HALO");
    FILE *glow=(!halo_option || strcmp(halo_option,"0")) ?
        iai_open_mesh("iai_scene/spirit_halo.meshbin",&spirit_halo_mesh,&buffer_size) : NULL;
    FILE *scf=iai_open_mesh("iai_scene/sacred.meshbin",&sacred_mesh,&buffer_size);
    FILE *wcf=iai_open_mesh("iai_scene/water_cut.meshbin",&water_cut_mesh,&buffer_size);
    size_t tempered_pixels=0;
    FILE *tf=iai_open_atlas("iai_scene/tempered.rgba",tempered_size,&tempered_tex_offset,&tempered_pixels,&buffer_size);
    size_t sheathe_pixels=0;
    FILE *shf=iai_open_atlas("iai_scene/sheathe.rgba",sheathe_size,&sheathe_tex_offset,&sheathe_pixels,&buffer_size);
    size_t foresight_pixels=0;
    FILE *fsf=iai_open_atlas("iai_scene/foresight.rgba",foresight_size,&foresight_tex_offset,&foresight_pixels,&buffer_size);
    size_t scroll_light_pixels=0;
    FILE *slf=iai_open_atlas("iai_scene/scroll_light.rgba",scroll_light_size,&scroll_light_tex_offset,
                            &scroll_light_pixels,&buffer_size);
    size_t sacred_release_pixels=0;
    FILE *srf=iai_open_atlas("iai_scene/sacred_release.rgba",sacred_release_size,&sacred_release_tex_offset,
                            &sacred_release_pixels,&buffer_size);
    size_t sacred_close_pixels=0;
    FILE *sbf=iai_open_atlas("iai_scene/sacred_close.rgba",sacred_close_size,&sacred_close_tex_offset,
                            &sacred_close_pixels,&buffer_size);
    size_t aiki_success_pixels=0;
    FILE *akf=iai_open_atlas("iai_scene/aiki_success.rgba",aiki_success_size,&aiki_success_tex_offset,
                            &aiki_success_pixels,&buffer_size);
    size_t sacred_charge_pixels=0;
    FILE *sgf=iai_open_atlas("iai_scene/sacred_charge.rgba",sacred_charge_size,&sacred_charge_tex_offset,&sacred_charge_pixels,&buffer_size);
    size_t harvest_cast_pixels=0;
    FILE *hcf=iai_open_atlas("iai_scene/harvest_cast.rgba",harvest_cast_size,&harvest_cast_tex_offset,&harvest_cast_pixels,&buffer_size);
    FILE *hpf=iai_open_mesh("iai_scene/harvest_precast.meshbin",&harvest_precast_mesh,&buffer_size);
    FILE *hwf=iai_open_mesh("iai_scene/harvest_wrist.meshbin",&harvest_wrist_mesh,&buffer_size);
    FILE *hff=iai_open_mesh("iai_scene/harvest_field_wave.meshbin",&harvest_field_wave,&buffer_size);
    FILE *hsf=iai_open_mesh("iai_scene/harvest_field_swirl.meshbin",&harvest_field_swirl,&buffer_size);
    size_t harvest_perimeter_pixels=0;
    FILE *hrf=iai_open_atlas("iai_scene/harvest_perimeter.rgba",harvest_perimeter_size,
                            &harvest_perimeter_tex_offset,&harvest_perimeter_pixels,&buffer_size);
    size_t harvest_touch_pixels=0;
    FILE *htf=iai_open_atlas("iai_scene/harvest_touch.rgba",harvest_touch_size,
                            &harvest_touch_tex_offset,&harvest_touch_pixels,&buffer_size);
    size_t sacred_sheathe_pixels=0;
    FILE *ssf=iai_open_atlas("iai_scene/sacred_sheathe.rgba",sacred_sheathe_size,
                            &sacred_sheathe_tex_offset,&sacred_sheathe_pixels,&buffer_size);
    size_t weapon_ribbon_pixels=0;
    FILE *wrf=iai_open_atlas("iai_scene/weapon_ribbon.rgba",weapon_ribbon_size,
                            &weapon_ribbon_offset,&weapon_ribbon_pixels,&buffer_size);
    size_t cut_flash_pixels=0;
    FILE *cff=iai_open_atlas("iai_scene/cut_flash.rgba",cut_flash_size,
                            &cut_flash_offset,&cut_flash_pixels,&buffer_size);
    FILE *tsf=fopen("iai_scene/tempered_silk.bin","rb");
    size_t silk_pixels=0;
    if(tsf){
        const typeof(tempered_silk.asset) *s=&tempered_silk.asset;
        if(fread(&tempered_silk.asset,sizeof *s,1,tsf)==1 && s->magic==0x324c5354 &&
           s->width && s->width<=4096 && s->height && s->height<=4096 &&
           s->delay<=128 && s->appear>0 && s->appear<=128 && s->hold<=128 &&
           s->fade>0 && s->fade<=128 && s->appear+s->hold+s->fade<=128 &&
           fread(tempered_silk.position,sizeof tempered_silk.position[0],s->appear+s->hold+s->fade,tsf)==s->appear+s->hold+s->fade){
            tempered_silk_tex_offset=buffer_size;
            silk_pixels=(size_t)s->width*s->height*4;
            buffer_size+=silk_pixels;
        }else{fclose(tsf);tsf=NULL;}
    }
    VkBufferCreateInfo bi = {.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=buffer_size,
        .usage=VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_INDEX_BUFFER_BIT|VK_BUFFER_USAGE_STORAGE_BUFFER_BIT};
    VmaAllocationCreateInfo ai = {.usage=VMA_MEMORY_USAGE_AUTO,
        .flags=VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT|VMA_ALLOCATION_CREATE_MAPPED_BIT};
    VmaAllocationInfo info;
    if(vmaCreateBuffer(g_vk.vma,&bi,&ai,&iai_buffer,&iai_allocation,&info)!=VK_SUCCESS){
        fclose(f);
        if(wf)fclose(wf);
        if(sf)fclose(sf);
        if(glow)fclose(glow);
        if(scf)fclose(scf);
        if(wcf)fclose(wcf);
        if(tf)fclose(tf);
        if(shf)fclose(shf);
        if(fsf)fclose(fsf);
        if(slf)fclose(slf);
        if(srf)fclose(srf);
        if(sbf)fclose(sbf);
        if(akf)fclose(akf);
        if(sgf)fclose(sgf);
        if(hcf)fclose(hcf);
        if(hpf)fclose(hpf);
        if(hwf)fclose(hwf);
        if(hff)fclose(hff);
        if(hsf)fclose(hsf);
        if(tsf)fclose(tsf);
        if(hrf)fclose(hrf);
        if(htf)fclose(htf);
        if(ssf)fclose(ssf);
        if(wrf)fclose(wrf);
        if(cff)fclose(cff);
        return false;
    }
    bool ok = fread(info.pMappedData,1,tex_source,f)==tex_source &&
        fread((char*)info.pMappedData+iai_tex_offset,1,size-iai_tex_offset,f)==size-iai_tex_offset && fgetc(f)==EOF;
    fclose(f);
    if(wf && iai_read_mesh(wf,&water_mesh,info.pMappedData)){
        water_count=iai_read_layers("iai_scene/water.timeline",water_layers,9,WATER_TIMELINE);
        if(water_count)water_width_vectors=iai_prepare_water_width(info.pMappedData);
    }
    atomic_store(&water_ready,water_count>0);
    unsigned spirit_count=0;
    if(sf && iai_read_mesh(sf,&spirit_mesh,info.pMappedData))
        spirit_count=iai_read_layers("iai_scene/spirit.timeline",spirit_layers,19,IAI_TIMELINE);
    spirit_halo_ready=glow && iai_read_mesh(glow,&spirit_halo_mesh,info.pMappedData);
    if(spirit_halo_ready)LOG("[spirit] 1010 halo loaded (%u centreline samples)\n",spirit_halo_mesh.asset.vertices/2);
    unsigned sacred_count=0;
    if(scf && iai_read_mesh(scf,&sacred_mesh,info.pMappedData))
        sacred_count=iai_read_layers("iai_scene/sacred.timeline",sacred_layers,6,DEPTH_TIMELINE);
    unsigned water_cut_count=0;
    if(wcf && iai_read_mesh(wcf,&water_cut_mesh,info.pMappedData))
        water_cut_count=iai_read_layers("iai_scene/water_cut.timeline",&water_cut_layer,1,DEPTH_TIMELINE);
    if(iai_read_atlas(tf,info.pMappedData,tempered_tex_offset,tempered_pixels)){
        tempered_count=iai_read_layers("iai_scene/tempered.timeline",tempered_layers,3,DEPTH_TIMELINE);
        if(!tempered_count)tempered_count=iai_read_layers("iai_scene/tempered.timeline",tempered_layers,3,IAI_TIMELINE);
    }
    unsigned sheathe_count=0;
    if(iai_read_atlas(shf,info.pMappedData,sheathe_tex_offset,sheathe_pixels))
        sheathe_count=iai_read_layers("iai_scene/sheathe.timeline",sheathe_layers,7,SHEATHE_TIMELINE);
    unsigned foresight_count=0;
    if(iai_read_atlas(fsf,info.pMappedData,foresight_tex_offset,foresight_pixels))
        foresight_count=iai_read_layers("iai_scene/foresight.timeline",foresight_layers,FORESIGHT_TOTAL_LAYERS,DEPTH_TIMELINE);
    if(iai_read_atlas(sgf,info.pMappedData,sacred_charge_tex_offset,sacred_charge_pixels))
        sacred_charge_count=iai_read_layers("iai_scene/sacred_charge.timeline",sacred_charge_layers,
                                             sizeof sacred_charge_layers/sizeof *sacred_charge_layers,SACRED_CHARGE_TIMELINE);
    scroll_light_ready=iai_read_atlas(slf,info.pMappedData,scroll_light_tex_offset,scroll_light_pixels) &&
        iai_read_layers("iai_scene/scroll_light.timeline",scroll_light_layers,4,SCROLL_LIGHT_TIMELINE)==4;
    if(scroll_light_ready)LOG("[scroll light] four source EPV 100/4500 layers loaded\n");
    unsigned release_count=sizeof sacred_release_layers/sizeof *sacred_release_layers;
    bool sacred_release_loaded=iai_read_atlas(srf,info.pMappedData,sacred_release_tex_offset,sacred_release_pixels) &&
        iai_read_layers("iai_scene/sacred_release.timeline",sacred_release_layers,release_count,SACRED_RELEASE_TIMELINE)==release_count;
    unsigned close_count=sizeof sacred_close_layers/sizeof *sacred_close_layers;
    bool sacred_close_loaded=iai_read_atlas(sbf,info.pMappedData,sacred_close_tex_offset,sacred_close_pixels) &&
        iai_read_layers("iai_scene/sacred_close.timeline",sacred_close_layers,close_count,SACRED_CLOSE_TIMELINE)==close_count;
    aiki_success_ready=iai_read_atlas(akf,info.pMappedData,aiki_success_tex_offset,aiki_success_pixels) &&
        iai_read_layers("iai_scene/aiki_success.timeline",aiki_success_layers,2,AIKI_LIGHT_TIMELINE)==2;
    bool harvest_quads=iai_read_atlas(hcf,info.pMappedData,harvest_cast_tex_offset,harvest_cast_pixels);
    bool harvest_precast=hpf && iai_read_mesh(hpf,&harvest_precast_mesh,info.pMappedData);
    bool harvest_wrist=hwf && iai_read_mesh(hwf,&harvest_wrist_mesh,info.pMappedData);
    bool harvest_wave=hff && iai_read_mesh(hff,&harvest_field_wave,info.pMappedData);
    bool harvest_swirl=hsf && iai_read_mesh(hsf,&harvest_field_swirl,info.pMappedData);
    if(harvest_quads && harvest_precast && harvest_wrist)
        harvest_cast_count=iai_read_layers("iai_scene/harvest_cast.timeline",harvest_cast_layers,
                                           sizeof harvest_cast_layers/sizeof *harvest_cast_layers,HARVEST_CAST_TIMELINE);
    bool perimeter_loaded=iai_read_atlas(hrf,info.pMappedData,harvest_perimeter_tex_offset,harvest_perimeter_pixels);
    harvest_touch_ready=iai_read_atlas(htf,info.pMappedData,harvest_touch_tex_offset,harvest_touch_pixels) &&
        iai_read_layers("iai_scene/harvest_touch.timeline",harvest_touch_layers,2,HARVEST_TOUCH_TIMELINE)==2;
    bool optics_atlas_loaded=iai_read_atlas(ssf,info.pMappedData,sacred_sheathe_tex_offset,sacred_sheathe_pixels);
    bool sacred_sheathe_loaded=optics_atlas_loaded &&
        iai_read_layers("iai_scene/sacred_sheathe.timeline",sacred_sheathe_layers,4,SACRED_SHEATHE_TIMELINE)==4;
    unsigned wrist_spawns=sizeof harvest_wrist_optics_layers/sizeof *harvest_wrist_optics_layers;
    if(optics_atlas_loaded && harvest_quads){
        unsigned count=iai_read_layers("iai_scene/harvest_wrist_optics.timeline",harvest_wrist_optics_layers,
                                       wrist_spawns,HARVEST_WRIST_OPTICS_TIMELINE);
        if(count==10 || count==wrist_spawns)harvest_wrist_optics_count=count;
    }
    unsigned ribbon_spawns=sizeof weapon_ribbon_layers/sizeof *weapon_ribbon_layers;
    bool weapon_ribbon_loaded=iai_read_atlas(wrf,info.pMappedData,weapon_ribbon_offset,weapon_ribbon_pixels) &&
        iai_read_layers("iai_scene/weapon_ribbon.timeline",weapon_ribbon_layers,ribbon_spawns,WEAPON_RIBBON_TIMELINE)==ribbon_spawns;
    bool cut_flash_loaded=iai_read_atlas(cff,info.pMappedData,cut_flash_offset,cut_flash_pixels) &&
        iai_read_layers("iai_scene/cut_flash.timeline",cut_flash_layers,2,CUT_FLASH_TIMELINE)==2;
    bool silk_loaded=false;
    if(tsf){
        silk_loaded=fread((char *)info.pMappedData+tempered_silk_tex_offset,1,silk_pixels,tsf)==silk_pixels &&
                    fgetc(tsf)==EOF;
        fclose(tsf);
    }
    if (!ok) return false;
    if(iai_field_offset)memcpy((char *)info.pMappedData+iai_field_offset,field,sizeof field);
    vmaFlushAllocation(g_vk.vma,iai_allocation,0,VK_WHOLE_SIZE);
    iai_vs=iai_shader("iai_scene/slash.vert",STAGE_VERTEX);
    iai_fs=iai_shader("iai_scene/slash.frag",STAGE_FRAGMENT);
    if (!iai_vs || !iai_fs) return false;
    VkDescriptorSetLayoutBinding binding={0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL};
    VkDescriptorSetLayoutCreateInfo si={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&binding};
    if(vkCreateDescriptorSetLayout(g_vk.dev,&si,NULL,&iai_set_layout)!=VK_SUCCESS) return false;
    VkPushConstantRange range={VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,128};
    VkPipelineLayoutCreateInfo li={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&iai_set_layout,
        .pushConstantRangeCount=1,.pPushConstantRanges=&range};
    iai_asset=h;
    if(vkCreatePipelineLayout(g_vk.dev,&li,NULL,&iai_layout)!=VK_SUCCESS)return false;
    iai_refraction_fs=iai_shader("iai_scene/refraction.frag",STAGE_FRAGMENT);
    if(iai_refraction_fs){
        VkDescriptorSetLayoutBinding bindings[]={binding,
            {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL}};
        si.bindingCount=2;
        si.pBindings=bindings;
        if(vkCreateDescriptorSetLayout(g_vk.dev,&si,NULL,&iai_refraction_set_layout)==VK_SUCCESS){
            li.pSetLayouts=&iai_refraction_set_layout;
            vkCreatePipelineLayout(g_vk.dev,&li,NULL,&iai_refraction_layout);
        }
    }
    if(spirit_count==19){
        bool valid=true;
        for(unsigned i=0;i<spirit_count;++i){
            const IaiLayer *layer=spirit_layers+i;
            unsigned epv=layer->group;
            if(!iai_is_spirit_mesh(epv) || layer->kind>1 || spirit_by_epv[epv]){
                valid=false;
                break;
            }
            spirit_by_epv[epv]=layer;
        }
        atomic_store(&spirit_ready,valid);
    }
    if(sacred_count==6){
        unsigned masks[4]={0};
        bool valid=true;
        for(unsigned i=0;i<sacred_count;++i){
            const IaiLayer *layer=sacred_layers+i;
            if(layer->group<550 || layer->group>553){
                valid=false;
                break;
            }
            masks[layer->group-550]|=1u<<layer->kind;
            unsigned end=layer->delay+layer->life;
            if(end>sacred_life[layer->group-550])sacred_life[layer->group-550]=end;
        }
        atomic_store(&sacred_ready,valid && masks[0]==7 && masks[1]==1 && masks[2]==1 && masks[3]==1);
    }
    atomic_store(&water_cut_ready,water_cut_count==1 && water_cut_layer.group==14000 && water_cut_layer.kind==1);
    atomic_store(&tempered_silk_ready,silk_loaded);
    unsigned charge_masks[3]={0};
    for(unsigned i=0;i<sacred_charge_count;++i){
        const IaiLayer *layer=sacred_charge_layers+i;
        if(layer->kind!=SACRED_BLADE_REFRACTION)charge_masks[layer->group-2000]|=1u<<layer->kind;
    }
    atomic_store(&sacred_charge_ready,charge_masks[0]==6 && charge_masks[1]==62 && charge_masks[2]==62);
    unsigned harvest_mask=0;
    for(unsigned i=0;i<harvest_cast_count;++i)harvest_mask|=1u<<harvest_cast_layers[i].kind;
    atomic_store(&harvest_cast_ready,(harvest_cast_count==51 || harvest_cast_count==55) && (harvest_mask&30)==30);
    atomic_store(&harvest_perimeter_ready,perimeter_loaded);
    atomic_store(&sacred_sheathe_ready,sacred_sheathe_loaded);
    atomic_store(&sacred_release_ready,sacred_release_loaded);
    atomic_store(&sacred_close_blade_ready,sacred_close_loaded);
    atomic_store(&weapon_ribbon_ready,weapon_ribbon_loaded);
    atomic_store(&cut_flash_ready,cut_flash_loaded);
    atomic_store(&harvest_field_ready,harvest_wave && harvest_swirl && harvest_cast_count==55 && harvest_mask==126);
    if(foresight_count==FORESIGHT_BASE_LAYERS || foresight_count==FORESIGHT_SPECULAR_LAYERS ||
       foresight_count==FORESIGHT_HARVEST_LAYERS || foresight_count==FORESIGHT_TRANSITION_LAYERS ||
       foresight_count==FORESIGHT_SCROLL_LAYERS || foresight_count==FORESIGHT_TOTAL_LAYERS){
        bool valid=foresight_layers[0].kind==1;
        for(unsigned i=0;i<FORESIGHT_BASE_LAYERS;++i)
            valid=valid && foresight_layers[i].group==300 && (i==0 || foresight_layers[i].kind==2);
        if(foresight_count>=FORESIGHT_SPECULAR_LAYERS){
            const IaiLayer *shell=foresight_layers+FORESIGHT_BASE_LAYERS;
            foresight_specular_ready=shell[0].group==300 && shell[1].group==310 &&
                shell[0].kind==3 && shell[1].kind==3 && shell[0].life==8 && shell[1].life==8;
            valid=valid && foresight_specular_ready;
        }
        if(foresight_count>=FORESIGHT_HARVEST_LAYERS){
            const IaiLayer *shell=foresight_layers+FORESIGHT_SPECULAR_LAYERS;
            harvest_refraction_ready=shell->group==IAI_HARVEST_TOUCH_EPV && shell->kind==3;
        }
        if(foresight_count>=FORESIGHT_TRANSITION_LAYERS){
            const IaiLayer *shell=foresight_layers+FORESIGHT_HARVEST_LAYERS;
            transition_optics_ready=valid && harvest_refraction_ready &&
                shell[0].group==IAI_TEMPERED_ARM_EPV && shell[0].kind==3 &&
                shell[1].group==IAI_AIKI_SUCCESS_EPV && shell[1].kind==3;
        }
        if(foresight_count>=FORESIGHT_SCROLL_LAYERS){
            const IaiLayer *shell=foresight_layers+FORESIGHT_TRANSITION_LAYERS;
            scroll_optics_ready=transition_optics_ready && shell->group==IAI_SCROLL_LIGHT_EPV && shell->kind==4;
        }
        if(foresight_count==FORESIGHT_TOTAL_LAYERS){
            const IaiLayer *shell=foresight_layers+FORESIGHT_SCROLL_LAYERS;
            weapon_optics_ready=weapon_ribbon_loaded && scroll_optics_ready && shell->group==9000 && shell->kind==3;
        }
        atomic_store(&foresight_ready,valid);
    }
    if(sheathe_count==7){
        unsigned mask[2]={0};
        for(unsigned i=0;i<sheathe_count;++i)
            mask[sheathe_layers[i].group-IAI_SHEATHE_FIRST]|=1u<<sheathe_layers[i].entry;
        atomic_store(&sheathe_ready,mask[0]==4 && mask[1]==249);
    }
    return true;
}

static VkPipeline iai_pipeline(unsigned mode) {
    for(unsigned i=0;i<iai_pipeline_count;i++)
        if(iai_pipelines[i].pass==pass_rp && iai_pipelines[i].mode==mode)return iai_pipelines[i].pipeline;
    if(iai_pipeline_count>=16) return VK_NULL_HANDLE;
    bool refraction=mode==2;
    VkPipelineShaderStageCreateInfo stages[2]={
        {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=iai_vs,.pName="main"},
        {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,
         .module=refraction?iai_refraction_fs:iai_fs,.pName="main"}};
    VkVertexInputBindingDescription binding={0,36,VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attribs[]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},{1,0,VK_FORMAT_R32G32_SFLOAT,12},{2,0,VK_FORMAT_R32G32B32A32_SFLOAT,20}};
    VkPipelineVertexInputStateCreateInfo vertex={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,.vertexBindingDescriptionCount=1,
        .pVertexBindingDescriptions=&binding,.vertexAttributeDescriptionCount=3,.pVertexAttributeDescriptions=attribs};
    VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkPipelineViewportStateCreateInfo viewport={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.scissorCount=1};
    VkPipelineRasterizationStateCreateInfo raster={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.lineWidth=1};
    VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=pass_samples};
    VkPipelineDepthStencilStateCreateInfo depth={.sType=VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,.depthTestEnable=VK_TRUE,.depthCompareOp=VK_COMPARE_OP_LESS_OR_EQUAL};
    VkPipelineColorBlendAttachmentState att={.blendEnable=VK_TRUE,
        .srcColorBlendFactor=mode==1?VK_BLEND_FACTOR_DST_COLOR:VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor=refraction?VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA:VK_BLEND_FACTOR_ONE,
        .srcAlphaBlendFactor=VK_BLEND_FACTOR_ZERO,.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE,.colorWriteMask=7};
    VkPipelineColorBlendStateCreateInfo blend={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&att};
    VkDynamicState dyn[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic={.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,.dynamicStateCount=2,.pDynamicStates=dyn};
    VkGraphicsPipelineCreateInfo ci={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vertex,
        .pInputAssemblyState=&ia,.pViewportState=&viewport,.pRasterizationState=&raster,.pMultisampleState=&ms,.pDepthStencilState=&depth,
        .pColorBlendState=&blend,.pDynamicState=&dynamic,.layout=refraction?iai_refraction_layout:iai_layout,.renderPass=pass_rp};
    VkPipeline pipe=VK_NULL_HANDLE;
    if(vkCreateGraphicsPipelines(g_vk.dev,VK_NULL_HANDLE,1,&ci,NULL,&pipe)!=VK_SUCCESS) return VK_NULL_HANDLE;
    iai_pipelines[iai_pipeline_count].pass=pass_rp;
    iai_pipelines[iai_pipeline_count].mode=mode;
    iai_pipelines[iai_pipeline_count++].pipeline=pipe;
    return pipe;
}

static void iai_mul(float *out,const float *a,const float *b) {
    for(int i=0;i<4;i++) for(int j=0;j<4;j++){
        out[4*i+j]=0;
        for(int k=0;k<4;k++)out[4*i+j]+=a[4*i+k]*b[4*k+j];
    }
}

static void iai_draw_water(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    static uint32_t owner,binding,seen;
    static bool finishing;
    if(owner!=state->owner || binding!=state->water_binding){
        owner=state->owner;binding=state->water_binding;seen=0;finishing=false;
    }
    float root[16];
    iai_mul(root,state->water_anchor,cam->view);
    float depth=hypotf(hypotf(root[12],root[13]),root[14]);
    if(depth<200.f || depth>3000.f)return;
    vkCmdBindVertexBuffers(cb,0,1,&iai_buffer,&water_mesh.vertex);
    vkCmdBindIndexBuffer(cb,iai_buffer,water_mesh.face,VK_INDEX_TYPE_UINT16);
    for(unsigned i=0;i<water_count;++i){
        const IaiLayer *layer=water_layers+i;
        if(state->water_stop>=0.f && layer->delay>state->water_stop)continue;
        float age=state->water_frame-layer->delay;
        if(layer->kind){
            float live=state->water_stop>=0.f?state->water_stop:state->water_frame;
            age-=fmaxf(0.f,live-layer->delay-layer->kind);
        }
        if(age<0 || age>=layer->life)continue;
        const float *key=layer->keys+24*(unsigned)age;
        if(key[23]<=0)continue;
        float view[16],pc[32]={0};
        iai_mul(view,key,root);
        iai_mul(pc,view,cam->proj);
        pc[16]=9;
        pc[17]=water_mesh.tex/4;
        pc[18]=water_mesh.asset.width; pc[19]=water_mesh.asset.height;
        memcpy(pc+20,key+16,8*sizeof(float));
        pc[28]=layer->emissive;
        if(water_width_vectors){
            pc[29]=18.f;
            pc[30]=720.f/(float)pass_h;
            vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
            vkCmdDrawIndexed(cb,water_mesh.asset.indices,1,0,0,0);
            pc[29]=1.f;
        }
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
        vkCmdDrawIndexed(cb,water_mesh.asset.indices,1,0,0,0);
        if(state->water_stop>=0.f && !finishing){
            finishing=true;
            LOG("[water] finish F%.2f, first tail frame %.2f, origin %.2f %.2f %.2f\n",
                state->water_stop,state->water_frame,state->water_anchor[12],
                state->water_anchor[13],state->water_anchor[14]);
        }
        if(!(seen&(1u<<i))){
            seen|=1u<<i;
            LOG("[water] layer %u spawn %u F%.2f\n",layer->group-4020,i,state->water_frame);
        }
    }
}
static float iai_depth_alpha(const float *fade,const float *view){
    if(fade[3]<=0)return 1.f;
    float distance=hypotf(hypotf(view[0],view[1]),view[2]);
    if(distance<fade[0] || distance>=fade[3])return 0.f;
    if(distance<fade[1])return (distance-fade[0])/(fade[1]-fade[0]);
    if(distance>fade[2])return (fade[3]-distance)/(fade[3]-fade[2]);
    return 1.f;
}

static bool iai_enabled(const char *name){
    const char *value=getenv(name);
    return !value || strcmp(value,"0");
}

static void iai_draw_texture_bloom(VkCommandBuffer cb,const float *flash,float width,float height,float opacity){
    float glare[32];
    memcpy(glare,flash,sizeof glare);
    /* Broaden the actual flash texture. The game's bloom chain also receives
       this radiance when it processes the lit scene. */
    glare[16]=23.f;
    glare[27]*=opacity;
    glare[28]=width;glare[29]=height;
    for(unsigned k=0;k<4;++k){
        glare[k]*=glare[28];
        glare[4+k]*=glare[29];
    }
    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof glare,glare);
    vkCmdDraw(cb,6,1,0,0);
}

static void iai_draw_flash_bloom(VkCommandBuffer cb,const float *flash){
    iai_draw_texture_bloom(cb,flash,1.24f,2.05f,.36f);
}

static VkImageView iai_copy_scene(VkCommandBuffer cb){
    if(!iai_scene_fb || !iai_scene_color || dump_lv || dump_ly)return VK_NULL_HANDLE;
    TexBackend *src=pass_msaa?iai_scene_color->ms:iai_scene_color;
    if(!src || !src->image || src->width!=pass_w || src->height!=pass_h)return VK_NULL_HANDLE;
    TexBackend *dst=&iai_scene_copy;
    if(dst->image && (dst->width!=pass_w || dst->height!=pass_h || dst->format!=src->format)){
        vk_views_forget(dst);
        vk_defer_image(dst->image,dst->mem);
        *dst=(TexBackend){0};
    }
    bool new_image=!dst->image;
    if(new_image){
        VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,
            .format=src->format,.extent={pass_w,pass_h,1},.mipLevels=1,.arrayLayers=1,
            .samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,
            .usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT};
        VmaAllocationCreateInfo ai={.usage=VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
        if(vmaCreateImage(g_vk.vma,&ci,&ai,&dst->image,&dst->mem,NULL)!=VK_SUCCESS)return VK_NULL_HANDLE;
        dst->format=src->format;
        dst->width=pass_w;dst->height=pass_h;dst->depth=1;
        dst->layers=1;dst->levels=1;dst->samples=1;
        dst->aspect=VK_IMAGE_ASPECT_COLOR_BIT;dst->base_type=VK_IMAGE_VIEW_TYPE_2D;
    }
    vkCmdEndRenderPass(cb);
    if(new_image)vk_image_init_layout(cb,dst->image,dst->aspect);
    vk_full_barrier(cb);
    VkImageSubresourceLayers color={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    if(pass_msaa){
        VkImageMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,
            .oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
            .image=src->image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
        vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0,0,NULL,0,NULL,1,&barrier);
        VkImageResolve region={.srcSubresource=color,.dstSubresource=color,.extent={pass_w,pass_h,1}};
        vkCmdResolveImage(cb,src->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,dst->image,VK_IMAGE_LAYOUT_GENERAL,1,&region);
        barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barrier.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
        barrier.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             0,0,NULL,0,NULL,1,&barrier);
    }else{
        VkImageCopy region={.srcSubresource=color,.dstSubresource=color,.extent={pass_w,pass_h,1}};
        vkCmdCopyImage(cb,src->image,VK_IMAGE_LAYOUT_GENERAL,dst->image,VK_IMAGE_LAYOUT_GENERAL,1,&region);
    }
    vk_full_barrier(cb);
    VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass=pass_rp,.framebuffer=iai_scene_fb,.renderArea={{0,0},{pass_w,pass_h}}};
    vkCmdBeginRenderPass(cb,&begin,VK_SUBPASS_CONTENTS_INLINE);
    VkComponentMapping id={0};
    return vk_image_view(dst,VK_IMAGE_VIEW_TYPE_2D,dst->format,0,1,0,1,id,dst->aspect);
}

typedef struct { float pc[32],age,specular_power; unsigned group; } IaiRefraction;
typedef struct { size_t offset; const uint32_t *size; } IaiRefractionAtlas;

static float iai_sacred_charge_age(const IaiSacredChargeSnapshot *light,const IaiLayer *layer,bool on_blade){
    float birth=layer->delay;
    if(on_blade){
        float cycle=floorf((light->age+.005f-birth)/IAI_SACRED_CHARGE_PERIOD);
        if(cycle<0.f)return -1.f;
        birth+=cycle*IAI_SACRED_CHARGE_PERIOD;
        if(light->stop>=0.f && birth>=light->stop)return -1.f;
    }
    return light->age+.005f-birth;
}

static void iai_sacred_particle_position(float point[3],const float *key,const float *anchor,const float *blade);
static int iai_sacred_sheathe_cycle(float age,float stop);

static bool iai_refraction_packet(IaiRefraction *draw,const CamRecord *cam,const IaiLayer *layer,
                                  IaiRefractionAtlas atlas,const float *anchor,float age,float bias){
    if(age<0.f || age>=layer->life)return false;
    const float *key=layer->keys+24*(unsigned)age;
    if(key[3]<=0.f || key[0]<=0.f || key[5]<=0.f)return false;
    float view[16]={0};
    for(unsigned k=0;k<4;++k)
        view[12+k]=cam->view[12+k]+anchor[0]*cam->view[k]+
                   anchor[1]*cam->view[4+k]+anchor[2]*cam->view[8+k];
    if(view[14]>=0.f)return false;
    float opacity=key[23]*iai_depth_alpha(layer->depth_fade,view+12);
    if(opacity<=0.f)return false;
    float c=cosf(key[8]),s=sinf(key[8]);
    view[0]=key[0]*c;view[1]=key[0]*s;
    view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1.f;
    for(unsigned k=0;k<15;++k)view[k]*=bias;
    view[15]=1.f;
    *draw=(IaiRefraction){.age=age,.specular_power=key[2],.group=layer->group};
    float *pc=draw->pc;
    iai_mul(pc,view,cam->proj);
    pc[16]=1.f;pc[17]=atlas.offset/4;pc[18]=atlas.size[0];pc[19]=atlas.size[1];
    memcpy(pc+20,key+16,8*sizeof(float));
    pc[27]=opacity;pc[28]=key[3];
    if(layer->kind==4){
        pc[29]=1.f; /* The scene copy uses a single, unmirrored viewport. */
        pc[31]=2.f;
    }else{
        /* Type 1 uses view-space metres. Convert to GU units and project. */
        pc[29]=50.f*cam->proj[0];
        pc[30]=-50.f*cam->proj[5];
    }
    return true;
}

static bool iai_sacred_blade_refraction(IaiRefraction *draw,const CamRecord *cam,
                                       const IaiSacredChargeSnapshot *light,const IaiLayer *layer){
    float age=iai_sacred_charge_age(light,layer,true);
    if(age<0.f || age>=layer->life)return false;
    const float *key=layer->keys+24*(unsigned)age;
    float point[3];
    iai_sacred_particle_position(point,key,light->body,light->blade);
    IaiRefractionAtlas atlas={sacred_sheathe_tex_offset,sacred_sheathe_size};
    return iai_refraction_packet(draw,cam,layer,atlas,point,age,1.f);
}

static bool iai_harvest_wrist_optics(IaiRefraction *draw,const CamRecord *cam,
                                    const IaiHarvestCastSnapshot *cast,const IaiLayer *layer){
    float clock=cast->age+.005f,age=clock-layer->delay;
    if(age<0.f || age>=layer->life || cast->wrist_count<=layer->delay ||
       (cast->stop>=0.f && layer->delay>=cast->stop))return false;
    float point[3];
    memcpy(point,cast->wrist[layer->delay],sizeof point);
    if(layer->kind==4){
        const float *key=layer->keys+24*(unsigned)age;
        for(unsigned axis=0;axis<3;++axis)point[axis]+=key[12+axis];
        IaiRefractionAtlas atlas={harvest_cast_tex_offset,harvest_cast_size};
        return iai_refraction_packet(draw,cam,layer,atlas,point,age,1.f);
    }
    /* The first six frames taper the inherited motion. Afterwards the mark
       stays at its last world position while its own lifetime runs out. */
    unsigned last=(unsigned)fminf(clock,layer->delay+5.f);
    if(last>=cast->wrist_count)last=cast->wrist_count-1;
    for(unsigned at=layer->delay+1;at<=last;++at){
        float weight=1.f-(at-layer->delay)/6.f;
        for(unsigned axis=0;axis<3;++axis)
            point[axis]+=weight*(cast->wrist[at][axis]-cast->wrist[at-1][axis]);
    }
    IaiRefractionAtlas atlas={sacred_sheathe_tex_offset,sacred_sheathe_size};
    return iai_refraction_packet(draw,cam,layer,atlas,point,age,1.f);
}

enum { IAI_TRANSITION_OPTICS_MAX=1+IAI_SPIRIT_SLOTS+IAI_WEAPON_RIBBON_SLOTS+IAI_CUT_FLASH_SLOTS };
static unsigned iai_transition_optics(IaiRefraction *draws,const CamRecord *cam,const IaiSnapshot *state){
    unsigned count=0;
    if(iai_sacred_release_available()){
        IaiRefractionAtlas release_atlas={sacred_release_tex_offset,sacred_release_size};
        for(unsigned i=0;i<IAI_CUT_FLASH_SLOTS;++i){
            const IaiCutFlashSnapshot *flash=state->cut_flashes+i;
            if(!flash->serial || flash->epv<IAI_SACRED_RELEASE_FIRST || flash->epv>IAI_SACRED_RELEASE_LAST)continue;
            const IaiLayer *layer=sacred_release_layers+3*(flash->epv-IAI_SACRED_RELEASE_FIRST)+1;
            if(iai_refraction_packet(draws+count,cam,layer,release_atlas,flash->origin,flash->age,1.f))++count;
        }
    }
    if(!transition_optics_ready)return count;
    IaiRefractionAtlas atlas={foresight_tex_offset,foresight_size};
    const IaiLayer *tempered=foresight_layers+FORESIGHT_HARVEST_LAYERS;
    const IaiLayer *aiki=tempered+1;
    const IaiLayer *scroll=foresight_layers+FORESIGHT_TRANSITION_LAYERS;
    if(state->tempered_binding && iai_refraction_packet(draws,cam,tempered,atlas,
                                                       state->tempered_anchor,state->tempered_age,1.f))++count;
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
        const IaiSpiritSnapshot *effect=state->spirit+i;
        if(!effect->serial)continue;
        if(effect->epv==IAI_AIKI_SUCCESS_EPV){
            if(iai_refraction_packet(draws+count,cam,aiki,atlas,effect->position,effect->age,1.f))++count;
        }else if(effect->epv==IAI_SCROLL_LIGHT_EPV && scroll_optics_ready &&
                 (!effect->detached || scroll->delay<effect->detached-1)){
            if(iai_refraction_packet(draws+count,cam,scroll,atlas,effect->position,
                                     effect->age+.005f-scroll->delay,1.f))++count;
        }
    }
    if(weapon_optics_ready){
        const IaiLayer *shell=foresight_layers+FORESIGHT_SCROLL_LAYERS;
        for(unsigned i=0;i<IAI_WEAPON_RIBBON_SLOTS;++i){
            const IaiWeaponRibbonSnapshot *event=state->weapon_ribbons+i;
            if(!event->serial || (event->epv!=9000 && event->epv!=9001))continue;
            if(iai_refraction_packet(draws+count,cam,shell,atlas,event->blade+12,event->age+.005f-shell->delay,1.f)){
                draws[count].group=event->epv;
                ++count;
            }
        }
    }
    return count;
}

static void iai_draw_transition_specular(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    if(!iai_enabled("MHGU_IAI_BLOOM"))return;
    IaiRefraction draws[IAI_TRANSITION_OPTICS_MAX];
    unsigned count=iai_transition_optics(draws,cam,state);
    VkPipeline pipe=VK_NULL_HANDLE;
    for(unsigned i=0;i<count;++i){
        IaiRefraction *draw=draws+i;
        /* CutoutDi skips its specular term when SpecularPower is effectively zero. */
        if(draw->specular_power<=1e-6f)continue;
        if(!pipe){
            pipe=iai_pipeline(true);
            if(!pipe)return;
            vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe);
        }
        draw->pc[16]=13.f;
        draw->pc[28]=draw->specular_power;
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
                           0,sizeof draw->pc,draw->pc);
        vkCmdDraw(cb,6,1,0,0);
        if(draw->age<1.f)LOG("[iai optics] specular EPV %u age %.2f power %.2f\n",
                              draw->group,draw->age,draw->specular_power);
    }
}

static void iai_draw_refraction(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    if(!iai_refraction_layout || !iai_enabled("MHGU_IAI_DISTORTION"))return;
    const IaiLayer *catch=&foresight_layers[FORESIGHT_BASE_LAYERS];
    const IaiLayer *flash=catch+1;
    /* One parent can carry up to three blade particles per timeline cycle,
       and two overlapping Cog particles during the sheathe. */
    IaiRefraction draws[1+2*IAI_COUNTER_SLOTS+IAI_CUT_FLASH_SLOTS+6+2+3+IAI_TRANSITION_OPTICS_MAX];
    unsigned count=iai_transition_optics(draws,cam,state);
    IaiRefractionAtlas counter_atlas={foresight_tex_offset,foresight_size};
    if(foresight_specular_ready){
        if((state->visible&1u) && iai_enabled("MHGU_IAI_FLASH") &&
           iai_refraction_packet(draws+count,cam,flash,counter_atlas,state->neck+12,state->frame-18.f,.94f))++count;
        for(unsigned i=0;i<IAI_COUNTER_SLOTS;++i){
            const IaiCounterSnapshot *effect=state->counters+i;
            if(effect->catch_serial && iai_refraction_packet(draws+count,cam,catch,counter_atlas,
                                                             effect->origin,effect->catch_age,1.f))++count;
            if(effect->flash_serial && iai_refraction_packet(draws+count,cam,flash,counter_atlas,
                                                             effect->flash,effect->flash_age,1.f))++count;
        }
    }
    if(harvest_refraction_ready){
        const IaiLayer *touch=foresight_layers+FORESIGHT_SPECULAR_LAYERS;
        for(unsigned i=0;i<IAI_CUT_FLASH_SLOTS;++i){
            const IaiCutFlashSnapshot *hit=state->cut_flashes+i;
            if(hit->serial && hit->epv==touch->group &&
               iai_refraction_packet(draws+count,cam,touch,counter_atlas,hit->origin,hit->age,1.f))++count;
        }
    }
    if(iai_sacred_sheathe_available()){
        const IaiSacredChargeSnapshot *charge=&state->sacred_charge;
        if(charge->serial && iai_sacred_charge_available()){
            static uint32_t charge_tail_serial;
            unsigned first=count;
            for(unsigned i=0;i<sacred_charge_count && count<sizeof draws/sizeof *draws;++i){
                const IaiLayer *layer=sacred_charge_layers+i;
                if(layer->kind==SACRED_BLADE_REFRACTION && layer->group==1999+charge->tier &&
                   iai_sacred_blade_refraction(draws+count,cam,charge,layer))++count;
            }
            if(count>first && charge->stop>=0.f && charge_tail_serial!=charge->serial){
                charge_tail_serial=charge->serial;
                LOG("[sacred optics] blade tail EPV %u stop %.2f active %u\n",
                    1999+charge->tier,charge->stop,count-first);
            }
        }
        const IaiSacredSheatheSnapshot *sheathe=&state->sacred_sheathe_light;
        if(sheathe->serial && iai_enabled("MHGU_IAI_SACRED_SHEATHE_LIGHT")){
            static uint32_t sheathe_tail_serial;
            unsigned first=count;
            int cycle=iai_sacred_sheathe_cycle(sheathe->age,sheathe->stop);
            float born=sacred_sheathe_layers[0].delay;
            float period=sacred_sheathe_layers[1].delay-born;
            IaiRefractionAtlas atlas={sacred_sheathe_tex_offset,sacred_sheathe_size};
            for(int i=cycle>0?cycle-1:0;i<=cycle && count<sizeof draws/sizeof *draws;++i){
                const IaiLayer *layer=sacred_sheathe_layers+i%4;
                if(iai_refraction_packet(draws+count,cam,layer,atlas,sheathe->cog+12,
                                         sheathe->age-born-i*period,1.f))++count;
            }
            if(count>first && sheathe->stop>=0.f && sheathe_tail_serial!=sheathe->serial){
                sheathe_tail_serial=sheathe->serial;
                LOG("[sacred optics] Cog tail EPV 16000 stop %.2f active %u\n",sheathe->stop,count-first);
            }
        }
    }
    if(state->harvest_cast.serial){
        for(unsigned i=0;i<harvest_wrist_optics_count &&
                         count<sizeof draws/sizeof *draws;++i){
            if(iai_harvest_wrist_optics(draws+count,cam,&state->harvest_cast,harvest_wrist_optics_layers+i))++count;
        }
    }
    if(!count)return;
    VkPipeline pipe=iai_pipeline(2);
    VkDescriptorSet ds=pipe?vk_alloc_set(iai_refraction_set_layout):VK_NULL_HANDLE;
    if(!ds)return;
    VkImageView scene=iai_copy_scene(cb);
    if(!scene)return;
    VkDescriptorBufferInfo buf={iai_buffer,0,VK_WHOLE_SIZE};
    VkDescriptorImageInfo image={vk_default_sampler(true),scene,VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet writes[]={
        {.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=ds,.descriptorCount=1,
         .descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&buf},
        {.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=ds,.dstBinding=1,.descriptorCount=1,
         .descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&image}};
    vkUpdateDescriptorSets(g_vk.dev,2,writes,0,NULL);
    VkViewport vp={0,0,(float)pass_w,(float)pass_h,0,1};
    VkRect2D sc={{0,0},{pass_w,pass_h}};
    vkCmdSetViewport(cb,0,1,&vp);vkCmdSetScissor(cb,0,1,&sc);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe);
    vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,iai_refraction_layout,0,1,&ds,0,NULL);
    VkDeviceSize zero=0;
    vkCmdBindVertexBuffers(cb,0,1,&iai_buffer,&zero);
    for(unsigned i=0;i<count;++i){
        const IaiRefraction *draw=draws+i;
        vkCmdPushConstants(cb,iai_refraction_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
                           0,sizeof draw->pc,draw->pc);
        vkCmdDraw(cb,6,1,0,0);
        if(draw->age<1.f)LOG("[iai optics] refraction EPV %u age %.2f influence %.3f %ux%u samples %u type %u\n",
                             draw->group,draw->age,draw->pc[28],pass_w,pass_h,pass_samples,
                             draw->pc[31]==2.f?2u:1u);
    }
}

static bool iai_draw_slash_layer(VkCommandBuffer cb,const CamRecord *cam,const float *root_view,
                                 const IaiLayer *layer,float age,const IaiMesh *mesh,bool wrap_uv){
    age-=layer->delay;
    if(age<0 || age>=layer->life)return false;
    const float *key=layer->keys+24*(unsigned)age;
    bool flash=layer->kind==2;
    float view[16],pc[32]={0};
    if(flash){
        memset(view,0,sizeof view);
        float c=cosf(key[8]),s=sinf(key[8]);
        view[0]=key[0]*c;view[1]=key[0]*s;
        view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1;
        for(unsigned i=0;i<4;++i)
            view[12+i]=key[12]*root_view[i]+key[13]*root_view[4+i]+key[14]*root_view[8+i]+root_view[12+i];
    }else iai_mul(view,key,root_view);
    float opacity=key[23]*iai_depth_alpha(layer->depth_fade,view+12);
    if(opacity<=0)return false;
    iai_mul(pc,view,cam->proj);
    const IaiAssetHeader *asset=layer->kind?&mesh->asset:&iai_asset;
    pc[16]=flash?1:layer->kind?(wrap_uv?11:10):0;
    if(iai_is_spirit_mesh(layer->group))pc[16]=layer->kind?16:15;
    if(layer->group==14000)pc[16]=21.f;
    pc[17]=(layer->kind?mesh->tex:iai_tex_offset)/4;
    pc[18]=asset->width;pc[19]=asset->height;
    memcpy(pc+20,key+16,8*sizeof(float));
    pc[27]=opacity;
    if(pc[16]==15.f && spirit_halo_ready && cam->proj[0]!=0.f && cam->proj[5]!=0.f){
        /* Calibrated against the source 1080p horizontal and vertical arcs. */
        pc[16]=17.f;
        pc[28]=fabsf(cam->proj[5]/cam->proj[0]);
        pc[29]=30.f*fabsf(cam->proj[5]);
        pc[30]=.26f;
        vkCmdBindVertexBuffers(cb,0,1,&iai_buffer,&spirit_halo_mesh.vertex);
        vkCmdBindIndexBuffer(cb,iai_buffer,spirit_halo_mesh.face,VK_INDEX_TYPE_UINT16);
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
        vkCmdDrawIndexed(cb,spirit_halo_mesh.asset.indices,1,0,0,0);
        pc[16]=15.f;
    }
    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
    if(flash)vkCmdDraw(cb,6,1,0,0);
    else{
        VkDeviceSize vertex=layer->kind?mesh->vertex:0;
        vkCmdBindVertexBuffers(cb,0,1,&iai_buffer,&vertex);
        vkCmdBindIndexBuffer(cb,iai_buffer,layer->kind?mesh->face:iai_face_offset,VK_INDEX_TYPE_UINT16);
        vkCmdDrawIndexed(cb,asset->indices,1,0,0,0);
    }
    return true;
}

static void iai_body_glow(VkCommandBuffer cb,const CamRecord *cam,const float *center,
                           float width,float height,const float *color,float alpha,unsigned form){
    float view[16]={0},pc[32]={0};
    view[0]=width;view[5]=height;view[10]=1.f;
    memcpy(view+12,center,4*sizeof(float));
    iai_mul(pc,view,cam->proj);
    pc[16]=20.f;pc[22]=pc[23]=1.f;
    memcpy(pc+24,color,3*sizeof(float));
    pc[27]=alpha;pc[28]=(float)form;
    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
    vkCmdDraw(cb,6,1,0,0);
}

static bool iai_draw_light_quad(VkCommandBuffer cb,const CamRecord *cam,const float *center,
                                const IaiLayer *layer,float age,IaiRefractionAtlas atlas,
                                float anchor_height,bool plain_alpha){
    if(age<0.f || age>=layer->life)return false;
    const float *key=layer->keys+24*(unsigned)age;
    if(key[0]<=0.f || key[5]<=0.f)return false;
    float view[16]={0},pc[32]={0};
    for(unsigned k=0;k<4;++k)
        view[12+k]=center[k]+key[12]*cam->view[k]+(key[13]-anchor_height)*cam->view[4+k]+key[14]*cam->view[8+k];
    float alpha=key[23]*iai_depth_alpha(layer->depth_fade,view+12);
    if(view[14]>=0.f || alpha<=0.f)return false;
    float c=cosf(key[8]),s=sinf(key[8]);
    view[0]=key[0]*c;view[1]=key[0]*s;
    view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1.f;
    iai_mul(pc,view,cam->proj);
    if(layer->group==IAI_SCROLL_LIGHT_EPV && layer->entry==7)pc[16]=25.f;
    else if(layer->group==IAI_AIKI_SUCCESS_EPV)pc[16]=24.f;
    else pc[16]=plain_alpha?18.f:3.f;
    pc[17]=atlas.offset/4;
    pc[18]=atlas.size[0];pc[19]=atlas.size[1];
    memcpy(pc+20,key+16,8*sizeof(float));
    pc[27]=plain_alpha?sqrtf(alpha):alpha;
    if(layer->group==IAI_SACRED_RELEASE_LAST && layer->entry==0 && iai_enabled("MHGU_IAI_BLOOM"))
        iai_draw_texture_bloom(cb,pc,1.32f,1.32f,.45f);
    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
    vkCmdDraw(cb,6,1,0,0);
    return true;
}

static void iai_draw_scroll_light(VkCommandBuffer cb,const CamRecord *cam,
                                  const IaiSpiritSnapshot *effect,const IaiScrollTailSnapshot *tail,
                                  unsigned *seen){
    /* Fallback for samples built before the source atlas was added. */
    static const struct {
        float start,appear,life,width,height,color[3],gain;
    } lights[]={
        {IAI_SCROLL_LIGHT_START,0,30,184,176,{.30f,.93f,.94f},.48f},
        {48,0,16,288,34,{.48f,.98f,.99f},.76f},
        {50,0,6,194,168,{.32f,.77f,1.f},.72f},
        {IAI_SCROLL_LIGHT_CLOUD,8,38,216,218,{.32f,.94f,1.f},.30f},
    };
    const float *point=effect->position;
    float body[4];
    for(unsigned k=0;k<4;++k)
        body[k]=point[0]*cam->view[k]+point[1]*cam->view[4+k]+point[2]*cam->view[8+k]+cam->view[12+k];
    for(unsigned i=0;i<sizeof lights/sizeof *lights;++i){
        const typeof(lights[0]) *light=lights+i;
        float age=effect->age+.005f-light->start;
        if(age<0.f || age>=light->life || (effect->detached && light->start>=effect->detached-1))continue;
        float t=age/light->life;
        float scale=.76f+.48f*t;
        float alpha=light->gain*fminf(1.f,(age+1.f)/fmaxf(1.f,light->appear))*
            fminf(1.f,(light->life-age)/(light->life-light->appear));
        static const float core_fade[4]={0,0,2000,3000};
        static const float cloud_fade[4]={100,500,2000,4000};
        float center[4];
        memcpy(center,body,sizeof center);
        if(i==3 && tail->serial==effect->serial){
            /* Convert dist2's 0.5 source velocity like the other ribbon emitters. */
            float height=tail->anchor[1]+age*(50.f/60.f);
            for(unsigned k=0;k<4;++k)
                center[k]=tail->anchor[0]*cam->view[k]+height*cam->view[4+k]+
                    tail->anchor[2]*cam->view[8+k]+cam->view[12+k];
            if(!(*seen&16u) && effect->age+.005f>=IAI_SCROLL_TAIL_RELEASE){
                *seen|=16u;
                LOG("[scroll light] tail released age %.2f anchor %.2f %.2f %.2f Cog %.2f %.2f %.2f\n",
                    effect->age,tail->anchor[0],tail->anchor[1],tail->anchor[2],point[0],point[1],point[2]);
            }
            if(!(*seen&32u) && effect->age>=74.f){
                *seen|=32u;
                LOG("[scroll light] tail age %.2f anchor %.2f %.2f %.2f Cog %.2f %.2f %.2f\n",
                    effect->age,tail->anchor[0],tail->anchor[1],tail->anchor[2],point[0],point[1],point[2]);
            }
        }
        if(scroll_light_ready){
            IaiRefractionAtlas atlas={scroll_light_tex_offset,scroll_light_size};
            if(!iai_draw_light_quad(cb,cam,center,scroll_light_layers+i,age,atlas,10.f,i==2))continue;
        }else{
            if(i==2)alpha*=iai_depth_alpha(core_fade,center);
            if(i==3)alpha*=iai_depth_alpha(cloud_fade,center);
            if(alpha<=0.f)continue;
            iai_body_glow(cb,cam,center,light->width*scale,light->height*(i==1?1.f-.72f*t:scale),
                          light->color,alpha,i);
        }
        if(!(*seen&(1u<<i))){
            *seen|=1u<<i;
            LOG("[scroll light] layer %u age %.2f Cog %.2f %.2f %.2f\n",
                i,effect->age,point[0],point[1],point[2]);
        }
    }
}

static void iai_draw_aiki(VkCommandBuffer cb,const CamRecord *cam,
                          const IaiSpiritSnapshot *effect,unsigned *seen);

static void iai_draw_spirit(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    static uint32_t serials[IAI_SPIRIT_SLOTS];
    static unsigned seen_layers[IAI_SPIRIT_SLOTS];
    static bool detached[IAI_SPIRIT_SLOTS];
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
        const IaiSpiritSnapshot *effect=state->spirit+i;
        if(!effect->epv)continue;
        bool sacred=effect->epv>=550 && effect->epv<=553 && iai_sacred_available();
        bool water_cut=effect->epv==14000 && iai_water_cut_available();
        bool spirit=effect->epv<sizeof spirit_by_epv/sizeof *spirit_by_epv && spirit_by_epv[effect->epv];
        bool scroll=effect->epv==IAI_SCROLL_LIGHT_EPV;
        bool aiki=iai_aiki_lifetime(effect->epv)!=0;
        if(!sacred && !water_cut && !spirit && !scroll && !aiki)continue;
        if(serials[i]!=effect->serial){
            serials[i]=effect->serial;detached[i]=false;seen_layers[i]=0;
            if(spirit){
                const float *p=effect->position;
                LOG("[spirit] EPV %u start age %.2f origin %.2f %.2f %.2f\n",effect->epv,effect->age,p[0],p[1],p[2]);
            }
        }
        if(scroll){
            iai_draw_scroll_light(cb,cam,effect,&state->scroll_tails[i],&seen_layers[i]);
            continue;
        }
        if(aiki){
            iai_draw_aiki(cb,cam,effect,&seen_layers[i]);
            continue;
        }
        float sn=effect->sin_yaw,cs=effect->cos_yaw;
        const float *p=effect->position;
        float root[16]={cs,0,-sn,0, 0,1,0,0, sn,0,cs,0, p[0],p[1],p[2],1},root_view[16];
        iai_mul(root_view,root,cam->view);
        if(sacred){
            for(unsigned j=0;j<sizeof sacred_layers/sizeof *sacred_layers;++j){
                const IaiLayer *layer=sacred_layers+j;
                float stop=state->sacred_stop[i];
                if(layer->group!=effect->epv ||
                   (stop>=0.f && layer->delay>=stop) ||
                   !iai_draw_slash_layer(cb,cam,root_view,layer,effect->age,&sacred_mesh,true))continue;
                if(!(seen_layers[i]&(1u<<layer->kind))){
                    seen_layers[i]|=1u<<layer->kind;
                    LOG("[sacred] EPV %u layer %u age %.2f\n",effect->epv,layer->kind,effect->age);
                }
            }
        }else if(water_cut){
            if(iai_draw_slash_layer(cb,cam,root_view,&water_cut_layer,effect->age,&water_cut_mesh,true) &&
               !seen_layers[i]){
                seen_layers[i]=1;
                LOG("[water] counter cut age %.2f origin %.2f %.2f %.2f\n",effect->age,p[0],p[1],p[2]);
            }
        }else{
            iai_draw_slash_layer(cb,cam,root_view,spirit_by_epv[effect->epv],effect->age,&spirit_mesh,false);
        }
        if(effect->detached && !detached[i] && spirit){
            detached[i]=true;
            LOG("[spirit] EPV %u detached age %.2f origin %.2f %.2f %.2f\n",effect->epv,effect->age,p[0],p[1],p[2]);
        }
    }
}
static void iai_draw_tempered(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    static uint32_t owner,binding,seen;
    if(owner!=state->owner || binding!=state->tempered_binding){
        owner=state->owner;binding=state->tempered_binding;seen=0;
    }
    const float *point=state->tempered_anchor;
    float center[4];
    for(unsigned i=0;i<4;++i)
        center[i]=point[0]*cam->view[i]+point[1]*cam->view[4+i]+point[2]*cam->view[8+i]+cam->view[12+i];
    for(unsigned i=0;i<tempered_count;++i){
        const IaiLayer *layer=tempered_layers+i;
        float age=state->tempered_age-layer->delay;
        if(age<0 || age>=layer->life)continue;
        const float *key=layer->keys+24*(unsigned)age;
        float opacity=key[23]*iai_depth_alpha(layer->depth_fade,center);
        if(opacity<=0)continue;
        float view[16]={0},pc[32]={0};
        view[0]=key[0];view[5]=key[5];view[10]=1;
        memcpy(view+12,center,sizeof center);
        iai_mul(pc,view,cam->proj);
        pc[16]=1;pc[17]=tempered_tex_offset/4;
        pc[18]=tempered_size[0];pc[19]=tempered_size[1];
        memcpy(pc+20,key+16,8*sizeof(float));
        pc[27]=opacity;
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
        vkCmdDraw(cb,6,1,0,0);
        if(!(seen&(1u<<i))){
            seen|=1u<<i;
            LOG("[tempered] arm layer %u F%.2f at %.2f %.2f %.2f\n",layer->group,state->tempered_age+21.f,
                point[0],point[1],point[2]);
        }
    }
}
static bool iai_project_blade_glint(float *view,const float *axis,float length,float height){
    float planar=hypotf(axis[0],axis[1]);
    if(planar<.0001f)return false;
    /* Follow the blade through depth and contract the band when end-on. */
    float width=.12f*fminf(height,length*planar);
    for(unsigned k=0;k<3;++k)view[k]=length*axis[k];
    view[4]=-width*axis[1]/planar;
    view[5]=width*axis[0]/planar;
    return true;
}

static void iai_draw_sheathe(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    static struct { uint32_t serial,seen; bool world_tail; } observed[IAI_SHEATHE_SLOTS];
    for(unsigned i=0;i<IAI_SHEATHE_SLOTS;++i){
        const IaiSheatheSnapshot *effect=&state->sheathe[i];
        if(!effect->epv)continue;
        if(observed[i].serial!=effect->serial){
            observed[i].serial=effect->serial;observed[i].seen=0;observed[i].world_tail=false;
        }
        for(unsigned j=0;j<sizeof sheathe_layers/sizeof *sheathe_layers;++j){
            const IaiLayer *layer=sheathe_layers+j;
            if(layer->group!=effect->epv)continue;
            if(layer->kind==1 && effect->follow!=IAI_SHEATHE_FOLLOW &&
               !(effect->follow==IAI_SHEATHE_DRAIN && layer->delay==IAI_SHEATHE_STREAK_DELAY))continue;
            float age=effect->age-layer->delay+.005f;
            if(age<0 || age>=layer->life)continue;
            const float *key=layer->keys+24*(unsigned)age;
            if(key[0]<=0 || key[5]<=0 || key[23]<=0)continue;
            const float *blade=layer->kind==1?state->sheathe_pose:effect->origin;
            float point[3],view[16]={0},pc[32]={0};
            for(unsigned k=0;k<3;++k)
                point[k]=blade[12+k]+key[12]*blade[k]+key[13]*blade[4+k]+key[14]*blade[8+k];
            bool blade_glint=layer->group==IAI_SHEATHE_FIRST;
            if(blade_glint){
                float axis[3]={0.f};
                for(unsigned k=0;k<3;++k)
                    for(unsigned n=0;n<3;++n)axis[k]+=blade[8+n]*cam->view[4*n+k];
                if(!iai_project_blade_glint(view,axis,key[0],key[5]))continue;
            }else{
                /* The later lens streak stays horizontal as the sword turns. */
                float c=cosf(key[8]),s=sinf(key[8]);
                view[0]=key[0]*c;view[1]=key[0]*s;
                view[4]=-key[5]*s;view[5]=key[5]*c;
            }
            view[10]=1.f;
            for(unsigned k=0;k<4;++k)
                view[12+k]=point[0]*cam->view[k]+point[1]*cam->view[4+k]+point[2]*cam->view[8+k]+cam->view[12+k];
            view[12]+=key[6]*view[0]+key[7]*view[4];
            view[13]+=key[6]*view[1]+key[7]*view[5];
            if(blade_glint){
                /* Put the light just above the blade surface at the same screen position. */
                for(unsigned k=0;k<15;++k)view[k]*=.995f;
            }
            iai_mul(pc,view,cam->proj);
            pc[16]=blade_glint?3.f:1.f;pc[17]=sheathe_tex_offset/4;pc[18]=sheathe_size[0];pc[19]=sheathe_size[1];
            memcpy(pc+20,key+16,8*sizeof(float));
            if(blade_glint){
                /* Match the pale edge in the early reference once the alpha
                   cutout and much smaller blade footprint are applied. */
                float peak=fmaxf(pc[24],fmaxf(pc[25],pc[26]));
                for(unsigned k=24;k<27;++k)pc[k]=(.35f*pc[k]+.65f*peak)*.816496581f;
            }
            vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
            vkCmdDraw(cb,6,1,0,0);
            if(!(observed[i].seen&(1u<<j))){
                observed[i].seen|=1u<<j;
                LOG("[sheathe] EPV %u layer %u F%u age %.2f %s %.2f %.2f %.2f\n",effect->epv,layer->entry,
                    effect->frame,effect->age,layer->kind==1?"blade":"world",point[0],point[1],point[2]);
            }
            if(layer->kind==2 && effect->follow!=IAI_SHEATHE_FOLLOW && !observed[i].world_tail){
                observed[i].world_tail=true;
                LOG("[sheathe] world tail after release age %.2f at %.2f %.2f %.2f\n",effect->age,point[0],point[1],point[2]);
            }
        }
    }
}

typedef struct { float pos[3],birth; } IaiPoint;
typedef struct { IaiPoint points[64],head; unsigned count; int sampled; } IaiTrail;
typedef struct { float origin[3],last_anchor[3],last_age; bool valid; } IaiEmitter;
static IaiTrail iai_trails[64];
static IaiEmitter iai_emitters[64];
typedef struct {
    uint32_t serial;
    uint64_t seen,tail_seen;
    IaiTrail trails[64];
    IaiEmitter emitters[64];
} IaiChargeRender;
static IaiChargeRender shared_charge_runs[1+IAI_SHARED_CHARGE_TAILS];

/* Store cross-sections of the observed blade, so a change of wrist parent
   never reparents the geometry already left in the scene. */
typedef struct { float edge[2][3],birth; bool connected; } BladeSection;
typedef struct { BladeSection section[24]; unsigned count; } BladeStrip;
typedef struct {
    uint32_t owner,area,binding,phase;
    uint64_t present;
    float clock,last_frame;
    bool swinging;
    BladeStrip cut[2];
} BladeTrail;
static BladeTrail sakura,helm;

static bool blade_pending(const BladeTrail *trail){
    return trail->cut[0].count || trail->cut[1].count;
}

static float iai_distance(const float a[3],const float b[3]){
    return hypotf(hypotf(a[0]-b[0],a[1]-b[1]),a[2]-b[2]);
}

static void iai_draw_wire(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    float view[2][3],pc[32]={0};
    for(unsigned end=0;end<2;++end){
        for(unsigned k=0;k<3;++k){
            view[end][k]=cam->view[12+k];
            for(unsigned m=0;m<3;++m)view[end][k]+=state->wire[end][m]*cam->view[4*m+k];
        }
    }
    float dx=view[1][0]-view[0][0],dy=view[1][1]-view[0][1];
    float size=hypotf(dx,dy);
    if(size<.01f)return;
    for(unsigned end=0;end<2;++end){
        for(unsigned side=0;side<2;++side){
            float width=(side?3.3f:-3.3f)/size;
            float x=view[end][0]-dy*width,y=view[end][1]+dx*width,z=view[end][2];
            for(unsigned k=0;k<4;++k)
                pc[end*8+side*4+k]=cam->proj[k]*x+cam->proj[4+k]*y+cam->proj[8+k]*z+cam->proj[12+k];
        }
    }
    pc[16]=8.f; pc[22]=pc[23]=1.f;
    pc[24]=pc[28]=.73f; pc[25]=pc[29]=1.05f; pc[26]=pc[30]=.95f;
    pc[27]=pc[31]=state->wire_alpha;
    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
    vkCmdDraw(cb,6,1,0,0);
}

static void iai_draw_harvest_cast(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    const IaiHarvestCastSnapshot *cast=&state->harvest_cast;
    static uint32_t serial;
    static uint64_t seen;
    if(serial!=cast->serial){serial=cast->serial;seen=0;}
    float clock=cast->age+.005f;
    for(unsigned i=0;i<harvest_cast_count;++i){
        const IaiLayer *layer=harvest_cast_layers+i;
        float age=clock-layer->delay;
        if(age<0.f || age>=layer->life || (cast->stop>=0.f && layer->delay>=cast->stop))continue;
        bool field=layer->kind>=HARVEST_FIELD_WAVE;
        float point[3];
        memcpy(point,state->field_center,sizeof point);
        if(field){
            if(!iai_harvest_field_available() || !cast->cog_count)continue;
            unsigned attached=(unsigned)fminf(age,layer->release);
            if(attached>=cast->cog_count)attached=cast->cog_count-1;
            for(unsigned k=0;k<3;++k)point[k]+=layer->inherit*(cast->cog[attached][k]-cast->cog[0][k]);
        }else if(layer->kind!=HARVEST_ROOT_QUAD){
            if(cast->wrist_count<=layer->delay)continue;
            const float *born=cast->wrist[layer->delay];
            unsigned attached=(unsigned)fminf(clock,layer->delay+layer->release);
            if(attached>=cast->wrist_count)attached=cast->wrist_count-1;
            const float *wrist=cast->wrist[attached];
            for(unsigned k=0;k<3;++k){
                if(layer->kind==HARVEST_PRECAST_MESH)point[k]+=layer->inherit*(wrist[k]-point[k]);
                else point[k]=born[k]+layer->inherit*(wrist[k]-born[k]);
            }
        }
        bool drawn=false;
        const float *key=layer->keys+25*(unsigned)age;
        if(layer->kind>=HARVEST_PRECAST_MESH){
            float sn=field?0.f:cast->sin_yaw,cs=field?1.f:cast->cos_yaw;
            float root[16]={cs,0,-sn,0, 0,1,0,0, sn,0,cs,0, point[0],point[1],point[2],1};
            float root_view[16],view[16],pc[32]={0};
            iai_mul(root_view,root,cam->view);
            iai_mul(view,key,root_view);
            float opacity=key[23]*iai_depth_alpha(layer->depth_fade,view+12);
            if(opacity<=0.f)continue;
            iai_mul(pc,view,cam->proj);
            const IaiMesh *meshes[]={&harvest_precast_mesh,&harvest_wrist_mesh,&harvest_field_wave,&harvest_field_swirl};
            const IaiMesh *mesh=meshes[layer->kind-HARVEST_PRECAST_MESH];
            vkCmdBindVertexBuffers(cb,0,1,&iai_buffer,&mesh->vertex);
            vkCmdBindIndexBuffer(cb,iai_buffer,mesh->face,VK_INDEX_TYPE_UINT16);
            pc[16]=12.f;pc[17]=mesh->tex/4;
            pc[18]=mesh->asset.width;pc[19]=mesh->asset.height;
            memcpy(pc+20,key+16,8*sizeof(float));
            pc[27]=opacity;pc[28]=key[24];
            vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
            vkCmdDrawIndexed(cb,mesh->asset.indices,1,0,0,0);
            drawn=true;
        }else{
            float view[16]={0},pc[32]={0};
            for(unsigned k=0;k<3;++k)point[k]+=key[12+k];
            for(unsigned k=0;k<4;++k)
                view[12+k]=cam->view[12+k]+point[0]*cam->view[k]+point[1]*cam->view[4+k]+point[2]*cam->view[8+k];
            float fade=iai_depth_alpha(layer->depth_fade,view+12);
            if(fade*key[23]<=0.f || key[0]<=0.f || key[5]<=0.f)continue;
            float c=cosf(key[8]),s=sinf(key[8]);
            view[0]=key[0]*c;view[1]=key[0]*s;view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1.f;
            iai_mul(pc,view,cam->proj);
            pc[16]=1.f;pc[17]=harvest_cast_tex_offset/4;
            pc[18]=harvest_cast_size[0];pc[19]=harvest_cast_size[1];
            memcpy(pc+20,key+16,8*sizeof(float));
            pc[27]*=fade;
            vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
            vkCmdDraw(cb,6,1,0,0);
            drawn=true;
        }
        uint64_t bit=UINT64_C(1)<<i;
        if(drawn && !(seen&bit)){
            seen|=bit;
            LOG("[harvest cast] emitter %u born %u age %.2f anchor %.2f %.2f %.2f\n",
                layer->entry,layer->delay,age,point[0],point[1],point[2]);
        }
    }
}

static void iai_draw_harvest_wrist_highlight(VkCommandBuffer cb,const CamRecord *cam,
                                           const IaiHarvestCastSnapshot *cast){
    if(!harvest_wrist_optics_count || !iai_enabled("MHGU_IAI_BLOOM"))return;
    VkPipeline pipe=VK_NULL_HANDLE;
    static uint32_t serial,seen;
    if(serial!=cast->serial){serial=cast->serial;seen=0;}
    for(unsigned i=0;i<harvest_wrist_optics_count;++i){
        const IaiLayer *layer=harvest_wrist_optics_layers+i;
        if(layer->kind==4)continue;
        IaiRefraction particle;
        if(!iai_harvest_wrist_optics(&particle,cam,cast,layer))continue;
        if(!pipe){
            pipe=iai_pipeline(true);
            if(!pipe)return;
            vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe);
        }
        particle.pc[16]=13.f;
        particle.pc[28]=layer->keys[24*(unsigned)particle.age+2];
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
                           0,sizeof particle.pc,particle.pc);
        vkCmdDraw(cb,6,1,0,0);
        if(!(seen&(1u<<i))){
            seen|=1u<<i;
            LOG("[harvest optics] EPV 3010 wrist serial %u birth %u age %.2f stop %.2f\n",
                cast->serial,layer->delay,particle.age,cast->stop);
        }
    }
}

static void iai_draw_field(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    static uint32_t owner,serial,seen,warning;
    if(owner!=state->owner || serial!=state->field_serial){
        owner=state->owner; serial=state->field_serial; seen=0; warning=0;
    }
    if(warning!=state->field_warning){
        warning=state->field_warning;
        LOG("[harvest] perimeter warning %u cast %u\n",warning,serial);
    }
    float camera[16];
    iai_mul(camera,cam->view,cam->proj);
    for(unsigned layer=0;layer<3;++layer){
        const IaiFieldBand *band=state->field+layer;
        if(!band->passes)continue;
        float clip[IAI_FIELD_SECTORS][IAI_FIELD_ROWS][4];
        for(unsigned i=0;i<IAI_FIELD_SECTORS;++i){
            float angle=6.2831853f*i/IAI_FIELD_SECTORS;
            float sn=sinf(angle),cs=cosf(angle);
            for(unsigned j=0;j<IAI_FIELD_ROWS;++j){
                if(!(band->valid[i]&(1u<<j)))continue;
                float radius=band->inner+(band->outer-band->inner)*j/(IAI_FIELD_ROWS-1);
                float x=state->field_center[0]+radius*sn;
                float y=band->height[i][j];
                float z=state->field_center[2]+radius*cs;
                for(unsigned k=0;k<4;++k)
                    clip[i][j][k]=camera[k]*x+camera[4+k]*y+camera[8+k]*z+camera[12+k];
            }
        }
        for(unsigned i=0;i<IAI_FIELD_SECTORS;++i){
            unsigned next=(i+1)%IAI_FIELD_SECTORS;
            unsigned valid=band->valid[i]&band->valid[next];
            for(unsigned j=0;j<IAI_FIELD_ROWS-1;++j){
                if((valid&(3u<<j))!=(3u<<j))continue;
                if(!(seen&(1u<<layer))){
                    LOG("[harvest] band %u cast %u origin %.2f %.2f %.2f\n",
                        layer,serial,state->field_center[0],state->field_center[1],state->field_center[2]);
                    seen|=1u<<layer;
                }
                float pc[32]={0};
                memcpy(pc,clip[i][j],8*sizeof(float));
                memcpy(pc+8,clip[next][j],8*sizeof(float));
                pc[16]=7.f; pc[17]=iai_field_offset/4+layer*128*8;
                pc[18]=128; pc[19]=8;
                pc[21]=j/(float)(IAI_FIELD_ROWS-1); pc[22]=1.f/IAI_FIELD_SECTORS;
                pc[23]=1.f/(IAI_FIELD_ROWS-1);
                pc[24]=pc[25]=pc[26]=1.4f;
                if(layer==1 && warning){pc[24]=3.5f;pc[25]=.39f;pc[26]=.43f;}
                for(unsigned pass=0;pass<band->passes && pass<3;++pass){
                    pc[20]=i/(float)IAI_FIELD_SECTORS+band->shift[pass];
                    pc[27]=band->alpha[pass];
                    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
                    vkCmdDraw(cb,6,1,0,0);
                }
            }
        }
    }
}

static void blade_segment(VkCommandBuffer cb,const float camera[16],const BladeSection *before,
                          const BladeSection *after,float clock,float life,bool diving){
    float pc[32]={0};
    pc[16]=6.f;
    pc[22]=pc[23]=1.f;
    const BladeSection *ends[2]={before,after};
    for(unsigned end=0;end<2;end++){
        const BladeSection *section=ends[end];
        for(unsigned side=0;side<2;side++){
            float pos[3];
            for(unsigned k=0;k<3;k++){
                /* Sakura's bright edge occupies the outer half of the sampled
                   blade span. Keep full-width samples for handoff detection. */
                float tip=section->edge[1][k];
                pos[k]=tip+(section->edge[side][k]-tip)*(diving?1.f:.5f);
            }
            for(unsigned k=0;k<4;k++)pc[end*8+side*4+k]=
                camera[k]*pos[0]+camera[4+k]*pos[1]+camera[8+k]*pos[2]+camera[12+k];
        }
        float *tint=pc+24+end*4;
        float fade=fmaxf(0.f,1.f-(clock-section->birth)/life);
        tint[0]=.82f; tint[1]=diving?.74f:.87f; tint[2]=diving?.77f:.86f;
        tint[3]=.65f*fade*fade;
    }
    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
    vkCmdDraw(cb,6,1,0,0);
}

static unsigned sakura_sweep(BladeSection middle[11],const BladeSection *from,const BladeSection *to){
    if(to->birth-from->birth>2.01f)return 0;
    /* Recover the weapon pivot from the two sampled positions at 85 and
       185 GU along the posed blade. A wrist turn moves the tip much more
       than the grip. An attachment jump moves both. */
    float base[2][3],axis[2][3],span[2];
    const BladeSection *ends[2]={from,to};
    for(unsigned end=0;end<2;++end){
        const BladeSection *s=ends[end];
        span[end]=iai_distance(s->edge[0],s->edge[1]);
        if(span[end]<.001f)return 0;
        for(unsigned k=0;k<3;++k){
            float d=s->edge[1][k]-s->edge[0][k];
            base[end][k]=s->edge[0][k]-.85f*d;
            axis[end][k]=d/span[end];
        }
    }
    if(iai_distance(base[0],base[1])>130.f)return 0;
    float dot=0.f;
    for(unsigned k=0;k<3;++k)dot+=axis[0][k]*axis[1][k];
    if(!isfinite(dot) || dot<=-.9995f)return 0;
    if(dot>=.9659258f)return 1;
    float angle=acosf(dot),sin_angle=sinf(angle);
    unsigned segments=(unsigned)ceilf(angle/.26179939f); /* At most 15 degrees per segment. */
    for(unsigned i=1;i<segments;++i){
        BladeSection *s=middle+i-1;
        float t=(float)i/segments;
        float a=sinf((1.f-t)*angle)/sin_angle,b=sinf(t*angle)/sin_angle;
        float width=span[0]+t*(span[1]-span[0]);
        s->birth=from->birth+t*(to->birth-from->birth);
        for(unsigned k=0;k<3;++k){
            float grip=base[0][k]+t*(base[1][k]-base[0][k]);
            float edge=width*(a*axis[0][k]+b*axis[1][k]);
            s->edge[0][k]=grip+.85f*edge;
            s->edge[1][k]=grip+1.85f*edge;
        }
    }
    return segments;
}

static void blade_draw(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state,BladeTrail *trail){
    bool diving=trail==&helm;
    const char *move=diving?"helm":"sakura";
    bool trace=getenv(diving?"MHGU_IAI_HELM_TRACE":"MHGU_IAI_SAKURA_TRACE")!=NULL;
    uint32_t binding=diving?state->helm_binding:state->sakura_binding;
    uint32_t phase=diving?state->helm_phase:0;
    const float life=diving?12.f:6.f;
    if(trail->owner!=state->owner || trail->area!=state->area ||
       (binding && trail->binding!=binding)){
        memset(trail,0,sizeof *trail);
        trail->owner=state->owner;
        trail->area=state->area;
        trail->binding=binding;
        trail->present=g_present_count;
        trail->last_frame=-1.f;
    }
    bool active=binding!=0;
    bool had_points=blade_pending(trail);
    bool was_swinging=trail->swinging;
    bool stopped=!active && was_swinging && had_points;
    float frame=state->blade_frame;
    bool same_phase=active && was_swinging && phase==trail->phase;
    float steps=(float)(g_present_count-trail->present);
    trail->clock+=fmaxf(0.f,same_phase?frame-trail->last_frame:steps*state->clock);
    trail->present=g_present_count;
    bool new_frame=active && (!same_phase || (int)frame!=(int)trail->last_frame);
    if(active)trail->last_frame=frame;
    trail->phase=phase;
    trail->swinging=active;
    float camera[16];
    iai_mul(camera,cam->view,cam->proj);
    unsigned drawn_segments=0;
    for(unsigned cut=0;cut<(diving?1u:2u);cut++){
        BladeStrip *strip=&trail->cut[cut];
        unsigned expired=0;
        while(expired<strip->count && trail->clock-strip->section[expired].birth>=life)expired++;
        if(expired){
            strip->count-=expired;
            memmove(strip->section,strip->section+expired,strip->count*sizeof strip->section[0]);
        }
        /* RCOL rows 39/40 of MOT140 own these two sweep windows. */
        if(new_frame && (diving || (frame>=(cut?28.f:0.f) && frame<(cut?45.f:20.f)))){
            if(strip->count==24){
                memmove(strip->section,strip->section+1,23*sizeof strip->section[0]);
                strip->count--;
            }
            BladeSection *edge=&strip->section[strip->count++];
            for(unsigned k=0;k<3;k++){
                edge->edge[0][k]=state->blade[12+k]+(diving?125.f:85.f)*state->blade[8+k];
                edge->edge[1][k]=state->blade[12+k]+185.f*state->blade[8+k];
            }
            edge->birth=trail->clock;
            edge->connected=was_swinging;
            if(strip->count==1 || trace)
                LOG("[%s] cut %u F%.2f point %.2f %.2f %.2f tip %.2f %.2f %.2f\n",
                    move,cut+1,frame,edge->edge[0][0],edge->edge[0][1],edge->edge[0][2],
                    edge->edge[1][0],edge->edge[1][1],edge->edge[1][2]);
        }
        for(unsigned i=1;i<strip->count;i++){
            const BladeSection *before=&strip->section[i-1],*after=&strip->section[i];
            if(!after->connected)continue;
            BladeSection middle[11];
            unsigned segments=1;
            if(!diving && iai_distance(before->edge[0],after->edge[0])>130.f &&
               iai_distance(before->edge[1],after->edge[1])>220.f){
                segments=sakura_sweep(middle,before,after);
                if(new_frame && i+1==strip->count && trace)
                    LOG("[sakura] cut %u F%.2f fast sweep segments %u\n",cut+1,frame,segments);
            }
            for(unsigned j=0;j<segments;++j){
                const BladeSection *next=j+1<segments?middle+j:after;
                blade_segment(cb,camera,before,next,trail->clock,life,diving);
                before=next;
            }
            drawn_segments+=segments;
        }
    }
    if(trace && stopped)
        LOG("[%s] trail stopped F%.2f clock %.2f segments %u\n",move,trail->last_frame,trail->clock,drawn_segments);
    if(trace && had_points && !blade_pending(trail))
        LOG("[%s] trail expired clock %.2f\n",move,trail->clock);
}

/* Adjacent segments share the same two corners at each turn. */
static void iai_ribbon(VkCommandBuffer cb,const CamRecord *cam,IaiTrail *trail,const float *key,
                       bool emitting,float clock,float life,float pc[32],bool tapered,const uint32_t *valid){
    unsigned count=trail->count;
    if(!count)return;
    if((emitting || clock-trail->head.birth<life) &&
       iai_distance(trail->points[count-1].pos,trail->head.pos)>.01f)count++;
    if(count<2)return;
    float view[65][3], distance[65]={0}, corners[65][2][4];
    for(unsigned j=0;j<count;j++){
        const IaiPoint *pt=j<trail->count?&trail->points[j]:&trail->head;
        for(unsigned k=0;k<3;k++){
            view[j][k]=cam->view[12+k];
            for(unsigned m=0;m<3;m++)view[j][k]+=pt->pos[m]*cam->view[4*m+k];
        }
        if(j)distance[j]=distance[j-1]+iai_distance(view[j-1],view[j]);
    }
    if(distance[count-1]<.01f)return;
    for(unsigned j=0;j<count;j++){
        const float *before=view[j?j-1:j],*after=view[j+1<count?j+1:j];
        float dx=after[0]-before[0],dy=after[1]-before[1];
        float span=hypotf(dx,dy),half_width=.5f*key[5]/fmaxf(.01f,span);
        if(tapered){
            float along=1.f-distance[j]/distance[count-1];
            float blend=fminf(1.f,along/fmaxf(.001f,key[9]));
            half_width*=key[0]+(key[15]-key[0])*blend;
        }
        for(unsigned side=0;side<2;side++){
            float sign=side?1.f:-1.f;
            float x=view[j][0]-sign*dy*half_width,y=view[j][1]+sign*dx*half_width;
            for(unsigned k=0;k<4;k++)corners[j][side][k]=
                x*cam->proj[k]+y*cam->proj[4+k]+view[j][2]*cam->proj[8+k]+cam->proj[12+k];
        }
    }
    for(unsigned j=1;j<count;j++){
        if(valid && (!(valid[(j-1)/32]&(1u<<((j-1)%32))) || !(valid[j/32]&(1u<<(j%32)))))continue;
        memcpy(pc,corners[j-1],sizeof corners[0]);
        memcpy(pc+8,corners[j],sizeof corners[0]);
        float uv0=distance[j-1]/distance[count-1],uv1=distance[j]/distance[count-1];
        memcpy(pc+20,key+16,4*sizeof(float));
        pc[20]+=pc[22]*uv0;pc[22]*=uv1-uv0;
        const float end[4]={key[6],key[7],key[10],key[11]};
        for(unsigned vertex=0;vertex<2;vertex++){
            unsigned index=j-1+vertex;
            const IaiPoint *pt=index<trail->count?&trail->points[index]:&trail->head;
            float age=clock-pt->birth;
            float fade=fmaxf(0.f,1.f-age/life);
            float along=1.f-distance[index]/distance[count-1];
            float mix=fminf(1.f,along/fmaxf(.001f,key[9]));
            for(unsigned k=0;k<4;k++)pc[24+vertex*4+k]=key[1+k]+(end[k]-key[1+k])*mix;
            pc[27+vertex*4]*=fade*key[23];
        }
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,128,pc);
        vkCmdDraw(cb,6,1,0,0);
    }
}

static void iai_draw_aiki(VkCommandBuffer cb,const CamRecord *cam,
                          const IaiSpiritSnapshot *effect,unsigned *seen){
    const float *point=effect->position;
    float center[4];
    for(unsigned k=0;k<4;++k)
        center[k]=point[0]*cam->view[k]+point[1]*cam->view[4+k]+point[2]*cam->view[8+k]+cam->view[12+k];
    static const float depth_fade[4]={100,300,2000,3000};
    float distance_alpha=iai_depth_alpha(depth_fade,center);
    if(distance_alpha<=0.f)return;
    const float age=effect->age;
    if(effect->epv==IAI_AIKI_SUCCESS_EPV){
        if(age>=IAI_AIKI_SUCCESS_LIGHT_LIFE)return;
        if(aiki_success_ready){
            bool visible=false;
            IaiRefractionAtlas atlas={aiki_success_tex_offset,aiki_success_size};
            for(unsigned i=0;i<sizeof aiki_success_layers/sizeof *aiki_success_layers;++i){
                const IaiLayer *layer=aiki_success_layers+i;
                if(!iai_draw_light_quad(cb,cam,center,layer,age,atlas,0.f,false))continue;
                visible=true;
                if(!(*seen&(2u<<i))){
                    *seen|=2u<<i;
                    LOG("[aiki] source light layer %u age %.2f\n",layer->entry,age);
                }
            }
            if(!visible)return;
        }else{
            static const float streak[3]={.18f,.44f,1.f},core[3]={.35f,.63f,1.f};
            float scale=1.f-.10f*age;
            iai_body_glow(cb,cam,center,470.f+112.f*age,56.f*scale,streak,.76f*distance_alpha,4);
            iai_body_glow(cb,cam,center,150.f*scale,142.f*scale,core,.96f*distance_alpha,2);
        }
        if(!(*seen&1u)){
            LOG("[aiki] success age %.2f Cog %.2f %.2f %.2f\n",age,point[0],point[1],point[2]);
            *seen|=1u;
        }
        return;
    }
    if(age<=0.f)return;
    for(unsigned i=0;i<8;++i){
        /* 0502 entry 4 launches eight strands from Cog with a .5 m radius,
         * 4–20 frames of hold, and 8 frames of fade. */
        const float spread=((i*5+effect->serial)%8)/7.f;
        const float end=4.f+16.f*spread;
        const float fade=fminf(1.f,(end+8.f-age)/8.f);
        if(fade<=0.f)continue;
        const float jitter=2.f*spread-1.f;
        const float span=fminf(age,4.f*fade);
        IaiTrail trail={.count=5};
        for(unsigned j=0;j<trail.count;++j){
            float sample=age-(4-j)*span*.25f;
            float falloff=(1.f-powf(.98f,sample))/.02f;
            float radius=50.f+(2.f+jitter)*(100.f/60.f)*(1.f-powf(.96f,sample))/.04f;
            float angle=.785398163f*i+(.03490659f+.01745329f*jitter)*falloff;
            trail.points[j]=(IaiPoint){.pos={
                point[0]+radius*sinf(angle),
                point[1]+(2.f+jitter)*(100.f/60.f)*falloff,
                point[2]+radius*cosf(angle)},.birth=sample};
        }
        trail.head=trail.points[trail.count-1];
        float key[24]={0},pc[32]={0};
        key[0]=1.f;key[1]=.33f;key[2]=.52f;key[3]=1.f;key[4]=1.f;
        key[5]=8.f;key[6]=.15f;key[7]=.27f;key[9]=1.f;key[10]=1.f;key[15]=.12f;
        key[18]=key[19]=1.f;key[23]=.72f*distance_alpha*fade;
        pc[16]=8.f;
        iai_ribbon(cb,cam,&trail,key,true,age,8.f,pc,true,NULL);
        if(!(*seen&(1u<<i))){
            *seen|=1u<<i;
            LOG("[aiki] ready strand %u age %.2f Cog %.2f %.2f %.2f\n",i,age,point[0],point[1],point[2]);
        }
    }
}

static void iai_draw_harvest_perimeter(VkCommandBuffer cb,CamRecord *cam,const IaiSnapshot *state){
    const IaiHarvestPerimeterSnapshot *r=&state->harvest_perimeter;
    const unsigned life=harvest_perimeter_appear+harvest_perimeter_hold+harvest_perimeter_fade;
    if(r->count<2 || r->count>IAI_HARVEST_PERIMETER_POINTS || r->age<=0.f || r->age>=life)return;
    IaiTrail trail={.count=r->count};
    for(unsigned i=0;i<r->count;++i){
        memcpy(trail.points[i].pos,r->points[i],sizeof trail.points[i].pos);
        trail.points[i].birth=i+1==r->count?r->age:(float)i;
    }
    trail.head=trail.points[r->count-1];
    float view[3];
    for(unsigned k=0;k<3;++k)
        view[k]=cam->view[12+k]+cam->view[k]*trail.head.pos[0]+cam->view[4+k]*trail.head.pos[1]+cam->view[8+k]*trail.head.pos[2];
    float key[24];
    memcpy(key,harvest_perimeter_style,sizeof key);
    float alpha=fminf(1.f,fminf(r->age/harvest_perimeter_appear,(life-r->age)/harvest_perimeter_fade));
    key[23]*=alpha*iai_depth_alpha(harvest_perimeter_depth,view);
    if(key[23]<=0.f)return;
    float pc[32]={0};
    pc[16]=5.f;pc[17]=harvest_perimeter_tex_offset/4;pc[18]=harvest_perimeter_size[0];pc[19]=harvest_perimeter_size[1];
    iai_ribbon(cb,cam,&trail,key,true,r->age,life,pc,true,r->valid);
    static uint32_t owner,serial;
    if(owner!=state->owner || serial!=state->field_serial){
        for(unsigned i=1;i<r->count;++i){
            if(!(r->valid[(i-1)/32]&(1u<<((i-1)%32))) || !(r->valid[i/32]&(1u<<(i%32))))continue;
            owner=state->owner;serial=state->field_serial;
            LOG("[harvest] perimeter ribbon cast %u born %u first draw %.2f head %.2f %.2f %.2f\n",
                serial,harvest_perimeter_birth,r->age+harvest_perimeter_birth,
                trail.head.pos[0],trail.head.pos[1],trail.head.pos[2]);
            break;
        }
    }
}

static void iai_record_ribbon(IaiTrail *trail,const float *point,float clock,int frame,float spacing){
    if(trail->count && trail->sampled==frame)return;
    memcpy(trail->head.pos,point,sizeof trail->head.pos);
    trail->head.birth=clock;
    if(!trail->count || iai_distance(point,trail->points[trail->count-1].pos)>=spacing){
        if(trail->count==64){
            memmove(trail->points,trail->points+1,63*sizeof(IaiPoint));
            --trail->count;
        }
        trail->points[trail->count++]=trail->head;
    }
    trail->sampled=frame;
}

static void iai_clip_ribbon(IaiTrail *trail,float length){
    float covered=0.f;
    for(unsigned i=trail->count;i>1;--i){
        unsigned first=i-2;
        IaiPoint *older=trail->points+first;
        const IaiPoint *newer=older+1;
        float span=iai_distance(older->pos,newer->pos);
        if(covered+span<=length){
            covered+=span;
            continue;
        }
        float kept=(length-covered)/span;
        for(unsigned k=0;k<3;k++)older->pos[k]=newer->pos[k]+kept*(older->pos[k]-newer->pos[k]);
        older->birth=newer->birth+kept*(older->birth-newer->birth);
        trail->count-=first;
        memmove(trail->points,older,trail->count*sizeof *older);
        return;
    }
}

static void iai_sacred_particle_position(float point[3],const float *key,const float *anchor,const float *blade){
    for(unsigned j=0;j<3;++j){
        point[j]=anchor[j]+key[12+j];
        if(blade)point[j]=blade[12+j]+blade[j]*key[12]+blade[4+j]*key[13]+blade[8+j]*key[14];
    }
}

static unsigned iai_draw_harvest_touch(VkCommandBuffer cb,const CamRecord *cam,const float *center,float age){
    unsigned submitted=0;
    for(unsigned i=0;i<sizeof harvest_touch_layers/sizeof *harvest_touch_layers;++i){
        const IaiLayer *layer=harvest_touch_layers+i;
        if(age>=layer->life)continue;
        const float *key=layer->keys+24*(unsigned)age;
        float view[16]={0},pc[32]={0};
        for(unsigned k=0;k<4;++k)
            view[12+k]=center[k]+key[12]*cam->view[k]+key[13]*cam->view[4+k]+key[14]*cam->view[8+k];
        if(view[14]>=0.f)continue;
        float depth=iai_depth_alpha(layer->depth_fade,view+12);
        float opacity=key[23]*depth;
        if(opacity<=0.f)continue;
        float c=cosf(key[8]),s=sinf(key[8]);
        view[0]=key[0]*c;view[1]=key[0]*s;
        view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1.f;
        iai_mul(pc,view,cam->proj);
        pc[16]=22.f;pc[17]=harvest_touch_tex_offset/4;
        pc[18]=harvest_touch_size[0];pc[19]=harvest_touch_size[1];
        memcpy(pc+20,key+16,8*sizeof(float));
        pc[27]=opacity;
        pc[28]=i?1.45f:2.2f;
        if(layer->entry==6 && key[6]>0.f){
            pc[27]=key[23];
            pc[28]=key[2];
            pc[29]=key[3];
            pc[30]=age;
            pc[31]=depth;
        }else if(iai_enabled("MHGU_IAI_BLOOM"))iai_draw_flash_bloom(cb,pc);
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
        vkCmdDraw(cb,6,1,0,0);
        submitted|=1u<<i;
    }
    return submitted;
}

static void iai_draw_cut_flashes(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    static uint32_t shown[IAI_CUT_FLASH_SLOTS];
    for(unsigned i=0;i<IAI_CUT_FLASH_SLOTS;++i){
        const IaiCutFlashSnapshot *flash=state->cut_flashes+i;
        if(!flash->serial || flash->age<0.f || flash->age>=iai_cut_flash_lifetime(flash->epv))continue;
        if(flash->epv>=IAI_SACRED_RELEASE_FIRST && flash->epv<=IAI_SACRED_RELEASE_LAST){
            if(!iai_sacred_release_available())continue;
            const IaiLayer *layers=sacred_release_layers+3*(flash->epv-IAI_SACRED_RELEASE_FIRST);
            float center[4];
            for(unsigned k=0;k<4;++k)
                center[k]=cam->view[12+k]+flash->origin[0]*cam->view[k]+
                          flash->origin[1]*cam->view[4+k]+flash->origin[2]*cam->view[8+k];
            IaiRefractionAtlas atlas={sacred_release_tex_offset,sacred_release_size};
            unsigned drawn=iai_draw_light_quad(cb,cam,center,layers,flash->age,atlas,0.f,false);
            drawn+=iai_draw_light_quad(cb,cam,center,layers+2,flash->age,atlas,0.f,false);
            if(drawn && shown[i]!=flash->serial){
                shown[i]=flash->serial;
                LOG("[sacred release] EPV %u event %u age %.2f layers %u origin %.2f %.2f %.2f\n",
                    flash->epv,flash->serial,flash->age,drawn,flash->origin[0],flash->origin[1],flash->origin[2]);
            }
            continue;
        }
        if(flash->epv==IAI_HARVEST_TOUCH_EPV){
            float center[4];
            for(unsigned k=0;k<4;++k)
                center[k]=cam->view[12+k]+flash->origin[0]*cam->view[k]+
                          flash->origin[1]*cam->view[4+k]+flash->origin[2]*cam->view[8+k];
            if(center[2]>=0.f)continue;
            unsigned layers=0;
            if(harvest_touch_ready){
                layers=iai_draw_harvest_touch(cb,cam,center,flash->age);
                if(!layers)continue;
            }else{
                /* Older sample assets did not include the Touch_Impact atlas. */
                static const float ring[3]={1.30f,.12f,.05f},glow[3]={1.05f,.19f,.09f};
                float fade=1.f-flash->age/IAI_HARVEST_TOUCH_LIFE;
                float size=86.f+2.3f*flash->age;
                iai_body_glow(cb,cam,center,size,size,glow,.58f*fade*fade,2);
                if(flash->age<8.f){
                    size=128.f+5.f*flash->age;
                    iai_body_glow(cb,cam,center,size,size*.90f,ring,.69f*(1.f-flash->age/8.f),3);
                }
            }
            if(shown[i]!=flash->serial){
                shown[i]=flash->serial;
                LOG("[harvest] touch flash event %u age %.2f origin %.2f %.2f %.2f\n",
                    flash->serial,flash->age,flash->origin[0],flash->origin[1],flash->origin[2]);
                if(layers)LOG("[harvest] touch atlas event %u layers %u\n",flash->serial,layers);
            }
            continue;
        }
        if(!iai_cut_flash_available())continue;
        const IaiLayer *source=cut_flash_layers+(flash->epv==IAI_SAKURA_FLASH);
        if(flash->epv!=source->group)continue;
        const float *key=source->keys+24*(unsigned)flash->age;
        /* Both source cutouts show a full-width frame and a narrower one.
           Sample the shared scale at half intervals, leaving opacity on
           the particle clock. */
        float scale_age=flash->age*.5f;
        unsigned frame=(unsigned)scale_age;
        const float *size=source->keys+24*frame;
        float length=size[0],width=size[5];
        if(frame+1<source->life){
            float fraction=scale_age-frame;
            length+=fraction*(size[24]-length);
            width+=fraction*(size[29]-width);
        }
        /* The source cutout contracts through zero in its first tick.
           A negative dimension would mirror the quad and light it again. */
        if(length<=0.f || width<=0.f)continue;
        float view[16]={0},pc[32]={0};
        for(unsigned k=0;k<4;++k)
            view[12+k]=cam->view[12+k]+flash->origin[0]*cam->view[k]+
                       flash->origin[1]*cam->view[4+k]+flash->origin[2]*cam->view[8+k];
        if(view[14]>=0.f)continue;
        float cs=cosf(key[8]),sn=sinf(key[8]);
        view[0]=length*cs;view[1]=length*sn;
        view[4]=-width*sn;view[5]=width*cs;view[10]=1.f;
        iai_mul(pc,view,cam->proj);
        pc[16]=14.f;pc[17]=cut_flash_offset/4;
        pc[18]=cut_flash_size[0];pc[19]=cut_flash_size[1];
        memcpy(pc+20,key+16,8*sizeof(float));
        float mix=((flash->serial*1664525u+1013904223u)>>24)/255.f;
        for(unsigned k=0;k<3;++k)pc[24+k]+=(key[9+k]-key[20+k])*mix;
        if(flash->epv==IAI_SAKURA_FLASH){
            pc[28]=.70f;
            pc[29]=.65f;
        }
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
        vkCmdDraw(cb,6,1,0,0);
        if(flash->epv==IAI_HELM_FLASH && getenv("MHGU_IAI_HELM_TRACE"))
            LOG("[helm] landing flash drawn age %.3f length %.2f width %.2f\n",flash->age,length,width);
        if(flash->epv==IAI_SAKURA_FLASH && getenv("MHGU_IAI_SAKURA_TRACE"))
            LOG("[sakura] shell flash %u drawn age %.3f width %.2f\n",flash->serial,flash->age,width);
        if(shown[i]!=flash->serial){
            shown[i]=flash->serial;
            LOG("[cut flash] EPV %u event %u age %.2f angle %.3f origin %.2f %.2f %.2f\n",
                flash->epv,flash->serial,flash->age,key[8],flash->origin[0],flash->origin[1],flash->origin[2]);
        }
    }
}

static void iai_draw_sacred_close_blade(VkCommandBuffer cb,const CamRecord *cam,const IaiWeaponRibbonSnapshot *event,
                                        const float *birth,unsigned *seen){
    bool glint=event->epv==IAI_SACRED_CLOSE_GLOW;
    float blade[16];
    iai_mul(blade,event->blade,cam->view);
    for(unsigned i=0;i<sizeof sacred_close_layers/sizeof *sacred_close_layers;++i){
        const IaiLayer *layer=sacred_close_layers+i;
        if(layer->group!=event->epv)continue;
        float age=event->age+.005f-layer->delay;
        if(age<0.f || (!glint && age>=layer->life))continue;
        unsigned frame=(unsigned)fminf(age,layer->life-1.f);
        const float *key=layer->keys+24*frame;
        if(key[0]<=0.f || key[5]<=0.f || key[23]<=0.f)continue;
        float view[16]={0},pc[32]={0};
        if(glint){
            if(!iai_project_blade_glint(view,blade+8,key[0],key[5]))continue;
        }else{
            float c=cosf(key[8]),s=sinf(key[8]);
            view[0]=key[0]*c;view[1]=key[0]*s;
            view[4]=-key[5]*s;view[5]=key[5]*c;
        }
        view[10]=1.f;
        for(unsigned k=0;k<4;++k){
            view[12+k]=key[9]>0.f?blade[12+k]+key[12]*blade[k]+key[13]*blade[4+k]+(20.f+key[14])*blade[8+k]:
                birth[0]*cam->view[k]+birth[1]*cam->view[4+k]+birth[2]*cam->view[8+k]+cam->view[12+k];
        }
        view[12]+=key[10]*view[0]+key[11]*view[4];
        view[13]+=key[10]*view[1]+key[11]*view[5];
        float opacity=key[23]*iai_depth_alpha(layer->depth_fade,view+12);
        if(view[14]>=0.f || opacity<=0.f)continue;
        if(glint)for(unsigned k=0;k<15;++k)view[k]*=.995f;
        iai_mul(pc,view,cam->proj);
        pc[16]=glint?3.f:1.f;pc[17]=sacred_close_tex_offset/4;
        pc[18]=sacred_close_size[0];pc[19]=sacred_close_size[1];
        memcpy(pc+20,key+16,8*sizeof(float));
        pc[27]=opacity;
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
        vkCmdDraw(cb,6,1,0,0);
        if(!(*seen&(1u<<i))){
            *seen|=1u<<i;
            LOG("[sacred blade] EPV %u event %u layer %u age %.2f %s\n",event->epv,event->serial,
                layer->entry,event->age,key[9]>0.f?"blade":"world");
        }
    }
}

static void iai_draw_weapon_ribbons(VkCommandBuffer cb,const CamRecord *cam,const IaiSnapshot *state){
    static struct { unsigned serial,shown; } seen[IAI_WEAPON_RIBBON_SLOTS];
    for(unsigned i=0;i<IAI_WEAPON_RIBBON_SLOTS;++i){
        const IaiWeaponRibbonSnapshot *event=state->weapon_ribbons+i;
        if(!event->serial)continue;
        if(seen[i].serial!=event->serial){seen[i].serial=event->serial;seen[i].shown=0;}
        if(event->epv==IAI_SACRED_CLOSE_GLOW || event->epv==IAI_SACRED_CLOSE_FLASH){
            if(iai_sacred_close_blade_available())
                iai_draw_sacred_close_blade(cb,cam,event,state->sacred_blade_birth[i],&seen[i].shown);
            continue;
        }
        if(!iai_weapon_ribbon_available() || (event->epv!=9000 && event->epv!=9001))continue;
        float blade[16];
        iai_mul(blade,event->blade,cam->view);
        float planar=hypotf(blade[8],blade[9]);
        if(planar<.0001f)continue;
        for(unsigned j=0;j<sizeof weapon_ribbon_layers/sizeof *weapon_ribbon_layers;++j){
            const IaiLayer *layer=weapon_ribbon_layers+j;
            float age=event->age+.005f-layer->delay;
            if(age<0.f || age>=layer->life)continue;
            const float *key=layer->keys+(unsigned)age*24;
            float center[3];
            for(unsigned k=0;k<3;++k)
                center[k]=blade[12+k]+key[12]*blade[k]+key[13]*blade[4+k]+key[14]*blade[8+k];
            float opacity=key[23]*iai_depth_alpha(layer->depth_fade,center);
            if(key[9]>0.f)opacity*=fminf(1.f,atan2f(planar,fabsf(blade[10]))/key[9]);
            if(opacity<=0.f)continue;
            float pc[32]={0};
            pc[16]=5.f;pc[17]=weapon_ribbon_offset/4;
            pc[18]=weapon_ribbon_size[0];pc[19]=weapon_ribbon_size[1];
            memcpy(pc+24,key+20,4*sizeof(float));
            memcpy(pc+28,key+20,4*sizeof(float));
            pc[27]=pc[31]=opacity;
            float width=.5f*key[5]/planar;
            for(unsigned segment=0;segment<2;++segment){
                for(unsigned end=0;end<2;++end){
                    float along=key[0]*((float)(segment+end)*.5f-.5f);
                    for(unsigned side=0;side<2;++side){
                        float offset=side?width:-width;
                        float x=center[0]+along*blade[8]-offset*blade[9];
                        float y=center[1]+along*blade[9]+offset*blade[8];
                        float z=center[2]+along*blade[10];
                        for(unsigned k=0;k<4;++k)pc[end*8+side*4+k]=
                            x*cam->proj[k]+y*cam->proj[4+k]+z*cam->proj[8+k]+cam->proj[12+k];
                    }
                }
                memcpy(pc+20,key+16,4*sizeof(float));
                if(key[8]==1.f){pc[22]*=.5f;pc[20]+=segment*pc[22];}
                vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
                vkCmdDraw(cb,6,1,0,0);
            }
            if(!(seen[i].shown&(1u<<layer->entry))){
                seen[i].shown|=1u<<layer->entry;
                LOG("[weapon ribbon] EPV %u event %u emitter %u age %.2f center %.2f %.2f %.2f\n",
                    event->epv,event->serial,layer->entry,event->age,center[0],center[1],center[2]);
            }
        }
    }
}

static int iai_sacred_sheathe_cycle(float age,float stop){
    float born=sacred_sheathe_layers[0].delay;
    float period=sacred_sheathe_layers[1].delay-born;
    float spawn_age=stop<0.f?age:fminf(age,stop-.001f);
    if(spawn_age+.005f<born)return -1;
    int cycle=(int)((spawn_age+.005f-born)/period);
    if(stop>=0.f && born+cycle*period>=stop)--cycle;
    return cycle;
}

float iai_sacred_sheathe_end_age(float stop){
    if(!iai_sacred_sheathe_available())return stop;
    int cycle=iai_sacred_sheathe_cycle(stop,stop);
    if(cycle<0)return stop;
    float born=sacred_sheathe_layers[0].delay;
    float period=sacred_sheathe_layers[1].delay-born;
    return born+cycle*period+sacred_sheathe_layers[cycle%4].life;
}

static void iai_draw_sacred_sheathe(VkCommandBuffer cb,const CamRecord *cam,const IaiSacredSheatheSnapshot *light){
    float born=sacred_sheathe_layers[0].delay;
    float period=sacred_sheathe_layers[1].delay-born;
    int cycle=iai_sacred_sheathe_cycle(light->age,light->stop);
    if(cycle<0 || light->age-born-cycle*period>=IAI_SACRED_SHEATHE_LIFE)return;
    VkPipeline pipe=iai_pipeline(true);
    if(!pipe)return;
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe);
    static unsigned serial;
    static int previous;
    if(serial!=light->serial){serial=light->serial;previous=-1;}
    for(int i=cycle>0?cycle-1:0;i<=cycle;++i){
        const IaiLayer *layer=&sacred_sheathe_layers[i%4];
        float age=light->age-born-i*period;
        if(age<0.f || age>=layer->life)continue;
        const float *key=layer->keys+(unsigned)age*24;
        float root_view[16],view[16]={0},pc[32]={0};
        iai_mul(root_view,light->cog,cam->view);
        for(unsigned k=0;k<4;++k)
            view[12+k]=root_view[12+k]+root_view[k]*key[12]+root_view[4+k]*key[13]+root_view[8+k]*key[14];
        float alpha=key[23]*iai_depth_alpha(layer->depth_fade,view+12);
        if(alpha<=0.f)continue;
        float c=cosf(key[8]),s=sinf(key[8]);
        view[0]=key[0]*c;view[1]=key[0]*s;view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1.f;
        iai_mul(pc,view,cam->proj);
        pc[16]=13.f;pc[17]=sacred_sheathe_tex_offset/4;pc[18]=sacred_sheathe_size[0];pc[19]=sacred_sheathe_size[1];
        memcpy(pc+20,key+16,8*sizeof(float));
        pc[27]=alpha;pc[28]=sacred_sheathe_specular_power;
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
        vkCmdDraw(cb,6,1,0,0);
        if(i>previous){
            previous=i;
            LOG("[sacred sheathe] 50/6000 serial %u birth %.0f age %.2f Cog %.2f %.2f %.2f\n",
                serial,born+i*period,light->age,light->cog[12],light->cog[13],light->cog[14]);
        }
    }
}

static void iai_draw_sacred_charge(VkCommandBuffer cb,CamRecord *cam,const IaiSnapshot *state){
    const IaiSacredChargeSnapshot *light=&state->sacred_charge;
    if(!light->serial || light->tier<1 || light->tier>3)return;
    static uint32_t last_serial;
    static uint64_t seen;
    if(last_serial!=light->serial){last_serial=light->serial;seen=0;}
    for(unsigned i=0;i<sacred_charge_count;++i){
        const IaiLayer *layer=sacred_charge_layers+i;
        if(layer->group!=1999+light->tier || layer->kind==SACRED_BLADE_REFRACTION)continue;
        bool on_blade=layer->kind<=SACRED_BLADE_RIBBON;
        bool ribbon=layer->kind==SACRED_BLADE_RIBBON || layer->kind==SACRED_WORLD_RIBBON;
        float age=iai_sacred_charge_age(light,layer,on_blade);
        if(age<0.f || age>=layer->life)continue;
        unsigned frame=(unsigned)age, origin=layer->delay/2;
        const float *anchor=light->body, *blade=on_blade?light->blade:NULL;
        if(!on_blade && layer->kind!=SACRED_BODY_QUAD){
            if(!(light->origins&(1u<<origin)))continue;
            anchor=light->world[origin];
        }
        float key[24],pc[32]={0},point[3],view[16]={0};
        memcpy(key,layer->keys+24*frame,sizeof key);
        iai_sacred_particle_position(point,key,anchor,blade);
        for(unsigned j=0;j<4;++j)
            view[12+j]=cam->view[12+j]+point[0]*cam->view[j]+point[1]*cam->view[4+j]+point[2]*cam->view[8+j];
        key[23]*=iai_depth_alpha(layer->depth_fade,view+12);
        if(key[23]<=0.f || key[5]<=0.f)continue;
        pc[16]=ribbon?5.f:1.f; pc[17]=sacred_charge_tex_offset/4;
        pc[18]=sacred_charge_size[0];pc[19]=sacred_charge_size[1];
        if(ribbon){
            if(!frame)continue;
            IaiTrail trail={0};
            for(unsigned tick=0;tick<=frame;++tick){
                const float *sample=layer->keys+24*tick;
                float past[3];
                iai_sacred_particle_position(past,sample,anchor,blade);
                iai_record_ribbon(&trail,past,(float)tick,(int)tick,key[8]);
            }
            iai_ribbon(cb,cam,&trail,key,true,age,layer->life,pc,true,NULL);
        }else{
            float c=cosf(key[8]),s=sinf(key[8]);
            view[0]=key[0]*c;view[1]=key[0]*s;view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1.f;
            iai_mul(pc,view,cam->proj);
            memcpy(pc+20,key+16,8*sizeof(float));
            vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
            vkCmdDraw(cb,6,1,0,0);
        }
        uint64_t bit=UINT64_C(1)<<layer->entry;
        if(!(seen&bit)){
            seen|=bit;
            LOG("[sacred charge] EPV %u emitter %u age %.2f %s %.2f %.2f %.2f\n",layer->group,layer->entry,age,
                on_blade?"blade":layer->kind==SACRED_BODY_QUAD?"body":"world",point[0],point[1],point[2]);
        }
    }
    if(iai_sacred_sheathe_available() && iai_enabled("MHGU_IAI_BLOOM")){
        VkPipeline surface=VK_NULL_HANDLE;
        for(unsigned i=0;i<sacred_charge_count;++i){
            const IaiLayer *layer=sacred_charge_layers+i;
            if(layer->kind!=SACRED_BLADE_REFRACTION || layer->group!=1999+light->tier)continue;
            IaiRefraction particle;
            if(!iai_sacred_blade_refraction(&particle,cam,light,layer))continue;
            if(!surface){
                surface=iai_pipeline(true);
                if(!surface)break;
                vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,surface);
            }
            particle.pc[16]=13.f;
            particle.pc[28]=layer->keys[24*(unsigned)particle.age+2];
            vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
                               0,sizeof particle.pc,particle.pc);
            vkCmdDraw(cb,6,1,0,0);
        }
        if(surface)vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,iai_pipeline(false));
    }
}

static bool iai_foresight_quad(VkCommandBuffer cb,const CamRecord *cam,const float *anchor,
                               const IaiLayer *layer,float age){
    if(age<0 || age>=layer->life)return false;
    const float *key=layer->keys+24*(unsigned)age;
    bool specular=layer->kind==3;
    bool neck=layer->group==310 && !specular;
    float view[16]={0},pc[32]={0};
    float point[3]={anchor[0]+key[12],anchor[1]+key[13],anchor[2]+key[14]};
    for(unsigned k=0;k<4;++k)
        view[12+k]=point[0]*cam->view[k]+point[1]*cam->view[4+k]+point[2]*cam->view[8+k]+cam->view[12+k];
    /* Both source F48 sprites hold for six frames. The shared atlas stores the
     * Iai F18 opacity fit, so use the unmodulated hold on the Foresight path. */
    float opacity=(neck?1.f:key[23])*iai_depth_alpha(foresight_layers[0].depth_fade,view+12);
    if(opacity<=0)return false;
    float c=cosf(key[8]),s=sinf(key[8]);
    view[0]=key[0]*c;view[1]=key[0]*s;
    view[4]=-key[5]*s;view[5]=key[5]*c;view[10]=1;
    iai_mul(pc,view,cam->proj);
    pc[16]=specular?19.f:(neck?18.f:1.f);
    pc[17]=(neck?iai_tex_offset:foresight_tex_offset)/4;
    pc[18]=neck?iai_asset.width:foresight_size[0];
    pc[19]=neck?iai_asset.height:foresight_size[1];
    memcpy(pc+20,key+16,8*sizeof(float));
    pc[27]=opacity;
    if(specular)pc[28]=key[2];
    if(neck && iai_enabled("MHGU_IAI_BLOOM"))iai_draw_flash_bloom(cb,pc);
    vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof pc,pc);
    vkCmdDraw(cb,6,1,0,0);
    return true;
}

static void iai_draw_counter(VkCommandBuffer cb,CamRecord *cam,const IaiCounterSnapshot *effect,unsigned slot){
    static struct {
        uint32_t catch_serial,flash_serial;
        unsigned catch_seen;
        uint64_t flash_seen;
        uint32_t flash_specular_seen;
    } draws[IAI_COUNTER_SLOTS];
    typeof(*draws) *seen=draws+slot;
    if(seen->catch_serial!=effect->catch_serial){seen->catch_serial=effect->catch_serial;seen->catch_seen=0;}
    if(seen->flash_serial!=effect->flash_serial){
        seen->flash_serial=effect->flash_serial;
        seen->flash_seen=0;
        seen->flash_specular_seen=0;
    }
    if(effect->catch_serial){
        if(foresight_specular_ready && iai_foresight_quad(cb,cam,effect->origin,
             foresight_layers+FORESIGHT_BASE_LAYERS,effect->catch_age) && !(seen->catch_seen&(1u<<9))){
            seen->catch_seen|=1u<<9;
            LOG("[counter] specular EPV 300 age %.2f Cog %.2f %.2f %.2f\n",
                effect->catch_age,effect->origin[0],effect->origin[1],effect->origin[2]);
        }
        const IaiLayer *mist=foresight_layers;
        float age=effect->catch_age+.005f-mist->delay;
        if(effect->mist_visible && iai_foresight_quad(cb,cam,effect->mist,mist,age) && !(seen->catch_seen&1u)){
            seen->catch_seen|=1u;
            LOG("[counter] EPV 300 mist age %.2f world %.2f %.2f %.2f\n",
                effect->catch_age,effect->mist[0],effect->mist[1],effect->mist[2]);
        }
        float depth[3];
        for(unsigned k=0;k<3;++k)
            depth[k]=cam->view[12+k]+effect->origin[0]*cam->view[k]+effect->origin[1]*cam->view[4+k]+effect->origin[2]*cam->view[8+k];
        float fade=iai_depth_alpha(mist->depth_fade,depth);
        if(fade>0)for(unsigned i=1;i<FORESIGHT_BASE_LAYERS;++i){
            const IaiLayer *layer=foresight_layers+i;
            age=effect->catch_age+.005f;
            if(age<1 || age>=layer->life)continue;
            IaiTrail trail={0};
            unsigned frame=(unsigned)age;
            for(unsigned t=0;t<=frame;++t){
                const float *key=layer->keys+24*t;
                float point[3];
                for(unsigned k=0;k<3;++k)point[k]=effect->origin[k]+key[12+k];
                iai_record_ribbon(&trail,point,(float)t,(int)t,key[8]);
            }
            float key[24],pc[32]={0};
            memcpy(key,layer->keys+24*frame,sizeof key);
            key[23]*=fade;
            pc[16]=5;pc[17]=foresight_tex_offset/4;pc[18]=foresight_size[0];pc[19]=foresight_size[1];
            iai_ribbon(cb,cam,&trail,key,true,age,layer->life,pc,false,NULL);
            if(!(seen->catch_seen&(1u<<i))){
                seen->catch_seen|=1u<<i;
                LOG("[counter] EPV 300 strand %u age %.2f world %.2f %.2f %.2f\n",
                    i,effect->catch_age,effect->origin[0],effect->origin[1],effect->origin[2]);
            }
        }
    }
    if(!effect->flash_serial)return;
    if(foresight_specular_ready && iai_foresight_quad(cb,cam,effect->flash,
         foresight_layers+FORESIGHT_BASE_LAYERS+1,effect->flash_age) && !seen->flash_specular_seen){
        seen->flash_specular_seen=1;
        LOG("[counter] specular EPV 310 age %.2f neck %.2f %.2f %.2f\n",
            effect->flash_age,effect->flash[0],effect->flash[1],effect->flash[2]);
    }
    for(unsigned i=0;i<iai_count;++i){
        const IaiLayer *layer=iai_layers+i;
        float age=effect->flash_age+.005f-layer->delay;
        if(layer->group!=310)continue;
        if(iai_foresight_quad(cb,cam,effect->flash,layer,age) && !(seen->flash_seen&(UINT64_C(1)<<i))){
            seen->flash_seen|=UINT64_C(1)<<i;
            LOG("[counter] EPV 310 layer %u age %.2f neck %.2f %.2f %.2f\n",i,effect->flash_age,
                effect->flash[0],effect->flash[1],effect->flash[2]);
        }
    }
}

static void iai_draw_tempered_silk(VkCommandBuffer cb,CamRecord *cam,const IaiSnapshot *state){
    typedef struct { IaiTrail trail; uint32_t serial; float phase_sin,phase_cos,peak_lift; bool seen,ended; } SilkTrail;
    static SilkTrail trails[IAI_SPIRIT_SLOTS];
    static uint32_t owner,area;
    if(owner!=state->owner || area!=state->area){
        memset(trails,0,sizeof trails);
        owner=state->owner;area=state->area;
    }
    const typeof(tempered_silk.asset) *asset=&tempered_silk.asset;
    float life=asset->appear+asset->hold+asset->fade;
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i){
        const IaiSpiritSnapshot *effect=state->spirit+i;
        if(effect->epv!=IAI_TEMPERED_SILK_EPV)continue;
        float age=effect->age-asset->delay;
        if(age<0 || age>=life)continue;
        SilkTrail *silk=&trails[i];
        if(silk->serial!=effect->serial){
            float phase=(float)((effect->serial*2654435761u)>>8)*(6.28318530718f/16777216.f);
            *silk=(SilkTrail){.serial=effect->serial,.phase_sin=sinf(phase),.phase_cos=cosf(phase)};
        }
        float key[24];
        memcpy(key,asset->key,sizeof key);
        float alpha=fminf(1.f,fminf(age/asset->appear,(life-age)/asset->fade));
        if(effect->detached){
            float stop=state->tempered_stop[i]-asset->delay;
            if(!silk->ended){
                silk->ended=true;
                LOG("[tempered] silk emission ended age %.2f from %u recorded points, peak lift %.2f\n",
                    state->tempered_stop[i],silk->trail.count,silk->peak_lift);
            }
            alpha=fminf(alpha,fminf(1.f,stop/asset->appear)*fmaxf(0.f,1.f-(age-stop)/asset->fade));
        }else{
            const float *offset=tempered_silk.position[(unsigned)age];
            float x=key[12]+silk->phase_cos*offset[0]+silk->phase_sin*offset[2];
            float z=key[14]-silk->phase_sin*offset[0]+silk->phase_cos*offset[2];
            float head[3]={effect->position[0]+effect->cos_yaw*x+effect->sin_yaw*z,
                           effect->position[1]+key[13]+offset[1],
                           effect->position[2]-effect->sin_yaw*x+effect->cos_yaw*z};
            silk->peak_lift=fmaxf(silk->peak_lift,head[1]-effect->position[1]);
            iai_record_ribbon(&silk->trail,head,age,(int)age,.01f);
            iai_clip_ribbon(&silk->trail,key[8]);
        }
        if(alpha<=0)continue;
        if(!silk->seen && silk->trail.count && iai_distance(silk->trail.points[0].pos,silk->trail.head.pos)>.01f){
            silk->seen=true;
            LOG("[tempered] silk EPV %u age %.2f Cog %.2f %.2f %.2f head %.2f %.2f %.2f\n",
                effect->epv,effect->age,effect->position[0],effect->position[1],effect->position[2],
                silk->trail.head.pos[0],silk->trail.head.pos[1],silk->trail.head.pos[2]);
        }
        key[23]*=alpha;
        float pc[32]={0};
        pc[16]=5;pc[17]=tempered_silk_tex_offset/4;pc[18]=asset->width;pc[19]=asset->height;
        iai_ribbon(cb,cam,&silk->trail,key,!effect->detached,age,life,pc,true,NULL);
    }
}

static void iai_charge_position(float out[3],unsigned entry,IaiEmitter *emitter,const float *key,
                                const float *anchor,float age){
    if(entry==4){
        /* Ribbon keys use the spare matrix slots for their colour stops. Only
           the head follows Cog. The recorded points already live in world space. */
        for(unsigned k=0;k<3;k++)out[k]=anchor[12+k]+key[12+k];
        return;
    }
    if(!emitter->valid){
        memcpy(emitter->origin,anchor+12,sizeof emitter->origin);
        memcpy(emitter->last_anchor,anchor+12,sizeof emitter->last_anchor);
        emitter->last_age=age;
        emitter->valid=true;
    }
    float inherit=1.f;
    if(entry==3)inherit=0.f;
    else if(key[9]>0.f)inherit=1.f-fminf(1.f,fmaxf(0.f,(age-key[1])/key[9]));
    bool advanced=(int)age!=(int)emitter->last_age;
    for(unsigned k=0;k<3;k++){
        if(advanced){
            emitter->origin[k]+=inherit*(anchor[12+k]-emitter->last_anchor[k]);
            emitter->last_anchor[k]=anchor[12+k];
        }
        float offset=key[12+k];
        if(key[10]!=0){
            offset=0.f;
            for(unsigned m=0;m<3;m++)offset+=key[12+m]*anchor[4*m+k];
        }
        out[k]=emitter->origin[k]+offset;
    }
    out[1]+=key[4];
    emitter->last_age=age;
}
extern bool iai_scene_snapshot(void *snapshot,bool retain_blades);
static void iai_draw(void) {
    static uint64_t drawn=UINT64_MAX;
    static uint64_t frame=UINT64_MAX;
    static NvnTexture *mask,*scene_depth;
    if(frame!=g_present_count){frame=g_present_count;mask=NULL;scene_depth=NULL;}
    if(drawn==g_present_count || pass_ncolor!=1 || pass_depth==VK_FORMAT_UNDEFINED ||
       pass_w!=g_render_host[0] || pass_h!=g_render_host[1] || !dump_tex || !dump_depth) return;
    /* The first full-resolution colour plus depth is the lighting mask. The next
       colour using the same world depth contains the lit scene, before bloom. */
    if(!mask){mask=dump_tex;scene_depth=dump_depth;return;}
    /* Small lighting setup passes can share the scene depth. Their colour is
       cleared by the lit geometry pass. Draw every scene effect after that
       geometry so the arcs persist in the colour target used for bloom. */
    if(dump_tex==mask || dump_depth!=scene_depth || stat_draws-pass_draws_at<24)return;
    CamRecord cam;
    IaiSnapshot state;
    if(!iai_scene_snapshot(&state,blade_pending(&sakura)||blade_pending(&helm))){
        memset(&sakura,0,sizeof sakura);
        memset(&helm,0,sizeof helm);
        return;
    }
    if(!camjit_latest(&cam)||!iai_load())return;
    static uint32_t owner,area,generation;
    static float clock,last_frame;
    static uint64_t clock_present=UINT64_MAX;
    static bool tails;
    bool changed_owner=owner!=state.owner || area!=state.area;
    const IaiChargeSnapshot *charges[1+IAI_SHARED_CHARGE_TAILS];
    IaiChargeRender *charge_runs[1+IAI_SHARED_CHARGE_TAILS];
    unsigned charge_count=0;
    if(state.shared_charge.visible)charges[charge_count++]=&state.shared_charge;
    for(unsigned i=0;i<IAI_SHARED_CHARGE_TAILS;++i)
        if(state.shared_charge_tails[i].serial)charges[charge_count++]=&state.shared_charge_tails[i];
    for(unsigned i=0;i<sizeof shared_charge_runs/sizeof *shared_charge_runs;++i){
        IaiChargeRender *run=shared_charge_runs+i;
        bool serial_in_use=false;
        for(unsigned j=0;j<charge_count;++j)serial_in_use|=charges[j]->serial==run->serial;
        if(changed_owner || !serial_in_use)run->serial=0;
    }
    for(unsigned i=0;i<charge_count;++i){
        IaiChargeRender *free_run=NULL,*run=NULL;
        for(unsigned j=0;j<sizeof shared_charge_runs/sizeof *shared_charge_runs;++j){
            IaiChargeRender *candidate=shared_charge_runs+j;
            if(candidate->serial==charges[i]->serial)run=candidate;
            if(!candidate->serial && !free_run)free_run=candidate;
        }
        if(!run){
            run=free_run;
            if(!run)return;
            memset(run,0,sizeof *run);
            run->serial=charges[i]->serial;
        }
        charge_runs[i]=run;
    }
    bool changed=changed_owner || generation!=state.generation;
    if(changed){
        memset(iai_trails,0,sizeof iai_trails);
        memset(iai_emitters,0,sizeof iai_emitters);
        tails=false;
        owner=state.owner;area=state.area;generation=state.generation;clock=0;
    }else if(clock_present!=g_present_count){
        if(state.visible==1 && state.frame>=last_frame)clock+=state.frame-last_frame;
        else clock+=fmaxf(0,state.clock);
    }
    clock_present=g_present_count;last_frame=state.frame;
    bool draw_sakura=iai_enabled("MHGU_IAI_SAKURA") &&
        (state.sakura_binding || blade_pending(&sakura));
    /* The original's exposed descent has no separate sweep behind the blade.
       Keep the former sweep available for a visual comparison only. */
    const char *helm_preview=getenv("MHGU_IAI_HELM");
    bool draw_helm=helm_preview && !strcmp(helm_preview,"1") &&
        (state.helm_binding || blade_pending(&helm));
    bool draw_field=iai_field_offset &&
        (state.field[0].passes || state.field[1].passes || state.field[2].passes);
    bool draw_perimeter=iai_harvest_perimeter_available() && state.harvest_perimeter.count>=2 &&
        iai_enabled("MHGU_IAI_HARVEST_PERIMETER");
    bool draw_weapon_ribbons=false;
    if(iai_weapon_ribbon_available() || iai_sacred_close_blade_available())
        for(unsigned i=0;i<IAI_WEAPON_RIBBON_SLOTS;++i)draw_weapon_ribbons|=state.weapon_ribbons[i].serial!=0;
    bool draw_cut_flashes=false;
    for(unsigned i=0;i<IAI_CUT_FLASH_SLOTS;++i)
        draw_cut_flashes|=state.cut_flashes[i].serial!=0 &&
            (state.cut_flashes[i].epv==IAI_HARVEST_TOUCH_EPV || iai_cut_flash_available() || iai_sacred_release_available());
    bool draw_wire=state.wire_alpha>0;
    bool draw_water=water_count && state.water_binding;
    bool draw_tempered=tempered_count && state.tempered_binding;
    bool draw_counters=false;
    if(iai_foresight_available())
        for(unsigned i=0;i<IAI_COUNTER_SLOTS;++i)
            draw_counters|=state.counters[i].catch_serial || state.counters[i].flash_serial;
    bool draw_sheathe=false;
    bool draw_sacred_charge=iai_sacred_charge_available() && state.sacred_charge.serial;
    bool draw_sacred_sheathe=iai_sacred_sheathe_available() && state.sacred_sheathe_light.serial &&
        iai_enabled("MHGU_IAI_SACRED_SHEATHE_LIGHT");
    bool draw_harvest_cast=iai_harvest_cast_available() && state.harvest_cast.serial;
    if(iai_sheathe_available())
        for(unsigned i=0;i<IAI_SHEATHE_SLOTS;++i)draw_sheathe|=state.sheathe[i].epv!=0;
    bool draw_spirit=false;
    for(unsigned i=0;i<IAI_SPIRIT_SLOTS;++i)draw_spirit|=state.spirit[i].epv!=0;
    bool draw_charge=charge_count!=0;
    if(!state.visible && !tails && !draw_sakura && !draw_helm && !draw_field && !draw_wire && !draw_charge &&
       !draw_water && !draw_tempered && !draw_spirit && !draw_sheathe && !draw_counters && !draw_sacred_charge && !draw_perimeter &&
       !draw_harvest_cast && !draw_sacred_sheathe && !draw_weapon_ribbons && !draw_cut_flashes)return;
    tails=false;
    VkPipeline pipe=iai_pipeline(false);
    if(!pipe)return;
    VkDescriptorSet ds=vk_alloc_set(iai_set_layout);
    if(!ds)return;
    VkDescriptorBufferInfo buf={iai_buffer,0,VK_WHOLE_SIZE};
    VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=ds,.descriptorCount=1,
        .descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&buf};
    vkUpdateDescriptorSets(g_vk.dev,1,&write,0,NULL);
    cam.proj[8]=cam.gpu8; cam.proj[9]=cam.gpu9;
    VkCommandBuffer cb=vk_cmd();
    iai_draw_refraction(cb,&cam,&state);
    VkViewport vp={0,0,(float)pass_w,(float)pass_h,0,1};
    VkRect2D sc={{0,0},{pass_w,pass_h}};
    vkCmdSetViewport(cb,0,1,&vp);vkCmdSetScissor(cb,0,1,&sc);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe);
    vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,iai_layout,0,1,&ds,0,NULL);
    VkDeviceSize zero=0;
    vkCmdBindVertexBuffers(cb,0,1,&iai_buffer,&zero);
    vkCmdBindIndexBuffer(cb,iai_buffer,iai_face_offset,VK_INDEX_TYPE_UINT16);
    static uint64_t seen;
    static uint32_t previous;
    if(previous!=state.generation){seen=0;previous=state.generation;}
    const char *preview=getenv("MHGU_IAI_CHARGE_ENTRY");
    unsigned selected=preview?(unsigned)atoi(preview):0;
    bool trace=selected!=0 || getenv("MHGU_IAI_CHARGE_TRACE");
    for(unsigned i=0;i<iai_count*(1+charge_count);i++){
        unsigned track=i/iai_count;
        bool shared=track!=0;
        unsigned index=i%iai_count;
        const IaiChargeSnapshot *charge=shared?charges[track-1]:NULL;
        IaiChargeRender *run=shared?charge_runs[track-1]:NULL;
        IaiLayer *l=&iai_layers[index];
        if(shared && l->group!=100)continue;
        unsigned visible=shared?charge->visible:state.visible;
        float frame=shared?charge->frame:state.frame;
        float age_clock=shared?frame-40.f:clock;
        IaiTrail *trails=shared?run->trails:iai_trails;
        IaiEmitter *emitters=shared?run->emitters:iai_emitters;
        bool stopped_layer=shared && visible==2u && emitters[index].valid && l->kind!=2;
        if(l->kind!=2 && !stopped_layer && (!visible || (l->group!=500 && !(visible&1u))))continue;
        if(l->group==310 && !iai_enabled("MHGU_IAI_FLASH"))continue;
        if(l->group==100 && !iai_enabled(l->kind==2?"MHGU_IAI_RIBBON":"MHGU_IAI_CHARGE"))continue;
        if(l->entry && selected && l->entry!=selected)continue;
        int start=(l->group==500?50:l->group==310?18:40)+l->delay;
        float age=frame-start;
        bool emitting=(visible&1u) && age>=0 && age<l->life;
        if(l->kind!=2 && (age<0 || age>=l->life))continue;
        if(l->kind==2 && !emitting && !trails[index].count)continue;
        const float *key=l->keys+24*(unsigned)fminf(l->life-1,fmaxf(0,age));
        const float *anchor=l->group==500?state.slash:l->group==310?state.neck:
            l->entry==5?(shared?charge->left:state.left):(shared?charge->body:state.body);
        float world[16],view[16],pc[32]={0};
        iai_mul(world,key,anchor);
        if(l->entry){
            if(emitting || stopped_layer)iai_charge_position(world+12,l->entry,&emitters[index],key,anchor,age);
            world[15]=1.f;
            if(emitting && trace)
                LOG("[iai] charge %u/%u F%.2f origin %.2f %.2f %.2f point %.2f %.2f %.2f\n",
                    l->entry,index,frame,anchor[12],anchor[13],anchor[14],world[12],world[13],world[14]);
        }
        iai_mul(view,world,cam.view);
        if(l->kind==2){
            IaiTrail *trail=&trails[index];
            while(trail->count && age_clock-trail->points[0].birth>=l->life){
                trail->count--;memmove(trail->points,trail->points+1,trail->count*sizeof(IaiPoint));
            }
            if(emitting)iai_record_ribbon(trail,world+12,age_clock,(int)age,key[8]);
            if(!shared)tails|=trail->count!=0;
            pc[16]=5;pc[17]=iai_tex_offset/4;pc[18]=iai_asset.width;pc[19]=iai_asset.height;
            iai_ribbon(cb,&cam,trail,key,emitting,age_clock,l->life,pc,false,NULL);
            if(!shared && trail->count>=2 && !(seen&(UINT64_C(1)<<index))){
                LOG("[iai] trail %u frame %.2f points %u\n",index,frame,trail->count);
                seen|=UINT64_C(1)<<index;
            }
            continue;
        }
        if(l->kind){
            float angle=key[8],width=key[0],height=key[5];
            memset(view,0,12*sizeof(float));
            view[0]=width*cosf(angle);view[1]=width*sinf(angle);
            view[4]=-height*sinf(angle);view[5]=height*cosf(angle);view[10]=1;
            if(l->group==310){
                /* Surface of the collar, slightly in front of the bone inside the armor.
                   Scale along the camera ray to preserve the projected neck center. */
                const float collar=0.94f;
                for(unsigned k=0;k<15;k++)view[k]*=collar;
                view[15]=1.f;
            }
        }
        iai_mul(pc,view,cam.proj);
        pc[16]=l->entry?(l->entry==2||l->entry==5?4:3):l->kind;
        pc[17]=iai_tex_offset/4;pc[18]=iai_asset.width;pc[19]=iai_asset.height;
        memcpy(pc+20,key+16,8*sizeof(float));
        if(l->entry){
            pc[28]=key[2];
            pc[29]=key[3];
        }
        if(l->group==310 && l->kind==1 && iai_enabled("MHGU_IAI_BLOOM")){
            iai_draw_flash_bloom(cb,pc);
            if(!(seen&(UINT64_C(1)<<index)))
                LOG("[iai optics] bloom F%.2f layer %u\n",frame,index);
        }
        vkCmdPushConstants(cb,iai_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(pc),pc);
        if(l->kind)vkCmdDraw(cb,6,1,0,0);
        else vkCmdDrawIndexed(cb,iai_asset.indices,1,0,0,0);
        if(!shared && !(seen&(UINT64_C(1)<<index))){
            LOG("[iai] group %u layer %u frame %.2f anchor %.2f %.2f %.2f\n",l->group,index,frame,anchor[12],anchor[13],anchor[14]);
            seen|=UINT64_C(1)<<index;
        }
        if(shared && !(run->seen&(UINT64_C(1)<<index))){
            LOG("[iai] shared charge %u age %.2f anchor %.2f %.2f %.2f\n",
                index,frame-40.f,anchor[12],anchor[13],anchor[14]);
            run->seen|=UINT64_C(1)<<index;
        }
        if(stopped_layer && !(run->tail_seen&(UINT64_C(1)<<index))){
            LOG("[iai] shared charge tail %u age %.2f\n",index,frame-40.f);
            run->tail_seen|=UINT64_C(1)<<index;
        }
    }
    if(draw_sakura)blade_draw(cb,&cam,&state,&sakura);
    if(draw_helm)blade_draw(cb,&cam,&state,&helm);
    if(draw_field)iai_draw_field(cb,&cam,&state);
    if(draw_perimeter)iai_draw_harvest_perimeter(cb,&cam,&state);
    if(draw_wire)iai_draw_wire(cb,&cam,&state);
    if(draw_water)iai_draw_water(cb,&cam,&state);
    if(draw_tempered)iai_draw_tempered(cb,&cam,&state);
    if(draw_sheathe)iai_draw_sheathe(cb,&cam,&state);
    if(draw_sacred_charge)iai_draw_sacred_charge(cb,&cam,&state);
    if(draw_harvest_cast)iai_draw_harvest_cast(cb,&cam,&state);
    if(draw_counters)
        for(unsigned i=0;i<IAI_COUNTER_SLOTS;++i)
            iai_draw_counter(cb,&cam,state.counters+i,i);
    if(draw_spirit && iai_tempered_silk_available())iai_draw_tempered_silk(cb,&cam,&state);
    if(draw_spirit)iai_draw_spirit(cb,&cam,&state);
    if(draw_weapon_ribbons)iai_draw_weapon_ribbons(cb,&cam,&state);
    if(draw_cut_flashes)iai_draw_cut_flashes(cb,&cam,&state);
    if(draw_sacred_sheathe)iai_draw_sacred_sheathe(cb,&cam,&state.sacred_sheathe_light);
    if(draw_harvest_cast)iai_draw_harvest_wrist_highlight(cb,&cam,&state.harvest_cast);
    if(draw_tempered || draw_spirit || draw_weapon_ribbons || (draw_cut_flashes && iai_sacred_release_available()))
        iai_draw_transition_specular(cb,&cam,&state);
    ss_forget();
    drawn=g_present_count;
}

