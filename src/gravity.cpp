#include "scene.h"

namespace {
constexpr float tau=6.283185307f;
const V along=unit({1,.19f,0});
const V across=unit({.095f,-.50f,.87f});
const V normal=cross(across,along);
struct Random {
    uint32_t state=8616437;
    float operator()(){
        state^=state<<13; state^=state>>17; state^=state<<5;
        return (state>>8)*(1.f/16777216.f);
    }
    float bell(){return (*this)()+(*this)()+(*this)()-1.5f;}
};
void generate(Scene& s){
    Random rand;
    s.seeds.reserve(N);
    s.cloud.resize(N);
    for(int i=0;i<N;++i){
        // Overlapping logarithmic arms, dust lanes, a warm inner bulge
        // and a sparse 3D halo.
        float t=rand(), r=.015f+.535f*powf(t,.84f);
        int arm=i%4;
        float a=arm*1.5708f+2.48f*logf(1+r*8.f);
        float scatter=rand();
        float h=rand.bell()*(.010f+.040f*t);
        a+=rand.bell()*(.23f+.12f*t+.015f/r)+.07f*sinf(r*65.f+arm*3.f);
        if(scatter<.28f){a+=rand.bell()*1.35f;h*=1.7f;}
        if(scatter<.082f){a=tau*rand();h=rand.bell()*.30f;r*=1.35f;}
        if(scatter>.91f){r=.11f*rand();a=tau*rand();h=rand.bell()*.072f;}
        if(arm>=2 && scatter>.1f && scatter<.86f)r*=.84f;
        int group=int(rand()*16);
        V orbit{r*cosf(a),r*sinf(a),h};
        float tone=sat((r-.088f+.055f*rand.bell()+.038f*sinf(a*3.f))/.30f);
        V c=mix({1,.60f,.22f},{1,.24f,.15f},smooth(tone*3));
        c=mix(c,{.41f,.23f,1},smooth((tone-.16f)*2.35f));
        c=mix(c,{.035f,.69f,1},smooth((tone-.58f)*2.5f));
        if(rand()<.18f)c=mix(c,{1,.9f,.66f},.66f);
        if(rand()<.14f)c=mix(c,{.3f,1,.88f},.63f);
        float size=.00045f+.0015f*powf(rand(),3.f);
        if(rand()<.009f)size=.0029f+.001f*rand();
        if(rand()<.032f)size=-.020f-.015f*rand();
        s.seeds.push_back({orbit,group,c,size});
    }
}

void centre(Scene& s){
    V dir={s.facing.x,0,s.facing.z};
    if(dir.len()<.15f)dir={0,0,-1};
    s.back=unit(dir)*-1;
    s.right=cross({0,1,0},s.back);
    s.origin=s.head-s.back*.765f+V{0,-.111f,0};
}
// The untended galaxy rotates in an analytic orbit. Particle velocities
// are stored relative to it so a disturbed arm can gather itself again.
void orbits(V* x,V* y,double time){
    float phase=float(fmod(time*.174,6.283185307));
    for(int i=0;i<16;++i){
        float a=phase+.084f*sinf(float(fmod(.55*time,6.283185307))+i*.66f);
        float c=cosf(a), sn=sinf(a);
        x[i]=along*c+across*sn; y[i]=across*c-along*sn;
    }
}
V home(const Seed& a,const V* x,const V* y){
    return x[a.group]*a.orbit.x+y[a.group]*a.orbit.y+normal*a.orbit.z;
}

void integrate(Scene& s,float dt){
    V x[16],y[16],xx[16],yy[16];
    orbits(x,y,s.time);
    orbits(xx,yy,s.time+dt);
    const auto& attract=s.fields[1];const auto& repel=s.fields[0];
    const float power=attract.strength;
    const float force=repel.strength;
    const float spin=smooth((attract.hold-.22f)/.73f);
    const float active=std::max(power,force);
    const float spring=5.5f-3.9f*active;
    const float drag=expf(-dt*(2.6f-1.12f*active));
    for(int i=0;i<N;++i){
        const Seed& seed=s.seeds[i];
        Particle& p=s.cloud[i];
        V target=home(seed,x,y);
        if(dt==0){p={target,{}};continue;}
        V a=(target-p.p)*spring;
        if(power>.001f){
            V d=attract.p-p.p;
            float r2=dot(d,d);
            float q=1.f/(.008f+r2);
            float local=std::min(1.f,.025f*q);
            float push=1.f-1.3f*std::max(0.f,1.f-r2/.0042f);
            // Softened point mass, angular entrainment and a moving source.
            V radial=d*(push*q*sqrtf(q)*(.32f+.19f*spin));
            V swirl=cross(d,normal)*(q*(.14f+.36f*spin));
            V transfer=(attract.velocity-p.v)*(local*2.65f);
            a=a+(radial+swirl+transfer)*power;
        }
        if(force>.001f){
            V d=p.p-repel.p;
            float q=1.f/(.013f+dot(d,d));
            a=a+d*(force*.405f*q*sqrtf(q));
        }
        p.v=limit((p.v+a*dt)*drag,2.0f);
        p.p=p.p+(home(seed,xx,yy)-target)+p.v*dt;
    }
    s.time+=dt;
}

void hands(Scene& s,float dt){
    bool open[2]={};
    for(int i=0;i<2;i++){
        auto& h=s.hands[i];auto& f=s.fields[i];
        V thumb=h.joints[5],index=h.joints[10];
        V pinch=(thumb+index)*.5f;
        float gap=(thumb-index).len();
        float distance=(pinch-s.head).len();
        bool valid=h.active && distance>.16f && distance<1.35f && gap<.25f;
        bool down=valid && gap<(f.down?.042f:.026f);
        open[i]=valid&&gap>.065f;
        if(down){
            V src=s.local(pinch+unit(pinch-s.head)*.115f+V{0,.047f,0});
            if(!f.down || (src-f.p).len()>.20f){
                f.p=src;f.velocity={};
            }else{
                V old=f.p;
                f.p=mix(f.p,src,1-expf(-dt*34));
                f.velocity=mix(f.velocity,limit((f.p-old)*(1.f/dt),1.9f),1-expf(-dt*19));
            }
        }else f.velocity={};
        f.down=down;
        f.hold=down?f.hold+dt:0.f;
    }
    auto& l=s.fields[0];auto& r=s.fields[1];
    bool pair=l.down&&r.down;
    bool together=pair && (l.p-r.p).len()<(s.rewinding?.34f:.235f);
    if(s.locked && !l.down && !r.down)s.locked=false;
    s.close=together&&!s.locked?s.close+dt:0;
    if(!s.rewinding && s.close>.265f && s.left()>.10f){
        s.rewinding=true;
        s.remember();
    }
    if(s.rewinding && !together){
        s.fork();s.locked=true;s.cooldown=1;
    }
    s.cooldown=std::max(0.f,s.cooldown-dt);
    bool clasp=open[0]&&open[1]&&s.cooldown==0 &&
        (s.hands[0].joints[0]-s.hands[1].joints[0]).len()<.21f;
    if(!clasp)s.toggleLatch=false;
    s.open=clasp&&!s.toggleLatch?s.open+dt:0;
    if(s.open>1.35f){
        s.toggleLatch=true;
        s.open=0;
        if(s.mr)s.inside=!s.inside;
        centre(s);
        s.hint=6;
    }
    for(int i=0;i<2;++i){
        auto& f=s.fields[i];
        bool active=f.down&&!s.locked&&!together&&!s.rewinding;
        f.strength=active?std::min(1.f,f.strength+dt*7):std::max(0.f,f.strength-dt*13);
        if(!s.hands[i].active||s.rewinding)f.strength=0;
    }
}
} // namespace

