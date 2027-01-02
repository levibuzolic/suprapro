// Host only. Synthetic Manager datagrams, no car or diagnostic connection.
#include "most_reader.h"
#include "nbt/most_wire.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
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
static Reading exchangeRequest(uint8_t ecu,unsigned did,Read read,Respond respond,bool grouped=false) {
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
    const uint8_t triplet[]={0x63,0xf0,0x31,1,0x0f,0x0b,0x12,0,7,
                             0x22,0x42,5,0x48,7,0x44,0x36};
    if(grouped) assert(m.length==sizeof triplet && !memcmp(m.data,triplet,sizeof triplet));
    else assert(m.length==sizeof expected && !memcmp(m.data,expected,sizeof expected));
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
    MostReader interrupted;
    identify(interrupted);
    interrupted.resume();
    blocked(interrupted);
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

static void auxiliaryChecks() {
    MostReader reader;
    assert(reader.init());
    // Permit the precise dashboard definitions, never caller-provided frames
    // or a second request for the same pump feedback identifier.
    scalar fake=*auxiliaryInstrument(RADIATOR);
    assert(reader.read(fake).status==Diag::kMalformed);
    for(const auto &r:channels) if(r.channel==TURBO_PUMP_CURRENT || r.channel==FUEL_FLOW)
        assert(reader.read(r).status==Diag::kMalformed);
    noRequest();
    struct Sample { unsigned ch; uint16_t did; uint8_t size; };
    const Sample valid[]={
        {RADIATOR,0x5890,1},{RADIATOR_FAN_REQUEST,0x5593,2},{TURBO_PUMP_ACTUAL,0x40e6,13},
        {TURBO_PUMP_TARGET,0x5910,1},{MANIFOLD,0x4a2d,2},{PRE_THROTTLE,0x59d4,2},
        {RAIL_ACTUAL,0x5658,2},{RAIL_TARGET,0x56c1,2},{FUEL_TEMP,0x4ad5,1}
    };
    for(auto sample:valid) {
        const scalar &r=*auxiliaryInstrument(sample.ch);
        auto value=exchangeRequest(0x12,sample.did,[&]{ return reader.read(r); },[&](uint32_t id) {
            result(id,NBT_MOST_SENT);
            const uint8_t hi=sample.did>>8,lo=sample.did;
            if(sample.size==1)
                report({0xf0,0x63,0x71,1,15,11,0x12,0,4,0x62,hi,lo,100});
            else if(sample.size==2)
                report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,hi,lo,39,16});
            else report({0xf0,0x63,0x71,1,15,11,0x12,0,16,0x62,hi,lo,0,0,30,0,0,60,0,0,0,0,0,0,0});
        });
        assert(value.valid && value.payloadBytes==sample.size);
        assert(value.secondaryValid==(sample.ch==TURBO_PUMP_ACTUAL));
        if(value.secondaryValid) assert(value.value==60 && value.secondary==6);
    }
    auto shortPump=exchangeRequest(0x12,0x40e6,
        [&]{ return reader.read(*auxiliaryInstrument(TURBO_PUMP_ACTUAL)); },[](uint32_t id) {
            result(id,NBT_MOST_SENT);
            report({0xf0,0x63,0x71,1,15,11,0x12,0,6,0x62,0x40,0xe6,0,0,30});
        });
    assert(shortPump.issue==Issue::BadLength && !shortPump.valid && !shortPump.secondaryValid);
}

