#pragma once
#include "Engine.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

// Independent pinhole projection of a world-space direction. Positive image y is down.
static pair<double,double> projectLight(const Viewpoint& view,const float *palette,int w,int h){
    const float *s=view.state;
    const double right=-palette[40]*s[0]-palette[42]*s[1];
    const double forward=-palette[40]*s[1]+palette[42]*s[0];
    const double depth=forward*s[6]-palette[41]*s[7];
    const double down=-palette[41]*s[6]-forward*s[7];
    double f=h*(1.+s[5])*.5;
    return {(.5*w-.5)+f*right/depth,(.5*h-.5)+f*down/depth};
}

static void checkLightingCurve(){
    const double duration=defaults.transition[0];
    for(int hz:{30,60,120}){
        Lighting light;
        for(bool night:{true,false}){
            double start=night?123.25:128.125;
            light.select(night,start,false);
            assert(light.night()==night && light.active());
            for(int frame=0;frame<=ceil(duration*hz);frame++){
                double t=double(frame)/hz, u=min(t/duration,1.);
                if(frame==5)light.select(night,start+t,false);
                float last=light.mix;
                light.advance(start+t);
                double expected=u*u*(3-2*u);
                assert(abs(light.mix-(night?expected:1-expected))<.000002);
                assert(light.active()==(t<duration));
                assert(night?light.mix>=last:light.mix<=last);
            }
        }
        light.select(true,130,false);
        light.advance(130+.375*duration);
        float mid=light.mix;
        assert(mid>0 && mid<.5f);
        light.select(false,131,false);
        light.advance(131);
        assert(light.mix==mid && light.active());
        light.advance(131+.5*duration);
        assert(abs(light.mix-.5f*mid)<.000002);
        light.select(true,132,true);
        assert(light.mix==1 && !light.active());
        light.select(false,133,true);
        assert(light.mix==0 && !light.active());
    }
}
static void checkPalette(){
    for(int i=0;i<=120;++i){
        alignas(16) float buffer[128];
        fill_n(buffer,128,-1000);
        float *p=buffer+4;
        float t=i/120.f;
        ((Palette)paletteCode)(p,defaults.palette,defaults.moon,defaults.twilight,t);
        for(int j=0;j<4;++j)assert(buffer[j]==-1000 && p[84+j]==-1000);
        for(int j=0;j<84;++j)assert(isfinite(p[j]));
        assert(p[7]==t);
        assert(p[15]==t*t*t);
        const double glow=4.*t*(1.-t);
        for(int j:{8,9,10,12,13,14,16,17,18,20,21,22,28,29,30,36,37,54}){
            double v=(1.-t)*defaults.palette[j]+t*defaults.moon[j]+glow*glow*defaults.twilight[j];
            assert(abs(v-p[j])<.000001);
        }
        assert(abs(hypot(p[40],p[41],p[42])-1)<.000001);
        assert(abs(p[60]+p[40]/(1+p[41]))<.000001);
        assert(abs(p[61]-p[42]/(1+p[41]))<.000001);
        assert(abs(p[62]*2*p[67]-(1+p[41]))<.000001);
        for(int j=0;j<3;j++){
            double expected=(1.-t)*defaults.moon[76+j]+t*defaults.moon[64+j]+glow*glow*defaults.moon[80+j];
            assert(abs(p[64+j]-expected)<.000001);
        }
        assert(p[63]==defaults.moon[63]);
        for(int j=67;j<84;j++)assert(p[j]==defaults.moon[j]);
        for(int j:{0,1,2,3,6,48,49,50,51,56,57,58,59})
            assert(p[j]==defaults.palette[j]);
    }
}
// Test all displayed colors as the scene moves through twilight. The surface
// is paused. At a matched point in either direction, quantized colors agree.
static void checkDuskFrames(Sea &sea){
    constexpr unsigned w=384,h=240,n=60;
    vector<unsigned> pixels(w*h),prev;
    vector<vector<unsigned>> reference;
    Lighting light;
    double maxChange=0;
    for(bool forward:{true,false}){
        double start=forward?50:60;
        light.select(forward,start,false);
        for(unsigned i=0;i<=n;i++){
            light.advance(start+defaults.transition[0]*double(i)/n);
            sea.frame(w,h,-.25,defaults.home[0],4,2,pixels.data(),w,false,light.mix);
            if(forward)reference.push_back(pixels);
            double change=0,backwardError=0;
            for(unsigned j=0;j<w*h;++j){
                assert((pixels[j]>>24)==255);
                for(unsigned shift:{0,8,16}){
                    auto channel=[&](unsigned pixel){return int((pixel>>shift)&255);};
                    int v=channel(pixels[j]);
                    if(!prev.empty())change+=abs(v-channel(prev[j]));
                    if(!forward)backwardError+=abs(v-channel(reference[n-i][j]));
                }
            }
            const double scale=3.*w*h;
            assert(backwardError/scale<.001);
            if(i==1||i==n)assert(change/scale<.5);
            maxChange=max(maxChange,change/scale);
            prev=pixels;
        }
    }
    assert(maxChange>1 && maxChange<10);
    fprintf(stderr,"Twilight passed across 122 SDR frames, largest mean change %.2f of 255 levels per step\n",maxChange);
}
static void checkLighting(){
    checkLightingCurve();
    checkPalette();
    Sea sea;
    constexpr int w=647,h=401;
    constexpr unsigned guard=0x7ff1c1de;
    float maxMoon=0;
    for(int dx:{4,8,12}){
        unsigned span=((w+dx-1)/dx)*dx*2, stride=span+12;
        vector<unsigned> pixels(stride*(h+2),guard);
        vector<unsigned> morning,night;
        vector<float> ocean;
        double day=0,dark=0;
        for(float t:{0.f,.000001f,.25f,.5f,.75f,.999999f,1.f,.5f,0.f,1.f}){
            sea.frame(w,h,-.25,defaults.home[0],dx,dx==4?2:dx==8?4:8,pixels.data()+stride,stride,true,t);
            auto [mx,my]=projectLight(sea.camera,defaults.moon,w,h);
            if(ocean.empty())ocean.assign(sea.fields.begin(),sea.fields.begin()+3*Sea::tileFloats);
            else assert(equal(ocean.begin(),ocean.end(),sea.fields.begin()));
            double energy=0;
            float disk=0;
            for(int y=0;y<h+2;y++){
                const unsigned *row=pixels.data()+stride*y;
                for(unsigned x=y&&y<=h?span:0;x<stride;x++)assert(row[x]==guard);
                if(!y||y>h)continue;
                for(int x=0;x<w;x++){
                    __fp16 rgba[4];memcpy(rgba,row+2*x,8);
                    for(int c=0;c<3;c++){
                        float f=rgba[c];
                        assert(isfinite(f) && f>=0 && f<=4);
                        energy+=f;
                    }
                    assert(rgba[3]==1);
                    if(abs(x-mx)<6 && abs(y-1-my)<6)disk=max(disk,float(rgba[2]));
                }
            }
            if(t==0){
                if(morning.empty()){morning=pixels;day=energy;}
                else assert(morning==pixels);
            }else if(t==1){
                if(night.empty()){night=pixels;dark=energy;}
                else assert(night==pixels);
                assert(disk>.86f && dark<.3*day);
                maxMoon=max(maxMoon,disk);
            }
        }
    }
    assert(maxMoon>1);
    checkDuskFrames(sea);
    // A delayed display buffer may be unavailable even after the ray pass.
    // Re-rendering at that time must yield the same frame as a cold start.
    bool requested=false;
    auto failed=sea.drawTo(320,200,-.375,defaults.home[0],4,3,true,.5625,[&]{
        assert(sea.previous==-.375 && sea.lines[199].row>0);
        requested=true;
        return Sea::Target{};
    });
    assert(requested && !failed);
    vector<unsigned> a(320*200*2),b(a.size());
    bool shown=sea.drawTo(320,200,-.375,defaults.home[0],4,3,true,.5625,[&]{
        return Sea::Target{a.data(),640};
    });
    Sea fresh;
    fresh.frame(320,200,-.375,defaults.home[0],4,3,b.data(),640,true,.5625);
    assert(shown && a==b);
    fprintf(stderr,"Deferred display buffer acquisition and missing-buffer recovery passed\n");
    fprintf(stderr,"Lighting passed at 30/60/120 Hz, interrupted return, Reduce Motion, 121 palettes, unchanged wave fields, matching HDR endpoints and %.2fx lunar peak\n",maxMoon);
}
