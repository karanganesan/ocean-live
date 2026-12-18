// macOS presentation only. Pixel synthesis is in draw.hex and shade.hex.
#import <IOSurface/IOSurface.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreVideo/CoreVideo.h>
#include <memory>
#include <array>
struct Surface {
    IOSurfaceRef ref=nullptr;
    int width, height;
    bool hdr;
    Surface(int w,int h,bool extended):width(w),height(h),hdr(extended){
        size_t bytes=hdr?8:4;
        // The final SIMD span can reach past the visible edge, always within row padding.
        size_t row=IOSurfaceAlignProperty(kIOSurfaceBytesPerRow,(w+15)*bytes);
        NSDictionary *properties=@{
            (__bridge NSString *)kIOSurfaceWidth:@(w),
            (__bridge NSString *)kIOSurfaceHeight:@(h),
            (__bridge NSString *)kIOSurfaceBytesPerElement:@(bytes),
            (__bridge NSString *)kIOSurfaceBytesPerRow:@(row),
            (__bridge NSString *)kIOSurfaceAllocSize:@(row*h),
            (__bridge NSString *)kIOSurfacePixelFormat:@(hdr?kCVPixelFormatType_64RGBAHalf:kCVPixelFormatType_32BGRA)
        };
        ref=IOSurfaceCreate((__bridge CFDictionaryRef)properties);
        if(!ref)return;
        CGColorSpaceRef cs=CGColorSpaceCreateWithName(hdr?kCGColorSpaceExtendedLinearSRGB:kCGColorSpaceSRGB);
        CFPropertyListRef profile=CGColorSpaceCopyPropertyList(cs);
        IOSurfaceSetValue(ref,kIOSurfaceColorSpace,profile);
        CFRelease(profile);
        CGColorSpaceRelease(cs);
        if(hdr) IOSurfaceSetValue(ref,kIOSurfaceContentHeadroom,(__bridge CFNumberRef)@4.0);
    }
    Surface(const Surface&)=delete;
    ~Surface(){if(ref) CFRelease(ref);}
};
struct SurfacePool {
    std::array<std::shared_ptr<Surface>,3> slots{};
    IOSurfaceRef current=nullptr;
    // Recheck a snapshot on the render queue, without touching the main pool.
    std::shared_ptr<Surface> released(int w,int h,bool hdr) const{
        for(auto &s:slots)
            if(s && s->width==w && s->height==h && s->hdr==hdr &&
               s->ref!=current && !IOSurfaceIsInUse(s->ref))return s;
        return {};
    }
    std::shared_ptr<Surface> acquire(int w,int h,bool hdr){
        for(auto &s:slots){
            if(s&&(s->width!=w||s->height!=h||s->hdr!=hdr))s.reset();
            if(!s){
                s=std::make_shared<Surface>(w,h,hdr);
                if(!s->ref){s.reset();return {};}
            }
            if(s->ref!=current&&!IOSurfaceIsInUse(s->ref)) return s;
        }
        return {};
    }
    void trim(){
        for(auto &s:slots)if(s&&s->ref!=current)s.reset();
    }
};
