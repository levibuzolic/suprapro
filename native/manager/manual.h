#pragma once
#include "canvas.h"
#include "feeds.h"

namespace suprapro {
// Show the candidate BMW mapping only on this diagnostic page. The raw codes
// and transitions let us check the six-speed encoding before relying on it.
inline void drawManual(Canvas &out,const Feeds &feeds,uint64_t now) {
    const char *clutch=feedNames[5], *gear=feedNames[6];
    char buf[72];
    out.text("Six-speed manual",24,33,26,ink);
    out.text("Last reported values   /   Current session",1256,34,19,muted,Right);
    for(int i=0;i<2;i++) {
        int x=22+624*i;
        const char *name=i?gear:clutch;
        bool active=feeds.active(now,name);
        unsigned count=feeds.samples(name), age=feeds.age(now,name);
        out.box(x,65,612,344,surface,PanelRadius);
        const bool binary=feeds.clutchHigh<=1;
        out.text(i?"GEAR CODE":binary?"CLUTCH SWITCH":"CLUTCH POSITION",x+26,97,17,muted);
        snprintf(buf,sizeof buf,"%u ms",age);
        out.text(!count?"Waiting":age>99999?"Held":buf,x+586,97,18,active?green:muted,Right,true);
        int value=int(feeds.latest(name));
        snprintf(buf,sizeof buf,"%d",value);
        out.text(count?buf:"–",x+306,181,95,active?ink:muted,Centre,true);
        if(i) {
            const char *label=feeds.gearLabel();
            out.text(!count?"Waiting for gear":!value?"Gear unavailable":!label?"Unmapped code":label,x+306,261,23,
                     active?ink:muted,Centre);
        } else if(binary) {
            const char *state=!count?"Waiting for clutch":value?"Switch on":"Switch off";
            out.text(state,x+306,261,23,active?ink:muted,Centre);
        } else {
            out.bar(x+50,254,512,BarHeight,BarRadius,count?int(value*5.12+.5):0,track,active?blue:muted);
            out.text("0",x+26,259,16,muted);
            out.text("100",x+586,259,16,muted,Right,true);
        }
        out.box(x+26,296,560,1,divider);
        out.text(i?"Recent codes":"Range",x+26,328,19,muted);
        if(i) feeds.gearHistory(buf,sizeof buf);
        else snprintf(buf,sizeof buf,"%d – %d",feeds.clutchLow,feeds.clutchHigh);
        out.text(count?buf:"–",x+586,328,21,ink,Right,true);
        snprintf(buf,sizeof buf,"%u samples",count);
        out.text(buf,x+26,375,19,muted,Left,true);
        if(!i) snprintf(buf,sizeof buf,"%u distinct levels",feeds.levels);
        else snprintf(buf,sizeof buf,"%u changes",feeds.gearChanges);
        out.text(buf,x+586,375,19,muted,Right,true);
    }
}
}
