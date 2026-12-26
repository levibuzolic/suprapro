// Mac drawing primitives for the shared dashboard.
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#include <cmath>
#include <initializer_list>
#include "lab.h"
#include "render.h"
namespace preview {
namespace {
using namespace sport;
constexpr double rad=M_PI/180;
// Tabular advances, a foot on 1 and straight sides on 6 and 9.
NSFont *instrumentFont(int size) {
    static NSMutableDictionary<NSNumber *,NSFont *> *cache=[NSMutableDictionary dictionary];
    if(!cache[@(size)]) {
        CGFloat points=round(size*.94);
        auto base=[NSFont monospacedDigitSystemFontOfSize:points weight:NSFontWeightSemibold];
        auto descriptor=[base.fontDescriptor fontDescriptorWithSymbolicTraits:NSFontDescriptorTraitCondensed];
        auto features=@[
            @{(__bridge NSString *)kCTFontOpenTypeFeatureTag:@"tnum", (__bridge NSString *)kCTFontOpenTypeFeatureValue:@1},
            @{(__bridge NSString *)kCTFontOpenTypeFeatureTag:@"cv12", (__bridge NSString *)kCTFontOpenTypeFeatureValue:@1},
            @{(__bridge NSString *)kCTFontOpenTypeFeatureTag:@"ss01", (__bridge NSString *)kCTFontOpenTypeFeatureValue:@1}
        ];
        descriptor=[descriptor fontDescriptorByAddingAttributes:@{NSFontFeatureSettingsAttribute:features}];
        cache[@(size)]=[NSFont fontWithDescriptor:descriptor size:points] ?: base;
    }
    return cache[@(size)];
}

// Cache shaped glyphs so the alternate 1 survives. The system font can
// still vary by fractions of a pixel with tnum enabled at small sizes.
CTLineRef symbol(NSFont *font,unichar ch) {
    static NSMutableDictionary *cache=[NSMutableDictionary dictionary];
    NSNumber *key=@(int(font.pointSize)*65536+ch);
    if(!cache[key]) {
        auto attr=@{NSFontAttributeName:font, NSKernAttributeName:@0,
            (__bridge NSString *)kCTForegroundColorFromContextAttributeName:@YES};
        NSString *value=[NSString stringWithCharacters:&ch length:1];
        auto string=[[NSAttributedString alloc] initWithString:value attributes:attr];
        cache[key]=CFBridgingRelease(CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)string));
    }
    return (__bridge CTLineRef)cache[key];
}

double advance(CTLineRef glyph) {
    return CTLineGetTypographicBounds(glyph,nullptr,nullptr,nullptr);
}

// Measuring and drawing use identical cells. Signs, separators and units
// keep their natural widths. The optional context also allows layout tests.
double numberLine(NSFont *font,NSString *value,Align align,CGContextRef c=nullptr,int x=0,int y=0) {
    double cell=advance(symbol(font,'0'));
    double width=0;
    for(NSUInteger i=0;i<value.length;i++) {
        unichar ch=[value characterAtIndex:i];
        width+=(ch>='0' && ch<='9')?cell:advance(symbol(font,ch));
    }
    double offset=align*width*.5;
    if(c) {
        double pen=x-offset;
        for(NSUInteger i=0;i<value.length;i++) {
            unichar ch=[value characterAtIndex:i];
            auto glyph=symbol(font,ch);
            double w=advance(glyph);
            double slot=ch>='0' && ch<='9'?cell:w;
            CGContextSetTextPosition(c,round(pen),round(y+font.capHeight*.5));
            CTLineDraw(glyph,c);
            pen+=slot;
        }
    }
    return offset;
}

