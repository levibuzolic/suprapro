#pragma once
#include "auxiliary.h"
#include "tyres.h"
#include "nbt/app/clock.hpp"
#include "nbt/most_wire.h"
#include <atomic>
#include <cstdio>
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
extern "C" {
#include "../telemetry/most_proto.h"
}

namespace suprapro {
// Manager owns registration and delivery. The caller holds the diagnostic
// lease during each read. No caller-supplied service, address or payload.
class MostReader {
public:
    struct Batch {
        bool grouped=false,fallback=false;
        Reading rpm,pressure;
    };

private:
    unsigned singleCost[3]={},slowBatches=0;
    bool singlesOnly=false;

    int fd=-1;
    uint32_t sequence=0;
    // Aggregate transport counters only. Never retain payloads, addresses,
    // timestamps, identifiers or sampled values in a report.
    struct Transport {
        unsigned requests=0,failures=0,localError=0;
        unsigned results[NBT_MOST_BUSY+1]={};
        void write(FILE *f,const char *prefix) const {
            auto metric=[&](const char *name,unsigned n) {
                fprintf(f,"metric\tmost.%s_%s\t%u\n",prefix,name,n);
            };
            metric("requests",requests);
            metric("failures",failures);
            metric("sent",results[NBT_MOST_SENT]);
            metric("not_allowed",results[NBT_MOST_NOT_ALLOWED]);
            metric("bad_request",results[NBT_MOST_BAD_REQUEST]);
            metric("not_up",results[NBT_MOST_NOT_UP]);
            metric("no_destination",results[NBT_MOST_NO_DESTINATION]);
            metric("send_failed",results[NBT_MOST_SEND_FAILED]);
            metric("busy",results[NBT_MOST_BUSY]);
            metric("local_error",localError);
        }
    };
    struct Health {
        Transport engine,tyre;
        int link=-1;
        unsigned transitions=0,states[NBT_MOST_LINK_UP+1]={};
        unsigned dropped=0,registries=0,routes=0,reports=0,errors=0;
        unsigned ring=0,gateway=0,otherInstance=0,unusable=0,missing=0;
        unsigned ackTimeout=0,replyTimeout=0,noMatch=0,rejected=0,invalid=0,valid=0;
    } health;
    std::atomic<bool> stopped{false};
    enum { Block=0x06, Instance=0xf0, Function=0x050, Source=0x63, Routine=0x0f0b };

    enum { Dsc=0x29, Identity=0xf150, Travel=0xdbf5 };
    enum class Gate { Unchecked, Verified, Disabled };
    Gate brake=Gate::Unchecked;

    static Reading error(Diag::Status status) { return {status,0,false}; }

