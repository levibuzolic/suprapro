#pragma once
#include "telemetry.h"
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
    int fd=-1;
    uint32_t sequence=0;
    unsigned summaries=0;
    // Limit startup diagnostics to transport metadata. Never log payloads.
    void summary(unsigned result,unsigned reports,int op,bool matched,bool valid) {
        if(summaries++<16)
            fprintf(stderr,"MOST request=%u result=%u reports=%u op=%d matched=%d valid=%d\n",
                    unsigned(sequence),result,reports,op,int(matched),int(valid));
    }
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
    void route(uint16_t address) {
        if(vehicle!=address) tyres.clear();
        vehicle=address;
        tyres.route=paused?"Link down":vehicle?"Vehicle found":"No Vehicle route";
    }
    void registry(const uint8_t *wire,size_t n) {
        nbt_most_wire_entry entries[NBT_MOST_WIRE_REGISTRY_MAX];
        long count=nbt_most_wire_decode_registry(wire,n,entries,NBT_MOST_WIRE_REGISTRY_MAX);
        for(long i=0;i<count && i<long(NBT_MOST_WIRE_REGISTRY_MAX);++i) {
            const auto &e=entries[i];
            if(e.key==0x0500 && e.address>=0x100 && e.address<=0x4fff) {
                route(e.address);
                return;
            }
        }
        route(0);
    }
    // Manager restricts functions. Keep the operation and empty body fixed here.
    void pollTyres() {
        const uint64_t now=nbt::app::monotonic_ms();
        if(paused || !vehicle || now<nextPoll) return;
        nextPoll=now+1000;
        const uint16_t ids[]={Tyres::Units,Tyres::Status,Tyres::Pressure,Tyres::Temperature};
        for(auto id:ids) {
            if(stopped.load()) return;
            nbt_most_wire_message get={};
            get.dst=vehicle;
            get.fblock=5;
            get.fkt=id;
            get.op=1;
            get.request=0x80000000u | (++tyreSequence & 0x7fffffffu);
            uint8_t wire[32];
            const long n=nbt_most_wire_encode_message(NBT_MOST_WIRE_SEND,&get,wire,sizeof wire);
            if(n<=0 || send(fd,wire,n,MSG_DONTWAIT)!=n) {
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
        if(result.code==NBT_MOST_SENT) ++tyres.handedOff;
        else ++tyres.failed;
        if(!paused && vehicle) {
            switch(result.code) {
            case NBT_MOST_SENT: tyres.route="Sent"; break;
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
        if(!paused && vehicle && msg.fblock==5 && msg.inst==0) {
            if(msg.src!=vehicle) { ++tyres.otherSource; return false; }
            if(msg.op==0x0c) tyres.observe(nbt::app::monotonic_ms(),msg.fkt,msg.data,msg.length);
            else if(msg.op==0x0f) tyres.observe(nbt::app::monotonic_ms(),msg.fkt,nullptr,0);
        }
        return msg.fblock==Block && msg.inst==Instance && msg.fkt==Function;
    }
    bool linkLost(const uint8_t *wire,size_t n) {
        nbt_most_wire_state state;
        if(nbt_most_wire_decode_state(wire,n,&state)) return false;
        paused=state.link!=NBT_MOST_LINK_UP;
        if(!paused) {
            tyres.route=vehicle?"Vehicle found":"Waiting for registry";
            return false;
        }
        tyres.route="Link down";
        // Manager deduplicates identical registries until a full detach.
        // Forget measurements on every interruption, but retain the source
        // through COMM_LOST so UP can resume without a new registry.
        tyres.clear();
        if(state.link!=NBT_MOST_LINK_COMM_LOST) route(0);
        return true;
    }

    // Only complete a request on a matching reply. Pending responses and
    // unrelated traffic leave the original deadline unchanged.
    static bool answer(const nbt_most_wire_message &msg,const scalar &r,Reading &value) {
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
        if(r.target==Dsc && r.id==Identity) {
            // SupraLink's DSC variant check. Never interpret an identity as travel.
            static const uint8_t expected[]={0x62,0xf1,0x50,0x0f,0x25,0x10};
            if(size!=sizeof expected) value={Diag::kOk,0,false,Issue::BadLength};
            else if(memcmp(reply,expected,sizeof expected)) value={Diag::kOk,0,false,Issue::Rejected};
            else value={Diag::kOk,0,false,Issue::None};
        } else value=decodeScalar(r,reply+3,size-3);
        value.payloadBytes=int(size-3);
        return true;
    }

public:
    Tyres tyres; // Updated on the request worker only.
    bool init() {
        const char *s=getenv("NBT_MOST_FD");
        fd=s && !strcmp(s,"6")?6:-1;
        return fd>=0;
    }
    void cancel() { stopped.store(true); }

    Reading read(const scalar &r) {
        if(instrument(r.channel)!=&r) return error(Diag::kMalformed);
        return request(r);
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
    Reading request(const scalar &r) {
        if(stopped.load()) return error(Diag::kCancelled);
        if(fd<0) return error(Diag::kNoChannel);
        uint8_t wire[NBT_MOST_WIRE_RECORD_MAX+1];
        // Reports have no request number. Never consume one queued before
        // this request as its response. Bound the drain under sustained load.
        for(unsigned i=0;;++i) {
            if(stopped.load()) return error(Diag::kCancelled);
            if(i==128) return error(Diag::kBusy);
            ssize_t n=recv(fd,wire,sizeof wire,MSG_DONTWAIT);
            if(n<0 && (errno==EAGAIN || errno==EWOULDBLOCK)) break;
            if(n<0 && errno==EINTR) continue;
            if(n<=0) return error(Diag::kNoChannel);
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
        const uint8_t uds[]={0x22,uint8_t(r.id>>8),uint8_t(r.id)};
        uint8_t frame[12];
        nbt_most_wire_message msg={};
        msg.fblock=Block;
        msg.inst=Instance;
        msg.fkt=Function;
        msg.data=frame;
        msg.length=most_tunnel_build(frame,sizeof frame,Source,Instance,Routine,r.target,uds,sizeof uds);
        if(msg.length!=sizeof frame) return error(Diag::kMalformed);
        sequence=(sequence+1)&0x7fffffffu;
        msg.request=sequence;
        const long length=nbt_most_wire_encode_message(NBT_MOST_WIRE_SEND,&msg,wire,sizeof wire);
        if(length<0) return error(Diag::kMalformed);
        if(send(fd,wire,length,MSG_DONTWAIT)!=length)
            return error(errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR ? Diag::kBusy:Diag::kNoChannel);

        if(r.target!=Dsc) pollTyres();

        // Bound the impact of an unsupported optional route on engine telemetry.
        const uint64_t deadline=nbt::app::monotonic_ms()+(r.target==Dsc?500:2000);
        Reading value=error(Diag::kTimeout);
        bool sent=false,received=false;
        unsigned reports=0,code=255;
        int op=-1;
        while(!stopped.load()) {
            uint64_t now=nbt::app::monotonic_ms();
            if(!now || now>=deadline) {
                summary(code,reports,op,received,value.valid);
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
                code=result.code;
                if(code!=NBT_MOST_SENT) summary(code,reports,op,false,false);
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
                    op=response.op;
                    received=answer(response,r,value);
                }
            } else if(type==NBT_MOST_WIRE_REGISTRY) {
                registry(wire,n);
            } else if(type==NBT_MOST_WIRE_STATE && linkLost(wire,n)) {
                return error(Diag::kNoRoute);
            }
            if(sent && received) {
                summary(code,reports,op,true,value.valid);
                return value;
            }
        }
        return error(Diag::kCancelled);
    }
};
}
