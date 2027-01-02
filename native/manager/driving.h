#pragma once
#include <cstdio>
#include "canvas.h"
#include "live_lab.h"
#include "feeds.h"
#include "telemetry.h"
#include "tyres.h"

namespace suprapro {

// Display thread only. A stint is independent of recording, the session
// counters and the rolling boost peak. Changing pages never starts a clock.
struct TrackStint {
    struct Peak {
        bool valid=false;
        double celsius=0;
        uint64_t sent=0;
    };
    Peak oil,coolant;
    bool active=false,started=false,interrupted=false;
    uint64_t begin=0,last=0;

    void start(uint64_t now) {
        if(active) return;
        *this=TrackStint{};
        begin=last=now;
        active=started=true;
    }
    void end(uint64_t now) {
        if(!active) return;
        if(now<last) interrupted=true;
        else last=now;
        active=false;
    }
    uint64_t seconds(uint64_t now) const {
        return ((active && now>last?now:last)-begin)/1000;
    }
    void observe(const View &v) {
        if(!active) return;
        const uint64_t now=v.s.time;
        if(now<last) { end(now); return; }
        last=now;
        for(unsigned ch:{OIL,COOLANT}) {
            Peak &peak=ch==OIL?oil:coolant;
            const uint64_t sent=v.info.at[ch];
            const bool fresh=(v.s.valid&BIT(ch)) && sent>=begin && sent<=now && now-sent<=lifetime(ch);
            const uint64_t previous=peak.valid?peak.sent:begin;
            const uint64_t next=fresh?sent:now;
            if(next>previous && next-previous>lifetime(ch)) interrupted=true;
            if(!fresh || (peak.valid && sent<=peak.sent)) continue;
            if(!peak.valid || v.s.value[ch]>peak.celsius) peak.celsius=v.s.value[ch];
            peak.valid=true;
            peak.sent=sent;
        }
    }
};

namespace driving {
// The sweep is a scale, not a warning limit. Compare using the selected
// display units because the standard bar and kPa endpoints are rounded.
inline const char *boostOverflow(const snapshot &s,const Settings &opts) {
    if(!(s.valid&BIT(BOOST))) return nullptr;
    const BoostRange range=opts.scale.range(opts.boost);
    const double value=pressure(s.value[BOOST],opts.boost);
    return value<range.low?"BELOW SCALE":value>range.high?"ABOVE SCALE":nullptr;
}

inline const char *corner(unsigned i) {
    static const char *const names[]={"FL","FR","RL","RR"};
    return names[i];
}

// Wheel pressure and temperature report independently. A held pressure
// must not make a new temperature look old or renew its own expiry.
struct Wheels {
    const snapshot &s;
    const Settings &opts;
    const Tyres &tyres;
    bool held(unsigned id) const {
        return tyres.available(s.time,id) && !tyres.fresh(s.time,id);
    }
    const char *state(char (&buf)[24]) const {
        if(held(Tyres::Pressure) || held(Tyres::Temperature)) {
            // Oldest required report, excluding persistent CDS unit settings.
            uint64_t age=tyres.age(s.time,Tyres::Status);
            if(!tyres.usingCdsUnits(s.time)) age=std::max(age,tyres.age(s.time,Tyres::Units));
            for(unsigned id:{Tyres::Pressure,Tyres::Temperature})
                if(held(id)) age=std::max(age,tyres.age(s.time,id));
            snprintf(buf,sizeof buf,"HELD %u s",unsigned(age/1000));
            return buf;
        }
        if(!(s.valid&WHEEL_BITS))
            return tyres.count(Tyres::Pressure) || tyres.count(Tyres::Temperature)?"UNAVAILABLE":"WAITING";
        return (s.valid&WHEEL_BITS)==WHEEL_BITS?"":"PARTIAL";
    }
    void pair(Canvas &out,unsigned i,int x,int y,bool compact) const {
        const unsigned p=FL_P+2*i,t=p+1;
        char buf[24];
        const bool pressureOK=s.valid&BIT(p),temperatureOK=s.valid&BIT(t);
        const bool oldP=held(Tyres::Pressure),oldT=held(Tyres::Temperature);
        const Align align=compact?Right:Centre;
        snprintf(buf,sizeof buf,"%.*f",precision(opts.tyres),pressure(s.value[p],opts.tyres));
        out.text(pressureOK?buf:"–",x,y,compact?30:53,!pressureOK?dim:oldP?muted:ink,align,true);
        snprintf(buf,sizeof buf,"%.0f°",opts.degrees(s.value[t]));
        out.text(temperatureOK?buf:"–",x+(compact?72:0),y+(compact?0:45),compact?25:28,
                 !temperatureOK?dim:oldT?muted:blue,align,true);
    }
    void panel(Canvas &out) const {
        out.box(398,18,484,390,surface,PanelRadius);
        out.text("TYRES",422,50,20,muted);
        char buf[24];
        out.text(state(buf),640,50,18,(s.valid&WHEEL_BITS)?amber:muted,Centre);
        snprintf(buf,sizeof buf,"%s  /  %s",unit(opts.tyres),opts.degreeUnit());
        out.text(buf,858,50,20,muted,Right);
        out.box(422,80,436,1,divider);
        out.box(638,166,4,150,track);
        out.line(631,104,640,95,2.5,muted);
        out.line(640,95,649,104,2.5,muted);
        for(unsigned i=0;i<4;++i) {
            const int x=i%2?791:489,y=i<2?166:316;
            if(!(i%2)) out.box(591,y-2,98,4,track);
            const bool present=s.valid&BIT(FL_P+2*i);
            out.box(i%2?678:580,y-37,22,74,!present?track:held(Tyres::Pressure)?dim:muted,6);
            out.text(corner(i),x,y-45,17,muted,Centre);
            pair(out,i,x,y,false);
        }
    }
    void row(Canvas &out) const {
        char buf[24];
        const char *status=state(buf);
        out.text(*status?status:"TYRES",46,349,*status?16:18,*status?amber:muted);
        snprintf(buf,sizeof buf,"%s / %s",unit(opts.tyres),opts.degreeUnit());
        out.text(buf,46,379,17,muted);
        for(unsigned i=0;i<4;++i) {
            int x=174+208*i;
            out.box(x-12,336,1,54,divider);
            out.text(corner(i),x+4,363,17,muted);
            pair(out,i,x+111,363,true);
        }
    }
};

struct Gauges {
    Canvas &out;
    const snapshot &s;
    const Settings &opts;
    char buf[32];
    const PanelHistory *history;
    void bars(unsigned ch,int x,int bottom,int width,int height) {
        if(history) history->paint(out,ch,x,bottom,width,height);
    }

