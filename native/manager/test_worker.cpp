// Host only. Exercise Live's real worker, gateway lease and page changes
// through a synthetic local Manager socket. No car data, keys or hardware.
#include "live.h"
#include "nbt/diag_wire.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

using namespace suprapro;

static uint32_t pixels[Width*Height];

struct Manager {
    int peer;
    uint32_t request=0;
    uint16_t did=0;
    bool grouped=false;

    Manager() {
        int pair[2];
        assert(socketpair(AF_UNIX,SOCK_DGRAM,0,pair)==0);
        peer=pair[1]==6?dup(pair[1]):pair[1];
        assert(peer>=0 && dup2(pair[0],6)==6);
        if(pair[0]!=6) close(pair[0]);
        assert(setenv("NBT_MOST_FD","6",1)==0);
    }
    ~Manager() { close(peer); close(6); }

    // Each request must be either a single engine read or the exact triplet.
    void next(int wait=1500) {
        pollfd pending={peer,POLLIN,0};
        assert(poll(&pending,1,wait)==1);
        uint8_t wire[128];
        ssize_t n=recv(peer,wire,sizeof wire,0);
        nbt_most_wire_message msg={};
        assert(n>0 && nbt_most_wire_type(wire,n)==NBT_MOST_WIRE_SEND);
        assert(!nbt_most_wire_decode_message(wire,n,&msg));
        assert(msg.fblock==6 && msg.inst==0xf0 && msg.fkt==0x50 && msg.op==0);
        assert(msg.request==request+1);
        request=msg.request;
        const uint8_t header[]={0x63,0xf0,0x31,1,0x0f,0x0b,0x12,0};
        assert(msg.length==12 || msg.length==16);
        assert(!memcmp(msg.data,header,sizeof header));
        assert(msg.data[8]==msg.length-9 && msg.data[9]==0x22);
        did=uint16_t(msg.data[10]<<8|msg.data[11]);
        grouped=msg.length==16;
        if(grouped) {
            const uint8_t triplet[]={0x42,5,0x48,7,0x44,0x36};
            assert(!memcmp(msg.data+10,triplet,sizeof triplet));
        }
    }

    void reply(bool reject=false) {
        uint8_t wire[128];
        const nbt_most_wire_result sent={request,NBT_MOST_SENT};
        long n=nbt_most_wire_encode_result(&sent,wire,sizeof wire);
        assert(n>0 && send(peer,wire,n,0)==n);

        uint8_t body[32]={0xf0,0x63,0x71,1,15,11,0x12,0,0,0x62};
        unsigned end=10;
        auto append=[&](unsigned id) {
            const scalar *s=nullptr;
            for(const scalar &r:channels) if(r.target==0x12 && r.id==id) { s=&r; break; }
            assert(s && end+2+s->bytes<=sizeof body);
            body[end++]=id>>8;
            body[end++]=id;
            unsigned value=id==0x4300?3650:id==0x59d4?12800:id==0x5889?4096:
                           id==0x4402?170:id==0x5545?1200:s->bytes==1?100:4000;
            if(s->bytes==2) body[end++]=value>>8;
            if(s->bytes==13) end+=13;
            else body[end++]=value;
        };
        if(reject) {
            assert(grouped);
            body[9]=0x7f;
            body[end++]=0x22;
            body[end++]=0x31;
        } else {
            append(did);
            if(grouped) { append(0x4807); append(0x4436); }
        }
        body[8]=end-9;
        nbt_most_wire_message msg={};
        msg.src=0x401; msg.dst=0x402; msg.fblock=6; msg.inst=0xf0; msg.fkt=0x50;
        msg.op=0xc; msg.data=body; msg.length=end;
        n=nbt_most_wire_encode_message(NBT_MOST_WIRE_MESSAGE,&msg,wire,sizeof wire);
        assert(n>0 && send(peer,wire,n,0)==n);
    }
};

