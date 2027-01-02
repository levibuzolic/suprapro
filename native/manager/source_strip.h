#pragma once
#include "live_options.h"
#include "canvas.h"
#include "feeds.h"
#include "tyres.h"
#include "travel.h"
#include "telemetry.h"
#include <cstdio>

#ifndef SUPRAPRO_BUILD
#define SUPRAPRO_BUILD "dev"
#endif

namespace suprapro {
enum class Activity { Idle, Fresh, Late };
struct StripView {
    Activity eth=Activity::Idle,most=Activity::Idle,cds=Activity::Idle;
    unsigned hz=0;
    const char *recording="REC OFF";
    const char *version=SUPRAPRO_BUILD;
    bool active=false;
};

struct Sources {
    // One entry per usable diagnostic exchange. Even the fast gateway is
    // limited to 40 starts per second. Passive notifications are excluded.
    uint64_t replies[64]={},last=0;
    unsigned head=0,count=0;
    Diag::Via route=Diag::kViaNone;
    bool lost=false;
    void result(Diag::Via via,uint64_t now,bool valid) {
        if(via!=Diag::kViaNone && route!=via) {
            route=via;
            lost=true;
            count=head=0;
        }
        if(!valid) return;
        lost=false;
        last=now;
        replies[head]=now;
        head=(head+1)%64;
        if(count<64) ++count;
    }
    StripView view(uint64_t now,const Feeds &feeds,const Tyres &tyres) const {
        StripView s;
        for(unsigned i=0;i<count;i++) {
            uint64_t time=replies[(head+63-i)%64];
            if(time<=now && now-time<1000) ++s.hz;
        }
        Activity engine=lost || !count || now<last || now-last>=1000?Activity::Late:Activity::Fresh;
        if(route==Diag::kViaGateway) s.eth=engine;
        if(route==Diag::kViaMost) s.most=engine;
        bool wheel=false,late=false;
        for(unsigned id:{Tyres::Status,Tyres::Pressure,Tyres::Temperature}) {
            wheel|=tyres.fresh(now,id);
            late|=tyres.age(now,id)!=UINT64_MAX && !tyres.fresh(now,id);
        }
        if(late) s.most=Activity::Late;
        else if(wheel && s.most==Activity::Idle) s.most=Activity::Fresh;
        for(auto name:feedNames) {
            if(feeds.active(now,name)) { s.cds=Activity::Fresh; break; }
            if(feeds.samples(name) && !strcmp(feeds.state(now,name),"Reset")) s.cds=Activity::Late;
        }
        return s;
    }
};

inline void liveFooter(Canvas &out,const View &v,LivePage page,const TravelTest &,bool,
                       const StripView &strip=StripView(),bool tiles=false) {
    out.box(0,426,Width,54,surface);
    out.box(0,426,Width,1,divider);
    const PageSet set=pagesFor(page);
    const int w=(LiveTabsEnd-LiveTabLeft)/set.count;
    const int left=LiveTabLeft+w*set.index(page);
    out.box(left,427,w,53,selectedTab);
    out.box(left,426,w,3,red);
    for(int i=0;i<set.count;i++) {
        if(page>=DailyPage && set.pages[i]==page) {
            const int mid=left+w/2;
            out.text(liveNames[page],mid-41,453,20,ink,Centre);
            out.text(tiles?"Tiles":"Dials",mid+24,453,17,muted,Centre);
            for(int dy:{-1,1}) {
                out.line(mid+61,453+dy*4,mid+67,453+dy*10,2,ink,true);
                out.line(mid+67,453+dy*10,mid+73,453+dy*4,2,ink,true);
            }
            continue;
        }
        out.text(liveNames[set.pages[i]],LiveTabLeft+w*i+w/2,453,set.count>7?16:19,
                 set.pages[i]==page?ink:muted,Centre);
    }
    out.text(v.status,18,442,16,v.fresh?muted:amber);
    out.text(strip.recording,18,465,16,strip.active?red:muted,Left,true);
    auto source=[&](int x,Activity state,const char *label) {
        if(state==Activity::Late) out.box(x,451,10,4,amber,2);
        else {
            out.box(x,448,10,10,state==Activity::Fresh?green:muted,5);
            if(state==Activity::Idle) out.box(x+2,450,6,6,surface,3);
        }
        out.text(label,x+15,453,16,muted);
    };
    source(965,strip.eth,"ETH");
    source(1018,strip.most,"MOST");
    source(1081,strip.cds,"CDS");
    char rate[16];
    snprintf(rate,sizeof rate,"%u Hz",strip.hz);
    out.text(rate,1182,453,16,ink,Right,true);
    out.text(strip.version,1265,453,strlen(strip.version)>7?13:16,muted,Right,true);
}
}
