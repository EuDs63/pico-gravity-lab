#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#ifndef GRAVITY_AUDIO_TEST
#include <aaudio/AAudio.h>
#include <android/log.h>
#endif

namespace {
constexpr int rate=48000;
constexpr float turn=6.28318531f;
std::atomic<uint64_t> controls{0};
struct Stereo { float l,r; };
struct Osc {
    float phase=0;
    float next(float hz){
        phase+=hz/rate;
        if(phase>=1)phase-=1;
        return sinf(turn*phase);
    }
};
struct Bell {
    float gain=0,hz=0,pan=0;
    Osc a,b,c;
    void hit(float pitch,float stereo,float strength){
        hz=pitch;pan=stereo;gain=strength;
        a={};b={};c={};
    }
    void ring(Stereo& out){
        if(gain<.00002f)return;
        float v=gain*(a.next(hz)+.32f*b.next(hz*2.012f)+.08f*c.next(hz*4.03f));
        out.l+=v*(1-pan);
        out.r+=v*(1+pan);
        gain*=.999974f;
    }
};
struct Mix {
    static constexpr int capacity=rate*6;
    // A real stereo delay line also lets the sound run backwards.
    std::array<Stereo,capacity> tape{};
    int cursor=0, available=0, voice=0, countdown=rate/3, tone=0;
    float left=0,right=0,spin=0,height=.5f,pan=0,fade=0,blend=1;
    bool rewind=false;
    Stereo previous{},edge{};
    Bell bells[8];
    Osc drone,fifth,mist,low,high,shimmer,sweep,pulse,windL,windR;
    void hit(float hz,float p,float gain){
        bells[voice].hit(hz,p,gain);
        voice=(voice+1)%8;
    }
    Stereo next(){
        static constexpr float melody[]={440,659.255f,880,987.77f,659.255f,554.37f,329.628f,493.884f};
        if(--countdown<=0){
            hit(melody[tone],tone%2?.46f:-.46f,.022f);
            countdown=rate*(tone%3==1?4:3);tone=(tone+1)%8;
        }
        const float lfo=pulse.next(.117f);
        float air=.023f*drone.next(109.98f)+.017f*fifth.next(164.814f)+.009f*mist.next(220.07f);
        air*=.72f+.27f*lfo;
        float deep=.085f*right*low.next(110.f-26.f*spin+6.f*height);
        deep+=.05f*spin*sweep.next(55.f+.46f*lfo);
        float bright=.049f*left*high.next(216.f+55.f*height);
        bright+=.017f*left*shimmer.next(440.f+33.f*height+.4f*lfo);
        float p=.66f*pan;
        Stereo out{air+.014f*windL.next(329.36f)+(bright+deep)*(1-p),
                   air+.014f*windR.next(329.93f)+(bright+deep)*(1+p)};
        for(auto& bell:bells)bell.ring(out);
        return out;
    }
    void render(float* output,int frames){
        uint64_t word=controls.load(std::memory_order_relaxed);
        auto take=[&](){float v=float(word&255)/255;word>>=8;return v;};
        float l=take(),r=take(),s=take(),back=take(),p=take()*2-1,h=take();
        if((back>.5f)!=rewind){
            rewind=!rewind;edge=previous;blend=0;
        }
        for(int i=0;i<frames;++i){
            auto follow=[](float& level,float v){level+=(v-level)*.0018f;};
            float l0=left,r0=right;
            follow(left,l);follow(right,r);follow(spin,s);
            follow(pan,p);follow(height,h);
            if(!rewind){
                if(l0<.25f&&left>=.25f)hit(659.255f,-.41f,.054f);
                if(r0<.25f&&right>=.25f)hit(329.628f,.41f,.061f);
            }
            Stereo out={};
            if(rewind){
                if(available>0){
                    cursor=cursor==0?capacity-1:cursor-1;
                    out=tape[cursor];--available;
                    if(available<960){out.l*=available/960.f;out.r*=available/960.f;}
                }
            }else{
                out=next();
                tape[cursor]=out;
                cursor=(cursor+1)%capacity;
                available=std::min(available+1,capacity);
            }
            blend=std::min(1.f,blend+.0021f);
            out.l=edge.l+(out.l-edge.l)*blend;
            out.r=edge.r+(out.r-edge.r)*blend;
            previous=out;
            fade=std::min(1.f,fade+.00031f);
            auto soft=[&](float sample){return fade*sample/sqrtf(1.f+4.f*sample*sample);};
            *output++=soft(out.l);*output++=soft(out.r);
        }
    }
};
} // namespace

void mixGravity(float left,float right,float spin,float rewind,float pan,float height){
    uint64_t word=0;
    for(float value:{height,.5f+.5f*pan,rewind,spin,right,left}){
        float v=std::isfinite(value)?std::clamp(value,0.f,1.f):0.f;
        word=(word<<8)|uint64_t(v*255+.5f);
    }
    controls.store(word,std::memory_order_relaxed);
}

#ifndef GRAVITY_AUDIO_TEST
namespace {
Mix mixer;
AAudioStream* stream=nullptr;
std::atomic<bool> disconnected{false};
aaudio_data_callback_result_t onData(AAudioStream*,void*,void* buffer,int32_t frames){
    mixer.render(static_cast<float*>(buffer),frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
void onError(AAudioStream*,void*,aaudio_result_t){disconnected.store(true);}
}

void stopAudio(){
    if(!stream)return;
    AAudioStream_requestStop(stream);
    AAudioStream_close(stream);
    stream=nullptr;
}
void startAudio(){
    if(stream&&!disconnected.load())return;
    stopAudio();
    mixer.fade=0;
    mixGravity(0,0,0,0,0,.5f);
    disconnected.store(false);
    AAudioStreamBuilder* builder=nullptr;
    auto status=AAudio_createStreamBuilder(&builder);
    if(status==AAUDIO_OK){
        AAudioStreamBuilder_setDirection(builder,AAUDIO_DIRECTION_OUTPUT);
        AAudioStreamBuilder_setUsage(builder,AAUDIO_USAGE_GAME);
        AAudioStreamBuilder_setPerformanceMode(builder,AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
        AAudioStreamBuilder_setFormat(builder,AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setChannelCount(builder,2);
        AAudioStreamBuilder_setSampleRate(builder,rate);
        AAudioStreamBuilder_setDataCallback(builder,onData,nullptr);
        AAudioStreamBuilder_setErrorCallback(builder,onError,nullptr);
        status=AAudioStreamBuilder_openStream(builder,&stream);
        AAudioStreamBuilder_delete(builder);
    }
    if(status==AAUDIO_OK)status=AAudioStream_requestStart(stream);
    __android_log_print(status==AAUDIO_OK?ANDROID_LOG_INFO:ANDROID_LOG_WARN,
                        "GravityLab","AAudio %s",AAudio_convertResultToText(status));
    if(status!=AAUDIO_OK)stopAudio();
}
#endif
