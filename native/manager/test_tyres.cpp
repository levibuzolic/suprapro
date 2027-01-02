#include "tyres.h"
#include <cassert>
#include <cmath>

using suprapro::Tyres;

static uint8_t units[12]={0,0,0,2,0,0,0,3};
static uint8_t status[5]={0,0,0xa0,0,0};
static const uint8_t psi[]={1,84,1,85,1,86,1,88};
static const uint8_t fahrenheit[]={0,72,0,54,0,126,0,36};
static const uint64_t temperatures=BIT(FL_T)|BIT(FR_T)|BIT(RL_T)|BIT(RR_T);

static void metadata(Tyres &t,uint64_t now) {
    t.observe(now,Tyres::Units,units,sizeof units);
    t.observe(now,Tyres::Status,status,sizeof status);
}
static void report(Tyres &t,uint64_t now) {
    metadata(t,now);
    t.observe(now,Tyres::Pressure,psi,sizeof psi);
    t.observe(now,Tyres::Temperature,fahrenheit,sizeof fahrenheit);
}
static void check(const Tyres &t,snapshot &s,uint64_t now,uint64_t expected) {
    s.time=now;
    put(&s,RPM,28500);
    t.apply(s);
    assert(s.valid==(expected|BIT(RPM)) && s.value[RPM]==28500);
}

static void cdsUnits() {
    Tyres t;
    snapshot s={};
    const unsigned p=Tyres::Pressure,temp=Tyres::Temperature;
    auto update=[&](uint64_t now) {
        t.observe(now,Tyres::Status,status,sizeof status);
        t.observe(now,p,psi,sizeof psi);
        t.observe(now,temp,fahrenheit,sizeof fahrenheit);
    };
    // Reproduce gateway reports without C1F. Late units never revive samples.
    update(100);
    check(t,s,100,0);
    assert(!t.usingCdsUnits(100) && t.cdsUnitsAge(100)==UINT64_MAX);
    t.observeCdsUnits(101,3,2);
    assert(t.usingCdsUnits(101) && !t.usingCdsUnits(100));
    check(t,s,101,0);
    update(102);
    check(t,s,102,WHEEL_BITS);
    assert(s.value[FL_P]==34 && s.value[RL_T]==30);
    assert(!t.count(Tyres::Units) && !t.fresh(102,Tyres::Units));
    assert(t.cdsUnitReports()==1 && t.cdsUnitsAge(102)==1);

    // Configuration events are change-only. Status and measurements still expire.
    check(t,s,3603,WHEEL_BITS);
    assert(!t.fresh(3603,p) && t.available(3603,p));
    check(t,s,30102,WHEEL_BITS);
    check(t,s,30103,0);
    t.observe(31000,p,psi,sizeof psi);
    t.observe(31001,Tyres::Status,status,sizeof status);
    check(t,s,31001,0);
    update(31002);
    check(t,s,31002,WHEEL_BITS);
    t.observe(31003,Tyres::Status,nullptr,0);
    check(t,s,31003,0);
    update(31004);
    t.clear();
    check(t,s,31005,0);
    update(31006);
    check(t,s,31006,WHEEL_BITS);

    // A unit change withdraws the affected samples until new measurements arrive.
    t.observeCdsUnits(31007,2,2);
    check(t,s,31007,temperatures);
    const uint8_t kpa[]={9,96,9,96,9,96,9,96};
    t.observe(31008,p,kpa,sizeof kpa);
    check(t,s,31008,WHEEL_BITS);
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001);
    t.observeCdsUnits(31009,1,1);
    check(t,s,31009,0);
    const uint8_t bar[]={0,24,0,24,0,24,0,24};
    t.observe(31010,p,bar,sizeof bar);
    t.observe(31010,temp,fahrenheit,sizeof fahrenheit);
    check(t,s,31010,WHEEL_BITS);
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001 && s.value[FL_T]==32);
    t.observeCdsUnits(31008,3,2);
    assert(t.cdsUnitReports()==3 && t.cdsUnitsAge(31010)==1);
    check(t,s,31010,WHEEL_BITS);
    t.observeCdsUnits(31011,0,0);
    check(t,s,31011,0);
    t.observeCdsUnits(31012,4,1);
    update(31013);
    check(t,s,31013,0);
    t.observeCdsUnits(31014,3,3);
    assert(!t.usingCdsUnits(31014));
    update(31015);
    check(t,s,31015,0);

    // Direct units take priority. Never fall back to older conflicting settings.
    t.observeCdsUnits(32000,1,1);
    update(32001);
    t.observe(32002,Tyres::Units,units,sizeof units);
    assert(!t.usingCdsUnits(32002));
    check(t,s,32002,0);
    update(32003);
    check(t,s,32003,WHEEL_BITS);
    assert(s.value[FL_P]==34 && s.value[RL_T]==30);
    update(63000);
    check(t,s,63000,0);
    t.observeCdsUnits(63001,3,2);
    update(63002);
    check(t,s,63002,WHEEL_BITS);
    t.observe(63003,Tyres::Units,nullptr,0);
    update(63004);
    check(t,s,63004,0);
    t.observeCdsUnits(63005,3,2);
    assert(!t.usingCdsUnits(63005));
    update(94000);
    check(t,s,94000,WHEEL_BITS);
    metadata(t,94001);
    check(t,s,94001,WHEEL_BITS);
    update(94002);
    t.observeCdsUnits(94003,0,0);
    check(t,s,94003,WHEEL_BITS);
}

