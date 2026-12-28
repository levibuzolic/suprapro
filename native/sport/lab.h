#ifndef SUPRAPRO_SPORT_LAB_H
#define SUPRAPRO_SPORT_LAB_H
#include "frame.h"

namespace sport {
// Uniform, oldest-first samples. The simulator supplies one contiguous
// window ending at the live reading. Never draw across a gap or stale input.
struct InputTrace {
    enum { Duration=8000, Interval=50, Steps=Duration/Interval };
    struct Sample { double boost,pedal,brake; };
    Sample samples[Steps+1];
};

template<class Canvas> struct LabFrame {
    Frame<Canvas> &f;
    Canvas &out;
    const snapshot &s;
    const Settings &opts;
    // The simulator supplies a complete frame or an explicit global state.
    // In the car, a missing signal must affect only the instrument using it.
    const uint8_t *traceMask;
    int brakeContact;
    explicit LabFrame(Frame<Canvas> &frame,const uint8_t *mask=0,int contact=-1)
        :f(frame),out(f.out),s(f.s),opts(f.opts),traceMask(mask),brakeContact(contact) {}
    bool available(int ch) const { return !f.missing() && (!traceMask || (s.valid&BIT(ch))); }
    const char *contactText() const { return brakeContact<0?"–":brakeContact?"ON":"OFF"; }
    void contactLamp(int x,int y,int radius) {
        if(brakeContact<0) return;
        if(brakeContact) out.box(x-radius,y-radius,2*radius,2*radius,red,radius);
        else out.arc(x,y,radius-1,0,360,2,dim);
    }

    void speed(int x,int y,int size,int unitY) {
        out.text(available(SPEED)?f.num(opts.velocity(s.value[SPEED])):"–",x,y,size,ink,Centre,true);
        out.text(opts.speedUnit(),x,unitY,21,muted,Centre);
    }
    void temperature(int ch,const char *label,int x,int y) {
        int title=x+(ch==OIL?18:-5);
        out.icon(ch,title-13,y-26,muted);
        out.text(label,title+12,y-26,15,muted);
        out.text(available(ch)?f.num(opts.degrees(s.value[ch])):"–",x+49,y+19,46,available(ch)?f.engineColour(ch):dim,Right,true);
        out.text(opts.degreeUnit(),x+59,y+23,17,muted);
    }
    void peakBoost(int x,int y) {
        out.text("30 SEC PEAK",x,y,15,muted);
        out.text(f.peak.valid?f.press(f.peak.psi,opts.boost):"–",x+286,y,30,amber,Right,true);
        out.text(unit(opts.boost),x+328,y+1,16,muted,Right);
    }
    void wheels(int cx,int firstY,int spacing,int offset,bool large) {
        // The front pair sits at the top. Keep temperature attached to
        // both its degree sign and a physical corner on the diagram.
        int half=large?53:34, w=large?26:18, h=large?56:40;
        out.box(cx-2,firstY,4,spacing,track,2);
        for(int i=0;i<4;i++) {
            int side=i%2?1:-1, y=firstY+spacing*(i/2), x=cx+side*offset;
            if(i%2==0) out.box(cx-half,y-2,2*half,4,track,2);
            int ch=FL_P+2*i;
            double c=s.value[ch+1];
            bool valid=!f.missing() && (s.valid&BIT(ch+1));
            Color heat=tyreColour(tires::defaults(),c,valid && !f.stale);
            out.box(cx+half*side-w/2,y-h/2,w,h,heat,large?7:5);
            if(large) {
                const char *corner[]={"FL","FR","RL","RR"};
                out.text(corner[i],x,y-46,15,muted,Centre);
            }
            bool pressureValid=!f.missing() && (s.valid&BIT(ch));
            out.text(pressureValid?f.press(s.value[ch],opts.tyres):"–",x,y-10,large?40:34,ink,Centre,true);
            char temp[16];
            snprintf(temp,sizeof temp,"%.0f°",opts.degrees(c));
            out.text(valid?temp:"–",x,y+(large?31:23),large?29:22,heat,Centre,true);
        }
    }
    void wheelHeader(int x,int y,int width) {
        out.text("TYRES",x,y,16,muted);
        char units[24];
        snprintf(units,sizeof units,"%s   /   %s",unit(opts.tyres),opts.degreeUnit());
        out.text(units,x+width,y,16,muted,Right);
        out.box(x,y+23,width,1,divider);
    }

    // Turn the earlier instrument sketch into a live hybrid page.
    void apex() {
        bool saved=f.unavailable;
        f.unavailable=!available(BOOST);
        f.dial(211);
        f.unavailable=saved;
        f.panel(426,16,396,394);
        out.text("RPM",452,53,16,muted);
        out.text(available(RPM)?f.num(s.value[RPM]):"–",796,53,30,ink,Right,true);
        int n=!available(RPM)?0:int(s.value[RPM]*25/7000+.5);
        for(int i=0;i<25;i++) {
            Color lit=i<19?ink:i<22?amber:red;
            out.box(451+i*14,81,10,12,i<n?lit:i<22?track:redZone,BarRadius);
        }
        speed(624,177,134,253);
        out.box(450,287,348,1,divider);
        out.box(624,310,1,77,divider);
        temperature(OIL,"OIL",512,348);
        temperature(COOLANT,"COOLANT",686,348);
        f.panel(836,16,422,264);
        if(traceMask) {
            const int channels[]={PRESSURE,INTAKE,TRANS};
            const char *labels[]={"Oil pressure","Intake air","Gearbox"};
            for(int i=0;i<3;++i) {
                int ch=channels[i],y=60+i*88;
                if(i) out.box(860,y-44,374,1,divider);
                out.icon(ch,874,y,muted);
                out.text(labels[i],904,y,20,muted);
                const char *v=!available(ch)?"–":i?f.num(opts.degrees(s.value[ch])):f.press(s.value[ch],opts.oil);
                out.text(v,1170,y,40,ink,Right,true);
                out.text(i?opts.degreeUnit():unit(opts.oil),1183,y,17,muted);
            }
        } else {
            wheelHeader(860,47,374);
            wheels(1047,121,106,119,false);
        }
        if(traceMask) f.pedals(brakeContact,s.valid);
        else f.pedals();
    }

    // A single focal point for speed and RPM. The outer graduations
    // represent 200 RPM each, with a live edge tick at the exact value.
    void tach() {
        const int cx=640,cy=219;
        out.arc(cx,cy,181,135,405,10,track,Soft);
        out.arc(cx,cy,181,375,405,10,redZone,Soft);
        if(available(RPM)) {
            double a=135+270*s.value[RPM]/7000;
            if(a<135) a=135;
            if(a>405) a=405;
            out.arc(cx,cy,181,135,a,10,a>=375?red:blue,Soft);
            out.tick(cx,cy,a,171,193,3,ink);
        }
        for(int i=0;i<=35;i++) {
            double a=135+270.*i/35;
            bool major=i%5==0;
            out.tick(cx,cy,a,major?150:158,168,major?3:1.5,i>=31?red:major?ink:dim);
            if(major) {
                char label[2]={char('0'+i/5),0};
                out.scaleLabel(label,cx,cy,a,131,i==35?red:muted);
            }
        }
        out.text("× 1000",cx,122,15,dim,Centre,true);
        speed(cx,193,106,257);
        out.text(available(RPM)?f.num(s.value[RPM]):"–",cx,323,38,ink,Centre,true);
        out.text("RPM",cx,361,16,muted,Centre);
    }
    void orbit() {
        tach();
        out.text("BOOST",48,57,17,muted);
        out.text(unit(opts.boost),375,57,17,muted,Right);
        out.text(available(BOOST)?f.press(s.value[BOOST],opts.boost):"–",211,133,82,ink,Centre,true);
        const BoostScale &scale=opts.scale;
        const BoostRange range=scale.range(opts.boost);
        double zero=range.angle(0);
        int start=48+int((zero-135)*328/270);
        int end=available(BOOST)?48+int((range.angle(s.value[BOOST])-135)*328/270):start;
        out.box(48,190,328,10,track,BarRadius);
        if(start!=end) {
            int w=end>start?end-start:start-end;
            out.box(end>start?start:end,190,w,10,end>start?blue:ink,w<6?w*.5:BarRadius);
        }
        out.box(start-1,185,2,20,ink);
        if(scale.highMark) out.box(48+(range.angle(scale.highMark)-135)*328/270,186,2,18,red);
        if(f.peak.valid) out.pointer(48+int((range.angle(f.peak.psi)-135)*328/270),185,-90,0,10,12,amber);
        peakBoost(48,239);
        out.box(48,279,328,1,divider);
        temperature(OIL,"OIL",97,343);
        temperature(COOLANT,"COOLANT",263,343);

        const int cx=1068,cy=132;
        for(int i=1;i<=3;i++) out.arc(cx,cy,i*32,0,360,1.5,track);
        out.box(cx-96,cy,192,1,dim); out.box(cx,cy-96,1,192,dim);
        out.text("R",cx-117,cy,15,muted,Centre);
        out.text("L",cx+117,cy,15,muted,Centre);
        const double limit=f.trail.range(s.time);
        f.rangeLabel(limit,cx+83,49);
        f.trail.paint(out,s.time,cx,cy,96,limit);
        out.text("5 SEC PEAK",cx-5,251,15,muted,Right);
        out.text(f.trail.fresh(s.time)?f.num(f.trail.peak(s.time),2):"–",cx+63,251,26,ink,Right,true);
        out.text("g",cx+71,251,17,muted);
        out.box(904,279,328,1,divider);
        for(int i=0;i<2;i++) {
            int y=319+51*i;
            out.text(i?"BRAKE":"ACCEL",904,y,15,muted);
            if(i && traceMask) {
                contactLamp(1137,y,8);
                out.text(contactText(),1232,y,27,ink,Right);
                continue;
            }
            double v=available(PEDAL+i)?s.value[PEDAL+i]:0;
            out.bar(974,y-5,172,10,BarRadius,int(172*v/100+.5),track,i?red:blue);
            out.text(available(PEDAL+i)?f.num(v):"–",1211,y,27,ink,Right,true);
            out.text("%",1216,y,16,muted);
        }
    }

    void lights() {
        const int count=16;
        int lit=!available(RPM)?0:int(s.value[RPM]*count/7000+.5);
        for(int i=0;i<count;i++) {
            int x=640+(2*i-count+1)*24;
            Color col=i<9?green:i<13?amber:red;
            out.box(x-17,23,34,34,blend(bg,col,i<lit?.22:.06),17);
            out.box(x-12,28,24,24,i<lit?col:blend(bg,col,.23),12);
        }
    }
    void shift() {
        lights();
        out.box(40,39,176,2,divider);
        out.box(1064,39,176,2,divider);
        speed(640,211,188,326);
        for(int i=0;i<2;i++) {
            int x=i?871:409;
            out.text(i?"ACCEL":"BRAKE",x,100,16,muted,Centre);
            if(!i && traceMask) {
                contactLamp(x,237,18);
                out.text(contactText(),x,376,27,ink,Centre);
                continue;
            }
            bool valid=available(i?PEDAL:BRAKE);
            double v=valid?s.value[i?PEDAL:BRAKE]:0;
            Color col=i?green:red;
            int fill=int(v*2.1+.5);
            out.verticalBar(x-13,132,26,210,5,fill,track,col);
            char percent[12];
            snprintf(percent,sizeof percent,"%.0f%%",v);
            out.text(valid?percent:"–",x,376,27,ink,Centre,true);
        }
        const int channels[]={RPM,BOOST,OIL,COOLANT};
        const char *names[]={"RPM","BOOST","ENGINE OIL","COOLANT"};
        for(int i=0;i<4;i++) {
            int x=i<2?185:1095, y=i%2?315:151, ch=channels[i];
            f.panel(x-151,y-76,302,152);
            out.text(names[i],x-125,y-41,16,muted);
            if(i) out.text(i==1?unit(opts.boost):opts.degreeUnit(),x+125,y-41,16,muted,Right);
            const char *value=!available(ch)?"–":i==0?f.num(s.value[ch]):i==1?f.press(s.value[ch],opts.boost):f.num(opts.degrees(s.value[ch]));
            out.text(value,x,y+19,75,i<2?ink:!available(ch)?dim:f.engineColour(ch),Centre,true);
        }
    }

    struct Axis {
        double low,high;
        double level(double value) const { return (value-low)/(high-low); }
    };
    double traceValue(const InputTrace::Sample &point,int row) const {
        if(!row) return pressure(point.boost,opts.boost);
        return row==1?point.pedal:point.brake;
    }
    Axis traceAxis(const InputTrace &history,int row,int ch) const {
        // Round outwards in the displayed unit. Anchor at zero and keep a
        // useful minimum span so noise near rest cannot fill the plot.
        const double step=row?10:opts.boost==Bar?.2:opts.boost==KPa?20:2;
        Axis axis={0,0};
        if(traceMask && row==2) { axis.high=1; return axis; }
        if(!f.stale && !f.missing()) for(int i=0;i<=InputTrace::Steps;i++) {
            if(traceMask && !(traceMask[i]&BIT(ch))) continue;
            const double v=traceValue(history.samples[i],row);
            if(v<axis.low) axis.low=v;
            if(v>axis.high) axis.high=v;
        }
        int below=int(-axis.low/step),above=int(axis.high/step);
        if(-below*step>axis.low) ++below;
        if(above*step<axis.high) ++above;
        if(!below && !above) above=1;
        axis.low=below?-below*step:0;
        axis.high=above*step;
        return axis;
    }
    void trace(const InputTrace &history) {
        speed(153,134,114,200);
        out.text("RPM",45,49,16,muted);
        out.text(available(RPM)?f.num(s.value[RPM]):"–",261,49,30,ink,Right,true);
        int n=!available(RPM)?0:int(s.value[RPM]*18/7000+.5);
        for(int i=0;i<18;i++) {
            Color lit=i<14?ink:i<16?amber:red;
            out.box(46+i*12,239,9,10,i<n?lit:track,BarRadius);
        }
        out.box(45,280,216,1,divider);
        out.text("30 SEC PEAK",153,310,15,muted,Centre);
        out.text(f.peak.valid?f.press(f.peak.psi,opts.boost):"–",153,351,42,amber,Centre,true);
        out.text(unit(opts.boost),153,388,16,muted,Centre);

        const int left=355, width=687, right=left+width, height=84;
        const Color colors[]={blue,green,red};
        const char *names[]={"BOOST","ACCEL","BRAKE"};
        for(int row=0;row<3;row++) {
            int y=37+123*row;
            Color col=colors[row];
            out.box(left,y,width,height,surface);
            for(int j=0;j<=8;j++) out.box(left+width*j/8,y,1,height,j%2?divider:track);
            out.box(left,y+height,width,1,track);
            const bool binary=traceMask && row==2;
            const int ch=row==0?BOOST:row==1?PEDAL:BRAKE;
            const Axis axis=traceAxis(history,row,ch);
            const int decimals=!row && opts.boost==Bar?1:0;
            out.text(binary?"ON":f.num(axis.high,decimals),left-12,y+5,16,muted,Right,true);
            out.text(binary?"OFF":f.num(axis.low,decimals),left-12,y+height-5,16,muted,Right,true);
            if(!row) {
                if(axis.low<0 && axis.high>0)
                    out.box(left,y+height*(1-axis.level(0)),width,1,dim);
                const double mark=pressure(opts.scale.highMark,opts.boost);
                if(mark>0 && mark<=axis.high)
                    out.box(left,y+height*(1-axis.level(mark)),width,1,red);
            }
            const bool valid=binary?brakeContact>=0:available(ch);
            out.text(binary?"BRAKE SWITCH":names[row],1083,y+13,16,f.stale||!valid?muted:col);
            if(binary) {
                contactLamp(1093,y+59,10);
                out.text(contactText(),1240,y+59,30,ink,Right);
            } else {
                out.text(row==0?unit(opts.boost):"%",1240,y+13,16,muted,Right);
                const char *value=!valid?"–":row==0?f.press(s.value[BOOST],opts.boost):f.num(s.value[ch]);
                out.text(value,1240,y+59,53,ink,Right,true);
            }
            if(f.stale || f.missing()) continue;
            // Discontinuities are independent per row. Leave older readings
            // on the graph when the current value expires, but hide NOW.
            double py=0;
            bool connected=false;
            for(int i=0;i<=InputTrace::Steps;i++) {
                if(traceMask && !(traceMask[i]&BIT(ch))) {
                    connected=false;
                    continue;
                }
                double x=left+double(i)*width/InputTrace::Steps;
                const double level=axis.level(traceValue(history.samples[i],row));
                double next=y+.5+height*(1-(binary?.1+.8*level:level));
                if(connected) {
                    double alpha=.35+.65*i/InputTrace::Steps;
                    out.segment(x-double(width)/InputTrace::Steps,py,x,binary?py:next,3,col,alpha);
                    if(binary && py!=next) out.segment(x,py,x,next,3,col,alpha);
                }
                py=next;
                connected=true;
            }
            if(!connected || !valid) continue;
            out.arc(right,py,5,0,360,4,col);
            out.box(right-3,py-3,6,6,ink,3);
        }
        const char *times[]={"−8 s","−6 s","−4 s","−2 s","NOW"};
        for(int i=0;i<=4;i++)
            out.text(times[i],left+width*i/4,398,16,muted,Centre,i<4);
    }

    void vector(double drivePeak=0) {
        // The live renderer supplies numeric drive peaks in this panel.
        if(!traceMask) {
            f.panel(21,20,401,386);
            wheelHeader(48,51,347);
            wheels(221,165,154,130,true);
        }

        const int cx=VectorX,cy=VectorY,r=VectorRadius;
        for(int i=1;i<=3;i++) out.arc(cx,cy,r*i/3,0,360,1.5,i==3?dim:track);
        for(int i=0;i<60;i++) out.tick(cx,cy,i*6,r-3,r+(i%5?1:7),i%5?1:2,i%5?track:muted);
        out.box(cx-r,cy,2*r,1,dim); out.box(cx,cy-r,1,2*r,dim);
        out.text("BRAKE",cx,26,15,muted,Centre);
        out.text("ACCEL",cx,400,15,muted,Centre);
        out.text("R",cx-187,cy,17,muted,Centre);
        out.text("L",cx+187,cy,17,muted,Centre);
        const double limit=f.trail.range(s.time,drivePeak);
        f.rangeLabel(limit,cx+112,63);
        f.trail.paint(out,s.time,cx,cy,r,limit);

        speed(1057,81,95,141);
        bool live=f.trail.fresh(s.time);
        const char *names[]={"LATERAL","LONGITUDINAL","5 SEC PEAK"};
        for(int i=0;i<3;i++) {
            int y=185+i*92;
            double g=0;
            if(live) {
                const Trail::Sample &point=f.trail.at(f.trail.count-1);
                g=i==0?point.x:i==1?point.y:f.trail.peak(s.time);
            }
            out.text(names[i],886,y,16,muted);
            out.text(live?f.num(g,2):"–",1203,y,35,i==2?amber:ink,Right,true);
            out.text("g",1216,y,19,muted);
            if(i==2) break;
            // Keep the signed axis labels consistent with the trail.
            out.text(i?"BRAKE":"R",886,y+51,13,dim);
            out.text(i?"ACCEL":"L",1226,y+51,13,dim,Right);
            int extent=int(170*g/limit);
            out.box(886,y+30,340,7,track,3);
            if(extent) out.box(1056+(extent<0?extent:0),y+30,extent<0?-extent:extent,7,ink,3);
            out.box(1055,y+27,2,13,muted);
        }
    }

    void instruments(int page,const InputTrace &history) {
        switch(page) {
        case Apex: apex(); break;
        case Orbit: orbit(); break;
        case Shift: shift(); break;
        case Trace: trace(history); break;
        case Vector: vector(); break;
        }
    }
    void render(int page,const InputTrace &history) {
        out.box(0,0,Width,Height,bg);
        instruments(page,history);
        f.footer(SportTabs+page,true);
    }
};
}
#endif
