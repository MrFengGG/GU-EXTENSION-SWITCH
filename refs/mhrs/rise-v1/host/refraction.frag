#version 450
layout(location=0) in vec2 fragUV;
layout(location=1) in vec4 tint;
layout(location=0) out vec4 outColor;
layout(push_constant) uniform Params { mat4 transform; vec4 atlas; vec4 rect; vec4 tint; vec4 controls; } p;
layout(std430,set=0,binding=0) readonly buffer Texture { uint data[]; } tex;
layout(set=0,binding=1) uniform sampler2D scene;

vec4 maskPixel(ivec2 pos,ivec2 size){
    ivec2 q=clamp(pos,ivec2(0),size-1);
    return unpackUnorm4x8(tex.data[int(p.atlas.y)+q.y*size.x+q.x]);
}

vec3 blurScene(vec2 uv,vec2 resolution,vec2 direction,float coverage){
    float lengthSquared=dot(direction,direction);
    vec2 edge=.5/resolution;
    if(lengthSquared==0.)return texture(scene,clamp(uv,edge,1.-edge)).rgb;
    // CutoutDi type 2 uses the mask direction and a one-sided, nine-tap screen-space blur.
    vec2 step=direction*inversesqrt(lengthSquared)*vec2(p.controls.y,-1.)
             *p.controls.x*coverage/resolution;
    const float weights[9]=float[9](.179016,.173260,.161940,.145410,.124210,
                                    .099010,.070630,.039970,.006530);
    vec3 color=vec3(0.);
    for(int i=0;i<9;i++)
        color+=textureLod(scene,clamp(uv+float(i)*step,edge,1.-edge),0.).rgb*weights[i];
    return color;
}

void main(){
    ivec2 size=ivec2(p.atlas.zw);
    vec2 texel=fragUV*size-.5;
    ivec2 base=ivec2(floor(texel));
    vec2 f=fract(texel);
    vec4 mask=mix(mix(maskPixel(base,size),maskPixel(base+ivec2(1,0),size),f.x),
                  mix(maskPixel(base+ivec2(0,1),size),maskPixel(base+1,size),f.x),f.y);
    vec2 resolution=vec2(textureSize(scene,0));
    vec2 uv=gl_FragCoord.xy/resolution;
    // CutoutDi applies the same coverage before either scene sampling mode.
    float coverage=pow(mask.a,4.84)*tint.a;
    if(coverage<.01)discard;
    if(p.controls.w==2.){
        outColor=vec4(blurScene(uv,resolution,2.*mask.rg-1.,coverage),1.);
        return;
    }
    vec2 displacement=(2.*mask.rg-1.)*p.controls.x*coverage*p.controls.yz*gl_FragCoord.w;
    vec3 bent=texture(scene,clamp(uv+displacement,.5/resolution,1.-.5/resolution)).rgb;
    outColor=vec4(bent,1.);
}
