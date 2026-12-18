#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 color;
layout(location=0) out vec2 fragUV;
layout(location=1) out vec4 tint;
layout(push_constant) uniform Params { mat4 transform; vec4 atlas; vec4 rect; vec4 tint; vec4 endTint; } p;
const vec2 quad[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,0),vec2(1,1),vec2(0,1));
void main(){
    bool mesh=p.atlas.x==0. || p.atlas.x==9. || p.atlas.x==10. || p.atlas.x==11. || p.atlas.x==12. ||
              p.atlas.x==15. || p.atlas.x==16. || p.atlas.x==17. || p.atlas.x==21.;
    vec2 st=mesh?uv:quad[gl_VertexIndex%6];
    vec3 v=mesh?position:vec3(st.x-.5,.5-st.y,0);
    vec4 vertexColor=mesh?color:vec4(1);
    // The Spirit 1010 material leaves useVertexAlpha disabled. The 1020
    // emitters opt in, so their existing interpolated vertex alpha stays active.
    if(p.atlas.x==15.)vertexColor.a=1.;
    if(p.atlas.x==9. && p.endTint.y>=1.){
        v+=color.rgb*(p.endTint.y-1.);
        vertexColor.rgb=vec3(1.);
    }
    bool strip=p.atlas.x>=5. && p.atlas.x<9.;
    gl_Position=strip ? p.transform[int(st.x)*2+int(st.y)] : p.transform*vec4(v,1.);
    if(p.atlas.x==17.){
        // Extrude the source centreline perpendicular to its projected tangent.
        // Both halo edges retain the depth of the source arc.
        vec4 tangent=p.transform*vec4(color.xyz,0.);
        vec2 direction=tangent.xy*gl_Position.w-gl_Position.xy*tangent.w;
        direction.x*=p.endTint.x;
        vec2 across=vec2(-direction.y,direction.x)/max(length(direction),1e-6);
        across.x/=p.endTint.x;
        gl_Position.xy+=across*p.endTint.y*(2.*st.x-1.);
        vertexColor=vec4(1.);
    }
    gl_Position.y=-gl_Position.y;
    fragUV=p.rect.xy+st*p.rect.zw;
    tint=p.atlas.x==2. || (strip && p.atlas.x!=7.) ? mix(p.tint,p.endTint,st.x) : p.tint*vertexColor;
}
