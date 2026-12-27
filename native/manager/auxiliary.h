#pragma once

#include "telemetry.h"

namespace suprapro {

// Read-only engine properties used exclusively by the two detail pages.
// One pump feedback frame supplies speed and current. Never request current separately.
static const unsigned coolingInputs[]={RADIATOR,RADIATOR_FAN_REQUEST,TURBO_PUMP_ACTUAL,TURBO_PUMP_TARGET};
static const unsigned fuelInputs[]={MANIFOLD,RAIL_ACTUAL,RAIL_TARGET,PRE_THROTTLE,FUEL_TEMP};

inline const scalar *auxiliaryInstrument(unsigned ch) {
    switch(ch) {
    case RADIATOR: case RADIATOR_FAN_REQUEST: case TURBO_PUMP_ACTUAL: case TURBO_PUMP_TARGET:
    case MANIFOLD: case RAIL_ACTUAL: case RAIL_TARGET: case PRE_THROTTLE: case FUEL_TEMP:
        for(const scalar &r:channels) {
            if(r.channel==ch && r.target==0x12 && r.service==0x22 &&
               (ch==TURBO_PUMP_ACTUAL?r.bytes==13:(r.bytes==1 || r.bytes==2))) return &r;
        }
        break;
    }
    return nullptr;
}

inline Reading decodeAuxiliary(const scalar &r,const uint8_t *payload,size_t size) {
    if(auxiliaryInstrument(r.channel)!=&r || !payload) return {Diag::kMalformed};
    Reading reading=decodeScalar(r,payload,size);
    if(r.channel==TURBO_PUMP_ACTUAL && reading.valid) {
        // Use the same independent FF current sentinel as SupraLink.
        for(const scalar &current:channels) {
            if(current.channel==TURBO_PUMP_CURRENT && current.id==r.id) {
                reading.secondaryValid=scalar_value(&current,payload,size,&reading.secondary)!=0;
                break;
            }
        }
    }
    return reading;
}

struct Auxiliary {
    // Called with the main dashboard mutex held. Do not catch up after a pause.
    // Allow at most five detail requests per second and yield to regular reads
    // for at least 100 ms after every response, including slow ones.
    const scalar *next(uint64_t now,bool cooling,bool fuel) {
        if(now<resume || cooling==fuel) return nullptr;
        const unsigned *list=cooling?coolingInputs:fuelInputs;
        unsigned count=cooling?sizeof coolingInputs/sizeof *list:sizeof fuelInputs/sizeof *list;
        unsigned &cursor=cooling?coolCursor:fuelCursor;
        for(unsigned i=0;i<count;i++) {
            const unsigned index=(cursor+i)%count;
            const unsigned ch=list[index];
            if(now<due[ch]) continue;
            const scalar *r=auxiliaryInstrument(ch);
            if(!r) continue;
            cursor=(index+1)%count;
            resume=now+200;
            const unsigned minimum=cooling?2000:1000;
            due[ch]=now+(r->interval>minimum?r->interval:minimum);
            return r;
        }
        return nullptr;
    }

    void complete(unsigned ch,uint64_t sent,uint64_t now,const Reading &reading) {
        if(!auxiliaryInstrument(ch)) return;
        if(resume<now+100) resume=now+100;
        if(reading.status==Diag::kBusy) {
            resume=now+300;
            return;
        }
        if(reading.status!=Diag::kOk || !reading.valid || sent>now) {
            // Disable permanently unsupported service / identifier replies for this
            // launch. A temporary rejection (e.g. conditions not met) can recover.
            const bool unsupported=reading.issue==Issue::Rejected &&
                (reading.negativeCode==0x31 || reading.negativeCode==0x11);
            due[ch]=unsupported?UINT64_MAX:now+15000;
            Issue issue=reading.issue;
            if(issue==Issue::None) issue=reading.status==Diag::kTimeout?Issue::Timeout:Issue::Invalid;
            const uint8_t code=issue==Issue::Rejected && reading.negativeCode>0 &&
                reading.negativeCode<=255 ? uint8_t(reading.negativeCode):0;
            fail(ch,issue,code);
            if(ch==TURBO_PUMP_ACTUAL) fail(TURBO_PUMP_CURRENT,issue,code);
            return;
        }
        issue[ch]=Issue::None;
        nrc[ch]=0;
        at[ch]=sent;
        put(&values,ch,reading.value);
        if(ch==TURBO_PUMP_ACTUAL) {
            at[TURBO_PUMP_CURRENT]=sent;
            fail(TURBO_PUMP_CURRENT,reading.secondaryValid?Issue::None:Issue::Invalid,0);
            if(reading.secondaryValid) put(&values,TURBO_PUMP_CURRENT,reading.secondary);
        }
    }

    void apply(snapshot &out,Diagnostics *info=nullptr) const {
        for(unsigned ch:coolingInputs) applyOne(out,ch,info);
        applyOne(out,TURBO_PUMP_CURRENT,info);
        for(unsigned ch:fuelInputs) applyOne(out,ch,info);
    }

private:
    unsigned coolCursor=0,fuelCursor=0;
    uint64_t resume=0,due[CHANNELS]={},at[CHANNELS]={};
    snapshot values={};

    Issue issue[CHANNELS]={};
    uint8_t nrc[CHANNELS]={};

    void fail(unsigned ch,Issue reason,uint8_t code) {
        values.valid&=~BIT(ch);
        issue[ch]=reason;
        nrc[ch]=code;
    }

    void applyOne(snapshot &out,unsigned ch,Diagnostics *info) const {
        if(info) {
            info->issue[ch]=issue[ch];
            info->nrc[ch]=nrc[ch];
        }
        out.valid&=~BIT(ch);
        const unsigned limit=(ch==MANIFOLD || ch==RAIL_ACTUAL || ch==RAIL_TARGET)?2000:5000;
        if((values.valid&BIT(ch)) && out.time>=at[ch] && out.time-at[ch]<=limit)
            put(&out,ch,values.value[ch]);
    }
};
}
