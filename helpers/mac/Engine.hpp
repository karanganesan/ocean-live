#pragma once
#include "Data.hpp"
#include <dispatch/dispatch.h>
#include <algorithm>
#include <chrono>
#include <memory>
#include <limits>
#include <array>
#include <vector>
#include <cstring>
using namespace std;
inline double secondsNow(){return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();}
extern "C" {
extern const unsigned char cameraCode[] asm("section$start$__TEXT$__camera");
extern const unsigned char diveCode[] asm("section$start$__TEXT$__dive");
extern const unsigned char waterlineCode[] asm("section$start$__TEXT$__waterline");
extern const unsigned char underCode[] asm("section$start$__TEXT$__under");
extern const unsigned char focusCode[] asm("section$start$__TEXT$__focus");
extern const unsigned char filmCode[] asm("section$start$__TEXT$__film");
extern const unsigned char plumeCode[] asm("section$start$__TEXT$__plume");
extern const unsigned char scrubCode[] asm("section$start$__TEXT$__scrub");
extern const unsigned char lensCode[] asm("section$start$__TEXT$__lens");
extern const unsigned char capillaryCode[] asm("section$start$__TEXT$__capillary");
extern const unsigned char aimCode[] asm("section$start$__TEXT$__aim");
extern const unsigned char phaseCode[] asm("section$start$__TEXT$__phase");
extern const unsigned char timeCode[] asm("section$start$__TEXT$__time");
extern const unsigned char fftCode[] asm("section$start$__TEXT$__fft");
extern const unsigned char transposeCode[] asm("section$start$__TEXT$__transpose");
extern const unsigned char drawCode[] asm("section$start$__TEXT$__draw");
extern const unsigned char spindriftCode[] asm("section$start$__TEXT$__spindrift");
extern const unsigned char slopesCode[] asm("section$start$__TEXT$__slopes");
extern const unsigned char epochCode[] asm("section$start$__TEXT$__epoch");
extern const unsigned char wakeCode[] asm("section$start$__TEXT$__wake");
extern const unsigned char shadeCode[] asm("section$start$__TEXT$__shade");
extern const unsigned char cloudCode[] asm("section$start$__TEXT$__cloud");
extern const unsigned char lightCode[] asm("section$start$__TEXT$__light");
extern const unsigned char coarseCode[] asm("section$start$__TEXT$__coarse");
extern const unsigned char lodCode[] asm("section$start$__TEXT$__lod");
extern const unsigned char gestureCode[] asm("section$start$__TEXT$__gesture");
extern const unsigned char homeCode[] asm("section$start$__TEXT$__home");
extern const unsigned char duskCode[] asm("section$start$__TEXT$__dusk");
extern const unsigned char paletteCode[] asm("section$start$__TEXT$__palette");
extern const unsigned char lunationCode[] asm("section$start$__TEXT$__lunation");
extern const unsigned char atmosphereCode[] asm("section$start$__TEXT$__atmosphere");
}
using Phase=void(*)(float*,const unsigned char*,const unsigned char*,unsigned,double);
using ClockStep=double(*)(double,double,int);
inline double simulationTime(double time,double dt,int rate){
    return ((ClockStep)timeCode)(time,dt,rate);
}
// A dive owns the ordinary signed ocean clock until it hands the camera
// back. Pin scrubbing to both endpoints, including the home frame.
struct DiveTimeline {
    static constexpr double duration=8;
    bool active=false, first=false;
    void restart(double &time){active=first=true;time=0;}
    void finish(){active=first=false;}
    void seek(double &time,double points,double span){
        if(!active||span<=0)return;
        first=false;
        using Scrub=double(*)(double,double,double);
        time=((Scrub)scrubCode)(time,points,span);
    }
    bool advance(double &time,double dt,int rate){
        if(first){first=false;return false;}
        time=simulationTime(time,dt,rate);
        if(!active)return false;
        if(rate>0&&time>=duration)finish();
        if(rate<0&&time<=0){time=0;return true;}
        return false;
    }
    float cursor(double time)const{return active?float(time):-1.f;}
};
using FFT=void(*)(float*,const unsigned char*,size_t);
using Transpose=void(*)(float*,float*);
using Draw=void(*)(float*,float*,unsigned,unsigned,const float*,float*,const float*);
using DivePath=void(*)(float*,const float (*)[8],float*,float);
using Waterline=unsigned(*)(float*,const float*,float*,const float*);
using Focus=void(*)(const float*,float*,const float*);
using Film=void(*)(const float*,float*,unsigned,unsigned,unsigned,const float*,const float*,const float*,float);
using Plume=void(*)(float*,const float*,const float*,unsigned,unsigned,unsigned,const float*,const float*,float);
using Under=void(*)(const float*,float*,unsigned,unsigned,const float*,const float*,const float*,const float*);
using Spindrift=void(*)(float*,const unsigned*,unsigned,unsigned,unsigned,float);
struct LunarPatch { const float *tex; unsigned width; float weight; };
static_assert(sizeof(LunarPatch)==16);
using Lens=void(*)(float*,unsigned,unsigned,unsigned,const float*,LunarPatch*,const float*,double);
using Capillary=void(*)(float*,const float*,const float*,double);
using Slopes=void(*)(const float*,const float*,const float*,void*,unsigned,const float*,float);
using Epoch=int64_t(*)(float*,double*,double);
using Wake=void(*)(const unsigned char* const*,float*,unsigned,unsigned,float);
using Shade=void(*)(const float*,const float*,unsigned*,unsigned,unsigned,const float*,float,unsigned,float,const LunarPatch*);
using Camera=void(*)(float*,const unsigned char*,float,float,float,float,float,float,float);
using Aim=void(*)(float*,const float*,const unsigned char*,float);
using Gesture=int(*)(float*,unsigned,float,float,float,float);
using Home=int(*)(float*,const float*,const float*,float*,const float*,const float*,float,float);
using Dusk=float(*)(float,float,float,float);
using Palette=void(*)(float*,const float*,const float*,const float*,float);
using Lunation=void(*)(void*,const unsigned char*,double,float,double);
using Atmosphere=void(*)(float*,float);
using Light=void(*)(const float*,float*,unsigned,float,float*);
using Coarse=void(*)(const float*,float*,unsigned);
struct Lighting {
    float mix=0,from=0,to=0;
    double start=0;
    bool active()const{return mix!=to;}
    bool night()const{return to==1;}
    void select(bool moonlight,double now,bool reducedMotion){
        if(!reducedMotion&&moonlight==night())return;
        from=mix;to=moonlight?1.f:0.f;start=now;
        if(reducedMotion)mix=to;
    }
    void advance(double now){
        if(active())mix=((Dusk)duskCode)(from,to,float(now-start),defaults.transition[0]);
    }
};
struct LunarCycle {
    static constexpr double period=2551442.89;
    float turns=0,from=0,to=0;
    double start=0;
    bool active()const{return turns!=to;}
    void next(double now,bool reducedMotion){
        ((Lunation)lunationCode)(this,nullptr,0,0,0);
        start=now;
        if(reducedMotion)turns=to;
    }
    void advance(double now){
        if(active())turns=((Dusk)duskCode)(from,to,float(now-start),defaults.transition[0]);
    }
};
struct Viewpoint {
    float state[92]={};
    LunarPatch patch{};
    Viewpoint(){
        memcpy(state,defaults.camera,sizeof(defaults.camera));
        move(0,0,0,0,0,defaults.home[0]);
    }
    void project(unsigned width,unsigned height,unsigned step,double time){
        ((Lens)lensCode)(state,width,height,step,lunar,&patch,defaults.moon,time);
        ((Capillary)capillaryCode)(state+44,defaults.capillary,defaults.dispersion,time);
    }
    void move(float dx,float dy,float px,float py,float zoom,float eye,float viewport=900.f){
        ((Camera)cameraCode)(state,scene+2048,dx,dy,px,py,zoom,eye,viewport);
    }
};
struct Motion {
    float state[15]={};
    bool active=false;
    Motion(){memcpy(state,defaults.gesture,sizeof(defaults.gesture));}
    float adjustEye(float current,float step){
        ((Gesture)gestureCode)(state,7,current,step,0,1);
        return state[14];
    }
    void send(unsigned action,float dx,float dy,float viewport,float focal=1){
        active=((Gesture)gestureCode)(state,action,dx,dy,focal,viewport);
    }
    void advance(Viewpoint &view,float dt,float eye,float viewport){
        if(!active)return;
        active=((Gesture)gestureCode)(state,6,0,0,dt,viewport);
        view.move(state[5],state[6],state[7],state[8],state[9],eye,viewport);
        if(!active)*this=Motion{};
    }
};
// Schedule camera input on the existing display clock. home.hex owns the
// interpolation and camera.hex resolves the resulting pose and orbit limits.
struct CameraRig {
    Viewpoint view;
    Motion motion;
    float eye=defaults.home[0];
    Viewpoint departure, destination;
    float travel[2]{};
    float departureEye=0;
    double start=0;
    bool returning=false, aiming=false;
    bool active()const{return returning||motion.active;}
    void animate(double now,bool reducedMotion,float targetEye){
        motion=Motion{};
        returning=!reducedMotion;
        if(reducedMotion){
            aiming=false;
            eye=targetEye;
            view=destination;
            view.move(0,0,0,0,0,eye);
            return;
        }
        travel[0]=targetEye;
        travel[1]=defaults.home[1];
        departure=view;
        departureEye=eye;
        start=now;
    }
    static void lightAngles(float *pose,float night){
        alignas(16) float sky[std::size(defaults.moon)];
        ((Palette)paletteCode)(sky,defaults.palette,defaults.moon,defaults.twilight,night);
        ((Aim)aimCode)(pose,sky,scene+2048,defaults.dispersion[3]);
    }
    void centerLight(double now,bool reducedMotion,float night){
        destination=view;
        lightAngles(destination.state,night);
        aiming=true;
        animate(now,reducedMotion,eye);
    }
    void reset(double now,bool reducedMotion){
        motion=Motion{};
        if(returning&&!aiming&&!reducedMotion)return;
        returning=aiming=false;
        // Suppress unnecessary display callbacks when already at rest at home.
        bool atHome=eye==defaults.home[0];
        for(int i:{2,3,5,17,18})atHome&=view.state[i]==defaults.camera[i];
        if(atHome)return;
        destination=Viewpoint{};
        animate(now,reducedMotion,defaults.home[0]);
    }
    void gesture(unsigned action,float dx,float dy,float viewport){
        // The three lens inputs can run alongside a turn toward the light.
        if(!aiming||action<3||action>5)returning=aiming=false;
        motion.send(action,dx,dy,viewport,view.state[21]);
    }
    void adjustEye(float step){
        returning=aiming=false;
        eye=motion.adjustEye(eye,step);
    }
    void advance(double now,float dt,float viewport,const Lighting *light=nullptr){
        if(returning){
            float live[20];
            const float *target=aiming?destination.state:nullptr;
            if(aiming&&light){
                lightAngles(live,light->mix);
                target=live;
            }
            returning=((Home)homeCode)(view.state,departure.state,destination.state,&eye,
                                      travel,target,float(now-start),departureEye);
            if(aiming&&light&&light->active())returning=true;
            if(!returning)aiming=false;
            if(!motion.active)view.move(0,0,0,0,0,eye,viewport);
        }
        motion.advance(view,dt,eye,viewport);
    }
};
struct Sea {
    Viewpoint camera;
    float moonTurns=0;
    float diveTime=-1;
    alignas(16) float water[16+std::size(defaults.optics)+2]={};
    unsigned medium=0;
    static constexpr size_t fftFloats=2*256*256*2;
    vector<float> grids=vector<float>(fftFloats);
    vector<unsigned> pixels;
    static constexpr size_t tileFloats=257*257*4;
    static constexpr size_t heightOffset=839*1024; // byte offset 0x347000 in draw.hex
    static_assert(heightOffset>=3*tileFloats+257*257);
    // After both transforms, the frequency scratch space can be reused for
    // the height/delta cache until the next simulation tick.
    static constexpr size_t halfMeterOffset=0x3c8000/sizeof(float);
    static constexpr size_t twoMeterOffset=0x3d9000/sizeof(float);
    static constexpr size_t focusOffset=0x3dc000/sizeof(float);
    static_assert(heightOffset+257*512<=halfMeterOffset);
    static_assert(halfMeterOffset+65*65*4<=twoMeterOffset);
    static_assert(twoMeterOffset+17*17*4<=focusOffset);
    static_assert(focusOffset+257*257<=heightOffset+fftFloats);
    vector<float> fields=vector<float>(heightOffset+fftFloats);
    std::unique_ptr<float[]> vertices,filmVertices;
    size_t capacity=0,filmCapacity=0;
    void releaseFilm(){filmVertices.reset();filmCapacity=0;}
    void releaseMesh(){vertices.reset();capacity=0;releaseFilm();}
    struct Scan {unsigned row; float weight;};
    vector<unsigned> samples;
    vector<Scan> lines;
    Sea(){
        memcpy(water+16,defaults.optics,sizeof(defaults.optics));
        stamps.fill(emptyTick);
        using Cloud=void(*)(float*,float*,unsigned,float);
        ((Cloud)cloudCode)(fields.data()+2*tileFloats,grids.data(),0x8e2587b3,defaults.surf[9]);
    }
    double previous=numeric_limits<double>::quiet_NaN();
    float lastClearance=0;
    double simMS=0, surfaceMS=0, shadeMS=0;
    // Cache compact crest strengths at fixed ocean times. These are generated
    // from the spectrum even when running backward before the app was opened.
    static constexpr int64_t emptyTick=numeric_limits<int64_t>::min();
    static constexpr unsigned history=32, sites=256*256;
    int64_t wakeTick=emptyTick;
    array<int64_t,history> stamps{};
    vector<unsigned char> crests=vector<unsigned char>(history*sites);
    vector<float> envelope=vector<float>(sites*2);
    void transform(double time, unsigned bands){
        float *g=grids.data();
        float *stage=fields.data()+heightOffset;
        memset(stage,0,bands*131072*sizeof(float));
        for(unsigned j=0;j<bands;j++)
            ((Phase)phaseCode)(stage+j*131072,scene+526336+8192*j,scene+2048,512,time);
        dispatch_apply(16*bands,DISPATCH_APPLY_AUTO,^(size_t i){
            ((FFT)fftCode)(stage+(i/16)*131072+(i%16)*32,scene,2048);
        });
        dispatch_apply(16*bands,DISPATCH_APPLY_AUTO,^(size_t i){
            size_t band=i/16*131072;
            for(int j=0;j<16;j+=4) {
                size_t row=i%16*16+j;
                ((Transpose)transposeCode)(stage+band+row*512,g+band+row*2);
            }
        });
        dispatch_apply(16*bands,DISPATCH_APPLY_AUTO,^(size_t i){
            ((FFT)fftCode)(g+(i/16)*131072+(i%16)*32,scene,2048);
        });
    }
    float prepareWake(double time){
        float fraction;
        double anchor;
        int64_t tick=((Epoch)epochCode)(&fraction,&anchor,time);
        if(wakeTick==tick)return fraction;
        const unsigned char* frames[history];
        auto g=grids.data();
        for(int age=0;age<int(history);++age){
            int64_t key=tick-age;
            unsigned slot=static_cast<unsigned>(key)%history;
            auto dest=crests.data()+slot*sites;
            frames[age]=dest;
            if(stamps[slot]==key)continue;
            transform(simulationTime(anchor,defaults.transition[1],-age),1);
            dispatch_apply(16,DISPATCH_APPLY_AUTO,^(size_t i){
                for(unsigned y=i*16;y<i*16+16;y++){
                    ((Slopes)slopesCode)(g+((y-1)&255)*512,g+y*512,g+((y+1)&255)*512,
                                          dest+y*256,2,nullptr,255);
                }
            });
            stamps[slot]=key;
        }
        const unsigned char* const* ordered=frames;
        auto output=envelope.data();
        dispatch_apply(32,DISPATCH_APPLY_AUTO,^(size_t i){
            constexpr unsigned chunk=sites/32;
            ((Wake)wakeCode)(ordered,output+2*i*chunk,i*chunk,chunk,255);
        });
        wakeTick=tick;
        return fraction;
    }
    void simulate(double time,float clearance=defaults.palette[54]) {
        auto g=grids.data();
        auto tile=fields.data();
        if(time==previous){
            if(lastClearance!=clearance){
                dispatch_apply(257,DISPATCH_APPLY_AUTO,^(size_t y){
                    ((Light)lightCode)(g,tile+3*tileFloats+y*257,y,clearance,tile+heightOffset+y*512);
                });
                lastClearance=clearance;
            }
            return;
        }
        float fraction=prepareWake(time);
        transform(time,2);
        previous=time;lastClearance=clearance;
        auto foam=envelope.data();
        dispatch_apply(514,DISPATCH_APPLY_AUTO,^(size_t i){
            const unsigned band=i/257,y=i%257;
            auto p=g+band*131072;
            ((Slopes)slopesCode)(p+((y-1)&255)*512,p+(y&255)*512,p+((y+1)&255)*512,
                tile+i*257*4,band,foam+(y&255)*512,fraction);
            if(!band)((Light)lightCode)(p,tile+3*tileFloats+y*257,y,clearance,tile+heightOffset+y*512);
        });
        ((Coarse)coarseCode)(tile,tile+halfMeterOffset,64);
        ((Coarse)coarseCode)(tile+halfMeterOffset,tile+twoMeterOffset,16);
    }
    struct Target { unsigned *pixels; size_t stride; };
    void pose(float eye,const float *palette){
        medium=0;
        if(diveTime>=0){
            camera=Viewpoint{};
            ((DivePath)diveCode)(camera.state,defaults.dive,water,diveTime);
        }
        camera.move(0,0,0,0,0,eye);
        if(diveTime>=0)
            medium=((Waterline)waterlineCode)(camera.state,fields.data(),water,palette);
    }
    template<typename Acquire>
    bool drawTo(int width,int height,double time,float eye,int dx,int dy,bool hdr,float night,Acquire acquire){
        auto t=secondsNow();
        alignas(16) float blend[std::size(defaults.moon)];
        if(night<1)((Palette)paletteCode)(blend,defaults.palette,defaults.moon,defaults.twilight,night);
        else memcpy(blend,defaults.moon,sizeof blend);
        ((Lunation)lunationCode)(blend,scene+2048,time,moonTurns,LunarCycle::period);
        const float *palette=blend;
        simulate(time,palette[54]);
        auto t1=secondsNow();
        pose(eye,palette);
        ((Atmosphere)atmosphereCode)(blend,camera.state[10]);
        camera.project(width,height,dx,time);
        int columns=(width+dx-1)/dx+1;
        samples.resize(height+2);
        lines.resize(height+3*dy+2);
        auto *coord=samples.data();
        auto *rowMap=lines.data();
        using Lod=unsigned(*)(unsigned*,Scan*,const float*,unsigned,unsigned,unsigned);
        bool film=diveTime>=0&&water[56]>0;
        auto rows=((Lod)lodCode)(coord,rowMap,camera.state,height,dy,medium||film);
        size_t count=size_t(columns)*rows*8;
        // The ray pass writes every vertex. Leave space for slight pitch changes.
        if(count<capacity/3 || count>capacity){
            capacity=count+count/8;
            vertices=std::make_unique_for_overwrite<float[]>(capacity);
        }
        if(film&&count>filmCapacity){
            filmCapacity=count+count/8;
            filmVertices=std::make_unique_for_overwrite<float[]>(filmCapacity);
        }else if(diveTime<0&&filmCapacity)releaseFilm();
        float *v=vertices.get(),*tile=fields.data();
        if(medium)dispatch_apply(257,DISPATCH_APPLY_AUTO,^(size_t row){
            size_t y=row&255;
            ((Focus)focusCode)(tile+4*257*y,tile+focusOffset+257*row,tile+3*tileFloats+257*y);
        });
        if(medium!=2)((Draw)drawCode)(tile,camera.state+34,0,0,palette,tile+tileFloats,camera.state);
        dispatch_apply(rows,DISPATCH_APPLY_AUTO,^(size_t row){
            float *line=v+row*columns*8;
            if(medium!=2)((Draw)drawCode)(tile,line,columns,coord[row],palette,tile+tileFloats,camera.state);
            if(medium)((Under)underCode)(tile,line,columns,coord[row],palette,tile+tileFloats,camera.state,water);
        });
        // Each worker owns disjoint columns, including the vertical spray.
        constexpr unsigned stripe=32;
        if(medium!=2)dispatch_apply((columns+stripe-1)/stripe,DISPATCH_APPLY_AUTO,^(size_t i){
            unsigned start=i*stripe;
            ((Spindrift)spindriftCode)(v+start*8,coord,columns,rows,
                                       min(stripe,unsigned(columns)-start),palette[39]);
        });
        if(medium)for(auto& plume:defaults.plume)
            ((Plume)plumeCode)(v,camera.state,water,columns,rows,dy,tile,plume,palette[7]);
        // Use a second grid while a film of water refracts the live view.
        // Reading the first grid only keeps sampling independent of row order.
        float *image=film?filmVertices.get():v;
        if(film)dispatch_apply(rows,DISPATCH_APPLY_AUTO,^(size_t row){
            ((Film)filmCode)(v,image+row*columns*8,columns,rows,row,camera.state,
                             water,tile+tileFloats,float(dy));
        });
        auto t2=secondsNow();
        // Only the last pass writes the output. The simulation and geometry
        // above run while macOS can still be reading an earlier frame.
        Target output=acquire();
        if(!output.pixels)return false;
        dispatch_apply(height,DISPATCH_APPLY_AUTO,^(size_t y){
            const float *p=image+rowMap[y].row*columns*8;
            ((Shade)shadeCode)(p,p+columns*8,output.pixels+y*output.stride,width,dx,palette,rowMap[y].weight,hdr,camera.state[22],&camera.patch);
        });
        simMS=(t1-t)*1000;
        surfaceMS=(t2-t1)*1000;
        shadeMS=(secondsNow()-t2)*1000;
        return true;
    }
    void frame(int width,int height,double time,float eye,int dx,int dy,unsigned *dst,size_t stride,bool hdr=false,float night=0){
        drawTo(width,height,time,eye,dx,dy,hdr,night,[=]{return Target{dst,stride};});
    }
    void render(int size,double time,float eye=defaults.home[0]){
        pixels.resize(size*size);
        frame(size,size,time,eye,4,3,pixels.data(),size);
    }
};
