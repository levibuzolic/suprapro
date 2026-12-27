// Host-only tests. No Manager socket or vehicle required.
#include "live_powertrain.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace suprapro;

static void definitions() {
    struct Example { unsigned ch,id,raw; double expected; };
    const Example examples[]={
        {RADIATOR,0x5890,164,75.0},
        {RADIATOR_FAN_REQUEST,0x5593,3750,37.5},
        {TURBO_PUMP_TARGET,0x5910,46,46},
        {MANIFOLD,0x4a2d,25600,(2.-1.013)*14.5038},
        {RAIL_ACTUAL,0x5658,10000,2900.76},
        {RAIL_TARGET,0x56c1,12500,3625.95},
        {PRE_THROTTLE,0x59d4,13696,47.85},
        {FUEL_TEMP,0x4ad5,112,36}
    };
    for(auto e:examples) {
        const scalar *r=auxiliaryInstrument(e.ch);
        assert(r && r->id==e.id && !instrument(e.ch));
        const uint8_t bytes[]={uint8_t(e.raw>>8),uint8_t(e.raw)};
        const Reading v=decodeAuxiliary(*r,bytes+2-r->bytes,r->bytes);
        assert(v.valid && fabs(v.value-e.expected)<1e-6);
        assert(decodeAuxiliary(*r,bytes,r->bytes-1).issue==Issue::BadLength);
        assert(decodeAuxiliary(*r,bytes,r->bytes+1).issue==Issue::BadLength);
        scalar forged=*r;
        forged.service=0x2e;
        assert(!decodeAuxiliary(forged,bytes,sizeof bytes).valid);
    }
    for(unsigned id:{unsigned(BRAKE),unsigned(TURBO_PUMP_CURRENT),unsigned(FUEL_FLOW),
                     unsigned(RPM),unsigned(CYL1),unsigned(CHANNELS),999u})
        assert(!auxiliaryInstrument(id));
    const uint8_t invalid[]={0xff,0xff};
    for(auto ch:{RADIATOR,RADIATOR_FAN_REQUEST,MANIFOLD,RAIL_ACTUAL,RAIL_TARGET,PRE_THROTTLE,FUEL_TEMP}) {
        const scalar &r=*auxiliaryInstrument(ch);
        assert(decodeAuxiliary(r,invalid,r.bytes).issue==Issue::OutOfRange);
    }
}

static void pump() {
    const scalar &r=*auxiliaryInstrument(TURBO_PUMP_ACTUAL);
    assert(r.bytes==13 && r.id==0x40e6);
    uint8_t payload[13]={};
    Reading v=decodeAuxiliary(r,payload,sizeof payload);
    assert(v.valid && v.value==0 && v.secondaryValid && v.secondary==0);
    payload[5]=46;
    payload[2]=12;
    v=decodeAuxiliary(r,payload,sizeof payload);
    assert(v.valid && v.value==46 && v.secondaryValid && v.secondary==2.4);
    Auxiliary aux;
    snapshot s={};
    put(&s,RPM,1000);
    aux.complete(TURBO_PUMP_ACTUAL,1000,1010,v);
    s.time=6000;
    aux.apply(s);
    assert(s.valid==(BIT(RPM)|BIT(TURBO_PUMP_ACTUAL)|BIT(TURBO_PUMP_CURRENT)));
    assert(s.value[TURBO_PUMP_CURRENT]==2.4);
    s.time=6001;
    aux.apply(s);
    assert(s.valid==BIT(RPM));
    payload[2]=255;
    v=decodeAuxiliary(r,payload,sizeof payload);
    assert(v.valid && !v.secondaryValid);
    aux.complete(TURBO_PUMP_ACTUAL,6001,6010,v);
    s.time=6010;
    aux.apply(s);
    assert(s.valid==(BIT(RPM)|BIT(TURBO_PUMP_ACTUAL)));
    v=decodeAuxiliary(r,payload,sizeof payload-1);
    assert(!v.valid && !v.secondaryValid);
    aux.complete(TURBO_PUMP_ACTUAL,7000,7010,v);
    s.time=7010;
    aux.apply(s);
    assert(s.valid==BIT(RPM));
    Diagnostics info;
    aux.apply(s,&info);
    assert(info.issue[TURBO_PUMP_ACTUAL]==Issue::BadLength);
    assert(info.issue[TURBO_PUMP_CURRENT]==Issue::BadLength);
    Reading reject={Diag::kOk,0,false,Issue::Rejected};
    reject.negativeCode=0x22;
    aux.complete(TURBO_PUMP_ACTUAL,8000,8010,reject);
    s.time=8010;
    aux.apply(s,&info);
    assert(info.nrc[TURBO_PUMP_ACTUAL]==0x22 && info.nrc[TURBO_PUMP_CURRENT]==0x22);
    aux.complete(TURBO_PUMP_ACTUAL,24000,24010,decodeAuxiliary(r,payload,sizeof payload));
    s.time=24010;
    aux.apply(s,&info);
    assert(!info.nrc[TURBO_PUMP_ACTUAL] && !info.nrc[TURBO_PUMP_CURRENT]);
    assert(info.issue[TURBO_PUMP_ACTUAL]==Issue::None && info.issue[TURBO_PUMP_CURRENT]==Issue::Invalid);
}

