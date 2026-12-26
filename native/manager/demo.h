#pragma once
#include "canvas.h"
#include "simulation.h"

namespace suprapro {
enum { SportCount=3, Pages=SportCount+LabCount };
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
        canvas.box(1030,427,250,53,surface);
        canvas.text(paused?"DEMO PAUSED":"SIMULATED",1155,453,20,amber,Centre);
        return !canvas.missingGlyph;
    }
};
}
