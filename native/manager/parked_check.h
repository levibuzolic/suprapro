#pragma once
#include "telemetry.h"
#include "tyres.h"
#include <cstdio>

namespace suprapro {
// One explicit foreground run. No new request path or vehicle permissions.
// Input counts cover the launch. Per-phase rows cover the check only.
struct ParkedCheck {
    enum Result { Running, Complete, Cancelled, Interrupted, NoStationary };
    enum SpeedEvidence { Unknown, Confirmed, CdsMovement, Missing, NonZero, Expired, NeedTwo } speed=Unknown;
    enum { Count=6, Duration=60000 };
    struct Phase {
        unsigned missing[CHANNELS]={};
        unsigned frames=0,engine=0,complete=0,wheels=0,fresh=0;
        unsigned attempts=0,valid=0,gateway=0,most=0,busy=0;
        uint64_t ms=0,maxFrame=0;
    } data[Count];
    static LivePage page(unsigned i) {
        const LivePage pages[]={DailyPage,SportPage,TrackPage,CoolingPage,FuelPage,TyresPage};
        return pages[i];
    }
    static unsigned length(unsigned i) {
        const unsigned lengths[]={12000,6000,6000,15000,15000,6000};
        return lengths[i];
    }
    unsigned tilts=0,turns=0,pushes=0,resumes=0;
    unsigned initialTilts=0,initialTurns=0;
    bool shown=false,dirty=false;
    unsigned index=0,run=0;
    int saved=0;
    Result result=Running;
    LivePage origin=DailyPage;
    uint64_t start=0,since=0,last=0;
    bool active() const { return shown && result==Running; }
    void begin(uint64_t now,Navigation &nav) {
        for(auto &p:data) p=Phase{};
        shown=dirty=true;
        speed=Unknown;
        saved=0;
        run=index=0;
        result=Running;
        origin=nav.page;
        start=since=last=now;
        initialTilts=tilts;
        initialTurns=turns;
        nav.select(DailyPage);
    }
    void end(Result why,Navigation &nav) {
        if(!active()) return;
        result=why;
        dirty=true;
        saved=0;
        nav.select(origin);
    }
    unsigned remaining() const {
        return last-start>=Duration?0:unsigned((Duration-(last-start)+999)/1000);
    }
    void exchange(uint64_t sent,Diag::Via via,const Reading &r) {
        if(!active() || sent<since || r.status==Diag::kCancelled) return;
        auto &p=data[index];
        ++p.attempts;
        p.gateway+=via==Diag::kViaGateway;
        p.most+=via==Diag::kViaMost;
        p.busy+=r.status==Diag::kBusy;
        p.valid+=r.valid;
    }
    void frame(uint64_t now,Navigation &nav,bool stationary,unsigned core,const snapshot &s,const Tyres &tyres) {
        if(!active()) return;
        if(now<last || now-last>500) { end(Interrupted,nav); return; }
        if(!stationary) { end(NoStationary,nav); return; }
        auto &p=data[index];
        p.ms=now-since;
        if(now-last>p.maxFrame) p.maxFrame=now-last;
        last=now;
        ++p.frames;
        p.engine+=core!=0;
        const bool all=(s.valid&WHEEL_BITS)==WHEEL_BITS;
        p.wheels+=all;
        p.fresh+=all && tyres.fresh(s.time,Tyres::Pressure) && tyres.fresh(s.time,Tyres::Temperature);
        uint64_t needed=visibleInstruments(nav.page,false,nav.tiles());
        if(nav.page==CoolingPage) needed|=BIT(RADIATOR)|BIT(RADIATOR_FAN_REQUEST)|BIT(TURBO_PUMP_ACTUAL)|
            BIT(TURBO_PUMP_CURRENT)|BIT(TURBO_PUMP_TARGET);
        if(nav.page==FuelPage) needed|=BIT(MANIFOLD)|BIT(RAIL_ACTUAL)|BIT(RAIL_TARGET)|BIT(PRE_THROTTLE)|BIT(FUEL_TEMP);
        if(nav.page==TyresPage) needed=WHEEL_BITS;
        const uint64_t absent=needed&~s.valid;
        if(!absent) ++p.complete;
        else for(unsigned ch=0;ch<CHANNELS;++ch)
            if(absent&BIT(ch)) ++p.missing[ch];
        if(p.ms<length(index)) return;
        if(index+1==Count) { end(Complete,nav); return; }
        since=now;
        nav.select(page(++index));
        dirty=true;
    }
    static const char *phaseName(unsigned i) {
        const char *names[]={"daily","sport","track","cooling","fuel","tyres"};
        return names[i];
    }
    void write(FILE *f,uint64_t launch,unsigned build) const {
        auto metric=[&](const char *key,uint64_t n) {
            fprintf(f,"metric\tcheck.%s\t%llu\n",key,(unsigned long long)n);
        };
        metric("run",run); metric("version",1); metric("build",build); metric("result",result);
        metric("speed_evidence",speed);
        metric("start_ms",start-launch); metric("duration_ms",last-start);
        metric("tilts",tilts); metric("turns",turns); metric("pushes",pushes); metric("resumes",resumes);
        metric("test_tilts",tilts-initialTilts); metric("test_turns",turns-initialTurns);
        for(unsigned i=0;i<Count;i++) {
            auto field=[&](const char *suffix,uint64_t n) {
                char key[64];
                snprintf(key,sizeof key,"%s.%s",phaseName(i),suffix);
                metric(key,n);
            };
            const auto &p=data[i];
            field("ms",p.ms); field("frames",p.frames); field("engine_frames",p.engine);
            field("complete_frames",p.complete); field("tyre_frames",p.wheels);
            field("fresh_tyre_frames",p.fresh); field("max_frame_ms",p.maxFrame);
            field("gateway",p.gateway); field("most",p.most); field("busy",p.busy);
            const char *wheels[]={"fl_pressure","fl_temp","fr_pressure","fr_temp",
                                  "rl_pressure","rl_temp","rr_pressure","rr_temp"};
            for(unsigned ch=FL_P;ch<=RR_T;++ch) if(p.missing[ch]) {
                char key[48];
                snprintf(key,sizeof key,"missing.%s",wheels[ch-FL_P]);
                field(key,p.missing[ch]);
            }
            field("valid",p.valid); field("attempts",p.attempts);
        }
    }
};
}