    uint16_t vehicle=0;
    bool paused=false;
    uint64_t nextPoll=0;
    uint32_t tyreSequence=0;
    bool gatewayBlocked=false;
    uint32_t gatewayRequest[2]={};
    const char *discovery="Waiting for registry";
    static bool ring(uint16_t address) { return address>=0x100 && address<=0x4fff; }
    bool gateway() const { return vehicle && !ring(vehicle); }
    void route(uint16_t address) {
        if(vehicle!=address) {
            ++health.routes;
            gatewayBlocked=false;
            gatewayRequest[0]=gatewayRequest[1]=0;
            tyres.clear();
        }
        vehicle=address;
        tyres.route=paused?"Link down":discovery;
    }
    void registry(const uint8_t *wire,size_t n) {
        nbt_most_wire_entry entries[NBT_MOST_WIRE_REGISTRY_MAX];
        long count=nbt_most_wire_decode_registry(wire,n,entries,NBT_MOST_WIRE_REGISTRY_MAX);
        if(count<0) {
            discovery="Invalid registry";
            route(0);
            return;
        }
        ++health.registries;
        uint16_t node=0,local=0;
        bool other=false,exact=false;
        for(long i=0;i<count && i<long(NBT_MOST_WIRE_REGISTRY_MAX);++i) {
            const auto &e=entries[i];
            if(e.key!=0x0500) {
                if((e.key>>8)==5) other=true;
                continue;
            }
            exact=true;
            if(!e.address || e.address==0xffff) continue;
            if(ring(e.address)) {
                if(!node) node=e.address;
            } else if(!local) local=e.address;
        }
        // Count registry outcomes only. Never persist addresses or guess an instance.
        if(node) { ++health.ring; discovery="Vehicle found"; }
        else if(local) { ++health.gateway; discovery="Gateway found"; }
        else if(exact) { ++health.unusable; discovery="No usable address"; }
        else if(other) { ++health.otherInstance; discovery="Other instance"; }
        else { ++health.missing; discovery="Vehicle absent"; }
        route(node?node:local);
        if(!paused && gatewayBlocked) tyres.route="Gateway unavailable";
    }
    // Manager restricts functions. Keep the operation and empty body fixed here.
    void pollTyres() {
        const uint64_t now=nbt::app::monotonic_ms();
        if(paused || !vehicle || gatewayBlocked || now<nextPoll) return;
        nextPoll=now+1000;
        const uint16_t ids[]={Tyres::Units,Tyres::Status,Tyres::Pressure,Tyres::Temperature};
        for(auto id:ids) {
            // Manager's off-ring exception only permits these two empty Gets.
            if(gateway() && id!=Tyres::Pressure && id!=Tyres::Temperature) continue;
            if(stopped.load()) return;
            nbt_most_wire_message get={};
            get.dst=vehicle;
            get.fblock=5;
            get.fkt=id;
            get.op=1;
            get.request=0x80000000u | (++tyreSequence & 0x7fffffffu);
            uint8_t wire[32];
            const long n=nbt_most_wire_encode_message(NBT_MOST_WIRE_SEND,&get,wire,sizeof wire);
            if(gateway()) gatewayRequest[id==Tyres::Temperature]=get.request;
            ++health.tyre.requests;
            if(n<=0 || send(fd,wire,n,MSG_DONTWAIT)!=n) {
                ++health.tyre.localError;
                ++health.tyre.failures;
                tyres.route="Send failed";
                ++tyres.failed;
                break;
            }
            ++tyres.requested;
        }
    }

    bool engineResult(const uint8_t *wire,size_t n,nbt_most_wire_result &result) {
        if(nbt_most_wire_decode_result(wire,n,&result)) return false;
        if(!(result.request&0x80000000u)) return result.request==sequence;
        ++health.tyre.results[result.code];
        if(result.code!=NBT_MOST_SENT) ++health.tyre.failures;
        if(result.code==NBT_MOST_SENT) ++tyres.handedOff;
        else ++tyres.failed;
        if(!paused && vehicle) {
            if(gateway()) {
                if(result.request!=gatewayRequest[0] && result.request!=gatewayRequest[1]) return false;
                // Older hosts reject off-ring sends. Stop until the route changes.
                if(result.code==NBT_MOST_NO_DESTINATION || result.code==NBT_MOST_NOT_ALLOWED)
                    gatewayBlocked=true;
                if(gatewayBlocked) { tyres.route="Gateway unavailable"; return false; }
            }
            switch(result.code) {
            case NBT_MOST_SENT: tyres.route=gateway()?"Gateway sent":"Sent"; break;
            case NBT_MOST_BUSY: tyres.route="Busy"; break;
            case NBT_MOST_NOT_ALLOWED: tyres.route="Refused"; break;
            case NBT_MOST_NO_DESTINATION: tyres.route="No destination"; break;
            case NBT_MOST_NOT_UP: tyres.route="Link down"; break;
            default: tyres.route="Send failed"; break;
            }
        }
        return false;
    }

