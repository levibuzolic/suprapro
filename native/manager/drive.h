#pragma once
#include <cstdio>
#include "canvas.h"

namespace suprapro {

// Display thread only. Record extrema of fresh dashboard samples from launch,
// independent of the five-second G trail and the rolling boost marker.
struct Drive {
    uint64_t start=0,last=0;
    bool started=false;
    gm::Value engine[CHANNELS]={};
    gm::Value lateral={},accel={},braking={},combined={},left={},right={};
    double reach[gm::Sectors]={};

    void reset(uint64_t time) {
        *this=Drive{};
        start=last=time;
        started=true;
    }
    uint64_t seconds(uint64_t now) const {
        return started && now>=start?(now-start)/1000:0;
    }
    void observe(const snapshot &s,const Trail &trail) {
        if(!started) reset(s.time);
        if(s.time<last) return;
        for(int ch:{BOOST,RPM,OIL,COOLANT,TRANS,INTAKE})
            if(s.valid&BIT(ch)) raise(engine[ch],s.value[ch]);
        // Match Vector's labels: positive x paints to screen right (L),
        // positive y paints down (acceleration). Never join unpaired axes.
        if(trail.fresh(s.time)) {
            for(unsigned i=trail.count;i>0;--i) {
                const auto &p=trail.at(i-1);
                if(p.time<last) break;
                const double g=gm::length(p.x,p.y);
                if(!__builtin_isfinite(g)) continue;
                raise(combined,g);
                raise(lateral,std::abs(p.x));
                raise(left,std::max(0.,p.x));
                raise(right,std::max(0.,-p.x));
                raise(accel,std::max(0.,p.y));
                raise(braking,std::max(0.,-p.y));
                if(g>0) {
                    auto &sector=reach[gm::sector(p.x,p.y)];
                    if(g>sector) sector=g;
                }
            }
        }
        last=s.time;
    }
private:
    static void raise(gm::Value &peak,double value) {
        if(__builtin_isfinite(value) && (!peak.valid || value>peak.value)) peak.set(value);
    }
};

inline void drawDrive(Canvas &out,const Drive &drive,uint64_t now,const Settings &opts) {
    char buf[40];
    out.text("Drive peaks",24,33,26,ink);
    out.text("Since launch",1128,34,19,muted,Right);
    const auto seconds=drive.seconds(now);
    snprintf(buf,sizeof buf,"%02u:%02u:%02u",unsigned(seconds/3600),unsigned(seconds/60%60),unsigned(seconds%60));
    out.text(drive.started?buf:"–",1256,33,25,ink,Right,true);
    for(int x:{22,438,854}) out.box(x,65,404,344,surface,PanelRadius);

    // The pressure readout uses the selected boost unit, not the oil setting.
    for(int i=0;i<2;++i) {
        const gm::Value &v=drive.engine[i?RPM:BOOST];
        const int y=98+172*i;
        out.text(i?"ENGINE SPEED":"BOOST",48,y,17,muted);
        out.text(i?"RPM":unit(opts.boost),400,y,17,muted,Right);
        snprintf(buf,sizeof buf,"%.*f",i?0:precision(opts.boost),i?v.value:pressure(v.value,opts.boost));
        out.text(v.valid?buf:"–",224,y+74,82,v.valid?(i?ink:amber):dim,Centre,true);
    }
    out.box(48,237,352,1,divider);
    out.text("TEMPERATURE",464,98,17,muted);
    out.text(opts.degreeUnit(),816,98,17,muted,Right);
    out.text("G-FORCE",880,98,17,muted);
    out.text("g",1232,98,17,muted,Right);
    const int thermal[]={OIL,COOLANT,TRANS,INTAKE};
    const char *names[]={"Engine oil","Coolant","Gearbox","Intake air"};
    const char *axis[]={"Lateral","Acceleration","Braking","Combined"};
    const gm::Value motion[]={drive.lateral,drive.accel,drive.braking,drive.combined};
    for(int i=0;i<4;++i) {
        const int y=157+i*69, ch=thermal[i];
        const auto &v=drive.engine[ch];
        for(int x:{464,880}) out.box(x,y-35,352,1,divider);
        out.icon(ch,478,y,muted);
        out.text(names[i],508,y,22,ink);
        snprintf(buf,sizeof buf,"%.0f",opts.degrees(v.value));
        out.text(v.valid?buf:"–",816,y,38,v.valid?ink:dim,Right,true);
        out.text(axis[i],880,y,22,ink);
        snprintf(buf,sizeof buf,"%.2f",motion[i].value);
        out.text(motion[i].valid?buf:"–",1232,y,38,motion[i].valid?(i==3?blue:ink):dim,Right,true);
    }
}

// Same centre and signs as Vector. Each spoke is the maximum observed total
// acceleration in a five-degree sector. Unobserved directions remain empty.
inline void drawDirection(Canvas &out,const Drive &drive) {
    out.box(21,20,401,386,surface,PanelRadius);
    out.text("DRIVE PEAKS",45,48,16,muted);
    out.text("g",398,48,17,muted,Right);
    out.box(45,68,353,1,divider);
    const int cx=221,cy=237,r=102;
    for(int i=1;i<=3;i++) out.arc(cx,cy,r*i/3,0,360,1.5,track);
    out.box(cx-r,cy,2*r,1,track);
    out.box(cx,cy-r,1,2*r,track);
    for(int k=0;k<gm::Sectors;k++) {
        const double h=std::min(1.5,drive.reach[k])*r/1.5;
        if(h<1) continue;
        const double a=k*5+2.5;
        out.tick(cx,cy,a,0,h,3,0x28506c);
        out.tick(cx,cy,a,std::max(0.,h-4),h,3.5,blue);
    }
    const auto stat=[&](int x,int y,const char *label,const gm::Value &v) {
        out.text(label,x,y-15,14,muted,Centre);
        char buf[24];
        snprintf(buf,sizeof buf,"%.2f",v.value);
        out.text(v.valid?buf:"–",x,y+10,28,v.valid?ink:dim,Centre,true);
    };
    stat(cx,102,"BRAKE",drive.braking);
    stat(cx,372,"ACCEL",drive.accel);
    stat(69,cy,"R",drive.right);
    stat(374,cy,"L",drive.left);
}

} // namespace suprapro