// Independent allowlists catch detail traffic leaking to another page.
static unsigned detail(unsigned did) {
    const unsigned ids[]={0x5890,0x5593,0x40e6,0x5910,0x4a2d,0x5658,0x56c1,0x59d4,0x4ad5};
    for(unsigned i=0;i<9;++i) if(did==ids[i]) return 1u<<i;
    for(unsigned ch:instruments) if(instrument(ch)->id==did) return 0;
    assert(false);
    return 0;
}

static void automatic() {
    Manager host;
    Live app;
    app.start();
    unsigned groups=0,primed=0;
    while(groups<2) {
        host.next();
        assert(!detail(host.did));
        if(host.grouped) {
            assert(primed==7);
            ++groups;
        } else {
            if(host.did==0x4205) primed|=1;
            if(host.did==0x4807) primed|=2;
            if(host.did==0x4436) primed|=4;
        }
        host.reply(groups==2);
    }

    // The rejected test must leave the worker alive and restore singles.
    unsigned singles=0;
    while(singles!=7) {
        host.next();
        assert(!host.grouped && !detail(host.did));
        if(host.did==0x4205) singles|=1;
        if(host.did==0x4807) singles|=2;
        if(host.did==0x4436) singles|=4;
        if(singles==7) { app.press(); app.turn(3); app.press(); app.turn(2); }
        host.reply();
    }

    // Change page with the final request still in flight. Subsequent reads
    // must use the new page, interleaving detail with regular instruments.
    for(unsigned allowed:{0x00fu,0x1f0u}) {
        unsigned seen=0;
        bool previous=false;
        while(seen!=allowed) {
            host.next();
            unsigned extra=detail(host.did);
            assert(!host.grouped && !(extra&~allowed) && !(extra && previous));
            previous=extra!=0;
            seen|=extra;
            if(seen==allowed) {
                assert(app.draw(pixels));
                if(allowed==0xf) app.turn(FuelPage-CoolingPage);
                else app.turn(-3); // Sources
            }
            host.reply();
        }
    }
    for(int i=0;i<12;++i) {
        host.next();
        assert(!host.grouped && !detail(host.did));
        host.reply();
    }
}

static void manual() {
    assert(!setenv("NBT_SETTING_REQUESTS","single",1));
    Manager host;
    Live app;
    app.start();
    unsigned boost=0;
    while(boost<3) {
        host.next();
        assert(!host.grouped && !detail(host.did));
        if(host.did==0x4205) ++boost;
        host.reply();
    }
}

// Deterministic 120-second comparison after a 10-second warmup. The older
// path uses the same scheduler with the build 19 pause and priority rules.
static void cadence(unsigned delay,bool adaptive,unsigned *counts) {
    Schedule schedule;
    ManagerPath path;
    unsigned last[CHANNELS]={},worst[CHANNELS]={},starts=0;
    for(unsigned now=0;now<130000;) {
        const scalar *r=schedule.next(now,path.fast());
        if(!r) {
            now+=path.fast()?schedule.idlePause(now):RequestGap;
            continue;
        }
        const unsigned ch=r->channel,done=now+delay;
        if(now>=10000) {
            const unsigned gap=now-last[ch];
            assert(gap>=r->interval && gap<lifetime(ch));
            if(gap>worst[ch]) worst[ch]=gap;
            ++counts[ch];
            ++starts;
        }
        last[ch]=now;
        Reading v={Diag::kOk,0,ch!=AFR,ch==AFR?Issue::OutOfRange:Issue::None};
        schedule.complete(ch,now,done,v);
        unsigned pause=adaptive?path.record(v,Diag::kViaGateway,ch,now,done):replyPause(now,done);
        assert(pause>=8 && delay+pause>=25);
        now=done+pause;
    }
    for(unsigned ch:instruments) assert(counts[ch]>0);
    if(adaptive && delay==17) assert(path.minimumGap==25 && path.shortGaps>0);
    if(delay>30) assert(!path.fast() && !path.shortGaps);
    printf("Synthetic %u ms %s: %.2f starts/s, Hz boost %.2f RPM %.2f pedal %.2f pressure %.2f, max boost gap %u ms\n",
           delay,adaptive?"adaptive":"baseline",starts/120.,counts[BOOST]/120.,counts[RPM]/120.,
           counts[PEDAL]/120.,counts[PRESSURE]/120.,worst[BOOST]);
}

