// Host-only comparison. No socket, DSI client, car or signing key.
#include "tyres.h"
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
        s.time=4501;
        tyres.apply(s);
        assert(!(s.valid&WHEEL_BITS));
    } else assert(!(s.valid&WHEEL_BITS));
    puts(direct?"Build 15: 4 Gets prepared, 8 synthetic values decoded, all expire."
               :"Build 14: subscription prepared, all 4 explicit Gets refused.");
}

int main(int argc,char **argv) {
    assert(argc==2);
    run("rx:06.F0.050,tx:06.F0.050,ctl:06.F0,"
        "rx:05.00.C1F,rx:05.00.C01,rx:05.00.C02,rx:05.00.C09,"
        "sub:05.00.C1F,sub:05.00.C01,sub:05.00.C02,sub:05.00.C09",false);
    run(argv[1],true);
}
