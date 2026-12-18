#import <Cocoa/Cocoa.h>
#import <AVFoundation/AVFoundation.h>
#include "Engine.hpp"
#include "Output.hpp"
#include "Surf.hpp"
#include "FrameTiming.hpp"
#include "Menus.hpp"
#include "DebugInfo.hpp"
#include <atomic>
#include <memory>
#include <sys/resource.h>

static double cpuSeconds(){
    rusage r{};
    getrusage(RUSAGE_SELF,&r);
    return r.ru_utime.tv_sec+r.ru_stime.tv_sec+1e-6*(r.ru_utime.tv_usec+r.ru_stime.tv_usec);
}

struct Sampling { int x,y; };
static constexpr Sampling quality[]={{4,1},{4,2},{4,3},{4,4},{8,3},{8,4},{8,5},{8,6},{12,6},{12,8}};
static constexpr int lastQuality=int(std::size(quality))-1;
@interface Water : NSView<NSWindowDelegate,OceanActions> {
    Sea sea;
    CameraRig rig;
    DiveTimeline dive;
    Lighting lighting;
    LunarCycle moon;
    FramePacing pacing;
    FrameTimes<512> submission;
    NSStatusItem *controlsItem;
    NSRect restoreFrame;
    SurfacePool pool;
    dispatch_queue_t worker;
    CADisplayLink *clock;
    CALayer *picture;
    OceanDebugInfo *meter;
    AVAudioEngine *audio;
    id audioObserver;
    unsigned audioRetries, audioGeneration, surfaceGeneration;
    std::shared_ptr<Stereo> sound;
    BOOL discardMomentum, reverseTime, refreshReadout;
    BOOL paused, muted, busy, deferred, fullRange, visible, needsFrame, meterVisible;
    int frames, ticks, level, manual, maxFPS, target, mode, late;
    int oldW,oldH,finest,lanes;
    double report, elapsed, last, totalMS, lastEvent, eventDelay;
    double eventTotal, lastCPU, lastInput;
    int eventCount;
    int noSurface, overrun, missed, waits;
    double maxMS, displayedFPS, displayedCores;
    BOOL profile;
}
-(void)begin;
-(void)installMenus:(NSApplication*)app;
@end
@implementation Water
-(BOOL)acceptsFirstResponder{return YES;}
-(BOOL)isOpaque{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
-(void)startAudio {
    auto state=sound;
    audio=[AVAudioEngine new];
    __weak Water *weakView=self;
    audioObserver=[NSNotificationCenter.defaultCenter
        addObserverForName:AVAudioEngineConfigurationChangeNotification object:audio queue:nil
        usingBlock:^(NSNotification *note){
            // avfaudio posts on an internal queue. resume on the main thread,
            // leaving the mixer's hardware format under avaudioengine control.
            dispatch_async(dispatch_get_main_queue(),^{
                Water *view=weakView;
                if(!view || view->audio!=note.object)return;
                view->audioRetries=0;
                [view refreshAudio];
            });
        }];
    AVAudioFormat *format=[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:2];
    AVAudioSourceNode *source=[[AVAudioSourceNode alloc] initWithFormat:format renderBlock:^OSStatus(BOOL *silent,const AudioTimeStamp *,AVAudioFrameCount n,AudioBufferList *out){
        if(out->mNumberBuffers!=2)return kAudio_ParamError;
        state->write((float*)out->mBuffers[0].mData,(float*)out->mBuffers[1].mData,n);
        *silent=NO;
        return noErr;
    }];
    [audio attachNode:source];
    NSError *error=nil;
    if(![audio connect:source to:audio.mainMixerNode format:format error:&error]){
        NSLog(@"audio routing failed %@",error);
        [self stopAudio];
    }
}
-(void)stopAudio {
    if(audioObserver)[NSNotificationCenter.defaultCenter removeObserver:audioObserver];
    audioObserver=nil;
    [audio stop];
    audio=nil;
}
-(void)runDive:(BOOL)restart {
    if(!restart&&!dive.active)return;
    if(restart)dive.restart(elapsed);
    else dive.finish();
    rig=CameraRig{};
    discardMomentum=YES;
    paused=reverseTime=NO;
    sound->reversed.store(false,std::memory_order_relaxed);
    [self refreshClock];
    [self refreshAudio];
    lastEvent=secondsNow();
    [self changed];
}
-(void)scrubDive:(double)delta span:(double)span {
    if(!delta||!dive.active)return;
    dive.seek(elapsed,delta,span);
    if(!paused){
        paused=YES;
        [self refreshClock];
        [self refreshAudio];
    }
    lastEvent=secondsNow();
    refreshReadout=YES;
    [self changed];
}
-(void)resetView {
    if(dive.active){[self runDive:NO];return;}
    lastEvent=secondsNow();
    rig.reset(lastEvent,NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion);
    discardMomentum=YES;
    [self changed];
}
-(void)mouseDown:(NSEvent*)event {
    if(meterVisible && [meter inspectPoint:[meter convertPoint:event.locationInWindow fromView:nil]])return;
    if(event.clickCount==2)[self resetView];
}
-(void)mouseMoved:(NSEvent*)event {
    if(meterVisible)[meter inspectPoint:[meter convertPoint:event.locationInWindow fromView:nil]];
}
-(void)gesture:(unsigned)action x:(CGFloat)x y:(CGFloat)y {
    if(dive.active||(x==0 && y==0))return;
    rig.gesture(action,x,y,MAX(1,self.bounds.size.height));
    lastEvent=secondsNow();
    [self changed];
}
-(BOOL)panModifier:(NSEvent*)event {
    return (event.modifierFlags&(NSEventModifierFlagShift|NSEventModifierFlagControl|NSEventModifierFlagCommand))!=0;
}
-(void)mouseDragged:(NSEvent*)e {
    if(meterVisible)[meter showExplanation:-1];
    if(dive.active){[self scrubDive:e.deltaX span:self.bounds.size.width];return;}
    [self gesture:([self panModifier:e]?2:0) x:e.deltaX y:e.deltaY];
}
-(void)rightMouseDragged:(NSEvent*)e {
    [self gesture:2 x:e.deltaX y:e.deltaY];
}
-(void)otherMouseDragged:(NSEvent*)e {
    [self gesture:5 x:e.deltaY y:0];
}
-(void)scrollWheel:(NSEvent*)e {
    if(dive.active){
        if(e.momentumPhase==NSEventPhaseNone){
            double x=e.scrollingDeltaX,y=e.scrollingDeltaY;
            [self scrubDive:fabs(x)>fabs(y)?x:y span:e.hasPreciseScrollingDeltas?self.bounds.size.width:32];
        }
        return;
    }
    // Ignore the tail of a fling that began before Reset Camera.
    if(discardMomentum && e.momentumPhase!=NSEventPhaseNone)return;
    if(e.phase==NSEventPhaseBegan || e.phase==NSEventPhaseChanged || !e.hasPreciseScrollingDeltas)
        discardMomentum=NO;
    BOOL pan=[self panModifier:e];
    if(!e.hasPreciseScrollingDeltas&&!pan)[self gesture:4 x:e.scrollingDeltaY y:0];
    else [self gesture:pan?2:0 x:e.scrollingDeltaX y:e.scrollingDeltaY];
}
-(void)magnifyWithEvent:(NSEvent*)e {
    [self gesture:3 x:e.magnification y:0];
}
-(void)rotateWithEvent:(NSEvent*)e {
    [self gesture:1 x:e.rotation y:0];
}
-(void)smartMagnifyWithEvent:(NSEvent*)e { [self resetView]; }
-(void)refreshClock {
    NSScreen *screen=self.window.screen ?: NSScreen.mainScreen;
    maxFPS=(int)MAX(1,screen.maximumFramesPerSecond);
    target=mode==2?MIN(30,maxFPS):mode==1?MIN(60,maxFPS):maxFPS;
    clock.preferredFrameRateRange=CAFrameRateRangeMake(MIN(30,target),target,target);
    last=report=secondsNow();lastCPU=cpuSeconds();frames=ticks=0;totalMS=0;
    pacing.reset();submission.count=late=0;oldW=0;refreshReadout=YES;
    ++surfaceGeneration;
    eventTotal=eventCount=0;
    noSurface=overrun=missed=waits=0;maxMS=0;
    displayedFPS=displayedCores=0;
}
-(void)refreshAudio {
    if(!sound)return;
    unsigned generation=++audioGeneration;
    BOOL play=visible&&!paused&&!muted;
    if(!play){
        sound->enabled.store(false,std::memory_order_relaxed);
        if(audio.running)dispatch_after(dispatch_time(DISPATCH_TIME_NOW,100*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
            if(generation==self->audioGeneration)[self->audio pause];
        });
        return;
    }
    if(!audio)[self startAudio];
    NSError *error=nil;
    if(audio.running||[audio startAndReturnError:&error]){
        sound->enabled.store(true,std::memory_order_relaxed);
        audioRetries=0;
        return;
    }
    sound->enabled.store(false,std::memory_order_relaxed);
    if(!audioRetries)NSLog(@"ocean audio unavailable %@",error);
    int delay=500 << min(audioRetries++,4u);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,delay*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if(generation==self->audioGeneration)[self refreshAudio];
    });
}
-(void)windowDidChangeScreen:(NSNotification*)notification { [self refreshClock]; [self changed]; }
-(void)windowDidChangeOcclusionState:(NSNotification*)notification {
    [self syncVisibility];
}
-(void)syncVisibility {
    visible=(self.window.occlusionState&NSWindowOcclusionStateVisible)!=0;
    clock.paused=!visible;
    if(!visible){pool.trim();if(!busy)sea.releaseMesh();deferred=NO;}
    last=report=secondsNow();lastCPU=cpuSeconds();totalMS=0;ticks=frames=0;
    pacing.reset();submission.count=late=0;
    noSurface=overrun=missed=waits=0;maxMS=eventTotal=eventCount=0;
    ++surfaceGeneration;
    [self refreshAudio];
    if(visible)[self changed];
}
-(void)windowWillClose:(NSNotification*)note{
    visible=NO;[clock invalidate];clock=nil;++audioGeneration;[self stopAudio];
    [NSStatusBar.systemStatusBar removeStatusItem:controlsItem];
    controlsItem=nil;
}
-(void)changed {
    needsFrame=YES;
    if(visible)clock.paused=NO;
}
-(void)selectMode:(NSInteger)m {
    mode=(int)m;manual=-1;
    [self refreshClock];[self changed];
}
-(void)installMenus:(NSApplication*)app {
    controlsItem=OceanMenus(self).install(app);
}
-(void)showOcean {
    if(NSApp.hidden)[NSApp unhide:nil];
    [NSApp activate];
    if(self.window.miniaturized)[self.window deminiaturize:nil];
    [self.window makeKeyAndOrderFront:nil];
}
-(void)showControls {
    [self showOcean];
    if(self.window.attachedSheet)return;
    NSAlert *help=[NSAlert new];
    help.messageText=@"ocean controls";
    help.informativeText=
        @"press d to dive again. during a dive, drag sideways, scroll or use ← and → to scrub. use space to continue or esc to skip.\n\n"
        @"drag or scroll with two fingers to orbit. twist to turn. hold shift while dragging or scrolling to pan, or drag with the right mouse button.\n\n"
        @"pinch or use the mouse wheel to zoom. press l to center the sun or moon. use = and − to change camera height. double-click or press r to return to the starting view.\n\n"
        @"press v to reverse time, space to pause or resume and m to toggle sound. outside the dive you can move the camera while paused.\n\n"
        @"press n for morning or moonlight and p for the next moon phase. press i for debug info. hover over a reading to see what it means.";
    [help addButtonWithTitle:@"done"];
    [help beginSheetModalForWindow:self.window completionHandler:nil];
}
-(void)arrangeWindow:(NSInteger)code {
    NSWindow *w=self.window;
    if(w.styleMask&NSWindowStyleMaskFullScreen)return;
    NSRect area=(w.screen?:NSScreen.mainScreen).visibleFrame;
    if(code==CenterOcean){[w center];return;}
    if(code==RestoreSize){
        if(NSIsEmptyRect(restoreFrame))return;
        area=[w constrainFrameRect:restoreFrame toScreen:w.screen];
        restoreFrame=NSZeroRect;
    }else{
        if(NSIsEmptyRect(restoreFrame))restoreFrame=w.frame;
        if(code==LeftHalf||code==RightHalf||code>=TopLeft){
            CGFloat width=MAX(w.minSize.width,floor(area.size.width*.5));
            if(code==RightHalf||code==TopRight||code==BottomRight)area.origin.x=NSMaxX(area)-width;
            area.size.width=width;
        }
        if(code>=TopHalf){
            CGFloat height=MAX(w.minSize.height,floor(area.size.height*.5));
            if(code==TopHalf||code==TopLeft||code==TopRight)area.origin.y=NSMaxY(area)-height;
            area.size.height=height;
        }
    }
    [w setFrame:area display:YES animate:!NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion];
}
-(BOOL)validateMenuItem:(NSMenuItem*)item {
    const int sampling=manual>=0?manual:level;
    switch(item.tag){
        case SkipDive:return dive.active;
        case PlayPause:item.title=dive.active?(paused?@"resume dive":@"pause dive"):(paused?@"resume waves":@"pause waves");break;
        case PanLeft:item.title=dive.active?@"scrub back":@"pan left";break;
        case PanRight:item.title=dive.active?@"scrub forward":@"pan right";break;
        case PanForward:case PanBack:case CenterLight:case ZoomIn:case ZoomOut:
        case OrbitLeft:case OrbitRight:case TiltUp:case TiltDown:return !dive.active;
        case ReverseTime:item.state=reverseTime?NSControlStateValueOn:NSControlStateValueOff;break;
        case Morning:case Moonlight:
            item.state=(item.tag==Moonlight)==lighting.night()?NSControlStateValueOn:NSControlStateValueOff;
            break;
        case ShowOcean:item.state=self.window.keyWindow?NSControlStateValueOn:NSControlStateValueOff;break;
        case RestoreSize:if(NSIsEmptyRect(restoreFrame))return NO;[[fallthrough]];
        case ZoomOcean:case FillOcean:case CenterOcean:case MinimizeOcean:
        case LeftHalf:case RightHalf:case TopHalf:case BottomHalf:
        case TopLeft:case TopRight:case BottomLeft:case BottomRight:
            return !(self.window.styleMask&NSWindowStyleMaskFullScreen);
        case Sound:item.title=muted?@"unmute surf":@"mute surf";break;
        case FullScreen:item.title=(self.window.styleMask&NSWindowStyleMaskFullScreen)?@"exit full screen":@"enter full screen";break;
        case Statistics:item.title=meterVisible?@"hide debug info":@"show debug info";break;
        case HighRange:{
            BOOL capable=self.window.screen.maximumPotentialExtendedDynamicRangeColorComponentValue>1;
            item.state=fullRange&&capable?NSControlStateValueOn:NSControlStateValueOff;
            return capable;
        }
        case Automatic:case Fine:case Economy:
            item.state=manual<0&&mode==item.tag-Automatic?NSControlStateValueOn:NSControlStateValueOff;
            break;
        case Coarser:return sampling<lastQuality;
        case Finer:return sampling>0;
        case RaiseCamera:return !dive.active&&rig.eye<4;
        case LowerCamera:return !dive.active&&rig.eye>.875f;
        case AboutOcean:case ControlsHelp:return self.window.attachedSheet==nil;
    }
    return YES;
}
-(void)performControl:(NSMenuItem*)item {
    if((!NSApp.active||!visible) && item.tag!=Sound && item.tag!=PlayPause &&
       item.tag!=ControlsHelp && item.tag!=ShowOcean && item.tag!=QuitOcean && item.tag!=HideOcean)[self showOcean];
    [self command:item.tag];
}
-(void)command:(NSInteger)code {
    // Holding a toggle key should make one selection. Navigation still repeats.
    NSEvent *event=NSApp.currentEvent;
    if(event.type==NSEventTypeKeyDown && event.isARepeat){
        switch(code){
            case ReplayDive:case SkipDive:case SwitchLight:case NextPhase:case PlayPause:case ReverseTime:case FullScreen:
            case Sound:case HighRange:case Statistics:case ResetCamera:case CenterLight:return;
        }
    }
    refreshReadout=YES;
    if(dive.active){
        if(code==PanLeft||code==PanRight){
            [self scrubDive:code==PanLeft?-1:1 span:32];
            return;
        }
        if(code==CenterLight||code==RaiseCamera||code==LowerCamera)return;
    }
    switch(code){
        case ReplayDive:[self runDive:YES];return;
        case SkipDive:[self runDive:NO];return;
        case ShowOcean:[self showOcean];return;
        case AboutOcean:{
            NSAlert *about=[NSAlert new];
            about.messageText=@"ocean live";
            about.informativeText=@"live waves and spatial surf\nhandwritten arm64 machine code\nrendered on the cpu";
            [about addButtonWithTitle:@"done"];
            [about beginSheetModalForWindow:self.window completionHandler:nil];
            return;
        }
        case HideOcean:[NSApp hide:nil];return;
        case QuitOcean:[NSApp terminate:nil];return;
        case MinimizeOcean:[self.window performMiniaturize:nil];return;
        case ZoomOcean:[self.window performZoom:nil];return;
        case CloseOcean:[self.window performClose:nil];return;
        case RestoreSize:case FillOcean:case CenterOcean:
        case LeftHalf:case RightHalf:case TopHalf:case BottomHalf:
        case TopLeft:case TopRight:case BottomLeft:case BottomRight:
            [self arrangeWindow:code];return;
        case Morning:case Moonlight:case SwitchLight:
            lighting.select(code==SwitchLight?!lighting.night():code==Moonlight,secondsNow(),
                            NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion);
            break;
        case NextPhase:{
            double now=secondsNow();
            bool reduced=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
            lighting.select(true,now,reduced);
            moon.next(now,reduced);
            break;
        }
        case ControlsHelp:[self showControls];return;
        case ResetCamera:[self resetView];return;
        case CenterLight:
            lastEvent=secondsNow();
            rig.centerLight(lastEvent,NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion,lighting.mix);
            discardMomentum=YES;
            break;
        case Sound:muted=!muted;[self refreshAudio];break;
        case ReverseTime:
            reverseTime=!reverseTime;
            sound->reversed.store(reverseTime,std::memory_order_relaxed);
            last=secondsNow();
            break;
        case PlayPause:paused=!paused;
            [self refreshClock];[self refreshAudio];break;
        case PanForward:[self gesture:2 x:0 y:7];return;
        case PanBack:[self gesture:2 x:0 y:-7];return;
        case PanLeft:[self gesture:2 x:7 y:0];return;
        case PanRight:[self gesture:2 x:-7 y:0];return;
        case OrbitLeft:[self gesture:1 x:12 y:0];return;
        case OrbitRight:[self gesture:1 x:-12 y:0];return;
        case TiltUp:[self gesture:8 x:-6 y:0];return;
        case TiltDown:[self gesture:8 x:6 y:0];return;
        case ZoomIn:[self gesture:4 x:3 y:0];return;
        case ZoomOut:[self gesture:4 x:-3 y:0];return;
        case RaiseCamera:rig.adjustEye(.15f);break;
        case LowerCamera:rig.adjustEye(-.15f);break;
        case Coarser:manual=min(lastQuality,(manual>=0?manual:level)+1);break;
        case Finer:manual=max(0,(manual>=0?manual:level)-1);break;
        case Automatic:case Fine:case Economy:[self selectMode:code-Automatic];return;
        case HighRange:fullRange=!fullRange;++surfaceGeneration;pacing.reset();break;
        case Statistics:
            meterVisible=!meterVisible;
            meter.hidden=!meterVisible;
            self.window.acceptsMouseMovedEvents=meterVisible;
            break;
        case FullScreen:[self.window toggleFullScreen:nil];return;
        default:return;
    }
    [self changed];
}
-(void)keyDown:(NSEvent*)event {
    NSInteger key=event.keyCode;
    if(event.modifierFlags&NSEventModifierFlagOption){
        switch(key){
            case PanLeft:key=OrbitLeft;break;
            case PanRight:key=OrbitRight;break;
            case PanForward:key=TiltUp;break;
            case PanBack:key=TiltDown;break;
        }
    }
    if(event.modifierFlags&NSEventModifierFlagCommand){
        if(key==RaiseCamera)key=ZoomIn;
        else if(key==LowerCamera)key=ZoomOut;
        else { [super keyDown:event];return; }
    }
    [self command:key];
}
-(void)layout {
    [super layout];
    BOOL resized=!NSEqualRects(picture.frame,self.bounds);
    [CATransaction begin];[CATransaction setDisableActions:YES];
    picture.frame=self.bounds;
    meter.frame=NSMakeRect(0,0,self.bounds.size.width,214);
    [CATransaction commit];
    if(resized){++surfaceGeneration;[self changed];}
}
-(void)begin {
    manual=-1;fullRange=YES;
    lanes=(int)NSProcessInfo.processInfo.processorCount;
    self.wantsLayer=YES;
    self.layer.backgroundColor=NSColor.blackColor.CGColor;
    picture=[CALayer layer];picture.opaque=YES;
    picture.contentsGravity=kCAGravityResize;
    picture.toneMapMode=CAToneMapModeIfSupported;
    [self.layer addSublayer:picture];
    meter=[[OceanDebugInfo alloc] initWithFrame:NSZeroRect];
    [self addSubview:meter];self.needsLayout=YES;
    worker=dispatch_queue_create("local.ocean.render",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INTERACTIVE,0));
    NSArray *args=NSProcessInfo.processInfo.arguments;
    paused=[args containsObject:@"--paused"];
    profile=[args containsObject:@"--profile"]||[args containsObject:@"--measure"];
    if([args containsObject:@"--profile"])muted=YES;
    if([args containsObject:@"--eco"])mode=2;
    if([args containsObject:@"--quality"])mode=1;
    if([args containsObject:@"--sdr"])fullRange=NO;
    sound=std::make_shared<Stereo>();
    reverseTime=[args containsObject:@"--reverse"];
    if(!paused&&!reverseTime&&![args containsObject:@"--no-dive"]&&
       !NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion)dive.restart(elapsed);
    lighting.select([args containsObject:@"--moonlight"],secondsNow(),true);
    sound->reversed.store(reverseTime,std::memory_order_relaxed);
    clock=[self displayLinkWithTarget:self selector:@selector(tick:)];
    [self refreshClock];[clock addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    [self syncVisibility];
}
-(void)tick:(CADisplayLink*)link {
    ++ticks;
    if(!visible)return;
    if(paused&&!rig.active()&&!lighting.active()&&!moon.active()&&!needsFrame){clock.paused=YES;return;}
    if(busy){++overrun;if(deferred)++missed;deferred=YES;return;}
    [self request];
}
-(void)request {
    if(!visible||!picture)return;
    NSRect bounds=[self convertRectToBacking:self.bounds];
    int w=(int)round(bounds.size.width),h=(int)round(bounds.size.height);
    if(w<2||h<2)return;
    NSScreen *screen=self.window.screen;
    bool hdr=fullRange&&screen.maximumPotentialExtendedDynamicRangeColorComponentValue>1;
    if(w!=oldW||h!=oldH){
        refreshReadout=YES;
        oldW=w;oldH=h;
        int area=w*h;
        finest=area>6000000?5:area>3600000?4:area>2000000?2:area>1100000?1:0;
        if(mode==1)finest=max(0,finest-3);
        if(mode==2)finest=max(5,finest+2);
        level=finest;
        pacing.reset();
    }
    if(manual>=0)level=manual;
    auto sampling=quality[level];
    auto surface=pool.acquire(w,h,hdr);
    // Retain existing buffer references only when the compositor holds all
    // three. No extra frame allocation or timer is needed for the late check.
    auto pending=surface?SurfacePool{}:pool;
    if(!surface)++noSurface;
    double started=secondsNow();
    lighting.advance(started);
    moon.advance(started);
    rig.advance(started,clamp(started-lastInput,1./240.,1./30.),MAX(1,self.bounds.size.height),&lighting);
    float night=lighting.mix;
    float phase=moon.turns;
    unsigned generation=surfaceGeneration;
    lastInput=started;
    if(dive.advance(elapsed,clamp(started-last,0.,.1),paused?0:reverseTime?-1:1)){
        paused=YES;
        reverseTime=NO;
        sound->reversed.store(false,std::memory_order_relaxed);
        [self refreshAudio];
    }
    float cursor=dive.cursor(elapsed);
    last=started;
    auto state=rig.view;
    float height=rig.eye;
    double now=elapsed;
    auto event=lastEvent;lastEvent=0;
    busy=YES;deferred=NO;needsFrame=NO;
    dispatch_async(worker,^{
        auto selected=surface;
        self->sea.camera=state;
        self->sea.diveTime=cursor;
        self->sea.moonTurns=phase;
        bool rendered=self->sea.drawTo(w,h,now,height,sampling.x,sampling.y,hdr,night,[&]()->Sea::Target{
            if(!selected)selected=pending.released(w,h,hdr);
            if(!selected || IOSurfaceLock(selected->ref,0,nullptr)!=kIOReturnSuccess)return {};
            auto pixels=static_cast<unsigned*>(IOSurfaceGetBaseAddress(selected->ref));
            if(!pixels){IOSurfaceUnlock(selected->ref,0,nullptr);return {};}
            return {pixels,IOSurfaceGetBytesPerRow(selected->ref)/4};
        });
        if(rendered)IOSurfaceUnlock(selected->ref,0,nullptr);
        dispatch_async(dispatch_get_main_queue(),^{
            self->busy=NO;
            if(!self->visible){self->pool.trim();self->sea.releaseMesh();return;}
            if(generation!=self->surfaceGeneration){[self changed];return;}
            if(rendered){
                self->sound->position(self->sea.camera.state,self->sea.fields.data(),cursor>=0?self->sea.water:nullptr);
                if(!surface)++self->waits;
                auto io=selected->ref;
                [CATransaction begin];[CATransaction setDisableActions:YES];
                self->picture.preferredDynamicRange=hdr?CADynamicRangeHigh:CADynamicRangeStandard;
                self->picture.contentsHeadroom=hdr?4:1;
                self->picture.contents=(__bridge id)io;
                self->pool.current=io;
                [CATransaction commit];
                double finish=secondsNow();
                if(event){self->eventDelay=1000*(finish-event);self->eventTotal+=self->eventDelay;self->eventCount++;}
                [self record:finish cost:1000*(finish-started) extended:hdr];
            }else [self changed];
            if(self->deferred&&(!self->paused||self->needsFrame||self->rig.active()||self->lighting.active()||self->moon.active()))[self request];
        });
    });
}
-(void)record:(double)now cost:(double)ms extended:(BOOL)extended {
    frames++; totalMS+=ms;maxMS=max(maxMS,ms);
    Sampling grid=quality[level];
    if(manual<0&&!paused&&mode!=2)level=pacing.record(ms,target,level,finest,lastQuality);
    if(profile){submission.push(ms);late+=ms>1000./target;}
    double seconds=now-report;
    if(seconds<1&&!(meterVisible&&refreshReadout))return;
    refreshReadout=NO;
    double average=totalMS/frames;
    double cpu=cpuSeconds();
    if(seconds>=1 || (seconds>.25 && !displayedFPS)){
        displayedFPS=frames/seconds;
        displayedCores=(cpu-lastCPU)/seconds;
    }
    NSScreen *screen=self.window.screen;
    double headroom=screen.maximumExtendedDynamicRangeColorComponentValue;
    NSString *state=paused?@"paused":displayedFPS?[NSString stringWithFormat:@"%.0f fps",displayedFPS]:@"starting";
    NSString *range=extended?[NSString stringWithFormat:@"hdr %.1f×",headroom]:@"sdr";
    NSString *soundState=muted?@"muted":paused?@"audio paused":!audio.running?@"audio unavailable":@"spatial surf";
    NSString *preset=manual>=0?@"manual":mode==2?@"eco":mode==1?@"fine":@"auto";
    NSString *direction=reverseTime?@"reverse":@"forward";
    if(dive.active)direction=[NSString stringWithFormat:@"dive %.2fs %@",elapsed,direction];
    if(meterVisible){
        [meter update:@[@"arm64",preset,[NSString stringWithFormat:@"%d × %d",oldW,oldH],range,state,
            [NSString stringWithFormat:@"%d hz",target],[NSString stringWithFormat:@"%.1f ms",average],
            [NSString stringWithFormat:@"cpu %.1f cores (%.0f%%)",displayedCores,100*displayedCores/lanes],
            [NSString stringWithFormat:@"%d×%d base",grid.x,grid.y],direction,soundState]];
    }
    if(seconds<1)return;
    if(profile){
        NSString *title=[NSString stringWithFormat:@"ocean live  %d × %d  %@  %@  %@  %@",oldW,oldH,range,state,direction,soundState];
        NSString *sky=lighting.active()?@"twilight":lighting.night()?@"moonlight":@"morning";
        submission.sort();
        fprintf(stderr,"%s  %s  %dx%d  ticks %.1f  max %d  ms %.2f  cpu %.2f cores %.1f%%  edr %.2f/%.2f  input→submit %.1f (%d)  %s  peak %.2f  busy %d  missed %d  surfaces %d  waits %d  zoom %.3f  focal %.3f  phase %.3f  p50 %.2f  p95 %.2f  p99 %.2f  late %d\n",
        title.UTF8String,preset.UTF8String,grid.x,grid.y,ticks/seconds,maxFPS,average,displayedCores,100*displayedCores/lanes,headroom,
        screen.maximumPotentialExtendedDynamicRangeColorComponentValue,eventCount?eventTotal/eventCount:0,eventCount,
        sky.UTF8String,maxMS,overrun,missed,noSurface,waits,rig.view.state[5],rig.view.state[21],moon.turns,
        submission.percentile(50),submission.percentile(95),submission.percentile(99),late);
    }
    submission.count=late=0;
    lastCPU=cpu;report=now;frames=ticks=eventCount=0;totalMS=eventTotal=0;
    noSurface=overrun=missed=waits=0;maxMS=0;
}
@end
@interface Delegate : NSObject<NSApplicationDelegate>
@end
@implementation Delegate
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender{return YES;}
@end
int main(){
    @autoreleasepool {
        NSApplication *app=NSApplication.sharedApplication;
        NSWindow.allowsAutomaticWindowTabbing=NO;
        __attribute__((objc_precise_lifetime)) Delegate *delegate=[Delegate new];
        app.delegate=delegate;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSWindow *w=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,944,590)
           styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable|NSWindowStyleMaskFullSizeContentView
           backing:NSBackingStoreBuffered defer:NO];
        w.releasedWhenClosed=NO;
        w.title=@"ocean live";
        w.titleVisibility=NSWindowTitleHidden;
        w.titlebarAppearsTransparent=YES;
        w.titlebarSeparatorStyle=NSTitlebarSeparatorStyleNone;
        w.minSize=NSMakeSize(480,300);
        w.collectionBehavior=NSWindowCollectionBehaviorFullScreenPrimary;
        w.backgroundColor=NSColor.blackColor;
        Water *water=[[Water alloc] initWithFrame:w.contentView.bounds];
        w.contentView=water;
        [water installMenus:app];
        [w center];[w makeKeyAndOrderFront:nil];[w makeFirstResponder:water];
        w.delegate=water;
        [water begin];
        [app activateIgnoringOtherApps:YES];
        if([NSProcessInfo.processInfo.arguments containsObject:@"--fullscreen"])
            [w toggleFullScreen:nil];
        [app run];
    }
}
