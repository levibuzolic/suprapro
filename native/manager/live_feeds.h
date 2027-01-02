#pragma once
#include "canvas.h"
#include "feeds.h"
#include "telemetry.h"

namespace suprapro {
// Start with the unmodified engine view. Reuse the dashboard resolver so
// this page cannot accidentally label an engine fallback as a CDS value.
struct SourceComparison {
    snapshot selected;
    uint64_t fromCds;
    bool speedConflict;

    SourceComparison(const Feeds &feeds,const View &engine):selected(engine.s) {
        fromCds=feeds.apply(selected,engine.info.at);
        speedConflict=(engine.s.valid&BIT(SPEED)) && feeds.active(selected.time,feedNames[2]) &&
                      ((engine.s.value[SPEED]>0)!=feeds.moving(selected.time));
    }
};

inline void drawFeeds(Canvas &out,const Feeds &feeds,const View &engine) {
    const SourceComparison data(feeds,engine);
    const uint64_t now=engine.s.time;
    out.text("Sources",24,33,26,ink);
    if(data.speedConflict) out.text("Road speed disagrees about movement",183,34,20,amber);
    double x=0,y=0;
    char buf[48];
    bool lateral=feeds.lateral(now,x), longitudinal=feeds.longitudinal(now,y);
    snprintf(buf,sizeof buf,"Lateral   %+.2f g",x);
    out.text(lateral?buf:"Lateral   –",970,34,19,muted,Right,true);
    snprintf(buf,sizeof buf,"Longitudinal   %+.2f g",y);
    out.text(longitudinal?buf:"Longitudinal   –",1256,34,19,muted,Right,true);

    out.box(22,65,1236,344,surface,PanelRadius);
    out.text("READING",46,90,15,muted);
    out.text("SELECTED",350,90,15,muted,Right);
    out.text("FROM",443,90,15,muted,Right);
    out.text("AGE (ms)",552,90,15,muted,Right);
    out.text("DME",715,90,15,muted,Right);
    out.text("LAST CDS",875,90,15,muted,Right);
    out.text("CDS AGE (ms)",1000,90,15,muted,Right);
    out.text("EVENTS",1114,90,15,muted,Right);
    out.text("CDS STATE",1234,90,15,muted,Right);
    out.box(46,112,1188,1,divider);
    out.box(580,79,1,263,divider);
    const char *labels[]={"Accelerator","Engine speed","Road speed","Acceleration","Brake contact"};
    const char *formats[]={"%.1f %%","%.0f rpm","%.1f km/h","%.2f g","%.0f"};
    const unsigned channels[]={PEDAL,RPM,SPEED};
    for(unsigned i=0;i<sizeof labels/sizeof labels[0];++i) {
        const int row=137+i*48;
        const char *name=feedNames[i];
        const unsigned count=feeds.samples(name),age=feeds.age(now,name);
        const bool active=feeds.active(now,name);
        const bool partial=i==3 && lateral!=longitudinal;
        const bool unknown=i==4 && active && feeds.brake(now)<0;
        const bool conflict=i==2 && data.speedConflict;
        out.text(labels[i],46,row,20,conflict?amber:ink);
        bool selected=active && !unknown,cds=true;
        uint64_t selectedAge=age;
        if(i<3) {
            const unsigned ch=channels[i];
            const double factor=ch==SPEED?1.609344:1.;
            selected=data.selected.valid&BIT(ch);
            cds=data.fromCds&BIT(ch);
            if(selected && !cds) selectedAge=now-engine.info.at[ch];
            if(engine.s.valid&BIT(ch)) {
                snprintf(buf,sizeof buf,formats[i],engine.s.value[ch]*factor);
                out.text(buf,715,row,19,conflict?amber:ink,Right,true);
            } else {
                const char *reason=(engine.info.invalid&BIT(ch))?"Invalid":
                                   (engine.info.sampled&BIT(ch))?"Expired":"–";
                out.text(reason,715,row,18,muted,Right);
            }
            snprintf(buf,sizeof buf,formats[i],data.selected.value[ch]*factor);
        } else {
            out.text("–",715,row,19,dim,Right);
            if(i==3) snprintf(buf,sizeof buf,formats[i],feeds.latest(name));
            else snprintf(buf,sizeof buf,"%s",feeds.brake(now)==1?"On":"Off");
        }
        out.text(selected?buf:"–",350,row,22,selected?ink:muted,Right,true);
        out.text(selected?(cds?"CDS":"DME"):"–",443,row,18,selected?blue:muted,Right);
        snprintf(buf,sizeof buf,"%u",unsigned(selectedAge));
        out.text(selected?buf:"–",552,row,20,selected?ink:muted,Right,true);
        snprintf(buf,sizeof buf,formats[i],feeds.latest(name));
        out.text(count?buf:"–",875,row,19,conflict?amber:active?ink:muted,Right,true);
        snprintf(buf,sizeof buf,age>99999?"99999+":"%u",age);
        out.text(count && age!=UINT_MAX?buf:"–",1000,row,19,muted,Right,true);
        snprintf(buf,sizeof buf,"%u",count);
        out.text(buf,1114,row,count>9999999?15:19,ink,Right,true);
        const char *state=partial?"One axis":unknown?"Raw only":feeds.state(now,name);
        out.text(state,1234,row,18,partial||unknown?amber:active?green:muted,Right);
    }
    out.box(46,355,1188,1,divider);
    out.text("DME age starts at request. CDS age starts at first observation.",46,382,17,muted);
    out.text("CDS events count valid updates. Brake shows raw codes.",1234,382,17,muted,Right);
}
}