    // The same Manager socket carries unsolicited Vehicle notifications,
    // including while waiting for the send acknowledgement after a reply.
    // Only tunnel reports participate in diagnostic matching and timeouts.
    bool diagnostic(const uint8_t *wire,size_t n,nbt_most_wire_message &msg) {
        if(nbt_most_wire_decode_message(wire,n,&msg)) return false;
        if(msg.dropped>health.dropped) health.dropped=msg.dropped;
        if(!paused && vehicle && msg.fblock==5 && msg.inst==0) {
            if(msg.src!=vehicle) { ++tyres.otherSource; return false; }
            if(msg.op==0x0c) {
                ++health.reports;
                tyres.observe(nbt::app::monotonic_ms(),msg.fkt,msg.data,msg.length);
            } else if(msg.op==0x0f) {
                ++health.errors;
                tyres.observe(nbt::app::monotonic_ms(),msg.fkt,nullptr,0);
            }
        }
        return msg.fblock==Block && msg.inst==Instance && msg.fkt==Function;
    }
    bool linkLost(const uint8_t *wire,size_t n) {
        nbt_most_wire_state state;
        if(nbt_most_wire_decode_state(wire,n,&state)) return false;
        if(state.dropped>health.dropped) health.dropped=state.dropped;
        if(health.link!=state.link) {
            if(health.link>=0) ++health.transitions;
            ++health.states[state.link];
            health.link=state.link;
        }
        paused=state.link!=NBT_MOST_LINK_UP;
        if(!paused) {
            tyres.route=gatewayBlocked?"Gateway unavailable":discovery;
            return false;
        }
        tyres.route="Link down";
        // Manager deduplicates identical registries until a full detach.
        // Forget measurements on every interruption, but retain the source
        // through COMM_LOST so UP can resume without a new registry.
        tyres.clear();
        if(state.link!=NBT_MOST_LINK_COMM_LOST) {
            discovery="Waiting for registry";
            route(0);
        }
        return true;
    }

    // Only complete a request on a matching reply. Pending responses and
    // unrelated traffic leave the original deadline unchanged.
    static bool answer(const nbt_most_wire_message &msg,const scalar &r,Reading &value,Batch *batch) {
        if(msg.op==15 || msg.length<5) return false;
        // Match SupraLink h_report: the two routing bytes and outer padding
        // are transport details. Require the full matching inner UDS response.
        const uint8_t *p=msg.data+2;
        if(p[0]==0x7f && p[1]==0x31) {
            if(p[2]==0x78) return false;
            value=error(p[2]==0x21?Diag::kBusy:Diag::kNoRoute);
            return true;
        }
        uint8_t reply[16];
        size_t size=0;
        if(msg.length<9 || p[4]!=r.target ||
           most_tunnel_parse(p,msg.length-2,Routine,reply,sizeof reply,&size) ||
           size<3) return false;
        if(reply[0]==0x7f) {
            if(reply[1]!=0x22 || reply[2]==0x78) return false;
            value={Diag::kOk,0,false,Issue::Rejected};
            value.negativeCode=reply[2];
            return true;
        }
        if(reply[0]!=0x62 || reply[1]!=uint8_t(r.id>>8) || reply[2]!=uint8_t(r.id)) return false;
        if(batch) {
            // Beta.9 collector's Overview group. Validate the *whole* response
            // before publishing any member, including ordered DID echoes.
            const scalar &rpm=*instrument(RPM),&pressure=*instrument(PRESSURE);
            if(size!=13) {
                value={Diag::kOk,0,false,Issue::BadLength};
                return true;
            }
            if(reply[5]!=uint8_t(rpm.id>>8) || reply[6]!=uint8_t(rpm.id) ||
               reply[9]!=uint8_t(pressure.id>>8) || reply[10]!=uint8_t(pressure.id)) {
                value={Diag::kOk,0,false,Issue::NoMatch};
                return true;
            }
            value=decodeScalar(r,reply+3,2);
            batch->rpm=decodeScalar(rpm,reply+7,2);
            batch->pressure=decodeScalar(pressure,reply+11,2);
            if(!batch->rpm.valid || !batch->pressure.valid)
                value={Diag::kOk,0,false,Issue::OutOfRange};
            return true;
        }
        // A late triplet can arrive during the first single BOOST fallback.
        if(r.channel==BOOST && size==13) return false;
        if(r.target==Dsc && r.id==Identity) {
            // SupraLink's DSC variant check. Never interpret an identity as travel.
            static const uint8_t expected[]={0x62,0xf1,0x50,0x0f,0x25,0x10};
            if(size!=sizeof expected) value={Diag::kOk,0,false,Issue::BadLength};
            else if(memcmp(reply,expected,sizeof expected)) value={Diag::kOk,0,false,Issue::Rejected};
            else value={Diag::kOk,0,false,Issue::None};
        } else if(auxiliaryInstrument(r.channel)==&r) value=decodeAuxiliary(r,reply+3,size-3);
        else value=decodeScalar(r,reply+3,size-3);
        value.payloadBytes=int(size-3);
        return true;
    }

public:
    // The direct diagnostic worker owns this socket until the one-way
    // switch to Manager, then the display loop handles Vehicle reports.
    Tyres tyres;

