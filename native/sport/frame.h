#ifndef SUPRAPRO_SPORT_FRAME_H
#define SUPRAPRO_SPORT_FRAME_H
#include "dashboard.h"
#include "value_limits.h"
#include "tire_settings.h"
#include "settings.h"
#include "trail.h"
#include "boost_history.h"

namespace sport {
typedef unsigned Color;
enum { Width=1280, Height=480 };
const Color ink=0xf4f6fa, muted=0xadb5c2, dim=0x788290, red=0xff3934,
    amber=0xffba50, blue=0x68caff, green=0x62e988;
// Keep inactive instruments visible independently of the quieter panel edges.
const Color bg=0x07080a, surface=0x0d0f12, selectedTab=0x181b20,
    divider=0x1f232a, track=0x2c3038, redZone=0x54201f;

enum { VectorX=640, VectorY=213, VectorRadius=159 };
enum LabPage { Apex, Orbit, Shift, Trace, Vector, LabCount };
enum { SportTabs=3, TabCount=SportTabs+LabCount, TabWidth=100,
       TabLeft=(Width-TabCount*TabWidth)/2, TabTop=426 };
const char *const tabNames[TabCount]={"Overview","Sprint","Grip","Apex","Orbit","Shift","Trace","Vector"};
inline int dashboardTab(int x,int y) {
    if(y<TabTop || y>=Height || x<TabLeft || x>=Width-TabLeft) return -1;
    return (x-TabLeft)/TabWidth;
}
enum Align { Left, Centre, Right };
enum { PanelRadius=14, BarHeight=10, BarRadius=3, MarkerRadius=2 };


// Interpolate the sensor reading before display rounding. Never normalise
// against the other wheels: a given temperature always has the same colour.
inline Color blend(Color a,Color b,double fraction) {
    Color result=0;
    for(unsigned shift=0;shift<=16;shift+=8) {
        double from=(a>>shift)&255, to=(b>>shift)&255;
        result|=unsigned(from+(to-from)*fraction+.5)<<shift;
    }
    return result;
}

inline Color tyreColour(const tires::Settings &limits,double celsius,bool fresh) {
    unsigned band=tires::temperatureBand(limits,fresh,celsius,true);
    if(!band) return dim;
    if(band==4) return red;
    // Match the point where the rounded Celsius readout first shows Hot.
    double warm=tires::warmStartC(limits), hot=tires::celsiusFromF(limits.hotF)-.5;
    double t=(celsius-warm)/(hot-warm);
    const Color teal=0x46e3bd, lime=0xade663;
    if(t<=-.6) return blue;
    if(t<0) return blend(blue,teal,(t+.6)/.6);
    if(t<.32) return blend(teal,green,t/.32);
    if(t<.64) return blend(green,lime,(t-.32)/.32);
    if(t<.84) return blend(lime,amber,(t-.64)/.20);
    return blend(amber,red,(t-.84)/.16);
}

// Canvas supplies the platform primitives. No Foundation, STL or heap storage.
template<class Canvas> struct Frame {
    Canvas &out;
    const snapshot &s;
    const Settings &opts;
    const Trail &trail;
    bool unavailable,stale;
    const BoostHistory &peak;
    char buf[48];

    bool missing() const { return unavailable; }
    const char *num(double v,int decimals=0) {
        if(missing()) return "–";
        snprintf(buf,sizeof buf,"%.*f",decimals,v);
        return buf;
    }
    const char *press(double psi,Pressure p) { return num(pressure(psi,p),precision(p)); }
    void panel(int x,int y,int w,int h) { out.box(x,y,w,h,surface,PanelRadius); }
    void header() {
        out.text("RPM",24,22,15,muted);
        out.text(num(s.value[RPM]),142,22,28,ink,Right,true);
        int n=missing()?0:int(s.value[RPM]*48/7000+.5);
        for(int i=0;i<48;i++) {
            Color col=i>=42?red:i>=38?amber:ink;
            out.box(166+i*21,17,17,BarHeight,i<n?col:i>=42?redZone:track,BarRadius);
        }
        out.text("7000",1256,22,18,red,Right,true);
    }
    void dial(int y=231) {
        const int x=213;
        const Pressure u=opts.boost;
        const BoostScale &scale=opts.scale;
        const BoostRange range=scale.range(u);
        const double zero=range.angle(0);
        out.arc(x,y,164,135,405,15,track,opts.sweep);
        if(scale.highMark) {
            const double highMark=range.angle(scale.highMark);
            // Align the visible ends along the same radial, accounting for
            // the different cap widths and radii of the track and outer line.
            const double cap=opts.sweep==Round?7.5:opts.sweep==Soft?BarRadius:0;
            const double degrees=57.295779513;
            const double lineCap=cap?1.5/178*degrees:0;
            out.arc(x,y,178,highMark+lineCap,405+cap/164*degrees-lineCap,3,red,cap?Round:Flat);
        }
        if(!missing()) {
            double a=range.angle(s.value[BOOST]);
            out.arc(x,y,164,zero,a,15,a>=zero?red:blue,opts.sweep);
            if(opts.sweep==Flat) out.tick(x,y,a,152,176,3,ink);
            if(peak.valid) out.pointer(x,y,range.angle(peak.psi),182,12,14,amber);
        }
        // Keep divisions round in display units. Reserve room for the exact
        // endpoint even when the configured maximum falls between divisions.
        const double minor=u==Psi?1:u==Bar?.1:10;
        const int every=scale.maximum>40 && u==Psi?10:5;
        const int first=int(range.low/minor-.5);
        for(int i=first;;i++) {
            double value=i*minor;
            bool end=value>=range.high;
            double a=range.displayAngle(value);
            bool major=i==first || end || (i%every==0 && 405-a>=22);
            if(end || 405-a>=2)
                out.tick(x,y,a,major?134:142,149,major?2.5:1.25,major?ink:dim);
            if(major) {
                snprintf(buf,sizeof buf,"%.*f",u==Bar?(end && scale.maximum!=BoostScale::DefaultMax?2:1):0,end?range.high:value);
                out.scaleLabel(buf,x,y,a,u==Bar?110:114,i<0?muted:ink);
            }
            if(end) break;
        }
        out.text("BOOST",x,y-50,16,muted,Centre);
        out.text(press(s.value[BOOST],u),x,y+4,76,ink,Centre,true);
        out.text(unit(u),x,y+57,18,muted,Centre);
        out.text(peak.valid?press(peak.psi,u):"–",x,y+119,34,amber,Centre,true);
        out.text("30 SEC PEAK",x,y+148,13,muted,Centre);
    }

    Color engineColour(int ch) const {
        const limits::Settings &lim=limits::current();
        double v=s.value[ch];
        unsigned band=5;
        if(ch==OIL || ch==COOLANT || ch==TRANS)
            band=limits::fluid(v,ch==OIL?lim.oilHotC:ch==COOLANT?lim.coolantHotC:lim.transHotC);
        if(ch==INTAKE) band=limits::intake(v,5);
        if(ch==PRESSURE) band=limits::oilPressure(v,true,v-limits::oilPressureFloor(s.value[RPM],s.value[OIL]),5);
        return missing()?dim:band==4?red:band==3?amber:band==1?blue:ink;
    }
    void engine(uint64_t valid=~uint64_t(0)) {
        panel(426,48,396,362);
        const int channels[]={OIL,COOLANT,TRANS,INTAKE,PRESSURE,AFR};
        for(int i=0;i<6;i++) {
            int ch=channels[i];
            int y=79+60*i;
            const char *names[]={"Engine oil","Coolant","Gearbox","Intake air","Oil pressure","Air–fuel ratio"};
            double v=s.value[ch];
            bool present=!missing() && (valid&BIT(ch));
            bool reference=valid==~uint64_t(0) || ((valid&BIT(RPM)) && (valid&BIT(OIL)) && s.value[RPM]>0);
            Color col=!present?dim:ch==PRESSURE && !reference?ink:engineColour(ch);
            if(i) out.box(448,y-30,352,1,divider);
            out.icon(ch,462,y,muted);
            out.text(names[i],494,y,20,muted);
            out.text(!present?"–":i==4?press(v,opts.oil):num(i<4?opts.degrees(v):v,i==5),744,y,36,col,Right,true);
            if(i<5) out.text(i<4?opts.degreeUnit():unit(opts.oil),756,y,16,muted);
        }
    }
    void tyres(uint64_t validMask=~uint64_t(0)) {
        panel(836,48,422,232);
        out.text("TYRES",860,73,15,muted);
        snprintf(buf,sizeof buf,"Pressure (%s)     Temp (%s)",unit(opts.tyres),opts.degreeUnit());
        out.text(buf,1234,73,15,muted,Right);
        out.box(860,94,374,1,divider);
        out.box(1047,113,1,148,divider);
        for(int i=0;i<4;i++) {
            int x=860+(i%2)*202,y=141+(i/2)*92;
            const char *label[]={"FL","FR","RL","RR"};
            int ch=FL_P+2*i;
            double celsius=s.value[ch+1];
            bool present=!missing() && (s.valid&BIT(ch+1));
            Color heat=tyreColour(tires::defaults(),celsius,present);
            bool valid=heat!=dim;
            if(stale) heat=dim;
            out.box(x,y-20,5,40,heat,MarkerRadius);
            out.text(label[i],x+16,y,16,muted);
            out.text(validMask&BIT(ch)?press(s.value[ch],opts.tyres):"–",x+110,y,32,ink,Right,true);
            if(valid) snprintf(buf,sizeof buf,"%.0f°",opts.degrees(celsius));
            out.text(valid?buf:"–",x+175,y,27,heat,Right,true);
        }
    }
    void pedals(int contact=-1,uint64_t valid=~uint64_t(0)) {
        panel(836,294,422,116);
        for(int i=0;i<2;i++) {
            int y=329+i*46;
            double v=s.value[PEDAL+i];
            out.text(i?"BRAKE":"ACCEL",860,y,15,muted);
            const int start=932, width=1152-start;
            if(i && !(valid&BIT(BRAKE))) {
                if(contact==1) out.box(1118,y-6,12,12,red,6);
                if(contact==0) out.arc(1124,y,6,0,360,2,muted);
                out.text(contact<0?"–":contact?"ON":"OFF",1232,y,21,contact==1?red:ink,Right);
                continue;
            }
            const bool available=valid&BIT(PEDAL+i);
            const int fill=!available?0:v>=100?width:v>0?int(v*width/100+.5):0;
            out.bar(start,y-BarHeight/2,width,BarHeight,BarRadius,fill,track,i?red:ink);
            out.text(available?num(v):"–",1211,y,27,ink,Right,true); out.text("%",1216,y,16,muted);
        }
    }
    void rangeLabel(double limit,int x,int y) {
        snprintf(buf,sizeof buf,"%.1f g",limit);
        out.text(buf,x,y,16,muted,Left,true);
    }
    void forces(int x) {
        const int y=206, radius=129;
        for(int r=radius/3;r<=radius;r+=radius/3) out.arc(x,y,r,0,360,1.5,track);
        out.box(x-radius,y,2*radius+1,1,dim); out.box(x,y-radius,1,2*radius+1,dim);
        out.text("BRAKE",x,58,14,muted,Centre);
        out.text("ACCEL",x,355,14,muted,Centre);
        out.text("R",x-radius-20,y,16,muted,Centre);
        out.text("L",x+radius+20,y,16,muted,Centre);
        const double limit=trail.range(s.time);
        rangeLabel(limit,x+92,85);
        trail.paint(out,s.time,x,y,radius,limit);
        if(trail.fresh(s.time)) {
            snprintf(buf,sizeof buf,"%.2f g",trail.peak(s.time));
            out.text(buf,x,383,25,ink,Centre,true);
            out.text("5 SEC PEAK",x,407,13,muted,Centre);
        }
    }
    void motion(bool grip) {
        panel(426,48,396,362);
        out.text(grip?"G-FORCE":"SPEED",624,90,18,muted,Centre);
        bool live=trail.fresh(s.time);
        double lat=live?trail.at(trail.count-1).x:0, lon=live?trail.at(trail.count-1).y:0;
        out.text(grip?(live?num(gm::length(lat,lon),2):"–"):num(opts.velocity(s.value[SPEED])),624,168,118,ink,Centre,true);
        out.text(grip?"g":opts.speedUnit(),624,235,24,muted,Centre);
        out.box(450,275,348,1,divider);
        out.box(624,300,1,86,divider);
        out.text(grip?"LATERAL":"ENGINE OIL",537,309,15,muted,Centre);
        out.text(grip?"LONGITUDINAL":"INTAKE AIR",711,309,15,muted,Centre);
        out.text(grip?(live?num(lat,2):"–"):num(opts.degrees(s.value[OIL])),537,351,46,
             !grip && limits::fluid(s.value[OIL],limits::current().oilHotC)==4?red:ink,Centre,true);
        out.text(grip?(live?num(lon,2):"–"):num(opts.degrees(s.value[INTAKE])),711,351,46,
             !grip && limits::intake(s.value[INTAKE],5)==4?red:ink,Centre,true);
        const char *suffix=grip?"g":opts.degreeUnit();
        out.text(suffix,537,387,16,muted,Centre);
        out.text(suffix,711,387,16,muted,Centre);
    }
    void footer(int page,bool afr) {
        const int width=TabWidth;
        out.box(0,426,Width,54,surface);
        out.box(0,426,Width,1,divider);
        for(int i=0;i<TabCount;i++) {
            int x=TabLeft+i*width;
            Color col=i==page?ink:muted;
            if(i==page) {
                out.box(x,427,width,53,selectedTab);
                out.box(x,426,width,3,red);
            }
            out.text(tabNames[i],x+width/2,453,18,col,Centre);
        }
        out.text(afr?num(s.value[AFR],1):num(opts.velocity(s.value[SPEED])),82,453,29,ink,Right,true);
        out.text(afr?"AFR":opts.speedUnit(),92,454,16,muted);
        if(stale || missing())
            out.text(missing()?"NO DATA":"STALE",148,453,17,amber);
        out.text("OUTSIDE",1157,453,15,muted,Right);
        out.text(num(opts.degrees(s.value[OUTSIDE])),1219,453,27,ink,Right,true);
        out.text(opts.degreeUnit(),1228,453,17,muted);
    }
    void render(int page) {
        out.box(0,0,Width,Height,bg);
        header();
        if(page==2) forces(213); else dial();
        if(page==0) engine(); else motion(page==2);
        if(page==1) forces(1047);
        else { tyres(); pedals(); }
        footer(page,page==1);
    }
};
}
#endif