static void scheduling(bool cooling) {
    Auxiliary aux;
    uint64_t seen=0,last=0;
    assert(!aux.next(1000,false,false) && !aux.next(1000,true,true));
    const uint64_t coolingMask=BIT(RADIATOR)|BIT(RADIATOR_FAN_REQUEST)|BIT(TURBO_PUMP_ACTUAL)|BIT(TURBO_PUMP_TARGET);
    const uint64_t fuelMask=BIT(MANIFOLD)|BIT(RAIL_ACTUAL)|BIT(RAIL_TARGET)|BIT(PRE_THROTTLE)|BIT(FUEL_TEMP);
    bool rejected=false;
    for(uint64_t now=1000;now<30000;now+=50) {
        const scalar *r=aux.next(now,cooling,!cooling);
        if(!r) continue;
        assert(now-last>=200);
        assert(!aux.next(now,cooling,!cooling));
        last=now;
        seen|=BIT(r->channel);
        Reading reply={Diag::kOk,1,true};
        if(r->channel==(cooling?RADIATOR:MANIFOLD)) {
            assert(!rejected);
            rejected=true;
            reply={Diag::kOk,0,false,Issue::Rejected};
            reply.negativeCode=0x31;
        }
        aux.complete(r->channel,now,now+25,reply);
    }
    assert(seen==(cooling?coolingMask:fuelMask));
    assert(!aux.next(32000,false,false));
    const scalar *other=aux.next(32000,!cooling,cooling);
    assert(other && !(seen&BIT(other->channel)));
    aux.complete(other->channel,32000,32500,{Diag::kTimeout});
    assert(!aux.next(32599,!cooling,cooling));
    for(uint64_t now=32600;now<47500;now+=50) {
        const scalar *r=aux.next(now,!cooling,cooling);
        if(r) assert(r!=other);
    }
}

static void render() {
    static uint32_t pixels[Width*Height];
    Canvas canvas(pixels);
    Settings opts;
    View v(10000);
    drawCooling(canvas,v,opts);
    drawFuel(canvas,v,opts);
    assert(!canvas.missingGlyph);
    v.info.issue[TURBO_PUMP_ACTUAL]=Issue::Rejected;
    v.info.nrc[TURBO_PUMP_ACTUAL]=0x31;
    v.info.issue[RADIATOR]=Issue::Timeout;
    v.info.issue[FUEL_TEMP]=Issue::OutOfRange;
    drawCooling(canvas,v,opts);
    drawFuel(canvas,v,opts);
    assert(!canvas.missingGlyph);
    for(auto ch:{OIL,TRANS,COOLANT,INTAKE,PRE_THROTTLE,FUEL_TEMP,OUTSIDE,RADIATOR}) put(&v.s,ch,135);
    put(&v.s,AFR,14.7);
    put(&v.s,RAIL_ACTUAL,7251.9);
    put(&v.s,RAIL_TARGET,7251.9);
    put(&v.s,MANIFOLD,-14.6);
    put(&v.s,BOOST,-14.6);
    put(&v.s,PRESSURE,110);
    put(&v.s,TURBO_PUMP_ACTUAL,255);
    put(&v.s,TURBO_PUMP_TARGET,255);
    put(&v.s,TURBO_PUMP_CURRENT,50.8);
    put(&v.s,RADIATOR_FAN_REQUEST,100);
    opts.temperature=Fahrenheit;
    for(Pressure unit:{Psi,Bar,KPa}) {
        opts.oil=opts.boost=unit;
        drawCooling(canvas,v,opts);
        drawFuel(canvas,v,opts);
        assert(!canvas.missingGlyph);
    }
}

int main() {
    definitions();
    pump();
    scheduling(true);
    scheduling(false);
    render();
    puts("Passed detail page decoding, scheduling, expiry and rendering tests");
}
