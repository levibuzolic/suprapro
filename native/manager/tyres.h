#pragma once
#include "dashboard.h"
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

namespace suprapro {

// Vehicle 05.00 Status payloads. Adapted from SupraLink factory_tires.h
// (54542be). Notifications may be change-only. Never infer that a cached
// measurement is current from a newer status, units or other measurement.
class Tyres {
public:
    enum { Units=0xc1f, Status=0xc01, Pressure=0xc02, Temperature=0xc09, FreshMs=3500, MaxAgeMs=30000 };

    // Transport counters describe requests, independent of valid sensor data.
    unsigned requested=0,handedOff=0,failed=0,otherSource=0;
    const char *route="Waiting for registry";

    // Both vehicle.units and 05.00.C1F are NewCurrentUnitsStatusExt in
    // Manager's CDS and MOST catalogues. Use the factory enum values, never
    // the dashboard's preferred display units. CDS settings are change-only.
    void observeCdsUnits(uint64_t now,unsigned airPressure,unsigned temperature) {
        if(cds.reports && now<cds.at) return;
        if(!airPressure || airPressure>3 || !temperature || temperature>2)
            airPressure=temperature=0;
        // A late configuration cannot revive a measurement that already
        // lost its prerequisites. Keep only a continuous matching handoff.
        if(!available(now,Pressure) || (slots[P].viaCds && airPressure!=cdsPressure))
            slots[P].mask=0;
        if(!available(now,Temperature) || (slots[T].viaCds && temperature!=cdsTemperature))
            slots[T].mask=0;
        cdsPressure=airPressure;
        cdsTemperature=temperature;
        cds.current=true;
        cds.at=now;
        if(cds.reports<UINT_MAX) ++cds.reports;
    }
    unsigned cdsUnitReports() const { return cds.reports; }
    uint64_t cdsUnitsAge(uint64_t now) const {
        return cds.current && now>=cds.at ? now-cds.at : UINT64_MAX;
    }
    bool usingCdsUnits(uint64_t now) const {
        if(!cds.current || !cdsPressure || now<cds.at) return false;
        // A recent direct report, including an explicit error, wins. An
        // older CDS event cannot override a newer conflicting factory code.
        if(age(now,Units)<=MaxAgeMs) return false;
        return cds.at>slots[U].at || !slots[U].current ||
               (pressureUnit==cdsPressure && temperatureUnit==cdsTemperature);
    }

    // Counts and ages describe received reports, including unusable ones.
    unsigned count(unsigned fkt) const {
        const Slot *s=slot(fkt);
        return s?s->reports:0;
    }
    uint64_t age(uint64_t now,unsigned fkt) const {
        const Slot *s=slot(fkt);
        return s && s->current && now>=s->at ? now-s->at : UINT64_MAX;
    }
    uint64_t maxGap(unsigned fkt) const {
        const Slot *s=slot(fkt);
        return s?s->gap:0;
    }
    // A slow status update may hold the last good values on screen. No
    // report extends a measurement's own lifetime, even if its units agree.
    bool available(uint64_t now,unsigned fkt) const {
        const Slot *s=slot(fkt);
        if(!s || !s->mask || age(now,fkt)>MaxAgeMs) return false;
        if(fkt==Units || fkt==Status) return true;
        if(!available(now,Status)) return false;
        if(available(now,Units)) return true;
        if(!usingCdsUnits(now)) return false;
        return s->viaCds || (fkt==Pressure ? pressureUnit==cdsPressure : temperatureUnit==cdsTemperature);
    }
    bool fresh(uint64_t now,unsigned fkt) const {
        if(!available(now,fkt) || age(now,fkt)>FreshMs) return false;
        if(fkt==Units || fkt==Status) return true;
        return age(now,Status)<=FreshMs && (usingCdsUnits(now) || age(now,Units)<=FreshMs);
    }

    void clear() {
        for(Slot &s:slots) s.mask=0;
    }

    // Preserve launch counters. The owner resets VehicleUnits to re-read
    // change-only configuration before receiving new wheel reports.
    // Time spent hidden must not inflate the gap between live reports.
    void resume() {
        clear();
        cds.current=false;
        for(Slot &s:slots) s.current=false;
    }

