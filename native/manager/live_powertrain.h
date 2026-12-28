#pragma once
#include "auxiliary.h"
#include "canvas.h"

namespace suprapro {

// Three aligned instruments share the same RPM strip, value baseline and units.
// The bars show instrument ranges, not vehicle warning thresholds.
struct Powertrain {
    Canvas &out;
    const snapshot &s;
    const Settings &opts;
    const Diagnostics &info;
    char buf[32];

    bool present(unsigned ch) const { return (s.valid&BIT(ch))!=0; }

    const char *failure(unsigned ch) {
        if(present(ch)) return nullptr;
        switch(info.issue[ch]) {
        case Issue::None: return nullptr;
        case Issue::Timeout: return "Timeout";
        case Issue::NoMatch: return "No match";
        case Issue::BadLength: return "Bad length";
        case Issue::OutOfRange: return "Out of range";
        case Issue::Rejected:
            if(!info.nrc[ch]) return "Rejected";
            snprintf(buf,sizeof buf,"NRC 0x%02X",unsigned(info.nrc[ch]));
            return buf;
        default: return "Invalid";
        }
    }
    const char *value(unsigned ch,double n,int digits) {
        if(!present(ch)) return "–";
        snprintf(buf,sizeof buf,"%.*f",digits,n);
        return buf;
    }
    void header(const BoostHistory &peak) {
        const Trail trail;
        Frame<Canvas> f={out,s,opts,trail,!present(RPM),false,peak,{}};
        f.header();
    }
    void mainValue(int x,const char *name,const char *units,unsigned ch,double n,int digits) {
        out.box(x,48,402,362,surface,PanelRadius);
        out.text(name,x+24,81,20,muted);
        out.text(units,x+378,81,18,muted,Right);
        if(const char *error=failure(ch)) out.text(error,x+201,157,30,amber,Centre);
        else out.text(value(ch,n,digits),x+201,157,82,present(ch)?ink:dim,Centre,true);
        out.box(x+24,321,354,1,divider);
    }
    void gauge(int x,unsigned ch,double fraction,Color col) {
        int fill=present(ch)?int(std::min(1.,std::max(0.,fraction))*354+.5):0;
        out.bar(x+24,225,354,BarHeight,BarRadius,fill,track,col);
    }
    void row(int x,int n,const char *name,unsigned ch,double v,int digits,const char *units) {
        int y=282+79*n;
        out.text(name,x+24,y,20,muted);
        if(const char *error=failure(ch)) {
            out.text(error,x+378,y,19,amber,Right);
            return;
        }
        out.text(value(ch,v,digits),x+328,y,36,present(ch)?ink:dim,Right,true);
        out.text(units,x+339,y,16,muted);
    }
    void temperature(int x,const char *name,unsigned ch,double top) {
        mainValue(x,name,opts.degreeUnit(),ch,opts.degrees(s.value[ch]),0);
        gauge(x,ch,s.value[ch]/top,blue);
    }
    void tempRow(int x,int n,const char *name,unsigned ch) {
        row(x,n,name,ch,opts.degrees(s.value[ch]),0,opts.degreeUnit());
    }
};

inline void drawCooling(Canvas &out,const View &view,const Settings &opts) {
    Powertrain p={out,view.s,opts,view.info,{}};
    const snapshot &s=view.s;
    p.header(view.peak);

    p.temperature(22,"Engine oil",OIL,150);
    p.row(22,0,"Oil pressure",PRESSURE,pressure(s.value[PRESSURE],opts.oil),precision(opts.oil),unit(opts.oil));
    p.tempRow(22,1,"Gearbox",TRANS);

    p.temperature(438,"Coolant",COOLANT,150);
    p.tempRow(438,0,"Radiator outlet",RADIATOR);
    p.row(438,1,"Fan request",RADIATOR_FAN_REQUEST,s.value[RADIATOR_FAN_REQUEST],1,"%");

    // The feedback byte and target have no confirmed nonzero RPM conversion.
    p.mainValue(854,"Turbo pump speed","raw",TURBO_PUMP_ACTUAL,s.value[TURBO_PUMP_ACTUAL],0);
    p.gauge(854,TURBO_PUMP_ACTUAL,s.value[TURBO_PUMP_ACTUAL]/255.,ink);
    p.row(854,0,"Speed target",TURBO_PUMP_TARGET,s.value[TURBO_PUMP_TARGET],0,"raw");
    p.row(854,1,"Pump current",TURBO_PUMP_CURRENT,s.value[TURBO_PUMP_CURRENT],1,"A");
}

inline void drawFuel(Canvas &out,const View &view,const Settings &opts) {
    Powertrain p={out,view.s,opts,view.info,{}};
    const snapshot &s=view.s;
    p.header(view.peak);

    p.temperature(22,"Intake air",INTAKE,100);
    p.tempRow(22,0,"Outside air",OUTSIDE);
    p.tempRow(22,1,"Pre-throttle",PRE_THROTTLE);

    p.mainValue(438,"Boost",unit(opts.boost),BOOST,pressure(s.value[BOOST],opts.boost),precision(opts.boost));
    const BoostRange range=opts.scale.range(opts.boost);
    const auto pos=[&](double psi) { return 462+int((range.angle(psi)-135.)*354./270.+.5); };
    int zero=pos(0),end=pos(s.value[BOOST]);
    out.box(462,225,354,BarHeight,track,BarRadius);
    if(p.present(BOOST))
        out.box(std::min(zero,end),225,std::abs(end-zero),BarHeight,end>zero?blue:ink,BarRadius);
    out.box(zero-1,220,2,20,ink);
    p.row(438,0,"Manifold",MANIFOLD,pressure(s.value[MANIFOLD],opts.boost),precision(opts.boost),unit(opts.boost));
    // AFR and lambda are two views of the same fresh, range-checked reply.
    out.text("AFR",462,361,18,muted);
    out.text(p.value(AFR,s.value[AFR],1),601,361,36,p.present(AFR)?ink:dim,Right,true);
    out.box(623,339,1,44,divider);
    out.text("Lambda",645,361,18,muted);
    out.text(p.value(AFR,s.value[AFR]/14.7,2),816,361,36,p.present(AFR)?ink:dim,Right,true);

    // Rail pressure is unrelated to manifold boost. Use the pressure unit
    // selected for oil and round to whole units for the 500 bar range.
    p.mainValue(854,"Fuel rail",unit(opts.oil),RAIL_ACTUAL,pressure(s.value[RAIL_ACTUAL],opts.oil),0);
    p.gauge(854,RAIL_ACTUAL,s.value[RAIL_ACTUAL]/7251.9,ink);
    p.row(854,0,"Rail target",RAIL_TARGET,pressure(s.value[RAIL_TARGET],opts.oil),0,unit(opts.oil));
    p.tempRow(854,1,"Fuel temperature",FUEL_TEMP);
}
}
