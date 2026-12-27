#pragma once
#include "canvas.h"
#include <cstdio>
#include <cstring>

namespace suprapro {
struct HealthView {
    const char *dashboard="Overview";
    double hz[4]={};
    const char *state="Waiting";
    unsigned core=0,detail=0,feeds=0,wheels=0,attempts=0,valid=0,meanMs=0,maxMs=0,
             untested=0,unavailable=0,unsupported=0,
             timeouts=0,rejected=0,busy=0,groups=0,misses=0,seconds=0;
};

inline void drawHealth(Canvas &out,const HealthView &h) {
    char buf[48];
    out.text("Telemetry health",24,33,26,ink);
    snprintf(buf,sizeof buf,"%02u:%02u:%02u",h.seconds/3600,h.seconds/60%60,h.seconds%60);
    out.text(buf,254,34,22,muted,Left,true);
    snprintf(buf,sizeof buf,"%u untested    %u unavailable    %u unsupported",
             h.untested,h.unavailable,h.unsupported);
    out.text(buf,671,34,18,muted,Centre,true);
    out.text("Session report",1104,34,19,muted,Right);
    const bool failed=!strcmp(h.state,"Not saved") || !strcmp(h.state,"Write failed") ||
                      !strcmp(h.state,"No data folder");
    const Color state=!strcmp(h.state,"Saved locally")?green:failed?amber:ink;
    out.text(h.state,1256,34,20,state,Right);

    const char *headers[]={"SIGNALS SEEN","SAMPLES","DIAGNOSTICS"};
    for(int i=0;i<3;++i) {
        const int x=22+416*i;
        out.box(x,65,402,287,surface,PanelRadius);
        out.text(headers[i],x+25,98,17,muted);
        out.box(x+25,122,352,1,divider);
    }
    out.text("Since launch",399,98,17,muted,Right);
    const char *sources[]={"Engine","Cooling & fuel","iDrive feeds","Tyre readings"};
    const unsigned seen[]={h.core,h.detail,h.feeds,h.wheels},counts[]={11,10,7,8};
    const auto count=[&](int x,int y,unsigned value,Color col) {
        snprintf(buf,sizeof buf,"%u",value);
        out.text(buf,x,y,value>999999?25:32,col,Right,true);
    };
    for(int i=0;i<4;++i) {
        const int y=151+55*i;
        out.text(sources[i],47,y-6,21,ink);
        snprintf(buf,sizeof buf,"%u / %u",seen[i],counts[i]);
        out.text(buf,399,y-6,24,seen[i]?ink:muted,Right,true);
        out.bar(47,y+14,352,BarHeight,BarRadius,int(352*std::min(seen[i],counts[i])/counts[i]),
                track,seen[i]==counts[i]?green:blue);
        if(i) for(int x:{463,879}) out.box(x,y-28,352,1,divider);
        const char *requests[]={"Attempts","Valid","Mean time","Longest"};
        out.text(requests[i],463,y,21,ink);
        if(i<2) count(815,y,i?h.valid:h.attempts,ink);
        else {
            if(h.attempts) count(777,y,i==2?h.meanMs:h.maxMs,ink);
            else out.text("–",777,y,32,dim,Right,true);
            out.text("ms",815,y,18,muted,Right);
        }
        if(i<3) {
            const char *failures[]={"Timeouts","Rejected","Busy"};
            const unsigned values[]={h.timeouts,h.rejected,h.busy};
            out.text(failures[i],879,y,21,ink);
            count(1231,y,values[i],values[i]?amber:muted);
        }
    }
    out.box(1055,298,1,34,divider);
    out.text("Groups",879,316,19,muted);
    out.text("Misses",1073,316,19,muted);
    snprintf(buf,sizeof buf,"%u",h.groups);
    out.text(buf,1037,316,h.groups>99999?18:28,ink,Right,true);
    snprintf(buf,sizeof buf,"%u",h.misses);
    out.text(buf,1231,316,h.misses>99999?18:28,h.misses?amber:muted,Right,true);

    out.box(22,362,1234,48,surface,PanelRadius);
    out.text(h.dashboard,47,386,20,ink);
    out.text("Engine Hz",275,386,17,muted,Right);
    const char *labels[]={"Boost","RPM","Pedal","Oil pressure"};
    for(int i=0;i<4;++i) {
        const int x=300+239*i;
        out.box(x,375,1,22,divider);
        out.text(labels[i],x+21,386,18,muted);
        snprintf(buf,sizeof buf,"%.2f",h.hz[i]);
        out.text(h.hz[i]>0?buf:"–",x+214,386,22,h.hz[i]>0?ink:dim,Right,true);
    }
}
}
