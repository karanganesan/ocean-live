#pragma once
#include "lighting.hpp"

static void checkCoarseWater(){
    Sea sea;
    sea.simulate(-.6875);
    const float* full=sea.fields.data();
    int sites=0;
    for(int n:{64,16}){
        const int step=256/n,span=(n+1)*(n+1)*4;
        const float *level=full+(n==64?Sea::halfMeterOffset:Sea::twoMeterOffset);
        vector<float> scratch(span+8,-128);
        ((Coarse)coarseCode)(n==64?full:full+Sea::halfMeterOffset,scratch.data()+4,n);
        assert(equal(level,level+span,scratch.data()+4));
        for(int i=0;i<4;i++)assert(scratch[i]==-128&&scratch[i+span+4]==-128);
        for(int z=0;z<=n;z++)for(int x=0;x<=n;x++){
            for(int c=0;c<4;c++){
                double total=0;
                for(int j=0;j<step;j++)for(int i=0;i<step;i++)
                    total+=full[4*((step*(z%n)+j)*257+step*(x%n)+i)+c];
                assert(abs(level[4*(z*(n+1)+x)+c]-total/(step*step))<1.e-6);
            }
            sites++;
        }
    }
    fprintf(stderr,"%d wrapped swell samples, two filter scales and boundary guards passed\n",sites);
}

// Verify the projected map, including scratch space and every 2x2 reduction.
static void checkLunarAtlas(){
    constexpr size_t n=std::size(lunar), scratch=2*128*128;
    constexpr float guard=-13093;
    vector<float> disk(n+8,guard), sums(scratch+8,guard), reference(scratch);
    fill_n(sums.data()+4,scratch,0);
    using Project=void(*)(float*,const unsigned char*,const unsigned char*,float*);
    ((Project)lunarCode)(disk.data()+4,lroc,scene+2048,sums.data()+4);
    for(int i=0;i<4;i++){
        assert(disk[i]==guard&&disk[n+4+i]==guard);
        assert(sums[i]==guard&&sums[scratch+4+i]==guard);
    }
    assert(equal(lunar,lunar+n,disk.data()+4));
    auto angle=[](int i){return (i+.5-256)*M_PI/512;};
    for(int y=0;y<512;y++){
        int j=int(fmaf(64,float(sin(angle(y))),64));
        for(int x=0;x<512;x++){
            int i=int(fmaf(64*float(cos(angle(y))),float(sin(angle(x))),64));
            assert(i>=0&&i<128&&j>=0&&j<128);
            reference[2*(128*j+i)]+=lroc[y*1024+x+256];
            reference[2*(128*j+i)+1]++;
        }
    }
    assert(equal(reference.begin(),reference.end(),sums.data()+4));
    for(int i=0;i<128*128;i++){
        double samples=reference[2*i+1];
        double v=samples?.125+pow(reference[2*i]/(samples*160.),2):.875;
        assert(abs(lunar[i]-v)<.000001);
    }
    const float *p=lunar;
    for(int d=128;d>4;d/=2){
        for(int y=0;y<d;y+=2)for(int x=0;x<d;x+=2){
            int i=y*d+x;
            double v=.25*(p[i]+double(p[i+1])+p[i+d]+p[i+d+1]);
            assert(abs(p[d*d+(y/2)*(d/2)+x/2]-v)<.000001);
        }
        p+=d*d;
    }
    assert(p+16==lunar+n);
    fprintf(stderr,"Lunar near hemisphere, %zu linear texels, six levels and scratch guards passed\n",n);
}