// Replay the same synthetic gateway with and without idle reads. Compare
// every foreground start, not just the average frequency or the worst gap.
struct Timeline {
    std::vector<std::pair<unsigned,unsigned>> foreground;
    unsigned firstMinute=0,repeated=0,background=0,boosts=0,maxGap=0;
};

static Timeline replay(unsigned page,unsigned delay,bool enabled,Diag::Status fault=Diag::kOk) {
    const bool cooling=page==CoolingPage,fuel=page==FuelPage;
    const unsigned visible=cooling?0x00f:fuel?0x1f0:0;
    Schedule schedule;
    ManagerPath path;
    Auxiliary aux;
    Timeline trace;
    bool allowDetail=false;
    unsigned lastBoost=0,lastBackground=0,last[CHANNELS]={};
    for(unsigned now=0;now<120000;) {
        const scalar *extra=allowDetail?aux.next(now,cooling,fuel):nullptr;
        const scalar *r=extra?extra:schedule.next(now,path.fast(),visibleInstruments(LivePage(page),false));
        const bool background=!r && path.fast() && enabled;
        const unsigned idle=path.fast()?schedule.idlePause(now):RequestGap;
        if(background) r=aux.background(now,schedule,cooling,fuel);
        if(!r) { now+=idle; continue; }

        const unsigned ch=r->channel;
        const unsigned bit=detail(r->id);
        if(background) {
            assert(bit && !(visible&bit) && idle>=BackgroundWindow);
            assert(!trace.background || now-lastBackground>=(fault==Diag::kOk?1000u:15000u));
            if(last[ch]) {
                assert(now-last[ch]>=45000);
                trace.repeated|=bit;
            }
            if(now<60000) trace.firstMinute|=bit;
            lastBackground=last[ch]=now;
            ++trace.background;
        } else {
            assert(!bit || (visible&bit));
            trace.foreground.emplace_back(now,ch);
            if(ch==BOOST) {
                if(now-lastBoost>trace.maxGap) trace.maxGap=now-lastBoost;
                lastBoost=now;
                ++trace.boosts;
            }
        }
        const bool failed=background && fault!=Diag::kOk;
        Reading v={Diag::kOk,0,ch!=AFR,ch==AFR?Issue::OutOfRange:Issue::None};
        if(failed) v={fault};
        const unsigned done=now+(failed?BackgroundTimeout:delay);
        if(!background) allowDetail=!extra && v.valid;
        if(extra || background) aux.complete(ch,now,done,v,background);
        else schedule.complete(ch,now,done,v);
        unsigned pause=path.record(v,Diag::kViaGateway,ch,now,done);
        if(background) pause=backgroundPause(pause,done,now+idle);
        assert(pause>=8 && done+pause>=now+25);
        now=done+pause;
    }
    return trace;
}

static void idlePacing() {
    for(unsigned page:{OverviewPage,CoolingPage,FuelPage}) {
        const unsigned offscreen=page==OverviewPage?0x1ff:page==CoolingPage?0x1f0:0x00f;
        for(unsigned delay:{17,19,20,21,30,50}) {
            const auto before=replay(page,delay,false);
            const auto after=replay(page,delay,true);
            printf("Page %u, %u ms: %u background, first 0x%x repeated 0x%x, %.2f Hz boost, max gap %u ms\n",
                   page,delay,after.background,after.firstMinute,after.repeated,after.boosts/120.,after.maxGap);
            assert(before.foreground==after.foreground);
            if(delay<=21) assert(after.firstMinute==offscreen);
            if(delay==17) assert(after.repeated==offscreen);
            if(delay>=30) assert(!after.background);
        }
    }
    for(auto fault:{Diag::kBusy,Diag::kTimeout}) {
        const auto trace=replay(OverviewPage,17,true,fault);
        assert(trace.background && trace.background<=8);
    }
}

