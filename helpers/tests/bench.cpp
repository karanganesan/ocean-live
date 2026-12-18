#include "Engine.hpp"
#include "Surf.hpp"
#include <cassert>
#include <pthread.h>
#include <cstdio>
#include <memory>
#include <sys/resource.h>
#include <cmath>
static int fieldStats(){
    Sea sea;
    for(unsigned frame=0;frame<481;frame++){
        sea.simulate(frame/60.f);
        if(frame%120)continue;
        size_t n=0,breaking=0,traces=0;
        double xx=0,zz=0,hh=0,total=0,maximum=-1,minh=1,cv=0;
        for(size_t y=0;y<256;y++)for(size_t x=0;x<256;x++){
            const float *v=sea.fields.data()+4*(y*257+x);
            double h=v[0],foam=v[3],slope=4+2*h;
            double curvature=4*h-sea.fields[4*(y*257+((x-1)&255))]-v[4]-
                 sea.fields[4*(((y-1)&255)*257+x)]-v[257*4];
            cv+=curvature*curvature;
            maximum=std::max(h,maximum);minh=std::min(h,minh);
            hh+=h*h;xx+=v[1]*v[1]*slope*slope;zz+=v[2]*v[2]*slope*slope;
            total+=foam;breaking+=foam>.5;traces+=foam>.125;n++;
        }
        printf("%us  Hs %.2fm range %.2f to %.2f  RMS slopes %.3f/%.3f  curvature %.4f  foam %.3f%% white %.2f%% traces %.2f%%\n",
            frame/60,4*sqrt(hh/n),minh,maximum,sqrt(xx/n),sqrt(zz/n),sqrt(cv/n),total/n*100,100.*breaking/n,100.*traces/n);
    }
    return 0;
}
static double cpu(){
    rusage r{};getrusage(RUSAGE_SELF,&r);
    return r.ru_utime.tv_sec+r.ru_stime.tv_sec+(r.ru_utime.tv_usec+r.ru_stime.tv_usec)*1e-6;
}
static void measure(int w,int h,int dx,int dy,int n,float yaw,float pitch,float zoom,float t) {
    Sea sea;
    sea.camera.move(yaw,pitch,0,0,zoom,1.45f);
    bool hdr=n>0; size_t stride=(w+dx-1)/dx*dx*(hdr?2:1);
    vector<unsigned> pixels(stride*h);
    vector<double> times;
    double sim=0,geom=0,shade=0;
    const char* mix=getenv("OCEAN_MOONLIGHT");
    if(const char* phase=getenv("OCEAN_PHASE"))sea.moonTurns=strtof(phase,nullptr);
    if(const char* cursor=getenv("OCEAN_DIVE"))sea.diveTime=strtof(cursor,nullptr);
    float night=mix?std::clamp(float(atof(mix)),0.f,1.f):0;
    int direction=getenv("OCEAN_REVERSE")?-1:1;
    for(int i=0;i<4;i++)sea.frame(w,h,t,1.45f,dx,dy,pixels.data(),stride,hdr,night);
    if(!n){
        for(int i=0;i<h;i++)fwrite(&pixels[i*stride],4,w,stdout);
        return;
    }
    double c0=cpu(),begin=secondsNow();
    for(int i=0;i<n;i++){
        double a=secondsNow();
        sea.frame(w,h,simulationTime(t,i/60.,direction),1.45f,dx,dy,pixels.data(),stride,hdr,night);
        sim+=sea.simMS;geom+=sea.surfaceMS;shade+=sea.shadeMS;
        times.push_back((secondsNow()-a)*1000);
    }
    double total=secondsNow()-begin, cores=(cpu()-c0)/total;
    sort(times.begin(),times.end());
    printf("%dx%d %dx%d %3d frames median %5.2f p95 %5.2f  sim %5.2f mesh %5.2f light %5.2f  mean %5.1f fps CPU %4.1f cores\n",w,h,dx,dy,n,times[n/2],times[int(.95*n)],sim/n,geom/n,shade/n,n/total,cores);
    fflush(stdout);
}
// Replay the same moving camera in both directions across multiple foam-cache
// turnovers. Keep only a fingerprint of each image, including its alpha.
static int stress(){
    constexpr int count=1200;
    constexpr unsigned guard=0xdeadbeef;
    Sea sea;
    Stereo stereo;
    vector<unsigned> pixels;
    vector<uint64_t> hashes(count);
    float peak=0;
    double start=secondsNow();
    for(int pass=0;pass<2;pass++)for(int frame=0;frame<count;frame++){
        int i=pass?count-1-frame:frame;
        int w=317+i/120%3*23,h=191+i/160%3*17;
        int dx=4*(1+i/150%3),dy=1+i/120%6;
        bool hdr=(i/100)%2;
        int span=(w+dx-1)/dx*dx*(1+hdr),stride=span+8;
        pixels.assign((h+2)*stride,guard);
        const float a=i*(2*M_PI/count);
        float eye=1.45f+1.6f*(1-cosf(a))*.5f;
        sea.camera=Viewpoint{};
        sea.camera.move(900*i/float(count),55+105*sinf(a),170*sinf(2*a),130*cosf(a),
                        -.78f+7.78f*(1-cosf(2*a))*.5f,eye);
        sea.moonTurns=i/float(count);
        sea.frame(w,h,(i-600)/120.,eye,dx,dy,pixels.data()+stride,stride,hdr,(1-cosf(a))*.5f);
        uint64_t hash=14695981039346656037ull;
        for(int y=-1;y<=h;y++){
            const unsigned *row=pixels.data()+(y+1)*stride;
            for(int x=(y<0||y==h)?0:span;x<stride;x++)assert(row[x]==guard);
            if(y<0||y==h)continue;
            for(int x=0;x<w*(1+hdr);x++){
                if(hdr)assert(!(row[x]&0x80008000u)&&(row[x]&65535)<=0x4400&&(row[x]>>16)<=0x4400);
                else assert(row[x]>>24==255);
                hash=(hash^row[x])*1099511628211ull;
            }
        }
        if(pass)assert(hashes[i]==hash);
        else hashes[i]=hash;
        stereo.reversed=pass;
        stereo.enabled=(i%151)>5;
        stereo.position(sea.camera.state,sea.fields.data());
        float left[400],right[400];
        unsigned split=(i*37)%401;
        stereo.write(left,right,split);
        stereo.write(left+split,right+split,400-split);
        for(int j=0;j<400;j++){
            assert(isfinite(left[j])&&isfinite(right[j]));
            peak=max(peak,max(abs(left[j]),abs(right[j])));
        }
    }
    assert(peak>.01f&&peak<1);
    printf("%d moving frames, %d matching reverse hashes, hdr and sdr guards, %d stereo frames, peak %.3f in %.2f seconds\n",
           2*count,count,800*count,peak,secondsNow()-start);
    return 0;
}
int benchmark(int argc,char **argv){
    if(argc==1&&!strcmp(argv[0],"--stress"))return stress();
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);
    if(argc==1&&!strcmp(argv[0],"--field"))return fieldStats();
    if(argc==1){
        for(auto [w,h]:{pair{960,960},{1920,1080},{2560,1440},{3456,2234}}){
            measure(w,h,4,2,32,0,0,0,1);
            measure(w,h,8,4,32,0,0,0,1);
        }
        return 0;
    }
    if(argc!=10)return 2;
    int w=atoi(argv[1]),h=atoi(argv[2]),dx=atoi(argv[3]),dy=atoi(argv[4]),n=atoi(argv[5]);
    if(w<8||h<8||w>8192||h>8192||dx%4||dx<4||dx>32||dy<1||dy>32||n<0)return 2;
    measure(w,h,dx,dy,n,atof(argv[6]),atof(argv[7]),atof(argv[8]),atof(argv[9]));
    return 0;
}
