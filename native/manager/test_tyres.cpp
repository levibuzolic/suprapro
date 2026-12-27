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
    put(&s,RPM,1500);
    t.apply(s);
    assert(s.valid==(expected|BIT(RPM)) && s.value[RPM]==1500);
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
    check(t,s,3603,0);
    t.observe(4000,p,psi,sizeof psi);
    t.observe(4001,Tyres::Status,status,sizeof status);
    check(t,s,4001,0);
    update(4002);
    check(t,s,4002,WHEEL_BITS);
    t.observe(4003,Tyres::Status,nullptr,0);
    check(t,s,4003,0);
    update(4004);
    t.clear();
    check(t,s,4005,0);
    update(4006);
    check(t,s,4006,WHEEL_BITS);

    // A unit change withdraws the affected samples until new measurements arrive.
    t.observeCdsUnits(4007,2,2);
    check(t,s,4007,temperatures);
    const uint8_t kpa[]={9,96,9,96,9,96,9,96};
    t.observe(4008,p,kpa,sizeof kpa);
    check(t,s,4008,WHEEL_BITS);
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001);
    t.observeCdsUnits(4009,1,1);
    check(t,s,4009,0);
    const uint8_t bar[]={0,24,0,24,0,24,0,24};
    t.observe(4010,p,bar,sizeof bar);
    t.observe(4010,temp,fahrenheit,sizeof fahrenheit);
    check(t,s,4010,WHEEL_BITS);
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001 && s.value[FL_T]==32);
    t.observeCdsUnits(4008,3,2);
    assert(t.cdsUnitReports()==3 && t.cdsUnitsAge(4010)==1);
    check(t,s,4010,WHEEL_BITS);
    t.observeCdsUnits(4011,0,0);
    check(t,s,4011,0);
    t.observeCdsUnits(4012,4,1);
    update(4013);
    check(t,s,4013,0);
    t.observeCdsUnits(4014,3,3);
    assert(!t.usingCdsUnits(4014));
    update(4015);
    check(t,s,4015,0);

    // Direct units take priority. Never fall back to older conflicting settings.
    t.observeCdsUnits(5000,1,1);
    update(5001);
    t.observe(5002,Tyres::Units,units,sizeof units);
    assert(!t.usingCdsUnits(5002));
    check(t,s,5002,0);
    update(5003);
    check(t,s,5003,WHEEL_BITS);
    assert(s.value[FL_P]==34 && s.value[RL_T]==30);
    update(9000);
    check(t,s,9000,0);
    t.observeCdsUnits(9001,3,2);
    update(9002);
    check(t,s,9002,WHEEL_BITS);
    t.observe(9003,Tyres::Units,nullptr,0);
    update(9004);
    check(t,s,9004,0);
    t.observeCdsUnits(9005,3,2);
    assert(!t.usingCdsUnits(9005));
    update(13000);
    check(t,s,13000,WHEEL_BITS);
    metadata(t,13001);
    check(t,s,13001,0);
    update(13002);
    t.observeCdsUnits(13003,0,0);
    check(t,s,13003,WHEEL_BITS);
}

int main() {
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
    check(t,s,3501,temperatures);
    assert(t.age(3501,p)==3501 && t.age(3501,temp)==501 && t.count(p)==2);
    check(t,s,6501,0);

    // A metadata gap must not restore readings on reconnection.
    report(t,7000);
    t.observe(10300,p,psi,sizeof psi);
    metadata(t,10501);
    check(t,s,10501,0);
    report(t,11000);
    t.clear();
    check(t,s,11000,0);
    assert(!t.fresh(11000,p) && t.count(p)==5);
    metadata(t,11001);
    check(t,s,11001,0);

    // A malformed report withdraws the affected channel immediately.
    report(t,12000);
    t.observe(12001,p,psi,7);
    check(t,s,12001,temperatures);
    t.observe(12002,temp,nullptr,8);
    check(t,s,12002,0);
    assert(!t.fresh(12002,temp) && t.age(12002,temp)==0);
    report(t,13000);
    t.observe(13001,Tyres::Units,units,11);
    check(t,s,13001,0);
    metadata(t,13002);
    check(t,s,13002,0);
    report(t,14000);
    status[2]=0x60;
    metadata(t,14001);
    status[2]=0xa0;
    metadata(t,14002);
    check(t,s,14002,0);
    report(t,15000);
    t.observe(15001,Tyres::Status,nullptr,0);
    check(t,s,15001,0);
    t.observe(15000,Tyres::Status,status,sizeof status);
    assert(!t.fresh(15001,Tyres::Status));

    // Unsupported units and invalid words are isolated by type and corner.
    report(t,16000);
    units[7]=2;
    metadata(t,16001);
    check(t,s,16001,temperatures);
    const uint8_t kpa[]={9,96,9,106,0xff,0xfe,0xff,0xff};
    t.observe(16002,p,kpa,sizeof kpa);
    check(t,s,16002,temperatures|BIT(FL_P)|BIT(FR_P));
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001);
    units[7]=1;
    units[3]=1;
    metadata(t,16003);
    check(t,s,16003,0);
    const uint8_t bar[]={0,24,0,25,0xff,0xfc,0,70};
    const uint8_t celsius[]={0,72,0xff,0xff,0,241,0,39};
    t.observe(16004,p,bar,sizeof bar);
    t.observe(16004,temp,celsius,sizeof celsius);
    check(t,s,16004,BIT(FL_P)|BIT(FR_P)|BIT(FL_T)|BIT(RR_T));
    assert(std::fabs(s.value[FL_P]-34.809057)<0.001 && s.value[FL_T]==32 && s.value[RR_T]==-1);
    units[3]=3;
    metadata(t,16005);
    t.observe(16006,temp,celsius,sizeof celsius);
    check(t,s,16006,BIT(FL_P)|BIT(FR_P));
    assert(!t.fresh(16006,temp));
    units[7]=0;
    metadata(t,16007);
    assert(!t.fresh(16007,Tyres::Units));
    check(t,s,16007,0);
}
