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
        if(singles==7) app.turn(CoolingPage-OverviewPage);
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
                else app.press(); // Feeds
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

enum class Scenario { ManagerOnly, Unroutable, NoChannel, Disconnected };

static void managed(Scenario scenario) {
    bool fallback=scenario!=Scenario::ManagerOnly;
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
        if(scenario==Scenario::ManagerOnly) {
            const nbt_most_wire_entry gateway={0x5000,0x0500};
            long n=nbt_most_wire_encode_registry(&gateway,1,wire,sizeof wire);
            assert(n>0 && send(host.peer,wire,n,0)==n);
        }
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
            assert(req.timeout_ms==(extra?500:2000));
            assert(!extra || (count>3 && (extra&0xf)));
            seen|=extra;
            if(count==3) app.turn(CoolingPage-OverviewPage);
            const scalar *s=nullptr;
            for(const auto &r:channels) if(r.target==0x12 && r.id==id) { s=&r; break; }
            assert(s && s->bytes<=13);
            uint8_t reply[16]={0x62,req.uds[1],req.uds[2],0x0f,0xa0};
            if(s->bytes==1) reply[3]=100;
            int n=nbt_diag_reply_encode(0x12,req.id,NBT_DIAG_OK,
                count%2?NBT_DIAG_VIA_HSFZ:NBT_DIAG_VIA_MOST,reply,3+s->bytes,wire,sizeof wire);
            assert(n>0 && send(peer,wire,n,0)==n);
        } while(seen!=0x0f);
        if(seen) next(); // destructor cancels this request without waiting for a reply
        close(lock);
    }
    close(10);
    close(peer);
    unsetenv("NBT_SETTING_TRANSPORT");
    unsetenv("NBT_DIAG_FD");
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
    char path[1024];
    snprintf(path,sizeof path,"%s/suprapro-health.tsv",argv[1]);
    assert(access(path,F_OK)==-1 && errno==ENOENT);
    unsetenv("NBT_SETTING_REQUESTS");
    unsetenv("NBT_SETTING_REPORTS");
    gatewayPacing();
    routing();
    managed(Scenario::ManagerOnly);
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