static void batchChecks() {
    using Batch=MostReader::Batch;
    for(int scenario=0;scenario<9;++scenario) {
        MostReader reader;
        assert(reader.init());
        Batch batch;
        scalar fake=*instrument(BOOST);
        assert(reader.readBatch(fake,batch).status==Diag::kMalformed);
        noRequest();
        auto single=[&](unsigned ch) {
            auto &r=*instrument(ch);
            const bool late=scenario==2 && batch.fallback;
            auto value=exchangeRequest(0x12,r.id,[&]{ return reader.readBatch(r,batch); },[&](uint32_t id) {
                result(id,NBT_MOST_SENT);
                if(late) // Late group cannot destroy the next single.
                    report({0xf0,0x63,0x71,1,15,11,0x12,0,13,0x62,0x42,5,100,0,
                            0x48,7,24,26,0x44,0x36,12,78});
                report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,uint8_t(r.id>>8),uint8_t(r.id),0x20,0x00});
            });
            assert(!batch.grouped && value.valid && !batch.rpm.valid && !batch.pressure.valid);
        };
        single(BOOST);
        single(RPM);
        single(BOOST); // Oil pressure not yet validated.
        single(PRESSURE);
        assert(!batch.fallback);
        auto grouped=[&] {
            return exchangeRequest(0x12,0x4205,[&]{ return reader.readBatch(*instrument(BOOST),batch); },
                [&](uint32_t id) {
                    if(scenario==1) {
                        // No publication before Manager acknowledges the request.
                        report({0xf0,0x63,0x71,1,15,11,0x12,0,13,0x62,0x42,5,100,0,
                                0x48,7,24,26,0x44,0x36,12,78});
                        result(id,NBT_MOST_NOT_ALLOWED);
                        return;
                    }
                    if(scenario==2) {
                        result(id,NBT_MOST_SENT);
                        return; // No response. Next request must be a single.
                    }
                    if(scenario==3) report({0xf0,0x63,0x71,1,15,11,0x12,0,3,0x7f,0x22,0x31});
                    else if(scenario==4) report({0xf0,0x63,0x71,1,15,11,0x12,0,9,0x62,0x42,5,100,0,0x48,7,24,26});
                    else if(scenario==5) report({0xf0,0x63,0x71,1,15,11,0x12,0,13,0x62,0x42,5,100,0,
                                                  0x44,0x36,12,78,0x48,7,24,26});
                    else if(scenario==6) report({0xf0,0x63,0x71,1,15,11,0x12,0,13,0x62,0x42,5,100,0,
                                                  0x48,7,24,26,0x44,0x36,255,255});
                    else if(scenario==8) report({0xf0,0x63,0x71,1,15,11,0x12,0,14,0x62,0x42,5,100,0,
                                                  0x48,7,24,26,0x44,0x36,12,78,0});
                    else {
                        if(scenario==7) usleep(200000);
                        report({0xf0,0x63,0x71,1,15,11,0x12,0,3,0x7f,0x22,0x78});
                        report({0xf0,0x63,0x71,1,15,11,0x12,0,13,0x62,0x42,5,100,0,
                                0x48,7,24,26,0x44,0x36,12,78});
                    }
                    result(id,NBT_MOST_SENT); // A reply can precede the result.
                },true);
        };
        auto boost=grouped();
        assert(batch.grouped);
        if(scenario==0 || scenario==7) {
            assert(boost.valid && boost.value>14.3 && boost.value<14.4);
            assert(batch.rpm.valid && batch.rpm.value==3085);
            assert(batch.pressure.valid && batch.pressure.value>45 && batch.pressure.value<46);
            assert(!batch.fallback);
            if(!scenario) {
                reader.resume();
                single(BOOST); // Timing evidence from before suspension is gone.
                single(RPM);
                single(PRESSURE);
                assert(grouped().valid && !batch.fallback);
                continue;
            }
            assert(grouped().valid && !batch.fallback);
            assert(grouped().valid && batch.fallback);
        } else {
            assert(!boost.valid && !batch.rpm.valid && !batch.pressure.valid && batch.fallback);
            if(scenario==1) assert(boost.status==Diag::kRefused);
            if(scenario==2) assert(boost.status==Diag::kTimeout);
            if(scenario==3) assert(boost.negativeCode==0x31);
            if(scenario==4 || scenario==8) assert(boost.issue==Issue::BadLength);
            if(scenario==5) assert(boost.issue==Issue::NoMatch);
            if(scenario==6) assert(boost.issue==Issue::OutOfRange);
        }
        if(scenario==3) {
            // Even fresh priming after resume cannot undo a protocol rejection.
            reader.resume();
            single(BOOST);
            single(RPM);
            single(PRESSURE);
        }
        single(BOOST);
        assert(batch.fallback);
    }
}

