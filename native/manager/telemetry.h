#pragma once
#include "nbt/app/diag.hpp"
#include "dashboard.h"
#include "boost_history.h"
#include "live_options.h"

namespace suprapro {
using nbt::app::Diag;
using sport::BoostHistory;

// One request at a time. The MOST worker holds the shared lease per read.
// Select only the scalars displayed on the DME overview.
static const unsigned instruments[]={BOOST,RPM,OIL,PRESSURE,COOLANT,TRANS,INTAKE,AFR,SPEED,PEDAL,OUTSIDE};
enum { InstrumentCount=sizeof instruments/sizeof instruments[0], RequestGap=50 };

// Core channels to bring up first. Overview favours its main gauges.
// Detail reads, CDS events and wheel reports keep their own schedules.
inline uint64_t visibleInstruments(LivePage page,bool overviewTyres,bool tiles=false) {
    const uint64_t sprint=BIT(BOOST)|BIT(RPM)|BIT(SPEED);
    const uint64_t inputs=sprint|BIT(PEDAL);
    const uint64_t temperatures=BIT(OIL)|BIT(COOLANT);
    switch(page) {
    case DailyPage: return temperatures|BIT(INTAKE)|BIT(OUTSIDE)|
        (tiles?0:BIT(TRANS)|BIT(PRESSURE));
    case SportPage: return BIT(BOOST)|BIT(RPM)|BIT(PEDAL)|BIT(AFR)|BIT(INTAKE)|(tiles?BIT(PRESSURE):0);
    case TrackPage: return temperatures|BIT(PRESSURE)|BIT(RPM)|BIT(INTAKE);
    case OverviewPage: return (inputs|BIT(PRESSURE)) & ~(overviewTyres?BIT(SPEED):0);
    case SprintPage: return sprint;
    case GripPage: return BIT(RPM)|BIT(SPEED)|BIT(PEDAL);
    case ApexPage: return inputs|temperatures|BIT(TRANS)|BIT(INTAKE)|BIT(PRESSURE);
    case OrbitPage: case ShiftPage: return inputs|temperatures;
    case TracePage: return inputs;
    case VectorPage: case TravelPage: return BIT(SPEED);
    case CoolingPage: return temperatures|BIT(RPM)|BIT(TRANS)|BIT(PRESSURE);
    case FuelPage: return BIT(BOOST)|BIT(RPM)|BIT(INTAKE)|BIT(OUTSIDE)|BIT(AFR);
    case DrivePage: return temperatures|BIT(BOOST)|BIT(RPM)|BIT(TRANS)|BIT(INTAKE);
    default: return 0; // All core channels or no engine readings.
    }
}

// Conservative cadence for MOST and unconfirmed gateways, at most 20 starts/s.
// The frame clock, per-channel minimums and error backoffs are independent.
inline unsigned replyPause(uint64_t sent,uint64_t received) {
    if(received<sent) return RequestGap;
    uint64_t elapsed=received-sent;
    return elapsed>=RequestGap-20 ? 20 : RequestGap-unsigned(elapsed);
}

inline const scalar *instrument(unsigned ch) {
    for(unsigned allowed:instruments)
        if(ch==allowed) for(const scalar &r:channels)
            if(r.channel==ch && r.target==0x12 && r.service==0x22 && (r.bytes==1 || r.bytes==2))
                return &r;
    return nullptr;
}

inline unsigned lifetime(unsigned ch) {
    switch(ch) {
    case BOOST: case RPM: case PEDAL: case AFR: return 1000;
    case SPEED: case PRESSURE: return 2000;
    default: return 5000;
    }
}

enum class Issue { None, Invalid, OutOfRange, BadLength, Rejected, Timeout, NoMatch };

// Record only the shape of rejected lambda readings. The two endpoint
// patterns are possible sentinels, not evidence of a particular engine state.
enum class AfrDetail { None, Zero, AllOnes, BelowRange, AboveRange };

struct Reading {
    Diag::Status status;
    double value;
    bool valid;
    Issue issue;
    AfrDetail afrDetail=AfrDetail::None;
    int negativeCode=-1, payloadBytes=-1;
    double secondary=0;
    bool secondaryValid=false;
    Reading(Diag::Status status=Diag::kMalformed,double value=0,bool valid=false,Issue issue=Issue::None)
        :status(status),value(value),valid(valid),issue(issue) {}
};

// Only a validated, correctly addressed positive response reaches this point.
inline Reading decodeScalar(const scalar &r,const uint8_t *payload,size_t size) {
    if(size!=r.bytes) return {Diag::kOk,0,false,Issue::BadLength};
    double value=0;
    if(!scalar_value(&r,payload,size,&value)) {
        Reading bad={Diag::kOk,0,false,Issue::OutOfRange};
        if(r.channel==AFR && size==2) {
            // scalar_value already rejected the sample. Lambda 1 separates
            // low and high failures without duplicating its validation limits.
            unsigned raw=256u*payload[0]+payload[1];
            bad.afrDetail=raw==0?AfrDetail::Zero:raw==0xffff?AfrDetail::AllOnes:
                          value<14.7?AfrDetail::BelowRange:AfrDetail::AboveRange;
        }
        return bad;
    }
    return {Diag::kOk,value,true};
}

// Keep the original minimum intervals. Prefer the channel that has used
// the largest fraction of its lifetime, breaking ties in rotation order.
// The last eleven reply times put a floor under the weighting on a slow
// bridge, so the shortest-lived signals cannot crowd out the rest.
struct Schedule {
    unsigned channelFailures=0;
    // A temporary lease/socket failure can resolve on a subsequent attempt.
    // A permanently closed Manager descriptor requires a new app launch.
    bool retry(Diag::Status status) {
        if(status==Diag::kNoChannel) return ++channelFailures<3;
        channelFailures=0;
        return status!=Diag::kRefused && status!=Diag::kCancelled;
    }
    unsigned cursor=0,slot=0;
    uint64_t due[CHANNELS]={},last[CHANNELS]={},seen=0;
    unsigned cost[InstrumentCount]={},roundTrip=0;