void Scene::remember(){
    if(count && time-at(count-1).time<1.e-6)return;
    if(count==historySize){first=(first+1)%historySize;--count;}
    Echo& e=at(count++);e.time=time;e.cloud=cloud;
    e.focus=focus;e.density=density;
}

void Scene::reverse(double dt){
    if(!count)return;
    time=std::max(tape[first].time,time-dt);
    while(count>1 && at(count-2).time>=time)--count;
    if(count==1){
        cloud=tape[first].cloud;focus=tape[first].focus;
        density=tape[first].density;return;
    }
    const Echo& a=at(count-2);const Echo& b=at(count-1);
    float t=float((time-a.time)/(b.time-a.time));
    focus=mix(a.focus,b.focus,t);
    density=a.density+(b.density-a.density)*t;
    for(int i=0;i<N;++i){
        cloud[i].p=mix(a.cloud[i].p,b.cloud[i].p,t);
        cloud[i].v=mix(a.cloud[i].v,b.cloud[i].v,t);
    }
    // Drop the newer keyframe only on release, not mid-interpolation.
}
void Scene::fork(){
    if(count && at(count-1).time>time)--count;
    remember();
    rewinding=false;
}

void step(Scene& s,float dt,V head,V forward){
    s.head=head;s.facing=forward;
    if(!s.ready){
        generate(s);centre(s);integrate(s,0);s.remember();
        s.ready=true;s.hint=13;
    }
    if(!(dt>0)){
        if(s.rewinding)s.fork();
        s.fields[0]={};s.fields[1]={};s.close=0;s.open=0;
        return;
    }
    dt=std::min(dt,.055f);
    if(s.age==0)centre(s);
    s.age+=dt;s.hint=std::max(0.f,s.hint-dt);
    hands(s,dt);
    if(s.rewinding)s.reverse(dt);
    else{
        int n=int(ceilf(dt*70));
        for(int i=0;i<n;i++)integrate(s,dt/n);
        // Let the clustered core disperse before lifting the exposure.
        auto& r=s.fields[1];
        if(r.strength>s.density||r.strength>.92f)s.focus=r.p;
        s.density=std::max(r.strength,s.density-dt*2.8f);
        if(!s.count || s.time-s.at(s.count-1).time>=.049)s.remember();
    }
    const auto& l=s.fields[0];const auto& r=s.fields[1];
    V source=s.world(l.p*l.strength+r.p*r.strength);
    V axis=unit(cross(forward,{0,1,0}));
    float pan=dot(unit(source-head),axis);
    mixGravity(l.strength,r.strength,smooth(r.hold-0.3f)*r.strength,
        s.rewinding?1.f:0.f,pan,sat(.5f+source.y-s.origin.y));
}
