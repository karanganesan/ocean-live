#pragma once
#include "Data.hpp"
#include <cstddef>
extern "C" const unsigned char surfCode[] asm("section$start$__TEXT$__surf");
using Surf=void(*)(void*,float*,unsigned,float,unsigned,float);
struct SurfState {
    unsigned seed;
    float params[18];
    SurfState(unsigned s):seed(s){memcpy(params,defaults.surf,sizeof(params));}
};

#include <atomic>
extern "C" {
    extern const unsigned char listenCode[] asm("section$start$__TEXT$__listen");
    extern const unsigned char spaceCode[] asm("section$start$__TEXT$__space");
    extern const unsigned char wetmixCode[] asm("section$start$__TEXT$__wetmix");
    extern const unsigned char earlineCode[] asm("section$start$__TEXT$__earline");
}
struct Voice {
    float spatial[4]={0,0,16,16};
    float filter[4]={};
    unsigned seed, cursor=0;
    float shadow[2]={}, ring[64]={};
    // two ring states, current coefficient, damping, excitation, base coefficient
    float spray[6]={};
    float activity[2]={};
    Voice(unsigned initial):seed(initial){}
};
static_assert(offsetof(Voice,ring)==48 && offsetof(Voice,spray)==304 && offsetof(Voice,activity)==328);
using Listen=void(*)(const float*,const float*,const float*,float*,unsigned,const float*);
using Space=void(*)(Voice*,float*,float*,unsigned,const float*,const float*,float,unsigned);
struct alignas(16) Ear {
    float envelope[4]={}, bands[4]={};
    unsigned spray, pressure=0x421e7d3b;
    float low=0, dc=0;
    float ringing[2][4]={}, tuning[4]={}, impulses[4]={};
    float pitch[4]={}, sprayLevel=0;
    Ear(unsigned seed):spray(seed){}
};
static_assert(offsetof(Ear,ringing)==48 && offsetof(Ear,impulses)==96 && offsetof(Ear,sprayLevel)==128);
using WetMix=void(*)(Ear*,float*,unsigned,const float*,const float*,unsigned,unsigned);
using Earline=void(*)(const float*,const float*,const float*,float (*)[4],float*,float,float);
struct Stereo {
    static constexpr unsigned sources=16, targets=6;
    static_assert(std::atomic<unsigned>::is_always_lock_free&&std::atomic<bool>::is_always_lock_free);
    SurfState channels[2]={{0x35723a9u},{0x78ff1d27u}};
    Voice voices[sources]={
        0x93a712f3,0xb92d8437,0x9187cd11,0x228ba454,
        0xca77fe35,0x1ae1b8a8,0x7a12ac99,0xd7c120df,
        0xc995a284,0x9e55b5e1,0x115afb0e,0xde30288c,
        0x470467df,0xb91dff12,0xeec8be93,0x71ab029e};
    std::atomic<bool> enabled{false}, reversed{false};
    Ear ears[2]={0x17299af1,0xe925d3bf};
    unsigned tail=0;
    // Single render producer and single audio consumer. Bit 2 marks a fresh snapshot.
    struct alignas(64) Snapshot {
        float patches[targets*sources], height, dive[2][4]={{0,20,0,-1},{0,20,0,-1}};
    } snapshots[3]={};
    std::atomic<unsigned> middle{1};
    unsigned back=2,front=0;
    Stereo(){
        for(unsigned i=0;i<sources;i++){
            voices[i].spray[2]=voices[i].spray[5]=defaults.spray[i];
            voices[i].spray[3]=defaults.spray[16];
            voices[i].spray[4]=defaults.spray[17];
        }
    }
    void position(const float *camera,const float *field,const float *water=nullptr) {
        float listener[11],immersed[std::size(defaults.listen)];
        if(water){
            // Use the physical eye, independent of the dry ray origin that
            // is held above the nearest crest for the split-screen trace.
            memcpy(listener,camera,sizeof listener);
            listener[10]=water[2];
            camera=listener;
            memcpy(immersed,defaults.listen,sizeof immersed);
            ((Earline)earlineCode)(camera,field,water,snapshots[back].dive,immersed,defaults.ear[0],defaults.ear[1]);
        }else for(auto &d:snapshots[back].dive)d[3]=-1;
        ((Listen)listenCode)(camera,field,defaults.emitters,snapshots[back].patches,sources,water?immersed:defaults.listen);
        snapshots[back].height=camera[10];
        back=middle.exchange(back|4,std::memory_order_acq_rel)&3;
    }
    void write(float *left,float *right,unsigned n){
        if(middle.load(std::memory_order_acquire)&4)
            front=middle.exchange(front,std::memory_order_acq_rel)&3;
        bool play=enabled.load(std::memory_order_relaxed);
        unsigned reverse=reversed.load(std::memory_order_relaxed);
        const auto& scene=snapshots[front];
        ((Surf)surfCode)(&channels[0],left,n,play?defaults.volume[0]:0,reverse,scene.height);
        ((Surf)surfCode)(&channels[1],right,n,play?defaults.volume[0]:0,reverse,scene.height);
        for(unsigned i=0;i<sources;i++)
            ((Space)spaceCode)(&voices[i],left,right,n,scene.patches+targets*i,defaults.space,play?defaults.volume[1]:0,reverse);
        // Give the sample ramps time to close after a skip. The normal
        // surface path then has no extra processing or state changes.
        bool diving=scene.dive[0][3]>=0;
        if(diving)tail=9600;
        if(tail){
            ((WetMix)wetmixCode)(&ears[0],left,n,scene.dive[0],defaults.wetmix,play&&diving,reverse);
            ((WetMix)wetmixCode)(&ears[1],right,n,scene.dive[1],defaults.wetmix,play&&diving,reverse);
            if(!diving)tail=n>=tail?0:tail-n;
        }
    }
};
