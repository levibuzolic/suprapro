#pragma once
#include "canvas.h"
#include "telemetry.h"
#include "lab.h"
#include "panel_history.h"

namespace suprapro {
// Eight seconds of dashboard observations, sampled in 50 ms slots. The
// masks distinguish an unavailable input from a measured zero or open switch.
struct LiveTrace {
    PanelHistory panels;
    InputTrace history={};
    uint8_t mask[InputTrace::Steps+1]={};
    uint64_t last=0;

    void observe(const snapshot &s,int brakeContact=-1) {
        panels.observe(s);
        constexpr int end=InputTrace::Steps;
        constexpr int interval=InputTrace::Interval;
        uint64_t slots=s.time<last?end+1:s.time/interval-last/interval;
        if(slots) {
            int shift=slots>end?end+1:int(slots);
            for(int i=0;i<=end-shift;i++) {
                history.samples[i]=history.samples[i+shift];
                mask[i]=mask[i+shift];
            }
            for(int i=end+1-shift;i<end;i++) mask[i]=0;
            // A normal 51 ms frame can straddle two slot boundaries. Hold
            // the previous observation in that slot only, never across a stall.
            if(shift==2 && s.time-last<2*interval) {
                history.samples[end-1]=history.samples[end-2];
                mask[end-1]=mask[end-2];
            }
        }
        last=s.time;
        // A brake contact is binary and is never expressed as a percentage.
        history.samples[end]={s.value[BOOST],s.value[PEDAL],brakeContact==1?1.:0.};
        mask[end]=uint8_t((s.valid&(BIT(BOOST)|BIT(PEDAL))) | (brakeContact>=0?BIT(BRAKE):0));
    }
};

inline void drawLab(Canvas &out,const View &view,const Settings &opts,const Trail &trail,
                    const LiveTrace &trace,LabPage page,int brakeContact=-1) {
    Frame<Canvas> frame={out,view.s,opts,trail,false,false,view.peak,{}};
    LabFrame<Canvas>(frame,trace.mask,brakeContact).instruments(page,trace.history);
}
}