    struct Snapshot {
        Health health;
        Tyres tyres;
        void writeHealth(FILE *f) const { writeCounters(f,health,tyres); }
    };
    Snapshot snapshot() const { return {health,tyres}; }
    void writeHealth(FILE *f) const { writeCounters(f,health,tyres); }

private:
    static void writeCounters(FILE *f,const Health &health,const Tyres &tyres) {
        if(!f) return;
        auto metric=[&](const char *name,unsigned n) {
            fprintf(f,"metric\tmost.%s\t%u\n",name,n);
        };
        metric("link_changes",health.transitions);
        metric("link_up",health.states[NBT_MOST_LINK_UP]);
        metric("link_detached",health.states[NBT_MOST_LINK_DETACHED]);
        metric("link_registering",health.states[NBT_MOST_LINK_REGISTERING]);
        metric("link_refused",health.states[NBT_MOST_LINK_REFUSED]);
        metric("link_comm_lost",health.states[NBT_MOST_LINK_COMM_LOST]);
        metric("host_dropped",health.dropped);
        metric("registry_updates",health.registries);
        metric("vehicle_ring",health.ring);
        metric("vehicle_gateway",health.gateway);
        metric("vehicle_other_instance",health.otherInstance);
        metric("vehicle_unusable",health.unusable);
        metric("vehicle_missing",health.missing);
        metric("tyre_route_changes",health.routes);
        metric("tyre_other_source",tyres.otherSource);
        metric("tyre_reports",health.reports);
        metric("tyre_errors",health.errors);
        metric("engine_reply_timeout",health.replyTimeout);
        metric("engine_ack_timeout",health.ackTimeout);
        metric("engine_no_match",health.noMatch);
        metric("engine_rejected",health.rejected);
        metric("engine_invalid",health.invalid);
        metric("engine_valid",health.valid);
        health.engine.write(f,"engine");
        health.tyre.write(f,"tyre");
    }

public:
    bool init() {
        const char *s=getenv("NBT_MOST_FD");
        fd=s && !strcmp(s,"6")?6:-1;
        return fd>=0;
    }
    void cancel() { stopped.store(true); }

    // While Manager owns engine diagnostics, continue processing only the
    // independent Vehicle service. No tunnel request or local lease here.
    void serviceTyres() {
        if(drain()==Diag::kOk) pollTyres();
    }

    Reading read(const scalar &r) {
        if(instrument(r.channel)!=&r && auxiliaryInstrument(r.channel)!=&r) return error(Diag::kMalformed);
        return request(r);
    }