static void checkCameraRays(){
    unsigned checks=0;
    for(int h:{240,401,720,1180,2168,4321})for(float z:{.22f,.5f,1.f,2.f,3.5f,5.f,8.f})
    for(float pitch:{-90.f,-12.f,-.01f,0.f,33.f,90.f}){
        int w=h*16/10;
        Viewpoint v;
        v.move(53,pitch,-100,15,z-1,1.45f,360);
        v.project(w,h,8,1.25);
        const auto s=v.state;
        double f=h*(1.+z)/2;
        assert(abs(s[22]/f-1)<.000001&&abs(s[23]*f-1)<.000001);
        assert(abs(s[24]+.5*(w-1)/f)<.000001&&abs(s[25]*f-8)<.00001);
        for(int y:{0,h/2,h-1}){
            double v=(y-.5*(h-1))/f;
            assert(abs(s[27]+y*s[28]-(s[7]+s[6]*v))<.000001);
            assert(abs(s[29]+y*s[30]-(s[6]-s[7]*v))<.000001);
        }
        assert(abs(s[31]-(64-s[10]/256.))<.000004);
        assert(abs(s[32]-(s[8]/256.+1.25*.25))<.000001);
        assert(abs(s[33]-s[9]/256.)<.000001);
        const auto &patch=v.patch;
        int size=128,offset=0;
        double desired=f*6*defaults.moon[67];
        while(size>8&&size/2>desired){offset+=size*size;size/=2;}
        assert(patch.tex==lunar+offset&&patch.width==size);
        assert(abs(patch.weight-clamp(2*desired/size-1.,0.,1.))<.000001);
        checks++;
    }
    // The same small input should have the same displacement on the image plane.
    for(float z:{.22f,1.f,2.f,8.f}){
        CameraRig rig;
        rig.view.move(0,0,0,0,z-1,1.45);
        rig.gesture(0,9,-4,900);
        auto m=rig.motion.state;
        assert(abs(m[0]*rig.view.state[21]-9)<.00001);
        assert(abs(m[1]*rig.view.state[21]+4)<.00001);
        rig.gesture(1,-12,0,900);
        assert(abs(m[0]-9/rig.view.state[21]-30)<.00001);
    }
    fprintf(stderr,"%u lens, pitch, viewport and mip selections plus lens-sensitive orbit passed\n",checks);
}

