#pragma once
// Synthetic samples only. The same clock drives the Mac and Manager demos.
#include <algorithm>
#include <cmath>
#include "lab.h"
#include "scene.h"

namespace preview {
// Vary the height of successive pulls so old peaks visibly age out.
inline double boostPsi(double phase,Scene scene) {
    if(scene==Hot) return 21.5;
    return (17+2*cos(phase/8))*(.5+.5*sin(phase))-5;
}

inline sport::InputTrace::Sample inputs(double phase,Scene scene) {
    double load=.5+.5*sin(phase);
    return {boostPsi(phase,scene),scene==Hot?100.:round(100*load),round(std::max(0.,33-90*load))};
}

inline snapshot drive(double t,Scene scene,uint64_t now) {
    snapshot s={};
    s.time=now;
    if(scene==Missing) return s;
    const bool hot=scene==Hot;
    auto sample=inputs(t,scene);
    double load=.5+.5*sin(t), boost=sample.boost;
    put(&s,BOOST,boost); put(&s,RPM,hot?6400:1400+4900*load);
    put(&s,SPEED,(50+68*load)/1.609344); put(&s,PEDAL,sample.pedal);
    put(&s,BRAKE,sample.brake);
    put(&s,AFR,14.7-load*2.4); put(&s,PRESSURE,hot?12:35+43*load);
    put(&s,INTAKE,hot?86:33+11*load); put(&s,OUTSIDE,23);
    put(&s,OIL,hot?149:99+5*load); put(&s,COOLANT,hot?127:94);
    put(&s,TRANS,hot?137:78); put(&s,RADIATOR,81);
    for(int i=0;i<4;i++) {
        put(&s,FL_P+i*2,34.1+.4*i);
        put(&s,FL_T+i*2,hot?101+i:32+i*3);
    }
    s.updated=s.valid;
    return s;
}

struct Simulation {
    snapshot s;
    sport::Trail trail;
    sport::BoostHistory peak;
    sport::InputTrace trace{};

    Simulation(uint64_t ms,Scene scene,bool plotInputs)
        :peak(ms+sport::BoostHistory::Duration) {
        double t=scene==Stale?1.:ms*.0008;
        s=drive(t,scene,ms+1000);
        // A minute-long synthetic temperature cycle. Keep the 3 °C wheel
        // offsets visible through the cold, warm and hot transitions.
        if(scene==Drive) {
            double phase=(double(ms)-1000)*6.283185307179586/60000;
            double change=15*sin(phase)+5*(1-cos(phase));
            for(int i=0;i<4;i++) s.value[FL_T+2*i]+=change;
        }
        // Deterministic 20 Hz fixture. Replay a rolling window of source
        // timestamps so pausing and changing layout never adds a sample.
        s.time=ms+sport::Trail::Duration;
        if(scene!=Missing && scene!=Stale) {
            for(uint64_t at=ms-ms%50;at<=s.time;at+=50) {
                double phase=(double(at)-sport::Trail::Duration)*.0008;
                trail.observe(at,true,.72*sin(2*phase),.43*cos(phase));
            }
        }
        // Replay a full 30 seconds including the lead-in before launch.
        // A stale fixture has a held reading but no fresh boost samples.
        if(scene==Drive || scene==Hot) {
            for(uint64_t at=ms-ms%50+50;at<peak.now;at+=50) {
                double phase=(double(at)-sport::BoostHistory::Duration)*.0008;
                peak.sample(at,boostPsi(phase,scene));
            }
            peak.sample(peak.now,s.value[BOOST]);
        }
        if(plotInputs && (scene==Drive || scene==Hot)) {
            for(int i=0;i<=trace.Steps;i++) {
                double offset=(i-trace.Steps)*trace.Interval;
                trace.samples[i]=inputs(t+offset*.0008,scene);
            }
        }
    }
};
}
