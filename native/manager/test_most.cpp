// Host only. Synthetic Manager datagrams, no car or diagnostic connection.
#include "most_reader.h"
#include "nbt/most_wire.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace suprapro;
static int peer;

static void sendRecord(const uint8_t *wire,long size) {
    assert(size>0 && send(peer,wire,size,0)==size);
}

static void result(uint32_t id,uint8_t code) {
    nbt_most_wire_result response={id,code};
    uint8_t wire[32];
    sendRecord(wire,nbt_most_wire_encode_result(&response,wire,sizeof wire));
}

static void report(std::initializer_list<uint8_t> payload,uint8_t op=0xc) {
    nbt_most_wire_message m={};
    m.src=0x401; m.dst=0x402; m.fblock=6; m.inst=0xf0; m.fkt=0x50; m.op=op;
    m.data=payload.begin();
    m.length=payload.size();
    uint8_t wire[128];
    sendRecord(wire,nbt_most_wire_encode_message(NBT_MOST_WIRE_MESSAGE,&m,wire,sizeof wire));
}

static void noRequest() {
    pollfd fd={peer,POLLIN,0};
    assert(poll(&fd,1,0)==0);
}

template<typename Respond>
static Reading exchange(MostReader &reader,unsigned ch,Respond respond) {
    const scalar &r=*instrument(ch);
    Reading reading={};
    std::thread worker([&] { reading=reader.read(r); });
    uint8_t wire[NBT_MOST_WIRE_RECORD_MAX];
    const auto n=recv(peer,wire,sizeof wire,0);
    nbt_most_wire_message m={};
    assert(n>0 && nbt_most_wire_type(wire,n)==NBT_MOST_WIRE_SEND);
    assert(!nbt_most_wire_decode_message(wire,n,&m));
    assert(m.fblock==6 && m.inst==0xf0 && m.fkt==0x50 && m.op==0);
    const uint8_t expected[]={0x63,0xf0,0x31,1,0x0f,0x0b,0x12,0,3,
                              0x22,uint8_t(r.id>>8),uint8_t(r.id)};
    assert(m.length==sizeof expected && !memcmp(m.data,expected,sizeof expected));
    respond(m.request);
    worker.join();
    noRequest();
    return reading;
}

// Isolate the AFR eligibility boundary without relying on other channels' order.
static void checkAfrIssue(const Reading &bad,Issue expected,const Reading &good) {
    bool timeout=expected==Issue::Timeout || expected==Issue::NoMatch;
    assert(!bad.valid && bad.issue==expected);
    assert(bad.status==(timeout?Diag::kTimeout:Diag::kOk));
    const uint64_t sent=1000, received=sent+(timeout?2000:25);
    const uint64_t retry=expected==Issue::OutOfRange?sent+250:received+5000;
    Schedule schedule;
    for(unsigned ch:instruments) if(ch!=AFR) schedule.due[ch]=retry+1;
    assert(schedule.next(sent)==instrument(AFR));
    schedule.complete(AFR,sent,received,bad);
    assert(!schedule.next(retry-1));
    assert(schedule.next(retry)==instrument(AFR));

    Telemetry data;
    data.update(AFR,500,525,good,Diag::kViaMost);
    data.update(AFR,sent,received,bad,Diag::kViaMost);
    auto missing=data.view(received);
    assert(!(missing.s.valid&BIT(AFR)) && missing.info.issue[AFR]==expected);
    schedule.complete(AFR,retry,retry+25,good);
    data.update(AFR,retry,retry+25,good,Diag::kViaMost);
    auto restored=data.view(retry+25);
    assert(restored.info.issue[AFR]==Issue::None && (restored.s.valid&BIT(AFR)));
    assert(restored.s.value[AFR]>14.69 && restored.s.value[AFR]<14.71);
    assert(schedule.due[AFR]==retry+250);
}

static void afrRecovery(MostReader &reader) {
    auto lambda=[&](unsigned raw) {
        return exchange(reader,AFR,[&](uint32_t id) {
            result(id,NBT_MOST_SENT);
            report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x58,0x89,
                    uint8_t(raw>>8),uint8_t(raw)});
        });
    };
    auto good=lambda(4096);
    assert(good.valid && good.issue==Issue::None);
    // Raw lambda is scaled by 16/65535. Only 0.5 through 2.0 are usable.
    assert(lambda(2048).valid && lambda(8191).valid);
    for(unsigned raw:{0u,2047u,8192u,65535u})
        checkAfrIssue(lambda(raw),Issue::OutOfRange,good);
    checkAfrIssue(exchange(reader,AFR,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,3,0x7f,0x22,0x31});
    }),Issue::Rejected,good);
    checkAfrIssue(exchange(reader,AFR,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,4,0x62,0x58,0x89,0x10});
    }),Issue::BadLength,good);
    checkAfrIssue(exchange(reader,AFR,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,0x07,0,2});
    }),Issue::NoMatch,good);
    checkAfrIssue(exchange(reader,AFR,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
    }),Issue::Timeout,good);
}

