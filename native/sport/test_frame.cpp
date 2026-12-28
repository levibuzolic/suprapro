// Compile the same layout for the target ABI without needing QNX Screen.
#include "lab.h"
struct Probe {
    unsigned labels,segments,pointers,peaks;
    double opacity;
    void box(double,double,double,double,unsigned,double=0) {}
    int fills[2];
    void bar(int,int,int,int,int,int fill,unsigned,unsigned active) {
        fills[active==sport::red]=fill;
    }
    void verticalBar(int x,int y,int w,int h,int radius,int fill,unsigned track,unsigned active) {
        bar(x,y,h,w,radius,fill,track,active);
    }
    void arc(double,double,double,double,double,double,unsigned,sport::Sweep=sport::Flat) {}
    void text(const char*,int,int,int,unsigned,sport::Align=sport::Left,bool=false) { ++labels; }
    void scaleLabel(const char*,int,int,double,double,unsigned) {}
    void tick(int,int,double,double start,double,double,unsigned) {
        if(start==152) ++pointers;
    }
    void pointer(int,int,double,double radius,double,double,unsigned col) {
        if(col==sport::amber && radius>180) ++peaks;
    }
    void segment(double,double,double,double,double,unsigned,double alpha) {
        ++segments; opacity=alpha;
    }
    void icon(int,int,int,unsigned) {}
};
template struct sport::Frame<Probe>;
template struct sport::LabFrame<Probe>;

