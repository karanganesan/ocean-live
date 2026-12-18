#pragma once
#include "Engine.hpp"
#include "Surf.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

static void checkDiveClock(){
    DiveTimeline timeline;
    for(int rate:{30,60,120}){
        double t=-567.5;
        timeline.restart(t);
        assert(t==0&&timeline.cursor(t)==0);
        assert(!timeline.advance(t,.085,1)&&t==0);
        for(int k=0;k<3*rate;k++)timeline.advance(t,1./rate,1);
        assert(abs(t-3)<1e-10);
        timeline.seek(t,-1,32);timeline.seek(t,118,944);
        assert(abs(t-3.75)<1e-10);
        auto pause=t;
        timeline.advance(t,1,0);assert(t==pause);
        timeline.seek(t,12340,903);assert(t==8&&timeline.active);
        timeline.seek(t,-1234,350);assert(t==0&&timeline.active);
        assert(timeline.advance(t,.1,-1)&&t==0);
        timeline.restart(t);
        for(int k=0;k<8*rate+2;k++)timeline.advance(t,1./rate,1);
        assert(!timeline.active&&timeline.cursor(t)<0&&abs(t-8-1./rate)<1e-9);
        timeline.restart(t);timeline.seek(t,153,300);
        timeline.restart(t);assert(t==0);timeline.finish();
        timeline.seek(t,1,1);assert(t==0&&timeline.cursor(t)<0);
    }
    // Independently reconstruct all components of the uniform cubic path.
    auto home=Viewpoint{};
    for(int frame=-1;frame<=961;frame++){
        float t=frame/120.f;
        Viewpoint camera;
        float sample[9]={};sample[8]=137;
        ((DivePath)diveCode)(camera.state,defaults.dive,sample,t);
        double time=clamp(t,0.f,8.f),u=time-floor(time);
        auto p=defaults.dive+int(time);
        for(unsigned k=0;k<7;k++){
            double a=p[0][k],b=p[1][k],c=p[2][k],d=p[3][k];
            double expected=b+.5*u*(c-a+u*(2*a-5*b+4*c-d+u*(-a+3*b-3*c+d)));
            if(k<3)expected+=home.state[8+k];
            double actual=k==3?camera.state[18]:sample[k];
            assert(abs(expected-actual)<(k==3||k==4?.003:.00006));
        }
        assert(sample[8]==137&&sample[3]==time&&camera.state[17]==sample[4]&&camera.state[5]==sample[5]);
    }
    fprintf(stderr,"Dive clock, replay, endpoints, scrubbing and 963 independent cubic samples passed\n");
}

