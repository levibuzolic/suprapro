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

static void report(std::initializer_list<uint8_t> payload,uint8_t op=0xc,
                   uint8_t block=6,uint8_t instance=0xf0,uint16_t function=0x50) {
    nbt_most_wire_message m={};
    m.src=0x401; m.dst=0x402; m.fblock=block; m.inst=instance; m.fkt=function; m.op=op;
    m.data=payload.begin();
    m.length=payload.size();
    uint8_t wire[128];
    sendRecord(wire,nbt_most_wire_encode_message(NBT_MOST_WIRE_MESSAGE,&m,wire,sizeof wire));
}

static void noRequest() {
    pollfd fd={peer,POLLIN,0};
    assert(poll(&fd,1,0)==0);
}

template<typename Read,typename Respond>
static Reading exchangeRequest(uint8_t ecu,unsigned did,Read read,Respond respond) {
    Reading reading={};
    std::thread worker([&] { reading=read(); });
    uint8_t wire[NBT_MOST_WIRE_RECORD_MAX];
    const auto n=recv(peer,wire,sizeof wire,0);
    nbt_most_wire_message m={};
    assert(n>0 && nbt_most_wire_type(wire,n)==NBT_MOST_WIRE_SEND);
    assert(!nbt_most_wire_decode_message(wire,n,&m));
    assert(m.fblock==6 && m.inst==0xf0 && m.fkt==0x50 && m.op==0);
    const uint8_t expected[]={0x63,0xf0,0x31,1,0x0f,0x0b,ecu,0,3,
                              0x22,uint8_t(did>>8),uint8_t(did)};
    assert(m.length==sizeof expected && !memcmp(m.data,expected,sizeof expected));
    respond(m.request);
    worker.join();
    noRequest();
    return reading;
}

template<typename Respond>
static Reading exchange(MostReader &reader,unsigned ch,Respond respond) {
    const scalar &r=*instrument(ch);
    return exchangeRequest(0x12,r.id,[&] { return reader.read(r); },respond);
}

template<typename Respond>
static Reading chassis(MostReader &reader,unsigned did,Respond respond) {
    return exchangeRequest(0x29,did,[&] { return reader.readBrake(); },respond);
}

static void blocked(MostReader &reader) {
    assert(reader.readBrake().status==Diag::kRefused);
    noRequest();
}

static void identify(MostReader &reader) {
    assert(reader.init());
    auto checked=chassis(reader,0xf150,[](uint32_t id) {
        // Ignore a different ECU, an unrelated DID and a response pending.
        report({0xf0,0x63,0x71,1,15,11,0x12,0,6,0x62,0xf1,0x50,0,0,0});
        report({0xf0,0x63,0x71,1,15,11,0x29,0,6,0x62,0xdb,0xf5,0,0,0});
        report({0xf0,0x63,0x71,1,15,11,0x29,0,3,0x7f,0x22,0x78});
        report({0xf0,0x63,0x71,1,15,11,0x29,0,6,0x62,0xf1,0x50,15,37,16});
        result(id,NBT_MOST_SENT);
    });
    assert(checked.status==Diag::kOk && !checked.valid && checked.issue==Issue::None);
}

static Reading travel(MostReader &reader,unsigned raw) {
    return chassis(reader,0xdbf5,[&](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x29,0,11,0x62,0xdb,0xf5,
                uint8_t(raw>>8),uint8_t(raw),1,2,3,4,5,6});
    });
}

static void brakeChecks() {
    MostReader unsupported;
    assert(unsupported.init());
    assert(!instrument(BRAKE));
    const scalar direct={BRAKE,0x29,0x22,0xdbf5,8,1000};
    assert(unsupported.read(direct).status==Diag::kMalformed);
    noRequest();
    // A stale positive identity must not unlock another controller.
    report({0xf0,0x63,0x71,1,15,11,0x29,0,6,0x62,0xf1,0x50,15,37,16});
    auto wrong=chassis(unsupported,0xf150,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x29,0,6,0x62,0xf1,0x50,15,37,17});
    });
    assert(!wrong.valid && wrong.issue==Issue::Rejected);
    blocked(unsupported);
    // A DSC failure leaves the independent engine allowlist available.
    assert(exchange(unsupported,RPM,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0,2});
    }).valid);
    blocked(unsupported);

    MostReader extra;
    assert(extra.init());
    auto malformed=chassis(extra,0xf150,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x29,0,7,0x62,0xf1,0x50,15,37,16,0});
    });
    assert(malformed.issue==Issue::BadLength && !malformed.valid);
    blocked(extra);
    MostReader denied;
    assert(denied.init());
    assert(chassis(denied,0xf150,[](uint32_t id) {
        result(id,NBT_MOST_NOT_ALLOWED);
    }).status==Diag::kRefused);
    blocked(denied);

    MostReader silent;
    assert(silent.init());
    auto timeout=chassis(silent,0xf150,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,6,0x62,0xf1,0x50,15,37,16});
    });
    assert(timeout.status==Diag::kTimeout && timeout.issue==Issue::NoMatch);
    blocked(silent);

    for(unsigned sentinel:{0x7fffu,0x8000u}) {
        MostReader reader;
        identify(reader);
        auto rest=travel(reader,0),pressed=travel(reader,4000),offset=travel(reader,0xff9c);
        assert(rest.valid && rest.value==0 && pressed.valid && pressed.value==40);
        assert(offset.valid && offset.value==-1);
        auto unavailable=travel(reader,sentinel);
        assert(!unavailable.valid && unavailable.issue==Issue::OutOfRange);
        blocked(reader);
    }
    MostReader refused;
    identify(refused);
    auto rejection=chassis(refused,0xdbf5,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x29,0,3,0x7f,0x22,0x31});
    });
    assert(rejection.issue==Issue::Rejected && rejection.negativeCode==0x31);
    blocked(refused);
    MostReader shortTravel;
    identify(shortTravel);
    auto invalid=chassis(shortTravel,0xdbf5,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x29,0,5,0x62,0xdb,0xf5,0,0});
    });
    assert(!invalid.valid && invalid.issue==Issue::BadLength && invalid.payloadBytes==2);
    blocked(shortTravel);
}