    // At most one request per lease. Prime from valid individual reads first.
    // Only replace an existing BOOST turn. Singles remain the fallback for
    // this launch, without a hidden immediate retry or extra gateway traffic.
    Reading readBatch(const scalar &r,Batch &batch) {
        batch=Batch{};
        batch.fallback=singlesOnly;
        if(instrument(r.channel)!=&r) return error(Diag::kMalformed);
        if(singlesOnly || (r.channel!=BOOST && r.channel!=RPM && r.channel!=PRESSURE))
            return read(r);
        batch.grouped=r.channel==BOOST && singleCost[0] && singleCost[1] && singleCost[2];
        const uint64_t start=nbt::app::monotonic_ms();
        Reading result=request(r,batch.grouped?&batch:nullptr);
        const uint64_t finish=nbt::app::monotonic_ms();
        const unsigned cost=unsigned(finish-start)+replyPause(start,finish);
        if(!batch.grouped) {
            singleCost[r.channel==BOOST?0:r.channel==RPM?1:2]=result.valid?cost:0;
        } else if(!result.valid) {
            batch.rpm=batch.pressure=Reading{};
            singlesOnly=true;
        } else {
            // Account for the mandatory pause between transactions. Revert
            // if the triplet repeatedly costs almost as much as three singles.
            unsigned separate=singleCost[0]+singleCost[1]+singleCost[2];
            slowBatches=cost*10>=separate*9 ? slowBatches+1:0;
            if(slowBatches>=3) singlesOnly=true;
        }
        batch.fallback=singlesOnly;
        return result;
    }

    // Explicit opt-in only, on the same worker and lease as engine requests.
    // One request per call. Any failure closes this gate for the entire launch.
    Reading readBrake() {
        if(brake==Gate::Disabled) return error(Diag::kRefused);
        const scalar identity={BRAKE,Dsc,0x22,Identity,3,0};
        const scalar travel={BRAKE,Dsc,0x22,Travel,8,1000};
        const bool checking=brake==Gate::Unchecked;
        brake=Gate::Disabled;
        Reading reply=request(checking?identity:travel);
        if(reply.status==Diag::kOk && reply.issue==Issue::None && reply.valid!=checking)
            brake=Gate::Verified;
        return reply;
    }

private:
    // Count a grouped read as one engine exchange and exclude optional DSC probes.
    Reading request(const scalar &r,Batch *batch=nullptr) {
        Reading reading=transact(r,batch);
        if(r.target==Dsc || reading.status==Diag::kCancelled) return reading;
        ++health.engine.requests;
        if(reading.valid) ++health.valid;
        else {
            ++health.engine.failures;
            if(reading.status==Diag::kNoChannel) ++health.engine.localError;
            if(reading.issue==Issue::NoMatch) ++health.noMatch;
            else if(reading.issue==Issue::Rejected) ++health.rejected;
            else if(reading.status==Diag::kOk) ++health.invalid;
        }
        return reading;
    }

    Diag::Status drain() {
        if(stopped.load()) return Diag::kCancelled;
        if(fd<0) return Diag::kNoChannel;
        uint8_t wire[NBT_MOST_WIRE_RECORD_MAX+1];
        // Reports have no request number. Never consume one queued before
        // this request as its response. Bound the drain under sustained load.
        for(unsigned i=0;;++i) {
            if(stopped.load()) return Diag::kCancelled;
            if(i==128) return Diag::kBusy;
            ssize_t n=recv(fd,wire,sizeof wire,MSG_DONTWAIT);
            if(n<0 && (errno==EAGAIN || errno==EWOULDBLOCK)) break;
            if(n<0 && errno==EINTR) continue;
            if(n<=0) return Diag::kNoChannel;
            const int type=nbt_most_wire_type(wire,n);
            if(type==NBT_MOST_WIRE_MESSAGE) {
                nbt_most_wire_message queued;
                diagnostic(wire,n,queued); // Preserve tyres, discard old diagnostic replies.
            } else if(type==NBT_MOST_WIRE_RESULT) {
                nbt_most_wire_result queued;
                engineResult(wire,n,queued);
            } else if(type==NBT_MOST_WIRE_REGISTRY) registry(wire,n);
            else if(type==NBT_MOST_WIRE_STATE) linkLost(wire,n);
        }
        return Diag::kOk;
    }

