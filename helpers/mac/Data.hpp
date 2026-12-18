#pragma once
#include <cstring>
#include <memory>
// Read-only input layout. See src/parameters.json and helpers/tools/data.py.
struct Defaults {
    float camera[20], gesture[14], surf[18], palette[60];
    float emitters[32], listen[13], space[9], volume[2];
    float dispersion[4], spectra[4];
    double rotations[4];
    float spray[18];
    float home[2];
    float moon[84];
    float transition[2];
    float twilight[60];
    float capillary[32];
    float dive[12][8];
    float optics[40];
    float wetmix[64];
    float plume[7][20];
    float ear[2];
};
static_assert(sizeof(Defaults)==2896);
extern "C" {
    extern const Defaults defaults asm("section$start$__TEXT$__params");
    extern const unsigned char modes[] asm("section$start$__TEXT$__modes");
    extern const unsigned char circleCode[] asm("section$start$__TEXT$__circle");
    extern const unsigned char lunarCode[] asm("section$start$__TEXT$__lunar");
    extern const unsigned char lroc[] asm("section$start$__TEXT$__lroc");
    extern const unsigned char spectrumCode[] asm("section$start$__TEXT$__spectrum");
}
alignas(64) inline unsigned char scene[542720];
alignas(64) inline float lunar[128*128+64*64+32*32+16*16+8*8+4*4];
struct InitializeTables {
    InitializeTables(){
        using Circle=void(*)(unsigned char*,unsigned,double,double);
        using Spectrum=void(*)(unsigned char*,const unsigned char*,unsigned,const float*,float,float);
        ((Circle)circleCode)(scene,256,defaults.rotations[0],defaults.rotations[1]);
        ((Circle)circleCode)(scene+2048,65536,defaults.rotations[2],defaults.rotations[3]);
        using Lunar=void(*)(float*,const unsigned char*,const unsigned char*,float*);
        auto sums=std::make_unique<float[]>(128*128*2);
        ((Lunar)lunarCode)(lunar,lroc,scene+2048,sums.get());
        for(int j=0;j<2;j++){
            ((Spectrum)spectrumCode)(scene+526336+8192*j,modes+8192*j,512,defaults.dispersion,
                                     defaults.spectra[j*2],defaults.spectra[j*2+1]);
        }
    }
};
inline InitializeTables tables;