static void checkWetMix(){
    // Face both ways on a transverse slope. Check both sides of the tile
    // seam and the propagation delay at the two ends of the immersion ramp.
    vector<float> field(Sea::tileFloats);
    float camera[11]={1},water[10]={},ears[2][4],constants[std::size(defaults.listen)];
    field[4*255]=-.12f;field[4]=.12f;
    for(float wet:{0.f,.5f,1.f}){
        water[9]=wet;
        for(float heading:{1.f,-1.f}){
            camera[0]=heading;
            memcpy(constants,defaults.listen,sizeof constants);
            ((Earline)earlineCode)(camera,field.data(),water,ears,constants,defaults.ear[0],defaults.ear[1]);
            assert(abs(constants[10]/defaults.listen[10]-lerp(1.,340./1500.,double(wet)))<1e-6);
            assert((ears[0][0]<ears[1][0])==(heading>0));
            for(int k:{0,1}){
                double h=(k?1:-1)*.12*defaults.ear[0]*heading;
                assert(abs(ears[k][1]+8*(h+.25*h*h))<1e-6);
                assert(abs(ears[k][0]-(.5f-.25f*ears[k][1]))<1e-6);
            }
        }
    }
    // A radius change must preserve a pair of complex poles inside the
    // unit circle, including the lower starting frequency of each chirp.
    auto p=defaults.wetmix;
    for(int i=0;i<16;i++){
        double r=sqrt(p[28+i%4]),c=p[36+i];
        assert(r>0&&r<1&&c>0&&c+p[56+i%4]<2*r);
        double hz=acos(c/(2*r))*48000/(2*M_PI);
        assert(hz>250&&hz<4000);
    }
    constexpr int n=8192;
    const float crossing[]={.5,0,.9,1.45};
    auto mix=(WetMix)wetmixCode;
    Ear seed{0xf8775345};
    for(unsigned reverse:{0u,1u}){
        auto a=seed,b=seed;
        vector<float> one(n+2),split(n+2);
        one.front()=split.front()=42;one.back()=split.back()=43;
        mix(&a,one.data()+1,n,crossing,p,1,reverse);
        unsigned offset=1;
        for(unsigned count:{0,1,127,24,992,64,300,4096,2588}){
            mix(&b,split.data()+offset,count,crossing,p,1,reverse);
            offset+=count;
        }
        assert(offset==n+1&&one==split&&one.front()==42&&one.back()==43);
        assert(a.spray==b.spray&&a.pressure==b.pressure);
        assert(abs(a.envelope[1]-(reverse?.47:1))<.0001);
        const float restart[]={0,20,0,0};
        fill(split.begin(),split.end(),0);
        mix(&b,split.data()+1,n,restart,p,1,0);
        for(int i=4801;i<=n;i++)assert(abs(split[i])<.0005);
        fill(one.begin(),one.end(),0);
        mix(&a,one.data()+1,n,crossing,p,0,!reverse);
        assert(a.spray==seed.spray&&a.pressure==seed.pressure);
        for(int i=4801;i<=n;i++)assert(abs(one[i])<.0005);
    }
    // Hold both ears in the breaking front for longer than the entire
    // opening. Alternate direction, pause and change the callback size.
    Stereo stereo;
    float peak=0;
    for(int block=0;block<1600;block++){
        float l[512],r[512];
        unsigned frames=128+block%385;
        water[3]=block%100<50?1.45:6.317;
        water[6]=1;
        stereo.reversed=(block/178)&1;
        stereo.enabled=block%120>8;
        stereo.position(camera,field.data(),block%17?water:nullptr);
        stereo.write(l,r,frames);
        for(unsigned j=0;j<frames;j++){
            assert(isfinite(l[j])&&isfinite(r[j]));
            peak=max({peak,abs(l[j]),abs(r[j])});
        }
    }
    assert(peak>.15&&peak<.9f);
    float silent[8192]={};
    for(int i=0;i<4;i++){
        stereo.enabled=false;
        stereo.position(camera,field.data());
        stereo.write(silent,silent+4096,4096);
    }
    assert(!stereo.tail&&abs(silent[4095])<.00001&&abs(silent[8191])<.00001);
    fprintf(stderr,"Left and right wave clearance, underwater propagation, mute and interrupted contact peak %.3f passed\n",peak);
    fprintf(stderr,"Bubble pole stability, split callback identity, ear guard words, inverse excitation and mute passed\n");
}

struct DiveBand {
    double power=0,change=0;
    unsigned count=0;
    void add(float value,float previous){
        double delta=value-previous;
        power+=value*value;change+=delta*delta;count++;
    }
    double rms()const{return sqrt(power/count);}
    double brightness()const{return change/power;}
};

