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
    enum { Units=0xc1f, Status=0xc01, Pressure=0xc02, Temperature=0xc09, MaxAgeMs=3500 };

    // Transport counters describe requests, independent of valid sensor data.
    unsigned requested=0,handedOff=0,failed=0,otherSource=0;
    const char *route="Waiting for registry";

    // Counts and ages describe received reports, including unusable ones.
    unsigned count(unsigned fkt) const {
        const Slot *s=slot(fkt);
        return s?s->reports:0;
    }
    uint64_t age(uint64_t now,unsigned fkt) const {
        const Slot *s=slot(fkt);
        return s && s->reports && now>=s->at ? now-s->at : UINT64_MAX;
    }
    bool fresh(uint64_t now,unsigned fkt) const {
        const Slot *s=slot(fkt);
        if(!s || !s->mask || age(now,fkt)>MaxAgeMs) return false;
        return fkt==Units || fkt==Status || (fresh(now,Units) && fresh(now,Status));
    }

    void clear() {
        for(Slot &s:slots) s.mask=0;
    }

    // The caller filters the endpoint and operation, passing null on Error.
    void observe(uint64_t now,unsigned fkt,const uint8_t *data,size_t length) {
        const unsigned i=index(fkt);
        if(i==Count) return;
        Slot &s=slots[i];
        if(s.reports && now<s.at) return;
        if(!data) length=0;
        if(fkt==Status || fkt==Units) {
            // Do not revive old readings when a prerequisite recovers.
            if(!fresh(now,fkt)) slots[P].mask=slots[T].mask=0;
            if(fkt==Status) {
                s.mask=length==5 && usable(data);
                if(!s.mask) slots[P].mask=slots[T].mask=0;
            } else {
                unsigned pressure=length==12 ? data[7] : 0;
                unsigned temperature=length==12 ? data[3] : 0;
                if(pressure!=pressureUnit) slots[P].mask=0;
                if(temperature!=temperatureUnit) slots[T].mask=0;
                pressureUnit=pressure<=3 ? pressure : 0;
                temperatureUnit=temperature<=2 ? temperature : 0;
                s.mask=pressureUnit || temperatureUnit;
            }
        } else {
            s.mask=0;
            if(length==8 && fresh(now,Status) && fresh(now,Units)) {
                for(unsigned wheel=0;wheel<4;++wheel) {
                    unsigned raw=(unsigned(data[2*wheel])<<8)|data[2*wheel+1];
                    if(decode(i,raw,values[i][wheel])) s.mask|=1u<<wheel;
                }
            }
        }
        s.at=now;
        if(s.reports<UINT_MAX) ++s.reports;
    }

    // The live snapshot has one wheel source. Withdraw expired corners even
    // when a caller reuses its previous snapshot.
    void apply(snapshot &out) const {
        out.valid&=~WHEEL_BITS;
        for(unsigned i=P;i<=T;++i) {
            if(!fresh(out.time,i==P?Pressure:Temperature)) continue;
            for(unsigned wheel=0;wheel<4;++wheel)
                if(slots[i].mask&(1u<<wheel)) put(&out,FL_P+2*wheel+i,values[i][wheel]);
        }
    }

private:
    enum { P,T,U,S,Count };
    struct Slot {
        uint64_t at=0;
        unsigned reports=0,mask=0;
    };
    Slot slots[Count];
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
            if(!pressureUnit || raw==0xfffc) return false;
            value=raw/10.0;
            if(pressureUnit==1) value*=14.5037738;       // bar to PSI
            else if(pressureUnit==2) value*=0.145037738; // kPa to PSI
            return value<=100;
        }
        if(!temperatureUnit) return false;
        value=double(raw)-40;
        if(temperatureUnit==2) value=(value-32)/1.8;
        return value>=-60 && value<=200;
    }
};

} // namespace suprapro