int main() {
    alarm(10);
    unsetenv("NBT_MOST_FD");
    MostReader missing;
    assert(!missing.init());
    int ends[2];
    assert(socketpair(AF_UNIX,SOCK_DGRAM,0,ends)==0);
    peer=ends[1]==6?dup(ends[1]):ends[1];
    assert(peer>=0 && dup2(ends[0],6)==6);
    assert(!setenv("NBT_MOST_FD","6",1));
    MostReader reader;
    assert(reader.init());

    scalar unsupported=*instrument(RPM);
    unsupported.service=0x2e;
    assert(!reader.read(unsupported).valid);
    noRequest();

    // A stale RPM sample queued before the request must never win.
    report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0,2});
    auto rpm=exchange(reader,RPM,[](uint32_t id) {
        result(id+1,NBT_MOST_NOT_ALLOWED);
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x42,5,0,4}); // wrong DID
        report({0xf0,0x63,0x71,1,15,11,0x29,0,5,0x62,0x48,7,0,6}); // wrong ECU
        report({0xf0,0x63,0x7f,0x31,0x78});
        report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0x18,0x1a});
    });
    assert(rpm.valid && rpm.status==Diag::kOk && rpm.value==3085);
    auto outside=exchange(reader,OUTSIDE,[](uint32_t id) {
        report({0xf0,0x63,0x71,1,15,11,0x12,0,4,0x62,0x55,0x12,128});
        result(id,NBT_MOST_SENT);
    });
    assert(outside.valid && outside.value==24);
    // Check every allowed request against independent single-channel fixtures.
    struct Case { unsigned channel,did,raw; };
    const Case fixtures[]={{BOOST,0x4205,25600},{RPM,0x4807,6170},{PEDAL,0x5545,2200},
        {INTAKE,0x580f,108},{OUTSIDE,0x5512,128},{OIL,0x4402,192},{COOLANT,0x4300,3651},
        {TRANS,0x4650,178},{AFR,0x5889,4096},{PRESSURE,0x4436,3150},{SPEED,0x4ab1,8100}};
    static_assert(sizeof fixtures/sizeof fixtures[0]==InstrumentCount,"Missing synthetic reply");
    for(const auto &f:fixtures) {
        const scalar &r=*instrument(f.channel);
        assert(r.id==f.did);
        const uint8_t hi=f.did>>8,lo=f.did;
        auto decoded=exchange(reader,f.channel,[&](uint32_t id) {
            result(id,NBT_MOST_SENT);
            if(r.bytes==1)
                report({0xf0,0x63,0x71,1,15,11,0x12,0,4,0x62,hi,lo,uint8_t(f.raw)});
            else
                report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,hi,lo,uint8_t(f.raw>>8),uint8_t(f.raw)});
        });
        assert(decoded.status==Diag::kOk && decoded.valid);
    }
    // Both upstream parsers skip the transport prefix and accept outer
    // padding. Only a matching DME response can supply a reading.
    auto variant=exchange(reader,RPM,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0,0,0x71,1,15,11,0x29,0,5,0x62,0x48,7,0,6,0},0xd);
        report({0,0,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0x18,0x1a,0,0},0xd);
    });
    assert(variant.valid && variant.value==3085);
    auto shortReply=exchange(reader,RPM,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,4,0x62,0x48,7,0});
    });
    assert(!shortReply.valid);
    auto busy=exchange(reader,BOOST,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x7f,0x31,0x21});
    });
    assert(!busy.valid && busy.status==Diag::kBusy);
    auto refused=exchange(reader,BOOST,[](uint32_t id) { result(id,NBT_MOST_NOT_ALLOWED); });
    assert(!refused.valid && refused.status==Diag::kRefused);
    afrRecovery(reader);
    auto start=std::chrono::steady_clock::now();
    auto stopped=exchange(reader,RPM,[&](uint32_t id) {
        result(id,NBT_MOST_SENT);
        reader.cancel();
    });
    assert(!stopped.valid && stopped.status==Diag::kCancelled);
    assert(std::chrono::steady_clock::now()-start<std::chrono::seconds(1));
    puts("Passed synthetic MOST request, response filtering, timeout and cancellation tests");
}
