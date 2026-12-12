#define GRAVITY_AUDIO_TEST
#include "../src/audio.cpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <limits>

namespace {
Mix synth;
float peak=0,maxStep=0;
std::vector<float> sound(int n){
    std::vector<float> samples(size_t(n)*2);
    for(int i=0;i<n;i+=137)synth.render(samples.data()+2*i,std::min(n-i,137));
    for(int i=0;i<n*2;++i){
        float a=samples[i];
        assert(std::isfinite(a));
        peak=std::max(peak,fabsf(a));
        if(i>1)maxStep=std::max(maxStep,fabsf(a-samples[i-2]));
    }
    return samples;
}
float energy(const std::vector<float>& samples,int ch){
    double e=0;
    for(size_t i=ch;i<samples.size();i+=2)e+=samples[i]*samples[i];
    return sqrtf(float(e*2/samples.size()));
}
} // namespace

int main(){
    mixGravity(0,0,0,0,0,.5f);
    auto room=sound(rate);
    assert(energy(room,0)>.006f && energy(room,1)>.006f);
    mixGravity(0,1,1,0,.93f,.3f);
    auto well=sound(rate);
    assert(energy(well,1)>energy(well,0)*1.3f);
    mixGravity(1,0,0,0,-.96f,.72f);
    auto wave=sound(rate);
    assert(energy(wave,0)>energy(wave,1)*1.3f);
    // In the flat portion of the envelope, the stereo buffer is reversed
    // sample for sample, preserving left and right channels.
    mixGravity(0,0,0,1,0,.5f);
    auto reversed=sound(rate/2);
    for(int i=600;i<rate/2;++i)for(int ch=0;ch<2;++ch){
        assert(fabsf(reversed[i*2+ch]-wave[(rate-i-1)*2+ch])<.000003f);
    }
    mixGravity(1,1,1,0,.2f,.1f);sound(rate*8);
    assert(synth.available==synth.capacity);
    mixGravity(0,0,0,1,.2f,.1f);auto empty=sound(rate*7);
    assert(synth.available==0 && empty.back()==0);
    mixGravity(std::numeric_limits<float>::quiet_NaN(),0,0,0,0,.5f);
    sound(rate);
    std::printf("PASS stereo, reversed samples, ring wrap, peak %.4f, max sample step %.4f\n",peak,maxStep);
    assert(peak<.49f && maxStep<.04f);
}
