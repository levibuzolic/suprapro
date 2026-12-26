#pragma once
#include "canvas.h"
#include "telemetry.h"
#include "nbt/app/clock.hpp"
#include <unistd.h>

namespace suprapro {
inline bool drawLive(uint32_t *pixels,const View &view) {
    Canvas out(pixels);
    const snapshot &s=view.s;
    Settings opts;
    Trail trail;
    Frame<Canvas> frame={out,s,opts,trail,false,false,view.peak,{}};
    out.box(0,0,Width,Height,bg);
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
    out.box(0,427,Width,53,surface);
    out.text("SUPRAPRO",24,453,20,ink);
    out.text(view.status,640,453,20,s.valid?muted:amber,Centre);
    out.text("BACK TO EXIT",1256,453,16,muted,Right);
    return !out.missingGlyph;
}

class Live {
    Diag diag;
    Telemetry data;
    pthread_t thread;
    pthread_mutex_t mutex;
    bool running=false,stop=false;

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
                Reading reading=readInstrument(diag,*r);
                pthread_mutex_lock(&mutex);
                data.update(r->channel,sent,nbt::app::monotonic_ms(),reading);
                pthread_mutex_unlock(&mutex);
                if(reading.status==Diag::kCancelled || reading.status==Diag::kNoChannel ||
                   reading.status==Diag::kRefused) break;
                if(!reading.valid) schedule.due[r->channel]=sent+5000;
                if(reading.status!=Diag::kOk) {
                    for(unsigned ch:instruments) schedule.due[ch]=nbt::app::monotonic_ms()+2000;
                }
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
    bool draw(uint32_t *pixels) {
        pthread_mutex_lock(&mutex);
        View view=data.view(nbt::app::monotonic_ms());
        pthread_mutex_unlock(&mutex);
        return drawLive(pixels,view);
    }
};
}
