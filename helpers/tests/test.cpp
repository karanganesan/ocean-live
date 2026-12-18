#include "Surf.hpp"
#include "Engine.hpp"
#include <cmath>
#include <cstdio>
#include <cassert>
#include "playback.hpp"
#include "sound.hpp"
#include "lighting.hpp"
#include "projection.hpp"
#include "lunation.hpp"
#include "pacing.hpp"
#include "motion.hpp"
int benchmark(int,char **);
static void checkTables(){
    for(int n:{256,65536}){
        auto bytes=scene+(n==256?0:2048);
        for(int i=0;i<n;i++){
            float pair[2];memcpy(pair,bytes+i*8,8);
            double a=2*M_PI*i/n;
            assert(abs(pair[0]-cos(a))<4e-8 && abs(pair[1]-sin(a))<4e-8);
        }
    }
    for(int i=0;i<1024;i++){
        int32_t index[2];float a[2],v[3];
        memcpy(index,modes+i*16,8);memcpy(a,modes+i*16+8,8);
        memcpy(v,scene+526336+16*i+4,12);
        double k=hypot(index[0],index[1])*2*M_PI/(i<512?32.:4.);
        double expected=sqrt(k*(9.81+.00007122*k*k))*65536/(2*M_PI);
        assert(abs(v[1]/expected-1)<3e-7);
        assert(abs(v[0]-a[0]*defaults.spectra[i/512*2+1])<1e-8&&v[2]==a[1]);
    }
    fprintf(stderr,"65,792 unit-circle pairs and 1,024 gravity-capillary dispersion values passed\n");
}
static void checkDisplay(Sea &sea){
    for(int i=0;i<257;i++){
        float *n=sea.fields.data()+2*Sea::tileFloats;
        assert(n[i*4]==n[(256*257+i)*4] && n[257*i*4]==n[(257*i+256)*4]);
    }
    constexpr unsigned sentinel=0x6ed3ff29;
    float peak=0;
    size_t highlights=0;
    for(unsigned dx:{4,8,12}){
        unsigned w=653,h=391,padded=(w+dx-1)/dx*dx,stride=padded*2+12;
        vector<unsigned> buffer(stride*(h+2),sentinel);
        sea.frame(w,h,1.75,1.45,dx,3,buffer.data()+stride,stride,true);
        for(unsigned y=0;y<h+2;y++){
            const unsigned *row=buffer.data()+stride*y;
            for(unsigned x=(y==0||y>h?0:padded*2);x<stride;x++)assert(row[x]==sentinel);
            if(!y||y>h)continue;
            for(unsigned x=0;x<w;x++){
                __fp16 pixel[4];memcpy(pixel,row+2*x,8);
                for(int c=0;c<3;c++){
                    float value=pixel[c];
                    assert(isfinite(value)&&value>=0&&value<=4);
                    peak=max(peak,value);
                    if(value>1)highlights++;
                }
                assert(pixel[3]==1);
            }
        }
    }
    assert(peak>1.7 && highlights>50);
    const float *light=sea.fields.data()+3*Sea::tileFloats;
    for(unsigned y=0;y<257;y++)for(unsigned x=0;x<256;x++){
        const auto *p=sea.fields.data()+Sea::heightOffset+y*512+x*2;
        const auto *v=sea.fields.data()+4*(y*257+x);
        assert(p[0]==v[0] && p[1]==v[4]-v[0]);
    }
    for(unsigned i=0;i<257;i++) {
        assert(light[i]==light[256*257+i] && light[i*257]==light[i*257+256]);
        for(unsigned x=0;x<257;x++)assert(light[i*257+x]>=.25f&&light[i*257+x]<=1);
    }
    fprintf(stderr,"Cloud borders, odd widths, row guards, opaque linear HDR peak %.2fx and finite half floats passed\n",peak);
}
static void checkLOD(){
    using Lod=unsigned(*)(unsigned*,Sea::Scan*,const float*,unsigned,unsigned,unsigned);
    unsigned tests=0;
    for(unsigned h:{2,7,63,320,719,1180,2168,2234,4321})
    for(unsigned stride:{1,2,3,4,5,6,8,12,32})
    for(float pitch:{-500.f,0.f,42.f,90.f,500.f})
    for(float zoom:{-.78f,0.f,7.f}){
        Viewpoint camera;
        camera.move(0,pitch,0,0,zoom,1.45f);
        camera.project(1024,h,4,0);
        vector<unsigned> y(h+2,~0u);
        vector<Sea::Scan> map(h+3*stride+1,{~0u,0});
        auto n=((Lod)lodCode)(y.data(),map.data(),camera.state,h,stride,0);
        assert(n>=2&&n<=h+1&&y[0]==0&&y[n-1]>=h&&y[n]==~0u);
        assert(map[h+3*stride].row==~0u);
        for(unsigned py=0;py<h;py++){
            const auto [row,f]=map[py];
            assert(row<n-1&&f>=0&&f<1);
            assert(y[row]<=py&&y[row+1]>py&&y[row+1]-y[row]<=3*stride);
            assert(abs(f*(y[row+1]-y[row])-(py-y[row]))<.0001);
        }
        tests++;
    }
    fprintf(stderr,"%u camera and viewport combinations passed adaptive row coverage and guard checks\n",tests);
}
static void checkReset(){
    const double duration=defaults.home[1], start=40;
    const float turn=defaults.camera[11];
    const float eye=defaults.home[0];
    Viewpoint home;
    home.move(0,0,0,0,0,eye);
    // One degree either side of north, both near-opposite directions and
    // several complete turns. Measure camera motion against elapsed wall time.
    for(int fps:{30,60,120})for(float degrees:{-1.f,1.f,179.f,181.f,721.f,-1079.f}){
        CameraRig rig;
        rig.adjustEye(.6f);
        rig.view.move(degrees,35,80,-43,.3f,rig.eye,360);
        auto from=rig.view;
        float startEye=rig.eye;
        rig.gesture(3,.2f,0,360); // unconsumed pinch must not leak into the return
        assert(rig.active());
        rig.reset(start,false);
        assert(rig.returning&&!rig.motion.active);
        float yaw=remainderf(from.state[17]-home.state[17],turn);
        float distance=abs(yaw);
        for(int frame=0;frame<=ceil(duration*fps);frame++){
            double elapsed=double(frame)/fps;
            if(frame==3)rig.reset(start+elapsed,false); // idempotent while traveling
            rig.advance(start+elapsed,1.f/fps,360);
            double t=min(elapsed/duration,1.);
            double remaining=1-t*t*(3-2*t);
            assert(rig.active()==(elapsed<duration));
            assert(abs(rig.eye-eye-(startEye-eye)*remaining)<1e-5);
            for(int j:{2,3,5,18})
                assert(abs((rig.view.state[j]-home.state[j])-(from.state[j]-home.state[j])*remaining)<.003);
            float delta=remainderf(rig.view.state[17]-home.state[17],turn);
            assert(abs(delta-yaw*remaining)<.012 && abs(delta)<=distance+.004);
            distance=abs(delta);
        }
        for(int j=0;j<20;j++)assert(rig.view.state[j]==home.state[j]);
        assert(rig.eye==eye && !rig.active());
    }
    CameraRig rig;
    rig.reset(start,false);
    assert(!rig.active());
    rig.gesture(8,6,0,590);
    rig.gesture(1,-12,0,590);
    rig.gesture(4,3,0,590);
    for(int i=0;i<60;i++)rig.advance(i/60.,1.f/60,590);
    assert(abs((rig.view.state[18]-home.state[18])*360/turn-6)<.01);
    assert(abs(rig.view.state[17]*360/turn-12)<.01);
    assert(rig.view.state[5]>1.15f);
    rig.adjustEye(.45f);
    Sea sea;
    sea.render(320,.75,eye);
    auto original=sea.pixels;
    rig.reset(start,false);
    rig.advance(start+.5*duration,1.f/60,590);
    assert(abs(rig.eye-eye-.225f)<1.e-6);
    sea.camera=rig.view;
    sea.render(320,.75,rig.eye);
    assert(sea.pixels!=original);
    rig.gesture(2,30,0,590);
    assert(!rig.returning && rig.active());
    rig.advance(start+duration,1.f/60,590);
    assert(rig.view.state[2]!=home.state[2]);
    rig.reset(start+1,false);
    rig.advance(start+1.1,1.f/60,590);
    rig.adjustEye(.15f);
    assert(!rig.active() && rig.eye>eye);
    rig.reset(start+2,false);
    rig.advance(start+2+duration,1.f/60,590);
    sea.camera=rig.view;
    sea.render(320,.75,rig.eye);
    assert(!rig.active() && sea.pixels==original);
    rig.gesture(0,96,51,590);
    rig.advance(start+3,1.f/60,590);
    rig.adjustEye(.6f);
    rig.reset(start+3.1,true);
    assert(!rig.active() && rig.eye==eye);
    sea.camera=rig.view;
    sea.render(320,.75,rig.eye);
    assert(sea.pixels==original);
    fprintf(stderr,"Reset passed at 30/60/120 Hz, shortest yaw, repeat, interruption, Reduce Motion, and pixel-identical paused return\n");
}
static void checkAudio(Sea& sea) {
    // Turn past a fixed source. Its earlier, nearer ear must swap.
    vector<float> flat(Sea::tileFloats);
    float ear[Stereo::targets]={},anchor[2]={32,0},listener[11]={1,0,0,0,0,1,1,0,0,0,12};
    auto listen=[&]{((Listen)listenCode)(listener,flat.data(),anchor,ear,1,defaults.listen);};
    listen();
    assert(ear[0]<ear[1] && ear[2]>ear[3] && ear[3]>=2 && ear[2]<=30);
    float near=ear[1],far=ear[0],itd=ear[2]-ear[3];
    listener[0]=-1;
    listen();
    assert(abs(ear[1]-far)<1e-6f && abs(ear[0]-near)<1e-6f);
    listener[10]=220;
    listen();
    assert(ear[0]<near*.3f);
    listener[8]=-32;
    listen();
    assert(ear[0]==0 && ear[1]==0);
    // Feed one impulse through the circular buffer at two known offsets.
    Voice impulse{1};
    float pan[Stereo::targets]={1,1,8.25,12.5},quiet[9]={},l[32]={},r[32]={};
    memcpy(impulse.spatial,pan,sizeof(impulse.spatial));
    impulse.ring[63]=.5f;
    ((Space)spaceCode)(&impulse,l,r,32,pan,quiet,1,0);
    assert(l[7]==.375f&&l[8]==.125f&&r[11]==.25f&&r[12]==.25f);
    Stereo stereo;
    stereo.enabled=true;
    constexpr unsigned n=401;
    float x[n+2]={},y[n+2]={};
    x[n+1]=y[n+1]=1;
    double sum=0,energy=0,peak=0,seconds=0,positionSeconds=0;
    FILE *preview=getenv("OCEAN_TEST_AUDIO")?fopen(getenv("OCEAN_TEST_AUDIO"),"wb"):nullptr;
    stereo.write(x+1,y+1,0);
    for(int b=0;b<760;b++){
        if(b==720)stereo.enabled=false;
        if(b%2==0){
            sea.simulate(b*n/48000.f);
            sea.camera.move(b>160&&b<520?2.5:0,0,0,0,0,1.45);
            auto start=secondsNow();
            stereo.position(sea.camera.state,sea.fields.data());
            positionSeconds+=secondsNow()-start;
        }
        auto begin=secondsNow();
        stereo.write(x+1,y+1,n);
        seconds+=secondsNow()-begin;
        assert(x[0]==0 && y[0]==0 && x[n+1]==1 && y[n+1]==1);
        for(unsigned i=1;i<=n;i++){
            assert(isfinite(x[i])&&isfinite(y[i]));
            peak=max(peak,double(max(abs(x[i]),abs(y[i]))));
            energy+=x[i]*x[i]+y[i]*y[i];
            sum+=abs(x[i]-y[i]);
            if(preview){float sample[]={x[i],y[i]};fwrite(sample,4,2,preview);}
        }
    }
    if(preview)fclose(preview);
    assert(sum>10&&peak<.9&&peak>.03);
    assert(abs(x[n])+abs(y[n])<.00001);
    fprintf(stderr,"Spatial surf, reversal, distance, fractional delays, mute passed. ITD %.1f samples, peak %.3f, RMS %.4f, mix %.2f%% of one core, positioning %.1f us per frame\n",
        itd,peak,sqrt(energy/(2*n*760)),100*seconds/(n*760/48000.),positionSeconds*1e6/380);
}
#include "dive.hpp"
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--dive-stress")){
        checkDiveFrames(true);
        return 0;
    }
    if(argc>1&&!strcmp(argv[1],"--dive-audio")){
        diveAudio(argc>2?atoi(argv[2]):120,argc>3&&!strcmp(argv[3],"--reverse"),stdout);
        return 0;
    }
    if(argc>1) return benchmark(argc-1,argv+1);
    checkTables();
    checkLunarAtlas();
    checkCameraRays();
    checkLightAim();
    checkCoarseWater();
    checkWaterTransitions();
    checkMovingAim();
    checkVisibleZoom();
    checkMarineHaze();
    checkCloudParallax();
    checkMoonExposure();
    checkAtmosphere();
    checkLunation();
    checkShortWaves();
    checkLOD();
    checkPacing();
    checkReset();
    checkReverse();
    checkLighting();
    checkReverseSources();
    checkBreakers();
    checkDiveClock();
    checkDiveFrames(false);
    checkWetMix();
    diveAudio(120,false,nullptr);
    diveAudio(60,true,nullptr);
    Motion level;
    assert(level.adjustEye(1,-.5f)==.875f&&level.adjustEye(3,1.5f)==4);
    assert(abs(level.adjustEye(1.45f,.15f)-1.6f)<1e-6f);
    SurfState state{0x35723a9u};
    float samples[514]={};
    samples[513]=1;
    float peak=0;
    for(int b=0;b<1000;b++){
        ((Surf)surfCode)(&state,samples+1,512,b<950?.32f:0.f,0,0);
        for(int i=1;i<=512;i++){
            assert(isfinite(samples[i]));
            peak=max(peak,abs(samples[i]));
        }
        assert(samples[0]==0 && samples[513]==1);
    }
    assert(peak>.01 && peak<1 && abs(samples[512])<.00001);
    fprintf(stderr,"Surf output bounded, peak %.4f, mute ramp passed\n",peak);
    float a[256*32]={};a[128*32]=1;
    ((FFT)fftCode)(a,scene,128);
    for(int i=0;i<512;i++)assert(abs(a[(i/2)*32+i%2]-((const float*)scene)[i])<.00001f);
    Sea sea;
    checkDisplay(sea);
    Sea audioSea;
    checkAudio(audioSea);
    // Compare both 2D transforms against direct sums, independent of the FFT.
    sea.render(320,0.75f);
    auto original=sea.pixels;
    for(int j=0;j<2;j++)for(int x:{0,17,249})for(int y:{0,93,255}){
        double expected=0;
        for(int i=0;i<512;i++){
            const auto p=scene+526336+8192*j+16*i;
            unsigned index; float a[3];
            memcpy(&index,p,4); memcpy(a,p+4,12);
            auto reverse=[](unsigned v){
                int n=0;
                for(int k=0;k<8;k++)n=2*n+((v>>k)&1);
                return n;
            };
            double phase=ceil(.75*a[1]+a[2])/65536.;
            expected+=a[0]*cos(2*M_PI*(phase+(x*reverse(index)+y*reverse(index>>8))/256.));
        }
        assert(abs(expected-sea.grids[131072*j+512*y+2*x])<.00001);
    }
    sea.render(320,1.f);
    assert(sea.pixels!=original);
    sea.render(320,.75f);
    assert(sea.pixels==original);
    for(auto c:original)assert((c>>24)==255);
    fprintf(stderr,"18 Fourier samples, animation, deterministic replay and opacity passed\n");
    auto &cam=sea.camera;
    for(int mode=0;mode<3;mode++){
        cam=Viewpoint{};
        cam.move(mode==0?130:0,mode==0?70:0,mode==1?65:0,mode==1?45:0,mode==2?.4f:0,1.45f);
        sea.render(320,.75f);
        assert(sea.pixels!=original);
        auto s=cam.state;
        assert(abs(hypot(s[0],s[1])-1)<1e-5);
        assert(abs(hypot(s[6],s[7])-1)<1e-5);
        assert(abs(s[8]+s[1]*s[10]/s[4]-s[2])<.001);
        assert(abs(s[9]+s[0]*s[10]/s[4]-s[3])<.001);
        if(mode==0)assert(s[1]>.3f && s[4]>.4f);
        if(mode==1)assert(s[2]>5 && s[3]>115);
        if(mode==2)assert(s[10]<18);
    }
    for(int i=0;i<100;i++)cam.move(30,100,1,1,.2,1.45);
    assert(cam.state[18]==15436 && cam.state[5]==8);
    for(int i=0;i<100;i++)cam.move(-30,-100,1,1,-.2,1.45);
    assert(cam.state[18]==defaults.camera[12] && cam.state[5]==.22f);
    cam=Viewpoint{};
    sea.render(320,.75f);
    assert(sea.pixels==original);
    fprintf(stderr,"Orbit pivot, pan, zoom, bounds and reset passed\n");
    cam.move(0,-25,0,0,100,1.45f);
    assert(abs(cam.state[10]-10)<.0001f);
    assert(cam.state[5]==8 && cam.state[21]==4.5f);
    float closeZ=cam.state[9];
    cam.move(0,0,0,0,-.02,1.45f);
    assert(cam.state[10]>=10 && cam.state[9]<closeZ-.1f && cam.state[21]<4.5f);
    fprintf(stderr,"The first reverse pinch widens the lens and moves the eye back at minimum height\n");
    for(float viewport:{450.f,900.f,1536.f}){
        cam=Viewpoint{};
        cam.move(viewport,0,0,0,0,1.45,viewport);
        assert(abs(cam.state[1])<1e-5 && cam.state[0]>.99999f);
        float radius=hypot(cam.state[9]-cam.state[3],cam.state[10]);
        cam.move(viewport/4,0,0,0,0,1.45,viewport);
        assert(cam.state[1]>.99999f && abs(cam.state[0])<1e-5);
        assert(abs(hypot(cam.state[8]-cam.state[2],cam.state[10])-radius)<1.e-4f);
        cam.move(0,0,viewport,0,0,1.45,viewport);
        assert(abs(cam.state[3]-(defaults.camera[3]-radius))<1.e-4f);
    }
    for(float frequency:{30.f,60.f,120.f}){
        Motion m;
        cam=Viewpoint{};
        m.send(0,225,0,900);
        m.send(2,-30,7,900);
        m.send(1,180,0,900);
        m.send(3,.25f,0,900);
        int steps=0;
        while(m.active&&steps<120){m.advance(cam,1/frequency,1.45,900);steps++;}
        assert(steps>1&&steps<frequency*.5);
        assert(cam.state[1]<-.9999f);
        assert(abs(cam.state[5]-1.25f)<.002);
        assert(cam.state[2]!=0);
        m.send(4,1,0,900);
        for(int i=0;i<120;i++)m.advance(cam,1/frequency,1.45,900);
        assert(abs(cam.state[5]-1.25f/.95f)<.002);
        m.send(5,1.e10f,0,900);
        for(int i=0;i<120;i++)m.advance(cam,1/frequency,1.45,900);
        assert(cam.state[5]==.22f);
    }
    fprintf(stderr,"Viewport-relative orbit, pan, twist, dolly and damping at 30/60/120 Hz passed\n");
}