// Exercise the same camera, surface, snapshot handoff and audio callback as
// the app. An optional raw stream allows independent listening / metering.
static void diveAudio(int rate,bool reverse,FILE *file){
    assert(rate==30||rate==60||rate==120);
    Sea sea;
    Stereo stereo;
    stereo.enabled=true;
    stereo.reversed=reverse;
    const unsigned count=48000/rate;
    vector<float> left(count),right(count),output(2*count);
    double mixer=0;
    float peak=0,previous[2]={};
    DiveBand air,deep,entry,exit;
    int crossings=0;
    bool earWet[2]={};
    double earCross[2][2]={};
    int events[2]={};
    bool wet=false;
    double deepest=0;
    float sky[std::size(defaults.moon)]={};
    ((Palette)paletteCode)(sky,defaults.palette,defaults.moon,defaults.twilight,0);
    for(int frame=0;frame<rate*8;frame++){
        double t=(reverse?8*rate-frame:frame)/double(rate);
        sea.diveTime=t;
        sea.simulate(t);
        sea.pose(defaults.home[0],sky);
        auto water=sea.water;
        // Reconstruct the local wave independently, including tile wrap.
        int ix=floor(water[0]),iz=floor(water[1]);
        auto h=[&](int x,int z){return sea.fields[4*((x&255)+(z&255)*257)];};
        auto row=[&](int z){return lerp(h(ix,z),h(ix+1,z),water[0]-ix);};
        float height=lerp(row(iz),row(iz+1),water[1]-iz);
        assert(abs(water[8]-8*(height+.25f*height*height))<1e-5f);
        assert(abs(water[10]-(water[2]-water[8]))<1e-5f);
        assert(abs(water[9]-clamp(.5f-water[10]*.25f,0.f,1.f))<1e-6f);
        assert(water[56]>=0&&water[56]<=1);
        if(wet!=(water[10]<0)){
            wet=!wet;
            assert(abs(t-((crossings==0)!=reverse?1.45:6.317))<.04);
            crossings++;
        }
        deepest=max(deepest,-water[10]/8.);
        stereo.position(sea.camera.state,sea.fields.data(),sea.water);
        auto start=secondsNow();
        stereo.write(left.data(),right.data(),count);
        mixer+=secondsNow()-start;
        for(unsigned k=0;k<2;k++){
            auto d=stereo.snapshots[stereo.front].dive[k];
            assert(d[3]==sea.diveTime&&d[0]>=0&&d[0]<=1);
            if(earWet[k]!=(d[1]<0)){
                assert(events[k]<2);
                earCross[k][events[k]++]=t;
                earWet[k]=!earWet[k];
            }
        }
        DiveBand *band=t>.25&&t<1.1?&air:t>3&&t<5?&deep:
                       t>1.28&&t<1.73?&entry:t>6.18&&t<6.58?&exit:nullptr;
        for(unsigned j=0;j<count;j++){
            output[2*j]=left[j];output[2*j+1]=right[j];
            assert(isfinite(left[j])&&isfinite(right[j]));
            peak=max({peak,abs(left[j]),abs(right[j])});
            for(unsigned k=0;k<2;k++){
                float v=output[2*j+k];
                if(band)band->add(v,previous[k]);
                previous[k]=v;
            }
        }
        if(file&&fwrite(output.data(),sizeof(float),output.size(),file)!=output.size())abort();
    }
    fprintf(stderr,"%s dive %d Hz, %d crossings, depth %.2fm, peak %.4f, mixer %.3f%% of one core, rms air %.4f, entry %.4f, deep %.4f, exit %.4f, deep/air brightness %.3f\n",
            reverse?"reverse":"forward",rate,crossings,deepest,peak,mixer*100/8.,
            air.rms(),entry.rms(),deep.rms(),exit.rms(),deep.brightness()/air.brightness());
    assert(crossings==2&&!wet&&deepest>2.5&&deepest<3.5);
    assert(events[0]==2&&events[1]==2);
    fprintf(stderr,"Ear crossings left %.4f/%.4fs, right %.4f/%.4fs\n",earCross[0][0],earCross[0][1],earCross[1][0],earCross[1][1]);
    assert(peak>.13f&&peak<.85f&&deep.rms()>.002);
    assert(entry.rms()>air.rms()*1.25&&exit.rms()>air.rms()*1.25);
    assert(deep.brightness()<air.brightness()*.3);
}

