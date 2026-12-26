#pragma once
#include "canvas.h"
#include "telemetry.h"
#include "nbt/app/clock.hpp"
#include <unistd.h>
#ifdef SUPRAPRO_MOST
#include "most_reader.h"
#include "../src/diagnostic_lease.h"
#endif

namespace suprapro {
inline void liveFooter(Canvas &out,const View &v,bool signals) {
    out.box(0,426,Width,54,surface);
    out.box(0,426,Width,1,divider);
    int x=signals?640:480;
    out.box(x,427,160,53,selectedTab);
    out.box(x,426,160,3,red);
    out.text("Overview",560,453,18,signals?muted:ink,Centre);
    out.text("Signals",720,453,18,signals?ink:muted,Centre);
    out.text(v.status,24,453,20,v.s.valid?muted:amber);
    out.text("BACK TO EXIT",1256,453,16,muted,Right);
}

inline const char *issueName(Issue issue) {
    switch(issue) {
    case Issue::OutOfRange: return "Out of range";
    case Issue::BadLength: return "Bad length";
    case Issue::Rejected: return "Rejected";
    case Issue::Timeout: return "Timeout";
    case Issue::NoMatch: return "No match";
    default: return "Invalid";
    }
}

inline void drawSignals(Canvas &out,const View &v) {
    char buf[48];
    out.text("Engine signals",24,33,26,ink);
    snprintf(buf,sizeof buf,"%u / %u fresh",v.fresh,unsigned(InstrumentCount));
    out.text(buf,260,34,20,v.fresh==InstrumentCount?green:amber);
    const Diagnostics &info=v.info;
    if(info.route!=Diag::kViaNone) {
        snprintf(buf,sizeof buf,"Last request    %s    %u ms",info.route==Diag::kViaMost?"MOST":"Gateway",info.latency);
        out.text(buf,1256,34,19,muted,Right);
    }
    struct Row { unsigned channel; const char *name; };
    const Row rows[]={{BOOST,"Boost"},{RPM,"Engine speed"},{PEDAL,"Accelerator"},
        {AFR,"Air–fuel ratio"},{SPEED,"Speed"},{PRESSURE,"Oil pressure"},
        {OIL,"Engine oil"},{COOLANT,"Coolant"},{TRANS,"Gearbox"},{INTAKE,"Intake air"},{OUTSIDE,"Outside"}};
    static_assert(sizeof rows/sizeof rows[0]==InstrumentCount,"Missing signal row");
    for(int col=0;col<2;col++) {
        int x=22+624*col;
        out.box(x,65,612,344,surface,PanelRadius);
        out.text(col?"TEMPERATURES":"DRIVING",x+22,88,15,muted);
        out.text("AGE (ms)",x+313,88,15,muted,Right);
        out.text("LIMIT (ms)",x+438,88,15,muted,Right);
        out.text("STATE",x+590,88,15,muted,Right);
        out.box(x+22,110,568,1,divider);
    }
    for(unsigned i=0;i<InstrumentCount;i++) {
        unsigned ch=rows[i].channel;
        int x=i<6?22:646,y=135+49*(i%6);
        bool fresh=v.s.valid&BIT(ch),invalid=info.invalid&BIT(ch);
        bool sampled=(info.sampled&BIT(ch)) && info.at[ch]<=v.s.time;
        out.text(rows[i].name,x+22,y,20,ink);
        if(sampled) {
            uint64_t age=v.s.time-info.at[ch];
            snprintf(buf,sizeof buf,age>99999?"99999+":"%u",unsigned(age));
        } else snprintf(buf,sizeof buf,"–");
        out.text(buf,x+313,y,22,fresh?ink:muted,Right,true);
        snprintf(buf,sizeof buf,"%u",lifetime(ch));
        out.text(buf,x+438,y,20,muted,Right,true);
        out.text(fresh?"Fresh":invalid?issueName(info.issue[ch]):sampled?"Expired":"–",x+590,y,19,
                 fresh?green:invalid||sampled?amber:muted,Right);
    }
    out.box(668,356,568,1,divider);
    out.text("Age starts when the request is sent.",668,382,17,muted);
}

inline bool drawLive(uint32_t *pixels,const View &view,bool signals=false) {
    Canvas out(pixels);
    const snapshot &s=view.s;
    Settings opts;
    Trail trail;
    Frame<Canvas> frame={out,s,opts,trail,false,false,view.peak,{}};
    out.box(0,0,Width,Height,bg);
    liveFooter(out,view,signals);
    if(signals) {
        drawSignals(out,view);
        return !out.missingGlyph;
    }
    frame.unavailable=!(s.valid&BIT(RPM));
    frame.header();
    frame.unavailable=!(s.valid&BIT(BOOST));
    frame.dial();
    frame.unavailable=false;
    frame.engine(s.valid);
    frame.panel(836,48,422,232);
    frame.unavailable=!(s.valid&BIT(SPEED));
    out.text(frame.num(opts.velocity(s.value[SPEED])),1047,148,118,ink,Centre,true);
    out.text(opts.speedUnit(),1047,239,24,muted,Centre);
    frame.panel(836,294,422,116);
    frame.unavailable=!(s.valid&BIT(PEDAL));
    out.text("Accel",860,328,20,muted);
    out.bar(944,323,198,BarHeight,BarRadius,int(s.value[PEDAL]*1.98+.5),track,ink);
    out.text(frame.num(s.value[PEDAL]),1204,328,28,ink,Right,true);
    out.text("%",1212,328,16,muted);
    frame.unavailable=!(s.valid&BIT(OUTSIDE));
    out.text("Outside",860,375,20,muted);
    out.text(frame.num(opts.degrees(s.value[OUTSIDE])),1204,375,28,ink,Right,true);
    out.text(opts.degreeUnit(),1212,375,16,muted);
    return !out.missingGlyph;
}

class Live {
#ifdef SUPRAPRO_MOST
    MostReader diag;
#else
    Diag diag;
#endif
    Telemetry data;
    pthread_t thread;
    pthread_mutex_t mutex;
    bool running=false,stop=false,signals=false;

