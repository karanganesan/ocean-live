#pragma once
#include "FrameTiming.hpp"

static void checkPacing(){
    for(int hz:{30,60,120,144,240}){
        FramePacing pacing{};
        int level=4;
        int n=std::max(20,hz/4);
        auto window=[&](float ratio,int late=0){
            for(int i=0;i<n;i++){
                int next=pacing.record((i<late?1.1:ratio)*1000./hz,hz,level,2,6);
                if(i+1<n)assert(next==level);
                level=next;
            }
            return level;
        };
        assert(window(.7,n/20)==4);
        assert(window(.7,n/20+1)==5);
        assert(window(.94)==6 && window(1.1)==6);
        for(int i=0;i<9;i++)assert(window(.5)==6);
        assert(window(.7)==6 && pacing.quiet==0);
        for(int i=0;i<9;i++)assert(window(.5)==6);
        assert(window(.5)==5);
        for(int i=0;i<50;i++)window(.5);
        assert(level==2);
        pacing.reset();
        assert(!pacing.quiet && !pacing.samples.count && !pacing.total);
    }
    FrameTimes<128> report{};
    for(int i=100;i>0;i--)report.push(i);
    report.sort();
    assert(report.percentile(50)==50 && report.percentile(95)==95 && report.percentile(99)==99);
    fprintf(stderr,"Frame budget response, isolated spikes, slow recovery and limits passed at 30/60/120/144/240 Hz\n");
}