static float blueAt(const unsigned *pixel){
    __fp16 rgba[4];memcpy(rgba,pixel,8);return rgba[2];
}
static void checkLightAim(){
    const double dt=defaults.home[1];
    double worst=0;
    for(bool reduced:{false,true})for(int i=0;i<=120;i++){
        CameraRig rig;
        rig.adjustEye(.25f);
        rig.view.move(237,22,-37,14,7,rig.eye,360);
        Viewpoint start=rig.view;
        float targetEye=rig.eye;
        alignas(16) float sky[std::size(defaults.moon)];
        float night=i/120.f;
        ((Palette)paletteCode)(sky,defaults.palette,defaults.moon,defaults.twilight,night);
        rig.centerLight(4,reduced,night);
        assert(rig.active()!=reduced);
        if(!reduced){
            rig.advance(4+dt/2,1./120,900);
            assert(rig.active()&&rig.view.state[18]!=start.state[18]);
            rig.advance(4+dt,1./120,900);
        }
        assert(!rig.active()&&rig.eye==targetEye);
        for(int j:{2,3,5,21})assert(rig.view.state[j]==start.state[j]);
        auto [u,v]=projectLight(rig.view,sky,3456,2168);
        worst=max(worst,hypot(u-1727.5,v-1083.5));
        rig.reset(5,reduced);
        rig.advance(6,1./60,900);
        for(int j:{2,3,5,17,18})assert(rig.view.state[j]==defaults.camera[j]);
    }
    CameraRig rig;
    rig.centerLight(0,false,1);
    rig.advance(.2,1./60,720);
    rig.reset(.2,false);
    rig.advance(.8,1./60,720);
    assert(!rig.active()&&rig.view.state[18]==defaults.camera[18]);
    rig.centerLight(1,false,0);
    rig.gesture(0,5,0,720);
    assert(!rig.returning&&rig.motion.active);
    fprintf(stderr,"Light centering with 121 palettes, interruption, reset and Reduce Motion passed. Worst error at 3456x2168: %.4f px\n",worst);
    assert(worst<.01);
}
static void checkMovingAim(){
    int samples=0;
    double worst=0;
    for(int hz:{30,60,120})for(bool night:{false,true})for(int input:{3,4,5})
    for(bool switchBack:{false,true}){
        CameraRig rig;
        Lighting sky;
        sky.select(!night,0,true);
        sky.select(night,0,false);
        // Straddle the heading opposite the light. Re-evaluating the short
        // arc during the move could switch direction and jump an entire frame.
        rig.view.move(night?198.95f:198.51f,10,37,-8,0,rig.eye,360);
        auto start=rig.view;
        rig.centerLight(0,false,sky.mix);
        double prev=rig.view.state[17],z=rig.view.state[5];
        for(int i=0;i<=2*hz;i++){
            double t=double(i)/hz;
            if(i==hz*2/3&&switchBack)sky.select(!night,t,false);
            if(i>0&&i<=12)rig.gesture(input,input==3?.28f:input==4?5.f:-28.f,0,900);
            sky.advance(t);
            rig.advance(t,1.f/hz,900,&sky);
            auto q=rig.view.state;
            assert(q[2]==start.state[2]&&q[3]==start.state[3]);
            assert(q[5]>=z&&q[5]<=8);
            if(i==4)assert(q[5]>1.1);
            z=q[5];
            // Peak cubic derivative is 1.5. Allow the half turn, plus the
            // small change in azimuth as the light itself moves.
            assert(abs(remainder(q[17]-prev,65536.))<(1.5*32768/defaults.home[1]+1024)/hz);
            prev=q[17];
            if(t<defaults.home[1])continue;
            alignas(16) float p[std::size(defaults.moon)];
            ((Palette)paletteCode)(p,defaults.palette,defaults.moon,defaults.twilight,sky.mix);
            auto [u,v]=projectLight(rig.view,p,3456,2168);
            worst=max(worst,hypot(u-1727.5,v-1083.5));
            samples++;
        }
        assert(!rig.active()&&!rig.aiming&&z==8);
        // A later light change without another aim must leave the camera alone.
        auto end=rig.view;
        sky.select(!sky.night(),2,true);
        rig.advance(2.1,1.f/hz,900,&sky);
        for(int j:{2,3,5,17,18})assert(end.state[j]==rig.view.state[j]);
    }
    fprintf(stderr,"Moving light with simultaneous pinch, wheel, middle drag and light reversal. %d centered frames at 30/60/120 Hz, max error %.4f px\n",samples,worst);
    assert(worst<.01);
}
// Derive centers from displayed linear radiance, independently of the vertices.
// The camera is aimed a little off either disk so centering alone cannot pass.
static void checkVisibleZoom(){
    constexpr int w=1152,h=720;
    vector<unsigned> image(w*h*2);
    Sea sea;
    for(int night:{0,1}){
        const auto light=night?defaults.moon:defaults.palette;
        const double yaw=atan2(-light[40],light[42])*180/M_PI-5;
        const double pitch=-asin(light[41])*180/M_PI-360.*defaults.camera[18]/65536+3;
        double maxOffset=0,first=0,last=0;
        for(int dx:{4,8,12}){
            double previousX=0,previousY=h,previousDiameter=0;
            for(float z:{.22f,1.f,2.f,4.f,8.f}){
                sea.camera=Viewpoint{};
                sea.camera.move(yaw,pitch,0,0,z-1,1.45,360);
                sea.frame(w,h,1.55,1.45,dx,dx/2,image.data(),2*w,true,night);
                auto [u,v]=projectLight(sea.camera,light,w,h);
                double radius=h*(1.+z)*defaults.moon[67];
                double xsum=0,ysum=0,area=0;
                for(int y=int(v-2*radius-3);y<v+2*radius+3;y++){
                    int left=w,right=-1;
                    for(int x=int(u-2*radius-3);x<u+2*radius+3;x++){
                        assert(x>=0&&y>=0&&x<w&&y<h);
                        double b=blueAt(&image[2*(y*w+x)]);
                        if(b>(night?.5:1.4)){left=min(left,x);right=max(right,x);}
                    }
                    // Measure the outward edges. A dark mare inside the
                    // silhouette should not subtract from its apparent area.
                    if(right>=left){
                        int width=right-left+1;
                        xsum+=.5*(left+right)*width;ysum+=y*width;area+=width;
                    }
                }
                assert(area>0);
                double cx=xsum/area,cy=ysum/area,diameter=2*sqrt(area/M_PI);
                maxOffset=max(maxOffset,hypot(cx-u,cy-v));
                assert(cx>previousX+5&&cy<previousY-5&&diameter>previousDiameter+1);
                assert(abs(.5*diameter-radius)<1.15);
                if(z==.22f)first=diameter;
                previousDiameter=last=diameter;
                previousX=cx;previousY=cy;
            }
        }
        fprintf(stderr,"%s: 15 HDR positions, apparent diameter %.1f to %.1f pixels at %dx%d, worst center error %.3f pixels\n",
            night?"Moon":"Sun",first,last,w,h,maxOffset);
        assert(maxOffset<1);
    }
}
static void checkMarineHaze(){
    // A tracing miss used to follow a stray branch into the sky shader. At
    // this angle a handful of single pixels went dark just under the horizon.
    constexpr int w=864,h=540;
    Sea sea;
    vector<unsigned> image(w*h*2);
    for(float night:{0.f,.5f,1.f}){
        sea.frame(w,h,1.55,1.45,4,3,image.data(),2*w,true,night);
        const int y=int(h*.5-h*sea.camera.state[4]+6);
        for(int x=0;x<w;x++){
            float b=blueAt(&image[2*(y*w+x)]);
            assert(b>(night==0?.3f:night==1?.025f:.08f));
        }
    }
    fprintf(stderr,"Grazing ray misses fade into haze in daylight, twilight and moonlight\n");
}

