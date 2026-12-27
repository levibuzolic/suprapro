// Host-only comparison. A local datagram pair replaces the Manager bridge.
// No network, DSI client, car or signing key.
#include "most_reader.h"
#include <thread>
#include <unistd.h>
#include "nbt/most/most_session.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

using suprapro::Tyres;
using nbt::most::MostSession;

static const struct Property {
    uint16_t id;
    uint8_t length;
    uint8_t status[12];
} properties[]={
    {Tyres::Units,12,{0,0,0,1,0,0,0,3}},
    {Tyres::Status,5,{0,0,0x20,0,0}},
    {Tyres::Pressure,8,{1,86,1,84,1,94,1,92}},
    {Tyres::Temperature,8,{0,72,0,74,0,81,0,84}}
};

static void run(const char *rules,bool direct) {
    nbt_most_policy policy={};
    assert(!nbt_most_policy_parse(rules,&policy));
    MostSession host;
    assert(host.configure("suprapro-live",&policy));
    const uint8_t client[]={7,0,0,0,0x34,0x12};
    uint32_t id=0;
    assert(host.acceptClientReply(client,sizeof client,&id)==nbt::most::ClientAccepted);
    nbt_most_wire_state state;
    host.updateLink(NBT_MOST_LINK_UP,&state);

    uint8_t wire[128];
    const unsigned char *payload=nullptr;
    size_t size=0;
    auto prepare=[&](uint16_t fkt) {
        nbt_most_wire_message get={};
        get.fblock=5;
        get.fkt=fkt;
        get.op=1;
        get.request=fkt;
        const long n=nbt_most_wire_encode_message(NBT_MOST_WIRE_SEND,&get,wire,sizeof wire);
        assert(n==24);
        return host.prepareSend(wire,n,1000,&payload,&size);
    };
    if(direct) assert(prepare(Tyres::Units)==NBT_MOST_NO_DESTINATION);
    const uint8_t registry[]={1,0,0,0,1,1,0,5}; // Vehicle 05.00 on synthetic node 0101
    assert(host.updateRegistry(registry,sizeof registry,wire,sizeof wire)>0);
    if(!direct) assert(host.prepareSubscription(0,&payload)>0);
    Tyres tyres;
    for(const auto &p:properties) {
        assert(nbt_most_policy_receives(&policy,5,0,p.id));
        const auto result=prepare(p.id);
        if(!direct) {
            assert(result==NBT_MOST_NOT_ALLOWED);
            continue;
        }
        assert(result==NBT_MOST_SENT);
        // Validate the prepared DSI envelope. The real relay would hand it
        // to the server here. This test stops at the in-memory boundary.
        assert(size==36 && payload[16]==1 && payload[17]==1);
        assert(payload[20]==5 && payload[21]==0 && (payload[22]+256*payload[23])==p.id);
        assert(payload[24]==1 && !payload[32] && !payload[33] && !payload[34] && !payload[35]);

        nbt_most_message reply={};
        reply.fblock=5;
        reply.src=0x101;
        reply.dst=state.address;
        reply.fkt=p.id;
        reply.op=12;
        reply.data=p.status;
        reply.length=p.length;
        long n=host.encodeForwarded(&reply,0,wire,sizeof wire);
        nbt_most_wire_message received;
        assert(n>0 && !nbt_most_wire_decode_message(wire,n,&received));
        assert(received.src==0x101 && received.op==12);
        tyres.observe(1000,received.fkt,received.data,received.length);
    }
    assert(prepare(0xc03)==NBT_MOST_NOT_ALLOWED);
    snapshot s={};
    s.time=1100;
    tyres.apply(s);
    if(direct) {
        assert((s.valid&WHEEL_BITS)==WHEEL_BITS && s.value[FL_P]==34.2 && s.value[RR_T]==44);
        s.time=1000+Tyres::MaxAgeMs+1;
        tyres.apply(s);
        assert(!(s.valid&WHEEL_BITS));
    } else assert(!(s.valid&WHEEL_BITS));
    puts(direct?"Build 15: 4 Gets prepared, 8 synthetic values decoded, all expire."
               :"Build 14: subscription prepared, all 4 explicit Gets refused.");
}

// No sleeps between synthetic rounds. Bound both ends even if a test fails
// to supply the expected datagram while the monotonic clock is frozen.
static uint64_t now=1000;
namespace nbt { namespace app {
uint64_t monotonic_ms() { return now; }
}}

