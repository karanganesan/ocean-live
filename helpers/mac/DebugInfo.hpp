#pragma once
#import <Cocoa/Cocoa.h>

// The readout belongs to the AppKit host. Tracking regions stay attached to
// their individual labels even when a small window wraps the line.
@interface OceanDebugInfo : NSView {
    NSMutableArray<NSTextField *> *labels;
    NSView *bubble;
    NSTextField *explanation;
    NSInteger highlighted;
}
-(void)update:(NSArray<NSString *> *)values;
-(void)showExplanation:(NSInteger)index;
-(BOOL)inspectPoint:(NSPoint)point;
@end

// Each reading can also be activated individually with VoiceOver.
@interface OceanReading : NSTextField
@end
@implementation OceanReading
-(BOOL)accessibilityPerformPress {
    OceanDebugInfo *meter=(OceanDebugInfo *)self.superview;
    if(!meter || meter.hidden)return NO;
    [meter showExplanation:self.tag];
    return YES;
}
@end

@implementation OceanDebugInfo
-(instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.wantsLayer=YES;
    highlighted=-1;
    self.hidden=YES;
    self.accessibilityElement=YES;
    self.accessibilityRole=NSAccessibilityGroupRole;
    self.accessibilityLabel=@"debug info";
    labels=[NSMutableArray array];
    NSArray<NSArray<NSString *> *> *tips=@[
        @[@"processor", @"the ocean and sound run on the cpu using native 64-bit arm instructions."],
        @[@"sampling preset", @"auto follows the display. fine favors detail up to 60 fps. eco targets up to 30 fps. [ and ] choose manual spacing."],
        @[@"resolution", @"width × height in physical pixels. the renderer colors every pixel in the window."],
        @[@"dynamic range", @"hdr can show highlights brighter than reference white. the multiplier is the available display headroom. sdr uses standard range."],
        @[@"frame rate", @"frames submitted for display each second. space pauses or resumes the waves and dive."],
        @[@"refresh target", @"the requested screen refreshes per second. the actual rate depends on the display, power and workload."],
        @[@"frame time", @"average time to render and submit one frame. at 120 fps each frame has 8.3 ms."],
        @[@"cpu use", @"one core means one fully busy logical processor. the percentage measures the app’s share of the whole cpu."],
        @[@"sample spacing", @"base spacing between wave samples in pixels, across × down. row spacing adapts to your view. every pixel still gets a color."],
        @[@"time direction", @"v reverses time. d starts an eight-second dive. use ← and → to scrub, space to continue or esc to skip."],
        @[@"sound", @"the surf follows your position and direction. each ear crosses the waves separately. press m to toggle sound."]
    ];
    for(NSArray<NSString *> *tip in tips){
        OceanReading *item=[OceanReading labelWithString:@""];
        item.tag=labels.count;
        item.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightMedium];
        item.textColor=NSColor.whiteColor;
        item.accessibilityElement=YES;
        item.accessibilityRole=NSAccessibilityButtonRole;
        item.accessibilityLabel=tip[0];
        item.accessibilityHelp=tip[1];
        item.wantsLayer=YES;
        item.layer.shadowColor=NSColor.blackColor.CGColor;
        item.layer.shadowOpacity=1;
        item.layer.shadowRadius=2.5;
        item.layer.shadowOffset=CGSizeMake(0,-1);
        [item addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
            options:NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
            owner:self userInfo:@{@"index":@(labels.count)}]];
        [self addSubview:item];
        [labels addObject:item];
    }
    self.accessibilityChildren=labels;
    bubble=[[NSView alloc] initWithFrame:NSZeroRect];
    bubble.wantsLayer=YES;
    bubble.layer.backgroundColor=[NSColor colorWithSRGBRed:.033 green:.062 blue:.094 alpha:.93].CGColor;
    bubble.layer.cornerRadius=10;
    bubble.layer.cornerCurve=kCACornerCurveContinuous;
    bubble.layer.borderWidth=.5;
    bubble.layer.borderColor=[NSColor colorWithWhite:1 alpha:.19].CGColor;
    bubble.layer.shadowColor=NSColor.blackColor.CGColor;
    bubble.layer.shadowOpacity=.26;
    bubble.layer.shadowRadius=5;
    bubble.layer.shadowOffset=CGSizeMake(0,-2);
    bubble.hidden=YES;
    explanation=[NSTextField wrappingLabelWithString:@""];
    explanation.textColor=NSColor.whiteColor;
    explanation.font=[NSFont systemFontOfSize:13];
    [bubble addSubview:explanation];
    [self addSubview:bubble];
    return self;
}
-(void)update:(NSArray<NSString *> *)values {
    NSAssert(values.count==labels.count,@"each reading needs a description");
    for(NSUInteger i=0;i<labels.count;++i){
        if(![labels[i].stringValue isEqualToString:values[i]]){
            labels[i].stringValue=values[i];
            self.needsLayout=YES;
        }
    }
}
-(void)positionExplanation {
    if(highlighted<0||self.hidden)return;
    NSRect anchor=labels[highlighted].frame;
    CGFloat width=MIN(306,MAX(48,self.bounds.size.width-52));
    NSRect size=[explanation.stringValue boundingRectWithSize:NSMakeSize(width-4,CGFLOAT_MAX)
        options:NSStringDrawingUsesLineFragmentOrigin|NSStringDrawingUsesFontLeading
        attributes:@{NSFontAttributeName:explanation.font}];
    CGFloat height=ceil(size.size.height)+3;
    CGFloat left=MAX(12,MIN(floor(NSMidX(anchor)-width/2-10),self.bounds.size.width-32-width));
    bubble.frame=NSMakeRect(left,NSMaxY(labels.firstObject.frame)+8,width+20,height+16);
    explanation.frame=NSMakeRect(10,8,width,height);
    bubble.hidden=NO;
}
-(void)showExplanation:(NSInteger)index {
    if(self.hidden)index=-1;
    if(index==highlighted)return;
    highlighted=index;
    if(highlighted<0){bubble.hidden=YES;return;}
    explanation.stringValue=labels[highlighted].accessibilityHelp;
    [self positionExplanation];
}
-(BOOL)inspectPoint:(NSPoint)point {
    if(!self.hidden && NSPointInRect(point,self.bounds)){
        for(NSUInteger i=0;i<labels.count;i++){
            if(NSPointInRect(point,labels[i].frame)){
                [self showExplanation:i];
                return YES;
            }
        }
    }
    [self showExplanation:-1];
    return NO;
}
-(void)mouseEntered:(NSEvent*)event {
    [self showExplanation:[event.trackingArea.userInfo[@"index"] integerValue]];
}
-(void)mouseExited:(NSEvent*)event {
    if(highlighted==[event.trackingArea.userInfo[@"index"] integerValue])[self showExplanation:-1];
}
-(void)setHidden:(BOOL)hidden {
    if(hidden)[self showExplanation:-1];
    [super setHidden:hidden];
}
-(void)layout {
    [super layout];
    CGFloat left=18,gap=10,x=left;
    int row=0;
    NSMutableArray<NSValue *> *positions=[NSMutableArray arrayWithCapacity:labels.count];
    for(NSTextField *item in labels){
        CGFloat w=ceil(item.intrinsicContentSize.width)+1;
        if(x>left && x+w>self.bounds.size.width-left){row++;x=left;}
        [positions addObject:[NSValue valueWithRect:NSMakeRect(x,row,w,18)]];
        x+=w+gap;
    }
    for(NSUInteger i=0;i<labels.count;++i){
        NSRect r=positions[i].rectValue;
        r.origin.y=16+(row-r.origin.y)*21;
        if(!NSEqualRects(labels[i].frame,r))labels[i].frame=r;
    }
    [self positionExplanation];
}
// Tracking areas receive hover events separately from mouse hit testing.
-(NSView*)hitTest:(NSPoint)point {return nil;}
@end