static void checkCloudVolume(const float *clouds){
    constexpr size_t n=256*256;
    // Rebuild the atlas in guarded storage before checking the integrated
    // channels against an independent double precision transport sweep.
    vector<float> map(Sea::tileFloats+8,-100),scratch(2*n+8,-100);
    using Cloud=void(*)(float*,float*,unsigned,float);
    ((Cloud)cloudCode)(map.data()+4,scratch.data()+4,0x8e2587b3,defaults.surf[9]);
    for(int i=0;i<4;i++){
        assert(map[i]==-100&&map[Sea::tileFloats+4+i]==-100);
        assert(scratch[i]==-100&&scratch[2*n+4+i]==-100);
    }
    assert(equal(clouds,clouds+Sea::tileFloats,map.data()+4));
    auto index=[](int x,int z){return (z&255)*256+(x&255);};
    auto noise=[&](int x,int z){return clouds[4*((x&255)+257*(z&255))+2];};
    vector<double> sky(n,1),below(n),coverage(n),scattered(n);
    for(int y=0;y<16;y++){
        double h=(y+.5)/8-1;
        for(int z=0;z<256;z++)for(int x=0;x<256;x++){
            auto i=index(x,z);
            double erosion=noise(3*x+z+37+3*y,3*z-x+91+y);
            double rho=clamp(.4375-.75*h*h+1.25*noise(x,z)+.5*erosion,0.,1.);
            double incident=.625*sky[index(x,z+2)]+.375*sky[index(x+1,z+2)];
            double attenuation=1/(1+.15625*rho);
            below[i]=incident*attenuation*attenuation;
            double opacity=.1875*rho;
            scattered[i]=opacity*incident*attenuation+(1-opacity)*scattered[i];
            coverage[i]=opacity+(1-opacity)*coverage[i];
        }
        sky.swap(below);
    }
    int lit=0,shadow=0;
    for(int z=0;z<=256;z++)for(int x=0;x<=256;x++){
        auto i=index(x,z);
        auto pixel=clouds+4*(z*257+x);
        double light=.625+.5*(scattered[i]+1./64)/(coverage[i]+1./64);
        assert(abs(pixel[0]-(.75*coverage[i]+.25*noise(x,z)-.375))<1.e-6);
        assert(abs(pixel[1]-light)<1.e-6&&pixel[2]==noise(x,z));
        assert(abs(pixel[3]-coverage[i])<1.e-6);
        lit+=coverage[i]>.35&&light>1;
        shadow+=coverage[i]>.35&&light<.75;
    }
    fprintf(stderr,"16 cloud layers, %d bright and %d shadowed columns, wrapped edges and scratch guards passed\n",lit,shadow);
    assert(lit>100&&shadow>100);
}

