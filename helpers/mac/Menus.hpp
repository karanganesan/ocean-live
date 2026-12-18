#pragma once
#import <Cocoa/Cocoa.h>

// The original single-key shortcuts also use these virtual key codes in keyDown:.
enum OceanCommand : NSInteger {
    ReplayDive=2, SkipDive=53,
    FullScreen=3, HighRange=4, ReverseTime=9, ResetCamera=15, Automatic=18, Fine=19, Economy=20,
    RaiseCamera=24, LowerCamera=27, Finer=30, Coarser=33, Statistics=34, SwitchLight=45, Sound=46,
    NextPhase=35, CenterLight=37, PlayPause=49, PanLeft=123, PanRight=124, PanBack=125, PanForward=126,
    OrbitLeft=1000, OrbitRight, TiltUp, TiltDown, ZoomIn, ZoomOut, ShowOcean, ControlsHelp,
    Morning, Moonlight, AboutOcean, HideOcean, QuitOcean, MinimizeOcean, ZoomOcean, CloseOcean,
    CenterOcean, FillOcean, LeftHalf, RightHalf, TopHalf, BottomHalf,
    TopLeft, TopRight, BottomLeft, BottomRight, RestoreSize
};

@protocol OceanActions <NSMenuItemValidation>
-(void)performControl:(NSMenuItem *)sender;
@end

