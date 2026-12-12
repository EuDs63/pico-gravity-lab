#pragma once
namespace shader {
// Each instance is a camera-aligned capsule. Motion streaks are projected
// per eye in pixels so particle cores remain visible at long distances.
constexpr auto stars=R"(#version 300 es
precision highp float;
layout(location=0) in vec3 pos;
layout(location=1) in vec3 velocity;
layout(location=2) in vec4 tint;
uniform mat4 vp;
uniform vec3 origin;
uniform vec3 rightDir;
uniform vec2 pixels;
uniform vec2 clock;
uniform vec4 well;
out mediump vec2 uv;
flat out mediump vec3 light;
flat out mediump vec3 shape;
vec3 rotate(vec3 p){
    return rightDir*p.x+vec3(-rightDir.z*p.z,p.y,rightDir.x*p.z);
}
void main(){
    vec4 p=vp*vec4(origin+rotate(pos),1.);
    float w=max(.12,p.w);
    float scale=.5*pixels.y*length(vec3(vp[0].y,vp[1].y,vp[2].y))/w;
    vec2 corner=vec2(gl_VertexID%2,gl_VertexID/2)*2.-1.;
    float sparkle=.84+.16*sin(float(gl_InstanceID%139)*11.47+clock.x*(1.8+80.*abs(tint.w)));
    float visibility=smoothstep(.15,.31,p.w);
    float d=length(pos-well.xyz);
    float core=well.w*(1.-smoothstep(.086,.19,d));
    float speed=length(velocity);
    vec3 rgb=mix(tint.rgb,vec3(1.,.42,.12),core*.76);
    rgb=mix(rgb,vec3(.26,.99,1.),smoothstep(.35,1.8,speed)*.34);
    if(clock.y<0.)rgb=mix(rgb,vec3(.58,.75,1.),.6);
    vec2 offset;
    if(tint.w<0.){
        // Wider Gaussian dust sprites join the stars into luminous lanes.
        float R=min(65.,abs(tint.w)*scale);
        offset=corner*R; uv=corner;
        light=rgb*visibility*.158*(1.-.92*core);
        shape=vec3(-1.,0.,0.);
    }else{
        vec4 v=vp*vec4(rotate(velocity),0.);
        vec2 axis=(v.xy-p.xy*(v.w/w))*pixels*(.5/w)*clock.y;
        float len=length(axis);
        vec2 dir=len>.001?axis/max(.001,len):vec2(1.,0.);
        float r=clamp(tint.w*scale,.90,4.2);
        float tail=min(22.,len*.015*(1.-.75*core));
        float glint=step(.0028,tint.w);
        vec2 halfSize=vec2(2.52+glint*3.)*r;
        vec2 local=corner*halfSize+vec2((corner.x-1.)*.5*tail,0.);
        offset=dir*local.x+vec2(-dir.y,dir.x)*local.y;
        uv=local/r;
        float power=clamp(.13+tint.w*290.,.22,1.16)*sparkle;
        light=rgb*visibility*power*(1.-.89*core);
        shape=vec3(tail/r,glint,speed);
    }
    gl_Position=p+vec4(2.*offset*w/pixels,0.,0.);
}
)";
constexpr auto shine=R"(#version 300 es
precision mediump float;
in vec2 uv;
flat in vec3 light;
flat in vec3 shape;
out vec4 colour;
void main(){
    vec3 c;
    if(shape.x<0.){
        float r2=dot(uv,uv);
        c=light*max(0.,exp(-3.45*r2)-.032);
    }else{
        vec2 closest=vec2(uv.x-clamp(uv.x,-shape.x,0.),uv.y);
        float d=dot(closest,closest);
        float head=dot(uv,uv);
        float tail=.13+.87*smoothstep(-shape.x-1.,.0,uv.x);
        float streak=(exp(-d*1.7)+.142*exp(-d*.32))*tail;
        float hot=exp(-head*2.8);
        float crossGlow=shape.y*exp(-abs(uv.x*uv.y)*2.8-head*.063);
        c=light*(streak+crossGlow*.68)+max(max(light.x,light.y),light.z)*hot*.48;
    }
    c=min(c,vec3(1.));
    colour=vec4(c,max(c.r,max(c.g,c.b)));
}
)";