struct Canvas {
    CGContextRef c;
    void color(Color rgb) {
        double r=(rgb>>16)/255., g=((rgb>>8)&255)/255., b=(rgb&255)/255.;
        CGContextSetRGBFillColor(c,r,g,b,1);
        CGContextSetRGBStrokeColor(c,r,g,b,1);
    }
    void box(double x,double y,double w,double h,Color col,double radius=0) {
        color(col);
        CGRect rect=CGRectMake(x,y,w,h);
        if(!radius) return CGContextFillRect(c,rect);
        auto path=CGPathCreateWithRoundedRect(rect,radius,radius,nullptr);
        CGContextAddPath(c,path);
        CGContextFillPath(c);
        CGPathRelease(path);
    }
    void bar(int x,int y,int w,int h,int radius,int fill,Color track,Color active) {
        if(fill==0 || fill==w) return box(x,y,w,h,fill?active:track,radius);
        // Composite inside one rounded mask. The moving end keeps its radius
        // even at 1%, and the common left edge is antialiased only once.
        CGContextSaveGState(c);
        auto path=CGPathCreateWithRoundedRect(CGRectMake(x,y,w,h),radius,radius,nullptr);
        CGContextAddPath(c,path);
        CGPathRelease(path);
        CGContextClip(c);
        CGContextBeginTransparencyLayerWithRect(c,CGRectMake(x,y,w,h),nullptr);
        box(x,y,w,h,track);
        box(x-2*radius,y,fill+2*radius,h,active,radius);
        CGContextEndTransparencyLayer(c);
        CGContextRestoreGState(c);
    }
    void verticalBar(int x,int y,int w,int h,int radius,int fill,Color track,Color active) {
        // Reuse the horizontal clip, even for a two-pixel sliver at 1%.
        CGContextSaveGState(c);
        CGContextTranslateCTM(c,x,y+h);
        CGContextRotateCTM(c,-M_PI/2);
        bar(0,0,h,w,radius,fill,track,active);
        CGContextRestoreGState(c);
    }
    void stroke(Color col,double width,std::initializer_list<CGPoint> points) {
        color(col);
        CGContextSetLineWidth(c,width);
        CGContextAddLines(c,points.begin(),points.size());
        CGContextStrokePath(c);
    }
    void arc(double x,double y,double r,double a,double b,double width,Color col,Sweep style=Flat) {
        if(a==b) return;
        color(col);
        CGContextSetLineWidth(c,width);
        if(style==Round) CGContextSetLineCap(c,kCGLineCapRound);
        if(style==Soft) {
            arc(x,y,r,a,b,width,col,Flat);
            CGContextSetLineCap(c,kCGLineCapRound);
            const double inset=width/2-BarRadius;
            for(double angle:{a,b}) tick(x,y,angle,r-inset,r+inset,2*BarRadius,col);
            CGContextSetLineCap(c,kCGLineCapButt);
            return;
        }
        CGContextAddArc(c,x,y,r,a*rad,b*rad,a>b);
        CGContextStrokePath(c);
        CGContextSetLineCap(c,kCGLineCapButt);
    }
    // Align cap heights to the same physical row even with mixed sizes.
    void text(const char *str,int x,int y,int size,Color col,Align align=Left,bool number=false) {
        color(col);
        CGContextSetTextMatrix(c,CGAffineTransformMakeScale(1,-1));
        if(number) {
            numberLine(instrumentFont(size),@(str),align,c,x,y);
            return;
        }
        NSFont *font=[NSFont fontWithName:@"AvenirNext-DemiBold" size:size];
        if(!font) font=[NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightMedium];
        NSDictionary *attr=@{NSFontAttributeName:font, NSKernAttributeName:@0.65,
            (__bridge NSString *)kCTForegroundColorFromContextAttributeName:@YES};
        auto string=[[NSAttributedString alloc] initWithString:@(str) attributes:attr];
        auto row=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)string);
        CGRect bounds=CTLineGetBoundsWithOptions(row,kCTLineBoundsUseGlyphPathBounds);
        double anchor=CGRectGetMinX(bounds)+align*CGRectGetWidth(bounds)*.5;
        CGContextSetTextPosition(c,round(x-anchor),round(y+font.capHeight*.5));
        CTLineDraw(row,c);
        CFRelease(row);
    }
    // Two-pixel strokes centred on the icon grid, with square terminals.
    void icon(int ch,int x,int y,Color col) {
        CGContextSaveGState(c);
        CGContextTranslateCTM(c,x,y);
        if(ch==OIL || ch==PRESSURE) {
            stroke(col,2,{{-13,-5},{-8,-5},{-5,-2},{4,-2},{12,-6},{14,-3},{5,2},{3,6},{-5,6},{-13,-2},{-13,-5}});
            box(-5,-7,8,2,col); box(-2,-5,2,3,col);
            stroke(col,2,{{10,4},{12,1},{14,4},{12,6},{10,4}});
        } else if(ch==COOLANT) {
            arc(0,1,4,-60,240,2,col);
            stroke(col,2,{{-2,-2},{-2,-10},{2,-10},{2,-2}});
            for(int i=0;i<3;i++) box(3,-10+3*i,4,2,col);
            stroke(col,2,{{-13,8},{-9,6},{-5,8},{0,6},{5,8},{9,6},{13,8}});
        } else if(ch==TRANS) {
            arc(0,0,8,0,360,2,col); arc(0,0,3,0,360,2,col);
            for(int i=0;i<8;i++) { box(-2,-12,4,4,col); CGContextRotateCTM(c,M_PI/4); }
        } else if(ch==INTAKE) {
            box(-12,-5,12,2,col); arc(0,-8,4,90,-130,2,col);
            box(-12,0,20,2,col); arc(8,-3,4,90,-130,2,col);
            box(-12,5,12,2,col); arc(0,10,4,-90,110,2,col);
        } else {
            arc(0,0,11,135,405,2,col);
            stroke(col,2,{{-2,2},{6,-6}}); box(-2,-2,4,4,col,2);
        }
        CGContextRestoreGState(c);
    }

    void segment(double x,double y,double x2,double y2,double w,Color col,double opacity) {
        // Opaque interpolated colour keeps overlapping caps at the same
        // brightness as the middle of each segment.
        Color fade=0;
        for(unsigned shift:{0u,8u,16u}) {
            double base=(bg>>shift)&255, channel=(col>>shift)&255;
            fade|=unsigned(base+(channel-base)*opacity+.5)<<shift;
        }
        CGContextSetLineCap(c,kCGLineCapRound);
        stroke(fade,w,{{x,y},{x2,y2}});
        CGContextSetLineCap(c,kCGLineCapButt);

    }
    void tick(int x,int y,double a,double start,double end,double width,Color col) {
        double dx=cos(a*rad),dy=sin(a*rad);
        stroke(col,width,{{x+start*dx,y+start*dy},{x+end*dx,y+end*dy}});
    }
    void pointer(int x,int y,double angle,double radius,double length,double width,Color col) {
        CGContextSaveGState(c);
        CGContextTranslateCTM(c,x,y);
        CGContextRotateCTM(c,angle*rad);
        color(col);
        CGContextMoveToPoint(c,radius,0);
        CGContextAddLineToPoint(c,radius+length,-width/2);
        CGContextAddLineToPoint(c,radius+length,width/2);
        CGContextClosePath(c);
        CGContextFillPath(c);
        CGContextRestoreGState(c);
    }
    void scaleLabel(const char *value,int x,int y,double a,double r,Color col) {
        text(value,round(x+r*cos(a*rad)),round(y+r*sin(a*rad)),22,col,Centre,true);
    }
};
}
void checkSportDigits() {
    for(int size:{16,18,22,23,25,26,27,28,29,30,32,34,35,36,38,40,42,46,53,75,76,82,95,106,114,118,134,188}) {
        auto font=instrumentFont(size);
        auto inkWidth=[&](unichar ch) {
            return CTLineGetBoundsWithOptions(symbol(font,ch),kCTLineBoundsUseGlyphPathBounds).size.width;
        };
        assert(inkWidth('1')>=.7*inkWidth('8'));
        for(auto align:{Left,Centre,Right}) {
            double offset=numberLine(font,@"111",align);
            assert(offset==numberLine(font,@"181",align));
            assert(offset==numberLine(font,@"888",align));
            assert(numberLine(font,@"-1.1",align)==numberLine(font,@"-8.8",align));
            for(int i=0;i<10;i++)
                assert(numberLine(font,@(i).stringValue,align)==numberLine(font,@"0",align));
        }
    }
}

int sportTab(int x,int y) {
    if(y<426 || y>=Height || x<left || x>=Width-left) return -1;
    return (x-left)/tabWidth;
}

void sportFrame(uint32_t *pixels,int page,Scene scene,const snapshot &s,const sport::Trail &trail,const sport::BoostHistory &peak,const sport::InputTrace *lab) {
    auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto c=CGBitmapContextCreate(pixels,Width,Height,8,Width*4,space,kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    CGContextTranslateCTM(c,0,Height);
    CGContextScaleCTM(c,1,-1);
    CGContextSetShouldAntialias(c,true);
    CGContextSetShouldSmoothFonts(c,false);
    CGContextSetLineCap(c,kCGLineCapButt);
    CGContextSetLineJoin(c,kCGLineJoinRound);
    Canvas canvas{c};
    sport::Frame<Canvas> frame={canvas,s,settings,trail,scene==Missing,scene==Stale,peak,{}};
    if(lab) sport::LabFrame<Canvas>(frame).render(page,*lab);
    else frame.render(page);
    CGContextRelease(c);
}
}