    // The caller filters the endpoint and operation, passing null on Error.
    void observe(uint64_t now,unsigned fkt,const uint8_t *data,size_t length) {
        const unsigned i=index(fkt);
        if(i==Count) return;
        Slot &s=slots[i];
        if(s.reports && now<s.at) return;
        if(s.current && now-s.at>s.gap) s.gap=now-s.at;
        if(!data) length=0;
        if(fkt==Status || fkt==Units) {
            if(fkt==Status) {
                // Recovery after a long outage requires new measurements.
                if(!available(now,Status)) slots[P].mask=slots[T].mask=0;
                s.mask=length==5 && usable(data);
                if(!s.mask) slots[P].mask=slots[T].mask=0;
            } else {
                unsigned pressure=length==12 ? data[7] : 0;
                unsigned temperature=length==12 ? data[3] : 0;
                // Matching C1F and CDS configurations can hand over without
                // blanking the dashboard or resetting either sample age.
                if(!available(now,Pressure) || pressure!=(slots[P].viaCds?cdsPressure:pressureUnit))
                    slots[P].mask=0;
                if(!available(now,Temperature) || temperature!=(slots[T].viaCds?cdsTemperature:temperatureUnit))
                    slots[T].mask=0;
                slots[P].viaCds=slots[T].viaCds=false;
                pressureUnit=pressure<=3 ? pressure : 0;
                temperatureUnit=temperature<=2 ? temperature : 0;
                s.mask=pressureUnit || temperatureUnit;
            }
        } else {
            s.mask=0;
            s.viaCds=usingCdsUnits(now);
            if(length==8 && available(now,Status) && (s.viaCds || available(now,Units))) {
                for(unsigned wheel=0;wheel<4;++wheel) {
                    unsigned raw=(unsigned(data[2*wheel])<<8)|data[2*wheel+1];
                    if(decode(i,raw,values[i][wheel])) s.mask|=1u<<wheel;
                }
            }
        }
        s.current=true;
        s.at=now;
        if(s.reports<UINT_MAX) ++s.reports;
    }

    // The live snapshot has one wheel source. Withdraw expired corners even
    // when a caller reuses its previous snapshot.
    void apply(snapshot &out) const {
        out.valid&=~WHEEL_BITS;
        for(unsigned i=P;i<=T;++i) {
            if(!available(out.time,i==P?Pressure:Temperature)) continue;
            for(unsigned wheel=0;wheel<4;++wheel)
                if(slots[i].mask&(1u<<wheel)) put(&out,FL_P+2*wheel+i,values[i][wheel]);
        }
    }

private:
    enum { P,T,U,S,Count };
    struct Slot {
        uint64_t at=0,gap=0;
        unsigned reports=0,mask=0;
        bool viaCds=false,current=false;
    };
    Slot slots[Count],cds;
    unsigned cdsPressure=0,cdsTemperature=0;
    double values[2][4]={};
    unsigned pressureUnit=0,temperatureUnit=0;

    static unsigned index(unsigned fkt) {
        switch(fkt) {
        case Pressure: return P;
        case Temperature: return T;
        case Units: return U;
        case Status: return S;
        default: return Count;
        }
    }
    const Slot *slot(unsigned fkt) const {
        unsigned i=index(fkt);
        return i==Count?nullptr:&slots[i];
    }
    static bool usable(const uint8_t *p) {
        if(p[1]>15 || p[3]==255) return false;
        switch(p[2]&0xfc) {
        case 0x20: case 0xa0: case 0xa8: case 0xb0: case 0xb8: case 0xe0: return true;
        default: return false;
        }
    }
    bool decode(unsigned i,unsigned raw,double &value) const {
        if(raw>=0xfffe) return false;
        if(i==P) {
            const unsigned unit=slots[P].viaCds ? cdsPressure : pressureUnit;
            if(!unit || raw==0xfffc) return false;
            value=raw/10.0;
            if(unit==1) value*=14.5037738;       // bar to PSI
            else if(unit==2) value*=0.145037738; // kPa to PSI
            return value<=100;
        }
        const unsigned unit=slots[T].viaCds ? cdsTemperature : temperatureUnit;
        if(!unit) return false;
        value=double(raw)-40;
        if(unit==2) value=(value-32)/1.8;
        return value>=-60 && value<=200;
    }
};

} // namespace suprapro
