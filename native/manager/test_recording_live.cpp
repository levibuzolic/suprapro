// Drive the real Live worker and controls through an in-process SDK socketpair.
// No MOST, service port, car, network listener or real telemetry.
#include "live.h"
#include "nbt/diag_wire.h"
#include <cassert>
#include <poll.h>
#include <string>
#include <sys/socket.h>

using namespace suprapro;
using nbt::app::monotonic_ms;
using std::string;

static uint32_t pixels[Width*Height];
static unsigned zeroReplies=0;

static void drawAndRespond(Live &app,int peer) {
    app.foreground(monotonic_ms(),false);
    assert(app.draw(pixels));
    pollfd slot={peer,POLLIN,0};
    int ready=poll(&slot,1,20);
    assert(ready>=0);
    if(!ready) return;
    uint8_t wire[NBT_DIAG_WIRE_MAX];
    ssize_t n=recv(peer,wire,sizeof wire,0);
    nbt_diag_request request={};
    assert(n>0 && !nbt_diag_request_decode(wire,size_t(n),&request));
    assert(request.ecu==0x12 && request.size==3 && request.uds[0]==0x22);
    const scalar *selected=nullptr;
    for(unsigned ch:instruments) {
        const scalar *candidate=instrument(ch);
        if(candidate->id==((unsigned(request.uds[1])<<8)|request.uds[2])) selected=candidate;
    }
    assert(selected);
    unsigned raw[CHANNELS]={};
    raw[BOOST]=25600; raw[RPM]=6170; raw[OIL]=192; raw[PRESSURE]=3150;
    raw[COOLANT]=3651; raw[TRANS]=178; raw[INTAKE]=108; raw[AFR]=4096;
    raw[OUTSIDE]=128;
    if(selected->channel==SPEED) ++zeroReplies;
    unsigned value=raw[selected->channel];
    uint8_t reply[]={0x62,request.uds[1],request.uds[2],uint8_t(value>>8),uint8_t(value)};
    if(selected->bytes==1) reply[3]=uint8_t(value);
    int len=nbt_diag_reply_encode(0x12,request.id,NBT_DIAG_OK,NBT_DIAG_VIA_HSFZ,
                                  reply,3+selected->bytes,wire,sizeof wire);
    assert(len>0 && send(peer,wire,len,0)==len);
}

static void select(Live &app,int index) {
    app.press();
    app.turn(index);
    assert(app.draw(pixels));
    app.press();
    assert(app.draw(pixels));
}

static unsigned get(const uint8_t *p) {
    return p[0]|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);
}

static void verifyInterrupted(const string &path,bool marker) {
    uint8_t data[65536];
    int fd=open(path.c_str(),O_RDONLY);
    assert(fd>=0);
    ssize_t size=read(fd,data,sizeof data);
    assert(size>=80 && size<ssize_t(sizeof data) && !close(fd));
    const uint8_t *footer=data+size-32;
    assert(!memcmp(data,"SPR1",4) && !memcmp(footer,"END1",4));
    assert(48+32*get(footer+4)==size && !get(footer+8));
    assert(get(footer+16)==unsigned(marker) && get(footer+20)==1);
    unsigned sum=~0u;
    for(ssize_t i=0;i<size-4;++i) {
        sum^=data[i];
        for(unsigned bit=0;bit<8;++bit) sum=(sum>>1)^((sum&1)?0xedb88320u:0u);
    }
    assert(~sum==get(footer+28));
    bool engine=false,marked=false;
    for(const uint8_t *p=data+16;p<footer;p+=32) {
        if(p[25]==1 && (p[26]&1)) engine=true;
        if(p[24]==36 && p[25]==8) marked=true;
    }
    assert(engine && marked==marker);
}

int main() {
    alarm(20); // Catch a shutdown deadlock on a latched resume flag.
    int pair[2];
    assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,pair));
    int peer=pair[1]==10?dup(pair[1]):pair[1];
    assert(peer>=0 && dup2(pair[0],10)==10);
    if(pair[0]!=10) close(pair[0]);
    char root[]="/tmp/suprapro-live-XXXXXX";
    assert(mkdtemp(root) && !setenv("NBT_DATA_DIR",root,1));
    assert(!setenv("NBT_DIAG_FD","10",1));
    const string first=string(root)+"/suprapro-1.spr",second=string(root)+"/suprapro-2.spr";
    const string partial=string(root)+"/suprapro-1.part";
    volatile sig_atomic_t resume=0;
    {
        Live app;
        app.guard(&resume);
        app.start();
        uint64_t deadline=monotonic_ms()+8000;
        while(zeroReplies<2 && monotonic_ms()<deadline) drawAndRespond(app,peer);
        assert(zeroReplies>=2);
        for(int i=0;i<4;++i) drawAndRespond(app,peer);
        select(app,1); // Record opens consent with Cancel selected.
        assert(access(partial.c_str(),F_OK)!=0);
        app.turn(1);
        app.press();
        deadline=monotonic_ms()+450;
        while(monotonic_ms()<deadline) drawAndRespond(app,peer);
        assert(!access(partial.c_str(),F_OK));
        app.layout(1);
        assert(app.draw(pixels));
        select(app,-1); // Change layout from Actions without stopping the recorder.
        assert(app.draw(pixels));
        select(app,2); // Mark while recording.
        __atomic_store_n(&resume,1,__ATOMIC_RELAXED);
        app.foreground(monotonic_ms(),false);
        assert(!__atomic_load_n(&resume,__ATOMIC_RELAXED));
        deadline=monotonic_ms()+2500;
        while(access(first.c_str(),F_OK) && monotonic_ms()<deadline) drawAndRespond(app,peer);
        verifyInterrupted(first,true);
        assert(access(partial.c_str(),F_OK)!=0);
        // No automatic resume. Start explicitly with this launch's existing consent.
        select(app,1);
        deadline=monotonic_ms()+450;
        while(monotonic_ms()<deadline) drawAndRespond(app,peer);
        __atomic_store_n(&resume,1,__ATOMIC_RELAXED);
        usleep(80000); // The worker may be parked waiting for the foreground.
    }
    verifyInterrupted(second,false);
    assert(!unlink(first.c_str()) && !unlink(second.c_str()) && !rmdir(root));
    close(peer);
    close(10);
    alarm(0);
}