constexpr auto quad=R"(#version 300 es
precision highp float;
uniform mat4 vp;
uniform vec3 centre,across,up;
out vec2 uv;
void main(){
    uv=vec2(gl_VertexID%2,gl_VertexID/2)*2.-1.;
    gl_Position=vp*vec4(centre+across*uv.x+up*uv.y,1.);
}
)";
constexpr auto effect=R"(#version 300 es
precision highp float;
uniform vec4 args; // time, opacity, amount, mode
uniform mediump sampler2D letters;
in vec2 uv;
out vec4 colour;
const float tau=6.283185307;
float ring(float d, float at, float sharp){return exp(-abs(d-at)*sharp);}
vec4 luminous(vec3 c){
    c=clamp(c,0.,1.);
    return vec4(c,max(c.r,max(c.g,c.b)));
}
void main(){
    float t=args.x,k=args.z;
    int mode=int(args.w);
    float d=length(uv);
    if(mode==0){
        float a=(1.-smoothstep(.05,.98,d))*.62;
        colour=vec4(vec3(.014,.012,.05)*a,a);
    }else if(mode==1){
        // Tilted accretion disc, near and far arcs split at the shadow.
        vec2 p=mat2(.966,-.259,.259,.966)*uv;
        float r=.09+.162*k;
        float x=p.x;
        float y=p.y;
        float shadow=1.-smoothstep(r-.005,r+.007,d);
        float lens=exp(-abs(d-r)*9.);
        float bend=.22*k*exp(-x*x*7.)*smoothstep(-.02,.13,y);
        vec2 q=vec2(x,(y-bend)*3.7);
        float rad=length(q);
        float az=atan(q.y,q.x+.000001);
        float phase=az*5.-t*8.+rad*24.;
        float grain=.68+.19*sin(phase)+.12*sin(2.*phase-rad*75.)+.11*sin(6.*phase+rad*182.);
        float disk=(.29*ring(rad,.45,6.)+.71*ring(rad,.427,18.)+.16*ring(rad,.64,29.))*grain;
        disk*=1.-smoothstep(.60,.99,rad);
        float veil=1.-shadow*smoothstep(-.065,.003,y);
        float rim=.86*ring(d,r,148.)+.35*lens;
        float front=1.-smoothstep(-.05,.0,y);
        vec3 c=vec3(1.,.39,.105)*(rim+disk*(1.4-x)*veil*1.62);
        c+=vec3(1.,.76,.49)*(.83*ring(d,r,234.)+disk*disk*front);
        c+=vec3(.15,.24,.7)*ring(d,r+.018,44.);
        colour=luminous(c);
        colour.a=max(shadow,colour.a);
    }else if(mode==2){
        float phase=fract(t*.9);
        float radius=.18+phase*.76;
        float wave=ring(d,radius,54.)*(1.-phase);
        float a=.75*ring(d,.18,120.)+.58*wave+.21*exp(-5.*d)+.5*ring(d,.24,34.);
        float core=exp(-d*d*340.);
        colour=luminous(vec3(.16,.85,1.)*a+vec3(.68,.93,1.)*core);
    }else if(mode==3 || mode==5){
        float a=atan(uv.x,uv.y+.00001);
        float arc=step(fract(a/tau),k);
        float ticks=smoothstep(.87,.98,cos(48.*a));
        float pointer=pow(max(0.,cos(a+(mode==3?t*3.:-t))),7.);
        float shape=ring(d,.76,100.)*(.26+arc*.72)+ring(d,.85,64.)*ticks*.71+pointer*ring(d,.60,45.);
        vec3 hue=mode==3?vec3(.67,.69,1.):vec3(.95,.84,.6);
        colour=luminous(hue*shape);
    }else{
        int row=int(k);
        float width=row<2?.57:.86;
        float box=length(vec2(max(abs(uv.x)-width,0.)*8.,uv.y));
        float mask=1.-smoothstep(.88,.98,box);
        vec3 c=row==0?vec3(.45,.94,1.):row==1?vec3(1.,.77,.43):vec3(.92,.89,1.);
        float label=texture(letters,vec2(.5+.5*uv.x,(k+.5-.5*uv.y)/6.)).r;
        colour=vec4(mix(vec3(.018,.027,.068),c,label)*mask,mask*(.81+.19*label));
    }
    colour*=args.y;
}
)";
} // namespace shader