// Assert an exact public schema, including zero rows. No address, payload,
// channel name or sample value may be appended to the TSV report.
using Metrics=std::map<std::string,unsigned>;
static Metrics health(const MostReader &reader) {
    FILE *f=tmpfile();
    assert(f);
    reader.writeHealth(f);
    rewind(f);
    Metrics values;
    char line[128],key[64],digits[16];
    while(fgets(line,sizeof line,f)) {
        int consumed=0;
        assert(sscanf(line,"metric\tmost.%63[a-z_]\t%15[0-9]%n",key,digits,&consumed)==2);
        assert(!strcmp(line+consumed,"\n"));
        unsigned value=unsigned(strtoul(digits,nullptr,10));
        assert(values.emplace(key,value).second);
        const auto expected=std::string("metric\tmost.")+key+"\t"+std::to_string(value)+"\n";
        assert(line==expected);
    }
    assert(!ferror(f));
    fclose(f);
    return values;
}

static void healthChecks() {
    MostReader reader;
    Metrics expected;
    for(auto key:{"link_changes","link_up","link_detached","link_registering","link_refused",
                  "vehicle_ring","vehicle_gateway","vehicle_other_instance","vehicle_unusable","vehicle_missing",
                  "link_comm_lost","host_dropped","registry_updates","tyre_route_changes",
                  "tyre_other_source","tyre_reports","tyre_errors","engine_reply_timeout",
                  "engine_ack_timeout","engine_no_match","engine_rejected","engine_invalid","engine_valid"})
        expected[key]=0;
    for(auto prefix:{"engine_","tyre_"})
        for(auto key:{"requests","failures","sent","not_allowed","bad_request","not_up","no_destination",
                      "send_failed","busy","local_error"})
            expected[std::string(prefix)+key]=0;
    assert(health(reader)==expected && reader.init());

    uint8_t wire[128];
    for(unsigned link:{NBT_MOST_LINK_DETACHED,NBT_MOST_LINK_REGISTERING,NBT_MOST_LINK_REFUSED,
                       NBT_MOST_LINK_REGISTERING,NBT_MOST_LINK_UP,NBT_MOST_LINK_UP}) {
        const nbt_most_wire_state state={uint8_t(link),0x402,8};
        sendRecord(wire,nbt_most_wire_encode_state(&state,wire,sizeof wire));
    }
    const nbt_most_wire_entry route={0x401,0x0500};
    sendRecord(wire,nbt_most_wire_encode_registry(&route,1,wire,sizeof wire));
    exchange(reader,RPM,[&](uint32_t id) {
        for(auto code:{NBT_MOST_SENT,NBT_MOST_NOT_UP,NBT_MOST_NO_DESTINATION,NBT_MOST_BUSY}) {
            nbt_most_wire_message get;
            ssize_t n=recv(peer,wire,sizeof wire,0);
            assert(n>0 && !nbt_most_wire_decode_message(wire,n,&get));
            assert(get.fblock==5 && (get.request&0x80000000u));
            result(get.request,code);
        }
        result(id+1,NBT_MOST_SEND_FAILED); // Ignore another request's result.
        result(id,NBT_MOST_SENT);
        report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0x18,0x1a});
    });
    expected["link_changes"]=4;
    expected["link_detached"]=expected["link_up"]=expected["link_refused"]=1;
    expected["link_registering"]=2;
    expected["host_dropped"]=8;
    expected["vehicle_ring"]=expected["registry_updates"]=expected["tyre_route_changes"]=1;
    expected["tyre_requests"]=4;
    expected["tyre_failures"]=3;
    expected["tyre_not_up"]=expected["tyre_sent"]=expected["tyre_no_destination"]=expected["tyre_busy"]=1;
    expected["engine_requests"]=expected["engine_sent"]=expected["engine_valid"]=1;
    assert(health(reader)==expected);
    // Remove the vehicle before the next requests. A timeout without a
    // Manager send acknowledgement is distinct from an unanswered send.
    sendRecord(wire,nbt_most_wire_encode_registry(nullptr,0,wire,sizeof wire));
    for(auto code:{NBT_MOST_NOT_ALLOWED,NBT_MOST_BAD_REQUEST,NBT_MOST_NOT_UP,
                   NBT_MOST_NO_DESTINATION,NBT_MOST_SEND_FAILED,NBT_MOST_BUSY})
        exchange(reader,BOOST,[&](uint32_t id){ result(id,code); });
    auto timeout=exchangeRequest(0x12,0x5890,[&]{return reader.read(*auxiliaryInstrument(RADIATOR));},
                                 [](uint32_t){});
    assert(timeout.status==Diag::kTimeout);
    expected["vehicle_missing"]=1;
    expected["registry_updates"]=expected["tyre_route_changes"]=2;
    expected["engine_requests"]=8;
    expected["engine_failures"]=7;
    expected["engine_not_allowed"]=expected["engine_bad_request"]=expected["engine_not_up"]=1;
    expected["engine_no_destination"]=expected["engine_send_failed"]=expected["engine_busy"]=1;
    expected["engine_ack_timeout"]=1;
    assert(health(reader)==expected);
}

