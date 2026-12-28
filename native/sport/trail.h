#ifndef SUPRAPRO_SPORT_TRAIL_H
#define SUPRAPRO_SPORT_TRAIL_H
#include "g_meter.h"
namespace sport {
// Accept paired source samples, never paint timestamps. Keep a live point even
// when input is faster than the trail's maximum sample rate.
struct Trail {
    enum { Duration=5000, Interval=40, Capacity=Duration/Interval+2 };
    struct Sample { uint64_t time; double x,y; };
    Sample samples[Capacity];
    unsigned start,count;
    Trail():start(0),count(0) {}
    void clear() { count=start=0; }
    const Sample& at(unsigned i) const { return samples[(start+i)%Capacity]; }
    bool fresh(uint64_t now) const {
        if(!count) return false;
        uint64_t last=at(count-1).time;
        return now>=last && now-last<=gm::GapMs;
    }
    bool held(uint64_t now) const {
        if(!count) return false;
        const uint64_t last=at(count-1).time;
        return now>=last && now-last>gm::GapMs && now-last<=1000;
    }
    void observe(uint64_t time,bool valid,double x,double y) {
        if(count && time<at(count-1).time) return;
        if(!valid || !__builtin_isfinite(x) || !__builtin_isfinite(y)) { clear(); return; }
        if(!fresh(time)) clear();
        while(count && time-at(0).time>Duration) { start=(start+1)%Capacity; --count; }
        if(count && (time==at(count-1).time ||
           (count>1 && at(count-1).time-at(count-2).time<Interval))) --count;
        Sample sample={time,x,y};
        samples[(start+count++)%Capacity]=sample;
    }
    double peak(uint64_t now) const {
        double best=0;
        for(unsigned i=0;i<count;i++) {
            const Sample &s=at(i);
            if(now>=s.time && now-s.time<=Duration) {
                double g=gm::length(s.x,s.y);
                if(g>best) best=g;
            }
        }
        return best;
    }
    // Use one scale for the entire visible window, including any drive envelope.
    double range(uint64_t now,double history=0) const {
        const double recent=peak(now);
        const double top=history>recent?history:recent;
        if(top<=1) return 1;
        if(top>10) return top;
        const int halves=int(top*2);
        return .5*(halves+(top*2>halves));
    }
    template<class Canvas> void paint(Canvas &out,uint64_t now,int cx,int cy,int radius,double limit) const {
        if(held(now)) {
            const Sample &last=at(count-1);
            out.arc(cx+last.x*radius/limit,cy+last.y*radius/limit,9,0,360,3,0x788290);
            out.text("HELD",cx-radius,cy-radius+12,14,0xadb5c2);
        }
        if(!fresh(now)) return;
        double px=cx,py=cy;
        bool first=true;
        for(unsigned i=0;i<count;i++) {
            const Sample &s=at(i);
            if(now-s.time>Duration) continue;
            const double scale=radius/limit;
            double x=cx+s.x*scale,y=cy+s.y*scale;
            double f=1-double(now-s.time)/Duration;
            if(!first) out.segment(px,py,x,y,2+5*f,0xff4639,f*(.4+.6*f));
            px=x; py=y; first=false;
        }
        out.arc(px,py,9,0,360,8,0xff3934);
        out.box(px-6,py-6,12,12,0xf4f6fa,6);
    }
};
}
#endif