static void gatewayPacing() {
    for(unsigned delay:{17,30,50}) {
        unsigned before[CHANNELS]={},after[CHANNELS]={};
        cadence(delay,false,before);
        cadence(delay,true,after);
        if(delay==17) {
            for(unsigned ch:{BOOST,RPM}) assert(after[ch]>2*before[ch]);
            for(unsigned ch:{PEDAL,PRESSURE}) assert(after[ch]>before[ch]);
        }
        if(delay==50) for(unsigned ch:instruments) assert(before[ch]==after[ch]);
    }
    const Reading valid={Diag::kOk,1,true};
    ManagerPath p;
    unsigned now=0;
    auto sample=[&](Reading r,Diag::Via via,unsigned delay) {
        unsigned pause=p.record(r,via,BOOST,now,now+delay);
        now+=delay+pause;
        return pause;
    };
    auto accelerate=[&] {
        for(unsigned i=0;i<3;++i) assert(sample(valid,Diag::kViaGateway,17)==33);
        assert(sample(valid,Diag::kViaGateway,17)==8 && p.fast());
    };
    accelerate();
    assert(sample(valid,Diag::kViaMost,17)==33 && !p.fast());
    accelerate();
    assert(sample(valid,Diag::kViaGateway,31)==20 && !p.fast());
    accelerate();
    assert(sample({Diag::kTimeout},Diag::kViaGateway,2000)==RequestGap && !p.fast());
    accelerate();
    assert(sample({Diag::kBusy},Diag::kViaNone,0)==RequestGap && !p.fast());
    accelerate();
    assert(sample({Diag::kOk,0,false,Issue::Rejected},Diag::kViaGateway,17)==33 && !p.fast());
}

static void routing() {
    ManagerPath path;
    assert(path.active());
    path.mode=EngineConnection::Most;
    assert(!path.active());
    path.mode=EngineConnection::Fallback;
    for(int i=0;i<10;++i) assert(!path.coreResult(Diag::kTimeout));
    path.available=true;
    for(int i=0;i<4;++i) assert(!path.coreResult(Diag::kTimeout));
    assert(!path.coreResult(Diag::kOk)); // includes inner negative replies
    for(int i=0;i<4;++i) {
        assert(!path.coreResult(Diag::kBusy));
        assert(!path.coreResult(Diag::kNoRoute));
    }
    assert(path.coreResult(Diag::kTimeout) && path.active());
    assert(!path.coreResult(Diag::kOk) && path.active());
    assert(!setenv("NBT_SETTING_TRANSPORT","unexpected",1));
    assert(LiveOptions::load().transport==EngineConnection::Manager);
}

enum class Scenario { Idle, ManagerOnly, Unroutable, NoChannel, Disconnected };

