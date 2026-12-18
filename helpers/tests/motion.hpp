#pragma once
#include "Engine.hpp"

// A flat surface removes the unknown intersection distance. Move the eye
// across a wrapped tile seam and vary the footprint without changing the ray.
static void checkWaterTransitions(){
    Sea sea;
    sea.simulate(-.6875);
    auto grid=sea.fields.data();
    fill_n(grid+Sea::heightOffset,257*512,0.f);
    auto patch=[](float *p,int n,float foam){
        for(int i=0;i<(n+1)*(n+1);i++){
            fill_n(p+4*i,3,0.f);
            p[4*i+3]=foam;
        }
    };
    patch(grid,256,.25f);
    patch(grid+Sea::tileFloats,256,.02f);
    patch(grid+Sea::halfMeterOffset,64,.875f);
    patch(grid+Sea::twoMeterOffset,16,.125f);
    Viewpoint view;
    view.project(1,1,4,0);
    float *s=view.state;
    const float distance=s[10]/s[7];
    auto sample=[&](float width,float x){
        s[8]=x;
        s[9]=-.25f-distance*s[6];
        s[25]=width*sqrt(max(.125f,s[7]))/(8*distance);
        array<float,8> v{};
        ((Draw)drawCode)(grid,s+34,0,0,defaults.moon,grid+Sea::tileFloats,s);
        ((Draw)drawCode)(grid,v.data(),1,0,defaults.moon,grid+Sea::tileFloats,s);
        for(float z:v)assert(isfinite(z));
        return v[3];
    };
    auto ease=[](float x){x=clamp(x,0.f,1.f);return x*x*(3-2*x);};
    float worst=0;
    vector<float> forward;
    for(int i=0;i<=672;i++){
        float p=16+i*.25f;
        float actual=sample(p,(i-336)/128.f);
        float expected=.25f+.625f*ease((p-16)/32)-.75f*ease((p-48)/128);
        worst=max(worst,abs(actual-expected));
        forward.push_back(actual);
    }
    assert(worst<.00002f);
    for(int i=672;i>=0;i--)assert(forward[i]==sample(16+i*.25f,(i-336)/128.f));
    for(float boundary:{16.f,48.f,176.f}){
        for(float x:{-256.125f,-.125f,0.f,255.875f}){
            auto left=sample(boundary-.0005f,x);
            auto right=sample(boundary+.0005f,x);
            assert(abs(left-right)<.0001f);
        }
    }
    fprintf(stderr,"673 forward and backward footprints, three water transitions and wrapped seam passed. Peak foam error %.8f\n",worst);
}