static void checkCloudParallax(){
    Sea sea;
    auto base=sea.fields.data();
    const auto clouds=base+2*Sea::tileFloats;
    auto value=[&](int x,int z,int channel=0){return clouds[4*((x&255)+257*(z&255))+channel];};
    checkCloudVolume(clouds);
    auto density=[&](double x,double z){
        int i=floor(x),j=floor(z);
        double a=x-i,b=z-j;
        return (1-b)*((1-a)*value(i,j)+a*value(i+1,j))+
                   b*((1-a)*value(i,j+1)+a*value(i+1,j+1));
    };
    int moved=0,checks=0;
    double error=0;
    for(float night:{0.f,.5f,1.f}){
        alignas(16) float sky[std::size(defaults.moon)];
        ((Palette)paletteCode)(sky,defaults.palette,defaults.moon,defaults.twilight,night);
        CameraRig rig;
        rig.centerLight(0,true,night);
        for(double time:{-250.,-1.,0.,4.33,35.,76.,180.})for(float z:{.22f,1.f,8.f}){
            float fixed[8]{};
            for(float pan:{0.f,130.f,-260.f}){
                Viewpoint v=rig.view;
                v.move(0,0,pan,pan*.5f,z-1,1.45,900);
                v.project(1,1,4,time);
                float direct[8],sample[8];
                auto draw=(Draw)drawCode;
                draw(base,direct,0,0,sky,base+Sea::tileFloats,v.state);
                draw(base,sample,1,0,sky,base+Sea::tileFloats,v.state);
                assert(hypot(sample[0],sample[1])<.0001);
                assert(abs(sample[7]-direct[7])<.0001);
                double d=(64.-v.state[10]/256.)/(sky[41]+.125);
                double x=v.state[8]/256.+time*.25-sky[40]*d;
                double y=1.875*(v.state[9]/256.+sky[42]*d);
                double noise=density(x,y)+.375*density(x+3*y-time*.125,y-3*x);
                double opacity=clamp(.1875+1.375*noise,0.,1.)*2.*sky[41];
                double veil=clamp((2.*sky[41]-.125)*8.,0.,1.);
                error=max(error,abs(direct[7]-(opacity-1)*veil));
                assert(direct[7]>=-1&&direct[7]<=0);
                if(!pan)copy_n(sample,8,fixed);
                else{
                    // Stars and disk are directions. Only the finite cloud
                    // deck experiences parallax under a pure translation.
                    assert(equal(sample,sample+4,fixed));
                    moved+=abs(sample[7]-fixed[7])>.001;
                }
                checks++;
            }
        }
    }
    fprintf(stderr,"%d cloud and glint visibility checks, %d measurable parallax shifts. Worst transmission error %.6f\n",checks,moved,error);
    assert(moved>25&&error<.0001);
}

