// Host only. Exercise Live's real worker, gateway lease and page changes
// through a synthetic local Manager socket. No car data, keys or hardware.
#include "live.h"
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
    void next() {
        pollfd pending={peer,POLLIN,0};
        assert(poll(&pending,1,1500)==1);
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

int main(int argc,char **argv) {
    assert(argc==2 && argv[1][0]=='/');
    assert(setenv("NBT_DATA_DIR",argv[1],1)==0);
    unsetenv("NBT_SETTING_REPORTS");
    alarm(20);
    unsetenv("NBT_CDS_DIR");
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
    automatic();
    manual();
    puts("Passed Live worker auto grouping, rejection fallback, single mode and page-gated detail reads");
}
