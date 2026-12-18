#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include "DebugInfo.hpp"
#include "Menus.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>

static void lowercase(NSString *value){
    assert(value.length && [value isEqualToString:value.lowercaseString]);
}
static void checkMenu(NSMenu *menu,NSMutableSet<NSNumber *> *commands){
    for(NSMenuItem *item in menu.itemArray){
        if(item.separatorItem)continue;
        lowercase(item.title);
        assert(!item.alternate);
        if(item.submenu){checkMenu(item.submenu,commands);continue;}
        if(item.badge)lowercase(item.badge.stringValue);
        if(item.hidden){
            assert(item.keyEquivalent.length && item.allowsKeyEquivalentWhenHidden);
            lowercase(item.keyEquivalent);
        }else assert([item.keyEquivalent rangeOfCharacterFromSet:NSCharacterSet.letterCharacterSet].location==NSNotFound);
        [commands addObject:@(item.tag)];
    }
}
static void checkMenus(){
    OceanMenus menus(nil);
    NSMenu *main=menus.mainBar(),*quick=menus.quickMenu();
    for(NSString *title in @[@"ocean live",@"camera",@"light",@"view",@"playback",@"window",@"help"])
        assert([main itemWithTitle:title].submenu);
    for(NSMenu *bar in @[main,quick]){
        NSMutableSet<NSNumber *> *commands=[NSMutableSet set];
        checkMenu(bar,commands);
        for(auto cmd:{Morning,Moonlight,SwitchLight,NextPhase,ReplayDive,SkipDive,ReverseTime,PlayPause,Sound,ResetCamera,CenterLight,
                      Statistics,HighRange,OrbitLeft,ZoomOut,Automatic,Fine,Economy,ControlsHelp,QuitOcean})
            assert([commands containsObject:@(cmd)]);
    }
}
static void checkReadout(){
    OceanDebugInfo *view=[[OceanDebugInfo alloc] initWithFrame:NSMakeRect(0,0,944,214)];
    assert(view.hidden);
    view.hidden=NO;
    NSArray *values=@[@"arm64",@"manual",@"3456 × 2168",@"hdr 2.7×",@"120 fps",@"120 hz",
                      @"10.2 ms",@"cpu 11.5 cores (72%)",@"12×8 base",@"reverse",@"spatial surf"];
    [view update:values];
    assert(view.accessibilityChildren.count==values.count);
    NSView *bubble=view.subviews.lastObject;
    assert(bubble.hidden);
    for(int width:{480,615,720,944,1728}){
        [view setFrameSize:NSMakeSize(width,214)];
        view.needsLayout=YES;
        [view layoutSubtreeIfNeeded];
        NSMutableSet *tips=[NSMutableSet set];
        for(NSUInteger index=0;index<values.count;index++){
            NSTextField *item=(NSTextField *)view.subviews[index];
            assert([item.stringValue isEqualToString:values[index]] && !item.hidden);
            lowercase(item.accessibilityHelp);
            lowercase(item.accessibilityLabel);
            [tips addObject:item.accessibilityHelp];
            assert(item.isAccessibilityElement && NSContainsRect(view.bounds,item.frame));
            assert(item.frame.size.width>=item.intrinsicContentSize.width);
            assert(![view hitTest:NSMakePoint(NSMidX(item.frame),NSMidY(item.frame))]);
            BOOL tracked=NO;
            for(NSTrackingArea *area in item.trackingAreas)
                if(area.owner==view && [area.userInfo[@"index"] isEqual:@(index)])
                    tracked=(area.options&NSTrackingMouseEnteredAndExited)!=0;
            assert(tracked);
            assert([view inspectPoint:NSMakePoint(NSMidX(item.frame),NSMidY(item.frame))]);
            assert(!bubble.hidden && NSContainsRect(view.bounds,bubble.frame));
            NSTextField *text=(NSTextField *)bubble.subviews.firstObject;
            assert([text.stringValue isEqualToString:item.accessibilityHelp]);
            assert(NSContainsRect(bubble.bounds,text.frame));
            for(NSUInteger j=0;j<values.count;j++){
                NSRect other=view.subviews[j].frame;
                if(j!=index)assert(!NSIntersectsRect(item.frame,other));
                assert(!NSIntersectsRect(bubble.frame,other));
            }
            assert(![view inspectPoint:NSMakePoint(1,1)]);
            assert(bubble.hidden);
            assert([item accessibilityPerformPress]);
            assert(!bubble.hidden && [text.stringValue isEqualToString:item.accessibilityHelp]);
            [view showExplanation:-1];
            assert(bubble.hidden);
        }
        assert(tips.count==values.count);
    }
    [view showExplanation:8];
    view.hidden=YES;
    assert(bubble.hidden);
    assert(![view inspectPoint:NSMakePoint(26,22)]);
}
int main(){
    @autoreleasepool {
        [NSApplication.sharedApplication setActivationPolicy:NSApplicationActivationPolicyProhibited];
        checkMenus();
        checkReadout();
        fprintf(stderr,"Lowercase menu titles and shortcuts, 11 descriptions via pointer and accessibility at 5 window sizes, and pointer pass-through passed\n");
    }
}
