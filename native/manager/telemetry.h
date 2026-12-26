#pragma once
#include "nbt/app/diag.hpp"
#include "dashboard.h"
#include "boost_history.h"

namespace suprapro {
using nbt::app::Diag;
using sport::BoostHistory;

// One request at a time. The bridge owns the transport and tester lease.
// Select only the scalars displayed on the DME overview.
static const unsigned instruments[]={BOOST,RPM,OIL,PRESSURE,COOLANT,TRANS,INTAKE,AFR,SPEED,PEDAL,OUTSIDE};
enum { InstrumentCount=sizeof instruments/sizeof instruments[0], RequestGap=50 };

inline const scalar *instrument(unsigned ch) {
    for(unsigned allowed:instruments)
        if(ch==allowed) for(const scalar &r:channels)
            if(r.channel==ch && r.target==0x12 && r.service==0x22 && (r.bytes==1 || r.bytes==2))
                return &r;
    return nullptr;
}

struct Schedule {
    unsigned cursor=0;
    uint64_t due[CHANNELS]={};
    const scalar *next(uint64_t now) {
        for(unsigned i=0;i<InstrumentCount;i++) {
            unsigned ch=instruments[cursor++%InstrumentCount];
            const scalar *r=instrument(ch);
            if(r && due[ch]<=now) {
                due[ch]=now+r->interval;
                return r;
            }
        }
        return nullptr;
    }
};

inline unsigned lifetime(unsigned ch) {
    switch(ch) {
    case BOOST: case RPM: case PEDAL: case AFR: return 1000;
    case SPEED: case PRESSURE: return 2000;
    default: return 5000;
    }
}

struct Reading {
    Diag::Status status;
    double value;
    bool valid;
};

// Diag::read strips the echoed identifier and can truncate an oversized
// payload. Check the full positive response before using SupraLink's decoder.
inline Reading readInstrument(Diag &diag,const scalar &r) {
    Reading result={Diag::kMalformed,0,false};
    if(instrument(r.channel)!=&r) return result;
    const uint8_t uds[]={0x22,uint8_t(r.id>>8),uint8_t(r.id)};
    uint8_t reply[16];
    size_t n=0;
    result.status=diag.request(r.target,uds,sizeof uds,reply,sizeof reply,&n);
    if(result.status==Diag::kOk && n==3+r.bytes && reply[0]==0x62 &&
       reply[1]==uds[1] && reply[2]==uds[2])
        result.valid=scalar_value(&r,reply+3,n-3,&result.value);
    return result;
}

struct View {
    snapshot s={};
    BoostHistory peak;
    const char *status;
    explicit View(uint64_t now):peak(now),status("Waiting for DME") { s.time=now; }
};

struct Telemetry {
    struct Sample { uint64_t at; double psi; };
    Sample history[BoostHistory::Duration/RequestGap+1];
    unsigned cursor=0,count=0;
    snapshot current={};
    uint64_t stamp[CHANNELS]={};
    const char *problem=nullptr;

    void update(unsigned ch,uint64_t sent,uint64_t now,Reading result) {
        current.valid&=~BIT(ch);
        switch(result.status) {
        case Diag::kNoRoute: problem="No gateway"; break;
        case Diag::kBusy: problem="Gateway busy"; break;
        case Diag::kNoChannel: problem="No diagnostics channel"; break;
        case Diag::kRefused: problem="Access refused"; break;
        case Diag::kOk:
            problem=nullptr;
            if(result.valid && sent<=now && now-sent<=lifetime(ch)) {
                put(&current,ch,result.value);
                stamp[ch]=sent;
                if(ch==BOOST) {
                    history[cursor]={sent,result.value};
                    cursor=(cursor+1)%(sizeof history/sizeof history[0]);
                    if(count<sizeof history/sizeof history[0]) ++count;
                }
            }
            return;
        default: problem="No response"; return;
        }
        current.valid=0;
        count=cursor=0;
    }

    View view(uint64_t now) const {
        View v(now);
        unsigned available=0;
        for(unsigned ch:instruments) {
            if((current.valid&BIT(ch)) && now>=stamp[ch] && now-stamp[ch]<=lifetime(ch)) {
                put(&v.s,ch,current.value[ch]);
                ++available;
            }
        }
        if(v.s.valid&BIT(BOOST))
            for(unsigned i=0;i<count;i++) v.peak.sample(history[i].at,history[i].psi);
        if(problem) v.status=problem;
        else if(available) v.status=available==InstrumentCount?"DME connected":"Partial data";
        else if(current.valid) v.status="Stale data";
        return v;
    }
};
}
