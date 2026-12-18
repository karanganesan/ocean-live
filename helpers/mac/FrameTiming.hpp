#pragma once
#include <algorithm>
#include <array>

extern "C" const unsigned char budgetCode[] asm("section$start$__TEXT$__budget");
using Budget=int(*)(int,int,int,unsigned*,float,float);

// Display timing only. Keep the measured tail independent of the UI refresh.
template<int Capacity>
struct FrameTimes {
    std::array<float,Capacity> times;
    int count=0;
    void push(float ms){if(count<Capacity)times[count++]=ms;}
    void sort(){std::sort(times.begin(),times.begin()+count);}
    float percentile(int p) const{return count?times[(p*count-1)/100]:0;}
};

struct FramePacing {
    FrameTimes<96> samples;
    double total=0;
    unsigned quiet=0;
    void reset(){samples.count=0;total=0;quiet=0;}
    int record(double ms,int hz,int level,int finest,int coarsest){
        total+=ms;
        samples.push(ms);
        if(samples.count<std::clamp(hz/4,20,96))return level;
        samples.sort();
        const float mean=total/samples.count, tail=samples.percentile(95);
        samples.count=0;
        total=0;
        const float period=1000.f/hz;
        return ((Budget)budgetCode)(level,finest,coarsest,&quiet,mean/period,tail/period);
    }
};
