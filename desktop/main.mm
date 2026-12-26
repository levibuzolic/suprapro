#include <initializer_list>
#import <AppKit/AppKit.h>
#include "render.h"
using namespace preview;

static NSBitmapImageRep *bitmap() {
    return [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:Width
        pixelsHigh:Height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
        colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:4*Width bitsPerPixel:32];
}

@interface Dashboard : NSView
@end
@implementation Dashboard {
    NSBitmapImageRep *frame;
    NSSegmentedControl *layoutMode, *scene, *pages;
    NSButton *pause;
    bool paused, sport;
    NSTextField *speed;
    NSTimeInterval last, elapsed;
}
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (NSSegmentedControl *)picker:(NSArray *)names x:(int)x width:(int)width {
    auto picker=[NSSegmentedControl segmentedControlWithLabels:names
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(refresh)];
    picker.frame=NSMakeRect(x,10,width,28);
    picker.selectedSegment=0;
    [self addSubview:picker];
    return picker;
}
- (instancetype)initWithFrame:(NSRect)rect {
    if((self=[super initWithFrame:rect])) {
        pages=[self picker:@[@"Home",@"Cooling",@"Intake",@"Ignition",@"G-meter"] x:12 width:373];
        layoutMode=[self picker:@[@"Native",@"Centred",@"Stock",@"Sport"] x:395 width:292];
        layoutMode.selectedSegment=Sport;
        scene=[self picker:@[@"Drive",@"Hot",@"Stale",@"Missing"] x:697 width:280];
        speed=[NSTextField labelWithString:@""];
        speed.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightMedium];
        speed.frame=NSMakeRect(1000,15,128,22);
        [self addSubview:speed];
        pause=[NSButton buttonWithTitle:@"Pause" target:self action:@selector(toggle)];
        pause.frame=NSMakeRect(1164,9,104,30);
        [self addSubview:pause];
        last=NSProcessInfo.processInfo.systemUptime;
        [self refresh];
        [NSTimer scheduledTimerWithTimeInterval:1./30 repeats:YES block:^(NSTimer *timer){
            double now=NSProcessInfo.processInfo.systemUptime;
            if(!self->paused) {
                self->elapsed+=now-self->last;
                [self refresh];
            }
            self->last=now;
        }];
    }
    return self;
}
- (void)toggle {
    paused=!paused;
    pause.title=paused?@"Resume":@"Pause";
}
- (void)refresh {
    if(sport!=(layoutMode.selectedSegment==Sport)) {
        sport=!sport;
        NSInteger selected=pages.selectedSegment;
        NSArray *names=sport?@[@"Overview",@"Sprint",@"Grip"]:@[@"Home",@"Cooling",@"Intake",@"Ignition",@"G-meter"];
        [pages removeFromSuperview];
        pages=[self picker:names x:12 width:373];
        pages.selectedSegment=selected<pages.segmentCount?selected:0;
    }
    frame=bitmap(); // AppKit caches the CGImage after the first draw.
    int kmh=render((uint32_t *)frame.bitmapData,int(pages.selectedSegment),
        Layout(layoutMode.selectedSegment),Scene(scene.selectedSegment),elapsed*1000);
    speed.stringValue=kmh<0?@"— km/h":[NSString stringWithFormat:@"%d km/h",kmh];
    [self setNeedsDisplayInRect:NSMakeRect(0,48,Width,Height)];
}
- (void)drawRect:(NSRect)dirty {
    NSGraphicsContext.currentContext.imageInterpolation=NSImageInterpolationNone;
    [frame drawInRect:NSMakeRect(0,48,Width,Height) fromRect:NSZeroRect
        operation:NSCompositingOperationCopy fraction:1 respectFlipped:YES hints:nil];
}
- (void)mouseDown:(NSEvent *)event {
    auto pt=[self convertPoint:event.locationInWindow fromView:nil];
    int tab=footerTab(Layout(layoutMode.selectedSegment),pt.x,pt.y-48);
    if(tab>=0) { pages.selectedSegment=tab; [self refresh]; }
}
- (void)keyDown:(NSEvent *)event {
    unichar key=[event.charactersIgnoringModifiers characterAtIndex:0];
    int count=sport?SportPages:Pages;
    if(key==' ') [self toggle];
    else if(key=='q') [NSApp terminate:nil];
    else if(key=='m') layoutMode.selectedSegment=(layoutMode.selectedSegment+1)%4;
    else if(key=='s') scene.selectedSegment=(scene.selectedSegment+1)%4;
    else if(key>='1' && key<'1'+count) pages.selectedSegment=key-'1';
    else if(key==NSLeftArrowFunctionKey || key==NSRightArrowFunctionKey)
        pages.selectedSegment=(pages.selectedSegment+count+(key==NSLeftArrowFunctionKey?-1:1))%count;
    else return [super keyDown:event];
    [self refresh];
}
@end

static int captures() {
    for(int page=0;page<Pages;page++) for(auto sample:{Drive,Hot,Stale,Missing})
        for(auto mode:{Native,Centered,Stock,Sport}) @autoreleasepool {
            if(mode==Sport && page>=SportPages) continue;
            auto frame=bitmap();
            auto pixels=(uint32_t *)frame.bitmapData;
            render(pixels,page,mode,sample,1000);
            assert(footerTab(mode,mode==Sport?640+(page-1)*178:640+(page-2)*(mode==Stock?105:96),450)==page);
            assert(footerTab(mode,640,200)==-1);
            NSString *name=[NSString stringWithFormat:@"%s-%d-%d.png",
                mode==Sport?"sport":mode==Native?"native":mode==Centered?"centred":"stock",page+1,int(sample)];
            if(![[frame representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
                writeToFile:name atomically:YES]) return 1;
        }
    return 0;
}

int main(int argc,char **argv) {
    @autoreleasepool {
        if(argc==2 && !strcmp(argv[1],"--capture")) return captures();
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSApp.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        auto window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,Width,Height+48)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
            backing:NSBackingStoreBuffered defer:NO];
        window.title=@"SupraLink   ·   1280 × 480   ·   Simulated";
        window.releasedWhenClosed=NO;
        window.contentView=[[Dashboard alloc] initWithFrame:window.contentView.bounds];
        [window makeFirstResponder:window.contentView];
        [window center];
        [window makeKeyAndOrderFront:nil];
        [NSNotificationCenter.defaultCenter addObserverForName:NSWindowWillCloseNotification
            object:window queue:nil usingBlock:^(NSNotification *note){ [NSApp terminate:nil]; }];
        [NSApp activateIgnoringOtherApps:YES];
        [NSApp run];
    }
}
