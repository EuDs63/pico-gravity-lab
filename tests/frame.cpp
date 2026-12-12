#include "scene.h"

extern "C" __declspec(dllexport) void frame(float elapsed,float a,float aspect,int mode,int index){
    Scene s;
    s.mr=mode==1;
    V head{0,.111f,.765f}, focus{};
    auto advance=[&](int count){
        for(int i=0;i<count;++i)step(s,1.f/90,head,{0,0,-1});
    };
    auto pinch=[&](int which,V centre){
        Hand& h=s.hands[which];
        h.active=true;
        h.joints[0]=centre-V{0,.084f,0};
        h.joints[1]=centre-V{0,.14f,0};
        for(int j=2;j<26;++j)h.joints[j]=centre;
    };
    advance(35);
    if(mode==3 || mode==4 || mode==5)pinch(1,{.135f,-.05f,.221f});
    if(mode==4 || mode==6)pinch(0,{-.14f,.02f,.235f});
    advance(int(elapsed*90));
    if(mode==5){
        pinch(0,{-.057f,-.112f,.307f});pinch(1,{.057f,-.112f,.307f});
        advance(58);
    }
    for(auto& h:s.hands)h.active=false; // inspect the field without synthetic hands
    if(mode!=2)s.hint=0;
    float azimuth=a*.017453293f;
    V eye{1.02f*sinf(azimuth),.17f,1.02f*cosf(azimuth)};
    float f=2.0f;
    if(mode==2){eye=head;focus={0,-.054f,0};f=1.34f;}
    if(index>0)eye=head;
    V z=unit(eye-focus),x=unit(cross({0,1,0},z)),y=cross(z,x);
    float nearClip=.032f,farClip=100;
    float b=(nearClip+farClip)/(nearClip-farClip),d=2*nearClip*farClip/(nearClip-farClip);
    x=x*(f/aspect);y=y*f;
    float vp[]={x.x,y.x,b*z.x,-z.x,x.y,y.y,b*z.y,-z.y,x.z,y.z,b*z.z,-z.z,
        -dot(x,eye),-dot(y,eye),d-b*dot(z,eye),dot(z,eye)};
    initGraphics();prepare(s);
    render(s,vp,eye);
    shutdownHands();shutdownGraphics();
}