static void linkDown() {
    const nbt_most_wire_state state={NBT_MOST_LINK_COMM_LOST,0,0};
    uint8_t wire[32];
    sendRecord(wire,nbt_most_wire_encode_state(&state,wire,sizeof wire));
}

static void activeTyres() {
    MostReader reader;
    assert(reader.init());
    auto announce=[] {
        const nbt_most_wire_entry entries[]={{0x400,0x0600},{0x401,0x0500}};
        uint8_t wire[64];
        sendRecord(wire,nbt_most_wire_encode_registry(entries,2,wire,sizeof wire));
    };
    report({0,0,0xa0,0,0},0xc,5,0,0xc01); // No trusted source yet.
    announce();
    // Drain queued units and status, ignoring stale RPM, echoes and other instances.
    report({0,0,0,1,0,0,0,3,0,0,0,0},0xc,5,0,0xc1f);
    report({0,0,0xa0,0,0},0xc,5,0,0xc01);
    report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0,2});
    report({1,44,1,44,1,44,1,44},1,5,0,0xc02);
    report({1,44,1,44,1,44,1,44},0xc,5,1,0xc02);
    auto rpm=exchange(reader,RPM,[](uint32_t id) {
        for(auto f:{Tyres::Units,Tyres::Status,Tyres::Pressure,Tyres::Temperature}) {
            uint8_t wire[64];
            pollfd p={peer,POLLIN,0};
            assert(poll(&p,1,250)==1);
            ssize_t n=recv(peer,wire,sizeof wire,0);
            nbt_most_wire_message get={};
            assert(n==24 && nbt_most_wire_type(wire,n)==NBT_MOST_WIRE_SEND);
            assert(!nbt_most_wire_decode_message(wire,n,&get));
            assert(get.fblock==5 && !get.inst && get.dst==0x401 && get.fkt==f);
            assert(get.request!=id && get.op==1 && !get.length);
            result(get.request,NBT_MOST_SENT);
        }
        report({1,64,1,74,1,84,1,94},0xc,5,0,0xc02);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0x18,0x1a});
        // This arrives between the matching diagnostic reply and send result.
        report({0,70,0,71,0,72,0,73},0xc,5,0,0xc09);
        result(id,NBT_MOST_SENT);
    });
    assert(rpm.valid && rpm.value==3085);
    snapshot s={};
    s.time=nbt::app::monotonic_ms();
    reader.tyres.apply(s);
    assert(s.valid==WHEEL_BITS && s.value[FL_P]==32 && s.value[RR_T]==33);
    assert(reader.tyres.requested==4 && reader.tyres.handedOff==4 && !reader.tyres.failed);
    assert(reader.tyres.count(Tyres::Pressure)==1 && reader.tyres.count(Tyres::Temperature)==1);

    // An error withdraws the affected reading even if it carries a plausible body.
    report({1,64,1,74,1,84,1,94},0xf,5,0,0xc02);
    identify(reader);
    assert(reader.tyres.count(Tyres::Pressure)==2);
    assert(!reader.tyres.fresh(nbt::app::monotonic_ms(),Tyres::Pressure));
    assert(reader.tyres.fresh(nbt::app::monotonic_ms(),Tyres::Temperature));
    linkDown();
    assert(travel(reader,100).valid);
    assert(!reader.tyres.fresh(nbt::app::monotonic_ms(),Tyres::Temperature));

    // Manager keeps the same registry through transient communication loss.
    const nbt_most_wire_state up={NBT_MOST_LINK_UP,0x402,0};
    uint8_t wire[32];
    sendRecord(wire,nbt_most_wire_encode_state(&up,wire,sizeof wire));
    // Tyre traffic alone cannot count as a diagnostic report or extend a deadline.
    auto timeout=chassis(reader,0xdbf5,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        report({0,0,0,1,0,0,0,3,0,0,0,0},0xc,5,0,0xc1f);
        report({0,0,0xa0,0,0},0xc,5,0,0xc01);
    });
    assert(timeout.status==Diag::kTimeout && timeout.issue==Issue::Timeout);
    assert(reader.tyres.count(Tyres::Units)==2 && reader.tyres.count(Tyres::Status)==2);
    blocked(reader);
    auto lost=exchange(reader,RPM,[](uint32_t id) {
        result(id,NBT_MOST_SENT);
        linkDown();
    });
    assert(lost.status==Diag::kNoRoute && !reader.tyres.fresh(nbt::app::monotonic_ms(),Tyres::Units));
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
    activeTyres();
    Schedule retry;
    retry.complete(AFR,1000,3000,{Diag::kTimeout});
    assert(retry.next(3050) && retry.due[AFR]==8000);
    Telemetry data;
    data.update(RPM,3000,3010,{Diag::kOk,1000,true});
    data.update(BOOST,3060,3061,{Diag::kBusy});
    assert(data.view(3061).fresh==1 && !data.view(4001).fresh);
    brakeChecks();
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