static void linkDown() {
    const nbt_most_wire_state state={NBT_MOST_LINK_COMM_LOST,0,0};
    uint8_t wire[32];
    sendRecord(wire,nbt_most_wire_encode_state(&state,wire,sizeof wire));
}

static void vehicleDiscovery() {
    MostReader reader;
    assert(reader.init());
    auto check=[&](std::initializer_list<nbt_most_wire_entry> entries,const char *label) {
        uint8_t wire[64];
        sendRecord(wire,nbt_most_wire_encode_registry(entries.begin(),entries.size(),wire,sizeof wire));
        exchange(reader,RPM,[](uint32_t id) {
            noRequest();
            result(id,NBT_MOST_SENT);
            report({0xf0,0x63,0x71,1,15,11,0x12,0,5,0x62,0x48,7,0x18,0x1a});
        });
        assert(!strcmp(reader.tyres.route,label));
    };
    check({{0x401,0x0600}},"Vehicle absent");
    check({{0x401,0x0501}},"Other instance");
    check({{0,0x0500},{0xffff,0x0500}},"No usable address");
    auto m=health(reader);
    assert(m["vehicle_missing"]==1 && m["vehicle_other_instance"]==1 && m["vehicle_unusable"]==1);
    assert(!m["tyre_requests"]);
}

static void suspendedTyres() {
    // Queue a registry and more than two full drain budgets of stale reports.
    // Keep the socket local and large enough to stage the whole burst.
    int bytes=192*1024;
    assert(setsockopt(6,SOL_SOCKET,SO_RCVBUF,&bytes,sizeof bytes)==0);
    MostReader reader;
    assert(reader.init());
    const nbt_most_wire_entry route={0x401,0x0500};
    uint8_t wire[64];
    sendRecord(wire,nbt_most_wire_encode_registry(&route,1,wire,sizeof wire));
    auto wheels=[] {
        report({0,0,0,1,0,0,0,3,0,0,0,0},0xc,5,0,Tyres::Units);
        report({0,0,0xa0,0,0},0xc,5,0,Tyres::Status);
        report({1,64,1,74,1,84,1,94},0xc,5,0,Tyres::Pressure);
        report({0,70,0,71,0,72,0,73},0xc,5,0,Tyres::Temperature);
    };
    for(int i=0;i<66;++i) wheels();
    reader.resume();
    assert(!reader.tyres.count(Tyres::Status));
    reader.serviceTyres(); // Another complete batch. No requests yet.
    noRequest();
    assert(!reader.tyres.count(Tyres::Pressure));
    reader.serviceTyres(); // Drain through EAGAIN before resuming polls.
    assert(!reader.tyres.count(Tyres::Temperature));
    for(int i=0;i<4;++i) {
        nbt_most_wire_message get={};
        ssize_t n=recv(peer,wire,sizeof wire,MSG_DONTWAIT);
        assert(n==24 && !nbt_most_wire_decode_message(wire,n,&get));
        assert(get.dst==0x401 && get.fblock==5 && get.op==1);
    }
    wheels();
    reader.serviceTyres();
    snapshot s={};
    s.time=nbt::app::monotonic_ms();
    reader.tyres.apply(s);
    assert(s.valid==WHEEL_BITS && reader.tyres.count(Tyres::Pressure)==1);
    noRequest();
}

