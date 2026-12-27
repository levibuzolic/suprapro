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

// Leave the same minimum post-reply gap as ManagerPath. This is a
// gateway response budget, not a hard deadline on the host SDK call.
enum { BackgroundTimeout=30, BackgroundWindow=BackgroundTimeout+8 };

inline unsigned backgroundPause(unsigned pause,uint64_t received,uint64_t deadline) {
    if(received<deadline && deadline-received>pause) return unsigned(deadline-received);
    return pause;
}

struct BackgroundStats {
    unsigned attempts=0,valid=0,tight=0,cooldown=0;

    template<class Metric>
    void write(Metric metric) const {
        metric("background.attempts",attempts);
        metric("background.valid",valid);
        metric("background.tight",tight);
        metric("background.cooldown",cooldown);
    }
};

struct Auxiliary {
    BackgroundStats stats;

    // Called only in an idle turn on a fast Manager gateway. Leave both
    // foreground cursors and their shared pacing alone. Prefer never-tried
    // inputs, then the oldest, counting normal page visits as samples too.
    const scalar *background(uint64_t now,const Schedule &schedule,bool cooling,bool fuel) {
        if(now<holdUntil) { ++stats.cooldown; return nullptr; }
        if(now<nextProbe) return nullptr;
        const uint64_t end=now+BackgroundWindow;
        for(unsigned ch:instruments) {
            if(schedule.due[ch]<end) { ++stats.tight; return nullptr; }
        }
        const scalar *best=nullptr;
        struct Page { const unsigned *list; unsigned count; bool visible; };
        const Page pages[]={
            {coolingInputs,sizeof coolingInputs/sizeof *coolingInputs,cooling},
            {fuelInputs,sizeof fuelInputs/sizeof *fuelInputs,fuel}
        };
        for(const auto &page:pages) {
            for(unsigned i=0;i<page.count;++i) {
                const unsigned ch=page.list[i];
                if(page.visible) {
                    if(resume<end && due[ch]<end) { ++stats.tight; return nullptr; }
                    continue;
                }
                if(now<due[ch] || now<probeDue[ch]) continue;
                if(!best || probeDue[ch]<probeDue[best->channel]) best=auxiliaryInstrument(ch);
            }
        }
        if(best) {
            ++stats.attempts;
            nextProbe=now+1000;
        }
        return best;
    }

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

    void complete(unsigned ch,uint64_t sent,uint64_t now,const Reading &reading,bool probe=false) {
        const scalar *r=auxiliaryInstrument(ch);
        if(!r) return;
        probeDue[ch]=now+45000;
        const bool valid=reading.status==Diag::kOk && reading.valid && sent<=now;
        if(!valid || now-sent>BackgroundTimeout) holdUntil=now+15000;
        if(probe) {
            if(valid) {
                ++stats.valid;
                due[ch]=sent+r->interval;
            } else if(reading.status!=Diag::kOk) {
                // A short speculative timeout must not delay a page visit
                // or invalidate an otherwise usable foreground value.
                return;
            }
        } else if(resume<now+100) resume=now+100;
        if(reading.status==Diag::kBusy) {
            resume=now+300;
            return;
        }
        if(!valid) {
            // Suppress these rejections only for this launch. A temporary
            // rejection (e.g. conditions not met) can recover sooner.
            const bool suppress=reading.issue==Issue::Rejected &&
                (reading.negativeCode==0x31 || reading.negativeCode==0x11);
            due[ch]=suppress?UINT64_MAX:now+15000;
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
    uint64_t nextProbe=0,holdUntil=0,probeDue[CHANNELS]={};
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
