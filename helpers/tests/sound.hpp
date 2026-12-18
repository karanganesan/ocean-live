#pragma once
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include "Engine.hpp"
#include "Surf.hpp"

static void checkBreakers(){
    using Target=std::array<float,Stereo::targets>;
    std::vector<float> field(Sea::tileFloats);
    float origin[2]={},eye[11]={1,0,0,0,0,1,1,0,0,-16,8};
    // One front moves across the listener's centre line, within one source
    // patch. Its left half reads wrapped negative coordinates at the seam.
    auto sample=[&](int x,float height,float foam){
        auto p=field.data()+4*(2*257+(x&255));
        p[0]=height;p[3]=foam;
        struct { float guard=42; Target t{}; float end=43; } out;
        ((Listen)listenCode)(eye,field.data(),origin,out.t.data(),1,defaults.listen);
        assert(out.guard==42&&out.end==43);
        for(float value:out.t)assert(std::isfinite(value));
        p[0]=p[3]=0;
        return out.t;
    };
    auto left=sample(-10,.625f,.75f),right=sample(10,.625f,.75f);
    auto foam=sample(10,0,.75f),flat=sample(10,0,0);
    assert(right[1]>right[0]&&right[2]-right[3]>5);
    for(int k=0;k<4;k++)assert(left[k]==right[k^1]);
    assert(right[4]>foam[4]&&foam[4]>flat[4]&&foam[5]==0);
    assert(right[5]==24*.625f*.75f/64);
    assert(right[0]+right[1]>foam[0]+foam[1]&&foam[0]+foam[1]>flat[0]+flat[1]);
    eye[8]+=256;eye[9]+=256;
    assert(sample(10,.625f,.75f)==right);
    eye[10]=180;
    auto far=sample(10,.625f,.75f);
    assert(far[4]<right[4]*.25f&&far[1]<right[1]*.25f);
    eye[8]=eye[9]=eye[10]=0;
    auto centre=sample(10,0,0);
    assert(centre[2]==16&&centre[3]==16&&centre[0]==centre[1]);
    // The diffuse bed rolls off more slowly than a localised source.
    SurfState surface{0x35723a9u},high=surface;
    float nearWash[1024],farWash[1024];
    ((Surf)surfCode)(&surface,nearWash,1024,.4f,0,0);
    ((Surf)surfCode)(&high,farWash,1024,.4f,0,128);
    for(unsigned i=0;i<1024;i++)assert(farWash[i]==nearWash[i]*.5f);

    // Keep source, ears and excitation fixed so only the two timbre controls
    // can change the spectrum. Compare pressure and first-difference energy.
    Stereo mix;
    for(const Voice& voice:mix.voices)
        assert(voice.spray[5]+voice.spray[4]<2*std::sqrt(voice.spray[3])&&voice.spray[3]<1);
    struct Energy{double low=0,high=0;};
    auto bands=[&](float spray,float impact){
        Target target={.3f,.3f,8,8,spray,impact};
        auto voice=mix.voices[0];
        constexpr unsigned n=24000;
        std::vector<float> l(n),r(n);
        ((Space)spaceCode)(&voice,l.data(),r.data(),n,target.data(),defaults.space,1,0);
        assert(l==r&&voice.spray[2]!=voice.spray[5]);
        Energy e;
        double pressure=0;
        for(unsigned i=1;i<n;i++){
            pressure+=.012*(l[i]-pressure);
            if(i<4800)continue;
            double diff=l[i]-l[i-1];
            e.low+=pressure*pressure;
            e.high+=diff*diff;
        }
        return e;
    };
    auto quiet=bands(0,0),mist=bands(2,0),impact=bands(0,1);
    assert(mist.high>3*quiet.high&&mist.low<1.7*quiet.low);
    assert(impact.low>2.5*quiet.low&&impact.high<1.5*quiet.high);

    // The audio callback can be split at any sample, including inside
    // a bubble's decay. The target slew starts on the very first sample.
    Target target={.3f,.5f,10,22,2,1};
    for(unsigned reverse:{0u,1u}){
        auto a=mix.voices[1],b=a;
        constexpr unsigned n=8192;
        std::vector<float> l(n),r(n),u(n),v(n);
        ((Space)spaceCode)(&a,l.data(),r.data(),n,target.data(),defaults.space,1,reverse);
        unsigned offset=0;
        for(unsigned count:{1,479,128,63,1,3440,4080}){
            ((Space)spaceCode)(&b,u.data()+offset,v.data()+offset,count,target.data(),defaults.space,1,reverse);
            offset+=count;
            if(offset==1)assert(b.activity[1]==defaults.space[0]);
            if(offset==480)assert(b.activity[1]>.40f&&b.activity[1]<.45f);
        }
        assert(offset==n&&l==u&&r==v&&a.seed==b.seed&&b.activity[1]>.98f);
    }
    // A waterline pass over a deliberately saturated field exercises all
    // 16 sources, buffer handoffs, turns and reversals at once.
    for(size_t i=0;i<field.size();i+=4){
        field[i]=.625f;
        field[i+3]=1;
    }
    mix.enabled=true;
    float peak=0;
    for(unsigned i=0;i<720;i++){
        eye[0]=std::cos(i*.05f);eye[1]=std::sin(i*.05f);
        eye[8]=i*.5f;eye[9]=i*.25f;eye[10]=6;
        mix.position(eye,field.data());
        mix.reversed=(i/120)&1;
        float l[400],r[400];
        mix.write(l,r,400);
        for(unsigned j=0;j<400;j++){
            assert(std::isfinite(l[j])&&std::isfinite(r[j]));
            peak=std::max(peak,std::max(std::abs(l[j]),std::abs(r[j])));
        }
    }
    assert(peak>.05f&&peak<.9f);
    fprintf(stderr,"Moving breaker, wrapped patch, altitude and split stereo blocks passed. Spray %.1fx high-band energy, impact %.1fx low-band energy, saturated foam peak %.3f\n",mist.high/quiet.high,impact.low/quiet.low,peak);
}
