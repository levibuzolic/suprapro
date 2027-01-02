#pragma once
#include "canvas.h"

namespace suprapro {
// Snapshot history only. Each bin keeps the last displayed sample in its
// half-second, never an extra vehicle request or an interpolated value.
struct PanelHistory {
    enum { Step=500, Count=60, Signals=7 };
    struct Bin {
        uint64_t time;
        unsigned valid;
        float value[Signals];
    };
    Bin bins[Count]={};
    uint64_t last=0;
    static unsigned signal(unsigned i) {
        static const unsigned channels[Signals]={OIL,COOLANT,TRANS,PRESSURE,INTAKE,OUTSIDE,AFR};
        return channels[i];
    }
    void observe(const snapshot &s) {
        if(s.time<last) *this=PanelHistory{};
        last=s.time;
        const uint64_t slot=last/Step;
        Bin &b=bins[slot%Count];
        b.time=slot;
        b.valid=0;
        for(unsigned i=0;i<Signals;i++) {
            unsigned ch=signal(i);
            if(!(s.valid&BIT(ch)) || !std::isfinite(s.value[ch])) continue;
            b.value[i]=float(s.value[ch]);
            b.valid|=1u<<i;
        }
    }
    void paint(Canvas &out,unsigned ch,int x,int bottom,int width,int height) const {
        unsigned idx=0;
        while(idx<Signals && signal(idx)!=ch) ++idx;
        if(idx==Signals) return;
        const uint64_t now=last/Step;
        // Temperature bars have a local scale with a minimum span to keep
        // one-degree quantisation quiet. Pressure uses a fixed origin.
        double lo=0,hi=0;
        unsigned n=0;
        const Bin *samples[Count]={};
        for(unsigned age=0;age<Count && age<=now;age++) {
            const Bin &b=bins[(now-age)%Count];
            if(b.time!=now-age || !(b.valid&(1u<<idx))) continue;
            samples[Count-1-age]=&b;
            double v=b.value[idx];
            if(!n || v<lo) lo=v;
            if(!n || v>hi) hi=v;
            ++n;
        }
        if(n<2) return;
        if(ch==PRESSURE) { lo=0; hi=std::max(hi,90.); }
        else {
            double mid=(hi+lo)*.5;
            double span=std::max((hi-lo)*1.25,ch==AFR?4.:12.);
            lo=mid-span*.5; hi=mid+span*.5;
        }
        for(int i=0;i<Count;i++) {
            if(!samples[i]) continue;
            double level=(samples[i]->value[idx]-lo)/(hi-lo);
            int h=std::max(2,int(level*height+.5));
            int l=x+i*width/Count,r=x+(i+1)*width/Count;
            out.box(l,bottom-h,r-l-1,h,blend(surface,blue,.055+.145*i/(Count-1)),1);
        }
    }
};
}