#if __STDC_HOSTED__
#include <cassert>
#include <cmath>
int main() {
    using namespace sport;
    BoostScale scale;
    assert(scale.range(Psi).angle(-5)==135 && scale.range(Psi).angle(0)==202.5 && scale.range(Psi).angle(15)==405);
    const BoostRange bar=scale.range(Bar),kpa=scale.range(KPa);
    assert(bar.low==-.3 && bar.high==1 && kpa.low==-30 && kpa.high==100);
    assert(bar.displayAngle(-.3)==135 && kpa.displayAngle(100)==405);
    assert(bar.angle(14)<405 && bar.angle(14.51)==405 && kpa.angle(-4.36)==135);
    for(int psi=-5;psi<=15;++psi) assert(fabs(bar.angle(psi)-kpa.angle(psi))<1e-9);
    assert(!scale.set(14,10) && !scale.set(61,25) && !scale.set(20,-1) && !scale.set(20,20));
    assert(scale.maximum==15 && scale.highMark==0);
    assert(scale.set(15,0) && scale.highMark==0);
    assert(scale.set(45,18) && scale.range(Psi).angle(45)==405 && scale.range(Psi).angle(0)==162);
    assert(scale.range(Bar).high==pressure(45,Bar) && scale.range(KPa).high==pressure(45,KPa));
    assert(scale.range(Bar).angle(18)<405 && scale.range(Bar).angle(45)==405);
    assert(scale.range(Psi).angle(-20)==135 && scale.range(Psi).angle(55)==405);
    Settings cfg;
    assert(cfg.temperature==Celsius && cfg.boost==Psi && cfg.speed==Kmh);
    assert(fabs(cfg.velocity(60)-96.56064)<.00001);
    cfg.speed=Mph; cfg.temperature=Fahrenheit;
    assert(cfg.velocity(60)==60 && cfg.degrees(100)==212);
    assert(fabs(pressure(14.5037738,Bar)-1)<.00001);
    assert(fabs(pressure(14.5037738,KPa)-100)<.00001);
    const tires::Settings limits=tires::defaults();
    assert(tyreColour(limits,40,false)==dim && tyreColour(limits,NAN,true)==dim);
    assert(tyreColour(limits,15,true)==blue && tyreColour(limits,59.5,true)==red);
    assert(tyreColour(limits,40,true)!=tyreColour(limits,40.5,true));
    for(int c=21;c<60;c++) {
        Color shade=tyreColour(limits,c,true);
        assert(shade!=tyreColour(limits,c-1,true));
        if(c>=35 && c<=50) {
            unsigned g=(shade>>8)&255;
            assert(g>(shade>>16) && g>(shade&255));
        }
    }
    Trail trail;
    for(unsigned t=0;t<=10000;t++) {
        trail.observe(t,true,.5,.4);
        assert(trail.count<=Trail::Capacity);
    }
    assert(trail.at(0).time>=5000 && trail.fresh(10250) && !trail.fresh(10251));
    Probe probe={};
    assert(trail.range(10000)==1 && trail.range(10000,1.5)==1.5 && trail.range(10000,1.51)==2);
    trail.paint(probe,10000,0,0,132,trail.range(10000));
    assert(probe.segments>100 && probe.opacity==1);
    unsigned n=trail.count;
    trail.observe(10000,true,.9,0);
    trail.observe(9900,true,.2,0);
    assert(trail.count==n && trail.at(n-1).x==.9);
    assert(fabs(trail.peak(10000)-.9)<.0001);
    trail.observe(10251,true,.5,0);
    assert(trail.count==1);
    trail.observe(10252,true,1.2,1.6);
    assert(trail.range(10252)==2 && trail.range(15253)==1);
    trail.observe(10252,false,0,0);
    assert(!trail.count);
    trail.observe(10253,true,NAN,0);
    assert(!trail.count);
    snapshot data={};
    BoostHistory peak(31000);
    peak.sample(1000,28); // expired exactly at the window boundary
    peak.sample(31001,29);
    peak.sample(31000,NAN);
    assert(!peak.valid);
    peak.sample(1001,-3);
    assert(peak.valid && peak.psi==-3);
    peak.sample(31000,18);
    peak.sample(3000,21);
    peak.sample(31000,18);
    assert(peak.psi==21);
    data.value[BOOST]=21;
    Frame<Probe> frame={probe,data,cfg,trail,false,false,peak,{}};
    frame.dial();
    cfg.sweep=Round;
    frame.dial();
    assert(probe.pointers==0 && probe.peaks==2);
    cfg.sweep=Flat;
    frame.dial();
    assert(probe.pointers==1 && probe.peaks==3);
    for(int percent=0;percent<=100;percent++) {
        data.value[PEDAL]=percent;
        data.value[BRAKE]=100-percent;
        frame.pedals();
        assert(probe.fills[0]==(220*percent+50)/100);
        assert(probe.fills[1]==(220*(100-percent)+50)/100);
    }
    for(int page=0;page<3;page++) frame.render(page);
    assert(probe.labels>60);
    LabFrame<Probe> lab(frame);
    InputTrace history={};
    history.samples[1].boost=-6.2;
    history.samples[2].boost=18.3;
    history.samples[2].pedal=11;
    cfg.boost=Psi;
    assert(lab.traceAxis(history,0,BOOST).low==-8 && lab.traceAxis(history,0,BOOST).high==20);
    assert(lab.traceAxis(history,1,PEDAL).high==20 && lab.traceAxis(history,2,BRAKE).high==10);
    uint8_t mask[InputTrace::Steps+1]={};
    mask[1]=BIT(BOOST);
    LabFrame<Probe> sparse(frame,mask);
    assert(sparse.traceAxis(history,0,BOOST).high==0 && sparse.traceAxis(history,2,BRAKE).high==1);
    for(int percent=0;percent<=100;percent++) {
        data.value[PEDAL]=percent;
        data.value[BRAKE]=100-percent;
        lab.shift();
        assert(probe.fills[0]==(210*percent+50)/100);
        assert(probe.fills[1]==(210*(100-percent)+50)/100);
    }
    assert(dashboardTab(TabLeft-1,451)==-1 && dashboardTab(Width-TabLeft,451)==-1);
    for(int i=0;i<TabCount;i++) {
        assert(dashboardTab(TabLeft+i*TabWidth,426)==i);
        assert(dashboardTab(TabLeft+(i+1)*TabWidth-1,479)==i);
    }
    for(int i=0;i<LabCount;i++) {
        lab.render(i,history);
    }
    probe.segments=0;
    lab.trace(history);
    assert(probe.segments==3*InputTrace::Steps && probe.opacity==1);
    frame.stale=true;
    probe.segments=0;
    lab.trace(history);
    assert(probe.segments==0);
}
#endif
