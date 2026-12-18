#version 450
layout(location=0) in vec2 fragUV;
layout(location=1) in vec4 tint;
layout(location=0) out vec4 outColor;
layout(push_constant) uniform Params { mat4 transform; vec4 atlas; vec4 rect; vec4 tint; vec4 endTint; } p;
layout(std430,set=0,binding=0) readonly buffer Texture { uint data[]; } tex;
vec4 pixel(ivec2 pos,ivec2 size){
    ivec2 q=clamp(pos,ivec2(0),size-1);
    return unpackUnorm4x8(tex.data[int(p.atlas.y)+q.y*size.x+q.x]);
}
vec4 sampleAtlas(vec2 uv,ivec2 size){
    vec2 xy=uv*size-.5;
    ivec2 base=ivec2(floor(xy));
    vec2 f=fract(xy);
    return mix(mix(pixel(base,size),pixel(base+ivec2(1,0),size),f.x),
               mix(pixel(base+ivec2(0,1),size),pixel(base+1,size),f.x),f.y);
}
vec4 sampleCutoutWave(vec2 sourceUV,ivec2 origin,ivec2 sourceSize,ivec2 atlasSize,
                      vec4 wave,vec2 phase){
    const float tau=6.28318530718;
    float v=sin(tau*sourceUV.y*wave.x+phase.x);
    float h=sin(tau*sourceUV.x*wave.z+phase.y);
    sourceUV+=.1*vec2(wave.y*v,wave.w*h);
    vec2 texel=fract(sourceUV)*sourceSize-.5;
    ivec2 first=ivec2(floor(texel));
    ivec2 lo=(first+sourceSize)%sourceSize,hi=(first+1+sourceSize)%sourceSize;
    vec2 f=fract(texel);
    return mix(mix(pixel(origin+lo,atlasSize),pixel(origin+ivec2(hi.x,lo.y),atlasSize),f.x),
               mix(pixel(origin+ivec2(lo.x,hi.y),atlasSize),pixel(origin+hi,atlasSize),f.x),f.y);
}
float cutoutCorrection(float maskAlpha,float lifeAlpha){
    float threshold=1.-p.endTint.x*lifeAlpha;
    float range=max(p.endTint.y-threshold,1e-6);
    return clamp((maskAlpha-threshold)/range,0.,1.);
}
vec4 bloomSource(vec2 uv,ivec2 size){
    if(any(lessThan(uv,vec2(0.))) || any(greaterThan(uv,vec2(1.))))return vec4(0.);
    vec4 source=sampleAtlas(p.rect.xy+uv*p.rect.zw,size);
    return vec4(source.rgb*source.a,source.a);
}
void main(){
    if(p.atlas.x==20.){
        vec2 q=2.*fragUV-1.;
        float r2=dot(q,q);
        float coverage;
        bool aikiStreak=p.endTint.x==4.;
        if(p.endTint.x==1. || aikiStreak){
            coverage=exp2(-16.*q.y*q.y)*(1.-q.x*q.x);
        }else if(p.endTint.x==3.){
            float angle=atan(q.y,q.x+1e-6);
            float lobes=cos(3.*angle+.6)+.4*cos(5.*angle);
            float rim=r2-.43-.075*lobes;
            coverage=exp2(-16.*rim*rim)*smoothstep(.12,.45,r2)*(.42+.20*lobes);
        }else{
            coverage=exp2(-6.*r2);
        }
        coverage*=1.-smoothstep(.70,1.,max(abs(q.x),abs(q.y)));
        vec3 light=mix(tint.rgb,vec3(.84,.98,1.),coverage*(aikiStreak?.24:.72));
        outColor=vec4(light,clamp(coverage,0.,1.)*tint.a);
        return;
    }
    if(p.atlas.x==8.){
        float edge=2.*fragUV.y-1.;
        float profile=max(0.,1.-edge*edge);
        outColor=vec4(tint.rgb,tint.a*profile*profile);
        return;
    }
    if(p.atlas.x==6.){
        float edge=fragUV.y;
        float coverage=smoothstep(0.,.48,edge)*(1.-smoothstep(.72,1.,edge));
        vec3 light=mix(tint.rgb*vec3(.68,.64,.62),tint.rgb,smoothstep(.45,.85,edge));
        outColor=vec4(light,tint.a*coverage);
        return;
    }
    ivec2 size=ivec2(p.atlas.zw);
    vec2 uv=fragUV;
    if(p.atlas.x==23.){
        vec2 local=(uv-p.rect.xy)/p.rect.zw;
        vec2 center=(local-.5)*p.endTint.xy+.5;
        vec2 stepUV=(p.endTint.xy-1.)*.38;
        vec4 light=vec4(0.);
        for(int y=-1;y<=1;++y)
            for(int x=-1;x<=1;++x){
                float weight=(x==0?2.:1.)*(y==0?2.:1.);
                light+=weight*bloomSource(center+stepUV*vec2(x,y),size);
            }
        outColor=vec4(tint.rgb*light.rgb/16.,tint.a);
        return;
    }
    if(p.atlas.x==7.)uv.x=fract(uv.x);
    if(p.atlas.x==10. || p.atlas.x==16.)uv.y=fract(uv.y);
    if(p.atlas.x==11. || p.atlas.x==12. || p.atlas.x==21.)uv=fract(uv);
    if(p.atlas.x==17.){
        float across=abs(2.*(uv.x-p.rect.x)/p.rect.z-1.);
        vec4 centre=sampleAtlas(vec2(p.rect.x+.5*p.rect.z,uv.y),size);
        float halo=exp2(-3.8*across*across)*(1.-smoothstep(.78,1.,across));
        vec3 light=tint.rgb*tint.rgb*centre.rgb;
        // Match the near-white spread on the source recordings while retaining the ALBA brightness along the arc.
        vec3 bloom=mix(light,vec3(max(light.r,max(light.g,light.b))),.75);
        outColor=vec4(bloom*(p.endTint.z*halo),tint.a*centre.a);
        return;
    }
    if(p.atlas.x==9. && p.endTint.y>1.){
        float across=(uv.x-p.rect.x)/p.rect.z;
        // Measure the falloff across the strand in normalized viewport pixels.
        float slope=length(vec2(dFdx(across),dFdy(across)));
        float distance720=abs(across)*p.endTint.z/max(slope,1e-6);
        vec4 center=sampleAtlas(vec2(p.rect.x,uv.y),size);
        float halo=exp2(-.18*distance720)*(1.-smoothstep(7.,14.,distance720));
        halo*=1.-smoothstep(.35,.5,abs(across));
        outColor=vec4(tint.rgb*tint.rgb*center.rgb*(.14*halo),tint.a*center.a);
        return;
    }
    bool touchDissolve=p.atlas.x==22. && p.endTint.w>0.;
    vec4 t=touchDissolve?sampleCutoutWave(uv,ivec2(0),size,size,vec4(1.,.12,.5,1.),p.endTint.z*vec2(.3,.5)):
                         sampleAtlas(uv,size);
    if(p.atlas.x==25.){
        // The scroll tail's MSK4 alpha contains both veins and the softer fringe.
        // Match the cyan-white fringe after GU's additive exposure conversion.
        vec3 light=tint.rgb*tint.rgb;
        light.r=mix(light.r,min(light.g,light.b),.29);
        float vein=pow(t.a,4.84);
        float fringe=pow(t.a,2.6)-vein;
        outColor=vec4(light*(3.*vein+1.8*fringe),tint.a);
    }else if(p.atlas.x==24.){
        // Aiki's source Cutout maps have broad blue shoulders and a pale core.
        // Use softer coverage than the Iai charge so those shoulders stay visible.
        float coverage=t.a*t.a;
        vec3 light=tint.rgb*tint.rgb;
        float peak=max(light.r,max(light.g,light.b));
        light=mix(light,vec3(peak),.64*smoothstep(.56,.97,t.a));
        outColor=vec4(.70*light*t.rgb,tint.a*coverage);
    }else if(p.atlas.x==22.){
        // Touch_Impact stores the branch silhouette in ALPG alpha.
        float coverage=touchDissolve?cutoutCorrection(t.a,tint.a):pow(t.a,p.endTint.x);
        vec3 red=tint.rgb*tint.rgb;
        float core=smoothstep(.34,.92,coverage);
        vec3 light=mix(red,vec3(red.r,.76*red.r,.48*red.r),core);
        float sceneCoverage=1.-exp2(-2.6*coverage);
        outColor=vec4(6.*light*t.rgb,sceneCoverage*(touchDissolve?p.endTint.w:tint.a));
    }else if(p.atlas.x==21.){
        // Water Moon 9220 uses AlphaPow=2 on the ALBA map and enables vertex alpha.
        float coverage=t.a*t.a*tint.a;
        vec3 light=tint.rgb*tint.rgb*t.rgb;
        // Match the white centre and cyan shoulder in the MOT127 F18 recording.
        float core=smoothstep(.12,.57,coverage);
        light=mix(light,vec3(max(light.g,light.b)),core*.96);
        float sceneCoverage=1.-exp2(-3.2*coverage);
        outColor=vec4(1.8*light,sceneCoverage);
    }else if(p.atlas.x==15. || p.atlas.x==16.){
        // Spirit Mesh uses BaseMapPow=1 and AlphaPow=1 on its ALBA texture.
        outColor=vec4(tint.rgb*tint.rgb*t.rgb,tint.a*t.a);
    }else if(p.atlas.x==14.){
        // IAM supplies luminance and a separate cutout coverage channel.
        float mask=pow(t.a,4.84);
        vec3 light=tint.rgb*tint.rgb*t.r*.5;
        if(p.endTint.x>0.){
            // Match the lavender shoulder of the source Sakura beam after GU bloom.
            float fringe=1.-smoothstep(.28,.84,t.r*mask);
            light.rg*=mix(vec2(1.),p.endTint.xy,fringe);
        }
        outColor=vec4(light,mask*tint.a);
    }else if(p.atlas.x==18.){
        // Foresight's star and streak use source cutout coverage and texture intensity.
        float opacity=tint.a*tint.a;
        outColor=vec4(tint.rgb*tint.rgb*t.rgb,t.a*opacity);
    }else if(p.atlas.x==19.){
        float mask=pow(t.b,2.2*p.endTint.x)*pow(t.a,4.84);
        outColor=vec4(tint.rgb,mask*tint.a);
    }else if(p.atlas.x==13.){
        // The scene multiply isolates the specular part of Billboard3DCutoutDi.
        float mask=pow(t.b,2.2*p.endTint.x)*pow(t.a,4.84)*tint.a;
        outColor=vec4(tint.rgb*mask,0.);
    }else if(p.atlas.x==12.){
        // Harvest Moon's ALBA map supplies light intensity as well as coverage.
        float coverage=t.a>0.?pow(t.a,p.endTint.x):0.;
        outColor=vec4(tint.rgb*tint.rgb*t.rgb,tint.a*coverage);
    }else if(p.atlas.x==9.){
        outColor=vec4(tint.rgb*tint.rgb*t.rgb*p.endTint.x,tint.a*t.a);
    }else if(p.atlas.x==3.){
        // EPV 100 Cutout uses the ALBA light texture as well as its coverage.
        float coverage=pow(t.a,4.84);
        outColor=vec4(tint.rgb*t.rgb*3.,tint.a*coverage);
    }else if(p.atlas.x==4.){
        // Billboard3DAdAcPd passes the lifetime-adjusted AlphaCorrection
        // through its depth pass. Use continuous coverage for GU's additive pass.
        float coverage=cutoutCorrection(t.a,tint.a);
        outColor=vec4(tint.rgb*t.rgb,tint.a*coverage);
    }else{
        outColor=vec4(tint.rgb*t.rgb,tint.a*t.a);
    }
}