    bool present(unsigned ch) const { return s.valid&BIT(ch); }
    const char *number(unsigned ch,double value,int decimals=0) {
        if(!present(ch)) return "–";
        snprintf(buf,sizeof buf,"%.*f",decimals,value);
        return buf;
    }
    // No unverified temperature thresholds or calculated pressure floor.
    Color colour(unsigned ch) const { return present(ch)?ink:dim; }
    bool rpmOverflow() const { return present(RPM) && s.value[RPM]>7000; }
    void tile(int x,int y,const char *title,unsigned ch) {
        out.box(x,y,362,188,surface,PanelRadius);
        bars(ch,x+12,y+176,338,120);
        out.text(title,x+24,y+33,20,muted);
        out.text(opts.degreeUnit(),x+338,y+33,20,muted,Right);
        const int size=ch==OIL || ch==COOLANT?114:95;
        out.text(number(ch,opts.degrees(s.value[ch])),x+338,y+164-int(.35*size),size,colour(ch),Right,true);
    }
    void rpm(int x,int y,int width,int count) {
        const double step=double(width+4)/count;
        int active=present(RPM)?int(s.value[RPM]*count/7000+.5):0;
        for(int i=0;i<count;++i)
            out.box(x+i*step,y,step-4,14,i<active?ink:track,2);
    }
    void mainValue(int x,const char *name,unsigned ch,const TrackStint::Peak *peak) {
        out.box(x,70,404,234,surface,PanelRadius);
        bars(ch,x+12,256,380,128);
        out.text(name,x+24,105,21,muted);
        const bool oilPressure=ch==PRESSURE;
        out.text(oilPressure?unit(opts.oil):opts.degreeUnit(),x+380,105,21,muted,Right);
        const double value=oilPressure?pressure(s.value[ch],opts.oil):opts.degrees(s.value[ch]);
        const char *n=number(ch,value,oilPressure?precision(opts.oil):0);
        out.text(n,x+380,200,134,colour(ch),Right,true);
        if(peak) {
            if(peak->valid) snprintf(buf,sizeof buf,"STINT PEAK  %.0f°",opts.degrees(peak->celsius));
            out.text(peak->valid?buf:"STINT PEAK  –",x+24,274,18,peak->valid?blue:muted);
        }
        if(!present(ch)) out.text("NO READING",x+380,274,18,amber,Right);
    }
};
} // namespace driving

#include "track_layout.h"
#include "road_layout.h"

inline void drawDailyTiles(Canvas &out,const View &view,const Settings &opts,const Tyres &tyres,const PanelHistory *history=nullptr) {
    driving::Gauges g={out,view.s,opts,{},history};
    g.tile(22,18,"ENGINE OIL",OIL);
    g.tile(22,220,"COOLANT",COOLANT);
    driving::Wheels{view.s,opts,tyres}.panel(out);
    g.tile(896,18,"INTAKE AIR",INTAKE);
    g.tile(896,220,"OUTSIDE",OUTSIDE);
}

inline void drawSportTiles(Canvas &out,const View &view,const Settings &opts,const Feeds &feeds,const PanelHistory *history=nullptr) {
    const snapshot &s=view.s;
    Frame<Canvas> f={out,s,opts,feeds.trail,false,false,view.peak,{}};
    sportHeader(f);
    driving::Gauges g={out,s,opts,{},history};
    f.panel(426,48,410,174);
    g.bars(PRESSURE,438,210,386,105);
    out.text("OIL PRESSURE",450,80,20,muted);
    out.text(unit(opts.oil),812,80,20,muted,Right);
    out.text(g.number(PRESSURE,pressure(s.value[PRESSURE],opts.oil),precision(opts.oil)),
             812,162,95,g.colour(PRESSURE),Right,true);
    f.panel(426,236,410,174);
    out.text("ACCEL",450,284,18,muted);
    const int fill=g.present(PEDAL)?int(1.84*s.value[PEDAL]+.5):0;
    out.bar(534,279,184,10,3,fill,track,blue);
    char buf[16];
    snprintf(buf,sizeof buf,"%.0f%%",s.value[PEDAL]);
    out.text(g.present(PEDAL)?buf:"–",812,284,30,g.colour(PEDAL),Right,true);
    out.box(450,323,362,1,divider);
    out.text("BRAKE SWITCH",450,362,18,muted);
    const int brake=feeds.brake(s.time);
    out.text(brake<0?"–":brake?"ON":"OFF",812,362,28,brake<0?dim:brake?amber:ink,Right);
    f.panel(850,48,408,174);
    g.bars(INTAKE,862,210,384,105);
    out.text("INTAKE AIR",874,80,20,muted);
    out.text(opts.degreeUnit(),1234,80,20,muted,Right);
    out.text(g.number(INTAKE,opts.degrees(s.value[INTAKE])),1234,162,95,g.colour(INTAKE),Right,true);
    f.panel(850,236,408,174);
    g.bars(AFR,862,398,384,105);
    out.text("AIR–FUEL RATIO",874,268,20,muted);
    out.text(g.number(AFR,s.value[AFR],1),1234,350,95,g.colour(AFR),Right,true);
}

inline void drawTrackTiles(Canvas &out,const View &view,const Settings &opts,const Tyres &tyres,
                      const TrackStint &stint,bool pit,const PanelHistory *history=nullptr) {
    const snapshot &s=view.s;
    driving::Gauges g={out,s,opts,{},history};
    if(pit) {
        out.text("PIT REVIEW",24,36,25,blue);
        out.text(stint.interrupted?"GAPS IN STINT DATA":"STATIONARY",1256,36,18,stint.interrupted?amber:muted,Right);
    } else {
        out.text("RPM",24,36,19,muted);
        out.text(g.number(RPM,s.value[RPM]),154,36,30,g.present(RPM)?ink:dim,Right,true);
        g.rpm(178,29,990,48);
        out.text(g.rpmOverflow()?"7000+":"7000",1256,36,19,muted,Right,true);
    }
    g.mainValue(22,"ENGINE OIL",OIL,pit?&stint.oil:nullptr);
    g.mainValue(438,"OIL PRESSURE",PRESSURE,nullptr);
    g.mainValue(854,"COOLANT",COOLANT,pit?&stint.coolant:nullptr);
    out.box(22,318,1236,90,surface,PanelRadius);
    if(pit) {
        driving::Wheels{view.s,opts,tyres}.row(out);
        out.box(994,336,1,54,divider);
    } else {
        out.text("INTAKE AIR",46,363,20,muted);
        out.text(g.number(INTAKE,opts.degrees(s.value[INTAKE])),332,363,46,g.colour(INTAKE),Right,true);
        out.text(opts.degreeUnit(),348,363,20,muted);
        out.box(426,337,1,52,divider);
        const uint64_t needed=BIT(RPM)|BIT(PRESSURE)|BIT(OIL)|BIT(COOLANT)|BIT(INTAKE);
        const bool complete=(s.valid&needed)==needed;
        const char *status=!complete?"INCOMPLETE DATA":stint.interrupted?"GAPS IN STINT DATA":
                           stint.active?"STINT ACTIVE":"CLOSED COURSE";
        out.text(status,640,363,20,!complete || stint.interrupted?amber:muted,Centre);
        out.box(854,337,1,52,divider);
    }
    out.text(!stint.started || stint.active?"STINT":pit?"LAST":"LAST STINT",pit?1018:878,363,pit?18:20,muted);
    char buf[32];
    const uint64_t t=stint.seconds(s.time);
    snprintf(buf,sizeof buf,"%02u:%02u:%02u",unsigned(t/3600),unsigned(t/60%60),unsigned(t%60));
    out.text(!stint.started?"–":t>=360000?"99:59:59+":buf,1234,363,30,stint.started?ink:dim,Right,true);
}
} // namespace suprapro
