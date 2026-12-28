#pragma once
#include "canvas.h"
#include "telemetry.h"
#include "lab.h"

namespace suprapro {
inline void drawSprint(Canvas &out,const View &view,const Settings &opts,const Trail &trail) {
    const snapshot &s=view.s;

    Frame<Canvas> f={out,s,opts,trail,false,false,view.peak,{}};

    // Five segments per thousand RPM. Each signal ages independently.
    const bool rpm=s.valid&BIT(RPM);
    for(int i=0;i<=7;i++) {
        char label[]={char('0'+i),0};
        out.text(label,45+115*i,39,23,i>=6?red:muted,Centre,true);
    }
    for(int i=0;i<35;i++) {
        const int x=45+23*i;
        Color active=i>=30?red:i>=27?amber:ink;
        int fill=rpm?int((s.value[RPM]-200*i)*19/200+.5):0;
        out.bar(x,66,19,36,BarRadius,std::min(19,fill),i>=30?redZone:track,active);
    }

    f.panel(22,134,380,274);
    f.forces(1068);
    if(!trail.fresh(s.time)) out.text("–",1068,384,26,muted,Centre);

    f.unavailable=!(s.valid&BIT(SPEED));
    out.text(f.num(opts.velocity(s.value[SPEED])),640,245,188,ink,Centre,true);
    out.text(opts.speedUnit(),640,364,26,muted,Centre);

    f.unavailable=!(s.valid&BIT(BOOST));
    out.text("BOOST",48,171,18,muted);
    out.text(unit(opts.boost),376,171,18,muted,Right);
    out.text(f.press(s.value[BOOST],opts.boost),212,244,82,ink,Centre,true);
    const BoostRange range=opts.scale.range(opts.boost);
    const auto position=[&](double psi) { return 48+int((range.angle(psi)-135)*328/270+.5); };
    const int zero=position(0);
    out.box(48,309,328,BarHeight,track,BarRadius);
    if(!f.unavailable) {
        const int end=position(s.value[BOOST]);
        out.box(std::min(zero,end),309,std::abs(end-zero),BarHeight,end>zero?blue:ink,BarRadius);
        if(view.peak.valid) out.pointer(position(view.peak.psi),304,-90,0,10,12,amber);
    }
    out.box(zero-1,304,2,20,ink);
    if(opts.scale.highMark) out.box(position(opts.scale.highMark)-1,304,2,20,red);
    LabFrame<Canvas>(f).peakBoost(48,368);

    f.unavailable=!rpm;
    out.text("RPM",438,150,16,muted);
    out.text(f.num(s.value[RPM]),842,150,24,ink,Right,true);
}
}
