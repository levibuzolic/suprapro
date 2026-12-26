// Compile the same layout for the target ABI without needing QNX Screen.
#include "frame.h"
struct Probe {
    unsigned labels,segments;
    double opacity;
    void box(double,double,double,double,unsigned,double=0) {}
    void arc(double,double,double,double,double,double,unsigned,sport::Sweep=sport::Flat) {}
    void text(const char*,int,int,int,unsigned,sport::Align=sport::Left,bool=false) { ++labels; }
    void scaleLabel(const char*,int,int,double,double,unsigned) {}
    void tick(int,int,double,double,double,double,unsigned) {}
    void segment(double,double,double,double,double,unsigned,double alpha) {
        ++segments; opacity=alpha;
    }
    void icon(int,int,int,unsigned) {}
};
template struct sport::Frame<Probe>;

#if __STDC_HOSTED__
#include <cassert>
#include <cmath>
int main() {
    using namespace sport;
    Settings cfg;
    assert(cfg.temperature==Celsius && cfg.boost==Psi && cfg.speed==Kmh);
    assert(fabs(cfg.velocity(60)-96.56064)<.00001);
    cfg.speed=Mph; cfg.temperature=Fahrenheit;
    assert(cfg.velocity(60)==60 && cfg.degrees(100)==212);
    assert(fabs(pressure(14.5037738,Bar)-1)<.00001);
    assert(fabs(pressure(14.5037738,KPa)-100)<.00001);
    Trail trail;
    for(unsigned t=0;t<=10000;t++) {
        trail.observe(t,true,.5,.4);
        assert(trail.count<=Trail::Capacity);
    }
    assert(trail.at(0).time>=5000 && trail.fresh(10250) && !trail.fresh(10251));
    Probe probe={};
    trail.paint(probe,10000,0,0);
    assert(probe.segments>100 && probe.opacity==1);
    unsigned n=trail.count;
    trail.observe(10000,true,.9,0);
    trail.observe(9900,true,.2,0);
    assert(trail.count==n && trail.at(n-1).x==.9);
    assert(fabs(trail.peak(10000)-.9)<.0001);
    trail.observe(10251,true,.5,0);
    assert(trail.count==1);
    trail.observe(10252,false,0,0);
    assert(!trail.count);
    trail.observe(10253,true,NAN,0);
    assert(!trail.count);
    snapshot data={};
    Frame<Probe> frame={probe,data,cfg,trail,false,false,21.5,{}};
    for(int page=0;page<3;page++) frame.render(page);
    assert(probe.labels>60);
}
#endif
