#pragma once
#include "canvas.h"
#include "feeds.h"

namespace suprapro {
// Report the event source independently of any engine fallback on a dashboard.
inline void drawFeeds(Canvas &out,const Feeds &feeds,uint64_t now) {
    const char *labels[]={"Accelerator","Engine speed","Road speed","Acceleration","Brake contact"};
    static_assert(sizeof labels/sizeof labels[0]==sizeof feedNames/sizeof feedNames[0],"Check feed list");
    out.text("iDrive feeds",24,33,26,ink);
    double x=0,y=0;
    char axes[48];
    bool lateral=feeds.lateral(now,x), longitudinal=feeds.longitudinal(now,y);
    snprintf(axes,sizeof axes,"Lateral   %+.2f g",x);
    out.text(lateral?axes:"Lateral   –",970,34,19,muted,Right,true);
    snprintf(axes,sizeof axes,"Longitudinal   %+.2f g",y);
    out.text(longitudinal?axes:"Longitudinal   –",1256,34,19,muted,Right,true);
    out.box(22,65,1236,344,surface,PanelRadius);
    out.text("SOURCE",46,90,15,muted);
    out.text("LAST VALUE",664,90,15,muted,Right);
    out.text("SAMPLES",850,90,15,muted,Right);
    out.text("AGE (ms)",1030,90,15,muted,Right);
    out.text("STATE",1234,90,15,muted,Right);
    out.box(46,112,1188,1,divider);
    for(unsigned i=0;i<sizeof labels/sizeof labels[0];++i) {
        int y=140+i*48;
        const char *name=feedNames[i];
        unsigned count=feeds.samples(name);
        bool active=feeds.active(now,name);
        char buf[64];
        out.text(labels[i],46,y,21,ink);
        double value=feeds.latest(name);
        const char *formats[]={"%.1f %%","%.0f rpm","%.0f km/h","%.2f g","%.0f"};
        snprintf(buf,sizeof buf,formats[i],value);
        out.text(count?buf:"–",664,y,22,active?ink:muted,Right,true);
        snprintf(buf,sizeof buf,"%u",count);
        out.text(buf,850,y,21,ink,Right,true);
        unsigned age=feeds.age(now,name);
        snprintf(buf,sizeof buf,age>99999?"99999+":"%u",age);
        out.text(count?buf:"–",1030,y,21,muted,Right,true);
        out.text(active?"Fresh":i==3 && (lateral || longitudinal)?"One axis":count?"Held":"Waiting",1234,y,20,active?green:muted,Right);
    }
    out.box(46,355,1188,1,divider);
    out.text("Steady inputs may pause. Brake shows the raw contact value.",46,382,18,muted);
}
}