static void managed(Scenario scenario) {
    const bool idle=scenario==Scenario::Idle;
    bool fallback=!idle && scenario!=Scenario::ManagerOnly;
    assert(!setenv("NBT_SETTING_TRANSPORT",fallback?"fallback":"manager",1));
    assert(!setenv("NBT_DIAG_FD","10",1));
    Manager host;
    int pair[2];
    assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,pair));
    int peer=pair[1]==10?dup(pair[1]):pair[1];
    assert(peer>=0 && dup2(pair[0],10)==10);
    if(pair[0]!=10) close(pair[0]);
    uint8_t wire[128];
    {
        if(scenario==Scenario::NoChannel) unsetenv("NBT_MOST_FD");
        if(scenario==Scenario::ManagerOnly)
            assert(!setenv("NBT_CDS_DIR",getenv("NBT_DATA_DIR"),1));
        Live app;
        app.start();
        if(scenario==Scenario::Disconnected) {
            host.next();
            assert(send(host.peer,wire,0,0)==0);
        }
        if(scenario==Scenario::Unroutable) {
            for(int i=0;i<5;++i) {
                host.next(3500); // no-route backoff on each core sample
                assert(!host.grouped && !detail(host.did));
                pollfd p={peer,POLLIN,0};
                assert(!poll(&p,1,0));
                nbt_most_wire_result result={host.request,NBT_MOST_NO_DESTINATION};
                long n=nbt_most_wire_encode_result(&result,wire,sizeof wire);
                assert(n>0 && send(host.peer,wire,n,0)==n);
            }
        }

        // Manager owns the lease throughout the SDK leg. Capturing it here
        // catches nested reserve_gateway() calls by the real worker.
        int lock=-1;
        unsigned count=0;
        auto next=[&]() {
            pollfd pending={peer,POLLIN,0};
            assert(poll(&pending,1,3500)==1);
            if(lock<0) { lock=reserve_gateway(); assert(lock>=0); }
            if(!count && scenario==Scenario::ManagerOnly) {
                // All notifications arrive after the first SDK engine request
                // began. Leave that request blocked across both frame draws.
                const nbt_most_wire_entry gateway={0x5000,0x0500};
                long len=nbt_most_wire_encode_registry(&gateway,1,wire,sizeof wire);
                assert(len>0 && send(host.peer,wire,len,0)==len);
                auto publish=[](const char *name,const char *event) {
                    char path[1024];
                    snprintf(path,sizeof path,"%s/nbt-bridge1-cds-%s",getenv("NBT_CDS_DIR"),name);
                    if(!event) { assert(!unlink(path)); return; }
                    FILE *f=fopen(path,"w");
                    assert(f && fprintf(f,"%s\n",event)>0 && !fclose(f));
                };
                publish("vehicle.units",R"(1 {"units":{"airPressure":3,"temperature":1}})");
                // Sequence 1 can be the cached registration value.
                publish(feedNames[0],R"(2 {"acceleratorPedal":{"position":55}})");
                assert(app.draw(pixels));
                // A separate Vehicle service remains available. Reject both
                // gateway Gets as an older Manager would, without touching DME.
                for(auto f:{Tyres::Pressure,Tyres::Temperature}) {
                    ssize_t n=recv(host.peer,wire,sizeof wire,MSG_DONTWAIT);
                    nbt_most_wire_message get={};
                    assert(n==24 && !nbt_most_wire_decode_message(wire,n,&get));
                    assert(get.dst==0x5000 && get.fblock==5 && !get.inst && get.fkt==f);
                    assert(get.op==1 && !get.length);
                    const nbt_most_wire_result denied={get.request,NBT_MOST_NO_DESTINATION};
                    n=nbt_most_wire_encode_result(&denied,wire,sizeof wire);
                    assert(n>0 && send(host.peer,wire,n,0)==n);
                }
                auto notify=[&](uint16_t id,const uint8_t *bytes,size_t size) {
                    nbt_most_wire_message msg={};
                    msg.src=0x5000; msg.fblock=5; msg.fkt=id; msg.op=0xc;
                    msg.data=bytes; msg.length=size;
                    long n=nbt_most_wire_encode_message(NBT_MOST_WIRE_MESSAGE,&msg,wire,sizeof wire);
                    assert(n>0 && send(host.peer,wire,n,0)==n);
                };
                const uint8_t status[]={0,0,0x20,0,0},pressure[]={1,86,1,84,1,94,1,92},temp[]={0,72,0,74,0,81,0,84};
                notify(Tyres::Status,status,sizeof status);
                notify(Tyres::Pressure,pressure,sizeof pressure);
                notify(Tyres::Temperature,temp,sizeof temp);
                publish(feedNames[0],R"(3 {"acceleratorPedal":{"position":75}})");
                assert(app.draw(pixels));
                publish(feedNames[0],nullptr);
                publish("vehicle.units",nullptr);
                unsetenv("NBT_CDS_DIR");
            }
            pollfd direct={host.peer,POLLIN,0};
            assert(!poll(&direct,1,0));
            ssize_t n=recv(peer,wire,sizeof wire,0);
            nbt_diag_request req;
            assert(n==9 && !nbt_diag_request_decode(wire,n,&req));
            assert(req.id==++count && req.ecu==0x12 && req.size==3 && req.uds[0]==0x22);
            return req;
        };
        unsigned seen=0;
        do {
            auto req=next();
            if(scenario==Scenario::NoChannel || scenario==Scenario::Disconnected) break;
            unsigned id=unsigned(req.uds[1])<<8|req.uds[2];
            const unsigned extra=detail(id);
            assert(req.timeout_ms==(extra?(idle?BackgroundTimeout:500):2000));
            assert(!extra || (idle?count>InstrumentCount:count>3 && (extra&0xf)));
            seen|=extra;
            if(!idle && count==3) { app.press(); app.turn(3); app.press(); app.turn(2); }
            const scalar *s=nullptr;
            for(const auto &r:channels) if(r.target==0x12 && r.id==id) { s=&r; break; }
            assert(s && s->bytes<=13);
            uint8_t reply[16]={0x62,req.uds[1],req.uds[2],0x0f,0xa0};
            if(s->bytes==1) reply[3]=100;
            // OS jitter can keep every natural idle gap shorter than 38 ms.
            // After the first full second, exercise a normal per-sensor
            // rejection backoff so the idle-only probe has room to run.
            if(idle && count>40 && (s->channel==PEDAL || s->channel==RPM))
                reply[0]=0x7f,reply[1]=0x22,reply[2]=0x31;
            if(idle && s->channel==AFR) reply[3]=reply[4]=0;
            int n=nbt_diag_reply_encode(0x12,req.id,NBT_DIAG_OK,
                (idle || count%2)?NBT_DIAG_VIA_HSFZ:NBT_DIAG_VIA_MOST,reply,reply[0]==0x7f?3:3+s->bytes,wire,sizeof wire);
            assert(n>0 && send(peer,wire,n,0)==n);
        } while(idle?!seen:seen!=0x0f);
        if(seen) next(); // destructor cancels this request without waiting for a reply
        close(lock);
    }
    close(10);
    close(peer);
    unsetenv("NBT_SETTING_TRANSPORT");
    unsetenv("NBT_DIAG_FD");
}

