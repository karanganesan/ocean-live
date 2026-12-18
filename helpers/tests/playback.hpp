#pragma once
#include "Engine.hpp"
#include "Surf.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

static void checkWake(Sea& sea){
    auto field=sea.fields.data();
    // Check both duplicate borders, including all four values at their corner.
    for(unsigned i=0;i<257;i++)for(unsigned c=0;c<4;c++){
        assert(field[i*4+c]==field[(256*257+i)*4+c]);
        assert(field[i*257*4+c]==field[(i*257+256)*4+c]);
    }
    unsigned events=0;
    for(unsigned j=0;j<Sea::sites;j++){
        float lo=0,hi=0;
        for(unsigned age=0;age<32;age++){
            unsigned slot=unsigned(sea.wakeTick-age)&31;
            assert(sea.stamps[slot]==sea.wakeTick-age);
            float c=sea.crests[slot*Sea::sites+j]/255.f;
            float w=(32-age)/32.f;
            lo=std::max(lo,c*w*w);
            hi=std::max(hi,c*(w-1/32.f)*(w-1/32.f));
        }
        auto index=(j/4)*8+j%4;
        assert(abs(sea.envelope[index]-lo)<2e-7f);
        assert(abs(sea.envelope[index+4]-(hi-lo))<2e-7f);
        unsigned x=j%256,y=j/256;
        float foam=field[(y*257+x)*4+3];
        assert(foam>=0&&foam<=1);
        if(foam>0)events++;
        if(sea.previous*16==sea.wakeTick){
            auto h=[&](int x,int y){return field[((y&255)*257+(x&255))*4];};
            float z=h(x,y);
            float lap=4*z-h(x,y-1)-h(x,y+1)-h(x-1,y)-h(x+1,y);
            float pressure=std::clamp((.75f*z+3.5f*lap-.375f)*8.f,0.f,1.f);
            unsigned slot=unsigned(sea.wakeTick)&31;
            assert(abs(pressure*255.f-sea.crests[slot*Sea::sites+j])<1.002f);
            assert(abs(foam-std::max(pressure,lo))<.00001f);
        }
    }
    assert(events>0);
}
static void checkSpindrift(){
    // A small stripe inside a wider buffer. Only the middle column is owned.
    // A bright sky coordinate must never be interpreted as a second emitter.
    constexpr unsigned y[]={0,2,3,7,9,16};
    constexpr unsigned rows=size(y), cols=3;
    array<float,rows*cols*8> v{};
    auto at=[&](unsigned row){return v.data()+8*(cols*row+1);};
    for(int i=0;i<rows;i++){
        float *p=at(i);
        p[4]=.05f;p[5]=.1f;p[6]=.9f;p[7]=.5f;
    }
    at(0)[3]=9.125f; // a plume clipped completely above the frame
    at(1)[3]=87.f;at(1)[7]=-.5f;
    at(4)[3]=9.125f; // eight pixels above y=9
    auto expected=v;
    auto ref=[&](unsigned row){return expected.data()+8*(cols*row+1);};
    ref(0)[3]=ref(4)[3]=1.125f;
    for(unsigned i=1;i<4;i++){
        float r=(y[i]-1)/8.f;
        for(int j:{4,5})ref(i)[j]+=(.25f-ref(i)[j])*.375f*r*r;
    }
    ((Spindrift)spindriftCode)(at(0),y,cols,rows,1,.5f);
    for(unsigned i=0;i<v.size();i++)assert(abs(v[i]-expected[i])<1.e-7f);
    // Confirm that real crests emit, and that no height is left to interpolate
    // with foam in the pixel pass. Include pitched, zoomed and reverse views.
    Sea sea;
    constexpr unsigned w=768,h=460,dx=4,n=w/dx+1;
    vector<unsigned> px(w*h);
    alignas(16) float day[std::size(defaults.moon)];
    unsigned launches=0,lit=0;
    for(float t:{7.5f,-2.625f,.25f}){
        sea.camera=Viewpoint{};
        sea.camera.move(0,t<0?85:0,0,0,t<0?.8f:0,1.45f);
        sea.frame(w,h,t,1.45f,dx,2,px.data(),w);
        ((Palette)paletteCode)(day,defaults.palette,defaults.moon,defaults.twilight,0);
        ((Lunation)lunationCode)(day,scene+2048,t,sea.moonTurns,LunarCycle::period);
        ((Atmosphere)atmosphereCode)(day,sea.camera.state[10]);
        vector<float> line(n*8);
        for(unsigned row=0;row<=sea.lines[h-1].row+1;row++){
            ((Draw)drawCode)(sea.fields.data(),line.data(),n,sea.samples[row],
                             day,sea.fields.data()+Sea::tileFloats,sea.camera.state);
            for(unsigned x=0;x<n;x++){
                auto p=line.data()+x*8,q=sea.vertices.get()+8*(row*n+x);
                assert(p[7]==q[7]);
                if(p[7]>0&&p[3]>1.125f){
                    assert(p[3]<=25.125f&&q[3]==1.125f);
                    launches++;
                }else assert(p[3]==q[3]);
                for(int c:{4,5,6}){
                    assert(q[c]>=p[c]);
                    lit+=q[c]>p[c];
                }
            }
        }
    }
    fprintf(stderr,"Spindrift over irregular rows, stripe guards, sky exclusion, %u crest samples and %u brightened channels passed\n",launches,lit);
    assert(launches&&lit);
}
static void checkReverse(){
    checkSpindrift();
    for(double start:{-1.0,0.,.12345,86400.12345}){
        for(double rate:{30.,60.,120.}){
            double now=start;
            for(int i=0;i<900;i++)now=simulationTime(now,1/rate,1);
            assert(abs(now-start-900/rate)<1e-7);
            assert(simulationTime(now,1/rate,0)==now);
            for(int i=0;i<900;i++)now=simulationTime(now,1/rate,-1);
            assert(abs(now-start)<1e-9);
        }
    }
    for(double t:{-100.129,-1.0,-.01,0.,.00001,1.999,50000.002}){
        float f; double anchor;
        auto tick=((Epoch)epochCode)(&f,&anchor,t);
        assert(tick==floor(t*16)&&anchor==tick/16.);
        assert(f>=0&&f<1&&abs(t-(anchor+f/16.))<1e-8);
    }
    Sea sea;
    // Traverse further than the entire two-second cache, including negative
    // times. Check each HDR pixel at selected timestamps in both directions.
    constexpr unsigned w=208,h=126,n=144;
    vector<unsigned> pixels(w*h*2);
    vector<vector<unsigned>> reference;
    double time=-1.;
    auto draw=[&]{
        sea.frame(w,h,time,defaults.home[0],4,3,pixels.data(),w*2,true);
    };
    draw();
    checkWake(sea);
    auto initial=sea.fields;
    for(unsigned i=0;i<=n;i++){
        draw();
        if(i%6==0)reference.push_back(pixels);
        if(i<n)time=simulationTime(time,1./64,1);
    }
    assert(reference.front()!=reference.back());
    for(int i=n;i>=0;i--){
        draw();
        if(i%6==0)assert(reference[i/6]==pixels);
        if(i>0)time=simulationTime(time,1./64,-1);
    }
    assert(time==-1.&&sea.fields==initial);
    // A cold seek to a fractional negative time must agree with a warm revisit.
    time=-37.1625;draw();checkWake(sea);
    auto cold=pixels;
    time-=.06125;draw();
    time=-37.1625;draw();
    assert(pixels==cold);
    fprintf(stderr,"Signed playback at 30/60/120 Hz, %zu matching HDR frames, negative time, crest weights, borders and cold seek passed\n",reference.size());
}
static void checkReverseSources(){
    Stereo mix, initial;
    constexpr unsigned frames=401;
    float l[frames],r[frames];
    mix.enabled=true;
    double power[2]={};
    for(unsigned reverse:{0u,1u}){
        mix.reversed=reverse;
        for(unsigned i=0;i<240;i++){
            mix.write(l,r,frames);
            for(unsigned j=0;j<frames;j++){
                assert(isfinite(l[j])&&isfinite(r[j])&&abs(l[j])<=1&&abs(r[j])<=1);
                power[reverse]+=l[j]*l[j]+r[j]*r[j];
            }
        }
        assert(power[reverse]>0);
        for(unsigned j=0;j<2;j++)
            assert((mix.channels[j].seed==initial.channels[j].seed)==bool(reverse));
        for(unsigned j=0;j<Stereo::sources;j++)
            assert((mix.voices[j].seed==initial.voices[j].seed)==bool(reverse));
    }
    for(unsigned i=0;i<2;i++)for(unsigned j=4;j<8;j++)
        assert(abs(mix.channels[i].params[j]-initial.channels[i].params[j])<.0001f);
    fprintf(stderr,"All 18 audio excitation states returned exactly after %u samples each way, both pairs of swell oscillators within 0.0001\n",frames*240);
}