    Reading transact(const scalar &r,Batch *batch) {
        const auto status=drain();
        if(status!=Diag::kOk) return error(status);
        uint8_t wire[NBT_MOST_WIRE_RECORD_MAX+1];
        uint8_t uds[7]={0x22,uint8_t(r.id>>8),uint8_t(r.id)};
        unsigned size=3;
        if(batch) {
            const scalar *rpm=instrument(RPM),*pressure=instrument(PRESSURE);
            if(&r!=instrument(BOOST) || !rpm || !pressure ||
               r.bytes!=2 || rpm->bytes!=2 || pressure->bytes!=2) return error(Diag::kMalformed);
            uds[3]=rpm->id>>8; uds[4]=rpm->id;
            uds[5]=pressure->id>>8; uds[6]=pressure->id;
            size=7;
        }
        uint8_t frame[16];
        nbt_most_wire_message msg={};
        msg.fblock=Block;
        msg.inst=Instance;
        msg.fkt=Function;
        msg.data=frame;
        msg.length=most_tunnel_build(frame,sizeof frame,Source,Instance,Routine,r.target,uds,size);
        if(msg.length!=size+9) return error(Diag::kMalformed);
        sequence=(sequence+1)&0x7fffffffu;
        msg.request=sequence;
        const long length=nbt_most_wire_encode_message(NBT_MOST_WIRE_SEND,&msg,wire,sizeof wire);
        if(length<0) return error(Diag::kMalformed);
        if(send(fd,wire,length,MSG_DONTWAIT)!=length) {
            const bool busy=errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR;
            if(busy && r.target!=Dsc) ++health.engine.localError;
            return error(busy?Diag::kBusy:Diag::kNoChannel);
        }

        if(r.target!=Dsc) pollTyres();

        // Bound the impact of an unsupported optional route on engine telemetry.
        const bool optional=batch || r.target==Dsc || auxiliaryInstrument(r.channel)==&r;
        const uint64_t deadline=nbt::app::monotonic_ms()+(optional?500:2000);
        Reading value=error(Diag::kTimeout);
        bool sent=false,received=false;
        unsigned reports=0;
        while(!stopped.load()) {
            uint64_t now=nbt::app::monotonic_ms();
            if(!now || now>=deadline) {
                if(r.target!=Dsc) {
                    if(!sent) ++health.ackTimeout;
                    else if(!reports) ++health.replyTimeout;
                }
                return {Diag::kTimeout,0,false,reports && !received?Issue::NoMatch:Issue::Timeout};
            }
            pollfd wait={fd,POLLIN,0};
            int ready=poll(&wait,1,deadline-now>25?25:int(deadline-now));
            if((ready<0 && errno==EINTR) || ready==0) continue;
            if(ready<0 || !(wait.revents&POLLIN)) return error(Diag::kNoChannel);
            ssize_t n=recv(fd,wire,sizeof wire,MSG_DONTWAIT);
            if(n<0 && (errno==EINTR || errno==EAGAIN || errno==EWOULDBLOCK)) continue;
            if(n<=0) return error(Diag::kNoChannel);
            int type=nbt_most_wire_type(wire,n);
            if(type==NBT_MOST_WIRE_RESULT) {
                nbt_most_wire_result result;
                if(!engineResult(wire,n,result)) continue;
                if(!sent && r.target!=Dsc) ++health.engine.results[result.code];
                switch(result.code) {
                case NBT_MOST_SENT: sent=true; break;
                case NBT_MOST_BUSY: return error(Diag::kBusy);
                case NBT_MOST_NOT_ALLOWED: return error(Diag::kRefused);
                case NBT_MOST_BAD_REQUEST: return error(Diag::kMalformed);
                default: return error(Diag::kNoRoute);
                }
            } else if(type==NBT_MOST_WIRE_MESSAGE) {
                nbt_most_wire_message response;
                if(diagnostic(wire,n,response) && !received) {
                    ++reports;
                    received=answer(response,r,value,batch);
                }
            } else if(type==NBT_MOST_WIRE_REGISTRY) {
                registry(wire,n);
            } else if(type==NBT_MOST_WIRE_STATE && linkLost(wire,n)) {
                return error(Diag::kNoRoute);
            }
            if(sent && received) return value;
        }
        return error(Diag::kCancelled);
    }
};
}
