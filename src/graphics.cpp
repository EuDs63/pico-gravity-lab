#include "scene.h"
#include "shaders.h"
#include "labels.h"
#include <android/log.h>
#include <GLES3/gl3.h>
#include <cstddef>

namespace {
struct Pipeline {
    GLuint program=0;
    GLint vp=-1;
    void create(const char* vertex,const char* fragment){
        program=glCreateProgram();
        for(GLenum stage:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}){
            GLuint sh=glCreateShader(stage);
            const char* code=stage==GL_VERTEX_SHADER?vertex:fragment;
            glShaderSource(sh,1,&code,nullptr);glCompileShader(sh);
            GLint ok=0;
            glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
            if(!ok){
                char info[2048]{};
                glGetShaderInfoLog(sh,sizeof(info),nullptr,info);
                __android_log_print(ANDROID_LOG_ERROR,"GravityLab","Shader compile %s",info);
                glDeleteShader(sh);
                throw 1;
            }
            glAttachShader(program,sh);glDeleteShader(sh);
        }
        glLinkProgram(program);
        GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok){
            char info[2048]{};
            glGetProgramInfoLog(program,sizeof(info),nullptr,info);
            __android_log_print(ANDROID_LOG_ERROR,"GravityLab","Shader link %s",info);
            throw 1;
        }
        vp=location("vp");
    }
    GLint location(const char* name){return glGetUniformLocation(program,name);}
    void bind(const float* matrix){
        glUseProgram(program);glUniformMatrix4fv(vp,1,GL_FALSE,matrix);
    }
};
void vec(GLint id,V p){glUniform3f(id,p.x,p.y,p.z);}
struct Graphics {
    Pipeline stars,quad;
    GLuint vao=0,state=0,palette=0,atlas=0;
    GLint origin,right,pixels,clock,well;
    GLint centre,across,up,args;
    bool coloursReady=false;
    void plane(V p,V x,V y,int type,float t,float alpha,float k){
        if(alpha<=.001f)return;
        vec(centre,p);vec(across,x);vec(up,y);
        glUniform4f(args,t,alpha,k,float(type));
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    }
} g;
}

void initGraphics(){
    g.stars.create(shader::stars,shader::shine);
    g.origin=g.stars.location("origin");g.right=g.stars.location("rightDir");
    g.pixels=g.stars.location("pixels");g.clock=g.stars.location("clock");
    g.well=g.stars.location("well");
    g.quad.create(shader::quad,shader::effect);
    g.centre=g.quad.location("centre");g.across=g.quad.location("across");
    g.up=g.quad.location("up");g.args=g.quad.location("args");
    glGenVertexArrays(1,&g.vao);
    glBindVertexArray(g.vao);
    glGenBuffers(1,&g.state);glGenBuffers(1,&g.palette);
    glBindBuffer(GL_ARRAY_BUFFER,g.state);
    for(int i=0;i<2;++i){
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,3,GL_FLOAT,GL_FALSE,sizeof(Particle),reinterpret_cast<void*>(i*sizeof(V)));
        glVertexAttribDivisor(i,1);
    }
    glBindBuffer(GL_ARRAY_BUFFER,g.palette);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Seed),reinterpret_cast<void*>(offsetof(Seed,rgb)));
    glVertexAttribDivisor(2,1);
    glBindBuffer(GL_ARRAY_BUFFER,0);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1,&g.atlas);
    glBindTexture(GL_TEXTURE_2D,g.atlas);
    glTexImage2D(GL_TEXTURE_2D,0,GL_R8,512,384,0,GL_RED,GL_UNSIGNED_BYTE,labels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,0);
}

void prepare(const Scene& s){
    if(!g.coloursReady){
        glBindBuffer(GL_ARRAY_BUFFER,g.palette);
        glBufferData(GL_ARRAY_BUFFER,s.seeds.size()*sizeof(Seed),s.seeds.data(),GL_STATIC_DRAW);
        g.coloursReady=true;
    }
    glBindBuffer(GL_ARRAY_BUFFER,g.state);
    glBufferData(GL_ARRAY_BUFFER,s.cloud.size()*sizeof(Particle),s.cloud.data(),GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER,0);
}

void render(const Scene& s,const float* vp,V eye){
    bool mr=s.mr&&!s.inside;
    if(mr)glClearColor(0,0,0,0);else glClearColor(.006f,.010f,.039f,1);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    drawHands(s,vp,eye);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,g.atlas);
    glBindVertexArray(0);
    const V up={0,1,0};
    if(mr){
        g.quad.bind(vp);
        glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        g.plane(s.origin-s.back*.16f,s.right*.925f,up*.70f,0,0,1,0);
    }

    g.stars.bind(vp);
    glBindVertexArray(g.vao);
    GLint bounds[4];glGetIntegerv(GL_VIEWPORT,bounds);
    vec(g.origin,s.origin);vec(g.right,s.right);
    glUniform2f(g.pixels,float(bounds[2]),float(bounds[3]));
    glUniform2f(g.clock,float(fmod(s.time,3600.)),s.rewinding?-1.f:1.f);
    const Field& a=s.fields[1];
    glUniform4f(g.well,s.focus.x,s.focus.y,s.focus.z,s.density);
    glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_COLOR,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,GLsizei(s.cloud.size()));
    glBindVertexArray(0);

    glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    g.quad.bind(vp);
    auto marker=[&](V p,float size,int mode,float opacity,float amount){
        V z=unit(s.head-p);
        V x=unit(cross(up,z)),y=cross(z,x);
        g.plane(p,x*size,y*size,mode,s.age,opacity,amount);
    };
    for(int i=0;i<2;++i){
        auto& f=s.fields[i];
        if(f.strength>.001f)marker(s.world(f.p),.137f,i?1:2,f.strength,smooth((f.hold-.22f)/.73f));
    }
    if(s.rewinding||s.close>.04f){
        V p=s.world((s.fields[0].p+s.fields[1].p)*.5f)+up*.035f;
        marker(p,.107f,3,smooth(s.close*6),s.rewinding?sat(s.left()/5.f):sat(s.close/.265f));
    }
    if(s.open>.18f){
        V p=(s.hands[0].joints[0]+s.hands[1].joints[0])*.5f+up*.13f;
        marker(p,.080f,5,smooth((s.open-.18f)*5.f),sat(s.open/1.35f));
    }
    if(s.hint>0&&!s.rewinding){
        // World-locked, below the galaxy. Fade when the user engages.
        float opacity=smooth(s.hint)*smooth(s.age*2)*(1-.83f*std::max(s.fields[0].strength,a.strength));
        V p=s.origin+V{0,-.185f,0}+s.back*.157f;
        V axis=unit(up-s.back*.48f);
        auto hint=[&](float x,float y,int row,float k){
            g.plane(p+s.right*x+axis*y,s.right*.144f,axis*.018f,4,0,k*opacity,float(row));
        };
        if(!s.handAccess)hint(0,0,4,1);
        else{
            hint(-.104f,0,0,1);
            hint(.104f,0,1,1);
            float next=smooth((s.age-6.f)*2.f);
            hint(0,-.042f,2,1-next);
            hint(0,-.042f,s.mr?3:5,next);
        }
    }
    glBindTexture(GL_TEXTURE_2D,0);
    glUseProgram(0);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}
void shutdownGraphics(){
    glDeleteTextures(1,&g.atlas);glDeleteVertexArrays(1,&g.vao);
    glDeleteBuffers(1,&g.state);glDeleteBuffers(1,&g.palette);
    glDeleteProgram(g.stars.program);glDeleteProgram(g.quad.program);
    g=Graphics{};
}