static void activeTyres() {
    MostReader reader;
    assert(reader.init());
    auto announce=[] {
        const nbt_most_wire_entry entries[]={{0x5000,0x0500},{0x401,0x0500}};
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
    auto counts=health(reader);
    assert(counts.at("link_comm_lost")==2 && counts.at("link_changes")==2);
    assert(counts.at("tyre_reports")==6 && counts.at("tyre_errors")==1);
    assert(counts.at("engine_requests")==2 && counts.at("engine_failures")==1);
    assert(!counts.at("engine_reply_timeout")); // Chassis timeout excluded.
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
    const AfrDetail expected[]={AfrDetail::Zero,AfrDetail::BelowRange,
                                AfrDetail::AboveRange,AfrDetail::AllOnes};
    unsigned i=0;
    for(unsigned raw:{0u,2047u,8192u,65535u}) {
        auto bad=lambda(raw);
        assert(bad.afrDetail==expected[i++]);
        checkAfrIssue(bad,Issue::OutOfRange,good);
    }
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

static void timingRecovery() {
    GroupTiming timing;
    auto prime=[&](unsigned cost) {
        timing.single(BOOST,cost,true);
        timing.single(RPM,cost,true);
        timing.single(PRESSURE,cost,true);
    };
    prime(50);
    assert(timing.ready(0));
    timing.group(100,170,true);
    timing.group(300,170,true);
    assert(!timing.fallback());
    timing.group(500,170,true);
    assert(timing.fallback() && !timing.ready(15500));
    prime(170);
    // Even when the last exact singles were slow, newer controls win.
    for(unsigned cost:{50,50,170,50,170}) timing.single(OIL,cost,true);
    assert(!timing.ready(15499) && timing.ready(15500));
    timing.group(15700,220,true);
    prime(50);
    assert(!timing.ready(45699) && timing.ready(45700));
    timing.group(45750,50,true);
    assert(!timing.fallback() && timing.ready(45800));
    timing.resume();
    assert(!timing.ready(45850));
    prime(50);
    assert(timing.ready(45900));
    timing.group(45950,50,false);
    timing.resume();
    prime(50);
    assert(timing.fallback() && !timing.ready(1000000));
}

int main() {
    timingRecovery();
    alarm(15);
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
    auxiliaryChecks();
    batchChecks();
    vehicleDiscovery();
    suspendedTyres();
    activeTyres();
    healthChecks();
    Schedule retry;
    retry.complete(AFR,1000,3000,{Diag::kTimeout});
    assert(retry.next(3050) && retry.due[AFR]==8000);
    Telemetry data;
    data.update(RPM,3000,3010,{Diag::kOk,1000,true});
    data.update(BOOST,3060,3061,{Diag::kBusy});
    assert(data.view(3061).fresh==1 && !data.view(4001).fresh);
    brakeChecks();
    auto before=health(reader);
    afrRecovery(reader);
    auto after=health(reader);
    assert(after.at("engine_no_match")==before.at("engine_no_match")+1);
    assert(after.at("engine_reply_timeout")==before.at("engine_reply_timeout")+1);
    assert(after.at("engine_rejected")==before.at("engine_rejected")+1);
    assert(after.at("engine_invalid")==before.at("engine_invalid")+5);
    auto start=std::chrono::steady_clock::now();
    auto stopped=exchange(reader,RPM,[&](uint32_t id) {
        result(id,NBT_MOST_SENT);
        reader.cancel();
    });
    assert(!stopped.valid && stopped.status==Diag::kCancelled);
    assert(std::chrono::steady_clock::now()-start<std::chrono::seconds(1));
    puts("Passed synthetic MOST single/group, auxiliary, response filtering, timeout and cancellation tests");
}