// Use the same command definitions for the app menus and the wave icon.
class OceanMenus {
    __weak id<OceanActions> target;
    void add(NSMenu *menu, NSString *title, OceanCommand tag, NSString *key=@"",
             NSEventModifierFlags flags=0) const{
        // AppKit uppercases alphabetic key equivalents. A hidden binding keeps
        // native key handling while the visible item uses a lowercase hint.
        bool hint=key.length && ([key isEqualToString:@" "] ||
            [key rangeOfCharacterFromSet:NSCharacterSet.lowercaseLetterCharacterSet].location!=NSNotFound);
        NSMenuItem *item=[menu addItemWithTitle:title action:@selector(performControl:) keyEquivalent:hint?@"":key];
        item.tag=tag;item.target=target;item.keyEquivalentModifierMask=flags;
        if(hint){
            NSString *text=[key isEqualToString:@" "]?@"space":key;
            if(flags&NSEventModifierFlagCommand)text=[@"⌘" stringByAppendingString:text];
            item.badge=[[NSMenuItemBadge alloc] initWithString:text];
            NSMenuItem *binding=[menu addItemWithTitle:title action:@selector(performControl:) keyEquivalent:key];
            binding.target=target;binding.tag=tag==Moonlight?SwitchLight:tag;binding.keyEquivalentModifierMask=flags;
            binding.hidden=YES;binding.allowsKeyEquivalentWhenHidden=YES;
        }
    }
    static void submenu(NSMenu *parent,NSMenu *child){
        [parent addItemWithTitle:child.title action:nil keyEquivalent:@""].submenu=child;
    }
    static void divider(NSMenu *menu){[menu addItem:NSMenuItem.separatorItem];}
    static NSString *arrow(unichar symbol){return [NSString stringWithCharacters:&symbol length:1];}
    NSMenu *camera(bool includeReset) const{
        NSMenu *m=[[NSMenu alloc] initWithTitle:@"camera"];
        if(includeReset){
            add(m,@"reset camera",ResetCamera,@"r");
            divider(m);
        }
        add(m,@"center sun or moon",CenterLight,@"l");
        add(m,@"zoom in",ZoomIn,@"=",NSEventModifierFlagCommand);
        add(m,@"zoom out",ZoomOut,@"-",NSEventModifierFlagCommand);
        add(m,@"raise camera",RaiseCamera,@"=");
        add(m,@"lower camera",LowerCamera,@"-");
        divider(m);
        add(m,@"orbit left",OrbitLeft,arrow(NSLeftArrowFunctionKey),NSEventModifierFlagOption);
        add(m,@"orbit right",OrbitRight,arrow(NSRightArrowFunctionKey),NSEventModifierFlagOption);
        add(m,@"tilt up",TiltUp,arrow(NSUpArrowFunctionKey),NSEventModifierFlagOption);
        add(m,@"tilt down",TiltDown,arrow(NSDownArrowFunctionKey),NSEventModifierFlagOption);
        divider(m);
        add(m,@"pan left",PanLeft,arrow(NSLeftArrowFunctionKey));
        add(m,@"pan right",PanRight,arrow(NSRightArrowFunctionKey));
        add(m,@"pan forward",PanForward,arrow(NSUpArrowFunctionKey));
        add(m,@"pan backward",PanBack,arrow(NSDownArrowFunctionKey));
        return m;
    }
    NSMenu *view() const{
        NSMenu *m=[[NSMenu alloc] initWithTitle:@"view"];
        add(m,@"enter full screen",FullScreen,@"f");
        add(m,@"show debug info",Statistics,@"i");
        add(m,@"high dynamic range",HighRange,@"h");
        divider(m);
        add(m,@"auto · display rate",Automatic,@"1");
        add(m,@"fine detail · up to 60 fps",Fine,@"2");
        add(m,@"eco · up to 30 fps",Economy,@"3");
        divider(m);
        add(m,@"finer sampling",Finer,@"]");
        add(m,@"coarser sampling",Coarser,@"[");
        return m;
    }
    NSMenu *lighting() const{
        NSMenu *m=[[NSMenu alloc] initWithTitle:@"light"];
        add(m,@"morning",Morning);
        add(m,@"moonlight",Moonlight,@"n");
        add(m,@"next moon phase",NextPhase,@"p");
        return m;
    }
    NSMenu *window() const{
        NSMenu *m=[[NSMenu alloc] initWithTitle:@"window"];
        add(m,@"minimize",MinimizeOcean,@"m",NSEventModifierFlagCommand);
        add(m,@"zoom",ZoomOcean);
        add(m,@"fill",FillOcean);
        add(m,@"center",CenterOcean);
        add(m,@"enter full screen",FullScreen,@"f");
        divider(m);
        NSMenu *move=[[NSMenu alloc] initWithTitle:@"move & resize"];
        add(move,@"left half",LeftHalf);
        add(move,@"right half",RightHalf);
        add(move,@"top half",TopHalf);
        add(move,@"bottom half",BottomHalf);
        divider(move);
        add(move,@"top left",TopLeft);
        add(move,@"top right",TopRight);
        add(move,@"bottom left",BottomLeft);
        add(move,@"bottom right",BottomRight);
        divider(move);
        add(move,@"restore size",RestoreSize);
        submenu(m,move);
        add(m,@"close",CloseOcean,@"w",NSEventModifierFlagCommand);
        divider(m);
        add(m,@"ocean live",ShowOcean);
        return m;
    }
    void playback(NSMenu *m) const{
        add(m,@"replay dive",ReplayDive,@"d");
        add(m,@"skip dive",SkipDive,arrow(0x1b));
        divider(m);
        add(m,@"pause waves",PlayPause,@" ");
        add(m,@"reverse time",ReverseTime,@"v");
        add(m,@"mute surf",Sound,@"m");
    }
public:
    explicit OceanMenus(id<OceanActions> receiver):target(receiver){}
    NSMenu *mainBar() const{
        NSMenu *bar=[NSMenu new],*application=[[NSMenu alloc] initWithTitle:@"ocean live"];
        add(application,@"about ocean live",AboutOcean);
        divider(application);
        add(application,@"hide ocean live",HideOcean,@"h",NSEventModifierFlagCommand);
        add(application,@"quit ocean live",QuitOcean,@"q",NSEventModifierFlagCommand);
        submenu(bar,application);
        submenu(bar,camera(true));
        submenu(bar,lighting());
        submenu(bar,view());
        NSMenu *play=[[NSMenu alloc] initWithTitle:@"playback"];
        playback(play);
        submenu(bar,play);
        submenu(bar,window());
        NSMenu *help=[[NSMenu alloc] initWithTitle:@"help"];
        add(help,@"ocean controls",ControlsHelp,@"/",NSEventModifierFlagCommand);
        submenu(bar,help);
        return bar;
    }
    NSMenu *quickMenu() const{
        NSMenu *quick=[[NSMenu alloc] initWithTitle:@"ocean live"];
        add(quick,@"show ocean live",ShowOcean);
        add(quick,@"reset camera",ResetCamera,@"r");
        divider(quick);
        playback(quick);
        divider(quick);
        add(quick,@"show debug info",Statistics,@"i");
        submenu(quick,camera(false));
        submenu(quick,lighting());
        submenu(quick,view());
        add(quick,@"ocean controls",ControlsHelp);
        divider(quick);
        add(quick,@"quit ocean live",QuitOcean,@"q",NSEventModifierFlagCommand);
        return quick;
    }
    NSStatusItem *install(NSApplication *app) const{
        // Keep the visible single-window menu app-owned. Registering it as
        // windowsMenu inserts system-titled commands, including option variants.
        app.helpMenu=[NSMenu new];
        app.mainMenu=mainBar();
        NSStatusItem *icon=[NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
        NSImage *waves=[NSImage imageWithSystemSymbolName:@"water.waves" accessibilityDescription:@"ocean controls"];
        if(waves)icon.button.image=waves;
        else icon.button.title=@"≈";
        icon.button.toolTip=@"ocean controls";
        icon.menu=quickMenu();
        return icon;
    }
};