static void gatewayTrial() {
    GatewayTrial trial;
    for(unsigned ch:{BOOST,RPM,PRESSURE}) trial.observe(ch,Diag::kViaGateway,true,false,17);
    assert(trial.eligible(BOOST,true) && !trial.eligible(RPM,true) && !trial.eligible(BOOST,false));
    trial.observe(OIL,Diag::kViaMost,true,false,17);
    assert(!trial.eligible(BOOST,true));
    for(unsigned ch:{BOOST,RPM,PRESSURE}) trial.observe(ch,Diag::kViaGateway,true,false,17);
    for(int i=0;i<4;++i) {
        trial.observe(BOOST,Diag::kViaGateway,true,true,31);
        assert(!trial.eligible(BOOST,true) && trial.fallback()==(i==3));
        for(unsigned ch:{BOOST,RPM,PRESSURE}) trial.observe(ch,Diag::kViaGateway,true,false,17);
        assert(trial.eligible(BOOST,true)==(i!=3));
        if(!i) trial.observe(BOOST,Diag::kViaGateway,true,true,17); // reset streak
    }

    setenv("NBT_SETTING_TRANSPORT","manager",1);
    setenv("NBT_SETTING_REQUESTS","trial",1);
    setenv("NBT_DIAG_FD","10",1);
    assert(LiveOptions::load().gatewayTrial);
    for(int fault=0;fault<6;++fault) {
        Manager host;
        int pair[2];
        assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,pair));
        int peer=pair[1]==10?dup(pair[1]):pair[1];
        assert(peer>=0 && dup2(pair[0],10)==10);
        if(pair[0]!=10) close(pair[0]);
        {
            Live app;
            app.start();
            unsigned groups=0,primed=0,restored=0;
            for(unsigned i=0;i<100 && restored!=7;++i) {
                uint8_t wire[128];
                ssize_t len=recv(peer,wire,sizeof wire,0);
                nbt_diag_request q={};
                assert(len>0 && !nbt_diag_request_decode(wire,len,&q));
                assert(q.ecu==0x12 && q.uds[0]==0x22);
                uint8_t reply[16]={0x62,q.uds[1],q.uds[2],0x0f,0xa0};
                unsigned size=0,via=NBT_DIAG_VIA_HSFZ;
                if(q.size==7) {
                    const uint8_t expected[]={0x22,0x42,5,0x48,7,0x44,0x36};
                    assert(!memcmp(q.uds,expected,sizeof expected) && q.timeout_ms==500);
                    assert(primed==7 && groups<2);
                    const uint8_t ok[]={0x62,0x42,5,15,160,0x48,7,15,160,0x44,0x36,15,160};
                    memcpy(reply,ok,sizeof ok);
                    size=sizeof ok;
                    if(++groups==2) switch(fault) {
                    case 0: reply[0]=0x7f; reply[1]=0x22; reply[2]=0x31; size=3; break;
                    case 1: size=9; break;
                    case 2: reply[11]=reply[12]=255; break;
                    case 3: ++size; break;
                    case 4: reply[5]=0x44; break;
                    case 5: via=NBT_DIAG_VIA_MOST; break;
                    }
                } else {
                    assert(q.size==3);
                    unsigned id=q.uds[1]*256+q.uds[2];
                    detail(id); // asserts the core and auxiliary allowlists
                    for(const auto &r:channels) if(r.target==0x12 && r.id==id) {
                        size=3+r.bytes;
                        if(r.bytes==1) reply[3]=100;
                        break;
                    }
                    assert(size && size<=sizeof reply);
                    unsigned bit=id==0x4205?1:id==0x4807?2:id==0x4436?4:0;
                    if(groups==2) restored|=bit;
                    else primed|=bit;
                }
                int n=nbt_diag_reply_encode(0x12,q.id,NBT_DIAG_OK,via,reply,size,wire,sizeof wire);
                assert(n>0 && send(peer,wire,n,0)==n);
            }
            assert(groups==2 && restored==7);
        }
        close(peer);
        close(10);
    }
    unsetenv("NBT_DIAG_FD");
    unsetenv("NBT_SETTING_REQUESTS");
    unsetenv("NBT_SETTING_TRANSPORT");
}