    // Manager already gives each normal core read two seconds. After two
    // consecutive timeouts, leave the engine alone between attempts without
    // blocking the worker or sending special probes. Never gate other feeds.
    unsigned timeouts=0;
    uint64_t timedOut=0,resumeAt=0;
    bool waiting(uint64_t now) const { return now<resumeAt; }
    void managerResult(unsigned ch,uint64_t received,const Reading &r) {
        if(r.status==Diag::kTimeout) {
            timedOut|=BIT(ch);
            if(timeouts<3) ++timeouts;
            if(timeouts>=2) resumeAt=received+(timeouts==2?1000:2000);
            return;
        }
        // Once back, release only this outage's timeout penalties. Preserve
        // sensor minimums and leave single misses and rejected signals alone.
        if(timeouts>=2 && r.status==Diag::kOk && r.valid) {
            for(unsigned id:instruments) {
                if(id==ch || !(timedOut&BIT(id))) continue;
                due[id]=last[id]+instrument(id)->interval;
            }
        }
        timeouts=0;
        timedOut=resumeAt=0;
    }

    // Fast gateways can service every due channel before another is due.
    // Sleep to the next deadline instead of adding an empty 50 ms turn.
    unsigned idlePause(uint64_t now) const {
        unsigned wait=RequestGap;
        for(unsigned ch:instruments)
            if(due[ch]>now && due[ch]-now<wait) wait=unsigned(due[ch]-now);
        return wait;
    }

    // Only reorder the first attempt for each identifier. Never reset seen
    // on a page change, skip a backoff or spend another turn on a failed read.
    unsigned firstTurn(uint64_t now,uint64_t visible) const {
        if(!(visible&~seen) && (seen&BIT(SPEED))) return cursor;
        // On thermal pages, intervening detail reads can let an early RPM
        // expire before the temperatures arrive. Sample longer-lived values
        // first. Keep the driving gauges in their usual order.
        const bool thermal=!(visible&(BIT(SPEED)|BIT(PEDAL))) && (visible&(BIT(OIL)|BIT(INTAKE)));
        unsigned preferred=InstrumentCount,attempted=0,speed=InstrumentCount;
        for(unsigned i=0;i<InstrumentCount;++i) {
            unsigned ch=instruments[i];
            if(seen&BIT(ch)) { ++attempted; continue; }
            if(now<due[ch]) continue;
            if(ch==SPEED) speed=i;
            if(!(visible&BIT(ch))) continue;
            if(preferred==InstrumentCount ||
               (thermal && lifetime(ch)>lifetime(instruments[preferred]))) preferred=i;
        }
        // Even across page changes, reserve speed's original turn at latest.
        if(speed<InstrumentCount && attempted>=speed) return speed;
        return preferred<InstrumentCount?preferred:cursor;
    }

