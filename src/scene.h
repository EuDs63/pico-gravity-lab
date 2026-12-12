#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <array>

struct V {
    float x=0,y=0,z=0;
    V operator+(V v) const {return {x+v.x,y+v.y,z+v.z};}
    V operator-(V v) const {return {x-v.x,y-v.y,z-v.z};}
    V operator*(float s) const {return {x*s,y*s,z*s};}
    float len() const {return sqrtf(x*x+y*y+z*z);}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V unit(V v){return v*(1.f/std::max(.000001f,v.len()));}
inline V limit(V v,float max){return dot(v,v)>max*max?v*(max/v.len()):v;}
inline float sat(float v){return std::clamp(v,0.f,1.f);}
inline float smooth(float v){v=sat(v);return v*v*(3-2*v);}
inline V mix(V a,V b,float t){return a+(b-a)*t;}

struct Hand {
    bool active=false;
    V joints[26]{};
    float radii[26]{};
    V palmUp{};
};
struct Field {
    bool down=false;
    float hold=0, strength=0;
    V p{},velocity{};
};
struct Particle { V p, v; };
struct Seed {
    V orbit; int group;
    V rgb; float size; // metres, sprite class encoded by sign
};
struct Echo {
    double time=0;
    V focus{};
    float density=0;
    std::vector<Particle> cloud;
};
constexpr int N=24576;
constexpr int historySize=102;
struct Scene {
    bool mr=false, inside=false, ready=false, handAccess=true;
    bool rewinding=false, locked=false, toggleLatch=false;
    Hand hands[2];
    Field fields[2];
    V head{},facing{0,0,-1},origin{},right{1,0,0},back{0,0,1};
    V local(V p) const {V d=p-origin;return {dot(right,d),d.y,dot(back,d)};}
    V world(V p) const {return origin+right*p.x+V{0,p.y,0}+back*p.z;}
    float age=0, close=0, open=0, cooldown=0, hint=0;
    double time=0;
    std::vector<Seed> seeds;
    std::vector<Particle> cloud;
    // Circular history at about 20 Hz. No raw hand or room data is stored.
    std::array<Echo,historySize> tape;
    int first=0, count=0;
    V focus{};
    float density=0;
    Echo& at(int i){return tape[(first+i)%historySize];}
    float left() const {return count?float(time-tape[first].time):0.f;}
    void remember();
    void reverse(double dt);
    void fork();
};

void step(Scene&,float,V,V);
void mixGravity(float left,float right,float spin,float rewind,float pan,float height);
void initGraphics();
void prepare(const Scene&);
void render(const Scene&,const float* viewProj,V eye);
void shutdownGraphics();
void drawHands(const Scene&,const float*,V);
void shutdownHands();
