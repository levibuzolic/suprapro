#pragma once
#include "canvas.h"
#include "simulation.h"

namespace suprapro {
enum { SportCount=SportTabs, Pages=TabCount };
struct Demo {
    int page=0;
    bool paused=false;
    uint64_t elapsed=1000;

    void turn(int steps) { page=(page+Pages+steps%Pages)%Pages; }
    bool draw(uint32_t *pixels,preview::Scene scene=preview::Drive,const Settings &settings=Settings()) const {
        Canvas canvas(pixels);
        preview::Simulation sim(elapsed,scene,page==SportCount+Trace);
        sport::Frame<Canvas> frame={canvas,sim.s,settings,sim.trail,scene==preview::Missing,
                                    scene==preview::Stale,sim.peak,{}};
        if(page<SportCount) frame.render(page);
        else LabFrame<Canvas>(frame).render(page-SportCount,sim.trace);
        // Keep the synthetic origin unmistakable, including when paused.
        canvas.box(Width-TabLeft,427,TabLeft,53,surface);
        canvas.text(paused?"DEMO PAUSED":"SIMULATED",Width-TabLeft/2,453,20,amber,Centre);
        return !canvas.missingGlyph;
    }
};
}