static void slowStatus() {
    Tyres t;
    snapshot s={};
    t.observeCdsUnits(0,3,2);
    t.observe(100,Tyres::Status,status,sizeof status);
    t.observe(200,Tyres::Pressure,psi,sizeof psi);
    t.observe(200,Tyres::Temperature,fahrenheit,sizeof fahrenheit);
    // A late direct unit report agrees with CDS. Keep the old timestamps.
    t.observe(8000,Tyres::Units,units,sizeof units);
    check(t,s,8000,WHEEL_BITS);
    assert(t.age(8000,Tyres::Pressure)==7800);
    t.observe(25000,Tyres::Pressure,psi,sizeof psi);
    t.observe(25000,Tyres::Temperature,fahrenheit,sizeof fahrenheit);
    check(t,s,30100,WHEEL_BITS);
    check(t,s,30101,0);
    t.observe(31000,Tyres::Status,status,sizeof status);
    check(t,s,31000,0);
    assert(t.maxGap(Tyres::Status)==30900 && t.maxGap(Tyres::Pressure)==24800);
    t.observe(32000,Tyres::Pressure,psi,sizeof psi);
    t.observe(32000,Tyres::Temperature,fahrenheit,sizeof fahrenheit);
    // Direct units expire and matching CDS takes over.
    check(t,s,38001,WHEEL_BITS);
    t.observe(39000,Tyres::Status,nullptr,0);
    check(t,s,39000,0);
}

static void suspension() {
    Tyres t;
    snapshot s={};
    report(t,100);
    check(t,s,100,WHEEL_BITS);
    t.resume();
    check(t,s,101,0);
    assert(t.count(Tyres::Pressure)==1 && t.age(101,Tyres::Pressure)==UINT64_MAX);
    t.observe(2000,Tyres::Pressure,psi,sizeof psi);
    metadata(t,2010);
    check(t,s,2010,0);
    assert(!t.maxGap(Tyres::Pressure) && !t.maxGap(Tyres::Status));
    report(t,2020);
    check(t,s,2020,WHEEL_BITS);
    assert(t.maxGap(Tyres::Pressure)==20);
    t.observeCdsUnits(2030,3,2);
    t.resume();
    assert(!t.usingCdsUnits(2031) && t.cdsUnitsAge(2031)==UINT64_MAX);
    t.observe(2032,Tyres::Status,status,sizeof status);
    t.observe(2033,Tyres::Temperature,fahrenheit,sizeof fahrenheit);
    check(t,s,2033,0);
    t.observeCdsUnits(2034,3,2);
    assert(t.usingCdsUnits(2034) && t.cdsUnitReports()==2);
    check(t,s,2034,0);
    t.observe(2040,Tyres::Temperature,fahrenheit,sizeof fahrenheit);
    check(t,s,2040,temperatures);
}

