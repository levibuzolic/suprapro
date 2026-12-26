#ifndef SUPRALINK_SPORT_TRAIL_H
#define SUPRALINK_SPORT_TRAIL_H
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
    template<class Canvas> void paint(Canvas &out,uint64_t now,int cx,int cy,int radius) const {
        if(!fresh(now)) return;
        double px=cx,py=cy;
        bool first=true;
        for(unsigned i=0;i<count;i++) {
            const Sample &s=at(i);
            if(now-s.time>Duration) continue;
            double g=gm::length(s.x,s.y), scale=radius/(g>1.5?g:1.5);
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