    static void *worker(void *context) {
        static_cast<Live *>(context)->poll();
        return nullptr;
    }
    void poll() {
        Schedule schedule;
        for(;;) {
            uint64_t sent=nbt::app::monotonic_ms();
            const scalar *r=schedule.next(sent);
            if(r) {
#ifdef SUPRAPRO_MOST
                // Same cooperative loopback lock as stock. Never read while another
                // diagnostic client holds it. Release between individual samples.
                int lease=reserve_gateway();
                Reading reading={errno==EADDRINUSE?Diag::kBusy:Diag::kNoChannel,0,false};
                if(lease>=0) {
                    reading=diag.read(*r);
                    close(lease);
                }
                auto route=lease>=0?Diag::kViaMost:Diag::kViaNone;
#else
                Reading reading=readInstrument(diag,*r);
                auto route=diag.last_via();
#endif
                uint64_t received=nbt::app::monotonic_ms();
                schedule.complete(r->channel,sent,received,reading);
                pthread_mutex_lock(&mutex);
                data.update(r->channel,sent,received,reading,route);
                pthread_mutex_unlock(&mutex);
                if(reading.status==Diag::kCancelled || reading.status==Diag::kNoChannel ||
                   reading.status==Diag::kRefused) break;
            }
            usleep(RequestGap*1000);
            pthread_mutex_lock(&mutex);
            bool done=stop;
            pthread_mutex_unlock(&mutex);
            if(done) break;
        }
    }
public:
    Live() { pthread_mutex_init(&mutex,nullptr); }
    ~Live() {
        if(running) {
            pthread_mutex_lock(&mutex);
            stop=true;
            pthread_mutex_unlock(&mutex);
            diag.cancel();
            pthread_join(thread,nullptr);
        }
        pthread_mutex_destroy(&mutex);
    }
    void start() {
        if(!diag.init()) data.problem="No diagnostics channel";
        else if(pthread_create(&thread,nullptr,worker,this)) data.problem="Worker unavailable";
        else running=true;
    }
    void turn(int steps) { if(steps%2) signals=!signals; }
    bool draw(uint32_t *pixels) {
        pthread_mutex_lock(&mutex);
        View view=data.view(nbt::app::monotonic_ms());
        pthread_mutex_unlock(&mutex);
        return drawLive(pixels,view,signals);
    }
};
}