static void checkMoonExposure(){
    CameraRig rig;
    rig.centerLight(0,true,1);
    rig.view.move(0,0,0,0,7,rig.eye);
    Sea sea;
    sea.camera=rig.view;
    // A narrow crop retains the full height and therefore the same optics.
    constexpr int w=288,h=2168;
    vector<unsigned> hdr(w*h*2),sdr(w*h);
    sea.frame(w,h,1.55,rig.eye,8,4,hdr.data(),2*w,true,1);
    sea.frame(w,h,1.55,rig.eye,8,4,sdr.data(),w,false,1);
    int hot=0,count=0,lo=255,hi=0;
    for(int y=h/2-56;y<h/2+56;y++)for(int x=w/2-56;x<w/2+56;x++){
        int i=y*w+x;
        __fp16 rgba[4];memcpy(rgba,&hdr[2*i],8);
        for(int c=0;c<3;c++){
            double linear=rgba[c],d=max(0.,linear-.625);
            double encoded=sqrt(linear-d*d/(d+.375))*255.;
            int actual=(sdr[i]>>(16-8*c))&255;
            assert(abs(actual-encoded)<1.1);
        }
        if(hypot(x-(w-1)*.5,y-(h-1)*.5)<42){
            hot+=rgba[2]>1;
            int b=sdr[i]&255;
            lo=min(lo,b);hi=max(hi,b);count++;
        }
    }
    assert(hot>count/8&&hi-lo>50&&hi<255);
    fprintf(stderr,"Close moon: %d of %d blue samples over reference white in HDR. SDR interior spans %d..%d without clipping\n",hot,count,lo,hi);
}

// The analytic wind ripples affect the shading normal only. Validate their
// physical frequencies and the transition to fully filtered-out detail.
static void checkShortWaves(){
    Viewpoint v;
    v.move(40,82,0,0,7,1.45);
    for(double t:{-3.25,-.25,0.,.125,2.125}){
        v.project(321,2168,4,t);
        for(int j=0;j<8;j++){
            auto p=defaults.capillary+4*j;
            auto lane=v.state+44+24*(j/4)+(j%4);
            double k=2*M_PI*hypot(p[0],p[1]);
            double f=sqrt(k*(9.81+.00007122*k*k))/(2*M_PI);
            assert(abs(lane[0]*8-p[0])<.00001&&abs(lane[4]*8-p[1])<.00001);
            assert(abs(remainder(lane[8]-(t*f+p[3]),1.))<.00002);
            assert(abs(lane[12]-k/(64*M_PI))<.000001);
            assert(abs(lane[16]-2*M_PI*p[0]*p[2])<.000001);
            assert(abs(lane[20]-2*M_PI*p[1]*p[2])<.000001);
        }
    }
    Sea sea;
    sea.simulate(2.83);
    auto grid=sea.fields.data();
    auto scan=[&](int height,double t,bool enabled){
        v.project(321,height,4,t);
        if(!enabled)for(int i:{60,84})fill_n(v.state+i,8,0);
        array<float,8*81> vertices;
        auto draw=(Draw)drawCode;
        draw(grid,v.state+34,0,0,defaults.moon,grid+Sea::tileFloats,v.state);
        draw(grid,vertices.data(),81,height/2,defaults.moon,grid+Sea::tileFloats,v.state);
        return vertices;
    };
    auto coarse=scan(96,.75,true);
    assert(coarse==scan(96,.75,false));
    auto fine=scan(2168,.75,true),plain=scan(2168,.75,false);
    auto next=scan(2168,.75+.00001,true);
    double maxShift=0,instant=0;
    for(int i=0;i<81*8;i+=8){
        assert(fine[i+3]==plain[i+3]&&fine[i+7]==plain[i+7]);
        for(int c=0;c<3;c++){
            maxShift=max(maxShift,abs(double(fine[i+c])-plain[i+c]));
            instant=max(instant,abs(double(fine[i+c])-next[i+c]));
        }
    }
    assert(maxShift>.005&&maxShift<.2&&instant<.001);
    vector<array<float,8*81>> forward;
    for(int j=-24;j<=24;j++)forward.push_back(scan(2168,j/120.,true));
    for(int j=24;j>=-24;j--)assert(scan(2168,j/120.,true)==forward[j+24]);
    fprintf(stderr,"Eight wind ripples, independent dispersion, near/far cutoff and 49 reverse samples passed. Peak reflected-ray change %.6f over 10 microseconds\n",instant);
}
