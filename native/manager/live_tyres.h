#pragma once
#include "canvas.h"
#include "lab.h"
#include "tyres.h"

namespace suprapro {
inline void drawTyres(Canvas &out,const snapshot &s,const Settings &opts,const Tyres &tyres) {
    out.text("Tyre diagnostics",24,33,26,ink);
    out.text(tyres.route,280,34,19,muted);
    char summary[64];
    snprintf(summary,sizeof summary,"Requests %u    Sent %u",tyres.requested,tyres.handedOff);
    out.text(summary,546,34,19,muted);
    snprintf(summary,sizeof summary,"Failed %u    Other source %u",tyres.failed,tyres.otherSource);
    out.text(summary,1256,34,19,muted,Right);

    // Reuse the dashboard's four independent pressure and temperature pairs.
    const Trail trail;
    const BoostHistory peak(s.time);
    Frame<Canvas> frame={out,s,opts,trail,false,false,peak,{}};
    frame.panel(22,65,508,344);
    LabFrame<Canvas> lab(frame);
    lab.wheelHeader(46,90,460);
    lab.wheels(276,194,137,155,true);

    frame.panel(546,65,712,344);
    out.text("REPORT",570,90,15,muted);
    out.text("COUNT",910,90,15,muted,Right);
    out.text("AGE (ms)",1060,90,15,muted,Right);
    out.text("STATE",1234,90,15,muted,Right);
    out.box(570,113,664,1,divider);
    const struct { unsigned id; const char *name; } rows[]={
        {Tyres::Units,"Units"},{Tyres::Status,"Status"},
        {Tyres::Pressure,"Pressure"},{Tyres::Temperature,"Temperature"}
    };
    char buf[32];
    int y=151;
    for(const auto &row:rows) {
        const bool config=row.id==Tyres::Units && tyres.usingCdsUnits(s.time);
        const unsigned count=config?tyres.cdsUnitReports():tyres.count(row.id);
        const uint64_t age=config?tyres.cdsUnitsAge(s.time):tyres.age(s.time,row.id);
        const bool usable=config || tyres.available(s.time,row.id);
        const bool fresh=config || tyres.fresh(s.time,row.id);
        if(config) snprintf(buf,sizeof buf,"CDS");
        else snprintf(buf,sizeof buf,"%03X",row.id);
        out.text(buf,570,y,18,muted,Left,true);
        out.text(config?"iDrive units":row.name,633,y,21,ink);
        snprintf(buf,sizeof buf,"%u",count);
        out.text(buf,910,y,22,ink,Right,true);
        snprintf(buf,sizeof buf,age>99999?"99999+":"%u",unsigned(age));
        out.text(age==UINT64_MAX?"–":buf,1060,y,22,muted,Right,true);
        bool partial=false;
        if(row.id==Tyres::Pressure || row.id==Tyres::Temperature) {
            const int first=row.id==Tyres::Pressure?FL_P:FL_T;
            for(int wheel=0;wheel<4;wheel++) if(!(s.valid&BIT(first+wheel*2))) partial=true;
        }
        const char *state=config?"Configured":!count?"Waiting":age>Tyres::MaxAgeMs?"Expired":
                          !usable?"Unavailable":partial?"Partial":fresh?"Fresh":"Held";
        out.text(state,1234,y,20,!count?muted:fresh && !partial?green:amber,Right);
        y+=54;
    }
    out.box(570,351,664,1,divider);
    const bool held=(!tyres.fresh(s.time,Tyres::Pressure) && tyres.available(s.time,Tyres::Pressure)) ||
                    (!tyres.fresh(s.time,Tyres::Temperature) && tyres.available(s.time,Tyres::Temperature));
    out.text(held?"Held readings expire after 30 s. Wheel readings may be older.":
                  "Age tracks incoming reports. Wheel readings may be older.",570,380,18,muted);
}
}
