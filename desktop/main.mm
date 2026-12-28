#include <initializer_list>
#import <AppKit/AppKit.h>
#include "render.h"
#include "lab.h"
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
    NSButton *pause,*options;
    bool paused, touring;
    Layout pageMode;
    NSInteger savedPage[Lab+1];
    NSTimeInterval nextPage;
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
        NSArray *args=NSProcessInfo.processInfo.arguments;
        touring=[args containsObject:@"--tour"];
        nextPage=8;
        layoutMode=[self picker:@[@"Native",@"Centred",@"Stock",@"Sport",@"Lab"] x:381 width:327];
        layoutMode.selectedSegment=(touring || [args containsObject:@"--lab"])?Lab:Sport;
        scene=[self picker:@[@"Drive",@"Hot",@"Stale",@"Missing"] x:718 width:259];
        speed=[NSTextField labelWithString:@""];
        speed.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightMedium];
        speed.frame=NSMakeRect(1000,15,128,22);
        [self addSubview:speed];
        pause=[NSButton buttonWithTitle:@"Pause" target:self action:@selector(toggle)];
        pause.frame=NSMakeRect(1164,9,104,30);
        [self addSubview:pause];
        options=[NSButton buttonWithTitle:@"Sport settings ▾" target:self action:@selector(options:)];
        options.frame=NSMakeRect(986,9,168,30);
        [self addSubview:options];
        [self loadSettings];
        last=NSProcessInfo.processInfo.systemUptime;
        [self refresh];
        [NSTimer scheduledTimerWithTimeInterval:1./30 repeats:YES block:^(NSTimer *timer){
            double now=NSProcessInfo.processInfo.systemUptime;
            if(!self->paused) {
                self->elapsed+=now-self->last;
                if(self->touring && self->elapsed>=self->nextPage) {
                    self->pages.selectedSegment=(self->pages.selectedSegment+1)%sport::LabCount;
                    self->nextPage=self->elapsed+8;
                }
                [self refresh];
            }
            self->last=now;
        }];
    }
    return self;
}
- (void)loadSettings {
    NSUserDefaults *defaults=NSUserDefaults.standardUserDefaults;
    sport::BoostScale scale;
    [defaults registerDefaults:@{@"Sweep":@(sport::Soft),@"BoostMaxPSI":@(scale.maximum),
                                @"BoostHighMarkPSI":@(scale.highMark)}];
    scale.set([defaults integerForKey:@"BoostMaxPSI"],[defaults integerForKey:@"BoostHighMarkPSI"]);
    settings.scale=scale;
    auto choice=^(NSString *key,int count) {
        NSInteger value=[defaults integerForKey:key];
        return value>=0 && value<count?int(value):0;
    };
    settings.temperature=sport::Temperature(choice(@"Temperature",2));
    settings.speed=sport::Speed(choice(@"Speed",2));
    settings.boost=sport::Pressure(choice(@"Boost",3));
    settings.oil=sport::Pressure(choice(@"Oil pressure",3));
    settings.tyres=sport::Pressure(choice(@"Tyre pressure",3));
    settings.sweep=sport::Sweep(choice(@"Sweep",3));
}
- (void)choose:(NSMenuItem *)item {
    [NSUserDefaults.standardUserDefaults setInteger:item.tag forKey:item.representedObject];
    [self loadSettings];
    [self refresh];
}
- (void)boostScale:(id)sender {
    NSAlert *alert=[NSAlert new];
    alert.messageText=@"Boost scale";
    alert.informativeText=@"Choose a maximum and an optional red outer line. The high mark is a visual reference only.";
    auto picker=[](int low,int high,int selected) {
        NSPopUpButton *button=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
        for(int psi=low;psi<=high;psi++) {
            if(psi==0) {
                [button addItemWithTitle:@"Off"];
                button.lastItem.tag=0;
                continue;
            }
            NSString *title=[NSString stringWithFormat:@"%d PSI",psi];
            auto u=settings.boost;
            if(low && psi==sport::BoostScale::DefaultMax && u!=sport::Psi) {
                const auto range=sport::BoostScale().range(u);
                title=[NSString stringWithFormat:@"%.*f %s  (Default)",u==sport::Bar?1:0,range.high,sport::unit(u)];
            } else if(u!=sport::Psi) title=[NSString stringWithFormat:@"%.*f %s  (%@)",
                sport::precision(u),sport::pressure(psi,u),sport::unit(u),title];
            [button addItemWithTitle:title];
            button.lastItem.tag=psi;
        }
        [button selectItemWithTag:selected];
        return button;
    };
    auto top=picker(sport::BoostScale::DefaultMax,60,settings.scale.maximum);
    auto start=picker(0,59,settings.scale.highMark);
    auto grid=[NSGridView gridViewWithViews:@[
        @[[NSTextField labelWithString:@"Maximum"],top],
        @[[NSTextField labelWithString:@"High mark"],start]]];
    [grid setFrameSize:grid.fittingSize];
    alert.accessoryView=grid;
    [alert addButtonWithTitle:@"Apply"];
    [alert addButtonWithTitle:@"Cancel"];
    [alert addButtonWithTitle:@"Restore Defaults"];
    for(;;) {
        auto response=[alert runModal];
        if(response==NSAlertSecondButtonReturn) return;
        sport::BoostScale scale;
        if(response==NSAlertFirstButtonReturn && !scale.set(top.selectedTag,start.selectedTag)) {
            alert.informativeText=@"Choose a high mark below the maximum.";
            continue;
        }
        [NSUserDefaults.standardUserDefaults setInteger:scale.maximum forKey:@"BoostMaxPSI"];
        [NSUserDefaults.standardUserDefaults setInteger:scale.highMark forKey:@"BoostHighMarkPSI"];
        [self loadSettings];
        [self refresh];
        return;
    }
}
- (void)options:(NSButton *)sender {
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"Sport settings"];
    NSArray *pressure=@[@"PSI",@"bar",@"kPa"];
    NSArray *groups=@[@"Temperature",@"Speed",@"Boost",@"Oil pressure",@"Tyre pressure",@"Sweep"];
    NSArray *values=@[@[@"°C",@"°F"],@[@"km/h",@"mph"],pressure,pressure,pressure,
                      @[@"Flat",@"Soft",@"Round"]];
    for(NSUInteger i=0;i<groups.count;i++) {
        NSString *key=groups[i];
        NSArray *choices=values[i];
        NSInteger selected=[NSUserDefaults.standardUserDefaults integerForKey:key];
        if(selected<0 || selected>=NSInteger(choices.count)) selected=0;
        NSString *title=[NSString stringWithFormat:@"%@    %@",key,choices[selected]];
        NSMenuItem *group=[menu addItemWithTitle:title action:nil keyEquivalent:@""];
        group.submenu=[[NSMenu alloc] initWithTitle:key];
        for(NSUInteger j=0;j<choices.count;j++) {
            NSMenuItem *item=[group.submenu addItemWithTitle:choices[j] action:@selector(choose:) keyEquivalent:@""];
            item.target=self;
            item.tag=j;
            item.representedObject=key;
            item.state=NSInteger(j)==selected;
        }
    }
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"Boost scale…" action:@selector(boostScale:) keyEquivalent:@""].target=self;
    if(layoutMode.selectedSegment==Lab) {
        [menu addItem:NSMenuItem.separatorItem];
        NSMenuItem *tour=[menu addItemWithTitle:@"Cycle layouts every 8 seconds    T"
            action:@selector(toggleTour) keyEquivalent:@""];
        tour.target=self;
        tour.state=touring;
    }
    [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,0) inView:sender];
}
- (void)toggle {
    paused=!paused;
    pause.title=paused?@"Resume":@"Pause";
}
- (void)toggleTour {
    touring=!touring;
    nextPage=elapsed+8;
    [self refresh];
}
- (void)pickPage {
    touring=false;
    [self refresh];
}
- (void)refresh {
    Layout mode=Layout(layoutMode.selectedSegment);
    Layout group=mode==Sport || mode==Lab?mode:Native;
    if(!pages || pageMode!=group) {
        if(pages) savedPage[pageMode]=pages.selectedSegment;
        if(mode!=Lab) touring=false;
        pageMode=group;
        NSArray *names;
        if(group==Lab || group==Sport) {
            NSMutableArray *labels=[NSMutableArray array];
            int first=group==Lab?sport::SportTabs:0;
            int count=group==Lab?sport::LabCount:sport::SportTabs;
            for(int i=0;i<count;i++) [labels addObject:@(sport::tabNames[first+i])];
            names=labels;
        }
        else names=@[@"Home",@"Cooling",@"Intake",@"Ignition",@"G-meter"];
        [pages removeFromSuperview];
        pages=[self picker:names x:12 width:359];
        pages.action=@selector(pickPage);
        pages.selectedSegment=savedPage[group];
    }
    options.hidden=group==Native;
    options.title=touring?@"Tour on  ·  Settings ▾":group==Lab?@"Lab settings ▾":@"Sport settings ▾";
    speed.hidden=!options.hidden;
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
- (void)selectDashboardTab:(int)tab {
    Layout group=tab<sport::SportTabs?Sport:Lab;
    int index=group==Lab?tab-sport::SportTabs:tab;
    if(group==pageMode) pages.selectedSegment=index;
    else {
        savedPage[group]=index;
        layoutMode.selectedSegment=group;
    }
    [self pickPage];
}
- (void)mouseDown:(NSEvent *)event {
    auto pt=[self convertPoint:event.locationInWindow fromView:nil];
    int tab=footerTab(Layout(layoutMode.selectedSegment),pt.x,pt.y-48);
    if(tab>=0 && pageMode!=Native) return [self selectDashboardTab:tab];
    if(tab>=0) { pages.selectedSegment=tab; [self pickPage]; }
}
- (void)keyDown:(NSEvent *)event {
    unichar key=[event.charactersIgnoringModifiers characterAtIndex:0];
    NSInteger count=pages.segmentCount;
    if(key==' ') [self toggle];
    else if(key=='q') [NSApp terminate:nil];
    else if(key=='l') layoutMode.selectedSegment=pageMode==Lab?Sport:Lab;
    else if(key=='t' && pageMode==Lab) return [self toggleTour];
    else if(key=='b' && pageMode!=Native) {
        [NSUserDefaults.standardUserDefaults setInteger:(settings.sweep+1)%3 forKey:@"Sweep"];
        [self loadSettings];
    }
    else if(key=='m') layoutMode.selectedSegment=pageMode==Lab?Sport:(layoutMode.selectedSegment+1)%4;
    else if(key=='s') scene.selectedSegment=(scene.selectedSegment+1)%4;
    else {
        if(pageMode!=Native && (key==NSLeftArrowFunctionKey || key==NSRightArrowFunctionKey)) {
            int tab=int(pages.selectedSegment)+(pageMode==Lab?sport::SportTabs:0);
            int step=key==NSLeftArrowFunctionKey?-1:1;
            return [self selectDashboardTab:(tab+step+sport::TabCount)%sport::TabCount];
        }
        if(key>='1' && key<'1'+count) pages.selectedSegment=key-'1';
        else if(key==NSLeftArrowFunctionKey || key==NSRightArrowFunctionKey)
            pages.selectedSegment=(pages.selectedSegment+count+(key==NSLeftArrowFunctionKey?-1:1))%count;
        else return [super keyDown:event];
        touring=false;
    }
    [self refresh];
}
@end

static bool capture(NSString *name,int page,Layout mode,Scene sample,uint64_t ms=1000) {
    auto frame=bitmap();
    render((uint32_t *)frame.bitmapData,page,mode,sample,ms);
    return [[frame representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
             writeToFile:name atomically:YES];
}

static int captures() {
    checkAtlasDigits();
    checkSportDigits();
    for(int page=0;page<Pages;page++) for(auto sample:{Drive,Hot,Stale,Missing})
        for(auto mode:{Native,Centered,Stock,Sport,Lab}) @autoreleasepool {
            if(mode==Sport && page>=SportPages) continue;
            int tab=page+(mode==Lab?sport::SportTabs:0);
            int centre=mode==Sport || mode==Lab?sport::TabLeft+tab*sport::TabWidth+sport::TabWidth/2:
                       640+(page-2)*(mode==Stock?105:96);
            assert(footerTab(mode,centre,450)==tab);
            assert(footerTab(mode,640,200)==-1);
            NSString *name=[NSString stringWithFormat:@"%s-%d-%d.png",
                mode==Lab?"lab":mode==Sport?"sport":mode==Native?"native":mode==Centered?"centred":"stock",page+1,int(sample)];
            if(!capture(name,page,mode,sample)) return 1;
        }
    for(int page=0;page<sport::LabCount;page++) {
        NSString *name=[NSString stringWithFormat:@"lab-braking-%d.png",page+1];
        if(!capture(name,page,Lab,Drive,5625)) return 1;
    }
    if(!capture(@"pedals.png",0,Sport,Drive,5625)) return 1;
    if(!capture(@"tyres-cool.png",0,Sport,Drive,46000) ||
       !capture(@"tyres-warm.png",0,Sport,Drive,6000) ||
       !capture(@"tyres-hot.png",0,Sport,Drive,16000)) return 1;
    for(auto style:{sport::Flat,sport::Soft,sport::Round}) {
        settings.sweep=style;
        NSString *name=[NSString stringWithFormat:@"sweep-%d.png",int(style)];
        if(!capture(name,0,Sport,Drive)) return 1;
    }
    settings.scale.set(30,20);
    if(!capture(@"boost-mark.png",0,Sport,Drive)) return 1;
    settings.scale.set(35,20);
    if(!capture(@"boost-custom.png",0,Sport,Hot)) return 1;
    settings.scale=sport::BoostScale();
    settings.temperature=sport::Fahrenheit;
    settings.speed=sport::Mph;
    settings.oil=sport::KPa;
    settings.tyres=sport::Bar;
    for(auto boost:{sport::Bar,sport::KPa}) {
        settings.boost=boost;
        NSString *name=[NSString stringWithFormat:@"units-%d.png",int(boost)];
        if(!capture(name,0,Sport,Hot)) return 1;
        for(int page=0;page<sport::LabCount;page++) {
            NSString *wide=[NSString stringWithFormat:@"lab-units-%d-%d.png",page+1,int(boost)];
            if(!capture(wide,page,Lab,Hot)) return 1;
        }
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
        window.title=@"SupraPro   ·   1280 × 480   ·   Simulated";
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
