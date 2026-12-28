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

inline void drawDirection(Canvas &out,const Drive &drive) {
    out.box(21,20,401,386,surface,PanelRadius);
    out.text("DRIVE PEAKS",45,48,17,blue);
    out.text("g",398,48,17,muted,Right);
    const char *labels[]={"Combined","Left","Right","Braking","Acceleration"};
    const gm::Value values[]={drive.combined,drive.left,drive.right,drive.braking,drive.accel};
    for(int i=0;i<5;++i) {
        int y=102+67*i;
        out.box(45,y-34,353,1,divider);
        out.text(labels[i],45,y,22,ink);
        char buf[24];
        snprintf(buf,sizeof buf,"%.2f",values[i].value);
        out.text(values[i].valid?buf:"–",398,y,40,values[i].valid?(i?ink:blue):dim,Right,true);
    }
}

// Fill only measured five-degree sectors. Paint the grid and live trail last.
inline void drawEnvelope(Canvas &out,const Drive &drive,double limit) {
    if(!drive.combined.valid || drive.combined.value<=0) return;
    const int r=VectorRadius;
    const int extent=std::min(r,int(drive.combined.value*r/limit)+1);
    double edge[gm::Sectors],fill[gm::Sectors];
    for(int i=0;i<gm::Sectors;++i) {
        const double h=drive.reach[i]*r/limit;
        edge[i]=h*h;
        fill[i]=h>2?(h-2)*(h-2):0;
    }
    for(int y=-extent;y<extent;++y) for(int x=-extent;x<extent;++x) {
        const double d2=(x+.5)*(x+.5)+(y+.5)*(y+.5);
        if(d2>r*r) continue;
        const unsigned sector=gm::sector(x+.5,y+.5);
        if(d2<=edge[sector])
            out.pixel(VectorX+x,VectorY+y,d2>=fill[sector]?blue:0x16344c,1);
    }
}

} // namespace suprapro