    const scalar *next(uint64_t now,bool fast=false,uint64_t visible=0) {
        const unsigned start=firstTurn(now,visible);
        const scalar *best=nullptr;
        unsigned winner=0;
        double score=0;
        for(unsigned i=0;i<InstrumentCount;i++) {
            unsigned index=(start+i)%InstrumentCount;
            unsigned ch=instruments[index];
            if(now<due[ch]) continue;
            const scalar *r=instrument(ch);
            if(!r) continue;
            if(!(seen&BIT(ch))) { best=r; winner=index; break; }
            unsigned weight=lifetime(ch);
            if(roundTrip>weight) weight=roundTrip;
            // On a quick gateway, compare time overdue. Long-interval
            // temperatures no longer all get a head start on fast gauges.
            double age=double(now-(fast?due[ch]:last[ch]))/weight;
            if(!best || age>score) { best=r; winner=index; score=age; }
        }
        if(best) {
            cursor=(winner+1)%InstrumentCount;
            seen|=BIT(best->channel);
            last[best->channel]=now;
            due[best->channel]=now+best->interval;
        }
        return best;
    }
    void complete(unsigned ch,uint64_t sent,uint64_t now,const Reading &result) {
        auto status=result.status;
        if(now>=sent && status==Diag::kOk) {
            roundTrip-=cost[slot];
            cost[slot]=now-sent>5000?5000:unsigned(now-sent);
            roundTrip+=cost[slot];
            slot=(slot+1)%InstrumentCount;
        }
        // A correct lambda response outside the display range can recover on
        // the next sample. Retain the normal minimum interval in that case.
        bool transient=ch==AFR && status==Diag::kOk && result.issue==Issue::OutOfRange;
        if(!result.valid && !transient && status!=Diag::kBusy) due[ch]=now+5000;
        // A timeout has already occupied the worker for the request deadline.
        // Back off that identifier only. Yield briefly on shared lease contention.
        if(status!=Diag::kOk && status!=Diag::kTimeout) {
            const unsigned delay=status==Diag::kBusy?300:2000;
            for(unsigned id:instruments) if(due[id]<now+delay) due[id]=now+delay;
        }
    }
};

struct Diagnostics {
    uint8_t nrc[CHANNELS]={};
    Issue issue[CHANNELS]={};
    uint64_t at[CHANNELS]={},sampled=0,invalid=0;
    Diag::Via route=Diag::kViaNone;
    unsigned latency=0;
};

struct View {
    Diagnostics info;
    unsigned fresh=0;
    snapshot s={};
    BoostHistory peak;
    const char *status;
    explicit View(uint64_t now):peak(now),status("Waiting for engine") { s.time=now; }
};

struct Telemetry {
    struct Sample { uint64_t at; double psi; };
    Sample history[BoostHistory::Duration/RequestGap+1];
    unsigned cursor=0,count=0;
    snapshot current={};
    Diagnostics info;
    const char *problem=nullptr;
    bool connectedOnce=false;

    void update(unsigned ch,uint64_t sent,uint64_t now,Reading result,Diag::Via via=Diag::kViaNone) {
        info.route=via;
        info.latency=now>=sent?unsigned(now-sent):0;
        // A busy lease or relay means no new sample. Keep each existing
        // sample only until its original deadline, without refreshing it.
        if(result.status==Diag::kBusy) { problem="Gateway busy"; return; }
        current.valid&=~BIT(ch);
        info.issue[ch]=Issue::None;
        switch(result.status) {
        case Diag::kTimeout:
            info.sampled&=~BIT(ch);
            info.invalid|=BIT(ch);
            info.issue[ch]=result.issue==Issue::NoMatch?Issue::NoMatch:Issue::Timeout;
            problem=nullptr;
            return;
        case Diag::kNoRoute: problem="No gateway"; break;
        case Diag::kNoChannel: problem="No diagnostics channel"; break;
        case Diag::kRefused: problem="Access refused"; break;
        case Diag::kOk:
            problem=nullptr;
            info.invalid&=~BIT(ch);
            info.sampled&=~BIT(ch);
            if(!result.valid || sent>now) {
                info.invalid|=BIT(ch);
                info.issue[ch]=result.issue==Issue::None?Issue::Invalid:result.issue;
                return;
            }
            info.sampled|=BIT(ch);
            info.at[ch]=sent;
            if(now-sent<=lifetime(ch)) {
                connectedOnce=true;
                put(&current,ch,result.value);
                if(ch==BOOST) {
                    history[cursor]={sent,result.value};
                    cursor=(cursor+1)%(sizeof history/sizeof history[0]);
                    if(count<sizeof history/sizeof history[0]) ++count;
                }
            }
            return;
        default: problem="No response"; break;
        }
        current.valid=0;
        info.sampled=info.invalid=0;
        for(unsigned id:instruments) info.issue[id]=Issue::None;
        count=cursor=0;
    }

    View view(uint64_t now) const {
        View v(now);
        v.info=info;
        for(unsigned ch:instruments) {
            if((current.valid&BIT(ch)) && now>=info.at[ch] && now-info.at[ch]<=lifetime(ch)) {
                put(&v.s,ch,current.value[ch]);
                ++v.fresh;
            }
        }
        if(v.s.valid&BIT(BOOST))
            for(unsigned i=0;i<count;i++) v.peak.sample(history[i].at,history[i].psi);
        if(problem) v.status=problem;
        // One usable engine sample is enough. A missing AFR, a delayed
        // temperature, or a fresh iDrive event cannot change this state.
        else if(v.fresh) v.status="DME connected";
        else if(connectedOnce) v.status="Reconnecting";
        return v;
    }
};
}