int main(int argc,char **argv) {
    assert(argc==2 && argv[1][0]=='/');
    assert(setenv("NBT_DATA_DIR",argv[1],1)==0);
    unsetenv("NBT_SETTING_REPORTS");
    alarm(20);
    unsetenv("NBT_CDS_DIR");
    unsetenv("NBT_SETTING_TRANSPORT");
    assert(LiveOptions::load().transport==EngineConnection::Manager);
    assert(!setenv("NBT_SETTING_TRANSPORT","most",1));
    unsetenv("NBT_DIAG_FD");
    unsetenv("NBT_SETTING_FIRST");
    unsetenv("NBT_SETTING_REQUESTS");
    {
        // Constructing a screen for a health check never creates files.
        Live unused;
    }
    setenv("NBT_SETTING_REPORTS","off",1);
    manual();
    gatewayTrial();
    alarm(20);
    char path[1024];
    snprintf(path,sizeof path,"%s/suprapro-health.tsv",argv[1]);
    assert(access(path,F_OK)==-1 && errno==ENOENT);
    unsetenv("NBT_SETTING_REQUESTS");
    unsetenv("NBT_SETTING_REPORTS");
    gatewayPacing();
    idlePacing();
    routing();
    setenv("NBT_SETTING_FIRST","overview",1);
    managed(Scenario::Idle);
    char idlePath[1024];
    snprintf(idlePath,sizeof idlePath,"%s/suprapro-idle.tsv",argv[1]);
    assert(!rename(path,idlePath)); // preserve an Overview report for the offline analyser
    managed(Scenario::ManagerOnly);
    snprintf(idlePath,sizeof idlePath,"%s/suprapro-independent.tsv",argv[1]);
    assert(!rename(path,idlePath));
    managed(Scenario::NoChannel);
    managed(Scenario::Disconnected);
    alarm(20);
    managed(Scenario::Unroutable);
    alarm(20);
    assert(!setenv("NBT_SETTING_TRANSPORT","most",1));
    automatic();
    manual();
    puts("Passed Manager reads, direct MOST handoff, Live worker auto grouping, rejection fallback, single mode and page-gated detail reads");
}
