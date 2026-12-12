#include "scene.h"
#include <cassert>
#include <cstdio>
#include <limits>
void mixGravity(float l,float r,float,float,float pan,float h){
    assert(l>=0 && l<=1 && r>=0 && r<=1);
    assert(fabsf(pan)<1.001f && h>=0 && h<=1);
}
namespace {
constexpr V head{0,.111f,.765f};
constexpr V front{0,0,-1};
void setHand(Scene& s,int i,V p,float gap=.013f){
    Hand& h=s.hands[i];
    h.active=true;
    h.joints[0]=p+V{0,-.062f,0};
    h.joints[5]=p-V{gap*.5f,0,0};
    h.joints[10]=p+V{gap*.5f,0,0};
}
void run(Scene& s,int rate,float seconds){
    for(int k=0;k<int(roundf(rate*seconds));++k)step(s,1.f/rate,head,front);
}
float distance(const Scene& s,V q){
    double sum=0;
    for(const auto& p:s.cloud){
        sum+=(p.p-q).len();
        assert(p.p.len()<4 && p.v.len()<=2.001f);
    }
    return float(sum/N);
}
void interaction(int hz){
    Scene s;
    s.mr=true;
    run(s,hz,.3f);
    assert(s.ready && s.cloud.size()==N && s.seeds.size()==N);
    assert((s.origin-V{}).len()<.0001f);
    float baseline=distance(s,{});
    assert(baseline>.17f && baseline<.42f);
    V centre={0,-.04f,.15f};
    setHand(s,1,centre);
    run(s,hz,.94f);
    float gathered=distance(s,s.fields[1].p);
    assert(s.fields[1].hold>.92f && gathered<.60f*baseline);
    // Re-entry threshold is deliberately below the release threshold.
    setHand(s,1,centre,.033f);run(s,hz,.07f);
    assert(s.fields[1].down);
    setHand(s,1,centre,.05f);run(s,hz,.11f);
    assert(!s.fields[1].down && s.fields[1].strength==0);
    setHand(s,1,centre,.033f);run(s,hz,.05f);assert(!s.fields[1].down);
    s.hands[1].active=false;
    run(s,hz,2.8f);
    assert(fabsf(distance(s,{})-baseline)<.025f);

    setHand(s,0,centre);
    run(s,hz,.8f);
    float scattered=distance(s,s.fields[0].p);
    assert(scattered>1.32f*baseline);
    setHand(s,0,{-.17f,0,.22f});
    setHand(s,1,{.17f,0,.22f});
    run(s,hz,.62f);
    assert(!s.rewinding && s.fields[0].strength==1 && s.fields[1].strength==1);
    for(int i=0;i<hz/4;++i){
        setHand(s,1,{.17f+.14f*i/(hz/4),.03f,.22f});
        step(s,1.f/hz,head,front);
    }
    assert(s.fields[1].velocity.x>.25f);
    // The tape wraps. Rewinding must restore actual stored trajectories.
    run(s,hz,.9f);
    assert(s.count==historySize && s.left()>4.9f && s.left()<6.f);
    const Echo saved=s.at(s.count-6);
    setHand(s,0,{-.06f,-.07f,.25f});setHand(s,1,{.06f,-.07f,.25f});
    run(s,hz,.39f);
    assert(s.rewinding && s.fields[0].strength==0 && s.fields[1].strength==0);
    assert(s.time>=saved.time);
    s.reverse(s.time-saved.time);
    for(int i=0;i<N;++i){
        assert((s.cloud[i].p-saved.cloud[i].p).len()<.00001f);
        assert((s.cloud[i].v-saved.cloud[i].v).len()<.00001f);
    }
    // A release between keyframes must discard the stale future.
    s.reverse(.017);
    auto cut=s.time;
    s.hands[0].active=false;run(s,hz,.04f);
    assert(!s.rewinding && s.locked && s.fields[1].strength==0 && s.time>cut);
    for(int i=1;i<s.count;++i)assert(s.at(i).time>s.at(i-1).time);
    assert(s.at(s.count-1).time<=s.time);
    s.hands[1].active=false;run(s,hz,.17f);assert(!s.locked);
    setHand(s,1,centre);run(s,hz,.17f);
    assert(s.fields[1].strength==1);
    s.hands[1].active=false;step(s,1.f/hz,head,front);
    assert(s.fields[1].strength==0);
    run(s,hz,1);
    setHand(s,0,{-.056f,-.07f,.25f},.092f);setHand(s,1,{.056f,-.07f,.25f},.092f);
    run(s,hz,1.5f);assert(s.inside);
    run(s,hz,1.55f);assert(s.inside);
    s.hands[1].active=false;run(s,hz,.15f);
    s.hands[1].active=true;run(s,hz,1.46f);assert(!s.inside);

    setHand(s,0,{-.055f,0,.21f});setHand(s,1,{.055f,0,.21f});
    run(s,hz,.6f);assert(s.rewinding);
    s.reverse(95);
    auto oldest=s.time;
    assert(s.count==1 && s.left()==0);
    s.reverse(.05);assert(s.time==oldest);
    step(s,0,head,front);assert(!s.rewinding && s.time==oldest);
    s.hands[0].active=false;s.hands[1].active=false;
    step(s,3.5f,head,front);
    assert(s.time-oldest<=.056);
    std::printf("PASS %3d Hz, radius %.3f m -> attraction %.3f / repulsion %.3f m; rewind, fork, mode, pause\n",hz,baseline,gathered,scattered);
}
void transforms(){
    Scene s;
    V h{4,1.54f,-2};
    step(s,0,h,front);
    step(s,.011f,h,{1,.12f,0});
    assert((s.origin-h-V{.765f,-.111f,0}).len()<.0001f);
    V local{.12f,.23f,-.156f};
    assert((s.local(s.world(local))-local).len()<.00001f);
    V q=s.origin;step(s,.011f,h,front);
    assert((s.origin-q).len()<.00001f);
    setHand(s,0,{0,0,0});step(s,.011f,h,front);
    assert(!s.fields[0].down);
    setHand(s,0,{std::numeric_limits<float>::quiet_NaN(),0,0});
    step(s,.011f,h,front);assert(!s.fields[0].down);
}
}
int main(){
    transforms();
    for(int hz:{60,72,90,120})interaction(hz);
    std::puts("PASS all simulation tests");
}
