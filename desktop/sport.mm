// Host-only vector study. Coordinates are physical dashboard pixels, y down.
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#include <algorithm>
#include <cmath>
#include "dashboard.h"
#include "value_limits.h"
#include "tire_settings.h"
#include "render.h"

namespace preview {
namespace {
using Color=unsigned;
constexpr Color ink=0xf4f6fa, muted=0xadb5c2, dim=0x788290, red=0xff3934,
    amber=0xffba50, blue=0x68caff, line=0x2c3038, bg=0x07080a;
constexpr double rad=M_PI/180;
constexpr int tabWidth=178, left=(Width-3*tabWidth)/2;
enum Align { Left, Centre, Right };

struct Draw {
    CGContextRef c;
    const snapshot &s;
    Scene scene;
    double t;

    bool missing() const { return scene==Missing; }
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
    void panel(int x,int y,int w,int h) {
        box(x,y,w,h,0x14171c,14);
    }
    void stroke(Color col,double width,std::initializer_list<CGPoint> points) {
        color(col);
        CGContextSetLineWidth(c,width);
        CGContextAddLines(c,points.begin(),points.size());
        CGContextStrokePath(c);
    }
    void arc(double x,double y,double r,double a,double b,double width,Color col) {
        if(a==b) return;
        color(col);
        CGContextSetLineWidth(c,width);
        CGContextAddArc(c,x,y,r,a*rad,b*rad,a>b);
        CGContextStrokePath(c);
    }
    // Align cap heights to the same physical row even with mixed sizes.
    void text(NSString *str,int x,int y,int size,Color col,Align align=Left,bool number=false) {
        NSFont *font=[NSFont fontWithName:number?@"DINAlternate-Bold":@"AvenirNext-DemiBold" size:size];
        if(!font) font=[NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightMedium];
        NSDictionary *attr=@{NSFontAttributeName:font, NSKernAttributeName:number?@0:@0.65,
            (__bridge NSString *)kCTForegroundColorFromContextAttributeName:@YES};
        auto string=[[NSAttributedString alloc] initWithString:str attributes:attr];
        auto row=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)string);
        double w=CTLineGetTypographicBounds(row,nullptr,nullptr,nullptr);
        color(col);
        CGContextSetTextMatrix(c,CGAffineTransformMakeScale(1,-1));
        CGContextSetTextPosition(c,round(x-align*w*.5),round(y+font.capHeight*.5));
        CTLineDraw(row,c);
        CFRelease(row);
    }
    NSString *num(double v,int decimals=0) {
        return missing()?@"–":[NSString stringWithFormat:@"%.*f",decimals,v];
    }
    void header() {
        text(@"RPM",24,22,15,muted);
        text(num(s.value[RPM]),142,22,28,ink,Right,true);
        int n=missing()?0:round(s.value[RPM]*48/7000);
        for(int i=0;i<48;i++) {
            Color col=i>=42?red:i>=38?amber:ink;
            box(166+i*21,17,17,10,i<n?col:i>=42?0x54201f:line,2);
        }
        text(@"7000",1256,22,18,red,Right,true);
    }
    void dial() {
        constexpr int x=213,y=231;
        auto angle=[](double psi){ return 135+(psi+15)*6; };
        auto point=[](double a,double r)->CGPoint {
            return {x+r*cos(a*rad),y+r*sin(a*rad)};
        };
        arc(x,y,164,135,405,15,line);
        arc(x,y,178,angle(25),405,3,red);
        if(!missing()) {
            double a=angle(std::clamp(s.value[BOOST],-15.,30.));
            arc(x,y,164,angle(0),a,15,a>=225?red:blue);
            stroke(ink,3,{point(a,152),point(a,176)});
            double peak=angle(21.5);
            stroke(amber,4,{point(peak,153),point(peak,175)});
        }
        for(int i=-15;i<=30;i++) {
            double a=angle(i);
            bool major=i%5==0;
            stroke(major?ink:dim,major?2.5:1.25,{point(a,149),point(a,major?134:142)});
            if(major) {
                CGPoint p=point(a,114);
                text([NSString stringWithFormat:@"%d",i],round(p.x),round(p.y),22,
                     i<0?muted:ink,Centre,true);
            }
        }
        text(@"BOOST",x,y-50,16,muted,Centre);
        text(num(s.value[BOOST],1),x,y+4,76,ink,Centre,true);
        text(@"PSI",x,y+57,18,muted,Centre);
        text(@"PEAK",x-8,365,15,muted,Right);
        text(num(21.5,1),x+5,365,26,amber,Left,true);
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
    void engine() {
        panel(426,48,396,362);
        const auto &lim=limits::current();
        int i=0;
        for(int ch:{OIL,COOLANT,TRANS,INTAKE,PRESSURE,AFR}) {
            int y=79+60*i;
            NSString *names[]={@"Oil temp",@"Coolant",@"Gearbox",@"Intake air",@"Oil pressure",@"Air / fuel"};
            double v=s.value[ch];
            unsigned band=5;
            if(i<3) band=limits::fluid(v,i==0?lim.oilHotC:i==1?lim.coolantHotC:lim.transHotC);
            if(ch==INTAKE) band=limits::intake(v,5);
            if(ch==PRESSURE) band=limits::oilPressure(v,true,v-limits::oilPressureFloor(s.value[RPM],s.value[OIL]),5);
            Color col=missing()?dim:band==4?red:band==3?amber:band==1?blue:ink;
            if(i) box(448,y-30,352,1,line);
            icon(ch,462,y,muted);
            text(names[i],494,y,20,muted);
            text(num(v,i>=4),744,y,36,col,Right,true);
            text(i<4?@"°C":i==4?@"PSI":@"AFR",756,y+2,16,muted);
            i++;
        }
    }
    void tyres() {
        panel(836,48,422,232);
        text(@"TYRES",860,76,16,muted);
        text(@"PSI  /  °C",1234,76,15,muted,Right);
        box(860,94,374,1,line);
        box(1047,112,1,145,line);
        for(int i=0;i<4;i++) {
            int x=860+(i%2)*202,y=139+(i/2)*81;
            NSString *label[]={@"FL",@"FR",@"RL",@"RR"};
            auto ch=FL_P+2*i;
            auto band=tires::temperatureBand(tires::defaults(),!missing(),s.value[ch+1],true);
            Color heat=band==1?blue:band==4?red:band==2?0x6bddae:dim;
            box(x,y-20,5,40,heat,2);
            text(label[i],x+16,y,16,muted);
            text(num(s.value[ch],1),x+110,y,32,ink,Right,true);
            text(num(s.value[ch+1]),x+170,y,27,heat,Right,true);
        }
    }
    void pedals() {
        panel(836,294,422,116);
        for(int i=0;i<2;i++) {
            int y=329+i*46;
            double v=s.value[PEDAL+i];
            text(i?@"BRAKE":@"THROTTLE",860,y,15,muted);
            box(970,y-5,182,10,line,3);
            if(v>0) box(970,y-5,round(v*1.82),10,i?red:ink,1);
            text(num(v),1211,y,27,ink,Right,true); text(@"%",1216,y,16,muted);
        }
    }
    void forces(int x) {
        const int y=222;
        double lat=.72*sin(2*t), lon=.43*cos(t);
        for(int r:{48,96,144}) arc(x,y,r,0,360,1.5,line);
        box(x-152,y,305,1,dim); box(x,y-152,1,305,dim);
        text(@"BRAKE",x,60,14,muted,Centre);
        text(@"ACCEL",x,385,14,muted,Centre);
        text(@"R",x-169,y,16,muted,Centre);
        text(@"L",x+169,y,16,muted,Centre);
        text(@"1.0",x+9,y-109,16,dim,Left,true);
        if(missing()) return;
        double dx=x+lat*96,dy=y+lon*96;
        stroke(red,2,{{double(x),double(y)},{dx,dy}});
        arc(dx,dy,9,0,360,8,red);
        box(dx-6,dy-6,12,12,ink,6);
    }
    void motion(bool grip) {
        panel(426,48,396,362);
        text(grip?@"COMBINED G":@"SPEED",624,90,18,muted,Centre);
        double lat=.72*sin(2*t), lon=.43*cos(t);
        text(grip?num(hypot(lat,lon),2):num(s.value[SPEED]),624,168,118,ink,Centre,true);
        text(grip?@"g":@"km/h",624,239,24,muted,Centre);
        box(450,275,348,1,line);
        box(624,300,1,86,line);
        text(grip?@"LATERAL":@"OIL  °C",535,309,16,muted,Centre);
        text(grip?@"LONGITUDINAL":@"INTAKE  °C",713,309,16,muted,Centre);
        text(grip?num(lat,2):num(s.value[OIL]),535,358,46,
             !grip && scene==Hot?red:ink,Centre,true);
        text(grip?num(lon,2):num(s.value[INTAKE]),713,358,46,
             !grip && scene==Hot?red:ink,Centre,true);
    }
    void footer(int page) {
        box(0,426,Width,54,0x111318);
        box(0,426,Width,1,line);
        NSString *names[]={@"Overview",@"Sprint",@"Grip"};
        for(int i=0;i<3;i++) {
            int x=left+i*tabWidth;
            Color col=i==page?ink:muted;
            if(i==page) {
                box(x,427,tabWidth,53,0x24272d);
                box(x,426,tabWidth,3,red);
            }
            text(names[i],x+tabWidth/2,453,19,col,Centre);
        }
        text(page==1?num(s.value[AFR],1):num(s.value[SPEED]),82,453,29,ink,Right,true);
        text(page==1?@"AFR":@"km/h",92,454,16,muted);
        if(scene==Stale || missing())
            text(missing()?@"NO DATA":@"STALE",180,453,17,amber);
        text(@"OUTSIDE",1157,453,15,muted,Right);
        text(num(s.value[OUTSIDE]),1219,453,27,ink,Right,true);
        text(@"°C",1228,453,17,muted);
    }
};
}

int sportTab(int x,int y) {
    if(y<426 || y>=Height || x<left || x>=Width-left) return -1;
    return (x-left)/tabWidth;
}

void sportFrame(uint32_t *pixels,int page,Scene scene,const snapshot &s,double t) {
    auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto c=CGBitmapContextCreate(pixels,Width,Height,8,Width*4,space,kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    CGContextTranslateCTM(c,0,Height);
    CGContextScaleCTM(c,1,-1);
    CGContextSetShouldAntialias(c,true);
    CGContextSetShouldSmoothFonts(c,false);
    CGContextSetLineCap(c,kCGLineCapButt);
    CGContextSetLineJoin(c,kCGLineJoinRound);
    Draw d{c,s,scene,t};
    d.box(0,0,Width,Height,bg);
    d.header();
    if(page==2) d.forces(213); else d.dial();
    if(page==0) d.engine(); else d.motion(page==2);
    if(page==1) d.forces(1047);
    else { d.tyres(); d.pedals(); }
    d.footer(page);
    CGContextRelease(c);
}
}
