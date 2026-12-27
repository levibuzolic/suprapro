#pragma once
#include "auxiliary.h"
#include "live_options.h"

namespace suprapro {

// Manager owns the diagnostic lease and transport selection for the entire
// SDK call. No tester, discovery or raw network socket in the app.
inline Reading readInstrument(Diag &diag,const scalar &r) {
    const bool extra=auxiliaryInstrument(r.channel)==&r;
    if(!extra && instrument(r.channel)!=&r) return {Diag::kMalformed};
    const uint8_t uds[]={0x22,uint8_t(r.id>>8),uint8_t(r.id)};
    // The SDK truncates to capacity. Leave a guard byte beyond the longest
    // valid positive reply (three-byte header and 13 bytes of pump feedback).
    uint8_t reply[17];
    size_t n=0;
    auto status=diag.request(r.target,uds,sizeof uds,reply,sizeof reply,&n,extra?500:2000);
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

// One-way handoff for this launch. Manager may itself use MOST. Its lease
// can persist between requests, so never issue direct diagnostics afterwards.
struct ManagerPath {
    EngineConnection mode=EngineConnection::Most;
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

    void record(const Reading &r,Diag::Via via) {
        if(r.status==Diag::kCancelled) return;
        ++requests;
        if(via==Diag::kViaGateway) { ++gateway; if(r.valid) ++validGateway; }
        if(via==Diag::kViaMost) { ++most; if(r.valid) ++validMost; }
        if(r.status==Diag::kNoRoute) ++noRoute;
        if(r.status==Diag::kBusy) ++busy;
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
    }
};
}