static void checkDiveFrames(bool stress){
    Sea sea;
    constexpr unsigned guard=0x7facbbed;
    float peak=0;
    auto render=[&](double t,bool diving,unsigned w,unsigned h,unsigned dx,unsigned dy,bool hdr,float night){
        unsigned span=(w+dx-1)/dx*dx*(1+hdr),stride=span+11;
        vector<unsigned> pixels(stride*(h+2),guard);
        sea.camera=Viewpoint{};
        sea.diveTime=diving?t:-1;
        sea.frame(w,h,t,defaults.home[0],dx,dy,pixels.data()+stride,stride,hdr,night);
        for(unsigned j=0;j<h+2;j++){
            auto row=pixels.data()+stride*j;
            for(unsigned i=j>0&&j<=h?span:0;i<stride;i++)assert(row[i]==guard);
            if(!j||j>h)continue;
            for(unsigned i=0;i<w;i++){
                if(!hdr){assert((row[i]>>24)==255);continue;}
                __fp16 c[4];memcpy(c,row+2*i,8);
                assert(c[3]==1);
                for(int k=0;k<3;k++){
                    assert(isfinite(float(c[k]))&&c[k]>=0&&c[k]<=4);
                    peak=max(peak,float(c[k]));
                }
            }
        }
        return pixels;
    };
    // Exercise both sides of the film and contact transitions. The last
    // camera frame and the first ordinary frame share every display pixel.
    for(float night:{0.f,.5f,1.f})for(bool hdr:{false,true}){
        auto home=render(8,false,389,241,4,3,hdr,night);
        assert(home==render(8,true,389,241,4,3,hdr,night));
        auto mid=render(3.75,true,389,241,4,3,hdr,night);
        assert(mid!=home);
        for(double t:{1.29,1.45,1.82,6.25,6.32,6.48,7.1}){
            render(t,true,17,11,12,8,hdr,night);
            render(t,true,221,159,4,1,hdr,night);
        }
        assert(mid==render(3.75,true,389,241,4,3,hdr,night));
    }
    // Verify both plume clipping and the second mesh pass with guard
    // regions on every side. Include the entire last row and last column.
    for(int i=0;i<4;i++){
        unsigned cols=2+i*17,rows=2+i*7;
        unsigned n=cols*rows*8;
        sea.diveTime=i&1?1.49f:6.31f;
        render(sea.diveTime,true,4*(cols-1),3*(rows-1),4,3,true,0);
        const float canary=128.5f;
        vector<float> v(n+16,canary),output(n+16,canary);
        fill_n(v.data()+8,n,0);
        for(auto& plume:defaults.plume)
            ((Plume)plumeCode)(v.data()+8,sea.camera.state,sea.water,cols,rows,3,sea.fields.data(),plume,0);
        auto before=v;
        for(unsigned row=0;row<rows;row++)
            ((Film)filmCode)(v.data()+8,output.data()+8+row*cols*8,cols,rows,row,
                             sea.camera.state,sea.water,sea.fields.data()+Sea::tileFloats,3);
        assert(v==before);
        for(unsigned j=0;j<n+16;j++){
            if(j<8||j>=n+8)assert(v[j]==canary&&output[j]==canary);
            else assert(isfinite(output[j])&&output[j]>=0&&output[j]<canary);
        }
    }
    assert(peak>1);
    fprintf(stderr,"Dive guards, odd sizes, film, bubbles, three light settings, identical seek and home pixels, HDR peak %.2f passed\n",peak);
    if(!stress)return;
    constexpr int hz=120;
    array<uint64_t,8*hz+1> hashes;
    vector<unsigned> previous;
    double largest=0,where=0,submerged=0,subAt=0;
    for(int direction:{1,-1})for(int k=0;k<=8*hz;k++){
        int index=direction==1?k:8*hz-k;
        double t=index/double(hz);
        auto image=render(t,true,401,251,4,2,false,0);
        uint64_t hash=1469598103934665603ull;
        uint64_t delta=0;
        for(size_t j=0;j<image.size();j++){
            hash=(hash^image[j])*1099511628211ull;
            if(direction==1&&k>0)for(unsigned shift:{0u,8u,16u})
                delta+=abs(int((image[j]>>shift)&255)-int((previous[j]>>shift)&255));
        }
        if(direction==1){
            hashes[index]=hash;
            double d=double(delta)/(401*251*3);
            if(d>largest){largest=d;where=t;}
            if(t>1.8&&t<6.15&&d>submerged){submerged=d;subAt=t;}
            previous.swap(image);
        }else assert(hashes[index]==hash);
        // Separate frames stress the half-float path while changing the
        // column and row density, including during the wet lens pass.
        if(index%6==0)render(t,true,347,217,4*(1+(index/6)%3),1+index%7,true,index%30/30.f);
    }
    fprintf(stderr,"Dive stress, %zu matching reverse frames, largest mean step %.2f/255 at %.4fs, underwater %.2f at %.4fs\n",
            hashes.size(),largest,where,submerged,subAt);
}