static void gateway(const char *rules) {
    alarm(8);
    int ends[2];
    assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,ends));
    const int peer=ends[1]==6?dup(ends[1]):ends[1];
    assert(peer>=0 && dup2(ends[0],6)==6);
    if(ends[0]!=6) close(ends[0]);
    assert(!setenv("NBT_MOST_FD","6",1));
    suprapro::MostReader reader;
    assert(reader.init());

    MostSession host;
    nbt_most_policy policy={};
    assert(!nbt_most_policy_parse(rules,&policy) && host.configure("suprapro-live",&policy));
    const uint8_t client[]={7,0,0,0,0x34,0x12};
    uint32_t id=0;
    assert(host.acceptClientReply(client,sizeof client,&id)==nbt::most::ClientAccepted);
    uint8_t wire[128];
    auto deliver=[&](long n) { assert(n>0 && send(peer,wire,n,0)==n); };
    nbt_most_wire_state state;
    host.updateLink(NBT_MOST_LINK_UP,&state);
    deliver(nbt_most_wire_encode_state(&state,wire,sizeof wire));
    // Tunnel 06.F0 on ring node 0111. Vehicle 05.00 at gateway 5000.
    const uint8_t registry[]={2,0,0,0,0x11,1,0xf0,6,0,0x50,0,5};
    deliver(host.updateRegistry(registry,sizeof registry,wire,sizeof wire));
    auto report=[&](const Property &p) {
        assert(nbt_most_policy_receives(&policy,5,0,p.id));
        nbt_most_message reply={};
        reply.fblock=5;
        reply.src=0x5000;
        reply.dst=state.address;
        reply.fkt=p.id;
        reply.op=12;
        reply.data=p.status;
        reply.length=p.length;
        deliver(host.encodeForwarded(&reply,0,wire,sizeof wire));
    };

    const unsigned char *payload=nullptr;
    size_t size=0;
    // No explicit units or status read is permitted at this address.
    for(auto f:{Tyres::Units,Tyres::Status}) {
        nbt_most_wire_message get={};
        get.fblock=5;
        get.dst=0x5000;
        get.fkt=f;
        get.op=1;
        long n=nbt_most_wire_encode_message(NBT_MOST_WIRE_SEND,&get,wire,sizeof wire);
        assert(n==24 && host.prepareSend(wire,n,now,&payload,&size)==NBT_MOST_NO_DESTINATION);
    }

    snapshot s={};
    for(unsigned round=0;round<3;++round) {
        now=1000+round*1000;
        // Gateway never replies to C1F. iDrive supplies configuration on
        // round two, then unsolicited C01 status unlocks fresh wheel data.
        if(round==1) reader.tyres.observeCdsUnits(now,3,1);
        if(round==2 && TEST_GATEWAY_GET) report(properties[1]);
        std::thread worker([&] {
            auto rpm=reader.read(*suprapro::instrument(RPM));
            assert(rpm.valid && rpm.value==3085);
        });
        // On older hosts the first denied pair suspends polling for this route.
        unsigned records=(!round || TEST_GATEWAY_GET)?3u:1u;
        for(unsigned i=0;i<records;++i) {
            pollfd wait={peer,POLLIN,0};
            assert(poll(&wait,1,1000)==1);
            const long n=recv(peer,wire,sizeof wire,0);
            nbt_most_wire_message request={};
            assert(n>0 && nbt_most_wire_type(wire,n)==NBT_MOST_WIRE_SEND);
            assert(!nbt_most_wire_decode_message(wire,n,&request));
            uint8_t status=host.prepareSend(wire,n,now,&payload,&size);
            if(!i) {
                assert(request.fblock==6 && request.inst==0xf0 && status==NBT_MOST_SENT);
            } else {
                assert(request.fblock==5 && request.inst==0 && request.dst==0x5000);
                assert(request.op==1 && !request.length && request.fkt==properties[i+1].id);
                assert(status==(TEST_GATEWAY_GET?NBT_MOST_SENT:NBT_MOST_NO_DESTINATION));
                if(TEST_GATEWAY_GET) {
                    assert(size==36 && payload[16]==0 && payload[17]==0x50 && payload[24]==1);
                    assert(host.prepareSend(wire,n,now+999,&payload,&size)==NBT_MOST_BUSY);
                }
            }
            const nbt_most_wire_result result={request.request,status};
            deliver(nbt_most_wire_encode_result(&result,wire,sizeof wire));
            if(i && status==NBT_MOST_SENT) report(properties[i+1]);
        }
        const uint8_t rpm[]={0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0x18,0x1a};
        nbt_most_message response={};
        response.src=0x111;
        response.dst=state.address;
        response.fblock=6;
        response.inst=0xf0;
        response.fkt=0x50;
        response.op=12;
        response.data=rpm;
        response.length=sizeof rpm;
        deliver(host.encodeForwarded(&response,0,wire,sizeof wire));
        worker.join();
        assert(recv(peer,wire,sizeof wire,MSG_DONTWAIT)<0 && (errno==EAGAIN || errno==EWOULDBLOCK));
        assert(reader.tyres.requested==(TEST_GATEWAY_GET?2*(round+1):2u));
        assert(reader.tyres.handedOff==(TEST_GATEWAY_GET?reader.tyres.requested:0u));
        assert(reader.tyres.failed==(TEST_GATEWAY_GET?0u:2u));
        assert(!reader.tyres.count(Tyres::Units));
        s.time=now;
        reader.tyres.apply(s);
        assert((s.valid&WHEEL_BITS)==(TEST_GATEWAY_GET && round==2?WHEEL_BITS:0));
        assert(reader.tyres.count(Tyres::Temperature)==(TEST_GATEWAY_GET?round+1:0u));
        assert(reader.tyres.count(Tyres::Pressure)==(TEST_GATEWAY_GET?round+1:0u));
    }
    close(peer);
    close(6);
    alarm(0);
    puts(TEST_GATEWAY_GET?"Manager 0.57.1 gateway: C02/C09 accepted, readings withheld until units and status."
                         :"Manager 0.43 gateway: C02/C09 refused with NO_DESTINATION, engine unaffected.");
}

int main(int argc,char **argv) {
    assert(argc==2);
    run("rx:06.F0.050,tx:06.F0.050,ctl:06.F0,"
        "rx:05.00.C1F,rx:05.00.C01,rx:05.00.C02,rx:05.00.C09,"
        "sub:05.00.C1F,sub:05.00.C01,sub:05.00.C02,sub:05.00.C09",false);
    run(argv[1],true);
    gateway(argv[1]);
}