int main() {
    suspension();
    slowStatus();
    // Matching units arriving after an actual metadata outage need a new sample.
    {
        Tyres late;
        snapshot frame={};
        metadata(late,0);
        late.observe(25000,Tyres::Status,status,sizeof status);
        late.observe(25000,Tyres::Pressure,psi,sizeof psi);
        check(late,frame,30001,0);
        late.observeCdsUnits(31000,3,2);
        check(late,frame,31000,0);
    }
    cdsUnits();
    Tyres t;
    snapshot s={};
    const unsigned p=Tyres::Pressure,temp=Tyres::Temperature;
    check(t,s,0,0);
    t.observe(0,0x999,psi,sizeof psi);
    assert(!t.count(0x999) && !t.fresh(0,0x999) && t.age(0,0x999)==UINT64_MAX);
    assert(!t.count(p) && t.age(0,p)==UINT64_MAX);
    t.observe(0,p,psi,sizeof psi);
    assert(t.count(p)==1 && t.age(1,p)==1 && !t.fresh(1,p));
    metadata(t,0);
    check(t,s,0,0);
    report(t,0);
    check(t,s,0,WHEEL_BITS);
    assert(s.value[FL_P]==34 && s.value[FR_P]==34.1 && s.value[RL_P]==34.2 && s.value[RR_P]==34.4);
    assert(s.value[FL_T]==0 && s.value[FR_T]==-10 && s.value[RL_T]==30 && s.value[RR_T]==-20);
    metadata(t,3000);
    t.observe(3000,temp,fahrenheit,sizeof fahrenheit);
    check(t,s,3500,WHEEL_BITS);
    check(t,s,3501,WHEEL_BITS);
    assert(!t.fresh(3501,p) && t.fresh(3501,temp));
    check(t,s,30000,WHEEL_BITS);
    check(t,s,30001,temperatures);
    assert(t.age(30501,p)==30501 && t.age(30501,temp)==27501 && t.count(p)==2);
    check(t,s,33501,0);

    // A metadata gap must not restore readings on reconnection.
    report(t,34000);
    t.observe(37300,p,psi,sizeof psi);
    metadata(t,64501);
    check(t,s,64501,0);
    report(t,65000);
    t.clear();
    check(t,s,65000,0);
    assert(!t.fresh(65000,p) && t.count(p)==5);
    metadata(t,65001);
    check(t,s,65001,0);

    // A malformed report withdraws the affected channel immediately.
    report(t,66000);
    t.observe(66001,p,psi,7);
    check(t,s,66001,temperatures);
    t.observe(66002,temp,nullptr,8);
    check(t,s,66002,0);
    assert(!t.fresh(66002,temp) && t.age(66002,temp)==0);
    report(t,67000);
    t.observe(67001,Tyres::Units,units,11);
    check(t,s,67001,0);
    metadata(t,67002);
    check(t,s,67002,0);
    report(t,68000);
    status[2]=0x60;
    metadata(t,68001);
    status[2]=0xa0;
    metadata(t,68002);
    check(t,s,68002,0);
    report(t,69000);
    t.observe(69001,Tyres::Status,nullptr,0);
    check(t,s,69001,0);
    t.observe(69000,Tyres::Status,status,sizeof status);
    assert(!t.fresh(69001,Tyres::Status));

    // Unsupported units and invalid words are isolated by type and corner.
    report(t,70000);
    units[7]=2;
    metadata(t,70001);
    check(t,s,70001,temperatures);
    const uint8_t kpa[]={9,96,9,106,0xff,0xfe,0xff,0xff};
    t.observe(70002,p,kpa,sizeof kpa);
    check(t,s,70002,temperatures|BIT(FL_P)|BIT(FR_P));
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001);
    units[7]=1;
    units[3]=1;
    metadata(t,70003);
    check(t,s,70003,0);
    const uint8_t bar[]={0,24,0,25,0xff,0xfc,0,70};
    const uint8_t celsius[]={0,72,0xff,0xff,0,241,0,39};
    t.observe(70004,p,bar,sizeof bar);
    t.observe(70004,temp,celsius,sizeof celsius);
    check(t,s,70004,BIT(FL_P)|BIT(FR_P)|BIT(FL_T)|BIT(RR_T));
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001 && s.value[FL_T]==32 && s.value[RR_T]==-1);
    units[3]=3;
    metadata(t,70005);
    t.observe(70006,temp,celsius,sizeof celsius);
    check(t,s,70006,BIT(FL_P)|BIT(FR_P));
    assert(!t.fresh(70006,temp));
    units[7]=0;
    metadata(t,70007);
    assert(!t.fresh(70007,Tyres::Units));
    check(t,s,70007,0);
}
