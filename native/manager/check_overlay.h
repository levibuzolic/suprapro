#pragma once
#include <cstdio>
#include "canvas.h"

namespace suprapro {

// The caller owns the clock, parked evidence, controller and report writer.
// Never overwrite the live source, build and recorder strip below this view.
inline bool drawCheck(uint32_t *pixels,unsigned phase,unsigned remainingSeconds,unsigned result,
                      unsigned run,int saved,bool tilt,bool turn) {
    if(!pixels) return false;
    Canvas out(pixels);
    static const char *const names[]={"Daily","Sport","Track","Cooling","Fuel","Tyres"};
    if(phase>=6 || result>4) result=3;
    const bool running=result==0,done=result==1;
    const unsigned remaining=std::min(remainingSeconds,60u);
    const Color accent=running?blue:done?green:amber;
    char text[48];

    out.box(0,0,Width,426,bg);
    out.text("Parked check",24,32,27,ink);
    snprintf(text,sizeof text,"RUN %02u",run);
    out.text(run?text:saved<0?"No run number":"Run number pending",1256,32,20,muted,Right,true);

    // Track the full minute, not the time until the next page change.
    out.box(22,64,314,282,surface,PanelRadius);
    out.arc(179,205,108,0,360,10,track);
    if(running) {
        if(remaining<60) out.arc(179,205,108,-90,270-6*int(remaining),10,blue,Round);
        snprintf(text,sizeof text,"%u",remaining);
        out.text(text,179,188,95,ink,Centre,true);
        out.text("SECONDS LEFT",179,252,17,muted,Centre);
    } else {
        out.arc(179,205,108,0,360,10,accent);
        if(done) {
            out.line(144,187,167,210,8,accent,true);
            out.line(167,210,214,158,8,accent,true);
        } else {
            out.box(174,149,10,44,accent,5);
            out.box(173,205,12,12,accent,6);
        }
        out.text(done?"FINISHED":result==2?"CANCELLED":result==3?"INTERRUPTED":"STOPPED",
                 179,249,20,ink,Centre);
    }

    out.box(350,64,908,282,surface,PanelRadius);
    if(running) {
        snprintf(text,sizeof text,"Checking %s",names[phase]);
        out.text(text,380,104,30,ink);
        out.text("Stay parked",1228,104,23,amber,Right);
    } else {
        const char *title=done?"Check complete":result==2?"Check cancelled":
                          result==3?"Check interrupted":"Could not confirm standstill";
        out.text(title,380,104,30,ink);
        out.text(saved==1?"Report saved":saved==0?"Saving report":"Report not saved",
                 1228,104,22,saved==1?green:saved==0?muted:amber,Right);
    }
    // A filled segment means the check visited a page, not that its sensors passed.
    for(unsigned i=0;i<6;++i) {
        int x=380+143*int(i);
        const bool current=phase==i && !done,visited=done || (phase<6 && i<phase);
        out.box(x,144,133,9,current?accent:visited?(done?green:muted):track,3);
        out.text(names[i],x+66,178,19,current?accent:visited?ink:dim,Centre);
    }
    out.box(380,207,848,1,divider);
    out.text(running?"Tilt or turn the controller to test inputs. No press needed.":
                     "Controller inputs observed during this run",
             380,239,20,muted);
    for(int i=0;i<2;++i) {
        int x=380+i*431;
        const bool seen=i?turn:tilt;
        out.box(x,268,417,55,selectedTab,8);
        out.text(i?"Turn":"Tilt",x+19,295,21,ink);
        out.text(seen?"Detected":running?"Optional":"Not seen",x+398,295,20,seen?green:muted,Right);
    }
    out.text(running?"Press Back or push the controller to cancel":
                     "Back exits the app. Press the controller to dismiss.",
             640,385,22,ink,Centre);
    return !out.missingGlyph;
}
} // namespace suprapro
