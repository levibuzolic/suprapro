#pragma once
#include "auxiliary.h"
#include "engine_group.h"
#include "live_options.h"

namespace suprapro {

// Manager owns the diagnostic lease and transport selection for the entire
// SDK call. No tester, discovery or raw network socket in the app.
inline Reading readInstrument(Diag &diag,const scalar &r,unsigned extraTimeout=500) {
    const bool extra=auxiliaryInstrument(r.channel)==&r;
    if(!extra && instrument(r.channel)!=&r) return {Diag::kMalformed};
    const uint8_t uds[]={0x22,uint8_t(r.id>>8),uint8_t(r.id)};
    // The SDK truncates to capacity. Leave a guard byte beyond the longest
    // valid positive reply (three-byte header and 13 bytes of pump feedback).
    uint8_t reply[17];
    size_t n=0;
    auto status=diag.request(r.target,uds,sizeof uds,reply,sizeof reply,&n,extra?extraTimeout:2000);
    if(status!=Diag::kOk) return {status};
    if(n==3 && reply[0]==0x7f && reply[1]==0x22) {
        Reading rejected={status,0,false,Issue::Rejected};
        rejected.negativeCode=reply[2];
        return rejected;
    }
    if(n<3 || reply[0]!=0x62 || reply[1]!=uds[1] || reply[2]!=uds[2])
        return {status,0,false,Issue::NoMatch};
    Reading result=extra?decodeAuxiliary(r,reply+3,n-3):decodeScalar(r,reply+3,n-3);
    result.payloadBytes=int(n-3);
    return result;
}

// Opt-in experiment on a confirmed fast Manager gateway. The host retains
// route ownership. Never retry a failed or rerouted group in this launch.
class GatewayTrial {
    unsigned primed=0,slow=0;
    bool disabled=false;
public:
    void resume() { primed=slow=0; }
    bool eligible(unsigned ch,bool fast) const {
        return ch==BOOST && fast && !disabled && primed==7;
    }
    void observe(unsigned ch,Diag::Via via,bool valid,bool grouped,uint64_t elapsed) {
        const bool quick=via==Diag::kViaGateway && elapsed<=30;
        if(grouped) {
            if(!valid || via!=Diag::kViaGateway) disabled=true;
            // A single scheduling spike should only drop fast pacing and
            // require fresh singles. Stop after three costly group attempts.
            else if(quick) slow=0;
            else if(++slow>=3) disabled=true;
        }
        if(!quick) primed=0;
        else if(!grouped) {
            const unsigned bit=ch==BOOST?1:ch==RPM?2:ch==PRESSURE?4:0;
            if(valid) primed|=bit;
            else primed&=~bit;
        }
    }
    bool fallback() const { return disabled; }
    static Reading request(Diag &diag,EngineBatch &batch) {
        batch=EngineBatch{};
        batch.grouped=true;
        const uint8_t uds[]={0x22,0x42,0x05,0x48,0x07,0x44,0x36};
        uint8_t reply[14]={}; // one guard byte for SDK truncation
        size_t n=0;
        auto status=diag.request(0x12,uds,sizeof uds,reply,sizeof reply,&n,500);
        if(status!=Diag::kOk) return {status};
        if(diag.last_via()!=Diag::kViaGateway) return {status,0,false,Issue::NoMatch};
        if(n==3 && reply[0]==0x7f && reply[1]==0x22) {
            Reading rejected={status,0,false,Issue::Rejected};
            rejected.negativeCode=reply[2];
            return rejected;
        }
        return batch.decode(reply,n);
    }
};

// One-way handoff for this launch. Manager may itself use MOST. Its lease
// can persist between requests, so never issue direct diagnostics afterwards.
struct ManagerPath {
    EngineConnection mode=DefaultEngineConnection;
    bool available=false,switched=false;
    unsigned misses=0,requests=0,gateway=0,most=0,noRoute=0,validGateway=0,validMost=0,busy=0;

    bool active() const { return mode==EngineConnection::Manager || switched; }

    // Match SupraLink's threshold for missing replies or outer refusals.
    // A DME negative reply proves reachability. Local contention says nothing.
    bool coreResult(Diag::Status status) {
        if(mode!=EngineConnection::Fallback || !available || switched) return false;
        if(status==Diag::kNoChannel) {
            switched=true;
            return true;
        }
        if(status==Diag::kOk) misses=0;
        if(status!=Diag::kTimeout && status!=Diag::kNoRoute) return false;
        if(++misses<5) return false;
        switched=true;
        return true;
    }

    // Count observed SDK start gaps, including time spent in the worker.
    uint64_t lastStart=0,minimumGap=0;
    unsigned quickReplies=0,shortGaps=0;
    bool fast() const { return quickReplies==4; }

    unsigned record(const Reading &r,Diag::Via via,unsigned ch,uint64_t sent,uint64_t received) {
        if(r.status==Diag::kCancelled) return RequestGap;
        if(requests && sent>=lastStart) {
            const uint64_t gap=sent-lastStart;
            if(requests==1 || gap<minimumGap) minimumGap=gap;
            if(gap<RequestGap) ++shortGaps;
        }
        lastStart=sent;
        ++requests;
        if(via==Diag::kViaGateway) { ++gateway; if(r.valid) ++validGateway; }
        if(via==Diag::kViaMost) { ++most; if(r.valid) ++validMost; }
        if(r.status==Diag::kNoRoute) ++noRoute;
        if(r.status==Diag::kBusy) ++busy;

        // Only a responsive gateway earns shorter gaps. The host can change
        // transport per request. Slow replies, errors or MOST reset immediately.
        // A matching out-of-range AFR reply confirms transport alone.
        // It neither earns nor withdraws the shorter gap.
        if(via!=Diag::kViaGateway || r.status!=Diag::kOk || received<sent || received-sent>30)
            quickReplies=0;
        else if(r.valid) {
            if(!fast()) ++quickReplies;
        } else if(ch!=AFR || r.issue!=Issue::OutOfRange) quickReplies=0;
        if(r.status!=Diag::kOk) return RequestGap;
        if(!fast()) return replyPause(sent,received);
        // Minimum 25 ms between starts, with at least 8 ms after a reply.
        const unsigned elapsed=unsigned(received-sent);
        return elapsed>=17 ? 8 : 25-elapsed;
    }

    template<class Metric>
    void write(Metric metric) const {
        metric("diag.fallback_enabled",mode==EngineConnection::Fallback);
        metric("diag.manager_only",mode==EngineConnection::Manager);
        metric("diag.available",available);
        metric("diag.switched",switched);
        metric("diag.requests",requests);
        metric("diag.gateway",gateway);
        metric("diag.most",most);
        metric("diag.no_route",noRoute);
        metric("diag.valid_gateway",validGateway);
        metric("diag.valid_most",validMost);
        metric("diag.busy",busy);
        metric("diag.gaps_under_50ms",shortGaps);
        metric("diag.min_gap_ms",minimumGap);
    }
};
}
