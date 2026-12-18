#pragma once
#include "projection.hpp"

static void checkAtmosphere(){
    constexpr double rayleigh[]={.265625,.109375,.046875};
    for(int i=0;i<=120;i++)for(float h:{10.f,512.f,4096.f}){
        alignas(16) float buf[92];
        fill_n(buf,92,-1200);
        auto p=buf+4;
        ((Palette)paletteCode)(p,defaults.palette,defaults.moon,defaults.twilight,i/120.f);
        vector<double> reference(p,p+84);
        ((Atmosphere)atmosphereCode)(p,h);
        for(int c=0;c<3;c++){
            double optical=rayleigh[c]/(1+h/64000.)+(.15625*.15625*.40625)/(1+h/9600.);
            double scatter=(1-p[7])*(1-pow(1+optical/(16*p[41]),-16));
            reference[12+c]*=1-.5*scatter;
            reference[16+c]*=1-.5*scatter;
            reference[20+c]-=scatter/32;
            reference[28+c]*=1-.125*scatter;
            reference[64+c]*=1-.375*scatter;
        }
        for(int k=0;k<4;k++)assert(buf[k]==-1200&&p[84+k]==-1200);
        for(int k=0;k<84;k++)assert(abs(p[k]-reference[k])<.000004);
    }
    fprintf(stderr,"363 atmospheric columns, twilight endpoints and palette guards passed\n");
}

static void checkLunation(){
    const double duration=defaults.transition[0];
    for(int hz:{30,60,120}){
        LunarCycle cycle;
        for(int step=0;step<16;step++){
            cycle.next(0,false);
            assert(cycle.active());
            for(int frame=0;frame<=ceil(duration*hz);frame++){
                double time=double(frame)/hz,t=min(1.,time/duration);
                cycle.advance(time);
                assert(abs(cycle.turns-(step%8+t*t*(3-2*t))/8)<.000001);
            }
            assert(!cycle.active());
        }
        cycle.next(0,false);
        cycle.advance(duration*.5);
        float mid=cycle.turns;
        cycle.next(1,false);
        cycle.advance(1);
        assert(cycle.turns==mid&&cycle.active());
        cycle.next(2,true);
        assert(!cycle.active()&&cycle.turns==.375f);
    }
    for(float night:{0.f,.3f,.5f,.95f,1.f})for(int i=-8;i<=8;i++)
    for(double time:{-1.e9,-LunarCycle::period*.25,-.25,0.,.25,LunarCycle::period*.25,1.e9}){
        alignas(16) float p[84];
        ((Palette)paletteCode)(p,defaults.palette,defaults.moon,defaults.twilight,night);
        vector<double> ref(p,p+84);
        ((Lunation)lunationCode)(p,scene+2048,time,i/8.f,LunarCycle::period);
        double angle=2*M_PI*(time/LunarCycle::period+i/8.);
        ref[74]=cos(angle);
        ref[75]=-sin(angle);
        double weight=sqrt(1-.5*night*(1-ref[74]));
        for(int k:{12,13,14,16,17,18,44,46})ref[k]*=weight;
        for(int k=0;k<84;k++)assert(abs(p[k]-ref[k])<.000002);
    }
    // Measure the illuminated fraction directly on the mapped hemisphere.
    CameraRig rig;
    rig.centerLight(0,true,1);
    rig.view.move(0,0,0,0,7,rig.eye);
    Sea sea;
    sea.camera=rig.view;
    constexpr int w=128,h=2168;
    vector<unsigned> frame(2*w*h),full;
    double worst=0;
    for(int step=0;step<=8;step++){
        sea.moonTurns=step/8.f;
        sea.frame(w,h,1.55,rig.eye,8,4,frame.data(),2*w,true,1);
        if(!step)full=frame;
        if(step==8)assert(frame==full);
        int samples=0,lit=0,side=0;
        for(int y=h/2-46;y<h/2+46;y++)for(int x=0;x<w;x++){
            double r=hypot(x-(w-1)*.5,y-(h-1)*.5);
            float blue=blueAt(&frame[2*(y*w+x)]);
            if(step==4&&r<46)assert(blue<.1);
            if(r>43)continue;
            // Remove the local albedo so a dark lunar mare still counts as
            // lit. Keep the threshold above the 1/64 earthshine floor.
            if(blue>.0625*blueAt(&full[2*(y*w+x)])){lit++;side+=x<w/2?-1:1;}
            samples++;
        }
        double error=abs(double(lit)/samples-.5*(1+cos(M_PI*step/4)));
        worst=max(error,worst);
        if(step==2||step==6)assert(side*(step==2?-1:1)>.4*samples);
    }
    assert(worst<.04);
    fprintf(stderr,"Moon phases passed signed time, interrupted turns and HDR wrap. Largest illuminated fraction error %.3f\n",worst);
}
